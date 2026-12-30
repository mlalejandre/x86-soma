# Parche 1328: las pestañas responden a lo que se hace en ellas

<!-- SOMA_1328_INTERACCION -->

Va encima del 1327. El plan está en [NAVEGADOR_JAVASCRIPT.md](NAVEGADOR_JAVASCRIPT.md).

## Cómo se ha buscado

Hasta ahora la interacción se probaba en el banco, sin ratón ni teclado de verdad. Hay tres pruebas nuevas en QEMU que mueven el ratón y pulsan teclas, con páginas que cuentan lo que les llega: si el clic cayó en su sitio, si lo escrito está en su campo, por dónde iba cada una. Una de ellas hace cosas **al azar** (abrir, cerrar, cambiar, clics, rueda, páginas ocupadas o lentas) y comprueba la pestaña después de cada paso. Con ellas han salido los fallos de abajo, todos de los que pasan «a veces».

## Qué se ha arreglado

- **La página creía estar en un sitio y la ventana enseñaba otro.** Si una página se desplazaba sola (un enlace a otra parte de la página, «volver arriba», un chat) mientras había cualquier orden por atender, y mover el ratón ya lo es, ese desplazamiento se daba por visto sin hacerle caso, y para siempre. Desde ahí, los clics en lo que está fijo arriba no iban a su sitio.
- **Al cambiar de pestaña, la nueva podía irse a la altura de la otra**, por lo mismo.
- **Ctrl+Tab llegaba a la página como un tabulador** (y Ctrl+W, Ctrl+T y los demás, como letras) si el escritorio iba cargado: se miraba si Control estaba pulsado al atender la tecla, no al pulsarla. Justo lo que pasa con una web pesada abierta.
- **Varios Ctrl+Tab seguidos se quedaban en uno**, y Ctrl+T seguido de Ctrl+W cerraba la que no era. Ahora se cuenta con lo que ya se ha pedido, y se va derecho a la última sin pintar las de en medio.
- **Un desplegable abierto seguía abierto al volver a su pestaña** y se tragaba el primer clic. Igual con el menú del botón derecho, el enlace anotado abajo y la rueda a medias: eran de la otra pestaña.
- Con una sola pestaña, Ctrl+Tab movía el foco de la página, que podía saltar. Ahora no hace nada, como en los demás.

## Lo que ya iba bien

Con la página sola y con otra pestaña que no para de trabajar: casillas y sus etiquetas, barra deslizante, texto editable, enviar con Intro, doble clic, seleccionar arrastrando, copiar y pegar, marcos, menús al pasar, ventanas de dentro de la página, avisos (también cambiando de pestaña con uno abierto), arrastrar y soltar, botones escalados, escribir deprisa en una página lenta, enlaces que abren pestaña, `window.open` y `close()`, atrás tras cambiar de pestaña.

## Lo que sigue siendo distinto

Una pestaña que se deja cargando y tarda más de segundo y medio se corta y **se vuelve a cargar al ir a ella**; en Chrome seguiría por detrás. Para eso hace falta que la carga no ocupe el proceso (el analizador de HTML que se para en cada script, punto 5 del guion).

## Pruebas

`python3 tests/prueba_interaccion_1328.py`, `prueba_interaccion_formas_1328.py` y `prueba_interaccion_azar_1328.py [semilla [pasos [x]]]`; las tres usan `tests/nav_qemu.py`. Seis tandas al azar, 440 pasos, sin fallos. En QEMU; en el T480s no se ha probado.

## Archivos protegidos

`src/user/websvc.c` (una línea: cerrar el desplegable de la pestaña que se deja). El autor dio permiso el 30 de diciembre de 2026.
