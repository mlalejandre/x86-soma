# Parche 1250: el Apple 1 arranca sin ROM

<!-- SOMA_1250_AP1_MONITOR -->

Va encima del 1249. El plan está en [SOMA_MAC.md](SOMA_MAC.md).

## Qué hace

El autor preguntó si el Apple 1 necesita una ROM. La lleva: 256 bytes, el monitor de Wozniak. Pero son tan pocos que SOMA trae ahora **un monitor propio**, y el Apple 1 se enciende sin poner nada en la carpeta.

- Entiende las mismas órdenes: `300` enseña una casilla, `300.30F` un tramo, `300:A9 0 FF` guarda, `:12` sigue guardando, `300R` ejecuta, el retroceso borra y Esc anula la línea.
- Las entradas que usan los programas están en su sitio: FF1F, FFDC, FFE5 y FFEF.
- Si en la carpeta está la ROM original, se usa esa. El BASIC de Wozniak sigue siendo un archivo aparte de 4 KB, que se pone si se tiene.

El Apple II sí necesita la suya: son 12 KB, con el BASIC dentro.

Para probarlo: `0:A9 0 AA 20 EF FF E8 8A 4C 2 0` y después `0R`. La pantalla se llena de letras.

## Cómo está hecho

`tests/asm/ap1_monitor_1250.s`, escrito para SOMA. `tests/asm/ap1_monitor_1250.py` lo ensambla con `ca65` y deja los bytes en `src/apps/ap1_monitor.inc`. Caben justos.

## Comprobado

- `tests/test_ap1_monitor_1250.c`, en `make test`: cada orden, las erratas, una línea demasiado larga y dos programas, uno de ellos el del manual.
- `test_mac_app_1224`: sin ROM en la carpeta, el Apple 1 se elige, se enciende y contesta a lo que se teclea en la ventana.

## Archivos protegidos

No toca ninguno.
