/*
 * Corne dual-mode: mode record encode/decode (SPEC §5.4).
 * Pure C, no Zephyr: shared with the boot stub and the host test.
 */

#include <dual_mode/mode.h>

enum dual_mode dual_mode_record_decode(const struct dual_mode_record *rec) {
    if (rec->magic != DUAL_MODE_MAGIC) {
        return DUAL_MODE_STANDALONE;
    }

    switch (rec->mode) {
    case DUAL_MODE_DONGLE:
        return DUAL_MODE_DONGLE;
    case DUAL_MODE_STANDALONE:
    default:
        return DUAL_MODE_STANDALONE;
    }
}

void dual_mode_record_encode(enum dual_mode mode, struct dual_mode_record *rec) {
    rec->magic = DUAL_MODE_MAGIC;
    rec->mode = (mode == DUAL_MODE_DONGLE) ? DUAL_MODE_DONGLE : DUAL_MODE_STANDALONE;
}

enum dual_mode dual_mode_toggle(enum dual_mode mode) {
    return (mode == DUAL_MODE_DONGLE) ? DUAL_MODE_STANDALONE : DUAL_MODE_DONGLE;
}

bool dual_mode_record_is_init(const struct dual_mode_record *rec) {
    return rec->magic == DUAL_MODE_MAGIC && rec->mode == DUAL_MODE_RECORD_INIT;
}
