/*
 * Corne dual-mode boot stub (SPEC §5.3). Bare metal, no Zephyr.
 *
 * The UF2 bootloader starts us at 0x26000. Read the mode record, pick the
 * peripheral image for DONGLE and the central image otherwise, check the
 * image's vector table and, if the packer's manifest is present, its CRC32,
 * and jump to it. A bad dongle-mode image falls back to the central image. Never writes flash, never touches
 * GPREGRET, and leaves the CPU state as the bootloader left it apart from
 * VTOR and MSP.
 */

#include <stdbool.h>
#include <stdint.h>

#include <dual_mode/mode.h>

#include "crc32.h"
#include "layout.h"
#include "manifest.h"

#define SCB_VTOR (*(volatile uint32_t *)0xE000ED08u)

/* Manifest from the packer, or NULL if missing or corrupt. */
static const volatile struct dual_mode_manifest *manifest(void) {
    const volatile struct dual_mode_manifest *m =
        (const volatile struct dual_mode_manifest *)MANIFEST_ADDR;
    if (m->magic != MANIFEST_MAGIC ||
        dm_crc32((const volatile uint8_t *)m, 20) != m->manifest_crc) {
        return 0;
    }
    return m;
}

/* Image body matches the manifest. Without a manifest: not checked. */
static bool image_intact(uint32_t base, uint32_t size, bool central) {
    const volatile struct dual_mode_manifest *m = manifest();
    if (m == 0) {
        return true;
    }
    uint32_t len = central ? m->central_size : m->peripheral_size;
    uint32_t crc = central ? m->central_crc : m->peripheral_crc;
    return len >= 8 && len <= size && dm_crc32((const volatile uint8_t *)base, len) == crc;
}

static bool image_valid(uint32_t base, uint32_t size) {
    const volatile uint32_t *vt = (const volatile uint32_t *)base;
    uint32_t msp = vt[0];
    uint32_t reset = vt[1];

    /* Same rules as the bootloader's own check (SPEC §5.3). */
    if (msp < RAM_BASE || msp > RAM_END || (msp & 3u) != 0) {
        return false;
    }
    if ((reset & 1u) == 0) {
        return false;
    }
    uint32_t pc = reset & ~1u;
    return pc >= base && pc < base + size;
}

static void __attribute__((noreturn)) jump_to(uint32_t base) {
    const volatile uint32_t *vt = (const volatile uint32_t *)base;
    uint32_t msp = vt[0];
    uint32_t reset = vt[1];

    SCB_VTOR = base;
    __asm volatile("dsb\n"
                   "isb\n"
                   "msr msp, %0\n"
                   "bx %1\n"
                   :
                   : "r"(msp), "r"(reset)
                   : "memory");
    __builtin_unreachable();
}

static void __attribute__((noreturn)) spin(void) {
    for (;;) {
    }
}

void __attribute__((noreturn)) stub_reset(void) {
    const struct dual_mode_record *slots = (const struct dual_mode_record *)MODE_BASE;
    size_t used = dual_mode_record_used(slots, DUAL_MODE_RECORD_SLOTS);

    /* The last used slot is the current record (SPEC §5). */
    if (used > 0 && dual_mode_record_decode(&slots[used - 1]) == DUAL_MODE_DONGLE &&
        image_valid(PERIPHERAL_BASE, PERIPHERAL_SIZE) &&
        image_intact(PERIPHERAL_BASE, PERIPHERAL_SIZE, false)) {
        jump_to(PERIPHERAL_BASE);
    }

    /* STANDALONE, erased or invalid record, or bad peripheral image. */
    if (image_valid(CENTRAL_BASE, CENTRAL_SIZE) && image_intact(CENTRAL_BASE, CENTRAL_SIZE, true)) {
        jump_to(CENTRAL_BASE);
    }

    /* Nothing bootable; double-tap reset still reaches the bootloader. */
    spin();
}

/* Core exception vectors only; the stub never enables interrupts. */
__attribute__((section(".vectors"), used)) static const uint32_t vectors[16] = {
    RAM_END,              /* initial MSP */
    (uint32_t)stub_reset, /* reset (Thumb bit set by the linker) */
    (uint32_t)spin,       /* NMI */
    (uint32_t)spin,       /* HardFault */
    (uint32_t)spin,       /* MemManage */
    (uint32_t)spin,       /* BusFault */
    (uint32_t)spin,       /* UsageFault */
    0, 0, 0, 0,           /* reserved */
    (uint32_t)spin,       /* SVCall */
    (uint32_t)spin,       /* DebugMon */
    0,                    /* reserved */
    (uint32_t)spin,       /* PendSV */
    (uint32_t)spin,       /* SysTick */
};
