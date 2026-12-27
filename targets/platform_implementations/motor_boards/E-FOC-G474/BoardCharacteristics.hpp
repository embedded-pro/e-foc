#pragma once

#include <cstdint>

namespace application
{
    struct BoardCharacteristics
    {
        static constexpr float voltageToVolts{ 21.0f };
        // Below 56.7 V, where the bus surge clamp may start to conduct
        static constexpr float overvoltageThresholdVolts{ 54.0f };
        // The bus also feeds the gate driver's 12 V rail; 18 V keeps that rail in regulation
        static constexpr float undervoltageThresholdVolts{ 18.0f };

        static constexpr float voltageToCurrent{ 5.0f };
        static constexpr float ratedCurrentAmps{ 5.0f };
        // 80 % of the +8.25 A that a mid-rail biased 5 A/V sense spans on a 3.3 V ADC
        static constexpr float overcurrentThresholdAmps{ 6.6f };
        static constexpr float maxCurrentSupportedAmps{ ratedCurrentAmps };
        static_assert(maxCurrentSupportedAmps < overcurrentThresholdAmps);
        // The sensor reads up to 48 K below the hottest junction: full rating needs 71 °C, and 77 °C means 125 °C
        static constexpr float powerStageDeratingStartCelsius{ 71.0f };
        static constexpr float powerStageLimitCelsius{ 77.0f };
        // Above this duty the low-side window at the PWM centre is too short for a shunt to read.
        static constexpr uint32_t maxReadableDutyPercent{ 70 };
        // The bootstrap charges only while the low side conducts, so no leg stays at full duty.
        static constexpr uint32_t maxDutyPercent{ 95 };
        // Zero until measured: no dead-time compensation
        static constexpr uint32_t measuredDeadBandNanoseconds{ 0 };
        static constexpr uint32_t effectiveDeadTimeNanoseconds{ 0 };
        static constexpr float deadTimeKneeAmps{ 0.0f };

        static constexpr float AdcToVoltsFactor(float adcReferenceVoltage, float adcResolution)
        {
            return (adcReferenceVoltage / adcResolution) * voltageToVolts;
        }

        static constexpr float AdcToAmpereSlope(float adcReferenceVoltage, float adcResolution)
        {
            return (adcReferenceVoltage / adcResolution) * voltageToCurrent;
        }

        static constexpr float AdcToAmpereOffset(float adcReferenceVoltage)
        {
            return -(adcReferenceVoltage / 2.0f) * voltageToCurrent;
        }

        static constexpr uint16_t OvervoltageThresholdCounts(float adcReferenceVoltage, float adcResolution)
        {
            return static_cast<uint16_t>((overvoltageThresholdVolts / (adcReferenceVoltage * voltageToVolts)) * (adcResolution - 1.0f));
        }

        static constexpr uint16_t UndervoltageThresholdCounts(float adcReferenceVoltage, float adcResolution)
        {
            return static_cast<uint16_t>((undervoltageThresholdVolts / (adcReferenceVoltage * voltageToVolts)) * (adcResolution - 1.0f));
        }

        // CUR_TOTAL is biased to mid-rail like the phase currents, so zero current reads half scale
        static constexpr uint16_t OvercurrentThresholdCounts(float adcReferenceVoltage, float adcResolution)
        {
            return static_cast<uint16_t>((0.5f + overcurrentThresholdAmps / (adcReferenceVoltage * voltageToCurrent)) * (adcResolution - 1.0f));
        }
    };

    static_assert(BoardCharacteristics::OvervoltageThresholdCounts(3.3f, 4096.0f) == 3190u, "E-FOC-G474 overvoltage threshold mismatch");
    static_assert(BoardCharacteristics::OvercurrentThresholdCounts(3.3f, 4096.0f) == 3685u, "E-FOC-G474 overcurrent threshold mismatch");
    static_assert(BoardCharacteristics::UndervoltageThresholdCounts(3.3f, 4096.0f) == 1063u, "E-FOC-G474 undervoltage threshold mismatch");
}
