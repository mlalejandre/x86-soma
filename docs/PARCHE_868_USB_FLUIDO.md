# Parche 868 — Escribir en el pendrive sin parar el sistema

<!-- SOMA_868_USB_FLUIDO -->

Escribir mucho en el pendrive del que arranca SOMA (grabar la pantalla, exportar un montaje, copiar archivos grandes a Mi unidad)
ralentizaba todo el sistema mientras duraba la escritura.

## Lo que pasaba

En x86_64 (y en la Raspberry), los hilos del núcleo no se desalojan solos: un hilo cede la CPU cuando se duerme, cuando espera o
cuando pasa por `thread_preempt_point()`. Esta función cede si se le acabó la rodaja de 10 ms o si ha despertado un hilo
interactivo, como el del escritorio (PARCHE 072, SOMA_602).

El controlador USB (`xhci.c`) espera cada transferencia del almacenamiento (`msc_stage` → `wait_event`) dando vueltas con `pause`,
**sin ceder nunca**. Una transferencia de 64 KiB a un pendrive de flash tarda desde unos milisegundos hasta cientos, cuando el
pendrive hace su limpieza interna, y más con `SYNCHRONIZE CACHE`. Durante todo ese tiempo el hilo que escribía se quedaba con el
núcleo 0, que es el que pinta el escritorio, atiende el teclado y ejecuta los procesos.

Medido en QEMU con `planificador usb` (un pendrive de SOMA en xHCI, cuyo USB es mucho más rápido que un pendrive real):

| Escritura en Mi unidad | Retraso máximo de un hilo interactivo, antes | Con el 868 |
|---|---|---|
| 32 MiB | 241 ms (toda la escritura) | 19 ms |
| 128 MiB | 1110 ms | 19 ms |

Antes, el hilo interactivo no podía despertar hasta que acababa la escritura entera, y en el ThinkPad, con un pendrive real, eso
son segundos. Con el 868, la escritura incluso fue más rápida en QEMU: 128 MiB en 0,79 s (166 MB/s).

## Qué cambia

- **La espera de las transferencias del almacenamiento cede la CPU** (`wait_event_c` con `cede = 1`, solo en `msc_stage`): en cada
  vuelta llama a `thread_preempt_point()`. Así cede al acabar la rodaja o en cuanto despierta un hilo interactivo, y si no hay nada
  más que hacer sigue esperando como antes. Solo cede con las interrupciones activas (`xhci_puede_ceder`, en `xhci_arch.h` de cada
  arquitectura): nunca dentro de una interrupción ni con `irq_save` tomado. Antes de que arranquen los hilos,
  `thread_preempt_point` no hace nada. Los eventos que lleguen mientras tanto los guarda `ev_pump` en la bandeja (también lo llama el
  hilo `usbd`), y la espera los recoge al volver. Las demás esperas del controlador (órdenes, ratón, red USB, Bluetooth) no
  cambian.
- **`msc_toma` espera en vez de fallar**: como ahora una transferencia en curso puede ceder la CPU, otro hilo puede llegar con el
  cerrojo del almacenamiento tomado (por ejemplo, el escritorio leyendo un archivo mientras se graba). Antes eso no podía pasar y
  `msc_toma` fallaba al instante; ahora espera durmiendo 1 ms cada vez (hasta 15 s) para que el que lo tiene avance. Sin poder
  ceder, o durante una reexploración del USB, falla como antes.
- **`planificador usb [MiB]`**: la medida de la tabla. Un hilo normal escribe un archivo de prueba en Mi unidad (32 MiB por
  defecto; lo borra al acabar) mientras un hilo interactivo duerme 3 ms una y otra vez y mide cuánto llega tarde. Dice la
  velocidad, el retraso medio y máximo, y cuántas rodajas se cedieron.

## Pruebas

- `tests/prueba_usb_fluido_868.py [imagen] [MiB]` (QEMU con xHCI y un pendrive de SOMA): la escritura termina bien y el retraso
  máximo del hilo interactivo no pasa de 60 ms. Con la imagen del 867: 241 ms con 32 MiB y 1110 ms con 128 MiB (falla). Con la
  del 868: 19 ms en los dos casos.
- `tests/prueba_grabacion_616.py` (grabar la pantalla a 1080p en el pendrive) y `tests/prueba_archivos_768.py`: siguen bien.
  `prueba_grabacion_616` ignoraba ya el aviso `non monotonically increasing dts` de la salida nula de ffmpeg, pero no la línea
  «Last message repeated N times» que ffmpeg pone a veces detrás, y fallaba de vez en cuando por eso (también con el 867). Ahora
  la ignora también: si el mensaje repetido fuera un error de verdad, ya estaría en la lista.
- `make test`, `make ci-nucleo` y `github_check.py`.

## En el ThinkPad

```
planificador usb 256
```

Compara el retraso máximo con el de una imagen anterior. Mientras escribe, el ratón y las ventanas deben seguir respondiendo.
