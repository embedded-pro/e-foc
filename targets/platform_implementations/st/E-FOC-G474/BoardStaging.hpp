#pragma once

#include "can-lite/categories/firmware_upgrade/FirmwareStaging.hpp"
#include "core/platform_abstraction/FlashOnSynchronousFlash.hpp"
#include "services/synchronous_flash/SynchronousFlashRegion.hpp"
#include "targets/platform_implementations/st/E-FOC-G474/ExternalFlash.hpp"
#include <optional>

namespace application
{
    class BoardStaging
    {
    public:
        std::optional<services::FirmwareStaging> Staging();

    private:
        ExternalFlash externalFlash;
        FlashOnSynchronousFlash pack{ externalFlash.Flash(), PackBlocks(), ExternalFlash::blockSize };
        services::SynchronousFlashRegion journal{ externalFlash.Flash(), JournalSector(), JournalSectors() };

        static uint32_t PackBlocks();
        static uint32_t JournalSector();
        static uint32_t JournalSectors();
    };
}
