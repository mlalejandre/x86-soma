# Parche 422 — Borrar en ext4 con cuidado

El motor del parche 420 solo sabía borrar los archivos que él mismo había creado (para deshacer una copia a medias). Para **cortar**
(copiar y después quitar del origen) hace falta borrar lo que haya hecho Linux, y eso es lo que añade este parche:
`ext4w_elimina(e, ruta, recursivo, cancelar, &cuantos)`.

## Qué sabe borrar

- Archivos con extensiones de cualquier profundidad (también las que están sin inicializar) y archivos de ext2/ext3 con bloques
  indirectos (simples, dobles y triples), en discos que se pasaron a ext4.
- Datos en línea (`inline_data`): archivos y carpetas que viven dentro del inodo, también las entradas que no caben y Linux guarda
  en el atributo `system.data`.
- Enlaces simbólicos rápidos (el destino en el inodo) y lentos, tuberías y dispositivos.
- Enlaces duros: si al archivo le quedan otros nombres, solo se quita ese nombre y baja la cuenta.
- Atributos extendidos en su propio bloque: si el bloque lo comparten varios archivos, solo baja su cuenta (con su suma de
  control); si no, se suelta.
- Carpetas enteras (con `recursivo`), también las grandes con índice (htree): en las hojas del índice se quita la entrada igual que
  en una carpeta normal. A la carpeta de arriba se le quita el enlace de `..`.

## Qué no toca

La raíz, `lost+found` y los inodos reservados del sistema; carpetas cifradas; lo que guarde atributos en otros inodos (`ea_inode`);
y carpetas metidas a más de 64 niveles. Se puede parar a medias (`cancelar`): lo ya borrado queda borrado y el volumen, sano.

## Orden

Primero se quita el nombre de la carpeta, después se sueltan los bloques y por último el inodo. Si se corta la luz en medio, como
mucho queda un inodo sin nombre que e2fsck lleva a `lost+found`; nunca un nombre que apunte a algo ya soltado.

## Pruebas

`python3 tests/test_ext4w_422.py` (en `make test`, con ASan/UBSan; sin e2fsprogs se omite), con `e2fsck -fn` después de cada paso:
- Un árbol de `mke2fs -d` (archivos de muchos tamaños, uno de 8 MiB, enlaces rápidos y lentos, un enlace duro, una tubería,
  atributos en su bloque, una carpeta de 2500 entradas con índice y carpetas hondas) en ext4, sin metadata_csum, con bloques de
  1 KiB, con datos en línea y en un ext3 pasado a ext4.
- Una entrada de carpeta guardada en `system.data`, hecha a mano como la haría Linux.
- Un bloque de atributos compartido por dos archivos.
- Lo que no se borra: la raíz, `lost+found` y una carpeta sin recursivo.

No hace falta `make` para nada que se vea: lo usará El Minero para cortar en el parche siguiente.
