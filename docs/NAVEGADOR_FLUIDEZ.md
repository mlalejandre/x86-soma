# El navegador, más fluido: plan y medidas

<!-- SOMA_1297_RITMO -->

Pedido por el autor el 29 de diciembre de 2026: que el navegador se acerque a la fluidez de uno convencional **en cualquier página**, con los pasos ordenados por lo que mejoran frente a lo que cuestan. El estado general del
navegador sigue en [NAVEGADOR_SIGUE.md](NAVEGADOR_SIGUE.md).

## Cómo se mide

- `python3 tools/banco_web/fluidez.py`: veintiuna páginas hechas para esto (animaciones de CSS, cambios del documento, dibujos SVG, lienzos, fotos que van llegando, un periódico, una página larga). Con `--guarda` y `--compara`, antes y después.
- `python3 tools/banco_web/fluidez.py webs`: lo mismo con las webs que se hayan grabado con `velocidad.py graba`: lo que cuesta cada movimiento del ratón y cada tira al desplazarse. Las grabaciones no van en el repositorio.
- `BANCO_RATON=200 BANCO_VENTANA=2 build/banco_ent/motor URL`: los movimientos caros, uno a uno, y en qué se van (el script, los estilos, pintar).
- `BANCO_TECLAS=1 build/banco_ent/motor URL -e "document.querySelector('input').focus()" -k "hola"`: lo que cuesta cada letra.
- En SOMA, `navegador fluidez`: la primera vez empieza a medir; la segunda da el informe de lo que se haya usado entre medias.

## Lo que se ha encontrado en las webs de verdad

Quince webs grabadas, ventana de 1900 x 940, el 29 de diciembre. Desplazarse va bien (de 1 a 3 ms por tira en casi todas). Lo que frena:

1. **Mover el ratón.** En Wikipedia, IKEA, Filmaffinity, Correos o El Corte Inglés, cada movimiento podía rehacer miles de estilos: de 13 a 270 ms. Y cada letra escrita en un campo, los de la página entera: de 27 a 134 ms.
2. **El ritmo de los cuadros**, y que mientras llegaban las fotos todo iba a cuatro cuadros por segundo.
3. **Mover muchos píxeles**: lienzos, sombras, desenfoques y degradados se calculan punto a punto.
4. **Los parones mientras carga**: tramos de script y de estilos de 100 ms a más de un segundo.
5. **JavaScript** en las webs que son programas (YouTube).

## Los pasos

| Paso | Estado |
|---|---|
| Medidor de fluidez y ritmo de los cuadros | hecho: [1297](PARCHE_1297_RITMO.md) |
| Al mover el ratón, pulsar y escribir, solo los estilos que pueden cambiar | hecho: [1298](PARCHE_1298_RATON.md) |
| Imágenes: no volver a buscar la misma en cada `drawImage`; proporción del `<canvas>` | hecho: [1299](PARCHE_1299_IMAGENES.md) |
| Rellenar, mezclar, escalar y desenfocar sin divisiones por punto | siguiente |
| Al pintar la página, de un lienzo solo lo que cambia | |
| Filtros y sombras de CSS: guardar lo que no cambia | |
| SSE2 y AVX2 para mover píxeles en el proceso del navegador | |
| Repartir entre núcleos lo grande | |
| Parones mientras carga: trocear estilos y primeros scripts | |
| JavaScript: índices de listas y bucles de cuentas | |
| Capas guardadas para lo que se anima con `transform` y `opacity` | largo |
| JavaScript compilado a instrucciones | largo |
