# Parche 963: girar, escalar y transparencias de verdad

<!-- SOMA_963_TRANSFORMA -->

Es la base de las animaciones: casi todas mueven, escalan, giran o cambian la transparencia de algo.

`web_transf.inc` lee la lista de transformaciones y la convierte en una matriz en punto fijo, porque el núcleo no usa coma flotante. Los giros en X e
Y se ven de frente (sin perspectiva). Si solo hay desplazamientos se sigue el camino barato de siempre.

`web_capas.inc` dibuja la caja aparte, sobre negro y sobre blanco: de la diferencia sale la transparencia de cada punto, así que vale para
texto, sombras y fotos sin tocar las funciones de dibujo. Después la coloca con la matriz. Solo se dibuja lo que acaba a la vista.
