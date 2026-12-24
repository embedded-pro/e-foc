#include "core/foc/speed_loop/SpeedControllerSelector.hpp"
#include "core/foc/speed_loop/SpeedPlantModel.hpp"

namespace foc
{
    namespace
    {
        // rad per outer sample
        constexpr float maxFeedbackBandwidth = 0.5f;
        constexpr float maxAdrcBandwidth = 1.0f;
    }

    bool SpeedControllerTraits::IsSelectable(SpeedAlgorithm algorithm, const MechanicalModelParameters& parameters, const SpeedLoopTunings& tunings)
    {
        switch (algorithm)
        {
            case SpeedAlgorithm::lqi:
                return LqiSpeedController::IsDesignFeasible(parameters, tunings);
            case SpeedAlgorithm::adrc:
                return AreMechanicalParametersValid(parameters) && IsWithinSampleRate(tunings.bandwidth, parameters.samplingFrequency, maxAdrcBandwidth);
            default:
                return IsWithinSampleRate(tunings.bandwidth, parameters.samplingFrequency, maxFeedbackBandwidth);
        }
    }

    SelectResult SpeedControllerSelector::Select(SpeedAlgorithm algorithm)
    {
        using enum SpeedAlgorithm;

        switch (algorithm)
        {
            case pid:
                return Select<PidSpeedController>();
            case lqi:
                return Select<LqiSpeedController>();
            case adrc:
                return Select<AdrcSpeedController>();
            case twoDof:
                return Select<TwoDofSpeedController>();
            default:
                return SelectResult::invalidAlgorithm;
        }
    }
}
