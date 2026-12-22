# Parche 959: qué le falta a cada web

<!-- SOMA_959_NAVEGADOR_DIAGNOSTICO -->

Es el primer parche del plan del navegador: antes de arreglar webs hay que ver qué les falta. En SOMA:

    navegador diagnostico
    navegador diagnostico claude.ai chatgpt.com

El informe se guarda tras cada web, así que se puede apagar a medias. Mándalo tal cual: con él se ordena lo siguiente.

Los módulos avisan por un enganche (`web_diag.h`): `web_css.c` de las propiedades que no conoce y guarda la lista sin repetir, `web_js_run.c`
de los nombres globales con mayúscula que no existen, `web_js_lib.c` de los errores y `web_net.c` de las descargas fallidas. Se vacía con cada
página. `browser.c` la lee a trozos con `__diag(desde)` por la misma orden que usa la consola, así que el protocolo con el proceso no cambia.

Para desarrollar, `tools/banco_web/motor.c` pone una cara de Linux a la red y al tiempo y usa el mismo código que `websvc`:

    sh tools/banco_web/motor.sh
    build/banco/motor http://127.0.0.1:8000/react.html -o /tmp/x.ppm -D
    build/banco/motor pagina.html -t 500 -c "100 200" -k hola -e "document.title"

`SAN=1` lo compila con los comprobadores de memoria. No habla HTTPS: es para páginas locales.
