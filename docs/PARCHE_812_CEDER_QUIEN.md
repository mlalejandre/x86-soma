# Parche 812: `escritorio latencia` dice quién usa la CPU cuando el escritorio la cede

Marca: `SOMA_812_CEDER_QUIEN`.

## Qué pasaba

Tras dibujar un fotograma, el escritorio cede la CPU (`thread_yield`) para que corran los demás hilos. Si otro hilo de ese mismo
núcleo trabaja sin pausa, el escritorio no vuelve hasta que ese hilo llega a un punto en que suelta la CPU: mientras, ni el ratón
ni el teclado responden. Con el 811, abriendo `navegador about:blank` en QEMU, eso salía como un tramo de 29 ms dentro de «el
resto», pero sin saber de quién era.

## Qué cambia

- Los tres sitios del bucle del escritorio que cedían la CPU pasan por `her_cede()` (`src/ui/gui.c`). Lo que tarda en volver es
  una parte propia de la vuelta: «cediendo la CPU a otros hilos» (en el reparto de la vuelta más lenta del 806).
- Antes de ceder se hace una foto de los hilos (`thread_snapshot`: sus ciclos de CPU). Si el escritorio tardó en volver más que
  la vez más larga apuntada, se hace otra foto y se apunta el hilo que más ciclos sumó entre las dos (sin contar el propio
  escritorio ni los hilos `idle`).
- `escritorio latencia` añade una línea:

  `ceder la CPU tras un fotograma: N veces, de 20 ms o mas M; la mas larga X ms, el hilo que mas CPU uso mientras: web_worker (Y ms)`

  y la pone a cero, como el resto del informe.
- El tramo «ceder la CPU tras el latido» del 811 pasa a llamarse «el final del latido»: lo cedido ya se cuenta aparte.

## Límite conocido

Con varios núcleos, un hilo que trabaja en otro núcleo también suma ciclos en ese rato. Por eso se dice «el hilo que más CPU usó
mientras» y no «el que tuvo la CPU». Si el que sale corre siempre (un hilo de fondo de otro núcleo), el rato del hilo de este núcleo
será parecido al del rato cedido; si el número de ms del hilo se acerca al del rato cedido, es él.

## Coste

Una foto de los hilos por cada vez que se cede (como mucho unas 30 por segundo, unos microsegundos cada una) y otra solo cuando el
rato es el más largo hasta entonces.

## Para qué

En el equipo real: si la vuelta más lenta sale con «cediendo la CPU a otros hilos», la línea nueva dice qué hilo poner a soltar la
CPU más a menudo (`thread_preempt_point` en sus bucles largos) o qué trabajo llevar a otro núcleo.

## Prueba

`tests/test_ceder_812.py` (en `make test`): que el bucle ya no cede sin contarlo, la parte nueva de la vuelta, las dos fotos, la
elección del hilo y la línea de `escritorio latencia`.
