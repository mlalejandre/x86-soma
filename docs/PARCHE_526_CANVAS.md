# Parche 526 — Canvas 2D de verdad (y las imágenes en bloque junto a texto)

<!-- SOMA_526_CANVAS -->

Puntos 5 y 10 del plan de `docs/NAVEGADOR_ANALISIS_523.md`.

## El fallo

`getContext('2d')` devolvía un objeto con todos los métodos vacíos. Chart.js, las gráficas, los juegos, las firmas y los editores
de imagen funcionaban sin errores, pero el lienzo salía en blanco. Además, `Path2D`, `OffscreenCanvas` y `createImageBitmap` no
existían.

## El arreglo

- `src/apps/web_js_canvas.c` (nuevo): cada `<canvas>` tiene su mapa de píxeles, y el nativo `__cv` pinta en él. Todo es con
  enteros (coordenadas en 1/256 de píxel), salvo la transformación, que usa los f64 de software del motor.
  - **Trazados:** `moveTo`, `lineTo`, Bézier cuadráticas y cúbicas, `arc`, `arcTo`, `ellipse`, `rect`, `roundRect`. Se aplanan
    con la transformación actual: `translate`, `scale`, `rotate`, `transform`, `setTransform`, `getTransform`.
  - **Relleno:** reglas nonzero y evenodd, con antialias (4 subfilas por píxel y cobertura horizontal exacta).
  - **Trazo:** grosor, extremos `butt`/`round`/`square`, uniones `miter`/`round`/`bevel`, `miterLimit` y `setLineDash` con
    `lineDashOffset`.
  - **Pintura:** colores CSS, degradados lineales y radiales, `globalAlpha` y `globalCompositeOperation`: `source-over`,
    `destination-over`, `destination-out`, `copy`, `lighter`; los demás modos se pintan como `source-over`.
  - **Estado y recorte:** `clip()` con cualquier trazado (es una máscara de cobertura), `save` y `restore`.
  - **Texto:** `fillText`, `strokeText` y `measureText` usan las fuentes del navegador. Funcionan con `font`, `textAlign`,
    `textBaseline` y `maxWidth`, y también con texto girado o escalado.
  - **Imágenes:** `drawImage` desde `<img>`, desde otro canvas o desde un `ImageBitmap`, con recorte y escala.
  - **Píxeles:** `getImageData`, `putImageData` (con el rectángulo sucio) y `createImageData`.
- `src/apps/web_js_prelude.h`:
  - `CanvasRenderingContext2D` con todas sus propiedades. Leer `fillStyle` devuelve el color normalizado, como Chrome
    (`#ff0000`, `rgba(0, 0, 255, 0.5)`).
  - `CanvasGradient`, `CanvasPattern`, `Path2D` (también con datos de trazado SVG: `M L H V C S Q T A Z`), `OffscreenCanvas` y
    `createImageBitmap`.
  - `canvas.width` y `canvas.height` valen 300 × 150 por defecto, y asignarlos borra el lienzo.
- `src/apps/web_layout.c`:
  - El canvas se pinta como una imagen escalada a su caja.
  - Da al canvas el texto y las imágenes de la página mediante `wd_canvas` (`web_html.c`). Ese archivo está en todos los
    programas que usan el motor, también en los que no tienen maquetador.
  - Un dibujo nuevo en el canvas pide repintar.

## Dos fallos que salieron por el camino

- **`<img>` o `<canvas>` con `display: block` junto a texto quedaban a 0 × 0.** Bastaba un espacio o un salto de línea al
  lado: `<body>\n<canvas style="display:block">`. Le pasaba a cualquier web con el típico `img { display: block }`, y a Chart.js
  cuando el canvas cuelga del `<body>`: la página entera salía en blanco. La maquetación no contaba los elementos reemplazados
  como hijos de bloque.
- **El alfa de los colores CSS se truncaba.** `rgba(…, 0.5)` daba 127, y Chrome da 128. Ahora se redondea.

El Programador ya no avisa de que el canvas no funciona. Ahora avisa solo de WebGL.

## Medidas

| Prueba | antes | después | Chrome |
|---|---|---|---|
| `chart.html` (Chart.js, barras rojas) | 0 píxeles rojos, lienzo en blanco | 331 246 píxeles rojos | ídem (proporcional al ancho) |
| `chart2.html` (Chart.js en un `div` de 600 px): píxeles rojos / pintados | 0 / 0 | 65 921 / 72 156 | 66 060 / 71 722 |
| `measureText('serif, derecha')` con 10px sans-serif / 14px serif / bold 24px / 16px Arial | — | 61,0 / 76,0 / 157,0 / 98,0 | 60,6 / 75,4 / 156,1 / 96,9 |
| `lienzo.html` (degradados, curvas, uniones, discontinuas, arco, recorte, texto girado), comparado con una captura de Chrome | lienzo en blanco | se ve igual | — |
| `bloque.html` (`display: block` en un canvas que tiene texto al lado) | 0 × 0, `body` vacío | 400 × 200 | 400 × 200 |

## Pruebas

| Prueba | Resultado |
|---|---|
| `jsrun_host_274`: caso «canvas 2D» (relleno, arco con alfa, trazo, borrado, degradado, giro, `putImageData`, `Path2D` SVG, `isPointInPath`, `canvas.width`). Los píxeles se leen con `getImageData` | 41 casos OK |
| `test_html_275` y `test_coder_js_275`: el canvas 2D ya no lleva aviso, WebGL sí | 63 y 68 comprobaciones, 0 fallos |
| Pruebas de maquetación del anfitrión (`test_web_*`). Usan `tests/layhost/fbtarget.c`, que da `fb_target_begin` para el texto del canvas | sin fallos |
| `make WERROR=1` en x86_64 y AArch64, `hz_recorrido`, `pruebas-lcm`, pruebas del anfitrión relacionadas | x86_64 y AArch64 compilan sin avisos; `hz_recorrido`: todo bien; `pruebas-lcm`: los 5 grupos bien; pruebas del anfitrión relacionadas (rutas, pantalla, cola, ayuda, noticias, docgen, wiki, paint, correo, partitura, unidades, fuentes, letra, web, html, jsrun): 52 bien, ninguna falla; `make pruebas-js` (jsrun_host_274, manifiestos, html_275, programador_js_html_275, web_html_290): todo bien |

Falta: `toDataURL` (devuelve `data:,`), patrones (`createPattern` pinta transparente), sombras (`shadowBlur`), filtros y
`isPointInStroke`. Las gráficas *responsive* de Chart.js todavía no se redimensionan al cambiar el tamaño de la ventana.
