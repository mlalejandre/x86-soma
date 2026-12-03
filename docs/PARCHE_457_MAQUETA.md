# Parche 457: el Maquetador, dentro del Procesador de textos

Primera parte de la fusión del Maquetador con el Procesador de textos: **una sola aplicación** que edita documentos (DOCX, ODT,
Markdown, con el texto como se imprime) y que también abre, crea con IA, revisa y exporta documentos maquetados en HTML y LaTeX.
La segunda parte (parche 458) convierte entre las dos cosas: un maquetado en documento editable y al revés.

## Cómo queda

- La ventana del Procesador tiene dos vistas: la del **documento editable** (la de siempre) y la de **maquetación**. Se pasa de
  una a otra con el botón **Maquetación**, *Archivo* (en las dos vistas salen los documentos de la otra) y **Volver al documento
  editable**.
- Vista de maquetación: barra propia (Archivo; Documento / Fuente; zoom; Recargar; Editar la fuente; Copiar la fuente; PDF; HTML;
  Revisar con IA; Crear con IA), las páginas tal como saldrán (o la fuente con colores) y un pie con lo que dice el motor y lo
  que es el documento («2 páginas · A4 · LaTeX»).
- **Crear con IA**: una barra con el tipo (Informe, Artículo, Presentación, Revista, Carta, Currículum, Correo: pone el
  principio de la petición) y la descripción. Se lo pide al agente de documentos (como el botón Generar del Maquetador); el orbe
  enseña el progreso y el documento se abre en esta vista al acabar.
- *Archivo > Abrir* y su lista de archivos aceptan `.tex`, `.html` y `.htm`.

## Por dentro

- `src/apps/layout.c` sigue siendo el motor (fuente en memoria, paginación con docgen, `tex.c` cuando no se puede paginar, vista de
  la fuente, generar / revisar con el agente, exportar en un hilo). Su ventana ya no se usa: tiene funciones para que otra la
  pinte (`layout.h`): `layout_area` (las páginas o la fuente y su barra de desplazamiento), `layout_area_raton`,
  `layout_area_tecla`, `layout_ver`, `layout_zoom`, `layout_exportar`, `layout_generar`, `layout_revisar`, `layout_estado`,
  `layout_info`, `layout_version` (cambia con cada aviso: el Procesador repinta) y las de abrir.
- `src/apps/doc_gui.c`: `g_maqv` (la vista de maquetación), `pinta_maquetado`, la barra `BA_CREA`, y `doc_gui_maquetado(ruta)` /
  `doc_gui_maquetado_fuente(src, n, ruta)` para quien abre documentos maquetados.
- `gui_open_layout` y `gui_open_layout_file` (los usan `latex`, `documento abrir`, el agente al terminar un documento y la vista
  en vivo) abren el Procesador de textos en la vista de maquetación. El icono LAYOUT del escritorio no se pinta ni se pulsa (su
  sitio se queda: no se mueven las posiciones guardadas de los demás).
- `textos ventana archivo.tex|.html` va a la vista de maquetación.

## Pruebas

`tests/test_docgui_457.c` con `tests/stubs_textos/layout_host.c` (un maquetador de mentira que apunta lo que se le pide): el botón,
la vista vacía, crear con IA (el tipo y la descripción, el aviso sin descripción), el documento que llega, cada botón, teclas,
rueda, portapapeles, el menú *Archivo* en las dos vistas, abrir un `.html`, Esc y la vista en vivo. Las pruebas de la ventana de
antes llevan también ese archivo. En QEMU: abrir un `.tex` con fórmulas, la fuente y exportar a PDF.

Hace falta compilar (`make`).
