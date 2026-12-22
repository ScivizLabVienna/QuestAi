ENTRY(_start)
SECTIONS {
    . = 0x40080000;
    .text : { KEEP(*(.text.start)) *(.text*) }
    .rodata : { *(.rodata*) }
    .data : { *(.data*) }
    .bss (NOLOAD) : ALIGN(16) {
        __bss = .; *(.bss*) *(COMMON) . = ALIGN(16); __bss_end = .;
    }
    . = ALIGN(16) + 65536;
    __stack_top = .;
    /DISCARD/ : { *(.comment*) *(.note*) *(.eh_frame*) }
}
