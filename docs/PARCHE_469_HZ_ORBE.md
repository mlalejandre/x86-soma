# Parche 469 · Horizonte (H01): el orbe mínimo

Un orbe nuevo, minimalista, que se puede elegir en lugar del agujero negro de siempre. Por defecto sigue el clásico.

```
escritorio orbe minimo     el orbe nuevo (se recuerda al reiniciar: /etc/escritorio.conf, línea ORBE 1)
escritorio orbe clasico    el agujero negro de siempre
escritorio orbe            cuál está puesto y, con el mínimo, cuántas veces se ha dibujado y cuántas se ha reutilizado
```

## Cómo es

Un disco negro con un aro claro, un halo azulado muy suave y **tres órbitas elípticas finas** con un satélite, que pasan por
delante y por detrás del disco. Cada órbita es de un actor y solo se aviva cuando ese actor hace algo de verdad; no se ha
inventado ningún estado nuevo:

| Órbita | Actor | Se aviva cuando |
|---|---|---|
| Cian | tú | escribes o dictas en el orbe (`HER_ST_LISTEN`; cada tecla, un pulso) |
| Violeta | SOMA | piensa o responde (`HER_ST_THINK`, `HER_ST_SPEAK`): precesa más deprisa y el satélite pasa a ella |
| Gris | el equipo | alguna ventana trabaja (lo mismo que enciende el borde vivo, `SOMA_452`) |

En reposo las órbitas casi no se mueven (una vuelta de precesión cada dos o tres minutos). Nada representa una cantidad.

## Qué se conserva

El orbe mínimo sustituye solo las cuatro capas de dibujo del agujero negro (halo y cintas, la rosquilla de partículas y la pasada
delantera). Todo lo demás sigue igual con los dos estilos: escribir y dictar en el orbe, la respuesta como teleprompter y su
barra de fases, los iconos apartados en órbita y su vuelo, cerrar soltando en el centro (las partículas del vórtice), el orbe al
frente con la tecla Windows (ahora con el orbe del estilo elegido), la rejilla de iconos, el estado del gadget y la capa guardada
del escritorio (`SOMA_207`). Antes de dibujar, el orbe mínimo hace lo mismo que el clásico con el estado (`her_draw_orb`,
`ofx_frame_update`), para que pulsos, destellos y la capa guardada se comporten igual.

## Coste

Se dibuja sobre el fondo negro recién borrado, así que su caja se guarda y, mientras no cambien el estado ni el paso de la
animación (10 por segundo en reposo, 25 con actividad), se copia en vez de volver a dibujarse.

Medido en QEMU (sin KVM, anfitrión de 2 procesadores, 1920×1080, escritorio vacío, 12 s en reposo):

| | CPU del proceso QEMU | Entre fotogramas (p50 / p95 / p99) | Fotogramas de más de 50 ms |
|---|---|---|---|
| Orbe clásico | 40 % | 25 / 44 / 51 ms | 9 |
| Orbe mínimo | 28 % | 29 / 39 / 41 ms | 0 |

## Archivos

| Archivo | Cambio |
|---|---|
| `src/ui/horizonte_orbe.h` (nuevo) | Geometría pura: seno entero, tamaños según el alto, puntos de cada elipse, inclinación y delante/detrás. |
| `src/ui/gui_orbe_min.c` (nuevo) | Dibujo (halo, órbitas en dos pasadas, disco, satélite) y reutilización de la caja. Se incluye en `gui.c`. |
| `src/ui/gui.c` | La variable del estilo, el `#include` y guardar `/etc/escritorio.conf` cuando lo pide otro hilo. |
| `src/ui/gui_fotograma.c` | `render_desktop` elige el estilo. |
| `src/ui/gui_orbe_frente.c` | El orbe al frente elige el estilo. |
| `src/ui/gui_ventanas.c` | La línea `ORBE 1` de `/etc/escritorio.conf` (un sistema sin el parche la ignora). |
| `src/ui/gui.h` | `gui_orbe_estilo`, `gui_orbe_estilo_pon`. |
| `src/agent/shell_apps.c` | `escritorio orbe [clasico\|minimo]`. |
| `tests/test_hz_orbe_469.c` (nuevo) | Prueba del anfitrión (en `make test`). |
| `tools/hz_recorrido.py` | Escenario `orbe`. |
| `Makefile`, `README.md` | La prueba, las dependencias de `gui.o` y una línea en el escritorio. |

## Pruebas

| Prueba | Resultado |
|---|---|
| `test_hz_orbe_469` (ASan/UBSan): seno, nada sale de la caja a ninguna resolución de 200 a 4320 px de alto, cada órbita cruza el disco, se cierra y tiene la mitad delante, no pisa el texto del orbe a 1080 | PASS (2 598 067 comprobaciones) |
| `make pruebas-lcm` (incluye `test_orbe_259`, `test_orbe_259_nucleo`, `test_orbe_266`) | PASS |
| `tests/prueba_orbe_md_334.py` (QEMU, respuesta con tabla, LaTeX y código) | PASS |
| `make hz-check` (ventanas, rendimiento, orbe) | PASS |
| Capturas en QEMU: reposo, escribiendo, orbe al frente con la Calculadora abierta, rejilla de iconos | revisadas |
| El estilo se recuerda al reiniciar (mismo disco, dos arranques) | PASS |
| `make WERROR=1` y `make ARCH=aarch64 WERROR=1` | sin avisos |
| `boot-smoke` aarch64 | PASS |

## Cómo se quita

`python3 parche_469_hz_orbe.py --revertir` y `make`. Si `/etc/escritorio.conf` tiene la línea `ORBE 1`, un sistema sin el
parche la ignora y vuelve el clásico.
