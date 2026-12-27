#pragma once

#include "hal_st/stm32fxxx/GpioStm.hpp"
#include "hal_st/synchronous_stm32fxxx/SynchronousSpiMasterStm.hpp"
#include "services/synchronous_flash/SynchronousFlashSpi.hpp"
#include "services/synchronous_peripheral/SynchronousSpiMasterWithChipSelect.hpp"
#include <cstdint>

namespace application
{
    class ExternalFlash
    {
    public:
        static constexpr uint32_t size{ 1024 * 1024 };
        static constexpr uint32_t sectorSize{ services::SynchronousFlashSpi::sizeSubSector };
        // Erases as fast as one sector
        static constexpr uint32_t blockSize{ services::SynchronousFlashSpi::sizeSector };
        static constexpr uint16_t pageSize{ services::SynchronousFlashSpi::sizePage };

        ExternalFlash();

        hal::SynchronousFlash& Flash();

    private:
        static hal::SynchronousSpiMasterStm::Config SpiConfig();
        static services::SynchronousFlashSpi::Config FlashConfig();

        void WaitUntilReady();

        hal::GpioPinStm chipSelect{ hal::Port::A, 4 };
        hal::GpioPinStm clock{ hal::Port::A, 5 };
        hal::GpioPinStm miso{ hal::Port::A, 6 };
        hal::GpioPinStm mosi{ hal::Port::A, 7 };
        hal::SynchronousSpiMasterStm spi{ 1, clock, miso, mosi, SpiConfig() };
        services::SynchronousSpiMasterWithChipSelect selectedSpi{ spi, chipSelect };
        services::SynchronousFlashSpi flash{ selectedSpi, FlashConfig() };
    };
}
