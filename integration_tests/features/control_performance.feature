Feature: FOC Control Performance
  Reaching the running state says nothing about how well a loop tracks its
  setpoint. The plant reports its own trajectory on the control-tick time base,
  and the harness measures the step response of each loop: rise time, settling
  time, overshoot, the band the tail still ripples in, and steady-state error.
  The setpoint is applied before the motor is enabled, so enabling is the step
  and the onset is exact.

  The limits below are pinned from a characterisation run against the nominal
  plant (the Teknic M-2310P-LN-04K reference motor) with a margin, and each
  family of laws carries its own row because they are designed to differ:
  two-DOF trades speed for overshoot, deadbeat settles in a sample, sliding mode
  keeps a boundary-layer band.

  Each loop keeps its default PID row here, which measures the envelope through
  the emulated target end to end. The rows of every other law, and the setpoint
  changes of either sign, run in the host model-in-the-loop tests
  (integration_tests/model_in_the_loop), which build the firmware's control-mode
  state machine against the same plant model, measure the same windows and
  assert the same limits in a fraction of the time.

  The rise_ms and tail_pct columns were left permissive when they were added and
  are now pinned, each to twice the worst value six repeated runs of this suite
  measured for its row, rounded up. Twice rather than closer because a run
  reproduces its own numbers but not another run's: a setpoint change made while
  running is timed from a command the host delivers, so the tick it lands on
  moves, and the machine that runs continuous integration does not measure quite
  what a development machine measures. Peak time is printed on the [METRIC] line
  but not asserted, because a law that does not overshoot peaks wherever its tail
  ripple happened to be largest. The tail band is a percentage of the step, not
  of the setpoint the step ends at; the two are the same from rest and differ on
  a change made while running.

  The current loop carries only one setpoint-change row where the outer loops
  carry eight, and records it far more slowly than it records a step from rest.
  A command sent while the motor runs is delivered about half a second of guest
  time after enable, so the recording has to run that long before the window it
  measures even opens, and the rate it can run at is bounded: the interrupt
  writes one sample per tick into a ring of a thousand, the event loop empties
  sixteen of them every millisecond, and a recording that produces more than it
  drains is only safe for as long as the ring can absorb the difference. At the
  control rate that is about a quarter of a second, which is ample for a step
  measured from rest and nowhere near enough for one measured half a second in.

  A quarter of the control rate produces well under what the loop drains, so the
  recording is bounded by its own budget rather than by the ring. The window is
  a fixed number of samples, so a slower rate stretches the time it covers and
  the capture after the setpoint has to stretch with it; the resolution left is
  a fifth of a millisecond, against a transient that rises in under two.

  That row is a PI row, and it carries a standing error: half a second of torque
  leaves the rotor turning, and holding a reversed current against the back-EMF it generates is
  a ramp a PI without feedforward can only follow with an offset, here about a
  fifth of the setpoint. Its limits were pinned while the duty still reached the
  inverter in whole percent, when the overshoot wandered between 9 and 15
  percent and the tail band between 20 and 31; with the duty in Q16 the row
  measures no overshoot and a tail band near 11 percent, well inside both.

  The duty cycle reaches the inverter as a fraction, not in whole percent, so the
  current loops settle into a 10 % band. The PID row holds the rotor: a plain PI
  has no back-EMF feedforward, and the step accelerates a free rotor at some
  2700 rad/s², so the back-EMF it fights ramps at about 70 V/s. A PI tracks a ramp
  with a standing error of the ramp rate over its integral gain, R times the loop
  bandwidth, which is 0.08-0.1 A here: on a free rotor the loop never reaches 90 %
  of the step and has no rise time. The decoupled law feeds the back-EMF forward
  and meets the tight envelope on a free rotor. Their
  rise and tail limits follow the same twice-the-worst rule as the outer loops;
  measured from rest the current rows repeat to the digit from run to run, so
  the figures they are twice of are exact. See
  documentation/verification_and_validation/software-in-the-loop.md.

  The torque-accuracy outline holds the rotor 90 electrical degrees from its aligned position,
  where a phase-A sensor offset lands on the q axis, drifts that sensor 20 mA after the
  calibration and measures the current the winding carries, which the offset refresh of the
  first Start keeps within 1 % plus 5 mA of the command (REQ-CTL-001).

  @REQ-CTL-002
  Scenario Outline: The <algorithm> speed loop steps from rest to 20 rad/s
    Given a nominal motor plant
    And the plant response is recorded at 1000 Hz for up to 800 samples
    And the motor is already calibrated
    And the motor boots in speed mode
    And the speed loop runs the <algorithm> algorithm
    When the target boots
    And the rotor is aligned
    Then the speed loop shall be running the <algorithm> algorithm
    When a speed setpoint of 20 rad/s is applied
    And the motor is enabled
    And the response is captured for 550 ms after enable
    Then the speed step response shall settle into a <band_pct> % band within <settle_ms> ms with overshoot below <overshoot_pct> %
    And the speed step response shall rise within <rise_ms> ms
    And the speed response tail shall stay within <tail_pct> % of the step
    And the steady-state speed error shall be below <error> rad/s
    And the response shall have no dropped samples
    When the motor is disabled
    Then the state machine shall be in the Ready state

    @sil
    Examples:
      | algorithm | band_pct | settle_ms | overshoot_pct | rise_ms | tail_pct | error |
      | pid       | 10       | 60        | 15            | 20      | 6        | 0.5   |

  @REQ-CTL-002
  Scenario Outline: The <algorithm> speed loop follows a setpoint change to <target> rad/s while running
    Given a nominal motor plant
    And the plant response is recorded at 1000 Hz for up to 2000 samples
    And the motor is already calibrated
    And the motor boots in speed mode
    And the speed loop runs the <algorithm> algorithm
    When the target boots
    And the rotor is aligned
    Then the speed loop shall be running the <algorithm> algorithm
    When a speed setpoint of 20 rad/s is applied
    And the motor is enabled
    And the response is captured for 400 ms after enable
    And a speed setpoint of <target> rad/s is applied
    And the response is captured for 550 ms after the last setpoint
    Then the speed step response shall settle into a <band_pct> % band within <settle_ms> ms with overshoot below <overshoot_pct> %
    And the speed step response shall rise within <rise_ms> ms
    And the speed response tail shall stay within <tail_pct> % of the step
    And the steady-state speed error shall be below <error> rad/s
    And the response shall have no dropped samples

    @sil
    Examples:
      | algorithm | target | band_pct | settle_ms | overshoot_pct | rise_ms | tail_pct | error |
      | pid       | 40     | 10       | 60        | 15            | 25      | 5        | 0.5   |

  @sil @REQ-CTL-003
  Scenario Outline: The <algorithm> position loop steps from rest to 1.5 rad
    Given a nominal motor plant
    And the plant response is recorded at 1000 Hz for up to 800 samples
    And the motor is already calibrated
    And the motor boots in position mode
    And the position loop runs the <algorithm> algorithm
    When the target boots
    And the rotor is aligned
    Then the position loop shall be running the <algorithm> algorithm
    When a position setpoint of 1.5 rad is applied
    And the motor is enabled
    And the response is captured for 550 ms after enable
    Then the position step response shall settle into a <band_pct> % band within <settle_ms> ms with overshoot below <overshoot_pct> %
    And the position step response shall rise within <rise_ms> ms
    And the position response tail shall stay within <tail_pct> % of the step
    And the steady-state position error shall be below <error> rad
    And the response shall have no dropped samples
    When the motor is disabled
    Then the state machine shall be in the Ready state

    Examples:
      | algorithm | band_pct | settle_ms | overshoot_pct | rise_ms | tail_pct | error |
      | pid       | 10       | 200       | 15            | 185     | 8        | 0.1   |

  @sil @REQ-CTL-003
  Scenario Outline: The <algorithm> position loop follows a setpoint change to <target> rad while holding
    Given a nominal motor plant
    And the plant response is recorded at 1000 Hz for up to 2000 samples
    And the motor is already calibrated
    And the motor boots in position mode
    And the position loop runs the <algorithm> algorithm
    When the target boots
    And the rotor is aligned
    Then the position loop shall be running the <algorithm> algorithm
    When a position setpoint of 1.5 rad is applied
    And the motor is enabled
    And the response is captured for 400 ms after enable
    And a position setpoint of <target> rad is applied
    And the response is captured for 550 ms after the last setpoint
    Then the position step response shall settle into a <band_pct> % band within <settle_ms> ms with overshoot below <overshoot_pct> %
    And the position step response shall rise within <rise_ms> ms
    And the position response tail shall stay within <tail_pct> % of the step
    And the steady-state position error shall be below <error> rad
    And the response shall have no dropped samples

    Examples:
      | algorithm | target | band_pct | settle_ms | overshoot_pct | rise_ms | tail_pct | error |
      | pid       | -1.5   | 10       | 200       | 15            | 195     | 6        | 0.15  |

  @REQ-CTL-001
  Scenario Outline: The <algorithm> current loop steps to 0.5 A on a held rotor
    Given a nominal motor plant
    And a hand turns the shaft by 0.0001 rad over 1 ms, 0 ms after enable, and holds it
    And the plant response is recorded at 20000 Hz for up to 400 samples
    And the motor is already calibrated
    And the motor boots in torque mode
    And the current loop runs the <algorithm> algorithm
    When the target boots
    And the rotor is aligned
    Then the current loop shall be running the <algorithm> algorithm
    When a torque setpoint of 0.5 A is applied
    And the motor is enabled
    And the response is captured for 15 ms after enable
    Then the current step response shall settle into a <band_pct> % band within <settle_ms> ms with overshoot below <overshoot_pct> %
    And the current step response shall rise within <rise_ms> ms
    And the current response tail shall stay within <tail_pct> % of the step
    And the steady-state current error shall be below <error> A
    And the response shall have no dropped samples
    When the motor is disabled
    Then the state machine shall be in the Ready state

    @sil
    Examples:
      | algorithm | band_pct | settle_ms | overshoot_pct | rise_ms | tail_pct | error |
      | pid       | 10       | 2.5       | 5             | 2.5     | 1        | 0.01  |

  @REQ-CTL-001
  Scenario Outline: The <algorithm> current loop follows a setpoint change to <target> A while running
    Given a nominal motor plant
    And the plant response is recorded at 5000 Hz for up to 10000 samples
    And the motor is already calibrated
    And the motor boots in torque mode
    And the current loop runs the <algorithm> algorithm
    When the target boots
    And the rotor is aligned
    Then the current loop shall be running the <algorithm> algorithm
    When a torque setpoint of 0.5 A is applied
    And the motor is enabled
    And the response is captured for 15 ms after enable
    And a torque setpoint of <target> A is applied
    And the response is captured for 60 ms after the last setpoint
    Then the current step response shall settle into a <band_pct> % band within <settle_ms> ms with overshoot below <overshoot_pct> %
    And the current step response shall rise within <rise_ms> ms
    And the current response tail shall stay within <tail_pct> % of the step
    And the steady-state current error shall be below <error> A
    And the response shall have no dropped samples

    @sil
    Examples:
      | algorithm | target | band_pct | settle_ms | overshoot_pct | rise_ms | tail_pct | error |
      | pid       | -0.5   | 40       | 12        | 30            | 6       | 65       | 0.2   |

  @sil @REQ-CTL-001
  Scenario: The deadbeat current loop steps from rest to 0.5 A when each duty acts a period late
    Given a bench motor plant
    And the plant applies each duty a period late, as the board does
    And the plant response is recorded at 20000 Hz for up to 400 samples
    And the motor is already calibrated
    And the motor boots in torque mode
    And the current loop runs the deadbeat algorithm
    When the target boots
    And the rotor is aligned
    Then the current loop shall be running the deadbeat algorithm
    When a torque setpoint of 0.5 A is applied
    And the motor is enabled
    And the response is captured for 15 ms after enable
    Then the current step response shall settle into a 10 % band within 1 ms with overshoot below 30 %
    And the current response tail shall stay within 16 % of the step
    And the response shall have no dropped samples
    When the motor is disabled
    Then the state machine shall be in the Ready state

  @sil @REQ-CTL-001
  Scenario: The deadbeat current loop holds 0 A at speed when the stored flux linkage is half again too large
    Given a bench motor plant
    And the plant applies each duty a period late, as the board does
    And the plant response is recorded at 5000 Hz for up to 10000 samples
    And the motor is already calibrated
    And the stored calibration is off by:
      | fluxLinkage | 1.5 |
    And the motor boots in torque mode
    And the current loop runs the deadbeat algorithm
    When the target boots
    And the rotor is aligned
    Then the current loop shall be running the deadbeat algorithm
    When the motor is enabled
    And a torque setpoint of 0.5 A is applied
    And the response is captured for 120 ms after the last setpoint
    And a torque setpoint of 0 A is applied
    And the response is captured for 60 ms after the last setpoint
    Then the current step response shall settle into a 10 % band within 1 ms with overshoot below 30 %
    And the current response tail shall stay within 16 % of the step
    And the steady-state current error shall be below 0.02 A
    And the response shall have no dropped samples

  @sil @REQ-CTL-001
  Scenario: The bench motor reaches 400 rad/s with two of its three phases readable
    Given a bench motor plant
    And the plant reads its currents through the bench's current-sense chain
    And the plant response is recorded at 1000 Hz for up to 2000 samples
    And the motor is already calibrated
    And the motor boots in speed mode
    When the target boots
    And the rotor is aligned
    When a speed setpoint of 400 rad/s is applied
    And the motor is enabled
    And the response is captured for 1500 ms after enable
    Then the steady-state speed error shall be below 0.5 rad/s

  @sil @REQ-CTL-001
  Scenario Outline: A held rotor carries the commanded current within 1 % and 5 mA after a 20 mA sensor drift
    Given a bench motor plant
    And the plant response is recorded at 1000 Hz for up to 2000 samples
    And a hand turns the shaft by 0.3927 rad over 100 ms, 0 ms after enable, and holds it
    And the motor is already calibrated
    And the phase A current sensor has drifted by 0.02 A since the calibration
    And the motor boots in torque mode
    When the target boots
    And the rotor is aligned
    And a torque setpoint of <current> A is applied
    And the motor is enabled
    And the response is captured for 2000 ms after enable
    Then the q-axis current shall average between <low> and <high> A from 500 to 2000 ms after enable

    Examples:
      | current | low    | high  |
      | 0.0     | -0.005 | 0.005 |
      | 0.1     | 0.094  | 0.106 |
      | 1.0     | 0.985  | 1.015 |
      | 3.0     | 2.965  | 3.035 |
