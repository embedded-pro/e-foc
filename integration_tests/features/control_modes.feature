Feature: FOC Control Modes Against a Simulated Plant
  With the motor characteristics supplied to the target at boot and a complete
  calibration restored from non-volatile memory, a switch to another mode keeps
  the alignment the previous mode established. That each mode aligns, enables,
  runs and stops on the nominal plant is covered by the control performance
  scenarios.

  @sil @virtual @REQ-LCY-004
  Scenario: A mode switch out of an aligned Ready runs without a new alignment
    Given a nominal motor plant
    And the motor is already calibrated
    And the motor boots in torque mode
    When the target boots
    And the rotor is aligned
    And the speed control mode is selected
    And the motor is enabled
    And a speed setpoint of 20 rad/s is applied
    Then the state machine shall be in the running state
    When the motor is disabled
    Then the state machine shall be in the Ready state

  @sil @virtual @REQ-LCY-004
  Scenario: A mode switch out of an unaligned Idle still needs an alignment
    Given a nominal motor plant
    And the motor is already calibrated
    And the motor boots in torque mode
    When the target boots
    And the speed control mode is selected
    Then the motor shall refuse to enable

  @sil @virtual @REQ-LCY-004
  Scenario: A running drive refuses another mode and keeps its own
    Given a nominal motor plant
    And the motor is already calibrated
    And the motor boots in torque mode
    When the target boots
    And the rotor is aligned
    And the motor is enabled
    Then the drive shall refuse to switch to speed mode as busy
    And the state machine shall be in the running state
    When a torque setpoint of 0.1 A is applied
    Then a speed setpoint shall be refused as a mode mismatch

  @sil @REQ-LCY-004
  Scenario Outline: A selected mode survives a restart and takes its own setpoint only
    Given a nominal motor plant
    And the motor is already calibrated
    And the motor boots in <boot> mode
    When the target boots
    And the <selected> control mode is selected
    And the target restarts
    And the rotor is aligned
    And a <setpoint> is applied
    Then a <boot> setpoint shall be refused as a mode mismatch
    And a <other> setpoint shall be refused as a mode mismatch

    Examples:
      | boot   | selected | setpoint                     | other    |
      | speed  | torque   | torque setpoint of 0.1 A     | position |
      | torque | speed    | speed setpoint of 10.0 rad/s | position |
      | torque | position | position setpoint of 0.1 rad | speed    |
