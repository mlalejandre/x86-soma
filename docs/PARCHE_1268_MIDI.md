# Parche 1268: La música General MIDI suena

<!-- SOMA_1268_MIDI -->

Va encima del 1267. El plan está en [SOMA_MAC.md](SOMA_MAC.md).

## Qué pasaba

La Sound Blaster de SOMA PC tenía un puerto MIDI (MPU-401, en 330h) sin nada enchufado. Los programas lo encontraban, le mandaban la música y no se oía nada. En muchos juegos de los 90, elegir «General MIDI» o «Roland» dejaba la partida sin música.

## Qué hay ahora

Un sintetizador propio enchufado a ese puerto:

- Los **128 instrumentos** de la norma General MIDI y sus 47 de percusión, hasta 28 notas a la vez, en estéreo y con algo de sala.
- Volumen, posición, pedal, rueda de tono, vibrato y reverberación.
- **Juegos para el Roland MT-32**: ese aparato tenía los sonidos en otro orden. Si el programa le habla como a un MT-32, se busca el instrumento que más se parece. Los sonidos propios que algunos juegos le cargan no se imitan.
- También vale por las órdenes MIDI de la Sound Blaster.

Está en el 386, el 486 y los dos Pentium. En la instalación de un juego: **General MIDI o MPU-401, puerto 330**. La línea `SET BLASTER` lo dice sola (`P330`).

La AdLib sigue siendo la de siempre: los juegos que la usan suenan igual.

## Cómo está hecho

- `src/apps/pc_midi.inc` y `pc_midi.h`, dentro de `pc_son.c`. Todo se calcula: no lleva sonidos grabados ni bancos de nadie. Cada nota son dos parejas de osciladores con sus envolventes, un filtro y algo de ruido.
- `tools/pc_midi_tab.py` hace las tablas (`pc_midi_tab.h`).

## Comprobado

- `test_pc_midi_1268`: cada instrumento da su nota, ninguno se queda mudo ni sonando para siempre, y 400.000 bytes al azar no lo rompen.
- `test_pc_cirrus_1245`: una nota por el puerto, en el 386.
- El reproductor DOSMid, en FreeDOS, con el 486 y el Pentium: 440 y 880 Hz donde tocan, y una pieza con siete instrumentos sin saturar. Gasta menos de un 1 % de un núcleo.
- **Sin comprobar**: cómo suenan los timbres a oído. Se han ajustado por sus armónicos y su volumen.

## Hasta dónde llega

- El modo «inteligente» del MPU-401, que piden algunos juegos de finales de los 80, no está: la Sound Blaster 16 tampoco lo tenía.

## Archivos protegidos

No toca ninguno.
