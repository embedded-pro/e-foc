---
title: "Mechanical Parameters Identification — Friction and Inertia"
type: theory
status: approved
version: 1.0.2
component: "service-mechanical-ident"
date: 2026-12-24
---

| Field     | Value                                                       |
|-----------|-------------------------------------------------------------|
| Title     | Mechanical Parameters Identification — Friction and Inertia |
| Type      | theory                                                      |
| Status    | approved                                                    |
| Version   | 1.0.2                                                       |
| Component | service-mechanical-ident                                    |
| Date      | 2026-12-24                                                  |

## Overview

The mechanical plant parameters are the rotor moment of inertia $J$, the viscous friction coefficient $B$
and the Coulomb (static) friction torque $\tau_0$. Accurate knowledge of them is required to design an
optimal speed or position loop. It is also required to implement feed-forward compensation and to estimate
system health over time.

This identification procedure uses **Recursive Least Squares (RLS)** to fit the parameters of Newton's
rotational equation of motion to real-time measurements of torque and speed/acceleration. The torque is
estimated from $i_q$; the speed and acceleration are derived from the encoder. RLS operates online in every control cycle, converging to the
true parameters as the motor is excited with varying speed profiles.

---

## Prerequisites

| Symbol            | Meaning                                              | Unit      |
|-------------------|------------------------------------------------------|-----------|
| $J$               | Rotor moment of inertia                              | kg·m²     |
| $B$               | Viscous friction coefficient                         | N·m·s/rad |
| $\tau_0$          | Coulomb friction (static offset)                     | N·m       |
| $\tau_e$          | Electrical (motor) torque = $\frac{3}{2}p\psi_f i_q$ | N·m       |
| $\tau_{load}$     | External load torque (treated as disturbance)        | N·m       |
| $\omega$          | Rotor mechanical angular velocity                    | rad/s     |
| $\alpha$          | Rotor angular acceleration = $\dot\omega$            | rad/s²    |
| $\mathbf{\theta}$ | Parameter vector $[\tau_0,\ J,\ B]^T$                | mixed     |
| $\mathbf{\phi}$   | Regressor vector $[1,\ \alpha,\ \omega]^T$           | mixed     |
| $\lambda$         | RLS forgetting factor                                | —         |
| $\mathbf{P}$      | Error covariance matrix (3×3)                        | —         |
| $\mathbf{K}$      | Kalman gain vector (3×1)                             | —         |

---

## Mathematical Foundation

### 1. Mechanical Equation of Motion

The PMSM rotor dynamics are described by Newton's second law for rotation. Assuming viscous friction
and a constant Coulomb friction offset:

$$
\tau_e = J\dot\omega + B\omega + \tau_0 + \tau_{load}
$$

Leaving out the unmeasured load torque (*Worked Example* shows where it goes), this becomes a
**linear regression**:

$$
\tau_e = \mathbf{\phi}^T \mathbf{\theta}
$$

where:

$$
\mathbf{\phi} = \begin{pmatrix}1 \\ \dot\omega \\ \omega\end{pmatrix}, \qquad
\mathbf{\theta} = \begin{pmatrix}\tau_0 \\ J \\ B\end{pmatrix}
$$

The regression form makes the parameter vector $\mathbf{\theta}$ directly estimable from measured
input-output data $(\mathbf{\phi}, \tau_e)$ using least squares.

### 2. Batch Least Squares (Background)

If $N$ measurements are collected:
$$
\mathbf{y} = \mathbf{\Phi}\,\mathbf{\theta} + \mathbf{e}
$$

where $\mathbf{y} \in \mathbb{R}^N$ is the torque sequence, $\mathbf{\Phi} \in \mathbb{R}^{N \times 3}$
is the regressor matrix, and $\mathbf{e}$ is noise. The ordinary least-squares solution is:

$$
\hat{\mathbf{\theta}} = (\mathbf{\Phi}^T\mathbf{\Phi})^{-1}\mathbf{\Phi}^T\mathbf{y}
$$

This requires storing all $N$ measurements and inverting a 3×3 matrix. RLS computes the same result
recursively, processing one sample at a time with $O(n^2)$ cost where $n=3$ is the number of parameters.

### 3. Recursive Least Squares — Derivation

Define the weighted least-squares cost with exponential forgetting factor $\lambda \in (0, 1]$:

$$
J_N = \sum_{k=1}^{N} \lambda^{N-k}\!\left(\tau_e[k] - \mathbf{\phi}[k]^T\hat{\mathbf{\theta}}\right)^2
$$

The exponential weight $\lambda^{N-k}$ discounts older measurements, giving the estimator a finite
effective memory window of $\approx 1/(1-\lambda)$ samples.

Applying the **matrix inversion lemma (Woodbury identity)** to the recursive update of
$\mathbf{P}_N = (\sum_{k=1}^N \lambda^{N-k}\mathbf{\phi}[k]\mathbf{\phi}[k]^T)^{-1}$ yields:

$$
\boxed{
\mathbf{K}[n] = \frac{\mathbf{P}[n-1]\,\mathbf{\phi}[n]}{\lambda + \mathbf{\phi}[n]^T\mathbf{P}[n-1]\,\mathbf{\phi}[n]}
}
$$

$$
\boxed{
\hat{\mathbf{\theta}}[n] = \hat{\mathbf{\theta}}[n-1] + \mathbf{K}[n]\!\left(\tau_e[n] - \mathbf{\phi}[n]^T\hat{\mathbf{\theta}}[n-1]\right)
}
$$

$$
\boxed{
\mathbf{P}[n] = \frac{1}{\lambda}\!\left(\mathbf{I} - \mathbf{K}[n]\,\mathbf{\phi}[n]^T\right)\mathbf{P}[n-1]
}
$$

The scalar $e[n] = \tau_e[n] - \mathbf{\phi}[n]^T\hat{\mathbf{\theta}}[n-1]$ is called the **innovation**
(prediction error). The gain $\mathbf{K}$ weights how much to move the estimate in response to the innovation.

#### Forgetting Factor

For $\lambda = 1$ (no forgetting) the RLS is equivalent to batch LS over the entire history. For
$\lambda < 1$ older data is exponentially discounted. The effective memory window is:

$$
N_{eff} = \frac{1}{1 - \lambda}
$$

With $\lambda = 0.9995$ — the value `RealTimeFrictionAndInertiaEstimator::defaultForgettingFactor`
carries — $N_{eff} = 2000$ observations, 8 s at the shortest observation window of 4 ms. The memory has to span
more than one level of the excitation. Within a single plateau, the intercept and the speed column
are collinear. So a memory shorter than a plateau (the 200 ms that $\lambda = 0.995$ gave with one
observation per millisecond, against a 250 ms dwell) can never separate $B$ from $\tau_0$. With such a memory,
the online friction estimate wandered around zero.

A forgetting factor also inflates the covariance in any direction the regressor does not excite, by
$\lambda^{-1}$ per update. A plateau still informs $B$ and $\tau_0$ but not $J$. So the online
estimator takes plateau samples only while the covariance trace stays under a ceiling. It always takes
accelerating samples; see `documentation/design/service-mechanical-ident.md`
§ *Persistence of Excitation*.

### 4. Torque and Kinematics Estimation

**Torque**: The motor torque is estimated from the q-axis current:

$$
\tau_e = \frac{3}{2}\,p\,\psi_f\,i_q = K_T\, i_q
$$

The torque constant $K_T = \frac{3}{2}p\psi_f$ must be known from the electrical identification stage
or from the motor datasheet.

**Speed**: Measured directly from the encoder as:

$$
\omega[n] = \frac{\theta_m[n] - \theta_m[n-1]}{T_s}
$$

**Acceleration**: Estimated by finite difference of speed:

$$
\dot\omega[n] = \frac{\omega[n] - \omega[n-1]}{T_s}
$$

The double finite difference amplifies measurement noise. A low-pass filter (e.g. moving average) on
$\omega$ before differentiation reduces this effect at the cost of bandwidth.

#### 4.1 The online form: window averages, not samples

At the 20 kHz control rate a single sample of $i_q$ and a second difference of the encoder describe
the same instant closely enough. At the 1 kHz outer-loop rate they do not. The speed difference
$\omega[n] - \omega[n-1]$ of two window-mean speeds is a triangular average of the acceleration.
It is centred one outer sample *earlier* than the instantaneous current $i_q[n]$ it used to be regressed
against. With the speed loop's transients decaying at $\sigma \approx 400$ rad/s, that misalignment
scales the identified inertia by about $e^{-\sigma T} \approx 0.67$. That is the 26–33 % low reading the SIL
first measured.

The online estimator therefore regresses quantities the control interrupt integrates over each outer
period $T$. It takes them the way the one-shot procedure does (see
`documentation/design/service-mechanical-ident.md`, Speed and Acceleration Estimation). An earlier
form regressed $K_T(\bar i_{q,k} + \bar i_{q,k-1})/2$ on $(\bar\omega_k - \bar\omega_{k-1})/T$, with
$\bar\omega_k = (\theta_k - \theta_{k-1})/T$ the speed between the angles latched at the window
boundaries. Those are two single readings, so on a 4000-count encoder the acceleration carried
about 1600 rad/s² of quantisation per count at $T$ = 1 ms. Noise in a regressor biases its
coefficient toward zero: $J$ read about 4 % low in simulation. On the bench motor's plant, the
fit never explained the torque well enough to publish.

The interrupt now accumulates four quantities over each outer period:

- the mean of the positions it sampled relative to the window's start;
- the window's rotation;
- the smallest non-zero encoder step;
- the moments $\overline{i_q}$, $\overline{i_q u}$ and $\overline{i_q u^2}$ of the current, with $u$ a
  sample's place in the window.

The estimator merges $M$ outer windows into an observation window of $T_w = M T$. It sizes $M$ from the
encoder count, at least 4. From three consecutive observation windows with mean positions
$\bar\theta_{k-2}, \bar\theta_{k-1}, \bar\theta_k$, it regresses

$$
\boxed{K_T\,\tilde i_q = J\,\frac{\bar\theta_k - 2\bar\theta_{k-1} + \bar\theta_{k-2}}{T_w^2}
+ B\,\frac{\bar\theta_k - \bar\theta_{k-2}}{2T_w} + \tau_0}
$$

where $\tilde i_q$ is the current weighted by the quadratic B-spline that the second difference of three
window means puts on the acceleration. The weights are $u^2/2$ over the first window, $1/2 + u(1-u)$ over
the second and $(1-u)^2/2$ over the third. The moments are what make that weighting exact when windows are
merged. In the merged window, $u$ is $(j + u_j)/M$ for outer window $j$, and its square expands into the three
moments of each outer window. Both sides then describe the same instant, the middle of the middle
window. A window mean carries little of the quantisation of any one reading. The regression runs
in milli-newton-metres against micro-unit $J$ and $B$, so its three columns are of order one on these
rotors.

#### 4.2 Viscous friction from constant-speed runs

The viscous term of the full regression also takes the torque of every transient and every ripple. On the rig, this
outweighed the small difference friction makes between two constant speeds. The online estimator therefore takes $B$
from a second fit. Each run of observations whose speed stays within a band of the run's mean contributes one point.
The point is its mean speed against its mean torque less $J$ times the run's mean acceleration. The slope of the line
through those points, weighted by run length, is $B$. Within a run, the speed loop answers every dip with torque. A
loop that ripples there swings the torque against the acceleration. Either would decide a slope fitted to the
observations themselves; the means carry neither. The moments decay with the regression's forgetting factor, so a
long run at one speed narrows the spread rather than inflating a covariance. The coefficient $B$ is the same in both
directions of rotation while the intercepts are not. So the slope is pooled over the runs of both, each about its own
means; see
`documentation/design/service-mechanical-ident.md`, *Online Inertia and Friction Estimation*.

### 5. Convergence Criteria

The offline identification has converged to reliable estimates when:

1. **Innovation is small**: $|e[n]| = |\tau_e[n] - \mathbf{\phi}[n]^T\hat{\mathbf{\theta}}[n]| < \epsilon_e$

   This indicates the model fits the data well (low residual error).

2. **Covariance trace is small**: $\mathrm{tr}(\mathbf{P}[n]) < \epsilon_P$

   This indicates the covariance has collapsed (the estimator is no longer updating significantly),
   i.e. the estimate has stabilised.

The two thresholds in use: $\epsilon_e = 10^{-4}$ and $\epsilon_P = 20\,(1 - \lambda)$, which is
$10^{-2}$ at $\lambda = 0.9995$.

A small $\mathrm{tr}(\mathbf{P}[n])$ says that the data constrained every parameter. It does not say that the
model is right; the innovation tests that.

Both procedures also require the observations to have included enough accelerating samples, which
identifies $J$. They also require the observations to span more than one speed (a quarter of the fastest
seen), which separates $B$ from $\tau_0$.

The online estimator does not use the instantaneous innovation. The 0.1 mN·m threshold sits under the
torque ripple any real drive has, so it was met by chance. It publishes once both conditions hold:

- it has observed a thousand outer-loop periods (one second) since its seed;
- its exponentially averaged residual is under a quarter of the averaged output in RMS terms.

The fit then explains the torque it sees, apart from the ripple a real drive has and no term of the model
carries.

### 6. Observability Requirement

RLS identifies $J$, $B$, and $\tau_0$ simultaneously only if the regressor matrix $\mathbf{\Phi}$
is **persistently exciting** of order 3. That is, the columns $[1, \dot\omega, \omega]$ are linearly
independent over the observation window. In practice this requires:

- $\dot\omega \neq 0$: the motor must accelerate and decelerate (constant-speed operation cannot
  identify $J$).
- $\omega$ must vary over a sufficient range to separate $B\omega$ from $\tau_0$.
- Both positive and negative torques should appear if possible (else $\tau_0$ is poorly identified).

A typical identification profile: triangular speed reference — ramp up, hold briefly, ramp down —
repeated $\ge 2$ times.

---

## Block Diagrams

### RLS Signal Flow

```mermaid
graph TD
    ENC[Encoder θ_m] --> SPD[Speed ω\nfinite difference]
    SPD --> ACC[Acceleration α\nfinite difference]
    IQ[Current i_q] --> TRQ[Torque τ_e\n= K_T · i_q]

    ACC --> REG[Regressor φ\n= &#91;1, α, ω&#93;]
    SPD --> REG

    REG --> KG[Gain K\n= P·φ / λ + φᵀPφ]
    TRQ --> INN[Innovation e\n= τ_e − φᵀθ̂]
    KG --> UPD[θ̂ update\nθ̂ += K·e]
    INN --> UPD
    REG --> COV[P update\nP = 1/λ·I−Kφᵀ·P]
    KG --> COV

    UPD --> OUT_J[Ĵ = θ̂&#91;1&#93;]
    UPD --> OUT_B[B̂ = θ̂&#91;2&#93;]
    UPD --> OUT_T[τ̂₀ = θ̂&#91;0&#93;]

    COV --> CONV{Convergence\ncheck}
    UPD --> CONV
    CONV -->|tr P < ε_P\nAND &#124;e&#124; < ε_e| DONE[Converged]
```

### Effective Memory Window (Forgetting Factor)

![RLS forgetting factor effective memory window](../tikz/images/forgetting-factor.svg)

```{=latex}
\input{forgetting-factor.tex}
```

---

## Numerical Properties

| Property                       | Value / Condition                                                                     |
|--------------------------------|---------------------------------------------------------------------------------------|
| Parameter vector size          | 3: $[\tau_0,\ J,\ B]^T$                                                               |
| Covariance matrix              | $3\times 3$ symmetric positive definite                                               |
| Forgetting factor (online)     | $\lambda = 0.9995$                                                                    |
| Effective window (online)      | $N_{eff} = 1/(1-\lambda) = 2000$ observations (8 s at 4 ms observation windows)       |
| Convergence check $\epsilon_e$ | $10^{-4}$ (innovation threshold)                                                      |
| Convergence check $\epsilon_P$ | $10^{-2}$ (covariance trace threshold)                                                |
| RLS per-step cost              | $O(n^2) = O(9)$ — 9 multiply-add ops for $n=3$                                        |
| Numerical stability            | $\mathbf{P}$ can become indefinite; use regularisation if $\lambda < 1$ for long runs |
| Initialisation                 | $\mathbf{P}_0 = \alpha_0 \mathbf{I}$, $\hat{\mathbf{\theta}}_0 = \mathbf{0}$          |

### Sensitivity Analysis

| Source of Error                | Effect                                                               |
|--------------------------------|----------------------------------------------------------------------|
| $K_T$ error                    | All parameters scaled proportionally ($\tau_e$ is biased)            |
| Encoder quantisation           | Noise on $\alpha$ biases $J$ low; difference window-mean positions   |
| Constant-speed operation       | $J$ unidentifiable ($\dot\omega = 0$ makes regressor rank-deficient) |
| Very short identification time | $\mathbf{P}$ not collapsed; noisy estimates                          |
| $\lambda$ too large            | Slow convergence to parameter changes                                |
| $\lambda$ too small            | Noisy, unstable estimates at steady state                            |

---

## Worked Example

Motor: $J = 2 \times 10^{-4}\ \text{kg·m}^2$, $B = 5 \times 10^{-4}\ \text{N·m·s/rad}$,
$\tau_0 = 0.01\ \text{N·m}$, $K_T = 0.3\ \text{N·m/A}$, $f_s = 1\ \text{kHz}$.

**Regressor at one sample** with $\dot\omega = 50\ \text{rad/s}^2$, $\omega = 100\ \text{rad/s}$,
$i_q = 2\ \text{A}$:

$$
\mathbf{\phi} = \begin{pmatrix}1\\ 50\\ 100\end{pmatrix}, \quad
\tau_e = K_T\, i_q = 0.3 \times 2 = 0.6\ \text{N·m}
$$

**True output**:

$$
\mathbf{\phi}^T\mathbf{\theta}_{true} = 0.01 + 50 \times 2\times10^{-4} + 100 \times 5\times10^{-4}
= 0.01 + 0.01 + 0.05 = 0.07\ \text{N·m}
$$

The difference 0.6 − 0.07 = 0.53 N·m is the load torque $\tau_{load}$. A constant load does not average out. It
is indistinguishable from the constant column of the regressor, so the fit absorbs it:
$\hat\tau_0$ tends to $0.01 + 0.53 = 0.54$ N·m. $J$ and $B$ stay correct. Only a load that varies around zero over
$N_{eff}$ samples averages out.

---

## Limitations & Assumptions

- **Assumes**: $\tau_{load}$ is zero mean over the effective window. A constant load is attributed to $\tau_0$; a
  load that follows the speed or the acceleration is attributed to $B$ or $J$.
- **Assumes**: Motor torque constant $K_T$ is known a priori (from electrical identification).
- **Assumes**: The mechanical system is linear in $J$, $B$, $\tau_0$ — nonlinear effects (e.g.
  position-dependent cogging, Stribeck friction) are not modelled.
- **Does not handle**: Rapidly varying $J$ (e.g. moving load). The estimate follows a change over the
  $N_{eff} = 2000$ observations of its window, 8 s or more.
- **Does not handle**: Identification in the presence of external vibration or impact loads.

## References

1. Ljung, L. — *System Identification: Theory for the User*, 2nd ed., Prentice Hall, 1999.
2. Åström, K.J. & Wittenmark, B. — *Adaptive Control*, 2nd ed., Addison-Wesley, 1995.
3. Kim, J.-H. et al. — "Online Parameter Identification of PMSM Using Recursive Least-Squares Algorithm",
   *IEEE International Electric Machines and Drives Conference*, 2007.
