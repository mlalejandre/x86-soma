# SOMA MAC: el plan y cómo seguir

<!-- SOMA_1222_MAC -->

SOMA MAC es un Macintosh de los primeros dentro de SOMA, hermano de [SOMA PC](SOMA_PC.md). Lo pidió el autor el 27-12-2026: «un análogo de SOMA PC pero para
los Mac», entregado por parches y con la estética, con discreción, de aquellos Mac.

## Las ROM

Un Mac no arranca sin su ROM: lleva dentro la mitad del sistema. Es de Apple, así que **no va en el repositorio ni se descarga desde aquí: la pone el autor**
(lo dijo él el 27-12: «de eso me encargo yo»). El programa dice en qué carpeta van y cuál le falta a cada máquina:

```
Mi unidad / SOMA MAC / ROM
```

Da igual el nombre del archivo: se reconocen por sus cuatro primeros bytes, que son su suma de comprobación.

## Las máquinas

| Mac | Procesador | Pantalla | Estado |
|---|---|---|---|
| Apple 1 | 6502 a 1,02 MHz | texto de 40 x 24; sin discos; arranca sin ROM | 1243 y 1250 |
| Apple II | 6502 a 1,02 MHz | color, 280 x 192; disquetes de 140 KB | 1243 |
| Lisa | 68000 a 5 MHz, con su MMU | 720 x 364, blanco y negro; un disquete de 400 KB y un ProFile | 1251 |
| 128K, 512K | 68000 a 7,83 MHz | 512 x 342, blanco y negro; solo disquetes de 400 KB | 1241 |
| Plus, SE, Classic | 68000 a 7,83 MHz | 512 x 342, blanco y negro | 1224 |
| II | 68020 y 68881 a 15,7 MHz, sin MMU | color, tarjeta propia | 1241 |
| SE/30 | 68030 y 68882 a 15,7 MHz | 512 x 342, blanco y negro | 1241 |
| LC, LC II, Color Classic | 68020 y 68030 a 15,7 MHz | color, en la placa | 1244 |
| Classic II | 68030 a 15,7 MHz | 512 x 342, blanco y negro | 1244 |
| IIx, IIcx | 68030 y 68882 a 15,7 MHz | color, tarjeta propia | 1241, 1226 |
| IIci | 68030 y 68882 a 25 MHz | color, tarjeta propia | 1242 |
| LC III, IIvx | 68030 a 25 y 32 MHz | color, en la placa | 1244 |
| LC 475, Centris 650, Quadra 650, Performa 580 y 630 | 68040 a 25 y 33 MHz | color, en la placa | 1249 |

## Decisiones

- **El 68000 es el de la Mega Drive** (`md_m68k.c`), que ya pasa las pruebas de SingleStepTests.
- **La disquetera no se imita pulso a pulso.** Cuando la ROM va a ejecutar una de las cinco entradas de su controlador (`.Sony`), la máquina salta a uno propio
  (`tests/asm/mac_sony_1222.s`). Así valen los disquetes de 400, 800 y 1440 KB y los discos duros de cualquier tamaño, y la ROM no se toca.
- **El puntero va donde el de SOMA**: se escribe en la memoria baja del Mac, sin capturar el ratón.
- **Todo con enteros**, como las demás máquinas, y en su proceso de ring 3.
- **Sin una ROM aquí, no se ha visto arrancar ningún sistema de Apple.** Se prueba con una ROM propia (`tests/asm/mac_rom_1222.c`). Lo que falle con la de
  verdad se busca con `abrir somamac informe`.
- No se copia código de otros emuladores (los registros del V8, del VASP y del Sonora se contrastaron con lo que documenta MAME). Las fuentes son los libros de Apple («Inside Macintosh», «Guide to the Macintosh Family Hardware») y las hojas de los chips.

## Números de parche

Los de SOMA MAC siguen a los de SOMA PC: el siguiente es el 1272, sea de lo que sea.

## Fases

- [x] 1222 la máquina: Plus, SE y Classic.
- [x] 1223 discos HFS: hacerlos, enseñarlos al Mac y leerlos (`mac_hfs.c`).
- [x] 1224 proceso aislado y ventana, con la carpeta de las ROM y la compartida.
- [x] 1225 el procesador: 68020, 68030, su MMU y el 68882 (`mac_cpu.c`).
- [x] 1226 el Macintosh IIcx, en color (`mac_ii.c`), y el informe con rastro.
- [x] 1241 el 128K, el 512K, el II, el IIx y el SE/30, y la ventana en filas.
- [x] 1242 el IIci: el RBV en lugar del segundo VIA.
- [x] 1243 el Apple 1 y el Apple II (`ap_maq.c`).
- [x] 1244 LC, LC II, Classic II, Color Classic, LC III y IIvx, con el vídeo en la placa y Egret o Cuda para el ADB (`mac_lc.c`, `mac_egret.c`).
- [x] 1251 el Lisa (`lisa_maq.c`).
- [ ] Comprobarlos con sus ROM (el IIcx ya arranca en el equipo del autor) y corregir lo que salga en `informe.txt`.
- [x] 1248 y 1249 los de 68040: el procesador (`mac_cpu_040.inc`) y las placas (`mac_040.c`).

## Dónde está cada cosa

- `src/apps/mac_maq.[ch]`: memoria, VIA, sonido, pantalla y el informe. `mac_disco.c`: los discos. `mac_entrada.c`: teclado del Plus, ADB y reloj.
- `src/apps/mac_hfs.[ch]`: volúmenes HFS y MacBinary.
- `src/apps/mac_rom.c`: los modelos (los nuevos, al final: el número se guarda) y para cuáles vale cada ROM. `mac_motor.[ch]`: las órdenes de la ventana sobre la máquina.
- `src/apps/mac_app.[ch]`: la ventana; `mac_aspecto.[ch]`, sus dibujos; `mac_comparte.[ch]`, la carpeta compartida. Con la máquina solo habla el hilo `somamac`.
- `src/user/macsvc.c` y `src/core/mac_abi.h`: el proceso. Si cambia `struct maq_ctl` o `mac_req`, sube `MAQ_VERSION`.
- `src/apps/mac_ii.c`: los Mac II y su tarjeta de vídeo; `mac_ii_rom.h` lo hace `tests/asm/mac_ii_1226.py`.
- `src/apps/mac_lc.c`: la familia LC y el IIvx (memoria, vídeo, sonido y segundo VIA en un chip). `mac_egret.c`: el que lleva el ADB, el reloj y los ajustes.
- `src/apps/lisa_maq.[ch]`: el Lisa. No comparte nada con los Mac, salvo la ventana y el 68000. Su ROM de prueba la junta `tests/asm/lisa_rom_1251.py`.
- `src/apps/mac_040.c`: los del 68040 (DAFB, Valkyrie, IOSB y compañía).
- `src/apps/mac_cpu.c` y sus `.inc`: el 68030 y el 68040. Si se toca, `python3 tools/mac_prueba_cpu.py 1 40000`, con `MODELO=40` y sin él, y `tools/mac_prueba_mmu.py`.
- `src/apps/mac_sony.h`: los bytes del controlador de discos propio, hechos por `tests/asm/mac_sony_1222.py`.

## Cómo se prueba

```
make test                                                       # las test_mac_*
python3 tests/prueba_somamac_1224.py CARPETA                    # en QEMU, con capturas; y prueba_somamac_color_1226.py
python3 tests/asm/mac_sony_1222.py; python3 tests/asm/mac_rom_1222.py      # rehacen lo que va en ensamblador (binutils y gcc para m68k)
```

Con las hfsutils instaladas, las pruebas de HFS las usan de juez. Si algo se para dentro de la máquina, `abrir somamac informe` dice dónde, y deja `informe.txt` en la carpeta SOMA MAC.
