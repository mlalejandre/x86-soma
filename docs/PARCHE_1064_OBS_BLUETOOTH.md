# Parche 1064: observatorio: escuchar el Bluetooth sin emparejarse

<!-- SOMA_1064_OBS_BLUETOOTH -->

Va encima del 1063. El Observatorio entero está explicado en `docs/OBSERVATORIO.md`.

## Qué hace

Segunda fuente del Observatorio: los anuncios de Bluetooth de baja energía.

- `src/core/bt_abi.h`: la orden de explorar en pasivo y el registro que devuelve el servicio.
- `src/user/btsvc.c`: la exploración pasiva (sin `SCAN_REQ`) y la lectura de cada anuncio: dirección, si es pública, fija al azar o
  rotatoria, intensidad, potencia dicha y nombre.
- `src/core/bt.[ch]`: `bt_obs_pon`, `bt_obs_lee` y `bt_obs_mantiene`; lo que llega del servicio se limpia antes de usarlo (es
  código de ring 3).
- Consola: `bluetooth observa [segundos]`.

## Pruebas

`tests/prueba_bluetooth_589.py` y siguientes siguen pasando; `tests/prueba_observatorio.py` arranca SOMA en QEMU con un adaptador
simulado y comprueba que los anuncios llegan.
