#include "core/foc/speed_loop/LqiSpeedController.hpp"
#include "core/foc/speed_loop/SpeedPlantModel.hpp"
#include "numerical/math/LinearTimeInvariant.hpp"
#include "numerical/math/Math.hpp"
#include <algorithm>

namespace
{
    using SpeedPlant = math::LinearTimeInvariant<float, 1, 1, 1>;
}

namespace foc
{
    bool LqiSpeedController::IsDesignFeasible(const MechanicalModelParameters& parameters, const SpeedLoopTunings& tunings)
    {
        return Solve(parameters, tunings).has_value();
    }

    bool LqiSpeedController::Configure(const MechanicalModelParameters& motorParameters)
    {
        parameters = motorParameters;
        return Construct();
    }

    bool LqiSpeedController::SetTunings(const SpeedLoopTunings& controllerTunings)
    {
        tunings = controllerTunings;
        return Construct();
    }

    void LqiSpeedController::Reset()
    {
        lqi.Reset();
    }

    void LqiSpeedController::TakeOver(const SpeedControlContext& context, Ampere current)
    {
        Reset();

        const auto integralGain = lqi.GetGainIntegral().at(0, 0);
        if (!(math::Abs(integralGain) > 0.0f))
            return;

        const SpeedLqi::StateVector state{ context.measured.Value() };
        const SpeedLqi::OutputVector none{ 0.0f };
        const auto excess = lqi.ComputeControl(state, none, none).at(0, 0) - current.Value() / parameters.maxCurrent.Value();
        lqi.ComputeControl(state, SpeedLqi::OutputVector{ excess / integralGain }, none);
    }

    foc::Ampere LqiSpeedController::Compute(const SpeedControlContext& context)
    {
        const SpeedLqi::StateVector state{ context.measured.Value() };
        const SpeedLqi::OutputVector measured{ context.measured.Value() };
        const SpeedLqi::OutputVector reference{ context.reference.Value() };

        const auto demanded = lqi.ComputeControl(state, reference, measured).at(0, 0) * parameters.maxCurrent.Value();
        const auto current = LimitToCurrentEnvelope(demanded, std::min(parameters.maxCurrent, context.currentLimit));

        if (math::Abs(demanded) > math::Abs(current.Value()))
        {
            const auto excess = (demanded - current.Value()) / parameters.maxCurrent.Value();
            const auto error = context.reference.Value() - context.measured.Value();
            // Hold the integral while the error drives further out; else set it to put the command on the limit
            const auto correction = error * excess > 0.0f ? -error : excess / lqi.GetGainIntegral().at(0, 0);
            lqi.ComputeControl(state, SpeedLqi::OutputVector{ context.measured.Value() + correction }, measured);
        }

        return current;
    }

    LqiSpeedController::SpeedLqi LqiSpeedController::Inert()
    {
        return { SpeedLqi::GainStateMatrix{ 0.0f }, SpeedLqi::GainIntegralMatrix{ 0.0f }, 1.0f };
    }

    std::optional<LqiSpeedController::SpeedLqi> LqiSpeedController::Solve(const MechanicalModelParameters& parameters, const SpeedLoopTunings& tunings)
    {
        if (!AreMechanicalParametersValid(parameters))
            return std::nullopt;

        const auto plant = SpeedPlantModel::FromParameters(parameters);

        const math::SquareMatrix<float, 2> stateWeight{
            { tunings.speedErrorWeight, 0.0f },
            { 0.0f, tunings.integralWeight }
        };

        const auto stateMatrix = SpeedPlant::StateMatrix{ plant.ad };
        const auto normalizedInputGain = plant.bd * parameters.maxCurrent.Value();
        const auto inputMatrix = SpeedPlant::InputMatrix{ normalizedInputGain };
        const auto model = SpeedPlant::WithFullStateOutput(stateMatrix, inputMatrix);

        const math::SquareMatrix<float, 1> inputWeight{
            NormalizedEffortWeight(tunings.bandwidth, parameters.samplingFrequency) * normalizedInputGain * normalizedInputGain
        };

        return SpeedLqi::TryCreate(model, stateWeight, inputWeight, 1.0f);
    }

    bool LqiSpeedController::Construct()
    {
        auto solved = Solve(parameters, tunings);
        lqi = solved ? *solved : Inert();
        return solved.has_value();
    }
}
