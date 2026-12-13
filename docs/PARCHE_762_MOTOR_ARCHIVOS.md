# Parche 762: copiar y mover carpetas, en segundo plano

Marca: `SOMA_762_MOTOR_ARCHIVOS`. Primer paso del plan de Archivos y arrastrar y soltar (`CLAUDE.md`, «Lo siguiente»).

## Lo que pasaba

Archivos solo copiaba archivos sueltos («Las carpetas no se pueden copiar aún»), cargando el archivo entero en memoria y en el
hilo de la ventana: con un archivo grande la ventana se quedaba quieta y por encima de 32 MiB fallaba. Si ya había uno con el
mismo nombre, el pegado inventaba otro nombre sin preguntar; no había progreso ni forma de cancelar.

## El motor: `src/apps/fop.c`

Código puro (sin memoria del núcleo ni discos): todo lo hace a través de `struct fop_ops`. Copia y mueve archivos y carpetas
enteras por trozos (256 KiB), con progreso (archivos y bytes), cancelar y conflictos. Las reglas son las de los gestores de
archivos habituales:

- Pegar en la misma carpeta crea «nombre (copia).ext», «nombre (copia 2).ext»... (y copiar una copia no apila «(copia) (copia)»);
  mover a la misma carpeta no hace nada.
- Una carpeta no se copia ni se mueve dentro de sí misma.
- Si ya existe un archivo con ese nombre, se pregunta: **Reemplazar**, **Conservar los dos** (nombre nuevo), **Saltar** o
  **Cancelar**, con «Hacer lo mismo con los demás que se repitan». Dos carpetas con el mismo nombre se juntan y solo preguntan
  los archivos repetidos. Un archivo nunca reemplaza a una carpeta (ni al revés): se conservan los dos.
- Reemplazar escribe primero en un temporal (`.~nombre.soma-tmp`) y solo al acabar quita el viejo: si algo falla o se cancela,
  el original sigue ahí.
- Mover dentro del mismo volumen es renombrar (al momento, sin contar lo de dentro); entre volúmenes (Mi unidad, la carpeta de
  ROM, un USB) se copia y el original se borra solo si se copió bien. Lo que se salta o falla se queda en el origen, con su
  carpeta.
- Un archivo que falla (sin espacio, no se puede leer) no para el resto: se cuenta y el primer error se dice al final.

## Los discos de SOMA: `src/apps/fop_soma.c`

- Unidades exFAT (Mi unidad, `/modelos/roms`, USB exFAT): leer y escribir por trozos (`unid_leer`, `unid_escribir` +
  `unid_anadir`), renombrar con `unid_renombrar`.
- USB FAT: se leen por trozos; no se escriben.
- RamFS (`/tmp`) y los archivos cifrados (llavero y caja fuerte): enteros por `vfs_read_alloc`/`vfs_write`, que cifran y
  descifran. Entre la caja fuerte y fuera de ella no se renombra (habría que cifrar o descifrar): se copia.
- BIGFS, con el prefijo `/big` (como en el portapapeles).
- Dónde se puede escribir: lo mismo que Archivos (`fm_escribible`): Mi unidad, `/tmp`, los USB exFAT y la carpeta de ROM; los
  modelos de `/modelos` no.

## Archivos: `src/apps/fm_trabajo.inc`

Un trabajo a la vez para todas las ventanas, en el hilo «archivos». Si dura más de 0,3 s, cada ventana de Archivos dibuja abajo a
la derecha una tarjeta con «Copiando 3 de 120», la barra, el archivo y los MiB, y **Cancelar**; mientras tanto se puede seguir
usando Archivos. La pregunta de un conflicto tapa la ventana (Intro: conservar los dos; Esc: cancelar). Al acabar, un aviso dice
lo que ha pasado («Copiados 5 elementos», «1 saltado», «2 no se pudieron copiar...»), las ventanas se recargan y la que muestra
la carpeta de destino selecciona lo pegado. Copiar y cortar ya aceptan carpetas. El portapapeles admite ya varias rutas (una por
línea) para la selección múltiple (763).

También: la ayuda de la barra lateral («Clic derecho para...») ya no se dibuja encima de la lista cuando esta llega abajo.

## Pruebas

- `tests/test_fop_762.c` (57): un sistema de archivos en memoria con dos volúmenes y una carpeta de solo lectura: copiar y mover
  archivos y carpetas, nombres de copia, dentro de sí misma, los cuatro conflictos y «para todos», juntar carpetas, archivo
  contra carpeta, sin espacio (falla uno, siguen los demás, nada a medias), cancelar a mitad (también al reemplazar), destinos
  raros, carpetas muy hondas, varias fuentes y sin fugas de memoria.
- `tests/test_fop_soma_762.c` (26): con `unidades.c` y `exfat.c` de verdad: Mi unidad, MODELOS y un USB; a la carpeta de ROM y
  desde ella, renombrar, los modelos intocables, la caja fuerte (cifra al entrar, descifra al salir), RamFS.
- `tests/test_fm_trabajo_762.py`: Archivos usa el motor (pegar, dibujar, ratón, teclas, `fm_version` mientras trabaja).
- `tests/prueba_archivos_762.py` (a mano, QEMU con un pendrive de verdad): copiar una carpeta con un archivo de 24 MiB y un
  conflicto, contestar con Intro y mirar el pendrive desde fuera.

## Lo siguiente

763 la selección múltiple, 764 arrastrar y soltar.
