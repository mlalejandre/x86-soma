# Parche 636 — Presentaciones (5): crear una presentación con una frase

<!-- SOMA_636_PRES_IA -->

Quinto parche de Presentaciones: **pedir una presentación con una frase** y tenerla hecha, con su diseño, su tema y sus
transiciones, abierta en la ventana para retocarla. **Necesita `make`.**

## Uso

- En la ventana, **Crear con IA**: se escribe lo que se quiere (o se elige una de las ideas con las flechas) e Intro. Mientras
  se prepara se ve en qué paso va y se puede seguir usando SOMA; al terminar queda abierta y **Ctrl+Z la deshace**.
- Al agente: «hazme una presentación sobre los volcanes de 5 diapositivas y en pdf». Las frases que piden una presentación van
  a Presentaciones antes que al Procesador de textos.
- Con la orden: `presenta ia <frase>` (por ejemplo `presenta ia a partir de Documentos/notas.md, estilo océano y en powerpoint`).

La frase entiende:

- **el tema**: «sobre…», «acerca de…», «de…» (sin lo que va detrás: «de 5 diapositivas», «en pdf», «estilo…»);
- **cuántas**: «8 diapositivas», «ocho transparencias»;
- **el estilo**: el nombre de un tema («océano», «oscura», «claro»…) o, si no se dice, uno que pegue con el asunto;
- **para quién**: niños, alumnos, una clase, la empresa…; **4:3**; **con animaciones**;
- **qué hacer después**: «en pdf», «en PowerPoint», «y preséntala».

## De dónde sale el contenido, por orden

1. **«a partir de `ruta`»**: ese archivo (`.md` o `.txt`). Lo de dentro solo se trata como texto.
2. **«este documento»**: el abierto en el Procesador de textos (en Markdown).
3. **El modelo de lenguaje** (Ajustes › Inteligencia artificial) escribe el guion en Markdown con un formato fijo: portada,
   una diapositiva por apartado con 3–5 viñetas cortas y notas del orador.
4. Sin modelo: el artículo de la **Wikipedia local** sobre el tema, si está descargada.
5. Si nada de eso: un **esqueleto ordenado** (agenda, introducción, contexto, ideas, ejemplos, conclusiones) para rellenar, y
   se dice claramente que es un esqueleto y por qué.

## Del guion a las diapositivas (`src/apps/pres_ia_core.c`, puro y probado en el anfitrión)

- `#` es la portada (con la primera línea como subtítulo), `##` una diapositiva de título y texto, `###` una de sección,
  `> …` una cita y `Notas:` las notas del orador; las viñetas guardan su nivel.
- Si una diapositiva lleva demasiado, se parte en «(cont.)»; las viñetas larguísimas se recortan con «…».
- Se respeta el número pedido (contando la portada y el cierre «Gracias»).
- Transiciones de fundido entre diapositivas y, si se pidieron, animaciones de entrada del cuerpo.
- Todo lo que llega se limpia: UTF-8 válido, sin controles, sin marcas de Markdown sueltas; el HTML queda como texto.
- La primera letra del título va en mayúscula («Los volcanes»).

## En el núcleo (`src/apps/pres_ia.c`)

- Un hilo («presenta-ia») hace el trabajo: la ventana y el agente nunca se quedan esperando sin saber. Solo uno a la vez.
- La presentación se guarda en Documentos con su nombre; **una nueva nunca pisa otra** («La energía solar 2.pres»).
- Los nombres de archivo salen limpios (sin `< > : " | ? *` ni controles).
- El agente avisa con su frase (`LCM_AV_PRESENTA`) y contesta con lo hecho: cuántas diapositivas, el tema, de dónde salió,
  dónde está guardada y, si se pidió, el PDF o el PowerPoint.

## Pruebas

- `tests/test_pres_636.c` (anfitrión, ASan): 7789 comprobaciones — la frase, el prompt, el Markdown a diapositivas, los límites,
  la limpieza, el esqueleto y 2000 guiones al azar que siempre dan presentaciones válidas.
- `tests/prueba_pres_636.py` (QEMU, sin red): unas notas → 6 diapositivas con el tema Océano y en PowerPoint (python-pptx lo
  abre con todos los puntos); el agente → esqueleto de 5 diapositivas y PDF de 5 páginas; una nota con HTML, una línea enorme
  y UTF-8 roto no rompe nada; repetir no pisa la anterior. 10 de 10.
- Siguen bien 632 (14/14), 633 (7/7), 634 (13/13), 635 (8/8) y 629 (10/10).

## Límites

- Con un modelo de lenguaje real solo se ha probado el camino del guion en el anfitrión (no en QEMU, que no tiene red).
- La ventana de «Crear con IA» se ha comprobado al dibujarse tras crear; el diálogo con el ratón, no en QEMU.
