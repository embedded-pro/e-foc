add_executable(e_foc.model_in_the_loop_test)
emil_build_for(e_foc.model_in_the_loop_test HOST All BOOL E_FOC_BUILD_TESTS)
emil_add_test(e_foc.model_in_the_loop_test)

target_link_libraries(e_foc.model_in_the_loop_test PUBLIC
    gmock_main
    e_foc.model_in_the_loop
)

target_sources(e_foc.model_in_the_loop_test PRIVATE
    TestSupport.hpp
    TestBoardPerformance.cpp
    TestControlPerformance.cpp
    TestControlRobustness.cpp
    TestCurrentStream.cpp
    TestCurrentTuningLimits.cpp
    TestDisturbanceRejection.cpp
    TestIdentificationRobustness.cpp
    TestOnlineRecalibration.cpp
    TestParameterIdentification.cpp
    TestMultiTurnPosition.cpp
    TestPositionProfile.cpp
    TestDelayCompensation.cpp
    TestDriveLimits.cpp
    TestFrictionFeedForward.cpp
    TestSamplingSkew.cpp
    TestTuningLimits.cpp
)
