# Parche 405 · Fluidez: un programa en segundo plano ya no congela la pantalla

**Hace falta `make`.** Requiere el 404.

```
python3 parche_405_hilos_justos.py
python3 parche_405_hilos_justos.py --comprobar
```

## El fallo: en x86_64 nadie levantaba la bandera del reparto

El núcleo reparte la CPU de forma **cooperativa** (072): un hilo solo la cede en puntos seguros que llaman a
`thread_preempt_point()`. Ahí se cambia de hilo si el reloj ha levantado `sched_need_resched` (cada `SCHED_SLICE_MS`,
10 ms). El 098 puso uno de esos puntos en la máquina de SOMA-LANG («un programa sin pausas no congela el sistema»), cada
4096 instrucciones, y hay otro al principio del bucle del terminal.

Pero `sched_need_resched` solo lo levantaba el reloj de **aarch64** (`gic.c`). El de **x86_64** (`irq_dispatch` en `idt.c`)
no lo hacía, así que en el T480s y en QEMU esos puntos no hacían nada: un bucle en un hilo de ring 0 se quedaba con la CPU
hasta terminar, y el escritorio, el ratón y el teclado esperaban.

Ahora el reloj de x86_64 lo levanta igual que el de aarch64: una línea en `idt.c`.

### Medida (QEMU, 1 núcleo)

Programa de SOMA-LANG con un bucle de 4 millones de vueltas, lanzado en segundo plano con `spawn run`, con el ratón
moviéndose sin parar:

| | antes | después |
|---|---|---|
| fotogramas del escritorio | 73 en 12 s | 951 en 16 s |
| movimientos del ratón atendidos | 35 | 498 |
| ratón → pantalla (máx.) | — | 1 ms |

El programa termina con el mismo resultado.

## También en el motor matemático

El motor de la Calculadora, la hoja de cálculo y `calc` puede tardar hasta 20 s en un cálculo (su límite de tiempo, del 374).
Durante el cálculo solo miraba ese límite (`mt_vigila`, cada 1024 pasos) y no soltaba la CPU. Ahora `mt_vigila` llama también
a `thread_preempt_point()`, salvo en las pruebas del anfitrión, que no tienen hilos del núcleo.
Es preventivo: no he conseguido en QEMU un cálculo que tarde lo bastante (una factorización de dos primos de 10⁹ acaba
enseguida), pero es el mismo mecanismo que arregla lo del SOMA-LANG y no cuesta nada.

## Además: el escritorio ya no duerme a ciegas

Hay dos sitios donde el escritorio duerme para dejar la CPU a otros hilos (190): tras cada fotograma del navegador mientras
la página carga (el triple de lo que costó, hasta 150 ms) y tras un fotograma que no cabe en su periodo (404). Dormía con
`thread_sleep` entero: en ese rato no se movía el puntero ni aparecía lo que se escribía.

Ahora usa `her_duerme_atento`: duerme en tramos de 2 ms y se despierta en cuanto hay una tecla (`kgetc_ready`), un evento
de teclado o movimiento del ratón sin leer. Para eso hay dos funciones nuevas que miran sin consumir: `mouse_pendiente()`
(`mouse.c`) e `i8042_aux_pending()` (`i8042.c`). Si nadie toca nada, duerme lo mismo que antes y la página carga igual de
rápido.
