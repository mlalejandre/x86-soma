# Parche 818: seleccionar y copiar texto en el navegador

Marca: `SOMA_818_SELECCION`. Es el primer punto del plan del navegador: lo primero que echa en falta quien viene de Chrome o Safari.

## Lo que cambia

| Cómo | Qué hace |
|---|---|
| **Arrastrar** sobre el texto de la página | lo selecciona, con el fondo azul claro de Chrome. Pasado el borde de arriba o de abajo, la página se desplaza sola |
| **Doble clic** | la palabra (con tildes y eñes); arrastrando después, se alarga por palabras |
| **Triple clic** | el párrafo entero, aunque tenga negritas o enlaces; arrastrando después, por párrafos |
| **Mayús + clic** | alarga la selección hasta ahí |
| **Ctrl+A** | toda la página |
| **Ctrl+C** | copia lo seleccionado al portapapeles («Texto copiado») |
| **Botón derecho** con algo seleccionado | «Copiar» y «Buscar "…" en la web», que abre la búsqueda en una pestaña nueva |
| **Un clic** en otro sitio | quita la selección |

Lo copiado lleva saltos de línea entre líneas y una línea en blanco entre párrafos separados. Entre celdas de una tabla va un
tabulador, para que se pegue bien en la Hoja de cálculo. Los textos generados por CSS (`::before`, `::after`) no se copian,
igual que en Chrome.

En un campo de texto de la página, en la barra de direcciones y en la búsqueda (Ctrl+F), Ctrl+A y Ctrl+C siguen siendo suyos.
Pulsar dentro de un campo de formulario no empieza una selección de la página.

## Cómo

- **El motor** (`web_layout.c`, `wl_sel`): cada extremo es un texto del documento y una posición dentro de él (en el texto ya
  normalizado por la maquetación, el mismo que apuntan los fragmentos de cada línea). El orden es el del recorrido de la
  maquetación, el de pintado y lectura, así que lo seleccionado es justo lo que se ve entre los dos extremos. Los textos del medio
  llevan una marca (`WNF_SEL`) y, al pintar, cada fragmento marcado pone su fondo antes que las letras. Un cambio sube `sel_gen`,
  que entra en `wl_inner_gen`: así repintan el motor aislado y el del núcleo. La selección sigue en su sitio si la página se
  vuelve a maquetar (al cambiar el tamaño de la ventana, por ejemplo).
- **El canal** (`web_r3_abi.h`, `websvc.c`): dos órdenes nuevas, `W3C_SEL` y `W3C_SEL_TEXT`, y `sel_on` en el estado publicado.
- **El escritorio** (`gui.c`): Ctrl+C, Ctrl+X y Ctrl+V los recoge el portapapeles del escritorio antes que la aplicación. Para el
  navegador decía «Copiar texto de una página todavía no está disponible»; ahora se los pasa (`browser_clip_op`). Copiar da la
  dirección si se está editando la barra y, si no, lo seleccionado en la página. Pegar sigue igual: escribe el texto en el campo
  que tenga el foco.
- **La interfaz** (`browser.c`): pulsar en la página manda el clic de siempre (los scripts lo reciben igual) y pone el ancla. El
  arrastre empieza pasados 4 px y se agrupa como el movimiento del ratón: el trabajador aplica solo la última posición.

## Pruebas

- `tests/test_web_sel_818.c` (en `make test`, 23 comprobaciones). Prueba el motor de verdad en el anfitrión:
  - palabra con tilde, palabra en negrita y párrafo;
  - arrastre entre dos párrafos, en los dos sentidos;
  - dos `div` seguidos y dos celdas de tabla;
  - más allá del final de la línea, y Ctrl+A sin el valor de un campo;
  - el fondo azul solo donde hay selección, y que borrarla pide repintar.
- `tests/test_seleccion_818.py` (28 comprobaciones): lo que une la interfaz, el canal y el motor.
- `navegador seleccion` en QEMU, con el motor aislado: abre una página, hace doble clic, arrastra, selecciona todo, borra y copia
  con Ctrl+C (por el mismo camino que llega del escritorio), y mira cada vez lo que llega al portapapeles. Da «BIEN: 5 de 5». Deja seleccionado un trozo, para verlo.

## Lo siguiente

El segundo paso de este punto del plan es mover el cursor con el ratón y seleccionar dentro de los campos de texto de la página.
Hoy esos campos solo se editan con el teclado.
