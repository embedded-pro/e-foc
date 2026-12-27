#include "core/platform_abstraction/FlashOnSynchronousFlash.hpp"
#include "infra/event/EventDispatcher.hpp"
#include "infra/util/ReallyAssert.hpp"

namespace application
{
    FlashOnSynchronousFlash::FlashOnSynchronousFlash(hal::SynchronousFlash& flash, uint32_t numberOfUnits, uint32_t unitSize)
        : flash(flash)
        , numberOfUnits(numberOfUnits)
        , unitSize(unitSize)
    {
        really_assert(numberOfUnits <= flash.TotalSize() / unitSize);
    }

    uint32_t FlashOnSynchronousFlash::NumberOfSectors() const
    {
        return numberOfUnits;
    }

    uint32_t FlashOnSynchronousFlash::SizeOfSector(uint32_t) const
    {
        return unitSize;
    }

    uint32_t FlashOnSynchronousFlash::SectorOfAddress(uint32_t address) const
    {
        return address / unitSize;
    }

    uint32_t FlashOnSynchronousFlash::AddressOfSector(uint32_t sectorIndex) const
    {
        return sectorIndex * unitSize;
    }

    void FlashOnSynchronousFlash::WriteBuffer(infra::ConstByteRange buffer, uint32_t address, infra::Function<void()> onDone)
    {
        really_assert(Contains(address, buffer.size()));

        flash.WriteBuffer(buffer, address);
        infra::EventDispatcher::Instance().Schedule(onDone);
    }

    void FlashOnSynchronousFlash::ReadBuffer(infra::ByteRange buffer, uint32_t address, infra::Function<void()> onDone)
    {
        really_assert(Contains(address, buffer.size()));

        flash.ReadBuffer(buffer, address);
        infra::EventDispatcher::Instance().Schedule(onDone);
    }

    void FlashOnSynchronousFlash::EraseSectors(uint32_t beginIndex, uint32_t endIndex, infra::Function<void()> onDone)
    {
        really_assert(beginIndex <= endIndex && endIndex <= numberOfUnits);

        flash.EraseSectors(flash.SectorOfAddress(AddressOfSector(beginIndex)), flash.SectorOfAddress(AddressOfSector(endIndex)));
        infra::EventDispatcher::Instance().Schedule(onDone);
    }

    bool FlashOnSynchronousFlash::Contains(uint32_t address, std::size_t size) const
    {
        const auto end = numberOfUnits * unitSize;
        return address <= end && size <= end - address;
    }
}
