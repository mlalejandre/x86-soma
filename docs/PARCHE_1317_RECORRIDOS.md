# Parche 1317: menos recorridos de la página entera, y fotos JPEG más deprisa

<!-- SOMA_1317_RECORRIDOS -->

Va encima del 1316. El plan está en [NAVEGADOR_JAVASCRIPT.md](NAVEGADOR_JAVASCRIPT.md).

Con el JavaScript traducido a instrucciones, lo que más pesaba en varias webs ya no era el JavaScript. Medido otra vez el reparto (`tools/banco_web/reparto.py --funciones`), salieron dos recorridos de la página entera que se hacían sin parar.

## Qué cambia

- **`wl_scan_flags`** (¿hay algo fijo o con desplazamiento propio?) recorría toda la página en cada fotograma. Ahora recuerda la respuesta mientras no se coloque nada, no se rehaga ningún estilo y no se escriba en un campo.
- **`getElementsByTagName`**: lo mismo con la misma pregunta mientras no cambie el árbol (`s_mtag`). rtve.es pregunta por los `<video>` en cada temporizador.
- **`children`, `childNodes` y `getElementsByTagName` solo se rehacen si cambia el árbol**, no con cada atributo (`wd_gen_a`).
- **JPEG**: los bloques lisos y las filas lisas no pasan por todas las cuentas, el color se agranda con la tercera parte de productos y los valores cortos se leen de una mirada. Los puntos salen idénticos: comparados 72 ficheros al azar (algunos rotos a propósito) en las cuatro escalas, y las 166 fotos de Filmaffinity.

## Medido

Tiempo de procesador en ocho segundos de las webs grabadas, en la máquina de la sesión:

| Web | Antes | Ahora |
|---|---|---|
| rtve.es | 2,4–2,8 s | 1,6–1,8 s |
| filmaffinity.com | 5,5–6,1 s | 4,8–4,9 s |
| elmundo.es, marca.com, correos.es | | igual, dentro de lo que varía |
| Las 166 fotos de Filmaffinity, sin SSE como en el equipo | 2,6 s | 2,2 s |

**Y el JavaScript, después del 1314:** la media geométrica de las 46 pruebas de `ritmos.py` queda en **1,10 veces lo que tarda Chrome sin compilador** (y 8 veces lo que tarda con él).

## Pruebas

`tests/web/1317/vivas.html`: las listas vivas mientras se ponen, quitan y mueven elementos, igual que en Chrome. Las pruebas de JPEG que ya había.

## Lo que queda

- Filmaffinity descodifica 183 fotos enteras, 23 MB. Hacerlo al tamaño al que se van a ver, y solo las que se ven, está en `web_page.c`, que es un archivo protegido.

## Archivos protegidos

Ninguno.
