/*
 * gb.ld -- link the Game Boy overlay (ovl_gb.c). Same layout as ../ovl.ld,
 * but this overlay has no heap: everything is static, and .bss must end
 * below the game control block in the last 256 bytes of the region
 * (player/ovl_abi.h OVL_GAME_CTL).
 */
ENTRY(ovl_entry)

MEMORY
{
    OVL (rwx) : ORIGIN = 0x01031000, LENGTH = 155648
}

SECTIONS
{
    .hdr ORIGIN(OVL) :
    {
        KEEP(*(.ovl_hdr))
    } > OVL

    .text : ALIGN(4)
    {
        *(.text*)
        *(.rodata*)
        . = ALIGN(4);
    } > OVL

    .data : ALIGN(4)
    {
        *(.data*)
        . = ALIGN(4);
    } > OVL
    _ovl_image_end = .;

    .bss (NOLOAD) : ALIGN(8)
    {
        _ovl_bss_start = .;
        *(.bss*)
        *(COMMON)
        . = ALIGN(8);
        _ovl_bss_end = .;
    } > OVL

    _ovl_heap_end = ORIGIN(OVL) + LENGTH(OVL) - 256;
    ASSERT(_ovl_bss_end <= _ovl_heap_end, "gb overlay runs into the game control block")

    /DISCARD/ : { *(.ARM.exidx*) *(.ARM.extab*) *(.comment) *(.ARM.attributes) }
}
