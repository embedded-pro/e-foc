---
title: "Runtime Controller Selection"
type: design
status: accepted
version: 0.6.3
component: "controller-selection"
date: 2026-12-24
---

| Field     | Value                        |
|-----------|------------------------------|
| Title     | Runtime Controller Selection |
| Type      | design                       |
| Status    | accepted                     |
| Version   | 0.6.3                        |
| Component | controller-selection         |
| Date      | 2026-12-24                   |

> **IMPORTANT — Implementation-blind document**: This document describes *behavior, structure, and
> responsibilities* WITHOUT referencing code. **No code blocks using programming languages (C++, C,
> Python, CMake, shell, etc.) are allowed.** Use Mermaid diagrams to express behavior instead.
> Prose descriptions of algorithms are encouraged; source-level details are not.
>
> **Diagrams**: All visuals must be either a Mermaid fenced code block (` ```mermaid `) or ASCII art inline
> in the document. External image references using Markdown image syntax are **not allowed**.

---

## Responsibilities

**Is responsible for:**
- Maintaining a collection of concrete controller instances for each of the three FOC loops
  (current, speed, position). All are stored in fixed-size, statically-allocated storage without heap use
- Activating one controller per loop at runtime by constructing it in place from the available set
- Routing each loop's per-sample computation to the active controller with zero virtual-dispatch
  overhead through type-aware dispatch (variant visit)
- Enforcing that algorithm selection is only permitted while the active mode is stopped (Idle or
  Ready) and has no NVM work outstanding. Disabling the motor alone is not enough
- Propagating motor model parameters from the online RLS estimators to the newly selected controller
  immediately after selection
- Persisting the active algorithm identifier for each loop to non-volatile memory upon each selection
- Restoring the persisted algorithm identifiers at boot and re-configuring the controllers from NVM
  before the first Enable command
- Exposing algorithm selection to the CAN interface
- Holding the operator's tuning settings for every loop, validating them, applying them to the running
  controllers and persisting them

---

## Component Details

### Part A — Algorithm Enumeration

Each of the three FOC loops has an independent enumeration of available algorithm choices.

Each loop has its own independent algorithm enumeration. An algorithm is only valid for the loop it
is listed under; there is no sharing of algorithm identifiers across loops.

**Current loop** — executes at 20 kHz in the FOC ISR:

| Algorithm     | Description                                             |
|---------------|---------------------------------------------------------|
| PID           | Incremental PI baseline                                 |
| Decoupled PID | PI plus cross-coupling and back-EMF feedforward         |
| Deadbeat      | One-step or two-step predictive voltage inversion       |
| Sliding-mode  | Robust switching control with boundary-layer saturation |

**Speed loop** — executes at 1 kHz in the low-priority handler:

| Algorithm | Description                                                        |
|-----------|--------------------------------------------------------------------|
| PID       | Incremental PI baseline                                            |
| LQI       | DARE-computed state-feedback with integral augmentation            |
| ADRC      | Extended-state observer + active disturbance cancellation          |
| Two-DOF   | Reference pre-filter + PI; decoupled tracking and stiffness tuning |

**Position loop** — executes at 1 kHz in the low-priority handler:

| Algorithm | Output            | Description                                                  |
|-----------|-------------------|--------------------------------------------------------------|
| PID       | Speed reference   | Incremental PI on the wrapped position error                 |
| Cascade P | Speed reference   | Industry-standard P position → speed loop; single gain       |
| LQR       | Current reference | DARE-computed state feedback on (θ, ω)                       |
| LQI       | Current reference | LQR with position integral augmentation                      |
| Two-DOF   | Speed reference   | Reference pre-filter + PI; tracking and stiffness tune apart |

Each position algorithm declares whether it produces a speed reference or a current reference.
A speed reference runs through the existing speed and current loops unchanged. A current
reference bypasses the speed loop and feeds the current loop directly. The reason is that the state
feedback laws already regulate speed as part of their own state vector. Running them on top of
a speed loop would stack two regulators on the same state.

The enumeration for each loop is fixed at build time. The default for all loops at first boot is PID.

---

### Part B — Heap-Free Variant Storage

All concrete controller instances for a given loop are held simultaneously in a single fixed-size
discriminated union. The union is type-safe and tracks which alternative is currently active. Only the
active alternative is live at any time; inactive alternatives exist as constructed but dormant objects.

Switching the active algorithm constructs the new controller in place inside the union, destroying the
previous one, with no dynamic memory allocation. The total storage required is the size of the largest
concrete controller in the set, determined at build time.

This pattern is identical to the one that the control-mode selector already uses to switch between the
Torque, Speed, and Position control modes.

```mermaid
graph TD
    ACTIVE["Active algorithm identifier"] --> VAR
    VAR["Discriminated Union\n(fixed-size storage, one per loop)"]
    VAR --> PID["PID\n(dormant or active)"]
    VAR --> DPID["Decoupled PID\n(dormant or active)"]
    VAR --> DB["Deadbeat\n(dormant or active)"]
    VAR --> SMC["Sliding-mode\n(dormant or active)"]
    note["Current-loop shown;\nSpeed and Position\nunions are separate"]
```

---

### Part C — Hot-Path Dispatch via Type-Aware Visit

The per-sample computation runs at 20 kHz in the current-loop ISR. It must not use indirect dispatch
through a virtual base-class pointer, because this prevents the compiler from inlining and optimising
the critical arithmetic.

Dispatch is performed by visiting the discriminated union. The visitor examines the stored type tag
and jumps directly to the concrete implementation. This allows the compiler to devirtualize the call
and inline the arithmetic. The resulting machine code is equivalent to a switch table with a
direct function body inlined at each case, not a vtable indirection. There is no allocation and
no heap touch in this path.

The visit is the only place where the ISR starts the per-sample computation. All controller-specific
setup, gain computation, and model updates occur off the hot path, in the configuration step.

```mermaid
flowchart TD
    ISR["FOC ISR\n20 kHz"] --> VISIT["Visit union\n(tag check → jump)"]
    VISIT -->|"tag = PID"| PID_COMPUTE["PID computation"]
    VISIT -->|"tag = Decoupled PID"| DPID_COMPUTE["Decoupled PID computation"]
    VISIT -->|"tag = Sliding-mode"| SMC_COMPUTE["Sliding-mode computation"]
    PID_COMPUTE --> OUT["Vd, Vq\noutput"]
    DPID_COMPUTE --> OUT
    SMC_COMPUTE --> OUT
```

---

### Part D — State Gating

Algorithm selection is a configuration-time operation, not a run-time one. It is only permitted while
the active mode's lifecycle state machine:

- is **stopped** (Idle or Ready)
- has no asynchronous work outstanding, including any write to the shared non-volatile memory

A request arriving while the motor is Enabled, Calibrating or in Fault, or while such a write is outstanding, is
rejected immediately with *busy*. The request does not alter the active algorithm or any controller state.

The guard is the same one that the control-mode selector applies to mode changes
([state-machine.md](state-machine.md) C2b). The cascades' own refusal while enabled remains
underneath it.

```mermaid
stateDiagram-v2
    [*] --> Idle
    Idle --> Selecting : SelectAlgorithm\n(stopped, no pending NVM work)
    Selecting --> Configured : Construct in place\n→ Configure\n→ Reset\n→ Persist to NVM
    Configured --> Idle : Done
    Idle --> Rejected : SelectAlgorithm\n(enabled, calibrating,\nfaulted, or NVM busy)
    Rejected --> Idle : Return busy
```

On a successful selection, the sequence is:
1. Construct the new controller in place in the union (destroying the previous one).
2. Update the active algorithm identifier.
3. Configure the new controller with the current motor model parameter snapshot from RLS.
4. Reset the new controller's internal integrators and observer state to zero.
5. Persist the algorithm identifier to NVM.

Step 4 (Reset) ensures the controller starts from a clean state regardless of what state the motor
or the previous controller was in.

---

### Part D2 — Design Feasibility for the Position State Feedback Laws

The position plant is a near double integrator, which makes its discrete Riccati solve far more
fragile than the first-order speed plant. Solved on the raw state $(\theta, \omega)$ at a 1 kHz
outer rate it does not converge at all in single precision. Three conditioning measures make it
tractable:

1. **Time-scaled state.** The design runs on $(\theta,\ \omega T_s)$ rather than
   $(\theta,\ \omega)$, so the state matrix becomes
   $A = \begin{bmatrix} 1 & 1 \\ 0 & 1 - \tfrac{B_f}{J} T_s \end{bmatrix}$
   with every entry near unity.
2. **Normalised input.** The input matrix is fixed at $B = [0\ \ 1]^T$ by folding the actuator
   authority $\tfrac{K_t}{J} T_s^2 I_{max}$ into a scalar applied to the resulting command. The
   Riccati recursion therefore never sees the motor's torque scale.
3. **Bandwidth-derived effort weight.** $R = 1 / (\omega_{bw} T_s)^2$, with $\omega_{bw} T_s$
   clamped to $[10^{-3},\ 0.5]$. This makes settling time scale as $2 / \omega_{bw}$ seconds
   with roughly 4 % overshoot across four decades of bandwidth. Thus the bandwidth remains the single
   aggressiveness knob that it is for every other loop.

The state weights are shape knobs only. The position error weight anchors the cost at one. The
remaining weights enter as ratios against it, clamped to $[10^{-3},\ 10^3]$. Anchoring matters
for more than conditioning. If the position entry of $Q$ can reach zero, the cost stops penalising
the integrator state. The recursion then has no stabilising solution to find.

These measures shrink but do not eliminate non-convergence. Therefore every Riccati design uses the
fallible design step, which reports a failure, in preference to the design step that aborts. Feasibility
is part of the selection rule rather than an afterthought:

- The selectability check runs the actual Riccati solve for LQR and LQI. A
  selection whose design does not converge returns *invalidParameters* and **leaves the
  previously active algorithm running**. The motor thus never ends up holding a silently dead loop.
- A change of the position tunings is refused outright while the motor is enabled, with *busy*. A live
  motor is not a safe place to redesign the law that is holding it.
- When disabled, a change of the position tunings is revalidated against the active algorithm. The
  change is rejected if the design fails, and the last accepted gains stay live.

This is why a change of the position tunings returns a selection result, but a change of the current
tunings returns none. The current loop derives its gains algebraically and cannot fail. A change of the
speed tunings returns a selection result as well. Its LQI law solves the same kind of Riccati equation.
With the operator's weights (Part H), it does not converge everywhere in their range. At the lowest
bandwidths, for instance, the effort weight makes the iteration too slow to settle. Thus the speed LQI
law uses the fallible design step, and its feasibility is part of the selectability check. A setting
that it cannot be designed with is refused and leaves the running law as it was. Before the settings
existed, the speed law aborted on a design that did not converge; it never stops the drive that way now.

The general integral-augmented LQI design of the numerical toolbox now offers a fallible design step. The LQI
position law still does not use it. It augments the plant with $C \cdot (-T_s)$, which
reintroduces the sample period into the integral row and undoes the time scaling above. At a 1 kHz
outer rate, that row is three orders of magnitude smaller than the rest of the matrix and the solve
stops converging. The augmentation is therefore written out explicitly in the scaled coordinates. There,
the integral state simply accumulates the position deviation per sample. A three-state, single-input
LQR design with the fallible design step solves it.

---

### Part E — Motor Model Parameter Flow

When an algorithm is selected, it is immediately configured using the most recent snapshot of the
motor model parameters. The parameters are drawn from two sources:

- **Electrical parameters** ($R_s$, $L_s$, $\psi_f$, $V_{dc}$, pole pairs): from the electrical RLS
  identification service, as set by the calibration sequence.
- **Mechanical parameters** ($J$, $B_f$, $K_t$): from the mechanical RLS identification service,
  available after the speed/position calibration phase.

The configuration call is a one-time operation that computes all gains and pre-computed matrices
(e.g., DARE solution for LQR/LQI) before the controller becomes active. The ISR then executes
only the pre-computed gain application.

If the RLS estimators produce updated parameter estimates during operation (continuous identification
mode), the active controllers are not automatically reconfigured. Reconfiguration with updated
parameters requires a new SelectAlgorithm request (or an explicit reconfiguration from the current
parameters), which requires the motor to be disabled.

```mermaid
flowchart LR
    ELEC_RLS["Electrical RLS\nRs, Ls, ψf"] --> PARAMS["Motor model\nsnapshot"]
    MECH_RLS["Mechanical RLS\nJ, Bf, Kt"] --> PARAMS
    PARAMS --> SELECT["SelectAlgorithm\n(off hot path)"]
    SELECT --> CONFIGURE["Configure controller\n(gain computation)"]
    CONFIGURE --> ISR["ISR hot path\n(gain application only)"]
```

---

### Part F — Command Line

The motor application has no command line ([service-cli.md](service-cli.md), Part A). Algorithms are
selected and queried over CAN alone (Part G). A refused selection reports its selection result in the
CAN answer, so a client always learns why it was refused.

---

### Part G — CAN Interface

From contract 2.1, the FOC motor category carries algorithm selection and the tuning settings
(the e-foc-protocol wire contract, Part A). SelectAlgorithm names a loop and an algorithm of that loop.
It is refused with *invalidState* unless the active mode is stopped (Idle or Ready). It is refused with
*busy* while work is outstanding (Part D), and with *modeMismatch* when the active mode does not run
that loop. It is refused with *invalidParameters* when the algorithm cannot be designed from the motor
model it would run on (Part H). QueryAlgorithms reports the algorithm in force for every loop. A loop
that the active mode does not run reports the identifier stored for it.

Over CAN, a selection is acknowledged once its identifier has been stored. A client thus never reads
"accepted" for a choice the next power cycle would lose.

Each tuning setting is a numbered parameter that SetParameter writes and QueryParameter reads.
The settings follow the same gate as a selection and are kept per loop, not per algorithm. All
algorithms of a loop share the record of that loop, and each reads the fields it uses.

---

### Part H — Required Parameters Per Controller

Each controller algorithm has specific parameter dependencies. These dependencies determine what must
be available before that algorithm can be selected, and who is responsible for providing each value.

#### Parameter Sources

Parameters come from four distinct sources with different availability windows:

| Source                     | Parameters                                                      | Available after                 |
|----------------------------|-----------------------------------------------------------------|---------------------------------|
| Motor datasheet (static)   | Pole pairs $p$, flux linkage $\psi_f$, peak current $I_{q,max}$ | Before any run                  |
| Bus measurement            | $V_{dc}$                                                        | At boot                         |
| Electrical RLS calibration | $R_s$, $L_s$                                                    | After electrical identification |
| Mechanical RLS calibration | $J$, $B_f$, $K_t = \tfrac{3}{2} p \psi_f$                       | After mechanical identification |

$\psi_f$ is the only datasheet value not directly observable by the RLS estimators. If unavailable from
the datasheet, it can be derived from the rated torque constant: $\psi_f = K_{t,rated} \cdot 2/(3p)$.

$V_{dc}$ is measured at boot and normalises the gains from then on. The gains do not follow later bus changes; the
cascade scales its output to the measured bus instead ([foc-torque.md](foc-torque.md), Bus Voltage Tracking).

#### Per-Algorithm Parameter Requirements

**Current loop:**

| Parameter                     |           PID            |      Decoupled PID       |         Deadbeat         |       Sliding-mode        |
|-------------------------------|:------------------------:|:------------------------:|:------------------------:|:-------------------------:|
| $R_s$, $L_s$ (electrical RLS) |         Required         |         Required         |     Required (tight)     |         Required          |
| $\psi_f$ (datasheet)          |       Not required       |  Required — back-EMF FF  |  Optional — back-EMF FF  |  Required — back-EMF FF   |
| $V_{dc}$                      | Required — normalisation | Required — normalisation | Required — normalisation | Required — normalisation  |
| $I_{q,max}$                   |     For output clamp     |     For output clamp     |        For clamp         | For switching gain sizing |

Deadbeat requires the tightest RLS convergence. Its back-EMF feedforward uses $\psi_f$ when it is
known, and the voltage it leaves wrong is estimated and removed at the loop's bandwidth (REQ-CTL-001).

Sliding-mode applies the same decoupling feedforward as Decoupled PID, and for the same reason. Its
sliding surface is designed on the decoupled per-axis RL plant, so the cross-coupling and the
back-EMF are disturbance to it. Sizing the switching gain to reject them outright is not viable.
At 1000 rad/s electrical on a 0.01 Wb rotor, the back-EMF alone is several times the authority the
default gain commands. Raising the gain that far would put the boundary-layer ratio outside the
range in which the error map contracts. Feeding them forward leaves the switching term the residue
it is sized for.

**Speed loop:**

| Parameter                   |     PID      |          LQI          |          ADRC          |   Two-DOF    |
|-----------------------------|:------------:|:---------------------:|:----------------------:|:------------:|
| $J$, $B_f$ (mechanical RLS) | Not required | Required — DARE plant | Required — $b_0=K_t/J$ | Not required |
| $K_t$ (derived)             | Not required |       Required        |        Required        | Not required |
| $I_{q,max}$                 |  For clamp   |  Required — R weight  |       For clamp        |  For clamp   |

ADRC is the most forgiving: $b_0$ tolerates ±50% error. Two-DOF and PID require no mechanical
RLS and are available as soon as electrical calibration completes.

**Position loop:**

| Parameter                   |     PID      |    Cascade P    |         LQR         |         LQI         |   Two-DOF    |
|-----------------------------|:------------:|:---------------:|:-------------------:|:-------------------:|:------------:|
| $J$, $B_f$ (mechanical RLS) | Not required |  Not required   |      Required       |      Required       | Not required |
| $K_t$ (derived)             | Not required |  Not required   |      Required       |      Required       | Not required |
| $I_{q,max}$                 |  For clamp   | Speed-loop dep. | Required — R weight | Required — R weight |  For clamp   |

#### Tuning Knobs (design choices, not estimated)

Each loop exposes one tuning record shared by all of its algorithms: a single closed-loop bandwidth
plus a small set of law-specific weights. The record is not estimated — it encodes the operator's
performance intent, and each algorithm reads only the fields that apply to it. Gains are always
derived from the bandwidth and the motor model, never supplied per axis. The tables list which
algorithm reads each field, as the code designs them.

**Current loop:**

| Knob             | Default   | Consumed by                                                   |
|------------------|-----------|---------------------------------------------------------------|
| Bandwidth        | automatic | PID, Decoupled PID, Sliding-mode, Deadbeat (voltage estimate) |
| Switching gain   | 0.2 A     | Sliding-mode                                                  |
| Boundary layer   | 0.5 A     | Sliding-mode                                                  |
| Two-step variant | off       | Deadbeat                                                      |

The sliding-mode error map inside the boundary layer contracts only while the switching gain stays
below the boundary layer. The ratio of the two is therefore bounded by design. This is why the back-EMF is
handled by feedforward rather than by a larger switching gain. It is also why a setting that would bring
the switching gain to the boundary layer is refused rather than stored.

**Stability limit.** With one period of duty delay, the current loop oscillates once its gain per sample
reaches 1. A setting or a selection beyond these limits is refused with *invalidParameters*. Here $T_s$ is
the control period:

| Algorithm          | Limit                                                              | At 20 kHz                                 |
|--------------------|--------------------------------------------------------------------|-------------------------------------------|
| PID, Decoupled PID | $\omega_{bw} T_s \le 0.75$                                         | 15000 rad/s                               |
| Sliding-mode       | $1 - e^{-\omega_{bw} T_s} + K_{sw}/\phi \le 0.9$                   | gain 0.31 A at 6283 rad/s and layer 0.5 A |
| Deadbeat           | none: the bandwidth sets only the voltage estimate                 | none                                      |

An uncalibrated drive accepts a setting without this check. The check then runs when the motor model is
applied. A drive that already stores a setting beyond the limit runs the loop at its automatic tuning.

**Speed loop:**

| Knob                     | Default   | Consumed by             |
|--------------------------|-----------|-------------------------|
| Bandwidth                | automatic | PID, LQI, ADRC, Two-DOF |
| Speed error weight       | 1.0       | LQI                     |
| Integral weight          | 0.1       | LQI                     |
| Observer bandwidth ratio | 5.0       | ADRC                    |
| Reference time constant  | 5.3 ms    | Two-DOF                 |

**Position loop:**

| Knob                    | Default   | Consumed by                       |
|-------------------------|-----------|-----------------------------------|
| Bandwidth               | automatic | PID, Cascade P, LQR, LQI, Two-DOF |
| Position error weight   | 1.0       | LQR, LQI                          |
| Speed error weight      | 0.1       | LQR, LQI                          |
| Integral weight         | 0.05      | LQI                               |
| Reference time constant | 53 ms     | Two-DOF                           |

Two-DOF on both outer loops derives its feedback part from the same bandwidth as the corresponding
PID law. It adds only the reference pre-filter time constant on top. The position PID law has one
knob, its bandwidth. Its integral zero and reference weight are design constants
([position-loop-pid.md](../theory/position-loop-pid.md)), so the weights do not reach it.

**Bandwidth limit.** An outer loop refuses a bandwidth that its sample rate cannot support, with
*invalidParameters*. The limit is on bandwidth times sample period:

| Loop     | Algorithm    | Limit (rad per sample) | At 1 kHz   |
|----------|--------------|------------------------|------------|
| Speed    | PID, Two-DOF | 0.5                    | 500 rad/s  |
| Speed    | ADRC         | 1.0                    | 1000 rad/s |
| Position | all          | 0.2                    | 200 rad/s  |

The speed LQI needs no limit: its design stops at 0.5 rad per sample by itself. Beyond these limits the loop
oscillates on the reference motors with one period of duty delay. A drive that already stores a higher
bandwidth runs the loop at the default of the tuning record.

**Automatic bandwidth.** A bandwidth that the operator has not set is *automatic*: the firmware keeps
deriving it. The current loop derives it from the PWM rate (a fifteenth of the switching frequency).
The speed loop uses 100 rad/s, and the position loop 2π·3 rad/s. The automatic current loop is also limited by the
current-sensor noise the calibration measured. It is held below the bandwidth at which its proportional gain, L·ω,
turns that noise into 0.08 V RMS of commanded voltage. Its lower bound is 1885 rad/s, ten times the 2π·30 Hz speed
bandwidth of the tuning record's defaults. That is 19 times the automatic speed loop (REQ-CTL-006). On
the reference board, the sense chain carries 38.5 mA RMS of noise. At the PWM-derived 8378 rad/s, that
became 0.40 V of voltage noise and an audible hiss. The hiss was gone at 0.08 V. A record that holds no
noise measurement keeps the PWM-derived value.

The calibration record holds no current-loop bandwidth: the automatic one is always the derivation
above, and the operator's current-loop bandwidth setting replaces it. The record does hold a
speed-loop bandwidth. A value in the acceptable range there is used instead of the speed loop's
derivation. It is not measured: the mechanical identification writes a fixed 100 rad/s into it, the value
the derivation gives anyway. The bandwidth is therefore a performance choice, not a motor property
([closed-loop-control.md](../theory/closed-loop-control.md) §8).

Setting a bandwidth replaces the derivation until it is set back to automatic. A drive whose settings
were never touched therefore runs exactly the loops it ran before the settings existed.

**Persistence and application.** The settings of all three loops are one operator record, kept in
the configuration record ([service-nvm.md](service-nvm.md)) and restored at boot. They are written into the
running controllers whenever the active mode reaches Ready, after the selection restore of
Part I. They are also written whenever a setting or a motor parameter changes while it is stopped. The reason is
that applying a motor model re-derives the tunings from it. An online recalibration ([online-recalibration.md](online-recalibration.md)) applies a motor
model the same way and writes them again after it, so the bandwidths it keeps are the operator's. Calibration in progress keeps the bandwidths its own
identification steps need; the operator's record returns with the Ready that ends it. A setting
is validated against the active algorithm before it is stored. A position LQR or LQI design that
does not converge is refused. So is an outer-loop bandwidth beyond its limit (Part H). So is a switching gain at
or above the boundary layer. A refusal leaves the running law and the stored record as they were.

#### Readiness Gate per Algorithm

The selection guard (Part D) enforces not only the stopped-and-not-busy check but also a
parameter-readiness check. Attempting to select an algorithm whose required parameters are not yet
available returns *invalidParameters* rather than *ok*.

```mermaid
flowchart TD
    REQ["SelectAlgorithm(algo)"] --> GATENABLED{"Stopped &\nno pending\nNVM work?"}
    GATENABLED -- no --> BUSY["Return busy"]
    GATENABLED -- yes --> GATEPARAMS{"Required\nparams\navailable?"}
    GATEPARAMS -- no --> INVALID["Return invalidParameters"]
    GATEPARAMS -- yes --> CONSTRUCT["Construct + Configure + Reset + Persist"]
    CONSTRUCT --> OK["Return ok"]
```

The readiness state for each parameter source is:

| Source                           | Readiness condition                                                           |
|----------------------------------|-------------------------------------------------------------------------------|
| Datasheet params ($p$, $\psi_f$) | Set during motor configuration before calibration                             |
| Electrical RLS                   | Calibration sequence reached and completed the electrical identification step |
| Mechanical RLS                   | Calibration sequence reached and completed the mechanical identification step |

Current-loop algorithms (Decoupled PID, SMC) become selectable after electrical identification.
Speed and position algorithms (LQI, ADRC, LQR) additionally require mechanical identification.

---

### Part I — NVM Persistence

The active algorithm identifier for each loop is stored as three additional fields in the existing
configuration record, beside the default control mode. On boot:

1. NVM is read and validated.
2. If valid, the persisted algorithm identifiers are loaded and used to configure each loop's
   controller using the also-persisted motor model parameters.
3. If invalid (first boot, CRC mismatch), the default (PID for all loops) is used and written.

Restoration is driven by the state machine's transition into Ready, not by construction of the
control mode. The motor model only reaches the loops when the calibration record has been applied.
This happens asynchronously after the NVM read completes. Applying the persisted identifiers any
earlier would reject every model-dependent algorithm (deadbeat, decoupled PID, speed LQI, speed
ADRC, position LQR, position LQI).

Two failure kinds are distinguished when a persisted identifier cannot be activated:

| Failure                                                     | Effect on the configuration record                            |
|-------------------------------------------------------------|---------------------------------------------------------------|
| Byte out of enum range, or names no algorithm for that loop | Corrected to the active algorithm — the record is meaningless |
| Valid algorithm, not selectable yet (*invalidParameters*)   | Preserved, and retried on the next entry to Ready             |

The non-volatile memory serves one write at a time and answers a concurrent one with *busy*. A
selection's write that comes back busy is retried after a short delay until it lands. While it or
any other write to that memory is outstanding, selections, mode changes and calibration are refused
with *busy* ([state-machine.md](state-machine.md) C2a).

The operator's tuning record is stored in the same configuration record, beside the identifiers,
and is restored with them. Part H describes when it is applied.

The persistence ensures that an operator who selects ADRC for the speed loop does not need to
repeat the selection after every power cycle. The motor state machine will transition directly to
Ready with the previously selected algorithms active, ready to enable.

---

## Interfaces

### Provided

| Interface                       | Purpose                                                                            | Contract                                                                       |
|---------------------------------|------------------------------------------------------------------------------------|--------------------------------------------------------------------------------|
| Current-loop selection          | Selects the active current-loop controller by identifier                           | *busy* unless stopped with no pending work (Part D). Immediate if *ok*.        |
| Speed-loop selection            | Selects the active speed-loop controller by identifier                             | As above.                                                                      |
| Position-loop selection         | Selects the active position-loop controller by identifier                          | As above.                                                                      |
| Active current-loop algorithm   | Returns the identifier of the active current-loop algorithm                        | Always a valid identifier. Never blocks.                                       |
| Active speed-loop algorithm     | Returns the identifier of the active speed-loop algorithm                          | As above.                                                                      |
| Active position-loop algorithm  | Returns the identifier of the active position-loop algorithm                       | As above.                                                                      |
| Current-loop computation        | Dispatches to the active current controller for one sample                         | At 20 kHz from the ISR. Zero heap. No virtual dispatch.                        |
| Speed-loop computation          | Dispatches to the active speed controller for one sample                           | At 1 kHz from the low-priority handler.                                        |
| Position-loop computation       | Dispatches to the active position controller for one sample                        | At 1 kHz from the low-priority handler.                                        |
| Reconfiguration from parameters | Applies the latest RLS snapshot to the active controllers, same algorithm          | Motor must be disabled.                                                        |
| Loop tunings                    | Replaces the operator's tuning record of one loop                                  | Stopped, loop in the active mode, design feasible; applied and stored if *ok*. |
| Effective loop tunings          | Returns a loop's record, with an automatic bandwidth resolved to the derived value | Never blocks.                                                                  |

### Required

| Interface             | Purpose                                                                | Contract                                                                       |
|-----------------------|------------------------------------------------------------------------|--------------------------------------------------------------------------------|
| Motor enabled state   | Tells whether the motor state machine is in the Enabled state          | Enforces the selection guard. Callable from outside the ISR.                   |
| Electrical parameters | Gives the RLS estimate of $R_s$, $L_s$, $\psi_f$, $V_{dc}$, pole pairs | Read during a selection and a reconfiguration.                                 |
| Mechanical parameters | Gives the RLS estimate of $J$, $B_f$, $K_t$                            | Read during a selection and a reconfiguration of the speed and position loops. |
| NVM write             | Persists the algorithm identifiers to non-volatile memory              | Once per successful selection. Must not block the hot path.                    |
| NVM read              | Reads the persisted algorithm identifiers at boot                      | During boot initialization, before any Enable.                                 |

---

## Data Model

| Entity                  | Field                   | Type / Unit             | Range                                            | Notes                                                            |
|-------------------------|-------------------------|-------------------------|--------------------------------------------------|------------------------------------------------------------------|
| Current-loop algorithm  | identifier              | 8-bit unsigned          | PID, Decoupled PID, Deadbeat, Sliding-mode       | Selectable current-loop strategy                                 |
| Speed-loop algorithm    | identifier              | 8-bit unsigned          | PID, LQI, ADRC, Two-DOF                          | Selectable speed-loop strategy                                   |
| Position-loop algorithm | identifier              | 8-bit unsigned          | PID, Cascade P, LQR, LQI, Two-DOF                | Selectable position-loop strategy                                |
| Position output kind    | identifier              | 8-bit unsigned          | speed reference, current reference               | Declares whether a position law drives the speed or current loop |
| Selection result        | identifier              | 8-bit unsigned          | ok, busy, invalidAlgorithm, invalidParameters    | Result of a selection                                            |
| Motor model             | $R_s$                   | Ohm (float)             | > 0                                              | From electrical RLS                                              |
| Motor model             | $L_s$                   | Henry (float)           | > 0                                              | From electrical RLS                                              |
| Motor model             | $\psi_f$                | Weber (float)           | > 0                                              | From alignment calibration                                       |
| Motor model             | pole pairs              | 8-bit unsigned          | ≥ 1                                              | Motor constant                                                   |
| Motor model             | $V_{dc}$                | Volt (float)            | > 0                                              | Measured at boot                                                 |
| Motor model             | current-loop rate       | Hertz (32-bit unsigned) | > 0                                              | $1/T_s^i$; required to discretize the plant for Deadbeat and SMC |
| Motor model             | $J$                     | kg·m² (float)           | > 0                                              | From mechanical RLS                                              |
| Motor model             | $B_f$                   | N·m·s/rad (float)       | ≥ 0                                              | From mechanical RLS                                              |
| Motor model             | $K_t$                   | N·m/A (float)           | > 0                                              | Derived from $\psi_f$ and pole pairs                             |
| Configuration record    | current-loop algorithm  | 8-bit unsigned          | 0–255                                            | Validated on load; invalid → default (PID)                       |
| Configuration record    | speed-loop algorithm    | 8-bit unsigned          | 0–255                                            | As above                                                         |
| Configuration record    | position-loop algorithm | 8-bit unsigned          | 0–255                                            | As above                                                         |
| Calibration record      | speed-loop bandwidth    | rad/s (float)           | ≥ 0                                              | Not measured: mechanical identification writes a fixed 100 rad/s |
| Configuration record    | loop tunings            | per knob                | [service-can.md](service-can.md) parameter table | Operator's settings; a bandwidth of 0 is automatic               |

---

## State Machine

The controller selection component has no states of its own — it is stateless except for the
union's active alternative and the active algorithm identifiers. Its behaviour is governed entirely by the
motor state machine's current state (Part D). The state is either stopped with no pending NVM work, or enabled,
calibrating, faulted, or NVM-busy.

The sequence on a successful algorithm selection:

```mermaid
sequenceDiagram
    participant Client as CAN client
    participant Selector as Controller selector
    participant StateMachine as Motor state machine
    participant NVM

    Client->>Selector: select speed algorithm (LQI)
    Selector->>StateMachine: motor enabled?
    StateMachine-->>Selector: no
    Selector->>Selector: construct speed LQI in place
    Selector->>Selector: configure from mechanical parameters
    Selector->>Selector: reset
    Selector->>NVM: write speed-loop algorithm = LQI
    NVM-->>Selector: ok
    Selector-->>Client: ok
```

The sequence on a rejected selection (motor enabled):

```mermaid
sequenceDiagram
    participant Client as CAN client
    participant Selector as Controller selector
    participant StateMachine as Motor state machine

    Client->>Selector: select speed algorithm (ADRC)
    Selector->>StateMachine: motor enabled?
    StateMachine-->>Selector: yes
    Selector-->>Client: busy
```

Boot restoration sequence:

```mermaid
sequenceDiagram
    participant Boot
    participant Selector as Controller selector
    participant NVM
    participant StateMachine as Motor state machine

    Boot->>Selector: initialize
    Selector->>NVM: read
    NVM-->>Selector: current = Decoupled PID, speed = ADRC, position = PID
    NVM-->>StateMachine: calibration record
    StateMachine->>Selector: configure with motor model
    StateMachine->>Selector: Ready reached
    Selector->>Selector: construct current Decoupled PID in place
    Selector->>Selector: configure from electrical parameters
    Selector->>Selector: construct speed ADRC in place
    Selector->>Selector: configure from mechanical parameters
    Selector->>Selector: construct position PID in place
    Selector->>Selector: configure from mechanical parameters
    Selector-->>StateMachine: restored
```

---

## Block Diagram

```mermaid
graph TD
    CAN["CAN bridge"] -->|SelectAlgorithm| SEL["Controller selector\n(per loop)"]
    NVM["NVM\nconfiguration record"] <-->|persist / restore| SEL
    ELEC["Electrical RLS"] -->|Rs, Ls, ψf| SEL
    MECH["Mechanical RLS"] -->|J, Bf, Kt| SEL
    SEL -->|"construct in place + configure"| UNION["Discriminated Union\n(fixed storage)"]
    UNION -->|visit dispatch| TORQUE["Current Loop\nFOC ISR"]
    UNION -->|visit dispatch| SPEED["Speed Loop\nlow-priority handler"]
    UNION -->|visit dispatch| POSITION["Position Loop\nlow-priority handler"]
    SM["Motor state machine"] -->|motor-enabled guard| SEL
```

---

## Constraints & Limitations

| Constraint                     | Value / Description                                                                       |
|--------------------------------|-------------------------------------------------------------------------------------------|
| Heap allocation                | Zero. All controller instances reside in fixed-size, statically-allocated storage.        |
| Hot-path virtual dispatch      | None. The visit dispatch inlines directly to concrete implementations.                    |
| Selection while not stopped    | Rejected (Part D) with *busy*; no state change.                                           |
| Current loop cycle overhead    | On the reference board, the visit dispatch adds ≤ 10 cycles versus a direct call.         |
| Maximum number of algorithms   | Fixed at build time by the union's list of alternatives. A new algorithm needs a rebuild. |
| NVM write latency              | The NVM write occurs synchronously after selection; the motor stays disabled meanwhile.   |
| Parameter staleness            | Controllers keep the RLS snapshot of the selection time. See below.                       |
| Mechanical parameters required | Speed and position algorithms need the mechanical RLS identification. See below.          |
| DARE numerical stability       | An ill-conditioned plant returns *invalidParameters*. See below.                          |

Controllers are configured with the RLS snapshot at selection time. They are not automatically updated
if the RLS estimates change during operation.

Speed and position algorithm configuration requires that the mechanical RLS identification has been
completed. A selection of LQI or LQR before mechanical calibration is done gives *invalidParameters*.

For extremely large inertia ($B_d \to 0$) or zero viscous friction ($A_d \to 1$), the DARE solution can
be ill-conditioned. A controllability pre-check runs before the solve. An ill-conditioned system returns
*invalidParameters*.
