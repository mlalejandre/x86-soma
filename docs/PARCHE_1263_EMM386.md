# Parche 1263: D: y S:, también con EMM386

<!-- SOMA_1263_EMM386 -->

Va encima del 1262. El plan está en [SOMA_MAC.md](SOMA_MAC.md).

## Qué pasaba

El [1261](PARCHE_1261_UNIDADES.md) ponía solas las unidades D: (el CD) y S: (la carpeta compartida). Pero no salían en un 386 o un 486 en dos casos muy normales:

- con un gestor de memoria en `CONFIG.SYS` (`EMM386.EXE`, `JEMM386`, `JEMMEX`), porque DOS corre entonces en modo virtual y SOMA PC lo tomaba por un programa en modo protegido;
- con `DOS=HIGH,UMB`, porque el intérprete de órdenes queda por encima de los 640 KB y no se le reconocía.

Ahora salen en los dos. Dentro de Windows no se toca nada: si ya está en marcha, D: es cosa suya.

## Cómo está hecho

- `pcn_vigila` (`src/apps/pc_red.c`): vale el modo real y el virtual, y un intérprete hasta F000h.
- `tests/asm/pc_s_rom_1261.asm`: pregunta por Windows (INT 2Fh, 1600h) antes de instalarse.

## Comprobado

- `test_pc_emm_1263`: modo real, virtual y protegido, intérprete arriba, y dentro y fuera de Windows.
- FreeDOS 1.4 completo, instalado en el disco C: desde su CD. Con las cuatro opciones de su menú de arranque (JEMMEX, JEMMEX sin EMS, JEMM386 y HIMEMX) y en el 386, el 486 y el Pentium MMX: D: se lee y S: se lee y se escribe.
- **Sin comprobar**: el EMM386 de MS-DOS.

## Archivos protegidos

No toca ninguno.
