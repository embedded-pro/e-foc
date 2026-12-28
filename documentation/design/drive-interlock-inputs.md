---
title: "Drive Interlock Inputs"
type: design
status: stable
version: 0.2.0
component: "drive-interlock-inputs"
date: 2026-12-28
---

| Field     | Value                  |
|-----------|------------------------|
| Title     | Drive Interlock Inputs |
| Type      | design                 |
| Status    | stable                 |
| Version   | 0.2.0                  |
| Component | drive-interlock-inputs |
| Date      | 2026-12-28             |

> **IMPORTANT — Implementation-blind document**: This document describes *behavior, structure, and
> responsibilities* WITHOUT referencing code. **No code blocks using programming languages (C++, C,
> Python, CMake, shell, etc.) are allowed.** Use Mermaid diagrams to express behavior instead.
> Prose descriptions of algorithms are encouraged; source-level details are not.

---

## Responsibilities

**Is responsible for:**

- Cutting the power stage when the enable input goes low (REQ-PRO-008).
- Refusing each command that drives the power stage while the enable input is low.
- Keeping the drive stopped after the enable input returns, until a new command arrives.
- Cutting the power stage and raising *external fault* when the external fault input goes low (REQ-PRO-009).
- Reporting the state of both inputs.

---

## Component Details

### Part A — The two inputs

| Input          | High              | Low                    | Reaction to low while the stage is driven |
|----------------|-------------------|------------------------|-------------------------------------------|
| Enable         | The drive may run | The drive must not run | Cut, then the stopped state. No fault     |
| External fault | Healthy           | Fault                  | Cut, then Fault                           |

Low is the stop state of both inputs. An open terminal or a broken wire reads low, so it stops the drive. The target
adds no pull to an input: a pull towards high would hide a broken wire.

The enable input going low is a normal event of a machine, so it raises no fault and takes no entry in the fault
history. The external fault input reports a failure of other equipment, so it takes the path of a fault.

**These inputs are not a safety function.** One channel passes through the controller and its firmware. A
failed controller or an input that is stuck high can defeat it. A machine that needs a safe stop for persons
removes the motor supply with external safety equipment.

### Part B — Sampling and cut

The control interrupt reads the inputs in use once per control period while the stage is driven. The stage cannot be
driven without this interrupt. Two consecutive low samples count as low, so a single
disturbed sample does not stop the drive. The drive cuts the stage in the same interrupt.

From the cut, a latch refuses each duty command and start until the bridge is stopped. This is the latch
of the software protection checks ([Error Handling](error-handling.md)). Thus a low pulse of two samples or more
always ends in a stop, also when the input is high again before the event loop runs.

The input circuit adds its own delay. An open wire takes longest, because only the pull-down discharges the filter. On
the reference board this delay is calculated at about 0.2 ms, plus the effect of the cable. The limit from the terminal
to the cut is 1 ms.

A calibration and the preparation of an enable have phases with the stage off. The drive then turns the motor again
without a new command. The event loop therefore also reads the inputs every 1 ms from the start of such an operation to
its end, and while the motor runs. Two consecutive low readings end the operation. In a phase with the stage off, a low
pulse shorter than 2 ms can pass without effect.

While the drive is at rest, the event loop reads an input only when a command or a query needs it.

### Part C — Enable input

The low enable input acts on the lifecycle as an emergency stop does ([State Machine](state-machine.md)):

| State when the input goes low | Result                                                       |
|-------------------------------|--------------------------------------------------------------|
| Enabled, Stopping             | Cut. Ready with a valid calibration, else Idle               |
| Calibrating                   | Cut. The calibration is aborted; the stored one stays in use |
| Idle, Ready, Fault            | No change                                                    |

A controlled deceleration in progress does not continue: the low input cuts at once and the rotor coasts.

While the input is low, the drive refuses Enable, Calibrate and each other command that drives the power stage. It
answers *invalid state*. A client reads the input state to tell this refusal from others. Commands that do not drive
the stage still work: settings, queries, a fault clear and a firmware download.

The return of the input never starts the motor. The drive waits for a new Enable command.

### Part D — External fault input

A low input while Enabled, Stopping or Calibrating cuts the stage and raises *external fault*. While the input is low,
a fault clear is refused, as for a protection condition that still holds. The return of the input does not clear the
fault.

A low input on a drive at rest raises no fault. The drive refuses each command that drives the power stage, as for the
enable input.

When the external fault input is low at the stop that the enable input causes, the external fault wins, because it
carries a reason to report. An external fault input that goes low after that stop finds the drive at rest.

The external fault has its own fault code on the wire, in the fault history and in the flash pattern of the red LED.

### Part E — Settings

| Setting        | Values       | Default                              |
|----------------|--------------|--------------------------------------|
| Enable input   | used, unused | *used* on a board that has the input |
| External fault | used, unused | *unused*                             |

An input that is *unused* has no effect. A board without the inputs has neither setting: a write of *used* is refused.

A setting changes only while the drive is stopped and prepares no enable. It is in force at once and survives a power
cycle.

**Why the enable input is used by default.** The configuration returns to its defaults when its record is broken or
when new firmware changes its layout ([Non-Volatile Memory](service-nvm.md)). With *unused* as the default, such an event
would silently remove the interlock from a machine that relies on it. With *used*, the worst result is a drive that
does not start. The board supplies a voltage next to the input, so one wire link replaces the switch
on a machine that needs none.

The external fault input can lose its setting in this way. An installation that relies on it reads the input state
after each firmware update.

### Part F — Reporting

Each input has one state that a client reads over CAN: *not used*, *low* or *high*. The drive also traces each stop
that the enable input causes. The setting, the state and the fault code are additions to the wire contract. The
contract document of the protocol library defines their identifiers.

---

## Interfaces

### Provided

| Interface      | Purpose                                        | Contract                                                                   |
|----------------|------------------------------------------------|----------------------------------------------------------------------------|
| Run permission | Whether the inputs in use allow a start        | Read in the event loop before each command that drives the stage           |
| Stop request   | Tells the lifecycle that the enable input fell | At most once per drive; the stage is already off; called in the event loop |
| Fault          | Reports *external fault* to the fault notifier | At most once per drive; the stage is already off; called in the event loop |
| Input states   | *not used*, *low* or *high* for each input     | Read in the event loop, in any lifecycle state                             |

### Required

| Interface           | Purpose                                | Contract                                                                        |
|---------------------|----------------------------------------|---------------------------------------------------------------------------------|
| Input levels        | The level at each terminal             | Does not block; safe in the control interrupt; absent on a board without inputs |
| Power-stage cut     | Turns every gate off                   | Safe in the control interrupt; latches until the bridge is stopped              |
| Configuration store | Keeps the two settings                 | Returns the defaults of Part E when the record is not valid                     |
| Lifecycle           | Performs the stop and raises the fault | Accepts an emergency stop from every state                                      |

---

## State Machine

The interlock of the enable input while the input is *used*:

```mermaid
stateDiagram-v2
    [*] --> Blocked
    Blocked --> Permitted : input high
    Permitted --> Blocked : input low, stage not driven
    Permitted --> Driven : command that drives the stage
    Driven --> Permitted : stage stopped by a command
    Driven --> Cut : two consecutive low samples, stage off
    Cut --> Blocked : bridge stopped by the event loop
```

---

## Sequence Diagrams

The enable input falls while the motor runs, and returns:

```mermaid
sequenceDiagram
    participant Input as Enable input
    participant Control as Control interrupt
    participant Events as Event loop
    participant Client
    Input->>Control: low, two samples
    Control->>Control: cut the stage, latch
    Control->>Events: stop request
    Events->>Events: emergency stop, Ready
    Events-->>Client: state Ready
    Client->>Events: Enable
    Events-->>Client: invalid state
    Input->>Events: high
    Note over Events: The motor stays off
    Client->>Events: Enable
    Events-->>Client: ok
```

---

## Constraints & Limitations

| Constraint                | Value / Description                                                                                                                                    |
|---------------------------|--------------------------------------------------------------------------------------------------------------------------------------------------------|
| Safety level              | None. The inputs are single channel and depend on firmware (Part A); [#822](https://github.com/embedded-pro/e-foc/issues/822) tracks a safe torque off |
| Time from terminal to cut | 1 ms at most; not measured on a board yet                                                                                                              |
| Shortest pulse            | Two control periods while the stage is driven; 2 ms in an operation with the stage off                                                                 |
| Input stuck high          | Not detected                                                                                                                                           |
| Coasting                  | A cut removes torque and does not brake. A vertical axis can drop                                                                                      |
| Holding brake             | Not supported ([#474](https://github.com/embedded-pro/e-foc/issues/474)); one output is reserved for it                                                |
| Bootloader                | Does not read the inputs; it does not drive the stage                                                                                                  |
