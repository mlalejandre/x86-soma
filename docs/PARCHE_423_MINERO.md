# Parche 423 — El Minero (11): cortar

**Cortar** es copiar, comprobar y, solo si todo ha salido bien, quitar del origen. Se puede cortar de un disco interno con ext4
que se haya desbloqueado (Permitir escribir, parche 421) a cualquier destino: el pendrive de SOMA, un USB u otro disco interno
desbloqueado. Para quitar usa el motor del parche 422.

## En la ventana

En un disco desbloqueado aparece **Cortar** junto a Copiar (también Ctrl+X). Eliges, pulsas Cortar, abres el destino y pulsas
**Pegar aquí**. Al terminar, abajo se dice si se quitó del origen o por qué no.

## Con órdenes

`minero corta sda2:/Fotos /usb/MINERO/Rescate` (o a `nvme0:/Movido`). `minero estado` dice cómo quedó el origen.

## Cuándo no se quita nada del origen

Se copia igual, pero el origen sigue entero y se explica, si:
- la copia no terminó o se canceló;
- algún archivo dio error o tenía sectores ilegibles;
- había cosas que la copia no lleva (enlaces simbólicos, dispositivos, tuberías): borrarlas sería perderlas;
- no todo quedó comprobado leyéndolo otra vez del destino;
- el disco de origen se volvió a bloquear mientras tanto.

No se corta un volumen entero, ni de un disco bloqueado o que no sea ext4 (NTFS todavía no se escribe). El informe de la copia
(`INFORME_MINERO.txt`, en el destino) apunta lo que se quitó del origen.

## Pruebas

`python3 tests/prueba_minero_423.py` (QEMU q35, a mano; necesita e2fsprogs): un NTFS y un ext4 con fotos, 300 documentos, un archivo
de 6 MiB y una carpeta con un enlace en el SATA, un NVMe en ext4 y el USB. Comprueba los rechazos, cortar al USB y al NVMe, y que
la carpeta con el enlace no se quita; y desde el anfitrión: `e2fsck -fn` sin quejas en los dos ext4, lo cortado en el destino igual
que era y fuera del origen, lo demás igual y el NTFS sin un byte cambiado.

Hace falta `make`.
