#pragma once

#include "core/foc/speed_loop/SpeedController.hpp"
#include "numerical/robust_control/ActiveDisturbanceRejection.hpp"

namespace foc
{
    class AdrcSpeedController
    {
    public:
        static constexpr SpeedAlgorithm algorithm{ SpeedAlgorithm::adrc };

        bool Configure(const MechanicalModelParameters& motorParameters);
        bool SetTunings(const SpeedLoopTunings& tunings);
        void Reset();
        void TakeOver(const SpeedControlContext& context, Ampere current);

        foc::Ampere Compute(const SpeedControlContext& context);

    private:
        using SpeedAdrc = robust_control::ActiveDisturbanceRejectionControl<float, 1>;

        static SpeedAdrc Inert();
        bool IsDesignable() const;
        float ObserverBandwidth() const;
        bool Construct();

        MechanicalModelParameters parameters{};
        float bandwidth{ SpeedLoopTunings{}.bandwidth };
        float observerBandwidthRatio{ SpeedLoopTunings{}.observerBandwidthRatio };
        float lastApplied{ 0.0f };
        SpeedAdrc adrc{ Inert() };
    };

    static_assert(SpeedController<AdrcSpeedController>);
}
