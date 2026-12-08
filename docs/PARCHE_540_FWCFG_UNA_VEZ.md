# Parche 540 — El escritorio pregunta una sola vez si es una prueba de QEMU

<!-- SOMA_540_FWCFG_UNA_VEZ -->

## El problema

Al arrancar sin ventanas, el bucle del escritorio abre Inicio una vez. La condición (`src/ui/gui.c`, junto a
`SOMA_472_HZ_CAMPO`) pregunta en cada vuelta `pp_automatico()`: si QEMU trae alguna entrada de prueba (`opt/soma/cmds`,
`openurl`, `selftest`, `url` o `sin_asistente`). Cada pregunta recorre el directorio de fw_cfg por E/S de puertos, hasta cinco
veces.

- En un equipo real no hay fw_cfg: la respuesta es «no», Inicio se abre y la condición deja de evaluarse.
- En QEMU con una entrada de prueba la respuesta es «sí», Inicio no se abre y la pregunta se repite en cada vuelta del bucle,
  unas mil veces por segundo, mientras no se pulse la tecla Windows. Afecta a todas las pruebas con escritorio
  (`soak-check`, `hz-check`, `web_bench.py`, `perf-check`) y a sus medidas.

## El cambio

`pp_automatico()` (`src/ui/gui_primeros.c`) guarda la respuesta la primera vez. Lo que trae fw_cfg no cambia mientras la
máquina está encendida, así que devuelve siempre lo mismo que antes.

`httpd_default_mode()` (`src/net/httpd.c`) también pregunta a fw_cfg, pero se queda como estaba: se llama antes de que
`cpupower` detecte el hipervisor y guardar la primera respuesta podría cambiar el comportamiento en otra máquina virtual. Su
coste es una vez por petición HTTP.

## Medido (`make perf-check`, QEMU TCG)

| Escenario | Antes (539) | Después |
|---|---|---|
| Escritorio vacío: CPU del anfitrión | 17-18 % | 13 % |
| Escritorio vacío: `fwcfg_open` en las muestras | 0,3 % | 0 |
| Dibujar: `fwcfg_open` en las muestras | 1,3 % | 0 |
| Terminal: `fwcfg_open` en las muestras | 1,1 % | 0 |

El tiempo en HLT con el escritorio vacío sigue en el 97 %: lo que se ahorra es sobre todo trabajo de QEMU emulando la E/S de
puertos. Con KVM cada lectura es una salida de la máquina virtual y el ahorro sería mayor.

## Archivos

| Archivo | Cambio |
|---|---|
| `src/ui/gui_primeros.c` | `pp_automatico()` recuerda la respuesta |
| `CHANGELOG.md`, `docs/INDICE.md` | el apartado y el índice |

## Comprobado

- `make WERROR=1` (x86_64) y `make ARCH=aarch64 WERROR=1` sin avisos (en aarch64 la función no cambia).
- `make perf-check`: cifras de la tabla; el asistente de primeros pasos y la apertura de Inicio se comportan igual con y sin
  entradas de prueba.
- Aplicar sobre una copia limpia del 539, `--comprobar` y `--revertir` deja los archivos idénticos.
