# Parche 714 — La Juegoteca, completa (y las carátulas que se encuentran)

<!-- SOMA_714_JUEGOTECA_COMPLETA -->

Hasta ahora la Juegoteca tenía unas pocas fichas escritas a mano en cada consola: 31 de la Mega Drive, 23 de la Neo Geo...
Ahora tiene **todos los juegos que salieron** para cada sistema, **12 581** en total. Además, el buscador de carátulas encuentra
casi todas.

## De dónde sale el catálogo

`tools/juegoteca_catalogo.py` lo saca de las bases públicas de libretro:

- **libretro-database:**
  - las listas de No-Intro, con los juegos y su CRC;
  - los metadatos de cada CRC: año, desarrolladora, editora, género y jugadores;
  - la lista de MAME de la Neo Geo.
- **libretro-thumbnails:** los nombres exactos de las carátulas que hay (`Named_Boxarts`).

Qué entra y qué no:

- **Fuera:** los prototipos, betas, demos, piratas, juegos sin licencia, homebrew y hacks. También lo que solo salió en Taiwán,
  China o Rusia, que casi siempre es sin licencia.
- **Reediciones** (Consola Virtual, recopilatorios...): el juego cuenta, pero su carátula es la última opción.
- **Regiones:** las versiones con el mismo título son un solo juego. Su carátula es la de la mejor región que tenga una: World,
  USA y Europa, USA, Europa, Japón...
- **Neo Geo:** el título va en inglés y el japonés queda como «otro nombre» (Fatal Fury / Garou Densetsu).

El resultado queda en `src/apps/juegoteca/catalogo/<consola>.tsv`, que se guarda en el repositorio. La herramienta necesita red,
así que se ejecuta a mano para ponerlo al día; la compilación no la usa. `tools/juegoteca_gen.py` pone encima las fichas escritas
a mano:

- una ficha que es el mismo juego (por título, otros nombres o carátula) se queda con lo suyo y toma del catálogo lo que le falte;
- la carátula, siempre la del catálogo, que está comprobada.

| Consola | Juegos | | Consola | Juegos |
|---|---:|---|---|---:|
| Mega Drive | 1176 | | Game Boy | 1313 |
| Master System | 380 | | Game Boy Color | 1136 |
| Game Gear | 402 | | Game Boy Advance | 2037 |
| NES | 1701 | | Atari 2600 | 569 |
| Super Nintendo | 2179 | | Atari 7800 | 60 |
| Neo Geo | 150 | | Atari Lynx | 76 |
| 32X | 35 | | WonderSwan / Color | 112 / 93 |
| SG-1000 | 65 | | Neo Geo Pocket / Color | 9 / 83 |
| ColecoVision | 140 | | MSX | 560 |
| PC Engine | 349 | | | |

Cada consola tiene carátula para más del 80 % de sus juegos; casi todas, para más del 90 %. Las 400 fichas escritas a mano siguen
ahí, con su sinopsis y su curiosidad. Los juegos sin ficha escrita lo dicen en su ficha («todavía sin reseña»).

## Las carátulas

Por qué fallaba el buscador:

- Casi ningún juego tenía apuntado el nombre de su carátula. Se probaba a adivinarlo con el título y unas cuantas regiones, y
  con nombres como «Sonic The Hedgehog (Japan, Europe, Korea)» o los de MAME («Art of Fighting _ Ryuuko no Ken
  (NGM-044)(NGH-044)») no acertaba.
- Cinco de los nombres escritos a mano estaban mal.
- Una carátula de la Neo Geo descargada no se reconocía como de su juego.

Qué cambia:

- Cada juego del catálogo lleva el nombre exacto de su carátula, sacado de la lista del propio libretro-thumbnails.
- Una carátula se reconoce primero por ese nombre exacto (`jt_busca_caratula`) y después por el título.
- **Descargar carátulas** (en una vista) baja primero las de los juegos que tienes y después las demás.
- `megadrive caratulas descarga` baja las de tus juegos y las de las fichas escritas. Con `todo`, también las de todo el
  catálogo.
- Caben 8192 carátulas en el índice (antes, 1024) y 2048 descargas en la cola (antes, 512).

## La ventana

- Caben todos los juegos del catálogo: hasta 16 384 fichas, con índices de 16 bits.
- La ficha de un juego del catálogo muestra solo los datos que tiene.

## Pruebas

- **`test_juegoteca_696` (13 051):**
  - cada consola tiene al menos el número de juegos de su catálogo real y carátula para el 80 % o más;
  - las fichas escritas siguen completas;
  - Streets of Rage 2 y Shinobi III, que no tenían ficha, ya están;
  - Garou se reconoce con su carátula de MAME.
- **`test_mdapp_372`:** el buscador, las órdenes y las descargas, con el catálogo entero.
