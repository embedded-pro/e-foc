Feature: Interlock Inputs
  A board can have an enable input and an external fault input. Both stop the motor when they go low
  (REQ-PRO-008, REQ-PRO-009). The enable input is in use by default and stops the motor without a fault;
  the external fault input is off by default and leaves a fault. Neither input starts the motor when it
  returns. The plant description holds an input low for a time, counted from the enable.

  @sil @REQ-PRO-008
  Scenario: A low enable input stops the motor and holds it stopped until a new command
    Given a nominal motor plant
    And the enable input is low for 8000 ms, 2000 ms after enable
    And the motor is already calibrated
    And the motor boots in speed mode
    When the target boots
    And the rotor is aligned
    And the motor is enabled
    And a speed setpoint of 20 rad/s is applied
    Then the state machine shall be in the ready state within 10000 ms
    And the enableInputState read over CAN shall be 1
    And the motor shall refuse to run
    And the enableInputState read over CAN shall become 2 within 30000 ms
    And the state machine shall be in the Ready state
    When the motor is enabled
    Then the state machine shall be in the running state

  @sil @REQ-PRO-008
  Scenario: An enable input that is not used does not stop the motor
    Given a nominal motor plant
    And the enable input is low for 60000 ms, 500 ms after enable
    And the plant response is recorded at 100 Hz for up to 400 samples
    And the motor is already calibrated
    And the motor boots in speed mode
    When the target boots
    And the enableInput is set to 0 over CAN
    And the rotor is aligned
    And the motor is enabled
    And a speed setpoint of 20 rad/s is applied
    And the response is captured for 2000 ms after enable
    Then the state machine shall be in the running state
    And the enableInputState read over CAN shall be 0

  @sil @REQ-PRO-009
  Scenario: A low external fault input faults the drive and cannot be cleared while it is low
    Given a nominal motor plant
    And the external fault input is low for 6000 ms, 2000 ms after enable
    And the motor is already calibrated
    And the motor boots in speed mode
    When the target boots
    And the externalFaultInput is set to 1 over CAN
    And the rotor is aligned
    And the motor is enabled
    And a speed setpoint of 20 rad/s is applied
    Then the state machine shall report an external fault
    And the external fault shall have been broadcast without a request
    And the externalFaultInputState read over CAN shall be 1
    And the externalFaultInputState read over CAN shall become 2 within 30000 ms
    When the fault is cleared
    Then the state machine shall be in the Ready state

  @sil @REQ-PRO-009
  Scenario: The drive refuses to clear an external fault while the input is low
    Given a nominal motor plant
    And the external fault input is low for 600000 ms, 2000 ms after enable
    And the motor is already calibrated
    And the motor boots in torque mode
    When the target boots
    And the externalFaultInput is set to 1 over CAN
    And the rotor is aligned
    And the motor is enabled
    Then the state machine shall report an external fault
    And the drive shall refuse to clear the fault

  @sil @REQ-PRO-008 @REQ-PRO-009 @REQ-COM-001
  Scenario: The interlock settings are stored and read back after a restart
    Given a nominal motor plant
    When the target boots
    Then the enableInput read over CAN shall be 1
    And the externalFaultInput read over CAN shall be 0
    When the enableInput is set to 0 over CAN
    And the externalFaultInput is set to 1 over CAN
    And the target restarts
    Then the enableInput read over CAN shall be 0
    And the externalFaultInput read over CAN shall be 1

  @sil @REQ-PRO-008
  Scenario Outline: A short low enable input ends a calibration for good
    Given a nominal motor plant
    And the enable input is low for 20 ms, <delay> ms after enable
    And the motor boots in speed mode
    When the target boots
    And a full calibration is attempted
    Then the enableInputState read over CAN shall become 2 within 10000 ms
    And the state machine shall be in the Idle state
    And the rotor shall not turn

    Examples:
      | delay |
      | 5     |
      | 60    |
      | 400   |
      | 1500  |
