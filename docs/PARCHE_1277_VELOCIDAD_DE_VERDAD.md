# Parche 1277: Cada ordenador, a la velocidad que tuvo

<!-- SOMA_1277_VELOCIDAD_DE_VERDAD -->

Va encima del 1276. El plan está en [SOMA_MAC.md](SOMA_MAC.md).

## Qué pasaba

El selector de MHz se podía tocar con el PC encendido y dejaba poner cualquier velocidad en cualquier ordenador: un 8086 a 200 MHz, un Pentium a 4,77. En SOMA MAC había cuatro velocidades por modelo, y un Classic llegaba a 64 MHz.

## Qué cambia

**SOMA PC, encendido**: no hay selector. Solo el botón Turbo, y solo en los que lo llevaban: el 286, el 386, el 486 y el 8086 de 8 MHz. El 8086 de 4,77 y los Pentium no lo tienen.

**SOMA PC, apagado**: se elige entre los procesadores con los que se vendió cada uno.

| Ordenador | MHz |
|---|---|
| 8086 | 4,77 y 8 |
| 286 | 8 y 12 |
| 386 | 16 y 33 |
| 486 | 50 y 66 |
| Pentium | 75 y 133 |
| Pentium MMX | 200 |

- El ordenador se presenta con ese procesador al encenderse, y los programas que miden la velocidad del Pentium ven la que es.
- En la lista de juegos, igual: al cambiar de ordenador, el juego se pone a la velocidad de ese.
- Lo que hubiera guardado fuera de esa tabla se ajusta a la más cercana.

**SOMA MAC**: sin selector. Cada modelo va a la suya, y se lee arriba junto al nombre («Macintosh Plus, 68000 a 7,83 MHz»).

En la Terminal, `abrir somapc velocidad` va ahora en MHz (por ejemplo, `velocidad 66`) y solo con el PC apagado. `abrir somamac velocidad` ya no existe.

## Cómo está hecho

- `V_MIN`, `V_MAX`, `turbo_hay` (`src/apps/pc_app.c`) y `pcm_perfil` (`src/apps/pc_maq.c`).
- `cpu_de` (`src/apps/mac_app.c`).

## Comprobado

- `test_pc_app_1203` y `test_mac_app_1224`, con los casos nuevos.
- Las pruebas de SOMA PC en QEMU arrancan ahora un 486 a 66 MHz, y la del sonido un 286: antes ponían el 8086 a 50.

## Archivos protegidos

No toca ninguno.
