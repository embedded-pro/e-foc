---
title: "Current Loop — A2: Deadbeat"
type: theory
status: draft
version: 1.0.1
component: "current-loop-deadbeat"
date: 2026-12-24
---

| Field     | Value                       |
|-----------|-----------------------------|
| Title     | Current Loop — A2: Deadbeat |
| Type      | theory                      |
| Status    | draft                       |
| Version   | 1.0.1                       |
| Component | current-loop-deadbeat       |
| Date      | 2026-12-24                  |

> **Theory document**: Explains the mathematical and engineering principles behind a component or algorithm.
> This document is descriptive — it records the *why* and *how* at a scientific level, independent of any
> specific implementation. Equations use KaTeX ($inline$ and $$block$$). Block diagrams use Mermaid or
> ASCII art.

---

## Overview

A2 (Deadbeat) inverts the discrete current plant model to compute the exact voltage that drives
the current to its reference in one sampling step. This is the minimum physically achievable settling
time (50 µs at 20 kHz). This maximises servo stiffness: the torque response is instantaneous
relative to any outer loop. Thus load disturbances are rejected before position error can accumulate.
A two-step variant reduces noise amplification at the cost of geometric (non-deadbeat) settling.

Operates exclusively in the **20 kHz FOC ISR**. Requires tight electrical RLS convergence ($L_s$,
$R_s$) and the A1 feedforward for decoupling at speed.

---

## Prerequisites

| Symbol         | Meaning                         | Unit |
|----------------|---------------------------------|------|
| $A_d^i, B_d^i$ | Discrete current plant matrices | —    |
| $i^*$          | Current reference (d or q axis) | A    |
| $i[k]$         | Measured current                | A    |
| $V_{dc}$       | DC bus voltage                  | V    |

See `documentation/theory/foc-plant-models.md` for ZOH derivations of $A_d^i$, $B_d^i$.
See `documentation/theory/current-loop-decoupled-pid.md` for the A1 feedforward used alongside A2.

---

## Mathematical Foundation

All current controllers operate on the **decoupled per-axis RL plant** derived in
`documentation/theory/foc-plant-models.md` §1:

$$
i[k+1] = A_d^i \cdot i[k] + B_d^i \cdot v'[k]
$$

A2 inverts this plant model directly and therefore applies the **same A1 feedforward** to its
inversion result. An exact plant inversion is only exact once the coupling it does not model
has been cancelled.

---

## A2 — Deadbeat Current Control

**One-step control law**: Setting $i[k+1] = i^*$ and solving for $v'$:

$$
\boxed{v'[k] = \frac{i^* - A_d^i\, i[k]}{B_d^i}}
$$

The result is clamped to $[-1,\,1]$ (normalised). When the step demand exceeds available voltage,
settling takes more than one sample but remains optimal for the available headroom.

**Two-step variant** (noise robustness): The one-step law amplifies measurement noise by
$1/B_d^i = L_s/T_s^i$, which is large for small inductances. The two-step law solves for the
**minimum-norm input sequence** over a two-sample horizon and applies its first element. It
corrects the reference gain so that the closed loop retains unity DC gain:

$$
v'[k] = \frac{\left((A_d^i)^2 - A_d^i + 1\right) i^* - (A_d^i)^3\, i[k]}{B_d^i\left((A_d^i)^2 + 1\right)}
$$

This reduces the state gain — and hence noise amplification — by roughly half.

**Receding-horizon behaviour**: the law applies only the first element of the sequence. It
recomputes the solution every sample. Thus the two-step law does *not* settle in exactly two samples. The
closed-loop pole is $A_d^i/\left((A_d^i)^2+1\right)$, giving a geometric rather than deadbeat
response. Tracking is nonetheless exact in steady state: the reference gain is obtained by solving

$$
B_d^i\, g_{ref} = 1 - A_d^i + B_d^i\, g_{state}
$$

which forces unity DC gain. Taking the raw minimum-norm reference gain instead leaves a DC gain of
$A_d^i/\left((A_d^i)^2 - A_d^i + 1\right)$: 0.99 at $A_d^i = 0.90$ and 0.80 at $0.61$. The current then settles
1% and 20% below its reference.
This error is worst in the small-$L_s$ regime the variant targets.

The one-step law is unaffected — it places the closed-loop pole at the origin and tracks exactly.

**Model accuracy requirement**: A 10% $L_s$ error leaves a 10% residual error after one step.
Deadbeat is the natural progression after Decoupled PID has validated RLS convergence.

**Decoupling**: the inversion above solves the decoupled plant, so the A1 feedforward terms are
added to $v'$ before the modulation-circle limit. Without them $\omega_e L_s i_q$ enters as an
unmodelled disturbance and the one-step settling property is lost at speed.

**A duty that acts a period late**: on some boards the PWM loads the new compare values at the next
period boundary (E-FOC-HARDWARE). There the voltage computed from $i[k]$ is applied from $k+1$.
Meanwhile $v'[k-1]$ drives the plant:

$$
i[k+1] = A_d^i\, i[k] + B_d^i\, v'[k-1]
$$

The law above, applied unchanged, gives the closed loop $z^2 - A_d^i z + A_d^i = 0$. This is a pole
pair of radius $\sqrt{A_d^i}$ at angle $\arccos\!\left(\sqrt{A_d^i}/2\right)$. On the bench motor
($A_d^i \approx 0.95$ at 20 kHz) that is $|z| = 0.974$ at about 3.4 kHz. The rig showed it as a
3.4–3.7 kHz limit cycle swinging to the voltage limit. The platform can state the delay
(`DutyUpdateDelayPeriods() = 1`). Then the law acts on the current it predicts for the moment its own
duty lands. It predicts it from the measurement and the voltage still in flight:

$$
\hat{i}[k+1] = A_d^i\, i[k] + B_d^i\, v'[k-1], \qquad
v'[k] = \frac{i^* - A_d^i\, \hat{i}[k+1]}{B_d^i}
$$

With an exact model the one-step law then reaches the reference one period later than without the
delay. The two-step law keeps its pole. The voltage in flight is the one the plant receives. It is the
decoupled output after the modulation-circle limit, less the decoupling terms. Thus the law predicts a
saturated step as applied rather than as requested.

**A voltage the model does not account for**: each of these adds a voltage $d$ the law does not see:

- back-EMF fed forward from a flux linkage that is not the motor's;
- what is left of the dead time;
- a resistance error.

With no integral action the law settles with an offset of $B_d^i\, d$. With a late duty the offset is
$B_d^i (1 + A_d^i)\, d$, since the prediction runs the error through the plant a second time. On the
bench motor, the stored flux linkage was 7.0 mWb against the motor's 4.6 mWb. By 275 rad/s this left
+0.23 A at a 0 A setpoint and kept the rotor accelerating. The law therefore estimates $d$ from how far each
measured current lands from the current it predicted for that sample. It subtracts the estimate from
its command:

$$
\hat{d}[k] = \hat{d}[k-1] + \frac{g}{B_d^i}\left(i[k] - \hat{i}[k]\right), \qquad
g = 1 - e^{-\omega_c T_s}
$$

$$
\hat{i}[k+1] = A_d^i\, i[k] + B_d^i \left(v'_{\text{acting}} + \hat{d}[k]\right), \qquad
v'[k] = \frac{i^* - A_d^i\, \hat{i}[k+1]}{B_d^i} - \hat{d}[k]
$$

where $v'_{\text{acting}}$ is the voltage that drives the plant from $k$ to $k+1$. This is $v'[k-1]$ with a
late duty. Without one it is $v'[k]$, and the law itself acts on $i[k]$ as before. The term $\omega_c$
is the current loop's bandwidth setting. With an exact model each prediction comes true. Thus the
estimate leaves the response to the reference untouched. A constant $d$ is removed at a first-order
rate $\omega_c$, the rate at which a PI loop of that bandwidth rejects it. The voltage the plant receives
after the modulation limit drives the estimate, so it does not wind up. The first sample
after a reset only seeds the prediction, since what acted before it is unknown.

The cost is noise: the estimate turns the noise of the measured current into voltage. On the bench
motor's model, a simulation with 38.5 mA of sensor noise puts more noise on the command. It is about a
fifth more at $\omega_c$ = 1885 rad/s and about 85 % more at 8378 rad/s. The same simulation, with a late
duty, stays stable for these inductance errors:

- up to 8378 rad/s, from half to one and a half times the motor's;
- at the 20000 rad/s limit, from 0.7 to 1.3 times.

**Normalisation**: $v'[k]$ (physical volts) normalised identically to the PI output:
$v'_{norm}[k] = v'[k] \cdot \sqrt{3}/V_{dc}$.

**Tuning**: The law is fully determined by $A_d^i, B_d^i$ from RLS; the current loop's bandwidth
sets only how fast the voltage estimate follows. Design choice: one-step vs. two-step variant.

---

## Output Voltage Limit

The output voltage vector is subject to the circular SVM constraint:

$$
\sqrt{(v_d')^2 + (v_q')^2} \leq 1
$$

See `documentation/theory/current-loop-pi.md` — *Output Voltage Limit* — for the full derivation.
Deadbeat has no integral action. The voltage the plant receives after the limit drives its voltage
estimate. Thus windup at the voltage limit does not affect it.

---

## Numerical Properties

| Property                  | Value                                                                                 |
|---------------------------|---------------------------------------------------------------------------------------|
| ISR cost                  | ~4 MACs (cheapest advanced controller); ~12 with the voltage estimate and a late duty |
| Settling time             | 1 sample (one-step); geometric (two-step); one more with a late duty                  |
| Robustness to Rs/Ls error | Low for transients; a steady voltage error is removed at the bandwidth                |
| Requires $\psi_f$         | No (A1 feedforward uses it; an error in it is removed by the estimate)                |
| Requires RLS convergence  | Yes — tight convergence required                                                      |
| Tuning knobs              | 1: the bandwidth, for the voltage estimate (plus the variant choice)                  |

---

## Limitations & Assumptions

- Most sensitive to $L_s$ error of all current controllers. Do not activate until electrical RLS
  has converged (typically after the first few seconds of operation under load).
- The two-step variant halves noise amplification and still tracks exactly, but gives up deadbeat
  settling for a geometric response with pole $A_d^i/\left((A_d^i)^2+1\right)$. Prefer it for
  noisy current measurement or small $L_s$; prefer one-step for maximum servo stiffness.
- Assumes balanced three-phase operation ($i_a + i_b + i_c = 0$).
- Requires accurate electrical angle $\theta_e$. Angle errors couple directly into the dq frame.
- Output subject to the circular SVM constraint — see *Output Voltage Limit* above.

---

## References

1. Krishnan, R. — *Permanent Magnet Synchronous and Brushless DC Motor Drives*, CRC Press, 2010.
2. Åström, K.J. & Wittenmark, B. — *Computer-Controlled Systems*, 3rd ed., Prentice Hall, 1997.
