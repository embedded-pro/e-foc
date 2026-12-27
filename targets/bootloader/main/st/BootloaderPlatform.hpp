#pragma once

#include "bootloader/BootSequence.hpp"
#include "hal/cortex_m/InterruptCortex.hpp"
#include "hal_st/stm32fxxx/GpioStm.hpp"
#include "hal_st/synchronous_stm32fxxx/SynchronousFlashInternalStm.hpp"
#include "infra/util/ByteRange.hpp"
#include "services/synchronous_flash/SynchronousFlashRegion.hpp"
#include "targets/platform_implementations/cortex_m_common/ImageTarget.hpp"
#include "targets/platform_implementations/st/E-FOC-G474/ExternalFlash.hpp"
#include <optional>

namespace bootloader
{
    class BootloaderPlatform
        : public ApplicationStarter
    {
    public:
        // The pack and the journal regions are addresses in the external flash
        BootloaderPlatform(infra::ConstByteRange packRegion, infra::ConstByteRange journalRegion, infra::ConstByteRange slotRegion);

        hal::SynchronousFlash& PackFlash();
        hal::SynchronousFlash& JournalFlash();
        hal::SynchronousFlash& SlotFlash();
        ImageTarget Target() const;

        void Start(uint32_t slotBegin) override;
        void Halt() override;

    private:
        struct Staging
        {
            Staging(infra::ConstByteRange packRegion, infra::ConstByteRange journalRegion);

            // Required by the pins; the bootloader enables no pin interrupt
            hal::cortex::InterruptTable::WithStorage<128> interruptTable;
            hal::GpioStm gpio;
            application::ExternalFlash externalFlash;
            services::SynchronousFlashRegion packFlash;
            services::SynchronousFlashRegion journalFlash;
        };

        std::optional<Staging> staging;
        hal::SynchronousFlashHomogeneousInternalStm slotFlash;
    };
}
