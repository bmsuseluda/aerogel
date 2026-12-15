/*
 * ovl.ld -- link a Core B codec overlay to run from the work buffer
 * (player/ovl_abi.h). The image file = header + code + rodata + data, in
 * place (it is loaded into RAM as-is, so .data needs no copy); .bss follows
 * and is zeroed by the loader; the heap is the rest of the region.
 *
 * .data must never be written: the AP does not reload an overlay that is
 * already in RAM, so Core B re-checks the CRC (which covers .data) and
 * restarts from the same bytes at every OPEN. Keep state in .bss or the heap.
 * (aac.bin's .data is FAAD tables that lack `const` but are read-only.)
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

    _ovl_heap_end = ORIGIN(OVL) + LENGTH(OVL);
    ASSERT(_ovl_bss_end + 16384 <= _ovl_heap_end, "overlay leaves under 16 KiB of heap")

    /DISCARD/ : { *(.ARM.exidx*) *(.ARM.extab*) *(.comment) *(.ARM.attributes) }
}
