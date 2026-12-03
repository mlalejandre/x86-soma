/* SOMA_438_WIKIPEDIA: descompresor Zstandard (RFC 8878) propio, para los clusters de los archivos ZIM de Kiwix. Corre en el servicio
 * aislado zdec (ring 3): lo que llega de internet no se descomprime en el nucleo. Sin diccionarios; la suma de control final no se
 * comprueba (la ZIM tiene la suya). Todo acceso va comprobado: con datos rotos devuelve error, nunca se sale de los buferes. */
#include "zstd_dec.h"

#define MAXAL 9
struct fse_e { uint16_t base; uint8_t sym, bits; };
struct fse_t { struct fse_e e[1 << MAXAL]; int al; };
struct huf_e { uint8_t sym, bits; };
struct zctx {
    const uint8_t *in; uint32_t n;
    uint8_t *out; uint32_t cap, o;
    struct fse_t ll, of, ml; int hay_ll, hay_of, hay_ml;
    struct huf_e huf[1 << 11]; int huf_log, hay_huf;
    uint32_t rep[3];
    uint8_t lit[1 << 17];
};

/* ---------------------------------------------------------------- lectores de bits */
struct fbits { const uint8_t *p; uint32_t n, pos; };           /* hacia delante, LSB primero */
static int fb_lee(struct fbits *b, int k, uint32_t *v)
{
    uint32_t r = 0;
    for (int i = 0; i < k; i++) { uint32_t q = b->pos + (uint32_t)i; if ((q >> 3) >= b->n) return -1; r |= (uint32_t)((b->p[q >> 3] >> (q & 7)) & 1) << i; }
    *v = r; return 0;
}
struct bbits { const uint8_t *p; int64_t bit; };               /* hacia atras: se lee desde el final */
static int bb_ini(struct bbits *b, const uint8_t *p, uint32_t n)
{
    if (!n || !p[n - 1]) return -1;
    int h = 7; while (!((p[n - 1] >> h) & 1)) h--;
    b->p = p; b->bit = (int64_t)(n - 1) * 8 + h;                /* la primera marca no cuenta */
    return 0;
}
static uint32_t bb_lee(struct bbits *b, int k)                  /* si se pasa del principio, ceros (y bit < 0 lo dice) */
{
    uint32_t r = 0;
    for (int i = 0; i < k; i++) {
        b->bit--;
        uint32_t v = b->bit >= 0 ? (uint32_t)((b->p[b->bit >> 3] >> (b->bit & 7)) & 1) : 0;
        r = (r << 1) | v;
    }
    return r;
}
static uint32_t bb_mira(const struct bbits *b, int k) { struct bbits c = *b; return bb_lee(&c, k); }

/* ---------------------------------------------------------------- FSE */
static int highbit(uint32_t v) { int h = -1; while (v) { h++; v >>= 1; } return h; }
static int fse_tabla(struct fse_t *t, const int16_t *norm, int nsym, int al)
{
    int tam = 1 << al, alto = tam - 1;
    if (al > MAXAL) return -1;
    uint16_t sig[256];
    for (int s = 0; s < nsym; s++) {
        if (norm[s] == -1) { t->e[alto].sym = (uint8_t)s; alto--; sig[s] = 1; }
        else sig[s] = (uint16_t)norm[s];
    }
    int pos = 0, paso = (tam >> 1) + (tam >> 3) + 3, mask = tam - 1;
    for (int s = 0; s < nsym; s++) {
        if (norm[s] <= 0) continue;
        for (int i = 0; i < norm[s]; i++) {
            t->e[pos].sym = (uint8_t)s;
            do pos = (pos + paso) & mask; while (pos > alto);
        }
    }
    if (pos != 0) return -1;
    for (int i = 0; i < tam; i++) {
        int s = t->e[i].sym; uint32_t sg = sig[s]++;
        if (!sg) return -1;
        int b = al - highbit(sg);
        t->e[i].bits = (uint8_t)b; t->e[i].base = (uint16_t)((sg << b) - (uint32_t)tam);
    }
    t->al = al;
    return 0;
}
/* descripcion de una tabla FSE (hacia delante); devuelve los bytes leidos o -1 */
static int fse_lee_desc(const uint8_t *p, uint32_t n, struct fse_t *t, int maxsym, int maxal)
{
    struct fbits b = { p, n, 0 }; uint32_t v;
    if (fb_lee(&b, 4, &v)) return -1;
    b.pos = 4;
    int al = (int)v + 5; if (al > maxal) return -1;
    int16_t norm[256]; int s = 0;
    int resto = (1 << al) + 1, umbral = 1 << al, nb = al + 1;
    while (resto > 1 && s <= maxsym) {
        uint32_t x; int maxv = (2 * umbral - 1) - resto;
        if (fb_lee(&b, nb, &x)) return -1;
        int c;
        if ((int)(x & (uint32_t)(umbral - 1)) < maxv) { c = (int)(x & (uint32_t)(umbral - 1)); b.pos += (uint32_t)(nb - 1); }
        else { c = (int)(x & (uint32_t)(2 * umbral - 1)); if (c >= umbral) c -= maxv; b.pos += (uint32_t)nb; }
        c--;
        resto -= c < 0 ? -c : c;
        norm[s++] = (int16_t)c;
        if (c == 0) {
            for (;;) {
                uint32_t r; if (fb_lee(&b, 2, &r)) return -1;
                b.pos += 2;
                for (uint32_t k = 0; k < r && s <= maxsym; k++) norm[s++] = 0;
                if (r != 3) break;
            }
        }
        while (resto < umbral && umbral > 1) { nb--; umbral >>= 1; }
    }
    if (resto != 1 || s > maxsym + 1) return -1;
    if (fse_tabla(t, norm, s, al)) return -1;
    return (int)((b.pos + 7) / 8);
}

/* ---------------------------------------------------------------- Huffman de los literales */
static int huf_lee(struct zctx *z, const uint8_t *p, uint32_t n)
{
    if (n < 1) return -1;
    uint8_t w[256]; int nw = 0, usado;
    int h = p[0];
    if (h >= 128) {                                               /* pesos directos, 4 bits cada uno */
        nw = h - 127; usado = 1 + (nw + 1) / 2;
        if ((uint32_t)usado > n) return -1;
        for (int i = 0; i < nw; i++) { uint8_t c = p[1 + i / 2]; w[i] = (uint8_t)((i & 1) ? (c & 15) : (c >> 4)); }
    } else {                                                      /* pesos comprimidos con FSE (dos estados) */
        usado = 1 + h;
        if ((uint32_t)usado > n || !h) return -1;
        struct fse_t t;                                           /* SOMA_461_FORMATOS: en la pila (antes static: dos hilos del nucleo lo compartian) */
        int k = fse_lee_desc(p + 1, (uint32_t)h, &t, 255, 6);
        if (k < 0 || k >= h) return -1;
        struct bbits b; if (bb_ini(&b, p + 1 + k, (uint32_t)(h - k))) return -1;
        uint32_t s1 = bb_lee(&b, t.al), s2 = bb_lee(&b, t.al);
        for (;;) {
            if (nw >= 255) return -1;
            w[nw++] = t.e[s1].sym; s1 = t.e[s1].base + bb_lee(&b, t.e[s1].bits);
            if (b.bit < 0) { w[nw++] = t.e[s2].sym; break; }
            if (nw >= 255) return -1;
            w[nw++] = t.e[s2].sym; s2 = t.e[s2].base + bb_lee(&b, t.e[s2].bits);
            if (b.bit < 0) { if (nw >= 255) return -1; w[nw++] = t.e[s1].sym; break; }
        }
    }
    uint32_t tot = 0;
    for (int i = 0; i < nw; i++) { if (w[i] > 11) return -1; if (w[i]) tot += 1u << (w[i] - 1); }
    if (!tot) return -1;
    int maxb = highbit(tot) + 1; uint32_t resto = (1u << maxb) - tot;
    if (maxb > 11 || (resto & (resto - 1))) return -1;
    w[nw++] = (uint8_t)(highbit(resto) + 1);                      /* el ultimo peso, implicito */
    int rank[13] = { 0 }; for (int i = 0; i < nw; i++) rank[w[i]]++;
    int ini[13]; int sig = 0;
    for (int k = 1; k <= maxb; k++) { ini[k] = sig; sig += rank[k] << (k - 1); }
    if (sig != (1 << maxb)) return -1;
    for (int s = 0; s < nw; s++) {
        if (!w[s]) continue;
        int largo = 1 << (w[s] - 1);
        for (int i = 0; i < largo; i++) { z->huf[ini[w[s]] + i].sym = (uint8_t)s; z->huf[ini[w[s]] + i].bits = (uint8_t)(maxb + 1 - w[s]); }
        ini[w[s]] += largo;
    }
    z->huf_log = maxb; z->hay_huf = 1;
    return usado;
}
static int huf_flujo(struct zctx *z, const uint8_t *p, uint32_t n, uint8_t *o, uint32_t cuantos)
{
    struct bbits b; if (bb_ini(&b, p, n)) return -1;
    for (uint32_t i = 0; i < cuantos; i++) {
        uint32_t k = bb_mira(&b, z->huf_log);
        o[i] = z->huf[k].sym; b.bit -= z->huf[k].bits;
        if (b.bit < -z->huf_log) return -1;
    }
    return b.bit == 0 ? 0 : -1;
}

/* ---------------------------------------------------------------- literales */
static int literales(struct zctx *z, const uint8_t *p, uint32_t n, uint32_t *nlit)
{
    if (n < 1) return -1;
    int tipo = p[0] & 3, sf = (p[0] >> 2) & 3;
    uint32_t reg, comp = 0, h;
    if (tipo < 2) {
        if (sf == 0 || sf == 2) { reg = p[0] >> 3; h = 1; }
        else if (sf == 1) { if (n < 2) return -1; reg = (p[0] >> 4) | ((uint32_t)p[1] << 4); h = 2; }
        else { if (n < 3) return -1; reg = (p[0] >> 4) | ((uint32_t)p[1] << 4) | ((uint32_t)p[2] << 12); h = 3; }
        if (reg > sizeof z->lit) return -1;
        if (tipo == 0) { if (h + reg > n) return -1; for (uint32_t i = 0; i < reg; i++) z->lit[i] = p[h + i]; *nlit = reg; return (int)(h + reg); }
        if (h + 1 > n) return -1;
        for (uint32_t i = 0; i < reg; i++) z->lit[i] = p[h];
        *nlit = reg; return (int)(h + 1);
    }
    int cuatro = sf != 0;
    if (sf <= 1) { if (n < 3) return -1; uint32_t v = p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16); reg = (v >> 4) & 0x3FF; comp = (v >> 14) & 0x3FF; h = 3; }
    else if (sf == 2) { if (n < 4) return -1; uint32_t v = p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24); reg = (v >> 4) & 0x3FFF; comp = v >> 18; h = 4; }
    else { if (n < 5) return -1; uint64_t v = p[0] | ((uint64_t)p[1] << 8) | ((uint64_t)p[2] << 16) | ((uint64_t)p[3] << 24) | ((uint64_t)p[4] << 32); reg = (uint32_t)(v >> 4) & 0x3FFFF; comp = (uint32_t)(v >> 22) & 0x3FFFF; h = 5; }
    if (reg > sizeof z->lit || h + comp > n) return -1;
    const uint8_t *q = p + h; uint32_t qn = comp;
    if (tipo == 2) { int k = huf_lee(z, q, qn); if (k < 0) return -1; q += k; qn -= (uint32_t)k; }
    else if (!z->hay_huf) return -1;
    if (!cuatro) { if (huf_flujo(z, q, qn, z->lit, reg)) return -1; }
    else {
        if (qn < 6) return -1;
        uint32_t s1 = q[0] | (q[1] << 8), s2 = q[2] | (q[3] << 8), s3 = q[4] | (q[5] << 8);
        if (6 + s1 + s2 + s3 > qn) return -1;
        uint32_t s4 = qn - 6 - s1 - s2 - s3, cada = (reg + 3) / 4;
        if (cada * 3 > reg) return -1;
        const uint8_t *f = q + 6;
        if (huf_flujo(z, f, s1, z->lit, cada) || huf_flujo(z, f + s1, s2, z->lit + cada, cada) ||
            huf_flujo(z, f + s1 + s2, s3, z->lit + 2 * cada, cada) || huf_flujo(z, f + s1 + s2 + s3, s4, z->lit + 3 * cada, reg - 3 * cada)) return -1;
    }
    *nlit = reg;
    return (int)(h + comp);
}

/* ---------------------------------------------------------------- secuencias */
static const int16_t LL_DEF[36] = { 4,3,2,2,2,2,2,2,2,2,2,2,2,1,1,1,2,2,2,2,2,2,2,2,2,3,2,1,1,1,1,1,-1,-1,-1,-1 };
static const int16_t ML_DEF[53] = { 1,4,3,2,2,2,2,2,2,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,-1,-1,-1,-1,-1,-1,-1 };
static const int16_t OF_DEF[29] = { 1,1,1,1,1,1,2,2,2,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,-1,-1,-1,-1,-1 };
static const uint32_t LL_BASE[36] = { 0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,18,20,22,24,28,32,40,48,64,128,256,512,1024,2048,4096,8192,16384,32768,65536 };
static const uint8_t LL_BITS[36] = { 0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,1,1,1,1,2,2,3,3,4,6,7,8,9,10,11,12,13,14,15,16 };
static const uint32_t ML_BASE[53] = { 3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,19,20,21,22,23,24,25,26,27,28,29,30,31,32,33,34,35,37,39,41,43,47,51,59,67,83,99,131,259,515,1027,2051,4099,8195,16387,32771,65539 };
static const uint8_t ML_BITS[53] = { 0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,1,1,1,1,2,2,3,3,4,4,5,7,8,9,10,11,12,13,14,15,16 };

static int modo_tabla(int modo, struct fse_t *t, int *hay, const int16_t *def, int ndef, int defal, int maxsym, int maxal, const uint8_t *p, uint32_t n)
{
    switch (modo) {
    case 0: if (fse_tabla(t, def, ndef, defal)) return -1; *hay = 1; return 0;
    case 1: if (n < 1 || p[0] > maxsym) return -1; t->al = 0; t->e[0].sym = p[0]; t->e[0].bits = 0; t->e[0].base = 0; *hay = 1; return 1;
    case 2: { int k = fse_lee_desc(p, n, t, maxsym, maxal); if (k < 0) return -1; *hay = 1; return k; }
    default: return *hay ? 0 : -1;
    }
}
static int bloque(struct zctx *z, const uint8_t *p, uint32_t n)
{
    uint32_t nlit = 0;
    int k = literales(z, p, n, &nlit);
    if (k < 0) return -1;
    p += k; n -= (uint32_t)k;
    if (n < 1) return -1;
    uint32_t nseq = p[0], h = 1;
    if (nseq >= 128) {
        if (nseq < 255) { if (n < 2) return -1; nseq = ((nseq - 128) << 8) + p[1]; h = 2; }
        else { if (n < 3) return -1; nseq = p[1] + ((uint32_t)p[2] << 8) + 0x7F00; h = 3; }
    }
    uint32_t lp = 0;
    if (nseq) {
        if (n < h + 1) return -1;
        uint8_t modos = p[h]; h++;
        if (modos & 3) return -1;
        int r;
        if ((r = modo_tabla(modos >> 6, &z->ll, &z->hay_ll, LL_DEF, 36, 6, 35, 9, p + h, n - h)) < 0) return -1;
        h += (uint32_t)r;
        if ((r = modo_tabla((modos >> 4) & 3, &z->of, &z->hay_of, OF_DEF, 29, 5, 31, 8, p + h, n - h)) < 0) return -1;
        h += (uint32_t)r;
        if ((r = modo_tabla((modos >> 2) & 3, &z->ml, &z->hay_ml, ML_DEF, 53, 6, 52, 9, p + h, n - h)) < 0) return -1;
        h += (uint32_t)r;
        if (h > n) return -1;
        struct bbits b; if (bb_ini(&b, p + h, n - h)) return -1;
        uint32_t sll = bb_lee(&b, z->ll.al), sof = bb_lee(&b, z->of.al), sml = bb_lee(&b, z->ml.al);
        for (uint32_t i = 0; i < nseq; i++) {
            int cof = z->of.e[sof].sym, cml = z->ml.e[sml].sym, cll = z->ll.e[sll].sym;
            if (cof > 31 || cml > 52 || cll > 35) return -1;
            uint32_t ofv = (1u << cof) + bb_lee(&b, cof);
            uint32_t ml = ML_BASE[cml] + bb_lee(&b, ML_BITS[cml]);
            uint32_t ll = LL_BASE[cll] + bb_lee(&b, LL_BITS[cll]);
            uint32_t off;
            if (ofv > 3) { off = ofv - 3; z->rep[2] = z->rep[1]; z->rep[1] = z->rep[0]; z->rep[0] = off; }
            else {
                uint32_t idx = ofv - 1 + (ll == 0 ? 1 : 0);
                if (idx == 0) off = z->rep[0];
                else {
                    off = idx == 3 ? z->rep[0] - 1 : z->rep[idx];
                    if (idx >= 2) z->rep[2] = z->rep[1];
                    z->rep[1] = z->rep[0]; z->rep[0] = off;
                }
            }
            if (i + 1 < nseq) {
                sll = z->ll.e[sll].base + bb_lee(&b, z->ll.e[sll].bits);
                sml = z->ml.e[sml].base + bb_lee(&b, z->ml.e[sml].bits);
                sof = z->of.e[sof].base + bb_lee(&b, z->of.e[sof].bits);
            }
            if (b.bit < 0) return -1;
            /* ejecutar: literales y luego la copia */
            if (lp + ll > nlit || z->o + ll > z->cap) return -1;
            for (uint32_t q = 0; q < ll; q++) z->out[z->o++] = z->lit[lp++];
            if (!off || off > z->o || z->o + ml > z->cap) return -1;
            uint8_t *d = z->out + z->o; const uint8_t *s = d - off;
            for (uint32_t q = 0; q < ml; q++) d[q] = s[q];
            z->o += ml;
        }
        if (b.bit != 0) return -1;
    }
    if (z->o + (nlit - lp) > z->cap) return -1;
    while (lp < nlit) z->out[z->o++] = z->lit[lp++];
    return 0;
}

/* ---------------------------------------------------------------- tramas */
static struct zctx ZC;
int64_t zstd_descomprime(const uint8_t *in, uint32_t n, uint8_t *out, uint32_t cap)
{
    struct zctx *z = &ZC;
    z->in = in; z->n = n; z->out = out; z->cap = cap; z->o = 0;
    uint32_t i = 0;
    while (i + 4 <= n) {
        uint32_t mg = in[i] | ((uint32_t)in[i + 1] << 8) | ((uint32_t)in[i + 2] << 16) | ((uint32_t)in[i + 3] << 24);
        if ((mg & 0xFFFFFFF0u) == 0x184D2A50u) {                    /* trama que se salta */
            if (i + 8 > n) return ZSTD_E_DATOS;
            uint32_t t = in[i + 4] | ((uint32_t)in[i + 5] << 8) | ((uint32_t)in[i + 6] << 16) | ((uint32_t)in[i + 7] << 24);
            if (t > n - i - 8) return ZSTD_E_DATOS;
            i += 8 + t; continue;
        }
        if (mg != 0xFD2FB528u) return z->o ? (int64_t)z->o : ZSTD_E_DATOS;
        i += 4;
        if (i >= n) return ZSTD_E_DATOS;
        uint8_t fhd = in[i++];
        int fcs_f = fhd >> 6, single = (fhd >> 5) & 1, chk = (fhd >> 2) & 1, did = fhd & 3;
        if (fhd & 0x08) return ZSTD_E_DATOS;
        if (!single) i++;                                             /* descriptor de ventana */
        static const int DIDN[4] = { 0, 1, 2, 4 };
        if (DIDN[did]) return ZSTD_E_DICC;
        int fcsn = fcs_f == 0 ? (single ? 1 : 0) : fcs_f == 1 ? 2 : fcs_f == 2 ? 4 : 8;
        i += (uint32_t)fcsn;
        if (i > n) return ZSTD_E_DATOS;
        z->rep[0] = 1; z->rep[1] = 4; z->rep[2] = 8;
        z->hay_ll = z->hay_of = z->hay_ml = z->hay_huf = 0;
        for (;;) {
            if (i + 3 > n) return ZSTD_E_DATOS;
            uint32_t bh = in[i] | ((uint32_t)in[i + 1] << 8) | ((uint32_t)in[i + 2] << 16); i += 3;
            int ult = bh & 1, tipo = (bh >> 1) & 3; uint32_t tam = bh >> 3;
            if (tipo == 0) { if (tam > n - i || tam > z->cap - z->o) return tam > n - i ? ZSTD_E_DATOS : ZSTD_E_SITIO; for (uint32_t q = 0; q < tam; q++) out[z->o++] = in[i + q]; i += tam; }
            else if (tipo == 1) { if (i >= n || tam > z->cap - z->o) return i >= n ? ZSTD_E_DATOS : ZSTD_E_SITIO; for (uint32_t q = 0; q < tam; q++) out[z->o++] = in[i]; i++; }
            else if (tipo == 2) { if (tam > n - i || tam > (128u << 10)) return ZSTD_E_DATOS; if (bloque(z, in + i, tam)) return ZSTD_E_DATOS; i += tam; }
            else return ZSTD_E_DATOS;
            if (ult) break;
        }
        if (chk) i += 4;
    }
    return (int64_t)z->o;
}

/* ---------------------------------------------------------------- SOMA_461_FORMATOS: por bloques, con historia */
struct zest_int {
    uint32_t rep[3];
    int hay_ll, hay_of, hay_ml, hay_huf, huf_log;
    struct fse_t ll, of, ml;
    struct huf_e huf[1 << 11];
};
_Static_assert(sizeof(struct zest_int) <= ZSTD_EST_DATOS, "zstd_est se queda corto");
_Static_assert(sizeof(struct zctx) <= ZSTD_TRABAJO, "ZSTD_TRABAJO se queda corto");
void zstd_est_ini(struct zstd_est *e)
{
    uint8_t *z = (uint8_t *)e; for (uint32_t i = 0; i < sizeof *e; i++) z[i] = 0;
    e->magic = ZSTD_EST_MAGIC;
    struct zest_int *s = (struct zest_int *)(void *)e->d;
    s->rep[0] = 1; s->rep[1] = 4; s->rep[2] = 8;
}
static int fse_sana(const struct fse_t *t)
{
    if (t->al < 0 || t->al > MAXAL) return -1;
    uint32_t tam = 1u << t->al;
    for (uint32_t i = 0; i < tam; i++) { uint32_t b = t->e[i].bits; if ((int)b > t->al || t->e[i].base + (1u << b) > tam) return -1; }
    return 0;
}
int zstd_bloques(struct zstd_est *e, uint8_t *buf, uint32_t hist, uint32_t cap, const uint8_t *in, uint32_t n, uint32_t *usados, uint32_t *hechos,
                 void *trabajo, uint32_t trabajo_tam)
{
    *usados = 0; *hechos = 0;
    if (e->magic != ZSTD_EST_MAGIC || hist > cap || !trabajo || trabajo_tam < sizeof(struct zctx)) return ZSTD_E_DATOS;
    struct zest_int *s = (struct zest_int *)(void *)e->d;
    struct zctx *z = (struct zctx *)trabajo;
    if (s->hay_ll && fse_sana(&s->ll)) return ZSTD_E_DATOS;
    if (s->hay_of && fse_sana(&s->of)) return ZSTD_E_DATOS;
    if (s->hay_ml && fse_sana(&s->ml)) return ZSTD_E_DATOS;
    if (s->hay_huf) { if (s->huf_log < 1 || s->huf_log > 11) return ZSTD_E_DATOS; for (int i = 0; i < (1 << s->huf_log); i++) if (s->huf[i].bits > s->huf_log) return ZSTD_E_DATOS; }
    z->in = in; z->n = n; z->out = buf; z->cap = cap; z->o = hist;
    z->ll = s->ll; z->of = s->of; z->ml = s->ml; z->hay_ll = s->hay_ll; z->hay_of = s->hay_of; z->hay_ml = s->hay_ml;
    for (int i = 0; i < (1 << 11); i++) z->huf[i] = s->huf[i];
    z->huf_log = s->huf_log; z->hay_huf = s->hay_huf;
    z->rep[0] = s->rep[0]; z->rep[1] = s->rep[1]; z->rep[2] = s->rep[2];
    uint32_t i = 0; int r = 0;
    while (!e->fin) {
        if (n - i < 3) break;
        uint32_t bh = in[i] | ((uint32_t)in[i + 1] << 8) | ((uint32_t)in[i + 2] << 16);
        int ult = bh & 1, tipo = (bh >> 1) & 3; uint32_t tam = bh >> 3;
        if (tipo == 3) { r = ZSTD_E_DATOS; break; }
        uint32_t datos = tipo == 1 ? 1u : tam, sale = tipo == 2 ? (128u << 10) : tam;
        if (tipo == 2 && tam > (128u << 10)) { r = ZSTD_E_DATOS; break; }
        if (tipo != 2 && tam > (128u << 10)) { r = ZSTD_E_DATOS; break; }
        if (n - i - 3 < datos) break;                                   /* falta entrada */
        if (cap - z->o < sale) break;                                   /* falta sitio */
        const uint8_t *p = in + i + 3;
        if (tipo == 0) { for (uint32_t q = 0; q < tam; q++) buf[z->o++] = p[q]; }
        else if (tipo == 1) { for (uint32_t q = 0; q < tam; q++) buf[z->o++] = p[0]; }
        else if (bloque(z, p, tam)) { r = ZSTD_E_DATOS; break; }
        i += 3 + datos;
        if (ult) e->fin = 1;
    }
    s->ll = z->ll; s->of = z->of; s->ml = z->ml; s->hay_ll = z->hay_ll; s->hay_of = z->hay_of; s->hay_ml = z->hay_ml;
    for (int k = 0; k < (1 << 11); k++) s->huf[k] = z->huf[k];
    s->huf_log = z->huf_log; s->hay_huf = z->hay_huf;
    s->rep[0] = z->rep[0]; s->rep[1] = z->rep[1]; s->rep[2] = z->rep[2];
    *usados = i; *hechos = z->o - hist;
    if (r) return r;
    return e->fin ? 1 : 0;
}
