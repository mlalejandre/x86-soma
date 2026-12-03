/* SOMA_461_FORMATOS: bzip2 (ver arc_bz2.h). Sigue el formato de Julian Seward: bloques con su firma, mapa de simbolos, tablas de
 * Huffman por grupos de 50, MTF + RLE2, BWT inversa y RLE1. Los bloques "aleatorizados" (bzip2 0.9.0, de 1998) no se admiten. */
#include "arc_bz2.h"

#define F_CAB  0u      /* falta la cabecera del flujo (BZh1-9) */
#define F_BLQ  1u      /* bloques */
#define F_ENTRE 2u     /* acabado un flujo: otro, o el final */
#define F_FIN  3u
#define MAXLEN 20
#define FALTA (-100)

static uint32_t crc_t[256];
static volatile int crc_ok;
static void crc_ini(void)
{
    if (crc_ok) return;
    for (uint32_t i = 0; i < 256; i++) { uint32_t c = i << 24; for (int k = 0; k < 8; k++) c = (c & 0x80000000u) ? (c << 1) ^ 0x04C11DB7u : c << 1; crc_t[i] = c; }
    crc_ok = 1;
}
uint32_t abz_crc(uint32_t crc, const uint8_t *p, uint32_t n)
{
    crc_ini();
    while (n--) crc = (crc << 8) ^ crc_t[((crc >> 24) ^ *p++) & 0xFFu];
    return crc;
}

struct br { const uint8_t *p; uint32_t n; uint64_t pos; int falta; };
static inline uint32_t gb(struct br *b, int k)
{
    uint32_t v = 0;
    while (k--) {
        uint64_t q = b->pos++;
        if ((q >> 3) >= b->n) { b->falta = 1; return 0; }
        v = (v << 1) | ((uint32_t)(b->p[q >> 3] >> (7 - (q & 7))) & 1u);
    }
    return v;
}

void abz_ini(struct abz_est *e)
{
    uint8_t *z = (uint8_t *)e; for (uint32_t i = 0; i < sizeof *e; i++) z[i] = 0;
    e->magic = ABZ_MAGIC; e->fase = F_CAB;
}

struct tab { int32_t limit[MAXLEN + 2], base[MAXLEN + 2], perm[258]; int minl, maxl; };
static void tabla(struct tab *t, const uint8_t *len, int alpha)
{
    int minl = 32, maxl = 0;
    for (int i = 0; i < alpha; i++) { if (len[i] > maxl) maxl = len[i]; if (len[i] < minl) minl = len[i]; }
    int pp = 0;
    for (int i = minl; i <= maxl; i++) for (int j = 0; j < alpha; j++) if (len[j] == i) t->perm[pp++] = j;
    for (int i = 0; i < MAXLEN + 2; i++) { t->base[i] = 0; t->limit[i] = 0; }
    for (int i = 0; i < alpha; i++) t->base[len[i] + 1]++;
    for (int i = 1; i < MAXLEN + 2; i++) t->base[i] += t->base[i - 1];
    int vec = 0;
    for (int i = minl; i <= maxl; i++) { vec += t->base[i + 1] - t->base[i]; t->limit[i] = vec - 1; vec <<= 1; }
    for (int i = minl + 1; i <= maxl; i++) t->base[i] = ((t->limit[i - 1] + 1) << 1) - t->base[i];
    t->minl = minl; t->maxl = maxl;
}
static int simbolo(struct br *b, const struct tab *t, int alpha)
{
    int zn = t->minl;
    int32_t zv = (int32_t)gb(b, zn);
    for (;;) {
        if (b->falta) return FALTA;
        if (zn > t->maxl) return ABZ_E_DATOS;
        if (zv <= t->limit[zn]) break;
        zn++; zv = (zv << 1) | (int32_t)gb(b, 1);
    }
    int32_t k = zv - t->base[zn];
    if (k < 0 || k >= alpha) return ABZ_E_DATOS;
    return t->perm[k];
}

/* un bloque desde b->pos (ya leida su firma). Escribe la salida en out si cabe. 0 bien, FALTA, o error */
struct trabajo { uint32_t tt[900000]; uint8_t bwt[900000]; uint8_t sel[32768]; };
static int bloque(struct abz_est *e, struct br *b, uint8_t *out, uint32_t cap, uint32_t *hechos, struct trabajo *W)
{
    struct tab T[6];
    uint8_t len[6][258];
    uint32_t crc = gb(b, 32);
    if (gb(b, 1)) return b->falta ? FALTA : ABZ_E_DATOS;               /* aleatorizado */
    uint32_t orig = gb(b, 24);
    uint32_t u16 = gb(b, 16);
    uint8_t inuse[256]; int nin = 0; uint8_t s2u[256];
    for (int i = 0; i < 256; i++) inuse[i] = 0;
    for (int i = 0; i < 16; i++) if (u16 & (0x8000u >> i)) { uint32_t v = gb(b, 16); for (int j = 0; j < 16; j++) if (v & (0x8000u >> j)) inuse[i * 16 + j] = 1; }
    if (b->falta) return FALTA;
    for (int i = 0; i < 256; i++) if (inuse[i]) s2u[nin++] = (uint8_t)i;
    if (!nin) return ABZ_E_DATOS;
    int alpha = nin + 2;
    int ng = (int)gb(b, 3), nsel = (int)gb(b, 15);
    if (b->falta) return FALTA;
    if (ng < 2 || ng > 6 || nsel < 1) return ABZ_E_DATOS;
    uint8_t mtf[6];
    for (int i = 0; i < ng; i++) mtf[i] = (uint8_t)i;
    for (int i = 0; i < nsel; i++) {
        int j = 0;
        while (gb(b, 1)) { if (b->falta) return FALTA; if (++j >= ng) return ABZ_E_DATOS; }
        if (b->falta) return FALTA;
        uint8_t v = mtf[j]; for (; j > 0; j--) mtf[j] = mtf[j - 1]; mtf[0] = v;
        W->sel[i] = v;
    }
    for (int t = 0; t < ng; t++) {
        int c = (int)gb(b, 5);
        for (int i = 0; i < alpha; i++) {
            for (;;) {
                if (c < 1 || c > MAXLEN) return b->falta ? FALTA : ABZ_E_DATOS;
                if (!gb(b, 1)) break;
                c += gb(b, 1) ? -1 : 1;
                if (b->falta) return FALTA;
            }
            len[t][i] = (uint8_t)c;
        }
        if (b->falta) return FALTA;
        tabla(&T[t], len[t], alpha);
    }
    /* MTF y RLE2 */
    uint32_t nmax = 100000u * e->nivel, nb = 0, cuenta[256];
    for (int i = 0; i < 256; i++) cuenta[i] = 0;
    uint8_t yy[256];
    for (int i = 0; i < 256; i++) yy[i] = (uint8_t)i;
    int eob = nin + 1, grupo = -1, gpos = 0;
    const struct tab *tb = 0;
#define SIG(sym) do { if (gpos == 0) { if (++grupo >= nsel) return ABZ_E_DATOS; gpos = 50; tb = &T[W->sel[grupo]]; } gpos--; sym = simbolo(b, tb, alpha); if (sym < 0) return sym; } while (0)
    int sym;
    SIG(sym);
    for (;;) {
        if (sym == eob) break;
        if (sym <= 1) {
            uint32_t es = 0, N = 1;
            do {
                es += (uint32_t)(sym + 1) * N; N <<= 1;
                if (N > (2u << 20) || es > nmax) return ABZ_E_DATOS;
                SIG(sym);
            } while (sym <= 1);
            uint8_t uc = s2u[yy[0]];
            if (es > nmax - nb) return ABZ_E_DATOS;
            cuenta[uc] += es;
            while (es--) W->tt[nb++] = uc;
            continue;
        }
        int k = sym - 1;
        if (k >= nin) return ABZ_E_DATOS;
        uint8_t v = yy[k]; for (int j = k; j > 0; j--) yy[j] = yy[j - 1]; yy[0] = v;
        uint8_t uc = s2u[v];
        if (nb >= nmax) return ABZ_E_DATOS;
        cuenta[uc]++; W->tt[nb++] = uc;
        SIG(sym);
    }
#undef SIG
    if (orig >= nb) return ABZ_E_DATOS;
    /* BWT inversa */
    uint32_t cf[256], acc = 0;
    for (int i = 0; i < 256; i++) { cf[i] = acc; acc += cuenta[i]; }
    for (uint32_t i = 0; i < nb; i++) { uint32_t uc = W->tt[i] & 0xFFu; W->tt[cf[uc]] |= i << 8; cf[uc]++; }
    uint32_t tp = W->tt[orig] >> 8;
    for (uint32_t k = 0; k < nb; k++) { tp = W->tt[tp]; W->bwt[k] = (uint8_t)tp; tp >>= 8; if (tp >= nb) return ABZ_E_DATOS; }
    /* RLE1: primero cuanto ocupa */
    uint64_t tam = 0; int igual = 0, ult = -1;
    for (uint32_t k = 0; k < nb; k++) {
        int c = W->bwt[k];
        if (igual == 4) { tam += (uint32_t)c; igual = 0; ult = -1; continue; }
        if (c == ult) igual++; else { igual = 1; ult = c; }
        tam++;
    }
    if (tam > cap) { e->necesita = (uint32_t)(tam > 0xFFFFFFFFu ? 0xFFFFFFFFu : tam); return FALTA - 1; }
    uint32_t o = 0; igual = 0; ult = -1;
    for (uint32_t k = 0; k < nb; k++) {
        int c = W->bwt[k];
        if (igual == 4) { for (int q = 0; q < c; q++) out[o++] = (uint8_t)ult; igual = 0; ult = -1; continue; }
        if (c == ult) igual++; else { igual = 1; ult = c; }
        out[o++] = (uint8_t)c;
    }
    if (~abz_crc(0xFFFFFFFFu, out, o) != crc) return ABZ_E_CRC;
    e->crc_comb = ((e->crc_comb << 1) | (e->crc_comb >> 31)) ^ crc;
    *hechos = o;
    return 0;
}

int abz_paso(struct abz_est *e, const uint8_t *in, uint32_t n, int fin, uint8_t *out, uint32_t cap, void *trabajo, uint32_t trabajo_tam,
             uint32_t *usados, uint32_t *hechos)
{
    *usados = 0; *hechos = 0;
    if (e->magic != ABZ_MAGIC || e->fase > F_FIN || e->bit > 7 || (e->fase == F_BLQ && (e->nivel < 1 || e->nivel > 9))) return ABZ_E_ESTADO;
    if (!trabajo || trabajo_tam < sizeof(struct trabajo)) return ABZ_E_ESTADO;
    struct trabajo *W = (struct trabajo *)trabajo;
    uint64_t pos = (uint64_t)e->bit;               /* bits desde in[0] */
    uint32_t o = 0;
    int r = ABZ_SIGUE;
    e->necesita = 0;
    for (;;) {
        uint32_t byte = (uint32_t)(pos >> 3);
        if (e->fase == F_FIN) { r = ABZ_FIN; break; }
        if (e->fase == F_ENTRE) {
            if (byte >= n) { if (fin) { e->fase = F_FIN; continue; } break; }
            if (n - byte < 4) { if (fin) { e->fase = F_FIN; continue; } break; }   /* basura corta detras: se ignora */
            if (in[byte] != 'B' || in[byte + 1] != 'Z' || in[byte + 2] != 'h' || in[byte + 3] < '1' || in[byte + 3] > '9') { e->fase = F_FIN; continue; }
            e->fase = F_CAB;
        }
        if (e->fase == F_CAB) {
            if (n - byte < 4) { r = fin ? ABZ_E_CORTO : ABZ_SIGUE; break; }
            if (in[byte] != 'B' || in[byte + 1] != 'Z' || in[byte + 2] != 'h' || in[byte + 3] < '1' || in[byte + 3] > '9') { r = ABZ_E_DATOS; break; }
            e->nivel = (uint32_t)(in[byte + 3] - '0'); e->crc_comb = 0; e->fase = F_BLQ;
            pos = (uint64_t)(byte + 4) * 8u;
            continue;
        }
        /* F_BLQ: firma de bloque o de final */
        struct br b = { in, n, pos, 0 };
        uint32_t h = gb(&b, 24), l = gb(&b, 24);
        if (b.falta) { r = fin ? ABZ_E_CORTO : ABZ_SIGUE; break; }
        if (h == 0x177245u && l == 0x385090u) {
            uint32_t c = gb(&b, 32);
            if (b.falta) { r = fin ? ABZ_E_CORTO : ABZ_SIGUE; break; }
            if (c != e->crc_comb) { r = ABZ_E_CRC; break; }
            pos = (b.pos + 7u) & ~7ull;
            e->fase = F_ENTRE;
            continue;
        }
        if (h != 0x314159u || l != 0x265359u) { r = ABZ_E_DATOS; break; }
        uint32_t k = 0;
        int q = bloque(e, &b, out + o, cap - o, &k, W);
        if (q == FALTA) { r = fin ? ABZ_E_CORTO : ABZ_SIGUE; break; }
        if (q == FALTA - 1) { r = ABZ_SIGUE; break; }                   /* no cabe: e->necesita */
        if (q < 0) { r = q; break; }
        o += k; pos = b.pos; e->bloques++;
    }
    *usados = (uint32_t)(pos >> 3);
    e->bit = (uint32_t)(pos & 7u);
    *hechos = o;
    return r;
}
