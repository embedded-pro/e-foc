#pragma once

#include "core/platform_abstraction/interfaces/Drivers.hpp"
#include "hal_st/stm32fxxx/GpioStm.hpp"
#include DEVICE_HEADER

namespace application
{
    // Polls converter 2 without its interrupt, which the driver of the phase-current converter owns.
    class PowerStageNtc
        : public drivers::Thermometer
    {
    public:
        PowerStageNtc();

        std::optional<foc::Celsius> Temperature() override;

    private:
        void InitializeConverter();
        void SelectChannel();

        hal::GpioPinStm pin{ hal::Port::C, 4 };
        hal::AnalogPinStm analogPin{ pin };
        ADC_HandleTypeDef handle{};
    };
}
