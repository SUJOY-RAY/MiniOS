; kernel/boot/boot.asm
; MiniOS stage-1 boot sector (512 bytes).
;
; Loads the kernel (stored in floppy sectors 2+) into memory at 0x7E00,
; then jumps to it. The kernel expects to be loaded at 0x7E00 and runs
; from there (it sets up long mode and jumps to kernel_main).
;
; Build: nasm -f bin boot/boot.asm -o boot/boot.bin
;        (must be exactly 512 bytes with 0xAA55 signature)

[BITS 16]
[ORG 0x7C00]

start:
    cli
    cld

    ; --- Set up segments ---
    mov ax, 0x0000
    mov ds, ax
    mov es, ax
    mov ss, ax
    mov sp, 0x7C00

    ; --- Read kernel sectors from floppy ---
    ; Read from drive 0, head 0, sector 2 (second sector on floppy)
    ; Load into ES:BX = 0x0000:0x7E00
    mov ax, 0x07E0
    mov es, ax              ; ES = 0x07E0 (so ES:0x0000 = 0x7E00)
    xor bx, bx              ; BX = 0x0000

    mov ah, 0x02            ; BIOS read sectors
    mov al, 64              ; read up to 64 sectors (32 KB) — enough for our kernel
    mov ch, 0               ; cylinder 0
    mov cl, 2               ; sector 2 (sector 1 is this boot sector)
    mov dh, 0               ; head 0
    mov dl, 0               ; drive 0 (floppy)
    int 0x13
    jc disk_error           ; jump if carry set (error)

    ; --- Jump to kernel at 0x7E00 ---
    jmp 0x07E0:0x0000

disk_error:
    mov si, .msg_err
    call print_str
    hlt
    jmp disk_error

.msg_err:
    db "Disk read error", 13, 10, 0

; --- Print null-terminated string at DS:SI ---
print_str:
    lodsb
    test al, al
    jz .done
    mov ah, 0x0E            ; BIOS teletype output
    int 0x10
    jmp print_str
.done:
    ret

times 510 - ($ - $$) db 0
dw 0xAA55
