# El navegador, más fluido: plan y medidas

<!-- SOMA_1297_RITMO -->

Pedido por el autor el 29 de diciembre de 2026: que el navegador se acerque a la fluidez de uno convencional **en cualquier página**, con los pasos ordenados por lo que mejoran frente a lo que cuestan. El estado general del
navegador sigue en [NAVEGADOR_SIGUE.md](NAVEGADOR_SIGUE.md).

## Cómo se mide

- `python3 tools/banco_web/fluidez.py`: veintitrés páginas hechas para esto (animaciones de CSS, cambios del documento, dibujos SVG, lienzos, fotos que van llegando, un periódico, una página larga). Con `--guarda` y `--compara`, antes y después.
- `python3 tools/banco_web/fluidez.py webs`: lo mismo con las webs que se hayan grabado con `velocidad.py graba`: lo que cuesta cada movimiento del ratón y cada tira al desplazarse. Las grabaciones no van en el repositorio.
- `BANCO_RATON=200 BANCO_VENTANA=2 build/banco_ent/motor URL`: los movimientos caros, uno a uno, y en qué se van (el script, los estilos, pintar).
- `BANCO_TECLAS=1 build/banco_ent/motor URL -e "document.querySelector('input').focus()" -k "hola"`: lo que cuesta cada letra.
- `BANCO_SCROLL=1800 build/banco_ent/motor URL`: se desplaza en tiempo real a esos puntos por segundo y cuenta los cuadros que llegan a tiempo; con `BANCO_SCROLL_MIRA=1`, además, que lo que se ve sea lo mismo que pintado entero.
- `python3 tools/banco_web/parones.py URL`: de qué es cada parón mientras carga una web.
- En SOMA, `navegador fluidez`: la primera vez empieza a medir; la segunda da el informe de lo que se haya usado entre medias.

## Lo que se ha encontrado en las webs de verdad

Quince webs grabadas, ventana de 1900 x 940, el 29 de diciembre. Lo que frena:

1. **Mover el ratón.** En Wikipedia, IKEA, Filmaffinity, Correos o El Corte Inglés, cada movimiento podía rehacer miles de estilos: de 13 a 270 ms. Y cada letra escrita en un campo, los de la página entera: de 27 a 134 ms.
2. **El ritmo de los cuadros**, y que mientras llegaban las fotos todo iba a cuatro cuadros por segundo.
3. **Mover muchos píxeles**: lienzos, sombras, desenfoques y degradados se calculan punto a punto.
4. **Los parones mientras carga**: tramos de script y de estilos de 100 ms a más de un segundo.
5. **Desplazarse.** Al principio de este documento ponía que iba bien, por lo que cuesta pintar cada tira. Era mirar lo que no era: en las 14 webs que se desplazan, las cabeceras fijas obligaban a pintar la vista entera en cada cuadro (1305).
6. **JavaScript** en las webs que son programas (YouTube).

## Los pasos

| Paso | Estado |
|---|---|
| Medidor de fluidez y ritmo de los cuadros | hecho: [1297](PARCHE_1297_RITMO.md) |
| Al mover el ratón, pulsar y escribir, solo los estilos que pueden cambiar | hecho: [1298](PARCHE_1298_RATON.md) |
| Imágenes: no volver a buscar la misma en cada `drawImage`; proporción del `<canvas>` | hecho: [1299](PARCHE_1299_IMAGENES.md) |
| Rellenar, mezclar, escalar y desenfocar sin divisiones por punto | hecho: [1300](PARCHE_1300_PIXELES.md) |
| Al pintar la página, de un lienzo solo lo que cambia | hecho: [1301](PARCHE_1301_LIENZO.md) |
| Parones mientras carga: pintar entre tareas, fotos y hojas de estilo | hecho: [1302](PARCHE_1302_PARONES.md); lo que queda es JavaScript de más de un segundo seguido |
| Desplazarse: movimiento continuo en todas las ventanas | hecho: [1304](PARCHE_1304_RUEDA.md); la velocidad y la inercia del trackpad, por afinar en el T480s |
| Desplazarse por las webs sin repintar la vista | hecho: [1305](PARCHE_1305_SCROLL.md) |
| De un SVG y de lo que lleva `filter`, solo lo que cambia | hecho: [1306](PARCHE_1306_FIGURAS.md) |
| Fondos desenfocados (`backdrop-filter`), solo hasta donde llega el cambio | hecho: [1307](PARCHE_1307_CRISTAL.md) |
| Lo que se anima con `transform` y `opacity`, guardado pintado | hecho: [1308](PARCHE_1308_GUARDADO.md) |
| Volcar la imagen a la pantalla sin cortes (esperar al barrido) | hace falta el T480s |
| SSE2 y AVX2 para mover píxeles en el proceso del navegador | |
| Repartir entre núcleos lo grande | |
| JavaScript: índices de listas y bucles de cuentas | |
| JavaScript compilado a instrucciones | largo |

## Dónde se está, del 1296 al 1300

Cuadros por segundo en el banco (60 es el tope):

| Página | 1296 | 1300 |
|---|---|---|
| Animación de CSS sobre un bloque grande | 37 | 60 |
| 200 círculos de un SVG que cambian | 35 | 60 |
| Diálogo sobre un fondo desenfocado | 17 | 49 |
| Barras con sombra en un lienzo | 32 | 60 |
| 1500 partículas en un lienzo | 45 | 58 |
| 400 dibujos girados en un lienzo | 26 | 34 |
| Foto incrustada, veinte trozos por cuadro | 14 | 55 |
| Lienzo de 1400 x 1400 con dos imágenes girando | 12 | 19 |
| Contador mientras llegan 40 fotos | 4 | 31 |
| Cada punto de una imagen calculado en JavaScript | 11 | 12 |

Lo que sigue por debajo de 60 necesita SSE2 o AVX2 (los dibujos girados) o un JavaScript más rápido (la última).
