# Parche 1030: las webs piden lo que necesitan en cuanto se lee su HTML, y la red no se para mientras trabaja la página

<!-- SOMA_1030_PRECARGA -->

Segundo parche de la tanda de velocidad. El 1028 bajó lo que cuesta ejecutar; este quita esperas.

## Qué pasaba

La cascada de peticiones de bbc.com (`BANCO_RED=1`) lo enseña:

- Hasta que el HTML estaba entero no se pedía nada más.
- Primero salían las hojas. Después, los scripts, y solo se adelantaban los tres siguientes. La BBC tiene unos 60 en la cabecera: pedirlos llevaba 700 ms.
- `web_yield` no atendía las descargas. Una ida y vuelta (la conexión, el cifrado, una redirección, otro trozo) no seguía hasta que el script en marcha acababa.

## Qué se hace

**Leer el HTML por encima.** `web_net.c` da el texto de la página según llega (`wn_req.ojea`). Si viene comprimido, lo descomprime desde el principio cada vez que hay el doble de datos: en total, como mucho otra vez lo que cuesta la página, unos milisegundos. `prec_mira` busca `<link rel=stylesheet>`, `<link rel=preload>` (estilo, script y fuente) y `<script src>`; respeta `<base>`, los comentarios y lo que no son etiquetas (`<script>`, `<style>`, `<noscript>`, `<template>`...), y no pide lo que no se va a usar: hojas alternativas, `nomodule`, tipos desconocidos, lo bloqueado.

**Pedirlo ya.** Cada cosa va en su corrutina. Cuando el motor la necesita, `hc_fetch` la encuentra acabada o en camino. Nada se ejecuta ni se aplica antes de tiempo ni en otro orden: solo se adelantan los bytes. Los módulos de otro servidor no se adelantan, porque van con CORS.

**Que la red no se pare.** `web_yield` (cada 4 ms durante un script, una maquetación o una hoja) da un turno a las descargas. Solo guardan bytes, no tocan la página.

## Medidas

Las diez webs grabadas, con cada servidor a 40 ms (`velocidad.py lejos 40 3`; milisegundos de reloj, mediana de tres):

| Web | DOMContentLoaded | | load | |
|---|---:|---:|---:|---:|
| bbc.com | 1552 | 589 | 3131 | 1870 |
| elmundo.es | 1649 | 703 | 2875 | 2912 |
| marca.com | 3434 | 1154 | 4578 | 3690 |
| rtve.es | 1545 | 1317 | 3298 | 3146 |
| booking.com | 472 | 443 | 513 | 484 |
| aemet.es | 707 | 389 | 1696 | 2878 |
| github.com | 2316 | 2022 | 2398 | 2102 |
| wikipedia.org | 413 | 283 | 939 | 832 |
| elcorteingles.es | 9853 | 10808 | 10087 | 11486 |
| youtube.com | 1968 | 1538 | 8258 | 5968 |

Dos cosas para leerla bien:

- En aemet.es el aviso `load` llega más tarde porque los datos del mapa llegan antes y su trabajo se hace antes de él; el total es el mismo. En elmundo.es lo retrasa un temporizador de la propia página, también en Chrome.
- En elcorteingles.es no hay mejora: son diez segundos de cálculo, no de red, y repitiendo la medida las dos versiones oscilan entre 9 y 12 s. Eso lo tiene que arreglar otro parche.

## Comprobado

- `test_motor_web_959.py` (1030): una página que llega en dos mitades, con y sin gzip y troceado. Lo de la primera mitad se pide antes de que llegue la segunda, nada se pide dos veces y los scripts se ejecutan en su orden. Tres redirecciones seguidas acaban mientras un script ocupa medio segundo. También con ASan y UBSan.
- En QEMU con 4 núcleos, con las webs grabadas: bbc.com entera, y seis webs seguidas dejando cada una a medio cargar.

En el T480s no está probado: la ganancia depende de lo lejos que estén los servidores.
