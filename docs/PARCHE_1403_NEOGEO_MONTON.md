# Parche 1403: los juegos de Neo Geo más grandes, también en `.zip`

<!-- SOMA_1403_NEOGEO_MONTON -->

Va encima del 1402. Desde el 1400 cabe un cartucho de 174 MiB, el máximo de la AES y la MVS, pero solo en `.neo`. Un `.zip` ocupa a la vez el
archivo y el juego descomprimido, y el proceso de las consolas tenía 192 MiB: a partir de unos 100 no se abría.

## Qué cambia

- El proceso de las consolas puede pedir hasta **384 MiB** (`SBX_HEAP_TOPE`). Entra el cartucho más grande y su `.zip` a la vez, aunque el `.zip`
  no comprima nada.
- La memoria se toma según se usa: un juego pequeño gasta lo mismo que antes.
- El resto de los procesos aislados (imágenes, red, correo, compresor...) siguen con su tope de siempre, `SBX_HEAP_MAX`.
- La región compartida de las consolas pasa a `0x8030000000`, para dejar sitio. Si se pisaran, no compila (`emusvc.c`) y el núcleo no lanza el
  proceso (`usermode_exec_ex` ya lo comprobaba).

Toca `src/core/sbx_abi.h`, que está en `protected.txt`: solo añade una constante.

## Lo que falta

- En AArch64 el emulador va dentro del núcleo y el límite es su memoria.
- El Deconstructor sigue con 192 MiB: deshace juegos medianos, no los más grandes.

## Pruebas

`tests/prueba_neogeo_grande_1401.py`: el cartucho de 173,5 MiB en `.neo` y en un `.zip` de 160 MiB con el mismo cartucho lleno (casi no
comprime), desde un pendrive, en SOMA arrancado en QEMU con 2 GiB. Los dos se juegan y el inspector ve su sprite.
