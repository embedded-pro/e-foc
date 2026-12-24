#include "cucumber_cpp/Steps.hpp"
#include "hal/interfaces/Can.hpp"
#include "integration_tests/support/Fixture.hpp"
#include "integration_tests/support/TerminalFixture.hpp"
#include "integration_tests/support/interactor/hardware/BridgeConfig.hpp"
#include "integration_tests/support/interactor/hardware/Timeouts.hpp"
#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <gtest/gtest.h>
#include <string>

using namespace integration;

namespace
{
    constexpr uint32_t sentByTargetId{ 256 };
    constexpr uint32_t sentToTargetId{ 257 };
    constexpr std::array<uint8_t, 3> payload{ 0x01, 0x02, 0x03 };

    bool HasLine(const TerminalFixture& terminal, const std::string& text)
    {
        return std::any_of(terminal.allLines.begin(), terminal.allLines.end(),
            [&text](const std::string& line)
            {
                return line.find(text) != std::string::npos;
            });
    }

    void StartCan(TerminalFixture& terminal)
    {
        ASSERT_TRUE(terminal.SendCommand("can_start " + std::to_string(hil::GetBridgeConfig().canBitrate), hil::timeouts::command))
            << "can_start command did not receive a response";
    }
}

WHEN(R"(the terminal is told to send a CAN frame)")
{
    auto& terminal = context.Get<TerminalFixture>();

    context.Get<Fixture>().StartCanCapture();
    ASSERT_NO_FATAL_FAILURE(StartCan(terminal));
    ASSERT_TRUE(terminal.SendCommand("can_send 256 1 2 3", hil::timeouts::command))
        << "can_send command did not receive a response within timeout";
    terminal.FlushPartialLines(hil::timeouts::command);

    ASSERT_TRUE(HasLine(terminal, "CAN frame sent")) << "CLI did not acknowledge can_send";
}

THEN(R"(that CAN frame shall arrive on the bus)")
{
    hal::Can::Message received;
    std::chrono::milliseconds elapsed{ 0 };

    ASSERT_TRUE(context.Get<Fixture>().WaitForCanFrame(hal::Can::Id::Create11BitId(sentByTargetId), received, hil::timeouts::command, elapsed))
        << "No CAN frame with id " << sentByTargetId << " observed on the bus";

    EXPECT_TRUE(std::equal(received.begin(), received.end(), payload.begin(), payload.end())) << "CAN frame payload mismatch";
}

GIVEN(R"(the hardware target listens on the CAN bus)")
{
    auto& terminal = context.Get<TerminalFixture>();

    ASSERT_NO_FATAL_FAILURE(StartCan(terminal));
    ASSERT_TRUE(terminal.SendCommand("can_listen", hil::timeouts::command))
        << "can_listen command did not receive a response within timeout";
}

WHEN(R"(a CAN frame is sent to the hardware target)")
{
    hal::Can::Message message;
    for (const auto byte : payload)
        message.push_back(byte);

    ASSERT_TRUE(context.Get<Fixture>().SendCanFrame(hal::Can::Id::Create11BitId(sentToTargetId), message));
}

THEN(R"(the terminal shall report the identifier and the data of that frame)")
{
    auto& terminal = context.Get<TerminalFixture>();
    terminal.FlushPartialLines(hil::timeouts::command);

    EXPECT_TRUE(HasLine(terminal, "CAN RX [11b ID:" + std::to_string(sentToTargetId) + "]")) << "The frame was not reported";
    for (std::size_t i = 0; i != payload.size(); ++i)
        EXPECT_TRUE(HasLine(terminal, "[" + std::to_string(i) + "] = " + std::to_string(payload[i]))) << "Data byte " << i << " was not reported";
}
