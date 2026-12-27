/* The staging slot and the status journal lie in the external flash: their addresses count from its start.
   It erases a 64 KB block as fast as a 4 KB sector, so the staging slot is a whole number of blocks. */
__external_flash_end = 0x00100000;
__external_flash_block = 0x00010000;
__external_flash_sector = 0x00001000;
__flash_end = 0x08080000;

__bootloader_start = 0x08000000;
__bootloader_end = 0x08010000;
__application_slot_start = 0x08010000;
__application_slot_end = 0x08070000;
__staging_slot_start = 0x00000000;
__staging_slot_end = 0x00060000;
__status_journal_start = 0x00060000;
__status_journal_end = 0x00062000;
__ram_start = 0x20000000;
__ram_end = 0x20020000;

ASSERT(__application_slot_end - __application_slot_start == 384K, "the application slot is not 384 KB")
ASSERT(__staging_slot_end - __staging_slot_start == 384K, "the staging slot is not 384 KB")
ASSERT(__application_slot_end <= __flash_end, "the application slot lies beyond the flash")
ASSERT(__staging_slot_start == 0, "the staging slot does not start the external flash")
ASSERT(__staging_slot_end % __external_flash_block == 0, "the staging slot is not a whole number of blocks")
ASSERT(__status_journal_start >= __staging_slot_end, "the status journal overlaps the staging slot")
ASSERT(__status_journal_start % __external_flash_sector == 0, "the status journal does not start at a sector")
ASSERT(__status_journal_end - __status_journal_start >= 2 * __external_flash_sector, "the status journal has fewer than two sectors, so the bootloader stops at start-up")
ASSERT(__status_journal_end <= __external_flash_end, "the status journal lies beyond the external flash")
