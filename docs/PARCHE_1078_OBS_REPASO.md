# SOMA_1078_OBS_REPASO: oír lo bastante a los routers de otros canales

Primera grabación en un equipo de verdad (T480s, conectado por el canal 11): los dos routers del canal 11 se oían 6 o 7 veces por
segundo; los de los demás canales, una vez cada 17 s. El recorrido pide tres medidas de cada router en cada punto y en lo que duraba
un punto llegaban una o dos: solo se habrían situado los del canal propio. El foco de la comprobación se probó en un router de ese
mismo canal y no podía notarse.

## Cambios

- `iwl_obs.inc`: se apunta en qué canales se ha oído un router. Tras un barrido entero, tres de cada cuatro miran solo esos.
- Midiendo un punto del recorrido (`iwl_obs_medir`), todos miran solo esos y se encadenan.
- El punto se da por medido cuando han acabado cinco barridos (45 s como mucho); antes, dos.
- La comprobación elige para el foco un router de otro canal que el propio, y el informe dice en cuántos canales hay routers.

## Límites

Las cifras de tiempos salen de una sola grabación; cuánto mejora en el equipo está por medir. Un router que aparezca durante un
recorrido no se ve hasta acabarlo. Un barrido de una sola escucha por canal puede perder la baliza de un router débil.

## Pruebas

`tests/test_iwl_rx_447.c` (qué barrido toca y con qué canales) y `tests/test_obs_gui.c` (el punto espera a los cinco barridos).
