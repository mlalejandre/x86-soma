/* SOMA_781_DECO_GBA: el mapa del cartucho de prueba: la ROM en $08000000, la RAM interna en $03000000 */
ENTRY(_start)
MEMORY { rom : ORIGIN = 0x08000000, LENGTH = 32M  iwram : ORIGIN = 0x03000000, LENGTH = 32K }
SECTIONS {
  .text : { *(.text.inicio) *(.text*) *(.rodata*) *(.glue_7) *(.glue_7t) } > rom
  .bss : { *(.bss*) *(COMMON) } > iwram
  .data : { *(.data*) } > iwram
}
