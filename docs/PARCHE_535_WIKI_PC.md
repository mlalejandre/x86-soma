# Parche 535 — La Wikipedia se prepara en el ordenador: `zim_a_soma.py`

<!-- SOMA_535_WIKI_PC -->

## El fallo

Con la Wikipedia entera (un `.zim` de unos 36 GiB) en el pendrive, SOMA iba a tirones de 1,5 a 2 segundos. Había dos causas:

1. **SOMA convertía el `.zim` por su cuenta, en segundo plano** (parche 528).
   - Convertir así es trabajo de horas dentro de SOMA.
   - Cada trozo escrito se añadía al final de un archivo de hasta 1 GiB. Para llegar al final, el sistema de archivos recorría
     la cadena de clusters entera, y en cada escritura.
2. **Leer un artículo recorría la cadena de clusters desde el principio** (`src/core/exfat.c`).
   - Esto pasaba en los archivos con cadena en la FAT, que son los que escribe SOMA y muchos de los que se escriben a trozos.
   - Solo se recordaba el último cluster visto, y de un único archivo.
   - Cada artículo lee de tres archivos grandes: su ficha, su nombre y su bloque. Al alternar entre ellos, cada lectura volvía a
     empezar desde el principio de la cadena: miles de sectores de FAT y el escritorio parado mientras.

## El arreglo

**`zim_a_soma.py`** (nuevo, en la raíz del proyecto). Convierte el `.zim` en el ordenador, una sola vez:

    python3 zim_a_soma.py ~/Downloads/wikipedia_es_all_maxi_2025-11.zim

- **Destino.** Deja la carpeta `Wikipedia/NOMBRE.swk` en `/Volumes/USUARIO`, la partición de usuario del pendrive de SOMA.
  Se puede dar otro destino como segundo argumento.
- **Conversor.** Compila (solo la primera vez, con `cc`) el conversor de C `tools/zim_a_soma.c`. Es la misma conversión que hacía
  SOMA, pero a toda la velocidad del ordenador. Acepta `.zim` partidos (`.zimaa`, `.zimab`...).
- **Comprobación.** Al acabar, comprueba lo convertido en Python: cabecera, tamaños de todos los archivos e índice de títulos
  ordenado. Además descomprime 40 artículos al azar.
- **Nada a medias.** Escribe primero en una carpeta temporal y solo cuando todo está bien sustituye a la anterior. Un corte o un
  error no deja una Wikipedia rota.
- **Opciones:**
  - `--sin-imagenes`: solo el texto, mucho más pequeña.
  - `--compacto`: comprime algo más.
  - `--borrar-zim`: borra el `.zim` al acabar bien.
  - `--forzar`: sigue aunque no parezca haber sitio. Antes de empezar se mira el sitio libre.
  - `--comprobar CARPETA.swk`: revisa una copia ya hecha.

**SOMA ya no convierte ni usa los `.zim`** (`src/apps/wiki.c`, `wiki_gui.c`)

- Si en la carpeta Wikipedia solo hay un `.zim`, la aplicación lo dice: «SOMA no lo usa. Prepáralo en el ordenador con
  zim_a_soma.py». No lo abre ni lo convierte.
- Lo mismo al acabar una descarga hecha desde SOMA.
- `wiki convertir` explica cómo hacerlo en el ordenador.
- La ayuda de abajo de la aplicación también lo explica.

**exFAT: llegar a cualquier punto de un archivo grande sin recorrer la cadena** (`src/core/exfat.c`)

- Para cada archivo, hasta 8 a la vez, se recuerda el cluster de cada 128. Llegar a cualquier posición cuesta como mucho 128
  pasos, que son una lectura de FAT si los clusters son seguidos. También se recuerda el último cluster leído, para las
  lecturas seguidas.
- Al cambiar la FAT (escribir, borrar) se olvida todo, como antes.
- Los archivos sin cadena (`NoFatChain`) siguen igual: van directos.

## Pruebas

| Prueba | Antes | Ahora |
|---|---|---|
| `tests/test_exfat_cadena_535.c` (nueva): dos archivos de 24 MiB escritos a la vez (clusters intercalados, con cadena), 2000 lecturas al azar alternando entre ellos | 48,8 sectores de FAT por lectura | 1,6. Datos bien; también la lectura seguida, y después de escribir, borrar y reutilizar clusters (1552 comprobaciones) |
| QEMU, pendrive con un `.zim` de 100 MiB, 40 s después de abrir Wikipedia | SOMA convierte: el escritorio da 2061 vueltas en 40 s y la más larga dura 111 ms | no convierte (aviso en la ventana): 11 737 vueltas y la más larga dura 91 ms |
| QEMU, pendrive con la carpeta `.swk` hecha por `zim_a_soma.py`: abrir Wikipedia, un artículo, buscar «Des» y otro artículo | — | se abre sola; la vuelta más larga del escritorio dura 72 ms, ninguna llega a 100 ms; el artículo y la búsqueda bien |
| `zim_a_soma.py` con un `.zim` de prueba de 100 MiB (198 MiB sin comprimir) | — | 6 s, comprobado. Con un `.zim` partido en `.zimaa`/`.zimab` y `--borrar-zim`: bien, y borra las partes. `--comprobar` detecta un `bloques.dat` cortado y datos estropeados |
| `test_wiki_438`, `test_wiki_494`, `test_wiki_528`, `test_fat`, `test_unidades_466`, `tests/test_exfat_267.py` | bien | bien |
| `make WERROR=1` en x86_64 y AArch64, `hz_recorrido`, `pruebas-lcm`, pruebas del anfitrión relacionadas | — | x86_64 y AArch64 compilan sin avisos; `hz_recorrido`: todo bien; `pruebas-lcm`: los 5 grupos bien; pruebas del anfitrión relacionadas (rutas, pantalla, cola, ayuda, noticias, docgen, wiki, paint, correo, partitura, unidades, fuentes, letra, httpd, web, js, navegador, html, css, exfat, fat): 60 bien, ninguna falla |

Con la Wikipedia de verdad (36 GiB) no se ha probado. En un ordenador normal, el conversor va a unos 40 MiB/s de texto sin
comprimir, así que la Wikipedia entera debería tardar del orden de una hora. Las imágenes se copian tal cual y van más deprisa.
