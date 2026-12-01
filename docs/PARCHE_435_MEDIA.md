# Parche 435 · SOMA Media abre los vídeos de tu carpeta Vídeos

**Hace falta `make`.** Requiere el 363.

## El fallo

* SOMA Media solo buscaba en el almacén BIGFS (la partición DATOS). Lo que copias al pendrive desde el ordenador va a la
  partición USUARIO (`/usuario/Vídeos`, `/usuario/Descargas`...), así que la Biblioteca salía vacía o solo con lo de BIGFS.
* Un doble clic en un `.avi` de Archivos fuera de BIGFS decía «El reproductor solo abre audio/video del almacén BIGFS».

## Ahora (`src/apps/media.c`, `src/apps/fm.c`)

* **La Biblioteca** junta, en este orden: `/usuario/Vídeos`, `/usuario/Audio` y `/usuario/Descargas` (con subcarpetas, hasta
  3 niveles) y después el almacén BIGFS. Caben 160 archivos (antes 24). Debajo de cada nombre sale su carpeta («Vídeos/viaje»,
  «Descargas», «Almacén BIGFS»).
* Salen **todos los archivos de vídeo y de audio**. Los que SOMA reproduce (AVI con vídeo MJPEG y audio PCM, y WAV) igual que
  antes. Los demás (MP4, MKV, MOV, WEBM, MPG, MP3, OGG, FLAC, M4A, AAC, OPUS) aparecen con su formato en rojo y, al pulsarlos,
  dicen «MP4: formato no compatible (solo AVI MJPEG y WAV)» en vez de no aparecer.
* **El reproductor lee de tres sitios**: BIGFS, `/usuario` (exFAT, por bloques, sin cargar el archivo entero) y los archivos del
  sistema (RamFS, hasta 96 MiB, en memoria).
* **Archivos**: doble clic en un `.avi` o `.wav` de cualquier carpeta lo abre en SOMA Media; otro formato de vídeo o audio avisa
  de que no se puede reproducir.
* Si se abre un archivo que está en la Biblioteca, queda seleccionado en la lista.
* `media list` enseña también las carpetas; `media play /usuario/Vídeos/clase.avi` funciona.

## Prueba

En QEMU con un pendrive USB de cuatro particiones hecho con `tools/soma_disco.py` (`Vídeos/clase de física.avi`,
`Vídeos/viaje/playa.mp4` y `Descargas/otro.avi`):

* `media list` da los tres, con el MP4 como «no compatible»;
* la Biblioteca los enseña con su carpeta y el formato; el AVI de Vídeos se reproduce (320x240, sin fotogramas saltados) y el MP4
  avisa de que no es compatible;
* un AVI descargado al sistema (`/tmp/prueba.avi`) también se reproduce: 250 fotogramas, ninguno saltado.

`make ci` y `make ARCH=x86_64 WERROR=1` pasan.
