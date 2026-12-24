#include "core/foc/position_loop/LqiPositionController.hpp"
#include <algorithm>

namespace foc
{
    LqiPositionController::Design LqiPositionController::Inert()
    {
        return Design{ Design::GainMatrix{ { 0.0f, 0.0f, 0.0f } } };
    }

    std::optional<LqiPositionController::Design> LqiPositionController::Solve(const MechanicalModelParameters& parameters, const PositionLoopTunings& tunings)
    {
        if (!AreMechanicalParametersValid(parameters))
            return std::nullopt;

        const auto plant = PositionPlantModel::FromParameters(parameters);

        const Design::StateMatrix a{
            { 1.0f, 1.0f, 0.0f },
            { 0.0f, 1.0f, 1.0f },
            { 0.0f, 0.0f, plant.speedDecay }
        };
        const Design::InputMatrix b{ { 0.0f }, { 0.0f }, { 1.0f } };
        const Design::StateMatrix q{
            { WeightRatio(tunings.integralWeight, tunings.positionErrorWeight), 0.0f, 0.0f },
            { 0.0f, 1.0f, 0.0f },
            { 0.0f, 0.0f, WeightRatio(tunings.speedErrorWeight, tunings.positionErrorWeight) }
        };
        const Design::InputWeightMatrix r{ NormalizedEffortWeight(tunings.bandwidth, parameters.samplingFrequency) };

        return Design::TryCreate(a, b, q, r);
    }

    void LqiPositionController::Reset()
    {
        accumulatedDeviation = 0.0f;
    }

    PositionOutput LqiPositionController::Compute(const PositionControlContext& context)
    {
        if (CurrentPerNormalizedInput() == 0.0f)
            return { PositionOutputKind::currentReference, 0.0f };

        const auto deviation = -PositionDifference(context.reference, context.measured, context.direct);
        const auto scaledSpeed = (context.measuredSpeed.Value() - context.referenceSpeed.Value()) * SamplePeriod();

        accumulatedDeviation += deviation;

        const auto command = ControlDesign().ComputeControl(Design::StateVector{ accumulatedDeviation, deviation, scaledSpeed });
        const auto unlimited = command.at(0, 0) * CurrentPerNormalizedInput();
        const auto limited = LimitToCurrentEnvelope(unlimited, std::min(MaxCurrent(), context.currentLimit));

        const auto excess = unlimited - limited.Value();
        // A negative deviation asks for more positive current: hold the integral only while it drives further out
        if (deviation * excess < 0.0f)
            accumulatedDeviation -= deviation;

        return { PositionOutputKind::currentReference, limited.Value() };
    }

    void LqiPositionController::OnDesignChanged()
    {
        accumulatedDeviation = 0.0f;
    }
}
