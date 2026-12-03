/* SOMA_453_SRCFS_LZMA: descompresor LZMA (ver lzma_dec.h). Sigue la especificacion de referencia de Igor Pavlov (LzmaSpec):
 * decodificador de rango, literales (con el byte de la coincidencia tras una), longitudes, distancias por ranuras y las cuatro
 * ultimas distancias repetidas. La salida entera hace de diccionario, asi que no hace falta ventana circular. */
#include "lzma_dec.h"

#define PROB_INI 1024u                                          /* kBitModelTotal / 2 */
#define N_ESTADOS 12
#define POS_MAX 16                                              /* 1 << kNumPosBitsMax */

struct rc { const uint8_t *p; uint32_t n, i, rango, cod; int falta; };
static uint8_t rc_byte(struct rc *r) { if (r->i >= r->n) { r->falta = 1; return 0; } return r->p[r->i++]; }
static int rc_ini(struct rc *r)
{
    r->rango = 0xFFFFFFFFu; r->cod = 0; r->falta = 0;
    if (rc_byte(r) != 0) return -1;                             /* el primer byte siempre es 0 */
    for (int k = 0; k < 4; k++) r->cod = (r->cod << 8) | rc_byte(r);
    if (r->falta || r->cod == r->rango) return -1;
    return 0;
}
static inline void rc_norm(struct rc *r) { if (r->rango < (1u << 24)) { r->rango <<= 8; r->cod = (r->cod << 8) | rc_byte(r); } }
static inline unsigned rc_bit(struct rc *r, uint16_t *p)
{
    uint32_t v = *p, cota = (r->rango >> 11) * v; unsigned b;
    if (r->cod < cota) { v += (2048u - v) >> 5; r->rango = cota; b = 0; }
    else { v -= v >> 5; r->cod -= cota; r->rango -= cota; b = 1; }
    *p = (uint16_t)v; rc_norm(r);
    return b;
}
static uint32_t rc_directos(struct rc *r, int nb)
{
    uint32_t res = 0;
    while (nb--) {
        r->rango >>= 1; r->cod -= r->rango;
        uint32_t t = 0u - (r->cod >> 31);
        r->cod += r->rango & t;
        if (r->cod == r->rango) r->falta = 1;                   /* imposible con datos buenos */
        rc_norm(r);
        res = (res << 1) + (t + 1u);
    }
    return res;
}
static uint32_t arbol(struct rc *r, uint16_t *p, int nb) { uint32_t m = 1; for (int i = 0; i < nb; i++) m = (m << 1) + rc_bit(r, &p[m]); return m - (1u << nb); }
static uint32_t arbol_inv(struct rc *r, uint16_t *p, int nb) { uint32_t m = 1, s = 0; for (int i = 0; i < nb; i++) { unsigned b = rc_bit(r, &p[m]); m = (m << 1) + b; s |= (uint32_t)b << i; } return s; }

struct lon { uint16_t eleccion, eleccion2, baja[POS_MAX][8], media[POS_MAX][8], alta[256]; };
static uint32_t lon_dec(struct rc *r, struct lon *l, uint32_t ps)
{
    if (!rc_bit(r, &l->eleccion)) return arbol(r, l->baja[ps], 3);
    if (!rc_bit(r, &l->eleccion2)) return 8 + arbol(r, l->media[ps], 3);
    return 16 + arbol(r, l->alta, 8);
}
struct modelo {
    uint16_t es_coinc[N_ESTADOS][POS_MAX], es_rep[N_ESTADOS], es_rep_g0[N_ESTADOS], es_rep_g1[N_ESTADOS], es_rep_g2[N_ESTADOS], es_rep0_larga[N_ESTADOS][POS_MAX];
    uint16_t ranura[4][64], pos[1 + 114], alin[16];
    struct lon lon, lon_rep;
    uint16_t lit[1];                                            /* 0x300 << (lc + lp) */
};

int64_t lzma_descomprime(const uint8_t *in, uint32_t n, uint32_t props, uint8_t *out, uint32_t tam, void *trabajo, uint32_t trabajo_tam)
{
    if (!in || (!out && tam) || !trabajo || props >= 9u * 5u * 5u) return -1;
    uint32_t lc = props % 9, lp = (props / 9) % 5, pb = props / 45;
    if (lc + lp > LZMA_LCLP_MAX || pb > 4) return -1;
    uint32_t nlit = 0x300u << (lc + lp);
    if ((uint64_t)sizeof(struct modelo) + (uint64_t)nlit * 2u > trabajo_tam) return -1;
    struct modelo *M = (struct modelo *)trabajo;
    uint16_t *todo = (uint16_t *)M; uint32_t nprob = (uint32_t)(sizeof(struct modelo) / 2u) - 1u + nlit;
    for (uint32_t i = 0; i < nprob; i++) todo[i] = PROB_INI;
    struct rc R; R.p = in; R.n = n; R.i = 0;
    if (rc_ini(&R)) return -2;
    uint32_t o = 0, estado = 0, rep0 = 0, rep1 = 0, rep2 = 0, rep3 = 0;
    uint32_t mpb = (1u << pb) - 1u, mlp = (1u << lp) - 1u;
    while (o < tam) {
        if (R.falta) return -3;
        uint32_t ps = o & mpb;
        if (!rc_bit(&R, &M->es_coinc[estado][ps])) {            /* literal */
            uint32_t prev = o ? out[o - 1] : 0;
            uint16_t *p = &M->lit[0x300u * (((o & mlp) << lc) + (prev >> (8 - lc)))];
            uint32_t s = 1;
            if (estado >= 7) {                                  /* tras una coincidencia: se guia por el byte que habria seguido */
                if (rep0 >= o) return -2;
                uint32_t mb = out[o - rep0 - 1];
                do {
                    uint32_t bm = (mb >> 7) & 1; mb <<= 1;
                    uint32_t b = rc_bit(&R, &p[((1 + bm) << 8) + s]);
                    s = (s << 1) | b;
                    if (bm != b) break;
                } while (s < 0x100);
            }
            while (s < 0x100) s = (s << 1) | rc_bit(&R, &p[s]);
            out[o++] = (uint8_t)(s - 0x100);
            estado = estado < 4 ? 0 : estado < 10 ? estado - 3 : estado - 6;
            continue;
        }
        uint32_t len;
        if (rc_bit(&R, &M->es_rep[estado])) {                   /* una de las 4 distancias anteriores */
            if (o == 0) return -2;
            if (!rc_bit(&R, &M->es_rep_g0[estado])) {
                if (!rc_bit(&R, &M->es_rep0_larga[estado][ps])) {   /* un solo byte */
                    if (rep0 >= o) return -2;
                    estado = estado < 7 ? 9 : 11;
                    out[o] = out[o - rep0 - 1]; o++;
                    continue;
                }
            } else {
                uint32_t d;
                if (!rc_bit(&R, &M->es_rep_g1[estado])) d = rep1;
                else { if (!rc_bit(&R, &M->es_rep_g2[estado])) d = rep2; else { d = rep3; rep3 = rep2; } rep2 = rep1; }
                rep1 = rep0; rep0 = d;
            }
            len = lon_dec(&R, &M->lon_rep, ps);
            estado = estado < 7 ? 8 : 11;
        } else {                                                /* coincidencia nueva */
            rep3 = rep2; rep2 = rep1; rep1 = rep0;
            len = lon_dec(&R, &M->lon, ps);
            estado = estado < 7 ? 7 : 10;
            uint32_t le = len < 3 ? len : 3, ranura = arbol(&R, M->ranura[le], 6);
            if (ranura < 4) rep0 = ranura;
            else {
                uint32_t nd = (ranura >> 1) - 1, d = (2u | (ranura & 1)) << nd;
                if (ranura < 14) d += arbol_inv(&R, &M->pos[d - ranura], (int)nd);
                else { d += rc_directos(&R, (int)nd - 4) << 4; d += arbol_inv(&R, M->alin, 4); }
                rep0 = d;
            }
            if (rep0 == 0xFFFFFFFFu) return R.falta ? -3 : -2;  /* marca de fin antes de tiempo */
        }
        len += 2;
        if (rep0 >= o) return -2;                               /* mas atras del principio */
        if (len > tam - o) return -2;                           /* se pasaria del tamano */
        const uint8_t *src = out + o - rep0 - 1;
        for (uint32_t k = 0; k < len; k++) out[o + k] = src[k];   /* puede solaparse: byte a byte */
        o += len;
    }
    if (R.falta) return -3;
    return (int64_t)tam;
}
