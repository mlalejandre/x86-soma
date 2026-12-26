# SOMA_1136_WEBGL - gráficos en 3D dentro de las webs (WebGL 1 y 2)

Las webs que dibujan en 3D ya funcionan: mapas vectoriales, visores de productos, juegos y demostraciones. YouTube e Idealo también lo preguntaban al cargar. SOMA no usa la tarjeta gráfica: lo dibuja el procesador,
con todos los núcleos que haya libres. Está escrito entero en SOMA (`src/user/gl`), sin bibliotecas de fuera, y corre dentro del proceso aislado del navegador.

## Qué se ha visto funcionar

- **three.js** 0.150 (WebGL 1 y 2) y 0.188: sombras, niebla, texturas, transparencias, materiales con brillo. Al lado de Chrome, los mismos colores con una o dos unidades de diferencia de 255.
- `threejs.org`: el cubo y «Littlest Tokyo», una ciudad entera con sus texturas, comprimida con Draco.
- **MapLibre** (mapas vectoriales): el mapa del mundo de su documentación.
- `get.webgl.org` y su prueba de WebGL 2, y `webglfundamentals.org`.
- **Babylon.js**: su editor abre y dice que tiene WebGL 2, pero la escena de ejemplo no llegó a verse en 12 segundos. No se ha mirado por qué.

## Pruebas oficiales de WebGL (Khronos)

Sin contar las de vídeo, que el banco no reproduce:

| | Pruebas | Bien |
|---|---|---|
| WebGL 1 (`conformance`) | 702 | 653 |
| WebGL 2 (`conformance2`) | 1.047 | 912 (68 de las otras son un solo caso: el `ImageBitmap` de un `ImageBitmap`) |

De las que quedan mal y se han mirado, la mayoría comprueban que algo incorrecto dé error, y SOMA lo dibuja sin quejarse: a una página bien hecha no le afecta. Las demás son de fotos giradas y de
imágenes de otro sitio (abajo), y casos sueltos. Se repiten con `tools/banco_web/webgl.py`, que explica cómo bajarlas.

## Cómo va de rápido

En la máquina de la sesión (dos núcleos, sin tarjeta gráfica); **en el T480s no se ha medido**:

| Escena | Tamaño | Por dibujo |
|---|---|---|
| Un nudo con luz (three.js) | 640 x 480 | 10-12 ms: 60 por segundo |
| La de prueba: sombras, 40 conos, transparencias | 480 x 360 | unos 45-60 ms con un núcleo, unos 30 con dos |
| «Littlest Tokyo» | 1200 x 800 | alrededor de un segundo mientras carga: no se puede usar con soltura |

Una página que pide `failIfMajorPerformanceCaveat` (los mapas que tienen otra manera de dibujarse) recibe un no, como en Chrome sin tarjeta gráfica.

## Cómo está hecho

- **Sombreadores** (`sl.c`, `sl_pp.inc`, `sl_an.inc`, `sl_cg.inc`): GLSL 1.00 y 3.00 se traducen a operaciones sencillas sobre 64 puntos a la vez, que ejecuta `vm.inc` con SSE2 o con AVX2 (`vm4.c`, `vm8.c`; se elige al arrancar).
- **Dibujo** (`ras.c`): triángulos en bloques de 8x8, profundidad, plantilla, mezclas, bordes suaves con cuatro muestras, texturas con sus niveles. Cada núcleo pinta unas filas, así que el resultado es idéntico con uno y con cuatro.
- **WebGL** (`gl.c`, `gljs.c` y `src/apps/web_js_gl.js`): se carga la primera vez que una página nombra WebGL; las demás no pagan nada.
- El navegador pasa de 10,7 a 11,7 MB ocupados (el tope es 12) por esto.

## Fallos que salieron por el camino, ya arreglados

- **El navegador se caía** si una página usaba muchos lienzos grandes: con más de 64 MB entre todos, dibujar una imagen en el siguiente lo cerraba. Ya no se cae, y el tope es un tercio de la memoria del navegador.
- **Las animaciones** (`requestAnimationFrame`) esperaban 16 ms desde que acababa un cuadro, no desde que empezaba: una que tarda 13 ms en dibujarse pasa de 34 a 62 por segundo. Vale para todas, no solo las de 3D.
- **Imágenes con poca transparencia:** para saber si una imagen tenía puntos transparentes se miraba uno de cada siete, y si caían entre medias salían opacos. Ahora se miran todos. Vale para cualquier imagen de cualquier web.
- **`createImageBitmap`** guarda si se pidió multiplicar por la transparencia, y lo transparente conserva su color si viene de un `ImageData`.
- **JavaScript estricto:** una función declarada dentro de un bloque, fuera de cualquier función, no existía dentro de ese bloque.

## Lo que queda

- Rapidez en escenas grandes: lo que más pesa son las texturas (`nivel` y `texf`), que van punto a punto.
- Las fotos con la marca de girar de los móviles (EXIF) salen sin girar, aquí y en el resto del navegador.
- Un lienzo con una imagen de otro sitio se puede leer; Chrome lo impide.
- WebGPU no existe, y se dice que no.

## Pruebas

`tests/web/1136`: 85 comprobaciones que dan lo mismo en Chrome, y una escena de 30.000 triángulos que tiene que salir idéntica, punto por punto, con uno y con cuatro núcleos. Las pruebas oficiales, también con los comprobadores de memoria.
Visto en QEMU con dos y con cuatro núcleos. Los asistentes de programar ya no avisan de que WebGL no existe (`test_html_275`, `test_coder_js_275`).

Archivos: `src/user/gl/`, `web_js_gl.js`, `web_js_glya.js`, `web_js_canvas.c`, `web_js_dom.c`, `web_js_run.c`, `web_js_lib4.c`, `web_js_i.h`, `Makefile`, `motor.sh`, `coder_core.c`, `htmlproj.c`. `web_js_lienzo.js`. **Protegido:** `web_page.c`
(el ritmo de las animaciones y la transparencia de las imágenes).
