# Parche 899 — Gráficos en SLZ: el Deconstructor los reconoce y los vuelve a comprimir

<!-- SOMA_899_DECO_SLZ -->

Tercero de la serie del Deconstructor como herramienta de mods. El 898 leía la compresión propia de cada juego con la rutina del
propio juego. Un dibujo cambiado no se podía montar: hacía falta saber comprimir en ese formato. Este parche lo hace para **SLZ**, la
compresión de los juegos de Sik (Dragon's Castle, Miniplanets y otros juegos libres de la comunidad).

## El formato

- 2 bytes con lo que ocupa descomprimido (big endian).
- Después, de 8 en 8, un byte de banderas, la de más peso primero:
  - `0`: un byte tal cual;
  - `1`: una copia en 2 bytes. Los 12 bits altos son la distancia hacia atrás menos 3 (de 3 a 4.098); los 4 bajos, el largo menos
    3 (de 3 a 18).

`md_slz_lee` lo descomprime. `md_slz_hace` lo comprime buscando el mejor camino: en bits, de atrás adelante, con cadenas de
coincidencias de hasta 4.096 candidatos.

## Cómo se reconoce

No se adivina. Para cada trozo que el 898 leyó con la rutina del juego, se descomprime también como SLZ. Es SLZ si sale **lo mismo
que dio la rutina del juego**, gastando los mismos bytes (o uno más, el relleno para que el siguiente empiece en par). El juego hace
de juez.

## Lo que cambia en la carpeta

- En el código, esos trozos van como `incpng "tiles/juego_XXXXXX.png", slz, bytes, tiles, desde, sal`. `sal` es dónde empiezan los
  tiles dentro de lo descomprimido: los fondos de Dragon's Castle llevan delante un mapa de tiles.
- Al montar:
  - si el dibujo es el mismo, van los bytes de verdad (`comprimidos.bin`) y sale la misma ROM;
  - si ha cambiado, se descomprime el original, se ponen los tiles nuevos en su sitio (el mapa de delante no cambia) y se comprime
    de nuevo;
  - si no cabe en lo que ocupaba, el montaje lo dice: cuántos bytes ocupa y cuántos caben. Lo que sobra va a cero, porque el juego
    no lo lee.
- `juego.txt` dice cuántos trozos son SLZ y que se pueden cambiar.

Los que no son SLZ siguen como en el 898: se ven y se copian, pero cambiados no se montan.

## Comprobado

**El compresor, frente al de Sik.** Con los 33 archivos `.slz` de los códigos fuente de Dragon's Castle y Miniplanets:

- todos van y vuelven bien;
- los 33 salen más pequeños que con la herramienta original (de 4 a 180 bytes menos), en 15 ms en total.

Así un dibujo cambiado con la misma complejidad cabe en su sitio.

**Un mod de verdad, con Dragon's Castle (libre, zlib):**

1. Se deconstruye: 6 de los 7 trozos leídos con la rutina del juego son SLZ.
2. En `tiles/juego_00CCEC.png` (los enemigos) se pone en espejo cada tile de las 4 primeras filas (64 tiles) y se vuelve a montar.
3. La ROM nueva solo cambia dentro del trozo de los enemigos ($00CCF3–$00DD67).
4. Al deconstruirla otra vez, la rutina del propio juego da el dibujo en espejo, y el juego arranca y se juega igual.

**`tests/test_deco_899.c`.** Un cartucho con su propio descompresor SLZ escrito en 68000 y una tabla de dos trozos comprimidos con
`md_slz_hace`. Se comprueba:

- que los dos salen como SLZ, y sin cambios sale la misma ROM;
- que con el dibujo del primero cambiado, la ROM nueva lo lleva comprimido en su sitio y el resto igual;
- que al deconstruirla, lo que el juego pone en pantalla con **su** descompresor es el dibujo nuevo;
- que un dibujo que no cabe (ruido) da el aviso.

Sin el reconocimiento (mutación), fallan 5 comprobaciones.
