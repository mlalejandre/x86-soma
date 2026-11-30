# Parche 424 — El Minero (12): más tipos al buscar por firmas

La búsqueda por firmas (parche 418) encontraba fotos JPEG, PNG, GIF y BMP, PDF, lo que va en ZIP (docx, xlsx, odt...) y vídeos MP4
y MOV. Ahora también:

| Tipo | Hasta dónde se mide |
|---|---|
| WAV, AVI, WebP (RIFF) | el tamaño de la cabecera, y sus trozos tienen que llegar justo al final; los AVI de más de 1 GiB, con sus RIFF AVIX |
| TIFF y los RAW que son TIFF: CR2 (Canon), NEF (Nikon), ARW (Sony), DNG | lo más lejos que llega cualquiera de sus partes: tiras, teselas, miniatura, valores largos y los IFD de dentro (Exif, GPS, SubIFD) |
| DOC, XLS, PPT y correos MSG de Outlook (OLE2) | el último sector que su FAT da por usado; el tipo, por los nombres de su directorio |
| SQLite (bases de datos de móviles, navegadores...) | tamaño de página por número de páginas |
| 7z | su cabecera de inicio, comprobada con su CRC, y la cabecera del final, también con CRC |
| MP3 | la etiqueta ID3v2 y las tramas MPEG seguidas, más la etiqueta ID3v1 si la hay |
| Ogg (Vorbis) y Opus | sus páginas, cada una con su CRC, hasta la última |
| MKV y WebM | la cabecera EBML y el segmento; si el segmento no dice su tamaño, sus elementos de primer nivel (y sale DUDOSO) |
| PSD (Photoshop) | sus secciones y la imagen (sin comprimir o RLE) |

Los grupos crecen: **fotos** incluye TIFF, RAW, PSD y WebP; **documentos**, DOC/XLS/PPT, SQLite y 7z; **videos**, AVI, MKV y WebM; y
hay uno nuevo, **musica** (o audio): MP3, WAV y Ogg. En la ventana, Borrados > Por firmas busca todos.

## Pruebas

`python3 tests/test_minero_424.py` (en `make test`, con ASan/UBSan): en 48 MiB de basura, 19 archivos de los tipos nuevos hechos
allí mismo (sin bibliotecas de fuera), cada uno en un sector cualquiera, tienen que salir con su nombre, su tamaño exacto, BUENOS e
iguales; un MKV sin tamaño sale DUDOSO; los grupos eligen bien; y 30 discos de basura con firmas falsas no lo tumban. Además se
comprobó a mano con TIFF (LZW y deflate) y WebP (con y sin pérdida) hechos con PIL y un .doc de LibreOffice.

Hace falta `make`.
