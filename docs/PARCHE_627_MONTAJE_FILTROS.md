# Parche 627 — Montaje (6): filtros, color y velocidad

<!-- SOMA_627_MONTAJE_FILTROS -->

Sexto parche del editor de vídeo: cada clip puede llevar un **filtro**, **ajustes de color** y otra **velocidad**.
**Necesita `make`.**

## En la ventana

- **Ajustes** (botón, o la tecla **A** sobre el clip del cabezal): un diálogo con
  - **Filtros**: Ninguno, B/N, Sepia, Vivo, Cálido, Frío, Cine (sombras azuladas y luces anaranjadas), Antiguo (desvaído, negros
    lavados y viñeta) y Drama (blanco y negro con mucho contraste y viñeta).
  - **Brillo, contraste, saturación, temperatura** (de −100 a +100) y **viñeta** (0 a 100), con deslizadores; la vista previa
    cambia mientras se arrastra. Los ajustes se suman al filtro.
  - **Velocidad** (vídeos): 0,25×, 0,5×, 1×, 1,5×, 2× y 4×. El clip dura lo que toca en la línea de tiempo y el sonido lo sigue
    (más agudo deprisa, más grave despacio, como una cinta; se puede silenciar).
  - **Restablecer** lo deja como estaba.
- En la línea de tiempo, cada clip con filtro lleva su nombre en una etiqueta y, si va a otra velocidad, «2×», «0,5×»…

## Por dentro (`src/apps/montaje_core.c`)

- El color se aplica al pintar cada clip (después de escalarlo y antes de mezclarlo en una transición): tablas por canal (brillo,
  contraste, temperatura, curvas del filtro), saturación alrededor de la luminancia, blanco y negro o sepia, y la viñeta según la
  distancia al centro. Las tablas se preparan una vez por fotograma; sin estado global (vista previa y exportación pueden convivir).
- La velocidad cambia la duración del clip en el montaje y el instante del archivo que se ve; cortar a otra velocidad parte el
  archivo donde toca. El sonido se remuestrea (interpolación lineal) por bloques alineados: sale igual en la vista previa y al exportar.
- En el `.montaje`: líneas `color <filtro> <brillo> <contraste> <saturación> <temperatura> <viñeta>` (los negativos, +100) y
  `velocidad <tanto por ciento>`. La duración mínima de un clip se comprueba ya con su velocidad.
- Al buscar un instante de un vídeo se empieza 120 ms antes: el último fotograma de un archivo también se ve.

## Órdenes nuevas

`montaje filtro <clip> ninguno|bn|sepia|vivo|calido|frio|cine|antiguo|drama`,
`montaje color <clip> brillo|contraste|saturacion|temperatura|vineta <valor>`, `montaje velocidad <clip> <25-400>`.

## Comprobado

| Prueba | Resultado |
|---|---|
| `tests/test_montaje_627.c` (en `make test`, con ASan): cada ajuste y cada filtro sobre colores conocidos, la viñeta, que en un fundido cada clip lleve su color, la velocidad (duración, instante, cortar, sonido a 2× y 0,5× por Goertzel), el archivo, 7 malos y 4000 operaciones al azar | 206 078 comprobaciones, 0 fallos |
| `tests/prueba_montaje_627.py` en QEMU: un vídeo de barras con B/N y uno gris a 2× con Cálido y viñeta | 8 de 8: dura 5,03 s (3 + 4/2), el primero sale en grises, el segundo cálido con las esquinas oscuras, y su tono de 440 Hz suena a 880 Hz |
| `tests/prueba_montaje_623/624/626.py`, `test_montaje_623/626` | siguen bien |
| `make ARCH=aarch64` | compila |

Lo siguiente: herramientas profesionales (628): deshacer, imán, J/K/L, marcadores, formatos vertical y cuadrado, preajustes.
