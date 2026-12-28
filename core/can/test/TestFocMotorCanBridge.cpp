#include "can-lite/categories/firmware_upgrade/test_doubles/FirmwareUpgradeControlMock.hpp"
#include "can-lite/core/CanFrameCodec.hpp"
#include "can-lite/core/CanFrameTransport.hpp"
#include "can-lite/core/CanProtocolDefinitions.hpp"
#include "can-lite/core/test/CanMock.hpp"
#include "core/can/FirmwareUpgradeInterlock.hpp"
#include "core/can/FocMotorCanBridge.hpp"
#include "core/foc/cascade/TurnHandover.hpp"
#include "core/foc/interfaces/test_doubles/ExecutionMock.hpp"
#include "core/platform_abstraction/interfaces/test_doubles/DriversMock.hpp"
#include "core/platform_abstraction/test_doubles/InterlockInputsMock.hpp"
#include "core/services/alignment/test_doubles/MotorAlignmentMock.hpp"
#include "core/services/current_offsets/test_doubles/PhaseCurrentOffsetsMock.hpp"
#include "core/services/electrical_system_ident/test_doubles/ElectricalParametersIdentificationMock.hpp"
#include "core/services/fault_history/test_doubles/FaultLogMock.hpp"
#include "core/services/mechanical_system_ident/test_doubles/MechanicalParametersIdentificationMock.hpp"
#include "core/services/non_volatile_memory/test_doubles/NonVolatileMemoryMock.hpp"
#include "core/services/standstill/test_doubles/RotorStandstillMock.hpp"
#include "core/state_machine/ControlModeStateMachine.hpp"
#include "core/state_machine/test_doubles/FaultNotifierMock.hpp"
#include "e-foc-protocol/contract/FocMotorMessages.hpp"
#include "e-foc-protocol/foc/CommandLimits.hpp"
#include "e-foc-protocol/server/FocMotorCategoryServer.hpp"
#include "infra/stream/test/StreamMock.hpp"
#include "infra/timer/test_helper/ClockFixture.hpp"
#include "services/tracer/Tracer.hpp"
#include <bit>
#include <cmath>
#include <gtest/gtest.h>
#include <numbers>
#include <optional>

namespace
{
    using namespace testing;

    struct AcknowledgerSpy
        : services::CanCommandAcknowledger
    {
        struct Entry
        {
            uint8_t category{};
            uint8_t commandType{};
            services::CanAckStatus status{};
        };

        std::optional<Entry> last;
        std::size_t count{};

        void SendCommandAck(uint8_t category, uint8_t commandType, services::CanAckStatus status) override
        {
            last = Entry{ category, commandType, status };
            ++count;
        }

        void Reset()
        {
            last.reset();
            count = 0;
        }
    };

    class FocMotorCanBridgeTest
        : public Test
        , public infra::ClockFixture
    {
    public:
        StrictMock<infra::StreamWriterMock> streamWriterMock;

        infra::Execute setupStreamExpectations{ [this]()
            {
                EXPECT_CALL(streamWriterMock, Insert(_, _)).Times(AnyNumber());
                EXPECT_CALL(streamWriterMock, Available()).Times(AnyNumber()).WillRepeatedly(Return(1000));
                EXPECT_CALL(streamWriterMock, ConstructSaveMarker()).Times(AnyNumber()).WillRepeatedly(Return(0));
                EXPECT_CALL(streamWriterMock, GetProcessedBytesSince(_)).Times(AnyNumber()).WillRepeatedly(Return(0));
                EXPECT_CALL(streamWriterMock, SaveState(_)).Times(AnyNumber()).WillRepeatedly(Return(infra::ByteRange{}));
                EXPECT_CALL(streamWriterMock, RestoreState(_)).Times(AnyNumber());
                EXPECT_CALL(streamWriterMock, Overwrite(_)).Times(AnyNumber()).WillRepeatedly(Return(infra::ByteRange{}));
            } };

        infra::TextOutputStream::WithErrorPolicy tracerStream{ streamWriterMock };
        services::TracerToStream tracer{ tracerStream };

        FocMotorCanBridgeTest()
        {
            EXPECT_CALL(inverterMock, MaxCurrentSupported())
                .Times(AnyNumber())
                .WillRepeatedly(Return(foc::Ampere{ 15.0f }));
            EXPECT_CALL(inverterMock, BaseFrequency())
                .Times(AnyNumber())
                .WillRepeatedly(Return(hal::Hertz{ 10000 }));
            EXPECT_CALL(inverterMock, PhaseCurrentsReady(_, _)).Times(AnyNumber());
            EXPECT_CALL(inverterMock, Start()).Times(AnyNumber());
            EXPECT_CALL(inverterMock, Stop()).Times(AnyNumber());
            EXPECT_CALL(encoderMock, Set(_)).Times(AnyNumber());
            EXPECT_CALL(lowPriorityInterruptMock, Register(_)).Times(AnyNumber());
            EXPECT_CALL(lowPriorityInterruptMock, Unregister()).Times(AnyNumber());
            EXPECT_CALL(faultNotifierMock, Register(_, _))
                .Times(AnyNumber())
                .WillRepeatedly(Invoke([this](const infra::Function<void(state_machine::FaultCode)>& immediate, const infra::Function<void(state_machine::FaultCode)>& deferred)
                    {
                        faultNotifierMock.StoreHandler(immediate, deferred);
                    }));

            EXPECT_CALL(canMock, SendData(_, _, _))
                .Times(AnyNumber())
                .WillRepeatedly(Invoke([this](hal::Can::Id id, const hal::Can::Message& msg, const infra::Function<void(bool)>& cb)
                    {
                        lastSentMsgType = services::ExtractCanMessageType(id.Get29BitId());
                        lastSentData = msg;
                        if (lastSentMsgType == can::focParameterResponseId)
                            ++parameterResponsesSent;
                        if (lastSentMsgType == can::focTelemetryStatusResponseId)
                            statusFrame = msg;
                        if (lastSentMsgType == services::canCategoryErrorResponseMessageTypeId && msg.size() >= 2)
                        {
                            categoryErrorSent = true;
                            lastCategoryErrorOriginCmd = msg[0];
                            lastCategoryError = static_cast<can::FocMotorCategoryError>(msg[1]);
                        }
                        if (lastSentMsgType == can::focSelectControlModeResponseId && !msg.empty())
                            selectResponseSent = true;
                        cb(true);
                    }));
        }

        void ConstructFixture()
        {
            GivenNvmAlwaysInvalid();
            Construct();
        }

        void ConstructFixtureInPartialCalibration()
        {
            GivenNvmHoldsPartialCalibration();
            Construct();
        }

        void GivenNvmAlwaysInvalid()
        {
            EXPECT_CALL(nvmMock, LoadCalibration(_, _))
                .WillRepeatedly(Invoke([](services::CalibrationData& out, infra::Function<void(services::NvmStatus)> onDone)
                    {
                        out = services::CalibrationData{};
                        onDone(services::NvmStatus::InvalidData);
                    }));
        }

        void GivenNvmHoldsValidCalibration()
        {
            EXPECT_CALL(nvmMock, LoadCalibration(_, _))
                .Times(AnyNumber())
                .WillRepeatedly(Invoke([](services::CalibrationData& data, infra::Function<void(services::NvmStatus)> done)
                    {
                        data = services::CalibrationData{};
                        data.polePairs = 4;
                        data.rPhase = 0.5f;
                        data.lD = 1.0f;
                        data.inertia = 0.005f;
                        data.stage = services::CalibrationStage::complete;
                        done(services::NvmStatus::Ok);
                    }));
            EXPECT_CALL(nvmMock, SaveCalibration(_, _))
                .Times(AnyNumber())
                .WillRepeatedly(Invoke([](const services::CalibrationData&,
                                           infra::Function<void(services::NvmStatus)> done)
                    {
                        done(services::NvmStatus::Ok);
                    }));
        }

        void GivenNvmHoldsPartialCalibration()
        {
            EXPECT_CALL(nvmMock, LoadCalibration(_, _))
                .Times(AnyNumber())
                .WillRepeatedly(Invoke([](services::CalibrationData& data, infra::Function<void(services::NvmStatus)> done)
                    {
                        data = services::CalibrationData{};
                        data.polePairs = 4;
                        data.rPhase = 0.5f;
                        data.stage = services::CalibrationStage::none;
                        done(services::NvmStatus::Ok);
                    }));
            EXPECT_CALL(nvmMock, SaveCalibration(_, _))
                .Times(AnyNumber())
                .WillRepeatedly(Invoke([](const services::CalibrationData&,
                                           infra::Function<void(services::NvmStatus)> done)
                    {
                        done(services::NvmStatus::Ok);
                    }));
        }

        void AlignAfterBoot()
        {
            EXPECT_CALL(alignmentMock, ForceAlignment(_, _, _))
                .WillOnce(Invoke([](std::size_t, const auto&,
                                     const infra::Function<void(std::optional<foc::Radians>)>& cb)
                    {
                        cb(foc::Radians{ 0.0f });
                    }));
            DispatchCommand(can::focAlignId);
        }

        void ConstructFixtureInReady()
        {
            GivenNvmHoldsValidCalibration();
            Construct();
            AlignAfterBoot();
        }

        void Construct()
        {
            services::ConfigData config{};
            config.defaultControlMode = 0;
            application::CalibrationServices calibrationServices{ electricalIdentMock, alignmentMock, std::ref(mechIdentMock), defaultFluxLinkage };
            if (stateMachineRefreshesOffsets)
            {
                calibrationServices.currentOffsets = currentOffsetsMock;
                calibrationServices.standstill = standstillMock;
            }
            coordinator.emplace(
                tracer,
                application::MotorHardware{ inverterMock, encoderMock, currentStream, foc::Volts{ 24.0f } },
                nvmMock,
                calibrationServices,
                faultNotifierMock,
                config,
                state_machine::ControlModeStateMachine::OuterLoopArgs{
                    foc::Ampere{ 10.0f },
                    hal::Hertz{ 1000 },
                    lowPriorityInterruptMock });

            std::optional<std::reference_wrapper<services::PhaseCurrentOffsets>> offsets;
            std::optional<std::reference_wrapper<services::RotorStandstill>> rest;
            if (bridgeMeasuresOffsets)
            {
                offsets = currentOffsetsMock;
                rest = standstillMock;
            }

            can::FocMotorSettingsBridge::FirmwareUpgrade upgrade;
            if (bridgeHasFirmwareUpgrade)
                upgrade = firmwareUpgradeMock;

            std::optional<std::reference_wrapper<services::FaultLog>> faultHistory;
            if (bridgeHasFaultHistory)
                faultHistory = faultLogMock;

            bridge.emplace(*motorServer, *coordinator, can::FocMotorCanBridge::Platform{ inverterMock, positionTracker, diagnostics, can::FocResetCause::watchdog, can::FocFirmwareIdentity{ 1, 6, 2, 5 } }, can::FocMotorCanBridge::Services{ electricalIdentMock, offsets, rest, upgrade, faultHistory }, tracer);
            motorServer->SetAcknowledger(ackSpy);
            ExecuteAllActions();
        }

        void GivenModeSelected(can::FocMotorMode mode)
        {
            EXPECT_CALL(nvmMock, SaveConfig(_, _))
                .WillOnce(Invoke([](const services::ConfigData&, infra::Function<void(services::NvmStatus)> done)
                    {
                        done(services::NvmStatus::Ok);
                    }));

            hal::Can::Message data;
            data.resize(2, 0);
            data[1] = static_cast<uint8_t>(mode);
            Dispatch(can::focSelectControlModeId, data);
        }

        void ExpectConfigSaved(services::NvmStatus status = services::NvmStatus::Ok)
        {
            EXPECT_CALL(nvmMock, SaveConfig(_, _))
                .WillOnce(Invoke([this, status](const services::ConfigData& data, infra::Function<void(services::NvmStatus)> done)
                    {
                        savedConfig = data;
                        done(status);
                    }));
        }

        void ResetCaptures()
        {
            lastSentMsgType = 0;
            parameterResponsesSent = 0;
            statusFrame.reset();
            categoryErrorSent = false;
            lastCategoryErrorOriginCmd = 0;
            lastCategoryError = can::FocMotorCategoryError::busy;
            selectResponseSent = false;
            ackSpy.Reset();
        }

        services::CanDispatchResult Dispatch(uint8_t msgType, hal::Can::Message data)
        {
            const auto result = motorServer->HandleMessage(msgType, data);
            ExecuteAllActions();
            return result;
        }

        static hal::Can::Message SequenceOnlyPayload()
        {
            hal::Can::Message data;
            data.resize(1, 0);
            return data;
        }

        void DispatchCommand(uint8_t commandId)
        {
            Dispatch(commandId, SequenceOnlyPayload());
        }

        static hal::Can::Message Bytes(std::initializer_list<uint8_t> values)
        {
            hal::Can::Message message;
            for (const auto value : values)
                message.push_back(value);
            return message;
        }

        void DispatchSetpoint(uint8_t commandId, float value)
        {
            hal::Can::Message data;
            data.resize(5, 0);
            services::CanFrameCodec::WriteUInt32(data, 1, std::bit_cast<uint32_t>(value));
            Dispatch(commandId, data);
        }

        void ExpectAcknowledged(uint8_t commandId, services::CanAckStatus status) const
        {
            ASSERT_TRUE(ackSpy.last.has_value());
            EXPECT_EQ(ackSpy.last->commandType, commandId);
            EXPECT_EQ(ackSpy.last->status, status);
        }

        void DispatchSelectAlgorithm(can::FocControlLoop loop, uint8_t algorithm)
        {
            hal::Can::Message data;
            data.resize(3, 0);
            data[1] = static_cast<uint8_t>(loop);
            data[2] = algorithm;
            Dispatch(can::focSelectAlgorithmId, data);
        }

        void DispatchSetParameter(can::FocParameter parameter, float value)
        {
            hal::Can::Message data;
            data.resize(6, 0);
            data[1] = static_cast<uint8_t>(parameter);
            services::CanFrameCodec::WriteUInt32(data, 2, std::bit_cast<uint32_t>(value));
            Dispatch(can::focSetParameterId, data);
        }

        void DispatchQueryParameter(can::FocParameter parameter)
        {
            hal::Can::Message data;
            data.resize(2, 0);
            data[1] = static_cast<uint8_t>(parameter);
            Dispatch(can::focQueryParameterId, data);
        }

        can::FocParameterValue AnsweredParameter() const
        {
            EXPECT_EQ(lastSentMsgType, can::focParameterResponseId);
            EXPECT_EQ(lastSentData.size(), 6u);
            if (lastSentData.size() != 6)
                return {};

            return can::FocParameterValue{ std::bit_cast<float>(services::CanFrameCodec::ReadUInt32(lastSentData, 2)), (lastSentData[1] & can::focParameterAutomaticFlag) != 0 };
        }

        void ExpectAnswered(float value, bool automatic) const
        {
            const auto answer = AnsweredParameter();
            EXPECT_NEAR(answer.value, value, std::abs(value) * 1e-6f + 1e-9f);
            EXPECT_EQ(answer.automatic, automatic);
        }

        void ExpectCalibrationSaved(services::NvmStatus status = services::NvmStatus::Ok)
        {
            EXPECT_CALL(nvmMock, SaveCalibration(_, _))
                .WillOnce(Invoke([this, status](const services::CalibrationData& data, infra::Function<void(services::NvmStatus)> done)
                    {
                        savedCalibration = data;
                        done(status);
                    }));
        }

        StrictMock<drivers::ThreePhaseInverterMock> inverterMock;
        StrictMock<drivers::EncoderMock> encoderMock;
        foc::TurnHandover positionTracker;
        foc::CurrentStream currentStream;
        StrictMock<foc::LowPriorityInterruptMock> lowPriorityInterruptMock;
        StrictMock<services::NonVolatileMemoryMock> nvmMock;
        StrictMock<services::ElectricalParametersIdentificationMock> electricalIdentMock;
        StrictMock<services::MotorAlignmentMock> alignmentMock;
        StrictMock<services::MechanicalParametersIdentificationMock> mechIdentMock;
        StrictMock<services::PhaseCurrentOffsetsMock> currentOffsetsMock;
        StrictMock<services::RotorStandstillMock> standstillMock;
        foc::Weber defaultFluxLinkage{ 0.007f };
        bool bridgeMeasuresOffsets{ false };
        bool stateMachineRefreshesOffsets{ false };
        infra::Function<void(bool)> standstillDone;
        StrictMock<services::FirmwareUpgradeControlMock> firmwareUpgradeMock;
        bool bridgeHasFirmwareUpgrade{ false };

        void ExpectLoaded()
        {
            EXPECT_CALL(faultLogMock, WhenLoaded(_)).WillOnce(InvokeArgument<0>());
        }

        StrictMock<services::FaultLogMock> faultLogMock;
        bool bridgeHasFaultHistory{ false };
        StrictMock<state_machine::FaultNotifierMock> faultNotifierMock;
        infra::Execute setupTeardownExpectations{ [this]()
            {
                EXPECT_CALL(electricalIdentMock, Abort()).Times(AnyNumber());
                EXPECT_CALL(electricalIdentMock, IsRunning()).WillRepeatedly(Return(false));
                EXPECT_CALL(alignmentMock, Abort()).Times(AnyNumber());
                EXPECT_CALL(mechIdentMock, Abort()).Times(AnyNumber());
                EXPECT_CALL(mechIdentMock, IsRunning()).WillRepeatedly(Return(false));
                EXPECT_CALL(faultNotifierMock, Unregister()).Times(AnyNumber());
                EXPECT_CALL(encoderMock, Read()).WillRepeatedly(Return(foc::Radians{ 0.0f }));
            } };

        StrictMock<hal::CanMock> canMock;
        services::CanFrameTransport canTransport{ canMock, 1 };
        std::optional<can::FocMotorCategoryServer> motorServer{ std::in_place, canTransport };
        AcknowledgerSpy ackSpy;

        std::optional<state_machine::ControlModeStateMachine> coordinator;
        infra::ExecutionTimeStatistics loopMetrics;
        application::PlatformDiagnostics diagnostics{ loopMetrics };
        std::optional<can::FocMotorCanBridge> bridge;
        testing::StrictMock<drivers::InterlockInputsMock> interlockMock;

        uint8_t lastSentMsgType{};
        std::size_t parameterResponsesSent{};
        hal::Can::Message lastSentData;
        std::optional<hal::Can::Message> statusFrame;
        bool categoryErrorSent{ false };
        uint8_t lastCategoryErrorOriginCmd{};
        can::FocMotorCategoryError lastCategoryError{ can::FocMotorCategoryError::busy };
        bool selectResponseSent{ false };
        std::optional<services::ConfigData> savedConfig;
        std::optional<services::CalibrationData> savedCalibration;
    };
}

TEST_F(FocMotorCanBridgeTest, OnStart_InReady_AcksSuccess)
{
    ConstructFixtureInReady();
    ResetCaptures();

    DispatchCommand(can::focStartId);

    ASSERT_TRUE(ackSpy.last.has_value());
    EXPECT_EQ(ackSpy.last->status, services::CanAckStatus::success);
}

TEST_F(FocMotorCanBridgeTest, OnStart_ThatRefreshesTheOffsets_AcksOnceTheDriveRuns)
{
    stateMachineRefreshesOffsets = true;
    EXPECT_CALL(currentOffsetsMock, IsRunning()).WillRepeatedly(Return(false));
    EXPECT_CALL(currentOffsetsMock, Abort()).Times(AnyNumber());
    EXPECT_CALL(standstillMock, Abort()).Times(AnyNumber());
    EXPECT_CALL(currentOffsetsMock, Apply(_)).Times(AnyNumber());
    ConstructFixtureInReady();
    ResetCaptures();
    EXPECT_CALL(standstillMock, Await(_)).WillOnce(SaveArg<0>(&standstillDone));

    DispatchCommand(can::focStartId);
    EXPECT_FALSE(ackSpy.last.has_value());

    EXPECT_CALL(currentOffsetsMock, Measure(_)).WillOnce(Invoke([](const infra::Function<void(std::optional<foc::PhaseCurrents>)>& done)
        {
            done(foc::PhaseCurrents{ foc::Ampere{ 0.01f }, foc::Ampere{ 0.0f }, foc::Ampere{ 0.0f } });
        }));
    standstillDone(true);
    ExecuteAllActions();

    ASSERT_TRUE(ackSpy.last.has_value());
    EXPECT_EQ(ackSpy.last->status, services::CanAckStatus::success);
}

TEST_F(FocMotorCanBridgeTest, OnStart_WithDriftedOffsets_SendsCalibrationFailedCategoryError)
{
    stateMachineRefreshesOffsets = true;
    EXPECT_CALL(currentOffsetsMock, IsRunning()).WillRepeatedly(Return(false));
    EXPECT_CALL(currentOffsetsMock, Abort()).Times(AnyNumber());
    EXPECT_CALL(standstillMock, Abort()).Times(AnyNumber());
    EXPECT_CALL(currentOffsetsMock, Apply(_)).Times(AnyNumber());
    ConstructFixtureInReady();
    ResetCaptures();
    EXPECT_CALL(standstillMock, Await(_)).WillOnce(SaveArg<0>(&standstillDone));
    DispatchCommand(can::focStartId);

    EXPECT_CALL(currentOffsetsMock, Measure(_)).WillOnce(Invoke([](const infra::Function<void(std::optional<foc::PhaseCurrents>)>& done)
        {
            done(foc::PhaseCurrents{ foc::Ampere{ 0.1f }, foc::Ampere{ 0.0f }, foc::Ampere{ 0.0f } });
        }));
    standstillDone(true);
    ExecuteAllActions();

    EXPECT_TRUE(categoryErrorSent);
    EXPECT_EQ(lastCategoryErrorOriginCmd, can::focStartId);
    EXPECT_EQ(lastCategoryError, can::FocMotorCategoryError::calibrationFailed);
}

TEST_F(FocMotorCanBridgeTest, OnStart_WhileAStartIsStillPending_SendsBusy)
{
    stateMachineRefreshesOffsets = true;
    EXPECT_CALL(currentOffsetsMock, IsRunning()).WillRepeatedly(Return(false));
    EXPECT_CALL(currentOffsetsMock, Abort()).Times(AnyNumber());
    EXPECT_CALL(standstillMock, Abort()).Times(AnyNumber());
    EXPECT_CALL(currentOffsetsMock, Apply(_)).Times(AnyNumber());
    ConstructFixtureInReady();
    EXPECT_CALL(standstillMock, Await(_)).WillOnce(SaveArg<0>(&standstillDone));
    DispatchCommand(can::focStartId);
    ResetCaptures();

    DispatchCommand(can::focStartId);

    EXPECT_TRUE(categoryErrorSent);
    EXPECT_EQ(lastCategoryErrorOriginCmd, can::focStartId);
    EXPECT_EQ(lastCategoryError, can::FocMotorCategoryError::busy);
}

TEST_F(FocMotorCanBridgeTest, OnStop_InEnabled_AcksSuccess)
{
    ConstructFixtureInReady();
    DispatchCommand(can::focStartId);
    ResetCaptures();

    DispatchCommand(can::focStopId);

    ASSERT_TRUE(ackSpy.last.has_value());
    EXPECT_EQ(ackSpy.last->status, services::CanAckStatus::success);
}

TEST_F(FocMotorCanBridgeTest, OnClearFault_InIdle_AcksInvalidState)
{
    ConstructFixture();
    ResetCaptures();

    DispatchCommand(can::focClearFaultId);

    ASSERT_TRUE(ackSpy.last.has_value());
    EXPECT_EQ(ackSpy.last->status, services::CanAckStatus::invalidState);
}

TEST_F(FocMotorCanBridgeTest, OnStart_InIdle_AcksInvalidState)
{
    ConstructFixture();
    ResetCaptures();

    DispatchCommand(can::focStartId);

    ASSERT_TRUE(ackSpy.last.has_value());
    EXPECT_EQ(ackSpy.last->status, services::CanAckStatus::invalidState);
}

TEST_F(FocMotorCanBridgeTest, OnEmergencyStop_InIdle_AcksSuccess)
{
    ConstructFixture();
    ResetCaptures();

    DispatchCommand(can::focEmergencyStopId);

    ASSERT_TRUE(ackSpy.last.has_value());
    EXPECT_EQ(ackSpy.last->status, services::CanAckStatus::success);
}

TEST_F(FocMotorCanBridgeTest, OnEmergencyStop_InEnabled_AcksSuccess)
{
    ConstructFixtureInReady();
    DispatchCommand(can::focStartId);
    ResetCaptures();

    DispatchCommand(can::focEmergencyStopId);

    ASSERT_TRUE(ackSpy.last.has_value());
    EXPECT_EQ(ackSpy.last->status, services::CanAckStatus::success);
}

TEST_F(FocMotorCanBridgeTest, OnQuickStop_InEnabled_AcksSuccessAndReportsTheDriveStopping)
{
    ConstructFixtureInReady();
    DispatchCommand(can::focStartId);
    ResetCaptures();

    DispatchCommand(can::focQuickStopId);
    ASSERT_TRUE(ackSpy.last.has_value());
    EXPECT_EQ(ackSpy.last->status, services::CanAckStatus::success);

    DispatchCommand(can::focRequestTelemetryId);
    ASSERT_TRUE(statusFrame.has_value());
    ASSERT_GE(statusFrame->size(), 1u);
    EXPECT_EQ((*statusFrame)[0], static_cast<uint8_t>(can::FocMotorState::stopping));
    EXPECT_EQ(6u, static_cast<uint8_t>(can::FocMotorState::stopping));
}

TEST_F(FocMotorCanBridgeTest, OnQuickStop_InIdle_AcksSuccess)
{
    ConstructFixture();
    ResetCaptures();

    DispatchCommand(can::focQuickStopId);

    ASSERT_TRUE(ackSpy.last.has_value());
    EXPECT_EQ(ackSpy.last->status, services::CanAckStatus::success);
}

TEST_F(FocMotorCanBridgeTest, OnClearFault_InFault_AcksSuccess)
{
    ConstructFixtureInReady();
    faultNotifierMock.TriggerFault(state_machine::FaultCode::overcurrent);
    ResetCaptures();

    DispatchCommand(can::focClearFaultId);

    ASSERT_TRUE(ackSpy.last.has_value());
    EXPECT_EQ(ackSpy.last->status, services::CanAckStatus::success);
}

TEST_F(FocMotorCanBridgeTest, OnStop_InReady_AcksInvalidState)
{
    ConstructFixtureInReady();
    ResetCaptures();

    DispatchCommand(can::focStopId);

    ASSERT_TRUE(ackSpy.last.has_value());
    EXPECT_EQ(ackSpy.last->status, services::CanAckStatus::invalidState);
}

TEST_F(FocMotorCanBridgeTest, OnStart_InFault_AcksInvalidState)
{
    ConstructFixtureInReady();
    faultNotifierMock.TriggerFault(state_machine::FaultCode::overcurrent);
    ResetCaptures();

    DispatchCommand(can::focStartId);

    ASSERT_TRUE(ackSpy.last.has_value());
    EXPECT_EQ(ackSpy.last->status, services::CanAckStatus::invalidState);
}

TEST_F(FocMotorCanBridgeTest, OnStart_InReady_WhileASettingIsBeingStored_IsBusy)
{
    ConstructFixtureInReady();
    infra::Function<void(services::NvmStatus)> pendingSave;
    EXPECT_CALL(nvmMock, SaveConfig(_, _))
        .WillOnce(Invoke([&pendingSave](const services::ConfigData&, infra::Function<void(services::NvmStatus)> done)
            {
                pendingSave = done;
            }));
    DispatchSetParameter(can::FocParameter::currentBoundaryLayer, 0.8f);
    ResetCaptures();

    DispatchCommand(can::focStartId);

    EXPECT_TRUE(categoryErrorSent);
    EXPECT_EQ(lastCategoryErrorOriginCmd, can::focStartId);
    EXPECT_EQ(lastCategoryError, can::FocMotorCategoryError::busy);

    pendingSave(services::NvmStatus::Ok);
    ExecuteAllActions();
}

TEST_F(FocMotorCanBridgeTest, OnStart_WhileTheStartupLoadIsOutstanding_IsBusy)
{
    infra::Function<void(services::NvmStatus)> pendingLoad;
    EXPECT_CALL(nvmMock, LoadCalibration(_, _))
        .WillOnce(Invoke([&pendingLoad](services::CalibrationData& out, infra::Function<void(services::NvmStatus)> done)
            {
                out = services::CalibrationData{};
                pendingLoad = done;
            }));
    Construct();
    ResetCaptures();

    DispatchCommand(can::focStartId);

    EXPECT_TRUE(categoryErrorSent);
    EXPECT_EQ(lastCategoryErrorOriginCmd, can::focStartId);
    EXPECT_EQ(lastCategoryError, can::FocMotorCategoryError::busy);

    pendingLoad(services::NvmStatus::InvalidData);
    ExecuteAllActions();
}

TEST_F(FocMotorCanBridgeTest, OnStart_InCalibrating_AcksInvalidState)
{
    ConstructFixture();
    EXPECT_CALL(electricalIdentMock, EstimateNumberOfPolePairs(_, _));
    DispatchCommand(can::focCalibrateId);
    ResetCaptures();

    DispatchCommand(can::focStartId);

    ASSERT_TRUE(ackSpy.last.has_value());
    EXPECT_EQ(ackSpy.last->status, services::CanAckStatus::invalidState);
    EXPECT_FALSE(categoryErrorSent);
}

TEST_F(FocMotorCanBridgeTest, OnSelectControlMode_Speed_EmitsResponseAndAcksSuccess)
{
    ConstructFixture();

    EXPECT_CALL(nvmMock, SaveConfig(_, _))
        .WillOnce(Invoke([](const services::ConfigData&, infra::Function<void(services::NvmStatus)> done)
            {
                done(services::NvmStatus::Ok);
            }));

    ResetCaptures();
    hal::Can::Message data;
    data.resize(2, 0);
    data[1] = static_cast<uint8_t>(can::FocMotorMode::speed);
    Dispatch(can::focSelectControlModeId, data);

    EXPECT_TRUE(selectResponseSent);
    ASSERT_TRUE(ackSpy.last.has_value());
    EXPECT_EQ(ackSpy.last->status, services::CanAckStatus::success);
}

TEST_F(FocMotorCanBridgeTest, OnSetTorqueSetpoint_InReady_AcksSuccess)
{
    ConstructFixtureInReady();
    ResetCaptures();

    DispatchSetpoint(can::focSetTorqueSetpointId, 10.0f);

    ASSERT_TRUE(ackSpy.last.has_value());
    EXPECT_EQ(ackSpy.last->status, services::CanAckStatus::success);
}

TEST_F(FocMotorCanBridgeTest, OnSetSpeedSetpoint_InSpeedModeAndReady_AcksSuccess)
{
    ConstructFixtureInReady();
    GivenModeSelected(can::FocMotorMode::speed);
    AlignAfterBoot();
    ResetCaptures();

    DispatchSetpoint(can::focSetSpeedSetpointId, 100.0f);

    ASSERT_TRUE(ackSpy.last.has_value());
    EXPECT_EQ(ackSpy.last->status, services::CanAckStatus::success);
}

TEST_F(FocMotorCanBridgeTest, OnSetPositionSetpoint_InPositionModeAndReady_AcksSuccess)
{
    ConstructFixtureInReady();
    GivenModeSelected(can::FocMotorMode::position);
    AlignAfterBoot();
    ResetCaptures();

    DispatchSetpoint(can::focSetPositionSetpointId, 1.0f);

    ASSERT_TRUE(ackSpy.last.has_value());
    EXPECT_EQ(ackSpy.last->status, services::CanAckStatus::success);
}

TEST_F(FocMotorCanBridgeTest, OnSetPositionSetpoint_OutsideTheTravelLimits_RejectsInvalidPayload)
{
    ConstructFixtureInReady();
    GivenModeSelected(can::FocMotorMode::position);
    AlignAfterBoot();
    coordinator->Config().limits.positionMinimum = -0.5f;
    coordinator->Config().limits.positionMaximum = 0.5f;
    ResetCaptures();

    DispatchSetpoint(can::focSetPositionSetpointId, 1.0f);

    ASSERT_TRUE(ackSpy.last.has_value());
    EXPECT_EQ(ackSpy.last->status, services::CanAckStatus::invalidPayload);
    EXPECT_FALSE(categoryErrorSent);
}

TEST_F(FocMotorCanBridgeTest, OnSetPositionSetpoint_ThreeTurnsAway_AcksSuccess)
{
    ConstructFixtureInReady();
    GivenModeSelected(can::FocMotorMode::position);
    AlignAfterBoot();
    ResetCaptures();

    DispatchSetpoint(can::focSetPositionSetpointId, 6.0f * std::numbers::pi_v<float>);

    ExpectAcknowledged(can::focSetPositionSetpointId, services::CanAckStatus::success);
}

TEST_F(FocMotorCanBridgeTest, OnSetPositionSetpoint_BeyondAThousandTurns_RejectsInvalidPayload)
{
    ConstructFixtureInReady();
    GivenModeSelected(can::FocMotorMode::position);
    AlignAfterBoot();
    ResetCaptures();

    DispatchSetpoint(can::focSetPositionSetpointId, foc::CommandLimits::maxPositionSetpoint * 1.001f);

    ExpectAcknowledged(can::focSetPositionSetpointId, services::CanAckStatus::invalidPayload);
}

TEST_F(FocMotorCanBridgeTest, OnSetPositionSetpoint_InLinearMode_ChecksTheTravelLimitsWithoutTakingTheSetpointModuloATurn)
{
    ConstructFixtureInReady();
    GivenModeSelected(can::FocMotorMode::position);
    AlignAfterBoot();
    coordinator->Config().limits.positionMinimum = -0.5f;
    coordinator->Config().limits.positionMaximum = 0.5f;
    ResetCaptures();

    DispatchSetpoint(can::focSetPositionSetpointId, 0.4f + 2.0f * std::numbers::pi_v<float>);

    ExpectAcknowledged(can::focSetPositionSetpointId, services::CanAckStatus::invalidPayload);
}

TEST_F(FocMotorCanBridgeTest, OnSetPositionSetpoint_InCircularMode_ChecksTheTravelLimitsOnTheSetpointModuloATurn)
{
    ConstructFixtureInReady();
    GivenModeSelected(can::FocMotorMode::position);
    AlignAfterBoot();
    coordinator->Config().limits.positionMinimum = -0.5f;
    coordinator->Config().limits.positionMaximum = 0.5f;
    coordinator->Config().positionCircular = 1;
    ResetCaptures();

    DispatchSetpoint(can::focSetPositionSetpointId, 0.4f + 2.0f * std::numbers::pi_v<float>);

    ExpectAcknowledged(can::focSetPositionSetpointId, services::CanAckStatus::success);
}

TEST_F(FocMotorCanBridgeTest, OnSetPositionSetpoint_WithinTheTravelLimits_AcksSuccess)
{
    ConstructFixtureInReady();
    GivenModeSelected(can::FocMotorMode::position);
    AlignAfterBoot();
    coordinator->Config().limits.positionMinimum = -0.5f;
    coordinator->Config().limits.positionMaximum = 0.5f;
    ResetCaptures();

    DispatchSetpoint(can::focSetPositionSetpointId, 0.4f);

    ASSERT_TRUE(ackSpy.last.has_value());
    EXPECT_EQ(ackSpy.last->status, services::CanAckStatus::success);
}

TEST_F(FocMotorCanBridgeTest, OnSetTorqueSetpoint_InSpeedMode_RejectsWithModeMismatch)
{
    ConstructFixture();
    GivenModeSelected(can::FocMotorMode::speed);
    ResetCaptures();

    DispatchSetpoint(can::focSetTorqueSetpointId, 0.0f);

    EXPECT_TRUE(categoryErrorSent);
    EXPECT_EQ(lastCategoryError, can::FocMotorCategoryError::modeMismatch);
    ASSERT_TRUE(ackSpy.last.has_value());
    EXPECT_EQ(ackSpy.last->status, services::CanAckStatus::categoryError);
}

TEST_F(FocMotorCanBridgeTest, OnSetTorqueSetpoint_ExceedsInverterCurrent_RejectsWithInvalidPayload)
{
    ConstructFixtureInReady();
    ResetCaptures();

    DispatchSetpoint(can::focSetTorqueSetpointId, 3276.7f);

    ASSERT_TRUE(ackSpy.last.has_value());
    EXPECT_EQ(ackSpy.last->status, services::CanAckStatus::invalidPayload);
    EXPECT_FALSE(categoryErrorSent);
}

TEST_F(FocMotorCanBridgeTest, AnAcceptedSetpoint_IsReportedToTheCommandObserver)
{
    ConstructFixtureInReady();
    uint32_t accepted{ 0 };
    bridge->ObserveCommands([&accepted]()
        {
            ++accepted;
        });
    ResetCaptures();

    DispatchSetpoint(can::focSetTorqueSetpointId, 10.0f);

    EXPECT_EQ(1u, accepted);
}

TEST_F(FocMotorCanBridgeTest, ARejectedSetpoint_IsNotReportedToTheCommandObserver)
{
    ConstructFixtureInReady();
    uint32_t accepted{ 0 };
    bridge->ObserveCommands([&accepted]()
        {
            ++accepted;
        });
    ResetCaptures();

    DispatchSetpoint(can::focSetTorqueSetpointId, 3276.7f);
    GivenModeSelected(can::FocMotorMode::speed);
    DispatchSetpoint(can::focSetTorqueSetpointId, 0.0f);

    EXPECT_EQ(0u, accepted);
}

TEST_F(FocMotorCanBridgeTest, AnAcceptedStart_IsReportedToTheCommandObserver)
{
    ConstructFixtureInReady();
    uint32_t accepted{ 0 };
    bridge->ObserveCommands([&accepted]()
        {
            ++accepted;
        });
    ResetCaptures();

    DispatchCommand(can::focStartId);

    EXPECT_EQ(1u, accepted);
}

TEST_F(FocMotorCanBridgeTest, ARefusedStart_IsNotReportedToTheCommandObserver)
{
    ConstructFixture();
    uint32_t accepted{ 0 };
    bridge->ObserveCommands([&accepted]()
        {
            ++accepted;
        });
    ResetCaptures();

    DispatchCommand(can::focStartId);

    EXPECT_EQ(0u, accepted);
}

TEST_F(FocMotorCanBridgeTest, BroadcastFault_CommandTimeout_MapsToCommandTimeout)
{
    ConstructFixture();
    ResetCaptures();

    bridge->BroadcastFault(state_machine::FaultCode::commandTimeout);

    ASSERT_GE(lastSentData.size(), 2u);
    EXPECT_EQ(lastSentData[1], static_cast<uint8_t>(can::FocFaultCode::commandTimeout));
    EXPECT_EQ(12u, static_cast<uint8_t>(can::FocFaultCode::commandTimeout));
}

TEST_F(FocMotorCanBridgeTest, BroadcastFault_PositionLimit_MapsToPositionLimit)
{
    ConstructFixture();
    ResetCaptures();

    bridge->BroadcastFault(state_machine::FaultCode::positionLimit);

    ASSERT_GE(lastSentData.size(), 2u);
    EXPECT_EQ(lastSentData[1], static_cast<uint8_t>(can::FocFaultCode::positionLimit));
    EXPECT_EQ(13u, static_cast<uint8_t>(can::FocFaultCode::positionLimit));
}

TEST_F(FocMotorCanBridgeTest, OnSelectControlMode_UnrecognisedMode_IsRejected)
{
    ConstructFixture();
    ResetCaptures();

    hal::Can::Message data;
    data.resize(2, 0);
    data[1] = 0xFF;
    EXPECT_EQ(services::CanDispatchResult::rejected, Dispatch(can::focSelectControlModeId, data));
    EXPECT_FALSE(ackSpy.last.has_value());
    EXPECT_FALSE(selectResponseSent);
}

TEST_F(FocMotorCanBridgeTest, OnSelectControlMode_WhilePending_RejectsBusy)
{
    ConstructFixture();

    EXPECT_CALL(nvmMock, SaveConfig(_, _)).Times(AnyNumber());

    hal::Can::Message data;
    data.resize(2, 0);
    data[1] = static_cast<uint8_t>(can::FocMotorMode::speed);
    motorServer->HandleMessage(can::focSelectControlModeId, data);

    ResetCaptures();
    motorServer->HandleMessage(can::focSelectControlModeId, data);
    ExecuteAllActions();

    EXPECT_TRUE(categoryErrorSent);
    EXPECT_EQ(lastCategoryError, can::FocMotorCategoryError::busy);
}

TEST_F(FocMotorCanBridgeTest, OnSelectControlMode_InvalidMode_IsRejected)
{
    ConstructFixture();
    ResetCaptures();

    hal::Can::Message data;
    data.resize(2, 0);
    data[1] = 0xFF;
    EXPECT_EQ(services::CanDispatchResult::rejected, Dispatch(can::focSelectControlModeId, data));
    EXPECT_FALSE(ackSpy.last.has_value());
    EXPECT_FALSE(selectResponseSent);
}

TEST_F(FocMotorCanBridgeTest, OnSelectControlMode_WhenEnabled_RejectsWithCategoryError)
{
    ConstructFixtureInReady();
    DispatchCommand(can::focStartId);
    ResetCaptures();

    EXPECT_CALL(nvmMock, SaveConfig(_, _)).Times(0);

    hal::Can::Message data;
    data.resize(2, 0);
    data[1] = static_cast<uint8_t>(can::FocMotorMode::speed);
    Dispatch(can::focSelectControlModeId, data);

    EXPECT_TRUE(categoryErrorSent);
    EXPECT_FALSE(selectResponseSent);
}

TEST_F(FocMotorCanBridgeTest, OnIdentifyElectrical_StoresTheResultReadBackAsParametersAndAcksSuccess)
{
    ConstructFixture();

    EXPECT_CALL(electricalIdentMock, EstimateResistanceAndInductance(_, _))
        .WillOnce(Invoke([](const services::ElectricalParametersIdentification::ResistanceAndInductanceConfig&,
                             infra::Function<void(services::ElectricalParametersIdentification::ResistanceInductanceResult)> done)
            {
                done(services::ElectricalParametersIdentification::ResistanceInductanceResult{ foc::Ohm{ 0.5f }, foc::MilliHenry{ 1.0f }, 1.0f });
            }));
    EXPECT_CALL(electricalIdentMock, EstimateNumberOfPolePairs(_, _))
        .WillOnce(Invoke([](const services::ElectricalParametersIdentification::PolePairsConfig&,
                             infra::Function<void(std::optional<std::size_t>)> done)
            {
                done(std::size_t{ 4 });
            }));
    EXPECT_CALL(alignmentMock, ForceAlignment(_, _, _))
        .WillOnce(Invoke([](std::size_t, const auto&,
                             infra::Function<void(std::optional<foc::Radians>)> done)
            {
                done(foc::Radians{ 0.0f });
            }));
    EXPECT_CALL(nvmMock, SaveCalibration(_, _))
        .WillOnce(Invoke([](const services::CalibrationData& data, infra::Function<void(services::NvmStatus)> done)
            {
                EXPECT_EQ(data.stage, services::CalibrationStage::complete);
                done(services::NvmStatus::Ok);
            }));
    EXPECT_CALL(encoderMock, Set(_)).Times(AnyNumber());

    ResetCaptures();
    DispatchCommand(can::focIdentifyElectricalId);

    EXPECT_EQ(lastSentMsgType, 0);
    ASSERT_TRUE(ackSpy.last.has_value());
    EXPECT_EQ(ackSpy.last->status, services::CanAckStatus::success);
    EXPECT_FALSE(categoryErrorSent);

    DispatchQueryParameter(can::FocParameter::resistance);
    ExpectAnswered(0.5f, false);
    DispatchQueryParameter(can::FocParameter::inductance);
    ExpectAnswered(1.0f, false);
    DispatchQueryParameter(can::FocParameter::polePairs);
    ExpectAnswered(4.0f, false);
}

TEST_F(FocMotorCanBridgeTest, OnIdentifyElectrical_AlignmentFails_SendsCalibrationFailed)
{
    ConstructFixture();
    EXPECT_CALL(alignmentMock, LastFailure()).WillRepeatedly(Return(services::MotorAlignment::Failure::none));

    EXPECT_CALL(electricalIdentMock, EstimateResistanceAndInductance(_, _))
        .WillOnce(Invoke([](const services::ElectricalParametersIdentification::ResistanceAndInductanceConfig&,
                             infra::Function<void(services::ElectricalParametersIdentification::ResistanceInductanceResult)> done)
            {
                done(services::ElectricalParametersIdentification::ResistanceInductanceResult{ foc::Ohm{ 0.5f }, foc::MilliHenry{ 1.0f }, 1.0f });
            }));
    EXPECT_CALL(electricalIdentMock, EstimateNumberOfPolePairs(_, _))
        .WillOnce(Invoke([](const services::ElectricalParametersIdentification::PolePairsConfig&,
                             infra::Function<void(std::optional<std::size_t>)> done)
            {
                done(std::size_t{ 4 });
            }));
    EXPECT_CALL(alignmentMock, ForceAlignment(_, _, _))
        .WillOnce(Invoke([](std::size_t, const auto&,
                             infra::Function<void(std::optional<foc::Radians>)> done)
            {
                done(std::nullopt);
            }));

    ResetCaptures();
    DispatchCommand(can::focIdentifyElectricalId);

    EXPECT_TRUE(categoryErrorSent);
    EXPECT_EQ(lastCategoryError, can::FocMotorCategoryError::calibrationFailed);
}

TEST_F(FocMotorCanBridgeTest, OnIdentifyElectrical_CannotEnableBeforeAlignment)
{
    ConstructFixture();

    infra::Function<void(std::optional<foc::Radians>)> capturedAlignCallback;
    EXPECT_CALL(electricalIdentMock, EstimateResistanceAndInductance(_, _))
        .WillOnce(Invoke([](const services::ElectricalParametersIdentification::ResistanceAndInductanceConfig&,
                             infra::Function<void(services::ElectricalParametersIdentification::ResistanceInductanceResult)> done)
            {
                done(services::ElectricalParametersIdentification::ResistanceInductanceResult{ foc::Ohm{ 0.5f }, foc::MilliHenry{ 1.0f }, 1.0f });
            }));
    EXPECT_CALL(electricalIdentMock, EstimateNumberOfPolePairs(_, _))
        .WillOnce(Invoke([](const services::ElectricalParametersIdentification::PolePairsConfig&,
                             infra::Function<void(std::optional<std::size_t>)> done)
            {
                done(std::size_t{ 4 });
            }));
    EXPECT_CALL(alignmentMock, ForceAlignment(_, _, _))
        .WillOnce(Invoke([&capturedAlignCallback](std::size_t, const auto&,
                             infra::Function<void(std::optional<foc::Radians>)> done)
            {
                capturedAlignCallback = done;
            }));

    motorServer->HandleMessage(can::focIdentifyElectricalId, SequenceOnlyPayload());
    ExecuteAllActions();

    ResetCaptures();
    DispatchCommand(can::focStartId);

    ASSERT_TRUE(ackSpy.last.has_value());
    EXPECT_EQ(ackSpy.last->status, services::CanAckStatus::invalidState);
}

TEST_F(FocMotorCanBridgeTest, OnIdentifyElectrical_FailedResistance_SendsCalibrationFailed)
{
    ConstructFixture();

    EXPECT_CALL(electricalIdentMock, EstimateResistanceAndInductance(_, _))
        .WillOnce(Invoke([](const services::ElectricalParametersIdentification::ResistanceAndInductanceConfig&,
                             infra::Function<void(services::ElectricalParametersIdentification::ResistanceInductanceResult)> done)
            {
                done(services::ElectricalParametersIdentification::ResistanceInductanceResult{});
            }));

    ResetCaptures();
    DispatchCommand(can::focIdentifyElectricalId);

    EXPECT_TRUE(categoryErrorSent);
    EXPECT_EQ(lastCategoryError, can::FocMotorCategoryError::calibrationFailed);
}

TEST_F(FocMotorCanBridgeTest, OnIdentifyElectrical_FailedResistance_ReleasesTheReservation)
{
    ConstructFixture();

    EXPECT_CALL(electricalIdentMock, EstimateResistanceAndInductance(_, _))
        .WillOnce(Invoke([](const services::ElectricalParametersIdentification::ResistanceAndInductanceConfig&,
                             infra::Function<void(services::ElectricalParametersIdentification::ResistanceInductanceResult)> done)
            {
                done(services::ElectricalParametersIdentification::ResistanceInductanceResult{});
            }));

    DispatchCommand(can::focIdentifyElectricalId);

    EXPECT_TRUE(std::holds_alternative<state_machine::Idle>(coordinator->Drive().ActiveStateMachine().CurrentState()));
}

TEST_F(FocMotorCanBridgeTest, OnIdentifyElectrical_PoorFitWithAValidCalibration_ReturnsToReady)
{
    ConstructFixtureInReady();

    EXPECT_CALL(electricalIdentMock, EstimateResistanceAndInductance(_, _))
        .WillOnce(Invoke([](const services::ElectricalParametersIdentification::ResistanceAndInductanceConfig&,
                             infra::Function<void(services::ElectricalParametersIdentification::ResistanceInductanceResult)> done)
            {
                done(services::ElectricalParametersIdentification::ResistanceInductanceResult{ foc::Ohm{ 0.5f }, foc::MilliHenry{ 1.0f }, 0.3f });
            }));

    ResetCaptures();
    DispatchCommand(can::focIdentifyElectricalId);

    EXPECT_TRUE(categoryErrorSent);
    EXPECT_EQ(lastCategoryError, can::FocMotorCategoryError::calibrationFailed);
    EXPECT_TRUE(std::holds_alternative<state_machine::Ready>(coordinator->Drive().ActiveStateMachine().CurrentState()));
}

TEST_F(FocMotorCanBridgeTest, OnIdentifyElectrical_NoPolePairs_ReleasesTheReservation)
{
    ConstructFixture();

    EXPECT_CALL(electricalIdentMock, EstimateResistanceAndInductance(_, _))
        .WillOnce(Invoke([](const services::ElectricalParametersIdentification::ResistanceAndInductanceConfig&,
                             infra::Function<void(services::ElectricalParametersIdentification::ResistanceInductanceResult)> done)
            {
                done(services::ElectricalParametersIdentification::ResistanceInductanceResult{ foc::Ohm{ 0.5f }, foc::MilliHenry{ 1.0f }, 1.0f });
            }));
    EXPECT_CALL(electricalIdentMock, EstimateNumberOfPolePairs(_, _))
        .WillOnce(Invoke([](const services::ElectricalParametersIdentification::PolePairsConfig&,
                             infra::Function<void(std::optional<std::size_t>)> done)
            {
                done(std::nullopt);
            }));

    ResetCaptures();
    DispatchCommand(can::focIdentifyElectricalId);

    EXPECT_TRUE(categoryErrorSent);
    EXPECT_TRUE(std::holds_alternative<state_machine::Idle>(coordinator->Drive().ActiveStateMachine().CurrentState()));
}

TEST_F(FocMotorCanBridgeTest, OnIdentifyElectrical_AfterAnEmergencyStopAbandonedTheRun_IsAcceptedAgain)
{
    ConstructFixture();

    EXPECT_CALL(electricalIdentMock, EstimateResistanceAndInductance(_, _)).Times(2);

    DispatchCommand(can::focIdentifyElectricalId);
    DispatchCommand(can::focEmergencyStopId);

    ResetCaptures();
    DispatchCommand(can::focIdentifyElectricalId);

    EXPECT_FALSE(categoryErrorSent);
    EXPECT_TRUE(std::holds_alternative<state_machine::Calibrating>(coordinator->Drive().ActiveStateMachine().CurrentState()));
}

TEST_F(FocMotorCanBridgeTest, OnIdentifyElectrical_MeasuresTheOffsetsAtRestBeforeTheResistanceAndStoresThem)
{
    bridgeMeasuresOffsets = true;
    ConstructFixture();

    const foc::PhaseCurrents measured{ foc::Ampere{ 0.025f }, foc::Ampere{ -0.017f }, foc::Ampere{ 0.045f } };
    std::optional<services::CalibrationData> saved;

    InSequence order;
    EXPECT_CALL(standstillMock, Await(_)).WillOnce(Invoke([](const infra::Function<void(bool)>& done)
        {
            done(true);
        }));
    EXPECT_CALL(currentOffsetsMock, Measure(_)).WillOnce(Invoke([&measured](const infra::Function<void(std::optional<foc::PhaseCurrents>)>& done)
        {
            done(measured);
        }));
    EXPECT_CALL(currentOffsetsMock, Noise()).WillOnce(Return(foc::Ampere{ 0.0386f }));
    EXPECT_CALL(currentOffsetsMock, Apply(_)).WillOnce(Invoke([](const foc::PhaseCurrents& offsets)
        {
            EXPECT_NEAR(offsets.a.Value(), 0.025f, 1e-6f);
            EXPECT_NEAR(offsets.b.Value(), -0.017f, 1e-6f);
            EXPECT_NEAR(offsets.c.Value(), 0.045f, 1e-6f);
        }));
    EXPECT_CALL(electricalIdentMock, EstimateResistanceAndInductance(_, _))
        .WillOnce(Invoke([](const services::ElectricalParametersIdentification::ResistanceAndInductanceConfig&,
                             infra::Function<void(services::ElectricalParametersIdentification::ResistanceInductanceResult)> done)
            {
                done(services::ElectricalParametersIdentification::ResistanceInductanceResult{ foc::Ohm{ 0.5f }, foc::MilliHenry{ 1.0f }, 1.0f });
            }));
    EXPECT_CALL(electricalIdentMock, EstimateNumberOfPolePairs(_, _))
        .WillOnce(Invoke([](const services::ElectricalParametersIdentification::PolePairsConfig&,
                             infra::Function<void(std::optional<std::size_t>)> done)
            {
                done(std::size_t{ 4 });
            }));
    EXPECT_CALL(alignmentMock, ForceAlignment(_, _, _))
        .WillOnce(Invoke([](std::size_t, const auto&,
                             infra::Function<void(std::optional<foc::Radians>)> done)
            {
                done(foc::Radians{ 0.0f });
            }));
    EXPECT_CALL(nvmMock, SaveCalibration(_, _))
        .WillOnce(Invoke([&saved](const services::CalibrationData& data, infra::Function<void(services::NvmStatus)> done)
            {
                saved = data;
                done(services::NvmStatus::Ok);
            }));

    ResetCaptures();
    DispatchCommand(can::focIdentifyElectricalId);

    ASSERT_TRUE(saved.has_value());
    EXPECT_NEAR(saved->currentOffsetA, 0.025f, 1e-6f);
    EXPECT_NEAR(saved->currentOffsetB, -0.017f, 1e-6f);
    EXPECT_NEAR(saved->currentOffsetC, 0.045f, 1e-6f);
    EXPECT_EQ(saved->currentNoiseMilliAmpere, 39);
    ASSERT_TRUE(ackSpy.last.has_value());
    EXPECT_EQ(ackSpy.last->status, services::CanAckStatus::success);
}

TEST_F(FocMotorCanBridgeTest, OnIdentifyElectrical_RotorNotAtRest_FailsAndReleasesTheReservation)
{
    bridgeMeasuresOffsets = true;
    ConstructFixture();

    EXPECT_CALL(standstillMock, Await(_)).WillOnce(Invoke([](const infra::Function<void(bool)>& done)
        {
            done(false);
        }));

    ResetCaptures();
    DispatchCommand(can::focIdentifyElectricalId);

    EXPECT_TRUE(categoryErrorSent);
    EXPECT_EQ(lastCategoryError, can::FocMotorCategoryError::calibrationFailed);
    EXPECT_TRUE(std::holds_alternative<state_machine::Idle>(coordinator->Drive().ActiveStateMachine().CurrentState()));
}

TEST_F(FocMotorCanBridgeTest, OnIdentifyElectrical_FailedOffsetMeasurement_FailsAndReleasesTheReservation)
{
    bridgeMeasuresOffsets = true;
    ConstructFixture();

    EXPECT_CALL(standstillMock, Await(_)).WillOnce(Invoke([](const infra::Function<void(bool)>& done)
        {
            done(true);
        }));
    EXPECT_CALL(currentOffsetsMock, Measure(_)).WillOnce(Invoke([](const infra::Function<void(std::optional<foc::PhaseCurrents>)>& done)
        {
            done(std::nullopt);
        }));

    ResetCaptures();
    DispatchCommand(can::focIdentifyElectricalId);

    EXPECT_TRUE(categoryErrorSent);
    EXPECT_EQ(lastCategoryError, can::FocMotorCategoryError::calibrationFailed);
    EXPECT_TRUE(std::holds_alternative<state_machine::Idle>(coordinator->Drive().ActiveStateMachine().CurrentState()));
}

TEST_F(FocMotorCanBridgeTest, OnRequestTelemetry_InIdle_BroadcastsIdleStatus)
{
    ConstructFixture();
    ResetCaptures();

    DispatchCommand(can::focRequestTelemetryId);

    ASSERT_TRUE(statusFrame.has_value());
    ASSERT_EQ(statusFrame->size(), 2u);
    EXPECT_EQ((*statusFrame)[0], static_cast<uint8_t>(can::FocMotorState::idle));
    EXPECT_EQ((*statusFrame)[1], static_cast<uint8_t>(can::FocFaultCode::none));
    ASSERT_TRUE(ackSpy.last.has_value());
    EXPECT_EQ(ackSpy.last->status, services::CanAckStatus::success);
}

TEST_F(FocMotorCanBridgeTest, OnRequestTelemetry_InReady_BroadcastsReadyStatus)
{
    ConstructFixtureInReady();
    ResetCaptures();

    DispatchCommand(can::focRequestTelemetryId);

    ASSERT_TRUE(statusFrame.has_value());
    ASSERT_EQ(statusFrame->size(), 2u);
    EXPECT_EQ((*statusFrame)[0], static_cast<uint8_t>(can::FocMotorState::ready));
    EXPECT_EQ(5u, static_cast<uint8_t>(can::FocMotorState::ready));
    EXPECT_EQ((*statusFrame)[1], static_cast<uint8_t>(can::FocFaultCode::none));
}

TEST_F(FocMotorCanBridgeTest, OnRequestTelemetry_InPartialCalibration_BroadcastsPartialCalibrationStatus)
{
    ConstructFixtureInPartialCalibration();
    ResetCaptures();

    DispatchCommand(can::focRequestTelemetryId);

    ASSERT_TRUE(statusFrame.has_value());
    ASSERT_EQ(statusFrame->size(), 2u);
    EXPECT_EQ((*statusFrame)[0], static_cast<uint8_t>(can::FocMotorState::partialCalibration));
    EXPECT_EQ((*statusFrame)[1], static_cast<uint8_t>(can::FocFaultCode::none));
    ASSERT_TRUE(ackSpy.last.has_value());
    EXPECT_EQ(ackSpy.last->status, services::CanAckStatus::success);
}

TEST_F(FocMotorCanBridgeTest, OnRequestTelemetry_InEnabled_BroadcastsRunningStatus)
{
    ConstructFixtureInReady();
    DispatchCommand(can::focStartId);
    ResetCaptures();

    DispatchCommand(can::focRequestTelemetryId);

    ASSERT_TRUE(statusFrame.has_value());
    ASSERT_EQ(statusFrame->size(), 2u);
    EXPECT_EQ((*statusFrame)[0], static_cast<uint8_t>(can::FocMotorState::running));
    EXPECT_EQ((*statusFrame)[1], static_cast<uint8_t>(can::FocFaultCode::none));
}

TEST_F(FocMotorCanBridgeTest, SetParameter_ATelemetryRateOfZero_IsStoredToStopTheStream)
{
    ConstructFixtureInReady();
    DispatchCommand(can::focStartId);
    ResetCaptures();

    ExpectConfigSaved();
    DispatchSetParameter(can::FocParameter::telemetryRate, 0.0f);

    ASSERT_TRUE(savedConfig.has_value());
    EXPECT_EQ(savedConfig->telemetryRateHz, 0u);
    ExpectAnswered(0.0f, false);
}

TEST_F(FocMotorCanBridgeTest, SetParameter_TheTelemetryRate_IsStoredAndReadBack)
{
    ConstructFixture();
    ResetCaptures();

    ExpectConfigSaved();
    DispatchSetParameter(can::FocParameter::telemetryRate, 1000.0f);

    ASSERT_TRUE(savedConfig.has_value());
    EXPECT_EQ(savedConfig->telemetryRateHz, 1000u);
    ExpectAnswered(1000.0f, false);

    DispatchQueryParameter(can::FocParameter::telemetryRate);
    ExpectAnswered(1000.0f, false);
}

TEST_F(FocMotorCanBridgeTest, SetParameter_ATelemetryRateThatCannotBeStored_IsTakenBack)
{
    ConstructFixture();
    const auto before = coordinator->Config().telemetryRateHz;
    ResetCaptures();

    ExpectConfigSaved(services::NvmStatus::WriteFailed);
    DispatchSetParameter(can::FocParameter::telemetryRate, 500.0f);

    EXPECT_TRUE(categoryErrorSent);
    EXPECT_EQ(lastCategoryError, can::FocMotorCategoryError::persistenceFailed);
    EXPECT_EQ(coordinator->Config().telemetryRateHz, before);
}

TEST_F(FocMotorCanBridgeTest, SetParameter_ATelemetryRateAboveOneKilohertz_IsRejected)
{
    ConstructFixture();
    const auto before = coordinator->Config().telemetryRateHz;
    ResetCaptures();

    EXPECT_EQ(services::CanDispatchResult::rejected, Dispatch(can::focSetParameterId, Bytes({ 0x00, static_cast<uint8_t>(can::FocParameter::telemetryRate), 0x44, 0x7A, 0x40, 0x00 })));

    EXPECT_EQ(coordinator->Config().telemetryRateHz, before);
    EXPECT_FALSE(savedConfig.has_value());
}

TEST_F(FocMotorCanBridgeTest, BroadcastFault_Overcurrent_EmitsTelemetryStatusFrameWithFaultState)
{
    ConstructFixture();
    ResetCaptures();

    bridge->BroadcastFault(state_machine::FaultCode::overcurrent);

    EXPECT_EQ(lastSentMsgType, can::focTelemetryStatusResponseId);
    ASSERT_GE(lastSentData.size(), 2u);
    EXPECT_EQ(lastSentData[0], static_cast<uint8_t>(can::FocMotorState::fault));
    EXPECT_EQ(lastSentData[1], static_cast<uint8_t>(can::FocFaultCode::overCurrent));
}

TEST_F(FocMotorCanBridgeTest, BroadcastFault_Overvoltage_MapsToOverVoltage)
{
    ConstructFixture();
    ResetCaptures();

    bridge->BroadcastFault(state_machine::FaultCode::overvoltage);

    EXPECT_EQ(lastSentMsgType, can::focTelemetryStatusResponseId);
    ASSERT_GE(lastSentData.size(), 2u);
    EXPECT_EQ(lastSentData[1], static_cast<uint8_t>(can::FocFaultCode::overVoltage));
}

TEST_F(FocMotorCanBridgeTest, BroadcastFault_Overtemperature_MapsToOverTemperature)
{
    ConstructFixture();
    ResetCaptures();

    bridge->BroadcastFault(state_machine::FaultCode::overtemperature);

    EXPECT_EQ(lastSentMsgType, can::focTelemetryStatusResponseId);
    ASSERT_GE(lastSentData.size(), 2u);
    EXPECT_EQ(lastSentData[1], static_cast<uint8_t>(can::FocFaultCode::overTemperature));
}

TEST_F(FocMotorCanBridgeTest, BroadcastFault_EncoderLoss_MapsToSensorFault)
{
    ConstructFixture();
    ResetCaptures();

    bridge->BroadcastFault(state_machine::FaultCode::encoderLoss);

    EXPECT_EQ(lastSentMsgType, can::focTelemetryStatusResponseId);
    ASSERT_GE(lastSentData.size(), 2u);
    EXPECT_EQ(lastSentData[1], static_cast<uint8_t>(can::FocFaultCode::sensorFault));
}

TEST_F(FocMotorCanBridgeTest, BroadcastFault_Stall_MapsToStall)
{
    ConstructFixture();
    ResetCaptures();

    bridge->BroadcastFault(state_machine::FaultCode::stall);

    EXPECT_EQ(lastSentMsgType, can::focTelemetryStatusResponseId);
    ASSERT_GE(lastSentData.size(), 2u);
    EXPECT_EQ(lastSentData[1], static_cast<uint8_t>(can::FocFaultCode::stall));
}

TEST_F(FocMotorCanBridgeTest, BroadcastFault_PhaseMissing_MapsToPhaseMissing)
{
    ConstructFixture();
    ResetCaptures();

    bridge->BroadcastFault(state_machine::FaultCode::phaseMissing);

    EXPECT_EQ(lastSentMsgType, can::focTelemetryStatusResponseId);
    ASSERT_GE(lastSentData.size(), 2u);
    EXPECT_EQ(lastSentData[1], static_cast<uint8_t>(can::FocFaultCode::phaseMissing));
    EXPECT_EQ(7u, static_cast<uint8_t>(can::FocFaultCode::phaseMissing));
}

TEST_F(FocMotorCanBridgeTest, BroadcastFault_HardwareFault_MapsToHardwareFault)
{
    ConstructFixture();
    ResetCaptures();

    bridge->BroadcastFault(state_machine::FaultCode::hardwareFault);

    EXPECT_EQ(lastSentMsgType, can::focTelemetryStatusResponseId);
    ASSERT_GE(lastSentData.size(), 2u);
    EXPECT_EQ(lastSentData[1], static_cast<uint8_t>(can::FocFaultCode::hardwareFault));
    EXPECT_EQ(8u, static_cast<uint8_t>(can::FocFaultCode::hardwareFault));
}

TEST_F(FocMotorCanBridgeTest, BroadcastFault_CalibrationFailed_MapsToCalibrationFailed)
{
    ConstructFixture();
    ResetCaptures();

    bridge->BroadcastFault(state_machine::FaultCode::calibrationFailed);

    EXPECT_EQ(lastSentMsgType, can::focTelemetryStatusResponseId);
    ASSERT_GE(lastSentData.size(), 2u);
    EXPECT_EQ(lastSentData[1], static_cast<uint8_t>(can::FocFaultCode::calibrationFailed));
    EXPECT_EQ(9u, static_cast<uint8_t>(can::FocFaultCode::calibrationFailed));
}

TEST_F(FocMotorCanBridgeTest, BroadcastFault_Overspeed_MapsToOverSpeed)
{
    ConstructFixture();
    ResetCaptures();

    bridge->BroadcastFault(state_machine::FaultCode::overspeed);

    EXPECT_EQ(lastSentMsgType, can::focTelemetryStatusResponseId);
    ASSERT_GE(lastSentData.size(), 2u);
    EXPECT_EQ(lastSentData[1], static_cast<uint8_t>(can::FocFaultCode::overSpeed));
    EXPECT_EQ(10u, static_cast<uint8_t>(can::FocFaultCode::overSpeed));
}

TEST_F(FocMotorCanBridgeTest, BroadcastFault_FollowingError_MapsToFollowingError)
{
    ConstructFixture();
    ResetCaptures();

    bridge->BroadcastFault(state_machine::FaultCode::followingError);

    ASSERT_GE(lastSentData.size(), 2u);
    EXPECT_EQ(lastSentData[1], static_cast<uint8_t>(can::FocFaultCode::followingError));
    EXPECT_EQ(11u, static_cast<uint8_t>(can::FocFaultCode::followingError));
}

TEST_F(FocMotorCanBridgeTest, BroadcastFault_None_MapsToNone)
{
    ConstructFixture();
    ResetCaptures();

    bridge->BroadcastFault(state_machine::FaultCode::none);

    EXPECT_EQ(lastSentMsgType, can::focTelemetryStatusResponseId);
    ASSERT_GE(lastSentData.size(), 2u);
    EXPECT_EQ(lastSentData[1], static_cast<uint8_t>(can::FocFaultCode::none));
}

TEST_F(FocMotorCanBridgeTest, BroadcastFault_TelemetryFrame_CarriesTheStateAndFaultCodeOnly)
{
    ConstructFixture();
    ResetCaptures();

    bridge->BroadcastFault(state_machine::FaultCode::overcurrent);

    EXPECT_EQ(lastSentData.size(), 2u);
}

TEST_F(FocMotorCanBridgeTest, OnIdentifyElectrical_SecondStepFails_SendsCalibrationFailed)
{
    ConstructFixture();

    EXPECT_CALL(electricalIdentMock, EstimateResistanceAndInductance(_, _))
        .WillOnce(Invoke([](const services::ElectricalParametersIdentification::ResistanceAndInductanceConfig&,
                             infra::Function<void(services::ElectricalParametersIdentification::ResistanceInductanceResult)> done)
            {
                done(services::ElectricalParametersIdentification::ResistanceInductanceResult{ foc::Ohm{ 0.5f }, foc::MilliHenry{ 1.0f }, 1.0f });
            }));
    EXPECT_CALL(electricalIdentMock, EstimateNumberOfPolePairs(_, _))
        .WillOnce(Invoke([](const services::ElectricalParametersIdentification::PolePairsConfig&,
                             infra::Function<void(std::optional<std::size_t>)> done)
            {
                done(std::nullopt);
            }));

    ResetCaptures();
    DispatchCommand(can::focIdentifyElectricalId);

    EXPECT_TRUE(categoryErrorSent);
    EXPECT_EQ(lastCategoryError, can::FocMotorCategoryError::calibrationFailed);
}

TEST_F(FocMotorCanBridgeTest, OnIdentifyElectrical_WhilePending_ReturnsBusy)
{
    ConstructFixture();

    infra::Function<void(services::ElectricalParametersIdentification::ResistanceInductanceResult)> capturedCallback;
    EXPECT_CALL(electricalIdentMock, EstimateResistanceAndInductance(_, _))
        .WillOnce(Invoke([&capturedCallback](const services::ElectricalParametersIdentification::ResistanceAndInductanceConfig&,
                             infra::Function<void(services::ElectricalParametersIdentification::ResistanceInductanceResult)> done)
            {
                capturedCallback = done;
            }));

    motorServer->HandleMessage(can::focIdentifyElectricalId, SequenceOnlyPayload());

    ResetCaptures();
    DispatchCommand(can::focIdentifyElectricalId);

    EXPECT_TRUE(categoryErrorSent);
    EXPECT_EQ(lastCategoryError, can::FocMotorCategoryError::busy);
}

TEST_F(FocMotorCanBridgeTest, OnIdentifyElectrical_WhileASettingIsBeingStored_IsBusy)
{
    ConstructFixture();
    infra::Function<void(services::NvmStatus)> pendingSave;
    EXPECT_CALL(nvmMock, SaveConfig(_, _))
        .WillOnce(Invoke([&pendingSave](const services::ConfigData&, infra::Function<void(services::NvmStatus)> done)
            {
                pendingSave = done;
            }));
    DispatchSetParameter(can::FocParameter::currentBoundaryLayer, 0.8f);
    ResetCaptures();

    DispatchCommand(can::focIdentifyElectricalId);

    EXPECT_TRUE(categoryErrorSent);
    EXPECT_EQ(lastCategoryErrorOriginCmd, can::focIdentifyElectricalId);
    EXPECT_EQ(lastCategoryError, can::FocMotorCategoryError::busy);

    pendingSave(services::NvmStatus::Ok);
    ExecuteAllActions();
}

TEST_F(FocMotorCanBridgeTest, Align_WhileASettingIsBeingStored_IsBusy)
{
    ConstructFixtureInReady();
    infra::Function<void(services::NvmStatus)> pendingSave;
    EXPECT_CALL(nvmMock, SaveConfig(_, _))
        .WillOnce(Invoke([&pendingSave](const services::ConfigData&, infra::Function<void(services::NvmStatus)> done)
            {
                pendingSave = done;
            }));
    DispatchSetParameter(can::FocParameter::currentBoundaryLayer, 0.8f);
    ResetCaptures();

    DispatchCommand(can::focAlignId);

    EXPECT_TRUE(categoryErrorSent);
    EXPECT_EQ(lastCategoryErrorOriginCmd, can::focAlignId);
    EXPECT_EQ(lastCategoryError, can::FocMotorCategoryError::busy);

    pendingSave(services::NvmStatus::Ok);
    ExecuteAllActions();
}

TEST_F(FocMotorCanBridgeTest, OnIdentifyElectrical_InEnabled_RejectsInvalidState)
{
    ConstructFixtureInReady();
    DispatchCommand(can::focStartId);
    ResetCaptures();

    DispatchCommand(can::focIdentifyElectricalId);

    ASSERT_TRUE(ackSpy.last.has_value());
    EXPECT_EQ(ackSpy.last->status, services::CanAckStatus::invalidState);
    EXPECT_FALSE(categoryErrorSent);
}

TEST_F(FocMotorCanBridgeTest, OnIdentifyElectrical_InFault_RejectsInvalidState)
{
    ConstructFixtureInReady();
    faultNotifierMock.TriggerFault(state_machine::FaultCode::overcurrent);
    ResetCaptures();

    DispatchCommand(can::focIdentifyElectricalId);

    ASSERT_TRUE(ackSpy.last.has_value());
    EXPECT_EQ(ackSpy.last->status, services::CanAckStatus::invalidState);
    EXPECT_FALSE(categoryErrorSent);
}

TEST_F(FocMotorCanBridgeTest, OnIdentifyElectrical_RejectedCompletion_RejectsInvalidState)
{
    ConstructFixture();

    EXPECT_CALL(electricalIdentMock, EstimateResistanceAndInductance(_, _))
        .Times(2)
        .WillRepeatedly(Invoke([](const services::ElectricalParametersIdentification::ResistanceAndInductanceConfig&,
                                   infra::Function<void(services::ElectricalParametersIdentification::ResistanceInductanceResult)> done)
            {
                done(services::ElectricalParametersIdentification::ResistanceInductanceResult{ foc::Ohm{ 0.0f }, foc::MilliHenry{ 1.0f }, 1.0f });
            }));
    EXPECT_CALL(electricalIdentMock, EstimateNumberOfPolePairs(_, _))
        .Times(2)
        .WillRepeatedly(Invoke([](const services::ElectricalParametersIdentification::PolePairsConfig&,
                                   infra::Function<void(std::optional<std::size_t>)> done)
            {
                done(std::size_t{ 4 });
            }));

    ResetCaptures();
    DispatchCommand(can::focIdentifyElectricalId);

    ExpectAcknowledged(can::focIdentifyElectricalId, services::CanAckStatus::invalidState);
    EXPECT_FALSE(categoryErrorSent);
    EXPECT_TRUE(std::holds_alternative<state_machine::Idle>(coordinator->Drive().ActiveStateMachine().CurrentState()));

    ResetCaptures();
    DispatchCommand(can::focIdentifyElectricalId);

    ExpectAcknowledged(can::focIdentifyElectricalId, services::CanAckStatus::invalidState);
    EXPECT_FALSE(categoryErrorSent);
}

TEST_F(FocMotorCanBridgeTest, Align_AlignmentFails_SendsCalibrationFailed)
{
    ConstructFixtureInReady();
    EXPECT_CALL(alignmentMock, LastFailure()).WillRepeatedly(Return(services::MotorAlignment::Failure::none));
    EXPECT_CALL(alignmentMock, ForceAlignment(_, _, _))
        .WillOnce(Invoke([](std::size_t, const auto&, const infra::Function<void(std::optional<foc::Radians>)>& done)
            {
                done(std::nullopt);
            }));
    ResetCaptures();

    DispatchCommand(can::focAlignId);
    ExecuteAllActions();

    EXPECT_TRUE(categoryErrorSent);
    EXPECT_EQ(lastCategoryErrorOriginCmd, can::focAlignId);
    EXPECT_EQ(lastCategoryError, can::FocMotorCategoryError::calibrationFailed);
}

TEST_F(FocMotorCanBridgeTest, Align_InterruptedByAFault_SendsAbortedByFault)
{
    ConstructFixtureInReady();
    infra::Function<void(std::optional<foc::Radians>)> pendingAlignment;
    EXPECT_CALL(alignmentMock, ForceAlignment(_, _, _))
        .WillOnce(Invoke([&pendingAlignment](std::size_t, const auto&, const infra::Function<void(std::optional<foc::Radians>)>& done)
            {
                pendingAlignment = done;
            }));
    ResetCaptures();

    DispatchCommand(can::focAlignId);
    faultNotifierMock.TriggerFault(state_machine::FaultCode::overcurrent);
    ExecuteAllActions();

    EXPECT_TRUE(categoryErrorSent);
    EXPECT_EQ(lastCategoryErrorOriginCmd, can::focAlignId);
    EXPECT_EQ(lastCategoryError, can::FocMotorCategoryError::abortedByFault);
}

TEST_F(FocMotorCanBridgeTest, Align_CalibrationNotStored_SendsPersistenceFailed)
{
    ConstructFixtureInReady();
    EXPECT_CALL(nvmMock, SaveCalibration(_, _))
        .WillOnce(Invoke([](const services::CalibrationData&, infra::Function<void(services::NvmStatus)> done)
            {
                done(services::NvmStatus::WriteFailed);
            }));
    EXPECT_CALL(alignmentMock, ForceAlignment(_, _, _))
        .WillOnce(Invoke([](std::size_t, const auto&, const infra::Function<void(std::optional<foc::Radians>)>& done)
            {
                done(foc::Radians{ 0.0f });
            }));
    ResetCaptures();

    DispatchCommand(can::focAlignId);
    ExecuteAllActions();

    EXPECT_TRUE(categoryErrorSent);
    EXPECT_EQ(lastCategoryErrorOriginCmd, can::focAlignId);
    EXPECT_EQ(lastCategoryError, can::FocMotorCategoryError::persistenceFailed);
}

TEST_F(FocMotorCanBridgeTest, Align_InEnabled_RejectsInvalidState)
{
    ConstructFixtureInReady();
    DispatchCommand(can::focStartId);
    ResetCaptures();

    DispatchCommand(can::focAlignId);

    ExpectAcknowledged(can::focAlignId, services::CanAckStatus::invalidState);
    EXPECT_FALSE(categoryErrorSent);
}

TEST_F(FocMotorCanBridgeTest, Align_WithoutElectricalParameters_RejectsInvalidState)
{
    ConstructFixture();
    ResetCaptures();

    DispatchCommand(can::focAlignId);

    ExpectAcknowledged(can::focAlignId, services::CanAckStatus::invalidState);
    EXPECT_FALSE(categoryErrorSent);
}

TEST_F(FocMotorCanBridgeTest, OnRequestTelemetry_InFaultState_BroadcastsFaultStatus)
{
    ConstructFixtureInReady();
    DispatchCommand(can::focStartId);
    faultNotifierMock.TriggerFault(state_machine::FaultCode::overcurrent);
    ExecuteAllActions();
    ResetCaptures();

    DispatchCommand(can::focRequestTelemetryId);

    ASSERT_TRUE(statusFrame.has_value());
    ASSERT_EQ(statusFrame->size(), 2u);
    EXPECT_EQ((*statusFrame)[0], static_cast<uint8_t>(can::FocMotorState::fault));
    EXPECT_EQ((*statusFrame)[1], static_cast<uint8_t>(can::FocFaultCode::overCurrent));
}

TEST_F(FocMotorCanBridgeTest, OnSetTorqueSetpoint_InIdle_RejectsWithInvalidState)
{
    ConstructFixture();
    ResetCaptures();

    DispatchSetpoint(can::focSetTorqueSetpointId, 10.0f);

    ASSERT_TRUE(ackSpy.last.has_value());
    EXPECT_EQ(ackSpy.last->status, services::CanAckStatus::invalidState);
    EXPECT_FALSE(categoryErrorSent);
}

TEST_F(FocMotorCanBridgeTest, OnSetSpeedSetpoint_InIdle_RejectsWithInvalidState)
{
    ConstructFixture();
    GivenModeSelected(can::FocMotorMode::speed);
    ResetCaptures();

    DispatchSetpoint(can::focSetSpeedSetpointId, 50.0f);

    ASSERT_TRUE(ackSpy.last.has_value());
    EXPECT_EQ(ackSpy.last->status, services::CanAckStatus::invalidState);
    EXPECT_FALSE(categoryErrorSent);
}

TEST_F(FocMotorCanBridgeTest, OnSetPositionSetpoint_InIdle_RejectsWithInvalidState)
{
    ConstructFixture();
    GivenModeSelected(can::FocMotorMode::position);
    ResetCaptures();

    DispatchSetpoint(can::focSetPositionSetpointId, 0.5f);

    ASSERT_TRUE(ackSpy.last.has_value());
    EXPECT_EQ(ackSpy.last->status, services::CanAckStatus::invalidState);
    EXPECT_FALSE(categoryErrorSent);
}

TEST_F(FocMotorCanBridgeTest, OnSetSetpoint_Torque_ResolvesTheCurrentLimitToAMilliampere)
{
    ConstructFixtureInReady();
    ResetCaptures();

    DispatchSetpoint(can::focSetTorqueSetpointId, 14.9995f);
    ExpectAcknowledged(can::focSetTorqueSetpointId, services::CanAckStatus::success);

    ResetCaptures();
    DispatchSetpoint(can::focSetTorqueSetpointId, 15.0005f);
    ExpectAcknowledged(can::focSetTorqueSetpointId, services::CanAckStatus::invalidPayload);
}

TEST_F(FocMotorCanBridgeTest, OnSetSetpoint_Speed_ResolvesTheSpeedLimitFarBelowOneRadianPerSecond)
{
    ConstructFixtureInReady();
    GivenModeSelected(can::FocMotorMode::speed);
    AlignAfterBoot();
    ResetCaptures();

    DispatchSetpoint(can::focSetSpeedSetpointId, can::FocMotorCanBridge::maxSpeedSetpoint - 0.005f);
    ExpectAcknowledged(can::focSetSpeedSetpointId, services::CanAckStatus::success);

    ResetCaptures();
    DispatchSetpoint(can::focSetSpeedSetpointId, can::FocMotorCanBridge::maxSpeedSetpoint + 0.5f);
    ExpectAcknowledged(can::focSetSpeedSetpointId, services::CanAckStatus::invalidPayload);
}

TEST_F(FocMotorCanBridgeTest, OnSetSetpoint_Position_ResolvesTheTravelLimitBelowAnEncoderCount)
{
    ConstructFixtureInReady();
    GivenModeSelected(can::FocMotorMode::position);
    AlignAfterBoot();
    coordinator->Config().limits.positionMinimum = -0.5f;
    coordinator->Config().limits.positionMaximum = 0.5f;
    ResetCaptures();

    DispatchSetpoint(can::focSetPositionSetpointId, 0.4999f);
    ExpectAcknowledged(can::focSetPositionSetpointId, services::CanAckStatus::success);

    ResetCaptures();
    DispatchSetpoint(can::focSetPositionSetpointId, 0.5001f);
    ExpectAcknowledged(can::focSetPositionSetpointId, services::CanAckStatus::invalidPayload);
}

TEST_F(FocMotorCanBridgeTest, OnSetSetpoint_InIdle_RejectsWithInvalidState)
{
    ConstructFixture();
    GivenModeSelected(can::FocMotorMode::speed);
    ResetCaptures();

    DispatchSetpoint(can::focSetSpeedSetpointId, 3.25f);

    ExpectAcknowledged(can::focSetSpeedSetpointId, services::CanAckStatus::invalidState);
    EXPECT_FALSE(categoryErrorSent);
}

TEST_F(FocMotorCanBridgeTest, OnSetSetpoint_InAnotherMode_RejectsWithModeMismatch)
{
    ConstructFixtureInReady();
    GivenModeSelected(can::FocMotorMode::speed);
    AlignAfterBoot();
    ResetCaptures();

    DispatchSetpoint(can::focSetTorqueSetpointId, 1.0f);

    EXPECT_TRUE(categoryErrorSent);
    EXPECT_EQ(lastCategoryErrorOriginCmd, can::focSetTorqueSetpointId);
    EXPECT_EQ(lastCategoryError, can::FocMotorCategoryError::modeMismatch);
}

TEST_F(FocMotorCanBridgeTest, OnSetSetpoint_Torque_FeedsTheCommandTimeout)
{
    ConstructFixtureInReady();
    std::size_t accepted{ 0 };
    bridge->ObserveCommands([&accepted]()
        {
            ++accepted;
        });

    DispatchSetpoint(can::focSetTorqueSetpointId, 1.0f);
    DispatchSetpoint(can::focSetTorqueSetpointId, 1.0005f);

    EXPECT_EQ(2u, accepted);
}

TEST_F(FocMotorCanBridgeTest, OnSetSetpoint_TorqueInNewtonMetres_ConvertsWithTheCalibratedTorqueConstant)
{
    ConstructFixtureInReady();
    ResetCaptures();

    DispatchSetpoint(can::focSetTorqueSetpointNewtonMeterId, 0.62f);
    ExpectAcknowledged(can::focSetTorqueSetpointNewtonMeterId, services::CanAckStatus::success);

    ResetCaptures();
    DispatchSetpoint(can::focSetTorqueSetpointNewtonMeterId, -0.62f);
    ExpectAcknowledged(can::focSetTorqueSetpointNewtonMeterId, services::CanAckStatus::success);

    ResetCaptures();
    DispatchSetpoint(can::focSetTorqueSetpointNewtonMeterId, 0.64f);
    ExpectAcknowledged(can::focSetTorqueSetpointNewtonMeterId, services::CanAckStatus::invalidPayload);
}

TEST_F(FocMotorCanBridgeTest, OnSetSetpoint_TorqueInNewtonMetres_WithoutATorqueConstant_RejectsWithInvalidState)
{
    defaultFluxLinkage = foc::Weber{ 0.0f };
    ConstructFixtureInReady();
    ResetCaptures();

    DispatchSetpoint(can::focSetTorqueSetpointNewtonMeterId, 0.1f);

    ExpectAcknowledged(can::focSetTorqueSetpointNewtonMeterId, services::CanAckStatus::invalidState);
}

TEST_F(FocMotorCanBridgeTest, OnSetSetpoint_TorqueInNewtonMetres_WhenUncalibrated_RejectsWithInvalidState)
{
    ConstructFixture();
    ResetCaptures();

    DispatchSetpoint(can::focSetTorqueSetpointNewtonMeterId, 0.1f);

    ExpectAcknowledged(can::focSetTorqueSetpointNewtonMeterId, services::CanAckStatus::invalidState);
}

TEST_F(FocMotorCanBridgeTest, OnRequestTelemetry_BroadcastsTheStatusThenSpeedAndPositionAsFloats)
{
    ConstructFixtureInReady();
    positionTracker.Track(0.00123f);
    ResetCaptures();

    DispatchCommand(can::focRequestTelemetryId);

    ASSERT_TRUE(statusFrame.has_value());
    EXPECT_EQ(lastSentMsgType, can::focTelemetryMotionId);
    ASSERT_EQ(lastSentData.size(), 8u);
    EXPECT_EQ(std::bit_cast<float>(services::CanFrameCodec::ReadUInt32(lastSentData, 0)), 0.0f);
    EXPECT_EQ(std::bit_cast<float>(services::CanFrameCodec::ReadUInt32(lastSentData, 4)), 0.00123f);
    ExpectAcknowledged(can::focRequestTelemetryId, services::CanAckStatus::success);
}

TEST_F(FocMotorCanBridgeTest, OnRequestTelemetry_ReportsTheMultiTurnPosition)
{
    ConstructFixtureInReady();
    for (const float angle : { 0.0f, 2.0f, -2.0f, 0.5f })
        positionTracker.Track(angle);
    ResetCaptures();

    DispatchCommand(can::focRequestTelemetryId);

    EXPECT_NEAR(std::bit_cast<float>(services::CanFrameCodec::ReadUInt32(lastSentData, 4)), 2.0f * std::numbers::pi_v<float> + 0.5f, 1e-5f);
}

TEST_F(FocMotorCanBridgeTest, OnRequestTelemetry_InCalibrating_BroadcastsCalibratingStatus)
{
    ConstructFixture();
    ResetCaptures();

    EXPECT_CALL(electricalIdentMock, EstimateNumberOfPolePairs(_, _)).Times(AnyNumber());
    motorServer->HandleMessage(can::focRequestTelemetryId, SequenceOnlyPayload());
    ExecuteAllActions();

    EXPECT_TRUE(statusFrame.has_value());
}

TEST_F(FocMotorCanBridgeTest, OnSelectControlMode_AfterSuccessfulSelect_ReportsActiveMode)
{
    ConstructFixtureInReady();

    EXPECT_CALL(nvmMock, SaveConfig(_, _))
        .WillOnce(Invoke([](const services::ConfigData&, infra::Function<void(services::NvmStatus)> done)
            {
                done(services::NvmStatus::Ok);
            }));

    ResetCaptures();
    hal::Can::Message data;
    data.resize(2, 0);
    data[1] = static_cast<uint8_t>(can::FocMotorMode::speed);
    Dispatch(can::focSelectControlModeId, data);

    EXPECT_TRUE(selectResponseSent);
}

TEST_F(FocMotorCanBridgeTest, Constructor_EmitsTraceMessage)
{
    EXPECT_CALL(streamWriterMock, Insert(_, _)).Times(AtLeast(1));
    EXPECT_CALL(nvmMock, LoadCalibration(_, _))
        .WillRepeatedly(Invoke([](services::CalibrationData& out, infra::Function<void(services::NvmStatus)> onDone)
            {
                out = services::CalibrationData{};
                onDone(services::NvmStatus::InvalidData);
            }));

    services::ConfigData config{};
    coordinator.emplace(
        tracer,
        application::MotorHardware{ inverterMock, encoderMock, currentStream, foc::Volts{ 24.0f } },
        nvmMock,
        application::CalibrationServices{ electricalIdentMock, alignmentMock, std::ref(mechIdentMock), foc::Weber{ 0.007f } },
        faultNotifierMock,
        config,
        state_machine::ControlModeStateMachine::OuterLoopArgs{
            foc::Ampere{ 10.0f },
            hal::Hertz{ 1000 },
            lowPriorityInterruptMock });

    bridge.emplace(*motorServer, *coordinator, can::FocMotorCanBridge::Platform{ inverterMock, positionTracker, diagnostics, can::FocResetCause::watchdog, can::FocFirmwareIdentity{ 1, 6, 2, 5 } }, can::FocMotorCanBridge::Services{ electricalIdentMock, std::nullopt, std::nullopt, std::nullopt }, tracer);
    motorServer->SetAcknowledger(ackSpy);
    ExecuteAllActions();
}

TEST_F(FocMotorCanBridgeTest, OnStart_WithoutCalibration_SendsCalibrationFailedCategoryError)
{
    ConstructFixture();
    ResetCaptures();

    DispatchCommand(can::focStartId);

    const bool responseSent = categoryErrorSent || ackSpy.last.has_value();
    EXPECT_TRUE(responseSent);
}

TEST_F(FocMotorCanBridgeTest, QueryAlgorithms_ReportsTheActiveModeAndEveryLoopsAlgorithm)
{
    ConstructFixture();
    ResetCaptures();

    DispatchCommand(can::focQueryAlgorithmsId);

    EXPECT_EQ(lastSentMsgType, can::focAlgorithmsResponseId);
    EXPECT_EQ(lastSentData, Bytes({ 0x00, 0x00, 0x00, 0x00 }));
    ASSERT_TRUE(ackSpy.last.has_value());
    EXPECT_EQ(ackSpy.last->status, services::CanAckStatus::success);
}

TEST_F(FocMotorCanBridgeTest, SelectAlgorithm_InReady_SwitchesTheLoopStoresItAndReportsIt)
{
    ConstructFixtureInReady();
    ResetCaptures();

    ExpectConfigSaved();
    DispatchSelectAlgorithm(can::FocControlLoop::current, static_cast<uint8_t>(can::FocCurrentAlgorithm::decoupledPid));

    EXPECT_EQ(coordinator->Algorithms().ActiveCurrentAlgorithm(), foc::CurrentAlgorithm::decoupledPid);
    ASSERT_TRUE(savedConfig.has_value());
    EXPECT_EQ(savedConfig->currentAlgorithm, static_cast<uint8_t>(foc::CurrentAlgorithm::decoupledPid));
    EXPECT_EQ(lastSentMsgType, can::focAlgorithmsResponseId);
    EXPECT_EQ(lastSentData, Bytes({ 0x00, 0x01, 0x00, 0x00 }));
    ASSERT_TRUE(ackSpy.last.has_value());
    EXPECT_EQ(ackSpy.last->status, services::CanAckStatus::success);
}

TEST_F(FocMotorCanBridgeTest, SelectAlgorithm_NeedingAMotorModel_IsRefusedWithInvalidParametersBeforeIdentification)
{
    ConstructFixture();
    ResetCaptures();

    DispatchSelectAlgorithm(can::FocControlLoop::current, static_cast<uint8_t>(can::FocCurrentAlgorithm::deadbeat));

    EXPECT_TRUE(categoryErrorSent);
    EXPECT_EQ(lastCategoryErrorOriginCmd, can::focSelectAlgorithmId);
    EXPECT_EQ(lastCategoryError, can::FocMotorCategoryError::invalidParameters);
    EXPECT_EQ(coordinator->Algorithms().ActiveCurrentAlgorithm(), foc::CurrentAlgorithm::pid);
}

TEST_F(FocMotorCanBridgeTest, SelectAlgorithm_ForALoopTheModeDoesNotRun_IsAModeMismatch)
{
    ConstructFixture();
    ResetCaptures();

    DispatchSelectAlgorithm(can::FocControlLoop::position, static_cast<uint8_t>(can::FocPositionAlgorithm::cascadeP));

    EXPECT_TRUE(categoryErrorSent);
    EXPECT_EQ(lastCategoryError, can::FocMotorCategoryError::modeMismatch);
}

TEST_F(FocMotorCanBridgeTest, SelectAlgorithm_WhileEnabled_IsAnInvalidState)
{
    ConstructFixtureInReady();
    DispatchCommand(can::focStartId);
    ResetCaptures();

    DispatchSelectAlgorithm(can::FocControlLoop::current, static_cast<uint8_t>(can::FocCurrentAlgorithm::slidingMode));

    ASSERT_TRUE(ackSpy.last.has_value());
    EXPECT_EQ(ackSpy.last->status, services::CanAckStatus::invalidState);
    EXPECT_EQ(coordinator->Algorithms().ActiveCurrentAlgorithm(), foc::CurrentAlgorithm::pid);
}

TEST_F(FocMotorCanBridgeTest, QueryParameter_AnUntouchedBandwidth_ReportsTheDerivedValueAsAutomatic)
{
    ConstructFixture();
    ResetCaptures();

    DispatchQueryParameter(can::FocParameter::currentBandwidth);

    const auto answer = AnsweredParameter();
    EXPECT_TRUE(answer.automatic);
    EXPECT_NEAR(answer.value, 10000.0f / 15.0f * 2.0f * std::numbers::pi_v<float>, 0.01f);
    ASSERT_TRUE(ackSpy.last.has_value());
    EXPECT_EQ(ackSpy.last->status, services::CanAckStatus::success);
}

TEST_F(FocMotorCanBridgeTest, QueryParameter_ALoopTheModeDoesNotRun_ReportsItsStoredSetting)
{
    ConstructFixture();
    ResetCaptures();

    DispatchQueryParameter(can::FocParameter::speedBandwidth);
    const auto bandwidth = AnsweredParameter();
    EXPECT_TRUE(bandwidth.automatic);
    EXPECT_NEAR(bandwidth.value, 0.0f, 1e-9f);

    DispatchQueryParameter(can::FocParameter::speedObserverBandwidthRatio);
    ExpectAnswered(foc::SpeedLoopTunings{}.observerBandwidthRatio, false);
}

TEST_F(FocMotorCanBridgeTest, SetParameter_ALoopSetting_IsAppliedStoredAndAnswered)
{
    ConstructFixture();
    ResetCaptures();

    ExpectConfigSaved();
    DispatchSetParameter(can::FocParameter::currentBoundaryLayer, 0.8f);

    ASSERT_TRUE(savedConfig.has_value());
    EXPECT_NEAR(savedConfig->currentLoop.boundaryLayer, 0.8f, 1e-6f);
    ExpectAnswered(0.8f, false);
    ASSERT_TRUE(ackSpy.last.has_value());
    EXPECT_EQ(ackSpy.last->status, services::CanAckStatus::success);
}

TEST_F(FocMotorCanBridgeTest, SetParameter_ABandwidthSetToZero_ReturnsToAutomatic)
{
    ConstructFixture();
    ExpectConfigSaved();
    DispatchSetParameter(can::FocParameter::currentBandwidth, 5000.0f);
    ExpectAnswered(5000.0f, false);

    ResetCaptures();
    ExpectConfigSaved();
    DispatchSetParameter(can::FocParameter::currentBandwidth, 0.0f);

    ASSERT_TRUE(savedConfig.has_value());
    EXPECT_NEAR(savedConfig->currentLoop.bandwidth, 0.0f, 1e-9f);
    const auto answer = AnsweredParameter();
    EXPECT_TRUE(answer.automatic);
    EXPECT_NEAR(answer.value, 10000.0f / 15.0f * 2.0f * std::numbers::pi_v<float>, 0.01f);
}

TEST_F(FocMotorCanBridgeTest, SetParameter_ASwitchingGainReachingTheBoundaryLayer_IsRefusedAndNotStored)
{
    ConstructFixture();
    ResetCaptures();

    DispatchSetParameter(can::FocParameter::currentSwitchingGain, 0.5f);

    EXPECT_TRUE(categoryErrorSent);
    EXPECT_EQ(lastCategoryErrorOriginCmd, can::focSetParameterId);
    EXPECT_EQ(lastCategoryError, can::FocMotorCategoryError::invalidParameters);
    EXPECT_FALSE(savedConfig.has_value());
    EXPECT_NEAR(coordinator->Tunings().StoredCurrentTunings().switchingGain, foc::CurrentLoopTunings{}.switchingGain, 1e-6f);
}

TEST_F(FocMotorCanBridgeTest, SetParameter_ASpeedSettingInTorqueMode_IsAModeMismatch)
{
    ConstructFixture();
    ResetCaptures();

    DispatchSetParameter(can::FocParameter::speedObserverBandwidthRatio, 8.0f);

    EXPECT_TRUE(categoryErrorSent);
    EXPECT_EQ(lastCategoryError, can::FocMotorCategoryError::modeMismatch);
}

TEST_F(FocMotorCanBridgeTest, SetParameter_WhileEnabled_IsAnInvalidState)
{
    ConstructFixtureInReady();
    DispatchCommand(can::focStartId);
    ResetCaptures();

    DispatchSetParameter(can::FocParameter::currentBoundaryLayer, 0.8f);

    ASSERT_TRUE(ackSpy.last.has_value());
    EXPECT_EQ(ackSpy.last->status, services::CanAckStatus::invalidState);
}

TEST_F(FocMotorCanBridgeTest, SetParameter_ThatCannotBeStored_ReportsPersistenceFailed)
{
    ConstructFixture();
    ResetCaptures();

    ExpectConfigSaved(services::NvmStatus::WriteFailed);
    DispatchSetParameter(can::FocParameter::currentBoundaryLayer, 0.8f);

    EXPECT_TRUE(categoryErrorSent);
    EXPECT_EQ(lastCategoryError, can::FocMotorCategoryError::persistenceFailed);
}

TEST_F(FocMotorCanBridgeTest, SetParameter_AMotorParameter_IsWrittenToTheCalibrationRecord)
{
    ConstructFixtureInReady();
    ResetCaptures();

    ExpectCalibrationSaved();
    DispatchSetParameter(can::FocParameter::resistance, 0.36f);

    ASSERT_TRUE(savedCalibration.has_value());
    EXPECT_NEAR(savedCalibration->rPhase, 0.36f, 1e-6f);
    EXPECT_EQ(savedCalibration->stage, services::CalibrationStage::complete);
    ExpectAnswered(0.36f, false);
    EXPECT_NEAR(coordinator->Drive().CalibrationRecord().rPhase, 0.36f, 1e-6f);
}

TEST_F(FocMotorCanBridgeTest, SetParameter_TheCoulombFriction_IsWrittenToTheCalibrationRecordAndRead)
{
    ConstructFixtureInReady();
    ResetCaptures();

    ExpectCalibrationSaved();
    DispatchSetParameter(can::FocParameter::frictionCoulomb, 0.004f);

    ASSERT_TRUE(savedCalibration.has_value());
    EXPECT_NEAR(savedCalibration->frictionCoulomb, 0.004f, 1e-9f);
    ExpectAnswered(0.004f, false);
    EXPECT_NEAR(coordinator->Drive().CalibrationRecord().frictionCoulomb, 0.004f, 1e-9f);

    ResetCaptures();
    DispatchQueryParameter(can::FocParameter::frictionCoulomb);
    ExpectAnswered(0.004f, false);
}

TEST_F(FocMotorCanBridgeTest, SetParameter_TheCoulombFrictionWhileEnabled_IsAnInvalidState)
{
    ConstructFixtureInReady();
    DispatchCommand(can::focStartId);
    ResetCaptures();

    DispatchSetParameter(can::FocParameter::frictionCoulomb, 0.004f);

    ASSERT_TRUE(ackSpy.last.has_value());
    EXPECT_EQ(ackSpy.last->status, services::CanAckStatus::invalidState);
    EXPECT_EQ(coordinator->Drive().CalibrationRecord().frictionCoulomb, 0.0f);
}

TEST_F(FocMotorCanBridgeTest, SetParameter_PolePairs_RequiresAnotherAlignmentBeforeStart)
{
    ConstructFixtureInReady();
    ResetCaptures();

    ExpectCalibrationSaved();
    DispatchSetParameter(can::FocParameter::polePairs, 7.0f);
    ExpectAnswered(7.0f, false);

    ResetCaptures();
    DispatchCommand(can::focStartId);

    ASSERT_TRUE(ackSpy.last.has_value());
    EXPECT_EQ(ackSpy.last->status, services::CanAckStatus::invalidState);
    EXPECT_TRUE(std::holds_alternative<state_machine::Ready>(coordinator->Drive().ActiveStateMachine().CurrentState()));
}

TEST_F(FocMotorCanBridgeTest, QueryParameter_AnUnsetFluxLinkage_ReportsThePlatformDefaultAsAutomatic)
{
    ConstructFixtureInReady();
    ResetCaptures();

    DispatchQueryParameter(can::FocParameter::fluxLinkage);

    ExpectAnswered(0.007f, true);
}

TEST_F(FocMotorCanBridgeTest, SetParameter_AStartupSetting_IsStoredForTheNextStart)
{
    ConstructFixture();
    ResetCaptures();

    ExpectConfigSaved();
    DispatchSetParameter(can::FocParameter::canBitrate, 500000.0f);

    ASSERT_TRUE(savedConfig.has_value());
    EXPECT_EQ(savedConfig->canBaudrate, 500000u);
    ExpectAnswered(500000.0f, false);
}

TEST_F(FocMotorCanBridgeTest, SetParameter_AStartupSettingThatCannotBeStored_IsTakenBack)
{
    ConstructFixture();
    ResetCaptures();

    ExpectConfigSaved(services::NvmStatus::WriteFailed);
    DispatchSetParameter(can::FocParameter::canNodeId, 9.0f);

    EXPECT_TRUE(categoryErrorSent);
    EXPECT_EQ(lastCategoryError, can::FocMotorCategoryError::persistenceFailed);
    EXPECT_EQ(coordinator->Config().canNodeId, 1u);
}

TEST_F(FocMotorCanBridgeTest, SetParameter_ASupervisionSetting_IsStoredAndInForce)
{
    ConstructFixture();
    ResetCaptures();

    ExpectConfigSaved();
    DispatchSetParameter(can::FocParameter::supervisionWindow, 2.5f);

    ASSERT_TRUE(savedConfig.has_value());
    EXPECT_NEAR(savedConfig->supervision.window, 2.5f, 1e-6f);
    EXPECT_NEAR(coordinator->Config().supervision.window, 2.5f, 1e-6f);
    ExpectAnswered(2.5f, false);
}

TEST_F(FocMotorCanBridgeTest, SetParameter_StallDetectionOff_IsAcceptedWhileTheDriveRuns)
{
    ConstructFixtureInReady();
    DispatchCommand(can::focStartId);
    ResetCaptures();

    ExpectConfigSaved();
    DispatchSetParameter(can::FocParameter::stallDetection, 0.0f);

    ASSERT_TRUE(savedConfig.has_value());
    EXPECT_EQ(savedConfig->stallDetection, uint8_t{ 0 });
    ExpectAnswered(0.0f, false);
}

TEST_F(FocMotorCanBridgeTest, SetParameter_PositionCircular_IsStoredAndAnswered)
{
    ConstructFixtureInReady();
    ResetCaptures();

    ExpectConfigSaved();
    DispatchSetParameter(can::FocParameter::positionCircular, 1.0f);

    ASSERT_TRUE(savedConfig.has_value());
    EXPECT_EQ(savedConfig->positionCircular, uint8_t{ 1 });
    EXPECT_EQ(coordinator->Config().positionCircular, uint8_t{ 1 });
    ExpectAnswered(1.0f, false);

    DispatchQueryParameter(can::FocParameter::positionCircular);
    ExpectAnswered(1.0f, false);
}

TEST_F(FocMotorCanBridgeTest, SetParameter_HomingRequired_IsStoredAndAnswered)
{
    ConstructFixtureInReady();
    ResetCaptures();

    ExpectConfigSaved();
    DispatchSetParameter(can::FocParameter::homingRequired, 1.0f);

    ASSERT_TRUE(savedConfig.has_value());
    EXPECT_EQ(savedConfig->homingRequired, uint8_t{ 1 });
    EXPECT_EQ(coordinator->Config().homingRequired, uint8_t{ 1 });
    ExpectAnswered(1.0f, false);

    DispatchQueryParameter(can::FocParameter::homingRequired);
    ExpectAnswered(1.0f, false);
}

TEST_F(FocMotorCanBridgeTest, SetParameter_HomingRequired_ThatIsNotAToggle_IsRejected)
{
    ConstructFixtureInReady();
    ResetCaptures();

    DispatchSetParameter(can::FocParameter::homingRequired, 2.0f);

    EXPECT_EQ(coordinator->Config().homingRequired, uint8_t{ 0 });
    EXPECT_FALSE(savedConfig.has_value());
}

TEST_F(FocMotorCanBridgeTest, QueryParameter_Homed_IsZeroBeforeTheDriveIsHomed)
{
    ConstructFixtureInReady();
    AlignAfterBoot();
    ResetCaptures();

    DispatchQueryParameter(can::FocParameter::homed);

    ExpectAnswered(0.0f, false);
}

TEST_F(FocMotorCanBridgeTest, Start_InPositionMode_WithRequiredHomingAfterAPlainAlignment_IsRefused)
{
    ConstructFixtureInReady();
    GivenModeSelected(can::FocMotorMode::position);
    AlignAfterBoot();
    ExpectConfigSaved();
    DispatchSetParameter(can::FocParameter::homingRequired, 1.0f);
    ResetCaptures();

    DispatchCommand(can::focStartId);

    ASSERT_TRUE(ackSpy.last.has_value());
    EXPECT_NE(ackSpy.last->status, services::CanAckStatus::success);
    EXPECT_FALSE(coordinator->Drive().ActiveStateMachine().HasPendingAsyncWork());
    EXPECT_TRUE(std::holds_alternative<state_machine::Ready>(coordinator->Drive().ActiveStateMachine().CurrentState()));
}

TEST_F(FocMotorCanBridgeTest, SetParameter_TheOverspeedLimit_IsStoredAndInForceWhileTheDriveRuns)
{
    ConstructFixtureInReady();
    DispatchCommand(can::focStartId);
    ResetCaptures();

    ExpectConfigSaved();
    DispatchSetParameter(can::FocParameter::overspeedLimit, 120.0f);

    ASSERT_TRUE(savedConfig.has_value());
    EXPECT_NEAR(savedConfig->limits.overspeedLimit, 120.0f, 1e-6f);
    ExpectAnswered(120.0f, false);
}

TEST_F(FocMotorCanBridgeTest, SetParameter_AnOverspeedLimitThatCannotBeStored_IsTakenBack)
{
    ConstructFixture();
    ResetCaptures();

    ExpectConfigSaved(services::NvmStatus::WriteFailed);
    DispatchSetParameter(can::FocParameter::overspeedLimit, 120.0f);

    EXPECT_TRUE(categoryErrorSent);
    EXPECT_EQ(lastCategoryError, can::FocMotorCategoryError::persistenceFailed);
    EXPECT_NEAR(coordinator->Config().limits.overspeedLimit, services::LimitSettings{}.overspeedLimit, 1e-6f);
}

TEST_F(FocMotorCanBridgeTest, SetParameter_ALimitThatCannotBeStored_IsNotLeftActive)
{
    ConstructFixture();
    ExpectConfigSaved();
    coordinator->Modes().Select(state_machine::ControlMode::position, [](state_machine::SelectResult) {});
    ASSERT_TRUE(coordinator->Commands().TrySetPosition(foc::Radians{ 2.0f }));

    ExpectConfigSaved(services::NvmStatus::WriteFailed);
    DispatchSetParameter(can::FocParameter::positionMaximum, 0.5f);

    EXPECT_EQ(lastCategoryError, can::FocMotorCategoryError::persistenceFailed);
    EXPECT_NEAR(coordinator->Drive().ActiveStateMachine().ObserveMotion().positionError.Value(), 2.0f, 1e-6f);
}

TEST_F(FocMotorCanBridgeTest, SetParameter_ASupervisionSettingThatCannotBeStored_IsTakenBack)
{
    ConstructFixture();
    ResetCaptures();

    ExpectConfigSaved(services::NvmStatus::WriteFailed);
    DispatchSetParameter(can::FocParameter::supervisionPositionError, 1.0f);

    EXPECT_TRUE(categoryErrorSent);
    EXPECT_EQ(lastCategoryError, can::FocMotorCategoryError::persistenceFailed);
    EXPECT_NEAR(coordinator->Config().supervision.positionError, services::SupervisionSettings{}.positionError, 1e-6f);
}

TEST_F(FocMotorCanBridgeTest, QueryParameter_ASupervisionSetting_AnswersTheStoredValue)
{
    ConstructFixture();
    ResetCaptures();

    DispatchQueryParameter(can::FocParameter::supervisionStillExcursion);

    ExpectAnswered(services::SupervisionSettings{}.stillExcursion, false);
}

TEST_F(FocMotorCanBridgeTest, SetParameter_WhileAnotherWriteIsOutstanding_IsBusy)
{
    ConstructFixture();
    ResetCaptures();

    infra::Function<void(services::NvmStatus)> pendingSave;
    EXPECT_CALL(nvmMock, SaveConfig(_, _))
        .WillOnce(Invoke([&pendingSave](const services::ConfigData&, infra::Function<void(services::NvmStatus)> done)
            {
                pendingSave = done;
            }));
    DispatchSetParameter(can::FocParameter::currentBoundaryLayer, 0.8f);
    DispatchSetParameter(can::FocParameter::currentSwitchingGain, 0.1f);

    EXPECT_TRUE(categoryErrorSent);
    EXPECT_EQ(lastCategoryErrorOriginCmd, can::focSetParameterId);
    EXPECT_EQ(lastCategoryError, can::FocMotorCategoryError::busy);

    pendingSave(services::NvmStatus::Ok);
    ExecuteAllActions();
}

TEST_F(FocMotorCanBridgeTest, AnEncoderResolutionWrite_KeepsAnAlgorithmSelectedBeforeIt)
{
    ConstructFixtureInReady();
    ExpectConfigSaved();
    DispatchSelectAlgorithm(can::FocControlLoop::current, static_cast<uint8_t>(can::FocCurrentAlgorithm::slidingMode));

    ExpectConfigSaved();
    DispatchSetParameter(can::FocParameter::encoderResolution, 8192.0f);

    ASSERT_TRUE(savedConfig.has_value());
    EXPECT_EQ(savedConfig->encoderResolution, 8192u);
    EXPECT_EQ(savedConfig->currentAlgorithm, static_cast<uint8_t>(foc::CurrentAlgorithm::slidingMode));
}

TEST_F(FocMotorCanBridgeTest, Calibrate_WhileEnabled_IsAnInvalidState)
{
    ConstructFixtureInReady();
    DispatchCommand(can::focStartId);
    ResetCaptures();

    DispatchCommand(can::focCalibrateId);

    ASSERT_TRUE(ackSpy.last.has_value());
    EXPECT_EQ(ackSpy.last->commandType, can::focCalibrateId);
    EXPECT_EQ(ackSpy.last->status, services::CanAckStatus::invalidState);
}

TEST_F(FocMotorCanBridgeTest, Calibrate_WhileARunIsInProgress_IsBusy)
{
    ConstructFixture();
    EXPECT_CALL(electricalIdentMock, EstimateNumberOfPolePairs(_, _));
    DispatchCommand(can::focCalibrateId);
    ResetCaptures();

    DispatchCommand(can::focCalibrateId);

    EXPECT_TRUE(categoryErrorSent);
    EXPECT_EQ(lastCategoryErrorOriginCmd, can::focCalibrateId);
    EXPECT_EQ(lastCategoryError, can::FocMotorCategoryError::busy);
    EXPECT_TRUE(std::holds_alternative<state_machine::Calibrating>(coordinator->Drive().ActiveStateMachine().CurrentState()));
}

TEST_F(FocMotorCanBridgeTest, Calibrate_ThatFails_ReportsCalibrationFailed)
{
    ConstructFixture();
    infra::Function<void(std::optional<std::size_t>)> polePairsDone;
    EXPECT_CALL(electricalIdentMock, EstimateNumberOfPolePairs(_, _))
        .WillOnce(Invoke([&polePairsDone](const auto&, const infra::Function<void(std::optional<std::size_t>)>& onDone)
            {
                polePairsDone = onDone;
            }));
    DispatchCommand(can::focCalibrateId);
    ResetCaptures();

    polePairsDone(std::nullopt);
    ExecuteAllActions();

    EXPECT_TRUE(categoryErrorSent);
    EXPECT_EQ(lastCategoryErrorOriginCmd, can::focCalibrateId);
    EXPECT_EQ(lastCategoryError, can::FocMotorCategoryError::calibrationFailed);
}

TEST_F(FocMotorCanBridgeTest, ClearCalibration_InReady_DropsTheRecordAndReturnsToIdle)
{
    ConstructFixtureInReady();
    ResetCaptures();
    EXPECT_CALL(nvmMock, InvalidateCalibration(_))
        .WillOnce(Invoke([](infra::Function<void(services::NvmStatus)> done)
            {
                done(services::NvmStatus::Ok);
            }));

    DispatchCommand(can::focClearCalibrationId);

    ASSERT_TRUE(ackSpy.last.has_value());
    EXPECT_EQ(ackSpy.last->commandType, can::focClearCalibrationId);
    EXPECT_EQ(ackSpy.last->status, services::CanAckStatus::success);
    EXPECT_TRUE(std::holds_alternative<state_machine::Idle>(coordinator->Drive().ActiveStateMachine().CurrentState()));
}

TEST_F(FocMotorCanBridgeTest, ClearCalibration_ThatCannotBeStored_ReportsPersistenceFailed)
{
    ConstructFixtureInReady();
    ResetCaptures();
    EXPECT_CALL(nvmMock, InvalidateCalibration(_))
        .WillOnce(Invoke([](infra::Function<void(services::NvmStatus)> done)
            {
                done(services::NvmStatus::WriteFailed);
            }));

    DispatchCommand(can::focClearCalibrationId);

    EXPECT_TRUE(categoryErrorSent);
    EXPECT_EQ(lastCategoryErrorOriginCmd, can::focClearCalibrationId);
    EXPECT_EQ(lastCategoryError, can::FocMotorCategoryError::persistenceFailed);
}

TEST_F(FocMotorCanBridgeTest, ClearCalibration_WhileEnabled_IsAnInvalidState)
{
    ConstructFixtureInReady();
    DispatchCommand(can::focStartId);
    ResetCaptures();

    DispatchCommand(can::focClearCalibrationId);

    ASSERT_TRUE(ackSpy.last.has_value());
    EXPECT_EQ(ackSpy.last->commandType, can::focClearCalibrationId);
    EXPECT_EQ(ackSpy.last->status, services::CanAckStatus::invalidState);
}

TEST_F(FocMotorCanBridgeTest, ClearDiagnostics_StartsTheLoopStatisticsAfresh)
{
    ConstructFixture();
    loopMetrics.Record(1200);
    loopMetrics.RecordReentry();
    ResetCaptures();

    DispatchCommand(can::focClearDiagnosticsId);

    ASSERT_TRUE(ackSpy.last.has_value());
    EXPECT_EQ(ackSpy.last->commandType, can::focClearDiagnosticsId);
    EXPECT_EQ(ackSpy.last->status, services::CanAckStatus::success);
    EXPECT_EQ(loopMetrics.Read().samples, 0u);
    EXPECT_EQ(loopMetrics.Read().reentries, 0u);
}

TEST_F(FocMotorCanBridgeTest, QueryParameter_LoopStatistics_ReportTheMeasuredCycles)
{
    ConstructFixture();
    loopMetrics.Configure(4500, 6000);
    loopMetrics.Record(1000);
    loopMetrics.Record(5000);
    loopMetrics.RecordReentry();
    ResetCaptures();

    DispatchQueryParameter(can::FocParameter::loopSamples);
    ExpectAnswered(2.0f, false);
    DispatchQueryParameter(can::FocParameter::loopBudgetCycles);
    ExpectAnswered(4500.0f, false);
    DispatchQueryParameter(can::FocParameter::loopMinimumCycles);
    ExpectAnswered(1000.0f, false);
    DispatchQueryParameter(can::FocParameter::loopAverageCycles);
    ExpectAnswered(static_cast<float>(loopMetrics.Read().average), false);
    DispatchQueryParameter(can::FocParameter::loopMaximumCycles);
    ExpectAnswered(5000.0f, false);
    DispatchQueryParameter(can::FocParameter::loopOverruns);
    ExpectAnswered(1.0f, false);
    DispatchQueryParameter(can::FocParameter::loopDeadlineMisses);
    ExpectAnswered(0.0f, false);
    DispatchQueryParameter(can::FocParameter::loopReentries);
    ExpectAnswered(1.0f, false);
}

TEST_F(FocMotorCanBridgeTest, QueryParameter_ResetCause_ReportsTheCauseOfTheLastReset)
{
    ConstructFixture();
    ResetCaptures();

    DispatchQueryParameter(can::FocParameter::resetCause);

    ExpectAnswered(static_cast<float>(can::FocResetCause::watchdog), false);
}

TEST_F(FocMotorCanBridgeTest, QueryParameter_FirmwareIdentity_ReportsTheVersionAndTheBoardKind)
{
    ConstructFixture();
    ResetCaptures();

    DispatchQueryParameter(can::FocParameter::firmwareVersionMajor);
    ExpectAnswered(1.0f, false);
    DispatchQueryParameter(can::FocParameter::firmwareVersionMinor);
    ExpectAnswered(6.0f, false);
    DispatchQueryParameter(can::FocParameter::firmwareVersionPatch);
    ExpectAnswered(2.0f, false);
    DispatchQueryParameter(can::FocParameter::boardKind);
    ExpectAnswered(5.0f, false);
}

TEST_F(FocMotorCanBridgeTest, QueryParameter_CalibrationReadings_ReportTheStoredRecord)
{
    EXPECT_CALL(nvmMock, LoadCalibration(_, _))
        .Times(AnyNumber())
        .WillRepeatedly(Invoke([](services::CalibrationData& data, infra::Function<void(services::NvmStatus)> done)
            {
                data = services::CalibrationData{};
                data.polePairs = 4;
                data.rPhase = 0.5f;
                data.lD = 1.0f;
                data.currentOffsetA = 0.012f;
                data.currentOffsetB = -0.004f;
                data.currentOffsetC = 0.002f;
                data.coggingTorque.fill(100);
                data.coggingTorqueScale = 0.001f;
                data.stage = services::CalibrationStage::complete;
                done(services::NvmStatus::Ok);
            }));
    Construct();
    ResetCaptures();

    DispatchQueryParameter(can::FocParameter::currentOffsetA);
    ExpectAnswered(0.012f, false);
    DispatchQueryParameter(can::FocParameter::currentOffsetB);
    ExpectAnswered(-0.004f, false);
    DispatchQueryParameter(can::FocParameter::currentOffsetC);
    ExpectAnswered(0.002f, false);
    DispatchQueryParameter(can::FocParameter::coggingPeak);
    ExpectAnswered(0.1f, false);
}

TEST_F(FocMotorCanBridgeTest, QueryParameter_OnlineEstimates_InTorqueMode_AreZero)
{
    ConstructFixtureInReady();
    ResetCaptures();

    DispatchQueryParameter(can::FocParameter::estimatedResistance);
    ExpectAnswered(0.0f, false);
    DispatchQueryParameter(can::FocParameter::estimatedViscousFriction);
    ExpectAnswered(0.0f, false);
}

TEST_F(FocMotorCanBridgeTest, QueryParameter_WindingTemperature_InTorqueMode_IsNotANumber)
{
    ConstructFixtureInReady();
    ResetCaptures();

    DispatchQueryParameter(can::FocParameter::windingTemperature);

    EXPECT_TRUE(std::isnan(AnsweredParameter().value));
}

TEST_F(FocMotorCanBridgeTest, QueryParameter_WindingTemperature_InSpeedMode_FollowsTheOnlineResistanceFromTheCalibrationTemperature)
{
    ConstructFixtureInReady();
    GivenModeSelected(can::FocMotorMode::speed);
    coordinator->Config().limits.calibrationTemperature = 40.0f;
    ResetCaptures();

    const auto estimates = coordinator->Drive().ActiveStateMachine().CurrentOnlineEstimates();
    ASSERT_TRUE(estimates.has_value());
    const auto calibrated = coordinator->Drive().CalibrationRecord().rPhase;
    ASSERT_GT(calibrated, 0.0f);

    DispatchQueryParameter(can::FocParameter::windingTemperature);
    ExpectAnswered(40.0f + (estimates->resistance.Value() / calibrated - 1.0f) / 0.00393f, false);
}

TEST_F(FocMotorCanBridgeTest, QueryParameter_WindingTemperature_WithoutACalibratedResistance_IsNotANumber)
{
    ConstructFixture();
    GivenModeSelected(can::FocMotorMode::speed);
    ResetCaptures();

    DispatchQueryParameter(can::FocParameter::windingTemperature);

    EXPECT_TRUE(std::isnan(AnsweredParameter().value));
}

TEST_F(FocMotorCanBridgeTest, QueryParameter_OnlineEstimates_ThatHaveNotSettled_AreZeroNotTheCalibrationRecord)
{
    ConstructFixtureInReady();
    GivenModeSelected(can::FocMotorMode::speed);
    ResetCaptures();
    ASSERT_GT(coordinator->Drive().ActiveStateMachine().CurrentOnlineEstimates()->resistance.Value(), 0.0f);

    for (const auto parameter : { can::FocParameter::estimatedResistance, can::FocParameter::estimatedInductance, can::FocParameter::estimatedInertia, can::FocParameter::estimatedViscousFriction })
    {
        DispatchQueryParameter(parameter);
        ExpectAnswered(0.0f, false);
    }
}

TEST_F(FocMotorCanBridgeTest, QueryParameter_OnlineEstimates_InSpeedMode_ReportTheEstimators)
{
    ConstructFixture();
    GivenModeSelected(can::FocMotorMode::speed);
    ResetCaptures();

    const auto estimates = coordinator->Drive().ActiveStateMachine().CurrentOnlineEstimates();
    ASSERT_TRUE(estimates.has_value());

    DispatchQueryParameter(can::FocParameter::estimatedResistance);
    ExpectAnswered(estimates->resistance.Value(), false);
    DispatchQueryParameter(can::FocParameter::estimatedInductance);
    ExpectAnswered(estimates->inductance.Value(), false);
    DispatchQueryParameter(can::FocParameter::estimatedInertia);
    ExpectAnswered(estimates->inertia.Value(), false);
    DispatchQueryParameter(can::FocParameter::estimatedViscousFriction);
    ExpectAnswered(estimates->viscousFriction.Value(), false);
}

TEST_F(FocMotorCanBridgeTest, ClearCalibration_WhileASettingIsBeingStored_IsBusy)
{
    ConstructFixture();
    infra::Function<void(services::NvmStatus)> pendingSave;
    EXPECT_CALL(nvmMock, SaveConfig(_, _))
        .WillOnce(Invoke([&pendingSave](const services::ConfigData&, infra::Function<void(services::NvmStatus)> done)
            {
                pendingSave = done;
            }));
    DispatchSetParameter(can::FocParameter::currentBoundaryLayer, 0.8f);
    ResetCaptures();

    DispatchCommand(can::focClearCalibrationId);

    EXPECT_TRUE(categoryErrorSent);
    EXPECT_EQ(lastCategoryErrorOriginCmd, can::focClearCalibrationId);
    EXPECT_EQ(lastCategoryError, can::FocMotorCategoryError::busy);

    pendingSave(services::NvmStatus::Ok);
    ExecuteAllActions();
}

TEST_F(FocMotorCanBridgeTest, QueryParameter_StagedVersion_ReportsThePackStagedForAnUpdate)
{
    bridgeHasFirmwareUpgrade = true;
    EXPECT_CALL(firmwareUpgradeMock, ReadStagedVersion(_)).WillRepeatedly([](const infra::Function<void(services::FirmwareVersion)>& onRead)
        {
            onRead(services::FirmwareVersion{ 2, 3, 4 });
        });
    ConstructFixture();
    ResetCaptures();

    DispatchQueryParameter(can::FocParameter::stagedVersionMajor);
    ExpectAnswered(2.0f, false);
    DispatchQueryParameter(can::FocParameter::stagedVersionMinor);
    ExpectAnswered(3.0f, false);
    DispatchQueryParameter(can::FocParameter::stagedVersionPatch);
    ExpectAnswered(4.0f, false);
}

TEST_F(FocMotorCanBridgeTest, QueryParameter_StagedVersion_IsAnsweredOnceTheStagedPackIsRead)
{
    bridgeHasFirmwareUpgrade = true;
    infra::Function<void(services::FirmwareVersion)> stagedVersionRead;
    EXPECT_CALL(firmwareUpgradeMock, ReadStagedVersion(_)).WillOnce([&stagedVersionRead](const infra::Function<void(services::FirmwareVersion)>& onRead)
        {
            stagedVersionRead = onRead;
        });
    ConstructFixture();
    ResetCaptures();

    DispatchQueryParameter(can::FocParameter::stagedVersionMinor);
    EXPECT_NE(lastSentMsgType, can::focParameterResponseId);

    stagedVersionRead(services::FirmwareVersion{ 2, 3, 4 });
    ExecuteAllActions();
    ExpectAnswered(3.0f, false);
}

TEST_F(FocMotorCanBridgeTest, QueryParameter_StagedVersionWhileTheStagedPackIsRead_ReturnsBusy)
{
    bridgeHasFirmwareUpgrade = true;
    infra::Function<void(services::FirmwareVersion)> stagedVersionRead;
    EXPECT_CALL(firmwareUpgradeMock, ReadStagedVersion(_))
        .WillOnce([&stagedVersionRead](const infra::Function<void(services::FirmwareVersion)>& onRead)
            {
                stagedVersionRead = onRead;
            })
        .WillOnce([](const infra::Function<void(services::FirmwareVersion)>& onRead)
            {
                onRead(services::FirmwareVersion{ 2, 3, 4 });
            });
    ConstructFixture();
    ResetCaptures();

    DispatchQueryParameter(can::FocParameter::stagedVersionMajor);
    DispatchQueryParameter(can::FocParameter::stagedVersionMinor);

    EXPECT_TRUE(categoryErrorSent);
    EXPECT_EQ(lastCategoryErrorOriginCmd, can::focQueryParameterId);
    EXPECT_EQ(lastCategoryError, can::FocMotorCategoryError::busy);
    EXPECT_EQ(parameterResponsesSent, 0u);
    EXPECT_EQ(ackSpy.count, 1u);
    ExpectAcknowledged(can::focQueryParameterId, services::CanAckStatus::categoryError);

    ResetCaptures();
    stagedVersionRead(services::FirmwareVersion{ 2, 3, 4 });
    ExecuteAllActions();
    ExpectAnswered(2.0f, false);
    EXPECT_EQ(parameterResponsesSent, 1u);
    EXPECT_FALSE(categoryErrorSent);
    EXPECT_EQ(ackSpy.count, 1u);
    ExpectAcknowledged(can::focQueryParameterId, services::CanAckStatus::success);

    ResetCaptures();
    DispatchQueryParameter(can::FocParameter::stagedVersionPatch);
    ExpectAnswered(4.0f, false);
    EXPECT_FALSE(categoryErrorSent);
}

TEST_F(FocMotorCanBridgeTest, QueryParameter_TargetReached_ReportsTheReportedFlag)
{
    ConstructFixture();
    bool reached{ true };
    bridge->ReportTargetReached([&reached]()
        {
            return reached;
        });
    ResetCaptures();

    DispatchQueryParameter(can::FocParameter::targetReached);
    ExpectAnswered(1.0f, false);

    reached = false;
    DispatchQueryParameter(can::FocParameter::targetReached);
    ExpectAnswered(0.0f, false);
}

TEST_F(FocMotorCanBridgeTest, QueryParameter_TargetReached_IsZeroWithoutAReport)
{
    ConstructFixture();
    ResetCaptures();

    DispatchQueryParameter(can::FocParameter::targetReached);
    ExpectAnswered(0.0f, false);
}

TEST_F(FocMotorCanBridgeTest, QueryParameter_StagedVersion_IsZeroOnABoardWithoutAnUpgradeService)
{
    ConstructFixture();
    ResetCaptures();

    DispatchQueryParameter(can::FocParameter::stagedVersionMajor);
    ExpectAnswered(0.0f, false);
}

TEST_F(FocMotorCanBridgeTest, SetParameter_AStartupSettingWhileAPackIsReceived_ReturnsBusy)
{
    bridgeHasFirmwareUpgrade = true;
    EXPECT_CALL(firmwareUpgradeMock, IsRunning()).WillRepeatedly(Return(true));
    ConstructFixture();
    ResetCaptures();

    DispatchSetParameter(can::FocParameter::encoderResolution, 8000.0f);

    EXPECT_TRUE(categoryErrorSent);
    EXPECT_EQ(lastCategoryError, can::FocMotorCategoryError::busy);
}

TEST_F(FocMotorCanBridgeTest, SetParameter_TheTelemetryRateWhileAPackIsReceived_ReturnsBusy)
{
    bridgeHasFirmwareUpgrade = true;
    EXPECT_CALL(firmwareUpgradeMock, IsRunning()).WillRepeatedly(Return(true));
    ConstructFixture();
    ResetCaptures();

    DispatchSetParameter(can::FocParameter::telemetryRate, 200.0f);

    EXPECT_TRUE(categoryErrorSent);
    EXPECT_EQ(lastCategoryError, can::FocMotorCategoryError::busy);
}

TEST_F(FocMotorCanBridgeTest, SetParameter_AStartupSettingWithNoPackBeingReceived_IsPersisted)
{
    bridgeHasFirmwareUpgrade = true;
    EXPECT_CALL(firmwareUpgradeMock, IsRunning()).WillRepeatedly(Return(false));
    ConstructFixture();
    ExpectConfigSaved();
    ResetCaptures();

    DispatchSetParameter(can::FocParameter::encoderResolution, 8000.0f);

    EXPECT_FALSE(categoryErrorSent);
}

TEST_F(FocMotorCanBridgeTest, OnEmergencyStop_EndsAFirmwareDownload)
{
    bridgeHasFirmwareUpgrade = true;
    ConstructFixture();
    ResetCaptures();

    EXPECT_CALL(firmwareUpgradeMock, CancelDownload());
    DispatchCommand(can::focEmergencyStopId);

    ASSERT_TRUE(ackSpy.last.has_value());
    EXPECT_EQ(ackSpy.last->status, services::CanAckStatus::success);
}

TEST_F(FocMotorCanBridgeTest, FirmwareUpgradeInterlock_HoldsTheDriveUntilReleased)
{
    ConstructFixtureInReady();
    can::FirmwareUpgradeInterlock interlock{ *coordinator };
    EXPECT_TRUE(interlock.IsStoppedAndIdle());

    interlock.Hold();
    EXPECT_FALSE(interlock.IsStoppedAndIdle());
    ResetCaptures();
    DispatchCommand(can::focStartId);
    ASSERT_TRUE(ackSpy.last.has_value());
    EXPECT_NE(ackSpy.last->status, services::CanAckStatus::success);

    interlock.Release();
    EXPECT_TRUE(interlock.IsStoppedAndIdle());
    ResetCaptures();
    DispatchCommand(can::focStartId);
    ASSERT_TRUE(ackSpy.last.has_value());
    EXPECT_EQ(ackSpy.last->status, services::CanAckStatus::success);
}

TEST_F(FocMotorCanBridgeTest, QueryFaultHistory_AnswersTheRecordOfThatAgeInWireUnits)
{
    bridgeHasFaultHistory = true;
    ConstructFixture();
    ExpectLoaded();
    EXPECT_CALL(faultLogMock, OfAge(1)).WillOnce(Return(services::FaultRecord{ static_cast<uint8_t>(can::FocFaultCode::stall), static_cast<uint8_t>(can::FocMotorMode::position), 7, 2500, 4123, -250 }));

    std::optional<can::FocFaultRecord> answer;
    bridge->OnQueryFaultHistory(1, [&answer](const can::FocFaultRecord& record)
        {
            answer = record;
        });

    ASSERT_TRUE(answer.has_value());
    EXPECT_EQ(1, answer->age);
    EXPECT_EQ(can::FocFaultCode::stall, answer->code);
    EXPECT_EQ(can::FocMotorMode::position, answer->mode);
    EXPECT_EQ(2500u, answer->uptimeMs);
    EXPECT_EQ(7, answer->powerUp);
    EXPECT_NEAR(41.23f, answer->busVoltage.Value(), 1e-4f);
    EXPECT_NEAR(-2.5f, answer->peakCurrent.Value(), 1e-4f);
}

TEST_F(FocMotorCanBridgeTest, QueryFaultHistory_BeforeTheHistoryIsLoaded_AnswersOnceItIs)
{
    bridgeHasFaultHistory = true;
    ConstructFixture();
    services::FaultLog::LoadedAction loaded;
    EXPECT_CALL(faultLogMock, WhenLoaded(_)).WillOnce(SaveArg<0>(&loaded));

    std::optional<can::FocFaultRecord> answer;
    bridge->OnQueryFaultHistory(0, [&answer](const can::FocFaultRecord& record)
        {
            answer = record;
        });
    EXPECT_FALSE(answer.has_value());

    EXPECT_CALL(faultLogMock, OfAge(0)).WillOnce(Return(services::FaultRecord{ static_cast<uint8_t>(can::FocFaultCode::stall), static_cast<uint8_t>(can::FocMotorMode::torque), 3, 10, 4000, 100 }));
    loaded();

    ASSERT_TRUE(answer.has_value());
    EXPECT_EQ(can::FocFaultCode::stall, answer->code);
    EXPECT_EQ(3, answer->powerUp);
}

TEST_F(FocMotorCanBridgeTest, ClearFaultHistory_BeforeTheHistoryIsLoaded_ClearsOnceItIs)
{
    bridgeHasFaultHistory = true;
    ConstructFixture();
    services::FaultLog::LoadedAction loaded;
    EXPECT_CALL(faultLogMock, WhenLoaded(_)).WillOnce(SaveArg<0>(&loaded));

    std::optional<bool> stored;
    bridge->OnClearFaultHistory([&stored](bool result)
        {
            stored = result;
        });

    EXPECT_CALL(faultLogMock, Clear(_)).WillOnce(InvokeArgument<0>(true));
    loaded();

    EXPECT_EQ(true, stored);
}

TEST_F(FocMotorCanBridgeTest, QueryFaultHistory_PastTheRecordsHeld_AnswersNoFault)
{
    bridgeHasFaultHistory = true;
    ConstructFixture();
    ExpectLoaded();
    EXPECT_CALL(faultLogMock, OfAge(5)).WillOnce(Return(std::nullopt));

    std::optional<can::FocFaultRecord> answer;
    bridge->OnQueryFaultHistory(5, [&answer](const can::FocFaultRecord& record)
        {
            answer = record;
        });

    ASSERT_TRUE(answer.has_value());
    EXPECT_EQ(5, answer->age);
    EXPECT_EQ(can::FocFaultCode::none, answer->code);
    EXPECT_EQ(0u, answer->uptimeMs);
    EXPECT_EQ(0, answer->powerUp);
}

TEST_F(FocMotorCanBridgeTest, QueryFaultHistory_WithoutAHistory_AnswersNoFault)
{
    ConstructFixture();

    std::optional<can::FocFaultRecord> answer;
    bridge->OnQueryFaultHistory(0, [&answer](const can::FocFaultRecord& record)
        {
            answer = record;
        });

    ASSERT_TRUE(answer.has_value());
    EXPECT_EQ(can::FocFaultCode::none, answer->code);
}

TEST_F(FocMotorCanBridgeTest, ClearFaultHistory_AnswersOnceTheHistoryIsStored)
{
    bridgeHasFaultHistory = true;
    ConstructFixture();
    infra::Function<void(bool)> storeDone;
    ExpectLoaded();
    EXPECT_CALL(faultLogMock, Clear(_)).WillOnce(SaveArg<0>(&storeDone));

    std::optional<bool> stored;
    bridge->OnClearFaultHistory([&stored](bool result)
        {
            stored = result;
        });
    EXPECT_FALSE(stored.has_value());

    storeDone(false);
    EXPECT_EQ(false, stored);
}

TEST_F(FocMotorCanBridgeTest, QueryParameter_ModelInUse_InSpeedMode_IsTheCalibrationRecordUntilARecalibration)
{
    ConstructFixtureInReady();
    GivenModeSelected(can::FocMotorMode::speed);
    ResetCaptures();
    const auto& record = coordinator->Drive().CalibrationRecord();

    DispatchQueryParameter(can::FocParameter::modelResistance);
    ExpectAnswered(record.rPhase, false);
    DispatchQueryParameter(can::FocParameter::modelInductance);
    ExpectAnswered(record.lD, false);
    DispatchQueryParameter(can::FocParameter::modelInertia);
    ExpectAnswered(record.inertia, false);
    DispatchQueryParameter(can::FocParameter::modelViscousFriction);
    ExpectAnswered(record.frictionViscous, false);
    DispatchQueryParameter(can::FocParameter::recalibrationsApplied);
    ExpectAnswered(0.0f, false);
    DispatchQueryParameter(can::FocParameter::recalibrationsRejected);
    ExpectAnswered(0.0f, false);
    DispatchQueryParameter(can::FocParameter::recalibrationsStored);
    ExpectAnswered(0.0f, false);
}

TEST_F(FocMotorCanBridgeTest, QueryParameter_ModelInUse_InTorqueMode_IsZero)
{
    ConstructFixtureInReady();
    ResetCaptures();

    DispatchQueryParameter(can::FocParameter::modelInertia);
    ExpectAnswered(0.0f, false);
}

TEST_F(FocMotorCanBridgeTest, Recalibrate_InTorqueMode_IsAModeMismatch)
{
    ConstructFixtureInReady();
    ResetCaptures();

    DispatchCommand(can::focRecalibrateId);

    EXPECT_TRUE(categoryErrorSent);
    EXPECT_EQ(can::focRecalibrateId, lastCategoryErrorOriginCmd);
    EXPECT_EQ(can::FocMotorCategoryError::modeMismatch, lastCategoryError);
}

TEST_F(FocMotorCanBridgeTest, Recalibrate_WithTheModeOff_IsRefusedAsInvalidState)
{
    ConstructFixtureInReady();
    GivenModeSelected(can::FocMotorMode::speed);
    ResetCaptures();

    DispatchCommand(can::focRecalibrateId);

    ASSERT_TRUE(ackSpy.last.has_value());
    EXPECT_EQ(can::focRecalibrateId, ackSpy.last->commandType);
    EXPECT_EQ(services::CanAckStatus::invalidState, ackSpy.last->status);
}

TEST_F(FocMotorCanBridgeTest, Recalibrate_OnCommandWhileStopped_IsAccepted)
{
    ConstructFixtureInReady();
    GivenModeSelected(can::FocMotorMode::speed);
    coordinator->Config().recalibrationMode = static_cast<uint8_t>(services::RecalibrationMode::onCommand);
    ResetCaptures();

    DispatchCommand(can::focRecalibrateId);

    ASSERT_TRUE(ackSpy.last.has_value());
    EXPECT_EQ(services::CanAckStatus::success, ackSpy.last->status);
}

TEST_F(FocMotorCanBridgeTest, ResetModel_WhileStopped_IsAcknowledgedOnceTheEmptyModelIsStored)
{
    ConstructFixtureInReady();
    ResetCaptures();
    EXPECT_CALL(nvmMock, SaveLearnedModel(services::LearnedModelData{}, _)).WillOnce(Invoke([](const services::LearnedModelData&, const infra::Function<void(services::NvmStatus)>& onDone)
        {
            onDone(services::NvmStatus::Ok);
        }));

    DispatchCommand(can::focResetModelId);

    ASSERT_TRUE(ackSpy.last.has_value());
    EXPECT_EQ(can::focResetModelId, ackSpy.last->commandType);
    EXPECT_EQ(services::CanAckStatus::success, ackSpy.last->status);
    DispatchQueryParameter(can::FocParameter::recalibrationsStored);
    ExpectAnswered(1.0f, false);
}

TEST_F(FocMotorCanBridgeTest, ResetModel_WhileRunning_IsRefusedAsInvalidState)
{
    ConstructFixtureInReady();
    DispatchCommand(can::focStartId);
    ResetCaptures();

    DispatchCommand(can::focResetModelId);

    ASSERT_TRUE(ackSpy.last.has_value());
    EXPECT_EQ(can::focResetModelId, ackSpy.last->commandType);
    EXPECT_EQ(services::CanAckStatus::invalidState, ackSpy.last->status);
}

TEST_F(FocMotorCanBridgeTest, ResetModel_ThatIsNotStored_IsAPersistenceFailure)
{
    ConstructFixtureInReady();
    ResetCaptures();
    EXPECT_CALL(nvmMock, SaveLearnedModel(_, _)).WillOnce(Invoke([](const services::LearnedModelData&, const infra::Function<void(services::NvmStatus)>& onDone)
        {
            onDone(services::NvmStatus::WriteFailed);
        }));

    DispatchCommand(can::focResetModelId);

    EXPECT_TRUE(categoryErrorSent);
    EXPECT_EQ(can::focResetModelId, lastCategoryErrorOriginCmd);
    EXPECT_EQ(can::FocMotorCategoryError::persistenceFailed, lastCategoryError);
}

TEST_F(FocMotorCanBridgeTest, SetParameter_EnableInputOff_IsStoredAndPutIntoForce)
{
    ConstructFixtureInReady();
    bridge->ServeInterlock(interlockMock);
    DispatchQueryParameter(can::FocParameter::enableInput);
    ExpectAnswered(1.0f, false);

    ExpectConfigSaved();
    EXPECT_CALL(interlockMock, Use(drivers::InterlockUse{ false, false }));
    DispatchSetParameter(can::FocParameter::enableInput, 0.0f);

    ASSERT_TRUE(savedConfig.has_value());
    EXPECT_EQ(savedConfig->enableInputUnused, uint8_t{ 1 });
    ExpectAnswered(0.0f, false);
}

TEST_F(FocMotorCanBridgeTest, SetParameter_ExternalFaultInputOn_IsStoredAndPutIntoForce)
{
    ConstructFixtureInReady();
    bridge->ServeInterlock(interlockMock);

    ExpectConfigSaved();
    EXPECT_CALL(interlockMock, Use(drivers::InterlockUse{ true, true }));
    DispatchSetParameter(can::FocParameter::externalFaultInput, 1.0f);

    EXPECT_EQ(savedConfig->externalFaultInputUsed, uint8_t{ 1 });
    ExpectAnswered(1.0f, false);
}

TEST_F(FocMotorCanBridgeTest, SetParameter_EnableInputWhileTheDriveRuns_IsRefusedAndKeepsTheInputInUse)
{
    ConstructFixtureInReady();
    bridge->ServeInterlock(interlockMock);
    DispatchCommand(can::focStartId);
    ResetCaptures();

    DispatchSetParameter(can::FocParameter::enableInput, 0.0f);

    ExpectAcknowledged(can::focSetParameterId, services::CanAckStatus::invalidState);
    EXPECT_EQ(coordinator->Config().enableInputUnused, uint8_t{ 0 });
    EXPECT_FALSE(savedConfig.has_value());
}

TEST_F(FocMotorCanBridgeTest, SetParameter_EnableInputThatCannotBeStored_KeepsTheInputInUse)
{
    ConstructFixtureInReady();
    bridge->ServeInterlock(interlockMock);

    ExpectConfigSaved(services::NvmStatus::HardwareFault);
    EXPECT_CALL(interlockMock, Use(drivers::InterlockUse{ true, false }));
    DispatchSetParameter(can::FocParameter::enableInput, 0.0f);

    EXPECT_EQ(coordinator->Config().enableInputUnused, uint8_t{ 0 });
    EXPECT_EQ(lastCategoryError, can::FocMotorCategoryError::persistenceFailed);
}

TEST_F(FocMotorCanBridgeTest, a_board_without_interlock_inputs_refuses_to_use_one_and_answers_zero)
{
    ConstructFixtureInReady();

    DispatchSetParameter(can::FocParameter::enableInput, 1.0f);
    EXPECT_EQ(lastCategoryError, can::FocMotorCategoryError::invalidParameters);
    EXPECT_FALSE(savedConfig.has_value());

    for (auto parameter : { can::FocParameter::enableInput, can::FocParameter::externalFaultInput, can::FocParameter::enableInputState, can::FocParameter::externalFaultInputState })
    {
        DispatchQueryParameter(parameter);
        ExpectAnswered(0.0f, false);
    }
}

TEST_F(FocMotorCanBridgeTest, QueryParameter_InterlockStates_AnswerTheInputs)
{
    ConstructFixtureInReady();
    bridge->ServeInterlock(interlockMock);
    EXPECT_CALL(interlockMock, EnableInput()).WillOnce(Return(drivers::InterlockInputState::low));
    EXPECT_CALL(interlockMock, ExternalFaultInput()).WillOnce(Return(drivers::InterlockInputState::high));

    DispatchQueryParameter(can::FocParameter::enableInputState);
    ExpectAnswered(1.0f, false);
    DispatchQueryParameter(can::FocParameter::externalFaultInputState);
    ExpectAnswered(2.0f, false);
}

TEST_F(FocMotorCanBridgeTest, BroadcastFault_ExternalFault_CarriesCodeFourteen)
{
    ConstructFixtureInReady();

    bridge->BroadcastFault(state_machine::FaultCode::externalFault);

    ASSERT_GE(lastSentData.size(), 2u);
    EXPECT_EQ(lastSentData[1], uint8_t{ 14 });
}

TEST_F(FocMotorCanBridgeTest, SetParameter_EnableInputWhileAsynchronousWorkIsPending_IsRefusedAsBusy)
{
    ConstructFixtureInReady();
    bridge->ServeInterlock(interlockMock);
    coordinator->HoldAsyncWork();

    DispatchSetParameter(can::FocParameter::enableInput, 0.0f);

    EXPECT_EQ(lastCategoryError, can::FocMotorCategoryError::busy);
    EXPECT_TRUE(categoryErrorSent);
    EXPECT_EQ(coordinator->Config().enableInputUnused, uint8_t{ 0 });
    coordinator->ReleaseAsyncWork();
}
