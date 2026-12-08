# Parche 596 — Bluetooth: no tocar el adaptador mientras rearranca

<!-- SOMA_596_BLUETOOTH_REARRANQUE -->

`bluetooth diag` de la 595 en el T480s: 10 ms después de Intel Reset falla el extremo bulk con el código 4 del xHCI (error de
transacción: el adaptador no contesta, está rearrancando) y, a partir de ahí, el de interrupción falla cada 1,5 s y Read Version
no tiene respuesta.

## La causa

Al primer fallo, SOMA «recuperaba» el extremo mandando al adaptador una orden de control (CLEAR_FEATURE) **mientras rearrancaba**.
Esa orden también fallaba y dejaba parado el extremo de control (EP0), que nadie volvía a poner en marcha: desde ese momento
ninguna orden podía salir (de ahí las esperas de 1,5 s y el «sin respuesta»).

## El cambio

- **Silencio durante el rearranque**: antes de Intel Reset se marca el transporte; los extremos que fallen se dejan como estén y
  no se manda nada al adaptador.
- **Reanimar después** (400 ms): se mira el puerto (PORTSC). Si sigue activo, se ponen en marcha EP0 y los extremos que cayeron.
  Si el puerto se desactivó o el adaptador se fue (se reenumera), **se reexplora el USB** y se vuelve a encontrar.
- Luego se pregunta la versión (hasta 4 intentos): con el firmware operativo (0x23) se sigue, haya llegado o no el aviso.
- La recuperación de un extremo usa ahora una orden de control que deja EP0 útil si falla.
- `bluetooth diag` enseña el PORTSC del puerto antes y después del rearranque.

## Comprobado

- `prueba_bluetooth_589` 14/14 (con y sin aviso de arranque) y `_591` 12/12 en QEMU. Falta el T480s. Necesita `make` y
  `make t480s-usb`.
