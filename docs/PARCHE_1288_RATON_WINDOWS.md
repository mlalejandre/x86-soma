# Parche 1288: El raton en Windows 3.x: se frenaba hasta pararse

<!-- SOMA_1288_RATON_WINDOWS -->

Va encima del 1287. El plan está en [SOMA_MAC.md](SOMA_MAC.md).

## Que pasaba

Windows 3.11 arrancaba en el 486, el raton iba bien un rato, se iba frenando y todo se paraba. Los informes del autor (`abrir somapc hilos`) ensenaron el aviso del raton (la IRQ 12) repitiendose mas de diez veces por milisegundo, uno dentro de
otro, hasta llenar la pila.

Windows 3.x corre la BIOS en modo virtual 8086 y vigila los puertos del teclado y del raton. Es el quien lee el dato de verdad; luego avisa a la BIOS, y cuando la ve leer el puerto 60h le da ese dato y da el aviso por atendido. La BIOS de SOMA PC
leia el raton desde dentro del emulador, sin instrucciones que Windows pudiera ver. El aviso se quedaba pendiente para siempre, y Windows lo repetia.

## Que cambia

- La rutina de la IRQ 12 lee el estado (64h) y el dato (60h) con instrucciones `IN`, como las BIOS de la epoca, y solo si el dato es del raton. En el 8086, que no tiene ese puerto, no.
- Con el raton PS/2 encendido, el movimiento ya no levanta ademas un aviso sin dato para la INT 33h.

## Pruebas

`tests/test_pc_raton_win_1288.c`, en el 386, el 486, el Pentium y el Pentium MMX: la BIOS en modo virtual 8086 con todos los puertos vetados y un vigilante que se queda con el dato, como Windows. Antes no veia ninguna lectura y el paquete se
perdia; ahora ve tres del estado y tres del dato, y el paquete llega entero al programa. Las demas pruebas del raton siguen bien.

**Sin comprobar con Windows 3.11**, que lo pone el autor.

## Archivos protegidos

No toca ninguno.
