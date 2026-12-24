#include "e-foc-protocol/foc/CommandLimits.hpp"
#include "integration_tests/model_in_the_loop/test/TestSupport.hpp"
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <gtest/gtest.h>
#include <string>

namespace
{
    float CurrentSwingAfterStep(foc::CurrentAlgorithm algorithm, const std::string& plant, const services::CurrentLoopSettings& settings)
    {
        constexpr int controlPeriods{ 40 };
        constexpr std::chrono::microseconds controlPeriod{ 50 };

        auto scenario = mil::Scenario{}.Plant(plant).Calibrated().BootsIn(state_machine::ControlMode::torque).CurrentLoop(algorithm);
        scenario.plant.dutyDelayPeriods = 1;
        scenario.nvm.config.currentLoop = settings;
        mil::ModelInTheLoop mil{ scenario };
        EXPECT_TRUE(mil.Align());
        EXPECT_TRUE(mil.Enable());
        EXPECT_TRUE(mil.SetTorque(1.0f));

        const auto current = [&mil]()
        {
            return mil.Drive().Model().Electrical().LastDqCurrents().q;
        };

        mil.Run(std::chrono::milliseconds(6));
        auto lowest = current();
        auto highest = lowest;
        for (int period = 0; period != controlPeriods; ++period)
        {
            mil.Run(controlPeriod);
            lowest = std::min(lowest, current());
            highest = std::max(highest, current());
        }

        return highest - lowest;
    }
}

TEST(TestCurrentTuningLimits, no_stored_current_tuning_makes_the_current_loop_oscillate)
{
    using enum foc::CurrentAlgorithm;
    constexpr services::CurrentLoopSettings atMaximumBandwidth{ foc::CommandLimits::maxCurrentBandwidth, 0.2f, 0.5f };
    constexpr services::CurrentLoopSettings atFeedbackLimit{ 14990.0f, 0.2f, 0.5f };
    constexpr services::CurrentLoopSettings nearBoundaryLayer{ 6283.0f, 0.49f, 0.5f };
    constexpr services::CurrentLoopSettings atSlidingModeLimit{ 6283.0f, 0.31f, 0.5f };

    for (const auto& plant : { std::string{ "teknic" }, std::string{ "anaheim" } })
        for (const auto algorithm : { pid, decoupledPid, deadbeat, slidingMode })
            for (const auto& settings : { atMaximumBandwidth, atFeedbackLimit, nearBoundaryLayer, atSlidingModeLimit })
            {
                SCOPED_TRACE(::testing::Message() << plant << " law=" << static_cast<int>(algorithm) << " bandwidth=" << settings.bandwidth << " gain=" << settings.switchingGain);

                const auto swing = CurrentSwingAfterStep(algorithm, plant, settings);
                std::fprintf(stderr, "[METRIC] mil tuning current plant=%s law=%d bandwidth=%.0f gain=%.2f swing=%.3f\n", plant.c_str(), static_cast<int>(algorithm), settings.bandwidth, settings.switchingGain, swing);
                EXPECT_LT(swing, 0.05f);
            }
}
