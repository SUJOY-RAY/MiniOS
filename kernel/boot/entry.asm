; kernel/boot/entry.asm
; MiniOS kernel main code (loaded at 0x7E00 by boot sector).
;
; Boot flow:
;   1. Boot sector loads this binary at 0x7E00 from floppy sectors 2+.
;   2. Set up segments and stack in real mode.
;   3. Load GDT, enter protected mode (32-bit).
;   4. Enable PAE paging, switch to long mode (64-bit).
;   5. Jump to kernel_main (64-bit code below).
;
; Build: nasm -f bin boot/entry.asm -o boot/entry.bin
; Run:   qemu-system-x86_64 -fda disk.img -serial stdio

[BITS 16]
[ORG 0x7E00]

start:
    cli                     ; clear interrupts
    cld                     ; direction flag = forward

    ; --- Set up segment registers ---
    mov ax, 0x0000
    mov ds, ax              ; DS = 0 (real-mode data at 0x0000)
    mov ss, ax
    mov sp, 0x7C00          ; stack grows downward from load address

    ; --- Early debug: output 'M' to COM1 (real mode) ---
    mov dx, 0x3F8 + 5       ; LSR
.wait1:
    in  al, dx
    and al, 0x20
    jz  .wait1
    mov dx, 0x3F8 + 0       ; THR
    mov al, 'M'
    out dx, al

    ; --- Load GDT ---
    lgdt [gdt_descriptor]

    ; --- Enter protected mode ---
    mov eax, cr0
    or  eax, 1              ; set PE bit
    mov cr0, eax

    ; Far jump to flush pipeline and load CS with code segment selector
    jmp 0x08:protected_mode

[BITS 32]
protected_mode:
    ; Debug: output 'P' (reached protected mode)
    mov dx, 0x3F8 + 5
.waitP:
    in  al, dx
    and al, 0x20
    jz  .waitP
    mov dx, 0x3F8
    mov al, 'P'
    out dx, al

    ; Set up data segment registers (GDT data segment = 0x18)
    mov ax, 0x18
    mov ds, ax
    mov ss, ax
    mov es, ax
    mov fs, ax
    mov gs, ax

    ; Set up a 32-bit stack
    mov esp, 0x90000

    ; --- Enable PAE paging (required for long mode) ---
    mov eax, cr4
    or  eax, (1 << 5)       ; set PAE bit
    mov cr4, eax

    ; Load PDPTE table address into CR3
    mov eax, pdpte_table
    mov cr3, eax

    ; Enable long mode (IA32_EFER.LME)
    mov ecx, 0xC0000080     ; IA32_EFER MSR
    rdmsr
    or  eax, (1 << 8)       ; set LME bit
    wrmsr

    ; Enable paging (PG bit) -> we are now in long mode
    mov eax, cr0
    or  eax, (1 << 31)      ; set PG bit
    mov cr0, eax

    ; Far jump to 64-bit code segment (0x10) to enter long mode properly
    jmp 0x10:long_mode

[BITS 64]
long_mode:
    ; Debug: output 'L' (reached long mode)
    mov dx, 0x3F8 + 5
.waitL:
    in  al, dx
    and al, 0x20
    jz  .waitL
    mov dx, 0x3F8
    mov al, 'L'
    out dx, al

    ; Set up 64-bit data segments (segment bases ignored in 64-bit mode)
    mov ax, 0x18
    mov ds, ax
    mov es, ax
    mov ss, ax
    mov fs, ax
    mov gs, ax

    ; Set up a 64-bit stack (stack is at end of binary)
    mov rsp, kernel_stack_top

    ; Zero general-purpose registers (clean state)
    xor rax, rax
    xor rbx, rbx
    xor rcx, rcx
    xor rdx, rdx
    xor rsi, rsi
    xor rdi, rdi
    xor rbp, rbp
    xor r8,  r8
    xor r9,  r9
    xor r10, r10
    xor r11, r11
    xor r12, r12
    xor r13, r13
    xor r14, r14
    xor r15, r15

    ; --- Call the kernel main ---
    call kernel_main

    ; If kernel_main returns, halt forever
.halt:
    hlt
    jmp .halt

; ========================================================================
; GDT (Global Descriptor Table)
; ========================================================================
;   0x00: null
;   0x08: 32-bit code segment (for protected mode entry)
;   0x10: 64-bit code segment (for long mode)
;   0x18: data segment
; ========================================================================
gdt_start:
    dq 0x0000000000000000   ; null descriptor

gdt_code32:                 ; 0x08: 32-bit code
    dw 0xFFFF               ; limit low
    dw 0x0000               ; base low
    db 0x00                 ; base middle
    db 0x9A                 ; present, ring 0, code, executable, readable
    db 0xCF                 ; G=1, D=1, L=0, limit high=F
    db 0x00                 ; base high

gdt_code64:                 ; 0x10: 64-bit code
    dw 0xFFFF               ; limit low
    dw 0x0000               ; base low
    db 0x00                 ; base middle
    db 0x9A                 ; present, ring 0, code, executable, readable
    db 0xAF                 ; G=1, D=0, L=1, limit high=F
    db 0x00                 ; base high

gdt_data:                   ; 0x18: data
    dw 0xFFFF
    dw 0x0000
    db 0x00
    db 0x92                 ; present, ring 0, data, writable
    db 0xCF                 ; limit high, granularity
    db 0x00

gdt_end:

gdt_descriptor:
    dw gdt_end - gdt_start - 1   ; limit
    dq gdt_start                  ; base

; ========================================================================
; Paging tables (identity-map first 2MB) - minimal for reaching kernel_main
; ========================================================================
align 4096
pml4_table:
    dq pdpte_table + 3        ; present, read/write

align 4096
pdpte_table:
    dq pd_table + 3           ; present, read/write

align 4096
pd_table:
    ; entry 0: identity-map first 2MB via 2MB huge page
    dq 0x83                   ; present, read/write, huge page (PS bit), base=0
    times 510 dq 0            ; remaining entries unused

; ========================================================================
; Serial port (COM1) driver for debug output
; ========================================================================

COM1_PORT  equ 0x3F8

REG_THR    equ 0   ; Transmitter Holding Register (write)
REG_IER    equ 1   ; Interrupt Enable Register
REG_FCR    equ 2   ; FIFO Control Register (write)
REG_LCR    equ 3   ; Line Control Register
REG_MCR    equ 4   ; Modem Control Register
REG_LSR    equ 5   ; Line Status Register
REG_DLL    equ 0   ; Divisor Latch Low   (when DLAB=1)
REG_DLM    equ 1   ; Divisor Latch High  (when DLAB=1)

; Initialize COM1 at 115200 baud, 8N1
serial_init:
    ; DLAB = 1 to access divisor registers
    mov dx, COM1_PORT + REG_LCR
    mov al, 0x80
    out dx, al

    ; Baud rate divisor = 1 (115200 baud)
    mov dx, COM1_PORT + REG_DLL
    mov al, 0x01
    out dx, al
    mov dx, COM1_PORT + REG_DLM
    mov al, 0x00
    out dx, al

    ; DLAB = 0: 8 data bits, no parity, 1 stop bit
    mov dx, COM1_PORT + REG_LCR
    mov al, 0x03
    out dx, al

    ; Enable FIFO, clear TX/RX queues
    mov dx, COM1_PORT + REG_FCR
    mov al, 0x07
    out dx, al

    ; RTS/DTR set
    mov dx, COM1_PORT + REG_MCR
    mov al, 0x03
    out dx, al
    ret

; Write a character to COM1 (AL = char)
serial_putc:
    push dx
    push ax
.wait_txe:
    mov dx, COM1_PORT + REG_LSR
    in  al, dx
    and al, 0x20          ; THRE (Transmitter Holding Register Empty)
    jz  .wait_txe
    pop ax
    mov dx, COM1_PORT + REG_THR
    out dx, al
    pop dx
    ret

; Write a null-terminated string to COM1 (DS:SI = string)
serial_puts:
    push ax
    push si
.loop:
    lodsb                  ; AL = [SI], SI++
    test al, al
    jz  .done
    call serial_putc
    jmp .loop
.done:
    pop si
    pop ax
    ret

; ========================================================================
; kernel_main — 64-bit kernel entry
; ========================================================================

kernel_main:
    call serial_init

    lea si, [msg_banner]
    call serial_puts

    lea si, [msg_longmode]
    call serial_puts

    lea si, [msg_halt]
    call serial_puts

.halt_loop:
    hlt
    jmp .halt_loop

; ========================================================================
; Strings
; ========================================================================

msg_banner:
    db "MiniOS Kernel v0.1 (Milestone 2, Step 1)", 13, 10, 0
msg_longmode:
    db "  Entered long mode successfully. 64-bit kernel running.", 13, 10, 0
msg_halt:
    db "  Halting...", 13, 10, 0

; ========================================================================
; Kernel stack (16 KB)
; ========================================================================
align 16
kernel_stack:
    resb 16384               ; 16 KB stack
kernel_stack_top:

; No boot sector padding/signature needed for QEMU -kernel.
; The binary is loaded at 0x7C00 and execution starts at 'start'.
