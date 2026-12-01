/* IEEE CRC32 (same as zlib.crc32), small table. Pure C: stub + host test. */
#pragma once
#include <stdint.h>

uint32_t dm_crc32(const volatile uint8_t *data, uint32_t len);
