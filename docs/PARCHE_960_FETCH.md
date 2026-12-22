# Parche 960: las webs hablan con su servidor como deben

<!-- SOMA_960_FETCH -->

Es lo que más webs rompía: las aplicaciones de Claude, ChatGPT, Next.js y casi todas las modernas identifican cada petición con
cabeceras propias y leen la respuesta a trozos.

`web_red.inc` (dentro de `web_page.c`) tiene la cola de peticiones. Cada una corre en su corrutina (`web_dl.h`, las de las imágenes), junta lo
que llega y el bucle de la página se lo entrega al JavaScript. `web_net.c` avisa de las cabeceras y del cuerpo según se reciben (`wn_vivo`),
quitando el troceado; una respuesta comprimida se entrega al final. El corte y el plazo de cada descarga eran variables globales y con
varias a la vez se mezclaban: ahora son de cada una.

`web_js_red.js` es la parte de JavaScript: `Headers`, `Request`, `Response`, `FormData`, `AbortSignal`, `XMLHttpRequest`, `EventSource`,
`DOMException` y `sendBeacon`, según la norma.

Con cabeceras propias, a otro servidor se le pregunta antes si las admite (consulta previa de CORS); si dice que no, la petición no sale.

Límites: hasta 5 peticiones a la vez, porque el proceso del navegador tiene 8 conexiones para todo (`usermode.h`).
