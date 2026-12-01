/*
 * Dual-mode flash layout of the nice!nano: nRF52840, Adafruit nRF52 UF2
 * bootloader, app area from 0x26000 (SoftDevice v6 layout). The only place
 * these addresses are written: the board's layout overlay
 * (boards/shields/dual_mode/boards/nice_nano_nrf52840_zmk.overlay), the boot
 * stub (scripts/build_stub.sh <...> nice_nano) and the packer
 * (scripts/pack.py --board nice_nano) all read this file.
 *
 * Plain numbers only: the devicetree preprocessor reads this too.
 */
#pragma once

#define DM_STUB_BASE 0x26000
#define DM_STUB_SIZE 0x1000
#define DM_MODE_BASE 0x27000
#define DM_MODE_SIZE 0x1000
#define DM_CENTRAL_BASE 0x28000
#define DM_CENTRAL_SIZE 0x64000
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

/*
 * Highest address + 1 the UF2 bootloader writes: BOOTLOADER_REGION_START
 * (0xF4000) - DFU_APP_DATA_RESERVED (10 * 4096) on nRF52840, bootloader
 * 0.7.0-0.11.0 (src/usb/uf2/uf2cfg.h). Bootloader 0.5.0/0.6.x: 0xAD000.
 */
#define DM_UF2_WRITE_END 0xEA000
