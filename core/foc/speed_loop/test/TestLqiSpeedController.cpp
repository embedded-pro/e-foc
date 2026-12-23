#include "core/foc/speed_loop/LqiSpeedController.hpp"
#include "core/foc/speed_loop/SpeedPlantModel.hpp"
#include "e-foc-protocol/foc/CommandLimits.hpp"
#include <algorithm>
#include <gmock/gmock.h>

namespace
{
    constexpr float tolerance = 1e-4f;

    foc::MechanicalModelParameters ValidParameters()
    {
        return { foc::NewtonMeterSecondSquared{ 1.0e-4f }, foc::NewtonMeterSecondPerRadian{ 1.0e-4f },
            foc::NewtonMeter{ 0.05f }, foc::Ampere{ 10.0f }, hal::Hertz{ 1000 } };
    }

    foc::MechanicalModelParameters ReferenceMotorParameters()
    {
        return { foc::NewtonMeterSecondSquared{ 7.06e-6f }, foc::NewtonMeterSecondPerRadian{ 1.5e-5f },
            foc::NewtonMeter{ 0.0384f }, foc::Ampere{ 20.0f }, hal::Hertz{ 1000 } };
    }

    class TestLqiSpeedController
        : public ::testing::Test
    {
    public:
        float RunClosedLoop(float reference, std::size_t steps)
        {
            const auto plant = foc::SpeedPlantModel::FromParameters(ValidParameters());
            float speed{ 0.0f };

            for (std::size_t step = 0; step != steps; ++step)
            {
                auto current = controller.Compute({ foc::RadiansPerSecond{ speed }, foc::RadiansPerSecond{ reference } });
                speed = plant.ad * speed + plant.bd * current.Value();
            }

            return speed;
        }

        float RelativeOvershoot(float reference, std::size_t steps)
        {
            const auto plant = foc::SpeedPlantModel::FromParameters(ValidParameters());
            float speed{ 0.0f };
            float peak{ 0.0f };

            for (std::size_t step = 0; step != steps; ++step)
            {
                auto current = controller.Compute({ foc::RadiansPerSecond{ speed }, foc::RadiansPerSecond{ reference } });
                speed = plant.ad * speed + plant.bd * current.Value();
                peak = std::max(peak, speed);
            }

            return peak / reference - 1.0f;
        }

        float RelativeOvershootWithOneSampleActuationDelay(const foc::MechanicalModelParameters& parameters, float reference, std::size_t steps)
        {
            const auto plant = foc::SpeedPlantModel::FromParameters(parameters);
            float speed{ 0.0f };
            float peak{ 0.0f };
            float pendingCurrent{ 0.0f };

            for (std::size_t step = 0; step != steps; ++step)
            {
                auto current = controller.Compute({ foc::RadiansPerSecond{ speed }, foc::RadiansPerSecond{ reference } });
                speed = plant.ad * speed + plant.bd * pendingCurrent;
                pendingCurrent = current.Value();
                peak = std::max(peak, speed);
            }

            return peak / reference - 1.0f;
        }

        float PeakSpeedAtZeroReference(std::size_t steps)
        {
            const auto plant = foc::SpeedPlantModel::FromParameters(ValidParameters());
            float speed{ 0.0f };
            float peak{ 0.0f };

            for (std::size_t step = 0; step != steps; ++step)
            {
                auto current = controller.Compute({ foc::RadiansPerSecond{ speed }, foc::RadiansPerSecond{ 0.0f } });
                speed = plant.ad * speed + plant.bd * current.Value();
                peak = std::max(peak, speed);
            }

            return peak;
        }

        foc::LqiSpeedController controller;
    };
}

TEST_F(TestLqiSpeedController, unconfigured_controller_outputs_zero)
{
    auto output = controller.Compute({ foc::RadiansPerSecond{ 0.0f }, foc::RadiansPerSecond{ 10.0f } });

    EXPECT_NEAR(output.Value(), 0.0f, tolerance);
}

TEST_F(TestLqiSpeedController, positive_error_produces_positive_current)
{
    controller.Configure(ValidParameters());

    auto output = controller.Compute({ foc::RadiansPerSecond{ 0.0f }, foc::RadiansPerSecond{ 10.0f } });

    EXPECT_GT(output.Value(), 0.0f);
}

TEST_F(TestLqiSpeedController, higher_bandwidth_produces_a_stronger_response)
{
    const auto parameters = ValidParameters();
    controller.Configure(parameters);
    auto slow = controller.Compute({ foc::RadiansPerSecond{ 0.0f }, foc::RadiansPerSecond{ 1.0f } });

    foc::LqiSpeedController fast;
    fast.Configure(parameters);
    fast.SetTunings({ 2.0f * foc::SpeedLoopTunings{}.bandwidth, foc::SpeedLoopTunings{}.speedErrorWeight,
        foc::SpeedLoopTunings{}.integralWeight, foc::SpeedLoopTunings{}.observerBandwidthRatio,
        foc::SpeedLoopTunings{}.referenceTimeConstant });

    EXPECT_GT(fast.Compute({ foc::RadiansPerSecond{ 0.0f }, foc::RadiansPerSecond{ 1.0f } }).Value(), slow.Value());
}

TEST_F(TestLqiSpeedController, integral_action_removes_steady_state_error)
{
    controller.Configure(ValidParameters());

    EXPECT_NEAR(RunClosedLoop(50.0f, 20000), 50.0f, 0.5f);
}

TEST_F(TestLqiSpeedController, output_stays_inside_the_current_envelope)
{
    controller.Configure(ValidParameters());

    auto output = controller.Compute({ foc::RadiansPerSecond{ 0.0f }, foc::RadiansPerSecond{ 1.0e6f } });

    EXPECT_NEAR(output.Value(), ValidParameters().maxCurrent.Value(), tolerance);
}

TEST_F(TestLqiSpeedController, output_stays_inside_the_current_envelope_in_the_negative_direction)
{
    controller.Configure(ValidParameters());

    auto output = controller.Compute({ foc::RadiansPerSecond{ 0.0f }, foc::RadiansPerSecond{ -1.0e6f } });

    EXPECT_NEAR(output.Value(), -ValidParameters().maxCurrent.Value(), tolerance);
}

TEST_F(TestLqiSpeedController, a_reference_reversal_after_positive_saturation_recovers_within_one_sample)
{
    controller.Configure(ValidParameters());

    const foc::SpeedControlContext saturating{ foc::RadiansPerSecond{ 0.0f }, foc::RadiansPerSecond{ 1.0e4f } };
    for (std::size_t step = 0; step != 200; ++step)
        controller.Compute(saturating);

    auto output = controller.Compute({ foc::RadiansPerSecond{ 0.0f }, foc::RadiansPerSecond{ -1.0e4f } });

    EXPECT_LT(output.Value(), 0.0f);
}

TEST_F(TestLqiSpeedController, saturation_freezes_the_integrator)
{
    controller.Configure(ValidParameters());

    const auto plant = foc::SpeedPlantModel::FromParameters(ValidParameters());
    float speed{ 0.0f };
    float peak{ 0.0f };

    for (std::size_t step = 0; step != 5000; ++step)
    {
        auto current = controller.Compute({ foc::RadiansPerSecond{ speed }, foc::RadiansPerSecond{ 2000.0f } });
        speed = plant.ad * speed + plant.bd * current.Value();
        peak = std::max(peak, speed);
    }

    EXPECT_LT(peak, 2200.0f);
    EXPECT_NEAR(speed, 2000.0f, 1.0f);
}

TEST_F(TestLqiSpeedController, a_saturated_sample_leaves_the_integral_state_untouched)
{
    controller.Configure(ValidParameters());

    const foc::SpeedControlContext saturating{ foc::RadiansPerSecond{ 0.0f }, foc::RadiansPerSecond{ 1.0e4f } };
    auto first = controller.Compute(saturating);

    for (std::size_t step = 0; step != 50; ++step)
        EXPECT_NEAR(controller.Compute(saturating).Value(), first.Value(), tolerance);

    auto released = controller.Compute({ foc::RadiansPerSecond{ 0.0f }, foc::RadiansPerSecond{ 0.0f } });

    EXPECT_NEAR(released.Value(), 0.0f, tolerance);
}

TEST_F(TestLqiSpeedController, a_reversed_command_leaves_saturation_while_the_shaft_is_held)
{
    controller.Configure(ValidParameters());
    RunClosedLoop(300.0f, 2000);

    const foc::RadiansPerSecond held{ 0.0f };
    for (std::size_t step = 0; step != 50; ++step)
        controller.Compute({ held, foc::RadiansPerSecond{ 300.0f } });

    auto output = controller.Compute({ held, foc::RadiansPerSecond{ -100.0f } });
    for (std::size_t step = 0; step != 100; ++step)
        output = controller.Compute({ held, foc::RadiansPerSecond{ -100.0f } });

    EXPECT_LT(output.Value(), 0.0f);
}

TEST_F(TestLqiSpeedController, a_shaft_released_at_zero_reference_does_not_run_away)
{
    controller.Configure(ValidParameters());
    RunClosedLoop(300.0f, 2000);

    for (std::size_t step = 0; step != 50; ++step)
        controller.Compute({ foc::RadiansPerSecond{ 0.0f }, foc::RadiansPerSecond{ 300.0f } });
    controller.Compute({ foc::RadiansPerSecond{ 0.0f }, foc::RadiansPerSecond{ 0.0f } });

    EXPECT_LT(PeakSpeedAtZeroReference(500), 30.0f);
}

TEST_F(TestLqiSpeedController, a_saturating_step_overshoots_no_more_than_a_linear_one)
{
    controller.Configure(ValidParameters());
    const auto saturated = RelativeOvershoot(2000.0f, 5000);

    controller.Reset();
    const auto linear = RelativeOvershoot(1.0f, 5000);

    EXPECT_LE(saturated, linear + 1.0e-3f);
}

TEST_F(TestLqiSpeedController, a_step_from_rest_stays_bounded_with_one_sample_of_actuation_delay)
{
    const auto parameters = ReferenceMotorParameters();
    controller.Configure(parameters);

    const auto overshoot = RelativeOvershootWithOneSampleActuationDelay(parameters, 20.0f, 800);

    EXPECT_LT(overshoot, 0.5f);
}

TEST_F(TestLqiSpeedController, reset_clears_the_integrator)
{
    controller.Configure(ValidParameters());
    RunClosedLoop(50.0f, 1000);

    controller.Reset();
    auto output = controller.Compute({ foc::RadiansPerSecond{ 0.0f }, foc::RadiansPerSecond{ 0.0f } });

    EXPECT_NEAR(output.Value(), 0.0f, tolerance);
}

TEST_F(TestLqiSpeedController, invalid_parameters_leave_the_controller_inert)
{
    controller.Configure({ foc::NewtonMeterSecondSquared{ 0.0f }, foc::NewtonMeterSecondPerRadian{ 0.0f },
        foc::NewtonMeter{ 0.0f }, foc::Ampere{ 0.0f }, hal::Hertz{ 0 } });

    auto output = controller.Compute({ foc::RadiansPerSecond{ 0.0f }, foc::RadiansPerSecond{ 10.0f } });

    EXPECT_NEAR(output.Value(), 0.0f, tolerance);
}

TEST_F(TestLqiSpeedController, the_default_settings_converge_for_both_reference_plants)
{
    EXPECT_TRUE(foc::LqiSpeedController::IsDesignFeasible(ValidParameters(), foc::SpeedLoopTunings{}));
    EXPECT_TRUE(foc::LqiSpeedController::IsDesignFeasible(ReferenceMotorParameters(), foc::SpeedLoopTunings{}));
}

TEST_F(TestLqiSpeedController, a_design_that_does_not_converge_is_refused_and_leaves_the_law_inert)
{
    auto tunings = foc::SpeedLoopTunings{};
    tunings.bandwidth = foc::CommandLimits::minBandwidth;

    EXPECT_FALSE(foc::LqiSpeedController::IsDesignFeasible(ValidParameters(), tunings));

    controller.Configure(ValidParameters());
    EXPECT_FALSE(controller.SetTunings(tunings));
    EXPECT_NEAR(controller.Compute({ foc::RadiansPerSecond{ 0.0f }, foc::RadiansPerSecond{ 100.0f } }).Value(), 0.0f, tolerance);
}

TEST_F(TestLqiSpeedController, a_design_without_mechanics_is_infeasible_and_leaves_the_law_inert)
{
    EXPECT_FALSE(foc::LqiSpeedController::IsDesignFeasible(foc::MechanicalModelParameters{}, foc::SpeedLoopTunings{}));
    EXPECT_FALSE(controller.Configure(foc::MechanicalModelParameters{}));

    EXPECT_NEAR(controller.Compute({ foc::RadiansPerSecond{ 0.0f }, foc::RadiansPerSecond{ 100.0f } }).Value(), 0.0f, tolerance);
}
