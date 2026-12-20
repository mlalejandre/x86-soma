# Parche 917 — Partidas guardadas que no pueden tocar un puntero ni colgar la consola

<!-- SOMA_917_PARTIDAS_SEGURAS -->

Primero de la parte B de la lista de mejoras: «separar en los emuladores el estado que se guarda de los punteros de ejecución, y
validar tamaños y rangos al cargar, en todos los núcleos». El fallo del 896 fue eso: cargar una partida copiaba punteros encima.

## Cómo se ha buscado

Reescribir el estado de las 25 consolas en estructuras sin punteros es un cambio enorme y con riesgo de romper partidas que ya
tienes. En su lugar, **se ha atacado cada núcleo con partidas manipuladas** y se ha arreglado todo lo que salió:

- `tests/fuzz_consolas_571.c` tiene un modo nuevo, **barrido**: juega la ROM de prueba, guarda una partida y, en **cada 4 bytes**
  de la partida, escribe valores extremos (0, -1, 0x80000000, 0x7FFFFFFF, 0x00010000 y el byte 0xFF); carga y juega 2 cuadros,
  con ASan y UBSan y `-fwrapv`, como se compila `emusvc` (así un contador que da la vuelta no cuenta como fallo: en SOMA está
  definido). Un bucle de más de 10 s cuenta como fallo.
- `tools/fuzz_partidas.py` y **`make fuzz-partidas`** lo pasan por las 21 consolas con ROM de prueba, en trozos de 2 KB en
  paralelo. Las partidas grandes, los primeros y los últimos 16 KB cada 4 bytes y lo demás (memorias) cada 64 (cada 512 en el
  Neo Geo CD, de 7,8 MB). Unos 1,5 millones de partidas manipuladas en total.
- El fuzz de siempre (`make fuzz-archivos`) incluye ahora también el **Amstrad CPC** y el **Commodore 64**.

## Lo que salió y cómo queda

| Consola | Qué hacía una partida manipulada | Arreglo |
|---|---|---|
| **Neo Geo** (y la CPU secundaria del **Mega CD**) | El 896 añadió a la 68000 los punteros del rastreo (`ti`, `ti_mem`, `ti_esc`) y solo la Mega Drive los volvía a poner al cargar. En la Neo Geo venían **de la partida**: la 68000 escribía donde dijera el archivo y llamaba a la función que dijera. | Al enlazar la CPU (también al cargar) se ponen a 0: esas consolas no usan el rastreo. |
| **Atari 2600** | Un banco o un desplazamiento de la ROM enormes: el límite `map + 1024 > tamaño` **daba la vuelta** (0xFFFFFC00 + 1024 = 0) y pasaba; se leía fuera de la ROM. | El límite, escrito sin desbordar (`map > tamaño - 1024`), y el banco acotado. |
| **Lynx** | Su reloj negativo o enorme: el bucle del sonido no acababa nunca (`frac = t << 16`). | El reloj, entre 0 y 2^46 (unos 50 días de juego); los demás relojes ya se ajustaban a él. |
| **Neo Geo Pocket** | El reloj del Z80 enorme: 2^47 instrucciones por recuperar. | Entre -4096 y 64 ciclos, como en el juego. |
| **32X** | Lo que sobra del PWM entre dos muestras enorme: un bucle de 2^64 / frecuencia vueltas. | A 0 al cargar (es menos de una muestra); el reloj de la línea, ajustado al de la 68000. |

Las otras 16 consolas (Mega Drive, NES, Master System, Super Nintendo, SG-1000, ColecoVision, MSX, PC Engine, Game Boy, Atari
7800, WonderSwan, Game Boy Advance, Mega CD, Neo Geo CD, Amstrad CPC y Commodore 64) aguantaron el barrido entero sin un fallo.

Todo esto corre en `emusvc`, en ring 3 y aislado: lo peor era que el proceso de la consola se cayera o se colgara, no el sistema.
Pero una partida es algo que se descarga y se comparte, así que ninguna debería poder decidir a qué función llama el emulador.

## Lo que queda

- Las partidas siguen siendo copias de las estructuras (con los punteros restaurados al cargar). Para que **un puntero nuevo** no
  repita lo del 896, el barrido está en `make fuzz-partidas`: pasarlo después de añadir algo a la estructura de una CPU o una
  consola (una o dos horas). No va en la CI por lo que tarda.
- La Mega Drive, el 32X, la Neo Geo y el Mega CD comparten la 68000: si algún día otra consola usa el rastreo del 896, tendrá que poner y
  quitar sus punteros como `md_origen_pon`.

## Pruebas

- En `make test`, cada arreglo con su partida manipulada: `test_a26_690` (banco y ROM), `test_lynx_712` (reloj negativo y
  enorme), `test_ngp_713` (reloj del Z80), `test_ng_692` (los punteros del rastreo no vienen de la partida) y `test_32x_711`
  (el resto del PWM). Antes del arreglo, cada una falla.
- `make fuzz-partidas`: las 21 consolas, `TODO BIEN`.
