/*
 * Corne dual-mode: active layer received from the dongle (SPEC §5.10).
 * Available on a half with CONFIG_ZMK_DUAL_MODE_LAYER_DISPLAY=y.
 */

#pragma once

#include <stdint.h>

#include <zmk/event_manager.h>

/* No layer received yet. */
#define DUAL_MODE_LAYER_UNKNOWN UINT8_MAX

/* Raised on the half each time the dongle reports the layer. */
struct dual_mode_layer_changed {
    uint8_t layer;
};

ZMK_EVENT_DECLARE(dual_mode_layer_changed);

/* Last layer received, or DUAL_MODE_LAYER_UNKNOWN. */
uint8_t dual_mode_layer_get(void);
