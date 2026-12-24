#include "integration_tests/model_in_the_loop/test/TestSupport.hpp"
#include <array>
#include <gtest/gtest.h>
#include <utility>

namespace
{
    using mil::currentLoop;
    using mil::positionLoop;
    using mil::speedLoop;
    using mil::StepRow;

    mil::Scenario Board()
    {
        auto scenario = mil::Scenario{}.Plant("bench");
        sil::DescribeBoardPwmUpdate(scenario.plant);
        sil::DescribeBenchPowerStage(scenario.plant);
        sil::DescribeBenchDeadTimeCompensation(scenario.plant);
        sil::DescribeBenchCurrentSense(scenario.plant);
        return scenario;
    }

    mil::Scenario BoardWithRotorHeld()
    {
        auto scenario = Board();
        scenario.plant.shaftTurnRadians = 0.0001f;
        scenario.plant.shaftTurnMs = 1;
        return scenario;
    }
}

TEST(TestBoardPerformance, the_current_laws_step_to_0_5_A_on_a_held_rotor)
{
    static constexpr std::array<std::pair<foc::CurrentAlgorithm, StepRow>, 3> rows{ {
        { foc::CurrentAlgorithm::pid, { "board pid, rotor held", 0.5f, 10.0f, 1.5f, 10.0f, 2.0f, 8.0f, 0.015f } },
        { foc::CurrentAlgorithm::deadbeat, { "board deadbeat, rotor held", 0.5f, 30.0f, 0.3f, 35.0f, 0.2f, 27.0f, 0.015f } },
        { foc::CurrentAlgorithm::slidingMode, { "board sliding, rotor held", 0.5f, 25.0f, 0.4f, 40.0f, 0.2f, 20.0f, 0.015f } },
    } };

    for (const auto& [algorithm, row] : rows)
        mil::StepFromRest(BoardWithRotorHeld().CurrentLoop(algorithm), currentLoop, row);
}

TEST(TestBoardPerformance, the_decoupled_current_law_steps_to_0_5_A_on_a_free_rotor)
{
    mil::StepFromRest(Board().CurrentLoop(foc::CurrentAlgorithm::decoupledPid), currentLoop, { "board decoupled", 0.5f, 10.0f, 1.5f, 10.0f, 2.0f, 8.0f, 0.015f });
}

TEST(TestBoardPerformance, every_speed_law_steps_from_rest_to_20_rad_per_s)
{
    static constexpr std::array<std::pair<foc::SpeedAlgorithm, StepRow>, 4> rows{ {
        { foc::SpeedAlgorithm::pid, { "board pid", 20.0f, 10.0f, 40.0f, 15.0f, 12.0f, 2.5f, 0.05f } },
        { foc::SpeedAlgorithm::adrc, { "board adrc", 20.0f, 10.0f, 40.0f, 3.0f, 35.0f, 2.5f, 0.05f } },
        { foc::SpeedAlgorithm::twoDof, { "board twodof", 20.0f, 10.0f, 30.0f, 12.0f, 20.0f, 2.5f, 0.05f } },
        { foc::SpeedAlgorithm::lqi, { "board lqi", 20.0f, 10.0f, 30.0f, 3.0f, 25.0f, 2.5f, 0.05f } },
    } };

    for (const auto& [algorithm, row] : rows)
        mil::StepFromRest(Board().SpeedLoop(algorithm), speedLoop, row);
}

TEST(TestBoardPerformance, every_position_law_steps_from_rest_to_1_5_rad)
{
    static constexpr std::array<std::pair<foc::PositionAlgorithm, StepRow>, 5> rows{ {
        { foc::PositionAlgorithm::pid, { "board pid", 1.5f, 10.0f, 200.0f, 2.0f, 185.0f, 1.0f, 0.01f } },
        { foc::PositionAlgorithm::cascadeP, { "board cascadep", 1.5f, 10.0f, 180.0f, 2.0f, 165.0f, 0.5f, 0.005f } },
        { foc::PositionAlgorithm::lqr, { "board lqr", 1.5f, 10.0f, 40.0f, 5.0f, 30.0f, 0.5f, 0.005f } },
        { foc::PositionAlgorithm::lqi, { "board lqi", 1.5f, 10.0f, 60.0f, 35.0f, 20.0f, 0.5f, 0.005f } },
        { foc::PositionAlgorithm::twoDof, { "board twodof", 1.5f, 10.0f, 300.0f, 2.0f, 260.0f, 3.0f, 0.025f } },
    } };

    for (const auto& [algorithm, row] : rows)
        mil::StepFromRest(Board().PositionLoop(algorithm), positionLoop, row);
}
