# Parche 580 — MP4 (H.264 y AAC) en el reproductor, aislado y hasta 1080p

<!-- SOMA_580_MEDIA_MP4 -->

Petición del autor: más decodificadores de vídeo estándar en el reproductor multimedia, con poco consumo y seguridad.

## El cambio

- **SOMA Media abre MP4, M4V, MOV y M4A** (vídeo H.264 y sonido AAC, lo que graban los móviles y las cámaras y lo que se descarga
  casi siempre). No se decodifican en el núcleo: van al **reproductor aislado de ring 3** (`vplay`, el que ya usaba YouTube nativo:
  libavc y libxaac, sin más llamadas al sistema que dormir, la hora y el audio). El núcleo solo le da el archivo por trozos y recoge
  los fotogramas; si un vídeo rompe el decodificador, se para ese proceso y la ventana avisa.
  - La ventana, la pantalla completa (579), la pausa, los saltos y la barra de progreso funcionan igual que con los AVI.
  - La biblioteca los marca como reproducibles (antes salían como «formato no compatible»); `media list` los muestra como
    `[aislado]`.
- **Hasta 1080p** (antes 854×480). Para que eso no cueste memoria siempre, los dos fotogramas de la región compartida van **bajo
  demanda**: solo ocupan lo que use el vídeo (un 480p de YouTube, lo mismo que antes). El control y el anillo de entrada, que
  escribe el núcleo, siguen reservados. La copia del fotograma en el núcleo se reserva del tamaño del vídeo. El montón del proceso
  puede llegar a 160 MiB (H.264 guarda hasta 16 fotogramas de referencia), también bajo demanda.
- Lo que siguen sin abrir: MKV, WebM, MPEG, MP3, OGG, FLAC, Opus (parches siguientes).

## Comprobado

- `tests/prueba_media_579.py mp4 mp4-1080 m4a`: vídeos generados con ffmpeg (H.264 High a 1280×720, Main a 1920×1080, con AAC; y
  un M4A solo sonido) en QEMU: se reproducen, a pantalla completa de borde a borde y Esc vuelve. 14 de 14; el AVI sigue 6 de 6.
- Las pruebas del reproductor aislado y de YouTube del anfitrión (`test_vplay_252` y las 67 de YouTube).
- Necesita `make`.
