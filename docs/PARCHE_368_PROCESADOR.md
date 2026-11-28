# Parche 368: procesador de textos

## Qué hay

Una aplicación nueva, **Procesador de textos** (icono «TEXTOS», debajo de la Hoja de cálculo), hecha con el mismo esquema que la hoja:

| Pieza | Archivo | Dónde corre |
|---|---|---|
| Núcleo: párrafos, formato por carácter, editar, buscar, Markdown, formato propio «SOMA-DOC 1» | `src/apps/doc_core.c` | núcleo, mimesvc y pruebas |
| Escribir DOCX y ODT | `src/apps/doc_fmt.c` | núcleo |
| Leer DOCX, ODT, Markdown, texto (Latin-1 incluido) | `src/apps/doc_fmt_lee.c` | **solo en mimesvc** (ring 3, aislado) |
| Documentos abiertos, abrir/guardar, deshacer, orden `textos` | `src/apps/doc.c` | núcleo |
| Ventana: páginas A4, cursor, barras, IA, PDF | `src/apps/doc_gui.c` | núcleo (GUI) |
| IA en un hilo propio | `src/apps/doc_ia.c` | núcleo |

Abrir un DOCX/ODT de fuera: el archivo va a mimesvc (`SBX_MIME_DOC`), que lo convierte al formato propio; el núcleo lo valida entero
con `dc_carga` (estilos, longitudes, UTF-8, formatos) antes de usarlo. Escribir es del núcleo: el documento ya es de SOMA.

## Lo que se puede hacer en la ventana

- Escribir con acentos y ñ, Intro, Retroceso, Supr, Tab; flechas, Inicio/Fin, RePág/AvPág, Mayús para elegir, Ctrl+A.
- Ctrl+B / Ctrl+I / Ctrl+U (y el botón S, tachado): sobre lo elegido o, sin selección, para lo que se escriba a continuación.
- Estilos de párrafo en su menú; botones de viñetas y numerada (otra pulsación los quita; Intro en un elemento vacío acaba la lista;
  Retroceso al principio lo vuelve párrafo normal). Alineación con los cuatro botones o Ctrl+L / Ctrl+E / Ctrl+R.
- Ctrl+Z deshace (una palabra cada vez al escribir), Ctrl+Y o Ctrl+Mayús+Z rehace.
- Ctrl+F buscar y reemplazar; Ctrl+S guardar; Ctrl+O abrir (sugiere los documentos de Documentos, Descargas y los USB);
  Ctrl+N nuevo; Ctrl+P exporta a PDF junto al documento.
- Copiar y pegar: entre documentos de SOMA conserva negritas, estilos y listas; desde otros programas, texto.
- Clic, doble clic (palabra), triple clic (párrafo), arrastrar para elegir, botón derecho (cortar/copiar/pegar/IA), rueda, Ctrl+rueda.
- Varias páginas con su número; la barra de abajo dice la página, las palabras (y las elegidas) y si hay cambios sin guardar.

## La IA

Botón **IA**: frases rápidas (Corregir, Mejorar, Resumir, Más formal, Continuar, Esquema, Inglés) o cualquier petición escrita.
Trabaja con lo elegido o, si no hay nada elegido, con el documento entero. El modelo contesta en Markdown y el panel de la derecha lo
enseña limpio; **Reemplazar** lo pone en lugar de lo elegido (o del documento), **Insertar** lo añade en el cursor, con su formato.
Si es una pregunta («¿cuántos párrafos tiene?»), solo se enseña la contestación. Todo se deshace con Ctrl+Z.

## La orden `textos`

(`documento` sigue siendo el maquetador de documentos con IA.)

```
textos                          documentos abiertos
textos ventana [archivo]        abre la ventana
textos nuevo [nombre] | abrir <archivo> | guardar [archivo.docx|.odt|.pdf|.md|.txt] | cerrar | doc <n>
textos ver [n[-m]]              los párrafos numerados, en Markdown
textos escribe <texto>          añade al final (Markdown; \n = párrafo nuevo); sin documento abierto, crea uno
textos inserta <n> <texto> | cambia <n> <texto> | borra <n[-m]>
textos estilo <n[-m]> normal|titulo1|titulo2|titulo3|vinetas|numerada|cita
textos alinea <n[-m]> izquierda|centro|derecha|justificado
textos buscar <texto> | reemplazar <a> por <b> | cuenta | deshacer | rehacer
```

Solo abre documentos (por extensión) de /usuario, /usb, /tmp y /workspace, y solo escribe en /usuario, /usb y /tmp.

## Pruebas

- `tests/test_doc_368.c`: el núcleo (editar, UTF-8, formato, estilos, buscar sin tildes, formato propio con datos rotos y fuzz,
  Markdown de ida y vuelta, limpieza de la respuesta de la IA).
- `tests/test_doc_fmt_368.py`: DOCX/ODT/MD/TXT de ida y vuelta; las piezas y el XML; **LibreOffice** abre lo que escribe SOMA y SOMA
  abre lo que escribe LibreOffice (mismos estilos, formato y alineación); **python-docx** (títulos, listas por estilo, negritas,
  tablas); fuzz de los lectores con ASan.
- `tests/test_textos_368.c`: la orden `textos` completa con un sistema de archivos simulado.
- `tests/test_docgui_368.c`: la ventana pintada de verdad (fuente real), tecleando, pulsando botones, con páginas, clic, buscar,
  guardar, PDF real (mismas páginas que la pantalla) y la IA simulada. Con una carpeta de argumento guarda capturas PNG.
