# Parche 732 — Consolas: una sola carpeta de ROM, carátula y descripción a mano, y arranque sin bloqueos

Marcadores: `SOMA_732_ROMS_UNA`, `SOMA_732_CARATULA_MANUAL`, `SOMA_732_DESCRIPCION`, `SOMA_732_ARRANQUE`

Cuatro cambios de Consolas pedidos tras el 731.

## 1. Una sola carpeta de ROM: `/modelos/roms`

Había dos carpetas de ROM:

- **MODELOS/roms** (la partición aislada del pendrive, desde el parche 385). Se llenaba desde el ordenador y SOMA solo podía
  leerla.
- **`/usuario/roms`** (Mi unidad, desde el parche 720). Ahí iban las descargas de la Juegoteca, «Ordenar descargas», las carátulas
  y los juegos del Creador.

Ahora la única es `/modelos/roms`, en la partición aislada, como preferías, y se puede usar desde SOMA:

- **`src/core/unidades.c`**: en MODELOS, SOMA escribe solo dentro de `/roms` (crear, escribir, renombrar y borrar; sin distinguir
  mayúsculas, como exFAT). Los modelos de IA (`/llm`, `/voz`) y la propia carpeta `roms` siguen siendo de solo lectura.
  `tests/test_unidades_267.c` lo comprueba.
- **Todo va a la misma carpeta** (`roms_dir()` en `md_roms.inc`):
  - las descargas;
  - «Ordenar descargas»;
  - las carpetas de cada consola y la de las BIOS;
  - las carátulas descargadas (`jtc_pon_roms`);
  - los juegos nuevos del Creador (`md_carpeta_roms`, que usa el Programador);
  - los textos de `megadrive roms` y del jugador.
- **Lo que ya había en `/usuario/roms` se lleva solo**, la primera vez que Consolas busca tus juegos:
  - se copia a trozos de 256 KiB, se comprueba el tamaño y entonces se borra el original;
  - si en `/modelos/roms` ya estaba el mismo archivo (se compara entero), se quita el repetido;
  - si había otro distinto con el mismo nombre, el que llega se guarda como `nombre (2).ext`; no se pisa nada;
  - las partidas recientes cambian su ruta;
  - al final se borra `/usuario/roms`.

  Un aviso dice cuántos archivos se llevaron. Si alguno no se pudo llevar, se queda donde estaba, el aviso lo dice y se sigue
  buscando también allí.
- Si el disco no tiene partición MODELOS (un SOMA sin pendrive, como en QEMU), la carpeta es `/usuario/roms`, como antes.

## 2. La carátula, a mano

En la ficha de un juego, debajo de la carátula:

- **«Elegir imagen»**, si no tiene carátula, al lado de «Buscar»;
- **«Cambiar carátula»**, si ya tiene una.

Los dos botones abren una vista para elegir la imagen:

- **A la izquierda, los sitios:** Descargas, Imágenes, Mi unidad, la carpeta de ROM, USB y Temporal.
- **En medio, la carpeta:** primero las carpetas y luego solo las imágenes (PNG, JPEG, WebP, GIF, hasta 8 MB). Se navega con el
  ratón, la rueda o el teclado:
  - flechas para moverse;
  - Intro para entrar o usar;
  - Retroceso para subir;
  - Esc para salir.
- **A la derecha, la vista previa**, decodificada en imgdec (ring 3).
- **«Usar esta»** (o doble clic):
  - comprueba que la imagen se entiende;
  - la copia a `/modelos/roms/caratulas/mias/<consola>/<nombre del juego>.<ext>`;
  - la pone en la ficha al momento. La imagen original no se toca.
- **«Quitar la mía»** la borra y vuelve la carátula de antes.

Las carátulas de la carpeta `mias` ganan a las descargadas y a las de otras carpetas, también al volver a buscar
(`jt_caratula.c`: campo `mia`, prioridad en `g_por_cat` y en la búsqueda por nombre). Llevan el nombre de la ROM si el juego es
tuyo, o el del catálogo si no lo es.

## 3. Tu descripción de cada juego

En la ficha, debajo de la sinopsis, está **«Editar descripción»** (o «Escribir descripción» en un juego que no está en el
catálogo):

- **Al pulsarlo** se abre un campo de varias líneas con el texto actual (tu descripción, la sinopsis o el resumen del catálogo).
- **«Guardar»** la deja como la descripción de ese juego. La ficha la muestra con «TU DESCRIPCIÓN» encima, en lugar de la del
  catálogo.
- **«Cancelar»** (o Esc) la deja como estaba.
- **«Restaurar la original»** la quita y vuelve la del catálogo. Guardarla vacía hace lo mismo.
- **El jugador** también la usa: «de qué va 2048» contesta con tu texto y dice que es tuyo.

Las descripciones se guardan en `/etc/juegoteca_desc.txt`, una por línea: la clave de la colección (`gb:2048gb`), un tabulador
y el texto, con los saltos de línea escapados. Sirven también para juegos sin ROM y para ROM fuera del catálogo
(`src/apps/md_desc.inc`).

## 4. El arranque con muchas ROM ya no para el sistema

Había dos causas:

- **La búsqueda de ROM se hacía en la ventana.** Al abrir Consolas se recorrían todas las carpetas y se leía la cabecera de cada
  ROM del pendrive. Mientras tanto la ventana no pintaba, y el cerrojo de las unidades frenaba al resto del sistema. Ahora:
  - la búsqueda va en un hilo aparte (`lib_hilo`), sobre una lista propia;
  - la ventana se abre al momento y dice «Buscando tus ROM…»;
  - cuando el hilo acaba, la ventana toma la lista (`lib_tick`, en su tick).

  Las órdenes de la Terminal y el jugador esperan a la lista (`lib_busca_ya`). La migración de `/usuario/roms` también va en ese
  hilo, y cede el procesador entre trozos.
- **La carátula «al lado de la ROM» se preguntaba al disco una y otra vez.** Eran 4 consultas por ROM (`.png`, `.jpg`…) cada vez
  que cambiaba el índice de carátulas, y el índice cambia con cada carátula que llega. Con 300 ROM, eso eran 1.200 consultas
  exFAT en el pendrive por cada cambio. Ahora cada ROM se mira una sola vez por búsqueda (una tabla de las que no tienen imagen al
  lado).

Además, los discos (`.cue`/`.iso`) ya no usan un contenedor estático al buscarse, porque ahora se buscan desde otro hilo.

## Pruebas

- `tests/test_unidades_267.c`: 4 comprobaciones nuevas.
  - En MODELOS/roms se escribe, se renombra y se borra, también con mayúsculas.
  - No se puede tocar la propia carpeta `roms`, ni `romsx`, ni `/llm/roms`.
- `tests/test_caratula_698.c`: 4 nuevas.
  - Sin imagen al lado, se pregunta al disco una sola vez.
  - La carátula «mía» gana a la de libretro, también por el nombre de la ROM.
- `tests/test_mdapp_372.c`: 32 nuevas.
  - **Elegir carátula**: Descargas primero; carpetas primero y solo imágenes; vista previa; usar; la original intacta; la ficha
    ya con ella; sigue tras volver a buscar; quitar; volver a la de antes; los sitios y subir de carpeta; Esc.
  - **La migración**: todo pasa a `/modelos/roms`; el repetido se quita; el distinto se guarda como `(2)`; las recientes cambian
    de ruta; el aviso; `/usuario/roms` desaparece; la biblioteca las encuentra; `megadrive roms`.

  - **La descripción**: el botón; el editor con la sinopsis de ahora; escribir y guardar; el archivo; el jugador la usa; se lee
    igual tras volver a cargar; Esc cancela; restaurar; guardarla vacía.

  Capturas: `732_elige_caratula`, `732_ficha_con_la_mia`, `732_editar_descripcion`, `732_ficha_tu_descripcion`.
- En QEMU (x86_64), Mega Drive y Game Boy pasan con la búsqueda en el hilo (el jugador, «qué juegos tengo», abrir y cerrar).

  La migración con un pendrive de cuatro particiones no se ha probado en QEMU: las unidades se montan por USB. Está probada en el
  anfitrión, sobre las mismas funciones `unid_*`.
