# Parche 432 · 1920x1080 en Ajustes y las noticias se abren en la web del medio

**Hace falta `make`.** Requiere el 360.

## 1. Resolución 1920x1080

### El fallo

Ajustes > Pantalla solo ofrecía la resolución nativa y 5/6, 2/3 y 1/2 de ella. En la pantalla WQHD del T480s (2560x1440) eso
da 2132x1200, 1706x960 y 1280x720: 1920x1080, que son 3/4, no salía.

### Ahora (`src/apps/settings.c`)

* Hay una opción fija **1920x1080** cuando la pantalla es mayor en los dos sentidos. Sale ordenada por tamaño entre las demás
  (2560x1440 · 2132x1200 · **1920x1080** · 1706x960 · 1280x720) y se escala con el mismo suavizado.
* Si 1920x1080 ya es una de las fracciones (la mitad de una pantalla 4K), no se repite. Con una pantalla de 1920x1080 es la
  nativa, así que no aparece aparte.
* Se guarda en `resolucion=4`. Si la pantalla de otro arranque no la admite, se vuelve a la nativa, igual que con las otras.
  Una versión anterior que lea `resolucion=4` también vuelve a la nativa.

En pantallas que no son 16:9 (2560x1600, por ejemplo), 1920x1080 se ve algo estirada en vertical, porque ocupa toda la pantalla.

## 2. Noticias: el enlace abre la noticia y no Google

### El fallo

Los titulares de la aplicación Noticias vienen de Google Noticias, y su enlace no lleva a la web del medio sino a
`https://news.google.com/rss/articles/CBMi...`. Esa página no muestra la noticia: redirige con JavaScript y, desde Europa,
Google enseña antes su aviso de cookies o pide iniciar sesión. En el Navegador de SOMA se quedaba ahí, sin poder avanzar.

Además, `NT_URL` era 320 y muchos enlaces de Google Noticias miden más, así que se cortaban y Google no sabía de qué noticia se
trataba.

### Ahora

* **Enlaces antiguos** (el id lleva dentro la dirección en base64): al leer el canal, en leesvc, el enlace se cambia ya por el de
  la web del medio. El clic la abre directamente.
* **Enlaces nuevos** (id `AU_yqL...`, la mayoría): al hacer clic, el pie dice «Buscando la dirección de la noticia en *Medio*…»
  y un hilo aparte (`noticias-enlace`) hace lo mismo que la propia página de Google:
  1. descarga `news.google.com/rss/articles/<id>?hl=es&gl=ES&ceid=ES:es`, de donde salen la firma (`data-n-a-sg`) y la hora
     (`data-n-a-ts`);
  2. las envía a `news.google.com/_/DotsSplashUi/data/batchexecute` (`Fbv4je`, `garturlreq`), que devuelve la dirección del
     medio (`garturlres`);
  3. el Navegador abre esa dirección.

  Las peticiones van por netsvc con una cookie de consentimiento (`CONSENT`/`SOCS`) para que el aviso de cookies no se ponga en
  medio. **Lo que responde Google se lee en leesvc** (ring 3, operaciones nuevas `SBX_LEE_GN_FIRMA` y `SBX_LEE_GN_URL`) y el núcleo
  vuelve a comprobar que lo que llega es una dirección `http(s)` válida y que no es otra vez de Google.
* Las últimas 12 direcciones averiguadas se recuerdan: el segundo clic en la misma noticia es inmediato.
* Si mientras tanto se pulsa otro titular, se abre el último. Si la respuesta tarda más de 30 s, ya no abre el Navegador por
  sorpresa.
* **Si Google no da la dirección** (sin red, cambia su servicio, responde 429…), el pie lo dice en ámbar con el motivo y **otro
  clic en el mismo titular lo busca en DuckDuckGo** (titular y medio). Nunca se abre la página de Google.
* `NT_URL` pasa a 768. Los canales RSS propios de la configuración siguen con 320 (`NT_FURL`), así que `/etc/noticias.conf` y su
  tamaño no cambian.

### Archivos

| Archivo | Cambio |
|---|---|
| `src/apps/noticias_rss.c/.h` | `nt_gn_id`, `nt_gn_directo`, `nt_gn_pagina`, `nt_gn_firma`, `nt_gn_peticion`, `nt_gn_respuesta`, `nt_url_medio`; `NT_URL` 768 y `NT_FURL` |
| `src/user/leesvc.c`, `src/core/sbx_abi.h` | operaciones `SBX_LEE_GN_FIRMA` (7) y `SBX_LEE_GN_URL` (8) |
| `src/apps/noticias.c/.h` | `noticias_abre`, `noticias_abre_listo`, hilo `noticias-enlace` y memoria de las últimas 12 |
| `src/apps/noticias_gui.c/.h` | el clic usa `noticias_abre`; el pie con «Buscando…» o el motivo; DuckDuckGo en el segundo clic |
| `src/ui/gui.c` | `noticias_gui_tick` devuelve 3 cuando ya se sabe la dirección y se abre el Navegador |

## Prueba

`tests/test_noticias_432.c` (en `make ci`, con ASan y UBSan) tiene 32 comprobaciones:

* el id sale de `/rss/articles/`, `/articles/` y `/read/`, y no de otros servidores (`news.google.com.evil.example`) ni con
  caracteres raros;
* ids antiguos con largo de uno y dos bytes dan la dirección del medio; uno nuevo no da nada;
* al leer un canal, el titular con id antiguo ya trae la dirección del medio y uno de más de 400 caracteres llega entero;
* la firma y la hora salen de la página; sin las dos, o con comillas por medio, no;
* el cuerpo de la petición es **byte a byte** el que genera `googlenewsdecoder` 0.2.2 (`json.dumps` y `quote` de Python);
* la respuesta da la dirección con `=` y `&` resueltos, y se rechaza si es de Google, `javascript:` o lleva espacios;
* 20 000 entradas hostiles sin salirse de ningún búfer.

`make ARCH=x86_64 WERROR=1` y `make ARCH=aarch64 WERROR=1` compilan sin avisos; `boot-smoke` y `sbx-check` pasan.

**No he podido probarlo contra Google**: desde aquí no hay acceso a `news.google.com`. El formato es el que usan hoy las
bibliotecas que resuelven estos enlaces (googlenewsdecoder 0.2.2). Si en tu equipo el pie dice que Google responde 302, 400 o
429, o que no da la dirección, mándame esa línea y la salida serie: lo siguiente que miraría es la cookie de consentimiento.
