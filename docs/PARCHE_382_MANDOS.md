# Parche 382: mandos USB para las consolas

Las cinco consolas de **Consolas** se juegan ahora también con **mandos USB**, y hay un menú **Mandos** para ver los conectados y
elegir qué hace cada botón. Funciona en el PC (x86_64) y en la Raspberry Pi 5 (sus dos controladores USB).

## Qué mandos sirven

- **Mandos USB HID**: los genéricos, DualShock 4, DualSense, 8BitDo en modo DInput, los clones de SNES por USB, Logitech en
  modo D... Se lee su **descriptor de informe** (`src/core/mandos.c`): botones (también en matriz), ejes X, Y, Z, Rx, Ry, Rz,
  deslizador y rueda (8, 16 o 32 bits, con o sin signo), la cruceta como *hat* (con su estado nulo) o como cuatro botones,
  acelerador y freno, y los informes con identificador (solo se leen los campos del informe que llega).
- **Xbox 360** por cable (y los compatibles XInput, como los 8BitDo en modo X): formato fijo de 20 bytes.
- **Xbox One / Series** por cable: protocolo GIP; SOMA le manda el paquete de encendido (sin él no envía nada), y el botón Xbox
  llega por su informe propio.
- Hasta dos mandos a la vez (jugador 1 y jugador 2). El teclado sigue funcionando siempre como jugador 1.
- Se reconocen al enchufarlos, también con un juego en marcha (la exploración de puertos ya existente los vuelve a configurar).

## Controlador USB (`src/arch/x86_64/xhci.c`, también el de la Pi 5)

- Además del teclado y el ratón de arranque, cada interfaz HID se mira: se pide su descriptor de informe (su longitud viene ahora
  en el análisis de la configuración, `hid_len`) y, si es un mando, se configura su extremo de interrupción. Las interfaces XInput
  (FF/5D/01) y GIP (FF/47/D0) se reconocen por su clase; la de GIP lleva también su extremo de salida.
- Los informes de los mandos (hasta 64 bytes) van a `mandos_informe()`. Hasta 4 dispositivos HID a la vez (antes 2).
- La consola serie dice los mandos que encuentra (`USB: mando DualShock 4 (054C:09CC)`) y `usb`/`megadrive mandos` los listan.

## Perfiles y menú

- Cada modelo (VID:PID) tiene su **perfil**: dos controles por función (uno y su alternativo): las cuatro direcciones, los
  cuatro botones de la cara (inferior, derecho, izquierdo, superior), los gatillos L y R, Start, Select y la pausa.
- De fábrica: en los Xbox, A abajo, B a la derecha, X a la izquierda, Y arriba, LB/RB, Start, Back y el botón Xbox para la
  pausa, con la cruceta y el stick izquierdo; en los de Sony, Cruz, Círculo, Cuadrado, Triángulo, L1/R1, Options, Share y PS;
  en los clones de SNES, su disposición; en los demás, la habitual de DInput. Los ejes se comparan con su posición de reposo, así
  que los gatillos analógicos (que descansan al fondo) no cuentan como pulsados.
- Cada función hace lo que toca en cada consola: el botón inferior es B en la Super Nintendo y la NES, B en la Mega Drive y el 1
  en la Master System; los gatillos son L y R en la Super Nintendo y X y Z en la Mega Drive de 6 botones...
- **Menú Mandos** (botón en la barra de Consolas, con el número de mandos): los conectados (y qué jugador es cada uno), el mando
  en vivo (cruceta, botones, gatillos, Start y Select se encienden; los botones y el stick tal cual llegan), la tabla de
  funciones con lo que significan en la consola del juego cargado, y para cambiar un botón se pulsa su casilla y luego el control
  en el mando (Esc cancela, Supr la deja vacía; un control solo hace una función). «Intercambiar jugadores 1 y 2» y «Botones de
  fábrica». Abrirlo pone el juego en pausa.
- Se guarda solo en `/etc/mandos.conf`.

## Probado

- `test_mandos_382` (53 comprobaciones): descriptores HID (un genérico, uno como el del DualShock 4 con identificador de informe,
  uno con dos informes, ejes de 16 bits con signo y la cruceta en botones, uno con botones en matriz, un teclado que no es mando y
  descriptores rotos), los informes de Xbox 360 y Xbox One (también el del botón Xbox), conectar y desconectar, jugadores y su
  intercambio, funciones con la cruceta, el stick y los gatillos en reposo, la captura de un control nuevo, perfiles (sin
  repetidos, de fábrica, guardar y leer, líneas rotas), los de fábrica de Sony y de los clones de SNES y los nombres de cada control.
- `test_mdapp_372`: un mando Xbox 360 simulado juega a la Super Nintendo (A = B, Y = X, Start), el menú Mandos, cambiar el botón
  inferior pulsando B en el mando, el guardado en `/etc/mandos.conf`, Esc, botones de fábrica, la pausa con el botón Xbox.
- `test_xhci`: la longitud del descriptor de informe en la configuración.
- En QEMU (que no tiene mandos USB que emular): el teclado y el ratón USB siguen funcionando y una tableta USB (HID que no es mando)
  se lee y se descarta. **Falta probarlo con mandos de verdad** en el T480s y en la Raspberry Pi 5.
