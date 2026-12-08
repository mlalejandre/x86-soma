# Parche 603 — Papelera

<!-- SOMA_603_PAPELERA -->

Sugerencia 13 de la valoración. En el gestor de archivos, Eliminar borraba para siempre.

## El cambio

- En **Mi unidad**, Eliminar (Supr o el menú) **mueve a la Papelera** (`/usuario/Papelera`). El diálogo lo dice: «Se moverá a la
  Papelera (se puede recuperar)».
- **Mayúsculas+Supr**, o eliminar algo que ya está en la Papelera, sigue borrando para siempre (y el diálogo lo dice).
- Dentro de la Papelera, el menú del archivo ofrece **Recuperar** (vuelve a la carpeta de donde salió; si esa carpeta ya no
  existe, se crea), **Eliminar para siempre** y **Vaciar la Papelera**.
- Si ya hay algo con el mismo nombre, se numera: «carta (2).txt», tanto al tirarlo como al recuperarlo.
- De dónde vino cada cosa se apunta en `/etc/papelera.txt`, fuera de la vista.
- Orden `papelera`: `[lista] | mueve <ruta> | recupera <nombre> | vacia`.

## Comprobado

- `tests/prueba_papelera_603.py` (nueva, QEMU con un pendrive de SOMA de verdad), mirando el pendrive desde fuera con el equipo
  apagado:
  - dos cartas con el mismo nombre (la segunda se numera) y una carpeta con subcarpetas van a la Papelera;
  - la carta recuperada vuelve entera a Docs; la carpeta vuelve con todo lo que tenía;
  - vaciar borra para siempre (6/6).
- x86_64 y aarch64 compilan sin avisos. Necesita `make`.
