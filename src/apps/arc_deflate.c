/* SOMA_460_COMPRESOR: compresor DEFLATE (ver arc_deflate.h). */
#include "arc_deflate.h"

#define WS        ADEF_WS
#define WMASK     (ADEF_WS - 1u)
#define HBITS     15
#define HMASK     ((1u << HBITS) - 1u)
#define MINM      3u
#define MAXM      258u
#define MIN_LOOK  (MAXM + MINM + 1u)
#define MAX_DIST  (WS - MIN_LOOK)

static const uint16_t lbase[29] = { 3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258 };
static const uint8_t  lext[29]  = { 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0 };
static const uint16_t dbase[30] = { 1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193, 257, 385, 513, 769, 1025, 1537, 2049, 3073,
                                    4097, 6145, 8193, 12289, 16385, 24577 };
static const uint8_t  dext[30]  = { 0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6, 7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13 };
static const uint8_t  orden_cl[19] = { 16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15 };
/* buena, perezoso (o maximo a insertar en 1-3), bastante, cadena */
static const uint16_t nivel_cfg[10][4] = {
    { 0, 0, 0, 0 }, { 4, 4, 8, 4 }, { 4, 5, 16, 8 }, { 4, 6, 32, 32 }, { 4, 4, 16, 16 },
    { 8, 16, 32, 32 }, { 8, 16, 128, 128 }, { 8, 32, 128, 256 }, { 32, 128, 258, 1024 }, { 32, 258, 258, 4096 } };

static void cero(void *p, uint32_t n) { uint8_t *b = (uint8_t *)p; while (n--) *b++ = 0; }
static void copia(void *d, const void *s, uint32_t n) { uint8_t *a = (uint8_t *)d; const uint8_t *b = (const uint8_t *)s; while (n--) *a++ = *b++; }

static int lsym(uint32_t len) { if (len >= 258) return 28; int i = 27; while (lbase[i] > len) i--; return i; }
static int dsym(uint32_t d) { int lo = 0, hi = 29; while (lo < hi) { int m = (lo + hi + 1) / 2; if (dbase[m] <= d) lo = m; else hi = m - 1; } return lo; }

/* ------------------------------------------------------------------ salida de bits */
static void vacia(struct adef *d)
{
    if (d->on && !d->err) { if (d->emite(d->ctx, d->obuf, d->on)) d->err = -1; }
    d->total_out += d->on; d->on = 0;
}
static void byte(struct adef *d, uint8_t b) { d->obuf[d->on++] = b; if (d->on == ADEF_OBUF) vacia(d); }
static void bits(struct adef *d, uint32_t v, uint32_t n)
{
    d->bits |= (uint64_t)v << d->nbits; d->nbits += n;
    while (d->nbits >= 8) { byte(d, (uint8_t)d->bits); d->bits >>= 8; d->nbits -= 8; }
}
static void alinea(struct adef *d) { if (d->nbits & 7u) bits(d, 0, 8u - (d->nbits & 7u)); }

/* ------------------------------------------------------------------ Huffman con longitud limitada */
static __attribute__((noinline)) void moffat(uint32_t *A, int n)
{
    int root, leaf, next, avbl, used, dpth;
    if (n == 0) return;
    if (n == 1) { A[0] = 1; return; }
    A[0] += A[1]; root = 0; leaf = 2;
    for (next = 1; next < n - 1; next++) {
        if (leaf >= n || A[root] < A[leaf]) { A[next] = A[root]; A[root++] = (uint32_t)next; } else A[next] = A[leaf++];
        if (leaf >= n || (root < next && A[root] < A[leaf])) { A[next] += A[root]; A[root++] = (uint32_t)next; } else A[next] += A[leaf++];
    }
    A[n - 2] = 0;
    for (next = n - 3; next >= 0; next--) A[next] = A[A[next]] + 1;
    avbl = 1; used = dpth = 0; root = n - 2; next = n - 1;
    while (avbl > 0) {
        while (root >= 0 && (int)A[root] == dpth) { used++; root--; }
        while (avbl > used) { A[next--] = (uint32_t)dpth; avbl--; }
        avbl = 2 * used; dpth++; used = 0;
    }
}
static void longitudes(const uint32_t *freq, int n, int maxb, uint8_t *lon)
{
    int sym[288]; uint32_t A[288]; int m = 0;
    for (int i = 0; i < n; i++) { lon[i] = 0; if (freq[i]) sym[m++] = i; }
    if (m == 0) return;
    if (m == 1) { lon[sym[0]] = 1; return; }
    for (int i = 1; i < m; i++) {                          /* por frecuencia ascendente (estable) */
        int s = sym[i], j = i;
        while (j > 0 && freq[sym[j - 1]] > freq[s]) { sym[j] = sym[j - 1]; j--; }
        sym[j] = s;
    }
    for (int i = 0; i < m; i++) A[i] = freq[sym[i]];
    moffat(A, m);
    uint32_t num[17]; cero(num, sizeof num);
    for (int i = 0; i < m; i++) num[A[i] > (uint32_t)maxb ? (uint32_t)maxb : A[i]]++;
    uint32_t total = 0;
    for (int l = maxb; l >= 1; l--) total += num[l] << (maxb - l);
    while (total != (1u << maxb)) {
        num[maxb]--;
        for (int l = maxb - 1; l > 0; l--) if (num[l]) { num[l]--; num[l + 1] += 2; break; }
        total--;
    }
    int j = 0;
    for (int l = maxb; l >= 1; l--) for (uint32_t k = num[l]; k > 0; k--) lon[sym[j++]] = (uint8_t)l;
}
static void codigos(const uint8_t *lon, int n, uint16_t *cod)
{
    uint32_t cnt[16], next[16]; cero(cnt, sizeof cnt);
    for (int i = 0; i < n; i++) cnt[lon[i]]++;
    cnt[0] = 0;
    uint32_t c = 0; next[0] = 0;
    for (int b = 1; b < 16; b++) { c = (c + cnt[b - 1]) << 1; next[b] = c; }
    for (int i = 0; i < n; i++) {
        cod[i] = 0;
        if (!lon[i]) continue;
        uint32_t v = next[lon[i]]++, r = 0;
        for (int b = 0; b < lon[i]; b++) if (v & (1u << b)) r |= 1u << (lon[i] - 1 - b);
        cod[i] = (uint16_t)r;
    }
}

/* ------------------------------------------------------------------ bloques */
struct tabla { uint8_t ll[288], dl[32]; uint16_t lc[288], dc[32]; };

static uint64_t coste_tokens(const struct adef *d, const struct tabla *t)
{
    uint64_t c = t->ll[256];
    for (uint32_t i = 0; i < d->ntok; i++) {
        if (!d->td[i]) { c += t->ll[d->tl[i]]; continue; }
        int s = lsym(d->tl[i]), ds = dsym(d->td[i]);
        c += t->ll[257 + s] + lext[s] + t->dl[ds] + dext[ds];
    }
    return c;
}
static void manda_tokens(struct adef *d, const struct tabla *t)
{
    for (uint32_t i = 0; i < d->ntok; i++) {
        if (!d->td[i]) { bits(d, t->lc[d->tl[i]], t->ll[d->tl[i]]); continue; }
        uint32_t len = d->tl[i], dist = d->td[i];
        int s = lsym(len), ds = dsym(dist);
        bits(d, t->lc[257 + s], t->ll[257 + s]);
        if (lext[s]) bits(d, len - lbase[s], lext[s]);
        bits(d, t->dc[ds], t->dl[ds]);
        if (dext[ds]) bits(d, dist - dbase[ds], dext[ds]);
    }
    bits(d, t->lc[256], t->ll[256]);
}

static void bloque(struct adef *d, uint32_t fin_pos, int ultimo)
{
    uint32_t blen = fin_pos - d->block_start;
    if (!ultimo && !blen && !d->ntok) return;
    const uint8_t *raw = d->win + d->block_start;
    uint32_t fl[288], fd[32]; cero(fl, sizeof fl); cero(fd, sizeof fd);
    for (uint32_t i = 0; i < d->ntok; i++) {
        if (!d->td[i]) fl[d->tl[i]]++;
        else { fl[257 + lsym(d->tl[i])]++; fd[dsym(d->td[i])]++; }
    }
    fl[256] = 1;
    /* al menos dos codigos en cada arbol (algunos lectores no aceptan uno solo) */
    int nl = 0, nd = 0;
    for (int i = 0; i < 286; i++) if (fl[i]) nl++;
    for (int i = 0; i < 30; i++) if (fd[i]) nd++;
    if (nl < 2) { if (!fl[0]) fl[0] = 1; else fl[1] = 1; }
    if (nd < 2) { if (!fd[0]) fd[0] = 1; else fd[1] = 1; if (nd == 0) fd[1] = 1; }
    struct tabla dyn, fix;
    longitudes(fl, 286, 15, dyn.ll); dyn.ll[286] = dyn.ll[287] = 0;
    longitudes(fd, 30, 15, dyn.dl); dyn.dl[30] = dyn.dl[31] = 0;
    codigos(dyn.ll, 288, dyn.lc); codigos(dyn.dl, 32, dyn.dc);
    for (int i = 0; i < 288; i++) fix.ll[i] = (uint8_t)(i < 144 ? 8 : i < 256 ? 9 : i < 280 ? 7 : 8);
    for (int i = 0; i < 32; i++) fix.dl[i] = 5;
    codigos(fix.ll, 288, fix.lc); codigos(fix.dl, 32, fix.dc);

    /* longitudes de codigo en RLE */
    int hlit = 286; while (hlit > 257 && !dyn.ll[hlit - 1]) hlit--;
    int hdist = 30; while (hdist > 1 && !dyn.dl[hdist - 1]) hdist--;
    uint8_t lens[320]; int N = 0;
    for (int i = 0; i < hlit; i++) lens[N++] = dyn.ll[i];
    for (int i = 0; i < hdist; i++) lens[N++] = dyn.dl[i];
    uint8_t rs[320], rx[320]; int nr = 0;
    for (int i = 0; i < N;) {
        uint8_t v = lens[i]; int run = 1;
        while (i + run < N && lens[i + run] == v) run++;
        if (v == 0) {
            int k = run;
            while (k >= 11) { int r = k > 138 ? 138 : k; rs[nr] = 18; rx[nr++] = (uint8_t)(r - 11); k -= r; }
            if (k >= 3) { rs[nr] = 17; rx[nr++] = (uint8_t)(k - 3); k = 0; }
            while (k-- > 0) { rs[nr] = 0; rx[nr++] = 0; }
        } else {
            rs[nr] = v; rx[nr++] = 0;
            int k = run - 1;
            while (k >= 3) { int r = k > 6 ? 6 : k; rs[nr] = 16; rx[nr++] = (uint8_t)(r - 3); k -= r; }
            while (k-- > 0) { rs[nr] = v; rx[nr++] = 0; }
        }
        i += run;
    }
    uint32_t fc[19]; cero(fc, sizeof fc);
    for (int i = 0; i < nr; i++) fc[rs[i]]++;
    uint8_t cll[19]; uint16_t clc[19];
    longitudes(fc, 19, 7, cll); codigos(cll, 19, clc);
    int hclen = 19; while (hclen > 4 && !cll[orden_cl[hclen - 1]]) hclen--;

    uint64_t c_dyn = 3 + 14 + 3u * (uint32_t)hclen + coste_tokens(d, &dyn);
    for (int i = 0; i < nr; i++) c_dyn += cll[rs[i]] + (rs[i] == 16 ? 2 : rs[i] == 17 ? 3 : rs[i] == 18 ? 7 : 0);
    uint64_t c_fix = 3 + coste_tokens(d, &fix);
    uint64_t c_sto = 3 + 7 + ((uint64_t)blen + 65534u) / 65535u * 32u + 8ull * blen;
    if (blen == 0) c_sto = 3 + 7 + 32;

    if (d->nivel == 0 || (c_sto <= c_fix && c_sto <= c_dyn)) {
        uint32_t off = 0;
        do {
            uint32_t k = blen - off; if (k > 65535u) k = 65535u;
            int fin = ultimo && off + k == blen;
            bits(d, (uint32_t)fin, 1); bits(d, 0, 2); alinea(d);
            byte(d, (uint8_t)k); byte(d, (uint8_t)(k >> 8)); byte(d, (uint8_t)~k); byte(d, (uint8_t)(~k >> 8));
            for (uint32_t i = 0; i < k; i++) byte(d, raw[off + i]);
            off += k;
        } while (off < blen);
    } else if (c_fix <= c_dyn) {
        bits(d, (uint32_t)(ultimo ? 1 : 0), 1); bits(d, 1, 2);
        manda_tokens(d, &fix);
    } else {
        bits(d, (uint32_t)(ultimo ? 1 : 0), 1); bits(d, 2, 2);
        bits(d, (uint32_t)(hlit - 257), 5); bits(d, (uint32_t)(hdist - 1), 5); bits(d, (uint32_t)(hclen - 4), 4);
        for (int i = 0; i < hclen; i++) bits(d, cll[orden_cl[i]], 3);
        for (int i = 0; i < nr; i++) {
            bits(d, clc[rs[i]], cll[rs[i]]);
            if (rs[i] == 16) bits(d, rx[i], 2); else if (rs[i] == 17) bits(d, rx[i], 3); else if (rs[i] == 18) bits(d, rx[i], 7);
        }
        manda_tokens(d, &dyn);
    }
    d->ntok = 0;
    d->block_start = fin_pos;
}

/* ------------------------------------------------------------------ LZ77 */
static uint32_t inserta(struct adef *d, uint32_t pos)
{
    const uint8_t *w = d->win + pos;
    uint32_t h = (((uint32_t)w[0] << 10) ^ ((uint32_t)w[1] << 5) ^ w[2]) & HMASK;
    uint32_t cab = d->head[h];
    d->prev[pos & WMASK] = (uint16_t)cab;
    d->head[h] = (uint16_t)pos;
    return cab;
}
static uint32_t mejor(struct adef *d, uint32_t cur)
{
    uint32_t chain = d->cadena, best = d->prev_length, scan = d->strstart;
    uint32_t limit = scan > MAX_DIST ? scan - MAX_DIST : 0;
    uint32_t nice = d->nice < d->lookahead ? d->nice : d->lookahead;
    uint32_t maxl = d->lookahead < MAXM ? d->lookahead : MAXM;
    if (best >= d->buena) chain >>= 2;
    if (!chain) chain = 1;
    if (best >= maxl) return maxl;
    const uint8_t *s = d->win + scan;
    do {
        if (cur >= scan) break;
        const uint8_t *m = d->win + cur;
        if (m[best] != s[best] || m[0] != s[0] || m[1] != s[1]) continue;
        uint32_t len = 2;
        while (len < maxl && m[len] == s[len]) len++;
        if (len > best) { d->match_start = cur; best = len; if (len >= nice) break; }
    } while ((cur = d->prev[cur & WMASK]) > limit && --chain);
    return best <= maxl ? best : maxl;
}
static void tok_lit(struct adef *d, uint8_t c) { d->tl[d->ntok] = c; d->td[d->ntok] = 0; d->ntok++; }
static void tok_par(struct adef *d, uint32_t len, uint32_t dist) { d->tl[d->ntok] = (uint16_t)len; d->td[d->ntok] = (uint16_t)dist; d->ntok++; }
static int lleno(const struct adef *d) { return d->ntok >= ADEF_TOK - 2; }

static void desliza(struct adef *d)
{
    bloque(d, d->strstart - (d->match_available ? 1u : 0u), 0);
    copia(d->win, d->win + WS, WS);
    d->strstart -= WS; d->block_start -= WS;
    d->match_start = d->match_start >= WS ? d->match_start - WS : 0;
    d->prev_match = d->prev_match >= WS ? d->prev_match - WS : 0;
    for (uint32_t i = 0; i < (1u << HBITS); i++) d->head[i] = (uint16_t)(d->head[i] >= WS ? d->head[i] - WS : 0);
    for (uint32_t i = 0; i < WS; i++) d->prev[i] = (uint16_t)(d->prev[i] >= WS ? d->prev[i] - WS : 0);
}

static void procesa(struct adef *d, int flush)
{
    if (d->nivel == 0) {
        while (d->lookahead && (flush || d->lookahead >= MIN_LOOK)) {
            tok_lit(d, d->win[d->strstart]); d->strstart++; d->lookahead--;
            if (lleno(d)) bloque(d, d->strstart, 0);
        }
        return;
    }
    if (d->nivel <= 3) {
        for (;;) {
            if (d->lookahead < MIN_LOOK && !flush) return;
            if (d->lookahead == 0) return;
            uint32_t hh = d->lookahead >= MINM ? inserta(d, d->strstart) : 0;
            uint32_t ml = 0;
            d->prev_length = MINM - 1;
            if (hh && d->strstart - hh <= MAX_DIST) ml = mejor(d, hh);
            if (ml >= MINM) {
                tok_par(d, ml, d->strstart - d->match_start);
                d->lookahead -= ml;
                if (ml <= d->lazy && d->lookahead >= MINM) {
                    ml--;
                    do { d->strstart++; inserta(d, d->strstart); } while (--ml);
                    d->strstart++;
                } else d->strstart += ml;
            } else { tok_lit(d, d->win[d->strstart]); d->lookahead--; d->strstart++; }
            if (lleno(d)) bloque(d, d->strstart, 0);
        }
    }
    for (;;) {
        if (d->lookahead < MIN_LOOK && !flush) return;
        if (d->lookahead == 0) break;
        uint32_t hh = d->lookahead >= MINM ? inserta(d, d->strstart) : 0;
        d->prev_length = d->match_length; d->prev_match = d->match_start;
        d->match_length = MINM - 1;
        if (hh && d->prev_length < d->lazy && d->strstart - hh <= MAX_DIST) {
            d->match_length = mejor(d, hh);
            if (d->match_length == MINM && d->strstart - d->match_start > 4096) d->match_length = MINM - 1;
        }
        if (d->prev_length >= MINM && d->match_length <= d->prev_length) {
            uint32_t max_ins = d->strstart + d->lookahead - MINM;
            tok_par(d, d->prev_length, d->strstart - 1 - d->prev_match);
            d->lookahead -= d->prev_length - 1;
            d->prev_length -= 2;
            do { if (++d->strstart <= max_ins) inserta(d, d->strstart); } while (--d->prev_length != 0);
            d->match_available = 0; d->match_length = MINM - 1; d->strstart++;
            if (lleno(d)) bloque(d, d->strstart, 0);
        } else if (d->match_available) {
            tok_lit(d, d->win[d->strstart - 1]);
            if (lleno(d)) bloque(d, d->strstart, 0);
            d->strstart++; d->lookahead--;
        } else { d->match_available = 1; d->strstart++; d->lookahead--; }
    }
    if (d->match_available) { tok_lit(d, d->win[d->strstart - 1]); d->match_available = 0; }
}

void adef_ini(struct adef *d, int nivel, adef_emite_fn emite, void *ctx)
{
    if (nivel < 0) nivel = 6;
    if (nivel > 9) nivel = 9;
    d->nivel = nivel;
    d->buena = nivel_cfg[nivel][0]; d->lazy = nivel_cfg[nivel][1]; d->nice = nivel_cfg[nivel][2]; d->cadena = nivel_cfg[nivel][3];
    d->strstart = d->lookahead = d->block_start = d->match_start = d->prev_match = 0;
    d->match_length = d->prev_length = MINM - 1; d->match_available = 0;
    cero(d->head, sizeof d->head); cero(d->prev, sizeof d->prev); cero(d->win + 2 * WS, 300);
    d->ntok = 0; d->bits = 0; d->nbits = 0; d->on = 0;
    d->emite = emite; d->ctx = ctx; d->err = 0; d->total_in = d->total_out = 0;
}

int adef_escribe(struct adef *d, const uint8_t *p, uint32_t n)
{
    d->total_in += n;
    while (n && !d->err) {
        if (d->strstart > WS + MAX_DIST) desliza(d);
        uint32_t esp = 2 * WS - d->strstart - d->lookahead;
        uint32_t k = n < esp ? n : esp;
        copia(d->win + d->strstart + d->lookahead, p, k);
        d->lookahead += k; p += k; n -= k;
        procesa(d, 0);
    }
    return d->err;
}

int adef_fin(struct adef *d)
{
    if (d->strstart > WS + MAX_DIST && d->lookahead) desliza(d);
    procesa(d, 1);
    bloque(d, d->strstart, 1);
    alinea(d);
    vacia(d);
    return d->err;
}
