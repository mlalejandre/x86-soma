# Parche 1227: la historia de cada ordenador, en SOMA PC y en SOMA MAC

<!-- SOMA_1227_FICHAS -->

Va encima del 1226. El plan está en [SOMA_MAC.md](SOMA_MAC.md).

## Qué hay

Cada ordenador tiene su ficha, y son veinte: los seis PC, los cuatro Mac que ya se encienden y los diez que vienen después. Se abre con el botón «Ficha» de su tarjeta o con «Historia», arriba. Tiene cuatro hojas:

- **Historia**: fotos, el año, los datos (presentación, constructor, precio, unidades) y cómo nació.
- **Por dentro**: el procesador, la memoria, el coprocesador, cómo funciona y una comparación de transistores con todos a la misma escala.
- **Programas**: los sistemas, los escritorios y lo que usaba todo el mundo.
- **¿Sabías que...?**: curiosidades y una pregunta.

Abajo va la línea del tiempo, con los PC por arriba y los Mac por debajo; los que SOMA aún no enciende salen huecos. Al pulsar uno se pasa a su ficha. «Usar este ordenador» lo deja elegido. Con el teclado: 1 a 4, las hojas; + y -, el siguiente y el anterior; espacio, bajar; Esc, volver.

En la Terminal: `abrir somapc ficha 386`, `abrir somamac ficha classic` y `abrir somapc fotos`.

## El texto

Está en `src/apps/maq_fichas.txt`, en UTF-8 y con una cosa por línea, y va dentro del núcleo tal cual: para corregir o añadir algo no hace falta tocar código. Las letras de cada línea están explicadas al principio. `test_fichas_1227` avisa si a una ficha le falta algo.

Apple nunca publicó las ventas por modelo: la ficha lo dice, y donde hay una estimación pone que lo es.

## Las fotos

Son de Wikimedia Commons, con su autor y su licencia a la vista. No van en la imagen de SOMA: la primera vez que hace falta una, SOMA la baja (netsvc, ring 3), la decodifica (imgdec, ring 3) y la guarda en `Mi unidad/SOMA FICHAS`. Después se ve sin Internet. «Bajar todas las fotos» las trae de una en una, con una pausa entre ellas. Mientras no está, sale un dibujo.

Una foto propia, en esa carpeta y con el mismo nombre, sustituye a la de Commons.

## Sin probar

La descarga de verdad desde Wikimedia: el entorno donde se hizo este parche no puede bajar de allí. Las direcciones se calculan como las calcula Commons, y tres se compararon con las que da su buscador. Si una foto no llega, la ficha lo dice y deja volver a probar.

## Pruebas

`test_fichas_1227` (el texto, las cuatro hojas en las dos ventanas y a varios tamaños, y las fotos con una red de mentira), ampliadas `test_pc_app_1203` y `test_mac_app_1224`, y en QEMU `tests/prueba_fichas_1227.py`.

## Archivos protegidos

No toca ninguno.
