# Parche 583 — MKV y WebM (VP9 y Opus) en el reproductor aislado

<!-- SOMA_583_MEDIA_WEBM -->

Petición del autor: más decodificadores de vídeo estándar en el reproductor multimedia.

## El cambio

- **Matroska y WebM** (`.mkv`, `.webm`), en el reproductor aislado de ring 3:
  - vídeo **H.264**, **H.265** (los de los parches 580 y 582) y **VP9** (libvpx, BSD: solo su decodificador, en C genérico);
  - sonido **AAC** y **Opus** (libopus, BSD; el de casi todos los WebM, también con más de dos canales).
- `mkv.h`: el analizador de Matroska. Lee la cabecera EBML, Info (escala de tiempo y duración), Tracks (la primera pista de vídeo y
  la primera de sonido que SOMA sabe decodificar), los Cues (para saltar) y los Cluster con SimpleBlock y BlockGroup, con los tres
  tipos de *lacing*. Acepta Cluster de tamaño desconocido (los WebM grabados en directo). No lee el archivo entero al abrir: las
  muestras se añaden a las tablas unos segundos por delante de lo que suena; un salto vuelve a empezar desde el Cluster que dicen
  los Cues (o, sin Cues, desde el principio). Todo lo que lee se comprueba; los tamaños imposibles recortan, no salen del archivo.
- `vp_vp9.c` y `vp_opus.c`: la misma interfaz que los demás decodificadores. VP9 de 8 bits y 4:2:0; Opus a 48 kHz descartando el
  *pre-skip*.
- `vp_core.c`: elige contenedor (MP4 o Matroska), decodificador de vídeo (H.264, H.265, VP9) y de sonido (AAC, Opus).
- `vp_libc.c`: `strcmp` y `strncmp`.

## Comprobado

- `tests/prueba_media_579.py` (ahora también salta hacia atrás con `media seek 1`): WebM con VP9 y Opus a 640×360, MKV con H.264 y
  AAC a 1280×720 y MKV con H.265 y Opus, en QEMU: se ve, suena el tono de 440 Hz, el tiempo avanza, salta, pantalla completa de
  borde a borde y Esc vuelve. Con todos los formatos de los parches 579 a 583: 100 de 100.
- `tests/fuzz_mkv_583.c` (en `make fuzz-archivos` si hay ffmpeg para la semilla): 5.000 variantes dañadas de un WebM y de un MKV
  con ASan y UBSan; ninguna lectura fuera ni muestra fuera del archivo.
- `test_vplay_252` compila y enlaza libvpx y libopus en el anfitrión.
- Necesita `make`.
