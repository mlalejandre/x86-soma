# Parche 852: sin rastro negro del ratón mientras se carga (pendrive)

Marca: `SOMA_852_RASTRO_RATON`.

## Qué pasaba

Mientras una aplicación trabaja (la Juegoteca leyendo ROM o carátulas del pendrive), el escritorio no vuelca la pantalla, pero el
puntero se sigue moviendo gracias al *rescate* (816): `fb_cursor_rescate` lo borra de donde estaba y lo pinta en el sitio nuevo sin
esperar al volcado. Para borrarlo reponía esos píxeles **con el búfer de atrás**, y el búfer de atrás puede estar a medio pintar: la
aplicación ha borrado su ventana (negro) y espera al pendrive para seguir. El puntero dejaba un rastro negro hasta el siguiente volcado.

## Qué cambia (`src/drivers/fb.c`)

- Al pintar el puntero en el volcado se guarda lo que tapa (del búfer de atrás, que en ese momento está completo) en `cur_bajo`.
- El rescate repone el sitio viejo con esa copia y, para el sitio nuevo, lee lo que hay **en la pantalla** (que ya no tiene el puntero) y
  lo guarda para la próxima vez. El puntero se mezcla con eso.
- Si la pantalla no es de formato propio (32 bits lineales) o el puntero mide más de 64×64, todo sigue como antes.

## Comprobación

Nueva orden `pantalla rastro`: vuelca un cuadro de color con el puntero encima, lo borra en el búfer de atrás sin volcar (la aplicación a
medio pintar) y mueve el puntero con el rescate; donde estaba tiene que quedar el color. En QEMU: con el parche **BIEN: sin rastro**;
sin él **MAL: 576 de 576** píxeles negros. `tests/test_rastro_852.py` (en `make test`) vigila el código.

## Arreglo de 851

`tests/test_navegador_memoria_341.c` esperaba el tope viejo del montón del navegador (768 MiB). Con 851 el tope es 3 GiB y
QEMU con 4 GiB (3500 MiB libres) da la mitad, 1750 MiB: la prueba ahora comprueba eso.
