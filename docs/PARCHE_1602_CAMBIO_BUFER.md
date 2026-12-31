# Parche 1602: cambio de búfer, y el primer controlador de pantalla

<!-- SOMA_1602_CAMBIO_BUFER -->

Va encima del 1601. La línea de trabajo está en [GRAFICA_PLAN.md](GRAFICA_PLAN.md): es el arranque de la fase B (una interfaz de pantalla con capacidades) y la primera mitad de la D (probar esas capacidades en QEMU antes de escribirlas para la gráfica Intel).

## Para qué sirve

Hasta ahora SOMA copia cada cuadro a la misma memoria que la pantalla está enseñando. Si la pantalla la recorre a mitad de la copia, se ve medio cuadro nuevo y medio viejo. Jugando se evita esperando al barrido (885); en el escritorio no.

Con dos memorias de pantalla no hace falta esperar: el cuadro se copia en la que **no** se ve y, cuando está entero, se pide enseñarla. Es lo que hará la gráfica Intel del portátil en la fase E. Este parche pone el mecanismo y lo prueba donde todo se puede comprobar punto a punto: en la tarjeta de QEMU.

**En el portátil no cambia nada todavía.** Con la pantalla del firmware no hay controlador que ofrezca el cambio de búfer, y `fb.c` vuelca como siempre.

## Qué se ve

En QEMU (`-vga std`, la tarjeta con la que se prueba SOMA), el arranque dice:

```
Pantalla: cambio de bufer disponible (tarjeta Bochs; soma.cambio=off lo quita)
```

Y hay tres órdenes nuevas, colgadas de `pantalla`:

- `pantalla controlador`: qué controlador lleva la pantalla y cuáles de las capacidades del plan tiene (volcar zonas, esperar al barrido, cambio de búfer, puntero por hardware, aviso de retrazado, planos, escala de salida, ahorro, componer). Del cambio de búfer dice si está en uso y cuántos cuadros lleva.
- `pantalla cambio on` y `pantalla cambio off`: lo enciende o lo apaga en marcha.
- `pantalla cambio comprueba`: cuenta los puntos en los que la memoria que se ve no es el búfer de dibujo (sin contar el puntero y los destellos, que se pintan encima). Tiene que dar 0, con el cambio y sin él.

Interruptor de arranque: `soma.cambio=off`. El modo a prueba de fallos también lo quita.

## Lo que cuesta

Cada memoria se actualiza un cuadro sí y otro no, así que a cada una hay que copiarle lo de este cuadro y lo del anterior. Medido en QEMU con `escritorio banco`, con el cambio y sin él, en la misma máquina:

| Escena | Volcar, sin cambio | Volcar, con cambio |
|---|---|---|
| Ventanas quietas | 0,47 ms | 0,49 ms |
| El puntero sobre una ventana | 0,26 ms | 0,45 ms |
| Arrastrar una ventana | 1,31 ms | 1,69 ms |
| Arrastrar con transparencias | 2,54 ms | 3,00 ms |

Entre 0,2 y 0,5 ms más por cuadro cuando algo se mueve; el ritmo de fotogramas es el mismo. Son tiempos de máquina virtual: lo que importa del portátil se medirá en el portátil cuando llegue la fase E.

## Cómo está hecho

- `src/drivers/pantalla_ctl.h`: lo que un controlador de pantalla puede ofrecer a `fb.c` además de una memoria en la que copiar. Hoy, un grupo de funciones para el cambio de búfer (preparar las dos memorias, enseñar una, saber si lo pedido ya se ve, dejarlo). Las demás capacidades del plan tienen ya nombre, y sus funciones llegarán con el parche que las use.
- `src/drivers/fb_cambio.h`: las cuentas, sin tocar el sistema. Qué hay que copiar a la memoria de atrás en cada cuadro: lo que cambió en este, lo que cambió en el anterior (esa memoria no lo recibió) y los sitios donde ella tenía pintado encima el puntero o un destello. Si no se sabe (primer cuadro, o cuadros que fueron directamente a la que se ve), entera.
- `src/drivers/fb.c`: el volcado es el de siempre; lo único que cambia es a qué memoria apunta mientras dura. Entre cuadros apunta a la que se ve, así que el rescate del puntero (816) y las órdenes que leen la pantalla siguen valiendo. Los cuadros que no pasan por el volcado normal van a la que se ve, como antes: la escala de Ajustes, los filtros y la lupa de accesibilidad, un programa con la pantalla en exclusiva y las pantallas que no son de 32 bits.
- `src/arch/x86_64/pc_bochs.c`: el controlador de la tarjeta Bochs. Su memoria (16 MB en QEMU) da para dos pantallas de 1920x1080 una debajo de otra, y un registro (`Y_OFFSET`) dice desde qué línea se enseña. No cambia de modo: lee cómo está la tarjeta y, si no caben dos pantallas, dice que no y todo sigue como antes.

`fb.c` se compila también dentro del proceso del navegador y en las pruebas del anfitrión: allí esta parte no existe o no tiene controlador, y no cambia nada.

## Pruebas

- `tests/test_cambio_1602.c`: una pantalla simulada con dos memorias, un puntero y un destello. Seis mil cuadros al azar (dibujar, mover el puntero, cuadros directos, más rectángulos de los que caben) y, tras cada uno, la memoria que se ve tiene que ser el dibujo con lo de encima, punto a punto. También que con poco cambio se copie poco, y el controlador Bochs contra una tarjeta simulada (la de QEMU, una Bochs de verdad, poca memoria, otro modo).
- `tests/prueba_cambio_1602.py`, en QEMU, unos cinco minutos:
  - el arranque lo ofrece y `pantalla controlador` lo da por usado;
  - la foto de la pantalla de QEMU es **igual punto a punto** con el cambio y sin él, con dos ventanas abiertas y otra vez después del banco (solo se deja fuera la esquina del logotipo, que gira siempre);
  - `escritorio banco` entero con el cambio puesto, y `pantalla cambio comprueba` treinta veces por el camino: 0 puntos distintos todas;
  - con la escala de Ajustes (`escritorio tamano 1280x720`) pasa a volcar en la que se ve, y al volver a 1920x1080 lo recupera;
  - `pantalla rastro` (el rescate del puntero) sigue dando bien;
  - con el interruptor de arranque, ni se ofrece.

## Lo que no hace todavía

- En la tarjeta de QEMU lo pedido se ve en cuanto se escribe el registro: no hay retrazado que esperar. La espera (`listo`) está en la interfaz y se usará en la Intel.
- Un programa con la pantalla en exclusiva sigue volcando en la que se ve. Entrará cuando se pruebe con uno.
- Si SOMA se para con un pánico mientras se enseña la segunda memoria, en QEMU no afecta (el pánico sale por la consola serie). En la Intel habrá que volver a la primera antes de pintar el aviso.

## Lo siguiente

El resto de la fase D (virtio-gpu: puntero por hardware y envío por zonas) y la fase C (el escritorio por eventos). Nada de eso necesita el portátil.
