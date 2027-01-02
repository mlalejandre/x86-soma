# Parche 1650: el micrófono no pierde trozos si el sistema se atasca

<!-- SOMA_1650_MICRO_SIN_HUECOS -->

Nace de un dictado del autor que salió así: «En un lugar de la mancha, de cueno quiere acordaría tiempo…». Para buscar la causa se estropearon 20 grabaciones de nueve maneras (saturadas, con pocos bits, con huecos…). Solo una da errores de ese tipo: **que falten trozos de audio**. Con seis huecos de 150 ms, la misma frase sale «de la mala, de cual quiero acordarme».

No está demostrado que fuera eso lo que pasó en el portátil, pero la captura sí podía perder trozos:

- La tarjeta de sonido deja lo grabado en un anillo de memoria y un hilo lo recoge cada 5 ms. El anillo guardaba 0,68 s. Si algo ocupaba el núcleo 0 más de 0,6 s, el trozo se perdía, y el dictado no lo decía.
- Al parar, lo que quedaba en el anillo sin recoger se tiraba.

## Qué cambia

- El anillo de captura guarda 5,4 s (1 MiB en vez de 128 KiB). Si no hay un bloque seguido de memoria, se usa el de antes.
- Al soltar Alt se recoge primero lo que quede en él.
- Si aun así se pierde algo, SOMA lo dice al escribir el texto: «El micrófono perdió un trozo de audio: repasa el texto».
- `voz mide` dice cómo llegó la voz: nivel, ruido, porcentaje de muestras saturadas y un veredicto («bien», «satura», «llega muy bajo», «mucho ruido de fondo»), y cuántos trozos se perdieron en el último dictado.

Sirve también para la Grabadora y el resto de lo que graba.

## Pruebas

- `tests/test_micrec_1650.c`: atascos de 0,5 a 4 segundos sin perder una muestra. Con el anillo de antes, la misma prueba pierde el trozo a partir de 0,9 s.
- `tests/test_micrec_177.c`: sigue igual, con el anillo de 128 KiB.
