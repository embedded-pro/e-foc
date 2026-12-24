---
title: "FOC Position Control"
type: design
status: draft
version: 0.6.3
component: foc-position
date: 2026-12-24
---

| Field     | Value                |
|-----------|----------------------|
| Title     | FOC Position Control |
| Type      | design               |
| Status    | draft                |
| Version   | 0.6.3                |
| Component | foc-position         |
| Date      | 2026-12-24           |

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
- Executing the FOC cascade:
  - an outermost position loop and a middle speed loop, both at 1 kHz within the same low-priority interrupt call
  - the innermost current control loop (20 kHz)
- Regulating rotor mechanical position to a commanded setpoint in radians:
  - in linear mode, a multi-turn angle from the position zero
  - in circular mode, an angle within the turn
- Counting turns while it drives the rotor (Multi-Turn Position):
  - taking the count from the position tracker when it starts
  - handing it back when it stops
- Dispatching to the selected position algorithm and routing its output:
  - to the speed loop
  - for the state feedback laws, straight to the current loop
- Estimating rotor angular velocity from consecutive mechanical angle samples (same wrap-around compensation as speed control) for the middle loop
- Resetting the position, speed and current controller state on Enable / Disable
- Accepting a position setpoint in mechanical radians and propagating all derived setpoints through the cascade
- Reporting, through the drive, when the rotor has settled on its setpoint (Target Reached)
- Keeping the reference, and the way the rotor takes to it, within the software position limits when they are set

---

## Component Details

### Three-Loop Cascade Architecture

Position control extends the speed control design by adding a third outermost loop. All three loops share the same low-priority interrupt trigger. The outer two loops execute sequentially within a single call of it. The innermost loop executes in the high-priority 20 kHz ISR.

| Loop        | Rate   | Context                | Input                      | Output                 |
|-------------|--------|------------------------|----------------------------|------------------------|
| Inner loop  | 20 kHz | High-priority FOC ISR  | Phase currents, θm         | PWM duty cycles        |
| Middle loop | 1 kHz  | Low-priority interrupt | θm from last inner cycle   | Iq setpoint (Ampere)   |
| Outer loop  | 1 kHz  | Low-priority interrupt | θm (position), position SP | Speed setpoint (rad/s) |

The position loop fires **before** the speed loop within the same low-priority interrupt call. This ensures that the speed PID immediately consumes the speed setpoint that the position PID writes, in the same interrupt invocation. This keeps both derived setpoints in step.

```mermaid
graph TB
    PSP["Position Setpoint\n(Radians)"] --> PPID["Position PID\n1 kHz (first)"]
    APOS["Actual Position\nθm (Radians)"] --> PPID
    PPID -->|"Speed Setpoint\n(rad/s)\nclamped ±bandwidth·π rad/s"| SPID["Speed PID\n1 kHz (second)"]
    AV["Estimated Angular\nVelocity Δθ/Δt"] --> SPID
    SPID -->|"Iq Setpoint\n(Ampere)"| CPID["Current PIDs\nInner loop 20 kHz"]
    ZERO["Id Setpoint = 0 A"] --> CPID
    PHASES["Phase Currents\nIa, Ib, Ic"] --> CPID
    ANGLE["θm from Encoder"] --> CPID
    ANGLE --> AV
    ANGLE --> APOS
    CPID --> DUTY["PWM Duty Cycles\nDa, Db, Dc"]
```

### Outer Loop — Selectable Position Law

The position error is the difference between the reference and the measured position θ. In linear mode, the default, θ is the multi-turn position and the difference is plain. The rotor therefore takes the direct way however many turns away the reference is. In circular mode θ is the angle within the turn θm. Without software position limits, the law folds the difference into [−π, π]. A move across the encoder seam therefore takes the shorter way round rather than most of a turn backwards (Multi-Turn Position).

The position controller selection holds every position algorithm without heap allocation. It dispatches to the active one without an indirect call, exactly as the current and speed loops do. Each algorithm declares the kind of output it produces:

- **Speed reference** (PID, Cascade P, Two-DOF): the value is written as the speed setpoint. The speed loop runs immediately afterwards in the same callback, as it always has.
- **Current reference** (LQR, LQI): the speed loop is skipped entirely and the value becomes the q-axis current setpoint directly. These laws carry ω in their own state vector and already regulate it. Running them on top of a speed loop would stack two regulators on the same state.

The speed-reference laws saturate at one loop bandwidth of speed per π radians of error. The current-reference laws clamp to ± I_max, or to the lower limit that the overload or winding-temperature protection sets ([fault-supervision.md](fault-supervision.md), Parts I and K). While that clamp is active, LQI holds its integral state against an error that drives the command further out. An error of the other sign unwinds it.

See [controller-selection.md](controller-selection.md) for the algorithm set and the numerical conditioning the state feedback designs require. It also gives the rules governing when a selection or a retune is refused.

### Middle Loop — Speed Estimation and Speed PID

The speed estimation and speed PID in the middle loop are functionally identical to those described in the FOC Speed Control design document. The speed PID output is clamped to ± I_max (Ampere) and written as the Iq setpoint for the inner current loop.

When a speed-reference position law is active, the speed PID consumes the output of the position law as its speed setpoint. This output comes from the same low-priority interrupt call, not from a value set by the application. When a current-reference law is active the speed loop does not run at all.

### Inner Loop — Torque and Current Control

The inner loop is functionally identical to the FOC Torque Control design document: Clarke, Park, d-axis PID, q-axis PID, inverse Park, and SVM. It runs independently at 20 kHz and reads its Iq setpoint from the value most recently written by the middle loop.

The d-axis setpoint is 0 A, except while an online electrical estimator is attached. The cascade then
adds a ±2.5 % of I_max, 50 Hz square wave so the winding resistance stays observable. It runs in
bursts, the first 4 s of every 60 s from each enable. The setpoint is 0 A in between (see
[service-electrical-ident.md](service-electrical-ident.md), Excitation).

### Current Command

A calibration step can bypass the position and speed loops and command the q-axis current directly.
It uses the mode the speed cascade provides (see the speed-control design). The 1 kHz tick then sets
the q-axis reference to the commanded current and runs neither loop. Enable, Disable and a speed
command end it.

### Quick Stop

A quick stop suspends the position law and runs the speed loop alone. The outer loop ramps the reference from the measured
speed to zero at the quick-stop deceleration. This is exactly as in speed mode ([foc-speed.md](foc-speed.md), Quick Stop).
Under a law that commands the current, the speed loop did not run before the stop. The speed law then starts from the
current that already flows, so a loaded rotor gets no torque step. The
drive keeps the position setpoint for the next Enable, which resumes the law from it. The travel limits do not act during the
stop. The stop ends within a second and leaves the remaining speed to coast out.

### Enable and Disable

**Enable**: ends a quick stop, resets and arms all four PID controllers in cascade order (position, speed, d-axis, q-axis). The last position setpoint is preserved.

**Disable**: ends a quick stop and disarms all four PIDs. The control step returns zero duty cycles until re-enabled.

```mermaid
stateDiagram-v2
    [*] --> Disabled
    Disabled --> Enabled : Enable\n(resets all 4 PIDs, preserves setpoint)
    Enabled --> Disabled : Disable\n(zero duty, all PIDs frozen)
```

### Target Reached

A host that sequences moves needs to know when one is done. The target error is the difference between the
final setpoint and θ, taken as the position law takes it. The motion profile (Motion Profile) does not shorten
it. The drive reports the target reached once the target error has stayed within the position window for the
position-window time (REQ-CTL-003). An evaluation on the event loop every 1 ms keeps that count with the
supervision's sustained-condition timer. The drive also reads the error again when a host asks. A setpoint the
drive has accepted is never answered with the previous move's flag, because a target outside the window clears
it at once. The count starts over when the rotor arrives.

The flag is clear in every other mode and in every state but Enabled, and leaving Enabled or the window
restarts the count. A window of 0 keeps the flag clear. The window and its time are stored drive-wide limits, in force at
the next evaluation. The window defaults to 6.28 mrad, four counts of the default 4000-count encoder. The time defaults
to 20 ms ([service-nvm.md](service-nvm.md)). The flag is the read-only parameter *targetReached* of
contract 2.10 ([service-can.md](service-can.md)).

```mermaid
stateDiagram-v2
    [*] --> Moving
    Moving --> Settling : error within the window
    Settling --> Moving : error beyond the window, or leaves Enabled
    Settling --> Reached : within the window for the window time
    Reached --> Moving : error beyond the window, or leaves Enabled
```

### Motion Profile

A step setpoint asks the loop for the most speed and current it has. Two stored limits shape the move instead:
the profile velocity and the profile acceleration. The move can also use an optional profile deceleration (0
uses the acceleration) and an optional profile jerk. With jerk zero (the default) position mode plans a
**trapezoid** of speed from the motion already under way. With jerk positive it plans a **jerk-limited
S-curve** that also keeps the reference acceleration continuous across a replan. The position law receives a
moving reference with its velocity and acceleration in both cases
([position-motion-profile.md](../theory/position-motion-profile.md)). The settings are contract 3.1 parameters
and drive-wide limits ([service-can.md](service-can.md), [service-nvm.md](service-nvm.md)).

- **On and off.** The profile is on only while the velocity and the acceleration are both above zero. Off, the
  setpoint reaches the position law exactly as without the feature, and so do every output and every
  observation.
- **Replan.** A new setpoint is noticed at the next 1 kHz tick. The plan restarts from the reference's own
  position and velocity (and acceleration when jerk is set), so they stay continuous. A reversal brakes at the
  deceleration, then turns round; the speed and rates stay within the limits throughout.
- **Seed.** On Enable, after a speed or current command, and when the profile is switched on, the reference
  starts from the measured position and speed.
- **Turns and limits.** In linear mode the goal is the setpoint, held between the travel limits when they are
  on, and the move goes the direct way. In circular mode without travel limits, the wrapped
  difference places the goal, the shorter way round the seam. With travel limits, the goal is the setpoint held
  between them.
- **Feed-forward.** The reference velocity feeds each position law (speed reference for PID, Cascade P and
  Two-DOF; the speed state of LQR and LQI). The acceleration feeds the q-axis current as J·a/Kt beside the
  friction feed-forward, under the same current limit. The Two-DOF law bypasses its reference pre-filter while the
  profile is on.
- **Errors.** The drive reports two position errors. The *position error* is the profiled reference minus θ.
  The following-error monitor and the encoder plausibility monitor measure it ([fault-supervision.md](fault-supervision.md) Parts H
  and K). The *target error* is the final setpoint minus θ, which the target-reached check measures. The target is
  therefore not reported reached while the reference is on its way.

```mermaid
flowchart LR
    SP["setpoint"] --> Q{"profile on?"}
    Q -- no --> LAW["position law"]
    Q -- yes --> TR["trapezoid or S-curve,\nreplanned on a new setpoint"]
    TR -->|"reference, velocity"| LAW
    TR -->|"acceleration"| FF["J·a/Kt"]
    FF --> IQ["q-axis current reference"]
    LAW --> IQ
```

### Homing and the Position Reference

The position the drive reports is measured from the zero its alignment set. A plain alignment can land that zero on
any of the electrical detents of the rotor, one per pole pair. After such an alignment, the position zero need not
be the one the machine was commissioned with. The drive therefore tracks whether its position frame is the
commissioned one and
calls it *homed* (REQ-CMS-006):

- Homed after a successful calibration in this power-up, because that calibration's alignment defines the frame.
- Homed after the first Start restored the rotor reference from the encoder index.
  The index angle stored with the calibration puts the encoder back in the frame of that calibration
  ([state-machine.md](state-machine.md), Referencing the Rotor from the Encoder Index).
- Not homed:
  - at every power-up
  - after Clear Calibration, after an alignment, an identification of the electrical parameters or a pole-pair
    change
  - whenever the rotor reference is lost.

A control-mode switch that keeps the rotor reference keeps the homed state with it. The state is the read-only
parameter *homed* of contract 2.19 ([service-can.md](service-can.md)).

A machine whose process depends on that zero can make the drive hold position mode back until it is homed. The
stored drive-wide setting *homingRequired* does this and is off by default (REQ-CMS-007). With it on, the drive
refuses the Start of position mode unless the drive is homed. It also accepts the first Start that is about to
restore the reference from the index, which homes it. An index search that then finds nothing refuses the Start as
before. Speed and torque mode are never
held back, whatever the setting says, as they do not depend on the position zero. A drive whose reference is
valid but not homed has to be calibrated to be homed again. The index restore runs only for a drive without a
reference.

```mermaid
stateDiagram-v2
    state "Not homed" as NotHomed
    [*] --> NotHomed : power-up
    NotHomed --> Homed : calibration succeeds
    NotHomed --> Homed : index restore finds the index
    Homed --> NotHomed : alignment, identification,\nclear calibration, pole-pair change
    Homed --> Homed : control-mode switch
```

### Multi-Turn Position

The position the drive reports and, in linear mode, controls is a multi-turn angle θ = 2π·n + θm from the
position zero. Here θm is the encoder angle within the turn, in [−π, π), and n counts the turns since the zero
(REQ-CTL-003). The drive counts turns by unwrapping consecutive samples of θm. A step below −π is a forward
crossing of the encoder seam (n + 1). A step above π is a backward one (n − 1). The count is exact while the
rotor turns less than half a turn between two samples.

Two counters keep n, and exactly one of them counts at any time:

- **The cascade**, while it runs — position mode Enabled, its quick stop, and the speed and current commands a
  calibration gives in position mode. It counts at its 1 kHz tick from the angle of the latest inner-loop
  sample. The count is exact up to 500 turns per second, beyond any motor this drive is built for. The cascade
  publishes the count every tick.
- **The position tracker** at all other times, on the event loop, from an encoder reading every 1 ms. An event
  loop held up for longer than half a turn of the rotor loses a turn. That is 7.5 ms at the 4000 rpm of the
  faster reference motor.
- **Handover.** When the cascade starts it takes the tracker's count together with the angle it was counted at.
  A seam crossing in between is therefore still counted. When the cascade stops it hands its count back. While the cascade
  counts, the tracker reports the count the cascade published.

The count starts at turn 0 at power-up and whenever the drive sets the position zero. An alignment or an index restore sets
that zero (Homing and the Position Reference). The multi-turn position, like the angle, is therefore measured from the zero
the drive last set. The turns are a 32-bit count and do not wrap in practice. Reported as a single-precision value over
CAN, the position resolves finer than 0.001 rad within ±1300 turns.

**Linear and circular mode.** The stored drive-wide setting *positionCircular* (contract 4.0, [service-can.md](service-can.md)),
off by default, selects how position mode treats a setpoint. The cascade latches it at each Enable, so a change
takes effect at the next Start:

| Position mode            | Linear (default)              | Circular                                           |
|--------------------------|-------------------------------|----------------------------------------------------|
| Setpoint                 | θ, within ±1000 turns         | taken modulo 2π                                    |
| Measured position θ      | the multi-turn position       | the angle within the turn θm                       |
| Way to the setpoint      | direct                        | the shorter way round, unless travel limits are on |
| Software position limits | bound the multi-turn position | bound θm, so a limit beyond ±π never binds         |

The tracker reports the multi-turn position in both modes and in every control mode and state ([service-can.md](service-can.md),
telemetry). The position of the current stream stays θm, since it places the electrical waveforms.

```mermaid
stateDiagram-v2
    [*] --> Tracker : power-up, turn 0
    Tracker --> Cascade : cascade starts, takes the count
    Cascade --> Tracker : cascade stops, hands the count back
    Tracker --> Tracker : position zero set, turn 0
```

### Software Position Limits

Machines rely on software travel limits to protect their mechanics (REQ-CTL-007). Two stored drive-wide
limits, the position minimum and maximum, bound the travel in the frame the position law measures in. This
frame is the multi-turn position θ in linear mode and the angle within the turn θm in circular mode
(Multi-Turn Position). They are off while the minimum is not below the maximum, as both are 0 by default. Once
the drive is homed (Homing and the Position Reference) the same limits are absolute.

With the limits on:

- A position setpoint outside them is refused and the previous one stays in force ([service-can.md](service-can.md), contract
  4.0). In circular mode the setpoint is taken modulo 2π into [−π, π) before the check.
- The cascade holds its reference within them. A setpoint accepted before the limits were narrowed therefore
  takes the rotor to the nearer limit, never beyond it.
- The position law takes the plain difference between the reference and θ, as it always does in linear
  mode. In circular mode it no longer folds the difference into [−π, π]. The interval between the limits
  never contains the encoder seam, so the plain difference is the way that stays inside. From 2.9 rad to
  −2.9 rad within limits of ±3 rad, the rotor turns 5.8 rad back through zero. It does not take the 0.48 rad
  across the seam. The position error the drive reports to its monitors is the same difference.

The cascade takes new limits at its next 1 kHz tick after they are stored, and on every mode activation. A rotor
that an outside force or an overshoot carries more than four encoder counts past them faults the drive with
*positionLimit* ([fault-supervision.md](fault-supervision.md) Part J).

```mermaid
flowchart LR
    SP["setpoint"] --> M{"circular?"}
    M -- no --> LL{"limits on?"}
    LL -- no --> D["plain difference to θ"]
    LL -- yes --> CL["reference held in [min, max]"]
    CL --> D
    M -- yes --> L{"limits on?"}
    L -- no --> W["error folded into [−π, π]"]
    L -- yes --> C["setpoint modulo 2π,\nheld in [min, max]"]
    C --> DM["plain difference to θm"]
    W --> LAW["position law"]
    D --> LAW
    DM --> LAW
```

### Low-Priority Interrupt Execution Order Within One 1 kHz Tick

Within a single low-priority interrupt call, the position and speed loops execute in strict order:

0. **Turns are counted first** (Multi-Turn Position): the count advances from the latest angle and is published to the position tracker.
1. **Motion profile fires next** (Motion Profile): replans on a new setpoint. It samples the reference position, velocity and acceleration for this tick. With the profile off it passes the setpoint through.
2. **Position law fires second**: reads θ and computes the position error to the reference (plain, or folded in circular mode without limits). It produces either a speed setpoint or an Iq setpoint.
3. **Speed PID fires third, if the position law produced a speed setpoint**: reads the freshly updated setpoint. It computes speed error using Δθ/Δt, then produces and clamps the Iq setpoint. A current-reference law writes the Iq setpoint itself and this step is skipped. The acceleration feed-forward and the friction feed-forward are stored beside the result.
4. The low-priority interrupt returns. On the next 20 kHz ISR cycle, the inner loop picks up the updated Iq setpoint.

This ordering guarantees that the Iq setpoint used by the inner loop is always the one derived in the most recent outer-loop tick.

---

## Interfaces

### Provided

| Interface          | Purpose                                                                                                                     | Contract                                                                                                                                                                                                                                            |
|--------------------|-----------------------------------------------------------------------------------------------------------------------------|-----------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------|
| Configure          | Supplies the motor model, including the pole-pair count.                                                                    | Must be called before the first control step. Must not be changed while Enabled.                                                                                                                                                                    |
| Enable             | Resets the position law and arms the loops beneath it.                                                                      | Safe to call repeatedly. Position setpoint is preserved.                                                                                                                                                                                            |
| Disable            | Disarms all PIDs and forces zero duty cycle output.                                                                         | Safe to call from any context.                                                                                                                                                                                                                      |
| Current tunings    | Sets the current loop closed-loop bandwidth.                                                                                | Gains are derived from the motor model and normalised internally.                                                                                                                                                                                   |
| Speed tunings      | Sets the speed loop closed-loop bandwidth.                                                                                  | Speed loop output clamped to ± I_max.                                                                                                                                                                                                               |
| Position tunings   | Sets the position loop bandwidth and cost weights.                                                                          | Returns a selection result. Refused with *busy* while enabled; refused with *invalidParameters* if the active law cannot be redesigned for the new tunings, leaving the last accepted set live.                                                     |
| Position algorithm | Selects the position algorithm.                                                                                             | Refused with *busy* while enabled, and with *invalidParameters* when the design does not converge; the previously active algorithm stays live.                                                                                                      |
| Setpoint           | Sets the target position in mechanical radians, multi-turn from the position zero.                                          | Written atomically; used on the next outer-loop cycle; with a motion profile on it starts a replan.                                                                                                                                                 |
| Motion profile     | Sets the motion profile: velocity, acceleration, deceleration and jerk.                                                     | Applied with the other limits at the next outer-loop period. Off while the velocity or the acceleration is zero; a deceleration of zero uses the acceleration; a jerk of zero plans a trapezoid, above zero an S-curve.                             |
| Control step       | Executes the inner 20 kHz FOC torque loop for one cycle.                                                                    | Called from the FOC ISR; returns the duty cycles. Must not block.                                                                                                                                                                                   |
| Motion observation | Reports the motion the drive asks for and gets.                                                                             | Window speed, mean q-axis current, demanded speed, the position error to the reference and the target error to the final setpoint, for REQ-PRO-005. LQR and LQI demand no speed: they command the current, so the stale speed reference is not one. |
| Circular mode      | Selects circular instead of linear mode.                                                                                    | Latched at the next Enable.                                                                                                                                                                                                                         |
| Position tracker   | Attaches the position tracker the cascade takes the turn count from and hands it back to.                                   | Optional; without one the cascade counts from turn 0 at each Enable.                                                                                                                                                                                |
| Current command    | Bypasses the position and speed loops and runs the cascade on a q-axis current; reports the mean q-axis voltage it applies. | Starts from 0 A. Ends with Enable, Disable or a speed command. The voltage is the mean over the last millisecond, in volts.                                                                                                                         |

### Required

| Interface              | Purpose                                                                        | Contract                                                                                                             |
|------------------------|--------------------------------------------------------------------------------|----------------------------------------------------------------------------------------------------------------------|
| Low-priority interrupt | Provides the registration point for the combined position + speed outer loops. | The inner-loop ISR triggers it at the 1 kHz prescale ratio. Both outer-loop stages execute sequentially in one call. |

---

## Data Model

| Entity              | Field               | Type / Unit        | Range                                    | Notes                                                                            |
|---------------------|---------------------|--------------------|------------------------------------------|----------------------------------------------------------------------------------|
| Position setpoint   | θ_sp                | Radians (float)    | ±2000π over CAN                          | Multi-turn in linear mode; taken modulo 2π in circular mode                      |
| Actual position     | θ                   | Radians (float)    | 2π·n + θm                                | Multi-turn position from the position zero; θm in circular mode (REQ-CTL-003)    |
| Angle within a turn | θm                  | Radians (float)    | [−π, π)                                  | Mechanical angle from the position zero, wrapped by the platform                 |
| Turn count          | n                   | 32-bit integer     | ±2³¹                                     | Counted by the cascade while it runs, by the position tracker otherwise          |
| Position PID output | ω_sp                | rad/s (float)      | [−bw·π, +bw·π] rad/s                     | Clamped speed setpoint; saturation = one speed-loop bandwidth per π rad of error |
| Estimated speed     | ω                   | rad/s (float)      | computed from Δθ/Δt                      | Finite difference with ±π wrap correction                                        |
| Speed PID output    | Iq_sp               | Ampere (float)     | ± I_max                                  | Written to inner loop                                                            |
| d-axis setpoint     | Id_sp               | Ampere (float)     | 0 A; ±2.5 % Imax at 50 Hz with estimator | SPMSM maximum torque per ampere                                                  |
| Previous angle      | θm_prev             | Radians (float)    | [−π, π)                                  | Saved each outer cycle for speed estimator                                       |
| Outer loop period   | Δt                  | Seconds (float)    | 1 / f_outer                              | Constant after construction                                                      |
| Pole pairs          | P                   | Integer (unsigned) | ≥ 1                                      | Motor property                                                                   |
| Max current         | I_max               | Ampere (float)     | > 0                                      | Upper bound on Iq setpoint from speed PID                                        |
| Speed clamp         | ± bandwidth·π rad/s | rad/s (float)      | derived from speed-loop bandwidth        | Position PID output saturation; determines approach speed cap                    |

---

## Sequence Diagrams

### Single 1 kHz Low-Priority Interrupt Tick — Position and Speed Outer Loops

```mermaid
sequenceDiagram
    participant LPI as Low-priority interrupt
    participant PosLoop as Position PID Stage
    participant SpdLoop as Speed PID Stage
    participant Inner as Torque Inner Loop (20 kHz)

    LPI->>PosLoop: outer-loop handler fires
    PosLoop->>PosLoop: Count turns, read θ (current position)
    PosLoop->>PosLoop: error = θ_setpoint − θm
    PosLoop->>PosLoop: ω_setpoint = position PID of the error, clamped ± bandwidth·π rad/s
    PosLoop->>SpdLoop: Write ω_setpoint
    SpdLoop->>SpdLoop: Compute Δθ = θm − θm_prev (±π wrap correction)
    SpdLoop->>SpdLoop: ω = Δθ / Δt, store θm_prev
    SpdLoop->>SpdLoop: Iq_setpoint = speed PID of ω_setpoint − ω, clamped ± I_max
    SpdLoop->>Inner: Write Iq_setpoint (atomic)
    Note over Inner: Next 20 kHz ISR picks up updated Iq_setpoint
```

---

## Block Diagram

```mermaid
graph LR
    PSP["Position\nSetpoint (rad)"] --> PPID["Position\nPID"]
    PPID -->|"ω_sp\n±bw·π rad/s"| SPID["Speed\nPID"]
    SPID -->|"Iq_sp\n±I_max"| TORQ["Torque /\nCurrent Loop"]
    TORQ -->|"PWM duty\ncycles"| INV["Three-Phase\nInverter"]
    INV -->|"Motor\nphase voltages"| MOTOR["PMSM\nMotor"]
    MOTOR -->|"Rotor\nangle θm"| ENC["Encoder /\nAngle Sensor"]
    ENC -->|"θm"| PPID
    ENC -->|"θm"| SPEST["Speed\nEstimator\nΔθ/Δt"]
    SPEST -->|"ω"| SPID
```

---

## Constraints & Limitations

| Constraint                 | Value / Description                                                                                                                                |
|----------------------------|----------------------------------------------------------------------------------------------------------------------------------------------------|
| Inner loop rate            | 20 kHz — called from the FOC ISR once per PWM period.                                                                                              |
| Outer loop rate            | 1 kHz (same for both position and speed stages). Must be an integer divisor of 20 kHz.                                                             |
| Speed-reference clamp      | One loop bandwidth of speed per π radians of error, which bounds the approach speed at any position error.                                         |
| Turn counting              | Exact while the rotor turns less than half a turn per count: 1 ms in the cascade, one event-loop pass in the position tracker.                     |
| Position error             | Plain in linear mode; folded into [−π, π] in circular mode without software position limits, so the move takes the short way.                      |
| Outer-loop order           | The position law must always execute before the speed PID within the same low-priority interrupt call. Reversing the order yields stale setpoints. |
| No flux weakening          | Id = 0 is invariant. High-speed flux-weakening operation is out of scope.                                                                          |
| Cycle budget (inner loop)  | The control step must complete within 75 % of the control period.                                                                                  |
| Controller state at Enable | Every integrator and observer is zeroed on Enable; the position setpoint is preserved.                                                             |
| Target reached             | Window and time from the configuration record, checked every 1 ms on the event loop and when asked.                                                |
| Setpoint atomicity         | Speed and Iq setpoints written by outer loops must be read atomically by downstream loops on the target.                                           |
