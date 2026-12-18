# Parche 881 — Pruebas que no fallan por tener la máquina cargada

<!-- SOMA_881_PRUEBAS_ROBUSTAS -->

Dos pruebas en QEMU fallaban de vez en cuando con la máquina ocupada (otra compilación, otra prueba en QEMU), sin que el sistema
tuviera nada mal. Repetirlas con la máquina en reposo bastaba, pero un fallo así esconde los de verdad.

## `tools/cpu_matrix.py` (`make cpu-matrix`)

Esperaba a la línea `SSP:` y 8 s, y después hacía tres peticiones HTTP de 15 s cada una. El servidor HTTP arranca más tarde, y
QEMU sin aceleración en una máquina cargada puede no tenerlo listo a tiempo: la primera petición vencía.

Ahora la primera se reintenta hasta 60 s. Cuando responde 200, siguen las tres peticiones seguidas de siempre, que tienen que dar
200. Un pánico o una respuesta distinta siguen siendo un fallo.

## `tests/prueba_nucleos_862.py`

`cpus prueba` mide en cuántos núcleos se reparte un trabajo. Si el reparto está ocupado en ese instante (la consola también lo usa
para dibujar), el trabajo se hace en un solo núcleo y sale 1. Con la máquina cargada pasaba alguna vez: «con la consola deberían
ser 6 (1)».

Ahora cada tramo mide tres veces y cuenta el mayor reparto. Lo que se comprueba no cambia: 8 sin consola, 6 con ella (sin su
núcleo ni su hermano de hyperthreading) y 8 al pararla.

## Pruebas

- `prueba_nucleos_862.py`: bien.
- `cpu_matrix.py`: bien.
- `github_check.py` y `make test-rapido`.
