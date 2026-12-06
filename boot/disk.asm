load_kernel:
    pusha
    push dx
    mov ah, 0x02
    mov al, 24
    mov ch, 0x00
    mov dh, 0x00
    mov cl, 0x02
    mov dl, [BOOT_DRIVE]
    mov bx, KERNEL_OFFSET
    int 0x13
    jc .disk_error
    pop dx
    cmp al, 24
    jne .sectors_error
    popa
    ret
.disk_error:
    pop dx
    mov bx, MSG_DISK_ERR
    call print_16
    jmp $
.sectors_error:
    pop dx
    mov bx, MSG_SEC_ERR
    call print_16
    jmp $

MSG_DISK_ERR db "Disk read error", 0
MSG_SEC_ERR db "Sector count mismatch", 0