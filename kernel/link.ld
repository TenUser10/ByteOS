ENTRY(_start)
SECTIONS
{
    . = 0x1000;
    .text ALIGN(0x10) : {
        *(.text)
    }
    .rdata ALIGN(0x10) : {
        *(.rdata)
        *(.rodata*)
    }
    .data ALIGN(0x10) : {
        *(.data)
    }
    .bss ALIGN(0x10) : {
        __bss_start__ = .;
        *(.bss)
        *(COMMON)
        __bss_end__ = .;
    }
}