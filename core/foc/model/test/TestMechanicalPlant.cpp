#include "core/foc/model/MechanicalPlant.hpp"
#include <algorithm>
#include <gtest/gtest.h>

namespace
{
    constexpr float samplePeriod{ 50e-6f };
    constexpr float tolerance{ 1e-6f };

    class TestMechanicalPlant
        : public ::testing::Test
    {
    protected:
        void Run(float electricalTorque, int steps)
        {
            for (int step = 0; step != steps; ++step)
            {
                plant.Step(electricalTorque, samplePeriod);
                lowestSpeed = std::min(lowestSpeed, plant.Speed().Value());
                highestSpeed = std::max(highestSpeed, plant.Speed().Value());
            }
        }

        foc::MechanicalPlant plant{ foc::KilogramMeterSquared{ 1e-5f }, foc::NewtonMeterSecondPerRadian{ 0.0f }, 4 };
        float lowestSpeed{ 0.0f };
        float highestSpeed{ 0.0f };
    };
}

TEST_F(TestMechanicalPlant, a_load_does_not_move_a_rotor_at_rest)
{
    plant.SetLoad(foc::NewtonMeter{ 0.05f });

    Run(0.0f, 1000);

    EXPECT_NEAR(lowestSpeed, 0.0f, tolerance);
    EXPECT_NEAR(highestSpeed, 0.0f, tolerance);
}

TEST_F(TestMechanicalPlant, a_torque_below_the_load_does_not_turn_the_rotor)
{
    plant.SetLoad(foc::NewtonMeter{ 0.05f });

    Run(0.04f, 1000);

    EXPECT_NEAR(plant.Speed().Value(), 0.0f, tolerance);
}

TEST_F(TestMechanicalPlant, a_load_stops_a_turning_rotor_without_reversing_it)
{
    Run(0.05f, 100);
    ASSERT_GT(plant.Speed().Value(), 1.0f);

    plant.SetLoad(foc::NewtonMeter{ 0.05f });
    Run(0.0f, 1000);

    EXPECT_NEAR(plant.Speed().Value(), 0.0f, tolerance);
    EXPECT_NEAR(lowestSpeed, 0.0f, tolerance);
}

TEST_F(TestMechanicalPlant, a_load_slows_the_rotor_equally_in_both_directions)
{
    plant.SetLoad(foc::NewtonMeter{ 0.02f });

    Run(0.05f, 100);
    const auto forward = plant.Speed().Value();
    plant.Reset();
    Run(-0.05f, 100);

    EXPECT_NEAR(forward, 0.03f * 100 * samplePeriod / 1e-5f, 1e-2f);
    EXPECT_NEAR(plant.Speed().Value(), -forward, 1e-2f);
}
