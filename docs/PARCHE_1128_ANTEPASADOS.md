# SOMA_1128_ANTEPASADOS - las webs con muchas clases, enteras

Las webs hechas con Tailwind ponen veinte o treinta clases en cada elemento. En worldometers.info las listas salían con puntos y sangría que no tenían que tener, y de ahí salió un fallo que afectaba a muchas más.

## Las clases de un antepasado

Para no recorrer la cadena de padres con cada regla, SOMA apunta en un filtro las etiquetas, los `id` y las clases de los antepasados: si una regla `.a .b` necesita una `.a` que no está apuntada, se descarta sin mirar más (351).
De cada antepasado se apuntaban 20 cosas como mucho: la etiqueta, el `id` y 18 clases. De la 19 en adelante no se apuntaban, y **las reglas que dependían de ellas no se aplicaban nunca**. Ahora se apuntan todas.

## currentcolor

`background-color: currentcolor; color: #000`: el fondo cogía el color de antes, el heredado, porque las propiedades se ponen en el orden en que están escritas. `currentcolor` es el color que acaba teniendo el elemento, se escriba antes o
después. El color se pone ahora en la primera vuelta, con la letra. Se veía en los iconos pintados con máscara: el logotipo de la BBC salía azul.

## Sucesos a la antigua

`document.createEvent('CustomEvent')` daba siempre un `Event` suelto con todas las funciones `init...` encima, y un `new CustomEvent()` no las tenía. En fifa.com la página se quedaba en gris. Ahora cada uno es de su clase, con las funciones
de su clase y los datos que se le dan (las coordenadas de un ratón, por ejemplo, se perdían). `CompositionEvent` y `TextEvent` se pueden construir, y cada suceso dice su nombre (`[object MouseEvent]`).

## Pruebas

Bloque 1128 de `tests/test_motor_web_959.py`: 60 clases en un elemento y una regla que depende de cada una, también al ponerlas y quitarlas; `currentcolor` en 19 sitios; y 46 comprobaciones de sucesos, con lo que da Chrome.

No se ha tocado ningún archivo protegido.
