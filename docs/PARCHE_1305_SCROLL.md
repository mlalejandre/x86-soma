# Parche 1305: desplazarse por las webs sin repintarlas

<!-- SOMA_1305_SCROLL -->

Va encima del 1304. El plan está en [NAVEGADOR_FLUIDEZ.md](NAVEGADOR_FLUIDEZ.md).

El 1304 hizo fino el movimiento; este hace que la página llegue a tiempo a cada cuadro. Desplazarse sin repintar (525 y 1033) solo valía si cada elemento fijo o pegajoso
tapaba del todo su rectángulo: fondo opaco, sin esquinas redondas ni sombra, y con alguno a la vista. En las 14 webs grabadas que se pueden desplazar no valía **en ninguna**: cada cuadro
del desplazamiento repintaba la vista entera, y hasta que acababa la página se quedaba quieta. Eso eran los tirones.

## Qué cambia

- **La capa de los fijos lleva solo los fijos, con su transparencia** (`wp_fijos`, `web_vivos.inc`): se pintan sobre negro y sobre blanco, y de la diferencia sale cuánto tapa cada punto. Valen
  sombras, esquinas redondas, fondos medio transparentes, opacidad y diálogos. El núcleo la mezcla con la página corrida (`pinta_fijos`, `web_r3.c`; `fix_alfa` dice cuáles hay que mezclar).
- **Remiendos**: lo que mira lo de debajo (`backdrop-filter`, `mix-blend-mode`) o tiene algo de la página pasándole por encima se pinta, él solo, con lo que tiene debajo cada vez que la página se
  mueve (`wp_remienda`). Si son más de media vista, la vista entera, como antes.
- **Pegajosos por abajo** (`bottom`) y con los dos lados, que antes desactivaban las capas (`sticky_est`).
- **El margen ya pintado no se tira** cuando la página cambia mientras se desplaza (fotos que llegan, una cabecera que encoge): se repinta la vista en su sitio del anillo y el margen se pone al
  día después. Antes asomaba en blanco.
- **Primero, que haya página por delante**: desplazándose, repintar lo que cambia se lleva como mucho un cuarto del tiempo.
- **El núcleo no se para** cuando un pegajoso se pega o se suelta: la página sigue y el pegajoso llega un cuadro después.

## Medido

`tools/banco_web/rueda.c` (nuevo) se desplaza en tiempo real con el mismo código que publica los fotogramas en el equipo y cuenta, 60 veces por segundo, si la página va por donde debe. A 1800 puntos
por segundo, ventana de 1900 x 940; el porcentaje es de cuadros buenos:

| web | antes | ahora |
|---|---|---|
| idealo | 35,5 % | 98,8 % |
| ikea | 40,5 % | 88,9 % |
| elmundo | 50,0 % | 99,8 % |
| xataka | 50,6 % | 99,9 % |
| marca | 61,8 % | 86,1 % |
| aemet | 70,1 % | 98,7 % |
| filmaffinity | 71,9 % | 99,7 % |
| rtve | 79,2 % | 100 % |
| correos | 81,4 % | 99,7 % |
| rtve/noticias | 84,4 % | 97,4 % |
| bbc | 89,4 % | 100 % |
| wikipedia | 93,6 % | 100 % |
| mdn | 98,0 % | 100 % |
| elcorteingles | 40,7 % | 86,4 % |

Varía unos puntos de una vez a otra, y El Corte Inglés mucho más (61 % y 86 % en dos medidas): manda su JavaScript, con turnos de hasta 0,7 s. El banco no cuenta que en el equipo se pinta también en mitad de un script (523), así que ahí es pesimista. En QEMU, con la
página de prueba: de 46 veces sin pintar a tiempo a 3, y pintar cada fotograma, de 96 a 36 ms.

## Comprobado

- `BANCO_SCROLL_MIRA=1` compone lo que enseñaría el núcleo y lo compara con la vista pintada entera: en 13 de las 14 webs y en `tests/web/1305/cabeceras.html` (de todo a la vez), ninguna vista distinta. En aemet.es la última vez no hubo con qué comparar: cambia sin parar.
- `test_motor_web_959 --solo=1305`; seis averías puestas a propósito, las seis detectadas. `prueba_compositor_1033.py` (QEMU), con las cabeceras nuevas.
- `BANCO_VENTANA=3` en 11 webs, mal 0. Con ASan y UBSan, sin avisos.

## Lo que queda

- La imagen se vuelca a la pantalla sin esperar al barrido: en un desplazamiento rápido puede verse un corte horizontal. Hace falta el T480s para medirlo y arreglarlo.
- Los fondos fijos (`background-attachment: fixed`) siguen repintando la vista.

## Archivos protegidos

`src/user/websvc.c`, `src/arch/x86_64/web_r3.c` y `src/core/web_r3_abi.h` (publicar y enseñar los fotogramas), con el permiso para los parches del navegador.
