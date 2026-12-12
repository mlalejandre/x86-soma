MEMORY { rom : ORIGIN = 0x08000000, LENGTH = 1M  iwram : ORIGIN = 0x03000000, LENGTH = 30K  ewram : ORIGIN = 0x02000000, LENGTH = 256K }
SECTIONS {
  .text : { *(.cabecera) *(.text*) *(.rodata*) . = ALIGN(4); } > rom
  .iwram : { __iw_ini = .; *(.iwram) . = ALIGN(4); __iw_fin = .; } > iwram AT > rom
  __iw_rom = LOADADDR(.iwram);
  .data : { __d_ini = .; *(.data*) . = ALIGN(4); __d_fin = .; } > ewram AT > rom
  __d_rom = LOADADDR(.data);
  .bss (NOLOAD) : { __b_ini = .; *(.bss*) *(COMMON) . = ALIGN(4); __b_fin = .; } > ewram
}
