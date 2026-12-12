# Parche 739 — Consolas rápida con miles de juegos: miniaturas, imágenes de las consolas y sin cuelgues

Marcador: `SOMA_739_RAPIDO`

## Por qué se colgaba

En el núcleo de SOMA un hilo cambia a otro solo cuando cede la CPU, porque el cambio de hilo es cooperativo. Varias cosas de
Consolas recorrían listas enteras por cada elemento, y con miles de ROM y carátulas eran millones de comparaciones de texto en el
hilo de la ventana:

- **El índice de carátulas:** cada carátula nueva se comparaba con todas las demás.
- **Las carátulas de tus ROM:** cada ROM buscaba la suya por el nombre en todo el índice. Además, el índice cambia con cada
  carátula bajada, así que con descargas en marcha se repetía una y otra vez.
- **Los nombres del catálogo:** cada ROM y cada carátula buscaba su juego recorriendo los 13.000.
- **Tu colección** (notas, tiempo, estado): una búsqueda lineal por cada uno de los 13.000 juegos, cada vez que se rehacía la
  lista.
- **Las ROM repetidas:** al buscar o leer la lista, cada ROM se comparaba con todas.

## El arreglo

**Hashes en lugar de recorridos**, en todos los casos anteriores:

| Dónde | Qué |
|---|---|
| `jt_caratula.c` | La ruta y el nombre de cada carátula. |
| `juegoteca.c` | Los nombres normalizados, los nombres de libretro y las claves de tu colección. |
| `md_app.c` | La ruta de cada ROM. |

**El hilo cede la CPU** (`thread_preempt_point`) en los bucles largos: la búsqueda de ROM en carpetas y pendrives, y los hilos
de las carátulas.

**Medido en la prueba, con 6.000 ROM y 12.000 carátulas** (con ASan, que lo hace todo más lento):

| Operación | Antes | Ahora |
|---|---|---|
| Leer la lista | 1,4 s | 0,14 s |
| Rehacer la Juegoteca | — | 0,04 s |
| Guardar la lista | — | 0,005 s |

**Caben miles de juegos:**

| Qué | Antes | Ahora |
|---|---|---|
| ROM en la lista | 512 | 8.192 |
| Juegos en tu colección | 600 | 4.096 |
| Carátulas en el índice | 8.192 | 16.384 |

Si falta memoria, cada reserva lo comprueba y lo que no cabe no se añade, sin romper nada.

## Miniaturas de las carátulas

La primera vez que una carátula se pinta en una tarjeta, se guarda también en pequeño:

- dónde: `/usuario/.consolas/miniaturas/<hash>.smi`;
- tamaño: hasta 200 × 280, en RGB565, con el tamaño del original para saber si cambió;
- qué se ahorra la próxima vez: leer la carátula entera (400 KB o más) y decodificarla.

La ficha sigue usando la carátula original, a su tamaño.

## Dos hilos para las imágenes

Las carátulas se preparan con dos hilos. Mientras uno lee del disco o espera al decodificador (imgdec, ring 3), el otro prepara
otra. Cada carátula la coge un solo hilo (el estado nuevo `JTC_HACIENDO`). Se empieza siempre por la última que se ha pedido al
pintar, es decir, por lo que se ve en pantalla.

## Las imágenes de las consolas

Cada consola tiene su imagen: el tema Systematic de libretro **retroarch-assets**, con licencia CC BY 4.0
(`third_party/retroarch_assets`).

- **Formato:** reducidas a 192 × 192 e incrustadas con `.incbin` (unos 160 KB en total). No hace falta red.
- **Dónde se ven:**
  - en la lista de consolas de la Juegoteca, en pequeño;
  - en la cabecera de la consola elegida;
  - en grande en la ficha de la consola, con su atribución.
- **Cuándo se decodifican:** en imgdec, por los hilos de las carátulas, la primera vez que se ven. La ventana no espera; mientras
  tanto se ve el punto de color de antes.

## Pruebas

- **`test_mdapp_372` (+7):**
  - las carátulas pintadas dejan su miniatura, y la siguiente vez se pintan de ella;
  - la imagen de la Mega Drive (decodificada) y la pequeña para la lista;
  - 6.000 ROM y 12.000 carátulas caben, y nada tarda segundos.
  - Capturas: `739_ficha_consola.png`, `739_lista_consolas.png` y `739_miles.png`.
- **QEMU** (`prueba_consolas_577`, Mega Drive, `.zip` y Atari 2600): 46 de 46.
