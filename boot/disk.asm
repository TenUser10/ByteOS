load_kernel:
    pusha
    mov ax, 0x0e31
    int 0x10

    mov si, dap
    mov ah, 0x42
    mov dl, [BOOT_DRIVE]
    int 0x13
    jc .disk_error

    mov ax, 0x0e32
    int 0x10
    popa
    ret

.disk_error:
    mov bx, MSG_DISK_ERR
    call print_16
    jmp $

align 4
dap:
    db 0x10
    db 0x00
    dw 48
    dw KERNEL_OFFSET
    dw 0x0000
    dq 1

MSG_DISK_ERR db "Disk read error", 0