/*
 * Dual-mode boot stub: from the board's app start to DM_STUB_END (SPEC §3, §4).
 * scripts/build_stub.sh runs this through the C preprocessor with
 * include/dual_mode/layout.h and -DDM_STUB_BASE=<app start>.
 */

MEMORY
{
    /* The last 32 bytes hold the packer's manifest (manifest.h). */
    FLASH (rx) : ORIGIN = DM_STUB_BASE, LENGTH = DM_STUB_END - DM_STUB_BASE - 32
}

ENTRY(stub_reset)

SECTIONS
{
    .text :
    {
        KEEP(*(.vectors))
        *(.text*)
        *(.rodata*)
    } > FLASH

    /* The stub has no initialised or zeroed RAM data; refuse any. */
    .data : { *(.data*) } > FLASH
    .bss : { *(.bss*) *(COMMON) } > FLASH
    ASSERT(SIZEOF(.data) == 0, "stub must not use .data")
    ASSERT(SIZEOF(.bss) == 0, "stub must not use .bss")

    /DISCARD/ : { *(.ARM.exidx*) *(.ARM.attributes) *(.comment) }
}
