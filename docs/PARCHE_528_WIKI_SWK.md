# Parche 528 — La Wikipedia en un formato propio, troceado y ligero (.swk)

<!-- SOMA_528_WIKI_SWK -->

## El fallo

Con la Wikipedia entera (una ZIM de 36 GB) en un pendrive, el escritorio bajaba a un fotograma por segundo o menos mientras se usaba
la aplicación, y seguía así hasta un minuto después de cerrarla. La ZIM está pensada para leerse con mucha memoria y un disco
rápido:

- **Buscar:** cada letra tecleada eran cientos de lecturas cortas (búsqueda binaria en la lista por título, y luego hasta 400
  entradas leídas una a una), más otra búsqueda por la ruta.
- **Leer un artículo:** obligaba a descomprimir un cluster zstd de varios MiB.

En el núcleo cooperativo, con un pendrive, eso se comía la CPU, y las búsquedas pendientes seguían después de cerrar.

## El arreglo: la ZIM se convierte una vez y SOMA solo lee la versión convertida

Como pediste, la aplicación ya no usa el `.zim` directamente. Lo convierte una sola vez a una carpeta `NOMBRE.swk` ("SOMA Wiki",
`src/apps/swk.h`):

| archivo | qué tiene |
|---|---|
| `wiki.swk` | cabecera: cuentas, portada, título, fecha, tipos MIME |
| `entradas.dat` | una ficha de 24 bytes por entrada |
| `nombres.dat` | ruta y título de cada entrada |
| `rutas.pag` + `rutas.idx` | páginas de 4 KiB ordenadas por ruta, y la primera clave de cada página (en memoria) |
| `titulos.pag` + `titulos.idx` | lo mismo por título plegado (sin mayúsculas ni tildes) |
| `bloques.dat` | una ficha de 16 bytes por bloque |
| `datos_NNN.dat` | los bloques: texto en DEFLATE de unos 64 KiB, imágenes tal cual; como mucho 1 GiB por archivo (vale para FAT32) |

Lo que cuesta cada operación:

- **Buscar por título o por prefijo:** una página de 4 KiB (antes, cientos de lecturas).
- **Leer un artículo:** su ficha (24 bytes), la de su bloque (16) y el bloque (unas decenas de KiB). El último bloque queda en
  memoria. El DEFLATE se deshace en el servicio aislado (`wz_inflate`): lo que viene del disco no se interpreta en el núcleo.
- **Al azar:** una página.

Todo lo que se lee se comprueba (tamaños, índices, claves) antes de usarlo.

### Cómo se convierte

- **En el ordenador (lo más rápido; recomendado para la Wikipedia entera).** No hace falta `make` ni ninguna biblioteca; solo un
  compilador de C (en macOS, el de Xcode: `xcode-select --install`). Desde la carpeta de SOMA:

  ```
  cc -O2 -Isrc/apps -o zim_a_soma tools/zim_a_soma.c src/apps/swk_conv.c src/apps/swk.c src/apps/zim.c src/apps/zstd_dec.c src/apps/arc_deflate.c
  ./zim_a_soma ~/Downloads/wikipedia_es_all_maxi_2025-01.zim /Volumes/USUARIO/Wikipedia
  ```

  Crea `/Volumes/USUARIO/Wikipedia/wikipedia_es_all_maxi_2025-01.swk/`. Después se puede borrar el `.zim`.
  - `--sin-imagenes`: solo el texto; queda mucho más pequeña.
  - `--rapido`: comprime menos y tarda menos.
  - Admite ZIM partidas (`.zimaa`).
  - Necesita memoria para las fichas y los nombres: con la Wikipedia en español entera, del orden de 1 GiB.
- **En SOMA, sola.** Si en la carpeta Wikipedia (o en la raíz del disco o de un pendrive) solo hay un `.zim`, la aplicación lo
  convierte en segundo plano. Se ve una barra «Convirtiendo … al formato de SOMA: N %» y también con `wiki estado`.
  - Al acabar abre la carpeta `.swk`.
  - Cede la CPU cada 15 ms: con QEMU, durante la conversión la vuelta más larga del escritorio fue de 43 ms, ninguna de 100 ms o
    más.
  - Mientras dura, la carpeta se llama `NOMBRE.swk.parte`. Una conversión cortada no se toma por buena, porque la cabecera se
    escribe la última.
  - Lo descargado con «Descargar» o «Actualizar» se convierte igual al terminar la descarga, y entonces se borran las `.swk`
    viejas.
  - Órdenes: `wiki convertir ARCHIVO.zim` y `wiki convertir parar`.

  Es la misma conversión que la del ordenador (`src/apps/swk_conv.c`). Aquí va bastante más despacio, y la memoria que usa se
  queda en el montón del núcleo hasta apagar (ver el parche 527). Por eso, para la Wikipedia entera conviene hacerlo en el
  ordenador.

## Pruebas

| Prueba | Resultado |
|---|---|
| `test_wiki_528` (anfitrión, ASan). Convierte la ZIM de prueba de 494 (libzim 9, zstd) y otra hecha en la prueba: 3000 artículos, 1000 redirecciones, 20 imágenes, metadatos y una entrada X. Comprueba la búsqueda por ruta y por título (sin mayúsculas ni tildes, por prefijo y cruzando páginas), los mismos bytes que en la ZIM, las redirecciones, al azar, `--sin-imagenes`, y que una cabecera, una ficha, un bloque o una página dañados se rechazan sin leer fuera | 30 comprobaciones, 0 fallos |
| `test_wiki_438` y `test_wiki_494` (la lectura de ZIM, que ahora usa el conversor) | sin cambios: 26 y 18, 0 fallos |
| QEMU, ZIM de 20 000 artículos (libzim, 31 MB) en el pendrive | SOMA la convierte sola en ~1 minuto. Después: `wiki buscar`, sugerencias al teclear, «Al azar» y el artículo en la ventana |
| QEMU, carpeta `.swk` hecha con `zim_a_soma` en el anfitrión | se abre directamente, sin convertir nada |
| QEMU, `escritorio latencia` mientras convierte | vuelta más larga 30–43 ms, 0 de 100 ms o más (antes de ceder dentro de DEFLATE: 145 ms, 39 de 338) |
| `zim_a_soma` en el anfitrión con la ZIM de 20 000 artículos | 205 MiB → 32 MiB en 13 s |
| `make WERROR=1` en x86_64 y AArch64, `hz_recorrido`, `pruebas-lcm`, pruebas del anfitrión relacionadas | x86_64 y AArch64 compilan sin avisos; `hz_recorrido`: todo bien; `pruebas-lcm`: los 5 grupos bien; pruebas del anfitrión relacionadas (rutas, pantalla, cola, ayuda, noticias, docgen, wiki 438/494/528, paint, correo, partitura, unidades, fuentes, letra, web, html, jsrun): 53 bien, ninguna falla |

No lo he probado con la Wikipedia real de 36 GB: no la tengo aquí.
