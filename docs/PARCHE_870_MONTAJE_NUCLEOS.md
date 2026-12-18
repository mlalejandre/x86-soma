# Parche 870 — Componer el montaje en varios núcleos, y páginas servidas al momento

<!-- SOMA_870_MONTAJE_NUCLEOS -->

## 1. Componer cada fotograma del montaje en todos los núcleos

Con el 869, el codificador ya no limitaba la exportación del montaje: lo que quedaba era el núcleo componiendo cada fotograma
(`mj_compone`: escalar cada clip a la salida con interpolación bilineal, color y filtros, fundidos, deslizamientos y la luz del
fundido a negro). Todo eso se hacía en el núcleo 0, también en la vista previa.

Ahora la composición va **por franjas de filas** (`compone_filas`, `montaje_core.c`). Todo lo que hace es fila a fila, así que
cada franja es independiente y el resultado es **idéntico píxel a píxel** al de componer de una vez. Lo que se calcula una vez por
fotograma (las tablas de color de cada clip y dónde va cada imagen) se prepara antes. Quien reparte las franjas lo dice el núcleo
(`mj_pon_reparte(smp_parallel)` al abrir el motor del montaje); sin él, como antes. Los títulos (`mj_capa`) siguen igual: son
pequeños.

En QEMU con 2 núcleos, exportar el montaje de la prueba del 631 (212 fotogramas a 1080p con sonido) tarda:

| | 869 | 870 |
|---|---|---|
| La exportación entera | 45,9 s | 27,1 s |
| Codificación en ring 3 | 16,5 s | 13,3 s |

La segunda medida se hizo con otra batería de pruebas corriendo a la vez en la misma máquina.

## 2. Los fallos de página de los hilos de cálculo, servidos al momento

El 867 hizo que el núcleo 0 sirviera las páginas nuevas que piden los hilos de cálculo, pero solo en las llamadas al sistema del
proceso o en el tic del reloj. Con el hilo principal calculando, cada página esperaba al siguiente tic, hasta 1 ms. Ahora el
secundario, al pedir una página, avisa al núcleo 0 con una IPI (vector 67, `AVISO_VECTOR`). Si esa interrupción cae sobre el
proceso dueño en ring 3 (el caso seguro, el mismo que el tic), la página se sirve en el acto (`usermode_aviso_hilos`). Si el núcleo
0 estaba en otra cosa, se sirve como antes.

Se vio al probar a pintar el navegador con hilos de cálculo: el primer fotograma, con cientos de páginas nuevas de la superficie,
pasó de unos 390 ms a unos 64 en QEMU. Esa parte del navegador no se incluye: repartir sus operaciones de dibujo una a una no ganó
nada medible (cada relleno o imagen de una página es demasiado pequeño para repartirlo). Para acelerarlo de verdad habría que
pintar la página entera por franjas, y eso exige que todo el pintado del motor web aguante varios hilos a la vez.

## Pruebas

- `tests/test_montaje_870.c` (en `make test`): un montaje con dos vídeos y una foto (Ken Burns), fundido, deslizamiento y fundido
  a negro, filtros y viñeta. Para muchos instantes, a 640×360 y a 1080p, compone de una vez y repartido en 2, 3 y 7 trozos hechos
  al revés: las 630 composiciones son iguales bit a bit. `test_montaje_627`, `628` y `630` siguen bien.
- `tests/prueba_montaje_631.py` (QEMU, exportar a 1080p): 11 de 11.
- `sbx test` (en `make ci-nucleo`): los hilos con memoria nueva del 867, ahora con el aviso.
- `make test`, `make ci-nucleo` y `github_check.py`.
