# Parche 1634: el pánico, en un código QR

<!-- SOMA_1634_QR_PANICO -->

Va encima del 1633 y cierra la tanda de diagnóstico.

Cuando no se puede guardar nada, queda la pantalla. Hasta ahora había que hacerle una foto y copiar los números a mano. Ahora, arriba a la derecha, sale un **código QR**: la cámara del móvil abre un aviso nuevo en el GitHub del proyecto, ya escrito, con la excepción, la dirección, la etapa del arranque, la pila y las últimas líneas del registro antes del fallo.

Quien lo abre lo lee antes de enviarlo. Lleva tapadas las MAC y los números de serie, como el informe (1631).

El generador (`src/core/qr.c`) está escrito para SOMA: hasta 858 octetos, sin memoria dinámica y sin llamar a nada, porque se usa con el sistema roto. Solo sale con la pantalla del firmware (el pendrive con UEFI, como en el T480s).

## Pruebas

- `tests/test_qr_1634.py`: 48 textos de todos los tamaños, leídos con ZBar, un lector independiente. Sin él se omite y queda `tests/test_qr_1634.c`.
- `tests/prueba_diag_1633.py D`, en QEMU: provoca un pánico, lee el código en una captura de la pantalla y comprueba lo que dice.
