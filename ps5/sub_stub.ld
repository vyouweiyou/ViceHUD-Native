SECTIONS {
  . = 0x0;
  .text : {
    *(.text.entry)
    *(.text*)
    *(.rodata*)
  }
  /DISCARD/ : { *(.comment) *(.eh_frame*) *(.note*) }
}
