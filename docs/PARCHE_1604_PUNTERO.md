# Parche 1604: puntero por hardware

<!-- SOMA_1604_PUNTERO -->

Va encima del 1603. La línea de trabajo está en [GRAFICA_PLAN.md](GRAFICA_PLAN.md): fases B y D.

## Para qué sirve

SOMA pinta el puntero en la memoria de la pantalla: para moverlo hay que reponer lo que tapaba y volver a pintarlo, y eso compite con el escritorio. Casi todas las gráficas saben hacerlo ellas: se les da la forma una vez y después moverlo es escribir dos números. El puntero no depende entonces de lo ocupado que esté el escritorio ni deja rastro.

Este parche añade esa capacidad a la interfaz de pantalla y la usa en el controlador de virtio-gpu del 1603. Es la misma que usará la gráfica Intel en la fase E, que es donde se notará: aquí queda hecha y comprobada la parte de SOMA.

**En el portátil y con `-vga std` no cambia nada**: ninguno de los dos tiene todavía un controlador que la ofrezca.

## Qué se ve

En QEMU con virtio-gpu, `pantalla controlador` dice:

```
  puntero por hardware: si (virtio-gpu): en uso; 501 movimientos, 1 formas, 0 veces no pudo
```

Orden nueva: `pantalla puntero on` y `pantalla puntero off`. Interruptor de arranque: `soma.puntero=off`.

## Cuándo lo sigue pintando SOMA

- Con la escala de Ajustes, los filtros de color o la lupa de accesibilidad (cambian también el puntero) y durante el logo del arranque.
- Si el controlador dice que no puede con una forma (en virtio-gpu, más de 64x64) o con un sitio (en virtio-gpu la esquina de la forma no puede salirse por arriba ni por la izquierda). Ese cuadro lo pinta SOMA y el del controlador se esconde: nunca se ven dos.

El paso de uno a otro se hace dentro del mismo volcado: lo que tapaba el puntero pintado se repone en el cuadro en que pasa a llevarlo el controlador.

## Cómo está hecho

- `src/drivers/pantalla_ctl.h`: la capacidad «puntero»: dar la forma (con su punta) y moverlo o esconderlo.
- `src/drivers/fb.c`: en cada volcado decide quién lleva el puntero. Si es el controlador, le da la forma cuando cambia (compara una suma de sus puntos, porque puede cambiar sin cambiar de sitio en memoria) y la posición, y no pinta nada. El rescate del puntero (816), que lo mueve sin esperar al escritorio, pasa a ser una orden al controlador.
- `src/arch/x86_64/virtio_gpu.c`: una imagen de 64x64 con alfa en el anfitrión y órdenes por la segunda cola de virtio-gpu.

## Pruebas

- `tests/test_puntero_1604.c`: la orden del puntero, byte a byte, y la forma de SOMA puesta en la imagen de 64x64.
- `tests/prueba_puntero_1604.py`, en QEMU, unos cuatro minutos. Dos arranques con las mismas órdenes: con `-vga std` (la referencia, donde el puntero lo pinta SOMA) y con virtio-gpu sin VGA:
  - en la foto de la pantalla de QEMU, que no incluye el puntero del anfitrión, **no está el puntero**: es igual que la de referencia salvo en el hueco del puntero;
  - la forma que QEMU ha recibido se lee como la vería un cliente VNC, con su alfa. Mezclada sobre esa foto sin puntero da, punto a punto (con 3 tonos de margen por el redondeo), el puntero que SOMA pinta en la referencia, y con la punta en el mismo sitio;
  - QEMU no se queja de ninguna orden (`-d guest_errors`);
  - con `pantalla puntero off` lo vuelve a pintar SOMA y la foto es igual que la de referencia;
  - `escritorio banco` entero con el puntero por hardware: más de 500 órdenes de mover, ninguna rechazada, y la memoria de la pantalla es el búfer de dibujo las 23 veces que se mira.
- `tests/prueba_virtio_gpu_1603.py` pasa ahora con el puntero pintado por SOMA (`opt/soma/sin_puntero`), para seguir comparando la pantalla entera.

## Lo que se gana

En QEMU, nada que se pueda medir: del ratón a la pantalla el banco da 0 ms de mediana con el puntero por hardware y sin él, porque el rescate del 816 ya lo movía enseguida. Lo que queda es la capacidad hecha y probada; la ganancia del plan (el puntero a cada refresco con el escritorio ocupado) se medirá en el portátil.

## Lo que no hace todavía

- La posición que QEMU tiene del puntero no se puede leer desde fuera: se comprueba la forma, la punta y las órdenes, no cada movimiento.
- El escritorio sigue volcando cuando solo se mueve el ratón. Con el puntero por hardware ese volcado ya no hace falta; quitarlo es parte de la fase C.
