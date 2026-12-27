#include "core/platform_abstraction/FlashOnSynchronousFlash.hpp"
#include "hal/synchronous_interfaces/test_doubles/SynchronousFlashStub.hpp"
#include "infra/event/test_helper/EventDispatcherFixture.hpp"
#include "infra/util/test_helper/MockCallback.hpp"
#include "gmock/gmock.h"
#include <algorithm>
#include <array>
#include <cstdint>

namespace
{
    class TestFlashOnSynchronousFlash
        : public testing::Test
        , public infra::EventDispatcherFixture
    {
    public:
        static constexpr uint32_t sectorSize = 16;
        static constexpr uint32_t sectorsPerUnit = 4;

        std::array<uint8_t, 4> data{ { 1, 2, 3, 4 } };
        testing::StrictMock<infra::MockCallback<void()>> onDone;
        hal::SynchronousFlashStub blocking{ 10, sectorSize };
        application::FlashOnSynchronousFlash flash{ blocking, 2, sectorsPerUnit* sectorSize };

        void FillWithZeroes()
        {
            for (auto& sector : blocking.sectors)
                std::ranges::fill(sector, 0);
        }

        bool IsErased(uint32_t sector) const
        {
            return std::ranges::all_of(blocking.sectors[sector], [](uint8_t byte)
                {
                    return byte == 0xff;
                });
        }

        void ExpectDone()
        {
            EXPECT_CALL(onDone, callback());
            ExecuteAllActions();
        }
    };
}

TEST_F(TestFlashOnSynchronousFlash, presents_erase_units_of_several_sectors)
{
    EXPECT_EQ(2, flash.NumberOfSectors());
    EXPECT_EQ(64, flash.SizeOfSector(0));
    EXPECT_EQ(128, flash.TotalSize());
    EXPECT_EQ(1, flash.SectorOfAddress(127));
    EXPECT_EQ(128, flash.AddressOfSector(2));
}

TEST_F(TestFlashOnSynchronousFlash, may_hold_no_unit)
{
    const application::FlashOnSynchronousFlash none{ blocking, 0, 64 };

    EXPECT_EQ(0, none.NumberOfSectors());
}

TEST_F(TestFlashOnSynchronousFlash, a_write_reaches_the_flash_and_completes_from_the_event_loop)
{
    flash.WriteBuffer(infra::MakeRange(data), 70, [this]()
        {
            onDone.callback();
        });

    EXPECT_EQ(1, blocking.sectors[4][6]);
    EXPECT_EQ(4, blocking.sectors[4][9]);
    ExpectDone();
}

TEST_F(TestFlashOnSynchronousFlash, a_read_returns_the_flash_content_and_completes_from_the_event_loop)
{
    blocking.WriteBuffer(infra::MakeRange(data), 30);
    std::array<uint8_t, 4> read{};

    flash.ReadBuffer(infra::MakeRange(read), 30, [this]()
        {
            onDone.callback();
        });

    EXPECT_EQ(data, read);
    ExpectDone();
}

TEST_F(TestFlashOnSynchronousFlash, an_erase_of_the_last_unit_erases_its_sectors_only)
{
    FillWithZeroes();

    flash.EraseSectors(1, 2, [this]()
        {
            onDone.callback();
        });

    EXPECT_FALSE(IsErased(3));
    EXPECT_TRUE(IsErased(4));
    EXPECT_TRUE(IsErased(7));
    EXPECT_FALSE(IsErased(8));
    ExpectDone();
}
