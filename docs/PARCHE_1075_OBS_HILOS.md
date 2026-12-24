# Parche 1075: observatorio: que no estorbe al resto del sistema

<!-- SOMA_1075_OBS_HILOS -->

Va encima del 1074. El Observatorio entero está explicado en `docs/OBSERVATORIO.md`.

## Por qué

El núcleo solo cambia de hilo cuando un hilo cede o se duerme. Una cuenta de varios milisegundos seguida para todo lo demás, y un
cerrojo cogido mientras se escribe en disco deja esperando a la ventana.

## Qué hace (`obs_srv.c`)

- Los hilos del servicio, de preguntar y de situar en el mapa, con `PRIO_FONDO`.
- La posición del equipo, situar el resto de emisores y el mapa del movimiento se calculan sobre una copia, sin el cerrojo. Ceden la
  CPU una vez por fila de la rejilla y una vez por emisor (`obs_cede`). Al acabar, el resultado vale solo si nadie de fuera cambió
  nada entre tanto (`g_ajeno`); si no, se tira y se repite al segundo siguiente. Leer (`lkr`) no cuenta como cambio.
- Las escrituras van a una cola y se hacen al soltar el cerrojo, de una en una y en orden.
- `red observatorio carga`: procesador por segundo, cesiones, el rato más largo con el cerrojo, cuentas tiradas.

## Pruebas

`tests/test_obs_gui.c` comprueba la prioridad pedida, que se cede en cada cuenta, que un cambio a mitad tira el resultado sin
estropear nada, y que nunca se escribe en disco con el cerrojo del servicio cogido. `tests/prueba_observatorio.py` lo corre con
los hilos de verdad en QEMU.
