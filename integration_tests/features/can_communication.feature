Feature: CAN Bus Communication
  The hardware target sends the CAN frame its terminal asks for and reports the frame it receives.

  @REQ-HWT-001 @hil
  Scenario: A terminal command puts a CAN frame on the bus
    Given the hardware target is connected and responding
    When the terminal is told to send a CAN frame
    Then that CAN frame shall arrive on the bus

  @REQ-HWT-001 @hil
  Scenario: A CAN frame on the bus is reported on the terminal
    Given the hardware target is connected and responding
    And the hardware target listens on the CAN bus
    When a CAN frame is sent to the hardware target
    Then the terminal shall report the identifier and the data of that frame
