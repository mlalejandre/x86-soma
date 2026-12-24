# Parche 1067: observatorio: preguntar a un emisor, y los lugares

<!-- SOMA_1067_OBS_PREGUNTA -->

Va encima del 1066. El Observatorio entero está explicado en `docs/OBSERVATORIO.md`.

## Qué hace

- **Preguntar** (`SOMA_1067_OBS_PREGUNTA`): desde la ficha de un emisor Bluetooth, una conexión corta lee las características que
  el aparato publica sin emparejarse (nombre, fabricante, modelo, batería). Solo con el botón, uno cada vez, y la ficha avisa de que
  es una pregunta y no una escucha. No se intenta con lo que pide emparejarse.
- **Lugares** (`SOMA_1067_OBS_LUGARES`): una escena con nombre pasa a ser un lugar. El programa aprende qué emisores son de ese
  sitio y con qué intensidad se oyen; al volver lo reconoce solo y marca lo que ha cambiado.

Está en `obs_srv.c` (un hilo aparte para la pregunta, para no parar la escucha) y `obs_gui.c`.

## Pruebas

`tests/test_obs_gui.c`, ampliada, con un Bluetooth de mentira que responde.
