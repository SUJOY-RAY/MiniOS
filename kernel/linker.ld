/*
 * kernel/linker.ld
 * MiniOS kernel linker script (Milestone 2, Step 1).
 *
 * Produces a raw flat binary loaded by QEMU at 0x7C00 (-kernel).
 *
 * Layout:
 *   0x7C00 - boot entry (entry.asm) + GDT + paging tables + stack
 *   after  - kernel C code (.text, .rodata, .data, .bss from kernel.c)
 *
 * The boot entry sets up paging/long mode and jumps to kernel_main(),
 * which lives in the C code section.
 */

ENTRY(start)

SECTIONS
{
    /* Kernel starts at 0x7C00 (where QEMU -kernel loads a raw binary) */
    . = 0x7C00;

    /* Boot code and read-only data (GDT, paging tables, stack labels) */
    .text.boot : {
        *(.text.boot)
        *(.text)
        *(.rodata.boot)
        *(.rodata)
    }

    /* Writable data */
    .data.boot : {
        *(.data.boot)
        *(.data)
    }

    /* Zero-initialized data (includes kernel stack) */
    .bss.boot : {
        *(.bss.boot)
        *(.bss)
        . = ALIGN(4096);
    }

    /* Discard unneeded sections */
    /DISCARD/ : {
        *(.comment)
        *(.eh_frame)
        *(.note.*)
    }
}
