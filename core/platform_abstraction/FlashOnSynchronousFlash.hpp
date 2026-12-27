#pragma once

#include "hal/interfaces/Flash.hpp"
#include "hal/synchronous_interfaces/SynchronousFlash.hpp"
#include "infra/util/ByteRange.hpp"
#include "infra/util/Function.hpp"
#include <cstddef>
#include <cstdint>

namespace application
{
    // The first sectors of a blocking flash, in erase units of several sectors; completes from the event loop.
    // Not a hal::FlashHomogeneous, which refuses the address behind the last sector that the staging writer asks for.
    class FlashOnSynchronousFlash
        : public hal::Flash
    {
    public:
        FlashOnSynchronousFlash(hal::SynchronousFlash& flash, uint32_t numberOfUnits, uint32_t unitSize);

        uint32_t NumberOfSectors() const override;
        uint32_t SizeOfSector(uint32_t sectorIndex) const override;
        uint32_t SectorOfAddress(uint32_t address) const override;
        uint32_t AddressOfSector(uint32_t sectorIndex) const override;

        void WriteBuffer(infra::ConstByteRange buffer, uint32_t address, infra::Function<void()> onDone) override;
        void ReadBuffer(infra::ByteRange buffer, uint32_t address, infra::Function<void()> onDone) override;
        void EraseSectors(uint32_t beginIndex, uint32_t endIndex, infra::Function<void()> onDone) override;

    private:
        bool Contains(uint32_t address, std::size_t size) const;

        hal::SynchronousFlash& flash;
        uint32_t numberOfUnits;
        uint32_t unitSize;
    };
}
