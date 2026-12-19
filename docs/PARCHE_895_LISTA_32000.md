# Parche 895 — La lista de juegos llega a 32.000 ROM, y juntarla ya no frena el escritorio

<!-- SOMA_895_LISTA_32000 -->

Quinto de la serie de la búsqueda de ROM. La colección del autor ronda las 15.000 ROM «o algo más», y la lista de Consolas tenía
un tope de **16.384**. Las que no cabían no salían, y nadie lo decía.

## Qué cambia

- **El tope pasa a 32.000 ROM** (`LIB_MAX`) en x86_64. En aarch64 (Raspberry Pi) sigue en 16.384: la lista es estática y con
  el doble la imagen del núcleo invadiría el montón. Los índices de la lista son de 16 bits (hasta 32.767), así que caben sin tocar las
  fichas. El índice de las ya conocidas pasa a 65.536 huecos.
- **Si aun así no caben**, al acabar se dice: «Tu lista de juegos está llena (32.000): N ROM no caben».
- **Sin comparaciones de todas contra todas.** Al encontrar una ROM, se comprobaba si ya estaba comparándola con todas las
  encontradas. Y al pasarlas a la biblioteca cada segundo, en el escritorio, cada una con toda la biblioteca. Con 32.000 eran
  cientos de millones de comparaciones. Ahora las dos cosas van por un índice: el de la búsqueda crece con ella, y el de la
  biblioteca se hace en cada vuelta (32.000 pasos), por si algo la cambió entre medias.
- **La lista guardada** (`/etc/juegoteca_roms.txt`, unos 2 MB con 20.000 ROM) **se escribe en un hilo aparte** («roms-lista», de
  fondo). Antes la escribía el escritorio al acabar la búsqueda, y cada 10 s mientras tanto. Si llega una lista nueva antes de que
  acabe de escribirse la anterior, solo se escribe la última.

## Medido (QEMU, `tests/prueba_buscar_roms_894.py` con 20.000 ROM en 25 carpetas, Consolas abierta)

| | 894 | **895** |
|---|---|---|
| ROM en la lista | 16.384 (el resto, fuera sin aviso) | **20.000** |
| la búsqueda | — | **18,5 s** |
| el escritorio: la vuelta más larga | 863 ms (el cuadro de la Juegoteca, al guardar la lista) | **190 ms** |
| la lista guardada | — | 1.902.114 bytes, entera |

Lo que queda de esos 190 ms es pintar Consolas cuando llega la lista, bajo emulación.

## Pruebas

- `tests/prueba_buscar_roms_894.py` comprueba además que la lista guardada está entera (`stat`), ya que ahora se escribe en
  otro hilo. Con `… soma.iso 20000`, que caben las 20.000.
- `test_caratulas_todas_834`: el tope nuevo.
- `test_mdapp_372` y `test_nes_379` (Consolas en el anfitrión, con su biblioteca): bien.
