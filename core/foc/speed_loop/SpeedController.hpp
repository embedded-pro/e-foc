#pragma once

#include "core/foc/interfaces/Algorithms.hpp"
#include "core/foc/interfaces/LoopTunings.hpp"
#include "core/foc/interfaces/MotorModel.hpp"
#include "e-foc-protocol/foc/Units.hpp"
#include <concepts>
#include <limits>

namespace foc
{
    struct SpeedControlContext
    {
        RadiansPerSecond measured{ 0.0f };
        RadiansPerSecond reference{ 0.0f };
        // Runtime limit, for instance from thermal derating; each law also keeps to the rated current it is configured with
        Ampere currentLimit{ std::numeric_limits<float>::max() };
    };

    template<typename T>
    concept SpeedController = requires(T controller,
        const MechanicalModelParameters& parameters,
        const SpeedLoopTunings& tunings,
        const SpeedControlContext& context,
        Ampere current) {
        { T::algorithm } -> std::convertible_to<SpeedAlgorithm>;
        { controller.Configure(parameters) } -> std::same_as<bool>;
        { controller.SetTunings(tunings) } -> std::same_as<bool>;
        { controller.Reset() } -> std::same_as<void>;
        { controller.TakeOver(context, current) } -> std::same_as<void>;
        { controller.Compute(context) } -> std::same_as<Ampere>;
    };
}
