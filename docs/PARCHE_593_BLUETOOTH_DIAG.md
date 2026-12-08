# Parche 593 — Bluetooth: `bluetooth diag`

<!-- SOMA_593_BLUETOOTH_DIAG -->

Con la 592 el T480s seguía diciendo «el adaptador rechazo la cabecera del firmware». Para no seguir a ciegas: **`bluetooth diag`**
cuenta lo que pasó.

## Qué enseña

- Lo que contestó el adaptador a **Read Version** y a **Read Boot Params** (si llegó a contestar: con eso se sabe si el control y
  el extremo de interrupción funcionan y qué variante de chip y de firmware dice tener).
- Si el primer **Secure Send** no tuvo respuesta o la tuvo con un estado, y el último evento que se vio.
- El USB: velocidad, los tres extremos (dirección, tamaño de paquete, intervalo y su contexto en el xHCI), cuántos trozos y bytes
  han llegado por interrupción y por bulk (y cuántas transferencias fallaron), cómo terminó el último envío por bulk (código de
  finalización del xHCI y bytes que no salieron), contadores y si está en modo cargador.
- Los últimos 6 trozos recibidos, con su origen (`I` interrupción, `B` bulk) y sus primeros 20 bytes.

Si `bluetooth enciende` falla, lo recuerda. Nada más cambia.

## Comprobado

- `prueba_bluetooth_589` (14/14, con una comprobación nueva de `bluetooth diag`). Necesita `make` y `make t480s-usb`.
