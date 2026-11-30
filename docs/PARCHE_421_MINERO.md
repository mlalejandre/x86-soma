# Parche 421 — El Minero (10): copiar a otro disco interno

Hasta ahora El Minero solo guardaba en el pendrive de SOMA o en un USB. Ahora también puede guardar en **otro disco interno del
equipo** con ext4 (Linux), usando el motor del parche 420. Los discos internos siguen siendo de solo lectura **mientras no se
desbloquee uno a mano**.

## En la ventana

1. Abre el disco interno donde quieres guardar (ext4). Arriba sale **Permitir escribir**.
2. Un diálogo explica lo que se va a hacer: solo se crean carpetas y archivos nuevos, no se cambia ni se borra nada de lo que ya hay
   y queda libre lo reservado para el sistema. Pulsa **Permitir**.
3. Copia lo que quieras salvar de otro disco y, en el desbloqueado, pulsa **Pegar aquí** (Ctrl+V). Vale también para los borrados
   y lo encontrado por firmas.
4. **Bloquear** lo deja otra vez de solo lectura. Al reiniciar SOMA, todos vuelven a estar bloqueados.

## Con órdenes

- `minero desbloquea sda2` y `minero bloquea sda2`.
- El destino se escribe como el origen: `minero cp sda1:/Users/Ana sda2:/RESCATE` y `minero recupera sda1 nvme0:/Recuperados`.
- `minero destinos` enseña los discos internos desbloqueados, y `minero` (discos) los marca.

## Lo que no se deja (y se explica por qué)

- Desbloquear un ext4 que no se desmontó bien (diario pendiente, montado o hibernado), con errores o con funciones que el motor no
  conoce; un NTFS (todavía no) u otros sistemas.
- Copiar dentro del mismo volumen.
- Recuperar borrados o buscados por firmas al mismo disco de donde salen: se pisaría justo lo que se busca.

Lo copiado se comprueba leyéndolo otra vez del destino, conserva su fecha de modificación (pasada a UTC si venía de FAT o exFAT) y
el informe (`INFORME_MINERO.txt` o `INFORME_RECUPERADOS.txt`) queda en la carpeta de destino, como en el USB. Al terminar, el volumen
se vuelve a abrir para que se vea lo nuevo al explorarlo.

## Pruebas

`python3 tests/prueba_minero_421.py` (QEMU q35, a mano; necesita e2fsprogs): un SATA con NTFS, un ext4 nuevo con cosas dentro, el
ext4 del 409 con el diario a medias y el NTFS con borrados del 417, más un NVMe en ext4. Comprueba los rechazos, la copia del NTFS
y de todo el ext4 del 409 (con `Mayus.txt` y `mayus.txt`, que en ext4 sí conviven), la recuperación al NVMe y bloquear otra vez; y
desde el anfitrión: `e2fsck -fn` sin quejas en los dos ext4, lo copiado y recuperado igual que el original y con su fecha, lo que
ya había intacto y las demás particiones iguales byte a byte.

Hace falta `make`.
