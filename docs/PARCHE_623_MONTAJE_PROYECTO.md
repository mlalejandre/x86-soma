# Parche 623 — Montaje (2): el proyecto, las transiciones, los títulos y exportar a MP4

<!-- SOMA_623_MONTAJE_PROYECTO -->

Segundo parche del editor de vídeo. Aquí está todo lo que hace un montaje, manejado con órdenes; la ventana llega en el 624.
**Necesita `make`.**

## El proyecto (`src/apps/montaje_core.c`, puro)

- Una lista de hasta 64 clips seguidos: trozos de vídeos (de un instante a otro del archivo) o fotos (4 s al añadirlas, de
  0,5 a 60 s, con **Ken Burns**: llenan la imagen y se acercan despacio hasta un 12 %).
- Cada clip, salvo el primero, entra con una **transición**: corte, **fundido** (encadenado: se solapan), **negro** (el
  anterior se va a negro y este sale de negro) o **desliza** (entra desde la derecha empujando al anterior). De 0,2 a 3 s;
  el solape nunca pasa de la mitad de ninguno de los dos clips.
- Cada clip puede llevar un **título** abajo o en el centro, que aparece y se va con un fundido corto.
- Edición: cortar un clip en dos, recortar su principio y su final, mover, quitar. Todo lo que no tiene sentido se rechaza
  (clips de menos de 200 ms, recortes fuera del archivo, más de 64 clips).
- **Archivo de proyecto `.montaje`** (texto): se guarda y se vuelve a leer igual; lo mal formado se rechaza entero.
- **Composición** de cada fotograma: los vídeos se ajustan sin recortar (bandas negras si la proporción no es 16:9), con
  escalado bilineal (copia exacta si el tamaño ya es el de salida); fundidos y paso a negro en 8 bits; títulos con alfa.

## Exportar (`src/apps/montaje.c`)

- En un hilo aparte, fotograma a fotograma: qué hay en ese instante, la imagen de cada clip (vídeos con el decodificador
  aislado del 622, dos a la vez en las transiciones; fotos con el decodificador de imágenes aislado), la composición, el
  título (dibujado con la letra del sistema en un búfer propio, con sombra) y el **codificador H.264 propio** (616).
- Sale un **MP4** en Mi unidad/Vídeos (o en `/montaje` del almacén sin Mi unidad), escrito por trozos: no hace falta tenerlo
  en memoria. Formatos: 480p, 720p (por defecto) o 1080p, a 24, 25 o 30 fotogramas por segundo.
- Si algo falla (un archivo que ya no está, sin sitio), se para, se borra el archivo a medias y lo dice.
- El sonido llega en el 625.

## Órdenes

`montaje nuevo [nombre]`, `anade <ruta>`, `lista`, `corta <clip> <ms>`, `recorta <clip> <ent> <sal>`, `quita <clip>`,
`mueve <clip> <posición>`, `transicion <clip> corte|fundido|negro|desliza [ms]`, `titulo <clip> [centro] <texto>`,
`formato 480|720|1080 [24|25|30]`, `guarda [ruta]`, `abre <ruta>`, `exporta [ruta]`, `estado`, `cancela`. Los clips se
numeran desde 1. Solo en PC x86_64 (los vídeos necesitan el decodificador aislado).

## Comprobado

| Prueba | Resultado |
|---|---|
| `tests/test_montaje_623.c` (en `make test`): tiempos con cada transición, cortar, recortar, mover, quitar, títulos (sin partir una letra UTF-8), archivo de ida y vuelta, 12 archivos mal formados, composición (copia exacta, bandas, fundido, deslizar, negro, Ken Burns, capa con alfa), 4 000 operaciones al azar y 3 000 textos al azar con ASan | 221 919 comprobaciones, 0 fallos |
| `tests/prueba_montaje_623.py` en QEMU: dos vídeos (16:9 y 4:3) y una foto; cortar, deslizar, fundido, paso a negro, títulos, guardar y abrir el proyecto, exportar y mirar el MP4 con ffmpeg | 13 de 13 |
| El MP4 exportado | H.264 1280x720, 291 fotogramas, 9,7 s; el clip 1 es el vídeo original en su instante (44,9 dB), el 4:3 con bandas, negro en la transición, la foto, los dos títulos |
| Velocidad en QEMU sin KVM | 8,9 fotogramas por segundo a 720p |
| `make ARCH=aarch64` | compila |
