/* SOMA_779_DECO_SNES: la Super Nintendo en el Deconstructor (ver deco.h), con todo desde el principio (como la NES en el 777 y la
 * Master System en el 778):
 *  1. Se juega solo 30 segundos (1800 cuadros) con pulsaciones de mando a ratos: snes.c avisa de cada instruccion del 65C816 con
 *     su direccion de 24 bits y sus banderas (M y X dicen si los inmediatos son de 8 o de 16 bits: sin ellas no se sabe cuanto
 *     mide una instruccion). Cada 6 cuadros se mira la PPU (los tiles que usan el fondo principal y los sprites, las paletas de
 *     la CGRAM) y cada segundo se guarda la memoria del SPC700 (para los .spc). Luego se explora por ramas, como en el 774.
 *  2. Los tiles vistos (de 4 bits y de 2) y las paletas se buscan en la ROM (tiles/rom_*.png con incpng snes o 2bpp; paletas en
 *     texto con incpal); y las zonas con forma de tiles de 4 bits que no se vieron (parece_).
 *  3. El codigo: un archivo por trozo de 32 KB (codigo/banco_XX.asm) con la direccion de 24 bits en que se ejecuto (LoROM
 *     $808000, HiROM $C00000...). El mapa del cartucho es fijo, asi que cada salto se sabe adonde va. Se sigue desde lo ejecutado
 *     llevando M y X (rep, sep, php/plp), desde los vectores ($FFE4-$FFFE) y por las tablas de saltos (jmp/jsr (tabla,x), el
 *     truco de rts: lda tabla,x / pha / rts, y jmp (puntero) cargado de una tabla).
 *  4. cobertura.txt, trozo a trozo. La suma de la cabecera ($FFDC) se rehace al montar si la original estaba bien. */
#include "deco.h"
#include "deco_int.h"
#include "snes.h"

#define CUADROS   1800
#define CADA      6
#define TV_MAX    8192
#define SPR_MAX   120
#define FON_MAX   16
#define PAL_MAX   64
#define MATCH_MAX (1u << 20)
#define EXPLORA_CUADROS 7200
#define TRAMO     240
#define RAMAS     12
#define QUIETOS   10
#define TABLA_MAX 256
#define UNIDAD    0x8000u
#define NADA      0xFFFFFFFFu
#define TRANSP    0xFFFF00FFu
#define FOTOS_SPC 30
#define SPC_TAM   0x10200u

struct tv { uint8_t b[32]; uint8_t fmt; uint32_t h; int32_t off; };   /* fmt: TEJA_SNES (32 bytes) o TEJA_2BPP (16) */
struct celda { uint16_t x, y; uint32_t tv; uint8_t fl; uint32_t col[16]; uint32_t hash; };
struct vista { uint32_t *px; uint16_t w, h; uint8_t fmt; struct celda *c; uint32_t nc; uint32_t firma; };
struct tabla { uint32_t off, n; uint8_t banco; int menos1; };
struct cap {
    struct snes *s; uint8_t *copia; const uint8_t *rom; uint32_t n;
    uint32_t ini, nu; int mapa;
    uint8_t *ejec, *ini_b, *mx;                                       /* mx, por byte: 1 M8 2 M16 4 X8 8 X16 visto; 16 M8 32 X8 el que vale */
    uint32_t (*cand)[4], (*cuenta)[4];                                /* por trozo: las direcciones en que se ejecuto y cuantas veces */
    struct tv *tv; uint32_t ntv; uint32_t *tvh, tvh_cap;
    struct vista spr[SPR_MAX]; uint32_t nspr;
    struct vista fon[FON_MAX]; uint32_t nfon; uint32_t *fon_ult;
    uint8_t pal[PAL_MAX][512]; uint32_t npal;
    uint8_t *spc; uint32_t nspc, spc_cuadro[FOTOS_SPC];               /* la memoria del SPC700 cada segundo */
    int16_t *wav; uint32_t nwav, capwav;
    int sin_mem;
    uint32_t nejec, ejec_base, cuadros_expl, tramos, tramos_nuevos, ramas;
    uint32_t estaticos, vectores, tablas, entradas, parece_zonas, parece_tejas;
    struct tabla *tab; uint32_t ntab, tab_cap; uint8_t *tabmap;
    uint32_t org[256];
};
static int bit(const uint8_t *m, uint32_t i) { return m[i >> 3] >> (i & 7) & 1; }
static void pon_bit(uint8_t *m, uint32_t i) { m[i >> 3] |= (uint8_t)(1u << (i & 7)); }
static void quita_bit(uint8_t *m, uint32_t i) { m[i >> 3] &= (uint8_t)~(1u << (i & 7)); }
static int trivial(const uint8_t *b, uint32_t n) { for (uint32_t i = 1; i < n; i++) if (b[i] != b[0]) return 0; return 1; }
static const uint32_t *grises16(void) { static uint32_t g[16]; for (int i = 0; i < 16; i++) { uint32_t v = (uint32_t)(255 - i * 255 / 15); g[i] = 0xFF000000u | v << 16 | v << 8 | v; } return g; }
static uint32_t rgb555(uint32_t v) { uint32_t r = v & 31, g = v >> 5 & 31, b = v >> 10 & 31; return 0xFF000000u | (r << 3 | r >> 2) << 16 | (g << 3 | g >> 2) << 8 | (b << 3 | b >> 2); }

/* ---------------------------------------------------------------- donde esta cada cosa */
static uint32_t banco_de(const struct cap *c, uint32_t o) { return (o - c->ini) / UNIDAD; }
static int en_rom(const struct cap *c, uint32_t o) { return o >= c->ini && o < c->n; }
static uint32_t fin_banco(const struct cap *c, uint32_t o) { uint32_t f = c->ini + (banco_de(c, o) + 1) * UNIDAD; return f > c->n ? c->n : f; }
static uint32_t dir_de(const struct cap *c, uint32_t o) { return c->org[banco_de(c, o)] + ((o - c->ini) & (UNIDAD - 1)); }
/* el mapa del cartucho es fijo: el de la consola (snes.c) dice que byte de la ROM hay en cada direccion de 24 bits */
static uint32_t off_de(const struct cap *c, uint32_t a)
{
    uint32_t p = snes_rom_dir(c->s, a & 0xFFFFFF);
    return p == NADA || c->ini + p >= c->n ? NADA : c->ini + p;
}
static uint32_t org_defecto(const struct cap *c, uint32_t u, int rapido)
{
    uint32_t r = u * UNIDAD;
    if (c->mapa == 0) { uint32_t b = u & 0x7F; if (rapido || b >= 0x7E) b |= 0x80; return b << 16 | 0x8000; }
    if (c->mapa == 2 && r >= 0x400000) return (0x40 + ((r - 0x400000) >> 16)) << 16 | (r & 0x8000);
    return (0xC0 + ((r >> 16) & 0x3F)) << 16 | (r & 0x8000);
}

/* ---------------------------------------------------------------- jugar */
static void traza_pc(void *ctx, uint32_t pc, uint8_t p, uint8_t e)
{
    struct cap *c = (struct cap *)ctx;
    uint32_t r = snes_rom_dir(c->s, pc);
    if (r == NADA) return;
    uint32_t o = c->ini + r, u = r / UNIDAD;
    if (o >= c->n) return;
    int m8 = e || (p & 0x20), x8 = e || (p & 0x10);
    c->mx[o] |= (uint8_t)((m8 ? 1 : 2) | (x8 ? 4 : 8));
    if (u < c->nu) {
        uint32_t base = pc - (r & (UNIDAD - 1)); int k = 0;
        for (; k < 4; k++) if (c->cand[u][k] == base + 1 || !c->cand[u][k]) break;
        if (k < 4) { c->cand[u][k] = base + 1; if (c->cuenta[u][k] < 0xFFFFFFF0u) c->cuenta[u][k]++; }
    }
    if (!bit(c->ini_b, o)) {
        pon_bit(c->ini_b, o); c->nejec++;
        int l = m816_largo(c->rom + o, c->n - o, m8, x8); if (l < 1) l = 1;
        for (int k = 0; k < l && o + (uint32_t)k < c->n; k++) pon_bit(c->ejec, o + (uint32_t)k);
    }
}
static uint16_t mando(uint32_t f)
{
    if (f < 90) return 0;
    uint32_t k = f - 90; uint16_t b = 0;
    if ((k < 900 && k % 100 < 5) || k % 400 < 5) b |= SN_START;
    if (k > 200 && k % 37 < 4) b |= SN_B;
    if (k > 300 && k % 53 < 3) b |= SN_A;
    if (k > 400 && k % 71 < 3) b |= SN_Y;
    if (k > 100 && k < 160 && k % 20 < 4) b |= SN_A;
    if (k > 240) { uint32_t m = (k / 30) % 8; b |= (uint16_t)(m < 4 ? SN_DCHA : m == 4 ? SN_IZQ : m == 5 ? SN_ARRIBA : m == 6 ? SN_ABAJO : 0); }
    return b;
}
static uint32_t tv_hash(const uint8_t *b, int fmt) { return fnv(b, teja_bytes(fmt)) ^ (uint32_t)fmt * 0x9E3779B1u; }
static int32_t tv_pon(struct cap *c, const uint8_t *b, int fmt)
{
    uint32_t tb = teja_bytes(fmt), h = tv_hash(b, fmt), i = h & (c->tvh_cap - 1);
    while (c->tvh[i]) { struct tv *t = &c->tv[c->tvh[i] - 1]; int ig = t->fmt == fmt; for (uint32_t k = 0; ig && k < tb; k++) if (t->b[k] != b[k]) ig = 0; if (ig) return (int32_t)(c->tvh[i] - 1); i = (i + 1) & (c->tvh_cap - 1); }
    if (c->ntv >= TV_MAX) return -1;
    struct tv *t = &c->tv[c->ntv]; dzero(t->b, 32); dmov(t->b, b, tb); t->fmt = (uint8_t)fmt; t->h = h; t->off = -1;
    c->tvh[i] = ++c->ntv;
    return (int32_t)(c->ntv - 1);
}
static void dibuja(uint32_t *px, uint32_t w, uint32_t h, int32_t x0, int32_t y0, const uint8_t *tb, int fmt, int fl, const uint32_t *col, int transp)
{
    uint8_t idx[64]; teja_lee(fmt, tb, idx);
    for (int y = 0; y < 8; y++) for (int x = 0; x < 8; x++) {
        int32_t xx = x0 + x, yy = y0 + y;
        if (xx < 0 || yy < 0 || (uint32_t)xx >= w || (uint32_t)yy >= h) continue;
        uint8_t v = idx[(fl & 2 ? 7 - y : y) * 8 + (fl & 1 ? 7 - x : x)];
        if (transp && !v) continue;
        px[(uint32_t)yy * w + (uint32_t)xx] = col[v];
    }
}
static int reversible(const uint8_t *tb, int fmt, const uint32_t *col)
{
    uint8_t idx[64]; teja_lee(fmt, tb, idx); int nc = teja_colores(fmt);
    for (int i = 0; i < 64; i++) if (color_cerca(col[idx[i]], col, nc) != idx[i]) return 0;
    return 1;
}
static uint32_t celda_hash(const uint32_t *px, uint32_t w, uint32_t x0, uint32_t y0, const uint32_t *col, int nc)
{
    uint8_t idx[64];
    for (int y = 0; y < 8; y++) for (int x = 0; x < 8; x++) idx[y * 8 + x] = (uint8_t)color_cerca(px[(y0 + (uint32_t)y) * w + x0 + (uint32_t)x], col, nc);
    return fnv(idx, 64);
}
static uint32_t cg(const struct snes *s, uint32_t i) { return rgb555((uint32_t)(s->ppu.cgram[(i & 255) * 2] | (s->ppu.cgram[(i & 255) * 2 + 1] & 0x7F) << 8)); }
/* los bits por pixel de cada fondo en cada modo (0: no es de tiles normales) */
static int bpp_de(int modo, int capa)
{
    static const uint8_t B[8][4] = { { 2, 2, 2, 2 }, { 4, 4, 2, 0 }, { 4, 4, 0, 0 }, { 8, 4, 0, 0 }, { 8, 2, 0, 0 }, { 4, 2, 0, 0 }, { 4, 0, 0, 0 }, { 0, 0, 0, 0 } };
    return B[modo & 7][capa & 3];
}
static void foto_sprites(struct cap *c)
{
    struct snes *s = c->s; const struct snes_ppu *v = &s->ppu;
    static const uint8_t TAM[8][2] = { { 8, 16 }, { 8, 32 }, { 8, 64 }, { 16, 32 }, { 16, 64 }, { 32, 64 }, { 16, 32 }, { 16, 32 } };
    uint32_t base = (uint32_t)(v->obsel & 7) << 14, ns = (((uint32_t)(v->obsel >> 3) & 3) + 1) << 13;
    int n = 0, x[128], y[128], ta[128], grupo[128], id[128];
    for (int i = 0; i < 128; i++) {
        const uint8_t *e = v->oam + i * 4; uint8_t hi = (uint8_t)(v->oam[512 + i / 4] >> ((i & 3) * 2));
        int t = TAM[v->obsel >> 5][hi >> 1 & 1], xx = e[0] | (hi & 1) << 8, yy = e[1];
        if (xx >= 256) xx -= 512;
        if (yy >= 224) yy -= 256;
        if (xx <= -t || xx >= 256 || yy <= -t || yy >= 224) continue;
        x[n] = xx; y[n] = yy; ta[n] = t; grupo[n] = n; id[n] = i; n++;
    }
    for (int i = 0; i < n; i++) for (int j = i + 1; j < n; j++) if (x[i] <= x[j] + ta[j] && x[j] <= x[i] + ta[i] && y[i] <= y[j] + ta[j] && y[j] <= y[i] + ta[i]) {
        int a = grupo[i], b = grupo[j]; if (a == b) continue;
        for (int k = 0; k < n; k++) if (grupo[k] == b) grupo[k] = a;
    }
    for (int gr = 0; gr < n && c->nspr < SPR_MAX; gr++) {
        int x0 = 9999, y0 = 9999, x1 = -9999, y1 = -9999, k = 0;
        for (int i = 0; i < n; i++) if (grupo[i] == gr) { k += (ta[i] / 8) * (ta[i] / 8); if (x[i] < x0) x0 = x[i]; if (y[i] < y0) y0 = y[i]; if (x[i] + ta[i] > x1) x1 = x[i] + ta[i]; if (y[i] + ta[i] > y1) y1 = y[i] + ta[i]; }
        if (!k || x1 - x0 > 96 || y1 - y0 > 96) continue;
        uint32_t w = (uint32_t)(x1 - x0), h = (uint32_t)(y1 - y0);
        uint32_t *px = (uint32_t *)deco_alloc(w * h * 4); struct celda *ce = (struct celda *)deco_alloc((uint32_t)k * (uint32_t)sizeof *ce);
        if (!px || !ce) { if (px) deco_free(px); if (ce) deco_free(ce); c->sin_mem = 1; return; }
        for (uint32_t q = 0; q < w * h; q++) px[q] = TRANSP;
        uint32_t nc = 0;
        for (int i = n - 1; i >= 0; i--) {
            if (grupo[i] != gr) continue;
            const uint8_t *e = v->oam + id[i] * 4;
            uint32_t col[16]; for (int z = 0; z < 16; z++) col[z] = cg(s, 128 + (uint32_t)((e[3] >> 1) & 7) * 16 + (uint32_t)z);
            col[0] = TRANSP;
            int fl = (e[3] >> 6 & 1) | (e[3] >> 7 & 1) << 1, t8 = ta[i] / 8;
            for (int r = 0; r < t8; r++) for (int q = 0; q < t8; q++) {
                uint32_t tile = ((e[2] & 0xF0u) + (((uint32_t)e[2] + (uint32_t)q) & 0x0F) + (uint32_t)r * 16) & 0xFF;
                const uint8_t *tb = v->vram + ((base + (e[3] & 1 ? ns : 0) + tile * 32) & 0xFFE0);
                int cx = (fl & 1 ? t8 - 1 - q : q) * 8 + x[i] - x0, cy = (fl & 2 ? t8 - 1 - r : r) * 8 + y[i] - y0;
                dibuja(px, w, h, cx, cy, tb, TEJA_SNES, fl, col, 1);
                if (!trivial(tb, 32) && reversible(tb, TEJA_SNES, col)) { int32_t t = tv_pon(c, tb, TEJA_SNES); if (t >= 0) { struct celda *qq = &ce[nc++]; qq->x = (uint16_t)cx; qq->y = (uint16_t)cy; qq->tv = (uint32_t)t; qq->fl = (uint8_t)fl; dmov(qq->col, col, 64); } }
            }
        }
        uint32_t buenas = 0;
        for (uint32_t q = 0; q < nc; q++) if (ce[q].x + 8u <= w && ce[q].y + 8u <= h) { ce[buenas] = ce[q]; ce[buenas].hash = celda_hash(px, w, ce[q].x, ce[q].y, ce[q].col, 16); buenas++; }
        nc = buenas;
        uint32_t firma = fnv((const uint8_t *)px, w * h * 4) ^ w * 131 ^ h;
        int repe = 0; for (uint32_t q = 0; q < c->nspr; q++) if (c->spr[q].firma == firma && c->spr[q].w == w && c->spr[q].h == h) { repe = 1; break; }
        if (repe || !nc) { deco_free(px); deco_free(ce); continue; }
        struct vista *vv = &c->spr[c->nspr++]; vv->px = px; vv->w = (uint16_t)w; vv->h = (uint16_t)h; vv->fmt = TEJA_SNES; vv->c = ce; vv->nc = nc; vv->firma = firma;
    }
}
static void foto(struct cap *c)
{
    struct snes *s = c->s; const struct snes_ppu *v = &s->ppu;
    if (!trivial(v->cgram, 512)) { uint32_t j = 0; for (; j < c->npal; j++) { int ig = 1; for (uint32_t x = 0; x < 512; x++) if (c->pal[j][x] != v->cgram[x]) { ig = 0; break; } if (ig) break; }
                                   if (j == c->npal && c->npal < PAL_MAX) dmov(c->pal[c->npal++], v->cgram, 512); }
    if (v->inidisp & 0x80) return;                                     /* la pantalla apagada */
    if (c->nspr < SPR_MAX && (v->tm & 0x10)) foto_sprites(c);
    if (c->sin_mem) return;
    /* el fondo: la primera capa de tiles normales (8x8) que se ve, en sus 32x28 celdas */
    int modo = v->bgmode & 7, capa = -1;
    for (int l = 0; l < 4 && capa < 0; l++) { int b = bpp_de(modo, l); if ((v->tm >> l & 1) && (b == 2 || b == 4) && !(v->bgmode >> (4 + l) & 1)) capa = l; }
    if (capa < 0) return;
    int bpp = bpp_de(modo, capa), fmt = bpp == 4 ? TEJA_SNES : TEJA_2BPP; uint32_t tb_n = teja_bytes(fmt);
    uint32_t mapa_b = (uint32_t)(v->bgsc[capa] & 0xFC) << 9, ancho64 = v->bgsc[capa] & 1, alto64 = v->bgsc[capa] >> 1 & 1;
    uint32_t chr = (uint32_t)((v->bgnba[capa >> 1] >> ((capa & 1) * 4)) & 15) << 13;
    uint32_t tx0 = v->hofs[capa] >> 3 & 63, ty0 = v->vofs[capa] >> 3 & 63, ent[896], cambia = 0;
    for (uint32_t i = 0; i < 896; i++) {
        uint32_t tx = (tx0 + i % 32) & (ancho64 ? 63 : 31), ty = (ty0 + i / 32) & (alto64 ? 63 : 31);
        uint32_t a = mapa_b + ((ty & 31) * 32 + (tx & 31)) * 2 + (tx >= 32 ? 0x800u : 0u) + (ty >= 32 ? (ancho64 ? 0x1000u : 0x800u) : 0u);
        ent[i] = (uint32_t)(v->vram[a & 0xFFFF] | v->vram[(a + 1) & 0xFFFF] << 8) | (uint32_t)capa << 16;
        if (c->fon_ult[i] != ent[i]) cambia++;
    }
    if ((c->nfon == 0 || cambia > 200) && c->nfon < FON_MAX) {
        uint32_t *px = (uint32_t *)deco_alloc(256 * 224 * 4); struct celda *ce = (struct celda *)deco_alloc(896 * (uint32_t)sizeof *ce);
        if (!px || !ce) { if (px) deco_free(px); if (ce) deco_free(ce); c->sin_mem = 1; return; }
        uint32_t nc = 0;
        for (uint32_t i = 0; i < 896; i++) {
            uint32_t w = ent[i] & 0xFFFF, ti = w & 0x3FF, pl = w >> 10 & 7; int fl = (int)(w >> 14 & 1) | (int)(w >> 15 & 1) << 1;
            uint32_t col[16], pb = bpp == 4 ? pl * 16 : (modo == 0 ? (uint32_t)capa * 32 : 0) + pl * 4;
            for (int z = 0; z < 16; z++) col[z] = cg(s, pb + (uint32_t)(z & (bpp == 4 ? 15 : 3)));
            const uint8_t *tb = v->vram + ((chr + ti * tb_n) & (0x10000 - tb_n));
            uint32_t cx = (i % 32) * 8, cy = (i / 32) * 8;
            dibuja(px, 256, 224, (int32_t)cx, (int32_t)cy, tb, fmt, fl, col, 0);
            if (!trivial(tb, tb_n) && reversible(tb, fmt, col)) { int32_t t = tv_pon(c, tb, fmt); if (t >= 0) { struct celda *q = &ce[nc++]; q->x = (uint16_t)cx; q->y = (uint16_t)cy; q->tv = (uint32_t)t; q->fl = (uint8_t)fl; dmov(q->col, col, 64); } }
        }
        if (nc < 4) { deco_free(px); deco_free(ce); return; }
        for (uint32_t q = 0; q < nc; q++) ce[q].hash = celda_hash(px, 256, ce[q].x, ce[q].y, ce[q].col, teja_colores(fmt));
        struct vista *vv = &c->fon[c->nfon++]; vv->px = px; vv->w = 256; vv->h = 224; vv->fmt = (uint8_t)fmt; vv->c = ce; vv->nc = nc; vv->firma = 0;
        for (uint32_t i = 0; i < 896; i++) c->fon_ult[i] = ent[i];
    }
}
/* la memoria del SPC700 como un archivo .spc (se oye en los reproductores de musica de Super Nintendo) */
static void foto_spc(struct cap *c, uint32_t cuadro)
{
    if (c->nspc >= FOTOS_SPC || !c->spc) return;
    const struct snes_apu *a = &c->s->apu; uint8_t *d = c->spc + c->nspc * SPC_TAM;
    dzero(d, SPC_TAM);
    const char *cab = "SNES-SPC700 Sound File Data v0.30";
    for (int i = 0; cab[i]; i++) d[i] = (uint8_t)cab[i];
    d[0x21] = 26; d[0x22] = 26; d[0x23] = 27; d[0x24] = 30;
    d[0x25] = (uint8_t)a->cpu.pc; d[0x26] = (uint8_t)(a->cpu.pc >> 8); d[0x27] = a->cpu.a; d[0x28] = a->cpu.x; d[0x29] = a->cpu.y; d[0x2A] = a->cpu.psw; d[0x2B] = a->cpu.sp;
    dmov(d + 0x100, a->ram, 0x10000);
    d[0x100 + 0xF1] = a->control; d[0x100 + 0xF2] = a->dsp_dir;
    for (int i = 0; i < 4; i++) d[0x100 + 0xF4 + i] = a->puerto_in[i];
    for (int i = 0; i < 3; i++) { d[0x100 + 0xFA + i] = a->t_obj[i]; d[0x100 + 0xFD + i] = a->t_cont[i]; }
    dmov(d + 0x10100, a->dsp, 128);
    dmov(d + 0x101C0, a->ram + 0xFFC0, 64);
    c->spc_cuadro[c->nspc++] = cuadro;
}
static void un_cuadro(struct cap *c, uint16_t botones) { c->s->botones[0] = botones; snes_cuadro(c->s); }
static uint32_t azar(uint32_t *s) { uint32_t x = *s; x ^= x << 13; x ^= x >> 17; x ^= x << 5; return *s = x ? x : 0x2545F491u; }
static const uint16_t COMBOS[] = { 0, SN_B, SN_A, SN_Y, SN_X, SN_START, SN_DCHA, SN_IZQ, SN_ARRIBA, SN_ABAJO, SN_DCHA | SN_B, SN_IZQ | SN_B, SN_DCHA | SN_Y,
                                   SN_ARRIBA | SN_A, SN_ABAJO | SN_A, SN_L, SN_R, SN_B | SN_A, SN_B, SN_DCHA, SN_A };
static int explora(struct cap *c, const struct deco_es *es)
{
    struct snes *s = c->s;
    uint32_t tam = snes_estado_tam();
    uint8_t *est[RAMAS]; uint32_t pts[RAMAS], usos[RAMAS]; int k_n = 0;
    est[0] = (uint8_t *)deco_alloc(tam); uint8_t *hall = (uint8_t *)deco_alloc(tam);
    if (!est[0] || !hall) { if (est[0]) deco_free(est[0]); if (hall) deco_free(hall); return 0; }
    if (!snes_estado_guarda(s, est[0], tam)) { deco_free(est[0]); deco_free(hall); return 0; }
    pts[0] = 1; usos[0] = 0; k_n = 1;
    int ult = 0;
    uint32_t sem = 0x9E3779B9u ^ c->n ^ (uint32_t)c->rom[c->n / 2] << 8 ^ c->rom[c->n - 1], quietos = 0;
    int16_t tmp[2048];
    while (c->cuadros_expl + TRAMO <= EXPLORA_CUADROS && quietos < QUIETOS) {
        if (es->cancela && es->cancela(es->ctx)) { for (int i = 0; i < k_n; i++) deco_free(est[i]); deco_free(hall); return DECO_E_CANCELA; }
        if (es->fase) es->fase(es->ctx, DECO_F_JUEGA, (int)((CUADROS + c->cuadros_expl) * 100 / (CUADROS + EXPLORA_CUADROS)));
        int k = 0;
        for (int i = 1; i < k_n; i++) if ((uint64_t)pts[i] * (usos[k] + 1) > (uint64_t)pts[k] * (usos[i] + 1)) k = i;
        if (c->tramos & 1) k = ult;
        if (snes_estado_carga(s, est[k], tam)) break;
        usos[k]++;
        uint32_t antes = c->nejec, visto = c->nejec, dura = 0; uint16_t bot = 0; int hay = 0;
        for (uint32_t f = 0; f < TRAMO; f++) {
            if (!dura) { uint32_t r = azar(&sem); dura = 4 + r % 28; bot = COMBOS[(r >> 8) % (sizeof COMBOS / sizeof COMBOS[0])]; }
            dura--;
            un_cuadro(c, bot);
            while (snes_saca(s, tmp, 1024) > 0) { }
            if ((c->cuadros_expl + f) % 12 == 0) foto(c);
            if (c->sin_mem) { for (int i = 0; i < k_n; i++) deco_free(est[i]); deco_free(hall); return DECO_E_MEMORIA; }
            if (c->nejec != visto) { visto = c->nejec; hay = snes_estado_guarda(s, hall, tam) != 0; }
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
    struct snes *s = c->s;
    if (snes_carga(s, c->copia, c->n, -1)) return DECO_E_ROM;
    s->destino = 0;                                                    /* sin pintar: lo que se mira esta en la VRAM (y va 10 veces mas rapido) */
    snes_pon_salida(s, 44100);
    s->deco_traza = traza_pc; s->deco_ctx = c;
    int16_t tmp[4096];
    for (uint32_t f = 0; f < CUADROS; f++) {
        if (es->cancela && es->cancela(es->ctx)) return DECO_E_CANCELA;
        if (es->fase && f % 60 == 0) es->fase(es->ctx, DECO_F_JUEGA, (int)(f * 100 / (CUADROS + EXPLORA_CUADROS)));
        if (f % 60 == 0) foto_spc(c, f);
        un_cuadro(c, mando(f));
        for (;;) {
            int k = snes_saca(s, tmp, 2048); if (k <= 0) break;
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
    s->deco_traza = 0;
    return x;
}
static void pon_orgs(struct cap *c)
{
    uint32_t rap = 0, len = 0;
    for (uint32_t u = 0; u < c->nu; u++) for (int k = 0; k < 4; k++) if (c->cand[u][k]) { if ((c->cand[u][k] - 1) & 0x800000) rap += c->cuenta[u][k]; else len += c->cuenta[u][k]; }
    for (uint32_t u = 0; u < c->nu && u < 256; u++) {
        int mejor = -1; uint32_t mx = 0;
        for (int k = 0; k < 4; k++) if (c->cand[u][k] && c->cuenta[u][k] > mx) { mx = c->cuenta[u][k]; mejor = k; }
        uint32_t o = mejor >= 0 ? c->cand[u][mejor] - 1 : org_defecto(c, u, rap > len);
        if (off_de(c, o) != c->ini + u * UNIDAD) o = org_defecto(c, u, rap > len);   /* tiene que llevar a su sitio */
        c->org[u] = o;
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
/* los tiles vistos de un formato, en la ROM (primero los de 4 bits: los de 2 son la mitad de uno de 4) */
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
    for (uint32_t i = 0; i < nm && nr < maxr; ) {
        uint32_t ini = m[i].off, fin = ini + tb, cuantos = 1, j = i + 1;
        if (ejecutado(c, ini, tb) || solapa(rg, nr, ini, tb)) { i++; continue; }
        while (j < nm) {
            uint32_t o = m[j].off;
            if (o < fin) { j++; continue; }
            if ((o - ini) % tb || o - fin > 8 * tb || banco_de(c, o + tb - 1) != banco_de(c, ini) || ejecutado(c, fin, o + tb - fin) || solapa(rg, nr, fin, o + tb - fin)) break;
            fin = o + tb; cuantos++; j++;
        }
        if (cuantos >= 2 && banco_de(c, fin - 1) == banco_de(c, ini)) {
            struct region *r = &rg[nr++]; r->off = ini; r->len = fin - ini; r->tipo = RG_GRAF; r->fmt = fmt; r->ntejas = r->len / tb;
            nombre_off(r->archivo, sizeof r->archivo, fmt == TEJA_SNES ? "tiles/rom_" : "tiles/rom2_", ini, ".png");
            for (uint32_t k = i; k < j; k++) if (m[k].off >= ini && m[k].off < fin && (m[k].off - ini) % tb == 0 && c->tv[m[k].tv].off < 0) c->tv[m[k].tv].off = (int32_t)m[k].off;
        }
        i = j;
    }
    deco_free(m);
    return nr;
}
/* las paletas vistas (de 16 colores) que estan tal cual en la ROM */
static uint32_t busca_paletas(struct cap *c, struct region *rg, uint32_t nr, uint32_t maxr)
{
    uint32_t np = 0; uint8_t (*p)[32] = (uint8_t (*)[32])deco_alloc(c->npal * 16 * 32 + 32);
    if (!p) return nr;
    for (uint32_t k = 0; k < c->npal; k++) for (uint32_t s = 0; s < 16; s++) {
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
    /* las que van seguidas, juntas */
    orden_rg(rg, nr);
    uint32_t k = 0;
    for (uint32_t i = 0; i < nr; i++) {
        if (k && rg[i].tipo == RG_PAL && rg[k - 1].tipo == RG_PAL && rg[k - 1].off + rg[k - 1].len == rg[i].off && banco_de(c, rg[k - 1].off) == banco_de(c, rg[i].off) && rg[k - 1].len < 512) { rg[k - 1].len += rg[i].len; continue; }
        rg[k++] = rg[i];
    }
    return k;
}

/* ---------------------------------------------------------------- seguir el codigo */
/* el estado de M y X que se lleva al seguir el codigo: 0 de 16 bits, 1 de 8, 2 no se sabe */
#define EST(m, x) ((uint32_t)(m) | (uint32_t)(x) << 2)
#define EST_M(e) ((int)((e) & 3))
#define EST_X(e) ((int)((e) >> 2 & 3))
static int vale_op(uint8_t op) { return op != 0x00 && op != 0x02 && op != 0x42 && op != 0xDB; }   /* brk, cop, wdm y stp: casi siempre datos */
static int instr_ok(const struct cap *c, uint32_t o, int m8, int x8, uint32_t *d, int *fl)
{
    if (!en_rom(c, o)) return 0;
    uint32_t fin = fin_banco(c, o);
    char t[64]; uint8_t b[8]; const char *e = 0; uint32_t dd = NADA; int ff = 0;
    int l = m816_dis(c->rom + o, fin - o, dir_de(c, o), m8, x8, t, sizeof t, 0, 0, &dd, &ff);
    if (!l) return 0;
    int k = m816_ensambla(t, dir_de(c, o), 0, 0, b, &e);
    if (k != l || e) return 0;
    for (int i = 0; i < l; i++) if (b[i] != c->rom[o + (uint32_t)i]) return 0;
    if (d) *d = dd;
    if (fl) *fl = ff;
    return l;
}
/* las banderas con que va una instruccion: las que tenia al ejecutarse o las que se le pusieron al seguir el codigo */
static void banderas(const struct cap *c, uint32_t o, int *m8, int *x8)
{
    uint8_t v = c->mx[o];
    if (v & 0x0F) { *m8 = !(v & 2); *x8 = !(v & 8); }
    else { *m8 = v >> 4 & 1; *x8 = v >> 5 & 1; }
}
struct mc { struct cap *c; uint8_t *codigo, *dentro, *etiq, *en_rg, *mirado; uint32_t *pila, np, cap, pasos; };
static void empuja(struct mc *q, uint32_t t, uint32_t est) { if (q->np < q->cap && en_rom(q->c, t) && !bit(q->mirado, t)) { q->pila[q->np++] = t; q->pila[q->np++] = est; } }
static int destino_ok(struct mc *q, uint32_t t, uint32_t est)
{
    struct cap *c = q->c;
    if (t == NADA || !en_rom(c, t) || bit(q->en_rg, t) || bit(c->tabmap, t) || bit(q->dentro, t)) return 0;
    if (bit(q->codigo, t) || bit(c->ini_b, t)) return 1;
    if (!vale_op(c->rom[t]) || c->rom[t] == 0xFF) return 0;
    uint32_t o = t;
    for (int k = 0; k < 3; k++) {
        int m8 = EST_M(est) != 0, x8 = EST_X(est) != 0;
        uint32_t d; int fl; int l = instr_ok(c, o, m8, x8, &d, &fl); if (!l || !vale_op(c->rom[o])) return 0;
        if (fl == DECO_FL_SALTO || fl == DECO_FL_FIN) return 1;
        o += (uint32_t)l; if (!en_rom(c, o)) return 0;
    }
    return 1;
}
static void apunta_tabla(struct cap *c, uint32_t off, uint32_t n, uint8_t banco, int menos1)
{
    if (c->ntab >= c->tab_cap) {
        uint32_t nc = c->tab_cap ? c->tab_cap * 2 : 64; struct tabla *t = (struct tabla *)deco_alloc(nc * (uint32_t)sizeof *t);
        if (!t) return;
        if (c->tab) { dmov(t, c->tab, c->ntab * (uint32_t)sizeof *t); deco_free(c->tab); }
        c->tab = t; c->tab_cap = nc;
    }
    struct tabla *t = &c->tab[c->ntab++]; t->off = off; t->n = n; t->banco = banco; t->menos1 = menos1;
    for (uint32_t i = 0; i < n * 2; i++) pon_bit(c->tabmap, off + i);
}
/* una tabla de direcciones de 16 bits en s0, que llevan al banco del programa (banco) */
static uint32_t lee_tabla(struct mc *q, uint32_t s0, uint8_t banco, int menos1, uint32_t minimo, uint32_t est)
{
    struct cap *c = q->c; uint32_t k = 0, s = s0, menor = NADA;
    if (!en_rom(c, s0)) return 0;
    for (; k < TABLA_MAX && s + 2 <= fin_banco(c, s0) && s < menor; k++, s += 2) {
        if (bit(q->en_rg, s) || bit(q->en_rg, s + 1) || bit(c->ini_b, s) || bit(c->ini_b, s + 1) || bit(q->codigo, s) || bit(q->codigo, s + 1) || bit(q->dentro, s) || bit(c->tabmap, s) || bit(c->tabmap, s + 1)) break;
        uint32_t d = (uint32_t)banco << 16 | (uint16_t)((c->rom[s] | c->rom[s + 1] << 8) + (menos1 ? 1 : 0));
        uint32_t t = off_de(c, d);
        if (!destino_ok(q, t, est) || (t >= s0 && t < s + 2) || (dir_de(c, t) & 0xFFFF) != (d & 0xFFFF)) break;   /* dw lleva 16 bits */
        if (t > s0 && t < menor) menor = t;
    }
    if (k < minimo) return 0;
    apunta_tabla(c, s0, k, banco, menos1);
    for (uint32_t i = 0; i < k; i++) {
        uint32_t e = s0 + i * 2, t = off_de(c, (uint32_t)banco << 16 | (uint16_t)((c->rom[e] | c->rom[e + 1] << 8) + (menos1 ? 1 : 0)));
        pon_bit(q->etiq, t); empuja(q, t, est);
    }
    c->entradas += k; c->tablas++;
    return k;
}
static void traza(struct mc *q, uint32_t o, uint32_t est)
{
    struct cap *c = q->c;
    uint32_t tabla = NADA, guardado[8]; int edad = 99, pha = 0, sta_edad = 99, ng = 0; uint32_t sta_dir = NADA;
    for (int k = 0; k < 4096 && q->pasos < 8000000; k++, q->pasos++) {
        if (!en_rom(c, o) || bit(q->dentro, o) || bit(c->tabmap, o) || (k && bit(q->mirado, o))) break;
        int m8, x8, ej = bit(c->ini_b, o) != 0;
        uint8_t op = c->rom[o];
        if (ej) banderas(c, o, &m8, &x8);
        else {
            if (!vale_op(op)) break;
            int nec_m = (op & 0x1F) == 0x09;                                              /* ora/and/eor/adc/bit/lda/cmp/sbc # */
            int nec_x = op == 0xA0 || op == 0xA2 || op == 0xC0 || op == 0xE0;            /* ldy/ldx/cpy/cpx # */
            if ((nec_m && EST_M(est) == 2) || (nec_x && EST_X(est) == 2)) break;         /* no se sabe cuanto mide */
            m8 = EST_M(est) != 0; x8 = EST_X(est) != 0;
        }
        uint32_t d = NADA; int fl = 0;
        int l = instr_ok(c, o, m8, x8, &d, &fl);
        if (!l) break;
        int choca = 0; for (int x = 0; x < l; x++) if (bit(q->en_rg, o + (uint32_t)x) || bit(c->tabmap, o + (uint32_t)x) || (x && bit(q->codigo, o + (uint32_t)x))) choca = 1;
        if (choca) break;
        if (!ej) { if (!bit(q->codigo, o)) c->estaticos++; c->mx[o] = (uint8_t)((c->mx[o] & 0x0F) | (m8 ? 16 : 0) | (x8 ? 32 : 0)); }
        pon_bit(q->codigo, o); pon_bit(q->mirado, o);
        for (int x = 1; x < l; x++) pon_bit(q->dentro, o + (uint32_t)x);
        /* las banderas que siguen */
        uint32_t m = (uint32_t)m8, xx = (uint32_t)x8;
        if (op == 0xC2) { if (c->rom[o + 1] & 0x20) m = 0; if (c->rom[o + 1] & 0x10) xx = 0; }
        if (op == 0xE2) { if (c->rom[o + 1] & 0x20) m = 1; if (c->rom[o + 1] & 0x10) xx = 1; }
        if (op == 0x08 && ng < 8) guardado[ng++] = EST(m, xx);
        if (op == 0x28) { if (ng) { uint32_t g = guardado[--ng]; m = (uint32_t)EST_M(g); xx = (uint32_t)EST_X(g); } else { m = 2; xx = 2; } }
        if (op == 0xFB) { m = 1; xx = 1; }
        est = EST(m, xx);
        uint8_t pb = (uint8_t)(dir_de(c, o) >> 16);
        /* tablas: lda tabla,x (16 bits) ... pha / rts, o sta puntero / jmp (puntero) */
        if ((op == 0xBD || op == 0xB9) && !m8) { tabla = (uint32_t)(c->rom[o + 1] | c->rom[o + 2] << 8); edad = 0; pha = 0; sta_dir = NADA; }
        else edad++;
        if (op == 0x48 && edad <= 3) pha = 1;
        if ((op == 0x8D || op == 0x85) && edad <= 3) { sta_dir = op == 0x85 ? c->rom[o + 1] : (uint32_t)(c->rom[o + 1] | c->rom[o + 2] << 8); sta_edad = 0; } else sta_edad++;
        if (op == 0x60 && pha && edad <= 4 && tabla != NADA) { lee_tabla(q, off_de(c, (uint32_t)pb << 16 | tabla), pb, 1, 2, est); tabla = NADA; }
        if (op == 0x6C && sta_dir != NADA && sta_edad <= 6 && (uint32_t)(c->rom[o + 1] | c->rom[o + 2] << 8) == sta_dir && tabla != NADA) { lee_tabla(q, off_de(c, (uint32_t)pb << 16 | tabla), pb, 0, 2, est); tabla = NADA; }
        if (op == 0x7C || op == 0xFC) lee_tabla(q, off_de(c, (uint32_t)pb << 16 | (uint32_t)(c->rom[o + 1] | c->rom[o + 2] << 8)), pb, 0, 1, est);
        if ((fl == DECO_FL_SALTO || fl == DECO_FL_SI || fl == DECO_FL_LLAMA) && d != NADA) {
            uint32_t t = off_de(c, d);
            if (t != NADA && en_rom(c, t)) { pon_bit(q->etiq, t); empuja(q, t, est); }
        }
        if (fl == DECO_FL_SALTO || fl == DECO_FL_FIN) break;
        o += (uint32_t)l;
        if (o >= c->n || banco_de(c, o) != banco_de(c, o - 1)) break;
    }
}
static void vacia(struct mc *q) { while (q->np >= 2) { uint32_t e = q->pila[--q->np], t = q->pila[--q->np]; if (!bit(q->mirado, t)) traza(q, t, e); } }
static void marca_codigo(struct cap *c, const struct region *rg, uint32_t nr, uint8_t *codigo, uint8_t *etiq)
{
    uint32_t nb = c->n / 8 + 1;
    struct mc q; dzero(&q, sizeof q); q.c = c; q.codigo = codigo; q.dentro = codigo + nb; q.etiq = etiq; q.cap = 131072;
    q.en_rg = (uint8_t *)deco_alloc(nb); q.mirado = (uint8_t *)deco_alloc(nb);
    q.pila = (uint32_t *)deco_alloc(q.cap * 4);
    if (!c->tabmap) c->tabmap = (uint8_t *)deco_alloc(nb);
    c->estaticos = c->vectores = c->tablas = c->entradas = 0; c->ntab = 0;
    for (uint32_t o = c->ini; o < c->n; o++) c->mx[o] &= 0x0F;
    if (q.en_rg && q.mirado && q.pila && c->tabmap) {
        dzero(q.en_rg, nb); dzero(q.mirado, nb); dzero(c->tabmap, nb);
        for (uint32_t i = 0; i < nr; i++) for (uint32_t k = 0; k < rg[i].len; k++) pon_bit(q.en_rg, rg[i].off + k);
        /* lo ejecutado primero, tal cual (con las banderas que tenia): lo que se siga despues no lo pisa */
        for (uint32_t o = c->ini; o < c->n; o++) {
            if (!bit(c->ini_b, o) || bit(q.dentro, o) || bit(q.en_rg, o)) continue;
            int m8, x8; banderas(c, o, &m8, &x8);
            int l = instr_ok(c, o, m8, x8, 0, 0); if (!l) continue;
            int choca = 0; for (int x = 0; x < l; x++) if (bit(q.en_rg, o + (uint32_t)x)) choca = 1;
            if (choca) continue;
            pon_bit(codigo, o); for (int x = 1; x < l; x++) pon_bit(q.dentro, o + (uint32_t)x);
        }
        for (uint32_t o = c->ini; o < c->n; o++)
            if (bit(codigo, o) && bit(c->ini_b, o) && !bit(q.mirado, o)) { traza(&q, o, 0); vacia(&q); }
        /* los vectores: en el banco 0, de $FFE4 a $FFFE */
        uint32_t vt = off_de(c, 0x00FFE0);
        if (vt != NADA && vt + 32 <= c->n) {
            static const uint8_t V[] = { 0x04, 0x06, 0x08, 0x0A, 0x0E, 0x14, 0x18, 0x1A, 0x1C, 0x1E };
            for (uint32_t i = 0; i < sizeof V; i++) {
                uint32_t e = vt + V[i], dd = (uint32_t)(c->rom[e] | c->rom[e + 1] << 8), t = off_de(c, dd);
                uint32_t est = V[i] == 0x1C ? EST(1, 1) : EST(2, 2);
                if (dd < 0x8000 || t == NADA || bit(c->tabmap, e) || (dir_de(c, t) & 0xFFFF) != dd || !destino_ok(&q, t, est)) continue;
                apunta_tabla(c, e, 1, 0, 0); pon_bit(etiq, t);
                if (!bit(codigo, t)) { traza(&q, t, est); if (bit(codigo, t)) c->vectores++; }
                vacia(&q);
            }
        }
        vacia(&q);
    }
    if (q.pila) deco_free(q.pila);
    if (q.en_rg) deco_free(q.en_rg);
    if (q.mirado) deco_free(q.mirado);
}

/* ---------------------------------------------------------------- los graficos que no se vieron (tiles de 4 bits de la SNES) */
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
    { uint32_t h = off_de(c, 0x00FFB0); if (h != NADA) for (uint32_t k = 0; k < 0x50 && h + k < c->n; k++) pon_bit(ocupa, h + k); }   /* la cabecera y los vectores */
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
struct gen { struct cap *c; const uint8_t *etiq; int intento; char nom[24]; };
static int cifras(const struct cap *c) { return c->nu > 256 ? 3 : 2; }
static void nombre_etiq(const struct cap *c, char *o, uint32_t off)
{
    struct tx t; dzero(&t, sizeof t);
    tx_c(&t, 'L'); tx_hex(&t, banco_de(c, off), cifras(c)); tx_c(&t, '_'); tx_hex(&t, dir_de(c, off) & 0xFFFF, 4);
    dcp(o, t.d ? t.d : "L", 24); tx_libera(&t);
}
static const char *etiqueta(void *ctx, uint32_t d)
{
    struct gen *gn = (struct gen *)ctx;
    if (gn->intento) return 0;
    uint32_t t = off_de(gn->c, d);
    if (t == NADA || !bit(gn->etiq, t) || dir_de(gn->c, t) != d) return 0;   /* la etiqueta vale lo que pone */
    nombre_etiq(gn->c, gn->nom, t);
    return gn->nom;
}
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
    tx_pon(&t, "lo que se sigui\303\263 sin ejecutarlo (llevando las banderas M y X):\n");
    tx_pon(&t, "  instrucciones encontradas siguiendo el c\303\263digo: "); tx_num(&t, c->estaticos); tx_c(&t, '\n');
    tx_pon(&t, "  vectores ($FFE4-$FFFE) que llevan a c\303\263digo no ejecutado: "); tx_num(&t, c->vectores); tx_c(&t, '\n');
    tx_pon(&t, "  tablas de saltos (jmp/jsr (tabla,x), el truco de rts y jmp (puntero)): "); tx_num(&t, c->tablas);
    tx_pon(&t, "; "); tx_num(&t, c->entradas); tx_pon(&t, " entradas en total\n\n");
    tx_pon(&t, "en toda la ROM ("); tx_num(&t, n); tx_pon(&t, " bytes):\n");
    static const char *const NOM[COB_N] = { "c\303\263digo (instrucciones)", "tablas de saltos y vectores", "gr\303\241ficos (PNG editables)", "paletas", "datos sin saber qu\303\251 son" };
    for (int k = 0; k < COB_N; k++) { tx_pon(&t, "  "); pct(&t, tot[k], n); tx_c(&t, ' '); tx_pon(&t, NOM[k]); tx_pon(&t, " ("); tx_num(&t, tot[k]); tx_pon(&t, " bytes)\n"); }
    tx_pon(&t, "  "); pct(&t, ej, n); tx_pon(&t, " se ejecut\303\263 al jugar\n");
    if (c->parece_zonas) { tx_pon(&t, "  de los gr\303\241ficos, "); tx_num(&t, c->parece_tejas); tx_pon(&t, " tiles en "); tx_num(&t, c->parece_zonas);
                           tx_pon(&t, " zonas no se vieron al jugar pero lo parecen (tiles/parece_*.png)\n"); }
    uint32_t vacio = 0; for (uint32_t i = c->ini; i < c->n; ) { uint8_t v = c->rom[i]; uint32_t j = i; while (j < c->n && c->rom[j] == v) j++; if (j - i >= 64 && (v == 0xFF || v == 0x00)) vacio += j - i; i = j; }
    tx_pon(&t, "  de los datos, "); tx_num(&t, vacio); tx_pon(&t, " bytes son relleno ($FF o $00 seguidos): sitio libre del cartucho\n\n");
    tx_pon(&t, "trozo a trozo de 32 KB (c\303\263digo, tablas, gr\303\241ficos, paletas, datos, ejecutado; d\303\263nde se ve):\n");
    for (uint32_t u = 0; u < c->nu; u++) {
        uint32_t ini = c->ini + u * UNIDAD, fin = ini + UNIDAD > c->n ? c->n : ini + UNIDAD, eb = 0;
        for (uint32_t i = ini; i < fin; i++) if (bit(c->ejec, i)) eb++;
        tx_pon(&t, "  banco_"); tx_hex(&t, u, cifras(c)); tx_c(&t, ':');
        for (int k = 0; k < COB_N; k++) pct(&t, cob[u * COB_N + k], fin - ini);
        tx_pon(&t, "   ej."); pct(&t, eb, fin - ini); tx_pon(&t, "   $"); tx_hex(&t, c->org[u], 6); tx_c(&t, '\n');
    }
    tx_pon(&t, "\nLo que queda como datos puede ser c\303\263digo al que no se lleg\303\263 (niveles posteriores, otros bancos), gr\303\241ficos\n");
    tx_pon(&t, "comprimidos, textos, mapas o la m\303\272sica (el programa del SPC700 y sus muestras). Se monta igual y se puede editar a mano.\n");
    return mfs_texto(m, "cobertura.txt", &t) ? -1 : 0;
}
static void dato_linea(struct tx *t, const uint8_t *p, uint32_t n) { tx_pon(t, "    db "); for (uint32_t i = 0; i < n; i++) { if (i) tx_pon(t, ", "); tx_c(t, '$'); tx_hex(t, p[i], 2); } tx_c(t, '\n'); }
static const struct tabla *tabla_de(const struct cap *c, uint32_t o) { for (uint32_t i = 0; i < c->ntab; i++) if (o >= c->tab[i].off && o < c->tab[i].off + c->tab[i].n * 2) return &c->tab[i]; return 0; }
static int hace_codigo(struct cap *c, struct region *rg, uint32_t nr, struct mfs *m, int intento, struct deco_res *r, struct tx *mapa, uint32_t cab)
{
    uint32_t nb = c->n / 8 + 1;
    uint8_t *codigo = (uint8_t *)deco_alloc(nb * 2), *etiq = (uint8_t *)deco_alloc(nb);
    uint32_t *cob = (uint32_t *)deco_alloc(c->nu * COB_N * 4);
    if (!codigo || !etiq || !cob) { if (codigo) deco_free(codigo); if (etiq) deco_free(etiq); if (cob) deco_free(cob); return DECO_E_MEMORIA; }
    dzero(codigo, nb * 2); dzero(etiq, nb); dzero(cob, c->nu * COB_N * 4);
    if (intento < 2) marca_codigo(c, rg, nr, codigo, etiq);
    else { if (c->tabmap) dzero(c->tabmap, nb); c->ntab = 0; }
    for (uint32_t o = 0; o < c->n; o++) if (bit(etiq, o) && !bit(codigo, o)) quita_bit(etiq, o);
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
        tx_pon(&t, "; codigo/banco_"); tx_hex(&t, u, cifras(c)); tx_pon(&t, ".asm: el trozo "); tx_num(&t, u); tx_pon(&t, " de la ROM (32 KB, $"); tx_hex(&t, ini - c->ini, 6);
        tx_pon(&t, "-$"); tx_hex(&t, fin - 1 - c->ini, 6); tx_pon(&t, "), que el programa ve en $"); tx_hex(&t, c->org[u], 6); tx_pon(&t, " (65C816).\n");
        tx_pon(&t, "; Hecho por el Deconstructor de SOMA. Lo que se ejecut\303\263 al jugar (y lo que se sigue de ah\303\255) va como instrucciones;\n");
        tx_pon(&t, "; lo dem\303\241s, como datos (db). El tama\303\261o va en las cifras: lda #$12 es de 8 bits y lda #$1234 de 16; lda $12 es\n");
        tx_pon(&t, "; de la p\303\241gina directa, lda $1234 absoluto y lda $7E1234 largo. Las etiquetas (L03_8A2F) son destinos: trozo 3,\n");
        tx_pon(&t, "; direcci\303\263n $8A2F de su banco. Las tablas de saltos van como dw L_. Se puede editar: \302\253Reconstruir\302\273 lo vuelve\n");
        tx_pon(&t, "; a montar (y rehace la suma de la cabecera).\n\n");
        tx_pon(&t, "    rom $"); tx_hex(&t, ini, 6); tx_pon(&t, "\n    org $"); tx_hex(&t, c->org[u], 6); tx_pon(&t, "\n\n");
        uint8_t pend[16]; uint32_t np = 0;
        while (ir < nr && rg[ir].off + rg[ir].len <= ini) ir++;
        for (uint32_t o = ini; o < fin; ) {
            int en_rg = ir < nr && rg[ir].off == o;
            uint32_t sig = ir < nr && rg[ir].off < fin ? rg[ir].off : fin;
            int tw = !en_rg && c->tabmap && bit(c->tabmap, o) && o + 2 <= sig && bit(c->tabmap, o + 1);
            int l = 0; uint32_t d = 0; int fl = 0, m8 = 1, x8 = 1;
            if (!en_rg && !tw && bit(codigo, o)) { banderas(c, o, &m8, &x8); l = instr_ok(c, o, m8, x8, &d, &fl); if (o + (uint32_t)l > sig) l = 0; for (int x = 1; x < l; x++) if (c->tabmap && bit(c->tabmap, o + (uint32_t)x)) l = 0; }
            int lab = !intento && !en_rg && (l || tw) && bit(etiq, o);
            int es_cab = cab != NADA && o == cab;
            if ((en_rg || tw || l || np == 16 || es_cab) && np) { dato_linea(&t, pend, np); r->datos += np; cob[u * COB_N + COB_DATOS] += np; np = 0; }
            if (lab) { char e[24]; nombre_etiq(c, e, o); tx_pon(&t, e); tx_pon(&t, ":\n"); }
            if (es_cab) tx_pon(&t, "    ; la cabecera: el t\303\255tulo, el mapa, el tama\303\261o, la suma ($FFDC) y los vectores (ver juego.txt)\n");
            if (en_rg) {
                struct region *q = &rg[ir];
                if (q->tipo == RG_GRAF) {
                    if (q->archivo[6] == 'p') tx_pon(&t, "    ; parecen gr\303\241ficos: no se vieron al jugar\n");
                    tx_pon(&t, "    incpng \""); tx_pon(&t, q->archivo); tx_pon(&t, q->fmt == TEJA_SNES ? "\", snes, " : "\", 2bpp, "); tx_num(&t, q->ntejas); tx_c(&t, '\n');
                } else { tx_pon(&t, "    incpal \""); tx_pon(&t, q->archivo); tx_pon(&t, "\", "); tx_num(&t, q->len / 2); tx_c(&t, '\n'); }
                cob[u * COB_N + (q->tipo == RG_GRAF ? COB_GRAF : COB_OTRO)] += q->len;
                o += q->len; ir++; continue;
            }
            if (tw) {
                const struct tabla *tb = tabla_de(c, o);
                uint16_t dd = (uint16_t)(c->rom[o] | c->rom[o + 1] << 8);
                uint32_t a = tb ? (uint32_t)tb->banco << 16 | (uint16_t)(dd + (tb->menos1 ? 1 : 0)) : NADA, tt = a == NADA ? NADA : off_de(c, a);
                tx_pon(&t, "    dw ");
                if (!intento && tt != NADA && bit(etiq, tt) && (dir_de(c, tt) & 0xFFFF) == (a & 0xFFFF)) { char e1[24]; nombre_etiq(c, e1, tt); tx_pon(&t, e1); if (tb->menos1) tx_pon(&t, "-1"); } else { tx_c(&t, '$'); tx_hex(&t, dd, 4); }
                tx_pon(&t, tb && tb->n == 1 && !tb->menos1 && tb->banco == 0 ? "    ; vector\n" : tb && tb->menos1 ? "    ; tabla de saltos (truco de rts: la direccion menos 1)\n" : "    ; tabla de saltos\n");
                cob[u * COB_N + COB_TABLA] += 2; o += 2; continue;
            }
            if (l) {
                char ins[64]; m816_dis(c->rom + o, fin - o, dir_de(c, o), m8, x8, ins, sizeof ins, etiqueta, &gn, 0, 0);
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
static void le32(uint8_t *p, uint32_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); p[2] = (uint8_t)(v >> 16); p[3] = (uint8_t)(v >> 24); }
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
static int hace_spc(struct cap *c, struct mfs *m, const char *ruta, uint32_t muestra, const char *titulo)
{
    uint32_t cuadro = muestra / 735, k = c->nspc ? c->nspc - 1 : 0;      /* la primera foto con la musica ya sonando */
    for (uint32_t i = c->nspc; i-- > 0; ) if (c->spc_cuadro[i] > cuadro) k = i;
    if (!c->nspc) return 0;
    uint8_t *d = (uint8_t *)deco_alloc(SPC_TAM); if (!d) return -1;
    dmov(d, c->spc + k * SPC_TAM, SPC_TAM);
    for (int i = 0; i < 32 && titulo[i]; i++) d[0x4E + i] = (uint8_t)titulo[i];
    const char *quien = "Deconstructor de SOMA"; for (int i = 0; quien[i] && i < 16; i++) d[0x6E + i] = (uint8_t)quien[i];
    d[0x23] = 26;
    return mfs_pon(m, ruta, d, SPC_TAM);
}
static uint32_t musica(struct cap *c, struct mfs *m)
{
    uint32_t win = 4410, nw = c->nwav / win, nesc = 0, i = 0;
    char tit[24]; dcp(tit, c->s->titulo, sizeof tit);
    while (i < nw && nesc < 8) {
        while (i < nw) { int pico = 0; for (uint32_t k = i * win * 2; k < (i + 1) * win * 2; k++) { int v = c->wav[k] < 0 ? -c->wav[k] : c->wav[k]; if (v > pico) pico = v; } if (pico > 300) break; i++; }
        if (i >= nw) break;
        uint32_t a = i, sil = 0, z = i;
        while (i < nw && sil < 15) { int pico = 0; for (uint32_t k = i * win * 2; k < (i + 1) * win * 2; k++) { int v = c->wav[k] < 0 ? -c->wav[k] : c->wav[k]; if (v > pico) pico = v; } if (pico > 300) { sil = 0; z = i + 1; } else sil++; i++; }
        if (z - a < 20) continue;
        char r1[48], r2[48]; struct tx t; dzero(&t, sizeof t);
        tx_pon(&t, "musica/escena_"); tx_num(&t, (nesc + 1) / 10); tx_num(&t, (nesc + 1) % 10);
        dcp(r1, t.d ? t.d : "", sizeof r1); tx_libera(&t);
        dcp(r2, r1, sizeof r2); { uint32_t k = dl(r1); dcp(r1 + k, ".spc", sizeof r1 - k); dcp(r2 + k, ".wav", sizeof r2 - k); }
        if (hace_spc(c, m, r1, a * win, tit) || hace_wav(m, r2, c->wav + a * win * 2, (z - a) * win)) break;
        nesc++;
    }
    return nesc;
}

/* ---------------------------------------------------------------- la cabecera */
static uint32_t espejo(uint32_t a, uint32_t tam)
{
    if (!tam) return 0;
    uint32_t base = 0, m = 1u << 23;
    while (a >= tam) {
        while (!(a & m)) m >>= 1;
        a -= m;
        if (tam > m) { tam -= m; base += m; }
        m >>= 1;
    }
    return base + a;
}
static uint32_t ini_de(uint32_t n) { return (n & 0x3FF) == 0x200 ? 512u : 0u; }
static uint32_t sitio_cab(const uint8_t *rom, uint32_t n)
{
    int mapa; uint32_t ini; const char *chip;
    if (!snes_cabecera(rom, n, &mapa, &ini, &chip)) return NADA;
    uint32_t h = mapa == 0 ? 0x7FC0 : mapa == 1 ? 0xFFC0 : 0x40FFC0;
    return ini + h + 0x40 <= n ? h : NADA;
}
/* la suma: todos los bytes (lo que no llega a potencia de 2 se repite, como en la consola), con la suma y su complemento
 * puestos como $0000 y $FFFF */
static int suma_snes(const uint8_t *rom, uint32_t n, uint16_t *s)
{
    uint32_t h = sitio_cab(rom, n); if (h == NADA) return 0;
    uint32_t p2 = 1; while (p2 < n) p2 <<= 1;
    uint16_t x = 0;
    for (uint32_t i = 0; i < p2; i++) {
        uint32_t a = espejo(i, n);
        uint8_t v = rom[a];
        if (a >= h + 0x1C && a < h + 0x20) v = a < h + 0x1E ? 0xFF : 0x00;
        x = (uint16_t)(x + v);
    }
    *s = x; return 1;
}
void deco_snes_sumas(uint8_t *rom, uint32_t n)
{
    uint32_t i = ini_de(n); uint16_t s;
    if (!suma_snes(rom + i, n - i, &s)) return;
    uint32_t h = sitio_cab(rom + i, n - i);
    rom[i + h + 0x1E] = (uint8_t)s; rom[i + h + 0x1F] = (uint8_t)(s >> 8);
    rom[i + h + 0x1C] = (uint8_t)~s; rom[i + h + 0x1D] = (uint8_t)(~s >> 8);
}
static void cab_snes(struct tx *t, const struct cap *c)
{
    const uint8_t *rom = c->rom + c->ini; uint32_t n = c->n - c->ini;
    uint32_t h = sitio_cab(rom, n);
    if (h == NADA) { tx_pon(t, "cabecera: no se encuentra\n"); return; }
    const uint8_t *q = rom + h;
    tx_pon(t, "cabecera: en $"); tx_hex(t, h, 6); tx_pon(t, " ("); tx_pon(t, c->mapa == 0 ? "LoROM" : c->mapa == 1 ? "HiROM" : "ExHiROM"); tx_pon(t, (q[0x15] & 0x10) ? ", FastROM)\n" : ", SlowROM)\n");
    tx_pon(t, "titulo interno: "); for (int i = 0; i < 21; i++) tx_c(t, q[i] >= 0x20 && q[i] < 0x7F ? (char)q[i] : ' ');
    tx_pon(t, "\nmodo: $"); tx_hex(t, q[0x15], 2); tx_pon(t, "\ntipo de cartucho: $"); tx_hex(t, q[0x16], 2);
    tx_pon(t, "\ntama\303\261o de la ROM: "); tx_num(t, q[0x17] < 16 ? 1 << q[0x17] : 0); tx_pon(t, " KB\nmemoria del cartucho: "); tx_num(t, q[0x18] && q[0x18] < 8 ? 1 << q[0x18] : 0);
    tx_pon(t, " KB\nregi\303\263n: $"); tx_hex(t, q[0x19], 2); tx_pon(t, "\nversi\303\263n: 1."); tx_num(t, q[0x1B]);
    tx_pon(t, "\nsuma de la cabecera: $"); tx_hex(t, (uint32_t)(q[0x1E] | q[0x1F] << 8), 4); tx_pon(t, " (complemento $"); tx_hex(t, (uint32_t)(q[0x1C] | q[0x1D] << 8), 4); tx_c(t, ')');
    uint16_t s; tx_pon(t, suma_snes(rom, n, &s) ? (s == (uint16_t)(q[0x1E] | q[0x1F] << 8) ? " (bien)\n" : " (no cuadra)\n") : " (no se puede comprobar)\n");
}

/* ---------------------------------------------------------------- todo */
static const char *const LEEME =
    "El Deconstructor de SOMA (Super Nintendo)\n"
    "=========================================\n\n"
    "Esta carpeta es un juego desmontado. Con ella se vuelve a montar la ROM: en la ficha del juego, \302\253Reconstruir\302\273\n"
    "(o en la Terminal: megadrive reconstruye <juego>). Sin tocar nada, la ROM sale id\303\251ntica a la original.\n\n"
    "juego.txt      los datos del juego (la cabecera: t\303\255tulo, mapa, tama\303\261o, regi\303\263n, suma) y su ficha de la Juegoteca\n"
    "mapa.txt       qu\303\251 hay en cada trozo de la ROM y en qu\303\251 archivo. No lo cambies.\n"
    "codigo/        el programa en ensamblador del 65C816, un archivo por trozo de 32 KB, con la direcci\303\263n de 24 bits en que\n"
    "               se ejecuta. Lo que se ejecut\303\263 al jugar va como instrucciones; lo dem\303\241s, como datos (db). El tama\303\261o va\n"
    "               en las cifras: lda #$12 (8 bits) o lda #$1234 (16); $12 p\303\241gina directa, $1234 absoluto, $7E1234 largo.\n"
    "               Se puede editar. Directivas: rom, org, db, dw, dl (3 bytes), ds, incpng (tiles de un PNG), incpal, incbin.\n"
    "tiles/         los gr\303\241ficos que est\303\241n en la ROM (tiles de 8x8: rom_* de 16 colores, rom2_* de 4), 16 por fila, en\n"
    "               grises (blanco el color 0). parece_*.png: datos que no se vieron pero tienen forma de tiles. no_en_rom*.png:\n"
    "               los que se vieron pero no est\303\241n tal cual (comprimidos): no se pueden editar aqu\303\255.\n"
    "sprites/       los sprites como se vieron, con sus colores (el rosa es transparente).\n"
    "fondos/        el fondo principal (256x224) con sus colores. Si cambias un sprite o un fondo, el cambio va a sus tiles.\n"
    "paletas/       paletas.png: las que se vieron (256 colores cada una). rom_*.txt: las que est\303\241n en la ROM, un color\n"
    "               por l\303\255nea en el formato de la consola ($0BGR de 5 bits): se pueden editar.\n"
    "musica/        lo que son\303\263, por escenas: SPC (la memoria del chip de sonido: se oye en los reproductores de m\303\272sica de\n"
    "               Super Nintendo) y WAV.\n"
    "cobertura.txt  cu\303\241nto de la ROM es c\303\263digo, tablas de saltos, gr\303\241ficos o datos, trozo a trozo, y c\303\263mo se explor\303\263.\n"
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
    if (c->ejec) deco_free(c->ejec);
    if (c->ini_b) deco_free(c->ini_b);
    if (c->mx) deco_free(c->mx);
    if (c->cand) deco_free(c->cand);
    if (c->cuenta) deco_free(c->cuenta);
    if (c->tv) deco_free(c->tv);
    if (c->tvh) deco_free(c->tvh);
    if (c->fon_ult) deco_free(c->fon_ult);
    if (c->spc) deco_free(c->spc);
    if (c->wav) deco_free(c->wav);
    if (c->tab) deco_free(c->tab);
    if (c->tabmap) deco_free(c->tabmap);
    for (uint32_t i = 0; i < c->nspr; i++) { deco_free(c->spr[i].px); deco_free(c->spr[i].c); }
    for (uint32_t i = 0; i < c->nfon; i++) { deco_free(c->fon[i].px); deco_free(c->fon[i].c); }
}
static void dos(struct tx *t, uint32_t v) { if (v < 100) tx_c(t, '0'); if (v < 10) tx_c(t, '0'); tx_num(t, v); }
void deco_snes_suelta(void *cap) { struct cap *c = (struct cap *)cap; if (c) { libera_cap(c); deco_free(c); } }

int deco_snes_deshace(const uint8_t *rom, uint32_t n, const char *nombre, const char *ficha, const struct deco_es *es,
                      struct mfs *m, struct deco_res *r, char *err, uint32_t cap_err, int intento, void **captura)
{
    uint32_t ini = ini_de(n);
    int mapa = 0; uint32_t ini2 = 0; const char *chip = 0;
    if (n < ini + 0x8000 || n > SNES_ROM_MAX + 512 || !snes_cabecera(rom, n, &mapa, &ini2, &chip)) { derr(err, cap_err, "Esta ROM no es de Super Nintendo (o es demasiado grande).", "", ""); return DECO_E_ROM; }
    if (chip) { derr(err, cap_err, "Este juego lleva un chip en el cartucho (", chip, ") que la consola de SOMA no tiene: no se puede desmontar."); return DECO_E_ROM; }
    struct cap *c = (struct cap *)*captura;
    if (c) for (uint32_t i = 0; i < c->ntv; i++) c->tv[i].off = -1;
    else {
        c = (struct cap *)deco_alloc((uint32_t)sizeof *c);
        if (!c) return DECO_E_MEMORIA;
        dzero(c, sizeof *c);
        c->rom = rom; c->n = n; c->ini = ini; c->nu = (n - ini + UNIDAD - 1) / UNIDAD; c->mapa = mapa;
        c->s = (struct snes *)deco_alloc((uint32_t)sizeof(struct snes)); c->copia = (uint8_t *)deco_alloc(n);
        c->ejec = (uint8_t *)deco_alloc(n / 8 + 1); c->ini_b = (uint8_t *)deco_alloc(n / 8 + 1); c->mx = (uint8_t *)deco_alloc(n);
        c->cand = (uint32_t (*)[4])deco_alloc(c->nu * 16); c->cuenta = (uint32_t (*)[4])deco_alloc(c->nu * 16);
        c->tv = (struct tv *)deco_alloc(TV_MAX * (uint32_t)sizeof(struct tv)); c->tvh_cap = TV_MAX * 2; c->tvh = (uint32_t *)deco_alloc(c->tvh_cap * 4);
        c->fon_ult = (uint32_t *)deco_alloc(896 * 4); c->spc = (uint8_t *)deco_alloc(FOTOS_SPC * SPC_TAM);
        if (!c->s || !c->copia || !c->ejec || !c->ini_b || !c->mx || !c->cand || !c->cuenta || !c->tv || !c->tvh || !c->fon_ult) { libera_cap(c); deco_free(c); return DECO_E_MEMORIA; }
        dzero(c->s, sizeof(struct snes)); dmov(c->copia, rom, n); dzero(c->ejec, n / 8 + 1); dzero(c->ini_b, n / 8 + 1); dzero(c->mx, n);
        dzero(c->cand, c->nu * 16); dzero(c->cuenta, c->nu * 16); dzero(c->tvh, c->tvh_cap * 4);
        for (int i = 0; i < 896; i++) c->fon_ult[i] = 0xFFFFFFFFu;
        int x = juega(c, es);
        if (x) { if (x == DECO_E_ROM) derr(err, cap_err, "La consola no arranca con esta ROM.", "", ""); libera_cap(c); deco_free(c); return x; }
        pon_orgs(c);
        *captura = c;
    }
    if (es->fase) es->fase(es->ctx, DECO_F_GRAFICOS, 0);
    for (uint32_t i = 0; i < n; i++) if (bit(c->ejec, i)) r->ejecutado++;
    struct region *rg = (struct region *)deco_alloc(4096 * (uint32_t)sizeof *rg);
    if (!rg) return DECO_E_MEMORIA;
    uint32_t nr = 0;
    if (intento < 2) { nr = busca_fmt(c, rg, nr, 4096, TEJA_SNES); nr = busca_fmt(c, rg, nr, 4096, TEJA_2BPP); orden_rg(rg, nr); nr = busca_paletas(c, rg, nr, 4096); }
    c->parece_zonas = c->parece_tejas = 0;
    if (intento < 2) nr = parecen_graficos(c, rg, nr, 4096);
    r->rom_tam = n; r->tiles_vistos = c->ntv; r->sprites = c->nspr; r->fondos = c->nfon; r->paletas = c->npal;
    int fallo = 0;
    const uint32_t *G = grises16();
    for (uint32_t i = 0; i < nr && !fallo; i++) {
        struct region *q = &rg[i];
        if (q->tipo == RG_GRAF) {
            uint32_t g4[4] = { G[0], G[5], G[10], G[15] };
            uint32_t w, h; uint32_t *px = hoja_hace(q->fmt, rom + q->off, q->ntejas, q->fmt == TEJA_SNES ? G : g4, &w, &h);
            if (!px || mfs_png(m, q->archivo, px, w, h)) fallo = 1;
            if (px) deco_free(px);
            r->graficos++; r->tiles_rom += q->ntejas;
        } else {
            struct tx t; dzero(&t, sizeof t);
            tx_pon(&t, "; paletas de la Super Nintendo que est\303\241n en la ROM ($"); tx_hex(&t, q->off - c->ini, 6); tx_pon(&t, "): un color por l\303\255nea, en el\n");
            tx_pon(&t, "; formato de la consola: $0BGR con 5 bits por color (azul, verde, rojo). Al lado, como #RRGGBB.\n");
            for (uint32_t k = 0; k < q->len / 2; k++) {
                uint32_t v = (uint32_t)(rom[q->off + k * 2] | rom[q->off + k * 2 + 1] << 8);
                if (k && k % 16 == 0) tx_c(&t, '\n');
                tx_c(&t, '$'); tx_hex(&t, v, 4); tx_pon(&t, "    ; #"); tx_hex(&t, rgb555(v) & 0xFFFFFF, 6); tx_c(&t, '\n');
            }
            if (mfs_texto(m, q->archivo, &t)) fallo = 1;
            r->paletas++;
        }
    }
    for (int f = 0; f < 2 && !fallo; f++) {
        int fmt = f ? TEJA_2BPP : TEJA_SNES; uint32_t tb = teja_bytes(fmt), nf = 0;
        for (uint32_t i = 0; i < c->ntv; i++) if (c->tv[i].fmt == fmt && c->tv[i].off < 0) nf++;
        r->tiles_fuera += nf;
        if (!nf) continue;
        uint8_t *d = (uint8_t *)deco_alloc(nf * tb);
        if (d) { uint32_t k = 0; for (uint32_t i = 0; i < c->ntv; i++) if (c->tv[i].fmt == fmt && c->tv[i].off < 0) dmov(d + tb * k++, c->tv[i].b, tb);
                 uint32_t g4[4] = { G[0], G[5], G[10], G[15] };
                 uint32_t w, h; uint32_t *px = hoja_hace(fmt, d, nf, f ? g4 : G, &w, &h);
                 if (!px || mfs_png(m, f ? "tiles/no_en_rom_2bpp.png" : "tiles/no_en_rom.png", px, w, h)) fallo = 1;
                 if (px) deco_free(px);
                 deco_free(d); }
    }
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
            tx_pon(&vis, "vista \""); tx_pon(&vis, ruta); tx_pon(&vis, v->fmt == TEJA_SNES ? "\" snes\n" : "\" 2bpp\n");
            for (uint32_t k = 0; k < v->nc; k++) {
                const struct celda *q = &v->c[k]; int32_t off = c->tv[q->tv].off;
                if (off < 0 || c->tv[q->tv].fmt != v->fmt) continue;
                tx_pon(&vis, "c "); tx_num(&vis, q->x); tx_c(&vis, ' '); tx_num(&vis, q->y); tx_c(&vis, ' '); tx_hex(&vis, (uint32_t)off, 6); tx_c(&vis, ' '); tx_num(&vis, q->fl); tx_c(&vis, ' ');
                tx_hex(&vis, q->hash, 8);
                for (int z = 0; z < teja_colores(v->fmt); z++) { tx_c(&vis, ' '); tx_hex(&vis, q->col[z] & 0xFFFFFF, 6); }
                tx_c(&vis, '\n');
            }
        }
    }
    if (!fallo && mfs_texto(m, "vistas.txt", &vis)) fallo = 1;
    if (vis.d) tx_libera(&vis);
    if (!fallo && c->npal) {
        uint32_t w = 16 * 8, h = c->npal * 16 * 8 + (c->npal - 1) * 4; uint32_t *px = (uint32_t *)deco_alloc(w * h * 4);
        if (px) {
            for (uint32_t i = 0; i < w * h; i++) px[i] = 0xFF101826u;
            for (uint32_t p = 0; p < c->npal; p++) for (uint32_t k = 0; k < 256; k++) {
                uint32_t col = rgb555((uint32_t)(c->pal[p][k * 2] | (c->pal[p][k * 2 + 1] & 0x7F) << 8));
                for (uint32_t y = 0; y < 8; y++) for (uint32_t x = 0; x < 8; x++) px[(p * 132 + (k / 16) * 8 + y) * w + (k % 16) * 8 + x] = col;
            }
            if (mfs_png(m, "paletas/paletas.png", px, w, h)) fallo = 1;
            deco_free(px);
        }
    }
    if (!fallo) { if (es->fase) es->fase(es->ctx, DECO_F_SONIDO, 0); r->musicas = musica(c, m); }
    struct tx mapa_t; dzero(&mapa_t, sizeof mapa_t);
    if (!fallo) {
        if (es->fase) es->fase(es->ctx, DECO_F_CODIGO, 0);
        uint16_t s; uint32_t h = sitio_cab(rom + ini, n - ini);
        int bien = h != NADA && suma_snes(rom + ini, n - ini, &s) && s == (uint16_t)(rom[ini + h + 0x1E] | rom[ini + h + 0x1F] << 8)
                   && (uint16_t)~s == (uint16_t)(rom[ini + h + 0x1C] | rom[ini + h + 0x1D] << 8);
        tx_pon(&mapa_t, "# mapa.txt: lo que lee el Deconstructor de SOMA para volver a montar la ROM. No lo cambies.\n");
        tx_pon(&mapa_t, "formato: 1\nconsola: snes\nrom: "); tx_num(&mapa_t, n); tx_pon(&mapa_t, "\ncpu: 65816\n");
        tx_pon(&mapa_t, bien ? "sumas: si\n" : "sumas: no   (la ROM original no la tra\303\255a bien: se deja como est\303\251)\n");
        struct tx cod; dzero(&cod, sizeof cod);
        if (hace_codigo(c, rg, nr, m, intento, r, &cod, h == NADA ? NADA : ini + h)) fallo = 1;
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
        tx_pon(&t, "titulo: "); tx_pon(&t, nombre); tx_pon(&t, "\nconsola: Super Nintendo\n");
        tx_pon(&t, "tama\303\261o: "); tx_num(&t, n); tx_pon(&t, " bytes\ncrc32: "); tx_hex(&t, deco_crc32(rom, n), 8); tx_pon(&t, "\nsha256: "); tx_sha(&t, rom, n); tx_c(&t, '\n');
        if (ini) tx_pon(&t, "copiadora: 512 bytes delante (codigo/copiadora.asm)\n");
        cab_snes(&t, c);
        tx_pon(&t, "\n# c\303\263mo se hizo\njugado: "); tx_num(&t, CUADROS); tx_pon(&t, " cuadros (30 segundos) con pulsaciones de mando a ratos, y ");
        tx_num(&t, c->cuadros_expl); tx_pon(&t, " explorando por ramas ("); tx_num(&t, c->ramas); tx_pon(&t, " partidas guardadas); ver cobertura.txt\n");
        tx_pon(&t, "ejecutado: "); tx_num(&t, r->ejecutado); tx_pon(&t, " bytes de la ROM\ninstrucciones: "); tx_num(&t, r->instrucciones); tx_pon(&t, "\ndatos: "); tx_num(&t, r->datos); tx_pon(&t, " bytes\n");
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
