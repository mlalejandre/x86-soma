MEMORY { rom : ORIGIN = 0, LENGTH = 4M  ram : ORIGIN = 0xFF0000, LENGTH = 0xFE00 }
SECTIONS {
  .vectors 0 : { KEEP(*(.vectors)) } > rom
  .header 0x100 : { KEEP(*(.header)) } > rom
  .text 0x200 : { *(.text*) *(.rodata*) } > rom
  __data_rom = .;
  .data : AT(__data_rom) { __data_start = .; *(.data*) __data_end = .; } > ram
  .bss (NOLOAD) : { __bss_start = .; *(.bss*) *(COMMON) __bss_end = .; } > ram
  /DISCARD/ : { *(.comment) *(.note*) *(.eh_frame*) }
}
