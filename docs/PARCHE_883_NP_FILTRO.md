# Parche 883 — El núcleo propio respeta el filtro de llamadas del proceso

<!-- SOMA_883_NP_LOCAL -->

Un proceso con núcleo propio (871) hace casi todas sus llamadas al sistema a través del núcleo 0, que les aplica el filtro del
proceso (`sysmask`). Dos llamadas se contestaban directamente en su núcleo: la hora (`SYS_UPTIME_MS`) y ceder (`SYS_YIELD`). Esas
dos se contestaban **aunque el filtro no las permitiera**.

Un proceso aislado (los servicios de `sandbox.c` solo pueden salir) moría al pedir la hora en el núcleo 0, pero no en su núcleo
propio. Así que el filtro dependía de dónde corriera el proceso.

## El arreglo

- `smp_np_start` recibe qué llamadas puede contestar el núcleo propio: las dos de siempre, pero solo si el filtro del proceso las
  permite (`np_local`, en su `ujob`). Las demás van al núcleo 0 como cualquier otra llamada, y allí el filtro decide: el proceso
  muere (aislado) o recibe ENOSYS (normal).
- Hay contadores nuevos de llamadas contestadas en su núcleo y reenviadas al núcleo 0 (`smp_np_cuentas`), para las pruebas.

## Lo que se probó y se dejó fuera: dormir en su núcleo

La idea era que `SYS_SLEEP` también se hiciera en el núcleo propio, con MWAIT sobre el reloj del núcleo 0, en vez de ir al núcleo
0. Se programó y funcionaba en QEMU, pero **sin MWAIT**: QEMU no lo ofrece y SOMA no lo usa bajo un hipervisor. Para probar el
camino con MWAIT se forzó su uso en QEMU. Así fallan también, **sin este parche**, dos pruebas del núcleo propio (la TLB del 878 y
el plazo): probablemente porque QEMU sin aceleración trata MWAIT como una instrucción vacía.

No se podía comprobar el camino que usaría el portátil, y si fallara colgaría el vídeo y el navegador, que tienen núcleo propio.
Por eso se quitó: dormir sigue yendo al núcleo 0. Queda pendiente para cuando se pueda probar en el equipo real.

## Pruebas

`sbx test` con 4 núcleos (`make sbx-check-np`), en el bloque del núcleo propio:

- **pedir la hora sin la capacidad:** muere DENIED (antes contestaba);
- **dormir 50 × 2 ms con la capacidad:** dura lo pedido (~100 ms) y la hora se contesta en su núcleo.

También `make ci-nucleo`, `github_check.py` y `make test-rapido`.
