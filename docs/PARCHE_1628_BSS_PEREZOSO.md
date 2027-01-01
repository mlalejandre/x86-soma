# Parche 1628: las tablas grandes no gastan memoria hasta que se usan

<!-- SOMA_1628_BSS_PEREZOSO -->

Va encima del 1627. Es el primer paso de la fase de memoria.

## Qué pasaba

El núcleo llevaba 46,5 MiB de arrays a cero (`.bss`), casi todos de aplicaciones: la biblioteca de Consolas (10 MiB), la lista de la Juegoteca (9), los anillos de la red (3), los bancos de trabajo de los editores... Ocupaban su memoria desde el arranque, se abriera o no la aplicación.

Además, el gestor de memoria apartaba **96 MiB fijos** para la imagen del núcleo, midiera lo que midiera. Encoger la imagen no habría devuelto nada.

## Qué cambia

- Los arrays de más de 16 KiB de las aplicaciones, la interfaz, el agente y la red viven en una zona de direcciones propia (448 GiB) **sin memoria detrás**. La primera vez que se toca cada página de 4 KiB, el fallo de página le da una a cero. Lo que no se toca no cuesta nada.
- **No cambia ni una línea de esas aplicaciones.** Los aparta el compilador (`-mcmodel=medium`, variable `GRANDES` del `Makefile`) y los coloca el enlazador. Siguen siendo arrays estáticos, a cero y en una dirección fija.
- Lo que sobra de los 96 MiB, desde donde acaba la imagen, se reparte como la memoria normal.
- `ram -v` dice cuánto ocupan estas tablas y su máximo.

| Medido en QEMU, escritorio abierto | 1627 | 1628 |
|---|---|---|
| Memoria usada | 118,6 MiB | 79,1 MiB |
| `.bss` del núcleo | 46,5 MiB | 8,0 MiB |
| Con Consolas abierta (sin ROM) | 131,1 MiB | 94,9 MiB |

Con miles de ROM en la biblioteca, Consolas irá ocupando su tabla como antes; con cien, unos 30 KiB.

## Lo que queda fuera, a propósito

`src/core`, `src/arch`, `src/drivers`, `src/fs` y la consola (`console.c`): los usan las interrupciones, el DMA o el propio arranque y el pánico. Tampoco cambia aarch64: su compilador no tiene esta opción.

## Cómo aguanta

- **Varios núcleos.** Los secundarios también estrenan páginas mientras calculan. Cada marco se pone a cero por una página de raspado propia del núcleo y se publica con una comparación atómica; si dos llegan a la vez, gana uno y el marco del otro vuelve. El gestor de marcos (`pmm.c`) tiene ahora cerrojo: hasta ahora solo repartía el núcleo 0.
- **Sin memoria**, el fallo llega a donde siempre: se cierra esa ventana, no el sistema (221).
- **Las páginas no se devuelven** al cerrar la aplicación. Conservan su contenido, como antes.
- Si algún día se pone una **pila** en un array estático grande de esas carpetas, hay que sacarla de la zona: una interrupción no puede estrenar la página de su propia pila. Hoy no hay ninguna (las del navegador se piden con `kmalloc`).

## De paso: el código fuente de respaldo

La copia del código que va en el disco (el respaldo del módulo de arranque) ya no cabe entera, y lo que sobraba se quitaba por orden alfabético: caía el núcleo. `core/mem.c` se había quedado fuera tres veces y con este parche volvía a pasar. Ahora lo que sobra se quita de `src/apps`, y la prueba exige que del núcleo, los controladores y la interfaz no falte nada. En x86_64 caben además más archivos que antes. El módulo de arranque los sigue llevando todos.

## Presupuesto

`make size-check` falla si el `.bss` pasa de 10 MiB (`BSS_MAX`). La CI ya lo pasa, así que lo ahorrado no se pierde sin que nadie se entere.

## Pruebas

- `tests/test_perezosa_1628.c`: el reparto de lo que sobra de la imagen, con módulos y huecos por medio.
- `tests/test_perezosa_1628.py`: que el `Makefile`, el enlazador y el núcleo digan lo mismo, y que GRUB no intente cargar la zona.
- `tests/prueba_perezosa_1628.py`, en QEMU con 1, 4 y 8 núcleos: todos estrenan a la vez las mismas 256 páginas (`ram prueba`), sin una palabra mal.
- `tools/pixeles_iguales.py --todas` contra el 1627.
