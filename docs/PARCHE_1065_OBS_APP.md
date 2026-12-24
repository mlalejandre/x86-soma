# Parche 1065: observatorio: la aplicación

<!-- SOMA_1065_OBS_APP -->

Va encima del 1064. El Observatorio entero está explicado en `docs/OBSERVATORIO.md`.

## Qué hace

Junta el núcleo (1062) con las dos fuentes (1063 y 1064) en una aplicación.

- `src/apps/obs_srv.[ch]`: el servicio. Un hilo recoge lo que entregan la Wi-Fi y el Bluetooth, lo pasa al núcleo, guarda la agenda
  de nombres, el diario y las escenas (en `/etc/secreto/observatorio/`), y da a la ventana lo que tiene que pintar.
- `src/apps/obs_radar.[ch]`: la escala del radar (aprieta lo lejano) y sus anillos.
- `src/apps/obs_gui.[ch]`: la ventana. Radar, lista, canales, diario, escenas y opciones; la ficha de cada emisor con su gráfica.
- `src/ui/gui.c` y el menú: la entrada de la aplicación. Consola: `red observatorio` (y `demo`, `para`).

Lo que no hace: no se conecta a nada, no descifra nada y no guarda lo que se transmite; solo quién emite y con qué fuerza.

## Pruebas

`tests/test_obs_gui.c` (pinta la ventana en el anfitrión y deja capturas) y `tests/prueba_observatorio.py` (QEMU).
