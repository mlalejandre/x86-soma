/* SOMA_1256_ADELANTO: los sectores que los programas van a pedir enseguida. SOMA PC y SOMA MAC piden cada lectura a su ventana y esperan la respuesta: pidiendolos de
 * uno en uno, casi todo era esperar. Cuando una lectura sigue a la anterior del mismo disco, se traen 64 sectores de una vez y los siguientes ya estan aqui.
 * Una lectura suelta pide lo justo. Escribir encima, o cambiar el disco, olvida lo que hubiera. Puro. */
#ifndef SOMA_MAQ_ADELANTO_H
#define SOMA_MAQ_ADELANTO_H
#include <stdint.h>
#define ADE_N 64u
#define ADE_U 6u
struct adelanto { uint32_t hay, u, lba, sect[ADE_U], sigue[ADE_U]; uint8_t b[ADE_N * 512u]; uint32_t dados, pedidos; };      /* hay: cuantos sectores, desde lba; sigue: por donde acabo la ultima lectura */
static inline void ade_disco(struct adelanto *a, uint32_t u, uint32_t sect) { if (u < ADE_U) { a->sect[u] = sect; a->sigue[u] = ~0u; } if (a->u == u) a->hay = 0; }
static inline int ade_da(struct adelanto *a, uint32_t u, uint32_t lba, uint32_t n, uint8_t *b)       /* 1 si ya estaban */
{
    if (!a->hay || a->u != u || lba < a->lba || n > a->hay || lba - a->lba > a->hay - n) return 0;
    __builtin_memcpy(b, a->b + (lba - a->lba) * 512u, n * 512u); a->sigue[u] = lba + n; a->dados++; return 1;
}
static inline uint32_t ade_pide(struct adelanto *a, uint32_t u, uint32_t lba, uint32_t n)             /* cuantos conviene pedir */
{
    a->pedidos++; if (u >= ADE_U || n >= ADE_N || a->sigue[u] != lba || lba >= a->sect[u]) return n;
    uint32_t q = a->sect[u] - lba; if (q > ADE_N) q = ADE_N;
    return q > n ? q : n;
}
static inline void ade_llega(struct adelanto *a, uint32_t u, uint32_t lba, uint32_t n, uint32_t total, const uint8_t *b)      /* n, los pedidos por el programa; total, los que han venido */
{
    if (u < ADE_U) a->sigue[u] = lba + n;
    if (total > n && total <= ADE_N) { a->u = u; a->lba = lba; a->hay = total; __builtin_memcpy(a->b, b, total * 512u); }
}
static inline void ade_escribe(struct adelanto *a, uint32_t u, uint32_t lba, uint32_t n) { if (a->hay && a->u == u && lba < a->lba + a->hay && a->lba < lba + n) a->hay = 0; }
#endif
