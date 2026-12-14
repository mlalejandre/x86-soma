# Parche 791: el Deconstructor completo (18): Commodore 64

Marca: `SOMA_791_DECO_C64`. Decimoctavo de la serie «el Deconstructor completo»: el Commodore 64 entra en el Deconstructor con todo
lo de los parches anteriores, con los cuatro archivos que abre SOMA: `.crt` (cartucho), `.prg` (programa), `.t64` (cinta) y
`.d64` (disco). Su procesador, el 6510, es el 6502 de la NES (`deco_6502.c`).

## La ROM del C64

Como para jugar, hace falta el KERNAL del jugador (y, si están, el BASIC y los caracteres), de `roms/bios`. El núcleo los busca
como en Consolas (`busca_bios(&EMU_C64, pieza, ...)`) y los manda al proceso aislado seguidos: 8 KB del KERNAL, 8 del BASIC y 4 de
los caracteres (`deco_pide_bios("c64")`). Sin el KERNAL, el error lo dice. Los cartuchos que no usan el BASIC van solo con el KERNAL.

## De dónde sale cada instrucción

c64.c avisa de cada instrucción (`deco_traza`, fuera de la partida guardada) y `c64_vista` dice qué ve la CPU en una dirección sin
tocar nada (el byte, la E/S o una ROM del C64). Lo que se ejecuta desde la RAM o desde un banco del cartucho se busca en el archivo,
como en el Lynx y el 32X (parches 789 y 790): el trozo que coincide queda con su dirección. Lo del KERNAL y el BASIC no es del juego.
En un `.d64` los trozos no pasan de un sector (254 bytes de datos); en un `.crt`, de un banco.

## Lo que sale

```
juego.txt        el formato, el nombre del cartucho (o dónde se carga el .prg) y la ficha
mapa.txt         consola: c64; cpu: 6510
codigo/c64_XX.asm   el archivo por cada 64 KB: cada trozo con rom y org; etiquetas L03_0810
tiles/sprites_XXXXX.png     los sprites que pintó el VIC-II (24x21; los de 4 colores, con cada punto doble), uno al lado de otro
tiles/caracteres_XXXXX.png  los juegos de caracteres (1 bit, 8x8)
fotos/, musica/ (WAV del SID), cobertura.txt (con la lista de trozos), vista_previa.png
```

Cada sprite son 63 bytes y en la memoria van de 64 en 64: `incpng "tiles/sprites_00850.png", c64spr, 3, 0, $00, $FF` mete 3
sprites (0: de 2 colores) y el byte 64 de cada uno menos del último. Un píxel cambiado va a su byte. Los caracteres usan el formato
`1bpp` de siempre.

## Pruebas

- `tests/test_deco_791.c` (en `make test`, con el KERNAL de prueba de `tests/c64_prueba_744.py`): un `.crt` de 8 KB hecho con el
  propio ensamblador que copia un sprite y 16 caracteres a la RAM, los enseña y lee el joystick. Con lo que solo hace izquierda con
  disparo (lo encuentra la exploración) y un salto que nunca se da. Da el mismo cartucho; el sprite y los caracteres salen en PNG; un
  píxel del sprite va a su byte; un cambio en el código llega; sin el KERNAL, el error.
- `tests/prueba_consolas_577.py` (con `SOLO=c64`): en QEMU, en el proceso de ring 3, con el cartucho y el KERNAL de prueba.
- De paso: el nombre `reconstruida.lyx` del Lynx sin cabecera (789) ya no pierde memoria.

## Lo siguiente

Las demás, una por parche (Amstrad CPC, Neo Geo Pocket, Neo Geo CD, Mega CD).
