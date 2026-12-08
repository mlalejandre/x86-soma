# Noto Emoji en SOMA

<!-- SOMA_620_EMOJI -->

Los emoji en color de SOMA son las imágenes de 32x32 de **Noto Emoji** (Google LLC, https://github.com/googlefonts/noto-emoji),
carpeta `2D/png/32`. Su README dice que las imágenes van con la licencia Apache 2.0 y las fuentes con la SIL Open Font License
1.1. El `LICENSE` de la raíz del repositorio, que se copia aquí, es la OFL 1.1. Las dos permiten incluirlas y redistribuirlas con
este aviso.

`tools/emoji_datos.py` las descarga, las comprime por series y genera `src/fonts/emoji_datos.inc`. No se modifican, salvo que los
píxeles del todo transparentes se ponen a cero para comprimir mejor. Son 354 emoji en 7 categorías.
