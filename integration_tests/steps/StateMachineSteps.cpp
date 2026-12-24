#include "cucumber_cpp/Steps.hpp"
#include "e-foc-protocol/contract/FocMotorMessages.hpp"
#include "integration_tests/support/Fixture.hpp"
#include <chrono>
#include <gtest/gtest.h>

using namespace integration;

GIVEN(R"(the {word} motor system is initialised with no valid calibration data)", (std::string))
{
    auto& fixture = context.Get<Fixture>();
    ASSERT_TRUE(fixture.WaitForCanHeartbeat()) << "CAN stack not ready";
    (void)fixture.SendCanCommand(can::focMotorCategoryId, can::focStopId);
    ASSERT_TRUE(fixture.SendCommandWhenFree(can::focClearCalibrationId, {}, std::chrono::seconds{ 10 }))
        << "The target did not clear its stored calibration";
}

WHEN(R"(the {word} control mode is selected)", (std::string mode))
{
    auto& fixture = context.Get<Fixture>();
    can::FocMotorMode motorMode = can::FocMotorMode::torque;
    if (mode == "speed")
        motorMode = can::FocMotorMode::speed;
    else if (mode == "position")
        motorMode = can::FocMotorMode::position;
    ASSERT_TRUE(fixture.SelectControlMode(motorMode)) << "Control mode selection failed";
}

WHEN(R"(the calibrate command is issued)")
{
    auto& fixture = context.Get<Fixture>();
    ASSERT_TRUE(fixture.SendCommandWhenFree(can::focIdentifyElectricalId, {}, std::chrono::seconds{ 60 }))
        << "Calibrate command did not complete within 60s";
}

WHEN(R"(a full calibration is attempted)")
{
    // A refused step is the outcome some scenarios look for, so the answer is not checked here
    (void)context.Get<Fixture>().SendCommandWhenFree(can::focCalibrateId, {}, std::chrono::seconds{ 60 });
}

THEN(R"(the state machine shall be in the Ready state)")
{
    auto& fixture = context.Get<Fixture>();
    ASSERT_TRUE(fixture.WaitForMotorState(can::FocMotorState::ready))
        << "Motor state is not ready over CAN telemetry";
}

THEN(R"(the state machine shall be in the Idle state)")
{
    auto& fixture = context.Get<Fixture>();
    ASSERT_TRUE(fixture.WaitForMotorState(can::FocMotorState::idle))
        << "Motor state is not idle over CAN telemetry";
}

THEN(R"(the state machine shall report incomplete calibration)")
{
    auto& fixture = context.Get<Fixture>();
    ASSERT_TRUE(fixture.WaitForMotorState(can::FocMotorState::partialCalibration))
        << "Motor state is not partialCalibration over CAN telemetry";
}
