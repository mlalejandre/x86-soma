# Parche 849: https en el portátil aunque el navegador se abra antes de tener red

Marca: `SOMA_849_RED_ACTUAL`.

## Qué pasaba

En el ThinkPad, `https://20minutos.es` daba «No se pudo cargar la página — no se pudo conectar» con el aviso de la pasarela de QEMU
(«Las páginas HTTPS pasan por la pasarela del equipo anfitrión (puerto 8096)…»), que en un equipo real no existe.

El proceso del navegador (ring 3) decide si una página https va directa (TLS propio) o por la pasarela de QEMU mirando la dirección
IP del equipo: pasarela solo en la red de QEMU (10.0.2.x). Pero esa dirección se la pasaba el núcleo **una sola vez, al arrancar el
proceso** (`W3C_INIT`). Si el navegador se abría antes de que la WiFi tuviera dirección (o se cambiaba de red), el proceso se
quedaba con 0.0.0.0, y con 0.0.0.0 se elegía la pasarela: todas las páginas https fallaban hasta cerrar el navegador.

Además, el aviso de error solo hablaba de «conexión directa» con `soma.tlsverificar=off`; con la verificación de certificados
activada (lo normal) mostraba siempre el texto de la pasarela, aunque no se estuviera usando.

## Qué cambia

- `web_r3.c`: cada `W3C_NAVIGATE` y `W3C_HISTORY` lleva la IP actual en `a[6]` (con la marca `W3_NET_MARCA` en `a[7]`);
  `websvc.c` la actualiza antes de navegar.
- `web_net.c`: sin dirección todavía, https va directo (no hay pasarela de QEMU que valga); el error dirá entonces que se mire la red.
- `web_page.c`: el aviso usa `wn_https_directo()`: en un equipo real habla de TLS y de la red, nunca de la pasarela.

## Comprobación

`tests/test_red_actual_849.c` (en `make test`): QEMU (10.0.2.15) por la pasarela; WiFi de casa, red 10.x de empresa, conexión
compartida del móvil y sin dirección, directo. En QEMU todo sigue igual (las capturas de la prueba de píxeles cargan sus páginas
por la pasarela como siempre).
