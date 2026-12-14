/* SOMA_777_DECO_NES: la NES en el Deconstructor (ver deco.h), con todo lo de la Game Boy y la Mega Drive desde el principio:
 *  1. Se juega solo 30 segundos (1800 cuadros) con pulsaciones de mando a ratos, instruccion a instruccion: se apunta que bytes
 *     del PRG se ejecutan (y en que direccion: el mapeador cambia los bancos), y cada 6 cuadros que hay en la PPU (tiles, paletas,
 *     sprites y la pantalla de fondo); lo que se manda a la APU va al VGM y lo que suena al WAV. Luego se explora por ramas, como
 *     en el 774 (partidas guardadas en el cuadro en que aparece codigo nuevo, pulsaciones al azar que salen de la ROM).
 *  2. El CHR (si el cartucho lo trae en ROM) es todo graficos: un PNG por banco de 8 KB. Si el cartucho tiene CHR en RAM, los
 *     tiles vistos se buscan en el PRG. Y, como en el 775, las zonas del PRG con forma de tiles que no se vieron (parece_*.png).
 *  3. El codigo: un archivo por trozo de 8 KB del PRG (lo que cambia de sitio el mapeador mas pequeno), con la direccion en que se
 *     ejecuto. Se sigue desde lo ejecutado, los vectores ($FFFA: NMI, arranque, IRQ) y las tablas de saltos de la NES: la del
 *     truco de rts (lda alto,x / pha / lda bajo,x / pha / rts), la de jmp (zp) con zp cargado de una tabla, y la que va detras de
 *     jsr a un despachador (pla / pla ... jmp (zp)). Las etiquetas: L03_8A2F (trozo 3, direccion $8A2F).
 *  4. cobertura.txt: cuanto de cada trozo es codigo, tablas, graficos o datos y cuanto se ejecuto. */
#include "deco.h"
#include "deco_int.h"
#include "nes.h"

#define CUADROS   1800
#define CADA      6
#define TV_MAX    8192
#define SPR_MAX   120
#define FON_MAX   16
#define PAL_MAX   128
#define EV_MAX    (1u << 20)
#define MATCH_MAX (1u << 20)
#define EXPLORA_CUADROS 10800
#define TRAMO     240
#define RAMAS     12
#define QUIETOS   12
#define TABLA_MAX 256
#define UNIDAD    8192u
#define NADA      0xFFFFFFFFu
#define TRANSP    0xFFFF00FFu
#define CPU_HZ    1789773u

static const uint32_t GRIS[4] = { 0xFFFFFFFFu, 0xFFAAAAAAu, 0xFF555555u, 0xFF000000u };
struct tv { uint8_t b[16]; uint32_t h; int32_t off; };
struct celda { uint16_t x, y; uint32_t tv; uint8_t fl; uint32_t col[4]; uint32_t hash; };
struct vista { uint32_t *px; uint16_t w, h; struct celda *c; uint32_t nc; uint32_t firma; };
struct ev { uint32_t t; uint8_t r, v; };
enum { TB_W = 1, TB_LO, TB_HI };                                     /* palabra; byte bajo y byte alto de una tabla partida */
struct tabla { uint32_t off, n, par, u; int tipo, menos1; };          /* par: la otra mitad (partida); menos1: el truco de rts */
struct cap {
    struct nes *ne; const uint8_t *rom; uint32_t n;
    uint32_t ini, pt, ct, nu;                                         /* donde empieza el PRG, su tamano, el del CHR, trozos de 8 KB */
    int mapper;
    uint8_t *ejec, *ini_b;                                            /* bits (desplazamiento en el archivo): ejecutado; inicio */
    uint32_t (*vent)[4];                                              /* por trozo: cuantas instrucciones se ejecutaron en cada ventana */
    uint8_t *visto; uint32_t vb;                                      /* por ventana (vb bytes cada una): los trozos que se vieron puestos */
    uint32_t *dmap, dmap_cap, ndmap;                                  /* saltos sabidos al jugar: instruccion+1 -> destino */
    struct tv *tv; uint32_t ntv; uint32_t *tvh, tvh_cap;
    struct vista spr[SPR_MAX]; uint32_t nspr;
    struct vista fon[FON_MAX]; uint32_t nfon; uint32_t *fon_ult;
    uint8_t pal[PAL_MAX][32]; uint32_t npal;
    struct ev *ev; uint32_t nev;
    int16_t *wav; uint32_t nwav, capwav;
    int sin_mem;
    uint32_t nejec, ejec_base, cuadros_expl, tramos, tramos_nuevos, ramas;
    uint32_t estaticos, vectores, tablas, entradas, despachos, parece_zonas, parece_tejas;
    struct tabla *tab; uint32_t ntab, tab_cap; uint8_t *tabmap;
    int fijo[4];                                                     /* el trozo que siempre estuvo en cada ventana ($8000...), o -1 */
    int org[1024];                                                   /* por trozo: la ventana en que se escribe (0-3: $8000-$E000) */
};
static int bit(const uint8_t *m, uint32_t i) { return m[i >> 3] >> (i & 7) & 1; }
static void pon_bit(uint8_t *m, uint32_t i) { m[i >> 3] |= (uint8_t)(1u << (i & 7)); }
static void quita_bit(uint8_t *m, uint32_t i) { m[i >> 3] &= (uint8_t)~(1u << (i & 7)); }
static int trivial(const uint8_t *b, uint32_t n) { for (uint32_t i = 1; i < n; i++) if (b[i] != b[0]) return 0; return 1; }
static uint32_t col_nes(uint8_t i) { return 0xFF000000u | nes_color(i & 63); }

/* ---------------------------------------------------------------- donde esta cada cosa */
static uint32_t trozo_de(const struct cap *c, uint32_t o) { return (o - c->ini) / UNIDAD; }
static int en_prg(const struct cap *c, uint32_t o) { return o >= c->ini && o < c->ini + c->pt; }
static uint32_t base_de(const struct cap *c, uint32_t u) { return 0x8000u + (uint32_t)c->org[u] * 0x2000u; }
static uint16_t dir_de(const struct cap *c, uint32_t o) { uint32_t u = trozo_de(c, o); return (uint16_t)(base_de(c, u) + ((o - c->ini) & (UNIDAD - 1))); }
/* el desplazamiento en el archivo de la direccion d vista desde el trozo u; NADA si no se sabe (otro banco) */
static uint32_t off_de(const struct cap *c, uint32_t u, uint16_t d)
{
    if (d < 0x8000) return NADA;
    int w = (d >> 13) & 3;
    if (c->org[u] == w) return c->ini + u * UNIDAD + (d & (UNIDAD - 1));
    if (c->fijo[w] >= 0) return c->ini + (uint32_t)c->fijo[w] * UNIDAD + (d & (UNIDAD - 1));
    return NADA;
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
/* el destino de la instruccion o (que lleva a d): por el trozo, por un banco fijo o (jsr y jmp) por lo que se vio al jugar */
static uint32_t destino(const struct cap *c, uint32_t o, uint16_t d)
{
    uint32_t t = off_de(c, trozo_de(c, o), d);
    if (t == NADA && (c->rom[o] == 0x20 || c->rom[o] == 0x4C)) t = dmap_busca(c, o);
    return t;
}

/* ---------------------------------------------------------------- jugar */
static void oye(void *ctx, uint16_t reg, uint8_t v, uint64_t ciclo)
{
    struct cap *c = (struct cap *)ctx;
    if (c->nev >= EV_MAX) return;
    c->ev[c->nev].t = (uint32_t)(ciclo * 44100u / CPU_HZ); c->ev[c->nev].r = (uint8_t)(reg - 0x4000); c->ev[c->nev].v = v; c->nev++;
}
static uint8_t mando(uint32_t f)
{
    if (f < 90) return 0;
    uint32_t k = f - 90; uint8_t b = 0;
    if ((k < 600 && k % 120 < 6) || k % 600 < 6) b |= NES_START;
    if (k > 200 && k % 37 < 4) b |= NES_A;
    if (k > 300 && k % 89 < 3) b |= NES_B;
    if (k > 240) { uint32_t m = (k / 30) % 8; b |= (uint8_t)(m < 4 ? NES_DCHA : m == 4 ? NES_IZQ : m == 5 ? NES_ARRIBA : m == 6 ? NES_ABAJO : 0); }
    return b;
}
static int32_t tv_pon(struct cap *c, const uint8_t *b)
{
    uint32_t h = fnv(b, 16), i = h & (c->tvh_cap - 1);
    while (c->tvh[i]) { struct tv *t = &c->tv[c->tvh[i] - 1]; int ig = 1; for (int k = 0; k < 16; k++) if (t->b[k] != b[k]) { ig = 0; break; } if (ig) return (int32_t)(c->tvh[i] - 1); i = (i + 1) & (c->tvh_cap - 1); }
    if (c->ntv >= TV_MAX) return -1;
    struct tv *t = &c->tv[c->ntv]; dmov(t->b, b, 16); t->h = h; t->off = -1;
    c->tvh[i] = ++c->ntv;
    return (int32_t)(c->ntv - 1);
}
/* los 16 bytes del tile en la direccion a de la PPU ($0000-$1FFF), y su sitio en el archivo (o -1 si es RAM) */
static const uint8_t *patron(const struct cap *c, uint32_t a, int32_t *off)
{
    const struct nes *n = c->ne;
    a &= 0x1FFF;
    uint32_t p = (n->chr_off[(a >> 10) & 7] + (a & 0x3FF)) % n->chr_tam;
    if (n->chr_es_ram) { *off = -1; return n->chr_ram + (a & 0x1FF0); }
    p &= ~15u;
    *off = (int32_t)(c->ini + c->pt + p);
    return n->chr + p;
}
static int32_t tv_de(struct cap *c, uint32_t a)
{
    int32_t off; const uint8_t *b = patron(c, a, &off);
    if (trivial(b, 16)) return -2;
    int32_t k = tv_pon(c, b);
    if (k >= 0 && off >= 0 && c->tv[k].off < 0) c->tv[k].off = off;
    return k;
}
static void dibuja(uint32_t *px, uint32_t w, uint32_t x0, uint32_t y0, const uint8_t *tb, int fl, const uint32_t *col, int transp)
{
    uint8_t idx[64]; teja_lee(TEJA_NES, tb, idx);
    for (int y = 0; y < 8; y++) for (int x = 0; x < 8; x++) {
        uint8_t v = idx[(fl & 2 ? 7 - y : y) * 8 + (fl & 1 ? 7 - x : x)];
        if (transp && !v) continue;
        px[(y0 + (uint32_t)y) * w + x0 + (uint32_t)x] = col[v];
    }
}
static uint32_t celda_hash(const uint32_t *px, uint32_t w, uint32_t x0, uint32_t y0, const uint32_t *col)
{
    uint8_t idx[64];
    for (int y = 0; y < 8; y++) for (int x = 0; x < 8; x++) idx[y * 8 + x] = (uint8_t)color_cerca(px[(y0 + (uint32_t)y) * w + x0 + (uint32_t)x], col, 4);
    return fnv(idx, 64);
}
static int repetidos(const uint32_t *col) { for (int a = 0; a < 4; a++) for (int b = a + 1; b < 4; b++) if (col[a] == col[b]) return 1; return 0; }
static uint16_t nt(const struct nes *n, uint16_t a)
{
    a &= 0x0FFF;
    switch (n->espejo) {
    case 0: return (uint16_t)(((a >> 1) & 0x400) | (a & 0x3FF));
    case 1: return (uint16_t)(a & 0x7FF);
    case 2: return (uint16_t)(a & 0x3FF);
    case 3: return (uint16_t)(0x400 | (a & 0x3FF));
    default: return a;
    }
}
static void foto(struct cap *c)
{
    struct nes *n = c->ne;
    /* los tiles de las dos tablas de patrones */
    for (uint32_t a = 0; a < 0x2000; a += 16) tv_de(c, a);
    /* la paleta */
    { uint8_t p[32]; for (int i = 0; i < 32; i++) p[i] = n->ppu.pal[i] & 63;
      if (!trivial(p, 32)) { uint32_t j = 0; for (; j < c->npal; j++) { int ig = 1; for (int x = 0; x < 32; x++) if (c->pal[j][x] != p[x]) { ig = 0; break; } if (ig) break; }
                             if (j == c->npal && c->npal < PAL_MAX) dmov(c->pal[c->npal++], p, 32); } }
    if (!(n->ppu.mask & 0x18)) return;                               /* la pantalla apagada */
    /* los sprites: los que se tocan, juntos */
    if ((n->ppu.mask & 0x10) && c->nspr < SPR_MAX) {
        int alto = n->ppu.ctrl & 0x20 ? 16 : 8, grupo[64], ok[64], x[64], y[64];
        for (int i = 0; i < 64; i++) { y[i] = n->ppu.oam[i * 4] + 1; x[i] = n->ppu.oam[i * 4 + 3]; ok[i] = y[i] < 240 && y[i] > 0; grupo[i] = i; }
        for (int i = 0; i < 64; i++) for (int j = i + 1; j < 64; j++) if (ok[i] && ok[j] && x[i] <= x[j] + 8 && x[j] <= x[i] + 8 && y[i] <= y[j] + alto && y[j] <= y[i] + alto) {
            int a = grupo[i], b = grupo[j]; if (a == b) continue;
            for (int k = 0; k < 64; k++) if (grupo[k] == b) grupo[k] = a;
        }
        for (int gr = 0; gr < 64 && c->nspr < SPR_MAX; gr++) {
            int x0 = 9999, y0 = 9999, x1 = -9999, y1 = -9999, k = 0;
            for (int i = 0; i < 64; i++) if (ok[i] && grupo[i] == gr) { k++; if (x[i] < x0) x0 = x[i]; if (y[i] < y0) y0 = y[i]; if (x[i] + 8 > x1) x1 = x[i] + 8; if (y[i] + alto > y1) y1 = y[i] + alto; }
            if (!k || x1 - x0 > 64 || y1 - y0 > 64) continue;
            uint32_t w = (uint32_t)(x1 - x0), h = (uint32_t)(y1 - y0);
            uint32_t *px = (uint32_t *)deco_alloc(w * h * 4); struct celda *ce = (struct celda *)deco_alloc((uint32_t)k * 2 * (uint32_t)sizeof *ce);
            if (!px || !ce) { if (px) deco_free(px); if (ce) deco_free(ce); c->sin_mem = 1; return; }
            for (uint32_t q = 0; q < w * h; q++) px[q] = TRANSP;
            uint32_t nc = 0;
            for (int i = 63; i >= 0; i--) {                              /* el de menor numero, encima */
                if (!ok[i] || grupo[i] != gr) continue;
                uint8_t ti = n->ppu.oam[i * 4 + 1], at = n->ppu.oam[i * 4 + 2];
                int fl = (at & 0x40 ? 1 : 0) | (at & 0x80 ? 2 : 0);
                uint32_t col[4]; for (int q = 0; q < 4; q++) col[q] = col_nes(n->ppu.pal[16 + (at & 3) * 4 + q]);
                col[0] = TRANSP;
                for (int parte = 0; parte < (alto == 16 ? 2 : 1); parte++) {
                    uint32_t a = alto == 16 ? (uint32_t)(ti & 1) * 0x1000u + (uint32_t)((ti & 0xFE) | ((parte ^ (fl & 2 ? 1 : 0)) & 1)) * 16u
                                            : (n->ppu.ctrl & 8 ? 0x1000u : 0u) + (uint32_t)ti * 16u;
                    int32_t off; const uint8_t *tb = patron(c, a, &off);
                    uint32_t cx = (uint32_t)(x[i] - x0), cy = (uint32_t)(y[i] - y0 + parte * 8);
                    dibuja(px, w, cx, cy, tb, fl, col, 1);
                    int32_t t = tv_de(c, a);
                    if (t >= 0 && !repetidos(col)) { struct celda *q = &ce[nc++]; q->x = (uint16_t)cx; q->y = (uint16_t)cy; q->tv = (uint32_t)t; q->fl = (uint8_t)fl; dmov(q->col, col, 16); }
                }
            }
            for (uint32_t q = 0; q < nc; q++) ce[q].hash = celda_hash(px, w, ce[q].x, ce[q].y, ce[q].col);
            uint32_t firma = fnv((const uint8_t *)px, w * h * 4) ^ w * 131 ^ h;
            int repe = 0; for (uint32_t q = 0; q < c->nspr; q++) if (c->spr[q].firma == firma && c->spr[q].w == w && c->spr[q].h == h) { repe = 1; break; }
            if (repe || !nc) { deco_free(px); deco_free(ce); continue; }
            struct vista *v = &c->spr[c->nspr++]; v->px = px; v->w = (uint16_t)w; v->h = (uint16_t)h; v->c = ce; v->nc = nc; v->firma = firma;
        }
    }
    /* el fondo: la pantalla que se ve (32x30 tiles) */
    if (n->ppu.mask & 0x08) {
        uint16_t base = (uint16_t)(0x2000 + (n->ppu.ctrl & 3) * 0x400); uint32_t cambia = 0, mapa[960];
        for (uint32_t i = 0; i < 960; i++) {
            uint8_t t = n->ppu.vram[nt(n, (uint16_t)(base + i))];
            uint8_t at = n->ppu.vram[nt(n, (uint16_t)(base + 0x3C0 + (i / 32 / 4) * 8 + (i % 32) / 4))];
            uint32_t pal = at >> ((((i / 32) & 2) << 1) | ((i % 32) & 2)) & 3;
            mapa[i] = t | pal << 8;
            if (c->fon_ult[i] != mapa[i]) cambia++;
        }
        if ((c->nfon == 0 || cambia > 200) && c->nfon < FON_MAX) {
            uint32_t *px = (uint32_t *)deco_alloc(256 * 240 * 4); struct celda *ce = (struct celda *)deco_alloc(960 * (uint32_t)sizeof *ce);
            if (!px || !ce) { if (px) deco_free(px); if (ce) deco_free(ce); c->sin_mem = 1; return; }
            uint32_t nc = 0, tabla = n->ppu.ctrl & 0x10 ? 0x1000u : 0u;
            for (uint32_t i = 0; i < 960; i++) {
                uint32_t a = tabla + (mapa[i] & 255) * 16, p = mapa[i] >> 8;
                uint32_t col[4]; for (int q = 0; q < 4; q++) col[q] = col_nes(n->ppu.pal[q ? p * 4 + (uint32_t)q : 0]);
                int32_t off; const uint8_t *tb = patron(c, a, &off);
                uint32_t cx = (i % 32) * 8, cy = (i / 32) * 8;
                dibuja(px, 256, cx, cy, tb, 0, col, 0);
                int32_t t = tv_de(c, a);
                if (t >= 0 && !repetidos(col)) { struct celda *q = &ce[nc++]; q->x = (uint16_t)cx; q->y = (uint16_t)cy; q->tv = (uint32_t)t; q->fl = 0; dmov(q->col, col, 16); }
            }
            if (nc < 4) { deco_free(px); deco_free(ce); return; }
            for (uint32_t q = 0; q < nc; q++) ce[q].hash = celda_hash(px, 256, ce[q].x, ce[q].y, ce[q].col);
            struct vista *v = &c->fon[c->nfon++]; v->px = px; v->w = 256; v->h = 240; v->c = ce; v->nc = nc; v->firma = 0;
            for (uint32_t i = 0; i < 960; i++) c->fon_ult[i] = mapa[i];
        }
    }
}
/* un cuadro con esos botones, apuntando cada inicio de instruccion del PRG (una vez), su ventana y los saltos a otra ventana */
static void un_cuadro(struct cap *c, uint8_t botones)
{
    struct nes *n = c->ne;
    n->botones[0] = botones;
    n->cuadro_listo = 0;
    for (int guarda = 0; !n->cuadro_listo && guarda < 200000; guarda++) {
        uint16_t pc = n->cpu.pc; uint32_t o = NADA;
        if (pc >= 0x8000) {
            int w = (pc >> 13) & 3;
            uint32_t p = (n->prg_off[w] + (pc & 0x1FFF)) % n->prg_tam;
            o = c->ini + p;
            uint32_t u = p / UNIDAD;
            if (c->vent[u][w] < 0xFFFFFFF0u) c->vent[u][w]++;
            if (!bit(c->ini_b, o)) {
                pon_bit(c->ini_b, o); c->nejec++;
                int l = m65_largo(c->rom + o, c->n - o); if (l < 1) l = 1;
                for (int k = 0; k < l && o + (uint32_t)k < c->n; k++) pon_bit(c->ejec, o + (uint32_t)k);
            }
        }
        uint8_t op = o != NADA ? c->rom[o] : 0;
        nes_paso(n);
        if (o != NADA && (op == 0x20 || op == 0x4C)) {                   /* jsr/jmp: a donde se fue (para saber el banco) */
            uint16_t d = n->cpu.pc;
            if (d >= 0x8000) { uint32_t t = c->ini + (n->prg_off[(d >> 13) & 3] + (d & 0x1FFF)) % n->prg_tam; if (trozo_de(c, t) != trozo_de(c, o)) dmap_pon(c, o, t); }
        }
    }
    for (int w = 0; w < 4; w++) { uint32_t u = (n->prg_off[w] % n->prg_tam) / UNIDAD; if (u < c->nu) pon_bit(c->visto + (uint32_t)w * c->vb, u); }
    n->cuadros++;
}
static uint32_t azar(uint32_t *s) { uint32_t x = *s; x ^= x << 13; x ^= x >> 17; x ^= x << 5; return *s = x ? x : 0x2545F491u; }
static const uint8_t COMBOS[] = { 0, NES_A, NES_B, NES_START, NES_SELECT, NES_DCHA, NES_IZQ, NES_ARRIBA, NES_ABAJO, NES_DCHA | NES_A, NES_IZQ | NES_A,
                                  NES_DCHA | NES_B, NES_ARRIBA | NES_A, NES_ABAJO | NES_A, NES_A | NES_B, NES_SELECT | NES_START, NES_A, NES_DCHA, NES_START };
static int explora(struct cap *c, const struct deco_es *es)
{
    struct nes *n = c->ne;
    uint32_t tam = nes_estado_tam();
    uint8_t *est[RAMAS]; uint32_t pts[RAMAS], usos[RAMAS]; int k_n = 0;
    est[0] = (uint8_t *)deco_alloc(tam); uint8_t *hall = (uint8_t *)deco_alloc(tam);
    if (!est[0] || !hall) { if (est[0]) deco_free(est[0]); if (hall) deco_free(hall); return 0; }
    if (!nes_estado_guarda(n, est[0], tam)) { deco_free(est[0]); deco_free(hall); return 0; }
    pts[0] = 1; usos[0] = 0; k_n = 1;
    int ult = 0;
    uint32_t sem = 0x9E3779B9u ^ c->n ^ (uint32_t)c->rom[c->ini + c->pt - 4] << 8 ^ c->rom[c->ini + c->pt - 3], quietos = 0;
    n->deco_oye = 0;
    int16_t tmp[2048];
    while (c->cuadros_expl + TRAMO <= EXPLORA_CUADROS && quietos < QUIETOS) {
        if (es->cancela && es->cancela(es->ctx)) { for (int i = 0; i < k_n; i++) deco_free(est[i]); deco_free(hall); return DECO_E_CANCELA; }
        if (es->fase) es->fase(es->ctx, DECO_F_JUEGA, (int)((CUADROS + c->cuadros_expl) * 100 / (CUADROS + EXPLORA_CUADROS)));
        int k = 0;
        for (int i = 1; i < k_n; i++) if ((uint64_t)pts[i] * (usos[k] + 1) > (uint64_t)pts[k] * (usos[i] + 1)) k = i;
        if (c->tramos & 1) k = ult;
        if (nes_estado_carga(n, est[k], tam)) break;
        usos[k]++;
        uint32_t antes = c->nejec, visto = c->nejec, dura = 0; uint8_t bot = 0; int hay = 0;
        for (uint32_t f = 0; f < TRAMO; f++) {
            if (!dura) { uint32_t r = azar(&sem); dura = 4 + r % 28; bot = COMBOS[(r >> 8) % sizeof COMBOS]; }
            dura--;
            un_cuadro(c, bot);
            while (nes_saca(n, tmp, 1024) > 0) { }
            if ((c->cuadros_expl + f) % 12 == 0) foto(c);
            if (c->sin_mem) { for (int i = 0; i < k_n; i++) deco_free(est[i]); deco_free(hall); return DECO_E_MEMORIA; }
            if (c->nejec != visto) { visto = c->nejec; hay = nes_estado_guarda(n, hall, tam) != 0; }
        }
        c->cuadros_expl += TRAMO; c->tramos++;
        uint32_t nuevos = c->nejec - antes;
        if (!nuevos) { quietos++; continue; }
        quietos = 0; c->tramos_nuevos++; pts[k] += nuevos;
        int s = k_n;
        if (k_n < RAMAS) { est[k_n] = (uint8_t *)deco_alloc(tam); if (est[k_n]) k_n++; else s = -1; }
        else { s = -1; for (int i = 0; i < k_n; i++) if (i != k && (s < 0 || (uint64_t)pts[i] * (usos[s] + 1) < (uint64_t)pts[s] * (usos[i] + 1))) s = i; }
        if (s >= 0 && hay) { uint8_t *x = est[s]; est[s] = hall; hall = x; pts[s] = nuevos; usos[s] = 0; c->ramas++; ult = s; }
        else if (s == k_n - 1 && s > 0 && !hay) deco_free(est[--k_n]);
    }
    for (int i = 0; i < k_n; i++) deco_free(est[i]);
    deco_free(hall);
    return 0;
}
static int juega(struct cap *c, const struct deco_es *es)
{
    struct nes *n = c->ne;
    uint8_t *copia = (uint8_t *)deco_alloc(c->n);
    if (!copia) return DECO_E_MEMORIA;
    dmov(copia, c->rom, c->n);
    if (nes_carga(n, copia, c->n, -1)) { deco_free(copia); return DECO_E_ROM; }
    n->destino = n->pantalla;
    nes_pon_salida(n, 44100);
    n->deco_oye = oye; n->deco_ctx = c;
    int16_t tmp[4096];
    for (uint32_t f = 0; f < CUADROS; f++) {
        if (es->cancela && es->cancela(es->ctx)) { deco_free(copia); return DECO_E_CANCELA; }
        if (es->fase && f % 60 == 0) es->fase(es->ctx, DECO_F_JUEGA, (int)(f * 100 / (CUADROS + EXPLORA_CUADROS)));
        un_cuadro(c, mando(f));
        for (;;) {
            int k = nes_saca(n, tmp, 2048); if (k <= 0) break;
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
    c->ejec_base = c->nejec;
    int x = explora(c, es);
    n->deco_oye = 0;
    deco_free(copia);
    return x;
}
/* en que ventana se escribe cada trozo: donde mas se ejecuto; si no se ejecuto, donde suele ir en ese mapeador */
static void pon_orgs(struct cap *c)
{
    for (int w = 0; w < 4; w++) {                                    /* los fijos: un solo trozo visto en esa ventana */
        int cual = -1, cuantos = 0;
        for (uint32_t u = 0; u < c->nu; u++) if (bit(c->visto + (uint32_t)w * c->vb, u)) { cual = (int)u; cuantos++; }
        c->fijo[w] = cuantos == 1 ? cual : -1;
    }
    for (uint32_t u = 0; u < c->nu && u < 1024; u++) {
        int mejor = -1; uint32_t mx = 0;
        for (int w = 0; w < 4; w++) if (c->vent[u][w] > mx) { mx = c->vent[u][w]; mejor = w; }
        if (mejor < 0) {
            int nu = (int)c->nu;
            if (c->mapper == 4) mejor = (int)u == nu - 1 ? 3 : (int)u == nu - 2 ? 2 : 0;
            else if (c->mapper == 1 || c->mapper == 2 || c->mapper == 71) mejor = (int)u >= nu - 2 ? 2 + ((int)u & 1) : (int)u & 1;
            else if (nu <= 2) mejor = 2 + ((int)u & 1);              /* NROM de 16 KB: en $C000 (alli estan los vectores) */
            else mejor = (int)u & 3;
            for (int w = 3; w >= 0; w--) if (bit(c->visto + (uint32_t)w * c->vb, u)) { mejor = w; break; }   /* se vio puesto: la mas alta (los vectores) */
        }
        c->org[u] = mejor;
    }
}

/* ---------------------------------------------------------------- las regiones de la ROM que no son codigo */
enum { RG_GRAF = 1 };
struct region { uint32_t off, len; int tipo; char archivo[48]; uint32_t ntejas; };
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
static uint32_t busca_regiones(struct cap *c, struct region *rg, uint32_t maxr)
{
    uint32_t nr = 0;
    /* el CHR en ROM: todo graficos, un PNG por banco de 8 KB */
    for (uint32_t b = 0; b * 8192u < c->ct && nr < maxr; b++) {
        struct region *r = &rg[nr++]; r->off = c->ini + c->pt + b * 8192u; r->len = 8192; r->tipo = RG_GRAF; r->ntejas = 512;
        struct tx t; dzero(&t, sizeof t); tx_pon(&t, "tiles/chr_"); tx_hex(&t, b, 2); tx_pon(&t, ".png"); dcp(r->archivo, t.d ? t.d : "", sizeof r->archivo); tx_libera(&t);
    }
    /* los tiles vistos que no son del CHR, en el PRG (los juegos con CHR en RAM los copian de ahi) */
    uint32_t nbusca = 0; for (uint32_t i = 0; i < c->ntv; i++) if (c->tv[i].off < 0) nbusca++;
    if (!nbusca) return nr;
    uint32_t cap = 1; while (cap < c->ntv * 2 + 2) cap <<= 1;
    uint32_t *tab = (uint32_t *)deco_alloc(cap * 4); struct match *m = (struct match *)deco_alloc(MATCH_MAX * (uint32_t)sizeof *m);
    if (!tab || !m) { if (tab) deco_free(tab); if (m) deco_free(m); return nr; }
    for (uint32_t i = 0; i < cap; i++) tab[i] = 0;
    for (uint32_t i = 0; i < c->ntv; i++) if (c->tv[i].off < 0) { uint32_t j = c->tv[i].h & (cap - 1); while (tab[j]) j = (j + 1) & (cap - 1); tab[j] = i + 1; }
    uint32_t nm = 0;
    for (uint32_t o = c->ini; o + 16 <= c->ini + c->pt && nm < MATCH_MAX; o++) {
        uint32_t h = fnv(c->rom + o, 16), j = h & (cap - 1);
        while (tab[j]) {
            const struct tv *t = &c->tv[tab[j] - 1];
            if (t->h == h) { int ig = 1; for (int k = 0; k < 16; k++) if (t->b[k] != c->rom[o + (uint32_t)k]) { ig = 0; break; } if (ig) { m[nm].off = o; m[nm].tv = tab[j] - 1; nm++; break; } }
            j = (j + 1) & (cap - 1);
        }
    }
    deco_free(tab);
    ordena(m, nm);
    for (uint32_t i = 0; i < nm && nr < maxr; ) {
        uint32_t ini = m[i].off, fin = ini + 16, cuantos = 1, j = i + 1;
        if (ejecutado(c, ini, 16)) { i++; continue; }
        while (j < nm) {
            uint32_t o = m[j].off;
            if (o < fin) { j++; continue; }
            if ((o - ini) % 16 || o - fin > 8 * 16 || trozo_de(c, o + 15) != trozo_de(c, ini) || ejecutado(c, fin, o + 16 - fin)) break;
            fin = o + 16; cuantos++; j++;
        }
        if (cuantos >= 2 && !solapa(rg, nr, ini, fin - ini)) {
            struct region *r = &rg[nr++]; r->off = ini; r->len = fin - ini; r->tipo = RG_GRAF; r->ntejas = r->len / 16;
            nombre_off(r->archivo, sizeof r->archivo, "tiles/rom_", ini, ".png");
            for (uint32_t k = i; k < j; k++) if (m[k].off >= ini && m[k].off < fin && (m[k].off - ini) % 16 == 0 && c->tv[m[k].tv].off < 0) c->tv[m[k].tv].off = (int32_t)m[k].off;
        }
        i = j;
    }
    deco_free(m);
    orden_rg(rg, nr);
    return nr;
}

/* ---------------------------------------------------------------- seguir el codigo */
/* una instruccion en o que se puede escribir (su texto vuelve a dar sus bytes) y no se sale de su trozo. Su largo, 0 si no */
static int instr_ok(const struct cap *c, uint32_t o, uint16_t *d, int *fl)
{
    if (!en_prg(c, o)) return 0;
    uint32_t fin = c->ini + (trozo_de(c, o) + 1) * UNIDAD; if (fin > c->ini + c->pt) fin = c->ini + c->pt;
    char t[64]; uint8_t b[4]; const char *e = 0;
    int l = m65_dis(c->rom + o, fin - o, dir_de(c, o), t, sizeof t, 0, 0, d, fl);
    if (!l) return 0;
    int k = m65_ensambla(t, dir_de(c, o), 0, 0, b, &e);
    if (k != l || e) return 0;
    for (int i = 0; i < l; i++) if (b[i] != c->rom[o + (uint32_t)i]) return 0;
    return l;
}
struct mc { struct cap *c; uint8_t *codigo, *dentro, *etiq, *en_rg, *mirado, *es_desp, *dmir; uint32_t *pila, np, cap, pasos; uint32_t *de, *de_cuando, id; };
static int libre(struct mc *q, uint32_t o, uint32_t l)
{
    for (uint32_t i = 0; i < l; i++) { uint32_t x = o + i; if (!en_prg(q->c, x) || bit(q->codigo, x) || bit(q->dentro, x) || bit(q->en_rg, x) || bit(q->c->tabmap, x)) return 0; }
    return 1;
}
static void empuja(struct mc *q, uint32_t t) { if (q->np < q->cap && en_prg(q->c, t) && !bit(q->mirado, t)) q->pila[q->np++] = t; }
/* parece el principio de algo que se ejecuta: ya se ejecuto o ya se siguio, o sus primeras instrucciones se pueden escribir */
static int destino_ok(struct mc *q, uint32_t t)
{
    struct cap *c = q->c;
    if (t == NADA || !en_prg(c, t) || bit(q->en_rg, t) || bit(c->tabmap, t) || bit(q->dentro, t)) return 0;
    if (bit(q->codigo, t) || bit(c->ini_b, t)) return 1;
    uint32_t o = t;
    if (c->rom[t] == 0x00 || c->rom[t] == 0xFF) return 0;             /* brk, o relleno */
    for (int k = 0; k < 3; k++) { uint16_t d; int fl; int l = instr_ok(c, o, &d, &fl); if (!l) return 0; if (fl == 2) return 1; o += (uint32_t)l; }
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
}
/* la entrada k de una tabla (lo: bytes bajos o palabras; hi: bytes altos, o NADA si son palabras) */
static uint16_t entrada(const struct cap *c, uint32_t lo, uint32_t hi, uint32_t k, int menos1)
{
    uint16_t d = hi == NADA ? (uint16_t)(c->rom[lo + k * 2] | c->rom[lo + k * 2 + 1] << 8) : (uint16_t)(c->rom[lo + k] | c->rom[hi + k] << 8);
    return (uint16_t)(d + (menos1 ? 1 : 0));
}
/* lee una tabla de saltos: de palabras en lo (hi = NADA) o partida en lo y hi; vista desde el trozo u. Las entradas, 0 si no hay */
static uint32_t lee_tabla(struct mc *q, uint32_t lo, uint32_t hi, uint32_t u, int menos1, uint32_t minimo)
{
    struct cap *c = q->c; uint32_t n = 0, menor = NADA, paso = hi == NADA ? 2 : 1;
    if (lo == NADA || !en_prg(c, lo) || (hi != NADA && !en_prg(c, hi))) return 0;
    for (uint32_t i = 0; i < c->ntab; i++) if (c->tab[i].off == lo) return 0;
    for (; n < TABLA_MAX; n++) {
        uint32_t e = lo + n * paso, e2 = hi == NADA ? NADA : hi + n;
        if (trozo_de(c, e + paso - 1) != trozo_de(c, lo) || e >= menor || !libre(q, e, paso)) break;
        if (e2 != NADA && (trozo_de(c, e2) != trozo_de(c, hi) || e2 >= menor || !libre(q, e2, 1) || (e2 >= lo && e2 < lo + (n + 1)) || (e >= hi && e < hi + n + 1))) break;
        uint32_t t = off_de(c, u, entrada(c, lo, hi, n, menos1));
        if (!destino_ok(q, t)) break;
        if (t > lo && t < menor) menor = t;
        if (hi != NADA && t > hi && t < menor) menor = t;
    }
    if (n < minimo) return 0;
    apunta_tabla(c, lo, n, hi == NADA ? TB_W : TB_LO, hi, u, menos1);
    if (hi != NADA) apunta_tabla(c, hi, n, TB_HI, lo, u, menos1);
    for (uint32_t k = 0; k < n; k++) { uint32_t t = off_de(c, u, entrada(c, lo, hi, k, menos1)); pon_bit(q->etiq, t); empuja(q, t); }
    pon_bit(q->etiq, lo); if (hi != NADA) pon_bit(q->etiq, hi);
    c->tablas++; c->entradas += n;
    return n;
}
/* la rutina en t saca la vuelta de la pila (dos pla al principio) y acaba en jmp (zp): detras de cada jsr va una tabla */
static int despachador(struct mc *q, uint32_t t)
{
    struct cap *c = q->c;
    if (!en_prg(c, t)) return 0;
    if (bit(q->dmir, t)) return bit(q->es_desp, t);
    pon_bit(q->dmir, t);
    uint32_t o = t; int pla = 0, si = 0;
    for (int k = 0; k < 24; k++) {
        uint16_t d; int fl; int l = instr_ok(c, o, &d, &fl); if (!l) break;
        uint8_t op = c->rom[o];
        if (op == 0x68 && k < 12) pla++;
        if (op == 0x6C) { si = pla >= 2; break; }
        if (op == 0x4C) { uint32_t t2 = off_de(c, trozo_de(c, o), d); if (t2 == NADA) break; o = t2; continue; }
        if (fl == 2 || op == 0x20 || op == 0x48 || op == 0x08) break;
        o += (uint32_t)l;
    }
    if (si) pon_bit(q->es_desp, t);
    return si;
}
/* sigue el codigo desde o hasta un salto sin vuelta, un final o algo ya seguido. Para las tablas se lleva lo ultimo leido de una
 * tabla con lda tabla,x/y (la direccion), lo empujado con pha (las dos ultimas) y de donde salio lo guardado en cada byte de la
 * RAM ($0000-$07FF) con sta */
static void traza(struct mc *q, uint32_t o)
{
    struct cap *c = q->c;
    uint32_t lda = NADA, push[2] = { NADA, NADA }; int edad_lda = 99, edad_push = 99;
    uint32_t id = ++q->id;                                           /* lo guardado en la RAM vale en este tramo y 40 instrucciones */
#define DE_VALE(a) (q->de_cuando[(a) * 2] == id && (uint32_t)k - q->de_cuando[(a) * 2 + 1] <= 40u)
    for (int k = 0; k < 4096 && q->pasos < 4000000; k++, q->pasos++) {
        if (!en_prg(c, o) || bit(q->dentro, o) || bit(c->tabmap, o) || (k && bit(q->mirado, o))) break;
        uint16_t d = 0; int fl = 0;
        int l = instr_ok(c, o, &d, &fl);
        if (!l) break;
        int choca = 0; for (int x = 0; x < l; x++) if (bit(q->en_rg, o + (uint32_t)x) || bit(c->tabmap, o + (uint32_t)x) || (x && bit(q->codigo, o + (uint32_t)x))) choca = 1;
        if (choca) break;
        if (!bit(q->codigo, o) && !bit(c->ini_b, o)) c->estaticos++;
        pon_bit(q->codigo, o); pon_bit(q->mirado, o);
        for (int x = 1; x < l; x++) pon_bit(q->dentro, o + (uint32_t)x);
        uint8_t op = c->rom[o]; uint32_t u = trozo_de(c, o);
        if (fl && op != 0x6C) {                                          /* jmp ($xxxx): lo de dentro no es el destino */
            uint32_t t = destino(c, o, d);
            if (t != NADA && en_prg(c, t)) { pon_bit(q->etiq, t); empuja(q, t); }
            if (op == 0x20 && t != NADA && despachador(q, t)) {          /* jsr a un despachador: detras, la tabla */
                uint32_t ne = lee_tabla(q, o + 3, NADA, u, 0, 1);
                if (ne) { c->despachos++; break; }
            }
        }
        /* las tablas */
        edad_lda++; edad_push++;
        if (op == 0x85) d = c->rom[o + 1];                                /* sta zp: m65_dis no da destino en pagina cero */
        if (op == 0xBD || op == 0xB9) { lda = off_de(c, u, d); edad_lda = 0; }               /* lda tabla,x / lda tabla,y */
        else if (op == 0x48) { if (edad_lda <= 1 && lda != NADA) { push[0] = push[1]; push[1] = lda; edad_push = 0; } else { push[0] = push[1] = NADA; } }
        else if ((op == 0x85 || op == 0x8D) && d < 0x800 && edad_lda <= 1 && lda != NADA) { q->de[d] = lda; q->de_cuando[d * 2] = id; q->de_cuando[d * 2 + 1] = (uint32_t)k; }
        else if ((op == 0x85 || op == 0x8D) && d < 0x800) q->de_cuando[d * 2] = 0;
        if (op == 0x60 && edad_push <= 4 && push[0] != NADA && push[1] != NADA) {   /* el truco de rts: primero el alto, luego el bajo */
            uint32_t hi = push[0], lo = push[1];
            if (hi == lo + 1) lee_tabla(q, lo, NADA, u, 1, 2); else lee_tabla(q, lo, hi, u, 1, 2);
        }
        if (op == 0x6C && d < 0x7FF && DE_VALE(d) && DE_VALE(d + 1)) {        /* jmp (zp): las dos mitades salieron de tablas */
            uint32_t lo = q->de[d], hi = q->de[d + 1];
            if (hi == lo + 1) lee_tabla(q, lo, NADA, u, 0, 2); else lee_tabla(q, lo, hi, u, 0, 2);
        }
        if (fl == 2) break;
        o += (uint32_t)l;
        if (trozo_de(c, o) != u) break;
    }
#undef DE_VALE
}
static void marca_codigo(struct cap *c, const struct region *rg, uint32_t nr, uint8_t *codigo, uint8_t *etiq)
{
    uint32_t nb = c->n / 8 + 1;
    struct mc q; dzero(&q, sizeof q); q.c = c; q.codigo = codigo; q.dentro = codigo + nb; q.etiq = etiq; q.cap = 65536;
    q.en_rg = (uint8_t *)deco_alloc(nb); q.mirado = (uint8_t *)deco_alloc(nb); q.es_desp = (uint8_t *)deco_alloc(nb); q.dmir = (uint8_t *)deco_alloc(nb);
    q.pila = (uint32_t *)deco_alloc(q.cap * 4);
    q.de = (uint32_t *)deco_alloc(0x800 * 4); q.de_cuando = (uint32_t *)deco_alloc(0x800 * 8);
    if (q.de_cuando) dzero(q.de_cuando, 0x800 * 8);
    if (!c->tabmap) c->tabmap = (uint8_t *)deco_alloc(nb);
    c->ntab = 0; c->estaticos = c->vectores = c->tablas = c->entradas = c->despachos = 0;
    if (q.en_rg && q.mirado && q.es_desp && q.dmir && q.pila && q.de && q.de_cuando && c->tabmap) {
        dzero(q.en_rg, nb); dzero(q.mirado, nb); dzero(q.es_desp, nb); dzero(q.dmir, nb); dzero(c->tabmap, nb);
        for (uint32_t i = 0; i < nr; i++) for (uint32_t k = 0; k < rg[i].len; k++) pon_bit(q.en_rg, rg[i].off + k);
        /* lo ejecutado, en orden; despues los vectores de cada trozo que va en $E000; y lo que vaya saliendo */
        for (uint32_t o = c->ini; o < c->ini + c->pt; o++)
            if (bit(c->ini_b, o) && !bit(q.en_rg, o) && !bit(q.mirado, o)) { traza(&q, o); while (q.np) { uint32_t t = q.pila[--q.np]; if (!bit(q.mirado, t)) traza(&q, t); } }
        for (uint32_t u = 0; u < c->nu; u++) {
            if (c->org[u] != 3) continue;
            for (uint32_t v = 0; v < 3; v++) {
                uint32_t p = c->ini + u * UNIDAD + 0x1FFA + v * 2; if (p + 1 >= c->n) continue;
                uint32_t t = off_de(c, u, (uint16_t)(c->rom[p] | c->rom[p + 1] << 8));
                if (t != NADA && !bit(q.mirado, t) && destino_ok(&q, t)) { pon_bit(etiq, t); traza(&q, t); if (bit(codigo, t)) c->vectores++; while (q.np) { uint32_t t2 = q.pila[--q.np]; if (!bit(q.mirado, t2)) traza(&q, t2); } }
                else if (t != NADA && en_prg(c, t)) pon_bit(etiq, t);
            }
        }
        while (q.np) { uint32_t t = q.pila[--q.np]; if (!bit(q.mirado, t)) traza(&q, t); }
    }
    if (q.pila) deco_free(q.pila);
    if (q.de) deco_free(q.de);
    if (q.de_cuando) deco_free(q.de_cuando);
    if (q.en_rg) deco_free(q.en_rg);
    if (q.mirado) deco_free(q.mirado);
    if (q.es_desp) deco_free(q.es_desp);
    if (q.dmir) deco_free(q.dmir);
}

/* ---------------------------------------------------------------- los graficos que no se vieron (como el 775, con tiles de la NES) */
/* un tile de la NES lo parece si casi ningun pixel esta solo, los de color tienen debajo o encima otro igual, los pixeles de al lado
 * se parecen mucho (en horizontal y en vertical), y no es un texto, ni numeros seguidos, ni rayas verticales (una tabla). Casi vacio
 * (12 bytes a $00 o a $FF, o menos de 8 pixeles de color): ni si ni no. Ajustado con el CHR de juegos libres (son tiles) y su PRG. */
static int teja_parece(const uint8_t *b)
{
    int ceros = 0, unos = 0, txt = 0, fuera = 0, inc = 0;
    for (int k = 0; k < 16; k++) {
        if (!b[k]) ceros++; else if (b[k] == 0xFF) unos++;
        if (b[k] >= 0x20 && b[k] < 0x7F) { txt++; if ((b[k] & 15) < 2 || (b[k] & 15) > 7) fuera++; }
        if (k < 15 && b[k + 1] == (uint8_t)(b[k] + 1)) inc++;
    }
    if (ceros >= 12 || unos >= 12) return -1;
    uint8_t p[8][8]; int nz = 0;
    for (int y = 0; y < 8; y++) for (int x = 0; x < 8; x++) { p[y][x] = (uint8_t)((b[y] >> (7 - x) & 1) | (b[y + 8] >> (7 - x) & 1) << 1); if (p[y][x]) nz++; }
    if (nz < 8) return -1;
    if ((txt >= 14 && fuera >= 4) || inc >= 4) return 0;
    int iso = 0, isonz = 0, isov = 0, he = 0, ve = 0, rid = 0;
    for (int y = 0; y < 8; y++) for (int x = 0; x < 8; x++) {
        uint8_t v = p[y][x];
        int vert = (y > 0 && p[y - 1][x] == v) || (y < 7 && p[y + 1][x] == v), lado = (x > 0 && p[y][x - 1] == v) || (x < 7 && p[y][x + 1] == v);
        if (!vert && !lado) { iso++; if (v) isonz++; }
        if (v && !vert) isov++;
        if (x < 7 && p[y][x + 1] == v) he++;
        if (y > 0 && p[y - 1][x] == v) ve++;
    }
    for (int y = 1; y < 8; y++) { int ig = 1; for (int x = 0; x < 8; x++) if (p[y][x] != p[y - 1][x]) ig = 0; rid += ig; }
    if (rid >= 5 && he < 28) return 0;                              /* rayas verticales: columnas de una tabla */
    return iso <= 8 && isonz * 4 <= nz && isov * 2 <= nz && rid < 7 && he + ve >= 72;
}
static void parecidos(const uint8_t *b, uint32_t *he, uint32_t *ve)
{
    for (int y = 0; y < 8; y++) for (int x = 0; x < 8; x++) {
        int v = (b[y] >> (7 - x) & 1) | (b[y + 8] >> (7 - x) & 1) << 1;
        if (x < 7 && v == ((b[y] >> (6 - x) & 1) | (b[y + 8] >> (6 - x) & 1) << 1)) (*he)++;
        if (y > 0 && v == ((b[y - 1] >> (7 - x) & 1) | (b[y + 7] >> (7 - x) & 1) << 1)) (*ve)++;
    }
}
static void ordena16(uint16_t *a, uint32_t n)
{
    for (uint32_t h = n / 2; h > 0; h /= 2) for (uint32_t i = h; i < n; i++) { uint16_t t = a[i]; uint32_t j = i; while (j >= h && a[j - h] > t) { a[j] = a[j - h]; j -= h; } a[j] = t; }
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
    uint32_t nuevas = 0;
    for (uint32_t fase = 0; fase < 16 && nr < maxr; fase++) {
        for (uint32_t o = c->ini + fase; o + 16 <= c->ini + c->pt && nr < maxr; ) {
            int ocu = 0; for (int k = 0; k < 16; k++) if (bit(ocupa, o + (uint32_t)k)) { ocu = 1; break; }
            if (ocu || teja_parece(c->rom + o) != 1) { o += 16; continue; }
            uint32_t ini = o, ult = o, malos = 0, vacios = 0;
            for (uint32_t q = o; q + 16 <= c->ini + c->pt && trozo_de(c, q) == trozo_de(c, ini) && trozo_de(c, q + 15) == trozo_de(c, ini); q += 16) {
                int ocq = 0; for (int k = 0; k < 16; k++) if (bit(ocupa, q + (uint32_t)k)) { ocq = 1; break; }
                if (ocq) break;
                int v = teja_parece(c->rom + q);
                if (v == 1) { ult = q; malos = 0; vacios = 0; }
                else if (v == 0) { if (++malos >= 3) break; }
                else if (++vacios >= 8) break;
            }
            uint32_t n = (ult - ini) / 16 + 1, si = 0, no = 0, he = 0, ve = 0;
            for (uint32_t q = ini; q <= ult; q += 16) { int v = teja_parece(c->rom + q); if (v == 1) si++; else if (v == 0) no++; parecidos(c->rom + q, &he, &ve); }
            int vale = n >= 8 && si * 4 >= (si + no) * 3 && ve * 5 >= he * 4 && ve <= he * 2;
            if (vale) {                                                 /* filas repetidas (lo comprimido no repite nada): 8 de cada 100 */
                uint32_t nf = n * 8, rep = 0; uint16_t *f = (uint16_t *)deco_alloc(nf * 2);
                if (!f) vale = 0;
                else {
                    for (uint32_t k = 0; k < nf; k++) { uint32_t t = ini + (k / 8) * 16 + k % 8; f[k] = (uint16_t)(c->rom[t] << 8 | c->rom[t + 8]); }
                    ordena16(f, nf);
                    for (uint32_t k = 0; k < nf; ) { uint32_t j2 = k; while (j2 < nf && f[j2] == f[k]) j2++; if (j2 - k > 1) rep += j2 - k; k = j2; }
                    deco_free(f);
                    vale = rep * 100 >= nf * 8;
                }
            }
            if (vale) {
                struct region *r = &rg[nr++]; r->off = ini; r->len = n * 16; r->tipo = RG_GRAF; r->ntejas = n;
                nombre_off(r->archivo, sizeof r->archivo, "tiles/parece_", ini, ".png");
                for (uint32_t k = 0; k < r->len; k++) pon_bit(ocupa, ini + k);
                c->parece_zonas++; c->parece_tejas += n; nuevas++;
            }
            o = ult + 16;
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
    tx_c(&t, 'L'); tx_hex(&t, trozo_de(c, off), cifras(c)); tx_c(&t, '_'); tx_hex(&t, dir_de(c, off), 4);
    dcp(o, t.d ? t.d : "L", 24); tx_libera(&t);
}
static const char *etiqueta(void *ctx, uint16_t d)
{
    struct gen *gn = (struct gen *)ctx;
    if (gn->intento) return 0;
    uint32_t t = destino(gn->c, gn->o, d);
    if (t == NADA || t >= gn->c->n || !bit(gn->etiq, t) || dir_de(gn->c, t) != d) return 0;   /* SOMA_778: la etiqueta vale lo que pone */
    nombre_etiq(gn->c, gn->nom, t);
    return gn->nom;
}
enum { COB_CODIGO, COB_TABLA, COB_GRAF, COB_DATOS, COB_N };
static void pct(struct tx *t, uint32_t a, uint32_t b)
{
    uint32_t p = b ? (uint32_t)((uint64_t)a * 1000 / b) : 0;
    tx_c(t, ' '); if (p < 1000) tx_c(t, ' '); if (p < 100) tx_c(t, ' ');
    tx_num(t, p / 10); tx_c(t, ','); tx_num(t, p % 10); tx_c(t, '%');
}
static int cobertura(struct cap *c, struct mfs *m, const uint32_t *cob)
{
    struct tx t; dzero(&t, sizeof t);
    uint32_t tot[COB_N] = { 0 }, ej = 0;
    for (uint32_t u = 0; u < c->nu; u++) for (int k = 0; k < COB_N; k++) tot[k] += cob[u * COB_N + k];
    for (uint32_t i = c->ini; i < c->ini + c->pt; i++) if (bit(c->ejec, i)) ej++;
    tx_pon(&t, "# cobertura.txt: cu\303\241nto del programa (el PRG) ha entendido el Deconstructor de SOMA\n\n");
    tx_pon(&t, "c\303\263mo se jug\303\263:\n");
    tx_pon(&t, "  30 segundos con pulsaciones de mando a ratos (1.800 cuadros)\n");
    tx_pon(&t, "  y despu\303\251s, explorando por ramas: "); tx_num(&t, c->cuadros_expl); tx_pon(&t, " cuadros en "); tx_num(&t, c->tramos);
    tx_pon(&t, " tramos de 4 s; "); tx_num(&t, c->tramos_nuevos); tx_pon(&t, " dieron c\303\263digo nuevo y de ellos salieron "); tx_num(&t, c->ramas);
    tx_pon(&t, " ramas (partidas guardadas)\n");
    tx_pon(&t, "  instrucciones ejecutadas: "); tx_num(&t, c->nejec); tx_pon(&t, " ("); tx_num(&t, c->ejec_base); tx_pon(&t, " en los 30 segundos y ");
    tx_num(&t, c->nejec - c->ejec_base); tx_pon(&t, " m\303\241s explorando)\n\n");
    tx_pon(&t, "lo que se sigui\303\263 sin ejecutarlo:\n");
    tx_pon(&t, "  instrucciones encontradas siguiendo el c\303\263digo: "); tx_num(&t, c->estaticos); tx_c(&t, '\n');
    tx_pon(&t, "  vectores ($FFFA: NMI, arranque, IRQ) que llevan a c\303\263digo no ejecutado: "); tx_num(&t, c->vectores); tx_c(&t, '\n');
    tx_pon(&t, "  tablas de saltos (rts, jmp (zp), despachadores): "); tx_num(&t, c->tablas); tx_pon(&t, "; detr\303\241s de un despachador: "); tx_num(&t, c->despachos);
    tx_pon(&t, "; "); tx_num(&t, c->entradas); tx_pon(&t, " entradas en total\n\n");
    tx_pon(&t, "en todo el PRG ("); tx_num(&t, c->pt); tx_pon(&t, " bytes):\n");
    static const char *const NOM[COB_N] = { "c\303\263digo (instrucciones)", "tablas de saltos", "gr\303\241ficos (PNG editables)", "datos sin saber qu\303\251 son" };
    for (int k = 0; k < COB_N; k++) { tx_pon(&t, "  "); pct(&t, tot[k], c->pt); tx_c(&t, ' '); tx_pon(&t, NOM[k]); tx_pon(&t, " ("); tx_num(&t, tot[k]); tx_pon(&t, " bytes)\n"); }
    tx_pon(&t, "  "); pct(&t, ej, c->pt); tx_pon(&t, " se ejecut\303\263 al jugar\n");
    if (c->ct) { tx_pon(&t, "  y el CHR ("); tx_num(&t, c->ct); tx_pon(&t, " bytes): todo gr\303\241ficos (tiles/chr_*.png)\n"); }
    if (c->parece_zonas) { tx_pon(&t, "  de los gr\303\241ficos, "); tx_num(&t, c->parece_tejas); tx_pon(&t, " tiles en "); tx_num(&t, c->parece_zonas);
                           tx_pon(&t, " zonas no se vieron al jugar pero lo parecen (tiles/parece_*.png)\n"); }
    uint32_t vacio = 0; for (uint32_t i = c->ini; i < c->ini + c->pt; ) { uint8_t v = c->rom[i]; uint32_t j = i; while (j < c->ini + c->pt && c->rom[j] == v) j++; if (j - i >= 64 && (v == 0xFF || v == 0x00)) vacio += j - i; i = j; }
    tx_pon(&t, "  de los datos, "); tx_num(&t, vacio); tx_pon(&t, " bytes son relleno ($FF o $00 seguidos): sitio libre del cartucho\n\n");
    tx_pon(&t, "trozo a trozo de 8 KB (c\303\263digo, tablas, gr\303\241ficos, datos, ejecutado; d\303\263nde se ve):\n");
    for (uint32_t u = 0; u < c->nu; u++) {
        uint32_t ini = c->ini + u * UNIDAD, eb = 0;
        for (uint32_t i = ini; i < ini + UNIDAD; i++) if (bit(c->ejec, i)) eb++;
        tx_pon(&t, "  prg_"); tx_hex(&t, u, cifras(c)); tx_c(&t, ':');
        for (int k = 0; k < COB_N; k++) pct(&t, cob[u * COB_N + k], UNIDAD);
        tx_pon(&t, "   ej."); pct(&t, eb, UNIDAD); tx_pon(&t, "   $"); tx_hex(&t, base_de(c, u), 4); tx_c(&t, '\n');
    }
    tx_pon(&t, "\nLo que queda como datos puede ser c\303\263digo al que no se lleg\303\263 (niveles posteriores, otros bancos), gr\303\241ficos\n");
    tx_pon(&t, "comprimidos, textos, mapas o la m\303\272sica. Se monta igual y se puede editar a mano.\n");
    return mfs_texto(m, "cobertura.txt", &t) ? -1 : 0;
}
static void dato_linea(struct tx *t, const uint8_t *p, uint32_t n) { tx_pon(t, "    db "); for (uint32_t i = 0; i < n; i++) { if (i) tx_pon(t, ", "); tx_c(t, '$'); tx_hex(t, p[i], 2); } tx_c(t, '\n'); }
static const struct tabla *tabla_en(const struct cap *c, uint32_t o) { for (uint32_t i = 0; i < c->ntab; i++) if (c->tab[i].off == o && c->tab[i].n) return &c->tab[i]; return 0; }
static int hace_codigo(struct cap *c, struct region *rg, uint32_t nr, struct mfs *m, int intento, struct deco_res *r, struct tx *mapa)
{
    uint32_t nb = c->n / 8 + 1;
    uint8_t *codigo = (uint8_t *)deco_alloc(nb * 2), *etiq = (uint8_t *)deco_alloc(nb);
    uint32_t *cob = (uint32_t *)deco_alloc(c->nu * COB_N * 4);
    if (!codigo || !etiq || !cob) { if (codigo) deco_free(codigo); if (etiq) deco_free(etiq); if (cob) deco_free(cob); return DECO_E_MEMORIA; }
    dzero(codigo, nb * 2); dzero(etiq, nb); dzero(cob, c->nu * COB_N * 4);
    if (intento < 2) marca_codigo(c, rg, nr, codigo, etiq);
    else { c->ntab = 0; if (c->tabmap) dzero(c->tabmap, nb); }
    for (uint32_t i = 0; i < c->ntab; i++) for (uint32_t k = 0; k < nr; k++) {
        uint32_t f = c->tab[i].off + c->tab[i].n * (c->tab[i].tipo == TB_W ? 2u : 1u);
        if (c->tab[i].off < rg[k].off + rg[k].len && rg[k].off < f) { c->tab[i].n = 0; break; }
    }
    for (uint32_t i = 0; i < c->ntab; i++) if (!c->tab[i].n) for (uint32_t j = 0; j < c->ntab; j++) if (c->tab[j].off == c->tab[i].par && c->tab[i].tipo != TB_W) c->tab[j].n = 0;   /* una mitad sin la otra, no */
    /* las etiquetas, solo en inicios de instruccion y de tabla */
    uint8_t *tini = (uint8_t *)deco_alloc(nb); if (!tini) { deco_free(codigo); deco_free(etiq); deco_free(cob); return DECO_E_MEMORIA; }
    dzero(tini, nb);
    for (uint32_t i = 0; i < c->ntab; i++) if (c->tab[i].n) pon_bit(tini, c->tab[i].off);
    for (uint32_t o = 0; o < c->n; o++) if (bit(etiq, o) && !bit(codigo, o) && !bit(tini, o)) quita_bit(etiq, o);
    for (uint32_t i = 0; i < nr; i++) for (uint32_t k = 0; k < rg[i].len; k++) quita_bit(etiq, rg[i].off + k);
    struct gen gn; dzero(&gn, sizeof gn); gn.c = c; gn.etiq = etiq; gn.intento = intento;
    /* la cabecera (y el trainer) */
    { struct tx t; dzero(&t, sizeof t);
      tx_pon(&t, "; codigo/cabecera.asm: la cabecera iNES (16 bytes"); tx_pon(&t, c->ini > 16 ? ", y el trainer de 512)" : ")"); tx_pon(&t, ". Ver juego.txt.\n\n    rom $000000\n");
      for (uint32_t o = 0; o < c->ini; o += 16) dato_linea(&t, c->rom + o, c->ini - o < 16 ? c->ini - o : 16);
      if (mfs_texto(m, "codigo/cabecera.asm", &t)) { deco_free(codigo); deco_free(etiq); deco_free(cob); deco_free(tini); return DECO_E_MEMORIA; }
      tx_pon(mapa, "archivo codigo/cabecera.asm\n"); r->codigo_archivos++; }
    uint32_t ir = 0;
    for (uint32_t u = 0; u < c->nu; u++) {
        uint32_t ini = c->ini + u * UNIDAD, fin = ini + UNIDAD;
        struct tx t; dzero(&t, sizeof t);
        tx_pon(&t, "; codigo/prg_"); tx_hex(&t, u, cifras(c)); tx_pon(&t, ".asm: el trozo "); tx_num(&t, u); tx_pon(&t, " del programa (8 KB, en el archivo $"); tx_hex(&t, ini, 6);
        tx_pon(&t, "-$"); tx_hex(&t, fin - 1, 6); tx_pon(&t, "), que se ve en $"); tx_hex(&t, base_de(c, u), 4); tx_pon(&t, "-$"); tx_hex(&t, base_de(c, u) + 0x1FFF, 4); tx_pon(&t, " (6502).\n");
        tx_pon(&t, "; Hecho por el Deconstructor de SOMA. Lo que se ejecut\303\263 al jugar (y lo que se sigue de ah\303\255) va como instrucciones;\n");
        tx_pon(&t, "; lo dem\303\241s, como datos (db). Las etiquetas (L03_8A2F) son destinos: trozo 3, direcci\303\263n $8A2F. Las tablas de saltos van\n");
        tx_pon(&t, "; como dw L_ (o db <L_ y db >L_ si van partidas; con -1 las del truco de rts). Las cifras dicen el tama\303\261o: lda $10 es\n");
        tx_pon(&t, "; p\303\241gina cero y lda $0010 absoluto. Se puede editar: \302\253Reconstruir\302\273 lo vuelve a montar.\n\n");
        tx_pon(&t, "    rom $"); tx_hex(&t, ini, 6); tx_pon(&t, "\n    org $"); tx_hex(&t, base_de(c, u), 4); tx_pon(&t, "\n\n");
        uint8_t pend[16]; uint32_t np = 0;
        while (ir < nr && rg[ir].off + rg[ir].len <= ini) ir++;
        for (uint32_t o = ini; o < fin; ) {
            int en_rg = ir < nr && rg[ir].off == o;
            uint32_t sig = ir < nr && rg[ir].off < fin ? rg[ir].off : fin;
            const struct tabla *tb = !en_rg && bit(tini, o) ? tabla_en(c, o) : 0;
            uint32_t tlen = tb ? tb->n * (tb->tipo == TB_W ? 2u : 1u) : 0;
            if (tb && o + tlen > sig) tb = 0;
            int l = 0; uint16_t d = 0; int fl = 0;
            if (!en_rg && !tb && bit(codigo, o)) { l = instr_ok(c, o, &d, &fl); if (o + (uint32_t)l > sig) l = 0; for (int x = 1; x < l; x++) if (bit(tini, o + (uint32_t)x)) l = 0; }
            int lab = !intento && !en_rg && (l || tb) && bit(etiq, o);
            if ((en_rg || tb || l || np == 16) && np) { dato_linea(&t, pend, np); r->datos += np; cob[u * COB_N + COB_DATOS] += np; np = 0; }
            if (lab) { char e[24]; nombre_etiq(c, e, o); tx_pon(&t, e); tx_pon(&t, ":\n"); }
            if (en_rg) {
                struct region *q = &rg[ir];
                if (q->archivo[6] == 'p') tx_pon(&t, "    ; parecen gr\303\241ficos: no se vieron al jugar\n");
                tx_pon(&t, "    incpng \""); tx_pon(&t, q->archivo); tx_pon(&t, "\", nes, "); tx_num(&t, q->ntejas); tx_c(&t, '\n');
                cob[u * COB_N + COB_GRAF] += q->len;
                o += q->len; ir++; continue;
            }
            if (tb) {
                tx_pon(&t, "    ; tabla de saltos ("); tx_num(&t, tb->n); tx_pon(&t, tb->tipo == TB_W ? " direcciones" : tb->tipo == TB_LO ? " bytes bajos" : " bytes altos");
                tx_pon(&t, tb->menos1 ? ", menos 1: el truco de rts)\n" : ")\n");
                for (uint32_t k = 0; k < tb->n; k++) {
                    uint32_t lo = tb->tipo == TB_HI ? tb->par : tb->off, hi = tb->tipo == TB_W ? NADA : tb->tipo == TB_HI ? tb->off : tb->par;
                    uint16_t dd = entrada(c, lo, hi, k, tb->menos1);
                    uint32_t tt = off_de(c, tb->u, dd);
                    int con = !intento && tt != NADA && tt < c->n && bit(etiq, tt) && dir_de(c, tt) == dd;   /* SOMA_778 */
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
                char ins[64]; gn.o = o; m65_dis(c->rom + o, fin - o, dir_de(c, o), ins, sizeof ins, etiqueta, &gn, 0, 0);
                tx_pon(&t, "    "); tx_pon(&t, ins); tx_c(&t, '\n');
                cob[u * COB_N + COB_CODIGO] += (uint32_t)l;
                r->instrucciones++; o += (uint32_t)l; continue;
            }
            if (o == ini + 0x1FFA && c->org[u] == 3) {
                if (np) { dato_linea(&t, pend, np); r->datos += np; cob[u * COB_N + COB_DATOS] += np; np = 0; }
                tx_pon(&t, "    ; los vectores: NMI, arranque (RESET) e IRQ\n");
            }
            pend[np++] = c->rom[o]; o++;
        }
        if (np) { dato_linea(&t, pend, np); r->datos += np; cob[u * COB_N + COB_DATOS] += np; }
        char ruta[40]; struct tx rn; dzero(&rn, sizeof rn); tx_pon(&rn, "codigo/prg_"); tx_hex(&rn, u, cifras(c)); tx_pon(&rn, ".asm"); dcp(ruta, rn.d ? rn.d : "", sizeof ruta); tx_libera(&rn);
        if (mfs_texto(m, ruta, &t)) { deco_free(codigo); deco_free(etiq); deco_free(cob); deco_free(tini); return DECO_E_MEMORIA; }
        tx_pon(mapa, "archivo "); tx_pon(mapa, ruta); tx_c(mapa, '\n');
        r->codigo_archivos++;
    }
    /* el CHR (todo graficos) y lo que sobre al final del archivo */
    if (c->ct || c->ini + c->pt + c->ct < c->n) {
        struct tx t; dzero(&t, sizeof t);
        tx_pon(&t, "; codigo/chr.asm: los gr\303\241ficos del cartucho (el CHR, que ve la PPU), un PNG por banco de 8 KB.\n\n");
        tx_pon(&t, "    rom $"); tx_hex(&t, c->ini + c->pt, 6); tx_pon(&t, "\n");
        for (uint32_t i = 0; i < nr; i++) if (rg[i].off >= c->ini + c->pt) { tx_pon(&t, "    incpng \""); tx_pon(&t, rg[i].archivo); tx_pon(&t, "\", nes, "); tx_num(&t, rg[i].ntejas); tx_c(&t, '\n'); }
        uint32_t resto = c->ini + c->pt + c->ct;
        if (resto < c->n) { tx_pon(&t, "\n    ; lo que va detr\303\241s, en el archivo\n"); for (uint32_t o = resto; o < c->n; o += 16) { dato_linea(&t, c->rom + o, c->n - o < 16 ? c->n - o : 16); r->datos += c->n - o < 16 ? c->n - o : 16; } }
        if (mfs_texto(m, "codigo/chr.asm", &t)) { deco_free(codigo); deco_free(etiq); deco_free(cob); deco_free(tini); return DECO_E_MEMORIA; }
        tx_pon(mapa, "archivo codigo/chr.asm\n"); r->codigo_archivos++;
    }
    int x = cobertura(c, m, cob);
    deco_free(codigo); deco_free(etiq); deco_free(cob); deco_free(tini);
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
static int hace_vgm(struct cap *c, struct mfs *m, const char *ruta, uint32_t s0, uint32_t s1)
{
    struct tx t; dzero(&t, sizeof t);
    for (int i = 0; i < 0x100; i++) tx_c(&t, 0);
    int16_t estado[0x18]; for (int i = 0; i < 0x18; i++) estado[i] = -1;
    uint32_t e = 0;
    for (; e < c->nev && c->ev[e].t < s0; e++) if (c->ev[e].r < 0x18) estado[c->ev[e].r] = c->ev[e].v;
    if (estado[0x15] >= 0) { tx_c(&t, (char)0xB4); tx_c(&t, 0x15); tx_c(&t, (char)estado[0x15]); }
    for (int r = 0; r < 0x18; r++) if (estado[r] >= 0 && r != 0x15 && r != 0x14 && r != 0x16) { tx_c(&t, (char)0xB4); tx_c(&t, (char)r); tx_c(&t, (char)estado[r]); }
    uint32_t ahora = s0;
    for (; e < c->nev && c->ev[e].t < s1; e++) {
        if (c->ev[e].t > ahora) { vgm_espera(&t, c->ev[e].t - ahora); ahora = c->ev[e].t; }
        tx_c(&t, (char)0xB4); tx_c(&t, (char)c->ev[e].r); tx_c(&t, (char)c->ev[e].v);
    }
    if (s1 > ahora) vgm_espera(&t, s1 - ahora);
    tx_c(&t, (char)0x66);
    if (t.err || !t.d) { tx_libera(&t); return -1; }
    uint8_t *h = (uint8_t *)t.d;
    h[0] = 'V'; h[1] = 'g'; h[2] = 'm'; h[3] = ' ';
    le32(h + 0x04, t.n - 4); le32(h + 0x08, 0x161); le32(h + 0x18, s1 - s0); le32(h + 0x34, 0x100 - 0x34); le32(h + 0x84, CPU_HZ);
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
    "El Deconstructor de SOMA (NES)\n"
    "==============================\n\n"
    "Esta carpeta es un juego desmontado. Con ella se vuelve a montar la ROM: en la ficha del juego, \302\253Reconstruir\302\273\n"
    "(o en la Terminal: megadrive reconstruye <juego>). Sin tocar nada, la ROM sale id\303\251ntica a la original.\n\n"
    "juego.txt      los datos del juego (la cabecera iNES: mapeador, tama\303\261os, espejo...) y su ficha de la Juegoteca\n"
    "mapa.txt       qu\303\251 hay en cada trozo de la ROM y en qu\303\251 archivo. No lo cambies.\n"
    "codigo/        cabecera.asm (los 16 bytes iNES), prg_XX.asm (el programa del 6502, un archivo por trozo de 8 KB, con\n"
    "               la direcci\303\263n en que se ejecuta) y chr.asm (los gr\303\241ficos del cartucho). Lo que se ejecut\303\263 al jugar va\n"
    "               como instrucciones; lo dem\303\241s, como datos (db). Se puede editar. Las cifras dicen el tama\303\261o:\n"
    "               lda $10 es p\303\241gina cero y lda $0010 absoluto. Directivas: rom, org, db, dw, ds, incpng, incbin;\n"
    "               en db, <x es el byte bajo y >x el alto.\n"
    "tiles/         chr_XX.png: los gr\303\241ficos del CHR, 512 tiles por banco, en cuatro grises (cada gris es un color del\n"
    "               tile). rom_XXXXXX.png: tiles que se vieron y est\303\241n en el programa (cartuchos con CHR en RAM).\n"
    "               parece_XXXXXX.png: datos del programa que no se vieron pero tienen forma de tiles. no_en_rom.png: tiles\n"
    "               que se vieron pero no est\303\241n tal cual (comprimidos): no se pueden editar aqu\303\255.\n"
    "sprites/       los sprites como se vieron, con sus colores (el rosa es transparente).\n"
    "fondos/        la pantalla de fondo (256x240), con sus colores. Si cambias un sprite o un fondo, el cambio va a sus\n"
    "               tiles (vistas.txt dice de cu\303\241les).\n"
    "paletas/       paletas.png (las que se vieron: 32 colores de la NES cada una) y vistas.txt (sus n\303\272meros, de $00 a $3F).\n"
    "musica/        lo que son\303\263, por escenas: VGM (lo que se mand\303\263 a la APU de la NES) y WAV.\n"
    "cobertura.txt  cu\303\241nto del programa es c\303\263digo, tablas de saltos, gr\303\241ficos o datos, trozo a trozo, y c\303\263mo se explor\303\263.\n"
    "vista_previa.png  un vistazo.\n\n"
    "Solo con juegos que tengas derecho a desmontar: los libres, o los tuyos.\n";
static void cab_nes(struct tx *t, const struct cap *c)
{
    const uint8_t *h = c->rom;
    static const char *const ESP[5] = { "horizontal", "vertical", "una pantalla", "una pantalla", "cuatro pantallas" };
    int esp = (h[6] & 8) ? 4 : (h[6] & 1);
    tx_pon(t, "formato: "); tx_pon(t, (h[7] & 0x0C) == 0x08 ? "NES 2.0" : "iNES"); tx_c(t, '\n');
    tx_pon(t, "mapeador: "); tx_num(t, c->mapper); tx_c(t, '\n');
    tx_pon(t, "prg: "); tx_num(t, c->pt / 1024); tx_pon(t, " KB\nchr: ");
    if (c->ct) { tx_num(t, c->ct / 1024); tx_pon(t, " KB (ROM)\n"); } else tx_pon(t, "en RAM (los tiles los pone el programa)\n");
    tx_pon(t, "espejo: "); tx_pon(t, ESP[esp]); tx_c(t, '\n');
    tx_pon(t, "bateria: "); tx_pon(t, h[6] & 2 ? "s\303\255" : "no"); tx_c(t, '\n');
    tx_pon(t, "trainer: "); tx_pon(t, h[6] & 4 ? "s\303\255 (512 bytes)" : "no"); tx_c(t, '\n');
}
static void escala(uint32_t *d, uint32_t dw, uint32_t dx, uint32_t dy, uint32_t w, uint32_t h, const uint32_t *s, uint32_t sw, uint32_t sh)
{
    for (uint32_t y = 0; y < h; y++) for (uint32_t x = 0; x < w; x++) { uint32_t v = s[(y * sh / h) * sw + x * sw / w]; if (v != TRANSP) d[(dy + y) * dw + dx + x] = v; }
}
static void libera_cap(struct cap *c)
{
    if (c->ne) deco_free(c->ne);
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
    for (uint32_t i = 0; i < c->nspr; i++) { deco_free(c->spr[i].px); deco_free(c->spr[i].c); }
    for (uint32_t i = 0; i < c->nfon; i++) { deco_free(c->fon[i].px); deco_free(c->fon[i].c); }
}
static void dos(struct tx *t, uint32_t v) { if (v < 100) tx_c(t, '0'); if (v < 10) tx_c(t, '0'); tx_num(t, v); }
void deco_nes_suelta(void *cap) { struct cap *c = (struct cap *)cap; if (c) { libera_cap(c); deco_free(c); } }

int deco_nes_deshace(const uint8_t *rom, uint32_t n, const char *nombre, const char *ficha, const struct deco_es *es,
                     struct mfs *m, struct deco_res *r, char *err, uint32_t cap_err, int intento, void **captura)
{
    int mapper = 0; uint32_t pt = 0, ct = 0;
    if (!nes_cabecera(rom, n, &mapper, &pt, &ct) || !pt || n > NES_ROM_MAX + 0x100000u) { derr(err, cap_err, "Esta ROM no es de NES (le falta la cabecera iNES).", "", ""); return DECO_E_ROM; }
    uint32_t ini = 16 + ((rom[6] & 4) ? 512u : 0u);
    if (ini + pt > n || pt % UNIDAD) { derr(err, cap_err, "Esta ROM de NES est\303\241 cortada (el programa no cabe en el archivo).", "", ""); return DECO_E_ROM; }
    if (ini + pt + ct > n) ct = (n - ini - pt) / 8192u * 8192u;
    if (pt / UNIDAD > 1024) { derr(err, cap_err, "Esta ROM de NES es demasiado grande.", "", ""); return DECO_E_ROM; }
    struct cap *c = (struct cap *)*captura;
    if (c) { for (uint32_t i = 0; i < c->ntv; i++) if (c->tv[i].off >= 0 && c->tv[i].off < (int32_t)(c->ini + c->pt)) c->tv[i].off = -1; }   /* los del PRG se vuelven a buscar */
    else {
        c = (struct cap *)deco_alloc((uint32_t)sizeof *c);
        if (!c) return DECO_E_MEMORIA;
        dzero(c, sizeof *c);
        c->rom = rom; c->n = n; c->ini = ini; c->pt = pt; c->ct = ct; c->nu = pt / UNIDAD; c->mapper = mapper;
        c->ne = (struct nes *)deco_alloc((uint32_t)sizeof(struct nes));
        c->ejec = (uint8_t *)deco_alloc(n / 8 + 1); c->ini_b = (uint8_t *)deco_alloc(n / 8 + 1);
        c->vent = (uint32_t (*)[4])deco_alloc(c->nu * 16); c->vb = c->nu / 8 + 1; c->visto = (uint8_t *)deco_alloc(4 * c->vb);
        c->dmap_cap = 16384; c->dmap = (uint32_t *)deco_alloc(c->dmap_cap * 8);
        c->tv = (struct tv *)deco_alloc(TV_MAX * (uint32_t)sizeof(struct tv)); c->tvh_cap = TV_MAX * 2; c->tvh = (uint32_t *)deco_alloc(c->tvh_cap * 4);
        c->fon_ult = (uint32_t *)deco_alloc(960 * 4); c->ev = (struct ev *)deco_alloc(EV_MAX * (uint32_t)sizeof(struct ev));
        if (!c->ne || !c->ejec || !c->ini_b || !c->vent || !c->visto || !c->dmap || !c->tv || !c->tvh || !c->fon_ult || !c->ev) { libera_cap(c); deco_free(c); return DECO_E_MEMORIA; }
        dzero(c->ne, sizeof(struct nes)); dzero(c->ejec, n / 8 + 1); dzero(c->ini_b, n / 8 + 1); dzero(c->vent, c->nu * 16);
        dzero(c->visto, 4 * c->vb); dzero(c->dmap, c->dmap_cap * 8); dzero(c->tvh, c->tvh_cap * 4);
        for (int i = 0; i < 960; i++) c->fon_ult[i] = 0xFFFFFFFFu;
        int x = juega(c, es);
        if (x) { if (x == DECO_E_ROM) derr(err, cap_err, "La NES no arranca con esta ROM (o su mapeador no est\303\241 en SOMA).", "", ""); libera_cap(c); deco_free(c); return x; }
        pon_orgs(c);
        *captura = c;
    }
    if (es->fase) es->fase(es->ctx, DECO_F_GRAFICOS, 0);
    for (uint32_t i = 0; i < n; i++) if (bit(c->ejec, i)) r->ejecutado++;
    struct region *rg = (struct region *)deco_alloc(4096 * (uint32_t)sizeof *rg);
    if (!rg) return DECO_E_MEMORIA;
    uint32_t nr = intento >= 2 ? 0 : busca_regiones(c, rg, 4096);
    if (intento >= 2) { for (uint32_t b = 0; b * 8192u < c->ct && nr < 4096; b++) { struct region *q = &rg[nr++]; q->off = c->ini + c->pt + b * 8192u; q->len = 8192; q->tipo = RG_GRAF; q->ntejas = 512;
                          struct tx t; dzero(&t, sizeof t); tx_pon(&t, "tiles/chr_"); tx_hex(&t, b, 2); tx_pon(&t, ".png"); dcp(q->archivo, t.d ? t.d : "", sizeof q->archivo); tx_libera(&t); } }
    c->parece_zonas = c->parece_tejas = 0;
    if (intento < 2) nr = parecen_graficos(c, rg, nr, 4096);
    r->rom_tam = n; r->tiles_vistos = c->ntv; r->sprites = c->nspr; r->fondos = c->nfon; r->paletas = c->npal;
    int fallo = 0;
    for (uint32_t i = 0; i < nr && !fallo; i++) {
        struct region *q = &rg[i];
        uint32_t w, h; uint32_t *px = hoja_hace(TEJA_NES, rom + q->off, q->ntejas, GRIS, &w, &h);
        if (!px || mfs_png(m, q->archivo, px, w, h)) fallo = 1;
        if (px) deco_free(px);
        r->graficos++; r->tiles_rom += q->ntejas;
    }
    {   uint32_t nf = 0; for (uint32_t i = 0; i < c->ntv; i++) if (c->tv[i].off < 0) nf++;
        r->tiles_fuera = nf;
        if (nf && !fallo) {
            uint8_t *d = (uint8_t *)deco_alloc(nf * 16);
            if (d) { uint32_t k = 0; for (uint32_t i = 0; i < c->ntv; i++) if (c->tv[i].off < 0) dmov(d + 16 * k++, c->tv[i].b, 16);
                     uint32_t w, h; uint32_t *px = hoja_hace(TEJA_NES, d, nf, GRIS, &w, &h);
                     if (!px || mfs_png(m, "tiles/no_en_rom.png", px, w, h)) fallo = 1;
                     if (px) deco_free(px);
                     deco_free(d); }
        }
    }
    /* sprites/, fondos/ y vistas.txt */
    struct tx vis; dzero(&vis, sizeof vis);
    tx_pon(&vis, "# vistas.txt: de qu\303\251 tile de la ROM sale cada trozo de 8x8 de los sprites y los fondos. No lo cambies.\n");
    tx_pon(&vis, "# c x y desplazamiento espejos(1 horizontal, 2 vertical) firma colores\n");
    for (int tipo = 0; tipo < 2 && !fallo; tipo++) {
        uint32_t nv = tipo ? c->nfon : c->nspr;
        for (uint32_t i = 0; i < nv && !fallo; i++) {
            struct vista *v = tipo ? &c->fon[i] : &c->spr[i];
            struct tx rn; dzero(&rn, sizeof rn); tx_pon(&rn, tipo ? "fondos/fondo_" : "sprites/sprite_"); dos(&rn, i + 1); tx_pon(&rn, ".png");
            char ruta[48]; dcp(ruta, rn.d ? rn.d : "", sizeof ruta); tx_libera(&rn);
            if (mfs_png(m, ruta, v->px, v->w, v->h)) { fallo = 1; break; }
            tx_pon(&vis, "vista \""); tx_pon(&vis, ruta); tx_pon(&vis, "\" nes\n");
            for (uint32_t k = 0; k < v->nc; k++) {
                const struct celda *q = &v->c[k]; int32_t off = c->tv[q->tv].off;
                if (off < 0) continue;
                tx_pon(&vis, "c "); tx_num(&vis, q->x); tx_c(&vis, ' '); tx_num(&vis, q->y); tx_c(&vis, ' '); tx_hex(&vis, (uint32_t)off, 6); tx_c(&vis, ' '); tx_num(&vis, q->fl); tx_c(&vis, ' ');
                tx_hex(&vis, q->hash, 8);
                for (int z = 0; z < 4; z++) { tx_c(&vis, ' '); tx_hex(&vis, q->col[z] & 0xFFFFFF, 6); }
                tx_c(&vis, '\n');
            }
        }
    }
    if (!fallo && mfs_texto(m, "vistas.txt", &vis)) fallo = 1;
    if (vis.d) tx_libera(&vis);
    if (!fallo && c->npal) {
        uint32_t w = 32 * 12, h = c->npal * 12; uint32_t *px = (uint32_t *)deco_alloc(w * h * 4);
        struct tx t; dzero(&t, sizeof t);
        tx_pon(&t, "; las paletas que se vieron al jugar: 32 n\303\272meros de color de la NES ($00-$3F): fondo (16) y sprites (16)\n");
        if (px) {
            for (uint32_t p = 0; p < c->npal; p++) for (uint32_t k = 0; k < 32; k++) { uint32_t col = col_nes(c->pal[p][k]); for (uint32_t y = 0; y < 12; y++) for (uint32_t x = 0; x < 12; x++) px[(p * 12 + y) * w + k * 12 + x] = col; }
            if (mfs_png(m, "paletas/paletas.png", px, w, h)) fallo = 1;
            deco_free(px);
        }
        for (uint32_t p = 0; p < c->npal; p++) { for (int k = 0; k < 32; k++) { if (k) tx_c(&t, k == 16 ? '|' : ' '); if (k == 16) tx_c(&t, ' '); tx_c(&t, '$'); tx_hex(&t, c->pal[p][k], 2); } tx_c(&t, '\n'); }
        if (!fallo && mfs_texto(m, "paletas/vistas.txt", &t)) fallo = 1;
        if (t.d) tx_libera(&t);
    }
    if (!fallo) { if (es->fase) es->fase(es->ctx, DECO_F_SONIDO, 0); r->musicas = musica(c, m); }
    struct tx mapa; dzero(&mapa, sizeof mapa);
    if (!fallo) {
        if (es->fase) es->fase(es->ctx, DECO_F_CODIGO, 0);
        tx_pon(&mapa, "# mapa.txt: lo que lee el Deconstructor de SOMA para volver a montar la ROM. No lo cambies.\n");
        tx_pon(&mapa, "formato: 1\nconsola: nes\nrom: "); tx_num(&mapa, n); tx_pon(&mapa, "\ncpu: 6502\nsumas: no   (la NES no las lleva)\n");
        struct tx cod; dzero(&cod, sizeof cod);
        if (hace_codigo(c, rg, nr, m, intento, r, &cod)) fallo = 1;
        tx_pon(&mapa, "resumen:");
        uint32_t v[] = { r->codigo_archivos, r->instrucciones, r->datos, r->graficos, r->tiles_rom, r->tiles_vistos, r->tiles_fuera, r->sprites, r->fondos, r->paletas, r->musicas, r->ondas, r->ejecutado, n };
        for (uint32_t i = 0; i < sizeof v / sizeof v[0]; i++) { tx_c(&mapa, ' '); tx_num(&mapa, v[i]); }
        tx_pon(&mapa, "\n# codigo, en este orden\n");
        tx_pon(&mapa, cod.d ? cod.d : ""); tx_libera(&cod);
        tx_pon(&mapa, "# los trozos de la ROM que no son codigo ni datos: desde hasta tipo archivo\n");
        for (uint32_t i = 0; i < nr; i++) { tx_pon(&mapa, "trozo "); tx_hex(&mapa, rg[i].off, 6); tx_c(&mapa, ' '); tx_hex(&mapa, rg[i].off + rg[i].len, 6); tx_pon(&mapa, " graficos "); tx_pon(&mapa, rg[i].archivo); tx_c(&mapa, '\n'); }
        if (mfs_texto(m, "mapa.txt", &mapa)) fallo = 1;
    }
    if (mapa.d) tx_libera(&mapa);
    if (!fallo) {
        struct tx t; dzero(&t, sizeof t);
        tx_pon(&t, "# juego.txt: hecho por el Deconstructor de SOMA (formato 1)\n");
        tx_pon(&t, "titulo: "); tx_pon(&t, nombre); tx_pon(&t, "\nconsola: NES\n");
        tx_pon(&t, "tama\303\261o: "); tx_num(&t, n); tx_pon(&t, " bytes\ncrc32: "); tx_hex(&t, deco_crc32(rom, n), 8); tx_pon(&t, "\nsha256: "); tx_sha(&t, rom, n); tx_c(&t, '\n');
        cab_nes(&t, c);
        tx_pon(&t, "\n# c\303\263mo se hizo\njugado: "); tx_num(&t, CUADROS); tx_pon(&t, " cuadros (30 segundos) con pulsaciones de mando a ratos, y ");
        tx_num(&t, c->cuadros_expl); tx_pon(&t, " explorando por ramas ("); tx_num(&t, c->ramas); tx_pon(&t, " partidas guardadas); ver cobertura.txt\n");
        tx_pon(&t, "ejecutado: "); tx_num(&t, r->ejecutado); tx_pon(&t, " bytes del programa\ninstrucciones: "); tx_num(&t, r->instrucciones); tx_pon(&t, "\ndatos: "); tx_num(&t, r->datos); tx_pon(&t, " bytes\n");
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
                           escala(px, W, 4, 4, 172, 161, c->fon[mj].px, 256, 240); }
            uint32_t x = 184, y = 4, alto = 0;
            for (uint32_t i = 0; i < c->nspr; i++) {
                uint32_t w = c->spr[i].w * 2u, h = c->spr[i].h * 2u;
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
