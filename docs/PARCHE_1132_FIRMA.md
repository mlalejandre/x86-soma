# SOMA_1132_FIRMA - repintar solo lo que cambia

Pasar el ratón por un enlace, un reloj, un carrusel, el cursor de un campo: cualquier cambio repintaba la página entera a la vista. Solo los GIF y los marcos se repintaban en su sitio (1113).

## Cómo funciona

Antes de pintar, la página se recorre sin pintar nada: cada cosa que se pintaría se apunta en los cuadros de 64 x 32 puntos que toca, con un número que resume qué es y dónde va (el color, las letras, la imagen, el
degradado...). Ese recorrido cuesta entre 0,3 y 2,5 ms. Se compara con el de la vez anterior y solo se pintan los cuadros cuyo número ha cambiado.

No hay que saber qué ha cambiado ni por qué: vale para los estilos, el JavaScript, las animaciones, el texto que se escribe y lo que se haya movido de sitio. Si nada de lo que se ve cambia, no se pinta nada.

- Los elementos fijos y pegajosos, que van en otra capa, tienen sus propios números.
- Un `backdrop-filter` mira lo que tiene alrededor: si se toca algo de eso, se pinta entero con ello.
- Al desplazarse se pinta como hasta ahora (la tira nueva). Los números se rehacen cuando se para.

## Medidas

Diez webs grabadas, ventana de 1900 x 940, cambiando el fondo de un enlace o un botón 25 veces por segundo. Milisegundos de procesador por cambio, de media:

| Web | Antes | Ahora |
|---|---|---|
| idealo.es | 21,3 | 2,5 |
| elmundo.es | 14,4 | 2,4 |
| marca.com | 11,5 | 2,2 |
| rtve.es | 6,7 | 2,5 |
| aemet.es | 9,7 | 1,5 |
| bbc.com | 5,4 | 1,2 |
| coinmarketcap.com | 25,5 | 9,1 |
| elcorteingles.es | 21,3 | 6,8 |

## Fallos que ha destapado

Pintando a trozos se veía que algunas cosas que se salen de su caja se dejaban sin pintar si la caja quedaba justo fuera: la viñeta de una lista, un `border-image` con `border-image-outset`, una cursiva o una sombra de texto. También
les pasaba al desplazarse. Y el borde de un desenfoque grande salía un tono distinto según por dónde se partiera.

## Pruebas

Bloque 1132 de `tests/test_motor_web_959.py`: tras cada cambio, la ventana tiene que ser igual, punto por punto, que pintándola entera (`BANCO_VENTANA=3`). Además se ha pasado así por todas las páginas de `tests/web` y por once webs
de verdad. `BANCO_FIRMA=0` vuelve a pintarlo todo, para comparar. En QEMU, con ratón, rueda y teclado, bien. **Falta verlo en el T480s.**

Se ha tocado un archivo protegido: `src/user/websvc.c` (la función `publish`, que decide qué se pinta).
