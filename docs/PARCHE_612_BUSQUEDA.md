# Parche 612 — Búsqueda global

<!-- SOMA_612_BUSQUEDA -->

Sugerencia 16 de la valoración. Se puede buscar en los archivos y en el correo desde el orbe, también por lo que hay dentro.

## Cómo se usa

- **En el orbe (Inicio)**:
  - al escribir tres letras o más, junto a las aplicaciones salen los archivos y correos que lo contienen, como «nombre ·
    carpeta» o «asunto · Correo de …»;
  - Intro o un clic lo abren con su aplicación: Documentos, Hoja, PDF, imagen, navegador, o el Bloc para el resto, y Correo para
    los mensajes.
- **Orden `buscar <palabras>`**: los 8 mejores, con el trozo del texto donde sale lo buscado. `buscar rehace` pone el índice al
  día ya, y `buscar estado` lo describe. El agente también puede usarla.

## Cómo funciona

- **Qué se indexa**:
  - de Mi unidad, el nombre de todos los archivos y el contenido de texto plano, código, Markdown, HTML, CSV y otros formatos de
    texto (el primer MiB);
  - de los documentos y hojas DOCX, ODT, XLSX y ODS: se leen en el servicio aislado `mimesvc`, como al abrirlos, y nada de lo que
    viene de fuera se interpreta en el núcleo;
  - del correo guardado, el remitente, el asunto y el extracto.

  La Papelera y los archivos ocultos no se miran.
- **Palabras**: en minúsculas y sin tildes ni diéresis («cancion» encuentra «Canción»), sin palabras vacías («de», «la»…). Se
  guardan como resúmenes de 32 bits por documento: ocupa poco y no guarda el texto.
- **Orden de los resultados**: BM25. Tienen que salir todas las palabras buscadas, y el nombre del archivo cuenta triple.
- **Al día, en segundo plano**:
  - un hilo con la prioridad más baja (`indice`, la de fondo del planificador) pasa por Mi unidad cada 10 minutos, o al pedirlo;
  - solo vuelve a leer lo que ha cambiado (por tamaño y fecha) y quita lo que ya no está;
  - va despacio, con una pausa entre archivo y archivo.
- **Límites**: el índice vive en memoria y se rehace al arrancar (unos 30 s después), con hasta 4096 documentos y 4000 palabras
  distintas por documento. Los PDF solo cuentan por el nombre.

## Comprobado

- `tests/test_buscador_612.c` (anfitrión, en `make test`): tildes, mayúsculas, eñes, diéresis, separadores, palabras de una
  letra y palabras larguísimas.
- `tests/prueba_busqueda_612.py` (QEMU con un pendrive de SOMA de verdad, con texto, Markdown, DOCX, XLSX, una imagen y la
  Papelera). Comprueba que:
  - el índice se hace solo;
  - encuentra por contenido y por nombre, con el trozo donde sale;
  - no mira la Papelera;
  - no distingue tildes ni mayúsculas;
  - encuentra dentro del DOCX y del XLSX;
  - con varias palabras exige todas.

  El orbe enseña los resultados al escribir (captura revisada).
- x86_64 y aarch64 compilan.

Necesita `make`.
