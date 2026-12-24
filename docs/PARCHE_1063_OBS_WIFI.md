# Parche 1063: observatorio: escuchar la Wi-Fi sin conectarse

<!-- SOMA_1063_OBS_WIFI -->

Va encima del 1062. El Observatorio entero está explicado en `docs/OBSERVATORIO.md`.

## Qué hace

Da al Observatorio su primera fuente: las balizas Wi-Fi. La tarjeta solo escucha; no envía sondas ni se asocia.

- `src/core/obs_radio.h`: lo que una fuente entrega (`struct obs_wifi_ev`) y su estado (`struct obs_wifi_estado`).
- `src/arch/x86_64/iwl_obs.inc` (metido en `iwl.c`): el gestor de barridos (`obs_paso`), la cola de balizas (`iwl_obs_lee`),
  `iwl_obs_pon` y `iwl_obs_estado`. Cada baliza que llega durante un barrido pasa por `obs_baliza`, que saca el BSSID, el canal y la
  intensidad de cada antena.
- Estando conectado, los barridos se espacian (4 s) para no cortar la conexión, y se pueden desactivar (`con_red`).
- Consola: `wifi observa [segundos]`.

En `iwl.c` solo se añade la llamada a `obs_baliza` y la inclusión del fragmento.

## Pruebas

`tests/test_iwl_rx_447.c` (ampliada): las balizas hasta la cola y el gestor de barridos, con el firmware simulado.

No se ha probado con la tarjeta de verdad.
