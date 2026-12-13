# Parche 771: archivos en el escritorio y ordenarlos

Marca: `SOMA_771_ESCRITORIO`. Pedido el 13-12 junto con el dock (772).

## Lo que cambia

- **El escritorio enseña archivos.** Lo que hay en `/usuario/Escritorio` sale en el escritorio, en columnas desde la esquina de
  arriba a la izquierda (debajo de la barra si va arriba): un icono por tipo (carpeta, o una hoja con la extensión en una banda de
  color) y el nombre en dos líneas. Un clic lo selecciona, **doble clic lo abre** como en Archivos, **arrastrarlo** lo lleva a una
  ventana de Archivos o a una aplicación (764/765). Con el escritorio delante, **Intro** abre y **Supr** lo manda a la Papelera.
- **Soltar algo en el escritorio** (desde Archivos, o cualquier arrastre de archivos) lo lleva a `/usuario/Escritorio`: lo mueve si
  es del mismo disco y lo copia si no (Ctrl copia, Mayús mueve, como en 764). Nunca se pisa nada: si ya hay uno con ese nombre se
  guardan los dos.
- **Al acabar, pregunta:** «¿Ordenar «informe.pdf»?», con la carpeta a la que iría cada uno.
  - **Ordenar** (Intro): cada uno va a su carpeta de Mi unidad según su tipo, creando la subcarpeta si hace falta.
  - **Dejar en el escritorio** (Esc): se queda en el escritorio.
- **Clic derecho** en el escritorio:
  - sobre un icono: Abrir, **Ordenar (a Documentos › PDF)**, Mostrar en Archivos, Mover a la Papelera;
  - en el hueco: **Ordenar el escritorio** (todo lo que haya), Abrir la carpeta Escritorio, Fondo de pantalla... (antes el clic
    derecho abría directamente el fondo de pantalla).
- Mientras copia u ordena, una pastilla abajo a la izquierda dice qué hace («Ordenando el escritorio (2 de 5)...»); al acabar, un
  aviso dice dónde ha ido cada cosa, y las ventanas de Archivos se recargan.

### A dónde va cada tipo

| Tipo | Carpeta |
|---|---|
| Imágenes (png, jpg, gif, webp, svg...) | Imágenes |
| Vídeos (mp4, mkv, avi, mov, webm...) | Vídeos |
| Audio (mp3, wav, ogg, flac...) / MIDI | Audio / Audio › MIDI |
| PDF | Documentos › PDF |
| Notas (txt, md) | Documentos › Notas |
| Hojas de cálculo (xlsx, ods, csv...) | Documentos › Hojas de cálculo |
| Presentaciones (pptx, odp) | Documentos › Presentaciones |
| Libros (epub...), partituras, fuentes | Documentos › Libros / Partituras / Fuentes |
| Documentos (docx, odt, rtf, tex...) | Documentos |
| Código (py, c, js, html, json...) | Proyectos › Código |
| Comprimidos (zip, tar, gz, 7z, rar) | Descargas › Comprimidos |
| ROM de consolas (nes, sfc, gb, gba...) | ROM y BIOS (si no se puede escribir, Descargas) |
| Carpetas | Documentos |
| Lo demás | Descargas |

## Cómo está hecho

- `src/apps/esc_orden.h`: la tabla de tipos y carpetas (pura; `tests/test_esc_orden_771.c`). `.md` es Markdown (Notas), no ROM.
- `src/apps/escritorio.c/.h`: la lista de `/usuario/Escritorio` y los trabajos (recibir y ordenar) con el motor de 762 en el hilo
  «escritorio», siempre «conservar los dos» ante un nombre repetido. Los recibidos se sacan comparando la carpeta antes y después.
- `src/ui/gui_escritorio.c` (incluido en `gui.c`): el dibujo, el ratón, las teclas, el menú y la pregunta (con `hz_modal`).
  Gasta poco: la carpeta se relee cada 2 s como mucho, los cortes de los nombres se calculan al leer, y si una ventana tapa
  todos los iconos no se dibujan.
- `fm_abre_ruta()` (fm.c): abrir un archivo como con doble clic en Archivos.
- `gui_arrastre.c`: el escritorio vacío es un destino (`ARR_DEST_ESCRITORIO`) si alguna ruta no está ya en el escritorio.

## Pruebas

- `tests/test_esc_orden_771.c` y `tests/test_escritorio_771.py` (en `make test`).
- `tests/prueba_escritorio_771.py` (a mano, QEMU con el pendrive de SOMA): arrastra un PDF al escritorio y lo ordena, arrastra
  una nota y la deja, y luego «Ordenar el escritorio»; mira en el pendrive dónde ha quedado cada uno.
