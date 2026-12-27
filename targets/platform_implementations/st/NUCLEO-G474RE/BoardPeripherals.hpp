#pragma once

#include "can-lite/categories/firmware_upgrade/FirmwareStaging.hpp"
#include "core/platform_abstraction/PlatformFactory.hpp"
#include <optional>

namespace application
{
    class BoardPeripherals
    {
    public:
        static constexpr bool hasWarningLed{ true };

        std::optional<services::FirmwareStaging> Staging()
        {
            return std::nullopt;
        }

        std::optional<PlatformFactory::PowerStageThermometer> PowerStageTemperature()
        {
            return std::nullopt;
        }
    };
}
