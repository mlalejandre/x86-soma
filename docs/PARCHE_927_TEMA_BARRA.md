# Parche 927: la barra y los iconos con el tema claro (SOMA_927_TEMA_BARRA)

Petición: «con el tema claro, la parte superior se ha renderizado en oscuro; y el icono de captura no se distingue bien».

## Lo que pasaba

- **La barra (921)**: entre sus tres piezas se ve el fondo del escritorio. Con una imagen de fondo se copia la imagen; sin ella
  (el fondo liso), `fb_fondo_rect` rellenaba con el color que le daban tal cual, negro, sin pasarlo por el tema, como sí hace
  `fb_clear` con el resto del escritorio. Con el tema claro: una franja negra arriba.
- **La cámara de la barra**: los iconos de `sysicon` dibujan las líneas con `fb_line_aa` (que aplica el tema) pero las cajas, los
  círculos y los polígonos escribiendo píxeles a mano, sin tema. La cámara es casi toda una caja: con el tema claro, su cuerpo
  quedaba claro sobre claro y solo se veía la línea de arriba. Lo mismo, en menor medida, en otros iconos con partes rellenas.

## El arreglo

- `fb_fondo_rect` pasa el color por el tema (`tema_c`, como `fb_clear`).
- `fb_tema_color(c)` (nuevo en `fb.h`): el color como lo pintan las primitivas con el tema puesto. `r_circle`, `r_rbox` y
  `r_poly` de `sysicon.c` lo usan, así que todo el icono sigue el tema igual que sus líneas.

Con el tema oscuro no cambia nada (el tema oscuro no convierte colores).

## Pruebas

| Prueba | Resultado |
|---|---|
| `test_tema_barra_927`: el fondo de la barra y los rellenos de los iconos pasan por el tema; sin doble conversión | ok |
| QEMU, tema claro y oscuro: la barra sin franja negra, la cámara se ve en los dos | ok |

## De paso

- `tests/stubs_fb_nada.c` (el doble de fb de las pruebas, 916) lleva `fb_tema_color`: sin él, `test_iconos_240` no enlazaba.
- `test_stubs_fb_916` contaba las pruebas que enlazan ese doble buscándolo justo detrás de la prueba en el Makefile; el 926 puso
  `tests/stubs_selector.c` en medio en 16 de ellas y la cuenta bajó de 29 a 13 (por debajo del mínimo: fallaba). Ahora lo busca
  en toda la línea.
