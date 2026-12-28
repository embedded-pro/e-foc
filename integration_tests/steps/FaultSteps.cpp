#include "cucumber_cpp/Steps.hpp"
#include "e-foc-protocol/contract/FocMotorMessages.hpp"
#include "integration_tests/support/CanParameters.hpp"
#include "integration_tests/support/Fixture.hpp"
#include <chrono>
#include <cmath>
#include <gtest/gtest.h>
#include <optional>
#include <string>
#include <thread>
#include <unistd.h>

using namespace integration;

namespace
{
    std::optional<can::FocFaultCode> FaultCodeFromName(const std::string& name)
    {
        if (name == "overcurrent")
            return can::FocFaultCode::overCurrent;
        if (name == "overvoltage")
            return can::FocFaultCode::overVoltage;
        if (name == "undervoltage")
            return can::FocFaultCode::underVoltage;
        if (name == "overtemperature")
            return can::FocFaultCode::overTemperature;
        if (name == "sensor")
            return can::FocFaultCode::sensorFault;
        if (name == "stall")
            return can::FocFaultCode::stall;
        if (name == "missing-phase")
            return can::FocFaultCode::phaseMissing;
        if (name == "hardware")
            return can::FocFaultCode::hardwareFault;
        if (name == "calibration")
            return can::FocFaultCode::calibrationFailed;
        if (name == "overspeed")
            return can::FocFaultCode::overSpeed;
        if (name == "following-error")
            return can::FocFaultCode::followingError;
        if (name == "command-timeout")
            return can::FocFaultCode::commandTimeout;
        if (name == "position-limit")
            return can::FocFaultCode::positionLimit;
        if (name == "external")
            return can::FocFaultCode::externalFault;
        return std::nullopt;
    }

    // Longer than the 250 ms the board's protection condition must stay clear before a clear is accepted
    constexpr auto kClearWindow = std::chrono::seconds{ 3 };

    bool ClearFault(Fixture& fixture)
    {
        const auto deadline = std::chrono::steady_clock::now() + kClearWindow;
        while (std::chrono::steady_clock::now() < deadline)
        {
            if (fixture.SendCanCommand(can::focMotorCategoryId, can::focClearFaultId, {}, std::chrono::milliseconds{ 500 }))
                return true;
            std::this_thread::sleep_for(std::chrono::milliseconds{ 100 });
        }
        return false;
    }
}

THEN(R"(the state machine shall report a(n) {word} fault)", (std::string fault))
{
    auto& fixture = context.Get<Fixture>();
    const auto expected = FaultCodeFromName(fault);
    ASSERT_TRUE(expected.has_value()) << "Unknown fault: " << fault;

    ASSERT_TRUE(fixture.WaitForMotorState(can::FocMotorState::fault, std::chrono::seconds{ 10 }))
        << "Motor never reached the fault state over CAN telemetry";
    ASSERT_TRUE(fixture.WaitForFaultCode(*expected, std::chrono::seconds{ 5 }))
        << "Motor faulted, but not with the expected " << fault << " code";
}

THEN(R"(the {word} fault shall have been broadcast without a request)", (std::string fault))
{
    auto& fixture = context.Get<Fixture>();
    const auto expected = FaultCodeFromName(fault);
    ASSERT_TRUE(expected.has_value()) << "Unknown fault: " << fault;

    // Only the fault broadcast carries emergency priority; a telemetry answer does not
    const auto broadcastId = hal::Can::Id::Create29BitId(services::MakeCanId(services::CanPriority::emergency,
        can::focMotorCategoryId, can::focTelemetryStatusResponseId, fixture.ServerNodeId()));
    const auto frame = fixture.WaitForCapturedCanFrame(broadcastId, Fixture::CaptureMark{ 0 }, std::chrono::seconds{ 1 });

    ASSERT_TRUE(frame.has_value()) << "The drive sent no fault broadcast";
    ASSERT_EQ(frame->size(), 2u);
    EXPECT_EQ((*frame)[1], static_cast<uint8_t>(*expected));
}

THEN(R"(the motor shall refuse to run)")
{
    auto& fixture = context.Get<Fixture>();
    fixture.SendCanCommand(can::focMotorCategoryId, can::focStartId);
    ASSERT_FALSE(fixture.WaitForMotorState(can::FocMotorState::running, std::chrono::seconds{ 2 }))
        << "Motor reached the running state despite the fault condition";
}

THEN(R"(the motor start shall be refused as a failed calibration)")
{
    auto& fixture = context.Get<Fixture>();
    const auto deadline = std::chrono::steady_clock::now() + Fixture::kBusyRetryWindow;
    const auto busy = static_cast<uint8_t>(can::FocMotorCategoryError::busy);
    bool acknowledged{ false };
    std::optional<hal::Can::Message> error;
    do
    {
        if (error.has_value())
            std::this_thread::sleep_for(Fixture::kBusyRetryInterval);
        const auto mark = fixture.MarkCapture();
        acknowledged = fixture.SendCanCommand(can::focMotorCategoryId, can::focStartId);
        error = CapturedResponse(fixture, services::canCategoryErrorResponseMessageTypeId, mark);
    } while (!acknowledged && error.has_value() && error->size() == 2 && (*error)[1] == busy && std::chrono::steady_clock::now() < deadline);

    EXPECT_FALSE(acknowledged) << "The target acknowledged the Start";
    ASSERT_TRUE(error.has_value() && error->size() == 2) << "The target sent no category error";
    EXPECT_EQ((*error)[0], can::focStartId);
    EXPECT_EQ((*error)[1], static_cast<uint8_t>(can::FocMotorCategoryError::calibrationFailed));
}

WHEN(R"(the fault is cleared)")
{
    ASSERT_TRUE(ClearFault(context.Get<Fixture>())) << "The drive refused to clear the fault";
}

THEN(R"(the drive shall refuse to clear the fault)")
{
    auto& fixture = context.Get<Fixture>();
    EXPECT_FALSE(ClearFault(fixture)) << "The drive cleared the fault";
    EXPECT_TRUE(fixture.WaitForMotorState(can::FocMotorState::fault, std::chrono::seconds{ 2 })) << "The drive left the fault state";
}

WHEN(R"(the motor start command is issued)")
{
    auto& fixture = context.Get<Fixture>();
    ASSERT_TRUE(fixture.SendCommandWhenFree(can::focStartId, {}, std::chrono::seconds{ 5 }))
        << "Start command rejected";
}

THEN(R"(the rotor shall not turn)")
{
    auto& fixture = context.Get<Fixture>();

    const auto start = fixture.ReadMeasuredPosition();
    ASSERT_TRUE(start.has_value()) << "No position in the status telemetry frame";

    usleep(500000);

    const auto end = fixture.ReadMeasuredPosition();
    ASSERT_TRUE(end.has_value()) << "No position in the status telemetry frame";

    EXPECT_NEAR(*start, *end, 0.05f)
        << "The rotor moved from " << *start << " rad to " << *end << " rad";
}

THEN(R"(the reported speed shall settle within {float} rad\/s of {float} rad\/s)", (float tolerance, float expected))
{
    auto& fixture = context.Get<Fixture>();

    std::optional<float> reported;
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds{ 5 };
    while (std::chrono::steady_clock::now() < deadline)
    {
        reported = fixture.ReadMeasuredSpeed();
        if (reported.has_value() && std::fabs(*reported - expected) <= tolerance)
            break;
        usleep(100000);
    }

    ASSERT_TRUE(reported.has_value()) << "No speed in the status telemetry frame";
    EXPECT_NEAR(*reported, expected, tolerance) << "The telemetry speed never settled at the setpoint";
}

THEN(R"(the rotor shall turn)")
{
    auto& fixture = context.Get<Fixture>();

    const auto start = fixture.ReadMeasuredPosition();
    ASSERT_TRUE(start.has_value()) << "No position in the status telemetry frame";

    // Telemetry position is quantised to 0.01 rad, so the reading can land exactly on the threshold.
    constexpr float kMinimumMovement = 0.05f;

    float moved = 0.0f;
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds{ 5 };
    while (std::chrono::steady_clock::now() < deadline && moved < kMinimumMovement)
    {
        usleep(200000);
        const auto now = fixture.ReadMeasuredPosition();
        if (now.has_value())
            moved = std::fabs(*now - *start);
    }

    EXPECT_GE(moved, kMinimumMovement) << "The rotor never moved away from " << *start << " rad";
}
