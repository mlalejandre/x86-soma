# Parche 746: en Consolas nada se pisa, en ningún tamaño de ventana

Marcador: `SOMA_746_SIN_SOLAPES`. Primer parche de la hoja de ruta de la revisión de Consolas (puntos 1 a 5).

## Lo que se pisaba

| Dónde | Qué pasaba | Arreglo |
| --- | --- | --- |
| Ficha de una consola | «Imagen: libretro (CC BY 4.0)» empezaba 40 px a la izquierda de la imagen y caía encima de la descripción | El crédito va debajo de la imagen, centrado y con su ancho |
| Ficha de una consola | Un dato largo (Imagen de la Neo Geo) se cortaba | Cada fila crece si su dato ocupa más de una línea |
| Barra de filtros | En ventana estrecha, la X de «Abrir una ROM» tapaba «título» | El buscador se estrecha; si aun así no cabe, los filtros se quedan en su icono (con su nombre en el globo) |
| Ficha de un juego | «Buscar» y «Elegir imagen» se montaban con la carátula de 200 px | Si no caben, uno debajo del otro |
| Ficha de un juego | Los botones de acción se salían por la derecha | Bajan a la fila siguiente si no caben |
| Ficha de un juego | En ventana baja la descripción se cortaba a dos líneas y «Cómo se juega» y la curiosidad desaparecían | La columna de la derecha se desplaza con la rueda o con su barra: se ve todo |
| Ficha de un juego | En ventana baja, «Tus notas» sin su campo | La carátula se encoge para que quepa el campo |
| Lista de consolas | El nombre empezaba justo donde acaba el icono | 6 px de aire |
| Lista de consolas | En ventana baja solo cabían 4 consolas | Por debajo de 700 px de alto, los cuatro botones de abajo van en una fila de iconos (la descarga de carátulas, una raya) |
| Vista de una consola | El resumen pasaba por debajo de la imagen de la consola | El texto acaba antes de la imagen |
| Bienvenida | En ventana estrecha, «Crear un juego» quedaba cortado | El texto se parte en líneas y los botones bajan de fila |

Además, la zona de un botón es solo la parte que se ve (`hit` recorta con el recorte actual): un botón desplazado fuera de su
recuadro ya no se puede pulsar sin verse.

## La prueba que lo vigila

En las pruebas (`WEB_HOST_TEST`) se apunta cada texto (su ancho medido y la altura de su letra), cada botón y cada imagen, recortados a
lo que se ve. `test_mdapp_372` pinta la bienvenida, «Todos los juegos», la lista de una consola, la ficha de un juego y la ficha
de cada una de las 25 consolas en **800×600, 1100×760 y 1920×1080**, y falla si:

- dos cosas se cruzan sin que una esté dentro de la otra (un texto en su botón o un título en su carátula sí valen; la sombra de un
  texto, también);
- a un botón el recorte le quita un lado (no cabe).

Deja capturas `746_*` de 800 y 1920 px de ancho.

En SOMA `zona()` es una función vacía en línea: no cuesta nada.
