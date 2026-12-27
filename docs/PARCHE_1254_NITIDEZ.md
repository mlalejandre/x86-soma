# Parche 1254: la pantalla de SOMA PC y SOMA MAC, más nítida y más ligera

<!-- SOMA_1254_NITIDEZ -->

Va encima del 1253. El plan está en [SOMA_MAC.md](SOMA_MAC.md).

## Qué cambia

SOMA PC agrandaba la imagen mezclando cada punto con los de al lado, como un vídeo. Con letras y ventanas (MS-DOS, Windows) se veía borroso.

Ahora cada punto del ordenador es un bloque de un solo color. Solo se mezcla el punto de la pantalla que cae justo entre dos bloques. Las letras salen con el borde limpio y todas las líneas miden lo mismo, sin los escalones desiguales de agrandar a lo bruto.

SOMA MAC hace lo mismo cuando la ventana no da para un número entero de veces. Cuando da, sigue igual.

También cuesta menos. En pantalla completa de 1920 por 1080, compilado como el núcleo:

| Pantalla | Antes | Ahora |
|---|---|---|
| Windows a 640 x 480 | 3,3 ms | 2,1 ms |
| MS-DOS (720 x 400) a todo el ancho | 4,2 ms | 2,4 ms |
| Windows a 1024 x 768 | 3,9 ms | 3,3 ms |

## Cómo está hecho

`fb_blit_scale_nitida` (`src/drivers/fb.c`) comparte la cuenta con `fb_blit_scale_suave`, que no cambia: vídeos, películas y miniaturas siguen igual. Una fila de la pantalla igual que la de encima se copia.

## Comprobado

`tests/test_escala_1254.c`, en `make test`, con nueve tamaños: con una escala entera, bloques exactos; con las demás, cada punto se compara con la cuenta hecha con decimales; y recortada da los mismos puntos. Los tiempos son del ordenador de desarrollo, no del PC del autor.

## Archivos protegidos

No toca ninguno.
