ENTRY(acq_entry)
SECTIONS {
    . = 0x050c6f00;
    .text : {
        *(.text.entry)
        *(.text*)
        . = ALIGN(8);
        *(.rodata*)
    }
    /DISCARD/ : {
        *(.eh_frame*)
        *(.comment*)
        *(.note*)
        *(.bss*)
        *(.data*)
    }
}
