#include "e-foc-protocol/foc/CommandLimits.hpp"
#include "integration_tests/model_in_the_loop/test/TestSupport.hpp"
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <gtest/gtest.h>
#include <string>

namespace
{
    mil::Scenario DelayedScenario(const std::string& plant, state_machine::ControlMode mode)
    {
        auto scenario = mil::Scenario{}.Plant(plant).Calibrated().BootsIn(mode);
        scenario.plant.dutyDelayPeriods = 1;
        return scenario;
    }

    float SpeedSwingAfterSettling(mil::ModelInTheLoop& mil)
    {
        constexpr int samples{ 1000 };
        const auto speed = [&mil]()
        {
            return mil.Drive().Model().Mechanics().Speed().Value();
        };

        mil.Run(std::chrono::milliseconds(200));
        auto lowest = speed();
        auto highest = lowest;
        for (int sample = 0; sample != samples; ++sample)
        {
            mil.Run(std::chrono::microseconds(100));
            lowest = std::min(lowest, speed());
            highest = std::max(highest, speed());
        }

        return highest - lowest;
    }
}

TEST(TestTuningLimits, no_stored_speed_bandwidth_makes_the_speed_loop_oscillate)
{
    for (const auto& plant : { std::string{ "teknic" }, std::string{ "anaheim" } })
        for (const auto algorithm : { foc::SpeedAlgorithm::pid, foc::SpeedAlgorithm::lqi, foc::SpeedAlgorithm::adrc, foc::SpeedAlgorithm::twoDof })
            for (const auto bandwidth : { 499.0f, 999.0f, foc::CommandLimits::maxSpeedBandwidth })
            {
                SCOPED_TRACE(::testing::Message() << plant << " law=" << static_cast<int>(algorithm) << " bandwidth=" << bandwidth);
                auto scenario = DelayedScenario(plant, state_machine::ControlMode::speed).SpeedLoop(algorithm);
                scenario.nvm.config.speedLoop.bandwidth = bandwidth;
                mil::ModelInTheLoop mil{ scenario };
                ASSERT_TRUE(mil.Align());
                ASSERT_TRUE(mil.Enable());
                ASSERT_TRUE(mil.SetSpeed(10.0f));

                const auto swing = SpeedSwingAfterSettling(mil);
                std::fprintf(stderr, "[METRIC] mil tuning speed plant=%s law=%d bandwidth=%.0f swing=%.3f\n", plant.c_str(), static_cast<int>(algorithm), bandwidth, swing);
                EXPECT_LT(swing, 1.0f);
            }
}

TEST(TestTuningLimits, no_stored_position_bandwidth_makes_the_position_loop_oscillate)
{
    for (const auto& plant : { std::string{ "teknic" }, std::string{ "anaheim" } })
        for (const auto algorithm : { foc::PositionAlgorithm::pid, foc::PositionAlgorithm::cascadeP, foc::PositionAlgorithm::lqr, foc::PositionAlgorithm::lqi, foc::PositionAlgorithm::twoDof })
            for (const auto bandwidth : { 199.0f, 300.0f, foc::CommandLimits::maxPositionBandwidth })
            {
                SCOPED_TRACE(::testing::Message() << plant << " law=" << static_cast<int>(algorithm) << " bandwidth=" << bandwidth);
                auto scenario = DelayedScenario(plant, state_machine::ControlMode::position).PositionLoop(algorithm);
                scenario.nvm.config.positionLoop.bandwidth = bandwidth;
                mil::ModelInTheLoop mil{ scenario };
                ASSERT_TRUE(mil.Align());
                ASSERT_TRUE(mil.Enable());
                ASSERT_TRUE(mil.SetPosition(0.5f));

                const auto swing = SpeedSwingAfterSettling(mil);
                std::fprintf(stderr, "[METRIC] mil tuning position plant=%s law=%d bandwidth=%.0f swing=%.3f\n", plant.c_str(), static_cast<int>(algorithm), bandwidth, swing);
                EXPECT_LT(swing, 1.0f);
            }
}
