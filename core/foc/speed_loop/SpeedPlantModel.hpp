#pragma once

#include "core/foc/interfaces/MotorModel.hpp"
#include "numerical/math/CompilerOptimizations.hpp"
#include <algorithm>

namespace foc
{
    struct SpeedPlantModel
    {
        float ad{ 1.0f };
        float bd{ 0.0f };

        static SpeedPlantModel FromParameters(const MechanicalModelParameters& parameters);
    };

    bool AreMechanicalParametersValid(const MechanicalModelParameters& parameters);
    float OuterSamplePeriod(hal::Hertz samplingFrequency);
    bool IsWithinSampleRate(float bandwidth, hal::Hertz samplingFrequency, float limitPerSample);
    float PlantInputGain(const MechanicalModelParameters& parameters);
    float NormalizedEffortWeight(float bandwidth, hal::Hertz samplingFrequency);

    ALWAYS_INLINE_HOT foc::Ampere LimitToCurrentEnvelope(float current, foc::Ampere maxCurrent)
    {
        const auto limit = maxCurrent.Value();

        return foc::Ampere{ std::clamp(current, -limit, limit) };
    }
}
