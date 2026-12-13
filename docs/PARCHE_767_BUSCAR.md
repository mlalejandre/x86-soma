# Parche 767: buscar en las subcarpetas

Marca: `SOMA_767_BUSCAR`. Del plan de Archivos (`CLAUDE.md`, «Lo siguiente»).

## Lo que se puede hacer

- Escribir en el cuadro de búsqueda de Archivos sigue filtrando la carpeta que se ve, al momento. Ahora, además, **Intro** busca
  lo escrito en esa carpeta y en todas las de dentro (la barra de estado lo recuerda: «Intro: buscar también en las
  subcarpetas»).
- La búsqueda no distingue mayúsculas ni tildes («cancion» encuentra «Canción»; «ano», «año») y no entra en las carpetas que
  empiezan por punto (como `/usuario/.consolas`, con miles de carátulas).
- Va en segundo plano: los resultados aparecen según se encuentran, con la columna **Ubicación**, y la barra de estado dice
  «Buscando «nota»... 120 carpetas, 5 encontrados (Esc para)». Al acabar se ordenan sin perder el elemento activo. Como mucho
  2000 resultados («hay más: escribe algo más concreto»).
- Con los resultados se puede hacer lo de siempre: abrir (Intro o doble clic; una carpeta, entra en ella), seleccionar varios,
  copiar, cortar, arrastrar, renombrar o eliminar. El menú añade **Abrir la carpeta que lo contiene**.
- **Esc** para la búsqueda; otro Esc (o Atrás, o Subir) vuelve a la carpeta.

## Cómo está hecho

- `fop_busca()` y `fop_contiene()` en `src/apps/fop.c` (puro): recorren con `struct fop_ops` (el mismo de copiar y mover), así
  que valen para Mi unidad, la carpeta de ROM, los USB (exFAT y FAT), `/tmp` y BIGFS.
- `fm_trabajo.inc`: el hilo «buscar», los resultados en un vector que la ventana lee sin carreras (se publica `n` después de
  escribir la entrada), la vista `FV_BUSCA` y la línea de estado. Al recargar la lista (tras borrar o mover) se mira que cada
  resultado siga ahí (si son 600 o menos).

## Pruebas

- `tests/test_fop_762.c` (ahora 64): `fop_contiene` con tildes, mayúsculas y eñes; `fop_busca` en subcarpetas, sin entrar en las
  carpetas con punto, parando al primero y cancelando, sin fugas.
- `tests/test_buscar_767.py`: Intro busca, el hilo, la lectura sin carreras, los resultados al dibujar, ordenar al acabar, los
  borrados, Esc, subir, el menú, la columna Ubicación y `fm_version`.
