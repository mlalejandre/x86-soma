/* SOMA_460_COMPRESOR: DEFLATE por trozos (ver arc_inflate.h). Puro: sin dependencias del nucleo. */
#include "arc_inflate.h"

#define M_BLOQUE   0u
#define M_GUARDADO 1u
#define M_CODIGOS  2u
#define M_FIN      3u
#define FALTA    (-100)

struct st { const uint8_t *in; uint32_t n, pos; uint64_t bb; uint32_t bc; };

static int carga(struct st *s, uint32_t k)
{
    while (s->bc < k) { if (s->pos >= s->n) return 0; s->bb |= (uint64_t)s->in[s->pos++] << s->bc; s->bc += 8; }
    return 1;
}
static uint32_t toma(struct st *s, uint32_t k)
{
    uint32_t v = (uint32_t)(s->bb & ((1ull << k) - 1ull)); s->bb >>= k; s->bc -= k; return v;
}
static void pon0(void *p, uint32_t n) { uint8_t *b = (uint8_t *)p; while (n--) *b++ = 0; }

/* <0 sobresuscrito; >= 0 bien (0 completo, >0 incompleto) */
static int construye(struct ainf_tab *h, const uint8_t *lon, int n)
{
    pon0(h->count, sizeof h->count); pon0(h->fast, sizeof h->fast);
    for (int i = 0; i < n; i++) h->count[lon[i] & 15]++;
    h->count[0] = 0;
    int left = 1;
    for (int l = 1; l < 16; l++) { left <<= 1; left -= h->count[l]; if (left < 0) return -1; }
    uint16_t offs[16]; offs[1] = 0;
    for (int l = 1; l < 15; l++) offs[l + 1] = (uint16_t)(offs[l] + h->count[l]);
    for (int i = 0; i < n; i++) if (lon[i]) h->symbol[offs[lon[i]]++] = (uint16_t)i;
    uint32_t code = 0; int idx = 0;
    for (int l = 1; l <= 15; l++) {
        for (int k = 0; k < h->count[l]; k++, idx++, code++) {
            if (l <= 10) {
                uint32_t rev = 0;
                for (int b = 0; b < l; b++) if (code & (1u << b)) rev |= 1u << (l - 1 - b);
                for (uint32_t f = rev; f < 1024; f += (1u << l)) h->fast[f] = (uint16_t)((h->symbol[idx] << 4) | (uint16_t)l);
            }
        }
        code <<= 1;
    }
    return left;
}

static int deco(struct st *s, const struct ainf_tab *h)
{
    while (s->bc < 15 && s->pos < s->n) { s->bb |= (uint64_t)s->in[s->pos++] << s->bc; s->bc += 8; }
    uint16_t f = h->fast[s->bb & 1023u];
    if (f && (uint32_t)(f & 15) <= s->bc) { uint32_t l = f & 15u; s->bb >>= l; s->bc -= l; return f >> 4; }
    uint64_t bb = s->bb; uint32_t bc = s->bc;
    int code = 0, first = 0, index = 0;
    for (int l = 1; l <= 15; l++) {
        if (bc == 0) return FALTA;
        code |= (int)(bb & 1u); bb >>= 1; bc--;
        int cnt = h->count[l];
        if (code - cnt < first) {
            int k = index + (code - first);
            if (k < 0 || k >= 288) return AINF_E_DATOS;
            s->bb = bb; s->bc = bc; return h->symbol[k];
        }
        index += cnt; first += cnt; first <<= 1; code <<= 1;
    }
    return AINF_E_DATOS;
}

static const uint16_t lbase[29] = { 3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258 };
static const uint8_t  lext[29]  = { 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0 };
static const uint16_t dbase[30] = { 1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193, 257, 385, 513, 769, 1025, 1537, 2049, 3073,
                                    4097, 6145, 8193, 12289, 16385, 24577 };
static const uint8_t  dext[30]  = { 0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6, 7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13 };
static const uint8_t  orden_cl[19] = { 16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15 };

static int tablas(struct ainf *z)
{
    if (construye(&z->lit, z->e.lon_lit, 288) < 0) return -1;
    if (construye(&z->dist, z->e.lon_dist, 32) < 0) return -1;
    if (!z->e.lon_lit[256]) return -1;
    return 0;
}

/* una cabecera de bloque entera; FALTA si no cabe en la entrada */
static int cabecera(struct ainf *z, struct st *s)
{
    if (!carga(s, 3)) return FALTA;
    uint32_t fin = toma(s, 1), tipo = toma(s, 2);
    if (tipo == 0) {
        toma(s, s->bc & 7u);
        if (!carga(s, 32)) return FALTA;
        uint32_t len = toma(s, 16), nlen = toma(s, 16);
        if ((len ^ 0xFFFFu) != nlen) return AINF_E_DATOS;
        z->e.guardados = len; z->e.final = fin; z->e.modo = M_GUARDADO;
        return 0;
    }
    if (tipo == 1) {
        for (int i = 0; i < 288; i++) z->e.lon_lit[i] = (uint8_t)(i < 144 ? 8 : i < 256 ? 9 : i < 280 ? 7 : 8);
        for (int i = 0; i < 32; i++) z->e.lon_dist[i] = 5;
    } else if (tipo == 2) {
        if (!carga(s, 14)) return FALTA;
        uint32_t hlit = toma(s, 5) + 257, hdist = toma(s, 5) + 1, hclen = toma(s, 4) + 4;
        if (hlit > 286 || hdist > 30) return AINF_E_DATOS;
        uint8_t cl[19]; pon0(cl, sizeof cl);
        for (uint32_t i = 0; i < hclen; i++) { if (!carga(s, 3)) return FALTA; cl[orden_cl[i]] = (uint8_t)toma(s, 3); }
        struct ainf_tab t;
        if (construye(&t, cl, 19) < 0) return AINF_E_DATOS;
        uint8_t lon[320]; uint32_t k = 0;
        while (k < hlit + hdist) {
            int sym = deco(s, &t);
            if (sym < 0) return sym;
            if (sym < 16) { lon[k++] = (uint8_t)sym; continue; }
            uint32_t rep, val = 0;
            if (sym == 16) { if (k == 0) return AINF_E_DATOS; if (!carga(s, 2)) return FALTA; rep = 3 + toma(s, 2); val = lon[k - 1]; }
            else if (sym == 17) { if (!carga(s, 3)) return FALTA; rep = 3 + toma(s, 3); }
            else { if (!carga(s, 7)) return FALTA; rep = 11 + toma(s, 7); }
            if (k + rep > hlit + hdist) return AINF_E_DATOS;
            while (rep--) lon[k++] = (uint8_t)val;
        }
        pon0(z->e.lon_lit, sizeof z->e.lon_lit); pon0(z->e.lon_dist, sizeof z->e.lon_dist);
        for (uint32_t i = 0; i < hlit; i++) z->e.lon_lit[i] = lon[i];
        for (uint32_t i = 0; i < hdist; i++) z->e.lon_dist[i] = lon[hlit + i];
    } else return AINF_E_DATOS;
    if (tablas(z)) return AINF_E_DATOS;
    z->e.final = fin; z->e.modo = M_CODIGOS;
    return 0;
}

static int sano(struct ainf *z)
{
    struct ainf_est *e = &z->e;
    if (e->magic != AINF_MAGIC || e->modo > M_FIN || e->bitcnt > 7 || e->final > 1) return -1;
    e->bitbuf &= (1ull << e->bitcnt) - 1ull;
    if (e->guardados > 65535u || e->copia_len > 258u) return -1;
    if (e->copia_len && (e->copia_dist == 0 || e->copia_dist > AINF_VENTANA || e->copia_dist > e->total)) return -1;
    for (int i = 0; i < 288; i++) if (e->lon_lit[i] > 15) return -1;
    for (int i = 0; i < 32; i++) if (e->lon_dist[i] > 15) return -1;
    if (e->modo == M_CODIGOS && tablas(z)) return -1;
    if (e->modo != M_GUARDADO && e->guardados) return -1;
    if (e->modo != M_CODIGOS && e->copia_len) return -1;
    return 0;
}

int ainf_paso(struct ainf *z, const uint8_t *in, uint32_t n, int fin_entrada, uint8_t *out, uint32_t cap, uint32_t *usados, uint32_t *hechos)
{
    *usados = 0; *hechos = 0;
    if (sano(z)) return AINF_E_ESTADO;
    struct ainf_est *e = &z->e;
    struct st s = { in, n, 0, e->bitbuf, e->bitcnt };
    uint32_t o = 0;
    int r = AINF_SIGUE;
    uint32_t cp_pos = 0; uint64_t cp_bb = s.bb; uint32_t cp_bc = s.bc;
#define PUNTO() do { cp_pos = s.pos; cp_bb = s.bb; cp_bc = s.bc; } while (0)
#define VUELVE() do { s.pos = cp_pos; s.bb = cp_bb; s.bc = cp_bc; } while (0)
#define EMITE(b) do { uint8_t b_ = (uint8_t)(b); out[o++] = b_; e->ventana[e->wpos & (AINF_VENTANA - 1)] = b_; e->wpos++; e->total++; } while (0)
    for (;;) {
        if (e->modo == M_FIN) { r = AINF_FIN; break; }
        if (e->modo == M_BLOQUE) {
            PUNTO();
            int k = cabecera(z, &s);
            if (k == FALTA) { VUELVE(); r = fin_entrada ? AINF_E_CORTO : AINF_SIGUE; break; }
            if (k < 0) { r = k; break; }
            continue;
        }
        if (e->modo == M_GUARDADO) {
            while (e->guardados && s.bc >= 8 && o < cap) { EMITE(toma(&s, 8)); e->guardados--; }
            while (e->guardados && s.pos < s.n && o < cap) { EMITE(s.in[s.pos]); s.pos++; e->guardados--; }
            PUNTO();
            if (e->guardados) {
                if (o >= cap) { r = AINF_SIGUE; break; }
                r = fin_entrada ? AINF_E_CORTO : AINF_SIGUE; break;
            }
            e->modo = e->final ? M_FIN : M_BLOQUE;
            continue;
        }
        /* M_CODIGOS */
        int salir = 0;
        for (;;) {
            while (e->copia_len && o < cap) {
                EMITE(e->ventana[(e->wpos - e->copia_dist) & (AINF_VENTANA - 1)]);
                e->copia_len--;
            }
            PUNTO();
            if (o >= cap) { r = AINF_SIGUE; salir = 1; break; }
            int sym = deco(&s, &z->lit);
            if (sym == FALTA) { VUELVE(); r = fin_entrada ? AINF_E_CORTO : AINF_SIGUE; salir = 1; break; }
            if (sym < 0) { r = sym; salir = 1; break; }
            if (sym < 256) { EMITE(sym); continue; }
            if (sym == 256) { e->modo = e->final ? M_FIN : M_BLOQUE; break; }
            sym -= 257;
            if (sym >= 29) { r = AINF_E_DATOS; salir = 1; break; }
            if (!carga(&s, lext[sym])) { VUELVE(); r = fin_entrada ? AINF_E_CORTO : AINF_SIGUE; salir = 1; break; }
            uint32_t len = lbase[sym] + toma(&s, lext[sym]);
            int ds = deco(&s, &z->dist);
            if (ds == FALTA) { VUELVE(); r = fin_entrada ? AINF_E_CORTO : AINF_SIGUE; salir = 1; break; }
            if (ds < 0 || ds >= 30) { r = AINF_E_DATOS; salir = 1; break; }
            if (!carga(&s, dext[ds])) { VUELVE(); r = fin_entrada ? AINF_E_CORTO : AINF_SIGUE; salir = 1; break; }
            uint32_t dist = dbase[ds] + toma(&s, dext[ds]);
            if ((uint64_t)dist > e->total) { r = AINF_E_DATOS; salir = 1; break; }
            e->copia_len = len; e->copia_dist = dist;
        }
        if (salir) break;
    }
#undef PUNTO
#undef VUELVE
#undef EMITE
    if (r == AINF_FIN && e->modo == M_FIN) { toma(&s, s.bc & 7u); cp_pos = s.pos; cp_bb = s.bb; cp_bc = s.bc; }
    if (r >= 0) {
        /* las unidades se cierran en cp_*; los bytes enteros que queden en el bufer de bits se devuelven a la entrada */
        s.pos = cp_pos; s.bb = cp_bb; s.bc = cp_bc;
        while (s.bc >= 8 && s.pos > 0) { s.pos--; s.bc -= 8; }
        if (s.bc > 7) return AINF_E_ESTADO;
        s.bb &= (1ull << s.bc) - 1ull;
        if (r == AINF_FIN) { s.bb = 0; s.bc = 0; }
        e->bitbuf = s.bb; e->bitcnt = s.bc;
        *usados = s.pos;
    }
    *hechos = o;
    return r;
}
