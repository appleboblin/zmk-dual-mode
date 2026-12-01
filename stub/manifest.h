/*
 * Image manifest, written by scripts/pack.py into the last 32 bytes of
 * the stub partition (both UF2 files carry it, so it always matches the
 * images). The stub checks the target image's CRC32 before jumping.
 */
#pragma once
#include <stdint.h>

#include "layout.h"

#define MANIFEST_ADDR (STUB_BASE + DM_STUB_SIZE - 32u) /* last 32 bytes of the stub partition */
#define MANIFEST_MAGIC 0x464D4D44u                /* "DMMF" */

struct dual_mode_manifest {
    uint32_t magic;
    uint32_t central_size;
    uint32_t central_crc;
    uint32_t peripheral_size;
    uint32_t peripheral_crc;
    uint32_t manifest_crc; /* CRC32 of the five fields above */
};
