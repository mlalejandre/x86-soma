/* SOMA_461_FORMATOS: LZMA / LZMA2 por trozos (ver arc_lzma.h). El nucleo del descodificador es el de lzma_dec.c (LzmaSpec de Igor
 * Pavlov); lo de LZMA2 sigue a xz-embedded (trozos con su cabecera, reinicios de diccionario, de estado y de propiedades). */
#include "arc_lzma.h"

#define PROB_INI 1024u
#define F_LZMA  0u
#define F_CTRL  1u
#define F_COPIA 2u
#define F_FIN   3u

struct rc { const uint8_t *p; uint32_t n, i, rango, cod; int falta; };
static inline uint8_t rcb(struct rc *r) { if (r->i >= r->n) { r->falta = 1; return 0; } return r->p[r->i++]; }
static inline void rc_norm(struct rc *r) { if (r->rango < (1u << 24)) { r->rango <<= 8; r->cod = (r->cod << 8) | rcb(r); } }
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
        if (r->cod == r->rango) r->falta = 1;
        rc_norm(r);
        res = (res << 1) + (t + 1u);
    }
    return res;
}
static uint32_t arbol(struct rc *r, uint16_t *p, int nb) { uint32_t m = 1; for (int i = 0; i < nb; i++) m = (m << 1) + rc_bit(r, &p[m]); return m - (1u << nb); }
static uint32_t arbol_inv(struct rc *r, uint16_t *p, int nb) { uint32_t m = 1, s = 0; for (int i = 0; i < nb; i++) { unsigned b = rc_bit(r, &p[m]); m = (m << 1) + b; s |= (uint32_t)b << i; } return s; }
static uint32_t lon_dec(struct rc *r, struct alz_lon *l, uint32_t ps)
{
    if (!rc_bit(r, &l->eleccion)) return arbol(r, l->baja[ps], 3);
    if (!rc_bit(r, &l->eleccion2)) return 8 + arbol(r, l->media[ps], 3);
    return 16 + arbol(r, l->alta, 8);
}

static void reinicia(struct alz_est *e)
{
    uint16_t *p = (uint16_t *)&e->m;
    uint32_t n = (uint32_t)(sizeof e->m / 2u);
    for (uint32_t i = 0; i < n; i++) p[i] = PROB_INI;
    e->estado = 0; e->rep0 = e->rep1 = e->rep2 = e->rep3 = 0;
}
static int props(struct alz_est *e, uint32_t p)
{
    if (p >= 225u) return ALZ_E_PROPS;
    uint32_t lc = p % 9, lp = (p / 9) % 5, pb = p / 45;
    if (lc + lp > 4 || pb > 4) return ALZ_E_PROPS;
    e->lc = lc; e->lp = lp; e->pb = pb; e->props_ok = 1;
    return 0;
}
int alz_ini(struct alz_est *e, int modo, uint32_t pr, uint32_t dic, uint64_t tam)
{
    uint8_t *z = (uint8_t *)e;
    for (uint32_t i = 0; i < (uint32_t)((uint8_t *)&e->m - z); i++) z[i] = 0;
    e->magic = ALZ_MAGIC; e->modo = (uint32_t)modo; e->dic = dic < 4096u ? 4096u : dic; e->tam = tam;
    if (modo == ALZ_LZMA) {
        int r = props(e, pr);
        if (r) return r;
        reinicia(e);
        e->fase = F_LZMA; e->dic_ok = 1;
        return 0;
    }
    if (modo != ALZ_LZMA2) return ALZ_E_PROPS;
    e->fase = F_CTRL;
    return 0;
}

static int sano(const struct alz_est *e, uint32_t hist)
{
    if (e->magic != ALZ_MAGIC || (e->modo != ALZ_LZMA && e->modo != ALZ_LZMA2) || e->fase > F_FIN) return -1;
    if (e->props_ok && (e->lc + e->lp > 4 || e->pb > 4)) return -1;
    if (e->modo == ALZ_LZMA && !e->props_ok) return -1;
    if (e->estado >= 12 || e->copia > 273u || e->l2_comp > 65536u || e->l2_unp > (2u << 20)) return -1;
    if (e->copia && ((uint64_t)e->rep0 + 1u > e->lleno || e->rep0 + 1u > hist)) return -1;
    if (e->modo == ALZ_LZMA && e->fase != F_LZMA && e->fase != F_FIN) return -1;
    return 0;
}

/* un simbolo: 0 bien (literal escrito o coincidencia en e->copia), 1 marca de fin, <0 error */
static int simbolo(struct alz_est *e, struct rc *R, uint8_t *buf, uint32_t *op)
{
    struct alz_modelo *M = &e->m;
    uint32_t o = *op;
    uint32_t ps = (uint32_t)e->lleno & ((1u << e->pb) - 1u);
    uint64_t lim = e->lleno < e->dic ? e->lleno : e->dic;      /* hasta donde llegan las distancias */
    if (lim > o) lim = o;
    if (!rc_bit(R, &M->es_coinc[e->estado][ps])) {
        uint32_t prev = 0;
        if (e->lleno) { if (!o) return ALZ_E_ESTADO; prev = buf[o - 1]; }
        uint16_t *p = &M->lit[0x300u * ((((uint32_t)e->lleno & ((1u << e->lp) - 1u)) << e->lc) + (prev >> (8 - e->lc)))];
        uint32_t s = 1;
        if (e->estado >= 7) {
            if ((uint64_t)e->rep0 + 1u > lim) return ALZ_E_DATOS;
            uint32_t mb = buf[o - e->rep0 - 1];
            do {
                uint32_t bm = (mb >> 7) & 1; mb <<= 1;
                uint32_t b = rc_bit(R, &p[((1 + bm) << 8) + s]);
                s = (s << 1) | b;
                if (bm != b) break;
            } while (s < 0x100);
        }
        while (s < 0x100) s = (s << 1) | rc_bit(R, &p[s]);
        buf[o++] = (uint8_t)(s - 0x100);
        e->hecho++; e->lleno++;
        if (e->modo == ALZ_LZMA2) e->l2_unp--;
        e->estado = e->estado < 4 ? 0 : e->estado < 10 ? e->estado - 3 : e->estado - 6;
        *op = o;
        return 0;
    }
    uint32_t len;
    if (rc_bit(R, &M->es_rep[e->estado])) {
        if (!lim) return ALZ_E_DATOS;
        if (!rc_bit(R, &M->es_rep_g0[e->estado])) {
            if (!rc_bit(R, &M->es_rep0_larga[e->estado][ps])) {   /* un solo byte */
                if ((uint64_t)e->rep0 + 1u > lim) return ALZ_E_DATOS;
                e->estado = e->estado < 7 ? 9 : 11;
                buf[o] = buf[o - e->rep0 - 1]; o++;
                e->hecho++; e->lleno++;
                if (e->modo == ALZ_LZMA2) e->l2_unp--;
                *op = o;
                return 0;
            }
        } else {
            uint32_t d;
            if (!rc_bit(R, &M->es_rep_g1[e->estado])) d = e->rep1;
            else { if (!rc_bit(R, &M->es_rep_g2[e->estado])) d = e->rep2; else { d = e->rep3; e->rep3 = e->rep2; } e->rep2 = e->rep1; }
            e->rep1 = e->rep0; e->rep0 = d;
        }
        len = lon_dec(R, &M->lon_rep, ps);
        e->estado = e->estado < 7 ? 8 : 11;
    } else {
        e->rep3 = e->rep2; e->rep2 = e->rep1; e->rep1 = e->rep0;
        len = lon_dec(R, &M->lon, ps);
        e->estado = e->estado < 7 ? 7 : 10;
        uint32_t le = len < 3 ? len : 3, ranura = arbol(R, M->ranura[le], 6);
        if (ranura < 4) e->rep0 = ranura;
        else {
            uint32_t nd = (ranura >> 1) - 1, d = (2u | (ranura & 1)) << nd;
            if (ranura < 14) d += arbol_inv(R, &M->pos[d - ranura], (int)nd);
            else { d += rc_directos(R, (int)nd - 4) << 4; d += arbol_inv(R, M->alin, 4); }
            e->rep0 = d;
        }
        if (e->rep0 == 0xFFFFFFFFu) return 1;                   /* marca de fin */
    }
    len += 2;
    if ((uint64_t)e->rep0 + 1u > lim) return ALZ_E_DATOS;
    if (e->modo == ALZ_LZMA2 && len > e->l2_unp) return ALZ_E_DATOS;
    if (e->modo == ALZ_LZMA && e->tam != ALZ_TAM_NO && len > e->tam - e->hecho) return ALZ_E_DATOS;
    e->copia = len;
    return 0;
}

int alz_paso(struct alz_est *e, uint8_t *buf, uint32_t hist, uint32_t cap, const uint8_t *in, uint32_t n, int fin, uint32_t *usados, uint32_t *hechos)
{
    *usados = 0; *hechos = 0;
    if (hist > cap || sano(e, hist)) return ALZ_E_ESTADO;
    uint32_t o = hist, i = 0;
    int r = ALZ_SIGUE;
    for (;;) {
        while (e->copia && o < cap) {
            buf[o] = buf[o - e->rep0 - 1]; o++;
            e->copia--; e->hecho++; e->lleno++;
            if (e->modo == ALZ_LZMA2) e->l2_unp--;
        }
        if (e->copia) break;
        if (e->fase == F_FIN) { r = ALZ_FIN; break; }
        if (e->fase == F_CTRL) {
            if (i >= n) { r = fin ? ALZ_E_CORTO : ALZ_SIGUE; break; }
            uint32_t c = in[i];
            if (c == 0) { i++; e->fase = F_FIN; continue; }
            if (c == 1 || c == 2) {
                if (n - i < 3) { r = fin ? ALZ_E_CORTO : ALZ_SIGUE; break; }
                if (c == 1) { e->lleno = 0; e->dic_ok = 1; e->props_ok = 0; }   /* tras reiniciar el diccionario, el trozo LZMA siguiente trae propiedades */
                else if (!e->dic_ok) { r = ALZ_E_DATOS; break; }
                e->l2_unp = (((uint32_t)in[i + 1] << 8) | in[i + 2]) + 1u;
                i += 3; e->fase = F_COPIA;
                continue;
            }
            if (c < 0x80) { r = ALZ_E_DATOS; break; }
            uint32_t h = c >= 0xC0 ? 6u : 5u;
            if (n - i < h) { r = fin ? ALZ_E_CORTO : ALZ_SIGUE; break; }
            if (c >= 0xE0) { e->lleno = 0; e->dic_ok = 1; e->props_ok = 0; }
            else if (!e->dic_ok) { r = ALZ_E_DATOS; break; }
            if (c >= 0xC0) { if (props(e, in[i + 5])) { r = ALZ_E_DATOS; break; } reinicia(e); }
            else if (!e->props_ok) { r = ALZ_E_DATOS; break; }
            else if (c >= 0xA0) reinicia(e);
            e->l2_unp = ((c & 0x1Fu) << 16) + (((uint32_t)in[i + 1] << 8) | in[i + 2]) + 1u;
            e->l2_comp = (((uint32_t)in[i + 3] << 8) | in[i + 4]) + 1u;
            i += h; e->rc_ok = 0; e->fase = F_LZMA;
            continue;
        }
        if (e->fase == F_COPIA) {
            if (!e->l2_unp) { e->fase = F_CTRL; continue; }
            if (o >= cap) break;
            if (i >= n) { r = fin ? ALZ_E_CORTO : ALZ_SIGUE; break; }
            while (e->l2_unp && i < n && o < cap) { buf[o++] = in[i++]; e->l2_unp--; e->hecho++; e->lleno++; }
            continue;
        }
        /* F_LZMA */
        if (e->modo == ALZ_LZMA && e->tam != ALZ_TAM_NO && e->hecho >= e->tam) { e->fase = F_FIN; continue; }
        if (e->modo == ALZ_LZMA2 && e->rc_ok && !e->l2_unp) {
            if (e->l2_comp || e->cod) { r = ALZ_E_DATOS; break; }
            e->fase = F_CTRL; continue;
        }
        if (!e->rc_ok) {
            uint32_t disp = n - i;
            if (e->modo == ALZ_LZMA2 && e->l2_comp < 5) { r = ALZ_E_DATOS; break; }
            if (disp < 5) { r = fin ? ALZ_E_CORTO : ALZ_SIGUE; break; }
            if (in[i] != 0) { r = ALZ_E_DATOS; break; }
            e->cod = ((uint32_t)in[i + 1] << 24) | ((uint32_t)in[i + 2] << 16) | ((uint32_t)in[i + 3] << 8) | in[i + 4];
            e->rango = 0xFFFFFFFFu;
            if (e->cod == e->rango) { r = ALZ_E_DATOS; break; }
            i += 5; if (e->modo == ALZ_LZMA2) e->l2_comp -= 5;
            e->rc_ok = 1;
            continue;
        }
        if (o >= cap) break;
        uint32_t lim = n - i; int todo = fin;
        if (e->modo == ALZ_LZMA2 && lim >= e->l2_comp) { lim = e->l2_comp; todo = 1; }
        if (lim < ALZ_MIN_IN && !todo) { r = ALZ_SIGUE; break; }
        struct rc R = { in + i, lim, 0, e->rango, e->cod, 0 };
        int k = simbolo(e, &R, buf, &o);
        i += R.i;
        if (e->modo == ALZ_LZMA2) e->l2_comp -= R.i;
        e->rango = R.rango; e->cod = R.cod;
        if (R.falta) { r = (e->modo == ALZ_LZMA && fin) ? ALZ_E_CORTO : ALZ_E_DATOS; break; }
        if (k < 0) { r = k; break; }
        if (k == 1) {
            if (e->modo == ALZ_LZMA2 || (e->tam != ALZ_TAM_NO && e->hecho != e->tam)) { r = ALZ_E_DATOS; break; }
            e->fase = F_FIN;
        }
    }
    *usados = i; *hechos = o - hist;
    return r;
}
