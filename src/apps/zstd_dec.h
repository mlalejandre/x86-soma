#ifndef SOMA_ZSTD_DEC_H
#define SOMA_ZSTD_DEC_H
/* SOMA_438_WIKIPEDIA: descompresor Zstandard (ver zstd_dec.c). Devuelve los bytes escritos en out o un error negativo. */
#include <stdint.h>
#define ZSTD_E_DATOS (-1)      /* datos rotos o no son zstd */
#define ZSTD_E_SITIO (-2)      /* no cabe en out */
#define ZSTD_E_DICC  (-3)      /* usa un diccionario (no se admite) */
int64_t zstd_descomprime(const uint8_t *in, uint32_t n, uint8_t *out, uint32_t cap);
#endif
