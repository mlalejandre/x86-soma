# Parche 1419: el juego por dentro

<!-- SOMA_1419_NEOGEO_DEPURADOR -->

Va encima del 1418. Añade a «Crear juegos» un perfilador y un depurador.

## Qué se puede hacer

- Ver en qué se va el tiempo de cada cuadro, por funciones y por líneas del código NeoScript o ensamblador.
- Ver lo que vale cada variable, con las estructuras y las listas abiertas, y cambiarla en la partida.
- Pararse al pasar por una línea y ver los registros y las variables de ese momento.

Está explicado para quien lo usa en `docs/NEOGEO_ESTUDIO.md`, apartado «Por dentro».

## Cómo está hecho

- `src/apps/ng_depura.h`. Se engancha en la traza que ya tenía el emulador (`deco_traza`, SOMA_787). El estudio le da la lista de direcciones donde empieza cada
  línea y él suma ciclos y veces. Lo que gasta la BIOS va aparte. Al pasar por una parada guarda los registros y los 64 KB de RAM, y el cuadro acaba con
  normalidad: el juego se para al final de ese cuadro, pero lo que se enseña es lo del momento.
- En x86_64 corre en el proceso de las consolas (`emusvc`, ring 3), con una orden nueva, `EMU_C_DEPURA`. En aarch64, directamente.
- El compilador escribe `salida/variables.txt`: el tipo de cada variable de la RAM y los campos de cada estructura.
- `src/apps/neo_est_dep.inc`: las pantallas.

## Lo que cuesta

Con la página a la vista, el emulador del 68000 hace un trabajo más por instrucción. Sin ella, y sin paradas, nada: la traza está quitada. **Falta medirlo en el
T480s.**

## Pruebas

`tests/test_ng_1419.c`: que las cuentas suman un cuadro, que las variables valen lo que dice la RAM, cambiar una, ir de una función a su línea, pararse, seguir,
quitar la parada, que la parada sobrevive a montar otra vez, y que sin mirar no se mide nada.
