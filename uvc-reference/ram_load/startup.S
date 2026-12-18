/* startup.S - minimal ARM926 startup for the IT5031 UVC beacon.
 *
 * Context: loaded by spd_dump as the second FDL stage (RAM base
 * 0x14000000, the slot the firmware's own FDL2 uses) and entered there
 * by the loader. Assumptions (per the fpdoom/barebox context, proven on
 * SC6531E): MMU off, interrupts masked, RAM at the load address is
 * usable, USB controller already clocked and powered by the boot chain.
 * If a later port needs clock/ADI init, see fpdoom init_sc6531e.h
 * (CPU 208 MHz: MEM4(0x8b00004c)=a|3, ADI: 0x8b0010a8, 0x8b001068,
 * 0x8b002068; init is OPTIONAL here because USB was already initialized
 * by the bootloader - same assumption as fpdoom usbio.c INIT_USB).
 *
 * Entry: the first instruction of the image is executed at 0x14000000,
 * so a small branch table sits at offset 0.
 */
    .arm
    .section .vectors, "ax"
    .global _start
_start:
    b       reset_handler            /* offset 0: loader entry        */
    b       reset_handler            /* undef                         */
    b       reset_handler            /* svc                           */
    b       irq_dummy                /* irq (polled mode - should not fire) */
    b       reset_handler            /* fiq                           */

    .section .text.startup, "ax"
reset_handler:
    /* interrupts already masked by the boot chain; keep it that way
     * (ARMv5TE: set I/F bits in CPSR - no cpsid on ARM926) */
    mrs     r0, cpsr
    orr     r0, r0, #0xc0
    msr     cpsr_c, r0

    /* stack: place it below the image, growing down (image runs at
     * 0x14000000; the 64 KiB window below is FDL1-reserved scratch) */
    ldr     sp, =__stack_top

    /* zero .bss */
    ldr     r0, =__bss_start
    ldr     r1, =__bss_end
    mov     r2, #0
1:  cmp     r0, r1
    strlo   r2, [r0], #4
    blo     1b

    /* .data is linked LMA==VMA in this image (no copy needed) */

    /* jump to the payload */
    bl      beacon_main

    /* beacon_main never returns; if it does, park (ARM926 has no wfi) */
park:
    nop
    b       park

irq_dummy:
    subs    pc, lr, #4

    .section .note.GNU-stack, "", %progbits
