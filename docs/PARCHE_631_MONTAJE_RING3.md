# Parche 631 — Montaje (10): exportar en ring 3

<!-- SOMA_631_MONTAJE_RING3 -->

Décimo parche del editor de vídeo. **La codificación del vídeo exportado (H.264 y AAC) sale del núcleo** y pasa a un proceso
aislado de ring 3. Es lo que más CPU gasta en el editor. **Necesita `make`.**

## Qué corre dónde

| Parte | Dónde |
|---|---|
| Leer vídeo (H.264, H.265, VP9) y sonido (AAC, Opus, MP3, FLAC, Vorbis, WAV) | ring 3 (`vplay`, desde los parches 622, 626 y 630) |
| Leer fotos (PNG, JPEG…) | ring 3 (`imgdec`) |
| **Codificar al exportar (H.264 + AAC)** | **ring 3 (`vplay` en modo codificar, nuevo)** |
| Componer cada fotograma (transiciones, filtros, títulos) y mezclar el sonido | núcleo, sobre datos ya decodificados |
| Escribir el MP4 en el disco | núcleo (es quien escribe archivos) |
| La ventana y el archivo `.montaje` | núcleo, igual que en el resto de aplicaciones de SOMA (un formato propio y sencillo, como «SOMA-DOC») |

El proceso codificador es el mismo `vplay.elf` en un modo nuevo, `VP_MODE_CODIFICA`, así que no añade otro programa a la imagen.
Usa los codificadores enteros de siempre (`src/core/h264_enc.c` y `aac_enc.c`), compilados también para ring 3. Solo puede
dormir y mirar la hora: no tiene archivos, red ni más llamadas al sistema.

## Cómo hablan (`vp_abi.h`)

- El núcleo compone el fotograma *n* + 1 **mientras** el proceso codifica el *n*. Hay dos trabajos en vuelo, en los dos búferes
  de fotograma de la región compartida.
- Cada trabajo lleva los píxeles XRGB y, detrás, hasta 8 tramas de 1024 muestras estéreo. También puede ir sin imagen, si el
  final del sonido no cabe en un solo trabajo.
- Lo codificado vuelve por el anillo de 8 MB como registros `struct vpc_reg` (tipo, tamaño, si es fotograma clave) seguidos de
  los datos, rellenos a 16 bytes.
- Las cabeceras SPS, PPS y ASC llegan en la página de control antes de `enc_listo`.

Desconfianza: el núcleo comprueba todo lo que dice el proceso antes de usarlo, es decir:

- tamaños de SPS y PPS;
- `out_w` frente a `out_r`;
- la marca, el tipo y la longitud de cada registro, que no puede pasar del máximo de una trama H.264 ni de lo que hay en el anillo.

Si algo no cuadra, o el proceso muere, la exportación falla con un mensaje claro y el archivo a medias se borra.

Memoria:

- Los dos búferes de trabajo solo se reservan para el tamaño exportado. A 1080p son 2 × 8,3 MB.
- El montón del codificador vive en el proceso y desaparece con él.
- El núcleo ya no reserva el estado de H.264 ni el de AAC. Solo guarda un registro para leer.

Tamaños: hasta 1920 de lado, con el límite del área de 1080p: 1920×1080, 1080×1920 y 1080×1080.

## Fluidez

Antes, el hilo que exportaba solo soltaba la CPU cada 4 fotogramas. Ahora el reloj interrumpe al proceso codificador y el
sistema sigue respondiendo.

La ventana también deja de repintar el diálogo de progreso en cada vuelta: lo repinta cuando avanza un 0,5 % o cambia de fase.
Ese repintado se comía el tiempo ganado. Con el cambio, exportar los 20 s a 720p de la prueba del parche 630 tarda lo mismo que
codificando en el núcleo (88,8 s frente a 87,8 s en QEMU sin KVM), y el sistema sigue respondiendo durante la exportación.

El registro dice cuánto ha trabajado cada parte, por ejemplo:

    [MONTAJE] ring 3: codificando 78914 ms, esperando 8731 ms; el nucleo espera 49806 ms

## Otros cambios

- En la pista de música, si hay música y voces en off a la vez, la pista se parte en dos: la música arriba y las voces abajo.
  Así no se tapan y se puede elegir cada una.

## Pruebas

`tests/prueba_montaje_631.py` (QEMU, 11/11) exporta un montaje a **1080p** con dos vídeos con sonido. Comprueba:

- que **cancelar** a medias funciona, que el proceso `vpcodifica` desaparece y que el archivo a medias se borra;
- que la segunda exportación sale entera;
- con ffprobe y ffmpeg: 1920×1080 H.264 y AAC estéreo a 48 kHz con la misma duración, que se decodifica sin errores, una PSNR
  de 31,8 dB contra el original y que suena 440 Hz y después 880 Hz.

Siguen pasando 624, 626, 628 (vertical 720×1280), 629 y 630.

## Lo que queda en el núcleo, y por qué

- El grabador de pantalla (`scrcap`) sigue codificando en el núcleo. No es parte del editor.
- La composición se queda en el núcleo porque trabaja con fotogramas ya decodificados y con las fuentes del sistema para los
  títulos.
