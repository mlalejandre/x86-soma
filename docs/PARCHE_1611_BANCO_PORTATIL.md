# Parche 1611: el banco y la sonda, corregidos con lo visto en el T480s

<!-- SOMA_1611_BANCO_PORTATIL -->

Va encima del 1610. Los dos fallos son del 1600 y el 1601, y salieron al pasarlos por primera vez en el portátil.

## El banco no arrastraba la ventana

En las escenas 5 y 7 la ventana se movió 0 puntos en tres de las cuatro veces, y en la otra el banco agarró una ventana distinta. **Esas cifras no valen.**

El banco mueve el ratón en puntos de pantalla, pero el sistema los multiplicaba por la velocidad del puntero de Ajustes. Con una velocidad distinta del 100 %, el puntero no llegaba a la barra de título. En QEMU la velocidad es siempre la de fábrica, y por eso no se vio.

- Los movimientos del banco ya no se multiplican (`mouse_inject_puntos`). Los de las personas, igual que antes.
- Si la ventana no sigue al puntero, el informe avisa de que las cifras de esa escena no valen.
- La cabecera del informe dice la velocidad del puntero.
- `escritorio raton velocidad N` la cambia sin guardarla, para las pruebas.

## La sonda no encontraba la superficie del panel

En el T480s el firmware pone la imagen en la dirección 0 de la tabla de la gráfica, y la sonda tomaba el 0 por «no la encuentro». Ya no.

Además cuenta cuántas entradas de la tabla están puestas y cuántas van seguidas desde la primera. Hace falta para el cambio de búfer: dice si cabe una segunda pantalla sin tocar la tabla.

## Lo medido en el portátil

Está en [GRAFICA_T480S.md](GRAFICA_T480S.md).

## Pruebas

- `tests/prueba_velocidad_1611.py`, en QEMU: con la velocidad al 100, 150 y 60 %, una ventana llevada a un sitio acaba en ese sitio. Con el código de antes, al 150 y al 60 % se queda en otro.
- `tests/test_gpu_sonda_1600.c`: el caso de la dirección 0 y la cuenta de entradas.
