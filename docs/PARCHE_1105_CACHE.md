# SOMA_1105_CACHE - guardar lo que ya se ha bajado, como los demas navegadores

En cinco webs de verdad (El Mundo, Filmaffinity, BBC, Xataka e IKEA), de las 1162 respuestas que el servidor dejaba guardar, SOMA guardaba 641. Todo lo demas se volvia a bajar
en cada pagina.

- **Expires**, y si no dice nada, una decima parte de la edad del archivo (`Last-Modified`), como mucho una semana. Antes solo valia `Cache-Control: max-age`.
- **Preguntar si ha cambiado**: lo caducado (o con `no-cache`) que trae `ETag` o `Last-Modified` se guarda y se pregunta por ello; si vale, el servidor contesta sin cuerpo (304).
- **Usarlo mientras se pregunta**, si el servidor lo permite (`stale-while-revalidate`).
- Que la respuesta ponga una galleta ya no impide guardarla.
- **Vary**: solo cuenta para las cabeceras que SOMA no manda siempre igual (`Origin`, `Accept`, `Sec-*`), y entonces se guarda una por cada forma de pedirla.
- Caben 256 MB con 3 GB de memoria para el navegador, 96 con menos y 48 en equipos pequenos (eran 48 en todos: una portada grande se echaba a si misma), y archivos de hasta 16 MB.
- Lo que sale de lo guardado lleva sus permisos de origen (`Access-Control-Allow-Origin`), que antes se perdian.

Nada va al disco: se olvida al cerrar el navegador, y en una ventana privada, como siempre, al cerrarla.

## Pruebas

- `tests/test_web_cache_353.c`: 59 comprobaciones (lo que se guarda, cuanto, 304, uso mientras se pregunta, Vary, tope de memoria).
- En el banco, con HTTPS y 30 ms (`-v .` visita otra vez la misma web): en la segunda visita marca.com pide 21 cosas en vez de 115 y empieza a verse en 0,19 s.

## Limites

- Lo que pide el JavaScript con `fetch` no pasa por aqui: va siempre a la red.
