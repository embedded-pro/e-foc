#pragma once

#include "core/foc/interfaces/Algorithms.hpp"
#include "core/foc/position_loop/PositionController.hpp"
#include "core/foc/position_loop/PositionPlantModel.hpp"
#include <algorithm>
#include <numbers>

namespace foc
{
    class CascadePPositionController
    {
    public:
        static constexpr PositionAlgorithm algorithm{ PositionAlgorithm::cascadeP };

        bool Configure(const MechanicalModelParameters& motorParameters) const;
        bool SetTunings(const PositionLoopTunings& tunings);
        void Reset() const;

        OPTIMIZE_FOR_SPEED PositionOutput Compute(const PositionControlContext& context) const
        {
            const auto error = std::clamp(PositionDifference(context.reference, context.measured, context.direct), -maximumErrorInRadians, maximumErrorInRadians);

            return { PositionOutputKind::speedReference, error * gain + context.referenceSpeed.Value() };
        }

    private:
        static constexpr float maximumErrorInRadians{ std::numbers::pi_v<float> };

        float gain{ PositionLoopTunings{}.bandwidth };
    };

    static_assert(PositionController<CascadePPositionController>);
}
