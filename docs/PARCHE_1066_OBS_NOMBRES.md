# Parche 1066: observatorio: reconocer por el nombre, y el recorrido

<!-- SOMA_1066_OBS_NOMBRES -->

Va encima del 1065. El Observatorio entero está explicado en `docs/OBSERVATORIO.md`.

## Qué hace

- **Nombres** (`SOMA_1066_OBS_NOMBRES`): el nombre que anuncia un aparato Bluetooth («iPhone de Marcos», «[TV] Samsung») se usa para
  proponer cómo llamarlo y de qué clase es (móvil, tele, altavoz…). Los aparatos que cambian de dirección cada pocos minutos se
  agrupan cuando el nombre y lo demás coinciden, para no contar uno como varios. Se puede apagar.
- **Recorrido** (`SOMA_1066_OBS_RECORRIDO`): el equipo se lleva a varios puntos y en cada uno se dice dónde está (en el plano de la
  ventana). Con las distancias desde esos puntos, cada emisor se sitúa por mínimos cuadrados, con su margen.

Está en `obs_srv.c`, `obs_gui.c` y `obs_nucleo.c` (los puntos de medida).

## Pruebas

`tests/test_obs_nucleo.c` y `tests/test_obs_gui.c`, ampliadas.
