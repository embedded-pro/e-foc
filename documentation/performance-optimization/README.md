---
title: "Embedded Performance Optimization"
type: theory
status: approved
version: 1.5.1
component: "foc"
date: 2026-12-24
---

| Field     | Value                             |
|-----------|-----------------------------------|
| Title     | Embedded Performance Optimization |
| Type      | theory                            |
| Status    | approved                          |
| Version   | 1.3.0                             |
| Component | foc                               |
| Date      | 2026-11-10                        |

## Overview

Real-time motor control firmware must meet strict cycle-count deadlines at every control-loop iteration.
On an ARM Cortex-M4F running at 120 MHz with a 20 kHz FOC loop, the complete ISR computation budget is
6 000 cycles, of which no more than 4 500 (75%) may be consumed by the inner-loop path (Clarke, Park,
current controller, inverse Park, SVM). The 1 kHz outer loop has its own 20 000-cycle deadline. Both
are enforced in CI. Violating either budget causes PWM update skips, current ripple, and control
instability.

This document describes the compiler and code-level techniques used to keep the FOC path within budget,
how to measure and verify cycle usage, and the common patterns that silently erode performance.

---

## Prerequisites

| Symbol    | Meaning                             | Unit   |
|-----------|-------------------------------------|--------|
| $f_{cpu}$ | CPU clock frequency                 | Hz     |
| $f_{sw}$  | Switching (PWM) frequency           | Hz     |
| $N_{cyc}$ | Cycles available per control period | cycles |
| CPI       | Cycles Per Instruction (pipeline)   | —      |
| FMA       | Fused Multiply-Accumulate           | —      |
| LTO       | Link-Time Optimisation              | —      |

$$
N_{cyc} = \frac{f_{cpu}}{f_{sw}} = \frac{120\,\text{MHz}}{20\,\text{kHz}} = 6000\ \text{cycles}
$$

---

## Mathematical Foundation

### ARM Cortex-M4 Instruction Pipeline

The Cortex-M4 uses a single-issue 3-stage pipeline (fetch, decode, execute).  The FPU (FPv4-SP) adds a
separate pipelined floating-point execution unit.  Key throughput properties:

| Instruction         | Description             | Latency (cycles) | Throughput (cycles/inst) |
|---------------------|-------------------------|------------------|--------------------------|
| `vfma.f32`          | Fused multiply-add      | 3                | 3                        |
| `vmul.f32`          | Float multiply          | 1                | 1                        |
| `vadd.f32`          | Float add               | 1                | 1                        |
| `vdiv.f32`          | Float divide            | 14               | 14                       |
| `vsqrt.f32`         | Float sqrt              | 14               | 14                       |
| `vcmpe.f32`         | Float compare           | 1                | 1                        |
| `blx rN`            | Indirect call (virtual) | 3+               | 3+                       |
| `bl <addr>`         | Direct call             | 1+N              | 1+N                      |
| `push/pop (4 regs)` | Stack save/restore      | 2                | 2                        |

**Implication for FOC**: a fused multiply-add costs what a multiply and an add cost and rounds once, so
FMA-capable patterns lose nothing. Division and sqrt must be avoided in the ISR where possible; use
reciprocals or LUT-based approximations instead.

### Compiler Optimisation Theory

The GCC/Clang compiler applies transformations that can drastically change cycle count:

1. **Inlining**: For short functions called in tight loops, inlining eliminates the call overhead
   (branch, stack frame setup/teardown), and enables cross-function optimisations such as constant
   propagation and dead-code elimination.

2. **Loop unrolling**: The compiler repeats loop body $k$ times to reduce branch overhead and expose
   more instruction-level parallelism.  Controlled by `-funroll-loops` or `-O3`.

3. **Constant propagation / folding**: Compile-time evaluation of constant expressions eliminates
   runtime computation.  Use `constexpr` aggressively for lookup tables and configuration constants.

4. **Auto-vectorisation**: Cortex-M4 SIMD (DSP extensions) can process two 16-bit or four 8-bit
   operands per cycle.  Q15/Q31 fixed-point code benefits; floating-point does not (no NEON on M4).

5. **Fast-math transformations** (`-ffast-math`):
   - Allows re-association of floating-point expressions.
   - Enables FMA generation (avoids separate multiply + add).
   - Drops `errno` handling, so `sqrtf` is a single `vsqrt.f32`, and multiplies by reciprocals.
   - With `-ffinite-math-only`, which `-ffast-math` includes, assumes no NaN/Inf inputs and folds
     `std::isnan` to a constant — e-foc turns that part off with `-fno-finite-math-only`.
   - **May change numerical results slightly** — verify with tests.

### Virtual Dispatch Cost Model

A virtual function call requires:
1. Load vtable pointer from `this` (1 load).
2. Load function pointer from vtable (1 load, from flash).
3. Indirect branch `blx rN` (3+ cycles, the pipeline refills).
4. Callee setup/teardown (push/pop, stack frame).

Total overhead: 6–20 cycles per call, depending on the flash wait states.  At 120 MHz this is 50–170 ns.
Ten virtual calls per FOC iteration cost 60–200 cycles, 1–3.3 % of the 6000-cycle period.  The compiler
also cannot inline through the call, which usually costs more than the call itself.

For the FOC path, prefer static dispatch (non-virtual, `inline`, `constexpr`) for all computation
that occurs inside the ISR.

---

## Optimisation Techniques

### 1. Avoid Virtual Functions in Hot Paths

**Avoid** (virtual dispatch overhead):
```cpp
class ITrigonometry {
public:
    virtual float Sine(float angle) const = 0;
};
// In hot path: vtable lookup + indirect call
float sin_val = trig->Sine(angle);
```

**Prefer** (static dispatch, inlinable):
```cpp
template<typename T>
OPTIMIZE_FOR_SPEED T FastSine(T angle) {
    return fastSineTable[index];  // Direct access, fully inlined
}
float sin_val = math::FastSine(angle);
```

### 2. Avoid `std::optional` in Performance-Critical Code

```cpp
// Avoid: generates has_value() checks and extra memory access
std::optional<float> setPoint;

// Prefer: simple flag
float setPointValue = 0.0f;
bool hasSetPoint = false;
if (!hasSetPoint) [[unlikely]] return;
```

### 3. Use `constexpr` and `inline` Aggressively

```cpp
// Computed entirely at compile time — zero runtime cost
inline constexpr std::array<float, 512> fastSineTable = []() {
    std::array<float, 512> table{};
    for (size_t i = 0; i < 512; ++i)
        table[i] = std::sin(2.0f * M_PI * i / 512.0f);
    return table;
}();
```

### 4. Use Compiler Attributes

```cpp
#define ALWAYS_INLINE  __attribute__((always_inline)) inline
#define HOT_FUNCTION   __attribute__((hot))

// Combined: force inlining + speed-optimised
__attribute__((always_inline, hot)) inline
void FocStep(FocState& s) { /* ... */ }
```

### 5. Prefer Fixed-Size Integer Types

```cpp
// Good: Explicit widths, portable
uint32_t counter;
int16_t  current_mA;
float    voltage_V;

// Avoid: Implementation-defined widths
int counter;
short current;
```

### 6. Minimise Stack Usage

```cpp
// Avoid: 4 KB on stack inside a function
void Calculate() {
    float buffer[1024];
}

// Prefer: static member in .bss
class Calculator {
    static float buffer[1024];  // Zero-init, no stack cost
};
```

### 7. Enable FMA Patterns

With `-ffast-math`, the compiler emits `vfma.f32` for `a * b + c` patterns:

```cpp
// This single expression:
result = a * b + c;
// Becomes: vfma.f32 s0, s1, s2  (3 cycles, one rounding)
```

### 8. One Set of Optimisation Options per Build

GCC does not inline a callee whose optimisation options differ from its caller's. A `#pragma GCC optimize` bracket or
an `optimize` attribute gives the functions it covers options of their own, so every small helper they call — unit
accessors, matrix element access, toolbox wrappers — stays an out-of-line call, and they are no longer inlined into
their own callers. That costs more than the O3/fast-math such a bracket buys: with them, the three gated paths made 256
calls to helpers of 12 bytes or less; with one set of options for the whole build, 11.

Embedded and QEMU builds therefore compile all of e-foc with one set of options, from
`numerical_toolbox_enable_embedded_optimizations()` from the numerical toolbox: the configuration's level (`-O2` for `RelWithDebInfo`) plus
`-ffast-math -fno-finite-math-only`. `-fno-finite-math-only` keeps NaN and infinity checks meaningful everywhere,
including configuration-time validation in the same translation unit as a hot function. Never add
`#pragma GCC optimize` or an `optimize` attribute.

Hot functions defined in a header — in the class body or as templates — carry the numerical toolbox's
`OPTIMIZE_FOR_SPEED`. With `NUMERICAL_TOOLBOX_ENABLE_OPTIMIZATIONS` on (embedded and QEMU presets) it makes the
function `always_inline` and `inline`, so the call folds into its caller. It never goes on a function defined in a `.cpp`:
the other translation units have no body to inline, and the build fails.

At `-O2`, loops over small fixed-size matrices stay rolled, so a store that a later loop overwrites is not removed. The
toolbox's `math::Matrix` operators therefore build their results without zero-filling them first. Zeroing a 3×3 result
is a call to newlib-nano's `memset`, which the Arm GNU toolchain builds to store one byte at a time. With CI's
toolchain, four such calls in the RLS covariance update took the slowest control-interrupt execution of a full
calibration in SIL from 237 to 377 cycles; without them it is 250. Hot code uses the `Matrix` operators rather than
hand-written element loops, which under `-ffast-math` can also round a symmetric matrix's (i, j) and (j, i) differently.

### 9. Settle at Configuration Time What Every Tick Would Recompute

The 20 kHz path should do only the work that changes from one sample to the next:

- **Gate by wiring, not by a flag.** The runner holds the phase-current slot only while the bridge runs, so no sample
  tests an `enabled` flag (`documentation/design/state-machine.md`).
- **Hand a collaborator over at construction, do not test for it.** The cascades take their current stream as a
  constructor reference, so no sample tests a pointer; a stopped stream stands in for "no stream". This removes a
  state, not cycles: the test was one compare-and-branch, and where the compiler then places the stream's blocks
  moves the estimate by more than that, two cycles down with one GCC and three up with another. A stand-in is free
  only where it is the same concrete type, inert in a state it already has. Behind an interface it trades that
  one-cycle test for a virtual call, and the outer loop's test for an electrical estimator also decides whether the
  d-axis excitation runs, so those tests stay.
- **Hand an observer what the loop already measured.** A calibration observer gets each sample's phase currents
  with the q-axis current the cascade measured from them and the rotor angle the runner read, so it reads no
  encoder and repeats no transform. The cascade keeps that current anyway, and the runner fetches it inside the
  observer's slot, so a tick without an observer still costs the one test of the slot.
- **Do not schedule from the control interrupt.** Scheduling an event costs about 600 cycles. The mechanical
  identification posts its windows to a ring that holds three event-loop ticks of them, and the tick fits them.
- **Cache reciprocals.** The encoder keeps 2π/resolution from construction and wraps with one compare instead of two
  divides and a `floor`.
- **Clamp once.** The modulator clamps and quantises each phase in one step; a second clamp in a later conversion is
  pure cost.
- **Skip work that cannot change the result.** A voltage already inside the modulation circle is not rescaled; on a
  board without a dead-time loss the compensation stage hands its duties on untouched.
- **Do not stack pass-through stages.** The sensor offsets and the dead-time correction are one stage between the
  platform and the loop, so a sample and a duty each cross one call instead of two.
- **Divide out one ratio.** Choosing the tighter of two bounds by cross-multiplying leaves one division instead of two.
  The bus-voltage ratio follows the same rule: the event loop stores r and 1/r, so the interrupt multiplies the
  modulator's scale by 1/r and compares the voltage's squared magnitude with r² without a division.
- **Run the law that is configured.** A general controller whose limits never clamp and whose derivative gain is zero
  is replaced by the two-state law it reduces to.
- **Publish windows, not samples.** The current stream (`documentation/design/service-can.md` Part J) adds Id and Iq
  into a window in the interrupt and hands the event loop one mean per window, so the 20 kHz path does two additions,
  an increment and a compare per sample. The window's reciprocal length is computed once, at the first sample after
  the rate changes, so closing a window multiplies instead of dividing. A stopped stream costs two loads and two
  compares. Every stream function is inlined into the cascade's `Calculate`, so the cycle analysis measures it there.

The 1 kHz outer loop follows the same rules. The software position limits (`documentation/design/foc-position.md`) add
a compare to the cascade and to each difference the position law takes, and a wrap and a clamp of the reference while
they are on. All of it is inlined into `PositionCascade::LowPriorityHandler`, which the static estimate of the time, a sum over the whole function, put at
976–1295 cycles against 858–1140 before on the NUCLEO-G474RE, far inside the outer loop's budget.

Multi-turn position (`documentation/design/foc-position.md`, *Multi-Turn Position*) counts turns in the outer loop,
not in the interrupt: one subtraction, two compares and at most one increment per period, and two writes of the count
for the event loop, each a sequence number bumped around two stores. In linear mode the position law's difference is a
plain subtraction, so it calls no `remainder`; circular mode keeps the single-turn `remainder` the loop bound above
covers. Everything is inlined into `PositionCascade::LowPriorityHandler`, and the 20 kHz path is unchanged. The
reads that retry when the outer loop pre-empts them run on the event loop only.

The Coulomb friction feed-forward (`documentation/theory/disturbances-and-noise.md`, *Friction*) is computed in the outer
loop, not in the interrupt: one scaled, clamped multiply of the speed reference per period, inlined into
`CascadeWithSpeedLoop::RunSpeedLoop`, which the outer-loop gate charges through the low-priority handler. The
20 kHz path gains one load and one addition of the stored current, before the clamp that was already there.

---

## Debug Builds

By default, Debug builds (`-O0`) disable all optimisations, making code 3–10× slower than Release.
This breaks real-time deadlines for FOC ISRs during debugging sessions.

Host Debug builds use `-Og`; embedded Debug builds use `-O1`:

```cmake
if(E_FOC_EMBEDDED_BUILD)
    set(CMAKE_CXX_FLAGS_DEBUG "-O1 -g" CACHE STRING "C++ Debug flags" FORCE)
else()
    set(CMAKE_CXX_FLAGS_DEBUG "-Og -g" CACHE STRING "C++ Debug flags" FORCE)
endif()
```

`-Og` provides: basic inlining, dead-code elimination, register allocation — while keeping full
debuggability (variable inspection, correct stack trace). An EK-TM4C1294XL Debug image built at `-Og` does not fit
the 320 KB application slot behind the bootloader, even with every assert compiled out: `-Og` keeps thousands of small
helpers (unit accessors, `infra::Function`, `MemoryRange`) out of line. `-O1` inlines them and brings the Debug image
to about the RelWithDebInfo size, at the cost of more variables showing as optimised out in the debugger.
`OPTIMIZE_FOR_SPEED` still force-inlines the header-defined hot functions, and embedded Debug builds keep
`-ffast-math -fno-finite-math-only`.

EmIL's ARM toolchain file (`cmake/toolchain-arm-gcc.cmake`) defines `__ASSERT_FUNC=nullptr` for C++. newlib's `assert()`
otherwise stores each enclosing function's `__PRETTY_FUNCTION__` in flash (about 60 KB on the TM4C129), and the target
`__assert_func` handlers ignore every argument they receive. File name, line and expression are unchanged;
`-DEMIL_ASSERT_FUNCTION_NAMES=On` keeps the names.

Do not raise single functions to `O3` with a pragma or an `optimize` attribute to speed a Debug build up: such a
function cannot inline any helper built at the Debug level, so the hot path costs no less with it than without it. When a
Debug build must be faster, raise the level of whole translation units instead:

```cmake
set_source_files_properties(TorqueCascade.cpp PROPERTIES COMPILE_OPTIONS "$<$<CONFIG:Debug>:-O2>")
```

---

## Analysing Generated Code

### Disassembly with objdump

```bash
# With C++ demangling + source interleave (requires -g)
arm-none-eabi-objdump -d -S -C firmware.elf > disassembly_with_source.txt

# Just one section
arm-none-eabi-objdump -d -j .text file.elf

# Specific function (grep)
arm-none-eabi-objdump -d -C firmware.elf | grep -A 100 "FunctionName"
```

### Size Analysis

```bash
# Section sizes
arm-none-eabi-size firmware.elf

# Top 20 largest symbols
arm-none-eabi-nm --size-sort -C firmware.elf | tail -20
```

### Signs of Poor Optimisation

```asm
; Virtual dispatch footprint
ldr    r3, [r0, #0]   ; Load vtable pointer
ldr    r3, [r3, #4]   ; Load function pointer
blx    r3             ; Indirect call — 3+ cycles, unpredictable branch

; Division (avoid in ISR)
vdiv.f32  s0, s1, s2  ; 14 cycles

; Repeated memory loads (register allocation failure)
ldr    r3, [r7, #4]
; ... some code ...
ldr    r3, [r7, #4]   ; Same address loaded again
```

### Signs of Good Optimisation

```asm
; Minimal stack frame
push   {r4, r5, lr}
sub    sp, #16

; FMA instruction
vfma.f32  s0, s1, s2   ; 3 cycles, one rounding

; Conditional execution — no branch
vcmpe.f32  s0, s1
it         gt
vmovgt.f32 s0, s1
```

---

## Measurement tiers

Three complementary approaches verify cycle budgets. Tier 2 runs the software-in-the-loop firmware ([software-in-the-loop.md](../verification_and_validation/software-in-the-loop.md), Part B3). The emulator has no DWT, so the emulated platform times the control callback with a free-running timer of its instruction-counted clock: one cycle of that 25 MHz clock is five instructions retired, and a run reproduces its own figures to within a cycle. The control loop timing scenarios fail when an execution overruns the budget or the worst one passes a limit pinned at one and a half times what it measures.

| Tier                | Tool                                            | Purpose           | Authoritative for                            |
|---------------------|-------------------------------------------------|-------------------|----------------------------------------------|
| 1 — Static estimate | `cortex-cycle-budget` CI action                 | Merge gate        | Absolute budget per MCU (table below)        |
| 2 — QEMU SIL        | `qemu-system-arm -icount` + free-running timer  | Regression signal | ARM ISA correctness, instruction-count delta |
| 3 — On-silicon DWT  | `PlatformFactory::ElapsedCycles()` via TIVA HIL | Ground truth      | Absolute silicon timing                      |

Tier 1 gates three paths on two MCUs, each path with one configuration under `targets/sync_foc_sensored/main/`
that both share. A stage lists the TI and the ST symbols side by side and fails only when none of them is in the
binary. Each budget is the same slice of time on every MCU, in cycles of its clock:

| Path                                                    | Configuration                        | Time     | EK-TM4C1294XL (120 MHz) | NUCLEO-G474RE (170 MHz) |
|---------------------------------------------------------|--------------------------------------|----------|-------------------------|-------------------------|
| ADC ISR → inner loop → PWM                              | `cycle-analysis.json`                | 37.5 µs  | 4500                    | 6375                    |
| Low-priority interrupt → outer loop → online estimators | `cycle-analysis-outer.json`          | 166.7 µs | 20000                   | 28333                   |
| ADC ISR → inner loop → calibration observer             | `cycle-analysis-identification.json` | 50 µs    | 6000                    | 8500                    |

On a pull request each MCU gets one cycle banner and one memory banner. The cycle banner
(`.github/scripts/cycle-analysis-banner.py`) shows one row per path (worst-case cycles and budget, both also as a
share of the loop period, and whether the path is within budget) and collapses the per-stage breakdowns. All three
paths are analysed even when one is over budget, so the banner always has every row. The full reports,
annotated disassembly and JSON metrics are in the `cycle-analysis-<MCU>-<path>` workflow artifacts.

### What the static estimate charges

The analyser charges a path its worst case: the costliest path through each function a configuration names, and
through every function that path calls directly, once per call. Three things are the configuration's job, and
the *Analysis Notes* of each report list what is left open.

- **Calls through a pointer are not followed.** Every `infra::Function` callback and every virtual call on a path
  hands over to a function the configuration names: the HAL's interrupt lambda, each callback of the
  phase-current chain, `PlatformFactoryImpl::Read`, the three `ThreePhasePwmOutput` stages, the PWM driver's
  `Start`, `ZeroVectorSlopes`, the low-priority trigger, on the identification path the runner's hand-over to the
  calibration observer, and in the outer loop the online estimators and their
  `RecursiveLeastSquares`. A new callback or virtual call on a path needs its target named, or the note
  "calls through a register are not followed" grows by one.
- **Alternatives are charged once.** A stage with `"combine": "max"` charges the costliest of the functions it
  names: the interrupt vector, the three `Runner` callbacks (so the inner loop is charged its costliest control
  mode, the speed and position cascade), a function and its thunk, the speed and position low-priority handlers,
  and the two calibration observers.
- **Loops need a bound.** `loop_bounds` gives every loop of a function that many iterations, or, as a list, each
  loop its own in address order. Nested loops multiply: with a bound of 3 the body of a loop inside a loop is
  charged 9 times.

| `loop_bounds` entry                                                       |  Bound | Why                                                     |
|---------------------------------------------------------------------------|-------:|---------------------------------------------------------|
| TI ADC interrupt lambda                                                   |      6 | Six channels in the sequence, drained from the FIFO     |
| `PwmStmBase::StartImpl`                                                   |      3 | Three channels                                          |
| `InverterCompensation::ThreePhasePwmOutput`                               |      1 | The loop walks nested compensation stages; there is one |
| `SpeedDifferentiator::Measure`                                            |      2 | One retry when the control interrupt lands mid-read     |
| `__ieee754_fmodf`                                                         |      3 | `remainder` of the difference of two single-turn angles |
| `RealTimeFrictionAndInertiaEstimator::SteadyFriction`                     |      2 | Two directional fits                                    |
| Mechanical estimator `Update`, `RecursiveLeastSquares<float, 3u>::Update` |   list | One bound per loop, below                               |
| Electrical `ComputeEstimate`, `RecursiveLeastSquares<float, 2u>::Update`  |      4 | Four elements of a 2×2 matrix                           |
| `memmove`, `memset` (identification path)                                 | 12, 32 | Bytes: one `infra::Function`, one window record         |

The mechanical estimator and its `RecursiveLeastSquares` walk a 3×3 matrix as a 3×3 nest, as a loop over its three
rows and as loops over its nine elements, so one bound cannot fit them all and each loop has its own:

| Function                                      | Bounds, in address order | Loops                                                            |
|-----------------------------------------------|--------------------------|------------------------------------------------------------------|
| `RealTimeFrictionAndInertiaEstimator::Update` | 2, 3, 3, 3, 9, 9, 9      | Two directional fits, the 3×3 nest, three rows, nine elements ×3 |
| `RecursiveLeastSquares<float, 3u>::Update`    | 3, 3, 3, 9, 9, 9         | The 3×3 nest, three rows, nine elements ×3                       |

The lists follow the loops the compiler generated. When a change to these functions or to the compiler alters the
number of loops, the analyser charges every loop the largest bound of the list and adds a note: the estimate rises
by several thousand cycles and stays an upper bound. The *Loops* table of the outer-loop report gives the new
order to rewrite the list from.

`cold_calls` removes the paths that end an iteration instead of being one: the over-current and protection trips
with `CutPowerStage`, the ST HAL's `assert_failed`, `ADC_Disable` (single-shot DMA only; this converter runs
circular), `HAL_TIM_GenerateEvent` (the timer start-up branch; `Start()` has run from the event loop before the
interrupt is registered) and, on the identification path, `FailEnvelope`.

Not modelled: flash wait states, five on the TM4C at 120 MHz, which make taken branches and literal loads dearer
on silicon than any table says. Tier 3 is the figure for that.

With the worst-path model the estimates at this revision are:

| Path                | EK-TM4C1294XL | Budget | NUCLEO-G474RE | Budget |
|---------------------|--------------:|-------:|--------------:|-------:|
| Inner loop          |          3131 |   4500 |          2955 |   6375 |
| Outer loop          |          6958 |  20000 |          6958 |  28333 |
| Identification path |          4519 |   6000 |          4343 |   8500 |

The analyser itself is installed with pip when the action runs, so the action's pin does not fix its version:
`CYCLE_BUDGET_PACKAGE` in `ci.yml` does. The estimates above and the meaning of a loop bound are those of 1.1.0.

The identification path carries the whole 20 kHz period rather than the inner loop's 75% share. It only
runs while a calibration is in progress: the control mode is `Calibrating`, no setpoint is being tracked,
and nothing competes for the period except the 1 kHz outer loop that fires once every twenty periods. The
RLS observer is attached to the same ADC interrupt as the inner loop for the duration of that run, which is
why it is gated at all rather than treated as non-real-time work.

---

## Measuring Performance

### Cycle Counter (DWT)

```cpp
// Enable at startup (once)
CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
DWT->CYCCNT = 0;
DWT->CTRL   |= DWT_CTRL_CYCCNTENA_Msk;

// Measure
uint32_t start  = DWT->CYCCNT;
FocCoreStep();
uint32_t cycles = DWT->CYCCNT - start;
```

### GPIO Toggle (requires oscilloscope)

```cpp
GPIO_SetPin(DEBUG_PIN);
FocCoreStep();
GPIO_ClearPin(DEBUG_PIN);
// Measure pulse width on scope → cycles = width × f_cpu
```

---

## Numerical Properties

### Control Loop Cycle Budgets — ARM Cortex-M4 at 120 MHz

| Control Rate | Cycles/Period | Inner-Loop Budget (75 %) | Notes                          |
|--------------|---------------|--------------------------|--------------------------------|
| 10 kHz       | 12 000        | 9 000                    | Low-frequency, conservative    |
| 20 kHz       | 6 000         | **4 500**                | Target rate for this project   |
| 40 kHz       | 3 000         | 2 250                    | High performance, tight budget |
| 100 kHz      | 1 200         | 900                      | Requires fixed-point or DSP    |

**Estimated inner-loop cost** (`EK-TM4C1294XL`, `RelWithDebInfo`, `fast-math`, LUT sin/cos): **1111–3127 cycles**,
best to worst path, of which the FOC calculation itself is 541–1272 — at worst 21 % of the 20 kHz period. A
non-optimised build (`-O0`, `sinf`/`cosf` calls) costs several times that and does not fit.

The torque cascade's speed limiter (`foc-torque.md`) adds a sign test, an absolute value, a multiply-add, a
clamp and a multiply on the q-axis setpoint each sample, about ten cycles, with no division: the limit reaches
the interrupt as its reciprocal. It is defined beside `Calculate()` in the same translation unit and inlined
into it, so the cycle gate measures it as part of `TorqueCascade::Calculate` without a new symbol.

A quick stop (`state-machine.md`) adds a volatile load and a branch to `TorqueCascade::Calculate` each sample,
and while it brakes, a multiply and a clamp that compute the braking current in place of the setpoint. It is
defined beside `Calculate()` and inlined into it, like the speed limiter. The cycle gate counts the braking
branch, the longer one: `TorqueCascade::Calculate` rose from 2566 to 2601 cycles at worst, and the EK-TM4C1294XL
inner loop from 4133 to 4168 of its 4500. In the speed and position cascades the quick stop runs in the outer
loop: each 1 kHz tick calls its step, which loads one flag and returns, and while it runs a ramp step replaces the
speed ramp or the position law and the online estimators. The step is a symbol of its own, listed in the
outer-loop cycle configuration; the outer-loop stage measured 1286 cycles at worst, against 1336 before.

The motor overload protection's current limit adds one volatile load and a clamp of the q-axis reference to each
cascade's inner loop; in the speed and position cascades it replaces the constant bound of the clamp that was
already there, so it costs nothing there.

The inverse Park's delay compensation (`documentation/design/foc-transforms.md`, *Delay compensation*) rotates the
sampled cos/sin pair through the small angle $(n + \tfrac12)\,\omega_e T_s$ instead of looking the trigonometry up
a second time. One multiply gives the angle, a clamp keeps it inside the band where the series hold (two compares),
one multiply squares it, three fused multiply-adds give $\cos\delta$ and $\sin\delta$, and four more
multiplications and additions rotate the pair: about ten floating-point operations and the clamp, 20 to 25 cycles
against well over 60 for a second interpolated lookup with its wrap. $(n + \tfrac12)\,T_s$ is settled at
configuration time. The helper is an `ALWAYS_INLINE_HOT` function defined in a header, so the cycle gate charges it
inside `TorqueCascade::Calculate` and `CascadeWithSpeedLoop::CalculateInnerLoop`; it adds no symbol. The online estimator's window no longer multiplies the rotation by the quadrature voltage, which takes back
a multiply-add per sample in the speed and position cascades.

The sampling-skew correction (`documentation/design/platform-sampling-skew.md`) costs each cascade the zero-vector
rates in rotor coordinates, a second-order turn by $\omega_e T_s$ there (no separate `AdvanceRotation`) and an inverse
Park and Clarke: about 20 floating-point operations, inlined into `Calculate` (about 32 instructions per cascade on
the TM4C). The cascade then hands the three rates straight to the platform's shunt readout in one indirect call; a
first version that sent them through the Runner and down the dead-time compensation and decimating inverter cost
some 360 cycles in all and took the inner loop past its 4500-cycle budget. The gains are two single-word values, not
a triple buffer. The platform multiplies each rate by its delay, and the readout subtracts the three products from
the next sample before the rebuild. `ZeroVectorSlope::Next` is inlined into `Calculate`;
`PlatformFactoryImpl::ZeroVectorSlopes` is reached through a pointer, so the cycle-gate configurations name it.

The position motion profile (`documentation/theory/position-motion-profile.md`) runs in the 1 kHz outer loop, ahead
of the position law, so it is charged to the outer-loop budget and not to the 20 kHz one. A sample is a handful of
multiplications and compares on a closed-form plan with no loop and no division. A trapezoidal replan (jerk = 0)
adds a few divisions and one square root for a move too short to reach the profile velocity. An S-curve replan
(jerk > 0) runs a 32-step bisection search: each of the 32 iterations evaluates two ramp integrals, each costing
about one sqrt and three divisions on a Cortex-M4F. The static estimate charges the S-curve plan 3 182 cycles: the
outer-loop handler goes from 4 413 to 7 595 and the outer loop from 8 133 to **11 315 cycles**, against 20 000 on
EK-TM4C1294XL and 28 333 on NUCLEO-G474RE. The bisection loop in `SCurveProfileFromState::Bisect` requires a
`loop_bounds` entry of 32 iterations in `cycle-analysis-outer.json`, and `PositionProfile::Replan` must be
reachable as a direct call from the stage that covers `PositionCascade::LowPriorityHandler`.
The plan is held in a `std::variant` member, so the 20 kHz inner loop is unchanged.

### Key Performance Sensitivities

| Code Pattern           | Cycle Impact       | Recommendation                      |
|------------------------|--------------------|-------------------------------------|
| `sinf()` / `cosf()`    | 50–200 cycles each | Replace with 512-entry LUT          |
| Virtual call in ISR    | 6–20 cycles each   | Use static dispatch / inline        |
| `vdiv.f32`             | 14 cycles          | Use precomputed reciprocal          |
| `vsqrt.f32`            | 14 cycles          | Use fast inverse sqrt approximation |
| Stack frame > 64 bytes | 2–4 cycles extra   | Reduce local variables              |
| Cache miss (data)      | 3–10 cycles        | Keep hot data in registers or TCM   |

### Common Pitfalls

| Problem                     | Symptom                         | Fix                                      |
|-----------------------------|---------------------------------|------------------------------------------|
| Heap allocation in ISR      | Non-deterministic latency spike | Use static/stack allocation only         |
| `printf` in ISR             | 10 000+ cycles, UART block      | Use DWT counter or GPIO toggle instead   |
| Exception handling overhead | Increased code size, slow paths | Compile with `-fno-exceptions -fno-rtti` |
| Float in integer-only code  | Unnecessary FPU state save      | Use integer arithmetic or explicit cast  |
| Packed struct with uint32   | Unaligned access fault or stall | Align struct members on natural boundary |

---

## Quick Reference

### Optimisation Flags (whole translation units only)

```cmake
add_compile_options(-O3)                                # Maximum speed
add_compile_options(-Os)                                # Minimum size
add_compile_options(-ffast-math -fno-finite-math-only)  # Aggressive FP, NaN/Inf checks kept
```

### Function Attributes

```cpp
__attribute__((always_inline))   // Force inline
__attribute__((noinline))        // Prevent inline
__attribute__((hot))             // Optimise for speed
__attribute__((cold))            // Optimise for size
__attribute__((pure))            // No side effects
__attribute__((const))           // Pure + no memory reads
__attribute__((flatten))         // Inline all callees
```

### Branch Hints

```cpp
if (condition) [[likely]]   { }   // C++20
if (condition) [[unlikely]] { }   // C++20
```

---

## References

1. ARM — *Cortex-M4 Technical Reference Manual*, ARM DDI 0439B.
2. ARM — *Cortex-M4 Devices Generic User Guide*, ARM DUI 0553A.
3. Fog, A. — *Optimizing software in C++*, Technical University of Denmark, 2023.
4. GCC Project — *Optimize Options*, GCC Manual, <https://gcc.gnu.org/onlinedocs/gcc/Optimize-Options.html>
5. Texas Instruments — *AM335x ARM Cortex-A8 Microprocessors Technical Reference Manual*, 2019.
