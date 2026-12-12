# Parche 735 — Carátulas que no se encontraban, y los textos del Atari 2600

Marcador: `SOMA_735_CARATULAS` y `SOMA_735_ATARI_FOSFORO`

## Carátulas: «Ese juego no tiene carátula en libretro-thumbnails»

**El fallo.** En la ficha de *Aaahh!!! Real Monsters* (Mega Drive), «Buscar» decía que no había carátula, pero sí la hay: el
archivo `Aaahh!!! Real Monsters (USA).png` está en el repositorio de libretro-thumbnails en GitHub. El nombre del catálogo era
el correcto.

Desde el parche 725 hay dos servidores para la misma imagen: `thumbnails.libretro.com` y su copia en GitHub
(`raw.githubusercontent.com/libretro-thumbnails/...`). El problema estaba en cuándo se pasaba al segundo: **solo si el primero
no contestaba**. Si contestaba sin la imagen, no se probaba GitHub y se daba por hecho que no había carátula. Eso pasa:

- con un 404 de un archivo que sí está en GitHub (el servidor de libretro no siempre está al día);
- con una página de «comprobando tu navegador» que llega con un 200.

**El arreglo** (`src/apps/jt_caratula.c`):

- Cada nombre se prueba en los dos servidores. Solo se da por perdido si ninguno trae una imagen de verdad: un PNG que imgdec
  (ring 3) sabe leer.
- Un servidor que contesta con algo que no es una imagen pasa al final de la cola en esa tanda, para no gastar una petición por
  nombre.
- Si la imagen se baja pero no se puede guardar en `<carpeta de ROM>/caratulas`, ahora se dice así, en vez de «no tiene
  carátula».

## Atari 2600: textos y dibujos con líneas que faltan

**El fallo.** En *Ms. Pac-Man*, con cualquier imagen (CRT incluido), a los textos les faltaba la mitad de las líneas:
«COPYRIGHT ATARI 1983» se leía como rayas sueltas, y al logo y a los fantasmas les faltaban filas.

**La causa.** No es el filtro CRT: la consola pinta así. El Atari 2600 no puede poner 20 letras en una línea, así que muchos
juegos pintan unas líneas en un cuadro y las demás en el siguiente. En una tele de tubo, el fósforo sigue brillando entre cuadros
y el ojo ve el texto entero. SOMA enseñaba un solo cuadro. Además, al saltarse cuadros cuando iba justo de tiempo, podía enseñar
siempre la misma mitad.

**El arreglo** (`src/apps/a26.c`, `emu_sis.c`):

- El «fósforo»: la imagen del Atari es la media de los dos últimos cuadros, como el modo fósforo de Stella.
  - Lo que no cambia sale igual, píxel a píxel.
  - Lo que se pinta un cuadro sí y otro no sale entero, a media luz y sin parpadeo.
  - Lo que se mueve deja una estela de un cuadro, muy leve.
- El Atari dibuja todos los cuadros, también los que no se enseñan. Es barato (160 puntos por línea) y el fósforo necesita los
  dos.

## Pruebas

- `tests/test_caratula_698.c` (+5):
  - libretro contesta con una página y la carátula llega de GitHub (con *Aaahh!!! Real Monsters* del catálogo);
  - libretro da 404 y la carátula llega de GitHub;
  - una imagen bajada que no se puede guardar se cuenta.
- `tests/test_a26_690.c` (+4):
  - un cartucho de 4 KB, hecho a mano, que pinta las líneas pares en un cuadro y las impares en el siguiente;
  - sin fósforo falta una línea de cada dos;
  - con fósforo salen todas, a media luz;
  - una imagen quieta sale idéntica.
- `prueba_consolas_577.py` (`SOLO=a26`, en QEMU): 16 de 16.
