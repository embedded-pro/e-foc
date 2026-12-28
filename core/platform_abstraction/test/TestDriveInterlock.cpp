#include "core/platform_abstraction/DriveInterlock.hpp"
#include "core/platform_abstraction/PowerStageTrip.hpp"
#include "infra/event/test_helper/EventDispatcherFixture.hpp"
#include <gmock/gmock.h>
#include <vector>

namespace
{
    using Reason = application::PlatformFactory::BoardProtectionReason;
    using State = drivers::InterlockInputState;

    struct LevelsFake
    {
        bool EnableHigh() const
        {
            return enable;
        }

        bool ExternalFaultHigh() const
        {
            return externalFault;
        }

        bool enable{ true };
        bool externalFault{ true };
    };

    struct PowerStageFake
    {
        static bool HardwareTripLatched()
        {
            return false;
        }

        static void ClearHardwareTrip()
        {}

        static Reason TripReason()
        {
            return Reason::overCurrent;
        }

        void CutOutputs()
        {
            outputsOn = false;
        }

        void Report(Reason reason)
        {
            reports.push_back(reason);
        }

        bool outputsOn{ false };
        std::vector<Reason> reports;
    };

    class TestDriveInterlock
        : public ::testing::Test
        , public infra::EventDispatcherFixture
    {
    public:
        TestDriveInterlock()
        {
            interlock.OnEnableLost([this]()
                {
                    ++stopRequests;
                });
        }

        bool Drive()
        {
            powerStage.outputsOn = trip.MayDrive();
            return powerStage.outputsOn;
        }

        void Sample(int samples)
        {
            for (int i = 0; i != samples; ++i)
                interlock.Supervise(trip);
        }

        LevelsFake levels;
        PowerStageFake powerStage;
        application::PowerStageTrip<PowerStageFake> trip{ powerStage };
        application::DriveInterlock<LevelsFake> interlock{ levels };
        int stopRequests{ 0 };
    };
}

TEST_F(TestDriveInterlock, high_inputs_leave_the_drive_running)
{
    interlock.Use({ true, true });
    Drive();
    Sample(10);

    EXPECT_TRUE(powerStage.outputsOn);
}

TEST_F(TestDriveInterlock, the_enable_input_is_used_before_a_configuration_is_loaded)
{
    levels.enable = false;

    EXPECT_EQ(interlock.EnableInput(), State::low);
    EXPECT_EQ(interlock.ExternalFaultInput(), State::notUsed);
}

TEST_F(TestDriveInterlock, a_low_enable_cuts_at_the_second_sample_and_requests_one_stop)
{
    Drive();
    levels.enable = false;

    Sample(1);
    EXPECT_TRUE(powerStage.outputsOn);

    Sample(1);
    EXPECT_FALSE(powerStage.outputsOn);

    Sample(5);
    ExecuteAllActions();
    EXPECT_EQ(stopRequests, 1);
    EXPECT_TRUE(powerStage.reports.empty());
}

TEST_F(TestDriveInterlock, separate_single_low_samples_do_not_stop_the_drive)
{
    Drive();

    for (int i = 0; i != 5; ++i)
    {
        levels.enable = false;
        Sample(1);
        levels.enable = true;
        Sample(1);
    }

    EXPECT_TRUE(powerStage.outputsOn);
}

TEST_F(TestDriveInterlock, an_enable_that_returns_does_not_drive_again_before_the_stop)
{
    Drive();
    levels.enable = false;
    Sample(2);
    levels.enable = true;
    Sample(5);

    EXPECT_FALSE(Drive());

    trip.Stopped();
    EXPECT_TRUE(Drive());
}

TEST_F(TestDriveInterlock, a_low_external_fault_cuts_and_reports_once)
{
    interlock.Use({ true, true });
    Drive();
    levels.externalFault = false;
    Sample(6);
    ExecuteAllActions();

    EXPECT_FALSE(powerStage.outputsOn);
    EXPECT_THAT(powerStage.reports, testing::ElementsAre(Reason::externalFault));
    EXPECT_EQ(stopRequests, 0);
}

TEST_F(TestDriveInterlock, the_external_fault_wins_when_both_inputs_fall)
{
    interlock.Use({ true, true });
    Drive();
    levels.enable = false;
    levels.externalFault = false;
    Sample(3);
    ExecuteAllActions();

    EXPECT_THAT(powerStage.reports, testing::ElementsAre(Reason::externalFault));
    EXPECT_EQ(stopRequests, 0);
}

TEST_F(TestDriveInterlock, unused_inputs_have_no_effect)
{
    interlock.Use({ false, false });
    Drive();
    levels.enable = false;
    levels.externalFault = false;
    Sample(10);

    EXPECT_TRUE(powerStage.outputsOn);
    EXPECT_EQ(interlock.EnableInput(), State::notUsed);
    EXPECT_EQ(interlock.ExternalFaultInput(), State::notUsed);
}

TEST_F(TestDriveInterlock, the_states_follow_the_levels)
{
    interlock.Use({ true, true });
    EXPECT_EQ(interlock.EnableInput(), State::high);
    EXPECT_EQ(interlock.ExternalFaultInput(), State::high);

    levels.enable = false;
    levels.externalFault = false;
    EXPECT_EQ(interlock.EnableInput(), State::low);
    EXPECT_EQ(interlock.ExternalFaultInput(), State::low);
}

TEST_F(TestDriveInterlock, low_inputs_neither_trip_nor_request_a_stop_while_the_stage_is_not_driven)
{
    interlock.Use({ true, true });
    levels.enable = false;
    levels.externalFault = false;
    Sample(10);
    ExecuteAllActions();

    EXPECT_FALSE(trip.Tripped());
    EXPECT_EQ(stopRequests, 0);
    EXPECT_TRUE(powerStage.reports.empty());
}

TEST_F(TestDriveInterlock, a_new_drive_starts_with_fresh_sample_counts)
{
    interlock.Use({ true, true });
    Drive();
    levels.enable = false;
    levels.externalFault = false;
    Sample(3);
    trip.Stopped();
    Sample(1);

    ASSERT_TRUE(Drive());
    Sample(1);

    EXPECT_TRUE(powerStage.outputsOn);
}
