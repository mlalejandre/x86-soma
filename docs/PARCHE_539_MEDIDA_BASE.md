# Parche 539 — Medir el consumo: `make perf-check`

<!-- SOMA_539_MEDIDA_BASE -->

Primer parche del plan de eficiencia (539-569). No cambia nada del sistema: añade la herramienta con la que se mide cada
parche que viene después, para poder demostrar que baja el consumo y que no cambia nada de lo que se ve.

## Qué mide

`tools/perfil_reposo.py` arranca `build/soma.iso` en QEMU con el escritorio y, para cada escenario (el escritorio vacío o una
aplicación abierta y quieta), durante 8 segundos:

| Medida | Cómo |
|---|---|
| Tiempo en reposo (HLT) | cada ~10 ms se pregunta al monitor de QEMU si la CPU está detenida y, si no, dónde (registro RIP) |
| Funciones activas | las direcciones se traducen con los símbolos de `build/x86_64/soma.elf` |
| Despertares por segundo | la columna de veces en marcha de `ps`, antes y después, sin el hilo inactivo ni el de las órdenes |
| CPU del anfitrión | tiempo de CPU del proceso QEMU en `/proc` |
| Memoria al abrir y al cerrar | `ram base` antes de abrir y `ram -v` con la ventana abierta y después de `cerrar todo` |

Las esperas son `@ms` del hilo de órdenes de prueba, no `sleep`: `sleep` se ejecuta con el cerrojo de la terminal cogido, y el
hilo que guarda el informe de arranque se quedaba esperándolo, despertando unas mil veces por segundo, lo que falseaba la
medida (ver el parche 553).

## Uso

```
make ARCH=x86_64 perf-check                              # vacío, Dibujar, Terminal, Monitor y navegador
make ARCH=x86_64 perf-check PERF_TODAS=1                 # las 33 aplicaciones que se abren con una orden
python3 tools/perfil_reposo.py --escenarios vacio,hoja --medir 12 --json antes.json
```

`perf-check` falla si el escritorio vacío pasa del 10 % de CPU activa (`PERF_MAX_VACIO`), si una ventana quieta pasa del 45 %
(`PERF_MAX_VENTANA`, sin contar el navegador) o si el escritorio vacío despierta más de 1500 veces por segundo
(`PERF_MAX_DESPERTARES`). Los límites se irán bajando con los parches que bajan el consumo. No está en la CI de GitHub: las
máquinas compartidas sin KVM dan cifras más variables; se añadirá con los límites definitivos (parche 569).

## Cifras de partida (QEMU TCG, 512 MiB, un núcleo)

| Escenario | En HLT | Despertares/s | CPU anfitrión | Heap al abrir | Heap tras cerrar | Funciones activas |
|---|---|---|---|---|---|---|
| Escritorio vacío | 96-97 % | 1162-1167 | 17-18 % | — | — | `fb_present` 1-2 % |
| Dibujar | 69-70 % | 910-914 | 40-41 % | +610 KiB | +10 KiB | `shadow_rows` 7-8 %, `fb_present` 4 %, `ui_span` 3-4 % |
| Terminal | 70-72 % | 932-948 | 37-40 % | +1597 KiB | +1 KiB | `shadow_rows` 6-8 %, `fb_present` 4 %, `her_bc_sum` 3 % |
| Monitor | 69 % | 894 | 42 % | +4429 KiB | +1 KiB | `memcpy` 5 %, `shadow_rows` 5 %, `fb_present` 5 % |
| Navegador | 28 % | 464 | 74 % | +10529 KiB | +6099 KiB | `blit_rows` 51 %, `shadow_rows` 6 % |

Dos ejecuciones seguidas difieren en 1-2 puntos. De los ~1165 despertares del escritorio vacío, ~975 son del bucle del
escritorio (`kernel_main`), que duerme de 1 ms en 1 ms; el resto, `teclas` 50, `netd` 40, `memoria-app` 25 y `httpd` 20.

## Archivos

| Archivo | Cambio |
|---|---|
| `tools/perfil_reposo.py` | nuevo: la medida |
| `tests/test_perfil_539.py` | nuevo: el análisis de la consola serie, sin QEMU (en `make test`) |
| `Makefile` | `perf-check` y la prueba |
| `README.md`, `CLAUDE.md`, `CHANGELOG.md` | una línea cada uno |

## Comprobado

- `make test STRICT=1` y `python3 tools/audit.py --strict`.
- `python3 tests/test_perfil_539.py`.
- `make perf-check` dos veces seguidas: resultados de la tabla.
- Aplicar sobre una copia limpia del 538, `--comprobar` y `--revertir` deja los archivos idénticos.
