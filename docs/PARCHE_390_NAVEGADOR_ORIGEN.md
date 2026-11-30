# Parche 390 · Navegador: mismo origen en fetch/XHR y nada a la red local desde Internet

**Hace falta `make`** (cambian el motor web y el proceso del navegador `websvc`). Requiere el 389.

```
python3 parche_390_navegador_origen.py
python3 parche_390_navegador_origen.py --comprobar
```

Para quitarlo: `python3 parche_390_navegador_origen.py --revertir`.

## El problema

Es el punto 1 de la auditoría, el más grave.

1. **Sin política de mismo origen.** Una página cualquiera podía hacer `fetch('https://tu-banco.example/cuenta')` y **leer** la
   respuesta. La petición llevaba además **tus cookies** de ese sitio, porque el tarro de cookies es uno para todo el navegador.
   Cualquier web que visitaras podía leer tu correo web, tu banco o tu panel de administración si tenías la sesión abierta.
2. **La red local, a tiro de cualquier página.** `<img src="http://192.168.1.1/...">`, un `fetch` a tu NAS o al panel de SOMA en
   `127.0.0.1`: la página de Internet usaba tu navegador como puente hacia tu red.

## Qué cambia

### Mismo origen (CORS), como Chrome y Firefox

A otro origen (otro esquema, host o puerto), `fetch` y `XMLHttpRequest`:

* van **sin cookies** salvo que la página las pida (`credentials: 'include'`, `xhr.withCredentials = true`), y sin credenciales
  tampoco se guardan las cookies que mande la respuesta;
* llevan la cabecera `Origin`;
* **solo entregan la respuesta** si el servidor lo autoriza:
  * `Access-Control-Allow-Origin: *` sin cookies;
  * o el origen exacto de la página (con cookies, además `Access-Control-Allow-Credentials: true`).

  Si no, la promesa falla con `TypeError: Failed to fetch` y el registro del navegador dice por qué.

SOMA no envía las cabeceras que la página pone con `headers`/`setRequestHeader` (solo `Content-Type`), así que no hay peticiones
«no simples» ni hace falta la consulta previa `OPTIONS`. Las imágenes, scripts y hojas de estilo de otros sitios siguen cargando
como siempre: eso lo permite la web.

### La red local (Private Network Access)

Un **subrecurso** (imagen, script, estilo, `fetch`, XHR) **cuyo destino es de la red local** no se pide si la página que lo pide es
de Internet. Cuenta como red local:

* `localhost`, `*.localhost` y `[::1]`;
* una IPv4 privada escrita tal cual (`10/8`, `172.16/12`, `192.168/16`, `127/8`, `169.254/16`, `100.64/10`, `0/8`);
* o un nombre que **resuelve** a una de ellas.

Se decide en un solo sitio, `do_hop` de `web_net.c`, por el que pasan todas las descargas: las de la página, las de las corrutinas
del proceso del navegador y las de los hilos de imágenes y scripts.

* **Navegar** a la red local (barra de direcciones, enlace, formulario) sigue funcionando.
* Una página abierta desde la red local (tu router, `http://nas.lan/`) carga sus recursos con normalidad: al abrirla se apunta que
  ese origen es local.
* Las órdenes del sistema (`curl`, `descargar`, el LLM local) no van con página detrás y no cambian.

### Archivos

* `src/apps/web_cors.h` (nuevo): las reglas, como funciones puras.
* `src/apps/web_net.c` y `web_net.h`: `no_cookies`, `origin` y `top_level` en la petición; `acao`, `acac` e `ip_private` en la
  respuesta; el rechazo a la red local (`-15`, «bloqueado: una página de Internet no puede pedir nada a la red local»).
* `src/apps/web_page.c`: `fetch`/XHR a otro origen sin la caché de subrecursos (la respuesta guardada no tiene las cabeceras CORS)
  y con la comprobación final, también tras redirecciones. Las navegaciones van marcadas.
* `src/apps/web_js.h`, `web_js_dom.c` y `web_js_prelude.h`: `__fetch` recibe si se piden credenciales.
* `tools/web_gateway.py` (la pasarela de QEMU): reenvía `Origin`, devuelve las cabeceras `Access-Control-*` y no guarda en su caché
  las peticiones con `Origin`.

## Compatibilidad

* Las webs que leen datos de su propia API en otro subdominio (`www.x.com` → `api.x.com`) ya mandan `Access-Control-Allow-Origin`,
  porque Chrome lo exige: siguen funcionando.
* Lo que deja de funcionar es exactamente lo que no funciona en Chrome ni en Firefox.

## Pruebas

* `tests/test_web_origen_390.c` (96 comprobaciones, en `make test`). Las reglas puras, y el cliente HTTP con una red simulada:
  * a la red local desde una página de Internet, ni por IP, ni por nombre, ni `localhost`, y sin abrir la conexión;
  * la navegación sí;
  * `nas.lan` carga lo suyo una vez abierto;
  * sin credenciales no sale la cookie ni se guarda la de la respuesta;
  * sale `Origin`;
  * se leen `Access-Control-Allow-Origin` y `-Credentials`.
* Las pruebas del navegador y del motor JS (`browser-boundary-test`, `fuzz_js_200`, `test_web_js_*`), `make ci`, las dos
  arquitecturas y `sbx-check`, que carga en QEMU una página con imágenes de la red local de QEMU (10.0.2.2) y sigue cargándolas.
* En QEMU: una página en `http://10.0.2.2:8301` hace `fetch` a `http://10.0.2.2:8302`.
  * Sin `Access-Control-Allow-Origin` falla, y con `*` llega.
  * Al mismo origen va bien.
  * El segundo servidor recibe `Origin: http://10.0.2.2:8301` y ninguna cookie.
