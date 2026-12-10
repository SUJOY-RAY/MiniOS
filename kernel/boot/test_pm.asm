[BITS 16]
[ORG 0x7E00]

start:
    cli
    cld
    mov ax, 0x0000
    mov ds, ax
    mov ss, ax
    mov sp, 0x7E00

    ; Output 'M' to COM1 (real mode)
    mov dx, 0x3F8 + 5
.waitM:
    in al, dx
    and al, 0x20
    jz .waitM
    mov dx, 0x3F8
    mov al, 'M'
    out dx, al

    ; Load GDT
    lgdt [gdt_descriptor]

    ; Enter protected mode
    mov eax, cr0
    or eax, 1
    mov cr0, eax
    jmp 0x08:protected_mode

[BITS 32]
protected_mode:
    ; Output 'P' to COM1 (protected mode)
    mov dx, 0x3F8 + 5
.waitP:
    in al, dx
    and al, 0x20
    jz .waitP
    mov dx, 0x3F8
    mov al, 'P'
    out dx, al

    ; Halt
    cli
.halt:
    hlt
    jmp .halt

gdt_start:
    dq 0
gdt_code:
    dw 0xFFFF
    dw 0
    db 0
    db 0x9A
    db 0xCF   ; 32-bit code segment (D=1, L=0)
    db 0
gdt_data:
    dw 0xFFFF
    dw 0
    db 0
    db 0x92
    db 0xCF
    db 0
gdt_end:
gdt_descriptor:
    dw gdt_end - gdt_start - 1
    dq gdt_start

times 1024 - ($ - $$) db 0
