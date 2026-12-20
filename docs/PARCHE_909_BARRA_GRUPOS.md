# Parche 909 — La barra junta las ventanas de la misma aplicación y enseña una vista previa

<!-- SOMA_909_BARRA_GRUPOS -->

Lo pidió el autor: que la barra apile las aplicaciones abiertas del mismo tipo (por ejemplo varias Terminales) y que, al poner el
ratón encima, se vea una vista previa de las ventanas cuando tenga sentido. Siempre con los criterios de siempre: rápido y con pocos
recursos.

## Qué cambia

- **Una ficha por aplicación.** Las ventanas de la misma aplicación (Terminales, Blocs de notas, Visores...) van juntas en una ficha
  con el nombre de la aplicación, un círculo con cuántas son y una raya por cada una (hasta cuatro). La ficha está donde estaba la
  primera que se abrió (el orden no se mueve al usarlas). Está activa si lo está alguna de las suyas, y apartada si lo están todas.
  Las pestañas de la Terminal (una pila de la misma columna, 477) también van juntas.
- **Clic en un grupo:** si ninguna de las suyas está delante, la última que lo estuvo; si una ya está delante, la siguiente (por
  orden de apertura), como en Windows.
- **Vista previa.** Con el ratón quieto 450 ms sobre una ficha sale, del lado del escritorio, una tarjeta por cada ventana de esa
  ficha (hasta 8; en un grupo, todas; una sola si no es un grupo y hay miniatura) con su miniatura y su nombre; la de delante, con
  borde, y las apartadas lo dicen. Un clic en una tarjeta la pone delante. Al salir el ratón (o al pulsar), se cierra y no vuelve a
  salir hasta que el ratón se vaya de esa ficha. Mientras está abierta, no sale la etiqueta de la ficha.
- **`escritorio agrupar on|off`** (una ficha por ventana, como antes) y **`escritorio vista previa on|off`**.
- **`escritorio ventanas`** dice las fichas de la barra (con sus grupos y dónde están) y el estado de la vista previa.

## Lo que cuesta

- Las miniaturas son de 220x138 como mucho (un punto por cada 2x2 de la pantalla, sin copiarla: `fb_rect_mini`), en 16 huecos que se
  reservan al usarlos (2 MB si se llenan todos) y se sueltan al cerrar sus ventanas.
- Se toma la de la ventana de delante como mucho cada 1,5 s, y solo si no hay nada encima (ni la etiqueta ni la propia vista
  previa); la de la ventana que se aparta, justo antes de apartarla; y las que faltan al abrir la vista previa, de la copia que el
  escritorio ya guarda del contenido de cada ventana (216) si es de su tamaño de ahora. Así salen también las tapadas.
- Nada se dibuja mientras no se abre; al cerrarse, un repintado. Todo va en la vuelta de la barra que ya existía (cada 100 ms).

## Comprobado

`tests/prueba_barra_909.py` en QEMU (9 comprobaciones): tres Terminales y una Calculadora dan dos fichas («Terminal x3» y
«Calculadora»); con el ratón quieto sobre la de las Terminales sale la vista previa con tres tarjetas, las tres con miniatura; un clic
pone una Terminal delante; otro, con el grupo delante, pasa a otra; al salir el ratón se cierra; con `escritorio agrupar off`, cuatro
fichas. La captura de la vista previa está en la conversación del parche.
