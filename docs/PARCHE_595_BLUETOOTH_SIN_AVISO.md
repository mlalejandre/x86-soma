# Parche 595 — Bluetooth: seguir aunque no llegue el aviso de arranque

<!-- SOMA_595_BLUETOOTH_SIN_AVISO -->

Con la 594, el T480s sigue sin ver el aviso de arranque del firmware tras Intel Reset, y el extremo de interrupción acumula fallos
(1 con la 593, 3 con la 594, que espera más). En Linux este mismo adaptador arranca en unos 13 ms sin desconectarse del USB.

## El cambio

- Si en 5 s no llega el aviso, **se pregunta la versión**: si el adaptador ya está en el firmware operativo (variante 0x23), se
  sigue como si hubiera avisado. Si no contesta o sigue en el cargador, el error es el de antes.
- `bluetooth diag` dice ahora **a qué milisegundo se mandó Intel Reset**, los **códigos de finalización del xHCI de los últimos
  fallos** de cada extremo y **cuándo** ocurrieron, y lo que contestó Read Version después del arranque. Con eso se sabrá si los
  fallos son del propio arranque (y se pierde el aviso entre ellos) o algo que no se recupera.
- El adaptador de mentira puede no mandar el aviso (`BT_SIN_AVISO=1`) para probar este camino.

## Comprobado

- `prueba_bluetooth_589` 14/14 con y sin aviso; `_591` 12/12. Falta el T480s. Necesita `make` y `make t480s-usb`.
