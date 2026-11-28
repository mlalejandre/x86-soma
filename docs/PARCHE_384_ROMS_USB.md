# Parche 384: los juegos del pendrive salen en Consolas

## Qué fallaba

La lista **En tus carpetas** de Consolas (`lib_busca` en `src/apps/md_app.c`) recorría las carpetas con BIGFS, el sistema de
archivos del disco interno. Los pendrives (`/usb/<etiqueta>`, FAT32 o exFAT) y **Mi unidad** cuando está en su partición exFAT
no son BIGFS, así que sus ROM no aparecían. Abrirlas sí funcionaba (desde Archivos con doble clic, o escribiendo la ruta),
porque la carga va por el VFS, que conoce todas las unidades.

## Qué cambia

- Las carpetas de Mi unidad en exFAT se listan con `unid_listar`, las de un pendrive FAT con `medios_fat_listar` y `/usb` se
  abre en cada medio montado. La cabecera (para distinguir un `.md` de Mega Drive de un Markdown) se lee con `vfs_read_at`.
- En un pendrive se busca desde su raíz y hasta dos carpetas por debajo: valen `/usb/PENDRIVE/juego.nes`,
  `/usb/PENDRIVE/roms/juego.sfc` y `/usb/PENDRIVE/roms/snes/juego.sfc`.
- La lista se vuelve a hacer sola al enchufar o quitar un pendrive (`medios_version`).
- Una ROM que se alcanza por dos caminos (`/usuario` y `/usuario/roms`) sale una sola vez.

## Probado

En QEMU, con un pendrive USB FAT32 (`PENDRIVE`) con `roms/snes/prueba.sfc` y `prueba.nes`: `megadrive juegos` lista los dos.
Compila sin avisos en x86_64, aarch64 y Raspberry Pi 5; `pruebas_rapidas` sin fallos.
