/* SOMA_784_DECO_MSX: los cartuchos del MSX en el Deconstructor (ver deco.h), con lo de las demas consolas desde el principio. El
 * video es el TMS9918A de la SG-1000 (parche 783: los patrones de un bit, los sprites, el fondo y sus vistas salen igual), el Z80
 * el de siempre y el sonido un AY-3-8910 (y el SCC de Konami en algunos). Lo propio del MSX:
 *  1. Se juega con la BIOS libre C-BIOS que trae SOMA (deco_pide_bios), 30 segundos con la palanca y el teclado (espacio y
 *     cursores) a ratos, y luego por ramas. msx.c avisa de cada instruccion del Z80 (solo cuentan las del cartucho: la BIOS y la RAM
 *     no son del juego) y de lo que se manda al AY (para el VGM).
 *  2. Los cartuchos sin mapeador (8 a 64 KB) van en su sitio, en trozos de 16 KB; los MegaROM (Konami, Konami con SCC, ASCII 8 KB)
 *     en bancos de 8 KB, y los ASCII 16 KB en bancos de 16 KB, cada uno en la ventana de 4000-BFFF en que se ejecuto.
 *  3. El codigo se sigue desde lo ejecutado, la cabecera "AB" (INIT, STATEMENT, DEVICE y TEXT) y las tablas de saltos y los
 *     despachadores, como en la Master System. Las llamadas a la BIOS (0000-3FFF) se quedan como numeros.
 *  4. La musica en VGM (el AY) y WAV (todo, con el SCC); cobertura.txt, banco a banco. */
#include "deco.h"
#include "deco_int.h"
#include "msx.h"

#define CUADROS   1800
#define CADA      6
#define TV_MAX    8192
#define SPR_MAX   120
#define FON_MAX   16
#define EV_MAX    (1u << 20)
#define MATCH_MAX (1u << 20)
#define EXPLORA_CUADROS 10800
#define TRAMO     240
#define RAMAS     12
#define QUIETOS   12
#define TABLA_MAX 128
#define VENT      8                                                   /* ventanas de 8 KB en los 64 KB del Z80 */
#define NADA      0xFFFFFFFFu
#define TRANSP    0xFFFF00FFu
#define CPU_HZ    3579545u
#define AY_HZ     1789772u
#define TB        8                                                   /* bytes de un patron */

struct tv { uint8_t b[TB]; uint32_t h; int32_t off; };
struct celda { uint16_t x, y; uint32_t tv; uint8_t fl; uint32_t col[2]; uint32_t hash; };
struct vista { uint32_t *px; uint16_t w, h; struct celda *c; uint32_t nc; uint32_t firma; };
struct ev { uint32_t t; uint8_t puerto, v; };
struct cap {
    struct msx *s; const uint8_t *rom; uint32_t n;
    uint32_t ini, nu, U, cab;                                        /* U: el tamano de los bancos (8 o 16 KB); cab: la cabecera AB */
    int mapeador; uint32_t base;
    uint8_t *ejec, *ini_b;
    uint32_t (*vent)[VENT]; uint8_t *visto; uint32_t vb;
    uint32_t *dmap, dmap_cap, ndmap;
    struct tv *tv; uint32_t ntv; uint32_t *tvh, tvh_cap;
    struct vista spr[SPR_MAX]; uint32_t nspr;
    struct vista fon[FON_MAX]; uint32_t nfon; uint32_t *fon_ult;
    struct ev *ev; uint32_t nev;
    int16_t *wav; uint32_t nwav, capwav;
    int sin_mem, modo2, texto;
    uint32_t nejec, ejec_base, cuadros_expl, tramos, tramos_nuevos, ramas, prev;
    uint32_t estaticos, vectores, tablas, entradas, despachos, parece_zonas, parece_tejas;
    uint8_t *tabw;                                                   /* las palabras de las tablas de saltos */
    int fijo[VENT], org[512];                                       /* org: la ventana (en unidades de U) */
};
static int bit(const uint8_t *m, uint32_t i) { return m[i >> 3] >> (i & 7) & 1; }
static void pon_bit(uint8_t *m, uint32_t i) { m[i >> 3] |= (uint8_t)(1u << (i & 7)); }
static void quita_bit(uint8_t *m, uint32_t i) { m[i >> 3] &= (uint8_t)~(1u << (i & 7)); }
static int trivial(const uint8_t *b, uint32_t n) { for (uint32_t i = 1; i < n; i++) if (b[i] != b[0]) return 0; return 1; }
static const uint32_t G2[2] = { 0xFFFFFFFFu, 0xFF000000u };          /* los patrones en los PNG de tiles/: blanco el 0, negro el 1 */

/* ---------------------------------------------------------------- donde esta cada cosa */
static uint32_t banco_de(const struct cap *c, uint32_t o) { return (o - c->ini) / c->U; }
static int en_rom(const struct cap *c, uint32_t o) { return o >= c->ini && o < c->n; }
static uint32_t fin_banco(const struct cap *c, uint32_t o) { uint32_t f = c->ini + (banco_de(c, o) + 1) * c->U; return f > c->n ? c->n : f; }
static uint32_t base_de(const struct cap *c, uint32_t u) { return (uint32_t)c->org[u] * c->U; }
static uint16_t dir_de(const struct cap *c, uint32_t o) { return (uint16_t)(base_de(c, banco_de(c, o)) + ((o - c->ini) & (c->U - 1))); }
static uint32_t off_de(const struct cap *c, uint32_t u, uint16_t d)
{
    uint32_t w = d / c->U, t = NADA;
    if (w >= 0x10000u / c->U) return NADA;
    if (u < c->nu && (uint32_t)c->org[u] == w) t = c->ini + u * c->U + (d & (c->U - 1));
    else if (c->fijo[w] >= 0) t = c->ini + (uint32_t)c->fijo[w] * c->U + (d & (c->U - 1));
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
static int salto_abs(uint8_t op) { return op == 0xC3 || op == 0xCD || (op & 0xC7) == 0xC2 || (op & 0xC7) == 0xC4; }
static uint32_t destino(const struct cap *c, uint32_t o, uint16_t d)
{
    uint32_t t = salto_abs(c->rom[o]) ? dmap_busca(c, o) : NADA;     /* adonde fue al jugar, si fue a otro banco */
    return t != NADA && dir_de(c, t) == d ? t : off_de(c, banco_de(c, o), d);
}
/* ---------------------------------------------------------------- jugar */
static void traza_pc(void *ctx, uint16_t pc)
{
    struct cap *c = (struct cap *)ctx;
    uint32_t p = msx_rom_dir(c->s, pc);
    if (p == NADA) { c->prev = NADA; return; }
    uint32_t o = c->ini + p, u = p / c->U, w = pc / c->U;
    if (c->prev != NADA && c->prev + 3 <= c->n && salto_abs(c->rom[c->prev]) && (uint16_t)(c->rom[c->prev + 1] | c->rom[c->prev + 2] << 8) == pc && banco_de(c, c->prev) != banco_de(c, o))
        dmap_pon(c, c->prev, o);                                       /* una llamada (o un salto) a otro banco: adonde fue de verdad */
    c->prev = o;
    if (u < c->nu && c->vent[u][w] < 0xFFFFFFF0u) c->vent[u][w]++;
    if (!bit(c->ini_b, o)) {
        pon_bit(c->ini_b, o); c->nejec++;
        int l = z80_largo(c->rom + o, c->n - o); if (l < 1) l = 1;
        for (int k = 0; k < l && o + (uint32_t)k < c->n; k++) pon_bit(c->ejec, o + (uint32_t)k);
    }
}
static void oye(void *ctx, int puerto, uint8_t v, int64_t ciclo)
{
    struct cap *c = (struct cap *)ctx;
    if (c->nev >= EV_MAX) return;
    c->ev[c->nev].t = (uint32_t)((uint64_t)ciclo * 44100u / (CPU_HZ + CPU_HZ / 4));   /* con el ciclo del M1, mas o menos */ c->ev[c->nev].puerto = (uint8_t)puerto; c->ev[c->nev].v = v; c->nev++;
}
static uint8_t mando(uint32_t f)
{
    if (f < 150) return 0;
    uint32_t k = f - 150; uint8_t b = 0;
    if ((k < 400 && k % 60 < 5) || k % 300 < 5) b |= MSX_A;            /* el espacio (o el disparo): empezar */
    if (k > 200 && k % 37 < 4) b |= MSX_A;
    if (k > 240) { uint32_t m = (k / 30) % 8; b |= (uint8_t)(m < 4 ? MSX_DCHA : m == 4 ? MSX_IZQ : m == 5 ? MSX_ARRIBA : m == 6 ? MSX_ABAJO : 0); }
    return b;
}
static int32_t tv_pon(struct cap *c, const uint8_t *b)
{
    uint32_t h = fnv(b, TB), i = h & (c->tvh_cap - 1);
    while (c->tvh[i]) { struct tv *t = &c->tv[c->tvh[i] - 1]; int ig = 1; for (int k = 0; k < TB; k++) if (t->b[k] != b[k]) { ig = 0; break; } if (ig) return (int32_t)(c->tvh[i] - 1); i = (i + 1) & (c->tvh_cap - 1); }
    if (c->ntv >= TV_MAX) return -1;
    struct tv *t = &c->tv[c->ntv]; dmov(t->b, b, TB); t->h = h; t->off = -1;
    c->tvh[i] = ++c->ntv;
    return (int32_t)(c->ntv - 1);
}
static void dibuja(uint32_t *px, uint32_t w, uint32_t x0, uint32_t y0, const uint8_t *tb, const uint32_t *col, int transp)
{
    for (int y = 0; y < 8; y++) for (int x = 0; x < 8; x++) {
        int v = tb[y] >> (7 - x) & 1;
        if (transp && !v) continue;
        px[(y0 + (uint32_t)y) * w + x0 + (uint32_t)x] = col[v];
    }
}
static uint32_t celda_hash(const uint32_t *px, uint32_t w, uint32_t x0, uint32_t y0, const uint32_t *col)
{
    uint8_t idx[64];
    for (int y = 0; y < 8; y++) for (int x = 0; x < 8; x++) idx[y * 8 + x] = (uint8_t)color_cerca(px[(y0 + (uint32_t)y) * w + x0 + (uint32_t)x], col, 2);
    return fnv(idx, 64);
}
static uint32_t color(int i) { return 0xFF000000u | tms_color(i); }
/* lo que se ve en el VDP: los patrones (del fondo y de los sprites), los sprites juntos por cercania y el fondo de 32x24 */
static void foto(struct cap *c)
{
    const struct tms9918 *v = &c->s->vdp; const uint8_t *r = v->reg, *vr = v->vram;
    if (!(r[1] & 0x40)) return;                                        /* la pantalla apagada */
    int m1 = (r[1] & 0x10) != 0, m2 = (r[1] & 0x08) != 0, m3 = (r[0] & 0x02) != 0;
    if (m2) return;                                                    /* multicolor: no son patrones */
    if (m3) c->modo2 = 1;
    if (m1) c->texto = 1;
    int fondo = r[7] & 15;
    uint32_t nt = (uint32_t)(r[2] & 0x0F) << 10, ct = (uint32_t)r[3] << 6, pg = (uint32_t)(r[4] & 7) << 11;
    /* los patrones del fondo */
    if (m3) { uint32_t base = (uint32_t)(r[4] & 4) << 11, msk = ((uint32_t)(r[4] & 3) << 8) | 0xFF;
              for (uint32_t ch = 0; ch < 768; ch++) { const uint8_t *b = vr + ((base | ((ch & msk) << 3)) & 0x3FFF); if (!trivial(b, TB)) tv_pon(c, b); } }
    else for (uint32_t t = 0; t < 256; t++) { const uint8_t *b = vr + ((pg + t * 8) & 0x3FFF); if (!trivial(b, TB)) tv_pon(c, b); }
    if (m1) return;                                                    /* texto: sin sprites ni colores por patron */
    uint32_t sat = (uint32_t)(r[5] & 0x7F) << 7, spg = (uint32_t)(r[6] & 7) << 11;
    int grande = (r[1] & 2) != 0, lado = grande ? 16 : 8;
    /* los sprites: los que se tocan, juntos */
    if (c->nspr < SPR_MAX) {
        int n = 0, x[32], y[32], grupo[32], pat[32], col[32];
        for (; n < 32; n++) {
            const uint8_t *e = vr + ((sat + (uint32_t)n * 4) & 0x3FFF);
            if (e[0] == 208) break;
            int sy = e[0] + 1; if (sy > 0xE1) sy -= 256;
            y[n] = sy; x[n] = e[1] - (e[3] & 0x80 ? 32 : 0); pat[n] = grande ? (e[2] & 0xFC) : e[2]; col[n] = e[3] & 15; grupo[n] = n;
            if (!col[n] || sy < 0 || sy >= 192) y[n] = 999;
            for (int k = 0; k < (grande ? 4 : 1); k++) { const uint8_t *b = vr + ((spg + (uint32_t)(pat[n] + k) * 8) & 0x3FFF); if (!trivial(b, TB)) tv_pon(c, b); }
        }
        for (int i = 0; i < n; i++) for (int j = i + 1; j < n; j++) if (y[i] < 192 && y[j] < 192 && x[i] <= x[j] + lado && x[j] <= x[i] + lado && y[i] <= y[j] + lado && y[j] <= y[i] + lado) {
            int a = grupo[i], b = grupo[j]; if (a == b) continue;
            for (int k = 0; k < n; k++) if (grupo[k] == b) grupo[k] = a;
        }
        for (int gr = 0; gr < n && c->nspr < SPR_MAX; gr++) {
            int x0 = 9999, y0 = 9999, x1 = -9999, y1 = -9999, k = 0;
            for (int i = 0; i < n; i++) if (grupo[i] == gr && y[i] < 192) { k++; if (x[i] < x0) x0 = x[i]; if (y[i] < y0) y0 = y[i]; if (x[i] + lado > x1) x1 = x[i] + lado; if (y[i] + lado > y1) y1 = y[i] + lado; }
            if (!k || x1 - x0 > 64 || y1 - y0 > 64) continue;
            uint32_t w = (uint32_t)(x1 - x0), h = (uint32_t)(y1 - y0);
            uint32_t *px = (uint32_t *)deco_alloc(w * h * 4); struct celda *ce = (struct celda *)deco_alloc((uint32_t)k * 4 * (uint32_t)sizeof *ce);
            if (!px || !ce) { if (px) deco_free(px); if (ce) deco_free(ce); c->sin_mem = 1; return; }
            for (uint32_t q = 0; q < w * h; q++) px[q] = TRANSP;
            uint32_t nc = 0;
            for (int i = n - 1; i >= 0; i--) {                         /* el de numero mas bajo, encima */
                if (grupo[i] != gr || y[i] >= 192) continue;
                uint32_t cl[2] = { TRANSP, color(col[i]) };
                for (int parte = 0; parte < (grande ? 4 : 1); parte++) {   /* 16x16: arriba izquierda, abajo izquierda, arriba derecha, abajo derecha */
                    const uint8_t *tb = vr + ((spg + (uint32_t)(pat[i] + parte) * 8) & 0x3FFF);
                    uint32_t cx = (uint32_t)(x[i] - x0 + (parte >> 1) * 8), cy = (uint32_t)(y[i] - y0 + (parte & 1) * 8);
                    dibuja(px, w, cx, cy, tb, cl, 1);
                    if (!trivial(tb, TB)) { int32_t t = tv_pon(c, tb); if (t >= 0) { struct celda *q = &ce[nc++]; q->x = (uint16_t)cx; q->y = (uint16_t)cy; q->tv = (uint32_t)t; q->fl = 0; q->col[0] = cl[0]; q->col[1] = cl[1]; } }
                }
            }
            for (uint32_t q = 0; q < nc; q++) ce[q].hash = celda_hash(px, w, ce[q].x, ce[q].y, ce[q].col);
            uint32_t firma = fnv((const uint8_t *)px, w * h * 4) ^ w * 131 ^ h;
            int repe = 0; for (uint32_t q = 0; q < c->nspr; q++) if (c->spr[q].firma == firma && c->spr[q].w == w && c->spr[q].h == h) { repe = 1; break; }
            if (repe || !nc) { deco_free(px); deco_free(ce); continue; }
            struct vista *vv = &c->spr[c->nspr++]; vv->px = px; vv->w = (uint16_t)w; vv->h = (uint16_t)h; vv->c = ce; vv->nc = nc; vv->firma = firma;
        }
    }
    /* el fondo: el mapa de 32x24. Una celda se puede editar si sus 8 filas llevan los mismos dos colores, y distintos */
    { uint32_t cambia = 0, mapa[768];
      for (uint32_t i = 0; i < 768; i++) { mapa[i] = vr[(nt + i) & 0x3FFF]; if (c->fon_ult[i] != mapa[i]) cambia++; }
      if ((c->nfon == 0 || cambia > 150) && c->nfon < FON_MAX) {
          uint32_t *px = (uint32_t *)deco_alloc(256 * 192 * 4); struct celda *ce = (struct celda *)deco_alloc(768 * (uint32_t)sizeof *ce);
          if (!px || !ce) { if (px) deco_free(px); if (ce) deco_free(ce); c->sin_mem = 1; return; }
          uint32_t nc = 0;
          for (uint32_t i = 0; i < 768; i++) {
              uint32_t nombre = mapa[i], cx = (i % 32) * 8, cy = (i / 32) * 8;
              const uint8_t *tb; uint8_t cf[8];
              if (m3) { uint32_t ch = (i / 256) << 8 | nombre;
                        tb = vr + ((((uint32_t)(r[4] & 4) << 11) | ((ch & (((uint32_t)(r[4] & 3) << 8) | 0xFF)) << 3)) & 0x3FFF);
                        for (int k = 0; k < 8; k++) cf[k] = vr[((((uint32_t)(r[3] & 0x80) << 6) | ((ch & (((uint32_t)(r[3] & 0x7F) << 3) | 7)) << 3)) + (uint32_t)k) & 0x3FFF]; }
              else { tb = vr + ((pg + nombre * 8) & 0x3FFF); for (int k = 0; k < 8; k++) cf[k] = vr[(ct + (nombre >> 3)) & 0x3FFF]; }
              int igual = 1;
              for (int k = 0; k < 8; k++) {
                  int fg = cf[k] >> 4, bg = cf[k] & 15; if (!fg) fg = fondo; if (!bg) bg = fondo;
                  for (int xx = 0; xx < 8; xx++) px[(cy + (uint32_t)k) * 256 + cx + (uint32_t)xx] = color((tb[k] << xx) & 0x80 ? fg : bg);
                  if (cf[k] != cf[0]) igual = 0;
              }
              int fg = cf[0] >> 4, bg = cf[0] & 15; if (!fg) fg = fondo; if (!bg) bg = fondo;
              if (igual && color(fg) != color(bg) && !trivial(tb, TB)) {
                  int32_t t = tv_pon(c, tb);
                  if (t >= 0) { struct celda *q = &ce[nc++]; q->x = (uint16_t)cx; q->y = (uint16_t)cy; q->tv = (uint32_t)t; q->fl = 0; q->col[0] = color(bg); q->col[1] = color(fg); }
              }
          }
          if (nc < 4) { deco_free(px); deco_free(ce); return; }
          for (uint32_t q = 0; q < nc; q++) ce[q].hash = celda_hash(px, 256, ce[q].x, ce[q].y, ce[q].col);
          struct vista *vv = &c->fon[c->nfon++]; vv->px = px; vv->w = 256; vv->h = 192; vv->c = ce; vv->nc = nc; vv->firma = 0;
          for (uint32_t i = 0; i < 768; i++) c->fon_ult[i] = mapa[i];
      } }
}
/* un cuadro: la palanca 1 y lo mismo en el teclado (espacio, cursores; M para el segundo boton), porque muchos juegos solo miran
 * el teclado; lo ejecutado lo apunta traza_pc; aqui, que banco hay en cada ventana */
static void un_cuadro(struct cap *c, uint8_t botones)
{
    struct msx *s = c->s;
    s->joy[0] = botones;
    s->teclado[8] = (uint8_t)((botones & MSX_A ? 1 : 0) | (botones & MSX_IZQ ? 0x10 : 0) | (botones & MSX_ARRIBA ? 0x20 : 0) | (botones & MSX_ABAJO ? 0x40 : 0) | (botones & MSX_DCHA ? 0x80 : 0));
    s->teclado[4] = (uint8_t)(botones & MSX_B ? 0x04 : 0);
    msx_cuadro(s);
    uint32_t nw = 0x10000u / c->U;
    for (uint32_t w = 0; w < nw; w++) { uint32_t p = msx_rom_dir(s, (uint16_t)(w * c->U + 0x100)); if (p != NADA && p / c->U < c->nu) pon_bit(c->visto + w * c->vb, p / c->U); }
}
static uint32_t azar(uint32_t *s) { uint32_t x = *s; x ^= x << 13; x ^= x >> 17; x ^= x << 5; return *s = x ? x : 0x2545F491u; }
static const uint8_t COMBOS[] = { 0, MSX_A, MSX_B, MSX_DCHA, MSX_IZQ, MSX_ARRIBA, MSX_ABAJO, MSX_DCHA | MSX_A, MSX_IZQ | MSX_A,
                                  MSX_DCHA | MSX_B, MSX_ARRIBA | MSX_A, MSX_ABAJO | MSX_A, MSX_A | MSX_B, MSX_A, MSX_DCHA, MSX_B };
static int explora(struct cap *c, const struct deco_es *es)
{
    struct msx *s = c->s;
    uint32_t tam = msx_estado_tam();
    uint8_t *est[RAMAS]; uint32_t pts[RAMAS], usos[RAMAS]; int k_n = 0;
    est[0] = (uint8_t *)deco_alloc(tam); uint8_t *hall = (uint8_t *)deco_alloc(tam);
    if (!est[0] || !hall) { if (est[0]) deco_free(est[0]); if (hall) deco_free(hall); return 0; }
    if (!msx_estado_guarda(s, est[0], tam)) { deco_free(est[0]); deco_free(hall); return 0; }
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
        if (msx_estado_carga(s, est[k], tam)) break;
        usos[k]++;
        uint32_t antes = c->nejec, visto = c->nejec, dura = 0; uint8_t bot = 0; int hay = 0;
        for (uint32_t f = 0; f < TRAMO; f++) {
            if (!dura) { uint32_t r = azar(&sem); dura = 4 + r % 28; bot = COMBOS[(r >> 8) % sizeof COMBOS]; }
            dura--;
            un_cuadro(c, bot);
            while (msx_saca(s, tmp, 1024) > 0) { }
            if ((c->cuadros_expl + f) % 12 == 0) foto(c);
            if (c->sin_mem) { for (int i = 0; i < k_n; i++) deco_free(est[i]); deco_free(hall); return DECO_E_MEMORIA; }
            if (c->nejec != visto) { visto = c->nejec; hay = msx_estado_guarda(s, hall, tam) != 0; }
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
    struct msx *s = c->s;
    uint8_t *copia = (uint8_t *)deco_alloc(c->n);
    if (!copia) return DECO_E_MEMORIA;
    dmov(copia, c->rom, c->n);
    uint32_t bn = 0, ln = 0;
    const uint8_t *bios = deco_pide_bios ? deco_pide_bios("cbios_main_msx1.rom", &bn) : 0, *logo = deco_pide_bios ? deco_pide_bios("cbios_logo_msx1.rom", &ln) : 0;
    if (!bios) { deco_free(copia); return DECO_E_BIOS; }
    if (msx_carga(s, copia, c->n, bios, bn, logo, ln, 0, "deco.rom")) { deco_free(copia); return DECO_E_ROM; }
    s->destino = s->pantalla;
    msx_pon_salida(s, 44100);
    s->deco_traza = traza_pc; s->deco_oye = oye; s->deco_ctx = c;
    int16_t tmp[4096];
    for (uint32_t f = 0; f < CUADROS; f++) {
        if (es->cancela && es->cancela(es->ctx)) { deco_free(copia); return DECO_E_CANCELA; }
        if (es->fase && f % 60 == 0) es->fase(es->ctx, DECO_F_JUEGA, (int)(f * 100 / (CUADROS + EXPLORA_CUADROS)));
        un_cuadro(c, mando(f));
        for (;;) {
            int k = msx_saca(s, tmp, 2048); if (k <= 0) break;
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
    s->deco_traza = 0; s->deco_oye = 0;
    deco_free(copia);
    return x;
}
static void pon_orgs(struct cap *c)
{
    uint32_t nw = 0x10000u / c->U;
    for (uint32_t w = 0; w < VENT; w++) c->fijo[w] = -1;
    if (c->mapeador == MSX_PLANO) {                                    /* sin mapeador: cada trozo en su sitio */
        for (uint32_t u = 0; u < c->nu && u < 512; u++) { c->org[u] = (int)(c->base / c->U + u); if ((uint32_t)c->org[u] < nw) c->fijo[c->org[u]] = (int)u; }
        return;
    }
    for (uint32_t w = 0; w < nw; w++) {
        int cual = -1, cuantos = 0;
        for (uint32_t u = 0; u < c->nu; u++) if (bit(c->visto + w * c->vb, u)) { cual = (int)u; cuantos++; }
        c->fijo[w] = cuantos == 1 ? cual : -1;
    }
    uint32_t w0 = 0x4000u / c->U, w8 = 0x8000u / c->U;
    for (uint32_t u = 0; u < c->nu && u < 512; u++) {
        int mejor = -1; uint32_t mx = 0;
        for (uint32_t w = 0; w < nw; w++) if (c->vent[u][w] > mx) { mx = c->vent[u][w]; mejor = (int)w; }
        if (mejor < 0) {                                               /* no se ejecuto: donde se vio; si no, el 0 en 4000 y los demas en 8000 */
            mejor = (int)(u == 0 ? w0 : w8);
            for (uint32_t w = w0; w < w8 + w8 - w0; w++) if (bit(c->visto + w * c->vb, u)) { mejor = (int)w; break; }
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
    uint32_t cap = 1; while (cap < c->ntv * 2 + 2) cap <<= 1;
    uint32_t *tab = (uint32_t *)deco_alloc(cap * 4); struct match *m = (struct match *)deco_alloc(MATCH_MAX * (uint32_t)sizeof *m);
    if (!tab || !m) { if (tab) deco_free(tab); if (m) deco_free(m); return 0; }
    for (uint32_t i = 0; i < cap; i++) tab[i] = 0;
    for (uint32_t i = 0; i < c->ntv; i++) { uint32_t j = c->tv[i].h & (cap - 1); while (tab[j]) j = (j + 1) & (cap - 1); tab[j] = i + 1; }
    uint32_t nm = 0;
    for (uint32_t o = c->ini; o + TB <= c->n && nm < MATCH_MAX; o++) {
        uint32_t h = fnv(c->rom + o, TB), j = h & (cap - 1);
        while (tab[j]) {
            const struct tv *t = &c->tv[tab[j] - 1];
            if (t->h == h) { int ig = 1; for (int k = 0; k < TB; k++) if (t->b[k] != c->rom[o + (uint32_t)k]) { ig = 0; break; } if (ig) { m[nm].off = o; m[nm].tv = tab[j] - 1; nm++; break; } }
            j = (j + 1) & (cap - 1);
        }
    }
    deco_free(tab);
    ordena(m, nm);
    for (uint32_t i = 0; i < nm && nr < maxr; ) {
        uint32_t ini = m[i].off, fin = ini + TB, cuantos = 1, j = i + 1;
        if (ejecutado(c, ini, TB)) { i++; continue; }
        while (j < nm) {
            uint32_t o = m[j].off;
            if (o < fin) { j++; continue; }
            if ((o - ini) % TB || o - fin > 8 * TB || banco_de(c, o + TB - 1) != banco_de(c, ini) || ejecutado(c, fin, o + TB - fin)) break;
            fin = o + TB; cuantos++; j++;
        }
        if (cuantos >= 4 && banco_de(c, fin - 1) == banco_de(c, ini) && !solapa(rg, nr, ini, fin - ini)) {
            struct region *r = &rg[nr++]; r->off = ini; r->len = fin - ini; r->tipo = RG_GRAF; r->ntejas = r->len / TB;
            nombre_off(r->archivo, sizeof r->archivo, "tiles/rom_", ini, ".png");
            for (uint32_t k = i; k < j; k++) if (m[k].off >= ini && m[k].off < fin && (m[k].off - ini) % TB == 0 && c->tv[m[k].tv].off < 0) c->tv[m[k].tv].off = (int32_t)m[k].off;
        }
        i = j;
    }
    deco_free(m);
    orden_rg(rg, nr);
    return nr;
}

/* ---------------------------------------------------------------- seguir el codigo */
static int instr_ok(const struct cap *c, uint32_t o, uint16_t *d, int *fl)
{
    if (!en_rom(c, o)) return 0;
    uint32_t fin = fin_banco(c, o);
    char t[64]; uint8_t b[8]; const char *e = 0;
    int l = z80_dis(c->rom + o, fin - o, dir_de(c, o), t, sizeof t, 0, 0);
    if (!l) return 0;
    int k = z80_ensambla(t, dir_de(c, o), 0, 0, b, &e);
    if (k != l || e) return 0;
    for (int i = 0; i < l; i++) if (b[i] != c->rom[o + (uint32_t)i]) return 0;
    if (fl) { uint16_t dd = 0; *fl = z80_flujo(c->rom + o, fin - o, dir_de(c, o), &dd); if (d) *d = dd; }
    return l;
}
struct mc { struct cap *c; uint8_t *codigo, *dentro, *etiq, *en_rg, *mirado, *es_desp, *dmir; uint32_t *pila, np, cap, pasos; };
static void empuja(struct mc *q, uint32_t t) { if (q->np < q->cap && en_rom(q->c, t) && !bit(q->mirado, t)) q->pila[q->np++] = t; }
static int destino_ok(struct mc *q, uint32_t t)
{
    struct cap *c = q->c;
    if (t == NADA || !en_rom(c, t) || bit(q->en_rg, t) || bit(c->tabw, t) || bit(q->dentro, t)) return 0;
    if (bit(q->codigo, t) || bit(c->ini_b, t)) return 1;
    if (c->rom[t] == 0xFF) return 0;                                  /* rst $38 de relleno */
    uint32_t o = t;
    for (int k = 0; k < 3; k++) { uint16_t d; int fl; int l = instr_ok(c, o, &d, &fl); if (!l) return 0; if (fl == DECO_FL_SALTO || fl == DECO_FL_FIN) return 1; o += (uint32_t)l; }
    return 1;
}
/* una tabla de direcciones en s0 (vista desde el banco u): cada palabra que lleva a algo que parece codigo */
static uint32_t lee_tabla(struct mc *q, uint32_t s0, uint32_t u, uint32_t minimo)
{
    struct cap *c = q->c; uint32_t k = 0, s = s0, menor = NADA;
    if (!en_rom(c, s0)) return 0;
    for (; k < TABLA_MAX && s + 2 <= fin_banco(c, s0) && s < menor; k++, s += 2) {
        if (bit(q->en_rg, s) || bit(q->en_rg, s + 1) || bit(c->ini_b, s) || bit(c->ini_b, s + 1) || bit(q->codigo, s) || bit(q->codigo, s + 1) || bit(q->dentro, s) || bit(c->tabw, s)) break;
        uint16_t d = (uint16_t)(c->rom[s] | c->rom[s + 1] << 8);
        uint32_t t = off_de(c, u, d);
        if (!destino_ok(q, t) || (t >= s0 && t < s + 2) || dir_de(c, t) != d) break;   /* por un espejo, no: son datos */
        if (t > s0 && t < menor) menor = t;
    }
    if (k < minimo) return 0;
    for (uint32_t i = 0; i < k; i++) {
        uint32_t e = s0 + i * 2, t = off_de(c, u, (uint16_t)(c->rom[e] | c->rom[e + 1] << 8));
        pon_bit(c->tabw, e); pon_bit(q->etiq, t); empuja(q, t);
        if (banco_de(c, t) != banco_de(c, e)) dmap_pon(c, e, t);
    }
    pon_bit(q->etiq, s0);
    c->entradas += k;
    return k;
}
/* la rutina en t saca la vuelta de la pila (pop) y acaba en jp (hl): lo que va detras de cada llamada es una tabla */
static int despachador(struct mc *q, uint32_t t)
{
    struct cap *c = q->c;
    if (!en_rom(c, t)) return 0;
    if (bit(q->dmir, t)) return bit(q->es_desp, t);
    pon_bit(q->dmir, t);
    uint32_t o = t; int pop = 0, si = 0;
    for (int k = 0; k < 24; k++) {
        uint16_t d = 0; int fl = 0; int l = instr_ok(c, o, &d, &fl); if (!l) break;
        uint8_t op = c->rom[o];
        if (op == 0xC1 || op == 0xD1 || op == 0xE1) pop = 1;
        if (op == 0xE9) { si = pop; break; }
        if (op == 0xC3) { uint32_t t2 = off_de(c, banco_de(c, o), d); if (t2 == NADA) break; o = t2; continue; }
        if (fl == DECO_FL_SALTO || fl == DECO_FL_FIN || fl == DECO_FL_LLAMA || op == 0xC5 || op == 0xD5 || op == 0xE5 || op == 0xF5 || op == 0xF1) break;
        o += (uint32_t)l;
        if (banco_de(c, o) != banco_de(c, t)) break;
    }
    if (si) pon_bit(q->es_desp, t);
    return si;
}
/* una tabla de instrucciones jp nn seguidas (lo que hace sdcc con un switch: ld hl, tabla / add hl, bc (x3) / jp (hl)) */
static uint32_t tabla_jp(struct mc *q, uint32_t t)
{
    struct cap *c = q->c; uint32_t n = 0, menor = NADA;
    for (uint32_t o = t; n < TABLA_MAX && o + 3 <= fin_banco(c, t) && o < menor && c->rom[o] == 0xC3; o += 3, n++) {
        uint32_t d = off_de(c, banco_de(c, o), (uint16_t)(c->rom[o + 1] | c->rom[o + 2] << 8));
        if (!destino_ok(q, o) || !destino_ok(q, d)) break;
        if (d > t && d < menor) menor = d;
        empuja(q, o); pon_bit(q->etiq, o);
    }
    if (n >= 2) { c->tablas++; c->entradas += n; }
    return n;
}
static int salta_hl(const struct cap *c, uint32_t t) { return t != NADA && en_rom(c, t) && c->rom[t] == 0xE9; }   /* una rutina que es jp (hl) */
static void traza(struct mc *q, uint32_t o)
{
    struct cap *c = q->c;
    uint32_t hl_tabla = NADA; int hl_edad = 99;
    for (int k = 0; k < 4096 && q->pasos < 4000000; k++, q->pasos++) {
        if (!en_rom(c, o) || bit(q->dentro, o) || bit(c->tabw, o) || (k && bit(q->mirado, o))) break;
        uint16_t d = 0; int fl = 0;
        int l = instr_ok(c, o, &d, &fl);
        if (!l) break;
        int choca = 0; for (int x = 0; x < l; x++) if (bit(q->en_rg, o + (uint32_t)x) || bit(c->tabw, o + (uint32_t)x) || (x && bit(q->codigo, o + (uint32_t)x))) choca = 1;
        if (choca) break;
        if (!bit(q->codigo, o) && !bit(c->ini_b, o)) c->estaticos++;
        pon_bit(q->codigo, o); pon_bit(q->mirado, o);
        for (int x = 1; x < l; x++) pon_bit(q->dentro, o + (uint32_t)x);
        uint8_t op = c->rom[o]; uint32_t u = banco_de(c, o);
        if (op == 0x21 || op == 0x11 || op == 0x01) { hl_tabla = off_de(c, u, (uint16_t)(c->rom[o + 1] | c->rom[o + 2] << 8)); hl_edad = 0; } else hl_edad++;   /* ld hl/de/bc, tabla */
        if (fl == DECO_FL_SALTO || fl == DECO_FL_SI || fl == DECO_FL_LLAMA) {
            uint32_t t = destino(c, o, d);
            if (t != NADA && en_rom(c, t)) { pon_bit(q->etiq, t); empuja(q, t); }
            if (fl == DECO_FL_LLAMA && t != NADA && o + (uint32_t)l < fin_banco(c, o) && !bit(c->ini_b, o + (uint32_t)l) && despachador(q, t)) {
                if (lee_tabla(q, o + (uint32_t)l, u, 1)) { c->despachos++; c->tablas++; break; }
            }
        }
        int salta = op == 0xE9 || ((op == 0xCD || op == 0xC3) && salta_hl(c, destino(c, o, d)));   /* jp (hl), o call a una rutina que lo es */
        if (salta && hl_edad <= 16 && hl_tabla != NADA) {
            if (c->rom[hl_tabla] == 0xC3) tabla_jp(q, hl_tabla);
            else if (lee_tabla(q, hl_tabla, banco_de(c, hl_tabla), 2)) c->tablas++;
            hl_tabla = NADA;
        }
        if (fl == DECO_FL_SALTO || fl == DECO_FL_FIN) break;
        o += (uint32_t)l;
        if (banco_de(c, o) != u) break;
    }
}
static void marca_codigo(struct cap *c, const struct region *rg, uint32_t nr, uint8_t *codigo, uint8_t *etiq)
{
    uint32_t nb = c->n / 8 + 1;
    struct mc q; dzero(&q, sizeof q); q.c = c; q.codigo = codigo; q.dentro = codigo + nb; q.etiq = etiq; q.cap = 65536;
    q.en_rg = (uint8_t *)deco_alloc(nb); q.mirado = (uint8_t *)deco_alloc(nb); q.es_desp = (uint8_t *)deco_alloc(nb); q.dmir = (uint8_t *)deco_alloc(nb);
    q.pila = (uint32_t *)deco_alloc(q.cap * 4);
    if (!c->tabw) c->tabw = (uint8_t *)deco_alloc(nb);
    c->estaticos = c->vectores = c->tablas = c->entradas = c->despachos = 0;
    if (q.en_rg && q.mirado && q.es_desp && q.dmir && q.pila && c->tabw) {
        dzero(q.en_rg, nb); dzero(q.mirado, nb); dzero(q.es_desp, nb); dzero(q.dmir, nb); dzero(c->tabw, nb);
        for (uint32_t i = 0; i < nr; i++) for (uint32_t k = 0; k < rg[i].len; k++) pon_bit(q.en_rg, rg[i].off + k);
        for (uint32_t o = c->ini; o < c->n; o++)
            if (bit(c->ini_b, o) && !bit(q.en_rg, o) && !bit(q.mirado, o)) { traza(&q, o); while (q.np) { uint32_t t = q.pila[--q.np]; if (!bit(q.mirado, t)) traza(&q, t); } }
        /* la cabecera AB: INIT, STATEMENT, DEVICE y TEXT (las que no son 0 y llevan a codigo) */
        if (c->cab != NADA) for (uint32_t v = 0; v < 4; v++) {
            uint32_t e = c->cab + 2 + v * 2; uint16_t d = (uint16_t)(c->rom[e] | c->rom[e + 1] << 8);
            uint32_t t = d ? off_de(c, banco_de(c, e), d) : NADA;
            pon_bit(c->tabw, e);
            if (t == NADA || dir_de(c, t) != d || !destino_ok(&q, t)) continue;
            pon_bit(etiq, t);
            if (!bit(q.mirado, t)) { traza(&q, t); if (bit(codigo, t) && !bit(c->ini_b, t)) c->vectores++; }
            while (q.np) { uint32_t t2 = q.pila[--q.np]; if (!bit(q.mirado, t2)) traza(&q, t2); }
        }
        while (q.np) { uint32_t t = q.pila[--q.np]; if (!bit(q.mirado, t)) traza(&q, t); }
    }
    if (q.pila) deco_free(q.pila);
    if (q.en_rg) deco_free(q.en_rg);
    if (q.mirado) deco_free(q.mirado);
    if (q.es_desp) deco_free(q.es_desp);
    if (q.dmir) deco_free(q.dmir);
}

/* ---------------------------------------------------------------- los graficos que no se vieron (patrones de un bit) */
static int teja_parece(const uint8_t *b)
{
    int unos = 0, txt = 0, fuera = 0, inc = 0;
    for (int k = 0; k < TB; k++) {
        for (int x = 0; x < 8; x++) unos += b[k] >> x & 1;
        if (b[k] >= 0x20 && b[k] < 0x7F) { txt++; if ((b[k] & 15) < 2 || (b[k] & 15) > 7) fuera++; }
        if (k < TB - 1 && b[k + 1] == (uint8_t)(b[k] + 1)) inc++;
    }
    if (unos < 6 || unos > 58) return -1;
    if ((txt >= 7 && fuera >= 2) || inc >= 3) return 0;
    int he = 0, ve = 0, iso = 0;
    for (int y = 0; y < 8; y++) for (int x = 0; x < 8; x++) {
        int v = b[y] >> (7 - x) & 1;
        int lado = (x > 0 && (b[y] >> (8 - x) & 1) == v) || (x < 7 && (b[y] >> (6 - x) & 1) == v);
        int vert = (y > 0 && (b[y - 1] >> (7 - x) & 1) == v) || (y < 7 && (b[y + 1] >> (7 - x) & 1) == v);
        if (!lado && !vert) iso++;
        if (x < 7 && (b[y] >> (6 - x) & 1) == v) he++;
        if (y > 0 && (b[y - 1] >> (7 - x) & 1) == v) ve++;
    }
    return iso <= 3 && he + ve >= 80;
}
static void parecidos(const uint8_t *b, uint32_t *he, uint32_t *ve)
{
    for (int y = 0; y < 8; y++) for (int x = 0; x < 8; x++) { int v = b[y] >> (7 - x) & 1; if (x < 7 && (b[y] >> (6 - x) & 1) == v) (*he)++; if (y > 0 && (b[y - 1] >> (7 - x) & 1) == v) (*ve)++; }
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
    for (uint32_t i = 0; i < nb; i++) ocupa[i] = (uint8_t)(codigo[i] | codigo[nb + i] | c->ejec[i] | (c->tabw ? c->tabw[i] : 0));
    for (uint32_t i = 0; i < nr; i++) for (uint32_t k = 0; k < rg[i].len; k++) pon_bit(ocupa, rg[i].off + k);
    if (c->cab != NADA) for (uint32_t o = c->cab; o < c->cab + 16 && o < c->n; o++) pon_bit(ocupa, o);   /* la cabecera */
    uint32_t nuevas = 0;
    for (uint32_t fase = 0; fase < TB && nr < maxr; fase++) {
        for (uint32_t o = c->ini + fase; o + TB <= c->n && nr < maxr; ) {
            int ocu = 0; for (int k = 0; k < TB; k++) if (bit(ocupa, o + (uint32_t)k)) { ocu = 1; break; }
            if (ocu || teja_parece(c->rom + o) != 1) { o += TB; continue; }
            uint32_t ini = o, ult = o, malos = 0, vacios = 0;
            for (uint32_t q = o; q + TB <= c->n && banco_de(c, q) == banco_de(c, ini) && banco_de(c, q + TB - 1) == banco_de(c, ini); q += TB) {
                int ocq = 0; for (int k = 0; k < TB; k++) if (bit(ocupa, q + (uint32_t)k)) { ocq = 1; break; }
                if (ocq) break;
                int v = teja_parece(c->rom + q);
                if (v == 1) { ult = q; malos = 0; vacios = 0; }
                else if (v == 0) { if (++malos >= 3) break; }
                else if (++vacios >= 16) break;
            }
            uint32_t n = (ult - ini) / TB + 1, si = 0, no = 0, he = 0, ve = 0;
            for (uint32_t q = ini; q <= ult; q += TB) { int v = teja_parece(c->rom + q); if (v == 1) si++; else if (v == 0) no++; parecidos(c->rom + q, &he, &ve); }
            int vale = n >= 16 && si * 4 >= (si + no) * 3 && ve * 5 >= he * 4 && ve <= he * 2;
            if (vale) {
                uint32_t nf = n * 2, rep = 0; uint32_t *f = (uint32_t *)deco_alloc(nf * 4);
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
                struct region *r = &rg[nr++]; r->off = ini; r->len = n * TB; r->tipo = RG_GRAF; r->ntejas = n;
                nombre_off(r->archivo, sizeof r->archivo, "tiles/parece_", ini, ".png");
                for (uint32_t k = 0; k < r->len; k++) pon_bit(ocupa, ini + k);
                c->parece_zonas++; c->parece_tejas += n; nuevas++;
            }
            o = ult + TB;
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
    uint32_t tot[COB_N] = { 0 }, ej = 0, n = c->n - c->ini;
    for (uint32_t u = 0; u < c->nu; u++) for (int k = 0; k < COB_N; k++) tot[k] += cob[u * COB_N + k];
    for (uint32_t i = c->ini; i < c->n; i++) if (bit(c->ejec, i)) ej++;
    tx_pon(&t, "# cobertura.txt: cu\303\241nto de la ROM ha entendido el Deconstructor de SOMA\n\n");
    tx_pon(&t, "c\303\263mo se jug\303\263:\n");
    tx_pon(&t, "  con C-BIOS, 30 segundos con la palanca y el teclado a ratos (1.800 cuadros)\n");
    tx_pon(&t, "  y despu\303\251s, explorando por ramas: "); tx_num(&t, c->cuadros_expl); tx_pon(&t, " cuadros en "); tx_num(&t, c->tramos);
    tx_pon(&t, " tramos de 4 s; "); tx_num(&t, c->tramos_nuevos); tx_pon(&t, " dieron c\303\263digo nuevo y de ellos salieron "); tx_num(&t, c->ramas);
    tx_pon(&t, " ramas (partidas guardadas)\n");
    tx_pon(&t, "  instrucciones ejecutadas: "); tx_num(&t, c->nejec); tx_pon(&t, " ("); tx_num(&t, c->ejec_base); tx_pon(&t, " en los 30 segundos y ");
    tx_num(&t, c->nejec - c->ejec_base); tx_pon(&t, " m\303\241s explorando)\n\n");
    tx_pon(&t, "lo que se sigui\303\263 sin ejecutarlo:\n");
    tx_pon(&t, "  instrucciones encontradas siguiendo el c\303\263digo: "); tx_num(&t, c->estaticos); tx_c(&t, '\n');
    tx_pon(&t, "  entradas de la cabecera AB (INIT, STATEMENT, DEVICE, TEXT) que llevan a c\303\263digo no ejecutado: "); tx_num(&t, c->vectores); tx_c(&t, '\n');
    tx_pon(&t, "  tablas de saltos (ld hl, tabla ... jp (hl), y detr\303\241s de un despachador): "); tx_num(&t, c->tablas); tx_pon(&t, "; detr\303\241s de un despachador: "); tx_num(&t, c->despachos);
    tx_pon(&t, "; "); tx_num(&t, c->entradas); tx_pon(&t, " entradas en total\n\n");
    tx_pon(&t, "en toda la ROM ("); tx_num(&t, n); tx_pon(&t, " bytes):\n");
    static const char *const NOM[COB_N] = { "c\303\263digo (instrucciones)", "tablas de saltos", "gr\303\241ficos (PNG editables)", "datos sin saber qu\303\251 son" };
    for (int k = 0; k < COB_N; k++) { tx_pon(&t, "  "); pct(&t, tot[k], n); tx_c(&t, ' '); tx_pon(&t, NOM[k]); tx_pon(&t, " ("); tx_num(&t, tot[k]); tx_pon(&t, " bytes)\n"); }
    tx_pon(&t, "  "); pct(&t, ej, n); tx_pon(&t, " se ejecut\303\263 al jugar\n");
    if (c->parece_zonas) { tx_pon(&t, "  de los gr\303\241ficos, "); tx_num(&t, c->parece_tejas); tx_pon(&t, " tiles en "); tx_num(&t, c->parece_zonas);
                           tx_pon(&t, " zonas no se vieron al jugar pero lo parecen (tiles/parece_*.png)\n"); }
    uint32_t vacio = 0; for (uint32_t i = c->ini; i < c->n; ) { uint8_t v = c->rom[i]; uint32_t j = i; while (j < c->n && c->rom[j] == v) j++; if (j - i >= 64 && (v == 0xFF || v == 0x00)) vacio += j - i; i = j; }
    tx_pon(&t, "  de los datos, "); tx_num(&t, vacio); tx_pon(&t, " bytes son relleno ($FF o $00 seguidos): sitio libre del cartucho\n\n");
    tx_pon(&t, "banco a banco de "); tx_num(&t, c->U / 1024); tx_pon(&t, " KB (c\303\263digo, tablas, gr\303\241ficos, datos, ejecutado; d\303\263nde se ve):\n");
    for (uint32_t u = 0; u < c->nu; u++) {
        uint32_t ini = c->ini + u * c->U, fin = ini + c->U > c->n ? c->n : ini + c->U, eb = 0;
        for (uint32_t i = ini; i < fin; i++) if (bit(c->ejec, i)) eb++;
        tx_pon(&t, "  banco_"); tx_hex(&t, u, cifras(c)); tx_c(&t, ':');
        for (int k = 0; k < COB_N; k++) pct(&t, cob[u * COB_N + k], fin - ini);
        tx_pon(&t, "   ej."); pct(&t, eb, fin - ini); tx_pon(&t, "   $"); tx_hex(&t, base_de(c, u), 4); tx_c(&t, '\n');
    }
    tx_pon(&t, "\nLo que queda como datos puede ser c\303\263digo al que no se lleg\303\263 (niveles posteriores, otros bancos), gr\303\241ficos\n");
    tx_pon(&t, "comprimidos, los colores de los patrones, textos, mapas o la m\303\272sica. Se monta igual y se puede editar a mano.\n");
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
    else if (c->tabw) dzero(c->tabw, nb);
    for (uint32_t i = 0; i < nr; i++) for (uint32_t k = 0; k < rg[i].len; k++) { if (c->tabw && bit(c->tabw, rg[i].off + k)) quita_bit(c->tabw, rg[i].off + k); }
    for (uint32_t o = 0; o < c->n; o++) if (bit(etiq, o) && !bit(codigo, o) && !(c->tabw && bit(c->tabw, o))) quita_bit(etiq, o);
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
        uint32_t ini = c->ini + u * c->U, fin = ini + c->U > c->n ? c->n : ini + c->U;
        struct tx t; dzero(&t, sizeof t);
        tx_pon(&t, "; codigo/banco_"); tx_hex(&t, u, cifras(c)); tx_pon(&t, ".asm: el banco "); tx_num(&t, u); tx_pon(&t, " de la ROM ("); tx_num(&t, c->U / 1024); tx_pon(&t, " KB, $"); tx_hex(&t, ini - c->ini, 6);
        tx_pon(&t, "-$"); tx_hex(&t, fin - 1 - c->ini, 6); tx_pon(&t, "), que el programa ve en $"); tx_hex(&t, base_de(c, u), 4); tx_pon(&t, " (Z80).\n");
        tx_pon(&t, "; Hecho por el Deconstructor de SOMA. Lo que se ejecut\303\263 al jugar (y lo que se sigue de ah\303\255) va como instrucciones;\n");
        tx_pon(&t, "; lo dem\303\241s, como datos (db). Las etiquetas (L03_8A2F) son destinos: banco 3, direcci\303\263n $8A2F. Las tablas de saltos\n");
        tx_pon(&t, "; van como dw L_. Se puede editar: \302\253Reconstruir\302\273 lo vuelve a montar.\n\n");
        tx_pon(&t, "    rom $"); tx_hex(&t, ini, 6); tx_pon(&t, "\n    org $"); tx_hex(&t, base_de(c, u), 4); tx_pon(&t, "\n\n");
        uint8_t pend[16]; uint32_t np = 0;
        while (ir < nr && rg[ir].off + rg[ir].len <= ini) ir++;
        for (uint32_t o = ini; o < fin; ) {
            int en_rg = ir < nr && rg[ir].off == o;
            uint32_t sig = ir < nr && rg[ir].off < fin ? rg[ir].off : fin;
            int tw = !en_rg && c->tabw && bit(c->tabw, o) && o + 2 <= sig;
            int l = 0; uint16_t d = 0; int fl = 0;
            if (!en_rg && !tw && bit(codigo, o)) { l = instr_ok(c, o, &d, &fl); if (o + (uint32_t)l > sig) l = 0; for (int x = 1; x < l; x++) if (c->tabw && bit(c->tabw, o + (uint32_t)x)) l = 0; }
            int lab = !intento && !en_rg && (l || tw) && bit(etiq, o);
            if ((en_rg || tw || l || np == 16) && np) { dato_linea(&t, pend, np); r->datos += np; cob[u * COB_N + COB_DATOS] += np; np = 0; }
            if (lab) { char e[24]; nombre_etiq(c, e, o); tx_pon(&t, e); tx_pon(&t, ":\n"); }
            if (o == c->cab && np) { dato_linea(&t, pend, np); r->datos += np; cob[u * COB_N + COB_DATOS] += np; np = 0; }
            if (o == c->cab) tx_pon(&t, "    ; la cabecera del cartucho: AB, INIT, STATEMENT, DEVICE y TEXT\n");
            if (en_rg) {
                struct region *q = &rg[ir];
                if (q->archivo[6] == 'p') tx_pon(&t, "    ; parecen gr\303\241ficos: no se vieron al jugar\n");
                tx_pon(&t, "    incpng \""); tx_pon(&t, q->archivo); tx_pon(&t, "\", 1bpp, "); tx_num(&t, q->ntejas); tx_c(&t, '\n');
                cob[u * COB_N + COB_GRAF] += q->len;
                o += q->len; ir++; continue;
            }
            if (tw) {
                uint16_t dd = (uint16_t)(c->rom[o] | c->rom[o + 1] << 8);
                gn.o = o;
                uint32_t tt = off_de(c, u, dd); if (tt == NADA) tt = dmap_busca(c, o);
                tx_pon(&t, "    dw ");
                if (!intento && tt != NADA && tt < c->n && bit(etiq, tt) && dir_de(c, tt) == dd) { char e1[24]; nombre_etiq(c, e1, tt); tx_pon(&t, e1); } else { tx_c(&t, '$'); tx_hex(&t, dd, 4); }
                tx_pon(&t, c->cab != NADA && o >= c->cab + 2 && o < c->cab + 10 ? "    ; cabecera\n" : "    ; tabla de saltos\n");
                cob[u * COB_N + COB_TABLA] += 2; o += 2; continue;
            }
            if (l) {
                char ins[64]; gn.o = o; z80_dis(c->rom + o, fin - o, dir_de(c, o), ins, sizeof ins, etiqueta, &gn);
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
static int hace_vgm(struct cap *c, struct mfs *m, const char *ruta, uint32_t s0, uint32_t s1)
{
    struct tx t; dzero(&t, sizeof t);
    for (int i = 0; i < 0x100; i++) tx_c(&t, 0);
    int16_t reg[16]; int lat = 0; for (int i = 0; i < 16; i++) reg[i] = -1;
    uint32_t e = 0;
    for (; e < c->nev && c->ev[e].t < s0; e++) { const struct ev *v = &c->ev[e]; if (v->puerto == 0) lat = v->v & 15; else reg[lat] = v->v; }
    for (int r = 0; r < 14; r++) if (reg[r] >= 0) { tx_c(&t, (char)0xA0); tx_c(&t, (char)r); tx_c(&t, (char)reg[r]); }
    uint32_t ahora = s0;
    for (; e < c->nev && c->ev[e].t < s1; e++) {
        const struct ev *v = &c->ev[e];
        if (v->puerto == 0) { lat = v->v & 15; continue; }
        if (lat > 13) continue;                                        /* los puertos de la palanca, no son sonido */
        if (v->t > ahora) { vgm_espera(&t, v->t - ahora); ahora = v->t; }
        tx_c(&t, (char)0xA0); tx_c(&t, (char)lat); tx_c(&t, (char)v->v);
    }
    if (s1 > ahora) vgm_espera(&t, s1 - ahora);
    tx_c(&t, (char)0x66);
    if (t.err || !t.d) { tx_libera(&t); return -1; }
    uint8_t *h = (uint8_t *)t.d;
    h[0] = 'V'; h[1] = 'g'; h[2] = 'm'; h[3] = ' ';
    le32(h + 0x04, t.n - 4); le32(h + 0x08, 0x161); le32(h + 0x18, s1 - s0); le32(h + 0x34, 0x100 - 0x34);
    le32(h + 0x74, AY_HZ); h[0x78] = 0x00; h[0x79] = 0x01;            /* un AY-3-8910, salida normal */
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
    "El Deconstructor de SOMA (MSX)\n"
    "==============================\n\n"
    "Esta carpeta es un cartucho de MSX desmontado. Con ella se vuelve a montar la ROM: en la ficha del juego, \302\253Reconstruir\302\273\n"
    "(o en la Terminal: megadrive reconstruye <juego>). Sin tocar nada, la ROM sale id\303\251ntica a la original.\n\n"
    "juego.txt      los datos del juego (tama\303\261o, el mapeador: sin \303\251l, Konami, Konami con SCC, ASCII 8 KB o ASCII 16 KB) y su ficha\n"
    "mapa.txt       qu\303\251 hay en cada trozo de la ROM y en qu\303\251 archivo. No lo cambies.\n"
    "codigo/        el programa en ensamblador del Z80 (sintaxis de Zilog), un archivo por banco, con la direcci\303\263n en que se\n"
    "               ejecuta. Lo que se ejecut\303\263 al jugar va como instrucciones; lo dem\303\241s, como datos (db). Las llamadas a la\n"
    "               BIOS (por debajo de $4000) van con su n\303\272mero. Se puede editar. Directivas: rom, org, db, dw, ds, incpng, incbin.\n"
    "tiles/         los patrones que est\303\241n en la ROM (de 8x8 y un bit: blanco apagado, negro encendido), 16 por fila. Los\n"
    "               colores van aparte, en el c\303\263digo. parece_*.png: datos que no se vieron pero tienen forma de patrones.\n"
    "               no_en_rom.png: los que se vieron pero no est\303\241n tal cual (comprimidos, o de la BIOS): no se editan aqu\303\255.\n"
    "sprites/       los sprites como se vieron, con su color (el rosa es transparente).\n"
    "fondos/        el fondo (256x192) con sus colores. Si cambias un sprite o un fondo, el cambio va a sus patrones (en el\n"
    "               fondo, las casillas que tienen dos colores; en el modo gr\303\241fico II, las que llevan los mismos en sus 8 filas).\n"
    "musica/        lo que son\303\263, por escenas: VGM (lo que se mand\303\263 al AY-3-8910) y WAV (todo, tambi\303\251n el SCC).\n"
    "cobertura.txt  cu\303\241nto de la ROM es c\303\263digo, tablas de saltos, gr\303\241ficos o datos, banco a banco, y c\303\263mo se explor\303\263.\n"
    "vista_previa.png  un vistazo.\n\n"
    "Se juega con C-BIOS, la BIOS libre del MSX que trae SOMA.\n"
    "Solo con juegos que tengas derecho a desmontar: los libres, o los tuyos.\n";
static void escala(uint32_t *d, uint32_t dw, uint32_t dx, uint32_t dy, uint32_t w, uint32_t h, const uint32_t *s, uint32_t sw, uint32_t sh)
{
    for (uint32_t y = 0; y < h; y++) for (uint32_t x = 0; x < w; x++) { uint32_t v = s[(y * sh / h) * sw + x * sw / w]; if (v != TRANSP) d[(dy + y) * dw + dx + x] = v; }
}
static void libera_cap(struct cap *c)
{
    if (c->s) deco_free(c->s);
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
    if (c->tabw) deco_free(c->tabw);
    for (uint32_t i = 0; i < c->nspr; i++) { deco_free(c->spr[i].px); deco_free(c->spr[i].c); }
    for (uint32_t i = 0; i < c->nfon; i++) { deco_free(c->fon[i].px); deco_free(c->fon[i].c); }
}
static void dos(struct tx *t, uint32_t v) { if (v < 100) tx_c(t, '0'); if (v < 10) tx_c(t, '0'); tx_num(t, v); }
void deco_msx_suelta(void *cap) { struct cap *c = (struct cap *)cap; if (c) { libera_cap(c); deco_free(c); } }

int deco_msx_deshace(const uint8_t *rom, uint32_t n, const char *nombre, const char *ficha, const struct deco_es *es,
                     struct mfs *m, struct deco_res *r, char *err, uint32_t cap_err, int intento, void **captura)
{
    uint32_t ini = 0;
    if (n < 0x2000 || n > MSX_ROM_MAX) { derr(err, cap_err, "Esta ROM no es un cartucho de MSX (o es demasiado grande).", "", ""); return DECO_E_ROM; }
    struct cap *c = (struct cap *)*captura;
    if (c) for (uint32_t i = 0; i < c->ntv; i++) c->tv[i].off = -1;
    else {
        c = (struct cap *)deco_alloc((uint32_t)sizeof *c);
        if (!c) return DECO_E_MEMORIA;
        dzero(c, sizeof *c);
        c->rom = rom; c->n = n; c->ini = ini; c->mapeador = msx_adivina(rom, n); c->prev = NADA;
        c->U = c->mapeador == MSX_PLANO || c->mapeador == MSX_ASCII16 ? 0x4000u : 0x2000u;
        c->nu = (n + c->U - 1) / c->U;
        c->cab = NADA; for (uint32_t p = 0; p + 16 <= n && p < 0x10000; p += 0x4000) if (rom[p] == 'A' && rom[p + 1] == 'B') { c->cab = p; break; }
        c->s = (struct msx *)deco_alloc((uint32_t)sizeof(struct msx));
        c->ejec = (uint8_t *)deco_alloc(n / 8 + 1); c->ini_b = (uint8_t *)deco_alloc(n / 8 + 1);
        c->vent = (uint32_t (*)[VENT])deco_alloc(c->nu * VENT * 4); c->vb = c->nu / 8 + 1; c->visto = (uint8_t *)deco_alloc(VENT * c->vb);
        c->dmap_cap = 16384; c->dmap = (uint32_t *)deco_alloc(c->dmap_cap * 8);
        c->tv = (struct tv *)deco_alloc(TV_MAX * (uint32_t)sizeof(struct tv)); c->tvh_cap = TV_MAX * 2; c->tvh = (uint32_t *)deco_alloc(c->tvh_cap * 4);
        c->fon_ult = (uint32_t *)deco_alloc(768 * 4); c->ev = (struct ev *)deco_alloc(EV_MAX * (uint32_t)sizeof(struct ev));
        if (!c->s || !c->ejec || !c->ini_b || !c->vent || !c->visto || !c->dmap || !c->tv || !c->tvh || !c->fon_ult || !c->ev) { libera_cap(c); deco_free(c); return DECO_E_MEMORIA; }
        dzero(c->s, sizeof(struct msx)); dzero(c->ejec, n / 8 + 1); dzero(c->ini_b, n / 8 + 1); dzero(c->vent, c->nu * VENT * 4);
        dzero(c->visto, VENT * c->vb); dzero(c->dmap, c->dmap_cap * 8); dzero(c->tvh, c->tvh_cap * 4);
        for (int i = 0; i < 768; i++) c->fon_ult[i] = 0xFFFFFFFFu;
        int x = juega(c, es);
        if (x) { if (x == DECO_E_ROM) derr(err, cap_err, "El MSX no arranca con esta ROM.", "", ""); else if (x == DECO_E_BIOS) derr(err, cap_err, "Falta la BIOS libre del MSX (C-BIOS).", "", ""); libera_cap(c); deco_free(c); return x; }
        c->base = c->s->base; pon_orgs(c);
        *captura = c;
    }
    if (es->fase) es->fase(es->ctx, DECO_F_GRAFICOS, 0);
    for (uint32_t i = 0; i < n; i++) if (bit(c->ejec, i)) r->ejecutado++;
    struct region *rg = (struct region *)deco_alloc(4096 * (uint32_t)sizeof *rg);
    if (!rg) return DECO_E_MEMORIA;
    uint32_t nr = intento >= 2 ? 0 : busca_regiones(c, rg, 4096);
    c->parece_zonas = c->parece_tejas = 0;
    if (intento < 2) nr = parecen_graficos(c, rg, nr, 4096);
    r->rom_tam = n; r->tiles_vistos = c->ntv; r->sprites = c->nspr; r->fondos = c->nfon;
    int fallo = 0;
    for (uint32_t i = 0; i < nr && !fallo; i++) {
        struct region *q = &rg[i];
        uint32_t w, h; uint32_t *px = hoja_hace(TEJA_1BPP, rom + q->off, q->ntejas, G2, &w, &h);
        if (!px || mfs_png(m, q->archivo, px, w, h)) fallo = 1;
        if (px) deco_free(px);
        r->graficos++; r->tiles_rom += q->ntejas;
    }
    {   uint32_t nf = 0; for (uint32_t i = 0; i < c->ntv; i++) if (c->tv[i].off < 0) nf++;
        r->tiles_fuera = nf;
        if (nf && !fallo) {
            uint8_t *d = (uint8_t *)deco_alloc(nf * TB);
            if (d) { uint32_t k = 0; for (uint32_t i = 0; i < c->ntv; i++) if (c->tv[i].off < 0) dmov(d + TB * k++, c->tv[i].b, TB);
                     uint32_t w, h; uint32_t *px = hoja_hace(TEJA_1BPP, d, nf, G2, &w, &h);
                     if (!px || mfs_png(m, "tiles/no_en_rom.png", px, w, h)) fallo = 1;
                     if (px) deco_free(px);
                     deco_free(d); }
        }
    }
    struct tx vis; dzero(&vis, sizeof vis);
    tx_pon(&vis, "# vistas.txt: de qu\303\251 tile de la ROM sale cada trozo de 8x8 de los sprites y los fondos. No lo cambies.\n");
    tx_pon(&vis, "# c x y desplazamiento espejos firma colores (el del 0 y el del 1)\n");
    for (int tipo = 0; tipo < 2 && !fallo; tipo++) {
        uint32_t nv = tipo ? c->nfon : c->nspr;
        for (uint32_t i = 0; i < nv && !fallo; i++) {
            struct vista *v = tipo ? &c->fon[i] : &c->spr[i];
            struct tx rn; dzero(&rn, sizeof rn); tx_pon(&rn, tipo ? "fondos/fondo_" : "sprites/sprite_"); dos(&rn, i + 1); tx_pon(&rn, ".png");
            char ruta[48]; dcp(ruta, rn.d ? rn.d : "", sizeof ruta); tx_libera(&rn);
            if (mfs_png(m, ruta, v->px, v->w, v->h)) { fallo = 1; break; }
            tx_pon(&vis, "vista \""); tx_pon(&vis, ruta); tx_pon(&vis, "\" 1bpp\n");
            for (uint32_t k = 0; k < v->nc; k++) {
                const struct celda *q = &v->c[k]; int32_t off = c->tv[q->tv].off;
                if (off < 0) continue;
                tx_pon(&vis, "c "); tx_num(&vis, q->x); tx_c(&vis, ' '); tx_num(&vis, q->y); tx_c(&vis, ' '); tx_hex(&vis, (uint32_t)off, 6); tx_c(&vis, ' '); tx_num(&vis, q->fl); tx_c(&vis, ' ');
                tx_hex(&vis, q->hash, 8);
                for (int z = 0; z < 2; z++) { tx_c(&vis, ' '); tx_hex(&vis, q->col[z] & 0xFFFFFF, 6); }
                tx_c(&vis, '\n');
            }
        }
    }
    if (!fallo && mfs_texto(m, "vistas.txt", &vis)) fallo = 1;
    if (vis.d) tx_libera(&vis);
    if (!fallo) { if (es->fase) es->fase(es->ctx, DECO_F_SONIDO, 0); r->musicas = musica(c, m); }
    struct tx mapa; dzero(&mapa, sizeof mapa);
    if (!fallo) {
        if (es->fase) es->fase(es->ctx, DECO_F_CODIGO, 0);
        tx_pon(&mapa, "# mapa.txt: lo que lee el Deconstructor de SOMA para volver a montar la ROM. No lo cambies.\n");
        tx_pon(&mapa, "formato: 1\nconsola: msx\nrom: "); tx_num(&mapa, n); tx_pon(&mapa, "\ncpu: z80\n");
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
        tx_pon(&t, "titulo: "); tx_pon(&t, nombre); tx_pon(&t, "\nconsola: MSX\n");
        tx_pon(&t, "tama\303\261o: "); tx_num(&t, n); tx_pon(&t, " bytes\ncrc32: "); tx_hex(&t, deco_crc32(rom, n), 8); tx_pon(&t, "\nsha256: "); tx_sha(&t, rom, n); tx_c(&t, '\n');
        if (ini) tx_pon(&t, "copiadora: 512 bytes delante (codigo/copiadora.asm)\n");
        tx_pon(&t, "mapeador: "); tx_pon(&t, msx_mapeador_nombre(c->mapeador));
        if (c->mapeador == MSX_PLANO) { tx_pon(&t, " (la ROM desde $"); tx_hex(&t, c->base, 4); tx_pon(&t, ")"); } else { tx_pon(&t, " (bancos de "); tx_num(&t, c->U / 1024); tx_pon(&t, " KB)"); }
        tx_c(&t, '\n');
        if (c->cab != NADA) { const uint8_t *h = rom + c->cab; tx_pon(&t, "cabecera: AB en $"); tx_hex(&t, c->cab, 5); tx_pon(&t, "; INIT $"); tx_hex(&t, (uint32_t)(h[2] | h[3] << 8), 4);
                              tx_pon(&t, ", STATEMENT $"); tx_hex(&t, (uint32_t)(h[4] | h[5] << 8), 4); tx_pon(&t, ", DEVICE $"); tx_hex(&t, (uint32_t)(h[6] | h[7] << 8), 4); tx_pon(&t, ", TEXT $"); tx_hex(&t, (uint32_t)(h[8] | h[9] << 8), 4); tx_c(&t, '\n'); }
        else tx_pon(&t, "cabecera: no tiene (AB)\n");
        tx_pon(&t, "modo de v\303\255deo: "); tx_pon(&t, c->modo2 ? "gr\303\241fico II (colores por fila)" : "gr\303\241fico I (colores por cada 8 patrones)"); if (c->texto) tx_pon(&t, "; tambi\303\251n texto"); tx_c(&t, '\n');
        tx_pon(&t, "\n# c\303\263mo se hizo\njugado: con C-BIOS, "); tx_num(&t, CUADROS); tx_pon(&t, " cuadros (30 segundos) con la palanca y el teclado a ratos, y ");
        tx_num(&t, c->cuadros_expl); tx_pon(&t, " explorando por ramas ("); tx_num(&t, c->ramas); tx_pon(&t, " partidas guardadas); ver cobertura.txt\n");
        tx_pon(&t, "ejecutado: "); tx_num(&t, r->ejecutado); tx_pon(&t, " bytes de la ROM\ninstrucciones: "); tx_num(&t, r->instrucciones); tx_pon(&t, "\ndatos: "); tx_num(&t, r->datos); tx_pon(&t, " bytes\n");
        tx_pon(&t, "graficos: "); tx_num(&t, r->graficos); tx_pon(&t, " regiones, "); tx_num(&t, r->tiles_rom); tx_pon(&t, " tiles (de "); tx_num(&t, r->tiles_vistos); tx_pon(&t, " vistos; "); tx_num(&t, r->tiles_fuera); tx_pon(&t, " no est\303\241n tal cual en la ROM)\n");
        tx_pon(&t, "sprites: "); tx_num(&t, r->sprites); tx_pon(&t, "\nfondos: "); tx_num(&t, r->fondos); tx_pon(&t, "\nmusica: "); tx_num(&t, r->musicas); tx_pon(&t, " escenas\n");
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
                           escala(px, W, 4, 4, 172, 129, c->fon[mj].px, 256, 192); }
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
