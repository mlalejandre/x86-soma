# Parche 980: las webs que están abiertas mucho rato ya no se quedan sin memoria

<!-- SOMA_980_MEMORIA -->

## Medido

La página de prueba imita un chat: cada respuesta llega en 40 trozos, con mensajes que entran y salen.

| Respuestas seguidas | Antes | Ahora |
| --- | --- | --- |
| 60 | funciona | 5 MB |
| 1500 | se queda sin memoria y los scripts fallan | 6 MB |

## Cómo

- El recolector de JavaScript ya no guarda todos los nodos: conserva los de la página y los de cada trozo suelto del que algún script tenga una parte.
- Al acabar cada tarea, y con la página ya colocada, `wd_recicla` devuelve lo que nadie tiene. Los nodos reciclados siguen siendo nodos: un puntero olvidado vería otro nodo, nunca otra cosa.
- El banco con `SAN=1` limpia en cada vuelta y prohíbe leer lo devuelto, para cazar punteros olvidados.
