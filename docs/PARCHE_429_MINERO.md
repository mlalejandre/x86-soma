# Parche 429 — El Minero (15): copiar a un disco de Windows (NTFS)

Con el motor del 428, El Minero ya puede usar como destino un disco interno con **NTFS**, igual que hacía con ext4 desde el 421:
copiar, pegar y recuperar borrados a una carpeta nueva de un disco de Windows.

## Cómo se usa

- En la ventana: abre el disco NTFS, pulsa **Permitir escribir** (el aviso recuerda pasar `chkdsk /scan` en Windows después),
  y pega ahí lo que hayas copiado de otro disco, o lo recuperado de los borrados. **Bloquear** lo deja otra vez solo para leer.
- En la consola: `minero desbloquea sda1`, `minero cp sda2:/Fotos sda1:/RESCATE`, `minero recupera nvme0 sda1:/Recuperados`,
  `minero bloquea sda1`. `minero destinos` lo enseña como destino mientras está desbloqueado.

## Qué hace y qué no

- Solo crea carpetas y archivos nuevos: no cambia ni borra nada de lo que ya había en Windows.
- Los nombres que Windows no admite se cambian (como al copiar a exFAT), y si dos nombres solo se diferencian en mayúsculas
  (`Mayus.txt` y `mayus.txt`, que en Linux son dos archivos), el segundo se queda como `mayus (2).txt`. Todo sale en el informe.
- Cada archivo se comprueba leyéndolo otra vez del disco, con su fecha de modificación.
- Si una copia se cancela o falla a medias, ese archivo no llega a aparecer (se deshace entero).
- No se deja desbloquear un NTFS de un Windows que no se apagó del todo (sucio, diario pendiente, hibernado o con inicio rápido):
  dice por qué y qué hacer.
- **Cortar** desde un disco NTFS todavía no: haría falta borrar en Windows. Se avisa de que copies.
- El informe (`INFORME_MINERO.txt` o `INFORME_RECUPERADOS.txt`) recuerda pasar `chkdsk /scan` desde Windows (solo mira; es la
  forma de estar seguro mientras esto es nuevo).

## Por dentro

`src/apps/minero.c`: un estado `XN` y las funciones `n_*` (abrir, carpetas, escribir, leer para comprobar, libre, fecha, cerrar)
con `ntfsw`; las `x_*` del 421 pasan a ellas cuando el destino es NTFS. Para comprobar lo escrito se busca el registro por los
índices una vez por archivo (`ntfsw_registro`) y se lee con `ntfs_read_mref`, sin recorrer carpetas enteras.
`src/apps/minero_gui.c`: el botón Permitir escribir también para NTFS, la línea del aviso y cortar que no.

## Pruebas

- `python3 tests/prueba_minero_429.py` (QEMU, a mano; necesita ntfs-3g y e2fsprogs): un NTFS nuevo con cosas de antes (ntfscp), el
  ext4 del 409, el NTFS del 408, un NTFS hibernado y el NTFS con borrados del 417. Desbloquear (el hibernado no), copiar el ext4
  entero y una carpeta del otro NTFS, recuperar los borrados, bloquear y volver a desbloquear (quedó limpio). Desde el anfitrión:
  `tests/ntfs_revisa.py`, `ntfsfix -n` y `ntfsresize -i -n` sin quejas; todo igual (contenido y fecha) leído con Python y con
  `ntfscat`; lo de antes intacto; las demás particiones y el NVMe iguales byte a byte.
- `tests/prueba_minero_421.py`: el caso «en NTFS todavía no» ahora espera que se pueda desbloquear (sin escribir nada en él).

Hace falta `make`.
