# Makefile — MiniOS kernel (Milestone 2, Step 1+)
#
# Bare-metal x86_64 kernel built with NASM.
# Output: disk.img — a floppy disk image bootable by QEMU via -fda.
#
# Build flow:
#   1. boot/boot.asm   → stage-1 boot sector (512 bytes, loads kernel)
#   2. boot/entry.asm  → kernel code (loaded at 0x7E00 by boot sector)
#   3. Combine into disk.img (boot sector + kernel sectors)
#
# Run:   make run        (boot in QEMU with serial output)
#
# NOTE: No C cross-compiler is available via MSYS2 pacman, so the kernel
#       is currently 100% NASM assembly. C integration comes next once a
#       suitable x86_64-elf toolchain is available.

AS  := nasm
QEMU := qemu-system-x86_64

ASFLAGS := -f bin

# Stage-1 boot sector (exactly 512 bytes)
BOOT_SRC  := boot/boot.asm
BOOT_BIN  := boot/boot.bin

# Kernel main code (loaded at 0x7E00 by boot sector)
ENTRY_SRC := boot/entry.asm
ENTRY_BIN := boot/entry.bin

# Final disk image
IMG := disk.img

.PHONY: all clean run debug

all: $(IMG)

$(BOOT_BIN): $(BOOT_SRC)
	$(AS) $(ASFLAGS) $< -o $@

$(ENTRY_BIN): $(ENTRY_SRC)
	$(AS) $(ASFLAGS) $< -o $@

# Combine boot sector + kernel into a floppy disk image.
# The boot sector reads kernel sectors from the floppy and jumps to 0x7E00.
$(IMG): $(BOOT_BIN) $(ENTRY_BIN) make_disk.ps1
	powershell -File make_disk.ps1 $(BOOT_BIN) $(ENTRY_BIN) $(IMG)

run: $(IMG)
	$(QEMU) -machine q35 -cpu qemu64 \
		-drive file=$(IMG),format=raw,if=floppy \
		-serial stdio \
		-no-reboot -no-shutdown

debug: $(IMG)
	$(QEMU) -machine q35 -cpu qemu64 \
		-drive file=$(IMG),format=raw,if=floppy \
		-serial stdio \
		-s -S \
		-no-reboot -no-shutdown

clean:
	rm -f $(BOOT_BIN) $(ENTRY_BIN) $(IMG) *.img *.out *.log test_*.asm test_*.bin test_*.flp 2>/dev/null || true
