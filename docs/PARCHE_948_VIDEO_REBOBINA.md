# Parche 948: rebobinar un vídeo de más de 8 MB ya no lo rompe

<!-- SOMA_948_VIDEO_REBOBINA -->

Salió al preparar el 949: las miniaturas de la línea de tiempo de Montaje salían verdes al reutilizar el decodificador.

## La causa

El vídeo entra en el decodificador por un anillo de 8 MiB. El decodificador sabía dónde empezaba la descarga (`in_base`) y hasta
dónde había llegado (`in_end`), y daba por bueno todo lo de en medio. Pero en el anillo solo caben los **últimos** 8 MiB: lo anterior
ya está sobrescrito con lo que vino después. Al volver atrás dentro de ese tramo, leía lo que hubiera ahora en ese sitio.

El decodificador recibía basura: rechazaba el fotograma clave y todos los que dependen de él. En la prueba, 1063 errores seguidos y
la imagen de otro momento, 7 segundos más allá.

## Qué cambia

- `vp_core.c`: lo que ya ha salido del anillo se vuelve a pedir, como un salto a otra parte del archivo.
- `vplay_sys.c` (núcleo): si el salto atrás llega mientras se está trayendo un trozo del archivo, ese trozo no se escribe: taparía lo
  que se va a leer.

## Pruebas

- `test_vplay_252.py`, 9 saltos adelante y atrás con el mismo decodificador en un vídeo de 12 MB: el primer fotograma de cada uno,
  contra el de ffmpeg en ese instante. Sin el arreglo hay 627 errores y tres saltos dan la imagen de otro momento.
- Con H.265 y VP9 los saltos también salen bien (comprobado a mano con vídeos de menos de 8 MB).
