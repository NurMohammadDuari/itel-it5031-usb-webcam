/* link.ld - RAM-load beacon linker script.
 * Image base = 0x14000000 (the FDL2 slot on SC6531E, per the spd_dump
 * examples for this chip class). LMA == VMA: the loader places the whole
 * image in RAM, so no data copy step is needed at startup. */

ENTRY(_start)

MEMORY
{
    RAM (rwx) : ORIGIN = 0x14000000, LENGTH = 0x300000   /* 3 MiB window */
}

SECTIONS
{
    . = ORIGIN(RAM);

    .vectors : { KEEP(*(.vectors)) } > RAM

    .text : { *(.text.startup) *(.text*) } > RAM

    .rodata : { *(.rodata*) . = ALIGN(4); } > RAM

    .data : {
        __data_start = .;
        *(.data*) . = ALIGN(4);
        __data_end = .;
    } > RAM

    .bss (NOLOAD) : {
        __bss_start = .;
        *(.bss*) *(COMMON) . = ALIGN(4);
        __bss_end = .;
    } > RAM

    /* stack: top of the first 64 KiB below the image start */
    __stack_top = ORIGIN(RAM) + LENGTH(RAM);

    /DISCARD/ : { *(.ARM.exidx*) *(.ARM.attributes) *(.comment) *(.note*) }
}
