# Parche 626 — Montaje (5): el sonido

<!-- SOMA_626_MONTAJE_SONIDO -->

Quinto parche del editor de vídeo: los montajes suenan. El sonido de cada clip, música de fondo, volumen, fundidos, la música
que baja sola cuando hablan los clips, la forma de onda en la línea de tiempo, la vista previa con sonido y la exportación con
sonido AAC (el codificador del 625). **Necesita `make`.**

## En la ventana

- **Pestaña Música** en la biblioteca (Mi unidad/Audio y Descargas, y `/montaje` del almacén): MP3, FLAC, Ogg Vorbis, M4A/AAC.
  «Poner en el cabezal» la coloca donde está el cabezal.
- **Pista de música** bajo los clips: cada música con su nombre, su forma de onda (con el volumen y los fundidos aplicados) y el
  símbolo de bucle. Se elige con un clic y se **arrastra** para moverla; Supr la quita.
- **Forma de onda** en cada clip de vídeo (gris si está silenciado; un altavoz tachado lo marca).
- **Sonido** (botón, o la tecla **V**): volumen de 0 a 200 % con un deslizador, silenciar, fundido de entrada y de salida
  (no, 0,5, 1 o 2 s). Para una música, además: en bucle, quitarla y cuánto **baja bajo las voces** (35 % por defecto).
  **M** silencia el clip del cabezal.
- **La vista previa suena**: un hilo abre la tarjeta y le va dando la mezcla; si la tarjeta avanza, su reloj manda sobre la
  imagen (si está ocupada o no hay, la vista previa sigue muda con el reloj del sistema).
- Al exportar, primero «Preparando el sonido…» (los archivos que falten por decodificar) y luego la imagen y el sonido juntos.

## La mezcla (`src/apps/montaje_core.c`, pura)

- A 48 kHz estéreo. Cada clip suena con su volumen; las transiciones llevan su fundido de sonido (encadenado en el fundido y el
  deslizar, bajada y subida en el paso a negro) y los cortes un antichasquido de 8 ms. Fundidos propios por clip.
- Hasta 8 **músicas** con volumen (80 % por defecto), fundidos (1,5 s y 2,5 s), recorte y **bucle** hasta el final del montaje.
- **Atenuación automática**: mientras suena el sonido de un clip, la música baja (rampas de 300 ms). Los vídeos sin sonido no la bajan.
- Limitador suave por encima de −2,7 dB FS. La mezcla va por bloques alineados: sale igual en la vista previa y al exportar.
- En el `.montaje`: líneas `sonido`, `musica` y `atenua` (los proyectos del 623 se leen igual y suenan al 100 %).

## Por dentro

- El decodificador aislado tiene un modo de sonido para el editor (`vpa_*`, instancia «vpsonido»): PCM estéreo a la frecuencia
  pedida desde un instante, de MP4/MKV/WebM (AAC u Opus) y de MP3, FLAC y Ogg Vorbis.
- `src/apps/montaje_sonido.c`: un almacén con el sonido de cada archivo del proyecto (solo el tramo que se usa; trozos de 128 KiB,
  hasta 448 MB, se libera lo que ya no se usa) y un pico cada 512 muestras para dibujar. Lo llena un hilo propio.

## Órdenes nuevas

`montaje volumen <clip> <0-200>`, `silencio <clip>`, `fundidos <clip> <entrada_ms> <salida_ms>`, `musica anade [segundo] <ruta>`,
`musica quita|volumen|bucle|mueve|fundidos <n> ...`, `atenua <1-100>`, `sonido` (lo que hay decodificado).

## Comprobado

| Prueba | Resultado |
|---|---|
| `tests/test_montaje_626.c` (en `make test`, con ASan): volumen, silencio, fundidos de cada transición, antichasquido, fundidos propios, música con fundidos, bucle y atenuación, limitador, la mezcla igual pidiéndola de una vez o a trozos, archivo de ida y vuelta, 7 archivos mal formados, 3000 operaciones al azar | 37 966 comprobaciones, 0 fallos |
| `tests/prueba_montaje_626.py` en QEMU (q35 con HDA grabando en WAV): dos vídeos con tonos de 440 y 880 Hz, uno sin sonido y una música MP3 en bucle | 10 de 10: pista AAC estéreo a 48 kHz de la misma duración que la imagen, cada tono en su sitio, la música al 80 % sobre el vídeo mudo y 2,95 veces más baja bajo los clips (se esperaban 2,9); la vista previa suena por la tarjeta (440 Hz al principio) |
| `tests/prueba_montaje_624.py`, `tests/test_montaje_623.c` | siguen bien |
| `make ARCH=aarch64` | compila |

Lo siguiente: filtros y velocidad (627).
