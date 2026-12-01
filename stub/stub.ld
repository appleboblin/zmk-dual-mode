/*
 * Dual-mode boot stub: the board's stub partition (SPEC §5.2, §5.3).
 * scripts/build_stub.sh runs this through the C preprocessor with the
 * board's include/dual_mode/layouts/<board>.h.
 */

MEMORY
{
    /* The last 32 bytes hold the packer's manifest (manifest.h). */
    FLASH (rx) : ORIGIN = DM_STUB_BASE, LENGTH = DM_STUB_SIZE - 32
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
