#ifndef SOMA_MINERO_FIRMAS_H
#define SOMA_MINERO_FIRMAS_H
/* SOMA_418_MINERO: buscar archivos por su firma (como PhotoRec), sin dependencias del nucleo (prueba: tests/test_minero_418.py).
 *
 * Cuando ya no queda la entrada del archivo (se borro hace tiempo, se formateo el disco, es ext4, la tabla esta rota), sus datos
 * pueden seguir en el disco. Se recorre sector a sector buscando como empiezan los tipos conocidos y, desde ahi, se sigue su
 * estructura hasta el final exacto:
 *   JPEG (segmentos hasta FFD9), PNG (trozos hasta IEND, con su CRC), GIF (bloques hasta 3B), BMP (su tamano), PDF (hasta el
 *   ultimo %%EOF), ZIP y lo que va en ZIP (docx, xlsx, pptx, odt, ods, odp, epub: hasta el final del directorio central, que tiene
 *   que cuadrar), MP4 y MOV (cajas de primer nivel: ftyp, moov, mdat...).
 * Se supone que cada archivo esta seguido (lo normal en fotos y documentos); lo que no termina bien sale DUDOSO.
 * Lo encontrado va a una struct mr_lista (minero_rec.h), asi que se ve y se recupera igual que los borrados: "/jpg/f0001234.jpg"
 * (el numero es el sector donde empieza). Sobre el disco solo se lee. */
#include <stdint.h>
#include "minero_rec.h"

enum { MF_JPG = 1u << 0, MF_PNG = 1u << 1, MF_GIF = 1u << 2, MF_BMP = 1u << 3, MF_PDF = 1u << 4, MF_ZIP = 1u << 5, MF_MP4 = 1u << 6 };
#define MF_TODOS 0x7Fu
/* SOMA_424_MINERO: mas tipos (WAV, AVI, WebP; TIFF y RAW; DOC, XLS, PPT, MSG; SQLite; 7z; MP3; Ogg; MKV y WebM; PSD) */
enum { MF_RIFF = 1u << 7, MF_TIFF = 1u << 8, MF_OLE = 1u << 9, MF_SQLITE = 1u << 10, MF_7Z = 1u << 11, MF_MP3 = 1u << 12, MF_OGG = 1u << 13,
       MF_MKV = 1u << 14, MF_PSD = 1u << 15 };
#undef MF_TODOS
#define MF_TODOS 0xFFFFu
uint32_t mf_tipos(const char *s);                 /* "jpg,pdf" -> MF_JPG | MF_PDF; "" -> MF_TODOS; 0 si no conoce alguno */
/* busca en todo io (o desde el sector desde); n encontrados o MN_E_*. l: con alloc y free puestos (y cancelar, si se quiere) */
int  mf_busca(const struct mn_io *io, struct mr_lista *l, uint32_t tipos);
/* el tamano de un archivo que empieza en off (bytes) del disco (pura, para la prueba): 0 si no es de ese tipo; ext y bien salen */
uint64_t mf_mide(const struct mn_io *io, uint64_t off, uint32_t tipos, char *ext, int *bien);
/* SOMA_425_MINERO: igual, pero solo en los tramos que va dando sig (0 y el tramo; 1 al acabar; <0 error) */
int  mf_busca_libre(const struct mn_io *io, struct mr_lista *l, uint32_t tipos, int (*sig)(void *c, uint64_t sec, uint64_t *ini, uint64_t *n), void *c);
#endif
