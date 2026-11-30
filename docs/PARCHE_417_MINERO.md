# Parche 417 — El Minero (7): recuperar archivos borrados

Al borrar un archivo, NTFS, FAT y exFAT no borran sus datos. Solo marcan la entrada como libre y dan su sitio por libre. Mientras
nada nuevo ocupe ese sitio, el archivo sigue ahí. El Minero lo busca y lo copia al pendrive o a un USB. Sobre el disco solo se lee.

## Cómo se usa

- En la ventana: se abre un disco y se pulsa **Borrados**. Mientras busca se ve el progreso. Después sale la lista con la carpeta
  donde estaba cada archivo, su tamaño y cómo está:
  - **bueno** (verde): su sitio sigue libre.
  - **dudoso** (ámbar): parte de su sitio lo usa ya otro archivo, o el sitio es una suposición.
  - **perdido** (rojo): no queda dónde mirar.

  Para filtrar se escribe sin más (`.jpg`, `Fotos`...). Se elige igual que en el explorador, o con **Elegir los buenos**, y se
  pulsa **Copiar** (Ctrl+C). Después se abre el pendrive o un USB y se pulsa **Pegar aquí**. Cada archivo vuelve a su carpeta de
  antes, dentro del destino, y se comprueba al terminar.
- Con la orden: `minero borrados sda1` busca; cuando termina, `minero borrados sda1` (o `minero borrados sda1 jpg`) los lista.
  `minero recupera sda1 /usb/RESCATE [jpg]` los recupera (los buenos y los dudosos, o solo los que casan con el trozo de nombre).
  `minero estado` y `minero cancelar`.

En el destino queda `INFORME_RECUPERADOS.txt`: lo recuperado, lo dudoso, lo perdido y lo que tenía sectores ilegibles.

## Cómo trabaja

- **NTFS**: se recorre el MFT entero. De cada registro que ya no está en uso salen el nombre (el largo, no el 8.3), la carpeta
  donde estaba, el tamaño, la fecha y los trozos del disco que ocupaba. Si era pequeño, los datos están dentro del propio
  registro. Con `$Bitmap` se mira si algún cluster lo usa ya otro archivo. Las carpetas borradas también cuentan para la ruta.
  Los archivos comprimidos por NTFS salen como perdidos: así no se pueden rescatar.
- **FAT12/16/32**: se recorren las carpetas, también las borradas. Del nombre largo sale el nombre entero. Si no había nombre
  largo, la primera letra del corto se perdió al borrar y sale como `_` (`_arta.txt`). Si lo había, esa letra se averigua con la
  suma de control. Los datos se suponen seguidos desde el primer cluster, porque al borrar se pierde la cadena, y se mira en la
  FAT que esos clusters sigan libres.
- **exFAT**: igual. Si el archivo era de clusters seguidos (lo normal) se sabe exactamente dónde está. Si iba en cadena y la
  cadena sigue en la FAT, también. Si no, sale como dudoso.
- **ext4**: al borrar se pierde dónde estaban los datos, así que con este método no se puede (queda la búsqueda por firmas).

Lo que sale **bueno** tiene exactamente su contenido. Las pruebas lo exigen: un bueno con otros datos sería un engaño.

## Pruebas

- `python3 tests/test_minero_417.py` (en `make test`), con ASan/UBSan, sobre imágenes de verdad:
  - NTFS borrado por ntfs-3g; FAT12, FAT16 y FAT32 borrados por mtools.
  - Si el equipo tiene las herramientas se hacen al momento; si no, se usan las guardadas `tests/rec_*_417.img.gz.b64`
    (`--rehacer` las rehace).
  - Más un exFAT hecho y borrado con el exFAT de SOMA.

  Comprueba que cada borrado aparece donde estaba y con su tamaño, que lo bueno es igual al original y que lo vivo no sale. También
  que recuperar deja cada archivo en su carpeta e igual, que con sectores malos se recupera lo demás, y que lo ocupado por otro
  sale dudoso. Además prueba 40 imágenes estropeadas por sistema de archivos sin que nada casque.
- `python3 tests/prueba_minero_417.py` (a mano, con QEMU): `minero borrados` y `minero recupera` en SOMA con esas imágenes como
  particiones de un SATA. Desde el anfitrión comprueba que lo recuperado es igual a lo borrado y que el disco no ha cambiado.

## Lo que falta

- Buscar por firmas (fotos, PDF, documentos...) en el espacio libre, para lo que ya no tiene entrada (y para ext4).
- La fecha original en los archivos recuperados.
