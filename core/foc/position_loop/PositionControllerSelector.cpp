#include "core/foc/position_loop/PositionControllerSelector.hpp"
#include "core/foc/interfaces/LoopTunings.hpp"
#include "core/foc/speed_loop/SpeedPlantModel.hpp"

namespace foc
{
    namespace
    {
        // rad per outer sample
        constexpr float maxBandwidth = 0.2f;
    }

    bool PositionControllerTraits::IsSelectable(PositionAlgorithm algorithm, const MechanicalModelParameters& parameters, const PositionLoopTunings& tunings)
    {
        if (!IsWithinSampleRate(tunings.bandwidth, parameters.samplingFrequency, maxBandwidth))
            return false;

        switch (algorithm)
        {
            case PositionAlgorithm::lqr:
                return LqrPositionController::IsDesignFeasible(parameters, tunings);
            case PositionAlgorithm::lqi:
                return LqiPositionController::IsDesignFeasible(parameters, tunings);
            default:
                return true;
        }
    }

    SelectResult PositionControllerSelector::Select(PositionAlgorithm algorithm)
    {
        using enum PositionAlgorithm;

        switch (algorithm)
        {
            case pid:
                return Select<PidPositionController>();
            case cascadeP:
                return Select<CascadePPositionController>();
            case lqr:
                return Select<LqrPositionController>();
            case lqi:
                return Select<LqiPositionController>();
            case twoDof:
                return Select<TwoDofPositionController>();
            default:
                return SelectResult::invalidAlgorithm;
        }
    }
}
