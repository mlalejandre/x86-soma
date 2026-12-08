# Parche 589 — Bluetooth (1): encender y buscar

<!-- SOMA_589_BLUETOOTH -->

Sexta sugerencia de la valoración del sistema (la primera de prioridad media): **Bluetooth**. Es grande, así que va por partes.
Esta primera pone en marcha el adaptador del T480s (Intel 8265, USB `8087:0a2b`) o cualquier adaptador USB estándar y busca los
dispositivos cercanos. Las siguientes: emparejar y usar ratones y teclados (primero de bajo consumo, luego clásicos) y después
auriculares (A2DP con SBC).

## El cambio

- **Transporte USB** (`src/arch/x86_64/xhci_bt.inc`, dentro del controlador xHCI): reconoce la interfaz de clase E0/01/01 (o la
  del Intel), configura sus tres extremos (eventos por interrupción, datos ACL por el par bulk) y manda las órdenes HCI por el de
  control. Los eventos y los ACL se recomponen por su cabecera (un TRB por paquete USB). Con el Intel en modo cargador, las órdenes
  Secure Send van por bulk y sus respuestas vuelven por bulk dentro de un ACL con el manejador `0xFC1E`, como en Linux.
- **Firmware del Intel 8265**: `firmware/ibt-12-16.sfi` y `.ddc`, de linux-firmware (licencia de Intel que permite redistribuirlo:
  `firmware/LICENCE.ibt_firmware`). GRUB los carga como módulos (ISO y pendrive del T480s). El núcleo los manda como btintel de
  Linux: Read Version; en el cargador, Read Boot Params, la cabecera, la clave y la firma, el resto en trozos múltiplos de 4 bytes;
  espera el resultado de la comprobación, arranca con el parámetro de arranque del propio firmware y manda la configuración DDC.
  Se hace en el núcleo porque es hablar con el adaptador (no con nada que llegue por radio) y son unas 2.300 órdenes seguidas: desde
  un proceso, cada vuelta pasaría por el planificador. Del adaptador solo se mira el código de evento, la orden y el estado.
- **La pila, en ring 3**: `btsvc`, un proceso mientras el Bluetooth está encendido (solo puede dormir, saber la hora del sistema y
  esperar un aviso). Pone en marcha el adaptador (reinicio, versión, dirección, máscaras de eventos, modo de búsqueda con resultados
  extendidos, LE) y busca: dispositivos clásicos (Inquiry; si no traen nombre, se les pregunta) y de bajo consumo (exploración LE
  activa: anuncios y respuestas). **Todo lo que llega por radio se analiza allí.** El núcleo solo mueve paquetes (un hilo `bt`,
  que en reposo despierta 50 veces por segundo y con tráfico va al momento) y comprueba la lista que devuelve el proceso: los
  nombres se dejan en UTF-8 válido y sin caracteres de control.
- **Orden `bluetooth`**: `bluetooth` (estado: adaptador, dirección, versión, firmware, paquetes), `bluetooth enciende`,
  `bluetooth apaga`, `bluetooth buscar [segundos]` (lista con nombre, tipo —auriculares, teclado, ratón, teléfono…— e
  intensidad). Se recuerda en `/etc/bluetooth.conf`; **por defecto, apagado** (sin hilo ni proceso).

## Comprobado

- `tests/bt_falso_8265.py` (nuevo): un Intel 8265 de mentira que QEMU ve por usbredir (`-device usb-redir`), con descriptores de
  verdad. Empieza en el cargador y comprueba cada byte del firmware que recibe contra `ibt-12-16.sfi`, que el Secure Send llegue
  por bulk y el parámetro de arranque; después contesta a la puesta en marcha y, al buscar, da unos auriculares (nombre en el EIR),
  un teclado sin nombre (se pide), un ratón LE, un nombre con caracteres de control y UTF-8 roto y un informe LE malformado.
- `tests/prueba_bluetooth_589.py` (nueva, QEMU): 13 de 13. El firmware se carga en medio segundo.
- `tests/prueba_compresor_588.py` (disco USB) sigue bien. x86_64 y aarch64 compilan sin avisos.
- **Falta probarlo en el T480s de verdad**: el adaptador falso sigue lo que hace Linux, pero el real puede diferir. Si algo falla,
  `bluetooth` dice el último paso y la consola serie el motivo.
- Necesita `make` (y `make t480s` / `make t480s-usb` para que el firmware vaya en la imagen).
