---
title: "Service: Status LEDs"
type: design
status: draft
version: 0.3.0
component: service-leds
date: 2026-12-28
---

| Field     | Value                |
|-----------|----------------------|
| Title     | Service: Status LEDs |
| Type      | design               |
| Status    | draft                |
| Version   | 0.3.0                |
| Component | service-leds         |
| Date      | 2026-12-28           |

> **IMPORTANT — Implementation-blind document**: This document describes *behavior, structure, and
> responsibilities* WITHOUT referencing code. **No code blocks using programming languages (C++, C,
> Python, CMake, shell, etc.) are allowed.** Use Mermaid diagrams to express behavior instead.
> Prose descriptions of algorithms are encouraged; source-level details are not.
>
> **Diagrams**: All visuals must be Mermaid (` ```mermaid `), TikZ via ` ```{=latex} ` raw blocks (source in
> `documentation/tikz/`), or ASCII art. External image references (`![alt](path)`) are **not allowed**.

---

## Responsibilities

A person at the drive has no terminal and no CAN tool. The LEDs on the board tell them the status at a glance. The LEDs
show whether the firmware runs, whether the motor is being driven and whether the drive is being commissioned. When
the drive stopped, they show why.
Requirements: REQ-UI-001, REQ-UI-002, REQ-UI-003.

**Is responsible for:**
- Turning the drive's lifecycle state and its latched fault into one pattern per LED: green (operational), amber
  (warning) and red (failure)
- Showing on green what amber shows, on a board without an amber LED
- Playing the patterns on the board LEDs from the event loop, from a single 50 ms tick
- Restarting a pattern from its first flash when the pattern changes, so that a new fault class is always read from
  the start

---

## Component Details

### Part A — Status source

The service reads the drive through a small interface it is given. The interface supplies the lifecycle state
(Idle, Calibrating, Ready, Enabled, Fault) and the fault code of the fault the drive is in. The state machine knows nothing of the service.
The application adapts the active control mode's state machine to the interface, the same state and fault code
the CAN telemetry reports. Before the control mode exists, that is during the start-up load of the configuration,
the adapter reports Idle with no fault.

The state machine offers no change notification that covers every transition, so the service polls on its tick.
The worst-case lag between a transition and its indication is one tick, 50 ms.

### Part B — Patterns

A pattern is one of three shapes: off, steady on, or a repeating group of flashes. A group is a number of flashes,
each with an on time and an off time, followed by a pause. All times are whole ticks of 50 ms.

| Name         | Flashes | On     | Off    | Pause   | Period            |
|--------------|---------|--------|--------|---------|-------------------|
| Heartbeat    | 1       | 50 ms  | 0      | 1950 ms | 2 s               |
| Slow blink   | 1       | 500 ms | 500 ms | 0       | 1 s               |
| Double flash | 2       | 50 ms  | 200 ms | 1500 ms | 2 s               |
| Fast blink   | 1       | 100 ms | 100 ms | 0       | 200 ms            |
| Fault code N | N       | 250 ms | 250 ms | 1500 ms | N × 0.5 s + 1.5 s |

The heartbeat keeps the look the firmware has always had: 50 ms on every two seconds.

### Part C — Pattern table

| State       | Green (operational) | Amber (warning) | Red (failure)          |
|-------------|---------------------|-----------------|------------------------|
| Idle        | Heartbeat           | Slow blink      | Off                    |
| Calibrating | Heartbeat           | Steady          | Off                    |
| Ready       | Heartbeat           | Off             | Off                    |
| Enabled     | Steady              | Off             | Off                    |
| Fault       | Off                 | Off             | Fault code (see below) |

Idle means the drive has no valid calibration, since a drive holding one starts in Ready. Amber therefore asks for
commissioning. Amber is steady while calibrating because the rotor may then move without a command.

**Board without an amber LED.** The platform states whether the board has an amber LED. Without one, green tells the
three stopped or commissioning states apart. Every other entry of the table above stays the same.

| State       | Green (operational) | Meaning                                    |
|-------------|---------------------|--------------------------------------------|
| Idle        | Double flash        | No valid calibration: commission the drive |
| Calibrating | Fast blink          | The rotor may move without a command       |
| Ready       | Heartbeat           | Calibrated and stopped                     |

The fast blink is the only continuous blink of the green LED. It therefore stands out while the rotor may move.

### Part D — Fault codes

| Flashes | Fault                                                                                |
|---------|--------------------------------------------------------------------------------------|
| 2       | Overcurrent                                                                          |
| 3       | Overvoltage                                                                          |
| 4       | Overtemperature                                                                      |
| 5       | Loss of the position sensor (encoder loss)                                           |
| 6       | Undervoltage                                                                         |
| 7       | Motion supervision: stall, missing phase, overspeed, following error, position limit |
| 8       | Command timeout                                                                      |
| 9       | External fault input ([Drive Interlock Inputs](drive-interlock-inputs.md))           |
| steady  | Hardware fault, calibration failed, any code not listed                              |

One flash is not used, so that a lone flash is never mistaken for a heartbeat on the other LED. The green double flash
is five times shorter than a flash of a fault code, and red is off while it plays.

A fault stays in Fault until it is cleared. The red LED is therefore never off while a fault is latched. It either
flashes its group or is steady. The pause between two groups is at most 1.5 s. The flashing group is the latched
indication. Whenever the pattern of an LED changes, that LED restarts at its first flash. For instance, the pattern
changes when the fault has another flash count. An LED whose pattern stays the same keeps its phase, such as red
between two motion faults.

### Part E — Lifetime

The application creates the service once, and the service lives as long as the event loop runs. The
asynchronous-callback lifetime rules ([async-callback-lifetime.md](async-callback-lifetime.md)) therefore do not apply. It schedules nothing on the
dispatcher but its own repeating timer.

---

## Interfaces

### Provided

| Interface | Purpose               | Contract                                                                                                       |
|-----------|-----------------------|----------------------------------------------------------------------------------------------------------------|
| Start     | Starts the indication | Drives the LEDs from the first tick; the LEDs are configured as outputs and are off when the service goes away |

### Required

| Interface         | Purpose                        | Contract                                |
|-------------------|--------------------------------|-----------------------------------------|
| Output pins       | Green, red, and amber if any   | Set on and off from the event loop only |
| Amber LED present | Selects the green patterns     | Fixed for the board                     |
| Status source     | Lifecycle state and fault code | Read once per tick, event loop only     |
| Repeating timer   | The 50 ms tick                 | Event loop                              |

---

## State Machine

Each LED runs the same pattern player from EmIL. The player holds a pattern and the number of ticks it has been
playing. The pattern is recomputed from the status every tick.

```mermaid
stateDiagram-v2
    [*] --> Playing
    Playing --> Playing : tick, same pattern (advance one tick, set the pin)
    Playing --> Playing : tick, new pattern (restart at tick 0, set the pin)
```

Lifecycle states and the indication they select on a board with an amber LED (Part C gives the green patterns of a board
without one):

```mermaid
stateDiagram-v2
    [*] --> Idle
    Idle : green heartbeat, amber slow blink
    Calibrating : green heartbeat, amber steady
    Ready : green heartbeat
    Enabled : green steady
    Fault : red code
    Idle --> Calibrating
    Calibrating --> Ready
    Calibrating --> Idle
    Ready --> Enabled
    Enabled --> Ready
    Idle --> Fault
    Calibrating --> Fault
    Ready --> Fault
    Enabled --> Fault
    Fault --> Ready : clear fault
```

---

## Sequence Diagrams

A fault on a board with an amber LED. Without one, there is no amber pin to set.

```mermaid
sequenceDiagram
    participant T as Tick (50 ms)
    participant S as Status LEDs
    participant Src as Status source
    participant Pins as Green, amber, red pins
    T->>S: expire
    S->>Src: lifecycle state and fault code
    Src-->>S: Fault, overvoltage
    S->>S: patterns (green off, amber off, red 3 flashes)
    S->>Pins: set each pin to its pattern's level at this tick
```

---

## Constraints & Limitations

| Constraint  | Value / Description                                                                              |
|-------------|--------------------------------------------------------------------------------------------------|
| Tick        | 50 ms; every time in a pattern is a whole number of ticks                                        |
| Latency     | One tick between a transition and its indication                                                 |
| Context     | Event loop only; never the control interrupts                                                    |
| Memory      | No allocation; one player per LED, and no heap                                                   |
| Power off   | All LEDs are off without power; no pattern can express it                                        |
| Fault codes | Several faults share the motion code 7; the CAN fault code or the fault history tells them apart |
