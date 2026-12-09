# Parche 647 — Una Terminal cómoda: carpeta actual, Tab que enseña, erratas y órdenes revisadas

<!-- SOMA_647_TERMINAL -->

Sale de un barrido de **todas las órdenes** (las 267 de la tabla; menos las que apagan, cuelgan o formatean a propósito) en
QEMU, con un pendrive de cuatro particiones y archivos de ejemplo: cada una sin argumentos, con argumentos típicos y con
argumentos erróneos, mirando su salida. Después, usar la Terminal del escritorio como una persona y arreglar lo que estorba.

## Lo que se encontró en el barrido

Casi todas las órdenes responden bien. Lo que no:

- `tree /usuario` ignoraba la ruta y enseñaba el árbol interno del sistema; `find acta /usuario` no encontraba nada en Mi unidad.
- `ls` sin ruta listaba el sistema interno (`/etc`, `/agent`, `/mem`...), no los archivos de la persona; y `ls <carpeta de Mi
  unidad>` en la Terminal enseñaba la línea pensada para los agentes («Archivos: /usuario/a, /usuario/b, ...»).
- `cat` no acababa en salto de línea (el indicador quedaba pegado al texto).
- Textos viejos: `help ls` decía «RamFS», `somafetch` «SOMA v0.2», `stat` «virtio-blk» para el pendrive, el banner de la
  Terminal ponía siempre «Seppia Qwen4-35B-A3B» aunque se usara otro modelo.
- Bajo carga, el USB emulado devolvía errores de E/S («error de lectura o escritura») en Mi unidad: es del emulador (51 errores
  y 204 reintentos con miles de escrituras a la vez); en reposo todo funciona.

## Qué cambia

**Carpeta actual** (`cd`, `pwd`): la Terminal empieza en Mi unidad (`~` = `/usuario`) y el indicador la enseña
(`soma ~/Documentos>`, también en el título de la ventana). Las órdenes de archivos que escribe la persona (no las de los
agentes) entienden rutas relativas, `~`, `.` y `..`: `cat agenda.md`, `cp nota.txt ../Descargas/`, `ls`, `comprimir clase.zip
clase`, `descargar <url> Descargas/x.pdf`... (`tc_reescribe` en `dispatch_command_usuario`). `cd clase` encuentra la subcarpeta
aunque no esté justo debajo; `cd -` vuelve a la anterior. Cada terminal tiene la suya.

**Tab** completa órdenes y rutas (desde la carpeta actual, con `~`) y, si hay varias, las enseña en una línea atenuada
(`cat a<Tab>` → `acta_reunion.txt  agenda.md  apuntes_historia.txt`). `help agen<Tab>` completa órdenes.

**Erratas**: «lsit» → «No existe la orden lsit: ¿querías decir listar?» con la orden corregida como sugerencia (Intro o Tab
la aceptan). «agneda hoy» → `agenda hoy`. Solo en líneas con pinta de orden: «lista los archivos de Documentos» sigue siendo
una frase para SOMA. Si no hay una clara, se dan hasta tres parecidas.

**Más**: historial de 64 órdenes (antes 16) sin repetir la última; Ctrl+U borra la línea; `ls` en Mi unidad con la tabla de
`listar` (carpetas primero, tamaños, total; columnas bien con tildes); `tree` y `find` en Mi unidad; el banner con el modelo
elegido y una línea de pistas («? pregunta cómo se hace algo · Tab completa · flechas historial · cd cambia de carpeta»).

## Archivos

- `src/agent/terminal_core.c/.h` (puro): rutas, reescritura, distancia de edición, sugerencias, Tab. Prueba:
  `tests/test_terminal_647.c` (50 comprobaciones).
- `src/agent/shell.c` (`shell_cwd_get/pon`, `cd`, `pwd`, reescritura), `shell_listar.c` (`cd`, `pwd`), `shell_archivos.c`
  (`ls`, `tree`, `cat`), `shell_utilidades.c` (`find`, `stat`), `src/ui/gui.c`, `gui_ventanas.c` (Tab, erratas, indicador,
  historial, banner), `src/apps/term_ui.c` (anchura visible del indicador con colores, Ctrl+U).

## Comprobado en QEMU

Escribiendo en la Terminal: `pwd`, `ls`, `cd Documentos`, `cat agenda.md`, `cd clase`, `cd ..`, `cd ~`, `cd Doc<Tab>`,
`cat a<Tab>`, `lsit` (+Intro), `agneda hoy` (+Intro), `find acta`, `tree clase`, flechas, Ctrl+U.
