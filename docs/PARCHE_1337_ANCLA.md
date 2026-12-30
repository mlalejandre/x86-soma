# Parche 1337: la pinza ya no se va de sitio en las páginas largas

<!-- SOMA_1337_ANCLA -->

Va encima del 1336. La línea de trabajo está en [NAVEGADOR_RESPONDE.md](NAVEGADOR_RESPONDE.md).

Arregla un fallo del 1334 que no salió en sus pruebas, porque se hicieron cerca del principio de una página sencilla.

## Qué pasaba

Al ampliar, la ventana calculaba dónde quedarse multiplicando: «estaba en el punto 9.400, amplío al 172 %, voy al 16.168». Pero **ampliar no es exacto**. Las medidas son puntos enteros y los renglones se parten por otro sitio, así que la página de Wikipedia del lince mide al 172 % un 3,7 % menos de lo que saldría de multiplicar.

Cerca del principio no se nota. Muy abajo, sí: en esa página, a 9.000 puntos del principio, lo que había bajo los dedos **se iba 559 puntos**, más de media pantalla. Ampliabas un párrafo y aparecías en otro.

## Qué hace ahora

No se calcula: **se coge lo que hay bajo los dedos y se lleva**.

- Al empezar la pinza, el motor apunta qué elemento hay bajo los dedos y en qué parte de él. Si es grande (una columna entera), se queda con el hijo que esté a esa altura.
- Cada vez que recoloca la página a otra ampliación, la desplaza para que eso quede otra vez bajo los dedos.
- Cada fotograma dice dónde ha quedado lo apuntado. La ventana, mientras estira el fotograma que tiene, lo pone por ahí. Se hace con el mismo fotograma que se va a pintar, para que no haya un cuadro descolocado cada vez que llega uno nuevo.
- Tras soltar, la página aún se mueve un poco sola: llegan las fotos a su tamaño nuevo, se parte un renglón. Durante un segundo y medio lo apuntado se mantiene en su sitio. Se deja en cuanto alguien desplaza la página.
- Si a media pinza un dedo arrastra, lo apuntado va con él.

## Medido

Con webs grabadas, muy abajo en la página, se compara lo que hay bajo los dedos antes y después de ampliar:

| Web | A qué altura | Ampliación | Multiplicando se iría | Ahora |
|---|---|---|---|---|
| rtve.es/noticias | 8.200 | 172 % | 888 puntos | 0 |
| Wikipedia (lince) | 9.000 | 172 % | 559 | 0 |
| elmundo.es | 3.000 | 300 % | 391 | 0 |
| MDN | 3.000 | 250 % | 349 | 0 |
| rtve.es/noticias | 2.000 | 300 % | 343 | 0 |
| rtve.es/noticias | 5.000 | 250 % | 224 | 0 |
| elmundo.es | 5.000 | 230 % | 13 | 0 |
| xataka.com | 5.000 | 250 % | 2 | 0 |

«Se iría» es la diferencia entre el desplazamiento que sale de multiplicar y el que deja lo apuntado bajo los dedos. «Ahora» es lo que se mide en la imagen: cuánto hay que mover lo de después para que case con lo de antes.

Sin mantener lo apuntado tras soltar, en rtve y elmundo quedaban de 12 a 52 puntos de error: era la página moviéndose después.

## Por dentro

- `wp_ancla`, `wp_ancla_donde` y `ancla_sigue` en `web_page.c`. `wp_zoom` tiene el modo 4: lo apuntado queda en el punto que se le diga.
- `W3C_ZOOM` con modo 3 apunta y con modo 4 amplía. El estado del proceso lleva `frame_anc`: dónde está lo apuntado en el último fotograma.
- `web_r3_blit_ancla` en `web_r3.c` coloca y pinta con un solo fotograma. `web_r3_blit` y `web_r3_blit_pinza` comparten ahora su cuerpo con él.
- En `browser.c`, `pin_empieza`, `pin_mueve` y `pin_pinta`. Ctrl 0 usa lo mismo, con el centro de la ventana.

## Lo que queda

- Si lo que hay bajo los dedos es algo fijo de la ventana (una cabecera), no hay nada que apuntar y se vuelve a la cuenta de multiplicar.
- Los scripts que colocan cosas con medidas en píxeles siguen equivocándose con la página ampliada (ver el 1334).

## Pruebas

- `tests/test_motor_web_959.py 1337` (`tests/web/1337`): una página larga con letra de 15 puntos, que no crece exacta. A 5.300 puntos del principio, una marca bajo los dedos sigue bajo ellos al 172 y al 337 %, y se comprueba que no es lo que saldría de multiplicar.
- `tests/prueba_ancla_1337.py`: lo mismo en QEMU, con el navegador de verdad y la orden `tactil pinza`: ampliar, reducir, ampliar llevándose la página y volver.
- `tests/prueba_pinza_1334.py` sigue bien.

No se ha probado con una pantalla táctil de verdad.

## Archivos protegidos

`src/apps/web_page.c` (apuntar y seguir lo que hay bajo los dedos), `src/user/websvc.c` (la orden y lo que publica cada fotograma), `src/core/web_r3_abi.h` (tres campos más al final del estado y dos modos de `W3C_ZOOM`) y `src/arch/x86_64/web_r3.c` y `web_r3.h` (colocar y pintar con el mismo fotograma). El autor dio permiso el 30 de diciembre de 2026.
