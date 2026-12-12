# C-BIOS (BIOS libre del MSX)

`cbios_main_msx1.rom` (32 KB) y `cbios_logo_msx1.rom` (16 KB) son la versión 0.33 de C-BIOS, la BIOS libre del MSX1
internacional. Se descargaron de `Contrib/cbios` de openMSX, que la distribuye con su emulador.

- Web: https://cbios.github.io/
- Licencia: BSD de dos cláusulas. El texto completo está en `LICENCIA.txt` y hay que conservarlo con los archivos.

SOMA la incluye con `.incbin` (`src/apps/emu_bios_libres.c`, parche 741). Consolas la usa cuando no encuentra ninguna BIOS
del MSX en `roms/bios`. Si pones la tuya (`MSX.ROM`), se usa esa.

C-BIOS arranca cartuchos (ROM). No tiene BASIC, ni cinta, ni disco.
