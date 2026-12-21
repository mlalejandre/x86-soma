# Parche 947: ninguna aplicación pinta por fuera de su ventana

<!-- SOMA_947_VENTANA_RECORTADA -->

Lo vio el autor en Montaje (el editor de vídeo): a veces se dibuja por fuera de la ventana.

## La causa

- **En Montaje**, el recorte de cada clip de la línea de tiempo empezaba en el borde de la pista pero medía lo que midiera el clip
  entero. Con el zoom puesto o la línea desplazada, un clip largo tiene miles de píxeles: sus miniaturas seguían pintándose por la
  derecha, encima del escritorio y de las demás ventanas.
- **En el escritorio**, el recorte de la ventana era solo el de partida: la aplicación lo podía cambiar por uno más grande, o
  quitarlo (`fb_reset_clip`), y muchas lo hacen después de pintar una lista. Desde ahí, cualquier cosa que no cupiera salía fuera.

## Qué cambia

- `fb_clip_ventana` / `fb_clip_ventana_quita` (`fb.c`): un límite con el cuerpo de la ventana. Todo recorte que se pida, y el «sin
  recorte», se queda dentro. Es otro límite aparte de los que ya había (lo visible de una ventana tapada, 519; la zona que se
  recompone, 807): los tres valen a la vez. Dentro de un búfer propio (`fb_target_begin`) no cuenta: ahí las coordenadas son otras.
- `her_render_app_body`, por donde pasa todo lo que pinta una ventana (800), lo pone y lo quita. El rescate de una aplicación que
  falla (221) también lo quita.
- `montaje_gui.c`: el recorte de cada clip va dentro de la pista (`recorta_en`), así que tampoco pisa el margen de la propia ventana.

## Pruebas

- `tests/test_ventana_recortada_947.c` (16 comprobaciones) con `fb.c` de verdad: quitar el recorte, pedir uno que se sale, uno entero
  fuera, los tres límites a la vez, un búfer propio y las zonas de clic. Sin el límite fallan 7.
- En QEMU, Montaje con dos vídeos, zoom y la línea desplazada.
