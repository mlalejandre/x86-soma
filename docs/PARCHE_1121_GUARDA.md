# SOMA_1121_GUARDA - «busca cinco fotos de Disneyland y guárdalas»

El autor: «descarga autónoma de fotografías (por ejemplo, busca 5 fotografías típicas de disneyland y guárdalas), lo mismo para otro tipo de archivos como PDF, mp3, videos».

## Que cambia

- **Una accion nueva para el modelo, `GUARDA`**: `GUARDA 12 castillo al atardecer` guarda la foto, el video, el sonido o el archivo al que lleva el enlace 12, con ese nombre; `GUARDA https://...`; y `GUARDA` a solas, lo que se
  ve si es una foto o un PDF.
- **Ve las fotos**: cuando el encargo pide guardar, la lista lleva detras las fotos, videos y sonidos que se ven, con su nombre, lo que miden y si hay una mayor.
- **La grande, no la miniatura**: prueba por orden la que lleva su enlace, la que la pagina guarda para ampliar y la mayor de `srcset`; si ninguna es una imagen, la que se ve. Pide JPEG antes que WebP.
- **Se mira lo que ha llegado** (`archivo_tipo.h`), no como se llama: una pagina web con nombre de PDF no se guarda como PDF, y la terminacion es la suya. Se le dice al modelo lo que mide y lo que pesa, y si es pequena.
- **No guarda dos veces lo mismo**, aunque se llame distinto.
- La pagina no se para mientras baja. Lo de mas de 28 MB lo baja el Gestor de descargas, a trozos, y el panel dice por donde va.
- Lo que baja un boton de la pagina («Descargar») tambien se le cuenta.
- **Lee los PDF**: antes se quedaba en pausa al abrir uno. Ahora ve su texto, y BAJA y SUBE pasan las hojas.

## Permisos

Si el encargo pide guardar, los archivos que pide se guardan sin preguntar: fotos, documentos, sonidos, videos y texto. Se sigue preguntando por un programa o un comprimido (lo diga su nombre o lo que lleva dentro), por una
direccion de un sitio que nadie ha nombrado, a partir de 40 archivos, y siempre que el encargo no hable de guardar.

## Pruebas

Bloque 1121 de `tests/test_motor_web_959.py` (`tests/web/guarda_1121.html`), `prueba_guarda` en `tests/test_nav_agente_1024.c` (60000 archivos estropeados bajo ASan) y, en QEMU, con el sistema entero: una foto, un PDF, un
CSV hecho por la pagina, un comprimido con su permiso y la lectura de un PDF de dos hojas. En webs de verdad: cinco fotos en pexels.com y dos MP3 de Bach en archive.org.

## Lo que no hace

Un video que la pagina pone a trozos (YouTube) no es un archivo: lo dice y no lo guarda. En las webs que piden cuenta para bajar (freemusicarchive.org) hace falta la persona. Las fotos que son fondo de una caja (CSS) no salen
en la lista.

**Toca archivos de `protected.txt`**, con el permiso del autor del 25-12: `src/apps/web_page.c`, `src/core/web_r3_abi.h`, `src/user/websvc.c`. <!-- SOMA_1130 -->
