# Parche 1262: SOMA PC bajaba de velocidad sin necesidad

<!-- SOMA_1262_VELOCIDAD -->

Va encima del 1261. El plan está en [SOMA_MAC.md](SOMA_MAC.md).

## Qué pasaba

Con un Pentium a 200 MHz y Windows 95 instalándose desde el CD, el indicador bajaba a 54 y a 28 MHz.

SOMA PC baja la velocidad cuando el equipo no da para más, y así la hora y el sonido no se retrasan. Pero medía mal: contaba como trabajo del procesador lo que solo era **esperar**:

- lo que se tarda en leer el CD o la carpeta compartida del pendrive;
- lo que dormía la ventana, hasta un milisegundo cada vez, antes de ver que la máquina había acabado.

Con el CD leyendo sin parar, creía que el equipo no podía más y bajaba cada vez más.

Ahora la máquina cuenta sus propios ciclos y resta las esperas.

## Además

- Los sectores seguidos del CD se traen de 32 en 32 KB, y no de uno en uno. En el camino de cada petición también se espera menos.

## Hasta dónde llega

Un ordenador que de verdad no dé para 200 MHz seguirá bajando, pero solo a lo que le falte. En el equipo de desarrollo, a 2,3 GHz, el Pentium a 133 ocupa la mitad de un núcleo, y el MMX a 200, entre el 80 y el 92 %.

## Cómo está hecho

- `trab` (`src/core/pc_abi.h`), que pone `src/user/pcsvc.c` con el contador de ciclos, y `mide`, en `src/apps/pc_app.c`.
- `archivo_de` (`src/apps/pc_motor.c`): el CD por adelantado.

## Comprobado

- `test_pc_cd_1219`: los archivos y la música del CD, igual que antes.
- **Sin comprobar**: los MHz que enseñará en el T480s con Windows 95 desde el CD.

## Archivos protegidos

No toca ninguno.
