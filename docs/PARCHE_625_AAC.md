# Parche 625 — Montaje (4): codificador AAC propio y sonido en el MP4

<!-- SOMA_625_AAC -->

Cuarto parche del editor de vídeo: para que los montajes salgan con sonido hace falta codificarlo, y SOMA no tenía codificador
de audio. Ahora tiene uno de **AAC-LC**, propio y en enteros (el núcleo no usa coma flotante), y el escritor de MP4 sabe meter
una pista AAC. Lo estrena la grabación de pantalla. **Necesita `make`.**

## El codificador (`src/core/aac_enc.c`)

- AAC-LC, 44,1 o 48 kHz, mono o estéreo, de 32 a 320 kb/s. Tramas de 1024 muestras con ventana larga (seno).
- **MDCT** de 2048 → 1024 hecha con una FFT compleja de 512 puntos en enteros de 64 bits (giros en Q30).
- **Cuantización**: un factor de escala por banda que deja la misma relación señal/ruido en todas, con un suelo de −40 dB
  respecto a la banda más fuerte (lo muy flojo al lado de lo fuerte no se oye y no gasta bits). Los umbrales de
  `(j − 0,4054)^(4/3)` van en una tabla y se busca por bisección: sin coma flotante.
- **Control de tasa**: búsqueda binaria del desplazamiento global para que la trama quepa en su presupuesto, con **reserva de
  bits** (el silencio ahorra para los pasajes difíciles). Ancho de banda según la tasa (18 kHz a 96 kb/s por canal o más).
- **Codificación**: para cada banda, el libro de Huffman (1 a 11, con escapes) que menos bits gasta; secciones, factores de
  escala diferenciales. Las tablas salen de libxaac (Apache 2.0) con `tools/aac_tablas.py`, que comprueba que cada libro es un
  código prefijo completo.
- Sin memoria dinámica ni estado global: dos codificadores pueden trabajar a la vez.

## El MP4 (`src/core/mp4_wr.c`)

- Pista de audio **AAC** (`mp4a` + `esds` con la configuración del decodificador), un tamaño por trama, y una **lista de
  edición** que salta la trama de arranque del codificador: el sonido empieza exactamente con la imagen.

## Grabar la pantalla con sonido

- Ahora sale un **.mp4** con el sonido en AAC (mono, 96 kb/s) en vez de un .mov con PCM: ocupa unas ocho veces menos en el sonido
  y se abre en cualquier reproductor o web.

## Comprobado

| Prueba | Resultado |
|---|---|
| `tests/test_aac_625.py` (en `make test`, con ASan y UBSan): tono, acorde, ruido rosa, silencio, ruido blanco a tope, onda cuadrada saturada y mono, decodificados con ffmpeg sin un error | 8 de 8; tono y acorde a 50 dB de SNR, el silencio sale silencio (2,6 kb/s), tasa media dentro del 3 % |
| MP4 con H.264 + AAC | ffprobe ve las dos pistas; con la lista de edición el audio decodificado coincide con el original sin desfase (50 dB) |
| `tests/prueba_grabacion_616.py` en QEMU (grabar 1080p con un tono de 1 kHz) | todo bien: H.264 y AAC a 48 kHz, el tono está |
| Velocidad (anfitrión) | ~90 veces tiempo real en estéreo a 160 kb/s |
| `make ARCH=aarch64` | compila |

El sonido en Montaje (el de los clips, música, volumen, fundidos y exportar con sonido) llega en el 626.
