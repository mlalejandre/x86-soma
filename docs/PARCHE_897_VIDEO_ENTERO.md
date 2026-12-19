# Parche 897 — Los vídeos grabados de la pantalla se reproducen enteros

<!-- SOMA_897_VIDEO_ENTERO -->

El autor lo vio con una grabación de la pantalla: el reproductor se quedaba colgado a mitad de vídeo y no llegaba al final.

## Por qué se colgaba

Un MP4 lleva la imagen y el sonido intercalados: el sonido de un instante va cerca de la imagen de ese mismo instante.
El reproductor no tiene el archivo entero en memoria. Lee de un **anillo de 8 MiB** que el núcleo va llenando, y el núcleo no
puede pisar nada que el reproductor aún necesite (`in_keep`, lo más atrasado de las dos pistas).

La grabación de pantalla (`scrcap.c`) solo escribía sonido cuando algo sonaba. Lo que no sonaba se rellenaba con silencio al
llegar el siguiente sonido, o al parar. Tras un rato largo sin sonido, todo el sonido de ese rato quedaba **al final del
archivo**, a muchos megas de su imagen. Entonces:

1. la imagen retenía el anillo y el sonido esperaba unos bytes que estaban más allá de los 8 MiB;
2. sin sonido, el reloj del vídeo (que es el del sonido) se paraba;
3. la imagen esperaba a que el reloj llegase a su fotograma.

Cada uno esperaba al otro y el vídeo se quedaba quieto, a la mitad. Si el sonido estaba a más de 3 MiB, el reproductor además
mandaba saltar la descarga de un sitio a otro sin fin.

## Lo que cambia

- **El reproductor** (`src/user/vplay/vp_core.c`). Si el siguiente trozo de sonido está lejos de la imagen (más de 4 MiB por
  delante o 2 MiB por detrás), trae de una vez un bloque de sonido a un búfer suyo de 2 MiB (unos tres minutos de AAC a 96 kb/s),
  vuelve a poner la descarga en la imagen y sigue. Mientras ese sonido está en su búfer, el anillo ya no lo espera. Así se
  reproducen enteras también las grabaciones que ya están hechas, y cualquier MP4 mal intercalado de otro programa. Cada bloque
  cuesta un salto de la descarga, uno cada pocos minutos.
- **El grabador** (`src/core/scrcap.c`). El silencio se escribe mientras se graba, hasta 400 ms antes de ahora, no de golpe al
  parar. Lo que suene después lo coloca `tap()` en su sitio, como antes. El relleno y `tap()` no se pisan: comparten un cerrojo,
  y si `tap()` lo tiene, el relleno espera a la siguiente trama. Las grabaciones nuevas salen bien intercaladas.
- **El núcleo** (`src/arch/x86_64/vplay_sys.c`). Antes, un solo fallo al leer el archivo dejaba el vídeo sin datos para siempre:
  solo un salto lo arreglaba. Ahora, con el vídeo ya en marcha, una lectura que falla se repite hasta 6 veces, esperando cada vez
  más (40 ms a 1,3 s, unos 2,5 s en total). Un pendrive ocupado un momento ya no corta el vídeo.

## Comprobado

`tests/mp4_intercala_897.py` rehace un MP4 cambiando solo dónde va el sonido dentro del archivo (mueve los trozos y corrige la
tabla `stco`). `ffmpeg` lo decodifica igual. `tests/test_vplay_252.py` hace con él una grabación de 24 s a 4 Mb/s (12 MB, más que
el anillo) en dos versiones:

- `audiofinal`: todo el sonido al final, como dejaba el grabador tras un silencio;
- `audiotarde`: cada trozo de sonido 12 s después de su imagen.

Se reproducen con el mismo código que va en ring 3, frente al núcleo simulado:

| caso | antes | ahora |
|---|---|---|
| `audiofinal` normal | colgado | 720 de 720 fotogramas, sonido entero |
| `audiofinal` con saltos | colgado | bien |
| `audiotarde` normal | colgado | bien |
| `audiotarde` con la red lenta | colgado | bien (con esperas) |

Las dos versiones dan exactamente la misma imagen. Un reproductor colgado cuenta como fallo: cada caso tiene 180 s. Los casos
de antes (`yt18`, `alto`, `mudo`, sonido y fotogramas) siguen igual.
