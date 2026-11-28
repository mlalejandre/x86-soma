# Parche 383: mando de PS5 (DualSense) y DualShock 4

El **DualSense** (PS5, `054C:0CE6`; Edge `054C:0DF2`) y el **DualShock 4** (`054C:05C4`, `054C:09CC`, adaptador `054C:0BA0`)
se juegan en las consolas conectados por **cable USB**, con el menú **Mandos** del parche 382.

## Qué fallaba

Los dos son dispositivos **compuestos**: llevan una tarjeta de sonido (altavoz, micrófono y la toma de auriculares) en las
interfaces 0, 1 y 2, y el mando (HID) en la interfaz 3. Las de audio tienen además un **ajuste alternativo** cada una, y el
analizador de la configuración (`src/core/xhci_proto.c`) guardaba cada descriptor de interfaz, alternativos incluidos, hasta un
máximo de 4: el HID quedaba fuera y el mando no se veía. El descriptor de configuración del DualSense, además, ronda los 400
bytes y se leía con un tope de 512.

## Qué cambia

- `xhci_parse_config` solo guarda el **ajuste 0** de cada interfaz (los alternativos, con sus *endpoints* y descriptores, se
  saltan; la cámara y la red USB leen su propia configuración y no se ven afectadas).
- Caben **8 interfaces** por dispositivo (`USB_MAX_IFS`) y la configuración se lee hasta **1024 bytes**.
- **Barra de luz**: al conectar el mando, o al cambiar quién es el jugador 1 y el 2, se manda por el *endpoint* de salida el
  informe que pone la luz: azul para el jugador 1, roja para el 2 y blanca tenue sin jugador. En el DualSense (informe `0x02`)
  también se encienden los LED de jugador (uno en el centro, o dos) y se apaga la animación del arranque; en el DualShock 4
  (informe `0x05`) solo la barra. `mandos_informe_luz()` en `src/core/mandos.c`.
- El menú **Mandos** muestra «luz azul» / «luz roja» en la tarjeta de cada mando de PlayStation.

El informe del DualSense por USB (identificador 1: sticks, gatillos L2/R2 como ejes, cruceta, 15 botones) ya se leía con el
analizador HID genérico; los nombres son los del mando: Cuadrado, Cruz, Círculo, Triángulo, L1, R1, L2, R2, Create, Options,
L3, R3, PS, panel táctil y micrófono. Por defecto: Cruz = botón sur (B de Mega Drive, B de NES/SNES), Círculo = este, Options =
Start, Create = Select y **PS = pausa**.

Por Bluetooth no: SOMA no tiene pila Bluetooth para mandos.

## Pruebas

- `tests/test_mandos_382.c`: el descriptor de informe real del DualSense, un informe con stick, gatillo, cruceta y botones,
  las funciones que dan por defecto, los nombres y los informes de luz del DualSense (jugador 1 y 2) y del DualShock 4
  (63 comprobaciones).
- `tests/test_xhci.c`: una configuración como la del DualSense (audio con ajustes alternativos y el HID en la interfaz 3).
- En QEMU (que no emula mandos) el teclado, el ratón y el audio USB siguen igual. Con el mando real: el puerto serie dice
  `USB: mando DualSense (054C:0CE6)` y `megadrive mandos` lo lista.
