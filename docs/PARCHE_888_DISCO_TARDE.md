# Parche 888 — El portátil ya no olvida la configuración al arrancar (un archivo pedido antes de tener el disco)

<!-- SOMA_888_DISCO_TARDE -->

## Qué pasaba

El autor grabó la última tanda en el pendrive del ThinkPad T480s. El grabador solo actualizó SISTEMA y dejó DATOS como estaba.
Aun así, SOMA arrancó como nuevo: pedía la configuración y no tenía la lista de ROM. Con cada arranque, otra vez lo mismo.

El registro del arranque lo explica:

```
USB: teclado/raton HID activos ...
VFS: Formateando SOMAFS02 (256 archivos; los grandes van a BIGFS)...
USB: almacenamiento 21C4:0809: en uso como disco
DISCO USB: disco del sistema en la particion 2 del pendrive ...
```

El VFS se inició **antes** de que apareciera el pendrive, mientras la etapa del disco aún esperaba al USB. Esa espera cede la CPU
desde el 868, así que otro hilo pidió un archivo y eso puso en marcha el VFS (`vfs_init`). Como aún no había disco, el VFS se
preparó con los archivos de fábrica. Después llegó el pendrive, pero el VFS ya estaba iniciado y no lo leyó:
- la sesión entera usó los archivos de fábrica, y por eso salía el asistente de primeros pasos;
- al guardar, esos archivos se escribieron en las ranuras de DATOS y pisaron las de verdad. Por eso `tools/datos.py listar`
  mostraba archivos repetidos.

Que pase o no depende de cuánto tarda el USB y de qué hilos se ejecutan mientras tanto. En QEMU el disco aparece antes y no
pasaba.

## El arreglo

- **El arranque avisa al VFS** antes de buscar el disco (`vfs_espera_disco`, al empezar la etapa) y después (`vfs_disco_listo`,
  al acabarla).
- **Si alguien pide un archivo entre medias y no hay disco,** el VFS se inicia como **provisional**, con los archivos de fábrica
  en memoria. El registro dice qué hilo lo pidió: «un archivo se pidio antes de montar el disco (hilo …)».
- **Un VFS provisional nunca escribe en el disco,** aunque el pendrive aparezca a mitad.
- **Al acabar la etapa del disco,** los archivos provisionales se tiran y se carga el disco de verdad, con el cerrojo del VFS
  tomado para que nadie lo vea a medias. Si el disco no tiene SOMAFS02, se formatea como siempre.

Sin ese hilo que llega antes de tiempo, todo sigue igual que antes.

## Comprobado

- `test_fs disco-tarde` (nuevo, en `make test`), con el disco de `persist-write`:
  - un archivo pedido sin disco da los de fábrica;
  - lo escrito entonces no llega al disco, ni siquiera cuando el disco ya ha aparecido: 0 escrituras;
  - al acabar la etapa se leen los archivos de verdad (el pequeño y el de 200 000 bytes en BIGFS);
  - desde ahí, se guarda.
- Sin el arreglo, el VFS escribe 38 sectores en el disco y fallan 2 de las 14 comprobaciones.
- En QEMU con un pendrive de SOMA, un arranque normal sigue leyendo DATOS (`/etc/hostname` cambiado desde fuera se conserva).

## Si ya te pasó

Los archivos de antes siguen en DATOS, salvo los que se pisaron en las ranuras de los de fábrica. Ahí estaban, por ejemplo,
`/etc/hostname` y `/etc/mem_user.txt`. Haz una copia antes de nada:

    sudo python3 tools/datos.py /dev/rdiskN exportar ~/copia_soma --con-secretos

Con este parche, el siguiente arranque lee DATOS. Si un nombre está repetido, se usa la primera ranura.
