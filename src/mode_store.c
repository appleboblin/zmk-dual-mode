/*
 * Corne dual-mode: mode store in dual_mode_partition (SPEC §5.4).
 * Only this file writes the mode page.
 */

#include <zephyr/storage/flash_map.h>
#include <zephyr/logging/log.h>

#include <dual_mode/mode.h>

LOG_MODULE_REGISTER(dual_mode, CONFIG_ZMK_LOG_LEVEL);

#define DUAL_MODE_PARTITION_ID FIXED_PARTITION_ID(dual_mode_partition)

int dual_mode_store_read(struct dual_mode_record *rec) {
    const struct flash_area *fa;

    int err = flash_area_open(DUAL_MODE_PARTITION_ID, &fa);
    if (err) {
        return err;
    }

    err = flash_area_read(fa, 0, rec, sizeof(*rec));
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

    dual_mode_record_encode(mode, &rec);

    int err = flash_area_open(DUAL_MODE_PARTITION_ID, &fa);
    if (err) {
        LOG_ERR("Failed to open mode partition (%d)", err);
        return err;
    }

    err = flash_area_erase(fa, 0, fa->fa_size);
    if (err) {
        LOG_ERR("Failed to erase mode partition (%d)", err);
        goto out;
    }

    err = flash_area_write(fa, 0, &rec, sizeof(rec));
    if (err) {
        LOG_ERR("Failed to write mode record (%d)", err);
        goto out;
    }

    LOG_INF("Mode set to %s", rec.mode == DUAL_MODE_DONGLE ? "DONGLE" : "STANDALONE");

out:
    flash_area_close(fa);
    return err;
}
