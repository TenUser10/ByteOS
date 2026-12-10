[bits 32]
section .text
global _start
extern byteos_main
extern __bss_start__
extern __bss_end__

_start:
    cli
    mov ax, 0x10
    mov ds, ax
    mov es, ax
    mov fs, ax
    mov gs, ax
    mov ss, ax
    mov esp, 0x90000

    mov edi, __bss_start__
    mov ecx, __bss_end__
    sub ecx, edi
    xor eax, eax
    rep stosb

    call byteos_main
    hlt
    jmp $