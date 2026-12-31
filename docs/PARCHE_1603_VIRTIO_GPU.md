# Parche 1603: SOMA lleva la pantalla con un controlador propio (virtio-gpu)

<!-- SOMA_1603_VIRTIO_GPU -->

Va encima del 1602. La línea de trabajo está en [GRAFICA_PLAN.md](GRAFICA_PLAN.md): sigue con las fases B y D.

## Para qué sirve

Hasta ahora SOMA solo sabía pintar en una pantalla que otro le dejaba preparada: la del firmware (el portátil) o la tarjeta Bochs de QEMU, que se programa con media docena de registros. Para «otras gráficas y controladoras» hace falta lo contrario: un controlador que **ponga él el modo y la memoria**, y al que `fb.c` le diga qué ha cambiado en cada cuadro.

Este parche añade esa capacidad a la interfaz de pantalla y el primer controlador que la usa: virtio-gpu, la gráfica virtual de QEMU. Con ella SOMA arranca y se usa en una máquina **sin ninguna tarjeta VGA**.

Es el mismo camino que seguirá un controlador de la gráfica Intel cuando deje de depender de lo que prepara el firmware.

**En el portátil no cambia nada**: no tiene ese dispositivo.

## Qué se ve

En QEMU, con `-vga none -device virtio-gpu-pci` (sin VGA) o con `-vga none -device virtio-vga`:

```
Pantalla: virtio-gpu, salida 0 de 1280x800; SOMA lleva la pantalla con su controlador (soma.virtiogpu=off lo quita)
```

Y `pantalla controlador` dice:

```
pantalla controlador: virtio-gpu 2D, 1920x1080
  ...
  salida propia con envio por zonas: si (virtio-gpu 2D): 340 envios
  virtio-gpu: en marcha; imagen 1920x1080, 3722 ordenes, 1859 zonas enviadas, 0 pantallas enteras, 0 rechazadas
```

Con `-vga std`, que es como se prueba SOMA, no hay dispositivo y todo sigue igual que con el 1602.

Interruptor de arranque: `soma.virtiogpu=off`. Con virtio-vga, SOMA vuelve entonces a la parte Bochs de esa tarjeta.

## Cómo está hecho

- `src/drivers/pantalla_ctl.h`: capacidad nueva, «salida propia con envío por zonas». Dos funciones: poner un modo (devuelve la memoria de la pantalla) y enviar las zonas que han cambiado.
- `src/drivers/fb.c`: si hay un controlador así, `fb_set_mode` le pide el modo antes de mirar el firmware o la Bochs. Después de cada volcado le pasa las zonas copiadas más lo que se pinta encima (el puntero y los destellos). Con la escala de Ajustes o la lupa, la pantalla entera. El rescate del puntero envía donde estaba y donde está.
- `src/arch/x86_64/virtio_pci.c`: transporte virtio moderno (1.x) por PCI. Los controladores virtio que había (disco y red) usan el antiguo, y virtio-gpu solo existe en el moderno. Sin interrupciones: se envía y se espera la respuesta.
- `src/arch/x86_64/vg_orden.h`: las órdenes de virtio-gpu en 2D y la reducción de zonas (como mucho seis por cuadro; las demás se funden).
- `src/arch/x86_64/virtio_gpu.c`: el controlador. Crea en el anfitrión una imagen del tamaño pedido, le da memoria física seguida de SOMA y la engancha a la salida 0. Cada zona son dos órdenes: pasarla a la imagen y pedir que se vea.

Una cosa que no era evidente: la memoria de `kmalloc` no está proyectada en su dirección física, así que ni las colas ni la pantalla pueden salir de ahí. Salen de `pmm_alloc_frame` y `pmm_alloc_contig`.

Si el dispositivo deja de contestar (400 ms sin respuesta), el controlador se da por caído y no vuelve a enviar: la pantalla se queda como estaba y la consola serie sigue.

## Pruebas

- `tests/test_virtio_gpu_1603.c`: las órdenes, byte a byte como las pide la norma, y la reducción de zonas (no pierde ningún punto).
- `tests/prueba_virtio_gpu_1603.py`, en QEMU, unos tres minutos. Cuatro arranques con las mismas órdenes y el mismo reloj:
  - con `-vga std` (la referencia), con virtio-vga y con virtio-gpu-pci sin VGA: la foto de la pantalla de QEMU es **igual punto a punto** en los tres, con dos ventanas abiertas y otra vez al final (solo queda fuera la esquina del logotipo, que gira siempre);
  - ninguna orden rechazada; con la escala de Ajustes se envía la pantalla entera y al volver sigue al día;
  - el rescate del puntero da bien;
  - con el interruptor, virtio-vga va por su parte Bochs.

## Lo que cuesta

Enviar las zonas es hablar con el anfitrión y esperar su respuesta. Medido en QEMU con `escritorio banco`, contra la tarjeta de siempre sin cambio de búfer, en la misma máquina:

| Escena | Volcar, tarjeta Bochs | Volcar, virtio-gpu |
|---|---|---|
| Cinco ventanas quietas | 0,47 ms | 0,81 ms |
| El puntero sobre una ventana | 0,26 ms | 0,50 ms |
| Arrastrar una ventana | 1,31 ms | 2,00 ms |
| Arrastrar con transparencias | 2,54 ms | 3,57 ms |

Entre 0,2 y 1 ms más por cuadro; el ritmo de fotogramas es el mismo (111 por segundo arrastrando, 261 moviendo el puntero). Son tiempos de máquina virtual y no dicen nada del portátil.

## Lo que no hace todavía

- El puntero lo sigue pintando SOMA. El puntero por hardware de virtio-gpu (su segunda cola) es el paso siguiente, y con él la capacidad «puntero» de la interfaz, que es la que más se notará en la Intel.
- El cambio de búfer no se usa con este controlador: el anfitrión ya enseña cada zona entera cuando se le pide.
- Solo la salida 0 y un solo tamaño a la vez. No se lee el tamaño preferido de la ventana de QEMU: se pone el que pide el escritorio.
- En aarch64 no está: allí QEMU se prueba con otra pantalla. El transporte y el controlador son código de x86_64.
