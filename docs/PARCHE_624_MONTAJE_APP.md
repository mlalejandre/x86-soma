# Parche 624 — Montaje (3): la ventana del editor de vídeo

<!-- SOMA_624_MONTAJE_APP -->

Tercer parche del editor de vídeo: la aplicación **Montaje**, al estilo de iMovie, en el escritorio (icono de una claqueta
al final del panel, en el catálogo como «Montaje», o con la orden `montaje`). Usa el proyecto y la exportación del 623; lo
que se hace en la ventana se ve en las órdenes y al revés. **Necesita `make`.**

## La ventana (`src/apps/montaje_gui.c`)

- **Barra**: el proyecto (nombre, clips, duración, tamaño), avisos, y Nuevo, Abrir, Guardar y **Exportar**.
- **Biblioteca** a la izquierda, con pestañas Vídeos, Fotos y Proyectos: lo que hay en Mi unidad (Vídeos, Imágenes,
  Proyectos y Descargas) y en `/montaje` del almacén, con **miniaturas** y la duración de cada vídeo. Doble clic, Intro o
  «Añadir al montaje» lo pone al final (un proyecto, lo abre).
- **Visor** con la **vista previa**: un hilo compone el fotograma en el cabezal con el mismo motor que exporta (transiciones,
  Ken Burns y títulos incluidos) y, al reproducir, sigue el reloj. Debajo: reproducir/pausa, el tiempo, Cortar, Quitar, la
  transición de entrada del clip elegido (Corte, Fundido, Negro, Desliza) y **Título** (texto, abajo o en el centro).
- **Línea de tiempo** abajo: cada clip con sus miniaturas y su duración a escala, la transición en la junta (F, N, D), una T
  si lleva título, regla con marcas según el zoom y el cabezal rojo. Clic: cabezal y clip elegido. **Arrastrar** un clip lo
  mueve; arrastrar sus **bordes** lo recorta (una foto, solo el final: su duración). Rueda: desplazar; Ctrl+rueda o −/+: zoom.
- **Exportar**: 480p, 720p o 1080p y 24, 25 o 30 fotogramas/s; barra de progreso con Cancelar y, al terminar, «Ver el vídeo»
  (lo abre en el reproductor). El borde de la ventana se ilumina mientras exporta.
- **Teclas**: Espacio reproducir, S cortar en el cabezal, Supr quitar el clip, flechas un fotograma (Mayús: un segundo),
  Inicio/Fin, T título, Ctrl+S guardar, Ctrl+E exportar, Esc cierra el diálogo, quita la selección o cierra la ventana.

## Por dentro (`src/apps/montaje.c`)

- El motor de composición del 623 se separa en `struct mj_motor` (dos ranuras de vídeo, la capa del título): lo usan la
  exportación y la vista previa. La vista previa suelta el decodificador mientras se exporta y lo recupera después.
- Una tercera instancia del decodificador aislado (`VPF_N` = 3) para miniaturas y duraciones, en su propio hilo y por turno.
- `montaje_version()` cambia con cada edición: la ventana se repinta sola cuando una orden cambia el proyecto.
- Arreglo: `bib_mete` ya no usa `strlen` (el núcleo no lo tiene).

## Comprobado

| Prueba | Resultado |
|---|---|
| `tests/prueba_montaje_624.py` en QEMU (1920x1080): proyecto con dos vídeos y una foto, `montaje ventana`, capturas; S corta (4 clips), Supr quita (3), Espacio reproduce, Ctrl+E e Intro exportan; la orden `montaje lista` ve el proyecto | 12 de 12 |
| El MP4 exportado desde la ventana | 276 fotogramas (9,2 s a 30 fps), lo que dura el montaje editado |
| `tests/test_hz_inventario_468.py`, `tests/test_hz_catalogo_472.py` | 0 fallos (37 aplicaciones) |
| `make ARCH=aarch64` | compila (la ventana dice que necesita un PC x86_64) |

El sonido (el de los clips, música de fondo, volumen y fundidos) llega en el 625.
