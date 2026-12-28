#include "core/platform_abstraction/test_doubles/InterlockInputsMock.hpp"
#include "core/supervision/InterlockMonitor.hpp"
#include "infra/timer/test_helper/ClockFixture.hpp"
#include <gmock/gmock.h>
#include <vector>

namespace
{
    using namespace testing;
    using Input = drivers::InterlockInputState;

    class FocStateMachineBaseMock
        : public state_machine::FocStateMachineBase
    {
    public:
        MOCK_METHOD(const state_machine::State&, CurrentState, (), (const, override));
        MOCK_METHOD(state_machine::FaultCode, LastFaultCode, (), (const, override));
        MOCK_METHOD(bool, HasPendingAsyncWork, (), (const, override));
        MOCK_METHOD(bool, IsPreparingEnable, (), (const, override));
        MOCK_METHOD(bool, HasPartialCalibration, (), (const, override));
        MOCK_METHOD(void, CmdCalibrate, (const infra::Function<void(state_machine::CommandResult)>& onDone), (override));
        MOCK_METHOD(state_machine::CommandResult, CmdEnable, (), (override));
        MOCK_METHOD(state_machine::CommandResult, CmdDisable, (), (override));
        MOCK_METHOD(state_machine::CommandResult, CmdClearFault, (), (override));
        MOCK_METHOD(void, CmdClearCalibration, (const infra::Function<void(state_machine::CommandResult)>& onDone), (override));
        MOCK_METHOD(state_machine::CommandResult, CmdEmergencyStop, (), (override));
        MOCK_METHOD(state_machine::CommandResult, CmdQuickStop, (), (override));
    };

    class InterlockMonitorTest
        : public testing::Test
        , public infra::ClockFixture
    {
    public:
        InterlockMonitorTest()
        {
            EXPECT_CALL(drive, CurrentState()).Times(AnyNumber()).WillRepeatedly(ReturnRef(state));
            EXPECT_CALL(drive, IsPreparingEnable()).Times(AnyNumber()).WillRepeatedly(ReturnPointee(&preparing));
            EXPECT_CALL(inputs, EnableInput()).Times(AnyNumber()).WillRepeatedly(ReturnPointee(&enable));
            EXPECT_CALL(inputs, ExternalFaultInput()).Times(AnyNumber()).WillRepeatedly(ReturnPointee(&externalFault));
            EXPECT_CALL(inputs, OnEnableLost(_)).WillOnce(SaveArg<0>(&enableLost));

            monitor.Attach([this]() -> const state_machine::FocStateMachineBase&
                {
                    return drive;
                });
            monitor.Enable(inputs);
        }

        StrictMock<FocStateMachineBaseMock> drive;
        StrictMock<drivers::InterlockInputsMock> inputs;
        state_machine::State state{ state_machine::Ready{} };
        bool preparing{ false };
        Input enable{ Input::high };
        Input externalFault{ Input::high };
        infra::Function<void()> enableLost;
        int stops{ 0 };
        std::vector<state_machine::FaultCode> faults;
        supervision::InterlockMonitor monitor{ [this]()
            {
                ++stops;
                state = state_machine::Ready{};
                preparing = false;
            },
            [this](state_machine::FaultCode code)
            {
                faults.push_back(code);
            } };
    };
}

TEST_F(InterlockMonitorTest, high_inputs_leave_a_calibration_alone)
{
    state = state_machine::Calibrating{};
    ForwardTime(std::chrono::seconds(1));

    EXPECT_EQ(stops, 0);
    EXPECT_TRUE(faults.empty());
}

TEST_F(InterlockMonitorTest, a_short_low_enable_ends_a_calibration)
{
    state = state_machine::Calibrating{};
    enable = Input::low;
    ForwardTime(2 * supervision::InterlockMonitor::evaluationPeriod);
    enable = Input::high;
    ForwardTime(std::chrono::seconds(1));

    EXPECT_EQ(stops, 1);
}

TEST_F(InterlockMonitorTest, a_low_enable_ends_the_preparation_of_an_enable)
{
    preparing = true;
    enable = Input::low;
    ForwardTime(std::chrono::seconds(1));

    EXPECT_EQ(stops, 1);
}

TEST_F(InterlockMonitorTest, a_low_external_fault_raises_one_fault_while_the_drive_is_active)
{
    for (const auto& active : { state_machine::State{ state_machine::Calibrating{} }, state_machine::State{ state_machine::Enabled{} } })
    {
        state = active;
        faults.clear();
        externalFault = Input::low;
        ForwardTime(std::chrono::seconds(1));
        EXPECT_THAT(faults, ElementsAre(state_machine::FaultCode::externalFault));

        state = state_machine::Ready{};
        ForwardTime(std::chrono::seconds(1));
    }

    EXPECT_EQ(stops, 0);
}

TEST_F(InterlockMonitorTest, low_inputs_have_no_effect_on_a_drive_at_rest)
{
    enable = Input::low;
    externalFault = Input::low;

    for (const auto& atRest : { state_machine::State{ state_machine::Idle{} }, state_machine::State{ state_machine::Ready{} }, state_machine::State{ state_machine::Fault{ state_machine::FaultCode::overcurrent } } })
    {
        state = atRest;
        ForwardTime(std::chrono::seconds(1));
    }

    EXPECT_EQ(stops, 0);
    EXPECT_TRUE(faults.empty());
}

TEST_F(InterlockMonitorTest, a_cut_by_the_control_interrupt_stops_the_drive)
{
    state = state_machine::Enabled{};
    enableLost();

    EXPECT_EQ(stops, 1);
}

TEST_F(InterlockMonitorTest, a_cut_by_the_enable_input_with_the_external_fault_low_is_a_fault)
{
    state = state_machine::Enabled{};
    externalFault = Input::low;
    enableLost();

    EXPECT_EQ(stops, 0);
    EXPECT_THAT(faults, ElementsAre(state_machine::FaultCode::externalFault));
}

TEST_F(InterlockMonitorTest, separate_single_low_evaluations_do_not_end_a_calibration)
{
    state = state_machine::Calibrating{};

    for (int i = 0; i != 5; ++i)
    {
        enable = Input::low;
        ForwardTime(supervision::InterlockMonitor::evaluationPeriod);
        enable = Input::high;
        ForwardTime(supervision::InterlockMonitor::evaluationPeriod);
    }

    EXPECT_EQ(stops, 0);
}

TEST_F(InterlockMonitorTest, a_late_cut_request_has_no_effect_on_a_drive_at_rest)
{
    state = state_machine::Ready{};
    externalFault = Input::low;
    enableLost();

    EXPECT_EQ(stops, 0);
    EXPECT_TRUE(faults.empty());
}
