# Parche 483 · Tus archivos, a salvo y con su nombre

Primer parche de la tanda que sale de **usar SOMA como lo usaría cualquiera**: escribir una partitura con IA, redactar una
carta, mirar la carpeta de trabajo y navegar. Este se ocupa de lo más grave que apareció: **los datos del usuario**.

## Qué arregla

| Lo que pasaba | Con este parche |
|---|---|
| **Pérdida de datos.** En el Procesador de textos, cada documento nuevo se llamaba `Documento.docx`; al guardar el segundo, **pisaba al primero sin avisar**. | Un documento nuevo nunca apunta a un archivo que ya existe (ni a otro documento abierto): `Documento.docx`, `Documento 2.docx`... Y al guardarlo por primera vez (Ctrl+S) **toma el nombre de su primera línea**, como Word o Pages: «Carta al ayuntamiento de Sevilla.docx». Si ya existe uno así, «... 2.docx». Un documento que ya tiene nombre no se renombra nunca. |
| Guardar sin la unidad USUARIO (arranque desde el ISO, modo de prueba) guardaba en `/tmp` sin decir nada: al apagar se perdía. | El aviso lo dice claro: «Guardado en una carpeta temporal: se borrará al apagar. Arranca desde el pendrive de SOMA para guardar en tu unidad.» |
| Partituras proponía `Vals_de_la_manana.spt` (guiones bajos) y la segunda partitura con el mismo título pisaba a la primera. Las partes salían como `..._Guitarra.spt`. | Nombres como los escribe una persona: «Vals de la mañana.spt», «Vals de la mañana 2.spt» si ya existe, y las partes «Vals de la mañana (Guitarra eléctrica).spt». |
| Archivos: todas las carpetas decían **«0 elementos»**. | El recuento real de cada carpeta (y en la vista previa, «N elementos dentro»). |
| Archivos: «Almacén: RamFS» para tus documentos. | Dónde está de verdad: «Tu unidad USUARIO», «Disco de SOMA (DATOS)», «Memoria USB», «Unidad MODELOS», «Temporal (se borra al apagar)». |
| Archivos: una partitura `.spt` salía como «Archivo» y la vista previa mostraba su formato interno. | Tipo **Partitura** y vista previa «Partitura «título» de autor. Doble clic: abrirla en Partituras.» (`.spt`, `.abc`, `.mxl`). |
| Archivos: un `.docx` (o PDF, hoja de cálculo...) decía «(contenido binario: 3.5 KiB)». | Qué es y con qué se abre: «Documento de texto. Doble clic: abrirlo en el Procesador de textos.» |

## Pruebas

| Prueba | Resultado |
|---|---|
| `tests/test_doc_nombres_483.c` (nueva, 13 comprobaciones: dos documentos nuevos no comparten archivo, el nombre sale de la primera línea, el segundo con la misma primera línea es «... 2» sin tocar el primero, caracteres prohibidos y UTF-8 cortado, un documento con nombre no se renombra) | PASS |
| `tests/test_partitura_gui_451.c` (nombres con espacios y tildes, partes entre paréntesis, la segunda partitura con el mismo título no pisa) y el resto de pruebas de documentos, textos y partituras | PASS |
| QEMU arrancando con el pendrive de 4 particiones: dos cartas nuevas con la misma primera línea → «Carta al ayuntamiento de Sevilla.docx» y «... 2.docx», las dos en `/usuario/Documentos`; Archivos con recuentos, tipo Partitura, vista previa y «Tu unidad USUARIO» | PASS |
| `make WERROR=1` y `make ARCH=aarch64 WERROR=1` | sin avisos |

## Cómo se quita

`python3 parche_483_hz_datos.py --revertir` y `make`. Los archivos ya guardados con su nombre se quedan como están.
