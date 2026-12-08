# Parche 582 — H.265 (HEVC) en el reproductor aislado

<!-- SOMA_582_MEDIA_HEVC -->

Petición del autor: más decodificadores de vídeo estándar en el reproductor multimedia.

## El cambio

- **H.265 / HEVC de 8 bits en MP4** (`hvc1` y `hev1`, lo que graban los iPhone desde hace años y muchos móviles y cámaras), en
  el reproductor aislado de ring 3. Con **libhevc** (`third_party/libhevc`, Apache 2.0): el decodificador por software de Android,
  de los mismos autores que libavc, que ya usaba SOMA para H.264. Solo C genérico, un hilo, como libavc.
- `vp_hdec.c`: la misma interfaz que `vp_vdec.c` (H.264), en su propio archivo porque `iv.h` e `ivd.h` de las dos bibliotecas
  se llaman igual. La conversión de color a XRGB es la misma para los dos (`vp_yuv_a_xrgb`).
- `mp4.h`: reconoce las entradas `hvc1` y `hev1` con su caja `hvcC`, y la pasa a Annex B (VPS, SPS y PPS) con `mp4_hvcc`.
- `vp_core.c`: elige el decodificador de vídeo según la pista. Un HEVC de 10 bits (Main 10) avisa de que no se puede abrir.

## Comprobado

- `tests/prueba_media_579.py hevc hevc-hev1`: MP4 con HEVC (libx265) a 1280×720 (`hvc1`) y a 640×360 (`hev1`), con AAC, en QEMU:
  se ve, suena el tono de 440 Hz, el tiempo avanza, pantalla completa de borde a borde y Esc vuelve. 16 de 16.
- `test_vplay_252` compila y enlaza libhevc en el anfitrión.
- Necesita `make`.
