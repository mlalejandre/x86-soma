/* SOMA_462_RAR: ver arc_rardec.h */
#include "arc_rardec.h"

#define MAG5 0x35524152u
#define MAG3 0x33524152u

/* ---------------------------------------------------------------- bits (como los lee unrar: de mas a menos significativo) */
struct br { const uint8_t *p; uint32_t n, pos, bit; };
static inline uint32_t by(const struct br *b, uint32_t i) { return i < b->n ? b->p[i] : 0; }
static inline uint32_t getbits(const struct br *b)
{
    uint32_t i = b->pos;
    if (i + 3 <= b->n) return ((((uint32_t)b->p[i] << 16) | ((uint32_t)b->p[i + 1] << 8) | b->p[i + 2]) >> (8 - b->bit)) & 0xffff;
    return (((by(b, i) << 16) | (by(b, i + 1) << 8) | by(b, i + 2)) >> (8 - b->bit)) & 0xffff;
}
static uint32_t getbits32(const struct br *b)
{
    uint32_t i = b->pos;
    uint32_t v = (by(b, i) << 24) | (by(b, i + 1) << 16) | (by(b, i + 2) << 8) | by(b, i + 3);
    v <<= b->bit;
    v |= by(b, i + 4) >> (8 - b->bit);
    return v;
}
static uint64_t getbits64(const struct br *b)
{
    uint64_t v = 0;
    for (uint32_t k = 0; k < 8; k++) v = (v << 8) | by(b, b->pos + k);
    v <<= b->bit;
    v |= by(b, b->pos + 8) >> (8 - b->bit);
    return v;
}
static inline void addbits(struct br *b, uint32_t k) { k += b->bit; b->pos += k >> 3; b->bit = k & 7; }

/* ---------------------------------------------------------------- Huffman */
static void hace_tabla(const uint8_t *lt, struct ard_tabla *d, uint32_t size)
{
    uint32_t cuenta[16], i, copia[16];
    d->maxnum = size;
    for (i = 0; i < 16; i++) cuenta[i] = 0;
    for (i = 0; i < size; i++) cuenta[lt[i] & 0xf]++;
    cuenta[0] = 0;
    for (i = 0; i < size; i++) d->num[i] = 0;
    d->pos[0] = 0; d->len[0] = 0;
    uint32_t lim = 0;
    for (i = 1; i < 16; i++) {
        lim += cuenta[i];
        d->len[i] = lim << (16 - i);
        lim *= 2;
        d->pos[i] = d->pos[i - 1] + cuenta[i - 1];
    }
    for (i = 0; i < 16; i++) copia[i] = d->pos[i];
    for (i = 0; i < size; i++) {
        uint32_t bl = lt[i] & 0xf;
        if (bl) { uint32_t lp = copia[bl]; if (lp < size) d->num[lp] = (uint16_t)i; copia[bl]++; }
    }
    d->qbits = (size == 306 || size == 299) ? 9 : 6;
    uint32_t qn = 1u << d->qbits, cbl = 1;
    for (uint32_t code = 0; code < qn; code++) {
        uint32_t bf = code << (16 - d->qbits);
        while (cbl < 16 && bf >= d->len[cbl]) cbl++;
        d->qlen[code] = (uint8_t)cbl;
        uint32_t dist = (bf - d->len[cbl - 1]) >> (16 - cbl), p;
        if (cbl < 16 && (p = d->pos[cbl] + dist) < size) d->qnum[code] = d->num[p];
        else d->qnum[code] = 0;
    }
}
static inline uint32_t decodifica(struct br *b, const struct ard_tabla *d)
{
    uint32_t bf = getbits(b) & 0xfffe;
    if (bf < d->len[d->qbits]) {
        uint32_t code = bf >> (16 - d->qbits);
        addbits(b, d->qlen[code]);
        return d->qnum[code];
    }
    uint32_t bits = 15;
    for (uint32_t i = d->qbits + 1; i < 15; i++) if (bf < d->len[i]) { bits = i; break; }
    addbits(b, bits);
    uint32_t dist = (bf - d->len[bits - 1]) >> (16 - bits);
    uint32_t p = d->pos[bits] + dist;
    if (p >= d->maxnum) p = 0;
    return d->num[p];
}
/* lo que llega se comprueba: cualquier valor de la tabla queda dentro de su alfabeto */
static int tabla_sana(const struct ard_tabla *d, uint32_t size)
{
    if (d->maxnum != size || (d->qbits != 6 && d->qbits != 9)) return 0;
    for (uint32_t i = 0; i < size; i++) if (d->num[i] >= size) return 0;
    for (uint32_t i = 0; i < (1u << d->qbits); i++) if (d->qnum[i] >= size || d->qlen[i] < 1 || d->qlen[i] > 16) return 0;
    return 1;
}
/* las 20 longitudes de la tabla de las tablas (igual en RAR3 y RAR5) */
static void lee_bl(struct br *b, uint8_t *bl)
{
    for (uint32_t i = 0; i < 20; i++) {
        uint32_t l = getbits(b) >> 12;
        addbits(b, 4);
        if (l == 15) {
            uint32_t zc = getbits(b) >> 12;
            addbits(b, 4);
            if (zc == 0) bl[i] = 15;
            else { zc += 2; while (zc-- > 0 && i < 20) bl[i++] = 0; i--; }
        } else bl[i] = (uint8_t)l;
    }
}
/* el resto de una tabla: nada mas que 0..15, repetir y ceros. viejo != 0: RAR3 (se suma a la anterior) */
static int lee_lens(struct br *b, const struct ard_tabla *bd, uint8_t *t, uint32_t tam, const uint8_t *viejo)
{
    for (uint32_t i = 0; i < tam;) {
        if (b->pos > b->n + 8) return -1;
        uint32_t num = decodifica(b, bd);
        if (num < 16) { t[i] = viejo ? (uint8_t)((num + viejo[i]) & 0xf) : (uint8_t)num; i++; }
        else {
            uint32_t n;
            if (num == 16 || num == 18) { n = (getbits(b) >> 13) + 3; addbits(b, 3); }
            else { n = (getbits(b) >> 9) + 11; addbits(b, 7); }
            if (num < 18) {
                if (i == 0) return -1;
                while (n-- > 0 && i < tam) { t[i] = t[i - 1]; i++; }
            } else while (n-- > 0 && i < tam) t[i++] = 0;
        }
    }
    return 0;
}
/* una copia de la historia: si la distancia va mas alla de lo que hay (o del diccionario), ceros, como unrar */
static void copia(uint8_t *buf, uint32_t *o, uint64_t dist, uint32_t len, uint64_t dicz)
{
    uint32_t w = *o;
    if (dist == 0 || dist > w || dist > dicz) { for (uint32_t i = 0; i < len; i++) buf[w + i] = 0; }
    else {
        uint32_t s = w - (uint32_t)dist;
        for (uint32_t i = 0; i < len; i++) buf[w + i] = buf[s + i];
    }
    *o = w + len;
}

/* ================================================================ RAR 5.0 */
#define F5_CAB 1
#define F5_DATOS 2
#define F5_FIN 3
int ard5_ini(struct ard5_est *e, uint64_t dic, int v7, uint64_t tam)
{
    uint8_t *z = (uint8_t *)e;
    for (uint32_t i = 0; i < sizeof *e; i++) z[i] = 0;
    if (!dic) return ARD_E_ESTADO;
    e->magic = MAG5; e->fase = F5_CAB; e->v7 = v7 ? 1 : 0; e->dic = dic; e->tam = tam;
    for (int i = 0; i < 4; i++) e->olddist[i] = ~0ull;
    return 0;
}
void ard5_archivo(struct ard5_est *e, uint64_t tam) { e->fase = F5_CAB; e->bit = 0; e->fpos = 0; e->tam = tam; e->blk_ult = -1; }

static int lee_tablas5(struct ard5_est *e, struct br *b)
{
    uint8_t bl[20], t[306 + 80 + 16 + 44];
    struct ard_tabla bd;
    uint32_t dc = e->v7 ? 80 : 64, tam = 306 + dc + 16 + 44;
    lee_bl(b, bl);
    hace_tabla(bl, &bd, 20);
    if (lee_lens(b, &bd, t, tam, 0)) return -1;
    if (b->pos > b->n) return -1;
    hace_tabla(t, &e->ld, 306);
    hace_tabla(t + 306, &e->dd, dc);
    hace_tabla(t + 306 + dc, &e->ldd, 16);
    hace_tabla(t + 306 + dc + 16, &e->rd, 44);
    e->tablas_ok = 1;
    return 0;
}
static uint32_t slot_len(struct br *b, uint32_t slot)
{
    uint32_t lb, len = 2;
    if (slot < 8) { lb = 0; len += slot; }
    else { lb = slot / 4 - 1; len += (4 | (slot & 3)) << lb; }
    if (lb > 0) { len += getbits(b) >> (16 - lb); addbits(b, lb); }
    return len;
}
static uint32_t filtro_dato(struct br *b)
{
    uint32_t nb = (getbits(b) >> 14) + 1, d = 0;
    addbits(b, 2);
    for (uint32_t i = 0; i < nb; i++) { d += (getbits(b) >> 8) << (i * 8); addbits(b, 8); }
    return d;
}
int ard5_paso(struct ard5_est *e, uint8_t *buf, uint32_t hist, uint32_t cap, const uint8_t *in, uint32_t n, int fin,
              uint32_t *usados, uint32_t *hechos, struct ard_filtro *fil, uint32_t *nfil)
{
    *usados = 0; *hechos = 0;
    if (e->magic != MAG5 || e->bit > 7 || hist > cap || *nfil > ARD_NFIL || !e->dic) return ARD_E_ESTADO;
    if (e->fase == F5_FIN) return ARD_FIN;
    if (e->fase != F5_CAB && e->fase != F5_DATOS) return ARD_E_ESTADO;
    if (e->v7 > 1) return ARD_E_ESTADO;
    uint32_t dc = e->v7 ? 80 : 64;
    if (e->tablas_ok && (!tabla_sana(&e->ld, 306) || !tabla_sana(&e->dd, dc) || !tabla_sana(&e->ldd, 16) || !tabla_sana(&e->rd, 44))) return ARD_E_ESTADO;
    if (e->fase == F5_DATOS && (e->blk_bits < 1 || e->blk_bits > 8 || !e->tablas_ok)) return ARD_E_ESTADO;
    struct br b = { in, n, 0, e->bit };
    uint32_t o = hist, r = ARD_SIGUE;
    uint64_t dicz = e->dic < 0x40000 ? 0x40000 : e->dic;
    int hay_tam = e->tam != ARD_TAM_NO;
    for (;;) {
        uint64_t hecho = e->fpos + (o - hist);
        if (e->fase == F5_CAB) {
            if (!fin && n - b.pos < ARD_MARGEN5) break;
            if (b.bit) { b.pos++; b.bit = 0; }
            if (b.pos + 2 > n) { r = (hay_tam && hecho >= e->tam) ? ARD_FIN : ARD_E_CORTO; break; }
            uint32_t fl = in[b.pos], chk = in[b.pos + 1], bc = ((fl >> 3) & 3) + 1, sz = 0;
            if (bc == 4) { r = ARD_E_DATOS; break; }
            if (b.pos + 2 + bc > n) { r = ARD_E_CORTO; break; }
            for (uint32_t i = 0; i < bc; i++) sz |= (uint32_t)in[b.pos + 2 + i] << (8 * i);
            if ((uint8_t)(0x5a ^ fl ^ sz ^ (sz >> 8) ^ (sz >> 16)) != chk) { r = (hay_tam && hecho >= e->tam) ? ARD_FIN : ARD_E_DATOS; break; }
            b.pos += 2 + bc;
            e->blk_ult = (int64_t)b.pos + (int64_t)sz - 1;
            e->blk_bits = (fl & 7) + 1;
            e->ultimo = (fl & 0x40) ? 1 : 0;
            if (fin && e->blk_ult >= (int64_t)n) { r = ARD_E_CORTO; break; }
            if (fl & 0x80) {
                if (lee_tablas5(e, &b)) { r = (hay_tam && hecho >= e->tam) ? ARD_FIN : ARD_E_DATOS; break; }
            } else if (!e->tablas_ok) { r = ARD_E_DATOS; break; }
            e->fase = F5_DATOS;
            continue;
        }
        /* F5_DATOS: se acabo el bloque? */
        if ((int64_t)b.pos > e->blk_ult || ((int64_t)b.pos == e->blk_ult && b.bit >= e->blk_bits)) {
            if (e->ultimo) { e->fase = F5_FIN; r = ARD_FIN; break; }
            e->fase = F5_CAB;
            continue;
        }
        if (!fin && e->blk_ult >= (int64_t)n && n - b.pos < ARD_MARGEN5) break;
        if (cap - o < ARD_MAXCOPIA || *nfil >= ARD_NFIL) break;
        uint32_t ms = decodifica(&b, &e->ld);
        if (ms < 256) {
            if (hay_tam && hecho >= e->tam) { r = ARD_FIN; e->fase = F5_FIN; break; }
            buf[o++] = (uint8_t)ms;
            continue;
        }
        if (ms >= 262) {
            uint32_t len = slot_len(&b, ms - 262), db, ds = decodifica(&b, &e->dd);
            uint64_t dist = 1;
            if (ds < 4) { db = 0; dist += ds; }
            else { db = ds / 2 - 1; dist += (uint64_t)(2 | (ds & 1)) << db; }
            if (db > 0) {
                if (db >= 4) {
                    if (db > 4) {
                        if (db > 36) dist += (getbits64(&b) >> (68 - db)) << 4;
                        else dist += (uint64_t)(getbits32(&b) >> (36 - db)) << 4;
                        addbits(&b, db - 4);
                    }
                    dist += decodifica(&b, &e->ldd);
                } else { dist += getbits(&b) >> (16 - db); addbits(&b, db); }
            }
            if (dist > 0x100) { len++; if (dist > 0x2000) { len++; if (dist > 0x40000) len++; } }
            e->olddist[3] = e->olddist[2]; e->olddist[2] = e->olddist[1]; e->olddist[1] = e->olddist[0]; e->olddist[0] = dist;
            e->lastlen = len;
            if (hay_tam) { if (hecho >= e->tam) { r = ARD_FIN; e->fase = F5_FIN; break; } if (len > e->tam - hecho) len = (uint32_t)(e->tam - hecho); }
            copia(buf, &o, dist, len, dicz);
            continue;
        }
        if (ms == 256) {
            struct ard_filtro f;
            f.ini = hecho + filtro_dato(&b);
            f.len = filtro_dato(&b);
            if (f.len > 0x400000) f.len = 0;
            uint32_t t = getbits(&b) >> 13;
            addbits(&b, 3);
            f.r0 = 0; f.r1 = 0;
            if (t == 0) { f.tipo = ARD_F_DELTA; f.r0 = (getbits(&b) >> 11) + 1; addbits(&b, 5); }
            else if (t == 1) f.tipo = ARD_F_E8;
            else if (t == 2) f.tipo = ARD_F_E8E9;
            else if (t == 3) f.tipo = ARD_F_ARM;
            else f.tipo = ARD_F_RARO;
            fil[(*nfil)++] = f;
            continue;
        }
        if (ms == 257) {
            if (e->lastlen) {
                uint32_t len = e->lastlen;
                if (hay_tam) { if (hecho >= e->tam) { r = ARD_FIN; e->fase = F5_FIN; break; } if (len > e->tam - hecho) len = (uint32_t)(e->tam - hecho); }
                copia(buf, &o, e->olddist[0], len, dicz);
            }
            continue;
        }
        {   /* 258..261: una de las distancias anteriores */
            uint32_t dn = ms - 258;
            uint64_t dist = e->olddist[dn];
            for (uint32_t i = dn; i > 0; i--) e->olddist[i] = e->olddist[i - 1];
            e->olddist[0] = dist;
            uint32_t len = slot_len(&b, decodifica(&b, &e->rd));
            e->lastlen = len;
            if (hay_tam) { if (hecho >= e->tam) { r = ARD_FIN; e->fase = F5_FIN; break; } if (len > e->tam - hecho) len = (uint32_t)(e->tam - hecho); }
            copia(buf, &o, dist, len, dicz);
        }
    }
    if (b.pos > n) { b.pos = n; b.bit = 0; if (r == ARD_SIGUE) r = ARD_E_CORTO; }
    *usados = b.pos; *hechos = o - hist;
    e->bit = b.bit;
    e->blk_ult -= (int64_t)b.pos;
    e->fpos += o - hist; e->total += o - hist;
    return (int)r;
}

/* ================================================================ RAR 2.9 / 3.x / 4.x */
#define F3_TABLAS 1
#define F3_LZ 2
#define F3_PPM 3
#define F3_FIN 4
#define B_LZ 0
#define B_PPM 1
static const uint8_t LDec[28] = { 0,1,2,3,4,5,6,7,8,10,12,14,16,20,24,28,32,40,48,56,64,80,96,112,128,160,192,224 };
static const uint8_t LBits[28] = { 0,0,0,0,0,0,0,0,1,1,1,1,2,2,2,2,3,3,3,3,4,4,4,4,5,5,5,5 };
static const uint8_t SDDec[8] = { 0,4,8,16,32,64,128,192 };
static const uint8_t SDBits[8] = { 2,2,3,4,5,6,6,6 };
static const uint8_t DBitCnt[19] = { 4,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,14,0,12 };
static void dtablas(uint32_t *ddec, uint8_t *dbits)
{
    uint32_t dist = 0, slot = 0;
    for (uint32_t i = 0, bl = 0; i < 19; i++, bl++)
        for (uint32_t j = 0; j < DBitCnt[i]; j++, slot++, dist += (1u << bl)) { ddec[slot] = dist; dbits[slot] = (uint8_t)bl; }
}
int ard3_ini(struct ard3_est *e, uint64_t dic, uint64_t tam)
{
    uint8_t *z = (uint8_t *)e;
    for (uint32_t i = 0; i < sizeof *e; i++) z[i] = 0;
    if (!dic) return ARD_E_ESTADO;
    e->magic = MAG3; e->fase = F3_TABLAS; e->esc = 2; e->bloque = B_LZ; e->dic = dic; e->tam = tam;
    for (int i = 0; i < 4; i++) e->olddist[i] = 0xFFFFFFFFu;
    return 0;
}
void ard3_archivo(struct ard3_est *e, uint64_t tam)
{
    e->bit = 0; e->fpos = 0; e->tam = tam;
    e->fase = !e->tablas_ok ? F3_TABLAS : e->bloque == B_PPM ? F3_PPM : F3_LZ;
}
static uint32_t crc32b(const uint8_t *p, uint32_t n)
{
    uint32_t c = 0xFFFFFFFFu;
    for (uint32_t i = 0; i < n; i++) { c ^= p[i]; for (int k = 0; k < 8; k++) c = (c >> 1) ^ (0xEDB88320u & (0u - (c & 1))); }
    return ~c;
}
static uint32_t vm_dato(struct br *b)
{
    uint32_t d = getbits(b);
    switch (d & 0xc000) {
    case 0: addbits(b, 6); return (d >> 10) & 0xf;
    case 0x4000:
        if ((d & 0x3c00) == 0) { d = 0xffffff00u | ((d >> 2) & 0xff); addbits(b, 14); }
        else { d = (d >> 6) & 0xff; addbits(b, 10); }
        return d;
    case 0x8000: addbits(b, 2); d = getbits(b); addbits(b, 16); return d;
    default: addbits(b, 2); d = getbits(b) << 16; addbits(b, 16); d |= getbits(b); addbits(b, 16); return d;
    }
}
/* el programa de un filtro: se reconoce (solo los estandar) y se anota donde va. 0 bien */
static int pon_vm(struct ard3_est *e, uint32_t first, const uint8_t *code, uint32_t len, uint64_t hecho, struct ard_filtro *fil, uint32_t *nfil)
{
    struct br v = { code, len, 0, 0 };
    uint32_t fp, r[7], bstart, blen;
    if (first & 0x80) { fp = vm_dato(&v); if (fp == 0) e->nprog = 0; else fp--; }
    else fp = e->lastfilter;
    if (fp > e->nprog || fp >= ARD3_NPROG) return -1;
    e->lastfilter = fp;
    int nuevo = fp == e->nprog;
    if (nuevo) { e->prog_tipo[fp] = ARD_F_RARO; e->prog_len[fp] = 0; e->nprog++; }
    bstart = vm_dato(&v);
    if (first & 0x40) bstart += 258;
    if (first & 0x20) { blen = vm_dato(&v); e->prog_len[fp] = blen; } else blen = e->prog_len[fp];
    for (int i = 0; i < 7; i++) r[i] = 0;
    r[4] = blen;
    if (first & 0x10) {
        uint32_t mask = getbits(&v) >> 9;
        addbits(&v, 7);
        for (int i = 0; i < 7; i++) if (mask & (1u << i)) r[i] = vm_dato(&v);
    }
    if (nuevo) {
        uint32_t sz = vm_dato(&v);
        if (sz >= 0x10000 || sz == 0 || v.pos + sz > len) return -1;
        uint8_t prog[256]; uint32_t xs = 0, crc;
        if (sz > sizeof prog) { e->prog_tipo[fp] = ARD_F_RARO; }
        else {
            for (uint32_t i = 0; i < sz; i++) { prog[i] = (uint8_t)(getbits(&v) >> 8); addbits(&v, 8); }
            for (uint32_t i = 1; i < sz; i++) xs ^= prog[i];
            crc = crc32b(prog, sz);
            uint32_t t = ARD_F_RARO;
            if (xs == prog[0]) {
                if (sz == 53 && crc == 0xad576887u) t = ARD_F_E8;
                else if (sz == 57 && crc == 0x3cd7e57eu) t = ARD_F_E8E9;
                else if (sz == 120 && crc == 0x3769893fu) t = ARD_F_ITANIUM;
                else if (sz == 29 && crc == 0x0e06077du) t = ARD_F_DELTA;
                else if (sz == 149 && crc == 0x1c2c5dc8u) t = ARD_F_RGB;
                else if (sz == 216 && crc == 0xbc85e701u) t = ARD_F_AUDIO;
            }
            e->prog_tipo[fp] = (uint8_t)t;
        }
    }
    struct ard_filtro f;
    f.ini = hecho + bstart; f.len = blen; f.tipo = e->prog_tipo[fp]; f.r0 = r[0]; f.r1 = r[1];
    if (r[4] != blen) f.tipo = ARD_F_RARO;
    fil[(*nfil)++] = f;
    return 0;
}
/* las tablas (o el paso a PPMd). 1 bien, 0 mal, 2 = hace falta mas memoria para el modelo (no se ha gastado nada) */
static int lee_tablas3(struct ard3_est *e, struct br *b, struct appm *pm, uint32_t *pide)
{
    uint32_t pos0 = b->pos, bit0 = b->bit;
    if (b->bit) { b->pos++; b->bit = 0; }
    uint32_t bf = getbits(b);
    if (bf & 0x8000) {
        uint32_t q = b->pos, fl = by(b, q++), maxmb = 0;
        int reset = (fl & 0x20) != 0;
        if (reset) {
            maxmb = by(b, q++);
            uint32_t need = appm_monton((maxmb + 1) << 20);
            if (need > pm->mtam) { *pide = need; b->pos = pos0; b->bit = bit0; return 2; }
        } else if (!e->ppm_ok) return 0;
        if (fl & 0x40) e->esc = by(b, q++);
        b->pos = q;
        pm->pos = b->pos;
        appm_rango_ini(pm);
        if (reset) {
            uint32_t ord = (fl & 0x1f) + 1;
            if (ord > 16) ord = 16 + (ord - 16) * 3;
            if (ord == 1) { e->ppm_ok = 0; return 0; }
            if (appm_ini(pm, (maxmb + 1) << 20, ord)) { e->ppm_ok = 0; return 0; }
            e->ppm_ok = 1;
        }
        b->pos = pm->pos;
        e->bloque = B_PPM; e->fase = F3_PPM;
        return e->ppm_ok && !pm->err;
    }
    e->bloque = B_LZ;
    e->prevlow = 0; e->lowrep = 0;
    if (!(bf & 0x4000)) for (int i = 0; i < 404; i++) e->oldtable[i] = 0;
    addbits(b, 2);
    uint8_t bl[20], t[404];
    struct ard_tabla bd;
    lee_bl(b, bl);
    hace_tabla(bl, &bd, 20);
    if (lee_lens(b, &bd, t, 404, e->oldtable)) return 0;
    e->tablas_ok = 1;
    if (b->pos > b->n) return 0;
    hace_tabla(t, &e->ld, 299);
    hace_tabla(t + 299, &e->dd, 60);
    hace_tabla(t + 359, &e->ldd, 17);
    hace_tabla(t + 376, &e->rd, 28);
    for (int i = 0; i < 404; i++) e->oldtable[i] = t[i];
    e->fase = F3_LZ;
    return 1;
}
static int ppm_car(struct br *b, struct appm *pm)
{
    pm->pos = b->pos;
    int c = appm_simbolo(pm);
    b->pos = pm->pos;
    return c;
}
int ard3_paso(struct ard3_est *e, uint8_t *monton, uint32_t mtam, uint32_t *pide, uint8_t *buf, uint32_t hist, uint32_t cap,
              const uint8_t *in, uint32_t n, int fin, uint32_t *usados, uint32_t *hechos, struct ard_filtro *fil, uint32_t *nfil)
{
    *usados = 0; *hechos = 0; *pide = 0;
    if (e->magic != MAG3 || e->bit > 7 || hist > cap || *nfil > ARD_NFIL || !e->dic || e->nprog > ARD3_NPROG || e->lastfilter > ARD3_NPROG) return ARD_E_ESTADO;
    if (e->fase == F3_FIN) return ARD_FIN;
    if (e->fase < F3_TABLAS || e->fase > F3_PPM || e->esc > 255) return ARD_E_ESTADO;
    if (e->tablas_ok && (!tabla_sana(&e->ld, 299) || !tabla_sana(&e->dd, 60) || !tabla_sana(&e->ldd, 17) || !tabla_sana(&e->rd, 28))) return ARD_E_ESTADO;
    if (e->fase == F3_LZ && !e->tablas_ok) return ARD_E_ESTADO;
    for (uint32_t i = 0; i < e->nprog; i++) if (e->prog_tipo[i] < ARD_F_DELTA || e->prog_tipo[i] > ARD_F_RARO) return ARD_E_ESTADO;
    struct appm pm = { &e->ppm, monton, monton ? mtam : 0, in, n, 0, fin, 0 };
    if (e->ppm_ok && appm_sano(&pm)) return ARD_E_ESTADO;
    if (e->fase == F3_PPM && !e->ppm_ok) return ARD_E_ESTADO;
    uint32_t ddec[60]; uint8_t dbits[60], code[1024];             /* code: el programa de un filtro (los estandar no llegan a 256) */
    dtablas(ddec, dbits);
    struct br b = { in, n, 0, e->bit };
    uint32_t o = hist, r = ARD_SIGUE;
    uint64_t dicz = e->dic < 0x40000 ? 0x40000 : e->dic;
    int hay_tam = e->tam != ARD_TAM_NO;
#define ACABADO() (hay_tam && e->fpos + (o - hist) >= e->tam)
#define MAL() { r = ACABADO() ? ARD_FIN : ARD_E_DATOS; if (r == ARD_FIN) e->fase = F3_FIN; break; }
    for (;;) {
        uint64_t hecho = e->fpos + (o - hist);
        if (!fin && n - b.pos < ARD_MARGEN3) break;
        if (fin && b.pos >= n && e->fase != F3_PPM) { r = ACABADO() ? ARD_FIN : ARD_E_CORTO; if (r == ARD_FIN) e->fase = F3_FIN; break; }
        if (cap - o < ARD_MAXCOPIA || *nfil >= ARD_NFIL) break;
        if (e->fase == F3_TABLAS) {
            int q = lee_tablas3(e, &b, &pm, pide);
            if (q == 2) break;
            if (q != 1) MAL();
            continue;
        }
        if (e->fase == F3_PPM) {
            int ch = ppm_car(&b, &pm);
            if (ch < 0) MAL();
            if (ch == (int)e->esc) {
                int nx = ppm_car(&b, &pm);
                if (nx < 0) MAL();
                if (nx == 0) { e->fase = F3_TABLAS; continue; }
                if (nx == 2) { e->fase = F3_FIN; r = ARD_FIN; break; }
                if (nx == 3) {
                    int fb = ppm_car(&b, &pm), b1, b2;
                    if (fb < 0) MAL();
                    uint32_t len = ((uint32_t)fb & 7) + 1;
                    if (len == 7) { if ((b1 = ppm_car(&b, &pm)) < 0) MAL(); len = (uint32_t)b1 + 7; }
                    else if (len == 8) { if ((b1 = ppm_car(&b, &pm)) < 0) MAL(); if ((b2 = ppm_car(&b, &pm)) < 0) MAL(); len = (uint32_t)b1 * 256 + (uint32_t)b2; }
                    if (len == 0 || len > sizeof code) MAL();
                    int malo = 0;
                    for (uint32_t i = 0; i < len; i++) { int c = ppm_car(&b, &pm); if (c < 0) { malo = 1; break; } code[i] = (uint8_t)c; }
                    if (malo || pon_vm(e, (uint32_t)fb, code, len, hecho, fil, nfil)) MAL();
                    continue;
                }
                if (nx == 4) {
                    uint32_t dist = 0, len = 0; int malo = 0;
                    for (int i = 0; i < 4; i++) {
                        int c = ppm_car(&b, &pm);
                        if (c < 0) { malo = 1; break; }
                        if (i == 3) len = (uint32_t)c; else dist = (dist << 8) + (uint32_t)c;
                    }
                    if (malo) MAL();
                    len += 32;
                    if (hay_tam) { if (hecho >= e->tam) { r = ARD_FIN; e->fase = F3_FIN; break; } if (len > e->tam - hecho) len = (uint32_t)(e->tam - hecho); }
                    copia(buf, &o, (uint64_t)dist + 2, len, dicz);
                    continue;
                }
                if (nx == 5) {
                    int c = ppm_car(&b, &pm);
                    if (c < 0) MAL();
                    uint32_t len = (uint32_t)c + 4;
                    if (hay_tam) { if (hecho >= e->tam) { r = ARD_FIN; e->fase = F3_FIN; break; } if (len > e->tam - hecho) len = (uint32_t)(e->tam - hecho); }
                    copia(buf, &o, 1, len, dicz);
                    continue;
                }
            }
            if (ACABADO()) { r = ARD_FIN; e->fase = F3_FIN; break; }
            buf[o++] = (uint8_t)ch;
            continue;
        }
        /* F3_LZ */
        uint32_t num = decodifica(&b, &e->ld), bits;
        if (num < 256) {
            if (ACABADO()) { r = ARD_FIN; e->fase = F3_FIN; break; }
            buf[o++] = (uint8_t)num;
            continue;
        }
        if (num >= 271) {
            num -= 271;
            uint32_t len = LDec[num] + 3u;
            if ((bits = LBits[num]) > 0) { len += getbits(&b) >> (16 - bits); addbits(&b, bits); }
            uint32_t dn = decodifica(&b, &e->dd), dist = ddec[dn] + 1;
            if ((bits = dbits[dn]) > 0) {
                if (dn > 9) {
                    if (bits > 4) { dist += (getbits(&b) >> (20 - bits)) << 4; addbits(&b, bits - 4); }
                    if (e->lowrep > 0) { e->lowrep--; dist += e->prevlow; }
                    else {
                        uint32_t ld = decodifica(&b, &e->ldd);
                        if (ld == 16) { e->lowrep = 16 - 1; dist += e->prevlow; }
                        else { dist += ld; e->prevlow = ld; }
                    }
                } else { dist += getbits(&b) >> (16 - bits); addbits(&b, bits); }
            }
            if (dist >= 0x2000) { len++; if (dist >= 0x40000) len++; }
            e->olddist[3] = e->olddist[2]; e->olddist[2] = e->olddist[1]; e->olddist[1] = e->olddist[0]; e->olddist[0] = dist;
            e->lastlen = len;
            if (hay_tam) { if (hecho >= e->tam) { r = ARD_FIN; e->fase = F3_FIN; break; } if (len > e->tam - hecho) len = (uint32_t)(e->tam - hecho); }
            copia(buf, &o, dist, len, dicz);
            continue;
        }
        if (num == 256) {
            uint32_t bf = getbits(&b);
            int nueva_tabla, nuevo_archivo = 0;
            if (bf & 0x8000) { nueva_tabla = 1; addbits(&b, 1); }
            else { nuevo_archivo = 1; nueva_tabla = (bf & 0x4000) != 0; addbits(&b, 2); }
            e->tablas_ok = !nueva_tabla;
            if (nuevo_archivo) { e->fase = F3_FIN; r = ARD_FIN; break; }
            e->fase = F3_TABLAS;
            continue;
        }
        if (num == 257) {
            uint32_t fb = getbits(&b) >> 8, len;
            addbits(&b, 8);
            len = (fb & 7) + 1;
            if (len == 7) { len = (getbits(&b) >> 8) + 7; addbits(&b, 8); }
            else if (len == 8) { len = getbits(&b); addbits(&b, 16); }
            if (len == 0 || len > sizeof code) MAL();
            for (uint32_t i = 0; i < len; i++) { code[i] = (uint8_t)(getbits(&b) >> 8); addbits(&b, 8); }
            if (pon_vm(e, fb, code, len, hecho, fil, nfil)) MAL();
            continue;
        }
        if (num == 258) {
            if (e->lastlen) {
                uint32_t len = e->lastlen;
                if (hay_tam) { if (hecho >= e->tam) { r = ARD_FIN; e->fase = F3_FIN; break; } if (len > e->tam - hecho) len = (uint32_t)(e->tam - hecho); }
                copia(buf, &o, e->olddist[0], len, dicz);
            }
            continue;
        }
        if (num < 263) {
            uint32_t dn = num - 259, dist = e->olddist[dn];
            for (uint32_t i = dn; i > 0; i--) e->olddist[i] = e->olddist[i - 1];
            e->olddist[0] = dist;
            uint32_t ln = decodifica(&b, &e->rd), len = LDec[ln] + 2u;
            if ((bits = LBits[ln]) > 0) { len += getbits(&b) >> (16 - bits); addbits(&b, bits); }
            e->lastlen = len;
            if (hay_tam) { if (hecho >= e->tam) { r = ARD_FIN; e->fase = F3_FIN; break; } if (len > e->tam - hecho) len = (uint32_t)(e->tam - hecho); }
            copia(buf, &o, dist, len, dicz);
            continue;
        }
        {   /* 263..270: distancia corta, longitud 2 */
            uint32_t k = num - 263, dist = SDDec[k] + 1u;
            if ((bits = SDBits[k]) > 0) { dist += getbits(&b) >> (16 - bits); addbits(&b, bits); }
            e->olddist[3] = e->olddist[2]; e->olddist[2] = e->olddist[1]; e->olddist[1] = e->olddist[0]; e->olddist[0] = dist;
            e->lastlen = 2;
            uint32_t len = 2;
            if (hay_tam) { if (hecho >= e->tam) { r = ARD_FIN; e->fase = F3_FIN; break; } if (len > e->tam - hecho) len = (uint32_t)(e->tam - hecho); }
            copia(buf, &o, dist, len, dicz);
        }
    }
#undef MAL
#undef ACABADO
    if (b.pos > n) { b.pos = n; b.bit = 0; if (r == ARD_SIGUE) r = ARD_E_CORTO; }
    if (pm.err && r == ARD_SIGUE) r = ARD_E_DATOS;
    *usados = b.pos; *hechos = o - hist;
    e->bit = b.bit;
    e->fpos += o - hist; e->total += o - hist;
    return (int)r;
}
