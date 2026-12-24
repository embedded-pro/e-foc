#include "core/foc/speed_loop/PidSpeedController.hpp"
#include "core/foc/speed_loop/SpeedPlantModel.hpp"
#include "numerical/math/Math.hpp"
#include <algorithm>

namespace foc
{
    bool PidSpeedController::Configure(const MechanicalModelParameters& motorParameters)
    {
        parameters = motorParameters;
        return ApplyGains();
    }

    bool PidSpeedController::SetTunings(const SpeedLoopTunings& tunings)
    {
        bandwidth = tunings.bandwidth;
        return ApplyGains();
    }

    void PidSpeedController::Reset()
    {
        speedPid.Reset();
    }

    void PidSpeedController::TakeOver(const SpeedControlContext&, Ampere current)
    {
        Reset();
        if (AreMechanicalParametersValid(parameters))
            speedPid.SetPreviousOutput(current.Value() / parameters.maxCurrent.Value());
    }

    foc::Ampere PidSpeedController::Compute(const SpeedControlContext& context)
    {
        speedPid.SetPoint(context.reference.Value());

        const auto demanded = speedPid.Process(context.measured.Value()) * parameters.maxCurrent.Value();
        const auto current = LimitToCurrentEnvelope(demanded, std::min(parameters.maxCurrent, context.currentLimit));
        if (math::Abs(demanded) > context.currentLimit.Value())
            speedPid.SetPreviousOutput(current.Value() / parameters.maxCurrent.Value());

        return current;
    }

    bool PidSpeedController::ApplyGains()
    {
        if (!AreMechanicalParametersValid(parameters))
        {
            speedPid.SetTunings({ 0.0f, 0.0f, 0.0f });
            speedPid.Reset();
            return false;
        }

        const auto inertia = parameters.inertia.Value();
        const auto scale = 1.0f / parameters.maxCurrent.Value();
        const auto kp = 2.0f * inertia * bandwidth / parameters.torqueConstant.Value();
        const auto integralZero = std::max(parameters.viscousFriction.Value() / inertia, bandwidth / 4.0f);
        const auto ki = kp * integralZero * OuterSamplePeriod(parameters.samplingFrequency);

        speedPid.SetTunings({ kp * scale, ki * scale, 0.0f });
        return true;
    }
}
