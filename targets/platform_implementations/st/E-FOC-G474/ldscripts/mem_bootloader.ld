__Reserved_Stack_Size = 16K;

MEMORY
{
    FLASH (rx)       : ORIGIN = 0x08000000, LENGTH = 64K
    RAM (xrw)        : ORIGIN = 0x20000000, LENGTH = 128K
    RAM_SHARED (xrw) : ORIGIN = 0, LENGTH = 0
}

ASSERT(ORIGIN(FLASH) == __bootloader_start && ORIGIN(FLASH) + LENGTH(FLASH) == __bootloader_end, "the bootloader does not fill its region")
ASSERT(ORIGIN(RAM) == __ram_start && ORIGIN(RAM) + LENGTH(RAM) == __ram_end, "RAM differs from the flash layout")
