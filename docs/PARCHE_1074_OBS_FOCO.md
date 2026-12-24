# Parche 1074: observatorio: el foco

<!-- SOMA_1074_OBS_FOCO -->

Va encima del 1073. El Observatorio entero está explicado en `docs/OBSERVATORIO.md`.

## Qué hace

- `iwl_obs_canales` (`iwl_obs.inc`): hasta ocho canales en los que centrarse. Tres de cada cuatro barridos son cortos, solo esos
  canales, y se repiten enseguida; el cuarto es entero. En `iwl.c`, la orden de barrido usa esa lista solo cuando la pide el
  Observatorio: las búsquedas para conectarse siguen siendo enteras.
- `obs_srv.c` (`foco_paso`, `en_foco`): qué emisores caen dentro de lo enfocado, en qué canales están, y cuántas medidas por segundo
  llegan de ello.
- La rejilla del movimiento (1072) cubre solo la habitación o la zona enfocada.
- En el radar, una ficha arriba a la izquierda: lo que se enfocaría al tocarla o, ya enfocado, lo que es y cómo va.

El Bluetooth ya escucha de continuo y no cambia.

## Pruebas

`tests/test_iwl_rx_447.c` (la lista de canales y el turno de barridos cortos y enteros) y `tests/test_obs_gui.c`.
