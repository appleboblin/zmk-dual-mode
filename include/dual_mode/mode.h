/*
 * Corne dual-mode: mode record layout (SPEC §5.4).
 * Shared by the firmware (src/) and the boot stub (stub/).
 */

#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include <dual_mode/layout.h>

/* "DMOD" */
#define DUAL_MODE_MAGIC 0x444D4F44u

enum dual_mode {
    DUAL_MODE_STANDALONE = 1,
    DUAL_MODE_DONGLE = 2,
};

/*
 * Mode value written only by the packer's <name>_init.uf2 (first install /
 * reset). Boots as STANDALONE; the central image then wipes both settings
 * partitions and writes a STANDALONE record (src/first_install.c).
 */
#define DUAL_MODE_RECORD_INIT 0x54494E49u /* "INIT" */

/*
 * One 8-byte slot of dual_mode_partition. The page is a log: each mode change
 * writes the next blank slot, and the page is erased only once every slot is
 * used, so one erase covers DUAL_MODE_RECORD_SLOTS changes instead of one.
 * The last used slot is the current record; a page with none is STANDALONE.
 */
struct dual_mode_record {
    uint32_t magic;
    uint32_t mode;
};

/* Slots in the mode page: 512 for its 4 KiB. */
#define DUAL_MODE_RECORD_SLOTS (DM_MODE_SIZE / sizeof(struct dual_mode_record))

/*
 * Pure record helpers (src/mode_record.c). No Zephyr dependencies, so the
 * boot stub and the host test can use them too.
 */

/* Mode stored in rec; STANDALONE for a missing magic or unknown mode. */
enum dual_mode dual_mode_record_decode(const struct dual_mode_record *rec);

/* Fill rec with a valid record for mode. */
void dual_mode_record_encode(enum dual_mode mode, struct dual_mode_record *rec);

/* The other mode: STANDALONE <-> DONGLE. */
enum dual_mode dual_mode_toggle(enum dual_mode mode);

/* True only for the record written by the init UF2. */
bool dual_mode_record_is_init(const struct dual_mode_record *rec);

/* True for an erased slot (all 0xFF), which a new record can be written to. */
bool dual_mode_record_is_blank(const struct dual_mode_record *rec);

/*
 * Used slots at the start of slots[0..n): the index of the first blank slot,
 * or n if none is blank. The current record is slots[used - 1] (none if 0);
 * the next write goes to slots[used].
 */
size_t dual_mode_record_used(const struct dual_mode_record *slots, size_t n);

/*
 * Mode store (src/mode_store.c, firmware only, CONFIG_ZMK_DUAL_MODE_STORE).
 */

/* Mode in dual_mode_partition; STANDALONE if it can't be read. */
enum dual_mode dual_mode_store_get(void);

/*
 * Write a record for mode to the next blank slot, erasing the page first only
 * if every slot is used. 0 or negative errno.
 */
int dual_mode_store_set(enum dual_mode mode);

/* Current (last used) record; all 0xFF if the page is blank. 0 or negative errno. */
int dual_mode_store_read(struct dual_mode_record *rec);
