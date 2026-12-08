# Parche 579 — El reproductor, a pantalla completa y con la imagen suave

<!-- SOMA_579_MEDIA_COMPLETA -->

Petición del autor: pantalla completa en el reproductor multimedia y mejor calidad de la imagen, con poco consumo.

## El cambio

- **Pantalla completa.** Con **F**, doble clic en la imagen, el botón de su esquina o `media completa`. El escritorio deja de
  dibujarse: fondo negro y la imagen ajustada a la pantalla sin deformarla. Al mover el ratón o pulsar una tecla aparece una barra
  abajo (título, tiempo, progreso, «Esc para salir») que se esconde sola a los 2,5 s; en pausa se queda.
  - Teclas: **Esc** o **F** salen, **Espacio** pausa, **← →** (o `,` `.`) saltan 10 s, **S** detiene y sale.
  - Ratón: un clic pausa o sigue, doble clic sale, un clic en la barra salta a ese punto.
  - Solo se repinta con un fotograma nuevo o cuando cambia la barra (y, con ella visible, el reloj cada medio segundo); entre
    medias duerme 8 ms. Mientras dura, `fb_present` no pinta las capas del escritorio (esquinas de la ventana activa, bordes
    vivos, avisos, la pastilla del dictado), como cuando un programa tiene la pantalla en exclusiva (`fb_pantalla_sola`).
  - El bloqueo por inactividad no salta en pantalla completa (ya lo excluía para vídeo y juegos), ni el orbe ni la ayuda se ponen
    encima.
- **Imagen suave.** El vídeo ampliado se escalaba copiando el píxel más cercano (bloques y bordes en escalera). Ahora
  `fb_blit_scale_suave` interpola en bilineal: solo enteros, rojo y azul a la vez en una palabra, cada fila de la fuente se
  interpola en horizontal una vez y las filas del destino mezclan dos de una caché. A tamaño 1:1, copia directa. Se usa en la
  ventana y a pantalla completa.
- Para las pruebas: `media qemu <ext>` copia a `/videos` el archivo que da QEMU (`-fw_cfg name=opt/soma/media,file=...`) y lo
  reproduce.

## Comprobado

- `tests/prueba_media_579.py` (nueva): un AVI MJPEG + PCM de 640×360 generado con ffmpeg, en QEMU con 2 núcleos: se reproduce, la
  pantalla completa se pide y se atiende, la imagen llega de borde a borde de una pantalla de 1920×1080 (fuera, negro), ampliada
  da 5.940 colores distintos en el centro (bilineal), Esc vuelve al escritorio y el sistema sigue respondiendo. 6 de 6.
- x86_64 y AArch64 compilan. Necesita `make`.
