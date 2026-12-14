/* SOMA_789_DECO_LYNX: el Atari Lynx en el Deconstructor (ver deco.h). El Lynx no ejecuta nada del cartucho: lo lee byte a byte por un
 * puerto (Suzy, $FCB2) y lo copia a la RAM; el primer trozo va cifrado (lo descifra la consola al encender, con su clave publica).
 *  1. Se juega 30 segundos con los botones a ratos (A, B, Opcion 1 y 2, la cruceta y Pausa) y luego por ramas. lynx.c avisa de cada
 *     instruccion, de cada byte que se lee del cartucho y de cada sprite que pinta Suzy.
 *  2. De donde sale cada instruccion: cuando se ejecuta algo nuevo, sus bytes en la RAM se buscan entre lo que se ha leido del
 *     cartucho (lo mas reciente primero) y el trozo que coincide (hacia atras y hacia delante) queda como "trozo": tantos bytes del
 *     cartucho en tal direccion de la RAM. Lo que se descomprime o se descifra no esta tal cual en el cartucho: va como datos.
 *  3. El codigo: un archivo por cada 64 KB del cartucho (codigo/cart_XX.asm), cada trozo con su direccion (rom y org), el 65SC02
 *     (el de deco_huc.c sin lo de Hudson ni Rockwell), las etiquetas L03_0200 (trozo 3, direccion $0200). Se sigue desde lo
 *     ejecutado (saltos, ramas, jsr y tablas de jmp ($1234,x)). El cargador cifrado, descifrado en codigo/cargador.txt (para leer).
 *  4. Los sprites que pinta Suzy, si sus datos estan tal cual en un trozo: tiles/sprite_XXXXX.png (en grises, un nivel por color de
 *     la paleta del sprite), editables con "incpng ruta, lynx, bits, literal, bytes, lineas..." (deco.c, lnx_spr_lee/lnx_spr_hace).
 *  5. Fotos, lo que sono (WAV) y cobertura.txt. */
#include "deco.h"
#include "deco_int.h"
#include "lynx.h"

#define CUADROS   1800
#define EXPLORA_CUADROS 7200
#define TRAMO     240
#define RAMAS     12
#define QUIETOS   10
#define UNIDAD    0x10000u
#define NADA      0xFFFFFFFFu
#define FOTOS     4
#define SEG_MAX   4096
#define SPR_MAX   2048
#define HASH      (1u << 18)

/* ---------------------------------------------------------------- los datos de un sprite (como los lee Suzy) */
struct lsr { const uint8_t *d; uint32_t n, pos; uint32_t sr; int nsr; int quedan; };
static uint32_t lbits(struct lsr *s, int n)
{
    if (s->quedan <= n) return 0;
    if (s->nsr < n) { s->sr = (s->sr << 8) | (s->pos < s->n ? s->d[s->pos] : 0); s->pos++; s->nsr += 8; }
    uint32_t r = (s->sr >> (s->nsr - n)) & ((1u << n) - 1);
    s->nsr -= n; s->quedan -= n;
    return r;
}
/* una linea: sus puntos (los valores de 0 a 2^bpp - 1, sin la paleta). Devuelve cuantos */
static int linea_lee(const uint8_t *d, uint32_t n, uint32_t off, int bpp, int lit, uint8_t *px, int cap)
{
    struct lsr s; s.d = d; s.n = n; s.pos = 1; s.sr = 0; s.nsr = 0; s.quedan = (int)(off - 1) * 8;
    int k = 0, rep = 0, tipo = lit ? 0 : 2, guarda = 4096;           /* 0 literal (sin paquetes), 1 paquete literal, 2 repetido */
    uint32_t v = 0;
    if (lit) rep = (int)((off - 1) * 8) / bpp;
    while (guarda--) {
        if (!rep) {
            if (lit) break;
            tipo = lbits(&s, 1) ? 1 : 2;
            if (tipo == 1) rep = (int)lbits(&s, 4) + 1;
            else { rep = (int)lbits(&s, 4); if (!rep) break; v = lbits(&s, bpp); rep++; }
        }
        rep--;
        if (tipo == 0) { uint32_t p = lbits(&s, bpp); if (!rep && !p) break; v = p; }
        else if (tipo == 1) v = lbits(&s, bpp);
        if (k >= cap) return -1;
        px[k++] = (uint8_t)v;
    }
    return k;
}
int lnx_spr_lee(const uint8_t *d, uint32_t n, int bpp, int lit, uint8_t *px, uint32_t ancho_max, uint32_t lineas_max, uint32_t *w, uint32_t *h, int *nq, uint32_t *lq, uint32_t *bytes)
{
    uint32_t pos = 0, fila = 0, ww = 0; int q = 0;
    lq[0] = lq[1] = lq[2] = lq[3] = 0;
    for (;;) {
        if (pos >= n) return -1;
        uint32_t off = d[pos];
        if (off == 0) { pos++; q++; break; }
        if (off == 1) { pos++; q++; if (q >= 4) break; continue; }
        if (pos + off > n || fila >= lineas_max) return -1;
        uint8_t tmp[1024]; int k = linea_lee(d + pos, n - pos, off, bpp, lit, tmp, (int)sizeof tmp);
        if (k < 0 || (uint32_t)k > ancho_max) return -1;
        for (int i = 0; i < k; i++) px[fila * ancho_max + (uint32_t)i] = tmp[i];
        for (uint32_t i = (uint32_t)k; i < ancho_max; i++) px[fila * ancho_max + i] = 0xFF;   /* fuera de la linea */
        if ((uint32_t)k > ww) ww = (uint32_t)k;
        lq[q]++; fila++; pos += off;
    }
    *w = ww; *h = fila; *nq = q; *bytes = pos;
    return fila ? 0 : -1;
}
/* los bits, del mas alto al mas bajo */
struct lsw { uint8_t *o; uint32_t cap, nb; };
static void lpon(struct lsw *s, uint32_t v, int n) { for (int i = n - 1; i >= 0; i--) { uint32_t b = s->nb++; if (b / 8 < s->cap) { if (!(b & 7)) s->o[b / 8] = 0; if (v >> i & 1) s->o[b / 8] |= (uint8_t)(0x80 >> (b & 7)); } } }
static int iguales(const uint8_t *a, int na, const uint8_t *b, int nb, int lit)
{
    if (lit) { while (na && !a[na - 1]) na--; while (nb && !b[nb - 1]) nb--; }
    if (na != nb) return 0;
    for (int i = 0; i < na; i++) if (a[i] != b[i]) return 0;
    return 1;
}
/* una linea a bytes (con su primer byte, el largo): la forma mas corta que Suzy lee igual. Devuelve los bytes o -1 */
static int linea_hace(const uint8_t *px, int k, int bpp, int lit, uint8_t *o, int cap)
{
    uint8_t datos[300]; struct lsw s = { datos, sizeof datos, 0 };
    if (lit) { for (int i = 0; i < k; i++) lpon(&s, px[i], bpp); }
    else {
        int i = 0;
        while (i < k) {
            int r = 1; while (i + r < k && r < 16 && px[i + r] == px[i]) r++;
            if (r >= 3) { lpon(&s, 0, 1); lpon(&s, (uint32_t)(r - 1), 4); lpon(&s, px[i], bpp); i += r; continue; }
            int j = i, c = 0;
            while (j < k && c < 16) { int rr = 1; while (j + rr < k && rr < 3 && px[j + rr] == px[j]) rr++; if (rr >= 3 && c) break; j++; c++; }
            lpon(&s, 1, 1); lpon(&s, (uint32_t)(c - 1), 4);
            for (int z = 0; z < c; z++) lpon(&s, px[i + z], bpp);
            i += c;
        }
        lpon(&s, 0, 5);
    }
    for (uint32_t b = (s.nb + 7) / 8; b <= (s.nb + 7) / 8 + 2 && b + 1 <= 255 && (int)b + 1 <= cap; b++) {
        o[0] = (uint8_t)(b + 1);
        for (uint32_t i = 0; i < b; i++) o[1 + i] = i < (s.nb + 7) / 8 && i < sizeof datos ? datos[i] : 0;
        uint8_t t[1024]; int kk = linea_lee(o, b + 1, b + 1, bpp, lit, t, (int)sizeof t);
        if (kk >= 0 && iguales(t, kk, px, k, lit)) return (int)b + 1;
    }
    return -1;
}
int lnx_spr_hace(const uint8_t *px, uint32_t w, uint32_t h, int bpp, int lit, int nq, const uint32_t *lq, uint8_t *o, uint32_t cap)
{
    uint32_t pos = 0, fila = 0;
    for (int q = 0; q < nq; q++) {
        for (uint32_t l = 0; l < lq[q]; l++, fila++) {
            if (fila >= h) return -1;
            const uint8_t *p = px + fila * w; int k = (int)w;
            while (k && p[k - 1] == 0xFF) k--;
            if (!lit) while (k && !p[k - 1]) k--;
            int b = linea_hace(p, k, bpp, lit, o + pos, (int)(cap - pos));
            if (b < 0) return -1;
            pos += (uint32_t)b;
        }
        if (pos >= cap) return -1;
        o[pos++] = q == nq - 1 ? 0 : 1;
    }
    return (int)pos;
}

/* ---------------------------------------------------------------- la captura */
struct seg { uint32_t off, len; uint16_t ram; };
struct spr { uint32_t off; uint8_t ctl0, ctl1; };
struct foto { uint32_t *px; int w, h; };
struct cap {
    struct lynx *s; const uint8_t *rom; uint32_t n, cab; const uint8_t *cart; uint32_t cn;
    uint8_t *leido; uint32_t *leido_t, seq;
    uint32_t *hcab, *hsig;                                              /* las posiciones del cartucho por sus 4 primeros bytes */
    int32_t *mseg; uint32_t *fallo;                                     /* por direccion de la RAM */
    struct seg *seg; uint32_t nseg;
    uint8_t *ejec, *ini_b; int32_t *segde;
    struct spr *spr; uint32_t nspr;
    struct foto foto[FOTOS]; uint32_t nfotos;
    int16_t *wav; uint32_t nwav, capwav;
    uint32_t nejec, ejec_base, cuadros_expl, tramos, tramos_nuevos, ramas;
    uint32_t estaticos, tablas, entradas, sin_trozo;
    uint8_t *tabw;
    uint8_t sinv[65536 / 8];                                            /* las direcciones ejecutadas que no salen de un trozo */
};
static int bit(const uint8_t *m, uint32_t i) { return m[i >> 3] >> (i & 7) & 1; }
static void pon_bit(uint8_t *m, uint32_t i) { m[i >> 3] |= (uint8_t)(1u << (i & 7)); }
static void quita_bit(uint8_t *m, uint32_t i) { m[i >> 3] &= (uint8_t)~(1u << (i & 7)); }
static uint32_t h4(const uint8_t *p) { return ((uint32_t)p[0] << 24 ^ (uint32_t)p[1] << 16 ^ (uint32_t)p[2] << 8 ^ p[3]) * 2654435761u >> 14; }
static void cart_leido(void *ctx, uint32_t off) { struct cap *c = (struct cap *)ctx; if (off < c->cn) { pon_bit(c->leido, off); c->leido_t[off] = ++c->seq; } }
static int seg_vale(const struct cap *c, int32_t s, uint16_t a)
{
    if (s < 0) return 0;
    const struct seg *g = &c->seg[s];
    uint32_t d = (uint16_t)(a - g->ram);
    return d < g->len && c->s->ram[a] == c->cart[g->off + d];
}
/* de donde salen los bytes de la RAM en a: el trozo del cartucho que coincide (lo leido mas reciente) */
static int32_t busca_trozo(struct cap *c, uint16_t a)
{
    const uint8_t *r = c->s->ram;
    uint32_t lim = 0xFC00u - a; if (lim > 12) lim = 12;
    if (lim < 4 || c->fallo[a] == c->seq + 1) return -1;
    uint32_t mejor = NADA, mt = 0, vistos = 0;
    for (uint32_t p = c->hcab[h4(r + a)]; p && vistos < 4096; p = c->hsig[p - 1], vistos++) {
        uint32_t o = p - 1;
        if (!bit(c->leido, o) || o + lim > c->cn) continue;
        uint32_t k = 0; while (k < lim && c->cart[o + k] == r[a + k] && bit(c->leido, o + k)) k++;
        if (k < lim) continue;
        if (c->leido_t[o] > mt) { mt = c->leido_t[o]; mejor = o; }
    }
    if (mejor == NADA) { c->fallo[a] = c->seq + 1; return -1; }
    uint32_t lo = mejor, ra = a, hi = mejor, rb = a;
    while (lo > 0 && ra > 0 && bit(c->leido, lo - 1) && c->cart[lo - 1] == r[ra - 1]) { lo--; ra--; }
    while (hi < c->cn && rb < 0xFC00u && bit(c->leido, hi) && c->cart[hi] == r[rb]) { hi++; rb++; }
    for (uint32_t i = 0; i < c->nseg; i++) {                            /* el mismo, o uno que lo contiene */
        struct seg *g = &c->seg[i];
        if ((uint32_t)g->ram - g->off == ra - lo && g->off <= lo && g->off + g->len >= hi) { for (uint32_t x = ra; x < rb; x++) c->mseg[x] = (int32_t)i; return (int32_t)i; }
    }
    if (c->nseg >= SEG_MAX) return -1;
    struct seg *g = &c->seg[c->nseg]; g->off = lo; g->len = hi - lo; g->ram = (uint16_t)ra;
    for (uint32_t x = ra; x < rb; x++) c->mseg[x] = (int32_t)c->nseg;
    return (int32_t)c->nseg++;
}
static uint32_t off_de(struct cap *c, uint16_t a)
{
    if (a >= 0xFC00) return NADA;
    int32_t s = c->mseg[a];
    if (!seg_vale(c, s, a)) s = busca_trozo(c, a);
    if (s < 0) return NADA;
    return c->seg[s].off + (uint16_t)(a - c->seg[s].ram);
}
static void traza(void *ctx, uint16_t pc)
{
    struct cap *c = (struct cap *)ctx;
    if (pc >= 0xFC00) return;
    int32_t s = c->mseg[pc];
    if (!seg_vale(c, s, pc)) { s = busca_trozo(c, pc); if (s < 0) { if (!bit(c->sinv, pc)) { pon_bit(c->sinv, pc); c->sin_trozo++; } return; } }
    uint32_t o = c->seg[s].off + (uint16_t)(pc - c->seg[s].ram);
    if (bit(c->ini_b, o)) return;
    pon_bit(c->ini_b, o); c->nejec++; c->segde[o] = s;
    char t[64]; uint16_t de; int fl;
    int l = c02_dis(c->cart + o, c->cn - o, pc, t, sizeof t, 0, 0, &de, &fl); if (l < 1) l = 1;
    for (int k = 0; k < l && o + (uint32_t)k < c->cn; k++) pon_bit(c->ejec, o + (uint32_t)k);
}
static void sprite(void *ctx, uint16_t dir, uint8_t c0, uint8_t c1)
{
    struct cap *c = (struct cap *)ctx;
    if (c->nspr >= SPR_MAX) return;
    uint32_t o = off_de(c, dir);
    if (o == NADA) return;
    for (uint32_t i = 0; i < c->nspr; i++) if (c->spr[i].off == o) return;
    c->spr[c->nspr].off = o; c->spr[c->nspr].ctl0 = c0; c->spr[c->nspr].ctl1 = c1; c->nspr++;
}

/* ---------------------------------------------------------------- jugar */
static uint16_t mando(uint32_t f)
{
    if (f < 120) return 0;
    uint32_t k = f - 120; uint16_t b = 0;
    if ((k < 600 && k % 120 < 6) || k % 400 < 6) b |= LX_A;
    if (k > 200 && k % 37 < 4) b |= LX_A;
    if (k > 300 && k % 89 < 3) b |= LX_B;
    if (k > 240) { uint32_t m = (k / 30) % 8; b |= (uint16_t)(m < 4 ? LX_DCHA : m == 4 ? LX_ARRIBA : m == 5 ? LX_IZQ : m == 6 ? LX_ABAJO : 0); }
    return b;
}
static void foto(struct cap *c)
{
    if (c->nfotos >= FOTOS) return;
    int w, h; const uint32_t *p = lynx_imagen(c->s, &w, &h);
    uint32_t *px = (uint32_t *)deco_alloc((uint32_t)(w * h) * 4); if (!px) return;
    for (int i = 0; i < w * h; i++) px[i] = 0xFF000000u | p[i];
    c->foto[c->nfotos].px = px; c->foto[c->nfotos].w = w; c->foto[c->nfotos].h = h; c->nfotos++;
}
static uint32_t azar(uint32_t *s) { uint32_t x = *s; x ^= x << 13; x ^= x >> 17; x ^= x << 5; return *s = x ? x : 0x2545F491u; }
static const uint16_t COMBOS[] = { 0, LX_A, LX_B, LX_OP1, LX_OP2, LX_PAUSA, LX_ARRIBA, LX_ABAJO, LX_IZQ, LX_DCHA, LX_DCHA | LX_A, LX_IZQ | LX_A, LX_ARRIBA | LX_B, LX_A | LX_B, LX_A, LX_DCHA };
static int explora(struct cap *c, const struct deco_es *es)
{
    struct lynx *s = c->s;
    uint32_t tam = lynx_estado_tam();
    uint8_t *est[RAMAS]; uint32_t pts[RAMAS], usos[RAMAS]; int k_n = 0;
    est[0] = (uint8_t *)deco_alloc(tam); uint8_t *hall = (uint8_t *)deco_alloc(tam);
    if (!est[0] || !hall) { if (est[0]) deco_free(est[0]); if (hall) deco_free(hall); return 0; }
    if (!lynx_estado_guarda(s, est[0], tam)) { deco_free(est[0]); deco_free(hall); return 0; }
    pts[0] = 1; usos[0] = 0; k_n = 1;
    int ult = 0;
    uint32_t sem = 0x9E3779B9u ^ c->n ^ (uint32_t)c->rom[c->n / 2] << 8, quietos = 0;
    int16_t tmp[2048];
    while (c->cuadros_expl + TRAMO <= EXPLORA_CUADROS && quietos < QUIETOS) {
        if (es->cancela && es->cancela(es->ctx)) { for (int i = 0; i < k_n; i++) deco_free(est[i]); deco_free(hall); return DECO_E_CANCELA; }
        if (es->fase) es->fase(es->ctx, DECO_F_JUEGA, (int)((CUADROS + c->cuadros_expl) * 100 / (CUADROS + EXPLORA_CUADROS)));
        int k = 0;
        for (int i = 1; i < k_n; i++) if ((uint64_t)pts[i] * (usos[k] + 1) > (uint64_t)pts[k] * (usos[i] + 1)) k = i;
        if (c->tramos & 1) k = ult;
        if (lynx_estado_carga(s, est[k], tam)) break;
        usos[k]++;
        uint32_t antes = c->nejec, visto = c->nejec, dura = 0; uint16_t bot = 0; int hay = 0;
        for (uint32_t f = 0; f < TRAMO; f++) {
            if (!dura) { uint32_t r = azar(&sem); dura = 4 + r % 28; bot = COMBOS[(r >> 8) % (sizeof COMBOS / sizeof COMBOS[0])]; }
            dura--;
            s->botones = bot; lynx_cuadro(s);
            while (lynx_saca(s, tmp, 1024) > 0) { }
            if (c->nejec != visto) { visto = c->nejec; hay = lynx_estado_guarda(s, hall, tam) != 0; }
        }
        c->cuadros_expl += TRAMO; c->tramos++;
        uint32_t nuevos = c->nejec - antes;
        if (!nuevos) { quietos++; continue; }
        quietos = 0; c->tramos_nuevos++; pts[k] += nuevos;
        int sl = k_n;
        if (k_n < RAMAS) { est[k_n] = (uint8_t *)deco_alloc(tam); if (est[k_n]) k_n++; else sl = -1; }
        else { sl = -1; for (int i = 0; i < k_n; i++) if (i != k && (sl < 0 || (uint64_t)pts[i] * (usos[sl] + 1) < (uint64_t)pts[sl] * (usos[i] + 1))) sl = i; }
        if (sl >= 0 && hay) { uint8_t *x = est[sl]; est[sl] = hall; hall = x; pts[sl] = nuevos; usos[sl] = 0; c->ramas++; ult = sl; }
        else if (sl == k_n - 1 && sl > 0 && !hay) deco_free(est[--k_n]);
    }
    for (int i = 0; i < k_n; i++) deco_free(est[i]);
    deco_free(hall);
    return 0;
}
static int juega(struct cap *c, const struct deco_es *es)
{
    struct lynx *s = c->s;
    if (lynx_carga(s, c->rom, c->n, "deco")) return DECO_E_ROM;
    lynx_pon_salida(s, 44100);
    s->deco_traza = traza; s->deco_cart = cart_leido; s->deco_spr = sprite; s->deco_ctx = c;
    lynx_reinicia(s);                                                   /* otra vez, ya con los avisos: el cargador cifrado tambien se lee */
    lynx_pon_salida(s, 44100);
    int16_t tmp[4096];
    for (uint32_t f = 0; f < CUADROS; f++) {
        if (es->cancela && es->cancela(es->ctx)) return DECO_E_CANCELA;
        if (es->fase && f % 60 == 0) es->fase(es->ctx, DECO_F_JUEGA, (int)(f * 100 / (CUADROS + EXPLORA_CUADROS)));
        s->botones = mando(f); lynx_cuadro(s);
        if (f == 300 || f == 700 || f == 1200 || f == 1790) foto(c);
        for (;;) {
            int k = lynx_saca(s, tmp, 2048); if (k <= 0) break;
            if (c->nwav + (uint32_t)k > c->capwav) {
                uint32_t nc = c->capwav ? c->capwav * 2 : 44100 * 4; while (nc < c->nwav + (uint32_t)k) nc *= 2;
                int16_t *w = (int16_t *)deco_alloc(nc * 4); if (!w) return DECO_E_MEMORIA;
                if (c->wav) { dmov(w, c->wav, c->nwav * 4); deco_free(c->wav); }
                c->wav = w; c->capwav = nc;
            }
            dmov(c->wav + c->nwav * 2, tmp, (uint32_t)k * 4); c->nwav += (uint32_t)k;
        }
    }
    c->ejec_base = c->nejec;
    int x = explora(c, es);
    s->deco_traza = 0; s->deco_cart = 0; s->deco_spr = 0;
    return x;
}

/* ---------------------------------------------------------------- los trozos, ya sin solaparse */
struct trozo { uint32_t off, len; uint16_t ram; };
static uint32_t pon_trozos(struct cap *c, struct trozo *t, uint32_t max)
{
    /* los que tienen algo ejecutado o un sprite primero; los demas, si caben */
    uint32_t nt = 0;
    for (int pasada = 0; pasada < 2; pasada++)
        for (uint32_t i = 0; i < c->nseg && nt < max; i++) {
            const struct seg *g = &c->seg[i]; int util = 0;
            for (uint32_t k = 0; k < g->len && !util; k++) if (bit(c->ini_b, g->off + k) && c->segde[g->off + k] == (int32_t)i) util = 1;
            for (uint32_t k = 0; k < c->nspr && !util; k++) if (c->spr[k].off >= g->off && c->spr[k].off < g->off + g->len) util = 1;
            if (util != !pasada) continue;
            uint32_t lo = g->off, hi = g->off + g->len;
            for (uint32_t j = 0; j < nt && lo < hi; j++) {                 /* recorta lo que ya es de otro */
                uint32_t a = t[j].off, b = t[j].off + t[j].len;
                if (b <= lo || a >= hi) continue;
                if (a <= lo) lo = b < hi ? b : hi; else hi = a;
            }
            if (hi <= lo) continue;
            t[nt].off = lo; t[nt].len = hi - lo; t[nt].ram = (uint16_t)(g->ram + (lo - g->off)); nt++;
        }
    for (uint32_t a = 1; a < nt; a++) { struct trozo x = t[a]; uint32_t b = a; while (b > 0 && t[b - 1].off > x.off) { t[b] = t[b - 1]; b--; } t[b] = x; }
    return nt;
}
static int32_t trozo_de(const struct trozo *t, uint32_t nt, uint32_t o)
{
    uint32_t a = 0, b = nt;
    while (a < b) { uint32_t m = (a + b) / 2; if (t[m].off + t[m].len <= o) a = m + 1; else b = m; }
    return a < nt && t[a].off <= o ? (int32_t)a : -1;
}

/* ---------------------------------------------------------------- seguir el codigo */
static int instr_ok(const struct cap *c, const struct trozo *t, uint32_t o, uint32_t fin, uint16_t *de, int *fl)
{
    if (o >= fin) return 0;
    char x[64]; uint8_t b[8]; const char *e = 0;
    uint16_t pc = (uint16_t)(t->ram + (o - t->off));
    int l = c02_dis(c->cart + o, fin - o, pc, x, sizeof x, 0, 0, de, fl);
    if (!l) return 0;
    int k = c02_ensambla(x, pc, 0, 0, b, &e);
    if (k != l) return 0;
    for (int i = 0; i < l; i++) if (b[i] != c->cart[o + (uint32_t)i]) return 0;
    return l;
}
struct mc { struct cap *c; const struct trozo *t; uint32_t nt; uint8_t *codigo, *dentro, *etiq, *en_rg, *mirado; uint32_t *pila, np, cap, pasos; };
static void empuja(struct mc *q, uint32_t o) { if (q->np < q->cap && o < q->c->cn && !bit(q->mirado, o)) q->pila[q->np++] = o; }
static uint32_t en_trozo(const struct trozo *t, uint16_t a) { uint32_t d = (uint16_t)(a - t->ram); return d < t->len && a >= t->ram ? t->off + d : NADA; }
static void traza_cod(struct mc *q, uint32_t o)
{
    struct cap *c = q->c;
    int32_t ti = trozo_de(q->t, q->nt, o); if (ti < 0) return;
    const struct trozo *t = &q->t[ti]; uint32_t fin = t->off + t->len;
    uint32_t arch = (o / UNIDAD + 1) * UNIDAD; if (fin > arch) fin = arch;   /* una instruccion no pasa de un archivo a otro */
    for (int k = 0; k < 4096 && q->pasos < 4000000; k++, q->pasos++) {
        if (o >= fin || bit(q->dentro, o) || bit(c->tabw, o) || bit(q->en_rg, o) || (k && bit(q->mirado, o))) break;
        uint16_t de = 0; int fl = 0;
        int l = instr_ok(c, t, o, fin, &de, &fl);
        if (!l) break;
        int choca = 0; for (int x = 0; x < l; x++) if (bit(q->en_rg, o + (uint32_t)x) || bit(c->tabw, o + (uint32_t)x) || (x && bit(q->codigo, o + (uint32_t)x))) choca = 1;
        if (choca) break;
        if (c->cart[o] == 0x00 && !bit(c->ini_b, o)) break;            /* brk: casi siempre son datos */
        if (!bit(q->codigo, o) && !bit(c->ini_b, o)) c->estaticos++;
        pon_bit(q->codigo, o); pon_bit(q->mirado, o);
        for (int x = 1; x < l; x++) pon_bit(q->dentro, o + (uint32_t)x);
        if (fl == DECO_FL_SALTO || fl == DECO_FL_SI || fl == DECO_FL_LLAMA) { uint32_t d = en_trozo(t, de); if (d != NADA) { pon_bit(q->etiq, d); empuja(q, d); } }
        if (c->cart[o] == 0x7C && l == 3) {                            /* jmp ($1234,x): una tabla de direcciones del mismo trozo */
            uint32_t s0 = en_trozo(t, (uint16_t)(c->cart[o + 1] | c->cart[o + 2] << 8)), k2 = 0;
            if (s0 != NADA) {
                for (uint32_t s = s0; k2 < 128 && s + 2 <= fin; k2++, s += 2) {
                    if (bit(q->codigo, s) || bit(q->codigo, s + 1) || bit(c->ini_b, s) || bit(q->en_rg, s) || bit(c->tabw, s)) break;
                    uint32_t d = en_trozo(t, (uint16_t)(c->cart[s] | c->cart[s + 1] << 8));
                    if (d == NADA || bit(q->en_rg, d) || bit(c->tabw, d) || (d >= s0 && d < s + 2)) break;
                    if (!bit(c->ini_b, d) && !bit(q->codigo, d)) { uint16_t dd; int ff; if (!instr_ok(c, t, d, fin, &dd, &ff) || c->cart[d] == 0x00) break; }
                }
                if (k2 >= 2) {
                    for (uint32_t i = 0; i < k2; i++) { uint32_t s = s0 + i * 2, d = en_trozo(t, (uint16_t)(c->cart[s] | c->cart[s + 1] << 8)); pon_bit(c->tabw, s); pon_bit(q->etiq, d); empuja(q, d); }
                    pon_bit(q->etiq, s0); c->tablas++; c->entradas += k2;
                }
            }
        }
        if (fl == DECO_FL_SALTO || fl == DECO_FL_FIN) break;
        o += (uint32_t)l;
    }
}
struct region { uint32_t off, len, ancho, alto; int bpp, lit, nq; uint32_t lq[4]; char archivo[40]; int sidecar; };
static void marca_codigo(struct cap *c, const struct trozo *t, uint32_t nt, const struct region *rg, uint32_t nr, uint8_t *codigo, uint8_t *etiq)
{
    uint32_t nb = c->cn / 8 + 1;
    struct mc q; dzero(&q, sizeof q); q.c = c; q.t = t; q.nt = nt; q.codigo = codigo; q.dentro = codigo + nb; q.etiq = etiq; q.cap = 65536;
    q.en_rg = (uint8_t *)deco_alloc(nb); q.mirado = (uint8_t *)deco_alloc(nb); q.pila = (uint32_t *)deco_alloc(q.cap * 4);
    if (!c->tabw) c->tabw = (uint8_t *)deco_alloc(nb);
    c->estaticos = c->tablas = c->entradas = 0;
    if (q.en_rg && q.mirado && q.pila && c->tabw) {
        dzero(q.en_rg, nb); dzero(q.mirado, nb); dzero(c->tabw, nb);
        for (uint32_t i = 0; i < nr; i++) for (uint32_t k = 0; k < rg[i].len; k++) pon_bit(q.en_rg, rg[i].off + k);
        for (uint32_t o = 0; o < c->cn; o++) if (bit(c->ini_b, o) && !bit(q.en_rg, o) && !bit(q.mirado, o) && trozo_de(t, nt, o) >= 0) {
            traza_cod(&q, o); while (q.np) { uint32_t x = q.pila[--q.np]; if (!bit(q.mirado, x)) traza_cod(&q, x); } }
    }
    if (q.pila) deco_free(q.pila);
    if (q.en_rg) deco_free(q.en_rg);
    if (q.mirado) deco_free(q.mirado);
}

/* ---------------------------------------------------------------- los sprites en PNG */
static const uint32_t *grises(int bpp) { static uint32_t g[4][16]; int nc = 1 << bpp; for (int i = 0; i < nc; i++) { uint32_t v = (uint32_t)(255 - i * 255 / (nc - 1)); g[bpp - 1][i] = 0xFF000000u | v << 16 | v << 8 | v; } return g[bpp - 1]; }
uint32_t lnx_gris(int bpp, int v) { return v == 0xFF ? 0xFFFF00FFu : grises(bpp)[v]; }
static uint32_t busca_sprites(struct cap *c, const struct trozo *t, uint32_t nt, struct region *rg, uint32_t maxr)
{
    uint32_t nr = 0;
    uint8_t *px = (uint8_t *)deco_alloc(512 * 512);
    if (!px) return 0;
    for (uint32_t i = 0; i < c->nspr && nr < maxr; i++) {
        uint32_t o = c->spr[i].off; int32_t ti = trozo_de(t, nt, o);
        if (ti < 0) continue;
        uint32_t fin = t[ti].off + t[ti].len, arch = (o / UNIDAD + 1) * UNIDAD; if (fin > arch) fin = arch;
        int bpp = ((c->spr[i].ctl0 >> 6) & 3) + 1, lit = (c->spr[i].ctl1 & 0x80) != 0, nq; uint32_t w, h, lq[4], by;
        if (lnx_spr_lee(c->cart + o, fin - o, bpp, lit, px, 512, 512, &w, &h, &nq, lq, &by)) continue;
        if (!w || by < 3) continue;
        int mal = 0;
        for (uint32_t k = 0; k < by && !mal; k++) if (bit(c->ejec, o + k)) mal = 1;
        for (uint32_t k = 0; k < nr && !mal; k++) if (o < rg[k].off + rg[k].len && rg[k].off < o + by) mal = 1;
        if (mal) continue;
        struct region *r = &rg[nr++]; r->off = o; r->len = by; r->ancho = w; r->alto = h; r->bpp = bpp; r->lit = lit; r->nq = nq;
        for (int k = 0; k < 4; k++) r->lq[k] = lq[k];
        struct tx tt; dzero(&tt, sizeof tt); tx_pon(&tt, "tiles/sprite_"); tx_hex(&tt, o + c->cab, 5); tx_pon(&tt, ".png"); dcp(r->archivo, tt.d ? tt.d : "", sizeof r->archivo); tx_libera(&tt);
        /* si la forma corta de SOMA no da los mismos bytes, se guardan los de verdad al lado (X.bin) */
        uint8_t *re = (uint8_t *)deco_alloc(by + 16); int k = re ? lnx_spr_hace(px, 512, h, bpp, lit, nq, lq, re, by + 16) : -1;
        int ig = k == (int)by; for (uint32_t z = 0; ig && z < by; z++) if (re[z] != c->cart[o + z]) ig = 0;
        r->sidecar = !ig;
        if (re) deco_free(re);
    }
    deco_free(px);
    for (uint32_t a = 1; a < nr; a++) { struct region x = rg[a]; uint32_t b = a; while (b > 0 && rg[b - 1].off > x.off) { rg[b] = rg[b - 1]; b--; } rg[b] = x; }
    return nr;
}

/* ---------------------------------------------------------------- el codigo */
struct gen { struct cap *c; const struct trozo *t; uint32_t ti; const uint8_t *etiq; int intento; char nom[24]; };
static void nombre_etiq(char *o, uint32_t ti, uint16_t a)
{
    struct tx t; dzero(&t, sizeof t);
    tx_c(&t, 'L'); tx_hex(&t, ti, ti > 0xFF ? 3 : 2); tx_c(&t, '_'); tx_hex(&t, a, 4);
    dcp(o, t.d ? t.d : "L", 24); tx_libera(&t);
}
static const char *etiqueta(void *ctx, uint16_t d)
{
    struct gen *gn = (struct gen *)ctx;
    if (gn->intento || !gn->t) return 0;
    uint32_t o = en_trozo(gn->t, d);
    if (o == NADA || !bit(gn->etiq, o)) return 0;
    nombre_etiq(gn->nom, gn->ti, d);
    return gn->nom;
}
enum { COB_CODIGO, COB_TABLA, COB_GRAF, COB_DATOS, COB_N };
static void pct(struct tx *t, uint32_t a, uint32_t b)
{
    uint32_t p = b ? (uint32_t)((uint64_t)a * 1000 / b) : 0;
    tx_c(t, ' '); if (p < 1000) tx_c(t, ' '); if (p < 100) tx_c(t, ' ');
    tx_num(t, p / 10); tx_c(t, ','); tx_num(t, p % 10); tx_c(t, '%');
}
static void dato_linea(struct tx *t, const uint8_t *p, uint32_t n) { tx_pon(t, "    db "); for (uint32_t i = 0; i < n; i++) { if (i) tx_pon(t, ", "); tx_c(t, '$'); tx_hex(t, p[i], 2); } tx_c(t, '\n'); }
static int cobertura(struct cap *c, struct mfs *m, const uint32_t *cob, uint32_t nu, const struct trozo *t, uint32_t nt)
{
    struct tx x; dzero(&x, sizeof x);
    uint32_t tot[COB_N] = { 0 }, ej = 0, n = c->cn, le = 0;
    for (uint32_t u = 0; u < nu; u++) for (int k = 0; k < COB_N; k++) tot[k] += cob[u * COB_N + k];
    for (uint32_t i = 0; i < n; i++) { if (bit(c->ejec, i)) ej++; if (bit(c->leido, i)) le++; }
    tx_pon(&x, "# cobertura.txt: cu\303\241nto del cartucho ha entendido el Deconstructor de SOMA\n\n");
    tx_pon(&x, "c\303\263mo se jug\303\263:\n  30 segundos con los botones a ratos (1.800 cuadros)\n");
    tx_pon(&x, "  y despu\303\251s, explorando por ramas: "); tx_num(&x, c->cuadros_expl); tx_pon(&x, " cuadros en "); tx_num(&x, c->tramos);
    tx_pon(&x, " tramos de 4 s; "); tx_num(&x, c->tramos_nuevos); tx_pon(&x, " dieron c\303\263digo nuevo y de ellos salieron "); tx_num(&x, c->ramas);
    tx_pon(&x, " ramas (partidas guardadas)\n");
    tx_pon(&x, "  instrucciones ejecutadas que salen del cartucho: "); tx_num(&x, c->nejec); tx_pon(&x, " ("); tx_num(&x, c->ejec_base); tx_pon(&x, " en los 30 segundos y ");
    tx_num(&x, c->nejec - c->ejec_base); tx_pon(&x, " m\303\241s explorando)\n");
    tx_pon(&x, "  direcciones de la RAM ejecutadas con algo que no est\303\241 tal cual en el cartucho (descifrado, descomprimido o hecho ah\303\255): "); tx_num(&x, c->sin_trozo); tx_c(&x, '\n');
    tx_pon(&x, "  le\303\255do del cartucho: "); tx_num(&x, le); tx_pon(&x, " bytes; trozos copiados tal cual a la RAM: "); tx_num(&x, nt); tx_pon(&x, "\n\n");
    tx_pon(&x, "lo que se sigui\303\263 sin ejecutarlo:\n");
    tx_pon(&x, "  instrucciones encontradas siguiendo el c\303\263digo: "); tx_num(&x, c->estaticos); tx_c(&x, '\n');
    tx_pon(&x, "  tablas de saltos (jmp ($1234,x)): "); tx_num(&x, c->tablas); tx_pon(&x, "; "); tx_num(&x, c->entradas); tx_pon(&x, " entradas en total\n\n");
    tx_pon(&x, "en todo el cartucho ("); tx_num(&x, n); tx_pon(&x, " bytes, sin la cabecera del .lnx):\n");
    static const char *const NOM[COB_N] = { "c\303\263digo (instrucciones)", "tablas de saltos", "sprites (PNG editables)", "datos sin saber qu\303\251 son" };
    for (int k = 0; k < COB_N; k++) { tx_pon(&x, "  "); pct(&x, tot[k], n); tx_c(&x, ' '); tx_pon(&x, NOM[k]); tx_pon(&x, " ("); tx_num(&x, tot[k]); tx_pon(&x, " bytes)\n"); }
    tx_pon(&x, "  "); pct(&x, ej, n); tx_pon(&x, " se ejecut\303\263 al jugar\n\n");
    tx_pon(&x, "los trozos (d\303\263nde est\303\241n en el cartucho, cu\303\241ntos bytes y en qu\303\251 direcci\303\263n de la RAM se copian):\n");
    for (uint32_t i = 0; i < nt; i++) {
        tx_pon(&x, "  L"); tx_hex(&x, i, i > 0xFF ? 3 : 2); tx_pon(&x, ": $"); tx_hex(&x, t[i].off + c->cab, 5); tx_c(&x, ' '); tx_num(&x, t[i].len); tx_pon(&x, " bytes en $"); tx_hex(&x, t[i].ram, 4);
        uint32_t e = 0; for (uint32_t k = 0; k < t[i].len; k++) if (bit(c->ejec, t[i].off + k)) e++;
        tx_pon(&x, ", ejecutado"); pct(&x, e, t[i].len); tx_c(&x, '\n');
    }
    return mfs_texto(m, "cobertura.txt", &x) ? -1 : 0;
}
static int hace_codigo(struct cap *c, const struct trozo *t, uint32_t nt, const struct region *rg, uint32_t nr, struct mfs *m, int intento, struct deco_res *r, struct tx *mapa)
{
    uint32_t nb = c->cn / 8 + 1, nu = (c->cn + UNIDAD - 1) / UNIDAD;
    uint8_t *codigo = (uint8_t *)deco_alloc(nb * 2), *etiq = (uint8_t *)deco_alloc(nb);
    uint32_t *cob = (uint32_t *)deco_alloc(nu * COB_N * 4);
    if (!codigo || !etiq || !cob) { if (codigo) deco_free(codigo); if (etiq) deco_free(etiq); if (cob) deco_free(cob); return DECO_E_MEMORIA; }
    dzero(codigo, nb * 2); dzero(etiq, nb); dzero(cob, nu * COB_N * 4);
    if (intento < 2) marca_codigo(c, t, nt, rg, nr, codigo, etiq);
    else if (c->tabw) dzero(c->tabw, nb);
    for (uint32_t o = 0; o < c->cn; o++) if (bit(etiq, o) && !bit(codigo, o) && !(c->tabw && bit(c->tabw, o))) quita_bit(etiq, o);
    /* la cabecera del .lnx */
    if (c->cab) {
        struct tx x; dzero(&x, sizeof x);
        tx_pon(&x, "; codigo/cabecera.asm: los 64 bytes de la cabecera del .lnx (no van al cartucho; los lee el emulador): \"LYNX\", los bytes\n");
        tx_pon(&x, "; de cada p\303\241gina de los dos bancos, la versi\303\263n, el nombre (32 bytes), el fabricante (16), el giro de la pantalla\n");
        tx_pon(&x, "; (0 nada, 1 a la izquierda, 2 a la derecha) y 5 de sobra.\n\n    rom $00000\n    org $0000\n");
        for (uint32_t i = 0; i < 64; i += 16) dato_linea(&x, c->rom + i, 16);
        if (mfs_texto(m, "codigo/cabecera.asm", &x)) { deco_free(codigo); deco_free(etiq); deco_free(cob); return DECO_E_MEMORIA; }
        tx_pon(mapa, "archivo codigo/cabecera.asm\n");
        r->codigo_archivos++;
    }
    uint32_t nbq = c->cn ? 256u - c->cart[0] : 0; if (nbq < 1 || nbq > 5) nbq = 1;
    uint32_t cif = 1 + nbq * 51;                                        /* el cargador cifrado: su primer byte y sus bloques */
    struct gen gn; dzero(&gn, sizeof gn); gn.c = c; gn.etiq = etiq; gn.intento = intento;
    uint32_t ir = 0;
    for (uint32_t u = 0; u < nu; u++) {
        uint32_t ini = u * UNIDAD, fin = ini + UNIDAD > c->cn ? c->cn : ini + UNIDAD;
        struct tx x; dzero(&x, sizeof x);
        tx_pon(&x, "; codigo/cart_"); tx_hex(&x, u, 2); tx_pon(&x, ".asm: el cartucho de $"); tx_hex(&x, ini + c->cab, 5); tx_pon(&x, " a $"); tx_hex(&x, fin - 1 + c->cab, 5);
        tx_pon(&x, " (en el archivo).\n; Hecho por el Deconstructor de SOMA. El Lynx copia el cartucho a la RAM: cada trozo que se copi\303\263 tal cual va con\n");
        tx_pon(&x, "; su direcci\303\263n (org) y lo que se ejecut\303\263 (y lo que se sigue de ah\303\255), como instrucciones del 65SC02; lo dem\303\241s, como\n");
        tx_pon(&x, "; datos (db). Las etiquetas (L03_0200) son destinos: trozo 3, direcci\303\263n $0200. Se puede editar: \302\253Reconstruir\302\273 lo monta.\n\n");
        tx_pon(&x, "    rom $"); tx_hex(&x, ini + c->cab, 5); tx_pon(&x, "\n");
        uint8_t pend[16]; uint32_t np = 0; int32_t tact = -2;
        while (ir < nr && rg[ir].off + rg[ir].len <= ini) ir++;
        for (uint32_t o = ini; o < fin; ) {
            int32_t ti = trozo_de(t, nt, o);
            if (ti != tact) {
                if (np) { dato_linea(&x, pend, np); r->datos += np; cob[u * COB_N + COB_DATOS] += np; np = 0; }
                if (ti >= 0) {
                    tx_pon(&x, "\n; el trozo L"); tx_hex(&x, (uint32_t)ti, ti > 0xFF ? 3 : 2); tx_pon(&x, ": "); tx_num(&x, t[ti].len); tx_pon(&x, " bytes que se copian a $"); tx_hex(&x, t[ti].ram, 4);
                    tx_pon(&x, "\n    rom $"); tx_hex(&x, o + c->cab, 5); tx_pon(&x, "\n    org $"); tx_hex(&x, (uint16_t)(t[ti].ram + (o - t[ti].off)), 4); tx_c(&x, '\n');
                } else if (tact >= 0) tx_pon(&x, "\n; (fuera de los trozos)\n");
                if (o == 0) tx_pon(&x, "; el cargador cifrado: lo descifra la consola al encender (RSA); no se puede cambiar. Descifrado, en codigo/cargador.txt\n");
                tact = ti;
            }
            uint32_t tfin = ti >= 0 ? t[ti].off + t[ti].len : fin; if (tfin > fin) tfin = fin;
            int en_rg = ir < nr && rg[ir].off == o;
            uint32_t sig = ir < nr && rg[ir].off < tfin ? rg[ir].off : tfin;
            if (ti < 0) { uint32_t pt = nt ? 0 : 0; (void)pt; for (uint32_t k = 0; k < nt; k++) if (t[k].off > o && t[k].off < sig) sig = t[k].off; }
            int tw = ti >= 0 && !en_rg && c->tabw && bit(c->tabw, o) && o + 2 <= sig;
            int l = 0; uint16_t de; int fl;
            if (ti >= 0 && !en_rg && !tw && bit(codigo, o)) { l = instr_ok(c, &t[ti], o, sig, &de, &fl); for (int z = 1; z < l; z++) if (c->tabw && bit(c->tabw, o + (uint32_t)z)) l = 0; }
            int lab = !intento && ti >= 0 && !en_rg && (l || tw) && bit(etiq, o);
            if ((en_rg || tw || l || np == 16 || o == cif) && np) { dato_linea(&x, pend, np); r->datos += np; cob[u * COB_N + COB_DATOS] += np; np = 0; }
            if (lab) { char e[24]; nombre_etiq(e, (uint32_t)ti, (uint16_t)(t[ti].ram + (o - t[ti].off))); tx_pon(&x, e); tx_pon(&x, ":\n"); }
            if (o == cif && cif < fin && ti < 0) tx_pon(&x, "; (aqu\303\255 acaba el cargador cifrado)\n");
            if (en_rg) {
                const struct region *g = &rg[ir];
                tx_pon(&x, "    incpng \""); tx_pon(&x, g->archivo); tx_pon(&x, "\", lynx, "); tx_num(&x, (uint32_t)g->bpp); tx_pon(&x, ", "); tx_num(&x, (uint32_t)g->lit);
                tx_pon(&x, ", "); tx_num(&x, g->len); for (int q = 0; q < g->nq; q++) { tx_pon(&x, ", "); tx_num(&x, g->lq[q]); }
                tx_pon(&x, "    ; un sprite"); if (g->sidecar) tx_pon(&x, " (sin cambios, salen sus bytes de verdad: el .bin de al lado)"); tx_c(&x, '\n');
                cob[u * COB_N + COB_GRAF] += g->len;
                o += g->len; ir++; continue;
            }
            if (tw) {
                uint16_t dd = (uint16_t)(c->cart[o] | c->cart[o + 1] << 8); uint32_t tt = en_trozo(&t[ti], dd);
                tx_pon(&x, "    dw ");
                if (!intento && tt != NADA && bit(etiq, tt)) { char e1[24]; nombre_etiq(e1, (uint32_t)ti, dd); tx_pon(&x, e1); } else { tx_c(&x, '$'); tx_hex(&x, dd, 4); }
                tx_pon(&x, "    ; tabla de saltos\n");
                cob[u * COB_N + COB_TABLA] += 2; o += 2; continue;
            }
            if (l) {
                char ins[96]; gn.t = &t[ti]; gn.ti = (uint32_t)ti;
                c02_dis(c->cart + o, sig - o, (uint16_t)(t[ti].ram + (o - t[ti].off)), ins, sizeof ins, etiqueta, &gn, &de, &fl);
                tx_pon(&x, "    "); tx_pon(&x, ins); tx_c(&x, '\n');
                cob[u * COB_N + COB_CODIGO] += (uint32_t)l;
                r->instrucciones++; o += (uint32_t)l; continue;
            }
            pend[np++] = c->cart[o]; o++;
            if (o == sig && np) { dato_linea(&x, pend, np); r->datos += np; cob[u * COB_N + COB_DATOS] += np; np = 0; }
        }
        if (np) { dato_linea(&x, pend, np); r->datos += np; cob[u * COB_N + COB_DATOS] += np; }
        char ruta[40]; struct tx rn; dzero(&rn, sizeof rn); tx_pon(&rn, "codigo/cart_"); tx_hex(&rn, u, 2); tx_pon(&rn, ".asm"); dcp(ruta, rn.d ? rn.d : "", sizeof ruta); tx_libera(&rn);
        if (mfs_texto(m, ruta, &x)) { deco_free(codigo); deco_free(etiq); deco_free(cob); return DECO_E_MEMORIA; }
        tx_pon(mapa, "archivo "); tx_pon(mapa, ruta); tx_c(mapa, '\n');
        r->codigo_archivos++;
    }
    int y = cobertura(c, m, cob, nu, t, nt);
    deco_free(codigo); deco_free(etiq); deco_free(cob);
    return y ? DECO_E_MEMORIA : 0;
}
/* el cargador cifrado, descifrado: para leerlo (no se monta) */
static int cargador(struct cap *c, struct mfs *m)
{
    if (c->cn < 52) return 0;
    uint32_t b = 256u - c->cart[0]; if (b < 1 || b > 5) b = 1;
    if (1 + b * 51 > c->cn) return 0;
    uint8_t cla[250]; lynx_descifra(c->cart + 1, cla, (int)b);
    struct tx x; dzero(&x, sizeof x);
    tx_pon(&x, "; codigo/cargador.txt: el primer cargador del cartucho, descifrado (solo para leer: no se monta). La consola lo descifra al\n");
    tx_pon(&x, "; encender con su clave p\303\272blica y lo pone en $0200; lee el resto del cartucho. Para cambiarlo har\303\255a falta la clave secreta.\n\n");
    for (uint32_t o = 0; o < b * 50; ) {
        char ins[96]; uint16_t de; int fl; uint16_t pc = (uint16_t)(0x200 + o);
        int l = c02_dis(cla + o, b * 50 - o, pc, ins, sizeof ins, 0, 0, &de, &fl);
        tx_c(&x, '$'); tx_hex(&x, pc, 4); tx_pon(&x, "    ");
        if (l) { tx_pon(&x, ins); o += (uint32_t)l; } else { tx_pon(&x, "db $"); tx_hex(&x, cla[o], 2); o++; }
        tx_c(&x, '\n');
    }
    return mfs_texto(m, "codigo/cargador.txt", &x) ? -1 : 0;
}

/* ---------------------------------------------------------------- el sonido: WAV por escenas */
static void le32(uint8_t *p, uint32_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); p[2] = (uint8_t)(v >> 16); p[3] = (uint8_t)(v >> 24); }
static int hace_wav(struct mfs *m, const char *ruta, const int16_t *s, uint32_t pares)
{
    uint32_t n = 44 + pares * 4; uint8_t *d = (uint8_t *)deco_alloc(n); if (!d) return -1;
    d[0] = 'R'; d[1] = 'I'; d[2] = 'F'; d[3] = 'F';
    le32(d + 4, n - 8); d[8] = 'W'; d[9] = 'A'; d[10] = 'V'; d[11] = 'E'; d[12] = 'f'; d[13] = 'm'; d[14] = 't'; d[15] = ' ';
    le32(d + 16, 16); d[20] = 1; d[21] = 0; d[22] = 2; d[23] = 0; le32(d + 24, 44100); le32(d + 28, 44100 * 4); d[32] = 4; d[33] = 0; d[34] = 16; d[35] = 0;
    d[36] = 'd'; d[37] = 'a'; d[38] = 't'; d[39] = 'a'; le32(d + 40, pares * 4);
    dmov(d + 44, s, pares * 4);
    return mfs_pon(m, ruta, d, n);
}
static uint32_t musica(struct cap *c, struct mfs *m)
{
    uint32_t win = 4410, nw = c->nwav / win, nesc = 0, i = 0;
    while (i < nw && nesc < 8) {
        while (i < nw) { int pico = 0; for (uint32_t k = i * win * 2; k < (i + 1) * win * 2; k++) { int v = c->wav[k] < 0 ? -c->wav[k] : c->wav[k]; if (v > pico) pico = v; } if (pico > 300) break; i++; }
        if (i >= nw) break;
        uint32_t a = i, sil = 0, z = i;
        while (i < nw && sil < 15) { int pico = 0; for (uint32_t k = i * win * 2; k < (i + 1) * win * 2; k++) { int v = c->wav[k] < 0 ? -c->wav[k] : c->wav[k]; if (v > pico) pico = v; } if (pico > 300) { sil = 0; z = i + 1; } else sil++; i++; }
        if (z - a < 20) continue;
        char r2[48]; struct tx t; dzero(&t, sizeof t);
        tx_pon(&t, "musica/escena_"); tx_num(&t, (nesc + 1) / 10); tx_num(&t, (nesc + 1) % 10); tx_pon(&t, ".wav");
        dcp(r2, t.d ? t.d : "", sizeof r2); tx_libera(&t);
        if (hace_wav(m, r2, c->wav + a * win * 2, (z - a) * win)) break;
        nesc++;
    }
    return nesc;
}

/* ---------------------------------------------------------------- todo */
static const char *const LEEME =
    "El Deconstructor de SOMA (Atari Lynx)\n"
    "=====================================\n\n"
    "Esta carpeta es un juego desmontado. Con ella se vuelve a montar el cartucho: en la ficha del juego, \302\253Reconstruir\302\273\n"
    "(o en la Terminal: megadrive reconstruye <juego>). Sin tocar nada, sale id\303\251ntico al original.\n\n"
    "El Lynx no ejecuta nada desde el cartucho: lo copia a la RAM. Por eso el c\303\263digo va por trozos: los bytes del cartucho que se\n"
    "copiaron tal cual, cada uno con la direcci\303\263n de la RAM donde acaba (org). Lo que el juego descomprime no est\303\241 tal cual.\n\n"
    "juego.txt      los datos del juego (la cabecera del .lnx: nombre, fabricante, giro) y su ficha\n"
    "mapa.txt       qu\303\251 hay en cada trozo y en qu\303\251 archivo. No lo cambies.\n"
    "codigo/        el programa en ensamblador del 65SC02 (como el 6502, con las del 65C02): cabecera.asm y un archivo por cada 64 KB\n"
    "               del cartucho. Lo que se ejecut\303\263 al jugar va como instrucciones; lo dem\303\241s, como datos (db). Se puede editar.\n"
    "               cargador.txt: el primer cargador, descifrado (va cifrado en el cartucho: solo para leer).\n"
    "tiles/         los sprites que pint\303\263 Suzy, en grises (un gris por cada color de la paleta del sprite; el rosa es fuera\n"
    "               de la l\303\255nea). Se pueden editar sin pasarse de los bytes que ten\303\255a: al montar, se vuelven a empaquetar.\n"
    "               Si hay un .bin al lado, son los bytes de verdad del sprite (se usan mientras el dibujo no cambie).\n"
    "fotos/         unas fotos de la pantalla mientras se jugaba (solo para ver).\n"
    "musica/        lo que son\303\263, por escenas, en WAV.\n"
    "cobertura.txt  cu\303\241nto del cartucho es c\303\263digo, tablas, sprites o datos, los trozos y c\303\263mo se explor\303\263.\n"
    "vista_previa.png  un vistazo.\n\n"
    "Solo con juegos que tengas derecho a desmontar: los libres, o los tuyos.\n";
static void libera_cap(struct cap *c)
{
    if (c->s) deco_free(c->s);
    if (c->leido) deco_free(c->leido);
    if (c->leido_t) deco_free(c->leido_t);
    if (c->hcab) deco_free(c->hcab);
    if (c->hsig) deco_free(c->hsig);
    if (c->mseg) deco_free(c->mseg);
    if (c->fallo) deco_free(c->fallo);
    if (c->seg) deco_free(c->seg);
    if (c->ejec) deco_free(c->ejec);
    if (c->ini_b) deco_free(c->ini_b);
    if (c->segde) deco_free(c->segde);
    if (c->spr) deco_free(c->spr);
    if (c->wav) deco_free(c->wav);
    if (c->tabw) deco_free(c->tabw);
    for (uint32_t i = 0; i < c->nfotos; i++) deco_free(c->foto[i].px);
}
void deco_lynx_suelta(void *cap) { struct cap *c = (struct cap *)cap; if (c) { libera_cap(c); deco_free(c); } }
static int es_lynx(const uint8_t *r, uint32_t n)
{
    if (n >= 64 + 256 && r[0] == 'L' && r[1] == 'Y' && r[2] == 'N' && r[3] == 'X') return 1;
    return n == (64u << 10) || n == (128u << 10) || n == (256u << 10) || n == (512u << 10);   /* sin cabecera: paginas de 256 a 2048 bytes */
}
int deco_lynx_deshace(const uint8_t *rom, uint32_t n, const char *nombre, const char *ficha, const struct deco_es *es,
                      struct mfs *m, struct deco_res *r, char *err, uint32_t cap_err, int intento, void **captura)
{
    if (!es_lynx(rom, n) || n > LYNX_ROM_MAX) { derr(err, cap_err, "Esto no es un cartucho del Lynx (.lnx, o un volcado .lyx de 64, 128, 256 o 512 KB).", "", ""); return DECO_E_ROM; }
    struct cap *c = (struct cap *)*captura;
    if (!c) {
        c = (struct cap *)deco_alloc((uint32_t)sizeof *c);
        if (!c) return DECO_E_MEMORIA;
        dzero(c, sizeof *c);
        c->rom = rom; c->n = n; c->cab = rom[0] == 'L' && rom[1] == 'Y' && rom[2] == 'N' && rom[3] == 'X' ? 64 : 0; c->cart = rom + c->cab; c->cn = n - c->cab;
        uint32_t cn = c->cn;
        c->s = (struct lynx *)deco_alloc((uint32_t)sizeof(struct lynx));
        c->leido = (uint8_t *)deco_alloc(cn / 8 + 1); c->leido_t = (uint32_t *)deco_alloc(cn * 4);
        c->hcab = (uint32_t *)deco_alloc(HASH * 4); c->hsig = (uint32_t *)deco_alloc(cn * 4);
        c->mseg = (int32_t *)deco_alloc(65536 * 4); c->fallo = (uint32_t *)deco_alloc(65536 * 4);
        c->seg = (struct seg *)deco_alloc(SEG_MAX * (uint32_t)sizeof(struct seg));
        c->ejec = (uint8_t *)deco_alloc(cn / 8 + 1); c->ini_b = (uint8_t *)deco_alloc(cn / 8 + 1); c->segde = (int32_t *)deco_alloc(cn * 4);
        c->spr = (struct spr *)deco_alloc(SPR_MAX * (uint32_t)sizeof(struct spr));
        if (!c->s || !c->leido || !c->leido_t || !c->hcab || !c->hsig || !c->mseg || !c->fallo || !c->seg || !c->ejec || !c->ini_b || !c->segde || !c->spr) { libera_cap(c); deco_free(c); return DECO_E_MEMORIA; }
        dzero(c->s, sizeof(struct lynx)); dzero(c->leido, cn / 8 + 1); dzero(c->leido_t, cn * 4); dzero(c->hcab, HASH * 4); dzero(c->hsig, cn * 4);
        dzero(c->fallo, 65536 * 4); dzero(c->ejec, cn / 8 + 1); dzero(c->ini_b, cn / 8 + 1);
        for (uint32_t i = 0; i < 65536; i++) c->mseg[i] = -1;
        for (uint32_t i = 0; i < cn; i++) c->segde[i] = -1;
        for (uint32_t i = cn >= 4 ? cn - 4 + 1 : 0; i-- > 0; ) { uint32_t h = h4(c->cart + i); c->hsig[i] = c->hcab[h]; c->hcab[h] = i + 1; }
        int x = juega(c, es);
        if (x) { if (x == DECO_E_ROM) derr(err, cap_err, "La consola no arranca con este cartucho.", "", ""); libera_cap(c); deco_free(c); return x; }
        *captura = c;
    }
    if (es->fase) es->fase(es->ctx, DECO_F_GRAFICOS, 0);
    for (uint32_t i = 0; i < c->cn; i++) if (bit(c->ejec, i)) r->ejecutado++;
    struct trozo *t = (struct trozo *)deco_alloc(SEG_MAX * (uint32_t)sizeof *t);
    struct region *rg = (struct region *)deco_alloc(SPR_MAX * (uint32_t)sizeof *rg);
    if (!t || !rg) { if (t) deco_free(t); if (rg) deco_free(rg); return DECO_E_MEMORIA; }
    uint32_t nt = pon_trozos(c, t, SEG_MAX);
    uint32_t nr = intento >= 2 ? 0 : busca_sprites(c, t, nt, rg, SPR_MAX);
    r->rom_tam = n; r->sprites = c->nspr; r->fondos = c->nfotos;
    int fallo = 0;
    uint8_t *px = (uint8_t *)deco_alloc(512 * 512);
    if (!px) fallo = 1;
    for (uint32_t i = 0; i < nr && !fallo; i++) {
        const struct region *g = &rg[i]; uint32_t w, h, lq[4], by; int nq;
        if (lnx_spr_lee(c->cart + g->off, g->len, g->bpp, g->lit, px, 512, 512, &w, &h, &nq, lq, &by)) { fallo = 1; break; }
        uint32_t *im = (uint32_t *)deco_alloc(w * h * 4); if (!im) { fallo = 1; break; }
        for (uint32_t y = 0; y < h; y++) for (uint32_t x = 0; x < w; x++) im[y * w + x] = lnx_gris(g->bpp, px[y * 512 + x]);
        if (mfs_png(m, g->archivo, im, w, h)) fallo = 1;
        deco_free(im);
        if (g->sidecar && !fallo) {
            char b[40]; dcp(b, g->archivo, sizeof b); uint32_t k = dl(b); if (k > 4) { b[k - 3] = 'b'; b[k - 2] = 'i'; b[k - 1] = 'n'; }
            uint8_t *d = (uint8_t *)deco_alloc(g->len); if (!d) { fallo = 1; break; }
            dmov(d, c->cart + g->off, g->len);
            if (mfs_pon(m, b, d, g->len)) fallo = 1;
        }
        r->graficos++; r->tiles_rom++;
    }
    if (px) deco_free(px);
    for (uint32_t i = 0; i < c->nfotos && !fallo; i++) {
        struct tx rn; dzero(&rn, sizeof rn); tx_pon(&rn, "fotos/foto_"); tx_num(&rn, i + 1); tx_pon(&rn, ".png");
        char ruta[48]; dcp(ruta, rn.d ? rn.d : "", sizeof ruta); tx_libera(&rn);
        if (mfs_png(m, ruta, c->foto[i].px, (uint32_t)c->foto[i].w, (uint32_t)c->foto[i].h)) fallo = 1;
    }
    if (!fallo) { if (es->fase) es->fase(es->ctx, DECO_F_SONIDO, 0); r->musicas = musica(c, m); }
    if (!fallo && cargador(c, m)) fallo = 1;
    struct tx mapa; dzero(&mapa, sizeof mapa);
    if (!fallo) {
        if (es->fase) es->fase(es->ctx, DECO_F_CODIGO, 0);
        tx_pon(&mapa, "# mapa.txt: lo que lee el Deconstructor de SOMA para volver a montar el cartucho. No lo cambies.\n");
        tx_pon(&mapa, "formato: 1\nconsola: lynx\nrom: "); tx_num(&mapa, n); tx_pon(&mapa, "\ncpu: 65sc02\n");
        struct tx cod; dzero(&cod, sizeof cod);
        if (hace_codigo(c, t, nt, rg, nr, m, intento, r, &cod)) fallo = 1;
        tx_pon(&mapa, "resumen:");
        uint32_t v[] = { r->codigo_archivos, r->instrucciones, r->datos, r->graficos, r->tiles_rom, r->tiles_vistos, r->tiles_fuera, r->sprites, r->fondos, r->paletas, r->musicas, r->ondas, r->ejecutado, n };
        for (uint32_t i = 0; i < sizeof v / sizeof v[0]; i++) { tx_c(&mapa, ' '); tx_num(&mapa, v[i]); }
        tx_pon(&mapa, "\n# codigo, en este orden\n"); tx_pon(&mapa, cod.d ? cod.d : ""); tx_libera(&cod);
        tx_pon(&mapa, "# los trozos del cartucho que no son codigo ni datos: desde hasta tipo archivo\n");
        for (uint32_t i = 0; i < nr; i++) { tx_pon(&mapa, "trozo "); tx_hex(&mapa, rg[i].off + c->cab, 6); tx_c(&mapa, ' '); tx_hex(&mapa, rg[i].off + c->cab + rg[i].len, 6); tx_pon(&mapa, " graficos "); tx_pon(&mapa, rg[i].archivo); tx_c(&mapa, '\n'); }
        if (mfs_texto(m, "mapa.txt", &mapa)) fallo = 1;
    }
    if (mapa.d) tx_libera(&mapa);
    if (!fallo) {
        struct tx x; dzero(&x, sizeof x);
        tx_pon(&x, "# juego.txt: hecho por el Deconstructor de SOMA (formato 1)\n");
        tx_pon(&x, "titulo: "); tx_pon(&x, nombre); tx_pon(&x, "\nconsola: Atari Lynx\n");
        if (c->cab) {
            char nm[33], fb[17]; uint32_t k = 0;
            for (uint32_t i = 0; i < 32 && rom[10 + i]; i++) nm[k++] = (char)(rom[10 + i] >= 32 && rom[10 + i] < 127 ? rom[10 + i] : ' ');
            while (k && nm[k - 1] == ' ') k--;
            nm[k] = 0; k = 0;
            for (uint32_t i = 0; i < 16 && rom[42 + i]; i++) fb[k++] = (char)(rom[42 + i] >= 32 && rom[42 + i] < 127 ? rom[42 + i] : ' ');
            while (k && fb[k - 1] == ' ') k--;
            fb[k] = 0;
            tx_pon(&x, "nombre en el cartucho: "); tx_pon(&x, nm); tx_pon(&x, "\nfabricante: "); tx_pon(&x, fb);
            tx_pon(&x, "\np\303\241ginas: "); tx_num(&x, (uint32_t)(rom[4] | rom[5] << 8)); tx_pon(&x, " bytes en el banco 0, "); tx_num(&x, (uint32_t)(rom[6] | rom[7] << 8)); tx_pon(&x, " en el 1");
            tx_pon(&x, rom[58] == 1 ? "\npantalla: girada a la izquierda\n" : rom[58] == 2 ? "\npantalla: girada a la derecha\n" : "\npantalla: sin girar\n");
        } else tx_pon(&x, "formato: volcado sin cabecera (.lyx)\n");
        tx_pon(&x, "tama\303\261o: "); tx_num(&x, n); tx_pon(&x, " bytes\ncrc32: "); tx_hex(&x, deco_crc32(rom, n), 8); tx_pon(&x, "\nsha256: "); tx_sha(&x, rom, n); tx_c(&x, '\n');
        tx_pon(&x, "\n# c\303\263mo se hizo\njugado: "); tx_num(&x, CUADROS); tx_pon(&x, " cuadros (30 segundos) con los botones a ratos, y ");
        tx_num(&x, c->cuadros_expl); tx_pon(&x, " explorando por ramas ("); tx_num(&x, c->ramas); tx_pon(&x, " partidas guardadas); ver cobertura.txt\n");
        tx_pon(&x, "trozos: "); tx_num(&x, nt); tx_pon(&x, " (lo que se copi\303\263 tal cual a la RAM)\nejecutado: "); tx_num(&x, r->ejecutado); tx_pon(&x, " bytes del cartucho\ninstrucciones: "); tx_num(&x, r->instrucciones); tx_pon(&x, "\ndatos: "); tx_num(&x, r->datos); tx_pon(&x, " bytes\n");
        tx_pon(&x, "sprites: "); tx_num(&x, r->graficos); tx_pon(&x, " en PNG (de "); tx_num(&x, c->nspr); tx_pon(&x, " distintos que pint\303\263 Suzy desde un trozo)\n");
        tx_pon(&x, "fotos: "); tx_num(&x, c->nfotos); tx_pon(&x, "\nmusica: "); tx_num(&x, r->musicas); tx_pon(&x, " escenas\n");
        if (intento == 1) tx_pon(&x, "nota: los saltos van con n\303\272meros, sin etiquetas (con etiquetas no sal\303\255a el mismo cartucho)\n");
        if (intento >= 2) tx_pon(&x, "nota: todo el c\303\263digo va como datos (con instrucciones no sal\303\255a el mismo cartucho)\n");
        if (ficha && ficha[0]) { tx_pon(&x, "\n# la ficha de la Juegoteca\n"); tx_pon(&x, ficha); if (ficha[dl(ficha) - 1] != '\n') tx_c(&x, '\n'); }
        if (mfs_texto(m, "juego.txt", &x)) fallo = 1;
        struct tx l; dzero(&l, sizeof l); tx_pon(&l, LEEME); if (mfs_texto(m, "LEEME.txt", &l)) fallo = 1;
    }
    if (!fallo) {
        uint32_t W = 320, H = 180; uint32_t *p = (uint32_t *)deco_alloc(W * H * 4);
        if (p) {
            for (uint32_t i = 0; i < W * H; i++) p[i] = 0xFF101826u;
            if (c->nfotos) { const struct foto *f = &c->foto[c->nfotos - 1]; uint32_t fw = (uint32_t)f->w, fh = (uint32_t)f->h, dw = fw > fh ? 240 : 102, dh = fw > fh ? 153 : 160;
                             for (uint32_t y = 0; y < dh; y++) for (uint32_t xx = 0; xx < dw; xx++) p[(8 + y) * W + 8 + xx] = f->px[(y * fh / dh) * fw + xx * fw / dw]; }
            if (mfs_png(m, "vista_previa.png", p, W, H)) fallo = 1;
            if (!intento) { if (r->previa) deco_free(r->previa); r->previa = p; r->prev_w = W; r->prev_h = H; } else deco_free(p);
        }
    }
    deco_free(t); deco_free(rg);
    if (fallo) { derr(err, cap_err, "Sin memoria para hacer la carpeta.", "", ""); return DECO_E_MEMORIA; }
    return 0;
}
