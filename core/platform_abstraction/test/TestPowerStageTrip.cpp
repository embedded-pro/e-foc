#include "core/platform_abstraction/PowerStageTrip.hpp"
#include <gmock/gmock.h>
#include <vector>

namespace
{
    using Reason = application::PlatformFactory::BoardProtectionReason;

    class PowerStageFake
    {
    public:
        bool HardwareTripLatched() const
        {
            return latched;
        }

        void ClearHardwareTrip()
        {
            latched = condition;
        }

        Reason TripReason() const
        {
            return reason;
        }

        void CutOutputs()
        {
            outputsOn = false;
        }

        void Report(Reason reported)
        {
            reports.push_back(reported);
        }

        void ConditionStarts(Reason newReason)
        {
            reason = newReason;
            condition = true;
            latched = true;
            outputsOn = false;
        }

        void ConditionEnds()
        {
            condition = false;
        }

        void ConditionComesAndGoes(Reason newReason)
        {
            ConditionStarts(newReason);
            ConditionEnds();
        }

        bool outputsOn{ false };
        std::vector<Reason> reports;

    private:
        bool condition{ false };
        bool latched{ false };
        Reason reason{ Reason::overCurrent };
    };

    class TestPowerStageTrip
        : public ::testing::Test
    {
    public:
        bool Command()
        {
            if (!trip.MayDrive())
                return false;

            powerStage.outputsOn = true;
            trip.OutputsEnabled();
            return true;
        }

        void Stop()
        {
            powerStage.outputsOn = false;
            trip.Stopped();
        }

        PowerStageFake powerStage;
        application::PowerStageTrip<PowerStageFake> trip{ powerStage };
    };
}

TEST_F(TestPowerStageTrip, a_command_without_a_trip_keeps_the_outputs_on)
{
    EXPECT_TRUE(Command());
    EXPECT_TRUE(Command());

    EXPECT_TRUE(powerStage.outputsOn);
    EXPECT_FALSE(trip.Tripped());
    EXPECT_FALSE(trip.ReportHardwareTrip());
    EXPECT_TRUE(powerStage.reports.empty());
}

TEST_F(TestPowerStageTrip, a_hardware_trip_refuses_the_next_command_before_a_sample_reports_it)
{
    Command();
    powerStage.ConditionComesAndGoes(Reason::overCurrent);

    EXPECT_FALSE(Command());
}

TEST_F(TestPowerStageTrip, a_hardware_trip_is_reported_once_with_its_reason)
{
    Command();
    powerStage.ConditionStarts(Reason::overVoltage);

    EXPECT_TRUE(trip.ReportHardwareTrip());
    EXPECT_TRUE(trip.ReportHardwareTrip());

    EXPECT_TRUE(trip.Tripped());
    EXPECT_THAT(powerStage.reports, testing::ElementsAre(Reason::overVoltage));
}

TEST_F(TestPowerStageTrip, a_trip_during_a_command_cuts_the_outputs_that_the_command_enabled)
{
    ASSERT_TRUE(trip.MayDrive());
    powerStage.ConditionComesAndGoes(Reason::overCurrent);
    powerStage.outputsOn = true;

    trip.OutputsEnabled();

    EXPECT_FALSE(powerStage.outputsOn);
}

TEST_F(TestPowerStageTrip, a_software_trip_during_a_command_cuts_the_outputs_that_the_command_enabled)
{
    ASSERT_TRUE(trip.MayDrive());
    trip.Trip(Reason::overCurrent);
    powerStage.outputsOn = true;

    trip.OutputsEnabled();

    EXPECT_FALSE(powerStage.outputsOn);
}

TEST_F(TestPowerStageTrip, a_software_trip_cuts_the_outputs_and_refuses_commands_until_the_stop)
{
    Command();
    trip.Trip(Reason::underVoltage);

    EXPECT_FALSE(powerStage.outputsOn);
    EXPECT_FALSE(Command());
    EXPECT_THAT(powerStage.reports, testing::ElementsAre(Reason::underVoltage));

    Stop();
    EXPECT_TRUE(Command());
}

TEST_F(TestPowerStageTrip, the_first_of_two_trips_is_the_one_reported)
{
    Command();
    trip.Trip(Reason::overCurrent);
    trip.Trip(Reason::underVoltage);

    EXPECT_THAT(powerStage.reports, testing::ElementsAre(Reason::overCurrent));
}

TEST_F(TestPowerStageTrip, a_trip_without_a_report_cuts_the_outputs_and_refuses_commands)
{
    Command();
    trip.TripWithoutReport();

    EXPECT_FALSE(powerStage.outputsOn);
    EXPECT_FALSE(Command());
    EXPECT_TRUE(powerStage.reports.empty());
}

TEST_F(TestPowerStageTrip, a_stop_reports_a_hardware_trip_that_no_sample_reported)
{
    Command();
    powerStage.ConditionComesAndGoes(Reason::overCurrent);

    Stop();

    EXPECT_THAT(powerStage.reports, testing::ElementsAre(Reason::overCurrent));
}

TEST_F(TestPowerStageTrip, a_stop_does_not_report_a_trip_again)
{
    Command();
    powerStage.ConditionStarts(Reason::overVoltage);
    trip.ReportHardwareTrip();

    Stop();

    EXPECT_EQ(powerStage.reports.size(), 1u);
}

TEST_F(TestPowerStageTrip, a_trip_whose_condition_is_gone_can_be_cleared_and_driven_again)
{
    Command();
    powerStage.ConditionComesAndGoes(Reason::overCurrent);
    trip.ReportHardwareTrip();
    Stop();

    EXPECT_FALSE(trip.HardwareTripHolds());
    EXPECT_TRUE(Command());
    EXPECT_TRUE(powerStage.outputsOn);
}

TEST_F(TestPowerStageTrip, a_condition_that_outlasts_the_stop_holds_the_fault_and_releases_it_when_it_ends)
{
    Command();
    powerStage.ConditionStarts(Reason::overVoltage);
    trip.ReportHardwareTrip();
    Stop();

    EXPECT_TRUE(trip.HardwareTripHolds());

    powerStage.ConditionEnds();

    EXPECT_FALSE(trip.HardwareTripHolds());
    EXPECT_TRUE(Command());
}

TEST_F(TestPowerStageTrip, the_query_while_driven_keeps_the_latch)
{
    Command();
    powerStage.ConditionComesAndGoes(Reason::overCurrent);

    EXPECT_TRUE(trip.HardwareTripHolds());
    EXPECT_TRUE(trip.HardwareTripHolds());
    EXPECT_FALSE(Command());
}

TEST_F(TestPowerStageTrip, a_trip_that_came_and_went_while_stopped_does_not_refuse_the_first_command)
{
    powerStage.ConditionComesAndGoes(Reason::underVoltage);

    EXPECT_TRUE(Command());
    EXPECT_TRUE(powerStage.outputsOn);
    EXPECT_TRUE(powerStage.reports.empty());
}

TEST_F(TestPowerStageTrip, a_condition_that_holds_at_the_first_command_refuses_it_and_is_reported)
{
    powerStage.ConditionStarts(Reason::underVoltage);

    EXPECT_FALSE(Command());
    EXPECT_THAT(powerStage.reports, testing::ElementsAre(Reason::underVoltage));
}

TEST_F(TestPowerStageTrip, a_new_configuration_clears_a_stale_latch_and_keeps_a_reported_trip)
{
    Command();
    powerStage.ConditionComesAndGoes(Reason::overCurrent);
    trip.ReportHardwareTrip();

    trip.Reconfigured();

    EXPECT_FALSE(powerStage.HardwareTripLatched());
    EXPECT_TRUE(trip.Tripped());
    EXPECT_FALSE(Command());
}

TEST_F(TestPowerStageTrip, a_trip_that_came_and_went_after_a_new_configuration_does_not_refuse_the_first_command)
{
    Command();
    trip.Reconfigured();
    powerStage.ConditionComesAndGoes(Reason::underVoltage);

    EXPECT_TRUE(Command());
}

TEST_F(TestPowerStageTrip, a_repeated_trip_cuts_the_outputs_again)
{
    Command();
    trip.Trip(Reason::overCurrent);
    powerStage.outputsOn = true;

    trip.Trip(Reason::overCurrent);

    EXPECT_FALSE(powerStage.outputsOn);
}

TEST_F(TestPowerStageTrip, a_stop_without_a_drive_does_not_report_a_stale_trip)
{
    powerStage.ConditionComesAndGoes(Reason::underVoltage);

    Stop();

    EXPECT_TRUE(powerStage.reports.empty());
}

TEST_F(TestPowerStageTrip, a_trip_after_a_cut_without_a_report_is_reported_once)
{
    Command();
    trip.TripWithoutReport();

    trip.Trip(Reason::externalFault);
    trip.Trip(Reason::overCurrent);

    EXPECT_THAT(powerStage.reports, testing::ElementsAre(Reason::externalFault));
}

TEST_F(TestPowerStageTrip, a_trip_is_reported_again_after_a_stop)
{
    Command();
    trip.Trip(Reason::overCurrent);
    Stop();
    Command();
    trip.Trip(Reason::overCurrent);

    EXPECT_EQ(powerStage.reports.size(), 2u);
}
