Feature: Disturbance Rejection
  A loop that tracks a setpoint on an unloaded shaft has only done half its job.
  The plant description schedules a signed shaft torque a set time after the
  motor is enabled, the plant reports its trajectory through the disturbance,
  and the harness measures how far the loop was pushed off its setpoint and how
  long it took to come back.

  The torque is small on purpose: with the nominal rotor a step of a few
  millinewton-metres keeps the loop out of current saturation, so the numbers
  measure the control law rather than the current limit.

  The last scenario is the exception, and reaches the current limit on purpose:
  the steady-state demand still fits inside it, so the loop can recover, while
  the transient the step provokes does not, so the recovery runs through a
  saturated command and exercises the anti-windup rather than the linear
  response.

  It reaches the limit by raising the torque rather than by lowering the limit,
  which cannot be done here. Alignment injects open-loop and abandons the attempt
  the moment a phase carries more than the drive says it supports, so the limit
  has a floor: measured against this plant it sits above ten amperes, more than
  half the nominal twenty. Anything low enough to make a millinewton-metre step
  saturate stops the motor aligning at all, and anything alignment survives still
  leaves the loop most of its current. The torque is therefore what moves: half a
  newton-metre asks for about two thirds of what the drive can deliver, which the
  steady state fits inside and the transient does not.

  Its excursion limit is wide because the excursion is: a rotor of seven
  microkilogram-metres-squared loses a great deal of speed in the millisecond
  before the outer loop next runs, and the laws that recover are thrown 205 to
  238 rad/s off a 20 rad/s setpoint before they catch it.

  A step this size asks for about thirteen of the twenty amperes the drive
  allows, so holding it is within reach, and every speed law returns to the
  setpoint within the window. PID and two-DOF once ended it 10.44 rad/s short:
  their PI placed its integral zero at a tenth of the loop bandwidth, and the
  slow closed-loop pole that left (about 10 rad/s) needed half a second to work
  the disturbance off. The zero now sits at a quarter of the bandwidth.

  The rows carry the envelope the product holds on the nominal plant (the Teknic
  M-2310P-LN-04K reference motor). Each loop keeps its PID row here, against a
  positive torque, end to end through the emulated target; every law against a
  torque of either sign runs in the host model-in-the-loop tests
  (integration_tests/model_in_the_loop) with the same limits.

  A recovery time means something only if the torque pushes the loop out of the band.
  Each band is therefore a fraction of the measured deviation, above the ripple the loop
  holds at rest, and a run that never leaves its band fails.

  The position rows run a torque of either sign. PID and two-DOF once carried
  only the positive one, because their PI placed its integral zero at a
  twentieth of the position bandwidth: a step left a tail decaying over a
  second, still some 0.055 rad over the setpoint when the torque arrived, and a
  torque pushing the same way crossed the band. The zero now sits at a fifth of
  the bandwidth, with the proportional term weighting the reference at three
  quarters so that the zero does not overshoot the step.

  The bus can sag as well. A supply that steps to 0.6 of its voltage scales the voltage every
  per-unit command makes, which a law with an integrator absorbs but the sliding-mode law does not;
  the drive measures the bus every 10 ms and scales its duties back, so that law stays at its
  command (REQ-PRO-003).

  @REQ-CTL-002
  Scenario Outline: The <algorithm> speed loop rejects a <torque> Nm torque step while holding 20 rad/s
    Given a nominal motor plant
    And the plant response is recorded at 1000 Hz for up to 1200 samples
    And a torque step of <torque> Nm applied 300 ms after enable
    And the motor is already calibrated
    And the motor boots in speed mode
    And the speed loop runs the <algorithm> algorithm
    When the target boots
    And the rotor is aligned
    Then the speed loop shall be running the <algorithm> algorithm
    When a speed setpoint of 20 rad/s is applied
    And the motor is enabled
    And the response is captured for 750 ms after enable
    Then the speed deviation after the torque step shall stay below <deviation> rad/s
    And the speed shall recover to within <band> rad/s of the setpoint within <recovery_ms> ms of the torque step
    And the response shall have no dropped samples

    @sil
    Examples:
      | algorithm | torque | deviation | band | recovery_ms |
      | pid       | 0.002  | 2.5       | 0.25 | 170         |

  @sil @REQ-CTL-003
  Scenario Outline: The <algorithm> position loop holds 1.5 rad against a <torque> Nm torque step
    Given a nominal motor plant
    And the plant response is recorded at 1000 Hz for up to 1400 samples
    And a torque step of <torque> Nm applied 500 ms after enable
    And the motor is already calibrated
    And the motor boots in position mode
    And the position loop runs the <algorithm> algorithm
    When the target boots
    And the rotor is aligned
    Then the position loop shall be running the <algorithm> algorithm
    When a position setpoint of 1.5 rad is applied
    And the motor is enabled
    And the response is captured for 950 ms after enable
    Then the position deviation after the torque step shall stay below <deviation> rad
    And the position shall recover to within <band> rad of the setpoint within <recovery_ms> ms of the torque step
    And the response shall have no dropped samples

    Examples:
      | algorithm | torque | deviation | band | recovery_ms |
      | pid       | 0.002  | 0.07      | 0.01 | 330         |

  @REQ-CTL-002
  Scenario Outline: The <algorithm> speed loop recovers through a saturated current command
    Given a nominal motor plant
    And the plant response is recorded at 1000 Hz for up to 1200 samples
    And a torque step of 0.5 Nm applied 300 ms after enable
    And the motor is already calibrated
    And the motor boots in speed mode
    And the speed loop runs the <algorithm> algorithm
    When the target boots
    And the rotor is aligned
    Then the speed loop shall be running the <algorithm> algorithm
    When a speed setpoint of 20 rad/s is applied
    And the motor is enabled
    And the response is captured for 750 ms after enable
    Then the speed deviation after the torque step shall stay below 300.0 rad/s
    And the speed shall recover to within 3.0 rad/s of the setpoint within 350 ms of the torque step
    And the response shall have no dropped samples

    @sil
    Examples:
      | algorithm |
      | pid       |

  @sil @REQ-PRO-003
  Scenario: A supply that sags to 0.6 of its voltage leaves the sliding-mode current law at its command
    Given a nominal motor plant
    And the plant response is recorded at 1000 Hz for up to 2000 samples
    And a hand turns the shaft by 0.01 rad over 1 ms, 0 ms after enable, and holds it
    And the supply steps to 0.6 of its voltage 1000 ms after enable
    And the motor is already calibrated
    And the current loop runs the sliding algorithm
    And the motor boots in torque mode
    When the target boots
    And the rotor is aligned
    And a torque setpoint of 1.0 A is applied
    And the motor is enabled
    And the response is captured for 2000 ms after enable
    Then the q-axis current shall average between 0.98 and 1.02 A from 1100 to 2000 ms after enable
