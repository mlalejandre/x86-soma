# Parche 832: el vídeo se ve dentro de la página

Marca: `SOMA_832_VIDEO_EN_PAGINA`.

## Lo que cambia

Desde el 350, un clic en un `<video>` abría su MP4 en otra ventana, la del reproductor de SOMA. Ahora se reproduce **en su sitio
dentro de la página**, como en Chrome o Safari, con sonido y con sus controles encima:

- pausa y seguir, con el botón o con un clic en el vídeo;
- una barra para saltar, que enseña también lo descargado;
- el tiempo, «0:12 / 1:30», si el vídeo es bastante ancho;
- **ver en grande**: lo pasa al reproductor de SOMA de siempre;
- **cerrar**.

Los controles se ven al pasar el ratón por encima, en pausa y mientras carga, y se esconden a los 2,5 s de reproducción.

El vídeo se para al cambiar de página o de pestaña, y al cerrar la ventana. Formatos: los del reproductor nativo (MP4 con H.264 y
AAC, como el formato 18 de YouTube). Si el `<video>` no tiene sitio en la página (no se ve), se abre en el reproductor como antes.

## Cómo

- **Motor (`web_page.c`, `video_play350`).** Al pedir el vídeo, guarda también dónde está el `<video>` (`media_x/y/w/h`, en
  coordenadas del documento). `websvc` lo publica en `w3_state`, antes de `url[]`.
- **Ventana (`browser.c`).** El vídeo lo arranca el hilo trabajador (`J_VIDEO`), porque `vps_start` puede esperar a que acabe el
  anterior. La fuente es un MP4 por http(s) con peticiones Range: `yt_fuente_mp4`, la misma conexión que usa el reproductor de
  YouTube.
- **Dibujo.** Cada fotograma se pinta escalado con su proporción (`fb_blit_scale_suave`), recortado a la vista y encima de la
  página. No entra en la instantánea de la página, así que el desplazamiento rápido sigue igual. La huella del dibujo incluye el
  número de fotograma, para repintar con cada uno.
- **Un reproductor para todo el sistema.** Hay uno solo. `vps_gen()` (nuevo en `vplay_sys.c`) sube con cada arranque y parada:
  - si YouTube o Media arrancan otro vídeo, el de la página se retira;
  - al revés, YouTube y Media ya no paran el vídeo que ha arrancado el navegador.
- **aarch64.** No tiene reproductor nativo; allí no cambia nada.

## Pruebas

- `tests/test_video_832.py` (en `make test`, 15 comprobaciones).
- `tests/prueba_video_832.py`: QEMU con red. ffmpeg genera un MP4 de 640x360 (H.264 Baseline + AAC) y un servidor del anfitrión
  lo sirve con Range. `navegador video <url>` abre una página con ese `<video>`, hace clic y comprueba:
  - que se ve en su sitio (480x270);
  - que llegan fotogramas;
  - que la pausa para;
  - que se puede saltar al 60 %;
  - que se para al irse de la página.
