# Parche 696 — Juegoteca (1): la enciclopedia y tu colección

<!-- SOMA_696_JUEGOTECA -->

Primera pieza de la **Juegoteca**: los datos. La interfaz llega en el 697 y el grueso de las fichas en el 699 y el 700.

## La enciclopedia (`src/apps/juegoteca/<consola>.txt`)

- Una **ficha por consola** (fabricante, año, CPU, sonido, imagen, ventas, un color propio, un resumen de su historia y una
  curiosidad) y una **por juego** (año, desarrolladora, editora, género, jugadores, otros nombres, sinopsis y una curiosidad).
  Están aunque no tengas la ROM: es la parte de enciclopedia.
- Se escriben en texto llano, fácil de revisar y de ampliar (formato en `tools/juegoteca_gen.py`), y se compilan en
  `src/apps/juegoteca_datos.h` con escapes octales (la CI del Mac no admite UTF-8 en las cadenas). La prueba comprueba que el
  `.h` está al día (`python3 tools/juegoteca_gen.py --comprobar`) y que ninguna ficha está a medias ni repetida.
- Las sinopsis están escritas para SOMA (no copiadas de ningún sitio). En este parche van las siete consolas y un juego o tres
  de cada una para probar.

## Reconocer tus ROM (`src/apps/juegoteca.[ch]`)

- Por el nombre del archivo o el título de su cabecera, **normalizado**: minúsculas, sin acentos, sin las etiquetas entre
  paréntesis o corchetes de No-Intro y GoodTools («(USA, Europe)», «[!]»), sin «The» al principio ni «, The» al final, «&» = «y» y
  II-V en cifras. Así «Sonic The Hedgehog (USA, Europe).md» es «Sonic the Hedgehog», «Bare Knuckle II (Japan).md» es *Streets of
  Rage 2* y `mslug.zip` es *Metal Slug* (los otros nombres de cada juego incluyen los de MAME).

## Tu colección (`/etc/juegoteca.txt`)

- Por juego: **favorito**, **nota** de 0 a 10, **estado** (pendiente, jugando, terminado, completado al 100 %, abandonado),
  **minutos jugados**, la **última partida** y **tus notas**. Vale también para juegos que no están en la enciclopedia.
- Al empezar una partida se reconoce el juego, se apunta la fecha y pasa a «jugando»; el hilo de la consola cuenta el tiempo
  jugado (en pausa no cuenta) y lo guarda como mucho una vez por minuto, y al parar.
- El archivo lo escribe SOMA; al leerlo se comprueba todo como en cualquier configuración (cabecera, tamaños, números fuera de
  rango, caracteres de control); como mucho 600 juegos y 600 letras de notas por juego.
- `megadrive ficha [juego]`: la ficha del juego que se juega (o del que se diga) y cómo va en tu colección.

## Dónde corre cada cosa

Las ROM, las carátulas (698) y los `.zip` llegan de fuera y se leen en ring 3. La enciclopedia son datos de SOMA compilados con
él y la colección es un archivo de configuración de SOMA: se leen en el escritorio, como el resto de configuraciones
(`/etc/mandos.conf`, `/etc/megadrive.conf`...), con todos sus límites comprobados.

## Comprobado

- `tests/test_juegoteca_696.c` (44): fichas completas y sin repetir, nombres de las consolas de `emu_sis`, normalizar (No-Intro,
  «, The», acentos, romanos, apóstrofos), reconocer Sonic sin confundirlo con Sonic 2 ni con otra consola, Metal Slug por
  `mslug.zip`, Bare Knuckle II, claves largas, la colección de ida y vuelta (notas con saltos de línea, tabuladores y barras),
  archivos rotos saneados y el límite de 600.
- `make consolas-check` en QEMU: 64 de 64 (nuevo: al jugar, el juego queda «Jugando» en tu colección; la ficha de Metal Slug).
- Núcleo x86_64 y AArch64 con `-Werror`; `test_mdapp_372` sin cambios.

## Archivos

`src/apps/juegoteca.[ch]`, `src/apps/juegoteca_datos.h` (generado), `src/apps/juegoteca/*.txt`, `tools/juegoteca_gen.py`,
`src/apps/md_app.c`, `tests/test_juegoteca_696.c`, `tests/prueba_consolas_577.py`, `Makefile`. Necesita `make`.
