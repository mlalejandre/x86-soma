# Parche 396 · Fluidez: medir antes de tocar (orden `rendimiento`)

**Hace falta `make`.** Requiere el 395.

```
python3 parche_396_rendimiento.py
python3 parche_396_rendimiento.py --comprobar
```

Para quitarlo: `python3 parche_396_rendimiento.py --revertir`.

## Por qué

Es el primer paso de fluidez de la auditoría. Para mejorar la fluidez hay que poder medirla en el portátil de verdad, con lo que
hace cada uno, y comparar antes y después de cada cambio. `tools/desk_bench.py` (153) necesita una compilación especial y QEMU;
esto va siempre en el sistema y cuesta unos ciclos por fotograma.

## La orden

```
rendimiento reiniciar      pone las medidas a cero
   ... usas el escritorio un rato ...
rendimiento
```

Ejemplo de salida:

```
Escritorio, en los ultimos 6 s:
  fotogramas: 143 (23 por segundo mientras hay movimiento) | entre fotogramas p50 42 ms, p95 78 ms, p99 111 ms, max 111 ms | lentos (mas de 50 ms): 49
  tecla o raton -> pantalla: 9 muestras | p50 5 ms, p95 28 ms, max 28 ms
```

* **Entre fotogramas**: el tiempo entre dos `fb_present` seguidos mientras hay actividad. Los intervalos de más de 1 s no
  cuentan: en reposo el escritorio no pinta, y está bien que sea así. 16 ms son 60 por segundo, y 33 ms, 30.
* **Tecla o ratón → pantalla**: desde que llega la tecla (o el ratón se mueve) hasta el siguiente fotograma. Es la sensación de
  respuesta.
* p50, p95 y p99: la mitad, el 95 % y el 99 % de los fotogramas tardan eso o menos. Los tirones se ven en p99 y en «lentos».

Un agente también puede usarla (solo lee). Con ella se le puede pedir: «mide la fluidez mientras abro el navegador».

## Archivos

* `src/core/medidas.c` y `medidas.h` (nuevos): histograma de 1 ms hasta 200 ms, percentiles y el informe.
* `src/drivers/fb.c`: la medida en `fb_present` (no en el proceso del navegador, que compila `fb.c` y no pinta la pantalla).
* `src/ui/console.c` y `src/drivers/mouse.c`: marcan la llegada de la tecla y del movimiento del ratón.
* `src/agent/shell.c` y `shell_seguridad.c`: la orden.

## Pruebas

* `tests/test_medidas_396.c` (26 comprobaciones, en `make test`): percentiles exactos de 1..100 ms, el máximo real por encima del
  último cubo, «lentos», el informe y que no se sale del búfer.
* En QEMU: `escritorio prueba 2` y diez pulsaciones reales de teclado PS/2 (`sendkey` del monitor) dan las cifras de arriba.
* `make ci`, las dos arquitecturas con `-Werror` (gcc 12, 13 y 14), `boot-smoke`, `sbx-check`, `soak-check`, `idle-check` (la
  medida no gasta en reposo) y `fault-check`.
