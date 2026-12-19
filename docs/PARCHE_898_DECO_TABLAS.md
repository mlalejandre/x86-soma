# Parche 898 — El Deconstructor lee la compresión propia de cada juego con el código del juego

<!-- SOMA_898_DECO_TABLAS -->

Segundo de la serie para convertir el Deconstructor en una herramienta de mods que sirva para cualquier ROM. El 896 rastreaba de
dónde sale cada byte que llega a la pantalla. Lo que no estaba tal cual en la ROM se quedaba en `tiles/origen.txt` como
«comprimido con una compresión que aún no se sabe leer». Este parche lo lee, y además encuentra lo que **no se vio al jugar**.

## La idea

Cada juego descomprime con su propia rutina, así que el Deconstructor no necesita conocer el formato: le basta con saber llamar
a esa rutina.

1. **Al jugar se apuntan dos cosas.**
   - Las llamadas a rutinas (`jsr`, `bsr`): de cada una se guardan los registros de la entrada cuando alguno de `a0`–`a6` apunta
     a datos de la ROM.
   - Quién lee cada trozo de 64 bytes de la ROM: la rutina más interna y las tres de fuera. Lo dice el rastreo del 896, que ya
     mira cada dato que se lee (`deco_lee` en `md_core.c`).
2. **La receta.** Para cada trozo comprimido que se vio descomprimir, se busca una rutina que lo leyó y una entrada suya con un
   registro apuntando dentro del trozo, o justo antes. Esa rutina se vuelve a llamar en una **copia de la consola**:
   - el estado del final de la partida, sin interrupciones;
   - la dirección de vuelta está trucada, para pararse cuando vuelve;
   - lo que da se recoge de lo que escribe en la RAM o por el puerto de datos del VDP.

   La receta vale solo si cumple dos condiciones:
   - lo que sale son **tiles que se vieron en pantalla**;
   - el registro manda: con el registro movido 2 bytes sale otra cosa. Esto descarta un registro que solo apuntaba cerca por
     casualidad.
3. **Lo que no se vio.** Con cada receta se prueban también otras direcciones:
   - las demás que esa rutina recibió en ese registro;
   - las **tablas de la ROM** donde está la dirección de un trozo visto (de 4 a 16 bytes por entrada);
   - los `lea (xxx).l`, `movea.l #xxx` y `lea xxx(pc)` al mismo registro, en toda la ROM (también en código que no se ejecutó).

   Cada dirección se llama en la copia. Si da tiles, es un trozo de gráficos más; si da otra cosa (niveles, mapas), va a
   `datos/juego_XXXXXX.bin`. Una llamada que en 300.000 instrucciones no escribe nada se corta.

Lo descomprimido puede llevar un mapa de tiles delante (los fondos de Dragon's Castle lo llevan). Entonces se toma el tramo de
tiles que llega hasta el final.

## Lo que sale

- `tiles/juego_XXXXXX.png`: lo que da la rutina del juego, como los demás comprimidos (16 grises). En el código va
  `incpng "tiles/juego_XXXXXX.png", juego, bytes, tiles, desde, $firma`, con una nota que dice qué rutina lo descomprime.
- `tiles/comprimidos.bin` lleva sus bytes de verdad. Al volver a montar:
  - si el PNG no ha cambiado (la firma), van esos bytes y sale la misma ROM;
  - si ha cambiado, el montaje dice que esa compresión aún no se sabe rehacer. Volver a meter dibujos cambiados es el siguiente
    parche de la serie.
- `juego.txt` cuenta, en «leído con el código del juego»:
  - cuántas compresiones propias hay;
  - cuántos trozos y tiles se han leído;
  - cuántos trozos no se vieron al jugar;
  - cuántos trozos no son gráficos.

  Esos trozos ya no salen como «comprimido sin leer» en la cuenta de la ROM ni en `tiles/origen.txt`.

## Comprobado con juegos libres, frente a su código fuente

| juego (licencia) | antes | ahora |
|---|---|---|
| Dragon's Castle (zlib) | 10,2 % de la ROM comprimido sin leer | 2,3 %: 7 trozos SLZ, 1.236 tiles, 1 que no se vio (el fondo de la azotea) y 3 de datos |
| Miniplanets (zlib) | 7,0 % comprimido sin leer; 1,2 % gráficos | 0,8 %; 10,6 % gráficos: 2 compresiones, 21 trozos, 4.105 tiles, 3 que no se vieron, 10 de datos |

Lo que da la rutina del juego se ha comparado byte a byte con los `.4bpp` sin comprimir del código fuente de cada juego:

- **Dragon's Castle:** los 4 que hay coinciden (enemigos, decorado, comunes del juego y la azotea, que no se vio al jugar).
- **Miniplanets:** coinciden 18 de los 19 que están en la ROM. El que falta (`stars`) es de 8 tiles.

El trozo de antes de los enemigos de Dragon's Castle sigue como «sin leer»: no es un comprimido. Son los sprites de Merlina, que
el juego copia a trozos.

Deconstruir tarda unos 4 s más en Miniplanets (de 2 min 4 s a 2 min 9 s).

## La prueba

`tests/test_deco_898.c` monta un cartucho con una compresión inventada (pares veces/byte) y una tabla de tres trozos. Al jugar solo
se descomprime el primero, con una rutina que recibe el trozo en `a0`. Se comprueba:

- que salen los tres como `tiles/juego_*.png` con el dibujo exacto, y que dos no se vieron;
- que `comprimidos.bin` lleva justo lo que lee la rutina;
- que la carpeta da la misma ROM, y que con un dibujo cambiado el montaje lo dice.

Sin las tablas (mutación), fallan 7 comprobaciones.
