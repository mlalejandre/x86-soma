# Parche 874 — Python en su propio núcleo

<!-- SOMA_874_PYTHON_NUCLEO -->

El último programa de ring 3 que calcula mucho y aún corría en el núcleo 0: **Python** (la orden `python` y los programas del
escritorio que la usan). Lo lanza `usermode_exec_caps`, genérica, así que hay una variante que pide núcleo propio,
`usermode_exec_caps_np`. La usan solo las dos formas de lanzar Python (`shell_procesos.c`). Las condiciones son las del 871: 4
núcleos o más en marcha y 2 núcleos físicos libres aparte.

## Cuánto se nota

`planificador prueba` mide el retraso al despertar de un hilo interactivo (duerme 3 ms una y otra vez) mientras un programa de
Python acapara la CPU, con el planificador clásico (en turno) y con el de prioridades del 602. En QEMU con 4 núcleos:

| | Clásico: media / máxima | Prioridades: media / máxima |
|---|---|---|
| Python en el núcleo 0 (873) | 6,9 ms / 9 ms | 0,0 ms / 11 ms |
| Python en su propio núcleo (874) | 0,0 ms / 2 ms | 0,0 ms / 2 ms |

El escritorio ya no tiene que quitarle turnos a un programa: cada uno tiene su núcleo. Con menos de 4 núcleos, o sin núcleos
físicos de sobra, todo sigue como antes. `planificador prueba` sigue sirviendo para comparar los dos planificadores con
`soma.nucleo_propio=no`.

## Pruebas

- La comparación de la tabla (`planificador prueba` en QEMU con 4 núcleos, imágenes del 873 y del 874): Python dice «núcleo
  propio 1».
- `tests/prueba_progz_314.py` (python, js y cc, dos veces) y `tests/prueba_programas_643.py`, con 4 núcleos: bien.
- `make test`, `make ci-nucleo` y `github_check.py`.
