# Parche 697 — Juegoteca (2): la ventana

<!-- SOMA_697_JUEGOTECA_VENTANA -->

La aplicación **Consolas** ya no abre en una lista de archivos: abre en la **Juegoteca**, con los datos del parche 696.

## La pantalla principal

- **A la izquierda**, las vistas: *Todos los juegos*, *Favoritos*, *Jugados hace poco* (por fecha) y cada una de las siete
  consolas, con su color y «cuántos tienes / cuántos hay».
- **Arriba**, el buscador (título, estudio o género; sin importar acentos ni mayúsculas), *Solo los que tengo*, *Género* (va
  pasando por los de la enciclopedia), *Orden* (título, año, tu nota, última partida, tiempo jugado) y *Abrir archivo…*, que
  enseña la ruta y el botón Jugar de antes.
- **En medio**, las carátulas: el color de la consola, su nombre en el lomo, el título y el año. Las de juegos que no tienes
  salen atenuadas; las que tienes llevan el botón *Jugar*; debajo, tu nota (★ 8/10) o el estado, y una estrella si es favorito.
  Las de verdad (imágenes) llegan en el parche 698.
- Con una consola elegida, arriba sale su ficha resumida y el botón *Ficha de la consola*.
- Las ROM que no están en la enciclopedia salen igual, con el nombre del archivo limpio de etiquetas («(USA) [!]»), y también
  las que abriste por su ruta desde otra carpeta (las recientes).
- Al parar un juego, la ventana vuelve a la Juegoteca.

## La ficha de un juego

Carátula grande, título, consola, año, estudio y editora, género, jugadores y otros nombres; *Jugar* (si lo tienes), *Favorito*,
*Estado* (pendiente, jugando, terminado, 100 %, abandonado), **tu nota** del 1 al 10 (o sin nota), el tiempo jugado y la fecha de
la última partida; la sinopsis y la curiosidad; y debajo de la carátula **tus notas**, un campo de varias líneas que se guarda al
salir del campo o de la ficha. Todo va a `/etc/juegoteca.txt` en cuanto cambia. *Esc* vuelve.

## La ficha de una consola

Su historia, fabricante y año, procesador, sonido, imagen y ventas, la curiosidad y cuántos de sus juegos tienes.

## Cómo está hecho

- `src/apps/md_juegoteca.inc`, incluido por `md_app.c` (comparte sus piezas de dibujo y de pulsación). Es interfaz: se dibuja en
  el escritorio como el resto de la ventana; lo de fuera (ROM, carátulas) se sigue leyendo en el proceso de ring 3 de cada partida.
- La lista se rehace solo al cambiar un filtro, la vista o la biblioteca (inserción ordenada; cientos de juegos, nada en cada
  cuadro). La biblioteca pasa de 64 a 512 ROM; cada una guarda su consola y su ficha al encontrarla.
- Los colores de Game Gear, NES y Neo Geo cambian (turquesa, gris y oro) para que las siete se distingan en las carátulas.

## Pruebas

- `test_mdapp_372` (83): la Juegoteca sin ROM enseña la enciclopedia, *Abrir archivo*, jugados hace poco con una ROM de fuera de
  la enciclopedia, su ficha con Jugar, nota y favorito guardados, tus notas escritas con el teclado, la vista de favoritos, la
  ficha de la Mega Drive, *Solo los que tengo* y el buscador. Deja capturas con `build/tests/test_mdapp_372 <carpeta>`.
- `tests/prueba_consolas_577.py` en QEMU (64/64): las siete consolas siguen jugándose en su proceso de ring 3.
