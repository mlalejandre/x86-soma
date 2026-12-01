# Parche 438 — Wikipedia en español sin conexión

## Cómo funciona
- **Formato**: ZIM de Kiwix (`wikipedia_es_all_{mini,nopic,maxi}_AAAA-MM.zim`), en `/usuario/Wikipedia`. Se abre la más reciente.
- `src/apps/zim.c`: cabecera, lista de MIME, punteros por URL y por título, entradas (redirecciones incluidas), clusters y blobs,
  búsqueda binaria por título con sugerencias sin tildes ni mayúsculas, y enlaces relativos de los artículos (esquema de
  espacios de nombres antiguo `A/`, `I/` y nuevo `C/`). Todo con límites.
- `src/apps/zstd_dec.c`: descompresor Zstandard propio (RFC 8878: bloques crudos, RLE y comprimidos; literales con Huffman de
  1 y 4 flujos; secuencias con FSE predefinidas, RLE, comprimidas y repetidas; desplazamientos repetidos). En el servicio
  aislado `zdec` (nueva operación `SBX_ZSTD_DECODE`).
- `src/apps/wiki_md.c`: HTML del artículo → Markdown (títulos, párrafos, listas, negritas, tablas en líneas, imágenes como
  `![pie](zimg:N)`, pies de figura; fuera scripts, estilos, cajas de navegación, notas y «editar») y el listado de Kiwix. En el
  servicio aislado `leesvc` (operaciones `SBX_LEE_ZIMMD` y `SBX_LEE_KIWIX`).
- `src/apps/wiki.c`: abre la ZIM (unidad exFAT, lecturas a 64 bits), caché del último cluster, hilo «wiki» que carga el
  artículo y luego sus imágenes (servicio de imágenes, WebP/PNG/JPEG/SVG), descarga por partes con `Range` (4 MiB) por el
  cliente HTTP aislado y cambio a la nueva al acabar, y `wiki_pregunta` para la IA (tema de la pregunta → artículo → el modelo
  responde solo con su texto; si no encuentra el tema, el modelo propone el título exacto).
- `src/apps/wiki_gui.c`: la ventana. Configuración opcional `/etc/wikipedia.conf`: `espejo=https://…/zim/wikipedia/`.

## Pruebas
- `tests/test_wiki_438.c`: zstd (tramas reales de niveles 3 y 19 y 4000 estropeadas), una ZIM construida en la prueba
  (búsquedas con y sin tildes, redirección, blobs, enlaces con `%XX`, imagen, metadatos, página principal, 3000 ZIM
  estropeadas), HTML → Markdown (y 20 000 HTML al azar) y el listado de Kiwix.
- `tests/test_rutas_251.c`: 5 casos de `ar_wiki`.
- A mano: 62 tramas de zstd (niveles 1 a 22, con y sin suma, varias tramas seguidas) iguales byte a byte a `zstandard` de
  Python. En QEMU con ZIM de prueba (zstd y esquema nuevo): página principal con imagen, sugerencias, artículo, pregunta a la IA
  con la fuente, consulta del listado y actualización por partes (3 trozos) con cambio y borrado de la vieja.

## Hace falta `make`
Sí.
