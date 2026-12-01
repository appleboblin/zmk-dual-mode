/*
 * Dual-mode: power-on override (SPEC §5.5).
 *
 * Holding override-key-position for override-hold-ms within the first
 * CONFIG_ZMK_DUAL_MODE_OVERRIDE_WINDOW_MS after boot forces STANDALONE.
 * Only the dongle-mode image acts; the standalone image is already
 * standalone. The key event still bubbles on, so in dongle mode
 * the press may also be typed via the dongle (accepted in the spec).
 */

#include <zephyr/kernel.h>
#include <zephyr/sys/reboot.h>

#include <zmk/event_manager.h>
#include <zmk/events/position_state_changed.h>

#include <dual_mode/mode.h>

#define DUAL_MODE_CONFIG DT_COMPAT_GET_ANY_STATUS_OKAY(zmk_dual_mode)

BUILD_ASSERT(DT_NODE_EXISTS(DUAL_MODE_CONFIG),
             "dual-mode: add a `compatible = \"zmk,dual-mode\"` node (dual_mode_config) to the "
             "keymap");

#define OVERRIDE_POSITION DT_PROP(DUAL_MODE_CONFIG, override_key_position)
#define OVERRIDE_HOLD_MS DT_PROP(DUAL_MODE_CONFIG, override_hold_ms)

/*
 * The switching part reads the override key on its own at power-on, so the
 * key must be on it. Checked only when the config lists the switching
 * part's positions (switching-positions); a keyboard that isn't split
 * doesn't need the list.
 */
#if DT_NODE_HAS_PROP(DUAL_MODE_CONFIG, switching_positions)
#define IS_OVERRIDE_POSITION(node, prop, idx) (DT_PROP_BY_IDX(node, prop, idx) == OVERRIDE_POSITION) ||

BUILD_ASSERT(DT_FOREACH_PROP_ELEM(DUAL_MODE_CONFIG, switching_positions, IS_OVERRIDE_POSITION) 0,
             "dual-mode: override-key-position must be one of switching-positions; the switching "
             "part reads it alone at power-on");
#endif

#if IS_ENABLED(CONFIG_ZMK_DUAL_MODE_PERIPHERAL_IMAGE)

static void override_work_cb(struct k_work *work) {
    if (dual_mode_store_set(DUAL_MODE_STANDALONE) == 0) {
        sys_reboot(SYS_REBOOT_COLD);
    }
}

static K_WORK_DELAYABLE_DEFINE(override_work, override_work_cb);

static int override_listener(const zmk_event_t *eh) {
    const struct zmk_position_state_changed *ev = as_zmk_position_state_changed(eh);

    if (ev == NULL || ev->source != ZMK_POSITION_STATE_CHANGE_SOURCE_LOCAL ||
        ev->position != OVERRIDE_POSITION) {
        return ZMK_EV_EVENT_BUBBLE;
    }

    if (ev->state) {
        if (k_uptime_get() <= CONFIG_ZMK_DUAL_MODE_OVERRIDE_WINDOW_MS) {
            k_work_reschedule(&override_work, K_MSEC(OVERRIDE_HOLD_MS));
        }
    } else {
        k_work_cancel_delayable(&override_work);
    }

    return ZMK_EV_EVENT_BUBBLE;
}

ZMK_LISTENER(dual_mode_override, override_listener);
ZMK_SUBSCRIPTION(dual_mode_override, zmk_position_state_changed);

#endif /* CONFIG_ZMK_DUAL_MODE_PERIPHERAL_IMAGE */
