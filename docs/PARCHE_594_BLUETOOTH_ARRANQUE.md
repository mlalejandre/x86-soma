# Parche 594 — Bluetooth: el arranque del firmware en el T480s

<!-- SOMA_594_BLUETOOTH_ARRANQUE -->

Gracias a `bluetooth diag` (593), en el T480s se ve que **el firmware ya se carga entero y el adaptador lo acepta**: 2.367 Secure
Send contestados por bulk (`0E 04 1F 09 FC 00`) y el resultado de la comprobación por interrupción (`FF 05 06 00…`: aceptado). Lo
que falla es el paso siguiente: tras Intel Reset no se veía el aviso de arranque, y había un fallo en cada extremo de entrada.

## El cambio

- **El modo cargador sigue hasta que el firmware ha arrancado**, como en Linux (btintel quita `INTEL_BOOTLOADER` después de
  esperar el arranque): el aviso de arranque puede llegar por bulk y, con el modo ya quitado, SOMA lo leía como un paquete ACL y
  lo tiraba. Ahora se acepta por los dos extremos.
- Se espera hasta 5 s (antes 3).
- `bluetooth diag` dice ahora si el firmware se envió y se aceptó, si se envió Intel Reset y el último evento que se vio.
- El adaptador de mentira manda ahora el aviso de arranque por bulk.

## Comprobado

- `prueba_bluetooth_589` (14/14) y `_591` (12/12) en QEMU. Falta el T480s. Necesita `make` y `make t480s-usb`.
