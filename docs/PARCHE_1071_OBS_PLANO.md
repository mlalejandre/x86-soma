# Parche 1071: observatorio: el plano de la casa

<!-- SOMA_1071_OBS_PLANO -->

Va encima del 1070. El Observatorio entero está explicado en `docs/OBSERVATORIO.md`.

## Qué hace

- `src/apps/obs_hab.h`: una habitación es un polígono de 3 a 8 esquinas con su nombre y su piso. Área, centro, estar dentro, a
  cuánto queda la pared, y guardar y leer en texto (lo que no vale se salta).
- `src/apps/obs_casa.inc` (metido en `obs_gui.c`): la vista. Cuadrícula de 1 m, arrastrar para mover, dibujar de esquina a esquina,
  mover una pared sin torcerla, mover una esquina, mover la habitación entera, repetirla en el piso de arriba o de abajo.
- `obs_srv.c`: el plano se guarda con cada lugar (`casa_N.txt`), y de cada emisor situado se dice en qué habitación cae.
- La esfera dibuja las paredes de cada piso; se pueden ocultar.
- El piso elegido en la lista filtra de verdad (antes solo atenuaba).

El plano no entra en ningún cálculo: es un dibujo sobre los mismos ejes que la posición.

## Pruebas

`tests/test_obs_hab.c` (áreas y estar dentro contra otro método, archivos rotos) y `tests/test_obs_gui.c`.
