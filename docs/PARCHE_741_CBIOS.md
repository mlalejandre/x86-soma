# Parche 741: el MSX funciona sin poner ninguna BIOS (C-BIOS incluida)

Marcador: `SOMA_741_CBIOS`.

## El fallo

El MSX necesita una BIOS. Sin ninguna en `roms/bios`, ningún juego arrancaba: «parece que arranca, se va a pantalla negra y se
cierra». Con C-BIOS, la BIOS libre, funcionaba (probado en QEMU con una MegaROM Konami y una ROM de 16 KB).

## El arreglo

SOMA trae C-BIOS 0.33 del MSX1, la versión internacional, en `third_party/cbios`:

- `cbios_main_msx1.rom`, 32 KB;
- `cbios_logo_msx1.rom`, 16 KB;
- licencia BSD, con el texto en `LICENCIA.txt`, que viene de openMSX.

Va incrustada con `.incbin` en `src/apps/emu_bios_libres.c`.

- `busca_bios` (`md_app.c`) busca primero en el disco, como siempre: junto al juego, en `roms/bios`, etc. Si no encuentra
  ninguna pieza con esos nombres, usa la libre de SOMA. La deja en `/tmp/soma_bios_<nombre>` (en memoria) y de ahí la lee el
  proceso de la consola, igual que una BIOS del disco.
- Si tienes la BIOS de tu MSX (`MSX.ROM`), se usa esa. El logo de C-BIOS no se añade, porque solo se usa cuando la primera
  pieza tampoco está en el disco.
- C-BIOS arranca cartuchos. No tiene BASIC, ni cinta, ni disco.

## Pruebas

- `test_mdapp_372` (+3): sin `MSX.ROM`, el MSX arranca con C-BIOS. La C-BIOS de 32 KB queda en `/tmp` y el cartucho de prueba
  enseña su imagen.
- QEMU, `msxcb`: el cartucho de prueba sin BIOS se juega, se guarda y se carga.
