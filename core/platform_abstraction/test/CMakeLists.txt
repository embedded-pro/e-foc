add_executable(e_foc.platform_abstraction_test)
emil_build_for(e_foc.platform_abstraction_test HOST All BOOL E_FOC_BUILD_TESTS)
emil_add_test(e_foc.platform_abstraction_test)

target_link_libraries(e_foc.platform_abstraction_test PUBLIC
    gmock_main
    e_foc.platform_abstraction
    can_lite.test_util
    hal.synchronous_interfaces_test_doubles
    infra.event_test_helper
    infra.timer_test_helper
    e_foc.drivers_mock
)

target_sources(e_foc.platform_abstraction_test PRIVATE
    TestAdcPhaseCurrentMeasurement.cpp
    TestBoardProtection.cpp
    TestDecimatingThreePhaseInverter.cpp
    TestDriveInterlock.cpp
    TestEncoderZero.cpp
    TestFlashOnSynchronousFlash.cpp
    TestLowSideShuntWindow.cpp
    TestNtcThermistor.cpp
    TestPowerStageTrip.cpp
    TestQuadratureEncoderDecorator.cpp
)
