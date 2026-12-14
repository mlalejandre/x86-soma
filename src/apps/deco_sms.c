/* SOMA_778_DECO_SMS: la Master System y la Game Gear en el Deconstructor (ver deco.h), con todo desde el principio (como la NES
 * en el 777):
 *  1. Se juega solo 30 segundos (1800 cuadros) con pulsaciones de mando a ratos: sms.c avisa de cada instruccion del Z80 (que
 *     bytes de la ROM se ejecutan y en que ventana: el mapeador de Sega cambia los bancos de 16 KB) y de lo que se manda al
 *     SN76489 (para el VGM); cada 6 cuadros se mira el VDP (tiles de 4 bits en cuatro planos, paletas, sprites y el fondo). Luego
 *     se explora por ramas, como en el 774.
 *  2. Los tiles vistos se buscan en la ROM (regiones tiles/rom_, incpng sms); y las zonas con forma de tiles que no se vieron
 *     (parece_).
 *  3. El codigo: un archivo por banco de 16 KB (codigo/banco_XX.asm), con la direccion en que se ejecuto ($0000, $4000 o $8000) y
 *     el ensamblador del Z80 de deco_z80.c. Se sigue desde lo ejecutado, los vectores (rst $38, NMI en $0066) y las tablas de
 *     saltos (ld hl, tabla ... jp (hl), y las que van detras de una llamada a un despachador: pop hl ... jp (hl)).
 *  4. cobertura.txt, banco a banco. La suma de la cabecera "TMR SEGA" se rehace al montar si la original estaba bien. */
#include "deco.h"
#include "deco_int.h"
#include "sms.h"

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
#define TABLA_MAX 128
#define UNIDAD    0x4000u
#define NADA      0xFFFFFFFFu
#define TRANSP    0xFFFF00FFu
#define CPU_HZ    3579545u

struct tv { uint8_t b[32]; uint32_t h; int32_t off; };
struct celda { uint16_t x, y; uint32_t tv; uint8_t fl; uint32_t col[16]; uint32_t hash; };
struct vista { uint32_t *px; uint16_t w, h; struct celda *c; uint32_t nc; uint32_t firma; };
struct ev { uint32_t t; uint8_t puerto, v; };
struct cap {
    struct sms *s; const uint8_t *rom; uint32_t n;
    uint32_t ini, nu; int gg;                                         /* ini: 512 si trae la cabecera de una copiadora */
    uint8_t *ejec, *ini_b;
    uint32_t (*vent)[3]; uint8_t *visto; uint32_t vb;
    uint32_t *dmap, dmap_cap, ndmap;
    struct tv *tv; uint32_t ntv; uint32_t *tvh, tvh_cap;
    struct vista spr[SPR_MAX]; uint32_t nspr;
    struct vista fon[FON_MAX]; uint32_t nfon; uint32_t *fon_ult;
    uint8_t pal[PAL_MAX][64]; uint32_t npal;
    struct ev *ev; uint32_t nev;
    int16_t *wav; uint32_t nwav, capwav;
    int sin_mem;
    uint32_t nejec, ejec_base, cuadros_expl, tramos, tramos_nuevos, ramas;
    uint32_t estaticos, vectores, tablas, entradas, despachos, parece_zonas, parece_tejas;
    uint8_t *tabw;                                                   /* las palabras de las tablas de saltos */
    int fijo[3], org[512];
};
static int bit(const uint8_t *m, uint32_t i) { return m[i >> 3] >> (i & 7) & 1; }
static void pon_bit(uint8_t *m, uint32_t i) { m[i >> 3] |= (uint8_t)(1u << (i & 7)); }
static void quita_bit(uint8_t *m, uint32_t i) { m[i >> 3] &= (uint8_t)~(1u << (i & 7)); }
static int trivial(const uint8_t *b, uint32_t n) { for (uint32_t i = 1; i < n; i++) if (b[i] != b[0]) return 0; return 1; }
static const uint32_t *grises16(void) { static uint32_t g[16]; for (int i = 0; i < 16; i++) { uint32_t v = (uint32_t)(255 - i * 255 / 15); g[i] = 0xFF000000u | v << 16 | v << 8 | v; } return g; }

/* ---------------------------------------------------------------- donde esta cada cosa */
static uint32_t banco_de(const struct cap *c, uint32_t o) { return (o - c->ini) / UNIDAD; }
static int en_rom(const struct cap *c, uint32_t o) { return o >= c->ini && o < c->n; }
static uint32_t fin_banco(const struct cap *c, uint32_t o) { uint32_t f = c->ini + (banco_de(c, o) + 1) * UNIDAD; return f > c->n ? c->n : f; }
static uint32_t base_de(const struct cap *c, uint32_t u) { return (uint32_t)c->org[u] * 0x4000u; }
static uint16_t dir_de(const struct cap *c, uint32_t o) { return (uint16_t)(base_de(c, banco_de(c, o)) + ((o - c->ini) & (UNIDAD - 1))); }
static uint32_t off_de(const struct cap *c, uint32_t u, uint16_t d)
{
    if (d >= 0xC000) return NADA;
    if (d < 0x400) return c->ini + d;                                /* el primer KB, siempre el banco 0 */
    int w = d >> 14;
    uint32_t t = NADA;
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
static int salto_abs(uint8_t op) { return op == 0xC3 || op == 0xCD || (op & 0xC7) == 0xC2 || (op & 0xC7) == 0xC4; }
static uint32_t destino(const struct cap *c, uint32_t o, uint16_t d)
{
    uint32_t t = off_de(c, banco_de(c, o), d);
    if (t == NADA && salto_abs(c->rom[o])) t = dmap_busca(c, o);
    return t;
}

/* ---------------------------------------------------------------- jugar */
static void traza_pc(void *ctx, uint16_t pc)
{
    struct cap *c = (struct cap *)ctx;
    uint32_t p = sms_rom_dir(c->s, pc);
    if (p == NADA) return;
    uint32_t o = c->ini + p, u = p / UNIDAD;
    if (pc >= 0x400 && u < c->nu && c->vent[u][pc >> 14] < 0xFFFFFFF0u) c->vent[u][pc >> 14]++;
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
    c->ev[c->nev].t = (uint32_t)((uint64_t)ciclo * 44100u / CPU_HZ); c->ev[c->nev].puerto = (uint8_t)puerto; c->ev[c->nev].v = v; c->nev++;
}
static uint8_t mando(uint32_t f, int gg)
{
    if (f < 90) return 0;
    uint32_t k = f - 90; uint8_t b = 0;
    if (gg && ((k < 600 && k % 120 < 6) || k % 600 < 6)) b |= SMS_PAUSA;   /* el Start de la Game Gear */
    if (k > 200 && k % 37 < 4) b |= SMS_B1;
    if (k > 300 && k % 89 < 3) b |= SMS_B2;
    if (k > 100 && k < 160 && k % 20 < 4) b |= SMS_B1;
    if (k > 240) { uint32_t m = (k / 30) % 8; b |= (uint8_t)(m < 4 ? SMS_DCHA : m == 4 ? SMS_IZQ : m == 5 ? SMS_ARRIBA : m == 6 ? SMS_ABAJO : 0); }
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
static void dibuja(uint32_t *px, uint32_t w, uint32_t x0, uint32_t y0, const uint8_t *tb, int fl, const uint32_t *col, int transp)
{
    uint8_t idx[64]; teja_lee(TEJA_SMS, tb, idx);
    for (int y = 0; y < 8; y++) for (int x = 0; x < 8; x++) {
        uint8_t v = idx[(fl & 2 ? 7 - y : y) * 8 + (fl & 1 ? 7 - x : x)];
        if (transp && !v) continue;
        px[(y0 + (uint32_t)y) * w + x0 + (uint32_t)x] = col[v];
    }
}
static int reversible(const uint8_t *tb, const uint32_t *col)
{
    uint8_t idx[64]; teja_lee(TEJA_SMS, tb, idx);
    for (int i = 0; i < 64; i++) if (color_cerca(col[idx[i]], col, 16) != idx[i]) return 0;
    return 1;
}
static uint32_t celda_hash(const uint32_t *px, uint32_t w, uint32_t x0, uint32_t y0, const uint32_t *col)
{
    uint8_t idx[64];
    for (int y = 0; y < 8; y++) for (int x = 0; x < 8; x++) idx[y * 8 + x] = (uint8_t)color_cerca(px[(y0 + (uint32_t)y) * w + x0 + (uint32_t)x], col, 16);
    return fnv(idx, 64);
}
static void paleta(const struct sms *s, int p, uint32_t *col) { for (int k = 0; k < 16; k++) col[k] = 0xFF000000u | sms_color(s, p * 16 + k); }
static void foto(struct cap *c)
{
    struct sms *s = c->s; const struct sms_vdp *v = &s->vdp;
    { uint8_t p[64]; for (int i = 0; i < 64; i++) p[i] = v->cram[i];
      uint32_t np = c->gg ? 64 : 32;
      if (!trivial(p, np)) { uint32_t j = 0; for (; j < c->npal; j++) { int ig = 1; for (uint32_t x = 0; x < np; x++) if (c->pal[j][x] != p[x]) { ig = 0; break; } if (ig) break; }
                             if (j == c->npal && c->npal < PAL_MAX) dmov(c->pal[c->npal++], p, 64); } }
    if (!(v->reg[1] & 0x40)) return;                                   /* la pantalla apagada */
    uint32_t nt_base = (uint32_t)(v->reg[2] & 0x0E) << 10, sat = (uint32_t)(v->reg[5] & 0x7E) << 7;
    /* los tiles que no pisan el mapa ni la tabla de sprites */
    for (uint32_t t = 0; t < 512; t++) {
        uint32_t a = t * 32;
        if ((a + 32 > nt_base && a < nt_base + 0x700) || (a + 32 > sat && a < sat + 0x100)) continue;
        if (!trivial(v->vram + a, 32)) tv_pon(c, v->vram + a);
    }
    /* los sprites */
    if (c->nspr < SPR_MAX) {
        int alto = v->reg[1] & 2 ? 16 : 8, n = 0, x[64], y[64], grupo[64];
        for (; n < 64; n++) { int yy = v->vram[sat + (uint32_t)n]; if (yy == 0xD0) break; y[n] = yy + 1; x[n] = v->vram[sat + 0x80 + (uint32_t)n * 2] - (v->reg[0] & 8 ? 8 : 0); grupo[n] = n; }
        for (int i = 0; i < n; i++) for (int j = i + 1; j < n; j++) if (y[i] < 192 && y[j] < 192 && x[i] <= x[j] + 8 && x[j] <= x[i] + 8 && y[i] <= y[j] + alto && y[j] <= y[i] + alto) {
            int a = grupo[i], b = grupo[j]; if (a == b) continue;
            for (int k = 0; k < n; k++) if (grupo[k] == b) grupo[k] = a;
        }
        uint32_t col[16]; paleta(s, 1, col); col[0] = TRANSP;
        for (int gr = 0; gr < n && c->nspr < SPR_MAX; gr++) {
            int x0 = 9999, y0 = 9999, x1 = -9999, y1 = -9999, k = 0;
            for (int i = 0; i < n; i++) if (grupo[i] == gr && y[i] < 192) { k++; if (x[i] < x0) x0 = x[i]; if (y[i] < y0) y0 = y[i]; if (x[i] + 8 > x1) x1 = x[i] + 8; if (y[i] + alto > y1) y1 = y[i] + alto; }
            if (!k || x1 - x0 > 64 || y1 - y0 > 64) continue;
            uint32_t w = (uint32_t)(x1 - x0), h = (uint32_t)(y1 - y0);
            uint32_t *px = (uint32_t *)deco_alloc(w * h * 4); struct celda *ce = (struct celda *)deco_alloc((uint32_t)k * 2 * (uint32_t)sizeof *ce);
            if (!px || !ce) { if (px) deco_free(px); if (ce) deco_free(ce); c->sin_mem = 1; return; }
            for (uint32_t q = 0; q < w * h; q++) px[q] = TRANSP;
            uint32_t nc = 0;
            for (int i = n - 1; i >= 0; i--) {
                if (grupo[i] != gr || y[i] >= 192) continue;
                uint32_t ti = v->vram[sat + 0x81 + (uint32_t)i * 2] | (v->reg[6] & 4 ? 256u : 0u);
                if (alto == 16) ti &= ~1u;
                for (int parte = 0; parte < (alto == 16 ? 2 : 1); parte++) {
                    const uint8_t *tb = v->vram + ((ti + (uint32_t)parte) & 511) * 32;
                    uint32_t cx = (uint32_t)(x[i] - x0), cy = (uint32_t)(y[i] - y0 + parte * 8);
                    dibuja(px, w, cx, cy, tb, 0, col, 1);
                    if (!trivial(tb, 32) && reversible(tb, col)) { int32_t t = tv_pon(c, tb); if (t >= 0) { struct celda *q = &ce[nc++]; q->x = (uint16_t)cx; q->y = (uint16_t)cy; q->tv = (uint32_t)t; q->fl = 0; dmov(q->col, col, 64); } }
                }
            }
            for (uint32_t q = 0; q < nc; q++) ce[q].hash = celda_hash(px, w, ce[q].x, ce[q].y, ce[q].col);
            uint32_t firma = fnv((const uint8_t *)px, w * h * 4) ^ w * 131 ^ h;
            int repe = 0; for (uint32_t q = 0; q < c->nspr; q++) if (c->spr[q].firma == firma && c->spr[q].w == w && c->spr[q].h == h) { repe = 1; break; }
            if (repe || !nc) { deco_free(px); deco_free(ce); continue; }
            struct vista *vv = &c->spr[c->nspr++]; vv->px = px; vv->w = (uint16_t)w; vv->h = (uint16_t)h; vv->c = ce; vv->nc = nc; vv->firma = firma;
        }
    }
    /* el fondo: el mapa de 32x28 */
    { uint32_t cambia = 0, mapa[896];
      for (uint32_t i = 0; i < 896; i++) { mapa[i] = (uint32_t)(v->vram[(nt_base + i * 2) & 0x3FFF] | v->vram[(nt_base + i * 2 + 1) & 0x3FFF] << 8); if (c->fon_ult[i] != mapa[i]) cambia++; }
      if ((c->nfon == 0 || cambia > 200) && c->nfon < FON_MAX) {
          uint32_t *px = (uint32_t *)deco_alloc(256 * 224 * 4); struct celda *ce = (struct celda *)deco_alloc(896 * (uint32_t)sizeof *ce);
          if (!px || !ce) { if (px) deco_free(px); if (ce) deco_free(ce); c->sin_mem = 1; return; }
          uint32_t nc = 0;
          for (uint32_t i = 0; i < 896; i++) {
              uint32_t w = mapa[i], ti = w & 511; int fl = (w >> 9 & 1) | (w >> 10 & 1) << 1;
              uint32_t col[16]; paleta(s, (int)(w >> 11 & 1), col);
              const uint8_t *tb = v->vram + ti * 32;
              uint32_t cx = (i % 32) * 8, cy = (i / 32) * 8;
              dibuja(px, 256, cx, cy, tb, fl, col, 0);
              if (!trivial(tb, 32) && reversible(tb, col)) { int32_t t = tv_pon(c, tb); if (t >= 0) { struct celda *q = &ce[nc++]; q->x = (uint16_t)cx; q->y = (uint16_t)cy; q->tv = (uint32_t)t; q->fl = (uint8_t)fl; dmov(q->col, col, 64); } }
          }
          if (nc < 4) { deco_free(px); deco_free(ce); return; }
          for (uint32_t q = 0; q < nc; q++) ce[q].hash = celda_hash(px, 256, ce[q].x, ce[q].y, ce[q].col);
          struct vista *vv = &c->fon[c->nfon++]; vv->px = px; vv->w = 256; vv->h = 224; vv->c = ce; vv->nc = nc; vv->firma = 0;
          for (uint32_t i = 0; i < 896; i++) c->fon_ult[i] = mapa[i];
      } }
}
/* un cuadro: lo ejecutado lo apunta traza_pc; aqui, los saltos a otro banco (por el pc de cada instruccion, antes y despues) */
static void un_cuadro(struct cap *c, uint8_t botones)
{
    struct sms *s = c->s;
    s->botones[0] = botones;
    sms_cuadro(s);
    for (int w = 0; w < 3; w++) { uint32_t p = sms_rom_dir(s, (uint16_t)(w * 0x4000 + 0x400)); if (p != NADA && p / UNIDAD < c->nu) pon_bit(c->visto + (uint32_t)w * c->vb, p / UNIDAD); }
}
static uint32_t azar(uint32_t *s) { uint32_t x = *s; x ^= x << 13; x ^= x >> 17; x ^= x << 5; return *s = x ? x : 0x2545F491u; }
static const uint8_t COMBOS[] = { 0, SMS_B1, SMS_B2, SMS_PAUSA, SMS_DCHA, SMS_IZQ, SMS_ARRIBA, SMS_ABAJO, SMS_DCHA | SMS_B1, SMS_IZQ | SMS_B1,
                                  SMS_DCHA | SMS_B2, SMS_ARRIBA | SMS_B1, SMS_ABAJO | SMS_B1, SMS_B1 | SMS_B2, SMS_B1, SMS_DCHA, SMS_B2 };
static int explora(struct cap *c, const struct deco_es *es)
{
    struct sms *s = c->s;
    uint32_t tam = sms_estado_tam();
    uint8_t *est[RAMAS]; uint32_t pts[RAMAS], usos[RAMAS]; int k_n = 0;
    est[0] = (uint8_t *)deco_alloc(tam); uint8_t *hall = (uint8_t *)deco_alloc(tam);
    if (!est[0] || !hall) { if (est[0]) deco_free(est[0]); if (hall) deco_free(hall); return 0; }
    if (!sms_estado_guarda(s, est[0], tam)) { deco_free(est[0]); deco_free(hall); return 0; }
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
        if (sms_estado_carga(s, est[k], tam)) break;
        usos[k]++;
        uint32_t antes = c->nejec, visto = c->nejec, dura = 0; uint8_t bot = 0; int hay = 0;
        for (uint32_t f = 0; f < TRAMO; f++) {
            if (!dura) { uint32_t r = azar(&sem); dura = 4 + r % 28; bot = COMBOS[(r >> 8) % sizeof COMBOS]; }
            dura--;
            un_cuadro(c, bot);
            while (sms_saca(s, tmp, 1024) > 0) { }
            if ((c->cuadros_expl + f) % 12 == 0) foto(c);
            if (c->sin_mem) { for (int i = 0; i < k_n; i++) deco_free(est[i]); deco_free(hall); return DECO_E_MEMORIA; }
            if (c->nejec != visto) { visto = c->nejec; hay = sms_estado_guarda(s, hall, tam) != 0; }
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
    struct sms *s = c->s;
    uint8_t *copia = (uint8_t *)deco_alloc(c->n);
    if (!copia) return DECO_E_MEMORIA;
    dmov(copia, c->rom, c->n);
    if (sms_carga(s, copia, c->n, c->gg, -1)) { deco_free(copia); return DECO_E_ROM; }
    s->destino = s->pantalla;
    sms_pon_salida(s, 44100);
    s->deco_traza = traza_pc; s->deco_oye = oye; s->deco_ctx = c;
    int16_t tmp[4096];
    for (uint32_t f = 0; f < CUADROS; f++) {
        if (es->cancela && es->cancela(es->ctx)) { deco_free(copia); return DECO_E_CANCELA; }
        if (es->fase && f % 60 == 0) es->fase(es->ctx, DECO_F_JUEGA, (int)(f * 100 / (CUADROS + EXPLORA_CUADROS)));
        un_cuadro(c, mando(f, c->gg));
        for (;;) {
            int k = sms_saca(s, tmp, 2048); if (k <= 0) break;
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
    for (int w = 0; w < 3; w++) {
        int cual = -1, cuantos = 0;
        for (uint32_t u = 0; u < c->nu; u++) if (bit(c->visto + (uint32_t)w * c->vb, u)) { cual = (int)u; cuantos++; }
        c->fijo[w] = cuantos == 1 ? cual : -1;
    }
    for (uint32_t u = 0; u < c->nu && u < 512; u++) {
        int mejor = -1; uint32_t mx = 0;
        for (int w = 0; w < 3; w++) if (c->vent[u][w] > mx) { mx = c->vent[u][w]; mejor = w; }
        if (mejor < 0) {
            mejor = u == 0 ? 0 : u == 1 ? 1 : 2;                       /* el 0 en $0000, el 1 en $4000; los demas, en $8000 */
            if (u >= 2) for (int w = 2; w >= 0; w--) if (bit(c->visto + (uint32_t)w * c->vb, u)) { mejor = w; break; }
        }
        c->org[u] = mejor;
    }
    if (c->nu) c->org[0] = c->vent[0][0] || !c->vent[0][1] ? 0 : c->org[0];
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
    for (uint32_t o = c->ini; o + 32 <= c->n && nm < MATCH_MAX; o++) {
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
        if (ejecutado(c, ini, 32)) { i++; continue; }
        while (j < nm) {
            uint32_t o = m[j].off;
            if (o < fin) { j++; continue; }
            if ((o - ini) % 32 || o - fin > 8 * 32 || banco_de(c, o + 31) != banco_de(c, ini) || ejecutado(c, fin, o + 32 - fin)) break;
            fin = o + 32; cuantos++; j++;
        }
        if (cuantos >= 2 && banco_de(c, fin - 1) == banco_de(c, ini) && !solapa(rg, nr, ini, fin - ini)) {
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
        static const uint16_t VEC[] = { 0x0000, 0x0008, 0x0010, 0x0018, 0x0020, 0x0028, 0x0030, 0x0038, 0x0066 };
        for (uint32_t v = 0; v < sizeof VEC / sizeof VEC[0]; v++) {
            uint32_t t = c->ini + VEC[v];
            if (t < c->n && !bit(q.mirado, t) && destino_ok(&q, t)) { pon_bit(etiq, t); traza(&q, t); if (bit(codigo, t)) c->vectores++; while (q.np) { uint32_t t2 = q.pila[--q.np]; if (!bit(q.mirado, t2)) traza(&q, t2); } }
        }
        while (q.np) { uint32_t t = q.pila[--q.np]; if (!bit(q.mirado, t)) traza(&q, t); }
    }
    if (q.pila) deco_free(q.pila);
    if (q.en_rg) deco_free(q.en_rg);
    if (q.mirado) deco_free(q.mirado);
    if (q.es_desp) deco_free(q.es_desp);
    if (q.dmir) deco_free(q.dmir);
}

/* ---------------------------------------------------------------- los graficos que no se vieron (como la NES, con tiles de 4 planos) */
static int teja_parece(const uint8_t *b)
{
    int ceros = 0, unos = 0, txt = 0, fuera = 0, inc = 0;
    for (int k = 0; k < 32; k++) {
        if (!b[k]) ceros++; else if (b[k] == 0xFF) unos++;
        if (b[k] >= 0x20 && b[k] < 0x7F) { txt++; if ((b[k] & 15) < 2 || (b[k] & 15) > 7) fuera++; }
        if (k < 31 && b[k + 1] == (uint8_t)(b[k] + 1)) inc++;
    }
    if (ceros >= 24 || unos >= 24) return -1;
    uint8_t p[64]; teja_lee(TEJA_SMS, b, p); int nz = 0; uint32_t usados = 0;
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
    uint8_t p[64]; teja_lee(TEJA_SMS, b, p);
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
    for (uint32_t i = 0; i < nb; i++) ocupa[i] = (uint8_t)(codigo[i] | codigo[nb + i] | c->ejec[i] | (c->tabw ? c->tabw[i] : 0));
    for (uint32_t i = 0; i < nr; i++) for (uint32_t k = 0; k < rg[i].len; k++) pon_bit(ocupa, rg[i].off + k);
    for (uint32_t o = c->ini; o < c->ini + 0x400 && o < c->n; o++) pon_bit(ocupa, o);   /* los vectores */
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
    tx_pon(&t, "  vectores (rst, la interrupci\303\263n en $0038, la pausa en $0066) que llevan a c\303\263digo no ejecutado: "); tx_num(&t, c->vectores); tx_c(&t, '\n');
    tx_pon(&t, "  tablas de saltos (ld hl, tabla ... jp (hl), y detr\303\241s de un despachador): "); tx_num(&t, c->tablas); tx_pon(&t, "; detr\303\241s de un despachador: "); tx_num(&t, c->despachos);
    tx_pon(&t, "; "); tx_num(&t, c->entradas); tx_pon(&t, " entradas en total\n\n");
    tx_pon(&t, "en toda la ROM ("); tx_num(&t, n); tx_pon(&t, " bytes):\n");
    static const char *const NOM[COB_N] = { "c\303\263digo (instrucciones)", "tablas de saltos", "gr\303\241ficos (PNG editables)", "paletas", "datos sin saber qu\303\251 son" };
    for (int k = 0; k < COB_N; k++) { tx_pon(&t, "  "); pct(&t, tot[k], n); tx_c(&t, ' '); tx_pon(&t, NOM[k]); tx_pon(&t, " ("); tx_num(&t, tot[k]); tx_pon(&t, " bytes)\n"); }
    tx_pon(&t, "  "); pct(&t, ej, n); tx_pon(&t, " se ejecut\303\263 al jugar\n");
    if (c->parece_zonas) { tx_pon(&t, "  de los gr\303\241ficos, "); tx_num(&t, c->parece_tejas); tx_pon(&t, " tiles en "); tx_num(&t, c->parece_zonas);
                           tx_pon(&t, " zonas no se vieron al jugar pero lo parecen (tiles/parece_*.png)\n"); }
    uint32_t vacio = 0; for (uint32_t i = c->ini; i < c->n; ) { uint8_t v = c->rom[i]; uint32_t j = i; while (j < c->n && c->rom[j] == v) j++; if (j - i >= 64 && (v == 0xFF || v == 0x00)) vacio += j - i; i = j; }
    tx_pon(&t, "  de los datos, "); tx_num(&t, vacio); tx_pon(&t, " bytes son relleno ($FF o $00 seguidos): sitio libre del cartucho\n\n");
    tx_pon(&t, "banco a banco de 16 KB (c\303\263digo, tablas, gr\303\241ficos, paletas, datos, ejecutado; d\303\263nde se ve):\n");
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
        uint32_t ini = c->ini + u * UNIDAD, fin = ini + UNIDAD > c->n ? c->n : ini + UNIDAD;
        struct tx t; dzero(&t, sizeof t);
        tx_pon(&t, "; codigo/banco_"); tx_hex(&t, u, cifras(c)); tx_pon(&t, ".asm: el banco "); tx_num(&t, u); tx_pon(&t, " de la ROM (16 KB, $"); tx_hex(&t, ini - c->ini, 6);
        tx_pon(&t, "-$"); tx_hex(&t, fin - 1 - c->ini, 6); tx_pon(&t, "), que el programa ve en $"); tx_hex(&t, base_de(c, u), 4); tx_pon(&t, " (Z80).\n");
        tx_pon(&t, "; Hecho por el Deconstructor de SOMA. Lo que se ejecut\303\263 al jugar (y lo que se sigue de ah\303\255) va como instrucciones;\n");
        tx_pon(&t, "; lo dem\303\241s, como datos (db). Las etiquetas (L03_8A2F) son destinos: banco 3, direcci\303\263n $8A2F. Las tablas de saltos\n");
        tx_pon(&t, "; van como dw L_. Se puede editar: \302\253Reconstruir\302\273 lo vuelve a montar (y rehace la suma de la cabecera).\n\n");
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
            if (o == c->ini + 0x7FF0 && c->n - c->ini >= 0x8000 && c->rom[o] == 'T' && c->rom[o + 1] == 'M') tx_pon(&t, "    ; la cabecera: TMR SEGA, la suma, el producto y la regi\303\263n (ver juego.txt)\n");
            if (en_rg) {
                struct region *q = &rg[ir];
                if (q->tipo == RG_GRAF) {
                    if (q->archivo[6] == 'p') tx_pon(&t, "    ; parecen gr\303\241ficos: no se vieron al jugar\n");
                    tx_pon(&t, "    incpng \""); tx_pon(&t, q->archivo); tx_pon(&t, "\", sms, "); tx_num(&t, q->ntejas); tx_c(&t, '\n');
                } else { tx_pon(&t, "    incpal \""); tx_pon(&t, q->archivo); tx_pon(&t, "\", 16\n"); }
                cob[u * COB_N + (q->tipo == RG_GRAF ? COB_GRAF : COB_OTRO)] += q->len;
                o += q->len; ir++; continue;
            }
            if (tw) {
                uint16_t dd = (uint16_t)(c->rom[o] | c->rom[o + 1] << 8);
                gn.o = o;
                uint32_t tt = off_de(c, u, dd); if (tt == NADA) tt = dmap_busca(c, o);
                tx_pon(&t, "    dw ");
                if (!intento && tt != NADA && tt < c->n && bit(etiq, tt) && dir_de(c, tt) == dd) { char e1[24]; nombre_etiq(c, e1, tt); tx_pon(&t, e1); } else { tx_c(&t, '$'); tx_hex(&t, dd, 4); }
                tx_pon(&t, "    ; tabla de saltos\n");
                cob[u * COB_N + COB_TABLA] += 2; o += 2; continue;
            }
            if (l) {
                char ins[64]; gn.o = o; z80_dis(c->rom + o, fin - o, dir_de(c, o), ins, sizeof ins, etiqueta, &gn);
                tx_pon(&t, "    "); tx_pon(&t, ins); tx_c(&t, '\n');
                cob[u * COB_N + COB_CODIGO] += (uint32_t)l;
                r->instrucciones++; o += (uint32_t)l; continue;
            }
            if (o == c->ini + 0x7FF0 && np) { dato_linea(&t, pend, np); r->datos += np; cob[u * COB_N + COB_DATOS] += np; np = 0; }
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
    int16_t psg[8]; int lat = -1, pan = -1; for (int i = 0; i < 8; i++) psg[i] = -1;
    uint32_t e = 0;
    for (; e < c->nev && c->ev[e].t < s0; e++) {
        const struct ev *v = &c->ev[e];
        if (v->puerto == 1) { pan = v->v; continue; }
        if (v->v & 0x80) { lat = v->v >> 4 & 7; psg[lat] = (int16_t)((psg[lat] < 0 ? 0 : psg[lat] & 0x3F0) | (v->v & 15)); }
        else if (lat >= 0) { if (lat & 1 || lat == 6) psg[lat] = v->v & 15; else psg[lat] = (int16_t)(((v->v & 0x3F) << 4) | (psg[lat] < 0 ? 0 : psg[lat] & 15)); }
    }
    if (pan >= 0) { tx_c(&t, 0x4F); tx_c(&t, (char)pan); }
    for (int r = 0; r < 8; r++) if (psg[r] >= 0) {
        tx_c(&t, 0x50); tx_c(&t, (char)(0x80 | r << 4 | (psg[r] & 15)));
        if (!(r & 1) && r != 6) { tx_c(&t, 0x50); tx_c(&t, (char)(psg[r] >> 4 & 0x3F)); }
    }
    uint32_t ahora = s0;
    for (; e < c->nev && c->ev[e].t < s1; e++) {
        const struct ev *v = &c->ev[e];
        if (v->t > ahora) { vgm_espera(&t, v->t - ahora); ahora = v->t; }
        tx_c(&t, v->puerto ? 0x4F : 0x50); tx_c(&t, (char)v->v);
    }
    if (s1 > ahora) vgm_espera(&t, s1 - ahora);
    tx_c(&t, (char)0x66);
    if (t.err || !t.d) { tx_libera(&t); return -1; }
    uint8_t *h = (uint8_t *)t.d;
    h[0] = 'V'; h[1] = 'g'; h[2] = 'm'; h[3] = ' ';
    le32(h + 0x04, t.n - 4); le32(h + 0x08, 0x161); le32(h + 0x0C, CPU_HZ); le32(h + 0x18, s1 - s0);
    h[0x28] = 0x09; h[0x29] = 0; h[0x2A] = 16; le32(h + 0x34, 0x100 - 0x34);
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

/* ---------------------------------------------------------------- la cabecera de Sega */
static uint32_t sitio_cab(const uint8_t *rom, uint32_t n)
{
    static const uint32_t S[3] = { 0x7FF0, 0x3FF0, 0x1FF0 };
    for (int i = 0; i < 3; i++) if (S[i] + 16 <= n) { const uint8_t *p = rom + S[i]; if (p[0] == 'T' && p[1] == 'M' && p[2] == 'R' && p[3] == ' ' && p[4] == 'S' && p[5] == 'E' && p[6] == 'G' && p[7] == 'A') return S[i]; }
    return NADA;
}
/* la suma como la mira la BIOS: los bytes hasta el tamano que dice la cabecera, sin los 16 de la cabecera. 0 si no se puede */
static int suma_sms(const uint8_t *rom, uint32_t n, uint16_t *s)
{
    uint32_t h = sitio_cab(rom, n); if (h == NADA) return 0;
    static const uint32_t T[16] = { 0x40000, 0x80000, 0x100000, 0, 0, 0, 0, 0, 0, 0, 0x2000, 0x4000, 0x8000, 0xC000, 0x10000, 0x20000 };
    uint32_t tam = T[rom[h + 15] & 15]; if (!tam || tam > n) return 0;
    uint16_t x = 0;
    for (uint32_t i = 0; i < tam; i++) if (i < h || i >= h + 16) x = (uint16_t)(x + rom[i]);
    *s = x; return 1;
}
static uint32_t ini_de(uint32_t n) { return n % 16384 == 512 ? 512u : 0u; }
void deco_sms_sumas(uint8_t *rom, uint32_t n)
{
    uint32_t i = ini_de(n); uint16_t s;
    if (!suma_sms(rom + i, n - i, &s)) return;
    uint32_t h = sitio_cab(rom + i, n - i);
    rom[i + h + 10] = (uint8_t)s; rom[i + h + 11] = (uint8_t)(s >> 8);
}
static void cab_sms(struct tx *t, const struct cap *c)
{
    const uint8_t *rom = c->rom + c->ini; uint32_t n = c->n - c->ini;
    uint32_t h = sitio_cab(rom, n);
    if (h == NADA) { tx_pon(t, "cabecera: no tiene (TMR SEGA)\n"); return; }
    static const char *const REG[16] = { "?", "?", "?", "Master System (Jap\303\263n)", "Master System (fuera de Jap\303\263n)", "Game Gear (Jap\303\263n)", "Game Gear (fuera de Jap\303\263n)", "Game Gear (internacional)", "?", "?", "?", "?", "?", "?", "?", "?" };
    tx_pon(t, "cabecera: TMR SEGA en $"); tx_hex(t, h, 4); tx_c(t, '\n');
    tx_pon(t, "producto: "); tx_hex(t, (uint32_t)(rom[h + 14] >> 4) << 16 | (uint32_t)rom[h + 13] << 8 | rom[h + 12], 5); tx_pon(t, "\nversion: "); tx_num(t, rom[h + 14] & 15);
    tx_pon(t, "\nregion: "); tx_pon(t, REG[rom[h + 15] >> 4]); tx_pon(t, "\nsuma de la cabecera: $"); tx_hex(t, (uint32_t)(rom[h + 10] | rom[h + 11] << 8), 4);
    uint16_t s; tx_pon(t, suma_sms(rom, n, &s) ? (s == (uint16_t)(rom[h + 10] | rom[h + 11] << 8) ? " (bien)\n" : " (no cuadra)\n") : " (no se puede comprobar)\n");
}

/* ---------------------------------------------------------------- todo */
static const char *const LEEME =
    "El Deconstructor de SOMA (Master System y Game Gear)\n"
    "====================================================\n\n"
    "Esta carpeta es un juego desmontado. Con ella se vuelve a montar la ROM: en la ficha del juego, \302\253Reconstruir\302\273\n"
    "(o en la Terminal: megadrive reconstruye <juego>). Sin tocar nada, la ROM sale id\303\251ntica a la original.\n\n"
    "juego.txt      los datos del juego (la cabecera TMR SEGA: producto, regi\303\263n, suma) y su ficha de la Juegoteca\n"
    "mapa.txt       qu\303\251 hay en cada trozo de la ROM y en qu\303\251 archivo. No lo cambies.\n"
    "codigo/        el programa en ensamblador del Z80 (sintaxis de Zilog), un archivo por banco de 16 KB, con la direcci\303\263n\n"
    "               en que se ejecuta. Lo que se ejecut\303\263 al jugar va como instrucciones; lo dem\303\241s, como datos (db).\n"
    "               Se puede editar. Directivas: rom, org, db, dw, ds, incpng (tiles de un PNG), incbin.\n"
    "tiles/         los gr\303\241ficos que est\303\241n en la ROM (tiles de 8x8 y 16 colores), 16 por fila, en 16 grises (blanco el\n"
    "               color 0, negro el 15). parece_*.png: datos que no se vieron pero tienen forma de tiles. no_en_rom.png:\n"
    "               los que se vieron pero no est\303\241n tal cual (comprimidos): no se pueden editar aqu\303\255.\n"
    "sprites/       los sprites como se vieron, con sus colores (el rosa es transparente).\n"
    "fondos/        el mapa del fondo (256x224) con sus colores. Si cambias un sprite o un fondo, el cambio va a sus tiles.\n"
    "paletas/       paletas.png: las que se vieron (32 colores cada una). Las de la ROM siguen en el c\303\263digo, como datos.\n"
    "musica/        lo que son\303\263, por escenas: VGM (lo que se mand\303\263 al SN76489) y WAV.\n"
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
void deco_sms_suelta(void *cap) { struct cap *c = (struct cap *)cap; if (c) { libera_cap(c); deco_free(c); } }

int deco_sms_deshace(int sis, const uint8_t *rom, uint32_t n, const char *nombre, const char *ficha, const struct deco_es *es,
                     struct mfs *m, struct deco_res *r, char *err, uint32_t cap_err, int intento, void **captura)
{
    uint32_t ini = ini_de(n);
    if (n < ini + 0x2000 || n > SMS_ROM_MAX + 512 || (n - ini) > 512u * UNIDAD) { derr(err, cap_err, "Esta ROM no es de Master System ni de Game Gear (o es demasiado grande).", "", ""); return DECO_E_ROM; }
    struct cap *c = (struct cap *)*captura;
    if (c) for (uint32_t i = 0; i < c->ntv; i++) c->tv[i].off = -1;
    else {
        c = (struct cap *)deco_alloc((uint32_t)sizeof *c);
        if (!c) return DECO_E_MEMORIA;
        dzero(c, sizeof *c);
        c->rom = rom; c->n = n; c->ini = ini; c->nu = (n - ini + UNIDAD - 1) / UNIDAD; c->gg = sis == DECO_GG;
        c->s = (struct sms *)deco_alloc((uint32_t)sizeof(struct sms));
        c->ejec = (uint8_t *)deco_alloc(n / 8 + 1); c->ini_b = (uint8_t *)deco_alloc(n / 8 + 1);
        c->vent = (uint32_t (*)[3])deco_alloc(c->nu * 12); c->vb = c->nu / 8 + 1; c->visto = (uint8_t *)deco_alloc(3 * c->vb);
        c->dmap_cap = 16384; c->dmap = (uint32_t *)deco_alloc(c->dmap_cap * 8);
        c->tv = (struct tv *)deco_alloc(TV_MAX * (uint32_t)sizeof(struct tv)); c->tvh_cap = TV_MAX * 2; c->tvh = (uint32_t *)deco_alloc(c->tvh_cap * 4);
        c->fon_ult = (uint32_t *)deco_alloc(896 * 4); c->ev = (struct ev *)deco_alloc(EV_MAX * (uint32_t)sizeof(struct ev));
        if (!c->s || !c->ejec || !c->ini_b || !c->vent || !c->visto || !c->dmap || !c->tv || !c->tvh || !c->fon_ult || !c->ev) { libera_cap(c); deco_free(c); return DECO_E_MEMORIA; }
        dzero(c->s, sizeof(struct sms)); dzero(c->ejec, n / 8 + 1); dzero(c->ini_b, n / 8 + 1); dzero(c->vent, c->nu * 12);
        dzero(c->visto, 3 * c->vb); dzero(c->dmap, c->dmap_cap * 8); dzero(c->tvh, c->tvh_cap * 4);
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
    uint32_t nr = intento >= 2 ? 0 : busca_regiones(c, rg, 4096);
    c->parece_zonas = c->parece_tejas = 0;
    if (intento < 2) nr = parecen_graficos(c, rg, nr, 4096);
    r->rom_tam = n; r->tiles_vistos = c->ntv; r->sprites = c->nspr; r->fondos = c->nfon; r->paletas = c->npal;
    int fallo = 0;
    const uint32_t *G = grises16();
    for (uint32_t i = 0; i < nr && !fallo; i++) {
        struct region *q = &rg[i];
        if (q->tipo == RG_GRAF) {
            uint32_t w, h; uint32_t *px = hoja_hace(TEJA_SMS, rom + q->off, q->ntejas, G, &w, &h);
            if (!px || mfs_png(m, q->archivo, px, w, h)) fallo = 1;
            if (px) deco_free(px);
            r->graficos++; r->tiles_rom += q->ntejas;
        } else {
            struct tx t; dzero(&t, sizeof t);
            tx_pon(&t, "; una paleta de la Master System que est\303\241 en la ROM ($"); tx_hex(&t, q->off - c->ini, 6); tx_pon(&t, "): 16 colores, uno por l\303\255nea,\n");
            tx_pon(&t, "; en el formato de la consola: $BBGGRR en 6 bits (2 por color). Al lado, como #RRGGBB.\n");
            for (int k = 0; k < 16; k++) { uint8_t v = rom[q->off + (uint32_t)k]; tx_c(&t, '$'); tx_hex(&t, v, 4); tx_pon(&t, "    ; #"); tx_hex(&t, (uint32_t)(v & 3) * 85 << 16 | (uint32_t)(v >> 2 & 3) * 85 << 8 | (uint32_t)(v >> 4 & 3) * 85, 6); tx_c(&t, '\n'); }
            if (mfs_texto(m, q->archivo, &t)) fallo = 1;
        }
    }
    {   uint32_t nf = 0; for (uint32_t i = 0; i < c->ntv; i++) if (c->tv[i].off < 0) nf++;
        r->tiles_fuera = nf;
        if (nf && !fallo) {
            uint8_t *d = (uint8_t *)deco_alloc(nf * 32);
            if (d) { uint32_t k = 0; for (uint32_t i = 0; i < c->ntv; i++) if (c->tv[i].off < 0) dmov(d + 32 * k++, c->tv[i].b, 32);
                     uint32_t w, h; uint32_t *px = hoja_hace(TEJA_SMS, d, nf, G, &w, &h);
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
            tx_pon(&vis, "vista \""); tx_pon(&vis, ruta); tx_pon(&vis, "\" sms\n");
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
        uint32_t w = 32 * 12, h = c->npal * 12; uint32_t *px = (uint32_t *)deco_alloc(w * h * 4);
        if (px) {
            for (uint32_t p = 0; p < c->npal; p++) for (uint32_t k = 0; k < 32; k++) {
                uint32_t col;
                if (c->gg) { int lo = c->pal[p][k * 2], hi = c->pal[p][k * 2 + 1]; col = (uint32_t)((lo & 15) * 17) << 16 | (uint32_t)((lo >> 4) * 17) << 8 | (uint32_t)((hi & 15) * 17); }
                else { int v = c->pal[p][k]; col = (uint32_t)((v & 3) * 85) << 16 | (uint32_t)((v >> 2 & 3) * 85) << 8 | (uint32_t)((v >> 4 & 3) * 85); }
                for (uint32_t y = 0; y < 12; y++) for (uint32_t x = 0; x < 12; x++) px[(p * 12 + y) * w + k * 12 + x] = 0xFF000000u | col;
            }
            if (mfs_png(m, "paletas/paletas.png", px, w, h)) fallo = 1;
            deco_free(px);
        }
    }
    if (!fallo) { if (es->fase) es->fase(es->ctx, DECO_F_SONIDO, 0); r->musicas = musica(c, m); }
    struct tx mapa; dzero(&mapa, sizeof mapa);
    if (!fallo) {
        if (es->fase) es->fase(es->ctx, DECO_F_CODIGO, 0);
        uint16_t s; uint32_t h = sitio_cab(rom + ini, n - ini);
        int bien = h != NADA && suma_sms(rom + ini, n - ini, &s) && s == (uint16_t)(rom[ini + h + 10] | rom[ini + h + 11] << 8);
        tx_pon(&mapa, "# mapa.txt: lo que lee el Deconstructor de SOMA para volver a montar la ROM. No lo cambies.\n");
        tx_pon(&mapa, "formato: 1\nconsola: "); tx_pon(&mapa, c->gg ? "gg" : "sms"); tx_pon(&mapa, "\nrom: "); tx_num(&mapa, n); tx_pon(&mapa, "\ncpu: z80\n");
        tx_pon(&mapa, bien ? "sumas: si\n" : "sumas: no   (la ROM original no la tra\303\255a bien, o no tiene cabecera: se deja como est\303\251)\n");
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
        tx_pon(&t, "titulo: "); tx_pon(&t, nombre); tx_pon(&t, c->gg ? "\nconsola: Game Gear\n" : "\nconsola: Master System\n");
        tx_pon(&t, "tama\303\261o: "); tx_num(&t, n); tx_pon(&t, " bytes\ncrc32: "); tx_hex(&t, deco_crc32(rom, n), 8); tx_pon(&t, "\nsha256: "); tx_sha(&t, rom, n); tx_c(&t, '\n');
        if (ini) tx_pon(&t, "copiadora: 512 bytes delante (codigo/copiadora.asm)\n");
        cab_sms(&t, c);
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
