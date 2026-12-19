# Parche 901 — El mod como parche IPS, para compartirlo sin la ROM

<!-- SOMA_901_DECO_IPS -->

Quinto de la serie del Deconstructor como herramienta de mods. Con 899 y 900 ya se cambian gráficos y personajes y se vuelve a
montar la ROM. Pero un mod no se comparte como ROM: la ROM es del juego. Se comparte como **parche**, y el formato de siempre es IPS.
Cualquier programa de parches (o un emulador) lo aplica a la ROM que tenga cada uno.

## Lo que cambia (en todas las consolas del Deconstructor)

- **Al deconstruir**, la carpeta guarda una copia de la ROM de partida: `original.bin`.
- **Al reconstruir**, si la ROM que sale no es la original (el SHA-256 de `juego.txt`), se escribe también **`mod.ips`**: lo que hay
  que cambiar en `original.bin` para tener la nueva. `deco_res` dice cuántos bytes tiene (`ips_tam`).
- En la Mega Drive, `LEEME.txt` lo explica.

`deco_ips_hace` sigue el formato IPS de siempre:

- empieza con `PATCH`;
- cada trozo lleva 3 bytes de dirección, 2 de largo y los bytes; un trozo de un mismo byte repetido va con largo 0, cuántos y el
  byte;
- acaba con `EOF`;
- si la ROM nueva es más corta, `EOF` va seguido de 3 bytes con su tamaño.

Los trozos se cortan cuando hay 8 bytes iguales seguidos, y como mucho tienen 65.535 bytes. Ningún trozo empieza en `$454F46`: esos
tres bytes se leerían como `EOF`, así que el trozo empieza uno antes. Llega hasta 16 MB.

`deco_ips_aplica` hace lo contrario, para las pruebas y para quien quiera aplicar un parche desde SOMA más adelante.

## Comprobado

- **`tests/test_deco_901.c`**: con una ROM de 5 MB, el parche se hace y se aplica, y da la segunda ROM byte a byte en todos los
  casos:
  - sin cambios;
  - 200 cambios sueltos;
  - un trozo de 70.000 bytes;
  - 5.000 bytes iguales;
  - un cambio justo en `$454F46`;
  - una ROM 4 KB más larga;
  - una ROM acortada a 1 MB.

  Un parche roto no se aplica.
- **`tests/test_deco_899.c`** comprueba además, en su mod con SLZ, que `original.bin` es la ROM de antes y que `mod.ips`, aplicado
  a ella, da la nueva.
- **El mod de Dragon's Castle del 899** (los enemigos en espejo) sale como un `mod.ips` de 4.226 bytes. Aplicado con otra
  implementación de IPS, escrita aparte en Python, da exactamente la ROM reconstruida.
