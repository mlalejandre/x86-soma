# Parche 1204: el disco de SOMA PC, dentro y fuera de DOS

<!-- SOMA_1204_PC_DISCO -->

Va encima del 1203. El plan está en [SOMA_PC.md](SOMA_PC.md). Lo pidió el autor: que SOMA PC tenga su propio disco y que ese disco se use también desde SOMA.

## Qué hace

- **Crear el disco duro.** En la ventana, en C:, «Crear uno»: 100, 250 o 500 MB. Se guarda en Mi unidad, en `SOMA PC/Disco C.img`, ya con su partición y su formato. En la Terminal, `abrir somapc
  crea 200` (de 10 a 504 MB).
- **Está en Archivos, como «SOMA PC (C:)»**, y en la Terminal en `/usb/SOMA_PC`: se copia, se arrastra, se abre, se cambia de nombre y se borra como en cualquier carpeta, desde cualquier aplicación.
- **Con la máquina apagada se lee y se escribe. Encendida, SOMA solo lee**, y ve al momento lo que escribe DOS. DOS guarda en memoria la tabla de archivos, y escribir por debajo le estropearía el
  disco. Para pasar archivos con la máquina encendida está previsto el parche siguiente: una carpeta de SOMA que DOS ve como la unidad S:.
- **Nombres largos.** Los archivos copiados desde SOMA conservan su nombre, como en Windows 95. DOS ve el corto: «carta de Ana.txt» es `CARTAD~1.TXT`. Un DEFRAG o un SCANDISK de MS-DOS puede quitar los largos; los archivos no se
  pierden.
- Arranca un disco sin sistema y lo dice: «Pon en A: el primer disquete de MS-DOS y pulsa una tecla».

## Cómo funciona

- `src/apps/pc_fat.[ch]`: FAT12 y FAT16, puro. Al cambiar un archivo se escribe primero lo nuevo en sitio libre, después la FAT y por último la entrada: un corte deja el viejo o el nuevo, enteros.
- `src/apps/pc_unidad.[ch]`: lo engancha a la capa de unidades (`src/core/unidades.c`) como una unidad más, `UNID_OTRO`. Por eso lo ven todas las aplicaciones sin cambiarlas.
- El disco nuevo tiene 16 cabezas y 63 sectores por pista, FAT16 y un sector de arranque propio (`tests/asm/pc_arranque_1204.asm`).

## Comprobado

- `tests/test_pc_fat_1204.c`: miles de operaciones al azar contra un modelo, la FAT entera comprobada, cortes en cada escritura e imágenes estropeadas, con ASan y UBSan.
- `tests/test_pc_unidad_1204.c`: por la capa de unidades de verdad, sobre exFAT.
- `tests/prueba_somapc_disco_1204.py` (QEMU, con un pendrive de SOMA): se crea el disco, la Terminal copia un archivo, DOS lo lee y escribe otro, SOMA lo ve, y tras reiniciar sigue ahí. Desde fuera,
  `fsck.fat` no encuentra errores y el archivo está entero.
- A mano, en el anfitrión: `SYS C:` de FreeDOS y arrancar del disco duro sin disquete.
- **Sin probar**: MS-DOS 6.22 y el T480s.

## Archivos protegidos

No toca ninguno.
