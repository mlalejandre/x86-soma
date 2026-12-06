# Parche 515 · La Wikipedia (y cualquier lectura larga del pendrive) sin bloquear el sistema

Petición del propietario: «La aplicación de la Wikipedia sigue siendo inutilizable: se bloquea todo el sistema cuando carga los
datos, e incluso cuando hago una búsqueda por palabras; lo mismo al cargar un artículo. Debes probarla a fondo para tener una
interfaz fluida y sin bugs.» Y: «La Wikipedia completa es un ZIM de 36 GB: en el primer uso habría que prepararlo para que la carga
sea inmediata, indicando que la operación se está ejecutando y sin bloquear el escritorio».

## La causa: no era la ventana, era el núcleo

El núcleo de SOMA reparte la CPU **de forma cooperativa**: solo cambia de hilo cuando el que corre cede, al dormir, al esperar o en
un punto de cesión. El controlador del USB espera cada transferencia **girando, sin ceder**. Así, cualquier lectura larga del
pendrive en un hilo del núcleo dejaba sin CPU al escritorio, al ratón y a todo lo demás hasta acabar:

- leer un bloque de un artículo (2 MiB comprimidos en las ZIM de Kiwix);
- cada una de sus imágenes;
- las cientos de lecturas cortas de una búsqueda (cada tecla).

Con la Wikipedia de 36 GB en un pendrive de verdad, eso son segundos de sistema congelado.

## Qué cambia

- **Las lecturas largas de los discos de usuario (exFAT) se hacen a trozos de 64 KiB**, y entre trozo y trozo se cede la CPU si ha
  vencido la rodaja (`unid_set_cede`, puesto por `usbdisk.c`). Durante la cesión no se tiene el cerrojo de las unidades, y si el
  disco se ha quitado entretanto, la lectura se corta. Lo notan también la música, el vídeo y los archivos grandes del pendrive.
- **La Wikipedia cede tras cada lectura** del archivo, así que las búsquedas (muchas lecturas cortas) ya no acaparan la CPU.
- **No hace falta preparar la ZIM** en el primer uso: desde el 513 no se carga nada de ella. Se abre leyendo la cabecera y se lee
  lo que haga falta cuando hace falta, en segundo plano. Mientras tanto la ventana dice lo que está pasando («Abriendo la
  Wikipedia…», la barra de carga, «Buscando…»). Con estos cambios la apertura es inmediata también con 36 GB.
- **Las imágenes ya no obligan a rehacer el artículo**: su tamaño viene en el HTML de Kiwix y el hueco se reserva desde el
  principio. Antes, un artículo con 20 imágenes se volvía a maquetar 21 veces en el hilo del escritorio, una por cada imagen que
  llegaba. El texto ya no salta al llegar las fotos.
- **Nueva orden `escritorio latencia`**: la vuelta más larga del escritorio desde la última vez y cuántas pasaron de 100 ms (lo que
  el ratón deja de responder). Sirve para medir y para las sesiones de búsqueda de fallos.

## Pruebas hechas

QEMU con el pendrive y una Wikipedia de prueba hecha con libzim 9 (como las de Kiwix): 100 MiB, 3000 artículos con 7 imágenes WebP
de 800×560 cada uno, 24 607 entradas, zstd. La medida es la vuelta más larga del escritorio (con el escritorio parado, en QEMU,
ronda los 10-50 ms).

| Momento | Antes (513) | Ahora |
|---|---|---|
| abrir la Wikipedia y su portada | 224 ms | 102 ms |
| buscar «madri», Intro y cargar el artículo con sus 7 imágenes | 217 ms | 57 ms |
| escribir 32 letras seguidas en el buscador y abrir | — | 80 ms |

| Otra prueba | Resultado |
|---|---|
| el artículo con 7 imágenes | el texto no se mueve al llegar cada foto |
| `test_wiki_438`, `test_wiki_494`, `test_unidades_466` | bien |
| `make WERROR=1` en x86_64 y AArch64, `hz_recorrido`, `pruebas-lcm`, pruebas del anfitrión relacionadas | x86_64 y AArch64 compilan sin avisos; `hz_recorrido`: todo bien; `pruebas-lcm`: los 5 grupos bien; pruebas del anfitrión relacionadas (rutas, pantalla, cola, ayuda, noticias, docgen, wiki, zim, paint, correo, partitura, unidades): 21 bien, ninguna falla |

No he podido probar con tu ZIM de 36 GB ni con el pendrive de verdad. Si al usarla todavía notas parones, ejecuta
`escritorio latencia` justo después y dime el número.

Archivos: `src/core/unidades.c`, `src/core/unidades.h`, `src/arch/x86_64/usbdisk.c`, `src/apps/wiki.c`, `src/apps/wiki.h`,
`src/apps/wiki_md.c`, `src/apps/wiki_gui.c`, `src/ui/gui.c`, `src/agent/shell_apps.c`. Marcas: `SOMA_515_FLUIDEZ`.
