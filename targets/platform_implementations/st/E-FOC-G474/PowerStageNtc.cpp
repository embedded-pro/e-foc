#include "targets/platform_implementations/st/E-FOC-G474/PowerStageNtc.hpp"
#include "core/platform_abstraction/NtcThermistor.hpp"
#include "hal_st/stm32fxxx/AnalogToDigitalPinStm.hpp"
#include "infra/util/ReallyAssert.hpp"

namespace application
{
    namespace
    {
        constexpr uint8_t converterIndex{ 2 };
        constexpr float converterResolution{ 4096.0f };
        constexpr uint32_t conversionTimeoutMilliseconds{ 10 };
    }

    PowerStageNtc::PowerStageNtc()
    {
        InitializeConverter();
        SelectChannel();
    }

    std::optional<foc::Celsius> PowerStageNtc::Temperature()
    {
        const NtcDivider divider{ .pullUpOhm = 10000.0f, .resistanceAt25CelsiusOhm = 10000.0f, .betaKelvin = 3435.0f, .lowest = foc::Celsius{ -40.0f }, .highest = foc::Celsius{ 125.0f } };

        const auto started = HAL_ADC_Start(&handle) == HAL_OK;
        const auto converted = started && HAL_ADC_PollForConversion(&handle, conversionTimeoutMilliseconds) == HAL_OK;
        const auto counts = HAL_ADC_GetValue(&handle);
        HAL_ADC_Stop(&handle);

        if (!converted)
            return std::nullopt;

        return NtcTemperature(static_cast<float>(counts) / converterResolution, divider);
    }

    void PowerStageNtc::InitializeConverter()
    {
        __HAL_RCC_ADC12_CLK_ENABLE();

        handle.Instance = ADC2;
        // Converters 1 and 2 share one prescaler
        handle.Init.ClockPrescaler = hal::AdcStm::Config{}.clockPrescaler;
        handle.Init.Resolution = ADC_RESOLUTION_12B;
        handle.Init.DataAlign = ADC_DATAALIGN_RIGHT;
        handle.Init.ScanConvMode = ADC_SCAN_DISABLE;
        handle.Init.EOCSelection = ADC_EOC_SINGLE_CONV;
        handle.Init.NbrOfConversion = 1;
        handle.Init.ExternalTrigConv = ADC_SOFTWARE_START;
        handle.Init.ExternalTrigConvEdge = ADC_EXTERNALTRIGCONVEDGE_NONE;
        handle.Init.Overrun = ADC_OVR_DATA_OVERWRITTEN;
        handle.Init.OversamplingMode = ENABLE;
        handle.Init.Oversampling.Ratio = ADC_OVERSAMPLING_RATIO_8;
        handle.Init.Oversampling.RightBitShift = ADC_RIGHTBITSHIFT_3;
        handle.Init.Oversampling.TriggeredMode = ADC_TRIGGEREDMODE_SINGLE_TRIGGER;
        handle.Init.Oversampling.OversamplingStopReset = ADC_REGOVERSAMPLING_CONTINUED_MODE;

        auto result = HAL_ADC_Init(&handle);
        really_assert(result == HAL_OK);
        result = HAL_ADCEx_Calibration_Start(&handle, ADC_SINGLE_ENDED);
        really_assert(result == HAL_OK);
    }

    void PowerStageNtc::SelectChannel()
    {
        ADC_ChannelConfTypeDef channel{};
        channel.Channel = analogPin.AdcChannel(converterIndex);
        channel.Rank = ADC_REGULAR_RANK_1;
        channel.SamplingTime = ADC_SAMPLETIME_247CYCLES_5;
        channel.SingleDiff = ADC_SINGLE_ENDED;
        channel.OffsetNumber = ADC_OFFSET_NONE;

        const auto result = HAL_ADC_ConfigChannel(&handle, &channel);
        really_assert(result == HAL_OK);
    }
}
