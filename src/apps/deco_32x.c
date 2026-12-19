/* SOMA_790_DECO_32X: el 32X en el Deconstructor (ver deco.h). Un juego del 32X lleva en la misma ROM el programa de la 68000 (la Mega
 * Drive) y el de los dos SH-2, que lo ejecutan desde la ROM ($02000000) o, casi siempre, desde la SDRAM ($06000000), adonde se copia.
 *  1. Se juega 30 segundos con los botones a ratos y luego por ramas. La 68000 avisa de cada instruccion (md_core.c) y los SH-2
 *     tambien (sh2.c). De cada una se sabe de que byte de la ROM sale: por la ventana en que se ve (la 68000: $000000, $880000 y el
 *     banco de $900000; los SH-2: $02000000) o, si se ejecuta en la SDRAM o en la RAM de la 68000, buscando sus bytes en la ROM (como
 *     el Lynx: el trozo que coincide), empezando por lo que copia la BIOS ($3D4 de la cabecera).
 *  2. Cada byte ejecutado queda con su procesador y su direccion ("trozo": tantos bytes de la ROM que se ven en tal direccion).
 *  3. El codigo: un archivo por cada 64 KB de la ROM (codigo/rom_XX.asm), cada trozo con "cpu 68000" o "cpu sh2", rom y org; las
 *     etiquetas L03_06000200 (trozo 3). Se sigue desde lo ejecutado (y las ranuras de retardo del SH-2); lo que cargan los mov.l
 *     @(...,pc) del SH-2 queda como datos con su etiqueta. Las casillas de la Mega Drive que estan en la ROM, en PNG (4bpp).
 *  4. La suma de la cabecera (como la Mega Drive), fotos, lo que sono (WAV) y cobertura.txt. */
#include "deco.h"
#include "deco_int.h"
#include "s32x.h"

#define CUADROS   1800
#define CADA      6
#define EXPLORA_CUADROS 7200
#define TRAMO     240
#define RAMAS     12
#define QUIETOS   10
#define UNIDAD    0x10000u
#define NADA      0xFFFFFFFFu
#define FOTOS     4
#define SEG_MAX   4096
#define DT_MAX    250
#define TV_MAX    8192
#define MATCH_MAX (1u << 20)
#define HASH      (1u << 20)
#define SDRAM     0x40000u

struct seg { uint32_t off, len, ram; };                                /* ram: la direccion en su espacio (SDRAM o la RAM de la 68000) */
struct dt { uint32_t delta; uint8_t cpu; };                             /* la direccion menos el sitio en la ROM; 0 la 68000, 1 el SH-2 */
struct tv { uint8_t b[32]; uint32_t h; int32_t off; };
struct foto { uint32_t *px; int w, h; };
struct esp { const uint8_t *m; uint32_t tam; int32_t *mseg; uint32_t *fallo; };   /* un espacio de RAM donde se ejecuta lo copiado */
struct cap {
    struct s32x *s; const uint8_t *rom; uint32_t n; uint8_t *copia;
    char salud[1600];                                          /* SOMA_906_32X_JUEGOS: emulacion.txt (lo que vio el emulador al jugar) */
    uint8_t *ini_b, *ejec, *cl;                                         /* cl: el dt de cada instruccion (+1) */
    struct dt dt[DT_MAX]; uint32_t ndt;
    uint32_t *hcab, *hsig;
    struct esp e[2];                                                    /* 0 la SDRAM, 1 la RAM de la 68000 */
    struct seg *seg; uint32_t nseg;
    struct tv *tv; uint32_t ntv; uint32_t *tvh, tvh_cap;
    struct foto foto[FOTOS]; uint32_t nfotos;
    int16_t *wav; uint32_t nwav, capwav;
    uint32_t nejec, ejec_base, cuadros_expl, tramos, tramos_nuevos, ramas, n68, nsh, sin_trozo;
    uint32_t estaticos;
    uint8_t sinv[(SDRAM + 0x10000) / 8];
};
static int bit(const uint8_t *m, uint32_t i) { return m[i >> 3] >> (i & 7) & 1; }
static void pon_bit(uint8_t *m, uint32_t i) { m[i >> 3] |= (uint8_t)(1u << (i & 7)); }
static void quita_bit(uint8_t *m, uint32_t i) { m[i >> 3] &= (uint8_t)~(1u << (i & 7)); }
static uint32_t h4(const uint8_t *p) { return ((uint32_t)p[0] << 24 ^ (uint32_t)p[1] << 16 ^ (uint32_t)p[2] << 8 ^ p[3]) * 2654435761u >> 12; }
static int trivial(const uint8_t *b, uint32_t n) { for (uint32_t i = 1; i < n; i++) if (b[i] != b[0]) return 0; return 1; }
static uint32_t be32(const uint8_t *p) { return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3]; }

/* ---------------------------------------------------------------- de donde sale cada instruccion */
static int seg_vale(const struct cap *c, const struct esp *e, int32_t s, uint32_t a)
{
    if (s < 0) return 0;
    const struct seg *g = &c->seg[s];
    uint32_t d = a - g->ram;
    return d < g->len && e->m[a] == c->rom[g->off + d];
}
static int32_t busca_trozo(struct cap *c, struct esp *e, uint32_t a)
{
    const uint8_t *r = e->m;
    uint32_t lim = e->tam - a; if (lim > 16) lim = 16;
    if (lim < 4 || trivial(r + a, lim) || e->fallo[a] == 1) return -1;
    uint32_t mejor = NADA, vistos = 0;
    for (uint32_t p = c->hcab[h4(r + a)]; p && vistos < 4096; p = c->hsig[p - 1], vistos++) {
        uint32_t o = p - 1;
        if (o + lim > c->n) continue;
        uint32_t k = 0; while (k < lim && c->rom[o + k] == r[a + k]) k++;
        if (k < lim) continue;
        int conocido = 0;                                               /* mejor el que sigue a un trozo que ya se conoce */
        for (uint32_t i = 0; i < c->nseg && !conocido; i++) if (c->seg[i].ram - c->seg[i].off == a - o) conocido = 1;
        if (mejor == NADA || conocido) mejor = o;
        if (conocido) break;
    }
    if (mejor == NADA) { e->fallo[a] = 1; return -1; }
    uint32_t lo = mejor, ra = a, hi = mejor, rb = a;
    while (lo > 0 && ra > 0 && c->rom[lo - 1] == r[ra - 1]) { lo--; ra--; }
    while (hi < c->n && rb < e->tam && c->rom[hi] == r[rb]) { hi++; rb++; }
    for (uint32_t i = 0; i < c->nseg; i++) {
        struct seg *g = &c->seg[i];
        if (g->ram - g->off == ra - lo && g->off <= lo && g->off + g->len >= hi) { for (uint32_t x = ra; x < rb; x++) e->mseg[x] = (int32_t)i; return (int32_t)i; }
    }
    if (c->nseg >= SEG_MAX) return -1;
    struct seg *g = &c->seg[c->nseg]; g->off = lo; g->len = hi - lo; g->ram = ra;
    for (uint32_t x = ra; x < rb; x++) e->mseg[x] = (int32_t)c->nseg;
    return (int32_t)c->nseg++;
}
static uint32_t off_ram(struct cap *c, int k, uint32_t a)
{
    struct esp *e = &c->e[k];
    if (a >= e->tam) return NADA;
    int32_t s = e->mseg[a];
    if (!seg_vale(c, e, s, a)) s = busca_trozo(c, e, a);
    if (s < 0) { uint32_t b = (k ? SDRAM : 0) + a; if (!bit(c->sinv, b)) { pon_bit(c->sinv, b); c->sin_trozo++; } return NADA; }
    return c->seg[s].off + (a - c->seg[s].ram);
}
static void reclama(struct cap *c, uint32_t off, int cpu, uint32_t dir)
{
    if (off >= c->n || (off & 1) || c->cl[off]) return;
    uint32_t delta = dir - off, i = 0;
    while (i < c->ndt && !(c->dt[i].delta == delta && c->dt[i].cpu == cpu)) i++;
    if (i == c->ndt) { if (c->ndt >= DT_MAX) return; c->dt[i].delta = delta; c->dt[i].cpu = (uint8_t)cpu; c->ndt++; }
    c->cl[off] = (uint8_t)(i + 1); pon_bit(c->ini_b, off); c->nejec++;
    if (cpu) c->nsh++; else c->n68++;
    int l = 2;
    if (!cpu) { char t[160]; uint32_t de; l = m68_dis(c->rom + off, c->n - off, dir & 0xFFFFFF, t, sizeof t, 0, 0, &de); if (l < 2) l = 2; }
    for (int k = 0; k < l && off + (uint32_t)k < c->n; k++) pon_bit(c->ejec, off + (uint32_t)k);
}
static void traza68(void *ctx, uint32_t pc)
{
    struct cap *c = (struct cap *)ctx; struct s32x *s = c->s;
    pc &= 0xFFFFFF;
    uint32_t off;
    if (pc < 0x400000) { if (pc < 0x100 && (s->adaptador & 1) && !(s->dreq & 1)) return; off = pc; }
    else if (pc >= 0x880000 && pc < 0x900000) off = pc - 0x880000;
    else if (pc >= 0x900000 && pc < 0xA00000) off = ((uint32_t)(s->banco & 3) << 20) + (pc - 0x900000);
    else if (pc >= 0xFF0000) { off = off_ram(c, 1, pc & 0xFFFF); if (off == NADA) return; }
    else return;
    reclama(c, off, 0, pc);
}
static void trazash(void *ctx, uint32_t pc)
{
    struct cap *c = (struct cap *)ctx;
    uint32_t z = pc >> 24 & 0x1F, off;
    if (z == 0x02) off = pc & 0x3FFFFF;
    else if (z == 0x06) { off = off_ram(c, 0, pc & (SDRAM - 1)); if (off == NADA) return; }
    else return;
    if (off >= c->n) return;
    reclama(c, off, 1, pc);
    if (off + 4 <= c->n && sh2_retardo(c->rom + off)) reclama(c, off + 2, 1, pc + 2);   /* la ranura de retardo no pasa por sh2_paso */
}

/* ---------------------------------------------------------------- jugar */
static int32_t tv_pon(struct cap *c, const uint8_t *b)
{
    uint32_t h = fnv(b, 32), i = h & (c->tvh_cap - 1);
    while (c->tvh[i]) { struct tv *t = &c->tv[c->tvh[i] - 1]; if (t->h == h) { int ig = 1; for (int k = 0; k < 32; k++) if (t->b[k] != b[k]) { ig = 0; break; } if (ig) return (int32_t)(c->tvh[i] - 1); } i = (i + 1) & (c->tvh_cap - 1); }
    if (c->ntv >= TV_MAX) return -1;
    struct tv *t = &c->tv[c->ntv]; dmov(t->b, b, 32); t->h = h; t->off = -1;
    c->tvh[i] = ++c->ntv;
    return (int32_t)(c->ntv - 1);
}
static void mira_video(struct cap *c) { const uint8_t *v = c->s->md.vdp.vram; for (uint32_t t = 0; t < 2048; t++) if (!trivial(v + t * 32, 32)) tv_pon(c, v + t * 32); }
static uint16_t mando(uint32_t f)
{
    if (f < 120) return 0;
    uint32_t k = f - 120; uint16_t b = 0;
    if ((k < 600 && k % 120 < 6) || k % 400 < 6) b |= MD_START;
    if (k > 200 && k % 37 < 4) b |= MD_A;
    if (k > 300 && k % 89 < 3) b |= MD_C;
    if (k > 240) { uint32_t m = (k / 30) % 8; b |= (uint16_t)(m < 4 ? MD_DCHA : m == 4 ? MD_ARRIBA : m == 5 ? MD_IZQ : m == 6 ? MD_ABAJO : 0); }
    return b;
}
static void foto(struct cap *c)
{
    if (c->nfotos >= FOTOS) return;
    int w = md_ancho(&c->s->md), h = md_alto(&c->s->md);
    if (w <= 0 || h <= 0 || w > VDP_ANCHO || h > VDP_ALTO) return;
    uint32_t *px = (uint32_t *)deco_alloc((uint32_t)(w * h) * 4); if (!px) return;
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) px[y * w + x] = 0xFF000000u | c->s->md.pantalla[y * VDP_ANCHO + x];
    c->foto[c->nfotos].px = px; c->foto[c->nfotos].w = w; c->foto[c->nfotos].h = h; c->nfotos++;
}
static uint32_t azar(uint32_t *s) { uint32_t x = *s; x ^= x << 13; x ^= x >> 17; x ^= x << 5; return *s = x ? x : 0x2545F491u; }
static const uint16_t COMBOS[] = { 0, MD_A, MD_B, MD_C, MD_START, MD_ARRIBA, MD_ABAJO, MD_IZQ, MD_DCHA, MD_DCHA | MD_A, MD_IZQ | MD_B, MD_ARRIBA | MD_C, MD_A | MD_B, MD_START, MD_A, MD_DCHA };
static void sonido(struct cap *c)
{
    int16_t tmp[4096];
    for (;;) {
        int k = s32x_saca(c->s, tmp, 2048); if (k <= 0) break;
        if (c->nwav + (uint32_t)k > c->capwav) {
            uint32_t nc = c->capwav ? c->capwav * 2 : 44100 * 4; while (nc < c->nwav + (uint32_t)k) nc *= 2;
            int16_t *w = (int16_t *)deco_alloc(nc * 4); if (!w) return;
            if (c->wav) { dmov(w, c->wav, c->nwav * 4); deco_free(c->wav); }
            c->wav = w; c->capwav = nc;
        }
        dmov(c->wav + c->nwav * 2, tmp, (uint32_t)k * 4); c->nwav += (uint32_t)k;
    }
}
static int explora(struct cap *c, const struct deco_es *es)
{
    struct s32x *s = c->s;
    uint32_t tam = s32x_estado_tam();
    uint8_t *est[RAMAS]; uint32_t pts[RAMAS], usos[RAMAS]; int k_n = 0;
    est[0] = (uint8_t *)deco_alloc(tam); uint8_t *hall = (uint8_t *)deco_alloc(tam);
    if (!est[0] || !hall) { if (est[0]) deco_free(est[0]); if (hall) deco_free(hall); return 0; }
    if (!s32x_estado_guarda(s, est[0], tam)) { deco_free(est[0]); deco_free(hall); return 0; }
    pts[0] = 1; usos[0] = 0; k_n = 1;
    int ult = 0;
    uint32_t sem = 0x9E3779B9u ^ c->n ^ (uint32_t)c->rom[0x18E] << 8 ^ c->rom[0x18F], quietos = 0;
    int16_t tmp[2048];
    while (c->cuadros_expl + TRAMO <= EXPLORA_CUADROS && quietos < QUIETOS) {
        if (es->cancela && es->cancela(es->ctx)) { for (int i = 0; i < k_n; i++) deco_free(est[i]); deco_free(hall); return DECO_E_CANCELA; }
        if (es->fase) es->fase(es->ctx, DECO_F_JUEGA, (int)((CUADROS + c->cuadros_expl) * 100 / (CUADROS + EXPLORA_CUADROS)));
        int k = 0;
        for (int i = 1; i < k_n; i++) if ((uint64_t)pts[i] * (usos[k] + 1) > (uint64_t)pts[k] * (usos[i] + 1)) k = i;
        if (c->tramos & 1) k = ult;
        if (s32x_estado_carga(s, est[k], tam)) break;
        usos[k]++;
        uint32_t antes = c->nejec, visto = c->nejec, dura = 0; uint16_t bot = 0; int hay = 0;
        for (uint32_t f = 0; f < TRAMO; f++) {
            if (!dura) { uint32_t r = azar(&sem); dura = 4 + r % 28; bot = COMBOS[(r >> 8) % (sizeof COMBOS / sizeof COMBOS[0])]; }
            dura--;
            s->md.pad[0].botones = bot; s32x_cuadro(s);
            while (s32x_saca(s, tmp, 1024) > 0) { }
            if ((c->cuadros_expl + f) % 12 == 0) mira_video(c);
            if (c->nejec != visto) { visto = c->nejec; hay = s32x_estado_guarda(s, hall, tam) != 0; }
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
    struct s32x *s = c->s;
    c->copia = (uint8_t *)deco_alloc(MD_ROM_MAX);
    if (!c->copia) return DECO_E_MEMORIA;
    dzero(c->copia, MD_ROM_MAX); dmov(c->copia, c->rom, c->n);
    if (s32x_carga(s, c->copia, c->n, -1)) return DECO_E_ROM;
    for (uint32_t i = 0; i < c->n; i++) if (c->copia[i] != c->rom[i]) return DECO_E_FORMATO;
    s32x_pon_salida(s, 44100);
    /* lo que copia la BIOS a la SDRAM: el primer trozo que se conoce */
    if (c->n >= 0x400) {
        uint32_t ori = be32(c->rom + 0x3D4) & 0x3FFFFF, dst = be32(c->rom + 0x3D8) & (SDRAM - 1), lon = be32(c->rom + 0x3DC);
        if (lon && ori < c->n && dst < SDRAM) {
            if (lon > c->n - ori) lon = c->n - ori;
            if (lon > SDRAM - dst) lon = SDRAM - dst;
            c->seg[0].off = ori; c->seg[0].len = lon; c->seg[0].ram = dst; c->nseg = 1;
            for (uint32_t x = dst; x < dst + lon; x++) c->e[0].mseg[x] = 0;
        }
    }
    s->md.deco_traza = traza68; s->md.deco_ctx = c;
    for (int k = 0; k < 2; k++) { s->sh[k].deco_traza = trazash; s->sh[k].deco_ctx = c; }
    for (uint32_t f = 0; f < CUADROS; f++) {
        if (es->cancela && es->cancela(es->ctx)) return DECO_E_CANCELA;
        if (es->fase && f % 60 == 0) es->fase(es->ctx, DECO_F_JUEGA, (int)(f * 100 / (CUADROS + EXPLORA_CUADROS)));
        s->md.pad[0].botones = mando(f); s32x_cuadro(s);
        if (f == 300 || f == 700 || f == 1200 || f == 1790) foto(c);
        if (f % CADA == 0) mira_video(c);
        sonido(c);
    }
    (void)s32x_salud_txt(s, c->salud, sizeof c->salud);                  /* SOMA_906_32X_JUEGOS: antes de explorar por ramas */
    c->ejec_base = c->nejec;
    int x = explora(c, es);
    s->md.deco_traza = 0;
    for (int k = 0; k < 2; k++) s->sh[k].deco_traza = 0;
    return x;
}

/* ---------------------------------------------------------------- los trozos: cada instruccion con su procesador y su direccion */
struct trozo { uint32_t off, len; uint8_t dt; };
static uint32_t pon_trozos(const struct cap *c, struct trozo *t, uint32_t max)
{
    uint32_t nt = 0;
    for (uint32_t o = 0; o < c->n; o += 2) {
        if (!c->cl[o]) continue;
        uint8_t d = (uint8_t)(c->cl[o] - 1);
        if (nt && t[nt - 1].dt == d) continue;
        if (nt) t[nt - 1].len = o - t[nt - 1].off;
        if (nt >= max) break;
        t[nt].off = o; t[nt].dt = d; t[nt].len = 0; nt++;
    }
    if (nt) { uint32_t fin = c->n; t[nt - 1].len = fin - t[nt - 1].off; }
    /* el ultimo de cada uno no se alarga mas que hasta 4 KB despues de su ultima instruccion */
    for (uint32_t i = 0; i < nt; i++) {
        uint32_t ult = t[i].off;
        for (uint32_t o = t[i].off; o < t[i].off + t[i].len; o += 2) if (c->cl[o]) ult = o;
        uint32_t lim = ult + 0x1000; if (t[i].off + t[i].len > lim) t[i].len = lim - t[i].off;
    }
    return nt;
}
static int32_t trozo_de(const struct trozo *t, uint32_t nt, uint32_t o)
{
    uint32_t a = 0, b = nt;
    while (a < b) { uint32_t m = (a + b) / 2; if (t[m].off + t[m].len <= o) a = m + 1; else b = m; }
    return a < nt && t[a].off <= o ? (int32_t)a : -1;
}
static uint32_t dir_de(const struct cap *c, const struct trozo *t, uint32_t o) { uint32_t d = o + c->dt[t->dt].delta; return c->dt[t->dt].cpu ? d : d & 0xFFFFFF; }
static uint32_t en_trozo(const struct cap *c, const struct trozo *t, uint32_t a)
{
    uint32_t o = a - c->dt[t->dt].delta;
    if (!c->dt[t->dt].cpu) o &= 0xFFFFFF;
    return o >= t->off && o < t->off + t->len ? o : NADA;
}

/* ---------------------------------------------------------------- seguir el codigo */
static int instr_ok(const struct cap *c, const struct trozo *t, uint32_t o, uint32_t fin, uint32_t *de, int *fl)
{
    if ((o & 1) || o >= fin) return 0;
    uint32_t pc = dir_de(c, t, o); char x[160]; uint8_t b[24]; const char *e = 0;
    *de = NADA; *fl = DECO_FL_SIGUE;
    if (c->dt[t->dt].cpu) {
        int l = sh2_dis(c->rom + o, fin - o, pc, x, sizeof x, 0, 0, de, fl);
        if (!l) return 0;
        int k = sh2_ensambla(x, pc, 0, 0, b, &e);
        if (k != 2 || b[0] != c->rom[o] || b[1] != c->rom[o + 1]) return 0;
        return 2;
    }
    uint32_t d; int l = m68_dis(c->rom + o, fin - o, pc, x, sizeof x, 0, 0, &d);
    if (!l) return 0;
    int k = m68_ensambla(x, pc, 0, 0, b, &e);
    if (k != l || e) return 0;
    for (int i = 0; i < l; i++) if (b[i] != c->rom[o + (uint32_t)i]) return 0;
    *de = d;
    if ((x[0] == 'r' && x[1] == 't') || (x[0] == 'j' && x[1] == 'm' && x[2] == 'p') || (x[0] == 'b' && x[1] == 'r' && x[2] == 'a') || (x[0] == 's' && x[1] == 't' && x[2] == 'o' && x[3] == 'p') || (x[0] == 'i' && x[1] == 'l')) *fl = DECO_FL_FIN;
    else if (d != NADA && (x[0] == 'b' || (x[0] == 'd' && x[1] == 'b') || (x[0] == 'j' && x[1] == 's'))) *fl = DECO_FL_SI;
    if (*fl == DECO_FL_FIN && d != NADA) *fl = DECO_FL_SALTO;
    return l;
}
/* lo que carga un mov.l/mov.w/mova @(...,pc) del SH-2: la direccion (y 2 o 4 bytes) */
static uint32_t carga_pc(const uint8_t *b, uint32_t pc, uint32_t *largo)
{
    uint16_t op = (uint16_t)(b[0] << 8 | b[1]);
    if ((op >> 12) == 0x9) { *largo = 2; return pc + 4 + (uint32_t)(op & 0xFF) * 2; }
    if ((op >> 12) == 0xD || (op >> 8) == 0xC7) { *largo = (op >> 12) == 0xD ? 4 : 0; return (pc & ~3u) + 4 + (uint32_t)(op & 0xFF) * 4; }
    return NADA;
}
struct mc { struct cap *c; const struct trozo *t; uint32_t nt; uint8_t *codigo, *dentro, *etiq, *pool, *en_rg, *mirado; uint32_t *pila, np, cap, pasos; };
static void empuja(struct mc *q, uint32_t o) { if (q->np < q->cap && o < q->c->n && !bit(q->mirado, o)) q->pila[q->np++] = o; }
static void traza_cod(struct mc *q, uint32_t o)
{
    struct cap *c = q->c;
    int32_t ti = trozo_de(q->t, q->nt, o); if (ti < 0) return;
    const struct trozo *t = &q->t[ti]; uint32_t fin = t->off + t->len, arch = (o / UNIDAD + 1) * UNIDAD; if (fin > arch) fin = arch;
    int sh = c->dt[t->dt].cpu, ranura = 0;
    for (int k = 0; k < 4096 && q->pasos < 4000000; k++, q->pasos++) {
        if (o >= fin || bit(q->dentro, o) || bit(q->en_rg, o) || bit(q->pool, o) || (k && bit(q->mirado, o) && !ranura)) break;
        uint32_t de; int fl;
        int l = instr_ok(c, t, o, fin, &de, &fl);
        if (!l) break;
        int choca = 0; for (int x = 0; x < l; x++) if (bit(q->en_rg, o + (uint32_t)x) || bit(q->pool, o + (uint32_t)x) || (x && bit(q->codigo, o + (uint32_t)x))) choca = 1;
        if (choca) break;
        if (!bit(c->ini_b, o) && (c->rom[o] == 0 && c->rom[o + 1] == 0) && !sh) break;   /* ori.b #0: casi siempre son datos */
        if (!bit(q->codigo, o) && !bit(c->ini_b, o)) c->estaticos++;
        pon_bit(q->codigo, o); pon_bit(q->mirado, o);
        for (int x = 1; x < l; x++) pon_bit(q->dentro, o + (uint32_t)x);
        if (fl == DECO_FL_SALTO || fl == DECO_FL_SI || fl == DECO_FL_LLAMA) { uint32_t d = de != NADA ? en_trozo(c, t, de) : NADA; if (d != NADA && !(d & 1)) { pon_bit(q->etiq, d); empuja(q, d); } }
        if (sh) {
            uint32_t lg; uint32_t a = carga_pc(c->rom + o, dir_de(c, t, o), &lg);
            if (a != NADA) { uint32_t d = en_trozo(c, t, a); if (d != NADA) { pon_bit(q->etiq, d); pon_bit(q->pool, d); for (uint32_t x = 0; x < lg; x++) if (d + x < c->n) { pon_bit(q->en_rg, d + x); }
                /* una direccion de 32 bits que lleva a este trozo (casi siempre, una rutina que se llama con jsr @rn): se sigue */
                if (lg == 4 && d + 4 <= c->n) { uint32_t v = be32(c->rom + d), dd = en_trozo(c, t, v); if (dd != NADA && !(dd & 1)) { pon_bit(q->etiq, dd); empuja(q, dd); } } } }
        }
        if (ranura) break;                                              /* la ranura de un salto: aqui se acaba */
        if (sh && sh2_retardo(c->rom + o)) { if (fl == DECO_FL_SALTO || fl == DECO_FL_FIN) ranura = 1; o += 2; continue; }
        if (fl == DECO_FL_SALTO || fl == DECO_FL_FIN) break;
        o += (uint32_t)l;
    }
}
struct region { uint32_t off, len; char archivo[40]; uint32_t ntejas; };
static void marca_codigo(struct cap *c, const struct trozo *t, uint32_t nt, const struct region *rg, uint32_t nr, uint8_t *codigo, uint8_t *etiq, uint8_t *pool)
{
    uint32_t nb = c->n / 8 + 1;
    struct mc q; dzero(&q, sizeof q); q.c = c; q.t = t; q.nt = nt; q.codigo = codigo; q.dentro = codigo + nb; q.etiq = etiq; q.pool = pool; q.cap = 65536;
    q.en_rg = (uint8_t *)deco_alloc(nb); q.mirado = (uint8_t *)deco_alloc(nb); q.pila = (uint32_t *)deco_alloc(q.cap * 4);
    c->estaticos = 0;
    if (q.en_rg && q.mirado && q.pila) {
        dzero(q.en_rg, nb); dzero(q.mirado, nb);
        for (uint32_t i = 0; i < nr; i++) for (uint32_t k = 0; k < rg[i].len; k++) pon_bit(q.en_rg, rg[i].off + k);
        for (uint32_t o = 0; o < 0x200 && o < c->n; o++) pon_bit(q.en_rg, o);              /* los vectores y la cabecera de Sega */
        for (uint32_t o = 0x3C0; o < 0x400 && o < c->n; o++) pon_bit(q.en_rg, o);          /* la del 32X */
        for (uint32_t o = 0; o < c->n; o += 2) if (bit(c->ini_b, o) && !bit(q.en_rg, o) && !bit(q.mirado, o) && trozo_de(t, nt, o) >= 0) {
            traza_cod(&q, o); while (q.np) { uint32_t x = q.pila[--q.np]; if (!bit(q.mirado, x)) traza_cod(&q, x); } }
    }
    if (q.pila) deco_free(q.pila);
    if (q.en_rg) deco_free(q.en_rg);
    if (q.mirado) deco_free(q.mirado);
}

/* ---------------------------------------------------------------- las casillas en la ROM */
struct match { uint32_t off, tv; };
static void ordena(struct match *m, uint32_t n)
{
    for (uint32_t i = n / 2; i-- > 0; ) { uint32_t r = i; for (;;) { uint32_t h = 2 * r + 1; if (h >= n) break; if (h + 1 < n && m[h + 1].off > m[h].off) h++; if (m[r].off >= m[h].off) break; struct match t = m[r]; m[r] = m[h]; m[h] = t; r = h; } }
    for (uint32_t k = n; k-- > 1; ) { struct match t = m[0]; m[0] = m[k]; m[k] = t; uint32_t r = 0; for (;;) { uint32_t h = 2 * r + 1; if (h >= k) break; if (h + 1 < k && m[h + 1].off > m[h].off) h++; if (m[r].off >= m[h].off) break; struct match q = m[r]; m[r] = m[h]; m[h] = q; r = h; } }
}
static int ejecutado(const struct cap *c, uint32_t off, uint32_t len) { for (uint32_t i = 0; i < len; i++) if (off + i < c->n && bit(c->ejec, off + i)) return 1; return 0; }
static uint32_t busca_regiones(struct cap *c, struct region *rg, uint32_t maxr)
{
    uint32_t nr = 0, nm = 0;
    if (!c->ntv) return 0;
    struct match *m = (struct match *)deco_alloc(MATCH_MAX * (uint32_t)sizeof *m);
    uint32_t cap = 1; while (cap < c->ntv * 2 + 2) cap <<= 1;
    uint32_t *tab = (uint32_t *)deco_alloc(cap * 4);
    if (!m || !tab) { if (m) deco_free(m); if (tab) deco_free(tab); return 0; }
    for (uint32_t i = 0; i < cap; i++) tab[i] = 0;
    for (uint32_t i = 0; i < c->ntv; i++) { uint32_t h = c->tv[i].h & (cap - 1); while (tab[h]) h = (h + 1) & (cap - 1); tab[h] = i + 1; }
    for (uint32_t o = 0x400; o + 32 <= c->n && nm < MATCH_MAX; o += 2) {
        uint32_t h = fnv(c->rom + o, 32), j = h & (cap - 1);
        while (tab[j]) { const struct tv *t = &c->tv[tab[j] - 1]; if (t->h == h) { int ig = 1; for (int k = 0; k < 32; k++) if (t->b[k] != c->rom[o + (uint32_t)k]) { ig = 0; break; } if (ig) { m[nm].off = o; m[nm].tv = tab[j] - 1; nm++; break; } } j = (j + 1) & (cap - 1); }
    }
    ordena(m, nm);
    for (uint32_t i = 0; i < nm && nr < maxr; ) {
        uint32_t ini = m[i].off, fin = ini + 32, j = i + 1, cuantos = 1;
        if (ejecutado(c, ini, 32)) { i++; continue; }
        while (j < nm) {
            uint32_t o = m[j].off;
            if (o < fin) { j++; continue; }
            if ((o - ini) % 32 || o - fin > 8 * 32 || (o + 31) / UNIDAD != ini / UNIDAD || ejecutado(c, fin, o + 32 - fin)) break;
            fin = o + 32; cuantos++; j++;
        }
        if (cuantos >= 2 && (fin - 1) / UNIDAD == ini / UNIDAD) {
            struct region *r = &rg[nr++]; r->off = ini; r->len = fin - ini; r->ntejas = r->len / 32;
            struct tx t; dzero(&t, sizeof t); tx_pon(&t, "tiles/rom_"); tx_hex(&t, ini, 6); tx_pon(&t, ".png"); dcp(r->archivo, t.d ? t.d : "", sizeof r->archivo); tx_libera(&t);
            for (uint32_t k = i; k < j; k++) if (c->tv[m[k].tv].off < 0) c->tv[m[k].tv].off = (int32_t)m[k].off;
        }
        i = j;
    }
    deco_free(m); deco_free(tab);
    return nr;
}

/* ---------------------------------------------------------------- el codigo */
struct gen { struct cap *c; const struct trozo *t; uint32_t ti; const uint8_t *etiq; int intento; char nom[24]; };
static void nombre_etiq(char *o, uint32_t ti, uint32_t a, int sh)
{
    struct tx t; dzero(&t, sizeof t);
    tx_c(&t, 'L'); tx_hex(&t, ti, ti > 0xFF ? 3 : 2); tx_c(&t, '_'); tx_hex(&t, a, sh ? 8 : 6);
    dcp(o, t.d ? t.d : "L", 24); tx_libera(&t);
}
static const char *etiqueta(void *ctx, uint32_t d)
{
    struct gen *gn = (struct gen *)ctx;
    if (gn->intento || !gn->t) return 0;
    int sh = gn->c->dt[gn->t->dt].cpu;
    uint32_t o = en_trozo(gn->c, gn->t, sh ? d : d & 0xFFFFFF);
    if (o == NADA || !bit(gn->etiq, o)) return 0;
    nombre_etiq(gn->nom, gn->ti, sh ? d : d & 0xFFFFFF, sh);
    return gn->nom;
}
enum { COB_CODIGO, COB_GRAF, COB_DATOS, COB_N };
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
    uint32_t tot[COB_N] = { 0 }, ej = 0, n = c->n;
    for (uint32_t u = 0; u < nu; u++) for (int k = 0; k < COB_N; k++) tot[k] += cob[u * COB_N + k];
    for (uint32_t i = 0; i < n; i++) if (bit(c->ejec, i)) ej++;
    tx_pon(&x, "# cobertura.txt: cu\303\241nto de la ROM ha entendido el Deconstructor de SOMA\n\n");
    tx_pon(&x, "c\303\263mo se jug\303\263:\n  30 segundos con los botones a ratos (1.800 cuadros)\n");
    tx_pon(&x, "  y despu\303\251s, explorando por ramas: "); tx_num(&x, c->cuadros_expl); tx_pon(&x, " cuadros en "); tx_num(&x, c->tramos);
    tx_pon(&x, " tramos de 4 s; "); tx_num(&x, c->tramos_nuevos); tx_pon(&x, " dieron c\303\263digo nuevo y de ellos salieron "); tx_num(&x, c->ramas);
    tx_pon(&x, " ramas (partidas guardadas)\n");
    tx_pon(&x, "  instrucciones ejecutadas: "); tx_num(&x, c->nejec); tx_pon(&x, " ("); tx_num(&x, c->n68); tx_pon(&x, " de la 68000 y "); tx_num(&x, c->nsh);
    tx_pon(&x, " de los SH-2; "); tx_num(&x, c->ejec_base); tx_pon(&x, " en los 30 segundos)\n");
    tx_pon(&x, "  direcciones ejecutadas en la SDRAM o en la RAM con algo que no est\303\241 tal cual en la ROM: "); tx_num(&x, c->sin_trozo); tx_pon(&x, "\n\n");
    tx_pon(&x, "lo que se sigui\303\263 sin ejecutarlo:\n  instrucciones encontradas siguiendo el c\303\263digo: "); tx_num(&x, c->estaticos); tx_pon(&x, "\n\n");
    tx_pon(&x, "en toda la ROM ("); tx_num(&x, n); tx_pon(&x, " bytes):\n");
    static const char *const NOM[COB_N] = { "c\303\263digo (instrucciones)", "gr\303\241ficos (PNG editables)", "datos sin saber qu\303\251 son" };
    for (int k = 0; k < COB_N; k++) { tx_pon(&x, "  "); pct(&x, tot[k], n); tx_c(&x, ' '); tx_pon(&x, NOM[k]); tx_pon(&x, " ("); tx_num(&x, tot[k]); tx_pon(&x, " bytes)\n"); }
    tx_pon(&x, "  "); pct(&x, ej, n); tx_pon(&x, " se ejecut\303\263 al jugar\n\n");
    tx_pon(&x, "los trozos (d\303\263nde empiezan en la ROM, cu\303\241ntos bytes, qu\303\251 procesador y en qu\303\251 direcci\303\263n los ve):\n");
    for (uint32_t i = 0; i < nt; i++) {
        int sh = c->dt[t[i].dt].cpu;
        tx_pon(&x, "  L"); tx_hex(&x, i, i > 0xFF ? 3 : 2); tx_pon(&x, ": $"); tx_hex(&x, t[i].off, 6); tx_c(&x, ' '); tx_num(&x, t[i].len); tx_pon(&x, sh ? " bytes, SH-2 en $" : " bytes, 68000 en $");
        tx_hex(&x, dir_de(c, &t[i], t[i].off), sh ? 8 : 6);
        uint32_t e = 0; for (uint32_t k = 0; k < t[i].len; k++) if (bit(c->ejec, t[i].off + k)) e++;
        tx_pon(&x, ", ejecutado"); pct(&x, e, t[i].len); tx_c(&x, '\n');
    }
    return mfs_texto(m, "cobertura.txt", &x) ? -1 : 0;
}
static int hace_codigo(struct cap *c, const struct trozo *t, uint32_t nt, const struct region *rg, uint32_t nr, struct mfs *m, int intento, struct deco_res *r, struct tx *mapa)
{
    uint32_t nb = c->n / 8 + 1, nu = (c->n + UNIDAD - 1) / UNIDAD;
    uint8_t *codigo = (uint8_t *)deco_alloc(nb * 2), *etiq = (uint8_t *)deco_alloc(nb), *pool = (uint8_t *)deco_alloc(nb);
    uint32_t *cob = (uint32_t *)deco_alloc(nu * COB_N * 4);
    if (!codigo || !etiq || !pool || !cob) { if (codigo) deco_free(codigo); if (etiq) deco_free(etiq); if (pool) deco_free(pool); if (cob) deco_free(cob); return DECO_E_MEMORIA; }
    dzero(codigo, nb * 2); dzero(etiq, nb); dzero(pool, nb); dzero(cob, nu * COB_N * 4);
    if (intento < 2) marca_codigo(c, t, nt, rg, nr, codigo, etiq, pool);
    for (uint32_t o = 0; o < c->n; o++) if (bit(etiq, o) && !bit(codigo, o) && !bit(pool, o)) quita_bit(etiq, o);
    struct gen gn; dzero(&gn, sizeof gn); gn.c = c; gn.etiq = etiq; gn.intento = intento;
    uint32_t ir = 0;
    for (uint32_t u = 0; u < nu; u++) {
        uint32_t ini = u * UNIDAD, fin = ini + UNIDAD > c->n ? c->n : ini + UNIDAD;
        struct tx x; dzero(&x, sizeof x);
        tx_pon(&x, "; codigo/rom_"); tx_hex(&x, u, 2); tx_pon(&x, ".asm: la ROM de $"); tx_hex(&x, ini, 6); tx_pon(&x, " a $"); tx_hex(&x, fin - 1, 6);
        tx_pon(&x, ".\n; Hecho por el Deconstructor de SOMA. Cada trozo lleva su procesador (cpu 68000 o cpu sh2) y la direcci\303\263n en que lo\n");
        tx_pon(&x, "; ve (org). Lo que se ejecut\303\263 al jugar (y lo que se sigue de ah\303\255) va como instrucciones; lo dem\303\241s, como datos (db).\n");
        tx_pon(&x, "; Las etiquetas (L03_06000200) son destinos: trozo 3, esa direcci\303\263n. Se puede editar: \302\253Reconstruir\302\273 lo monta.\n\n");
        tx_pon(&x, "    rom $"); tx_hex(&x, ini, 6); tx_c(&x, '\n');
        if (u == 0) tx_pon(&x, "; los vectores de la 68000 ($000), la cabecera de Sega ($100; su suma, en $18E, se rehace al montar) y la del 32X ($3C0)\n");
        uint8_t pend[16]; uint32_t np = 0; int32_t tact = -2;
        while (ir < nr && rg[ir].off + rg[ir].len <= ini) ir++;
        for (uint32_t o = ini; o < fin; ) {
            int32_t ti = trozo_de(t, nt, o);
            if (ti != tact) {
                if (np) { dato_linea(&x, pend, np); r->datos += np; cob[u * COB_N + COB_DATOS] += np; np = 0; }
                if (ti >= 0) {
                    int sh = c->dt[t[ti].dt].cpu;
                    tx_pon(&x, "\n; el trozo L"); tx_hex(&x, (uint32_t)ti, ti > 0xFF ? 3 : 2); tx_pon(&x, sh ? ": los SH-2 lo ven en $" : ": la 68000 lo ve en $"); tx_hex(&x, dir_de(c, &t[ti], t[ti].off), sh ? 8 : 6);
                    tx_pon(&x, sh ? "\n    cpu sh2\n" : "\n    cpu 68000\n");
                    tx_pon(&x, "    rom $"); tx_hex(&x, o, 6); tx_pon(&x, "\n    org $"); tx_hex(&x, dir_de(c, &t[ti], o), sh ? 8 : 6); tx_c(&x, '\n');
                } else if (tact >= 0) tx_pon(&x, "\n; (fuera de los trozos)\n");
                tact = ti;
            }
            uint32_t tfin = ti >= 0 ? t[ti].off + t[ti].len : fin; if (tfin > fin) tfin = fin;
            int en_rg = ir < nr && rg[ir].off == o;
            uint32_t sig = ir < nr && rg[ir].off < tfin ? rg[ir].off : tfin;
            if (ti < 0) for (uint32_t k = 0; k < nt; k++) if (t[k].off > o && t[k].off < sig) sig = t[k].off;
            int l = 0; uint32_t de; int fl;
            if (ti >= 0 && !en_rg && bit(codigo, o)) l = instr_ok(c, &t[ti], o, sig, &de, &fl);
            int lab = !intento && ti >= 0 && !en_rg && bit(etiq, o) && (l || bit(pool, o));
            if ((en_rg || l || lab || np == 16 || o == 0x100 || o == 0x200 || o == 0x3C0 || o == 0x400) && np) { dato_linea(&x, pend, np); r->datos += np; cob[u * COB_N + COB_DATOS] += np; np = 0; }
            if (lab) { char e[24]; int sh = c->dt[t[ti].dt].cpu; nombre_etiq(e, (uint32_t)ti, dir_de(c, &t[ti], o), sh); tx_pon(&x, e); tx_pon(&x, ":\n"); }
            if (!intento && !l && !en_rg && ti >= 0 && c->dt[t[ti].dt].cpu && bit(pool, o) && !(o & 3) && o + 4 <= sig) {   /* lo que carga un mov.l: si es una direccion de codigo, con su etiqueta */
                uint32_t v = be32(c->rom + o), dd = en_trozo(c, &t[ti], v);
                if (dd != NADA && bit(codigo, dd) && bit(etiq, dd)) {
                    if (np) { dato_linea(&x, pend, np); r->datos += np; cob[u * COB_N + COB_DATOS] += np; np = 0; }
                    char e[24]; nombre_etiq(e, (uint32_t)ti, v, 1); tx_pon(&x, "    dl "); tx_pon(&x, e); tx_c(&x, '\n');
                    cob[u * COB_N + COB_DATOS] += 4; r->datos += 4; o += 4; continue;
                }
            }
            if (en_rg) {
                tx_pon(&x, "    incpng \""); tx_pon(&x, rg[ir].archivo); tx_pon(&x, "\", 4bpp, "); tx_num(&x, rg[ir].ntejas); tx_c(&x, '\n');
                cob[u * COB_N + COB_GRAF] += rg[ir].len;
                o += rg[ir].len; ir++; continue;
            }
            if (l) {
                char ins[160]; gn.t = &t[ti]; gn.ti = (uint32_t)ti;
                uint32_t pc = dir_de(c, &t[ti], o);
                if (c->dt[t[ti].dt].cpu) sh2_dis(c->rom + o, sig - o, pc, ins, sizeof ins, etiqueta, &gn, &de, &fl);
                else m68_dis(c->rom + o, sig - o, pc, ins, sizeof ins, etiqueta, &gn, &de);
                tx_pon(&x, "    "); tx_pon(&x, ins); tx_c(&x, '\n');
                cob[u * COB_N + COB_CODIGO] += (uint32_t)l;
                r->instrucciones++; o += (uint32_t)l; continue;
            }
            pend[np++] = c->rom[o]; o++;
            if (o == sig && np) { dato_linea(&x, pend, np); r->datos += np; cob[u * COB_N + COB_DATOS] += np; np = 0; }
        }
        if (np) { dato_linea(&x, pend, np); r->datos += np; cob[u * COB_N + COB_DATOS] += np; }
        char ruta[40]; struct tx rn; dzero(&rn, sizeof rn); tx_pon(&rn, "codigo/rom_"); tx_hex(&rn, u, 2); tx_pon(&rn, ".asm"); dcp(ruta, rn.d ? rn.d : "", sizeof ruta); tx_libera(&rn);
        if (mfs_texto(m, ruta, &x)) { deco_free(codigo); deco_free(etiq); deco_free(pool); deco_free(cob); return DECO_E_MEMORIA; }
        tx_pon(mapa, "archivo "); tx_pon(mapa, ruta); tx_c(mapa, '\n');
        r->codigo_archivos++;
    }
    int y = cobertura(c, m, cob, nu, t, nt);
    deco_free(codigo); deco_free(etiq); deco_free(pool); deco_free(cob);
    return y ? DECO_E_MEMORIA : 0;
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
    "El Deconstructor de SOMA (32X)\n"
    "==============================\n\n"
    "Esta carpeta es un juego desmontado. Con ella se vuelve a montar la ROM: en la ficha del juego, \302\253Reconstruir\302\273\n"
    "(o en la Terminal: megadrive reconstruye <juego>). Sin tocar nada, sale id\303\251ntica a la original.\n\n"
    "Un juego del 32X lleva dos programas en la misma ROM: el de la 68000 (la Mega Drive) y el de los dos SH-2, que casi siempre se\n"
    "copia a la SDRAM ($06000000) antes de ejecutarlo. Por eso el c\303\263digo va por trozos, cada uno con su procesador y su direcci\303\263n.\n\n"
    "juego.txt      los datos del juego (la cabecera de Sega y la del 32X) y su ficha\n"
    "emulacion.txt  lo que vio el emulador al jugar (para encontrar fallos del emulador; no hace falta para montar la ROM)\n"
    "mapa.txt       qu\303\251 hay en cada trozo de la ROM y en qu\303\251 archivo. No lo cambies.\n"
    "codigo/        el programa: un archivo por cada 64 KB de la ROM, con \"cpu 68000\" o \"cpu sh2\" en cada trozo. Lo que se\n"
    "               ejecut\303\263 al jugar va como instrucciones; lo dem\303\241s, como datos (db). Se puede editar.\n"
    "tiles/         las casillas de la Mega Drive que est\303\241n en la ROM (16 grises). Se pueden editar.\n"
    "fotos/         unas fotos de la pantalla mientras se jugaba (solo para ver).\n"
    "musica/        lo que son\303\263 (la Mega Drive y el PWM), por escenas, en WAV.\n"
    "cobertura.txt  cu\303\241nto de la ROM es c\303\263digo de cada procesador, gr\303\241ficos o datos, los trozos y c\303\263mo se explor\303\263.\n"
    "vista_previa.png  un vistazo.\n\n"
    "Solo con juegos que tengas derecho a desmontar: los libres, o los tuyos.\n";
static void libera_cap(struct cap *c)
{
    if (c->s) deco_free(c->s);
    if (c->copia) deco_free(c->copia);
    if (c->ini_b) deco_free(c->ini_b);
    if (c->ejec) deco_free(c->ejec);
    if (c->cl) deco_free(c->cl);
    if (c->hcab) deco_free(c->hcab);
    if (c->hsig) deco_free(c->hsig);
    for (int k = 0; k < 2; k++) { if (c->e[k].mseg) deco_free(c->e[k].mseg); if (c->e[k].fallo) deco_free(c->e[k].fallo); }
    if (c->seg) deco_free(c->seg);
    if (c->tv) deco_free(c->tv);
    if (c->tvh) deco_free(c->tvh);
    if (c->wav) deco_free(c->wav);
    for (uint32_t i = 0; i < c->nfotos; i++) deco_free(c->foto[i].px);
}
void deco_32x_suelta(void *cap) { struct cap *c = (struct cap *)cap; if (c) { libera_cap(c); deco_free(c); } }
static uint16_t suma_md(const uint8_t *r, uint32_t n) { uint16_t s = 0; for (uint32_t i = 0x200; i + 1 < n; i += 2) s = (uint16_t)(s + (r[i] << 8 | r[i + 1])); return s; }
int deco_32x_deshace(const uint8_t *rom, uint32_t n, const char *nombre, const char *ficha, const struct deco_es *es,
                     struct mfs *m, struct deco_res *r, char *err, uint32_t cap_err, int intento, void **captura)
{
    if (n < 0x400 || n > S32X_ROM_MAX || !s32x_es_rom(rom, n)) { derr(err, cap_err, "Esta ROM no es del 32X (ni dice \"SEGA 32X\" en la cabecera ni arranca en 0x3F0).", "", ""); return DECO_E_ROM; }
    struct cap *c = (struct cap *)*captura;
    if (c) for (uint32_t i = 0; i < c->ntv; i++) c->tv[i].off = -1;
    else {
        c = (struct cap *)deco_alloc((uint32_t)sizeof *c);
        if (!c) return DECO_E_MEMORIA;
        dzero(c, sizeof *c);
        c->rom = rom; c->n = n;
        c->s = (struct s32x *)deco_alloc((uint32_t)sizeof(struct s32x));
        c->ini_b = (uint8_t *)deco_alloc(n / 8 + 1); c->ejec = (uint8_t *)deco_alloc(n / 8 + 1); c->cl = (uint8_t *)deco_alloc(n);
        c->hcab = (uint32_t *)deco_alloc(HASH * 4); c->hsig = (uint32_t *)deco_alloc(n * 4);
        c->e[0].tam = SDRAM; c->e[1].tam = 0x10000;
        for (int k = 0; k < 2; k++) { c->e[k].mseg = (int32_t *)deco_alloc(c->e[k].tam * 4); c->e[k].fallo = (uint32_t *)deco_alloc(c->e[k].tam * 4); }
        c->seg = (struct seg *)deco_alloc(SEG_MAX * (uint32_t)sizeof(struct seg));
        c->tv = (struct tv *)deco_alloc(TV_MAX * (uint32_t)sizeof(struct tv)); c->tvh_cap = TV_MAX * 2; c->tvh = (uint32_t *)deco_alloc(c->tvh_cap * 4);
        if (!c->s || !c->ini_b || !c->ejec || !c->cl || !c->hcab || !c->hsig || !c->e[0].mseg || !c->e[0].fallo || !c->e[1].mseg || !c->e[1].fallo || !c->seg || !c->tv || !c->tvh) { libera_cap(c); deco_free(c); return DECO_E_MEMORIA; }
        dzero(c->s, sizeof(struct s32x)); dzero(c->ini_b, n / 8 + 1); dzero(c->ejec, n / 8 + 1); dzero(c->cl, n); dzero(c->hcab, HASH * 4); dzero(c->hsig, n * 4); dzero(c->tvh, c->tvh_cap * 4);
        for (int k = 0; k < 2; k++) { for (uint32_t i = 0; i < c->e[k].tam; i++) c->e[k].mseg[i] = -1; dzero(c->e[k].fallo, c->e[k].tam * 4); }
        c->e[0].m = c->s->sdram; c->e[1].m = c->s->md.ram;
        for (uint32_t i = n - 4 + 1; i-- > 0; ) { uint32_t h = h4(rom + i); c->hsig[i] = c->hcab[h]; c->hcab[h] = i + 1; }
        int x = juega(c, es);
        if (x) {
            if (x == DECO_E_ROM) derr(err, cap_err, "La consola no arranca con esta ROM.", "", "");
            if (x == DECO_E_FORMATO) derr(err, cap_err, "Esta ROM est\303\241 entrelazada (.smd): p\303\241sala a .32x o .bin.", "", "");
            libera_cap(c); deco_free(c); return x;
        }
        *captura = c;
    }
    if (es->fase) es->fase(es->ctx, DECO_F_GRAFICOS, 0);
    for (uint32_t i = 0; i < n; i++) if (bit(c->ejec, i)) r->ejecutado++;
    struct trozo *t = (struct trozo *)deco_alloc(65536 * (uint32_t)sizeof *t);
    struct region *rg = (struct region *)deco_alloc(4096 * (uint32_t)sizeof *rg);
    if (!t || !rg) { if (t) deco_free(t); if (rg) deco_free(rg); return DECO_E_MEMORIA; }
    uint32_t nt = pon_trozos(c, t, 65536);
    uint32_t nr = intento >= 2 ? 0 : busca_regiones(c, rg, 4096);
    r->rom_tam = n; r->tiles_vistos = c->ntv; r->fondos = c->nfotos;
    int fallo = 0;
    static uint32_t gr[16]; for (int i = 0; i < 16; i++) { uint32_t v = (uint32_t)(255 - i * 255 / 15); gr[i] = 0xFF000000u | v << 16 | v << 8 | v; }
    for (uint32_t i = 0; i < nr && !fallo; i++) {
        uint32_t w, h; uint32_t *px = hoja_hace(TEJA_4BPP, rom + rg[i].off, rg[i].ntejas, gr, &w, &h);
        if (!px || mfs_png(m, rg[i].archivo, px, w, h)) fallo = 1;
        if (px) deco_free(px);
        r->graficos++; r->tiles_rom += rg[i].ntejas;
    }
    { uint32_t nf = 0; for (uint32_t i = 0; i < c->ntv; i++) if (c->tv[i].off < 0) nf++; r->tiles_fuera = nf; }
    for (uint32_t i = 0; i < c->nfotos && !fallo; i++) {
        struct tx rn; dzero(&rn, sizeof rn); tx_pon(&rn, "fotos/foto_"); tx_num(&rn, i + 1); tx_pon(&rn, ".png");
        char ruta[48]; dcp(ruta, rn.d ? rn.d : "", sizeof ruta); tx_libera(&rn);
        if (mfs_png(m, ruta, c->foto[i].px, (uint32_t)c->foto[i].w, (uint32_t)c->foto[i].h)) fallo = 1;
    }
    if (!fallo) { if (es->fase) es->fase(es->ctx, DECO_F_SONIDO, 0); r->musicas = musica(c, m); }
    int bien = suma_md(rom, n) == (uint16_t)(rom[0x18E] << 8 | rom[0x18F]);
    struct tx mapa; dzero(&mapa, sizeof mapa);
    if (!fallo) {
        if (es->fase) es->fase(es->ctx, DECO_F_CODIGO, 0);
        tx_pon(&mapa, "# mapa.txt: lo que lee el Deconstructor de SOMA para volver a montar la ROM. No lo cambies.\n");
        tx_pon(&mapa, "formato: 1\nconsola: 32x\nrom: "); tx_num(&mapa, n); tx_pon(&mapa, "\ncpu: 68000 y sh2\n");
        tx_pon(&mapa, bien ? "sumas: si\n" : "sumas: no   (la ROM original no la tra\303\255a bien: se deja como est\303\241)\n");
        struct tx cod; dzero(&cod, sizeof cod);
        if (hace_codigo(c, t, nt, rg, nr, m, intento, r, &cod)) fallo = 1;
        tx_pon(&mapa, "resumen:");
        uint32_t v[] = { r->codigo_archivos, r->instrucciones, r->datos, r->graficos, r->tiles_rom, r->tiles_vistos, r->tiles_fuera, r->sprites, r->fondos, r->paletas, r->musicas, r->ondas, r->ejecutado, n };
        for (uint32_t i = 0; i < sizeof v / sizeof v[0]; i++) { tx_c(&mapa, ' '); tx_num(&mapa, v[i]); }
        tx_pon(&mapa, "\n# codigo, en este orden\n"); tx_pon(&mapa, cod.d ? cod.d : ""); tx_libera(&cod);
        tx_pon(&mapa, "# los trozos de la ROM que no son codigo ni datos: desde hasta tipo archivo\n");
        for (uint32_t i = 0; i < nr; i++) { tx_pon(&mapa, "trozo "); tx_hex(&mapa, rg[i].off, 6); tx_c(&mapa, ' '); tx_hex(&mapa, rg[i].off + rg[i].len, 6); tx_pon(&mapa, " graficos "); tx_pon(&mapa, rg[i].archivo); tx_c(&mapa, '\n'); }
        if (mfs_texto(m, "mapa.txt", &mapa)) fallo = 1;
    }
    if (mapa.d) tx_libera(&mapa);
    if (!fallo) {
        struct tx x; dzero(&x, sizeof x);
        char tit[49]; uint32_t k = 0; for (uint32_t i = 0; i < 48; i++) { uint8_t ch = rom[0x150 + i]; tit[k++] = (char)(ch >= 32 && ch < 127 ? ch : ' '); }
        while (k && tit[k - 1] == ' ') k--;
        tit[k] = 0;
        tx_pon(&x, "# juego.txt: hecho por el Deconstructor de SOMA (formato 1)\n");
        tx_pon(&x, "titulo: "); tx_pon(&x, nombre); tx_pon(&x, "\nconsola: 32X\nnombre en la cabecera: "); tx_pon(&x, tit);
        tx_pon(&x, "\ntama\303\261o: "); tx_num(&x, n); tx_pon(&x, " bytes\ncrc32: "); tx_hex(&x, deco_crc32(rom, n), 8); tx_pon(&x, "\nsha256: "); tx_sha(&x, rom, n); tx_c(&x, '\n');
        tx_pon(&x, "suma: $"); tx_hex(&x, (uint32_t)(rom[0x18E] << 8 | rom[0x18F]), 4); tx_pon(&x, bien ? " (bien)\n" : " (no cuadra)\n");
        tx_pon(&x, "los SH-2: la BIOS copia $"); tx_hex(&x, be32(rom + 0x3DC), 6); tx_pon(&x, " bytes de la ROM ($"); tx_hex(&x, be32(rom + 0x3D4), 6); tx_pon(&x, ") a $");
        tx_hex(&x, 0x06000000u | (be32(rom + 0x3D8) & (SDRAM - 1)), 8); tx_pon(&x, "; el maestro empieza en $"); tx_hex(&x, be32(rom + 0x3E0), 8); tx_pon(&x, " y el esclavo en $"); tx_hex(&x, be32(rom + 0x3E4), 8); tx_c(&x, '\n');
        tx_pon(&x, "\n# c\303\263mo se hizo\njugado: "); tx_num(&x, CUADROS); tx_pon(&x, " cuadros (30 segundos) con los botones a ratos, y ");
        tx_num(&x, c->cuadros_expl); tx_pon(&x, " explorando por ramas ("); tx_num(&x, c->ramas); tx_pon(&x, " partidas guardadas); ver cobertura.txt\n");
        tx_pon(&x, "ejecutado: "); tx_num(&x, r->ejecutado); tx_pon(&x, " bytes de la ROM ("); tx_num(&x, c->n68); tx_pon(&x, " instrucciones de la 68000 y "); tx_num(&x, c->nsh); tx_pon(&x, " de los SH-2)\ninstrucciones: "); tx_num(&x, r->instrucciones); tx_pon(&x, "\ndatos: "); tx_num(&x, r->datos); tx_pon(&x, " bytes\n");
        tx_pon(&x, "graficos: "); tx_num(&x, r->graficos); tx_pon(&x, " regiones, "); tx_num(&x, r->tiles_rom); tx_pon(&x, " casillas (de "); tx_num(&x, r->tiles_vistos); tx_pon(&x, " vistas)\n");
        tx_pon(&x, "fotos: "); tx_num(&x, c->nfotos); tx_pon(&x, "\nmusica: "); tx_num(&x, r->musicas); tx_pon(&x, " escenas\n");
        if (intento == 1) tx_pon(&x, "nota: los saltos van con n\303\272meros, sin etiquetas (con etiquetas no sal\303\255a la misma ROM)\n");
        if (intento >= 2) tx_pon(&x, "nota: todo el c\303\263digo va como datos (con instrucciones no sal\303\255a la misma ROM)\n");
        if (ficha && ficha[0]) { tx_pon(&x, "\n# la ficha de la Juegoteca\n"); tx_pon(&x, ficha); if (ficha[dl(ficha) - 1] != '\n') tx_c(&x, '\n'); }
        if (mfs_texto(m, "juego.txt", &x)) fallo = 1;
        struct tx l; dzero(&l, sizeof l); tx_pon(&l, LEEME); if (mfs_texto(m, "LEEME.txt", &l)) fallo = 1;
        if (c->salud[0]) { struct tx e; dzero(&e, sizeof e); tx_pon(&e, c->salud); if (mfs_texto(m, "emulacion.txt", &e)) fallo = 1; }   /* SOMA_906 */
    }
    if (!fallo) {
        uint32_t W = 320, H = 180; uint32_t *p = (uint32_t *)deco_alloc(W * H * 4);
        if (p) {
            for (uint32_t i = 0; i < W * H; i++) p[i] = 0xFF101826u;
            if (c->nfotos) { const struct foto *f = &c->foto[c->nfotos - 1]; uint32_t fw = (uint32_t)f->w, fh = (uint32_t)f->h;
                             for (uint32_t y = 0; y < 168; y++) for (uint32_t xx = 0; xx < 240; xx++) p[(6 + y) * W + 6 + xx] = f->px[(y * fh / 168) * fw + xx * fw / 240]; }
            if (mfs_png(m, "vista_previa.png", p, W, H)) fallo = 1;
            if (!intento) { if (r->previa) deco_free(r->previa); r->previa = p; r->prev_w = W; r->prev_h = H; } else deco_free(p);
        }
    }
    deco_free(t); deco_free(rg);
    if (fallo) { derr(err, cap_err, "Sin memoria para hacer la carpeta.", "", ""); return DECO_E_MEMORIA; }
    return 0;
}
