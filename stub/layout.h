/*
 * Left-half flash layout for the boot stub (SPEC §5.2). Must match
 * boards/shields/dual_mode/boards/nice_nano_nrf52840_zmk.overlay;
 * scripts/pack_left.py checks the image start addresses against it.
 */

#pragma once

#define STUB_BASE 0x00026000u
#define MODE_BASE 0x00027000u
#define CENTRAL_BASE 0x00028000u
#define CENTRAL_SIZE 0x00064000u
#define PERIPHERAL_BASE 0x0008C000u
#define PERIPHERAL_SIZE 0x00058000u

/* nRF52840 RAM; the initial stack pointer sits one past the end. */
#define RAM_BASE 0x20000000u
#define RAM_END 0x20040000u
