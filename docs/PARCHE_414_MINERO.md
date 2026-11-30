# Parche 414 — El Minero (4): los discos del equipo y la orden `minero`

El 413 dejó listo el motor (`src/core/minero_core.c`): NTFS, ext2/3/4, FAT y exFAT con una sola interfaz y una copia que rescata.
Este parche lo conecta con el equipo: busca los discos internos, abre sus particiones, sabe adónde se puede copiar y copia en
segundo plano. Todo desde la orden `minero`; la ventana llega en el 415.

## Qué discos ve

- Los discos internos que ve SOMA: SATA (AHCI) y NVMe, y también un USB externo enchufado (que además puede ser destino).
- **Nunca** el disco del sistema ni el pendrive del que arrancó SOMA (`discos_es_sistema()`, el mismo criterio que la
  herramienta de discos del 331).
- Discos con MBR o GPT (cada partición es un volumen: `sda1`, `nvme0p2`) y discos sin tabla (el disco entero: `nvme0`).
- Lo que no se puede abrir se dice con su nombre: BitLocker, LUKS, LVM, intercambio de Linux, XFS, ReFS, APFS, HFS+.

## Solo lectura, y avisos

Sobre los discos internos no se escribe nada: ni el diario de ext4 ni el `$LogFile` de NTFS. Los avisos:

- **Windows hibernado o con «inicio rápido»** (`hiberfil.sys` empieza por `hibr`): lo que se ve es el disco tal como estaba antes
  de hibernar. Se puede copiar, pero los cambios más recientes pueden no estar.
- **ext4 que no se apagó bien**: el diario se repasa en memoria (como haría Linux al montarlo) y el disco no se toca.
- **Cifrado**: sin la clave no se puede leer; no se intenta.

## La orden

```
minero                              los volumenes, con tipo, tamano, etiqueta y avisos
minero destinos                     adonde se puede copiar: el pendrive (/usuario) y los USB externos (/usb/NOMBRE)
minero ls sda1                      la raiz
minero ls sda2:/home/ana -a         una carpeta, con los ocultos
minero ls nvme0p3:"/Mis fotos"      con espacios, entre comillas
minero cp sda1:/Users/Ana/Documents /usb/RESCATE/Ana
minero cp sda2:/ /usuario/Linux     el volumen entero
minero estado                       como va (archivos, bytes, velocidad, errores) y donde esta el informe
minero cancelar
```

- La copia va en su propio hilo y con su propio volumen abierto: se puede seguir explorando mientras tanto. Una copia a la vez.
- Antes de crear nada en el destino se mira que el origen exista y que el destino sea una unidad que se pueda escribir.
- Dentro de la carpeta de destino queda lo copiado y `INFORME_MINERO.txt`: origen, destino, fecha, resultado, y cada archivo
  saltado, renombrado (y cómo quedó), con sectores ilegibles o con error. Si ya hay un informe, el nuevo es
  `INFORME_MINERO (2).txt`.
- Lo del 413 sigue valiendo: nombres que exFAT no admite arreglados, nada se pisa (`foto (2).jpg`), sectores malos reintentados
  de sector en sector, cada archivo verificado al terminar.
- No es una orden para los agentes (`CMD_F_NORMAL`, no `CMD_F_SAFE`): solo la persona.

## Por dentro

- `src/apps/minero.c` / `minero.h`. Las lecturas de disco van con un cerrojo propio: el controlador AHCI tiene un único búfer
  de DMA y dos hilos leyendo a la vez (quien explora y la copia) se pisarían.
- Cada volumen tiene su cerrojo y se abre la primera vez que se usa.
- Los destinos son las unidades de `unidades.c` (`unid_*`); la copia escribe con ellas y crea las carpetas que falten.
- `minero_core.c` (solo líneas nuevas): el informe dice cómo quedó cada archivo renombrado, y un nombre que exFAT no admitiría
  da «no existe» en vez de «datos dañados».

## Pruebas

- `python3 tests/test_minero_413.py`: el motor (sin cambios en lo que comprueba).
- `python3 tests/prueba_minero_414.py` (a mano, necesita QEMU y `make ARCH=x86_64`): un SATA con NTFS, ext4 (con el diario a
  medias), FAT32 y un BitLocker falso; un NVMe exFAT; un USB exFAT como destino. Comprueba en SOMA el listado, los avisos, las
  copias y los errores, y desde el anfitrión que los discos internos no han cambiado ni un byte y que cada archivo copiado
  coincide con el original (CRC-32), incluido el `mayus.txt` que choca con `Mayus.txt` y queda como `mayus (2).txt`.

## Lo que falta

- 415: la ventana (explorador con dos paneles, copiar, cortar y pegar) y el icono en el escritorio.
- Después: imágenes de disco y clonado (reanudable, con SHA-256, y restaurar), recuperar borrados (NTFS y FAT) y por firmas, y
  escribir con cuidado en NTFS y ext4 (y así poder copiar a otro disco interno).
