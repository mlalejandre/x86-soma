# Parche 501 · Fondo de pantalla

Petición del propietario: «posibilidad de añadir un fondo de pantalla».

## Qué hay

- **Seis fondos dibujados por SOMA** a la resolución exacta de la pantalla (sin archivos: se calculan en un momento): Aurora,
  Atardecer, Océano, Nebulosa, Bosque y Grafito. Y «Negro», el de siempre.
- **Cualquier imagen** JPEG o PNG: se ajusta llenando la pantalla sin deformarla (recorta lo que sobra).
- **Dónde se elige**: en el panel de SOMA > Aplicaciones > «Fondo de pantalla», o con **clic derecho en el escritorio vacío**.
  Sale una tarjeta con las miniaturas de los dibujados y de las imágenes de tu carpeta Imágenes (hasta seis); al elegir uno se
  pone enseguida y la tarjeta sigue abierta para comparar (Esc la cierra). Con el teclado: flechas e Intro.
- **Orden**: `escritorio fondo aurora|atardecer|oceano|nebulosa|bosque|grafito|ninguno|/ruta/imagen.jpg` (sin nada, dice el
  actual).
- Se guarda en `/etc/escritorio.conf` (`FONDO …`) y se rehace solo si cambia la resolución. Si la imagen no se puede leer, lo dice
  y queda el negro.
- Con fondo, la indicación del escritorio vacío («Pulsa la tecla Windows…») lleva una placa oscura para que se lea.

## Rendimiento

El escritorio repone el fondo igual que antes borraba en negro: solo lo que cambió (`fb_clear_changed_fondo`) y, de vez en cuando,
entero (`fb_clear_fondo`), copiando de la imagen ya preparada. La imagen ocupa lo que la pantalla (unos 8 MB a 1920×1080).

## Pruebas hechas

| Prueba | Resultado |
|---|---|
| QEMU: `escritorio fondo aurora`, `oceano`, `nebulosa`, `atardecer`, `bosque` | cada fondo a pantalla completa, la barra encima |
| QEMU: clic derecho en el escritorio vacío | la tarjeta con las 7 miniaturas, la actual marcada |
| QEMU: mover el ratón por el escritorio con fondo | la placa de la indicación no se oscurece ni deja restos (fondo repuesto en cada fotograma) |
| `make hz-check`, todas las pruebas del anfitrión, `make WERROR=1` en las dos arquitecturas | `hz_recorrido`: todo bien (15 recorridos); pruebas del anfitrión relacionadas (rutas, pantalla, cola, ayuda, agentes, noticias, docgen, wiki, zim, paint: 14 grupos) bien, ninguna falla; x86_64 y AArch64 compilan sin avisos. La batería completa del anfitrión se pasa sobre todo junto en el 504 |

Archivos: `src/ui/gui_fondo.c` (nuevo), `src/drivers/fb.c`, `src/drivers/fb.h`, `src/ui/gui_fotograma.c`, `src/ui/gui_ventanas.c`,
`src/ui/gui_panel.c`, `src/ui/gui_horizonte.c`, `src/ui/gui.c`, `src/agent/shell_apps.c`, `Makefile`. Marcas: `SOMA_501_FONDO`.
