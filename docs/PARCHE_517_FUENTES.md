# Parche 517 — Más fuentes en todo el sistema y bordes de letra más suaves

<!-- SOMA_517_FUENTES -->

## Qué cambia

**13 familias nuevas, más Liberation Serif** (que ya estaba en el navegador y ahora se puede elegir en todas partes), en regular y
negrita de verdad (no simulada), **en los cuatro sitios a la vez**:

| | |
|---|---|
| Palo seco | Roboto, Open Sans, Fira Sans, Montserrat, DM Sans, Comic Relief (anchos de Comic Sans) |
| Para rótulos | Anton, Archivo Black |
| Con serifa | Liberation Serif (anchos de Times), DejaVu Serif, Caladea (anchos de Cambria), Crimson Text, Gelasio (anchos de Georgia), Cardo |

- **Escritorio** (Ajustes › Fuentes › Fuente del escritorio): el catálogo pasa de 38 a 52 fuentes; también con `font roboto`, etc.
- **Interfaz y documentos** (la letra de las aplicaciones): la lista pasa de 5 a 19.
- **Editor de texto (Notas)**: de 5 a 19.
- **Procesador de textos**: el menú de fuentes pasa de 4 a 17 (cada una escrita con su propia letra; si el menú no cabe en la
  ventana, baja a filas más bajas o se pone en dos columnas). Se guardan en SOMA-DOC, DOCX, ODT y HTML con su nombre de verdad
  (`w:rFonts`, `style:font-name` con su declaración, `font-family` con su genérica) y se leen de vuelta; un DOCX u ODT que llega de
  fuera con «Gelasio», «Roboto»... se abre con esa letra. LibreOffice abre los archivos de SOMA con las fuentes bien puestas.
- En las listas de Ajustes, cada familia se ve escrita con su propia letra.
- Nueva orden `ajustes fuentes`: abre Ajustes en la página Fuentes.

**Bordes más suaves.** El rasterizador toma 16 muestras verticales por píxel en vez de 8 (en glifos de más de 48 px siguen siendo
8, que allí ya sobran). Frente a una referencia de 128 muestras, el error en los píxeles del borde baja a menos de la mitad
(media 0,9 → 0,3–0,4 de 255; peor caso 15–19 → 9 a 14 y 24 px): menos escalones en las curvas y en los trazos casi horizontales.
Afecta a toda la letra vectorial (interfaz, documentos, editor, escritorio, web). Coste: un glifo nuevo tarda ~1,7 veces más en
rasterizarse (en el anfitrión, 10 → 17 µs a 14 px); después sale de la caché.

## Detalles

- Las caras son subconjuntos latinos sin hinting (`tools/fuentes_517.py`), ~700 KB en total; se cargan la primera vez que se piden.
  El navegador aislado no las lleva (no las usa).
- Solo familias **sin nombre reservado** de la licencia OFL (un subconjunto es una versión modificada): procedencia, copyright y
  licencias en `docs/FUENTES_517_LICENCIAS.md` y `docs/licencias/`.
- La lista está en `src/apps/fuentes_lista.h` (solo nombres: la usan los documentos, los ajustes y las pruebas sin enlazar nada);
  los bytes, en `src/apps/web_fuentes_extra.h`. El orden es parte del formato (documentos y ajustes guardan el número): solo se
  añade al final.
- Interfaz: familias `WF_FAM_X0 + i`; dibujo: bits `WF_XFAM(i)`; las caras de `@font-face` de la web se corren detrás.
- Con `soma.sysfont=off` (o el modo seguro) no aparecen, como las demás fuentes añadidas.
- Lo que una familia no tenga (símbolos raros) sale de DejaVu Sans, como siempre.

## Pruebas

| Prueba | Resultado |
|---|---|
| `test_fuentes_517` (nueva): las 26 caras se abren con el lector TrueType de SOMA y **todos** sus glifos de ASCII, Latin-1, Latin Extended-A y la puntuación española cargan y se rasterizan (también a 64 px); negrita de verdad; escritorio, editor e interfaz; `soma.sysfont=off`; búsqueda por nombre | 235 comprobaciones, 0 fallos |
| `test_doc_fuentes_517` (nueva): ida y vuelta SOMA-DOC, DOCX y ODT con cuatro familias nuevas y la serifa de siempre; HTML con su genérica | 12 comprobaciones, 0 fallos |
| LibreOffice abre el ODT y el DOCX de SOMA y conserva Roboto, Gelasio, Cardo y Anton | bien |
| `test_font_184` (el catálogo crece de 38 a 52) | 110 comprobaciones, 0 fallos |
| Las 36 pruebas que enlazan la letra de la web (`web_font.c`), `test_docgui_*` (12) y `test_doc_fmt_*` (10) | sin fallos |
| En QEMU: Ajustes › Fuentes con las listas ampliadas, la interfaz entera en DejaVu Serif, el menú de fuentes del procesador de textos y un texto en Gelasio | se ve bien |
| `make WERROR=1` en x86_64 y AArch64, `hz_recorrido`, `pruebas-lcm`, pruebas del anfitrión relacionadas | x86_64 y AArch64 compilan sin avisos; `hz_recorrido`: todo bien; `pruebas-lcm`: los 5 grupos bien; pruebas del anfitrión relacionadas (rutas, pantalla, cola, ayuda, noticias, docgen, wiki, zim, paint, correo, partitura, unidades, fuentes): 25 bien, ninguna falla |

No probado en el ThinkPad.
