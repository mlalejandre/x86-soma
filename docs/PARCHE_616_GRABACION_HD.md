# Parche 616 — Grabación de pantalla en HD nativo (H.264)

<!-- SOMA_616_GRABACION_HD -->

Tercera de las tareas finales y sugerencia 23 de la valoración. Los vídeos de la pantalla se graban a tamaño real y a 30 tramas por
segundo, en H.264: un MP4 (o un MOV si llevan sonido) que abre cualquier reproductor o red social. Antes eran AVI con JPEG a la
mitad de tamaño y 10 tramas/s, guardados en memoria hasta un máximo de 48 MiB.

## Qué cambia para quien graba

- **Por defecto**:
  - 1920x1080 en el portátil (el tamaño real de la pantalla), a 30 tramas/s;
  - **MP4** si es solo imagen; **MOV** con sonido (PCM de 16 bits a 48 kHz, sin pérdida).
- Se graba lo mismo que antes y desde los mismos sitios: la cámara de la barra, Control+ImprPant, la aplicación Captura y la orden
  `captura`.
- **Sin límite de memoria**: el vídeo y el sonido van al archivo mientras se graban. El tope es de 3 horas (lo que ocupan los
  índices) y lo que quepa en el disco; si se llena, se para y se guarda lo grabado.
- **Ocupa poco**: lo que no cambia en pantalla casi no ocupa. Unos segundos de escritorio con ventanas abriéndose son unos pocos MB.
- `captura formato avi` vuelve al AVI de antes y `captura formato hd` al nuevo. `captura escala 2` graba a la mitad de tamaño.
- Las fotos ya eran PNG a tamaño real y no cambian.

## Cómo funciona

- **Codificador** (`src/core/h264_enc.c`). Es propio y no usa memoria del núcleo: la memoria la reserva quien lo llama.
  - **Perfil**: H.264 Baseline restringido, CAVLC, una sola porción por trama y sin filtro de bloques. Colores BT.709 4:2:0,
    escritos en la cabecera.
  - **Trama a trama**:
    - cada macrobloque de 16x16 se compara con la trama anterior tal cual llegó;
    - si no ha cambiado, se salta (P_Skip);
    - si ha cambiado, va como P 16x16 con movimiento cero y su diferencia;
    - las tramas clave (una cada 5 s, para poder saltar en el reproductor) usan predicción intra 16x16: vertical, horizontal o DC,
      la que más se parezca.
  - **Calidad**: fija (QP 20), muy buena para texto. En QEMU, una trama de 1080p tarda unos 10 ms.
  - **Instantánea**: cada macrobloque que se codifica se copia antes, así que lo que se codifica es exactamente lo que se recuerda,
    aunque la pantalla cambie a la vez.
  - **Reconstrucción**: sigue la norma al pie de la letra, así que la referencia del codificador es exactamente lo que verá el
    reproductor. La prueba lo compara bit a bit con ffmpeg.
- **Contenedor** (`src/core/mp4_wr.c`):
  - escribe `ftyp`, luego `mdat` con las tramas y el audio intercalados (trozos de unos 0,7 s), y al cerrar el `moov` con los
    índices;
  - los tiempos son los reales de cada trama (ritmo variable);
  - el tamaño de `mdat` se corrige reescribiendo los primeros 512 bytes, así que funciona también en exFAT (Mi unidad), que solo
    reescribe sectores enteros.
- **Audio**: el sonido interno del sistema se recoge como antes, pero los trozos se reutilizan en anillo a medida que se escriben,
  en lugar de acumularse en memoria.
- **Dónde se guarda**: en Vídeos de Mi unidad (`pantalla_NNN.mp4` / `.mov`) si hay pendrive de SOMA; si no, en `/capturas` del
  almacén.

## Pruebas

- `tests/test_h264_616.py` (en `make test`; sin ffmpeg se omite):
  - codifica escritorios sintéticos en cinco tamaños, entre ellos 1080 (con recorte) y tamaños que no son múltiplo de 16, con QP
    de 16 a 40 y distintas distancias entre tramas clave;
  - lo que decodifica ffmpeg tiene que ser **idéntico** a la referencia del codificador, y la calidad (PSNR) buena;
  - además, el MP4 y el MOV con audio: ffprobe los entiende, las tramas son las mismas y el audio llega entero.
- `tests/prueba_grabacion_616.py` (QEMU, con un pendrive de SOMA y audio HDA):
  - **valores por defecto**: H.264, tamaño real, 30 tramas/s;
  - **vídeo sin sonido**: un MP4 de 1920x1080 con unas 400 tramas en 14 s, que ffmpeg decodifica sin errores, con tiempos
    crecientes y tramas clave cada 5 s; la última trama coincide con la pantalla de QEMU en ese momento (PSNR de 35 dB);
  - **vídeo con sonido**: un MOV con un tono de 1 kHz sonando, y el tono está en el audio.
- `tests/prueba_captura_614.py` ahora espera el MP4.
