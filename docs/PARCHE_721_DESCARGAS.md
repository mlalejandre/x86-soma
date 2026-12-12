# Parche 721 — Descargar juegos desde la ficha

Marcador: `SOMA_721_DESCARGAS`

La ficha de un juego que no tienes ofrece descargarlo, igual que la carátula. Todo se guarda en la carpeta de su consola, la del
parche 720 (`/usuario/roms/<consola>`). Hay dos casos.

## 1. Juegos libres: «Descargar gratis»

Son 65 juegos homebrew cuya licencia permite compartirlos: 29 de Game Boy, 27 de Game Boy Color y 9 de Game Boy Advance. Entre
ellos están Tobu Tobu Girl, µCity, Apotris, Skyland, Porklike GB y Shock Lobster.

- **De dónde salen.** De Homebrew Hub, el archivo comunitario de homebrew de gbdev. Sus bases de datos son repositorios públicos de
  git: `gbdev/database` y `gbadev-org/games`.
- **Qué entra.** Solo los **juegos** cuyo `game.json` **declara** una licencia libre: MIT, GPL, Zlib, CC-BY…, MPL, Apache, 0BSD,
  Unlicense o WTFPL. Los que no declaran licencia no entran. Se dejaron fuera dos más por prudencia: uno con la licencia «CC-BY ish»
  derivado de otro juego, y un simulador con canciones de terceros.
- **Enlaces directos y fijos.** Cada ROM se baja de `raw.githubusercontent.com` fijada a un commit concreto, así que lo que se
  descarga es exactamente lo que se comprobó. SOMA solo la guarda si su tamaño y su **SHA-256** coinciden con los del catálogo; si
  no, avisa y no guarda nada.
- **Comprobado.** Al hacer el parche se descargaron las 65 ROM y sus 65 imágenes desde esos enlaces, y todas dieron el SHA-256
  esperado.
- **En la Juegoteca.** Cada juego libre entra en el catálogo de su consola, con su autor, género, licencia y la línea «Juego libre ·
  licencia … · Homebrew Hub». Su carátula es su captura de Homebrew Hub (PNG, JPEG, GIF o BMP, decodificada en imgdec).
- **Cómo se regenera.** La lista está en `src/apps/juegoteca/libres.tsv` y la hace `tools/juegoteca_libres.py` a partir de los dos
  repositorios. `tools/juegoteca_gen.py` la mete en el catálogo (`JT_LIBRES`, y el campo `libre` de cada juego). Una ROM libre se
  reconoce también por el nombre de su archivo (`tobu.gb` es Tobu Tobu Girl).

## 2. Cualquier otro juego: «Descargar…» desde una dirección

El botón abre un campo donde se pega la dirección (`https://…`). SOMA **no busca ni sugiere direcciones**: baja la que le das. Debajo
del campo se recuerda que solo se debe descargar lo que uno tiene derecho a descargar (una copia de seguridad propia, juegos libres o
de dominio público) y que los juegos comerciales tienen derechos de autor.

- **Qué se guarda.** Solo si lo descargado es una ROM de alguna consola de SOMA, reconocida por su cabecera como al jugar. Una página
  web, un `.zip` o cualquier otra cosa se rechaza.
- **Dónde.** En la carpeta de la consola a la que pertenece de verdad la ROM, aunque sea otra que la de la ficha (y se avisa).
- **Con qué nombre.** El de la dirección: sin `?consulta`, con los `%XX` deshechos y solo caracteres seguros. Si no tiene extensión,
  se añade la de su consola. Nunca pisa un archivo que ya exista: usa ` (2)`, ` (3)`…
- **Límites.** Hasta 64 MB y solo `http(s)`.

## Cómo funciona

- La descarga va por netsvc (ring 3), en su propio hilo, así que la ventana no se para. Al acabar, la ROM entra en la biblioteca y
  ya se puede jugar.
- En el terminal:
  ```
  megadrive libres                     la lista, con su consola y su licencia
  megadrive libres baja <título>       descarga un juego libre
  ```

## Pruebas

- `test_juegoteca_696` comprueba los 65 juegos libres:
  - están una sola vez en el catálogo;
  - su SHA-256 es válido y su enlace está fijado a un commit de esos dos repositorios;
  - tienen licencia, la sinopsis la menciona, y su consola y su extensión son de Game Boy, Color o Advance;
  - se reconocen por el nombre de su archivo.
- `test_mdapp_372`, con una red de mentira:
  - 2048gb se descarga y se verifica con la ROM real, en `tests/datos/2048gb`, licencia zlib; queda en `/usuario/roms/gameboy` y
    ya es tuya en la Juegoteca;
  - una ROM que no cuadra con su SHA-256 no se guarda;
  - desde una dirección: una página web se rechaza, `ftp://` no se acepta, una ROM de Game Boy pegada en la ficha de un juego de
    GBA va a la carpeta de la Game Boy, y una segunda descarga no pisa la primera;
  - `megadrive libres` lista los juegos con su licencia.
