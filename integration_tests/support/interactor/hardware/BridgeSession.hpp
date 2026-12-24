#pragma once

#include "hal/interfaces/Can.hpp"
#include "infra/util/ByteRange.hpp"
#include "integration_tests/support/interactor/hardware/BridgeConfig.hpp"
#include "integration_tests/support/interactor/hardware/TypingTransmitter.hpp"
#include "services/network_instantiations/NetworkAdapter.hpp"
#include "tools/hardware_bridge/client/can/TcpClientCanbus.hpp"
#include "tools/hardware_bridge/client/common/TcpClientBase.hpp"
#include "tools/hardware_bridge/client/serial/TcpClientSerial.hpp"
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace hil
{
    class BridgeSession
    {
    public:
        struct CanFrame
        {
            hal::Can::Id id{ hal::Can::Id::Create11BitId(0) };
            hal::Can::Message message;
            std::chrono::steady_clock::time_point arrival{};
        };

        static BridgeSession& Instance();

        const BridgeConfig& Config() const
        {
            return config;
        }

        bool Connected() const;
        void Reconnect();
        void EnsureConnected();

        void ClearSerialLines();
        bool SendSerial(const std::string& command, std::chrono::milliseconds timeout);
        bool DrainSerial(std::chrono::milliseconds timeout);
        bool WaitForPrompt(std::chrono::milliseconds timeout);
        bool WaitForRestart(const std::string& bannerLine, std::chrono::milliseconds timeout);

        bool FlushAndAccumulate(std::chrono::milliseconds timeout);

        const std::vector<std::string>& SerialLines() const
        {
            return serialLines;
        }

        std::size_t DiscardedSerialLines() const
        {
            return discardedSerialLines;
        }

        const std::string& LastSerialLine() const
        {
            return lastSerialLine;
        }

        std::chrono::milliseconds LastSerialDuration() const
        {
            return lastSerialDuration;
        }

        void ClearCanFrames();

        const std::vector<CanFrame>& ReceivedFrames() const
        {
            return receivedFrames;
        }

        bool SendCanFrame(hal::Can::Id id, const hal::Can::Message& message,
            std::chrono::milliseconds timeout);

        bool WaitForCanFrame(hal::Can::Id expectedId,
            CanFrame& outFrame,
            std::chrono::milliseconds timeout,
            std::chrono::steady_clock::time_point referenceTime,
            std::chrono::milliseconds& outElapsed);

    private:
        BridgeSession();

        void Connect();
        void ConnectSerial(services::IPv4Address address);
        void ConnectCan(services::IPv4Address address);
        void AwaitConnections();
        bool SerialLinesContain(const std::string& needle) const;
        void RunUntil(const std::function<bool()>& predicate, std::chrono::milliseconds timeout);
        void OnSerialBytes(infra::ConstByteRange data);
        void AppendSerialByte(char ch);
        void EmitSerialLine(std::string line);
        void DrainUntilQuiet(std::chrono::milliseconds budget);
        void EmitUnterminatedLine();
        void TransmitSerial(const std::string& payload);

        class Tracker
            : public tool::TcpClientObserver
        {
        public:
            explicit Tracker(tool::TcpClient& subject)
                : tool::TcpClientObserver(subject)
            {}

            void Connected() override
            {
                connectedOnce = true;
                alive = true;
            }

            void Disconnected() override
            {
                alive = false;
                dropped = true;
            }

            bool Alive() const
            {
                return alive;
            }

            bool Settled() const
            {
                return alive || dropped;
            }

            bool ConnectedOnce() const
            {
                return connectedOnce;
            }

        private:
            bool connectedOnce{ false };
            bool alive{ false };
            bool dropped{ false };
        };

        BridgeConfig config;

        main_::NetworkAdapter network;
        std::unique_ptr<tool::TcpClientSerial> serial;
        std::unique_ptr<tool::TcpClientCanbus> can;
        std::unique_ptr<Tracker> serialTracker;
        std::unique_ptr<Tracker> canTracker;
        std::unique_ptr<TypingTransmitter> typingTransmitter;

        std::string serialBuffer;
        std::vector<std::string> serialLines;
        std::size_t discardedSerialLines{ 0 };
        std::string lastSerialLine;
        bool promptSeen{ false };
        std::chrono::milliseconds lastSerialDuration{ 0 };

        std::deque<CanFrame> canQueue;
        std::vector<CanFrame> receivedFrames;
    };
}
