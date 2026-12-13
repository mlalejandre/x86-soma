# Parche 769: renombrar varios a la vez

Marca: `SOMA_769_RENOMBRAR_LOTE`. De la auditoría de Archivos (tras el 768; luego vienen las pestañas, 770).

## Lo que cambia

Con varios elementos seleccionados, **Renombrar** (Ctrl+R o el menú, que ahora dice «Renombrar en lote...») abre
«Renombrar N elementos», con dos modos:

- **Numerar**: un nombre y se le añade 1, 2, 3... en el orden en que se ven («Vacaciones 1.jpg», «Vacaciones 2.jpg»...). Cada
  uno conserva su extensión; con 10 o más se rellena con ceros («Vacaciones 01.jpg») para que se ordenen bien. Sale escrito el
  nombre de la carpeta, ya seleccionado.
- **Reemplazar texto**: cambia un trozo por otro en todos los nombres, sin distinguir mayúsculas y sin tocar la extensión
  (dejar «Cambiar por» vacío quita el trozo). Tab pasa de un campo a otro.

Mientras se escribe se ve cómo quedarán los tres primeros. No deja aceptar si algún nombre quedaría vacío, con caracteres que no
valen, repetido entre ellos o igual que otro de la carpeta. Después quedan seleccionados con su nombre nuevo, y **Ctrl+Z** (o
«Deshacer») lo deshace, también con carpetas.

Si un nombre nuevo es el viejo de otro de los elegidos (por ejemplo, numerar «1.jpg, 2.jpg» al revés), se hace en dos pasos con
un nombre provisional, para que no choquen.

En los resultados de buscar en subcarpetas (767) no se ofrece: hay que abrir su carpeta.

## Cómo está hecho

- `src/apps/fm_lote.h`: los nombres nuevos (puro; `tests/test_fm_lote_769.c`).
- `src/apps/fm_lote.inc` (incluido en `fm.c`): el diálogo, la revisión y el renombrado. Renombrar uno usa ahora el mismo
  `fm_renombra_item`. En el registro de deshacer, `0x80` en `store` marca una carpeta.

## Pruebas

- `tests/test_fm_lote_769.c` y `tests/test_renombrar_lote_769.py` (en `make test`).
- `tests/prueba_lote_769.py` (a mano, QEMU con el pendrive de SOMA): tres fotos, Numerar «Playa», Reemplazar «playa» por «Mar» y
  Ctrl+Z; mira los nombres en el pendrive.
