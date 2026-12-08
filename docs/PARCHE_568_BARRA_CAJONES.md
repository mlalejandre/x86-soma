# Parche 568 — El Monitor del sistema en la barra; Ajustes y Calendario, siempre colgados de ella

<!-- SOMA_568_BARRA_CAJONES -->

Pedido por el autor: Ajustes y el Calendario tienen que aparecer anclados a la barra igual que el menú de apagar o la ayuda, y el
Monitor del sistema tiene que tener su propio icono a la derecha de la barra y abrirse anclado como ellos.

## Lo que había

Desde el 507, el icono de red y el reloj ya abrían Ajustes y el Calendario como cajón pegado a la barra, pero con los botones de
ventana (apartar, maximizar, cerrar) en el título, así que parecían ventanas normales. Abiertos desde el panel de SOMA o Inicio
salían como ventana flotante en cualquier sitio. El Monitor del sistema no tenía icono en la barra.

## El cambio

- **Icono del Monitor del sistema** (`SI_GAUGE`, cian) a la izquierda de la red: `[ monitor ] [ red ] [ hora ] [ ? ] [ apagar ]`.
  Un clic abre el monitor como cajón debajo de su icono (900 × 660); otro clic, Esc o un clic fuera lo recogen. Con el cajón
  abierto el icono se ve pulsado. Rótulo: «Monitor del sistema».
- **Desde el panel o Inicio**, Ajustes, el Calendario y el Monitor también cuelgan de su icono. Ajustes conserva la página en la
  que estuviera (por el icono de red sigue abriendo Redes). En pantallas de menos de 1024 × 640 se abren como siempre.
- **Sin botones mientras cuelgan de la barra**, como el menú de apagar. El título se sigue pudiendo arrastrar: al hacerlo, el
  cajón se despega y vuelve a ser una ventana normal con sus tres botones. No se pierde ninguna función.
- La orden `ajustes`, el agente y las pruebas abren las ventanas como siempre.

## Archivos

| Archivo | Cambio |
|---|---|
| `src/ui/horizonte_geom.h` | el rectángulo `monitor` en la geometría de la barra |
| `src/ui/gui_horizonte.c` | dibujo, clic y rótulo del icono; Inicio usa `hz_cajon_de`; sin botones en un cajón |
| `src/ui/gui_cajon.c` | `hz_cajon_de`, `hz_cajon_abre_ex`; tamaño del monitor; el icono cuenta como «dentro» |
| `src/ui/gui_ventanas.c` | en un cajón, el título no tiene zonas de botón |
| `tests/test_hz_geom_471.c` | el monitor entra en las comprobaciones de orden y solapes |
| `README.md`, `CHANGELOG.md`, `docs/INDICE.md` | la línea, el apartado y el índice |

## Comprobado

- QEMU 1920 × 1080: el icono abre el Monitor colgado de la barra; red y reloj, Ajustes y Calendario sin botones; desde el panel,
  «ajustes» + Intro cuelga Ajustes de la red en la página Apariencia.
- `test_hz_geom_471`: 82.092 comprobaciones, 0 fallos. `make ci`.
- Necesita `make`.
