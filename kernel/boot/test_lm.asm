[BITS 16]
[ORG 0x7E00]

start:
    cli
    cld
    mov ax, 0x0000
    mov ds, ax
    mov ss, ax
    mov sp, 0x7E00

    ; Output 'M' (real mode)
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
    ; Output 'P' (protected mode)
    mov dx, 0x3F8 + 5
.waitP:
    in al, dx
    and al, 0x20
    jz .waitP
    mov dx, 0x3F8
    mov al, 'P'
    out dx, al

    ; Set up segments
    mov ax, 0x18
    mov ds, ax
    mov ss, ax
    mov es, ax
    mov esp, 0x90000

    ; Enable PAE paging
    mov eax, cr4
    or eax, (1 << 5)
    mov cr4, eax

    ; Load PDPTE
    mov eax, pdpte_table
    mov cr3, eax

    ; Enable long mode
    mov ecx, 0xC0000080
    rdmsr
    or eax, (1 << 8)
    wrmsr

    ; Enable paging
    mov eax, cr0
    or eax, (1 << 31)
    mov cr0, eax

    ; Jump to long mode (64-bit code segment)
    jmp 0x10:long_mode

[BITS 64]
long_mode:
    ; Output 'L' (long mode)
    mov dx, 0x3F8 + 5
.waitL:
    in al, dx
    and al, 0x20
    jz .waitL
    mov dx, 0x3F8
    mov al, 'L'
    out dx, al

    ; Halt
    cli
.halt:
    hlt
    jmp .halt

; GDT: separate 32-bit and 64-bit code segments
gdt_start:
    dq 0                              ; null
gdt_code32:                           ; 0x08: 32-bit code (for protected mode entry)
    dw 0xFFFF
    dw 0
    db 0
    db 0x9A
    db 0xCF   ; G=1, D=1, L=0, limit=F
    db 0
gdt_code64:                           ; 0x10: 64-bit code (for long mode)
    dw 0xFFFF
    dw 0
    db 0
    db 0x9A
    db 0xAF   ; G=1, D=0, L=1, limit=F
    db 0
gdt_data:                             ; 0x18: data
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

; Paging tables (identity map first 2MB)
align 4096
pml4_table:
    dq pdpte_table + 3
align 4096
pdpte_table:
    dq pd_table + 3
align 4096
pd_table:
    dq 0x83      ; 2MB huge page, present, RW
    times 510 dq 0

; No padding needed — loaded as multiple sectors by boot sector
