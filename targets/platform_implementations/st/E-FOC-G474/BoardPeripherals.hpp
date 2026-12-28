#pragma once

#include "can-lite/categories/firmware_upgrade/FirmwareStaging.hpp"
#include "core/platform_abstraction/FlashOnSynchronousFlash.hpp"
#include "core/platform_abstraction/PlatformFactory.hpp"
#include "services/synchronous_flash/SynchronousFlashRegion.hpp"
#include "targets/platform_implementations/st/E-FOC-G474/ExternalFlash.hpp"
#include "targets/platform_implementations/st/E-FOC-G474/OverVoltageTrip.hpp"
#include "targets/platform_implementations/st/E-FOC-G474/PowerStageNtc.hpp"
#include <optional>

namespace application
{
    class BoardPeripherals
    {
    public:
        static constexpr bool hasWarningLed{ false };
        static constexpr bool gateSupplyFaultLevel{ false };
        static constexpr bool hasInterlockInputs{ true };

        explicit BoardPeripherals(hal::DacStm& tripThresholds);

        std::optional<hal::PwmStmBase::BreakInput> OverVoltageBreak() const;
        hal::GpioPinStm& GateSupplyPin();
        // Valid once the pulse-width timer has claimed the pin
        bool GateSupplyFault() const;

        bool EnableHigh() const;
        bool ExternalFaultHigh() const;

        std::optional<services::FirmwareStaging> Staging();
        std::optional<PlatformFactory::PowerStageThermometer> PowerStageTemperature();

    private:
        OverVoltageTrip overVoltageTrip;
        hal::GpioPinStm gateSupplyGood{ hal::Port::B, 12 };
        // The board pulls both down; a pull-up here would hide a broken wire
        hal::GpioPinStm enableInput{ hal::Port::C, 6 };
        hal::GpioPinStm externalFaultInput{ hal::Port::C, 7 };
        PowerStageNtc powerStageNtc;
        ExternalFlash externalFlash;
        FlashOnSynchronousFlash pack{ externalFlash.Flash(), PackBlocks(), ExternalFlash::blockSize };
        services::SynchronousFlashRegion journal{ externalFlash.Flash(), JournalSector(), JournalSectors() };

        static uint32_t PackBlocks();
        static uint32_t JournalSector();
        static uint32_t JournalSectors();
    };
}
