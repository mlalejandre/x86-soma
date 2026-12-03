# Diccionario de español (ortografía)

`es.aff` y `es.dic` son el diccionario **es_ES 2.9** de LibreOffice / Apache OpenOffice (RLA-ES, Recursos Lingüísticos Abiertos
del español, coordinado por Santiago Bosio), tal cual: `es/es_ES.aff` y `es/es_ES.dic` del repositorio
https://github.com/LibreOffice/dictionaries (commit `79195b017e6d70151337856c59e7d13d311d6630`), en formato Hunspell y UTF-8,
solo con otro nombre. Lo usa el corrector ortográfico del Procesador de textos (`src/apps/ortografia.c`, parche 454), que lo
lleva incrustado en el núcleo (`.incbin`).

`LICENCIA.txt` es el `es/README_hunspell_es.txt` de ese mismo repositorio (autor, licencia, colaboración), con las marcas
`__LOCALES__`, `__VERSION__` y `__LOCALE__` ya rellenas (es_ES, 2.9).

Licencia: el diccionario se distribuye con triple licencia a elegir (GPL 3 o posterior, LGPL 3 o posterior, o MPL 1.1 o
posterior; ver `LICENCIA.txt`). SOMA lo usa bajo la **MPL 1.1** (https://www.mozilla.org/MPL/1.1/): los archivos de este
directorio siguen bajo esa licencia y sin cambios; el resto de SOMA sigue bajo la licencia MIT.
