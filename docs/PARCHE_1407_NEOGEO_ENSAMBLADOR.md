# Parche 1407: un ensamblador para crear juegos de Neo Geo

<!-- SOMA_1407_NEOGEO_ENSAMBLADOR -->

Va encima del 1406. Primera pieza de la fase 2 de la suite (el montaje). Aún no se ve: la usa el parche 1408.

El Deconstructor ya sabía ensamblar, pero solo lo que él mismo escribe: con la sintaxis exacta, sin constantes, macros ni inclusiones, y con el
sitio de cada cosa en la ROM puesto a mano. `src/apps/neo_ens.c` es otro, para personas. El lenguaje se explica en
`docs/NEOGEO_ENSAMBLADOR.md`.

## Cómo funciona

- Las instrucciones las siguen codificando `m68_ensambla` y `z80_ensambla`. Aquí se entiende lo que se escribe y se pasa a su forma exacta. Lo que
  sale del 68000 se vuelve a desensamblar, y si no es una instrucción de verdad, se rechaza.
- Da las pasadas que hagan falta hasta que ninguna dirección se mueve. Los saltos empiezan cortos y solo pueden alargarse, así que acaba
  siempre.
- Las ROM se redondean a tamaños de chip que existen.
- Los topes son los de la consola: 9 MB de programa, 128 de gráficos y 32 de voces.

Corre en el proceso aislado del Deconstructor, que tiene 64 KB de pila: las inclusiones, las macros y los paréntesis anidados llevan tope.

## Pruebas

- 90.000 instrucciones del 68000 y 24.000 del Z80, al azar, dan los mismos bytes que GNU `as`, incluida la elección de saltos cortos y largos.
  Una muestra queda guardada en `tests/ng_ens_1407.h` (la rehace `tests/asm/ng_1407_hace.py`).
- `tests/test_ng_1407.c`: esa muestra, todo el lenguaje, unos 60 mensajes de error y 4.000 fuentes estropeados al azar. Con otras semillas se han
  pasado 120.000 más.

## Lo que falta

Convertir WAV a las voces de la consola llegará con la fase del sonido. De momento entran ya convertidas, con `incbin`.
