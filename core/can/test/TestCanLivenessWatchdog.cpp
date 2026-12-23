#include "can-lite/core/test/CanMock.hpp"
#include "can-lite/server/CanProtocolServer.hpp"
#include "core/can/CanLivenessWatchdog.hpp"
#include "core/foc/interfaces/test_doubles/ExecutionMock.hpp"
#include "core/platform_abstraction/interfaces/test_doubles/DriversMock.hpp"
#include "core/services/alignment/test_doubles/MotorAlignmentMock.hpp"
#include "core/services/current_offsets/test_doubles/PhaseCurrentOffsetsMock.hpp"
#include "core/services/electrical_system_ident/test_doubles/ElectricalParametersIdentificationMock.hpp"
#include "core/services/mechanical_system_ident/test_doubles/MechanicalParametersIdentificationMock.hpp"
#include "core/services/non_volatile_memory/test_doubles/NonVolatileMemoryMock.hpp"
#include "core/services/standstill/test_doubles/RotorStandstillMock.hpp"
#include "core/state_machine/ControlModeStateMachine.hpp"
#include "core/state_machine/test_doubles/FaultNotifierMock.hpp"
#include "infra/stream/test/StreamMock.hpp"
#include "infra/timer/test_helper/ClockFixture.hpp"
#include "services/tracer/Tracer.hpp"
#include <gtest/gtest.h>
#include <optional>

namespace
{
    using namespace testing;

    class CanLivenessWatchdogTest
        : public ::testing::Test
        , public infra::ClockFixture
    {
    public:
        StrictMock<infra::StreamWriterMock> streamWriterMock;
        infra::TextOutputStream::WithErrorPolicy stream{ streamWriterMock };
        services::TracerToStream tracer{ stream };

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

        StrictMock<drivers::ThreePhaseInverterMock> inverterMock;
        StrictMock<drivers::EncoderMock> encoderMock;
        foc::CurrentStream currentStream;
        StrictMock<foc::LowPriorityInterruptMock> lowPriorityInterruptMock;
        StrictMock<services::NonVolatileMemoryMock> nvmMock;
        StrictMock<services::ElectricalParametersIdentificationMock> electricalIdentMock;
        StrictMock<services::MotorAlignmentMock> alignmentMock;
        StrictMock<services::MechanicalParametersIdentificationMock> mechIdentMock;
        StrictMock<services::PhaseCurrentOffsetsMock> offsetsMock;
        StrictMock<services::RotorStandstillMock> standstillMock;
        StrictMock<state_machine::FaultNotifierMock> faultNotifierMock;
        infra::Execute setupTeardownExpectations{ [this]()
            {
                EXPECT_CALL(electricalIdentMock, Abort()).Times(AnyNumber());
                EXPECT_CALL(alignmentMock, Abort()).Times(AnyNumber());
                EXPECT_CALL(mechIdentMock, Abort()).Times(AnyNumber());
                EXPECT_CALL(electricalIdentMock, IsRunning()).WillRepeatedly(Return(false));
                EXPECT_CALL(mechIdentMock, IsRunning()).WillRepeatedly(Return(false));
                EXPECT_CALL(faultNotifierMock, Unregister()).Times(AnyNumber());
            } };
        StrictMock<hal::CanMock> canMock;

        infra::Execute setupHardwareExpectations{ [this]()
            {
                EXPECT_CALL(inverterMock, BaseFrequency()).Times(AnyNumber()).WillRepeatedly(Return(hal::Hertz{ 10000 }));
                EXPECT_CALL(inverterMock, PhaseCurrentsReady(_, _)).Times(AnyNumber());
                EXPECT_CALL(inverterMock, Stop()).Times(AnyNumber());
                EXPECT_CALL(inverterMock, Start()).Times(AnyNumber());
                EXPECT_CALL(lowPriorityInterruptMock, Register(_)).Times(AnyNumber());
                EXPECT_CALL(lowPriorityInterruptMock, Unregister()).Times(AnyNumber());
                EXPECT_CALL(canMock, SendData(_, _, _)).Times(AnyNumber());
                EXPECT_CALL(canMock, ReceiveData(_)).Times(AnyNumber());
                EXPECT_CALL(faultNotifierMock, Register(_, _)).Times(AnyNumber());
                EXPECT_CALL(nvmMock, LoadCalibration(_, _))
                    .Times(AnyNumber())
                    .WillRepeatedly(Invoke([](services::CalibrationData& data, infra::Function<void(services::NvmStatus)> done)
                        {
                            data = services::CalibrationData{};
                            data.polePairs = 4;
                            data.rPhase = 0.5f;
                            data.lD = 1.0f;
                            data.stage = services::CalibrationStage::complete;
                            done(services::NvmStatus::Ok);
                        }));
                EXPECT_CALL(nvmMock, SaveCalibration(_, _))
                    .Times(AnyNumber())
                    .WillRepeatedly(Invoke([](const services::CalibrationData&,
                                               const infra::Function<void(services::NvmStatus)>& done)
                        {
                            done(services::NvmStatus::Ok);
                        }));
            } };

        std::optional<services::CanProtocolServer> server;
        std::optional<state_machine::ControlModeStateMachine> controlMode;
        std::optional<can::CanLivenessWatchdog> watchdog;

        void Construct()
        {
            Construct(application::CalibrationServices{ electricalIdentMock, alignmentMock, std::ref(mechIdentMock), foc::Weber{ 0.007f } });
        }

        void Construct(const application::CalibrationServices& services)
        {
            services::ConfigData config{};
            config.defaultControlMode = 0;

            server.emplace(canMock, services::CanProtocolServer::Config{ .nodeId = 1 });
            controlMode.emplace(
                tracer,
                application::MotorHardware{ inverterMock, encoderMock, currentStream, foc::Volts{ 24.0f } },
                nvmMock,
                services,
                faultNotifierMock,
                config,
                state_machine::ControlModeStateMachine::OuterLoopArgs{
                    foc::Ampere{ 10.0f },
                    hal::Hertz{ 1000 },
                    lowPriorityInterruptMock });
            watchdog.emplace(*server, *controlMode, tracer);
            ExecuteAllActions();
        }

        void AlignAfterConstruct()
        {
            EXPECT_CALL(alignmentMock, ForceAlignment(_, _, _))
                .WillOnce(Invoke([](std::size_t, const auto&,
                                     const infra::Function<void(std::optional<foc::Radians>)>& cb)
                    {
                        cb(foc::Radians{ 0.0f });
                    }));
            controlMode->Drive().ActiveCommon().Commissioning().CmdReAlign([](state_machine::CommandResult) {});
        }

        bool IsEnabled() const
        {
            return std::holds_alternative<state_machine::Enabled>(controlMode->Drive().ActiveStateMachine().CurrentState());
        }
    };
}

TEST_F(CanLivenessWatchdogTest, LosingTheClientWhileStoppedLeavesTheStateMachineAlone)
{
    Construct();

    const auto before = controlMode->Drive().ActiveStateMachine().CurrentState().index();

    watchdog->Offline();

    EXPECT_EQ(controlMode->Drive().ActiveStateMachine().CurrentState().index(), before);
}

TEST_F(CanLivenessWatchdogTest, LosingTheClientWhileEnabledStopsTheDrive)
{
    Construct();
    AlignAfterConstruct();

    ASSERT_EQ(controlMode->Drive().ActiveStateMachine().CmdEnable(), state_machine::CommandResult::ok);
    ASSERT_TRUE(IsEnabled());

    watchdog->Offline();

    EXPECT_FALSE(IsEnabled());
}

TEST_F(CanLivenessWatchdogTest, LosingTheClientWhileStartPreparesAbandonsTheStart)
{
    infra::Function<void(bool)> atRest;
    EXPECT_CALL(offsetsMock, Apply(_)).Times(AnyNumber());
    EXPECT_CALL(offsetsMock, Abort()).Times(AnyNumber());
    EXPECT_CALL(offsetsMock, IsRunning()).WillRepeatedly(Return(false));
    EXPECT_CALL(standstillMock, Abort()).Times(AnyNumber());
    EXPECT_CALL(standstillMock, Await(_)).WillOnce(SaveArg<0>(&atRest));

    Construct(application::CalibrationServices{ .electricalIdent = electricalIdentMock, .motorAlignment = alignmentMock, .mechIdentOverride = mechIdentMock, .fluxLinkage = foc::Weber{ 0.007f }, .currentOffsets = offsetsMock, .standstill = standstillMock });
    AlignAfterConstruct();

    std::optional<state_machine::CommandResult> started;
    controlMode->Drive().ActiveStateMachine().CmdEnableAsync([&started](state_machine::CommandResult result)
        {
            started = result;
        });
    ASSERT_FALSE(started.has_value());

    watchdog->Offline();

    EXPECT_EQ(started, state_machine::CommandResult::rejected);

    atRest(true);
    EXPECT_FALSE(IsEnabled());
}

TEST_F(CanLivenessWatchdogTest, RegainingTheClientDoesNotDisturbTheStateMachine)
{
    Construct();
    AlignAfterConstruct();

    ASSERT_EQ(controlMode->Drive().ActiveStateMachine().CmdEnable(), state_machine::CommandResult::ok);

    watchdog->Online();

    EXPECT_TRUE(IsEnabled());
}

TEST_F(CanLivenessWatchdogTest, LosingTheClientDuringItsIdentificationStopsTheDrive)
{
    Construct();
    AlignAfterConstruct();

    ASSERT_EQ(controlMode->Drive().ActiveCommon().Commissioning().CmdReserveExternalCalibration(), state_machine::CommandResult::ok);

    watchdog->Offline();

    EXPECT_FALSE(std::holds_alternative<state_machine::Calibrating>(controlMode->Drive().ActiveStateMachine().CurrentState()));
}
