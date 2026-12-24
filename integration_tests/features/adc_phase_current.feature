Feature: ADC Phase Current Measurement
  The hardware target reads three-phase motor currents from its ADC peripheral.

  @REQ-HWT-001 @hil
  Scenario: ADC phase current readings are near zero at rest
    Given the hardware target is connected and responding
    When the ADC phase current measurement is requested
    Then the measured phase currents shall each be within 0.5 A of zero
