# Parche 1021: el buscador de Wikipedia vuelve a buscar lo que se escribe

<!-- SOMA_1021_PROXY -->

Al escribir en el buscador de la cabecera de Wikipedia y pulsar Intro se llegaba a `Especial:Buscar` sin nada buscado.

## Por qué

- El buscador está hecho con Vue. Vue pasa los atributos de un campo (`name`, `placeholder`...) en un `Proxy` y los recorre con `for (k in attrs)`.
- En SOMA ese recorrido no daba ninguna clave: `collect_keys` miraba las propiedades del propio `Proxy`, que no tiene.
- El campo quedaba sin `name` y, sin nombre, un campo no se envía con el formulario.

## Lo que cambia

`collect_keys` (`src/apps/web_js_run.c`) reconoce el `Proxy`: pide sus claves enumerables con `js_proxy_own_keys`, que respeta las trampas `ownKeys` y `getOwnPropertyDescriptor`, y sigue por el prototipo que diga `getPrototypeOf`. Como un `Proxy` puede decir siempre que su prototipo es él mismo, se para a los 1000 saltos.

## Pruebas

- `tests/web/1021_proxy.html`: 14 casos, con el mismo resultado en Chrome.
- La búsqueda de «lince» en es.wikipedia.org abre el artículo.
