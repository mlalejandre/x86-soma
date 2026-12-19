# Parche 908 — Issues #5 y #6: el móvil por USB (anclaje de Android)

<!-- SOMA_908_ISSUES -->

Dos issues de GitHub de Delga-bit (HP Stream 14 con un Redmi 8A y LineageOS 21), con la causa bien localizada en
`src/arch/x86_64/xhci.c`. Gracias por el detalle.

## Issue #6: usb0 sale «sin conexión» aunque funciona

El controlador RNDIS preguntaba el estado del enlace (`OID_GEN_MEDIA_CONNECT_STATUS`) **una sola vez** al empezar y, si el móvil decía
«desconectado», dejaba usb0 sin enlace para siempre: los avisos del dispositivo (`REMOTE_NDIS_INDICATE_STATUS_MSG`) se tiraban y no
se volvía a preguntar. El gestor de red se saltaba usb0 y no pedía DHCP, aunque forzándolo a mano funcionaba.

- Android dice a menudo «desconectado» al empezar el anclaje aunque funcione. Como hace `rndis_host` de Linux, ya no se le hace caso:
  el enlace se da por bueno y el gestor de red pide DHCP (si de verdad no hay conexión, DHCP no contesta). Al arrancar se dice
  «interfaz usb0 lista (el dispositivo dice que no tiene conexion; se prueba igual)».
- Los avisos de enlace ya no se tiran: `RNDIS_STATUS_MEDIA_CONNECT` lo sube y `RNDIS_STATUS_MEDIA_DISCONNECT` lo baja
  (`rndis_indicate_link`, en `usbnet_proto.c`, puro y con su prueba).

## Issue #5: pasar el móvil a anclaje sin desenchufarlo no se detecta

`usbmon_main` miraba cada 250 ms el bit de «hay algo conectado» (CCS) de cada puerto. Al pasar a anclaje, el móvil se desconecta y
vuelve a conectarse solo en unos milisegundos, así que entre dos miradas el puerto seguía con algo conectado y no se reexploraba.

- El puerto lo apunta aunque dure poco: el bit **CSC** (cambio en la conexión) de `PORTSC`. Si está a 1 en algún puerto raíz, se
  limpia (escribiendo solo ese bit, sin tocar PED ni los demás) y cuenta como un cambio: medio segundo después, se reexplora.
- En los hubs, lo mismo con `C_PORT_CONNECTION` del estado de cada puerto (se limpia con `CLEAR_FEATURE`).
- Los de antes de empezar a vigilar y los que provoca la propia reexploración no cuentan.

## Comprobado

`tests/test_usb_908.c` (7): avisos de conexión y desconexión, otros avisos que no tocan el enlace, una respuesta que no es un aviso
y mensajes cortos o con un largo que no cuadra. La parte del controlador (CSC) necesita un móvil de verdad: QEMU no simula el
cambio de modo de un dispositivo sin desconectarlo.
