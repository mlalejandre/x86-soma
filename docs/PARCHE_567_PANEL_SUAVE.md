# Parche 567 — El panel de SOMA entra sin sacudir el escritorio

<!-- SOMA_567_PANEL_SUAVE -->

Al abrir el panel de SOMA (al arrancar, con la tecla Windows o desde la barra) con ventanas abiertas, el 498 animaba una copia del
escritorio entero que se estrechaba al ritmo del panel. El fondo se estrechaba con ella, y en el último paso se pintaba todo de
verdad: el fondo volvía de golpe a su tamaño y las ventanas cambiaban de su copia estirada a su aspecto real. Era un salto brusco
justo al final de una animación muy suave. Al cerrar el panel pasaba lo mismo al revés.

## El cambio

- **El fondo no se mueve.** Antes de animar se pinta una vez el escritorio sin ventanas y se usa tal cual en cada paso: es el
  mismo que queda con el panel abierto, así que no hay salto.
- **Solo se mueven las ventanas.** Cada una va de su sitio al apartado (o al revés), con su sombra, estirando su propia imagen.
- **Fundido final.** Al terminar se pintan las ventanas de verdad y la última imagen de la animación se funde con ellas en 120 ms
  (curva que frena al final), en vez de cambiar de un fotograma al siguiente.
- Si falta memoria para las copias, o con las animaciones apagadas, se hace como antes. Con el panel por encima (pantallas
  estrechas, con velo) no cambia nada.

El estado final (panel abierto o cerrado, sitio y tamaño de cada ventana) es exactamente el mismo de antes.

## Archivos

| Archivo | Cambio |
|---|---|
| `src/ui/gui_panel.c` | `hzp_fondo_solo`, `hzp_ventanas_paso`, `hzp_paso2`, `hzp_funde`; `hzp_entra` y `hzp_sale` los usan |
| `src/drivers/fb.c`, `fb.h` | `fb_mezcla_rect`: mezcla dos copias de un rectángulo sin liberarlas |
| `README.md`, `CHANGELOG.md`, `docs/INDICE.md` | la línea, el apartado y el índice |

## Comprobado

- Filmado en QEMU a cámara lenta (animación de 2,4 s) con el fondo «aurora» y la Hoja de cálculo: el fondo no cambia en ningún
  fotograma de la apertura ni del cierre; las ventanas acaban donde antes.
- `make WERROR=1` (x86_64) y `make ARCH=aarch64 WERROR=1` sin avisos; `make ci`.
- Necesita `make` (cambia el núcleo).
