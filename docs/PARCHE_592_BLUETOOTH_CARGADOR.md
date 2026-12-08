# Parche 592 — Bluetooth: el firmware en el T480s de verdad

<!-- SOMA_592_BLUETOOTH_CARGADOR -->

Primera prueba en el T480s: `bluetooth enciende` → «el adaptador rechazo la cabecera del firmware». El adaptador se encontraba y
contestaba a las primeras órdenes, pero no a la primera de carga del firmware (Secure Send).

## La causa

Con el Intel en modo cargador, las respuestas a Secure Send llegan por el extremo bulk **como eventos HCI sueltos**, igual que por
el de interrupción (así lo hace `btusb_recv_bulk_intel` en Linux). SOMA las esperaba envueltas en un paquete ACL con el manejador
`0xFC1E`: leía la cabecera del evento como si fuera de un ACL, no cuadraba y la tiraba. Sin respuesta, la orden se daba por
rechazada. El adaptador de mentira de las pruebas tenía el mismo error (lo escribí yo con la misma idea), así que las pruebas
pasaban.

## El cambio

- `bt_usb_cargador(1)` mientras se manda el firmware: lo que llega por bulk se recompone como eventos. Al terminar, vuelve a ser ACL.
- El mensaje de error dice ahora si el adaptador **no contestó** o **contestó con un estado** (y cuál), para la próxima.
- El adaptador de mentira (`tests/bt_falso_8265.py`) manda ahora las respuestas por bulk como el de verdad.

## Comprobado

- `prueba_bluetooth_589` (13/13), `_590` (12/12) y `_591` (12/12) en QEMU.
- **Falta**: probar otra vez en el T480s. Si vuelve a fallar, el mensaje dirá algo más. Necesita `make` y `make t480s-usb`.
