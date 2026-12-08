# Parche 590 — Bluetooth (2): ratones y teclados de bajo consumo

<!-- SOMA_590_BLUETOOTH_LE -->

Segunda parte del Bluetooth: **emparejar y usar ratones y teclados Bluetooth de bajo consumo (LE)**, que son casi todos los de
ahora. Se reconectan solos al encenderlos.

## El cambio

- **Orden `bluetooth empareja <n o dirección>`**: el número de la última búsqueda o la dirección (`AA:BB:CC:DD:EE:FF`). Conecta,
  empareja, cifra el enlace y monta el teclado o el ratón. **`bluetooth olvida <n o dirección>`** lo quita. `bluetooth` dice los
  vinculados, si están conectados y cuántos informes han llegado.
- **En el proceso aislado `btsvc`** (todo lo que llega por radio):
  - conexión LE como central (acepta los parámetros que pida el dispositivo, por L2CAP o por el controlador);
  - **emparejamiento SMP «legacy» sin código** (Just Works): c1/s1 de la especificación, comprobados con sus vectores; el enlace
    se cifra con la STK y el dispositivo reparte su clave (LTK, EDIV, Rand) para las siguientes veces;
  - **GATT**: busca el servicio HID, lee su Report Map (que suele pedir cifrado), los Report Reference y activa las notificaciones
    de los informes de entrada; contesta «no hay nada» a quien pregunte por nuestro propio GATT;
  - cada informe se convierte en un movimiento (el analizador de Report Map del ratón USB, `hid_proto.c`) o en un informe de
    teclado «boot» (nuevo `bt_kbd_map_parse`, que vale también para teclados sin byte reservado o con Report ID);
  - **reconexión**: los vinculados van a la lista blanca del adaptador, que conecta en cuanto el dispositivo se anuncia; se cifra
    con la LTK guardada y se vuelve a montar el HID.
- **En el núcleo** solo se comprueba y se usa lo que devuelve el proceso: cada movimiento se acota y va a `mouse_inject`; cada
  informe de teclado pasa por el mismo `hid_kbd_diff` que el teclado USB (y la misma repetición de teclas). Los vinculados, con su
  clave, se guardan en `/etc/secreto/bluetooth.conf` (como todo `/etc/secreto/`, los agentes no lo leen y no se exporta).
- Lo que **aún no**: dispositivos que solo aceptan «LE Secure Connections» o piden un código de 6 cifras (se dirá que no aceptó
  el emparejamiento), direcciones privadas que cambian (IRK) y los clásicos (BR/EDR). Van en las siguientes partes.

## Comprobado

- `tests/test_bt_590.c` (nueva, anfitrión): c1 y s1 con los vectores de la especificación (Core, Vol 3, Parte H, 2.2.3 y 2.2.4);
  Report Map de un teclado boot, uno con Report ID sin byte reservado y uno combinado con ratón; datos basura.
- `tests/prueba_bluetooth_590.py` (nueva, QEMU): el Intel 8265 de mentira lleva ahora un ratón LE (`RatonLE`: SMP de respondedor
  con su propio c1/s1 en Python, comprobado con los mismos vectores, y un GATT con el servicio HID y el Report Map protegido). Se
  busca, se empareja (cifrado con la STK), llegan los informes al ratón del sistema, el ratón se va y vuelve solo, se cifra con la
  LTK guardada, vuelven los informes y olvidarlo lo quita. 12 de 12.
- `tests/prueba_bluetooth_589.py` sigue 13 de 13. x86_64 y aarch64 compilan sin avisos.
- Como en la 589: **falta probarlo con un ratón o teclado de verdad en el T480s**. Necesita `make`.
