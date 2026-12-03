#ifndef SOMA_ARC_UTIL_H
#define SOMA_ARC_UTIL_H
/* SOMA_461_FORMATOS: piezas sueltas para xz, zstd y 7z, puras: CRC-64 (xz), XXH64 (zstd), descifrar AES (7z), la clave de 7zAES
 * (SHA-256 repetido), UTF-8 <-> UTF-16LE y los filtros de ejecutables (BCJ x86, ARM, ARM Thumb, PowerPC, SPARC) y Delta. Los
 * filtros y el descifrado solo transforman bytes (no analizan nada): corren en el nucleo. */
#include <stdint.h>
#include "arc_core.h"

uint64_t arc_crc64(uint64_t crc, const void *p, uint32_t n);

struct arc_xxh64 { uint64_t v[4], total; uint8_t mem[32]; uint32_t memn; };
void     arc_xxh64_ini(struct arc_xxh64 *x);
void     arc_xxh64_pon(struct arc_xxh64 *x, const void *p, uint32_t n);
uint64_t arc_xxh64_fin(const struct arc_xxh64 *x);

void arc_aes_descifra(const struct arc_aes *a, const uint8_t in[16], uint8_t out[16]);
/* 7zAES: clave = SHA-256 de 2^ciclos vueltas de (sal || contrasena en UTF-16LE || contador de 8 bytes); ciclos 0x3F = sin hash */
int  arc_7zaes_clave(const char *clave_utf8, const uint8_t *sal, uint32_t nsal, uint32_t ciclos, uint8_t out[32]);
uint32_t arc_utf8_a_utf16le(const char *s, uint8_t *out, uint32_t cap);           /* bytes escritos */
uint32_t arc_utf16le_a_utf8(const uint8_t *s, uint32_t nunid, char *out, uint32_t cap);   /* nunid = unidades de 16 bits */

#define ARC_F_X86   1
#define ARC_F_PPC   2
#define ARC_F_ARM   3
#define ARC_F_ARMT  4
#define ARC_F_SPARC 5
#define ARC_F_DELTA 6
struct arc_filtro { int tipo; uint32_t pos, prev_mask, prev_pos, dist; uint8_t hist[256]; uint8_t dpos; };
void     arc_filtro_ini(struct arc_filtro *f, int tipo, uint32_t inicio, uint32_t dist);
/* descodifica en su sitio; devuelve cuantos bytes quedan listos (los ultimos, hasta 4, pueden esperar a los siguientes) */
uint32_t arc_filtro_aplica(struct arc_filtro *f, uint8_t *b, uint32_t n);
/* SOMA_462_RAR: aplica un filtro de RAR a un bloque entero src[0..len) (len = f->len); fpos = donde empieza el bloque dentro del
 * archivo; v5 = RAR 5 (si no, RAR 3, con sus limites: fuera de ellos el bloque sale tal cual, como en unrar). dst: sitio para la
 * salida de Delta, RGB y audio (len bytes). Devuelve src o dst (donde esta el resultado), o 0 si el filtro no se conoce */
#include "arc_rardec.h"
uint8_t *arc_rarfil(const struct ard_filtro *f, uint8_t *src, uint8_t *dst, uint32_t len, uint64_t fpos, int v5);
/* SOMA_462_RAR: BLAKE2sp (la suma de RAR 5) */
struct arc_b2s { uint32_t h[8], t[2], f[2]; uint8_t buf[64]; uint32_t n; int ultimo; };
struct arc_b2sp { struct arc_b2s s[8], r; uint8_t buf[512]; uint32_t n; };
void arc_b2sp_ini(struct arc_b2sp *b);
void arc_b2sp_pon(struct arc_b2sp *b, const void *p, uint32_t n);
void arc_b2sp_fin(struct arc_b2sp *b, uint8_t out[32]);
/* SOMA_462_RAR: las claves de RAR 5 (AES-256, la de las sumas y los 8 bytes de comprobacion) y de RAR 3 (AES-128 y su IV) */
int arc_rar5_clave(const char *clave, const uint8_t sal[16], uint32_t lg2, uint8_t key[32], uint8_t hashkey[32], uint8_t check[8]);
int arc_rar3_clave(const char *clave, const uint8_t *sal, uint8_t key[16], uint8_t iv[16]);
#endif
