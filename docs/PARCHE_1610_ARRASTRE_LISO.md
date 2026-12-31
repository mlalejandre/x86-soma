# Parche 1610: arrastrar sin escalones

<!-- SOMA_1610_ARRASTRE_LISO -->

Va encima del 1609. Lo vio el autor en el T480s: al mover una ventana muy rápido hacia un lado, los bordes verticales salen con un escalón.

## Qué pasaba

El panel dibuja la pantalla línea a línea, de arriba abajo, sesenta veces por segundo. Si la ventana se copia en su sitio nuevo mientras el panel la está recorriendo, la parte de arriba sale en el sitio viejo y la de abajo en el nuevo. Jugando ya se evitaba (885); en el escritorio, no.

## Qué cambia

Mientras se arrastra o se estira una ventana, cada fotograma se copia cuando el panel no está pasando por ella: por debajo, o por encima a más de 128 líneas. La copia es mucho más rápida que el panel, así que con eso basta. Se espera antes de tomar la pantalla, para que el puntero pueda seguir moviéndose.

Con cambio de búfer (QEMU) no hace falta y no se espera.

`escritorio liso on|off` lo pone o lo quita, y dice cuántos fotogramas han esperado. `escritorio liso simula` pone un barrido de mentira, para probarlo en QEMU.

## Lo que cuesta

En QEMU, con un barrido simulado como el del T480s: esperan dos de cada tres fotogramas, 5 ms de media. Del ratón a la pantalla la mediana pasa de 3 a 6 ms.

## Pruebas

- `tests/test_liso_1610.c`: un panel simulado, con ventanas de todas las alturas y la copia empezando en cualquier momento. Sin esperar, la imagen sale partida en el 35 % de los casos; esperando, en ninguno de 58 000.
- En QEMU, `escritorio banco` con el barrido simulado.

**No se ha visto en un panel de verdad.** La lectura del barrido del T480s sí está probada: es la que usan los juegos.

Es un arreglo de paso. El definitivo es el cambio de búfer en la gráfica Intel (fase E): sin esperas y para toda la pantalla, no solo al arrastrar.
