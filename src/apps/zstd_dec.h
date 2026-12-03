#ifndef SOMA_ZSTD_DEC_H
#define SOMA_ZSTD_DEC_H
/* SOMA_438_WIKIPEDIA: descompresor Zstandard (ver zstd_dec.c). Devuelve los bytes escritos en out o un error negativo. */
#include <stdint.h>
#define ZSTD_E_DATOS (-1)      /* datos rotos o no son zstd */
#define ZSTD_E_SITIO (-2)      /* no cabe en out */
#define ZSTD_E_DICC  (-3)      /* usa un diccionario (no se admite) */
int64_t zstd_descomprime(const uint8_t *in, uint32_t n, uint8_t *out, uint32_t cap);

/* SOMA_461_FORMATOS: por bloques, para el Compresor (archivos .zst grandes): el estado entre llamadas (tablas, offsets repetidos,
 * si ya llego el ultimo bloque) es plano y viaja al servicio aislado; la historia (la ventana) va delante en buf, como en
 * arc_lzma.h. in empieza en una cabecera de bloque (la cabecera de la trama la lee quien llama). Solo descomprime bloques enteros:
 * hay que dar al menos ZSTD_MIN_IN bytes de entrada (salvo al final) y sitio para 128 KiB. Devuelve 1 tras el ultimo bloque, 0 si
 * hace falta mas entrada o sitio, <0 error. El estado que llega se sanea. */
#define ZSTD_EST_MAGIC 0x5453455Au
#define ZSTD_EST_DATOS 12000u
#define ZSTD_TRABAJO   (150u * 1024u)
#define ZSTD_MIN_IN    ((128u << 10) + 3u)
struct zstd_est { uint32_t magic, fin; uint8_t d[ZSTD_EST_DATOS]; };
void zstd_est_ini(struct zstd_est *e);
int  zstd_bloques(struct zstd_est *e, uint8_t *buf, uint32_t hist, uint32_t cap, const uint8_t *in, uint32_t n, uint32_t *usados, uint32_t *hechos,
                  void *trabajo, uint32_t trabajo_tam);
#endif
