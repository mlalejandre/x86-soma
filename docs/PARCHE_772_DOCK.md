# Parche 772: el dock de la esquina

Marca: `SOMA_772_DOCK`. Pedido el 13-12 junto con el escritorio con archivos (771).

## Lo que cambia

Un dock propio, independiente de la barra de menú: una pastilla de cristal en la **esquina derecha opuesta a la barra** (abajo a
la derecha si la barra va arriba, que es lo de siempre; arriba a la derecha si la barra va abajo). Va por encima de las ventanas.

- **Lanzadores**: los que se elijan (al principio, Internet, Archivos y Terminal). Un clic trae la ventana de esa aplicación (la
  más reciente, aunque esté apartada) o la abre; un punto debajo dice que está abierta. Al pasar el ratón, el icono crece un poco y
  sale su nombre.
- **Papelera**, al final tras una raya, con un número si tiene algo. Un clic la abre en Archivos; **soltar archivos encima los manda
  a la Papelera**. Soltar archivos sobre un lanzador los abre con esa aplicación, si sabe abrirlos («Abrir con Notas»).
- **Añadir lanzadores desde el menú de SOMA**: en el panel de SOMA (tecla Windows, o empezar a escribir en el escritorio), una
  aplicación de la lista («Todas las aplicaciones», una categoría o lo buscado) **se arrastra hacia un lado y se suelta en el
  dock**, en el sitio que se quiera. Como mucho 12.
- **Cambiar de sitio o quitar**: un lanzador arrastrado dentro del dock cambia de sitio; soltado fuera, se quita («Quitar del
  dock»).
- **Su menú** (clic derecho): Abrir, Nueva ventana (si ya está abierta y admite varias), Quitar del dock; en la Papelera, Abrir la
  Papelera y Vaciar la Papelera (pregunta antes); en el hueco, Añadir aplicaciones... Y siempre cómo se muestra:
  - **Siempre visible**;
  - **Ocultar si una ventana lo tapa** (lo de siempre): en el escritorio se ve, y se esconde cuando una ventana ocupa su sitio;
  - **Ocultar automáticamente**: escondido hasta que se acerca el ratón.
  Escondido deja una rayita en el borde; acercar el ratón al borde (o pasar por encima de su sitio, o arrastrar algo hacia él) lo
  saca, y se vuelve a esconder un poco después de irse.
- Se guarda en `/etc/escritorio.conf` («DOCK WEB FILES TERM», «DOCKMODO 1»).

**Poco gasto**: se dibuja con el fotograma de siempre (unos rectángulos y los iconos ya rasterizados de la barra, ahora también a 32
y 36 px); el ratón solo repinta cuando cambia lo resaltado; mira si una ventana lo tapa unas 8 veces por segundo como mucho, y salir
o esconderse dura 140 ms (sin animación si «movimiento» está apagado).

También: lo que se arrastra se ve aunque no haya ninguna ventana abierta (antes, sin ventanas, no salía la tarjeta).

## Cómo está hecho

- `src/ui/dock_geom.h`: dónde va, qué hay bajo el ratón, dónde cae lo soltado, añadir y quitar, y cuándo se ve (puro;
  `tests/test_dock_772.c`).
- `src/ui/gui_dock.c` (incluido en `gui.c`): el dibujo, el ratón, el menú, la pregunta de vaciar y lo arrastrado.
- `gui_arrastre.c`: `ARR_APP` (un lanzador; los datos son su índice en el catálogo), y los destinos `ARR_DEST_DOCK` y
  `ARR_DEST_QUITAR`. El dock se mira antes que las ventanas.
- `gui_panel.c`: una fila de aplicación de la lista se puede arrastrar (hacia un lado; arriba y abajo sigue desplazando la lista);
  el panel se cierra y el arrastre sigue en el escritorio.

## Pruebas

- `tests/test_dock_772.c` y `tests/test_dock_772.py` (en `make test`).
- `tests/prueba_dock_772.py` (a mano, QEMU con el pendrive de SOMA): el nombre al pasar el ratón, la Calculadora arrastrada desde
  el panel de SOMA al dock, Terminal arrastrado fuera, un archivo soltado en la Papelera (se mira en el pendrive) y «Ocultar
  automáticamente» (se esconde y sale por el borde; se mira `/etc/escritorio.conf`).
