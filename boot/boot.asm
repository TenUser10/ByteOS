[org 0x7c00]
KERNEL_OFFSET equ 0x1000

    xor ax, ax
    mov ds, ax
    mov es, ax
    mov ss, ax
    mov bp, 0x9000
    mov sp, bp

    mov [BOOT_DRIVE], dl

    mov bx, MSG_REAL
    call print_16

    call load_kernel
    mov ax, 0x0e4b
    int 0x10
    call switch_to_pm

    jmp $

%include "boot/print_16.asm"
%include "boot/disk.asm"
%include "boot/gdt.asm"
%include "boot/print_32.asm"
%include "boot/switch_pm.asm"

[bits 32]
BEGIN_PM:
    mov ebx, MSG_PM
    call print_32
    jmp KERNEL_OFFSET

BOOT_DRIVE db 0
MSG_REAL db "ByteOS Booting...", 13, 10, 0
MSG_PM db "32-bit Mode OK", 0

times 510 - ($ - $$) db 0
dw 0xaa55