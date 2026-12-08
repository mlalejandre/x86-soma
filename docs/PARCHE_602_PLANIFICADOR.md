# Parche 602 — Planificador con prioridades y apropiación

<!-- SOMA_602_PLANIFICADOR -->

Sugerencia 9 de la valoración: «hoy un hilo que no cede frena a los demás; el audio y la interfaz deberían ir siempre por
delante». El planificador elegía en turno: el siguiente hilo listo de la lista, fuera el audio o un trabajo de fondo. Un programa
de ring 3 que no paraba de calcular solo soltaba la CPU al acabar su rodaja (10 ms).

## El cambio

- **Cuatro prioridades**:
  - **tiempo real**: el audio (`audiod`, `audioplay`, `micplay`, `micrec`, `hdajack`, `voz_grab`, `mediad`);
  - **interactiva**: el escritorio (`kernel_main`), las teclas, el USB, la animación, la voz que lee, la cámara;
  - **normal**: el resto;
  - **fondo**: El Minero, las descargas, el compresor, la impresión, el explorador de red, los informes…

  Se dan por el nombre del hilo al crearlo y `thread_set_prio` las cambia.
- **Elección**: entre los listos, el de más prioridad; entre iguales, el que lleva más tiempo esperando (en turno de verdad: antes
  era «el primero de la lista desde el actual», y dos hilos que se cedían el paso dejaban a los demás sin turno). Quien cede (`thread_yield`) sigue dejando pasar a
  los demás aunque tengan menos prioridad (los bucles que esperan cediendo no se quedan con la CPU).
- **Envejecimiento**: un hilo que espera sube un nivel cada 40 ms. Nadie se queda sin CPU.
- **Apropiación**: un proceso de ring 3 se desaloja **en cuanto** un hilo de audio o del escritorio tiene algo que hacer: le toca
  despertar o le han avisado (teclado, ratón, fin de una espera). Antes esperaba a que el proceso agotara su rodaja. En el núcleo,
  el cambio sigue haciéndose solo en los puntos seguros (`thread_preempt_point`): cambiar de hilo en mitad de una estructura del
  núcleo sin cerrojo la corrompería.
- `ps` muestra la prioridad de cada hilo. La orden `planificador` da los números, `planificador prueba` mide y
  `planificador clasico on|off` vuelve al de antes para comparar.

## Medido

`planificador prueba`: un hilo interactivo duerme 3 ms una y otra vez mientras un programa de Python calcula sin parar en ring 3.
Se mide cuánto tarda en volver a correr:

| | media | máxima |
|---|---|---|
| antes (en turno) | 6,9 ms | 16 ms |
| ahora (prioridades y apropiación) | 0,0 ms | 3 ms |

## Arreglos de los parches 600 y 601

- La 601 rompía la compilación de las pruebas de anfitrión que usan `web_font.c` sin `gui_font.c` (`acc_texto_hook` sin
  definir): ahora hay una definición débil en `web_font.c`.
- La 600 hacía que las pruebas del procesador de textos no enlazaran sin el módulo de impresión: las llamadas son débiles.

## Comprobado

- `tests/prueba_planificador_602.py` (nueva, QEMU): la medida de arriba; `ps` con las prioridades; el sistema sigue bien (6/6).
- `test_sched` (223/223): las de siempre, con el modo clásico idéntico al de antes, y las nuevas de prioridades, turno entre
  iguales, envejecimiento y despertar del audio. `test_mutex` (87/87).
- Las pruebas con el escritorio de verdad pasan con el planificador nuevo: accesibilidad (601), impresión (600) y
  `make test-rapido` (los grupos que habían fallado por la 600 y la 601, repetidos: sin fallos). x86_64 y aarch64 compilan sin avisos. Necesita `make`.
