#pragma once

#include "can-lite/categories/firmware_upgrade/FirmwareStaging.hpp"
#include "core/platform_abstraction/PlatformFactory.hpp"
#include "hal_st/stm32fxxx/DigitalToAnalogPinStm.hpp"
#include "hal_st/stm32fxxx/PwmStm.hpp"
#include <optional>

namespace application
{
    class BoardPeripherals
    {
    public:
        static constexpr bool hasWarningLed{ true };
        // Without a gate supply pin, the level has no effect
        static constexpr bool gateSupplyFaultLevel{ false };
        static constexpr bool hasInterlockInputs{ false };

        explicit BoardPeripherals(hal::DacStm&)
        {}

        std::optional<services::FirmwareStaging> Staging()
        {
            return std::nullopt;
        }

        std::optional<hal::PwmStmBase::BreakInput> OverVoltageBreak() const
        {
            return std::nullopt;
        }

        hal::GpioPinStm& GateSupplyPin()
        {
            return hal::dummyPinStm;
        }

        bool GateSupplyFault() const
        {
            return false;
        }

        static constexpr bool EnableHigh()
        {
            return true;
        }

        static constexpr bool ExternalFaultHigh()
        {
            return true;
        }

        std::optional<PlatformFactory::PowerStageThermometer> PowerStageTemperature()
        {
            return std::nullopt;
        }
    };
}
