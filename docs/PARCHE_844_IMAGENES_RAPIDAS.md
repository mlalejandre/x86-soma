# Parche 844: el navegador decodifica JPEG y PNG más rápido (mismos píxeles)

Segundo parche de la serie de velocidad del navegador (843 fue las expresiones regulares). Marca: `SOMA_844_IMAGENES_RAPIDAS`.

## Qué se ha medido

Con `make banco-pagina` (nuevo) se miden por separado las fases de una página que no son JavaScript: analizar el HTML, la cascada
CSS, maquetar y pintar, con páginas reales del banco (un diario con Bootstrap, el mismo con Bulma, una página larga) y páginas
generadas con tablas y listas. En el anfitrión todo está por debajo de 20 ms por página y el pintado ronda los 2 ms por pantalla.
Al seguir en QEMU la línea de tiempo del servidor del banco, lo que más pesaba en páginas con fotos era **decodificar las imágenes**:
una foto JPEG de 1200×800 tardaba 40 ms en el anfitrión (bastante más en SOMA), y la mayor parte se iba en convertir de YCbCr a RGB
con una división por píxel y componente para remuestrear el color.

## Qué cambia

### JPEG (`src/apps/web_jpeg.c`)

- Para cada componente se calculan una vez, por columna, la columna de origen y el peso de interpolación (`tx0`/`tax`), en lugar de
  dividir en cada píxel. Cada fila se remuestrea entera a un búfer (`fila[i]`) y luego se convierte.
- Caminos rápidos para el caso de 1 componente (gris) y el de 3 componentes YCbCr, que son casi todas las fotos de la web.
- El resto (CMYK, YCCK, RGB de Adobe) va por el bucle general de siempre, con las mismas fórmulas.
- Si falta memoria para las tablas, se libera todo y se sale como antes con un error.

### PNG (`src/apps/web_img.c`)

- Los filtros 3 (media) y 4 (Paeth) tratan aparte los primeros `bpp` bytes de la fila y la primera fila (sin fila anterior), y el
  predictor de Paeth se calcula sin la función auxiliar y con menos saltos. Los filtros 0–2 ya eran simples.

## Resultados (anfitrión, -O2, el mejor de 5)

| Imagen | Antes | Ahora |
|---|---|---|
| JPEG 1200×800 escala 1 | 39,5 ms | 23,8 ms |
| JPEG 1200×800 escala 2 | 12,4 ms | 5,8 ms |
| JPEG 800×600 escala 1 | 17,8 ms | 11,6 ms |
| PNG 1200×800 (instrucciones, callgrind) | 1191 M | 973 M |

En instrucciones, el JPEG grande pasa de 2557 M a 1625 M (−36 %); solo la conversión de color hace unas 5 veces menos trabajo.
El PNG pasa a −18 % de instrucciones; en tiempo de reloj del anfitrión la diferencia queda dentro del ruido, pero en SOMA (sin caché
de rama tan buena y bajo emulación) cuenta.

## Por qué no cambia nada de lo que se ve

- `tests/test_jpeg_rapido_844.c` (en `make test`) decodifica las 36 imágenes de `tests/datos/img_844/` (53 KB en total: JPEG
  4:4:4, 4:2:2, 4:2:0, progresivos, grises y CMYK de tamaños impares; PNG con los cinco filtros, RGBA, gris, gris+alfa y paleta) y
  compara la huella de los píxeles con `huellas.txt`, generada con el decodificador **de antes** de este parche. Cada JPEG se
  comprueba a escala 1, 2, 4 y 8: 123 decodificaciones idénticas.
- Durante el desarrollo se compararon además 179 JPEG y 36 PNG de páginas reales a todas las escalas (716 decodificaciones): todas
  idénticas byte a byte.
- Un único caso cambia, y no es visible: un JPEG con exactamente 2 componentes (no existe en la web; ningún navegador lo pinta)
  antes leía memoria sin inicializar y ahora da negro.
- `test_web_img_180`, `test_jpeg_reducido_342` y las capturas de píxeles del sistema siguen igual.

## Cómo medir

    sh tools/banco_web/prepara.sh             # una vez: bibliotecas y páginas del banco
    make banco-pagina BANCO_PAG_ARGS="--guarda /tmp/antes.txt"
    ... cambio ...
    make banco-pagina BANCO_PAG_ARGS="--compara /tmp/antes.txt"

`banco-pagina` imprime una huella de las cajas de la maquetación y de los píxeles pintados de cada página: un cambio de velocidad
que altere lo que se ve cambia la huella. Al final mide también lo que tarda en decodificar las fotos del banco.
