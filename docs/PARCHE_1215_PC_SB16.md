# Parche 1215: Sound Blaster Pro y Sound Blaster 16 en SOMA PC, con OPL3

<!-- SOMA_1215_PC_SB16 -->

Va encima del 1214. El plan está en [SOMA_PC.md](SOMA_PC.md).

## Qué hace

- Cada ordenador lleva la tarjeta de su época: el 8086, la **Sound Blaster 2.0** de antes; el 386, una **Sound Blaster Pro 2** (estéreo), y el 486 y el Pentium, una **Sound Blaster 16** (16 bits, estéreo, hasta 45 kHz).
- La Pro y la 16 llevan **OPL3**: la música FM sale en estéreo, con 18 canales y sonidos de cuatro operadores. La AdLib de siempre sigue funcionando en las tres.
- Los juegos la encuentran solos: SOMA escribe `C:\SOMA\SONIDO.BAT` al encender, con la línea `SET BLASTER` de la máquina elegida, y `AUTOEXEC.BAT` lo llama. Si lo preguntan: puerto 220, IRQ 5, DMA 1 y, en la 16, DMA alta 5.

## Cómo está hecho

- `src/apps/pc_son.c`: órdenes del DSP 3.02 y 4.05, mezcladores CT1345 y CT1745 (volúmenes, líneas de IRQ y DMA, qué interrupción falta por atender) y DMA de 16 bits. La DMA va ahora por direcciones físicas: antes, con paginación, habría leído donde no era.
- `src/apps/pc_opl.c`: el OPL3 sale del OPL2 que ya había: segundo banco, formas de onda 4 a 7, cuatro operadores y lados.

## Comprobado

- `tests/test_pc_sb16_1215.c`, en `make test`: versión, mezclador, estéreo de 8 y de 16 bits muestra a muestra, bloques seguidos, parar y seguir, otras líneas y grabación.
- El OPL3, contra un emulador de referencia, en 600 casos al azar: iguales 14.395.281 de 14.400.000 mezclas. Las que no, difieren en 3 como mucho sobre 32.768 y son de cuando ya no suena nada.
- La música y los avisos de antes, en SOMA entero con QEMU (`prueba_somapc_son_1207.py` y `prueba_somapc_juegos_1211.py`).

## Lo que falta

- Grabar da silencio. No hay MIDI (MPU-401), ni Gravis Ultrasound, ni la identificación por DMA (orden E2h) que usan los controladores de Windows.
- La percusión de la FM usa un ruido propio, no el mismo del chip.
- **Sin probar**: juegos comerciales y el T480s.

## Archivos protegidos

No toca ninguno.
