# Parche 716 — Mega-CD en Consolas

<!-- SOMA_716_MEGACD -->

El **Mega-CD** (Sega, 1991) funciona como las demás consolas: cada disco en su proceso de ring 3. Funciona **sin la BIOS de
Sega**: SOMA trae una propia para las dos CPU. Los discos se abren igual que los de la Neo Geo CD: un `.cue` con sus `.bin`, o
un `.iso`. Se reconocen porque su sector 0 empieza por `SEGADISCSYSTEM`.

## Lo que se emula

`src/apps/mcd.c` engancha la Mega Drive de `md_core.c` con `struct md_ext`, como el 32X. `md_ext` tiene ahora un enganche
opcional más, `dma16`: la DMA del VDP desde la Word RAM lee una palabra atrasada, como en el aparato.

- **La CPU secundaria:** un 68000 a 12,5 MHz que corre a tramos con la principal.
- **La memoria:**
  - 512 KB de RAM de programa, con la protección de escritura y la ventana de `$020000` para la principal, por bancos;
  - la **Word RAM**: en 2M, de una CPU o de la otra (DMNA/RET); en 1M, dos mitades entrelazadas por palabras, con la imagen de
    puntos de la secundaria y sus modos de prioridad.
- **El gate array:**
  - los registros de comunicación (las banderas, COMCMD y COMSTAT);
  - la INT2 que manda la principal;
  - el temporizador (INT3), el cronómetro y las letras;
  - el vector de HBL que cambia la principal.
- **El CDC:** lee a 75 sectores por segundo y guarda hasta 5. Los pasa por lectura de una CPU u otra (DSR y EDT, `$A12008` y
  `$FF8008`) o por DMA a la RAM de programa, a la Word RAM o al PCM. Avisa con la INT5.
- **El procesador de gráficos:**
  - sellos de 16 y 32 puntos en mapas de 256 y 4096, con repetición, giros y volteo;
  - vectores por línea;
  - la imagen se escribe en celdas, con su desplazamiento y la prioridad, y avisa con la INT1.
- **El PCM RF5C164:** 8 canales con volumen, panorama, paso, inicio y bucle, y la RAM de 64 KB por bancos.
- **El CD de audio:** con el fader, mezclado con la Mega Drive.

## La BIOS de SOMA

- **Cómo funciona:** las entradas están en las direcciones de la de verdad. Cuando una CPU va a ejecutar una, el emulador hace el
  trabajo y le da un RTS.
  - En la secundaria, la tabla de saltos de `$5F00`: `_CDBIOS`, `_BURAM`, `_WAITVSYNC`, `_USERCALL0..3`, `_LEVEL1..7`, `_TRAPxx`
    y los errores, con la tabla del CD en `$5E80`.
  - En la principal, la tabla de `$FFFD00` y la de rutinas de `$280`.
- **El arranque:**
  - carga el IP del sector 0 (y lo que siga) en `$FF0000` y el SP en `$6000`;
  - saca `_USERCALL0..3` de la cabecera del SP;
  - deja la Word RAM en 2M para la principal y arranca la secundaria: llama a `_USERCALL0`, luego a `_USERCALL1` para siempre,
    y llama a `_USERCALL2` en cada INT2.
- **El código de seguridad:** el de Sega no se ejecuta; se reconoce por su tamaño y su CRC (los tres: Japón, EE. UU. y Europa) y
  se salta. SOMA no lleva una copia.
- **Las llamadas del CD:**
  - leer: ROMREAD, ROMREADN, ROMREADE, ROMSEEK, ROMPAUSE;
  - el CDC: CDCSTART, CDCSTOP, CDCSTAT, CDCREAD, CDCTRN, CDCACK;
  - las pistas de audio: MSCPLAY, MSCPLAY1, MSCPLAYR, MSCPLAYT, MSCSEEK, MSCSTOP, MSCPAUSE;
  - el estado: CDBSTAT, CDBCHK, CDBTOCREAD, DRVINIT;
  - el resto: FDRSET, FDRCHG y LEDSET.
- **La memoria de partidas** (BRMINIT, STAT, SERCH, READ, WRITE, DEL, FORMAT, DIR y VERIFY) usa un formato propio de SOMA en sus
  8 KB, que se guardan como la memoria de un cartucho.
- **Las rutinas de la principal ($280):** solo están el logo, la INT2, borrar la comunicación y encender o apagar la pantalla.
  Las demás solo las usan algunos juegos japoneses y el homebrew; si un juego llama a una que falta, se queda allí, y `fallo`
  dice cuál.

## Lo que no está

- la imagen de celdas de la Word RAM en 1M vista por la principal (`$220000`), que se ve como la mitad sin reordenar;
- los subcódigos (CD+G) y el modo 1, que arranca desde un cartucho;
- los `.cue` con pistas `WAVE`;
- la mayoría de las rutinas de la BIOS principal.

Sin la BIOS de Sega y sin juegos de verdad no se ha podido comprobar la compatibilidad con los comerciales: lo que se ha probado
es el disco de prueba de SOMA.

## Partidas y mando

- **Archivos:** `.cue` o `.iso`. Las partidas van a `/megacd`, y la memoria de partidas con ellas.
- **Mando:** el de la Mega Drive, de 3 o 6 botones.
- **Región:** la de la cabecera del disco, o la que se elija.

## La Juegoteca

- **La ficha:** Mega-CD, Sega, 1991.
- **El catálogo:** 248 juegos, de la lista de Redump.
- **Las fichas escritas:** 16, entre ellas Sonic CD, Snatcher, Lunar 1 y 2, Popful Mail, Night Trap, Silpheed, Final Fight CD,
  Shining Force CD, Robo Aleste y Ecco.

## Pruebas

- **`test_mcd_716` (27):** el disco de prueba (`tests/mcd_disco_716.py`; sus programas en `tests/asm/mcd_716_ip.s` y
  `mcd_716_sp.s`):
  - las dos CPU arrancan con la BIOS de SOMA y la principal y la secundaria se hablan;
  - la ventana de la RAM de programa y la Word RAM;
  - el CDC: CDCTRN con su cabecera y DMA a la Word RAM;
  - la memoria de partidas, el procesador de gráficos, la INT2 y la INT3;
  - la imagen, la pista de audio y el PCM;
  - los estados, que pasan de 1 MiB y van a trozos;
  - reiniciar y una rutina de la BIOS que no existe.
- **`fuzz_consolas_571 mcd`:** 3000 contenedores estropeados, sin fallos.
- **`test_mdapp_372`:** el `.cue` en Consolas y en tus juegos.
- **`prueba_consolas_577`:** el `.iso` en QEMU: 188 de 188.
