# Parche 1275: El teclado, tras reiniciar desde DOS

<!-- SOMA_1275_OTRO_ARRANQUE -->

Va encima del 1274. El plan está en [SOMA_MAC.md](SOMA_MAC.md).

## Qué pasaba

El autor vio que, tras reiniciar desde un programa de DOS, el teclado dejaba de funcionar hasta pulsar el botón de reiniciar de SOMA PC.

Hay programas que reinician con la INT 19h, que carga el DOS nuevo encima del viejo sin pasar por el arranque de la BIOS. Si justo entonces llegaba una tecla (lo normal: soltar el Intro con que se ha pedido), el aviso se quedaba a medias. DOS arrancaba bien, pero el teclado ya no volvía a avisar. En el 286 ni siquiera arrancaba.

## Qué cambia

- Al arrancar de nuevo así, el teclado, el reloj y los demás aparatos vuelven a la BIOS y lo que estuviera a medias se da por acabado.
- **D: y S: también vuelven**, que se perdían.
- Lo que un programa haya dejado por encima de la memoria de DOS se respeta. Así arrancan los que guardan un disquete en la memoria.

Con el 1273, todas las maneras de reiniciar que tiene un PC dejan el teclado funcionando.

## Cómo está hecho

- `otra_vez` (`src/apps/pc_bios.c`).

## Comprobado

- `test_pc_otro_arranque_1275`, en los seis PC, con el teclado y el reloj a medias. Sin el arreglo falla.
- FreeDOS en el Classic, el 286, el 386, el 486 y el Pentium MMX: seis maneras de reiniciar y Ctrl+Alt+Supr, y después se escribe y están D: y S:.
- **Sin comprobar**: MS-DOS 6.22.

## Archivos protegidos

No toca ninguno.
