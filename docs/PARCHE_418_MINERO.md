# Parche 418 — El Minero (8): buscar archivos por su firma

Cuando ya no queda la entrada del archivo, sus datos pueden seguir en el disco. Pasa si se borró hace tiempo y su entrada se
reutilizó, si se formateó el disco, si es ext4 o si la tabla de particiones está rota. Entonces se busca como PhotoRec: sector
a sector, por cómo empieza cada tipo de archivo, y desde ahí se sigue su estructura hasta el final exacto.

| Tipo | Hasta dónde llega |
|---|---|
| JPEG | segmento a segmento hasta el fin (una miniatura de dentro no la corta) |
| PNG | trozo a trozo hasta IEND, con el CRC de cada trozo |
| GIF | bloque a bloque hasta el final |
| BMP | el tamaño que dice su cabecera (que tiene que cuadrar) |
| PDF | hasta el último `%%EOF` (los PDF con cambios guardados tienen varios) |
| ZIP, DOCX, XLSX, PPTX, ODT, ODS, ODP, EPUB | hasta el final del directorio central, que tiene que cuadrar con dónde está; qué es se sabe por lo que hay dentro |
| MP4, MOV, M4A, 3GP | caja a caja (ftyp, moov, mdat...) |

Se supone que cada archivo está seguido, que es lo normal en fotos y documentos. Lo que no termina bien sale **dudoso**; lo que
sí, **bueno**. Una vez encontrado un archivo, lo de dentro de él (las fotos de un DOCX, la miniatura de un JPEG) no se cuenta
otra vez.

## Cómo se usa

- En la ventana: un disco > **Borrados** > **Por firmas**. La lista y la forma de recuperar son las mismas que en los borrados
  (filtrar escribiendo, elegir, Copiar, abrir un destino, Pegar aquí). Los nombres son el tipo y el sector donde empieza:
  `/jpg/f0012345.jpg`.
- Con la orden: `minero firmas sda2` (un volumen) o `minero firmas sda` (el disco entero, aunque no tenga particiones).
  Se puede pedir solo algunos tipos: `minero firmas sda jpg,pdf`, o `fotos`, `documentos`, `videos`. Cuando termina,
  `minero firmas sda` los lista y `minero recupera sda /usb/RESCATE [jpg]` los recupera.

Se lee el disco entero: en uno grande tarda lo que tarda leerlo (se ve el porcentaje y se puede cancelar). El disco del sistema y
el pendrive de SOMA no se dejan. Sobre el disco solo se lee.

## Pruebas

- `python3 tests/test_minero_418.py` (en `make test`), con ASan/UBSan. Los archivos de cada tipo se hacen ahí mismo, sin nada
  de fuera, y se ponen en sectores cualquiera de 48 MiB de basura. Comprueba:
  - Todos salen donde empiezan, enteros, buenos e iguales.
  - Una foto partida en dos no sale entera.
  - El filtro de tipos funciona.
  - Al recuperar quedan iguales.
  - Si el equipo tiene mkfs.vfat y mtools, en un FAT32 formateado otra vez encima salen todos.
  - 30 discos de basura con firmas falsas y archivos cortados no hacen casque.
- `python3 tests/prueba_minero_418.py` (a mano, con QEMU): `minero firmas sda` y `minero recupera` en SOMA sobre un disco sin
  particiones. Desde el anfitrión comprueba que todo se recupera igual y que el disco no cambia.

## Lo que falta

- Buscar solo en el espacio libre (ahora salen también los archivos que siguen vivos).
- Más tipos (MP3, RAW de cámaras, SQLite...) y archivos troceados.
