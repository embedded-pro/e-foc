#include "core/foc/position_loop/LqrPositionController.hpp"
#include <algorithm>

namespace foc
{
    LqrPositionController::Design LqrPositionController::Inert()
    {
        return Design{ Design::GainMatrix{ { 0.0f, 0.0f } } };
    }

    std::optional<LqrPositionController::Design> LqrPositionController::Solve(const MechanicalModelParameters& parameters, const PositionLoopTunings& tunings)
    {
        if (!AreMechanicalParametersValid(parameters))
            return std::nullopt;

        const auto plant = PositionPlantModel::FromParameters(parameters);

        const Design::StateMatrix a{
            { 1.0f, 1.0f },
            { 0.0f, plant.speedDecay }
        };
        const Design::InputMatrix b{ { 0.0f }, { 1.0f } };
        const Design::StateMatrix q{
            { 1.0f, 0.0f },
            { 0.0f, WeightRatio(tunings.speedErrorWeight, tunings.positionErrorWeight) }
        };
        const Design::InputWeightMatrix r{ NormalizedEffortWeight(tunings.bandwidth, parameters.samplingFrequency) };

        return Design::TryCreate(a, b, q, r);
    }

    void LqrPositionController::Reset() const
    {
    }

    PositionOutput LqrPositionController::Compute(const PositionControlContext& context)
    {
        const auto deviation = -PositionDifference(context.reference, context.measured, context.direct);
        const auto scaledSpeed = (context.measuredSpeed.Value() - context.referenceSpeed.Value()) * SamplePeriod();
        const auto command = ControlDesign().ComputeControl(Design::StateVector{ deviation, scaledSpeed });
        const auto action = LimitToCurrentEnvelope(command.at(0, 0) * CurrentPerNormalizedInput(), std::min(MaxCurrent(), context.currentLimit)).Value();

        return { PositionOutputKind::currentReference, action };
    }
}
