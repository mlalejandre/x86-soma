# Parche 730 — Sinopsis: la Juegoteca, completa

Marcador: `SOMA_730_SINOPSIS`

La Juegoteca tiene 13.018 juegos de 23 consolas, pero solo 449 tenían sinopsis (384 escritas a mano y 65 juegos libres). El resto
mostraba «Todavía sin reseña». Además, 111 de las sinopsis escritas eran de una sola frase corta, y la Mega-CD, la Neo Geo CD y la
Neo Geo no tenían ni año ni género en casi ningún juego. Este parche busca lo que falta, lo rellena y deja una herramienta y una
prueba para que no vuelva a faltar.

## Lo que había y lo que hay

| | Antes | Después |
|---|---:|---:|
| Juegos con sinopsis | 449 | 1.466 |
| Sinopsis incompletas (menos de 140 caracteres) | 174 | 0 |
| Juegos con franquicia o saga | 0 | 3.676 |
| Juegos sin ningún texto | 12.569 | 0 (llevan el resumen del catálogo) |
| Neo Geo sin año ni género | 127 | 0 |
| Fichas escritas sin año, desarrolladora o género | — | 0 (salvo el año de 41 de Neo Geo CD, ver abajo) |

Por consola, con `python3 tools/juegoteca_auditoria.py`.

## Qué se ha hecho

### 1. La auditoría: `tools/juegoteca_auditoria.py`

Lee lo mismo que `tools/juegoteca_gen.py` y cuenta, por consola: los juegos sin sinopsis escrita, los que la tienen incompleta
(menos de 140 caracteres o sin punto final) y los que no tienen año, desarrolladora, editora, género, jugadores, carátula,
franquicia o curiosidad.

- `--lista md`: los juegos de una consola que no tienen sinopsis, con su editora y su saga (para elegir cuáles escribir).
- `--incompletas`: las sinopsis escritas que se quedan cortas.
- `--comprobar`: sale 1 si hay alguna incompleta o si una consola baja del mínimo de sinopsis que tiene ahora (`MINIMO`). Lo usa
  `make test`: la cobertura solo puede subir.

### 2. Las sinopsis cortas, completas

Las 174 sinopsis de menos de 140 caracteres se han completado en su ficha (`src/apps/juegoteca/<consola>.txt`). Se ha mantenido la
frase original y se le ha añadido una segunda con un dato concreto: quién lo hizo, qué tiene de particular o cómo se juega.

### 3. Sinopsis nuevas: `src/apps/juegoteca/sinopsis/<consola>.txt`

Son 864 sinopsis nuevas de los juegos más conocidos de cada consola, escritas para SOMA: texto propio, no copiado de
ninguna web. El formato es el de siempre (`@ Título` y `campo: valor`), con dos reglas para que una errata no meta un juego
repetido:

- **Cada entrada tiene que casar con un juego del catálogo.** Si no casa, `juegoteca_gen.py` para con un error que dice dónde
  mirar el título exacto. Solo rellena lo que falta (año, desarrolladora, editora, género, jugadores, saga, curiosidad).
- **No pisa una sinopsis completa.** Si el juego ya tiene una, es un error: se mejora en su ficha.

También hay entradas sin sinopsis, solo con datos. Así se han puesto el año de la MVS, el género y los jugadores de los 127 juegos
de Neo Geo que no los tenían (la lista de MAME de libretro no los trae), y el año de 294 fichas escritas a las que les faltaba.

**El mismo juego con otro nombre (`igual:`, 186 entradas).** El catálogo trae a veces el mismo juego dos veces, con el nombre de cada región:
«Sonic CD» y «Sonic the Hedgehog CD», «Streets of Rage 2» y «Streets of Rage II», las ediciones de Pokémon en cada idioma. Una
entrada `igual: <título>` copia la ficha del otro.

Con `igual: ng:<título>` la copia viene de otra consola. Así la Neo Geo CD toma la ficha de la Neo Geo de cartucho: «Garou
Densetsu 2» es Fatal Fury 2. El año no se copia, porque la versión en CD salió más tarde. La lista de Redump no lo trae y no se
inventa, así que esos 41 juegos van sin año (la prueba lo permite solo para la Neo Geo CD).

### 4. Las franquicias: `tools/juegoteca_sagas.py` → `sagas.tsv`

Vienen de libretro-database (`metadat/franchise/<sistema>.dat`, por el nombre No-Intro de cada ROM). 3.676 juegos tienen ahora
saga (Sonic, Mega Man, Pokémon, Castlevania…). Se ve en la ficha («Serie: Sonic») y en el resumen. Se regenera a mano, como el
catálogo (hace falta red): ver la cabecera del script.

### 5. El resumen del catálogo: `jt_resumen()`

Los juegos que siguen sin sinopsis escrita (11.552) muestran un resumen en castellano hecho con sus datos. Por ejemplo: «BASS
Masters Classic es un juego de caza y pesca para Super Nintendo, desarrollado por Black Pearl Software y editado por Malibu Games
en 1995. Es para un solo jugador.»

- El género se convierte en una frase en castellano («un matamarcianos», «una aventura», «un juego de rol»), y la concordancia
  sigue al género gramatical: «desarrollada» para «una aventura».
- Cuando desarrolla y edita la misma compañía, dice «desarrollado y editado por».
- Añade la franquicia, los jugadores («Se juega solo o entre dos», «Admite hasta 4 jugadores») y el otro nombre del juego si lo
  tiene.

Es puro (`juegoteca.c`), siempre escribe algo y no guarda nada: el `.h` no crece por esto.

La ficha lo pinta aparte, con el título «RESUMEN DEL CATÁLOGO», en un color más apagado y con una nota que dice que se ha hecho
con los datos de No-Intro y libretro. Nunca se hace pasar por una sinopsis escrita. `megadrive ficha` también lo usa.

### 6. Datos de la base que no lo eran

libretro marca sus dudas con interrogaciones: «???» en 292 juegos (como «Sega ???») y «R&D?» en 61 (como «Nintendo R&D?»). El generador las limpia al leer
el catálogo: queda «Sega» o «Nintendo». Una prueba comprueba que no quede ninguna.

### 7. El jugador: «¿de qué va…?»

El agente de juegos (726) entiende ahora:

- «¿De qué va el Sonic de Mega Drive?»
- «Háblame de Chrono Trigger»
- «Cuéntame algo del Metroid de NES»
- «Qué sabes de Golden Sun»
- «Enséñame la ficha de Streets of Rage 2»
- «¿Qué es el juego Ecco the Dolphin?» («qué es» solo cuenta con «juego» o una consola: «qué es TCP» no es suyo).

Responde con el título, la consola, el año, el género y quién lo hizo, y luego la sinopsis, o el resumen del catálogo diciendo que
lo es. Además abre su ficha en la Juegoteca, y si el juego es tuyo te dice cómo pedir que lo abra.

Si el título no es un juego que conozca con seguridad, no contesta y deja la pregunta al resto de agentes. Tampoco contesta cuando
la pregunta es por una película u otra cosa.

## Archivos

- `tools/juegoteca_auditoria.py` (nuevo), `tools/juegoteca_sagas.py` (nuevo).
- `tools/juegoteca_gen.py`: lee `sinopsis/` y `sagas.tsv`, entiende `igual:`, limpia «???» y escribe el campo `saga`.
- `src/apps/juegoteca/sinopsis/*.txt` (nuevos, 23 consolas), `src/apps/juegoteca/sagas.tsv` (nuevo).
- `src/apps/juegoteca/*.txt`: las sinopsis cortas, completadas.
- `src/apps/juegoteca.h`/`.c`: el campo `saga` y `jt_resumen()`.
- `src/apps/md_juegoteca.inc`: la ficha con «Serie:» y el resumen del catálogo.
- `src/apps/md_app.c`: `megadrive ficha` con el resumen.
- `src/agent/jugador.h`/`.c`: `JUG_INFO`.
- `src/apps/md_jugador.inc`: la respuesta de «de qué va».
- `src/agent/agentes_reg.c`: la descripción del jugador.

## Pruebas

- **`test_juegoteca_696`** (29.047): toda ficha escrita tiene al menos 140 caracteres, año (salvo la Neo Geo CD), desarrolladora
  y género, y ningún dato tiene «?».
- **`juegoteca_auditoria_730`** (`--comprobar`): ninguna sinopsis incompleta y ninguna consola por debajo de su mínimo.
- **`test_jugador_726`** (76, +13): las frases de «de qué va», lo que no debe entender («qué es TCP», «de qué va la película
  Matrix», «cuéntame un chiste») y que el resumen se escribe bien para los 11.552 juegos sin sinopsis.
- **`test_mdapp_372`** (315, +11): «de qué va Chrono Trigger» (sinopsis y ficha), «háblame del Sonic» (lo tienes), una sinopsis
  nueva (Herzog Zwei), un juego de Neo Geo CD con nombre japonés (la ficha de su gemelo de cartucho), un juego sin sinopsis (el
  resumen, y lo dice) y las capturas `06z_ficha_resumen` y `06za_ficha_sinopsis`.

## Lo que queda

- **Wikidata y Wikipedia.** Wikidata (CC0) daría años, géneros y desarrolladoras de los juegos de CD. No se ha podido consultar:
  la red del entorno de desarrollo no deja llegar a esos servidores.
- **Más sinopsis.** Quedan 11.552 juegos con el resumen del catálogo. `tools/juegoteca_auditoria.py --lista <consola>` dice cuáles
  faltan, y cada consola tiene ya su archivo en `sinopsis/` para seguir añadiendo.
- **Curiosidades.** Solo las tienen las fichas escritas a mano de antes.
