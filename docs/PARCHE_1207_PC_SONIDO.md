# Parche 1207: SOMA PC, el sonido (altavoz, AdLib y Sound Blaster)

<!-- SOMA_1207_PC_SONIDO -->

Va encima del 1206. El plan está en [SOMA_PC.md](SOMA_PC.md).

## Qué hace

- **El altavoz del PC**, también con los trucos para sacar voces por él: se calcula cuánto tiempo ha estado encendido en cada muestra.
- **La AdLib** (YM3812): la música de los juegos de 1988 a 1995. En el puerto 388h.
- **La Sound Blaster 2.0**: `A220 I5 D1 T3`. Sonido digital de 8 bits por DMA, de un bloque o seguido, y comprimido (ADPCM). Lleva la AdLib dentro.
- SOMA añade `SET BLASTER=A220 I5 D1 T3` a `AUTOEXEC.BAT`, junto con la línea de S:. En los juegos que lo pregunten: Sound Blaster, puerto 220, IRQ 5, DMA 1.
- Al encender, el pitido de entonces.
- **No se queda con el sonido de SOMA**: la tarjeta se abre cuando algo suena y se suelta a los cinco segundos de silencio.

## Cómo funciona

- `src/apps/pc_opl.c`, el chip de la AdLib, escrito desde cero y solo con enteros. Una muestra suya son justo 24 tics del temporizador del PC, y todo el sonido va a ese paso.
- `src/apps/pc_son.c`: el controlador de DMA (8237), la Sound Blaster, el altavoz y la mezcla. La IRQ de fin de bloque llega en su momento, no cuando toque pintar.
- Un acceso a un puerto cuesta un microsegundo, como en el bus de entonces, por muy rápida que vaya la máquina. De eso dependen las esperas de los juegos: sin ello, a velocidad Turbo no encontraban la AdLib.
- Si el equipo se para un momento (hasta un cuarto de segundo), la máquina recupera ese tiempo; antes se perdía, el sonido se quedaba sin reserva y se cortaba.
- El sonido sale del proceso aislado por la memoria compartida. La ventana lo ajusta al ritmo de la tarjeta con lo mismo que las consolas (`emu_ritmo.h`).

## Comprobado

- **La AdLib, contra un emulador de referencia** (Nuked OPL3, que no está en el repositorio): en 400 casos al azar de 12.000 muestras, la envolvente, la fase y la salida de cada operador son iguales siempre.
  La mezcla de un canal difiere como mucho en 5 sobre 4.085. En la percusión, el ruido no sigue la misma serie, pero tiene la misma fuerza.
- `tests/test_pc_son_1207.c`, en `make test`: notas y duraciones, la detección de la AdLib por su temporizador, cada byte de un bloque de la Sound Blaster en su orden y la IRQ a su hora, modo seguido, pausa,
  ADPCM y 60.000 órdenes con basura.
- `tests/prueba_somapc_son_1207.py`: SOMA entero en QEMU, con lo que sale por la tarjeta grabado: las tres notas, de un segundo y sin cortes.
- **Sin probar**: juegos comerciales y el T480s.

## Lo que falta

- La Sound Blaster Pro y la 16 (estéreo, 16 bits), con el perfil Gold. MIDI y Gravis, no.
- Grabar por la Sound Blaster: da silencio.

## Archivos protegidos

No toca ninguno.
