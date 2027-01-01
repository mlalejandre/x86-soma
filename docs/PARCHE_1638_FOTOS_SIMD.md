# Parche 1638: las fotos se abren en la mitad de tiempo

<!-- SOMA_1638_FOTOS_SIMD -->

Va encima del 1637.

Los programas que abren fotos (el de imágenes, el de PDF y el navegador) se compilaban sin SIMD, como el núcleo, aunque a ellos nada se lo impide. Ahora usan SSE2, que lo tiene cualquier procesador de 64 bits, en lo que más pesa.

| | Antes | Ahora |
|---|---|---|
| JPEG normal, 6 megapíxeles | 125 ms | 49 ms |
| JPEG sin submuestreo de color | 187 ms | 96 ms |
| JPEG progresivo | 120 ms | 79 ms |
| PNG, 1,5 megapíxeles | 66 ms | 31 ms |

WebP no cambia.

- **JPEG** (`src/core/jpeg_simd.h`): los bloques de 8x8 y el paso a color.
- **PNG** (`web_img.c`): los filtros de cada fila.
- **Descompresor DEFLATE** (`web_inflate.c`): sin SIMD, así que también lo aprovechan el núcleo, los zip, las páginas comprimidas y aarch64. Coge 56 bits de cada vez en lugar de octeto a octeto. Cede el turno como antes.

Los puntos salen idénticos, también con archivos dañados: si un dato se sale de lo normal, se usan las cuentas de siempre.

## Pruebas

- `tests/test_fotos_simd_1638.py`: el mismo programa compilado con y sin los caminos rápidos, con las 36 imágenes del 844 y 160 trozos comprimidos de todas las clases, enteros, cortados y estropeados. Las dos salidas tienen que ser iguales, errores incluidos, y los trozos enteros, lo que se comprimió.
- `tests/test_jpeg_rapido_844.c`: las huellas de antes del 844.
