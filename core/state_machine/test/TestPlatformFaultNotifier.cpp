#include "can-lite/core/test/MonitoredCanMock.hpp"
#include "core/platform_abstraction/DecimatingThreePhaseInverter.hpp"
#include "core/platform_abstraction/test_doubles/InterlockInputsMock.hpp"
#include "core/platform_abstraction/test_doubles/PlatformFactoryMock.hpp"
#include "core/services/alignment/test_doubles/MotorAlignmentMock.hpp"
#include "core/services/electrical_system_ident/test_doubles/ElectricalParametersIdentificationMock.hpp"
#include "core/services/non_volatile_memory/test_doubles/NonVolatileMemoryMock.hpp"
#include "core/state_machine/PlatformFaultNotifier.hpp"
#include "core/state_machine/TorqueStateMachine.hpp"
#include "infra/stream/test/StreamMock.hpp"
#include "infra/timer/test_helper/ClockFixture.hpp"
#include "infra/util/WithSharedAccess.hpp"
#include "services/tracer/Tracer.hpp"
#include <gmock/gmock.h>

namespace
{
    using namespace testing;

    class TestPlatformFaultNotifier
        : public ::testing::Test
        , public infra::ClockFixture
    {
    public:
        void TearDown() override
        {
            ExecuteAllActions();
        }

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

        StrictMock<application::PlatformFactoryMock> platformFactory;
        application::DecimatingThreePhaseInverter inverter{ platformFactory };
        StrictMock<services::MonitoredCanMock> canBusMock;
        infra::Function<void(services::CanBusError)> storedCanErrorHandler;
        StrictMock<services::NonVolatileMemoryMock> nvmMock;
        application::NvmActivity nvmActivity;
        StrictMock<services::ElectricalParametersIdentificationMock> electricalIdentMock;
        StrictMock<services::MotorAlignmentMock> alignmentMock;
        infra::Execute setupTeardownExpectations{ [this]()
            {
                EXPECT_CALL(electricalIdentMock, Abort()).Times(AnyNumber());
                EXPECT_CALL(alignmentMock, Abort()).Times(AnyNumber());
                EXPECT_CALL(electricalIdentMock, IsRunning()).WillRepeatedly(Return(false));
            } };

        foc::CurrentStream currentStream;
        foc::Volts vdc{ 24.0f };

        infra::Execute setupPlatformExpectations{ [this]()
            {
                EXPECT_CALL(platformFactory, RegisterBoardProtection(_))
                    .WillOnce(Invoke([this](const infra::Function<void(application::PlatformFactory::BoardProtectionReason)>& handler)
                        {
                            platformFactory.StoreBoardProtectionHandler(handler);
                        }));
                EXPECT_CALL(platformFactory, CanBus()).Times(AnyNumber()).WillRepeatedly(ReturnRef(canBusMock));
                EXPECT_CALL(canBusMock, SetOnError(_))
                    .Times(AnyNumber())
                    .WillRepeatedly(SaveArg<0>(&storedCanErrorHandler));
                EXPECT_CALL(platformFactory, BaseFrequency()).Times(AnyNumber()).WillRepeatedly(Return(hal::Hertz{ 10000 }));
                EXPECT_CALL(platformFactory, PhaseCurrentsReady(_)).Times(AnyNumber());
                EXPECT_CALL(platformFactory, Stop()).Times(AnyNumber());
                EXPECT_CALL(platformFactory, Read()).Times(AnyNumber()).WillRepeatedly(Return(foc::Radians{ 0.0f }));
                EXPECT_CALL(platformFactory, Set(_)).Times(AnyNumber());
                EXPECT_CALL(platformFactory, SetZero()).Times(AnyNumber());
            } };

        infra::WithSharedAccess<state_machine::PlatformFaultNotifier> faultNotifier{ platformFactory };

        void GivenCalibrationInNvm()
        {
            services::CalibrationData data{};
            data.polePairs = 7;
            data.rPhase = 0.5f;
            data.lD = 1.0f;
            data.stage = services::CalibrationStage::complete;

            EXPECT_CALL(nvmMock, LoadCalibration(_, _))
                .WillOnce(Invoke([data](services::CalibrationData& out, infra::Function<void(services::NvmStatus)> onDone)
                    {
                        out = data;
                        onDone(services::NvmStatus::Ok);
                    }));
        }

        application::TorqueStateMachine CreateStateMachine()
        {
            return application::TorqueStateMachine{
                tracer,
                application::MotorHardware{ inverter, platformFactory, currentStream, vdc },
                nvmMock,
                application::CalibrationServices{ electricalIdentMock, alignmentMock },
                *faultNotifier,
                nvmActivity
            };
        }

        void AlignAfterBoot(application::TorqueStateMachine& sm)
        {
            EXPECT_CALL(alignmentMock, ForceAlignment(_, _, _))
                .WillOnce(Invoke([](std::size_t, const auto&,
                                     const infra::Function<void(std::optional<foc::Radians>)>& cb)
                    {
                        cb(foc::Radians{ 0.0f });
                    }));
            EXPECT_CALL(nvmMock, SaveCalibration(_, _))
                .WillOnce(Invoke([](const services::CalibrationData&,
                                     const infra::Function<void(services::NvmStatus)>& onDone)
                    {
                        onDone(services::NvmStatus::Ok);
                    }));
            sm.Commissioning().CmdReAlign([](state_machine::CommandResult) {});
        }
    };
}

TEST_F(TestPlatformFaultNotifier, board_protection_from_enabled_stops_inverter_and_enters_fault)
{
    GivenCalibrationInNvm();
    auto sm = CreateStateMachine();
    AlignAfterBoot(sm);

    EXPECT_CALL(platformFactory, Start()).Times(1);
    sm.CmdEnable();

    EXPECT_CALL(platformFactory, Stop()).Times(AtLeast(1));
    platformFactory.RaiseBoardProtection(application::PlatformFactory::BoardProtectionReason::overCurrent);
    ExecuteAllActions();

    ASSERT_TRUE(std::holds_alternative<state_machine::Fault>(sm.CurrentState()));
    EXPECT_EQ(std::get<state_machine::Fault>(sm.CurrentState()).code, state_machine::FaultCode::overcurrent);
    EXPECT_EQ(sm.LastFaultCode(), state_machine::FaultCode::overcurrent);
}

TEST_F(TestPlatformFaultNotifier, a_deferred_fault_is_dropped_once_the_handler_unregisters)
{
    bool immediate = false;
    bool deferred = false;

    faultNotifier->Register([&immediate](state_machine::FaultCode)
        {
            immediate = true;
        },
        [&deferred](state_machine::FaultCode)
        {
            deferred = true;
        });

    platformFactory.RaiseBoardProtection(application::PlatformFactory::BoardProtectionReason::overCurrent);

    EXPECT_TRUE(immediate);
    EXPECT_FALSE(deferred);

    faultNotifier->Unregister();
    ExecuteAllActions();

    EXPECT_FALSE(deferred);
}

TEST_F(TestPlatformFaultNotifier, a_fault_scheduled_before_the_state_machine_is_destroyed_is_dropped)
{
    GivenCalibrationInNvm();

    {
        auto sm = CreateStateMachine();
        AlignAfterBoot(sm);

        EXPECT_CALL(platformFactory, Start()).Times(1);
        sm.CmdEnable();

        EXPECT_CALL(platformFactory, Stop()).Times(AtLeast(1));
        platformFactory.RaiseBoardProtection(application::PlatformFactory::BoardProtectionReason::overCurrent);
    }

    ExecuteAllActions();
}

TEST_F(TestPlatformFaultNotifier, board_protection_cuts_the_bridge_in_the_interrupt_and_defers_the_transition)
{
    GivenCalibrationInNvm();
    auto sm = CreateStateMachine();
    AlignAfterBoot(sm);

    EXPECT_CALL(platformFactory, Start()).Times(1);
    sm.CmdEnable();

    EXPECT_CALL(platformFactory, Stop()).Times(AtLeast(1));
    platformFactory.RaiseBoardProtection(application::PlatformFactory::BoardProtectionReason::overCurrent);

    EXPECT_FALSE(std::holds_alternative<state_machine::Fault>(sm.CurrentState()));

    ExecuteAllActions();

    EXPECT_TRUE(std::holds_alternative<state_machine::Fault>(sm.CurrentState()));
}

TEST_F(TestPlatformFaultNotifier, a_fault_while_the_inverter_starts_leaves_the_drive_faulted_before_the_dispatcher_runs)
{
    GivenCalibrationInNvm();
    auto sm = CreateStateMachine();
    AlignAfterBoot(sm);

    EXPECT_CALL(platformFactory, Stop()).Times(AtLeast(1));
    EXPECT_CALL(platformFactory, Start())
        .WillOnce(Invoke([this]()
            {
                platformFactory.RaiseBoardProtection(application::PlatformFactory::BoardProtectionReason::overCurrent);
            }));

    EXPECT_EQ(sm.CmdEnable(), state_machine::CommandResult::abortedByFault);
    EXPECT_TRUE(std::holds_alternative<state_machine::Fault>(sm.CurrentState()));

    ExecuteAllActions();

    EXPECT_TRUE(std::holds_alternative<state_machine::Fault>(sm.CurrentState()));
    EXPECT_EQ(sm.LastFaultCode(), state_machine::FaultCode::overcurrent);
}

TEST_F(TestPlatformFaultNotifier, a_fault_while_the_phase_current_slot_is_taken_never_starts_the_inverter)
{
    GivenCalibrationInNvm();
    auto sm = CreateStateMachine();
    AlignAfterBoot(sm);

    bool enabling = false;

    EXPECT_CALL(platformFactory, Stop()).Times(AtLeast(1));
    EXPECT_CALL(platformFactory, PhaseCurrentsReady(_))
        .Times(AnyNumber())
        .WillRepeatedly(Invoke([this, &enabling](const infra::Function<void(foc::PhaseCurrents)>&)
            {
                if (!enabling)
                    return;

                enabling = false;
                platformFactory.RaiseBoardProtection(application::PlatformFactory::BoardProtectionReason::overCurrent);
            }));

    enabling = true;

    EXPECT_EQ(sm.CmdEnable(), state_machine::CommandResult::abortedByFault);
    EXPECT_TRUE(std::holds_alternative<state_machine::Fault>(sm.CurrentState()));

    ExecuteAllActions();

    EXPECT_TRUE(std::holds_alternative<state_machine::Fault>(sm.CurrentState()));
}

TEST_F(TestPlatformFaultNotifier, an_enable_is_refused_while_an_interrupt_fault_awaits_its_transition)
{
    GivenCalibrationInNvm();
    auto sm = CreateStateMachine();
    AlignAfterBoot(sm);

    EXPECT_CALL(platformFactory, Stop()).Times(AtLeast(1));
    platformFactory.RaiseBoardProtection(application::PlatformFactory::BoardProtectionReason::overCurrent);

    EXPECT_EQ(sm.CmdEnable(), state_machine::CommandResult::rejected);

    ExecuteAllActions();

    EXPECT_TRUE(std::holds_alternative<state_machine::Fault>(sm.CurrentState()));
}

TEST_F(TestPlatformFaultNotifier, a_calibrate_is_refused_while_an_interrupt_fault_awaits_its_transition)
{
    GivenCalibrationInNvm();
    auto sm = CreateStateMachine();
    AlignAfterBoot(sm);

    EXPECT_CALL(platformFactory, Stop()).Times(AtLeast(1));
    platformFactory.RaiseBoardProtection(application::PlatformFactory::BoardProtectionReason::overCurrent);

    auto result = state_machine::CommandResult::ok;
    sm.CmdCalibrate([&result](state_machine::CommandResult value)
        {
            result = value;
        });

    EXPECT_EQ(state_machine::CommandResult::rejected, result);
    EXPECT_FALSE(std::holds_alternative<state_machine::Calibrating>(sm.CurrentState()));

    ExecuteAllActions();

    EXPECT_TRUE(std::holds_alternative<state_machine::Fault>(sm.CurrentState()));
}

TEST_F(TestPlatformFaultNotifier, a_fault_clear_is_refused_while_a_further_fault_awaits_its_transition)
{
    GivenCalibrationInNvm();
    auto sm = CreateStateMachine();
    AlignAfterBoot(sm);

    EXPECT_CALL(platformFactory, Stop()).Times(AtLeast(1));
    platformFactory.RaiseBoardProtection(application::PlatformFactory::BoardProtectionReason::overCurrent);
    ExecuteAllActions();

    ASSERT_TRUE(std::holds_alternative<state_machine::Fault>(sm.CurrentState()));

    platformFactory.RaiseBoardProtection(application::PlatformFactory::BoardProtectionReason::overVoltage);

    EXPECT_EQ(sm.CmdClearFault(), state_machine::CommandResult::rejected);
    EXPECT_TRUE(std::holds_alternative<state_machine::Fault>(sm.CurrentState()));

    ExecuteAllActions();

    EXPECT_TRUE(std::holds_alternative<state_machine::Fault>(sm.CurrentState()));
    EXPECT_EQ(sm.CmdClearFault(), state_machine::CommandResult::ok);
}

TEST_F(TestPlatformFaultNotifier, a_fault_awaiting_its_transition_counts_as_pending_async_work)
{
    GivenCalibrationInNvm();
    auto sm = CreateStateMachine();
    AlignAfterBoot(sm);

    EXPECT_CALL(platformFactory, Stop()).Times(AtLeast(1));

    EXPECT_FALSE(sm.HasPendingAsyncWork());

    platformFactory.RaiseBoardProtection(application::PlatformFactory::BoardProtectionReason::overCurrent);

    EXPECT_TRUE(sm.HasPendingAsyncWork());

    ExecuteAllActions();

    EXPECT_FALSE(sm.HasPendingAsyncWork());
    EXPECT_TRUE(std::holds_alternative<state_machine::Fault>(sm.CurrentState()));
}

TEST_F(TestPlatformFaultNotifier, over_voltage_maps_to_overvoltage_fault_code)
{
    GivenCalibrationInNvm();
    auto sm = CreateStateMachine();

    platformFactory.RaiseBoardProtection(application::PlatformFactory::BoardProtectionReason::overVoltage);
    ExecuteAllActions();

    EXPECT_EQ(sm.LastFaultCode(), state_machine::FaultCode::overvoltage);
}

TEST_F(TestPlatformFaultNotifier, over_temperature_maps_to_overtemperature_fault_code)
{
    GivenCalibrationInNvm();
    auto sm = CreateStateMachine();

    platformFactory.RaiseBoardProtection(application::PlatformFactory::BoardProtectionReason::overTemperature);
    ExecuteAllActions();

    EXPECT_EQ(sm.LastFaultCode(), state_machine::FaultCode::overtemperature);
}

TEST_F(TestPlatformFaultNotifier, last_fault_code_is_none_before_any_fault)
{
    GivenCalibrationInNvm();
    auto sm = CreateStateMachine();

    EXPECT_EQ(sm.LastFaultCode(), state_machine::FaultCode::none);
}

TEST_F(TestPlatformFaultNotifier, board_protection_before_registration_is_discarded)
{
    platformFactory.RaiseBoardProtection(application::PlatformFactory::BoardProtectionReason::overCurrent);
}

TEST_F(TestPlatformFaultNotifier, can_bus_off_error_raises_hardware_fault)
{
    GivenCalibrationInNvm();
    auto sm = CreateStateMachine();

    EXPECT_CALL(platformFactory, Stop()).Times(AtLeast(1));
    storedCanErrorHandler(services::CanBusError::busOff);
    ExecuteAllActions();

    ASSERT_TRUE(std::holds_alternative<state_machine::Fault>(sm.CurrentState()));
    EXPECT_EQ(std::get<state_machine::Fault>(sm.CurrentState()).code, state_machine::FaultCode::hardwareFault);
}

TEST_F(TestPlatformFaultNotifier, can_non_bus_off_error_does_not_raise_fault)
{
    GivenCalibrationInNvm();
    auto sm = CreateStateMachine();

    storedCanErrorHandler(services::CanBusError::messageLost);
    ExecuteAllActions();

    EXPECT_FALSE(std::holds_alternative<state_machine::Fault>(sm.CurrentState()));
}

TEST_F(TestPlatformFaultNotifier, can_error_before_registration_does_not_crash)
{
    if (storedCanErrorHandler)
        storedCanErrorHandler(services::CanBusError::busOff);
    SUCCEED();
}

TEST_F(TestPlatformFaultNotifier, unknown_board_protection_reason_maps_to_hardware_fault)
{
    GivenCalibrationInNvm();
    auto sm = CreateStateMachine();

    EXPECT_CALL(platformFactory, Stop()).Times(AtLeast(1));
    platformFactory.RaiseBoardProtection(static_cast<application::PlatformFactory::BoardProtectionReason>(99));
    ExecuteAllActions();

    ASSERT_TRUE(std::holds_alternative<state_machine::Fault>(sm.CurrentState()));
    EXPECT_EQ(std::get<state_machine::Fault>(sm.CurrentState()).code, state_machine::FaultCode::hardwareFault);
}

TEST_F(TestPlatformFaultNotifier, the_condition_state_is_read_from_the_platform)
{
    EXPECT_CALL(platformFactory, BoardProtectionStatus())
        .WillOnce(Return(application::PlatformFactory::BoardProtectionState::asserted));
    EXPECT_EQ(state_machine::FaultConditionState::asserted, faultNotifier->ConditionState());

    EXPECT_CALL(platformFactory, BoardProtectionStatus())
        .WillOnce(Return(application::PlatformFactory::BoardProtectionState::clear));
    EXPECT_EQ(state_machine::FaultConditionState::clear, faultNotifier->ConditionState());

    EXPECT_CALL(platformFactory, BoardProtectionStatus())
        .WillOnce(Return(application::PlatformFactory::BoardProtectionState::unknown));
    EXPECT_EQ(state_machine::FaultConditionState::unknown, faultNotifier->ConditionState());
}

TEST_F(TestPlatformFaultNotifier, a_fault_clear_is_refused_while_the_platform_reports_the_condition_asserted)
{
    GivenCalibrationInNvm();
    auto sm = CreateStateMachine();
    AlignAfterBoot(sm);

    EXPECT_CALL(platformFactory, Stop()).Times(AtLeast(1));
    EXPECT_CALL(platformFactory, BoardProtectionStatus())
        .WillRepeatedly(Return(application::PlatformFactory::BoardProtectionState::asserted));

    platformFactory.RaiseBoardProtection(application::PlatformFactory::BoardProtectionReason::overCurrent);
    ExecuteAllActions();

    ASSERT_TRUE(std::holds_alternative<state_machine::Fault>(sm.CurrentState()));

    EXPECT_EQ(state_machine::CommandResult::faultConditionActive, sm.CmdClearFault());
    EXPECT_TRUE(std::holds_alternative<state_machine::Fault>(sm.CurrentState()));
}

TEST_F(TestPlatformFaultNotifier, a_fault_clear_is_accepted_once_the_condition_has_read_clear_for_the_dwell)
{
    GivenCalibrationInNvm();
    auto sm = CreateStateMachine();
    AlignAfterBoot(sm);

    EXPECT_CALL(platformFactory, Stop()).Times(AtLeast(1));

    auto condition = application::PlatformFactory::BoardProtectionState::asserted;
    EXPECT_CALL(platformFactory, BoardProtectionStatus())
        .WillRepeatedly(Invoke([&condition]()
            {
                return condition;
            }));

    platformFactory.RaiseBoardProtection(application::PlatformFactory::BoardProtectionReason::overCurrent);
    ExecuteAllActions();

    ASSERT_TRUE(std::holds_alternative<state_machine::Fault>(sm.CurrentState()));
    EXPECT_EQ(state_machine::CommandResult::faultConditionActive, sm.CmdClearFault());

    condition = application::PlatformFactory::BoardProtectionState::clear;

    EXPECT_EQ(state_machine::CommandResult::faultConditionActive, sm.CmdClearFault());

    ForwardTime(application::FaultController::conditionDwell);

    EXPECT_EQ(state_machine::CommandResult::ok, sm.CmdClearFault());
    EXPECT_FALSE(std::holds_alternative<state_machine::Fault>(sm.CurrentState()));
}

TEST_F(TestPlatformFaultNotifier, a_clear_refused_for_an_asserted_condition_does_not_spend_a_retry)
{
    GivenCalibrationInNvm();
    auto sm = CreateStateMachine();
    AlignAfterBoot(sm);

    EXPECT_CALL(platformFactory, Stop()).Times(AtLeast(1));

    auto condition = application::PlatformFactory::BoardProtectionState::asserted;
    EXPECT_CALL(platformFactory, BoardProtectionStatus())
        .WillRepeatedly(Invoke([&condition]()
            {
                return condition;
            }));

    platformFactory.RaiseBoardProtection(application::PlatformFactory::BoardProtectionReason::overCurrent);
    ExecuteAllActions();

    for (int i = 0; i != 5; ++i)
        EXPECT_EQ(state_machine::CommandResult::faultConditionActive, sm.CmdClearFault());

    condition = application::PlatformFactory::BoardProtectionState::clear;
    ForwardTime(application::FaultController::conditionDwell + application::FaultController::conditionPollInterval);

    EXPECT_EQ(state_machine::CommandResult::ok, sm.CmdClearFault());
}

TEST_F(TestPlatformFaultNotifier, an_enable_is_refused_while_the_condition_reads_asserted)
{
    GivenCalibrationInNvm();
    auto sm = CreateStateMachine();
    AlignAfterBoot(sm);

    EXPECT_CALL(platformFactory, Stop()).Times(AtLeast(1));

    auto condition = application::PlatformFactory::BoardProtectionState::asserted;
    EXPECT_CALL(platformFactory, BoardProtectionStatus())
        .WillRepeatedly(Invoke([&condition]()
            {
                return condition;
            }));

    platformFactory.RaiseBoardProtection(application::PlatformFactory::BoardProtectionReason::overCurrent);
    ExecuteAllActions();

    condition = application::PlatformFactory::BoardProtectionState::clear;
    ForwardTime(application::FaultController::conditionDwell + application::FaultController::conditionPollInterval);
    ASSERT_EQ(state_machine::CommandResult::ok, sm.CmdClearFault());

    condition = application::PlatformFactory::BoardProtectionState::asserted;

    EXPECT_EQ(state_machine::CommandResult::rejected, sm.CmdEnable());
    EXPECT_FALSE(std::holds_alternative<state_machine::Enabled>(sm.CurrentState()));
}

TEST_F(TestPlatformFaultNotifier, a_condition_that_reasserts_before_the_transition_commits_still_refuses_the_clear)
{
    GivenCalibrationInNvm();
    auto sm = CreateStateMachine();
    AlignAfterBoot(sm);

    EXPECT_CALL(platformFactory, Stop()).Times(AtLeast(1));
    EXPECT_CALL(platformFactory, BoardProtectionStatus())
        .WillRepeatedly(Return(application::PlatformFactory::BoardProtectionState::clear));

    platformFactory.RaiseBoardProtection(application::PlatformFactory::BoardProtectionReason::overCurrent);
    ExecuteAllActions();

    ASSERT_TRUE(std::holds_alternative<state_machine::Fault>(sm.CurrentState()));

    ForwardTime(application::FaultController::conditionDwell + application::FaultController::conditionPollInterval);

    EXPECT_CALL(platformFactory, BoardProtectionStatus())
        .WillOnce(Return(application::PlatformFactory::BoardProtectionState::clear))
        .WillRepeatedly(Return(application::PlatformFactory::BoardProtectionState::asserted));

    sm.CmdClearFault();

    EXPECT_TRUE(std::holds_alternative<state_machine::Fault>(sm.CurrentState()));
}

TEST_F(TestPlatformFaultNotifier, a_board_without_interlock_inputs_permits_a_run)
{
    EXPECT_TRUE(faultNotifier->IsRunPermitted());
}

TEST_F(TestPlatformFaultNotifier, a_run_is_permitted_unless_an_interlock_input_in_use_is_low)
{
    using State = drivers::InterlockInputState;
    StrictMock<drivers::InterlockInputsMock> inputs;
    ON_CALL(platformFactory, Interlock()).WillByDefault(Return(std::ref<drivers::InterlockInputs>(inputs)));

    struct Case
    {
        State enable;
        State externalFault;
        bool permitted;
    };

    for (const auto& [enable, externalFault, permitted] : { Case{ State::high, State::high, true }, Case{ State::high, State::notUsed, true }, Case{ State::notUsed, State::notUsed, true }, Case{ State::low, State::high, false }, Case{ State::high, State::low, false } })
    {
        EXPECT_CALL(inputs, EnableInput()).Times(AnyNumber()).WillRepeatedly(Return(enable));
        EXPECT_CALL(inputs, ExternalFaultInput()).Times(AnyNumber()).WillRepeatedly(Return(externalFault));
        EXPECT_EQ(faultNotifier->IsRunPermitted(), permitted);
    }
}

TEST_F(TestPlatformFaultNotifier, an_external_fault_of_the_board_reaches_the_handler_as_external_fault)
{
    std::optional<state_machine::FaultCode> raised;
    faultNotifier->Register([&raised](state_machine::FaultCode code)
        {
            raised = code;
        },
        [](state_machine::FaultCode) {});

    platformFactory.RaiseBoardProtection(application::PlatformFactory::BoardProtectionReason::externalFault);

    EXPECT_EQ(raised, state_machine::FaultCode::externalFault);
    faultNotifier->Unregister();
}
