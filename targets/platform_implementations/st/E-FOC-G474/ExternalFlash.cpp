#include "targets/platform_implementations/st/E-FOC-G474/ExternalFlash.hpp"
#include "hal/cortex_m/DataWatchpointAndTrace.hpp"
#include DEVICE_HEADER

namespace application
{
    ExternalFlash::ExternalFlash()
    {
        WaitUntilReady();
    }

    hal::SynchronousFlash& ExternalFlash::Flash()
    {
        return flash;
    }

    hal::SynchronousSpiMasterStm::Config ExternalFlash::SpiConfig()
    {
        hal::SynchronousSpiMasterStm::Config config;
        config.baudRatePrescaler = SPI_BAUDRATEPRESCALER_8;
        return config;
    }

    services::SynchronousFlashSpi::Config ExternalFlash::FlashConfig()
    {
        services::SynchronousFlashSpi::Config config;
        config.numberOfSubSectors = size / sectorSize;
        return config;
    }

    // A reset of the processor does not stop an erase or a program that the flash still executes
    void ExternalFlash::WaitUntilReady()
    {
        // Over the longest erase, 20 ms, and under the watchdog's 100 ms: a missing flash may read busy forever
        constexpr uint32_t maximumMilliseconds{ 30 };

        hal::cortex::DataWatchpointAndTrace cycleCounter;
        cycleCounter.Start();
        const auto begin = cycleCounter.Cycles();
        const auto maximumCycles = SystemCoreClock / 1000 * maximumMilliseconds;

        uint8_t status = services::SynchronousFlashSpi::statusFlagWriteInProgress;
        while ((status & services::SynchronousFlashSpi::statusFlagWriteInProgress) != 0 && cycleCounter.Cycles() - begin < maximumCycles)
        {
            selectedSpi.SendData(infra::MakeByteRange(services::SynchronousFlashSpi::commandReadStatusRegister), hal::SynchronousSpi::continueSession);
            selectedSpi.ReceiveData(infra::MakeByteRange(status), hal::SynchronousSpi::stop);
        }
    }
}
