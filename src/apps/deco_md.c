/* SOMA_734_DECONSTRUCTOR_MD: la Mega Drive en el Deconstructor (ver deco.h; la Game Boy esta en deco_gb.c, que hace lo mismo).
 *  1. Se juega solo 30 segundos (1800 cuadros) con pulsaciones de mando a ratos: el nucleo de la Mega Drive (md_core.c) avisa de
 *     cada instruccion del 68000 (que bytes de la ROM son codigo) y de cada escritura al YM2612 y al SN76489 (para el VGM); cada 6
 *     cuadros se mira la VRAM (tiles de 4 bits), la CRAM (las 4 paletas), la tabla de sprites y el plano A.
 *  2. Los tiles vistos se buscan en la ROM (32 bytes): las tiradas son regiones de graficos (tiles/, incpng 4bpp). Las paletas
 *     de 16 colores que esten en la ROM, en texto (paletas/, incpal).
 *  3. El codigo: un archivo por cada 64 KB (codigo/rom_00.asm...), con el ensamblador del 68000 de deco_68k.c. Cada instruccion se
 *     comprueba antes de escribirla (el texto vuelve a dar sus bytes); si no, va como datos.
 *  4. La musica: VGM (YM2612 y SN76489, como la consola) y WAV de lo que sono. */
#include "deco.h"
#include "deco_int.h"
#include "md_core.h"


#define CUADROS   1800
#define CADA      6
#define TV_MAX    16384
#define SPR_MAX   120
#define FON_MAX   12
#define PAL_MAX   256
#define EV_MAX    (1u << 21)
#define MATCH_MAX (1u << 20)
#define MCLK      53693175u
#define TRANSP    0xFFFF00FFu
#define ARCH_TAM  0x10000u                                               /* cada archivo de codigo: 64 KB */

struct tv { uint8_t b[32]; uint32_t h; int32_t off; };
struct celda { uint16_t x, y; uint32_t tv; uint8_t fl; uint32_t col[16]; uint32_t hash; };
struct vista { uint32_t *px; uint16_t w, h; struct celda *c; uint32_t nc; uint32_t firma; };
struct ev { uint32_t t; uint8_t chip, puerto, v; };
struct cap {
    struct md *m; const uint8_t *rom; uint32_t n;
    uint8_t *ini;                                                       /* bits: inicio de instruccion ejecutada */
    struct tv *tv; uint32_t ntv; uint32_t *tvh; uint32_t tvh_cap;
    struct vista spr[SPR_MAX]; uint32_t nspr;
    struct vista fon[FON_MAX]; uint32_t nfon; uint32_t *fon_ult;
    uint8_t pal[PAL_MAX][32]; uint32_t npal;
    struct ev *ev; uint32_t nev;
    int16_t *wav; uint32_t nwav, capwav;
    int sin_mem;
};
static int bit(const uint8_t *m, uint32_t i) { return m[i >> 3] >> (i & 7) & 1; }
static void pon_bit(uint8_t *m, uint32_t i) { m[i >> 3] |= (uint8_t)(1u << (i & 7)); }
static void quita_bit(uint8_t *m, uint32_t i) { m[i >> 3] &= (uint8_t)~(1u << (i & 7)); }
static uint32_t rgb9(uint16_t w) { uint32_t r = (w >> 1 & 7) * 36, g = (w >> 5 & 7) * 36, b = (w >> 9 & 7) * 36; return 0xFF000000u | r << 16 | g << 8 | b; }

static void traza(void *ctx, uint32_t pc) { struct cap *c = (struct cap *)ctx; if (pc < c->n && !(pc & 1)) pon_bit(c->ini, pc); }
static void oye(void *ctx, int chip, int puerto, uint8_t v, int64_t mclk)
{
    struct cap *c = (struct cap *)ctx;
    if (c->nev >= EV_MAX || mclk < 0) return;
    struct ev *e = &c->ev[c->nev++]; e->t = (uint32_t)((uint64_t)mclk * 44100u / MCLK); e->chip = (uint8_t)chip; e->puerto = (uint8_t)puerto; e->v = v;
}
static uint16_t mando(uint32_t f)
{
    if (f < 120) return 0;
    uint32_t k = f - 120; uint16_t b = 0;
    if ((k < 600 && k % 120 < 6) || k % 600 < 6) b |= MD_START;
    if (k > 200 && k % 37 < 4) b |= MD_A;
    if (k > 260 && k % 41 < 4) b |= MD_C;
    if (k > 300 && k % 89 < 3) b |= MD_B;
    if (k > 240) { uint32_t m = (k / 30) % 8; b |= m < 4 ? MD_DCHA : m == 4 ? MD_IZQ : m == 5 ? MD_ARRIBA : m == 6 ? MD_ABAJO : 0; }
    return b;
}
/* ---------------------------------------------------------------- tiles vistos */
static int trivial(const uint8_t *b, uint32_t n) { for (uint32_t i = 1; i < n; i++) if (b[i] != b[0]) return 0; return 1; }
static int32_t tv_pon(struct cap *c, const uint8_t *b)
{
    uint32_t h = fnv(b, 32), i = h & (c->tvh_cap - 1);
    while (c->tvh[i]) { struct tv *t = &c->tv[c->tvh[i] - 1]; int ig = 1; for (int k = 0; k < 32; k++) if (t->b[k] != b[k]) { ig = 0; break; } if (ig) return (int32_t)(c->tvh[i] - 1); i = (i + 1) & (c->tvh_cap - 1); }
    if (c->ntv >= TV_MAX) return -1;
    struct tv *t = &c->tv[c->ntv]; dmov(t->b, b, 32); t->h = h; t->off = -1;
    c->tvh[i] = ++c->ntv;
    return (int32_t)(c->ntv - 1);
}
static void dibuja(uint32_t *px, uint32_t w, uint32_t x0, uint32_t y0, const uint8_t *tb, int fl, const uint32_t *col, int transp)
{
    uint8_t idx[64]; teja_lee(TEJA_4BPP, tb, idx);
    for (int y = 0; y < 8; y++) for (int x = 0; x < 8; x++) {
        uint8_t v = idx[(fl & 2 ? 7 - y : y) * 8 + (fl & 1 ? 7 - x : x)];
        if (transp && !v) continue;
        px[(y0 + (uint32_t)y) * w + x0 + (uint32_t)x] = col[v];
    }
}
/* se puede volver del dibujo al tile: cada color que usa el tile se lee como su indice (paletas con colores repetidos) */
static int reversible(const uint8_t *tb, const uint32_t *col)
{
    uint8_t idx[64]; teja_lee(TEJA_4BPP, tb, idx);
    for (int i = 0; i < 64; i++) if (color_cerca(col[idx[i]], col, 16) != idx[i]) return 0;
    return 1;
}
static uint32_t celda_hash(const uint32_t *px, uint32_t w, uint32_t x0, uint32_t y0, const uint32_t *col)
{
    uint8_t idx[64];
    for (int y = 0; y < 8; y++) for (int x = 0; x < 8; x++) idx[y * 8 + x] = (uint8_t)color_cerca(px[(y0 + (uint32_t)y) * w + x0 + (uint32_t)x], col, 16);
    return fnv(idx, 64);
}
static void paleta(const struct vdp *v, int p, uint32_t *col) { for (int k = 0; k < 16; k++) col[k] = rgb9(v->cram[p * 16 + k]); }
/* ---------------------------------------------------------------- una foto de la memoria de video */
static void foto(struct cap *c)
{
    struct vdp *v = &c->m->vdp;
    if (!(v->reg[1] & 0x40)) return;                                     /* pantalla apagada */
    for (uint32_t i = 0; i < 2048; i++) { const uint8_t *b = v->vram + i * 32; if (!trivial(b, 32)) tv_pon(c, b); }
    for (int p = 0; p < 4; p++) {
        uint8_t b[32]; for (int k = 0; k < 16; k++) { b[k * 2] = (uint8_t)(v->cram[p * 16 + k] >> 8); b[k * 2 + 1] = (uint8_t)v->cram[p * 16 + k]; }
        if (trivial(b, 32)) continue;
        uint32_t j = 0; for (; j < c->npal; j++) { int ig = 1; for (int x = 0; x < 32; x++) if (c->pal[j][x] != b[x]) { ig = 0; break; } if (ig) break; }
        if (j == c->npal && c->npal < PAL_MAX) dmov(c->pal[c->npal++], b, 32);
    }
    int h40 = v->reg[12] & 1;
    /* los sprites: la lista enlazada de la tabla; los que se tocan, juntos */
    if (c->nspr < SPR_MAX) {
        uint32_t sat = h40 ? (uint32_t)(v->reg[5] & 0x7E) << 9 : (uint32_t)(v->reg[5] & 0x7F) << 9;
        int maxs = h40 ? 80 : 64, n = 0, x[80], y[80], w[80], hh[80], grupo[80]; uint16_t at[80];
        for (int i = 0, k = 0; k < maxs; k++) {
            const uint8_t *e = v->vram + ((sat + (uint32_t)i * 8) & 0xFFFF);
            int yy = ((e[0] << 8 | e[1]) & 0x3FF) - 128, xx = ((e[6] << 8 | e[7]) & 0x1FF) - 128, sz = e[2], link = e[3] & 0x7F;
            at[n] = (uint16_t)(e[4] << 8 | e[5]); w[n] = ((sz >> 2) & 3) + 1; hh[n] = (sz & 3) + 1; x[n] = xx; y[n] = yy;
            if (xx > -32 && xx < 320 && yy > -32 && yy < 240) { grupo[n] = n; n++; }
            if (!link || link >= maxs) break;
            i = link;
        }
        for (int i = 0; i < n; i++) for (int j = i + 1; j < n; j++)
            if (x[i] <= x[j] + w[j] * 8 && x[j] <= x[i] + w[i] * 8 && y[i] <= y[j] + hh[j] * 8 && y[j] <= y[i] + hh[i] * 8) { int a = grupo[i], b = grupo[j]; if (a != b) for (int k = 0; k < n; k++) if (grupo[k] == b) grupo[k] = a; }
        for (int gr = 0; gr < n && c->nspr < SPR_MAX; gr++) {
            int x0 = 9999, y0 = 9999, x1 = -9999, y1 = -9999, cuantos = 0;
            for (int i = 0; i < n; i++) if (grupo[i] == gr) { cuantos++; if (x[i] < x0) x0 = x[i]; if (y[i] < y0) y0 = y[i]; if (x[i] + w[i] * 8 > x1) x1 = x[i] + w[i] * 8; if (y[i] + hh[i] * 8 > y1) y1 = y[i] + hh[i] * 8; }
            if (!cuantos || x1 - x0 > 128 || y1 - y0 > 128) continue;
            uint32_t W = (uint32_t)(x1 - x0), H = (uint32_t)(y1 - y0);
            uint32_t *px = (uint32_t *)deco_alloc(W * H * 4); struct celda *ce = (struct celda *)deco_alloc(256 * (uint32_t)sizeof *ce);
            if (!px || !ce) { if (px) deco_free(px); if (ce) deco_free(ce); c->sin_mem = 1; return; }
            for (uint32_t k = 0; k < W * H; k++) px[k] = TRANSP;
            uint32_t nc = 0;
            for (int i = n - 1; i >= 0; i--) {                            /* el primero de la lista, encima */
                if (grupo[i] != gr) continue;
                int fl = (at[i] & 0x800 ? 1 : 0) | (at[i] & 0x1000 ? 2 : 0); uint32_t col[16]; paleta(v, at[i] >> 13 & 3, col); col[0] = TRANSP;
                for (int tx_ = 0; tx_ < w[i]; tx_++) for (int ty = 0; ty < hh[i]; ty++) {
                    int cx = fl & 1 ? w[i] - 1 - tx_ : tx_, cy = fl & 2 ? hh[i] - 1 - ty : ty;   /* los tiles van por columnas */
                    uint32_t t = ((uint32_t)(at[i] & 0x7FF) + (uint32_t)(tx_ * hh[i] + ty)) & 0x7FF;
                    const uint8_t *tb = v->vram + t * 32;
                    uint32_t px0 = (uint32_t)(x[i] - x0 + cx * 8), py0 = (uint32_t)(y[i] - y0 + cy * 8);
                    dibuja(px, W, px0, py0, tb, fl, col, 1);
                    if (!trivial(tb, 32) && nc < 256 && reversible(tb, col)) { int32_t k = tv_pon(c, tb); if (k >= 0) { struct celda *q = &ce[nc++]; q->x = (uint16_t)px0; q->y = (uint16_t)py0; q->tv = (uint32_t)k; q->fl = (uint8_t)fl; dmov(q->col, col, 64); } }
                }
            }
            for (uint32_t k = 0; k < nc; k++) ce[k].hash = celda_hash(px, W, ce[k].x, ce[k].y, ce[k].col);
            uint32_t firma = fnv((const uint8_t *)px, W * H * 4) ^ W * 131 ^ H;
            int repe = 0; for (uint32_t k = 0; k < c->nspr; k++) if (c->spr[k].firma == firma && c->spr[k].w == W && c->spr[k].h == H) { repe = 1; break; }
            if (repe || !nc) { deco_free(px); deco_free(ce); continue; }
            struct vista *vv = &c->spr[c->nspr++]; vv->px = px; vv->w = (uint16_t)W; vv->h = (uint16_t)H; vv->c = ce; vv->nc = nc; vv->firma = firma;
        }
    }
    /* el plano A entero */
    {
        static const int TAM[4] = { 32, 64, 0, 128 };
        int pw = TAM[v->reg[16] & 3], ph = TAM[v->reg[16] >> 4 & 3]; if (!pw) pw = 32; if (!ph) ph = 32;
        if (pw * ph > 4096) { if (pw == 128) pw = 64; ph = 4096 / pw; }
        uint32_t base = (uint32_t)(v->reg[2] & 0x38) << 10, nt = (uint32_t)(pw * ph), cambia = 0;
        for (uint32_t i = 0; i < nt; i++) { uint32_t e = (uint32_t)v->vram[(base + i * 2) & 0xFFFF] << 8 | v->vram[(base + i * 2 + 1) & 0xFFFF]; if (c->fon_ult[i] != e) cambia++; }
        if ((c->nfon == 0 || cambia > 200) && c->nfon < FON_MAX) {
            uint32_t W = (uint32_t)pw * 8, H = (uint32_t)ph * 8;
            uint32_t *px = (uint32_t *)deco_alloc(W * H * 4); struct celda *ce = (struct celda *)deco_alloc(nt * (uint32_t)sizeof *ce);
            if (!px || !ce) { if (px) deco_free(px); if (ce) deco_free(ce); c->sin_mem = 1; return; }
            uint32_t nc = 0;
            for (uint32_t i = 0; i < nt; i++) {
                uint32_t e = (uint32_t)v->vram[(base + i * 2) & 0xFFFF] << 8 | v->vram[(base + i * 2 + 1) & 0xFFFF];
                int fl = (e & 0x800 ? 1 : 0) | (e & 0x1000 ? 2 : 0); uint32_t col[16]; paleta(v, (int)(e >> 13 & 3), col);
                const uint8_t *tb = v->vram + (e & 0x7FF) * 32;
                uint32_t cx = (i % (uint32_t)pw) * 8, cy = (i / (uint32_t)pw) * 8;
                dibuja(px, W, cx, cy, tb, fl, col, 0);
                if (!trivial(tb, 32) && reversible(tb, col)) { int32_t k = tv_pon(c, tb); if (k >= 0) { struct celda *q = &ce[nc++]; q->x = (uint16_t)cx; q->y = (uint16_t)cy; q->tv = (uint32_t)k; q->fl = (uint8_t)fl; dmov(q->col, col, 64); } }
                c->fon_ult[i] = e;
            }
            if (nc < 4) { deco_free(px); deco_free(ce); return; }
            for (uint32_t k = 0; k < nc; k++) ce[k].hash = celda_hash(px, W, ce[k].x, ce[k].y, ce[k].col);
            struct vista *vv = &c->fon[c->nfon++]; vv->px = px; vv->w = (uint16_t)W; vv->h = (uint16_t)H; vv->c = ce; vv->nc = nc; vv->firma = 0;
        }
    }
}
/* ---------------------------------------------------------------- jugar */
static int juega(struct cap *c, const struct deco_es *es)
{
    struct md *m = c->m;
    uint8_t *copia = (uint8_t *)deco_alloc(MD_ROM_MAX);
    if (!copia) return DECO_E_MEMORIA;
    dzero(copia, MD_ROM_MAX); dmov(copia, c->rom, c->n);
    if (md_carga(m, copia, c->n, -1)) { deco_free(copia); return DECO_E_ROM; }
    for (uint32_t i = 0; i < c->n; i++) if (copia[i] != c->rom[i]) { deco_free(copia); return DECO_E_FORMATO; }   /* entrelazada (.smd) */
    son_pon_salida(&m->son, 44100);
    m->deco_traza = traza; m->deco_oye = oye; m->deco_ctx = c;
    int16_t tmp[4096];
    for (uint32_t f = 0; f < CUADROS; f++) {
        if (es->cancela && es->cancela(es->ctx)) { m->deco_traza = 0; m->deco_oye = 0; deco_free(copia); return DECO_E_CANCELA; }
        if (es->fase && f % 60 == 0) es->fase(es->ctx, DECO_F_JUEGA, (int)(f * 100 / CUADROS));
        m->pad[0].botones = mando(f);
        md_cuadro(m);
        for (;;) {
            int k = son_saca(&m->son, tmp, 2048); if (k <= 0) break;
            if (c->nwav + (uint32_t)k > c->capwav) {
                uint32_t nc = c->capwav ? c->capwav * 2 : 44100 * 4; while (nc < c->nwav + (uint32_t)k) nc *= 2;
                int16_t *w = (int16_t *)deco_alloc(nc * 4); if (!w) { deco_free(copia); return DECO_E_MEMORIA; }
                if (c->wav) { dmov(w, c->wav, c->nwav * 4); deco_free(c->wav); }
                c->wav = w; c->capwav = nc;
            }
            dmov(c->wav + c->nwav * 2, tmp, (uint32_t)k * 4); c->nwav += (uint32_t)k;
        }
        if (f % CADA == 0) foto(c);
        if (c->sin_mem) { deco_free(copia); return DECO_E_MEMORIA; }
    }
    m->deco_traza = 0; m->deco_oye = 0;
    deco_free(copia);
    return 0;
}

/* ---------------------------------------------------------------- las regiones de la ROM que no son codigo */
enum { RG_GRAF = 1, RG_PAL };
struct region { uint32_t off, len; int tipo; char archivo[48]; uint32_t ntejas; };
struct match { uint32_t off, tv; };
static void ordena(struct match *m, uint32_t n)
{
    for (uint32_t i = n / 2; i-- > 0; ) { uint32_t r = i; for (;;) { uint32_t h = 2 * r + 1; if (h >= n) break; if (h + 1 < n && m[h + 1].off > m[h].off) h++; if (m[r].off >= m[h].off) break; struct match t = m[r]; m[r] = m[h]; m[h] = t; r = h; } }
    for (uint32_t k = n; k-- > 1; ) { struct match t = m[0]; m[0] = m[k]; m[k] = t; uint32_t r = 0; for (;;) { uint32_t h = 2 * r + 1; if (h >= k) break; if (h + 1 < k && m[h + 1].off > m[h].off) h++; if (m[r].off >= m[h].off) break; struct match q = m[r]; m[r] = m[h]; m[h] = q; r = h; } }
}
static int ejecutado(const struct cap *c, const uint8_t *codigo, uint32_t off, uint32_t len) { for (uint32_t i = 0; i < len; i++) if (off + i < c->n && codigo && bit(codigo, off + i)) return 1; return 0; }
static int solapa(const struct region *rg, uint32_t nr, uint32_t off, uint32_t len) { for (uint32_t i = 0; i < nr; i++) if (off < rg[i].off + rg[i].len && rg[i].off < off + len) return 1; return 0; }
static void nombre_off(char *o, uint32_t cap, const char *pre, uint32_t off, const char *ext)
{
    struct tx t; dzero(&t, sizeof t); tx_pon(&t, pre); tx_hex(&t, off, 6); tx_pon(&t, ext); dcp(o, t.d ? t.d : "", cap); tx_libera(&t);
}
static uint32_t busca_regiones(struct cap *c, const uint8_t *ocupa, struct region *rg, uint32_t maxr)
{
    uint32_t cap = 1; while (cap < c->ntv * 2 + 2) cap <<= 1;
    uint32_t *tab = (uint32_t *)deco_alloc(cap * 4); struct match *m = (struct match *)deco_alloc(MATCH_MAX * (uint32_t)sizeof *m);
    if (!tab || !m) { if (tab) deco_free(tab); if (m) deco_free(m); return 0; }
    dzero(tab, cap * 4);
    for (uint32_t i = 0; i < c->ntv; i++) { uint32_t j = c->tv[i].h & (cap - 1); while (tab[j]) j = (j + 1) & (cap - 1); tab[j] = i + 1; }
    uint32_t nm = 0;
    for (uint32_t o = 0; o + 32 <= c->n && nm < MATCH_MAX; o += 2) {
        if (ocupa && bit(ocupa, o)) continue;
        uint32_t h = fnv(c->rom + o, 32), j = h & (cap - 1);
        while (tab[j]) {
            struct tv *t = &c->tv[tab[j] - 1];
            if (t->h == h) { int ig = 1; for (int k = 0; k < 32; k++) if (t->b[k] != c->rom[o + (uint32_t)k]) { ig = 0; break; } if (ig) { m[nm].off = o; m[nm].tv = tab[j] - 1; nm++; break; } }
            j = (j + 1) & (cap - 1);
        }
    }
    deco_free(tab);
    ordena(m, nm);
    uint32_t nr = 0;
    for (uint32_t i = 0; i < nm && nr < maxr; ) {
        uint32_t ini = m[i].off, fin = ini + 32, j = i + 1;
        while (j < nm && m[j].off < fin + 8 * 32) { if ((m[j].off - ini) % 32 == 0 && m[j].off >= fin) fin = m[j].off + 32; j++; }
        uint32_t nt = (fin - ini) / 32;
        if (nt >= 2 && !ejecutado(c, ocupa, ini, fin - ini) && !solapa(rg, nr, ini, fin - ini)) {
            struct region *r = &rg[nr++]; r->off = ini; r->len = fin - ini; r->tipo = RG_GRAF; r->ntejas = nt; nombre_off(r->archivo, sizeof r->archivo, "tiles/rom_", ini, ".png");
            for (uint32_t k = i; k < j; k++) if (m[k].off >= ini && m[k].off < fin && (m[k].off - ini) % 32 == 0 && c->tv[m[k].tv].off < 0) c->tv[m[k].tv].off = (int32_t)m[k].off;
        }
        i = j;
    }
    deco_free(m);
    for (uint32_t p = 0; p < c->npal && nr < maxr; p++)
        for (uint32_t o = 0; o + 32 <= c->n; o += 2) {
            int ig = 1; for (int k = 0; k < 32; k++) if (c->rom[o + (uint32_t)k] != c->pal[p][k]) { ig = 0; break; }
            if (!ig || ejecutado(c, ocupa, o, 32) || solapa(rg, nr, o, 32)) continue;
            struct region *r = &rg[nr++]; r->off = o; r->len = 32; r->tipo = RG_PAL; nombre_off(r->archivo, sizeof r->archivo, "paletas/pal_", o, ".txt");
            break;
        }
    for (uint32_t a = 1; a < nr; a++) { struct region t = rg[a]; uint32_t b = a; while (b > 0 && rg[b - 1].off > t.off) { rg[b] = rg[b - 1]; b--; } rg[b] = t; }
    return nr;
}

/* ---------------------------------------------------------------- el codigo */
struct gen { struct cap *c; const uint8_t *etiq; int intento; char nom[16]; };
static void nombre_etiq(char *o, uint32_t off) { struct tx t; dzero(&t, sizeof t); tx_pon(&t, "L_"); tx_hex(&t, off, 6); dcp(o, t.d ? t.d : "L", 16); tx_libera(&t); }
static const char *etiqueta(void *ctx, uint32_t d)
{
    struct gen *gn = (struct gen *)ctx;
    if (!gn || gn->intento || d >= gn->c->n || !gn->etiq || !bit(gn->etiq, d)) return 0;
    nombre_etiq(gn->nom, d); return gn->nom;
}
/* una instruccion en o que se puede escribir (su texto vuelve a dar sus bytes). Su largo, 0 si no */
static int instr_ok(const struct cap *c, uint32_t o, uint32_t hasta, uint32_t *destino, int *flujo)
{
    if (o & 1) return 0;
    char t[160]; uint32_t de; int l = m68_dis(c->rom + o, hasta - o, o, t, sizeof t, 0, 0, &de);
    if (!l) return 0;
    uint8_t b[24]; const char *e = 0; int k = m68_ensambla(t, o, 0, 0, b, &e);
    if (k != l || e) return 0;
    for (int i = 0; i < l; i++) if (b[i] != c->rom[o + (uint32_t)i]) return 0;
    if (destino) *destino = de;
    if (flujo) {                                                         /* 0 sigue, 1 salta y sigue (condicional, llamada), 2 no sigue */
        *flujo = 0;
        if ((t[0] == 'r' && t[1] == 't') || (t[0] == 'j' && t[1] == 'm' && t[2] == 'p') || (t[0] == 'b' && t[1] == 'r' && t[2] == 'a') || (t[0] == 's' && t[1] == 't' && t[2] == 'o' && t[3] == 'p') || (t[0] == 'i' && t[1] == 'l')) *flujo = 2;
        else if (de != 0xFFFFFFFFu && (t[0] == 'b' || (t[0] == 'd' && t[1] == 'b') || (t[0] == 'j' && t[1] == 's'))) *flujo = 1;
    }
    return l;
}
static void marca_codigo(struct cap *c, const struct region *rg, uint32_t nr, uint8_t *codigo, uint8_t *etiq)
{
    uint8_t *en_rg = (uint8_t *)deco_alloc(c->n / 8 + 1); if (!en_rg) return;
    dzero(en_rg, c->n / 8 + 1);
    for (uint32_t i = 0; i < nr; i++) for (uint32_t k = 0; k < rg[i].len; k++) pon_bit(en_rg, rg[i].off + k);
    uint32_t cap = 65536, np = 0; uint32_t *pila = (uint32_t *)deco_alloc(cap * 4);
    if (!pila) { deco_free(en_rg); return; }
    for (uint32_t o = 0x200; o < c->n; o += 2) if (bit(c->ini, o) && !bit(en_rg, o) && np < cap) pila[np++] = o;
    uint32_t pasos = 0;
    while (np && pasos < 4000000) {
        uint32_t o = pila[--np];
        for (int k = 0; k < 2048 && o < c->n; k++, pasos++) {
            if (bit(codigo, o) || bit(codigo + c->n / 8 + 1, o)) break;      /* ya seguido, o dentro de otra instruccion */
            uint32_t de = 0xFFFFFFFFu; int fl = 0;
            int l = instr_ok(c, o, c->n, &de, &fl);
            if (!l) break;
            int choca = 0; for (int x = 0; x < l; x++) if (bit(en_rg, o + (uint32_t)x) || (x && bit(codigo, o + (uint32_t)x))) choca = 1;
            if (choca) break;
            pon_bit(codigo, o);
            for (int x = 1; x < l; x++) pon_bit(codigo + c->n / 8 + 1, o + (uint32_t)x);   /* el resto de la instruccion */
            if (de != 0xFFFFFFFFu && de < c->n && !(de & 1)) { pon_bit(etiq, de); if (fl && !bit(codigo, de) && !bit(en_rg, de) && np < cap) pila[np++] = de; }
            if (fl == 2) break;
            o += (uint32_t)l;
        }
    }
    deco_free(pila); deco_free(en_rg);
}
static void dato_linea(struct tx *t, const uint8_t *p, uint32_t n) { tx_pon(t, "    dc.b "); for (uint32_t i = 0; i < n; i++) { if (i) tx_pon(t, ","); tx_c(t, '$'); tx_hex(t, p[i], 2); } tx_c(t, '\n'); }
static int hace_codigo(struct cap *c, struct region *rg, uint32_t nr, struct mfs *m, int intento, struct deco_res *r, struct tx *mapa)
{
    uint32_t nb = c->n / 8 + 1;
    uint8_t *codigo = (uint8_t *)deco_alloc(nb * 2), *etiq = (uint8_t *)deco_alloc(nb);   /* codigo: inicios, y detras "dentro de" */
    if (!codigo || !etiq) { if (codigo) deco_free(codigo); if (etiq) deco_free(etiq); return DECO_E_MEMORIA; }
    dzero(codigo, nb * 2); dzero(etiq, nb);
    if (intento < 2) marca_codigo(c, rg, nr, codigo, etiq);
    for (uint32_t o = 0; o < c->n; o++) if (bit(etiq, o) && !bit(codigo, o)) quita_bit(etiq, o);   /* etiquetas solo en inicios */
    for (uint32_t i = 0; i < nr; i++) for (uint32_t k = 0; k < rg[i].len; k++) quita_bit(etiq, rg[i].off + k);
    struct gen gn; dzero(&gn, sizeof gn); gn.c = c; gn.etiq = etiq; gn.intento = intento;
    uint32_t narch = (c->n + ARCH_TAM - 1) / ARCH_TAM, ir = 0;
    for (uint32_t a = 0; a < narch; a++) {
        uint32_t ini = a * ARCH_TAM, fin = ini + ARCH_TAM > c->n ? c->n : ini + ARCH_TAM;
        struct tx t; dzero(&t, sizeof t);
        tx_pon(&t, "; codigo/rom_"); tx_hex(&t, a, 2); tx_pon(&t, ".asm: la ROM de $"); tx_hex(&t, ini, 6); tx_pon(&t, " a $"); tx_hex(&t, fin - 1, 6); tx_pon(&t, " (Motorola 68000).\n");
        tx_pon(&t, "; Hecho por el Deconstructor de SOMA. Lo que se ejecut\303\263 al jugar (y lo que se sigue de ah\303\255) va como instrucciones;\n");
        tx_pon(&t, "; lo dem\303\241s, como datos (dc.b). Las etiquetas (L_000200) son destinos de saltos: su direcci\303\263n.\n");
        tx_pon(&t, "; Los tama\303\261os van siempre (.b .w .l; los saltos .s o .w) para que salgan los mismos bytes. Se puede editar:\n");
        tx_pon(&t, "; \302\253Reconstruir\302\273 lo vuelve a montar. Si cambias el tama\303\261o de algo, lo de detr\303\241s se mueve.\n\n");
        tx_pon(&t, "    rom $"); tx_hex(&t, ini, 6); tx_pon(&t, "\n    org $"); tx_hex(&t, ini, 6); tx_pon(&t, "\n\n");
        if (a == 0) tx_pon(&t, "    ; los vectores del 68000 ($000-$0FF: pila, arranque, interrupciones) y la cabecera de Sega ($100-$1FF)\n");
        uint8_t pend[16]; uint32_t np = 0;
        while (ir < nr && rg[ir].off + rg[ir].len <= ini) ir++;
        for (uint32_t o = ini; o < fin; ) {
            int en_rg = ir < nr && rg[ir].off == o;
            uint32_t sig = ir < nr && rg[ir].off < fin ? rg[ir].off : fin;
            int l = 0;
            if (!en_rg && bit(codigo, o)) { l = instr_ok(c, o, c->n, 0, 0); if (o + (uint32_t)l > sig) l = 0; }
            int lab = !intento && !en_rg && l && bit(etiq, o);
            if ((en_rg || l || np == 16) && np) { dato_linea(&t, pend, np); r->datos += np; np = 0; }
            if (lab) { char e[16]; nombre_etiq(e, o); tx_pon(&t, e); tx_pon(&t, ":\n"); }
            if (o == 0x200 && a == 0) tx_pon(&t, "    ; aqu\303\255 suele empezar el programa (el vector de arranque dice d\303\263nde)\n");
            if (en_rg) {
                struct region *q = &rg[ir];
                if (q->tipo == RG_GRAF) { tx_pon(&t, "    incpng \""); tx_pon(&t, q->archivo); tx_pon(&t, "\", 4bpp, "); tx_num(&t, q->ntejas); tx_c(&t, '\n'); }
                else { tx_pon(&t, "    incpal \""); tx_pon(&t, q->archivo); tx_pon(&t, "\", 16\n"); }
                o += q->len; ir++; continue;
            }
            if (l) {
                char ins[160]; m68_dis(c->rom + o, c->n - o, o, ins, sizeof ins, etiqueta, &gn, 0);
                tx_pon(&t, "    "); tx_pon(&t, ins); tx_c(&t, '\n');
                r->instrucciones++; o += (uint32_t)l; continue;
            }
            pend[np++] = c->rom[o]; o++;
        }
        if (np) { dato_linea(&t, pend, np); r->datos += np; }
        char ruta[40]; struct tx rn; dzero(&rn, sizeof rn); tx_pon(&rn, "codigo/rom_"); tx_hex(&rn, a, 2); tx_pon(&rn, ".asm"); dcp(ruta, rn.d ? rn.d : "", sizeof ruta); tx_libera(&rn);
        if (mfs_texto(m, ruta, &t)) { deco_free(codigo); deco_free(etiq); return DECO_E_MEMORIA; }
        tx_pon(mapa, "archivo "); tx_pon(mapa, ruta); tx_c(mapa, '\n');
        r->codigo_archivos++;
    }
    deco_free(codigo); deco_free(etiq);
    return 0;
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
/* el estado de los chips en un momento (para empezar una escena con el sonido como estaba) */
struct estado { int16_t ym[2][256]; uint8_t addr[2]; int16_t psg[8]; int psg_lat; };
static void aplica(struct estado *s, const struct ev *e)
{
    if (e->chip == 0) { int b = e->puerto >> 1; if (!(e->puerto & 1)) s->addr[b] = e->v; else s->ym[b][s->addr[b]] = e->v; return; }
    if (e->v & 0x80) { s->psg_lat = e->v >> 4 & 7; s->psg[s->psg_lat] = (int16_t)((s->psg[s->psg_lat] < 0 ? 0 : s->psg[s->psg_lat] & 0x3F0) | (e->v & 15)); }
    else if (s->psg_lat >= 0) { int r = s->psg_lat; if (r & 1 || r == 6) s->psg[r] = e->v & 15; else s->psg[r] = (int16_t)(((e->v & 0x3F) << 4) | (s->psg[r] < 0 ? 0 : s->psg[r] & 15)); }
}
static int hace_vgm(struct cap *c, struct mfs *m, const char *ruta, uint32_t s0, uint32_t s1)
{
    struct tx t; dzero(&t, sizeof t);
    for (int i = 0; i < 0x100; i++) tx_c(&t, 0);
    struct estado st; for (int b = 0; b < 2; b++) for (int r = 0; r < 256; r++) st.ym[b][r] = -1;
    st.addr[0] = st.addr[1] = 0; for (int i = 0; i < 8; i++) st.psg[i] = -1; st.psg_lat = -1;
    uint32_t e = 0;
    for (; e < c->nev && c->ev[e].t < s0; e++) aplica(&st, &c->ev[e]);
    for (int b = 0; b < 2; b++) for (int r = 0x21; r < 0xB8; r++) if (st.ym[b][r] >= 0 && r != 0x28 && r != 0x2A) { tx_c(&t, (char)(0x52 + b)); tx_c(&t, (char)r); tx_c(&t, (char)st.ym[b][r]); }
    for (int r = 0; r < 8; r++) if (st.psg[r] >= 0) {
        if (r & 1 || r == 6) { tx_c(&t, 0x50); tx_c(&t, (char)(0x80 | r << 4 | (st.psg[r] & 15))); }
        else { tx_c(&t, 0x50); tx_c(&t, (char)(0x80 | r << 4 | (st.psg[r] & 15))); tx_c(&t, 0x50); tx_c(&t, (char)(st.psg[r] >> 4 & 0x3F)); }
    }
    uint32_t ahora = s0; uint8_t addr[2] = { st.addr[0], st.addr[1] };
    for (; e < c->nev && c->ev[e].t < s1; e++) {
        const struct ev *v = &c->ev[e];
        if (v->t > ahora) { vgm_espera(&t, v->t - ahora); ahora = v->t; }
        if (v->chip == 1) { tx_c(&t, 0x50); tx_c(&t, (char)v->v); continue; }
        int b = v->puerto >> 1;
        if (!(v->puerto & 1)) { addr[b] = v->v; continue; }
        tx_c(&t, (char)(0x52 + b)); tx_c(&t, (char)addr[b]); tx_c(&t, (char)v->v);
    }
    if (s1 > ahora) vgm_espera(&t, s1 - ahora);
    tx_c(&t, (char)0x66);
    if (t.err || !t.d) { tx_libera(&t); return -1; }
    uint8_t *h = (uint8_t *)t.d;
    h[0] = 'V'; h[1] = 'g'; h[2] = 'm'; h[3] = ' ';
    le32(h + 0x04, t.n - 4); le32(h + 0x08, 0x161); le32(h + 0x0C, 3579545); le32(h + 0x18, s1 - s0);
    h[0x28] = 0x09; h[0x29] = 0; h[0x2A] = 16;                            /* el SN76489 de Sega */
    le32(h + 0x2C, 7670453); le32(h + 0x34, 0x100 - 0x34);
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

/* ---------------------------------------------------------------- los textos */
static const char *const LEEME =
    "El Deconstructor de SOMA (Mega Drive)\n"
    "=====================================\n\n"
    "Esta carpeta es un juego desmontado. Con ella se vuelve a montar la ROM: en la ficha del juego, \302\253Reconstruir\302\273\n"
    "(o en la Terminal: megadrive reconstruye <juego>). Sin tocar nada, la ROM sale id\303\251ntica a la original.\n\n"
    "juego.txt      los datos del juego (la cabecera de Sega, tama\303\261o, sumas) y su ficha de la Juegoteca\n"
    "mapa.txt       qu\303\251 hay en cada trozo de la ROM y en qu\303\251 archivo. No lo cambies.\n"
    "codigo/        el programa en ensamblador del Motorola 68000, un archivo por cada 64 KB de la ROM. Lo que se\n"
    "               ejecut\303\263 al jugar va como instrucciones; lo dem\303\241s, como datos (dc.b). Se puede editar.\n"
    "               Los tama\303\261os van siempre: move.w, bra.s/bra.w, ($FF0000).l... para que salgan los mismos bytes.\n"
    "               Directivas: rom, org, dc.b/dc.w/dc.l, ds, incpng (tiles de un PNG), incpal (una paleta), incbin.\n"
    "tiles/         los gr\303\241ficos que est\303\241n en la ROM (tiles de 8x8 y 16 colores), 16 por fila, en 16 grises: cada\n"
    "               gris es un color del tile (blanco el 0, negro el 15). Ed\303\255talos sin cambiar el tama\303\261o del PNG.\n"
    "               no_en_rom.png: los que se vieron pero no est\303\241n tal cual (comprimidos): no se pueden editar aqu\303\255.\n"
    "sprites/       los sprites como se vieron, con sus colores. Si cambias p\303\255xeles (con los colores de su paleta),\n"
    "               \302\253Reconstruir\302\273 los lleva a su tile de la ROM. vistas.txt dice de d\303\263nde sale cada trozo.\n"
    "fondos/        el plano A de la pantalla, entero, con sus colores. Igual que los sprites.\n"
    "paletas/       paletas.png (las que se vieron) y pal_XXXXXX.txt: las de la ROM, editables (16 colores $0BGR).\n"
    "musica/        cada escena (lo que suena entre silencios) en VGM (YM2612 y SN76489, como la consola) y en WAV.\n"
    "reconstruida.md  la ROM vuelta a montar (tras \302\253Reconstruir\302\273).\n\n"
    "La m\303\272sica se cambia en el c\303\263digo (los datos del motor de sonido del juego); el VGM y el WAV son para escucharla.\n";
static void texto_cab(struct tx *t, const char *et, const uint8_t *p, uint32_t n)
{
    tx_pon(t, et); uint32_t k = n; while (k && (p[k - 1] == ' ' || p[k - 1] == 0)) k--;
    for (uint32_t i = 0; i < k; i++) tx_c(t, p[i] >= 32 && p[i] < 127 ? (char)p[i] : '?');
    tx_c(t, '\n');
}
static uint16_t suma_md(const uint8_t *rom, uint32_t n) { uint16_t s = 0; for (uint32_t i = 0x200; i + 1 < n; i += 2) s = (uint16_t)(s + (rom[i] << 8 | rom[i + 1])); return s; }
void deco_md_sumas(uint8_t *rom, uint32_t n) { if (n < 0x200) return; uint16_t s = suma_md(rom, n); rom[0x18E] = (uint8_t)(s >> 8); rom[0x18F] = (uint8_t)s; }
static void cab_md(struct tx *t, const uint8_t *rom, uint32_t n)
{
    texto_cab(t, "sistema: ", rom + 0x100, 16); texto_cab(t, "copyright: ", rom + 0x110, 16);
    texto_cab(t, "nombre (Jap\303\263n): ", rom + 0x120, 48); texto_cab(t, "nombre (fuera): ", rom + 0x150, 48);
    texto_cab(t, "serie: ", rom + 0x180, 14); texto_cab(t, "mandos: ", rom + 0x190, 16); texto_cab(t, "regiones: ", rom + 0x1F0, 3);
    uint32_t a = (uint32_t)rom[0x1A4] << 24 | (uint32_t)rom[0x1A5] << 16 | (uint32_t)rom[0x1A6] << 8 | rom[0x1A7];
    tx_pon(t, "fin de la rom (cabecera): $"); tx_hex(t, a, 8); tx_c(t, '\n');
    uint16_t s = suma_md(rom, n), h = (uint16_t)(rom[0x18E] << 8 | rom[0x18F]);
    tx_pon(t, "suma: $"); tx_hex(t, h, 4); tx_pon(t, s == h ? " (bien)" : " (no cuadra)"); tx_c(t, '\n');
    uint32_t pc = (uint32_t)rom[4] << 24 | (uint32_t)rom[5] << 16 | (uint32_t)rom[6] << 8 | rom[7];
    tx_pon(t, "arranque: $"); tx_hex(t, pc, 6); tx_c(t, '\n');
}

/* ---------------------------------------------------------------- todo */
static void escala(uint32_t *d, uint32_t dw, uint32_t dx, uint32_t dy, uint32_t w, uint32_t h, const uint32_t *s, uint32_t sw, uint32_t sh)
{
    for (uint32_t y = 0; y < h; y++) for (uint32_t x = 0; x < w; x++) { uint32_t v = s[(y * sh / h) * sw + x * sw / w]; if (v != TRANSP) d[(dy + y) * dw + dx + x] = v; }
}
static void libera_cap(struct cap *c)
{
    if (c->m) deco_free(c->m);
    if (c->ini) deco_free(c->ini);
    if (c->tv) deco_free(c->tv);
    if (c->tvh) deco_free(c->tvh);
    if (c->fon_ult) deco_free(c->fon_ult);
    if (c->ev) deco_free(c->ev);
    if (c->wav) deco_free(c->wav);
    for (uint32_t i = 0; i < c->nspr; i++) { deco_free(c->spr[i].px); deco_free(c->spr[i].c); }
    for (uint32_t i = 0; i < c->nfon; i++) { deco_free(c->fon[i].px); deco_free(c->fon[i].c); }
}
static void dos(struct tx *t, uint32_t v) { if (v < 100) tx_c(t, '0'); if (v < 10) tx_c(t, '0'); tx_num(t, v); }
void deco_md_suelta(void *cap) { struct cap *c = (struct cap *)cap; if (c) { libera_cap(c); deco_free(c); } }
static const uint32_t *grises16(void) { static uint32_t g[16]; for (int i = 0; i < 16; i++) { uint32_t v = (uint32_t)(255 - i * 255 / 15); g[i] = 0xFF000000u | v << 16 | v << 8 | v; } return g; }
int deco_md_deshace(const uint8_t *rom, uint32_t n, const char *nombre, const char *ficha, const struct deco_es *es,
                    struct mfs *m, struct deco_res *r, char *err, uint32_t cap_err, int intento, void **captura)
{
    if (n < 0x400 || n > (4u << 20) || (n & 1)) { derr(err, cap_err, "Esta ROM no es de Mega Drive (o pasa de 4 MB).", "", ""); return DECO_E_ROM; }
    struct cap *c = (struct cap *)*captura;
    if (c) for (uint32_t i = 0; i < c->ntv; i++) c->tv[i].off = -1;
    else {
        c = (struct cap *)deco_alloc((uint32_t)sizeof *c);
        if (!c) return DECO_E_MEMORIA;
        dzero(c, sizeof *c);
        c->rom = rom; c->n = n;
        c->m = (struct md *)deco_alloc((uint32_t)sizeof(struct md)); c->ini = (uint8_t *)deco_alloc(n / 8 + 1);
        c->tv = (struct tv *)deco_alloc(TV_MAX * (uint32_t)sizeof(struct tv)); c->tvh_cap = TV_MAX * 2; c->tvh = (uint32_t *)deco_alloc(c->tvh_cap * 4);
        c->fon_ult = (uint32_t *)deco_alloc(4096 * 4); c->ev = (struct ev *)deco_alloc(EV_MAX * (uint32_t)sizeof(struct ev));
        if (!c->m || !c->ini || !c->tv || !c->tvh || !c->fon_ult || !c->ev) { libera_cap(c); deco_free(c); return DECO_E_MEMORIA; }
        dzero(c->m, sizeof(struct md)); dzero(c->ini, n / 8 + 1); dzero(c->tvh, c->tvh_cap * 4);
        for (int i = 0; i < 4096; i++) c->fon_ult[i] = 0xFFFFFFFFu;
        int x = juega(c, es);
        if (x) {
            if (x == DECO_E_ROM) derr(err, cap_err, "La Mega Drive no arranca con esta ROM.", "", "");
            if (x == DECO_E_FORMATO) derr(err, cap_err, "Esta ROM est\303\241 entrelazada (.smd): convi\303\251rtela antes a .md o .bin.", "", "");
            libera_cap(c); deco_free(c); return x;
        }
        *captura = c;
    }
    if (es->fase) es->fase(es->ctx, DECO_F_GRAFICOS, 0);
    /* el codigo primero (lo ejecutado no es grafico): las instrucciones seguidas desde lo que se ejecuto */
    uint8_t *ocupa = 0;
    if (intento < 2) {
        uint32_t nb = n / 8 + 1; uint8_t *cod = (uint8_t *)deco_alloc(nb * 2), *et = (uint8_t *)deco_alloc(nb);
        if (cod && et) { dzero(cod, nb * 2); dzero(et, nb); marca_codigo(c, 0, 0, cod, et); ocupa = (uint8_t *)deco_alloc(nb); if (ocupa) for (uint32_t i = 0; i < nb; i++) ocupa[i] = cod[i] | cod[nb + i]; }
        if (cod) deco_free(cod);
        if (et) deco_free(et);
    }
    for (uint32_t i = 0; i < n; i += 2) if (bit(c->ini, i)) r->ejecutado += 2;
    struct region *rg = (struct region *)deco_alloc(4096 * (uint32_t)sizeof *rg);
    if (!rg) { if (ocupa) deco_free(ocupa); return DECO_E_MEMORIA; }
    uint32_t nr = intento >= 2 ? 0 : busca_regiones(c, ocupa, rg, 4096);
    if (ocupa) deco_free(ocupa);
    r->rom_tam = n; r->tiles_vistos = c->ntv; r->sprites = c->nspr; r->fondos = c->nfon; r->paletas = c->npal;
    int fallo = 0;
    const uint32_t *G = grises16();
    for (uint32_t i = 0; i < nr && !fallo; i++) {
        struct region *q = &rg[i];
        if (q->tipo == RG_GRAF) {
            uint32_t w, h; uint32_t *px = hoja_hace(TEJA_4BPP, rom + q->off, q->ntejas, G, &w, &h);
            if (!px || mfs_png(m, q->archivo, px, w, h)) fallo = 1;
            if (px) deco_free(px);
            r->graficos++; r->tiles_rom += q->ntejas;
        } else {
            struct tx t; dzero(&t, sizeof t);
            tx_pon(&t, "; una paleta de la Mega Drive que est\303\241 en la ROM ($"); tx_hex(&t, q->off, 6); tx_pon(&t, "): 16 colores, uno por l\303\255nea,\n");
            tx_pon(&t, "; en el formato de la consola: $0BGR (3 bits por color, en los bits 1-3, 5-7 y 9-11). Al lado, como #RRGGBB.\n");
            for (int k = 0; k < 16; k++) { uint16_t v = (uint16_t)(rom[q->off + (uint32_t)k * 2] << 8 | rom[q->off + (uint32_t)k * 2 + 1]); tx_c(&t, '$'); tx_hex(&t, v, 4); tx_pon(&t, "    ; #"); tx_hex(&t, rgb9(v) & 0xFFFFFF, 6); tx_c(&t, '\n'); }
            if (mfs_texto(m, q->archivo, &t)) fallo = 1;
        }
    }
    {   uint32_t nf = 0; for (uint32_t i = 0; i < c->ntv; i++) if (c->tv[i].off < 0) nf++;
        r->tiles_fuera = nf;
        if (nf && !fallo) {
            uint8_t *d = (uint8_t *)deco_alloc(nf * 32);
            if (d) { uint32_t k = 0; for (uint32_t i = 0; i < c->ntv; i++) if (c->tv[i].off < 0) dmov(d + 32 * k++, c->tv[i].b, 32);
                     uint32_t w, h; uint32_t *px = hoja_hace(TEJA_4BPP, d, nf, G, &w, &h);
                     if (!px || mfs_png(m, "tiles/no_en_rom.png", px, w, h)) fallo = 1;
                     if (px) deco_free(px);
                     deco_free(d); }
        }
    }
    /* sprites/, fondos/ y vistas.txt */
    struct tx vis; dzero(&vis, sizeof vis);
    tx_pon(&vis, "# vistas.txt: de qu\303\251 tile de la ROM sale cada trozo de 8x8 de los sprites y los fondos. No lo cambies.\n");
    tx_pon(&vis, "# c x y desplazamiento espejos(1 horizontal, 2 vertical) firma colores (16)\n");
    for (int tipo = 0; tipo < 2 && !fallo; tipo++) {
        uint32_t nv = tipo ? c->nfon : c->nspr;
        for (uint32_t i = 0; i < nv && !fallo; i++) {
            struct vista *v = tipo ? &c->fon[i] : &c->spr[i];
            struct tx rn; dzero(&rn, sizeof rn); tx_pon(&rn, tipo ? "fondos/fondo_" : "sprites/sprite_"); dos(&rn, i + 1); tx_pon(&rn, ".png");
            char ruta[48]; dcp(ruta, rn.d ? rn.d : "", sizeof ruta); tx_libera(&rn);
            if (mfs_png(m, ruta, v->px, v->w, v->h)) { fallo = 1; break; }
            tx_pon(&vis, "vista \""); tx_pon(&vis, ruta); tx_pon(&vis, "\" 4bpp\n");
            for (uint32_t k = 0; k < v->nc; k++) {
                const struct celda *q = &v->c[k]; int32_t off = c->tv[q->tv].off;
                if (off < 0) continue;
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
        uint32_t w = 16 * 16, h = c->npal * 16; uint32_t *px = (uint32_t *)deco_alloc(w * h * 4);
        if (px) {
            for (uint32_t p = 0; p < c->npal; p++) for (int k = 0; k < 16; k++) { uint32_t col = rgb9((uint16_t)(c->pal[p][k * 2] << 8 | c->pal[p][k * 2 + 1])); for (uint32_t y = 0; y < 16; y++) for (uint32_t x = 0; x < 16; x++) px[(p * 16 + y) * w + (uint32_t)k * 16 + x] = col; }
            if (mfs_png(m, "paletas/paletas.png", px, w, h)) fallo = 1;
            deco_free(px);
        }
    }
    if (!fallo) { if (es->fase) es->fase(es->ctx, DECO_F_SONIDO, 0); r->musicas = musica(c, m); }
    struct tx mapa; dzero(&mapa, sizeof mapa);
    if (!fallo) {
        if (es->fase) es->fase(es->ctx, DECO_F_CODIGO, 0);
        tx_pon(&mapa, "# mapa.txt: lo que lee el Deconstructor de SOMA para volver a montar la ROM. No lo cambies.\n");
        tx_pon(&mapa, "formato: 1\nconsola: md\nrom: "); tx_num(&mapa, n); tx_pon(&mapa, "\ncpu: m68000\n");
        tx_pon(&mapa, suma_md(rom, n) == (uint16_t)(rom[0x18E] << 8 | rom[0x18F]) ? "sumas: si\n" : "sumas: no   (la ROM original no la tra\303\255a bien: se deja como est\303\241)\n");
        struct tx cod; dzero(&cod, sizeof cod);
        if (hace_codigo(c, rg, nr, m, intento, r, &cod)) fallo = 1;
        tx_pon(&mapa, "resumen:");
        uint32_t v[] = { r->codigo_archivos, r->instrucciones, r->datos, r->graficos, r->tiles_rom, r->tiles_vistos, r->tiles_fuera, r->sprites, r->fondos, r->paletas, r->musicas, r->ondas, r->ejecutado, n };
        for (uint32_t i = 0; i < sizeof v / sizeof v[0]; i++) { tx_c(&mapa, ' '); tx_num(&mapa, v[i]); }
        tx_pon(&mapa, "\n# codigo, en este orden\n");
        tx_pon(&mapa, cod.d ? cod.d : ""); tx_libera(&cod);
        tx_pon(&mapa, "# los trozos de la ROM que no son codigo ni datos: desde hasta tipo archivo\n");
        for (uint32_t i = 0; i < nr; i++) { tx_pon(&mapa, "trozo "); tx_hex(&mapa, rg[i].off, 6); tx_c(&mapa, ' '); tx_hex(&mapa, rg[i].off + rg[i].len, 6); tx_pon(&mapa, rg[i].tipo == RG_GRAF ? " graficos " : " paleta "); tx_pon(&mapa, rg[i].archivo); tx_c(&mapa, '\n'); }
        if (mfs_texto(m, "mapa.txt", &mapa)) fallo = 1;
    }
    if (mapa.d) tx_libera(&mapa);
    if (!fallo) {
        struct tx t; dzero(&t, sizeof t);
        tx_pon(&t, "# juego.txt: hecho por el Deconstructor de SOMA (formato 1)\n");
        tx_pon(&t, "titulo: "); tx_pon(&t, nombre); tx_pon(&t, "\nconsola: Mega Drive\n");
        tx_pon(&t, "tama\303\261o: "); tx_num(&t, n); tx_pon(&t, " bytes\ncrc32: "); tx_hex(&t, deco_crc32(rom, n), 8); tx_pon(&t, "\nsha256: "); tx_sha(&t, rom, n); tx_c(&t, '\n');
        cab_md(&t, rom, n);
        tx_pon(&t, "\n# c\303\263mo se hizo\njugado: "); tx_num(&t, CUADROS); tx_pon(&t, " cuadros (30 segundos) con pulsaciones de mando a ratos\n");
        tx_pon(&t, "ejecutado: "); tx_num(&t, r->ejecutado); tx_pon(&t, " bytes (inicios de instrucci\303\263n)\ninstrucciones: "); tx_num(&t, r->instrucciones); tx_pon(&t, "\ndatos: "); tx_num(&t, r->datos); tx_pon(&t, " bytes\n");
        tx_pon(&t, "graficos: "); tx_num(&t, r->graficos); tx_pon(&t, " regiones, "); tx_num(&t, r->tiles_rom); tx_pon(&t, " tiles (de "); tx_num(&t, r->tiles_vistos); tx_pon(&t, " vistos; "); tx_num(&t, r->tiles_fuera); tx_pon(&t, " no est\303\241n tal cual en la ROM)\n");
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
                           uint32_t fw = c->fon[mj].w < 320 ? c->fon[mj].w : 320, fh = c->fon[mj].h < 224 ? c->fon[mj].h : 224;   /* lo que se ve (hasta 320x224) */
                           uint32_t *rec = (uint32_t *)deco_alloc(fw * fh * 4);
                           if (rec) { for (uint32_t y = 0; y < fh; y++) for (uint32_t x = 0; x < fw; x++) rec[y * fw + x] = c->fon[mj].px[y * c->fon[mj].w + x];
                                      uint32_t dw = 172 * fw / fh; if (dw > 200) dw = 200; escala(px, W, 4, 4, dw, 172, rec, fw, fh); deco_free(rec); } }
            uint32_t x = 212, y = 4, alto = 0;
            for (uint32_t i = 0; i < c->nspr; i++) {
                uint32_t w = c->spr[i].w, h = c->spr[i].h;
                if (x + w > W - 4) { x = 212; y += alto + 4; alto = 0; }
                if (y + h > H - 4) break;
                escala(px, W, x, y, w, h, c->spr[i].px, c->spr[i].w, c->spr[i].h);
                x += w + 4; if (h > alto) alto = h;
            }
            if (mfs_png(m, "vista_previa.png", px, W, H)) fallo = 1;
            if (!intento) { if (r->previa) deco_free(r->previa); r->previa = px; r->prev_w = W; r->prev_h = H; } else deco_free(px);
        }
    }
    deco_free(rg);
    if (fallo) { derr(err, cap_err, "Sin memoria para la carpeta.", "", ""); return DECO_E_MEMORIA; }
    return 0;
}
