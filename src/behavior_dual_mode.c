/*
 * Corne dual-mode: &dual_mode behavior (SPEC §5.5).
 *
 * Runs on the central, so it works from a key on either half:
 *   - left half (store enabled): toggle the stored mode and reboot, on the
 *     system work queue (in dongle mode the press arrives inside the BT RX
 *     thread, from ZMK's GATT write callback; keep flash work out of it).
 *     Presses in the first OVERRIDE_WINDOW_MS after boot are ignored, so
 *     keys still held across the reboot can't switch straight back.
 *   - dongle (split central, no store): forward to every peripheral; the
 *     left half acts on it, the right half ignores it. Then let go of both
 *     halves for ZMK_DUAL_MODE_HANDOFF_PAUSE_S, so the right half joins the
 *     rebooting left half instead of staying on the dongle (SPEC §5.7).
 *   - right half (peripheral, no store): no-op
 */

#define DT_DRV_COMPAT zmk_behavior_dual_mode

#include <zephyr/device.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/sys/reboot.h>

#include <drivers/behavior.h>
#include <zmk/behavior.h>

#include <dual_mode/mode.h>

#if !IS_ENABLED(CONFIG_ZMK_DUAL_MODE_STORE) && IS_ENABLED(CONFIG_ZMK_SPLIT) &&                     \
    IS_ENABLED(CONFIG_ZMK_SPLIT_ROLE_CENTRAL)
#define DUAL_MODE_FORWARD 1
#include <zmk/split/central.h>
#include <zmk/split/transport/central.h>
#endif

LOG_MODULE_DECLARE(zmk, CONFIG_ZMK_LOG_LEVEL);

#if DT_HAS_COMPAT_STATUS_OKAY(DT_DRV_COMPAT)

#if IS_ENABLED(CONFIG_ZMK_SPLIT_BLE)
#include <zmk/split/bluetooth/service.h>
BUILD_ASSERT(sizeof(DEVICE_DT_NAME(DT_DRV_INST(0))) <= ZMK_SPLIT_RUN_BEHAVIOR_DEV_LEN,
             "dual-mode: behavior node name too long for the BLE split protocol (max 8 chars)");
#endif

#if IS_ENABLED(CONFIG_ZMK_DUAL_MODE_STORE)
static void toggle_work_cb(struct k_work *work) {
    enum dual_mode next = dual_mode_toggle(dual_mode_store_get());

    /* On a failed write, stay in the current mode: no reboot. */
    if (dual_mode_store_set(next) == 0) {
        sys_reboot(SYS_REBOOT_COLD);
    }
}

static K_WORK_DEFINE(toggle_work, toggle_work_cb);
#endif

#if defined(DUAL_MODE_FORWARD) && CONFIG_ZMK_DUAL_MODE_HANDOFF_PAUSE_S > 0
/* Time for the forwarded press to go out before the halves are dropped. */
#define HANDOFF_SEND_DELAY_MS 500

static void set_central_transports_enabled(bool enabled) {
    STRUCT_SECTION_FOREACH(zmk_split_transport_central, t) {
        if (t->api->set_enabled) {
            t->api->set_enabled(enabled);
        }
    }
}

static void handoff_resume_cb(struct k_work *work) {
    LOG_INF("&dual_mode: dongle scanning for halves again");
    set_central_transports_enabled(true);
}

static K_WORK_DELAYABLE_DEFINE(handoff_resume_work, handoff_resume_cb);

static void handoff_pause_cb(struct k_work *work) {
    LOG_INF("&dual_mode: dongle letting go of the halves for %d s",
            CONFIG_ZMK_DUAL_MODE_HANDOFF_PAUSE_S);
    set_central_transports_enabled(false);
    k_work_reschedule(&handoff_resume_work, K_SECONDS(CONFIG_ZMK_DUAL_MODE_HANDOFF_PAUSE_S));
}

static K_WORK_DELAYABLE_DEFINE(handoff_pause_work, handoff_pause_cb);
#endif

static int on_keymap_binding_pressed(struct zmk_behavior_binding *binding,
                                     struct zmk_behavior_binding_event event) {
#if IS_ENABLED(CONFIG_ZMK_DUAL_MODE_STORE)
    if (k_uptime_get() > CONFIG_ZMK_DUAL_MODE_OVERRIDE_WINDOW_MS) {
        k_work_submit(&toggle_work);
    }
#elif defined(DUAL_MODE_FORWARD)
    LOG_INF("&dual_mode on the dongle: forwarding %s to %d slot(s)", binding->behavior_dev,
            BLE_PERIPHERAL_COUNT);
    for (uint8_t source = 0; source < BLE_PERIPHERAL_COUNT; source++) {
        /* Slots without a connected half return an error; nothing to do. */
        int err = zmk_split_central_invoke_behavior(source, binding, event, true);
        LOG_INF("&dual_mode forward to slot %u: %d", source, err);
    }
#if CONFIG_ZMK_DUAL_MODE_HANDOFF_PAUSE_S > 0
    k_work_reschedule(&handoff_pause_work, K_MSEC(HANDOFF_SEND_DELAY_MS));
#endif
#else
    LOG_DBG("&dual_mode: nothing to do on this half");
#endif

    return ZMK_BEHAVIOR_OPAQUE;
}

static int on_keymap_binding_released(struct zmk_behavior_binding *binding,
                                      struct zmk_behavior_binding_event event) {
    return ZMK_BEHAVIOR_OPAQUE;
}

static const struct behavior_driver_api behavior_dual_mode_driver_api = {
    .binding_pressed = on_keymap_binding_pressed,
    .binding_released = on_keymap_binding_released,
    .locality = BEHAVIOR_LOCALITY_CENTRAL,
#if IS_ENABLED(CONFIG_ZMK_BEHAVIOR_METADATA)
    .get_parameter_metadata = zmk_behavior_get_empty_param_metadata,
#endif
};

BEHAVIOR_DT_INST_DEFINE(0, NULL, NULL, NULL, NULL, POST_KERNEL,
                        CONFIG_KERNEL_INIT_PRIORITY_DEFAULT, &behavior_dual_mode_driver_api);

#endif /* DT_HAS_COMPAT_STATUS_OKAY(DT_DRV_COMPAT) */
