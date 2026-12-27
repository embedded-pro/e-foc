---
title: "Fault Supervision Design"
type: design
status: draft
version: 0.10.0
component: "supervision"
date: 2026-12-27
---

| Field     | Value                    |
|-----------|--------------------------|
| Title     | Fault Supervision Design |
| Type      | design                   |
| Status    | draft                    |
| Version   | 0.10.0                   |
| Component | supervision              |
| Date      | 2026-12-27               |

---

## Responsibilities

**Is responsible for:**
- Watching an enabled drive from the event loop for effort without motion (REQ-PRO-005). That is torque
  current that asks the rotor to move while the encoder reading stays put.
- Telling the two causes it can tell apart:
  - *stall*: a rotor an outside force pushed against the drive and then held.
  - *encoder loss*: everything else — an encoder that stopped reporting, or a rotor locked before it ever
    moved.
- Raising the fault through the platform fault notifier, as a hardware protection trip is raised.
- Using the drive-wide supervision settings of the configuration record from its next evaluation, and
  leaving stall reporting off when the operator turned it off (REQ-PRO-005).
- Watching an enabled drive for a current it demands but cannot make flow (REQ-PRO-005, Part E). It raises
  *phase missing* when the motor is disconnected while it runs.
- Watching an enabled drive, in every control mode, for an encoder reading that stops dead faster than the rotor
  could physically stop. It raises *encoder loss* (REQ-PRO-005, Part F). This is the watch that covers torque
  mode, where the drive demands no motion for Parts A to C to judge.
- Watching an enabled drive, in every control mode, for a rotor that turns faster than the overspeed limit allows,
  and raising *overspeed* (REQ-PRO-004, Part G).
- Watching an enabled position drive for a position error that stays beyond the operator's following-error
  window for the following-error time. It raises *following error* (REQ-PRO-004, Part H).
- Keeping a thermal model of the motor's winding from its current (REQ-PRO-001, Part I). When the motor is
  overloaded, it folds the drive's current limit back from the peak to the continuous rating.
- Watching an enabled position drive for a rotor carried more than four encoder counts past the software
  position limits. It raises *position limit* (REQ-CTL-007, Part J).
- Inferring the winding's temperature from the online resistance estimate in speed and position mode
  (REQ-PRO-002). It derates the current limit as the temperature nears the temperature limit. At the limit, it
  raises *overtemperature* (REQ-PRO-002, Part K).
- Watching the measured temperature of the power stage, on a board that has a sensor. It derates the current limit
  and raises *overtemperature* in every control mode (REQ-PRO-007, Part N).
- Watching an enabled drive's filtered bus voltage against the operator's bus-voltage limits, and raising
  *overvoltage* or *undervoltage* when it leaves them (REQ-PRO-003, Part L).

---

## Component Details

### Part A — Pushing for motion

Every 10 ms the supervisor reads the encoder reading and what the active drive observes of its own motion.
This observation is the measured torque current, the speed the drive demands and the position error it has
not closed. The
drive *pushes for motion* when two things hold together:

- the torque current is at least the configured fraction of the drive's current limit, and
- the drive demands motion: a position error of at least the configured threshold or, without one, a
  demanded speed of at least the configured threshold.

With a motion profile on (`foc-position.md`, Motion Profile), that position error is the one to the profiled
reference, not to the final setpoint. Thus a move planned within the drive's limits does not read as a demand
the rotor ignores.

The *direction* of the push is the sign of that position error or, without one, of the demanded speed. A
position law that commands the current demands no speed, so the stale speed reference it leaves in the
speed loop is not a demand. A drive holding its position against a load carries current but has no error
to close, so it does not push for motion.

### Part B — The still window

While the drive pushes for motion, the supervisor anchors the encoder reading and counts how long it
stays within the configured excursion of that anchor. Travel beyond the excursion moves the anchor and
starts the count again; noise within it does not. When the count reaches the configured window the
supervisor raises one fault and stays silent until the drive leaves Enabled. Any evaluation in which the
drive does not push for motion clears the count.

```mermaid
stateDiagram-v2
    [*] --> Idle
    Idle --> Watching : Enabled and pushing for motion
    Watching --> Watching : travel beyond the excursion (new anchor)
    Watching --> Idle : not pushing for motion
    Watching --> Reported : still for the whole window, cause reported
    Watching --> Watching : still for the whole window, stall with stall reporting off
    Reported --> Idle : drive leaves Enabled
    Idle --> Idle : not Enabled
```

### Part C — Telling a stall from an encoder loss

An encoder that has stopped reporting cannot show the rotor moving against the drive. A rotor that an
outside force pushes away from where the drive is taking it, and then holds, can — the encoder saw the
push. The supervisor therefore remembers the latest travel of at least the configured excursion that it
saw while the drive was enabled. It remembers whether that travel went against the direction the drive was pushing:

| Latest travel                              | Evidence    | Fault after a still window |
|--------------------------------------------|-------------|----------------------------|
| Against the push, while pushing for motion | overpowered | *stall*                    |
| Along the push, while pushing for motion   | none        | *encoder loss*             |
| While not pushing for motion               | none        | *encoder loss*             |
| None since the drive was enabled           | none        | *encoder loss*             |

Travel is measured from its own anchor, independent of the still window's. Every evaluation takes
part, so a push that crosses the thresholds within one evaluation period is still seen as one. The
evidence is cleared whenever the drive leaves Enabled.

Braking does not count as being overpowered. A drive that brakes towards a position setpoint carries
current against the travel. However, the travel still goes the way the position error points. A speed reversal
is the one case the rule reads wrong. While the rotor still turns the old way, the travel goes against the
new demand. Thus an encoder that freezes during a reversal is reported as a stall. The fault is raised either
way unless stall reporting is off.

### Part D — Settings

The supervisor keeps no settings of its own. It reads the supervision fields of the configuration record
(`service-nvm.md`) at each evaluation. Thus a value written over CAN (`service-can.md`, contract 2.4) is in
force from the next one, in any state. The fields are one set for the whole drive; no control mode has its
own.

| Setting          | Default  | Meaning                                                         |
|------------------|----------|-----------------------------------------------------------------|
| Window           | 0.1 s    | How long the reading has to stay still while the drive pushes   |
| Current fraction | 0.05     | Torque current, as a fraction of the current limit, that counts |
| Demanded speed   | 2 rad/s  | Speed reference that counts as a demand                         |
| Position error   | 0.2 rad  | Mechanical position error that counts as a demand               |
| Excursion        | 0.01 rad | Travel within which the reading counts as still                 |
| Stall reporting  | on       | Whether a stall is raised; encoder loss is always raised        |

A field can be outside its range only if a firmware with wider ranges wrote the record and the
layout was not bumped. Such a field is replaced by its default when the record is loaded at boot (`service-nvm.md`).
Thus the supervisor never runs on a value the wire would refuse, and a query answers the value in force. With stall
reporting off, a still window that ends with the overpowered evidence starts again instead of raising anything.
The supervisor keeps watching. An encoder that stops reporting after the rotor is released is raised as *encoder loss*.

### Part E — Phase loss while running

A second watch, the phase-loss monitor, runs on the same 10 ms period and reports *phase missing* through the
same notifier. It looks for a current the drive demands but cannot make flow: an evaluation counts when

- the drive is Enabled;
- the torque current it demands is at least 10 % of the current limit;
- the torque current it measures is below 20 % of that demand; and
- the rotor turns slower than 10 rad/s.

The span starts at the first evaluation that counts. When the evaluations have counted without a break for
the span, the monitor raises the fault once and stays silent until the drive leaves Enabled. An evaluation
that does not count ends the span; the next one that counts starts a new one.

The demand is the torque current the drive asks its current loop for, after the current limit. What the overload
model (Part I) or the over-temperature derating (Part K) holds back is not demanded. Thus a drive derated towards zero
is not read as a missing phase.

The span is 50 ms, or one current-loop time constant if that is longer. The time constant is 1/ω_c of the
operator's current bandwidth: 1 s at the 1 rad/s minimum. A healthy first-order loop passes a fifth of a step
after 0.22 time constants. Thus a slow loop is never mistaken for an open circuit while its current rises. The automatic
bandwidth is far above 20 rad/s and leaves the span at 50 ms.

The speed condition is what keeps a connected motor from tripping. At standstill there is no back-EMF, and the
whole supply drives current through the winding resistance. For any motor the drive is sized for, that current
is many times the current limit. Thus a current loop that cannot reach a fifth of its demand for 50 ms is pushing
into an open circuit. At speed the back-EMF takes most of the voltage. A speed loop asking for
more than the motor can reach then legitimately demands the current limit while the measured current stays small.
The 10 rad/s bound leaves the back-EMF under 0.3 V on both reference motors.

A cable pulled while the rotor turns faster than that is reported once friction has slowed the rotor below
it. A single open phase is not reported: two phases still carry current and turn the rotor, so the shortfall
never appears. Both limits are recorded in REQ-PRO-005.

The demanded current is what the active drive commands its current loop. In torque mode it is the torque
setpoint after the current envelope. In speed and position modes it is the speed loop's output, or the current
a position law commands directly. The thresholds are fixed; the supervision settings of Part D do not apply.
The current bandwidth is read from the configuration record at every evaluation.

```mermaid
stateDiagram-v2
    [*] --> Idle
    Idle --> Counting : Enabled, demanding current it does not get, rotor slow
    Counting --> Idle : evaluation does not count
    Counting --> Reported : 50 ms counted, phase missing raised
    Reported --> Idle : drive leaves Enabled
```

### Part F — An encoder that stops dead

Parts A to C judge effort against motion, so they need the drive to demand motion. In torque mode it demands
none. A rotor held against its torque is the purpose of a tension or haptic drive, and still while pushing is
not a fault there. An encoder that freezes in torque mode is still visible, from kinematics alone. A turning
rotor cannot stop faster than the torques on it allow, while a frozen reading stops at once.

A third watch, the encoder-freeze monitor, reads the encoder every 1 ms on the event loop while the drive is
Enabled, in every mode. Between two readings it records the travel, and the speed that travel implies over
the longest the interval could have lasted. The timer advances in whole milliseconds, so a measured interval
of n ms lasted at most n + 1. A reading that moved less than half an encoder count is *still*.

When readings turn still right after an interval measured at a speed ω, the rotor must have shed ω within
that interval. Let the rotor decelerate at the largest rate α it can reach. Over an interval of at most T,
while ending slow enough to stay still, the speed it can have averaged is

  ω_max = α·T/2 + √(α·q)

with q one encoder count. √(α·q) is the speed from which it stops within half a count. An encoder that freezes
part-way through that interval leaves it only part of its travel. Thus the interval before it is judged as well.
Measured at ω′ over at most T′, the rotor had T′/2 + T to shed it, and

  ω′_max = α·(T′/2 + T) + √(α·q)

The monitor raises *encoder loss* once when both of these hold:

- either speed exceeds its bound and is at least 20 rad/s;
- the reading then stays still for 5 ms.

The monitor then stays silent until the drive leaves Enabled. Any travel during the
5 ms starts the watch again.

α is twice the calibrated torque constant (`1.5·p·ψ`) times the current limit over the calibrated inertia.
The factor two allows for a load torque as large as the motor's own. The calibration record can have no
inertia or no flux linkage, as after a torque-mode calibration. Then α falls back to twice 2·10⁴ rad/s² per ampere
of current limit. That is about three times the torque-to-inertia ratio of either reference motor
(`theory/foc-plant-models.md`). Thus the fallback is looser than the truth for any motor that light or heavier.

| Drive                 | α (rad/s²) | ω_max at T = 2 ms |
|-----------------------|------------|-------------------|
| Reference, 3 A board  | 32 600     | 40 rad/s          |
| Reference, 20 A emul. | 217 600    | 236 rad/s         |
| Fallback, 3 A board   | 120 000    | 134 rad/s         |

Because the timer only bounds each interval to whole milliseconds, a measured speed can be half the real one.
On the emulated 20 A drive the monitor therefore needs a rotor faster than about 470 rad/s to catch a freeze
between two evaluations. The SIL scenario runs the bench plant, whose 3 A drive bounds α ten times lower.

The 20 rad/s floor is ten counts per millisecond on a 4000-count encoder, so one count of quantisation cannot
make a slow rotor look fast. The 5 ms confirmation lets a collision with an elastic stop show its rebound
before anything is raised. A rigid stop hit fast enough to stop within one interval without rebounding is
reported as *encoder loss*. From the encoder that is indistinguishable from a freeze, and a fault is due
either way.

```mermaid
stateDiagram-v2
    [*] --> Moving
    Moving --> Moving : reading travelled, speed recorded
    Moving --> Suspect : reading still after a speed above ω_max
    Moving --> Resting : reading still after a speed the rotor could shed
    Suspect --> Reported : still for 5 ms, encoder loss raised
    Suspect --> Moving : reading travelled
    Resting --> Moving : reading travelled
    Reported --> Moving : drive leaves Enabled
```

### Part G — Overspeed

A fourth watch, the overspeed monitor, reads the speed the active drive measures. It reads it every 1 ms on the
event loop while the drive is Enabled, in every mode. An evaluation counts when the magnitude of that speed exceeds
110 % of the overspeed limit. Five evaluations that count in a row raise *overspeed* once. The monitor then stays
silent until the drive leaves Enabled. An evaluation that does not count starts the count again. The count and the
report-once latch are the counting form of the sustained condition. The following-error, over-temperature and
target-reached monitors share this condition for their time spans.

The overspeed limit is one drive-wide setting of the configuration record (`service-nvm.md`), read at every
evaluation. Thus a value written over CAN (`service-can.md`, contract 2.9) is in force from the next one:

| Setting         | Default    | Range          | Meaning                                                             |
|-----------------|------------|----------------|---------------------------------------------------------------------|
| Overspeed limit | 1000 rad/s | 1 – 5000 rad/s | Mechanical speed the torque limiter folds against; faulted at 110 % |

The same limit bounds the speed twice before the monitor sees it. The torque cascade folds to zero a current that
pushes the rotor towards it (`foc-torque.md`, Speed Limiter). The control-mode state machine holds a speed
setpoint beyond it at the limit (`state-machine.md`). A healthy drive therefore never reaches 110 %. The
monitor catches an outside torque that drives the rotor past the limit. It also catches a speed or position loop
that overshoots through a tuning or sensor fault, and a load that runs away in position mode.

The speed is the one the drive reports in its motion observation. It is the filtered per-sample speed in torque
mode, and the outer loop's window speed in speed and position modes. Five 1 ms evaluations bound the reaction to
5–6 ms after the speed passes 110 %, inside the 10 ms of REQ-PRO-004. They also keep a single noisy speed sample from
faulting the drive. The fault is raised through the same notifier as the other watches. Thus the drive cuts its
power stage and coasts, as for every other fault.

```mermaid
stateDiagram-v2
    [*] --> Idle
    Idle --> Counting : Enabled and |ω| > 1.1 · limit
    Counting --> Idle : |ω| ≤ 1.1 · limit
    Counting --> Reported : five evaluations in a row, overspeed raised
    Reported --> Idle : drive leaves Enabled
```

### Part H — Following error

A fifth watch, the following-error monitor, reads the position error that the active drive observes. It reads it
every 1 ms on the event loop while the drive is Enabled. The error is the mechanical reference minus the measured
angle, wrapped to half a turn. It is the same error that Part A judges. With a motion profile on
(`foc-position.md`, Motion Profile), the reference is the profiled one. Thus the error is how far the rotor lags
the path the profile plans. A step within the profile's limits then no longer needs a window wider than the step.
Only position mode has a position error. The other modes report zero and are never faulted. An evaluation counts
when the magnitude of the error exceeds the following-error window. The span starts at the first evaluation that
counts. When the evaluations have counted without a break for the following-error time, the monitor raises
*following error* once. It then stays silent until the drive leaves Enabled. An evaluation that does not count ends the span. The span and the report-once latch are a
sustained condition, reset whenever the drive is not Enabled.

| Setting                | Default | Range        | Meaning                                           |
|------------------------|---------|--------------|---------------------------------------------------|
| Following-error window | 0 (off) | 0 – 3.2 rad  | Position error that counts; 0 turns the check off |
| Following-error time   | 0.1 s   | 0.001 – 10 s | How long the error has to stay beyond the window  |

Both are drive-wide limits of the configuration record (`service-nvm.md`), read at every evaluation. Thus a value
written over CAN (`service-can.md`, contract 2.9) is in force from the next one.

The window is off by default because the position setpoint reaches the loop as a step. The error right after a
step is the step itself. It stays beyond any window narrower than the step for as long as the loop needs to
cover the distance. This is about 145 ms for a 1.5 rad step under the position PID on the bench plant. An operator
who commands steps sets the window above the largest step. Alternatively, the operator sets the time above the time
the largest step takes to come inside the window. An operator who streams a smooth setpoint can set both tight.
Parts A to C report a rotor jammed while the drive pushes for motion as a stall, whether or not the window is set.
The following error adds a rotor that moves but does not keep up, such as a load the current limit cannot overcome.

The fault is raised through the same notifier as the other watches. Thus the drive cuts its power stage and
coasts, as for every other fault.

```mermaid
stateDiagram-v2
    [*] --> Idle
    Idle --> Counting : Enabled, window above zero and |error| > window
    Counting --> Idle : |error| ≤ window
    Counting --> Reported : beyond the window for the following-error time, following error raised
    Reported --> Idle : drive leaves Enabled
```

### Part I — Motor overload

A motor is rated for a continuous current it can carry for ever and a peak current it can carry for a limited
time. The board's current limit is a third, flat bound. The overload model keeps the ratings apart. It runs every
1 ms on the event loop, in every state. It updates a thermal state θ, in A², from the torque current the active
drive measures:

  dθ/dt = (i² − θ)/τ,  τ = t_peak / −ln(1 − i_cont²/i_peak²)

τ is chosen so that a cold motor (θ = 0) carrying the peak current reaches θ = i_cont² after exactly the peak
time. While θ stays below i_cont², the drive may carry the peak current. Once θ reaches i_cont², the current limit
folds back to the continuous rating. The limit is released to the peak again only once θ has fallen below half of
i_cont². Thus the limit does not chatter at the threshold. A motor that keeps carrying its continuous rating holds
θ at i_cont² and stays folded back, as it should. A thermal model updates θ; the overload policy reads θ from it and
keeps the fold-back and release.

| Setting            | Default         | Range      | Meaning                                                   |
|--------------------|-----------------|------------|-----------------------------------------------------------|
| Continuous current | 0 (off)         | 0 – 100 A  | Current the motor carries for ever; 0 turns the model off |
| Peak current       | 0 (board limit) | 0 – 100 A  | Current a cold motor may carry for the peak time          |
| Peak time          | 1 s             | 0.1 – 60 s | How long a cold motor may carry the peak current          |

Both ratings are capped at the board's current limit. A continuous rating at or above the peak leaves no overload
regime: the current is limited to the continuous rating flatly. With the continuous rating at zero the model is
off, θ is cleared and the board's limit is in force, as before.

The lifecycle never resets the state. A disabled drive measures no current, so θ decays with τ. Thus a
Disable followed by an Enable does not hand a hot motor its peak again. A reset of the controller does clear it;
the model then assumes a cold motor.

The limit reaches the cascades through the control-mode state machine. The state machine keeps the latest limit.
It hands the limit to the active cascade whenever the model changes it and whenever a mode is activated. Each cascade bounds its q-axis
reference by it in the control interrupt, next to the board's limit (`foc-torque.md`, `foc-speed.md`). A speed or
position law whose output the fold-back cuts keeps integrating up to its own clamp at the board's limit. Thus, when
the limit is released, the current may rise to the peak at once. The law's anti-windup still bounds its state.
Each change of the limit is traced.

```mermaid
stateDiagram-v2
    [*] --> Peak
    Peak --> FoldedBack : θ ≥ i_cont², limit = continuous rating
    FoldedBack --> Peak : θ < 0.5 · i_cont², limit = peak rating
```

### Part J — Software position limit

The software position limits keep the reference and the way to it between the position minimum and maximum
(`foc-position.md`, Software Position Limits). However, an outside force, or an overshoot, can still carry the rotor
past them. A sixth watch, the position-limit monitor, reads the position the loop works on. It reads it every 1 ms
on the event loop while all of these hold:

- position mode is the active mode;
- the drive is Enabled;
- the limits are on.

When the angle lies more than four encoder counts outside the limits, the monitor raises *position limit*
(REQ-CTL-007) once. It then stays silent until the drive leaves Enabled. Four encoder counts are 2π · 4 / resolution,
which is 6.28 mrad with the default 4000-count encoder. The four counts keep a rotor settled on a limit, whose reading dithers by a count, from faulting.

The position is the one the loop works on (`foc-position.md`, Multi-Turn Position). In linear mode it is the
multi-turn position. Thus a rotor pushed past a limit reads as outside it however many turns it is carried. In
circular mode it is the angle wrapped to [−π, π). Thus a rotor pushed past a limit and across the encoder seam reads as far outside the
other limit and still faults. The limits and the encoder resolution are read at
every evaluation, so a limit written over CAN is in force from the next one. Torque and speed mode are not
watched: their travel is not bounded by the limits. The fault is raised through the same notifier as the other
watches, so the drive cuts its power stage and coasts.

```mermaid
stateDiagram-v2
    [*] --> Watching
    Watching --> Reported : more than four counts outside the limits, position limit raised
    Reported --> Watching : drive leaves Enabled
```

### Part K — Winding temperature

The target has no winding-temperature input, so the drive infers the winding's temperature from its resistance
(REQ-PRO-002). In speed and position mode, the online electrical estimator follows the phase resistance R through
its d-axis excitation bursts. A burst lasts 4 s at the start of every 60 s (`service-electrical-ident.md`). Copper's
resistance rises 0.393 % per kelvin. The calibration record holds the resistance R_cal, measured at the calibration
temperature T_cal. With it, the winding is at

T = T_cal + (R / R_cal − 1) / 0.00393

T_cal is a stored drive-wide setting, 25 °C by default. An operator who calibrates a motor that is not at 25 °C
sets it to the motor's temperature at the calibration. The estimator starts from R_cal whenever a calibration is
applied: at boot, after a calibration and when the mode is activated. Thus T reads T_cal until the first burst
after the next Enable has moved it. T then follows the winding at the pace of the bursts, about once a
minute. A winding's thermal time constant of minutes allows this pace. While the drive is stopped the estimate keeps
its last value, which a cooling winding only lowers.

Torque mode runs no electrical estimator: there the temperature is unknown, and the overload model of Part I is
the drive's only thermal protection. Without a calibrated resistance the temperature is unknown as well. The
estimate is the read-only winding-temperature parameter of contract 2.13 (`service-can.md`), not a number while
it is unknown.

**Derating and trip.** An over-temperature monitor reads the estimate every 100 ms on the event loop (REQ-PRO-002).
It acts on it through a first-order filter with a 1 s time constant, started from the first known value. The filter
is the exponential moving average of the numerical toolbox. A winding cannot
move noticeably within a second; an estimate that does is not heat. A cable pulled from a running drive is one. The
open phase reads at once as a resistance 1.6 times the calibrated one, about 170 °C. The phase-loss monitor (Part E)
answers it within its 50 ms span, before the filter has carried the derating anywhere near it. While the filtered
temperature T is known, the monitor derates the drive's current limit linearly over the temperature margin below the
temperature limit T_max. The limit is the full board limit up to T_max − margin, and falls to zero at T_max. The
control mode takes the lower of this limit and the overload model's (Part I). The cascades clamp their q-axis
reference to it as for the overload model. At or above T_max, while the drive is Enabled, the monitor raises
*overtemperature* once. It then stays silent until the drive leaves Enabled. The drive cuts its power stage and coasts, as for the hardware's own
over-temperature trip.

The trip waits 5 s after each entry to Enabled, which is one excitation burst and a margin. This is a sustained
condition timed from the entry to Enabled, not from the temperature crossing the limit. The estimate a stop left
behind is the winding's temperature at the stop. Without the wait, a motor that cooled since would be faulted again
before the first burst had measured it. The derating applies from the first evaluation, on the estimate as it stands, which is
the cautious side. Where the temperature is unknown — torque mode, or no calibrated resistance — the monitor neither
derates nor trips.

| Setting            | Default | Range       | Meaning                                                 |
|--------------------|---------|-------------|---------------------------------------------------------|
| Temperature limit  | 120 °C  | 40 – 200 °C | Winding temperature at which the drive faults           |
| Temperature margin | 15 K    | 1 – 50 K    | Span below the limit over which the current limit falls |

Both are drive-wide limits of the configuration record (`service-nvm.md`), read at every evaluation and settable over
CAN (`service-can.md`, contract 2.14).

```mermaid
stateDiagram-v2
    [*] --> FullLimit
    FullLimit --> Derating : T above limit − margin
    Derating --> FullLimit : T at or below limit − margin
    Derating --> Reported : Enabled for 5 s and T at or above the limit, overtemperature raised
    Reported --> FullLimit : drive leaves Enabled
```

### Part L — Bus-voltage limits

The hardware comparators trip at the bus voltages the power stage survives, which a motor or a supply rated lower
does not. A bus-voltage limit monitor holds the drive to two operator limits inside them (REQ-PRO-003). It takes each
value the bus-voltage service hands on (`service-bus-voltage.md`): a reading every 10 ms, filtered with a 50 ms time
constant. While the drive is Enabled, a value below the minimum raises *undervoltage* once. A value above the maximum
raises *overvoltage* once. The monitor then stays silent until the drive leaves Enabled. The drive cuts its power
stage and coasts, as for a trip of the hardware comparators, and reports the same fault codes.

The filter is the monitor's persistence. A single reading 10 V beyond the bus moves the filtered value by under 2 V.
Thus noise and a short regeneration spike pass. A step of the bus beyond a limit is answered within a few readings. A
step to twice the distance between the bus and the limit is answered at the fourth reading after it. A faster rise is for the hardware
comparators to catch.

The monitor does not watch a stopped drive. A supply switched off while the drive waits in Idle or Ready is no
fault. A drive enabled on a bus outside the limits faults at the first value after the enable, at most 10 ms
later.

| Setting             | Default | Range            | Meaning                                          |
|---------------------|---------|------------------|--------------------------------------------------|
| Bus voltage minimum | 0 V     | 0 – 100 V, 0 off | Filtered bus below which an enabled drive faults |
| Bus voltage maximum | 0 V     | 0 – 100 V, 0 off | Filtered bus above which an enabled drive faults |

Each limit is off at 0 and acts on its own, so a minimum at or above the maximum faults any enabled drive. Both are
drive-wide limits of the configuration record (`service-nvm.md`), read at every value and settable over CAN
(`service-can.md`, contract 2.15).

```mermaid
stateDiagram-v2
    [*] --> Watching
    Watching --> Reported : Enabled and filtered bus below the minimum or above the maximum, undervoltage or overvoltage raised
    Reported --> Watching : drive leaves Enabled
```

### Part M — Peak current for the fault history

A fault record carries the peak torque current of the last 10 ms (`service-fault-history.md`). A peak-current tracker
reads the active drive's measured torque current every millisecond on the event loop and keeps the last ten readings.
The peak is the reading of largest magnitude, with its sign. It raises nothing and has no settings: it only answers the
fault history when the drive enters Fault. Because it samples the one-millisecond reading, the peak is not the largest
phase-current sample of the control interrupt, which does no per-sample bookkeeping.

### Part N — Power-stage temperature

A board may measure the temperature of its power stage with a sensor beside the transistors. A second over-temperature
monitor, with the behaviour of Part K, protects the power stage with it (REQ-PRO-007). It differs from the winding's
monitor in four points:

- **Source.** The temperature is measured, not inferred. It is therefore known in every control mode, torque mode
  included, and needs no calibration.
- **Limits.** The derating start and the temperature limit are facts of the board, not operator settings. They come
  from the board's characteristics. The sensor reads lower than the hottest transistor junction. The limits include
  that difference at the board's full rating.
- **No wait.** The trip does not wait after the entry to Enabled, because a measurement is current at any time. A
  drive enabled at or above the limit faults at the first evaluation.
- **Sensor failure.** An open or shorted sensor gives a reading outside the sensor's range. The monitor acts on
  it at once, without the 1 s filter: the current limit falls to zero and an enabled drive faults.

The drive's current limit is the lowest of three: the overload model's (Part I), the winding's (Part K) and the power
stage's. Both temperature monitors raise the same fault code. On a board without a sensor this monitor does not run.

The sensor does not detect a missing or loose heatsink. Its reading then rises by no more than a warmer room
raises it.

---

## Interfaces

### Provided

| Interface     | Purpose                                                                                                                                                                      | Contract                                                                               |
|---------------|------------------------------------------------------------------------------------------------------------------------------------------------------------------------------|----------------------------------------------------------------------------------------|
| Fault         | Reports a stall, an encoder loss, a missing phase, an overspeed, a following error, a position-limit violation, an over-temperature or a bus outside its limits to its owner | At most once per enable and watch; called from the event loop, never from an interrupt |
| Current limit | Hands the lowest of the three current limits to its owner (Parts I, K and N)                                                                                                 | Called from the event loop when the limit changes                                      |

### Required

| Interface        | Purpose                                                                                    | Contract                                                                     |
|------------------|--------------------------------------------------------------------------------------------|------------------------------------------------------------------------------|
| Active drive     | Lifecycle state and the motion the drive observes                                          | Read every evaluation; the observation is written by the control interrupts  |
| Encoder          | Mechanical angle                                                                           | Read every evaluation while the drive is enabled                             |
| Settings         | The configuration record's supervision fields and limits                                   | Read every evaluation                                                        |
| Bus voltage      | Filtered bus voltage (Part L)                                                              | Handed on every 10 ms from the event loop                                    |
| Stage sensor     | Power-stage temperature and the board's two limits (Part N)                                | Read every 100 ms from the event loop; absent on a board without a sensor    |
| Repeating timer  | 10 ms evaluation period (1 ms for Parts F to I and M)                                      | Runs on the event loop                                                       |
| Kinematic limits | Current limit, encoder resolution, and the calibrated inertia, flux linkage and pole pairs | Read when a still reading follows travel; missing values select the fallback |
