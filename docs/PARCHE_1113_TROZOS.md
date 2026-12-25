# SOMA_1113_TROZOS - lo que se mueve solo se repinta en su sitio, y no la ventana entera

Sale de los dos informes del T480s con el 1110 (cola nueva y `wifi cola off`). Con las dos colas las webs tardan lo mismo, la red ya va bien (nombres en unos 40 ms, sin perdidas) y lo que
manda es el motor: en idealo.es, 6,4 s trabajando de 7,6.

## Que pasaba

El banco no lo veia porque no pintaba como la ventana. Al hacerlo pintar igual (`BANCO_VENTANA=1`), la mitad de ese trabajo era repintar: idealo.es tiene arriba cuatro GIF de 116 puntos, y cada
cuadro de uno repintaba la ventana entera, con el velo y el aviso de cookies: 35 a 90 ms, unas diez veces por segundo, **mientras la pagina estuviera abierta**. Lo mismo con cada cambio
dentro de un marco (un anuncio), aunque midiera 0 x 0.

## Que cambia

- Al pintar se apunta donde ha salido cada imagen animada y cada marco (`web_vivos.inc`). Al cambiar uno, se pinta la pagina recortada a su caja: lo de encima y lo de debajo sale igual. Si no
  se ve, no se pinta nada, y si es un GIF ni siquiera avanza.
- Cuando no se sabe donde cae (dentro de una transformacion o un filtro, la vineta de una lista, un `backdrop-filter` en la pagina, algo fijo en su propia capa), se repinta todo, como antes.
- El trozo se ensena de golpe (`web_r3.c`): va al lienzo que no se ve, con las filas en que ese se quedo atras, y se cambia. Todos los GIF que cambian a la vez, juntos.
- Mientras la pagina carga, si los elementos fijos no caben en su propia capa ya no se vuelve a probar en cada cambio: eran dos pintadas por cada una.
- `navegador diagnostico` dice cuantas veces se ha pintado la ventana entera y cuantas solo un trozo, y lo que ha costado.
- La velocidad a la que recibe la WiFi: el informe decia siempre 1 Mbit/s, porque apuntaba la de los avisos a todos, que van a la mas lenta. Ahora es la de los datos propios.

## Medido

Con la web de verdad, en la maquina de la sesion, ventana de 1900 x 940 y sin SSE, como en el equipo (`ENTEROS=1`), 7,6 s:

| idealo.es | Antes | Ahora |
|---|---|---|
| Pintar la ventana entera | 58 a 69 veces, 3,5 a 4,7 s | 32 a 38 veces, 0,9 a 1,25 s |
| Pintar un trozo | - | 39 a 51 veces, 0,15 a 0,18 s |

En las otras tres webs del informe pintar ya era poco (0,2 a 0,5 s). **En el T480s no esta comprobado.**

## Pruebas

- `tests/web/trozos_1113.html` (en `tests/test_motor_web_959.py`): 19 casos (bordes redondeados, fondos, mascaras, marcos, mezclas, cajas que se desplazan...), sueltos, con algo pegajoso y bajo un velo.
  Con `BANCO_VENTANA=3`, tras cada trozo se pinta la ventana entera al lado y tienen que ser iguales punto por punto.
- `tests/prueba_trozos_1113.py`, en QEMU: cada captura tiene que ser un cuadro entero del GIF, igual que recien pintada toda la pagina.
- `tests/test_iwl_rx_447.c`: un aviso a todos no cambia la velocidad.

## Lo que no hace

Las animaciones de CSS y el `canvas` siguen repintando la ventana. Visto de paso, y de antes (525): un elemento fijo sin `z-index` que tenga detras, en el codigo, algo colocado, sale encima de el; en Chrome, debajo.
