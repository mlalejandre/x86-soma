# Parche 1645: el dictado carga y reconoce con menos trabajo

<!-- SOMA_1645_RECONOCER_AGIL -->

El texto sale idéntico, letra por letra. Solo cambia lo que cuesta.

**Menos memoria al cargar.** whisper.cpp pide de golpe cuatro tablas de 83 MB y un búfer de 93 MB, de los que usa una parte mínima. En Linux no cuesta nada, porque una página no existe hasta que se toca. En SOMA el programa toca cada página al pedirla, para que los hilos de los otros núcleos no tengan que esperar al núcleo 0: 414 MiB reservados, puestos a cero y devueltos en cada dictado, para nada. Ahora se pide lo que se usa. Con el modelo Preciso, el programa pasa de 974 a 560 MiB.

**El producto más repetido, de cuatro en cuatro.** Dos tercios del tiempo de reconocer se van en multiplicar una fila del modelo comprimido (`q5_1`) por una columna. Desempaquetar la fila era la mitad de ese trabajo y se repetía para cada columna. Ahora se hace una vez cada cuatro. Cada columna hace las mismas operaciones y en el mismo orden, así que el resultado es igual bit a bit.

Interruptor: `soma.dictado_agil=off` (o `voz -X archivo.wav`) vuelve al producto de uno en uno.

Las medidas están en [DICTADO_MEDIDAS.md](DICTADO_MEDIDAS.md).

## Pruebas

- `tests/test_voz_q51_1645.c`: 16 000 productos con datos al azar, comparados bit a bit con el original.
- El banco del dictado completo, con los mismos textos antes y después.
