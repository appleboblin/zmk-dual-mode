/*
 * Corne dual-mode: layer relay on the dongle (SPEC §5.10).
 *
 * After a layer change (coalesced over RELAY_DELAY_MS so bursts don't fill
 * ZMK's 5-entry split run queue, which drops its oldest entry when full),
 * send the highest active layer to every half via &dm_layer.
 *
 * When a half connects, ZMK drops anything sent to it until it has discovered
 * the half's GATT characteristics ("Run behavior handle not found"), which
 * can take several seconds, and it raises no event when that
 * is done. So send every RESEND_INTERVAL_MS for RESEND_ATTEMPTS tries: the
 * layer lands within one interval of discovery finishing. Each try is one
 * small write per half.
 */

#include <zephyr/bluetooth/conn.h>
#include <zephyr/kernel.h>

#include <zmk/behavior.h>
#include <zmk/event_manager.h>
#include <zmk/events/layer_state_changed.h>
#include <zmk/keymap.h>
#include <zmk/split/central.h>

#define RELAY_DELAY_MS 25
#define RESEND_INTERVAL_MS 500
#define RESEND_ATTEMPTS 30 /* 15 s */

static uint8_t last_sent = UINT8_MAX;
static uint8_t resend_attempts;

static void send_layer(uint8_t layer) {
    struct zmk_behavior_binding binding = {
        .behavior_dev = DEVICE_DT_NAME(DT_NODELABEL(dm_layer)),
        .param1 = layer,
    };
    struct zmk_behavior_binding_event event = {.timestamp = k_uptime_get()};

    for (uint8_t source = 0; source < BLE_PERIPHERAL_COUNT; source++) {
        /* Unconnected slots are dropped by ZMK; nothing to do. */
        zmk_split_central_invoke_behavior(source, &binding, event, true);
    }
    last_sent = layer;
}

static void relay_work_cb(struct k_work *work);
static void resend_work_cb(struct k_work *work);

static K_WORK_DELAYABLE_DEFINE(relay_work, relay_work_cb);
static K_WORK_DELAYABLE_DEFINE(resend_work, resend_work_cb);

static void relay_work_cb(struct k_work *work) {
    uint8_t layer = zmk_keymap_highest_layer_active();
    if (layer != last_sent) {
        send_layer(layer);
    }
}

static void resend_work_cb(struct k_work *work) {
    send_layer(zmk_keymap_highest_layer_active());
    if (resend_attempts > 1) {
        resend_attempts--;
        k_work_reschedule(&resend_work, K_MSEC(RESEND_INTERVAL_MS));
    }
}

static int layer_relay_listener(const zmk_event_t *eh) {
    k_work_reschedule(&relay_work, K_MSEC(RELAY_DELAY_MS));
    return ZMK_EV_EVENT_BUBBLE;
}

ZMK_LISTENER(dual_mode_layer_relay, layer_relay_listener);
ZMK_SUBSCRIPTION(dual_mode_layer_relay, zmk_layer_state_changed);

static void relay_connected(struct bt_conn *conn, uint8_t err) {
    struct bt_conn_info info;

    /* Only links where the dongle is central, i.e. to a half. */
    if (err || bt_conn_get_info(conn, &info) || info.role != BT_CONN_ROLE_CENTRAL) {
        return;
    }
    resend_attempts = RESEND_ATTEMPTS;
    k_work_reschedule(&resend_work, K_MSEC(RESEND_INTERVAL_MS));
}

BT_CONN_CB_DEFINE(dual_mode_layer_relay_conn) = {
    .connected = relay_connected,
};
