# Parche 740: todas las ROM de cada carpeta, la carpeta de ROM en Archivos y los gráficos del Atari 7800

Marcadores: `SOMA_740_TODAS_LAS_ROM`, `SOMA_740_ARCHIVOS_ROMS`, `SOMA_740_A7800_MARIA`, `SOMA_740_A7800_DLI` y
`SOMA_740_A7800_HBLANK`.

## El fallo: unas 48 ROM por consola

Al buscar ROM en Mi unidad o en un pendrive, Consolas pedía a la unidad las **96 primeras entradas** de cada carpeta (128 en
los pendrives FAT) y no miraba el resto. Con la carátula al lado de cada ROM (`juego.sfc` y `juego.png`), eso deja unas 48 ROM
por consola. Con ocho consolas salen unas 390 en total, que es lo que se veía.

Ahora `lib_lista_unid` pregunta primero cuántas entradas tiene la carpeta y luego las lee todas, hasta 20.000 por carpeta
(`LIB_DIR_MAX`, unos 15 MB de memoria temporal en exFAT, que se liberan al acabar). Los pendrives FAT hacen lo mismo. Siguen
valiendo los límites de la biblioteca: 8.192 ROM y 16.384 carátulas.

El elegidor de «Buscar en el disco» (738) también leía solo 400 entradas por carpeta. Ahora lee la carpeta entera y muestra
hasta 4.000 archivos.

## Archivos no entraba en la carpeta de ROM

Desde el parche 732, la carpeta de ROM es `/modelos/roms`, en la unidad MODELOS, pero Archivos solo dejaba entrar en Mi unidad
(`/usuario`) y en los USB. «Abrir la carpeta» desde Consolas te llevaba a Mi unidad.

Archivos ahora entra en `/modelos/roms` y en sus subcarpetas: puedes copiar, mover, renombrar y borrar ROM y BIOS. La barra
lateral tiene una sección «CONSOLAS» con «ROM y BIOS». Del resto de MODELOS (los modelos de IA) sigue sin poder verse ni
cambiarse nada, y `..` tampoco sirve para salir de la carpeta.

Archivos muestra ahora hasta 2.048 elementos por carpeta (antes 256) y los ordena por mezcla, porque la ordenación por
inserción movía millones de filas con miles de archivos. La lista de cada ventana crece según hace falta (256, 512...): una
ventana con una carpeta pequeña sigue ocupando lo mismo que antes.

## Atari 7800: gráficos rotos en casi todos los juegos

Probado con 95 juegos y demos libres del Atari 7800 (homebrew de AtariAge que trae js7800, solo en local: no se suben). Había
tres fallos en MARIA:

- **Las DLI llegaban una zona tarde.** El bit de DLI de una entrada de la DLL avisa al acabar la zona *anterior*, para que el
  juego prepare la suya: CHARBASE, colores, CTRL. SOMA la lanzaba al acabar la propia zona. Los textos salían con las letras
  de la zona de antes y medio borradas (*Pac-Man Collection*, el título de *7800basic*).
- **320B y 320D estaban cambiados, y 160B salía el doble de ancho.** Ahora MARIA llena una línea de 160 celdas de 5 bits
  (paleta y color), como la de verdad. Cada celda son dos puntos de 320, y el modo de lectura de CTRL decide qué color sale en
  cada punto al enseñar la línea. Los juegos en 320 (*Scramble*, *Galaxian*, *Crazy Brix*, *Flappy Bird*) salían con letras
  dobles y rayas.
- **La CPU no corría al principio de la línea.** MARIA empieza su DMA 28 relojes después de empezar la línea. Lo que el juego
  escribe justo tras un WSYNC ya vale para esa línea, y antes llegaba una línea tarde.

Además, como en la consola:

- MARIA enseña cada línea en la siguiente (prepara una mientras enseña la otra), con los colores de cuando se ve;
- la DMA de una línea tiene un tope de 430 relojes, comprobado antes de cada lectura;
- un hueco de la DMA (holey DMA) no avanza la posición;
- la primera línea del cuadro repite la de la primera zona;
- el bit 7 de CTRL quita el color.

La referencia para todo esto es el MARIA de js7800/ProSystem.

## Pruebas

- `test_a78_708` (+4, 3 cambiadas):
  - la DLI de una zona salta al empezar la zona, también la de una zona que no llega a acabar en el cuadro;
  - 320D frente a 320B;
  - 160B con 4 puntos por byte;
  - la primera zona sale en las filas 1 a 9.
- QEMU con C-BIOS: dos ROM de MSX (una MegaROM Konami de 128 KB y una de 16 KB) y *Scramble* del 7800. Las tres se juegan, se
  guardan y se cargan.

- `test_mdapp_372` (+2):
  - las 300 carátulas de una carpeta se encuentran todas;
  - el `unid_listar` de las pruebas cuenta todas las entradas aunque no quepan, como `exfat_readdir`.
- `test_acceso_363` (+2):
  - Archivos entra en `/modelos/roms` y en sus subcarpetas;
  - Archivos no entra en `/modelos`, ni en `/modelos/romsx`, ni en `/modelos/roms/../x`.
