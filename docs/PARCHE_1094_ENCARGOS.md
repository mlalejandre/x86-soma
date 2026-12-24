# SOMA_1094_ENCARGOS - encargos enteros como prueba, y form.nombre con varios radios

`tests/web/encargos/` guarda las webs con que se probaron los parches 1090 a 1093 (buscador, vuelos, tienda, hotel, mesa, menus) y una compra en
tres pasos. `tools/banco_web/encargo.py` hace un encargo entero en el banco con un guion en lugar del modelo; las cosas se nombran por lo
que dicen y no por su numero. `tests/test_motor_web_959.py 1094` recorre seis: el de la compra tiene que leer los errores del formulario,
elegir provincia en una lista larga y pararse antes de pagar.

Con la compra salio un fallo del motor: `formulario.opciones`, con varios controles que se llaman igual, daba el primero. Un script que
preguntase `form.entrega.value` creia elegida la primera opcion sin que nadie la hubiese marcado. Ahora da un `RadioNodeList`, tambien en
`form.elements` y `namedItem`, y su `value` lee y elige el radio.
