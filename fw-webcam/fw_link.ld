/* fw_link.ld - flash-resident webcam payload.
 * Image base 0x003AEBE4: the erased run 0x3AEBE4-0x3AFC00 before the
 * sparse-record cluster at 0x3AFC00 (verified all-0xFF by
 * build_flash_image.py). VMA == LMA ==
 * the NOR CS0 mirror at 0x00000000, so the code runs in place (XIP),
 * exactly like ps.bin. All mutable state is in .fwram (NOLOAD) placed
 * at the end of the init-table entry-5 zero block (0x043BF800). */

ENTRY(fw_hook_entry)

MEMORY
{
    FLASH (rx)  : ORIGIN = 0x003AEBE4, LENGTH = 0x101C /* erased run before 0x3AFC00 records */
    FWRAM (rw)  : ORIGIN = 0x043BF800, LENGTH = 0x400
}

SECTIONS
{
    .text : {
        KEEP(*(.text.fwhook))
        KEEP(*(.text.fwprov))
        *(.text*)
    } > FLASH

    .rodata : { *(.rodata*) . = ALIGN(4); } > FLASH

    .arm.exidx : { *(.ARM.exidx*) } > FLASH

    .fwram (NOLOAD) : { KEEP(*(.fwram)) *(.bss*) *(COMMON) . = ALIGN(4); } > FWRAM

    /DISCARD/ : { *(.ARM.attributes) *(.comment) *(.note*) *(.data*) *(.bss*) *(COMMON) }
}
