---
title: "Regeneration Limit"
type: design
status: draft
version: 0.1.0
component: "regeneration-limit"
date: 2026-12-28
---

| Field     | Value              |
|-----------|--------------------|
| Title     | Regeneration Limit |
| Type      | design             |
| Status    | draft              |
| Version   | 0.1.0              |
| Component | regeneration-limit |
| Date      | 2026-12-28         |

> **IMPORTANT — Implementation-blind document**: This document describes *behavior, structure, and
> responsibilities* WITHOUT referencing code. **No code blocks using programming languages (C++, C,
> Python, CMake, shell, etc.) are allowed.** Use Mermaid diagrams to express behavior instead.
> Prose descriptions of algorithms are encouraged; source-level details are not.

---

## Responsibilities

**Is responsible for:**

- Holding the power that a braking motor returns to the bus at or below a set limit.
- Turning the rest of the braking power into heat in the winding, with d-axis current.
- Reducing the braking current when the winding cannot take the rest.
- Reporting that the limit is acting.

---

## Component Details

### Part A — The problem

A braking motor is a generator ([Power Stage](../theory/power-stage.md), Regeneration). Many supplies cannot take
current back. The bus capacitors then take all of it, and the bus rises until the over-voltage trip cuts the stage. The
rotor then coasts instead of braking.

The capacitors are small. At 50 V and 5 A of braking current, a 220 µF bus rises by about 25 V in 1 ms. The bus
measurement of the event loop comes every 10 ms ([Bus Voltage](service-bus-voltage.md)), so on its own it cannot protect
against this. The drive therefore calculates the returned power. The slow measurement only corrects the calculation.

### Part B — The power balance

The electrical power of the motor is the copper loss plus the shaft power. With R the phase resistance, ω the
electrical speed and ψ the flux linkage:

$$P = \tfrac{3}{2}\left[R\,(i_d^2 + i_q^2) + \omega\,\psi\,i_q\right]$$

While the motor brakes, the second term is negative. The drive returns power when P is negative. The limit is
P ≥ −P_max, where P_max is the power that the supply can take. The change of the energy in the winding's inductance is
not in the balance: it is small and passes once at each step of the current.

### Part C — The limit

The limit acts in each control period in which the requested q-axis current brakes. With E = 1.2·|ω·ψ|, I the
current limit in force and P_a the allowed power of Part D:

1. **Braking current.** The q-axis current is held at or below (R·I² + ⅔·P_a) / E, but not below zero.
2. **Heat in the winding.** The d-axis current gets the magnitude √((E·|i_q| − ⅔·P_a) / R − i_q²), or zero when
   the root has no real value. Its sign is negative, which lowers the voltage that the motor needs.

The two currents together never exceed I. A setpoint that already has a d-axis current keeps the larger of the two
magnitudes. The factor 1.2 covers part of the errors of R and ψ. A winding warmer than at the
calibration takes more power than calculated: this error is on the safe side. A colder winding takes less, and Part D
corrects it.

At low speed the copper loss alone covers the braking power. The limit then changes nothing.

Largest braking current of the Teknic reference motor at I = 5 A:

| Limit P_max | 100 rad/s | 200 rad/s | 400 rad/s | 600 rad/s |
|-------------|-----------|-----------|-----------|-----------|
| 0 W         | 2.9 A     | 1.5 A     | 0.7 A     | 0.5 A     |
| 20 W        | 5.0 A     | 3.6 A     | 1.8 A     | 1.2 A     |
| 50 W        | 5.0 A     | 5.0 A     | 3.4 A     | 2.3 A     |

```mermaid
flowchart TD
    A[q-axis request after the speed and current limits] --> B{Brakes the rotor?}
    B -- no --> F[Request unchanged]
    B -- yes --> C{Above the braking current of step 1?}
    C -- yes --> D[Hold it at that current]
    C -- no --> E[Keep it]
    D --> G[Add the d-axis current of step 2]
    E --> G
    F --> H[Current law]
    G --> H
```

### Part D — Correction from the bus voltage

An error of the calculation is a few watts. It raises the bus slowly enough for the 10 ms measurement. While the motor
brakes, the event loop compares each unfiltered reading with the bus voltage before the braking:

- Up to 1 V of rise, P_a is P_max.
- Above it, P_a falls by 2 W for each volt. It can become negative: the motor then takes power from the bus.

A supply that takes the current back holds the bus, so the correction does nothing there.

### Part E — Where it acts

| Mode or procedure           | Effect                                                                                 |
|-----------------------------|----------------------------------------------------------------------------------------|
| Torque                      | A braking setpoint can give less torque than requested                                 |
| Speed, position             | The rotor decelerates slower at high speed. The speed loop does not wind up meanwhile  |
| Quick Stop                  | The same limit. The deadline of the stop still cuts the stage                          |
| Calibration, identification | None, until the resistance and the flux linkage are known                              |
| Power stage cut             | None. A rotor whose back-EMF is above the bus still charges it through the body diodes |

A position move whose deceleration needs more than the limit allows runs past its profile. The following-error
monitor sees it. The operator then lowers the deceleration or raises P_max.

The d-axis current heats the winding as the q-axis current does. The overload model counts both while the limit acts.
The online resistance and inductance estimates pause meanwhile, because the d-axis current is not their excitation.

### Part F — Setting

| Setting                  | Default | Range    | Meaning                                                    |
|--------------------------|---------|----------|------------------------------------------------------------|
| Regenerative power limit | 0 W     | 0 – 1 kW | Power that the supply takes back. 0: the winding takes all |

It is a drive-wide limit of the configuration record, settable over CAN also while the motor runs. A read-only state
tells a client that the limit is acting.

The bus-voltage limits and the over-voltage trip stay as they are. They catch a P_max that is too high for the supply.

### Part G — Calculated results

A 220 µF bus at 80 % of its value, a supply that takes nothing back, 5 A, trip at 54 V. "Loaded" is ten times the
rotor's own inertia. These are simulations of a simplified model, not measurements.

| Motor, supply, start speed       | Without the limit       | With 0 W        |
|----------------------------------|-------------------------|-----------------|
| Teknic, 24 V, 100 rad/s          | stops in 4 ms           | stops in 4 ms   |
| Teknic, 24 V, 400 rad/s          | over-voltage after 4 ms | stops in 52 ms  |
| Teknic, loaded, 24 V, 300 rad/s  | over-voltage after 5 ms | stops in 293 ms |
| Teknic, loaded, 48 V, 400 rad/s  | over-voltage after 1 ms | stops in 513 ms |
| Anaheim, loaded, 48 V, 400 rad/s | over-voltage after 2 ms | stops in 315 ms |

With 0 W and exact motor data, the bus did not rise. With a resistance up to 26 % and a flux linkage 5 % away from the
calibrated values, it rose by at most 5.2 V, without a trip. Without the correction of Part D, the loaded cases tripped.
From a 50 V bus, only 4 V remain below the trip: there, the largest of these errors can still trip.

---

## Interfaces

### Provided

| Interface          | Purpose                         | Contract                                               |
|--------------------|---------------------------------|--------------------------------------------------------|
| Regenerative power | Sets P_max                      | From the event loop, in any state; next control step   |
| Limit-acting state | Tells that braking is held back | True if the limit changed a setpoint in the last 10 ms |

### Required

| Interface              | Purpose                                | Contract                                              |
|------------------------|----------------------------------------|-------------------------------------------------------|
| Motor model            | Resistance, flux linkage, pole pairs   | From the calibration record; unknown values: no limit |
| Electrical speed       | The filtered speed of the control loop | Each control period                                   |
| Bus voltage            | Unfiltered reading for the correction  | Every 10 ms, from the event loop                      |
| Current limit in force | Sets I                                 | Includes each derating                                |

---

## Constraints & Limitations

| Constraint        | Description                                                                                                 |
|-------------------|-------------------------------------------------------------------------------------------------------------|
| Weaker braking    | With 0 W, the braking torque falls with speed. A supply or battery that takes current back needs a P_max    |
| Bus near the trip | On a bus less than about 5 V below the trip, a large error of the motor data can still trip                 |
| Motor heat        | The winding takes the energy. Frequent stops of a large inertia need an external brake resistor             |
| Overhauling load  | A load that drives the rotor faster than the winding can absorb speeds up. The overspeed monitor then trips |
| Fault stop        | The limit needs a running power stage. After a cut, a fast rotor can still raise the bus                    |
| Other drives      | The limit counts this drive only. Drives on one bus share what the supply takes                             |
| Control interrupt | One square root and two divisions in each period in which the motor brakes                                  |

---

## Decisions

| Decision                   | Options                                                                                                                                          | Status   | Rationale                                                                                                                                                                               |
|----------------------------|--------------------------------------------------------------------------------------------------------------------------------------------------|----------|-----------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------|
| How to limit               | Calculated power with a correction from the 10 ms bus reading; calculated power only; 10 ms bus reading only; bus reading in each control period | Proposed | The reading only: trips as without a limit. The calculation only: trips with a winding colder than at the calibration. A reading in each period works, but the reference board has none |
| Default of the power limit | 0 W; no limit                                                                                                                                    | Proposed | 0 W is safe on each supply. It costs braking torque at speed on a supply that takes current back                                                                                        |
| Brake chopper              | On a later board; none                                                                                                                           | Proposed | The V2 board has none. Not needed for the limit                                                                                                                                         |
