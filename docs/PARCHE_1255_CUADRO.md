# Parche 1255: la imagen de los Mac, del Lisa y del Apple II, siempre entera

<!-- SOMA_1255_CUADRO -->

Va encima del 1254. El plan está en [SOMA_MAC.md](SOMA_MAC.md).

## Qué arregla

SOMA MAC hacía la foto de la pantalla al acabar el rato que tocaba correr, que casi nunca coincide con el final de un cuadro. En lo que se mueve (un juego, arrastrar una ventana) podía verse media imagen nueva y media vieja.

Ahora la foto se hace justo cuando el ordenador acaba de pintar cada cuadro, como ya hacía SOMA PC. Un juego de Mac espera a ese momento para empezar a dibujar el siguiente, así que la imagen está entera.

Si nada ha cambiado, no se pasa ninguna imagen, igual que antes.

## Cómo está hecho

Las tres máquinas (`mac_maq.c`, `lisa_maq.c` y `ap_maq.c`) avisan al final de cada cuadro con `cuadro`. `src/apps/mac_motor.c` hace ahí la foto.

## Comprobado

- `test_mac_1222` y `test_apple_1243`: una foto por cuadro, y siempre en la línea que toca.
- `test_mac_app_1224`: las pantallas de los Mac, del Lisa, del Apple 1 y del Apple II salen igual.
- **Sin comprobar**: con un juego de verdad en movimiento.

## Archivos protegidos

No toca ninguno.
