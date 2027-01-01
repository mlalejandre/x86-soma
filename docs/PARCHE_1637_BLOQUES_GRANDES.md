# Parche 1637: los bloques grandes, aparte y con páginas de 2 MiB

<!-- SOMA_1637_BLOQUES_GRANDES -->

Va encima del 1636.

El montón del núcleo era uno solo. Las pantallas, las copias de las ventanas y las fotos (bloques de varios MiB) iban mezcladas con miles de bloques pequeños. Eso traía dos problemas:

- **La memoria no volvía.** Al cerrar algo grande, el montón solo se encogía si ese bloque era el último. Bastaba uno pequeño detrás para que se quedara.
- **Páginas de 4 KiB para todo.** La pantalla del T480s son 2025 páginas, y el procesador recuerda 1536. Recorrerla entera obligaba a volver a buscarlas.

Ahora los bloques de 1 MiB o más van en una zona de direcciones propia (`src/arch/x86_64/mem_grande.c`), con páginas de 2 MiB donde caben: la pantalla son 29.

| QEMU, 1 GiB, ventanas al 60 % | 1634 | 1637 |
|---|---|---|
| Con una ventana | 92,5 MiB | 80,5 MiB |
| Tras cerrar todo | 92,5 MiB | 79,5 MiB |

La tabla incluye lo del 1636. Cuánto se acelera en el portátil lo dirá `escritorio banco`.

## Cómo aguanta

- **Un bloque que se suelta se guarda hasta 10 segundos**, y 48 MiB como mucho. El escritorio pide los mismos tamaños en cada fotograma, y así no hay que preparar las páginas cada vez. Si falta memoria, eso es lo primero que se devuelve.
- **Detrás de cada bloque queda un hueco sin memoria.** Escribir más allá es un fallo en el acto, en vez de estropear al vecino.
- **Cada bloque empieza unas páginas después de la frontera de 2 MiB**, distintas de uno a otro. Alineados igual, al copiar de uno a otro se expulsaban de la TLB: en QEMU, volcar la pantalla pasaba de 6 a 80 ms.
- Si no hay 2 MiB seguidos (equipos de 512 MiB), usa páginas de 4 KiB. Si tampoco puede, va al montón de siempre.
- La zona está a partir de 1 TiB, en un sitio al azar en cada arranque, y los procesos no la ven (940).
- `soma.grandes=off` en GRUB lo quita. aarch64 no cambia.

`heap` enseña cuántos hay, las páginas de 2 MiB y lo guardado.

## De paso

`oomtest` daba «HAY FALLOS» desde que las pilas de los hilos van en sitios al azar (606): contaba como marcos perdidos las tablas de páginas que esas pilas estrenan. Ahora las descuenta y pasa.

## Pruebas

- `tests/test_bloques_grandes_1637.c`: el asignador de verdad sobre una memoria física simulada. 9000 peticiones al azar comprobando que ningún bloque pise a otro, falta de memoria en cada paso sin perder un marco, doble liberación, desbordamientos y el hueco de detrás.
- `oomtest` y `heap prueba` en QEMU, con 512 MiB y con 1 GiB.
