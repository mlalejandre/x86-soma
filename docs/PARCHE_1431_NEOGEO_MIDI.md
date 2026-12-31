# Parche 1431: traer música de un MIDI, y el ritmo con decimales

<!-- SOMA_1431_NEOGEO_MIDI -->

Va encima del 1430. Hasta ahora la música de un juego había que escribirla en el editor, nota a nota.

## Traer un MIDI

En una canción, el botón **MIDI** abre un `.mid` y lo deja como una canción nueva del juego:

- **La rejilla**: las filas por negra (4, 3, 6, 8, 12, 16 o 24) que hacen falta para que las notas caigan en su sitio, con un error medio de menos de 6 ms.
- **Los canales**: cada nota va al canal que mejor le va, y sigue en el que ya sonaba su instrumento. Si no hay sitio, la melodía y el bajo se lo quitan a
  las demás.
- **Los instrumentos**: los General MIDI, a los del proyecto por su nombre (piano, bajo, cuerda, metal, silbato, órgano, campana, pulso, largo...). Si
  falta alguno, el primero que haya.
- **La batería** (canal 10), a las voces bombo, caja, plato y estallido, hasta tres a la vez.
- **Los patrones**: por compases, y los que salen iguales, una sola vez.

Al acabar dice cuántas notas ha traído, cuántas no cabían, si el ritmo cambiaba y si ha tenido que cortarla (caben 16 KB por canción).

El archivo es de fuera: se comprueba todo lo que se lee de él. La prueba lee seis mil archivos rotos a propósito, con el vigilante de memoria puesto.

## El ritmo con decimales

`tempo: 7.5` vale ahora en las canciones: unas filas duran 7 pasos y otras 8. Sin eso, 120 negras por minuto solo podían ser 129 o 113. Las canciones que
ya había suenan igual.

## Límites

- No trae los cambios de tono (la rueda), el pedal ni los cambios de volumen a mitad de una nota.
- No lee MIDI con fotogramas (SMPTE) ni con varias canciones sueltas (tipo 2): lo dice.

## Pruebas

`tests/test_ng_1431.c`: una melodía con bajo y batería (notas, filas, instrumentos, patrones repetidos y ritmo), que el juego se monta y la canción va
por la fila que toca; diez notas a la vez; tresillos; un MIDI de nueve mil notas; los que no valen y los rotos.

## Sin verificar

No la he oído: las pruebas miran las notas y el chip, no cómo suena. Los instrumentos que elige son una aproximación; se cambian en la cabecera de cada
canal.
