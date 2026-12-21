# Parche 932: Recientes en el cuadro de abrir y guardar (SOMA_932_RECIENTES)

Primera mejora del cuadro común (926/930) que pediste tras acabar la lista: volver a lo último sin buscarlo carpeta a carpeta.

## Lo que se ve

- **Recientes**, el primer sitio de la izquierda al abrir o guardar (no al elegir una carpeta). Enseña lo último que se abrió
  o guardó con el cuadro, de más a menos reciente, en cualquier aplicación: el Bloc de notas ve los textos recientes, la
  Grabadora los .wav, etc. (solo los que la aplicación sabe abrir, o todos con «Todos los archivos»). Lo borrado y lo de un USB
  que ya no está no sale. Vacío: «Aún no has abierto ni guardado nada de este tipo».
- **Al abrir**, un reciente se abre como cualquier archivo (clic y Abrir, doble clic o Intro).
- **Al guardar**, pulsar un reciente lleva a su carpeta con su nombre puesto y elegido (para guardarlo encima o al lado).
- Las migas dicen «Recientes» y el botón de subir lleva a Mi unidad.

## Cómo está hecho

- `selector_logica.h` (lógica pura): la lista (`struct sel_rec`, hasta 12 rutas), `sel_rec_usa` (pasa la primera, sin repetir
  sin mirar mayúsculas; si no cabe, sale la más antigua), `sel_rec_quita`, `sel_rec_lee`/`sel_rec_escribe` (una ruta por línea)
  y `sel_rec_nombre`/`sel_rec_carpeta`. Al leer solo entran rutas absolutas de un largo válido, de archivo, sin caracteres de
  control y sin repetir: el archivo puede estar roto o tocado a mano.
- `selector.c`: lo que se elige (abrir o guardar) se apunta al cerrar el cuadro y se guarda en `/etc/recientes.conf` (persiste,
  como `/etc/escritorio.conf` del 913). Recientes es una «carpeta» especial (`recientes:`); al cargarla solo entran rutas de
  Mi unidad o de un USB que siguen existiendo; cada fila lleva el número de su ruta (`sel_item.rec`).

## Prueba

- `tests/test_selector_932.c` (anfitrión, ASan/UBSan): el orden, repetidos, el tope de 12, quitar, leer y escribir (CRLF,
  líneas vacías, relativas, repetidas, con control o carpetas fuera), nombre y carpeta, y 100 000 archivos al azar en los que
  solo entran rutas válidas y sin repetir. 7,4 millones de comprobaciones.
- QEMU: en el Bloc de notas, abrir `notas.txt` con el cuadro y volver a abrirlo: Recientes enseña `notas.txt`.
