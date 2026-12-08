# Parche 639 — Presentaciones (6): tablas, gráficos, patrón y alinear

<!-- SOMA_639_PRES_PRO -->

Sexto parche de Presentaciones, el de «profesional»: **tablas**, **gráficos**, un **patrón** como el de PowerPoint (logo, pie
de página y número en todas las diapositivas), **alinear en la diapositiva** y las **animaciones también en PowerPoint**.
**Necesita `make`.**

## Uso

### En la ventana

- **Tabla** y **Gráfico** en la barra. Si la ventana es estrecha, los botones de insertar se quedan solo con su icono.
- **Editar los datos** (doble clic, Intro o el botón del inspector) abre una rejilla:
  - **Tab** pasa a la celda siguiente.
  - **Intro** baja a la celda de abajo; en la última fila, crea una nueva.
  - **Flechas arriba y abajo** cambian de fila.
  - **+/− Fila** y **+/− Columna** añaden o quitan filas y columnas.
  - Lo escrito se ve en la diapositiva al momento, y **Ctrl+Z** lo deshace.
  - La rejilla se coloca donde no tape la tabla.
- **Inspector de una tabla:**
  - estilo: cabecera, filas en bandas, primera columna en negrita;
  - letra y su color;
  - color de la cabecera;
  - líneas.
- **Inspector de un gráfico:**
  - tipo: columnas, barras, líneas, tarta o anillo;
  - «Ver los valores»;
  - letra y su color.
- **En la diapositiva**, para cualquier elemento: izquierda, centro, derecha, arriba, medio y abajo.
- **Sin nada elegido**, «En todas (menos la portada)»: número de diapositiva, **pie de página…** y **logo…**.

### Con la orden

- `presenta elem <n> anade tabla` / `presenta elem <n> anade grafico [columnas|barras|lineas|tarta|anillo]`
- `presenta elem <n> <e> datos Mes::Ventas // Ene::12 // Feb::18`
  - `//` separa las filas y `::` las celdas.
  - En el intérprete de órdenes `|` es tubería, así que no se usa.
- `presenta elem <n> <e> celda <fila> <columna> <texto>`
- `presenta elem <n> <e> fila|columna mas|menos <cuál>`
- `presenta elem <n> <e> estilo cabecera bandas col1`
- `presenta elem <n> <e> tipo <tipo>`
- `presenta elem <n> <e> valores si|no`
- `presenta elem <n> <e> alinea izquierda|centro|derecha|arriba|medio|abajo`
- `presenta pie <texto|->`
- `presenta numeros si|no`
- `presenta logo <ruta|->`

### Con la IA (636)

- **Tablas:** en el guion o en unas notas, una tabla Markdown (`| a | b |`) se convierte en una tabla.
- **Gráficos:** un bloque `` ```grafico columnas `` con filas `| Ene | 12 |` (o `Ene; 12`) se convierte en un gráfico.
- **Prompt:** el del modelo ya pide tablas o gráficos cuando hay cifras que comparar.
- **Sitio:** si la diapositiva aún no tiene texto, el gráfico o la tabla ocupan su cuerpo; si lo tiene, va en otra con el mismo título.

## Cómo se guardan

En el texto del elemento: las filas separadas por un salto de línea y las celdas por un tabulador.

- **En la tabla,** `forma` es el estilo y en el archivo se escribe como `e0`…`e7`.
- **En el gráfico,** `forma` es el tipo y se escribe por su nombre. La primera fila lleva los nombres de las series y cada fila
  siguiente es una categoría con sus valores.
- **Números a la española:** `1.234,5`, `12 %`, `-3`.
- **Patrón:** líneas `pie`, `pienum` y `logo` en la cabecera del archivo.
- **Archivos de antes:** se siguen leyendo igual.
- **Límites:** como mucho 16 filas y 8 columnas.

## Dibujo (`src/apps/pres_datos.inc`, dentro del núcleo puro)

- **Tabla:**
  - celdas alineadas: números a la derecha, cabecera al centro;
  - el texto encoge hasta el 70 % y después se corta con «…».
- **Gráficos:**
  - escala con pasos bonitos (1, 2, 5) que incluye el cero, y números negativos;
  - líneas de la escala, leyenda abajo y valores encima si se piden;
  - tarta y anillo con porcentajes y sectores separados;
  - colores del tema, con los mismos que se usan en PowerPoint.
- **Miniaturas:** se dibujan sin rótulos que no se puedan leer.

## PowerPoint

- **Escribir:**
  - Las tablas son `a:tbl`, con su estilo, la cabecera, las bandas y las líneas tal como se ven en SOMA.
  - Los gráficos son partes de gráfico de DrawingML con los datos en su caché, sin libro de Excel incrustado. PowerPoint los
    enseña, pero para editar los datos pedirá el libro.
  - El patrón son formas `SOMA-logo`, `SOMA-pie` y `SOMA-numero`; el número es un campo `slidenum` de PowerPoint.
  - Las **animaciones de entrada** van en `p:timing`, con un paso por clic:
    - aparecer → `presetID 1`;
    - fundido → `10`;
    - sube → `42`;
    - zoom → `53`.
- **Leer** (en ring 3, en mimesvc):
  - `a:tbl` se convierte en tabla, con el estilo, el color de la cabecera y el tamaño de la letra. Las celdas combinadas
    quedan vacías.
  - Los gráficos de columnas, barras, líneas, áreas, tarta y anillo se leen de la caché de su parte.
  - Las animaciones de entrada se leen de `p:timing`.
  - Las formas `SOMA-*` vuelven a ser el patrón.

## Pruebas

- **En el ordenador (ASan):**
  - `tests/test_pres_639.c`, 3051 comprobaciones:
    - celdas;
    - números;
    - archivo de ida y vuelta;
    - alinear;
    - dibujo con los colores donde tocan;
    - patrón;
    - del Markdown a tablas y gráficos;
    - 3000 elementos al azar.
  - `tests/test_pres_639_pptx.c`, 2785 comprobaciones: un PowerPoint con tabla, los cinco gráficos, patrón y animaciones se
    escribe y se vuelve a leer igual, y 3000 mutaciones al azar no rompen el lector.
- **En QEMU:** `tests/prueba_pres_639.py`, 17 de 17.
  - Las órdenes funcionan.
  - El dibujo sale bien: cabecera, logo, series y tarta.
  - **python-pptx** encuentra la tabla, los cinco gráficos con su tipo y sus datos, el pie, el campo de número y las
    animaciones.
  - **LibreOffice** convierte el PowerPoint a PDF con sus 7 páginas.
  - Al volver a abrir el PowerPoint en SOMA vuelven la tabla, los gráficos, el patrón y las animaciones, sin avisos.
  - La IA convierte notas con tabla y gráfico.
  - En la ventana, con el teclado, Intro abre la rejilla y lo que se escribe queda en la tabla.
- **Regresiones:** 632 (14/14), 633 (7/7), 634 (13/13), 635 (8/8) y 636 (10/10) siguen bien.

## Límites

- No se ha probado en PowerPoint ni en Keynote, solo con python-pptx y LibreOffice.
- Los gráficos van sin libro de Excel: en PowerPoint se ven, pero no se pueden editar sus datos.
- No hay celdas combinadas.
- No hay selección múltiple para alinear varios elementos a la vez.
