# Fuentes añadidas en el parche 517: procedencia y licencias

<!-- SOMA_517_FUENTES -->

Las caras de `src/fonts/extra/` son **subconjuntos** (latín: ASCII, Latin-1, Latin Extended-A, puntuación tipográfica, euro y
flechas; sin hinting ni tablas de maquetación) hechos con `tools/fuentes_517.py` a partir de las fuentes libres que publican sus
autores (paquetes `fonts-*` de Debian/Ubuntu y la colección de Google Fonts). Las fuentes variables se fijan en peso 400 (regular)
y 700 (negrita).

Un subconjunto es una «versión modificada» para la SIL Open Font License, y una versión modificada no puede llevar un **nombre
reservado** (Reserved Font Name). Por eso solo se han elegido familias **sin nombre reservado**: Lora, Source Sans, Carlito, Bitter y
Anonymous Pro se descartaron por esa razón. Las licencias permiten redistribuirlas dentro de SOMA (licencia MIT) siempre que se
incluyan su aviso de copyright y su licencia, que están aquí.

| Familia | Archivos | Copyright (de la propia fuente) | Licencia |
|---|---|---|---|
| Roboto | `src/fonts/extra/roboto*.ttf` | Copyright 2011 The Roboto Project Authors (https://github.com/googlefonts/roboto-classic) | SIL OFL 1.1 (`docs/licencias/OFL-1.1.txt`) |
| Open Sans | `src/fonts/extra/opensans*.ttf` | Copyright 2020 The Open Sans Project Authors (https://github.com/googlefonts/opensans) | SIL OFL 1.1 (`docs/licencias/OFL-1.1.txt`) |
| Fira Sans | `src/fonts/extra/firasans*.ttf` | Digitized data copyright 2012-2016, The Mozilla Foundation and Telefonica S.A. | SIL OFL 1.1 (`docs/licencias/OFL-1.1.txt`) |
| Montserrat | `src/fonts/extra/montserrat*.ttf` | Copyright 2011 The Montserrat Project Authors (https://github.com/JulietaUla/Montserrat) | SIL OFL 1.1 (`docs/licencias/OFL-1.1.txt`) |
| DM Sans | `src/fonts/extra/dmsans*.ttf` | Copyright 2014 The DM Sans Project Authors (https://github.com/googlefonts/dm-fonts) | SIL OFL 1.1 (`docs/licencias/OFL-1.1.txt`) |
| Comic Relief | `src/fonts/extra/comicrelief*.ttf` | Copyright 2013 The Comic Relief Project Authors (https://github.com/loudifier/Comic-Relief) | SIL OFL 1.1 (`docs/licencias/OFL-1.1.txt`) |
| Anton | `src/fonts/extra/anton*.ttf` | Copyright 2020 The Anton Project Authors (https://github.com/googlefonts/AntonFont.git) | SIL OFL 1.1 (`docs/licencias/OFL-1.1.txt`) |
| Archivo Black | `src/fonts/extra/archivoblack*.ttf` | Copyright 2017 The Archivo Black Project Authors (https://github.com/Omnibus-Type/ArchivoBlack) | SIL OFL 1.1 (`docs/licencias/OFL-1.1.txt`) |
| DejaVu Serif | `src/fonts/extra/dejavuserif*.ttf` | Copyright (c) 2003 by Bitstream, Inc. All Rights Reserved. DejaVu changes are in public domain | Bitstream Vera / DejaVu (`docs/licencias/Bitstream-Vera-DejaVu.txt`) |
| Caladea | `src/fonts/extra/caladea*.ttf` | Copyright (c) 2012 Huerta Tipografia | Apache 2.0 (`docs/licencias/Apache-2.0.txt`) |
| Crimson Text | `src/fonts/extra/crimson*.ttf` | Copyright 2010 The Crimson Text Project Authors (https://github.com/googlefonts/Crimson) | SIL OFL 1.1 (`docs/licencias/OFL-1.1.txt`) |
| Gelasio | `src/fonts/extra/gelasio*.ttf` | Copyright 2022 The Gelasio Project Authors (https://github.com/SorkinType/Gelasio) | SIL OFL 1.1 (`docs/licencias/OFL-1.1.txt`) |
| Cardo | `src/fonts/extra/cardo*.ttf` | Copyright (c) 2002-2011, David J. Perry (hospes02@scholarsfonts.net) | SIL OFL 1.1 (`docs/licencias/OFL-1.1.txt`) |
| Liberation Serif | `src/apps/web_libserif*.ttf` (ya estaba, la del navegador) | Digitized data copyright (c) 2010 Google Corporation; Copyright (c) 2012 Red Hat, Inc. | SIL OFL 1.1 (`docs/LICENSE_LIBERATION_SERIF.txt`) |

Para regenerarlas: `python3 tools/fuentes_517.py` (necesita `fontTools` y esas fuentes instaladas).
