/* SOMA_731_DECONSTRUCTOR: la Game Boy y la Game Boy Color en el Deconstructor (ver deco.h).
 *  SOMA_774_DECO_COMPLETO: despues de esos 30 segundos se sigue explorando por ramas (partidas guardadas en los momentos en que
 *     aparece codigo nuevo, y desde ahi pulsaciones al azar, siempre las mismas para la misma ROM), y el codigo se sigue tambien
 *     sin ejecutarlo: los vectores de interrupcion, los cambios de banco (ld a, n / ld [$2000], a), las tablas de saltos (jp hl
 *     con su ld hl, tabla) y las tablas detras de una llamada a un despachador (rst $28 / call con pop hl ... jp hl). Al final,
 *     cobertura.txt dice cuanto de la ROM es codigo, graficos o datos, y cuanto se ejecuto, banco a banco.
 *  1. Se juega solo 30 segundos (1800 cuadros) con pulsaciones de mando a ratos, instruccion a instruccion: se apunta que bytes
 *     de la ROM se ejecutan, y cada 6 cuadros que hay en la memoria de video (tiles, sprites, el fondo, las paletas, la onda) y
 *     que se manda al sonido (para el VGM) y lo que suena (para el WAV).
 *  2. Los tiles vistos se buscan en la ROM: las tiradas de tiles seguidos son regiones de graficos (van a tiles/ como PNG y el
 *     ensamblador las incluye con incpng). Las paletas de la Color y las ondas que esten en la ROM, igual (incpal, incwave).
 *  3. El codigo: un archivo por banco de 16 KB. Lo que se ejecuto, y lo que se sigue de ahi (saltos y lo que viene detras de un
 *     salto que no se tomo), como instrucciones; los destinos de los saltos, con etiqueta (L01_4A2F: banco 1, direccion $4A2F);
 *     lo demas, como datos (db). */
#include "deco.h"
#include "deco_int.h"
#include "gb.h"

#define CUADROS     1800
#define CADA        6
#define CICLOS_CUADRO 70224
#define TV_MAX      8192
#define SPR_MAX     120
#define FON_MAX     16
#define PAL_MAX     128
#define ONDA_MAX    32
#define EV_MAX      (1u << 20)
#define MATCH_MAX   (1u << 20)
/* SOMA_774_DECO_COMPLETO: la exploracion por ramas */
#define EXPLORA_CUADROS 10800       /* tres minutos mas de partida, como mucho */
#define TRAMO       240             /* cada rama se juega a tramos de 4 segundos */
#define RAMAS       12              /* partidas guardadas a la vez */
#define QUIETOS     12              /* tramos seguidos sin codigo nuevo: se deja */
#define TABLA_MAX   128             /* entradas de una tabla de saltos */

static const uint32_t GRIS[4] = { 0xFFFFFFFFu, 0xFFAAAAAAu, 0xFF555555u, 0xFF000000u };
#define TRANSP 0xFFFF00FFu

struct tv { uint8_t b[16]; uint32_t h; int32_t off; uint32_t veces; };
struct celda { uint16_t x, y; uint32_t tv; uint8_t fl; uint32_t col[4]; uint32_t hash; };
struct vista { uint32_t *px; uint16_t w, h; struct celda *c; uint32_t nc; uint32_t firma; };
struct ev { uint32_t t; uint8_t r, v; };
struct cap {
    struct gb *g; const uint8_t *rom; uint32_t n;
    uint8_t *ejec, *ini;                                            /* bits: byte ejecutado; inicio de instruccion ejecutada */
    struct tv *tv; uint32_t ntv; uint32_t *tvh; uint32_t tvh_cap;   /* tiles vistos y su tabla */
    struct vista spr[SPR_MAX]; uint32_t nspr;
    struct vista fon[FON_MAX]; uint32_t nfon; uint32_t *fon_ult;     /* el ultimo mapa guardado (para no repetir) */
    uint8_t pal[PAL_MAX][8]; uint32_t npal;                           /* paletas de la Color vistas */
    uint8_t dmgp[PAL_MAX][3]; uint32_t ndmgp;
    uint8_t onda[ONDA_MAX][16]; uint32_t nonda;
    struct ev *ev; uint32_t nev; uint64_t t2;                        /* sonido: escrituras con su momento */
    int16_t *wav; uint32_t nwav, capwav;                              /* pares estereo */
    int sin_mem;
    /* SOMA_774_DECO_COMPLETO */
    uint32_t nejec, ejec_base;                                       /* bytes ejecutados (y los de los 30 s) */
    uint32_t cuadros_expl, tramos, tramos_nuevos, ramas;            /* la exploracion */
    uint32_t estaticos, tablas, entradas, despachos, cambios_banco; /* lo que se siguio sin ejecutar */
    uint32_t *dmap, dmap_cap, ndmap;                                 /* destinos sabidos por el banco (instruccion+1, destino) */
    uint32_t parece_zonas, parece_tejas;                             /* SOMA_775: graficos que no se vieron pero lo parecen */
};
static int bit(const uint8_t *m, uint32_t i) { return m[i >> 3] >> (i & 7) & 1; }
static void pon_bit(uint8_t *m, uint32_t i) { m[i >> 3] |= (uint8_t)(1u << (i & 7)); }
static uint32_t muestras(uint64_t t2) { return (uint32_t)(t2 * 44100u / (2ull * 4194304u)); }

static void oye(void *ctx, uint8_t reg, uint8_t v)
{
    struct cap *c = (struct cap *)ctx;
    if (c->nev >= EV_MAX) return;
    c->ev[c->nev].t = muestras(c->t2); c->ev[c->nev].r = (uint8_t)(reg - 0x10); c->ev[c->nev].v = v; c->nev++;
}
static uint8_t mando(uint32_t f)
{
    if (f < 90) return 0;
    uint32_t k = f - 90; uint8_t b = 0;
    if ((k < 600 && k % 120 < 6) || k % 600 < 6) b |= GB_START;
    if (k > 200 && k % 37 < 4) b |= GB_A;
    if (k > 300 && k % 89 < 3) b |= GB_B;
    if (k > 240) { uint32_t m = (k / 30) % 8; b |= m < 4 ? GB_DCHA : m == 4 ? GB_IZQ : m == 5 ? GB_ARRIBA : m == 6 ? GB_ABAJO : 0; }
    return b;
}
/* ---------------------------------------------------------------- tiles vistos */
static int trivial(const uint8_t *b, uint32_t n) { for (uint32_t i = 1; i < n; i++) if (b[i] != b[0]) return 0; return 1; }
static int32_t tv_pon(struct cap *c, const uint8_t *b)
{
    uint32_t h = fnv(b, 16), i = h & (c->tvh_cap - 1);
    while (c->tvh[i]) { struct tv *t = &c->tv[c->tvh[i] - 1]; int ig = 1; for (int k = 0; k < 16; k++) if (t->b[k] != b[k]) { ig = 0; break; } if (ig) { t->veces++; return (int32_t)(c->tvh[i] - 1); } i = (i + 1) & (c->tvh_cap - 1); }
    if (c->ntv >= TV_MAX) return -1;
    struct tv *t = &c->tv[c->ntv]; dmov(t->b, b, 16); t->h = h; t->off = -1; t->veces = 1;
    c->tvh[i] = ++c->ntv;
    return (int32_t)(c->ntv - 1);
}
static uint32_t rgb15(const uint8_t *p) { uint32_t v = p[0] | p[1] << 8, r = (v & 31) * 255 / 31, g = (v >> 5 & 31) * 255 / 31, b = (v >> 10 & 31) * 255 / 31; return 0xFF000000u | r << 16 | g << 8 | b; }
/* los 16 bytes del tile i (0-383) del banco de VRAM vb */
static const uint8_t *tile_vram(const struct gb *g, int vb, uint32_t i) { return g->vram + vb * 0x2000 + i * 16; }
/* dibuja un tile (con espejos) en px y deja su celda */
static void dibuja(uint32_t *px, uint32_t w, uint32_t x0, uint32_t y0, const uint8_t *tb, int fl, const uint32_t *col, int transp, uint8_t *idxo)
{
    uint8_t idx[64]; teja_lee(TEJA_2BPP, tb, idx);
    for (int y = 0; y < 8; y++) for (int x = 0; x < 8; x++) {
        uint8_t v = idx[(fl & 2 ? 7 - y : y) * 8 + (fl & 1 ? 7 - x : x)];
        if (idxo) idxo[y * 8 + x] = v;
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
/* ---------------------------------------------------------------- una foto de la memoria de video */
static void foto(struct cap *c)
{
    struct gb *g = c->g;
    uint8_t lcdc = g->io[0x40];
    /* los tiles */
    for (int vb = 0; vb < (g->cgb ? 2 : 1); vb++)
        for (uint32_t i = 0; i < 384; i++) { const uint8_t *b = tile_vram(g, vb, i); if (!trivial(b, 16)) tv_pon(c, b); }
    /* las paletas */
    if (g->cgb) {
        for (int k = 0; k < 16; k++) {
            const uint8_t *p = k < 8 ? g->cram_bg + k * 8 : g->cram_obj + (k - 8) * 8;
            if (trivial(p, 8)) continue;
            uint32_t j = 0; for (; j < c->npal; j++) { int ig = 1; for (int x = 0; x < 8; x++) if (c->pal[j][x] != p[x]) { ig = 0; break; } if (ig) break; }
            if (j == c->npal && c->npal < PAL_MAX) dmov(c->pal[c->npal++], p, 8);
        }
    } else {
        uint8_t t[3] = { g->io[0x47], g->io[0x48], g->io[0x49] };
        uint32_t j = 0; for (; j < c->ndmgp; j++) if (c->dmgp[j][0] == t[0] && c->dmgp[j][1] == t[1] && c->dmgp[j][2] == t[2]) break;
        if (j == c->ndmgp && c->ndmgp < PAL_MAX) dmov(c->dmgp[c->ndmgp++], t, 3);
    }
    /* la onda */
    { const uint8_t *o = g->son.onda[0];                             /* FF30-FF3F viven en el sonido */
      if (!trivial(o, 16)) { uint32_t j = 0; for (; j < c->nonda; j++) { int ig = 1; for (int x = 0; x < 16; x++) if (c->onda[j][x] != o[x]) { ig = 0; break; } if (ig) break; }
                             if (j == c->nonda && c->nonda < ONDA_MAX) dmov(c->onda[c->nonda++], o, 16); } }
    if (!(lcdc & 0x80)) return;
    /* los sprites: los de OAM que se tocan, juntos */
    if ((lcdc & 2) && c->nspr < SPR_MAX) {
        int alto = lcdc & 4 ? 16 : 8; int grupo[40], ok[40]; int x[40], y[40];
        for (int i = 0; i < 40; i++) { y[i] = g->oam[i * 4] - 16; x[i] = g->oam[i * 4 + 1] - 8; ok[i] = y[i] > -alto && y[i] < 144 && x[i] > -8 && x[i] < 160; grupo[i] = i; }
        for (int i = 0; i < 40; i++) for (int j = i + 1; j < 40; j++) if (ok[i] && ok[j] && x[i] <= x[j] + 8 && x[j] <= x[i] + 8 && y[i] <= y[j] + alto && y[j] <= y[i] + alto) {
            int a = grupo[i], b = grupo[j]; if (a == b) continue;
            for (int k = 0; k < 40; k++) if (grupo[k] == b) grupo[k] = a;
        }
        for (int gr = 0; gr < 40 && c->nspr < SPR_MAX; gr++) {
            int x0 = 9999, y0 = 9999, x1 = -9999, y1 = -9999, n = 0;
            for (int i = 0; i < 40; i++) if (ok[i] && grupo[i] == gr) { n++; if (x[i] < x0) x0 = x[i]; if (y[i] < y0) y0 = y[i]; if (x[i] + 8 > x1) x1 = x[i] + 8; if (y[i] + alto > y1) y1 = y[i] + alto; }
            if (!n || x1 - x0 > 64 || y1 - y0 > 64) continue;
            uint32_t w = (uint32_t)(x1 - x0), h = (uint32_t)(y1 - y0);
            uint32_t *px = (uint32_t *)deco_alloc(w * h * 4); struct celda *ce = (struct celda *)deco_alloc((uint32_t)n * 2 * (uint32_t)sizeof *ce);
            if (!px || !ce) { if (px) deco_free(px); if (ce) deco_free(ce); c->sin_mem = 1; return; }
            for (uint32_t k = 0; k < w * h; k++) px[k] = TRANSP;
            uint32_t nc = 0;
            for (int i = 39; i >= 0; i--) {                             /* el de menor numero, encima */
                if (!ok[i] || grupo[i] != gr) continue;
                uint8_t ti = g->oam[i * 4 + 2], at = g->oam[i * 4 + 3];
                int fl = (at & 0x20 ? 1 : 0) | (at & 0x40 ? 2 : 0), vb = g->cgb && (at & 8) ? 1 : 0;
                uint32_t col[4];
                if (g->cgb) { const uint8_t *p = g->cram_obj + (at & 7) * 8; for (int k = 0; k < 4; k++) col[k] = rgb15(p + k * 2); }
                else { uint8_t obp = g->io[at & 0x10 ? 0x49 : 0x48]; for (int k = 0; k < 4; k++) col[k] = GRIS[obp >> (k * 2) & 3]; }
                col[0] = TRANSP;
                for (int parte = 0; parte < (alto == 16 ? 2 : 1); parte++) {
                    uint8_t t = alto == 16 ? (uint8_t)((ti & 0xFE) | ((parte ^ (fl & 2 ? 1 : 0)) & 1)) : ti;
                    const uint8_t *tb = tile_vram(g, vb, t);
                    uint32_t cx = (uint32_t)(x[i] - x0), cy = (uint32_t)(y[i] - y0 + parte * 8);
                    dibuja(px, w, cx, cy, tb, fl, col, 1, 0);
                    int rep = col[1] == col[2] || col[1] == col[3] || col[2] == col[3];   /* dos iguales: no se puede volver del dibujo al tile */
                    if (!trivial(tb, 16)) { int32_t k = tv_pon(c, tb); if (k >= 0 && !rep) { struct celda *q = &ce[nc++]; q->x = (uint16_t)cx; q->y = (uint16_t)cy; q->tv = (uint32_t)k; q->fl = (uint8_t)fl; dmov(q->col, col, 16); } }
                }
            }
            for (uint32_t k = 0; k < nc; k++) ce[k].hash = celda_hash(px, w, ce[k].x, ce[k].y, ce[k].col);
            uint32_t firma = fnv((const uint8_t *)px, w * h * 4) ^ w * 131 ^ h;
            int repe = 0; for (uint32_t k = 0; k < c->nspr; k++) if (c->spr[k].firma == firma && c->spr[k].w == w && c->spr[k].h == h) { repe = 1; break; }
            if (repe || !nc) { deco_free(px); deco_free(ce); continue; }
            struct vista *v = &c->spr[c->nspr++]; v->px = px; v->w = (uint16_t)w; v->h = (uint16_t)h; v->c = ce; v->nc = nc; v->firma = firma;
        }
    }
    /* el fondo: el mapa entero de 32x32 tiles */
    if ((lcdc & 1) || g->cgb) {
        uint32_t base = lcdc & 8 ? 0x1C00 : 0x1800, cambia = 0, mapa[1024];
        for (uint32_t i = 0; i < 1024; i++) { uint8_t t = g->vram[base + i], a = g->cgb ? g->vram[0x2000 + base + i] : 0; mapa[i] = (uint32_t)t | (uint32_t)a << 8; if (c->fon_ult[i] != mapa[i]) cambia++; }
        if ((c->nfon == 0 || cambia > 200) && c->nfon < FON_MAX) {
            uint32_t *px = (uint32_t *)deco_alloc(256 * 256 * 4); struct celda *ce = (struct celda *)deco_alloc(1024 * (uint32_t)sizeof *ce);
            if (!px || !ce) { if (px) deco_free(px); if (ce) deco_free(ce); c->sin_mem = 1; return; }
            uint32_t nc = 0;
            for (uint32_t i = 0; i < 1024; i++) {
                uint8_t t = (uint8_t)mapa[i], a = (uint8_t)(mapa[i] >> 8);
                uint32_t ti = lcdc & 0x10 ? t : (uint32_t)(256 + (int8_t)t);
                int vb = g->cgb && (a & 8) ? 1 : 0, fl = g->cgb ? ((a & 0x20 ? 1 : 0) | (a & 0x40 ? 2 : 0)) : 0;
                uint32_t col[4];
                if (g->cgb) { const uint8_t *p = g->cram_bg + (a & 7) * 8; for (int k = 0; k < 4; k++) col[k] = rgb15(p + k * 2); }
                else for (int k = 0; k < 4; k++) col[k] = GRIS[g->io[0x47] >> (k * 2) & 3];
                const uint8_t *tb = tile_vram(g, vb, ti);
                uint32_t cx = (i % 32) * 8, cy = (i / 32) * 8;
                dibuja(px, 256, cx, cy, tb, fl, col, 0, 0);
                if (!trivial(tb, 16)) {
                    /* con colores repetidos (paleta de DMG con dos iguales) no se puede volver del dibujo al tile: sin celda */
                    int rep = 0; for (int p1 = 0; p1 < 4; p1++) for (int p2 = p1 + 1; p2 < 4; p2++) if (col[p1] == col[p2]) rep = 1;
                    int32_t k = tv_pon(c, tb);
                    if (k >= 0 && !rep) { struct celda *q = &ce[nc++]; q->x = (uint16_t)cx; q->y = (uint16_t)cy; q->tv = (uint32_t)k; q->fl = (uint8_t)fl; dmov(q->col, col, 16); q->hash = 0; }
                }
            }
            if (nc < 4) { deco_free(px); deco_free(ce); return; }       /* casi vacio: no se guarda */
            for (uint32_t k = 0; k < nc; k++) ce[k].hash = celda_hash(px, 256, ce[k].x, ce[k].y, ce[k].col);
            struct vista *v = &c->fon[c->nfon++]; v->px = px; v->w = 256; v->h = 256; v->c = ce; v->nc = nc; v->firma = 0;
            for (uint32_t i = 0; i < 1024; i++) c->fon_ult[i] = mapa[i];
        }
    }
}
/* ---------------------------------------------------------------- jugar */
/* un cuadro con esos botones, apuntando lo que se ejecuta (cada inicio de instruccion, una vez) */
static void un_cuadro(struct cap *c, uint8_t botones)
{
    struct gb *g = c->g;
    g->botones = botones;
    g->cuadro_listo = 0;
    int32_t hechos = 0, tope = CICLOS_CUADRO * (g->doble ? 2 : 1);
    while (!g->cuadro_listo && hechos < tope + 1000) {
        uint32_t o = gb_rom_dir(g, g->pc);
        if (o != 0xFFFFFFFFu && !bit(c->ini, o)) {
            pon_bit(c->ini, o);
            int l = lr_largo(c->rom + o, c->n - o); if (l < 1) l = 1;
            for (int k = 0; k < l && o + (uint32_t)k < c->n; k++) if (!bit(c->ejec, o + (uint32_t)k)) { pon_bit(c->ejec, o + (uint32_t)k); c->nejec++; }
        }
        int ci = gb_paso(g); hechos += ci;
        c->t2 += g->doble ? (uint64_t)ci : 2ull * (uint64_t)ci;
    }
    g->cuadros++;
}
/* SOMA_774_DECO_COMPLETO: explorar por ramas. Se guarda la partida al final de los 30 segundos; despues, a tramos de 4 segundos,
 * se carga la rama que mas ha dado (y menos se ha usado) y se juega con pulsaciones al azar (siempre las mismas para la misma ROM:
 * la semilla sale de su tamano). Si en un tramo se ejecuta codigo nuevo, alli se guarda una rama nueva. Sin sonido: lo que suena
 * ya se grabo en los 30 segundos. */
static uint32_t azar(uint32_t *s) { uint32_t x = *s; x ^= x << 13; x ^= x >> 17; x ^= x << 5; return *s = x ? x : 0x2545F491u; }
static const uint8_t COMBOS[] = { 0, GB_A, GB_B, GB_START, GB_SELECT, GB_DCHA, GB_IZQ, GB_ARRIBA, GB_ABAJO, GB_DCHA | GB_A, GB_IZQ | GB_A,
                                  GB_DCHA | GB_B, GB_ARRIBA | GB_A, GB_ABAJO | GB_A, GB_A | GB_B, GB_A, GB_DCHA, GB_START };
static int explora(struct cap *c, const struct deco_es *es)
{
    struct gb *g = c->g;
    uint32_t tam = gb_estado_tam();
    uint8_t *est[RAMAS]; uint32_t pts[RAMAS], usos[RAMAS]; int n = 0;
    est[0] = (uint8_t *)deco_alloc(tam);
    if (!est[0]) return 0;                                           /* sin memoria para ramas: se queda en los 30 s */
    gb_estado_guarda(g, est[0], tam); pts[0] = 1; usos[0] = 0; n = 1;
    uint32_t sem = 0x9E3779B9u ^ c->n ^ (uint32_t)c->rom[0x14E] << 8 ^ c->rom[0x14F], quietos = 0;
    int16_t tmp[2048];
    while (c->cuadros_expl + TRAMO <= EXPLORA_CUADROS && quietos < QUIETOS) {
        if (es->cancela && es->cancela(es->ctx)) { for (int i = 0; i < n; i++) deco_free(est[i]); return DECO_E_CANCELA; }
        if (es->fase) es->fase(es->ctx, DECO_F_JUEGA, (int)((CUADROS + c->cuadros_expl) * 100 / (CUADROS + EXPLORA_CUADROS)));
        int k = 0;                                                   /* la rama: la que mas da por cada vez que se uso */
        for (int i = 1; i < n; i++) if ((uint64_t)pts[i] * (usos[k] + 1) > (uint64_t)pts[k] * (usos[i] + 1)) k = i;
        if (gb_estado_carga(g, est[k], tam)) break;
        usos[k]++;
        uint32_t antes = c->nejec, dura = 0; uint8_t bot = 0;
        for (uint32_t f = 0; f < TRAMO; f++) {
            if (!dura) { uint32_t r = azar(&sem); dura = 4 + r % 28; bot = COMBOS[(r >> 8) % sizeof COMBOS]; }
            dura--;
            un_cuadro(c, bot);
            while (gb_saca(g, tmp, 1024) > 0) { }
            if ((c->cuadros_expl + f) % 12 == 0) foto(c);
            if (c->sin_mem) { for (int i = 0; i < n; i++) deco_free(est[i]); return DECO_E_MEMORIA; }
        }
        c->cuadros_expl += TRAMO; c->tramos++;
        uint32_t nuevos = c->nejec - antes;
        if (!nuevos) { quietos++; continue; }
        quietos = 0; c->tramos_nuevos++; pts[k] += nuevos;
        int s = n;                                                   /* una rama nueva aqui: en un hueco o en lugar de la que menos da */
        if (n < RAMAS) { est[n] = (uint8_t *)deco_alloc(tam); if (est[n]) n++; else s = -1; }
        else { s = -1; for (int i = 0; i < n; i++) if (i != k && (s < 0 || (uint64_t)pts[i] * (usos[s] + 1) < (uint64_t)pts[s] * (usos[i] + 1))) s = i; }
        if (s >= 0) { gb_estado_guarda(g, est[s], tam); pts[s] = nuevos; usos[s] = 0; c->ramas++; }
    }
    for (int i = 0; i < n; i++) deco_free(est[i]);
    return 0;
}
static int juega(struct cap *c, const struct deco_es *es)
{
    struct gb *g = c->g;
    uint8_t *copia = (uint8_t *)deco_alloc(c->n);
    if (!copia) return DECO_E_MEMORIA;
    dmov(copia, c->rom, c->n);
    if (gb_carga(g, copia, c->n, -1, "deco")) { deco_free(copia); return DECO_E_ROM; }
    g->destino = g->pantalla;
    gb_pon_salida(g, 44100);
    g->oye = oye; g->oye_ctx = c;
    int16_t tmp[4096];
    for (uint32_t f = 0; f < CUADROS; f++) {
        if (es->cancela && es->cancela(es->ctx)) { deco_free(copia); return DECO_E_CANCELA; }
        if (es->fase && f % 60 == 0) es->fase(es->ctx, DECO_F_JUEGA, (int)(f * 100 / (CUADROS + EXPLORA_CUADROS)));
        un_cuadro(c, mando(f));
        for (;;) {
            int k = gb_saca(g, tmp, 2048); if (k <= 0) break;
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
    g->oye = 0;
    c->ejec_base = c->nejec;
    int x = explora(c, es);                                          /* SOMA_774_DECO_COMPLETO */
    deco_free(copia);
    return x;
}

/* ---------------------------------------------------------------- las regiones de la ROM que no son codigo */
enum { RG_GRAF = 1, RG_PAL, RG_ONDA };
struct region { uint32_t off, len; int tipo; char archivo[48]; uint32_t ntejas; };
struct match { uint32_t off, tv; };
static void ordena(struct match *m, uint32_t n)                    /* por desplazamiento (montones: n puede ser grande) */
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
static uint32_t busca_regiones(struct cap *c, struct region *rg, uint32_t maxr)
{
    uint32_t nr = 0;
    /* los tiles vistos, en la ROM */
    uint32_t cap = 1; while (cap < c->ntv * 2 + 2) cap <<= 1;
    uint32_t *tab = (uint32_t *)deco_alloc(cap * 4); struct match *m = (struct match *)deco_alloc(MATCH_MAX * (uint32_t)sizeof *m);
    if (!tab || !m) { if (tab) deco_free(tab); if (m) deco_free(m); return 0; }
    for (uint32_t i = 0; i < cap; i++) tab[i] = 0;
    for (uint32_t i = 0; i < c->ntv; i++) { uint32_t j = c->tv[i].h & (cap - 1); while (tab[j]) j = (j + 1) & (cap - 1); tab[j] = i + 1; }
    uint32_t nm = 0;
    for (uint32_t o = 0; o + 16 <= c->n && nm < MATCH_MAX; o++) {
        uint32_t h = fnv(c->rom + o, 16), j = h & (cap - 1);
        while (tab[j]) {
            const struct tv *t = &c->tv[tab[j] - 1];
            if (t->h == h) { int ig = 1; for (int k = 0; k < 16; k++) if (t->b[k] != c->rom[o + (uint32_t)k]) { ig = 0; break; } if (ig) { m[nm].off = o; m[nm].tv = tab[j] - 1; nm++; break; } }
            j = (j + 1) & (cap - 1);
        }
    }
    deco_free(tab);
    ordena(m, nm);
    /* tiradas de tiles seguidos (cada 16 bytes, con huecos de hasta 8 tiles), dentro de un banco y sin codigo ejecutado */
    for (uint32_t i = 0; i < nm && nr < maxr; ) {
        uint32_t ini = m[i].off, fin = ini + 16, cuantos = 1, j = i + 1;
        if (ejecutado(c, ini, 16)) { i++; continue; }
        while (j < nm) {
            uint32_t o = m[j].off;
            if (o < fin) { j++; continue; }                             /* otro tile que encaja a medias: no es de esta tirada */
            if ((o - ini) % 16 || o - fin > 8 * 16 || o / 0x4000 != ini / 0x4000 || ejecutado(c, fin, o + 16 - fin)) break;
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
    /* las paletas de la Color (8 bytes) y las ondas (16), si estan en la ROM */
    for (uint32_t p = 0; p < c->npal && nr < maxr; p++)
        for (uint32_t o = 0; o + 8 <= c->n; o++) {
            int ig = 1; for (int k = 0; k < 8; k++) if (c->rom[o + (uint32_t)k] != c->pal[p][k]) { ig = 0; break; }
            if (!ig || ejecutado(c, o, 8) || solapa(rg, nr, o, 8) || o / 0x4000 != (o + 7) / 0x4000) continue;
            struct region *r = &rg[nr++]; r->off = o; r->len = 8; r->tipo = RG_PAL; nombre_off(r->archivo, sizeof r->archivo, "paletas/pal_", o, ".txt");
            break;
        }
    for (uint32_t p = 0; p < c->nonda && nr < maxr; p++)
        for (uint32_t o = 0; o + 16 <= c->n; o++) {
            int ig = 1; for (int k = 0; k < 16; k++) if (c->rom[o + (uint32_t)k] != c->onda[p][k]) { ig = 0; break; }
            if (!ig || ejecutado(c, o, 16) || solapa(rg, nr, o, 16) || o / 0x4000 != (o + 15) / 0x4000) continue;
            struct region *r = &rg[nr++]; r->off = o; r->len = 16; r->tipo = RG_ONDA; nombre_off(r->archivo, sizeof r->archivo, "sonidos/onda_", o, ".txt");
            break;
        }
    /* en orden */
    for (uint32_t a = 1; a < nr; a++) { struct region t = rg[a]; uint32_t b = a; while (b > 0 && rg[b - 1].off > t.off) { rg[b] = rg[b - 1]; b--; } rg[b] = t; }
    return nr;
}

/* ---------------------------------------------------------------- el codigo */
static uint32_t destino_de(const struct cap *c, uint32_t o, uint32_t b, uint16_t d);
static void destino_apunta(struct cap *c, uint32_t o, uint32_t t);
struct gen { struct cap *c; uint8_t *codigo, *etiq; uint32_t banco, o; int intento; char nom[24]; };   /* o: la instruccion que se escribe */
static int cifras_banco(uint32_t n) { return n > 256u * 0x4000u ? 3 : 2; }       /* mas de 256 bancos: tres cifras */
static uint32_t dir_de(uint32_t off) { return off < 0x4000 ? off : 0x4000 + (off & 0x3FFF); }
/* el desplazamiento en la ROM del destino de un salto desde el banco b; 0xFFFFFFFF si no se sabe */
static uint32_t destino_off(const struct cap *c, uint32_t b, uint16_t d)
{
    if (d < 0x4000) return d;
    if (d >= 0x8000) return 0xFFFFFFFFu;
    if (b) return b * 0x4000u + (d - 0x4000u);
    return c->n <= 0x8000 ? d : 0xFFFFFFFFu;
}
static void nombre_etiq(char *o, uint32_t off, uint32_t n)
{
    struct tx t; dzero(&t, sizeof t); tx_c(&t, 'L'); tx_hex(&t, off / 0x4000, cifras_banco(n)); tx_c(&t, '_'); tx_hex(&t, dir_de(off), 4);
    dcp(o, t.d ? t.d : "L", 24); tx_libera(&t);
}
static const char *etiqueta(void *ctx, uint16_t d, int salto)
{
    struct gen *gn = (struct gen *)ctx;
    if (!salto || gn->intento) return 0;
    uint32_t o = destino_de(gn->c, gn->o, gn->banco, d);
    if (o == 0xFFFFFFFFu || o >= gn->c->n || !bit(gn->etiq, o)) return 0;
    nombre_etiq(gn->nom, o, gn->c->n);
    return gn->nom;
}
/* que bytes son instrucciones: lo ejecutado y lo que se sigue de ahi; se apunta en codigo (inicios).
 * SOMA_774_DECO_COMPLETO: tambien sin haberlo ejecutado. Cada camino lleva el banco que se sabe puesto en $4000-$7FFF (bk: -1 no se
 * sabe), que cambia con ld a, n seguido de ld [$2000-$3FFF], a. Los vectores de interrupcion son inicios. Una llamada a un
 * despachador (una rutina que saca la direccion de vuelta de la pila y acaba en jp hl) va seguida de una tabla de direcciones, no
 * de instrucciones: cada palabra se apunta en tabw y su destino se sigue. Un jp hl con un ld hl, tabla poco antes, igual. */
struct sigue { uint32_t o; int32_t bk; };
static uint32_t destino_bk(const struct cap *c, uint32_t b, int32_t bk, uint16_t d)
{
    if (d >= 0x4000 && d < 0x8000 && b == 0 && bk > 0 && (uint32_t)bk * 0x4000u < c->n) return (uint32_t)bk * 0x4000u + (d - 0x4000u);
    return destino_off(c, b, d);
}
/* las primeras instrucciones en t tienen sentido (no hay codigos que no existen, ni graficos) */
static int parece_codigo(const struct cap *c, const uint8_t *en_rg, uint32_t t)
{
    uint32_t o = t, fin_b = (t / 0x4000 + 1) * 0x4000u; if (fin_b > c->n) fin_b = c->n;
    if (c->rom[t] == 0xFF || (t >= 0x104 && t < 0x150)) return 0;     /* rst $38 de relleno, o la cabecera: no es una rutina */
    for (int k = 0; k < 4; k++) {
        if (o >= fin_b) return k > 0;
        int l = lr_largo(c->rom + o, fin_b - o);
        if (!l) return 0;
        for (int x = 0; x < l; x++) if (bit(en_rg, o + (uint32_t)x)) return 0;
        uint16_t d; int f = lr_flujo(c->rom + o, fin_b - o, (uint16_t)dir_de(o), &d);
        if (f == DECO_FL_SALTO || f == DECO_FL_FIN) return 1;
        o += (uint32_t)l;
    }
    return 1;
}
/* la rutina en t saca la vuelta de la pila (pop bc/de/hl) y acaba en jp hl: lo que va detras de cada llamada es una tabla */
static int despachador(const struct cap *c, uint32_t t, uint8_t *mirado, uint8_t *es_desp)
{
    if (t >= c->n) return 0;
    if (bit(mirado, t)) return bit(es_desp, t);
    pon_bit(mirado, t);
    uint32_t o = t; int pop = 0, si = 0;
    for (int k = 0; k < 24 && o < c->n; k++) {
        uint32_t b = o / 0x4000, fin_b = (b + 1) * 0x4000u; if (fin_b > c->n) fin_b = c->n;
        int l = lr_largo(c->rom + o, fin_b - o); if (!l) break;
        uint8_t op = c->rom[o];
        if (op == 0xC1 || op == 0xD1 || op == 0xE1) pop = 1;
        if (op == 0xE9) { si = pop; break; }
        if (op == 0xC3) { uint32_t t2 = destino_off(c, b, (uint16_t)(c->rom[o + 1] | c->rom[o + 2] << 8)); if (t2 >= c->n) break; o = t2; continue; }
        if (op == 0xC9 || op == 0xD9 || op == 0x18 || op == 0xCD || (op & 0xC7) == 0xC7 || op == 0xF1 || op == 0xC5 || op == 0xD5 || op == 0xE5) break;
        o += (uint32_t)l;
        if (o >= fin_b) break;
    }
    if (si) pon_bit(es_desp, t);
    return si;
}
/* una tabla de direcciones en s (del banco b): cada palabra que lleva a algo que parece codigo se apunta y su destino se sigue */
static uint32_t lee_tabla(struct cap *c, const uint8_t *en_rg, const uint8_t *codigo, uint8_t *tabw, uint32_t s0, uint32_t b, int32_t bk,
                          struct sigue *pila, uint32_t *np, uint32_t cap, uint32_t minimo)
{
    uint32_t fin_b = (s0 / 0x4000 + 1) * 0x4000u, k = 0, s = s0; if (fin_b > c->n) fin_b = c->n;
    for (; k < TABLA_MAX && s + 2 <= fin_b; k++, s += 2) {              /* primero se cuentan */
        if (bit(en_rg, s) || bit(en_rg, s + 1) || bit(c->ini, s) || bit(c->ini, s + 1) || bit(codigo, s) || bit(codigo, s + 1) || bit(tabw, s)) break;
        uint16_t d = (uint16_t)(c->rom[s] | c->rom[s + 1] << 8);
        if (d >= 0x8000) break;
        uint32_t t = destino_bk(c, b, bk, d);
        if (t >= c->n || !parece_codigo(c, en_rg, t)) break;
    }
    if (k < minimo) return 0;
    uint32_t n = k; s = s0;
    for (k = 0; k < n; k++, s += 2) {
        uint16_t d = (uint16_t)(c->rom[s] | c->rom[s + 1] << 8);
        uint32_t t = destino_bk(c, b, bk, d);
        if (t != destino_off(c, s / 0x4000, d)) destino_apunta(c, s, t);
        pon_bit(tabw, s);
        if (*np < cap) { pila[*np].o = t; pila[*np].bk = bk; (*np)++; }
    }
    return k;
}
/* el destino que se supo con el banco puesto (de bank 0 a $4000-$7FFF): se apunta por instruccion para las etiquetas */
static void destino_apunta(struct cap *c, uint32_t o, uint32_t t)
{
    if (!c->dmap) return;
    uint32_t h = (o * 2654435761u) & (c->dmap_cap - 1);
    for (uint32_t k = 0; k < c->dmap_cap; k++, h = (h + 1) & (c->dmap_cap - 1))
        if (!c->dmap[h * 2] || c->dmap[h * 2] == o + 1) { if (!c->dmap[h * 2] && c->ndmap * 2 >= c->dmap_cap) return; if (!c->dmap[h * 2]) c->ndmap++; c->dmap[h * 2] = o + 1; c->dmap[h * 2 + 1] = t; return; }
}
static uint32_t destino_de(const struct cap *c, uint32_t o, uint32_t b, uint16_t d)
{
    if (c->dmap && b == 0 && d >= 0x4000 && d < 0x8000) {
        uint32_t h = (o * 2654435761u) & (c->dmap_cap - 1);
        for (uint32_t k = 0; k < c->dmap_cap && c->dmap[h * 2]; k++, h = (h + 1) & (c->dmap_cap - 1)) if (c->dmap[h * 2] == o + 1) return c->dmap[h * 2 + 1];
    }
    return destino_off(c, b, d);
}
struct traza { struct cap *c; uint8_t *codigo, *tabw, *en_rg, *mirado, *es_desp, *dmir; struct sigue *pila; uint32_t np, cap, pasos; };
static void push(struct traza *T, uint32_t o, int32_t bk) { if (T->np < T->cap) { T->pila[T->np].o = o; T->pila[T->np].bk = bk; T->np++; } }
/* sigue el codigo desde o (con el banco bk puesto) hasta un salto sin vuelta, un final o algo ya seguido */
static void traza(struct traza *T, uint32_t o, int32_t bk)
{
    struct cap *c = T->c;
    uint32_t b = o / 0x4000; int32_t a_val = -1; uint32_t hl_tabla = 0xFFFFFFFFu; int hl_edad = 99;
    for (int k = 0; k < 4096 && o < c->n && T->pasos < 8000000; k++, T->pasos++) {
        uint32_t fin_b = (b + 1) * 0x4000u; if (fin_b > c->n) fin_b = c->n;
        int l = lr_largo(c->rom + o, fin_b - o);
        if (!l) break;
        int choca = 0; for (int x = 0; x < l; x++) if (bit(T->en_rg, o + (uint32_t)x) || bit(T->tabw, o + (uint32_t)x)) choca = 1;
        if (choca) break;
        if (k && bit(T->mirado, o)) break;                           /* ya seguido */
        if (!bit(T->codigo, o) && !bit(c->ini, o)) c->estaticos++;
        pon_bit(T->codigo, o); pon_bit(T->mirado, o);
        uint8_t op = c->rom[o];
        /* el banco: ld a, n / ld [$2000-$3FFF], a */
        if (op == 0x3E) a_val = c->rom[o + 1];
        else if (op == 0xEA) { uint16_t nn = (uint16_t)(c->rom[o + 1] | c->rom[o + 2] << 8); if (nn >= 0x2000 && nn < 0x4000) { bk = a_val >= 0 ? (a_val ? a_val : 1) : -1; c->cambios_banco++; } }
        else if (op != 0xE0 && op != 0x77 && op != 0xF3 && op != 0xFB && op != 0x00 && op != 0x01 && op != 0x11 && op != 0x21 && op != 0x31 &&
                 op != 0x06 && op != 0x0E && op != 0x16 && op != 0x1E && op != 0x26 && op != 0x2E && op != 0x36) a_val = -1;
        /* ld hl, tabla (para un jp hl de poco despues) */
        if (op == 0x21) { hl_tabla = (uint32_t)(c->rom[o + 1] | c->rom[o + 2] << 8); hl_edad = 0; } else hl_edad++;
        uint16_t d = 0; int f = lr_flujo(c->rom + o, fin_b - o, (uint16_t)dir_de(o), &d);
        if (f == DECO_FL_SALTO || f == DECO_FL_SI || f == DECO_FL_LLAMA) {
            uint32_t t = destino_bk(c, b, bk, d);
            if (t != destino_off(c, b, d) && t < c->n) destino_apunta(c, o, t);
            if (t != 0xFFFFFFFFu && t < c->n && !bit(T->en_rg, t) && !bit(T->mirado, t)) push(T, t, bk);
            if (f == DECO_FL_LLAMA && t < c->n && o + (uint32_t)l < fin_b && !bit(c->ini, o + (uint32_t)l) && despachador(c, t, T->dmir, T->es_desp)) {
                uint32_t ne = lee_tabla(c, T->en_rg, T->codigo, T->tabw, o + (uint32_t)l, b, bk, T->pila, &T->np, T->cap, 1);
                if (ne) { c->despachos++; c->entradas += ne; break; }  /* detras de la llamada va la tabla, no mas codigo */
            }
        }
        if (op == 0xE9 && hl_edad <= 16 && hl_tabla < 0x8000) {         /* jp hl: la tabla del ld hl de antes */
            uint32_t t = destino_bk(c, b, bk, (uint16_t)hl_tabla);
            if (t < c->n) { uint32_t ne = lee_tabla(c, T->en_rg, T->codigo, T->tabw, t, t / 0x4000, bk, T->pila, &T->np, T->cap, 2); if (ne) { c->tablas++; c->entradas += ne; } }
        }
        if (f == DECO_FL_SALTO || f == DECO_FL_FIN) break;
        o += (uint32_t)l;
        if (o >= fin_b) break;
    }
}
static void marca_codigo(struct cap *c, const struct region *rg, uint32_t nr, uint8_t *codigo, uint8_t *tabw)
{
    uint32_t nb = c->n / 8 + 1;
    struct traza T; dzero(&T, sizeof T);
    T.c = c; T.codigo = codigo; T.tabw = tabw; T.cap = 65536;
    T.en_rg = (uint8_t *)deco_alloc(nb); T.mirado = (uint8_t *)deco_alloc(nb); T.es_desp = (uint8_t *)deco_alloc(nb); T.dmir = (uint8_t *)deco_alloc(nb);
    T.pila = (struct sigue *)deco_alloc(T.cap * (uint32_t)sizeof *T.pila);
    if (!c->dmap) { c->dmap_cap = 16384; c->dmap = (uint32_t *)deco_alloc(c->dmap_cap * 8); }
    if (c->dmap) dzero(c->dmap, c->dmap_cap * 8);
    c->ndmap = 0;
    if (T.en_rg && T.mirado && T.es_desp && T.dmir && T.pila) {
        dzero(T.en_rg, nb); dzero(T.mirado, nb); dzero(T.es_desp, nb); dzero(T.dmir, nb);
        for (uint32_t i = 0; i < nr; i++) for (uint32_t k = 0; k < rg[i].len; k++) pon_bit(T.en_rg, rg[i].off + k);
        /* lo ejecutado, de abajo arriba (asi cada tramo seguido se lee desde su principio, con su ld hl y su banco); despues los
         * vectores de interrupcion (VBlank, LCD, temporizador, serie, mando) y la entrada; y lo que vaya saliendo */
        for (uint32_t o = 0; o < c->n; o++)
            if (bit(c->ini, o) && !bit(T.en_rg, o) && !bit(T.mirado, o)) { traza(&T, o, o >= 0x4000 ? (int32_t)(o / 0x4000) : -1); while (T.np) { struct sigue sg = T.pila[--T.np]; if (!bit(T.mirado, sg.o)) traza(&T, sg.o, sg.bk); } }
        static const uint16_t VEC[] = { 0x40, 0x48, 0x50, 0x58, 0x60, 0x100 };
        for (uint32_t v = 0; v < sizeof VEC / sizeof VEC[0]; v++)
            if (VEC[v] < c->n && !bit(T.mirado, VEC[v]) && parece_codigo(c, T.en_rg, VEC[v])) push(&T, VEC[v], -1);
        while (T.np) { struct sigue sg = T.pila[--T.np]; if (!bit(T.mirado, sg.o)) traza(&T, sg.o, sg.bk); }
    }
    if (T.pila) deco_free(T.pila);
    if (T.en_rg) deco_free(T.en_rg);
    if (T.mirado) deco_free(T.mirado);
    if (T.es_desp) deco_free(T.es_desp);
    if (T.dmir) deco_free(T.dmir);
}
/* el largo de la instruccion en o si de verdad va a ir como instruccion; 0 si van datos */
static int instr_en(const struct cap *c, const uint8_t *codigo, const uint8_t *tabw, uint32_t o, uint32_t fin_b, uint32_t sig_rg)
{
    if (!bit(codigo, o) || bit(tabw, o)) return 0;
    int l = lr_largo(c->rom + o, fin_b - o); if (!l) return 0;
    if (o + (uint32_t)l > sig_rg) return 0;
    for (int x = 1; x < l; x++) if (bit(tabw, o + (uint32_t)x)) return 0;   /* SOMA_774: una tabla de saltos manda */
    for (int x = 1; x < l; x++) if (bit(codigo, o + (uint32_t)x) && bit(c->ini, o + (uint32_t)x) && !bit(c->ini, o)) return 0;   /* tapa una instruccion ejecutada */
    return l;
}
/* SOMA_774_DECO_COMPLETO: una palabra de una tabla de saltos en o (y cabe antes de lo siguiente) */
static int tabla_en(const uint8_t *tabw, uint32_t o, uint32_t sig_rg) { return bit(tabw, o) && o + 2 <= sig_rg; }
/* SOMA_774_DECO_COMPLETO: cobertura.txt: de cada banco, cuanto es codigo, tablas de saltos, graficos, otras cosas (paletas, ondas)
 * y datos sin saber; y cuanto se ejecuto al jugar. Mas como se exploro y lo que se siguio sin ejecutar */
enum { COB_CODIGO = 0, COB_TABLA, COB_GRAF, COB_OTRO, COB_DATOS, COB_N };
static void pct(struct tx *t, uint32_t a, uint32_t b)
{
    uint32_t x = b ? (uint32_t)((uint64_t)a * 1000u / b) : 0;
    if (x < 1000) tx_c(t, ' ');
    if (x < 100) tx_c(t, ' ');
    tx_num(t, x / 10); tx_c(t, ','); tx_num(t, x % 10); tx_c(t, '%');
}
static int cobertura(struct cap *c, struct mfs *m, const uint32_t *cob, uint32_t bancos)
{
    struct tx t; dzero(&t, sizeof t);
    uint32_t tot[COB_N] = { 0 }, ej = 0;
    for (uint32_t b = 0; b < bancos; b++) for (int k = 0; k < COB_N; k++) tot[k] += cob[b * COB_N + k];
    for (uint32_t i = 0; i < c->n; i++) if (bit(c->ejec, i)) ej++;
    tx_pon(&t, "# cobertura.txt: cu\303\241nto de la ROM ha entendido el Deconstructor de SOMA\n\n");
    tx_pon(&t, "c\303\263mo se jug\303\263:\n");
    tx_pon(&t, "  30 segundos con pulsaciones de mando a ratos (1.800 cuadros)\n");
    tx_pon(&t, "  y despu\303\251s, explorando por ramas: "); tx_num(&t, c->cuadros_expl); tx_pon(&t, " cuadros en "); tx_num(&t, c->tramos);
    tx_pon(&t, " tramos de 4 s; "); tx_num(&t, c->tramos_nuevos); tx_pon(&t, " dieron c\303\263digo nuevo y de ellos salieron "); tx_num(&t, c->ramas);
    tx_pon(&t, " ramas (partidas guardadas)\n");
    tx_pon(&t, "  ejecutado: "); tx_num(&t, ej); tx_pon(&t, " bytes ("); tx_num(&t, c->ejec_base); tx_pon(&t, " en los 30 segundos y "); tx_num(&t, ej > c->ejec_base ? ej - c->ejec_base : 0); tx_pon(&t, " m\303\241s explorando)\n\n");
    tx_pon(&t, "lo que se sigui\303\263 sin ejecutarlo:\n");
    tx_pon(&t, "  instrucciones encontradas siguiendo el c\303\263digo: "); tx_num(&t, c->estaticos); tx_c(&t, '\n');
    tx_pon(&t, "  cambios de banco le\303\255dos (ld a, n / ld [$2000], a): "); tx_num(&t, c->cambios_banco); tx_c(&t, '\n');
    tx_pon(&t, "  tablas de saltos (jp hl): "); tx_num(&t, c->tablas); tx_pon(&t, "; tablas detr\303\241s de un despachador (rst o call): "); tx_num(&t, c->despachos);
    tx_pon(&t, "; "); tx_num(&t, c->entradas); tx_pon(&t, " entradas en total\n\n");
    tx_pon(&t, "en toda la ROM ("); tx_num(&t, c->n); tx_pon(&t, " bytes):\n");
    static const char *const NOM[COB_N] = { "c\303\263digo (instrucciones)", "tablas de saltos", "gr\303\241ficos (PNG editables)", "paletas y ondas", "datos sin saber qu\303\251 son" };
    for (int k = 0; k < COB_N; k++) { tx_pon(&t, "  "); pct(&t, tot[k], c->n); tx_c(&t, ' '); tx_pon(&t, NOM[k]); tx_pon(&t, " ("); tx_num(&t, tot[k]); tx_pon(&t, " bytes)\n"); }
    tx_pon(&t, "  "); pct(&t, ej, c->n); tx_pon(&t, " se ejecut\303\263 al jugar\n");
    uint32_t vacio = 0; for (uint32_t i = 0; i < c->n; ) { uint8_t v = c->rom[i]; uint32_t j = i; while (j < c->n && c->rom[j] == v) j++; if (j - i >= 64 && (v == 0xFF || v == 0x00)) vacio += j - i; i = j; }
    if (c->parece_zonas) { tx_pon(&t, "  de los gr\303\241ficos, "); tx_num(&t, c->parece_tejas); tx_pon(&t, " tiles en "); tx_num(&t, c->parece_zonas);
                           tx_pon(&t, " zonas no se vieron al jugar pero lo parecen (tiles/parece_*.png)\n"); }   /* SOMA_775 */
    tx_pon(&t, "  de los datos, "); tx_num(&t, vacio); tx_pon(&t, " bytes son relleno ($FF o $00 seguidos): sitio libre del cartucho\n\n");
    tx_pon(&t, "banco a banco (c\303\263digo, tablas, gr\303\241ficos, paletas y ondas, datos, ejecutado):\n");
    for (uint32_t b = 0; b < bancos; b++) {
        uint32_t ini = b * 0x4000, fin = ini + 0x4000 > c->n ? c->n : ini + 0x4000, eb = 0;
        for (uint32_t i = ini; i < fin; i++) if (bit(c->ejec, i)) eb++;
        tx_pon(&t, "  banco "); tx_hex(&t, b, cifras_banco(c->n)); tx_c(&t, ':');
        for (int k = 0; k < COB_N; k++) pct(&t, cob[b * COB_N + k], fin - ini);
        tx_pon(&t, "   ej."); pct(&t, eb, fin - ini); tx_c(&t, '\n');
    }
    tx_pon(&t, "\nLo que queda como datos puede ser c\303\263digo al que no se lleg\303\263 (niveles posteriores, llamadas a otro banco por\n");
    tx_pon(&t, "una rutina), gr\303\241ficos comprimidos, textos, mapas o la m\303\272sica. Se monta igual y se puede editar a mano.\n");
    return mfs_texto(m, "cobertura.txt", &t) ? -1 : 0;
}
static void dato_linea(struct tx *t, const uint8_t *p, uint32_t n) { tx_pon(t, "    db "); for (uint32_t i = 0; i < n; i++) { if (i) tx_pon(t, ", "); tx_c(t, '$'); tx_hex(t, p[i], 2); } tx_c(t, '\n'); }
static int hace_codigo(struct cap *c, struct region *rg, uint32_t nr, struct mfs *m, int intento, struct deco_res *r, struct tx *mapa)
{
    uint8_t *codigo = (uint8_t *)deco_alloc(c->n / 8 + 1), *etiq = (uint8_t *)deco_alloc(c->n / 8 + 1), *tabw = (uint8_t *)deco_alloc(c->n / 8 + 1);
    if (!codigo || !etiq || !tabw) { if (codigo) deco_free(codigo); if (etiq) deco_free(etiq); if (tabw) deco_free(tabw); return DECO_E_MEMORIA; }
    dzero(codigo, c->n / 8 + 1); dzero(etiq, c->n / 8 + 1); dzero(tabw, c->n / 8 + 1);
    c->estaticos = c->tablas = c->entradas = c->despachos = c->cambios_banco = 0;
    if (intento < 2) marca_codigo(c, rg, nr, codigo, tabw);
    uint32_t bancos = (c->n + 0x3FFF) / 0x4000;
    uint32_t *cob = (uint32_t *)deco_alloc(bancos * COB_N * 4);             /* SOMA_774: cuanto de cada banco es que */
    if (!cob) { deco_free(codigo); deco_free(etiq); deco_free(tabw); return DECO_E_MEMORIA; }
    dzero(cob, bancos * COB_N * 4);
    /* primero, que inicios van de verdad (y asi a que destinos se les pone etiqueta) */
    for (uint32_t b = 0; b < bancos; b++) {
        uint32_t ini = b * 0x4000, fin = ini + 0x4000 > c->n ? c->n : ini + 0x4000, ir = 0;
        while (ir < nr && rg[ir].off < ini) ir++;
        for (uint32_t o = ini; o < fin; ) {
            if (ir < nr && rg[ir].off == o) { o += rg[ir].len; ir++; continue; }
            uint32_t sig = ir < nr && rg[ir].off < fin ? rg[ir].off : fin;
            if (tabla_en(tabw, o, sig)) { uint32_t t = destino_de(c, o, b, (uint16_t)(c->rom[o] | c->rom[o + 1] << 8)); if (t != 0xFFFFFFFFu && t < c->n) pon_bit(etiq, t); o += 2; continue; }
            int l = instr_en(c, codigo, tabw, o, fin, sig);
            if (!l) { o++; continue; }
            uint16_t d = 0; int f = lr_flujo(c->rom + o, fin - o, (uint16_t)dir_de(o), &d);
            if (f == DECO_FL_SALTO || f == DECO_FL_SI || f == DECO_FL_LLAMA) { uint32_t t = destino_de(c, o, b, d); if (t != 0xFFFFFFFFu && t < c->n) pon_bit(etiq, t); }
            o += (uint32_t)l;
        }
    }
    /* las etiquetas solo donde de verdad empieza una instruccion: se comprueba al escribir (si no, no se pone y el salto va con numero) */
    struct gen gn; dzero(&gn, sizeof gn); gn.c = c; gn.codigo = codigo; gn.etiq = etiq; gn.intento = intento;
    /* quitar las etiquetas que no caen en un inicio */
    for (uint32_t b = 0; b < bancos; b++) {
        uint32_t ini = b * 0x4000, fin = ini + 0x4000 > c->n ? c->n : ini + 0x4000, ir = 0;
        while (ir < nr && rg[ir].off < ini) ir++;
        for (uint32_t o = ini; o < fin; ) {
            if (ir < nr && rg[ir].off == o) { for (uint32_t k = 0; k < rg[ir].len; k++) if (bit(etiq, o + k)) etiq[(o + k) >> 3] &= (uint8_t)~(1u << ((o + k) & 7)); o += rg[ir].len; ir++; continue; }
            uint32_t sig = ir < nr && rg[ir].off < fin ? rg[ir].off : fin;
            if (tabla_en(tabw, o, sig)) { for (uint32_t x = 0; x < 2; x++) if (bit(etiq, o + x)) etiq[(o + x) >> 3] &= (uint8_t)~(1u << ((o + x) & 7)); o += 2; continue; }
            int l = instr_en(c, codigo, tabw, o, fin, sig);
            if (!l) { if (bit(etiq, o)) etiq[o >> 3] &= (uint8_t)~(1u << (o & 7)); o++; continue; }
            for (int x = 1; x < l; x++) if (bit(etiq, o + (uint32_t)x)) etiq[(o + (uint32_t)x) >> 3] &= (uint8_t)~(1u << ((o + (uint32_t)x) & 7));
            o += (uint32_t)l;
        }
    }
    for (uint32_t b = 0; b < bancos; b++) {
        uint32_t ini = b * 0x4000, fin = ini + 0x4000 > c->n ? c->n : ini + 0x4000, ir = 0;
        gn.banco = b;
        struct tx t; dzero(&t, sizeof t);
        tx_pon(&t, "; codigo/banco_"); tx_hex(&t, b, cifras_banco(c->n)); tx_pon(&t, ".asm: el banco "); tx_num(&t, b); tx_pon(&t, " de la ROM ($"); tx_hex(&t, ini, 6); tx_pon(&t, "-$"); tx_hex(&t, fin - 1, 6);
        tx_pon(&t, "),\n; que el programa ve en $"); tx_hex(&t, dir_de(ini), 4); tx_pon(&t, "-$"); tx_hex(&t, dir_de(fin - 1), 4); tx_pon(&t, ".\n");
        tx_pon(&t, "; Hecho por el Deconstructor de SOMA. Lo que se ejecut\303\263 al jugar (y lo que se sigue de ah\303\255) va como instrucciones;\n");
        tx_pon(&t, "; lo dem\303\241s, como datos (db). Las etiquetas (L01_4A2F) son destinos de saltos: banco 1, direcci\303\263n $4A2F.\n");
        tx_pon(&t, "; Se puede editar: \302\253Reconstruir\302\273 lo vuelve a montar. Si cambias el tama\303\261o de algo, lo de detr\303\241s se mueve.\n\n");
        tx_pon(&t, "    rom $"); tx_hex(&t, ini, 6); tx_pon(&t, "\n    org $"); tx_hex(&t, dir_de(ini), 4); tx_pon(&t, "\n\n");
        uint8_t pend[16]; uint32_t np = 0;
        while (ir < nr && rg[ir].off < ini) ir++;
        for (uint32_t o = ini; o < fin; ) {
            uint32_t sig = ir < nr && rg[ir].off < fin ? rg[ir].off : fin;
            int en_rg = ir < nr && rg[ir].off == o;
            int tw = !en_rg && tabla_en(tabw, o, sig);                  /* SOMA_774_DECO_COMPLETO: una palabra de una tabla de saltos */
            int l = en_rg || tw ? 0 : instr_en(c, codigo, tabw, o, fin, sig);
            int lab = !intento && !en_rg && bit(etiq, o);
            if ((en_rg || tw || l || lab || np == 16) && np) { dato_linea(&t, pend, np); r->datos += np; cob[b * COB_N + COB_DATOS] += np; np = 0; }
            if (lab) { char e[24]; nombre_etiq(e, o, c->n); tx_pon(&t, e); tx_pon(&t, ":\n"); }
            if (o == 0x100) tx_pon(&t, "    ; aqu\303\255 empieza el juego (el arranque de la consola salta a $0100)\n");
            if (en_rg) {
                struct region *q = &rg[ir];
                if (q->tipo == RG_GRAF) { tx_pon(&t, "    incpng \""); tx_pon(&t, q->archivo); tx_pon(&t, "\", 2bpp, "); tx_num(&t, q->ntejas);
                                          if (q->archivo[6] == 'p') tx_pon(&t, "    ; parecen gr\303\241ficos: no se vieron al jugar");   /* SOMA_775 */
                                          tx_c(&t, '\n'); }
                else if (q->tipo == RG_PAL) { tx_pon(&t, "    incpal \""); tx_pon(&t, q->archivo); tx_pon(&t, "\", 4\n"); }
                else { tx_pon(&t, "    incwave \""); tx_pon(&t, q->archivo); tx_pon(&t, "\", 32\n"); }
                cob[b * COB_N + (q->tipo == RG_GRAF ? COB_GRAF : COB_OTRO)] += q->len;
                o += q->len; ir++; continue;
            }
            if (tw) {
                uint16_t d = (uint16_t)(c->rom[o] | c->rom[o + 1] << 8);
                gn.o = o;
                const char *e = etiqueta(&gn, d, 1);
                tx_pon(&t, "    dw ");
                if (e) tx_pon(&t, e); else { tx_c(&t, '$'); tx_hex(&t, d, 4); }
                tx_pon(&t, "    ; tabla de saltos\n");
                cob[b * COB_N + COB_TABLA] += 2; o += 2; continue;
            }
            if (l) {
                char ins[96]; gn.o = o; lr_dis(c->rom + o, fin - o, (uint16_t)dir_de(o), ins, sizeof ins, etiqueta, &gn);
                tx_pon(&t, "    "); tx_pon(&t, ins); tx_c(&t, '\n');
                cob[b * COB_N + COB_CODIGO] += (uint32_t)l;
                r->instrucciones++; o += (uint32_t)l; continue;
            }
            pend[np++] = c->rom[o]; o++;
        }
        if (np) { dato_linea(&t, pend, np); r->datos += np; cob[b * COB_N + COB_DATOS] += np; }
        char ruta[40]; struct tx rn; dzero(&rn, sizeof rn); tx_pon(&rn, "codigo/banco_"); tx_hex(&rn, b, cifras_banco(c->n)); tx_pon(&rn, ".asm"); dcp(ruta, rn.d ? rn.d : "", sizeof ruta); tx_libera(&rn);
        if (mfs_texto(m, ruta, &t)) { deco_free(codigo); deco_free(etiq); deco_free(tabw); deco_free(cob); return DECO_E_MEMORIA; }
        tx_pon(mapa, "archivo "); tx_pon(mapa, ruta); tx_c(mapa, '\n');
        r->codigo_archivos++;
    }
    deco_free(codigo); deco_free(etiq); deco_free(tabw);
    if (cobertura(c, m, cob, bancos)) { deco_free(cob); return DECO_E_MEMORIA; }
    deco_free(cob);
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
static int hace_vgm(struct cap *c, struct mfs *m, const char *ruta, uint32_t s0, uint32_t s1)
{
    struct tx t; dzero(&t, sizeof t);
    for (int i = 0; i < 0x100; i++) tx_c(&t, 0);
    /* como esta el sonido al empezar: lo ultimo escrito antes de s0 */
    int16_t estado[0x30]; for (int i = 0; i < 0x30; i++) estado[i] = -1;
    uint32_t e = 0;
    for (; e < c->nev && c->ev[e].t < s0; e++) estado[c->ev[e].r] = c->ev[e].v;
    if (estado[0x16] >= 0) { tx_c(&t, (char)0xB3); tx_c(&t, 0x16); tx_c(&t, (char)estado[0x16]); }
    for (int r = 0x20; r < 0x30; r++) if (estado[r] >= 0) { tx_c(&t, (char)0xB3); tx_c(&t, (char)r); tx_c(&t, (char)estado[r]); }
    for (int r = 0; r < 0x16; r++) if (estado[r] >= 0) { tx_c(&t, (char)0xB3); tx_c(&t, (char)r); tx_c(&t, (char)estado[r]); }
    uint32_t ahora = s0;
    for (; e < c->nev && c->ev[e].t < s1; e++) {
        if (c->ev[e].t > ahora) { vgm_espera(&t, c->ev[e].t - ahora); ahora = c->ev[e].t; }
        tx_c(&t, (char)0xB3); tx_c(&t, (char)c->ev[e].r); tx_c(&t, (char)c->ev[e].v);
    }
    if (s1 > ahora) vgm_espera(&t, s1 - ahora);
    tx_c(&t, (char)0x66);
    if (t.err || !t.d) { tx_libera(&t); return -1; }
    uint8_t *h = (uint8_t *)t.d;
    h[0] = 'V'; h[1] = 'g'; h[2] = 'm'; h[3] = ' ';
    le32(h + 0x04, t.n - 4); le32(h + 0x08, 0x161); le32(h + 0x18, s1 - s0); le32(h + 0x34, 0x100 - 0x34); le32(h + 0x80, 4194304);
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
/* las escenas: trozos con sonido separados por mas de 1,5 s de silencio */
static uint32_t musica(struct cap *c, struct mfs *m)
{
    uint32_t win = 4410, nw = c->nwav / win, nesc = 0, i = 0;
    while (i < nw && nesc < 8) {
        while (i < nw) { int pico = 0; for (uint32_t k = i * win * 2; k < (i + 1) * win * 2; k++) { int v = c->wav[k] < 0 ? -c->wav[k] : c->wav[k]; if (v > pico) pico = v; } if (pico > 300) break; i++; }
        if (i >= nw) break;
        uint32_t a = i, sil = 0, z = i;
        while (i < nw && sil < 15) { int pico = 0; for (uint32_t k = i * win * 2; k < (i + 1) * win * 2; k++) { int v = c->wav[k] < 0 ? -c->wav[k] : c->wav[k]; if (v > pico) pico = v; } if (pico > 300) { sil = 0; z = i + 1; } else sil++; i++; }
        if (z - a < 20) continue;                                     /* menos de 2 s: un efecto, no una escena */
        char r1[48], r2[48]; struct tx t; dzero(&t, sizeof t);
        tx_pon(&t, "musica/escena_"); tx_num(&t, nesc + 1 < 10 ? 0 : (nesc + 1) / 10); tx_num(&t, (nesc + 1) % 10);
        dcp(r1, t.d ? t.d : "", sizeof r1); tx_libera(&t);
        dcp(r2, r1, sizeof r2); { uint32_t k = dl(r1); dcp(r1 + k, ".vgm", sizeof r1 - k); dcp(r2 + k, ".wav", sizeof r2 - k); }
        if (hace_vgm(c, m, r1, a * win, z * win) || hace_wav(m, r2, c->wav + a * win * 2, (z - a) * win)) break;
        nesc++;
    }
    return nesc;
}

/* ---------------------------------------------------------------- los textos */
static const char *const LEEME =
    "El Deconstructor de SOMA\n"
    "========================\n\n"
    "Esta carpeta es un juego desmontado. Con ella se vuelve a montar la ROM: en la ficha del juego, \302\253Reconstruir\302\273\n"
    "(o en la Terminal: megadrive reconstruye <carpeta>). Sin tocar nada, la ROM sale id\303\251ntica a la original.\n\n"
    "juego.txt      los datos del juego (cabecera, tama\303\261o, sumas) y su ficha de la Juegoteca\n"
    "mapa.txt       qu\303\251 hay en cada trozo de la ROM y en qu\303\251 archivo. No lo cambies.\n"
    "codigo/        el programa en ensamblador del procesador de la Game Boy (sintaxis de RGBDS), un archivo por banco de 16 KB.\n"
    "               Lo que se ejecut\303\263 al jugar va como instrucciones; lo dem\303\241s, como datos (db). Se puede editar.\n"
    "               Directivas: rom (sitio en la ROM), org (direcci\303\263n que ve el programa), db, dw, ds,\n"
    "               incpng (tiles de un PNG), incpal (una paleta), incwave (una onda), incbin.\n"
    "tiles/         los gr\303\241ficos que est\303\241n en la ROM, 16 tiles por fila, en cuatro grises. Ed\303\255talos con cualquier\n"
    "               programa de dibujo sin cambiar el tama\303\261o: cada gris es un color del tile.\n"
    "               no_en_rom.png: tiles que se vieron pero que en la ROM est\303\241n comprimidos o los hace el programa.\n"
    "               parece_XXXXXX.png: datos que no se vieron al jugar pero tienen forma de tiles. Si no lo son, no pasa\n"
    "               nada: sin tocarlos vuelven a dar los mismos bytes.\n"
    "sprites/       los sprites que se vieron, montados, con sus colores. El rosa es transparente.\n"
    "fondos/        los fondos que se vieron (el mapa entero, 256x256).\n"
    "               Si cambias un sprite o un fondo, el cambio va a sus tiles de la ROM (vistas.txt dice de cu\303\241les).\n"
    "               Si el mismo tile se dibuja distinto en dos sitios, al montar se dice cu\303\241les.\n"
    "paletas/       las paletas (Game Boy Color): un color por l\303\255nea en el formato de la consola ($7FFF), y el PNG con\n"
    "               las muestras. Las que est\303\241n en la ROM (pal_XXXXXX.txt) se pueden cambiar.\n"
    "musica/        lo que son\303\263 al jugar, por escenas: VGM (lo que se mand\303\263 al chip de sonido) y WAV.\n"
    "               Las notas siguen en el c\303\263digo, como datos: la m\303\272sica se cambia ah\303\255.\n"
    "sonidos/       las ondas del canal de muestras (32 valores de 0 a F) y c\303\263mo suenan. Las de la ROM se pueden cambiar.\n"
    "vista_previa.png  un vistazo.\n"
    "cobertura.txt  cu\303\241nto de la ROM es c\303\263digo, tablas de saltos, gr\303\241ficos o datos, banco a banco, y c\303\263mo se explor\303\263.\n\n"
    "Solo con juegos que tengas derecho a desmontar: los libres, o los tuyos.\n";

static void cab_gb(struct tx *t, const uint8_t *rom, uint32_t n)
{
    char nm[17]; int k = 0; for (int i = 0; i < 16 && rom[0x134 + i] >= 32 && rom[0x134 + i] < 127; i++) nm[k++] = (char)rom[0x134 + i];
    nm[k] = 0;
    tx_pon(t, "nombre interno: "); tx_pon(t, nm); tx_c(t, '\n');
    tx_pon(t, "color: "); tx_pon(t, rom[0x143] == 0xC0 ? "solo Game Boy Color" : rom[0x143] == 0x80 ? "Game Boy y Game Boy Color" : "Game Boy"); tx_c(t, '\n');
    tx_pon(t, "super game boy: "); tx_pon(t, rom[0x146] == 3 ? "s\303\255" : "no"); tx_c(t, '\n');
    tx_pon(t, "cartucho: $"); tx_hex(t, rom[0x147], 2); tx_c(t, '\n');
    tx_pon(t, "bancos de rom: "); tx_num(t, (n + 0x3FFF) / 0x4000); tx_c(t, '\n');
    tx_pon(t, "ram del cartucho: $"); tx_hex(t, rom[0x149], 2); tx_c(t, '\n');
    tx_pon(t, "destino: "); tx_pon(t, rom[0x14A] ? "fuera de Jap\303\263n" : "Jap\303\263n"); tx_c(t, '\n');
    tx_pon(t, "version: "); tx_num(t, rom[0x14C]); tx_c(t, '\n');
    uint8_t s = 0; for (int i = 0x134; i <= 0x14C; i++) s = (uint8_t)(s - rom[i] - 1);
    tx_pon(t, "suma de la cabecera: $"); tx_hex(t, rom[0x14D], 2); tx_pon(t, s == rom[0x14D] ? " (bien)" : " (no cuadra)"); tx_c(t, '\n');
    tx_pon(t, "suma global: $"); tx_hex(t, (uint32_t)rom[0x14E] << 8 | rom[0x14F], 4); tx_c(t, '\n');
}
void deco_gb_sumas(uint8_t *rom, uint32_t n)
{
    if (n < 0x150) return;
    uint8_t s = 0; for (int i = 0x134; i <= 0x14C; i++) s = (uint8_t)(s - rom[i] - 1);
    rom[0x14D] = s;
    uint32_t g = 0; for (uint32_t i = 0; i < n; i++) if (i != 0x14E && i != 0x14F) g += rom[i];
    rom[0x14E] = (uint8_t)(g >> 8); rom[0x14F] = (uint8_t)g;
}

/* ---------------------------------------------------------------- todo */
static void escala(uint32_t *d, uint32_t dw, uint32_t dx, uint32_t dy, uint32_t w, uint32_t h, const uint32_t *s, uint32_t sw, uint32_t sh)
{
    for (uint32_t y = 0; y < h; y++) for (uint32_t x = 0; x < w; x++) { uint32_t v = s[(y * sh / h) * sw + x * sw / w]; if (v != TRANSP) d[(dy + y) * dw + dx + x] = v; }
}
static void libera_cap(struct cap *c)
{
    if (c->dmap) deco_free(c->dmap);
    if (c->g) deco_free(c->g);
    if (c->ejec) deco_free(c->ejec);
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
void deco_gb_suelta(void *cap) { struct cap *c = (struct cap *)cap; if (c) { libera_cap(c); deco_free(c); } }
/* SOMA_775_DECO_GRAFICOS: los graficos que no se vieron al jugar (niveles posteriores, menus a los que no se llego) pero estan en
 * la ROM tal cual. Entre lo que no es codigo, ni tabla, ni otra region, ni se ejecuto, se miran los trozos de 16 bytes (alineados a 16):
 * un tile de 2 bits por pixel son 8 filas de dos planos, y en un dibujo de verdad los dos planos casi siempre van de la mano (iguales,
 * uno vacio o lleno, uno contenido en el otro, o sin pixeles en comun), las filas se repiten y no todo es texto. Si al menos 4 seguidos lo cumplen, es una
 * region de graficos mas (tiles/parece_XXXXXX.png). Si no lo era, no pasa nada: el PNG vuelve a dar los mismos bytes. */
static int pc8(uint8_t x) { int n = 0; while (x) { n += x & 1; x >>= 1; } return n; }
/* 1 si los 16 bytes parecen un tile, 0 si no, -1 si son todos iguales (un tile vacio: ni si ni no) */
static int teja_parece(const uint8_t *b)
{
    int igual = 1; for (int k = 1; k < 16; k++) if (b[k] != b[0]) { igual = 0; break; }
    if (igual) return -1;
    int buenas = 0, texto = 0, tri = 0, ham = 0, llenas = 0;
    for (int f = 0; f < 8; f++) {
        uint8_t lo = b[f * 2], hi = b[f * 2 + 1];
        if (lo == hi || !lo || !hi || lo == 0xFF || hi == 0xFF || (lo & hi) == lo || (lo & hi) == hi || !(lo & hi)) buenas++;
        if (pc8((uint8_t)(lo | hi)) >= 3) llenas++;
        if (f) ham += pc8((uint8_t)((lo | hi) ^ (b[f * 2 - 2] | b[f * 2 - 1])));
    }
    for (int k = 0; k < 16; k++) if (b[k] >= 0x20 && b[k] < 0x7F) texto++;
    for (int k = 0; k + 2 < 16; k++) if (b[k + 1] == (uint8_t)(b[k] + 1) && b[k + 2] == (uint8_t)(b[k] + 2)) tri++;
    if (texto >= 15 || tri >= 2) return 0;                          /* un texto, o numeros seguidos (un mapa de tiles) */
    return buenas >= 6 && ham <= 24 && llenas >= 2;
}
static uint32_t parecen_graficos(struct cap *c, struct region *rg, uint32_t nr, uint32_t maxr)
{
    uint32_t nb = c->n / 8 + 1;
    uint8_t *codigo = (uint8_t *)deco_alloc(nb), *tabw = (uint8_t *)deco_alloc(nb), *ocupa = (uint8_t *)deco_alloc(nb);
    if (!codigo || !tabw || !ocupa) { if (codigo) deco_free(codigo); if (tabw) deco_free(tabw); if (ocupa) deco_free(ocupa); return nr; }
    dzero(codigo, nb); dzero(tabw, nb); dzero(ocupa, nb);
    marca_codigo(c, rg, nr, codigo, tabw);                           /* que es codigo (hace_codigo lo vuelve a hacer, con las zonas nuevas) */
    for (uint32_t i = 0; i < nr; i++) for (uint32_t k = 0; k < rg[i].len; k++) pon_bit(ocupa, rg[i].off + k);
    for (uint32_t o = 0; o < c->n; o++) if (bit(codigo, o)) { uint32_t fin_b = (o / 0x4000 + 1) * 0x4000u; if (fin_b > c->n) fin_b = c->n;
        int l = lr_largo(c->rom + o, fin_b - o); for (int x = 0; x < (l ? l : 1) && o + (uint32_t)x < c->n; x++) pon_bit(ocupa, o + (uint32_t)x); }
    for (uint32_t o = 0; o + 1 < c->n; o++) if (bit(tabw, o)) { pon_bit(ocupa, o); pon_bit(ocupa, o + 1); }
    for (uint32_t o = 0; o < c->n; o++) if (bit(c->ejec, o)) pon_bit(ocupa, o);
    for (uint32_t o = 0; o < 0x150 && o < c->n; o++) pon_bit(ocupa, o);   /* los vectores y la cabecera */
    uint32_t nuevas = 0;
    /* los tiles de una region van seguidos desde su principio, que no tiene por que caer en un multiplo de 16: se prueban las 16 fases */
    for (uint32_t fase = 0; fase < 16 && nr < maxr; fase++) {
        for (uint32_t o = fase; o + 16 <= c->n && nr < maxr; ) {
            int ocu = 0; for (int k = 0; k < 16; k++) if (bit(ocupa, o + (uint32_t)k)) { ocu = 1; break; }
            if (ocu || teja_parece(c->rom + o) != 1) { o += 16; continue; }
            /* una zona: desde un tile que lo parece; se para en algo ocupado, en otro banco, tras 3 que no lo parecen o 8 vacios */
            uint32_t ini = o, ult = o, si = 0, no = 0, malos = 0, vacios = 0;
            for (uint32_t q = o; q + 16 <= c->n && q / 0x4000 == ini / 0x4000 && (q + 15) / 0x4000 == ini / 0x4000; q += 16) {
                int ocq = 0; for (int k = 0; k < 16; k++) if (bit(ocupa, q + (uint32_t)k)) { ocq = 1; break; }
                if (ocq) break;
                int v = teja_parece(c->rom + q);
                if (v == 1) { si++; ult = q; malos = 0; vacios = 0; }
                else if (v == 0) { no++; if (++malos >= 3) break; }
                else if (++vacios >= 8) break;
            }
            uint32_t n = (ult - ini) / 16 + 1, si_z = 0, no_z = 0;
            for (uint32_t q = ini; q <= ult; q += 16) { int v = teja_parece(c->rom + q); if (v == 1) si_z++; else if (v == 0) no_z++; }
            (void)si; (void)no;
            if (n >= 8 && si_z * 4 >= (si_z + no_z) * 3) {
                struct region *r = &rg[nr++]; r->off = ini; r->len = n * 16; r->tipo = RG_GRAF; r->ntejas = n;
                nombre_off(r->archivo, sizeof r->archivo, "tiles/parece_", ini, ".png");
                for (uint32_t k = 0; k < r->len; k++) pon_bit(ocupa, ini + k);
                c->parece_zonas++; c->parece_tejas += n; nuevas++;
            }
            o = ult + 16;
        }
    }
    if (nuevas) for (uint32_t a = 1; a < nr; a++) { struct region t = rg[a]; uint32_t b = a; while (b > 0 && rg[b - 1].off > t.off) { rg[b] = rg[b - 1]; b--; } rg[b] = t; }
    deco_free(codigo); deco_free(tabw); deco_free(ocupa);
    return nr;
}
/* captura: la partida jugada; en el primer intento se juega y se guarda ahi, en los siguientes se reutiliza (deco_gb_suelta al acabar) */
int deco_gb_deshace(int sis, const uint8_t *rom, uint32_t n, const char *nombre, const char *ficha, const struct deco_es *es,
                    struct mfs *m, struct deco_res *r, char *err, uint32_t cap_err, int intento, void **captura)
{
    (void)sis;
    if (n < 0x8000 || n > GB_ROM_MAX || n % 0x4000) { derr(err, cap_err, "Esta ROM no es de Game Boy (o no tiene un tama\303\261o de cartucho).", "", ""); return DECO_E_ROM; }
    struct cap *c = (struct cap *)*captura;
    if (c) for (uint32_t i = 0; i < c->ntv; i++) c->tv[i].off = -1;          /* lo unico que cambia al buscar las regiones */
    else {
        c = (struct cap *)deco_alloc((uint32_t)sizeof *c);
        if (!c) return DECO_E_MEMORIA;
        dzero(c, sizeof *c);
        c->rom = rom; c->n = n;
        c->g = (struct gb *)deco_alloc((uint32_t)sizeof(struct gb));
        c->ejec = (uint8_t *)deco_alloc(n / 8 + 1); c->ini = (uint8_t *)deco_alloc(n / 8 + 1);
        c->tv = (struct tv *)deco_alloc(TV_MAX * (uint32_t)sizeof(struct tv)); c->tvh_cap = TV_MAX * 2; c->tvh = (uint32_t *)deco_alloc(c->tvh_cap * 4);
        c->fon_ult = (uint32_t *)deco_alloc(1024 * 4); c->ev = (struct ev *)deco_alloc(EV_MAX * (uint32_t)sizeof(struct ev));
        if (!c->g || !c->ejec || !c->ini || !c->tv || !c->tvh || !c->fon_ult || !c->ev) { libera_cap(c); deco_free(c); return DECO_E_MEMORIA; }
        dzero(c->g, sizeof(struct gb)); dzero(c->ejec, n / 8 + 1); dzero(c->ini, n / 8 + 1); dzero(c->tvh, c->tvh_cap * 4);
        for (int i = 0; i < 1024; i++) c->fon_ult[i] = 0xFFFFFFFFu;
        int x = juega(c, es);
        if (x) { if (x == DECO_E_ROM) derr(err, cap_err, "La Game Boy no arranca con esta ROM.", "", ""); libera_cap(c); deco_free(c); return x; }
        *captura = c;
    }
    if (es->fase) es->fase(es->ctx, DECO_F_GRAFICOS, 0);
    for (uint32_t i = 0; i < n; i++) if (bit(c->ejec, i)) r->ejecutado++;
    struct region *rg = (struct region *)deco_alloc(4096 * (uint32_t)sizeof *rg);
    if (!rg) return DECO_E_MEMORIA;
    uint32_t nr = intento >= 2 ? 0 : busca_regiones(c, rg, 4096);
    c->parece_zonas = c->parece_tejas = 0;
    if (intento < 2) nr = parecen_graficos(c, rg, nr, 4096);        /* SOMA_775_DECO_GRAFICOS */
    r->rom_tam = n; r->tiles_vistos = c->ntv; r->sprites = c->nspr; r->fondos = c->nfon; r->paletas = c->npal + c->ndmgp; r->ondas = c->nonda;
    int fallo = 0;
    /* tiles/: cada region, en grises; y los que no estan en la ROM */
    for (uint32_t i = 0; i < nr && !fallo; i++) {
        struct region *q = &rg[i];
        if (q->tipo == RG_GRAF) {
            uint32_t w, h; uint32_t *px = hoja_hace(TEJA_2BPP, rom + q->off, q->ntejas, GRIS, &w, &h);
            if (!px || mfs_png(m, q->archivo, px, w, h)) fallo = 1;
            if (px) deco_free(px);
            r->graficos++; r->tiles_rom += q->ntejas;
        } else if (q->tipo == RG_PAL) {
            struct tx t; dzero(&t, sizeof t);
            tx_pon(&t, "; una paleta de la Game Boy Color que est\303\241 en la ROM ($"); tx_hex(&t, q->off, 6); tx_pon(&t, "): cuatro colores, uno por l\303\255nea,\n");
            tx_pon(&t, "; en el formato de la consola: $BBBBBGGGGGRRRRR (5 bits por color, de 0 a 31). Al lado, como #RRGGBB.\n");
            for (int k = 0; k < 4; k++) { uint32_t v = rom[q->off + (uint32_t)k * 2] | rom[q->off + (uint32_t)k * 2 + 1] << 8; tx_c(&t, '$'); tx_hex(&t, v, 4); tx_pon(&t, "    ; #"); tx_hex(&t, rgb15(rom + q->off + k * 2) & 0xFFFFFF, 6); tx_c(&t, '\n'); }
            if (mfs_texto(m, q->archivo, &t)) fallo = 1;
        } else {
            struct tx t; dzero(&t, sizeof t);
            tx_pon(&t, "; una onda del canal 3 que est\303\241 en la ROM ($"); tx_hex(&t, q->off, 6); tx_pon(&t, "): 32 valores de 0 a F, uno detr\303\241s de otro.\n");
            for (int k = 0; k < 16; k++) { tx_hex(&t, rom[q->off + (uint32_t)k] >> 4, 1); tx_c(&t, ' '); tx_hex(&t, rom[q->off + (uint32_t)k] & 15, 1); tx_c(&t, k == 7 || k == 15 ? '\n' : ' '); }
            if (mfs_texto(m, q->archivo, &t)) fallo = 1;
        }
    }
    {   /* los que no estan en la ROM */
        uint32_t nf = 0; for (uint32_t i = 0; i < c->ntv; i++) if (c->tv[i].off < 0) nf++;
        r->tiles_fuera = nf;
        if (nf && !fallo) {
            uint8_t *d = (uint8_t *)deco_alloc(nf * 16);
            if (d) { uint32_t k = 0; for (uint32_t i = 0; i < c->ntv; i++) if (c->tv[i].off < 0) dmov(d + 16 * k++, c->tv[i].b, 16);
                     uint32_t w, h; uint32_t *px = hoja_hace(TEJA_2BPP, d, nf, GRIS, &w, &h);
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
            tx_pon(&vis, "vista \""); tx_pon(&vis, ruta); tx_pon(&vis, "\" 2bpp\n");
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
    /* paletas/: las muestras de todas; y las de la Game Boy de siempre, en texto */
    if (!fallo && (c->npal || c->ndmgp)) {
        uint32_t filas = c->npal ? c->npal : c->ndmgp * 3, w = 4 * 16, h = filas * 16;
        uint32_t *px = (uint32_t *)deco_alloc(w * h * 4);
        struct tx t; dzero(&t, sizeof t);
        tx_pon(&t, "; las paletas que se vieron al jugar");
        if (px) {
            for (uint32_t p = 0; p < filas; p++) for (int k = 0; k < 4; k++) {
                uint32_t col = c->npal ? rgb15(c->pal[p] + k * 2) : GRIS[c->dmgp[p / 3][p % 3] >> (k * 2) & 3];
                for (uint32_t y = 0; y < 16; y++) for (uint32_t x = 0; x < 16; x++) px[(p * 16 + y) * w + (uint32_t)k * 16 + x] = col;
            }
            if (mfs_png(m, "paletas/paletas.png", px, w, h)) fallo = 1;
            deco_free(px);
        }
        if (c->npal) {
            tx_pon(&t, " (Game Boy Color: cuatro colores $BBBBBGGGGGRRRRR por paleta)\n");
            for (uint32_t p = 0; p < c->npal; p++) { for (int k = 0; k < 4; k++) { tx_pon(&t, k ? " $" : "$"); tx_hex(&t, (uint32_t)c->pal[p][k * 2] | (uint32_t)c->pal[p][k * 2 + 1] << 8, 4); } tx_c(&t, '\n'); }
        } else {
            tx_pon(&t, " (Game Boy: BGP, OBP0 y OBP1; cada par de bits es el gris de un color: 0 blanco ... 3 negro)\n");
            for (uint32_t p = 0; p < c->ndmgp; p++) { tx_pon(&t, "BGP $"); tx_hex(&t, c->dmgp[p][0], 2); tx_pon(&t, "  OBP0 $"); tx_hex(&t, c->dmgp[p][1], 2); tx_pon(&t, "  OBP1 $"); tx_hex(&t, c->dmgp[p][2], 2); tx_c(&t, '\n'); }
        }
        if (!fallo && mfs_texto(m, "paletas/vistas.txt", &t)) fallo = 1;
        if (t.d) tx_libera(&t);
    }
    /* sonidos/: las ondas (las de la ROM ya tienen su texto); todas, tambien en WAV */
    for (uint32_t i = 0; i < c->nonda && !fallo; i++) {
        uint32_t pares = 22050; int16_t *s = (int16_t *)deco_alloc(pares * 4);
        if (!s) { fallo = 1; break; }
        for (uint32_t k = 0; k < pares; k++) { uint32_t pos = (k * 440u * 32u / 44100u) % 32u; uint8_t b = c->onda[i][pos / 2]; int v = pos & 1 ? b & 15 : b >> 4; int16_t a = (int16_t)((v - 8) * 2000); s[k * 2] = a; s[k * 2 + 1] = a; }
        struct tx rn; dzero(&rn, sizeof rn); tx_pon(&rn, "sonidos/onda_vista_"); dos(&rn, i + 1);
        char base[48]; dcp(base, rn.d ? rn.d : "", sizeof base); tx_libera(&rn);
        char rw[56]; dcp(rw, base, sizeof rw); { uint32_t k = dl(rw); dcp(rw + k, ".wav", sizeof rw - k); }
        if (hace_wav(m, rw, s, pares)) fallo = 1;
        deco_free(s);
    }
    /* musica/ */
    if (!fallo) { if (es->fase) es->fase(es->ctx, DECO_F_SONIDO, 0); r->musicas = musica(c, m); }
    /* el codigo y el mapa */
    struct tx mapa; dzero(&mapa, sizeof mapa);
    if (!fallo) {
        if (es->fase) es->fase(es->ctx, DECO_F_CODIGO, 0);
        tx_pon(&mapa, "# mapa.txt: lo que lee el Deconstructor de SOMA para volver a montar la ROM. No lo cambies.\n");
        tx_pon(&mapa, "formato: 1\nconsola: "); tx_pon(&mapa, sis == DECO_GBC ? "gbc" : "gb"); tx_pon(&mapa, "\nrom: "); tx_num(&mapa, n); tx_pon(&mapa, "\ncpu: lr35902\n");
        { uint8_t *cp = (uint8_t *)deco_alloc(n); int bien = 0;                   /* sumas: si las de la cabecera ya cuadraban, se rehacen al montar */
          if (cp) { dmov(cp, rom, n); deco_gb_sumas(cp, n); bien = n >= 0x150 && cp[0x14D] == rom[0x14D] && cp[0x14E] == rom[0x14E] && cp[0x14F] == rom[0x14F]; deco_free(cp); }
          tx_pon(&mapa, bien ? "sumas: si\n" : "sumas: no   (la ROM original no las tra\303\255a bien: se dejan como est\303\251n)\n"); }
        struct tx cod; dzero(&cod, sizeof cod);
        if (hace_codigo(c, rg, nr, m, intento, r, &cod)) fallo = 1;
        tx_pon(&mapa, "resumen:");
        uint32_t v[] = { r->codigo_archivos, r->instrucciones, r->datos, r->graficos, r->tiles_rom, r->tiles_vistos, r->tiles_fuera, r->sprites, r->fondos, r->paletas, r->musicas, r->ondas, r->ejecutado, n };
        for (uint32_t i = 0; i < sizeof v / sizeof v[0]; i++) { tx_c(&mapa, ' '); tx_num(&mapa, v[i]); }
        tx_pon(&mapa, "\n# codigo, en este orden\n");
        tx_pon(&mapa, cod.d ? cod.d : ""); tx_libera(&cod);
        tx_pon(&mapa, "# los trozos de la ROM que no son codigo ni datos: desde hasta tipo archivo\n");
        for (uint32_t i = 0; i < nr; i++) { tx_pon(&mapa, "trozo "); tx_hex(&mapa, rg[i].off, 6); tx_c(&mapa, ' '); tx_hex(&mapa, rg[i].off + rg[i].len, 6); tx_pon(&mapa, rg[i].tipo == RG_GRAF ? " graficos " : rg[i].tipo == RG_PAL ? " paleta " : " onda "); tx_pon(&mapa, rg[i].archivo); tx_c(&mapa, '\n'); }
        if (mfs_texto(m, "mapa.txt", &mapa)) fallo = 1;
    }
    if (mapa.d) tx_libera(&mapa);
    /* juego.txt */
    if (!fallo) {
        struct tx t; dzero(&t, sizeof t);
        tx_pon(&t, "# juego.txt: hecho por el Deconstructor de SOMA (formato 1)\n");
        tx_pon(&t, "titulo: "); tx_pon(&t, nombre); tx_c(&t, '\n');
        tx_pon(&t, "consola: "); tx_pon(&t, sis == DECO_GBC ? "Game Boy Color" : "Game Boy"); tx_c(&t, '\n');
        tx_pon(&t, "tama\303\261o: "); tx_num(&t, n); tx_pon(&t, " bytes\ncrc32: "); tx_hex(&t, deco_crc32(rom, n), 8); tx_pon(&t, "\nsha256: "); tx_sha(&t, rom, n); tx_c(&t, '\n');
        cab_gb(&t, rom, n);
        tx_pon(&t, "\n# c\303\263mo se hizo\njugado: "); tx_num(&t, CUADROS); tx_pon(&t, " cuadros (30 segundos) con pulsaciones de mando a ratos, y ");
        tx_num(&t, c->cuadros_expl); tx_pon(&t, " m\303\241s explorando por ramas ("); tx_num(&t, c->ramas); tx_pon(&t, " ramas; ver cobertura.txt)\n");   /* SOMA_774 */
        tx_pon(&t, "ejecutado: "); tx_num(&t, r->ejecutado); tx_pon(&t, " bytes de la ROM\ninstrucciones: "); tx_num(&t, r->instrucciones); tx_pon(&t, "\ndatos: "); tx_num(&t, r->datos); tx_pon(&t, " bytes\n");
        tx_pon(&t, "graficos: "); tx_num(&t, r->graficos); tx_pon(&t, " regiones, "); tx_num(&t, r->tiles_rom); tx_pon(&t, " tiles (de "); tx_num(&t, r->tiles_vistos); tx_pon(&t, " vistos; "); tx_num(&t, r->tiles_fuera); tx_pon(&t, " no est\303\241n tal cual en la ROM)\n");
        tx_pon(&t, "sprites: "); tx_num(&t, r->sprites); tx_pon(&t, "\nfondos: "); tx_num(&t, r->fondos); tx_pon(&t, "\npaletas: "); tx_num(&t, r->paletas); tx_pon(&t, "\nmusica: "); tx_num(&t, r->musicas); tx_pon(&t, " escenas\nondas: "); tx_num(&t, r->ondas); tx_c(&t, '\n');
        if (intento == 1) tx_pon(&t, "nota: los saltos van con n\303\272meros, sin etiquetas (con etiquetas no sal\303\255a la misma ROM)\n");
        if (intento >= 2) tx_pon(&t, "nota: todo el c\303\263digo va como datos (con instrucciones no sal\303\255a la misma ROM)\n");
        if (ficha && ficha[0]) { tx_pon(&t, "\n# la ficha de la Juegoteca\n"); tx_pon(&t, ficha); if (ficha[dl(ficha) - 1] != '\n') tx_c(&t, '\n'); }
        if (mfs_texto(m, "juego.txt", &t)) fallo = 1;
        struct tx l; dzero(&l, sizeof l); tx_pon(&l, LEEME); if (mfs_texto(m, "LEEME.txt", &l)) fallo = 1;
    }
    /* la vista previa: el primer fondo y los sprites */
    if (!fallo) {
        uint32_t W = 320, H = 180; uint32_t *px = (uint32_t *)deco_alloc(W * H * 4);
        if (px) {
            for (uint32_t i = 0; i < W * H; i++) px[i] = 0xFF101826u;
            if (c->nfon) { uint32_t mj = 0; for (uint32_t i = 1; i < c->nfon; i++) if (c->fon[i].nc > c->fon[mj].nc) mj = i;   /* el mas lleno */
                           escala(px, W, 4, 4, 172, 172, c->fon[mj].px, 256, 256); }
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
