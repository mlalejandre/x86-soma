# Parche 439: formato de párrafo y regla en el procesador de textos

Segundo parche de la serie del **Procesador de textos** (el primero, el 431, fue el formato de letra). Este se ocupa del párrafo:
sangrías, espaciado, interlineado, saltos y tabulaciones, con una regla encima de la página.

## Qué se puede hacer

| Qué | Dónde | Atajo |
|---|---|---|
| Aumentar o disminuir la sangría (a la tabulación siguiente o anterior, cada 1,25 cm) | botones con flecha de la barra | |
| Interlineado 1,0 / 1,15 / 1,5 / 2,0 / 2,5 / 3,0; añadir o quitar el espacio antes o después | botón de interlineado | Ctrl+1, Ctrl+5, Ctrl+2 |
| Sangría izquierda, derecha, primera línea (ninguna, hacia dentro o francesa) y su medida | panel **Párrafo** (¶ o botón derecho) | |
| Espacio antes y después (de 6 en 6 pt), interlineado múltiple, mínimo o exacto | panel **Párrafo** | |
| Salto de página antes, conservar con el siguiente, conservar las líneas juntas | panel **Párrafo** | Ctrl+Intro (salto) |
| Quitar las tabulaciones o volver al formato del estilo | panel **Párrafo** | |
| Sangrías con el ratón: el triángulo de arriba es la primera línea, el de abajo la francesa y el cuadrito mueve las dos | regla | |
| Tabulaciones: un clic en la regla pone una del tipo del cuadro de la izquierda (clic en él: izquierda, centro, derecha, decimal); se arrastran, y fuera de la regla se quitan | regla | |

- El panel de párrafo se queda abierto mientras se cambian cosas (Esc o un clic fuera lo cierran). Todo vale para los párrafos
  elegidos y se deshace con Ctrl+Z.
- Las tabulaciones alinean de verdad: a la derecha el texto acaba en ella, en el centro queda centrado y en la decimal la coma
  (o el punto) cae en ella. Pueden llevar relleno de puntos, guiones o raya (índices, listas de precios). Sin tabulaciones
  propias, hay una cada 1,25 cm, y la sangría francesa también hace de tope.
- Las listas usan sangría francesa (1,27 cm y la viñeta o el número a 0,635 cm), como Word y LibreOffice.

## Cómo va por dentro

- Cada párrafo lleva `struct dc_pfmt`: lo puesto (con un bit por campo en `pon`; lo demás sale del estilo), las marcas (salto,
  con el siguiente, líneas juntas) y hasta 16 tabulaciones en orden. Las medidas van en veintavos de punto (1 cm = 567), como
  en DOCX. Intro copia el formato al párrafo nuevo, menos el salto de página.
- Los estilos de dentro (`dc_pfmt_estilo`) dicen lo mismo que los que se escriben en `styles.xml` de DOCX y ODT (Normal con 6 pt
  después, títulos con su espacio, listas con su francesa, cita con 1 cm a cada lado): así un archivo que vuelve de Word o de
  LibreOffice vale lo mismo aunque traiga escrito lo que antes era «del estilo».
- La maquetación corta la primera línea con su propio ancho, mide cada tabulación desde el margen con lo que le sigue, decide
  el alto de cada línea con el interlineado, y antes de colocar un párrafo mira si tiene que pasar a la página siguiente
  (salto, líneas juntas o junto al siguiente). El PDF usa la misma maquetación.
- **SOMA-DOC 3**: el 2 con una línea `Q pon marcas modo izq der pri antes despues inter ntab (pos tipo relleno)*` detrás de los
  párrafos que tienen formato propio. Se valida entero (cada campo en su rango, solo lo puesto con su bit, tabulaciones en orden
  y sin repetir) y, desde el 2, no se admite nada sobrante al final. El 1 y el 2 se siguen leyendo.
- **DOCX**: `w:keepNext`, `w:keepLines`, `w:pageBreakBefore`, `w:tabs`, `w:spacing` (antes, después, `line` y `lineRule`) e
  `w:ind` (izquierda, derecha, `firstLine` o `hanging`), en el orden del esquema. Al leer, un `w:br w:type="page"` en medio de un
  párrafo lo parte y, al final, es del párrafo siguiente; el `w:spacing` de la letra de la marca no se confunde con el del párrafo.
- **ODT**: un estilo automático `Q<n>` por cada combinación distinta (con una tabla hash, sin recorrer el documento entero por
  cada párrafo), con `fo:margin-*`, `fo:text-indent`, `fo:line-height` (% o medida), `style:line-height-at-least`,
  `fo:break-before`, `fo:keep-*` y `style:tab-stops` (que en ODT cuentan desde la sangría). Al leer, las medidas en cm, mm, in,
  pt, pc o px, redondeadas al twip más cercano.
- Arreglo: las zonas pulsables de una página que se sube al bajar el documento ya no tapan la barra de herramientas.

## Pruebas

- `tests/test_doc_439.c`: lo del estilo y lo puesto, cambiar un tramo, topes, tabulaciones (orden, repetidas, quitar, 16 como
  mucho), Intro, copiar y pegar, SOMA-DOC 3 (ida y vuelta, el 2, líneas Q rotas o desordenadas, nada sobrante) y fuzz.
- `tests/test_doc_fmt_439.py`: SOMA-DOC 3, ODT y DOCX dan lo mismo; las propiedades en el XML; LibreOffice entiende el ODT y lo
  que reescribe en DOCX y ODT vale lo mismo; python-docx lee el DOCX de SOMA y SOMA el suyo; saltos de página de Word; fuzz.
- `tests/test_docgui_439.c`: la ventana de verdad: sangría con botones, interlineado (menú y atajos), el panel (que sigue
  abierto), la francesa pintada, exacto, Ctrl+Intro, la regla (tipo, poner, arrastrar, quitar, primera línea), tabulaciones
  derecha, decimal y centro que alinean, el relleno pintado, conservar las líneas juntas, el PDF con las mismas páginas, y
  guardar en ODT y DOCX y volver a abrir con todo.
