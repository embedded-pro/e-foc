#include "integration_tests/model_in_the_loop/test/TestSupport.hpp"
#include <algorithm>
#include <cstdio>
#include <gtest/gtest.h>
#include <numbers>
#include <optional>
#include <variant>

namespace
{
    constexpr uint32_t recordRateHz{ 1000 };
    constexpr uint32_t recordSamples{ 2000 };

    mil::Scenario TorqueModeWithOverspeedLimit(float limit)
    {
        auto scenario = mil::Scenario{}.Recorded(recordRateHz, recordSamples).Calibrated().BootsIn(state_machine::ControlMode::torque);
        scenario.nvm.config.limits.overspeedLimit = limit;
        return scenario;
    }

    float PeakSpeed(const integration::response::PlantTrace& trace)
    {
        float peak{ 0.0f };
        for (const auto& sample : trace.Samples())
            peak = std::max(peak, std::abs(sample.omegaMech));
        return peak;
    }

    float FinalSpeed(const integration::response::PlantTrace& trace)
    {
        return trace.Samples().empty() ? 0.0f : trace.Samples().back().omegaMech;
    }

    std::optional<float> WorstPositionErrorAfter(mil::ModelInTheLoop& mil, float target, float milliseconds)
    {
        const auto setpointTick = mil.SetpointTick();
        if (!setpointTick)
            return std::nullopt;

        std::optional<float> worst;
        for (const auto& sample : mil.Trace().Samples())
            if (sample.tick >= *setpointTick + mil.TicksFromMilliseconds(milliseconds))
                worst = std::max(worst.value_or(0.0f), std::abs(sample.thetaMech - target));
        return worst;
    }
}

TEST(TestDriveLimits, a_torque_command_without_load_settles_in_the_last_tenth_of_the_overspeed_limit)
{
    constexpr float limit{ 100.0f };
    mil::ModelInTheLoop mil{ TorqueModeWithOverspeedLimit(limit) };

    ASSERT_TRUE(mil.Align());
    ASSERT_TRUE(mil.Enable());
    ASSERT_TRUE(mil.SetTorque(1.0f));
    ASSERT_TRUE(mil.CaptureAfterEnable(1500.0f));

    const auto peak = PeakSpeed(mil.Trace());
    const auto final = FinalSpeed(mil.Trace());
    std::fprintf(stderr, "[METRIC] mil limits torque_speed_limit limit=%.1f peak=%.3f final=%.3f\n", limit, peak, final);

    EXPECT_TRUE(mil.IsRunning());
    EXPECT_LE(peak, 1.02f * limit);
    EXPECT_LE(final, limit);
    EXPECT_GE(final, 0.9f * limit);
    EXPECT_TRUE(mil.Disable());
}

TEST(TestDriveLimits, without_a_limit_low_enough_to_bind_the_same_command_runs_past_it)
{
    constexpr float limit{ 100.0f };
    mil::ModelInTheLoop mil{ TorqueModeWithOverspeedLimit(services::LimitSettings{}.overspeedLimit) };

    ASSERT_TRUE(mil.Align());
    ASSERT_TRUE(mil.Enable());
    ASSERT_TRUE(mil.SetTorque(1.0f));
    ASSERT_TRUE(mil.CaptureAfterEnable(1500.0f));

    const auto peak = PeakSpeed(mil.Trace());
    std::fprintf(stderr, "[METRIC] mil limits torque_unlimited peak=%.3f\n", peak);

    EXPECT_GT(peak, 1.2f * limit);
    EXPECT_TRUE(mil.Disable());
}

namespace
{
    struct RampResponse
    {
        float reachMs;
        float overshoot;
    };

    std::optional<RampResponse> MeasureRamp(mil::ModelInTheLoop& mil, float target, float band)
    {
        const auto setpointTick = mil.SetpointTick();
        if (!setpointTick)
            return std::nullopt;

        std::optional<uint32_t> reachTick;
        float peak{ 0.0f };
        for (const auto& sample : mil.Trace().Samples())
        {
            if (sample.tick < *setpointTick)
                continue;
            peak = std::max(peak, sample.omegaMech);
            if (!reachTick && std::abs(sample.omegaMech - target) <= band)
                reachTick = sample.tick;
        }

        if (!reachTick)
            return std::nullopt;

        const auto ticksPerMs = static_cast<float>(mil.TicksFromMilliseconds(1.0f));
        return RampResponse{ static_cast<float>(*reachTick - *setpointTick) / ticksPerMs, peak - target };
    }
}

TEST(TestDriveLimits, every_speed_law_follows_the_acceleration_ramp_to_its_setpoint)
{
    constexpr float acceleration{ 100.0f };
    constexpr float target{ 20.0f };
    constexpr float band{ 0.5f };

    for (const auto& [algorithm, name] : { std::pair{ foc::SpeedAlgorithm::pid, "pid" }, std::pair{ foc::SpeedAlgorithm::lqi, "lqi" },
             std::pair{ foc::SpeedAlgorithm::adrc, "adrc" }, std::pair{ foc::SpeedAlgorithm::twoDof, "twodof" } })
    {
        SCOPED_TRACE(name);
        auto scenario = mil::Scenario{}.Recorded(recordRateHz, recordSamples).Calibrated().BootsIn(state_machine::ControlMode::speed).SpeedLoop(algorithm);
        scenario.nvm.config.limits.speedAcceleration = acceleration;
        mil::ModelInTheLoop mil{ scenario };

        ASSERT_TRUE(mil.Align());
        ASSERT_TRUE(mil.Enable());
        ASSERT_TRUE(mil.SetSpeed(target));
        ASSERT_TRUE(mil.CaptureAfterSetpoint(600.0f));

        const auto response = MeasureRamp(mil, target, band);
        ASSERT_TRUE(response.has_value());
        std::fprintf(stderr, "[METRIC] mil limits speed_ramp %s reach_ms=%.1f overshoot=%.3f\n", name, response->reachMs, response->overshoot);

        EXPECT_NEAR(response->reachMs, 1000.0f * target / acceleration, 20.0f);
        EXPECT_LT(response->overshoot, 0.035f * target);
        EXPECT_TRUE(mil.Disable());
    }
}

namespace
{
    constexpr float detentTorqueCommand{ 0.12f };

    mil::Scenario BenchWithCoggingAndDryFriction()
    {
        mil::Scenario scenario;
        scenario.Plant("bench").Recorded(recordRateHz, 3000);
        sil::DescribeBenchFrictionAndCogging(scenario.plant);
        return scenario;
    }

    float TravelUnderTorque(mil::ModelInTheLoop& mil)
    {
        EXPECT_TRUE(mil.Enable());
        EXPECT_TRUE(mil.SetTorque(detentTorqueCommand));
        EXPECT_TRUE(mil.CaptureAfterSetpoint(2000.0f));

        const auto& samples = mil.Trace().Samples();
        const auto setpointTick = mil.SetpointTick();
        float first{ 0.0f };
        bool started{ false };
        float last{ 0.0f };
        for (const auto& sample : samples)
        {
            if (!setpointTick || sample.tick < *setpointTick)
                continue;
            if (!started)
            {
                first = sample.thetaMech;
                started = true;
            }
            last = sample.thetaMech;
        }

        EXPECT_TRUE(mil.Disable());
        return std::abs(last - first);
    }
}

TEST(TestDriveLimits, with_the_stored_cogging_map_a_small_torque_turns_the_rotor_through_the_detents)
{
    auto scenario = BenchWithCoggingAndDryFriction();
    scenario.BootsIn(state_machine::ControlMode::speed);
    mil::ModelInTheLoop mil{ scenario };
    ASSERT_TRUE(mil.Calibrate());
    ASSERT_GT(mil::Identified(mil.CalibrationRecord(), mil::Quantity::cogging), 0.0f);
    ASSERT_TRUE(mil.Select(state_machine::ControlMode::torque));
    ASSERT_TRUE(mil.Align());

    const auto travel = TravelUnderTorque(mil);
    std::fprintf(stderr, "[METRIC] mil limits torque_cogging compensated travel_rad=%.3f\n", travel);

    EXPECT_GT(travel, 2.0f * std::numbers::pi_v<float>);
}

TEST(TestDriveLimits, without_a_cogging_map_the_same_torque_stays_in_a_detent)
{
    auto scenario = BenchWithCoggingAndDryFriction();
    scenario.Calibrated().BootsIn(state_machine::ControlMode::torque);
    mil::ModelInTheLoop mil{ scenario };
    ASSERT_TRUE(mil.Align());

    const auto travel = TravelUnderTorque(mil);
    std::fprintf(stderr, "[METRIC] mil limits torque_cogging uncompensated travel_rad=%.3f\n", travel);

    EXPECT_LT(travel, 2.0f * std::numbers::pi_v<float> / 24.0f);
}

namespace
{
    constexpr float stoppedSpeed{ 2.0f };

    mil::Scenario QuickStopScenario(state_machine::ControlMode mode, float deceleration)
    {
        auto scenario = mil::Scenario{}.Calibrated().BootsIn(mode);
        scenario.nvm.config.limits.quickStopDeceleration = deceleration;
        scenario.nvm.config.limits.overspeedLimit = 105.0f;
        return scenario;
    }

    float PlantSpeed(mil::ModelInTheLoop& mil)
    {
        return mil.Drive().Model().Mechanics().Speed().Value();
    }

    float MillisecondsSince(mil::ModelInTheLoop& mil, uint32_t tick)
    {
        return static_cast<float>(mil.Drive().Tick() - tick) / static_cast<float>(mil.TicksFromMilliseconds(1.0f));
    }

    struct QuickStopResponse
    {
        float belowStoppedMs;
        float readyMs;
        bool stoppingWhileBraking;
    };

    std::optional<QuickStopResponse> QuickStop(mil::ModelInTheLoop& mil)
    {
        const auto start = mil.Drive().Tick();
        if (mil.ControlMode().Drive().ActiveStateMachine().CmdQuickStop() != state_machine::CommandResult::ok)
            return std::nullopt;

        const bool stopping = std::holds_alternative<state_machine::Stopping>(mil.ControlMode().Drive().ActiveStateMachine().CurrentState());
        if (!mil.RunUntil([&mil]()
                {
                    return std::abs(PlantSpeed(mil)) < stoppedSpeed || mil.IsReady();
                },
                std::chrono::seconds(4)))
            return std::nullopt;

        const auto belowStopped = MillisecondsSince(mil, start);
        if (!mil.RunUntil([&mil]()
                {
                    return mil.IsReady();
                },
                std::chrono::seconds(2)))
            return std::nullopt;

        return QuickStopResponse{ belowStopped, MillisecondsSince(mil, start), stopping };
    }
}

TEST(TestDriveLimits, a_quick_stop_at_500_rad_per_s2_brings_a_speed_mode_rotor_from_100_rad_per_s_below_2_rad_per_s_in_196_ms)
{
    mil::ModelInTheLoop mil{ QuickStopScenario(state_machine::ControlMode::speed, 500.0f) };
    ASSERT_TRUE(mil.Align());
    ASSERT_TRUE(mil.Enable());
    ASSERT_TRUE(mil.HoldSpeed(100.0f, std::chrono::milliseconds(1000)));

    const auto response = QuickStop(mil);
    ASSERT_TRUE(response.has_value());
    std::fprintf(stderr, "[METRIC] mil limits quick_stop_speed below=%.1f ready=%.1f\n", response->belowStoppedMs, response->readyMs);

    EXPECT_TRUE(response->stoppingWhileBraking);
    EXPECT_NEAR(response->belowStoppedMs, 196.0f, 19.6f);
    EXPECT_LE(response->readyMs, response->belowStoppedMs + 5.0f);
    EXPECT_FALSE(mil.HasFault());
}

TEST(TestDriveLimits, a_slow_quick_stop_runs_to_a_standstill_past_one_second)
{
    mil::ModelInTheLoop mil{ QuickStopScenario(state_machine::ControlMode::speed, 50.0f) };
    ASSERT_TRUE(mil.Align());
    ASSERT_TRUE(mil.Enable());
    ASSERT_TRUE(mil.HoldSpeed(100.0f, std::chrono::milliseconds(1000)));

    const auto response = QuickStop(mil);
    ASSERT_TRUE(response.has_value());
    std::fprintf(stderr, "[METRIC] mil limits quick_stop_slow below=%.1f ready=%.1f\n", response->belowStoppedMs, response->readyMs);

    EXPECT_TRUE(response->stoppingWhileBraking);
    EXPECT_NEAR(response->belowStoppedMs, 1960.0f, 196.0f);
    EXPECT_LE(response->readyMs, response->belowStoppedMs + 11.0f);
    EXPECT_FALSE(mil.HasFault());
}

TEST(TestDriveLimits, a_quick_stop_brakes_a_torque_mode_rotor_against_its_speed)
{
    mil::ModelInTheLoop mil{ QuickStopScenario(state_machine::ControlMode::torque, 500.0f) };
    ASSERT_TRUE(mil.Align());
    ASSERT_TRUE(mil.Enable());
    ASSERT_TRUE(mil.SetTorque(1.0f));
    mil.Run(std::chrono::milliseconds(500));
    const auto before = PlantSpeed(mil);

    const auto response = QuickStop(mil);
    ASSERT_TRUE(response.has_value());
    std::fprintf(stderr, "[METRIC] mil limits quick_stop_torque from=%.1f below=%.1f ready=%.1f\n", before, response->belowStoppedMs, response->readyMs);

    EXPECT_GT(before, 90.0f);
    EXPECT_TRUE(response->stoppingWhileBraking);
    EXPECT_LE(response->belowStoppedMs, (before - stoppedSpeed) / 500.0f * 1000.0f * 1.1f);
    EXPECT_LE(response->readyMs, response->belowStoppedMs + 11.0f);
    EXPECT_FALSE(mil.HasFault());
}

TEST(TestDriveLimits, a_quick_stop_from_a_position_law_that_commands_current_follows_its_ramp_under_load)
{
    constexpr float deceleration{ 500.0f };
    constexpr float loadNm{ -0.05f };

    for (const auto& [algorithm, name] : { std::pair{ foc::SpeedAlgorithm::pid, "pid" }, std::pair{ foc::SpeedAlgorithm::lqi, "lqi" },
             std::pair{ foc::SpeedAlgorithm::adrc, "adrc" }, std::pair{ foc::SpeedAlgorithm::twoDof, "twodof" } })
    {
        SCOPED_TRACE(name);
        auto scenario = QuickStopScenario(state_machine::ControlMode::position, deceleration);
        scenario.PositionLoop(foc::PositionAlgorithm::lqr).SpeedLoop(algorithm).TorqueStep(loadNm, 20);
        auto& limits = scenario.nvm.config.limits;
        limits.profileVelocity = 100.0f;
        limits.profileAcceleration = 1000.0f;
        limits.profileDeceleration = 1000.0f;
        limits.positionMinimum = -500.0f;
        limits.positionMaximum = 500.0f;
        mil::ModelInTheLoop mil{ scenario };
        ASSERT_TRUE(mil.Align());
        ASSERT_TRUE(mil.Enable());
        ASSERT_TRUE(mil.SetPosition(300.0f));
        mil.Run(std::chrono::milliseconds(500));
        const auto from = PlantSpeed(mil);
        ASSERT_NEAR(from, 100.0f, 2.0f);

        ASSERT_EQ(mil.ControlMode().Drive().ActiveStateMachine().CmdQuickStop(), state_machine::CommandResult::ok);
        float worst{ 0.0f };
        for (int milliseconds = 1; milliseconds <= 150; ++milliseconds)
        {
            mil.Run(std::chrono::milliseconds(1));
            const auto ramp = from - deceleration * static_cast<float>(milliseconds) / 1000.0f;
            worst = std::max(worst, std::abs(PlantSpeed(mil) - ramp));
        }
        std::fprintf(stderr, "[METRIC] mil limits quick_stop_lqr law=%s from=%.1f worst_error=%.2f\n", name, from, worst);

        EXPECT_LE(worst, 7.0f);
    }
}

TEST(TestDriveLimits, no_speed_law_winds_up_against_a_derated_current_limit)
{
    constexpr float target{ 200.0f };

    for (const auto& [algorithm, name] : { std::pair{ foc::SpeedAlgorithm::pid, "pid" }, std::pair{ foc::SpeedAlgorithm::lqi, "lqi" },
             std::pair{ foc::SpeedAlgorithm::adrc, "adrc" }, std::pair{ foc::SpeedAlgorithm::twoDof, "twodof" } })
    {
        SCOPED_TRACE(name);
        mil::ModelInTheLoop mil{ mil::Scenario{}.Recorded(recordRateHz, recordSamples).Calibrated().BootsIn(state_machine::ControlMode::speed).SpeedLoop(algorithm) };

        ASSERT_TRUE(mil.Align());
        mil.ControlMode().Commands().LimitCurrent(foc::Ampere{ 0.5f });
        ASSERT_TRUE(mil.Enable());
        ASSERT_TRUE(mil.SetSpeed(target));
        ASSERT_TRUE(mil.CaptureAfterSetpoint(800.0f));

        const auto overshoot = PeakSpeed(mil.Trace()) / target - 1.0f;
        std::fprintf(stderr, "[METRIC] mil limits derated law=%s overshoot=%.4f final=%.3f\n", name, overshoot, FinalSpeed(mil.Trace()));

        EXPECT_LE(overshoot, 0.05f);
        EXPECT_NEAR(FinalSpeed(mil.Trace()), target, 0.02f * target);
        EXPECT_TRUE(mil.Disable());
    }
}

TEST(TestDriveLimits, the_lqi_position_law_settles_under_a_derated_current_limit)
{
    constexpr float settled{ 0.02f };

    for (const float target : { 1.0f, 10.0f })
    {
        SCOPED_TRACE(target);
        mil::ModelInTheLoop mil{ mil::Scenario{}.Recorded(recordRateHz, 4000).Calibrated().BootsIn(state_machine::ControlMode::position).PositionLoop(foc::PositionAlgorithm::lqi) };

        ASSERT_TRUE(mil.Align());
        mil.ControlMode().Commands().LimitCurrent(foc::Ampere{ 0.5f });
        ASSERT_TRUE(mil.SetPosition(0.0f));
        ASSERT_TRUE(mil.Enable());
        mil.Run(std::chrono::milliseconds(300));
        ASSERT_TRUE(mil.SetPosition(target));
        mil.Run(std::chrono::milliseconds(3000));

        const auto lateError = WorstPositionErrorAfter(mil, target, 2000.0f);
        ASSERT_TRUE(lateError.has_value());
        std::fprintf(stderr, "[METRIC] mil limits derated position law=lqi target=%.1f late_error=%.4f\n", target, *lateError);

        EXPECT_LE(*lateError, settled);
        EXPECT_TRUE(mil.Disable());
    }
}
