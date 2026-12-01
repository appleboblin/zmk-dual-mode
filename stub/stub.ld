/* Corne dual-mode boot stub: 4 KiB at 0x26000 (SPEC §5.2, §5.3). */

MEMORY
{
    /* Last 32 bytes (0x26FE0) hold the packer's manifest (manifest.h). */
    FLASH (rx) : ORIGIN = 0x00026000, LENGTH = 4K - 32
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
