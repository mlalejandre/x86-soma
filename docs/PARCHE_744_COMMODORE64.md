# Parche 744: el Commodore 64 en Consolas

Marcador: `SOMA_744_COMMODORE64`.

Segunda de las cuatro máquinas del plan: CPC (736), **Commodore 64**, Amiga 500 y MS-DOS. En x86_64 corre en el proceso de la
consola (`emusvc`, ring 3). En QEMU, el cartucho de prueba va a 49 cuadros por segundo de los 50 del C64 PAL.

## La máquina

### CPU y memoria (`src/apps/c64.c`)

- **CPU:** el 6502 de la NES (`cpu6502.c`), con el modo decimal y las instrucciones no oficiales. El 6510 es eso más su puerto
  en `$00`/`$01`.
- **Memoria:**
  - 64 KB de RAM, más BASIC, KERNAL, caracteres y E/S según el puerto: LORAM, HIRAM y CHAREN.
  - Cartuchos `.crt`: normales de 8 y 16 KB, Ocean y Magic Desk.
- **CIA 6526, las dos:**
  - temporizadores A y B (B también cuenta los pasos por cero de A);
  - reloj del día con alarma;
  - teclado de 8 × 8 y los dos joysticks;
  - el banco del VIC, la IRQ (CIA 1) y la NMI (CIA 2, por flanco).

### VIC-II (`c64_vic.c`), línea a línea

- **Modos:** texto, texto multicolor, mapa de bits, mapa de bits multicolor y color de fondo extendido. Los modos no válidos
  salen en negro, como en el chip real.
- **Matriz y scroll:** los contadores VC, VCBASE y RC, el estado de reposo, y el scroll fino horizontal y vertical.
- **Líneas malas:** en esas líneas, el VIC le quita 43 ciclos a la CPU (y 2 por cada sprite en la línea).
- **Sprites, los 8:**
  - multicolor y expansión en X e Y;
  - prioridad entre ellos (gana el de número menor) y frente al fondo;
  - choques sprite-sprite y sprite-fondo, con su IRQ.
- **Borde:** 38/40 columnas y 24/25 filas, con el biestable vertical. Se puede abrir el borde de arriba y abajo, como hacen
  muchos juegos para poner el marcador.
- **IRQ de raster:** salta también al escribir la línea en la que está el raster.
- **Paleta:** la de Pepto.
- **Imagen:** 384 × 272, con el borde.
- **Tiempos:** en cada línea, la CPU corre 13 ciclos antes de que el VIC lea. Lo que una IRQ cambia en su línea vale para la
  siguiente.

### SID (`c64_sid.c`)

- **Osciladores y ondas:**
  - tres osciladores de 24 bits;
  - triángulo, sierra, pulso y ruido, y las ondas combinadas (como el AND de las dos);
  - sincro y modulación en anillo.
- **Envolvente:** ADSR con los tiempos reales y la caída exponencial.
- **Filtro:** de variable de estado (paso bajo, banda y alto) con resonancia.
- **Volumen:** cambiarlo suena, como el desnivel del 6581; así funcionan las voces digitalizadas.
- **Lectura:** OSC3 y ENV3 se leen; los juegos los usan para sacar números al azar.
- Solo usa enteros, porque en AArch64 corre en el núcleo.

## Cargar juegos

| Archivo | Qué hace SOMA |
| --- | --- |
| `.prg` | Cuando el BASIC espera una tecla, pone el programa en su dirección, ajusta los punteros del BASIC y teclea `RUN` (o `SYS dirección` si no va en `$0801`). |
| `.t64` | Igual, con el primer archivo de la cinta. |
| `.d64` | Teclea `LOAD"*",8,1` y `RUN`. |
| `.crt` | El cartucho arranca solo. |

En los `.d64`, la orden LOAD del KERNAL (en `$F4A5`) con la unidad 8 se atiende sin emular la 1541:

- busca el archivo por su nombre (con `*` y `?`);
- `LOAD"$",8` da el directorio como programa BASIC;
- si el archivo no está, sale FILE NOT FOUND.

Así funcionan también los juegos que cargan varias partes con el KERNAL. **No funcionan** los que traen su propio cargador rápido
para la 1541, porque no hay 1541.

Para cargar más rápido se teclea en el búfer del teclado del KERNAL, en tandas de 10 letras y solo cuando el BASIC espera una
tecla.

## El joystick

Casi todos los juegos usan el joystick del puerto 2, pero algunos de los primeros (*Gridrunner*) solo miran el 1. SOMA cuenta
cuántas veces lee el juego cada puerto (`$DC00` y `$DC01`). Si nunca mira el 2 y sí el 1, el mando 1 pasa al puerto 1 sin que
haya que hacer nada.

## Lo que hace falta

Las ROM del C64 no vienen con SOMA. Hay que copiarlas en `roms/bios`; VICE las trae con estos nombres:

- `kernal-901227-03.bin`
- `basic-901226-01.bin`
- `chargen-901225-01.bin`

También valen `kernal`, `basic`, `chargen` o `kernal.rom`. Sin el KERNAL, Consolas lo dice al abrir el juego. Los cartuchos que
no usan el BASIC ni los caracteres arrancan solo con el KERNAL.

## Teclas

| C64 | PC |
| --- | --- |
| Joystick | flechas o el mando |
| Disparo | S, D, A o W (los botones del mando) |
| Teclado | el del PC; Alt es la tecla C= |
| F1 / F3 / F5 / F7 | F1 / F2 / F3 / F4 |
| RUN/STOP / RESTORE | F9 / F10 |
| CLR/HOME | Inicio |
| INST/DEL | Retroceso |

## La Juegoteca

- El catálogo No-Intro del C64 que trae libretro-database: 2.672 juegos, 2.266 con carátula de libretro-thumbnails. Para el
  C64 no hay metadatos de año ni de editora.
- 22 fichas escritas: *Impossible Mission*, *The Last Ninja*, *Maniac Mansion*, *Turrican*…
- La imagen de la consola, del tema de retroarch-assets.
- Carpetas reconocidas: `c64`, `commodore64`, `commodore`…
- El catálogo entero cabe ahora en `JT_CATALOGO_MAX` = 24.576 (antes 16.384; con el C64 hay 18.409 juegos).

## Pruebas

- `test_c64_744` (35; más con las ROM de verdad), con un KERNAL, un cartucho, un `.prg` y un `.d64` de prueba hechos por
  `tests/c64_prueba_744.py`:
  - una IRQ de raster por cuadro;
  - unas 958 muestras de sonido por cuadro, y el SID suena;
  - el borde, el fondo, los caracteres y el sprite en su sitio, delante del fondo y tapado por el borde de 38 columnas;
  - el choque del sprite con el fondo;
  - el joystick del puerto 2 y una tecla de la matriz;
  - las líneas malas paran a la CPU;
  - el estado se guarda y se carga;
  - en el `.d64`: buscar con `*` y `?`, LOAD con `,8,1`, el directorio y FILE NOT FOUND;
  - el `.prg` y el tecleo de `RUN`.
- Con las ROM de verdad: el BASIC arranca, el `.prg` se teclea y corre, y el `.d64` se carga con `LOAD"*",8,1` y corre.
- QEMU, `c64`: el cartucho de prueba se juega, se guarda y se carga.
- En local, con las ROM de VICE y juegos que se publican con su código (no se suben):
  - *Space Invaders 64* (SG, 2026);
  - *Iridis Alpha* y *Gridrunner* de Jeff Minter, este en el puerto 1;
  - *Snake*;
  - la aventura *8 Bit Island*, desde su `.d64`;
  - la demo *Torus*, desde su `.d64`.
