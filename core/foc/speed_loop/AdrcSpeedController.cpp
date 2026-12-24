#include "core/foc/speed_loop/AdrcSpeedController.hpp"
#include "core/foc/speed_loop/SpeedPlantModel.hpp"
#include <algorithm>

namespace
{
    // Toolbox asserts wo * Ts < 0.5 / Order; 0.4 stays under it and keeps both ESO poles real and damped
    constexpr float maxObserverBandwidthPerSample = 0.4f;
}

namespace foc
{
    bool AdrcSpeedController::Configure(const MechanicalModelParameters& motorParameters)
    {
        parameters = motorParameters;
        return Construct();
    }

    bool AdrcSpeedController::SetTunings(const SpeedLoopTunings& tunings)
    {
        bandwidth = tunings.bandwidth;
        observerBandwidthRatio = tunings.observerBandwidthRatio;
        return Construct();
    }

    void AdrcSpeedController::Reset()
    {
        adrc.Reset();
        lastApplied = 0.0f;
    }

    void AdrcSpeedController::TakeOver(const SpeedControlContext& context, Ampere current)
    {
        Reset();
        if (!IsDesignable())
            return;

        // One sample from a reset observer places both states: its output the disturbance, its input the speed
        const auto samplePeriod = OuterSamplePeriod(parameters.samplingFrequency);
        const auto observerGain = SpeedAdrc::ObserverGainFromBandwidth(ObserverBandwidth());
        const auto disturbance = -PlantInputGain(parameters) * current.Value();
        const auto output = disturbance / (samplePeriod * observerGain.at(1, 0));
        const auto acceleration = context.measured.Value() / samplePeriod - observerGain.at(0, 0) * output - disturbance;

        adrc.Compute(output, output, acceleration / PlantInputGain(parameters));
        lastApplied = current.Value();
    }

    foc::Ampere AdrcSpeedController::Compute(const SpeedControlContext& context)
    {
        const auto current = adrc.Compute(context.reference.Value(), context.measured.Value(), lastApplied);
        const auto applied = LimitToCurrentEnvelope(current, std::min(parameters.maxCurrent, context.currentLimit));
        lastApplied = applied.Value();

        return applied;
    }

    AdrcSpeedController::SpeedAdrc AdrcSpeedController::Inert()
    {
        return { 0.0f, 0.0f, 1.0f, 1.0f };
    }

    bool AdrcSpeedController::IsDesignable() const
    {
        return AreMechanicalParametersValid(parameters) && observerBandwidthRatio > 0.0f && bandwidth > 0.0f;
    }

    float AdrcSpeedController::ObserverBandwidth() const
    {
        return std::min(observerBandwidthRatio * bandwidth, maxObserverBandwidthPerSample / OuterSamplePeriod(parameters.samplingFrequency));
    }

    bool AdrcSpeedController::Construct()
    {
        if (!IsDesignable())
        {
            adrc = Inert();
            return false;
        }

        adrc = SpeedAdrc{ ObserverBandwidth(), bandwidth, PlantInputGain(parameters), OuterSamplePeriod(parameters.samplingFrequency) };
        return true;
    }
}
