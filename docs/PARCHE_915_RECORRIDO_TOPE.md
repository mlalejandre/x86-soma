# Parche 915 — Tope para las partidas del recorrido

<!-- SOMA_915_RECORRIDO_TOPE -->

Séptimo de la lista de mejoras (el sexto, los tiempos del panel eDP, necesita el T480s delante).

## El problema

Desde el 907, mientras juegas a la Mega Drive, Consolas guarda una partida cada 45 s de juego para el Deconstructor: hasta 32 por
juego (`.r00` a `.r31`, más `.rix`), y nadie las borraba. La memoria de archivos de SOMA (RamFS/SOMAFS) tiene **256 entradas**:
con siete u ocho juegos jugados un rato, se llenaba, y entonces fallaba cualquier otro archivo nuevo del sistema.

## Qué hace ahora

- **Solo los 3 últimos juegos.** `/etc/recorrido.lst` apunta los juegos con recorrido, el último jugado primero. Cada vez que se
  escribe una partida del recorrido, su juego pasa delante; si hay más de 3, se borran las partidas del recorrido (y su `.rix`)
  del que lleva más tiempo sin jugarse. Como mucho, 3 × 33 entradas.
- **Con la memoria de archivos casi llena** (más de 3/4 usadas), se borran también las de los otros dos juegos; y si aun así no
  hay sitio, esa partida no se guarda (sobrescribir una que ya existe sí, porque no gasta entrada).
- **Lo tuyo nunca se toca:** las partidas de las ranuras (`.e0`-`.e9`) y la memoria del cartucho.
- Lo hace el hilo que escribe las partidas del recorrido (`rec_escribe`), no el de la partida: borrar no da tirones.
- `megadrive recorrido` lo explica y dice, en esta sesión, cuántas se borraron de otros juegos y cuántas no se guardaron.

Para el Deconstructor: de un juego que lleva tiempo sin jugarse ya no quedan partidas del recorrido; se recuperan en cuanto se
juega otra vez un rato (una cada 45 s).

## Pruebas

`test_mdapp_372`: con cuatro juegos, la lista queda con los 3 últimos y las del cuarto se borran (su `.e0` no); volver al primero
no cambia nada; jugar a uno de la lista lo pone delante sin borrar; con la memoria llena se borran las de los demás y, si no
basta, esa partida no se guarda; con sitio, se guarda; `megadrive recorrido` lo dice.
