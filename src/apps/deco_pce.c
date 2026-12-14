/* SOMA_780_DECO_PCE: la PC Engine (TurboGrafx-16) en el Deconstructor (ver deco.h), con todo desde el principio (como la NES en
 * el 777, la Master System en el 778 y la Super Nintendo en el 779):
 *  1. Se juega solo 30 segundos (1800 cuadros) con pulsaciones de mando a ratos: pce.c avisa de cada instruccion del HuC6280 (que
 *     bytes de la tarjeta se ejecutan y en que ventana de 8 KB: la MMU lleva cualquier banco a cualquier ventana) y de lo que se
 *     manda al sonido (para el VGM); cada 6 cuadros se mira el VDC (los tiles del fondo, los patrones de 16x16 de los sprites) y la
 *     paleta del VCE. Luego se explora por ramas, como en el 774.
 *  2. Los tiles del fondo (formato snes: es el mismo), los patrones de sprite (pcespr, de 16x16) y las paletas vistos se buscan en
 *     la ROM; y las zonas con forma de tiles que no se vieron (parece_).
 *  3. El codigo: un archivo por banco de 8 KB (codigo/banco_XX.asm), con la ventana en que se ejecuto ($E000 el banco 0) y el
 *     ensamblador del HuC6280 de deco_huc.c. Se sigue desde lo ejecutado, los vectores ($FFF6-$FFFE) y las tablas de saltos
 *     (jmp (tabla,x), jmp (puntero) con el puntero sacado de una tabla, el truco de rts).
 *  4. cobertura.txt, banco a banco. Los volcados de la TurboGrafx (con los bits al reves) se desmontan derechos y se montan como
 *     estaban. */
#include "deco.h"
#include "deco_int.h"
#include "pce.h"

#define CUADROS   1800
#define CADA      6
#define TV_MAX    8192
#define SPR_MAX   120
#define FON_MAX   16
#define PAL_MAX   64
#define EV_MAX    (1u << 20)
#define MATCH_MAX (1u << 20)
#define EXPLORA_CUADROS 7200
#define TRAMO     240
#define RAMAS     12
#define QUIETOS   10
#define TABLA_MAX 256
#define UNIDAD    0x2000u
#define NADA      0xFFFFFFFFu
#define TRANSP    0xFFFF00FFu
#define RELOJ     7159090u

struct tv { uint8_t b[128]; uint8_t fmt; uint32_t h; int32_t off; };   /* fmt: TEJA_SNES (los tiles del fondo) o TEJA_PCESPR */
struct celda { uint16_t x, y; uint32_t tv; uint8_t fl; uint32_t col[16]; uint32_t hash; };
struct vista { uint32_t *px; uint16_t w, h; uint8_t fmt; struct celda *c; uint32_t nc; uint32_t firma; };
struct ev { uint32_t t; uint8_t r, v; };
enum { TB_W = 1, TB_LO, TB_HI };
struct tabla { uint32_t off, n, par, u; int tipo, menos1; };
struct cap {
    struct pce *s; uint8_t *copia, *recta; const uint8_t *rom; uint32_t n;
    uint32_t ini, nu; int reves;                                      /* ini: 512 si trae la cabecera de una copiadora */
    uint8_t *ejec, *ini_b;
    uint32_t (*vent)[8]; uint8_t *visto; uint32_t vb;
    uint32_t *dmap, dmap_cap, ndmap, prev_o; int prev_salta;
    struct tv *tv; uint32_t ntv; uint32_t *tvh, tvh_cap;
    struct vista spr[SPR_MAX]; uint32_t nspr;
    struct vista fon[FON_MAX]; uint32_t nfon; uint32_t *fon_ult;
    uint8_t pal[PAL_MAX][1024]; uint32_t npal;
    struct ev *ev; uint32_t nev;
    int16_t *wav; uint32_t nwav, capwav;
    int sin_mem;
    uint32_t nejec, ejec_base, cuadros_expl, tramos, tramos_nuevos, ramas;
    uint32_t estaticos, vectores, tablas, entradas, parece_zonas, parece_tejas;
    struct tabla *tab; uint32_t ntab, tab_cap; uint8_t *tabmap, *tini;
    int fijo[8], org[512];
};
static int bit(const uint8_t *m, uint32_t i) { return m[i >> 3] >> (i & 7) & 1; }
static void pon_bit(uint8_t *m, uint32_t i) { m[i >> 3] |= (uint8_t)(1u << (i & 7)); }
static void quita_bit(uint8_t *m, uint32_t i) { m[i >> 3] &= (uint8_t)~(1u << (i & 7)); }
static int trivial(const uint8_t *b, uint32_t n) { for (uint32_t i = 1; i < n; i++) if (b[i] != b[0]) return 0; return 1; }
static const uint32_t *grises16(void) { static uint32_t g[16]; for (int i = 0; i < 16; i++) { uint32_t v = (uint32_t)(255 - i * 255 / 15); g[i] = 0xFF000000u | v << 16 | v << 8 | v; } return g; }
static uint8_t al_reves8(uint8_t v) { v = (uint8_t)((v & 0xF0) >> 4 | (v & 0x0F) << 4); v = (uint8_t)((v & 0xCC) >> 2 | (v & 0x33) << 2); return (uint8_t)((v & 0xAA) >> 1 | (v & 0x55) << 1); }
static uint32_t ini_de(uint32_t n) { return (n & 0x1FFF) == 512 ? 512u : 0u; }
void deco_pce_al_reves(uint8_t *rom, uint32_t n) { for (uint32_t i = ini_de(n); i < n; i++) rom[i] = al_reves8(rom[i]); }

/* ---------------------------------------------------------------- donde esta cada cosa */
static uint32_t banco_de(const struct cap *c, uint32_t o) { return (o - c->ini) / UNIDAD; }
static int en_rom(const struct cap *c, uint32_t o) { return o >= c->ini && o < c->n; }
static uint32_t fin_banco(const struct cap *c, uint32_t o) { uint32_t f = c->ini + (banco_de(c, o) + 1) * UNIDAD; return f > c->n ? c->n : f; }
static uint32_t base_de(const struct cap *c, uint32_t u) { return (uint32_t)c->org[u] * UNIDAD; }
static uint16_t dir_de(const struct cap *c, uint32_t o) { return (uint16_t)(base_de(c, banco_de(c, o)) + ((o - c->ini) & (UNIDAD - 1))); }
/* el sitio en el archivo de la direccion d vista desde el banco u: el mismo banco, o el que siempre estuvo en esa ventana */
static uint32_t off_de(const struct cap *c, uint32_t u, uint16_t d)
{
    int w = d >> 13; uint32_t t = NADA;
    if (c->org[u] == w) t = c->ini + u * UNIDAD + (d & (UNIDAD - 1));
    else if (c->fijo[w] >= 0) t = c->ini + (uint32_t)c->fijo[w] * UNIDAD + (d & (UNIDAD - 1));
    return t < c->n ? t : NADA;
}
static uint32_t dmap_busca(const struct cap *c, uint32_t o)
{
    if (!c->dmap) return NADA;
    uint32_t h = (o * 2654435761u) & (c->dmap_cap - 1);
    for (uint32_t k = 0; k < c->dmap_cap && c->dmap[h * 2]; k++, h = (h + 1) & (c->dmap_cap - 1)) if (c->dmap[h * 2] == o + 1) return c->dmap[h * 2 + 1];
    return NADA;
}
static void dmap_pon(struct cap *c, uint32_t o, uint32_t t)
{
    if (!c->dmap || c->ndmap * 2 >= c->dmap_cap) return;
    uint32_t h = (o * 2654435761u) & (c->dmap_cap - 1);
    for (uint32_t k = 0; k < c->dmap_cap; k++, h = (h + 1) & (c->dmap_cap - 1)) {
        if (c->dmap[h * 2] == o + 1) return;
        if (!c->dmap[h * 2]) { c->dmap[h * 2] = o + 1; c->dmap[h * 2 + 1] = t; c->ndmap++; return; }
    }
}
/* el destino de la instruccion o (que lleva a d): por el banco, por una ventana fija o (jsr y jmp) por lo que se vio al jugar */
static uint32_t destino(const struct cap *c, uint32_t o, uint16_t d)
{
    uint32_t t = off_de(c, banco_de(c, o), d);
    if (t == NADA && (c->rom[o] == 0x20 || c->rom[o] == 0x4C)) t = dmap_busca(c, o);
    return t;
}

/* ---------------------------------------------------------------- jugar */
static void traza_pc(void *ctx, uint16_t pc)
{
    struct cap *c = (struct cap *)ctx;
    uint32_t p = pce_rom_dir(c->s, pc);
    if (p == NADA || c->ini + p >= c->n) { c->prev_salta = 0; return; }
    uint32_t o = c->ini + p, u = p / UNIDAD;
    if (c->prev_salta && banco_de(c, c->prev_o) != u) dmap_pon(c, c->prev_o, o);   /* un jsr/jmp a otro banco: adonde fue */
    if (u < c->nu && c->vent[u][pc >> 13] < 0xFFFFFFF0u) c->vent[u][pc >> 13]++;
    if (!bit(c->ini_b, o)) {
        pon_bit(c->ini_b, o); c->nejec++;
        int l = huc_largo(c->rom + o, c->n - o); if (l < 1) l = 1;
        for (int k = 0; k < l && o + (uint32_t)k < c->n; k++) pon_bit(c->ejec, o + (uint32_t)k);
    }
    c->prev_salta = c->rom[o] == 0x20 || c->rom[o] == 0x4C; c->prev_o = o;
}
static void oye(void *ctx, uint8_t reg, uint8_t v, uint64_t ciclo)
{
    struct cap *c = (struct cap *)ctx;
    if (c->nev >= EV_MAX) return;
    c->ev[c->nev].t = (uint32_t)(ciclo * 44100u / RELOJ); c->ev[c->nev].r = reg; c->ev[c->nev].v = v; c->nev++;
}
static uint8_t mando(uint32_t f)
{
    if (f < 90) return 0;
    uint32_t k = f - 90; uint8_t b = 0;
    if ((k < 900 && k % 100 < 5) || k % 400 < 5) b |= PCE_RUN;
    if (k > 200 && k % 37 < 4) b |= PCE_I;
    if (k > 300 && k % 53 < 3) b |= PCE_II;
    if (k > 100 && k < 160 && k % 20 < 4) b |= PCE_I;
    if (k > 240) { uint32_t m = (k / 30) % 8; b |= (uint8_t)(m < 4 ? PCE_DCHA : m == 4 ? PCE_IZQ : m == 5 ? PCE_ARRIBA : m == 6 ? PCE_ABAJO : 0); }
    return b;
}
static uint32_t tv_hash(const uint8_t *b, int fmt) { return fnv(b, teja_bytes(fmt)) ^ (uint32_t)fmt * 0x9E3779B1u; }
static int32_t tv_pon(struct cap *c, const uint8_t *b, int fmt)
{
    uint32_t tb = teja_bytes(fmt), h = tv_hash(b, fmt), i = h & (c->tvh_cap - 1);
    while (c->tvh[i]) { struct tv *t = &c->tv[c->tvh[i] - 1]; int ig = t->fmt == fmt; for (uint32_t k = 0; ig && k < tb; k++) if (t->b[k] != b[k]) ig = 0; if (ig) return (int32_t)(c->tvh[i] - 1); i = (i + 1) & (c->tvh_cap - 1); }
    if (c->ntv >= TV_MAX) return -1;
    struct tv *t = &c->tv[c->ntv]; dzero(t->b, 128); dmov(t->b, b, tb); t->fmt = (uint8_t)fmt; t->h = h; t->off = -1;
    c->tvh[i] = ++c->ntv;
    return (int32_t)(c->ntv - 1);
}
static void dibuja(uint32_t *px, uint32_t w, uint32_t h, int32_t x0, int32_t y0, const uint8_t *tb, int fmt, int fl, const uint32_t *col, int transp)
{
    uint8_t idx[256]; teja_lee(fmt, tb, idx); int L = teja_lado(fmt);
    for (int y = 0; y < L; y++) for (int x = 0; x < L; x++) {
        int32_t xx = x0 + x, yy = y0 + y;
        if (xx < 0 || yy < 0 || (uint32_t)xx >= w || (uint32_t)yy >= h) continue;
        uint8_t v = idx[(fl & 2 ? L - 1 - y : y) * L + (fl & 1 ? L - 1 - x : x)];
        if (transp && !v) continue;
        px[(uint32_t)yy * w + (uint32_t)xx] = col[v];
    }
}
static int reversible(const uint8_t *tb, int fmt, const uint32_t *col)
{
    uint8_t idx[256]; teja_lee(fmt, tb, idx); int L = teja_lado(fmt);
    for (int i = 0; i < L * L; i++) if (color_cerca(col[idx[i]], col, 16) != idx[i]) return 0;
    return 1;
}
static uint32_t celda_hash(const uint32_t *px, uint32_t w, uint32_t x0, uint32_t y0, const uint32_t *col, int L)
{
    uint8_t idx[256];
    for (int y = 0; y < L; y++) for (int x = 0; x < L; x++) idx[y * L + x] = (uint8_t)color_cerca(px[(y0 + (uint32_t)y) * w + x0 + (uint32_t)x], col, 16);
    return fnv(idx, (uint32_t)(L * L));
}
/* n palabras de la VRAM desde a, como bytes (el byte bajo primero: como van en la ROM) */
static void vram_bytes(const struct pce *s, uint32_t a, uint32_t n, uint8_t *o) { for (uint32_t i = 0; i < n; i++) { uint16_t w = s->vram[(a + i) & 0x7FFF]; o[i * 2] = (uint8_t)w; o[i * 2 + 1] = (uint8_t)(w >> 8); } }
static void foto_sprites(struct cap *c)
{
    struct pce *s = c->s;
    static const uint8_t H[4] = { 16, 32, 64, 64 };
    int n = 0, x[64], y[64], an[64], al[64], grupo[64], id[64];
    for (int i = 0; i < 64; i++) {
        const uint16_t *e = &s->satb[i * 4];
        int yy = (e[0] & 0x3FF) - 64, xx = (e[1] & 0x3FF) - 32, a = (e[3] & 0x100) ? 32 : 16, h = H[(e[3] >> 12) & 3];
        if (xx <= -a || xx >= 256 || yy <= -h || yy >= 240) continue;
        x[n] = xx; y[n] = yy; an[n] = a; al[n] = h; grupo[n] = n; id[n] = i; n++;
    }
    for (int i = 0; i < n; i++) for (int j = i + 1; j < n; j++) if (x[i] <= x[j] + an[j] && x[j] <= x[i] + an[i] && y[i] <= y[j] + al[j] && y[j] <= y[i] + al[i]) {
        int a = grupo[i], b = grupo[j]; if (a == b) continue;
        for (int k = 0; k < n; k++) if (grupo[k] == b) grupo[k] = a;
    }
    for (int gr = 0; gr < n && c->nspr < SPR_MAX; gr++) {
        int x0 = 9999, y0 = 9999, x1 = -9999, y1 = -9999, k = 0;
        for (int i = 0; i < n; i++) if (grupo[i] == gr) { k += (an[i] / 16) * (al[i] / 16); if (x[i] < x0) x0 = x[i]; if (y[i] < y0) y0 = y[i]; if (x[i] + an[i] > x1) x1 = x[i] + an[i]; if (y[i] + al[i] > y1) y1 = y[i] + al[i]; }
        if (!k || x1 - x0 > 128 || y1 - y0 > 128) continue;
        uint32_t w = (uint32_t)(x1 - x0), h = (uint32_t)(y1 - y0);
        uint32_t *px = (uint32_t *)deco_alloc(w * h * 4); struct celda *ce = (struct celda *)deco_alloc((uint32_t)k * (uint32_t)sizeof *ce);
        if (!px || !ce) { if (px) deco_free(px); if (ce) deco_free(ce); c->sin_mem = 1; return; }
        for (uint32_t q = 0; q < w * h; q++) px[q] = TRANSP;
        uint32_t nc = 0;
        for (int i = n - 1; i >= 0; i--) {
            if (grupo[i] != gr) continue;
            const uint16_t *e = &s->satb[id[i] * 4];
            uint32_t col[16]; for (int z = 0; z < 16; z++) col[z] = 0xFF000000u | pce_rgb(s->cram[256 + (e[3] & 15) * 16 + (uint32_t)z]);
            col[0] = TRANSP;
            int fl = ((e[3] & 0x800) ? 1 : 0) | ((e[3] & 0x8000) ? 2 : 0), cw = an[i] / 16, chh = al[i] / 16;
            uint32_t idx = (e[2] >> 1) & 0x3FF;
            if (cw == 2) idx &= ~1u;
            if (chh == 2) idx &= ~2u; else if (chh == 4) idx &= ~6u;
            for (int r = 0; r < chh; r++) for (int q = 0; q < cw; q++) {
                uint8_t tb[128]; vram_bytes(s, (idx + (uint32_t)q + (uint32_t)r * 2) * 64, 64, tb);
                int cx = (fl & 1 ? cw - 1 - q : q) * 16 + x[i] - x0, cy = (fl & 2 ? chh - 1 - r : r) * 16 + y[i] - y0;
                dibuja(px, w, h, cx, cy, tb, TEJA_PCESPR, fl, col, 1);
                if (!trivial(tb, 128) && reversible(tb, TEJA_PCESPR, col)) { int32_t t = tv_pon(c, tb, TEJA_PCESPR); if (t >= 0) { struct celda *qq = &ce[nc++]; qq->x = (uint16_t)cx; qq->y = (uint16_t)cy; qq->tv = (uint32_t)t; qq->fl = (uint8_t)fl; dmov(qq->col, col, 64); } }
            }
        }
        uint32_t buenas = 0;
        for (uint32_t q = 0; q < nc; q++) if (ce[q].x + 16u <= w && ce[q].y + 16u <= h) { ce[buenas] = ce[q]; ce[buenas].hash = celda_hash(px, w, ce[q].x, ce[q].y, ce[q].col, 16); buenas++; }
        nc = buenas;
        uint32_t firma = fnv((const uint8_t *)px, w * h * 4) ^ w * 131 ^ h;
        int repe = 0; for (uint32_t q = 0; q < c->nspr; q++) if (c->spr[q].firma == firma && c->spr[q].w == w && c->spr[q].h == h) { repe = 1; break; }
        if (repe || !nc) { deco_free(px); deco_free(ce); continue; }
        struct vista *vv = &c->spr[c->nspr++]; vv->px = px; vv->w = (uint16_t)w; vv->h = (uint16_t)h; vv->fmt = TEJA_PCESPR; vv->c = ce; vv->nc = nc; vv->firma = firma;
    }
}
static void foto(struct cap *c)
{
    struct pce *s = c->s;
    { uint8_t p[1024]; for (int i = 0; i < 512; i++) { p[i * 2] = (uint8_t)s->cram[i]; p[i * 2 + 1] = (uint8_t)(s->cram[i] >> 8); }
      if (!trivial(p, 1024)) { uint32_t j = 0; for (; j < c->npal; j++) { int ig = 1; for (uint32_t k = 0; k < 1024; k++) if (c->pal[j][k] != p[k]) { ig = 0; break; } if (ig) break; }
                               if (j == c->npal && c->npal < PAL_MAX) dmov(c->pal[c->npal++], p, 1024); } }
    uint16_t cr = s->reg[5];
    if ((cr & 0x40) && c->nspr < SPR_MAX) foto_sprites(c);
    if (c->sin_mem || !(cr & 0x80)) return;
    /* el fondo: 32x28 casillas desde el desplazamiento */
    static const uint8_t MW[4] = { 32, 64, 128, 128 };
    uint32_t mw = MW[(s->reg[9] >> 4) & 3], mh = (s->reg[9] & 0x40) ? 64 : 32, bx = (s->reg[7] & 0x3FF) >> 3, by = (s->reg[8] & 0x1FF) >> 3, ent[896], cambia = 0;
    for (uint32_t i = 0; i < 896; i++) {
        uint32_t cx = (bx + i % 32) & (mw - 1), cy = (by + i / 32) & (mh - 1);
        ent[i] = s->vram[(cy * mw + cx) & 0x7FFF];
        if (c->fon_ult[i] != ent[i]) cambia++;
    }
    if ((c->nfon == 0 || cambia > 200) && c->nfon < FON_MAX) {
        uint32_t *px = (uint32_t *)deco_alloc(256 * 224 * 4); struct celda *ce = (struct celda *)deco_alloc(896 * (uint32_t)sizeof *ce);
        if (!px || !ce) { if (px) deco_free(px); if (ce) deco_free(ce); c->sin_mem = 1; return; }
        uint32_t nc = 0;
        for (uint32_t i = 0; i < 896; i++) {
            uint32_t e = ent[i], ti = e & 0x7FF;
            uint32_t col[16]; for (int z = 0; z < 16; z++) col[z] = 0xFF000000u | pce_rgb(s->cram[(e >> 12) * 16 + (uint32_t)z]);
            uint8_t tb[32]; vram_bytes(s, ti * 16, 16, tb);
            uint32_t cx = (i % 32) * 8, cy = (i / 32) * 8;
            dibuja(px, 256, 224, (int32_t)cx, (int32_t)cy, tb, TEJA_SNES, 0, col, 0);
            if (!trivial(tb, 32) && reversible(tb, TEJA_SNES, col)) { int32_t t = tv_pon(c, tb, TEJA_SNES); if (t >= 0) { struct celda *q = &ce[nc++]; q->x = (uint16_t)cx; q->y = (uint16_t)cy; q->tv = (uint32_t)t; q->fl = 0; dmov(q->col, col, 64); } }
        }
        if (nc < 4) { deco_free(px); deco_free(ce); return; }
        for (uint32_t q = 0; q < nc; q++) ce[q].hash = celda_hash(px, 256, ce[q].x, ce[q].y, ce[q].col, 8);
        struct vista *vv = &c->fon[c->nfon++]; vv->px = px; vv->w = 256; vv->h = 224; vv->fmt = TEJA_SNES; vv->c = ce; vv->nc = nc; vv->firma = 0;
        for (uint32_t i = 0; i < 896; i++) c->fon_ult[i] = ent[i];
    }
}
static void un_cuadro(struct cap *c, uint8_t botones)
{
    struct pce *s = c->s;
    s->botones[0] = botones;
    pce_cuadro(s);
    for (int w = 2; w < 8; w++) { uint32_t p = pce_rom_dir(s, (uint16_t)(w * 0x2000)); if (p != NADA && c->ini + p < c->n && p / UNIDAD < c->nu) pon_bit(c->visto + (uint32_t)w * c->vb, p / UNIDAD); }
}
static uint32_t azar(uint32_t *s) { uint32_t x = *s; x ^= x << 13; x ^= x >> 17; x ^= x << 5; return *s = x ? x : 0x2545F491u; }
static const uint8_t COMBOS[] = { 0, PCE_I, PCE_II, PCE_RUN, PCE_SELECT, PCE_DCHA, PCE_IZQ, PCE_ARRIBA, PCE_ABAJO, PCE_DCHA | PCE_I, PCE_IZQ | PCE_I,
                                  PCE_DCHA | PCE_II, PCE_ARRIBA | PCE_I, PCE_ABAJO | PCE_I, PCE_I | PCE_II, PCE_I, PCE_DCHA, PCE_II };
static int explora(struct cap *c, const struct deco_es *es)
{
    struct pce *s = c->s;
    uint32_t tam = pce_estado_tam();
    uint8_t *est[RAMAS]; uint32_t pts[RAMAS], usos[RAMAS]; int k_n = 0;
    est[0] = (uint8_t *)deco_alloc(tam); uint8_t *hall = (uint8_t *)deco_alloc(tam);
    if (!est[0] || !hall) { if (est[0]) deco_free(est[0]); if (hall) deco_free(hall); return 0; }
    if (!pce_estado_guarda(s, est[0], tam)) { deco_free(est[0]); deco_free(hall); return 0; }
    pts[0] = 1; usos[0] = 0; k_n = 1;
    int ult = 0;
    uint32_t sem = 0x9E3779B9u ^ c->n ^ (uint32_t)c->rom[c->n / 2] << 8 ^ c->rom[c->n - 1], quietos = 0;
    s->deco_oye = 0;
    int16_t tmp[2048];
    while (c->cuadros_expl + TRAMO <= EXPLORA_CUADROS && quietos < QUIETOS) {
        if (es->cancela && es->cancela(es->ctx)) { for (int i = 0; i < k_n; i++) deco_free(est[i]); deco_free(hall); return DECO_E_CANCELA; }
        if (es->fase) es->fase(es->ctx, DECO_F_JUEGA, (int)((CUADROS + c->cuadros_expl) * 100 / (CUADROS + EXPLORA_CUADROS)));
        int k = 0;
        for (int i = 1; i < k_n; i++) if ((uint64_t)pts[i] * (usos[k] + 1) > (uint64_t)pts[k] * (usos[i] + 1)) k = i;
        if (c->tramos & 1) k = ult;
        if (pce_estado_carga(s, est[k], tam)) break;
        usos[k]++; c->prev_salta = 0;
        uint32_t antes = c->nejec, visto = c->nejec, dura = 0; uint8_t bot = 0; int hay = 0;
        for (uint32_t f = 0; f < TRAMO; f++) {
            if (!dura) { uint32_t r = azar(&sem); dura = 4 + r % 28; bot = COMBOS[(r >> 8) % sizeof COMBOS]; }
            dura--;
            un_cuadro(c, bot);
            while (pce_saca(s, tmp, 1024) > 0) { }
            if ((c->cuadros_expl + f) % 12 == 0) foto(c);
            if (c->sin_mem) { for (int i = 0; i < k_n; i++) deco_free(est[i]); deco_free(hall); return DECO_E_MEMORIA; }
            if (c->nejec != visto) { visto = c->nejec; hay = pce_estado_guarda(s, hall, tam) != 0; }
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
    struct pce *s = c->s;
    if (pce_carga(s, c->copia, c->n, -1, "deco")) return DECO_E_ROM;
    s->destino = 0;                                                    /* sin pintar: lo que se mira esta en la VRAM */
    pce_pon_salida(s, 44100);
    s->deco_traza = traza_pc; s->deco_oye = oye; s->deco_ctx = c;
    int16_t tmp[4096];
    for (uint32_t f = 0; f < CUADROS; f++) {
        if (es->cancela && es->cancela(es->ctx)) return DECO_E_CANCELA;
        if (es->fase && f % 60 == 0) es->fase(es->ctx, DECO_F_JUEGA, (int)(f * 100 / (CUADROS + EXPLORA_CUADROS)));
        un_cuadro(c, mando(f));
        for (;;) {
            int k = pce_saca(s, tmp, 2048); if (k <= 0) break;
            if (c->nwav + (uint32_t)k > c->capwav) {
                uint32_t nc = c->capwav ? c->capwav * 2 : 44100 * 4; while (nc < c->nwav + (uint32_t)k) nc *= 2;
                int16_t *w = (int16_t *)deco_alloc(nc * 4); if (!w) return DECO_E_MEMORIA;
                if (c->wav) { dmov(w, c->wav, c->nwav * 4); deco_free(c->wav); }
                c->wav = w; c->capwav = nc;
            }
            dmov(c->wav + c->nwav * 2, tmp, (uint32_t)k * 4); c->nwav += (uint32_t)k;
        }
        if (f % CADA == 0) foto(c);
        if (c->sin_mem) return DECO_E_MEMORIA;
    }
    c->ejec_base = c->nejec;
    int x = explora(c, es);
    s->deco_traza = 0; s->deco_oye = 0;
    return x;
}
static void pon_orgs(struct cap *c)
{
    for (int w = 0; w < 8; w++) {
        int cual = -1, cuantos = 0;
        for (uint32_t u = 0; u < c->nu; u++) if (bit(c->visto + (uint32_t)w * c->vb, u)) { cual = (int)u; cuantos++; }
        c->fijo[w] = cuantos == 1 ? cual : -1;
    }
    for (uint32_t u = 0; u < c->nu && u < 512; u++) {
        int mejor = -1; uint32_t mx = 0;
        for (int w = 0; w < 8; w++) if (c->vent[u][w] > mx) { mx = c->vent[u][w]; mejor = w; }
        if (mejor < 0) { mejor = u == 0 ? 7 : 2; for (int w = 2; w < 8; w++) if (bit(c->visto + (uint32_t)w * c->vb, u)) { mejor = w; break; } }
        c->org[u] = mejor;
    }
}

/* ---------------------------------------------------------------- las regiones de la ROM que no son codigo */
enum { RG_GRAF = 1, RG_PAL };
struct region { uint32_t off, len; int tipo, fmt; char archivo[48]; uint32_t ntejas; };
struct match { uint32_t off, tv; };
static void ordena(struct match *m, uint32_t n)
{
    for (uint32_t i = n / 2; i-- > 0; ) { uint32_t r = i; for (;;) { uint32_t h = 2 * r + 1; if (h >= n) break; if (h + 1 < n && m[h + 1].off > m[h].off) h++; if (m[r].off >= m[h].off) break; struct match t = m[r]; m[r] = m[h]; m[h] = t; r = h; } }
    for (uint32_t k = n; k-- > 1; ) { struct match t = m[0]; m[0] = m[k]; m[k] = t; uint32_t r = 0; for (;;) { uint32_t h = 2 * r + 1; if (h >= k) break; if (h + 1 < k && m[h + 1].off > m[h].off) h++; if (m[r].off >= m[h].off) break; struct match q = m[r]; m[r] = m[h]; m[h] = q; r = h; } }
}
static int ejecutado(const struct cap *c, uint32_t off, uint32_t len) { for (uint32_t i = 0; i < len; i++) if (off + i < c->n && bit(c->ejec, off + i)) return 1; return 0; }
static int solapa(const struct region *rg, uint32_t nr, uint32_t off, uint32_t len) { for (uint32_t i = 0; i < nr; i++) if (off < rg[i].off + rg[i].len && rg[i].off < off + len) return 1; return 0; }
static void nombre_off(char *o, uint32_t cap, const char *pre, uint32_t off, const char *ext)
{
    struct tx t; dzero(&t, sizeof t); tx_pon(&t, pre); tx_hex(&t, off, 6); tx_pon(&t, ext); dcp(o, t.d ? t.d : "", cap); tx_libera(&t);
}
static void orden_rg(struct region *rg, uint32_t nr) { for (uint32_t a = 1; a < nr; a++) { struct region t = rg[a]; uint32_t b = a; while (b > 0 && rg[b - 1].off > t.off) { rg[b] = rg[b - 1]; b--; } rg[b] = t; } }
/* los tiles (o patrones de sprite) vistos de un formato, en la ROM: regiones de dos o mas seguidos (o casi) */
static uint32_t busca_fmt(struct cap *c, struct region *rg, uint32_t nr, uint32_t maxr, int fmt)
{
    uint32_t tb = teja_bytes(fmt), cuantas = 0;
    for (uint32_t i = 0; i < c->ntv; i++) if (c->tv[i].fmt == fmt) cuantas++;
    if (!cuantas) return nr;
    uint32_t cap = 1; while (cap < cuantas * 2 + 2) cap <<= 1;
    uint32_t *tab = (uint32_t *)deco_alloc(cap * 4); struct match *m = (struct match *)deco_alloc(MATCH_MAX * (uint32_t)sizeof *m);
    if (!tab || !m) { if (tab) deco_free(tab); if (m) deco_free(m); return nr; }
    for (uint32_t i = 0; i < cap; i++) tab[i] = 0;
    for (uint32_t i = 0; i < c->ntv; i++) if (c->tv[i].fmt == fmt) { uint32_t j = c->tv[i].h & (cap - 1); while (tab[j]) j = (j + 1) & (cap - 1); tab[j] = i + 1; }
    uint32_t nm = 0;
    for (uint32_t o = c->ini; o + tb <= c->n && nm < MATCH_MAX; o++) {
        uint32_t h = tv_hash(c->rom + o, fmt), j = h & (cap - 1);
        while (tab[j]) {
            const struct tv *t = &c->tv[tab[j] - 1];
            if (t->h == h) { int ig = 1; for (uint32_t k = 0; k < tb; k++) if (t->b[k] != c->rom[o + k]) { ig = 0; break; } if (ig) { m[nm].off = o; m[nm].tv = tab[j] - 1; nm++; break; } }
            j = (j + 1) & (cap - 1);
        }
    }
    deco_free(tab);
    ordena(m, nm);
    uint32_t minimo = fmt == TEJA_PCESPR ? 1 : 2;
    for (uint32_t i = 0; i < nm && nr < maxr; ) {
        uint32_t ini = m[i].off, fin = ini + tb, cuantos = 1, j = i + 1;
        if (ejecutado(c, ini, tb) || solapa(rg, nr, ini, tb) || banco_de(c, ini + tb - 1) != banco_de(c, ini)) { i++; continue; }
        while (j < nm) {
            uint32_t o = m[j].off;
            if (o < fin) { j++; continue; }
            if ((o - ini) % tb || o - fin > 8 * tb || banco_de(c, o + tb - 1) != banco_de(c, ini) || ejecutado(c, fin, o + tb - fin) || solapa(rg, nr, fin, o + tb - fin)) break;
            fin = o + tb; cuantos++; j++;
        }
        if (cuantos >= minimo) {
            struct region *r = &rg[nr++]; r->off = ini; r->len = fin - ini; r->tipo = RG_GRAF; r->fmt = fmt; r->ntejas = r->len / tb;
            nombre_off(r->archivo, sizeof r->archivo, fmt == TEJA_PCESPR ? "tiles/spr_" : "tiles/rom_", ini, ".png");
            for (uint32_t k = i; k < j; k++) if (m[k].off >= ini && m[k].off < fin && (m[k].off - ini) % tb == 0 && c->tv[m[k].tv].off < 0) c->tv[m[k].tv].off = (int32_t)m[k].off;
        }
        i = j;
    }
    deco_free(m);
    return nr;
}
/* las paletas de 16 colores que se vieron y estan tal cual en la ROM (palabras de 9 bits: GGGRRRBBB) */
static uint32_t busca_paletas(struct cap *c, struct region *rg, uint32_t nr, uint32_t maxr)
{
    uint32_t np = 0; uint8_t (*p)[32] = (uint8_t (*)[32])deco_alloc(c->npal * 32 * 32 + 32);
    if (!p) return nr;
    for (uint32_t k = 0; k < c->npal; k++) for (uint32_t s = 0; s < 32; s++) {
        const uint8_t *q = c->pal[k] + s * 32; uint32_t distintos = 0;
        for (uint32_t a = 0; a < 16; a++) { int ya = 0; for (uint32_t b = 0; b < a; b++) if (q[a * 2] == q[b * 2] && q[a * 2 + 1] == q[b * 2 + 1]) ya = 1; if (!ya) distintos++; }
        if (distintos < 4) continue;
        int ya = 0; for (uint32_t z = 0; z < np && !ya; z++) { ya = 1; for (int b = 0; b < 32; b++) if (p[z][b] != q[b]) { ya = 0; break; } }
        if (!ya) dmov(p[np++], q, 32);
    }
    for (uint32_t z = 0; z < np && nr < maxr; z++) {
        uint32_t h = fnv(p[z], 32);
        for (uint32_t o = c->ini; o + 32 <= c->n; o++) {
            if (c->rom[o] != p[z][0] || c->rom[o + 1] != p[z][1] || fnv(c->rom + o, 32) != h) continue;
            if (ejecutado(c, o, 32) || solapa(rg, nr, o, 32) || banco_de(c, o) != banco_de(c, o + 31)) continue;
            struct region *r = &rg[nr++]; r->off = o; r->len = 32; r->tipo = RG_PAL; r->fmt = 0; r->ntejas = 0;
            nombre_off(r->archivo, sizeof r->archivo, "paletas/rom_", o, ".txt");
            break;
        }
    }
    deco_free(p);
    orden_rg(rg, nr);
    uint32_t k = 0;
    for (uint32_t i = 0; i < nr; i++) {
        if (k && rg[i].tipo == RG_PAL && rg[k - 1].tipo == RG_PAL && rg[k - 1].off + rg[k - 1].len == rg[i].off && banco_de(c, rg[k - 1].off) == banco_de(c, rg[i].off) && rg[k - 1].len < 1024) { rg[k - 1].len += rg[i].len; continue; }
        rg[k++] = rg[i];
    }
    return k;
}

/* ---------------------------------------------------------------- seguir el codigo */
static int vale_op(uint8_t op) { return op != 0x00 && op != 0xFF; }                 /* brk, o relleno */
static int instr_ok(const struct cap *c, uint32_t o, uint16_t *d, int *fl)
{
    if (!en_rom(c, o)) return 0;
    uint32_t fin = fin_banco(c, o);
    char t[64]; uint8_t b[8]; const char *e = 0; uint16_t dd = 0; int ff = 0;
    int l = huc_dis(c->rom + o, fin - o, dir_de(c, o), t, sizeof t, 0, 0, &dd, &ff);
    if (!l) return 0;
    int k = huc_ensambla(t, dir_de(c, o), 0, 0, b, &e);
    if (k != l || e) return 0;
    for (int i = 0; i < l; i++) if (b[i] != c->rom[o + (uint32_t)i]) return 0;
    if (d) *d = dd;
    if (fl) *fl = ff;
    return l;
}
struct mc { struct cap *c; uint8_t *codigo, *dentro, *etiq, *en_rg, *mirado; uint32_t *pila, np, cap, pasos; uint32_t *de, *de_cuando, id; };
static int libre(struct mc *q, uint32_t o, uint32_t l)
{
    for (uint32_t i = 0; i < l; i++) { uint32_t x = o + i; if (!en_rom(q->c, x) || bit(q->codigo, x) || bit(q->dentro, x) || bit(q->en_rg, x) || bit(q->c->tabmap, x) || bit(q->c->ini_b, x)) return 0; }
    return 1;
}
static void empuja(struct mc *q, uint32_t t) { if (q->np < q->cap && en_rom(q->c, t) && !bit(q->mirado, t)) q->pila[q->np++] = t; }
static int destino_ok(struct mc *q, uint32_t t)
{
    struct cap *c = q->c;
    if (t == NADA || !en_rom(c, t) || bit(q->en_rg, t) || bit(c->tabmap, t) || bit(q->dentro, t)) return 0;
    if (bit(q->codigo, t) || bit(c->ini_b, t)) return 1;
    if (!vale_op(c->rom[t])) return 0;
    uint32_t o = t;
    for (int k = 0; k < 3; k++) { uint16_t d; int fl; int l = instr_ok(c, o, &d, &fl); if (!l || !vale_op(c->rom[o])) return 0; if (fl == DECO_FL_SALTO || fl == DECO_FL_FIN) return 1; o += (uint32_t)l; }
    return 1;
}
static void apunta_tabla(struct cap *c, uint32_t off, uint32_t n, int tipo, uint32_t par, uint32_t u, int menos1)
{
    if (c->ntab >= c->tab_cap) {
        uint32_t nc = c->tab_cap ? c->tab_cap * 2 : 64; struct tabla *t = (struct tabla *)deco_alloc(nc * (uint32_t)sizeof *t);
        if (!t) return;
        if (c->tab) { dmov(t, c->tab, c->ntab * (uint32_t)sizeof *t); deco_free(c->tab); }
        c->tab = t; c->tab_cap = nc;
    }
    struct tabla *t = &c->tab[c->ntab++]; t->off = off; t->n = n; t->tipo = tipo; t->par = par; t->u = u; t->menos1 = menos1;
    for (uint32_t i = 0; i < n * (tipo == TB_W ? 2u : 1u); i++) pon_bit(c->tabmap, off + i);
    pon_bit(c->tini, off);
}
static uint16_t entrada(const struct cap *c, uint32_t lo, uint32_t hi, uint32_t k, int menos1)
{
    uint16_t d = hi == NADA ? (uint16_t)(c->rom[lo + k * 2] | c->rom[lo + k * 2 + 1] << 8) : (uint16_t)(c->rom[lo + k] | c->rom[hi + k] << 8);
    return (uint16_t)(d + (menos1 ? 1 : 0));
}
/* una tabla de saltos: de palabras en lo (hi = NADA) o partida en lo y hi; vista desde el banco u */
static uint32_t lee_tabla(struct mc *q, uint32_t lo, uint32_t hi, uint32_t u, int menos1, uint32_t minimo)
{
    struct cap *c = q->c; uint32_t n = 0, menor = NADA, paso = hi == NADA ? 2 : 1;
    if (lo == NADA || !en_rom(c, lo) || (hi != NADA && !en_rom(c, hi))) return 0;
    for (uint32_t i = 0; i < c->ntab; i++) if (c->tab[i].off == lo) return 0;
    for (; n < TABLA_MAX; n++) {
        uint32_t e = lo + n * paso, e2 = hi == NADA ? NADA : hi + n;
        if (banco_de(c, e + paso - 1) != banco_de(c, lo) || e >= menor || !libre(q, e, paso)) break;
        if (e2 != NADA && (banco_de(c, e2) != banco_de(c, hi) || e2 >= menor || !libre(q, e2, 1) || (e2 >= lo && e2 < lo + (n + 1)) || (e >= hi && e < hi + n + 1))) break;
        uint16_t dd = entrada(c, lo, hi, n, menos1);
        uint32_t t = off_de(c, u, dd);
        if (!destino_ok(q, t) || dir_de(c, t) != dd) break;
        if (t > lo && t < menor) menor = t;
        if (hi != NADA && t > hi && t < menor) menor = t;
    }
    if (n < minimo) return 0;
    apunta_tabla(c, lo, n, hi == NADA ? TB_W : TB_LO, hi, u, menos1);
    if (hi != NADA) apunta_tabla(c, hi, n, TB_HI, lo, u, menos1);
    for (uint32_t k = 0; k < n; k++) { uint32_t t = off_de(c, u, entrada(c, lo, hi, k, menos1)); pon_bit(q->etiq, t); empuja(q, t); }
    c->tablas++; c->entradas += n;
    return n;
}
/* sigue el codigo desde o. Para las tablas: lo ultimo leido con lda tabla,x/y, lo empujado con pha y de donde salio lo guardado en
 * la RAM ($2000-$3FFF: la pagina cero esta en $2000) con sta */
static void traza(struct mc *q, uint32_t o)
{
    struct cap *c = q->c;
    uint32_t lda = NADA, push[2] = { NADA, NADA }; int edad_lda = 99, edad_push = 99;
    uint32_t id = ++q->id;
#define DE_VALE(a) (q->de_cuando[(a) * 2] == id && (uint32_t)k - q->de_cuando[(a) * 2 + 1] <= 40u)
    for (int k = 0; k < 4096 && q->pasos < 8000000; k++, q->pasos++) {
        if (!en_rom(c, o) || bit(q->dentro, o) || bit(c->tabmap, o) || (k && bit(q->mirado, o))) break;
        int ej = bit(c->ini_b, o) != 0;
        if (!ej && !vale_op(c->rom[o])) break;
        uint16_t d = 0; int fl = 0;
        int l = instr_ok(c, o, &d, &fl);
        if (!l) break;
        int choca = 0; for (int x = 0; x < l; x++) if (bit(q->en_rg, o + (uint32_t)x) || bit(c->tabmap, o + (uint32_t)x) || (x && bit(q->codigo, o + (uint32_t)x))) choca = 1;
        if (choca) break;
        if (!bit(q->codigo, o) && !ej) c->estaticos++;
        pon_bit(q->codigo, o); pon_bit(q->mirado, o);
        for (int x = 1; x < l; x++) pon_bit(q->dentro, o + (uint32_t)x);
        uint8_t op = c->rom[o]; uint32_t u = banco_de(c, o);
        if (fl == DECO_FL_SALTO || fl == DECO_FL_SI || fl == DECO_FL_LLAMA) {
            uint32_t t = destino(c, o, d);
            if (t != NADA && en_rom(c, t)) { pon_bit(q->etiq, t); empuja(q, t); }
        }
        /* las tablas */
        edad_lda++; edad_push++;
        uint32_t a = op == 0x85 ? 0x2000u + c->rom[o + 1] : op == 0x8D ? (uint32_t)(c->rom[o + 1] | c->rom[o + 2] << 8) : NADA;   /* sta: adonde */
        int ram = a != NADA && a >= 0x2000 && a < 0x3FFF;
        if (op == 0xBD || op == 0xB9) { lda = off_de(c, u, (uint16_t)(c->rom[o + 1] | c->rom[o + 2] << 8)); edad_lda = 0; }
        else if (op == 0x48) { if (edad_lda <= 1 && lda != NADA) { push[0] = push[1]; push[1] = lda; edad_push = 0; } else { push[0] = push[1] = NADA; } }
        else if (ram && edad_lda <= 1 && lda != NADA) { uint32_t i = a - 0x2000; q->de[i] = lda; q->de_cuando[i * 2] = id; q->de_cuando[i * 2 + 1] = (uint32_t)k; }
        else if (ram) q->de_cuando[(a - 0x2000) * 2] = 0;
        if (op == 0x60 && edad_push <= 4 && push[0] != NADA && push[1] != NADA) {   /* el truco de rts: primero el alto, luego el bajo */
            uint32_t hi = push[0], lo = push[1];
            if (hi == lo + 1) lee_tabla(q, lo, NADA, u, 1, 2); else lee_tabla(q, lo, hi, u, 1, 2);
        }
        if (op == 0x6C) {                                                   /* jmp (puntero): las dos mitades salieron de tablas */
            uint32_t p = (uint32_t)(c->rom[o + 1] | c->rom[o + 2] << 8);
            if (p >= 0x2000 && p < 0x3FFE && DE_VALE(p - 0x2000) && DE_VALE(p + 1 - 0x2000)) {
                uint32_t lo = q->de[p - 0x2000], hi = q->de[p + 1 - 0x2000];
                if (hi == lo + 1) lee_tabla(q, lo, NADA, u, 0, 2); else lee_tabla(q, lo, hi, u, 0, 2);
            }
        }
        if (op == 0x7C) lee_tabla(q, off_de(c, u, (uint16_t)(c->rom[o + 1] | c->rom[o + 2] << 8)), NADA, u, 0, 1);   /* jmp (tabla,x) */
        if (fl == DECO_FL_SALTO || fl == DECO_FL_FIN) break;
        o += (uint32_t)l;
        if (o >= c->n || banco_de(c, o) != u) break;
    }
#undef DE_VALE
}
static void vacia(struct mc *q) { while (q->np) { uint32_t t = q->pila[--q->np]; if (!bit(q->mirado, t)) traza(q, t); } }
static void marca_codigo(struct cap *c, const struct region *rg, uint32_t nr, uint8_t *codigo, uint8_t *etiq)
{
    uint32_t nb = c->n / 8 + 1;
    struct mc q; dzero(&q, sizeof q); q.c = c; q.codigo = codigo; q.dentro = codigo + nb; q.etiq = etiq; q.cap = 65536;
    q.en_rg = (uint8_t *)deco_alloc(nb); q.mirado = (uint8_t *)deco_alloc(nb);
    q.pila = (uint32_t *)deco_alloc(q.cap * 4);
    q.de = (uint32_t *)deco_alloc(0x2000 * 4); q.de_cuando = (uint32_t *)deco_alloc(0x2000 * 8);
    if (!c->tabmap) c->tabmap = (uint8_t *)deco_alloc(nb);
    if (!c->tini) c->tini = (uint8_t *)deco_alloc(nb);
    c->ntab = 0; c->estaticos = c->vectores = c->tablas = c->entradas = 0;
    if (q.en_rg && q.mirado && q.pila && q.de && q.de_cuando && c->tabmap && c->tini) {
        dzero(q.en_rg, nb); dzero(q.mirado, nb); dzero(c->tabmap, nb); dzero(c->tini, nb); dzero(q.de_cuando, 0x2000 * 8);
        for (uint32_t i = 0; i < nr; i++) for (uint32_t k = 0; k < rg[i].len; k++) pon_bit(q.en_rg, rg[i].off + k);
        /* lo ejecutado primero, tal cual: lo que se siga despues no lo pisa */
        for (uint32_t o = c->ini; o < c->n; o++) {
            if (!bit(c->ini_b, o) || bit(q.dentro, o) || bit(q.en_rg, o)) continue;
            int l = instr_ok(c, o, 0, 0); if (!l) continue;
            int choca = 0; for (int x = 0; x < l; x++) if (bit(q.en_rg, o + (uint32_t)x)) choca = 1;
            if (choca) continue;
            pon_bit(codigo, o); for (int x = 1; x < l; x++) pon_bit(q.dentro, o + (uint32_t)x);
        }
        for (uint32_t o = c->ini; o < c->n; o++) if (bit(codigo, o) && bit(c->ini_b, o) && !bit(q.mirado, o)) { traza(&q, o); vacia(&q); }
        /* los vectores, al final del banco 0 ($FFF6-$FFFF): IRQ2, IRQ1 (el video), el temporizador, NMI y el arranque */
        uint32_t vt = c->ini + 0x1FF6;
        if (c->nu && vt + 10 <= c->n && c->org[0] == 7) {
            for (uint32_t i = 0; i < 5; i++) {
                uint32_t e = vt + i * 2; uint16_t dd = (uint16_t)(c->rom[e] | c->rom[e + 1] << 8);
                uint32_t t = off_de(c, 0, dd);
                if (dd < 0x2000 || t == NADA || bit(c->tabmap, e) || bit(q.dentro, e) || bit(codigo, e) || dir_de(c, t) != dd || !destino_ok(&q, t)) continue;
                apunta_tabla(c, e, 1, TB_W, NADA, 0, 0); pon_bit(etiq, t);
                if (!bit(codigo, t)) { traza(&q, t); if (bit(codigo, t)) c->vectores++; }
                vacia(&q);
            }
        }
        vacia(&q);
    }
    if (q.pila) deco_free(q.pila);
    if (q.de) deco_free(q.de);
    if (q.de_cuando) deco_free(q.de_cuando);
    if (q.en_rg) deco_free(q.en_rg);
    if (q.mirado) deco_free(q.mirado);
}

/* ---------------------------------------------------------------- los graficos que no se vieron (tiles del fondo: formato snes) */
static int teja_parece(const uint8_t *b)
{
    int ceros = 0, unos = 0, txt = 0, fuera = 0, inc = 0;
    for (int k = 0; k < 32; k++) {
        if (!b[k]) ceros++; else if (b[k] == 0xFF) unos++;
        if (b[k] >= 0x20 && b[k] < 0x7F) { txt++; if ((b[k] & 15) < 2 || (b[k] & 15) > 7) fuera++; }
        if (k < 31 && b[k + 1] == (uint8_t)(b[k] + 1)) inc++;
    }
    if (ceros >= 24 || unos >= 24) return -1;
    uint8_t p[64]; teja_lee(TEJA_SNES, b, p); int nz = 0; uint32_t usados = 0;
    for (int i = 0; i < 64; i++) { if (p[i]) nz++; usados |= 1u << p[i]; }
    if (nz < 8) return -1;
    if ((txt >= 28 && fuera >= 8) || inc >= 6) return 0;
    int iso = 0, isonz = 0, isov = 0, he = 0, ve = 0, rid = 0, u = 0;
    for (int k = 0; k < 16; k++) if (usados >> k & 1) u++;
    for (int y = 0; y < 8; y++) for (int x = 0; x < 8; x++) {
        uint8_t v = p[y * 8 + x];
        int vert = (y > 0 && p[(y - 1) * 8 + x] == v) || (y < 7 && p[(y + 1) * 8 + x] == v), lado = (x > 0 && p[y * 8 + x - 1] == v) || (x < 7 && p[y * 8 + x + 1] == v);
        if (!vert && !lado) { iso++; if (v) isonz++; }
        if (v && !vert) isov++;
        if (x < 7 && p[y * 8 + x + 1] == v) he++;
        if (y > 0 && p[(y - 1) * 8 + x] == v) ve++;
    }
    for (int y = 1; y < 8; y++) { int ig = 1; for (int x = 0; x < 8; x++) if (p[y * 8 + x] != p[(y - 1) * 8 + x]) ig = 0; rid += ig; }
    if (rid >= 5 && he < 28) return 0;
    return iso <= 8 && isonz * 4 <= nz && isov * 2 <= nz && rid < 7 && u <= 12 && he + ve >= 72;
}
static void parecidos(const uint8_t *b, uint32_t *he, uint32_t *ve)
{
    uint8_t p[64]; teja_lee(TEJA_SNES, b, p);
    for (int y = 0; y < 8; y++) for (int x = 0; x < 8; x++) { if (x < 7 && p[y * 8 + x] == p[y * 8 + x + 1]) (*he)++; if (y > 0 && p[y * 8 + x] == p[(y - 1) * 8 + x]) (*ve)++; }
}
static void ordena32(uint32_t *a, uint32_t n)
{
    for (uint32_t h = n / 2; h > 0; h /= 2) for (uint32_t i = h; i < n; i++) { uint32_t t = a[i], j = i; while (j >= h && a[j - h] > t) { a[j] = a[j - h]; j -= h; } a[j] = t; }
}
static uint32_t parecen_graficos(struct cap *c, struct region *rg, uint32_t nr, uint32_t maxr)
{
    uint32_t nb = c->n / 8 + 1;
    uint8_t *codigo = (uint8_t *)deco_alloc(nb * 2), *etiq = (uint8_t *)deco_alloc(nb), *ocupa = (uint8_t *)deco_alloc(nb);
    if (!codigo || !etiq || !ocupa) { if (codigo) deco_free(codigo); if (etiq) deco_free(etiq); if (ocupa) deco_free(ocupa); return nr; }
    dzero(codigo, nb * 2); dzero(etiq, nb); dzero(ocupa, nb);
    marca_codigo(c, rg, nr, codigo, etiq);
    for (uint32_t i = 0; i < nb; i++) ocupa[i] = (uint8_t)(codigo[i] | codigo[nb + i] | c->ejec[i] | (c->tabmap ? c->tabmap[i] : 0));
    for (uint32_t i = 0; i < nr; i++) for (uint32_t k = 0; k < rg[i].len; k++) pon_bit(ocupa, rg[i].off + k);
    for (uint32_t k = 0x1FF0; k < 0x2000 && c->ini + k < c->n; k++) pon_bit(ocupa, c->ini + k);   /* los vectores */
    uint32_t nuevas = 0;
    for (uint32_t fase = 0; fase < 32 && nr < maxr; fase++) {
        for (uint32_t o = c->ini + fase; o + 32 <= c->n && nr < maxr; ) {
            int ocu = 0; for (int k = 0; k < 32; k++) if (bit(ocupa, o + (uint32_t)k)) { ocu = 1; break; }
            if (ocu || teja_parece(c->rom + o) != 1) { o += 32; continue; }
            uint32_t ini = o, ult = o, malos = 0, vacios = 0;
            for (uint32_t q = o; q + 32 <= c->n && banco_de(c, q) == banco_de(c, ini) && banco_de(c, q + 31) == banco_de(c, ini); q += 32) {
                int ocq = 0; for (int k = 0; k < 32; k++) if (bit(ocupa, q + (uint32_t)k)) { ocq = 1; break; }
                if (ocq) break;
                int v = teja_parece(c->rom + q);
                if (v == 1) { ult = q; malos = 0; vacios = 0; }
                else if (v == 0) { if (++malos >= 3) break; }
                else if (++vacios >= 8) break;
            }
            uint32_t n = (ult - ini) / 32 + 1, si = 0, no = 0, he = 0, ve = 0;
            for (uint32_t q = ini; q <= ult; q += 32) { int v = teja_parece(c->rom + q); if (v == 1) si++; else if (v == 0) no++; parecidos(c->rom + q, &he, &ve); }
            int vale = n >= 8 && si * 4 >= (si + no) * 3 && ve * 5 >= he * 4 && ve <= he * 2;
            if (vale) {
                uint32_t nf = n * 8, rep = 0; uint32_t *f = (uint32_t *)deco_alloc(nf * 4);
                if (!f) vale = 0;
                else {
                    for (uint32_t k = 0; k < nf; k++) { const uint8_t *r = c->rom + ini + k * 4; f[k] = (uint32_t)r[0] << 24 | (uint32_t)r[1] << 16 | (uint32_t)r[2] << 8 | r[3]; }
                    ordena32(f, nf);
                    for (uint32_t k = 0; k < nf; ) { uint32_t j2 = k; while (j2 < nf && f[j2] == f[k]) j2++; if (j2 - k > 1) rep += j2 - k; k = j2; }
                    deco_free(f);
                    vale = rep * 100 >= nf * 8;
                }
            }
            if (vale) {
                struct region *r = &rg[nr++]; r->off = ini; r->len = n * 32; r->tipo = RG_GRAF; r->fmt = TEJA_SNES; r->ntejas = n;
                nombre_off(r->archivo, sizeof r->archivo, "tiles/parece_", ini, ".png");
                for (uint32_t k = 0; k < r->len; k++) pon_bit(ocupa, ini + k);
                c->parece_zonas++; c->parece_tejas += n; nuevas++;
            }
            o = ult + 32;
        }
    }
    if (nuevas) orden_rg(rg, nr);
    deco_free(codigo); deco_free(etiq); deco_free(ocupa);
    return nr;
}

/* ---------------------------------------------------------------- el codigo */
struct gen { struct cap *c; const uint8_t *etiq; uint32_t o; int intento; char nom[24]; };
static int cifras(const struct cap *c) { return c->nu > 256 ? 3 : 2; }
static void nombre_etiq(const struct cap *c, char *o, uint32_t off)
{
    struct tx t; dzero(&t, sizeof t);
    tx_c(&t, 'L'); tx_hex(&t, banco_de(c, off), cifras(c)); tx_c(&t, '_'); tx_hex(&t, dir_de(c, off), 4);
    dcp(o, t.d ? t.d : "L", 24); tx_libera(&t);
}
static const char *etiqueta(void *ctx, uint16_t d)
{
    struct gen *gn = (struct gen *)ctx;
    if (gn->intento) return 0;
    uint32_t t = destino(gn->c, gn->o, d);
    if (t == NADA || t >= gn->c->n || !bit(gn->etiq, t) || dir_de(gn->c, t) != d) return 0;   /* la etiqueta vale lo que pone */
    nombre_etiq(gn->c, gn->nom, t);
    return gn->nom;
}
static const struct tabla *tabla_en(const struct cap *c, uint32_t o) { for (uint32_t i = 0; i < c->ntab; i++) if (c->tab[i].off == o) return &c->tab[i]; return 0; }
enum { COB_CODIGO, COB_TABLA, COB_GRAF, COB_OTRO, COB_DATOS, COB_N };
static void pct(struct tx *t, uint32_t a, uint32_t b)
{
    uint32_t p = b ? (uint32_t)((uint64_t)a * 1000 / b) : 0;
    tx_c(t, ' '); if (p < 1000) tx_c(t, ' '); if (p < 100) tx_c(t, ' ');
    tx_num(t, p / 10); tx_c(t, ','); tx_num(t, p % 10); tx_c(t, '%');
}
static int cobertura(struct cap *c, struct mfs *m, const uint32_t *cob)
{
    struct tx t; dzero(&t, sizeof t);
    uint32_t tot[COB_N] = { 0 }, ej = 0, n = c->n - c->ini;
    for (uint32_t u = 0; u < c->nu; u++) for (int k = 0; k < COB_N; k++) tot[k] += cob[u * COB_N + k];
    for (uint32_t i = c->ini; i < c->n; i++) if (bit(c->ejec, i)) ej++;
    tx_pon(&t, "# cobertura.txt: cu\303\241nto de la ROM ha entendido el Deconstructor de SOMA\n\n");
    tx_pon(&t, "c\303\263mo se jug\303\263:\n");
    tx_pon(&t, "  30 segundos con pulsaciones de mando a ratos (1.800 cuadros)\n");
    tx_pon(&t, "  y despu\303\251s, explorando por ramas: "); tx_num(&t, c->cuadros_expl); tx_pon(&t, " cuadros en "); tx_num(&t, c->tramos);
    tx_pon(&t, " tramos de 4 s; "); tx_num(&t, c->tramos_nuevos); tx_pon(&t, " dieron c\303\263digo nuevo y de ellos salieron "); tx_num(&t, c->ramas);
    tx_pon(&t, " ramas (partidas guardadas)\n");
    tx_pon(&t, "  instrucciones ejecutadas: "); tx_num(&t, c->nejec); tx_pon(&t, " ("); tx_num(&t, c->ejec_base); tx_pon(&t, " en los 30 segundos y ");
    tx_num(&t, c->nejec - c->ejec_base); tx_pon(&t, " m\303\241s explorando)\n\n");
    tx_pon(&t, "lo que se sigui\303\263 sin ejecutarlo:\n");
    tx_pon(&t, "  instrucciones encontradas siguiendo el c\303\263digo: "); tx_num(&t, c->estaticos); tx_c(&t, '\n');
    tx_pon(&t, "  vectores ($FFF6-$FFFE) que llevan a c\303\263digo no ejecutado: "); tx_num(&t, c->vectores); tx_c(&t, '\n');
    tx_pon(&t, "  tablas de saltos (jmp (tabla,x), jmp (puntero) sacado de una tabla, el truco de rts): "); tx_num(&t, c->tablas);
    tx_pon(&t, "; "); tx_num(&t, c->entradas); tx_pon(&t, " entradas en total\n\n");
    tx_pon(&t, "en toda la ROM ("); tx_num(&t, n); tx_pon(&t, " bytes):\n");
    static const char *const NOM[COB_N] = { "c\303\263digo (instrucciones)", "tablas de saltos y vectores", "gr\303\241ficos (PNG editables)", "paletas", "datos sin saber qu\303\251 son" };
    for (int k = 0; k < COB_N; k++) { tx_pon(&t, "  "); pct(&t, tot[k], n); tx_c(&t, ' '); tx_pon(&t, NOM[k]); tx_pon(&t, " ("); tx_num(&t, tot[k]); tx_pon(&t, " bytes)\n"); }
    tx_pon(&t, "  "); pct(&t, ej, n); tx_pon(&t, " se ejecut\303\263 al jugar\n");
    if (c->parece_zonas) { tx_pon(&t, "  de los gr\303\241ficos, "); tx_num(&t, c->parece_tejas); tx_pon(&t, " tiles en "); tx_num(&t, c->parece_zonas);
                           tx_pon(&t, " zonas no se vieron al jugar pero lo parecen (tiles/parece_*.png)\n"); }
    uint32_t vacio = 0; for (uint32_t i = c->ini; i < c->n; ) { uint8_t v = c->rom[i]; uint32_t j = i; while (j < c->n && c->rom[j] == v) j++; if (j - i >= 64 && (v == 0xFF || v == 0x00)) vacio += j - i; i = j; }
    tx_pon(&t, "  de los datos, "); tx_num(&t, vacio); tx_pon(&t, " bytes son relleno ($FF o $00 seguidos): sitio libre de la tarjeta\n\n");
    tx_pon(&t, "banco a banco de 8 KB (c\303\263digo, tablas, gr\303\241ficos, paletas, datos, ejecutado; d\303\263nde se ve):\n");
    for (uint32_t u = 0; u < c->nu; u++) {
        uint32_t ini = c->ini + u * UNIDAD, fin = ini + UNIDAD > c->n ? c->n : ini + UNIDAD, eb = 0;
        for (uint32_t i = ini; i < fin; i++) if (bit(c->ejec, i)) eb++;
        tx_pon(&t, "  banco_"); tx_hex(&t, u, cifras(c)); tx_c(&t, ':');
        for (int k = 0; k < COB_N; k++) pct(&t, cob[u * COB_N + k], fin - ini);
        tx_pon(&t, "   ej."); pct(&t, eb, fin - ini); tx_pon(&t, "   $"); tx_hex(&t, base_de(c, u), 4); tx_c(&t, '\n');
    }
    tx_pon(&t, "\nLo que queda como datos puede ser c\303\263digo al que no se lleg\303\263 (niveles posteriores, otros bancos), gr\303\241ficos\n");
    tx_pon(&t, "comprimidos, textos, mapas o la m\303\272sica. Se monta igual y se puede editar a mano.\n");
    return mfs_texto(m, "cobertura.txt", &t) ? -1 : 0;
}
static void dato_linea(struct tx *t, const uint8_t *p, uint32_t n) { tx_pon(t, "    db "); for (uint32_t i = 0; i < n; i++) { if (i) tx_pon(t, ", "); tx_c(t, '$'); tx_hex(t, p[i], 2); } tx_c(t, '\n'); }
static int hace_codigo(struct cap *c, struct region *rg, uint32_t nr, struct mfs *m, int intento, struct deco_res *r, struct tx *mapa)
{
    uint32_t nb = c->n / 8 + 1;
    uint8_t *codigo = (uint8_t *)deco_alloc(nb * 2), *etiq = (uint8_t *)deco_alloc(nb);
    uint32_t *cob = (uint32_t *)deco_alloc(c->nu * COB_N * 4);
    if (!codigo || !etiq || !cob) { if (codigo) deco_free(codigo); if (etiq) deco_free(etiq); if (cob) deco_free(cob); return DECO_E_MEMORIA; }
    dzero(codigo, nb * 2); dzero(etiq, nb); dzero(cob, c->nu * COB_N * 4);
    if (intento < 2) marca_codigo(c, rg, nr, codigo, etiq);
    else { if (c->tabmap) dzero(c->tabmap, nb); if (c->tini) dzero(c->tini, nb); c->ntab = 0; }
    for (uint32_t o = 0; o < c->n; o++) if (bit(etiq, o) && !bit(codigo, o) && !(c->tini && bit(c->tini, o))) quita_bit(etiq, o);
    for (uint32_t i = 0; i < nr; i++) for (uint32_t k = 0; k < rg[i].len; k++) quita_bit(etiq, rg[i].off + k);
    struct gen gn; dzero(&gn, sizeof gn); gn.c = c; gn.etiq = etiq; gn.intento = intento;
    if (c->ini) {
        struct tx t; dzero(&t, sizeof t);
        tx_pon(&t, "; codigo/copiadora.asm: los 512 bytes que una copiadora pone delante de la ROM. No son del juego.\n\n    rom $000000\n");
        for (uint32_t o = 0; o < c->ini; o += 16) dato_linea(&t, c->rom + o, 16);
        if (mfs_texto(m, "codigo/copiadora.asm", &t)) { deco_free(codigo); deco_free(etiq); deco_free(cob); return DECO_E_MEMORIA; }
        tx_pon(mapa, "archivo codigo/copiadora.asm\n"); r->codigo_archivos++;
    }
    uint32_t ir = 0;
    for (uint32_t u = 0; u < c->nu; u++) {
        uint32_t ini = c->ini + u * UNIDAD, fin = ini + UNIDAD > c->n ? c->n : ini + UNIDAD;
        struct tx t; dzero(&t, sizeof t);
        tx_pon(&t, "; codigo/banco_"); tx_hex(&t, u, cifras(c)); tx_pon(&t, ".asm: el banco "); tx_num(&t, u); tx_pon(&t, " de la tarjeta (8 KB, $"); tx_hex(&t, ini - c->ini, 6);
        tx_pon(&t, "-$"); tx_hex(&t, fin - 1 - c->ini, 6); tx_pon(&t, "), que el programa ve en $"); tx_hex(&t, base_de(c, u), 4); tx_pon(&t, " (HuC6280).\n");
        tx_pon(&t, "; Hecho por el Deconstructor de SOMA. Lo que se ejecut\303\263 al jugar (y lo que se sigue de ah\303\255) va como instrucciones;\n");
        tx_pon(&t, "; lo dem\303\241s, como datos (db). Las etiquetas (L03_E012) son destinos: banco 3, direcci\303\263n $E012. Las tablas de saltos\n");
        tx_pon(&t, "; van como dw L_ (o db <L_ y db >L_ si van partidas; con -1 las del truco de rts). Las cifras dicen el tama\303\261o: lda $10\n");
        tx_pon(&t, "; es de la p\303\241gina cero (en $2010) y lda $2010 absoluto. Se puede editar: \302\253Reconstruir\302\273 lo vuelve a montar.\n\n");
        tx_pon(&t, "    rom $"); tx_hex(&t, ini, 6); tx_pon(&t, "\n    org $"); tx_hex(&t, base_de(c, u), 4); tx_pon(&t, "\n\n");
        uint8_t pend[16]; uint32_t np = 0;
        while (ir < nr && rg[ir].off + rg[ir].len <= ini) ir++;
        for (uint32_t o = ini; o < fin; ) {
            int en_rg = ir < nr && rg[ir].off == o;
            uint32_t sig = ir < nr && rg[ir].off < fin ? rg[ir].off : fin;
            const struct tabla *tb = !en_rg && c->tini && bit(c->tini, o) ? tabla_en(c, o) : 0;
            uint32_t tlen = tb ? tb->n * (tb->tipo == TB_W ? 2u : 1u) : 0;
            if (tb && o + tlen > sig) tb = 0;
            int l = 0; uint16_t d = 0; int fl = 0;
            if (!en_rg && !tb && bit(codigo, o)) { l = instr_ok(c, o, &d, &fl); if (o + (uint32_t)l > sig) l = 0; for (int x = 1; x < l; x++) if (c->tabmap && bit(c->tabmap, o + (uint32_t)x)) l = 0; }
            int lab = !intento && !en_rg && (l || tb) && bit(etiq, o);
            int vec = u == 0 && o == ini + 0x1FF6 && c->org[0] == 7;
            if ((en_rg || tb || l || np == 16 || vec) && np) { dato_linea(&t, pend, np); r->datos += np; cob[u * COB_N + COB_DATOS] += np; np = 0; }
            if (vec) tx_pon(&t, "    ; los vectores: IRQ2, IRQ1 (el video), el temporizador, NMI y el arranque\n");
            if (lab) { char e[24]; nombre_etiq(c, e, o); tx_pon(&t, e); tx_pon(&t, ":\n"); }
            if (en_rg) {
                struct region *q = &rg[ir];
                if (q->tipo == RG_GRAF) {
                    if (q->archivo[6] == 'p') tx_pon(&t, "    ; parecen gr\303\241ficos: no se vieron al jugar\n");
                    tx_pon(&t, "    incpng \""); tx_pon(&t, q->archivo); tx_pon(&t, q->fmt == TEJA_PCESPR ? "\", pcespr, " : "\", snes, "); tx_num(&t, q->ntejas); tx_c(&t, '\n');
                } else { tx_pon(&t, "    incpal \""); tx_pon(&t, q->archivo); tx_pon(&t, "\", "); tx_num(&t, q->len / 2); tx_c(&t, '\n'); }
                cob[u * COB_N + (q->tipo == RG_GRAF ? COB_GRAF : COB_OTRO)] += q->len;
                o += q->len; ir++; continue;
            }
            if (tb) {
                int es_vec = u == 0 && tb->n == 1 && o >= ini + 0x1FF6 && o < ini + 0x2000;
                if (!es_vec) { tx_pon(&t, "    ; tabla de saltos ("); tx_num(&t, tb->n); tx_pon(&t, tb->tipo == TB_W ? " direcciones" : tb->tipo == TB_LO ? " bytes bajos" : " bytes altos");
                               tx_pon(&t, tb->menos1 ? ", menos 1: el truco de rts)\n" : ")\n"); }
                for (uint32_t k = 0; k < tb->n; k++) {
                    uint32_t lo = tb->tipo == TB_HI ? tb->par : tb->off, hi = tb->tipo == TB_W ? NADA : tb->tipo == TB_HI ? tb->off : tb->par;
                    uint16_t dd = entrada(c, lo, hi, k, tb->menos1);
                    uint32_t tt = off_de(c, tb->u, dd);
                    int con = !intento && tt != NADA && tt < c->n && bit(etiq, tt) && dir_de(c, tt) == dd;
                    char e1[24]; if (con) nombre_etiq(c, e1, tt);
                    if (tb->tipo == TB_W) {
                        tx_pon(&t, "    dw ");
                        if (con) { tx_pon(&t, e1); if (tb->menos1) tx_pon(&t, "-1"); }
                        else { tx_c(&t, '$'); tx_hex(&t, (uint32_t)(c->rom[o + k * 2] | c->rom[o + k * 2 + 1] << 8), 4); }
                    } else {
                        tx_pon(&t, "    db ");
                        if (con) { tx_c(&t, tb->tipo == TB_LO ? '<' : '>'); tx_pon(&t, e1); if (tb->menos1) tx_pon(&t, "-1"); }
                        else { tx_c(&t, '$'); tx_hex(&t, c->rom[o + k], 2); }
                    }
                    tx_c(&t, '\n');
                }
                cob[u * COB_N + COB_TABLA] += tlen;
                o += tlen; continue;
            }
            if (l) {
                char ins[64]; gn.o = o; huc_dis(c->rom + o, fin - o, dir_de(c, o), ins, sizeof ins, etiqueta, &gn, 0, 0);
                tx_pon(&t, "    "); tx_pon(&t, ins); tx_c(&t, '\n');
                cob[u * COB_N + COB_CODIGO] += (uint32_t)l;
                r->instrucciones++; o += (uint32_t)l; continue;
            }
            pend[np++] = c->rom[o]; o++;
        }
        if (np) { dato_linea(&t, pend, np); r->datos += np; cob[u * COB_N + COB_DATOS] += np; }
        char ruta[40]; struct tx rn; dzero(&rn, sizeof rn); tx_pon(&rn, "codigo/banco_"); tx_hex(&rn, u, cifras(c)); tx_pon(&rn, ".asm"); dcp(ruta, rn.d ? rn.d : "", sizeof ruta); tx_libera(&rn);
        if (mfs_texto(m, ruta, &t)) { deco_free(codigo); deco_free(etiq); deco_free(cob); return DECO_E_MEMORIA; }
        tx_pon(mapa, "archivo "); tx_pon(mapa, ruta); tx_c(mapa, '\n');
        r->codigo_archivos++;
    }
    int x = cobertura(c, m, cob);
    deco_free(codigo); deco_free(etiq); deco_free(cob);
    return x ? DECO_E_MEMORIA : 0;
}

/* ---------------------------------------------------------------- el sonido */
static void vgm_espera(struct tx *t, uint32_t d)
{
    while (d) {
        if (d == 735) { tx_c(t, (char)0x62); return; }
        if (d == 882) { tx_c(t, (char)0x63); return; }
        if (d <= 16) { tx_c(t, (char)(0x70 + d - 1)); return; }
        uint32_t k = d > 65535 ? 65535 : d;
        tx_c(t, (char)0x61); tx_c(t, (char)(k & 255)); tx_c(t, (char)(k >> 8)); d -= k;
    }
}
static void le32(uint8_t *p, uint32_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); p[2] = (uint8_t)(v >> 16); p[3] = (uint8_t)(v >> 24); }
/* el VGM del HuC6280 (orden $B9): lo de antes de la escena va de golpe (deja el chip como estaba: las ondas, el canal elegido) */
static int hace_vgm(struct cap *c, struct mfs *m, const char *ruta, uint32_t s0, uint32_t s1)
{
    struct tx t; dzero(&t, sizeof t);
    for (int i = 0; i < 0x100; i++) tx_c(&t, 0);
    uint32_t e = 0;
    for (; e < c->nev && c->ev[e].t < s0; e++) { tx_c(&t, (char)0xB9); tx_c(&t, (char)c->ev[e].r); tx_c(&t, (char)c->ev[e].v); }
    uint32_t ahora = s0;
    for (; e < c->nev && c->ev[e].t < s1; e++) {
        const struct ev *v = &c->ev[e];
        if (v->t > ahora) { vgm_espera(&t, v->t - ahora); ahora = v->t; }
        tx_c(&t, (char)0xB9); tx_c(&t, (char)v->r); tx_c(&t, (char)v->v);
    }
    if (s1 > ahora) vgm_espera(&t, s1 - ahora);
    tx_c(&t, (char)0x66);
    if (t.err || !t.d) { tx_libera(&t); return -1; }
    uint8_t *h = (uint8_t *)t.d;
    h[0] = 'V'; h[1] = 'g'; h[2] = 'm'; h[3] = ' ';
    le32(h + 0x04, t.n - 4); le32(h + 0x08, 0x161); le32(h + 0x18, s1 - s0); le32(h + 0x34, 0x100 - 0x34); le32(h + 0xA4, 3579545u);
    uint8_t *d = (uint8_t *)t.d; uint32_t n = t.n; t.d = 0;
    return mfs_pon(m, ruta, d, n);
}
static int hace_wav(struct mfs *m, const char *ruta, const int16_t *s, uint32_t pares)
{
    uint32_t n = 44 + pares * 4; uint8_t *d = (uint8_t *)deco_alloc(n); if (!d) return -1;
    const char *cab = "RIFF"; for (int i = 0; i < 4; i++) d[i] = (uint8_t)cab[i];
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
        char r1[48], r2[48]; struct tx t; dzero(&t, sizeof t);
        tx_pon(&t, "musica/escena_"); tx_num(&t, (nesc + 1) / 10); tx_num(&t, (nesc + 1) % 10);
        dcp(r1, t.d ? t.d : "", sizeof r1); tx_libera(&t);
        dcp(r2, r1, sizeof r2); { uint32_t k = dl(r1); dcp(r1 + k, ".vgm", sizeof r1 - k); dcp(r2 + k, ".wav", sizeof r2 - k); }
        if (hace_vgm(c, m, r1, a * win, z * win) || hace_wav(m, r2, c->wav + a * win * 2, (z - a) * win)) break;
        nesc++;
    }
    return nesc;
}

/* ---------------------------------------------------------------- todo */
static const char *const LEEME =
    "El Deconstructor de SOMA (PC Engine y TurboGrafx-16)\n"
    "====================================================\n\n"
    "Esta carpeta es un juego desmontado. Con ella se vuelve a montar la ROM: en la ficha del juego, \302\253Reconstruir\302\273\n"
    "(o en la Terminal: megadrive reconstruye <juego>). Sin tocar nada, la ROM sale id\303\251ntica a la original.\n\n"
    "juego.txt      los datos del juego (tama\303\261o, si es un volcado de la TurboGrafx con los bits al rev\303\251s) y su ficha\n"
    "mapa.txt       qu\303\251 hay en cada trozo de la ROM y en qu\303\251 archivo. No lo cambies.\n"
    "codigo/        el programa en ensamblador del HuC6280 (un 65C02 con las instrucciones de Hudson: tam, tma, st0, tii...),\n"
    "               un archivo por banco de 8 KB, con la direcci\303\263n en que se ejecuta. Lo que se ejecut\303\263 al jugar va como\n"
    "               instrucciones; lo dem\303\241s, como datos (db). Se puede editar. Directivas: rom, org, db, dw, ds, incpng, incpal.\n"
    "tiles/         los gr\303\241ficos que est\303\241n en la ROM, en grises (blanco el color 0): rom_*.png los tiles de 8x8 del fondo,\n"
    "               spr_*.png los patrones de 16x16 de los sprites. parece_*.png: datos que no se vieron pero tienen forma\n"
    "               de tiles. no_en_rom*.png: los que se vieron pero no est\303\241n tal cual (comprimidos): no se editan aqu\303\255.\n"
    "sprites/       los sprites como se vieron, con sus colores (el rosa es transparente).\n"
    "fondos/        el fondo (256x224) con sus colores. Si cambias un sprite o un fondo, el cambio va a sus tiles.\n"
    "paletas/       paletas.png: las que se vieron (512 colores cada una). rom_*.txt: las que est\303\241n en la ROM, un color\n"
    "               por l\303\255nea en el formato de la consola ($0GRB de 3 bits cada uno): se pueden editar.\n"
    "musica/        lo que son\303\263, por escenas: VGM (lo que se mand\303\263 al sonido del HuC6280) y WAV.\n"
    "cobertura.txt  cu\303\241nto de la ROM es c\303\263digo, tablas de saltos, gr\303\241ficos o datos, banco a banco, y c\303\263mo se explor\303\263.\n"
    "vista_previa.png  un vistazo.\n\n"
    "Solo con juegos que tengas derecho a desmontar: los libres, o los tuyos.\n";
static void escala(uint32_t *d, uint32_t dw, uint32_t dx, uint32_t dy, uint32_t w, uint32_t h, const uint32_t *s, uint32_t sw, uint32_t sh)
{
    for (uint32_t y = 0; y < h; y++) for (uint32_t x = 0; x < w; x++) { uint32_t v = s[(y * sh / h) * sw + x * sw / w]; if (v != TRANSP) d[(dy + y) * dw + dx + x] = v; }
}
static void libera_cap(struct cap *c)
{
    if (c->s) deco_free(c->s);
    if (c->copia) deco_free(c->copia);
    if (c->recta) deco_free(c->recta);
    if (c->ejec) deco_free(c->ejec);
    if (c->ini_b) deco_free(c->ini_b);
    if (c->vent) deco_free(c->vent);
    if (c->visto) deco_free(c->visto);
    if (c->dmap) deco_free(c->dmap);
    if (c->tv) deco_free(c->tv);
    if (c->tvh) deco_free(c->tvh);
    if (c->fon_ult) deco_free(c->fon_ult);
    if (c->ev) deco_free(c->ev);
    if (c->wav) deco_free(c->wav);
    if (c->tab) deco_free(c->tab);
    if (c->tabmap) deco_free(c->tabmap);
    if (c->tini) deco_free(c->tini);
    for (uint32_t i = 0; i < c->nspr; i++) { deco_free(c->spr[i].px); deco_free(c->spr[i].c); }
    for (uint32_t i = 0; i < c->nfon; i++) { deco_free(c->fon[i].px); deco_free(c->fon[i].c); }
}
static void dos(struct tx *t, uint32_t v) { if (v < 100) tx_c(t, '0'); if (v < 10) tx_c(t, '0'); tx_num(t, v); }
void deco_pce_suelta(void *cap) { struct cap *c = (struct cap *)cap; if (c) { libera_cap(c); deco_free(c); } }

int deco_pce_deshace(const uint8_t *rom_orig, uint32_t n, const char *nombre, const char *ficha, const struct deco_es *es,
                     struct mfs *m, struct deco_res *r, char *err, uint32_t cap_err, int intento, void **captura)
{
    uint32_t ini = ini_de(n);
    if (n < ini + 0x2000 || n > PCE_ROM_MAX || ((n - ini) & 0x1FFF)) { derr(err, cap_err, "Esta ROM no es de PC Engine (o no tiene un tama\303\261o de bancos de 8 KB enteros).", "", ""); return DECO_E_ROM; }
    struct cap *c = (struct cap *)*captura;
    if (c) for (uint32_t i = 0; i < c->ntv; i++) c->tv[i].off = -1;
    else {
        c = (struct cap *)deco_alloc((uint32_t)sizeof *c);
        if (!c) return DECO_E_MEMORIA;
        dzero(c, sizeof *c);
        c->n = n; c->ini = ini; c->nu = (n - ini) / UNIDAD;
        c->s = (struct pce *)deco_alloc((uint32_t)sizeof(struct pce)); c->copia = (uint8_t *)deco_alloc(n); c->recta = (uint8_t *)deco_alloc(n);
        c->ejec = (uint8_t *)deco_alloc(n / 8 + 1); c->ini_b = (uint8_t *)deco_alloc(n / 8 + 1);
        c->vent = (uint32_t (*)[8])deco_alloc(c->nu * 32); c->vb = c->nu / 8 + 1; c->visto = (uint8_t *)deco_alloc(8 * c->vb);
        c->dmap_cap = 16384; c->dmap = (uint32_t *)deco_alloc(c->dmap_cap * 8);
        c->tv = (struct tv *)deco_alloc(TV_MAX * (uint32_t)sizeof(struct tv)); c->tvh_cap = TV_MAX * 2; c->tvh = (uint32_t *)deco_alloc(c->tvh_cap * 4);
        c->fon_ult = (uint32_t *)deco_alloc(896 * 4); c->ev = (struct ev *)deco_alloc(EV_MAX * (uint32_t)sizeof(struct ev));
        if (!c->s || !c->copia || !c->recta || !c->ejec || !c->ini_b || !c->vent || !c->visto || !c->dmap || !c->tv || !c->tvh || !c->fon_ult || !c->ev) { libera_cap(c); deco_free(c); return DECO_E_MEMORIA; }
        dzero(c->s, sizeof(struct pce)); dmov(c->copia, rom_orig, n); dmov(c->recta, rom_orig, n);
        c->reves = pce_al_reves(rom_orig + ini, n - ini);
        if (c->reves) deco_pce_al_reves(c->recta, n);                    /* se desmonta derecha; se monta como estaba */
        c->rom = c->recta;
        dzero(c->ejec, n / 8 + 1); dzero(c->ini_b, n / 8 + 1); dzero(c->vent, c->nu * 32); dzero(c->visto, 8 * c->vb); dzero(c->dmap, c->dmap_cap * 8); dzero(c->tvh, c->tvh_cap * 4);
        for (int i = 0; i < 896; i++) c->fon_ult[i] = 0xFFFFFFFFu;
        int x = juega(c, es);
        if (x) { if (x == DECO_E_ROM) derr(err, cap_err, "La consola no arranca con esta ROM.", "", ""); libera_cap(c); deco_free(c); return x; }
        pon_orgs(c);
        *captura = c;
    }
    const uint8_t *rom = c->rom;
    if (es->fase) es->fase(es->ctx, DECO_F_GRAFICOS, 0);
    for (uint32_t i = 0; i < n; i++) if (bit(c->ejec, i)) r->ejecutado++;
    struct region *rg = (struct region *)deco_alloc(4096 * (uint32_t)sizeof *rg);
    if (!rg) return DECO_E_MEMORIA;
    uint32_t nr = 0;
    if (intento < 2) { nr = busca_fmt(c, rg, nr, 4096, TEJA_PCESPR); nr = busca_fmt(c, rg, nr, 4096, TEJA_SNES); orden_rg(rg, nr); nr = busca_paletas(c, rg, nr, 4096); }
    c->parece_zonas = c->parece_tejas = 0;
    if (intento < 2) nr = parecen_graficos(c, rg, nr, 4096);
    r->rom_tam = n; r->tiles_vistos = c->ntv; r->sprites = c->nspr; r->fondos = c->nfon; r->paletas = c->npal;
    int fallo = 0;
    const uint32_t *G = grises16();
    for (uint32_t i = 0; i < nr && !fallo; i++) {
        struct region *q = &rg[i];
        if (q->tipo == RG_GRAF) {
            uint32_t w, h; uint32_t *px = hoja_hace(q->fmt, rom + q->off, q->ntejas, G, &w, &h);
            if (!px || mfs_png(m, q->archivo, px, w, h)) fallo = 1;
            if (px) deco_free(px);
            r->graficos++; r->tiles_rom += q->ntejas;
        } else {
            struct tx t; dzero(&t, sizeof t);
            tx_pon(&t, "; paletas de la PC Engine que est\303\241n en la ROM ($"); tx_hex(&t, q->off - c->ini, 6); tx_pon(&t, "): un color por l\303\255nea, en el\n");
            tx_pon(&t, "; formato de la consola: $0GRB con 3 bits por color (verde, rojo, azul). Al lado, como #RRGGBB.\n");
            for (uint32_t k = 0; k < q->len / 2; k++) {
                uint32_t v = (uint32_t)(rom[q->off + k * 2] | rom[q->off + k * 2 + 1] << 8);
                if (k && k % 16 == 0) tx_c(&t, '\n');
                tx_c(&t, '$'); tx_hex(&t, v, 4); tx_pon(&t, "    ; #"); tx_hex(&t, pce_rgb((uint16_t)(v & 0x1FF)) & 0xFFFFFF, 6); tx_c(&t, '\n');
            }
            if (mfs_texto(m, q->archivo, &t)) fallo = 1;
            r->paletas++;
        }
    }
    for (int f = 0; f < 2 && !fallo; f++) {
        int fmt = f ? TEJA_PCESPR : TEJA_SNES; uint32_t tb = teja_bytes(fmt), nf = 0;
        for (uint32_t i = 0; i < c->ntv; i++) if (c->tv[i].fmt == fmt && c->tv[i].off < 0) nf++;
        r->tiles_fuera += nf;
        if (!nf) continue;
        uint8_t *d = (uint8_t *)deco_alloc(nf * tb);
        if (d) { uint32_t k = 0; for (uint32_t i = 0; i < c->ntv; i++) if (c->tv[i].fmt == fmt && c->tv[i].off < 0) dmov(d + tb * k++, c->tv[i].b, tb);
                 uint32_t w, h; uint32_t *px = hoja_hace(fmt, d, nf, G, &w, &h);
                 if (!px || mfs_png(m, f ? "tiles/no_en_rom_spr.png" : "tiles/no_en_rom.png", px, w, h)) fallo = 1;
                 if (px) deco_free(px);
                 deco_free(d); }
    }
    struct tx vis; dzero(&vis, sizeof vis);
    tx_pon(&vis, "# vistas.txt: de qu\303\251 tile (8x8) o patr\303\263n (16x16) de la ROM sale cada trozo de los sprites y los fondos. No lo cambies.\n");
    tx_pon(&vis, "# c x y desplazamiento espejos(1 horizontal, 2 vertical) firma colores\n");
    for (int tipo = 0; tipo < 2 && !fallo; tipo++) {
        uint32_t nv = tipo ? c->nfon : c->nspr;
        for (uint32_t i = 0; i < nv && !fallo; i++) {
            struct vista *v = tipo ? &c->fon[i] : &c->spr[i];
            struct tx rn; dzero(&rn, sizeof rn); tx_pon(&rn, tipo ? "fondos/fondo_" : "sprites/sprite_"); dos(&rn, i + 1); tx_pon(&rn, ".png");
            char ruta[48]; dcp(ruta, rn.d ? rn.d : "", sizeof ruta); tx_libera(&rn);
            if (mfs_png(m, ruta, v->px, v->w, v->h)) { fallo = 1; break; }
            tx_pon(&vis, "vista \""); tx_pon(&vis, ruta); tx_pon(&vis, v->fmt == TEJA_PCESPR ? "\" pcespr\n" : "\" snes\n");
            for (uint32_t k = 0; k < v->nc; k++) {
                const struct celda *q = &v->c[k]; int32_t off = c->tv[q->tv].off;
                if (off < 0 || c->tv[q->tv].fmt != v->fmt) continue;
                tx_pon(&vis, "c "); tx_num(&vis, q->x); tx_c(&vis, ' '); tx_num(&vis, q->y); tx_c(&vis, ' '); tx_hex(&vis, (uint32_t)off, 6); tx_c(&vis, ' '); tx_num(&vis, q->fl); tx_c(&vis, ' ');
                tx_hex(&vis, q->hash, 8);
                for (int z = 0; z < 16; z++) { tx_c(&vis, ' '); tx_hex(&vis, q->col[z] & 0xFFFFFF, 6); }
                tx_c(&vis, '\n');
            }
        }
    }
    if (!fallo && mfs_texto(m, "vistas.txt", &vis)) fallo = 1;
    if (vis.d) tx_libera(&vis);
    if (!fallo && c->npal) {
        uint32_t w = 16 * 6, h = c->npal * 32 * 6 + (c->npal - 1) * 4; uint32_t *px = (uint32_t *)deco_alloc(w * h * 4);
        if (px) {
            for (uint32_t i = 0; i < w * h; i++) px[i] = 0xFF101826u;
            for (uint32_t p = 0; p < c->npal; p++) for (uint32_t k = 0; k < 512; k++) {
                uint32_t col = 0xFF000000u | pce_rgb((uint16_t)((c->pal[p][k * 2] | c->pal[p][k * 2 + 1] << 8) & 0x1FF));
                for (uint32_t y = 0; y < 6; y++) for (uint32_t x = 0; x < 6; x++) px[(p * 196 + (k / 16) * 6 + y) * w + (k % 16) * 6 + x] = col;
            }
            if (mfs_png(m, "paletas/paletas.png", px, w, h)) fallo = 1;
            deco_free(px);
        }
    }
    if (!fallo) { if (es->fase) es->fase(es->ctx, DECO_F_SONIDO, 0); r->musicas = musica(c, m); }
    struct tx mapa_t; dzero(&mapa_t, sizeof mapa_t);
    if (!fallo) {
        if (es->fase) es->fase(es->ctx, DECO_F_CODIGO, 0);
        tx_pon(&mapa_t, "# mapa.txt: lo que lee el Deconstructor de SOMA para volver a montar la ROM. No lo cambies.\n");
        tx_pon(&mapa_t, "formato: 1\nconsola: pce\nrom: "); tx_num(&mapa_t, n); tx_pon(&mapa_t, "\ncpu: huc6280\n");
        if (c->reves) tx_pon(&mapa_t, "bits: al reves   (un volcado de la TurboGrafx: la carpeta va derecha y la ROM se monta como estaba)\n");
        struct tx cod; dzero(&cod, sizeof cod);
        if (hace_codigo(c, rg, nr, m, intento, r, &cod)) fallo = 1;
        tx_pon(&mapa_t, "resumen:");
        uint32_t v[] = { r->codigo_archivos, r->instrucciones, r->datos, r->graficos, r->tiles_rom, r->tiles_vistos, r->tiles_fuera, r->sprites, r->fondos, r->paletas, r->musicas, r->ondas, r->ejecutado, n };
        for (uint32_t i = 0; i < sizeof v / sizeof v[0]; i++) { tx_c(&mapa_t, ' '); tx_num(&mapa_t, v[i]); }
        tx_pon(&mapa_t, "\n# codigo, en este orden\n");
        tx_pon(&mapa_t, cod.d ? cod.d : ""); tx_libera(&cod);
        tx_pon(&mapa_t, "# los trozos de la ROM que no son codigo ni datos: desde hasta tipo archivo\n");
        for (uint32_t i = 0; i < nr; i++) { tx_pon(&mapa_t, "trozo "); tx_hex(&mapa_t, rg[i].off, 6); tx_c(&mapa_t, ' '); tx_hex(&mapa_t, rg[i].off + rg[i].len, 6); tx_pon(&mapa_t, rg[i].tipo == RG_GRAF ? " graficos " : " paleta "); tx_pon(&mapa_t, rg[i].archivo); tx_c(&mapa_t, '\n'); }
        if (mfs_texto(m, "mapa.txt", &mapa_t)) fallo = 1;
    }
    if (mapa_t.d) tx_libera(&mapa_t);
    if (!fallo) {
        struct tx t; dzero(&t, sizeof t);
        tx_pon(&t, "# juego.txt: hecho por el Deconstructor de SOMA (formato 1)\n");
        tx_pon(&t, "titulo: "); tx_pon(&t, nombre); tx_pon(&t, "\nconsola: PC Engine\n");
        tx_pon(&t, "tama\303\261o: "); tx_num(&t, n); tx_pon(&t, " bytes ("); tx_num(&t, c->nu); tx_pon(&t, " bancos de 8 KB)\ncrc32: "); tx_hex(&t, deco_crc32(rom_orig, n), 8);
        tx_pon(&t, "\nsha256: "); tx_sha(&t, rom_orig, n); tx_c(&t, '\n');
        if (ini) tx_pon(&t, "copiadora: 512 bytes delante (codigo/copiadora.asm)\n");
        if (c->reves) tx_pon(&t, "volcado: de la TurboGrafx-16, con los bits de cada byte al rev\303\251s (la carpeta va derecha)\n");
        if (n - ini > 0x100000u) tx_pon(&t, "mapeador: el de Street Fighter II (bancos de 512 KB en $40-$7F)\n");
        tx_pon(&t, "\n# c\303\263mo se hizo\njugado: "); tx_num(&t, CUADROS); tx_pon(&t, " cuadros (30 segundos) con pulsaciones de mando a ratos, y ");
        tx_num(&t, c->cuadros_expl); tx_pon(&t, " explorando por ramas ("); tx_num(&t, c->ramas); tx_pon(&t, " partidas guardadas); ver cobertura.txt\n");
        tx_pon(&t, "ejecutado: "); tx_num(&t, r->ejecutado); tx_pon(&t, " bytes de la ROM\ninstrucciones: "); tx_num(&t, r->instrucciones); tx_pon(&t, "\ndatos: "); tx_num(&t, r->datos); tx_pon(&t, " bytes\n");
        tx_pon(&t, "graficos: "); tx_num(&t, r->graficos); tx_pon(&t, " regiones, "); tx_num(&t, r->tiles_rom); tx_pon(&t, " tiles y patrones (de "); tx_num(&t, r->tiles_vistos); tx_pon(&t, " vistos; "); tx_num(&t, r->tiles_fuera); tx_pon(&t, " no est\303\241n tal cual en la ROM)\n");
        tx_pon(&t, "sprites: "); tx_num(&t, r->sprites); tx_pon(&t, "\nfondos: "); tx_num(&t, r->fondos); tx_pon(&t, "\npaletas: "); tx_num(&t, r->paletas); tx_pon(&t, "\nmusica: "); tx_num(&t, r->musicas); tx_pon(&t, " escenas\n");
        if (intento == 1) tx_pon(&t, "nota: los saltos van con n\303\272meros, sin etiquetas (con etiquetas no sal\303\255a la misma ROM)\n");
        if (intento >= 2) tx_pon(&t, "nota: todo el c\303\263digo va como datos (con instrucciones no sal\303\255a la misma ROM)\n");
        if (ficha && ficha[0]) { tx_pon(&t, "\n# la ficha de la Juegoteca\n"); tx_pon(&t, ficha); if (ficha[dl(ficha) - 1] != '\n') tx_c(&t, '\n'); }
        if (mfs_texto(m, "juego.txt", &t)) fallo = 1;
        struct tx l; dzero(&l, sizeof l); tx_pon(&l, LEEME); if (mfs_texto(m, "LEEME.txt", &l)) fallo = 1;
    }
    if (!fallo) {
        uint32_t W = 320, H = 180; uint32_t *px = (uint32_t *)deco_alloc(W * H * 4);
        if (px) {
            for (uint32_t i = 0; i < W * H; i++) px[i] = 0xFF101826u;
            if (c->nfon) { uint32_t mj = 0; for (uint32_t i = 1; i < c->nfon; i++) if (c->fon[i].nc > c->fon[mj].nc) mj = i;
                           escala(px, W, 4, 4, 172, 150, c->fon[mj].px, 256, 224); }
            uint32_t x = 184, y = 4, alto = 0;
            for (uint32_t i = 0; i < c->nspr; i++) {
                uint32_t w = c->spr[i].w, h = c->spr[i].h; if (w <= 32 && h <= 32) { w *= 2; h *= 2; }
                if (x + w > W - 4) { x = 184; y += alto + 4; alto = 0; }
                if (y + h > H - 4) break;
                escala(px, W, x, y, w, h, c->spr[i].px, c->spr[i].w, c->spr[i].h);
                x += w + 4; if (h > alto) alto = h;
            }
            if (mfs_png(m, "vista_previa.png", px, W, H)) fallo = 1;
            if (!intento) { if (r->previa) deco_free(r->previa); r->previa = px; r->prev_w = W; r->prev_h = H; } else deco_free(px);
        }
    }
    deco_free(rg);
    if (fallo) { derr(err, cap_err, "Sin memoria para hacer la carpeta.", "", ""); return DECO_E_MEMORIA; }
    return 0;
}
