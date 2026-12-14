/* SOMA_781_DECO_GBA: la Game Boy Advance en el Deconstructor (ver deco.h), con todo desde el principio:
 *  1. Se juega solo 30 segundos (1800 cuadros) con pulsaciones a ratos: gba.c avisa de cada instruccion del ARM7TDMI con su
 *     direccion y su CPSR (si va en ARM o en Thumb: sin eso no se sabe como leer los bytes). Cada 6 cuadros se mira la imagen (el
 *     primer plano de casillas de 4 bits que se ve, los sprites normales, las paletas). Luego se explora por ramas, como en el 774.
 *     Se juega sin pintar: lo que se mira esta en la VRAM.
 *  2. Los tiles vistos (de 4 bits, formato gba) y las paletas de 16 colores se buscan en la ROM; y las zonas con forma de tiles que
 *     no se vieron (parece_). Lo comprimido (LZ77 de la BIOS, lo mas comun en la GBA) se queda como datos.
 *  3. El codigo: un archivo por trozo de 64 KB (codigo/rom_XXX.asm). La ROM se ve siempre en $08000000, asi que cada salto se sabe
 *     adonde va. Se sigue desde lo ejecutado en sus dos modos (las directivas arm y thumb), por los saltos (b, bl, el bl de Thumb
 *     de dos medias), por bx con la direccion cargada de la ROM (ldr rX, [pc, #n] / bx rX: el bit 0 dice el modo), por las tablas
 *     del switch (Thumb: ldr de la tabla ... mov pc, rX; ARM: ldr pc, [pc, rX, lsl #2]) y por las tablas de punteros a funciones
 *     Thumb (palabras impares seguidas que llevan a codigo). Las palabras que carga ldr [pc] van como dd (con su etiqueta si
 *     apuntan a codigo).
 *  4. cobertura.txt, trozo a trozo. El byte de comprobacion de la cabecera ($BD) se rehace al montar si la original estaba bien. */
#include "deco.h"
#include "deco_int.h"
#include "gba.h"

#define CUADROS   1800
#define CADA      6
#define TV_MAX    8192
#define SPR_MAX   120
#define FON_MAX   16
#define PAL_MAX   64
#define MATCH_MAX (1u << 20)
#define EXPLORA_CUADROS 5400
#define TRAMO     240
#define RAMAS     10
#define QUIETOS   8
#define TABLA_MAX 1024
#define UNIDAD    0x10000u
#define NADA      0xFFFFFFFFu
#define TRANSP    0xFFFF00FFu
#define ROM       0x08000000u

enum { MX_EA = 1, MX_ET = 2, MX_SA = 4, MX_ST = 8 };                 /* ejecutado en ARM o en Thumb; seguido en ARM o en Thumb */
enum { PV_NADA = 0, PV_LIT, PV_ARM, PV_THUMB };                       /* las palabras de datos: un literal, un puntero a codigo */
struct tv { uint8_t b[32]; uint32_t h; int32_t off; };
struct celda { uint16_t x, y; uint32_t tv; uint8_t fl; uint32_t col[16]; uint32_t hash; };
struct vista { uint32_t *px; uint16_t w, h; struct celda *c; uint32_t nc; uint32_t firma; };
struct cap {
    struct gba *s; const uint8_t *rom; uint32_t n, nu;
    uint8_t *ejec, *ini_b, *mx, *pv;                                  /* pv: por palabra (alineada a 4) */
    struct tv *tv; uint32_t ntv; uint32_t *tvh, tvh_cap;
    struct vista spr[SPR_MAX]; uint32_t nspr;
    struct vista fon[FON_MAX]; uint32_t nfon; uint32_t *fon_ult;
    uint8_t pal[PAL_MAX][1024]; uint32_t npal;
    int16_t *wav; uint32_t nwav, capwav;
    int sin_mem;
    uint32_t nejec, ejec_base, cuadros_expl, tramos, tramos_nuevos, ramas;
    uint32_t estaticos, tablas, entradas, literales, punteros, parece_zonas, parece_tejas;
};
static int bit(const uint8_t *m, uint32_t i) { return m[i >> 3] >> (i & 7) & 1; }
static void pon_bit(uint8_t *m, uint32_t i) { m[i >> 3] |= (uint8_t)(1u << (i & 7)); }
static void quita_bit(uint8_t *m, uint32_t i) { m[i >> 3] &= (uint8_t)~(1u << (i & 7)); }
static int trivial(const uint8_t *b, uint32_t n) { for (uint32_t i = 1; i < n; i++) if (b[i] != b[0]) return 0; return 1; }
static const uint32_t *grises16(void) { static uint32_t g[16]; for (int i = 0; i < 16; i++) { uint32_t v = (uint32_t)(255 - i * 255 / 15); g[i] = 0xFF000000u | v << 16 | v << 8 | v; } return g; }
static uint32_t rgb555(uint32_t v) { uint32_t r = v & 31, g = v >> 5 & 31, b = v >> 10 & 31; return 0xFF000000u | (r << 3 | r >> 2) << 16 | (g << 3 | g >> 2) << 8 | (b << 3 | b >> 2); }
static uint16_t r16(const uint8_t *p) { return (uint16_t)(p[0] | p[1] << 8); }
static uint32_t r32(const uint8_t *p) { return (uint32_t)(p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24); }

/* ---------------------------------------------------------------- donde esta cada cosa */
static uint32_t banco_de(const struct cap *c, uint32_t o) { (void)c; return o / UNIDAD; }
static int en_rom(const struct cap *c, uint32_t o) { return o < c->n; }
static uint32_t fin_banco(const struct cap *c, uint32_t o) { uint32_t f = (o / UNIDAD + 1) * UNIDAD; return f > c->n ? c->n : f; }
static uint32_t off_de(const struct cap *c, uint32_t a) { if ((a >> 24) < 8 || (a >> 24) > 0x0D) return NADA; a &= 0x01FFFFFF; return a < c->n ? a : NADA; }

/* ---------------------------------------------------------------- jugar */
static void traza_pc(void *ctx, uint32_t pc, uint32_t cpsr)
{
    struct cap *c = (struct cap *)ctx;
    uint32_t o = off_de(c, pc);
    if (o == NADA) return;
    int t = (cpsr & 0x20) != 0;
    c->mx[o] |= (uint8_t)(t ? MX_ET : MX_EA);
    if (!bit(c->ini_b, o)) {
        pon_bit(c->ini_b, o); c->nejec++;
        uint32_t l = t ? 2 : 4;
        for (uint32_t k = 0; k < l && o + k < c->n; k++) pon_bit(c->ejec, o + k);
    }
}
static uint16_t mando(uint32_t f)
{
    if (f < 90) return 0;
    uint32_t k = f - 90; uint16_t b = 0;
    if ((k < 900 && k % 100 < 5) || k % 400 < 5) b |= GBA_START;
    if (k > 200 && k % 37 < 4) b |= GBA_A;
    if (k > 300 && k % 53 < 3) b |= GBA_B;
    if (k > 100 && k < 160 && k % 20 < 4) b |= GBA_A;
    if (k > 240) { uint32_t m = (k / 30) % 8; b |= (uint16_t)(m < 4 ? GBA_DCHA : m == 4 ? GBA_IZQ : m == 5 ? GBA_ARRIBA : m == 6 ? GBA_ABAJO : 0); }
    return b;
}
static int32_t tv_pon(struct cap *c, const uint8_t *b)
{
    uint32_t h = fnv(b, 32), i = h & (c->tvh_cap - 1);
    while (c->tvh[i]) { struct tv *t = &c->tv[c->tvh[i] - 1]; int ig = 1; for (int k = 0; k < 32; k++) if (t->b[k] != b[k]) { ig = 0; break; } if (ig) return (int32_t)(c->tvh[i] - 1); i = (i + 1) & (c->tvh_cap - 1); }
    if (c->ntv >= TV_MAX) return -1;
    struct tv *t = &c->tv[c->ntv]; dmov(t->b, b, 32); t->h = h; t->off = -1;
    c->tvh[i] = ++c->ntv;
    return (int32_t)(c->ntv - 1);
}
static void dibuja(uint32_t *px, uint32_t w, uint32_t h, int32_t x0, int32_t y0, const uint8_t *tb, int fl, const uint32_t *col, int transp)
{
    uint8_t idx[64]; teja_lee(TEJA_GBA, tb, idx);
    for (int y = 0; y < 8; y++) for (int x = 0; x < 8; x++) {
        int32_t xx = x0 + x, yy = y0 + y;
        if (xx < 0 || yy < 0 || (uint32_t)xx >= w || (uint32_t)yy >= h) continue;
        uint8_t v = idx[(fl & 2 ? 7 - y : y) * 8 + (fl & 1 ? 7 - x : x)];
        if (transp && !v) continue;
        px[(uint32_t)yy * w + (uint32_t)xx] = col[v];
    }
}
static int reversible(const uint8_t *tb, const uint32_t *col)
{
    uint8_t idx[64]; teja_lee(TEJA_GBA, tb, idx);
    for (int i = 0; i < 64; i++) if (color_cerca(col[idx[i]], col, 16) != idx[i]) return 0;
    return 1;
}
static uint32_t celda_hash(const uint32_t *px, uint32_t w, uint32_t x0, uint32_t y0, const uint32_t *col)
{
    uint8_t idx[64];
    for (int y = 0; y < 8; y++) for (int x = 0; x < 8; x++) idx[y * 8 + x] = (uint8_t)color_cerca(px[(y0 + (uint32_t)y) * w + x0 + (uint32_t)x], col, 16);
    return fnv(idx, 64);
}
static uint32_t pcol(const struct gba *s, uint32_t i) { return rgb555(r16(&s->pal[(i * 2) & 0x3FF]) & 0x7FFF); }
static const uint8_t TAM_OBJ[3][4][2] = { { { 8, 8 }, { 16, 16 }, { 32, 32 }, { 64, 64 } }, { { 16, 8 }, { 32, 8 }, { 32, 16 }, { 64, 32 } }, { { 8, 16 }, { 8, 32 }, { 16, 32 }, { 32, 64 } } };
static void foto_sprites(struct cap *c)
{
    struct gba *s = c->s;
    uint16_t dc = r16(&s->io[0]);
    int unidim = (dc & 0x40) != 0;
    if ((dc & 7) >= 3) return;                                        /* en los modos de mapa de bits, los tiles de los sprites cambian */
    int n = 0, x[128], y[128], an[128], al[128], grupo[128], id[128];
    for (int i = 0; i < 128; i++) {
        const uint8_t *e = &s->oam[i * 8];
        uint16_t a0 = r16(e), a1 = r16(e + 2);
        if (a0 & 0x100) continue;                                         /* los afines: girados, no se editan */
        if (a0 & 0x200) continue;                                         /* apagado */
        if (a0 & 0x2000) continue;                                        /* de 256 colores */
        int forma = (a0 >> 14) & 3; if (forma == 3) continue;
        int w = TAM_OBJ[forma][a1 >> 14][0], h = TAM_OBJ[forma][a1 >> 14][1];
        int oy = a0 & 0xFF; if (oy + h > 256) oy -= 256;
        int ox = a1 & 0x1FF; if (ox >= 240) ox -= 512;
        if (ox <= -w || ox >= 240 || oy <= -h || oy >= 160) continue;
        x[n] = ox; y[n] = oy; an[n] = w; al[n] = h; grupo[n] = n; id[n] = i; n++;
    }
    for (int i = 0; i < n; i++) for (int j = i + 1; j < n; j++) if (x[i] <= x[j] + an[j] && x[j] <= x[i] + an[i] && y[i] <= y[j] + al[j] && y[j] <= y[i] + al[i]) {
        int a = grupo[i], b = grupo[j]; if (a == b) continue;
        for (int k = 0; k < n; k++) if (grupo[k] == b) grupo[k] = a;
    }
    for (int gr = 0; gr < n && c->nspr < SPR_MAX; gr++) {
        int x0 = 9999, y0 = 9999, x1 = -9999, y1 = -9999, k = 0;
        for (int i = 0; i < n; i++) if (grupo[i] == gr) { k += (an[i] / 8) * (al[i] / 8); if (x[i] < x0) x0 = x[i]; if (y[i] < y0) y0 = y[i]; if (x[i] + an[i] > x1) x1 = x[i] + an[i]; if (y[i] + al[i] > y1) y1 = y[i] + al[i]; }
        if (!k || x1 - x0 > 128 || y1 - y0 > 128) continue;
        uint32_t w = (uint32_t)(x1 - x0), h = (uint32_t)(y1 - y0);
        uint32_t *px = (uint32_t *)deco_alloc(w * h * 4); struct celda *ce = (struct celda *)deco_alloc((uint32_t)k * (uint32_t)sizeof *ce);
        if (!px || !ce) { if (px) deco_free(px); if (ce) deco_free(ce); c->sin_mem = 1; return; }
        for (uint32_t q = 0; q < w * h; q++) px[q] = TRANSP;
        uint32_t nc = 0;
        for (int i = n - 1; i >= 0; i--) {
            if (grupo[i] != gr) continue;
            const uint8_t *e = &s->oam[id[i] * 8];
            uint16_t a1 = r16(e + 2), a2 = r16(e + 4);
            uint32_t col[16]; for (int z = 0; z < 16; z++) col[z] = pcol(s, 256 + (uint32_t)(a2 >> 12) * 16 + (uint32_t)z);
            col[0] = TRANSP;
            int fl = ((a1 & 0x1000) ? 1 : 0) | ((a1 & 0x2000) ? 2 : 0), cw = an[i] / 8, ch = al[i] / 8;
            for (int r = 0; r < ch; r++) for (int q = 0; q < cw; q++) {
                uint32_t t = (uint32_t)(a2 & 0x3FF) + (unidim ? (uint32_t)(r * cw + q) : (uint32_t)(r * 32 + q));
                const uint8_t *tb = &s->vram[0x10000 + ((t & 0x3FF) * 32u) % 0x8000];
                int cx = (fl & 1 ? cw - 1 - q : q) * 8 + x[i] - x0, cy = (fl & 2 ? ch - 1 - r : r) * 8 + y[i] - y0;
                dibuja(px, w, h, cx, cy, tb, fl, col, 1);
                if (!trivial(tb, 32) && reversible(tb, col)) { int32_t tv = tv_pon(c, tb); if (tv >= 0) { struct celda *qq = &ce[nc++]; qq->x = (uint16_t)cx; qq->y = (uint16_t)cy; qq->tv = (uint32_t)tv; qq->fl = (uint8_t)fl; dmov(qq->col, col, 64); } }
            }
        }
        uint32_t buenas = 0;
        for (uint32_t q = 0; q < nc; q++) if (ce[q].x + 8u <= w && ce[q].y + 8u <= h) { ce[buenas] = ce[q]; ce[buenas].hash = celda_hash(px, w, ce[q].x, ce[q].y, ce[q].col); buenas++; }
        nc = buenas;
        uint32_t firma = fnv((const uint8_t *)px, w * h * 4) ^ w * 131 ^ h;
        int repe = 0; for (uint32_t q = 0; q < c->nspr; q++) if (c->spr[q].firma == firma && c->spr[q].w == w && c->spr[q].h == h) { repe = 1; break; }
        if (repe || !nc) { deco_free(px); deco_free(ce); continue; }
        struct vista *vv = &c->spr[c->nspr++]; vv->px = px; vv->w = (uint16_t)w; vv->h = (uint16_t)h; vv->c = ce; vv->nc = nc; vv->firma = firma;
    }
}
static void foto(struct cap *c)
{
    struct gba *s = c->s;
    if (!trivial(s->pal, 1024)) { uint32_t j = 0; for (; j < c->npal; j++) { int ig = 1; for (uint32_t k = 0; k < 1024; k++) if (c->pal[j][k] != s->pal[k]) { ig = 0; break; } if (ig) break; }
                                  if (j == c->npal && c->npal < PAL_MAX) dmov(c->pal[c->npal++], s->pal, 1024); }
    uint16_t dc = r16(&s->io[0]);
    if (dc & 0x80) return;                                              /* la pantalla en blanco forzado */
    if ((dc & 0x1000) && c->nspr < SPR_MAX) foto_sprites(c);
    if (c->sin_mem) return;
    int modo = dc & 7, capa = -1;
    for (int b = 0; b < 4 && capa < 0; b++) {
        int texto = modo == 0 || (modo == 1 && b < 2);
        if (texto && (dc >> (8 + b) & 1) && !(r16(&s->io[0x08 + b * 2]) & 0x80)) capa = b;
    }
    if (capa < 0) return;
    uint16_t cnt = r16(&s->io[0x08 + capa * 2]);
    uint32_t cbase = ((cnt >> 2) & 3) * 0x4000u, sbase = ((cnt >> 8) & 31) * 0x800u; int tam = cnt >> 14;
    uint32_t an = (tam & 1) ? 64 : 32, al = (tam & 2) ? 64 : 32;
    uint32_t tx0 = (r16(&s->io[0x10 + capa * 4]) & 0x1FF) >> 3, ty0 = (r16(&s->io[0x12 + capa * 4]) & 0x1FF) >> 3, ent[600], cambia = 0;
    for (uint32_t i = 0; i < 600; i++) {
        uint32_t tx = (tx0 + i % 30) & (an - 1), ty = (ty0 + i / 30) & (al - 1);
        uint32_t sb = (tx >> 5) + (ty >> 5) * (an == 64 ? 2u : 1u);
        ent[i] = r16(&s->vram[(sbase + sb * 0x800u + ((ty & 31) * 32 + (tx & 31)) * 2u) & 0xFFFF]) | (uint32_t)capa << 16;
        if (c->fon_ult[i] != ent[i]) cambia++;
    }
    if ((c->nfon == 0 || cambia > 150) && c->nfon < FON_MAX) {
        uint32_t *px = (uint32_t *)deco_alloc(240 * 160 * 4); struct celda *ce = (struct celda *)deco_alloc(600 * (uint32_t)sizeof *ce);
        if (!px || !ce) { if (px) deco_free(px); if (ce) deco_free(ce); c->sin_mem = 1; return; }
        uint32_t nc = 0;
        for (uint32_t i = 0; i < 600; i++) {
            uint32_t e = ent[i] & 0xFFFF, ti = e & 0x3FF; int fl = (int)(e >> 10 & 1) | (int)(e >> 11 & 1) << 1;
            uint32_t col[16]; for (int z = 0; z < 16; z++) col[z] = pcol(s, (e >> 12) * 16 + (uint32_t)z);
            uint32_t d = cbase + ti * 32u;
            if (d + 32 > 0x10000) continue;
            const uint8_t *tb = &s->vram[d];
            uint32_t cx = (i % 30) * 8, cy = (i / 30) * 8;
            dibuja(px, 240, 160, (int32_t)cx, (int32_t)cy, tb, fl, col, 0);
            if (!trivial(tb, 32) && reversible(tb, col)) { int32_t t = tv_pon(c, tb); if (t >= 0) { struct celda *q = &ce[nc++]; q->x = (uint16_t)cx; q->y = (uint16_t)cy; q->tv = (uint32_t)t; q->fl = (uint8_t)fl; dmov(q->col, col, 64); } }
        }
        if (nc < 4) { deco_free(px); deco_free(ce); return; }
        for (uint32_t q = 0; q < nc; q++) ce[q].hash = celda_hash(px, 240, ce[q].x, ce[q].y, ce[q].col);
        struct vista *vv = &c->fon[c->nfon++]; vv->px = px; vv->w = 240; vv->h = 160; vv->c = ce; vv->nc = nc; vv->firma = 0;
        for (uint32_t i = 0; i < 600; i++) c->fon_ult[i] = ent[i];
    }
}
static void un_cuadro(struct cap *c, uint16_t botones) { c->s->teclas = botones; gba_cuadro(c->s); }
static uint32_t azar(uint32_t *s) { uint32_t x = *s; x ^= x << 13; x ^= x >> 17; x ^= x << 5; return *s = x ? x : 0x2545F491u; }
static const uint16_t COMBOS[] = { 0, GBA_A, GBA_B, GBA_START, GBA_SELECT, GBA_DCHA, GBA_IZQ, GBA_ARRIBA, GBA_ABAJO, GBA_DCHA | GBA_A, GBA_IZQ | GBA_A,
                                   GBA_DCHA | GBA_B, GBA_ARRIBA | GBA_A, GBA_ABAJO | GBA_A, GBA_L, GBA_R, GBA_A | GBA_B, GBA_A, GBA_DCHA, GBA_B };
static int explora(struct cap *c, const struct deco_es *es)
{
    struct gba *s = c->s;
    uint32_t tam = gba_estado_tam();
    uint8_t *est[RAMAS]; uint32_t pts[RAMAS], usos[RAMAS]; int k_n = 0;
    est[0] = (uint8_t *)deco_alloc(tam); uint8_t *hall = (uint8_t *)deco_alloc(tam);
    if (!est[0] || !hall) { if (est[0]) deco_free(est[0]); if (hall) deco_free(hall); return 0; }
    if (!gba_estado_guarda(s, est[0], tam)) { deco_free(est[0]); deco_free(hall); return 0; }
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
        if (gba_estado_carga(s, est[k], tam)) break;
        usos[k]++;
        uint32_t antes = c->nejec, visto = c->nejec, dura = 0; uint16_t bot = 0; int hay = 0;
        for (uint32_t f = 0; f < TRAMO; f++) {
            if (!dura) { uint32_t r = azar(&sem); dura = 4 + r % 28; bot = COMBOS[(r >> 8) % (sizeof COMBOS / sizeof COMBOS[0])]; }
            dura--;
            un_cuadro(c, bot);
            while (gba_saca(s, tmp, 1024) > 0) { }
            if ((c->cuadros_expl + f) % 12 == 0) foto(c);
            if (c->sin_mem) { for (int i = 0; i < k_n; i++) deco_free(est[i]); deco_free(hall); return DECO_E_MEMORIA; }
            if (c->nejec != visto) { visto = c->nejec; hay = gba_estado_guarda(s, hall, tam) != 0; }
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
    struct gba *s = c->s;
    if (gba_carga(s, c->rom, c->n, 0, 0, "deco")) return DECO_E_ROM;
    s->destino = 0;                                                    /* sin pintar */
    gba_pon_salida(s, 44100);
    s->deco_traza = traza_pc; s->deco_ctx = c;
    int16_t tmp[4096];
    for (uint32_t f = 0; f < CUADROS; f++) {
        if (es->cancela && es->cancela(es->ctx)) return DECO_E_CANCELA;
        if (es->fase && f % 60 == 0) es->fase(es->ctx, DECO_F_JUEGA, (int)(f * 100 / (CUADROS + EXPLORA_CUADROS)));
        un_cuadro(c, mando(f));
        for (;;) {
            int k = gba_saca(s, tmp, 2048); if (k <= 0) break;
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

/* ---------------------------------------------------------------- las regiones de la ROM que no son codigo */
enum { RG_GRAF = 1, RG_PAL };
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
    struct tx t; dzero(&t, sizeof t); tx_pon(&t, pre); tx_hex(&t, off, 7); tx_pon(&t, ext); dcp(o, t.d ? t.d : "", cap); tx_libera(&t);
}
static void orden_rg(struct region *rg, uint32_t nr) { for (uint32_t a = 1; a < nr; a++) { struct region t = rg[a]; uint32_t b = a; while (b > 0 && rg[b - 1].off > t.off) { rg[b] = rg[b - 1]; b--; } rg[b] = t; } }
static uint32_t busca_tiles(struct cap *c, struct region *rg, uint32_t nr, uint32_t maxr)
{
    if (!c->ntv) return nr;
    uint32_t cap = 1; while (cap < c->ntv * 2 + 2) cap <<= 1;
    uint32_t *tab = (uint32_t *)deco_alloc(cap * 4); struct match *m = (struct match *)deco_alloc(MATCH_MAX * (uint32_t)sizeof *m);
    if (!tab || !m) { if (tab) deco_free(tab); if (m) deco_free(m); return nr; }
    for (uint32_t i = 0; i < cap; i++) tab[i] = 0;
    for (uint32_t i = 0; i < c->ntv; i++) { uint32_t j = c->tv[i].h & (cap - 1); while (tab[j]) j = (j + 1) & (cap - 1); tab[j] = i + 1; }
    uint32_t nm = 0;
    for (uint32_t o = 0; o + 32 <= c->n && nm < MATCH_MAX; o += 4) {          /* los tiles van alineados a 4 */
        uint32_t h = fnv(c->rom + o, 32), j = h & (cap - 1);
        while (tab[j]) {
            const struct tv *t = &c->tv[tab[j] - 1];
            if (t->h == h) { int ig = 1; for (int k = 0; k < 32; k++) if (t->b[k] != c->rom[o + (uint32_t)k]) { ig = 0; break; } if (ig) { m[nm].off = o; m[nm].tv = tab[j] - 1; nm++; break; } }
            j = (j + 1) & (cap - 1);
        }
    }
    deco_free(tab);
    ordena(m, nm);
    for (uint32_t i = 0; i < nm && nr < maxr; ) {
        uint32_t ini = m[i].off, fin = ini + 32, cuantos = 1, j = i + 1;
        if (ejecutado(c, ini, 32) || solapa(rg, nr, ini, 32) || banco_de(c, ini + 31) != banco_de(c, ini)) { i++; continue; }
        while (j < nm) {
            uint32_t o = m[j].off;
            if (o < fin) { j++; continue; }
            if ((o - ini) % 32 || o - fin > 8 * 32 || banco_de(c, o + 31) != banco_de(c, ini) || ejecutado(c, fin, o + 32 - fin) || solapa(rg, nr, fin, o + 32 - fin)) break;
            fin = o + 32; cuantos++; j++;
        }
        if (cuantos >= 2) {
            struct region *r = &rg[nr++]; r->off = ini; r->len = fin - ini; r->tipo = RG_GRAF; r->ntejas = r->len / 32;
            nombre_off(r->archivo, sizeof r->archivo, "tiles/rom_", ini, ".png");
            for (uint32_t k = i; k < j; k++) if (m[k].off >= ini && m[k].off < fin && (m[k].off - ini) % 32 == 0 && c->tv[m[k].tv].off < 0) c->tv[m[k].tv].off = (int32_t)m[k].off;
        }
        i = j;
    }
    deco_free(m);
    orden_rg(rg, nr);
    return nr;
}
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
        for (uint32_t o = 0; o + 32 <= c->n; o += 2) {
            if (c->rom[o] != p[z][0] || c->rom[o + 1] != p[z][1] || fnv(c->rom + o, 32) != h) continue;
            if (ejecutado(c, o, 32) || solapa(rg, nr, o, 32) || banco_de(c, o) != banco_de(c, o + 31)) continue;
            struct region *r = &rg[nr++]; r->off = o; r->len = 32; r->tipo = RG_PAL; r->ntejas = 0;
            nombre_off(r->archivo, sizeof r->archivo, "paletas/rom_", o, ".txt");
            break;
        }
    }
    deco_free(p);
    orden_rg(rg, nr);
    uint32_t k = 0;
    for (uint32_t i = 0; i < nr; i++) {
        if (k && rg[i].tipo == RG_PAL && rg[k - 1].tipo == RG_PAL && rg[k - 1].off + rg[k - 1].len == rg[i].off && banco_de(c, rg[k - 1].off) == banco_de(c, rg[i].off) && rg[k - 1].len < 512) { rg[k - 1].len += rg[i].len; continue; }
        rg[k++] = rg[i];
    }
    return k;
}

/* ---------------------------------------------------------------- seguir el codigo */
static int instr_ok(const struct cap *c, uint32_t o, int modo, uint32_t *d, int *fl)
{
    if (!en_rom(c, o) || (o & (modo ? 1u : 3u))) return 0;
    uint32_t fin = fin_banco(c, o);
    char t[96]; uint8_t b[8]; const char *e = 0; uint32_t dd = NADA; int ff = 0;
    int l = arm_dis(c->rom + o, fin - o, ROM + o, modo, t, sizeof t, 0, 0, &dd, &ff);
    if (!l) return 0;
    int k = arm_ensambla(t, ROM + o, modo, 0, 0, b, &e);
    if (k != l || e) return 0;
    for (int i = 0; i < l; i++) if (b[i] != c->rom[o + (uint32_t)i]) return 0;
    if (d) *d = dd;
    if (fl) *fl = ff;
    return l;
}
/* el modo de una instruccion ya marcada: el que tenia al ejecutarse, o el que se le puso al seguir el codigo */
static int modo_de(const struct cap *c, uint32_t o)
{
    uint8_t v = c->mx[o];
    if (v & (MX_EA | MX_ET)) return (v & MX_ET) ? 1 : 0;
    return (v & MX_ST) ? 1 : 0;
}
struct mc { struct cap *c; uint8_t *codigo, *dentro, *etiq, *mirado; uint32_t *pila, np, cap, pasos; };
static int libre_dato(const struct mc *q, uint32_t o, uint32_t l)
{
    for (uint32_t i = 0; i < l; i++) if (!en_rom(q->c, o + i) || bit(q->codigo, o + i) || bit(q->dentro, o + i) || bit(q->c->ini_b, o + i) || bit(q->c->ejec, o + i)) return 0;
    return 1;
}
static void empuja(struct mc *q, uint32_t t, int modo) { if (q->np + 2 <= q->cap && en_rom(q->c, t) && !bit(q->mirado, t)) { q->pila[q->np++] = t; q->pila[q->np++] = (uint32_t)modo; } }
static int destino_ok(struct mc *q, uint32_t t, int modo)
{
    struct cap *c = q->c;
    if (t == NADA || !en_rom(c, t) || bit(q->dentro, t) || c->pv[t >> 2]) return 0;
    if (bit(q->codigo, t)) return modo_de(c, t) == modo;
    if (bit(c->ini_b, t)) return ((c->mx[t] & MX_ET) != 0) == modo;
    uint32_t o = t;
    for (int k = 0; k < 4; k++) {
        uint32_t d; int fl; int l = instr_ok(c, o, modo, &d, &fl);
        if (!l || (c->pv[o >> 2])) return 0;
        if (!modo && (c->rom[o + 3] >> 4) != 14 && !k) return 0;            /* en ARM, la primera sin condicion */
        if (fl == DECO_FL_SALTO || fl == DECO_FL_FIN) return 1;
        o += (uint32_t)l;
    }
    return 1;
}
/* un literal (lo que carga ldr rX, [pc, #n]) en la palabra p: datos, o un puntero a codigo si lo es */
static void literal(struct mc *q, uint32_t p)
{
    struct cap *c = q->c;
    if (p & 3 || p + 4 > c->n || !libre_dato(q, p, 4) || c->pv[p >> 2]) return;
    c->pv[p >> 2] = PV_LIT; c->literales++;
}
static void puntero(struct mc *q, uint32_t p, uint32_t v)
{
    struct cap *c = q->c;
    uint32_t t = off_de(c, v & ~1u); int modo = (int)(v & 1);
    if (t == NADA || (!modo && (t & 3))) return;
    if (c->pv[p >> 2] != PV_LIT && c->pv[p >> 2] != PV_NADA) return;
    if (!destino_ok(q, t, modo)) return;
    c->pv[p >> 2] = (uint8_t)(modo ? PV_THUMB : PV_ARM); c->punteros++;
    pon_bit(q->etiq, t); empuja(q, t, modo);
}
/* una tabla de direcciones de 4 bytes en s0 que llevan a codigo en el modo dicho (el bit 0 de cada una lo dice si sale_bit) */
static uint32_t lee_tabla(struct mc *q, uint32_t s0, int modo, int sale_bit, uint32_t minimo)
{
    struct cap *c = q->c; uint32_t k = 0, menor = NADA;
    if (s0 == NADA || (s0 & 3)) return 0;
    for (; k < TABLA_MAX && s0 + k * 4 + 4 <= c->n && s0 + k * 4 < menor; k++) {
        uint32_t e = s0 + k * 4, v = r32(c->rom + e);
        if (!libre_dato(q, e, 4) || (c->pv[e >> 2] && c->pv[e >> 2] != PV_LIT)) break;
        int m = sale_bit ? (int)(v & 1) : modo;
        if (sale_bit && m != modo) break;
        uint32_t t = off_de(c, sale_bit ? v & ~1u : v);
        if (t == NADA || (!m && (t & 3)) || (m && !sale_bit && (t & 1)) || !destino_ok(q, t, m)) break;
        if (t > s0 && t < menor) menor = t;
    }
    if (k < minimo) return 0;
    for (uint32_t i = 0; i < k; i++) {
        uint32_t e = s0 + i * 4, v = r32(c->rom + e), t = off_de(c, sale_bit ? v & ~1u : v);
        c->pv[e >> 2] = (uint8_t)(modo ? PV_THUMB : PV_ARM);
        pon_bit(q->etiq, t); empuja(q, t, modo);
    }
    c->tablas++; c->entradas += k;
    return k;
}
static void traza(struct mc *q, uint32_t o, int modo)
{
    struct cap *c = q->c;
    uint32_t val[16]; int edad[16]; for (int i = 0; i < 16; i++) { val[i] = NADA; edad[i] = 99; }   /* lo cargado de la ROM en cada registro */
    int mov_lr = 0;
    for (int k = 0; k < 8192 && q->pasos < 20000000; k++, q->pasos++) {
        if (!en_rom(c, o) || bit(q->dentro, o) || c->pv[o >> 2] || (k && bit(q->mirado, o))) break;
        int ej = bit(c->ini_b, o) != 0;
        if (ej && !(c->mx[o] & (modo ? MX_ET : MX_EA))) break;
        uint32_t d = NADA; int fl = 0;
        int l = instr_ok(c, o, modo, &d, &fl);
        if (!l) break;
        int choca = 0; for (int x = 0; x < l; x++) if ((x && bit(q->codigo, o + (uint32_t)x)) || c->pv[(o + (uint32_t)x) >> 2]) choca = 1;
        if (choca) break;
        if (!bit(q->codigo, o) && !ej) c->estaticos++;
        pon_bit(q->codigo, o); pon_bit(q->mirado, o);
        if (!ej) c->mx[o] = (uint8_t)((c->mx[o] & (MX_EA | MX_ET)) | (modo ? MX_ST : MX_SA));
        for (int x = 1; x < l; x++) pon_bit(q->dentro, o + (uint32_t)x);
        for (int i = 0; i < 16; i++) edad[i]++;
        if ((fl == DECO_FL_SALTO || fl == DECO_FL_SI || fl == DECO_FL_LLAMA) && d != NADA) {
            uint32_t t = off_de(c, d);
            if (t != NADA) { pon_bit(q->etiq, t); empuja(q, t, modo); }
        }
        int fin = fl == DECO_FL_SALTO || fl == DECO_FL_FIN;
        if (modo) {
            uint32_t h = r16(c->rom + o);
            if ((h >> 11) == 9) {                                         /* ldr rX, [pc, #n]: un literal */
                uint32_t p = ((o + 4) & ~3u) + (h & 255) * 4; literal(q, p);
                if (p + 4 <= c->n) { val[(h >> 8) & 7] = r32(c->rom + p); edad[(h >> 8) & 7] = 0; }
                if (p + 4 <= c->n && (val[(h >> 8) & 7] & 1)) puntero(q, p, val[(h >> 8) & 7]);
            } else if ((h & 0xFF00) == 0x4600 && (h & 0x87) == 0x86 && ((h >> 3) & 15) == 15) mov_lr = 2;   /* mov lr, pc */
            else if ((h & 0xFF87) == 0x4700) {                            /* bx rX */
                int r = (h >> 3) & 15;
                if (edad[r] <= 8 && val[r] != NADA) { uint32_t t = off_de(c, val[r] & ~1u); int m = (int)(val[r] & 1); if (t != NADA && destino_ok(q, t, m)) { pon_bit(q->etiq, t); empuja(q, t, m); } }
                if (mov_lr) fin = 0;                                     /* una llamada: vuelve detras */
            } else if ((h & 0xFF87) == 0x4687) {                          /* mov pc, rX: el switch de gcc (la tabla, de la ROM) */
                for (int r = 0; r < 8; r++) if (edad[r] <= 10 && val[r] != NADA && !(val[r] & 3)) { uint32_t s = off_de(c, val[r]); if (s != NADA && lee_tabla(q, s, 1, 0, 2)) break; }
            }
        } else {
            uint32_t w = r32(c->rom + o);
            if ((w & 0x0F7F0000) == 0x051F0000) {                         /* ldr rX, [pc, #+-n] */
                uint32_t p = (w & 0x00800000) ? o + 8 + (w & 0xFFF) : o + 8 - (w & 0xFFF); int r = (w >> 12) & 15;
                literal(q, p);
                if (p + 4 <= c->n && !(p & 3)) { val[r] = r32(c->rom + p); edad[r] = 0; if (val[r] & 1) puntero(q, p, val[r]); }
            } else if ((w & 0x0FFF0000) == 0x028F0000) {                   /* add rX, pc, #n */
                uint32_t rot = ((w >> 8) & 15) * 2, v = rot ? (w & 255) >> rot | (w & 255) << (32 - rot) : (w & 255);
                int r = (w >> 12) & 15; val[r] = ROM + o + 8 + v; edad[r] = 0;
            } else if (w == 0xE1A0E00F) mov_lr = 2;                       /* mov lr, pc */
            else if ((w & 0x0FFFFFF0) == 0x012FFF10) {                    /* bx rX */
                int r = (int)(w & 15);
                if (edad[r] <= 8 && val[r] != NADA) { uint32_t t = off_de(c, val[r] & ~1u); int m = (int)(val[r] & 1); if (t != NADA && (m || !(t & 3)) && destino_ok(q, t, m)) { pon_bit(q->etiq, t); empuja(q, t, m); } }
                if (mov_lr) fin = 0;
            } else if ((w & 0x0FFFFFF0) == 0x079FF100) lee_tabla(q, o + 8, 0, 0, 1);   /* ldr pc, [pc, rX, lsl #2]: la tabla detras */
        }
        if (mov_lr) mov_lr--;
        if (fin) break;
        o += (uint32_t)l;
        if (o >= c->n || banco_de(c, o) != banco_de(c, o - 1)) break;
    }
}
static void vacia(struct mc *q) { while (q->np >= 2) { int m = (int)q->pila[--q->np]; uint32_t t = q->pila[--q->np]; if (!bit(q->mirado, t)) traza(q, t, m); } }
/* las tablas de punteros a funciones Thumb sueltas por la ROM: 4 o mas palabras seguidas, impares, que llevan a codigo */
static void tablas_sueltas(struct mc *q)
{
    struct cap *c = q->c;
    for (uint32_t o = 0; o + 16 <= c->n; o += 4) {
        uint32_t v = r32(c->rom + o);
        if (!(v & 1) || (v >> 24) != 8 || c->pv[o >> 2]) continue;
        uint32_t k = 0; while (o + k * 4 + 4 <= c->n && k < 4) { uint32_t w = r32(c->rom + o + k * 4); if (!(w & 1) || (w >> 24) != 8 || off_de(c, w & ~1u) == NADA) break; k++; }
        if (k < 4) continue;
        uint32_t n = lee_tabla(q, o, 1, 1, 4);
        if (n) { vacia(q); o += (n - 1) * 4; }
    }
}
static void marca_codigo(struct cap *c, const struct region *rg, uint32_t nr, uint8_t *codigo, uint8_t *etiq)
{
    uint32_t nb = c->n / 8 + 1;
    struct mc q; dzero(&q, sizeof q); q.c = c; q.codigo = codigo; q.dentro = codigo + nb; q.etiq = etiq; q.cap = 262144;
    q.mirado = (uint8_t *)deco_alloc(nb); q.pila = (uint32_t *)deco_alloc(q.cap * 4);
    c->estaticos = c->tablas = c->entradas = c->literales = c->punteros = 0;
    dzero(c->pv, c->n / 4 + 1);
    for (uint32_t o = 0; o < c->n; o++) c->mx[o] &= (uint8_t)(MX_EA | MX_ET);
    if (q.mirado && q.pila) {
        dzero(q.mirado, nb);
        /* las regiones (graficos, paletas) no son codigo: van como datos ya marcados */
        uint8_t *en_rg = (uint8_t *)deco_alloc(nb);
        if (en_rg) { dzero(en_rg, nb); for (uint32_t i = 0; i < nr; i++) for (uint32_t k = 0; k < rg[i].len; k++) pon_bit(en_rg, rg[i].off + k); }
        /* lo ejecutado primero, en su modo */
        for (uint32_t o = 0; o < c->n; o += 2) {
            if (!bit(c->ini_b, o) || bit(q.dentro, o) || (en_rg && bit(en_rg, o))) continue;
            int m = (c->mx[o] & MX_ET) ? 1 : 0;
            int l = instr_ok(c, o, m, 0, 0); if (!l) continue;
            int choca = 0; for (int x = 0; x < l; x++) if (en_rg && bit(en_rg, o + (uint32_t)x)) choca = 1;
            if (choca) continue;
            pon_bit(codigo, o); for (int x = 1; x < l; x++) pon_bit(q.dentro, o + (uint32_t)x);
        }
        /* lo de las regiones, como si fuera de codigo ya visto (para que nada se meta) */
        if (en_rg) for (uint32_t i = 0; i < nr; i++) for (uint32_t k = 0; k < rg[i].len; k++) pon_bit(q.dentro, rg[i].off + k);
        for (uint32_t o = 0; o < c->n; o += 2) if (bit(codigo, o) && bit(c->ini_b, o) && !bit(q.mirado, o)) { traza(&q, o, (c->mx[o] & MX_ET) ? 1 : 0); vacia(&q); }
        tablas_sueltas(&q);
        vacia(&q);
        if (en_rg) { for (uint32_t i = 0; i < nr; i++) for (uint32_t k = 0; k < rg[i].len; k++) quita_bit(q.dentro, rg[i].off + k); deco_free(en_rg); }
    }
    if (q.pila) deco_free(q.pila);
    if (q.mirado) deco_free(q.mirado);
}

/* ---------------------------------------------------------------- los graficos que no se vieron (tiles de 4 bits de la GBA) */
static int teja_parece(const uint8_t *b)
{
    int ceros = 0, unos = 0, txt = 0, fuera = 0, inc = 0;
    for (int k = 0; k < 32; k++) {
        if (!b[k]) ceros++; else if (b[k] == 0xFF) unos++;
        if (b[k] >= 0x20 && b[k] < 0x7F) { txt++; if ((b[k] & 15) < 2 || (b[k] & 15) > 7) fuera++; }
        if (k < 31 && b[k + 1] == (uint8_t)(b[k] + 1)) inc++;
    }
    if (ceros >= 24 || unos >= 24) return -1;
    uint8_t p[64]; teja_lee(TEJA_GBA, b, p); int nz = 0; uint32_t usados = 0;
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
    uint8_t p[64]; teja_lee(TEJA_GBA, b, p);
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
    for (uint32_t i = 0; i < nb; i++) ocupa[i] = (uint8_t)(codigo[i] | codigo[nb + i] | c->ejec[i]);
    for (uint32_t o = 0; o < c->n; o += 4) if (c->pv[o >> 2]) for (uint32_t k = 0; k < 4 && o + k < c->n; k++) pon_bit(ocupa, o + k);
    for (uint32_t i = 0; i < nr; i++) for (uint32_t k = 0; k < rg[i].len; k++) pon_bit(ocupa, rg[i].off + k);
    for (uint32_t k = 0; k < 0xC0 && k < c->n; k++) pon_bit(ocupa, k);  /* la cabecera */
    uint32_t nuevas = 0;
    for (uint32_t fase = 0; fase < 32 && nr < maxr; fase += 4) {
        for (uint32_t o = fase; o + 32 <= c->n && nr < maxr; ) {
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
                struct region *r = &rg[nr++]; r->off = ini; r->len = n * 32; r->tipo = RG_GRAF; r->ntejas = n;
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
static void nombre_etiq(char *o, uint32_t off) { struct tx t; dzero(&t, sizeof t); tx_c(&t, 'L'); tx_hex(&t, ROM + off, 8); dcp(o, t.d ? t.d : "L", 24); tx_libera(&t); }
static const char *etiqueta(void *ctx, uint32_t d)
{
    struct gen *gn = (struct gen *)ctx;
    if (gn->intento) return 0;
    uint32_t t = off_de(gn->c, d);
    if (t == NADA || ROM + t != d || !bit(gn->etiq, t)) return 0;
    nombre_etiq(gn->nom, t);
    return gn->nom;
}
static int cifras(const struct cap *c) { return c->nu > 256 ? 3 : 2; }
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
    uint32_t tot[COB_N] = { 0 }, ej = 0, n = c->n;
    for (uint32_t u = 0; u < c->nu; u++) for (int k = 0; k < COB_N; k++) tot[k] += cob[u * COB_N + k];
    for (uint32_t i = 0; i < c->n; i++) if (bit(c->ejec, i)) ej++;
    tx_pon(&t, "# cobertura.txt: cu\303\241nto de la ROM ha entendido el Deconstructor de SOMA\n\n");
    tx_pon(&t, "c\303\263mo se jug\303\263:\n");
    tx_pon(&t, "  30 segundos con pulsaciones a ratos (1.800 cuadros)\n");
    tx_pon(&t, "  y despu\303\251s, explorando por ramas: "); tx_num(&t, c->cuadros_expl); tx_pon(&t, " cuadros en "); tx_num(&t, c->tramos);
    tx_pon(&t, " tramos de 4 s; "); tx_num(&t, c->tramos_nuevos); tx_pon(&t, " dieron c\303\263digo nuevo y de ellos salieron "); tx_num(&t, c->ramas);
    tx_pon(&t, " ramas (partidas guardadas)\n");
    tx_pon(&t, "  instrucciones ejecutadas: "); tx_num(&t, c->nejec); tx_pon(&t, " ("); tx_num(&t, c->ejec_base); tx_pon(&t, " en los 30 segundos y ");
    tx_num(&t, c->nejec - c->ejec_base); tx_pon(&t, " m\303\241s explorando)\n\n");
    tx_pon(&t, "lo que se sigui\303\263 sin ejecutarlo (en ARM y en Thumb):\n");
    tx_pon(&t, "  instrucciones encontradas siguiendo el c\303\263digo: "); tx_num(&t, c->estaticos); tx_c(&t, '\n');
    tx_pon(&t, "  palabras que carga ldr [pc] (literales): "); tx_num(&t, c->literales); tx_pon(&t, "; de ellas, direcciones de c\303\263digo: "); tx_num(&t, c->punteros); tx_c(&t, '\n');
    tx_pon(&t, "  tablas de saltos y de punteros a funciones: "); tx_num(&t, c->tablas); tx_pon(&t, "; "); tx_num(&t, c->entradas); tx_pon(&t, " entradas en total\n\n");
    tx_pon(&t, "en toda la ROM ("); tx_num(&t, n); tx_pon(&t, " bytes):\n");
    static const char *const NOM[COB_N] = { "c\303\263digo (instrucciones)", "literales, tablas y punteros", "gr\303\241ficos (PNG editables)", "paletas", "datos sin saber qu\303\251 son" };
    for (int k = 0; k < COB_N; k++) { tx_pon(&t, "  "); pct(&t, tot[k], n); tx_c(&t, ' '); tx_pon(&t, NOM[k]); tx_pon(&t, " ("); tx_num(&t, tot[k]); tx_pon(&t, " bytes)\n"); }
    tx_pon(&t, "  "); pct(&t, ej, n); tx_pon(&t, " se ejecut\303\263 al jugar\n");
    if (c->parece_zonas) { tx_pon(&t, "  de los gr\303\241ficos, "); tx_num(&t, c->parece_tejas); tx_pon(&t, " tiles en "); tx_num(&t, c->parece_zonas);
                           tx_pon(&t, " zonas no se vieron al jugar pero lo parecen (tiles/parece_*.png)\n"); }
    uint32_t vacio = 0; for (uint32_t i = 0; i < c->n; ) { uint8_t v = c->rom[i]; uint32_t j = i; while (j < c->n && c->rom[j] == v) j++; if (j - i >= 64 && (v == 0xFF || v == 0x00)) vacio += j - i; i = j; }
    tx_pon(&t, "  de los datos, "); tx_num(&t, vacio); tx_pon(&t, " bytes son relleno ($FF o $00 seguidos): sitio libre del cartucho\n\n");
    tx_pon(&t, "trozo a trozo de 64 KB (c\303\263digo, literales, gr\303\241ficos, paletas, datos, ejecutado; d\303\263nde se ve):\n");
    for (uint32_t u = 0; u < c->nu; u++) {
        uint32_t ini = u * UNIDAD, fin = ini + UNIDAD > c->n ? c->n : ini + UNIDAD, eb = 0;
        for (uint32_t i = ini; i < fin; i++) if (bit(c->ejec, i)) eb++;
        tx_pon(&t, "  rom_"); tx_hex(&t, u, cifras(c)); tx_c(&t, ':');
        for (int k = 0; k < COB_N; k++) pct(&t, cob[u * COB_N + k], fin - ini);
        tx_pon(&t, "   ej."); pct(&t, eb, fin - ini); tx_pon(&t, "   $"); tx_hex(&t, ROM + ini, 8); tx_c(&t, '\n');
    }
    tx_pon(&t, "\nLo que queda como datos puede ser c\303\263digo al que no se lleg\303\263, gr\303\241ficos y m\303\272sica comprimidos (casi todo, en la GBA),\n");
    tx_pon(&t, "textos o mapas. Se monta igual y se puede editar a mano.\n");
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
    else dzero(c->pv, c->n / 4 + 1);
    for (uint32_t o = 0; o < c->n; o++) if (bit(etiq, o) && !bit(codigo, o)) quita_bit(etiq, o);
    struct gen gn; dzero(&gn, sizeof gn); gn.c = c; gn.etiq = etiq; gn.intento = intento;
    uint32_t ir = 0;
    for (uint32_t u = 0; u < c->nu; u++) {
        uint32_t ini = u * UNIDAD, fin = ini + UNIDAD > c->n ? c->n : ini + UNIDAD;
        struct tx t; dzero(&t, sizeof t);
        tx_pon(&t, "; codigo/rom_"); tx_hex(&t, u, cifras(c)); tx_pon(&t, ".asm: el trozo "); tx_num(&t, u); tx_pon(&t, " de la ROM (64 KB, $"); tx_hex(&t, ini, 7);
        tx_pon(&t, "-$"); tx_hex(&t, fin - 1, 7); tx_pon(&t, "), que el ARM7TDMI ve en $"); tx_hex(&t, ROM + ini, 8); tx_pon(&t, ".\n");
        tx_pon(&t, "; Hecho por el Deconstructor de SOMA. Lo que se ejecut\303\263 al jugar (y lo que se sigue de ah\303\255) va como instrucciones,\n");
        tx_pon(&t, "; en ARM o en Thumb (las directivas arm y thumb dicen cu\303\241l); lo dem\303\241s, como datos (db). Las palabras que carga ldr [pc]\n");
        tx_pon(&t, "; van como dd (con la etiqueta si llevan a c\303\263digo: +1 si es Thumb). Las etiquetas (L08001234) son la direcci\303\263n.\n");
        tx_pon(&t, "; Se puede editar: \302\253Reconstruir\302\273 lo vuelve a montar (y rehace el byte de comprobaci\303\263n de la cabecera).\n\n");
        tx_pon(&t, "    rom $"); tx_hex(&t, ini, 7); tx_pon(&t, "\n    org $"); tx_hex(&t, ROM + ini, 8); tx_pon(&t, "\n\n");
        uint8_t pend[16]; uint32_t np = 0; int modo_act = -1;
        while (ir < nr && rg[ir].off + rg[ir].len <= ini) ir++;
        for (uint32_t o = ini; o < fin; ) {
            int en_rg = ir < nr && rg[ir].off == o;
            uint32_t sig = ir < nr && rg[ir].off < fin ? rg[ir].off : fin;
            int pv = !en_rg && !(o & 3) && o + 4 <= sig ? c->pv[o >> 2] : 0;
            int l = 0, md = 0;
            if (!en_rg && !pv && bit(codigo, o)) { md = modo_de(c, o); l = instr_ok(c, o, md, 0, 0); if (o + (uint32_t)l > sig) l = 0; for (int x = 1; x < l; x++) if (!((o + (uint32_t)x) & 3) && c->pv[(o + (uint32_t)x) >> 2]) l = 0; }
            int lab = !intento && !en_rg && l && bit(etiq, o);
            if ((en_rg || pv || l || np == 16 || (o == 0xA0 && c->n >= 0xC0)) && np) { dato_linea(&t, pend, np); r->datos += np; cob[u * COB_N + COB_DATOS] += np; np = 0; }
            if (o == 0xA0 && c->n >= 0xC0) tx_pon(&t, "    ; la cabecera: el t\303\255tulo, el c\303\263digo del juego, el fabricante y el byte de comprobaci\303\263n ($BD)\n");
            if (l && md != modo_act) { tx_pon(&t, md ? "    thumb\n" : "    arm\n"); modo_act = md; }
            if (lab) { char e[24]; nombre_etiq(e, o); tx_pon(&t, e); tx_pon(&t, ":\n"); }
            if (en_rg) {
                struct region *q = &rg[ir];
                if (q->tipo == RG_GRAF) {
                    if (q->archivo[6] == 'p') tx_pon(&t, "    ; parecen gr\303\241ficos: no se vieron al jugar\n");
                    tx_pon(&t, "    incpng \""); tx_pon(&t, q->archivo); tx_pon(&t, "\", gba, "); tx_num(&t, q->ntejas); tx_c(&t, '\n');
                } else { tx_pon(&t, "    incpal \""); tx_pon(&t, q->archivo); tx_pon(&t, "\", "); tx_num(&t, q->len / 2); tx_c(&t, '\n'); }
                cob[u * COB_N + (q->tipo == RG_GRAF ? COB_GRAF : COB_OTRO)] += q->len;
                o += q->len; ir++; continue;
            }
            if (pv) {
                uint32_t v = r32(c->rom + o), tt = off_de(c, v & ~1u);
                tx_pon(&t, "    dd ");
                int con = !intento && (pv == PV_ARM || pv == PV_THUMB) && tt != NADA && ROM + tt == (v & ~1u) && bit(etiq, tt);
                if (con) { char e1[24]; nombre_etiq(e1, tt); tx_pon(&t, e1); if (v & 1) tx_pon(&t, "+1"); tx_pon(&t, pv == PV_THUMB ? "    ; c\303\263digo Thumb\n" : "    ; c\303\263digo ARM\n"); }
                else { tx_c(&t, '$'); tx_hex(&t, v, 8); tx_c(&t, '\n'); }
                cob[u * COB_N + COB_TABLA] += 4; o += 4; continue;
            }
            if (l) {
                char ins[96]; arm_dis(c->rom + o, fin - o, ROM + o, md, ins, sizeof ins, etiqueta, &gn, 0, 0);
                tx_pon(&t, "    "); tx_pon(&t, ins); tx_c(&t, '\n');
                cob[u * COB_N + COB_CODIGO] += (uint32_t)l;
                r->instrucciones++; o += (uint32_t)l; continue;
            }
            pend[np++] = c->rom[o]; o++;
            if (o == 0xC0 && np) { dato_linea(&t, pend, np); r->datos += np; cob[u * COB_N + COB_DATOS] += np; np = 0; }
        }
        if (np) { dato_linea(&t, pend, np); r->datos += np; cob[u * COB_N + COB_DATOS] += np; }
        char ruta[40]; struct tx rn; dzero(&rn, sizeof rn); tx_pon(&rn, "codigo/rom_"); tx_hex(&rn, u, cifras(c)); tx_pon(&rn, ".asm"); dcp(ruta, rn.d ? rn.d : "", sizeof ruta); tx_libera(&rn);
        if (mfs_texto(m, ruta, &t)) { deco_free(codigo); deco_free(etiq); deco_free(cob); return DECO_E_MEMORIA; }
        tx_pon(mapa, "archivo "); tx_pon(mapa, ruta); tx_c(mapa, '\n');
        r->codigo_archivos++;
    }
    int x = cobertura(c, m, cob);
    deco_free(codigo); deco_free(etiq); deco_free(cob);
    return x ? DECO_E_MEMORIA : 0;
}

/* ---------------------------------------------------------------- el sonido: WAV por escenas */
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

/* ---------------------------------------------------------------- la cabecera */
static uint8_t comprobacion(const uint8_t *r) { uint8_t s = 0; for (int i = 0xA0; i <= 0xBC; i++) s = (uint8_t)(s - r[i]); return (uint8_t)(s - 0x19); }
void deco_gba_sumas(uint8_t *rom, uint32_t n) { if (n >= 0xC0) rom[0xBD] = comprobacion(rom); }
static void texto_cab(struct tx *t, const uint8_t *r, uint32_t a, uint32_t n) { for (uint32_t i = 0; i < n; i++) tx_c(t, r[a + i] >= 0x20 && r[a + i] < 0x7F ? (char)r[a + i] : ' '); }

/* ---------------------------------------------------------------- todo */
static const char *const LEEME =
    "El Deconstructor de SOMA (Game Boy Advance)\n"
    "===========================================\n\n"
    "Esta carpeta es un juego desmontado. Con ella se vuelve a montar la ROM: en la ficha del juego, \302\253Reconstruir\302\273\n"
    "(o en la Terminal: megadrive reconstruye <juego>). Sin tocar nada, la ROM sale id\303\251ntica a la original.\n\n"
    "juego.txt      los datos del juego (la cabecera: t\303\255tulo, c\303\263digo, fabricante, versi\303\263n, el byte de comprobaci\303\263n) y su ficha\n"
    "mapa.txt       qu\303\251 hay en cada trozo de la ROM y en qu\303\251 archivo. No lo cambies.\n"
    "codigo/        el programa en ensamblador del ARM7TDMI, un archivo por trozo de 64 KB, con la direcci\303\263n en que se ve\n"
    "               ($08000000...). Lo que se ejecut\303\263 al jugar va como instrucciones, en ARM o en Thumb (las directivas arm\n"
    "               y thumb); lo dem\303\241s, como datos (db), y las palabras que carga ldr [pc], como dd. Se puede editar.\n"
    "               Directivas: rom, org, arm, thumb, db, dw, dd, ds, incpng (tiles de un PNG), incpal, incbin.\n"
    "tiles/         los gr\303\241ficos que est\303\241n en la ROM tal cual (tiles de 8x8 y 16 colores), 16 por fila, en grises (blanco\n"
    "               el color 0). parece_*.png: datos que no se vieron pero tienen forma de tiles. no_en_rom.png: los que se\n"
    "               vieron pero no est\303\241n tal cual (comprimidos: lo normal en la GBA): no se editan aqu\303\255.\n"
    "sprites/       los sprites como se vieron, con sus colores (el rosa es transparente).\n"
    "fondos/        el primer plano de casillas (240x160) con sus colores. Si cambias un sprite o un fondo, el cambio va a sus tiles.\n"
    "paletas/       paletas.png: las que se vieron (512 colores cada una). rom_*.txt: las que est\303\241n en la ROM, un color por\n"
    "               l\303\255nea ($0BGR de 5 bits): se pueden editar.\n"
    "musica/        lo que son\303\263, por escenas, en WAV.\n"
    "cobertura.txt  cu\303\241nto de la ROM es c\303\263digo, literales, gr\303\241ficos o datos, trozo a trozo, y c\303\263mo se explor\303\263.\n"
    "vista_previa.png  un vistazo.\n\n"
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
    if (c->mx) deco_free(c->mx);
    if (c->pv) deco_free(c->pv);
    if (c->tv) deco_free(c->tv);
    if (c->tvh) deco_free(c->tvh);
    if (c->fon_ult) deco_free(c->fon_ult);
    if (c->wav) deco_free(c->wav);
    for (uint32_t i = 0; i < c->nspr; i++) { deco_free(c->spr[i].px); deco_free(c->spr[i].c); }
    for (uint32_t i = 0; i < c->nfon; i++) { deco_free(c->fon[i].px); deco_free(c->fon[i].c); }
}
static void dos(struct tx *t, uint32_t v) { if (v < 100) tx_c(t, '0'); if (v < 10) tx_c(t, '0'); tx_num(t, v); }
void deco_gba_suelta(void *cap) { struct cap *c = (struct cap *)cap; if (c) { libera_cap(c); deco_free(c); } }

int deco_gba_deshace(const uint8_t *rom, uint32_t n, const char *nombre, const char *ficha, const struct deco_es *es,
                     struct mfs *m, struct deco_res *r, char *err, uint32_t cap_err, int intento, void **captura)
{
    if (n < 0xC0 || n > GBA_ROM_MAX || rom[0xB2] != 0x96) { derr(err, cap_err, "Esta ROM no es de Game Boy Advance (o es demasiado grande).", "", ""); return DECO_E_ROM; }
    struct cap *c = (struct cap *)*captura;
    if (c) for (uint32_t i = 0; i < c->ntv; i++) c->tv[i].off = -1;
    else {
        c = (struct cap *)deco_alloc((uint32_t)sizeof *c);
        if (!c) return DECO_E_MEMORIA;
        dzero(c, sizeof *c);
        c->rom = rom; c->n = n; c->nu = (n + UNIDAD - 1) / UNIDAD;
        c->s = (struct gba *)deco_alloc((uint32_t)sizeof(struct gba));
        c->ejec = (uint8_t *)deco_alloc(n / 8 + 1); c->ini_b = (uint8_t *)deco_alloc(n / 8 + 1); c->mx = (uint8_t *)deco_alloc(n); c->pv = (uint8_t *)deco_alloc(n / 4 + 1);
        c->tv = (struct tv *)deco_alloc(TV_MAX * (uint32_t)sizeof(struct tv)); c->tvh_cap = TV_MAX * 2; c->tvh = (uint32_t *)deco_alloc(c->tvh_cap * 4);
        c->fon_ult = (uint32_t *)deco_alloc(600 * 4);
        if (!c->s || !c->ejec || !c->ini_b || !c->mx || !c->pv || !c->tv || !c->tvh || !c->fon_ult) { libera_cap(c); deco_free(c); return DECO_E_MEMORIA; }
        dzero(c->s, sizeof(struct gba)); dzero(c->ejec, n / 8 + 1); dzero(c->ini_b, n / 8 + 1); dzero(c->mx, n); dzero(c->pv, n / 4 + 1); dzero(c->tvh, c->tvh_cap * 4);
        for (int i = 0; i < 600; i++) c->fon_ult[i] = 0xFFFFFFFFu;
        int x = juega(c, es);
        if (x) { if (x == DECO_E_ROM) derr(err, cap_err, "La consola no arranca con esta ROM.", "", ""); libera_cap(c); deco_free(c); return x; }
        *captura = c;
    }
    if (es->fase) es->fase(es->ctx, DECO_F_GRAFICOS, 0);
    for (uint32_t i = 0; i < n; i++) if (bit(c->ejec, i)) r->ejecutado++;
    struct region *rg = (struct region *)deco_alloc(8192 * (uint32_t)sizeof *rg);
    if (!rg) return DECO_E_MEMORIA;
    uint32_t nr = 0;
    if (intento < 2) { nr = busca_tiles(c, rg, nr, 8192); nr = busca_paletas(c, rg, nr, 8192); }
    c->parece_zonas = c->parece_tejas = 0;
    if (intento < 2) nr = parecen_graficos(c, rg, nr, 8192);
    r->rom_tam = n; r->tiles_vistos = c->ntv; r->sprites = c->nspr; r->fondos = c->nfon; r->paletas = c->npal;
    int fallo = 0;
    const uint32_t *G = grises16();
    for (uint32_t i = 0; i < nr && !fallo; i++) {
        struct region *q = &rg[i];
        if (q->tipo == RG_GRAF) {
            uint32_t w, h; uint32_t *px = hoja_hace(TEJA_GBA, rom + q->off, q->ntejas, G, &w, &h);
            if (!px || mfs_png(m, q->archivo, px, w, h)) fallo = 1;
            if (px) deco_free(px);
            r->graficos++; r->tiles_rom += q->ntejas;
        } else {
            struct tx t; dzero(&t, sizeof t);
            tx_pon(&t, "; paletas de la Game Boy Advance que est\303\241n en la ROM ($"); tx_hex(&t, q->off, 7); tx_pon(&t, "): un color por l\303\255nea, en el\n");
            tx_pon(&t, "; formato de la consola: $0BGR con 5 bits por color (azul, verde, rojo). Al lado, como #RRGGBB.\n");
            for (uint32_t k = 0; k < q->len / 2; k++) {
                uint32_t v = r16(rom + q->off + k * 2);
                if (k && k % 16 == 0) tx_c(&t, '\n');
                tx_c(&t, '$'); tx_hex(&t, v, 4); tx_pon(&t, "    ; #"); tx_hex(&t, rgb555(v) & 0xFFFFFF, 6); tx_c(&t, '\n');
            }
            if (mfs_texto(m, q->archivo, &t)) fallo = 1;
            r->paletas++;
        }
    }
    {   uint32_t nf = 0; for (uint32_t i = 0; i < c->ntv; i++) if (c->tv[i].off < 0) nf++;
        r->tiles_fuera = nf;
        if (nf && !fallo) {
            uint8_t *d = (uint8_t *)deco_alloc(nf * 32);
            if (d) { uint32_t k = 0; for (uint32_t i = 0; i < c->ntv; i++) if (c->tv[i].off < 0) dmov(d + 32 * k++, c->tv[i].b, 32);
                     uint32_t w, h; uint32_t *px = hoja_hace(TEJA_GBA, d, nf, G, &w, &h);
                     if (!px || mfs_png(m, "tiles/no_en_rom.png", px, w, h)) fallo = 1;
                     if (px) deco_free(px);
                     deco_free(d); }
        }
    }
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
            tx_pon(&vis, "vista \""); tx_pon(&vis, ruta); tx_pon(&vis, "\" gba\n");
            for (uint32_t k = 0; k < v->nc; k++) {
                const struct celda *q = &v->c[k]; int32_t off = c->tv[q->tv].off;
                if (off < 0) continue;
                tx_pon(&vis, "c "); tx_num(&vis, q->x); tx_c(&vis, ' '); tx_num(&vis, q->y); tx_c(&vis, ' '); tx_hex(&vis, (uint32_t)off, 7); tx_c(&vis, ' '); tx_num(&vis, q->fl); tx_c(&vis, ' ');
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
                uint32_t col = rgb555(r16(c->pal[p] + k * 2) & 0x7FFF);
                for (uint32_t y = 0; y < 6; y++) for (uint32_t x = 0; x < 6; x++) px[(p * 196 + (k / 16) * 6 + y) * w + (k % 16) * 6 + x] = col;
            }
            if (mfs_png(m, "paletas/paletas.png", px, w, h)) fallo = 1;
            deco_free(px);
        }
    }
    if (!fallo) { if (es->fase) es->fase(es->ctx, DECO_F_SONIDO, 0); r->musicas = musica(c, m); }
    struct tx mapa_t; dzero(&mapa_t, sizeof mapa_t);
    int bien = n >= 0xC0 && comprobacion(rom) == rom[0xBD];
    if (!fallo) {
        if (es->fase) es->fase(es->ctx, DECO_F_CODIGO, 0);
        tx_pon(&mapa_t, "# mapa.txt: lo que lee el Deconstructor de SOMA para volver a montar la ROM. No lo cambies.\n");
        tx_pon(&mapa_t, "formato: 1\nconsola: gba\nrom: "); tx_num(&mapa_t, n); tx_pon(&mapa_t, "\ncpu: arm7tdmi\n");
        tx_pon(&mapa_t, bien ? "sumas: si\n" : "sumas: no   (la ROM original no tra\303\255a bien el byte de comprobaci\303\263n: se deja como est\303\251)\n");
        struct tx cod; dzero(&cod, sizeof cod);
        if (hace_codigo(c, rg, nr, m, intento, r, &cod)) fallo = 1;
        tx_pon(&mapa_t, "resumen:");
        uint32_t v[] = { r->codigo_archivos, r->instrucciones, r->datos, r->graficos, r->tiles_rom, r->tiles_vistos, r->tiles_fuera, r->sprites, r->fondos, r->paletas, r->musicas, r->ondas, r->ejecutado, n };
        for (uint32_t i = 0; i < sizeof v / sizeof v[0]; i++) { tx_c(&mapa_t, ' '); tx_num(&mapa_t, v[i]); }
        tx_pon(&mapa_t, "\n# codigo, en este orden\n");
        tx_pon(&mapa_t, cod.d ? cod.d : ""); tx_libera(&cod);
        tx_pon(&mapa_t, "# los trozos de la ROM que no son codigo ni datos: desde hasta tipo archivo\n");
        for (uint32_t i = 0; i < nr; i++) { tx_pon(&mapa_t, "trozo "); tx_hex(&mapa_t, rg[i].off, 7); tx_c(&mapa_t, ' '); tx_hex(&mapa_t, rg[i].off + rg[i].len, 7); tx_pon(&mapa_t, rg[i].tipo == RG_GRAF ? " graficos " : " paleta "); tx_pon(&mapa_t, rg[i].archivo); tx_c(&mapa_t, '\n'); }
        if (mfs_texto(m, "mapa.txt", &mapa_t)) fallo = 1;
    }
    if (mapa_t.d) tx_libera(&mapa_t);
    if (!fallo) {
        struct tx t; dzero(&t, sizeof t);
        tx_pon(&t, "# juego.txt: hecho por el Deconstructor de SOMA (formato 1)\n");
        tx_pon(&t, "titulo: "); tx_pon(&t, nombre); tx_pon(&t, "\nconsola: Game Boy Advance\n");
        tx_pon(&t, "tama\303\261o: "); tx_num(&t, n); tx_pon(&t, " bytes\ncrc32: "); tx_hex(&t, deco_crc32(rom, n), 8); tx_pon(&t, "\nsha256: "); tx_sha(&t, rom, n); tx_c(&t, '\n');
        tx_pon(&t, "titulo interno: "); texto_cab(&t, rom, 0xA0, 12); tx_pon(&t, "\ncodigo del juego: "); texto_cab(&t, rom, 0xAC, 4);
        tx_pon(&t, "\nfabricante: "); texto_cab(&t, rom, 0xB0, 2); tx_pon(&t, "\nversion: "); tx_num(&t, rom[0xBC]);
        tx_pon(&t, "\nbyte de comprobacion: $"); tx_hex(&t, rom[0xBD], 2); tx_pon(&t, bien ? " (bien)\n" : " (no cuadra)\n");
        tx_pon(&t, "\n# c\303\263mo se hizo\njugado: "); tx_num(&t, CUADROS); tx_pon(&t, " cuadros (30 segundos) con pulsaciones a ratos, y ");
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
                           escala(px, W, 4, 4, 180, 120, c->fon[mj].px, 240, 160); }
            uint32_t x = 190, y = 4, alto = 0;
            for (uint32_t i = 0; i < c->nspr; i++) {
                uint32_t w = c->spr[i].w, h = c->spr[i].h; if (w <= 32 && h <= 32) { w *= 2; h *= 2; }
                if (x + w > W - 4) { x = 190; y += alto + 4; alto = 0; }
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
