# Parche 900 — Una hoja por personaje con todos sus cuadros

<!-- SOMA_900_DECO_PERSONAJES -->

Cuarto de la serie del Deconstructor como herramienta de mods. Lo pidió el autor: como otros desensambladores, poner en un solo
mapa todos los sprites de cada personaje. Hasta ahora salían sueltos en `sprites/`, hasta 120 archivos, cada uno un grupo de
sprites que se tocaban en una foto.

## Cómo se sabe qué es cada personaje

Mientras se juega, de cada grupo de sprites de cada foto (cada 6 cuadros; al explorar, cada 12) se apunta:

- dónde está (el centro);
- su tamaño;
- su paleta;
- qué cuadro es.

Después:

- **El mismo objeto.** Un grupo de una foto y el de la foto siguiente son el mismo objeto si están a menos de 24 píxeles, tienen la
  misma paleta y un tamaño parecido. Sus cuadros son del mismo personaje.
- **Otro igual.** Los que comparten un cuadro también son el mismo personaje, como otro enemigo igual.
- **Los fundidos.** Los cuadros con los mismos tiles en el mismo sitio que solo cambian de color quedan en uno, el más claro.

Los grupos se forman ahora con los sprites que se tocan **y tienen la misma paleta**. Así un texto o un efecto con otra paleta que
pasa por encima (el «PAUSE» de Dragon's Castle) ya no se pega al personaje. Lo que usa la misma paleta, como la magia de Merlina,
sigue con él.

## Lo que sale

- `personajes/personaje_NN.png`: cada personaje con 2 cuadros o más.
  - Todos sus cuadros en una hoja, con sus colores y fondo transparente, por orden de aparición.
  - Hasta 8 por fila, cada uno en su celda.
- `personajes/personajes.txt`: de qué sprites sale cada hoja.
- `vistas.txt` lleva también las hojas. Se editan como los sprites, con los colores de su paleta: «Reconstruir» lleva cada trozo
  de 8x8 cambiado a su tile de la ROM.
- `juego.txt` cuenta los personajes y los cuadros; `LEEME.txt` explica la carpeta.

Caben 240 sprites distintos en vez de 120. Los repetidos y los de cuando la lista ya está llena siguen contando para saber qué es
cada personaje.

## Comprobado

**Con Dragon's Castle (libre):** salen 22 hojas con 135 cuadros, entre ellas:

- Merlina andando, saltando, agachada, atacando y haciendo magia;
- el fantasma, las explosiones, la puerta y el caballero;
- la vida (corazones) y el marcador.

La carpeta sigue dando la misma ROM.

**`tests/test_deco_900.c`:** un cartucho con un personaje que cruza la pantalla con una animación de 3 cuadros. Se comprueba:

- que sale una hoja con exactamente esos 3 cuadros (36x12) y que `juego.txt` y `vistas.txt` la llevan;
- que sin tocar nada sale la misma ROM;
- que un píxel cambiado en un cuadro de la hoja cambia justo su tile en la ROM, y nada más.

Sin las hojas (mutación), fallan 4 comprobaciones. Las pruebas de antes del Deconstructor de la Mega Drive (734, 776, 887, 889,
896, 898 y 899) siguen bien.
