# Parche 581 — MP3, FLAC y Ogg Vorbis en el reproductor aislado

<!-- SOMA_581_MEDIA_AUDIO -->

Petición del autor: más decodificadores estándar en el reproductor multimedia, con poco consumo y seguridad.

## El cambio

- **SOMA Media reproduce MP3, FLAC y Ogg Vorbis** (`.mp3`, `.flac`, `.ogg`, `.oga`), en el mismo proceso aislado de ring 3 que los
  MP4 (`vplay`). Decodificadores pequeños, de un solo archivo y de licencia libre, en `third_party/audio`:
  - **minimp3** (CC0) para MP3, con índice de tramas para saltar con precisión;
  - **dr_flac** (dominio público o MIT-0) para FLAC, leyendo a trozos con saltos;
  - **stb_vorbis** (dominio público o MIT) para Ogg Vorbis; este se lee entero en el montón del proceso (hasta 96 MiB), porque
    sin stdio no sabe leer de otra forma. Va en su propio archivo (`vp_ogg.c`): sus nombres chocan con los de minimp3.
- `vp_aud.c`: el reproductor de solo sonido. Reloj del audio, como con los MP4; decodifica con 300 ms de adelanto; pausa y saltos;
  si la tarjeta no acepta la frecuencia del archivo, pasa a 48 kHz por interpolación lineal. El tipo se reconoce por el
  contenido (`fLaC`, `OggS` con Vorbis, sincronía MPEG o `ID3`), no por la extensión. Ogg Opus avisa de que aún no lo sabe leer.
- **Vídeo con el equipo justo** (los MP4): el sonido va primero (hasta 16 cuadros de audio por vuelta antes de decodificar vídeo)
  y, si los fotogramas llegan tarde, se enseña uno cada 250 ms en vez de ninguno. Antes, en QEMU sin aceleración, un 720p sonaba a
  trozos (el tono de prueba medía 211 Hz en vez de 440) o se quedaba en negro.
- `vp_libc.c`: `realloc` y `abs`.

## Comprobado

- `tests/prueba_media_579.py`: ahora graba lo que suena (QEMU con `-audiodev wav`) y mide la frecuencia del tono de prueba. MP3,
  FLAC, Ogg, M4A, MP4 (360p y 720p) y AVI: 440 Hz; el tiempo avanza y la duración es la del archivo. 47 de 47 (el 1080p no se mide
  en tiempo real con seis máquinas TCG a la vez).
- `test_vplay_252` (el reproductor en el anfitrión) compila y enlaza los nuevos archivos.
- Necesita `make`.
