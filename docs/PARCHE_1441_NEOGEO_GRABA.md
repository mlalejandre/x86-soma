# Parche 1441: músicas y voces grabadas

<!-- SOMA_1441_NEOGEO_GRABA -->

Va encima del 1440. La consola tiene un canal para grabaciones largas (el ADPCM-B del YM2610) que no se usaba: solo había canciones de notas y voces cortas. Ahora una
canción puede ser un WAV entero, y un efecto, una frase de lo que dure.

## En el estudio

- En una canción, el botón **WAV** trae una música ya grabada. Se ve su forma, lo que dura y lo que ocupa, y se elige la calidad, el volumen y si se repite.
- En los efectos, la clase **Larga**.

Está explicado en `docs/NEOGEO_ESTUDIO.md`, y cómo se escribe a mano, en `docs/NEOGEO_JUEGO.md`.

## Por dentro

- `src/apps/neo_son.c`: convierte el WAV leyéndolo a trozos, así que no hace falta que quepa entero en memoria. Al bajar la calidad hace la media de las muestras, para que
  los agudos que no caben no se vuelvan otros tonos. Las grabaciones largas se ajustan a páginas justas (menos de un 0,3 %), para que no se note el empalme al repetirse.
- Lo convertido queda en `salida/datos/g_NOMBRE_HZ.bin`, con una huella del WAV: si no cambia, no se vuelve a hacer.
- `motor/sonido.asm`: el programa del Z80 la arranca con la canción o con el efecto y la para con `calla()`. Un efecto largo quita la música grabada
  y, cuando el chip avisa de que ha acabado, la música vuelve desde el principio.

## Pruebas

`tests/test_ng_1441.c`: convierte WAV de varias clases y comprueba que sale el mismo tono y con la misma fuerza; en la consola emulada, que suena, que se repite, que se acaba, que
se para, y lo que pasa con los efectos encima; los fallos, y el estudio entero.

No está probado en una consola de verdad.
