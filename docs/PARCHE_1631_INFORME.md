# Parche 1631: un informe de arranque que sirva para arreglar un equipo ajeno

<!-- SOMA_1631_INFORME -->

Va encima del 1630. Es el primero de la tanda de diagnóstico (1631 a 1634).

## Qué faltaba en `INFORME.TXT`

- **El principio del registro.** Solo llevaba los últimos 96 KiB, y lo primero que se pierde es la detección del hardware. Ahora va entero y, si no cabe, el principio y el final, diciendo cuánto falta.
- **Datos para empezar un driver**: la configuración PCI (256 octetos) de cada dispositivo que SOMA no maneja, el mapa de memoria del firmware, los dispositivos USB con sus interfaces, los dispositivos ACPI, los núcleos, la red y la memoria.

## Lo que no debe salir de casa

El informe está pensado para colgarlo en GitHub. Ya quitaba las líneas con claves. Ahora además tapa con asteriscos:

- los nombres de las redes WiFi (guardadas, oídas y la de ahora) y de los aparatos Bluetooth;
- los números de serie y UUID;
- la segunda mitad de cada dirección MAC. La primera es el fabricante, que sí ayuda.

## Un fallo que ha salido al probarlo

Escribir `usb` en la Terminal reiniciaba el controlador USB si no había un teclado o un ratón USB conectados, **aunque SOMA hubiera arrancado de un pendrive**: el disco del sistema dejaba de responder unos segundos. En el T480s pasa con su teclado interno. Ahora enseña la última exploración; `usb rescan` sigue explorando de nuevo.

## Coste

Se genera en segundo plano seis segundos después de llegar al escritorio, como antes. No cambia el arranque.

## Pruebas

`tests/test_informe_1631.c`: que tape lo que debe y nada más (ni direcciones PCI, ni versiones, ni «puerto serie»), y que el recorte del registro no se salga de su sitio con ningún tamaño.
