# Parche 1290: una ventana de MS-DOS ya no cambia la pantalla de Windows

<!-- SOMA_1290_VENTANA_DOS -->

Va encima del 1289. El plan está en [SOMA_MAC.md](SOMA_MAC.md).

## Que pasaba

En SOMA PC, un programa de MS-DOS dentro de una ventana de Windows que pidiera a la BIOS otro modo de pantalla, otra letra, otro color o mover el cursor (INT 10h) le cambiaba la pantalla **a todo Windows**. La BIOS de SOMA PC tocaba la grafica
por dentro, sin pasar por los puertos, y Windows, que guarda aparte la pantalla de cada ventana, no se enteraba. Es el mismo fallo que el del raton (1288) y el del disco (1289). Se ha encontrado leyendo el codigo, no por un aviso.

## Que cambia

- Cuando un sistema vigila los puertos de la grafica, la BIOS calcula lo que hay que cambiar, no toca nada y lo deja en una lista, que la ROM manda con instrucciones OUT de verdad (F000:8600, `tests/asm/pc_ventana_1290.asm`). Windows ve cada una y la
  apunta en la ventana. El codigo esta en `src/apps/pc_ventana.inc`.
- Se puede escribir y dibujar con la BIOS en texto, en los modos de la CGA y en el de 256 colores. Si falta una pagina de memoria a medias, la pantalla de Windows queda como estaba y la orden se repite entera.
- Sin nadie que vigile, todo va como antes.

## Lo que no hace

En una ventana: los modos de alta resolucion (VESA y Cirrus) contestan que no; escribir texto con la BIOS en los modos de 16 colores (0Dh a 12h) no dibuja nada; las letras propias de un programa (INT 10h 1100h y 1110h) no se cargan; y leer la paleta (1007h, 1015h y 1017h) da la del modo, no la que haya puesto el programa.

## Pruebas

`tests/test_pc_ventana_1290.c`, en cuatro ordenadores: el mismo programa en una ventana con vigilante y en un ordenador suelto, en 15 modos. Despues de cada orden, la ventana tiene los mismos registros, colores, letras y memoria que el ordenador
suelto (sin mirar los tiempos del barrido, ni la memoria en los modos de 16 colores), y la pantalla de Windows no ha cambiado en nada, tampoco en mitad de cada falta de pagina.

**Sin comprobar con Windows**, que lo pone el autor.

## Archivos protegidos

No toca ninguno.
