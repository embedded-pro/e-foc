#include "can-lite/core/CanPayload.hpp"
#include "cucumber_cpp/Steps.hpp"
#include "e-foc-protocol/contract/FocMotorMessages.hpp"
#include "integration_tests/support/CanParameters.hpp"
#include "integration_tests/support/Fixture.hpp"
#include <chrono>
#include <cstdint>
#include <gtest/gtest.h>
#include <optional>
#include <string>

using namespace integration;

namespace
{
    can::FocMotorMode ModeFromName(const std::string& name)
    {
        if (name == "speed")
            return can::FocMotorMode::speed;
        if (name == "position")
            return can::FocMotorMode::position;
        return can::FocMotorMode::torque;
    }

    uint8_t SetpointCommandOf(can::FocMotorMode mode)
    {
        if (mode == can::FocMotorMode::speed)
            return can::focSetSpeedSetpointId;
        if (mode == can::FocMotorMode::position)
            return can::focSetPositionSetpointId;
        return can::focSetTorqueSetpointId;
    }

    void ExpectRefusal(Fixture& fixture, uint8_t command, const hal::Can::Message& payload, can::FocMotorCategoryError reason)
    {
        const auto mark = fixture.MarkCapture();
        EXPECT_FALSE(fixture.SendCanCommand(can::focMotorCategoryId, command, payload, std::chrono::seconds{ 1 })) << "The drive accepted the command";

        const auto error = CapturedResponse(fixture, services::canCategoryErrorResponseMessageTypeId, mark);
        ASSERT_TRUE(error.has_value() && error->size() == 2) << "The drive gave no reason";
        EXPECT_EQ((*error)[0], command);
        EXPECT_EQ((*error)[1], static_cast<uint8_t>(reason));
    }
}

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
    ASSERT_TRUE(fixture.SelectControlMode(ModeFromName(mode))) << "Control mode selection failed";
}

THEN(R"(the drive shall refuse to switch to {word} mode as busy)", (std::string mode))
{
    hal::Can::Message payload;
    payload.push_back(static_cast<uint8_t>(ModeFromName(mode)));
    ExpectRefusal(context.Get<Fixture>(), can::focSelectControlModeId, payload, can::FocMotorCategoryError::busy);
}

THEN(R"(a {word} setpoint shall be refused as a mode mismatch)", (std::string mode))
{
    services::CanPayloadWriter payload;
    payload.WriteFloat32(0.0f);
    ExpectRefusal(context.Get<Fixture>(), SetpointCommandOf(ModeFromName(mode)), payload.Message(), can::FocMotorCategoryError::modeMismatch);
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
