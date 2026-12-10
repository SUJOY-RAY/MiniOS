/*
 * kernel/kernel.c
 * MiniOS kernel main (Milestone 2, Step 1).
 *
 * Minimal first kernel: initializes a serial port for debug output,
 * prints a banner, then halts. Subsystems (memory, interrupts, process,
 * syscalls, fs) are added in later steps.
 */

#include "minios_types.h"
#include <stdint.h>

/* Forward declarations for port I/O (defined below) */
static inline void outb(uint16_t port, uint8_t value);
static inline uint8_t inb(uint16_t port);

/* COM1 I/O port */
#define COM1_PORT 0x3F8

/* Serial register offsets */
#define REG_THR  0   /* Transmitter Holding Register (write) */
#define REG_IER  1   /* Interrupt Enable Register */
#define REG_FCR  2   /* FIFO Control Register (write) */
#define REG_LCR  3   /* Line Control Register */
#define REG_MCR  4   /* Modem Control Register */
#define REG_LSR  5   /* Line Status Register */
#define REG_DLL  0   /* Divisor Latch Low (when DLAB=1) */
#define REG_DLM  1   /* Divisor Latch High (when DLAB=1) */

static void serial_init(void) {
    /* DLAB = 1 to access divisor registers */
    outb(COM1_PORT + REG_LCR, 0x80);

    /* Baud rate divisor = 115200 baud (divisor = 1) */
    outb(COM1_PORT + REG_DLL, 0x01);
    outb(COM1_PORT + REG_DLM, 0x00);

    /* DLAB = 0: 8 data bits, no parity, 1 stop bit */
    outb(COM1_PORT + REG_LCR, 0x03);

    /* Enable FIFO, clear TX/RX queues */
    outb(COM1_PORT + REG_FCR, 0x07);

    /* RTS/DTR set */
    outb(COM1_PORT + REG_MCR, 0x03);
}

static void serial_putc(char c) {
    /* Wait until transmitter holding register is empty */
    while ((inb(COM1_PORT + REG_LSR) & 0x20) == 0) {
        /* spin */
    }
    outb(COM1_PORT + REG_THR, c);
}

static void serial_puts(const char *s) {
    while (*s) {
        serial_putc(*s++);
    }
}

/* ------------------------------------------------------------------ */
/* Minimal port I/O (inline assembly, x86_64)                         */
/* ------------------------------------------------------------------ */

static inline void outb(uint16_t port, uint8_t value) {
    __asm__ volatile ("outb %b0, %w1" : : "a"(value), "d"(port));
}

static inline uint8_t inb(uint16_t port) {
    uint8_t value;
    __asm__ volatile ("inb %w1, %b0" : "=a"(value) : "d"(port));
    return value;
}

/* ------------------------------------------------------------------ */
/* kernel_main                                                        */
/* ------------------------------------------------------------------ */

void kernel_main(void) {
    serial_init();

    serial_puts("MiniOS Kernel v0.1 (Milestone 2, Step 1)\n");
    serial_puts("  Entered long mode successfully.\n");
    serial_puts("  Kernel running in 64-bit mode.\n");
    serial_puts("  Halting...\n");

    /* Halt forever */
    for (;;) {
        __asm__ volatile ("hlt" ::: "memory");
    }
}
