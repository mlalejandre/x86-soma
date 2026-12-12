# Parche 736: el Amstrad CPC en Consolas

Marcador: `SOMA_736_AMSTRAD_CPC`.

Es la primera de las cuatro máquinas nuevas: CPC, luego Commodore 64, Amiga 500 y MS-DOS. En x86_64 corre en el proceso de
la consola (`emusvc`, ring 3), como las demás.

## La máquina (`src/apps/cpc.c`, `cpc_fdc.c`, `cpc.h`)

- **Z80 a 4 MHz.** El tiempo de cada instrucción se redondea a microsegundos, como en el CPC, donde el Gate Array para el Z80
  hasta el siguiente.
- **Gate Array:**
  - paleta de 27 colores, 16 plumas y el borde;
  - modos 0, 1, 2 y 3;
  - RMR: las ROM de abajo y de arriba, y el modo;
  - una interrupción cada 52 líneas de HSYNC, con el ajuste de VSYNC +2; al atenderla se borra el bit 5 del contador.
- **CRTC 6845, línea a línea:** R0 a R9 (ancho, alto, ajuste vertical, VSYNC), dirección de pantalla con R12 y R13, y
  HSYNC/VSYNC.
  - La imagen es de 384 × 272: el borde y la pantalla de 320 × 200.
  - Lo que el CRTC pone antes del HSYNC sale al final de la línea anterior, como en un monitor.
- **128 KB de RAM** con las configuraciones de bancos del 6128 (C0-C7).
- **PPI 8255:**
  - controla el AY-3-8912 (el `ay8910.c` del MSX, a 1 MHz);
  - lee el teclado de 10 filas: la fila 9 es el joystick 0 y la 6, el joystick 1;
  - lee el VSYNC en el puerto B.
- **Disquetera uPD765:**
  - discos DSK normales y extendidos (con sectores de tamaños distintos);
  - órdenes: leer y escribir sectores, leer ID, recalibrar, buscar pista, estado;
  - los sectores protegidos con sus ST1/ST2.
- **Instantáneas SNA** v1, v2 y v3 (con el bloque MEM).

## Arrancar un disco solo

Al abrir un `.dsk`, SOMA mira el directorio y teclea por ti, desde el cuadro 110, 4 cuadros por letra:

- `RUN"nombre` si hay un programa BASIC o binario;
- `|CPM` si es un disco de sistema.

## Lo que hace falta

Las ROM del CPC no vienen con SOMA. Se ponen en `roms/bios`:

- `cpc6128.rom` (32 KB, el sistema y BASIC juntos) o `cpc464.rom`;
- para los discos, `amsdos.rom` (16 KB).

Amstrad permite repartirlas con los emuladores. Sin ellas, Consolas lo dice al abrir el juego.

## Teclas

| CPC | PC |
| --- | --- |
| Joystick | flechas o el mando |
| Disparo 1 / 2 | S (o A) / D |
| Teclado | el del PC |
| ESC / TAB | F9 / F10 |
| COPY | F11 o Alt |
| CLR | Supr |
| f0-f9 | teclado numérico |

## La Juegoteca

- El catálogo de clean-cpc-db: 2.719 juegos, 1.846 con carátula de libretro-thumbnails.
- 22 sinopsis escritas.
- La imagen de la consola, del tema de retroarch-assets.
- Carpetas reconocidas: `cpc`, `amstradcpc`, `amstrad`, `cpc464`, `cpc664`, `cpc6128`…
- La carpeta de ROM es `/modelos/roms/amstradcpc`.

## Pruebas

- `test_cpc_736`: 115 comprobaciones, 117 con las ROM de verdad. Usa un programa de prueba en SNA (`tests/asm/cpc_736.s`) y
  discos DSK, normales y extendidos, hechos por `tests/cpc_prueba_736.py`. Comprueba:
  - las 300 interrupciones por segundo y las 312 líneas por cuadro;
  - el modo 1, la paleta y el borde;
  - el teclado y el joystick;
  - el AY;
  - el uPD765 y los sectores protegidos;
  - el autotecleo;
  - el estado guardado y cargado.
- `test_mdapp_372` (+4): la instantánea se juega en la aplicación, con la imagen y la barra espaciadora.
- `test_juegoteca_696`: el catálogo del CPC (al menos 2.600 juegos, el 60 % con carátula).
- QEMU, `cpc`: la instantánea se juega en el núcleo secundario, se guarda y se carga.
- En local, con las ROM de Amstrad (que no se suben):
  - el BASIC 1.1 del 6128 arranca;
  - *TransVersion* (GPL, de Dave Moore) carga de su disco, enseña el menú y se juega.
