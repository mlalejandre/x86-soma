# Parche 715 — Neo Geo CD en Consolas

<!-- SOMA_715_NEOGEO_CD -->

La **Neo Geo CD** (SNK, 1994) funciona como las demás consolas: cada disco se juega en su propio proceso de ring 3. Funciona
**sin la BIOS de SNK**, porque SOMA trae una propia que hace lo que haría la de verdad.

## Los discos

**`src/apps/disco.[ch]`** sirve para todas las consolas con CD; el Mega-CD también la usará. Se puede abrir:

- un `.cue` con sus `.bin`, sean uno o uno por pista (MODE1/2048, MODE1/2352, MODE2/2352 y AUDIO, con INDEX 00/01 y PREGAP);
- o un `.iso`.

Cómo llega el disco al juego:

- El proceso del juego no puede abrir archivos. Consolas le manda un **contenedor**: una cabecera de 4 KB con la tabla de pistas
  y detrás los archivos tal cual, por el mismo camino de trozos que usan las ROM grandes de la Neo Geo.
- La cabecera también lleva el volumen ISO 9660, si en la raíz está `IPL.TXT` y el principio del sector 0. Con eso se reconoce
  el disco, incluso en la lista de tus juegos.
- El `.cue` aparece en tus juegos; sus `.bin` sueltos, no.

## Lo que se emula

**`src/apps/ngcd.c`** reutiliza la Neo Geo de `ng.c` (el 68000, el Z80, el LSPC y el YM2610) y añade lo que tiene el CD.

La memoria y los registros:

- RAM donde la consola de cartucho tiene ROM: 2 MB de programa, 4 MB de sprites (en su orden de bits propio), 128 KB de capa
  fija, 1 MB de muestras (ADPCM-A y B) y 64 KB del Z80, sin bancos.
- La ventana de `$E00000` hacia esas memorias, con la elección de zona, el permiso del bus y los bancos.
- La DMA: copiar, llenar y patrón.
- Los registros de `$FF0000`: máscaras, capas, Z80, bancos y nacionalidad.
- La memoria de partidas de 8 KB, que se guarda como la de los cartuchos.

Las interrupciones son distintas de la consola de cartucho: la VBL va en el nivel 1 y la de línea en el 3.

El CD de audio:

- Las pistas suenan a 44,1 kHz, mezcladas con el YM2610.
- Cuando un juego las pide en bucle, se repiten.
- Se respetan las órdenes que deja el programa del Z80.

## La BIOS de SOMA

- **Dónde está:** 512 KB en `$C00000`, con las entradas en las mismas direcciones que la de verdad.
- **Cómo funciona:** cada entrada es una instrucción ilegal seguida de un RTS o RTE. Al llegar a ella, el emulador hace lo que haría
  la BIOS y sigue.
- **Lo que hace:**
  - el arranque: lee IPL.TXT y carga sus archivos (.PRG, .FIX, .SPR, .Z80, .PCM y los .PAT que colocan las muestras);
  - las peticiones al juego: prepararse y jugar;
  - SYSTEM_IO, con los mandos, su repetición y el Start que llama a PLAYER_START;
  - la vuelta de la VBL;
  - UPLOAD, en sus seis tipos;
  - la lista de archivos que pide un juego al cambiar de pantalla;
  - las pistas de audio;
  - borrar la capa fija y los sprites;
  - las órdenes de sonido y la tarjeta (no hay);
  - sus variables en `$10F300`-`$10FFFF` y las tablas de seno y de azar que los juegos leen de la ROM.
- **Las fuentes:** el reparto de entradas y variables se ha seguido de la BIOS HLE de neocd_libretro (LGPL), usada solo como
  documentación; el código es de SOMA.
- **Lo que falta:**
  - una llamada que no existe para el juego en `$C00180`, y la prueba lo comprueba;
  - las pantallas de la BIOS (el reproductor de CD y la configuración);
  - los juegos que dependen de que la lectura del disco se oiga mientras juegan («streaming» de verdad).
- **La carga:** los archivos llegan al momento, pero se simula el tiempo que tardaría el lector para los juegos que lo vigilan.
- **Sin probar:** lo que se ha probado es el disco de SOMA. Con juegos de verdad no se ha podido probar aquí, porque no tengo
  ninguno.

## Partidas guardadas grandes

El estado de la Neo Geo CD ocupa 7,9 MB, más que el búfer compartido de 1 MiB. Ahora el estado va **a trozos**:

- **El cambio:** `EMU_C_GUARDA` y `EMU_C_CARGA_EST` llevan el desplazamiento; el proceso hace el estado entero una vez y lo pasa
  por trozos.
- **El límite:** hasta 32 MiB (`EMU_EST_MAX`), con `EMU_VERSION` 6.
- **Para qué más:** también lo usará el Mega-CD.

## Archivos y mando

- **Archivos:** `.cue` o `.iso`. Las partidas van a `/neogeocd`. La región se elige: Japón, EE. UU. (la automática) o Europa.
- **Mando:** como la Neo Geo: A S D son A B C; W, D; Intro, Start; Mayúsculas derecha, Select.

## La Juegoteca

- **La ficha:** Neo Geo CD, SNK, 1994.
- **El catálogo:** 97 juegos, sacados de la lista de Redump por `tools/juegoteca_catalogo.py`.
- **Las fichas escritas:** 15, entre ellas Samurai Shodown, The King of Fighters '94-'96, Metal Slug, Samurai Shodown RPG,
  Crossed Swords II, The Last Blade, Pulstar y Top Hunter.
- **Además:** los nombres con «~» de Redump y No-Intro («Air-Sea Battle ~ Target Fun») ahora son un solo juego con sus otros
  nombres, así que el Atari 2600 queda en 552.

## Pruebas

- **`test_ngcd_715` (37):**
  - el `.cue` (pausas, PREGAP, errores) y el contenedor;
  - el disco de prueba (`tests/ngcd_disco_715.py`, ISO 9660 con una pista de audio, y su programa `tests/asm/ngcd_715.s`):
    - la BIOS carga IPL.TXT y hace las dos peticiones;
    - UPLOAD y la lista de archivos;
    - la memoria de partidas y el Z80;
    - la VBL, la imagen y la pista de audio, que suena y se para;
    - los mandos y Start;
    - los estados, reiniciar y una llamada que no existe.
- **`fuzz_consolas_571 ngcd`:** 300 contenedores estropeados (3000 a mano), sin fallos.
- **`test_mdapp_372`:** el `.cue` en Consolas y en tus juegos.
- **`prueba_consolas_577`:** el `.iso` en QEMU, incluidas las partidas a trozos: 180 de 180.
