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
| Plus, SE, Classic | 68000 a 7,83 MHz | 512 x 342, blanco y negro | 1224 |
| LC, LC II, Color Classic | 68020 y 68030 a 16 MHz | color | plan |
| LC III, IIcx, IIvx | 68030 | color | plan |
| LC 475, Centris 650, Quadra 650, Performa 580 y 630 | 68040 | color | más adelante |

## Decisiones

- **El 68000 es el de la Mega Drive** (`md_m68k.c`), que ya pasa las pruebas de SingleStepTests.
- **La disquetera no se imita pulso a pulso.** Cuando la ROM va a ejecutar una de las cinco entradas de su controlador (`.Sony`), la máquina salta a uno propio
  (`tests/asm/mac_sony_1222.s`). Así valen los disquetes de 400, 800 y 1440 KB y los discos duros de cualquier tamaño, y la ROM no se toca.
- **El puntero va donde el de SOMA**: se escribe en la memoria baja del Mac, sin capturar el ratón.
- **Todo con enteros**, como las demás máquinas, y en su proceso de ring 3.
- **Sin una ROM aquí, no se ha visto arrancar ningún sistema de Apple.** Se prueba con una ROM propia (`tests/asm/mac_rom_1222.c`). Lo que falle con la de
  verdad se busca con `abrir somamac informe`.
- No se copia código de otros emuladores. Las fuentes son los libros de Apple («Inside Macintosh», «Guide to the Macintosh Family Hardware») y las hojas de los chips.

## Números de parche

Los de SOMA MAC siguen a los de SOMA PC: el siguiente es el 1226, sea de lo que sea.

## Fases

- [x] 1222 la máquina: Plus, SE y Classic.
- [x] 1223 discos HFS: hacerlos, enseñarlos al Mac y leerlos (`mac_hfs.c`).
- [x] 1224 proceso aislado y ventana, con la carpeta de las ROM y la compartida.
- [x] 1225 el procesador: 68020, 68030, su MMU y el 68882 (`mac_cpu.c`).
- [ ] Los Mac de color.

## Dónde está cada cosa

- `src/apps/mac_maq.[ch]`: memoria, VIA, sonido, pantalla y el informe. `mac_disco.c`: los discos. `mac_entrada.c`: teclado del Plus, ADB y reloj.
- `src/apps/mac_hfs.[ch]`: volúmenes HFS y MacBinary.
- `src/apps/mac_rom.c`: los modelos y de cuál es cada ROM. `mac_motor.[ch]`: las órdenes de la ventana sobre la máquina.
- `src/apps/mac_app.[ch]`: la ventana; `mac_aspecto.[ch]`, sus dibujos; `mac_comparte.[ch]`, la carpeta compartida. Con la máquina solo habla el hilo `somamac`.
- `src/user/macsvc.c` y `src/core/mac_abi.h`: el proceso. Si cambia `struct maq_ctl` o `mac_req`, sube `MAQ_VERSION`.
- `src/apps/mac_cpu.c` y sus `.inc`: el 68030. Si se toca, `python3 tools/mac_prueba_cpu.py 1 40000`.
- `src/apps/mac_sony.h`: los bytes del controlador de discos propio, hechos por `tests/asm/mac_sony_1222.py`.

## Cómo se prueba

```
make test                                                       # test_mac_1222, test_mac_hfs_1223, test_mac_comparte_1224 y test_mac_app_1224
python3 tests/prueba_somamac_1224.py CARPETA                    # en QEMU, con capturas
python3 tests/asm/mac_sony_1222.py; python3 tests/asm/mac_rom_1222.py      # rehacen lo que va en ensamblador (binutils y gcc para m68k)
```

Con las hfsutils instaladas, las pruebas de HFS las usan de juez. Si algo se para dentro de la máquina, `abrir somamac informe` dice dónde.
