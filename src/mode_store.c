/*
 * Corne dual-mode: mode store in dual_mode_partition (SPEC §5.4).
 * Only this file writes the mode page.
 *
 * The page is a log of 8-byte records (include/dual_mode/mode.h): a mode
 * change writes the next blank slot and erases the page only when it is full.
 */

#include <string.h>

#include <zephyr/storage/flash_map.h>
#include <zephyr/logging/log.h>

#include <dual_mode/mode.h>

LOG_MODULE_REGISTER(dual_mode, CONFIG_ZMK_LOG_LEVEL);

#define DUAL_MODE_PARTITION_ID FIXED_PARTITION_ID(dual_mode_partition)

BUILD_ASSERT(FIXED_PARTITION_SIZE(dual_mode_partition) ==
                 DUAL_MODE_RECORD_SLOTS * sizeof(struct dual_mode_record),
             "dual-mode: mode partition must match DM_MODE_SIZE");

/* Slots read per flash access while scanning: 128 B of stack. */
#define SCAN_CHUNK 16
BUILD_ASSERT(DUAL_MODE_RECORD_SLOTS % SCAN_CHUNK == 0);

/* Number of used slots (index of the first blank one). 0 or negative errno. */
static int used_slots(const struct flash_area *fa, size_t *used) {
    struct dual_mode_record chunk[SCAN_CHUNK];

    for (size_t base = 0; base < DUAL_MODE_RECORD_SLOTS; base += SCAN_CHUNK) {
        int err = flash_area_read(fa, base * sizeof(chunk[0]), chunk, sizeof(chunk));
        if (err) {
            return err;
        }

        size_t n = dual_mode_record_used(chunk, SCAN_CHUNK);
        if (n < SCAN_CHUNK) {
            *used = base + n;
            return 0;
        }
    }

    *used = DUAL_MODE_RECORD_SLOTS;
    return 0;
}

int dual_mode_store_read(struct dual_mode_record *rec) {
    const struct flash_area *fa;
    size_t used;

    int err = flash_area_open(DUAL_MODE_PARTITION_ID, &fa);
    if (err) {
        return err;
    }

    err = used_slots(fa, &used);
    if (err == 0) {
        if (used == 0) {
            memset(rec, 0xFF, sizeof(*rec));
        } else {
            err = flash_area_read(fa, (used - 1) * sizeof(*rec), rec, sizeof(*rec));
        }
    }

    flash_area_close(fa);
    return err;
}

enum dual_mode dual_mode_store_get(void) {
    struct dual_mode_record rec;

    /* Any failure means STANDALONE, the safe default (SPEC §5.4). */
    if (dual_mode_store_read(&rec)) {
        return DUAL_MODE_STANDALONE;
    }

    return dual_mode_record_decode(&rec);
}

int dual_mode_store_set(enum dual_mode mode) {
    const struct flash_area *fa;
    struct dual_mode_record rec;
    size_t slot;

    dual_mode_record_encode(mode, &rec);

    int err = flash_area_open(DUAL_MODE_PARTITION_ID, &fa);
    if (err) {
        LOG_ERR("Failed to open mode partition (%d)", err);
        return err;
    }

    err = used_slots(fa, &slot);
    if (err) {
        LOG_ERR("Failed to read mode partition (%d)", err);
        goto out;
    }

    /* Full page: erase it and start the log again at slot 0. */
    if (slot == DUAL_MODE_RECORD_SLOTS) {
        err = flash_area_erase(fa, 0, fa->fa_size);
        if (err) {
            LOG_ERR("Failed to erase mode partition (%d)", err);
            goto out;
        }
        slot = 0;
    }

    err = flash_area_write(fa, slot * sizeof(rec), &rec, sizeof(rec));
    if (err) {
        LOG_ERR("Failed to write mode record (%d)", err);
        goto out;
    }

    LOG_INF("Mode set to %s (slot %u)", rec.mode == DUAL_MODE_DONGLE ? "DONGLE" : "STANDALONE",
            (unsigned int)slot);

out:
    flash_area_close(fa);
    return err;
}
