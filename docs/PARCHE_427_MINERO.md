# Parche 427 — El Minero (14): restaurar una imagen y clonar

Lo que faltaba para que El Minero haga lo de Clonezilla: volver a poner una imagen en un disco y copiar un disco (o una partición)
entero a otro.

## En la ventana

- **Clonar** (en un disco del equipo): elige el destino de la lista. Solo salen los que caben y no se pisan con el origen.
- **Restaurar** (en el pendrive o en un USB, con una imagen `.img` elegida): igual.
- En los dos, el destino se borra entero: hay que escribir su nombre para que se active **Borrar y clonar** / **Borrar y
  restaurar**. Abajo se ve cómo va y se puede **Parar**.

## Con órdenes

- `minero restaura /usb/RESCATE/sda.img sdb sdb` y `minero clona sda1 sdb1 sdb1`: el último nombre es la confirmación (sin él, solo
  se dice lo que se borraría).
- `minero estado` dice cómo va; `minero cancelar` lo para.

## Cómo

El mismo motor que las imágenes (parche 416): primero se copia lo que se lee bien (lo que no, a ceros y apuntado), después se
insiste sector a sector en lo que falló y al final se lee el destino entero y se compara su SHA-256 con el de lo leído. Al
restaurar, además, se mira el `.sha256` que se guardó con la imagen: si no cuadra, la imagen se estropeó desde que se hizo y se
avisa. Al terminar se vuelven a leer los discos, porque la tabla de particiones puede haber cambiado.

## Lo que no se deja

- El disco del sistema y el pendrive de SOMA.
- Un destino que se pisa con el origen (clonar una partición a su propio disco entero, por ejemplo).
- Un destino más pequeño que el origen (si es más grande, lo que sobra queda como estaba).
- Restaurar a un USB una imagen que está en un USB (podría ser el mismo): cópiala antes al pendrive.
- Sin confirmar con el nombre del destino.

Si se para a medias, lo que había en el destino ya no está entero (y se dice). No se sigue donde se quedó: se empieza de nuevo.

## Pruebas

`python3 tests/prueba_minero_427.py` (QEMU q35, a mano): imagen de un NTFS al USB, restaurarla en el NVMe entero y clonar el NTFS a
otra partición del mismo SATA; los rechazos (sin confirmar, sin sitio, encima del origen, al USB de la imagen); y desde el
anfitrión, el NVMe y la otra partición empiezan por los bytes exactos del NTFS, y el resto del SATA no ha cambiado.

Hace falta `make`.
