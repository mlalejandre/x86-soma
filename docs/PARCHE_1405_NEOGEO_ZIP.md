# Parche 1405: los `.zip` de Neo Geo, montados como en la placa

<!-- SOMA_1405_NEOGEO_ZIP -->

Va encima del 1404.

## Qué pasaba

Un `.zip` de Neo Geo trae un archivo por chip, y SOMA los juntaba siempre igual. Cada placa los coloca a su manera, y 71 de los 193 juegos
sin cifrar de la lista de MAME que se han comparado quedaban mal montados: no arrancaban, o salían con los gráficos o las voces cambiados.
Entre ellos, Metal Slug, Metal Slug X, KOF 94 y 95, Samurai Shodown II y III, Art of Fighting, Fatal Fury 2 y Sengoku. Los `.neo` no tenían
este problema.

## Qué cambia

- **Programa (P):** cada chip va detrás del anterior, en vez de saltar siempre al mega siguiente. Un `p1` de 2 MB que va solo lleva las mitades
  cambiadas, y se ponen en orden. Se montan también los que vienen en cuatro trozos (`ep1` a `ep4`) y los que tienen más de dos chips.
- **Gráficos y voces (C y V):** cuando los chips son de tamaños distintos, cada uno va en un hueco del tamaño del mayor.
- **Ocho juegos de 1992 y 1993** (King of the Monsters 2, Sengoku 2, 3 Count Bout, Art of Fighting, Fatal Fury 2, Viewpoint, Super Sidekicks y
  World Heroes) tienen los chips de gráficos partidos en dos. Se reconocen por el CRC de su `c1`.
- **Los juegos cifrados** (de KOF 99 en adelante, más o menos) no se abren desde el `.zip`, y se dice por qué. Antes se abrían con los
  gráficos convertidos en ruido. En `.neo` ya vienen descifrados.

## Cómo se ha comprobado

Con el mapa de chips de todos los juegos de la lista de MAME se fabricó un `.zip` por juego, relleno de datos inventados. Lo montó el código de
SOMA y se comparó byte a byte con el mapa: 193 iguales. Antes eran 148, contando 26 cifrados que se montaban pero no se podían ver bien. Los
que no coinciden son prototipos, revisiones que comparten `.zip` con el juego normal y copias piratas.

No se ha probado con ningún juego comercial de verdad. De MAME solo se han tomado los datos (dónde va cada chip); no hay código suyo.

`tests/test_ng_1405.c` repite cada caso con chips inventados: mitades, trozos, huecos, partidos, cifrados.
