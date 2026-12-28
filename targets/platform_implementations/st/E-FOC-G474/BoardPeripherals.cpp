#include "targets/platform_implementations/st/E-FOC-G474/BoardPeripherals.hpp"
#include "bootloader/ImageFormat.hpp"
#include "generated/Boards.hpp"
#include MOTOR_BOARD_CHARACTERISTICS_HEADER
#include <cstdint>

extern "C"
{
    // Undefined in an image linked without the flash layout; the staging addresses are those of the external flash
    [[gnu::weak]] extern const uint8_t __application_slot_start[];
    [[gnu::weak]] extern const uint8_t __application_slot_end[];
    [[gnu::weak]] extern const uint8_t __staging_slot_end[];
    [[gnu::weak]] extern const uint8_t __status_journal_start[];
    [[gnu::weak]] extern const uint8_t __status_journal_end[];
}

namespace application
{
    namespace
    {
        uint32_t Address(const uint8_t* symbol)
        {
            return reinterpret_cast<uintptr_t>(symbol);
        }
    }

    BoardPeripherals::BoardPeripherals(hal::DacStm& tripThresholds)
        : overVoltageTrip{ tripThresholds }
    {
        enableInput.Config(hal::PinConfigType::input);
        externalFaultInput.Config(hal::PinConfigType::input);
    }

    std::optional<hal::PwmStmBase::BreakInput> BoardPeripherals::OverVoltageBreak() const
    {
        return overVoltageTrip.Break();
    }

    hal::GpioPinStm& BoardPeripherals::GateSupplyPin()
    {
        return gateSupplyGood;
    }

    bool BoardPeripherals::GateSupplyFault() const
    {
        return gateSupplyGood.Get() == gateSupplyFaultLevel;
    }

    bool BoardPeripherals::EnableHigh() const
    {
        return enableInput.Get();
    }

    bool BoardPeripherals::ExternalFaultHigh() const
    {
        return externalFaultInput.Get();
    }

    std::optional<services::FirmwareStaging> BoardPeripherals::Staging()
    {
        if (pack.NumberOfSectors() == 0)
            return std::nullopt;

        const auto slotSize = Address(__application_slot_end) - Address(__application_slot_start);
        return services::FirmwareStaging{ pack, journal, e_foc::board.identification, slotSize - bootloader::imageDescriptorSize, ExternalFlash::pageSize };
    }

    std::optional<PlatformFactory::PowerStageThermometer> BoardPeripherals::PowerStageTemperature()
    {
        return PlatformFactory::PowerStageThermometer{ powerStageNtc, foc::Celsius{ BoardCharacteristics::powerStageDeratingStartCelsius }, foc::Celsius{ BoardCharacteristics::powerStageLimitCelsius } };
    }

    uint32_t BoardPeripherals::PackBlocks()
    {
        return Address(__staging_slot_end) / ExternalFlash::blockSize;
    }

    uint32_t BoardPeripherals::JournalSector()
    {
        return Address(__status_journal_start) / ExternalFlash::sectorSize;
    }

    uint32_t BoardPeripherals::JournalSectors()
    {
        return (Address(__status_journal_end) - Address(__status_journal_start)) / ExternalFlash::sectorSize;
    }
}
