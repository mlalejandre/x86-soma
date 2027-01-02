# Parche 1647: el modelo del dictado se carga mientras se habla

<!-- SOMA_1647_DICTADO_ADELANTADO -->

Antes, todo empezaba al soltar Alt: guardar el audio en el disco, descomprimir y lanzar el programa, cargar el modelo y, por fin, reconocer. En el T480s la carga eran 2 de los 3 segundos de espera.

Ahora, a los 350 ms de mantener Alt (cuando SOMA ya sabe que no es un toque), un hilo lanza el programa. El modelo se carga mientras se habla y después se calienta: una pasada corta y muda que reserva la memoria de cálculo y crea los hilos, lo que antes pagaba el primer reconocimiento. Al soltar Alt solo queda reconocer.

## Cómo funciona

- El audio le llega al programa por una región de memoria compartida, sin pasar por el disco (`src/core/voz_abi.h`), igual que el motor de IA. El núcleo escribe en sus propios marcos y lleva su propia cuenta: no se fía de nada que escriba el programa.
- Cada 30 ms se copia lo grabado. Al soltar Alt se copia el resto y se avisa de que no hay más.
- `/voz/dictado.wav` se sigue guardando, pero después de entregar el texto.
- El resultado es el mismo que con `voz /voz/dictado.wav`: mismas muestras, mismo código.
- El modelo **no** se queda cargado entre dictados: el programa acaba y devuelve toda su memoria.

## Lo que no cambia

- Toque corto de Alt: no llega a lanzarse nada. Alt con otra tecla y Esc: el programa se para y su hilo lo libera todo.
- Si SOMA estaba leyendo en voz alta, Alt la calla y el dictado espera a que ese programa acabe.
- Si falta el modelo elegido, no hay memoria o el programa falla, se hace como siempre y con los mismos mensajes: el audio no se pierde.

Interruptor: `soma.dictado_previo=off`.

## Medirlo en el portátil

`voz mide` repite el último dictado de las dos formas, tres veces cada una, y guarda el desglose en `/voz/medida_dictado.txt`. Con otra grabación: `voz mide /voz/otra.wav`.

`voz -E /voz/dictado.wav` ensaya el dictado adelantado una vez: el audio «llega» al ritmo en que se habló, y al final dice la espera tras soltar.

## Pruebas

- `tests/prueba_dictado_1647.py`: SOMA en QEMU con un micrófono virtual. Mantiene Alt, suena una frase, se suelta y se comprueba el texto y el audio guardado. Después, dictados cancelados con Esc y con otra tecla, y que la memoria vuelve. Necesita PulseAudio y un modelo; sin ellos se omite. No va en la CI.
