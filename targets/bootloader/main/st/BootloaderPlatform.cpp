#include "BootloaderPlatform.hpp"
#include "generated/Boards.hpp"
#include "generated/stm32fxxx/PinoutTableDefault.hpp"
#include DEVICE_HEADER
#include "hal/cortex_m/JumpToApplication.hpp"
#include "hal_st/stm32fxxx/DefaultClockNucleoG474xxx.hpp"

unsigned int hse_value = 24'000'000;

extern "C"
{
    void Default_Handler_Forwarded()
    {
        for (;;)
        {
        }
    }
}

namespace bootloader
{
    namespace
    {
        services::SynchronousFlashRegion RegionOf(hal::SynchronousFlash& flash, infra::ConstByteRange region)
        {
            constexpr auto sectorSize = application::ExternalFlash::sectorSize;
            return services::SynchronousFlashRegion{ flash, reinterpret_cast<uintptr_t>(region.begin()) / sectorSize, region.size() / sectorSize };
        }
    }

    BootloaderPlatform::Staging::Staging(infra::ConstByteRange packRegion, infra::ConstByteRange journalRegion)
        : gpio(hal::pinoutTableDefaultStm, hal::analogTableDefaultStm)
        , packFlash(RegionOf(externalFlash.Flash(), packRegion))
        , journalFlash(RegionOf(externalFlash.Flash(), journalRegion))
    {}

    BootloaderPlatform::BootloaderPlatform(infra::ConstByteRange packRegion, infra::ConstByteRange journalRegion, infra::ConstByteRange slotRegion)
        : slotFlash(slotRegion.size() / FLASH_PAGE_SIZE, FLASH_PAGE_SIZE, slotRegion)
    {
        HAL_Init();
        __HAL_RCC_PWR_CLK_ENABLE();
        ConfigureDefaultClockNucleoG474xxx();
        staging.emplace(packRegion, journalRegion);
    }

    hal::SynchronousFlash& BootloaderPlatform::PackFlash()
    {
        return staging->packFlash;
    }

    hal::SynchronousFlash& BootloaderPlatform::JournalFlash()
    {
        return staging->journalFlash;
    }

    hal::SynchronousFlash& BootloaderPlatform::SlotFlash()
    {
        return slotFlash;
    }

    ImageTarget BootloaderPlatform::Target() const
    {
        return ImageTarget{ e_foc::board.kind, static_cast<DeviceFamily>(e_foc::deviceFamily), HAL_GetDEVID() };
    }

    // Releases the pins, the bus and the interrupt handlers first: the application finds them as out of reset
    void BootloaderPlatform::Start(uint32_t slotBegin)
    {
        staging.reset();
        hal::cortex::JumpToApplication(slotBegin);
    }

    void BootloaderPlatform::Halt()
    {
        for (;;)
        {
        }
    }
}
