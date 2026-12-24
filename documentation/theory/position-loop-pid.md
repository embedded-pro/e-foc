---
title: "Position Loop — PI (Baseline)"
type: theory
status: draft
version: 1.4.1
component: "position-loop-pid"
date: 2026-12-24
---

| Field     | Value                         |
|-----------|-------------------------------|
| Title     | Position Loop — PI (Baseline) |
| Type      | theory                        |
| Status    | draft                         |
| Version   | 1.4.1                         |
| Component | position-loop-pid             |
| Date      | 2026-12-24                    |

> **Theory document**: Explains the mathematical and engineering principles behind a component or algorithm.
> This document is descriptive — it records the *why* and *how* at a scientific level, independent of any
> specific implementation. Equations use KaTeX ($inline$ and $$block$$). Block diagrams use Mermaid or
> ASCII art.

---

## Overview

The baseline position controller converts position error into a speed reference $\omega_m^*$ for
the inner speed loop. Under cascade separation — inner speed loop bandwidth at least 5× the position
bandwidth — the closed-loop position bandwidth equals $K_p$ directly. No parameter identification is
required.

The law is a **PI**, not the pure P this chapter derives. The derivation below is the P design the
cascade shipped with. It is still the way to read the proportional path. The integral term removes the
standing error a speed disturbance leaves while the rotor moves. The design in *Integral zero and
reference weighting* below fixes the integral's zero and the reference weight, not the loop tunings.
*A rotor that stands still* describes how the law treats a rotor that stands still.

Operates exclusively in the **1 kHz outer handler**.

---

## Prerequisites

| Symbol           | Meaning                                              | Unit  |
|------------------|------------------------------------------------------|-------|
| $\omega_{bw}^p$  | Desired closed-loop position bandwidth               | rad/s |
| $\omega_{bw}^s$  | Inner speed-loop closed-loop bandwidth               | rad/s |
| $\omega_{m,max}$ | Maximum mechanical angular velocity (hardware limit) | rad/s |
| $T_s^o$          | Outer loop sample period ($= 1$ ms)                  | s     |

See `documentation/theory/foc-plant-models.md` §3 for the position plant derivation.

---

## Mathematical Foundation

### Plant Model

Under cascade separation (treating the speed loop as ideal, $\omega_m \approx \omega_m^*$), the
position dynamics reduce to a pure integrator:

$$
\frac{d\theta_m}{dt} = \omega_m
$$

Transfer function from $\omega_m^*$ to $\theta_m$:

$$
G_\theta(s) = \frac{1}{s}
$$

### P Controller Design

A proportional controller $C(s) = K_p$ closes the integrator loop. This is the proportional path of
the implemented PI; see the note in the Overview:

$$
\boxed{\omega_m^*[k] = K_p \cdot \mathrm{wrap}\bigl(\theta_m^*[k] - \theta_m[k]\bigr)}
$$

The closed-loop transfer function is:

$$
\frac{\Theta_m(s)}{\Theta_m^*(s)} = \frac{K_p}{s + K_p}
$$

The position bandwidth equals the proportional gain directly:

$$
\omega_{bw}^p = K_p
$$

**Bandwidth selection**: Cascade separation requires:

$$
K_p = \omega_{bw}^p \leq \frac{\omega_{bw}^s}{5}
$$

This is a damping guideline, not a stability limit. With a first-order speed loop, the position loop
has $\zeta = \tfrac{1}{2}\sqrt{\omega_{bw}^s/K_p}$, 1.12 at the guideline.

### Angle-Error Wrapping

Position error must be wrapped to $(-\pi, \pi]$ to ensure the shortest arc is always taken:

$$
e_\theta[k] = \mathrm{wrap}\bigl(\theta_m^*[k] - \theta_m[k]\bigr)
$$

$$
\mathrm{wrap}(x) = x - 2\pi\, \mathrm{round}\!\left(\frac{x}{2\pi}\right)
$$

Without wrapping, a $+3.1$ rad reference reached from $-3.1$ rad would command a $6.2$ rad
(354°) rotation through the long arc. The short arc is only $0.08$ rad.

**Inside software position limits.** With a position minimum and maximum set (`foc-position.md`,
Software Position Limits), the short arc can leave the travel. From $2.9$ rad to $-2.9$ rad within
limits of $\pm 3$ rad, it crosses the seam, outside the limits. The reference is then held in
$[\theta_{min}, \theta_{max}]$. Every difference, the error and both steps of the velocity form,
is the plain difference: $x$ replaces $\mathrm{wrap}(x)$. The interval never contains the seam,
so neither the reference nor the measured angle crosses it. The plain difference is the way that
stays inside, $-5.8$ rad back through zero.

A step longer than $\pi / b$, about $4.2$ rad, saturates the velocity form on its first sample, which
only the limits make possible. A velocity form that simply clamps would drop the part of
$K_p\,b\,\Delta\theta^*$ beyond the speed envelope. It would leave the integral alone to close it, a tail of
more than a second on a $5$ rad move. The law instead holds that part back, $h[k]$ below. It applies it
as the rotor's own steps bring the output inside the clamp, which is what a positional
$K_p\,(b\,\theta^* - \theta)$ would do. In the software-in-the-loop run, a $5$ rad move between
$\pm 3$ rad limits reaches the $6.28$ mrad target window in about $0.5$ s, not $1.4$ s. Only the reference's
share is held back. What the clamp takes from the integral or the measured steps is dropped as before, so the
anti-windup is unchanged. A law that never saturates on a reference step behaves exactly as without it.

### Integral zero and reference weighting

The integral zero sits at a fifth of the position bandwidth, $K_i = 0.2\,\omega_{bw}^p K_p$. The
proportional term acts on $b\,\theta^* - \theta$ with $b = 0.75$ rather than on the error:

$$
\omega_m^*[k] = \omega_m^*[k-1] + K_p\left(b\,\Delta\theta^*[k] - \Delta\theta_m[k]\right) + K_i T_s^o\, e_\theta[k]
$$

in the velocity form the implementation uses, with every difference wrapped as the error is. With the
output normalised to the speed envelope and clamped to $[-1, 1]$, the reference's share
$r[k] = h[k-1] + K_p\,b\,\Delta\theta^*[k]$ enters the sum. The part of what the clamp removes that has
the sign of $r[k]$, at most $|r[k]|$, is held back as $h[k]$ for the next sample.

The zero used to sit at the integral weight times the bandwidth, a twentieth of it with the default
weight. That places a slow closed-loop pole just beside the zero. The pair leaves a tail whose
size is the residue of that pole. Under an ideal speed loop at $\omega_{bw}^p = 18.85$ rad/s, the
poles fall at $-0.995$ and $-17.9$ rad/s against a zero at $-0.94$. A 1.5 rad step keeps some
0.089 rad of overshoot that decays over a second — 0.055 rad is still there half a second later. A
torque step pushing the same way as that tail starts its excursion already most of the way across a
0.08 rad recovery band.

Moving the zero up to $\omega_{bw}^p/5$ alone shortens the tail but makes it larger, because the zero
also lies in the reference path. Weighting the reference in the proportional term takes the zero out
of the reference path without touching disturbance rejection. Disturbance rejection sees the full
$K_p$ through $\Delta\theta_m$. With $b = 0.75$ a 1.5 rad step overshoots by well under 1 % and is within 0.01 rad
of the setpoint 450 ms after the step.

The weight has a price under a moving setpoint. A constant velocity reference $\dot{\theta}^*$ leaves
the proportional term $(1 - b)\,K_p\,\dot{\theta}^* T_s^o$ short every period. The integral can
only make that up from a standing error, $e_\theta = (1 - b)\,\dot{\theta}^* / (0.2\,\omega_{bw}^p)$:
0.13 rad at 2 rad/s. That is a quarter more than the P design's $\dot{\theta}^* / \omega_{bw}^p$.

### A rotor that stands still

While the measured speed is under 2 % of the speed envelope, a relaxation of the command replaces the
integral step. That speed is about 1.2 rad/s at the default bandwidth, less than one count per period on a
4000-count encoder. The command relaxes towards the speed the error alone calls for, at the integral's own
rate:

$$
\omega_m^*[k] = \omega_m^*[k-1] + K_p\left(b\,\Delta\theta^*[k] - \Delta\theta_m[k]\right) + \alpha\left(K_p\, e_\theta[k] - \omega_m^*[k-1]\right), \qquad \alpha = 0.2\,\omega_{bw}^p T_s^o
$$

From a zero command the relaxation is exactly the integral step, so a step from rest starts as before.
What it removes is the integral's memory while nothing moves. The weighted proportional term leaves
$(1 - b)\,K_p$ of every setpoint change for the integral to supply. On a smooth shaft, the
integral finishes that while the rotor approaches. A detent or dry friction that stops the rotor near
the setpoint used to leave it unfinished, or winding. The command grew while the rotor stood still. The
speed loop's integral raised the torque until the rotor broke away. The excess carried it past the
setpoint, and the cycle repeated. On the bench, 24 detents a revolution about 4 mN·m deep and
3.7 mN·m of dry friction made it a limit cycle. The cycle was ±0.17 rad every 1.5 s at 1 rad.

Relaxed, the command settles at $K_p e_\theta$, and the speed loop's integral supplies whatever
torque holds the rotor. The rotor creeps onto the setpoint as it does under Cascade P. Nothing is lost at
rest: every speed law rejects a constant torque with no speed error. So no disturbance needs the
position integral to hold a stationary rotor.

### Profile velocity feed-forward

While a motion profile is active (`position-motion-profile.md`) the reference is $r$ with velocity $\dot r$.
The velocity-form PI keeps its state on the normalised error and its clamp as before. The law adds $\dot r$ to
the speed reference after the clamped state, so the feed-forward cannot wind the integral up. The acceleration
feed-forward $J\ddot r / K_t$ joins the q-axis current. The reference weight $b = 0.75$ shapes the response to a
step the loop is given whole. A profiled reference is already shaped and its velocity is fed forward, so $b = 1$
while a profile is active. This makes the output $K_p\,e$ plus the integral plus $\dot r$ and leaves no part of the
reference for the integral to supply. Without a profile $\dot r = 0$, $b = 0.75$ and the output is unchanged.

### Output Limiting

The speed reference is clamped to $\pm\omega_{m,max}$ to prevent demanding speeds beyond the
mechanical or electrical limits of the drive:

$$
\omega_m^*[k] = \mathrm{clamp}\bigl(\omega_m^*[k-1] + \Delta\omega_m^*[k],\ -\omega_{m,max},\ \omega_{m,max}\bigr)
$$

where $\Delta\omega_m^*[k]$ is the increment of the velocity form (*Integral zero and reference weighting*).

---

## Numerical Properties

| Property                    | Value                                                                                  |
|-----------------------------|----------------------------------------------------------------------------------------|
| Ops per 1 kHz cycle         | About 5 MACs, 3 angle differences, 1 clamp                                             |
| Steady-state position error | $(1 - b)\,\dot{\theta}^* / (0.2\,\omega_{bw}^p)$ under a constant velocity reference   |
| Steady-state error at rest  | Zero (no steady velocity → no position error)                                          |
| Requires J, Bf              | No                                                                                     |
| Tuning knobs                | 1 ($K_p = \omega_{bw}^p$); the integral zero and reference weight are design constants |

---

## Limitations & Assumptions

- Treats the speed loop as ideal. Valid when $\omega_{bw}^s \geq 5\, \omega_{bw}^p$.
- Under a constant velocity reference $\dot{\theta}_m^* \neq 0$ the law keeps a standing tracking
  error (*Integral zero and reference weighting*). Velocity feedforward (as in P2 / Cascade P)
  addresses it without the integral's phase cost.
- A setpoint between two cogging detents sits where the cogging torque pushes the rotor away from it.
  The loop holds there only while its stiffness, $2 J\,\omega_{bw}^s\,\omega_{bw}^p$, exceeds the
  cogging's, the detent count times its depth. On the bench at the default bandwidths (100 rad/s
  speed, 18.8 rad/s position), the loop's 0.047 N·m/rad is half the cogging's 0.096. The
  rotor steps between the neighbouring detents instead; 3.0 rad is such a setpoint there. Cascade P does the same. The calibration's cogging
  map removes the cogging from what the loop has to hold (`service-cogging-compensation.md`), and
  with it every position law holds 3.0 rad (REQ-CTL-003).
- No disturbance rejection beyond what the speed loop provides.
- Encoder noise enters the position estimate. A state observer upstream improves robustness.

---

## References

1. Krishnan, R. — *Permanent Magnet Synchronous and Brushless DC Motor Drives*, CRC Press, 2010.
2. Åström, K.J. & Wittenmark, B. — *Computer-Controlled Systems*, 3rd ed., Prentice Hall, 1997.
