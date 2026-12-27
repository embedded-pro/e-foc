#include "targets/platform_implementations/st/E-FOC-G474/BoardStaging.hpp"
#include "bootloader/ImageFormat.hpp"
#include "generated/Boards.hpp"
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

    std::optional<services::FirmwareStaging> BoardStaging::Staging()
    {
        if (pack.NumberOfSectors() == 0)
            return std::nullopt;

        const auto slotSize = Address(__application_slot_end) - Address(__application_slot_start);
        return services::FirmwareStaging{ pack, journal, e_foc::board.identification, slotSize - bootloader::imageDescriptorSize, ExternalFlash::pageSize };
    }

    uint32_t BoardStaging::PackBlocks()
    {
        return Address(__staging_slot_end) / ExternalFlash::blockSize;
    }

    uint32_t BoardStaging::JournalSector()
    {
        return Address(__status_journal_start) / ExternalFlash::sectorSize;
    }

    uint32_t BoardStaging::JournalSectors()
    {
        return (Address(__status_journal_end) - Address(__status_journal_start)) / ExternalFlash::sectorSize;
    }
}
