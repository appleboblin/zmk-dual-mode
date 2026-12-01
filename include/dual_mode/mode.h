/*
 * Corne dual-mode: mode record layout (SPEC §5.4).
 * Shared by the firmware (src/) and the boot stub (stub/).
 */

#pragma once

#include <stdbool.h>
#include <stdint.h>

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

/* First 8 bytes of dual_mode_partition. */
struct dual_mode_record {
    uint32_t magic;
    uint32_t mode;
};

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

/*
 * Mode store (src/mode_store.c, firmware only, CONFIG_ZMK_DUAL_MODE_STORE).
 */

/* Mode in dual_mode_partition; STANDALONE if it can't be read. */
enum dual_mode dual_mode_store_get(void);

/* Erase the mode page and write a record for mode. 0 or negative errno. */
int dual_mode_store_set(enum dual_mode mode);

/* Raw record from dual_mode_partition. 0 or negative errno. */
int dual_mode_store_read(struct dual_mode_record *rec);
