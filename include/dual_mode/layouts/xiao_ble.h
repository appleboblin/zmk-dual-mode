/*
 * Dual-mode flash layout of the Seeed XIAO nRF52840: Adafruit nRF52 UF2
 * bootloader, app area from 0x27000 (SoftDevice v7 layout,
 * nrf52840_partition_uf2_sdv7.dtsi). Like nice_nano.h, but the stub, the
 * mode record and the standalone image start 4 KiB later, so the
 * standalone image has 396 KiB. Read by the board's layout overlay, the
 * boot stub and the packer.
 *
 * Plain numbers only: the devicetree preprocessor reads this too.
 */
#pragma once

#define DM_STUB_BASE 0x27000
#define DM_STUB_SIZE 0x1000
#define DM_MODE_BASE 0x28000
#define DM_MODE_SIZE 0x1000
#define DM_CENTRAL_BASE 0x29000
#define DM_CENTRAL_SIZE 0x63000
#define DM_PERIPHERAL_BASE 0x8C000
#define DM_PERIPHERAL_SIZE 0x58000
#define DM_PERIPHERAL_SETTINGS_BASE 0xE4000
#define DM_PERIPHERAL_SETTINGS_SIZE 0x8000
/* The board's own storage_partition; the standalone image keeps using it. */
#define DM_CENTRAL_SETTINGS_BASE 0xEC000
#define DM_CENTRAL_SETTINGS_SIZE 0x8000

/* nRF52840 RAM; the initial stack pointer sits one past the end. */
#define DM_RAM_BASE 0x20000000
#define DM_RAM_END 0x20040000

/* See nice_nano.h. The owner's XIAO bootloader version is unchecked. */
#define DM_UF2_WRITE_END 0xEA000
