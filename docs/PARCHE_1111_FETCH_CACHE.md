# SOMA_1111_FETCH_CACHE - lo que piden las paginas con JavaScript usa la cache

## Un fallo del 1105

Muchas webs piden sus datos con `fetch` a un servidor que contesta con `Cache-Control: no-cache` y un `ETag`: "guardalo, pero preguntame antes de usarlo". Desde el 1105 SOMA lo hacia, el servidor
contestaba 304 (no ha cambiado)... y **la pagina recibia ese 304 vacio** en vez de sus datos. Fallaba solo a partir de la segunda vez: al recargar o al volver a una web. Ahora el 304 se
queda en el navegador y la pagina recibe lo guardado, como en los demas.

## Que cambia

- Pasa por la cache todo `GET` de `fetch` y `XMLHttpRequest`: tambien a otros servidores, con cabeceras puestas por la pagina y con `credentials: 'include'`. Antes, solo a su propio servidor y sin cabeceras.
- Las cabeceras de la respuesta se guardan con ella: antes, desde la cache, la pagina solo veia el tipo.
- `cache: 'no-store'`, `'reload'`, `'no-cache'`, `'force-cache'` y `'only-if-cached'` hacen lo que dicen; antes no se miraban.
- Si la pagina pregunta ella (`If-None-Match`, `Range`, `Cache-Control`...), va a la red y ve la respuesta tal cual.

## Lo que protege

- Lo guardado se vuelve a comprobar con el permiso (CORS) de quien lo pide ahora. Sin permiso, se pide a la red y decide el servidor.
- Una respuesta pedida con `Authorization`, o con las galletas de otro sitio, solo le vale a quien la pidio igual.
- `Vary` cuenta para cualquier cabecera que pueda poner una pagina.
- El modo privado sigue vaciando la cache al entrar y al salir.

## Pruebas

- `tests/web/cache_1111.html` (en `tests/test_motor_web_959.py`): 19 casos con el mismo resultado que Chrome y pidiendo al servidor las mismas veces; tambien con ASan y UBSan.
- `tests/test_web_cache_353.c`: las cabeceras guardadas y lo caducado.
