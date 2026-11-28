# Parche 378: la Master System y la Game Gear (la aplicación pasa a llamarse Consolas)

Primer paso para emular más consolas: la aplicación de la Mega Drive juega ahora también a la **Sega Master System** (`.sms`) y a
la **Game Gear** (`.gg`), y se llama **Consolas** (icono «CONSOLAS»). Las siguientes (NES, Super Nintendo y recreativas) irán en
parches propios con la misma estructura.

## Una aplicación, varias consolas (`src/apps/emu_sis.[ch]`)

Cada consola es un `struct emu_sis`: cómo se reconoce su ROM, cómo se carga, un cuadro, la imagen y su proporción, el sonido, los
mandos, las partidas guardadas y la memoria del cartucho, y su tabla de controles. La aplicación (`md_app.c`) ya no sabe nada de la
Mega Drive: elige la consola por la extensión y la cabecera (`.md` y `.bin` solo con la cabecera SEGA; `.sms`; `.gg`), reserva su
estado y la mueve en su hilo. Las partidas van a `/md`, `/sms` o `/gg`; la biblioteca busca también en `/usuario/consolas`.

## La Master System y la Game Gear (`src/apps/sms.[ch]`)

- **Z80**: el de la Mega Drive (ya probado con SingleStepTests).
- **VDP en modo 4**: fondo de 32×28 (o 32×32 en 224/240 líneas), patrones de 4 bits con volteo, prioridad sobre los sprites y
  segunda paleta; desplazamiento horizontal y vertical con sus bloqueos (las dos primeras filas, las 8 últimas columnas) y la
  columna izquierda en blanco; 64 sprites de 8×8 u 8×16 con zoom, 8 por línea (desbordamiento) y colisión; interrupciones de
  cuadro y de línea (con su contador), contadores V y H; 192, 224 y 240 líneas; NTSC (262 líneas) y PAL (313).
- **Paleta**: 6 bits en la Master System; 12 bits en la Game Gear, con su ventana de 160×144.
- **Cartuchos**: mapeador Sega (el primer KB fijo, la RAM del cartucho de 32 KB que se guarda sola) y Codemasters (detectado por su
  cabecera); cabecera «TMR SEGA» con la región; copiadoras con 512 bytes de más.
- **Sonido**: el SN76489 (3 tonos y ruido), en estéreo en la Game Gear.
- **Mandos**: dos en la Master System; el botón de pausa genera la NMI; el Start de la Game Gear va por su puerto 0. Región
  Japón/exportación (cambia lo que se lee del puerto de E/S) y NTSC/PAL.
- Partidas guardadas (F5/F8) como en la Mega Drive.

Controles: flechas, **S** (o A) = botón 1, **D** = botón 2, **Intro** = pausa de la consola (Start en la Game Gear),
**Mayús derecha** = reset.

## Probado

- `test_sms_378` (37 comprobaciones) con una ROM de prueba escrita a mano en código Z80 (`tests/sms_rom_378.py`): interrupciones
  de cuadro y de línea, NMI de la pausa, la imagen (patrones, paleta, sprite), un tono de 437 Hz en el PSG, el mando, el mapeador
  Sega con la RAM del cartucho, Codemasters, desbordamiento y colisión de sprites, la Game Gear y las partidas guardadas.
- `test_mdapp_372` juega ahora también la ROM de Master System y la de Game Gear en la ventana, y vuelve a la Mega Drive.
- Juegos caseros de verdad (Astro Hunter y Food Fighter, compilados con devkitSMS): se juegan con desplazamiento, sprites y
  sonido; dentro de SOMA en QEMU, Food Fighter va a 61 cuadros por segundo.
- El orbe entiende «abre la master system», «quiero jugar a la game gear» y «abre las consolas»; `consolas` es otro nombre de
  la orden `megadrive`.
