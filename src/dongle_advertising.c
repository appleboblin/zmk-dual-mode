/*
 * Dongle: don't advertise to computers over Bluetooth (SPEC §7).
 *
 * The dongle is a USB keyboard, but ZMK advertises as a Bluetooth keyboard
 * until a computer connects, and has no option to turn that off. The linker
 * sends ZMK's bt_le_adv_start() calls here instead (--wrap, CMakeLists.txt).
 * The keyboard's connection isn't affected: the dongle scans for it.
 */

#include <zephyr/bluetooth/bluetooth.h>

int __wrap_bt_le_adv_start(const struct bt_le_adv_param *param, const struct bt_data *ad,
                           size_t ad_len, const struct bt_data *sd, size_t sd_len) {
    return 0;
}
