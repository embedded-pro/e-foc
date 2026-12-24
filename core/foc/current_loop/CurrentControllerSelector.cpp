#include "core/foc/current_loop/CurrentControllerSelector.hpp"
#include "core/foc/current_loop/CurrentPlantModel.hpp"
#include "numerical/math/Math.hpp"

namespace foc
{
    namespace
    {
        // With one period of duty delay the loop oscillates at a gain of 1 per sample
        constexpr float maxFeedbackBandwidth = 0.75f;
        constexpr float maxSlidingModeGain = 0.9f;

        bool AreTuningsStable(CurrentAlgorithm algorithm, hal::Hertz samplingFrequency, const CurrentLoopTunings& tunings)
        {
            if (algorithm == CurrentAlgorithm::deadbeat || samplingFrequency.Value() == 0)
                return true;

            const auto bandwidthPerSample = tunings.bandwidth * SamplePeriod(samplingFrequency);
            if (algorithm != CurrentAlgorithm::slidingMode)
                return bandwidthPerSample <= maxFeedbackBandwidth;

            const auto gainPerSample = 1.0f - math::Exp(-bandwidthPerSample) + tunings.switchingGain / tunings.boundaryLayer;
            return gainPerSample <= maxSlidingModeGain;
        }
    }

    bool CurrentControllerTraits::IsSelectable(CurrentAlgorithm algorithm, const MotorModelParameters& parameters, const CurrentLoopTunings& tunings)
    {
        if (!AreElectricalParametersValid(parameters) || !AreTuningsStable(algorithm, parameters.samplingFrequency, tunings))
            return false;

        const bool requiresFluxLinkage = algorithm == CurrentAlgorithm::decoupledPid || algorithm == CurrentAlgorithm::deadbeat;
        return !requiresFluxLinkage || parameters.fluxLinkage.Value() > 0.0f;
    }

    SelectResult CurrentControllerSelector::Select(CurrentAlgorithm algorithm)
    {
        using enum CurrentAlgorithm;

        switch (algorithm)
        {
            case pid:
                return Select<PidCurrentController>();
            case decoupledPid:
                return Select<DecoupledPidCurrentController>();
            case deadbeat:
                return Select<DeadbeatCurrentController>();
            case slidingMode:
                return Select<SlidingModeCurrentController>();
            default:
                return SelectResult::invalidAlgorithm;
        }
    }

    SelectResult CurrentControllerSelector::SetStableTunings(const CurrentLoopTunings& tunings)
    {
        if (!AreTuningsStable(Active(), ConfiguredParameters().samplingFrequency, tunings))
            return SelectResult::invalidParameters;

        SetTunings(tunings);

        return SelectResult::ok;
    }
}
