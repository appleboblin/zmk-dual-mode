/*
 * Corne dual-mode: first install / reset (SPEC §6.1, fix 2).
 *
 * The UF2 bootloader can't write at or above 0xEA000, so the init UF2 can't
 * erase the settings partitions. It writes an INIT record instead. The
 * central image (the stub boots it for INIT) erases both roles' settings
 * here, before main() loads settings, then records STANDALONE.
 *
 * Runs at POST_KERNEL like ZMK's reset_settings_on_start.c, after the flash
 * driver (FLASH_INIT_PRIORITY) and before any settings use.
 */

#include <zephyr/init.h>
#include <zephyr/storage/flash_map.h>
#include <zephyr/logging/log.h>

#include <dual_mode/mode.h>

LOG_MODULE_DECLARE(dual_mode, CONFIG_ZMK_LOG_LEVEL);

BUILD_ASSERT(CONFIG_ZMK_DUAL_MODE_FIRST_INSTALL_INIT_PRIORITY > CONFIG_FLASH_INIT_PRIORITY,
             "dual-mode: first-install wipe must run after the flash driver");

static const uint8_t settings_partitions[] = {
    FIXED_PARTITION_ID(storage_partition),            /* central settings */
    FIXED_PARTITION_ID(peripheral_storage_partition), /* peripheral settings */
};

static int dual_mode_first_install(void) {
    struct dual_mode_record rec;

    if (dual_mode_store_read(&rec) || !dual_mode_record_is_init(&rec)) {
        return 0;
    }

    for (size_t i = 0; i < ARRAY_SIZE(settings_partitions); i++) {
        const struct flash_area *fa;

        if (flash_area_open(settings_partitions[i], &fa) == 0) {
            int err = flash_area_erase(fa, 0, fa->fa_size);
            if (err) {
                LOG_ERR("Failed to erase settings partition %u (%d)", settings_partitions[i], err);
            }
            flash_area_close(fa);
        }
    }

    /* Clears INIT, so this runs once per init flash. */
    dual_mode_store_set(DUAL_MODE_STANDALONE);
    return 0;
}

SYS_INIT(dual_mode_first_install, POST_KERNEL, CONFIG_ZMK_DUAL_MODE_FIRST_INSTALL_INIT_PRIORITY);
