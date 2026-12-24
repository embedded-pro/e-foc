#pragma once

#include "core/foc/transforms/TransformsClarkePark.hpp"
#include "core/platform_abstraction/interfaces/Drivers.hpp"
#include "core/services/alignment/MotorAlignment.hpp"
#include "infra/timer/Timer.hpp"
#include "infra/util/AutoResetFunction.hpp"
#include "infra/util/SharedPtr.hpp"
#include <cstdint>

namespace services
{
    class MotorAlignmentImpl
        : public MotorAlignment
        , public infra::EnableSharedFromThis<MotorAlignmentImpl>
    {
    public:
        MotorAlignmentImpl(drivers::ThreePhaseInverter& driver, drivers::Encoder& encoder);

        void ForceAlignment(std::size_t polePairs, const AlignmentConfig& config, const infra::Function<void(std::optional<foc::Radians>)>& onDone) override;
        void Abort() override;
        Failure LastFailure() const override;

    private:
        void ApplyAlignmentVoltage();
        void OutputVector(float electricalAngle);
        void BeginFinalHold();
        bool CountsSettlement() const;
        bool FollowedField() const;
        void CalculateAlignmentOffset();
        void ProcessPosition(const foc::PhaseCurrents& currents);
        void DetectSettlement(float positionChange, const foc::PhaseCurrents& currents);
        void EndUnsettledHold();
        void Settle();
        void Decide();
        bool CarriesNoCurrent() const;
        bool Missing(float measured, float finalCurrent, float starting, float risen) const;
        std::optional<float> ExpectedPhaseACurrent() const;
        float SettledShareOfFinalCurrent() const;
        void FailToConverge();
        void Finish(std::optional<foc::Radians> result);
        void Complete(std::optional<foc::Radians> result);

        constexpr static uint8_t neutralDuty = 50;
        constexpr static float alignmentAngle = 0.0f;
        constexpr static float missingFraction = 0.25f;
        constexpr static float minimumFollow = 0.5f;
        constexpr static float maximumFollow = 1.5f;

        drivers::ThreePhaseInverter& driver;
        drivers::Encoder& encoder;
        [[no_unique_address]] foc::ClarkePark transforms;
        AlignmentConfig alignmentConfig;
        std::size_t polePairs = 1;
        std::size_t currentSampleIndex = 0;
        std::size_t settledEndSample = 0;
        std::size_t consecutiveSettledSamples = 0;
        foc::Radians previousPosition{ 0.0f };
        foc::Radians alignedPosition{ 0.0f };

        struct PhaseValues
        {
            float a{ 0.0f };
            float b{ 0.0f };
            float c{ 0.0f };

            void Add(const foc::PhaseCurrents& currents);
        };

        struct Hold
        {
            bool first{ false };
            std::size_t samples = 0;
            foc::Radians firstPosition{ 0.0f };
            PhaseValues sums;
            std::size_t summed = 0;
            bool unsettled{ false };
        };

        PhaseValues settledSums;
        PhaseValues startingCurrents;
        Failure failure{ Failure::none };
        Hold hold;
        std::optional<foc::Radians> outcome;
        infra::AutoResetFunction<void(std::optional<foc::Radians>)> onAlignmentDone;
        infra::TimerSingleShot timeoutTimer;
        uint32_t run{ 0 };
        bool finishing{ false };
    };
}
