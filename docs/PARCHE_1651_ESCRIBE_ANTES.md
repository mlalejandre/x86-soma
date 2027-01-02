# Parche 1651: escribir los dictados largos sin esperar al final (apagado)

<!-- SOMA_1651_ESCRIBE_ANTES -->

**Va apagado.** Se enciende con `soma.dictado_escribe=on` en la línea de arranque.

En un dictado de más de 29 segundos, cada trozo cerrado (1646) se escribe en la aplicación en cuanto está reconocido, aunque se siga con Alt pulsada. Al soltar se escribe solo lo que falta. El texto final es el mismo.

Solo se adelanta lo que ya no puede cambiar, y solo si el foco sigue en la ventana donde se empezó. En el panel de SOMA y en la Terminal no se hace: allí el dictado entero es una petición o una orden.

## Por qué va apagado

Hoy, Esc cancela un dictado sin dejar rastro. Con esto encendido, lo que ya se ha escrito se queda, y SOMA lo avisa. Además, con el texto en vivo (1649) ya se ve lo que va entendiendo. Es una cuestión de gusto: decide el autor.

## Pruebas

- `tests/test_voz_vivo_1647.cpp`: en los 48 dictados al azar, lo dado por seguro es siempre el principio exacto del texto final.
