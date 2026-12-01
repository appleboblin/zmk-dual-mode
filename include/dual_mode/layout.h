/*
 * Dual-mode flash layout, the same on every board (SPEC §3): nRF52840 with
 * the Adafruit nRF52 UF2 bootloader. Everything sits at or above 0x28000, so
 * it fits whether the board's app area starts at 0x26000 (SoftDevice S140 v6:
 * nice!nano and most others) or 0x27000 (S140 v7: XIAO nRF52840).
 *
 * The boot stub fills the rest below 0x28000, from the board's app start
 * (DM_STUB_BASE), which only the stub and the packer need: scripts/boards.txt
 * lists it per board, or pass it by hand (scripts/build_stub.sh, pack.py
 * --app-start).
 *
 * The only place these addresses are written: the layout devicetree
 * (boards/shields/dual_mode/dual_mode_layout.dtsi), the stub and the packer
 * all read this file. Plain numbers only: the devicetree preprocessor reads
 * it too.
 */
#pragma once

/* End of the stub area; the stub starts at the board's app start. */
#define DM_STUB_END 0x28000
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

/*
 * Highest address + 1 the UF2 bootloader writes: BOOTLOADER_REGION_START
 * (0xF4000) - DFU_APP_DATA_RESERVED (10 * 4096) on nRF52840, bootloader
 * 0.7.0-0.11.0 (src/usb/uf2/uf2cfg.h). Bootloader 0.5.0/0.6.x: 0xAD000.
 */
#define DM_UF2_WRITE_END 0xEA000
