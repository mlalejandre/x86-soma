# Parche 913 — Agrupar, vista previa, atar y recorrido se guardan

<!-- SOMA_913_CONF_GUARDA -->

Tercero de la lista de mejoras. Cuatro opciones recientes eran órdenes que se perdían al reiniciar SOMA.

## Qué se guarda y dónde

| Orden | Archivo | Línea |
|---|---|---|
| `escritorio agrupar on\|off` (909) | `/etc/escritorio.conf` | `AGRUPAR off` (encendido, que es lo de fábrica, no escribe nada) |
| `escritorio vista previa on\|off` (909) | `/etc/escritorio.conf` | `VISTAPREVIA off` |
| `megadrive atar on\|off` (905) | `/etc/consolas.conf` | `ATAR 0\|1` |
| `megadrive recorrido on\|off` (907) | `/etc/consolas.conf` | `RECORRIDO 0\|1` |

(Igual que `TACTIL deslizar off` del 910.)

## Cómo funciona

- **Escritorio:** la orden cambia la opción y pide guardar (`gui_escritorio_guarda_pide`); el hilo del escritorio escribe el
  archivo en su siguiente vuelta (`her_desk_save`), como ya hacía con el tema y el fondo, para que dos hilos no escriban a la vez.
  Al arrancar, `her_desk_load` lee las dos líneas.
- **Consolas:** `/etc/consolas.conf` ya guardaba el modo de imagen y el de la Neo Geo. La lectura pasa a `conf_carga` (una vez
  por arranque) y la escritura (`conf_guarda`) añade `ATAR` y `RECORRIDO`. Las órdenes `megadrive atar`, `recorrido`, `imagen` y
  `neogeo` llaman antes a `conf_carga`: con la ventana de Consolas sin abrir todavía, la orden escribía el archivo con los
  valores de fábrica y **borraba** el modo de imagen guardado (fallo que ya tenían `imagen` y `neogeo`).

## Pruebas

- `test_mdapp_372`: con un `/etc/consolas.conf` de antes (`IMAGEN 3`, `NEOGEO 2`) y la ventana sin abrir, `atar off` y
  `recorrido off` se guardan y el modo de imagen y el de la Neo Geo siguen; al arrancar otra vez se leen los cuatro; `atar on`
  se guarda. La prueba del 724 (reabrir Consolas) simula ahora el arranque entero.
- En QEMU: `escritorio agrupar off`, `escritorio vista previa off` y `tactil deslizar off` dejan sus tres líneas en
  `/etc/escritorio.conf`; `escritorio agrupar on` quita la suya.
