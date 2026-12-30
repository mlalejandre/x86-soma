# Parche 1336: con zoom, todo crece igual: fotos, fondos, iconos, lienzos y formularios

<!-- SOMA_1336_ZOOM_ENTERO -->

Va encima del 1335. La línea de trabajo está en [NAVEGADOR_RESPONDE.md](NAVEGADOR_RESPONDE.md).

Al probar la pinza del 1334 con webs de verdad salieron cosas que no crecían con lo demás, o que se movían solas al ampliar. Casi todas venían de antes: pasaban igual con el zoom de Ctrl +. Ahora una página ampliada es la misma página, más grande.

## Lo que no crecía

- **Las fotos sin tamaño puesto** se quedaban como eran mientras lo de alrededor crecía.
- **Los fondos**, lo mismo. Y los **iconos recortados de una lámina** (un solo archivo con todos los iconos, que es lo habitual) salían vacíos o con el trozo que no era: la posición crecía y la lámina no.
- **Los lienzos** (`<canvas>`: gráficas, mapas, juegos), los marcos, los vídeos y los dibujos SVG sin medidas.
- **Las casillas, los botones de opción, los deslizadores** y otras medidas fijas de los formularios.
- En las tablas antiguas, `cellpadding` y `cellspacing` crecían el doble.

## Lo que se movía solo

- **Las transiciones**. Con `transition: all`, que es muy común, cada bloque se iba estirando poco a poco hasta su tamaño nuevo, porque para el motor «había cambiado el ancho». En filmaffinity, medio segundo después de ampliar, la portada seguía a medio camino. Ahora cambiar el zoom no pone en marcha ninguna transición.
- **Las fotos con varios tamaños** (`srcset`). A cada paso de la pinza el motor elegía otro archivo: la foto desaparecía mientras llegaba el nuevo y todo lo de alrededor se recolocaba. Ahora la foto sigue con el archivo que tenía.
- Una foto que se vuelve a pedir para verla más grande ya no se pierde si esa vez la red falla: se queda la que había.

## Cómo se ha medido

Herramienta nueva: **`tools/banco_web/pinza.py`**. Pinta cada página al 100 % y ampliada al 200 %, reduce la segunda a la mitad y cuenta qué parte de la ventana no coincide. Hace dos veces la del 100 % para descontar lo que la página mueve sola.

Con las 16 webs grabadas:

| | Antes | Ahora |
|---|---|---|
| Distintas al ampliar | 2 (filmaffinity 14 %, elmundo 7 %) | 1 (elmundo 7 %) |
| La peor de las demás | 4,8 % | 4,8 % |

Lo que queda por debajo del 5 % es el redondeo de las letras. Lo de elmundo es otra cosa, apuntada abajo.

Con las 151 páginas de `tests/web`, lo único que no coincide es ese redondeo.

## Lo que queda

- **Ampliar no es exacto.** Las medidas son puntos enteros, así que una letra de 16 al 172 % mide 28 y no 27,52. En una página larga eso se acumula: la de Wikipedia del lince queda un 3,7 % más corta al 172 %, y la de rtve un 6,8 %. Al 200 % casi no pasa. Importaba para la pinza: muy abajo en una página larga, lo que había bajo los dedos se iba de sitio. Arreglado en el [1337](PARCHE_1337_ANCLA.md).
- **Los scripts que colocan cosas con medidas en píxeles** (elmundo: el carrusel de juegos) se equivocan con la página ampliada, porque leen las medidas en puntos de pantalla. Ya estaba apuntado en el 1334.

## Por dentro

- `img_zoom` y `zpx` en `web_layout.c`: lo que mide una imagen por sí misma y las medidas fijas llevan el zoom. El generador de documentos (`docgen.c`) lo hacía por su cuenta para sus imágenes; ahora lo hace la maquetación para todos.
- La elección entre los archivos de un `srcset` se hace en medidas de la página, sin el zoom.
- `an_salta` en `web_anim.inc`: en la pasada de estilos que sigue a un cambio de zoom no nace ninguna transición, y las que estaban a medias se dan por acabadas.
- `ph_len` en `web_css.c`: los atributos antiguos que pasan a ser declaraciones se escriben sin el zoom.

## Pruebas

`tests/test_motor_web_959.py 1336` (`tests/web/1336`): 46 cosas distintas que al 200 % miden el doble; los fondos y los iconos de lámina al 100, 200 y 350 %; que cambiar el zoom no anima nada ni cambia de foto, y que las transiciones de la página siguen yendo. El test entero: 562 bien, 0 mal. `tests/prueba_pinza_1334.py`, en QEMU, sigue bien.

## Archivos protegidos

`src/apps/web_page.c` (qué archivo de un `srcset` toca y la foto que se queda si la red falla). El autor dio permiso el 30 de diciembre de 2026.
