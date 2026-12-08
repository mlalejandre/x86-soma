# Parche 562 — Reposo sin tic fijo

<!-- SOMA_562_RELOJ_SIN_TIC -->

Tercer parche de la fase 2, y el más delicado: toca cómo el núcleo cuenta el tiempo. Solo x86_64.

## El problema

El reloj del sistema (`timer_ticks`, en milisegundos; `timer_get_uptime_ms()` lo devuelve tal cual) avanza con una interrupción
cada milisegundo: 1.000 por segundo, también con todo parado. Tras los parches 560 y 561 ya casi no hay hilos que despierten, y
esa interrupción era lo que más pesaba en reposo. Cada una saca a la CPU de su estado de bajo consumo.

## El cambio (`src/arch/x86_64/idt.c`)

- **Al dormir** (`reloj_reposo_duerme`, desde el hilo ocioso en lugar de `cpu_idle`): con las interrupciones cerradas, si ningún
  hilo está listo (`thread_proximo_despertar`, `src/core/thread.c`), el temporizador que da el tic (el del LAPIC en el T480s, el
  PIT en QEMU) se programa de un solo disparo para cuando despierte el primer hilo dormido (como mucho 100 ms con el LAPIC y 50 con
  el PIT, el máximo de su contador). Se programa para el mismo instante en que lo haría el tic: lo que falta del milisegundo en
  curso más los milisegundos enteros que quedan.
- **Al despertar** (`reloj_recupera`, lo primero de `isr_exception_handler`, antes de atender cualquier interrupción): se cuenta
  lo transcurrido con el propio temporizador, se suman los milisegundos enteros a `timer_ticks`, la fracción se guarda para la
  próxima vez y se vuelve al tic de 1 ms. Así los manejadores de la interrupción ya ven la hora buena (el ratón PS/2, por ejemplo,
  usa la hora de llegada de cada byte). Si el disparo había vencido, el temporizador ya no dice cuánto pasó desde entonces: ese
  sobrante lo mide el TSC (solo para sumar, y con un tope). Si una interrupción de otro dispositivo llega con el disparo ya
  vencido, el tic de ese disparo se deja para su propia interrupción, para no contarlo dos veces. Si MWAIT sale sin interrupción,
  se recupera igual.
- **No se hace** si el teclado y el trackpad PS/2 no tienen interrupción (se leen en el tic, cada 2 ms) ni si otro núcleo está
  trabajando (hilos de usuario, un trabajo reservado o un reparto): esos leen el reloj por su cuenta.
- `irq reposo on|off`: lo enciende o lo apaga. `irq` dice cuántos reposos sin tic hubo y cuántos tics se ahorraron.

El perro guardián mira segundos sin ceder la CPU (el hilo ocioso cede al despertar) y la detección de aplicaciones colgadas solo
cuenta mientras corre el escritorio: ninguno de los dos se confunde por los saltos.

## Medido (QEMU, escritorio vacío, 20 s entre dos `irq`)

| | 544 | 562 |
|---|---|---|
| Interrupciones del reloj por segundo, PIT (QEMU por defecto) | 1.000 | **~210** |
| Interrupciones del reloj por segundo, LAPIC (QEMU con `+arat`, como el T480s) | 1.000 | **~212** |
| Desviación del reloj frente al TSC, PIT | -4 a -7 por mil | **0 a -1 por mil** |
| Desviación del reloj frente al TSC, LAPIC | -11 a -13 por mil | **-1 a -2 por mil** |
| CPU del anfitrión (QEMU), escritorio vacío (`tools/perfil_reposo.py`) | ~12,8 % (559) | ~8 % |

El reloj no solo no pierde tiempo: va más exacto que antes, porque en QEMU se perdían tics cuando el anfitrión no llegaba a
atenderlos todos. Las ~210 interrupciones que quedan son los despertares de los hilos: el escritorio (125 por segundo, su espera
de 8 ms), la red, el servidor web y la captura de pantalla.

## Lo que se ve

| Prueba (544 frente a 562) | Resultado |
|---|---|
| Hoja, Terminal, Notas, Imágenes, Navegador, YouTube, Programar, Captura, Dibujar, teclas de volumen | idénticas salvo lo que cambia entre dos ejecuciones del 544 (`uptime`, el tiempo de carga del Navegador, el punto de una animación) |

## Archivos

| Archivo | Cambio |
|---|---|
| `src/arch/x86_64/idt.c` | el reposo sin tic y la recuperación del tiempo |
| `src/arch/x86_64/apic.c`, `src/arch/x86_64/apic.h` | el temporizador del LAPIC de un disparo y de vuelta a periódico |
| `src/core/thread.c`, `src/core/thread.h` | `thread_proximo_despertar()`; el hilo ocioso llama al reposo sin tic (en x86_64) |
| `src/arch/x86_64/i8042.c`, `src/arch/x86_64/smp.c` | cuándo no se puede dormir sin tic |
| `src/agent/shell_apps.c` | `irq reposo on|off` y sus cifras |
| `tests/stubs_sched.c` | sustituto de `reloj_reposo_duerme` para las pruebas del planificador en el anfitrión |
| `CHANGELOG.md`, `docs/INDICE.md` | el apartado y el índice |

## Comprobado

- `make WERROR=1` (x86_64) y `make ARCH=aarch64 WERROR=1` sin avisos (en AArch64 no cambia nada).
- `make ci` completo, salvo `fault-check pantalla`, que ya fallaba antes (`docs/PARCHE_538_*`).
- La prueba de deriva de la tabla, con el PIT y con el LAPIC.
- Aplicar sobre una copia limpia del 561, `--comprobar` y `--revertir` deja los archivos idénticos.
