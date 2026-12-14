/* SOMA_782_DECO_A26: la Atari 2600 en el Deconstructor (ver deco.h), con lo de las otras consolas que tiene sentido en ella:
 *  1. Se juega solo 30 segundos (1800 cuadros) con el mando y los interruptores de la consola (Reset y Select) a ratos: a26.c avisa
 *     de cada instruccion del 6507 (que bytes del cartucho se ejecutan y en que direccion: los cartuchos de mas de 4 KB cambian de
 *     banco tocando sus puntos calientes), de lo que se lee del cartucho y de lo que se escribe en la TIA. Luego se explora por ramas.
 *  2. Los graficos de la 2600 no son tiles: son las filas de los dos jugadores (8 pixeles de un bit, GRP0 y GRP1) que el programa va
 *     escribiendo linea a linea. Cuando una escritura en GRP0/GRP1 lleva el byte que se acaba de leer del cartucho, ese byte es una
 *     fila de un jugador: las filas seguidas son un dibujo (tiles/jugador_*.png, una columna de 8 pixeles; incpng 1bpp).
 *  3. El codigo: un archivo por banco (4 KB; 2 KB en los E7 y 3F; 1 KB en los E0), con la direccion en que se ejecuto, y el 6502 de
 *     deco_6502.c. Se sigue desde lo ejecutado, los vectores ($FFFC, $FFFE) de cada banco y las tablas de saltos (jmp (zp) con el
 *     puntero sacado de una tabla, el truco de rts), como en la NES.
 *  4. Unas fotos de la pantalla (fotos/) y lo que sono (musica/, WAV); cobertura.txt, banco a banco. */
#include "deco.h"
#include "deco_int.h"
#include "a26.h"

#define CUADROS   1800
#define EXPLORA_CUADROS 7200
#define TRAMO     240
#define RAMAS     12
#define QUIETOS   10
#define TABLA_MAX 128
#define NADA      0xFFFFFFFFu
#define FOTOS     4

enum { TB_W = 1, TB_LO, TB_HI };
struct tabla { uint32_t off, n, par, u; int tipo, menos1; };
struct foto { uint32_t *px; int w, h; };
struct cap {
    struct a26 *s; const uint8_t *rom; uint32_t n, U, nu; int tipo;
    uint8_t *ejec, *ini_b, *graf;                                    /* graf: filas de los jugadores (bits) */
    uint32_t (*cand)[4], (*cuenta)[4]; uint8_t *visto; uint32_t vb;
    uint32_t *dmap, dmap_cap, ndmap, prev_o; int prev_salta;
    uint16_t pc_ins; int largo_ins; uint32_t n_ins, ult_off, ult_ins; uint8_t ult_v;
    struct foto foto[FOTOS]; uint32_t nfotos;
    int16_t *wav; uint32_t nwav, capwav;
    uint32_t nejec, ejec_base, cuadros_expl, tramos, tramos_nuevos, ramas, filas;
    uint32_t estaticos, vectores, tablas, entradas;
    struct tabla *tab; uint32_t ntab, tab_cap; uint8_t *tabmap, *tini;
    int fijo[4]; uint32_t org[512];
};
static int bit(const uint8_t *m, uint32_t i) { return m[i >> 3] >> (i & 7) & 1; }
static void pon_bit(uint8_t *m, uint32_t i) { m[i >> 3] |= (uint8_t)(1u << (i & 7)); }
static void quita_bit(uint8_t *m, uint32_t i) { m[i >> 3] &= (uint8_t)~(1u << (i & 7)); }

/* ---------------------------------------------------------------- donde esta cada cosa */
static uint32_t banco_de(const struct cap *c, uint32_t o) { return o / c->U; }
static int en_rom(const struct cap *c, uint32_t o) { return o < c->n; }
static uint32_t fin_banco(const struct cap *c, uint32_t o) { uint32_t f = (o / c->U + 1) * c->U; return f > c->n ? c->n : f; }
static uint16_t dir_de(const struct cap *c, uint32_t o) { return (uint16_t)(c->org[banco_de(c, o)] + (o % c->U)); }
static uint32_t ventana(const struct cap *c, uint32_t d) { return (d & 0xFFFu) / c->U; }
/* el sitio de la direccion d vista desde el banco u: el mismo banco (si va en su ventana) o el que siempre estuvo en esa ventana */
static uint32_t off_de(const struct cap *c, uint32_t u, uint16_t d)
{
    if (!(d & 0x1000)) return NADA;
    uint32_t w = ventana(c, d), t = NADA;
    if (ventana(c, c->org[u]) == w) t = u * c->U + (d & (c->U - 1));
    else if (w < 4 && c->fijo[w] >= 0) t = (uint32_t)c->fijo[w] * c->U + (d & (c->U - 1));
    return t < c->n ? t : NADA;
}
static uint32_t dmap_busca(const struct cap *c, uint32_t o)
{
    uint32_t h = (o * 2654435761u) & (c->dmap_cap - 1);
    for (uint32_t k = 0; k < c->dmap_cap && c->dmap[h * 2]; k++, h = (h + 1) & (c->dmap_cap - 1)) if (c->dmap[h * 2] == o + 1) return c->dmap[h * 2 + 1];
    return NADA;
}
static void dmap_pon(struct cap *c, uint32_t o, uint32_t t)
{
    if (c->ndmap * 2 >= c->dmap_cap) return;
    uint32_t h = (o * 2654435761u) & (c->dmap_cap - 1);
    for (uint32_t k = 0; k < c->dmap_cap; k++, h = (h + 1) & (c->dmap_cap - 1)) {
        if (c->dmap[h * 2] == o + 1) return;
        if (!c->dmap[h * 2]) { c->dmap[h * 2] = o + 1; c->dmap[h * 2 + 1] = t; c->ndmap++; return; }
    }
}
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
    c->n_ins++;
    c->pc_ins = pc; c->largo_ins = 1;
    uint32_t o = a26_rom_dir(c->s, pc);
    if (o == NADA || o >= c->n) { c->prev_salta = 0; return; }
    uint32_t u = o / c->U;
    int l = m65_largo(c->rom + o, c->n - o); if (l < 1) l = 1;
    c->largo_ins = l;
    if (c->prev_salta && banco_de(c, c->prev_o) != u) dmap_pon(c, c->prev_o, o);
    if (u < c->nu) {
        uint32_t base = (uint32_t)pc - (o % c->U); int k = 0;
        for (; k < 4; k++) if (c->cand[u][k] == base + 1 || !c->cand[u][k]) break;
        if (k < 4) { c->cand[u][k] = base + 1; if (c->cuenta[u][k] < 0xFFFFFFF0u) c->cuenta[u][k]++; }
    }
    if (!bit(c->ini_b, o)) {
        pon_bit(c->ini_b, o); c->nejec++;
        for (int k = 0; k < l && o + (uint32_t)k < c->n; k++) pon_bit(c->ejec, o + (uint32_t)k);
    }
    c->prev_salta = c->rom[o] == 0x20 || c->rom[o] == 0x4C; c->prev_o = o;
}
static void lee_cart(void *ctx, uint16_t d, uint8_t v)
{
    struct cap *c = (struct cap *)ctx;
    if ((uint16_t)((d & 0x1FFF) - (c->pc_ins & 0x1FFF)) < (uint16_t)c->largo_ins) return;   /* los bytes de la instruccion */
    uint32_t r = a26_rom_dir(c->s, d);
    if (r == NADA) return;
    c->ult_off = r; c->ult_v = v; c->ult_ins = c->n_ins;
}
static void tia(void *ctx, uint8_t reg, uint8_t v)
{
    struct cap *c = (struct cap *)ctx;
    if ((reg == 0x1B || reg == 0x1C) && c->ult_off != NADA && c->ult_v == v && c->n_ins - c->ult_ins <= 3 && c->ult_off < c->n && !bit(c->graf, c->ult_off)) { pon_bit(c->graf, c->ult_off); c->filas++; }
}
static uint16_t mando(uint32_t f)
{
    if (f < 60) return 0;
    uint32_t k = f - 60; uint16_t b = 0;
    if ((k < 600 && k % 150 < 6) || k % 500 < 6) b |= 0x100;           /* Reset */
    if (k > 200 && k % 37 < 4) b |= A26_FUEGO;
    if (k > 240) { uint32_t m = (k / 30) % 8; b |= (uint16_t)(m < 4 ? A26_DCHA : m == 4 ? A26_IZQ : m == 5 ? A26_ARRIBA : m == 6 ? A26_ABAJO : 0); }
    return b;
}
static void un_cuadro(struct cap *c, uint16_t b) { c->s->joy[0] = (uint8_t)b; c->s->consola = (uint8_t)((b & 0x100 ? A26_RESET : 0) | (b & 0x200 ? A26_SELECT : 0)); a26_cuadro(c->s); }
static void foto(struct cap *c)
{
    if (c->nfotos >= FOTOS) return;
    int w, h; const uint32_t *p = a26_imagen(c->s, &w, &h);
    if (w <= 0 || h <= 0 || h > 300) return;
    uint32_t *px = (uint32_t *)deco_alloc((uint32_t)(w * 2 * h) * 4); if (!px) return;
    for (int y = 0; y < h; y++) for (int x = 0; x < w * 2; x++) px[y * w * 2 + x] = 0xFF000000u | p[y * w + x / 2];   /* los pixeles de la 2600 son el doble de anchos */
    c->foto[c->nfotos].px = px; c->foto[c->nfotos].w = w * 2; c->foto[c->nfotos].h = h; c->nfotos++;
}
static uint32_t azar(uint32_t *s) { uint32_t x = *s; x ^= x << 13; x ^= x >> 17; x ^= x << 5; return *s = x ? x : 0x2545F491u; }
static const uint16_t COMBOS[] = { 0, A26_FUEGO, 0x100, 0x200, A26_DCHA, A26_IZQ, A26_ARRIBA, A26_ABAJO, A26_DCHA | A26_FUEGO, A26_IZQ | A26_FUEGO,
                                   A26_ARRIBA | A26_FUEGO, A26_ABAJO | A26_FUEGO, A26_FUEGO, A26_DCHA, A26_IZQ };
static int explora(struct cap *c, const struct deco_es *es)
{
    struct a26 *s = c->s;
    uint32_t tam = a26_estado_tam();
    uint8_t *est[RAMAS]; uint32_t pts[RAMAS], usos[RAMAS]; int k_n = 0;
    est[0] = (uint8_t *)deco_alloc(tam); uint8_t *hall = (uint8_t *)deco_alloc(tam);
    if (!est[0] || !hall) { if (est[0]) deco_free(est[0]); if (hall) deco_free(hall); return 0; }
    if (!a26_estado_guarda(s, est[0], tam)) { deco_free(est[0]); deco_free(hall); return 0; }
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
        if (a26_estado_carga(s, est[k], tam)) break;
        usos[k]++; c->prev_salta = 0;
        uint32_t antes = c->nejec, visto = c->nejec, dura = 0; uint16_t bot = 0; int hay = 0;
        for (uint32_t f = 0; f < TRAMO; f++) {
            if (!dura) { uint32_t r = azar(&sem); dura = 4 + r % 28; bot = COMBOS[(r >> 8) % (sizeof COMBOS / sizeof COMBOS[0])]; }
            dura--;
            un_cuadro(c, bot);
            while (a26_saca(s, tmp, 1024) > 0) { }
            if (c->nejec != visto) { visto = c->nejec; hay = a26_estado_guarda(s, hall, tam) != 0; }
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
    struct a26 *s = c->s;
    if (a26_carga(s, c->rom, c->n, -1, "deco")) return DECO_E_ROM;
    a26_pon_salida(s, 44100);
    s->deco_traza = traza_pc; s->deco_lee = lee_cart; s->deco_tia = tia; s->deco_ctx = c;
    int16_t tmp[4096];
    for (uint32_t f = 0; f < CUADROS; f++) {
        if (es->cancela && es->cancela(es->ctx)) return DECO_E_CANCELA;
        if (es->fase && f % 60 == 0) es->fase(es->ctx, DECO_F_JUEGA, (int)(f * 100 / (CUADROS + EXPLORA_CUADROS)));
        int fotea = f == 300 || f == 700 || f == 1200 || f == 1790;
        s->destino = fotea || f + 1 == 300 || f + 1 == 700 || f + 1 == 1200 || f + 1 == 1790 ? s->pantalla : 0;   /* dos cuadros: el fosforo */
        un_cuadro(c, mando(f));
        if (fotea) foto(c);
        for (;;) {
            int k = a26_saca(s, tmp, 2048); if (k <= 0) break;
            if (c->nwav + (uint32_t)k > c->capwav) {
                uint32_t nc = c->capwav ? c->capwav * 2 : 44100 * 4; while (nc < c->nwav + (uint32_t)k) nc *= 2;
                int16_t *w = (int16_t *)deco_alloc(nc * 4); if (!w) return DECO_E_MEMORIA;
                if (c->wav) { dmov(w, c->wav, c->nwav * 4); deco_free(c->wav); }
                c->wav = w; c->capwav = nc;
            }
            dmov(c->wav + c->nwav * 2, tmp, (uint32_t)k * 4); c->nwav += (uint32_t)k;
        }
    }
    s->destino = 0;
    c->ejec_base = c->nejec;
    int x = explora(c, es);
    s->deco_traza = 0; s->deco_lee = 0; s->deco_tia = 0;
    return x;
}
static void pon_orgs(struct cap *c)
{
    uint32_t nw = 4096 / c->U; if (nw > 4) nw = 4;
    for (uint32_t w = 0; w < 4; w++) c->fijo[w] = -1;
    /* la ventana de cada banco: la direccion en que mas se ejecuto; si no, la de su sitio (los de 4 KB en $F000) */
    for (uint32_t u = 0; u < c->nu && u < 512; u++) {
        int mejor = -1; uint32_t mx = 0;
        for (int k = 0; k < 4; k++) if (c->cand[u][k] && c->cuenta[u][k] > mx) { mx = c->cuenta[u][k]; mejor = k; }
        uint32_t o;
        if (mejor >= 0) o = c->cand[u][mejor] - 1;
        else if (c->U >= 4096) o = 0xF000;
        else if (c->tipo == A26_E0) o = 0xF000 + (u == c->nu - 1 ? 3u : (u & 3) < 3 ? (u & 3) : 0u) * 0x400;
        else o = 0xF000 + (u == c->nu - 1 ? 0x800u : 0u);
        c->org[u] = o & 0xFFFF;
    }
    /* las ventanas con un solo banco siempre (los fijos: el ultimo de los E0, E7 y 3F) */
    if (nw > 1) for (uint32_t w = 0; w < nw; w++) {
        int cual = -1, cuantos = 0;
        for (uint32_t u = 0; u < c->nu; u++) if (ventana(c, c->org[u]) == w && (c->cuenta[u][0] || bit(c->visto, u))) { cual = (int)u; cuantos++; }
        c->fijo[w] = cuantos == 1 ? cual : -1;
    }
}

/* ---------------------------------------------------------------- seguir el codigo */
static int vale_op(uint8_t op) { return op != 0x00; }
static int instr_ok(const struct cap *c, uint32_t o, uint16_t *d, int *fl)
{
    if (!en_rom(c, o)) return 0;
    uint32_t fin = fin_banco(c, o);
    char t[64]; uint8_t b[8]; const char *e = 0; uint16_t dd = 0; int ff = 0;
    int l = m65_dis(c->rom + o, fin - o, dir_de(c, o), t, sizeof t, 0, 0, &dd, &ff);
    if (!l) return 0;
    int k = m65_ensambla(t, dir_de(c, o), 0, 0, b, &e);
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
    for (int k = 0; k < 3; k++) { uint16_t d; int fl; int l = instr_ok(c, o, &d, &fl); if (!l || !vale_op(c->rom[o])) return 0; if (fl == 2) return 1; o += (uint32_t)l; }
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
static void traza(struct mc *q, uint32_t o)
{
    struct cap *c = q->c;
    uint32_t lda = NADA, push[2] = { NADA, NADA }; int edad_lda = 99, edad_push = 99;
    uint32_t id = ++q->id;
#define DE_VALE(a) (q->de_cuando[(a) * 2] == id && (uint32_t)k - q->de_cuando[(a) * 2 + 1] <= 40u)
    for (int k = 0; k < 4096 && q->pasos < 4000000; k++, q->pasos++) {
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
        if (fl && op != 0x6C && op != 0x60 && op != 0x40 && op != 0x00) {
            uint32_t t = destino(c, o, d);
            if (t != NADA) { pon_bit(q->etiq, t); empuja(q, t); }
        }
        edad_lda++; edad_push++;
        uint32_t a = op == 0x85 ? c->rom[o + 1] : op == 0x8D ? (uint32_t)(c->rom[o + 1] | c->rom[o + 2] << 8) : NADA;   /* sta: adonde */
        int ram = a != NADA && a >= 0x80 && a < 0xFF;
        if (op == 0xBD || op == 0xB9) { lda = off_de(c, u, (uint16_t)(c->rom[o + 1] | c->rom[o + 2] << 8)); edad_lda = 0; }
        else if (op == 0x48) { if (edad_lda <= 1 && lda != NADA) { push[0] = push[1]; push[1] = lda; edad_push = 0; } else { push[0] = push[1] = NADA; } }
        else if (ram && edad_lda <= 1 && lda != NADA) { q->de[a - 0x80] = lda; q->de_cuando[(a - 0x80) * 2] = id; q->de_cuando[(a - 0x80) * 2 + 1] = (uint32_t)k; }
        else if (ram) q->de_cuando[(a - 0x80) * 2] = 0;
        if (op == 0x60 && edad_push <= 4 && push[0] != NADA && push[1] != NADA) {   /* el truco de rts */
            uint32_t hi = push[0], lo = push[1];
            if (hi == lo + 1) lee_tabla(q, lo, NADA, u, 1, 2); else lee_tabla(q, lo, hi, u, 1, 2);
        }
        if (op == 0x6C) {                                                   /* jmp (zp): las dos mitades salieron de tablas */
            uint32_t p = (uint32_t)(c->rom[o + 1] | c->rom[o + 2] << 8);
            if (p >= 0x80 && p < 0xFE && DE_VALE(p - 0x80) && DE_VALE(p + 1 - 0x80)) {
                uint32_t lo = q->de[p - 0x80], hi = q->de[p + 1 - 0x80];
                if (hi == lo + 1) lee_tabla(q, lo, NADA, u, 0, 2); else lee_tabla(q, lo, hi, u, 0, 2);
            }
        }
        if (fl == 2) break;
        o += (uint32_t)l;
        if (o >= c->n || banco_de(c, o) != u) break;
    }
#undef DE_VALE
}
static void vacia(struct mc *q) { while (q->np) { uint32_t t = q->pila[--q->np]; if (!bit(q->mirado, t)) traza(q, t); } }
static void marca_codigo(struct cap *c, const uint8_t *en_graf, uint8_t *codigo, uint8_t *etiq)
{
    uint32_t nb = c->n / 8 + 1;
    struct mc q; dzero(&q, sizeof q); q.c = c; q.codigo = codigo; q.dentro = codigo + nb; q.etiq = etiq; q.cap = 65536;
    q.en_rg = (uint8_t *)deco_alloc(nb); q.mirado = (uint8_t *)deco_alloc(nb);
    q.pila = (uint32_t *)deco_alloc(q.cap * 4);
    q.de = (uint32_t *)deco_alloc(0x80 * 4); q.de_cuando = (uint32_t *)deco_alloc(0x80 * 8);
    if (!c->tabmap) c->tabmap = (uint8_t *)deco_alloc(nb);
    if (!c->tini) c->tini = (uint8_t *)deco_alloc(nb);
    c->ntab = 0; c->estaticos = c->vectores = c->tablas = c->entradas = 0;
    if (q.en_rg && q.mirado && q.pila && q.de && q.de_cuando && c->tabmap && c->tini) {
        dzero(q.mirado, nb); dzero(c->tabmap, nb); dzero(c->tini, nb); dzero(q.de_cuando, 0x80 * 8);
        dmov(q.en_rg, en_graf, nb);
        for (uint32_t o = 0; o < c->n; o++) {                            /* lo ejecutado primero, tal cual */
            if (!bit(c->ini_b, o) || bit(q.dentro, o) || bit(q.en_rg, o)) continue;
            int l = instr_ok(c, o, 0, 0); if (!l) continue;
            int choca = 0; for (int x = 0; x < l; x++) if (bit(q.en_rg, o + (uint32_t)x)) choca = 1;
            if (choca) continue;
            pon_bit(codigo, o); for (int x = 1; x < l; x++) pon_bit(q.dentro, o + (uint32_t)x);
        }
        for (uint32_t o = 0; o < c->n; o++) if (bit(codigo, o) && bit(c->ini_b, o) && !bit(q.mirado, o)) { traza(&q, o); vacia(&q); }
        /* los vectores: los bancos que se ven al final ($xFFC: el arranque; $xFFE: BRK) */
        for (uint32_t u = 0; u < c->nu; u++) {
            if (((c->org[u] + c->U - 1) & 0xFFF) != 0xFFF) continue;
            uint32_t vt = u * c->U + c->U - 4; if (vt + 4 > c->n) continue;
            for (uint32_t i = 0; i < 2; i++) {
                uint32_t e = vt + i * 2; uint16_t dd = (uint16_t)(c->rom[e] | c->rom[e + 1] << 8);
                uint32_t t = off_de(c, u, dd);
                if (t == NADA || bit(c->tabmap, e) || bit(q.dentro, e) || bit(codigo, e) || dir_de(c, t) != dd || !destino_ok(&q, t)) continue;
                apunta_tabla(c, e, 1, TB_W, NADA, u, 0); pon_bit(etiq, t);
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

/* ---------------------------------------------------------------- los dibujos de los jugadores */
struct region { uint32_t off, len; char archivo[40]; };
static uint32_t regiones(struct cap *c, struct region *rg, uint32_t maxr)
{
    uint32_t nr = 0;
    for (uint32_t o = 0; o < c->n && nr < maxr; ) {
        if (!bit(c->graf, o) || bit(c->ejec, o)) { o++; continue; }
        uint32_t ini = o, ult = o, hueco = 0;
        for (uint32_t q = o + 1; q < c->n && banco_de(c, q) == banco_de(c, ini) && !bit(c->ejec, q); q++) {
            if (bit(c->graf, q)) { ult = q; hueco = 0; } else if (++hueco > 4) break;
        }
        uint32_t len = ult - ini + 1, l8 = (len + 7) & ~7u;
        int cabe = ini + l8 <= fin_banco(c, ini);
        for (uint32_t q = ini + len; cabe && q < ini + l8; q++) if (bit(c->ejec, q)) cabe = 0;
        if (!cabe) l8 = len & ~7u;
        if (l8 >= 8) {
            struct region *r = &rg[nr++]; r->off = ini; r->len = l8;
            struct tx t; dzero(&t, sizeof t); tx_pon(&t, "tiles/jugador_"); tx_hex(&t, ini, 5); tx_pon(&t, ".png"); dcp(r->archivo, t.d ? t.d : "", sizeof r->archivo); tx_libera(&t);
            o = ini + l8;
        } else o = ult + 1;
    }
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
    if (t == NADA || t >= gn->c->n || !bit(gn->etiq, t) || dir_de(gn->c, t) != d) return 0;
    nombre_etiq(gn->c, gn->nom, t);
    return gn->nom;
}
static const struct tabla *tabla_en(const struct cap *c, uint32_t o) { for (uint32_t i = 0; i < c->ntab; i++) if (c->tab[i].off == o) return &c->tab[i]; return 0; }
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
    uint32_t tot[COB_N] = { 0 }, ej = 0, n = c->n;
    for (uint32_t u = 0; u < c->nu; u++) for (int k = 0; k < COB_N; k++) tot[k] += cob[u * COB_N + k];
    for (uint32_t i = 0; i < c->n; i++) if (bit(c->ejec, i)) ej++;
    tx_pon(&t, "# cobertura.txt: cu\303\241nto de la ROM ha entendido el Deconstructor de SOMA\n\n");
    tx_pon(&t, "c\303\263mo se jug\303\263:\n");
    tx_pon(&t, "  30 segundos con el mando y Reset a ratos (1.800 cuadros)\n");
    tx_pon(&t, "  y despu\303\251s, explorando por ramas: "); tx_num(&t, c->cuadros_expl); tx_pon(&t, " cuadros en "); tx_num(&t, c->tramos);
    tx_pon(&t, " tramos de 4 s; "); tx_num(&t, c->tramos_nuevos); tx_pon(&t, " dieron c\303\263digo nuevo y de ellos salieron "); tx_num(&t, c->ramas);
    tx_pon(&t, " ramas (partidas guardadas)\n");
    tx_pon(&t, "  instrucciones ejecutadas: "); tx_num(&t, c->nejec); tx_pon(&t, " ("); tx_num(&t, c->ejec_base); tx_pon(&t, " en los 30 segundos y ");
    tx_num(&t, c->nejec - c->ejec_base); tx_pon(&t, " m\303\241s explorando)\n");
    tx_pon(&t, "  filas de los jugadores que se leyeron del cartucho: "); tx_num(&t, c->filas); tx_pon(&t, "\n\n");
    tx_pon(&t, "lo que se sigui\303\263 sin ejecutarlo:\n");
    tx_pon(&t, "  instrucciones encontradas siguiendo el c\303\263digo: "); tx_num(&t, c->estaticos); tx_c(&t, '\n');
    tx_pon(&t, "  vectores que llevan a c\303\263digo no ejecutado: "); tx_num(&t, c->vectores); tx_c(&t, '\n');
    tx_pon(&t, "  tablas de saltos (jmp (zp) sacado de una tabla, el truco de rts): "); tx_num(&t, c->tablas);
    tx_pon(&t, "; "); tx_num(&t, c->entradas); tx_pon(&t, " entradas en total\n\n");
    tx_pon(&t, "en toda la ROM ("); tx_num(&t, n); tx_pon(&t, " bytes):\n");
    static const char *const NOM[COB_N] = { "c\303\263digo (instrucciones)", "tablas de saltos y vectores", "dibujos de los jugadores (PNG editables)", "datos sin saber qu\303\251 son" };
    for (int k = 0; k < COB_N; k++) { tx_pon(&t, "  "); pct(&t, tot[k], n); tx_c(&t, ' '); tx_pon(&t, NOM[k]); tx_pon(&t, " ("); tx_num(&t, tot[k]); tx_pon(&t, " bytes)\n"); }
    tx_pon(&t, "  "); pct(&t, ej, n); tx_pon(&t, " se ejecut\303\263 al jugar\n\n");
    tx_pon(&t, "banco a banco (c\303\263digo, tablas, dibujos, datos, ejecutado; d\303\263nde se ve):\n");
    for (uint32_t u = 0; u < c->nu; u++) {
        uint32_t ini = u * c->U, fin = ini + c->U > c->n ? c->n : ini + c->U, eb = 0;
        for (uint32_t i = ini; i < fin; i++) if (bit(c->ejec, i)) eb++;
        tx_pon(&t, "  banco_"); tx_hex(&t, u, cifras(c)); tx_c(&t, ':');
        for (int k = 0; k < COB_N; k++) pct(&t, cob[u * COB_N + k], fin - ini);
        tx_pon(&t, "   ej."); pct(&t, eb, fin - ini); tx_pon(&t, "   $"); tx_hex(&t, c->org[u], 4); tx_c(&t, '\n');
    }
    tx_pon(&t, "\nLo que queda como datos son el campo de juego (PF0, PF1 y PF2), los colores, los textos, la m\303\272sica o filas de los\n");
    tx_pon(&t, "jugadores que no salieron al jugar. Se monta igual y se puede editar a mano.\n");
    return mfs_texto(m, "cobertura.txt", &t) ? -1 : 0;
}
static void dato_linea(struct tx *t, const uint8_t *p, uint32_t n) { tx_pon(t, "    db "); for (uint32_t i = 0; i < n; i++) { if (i) tx_pon(t, ", "); tx_c(t, '$'); tx_hex(t, p[i], 2); } tx_c(t, '\n'); }
static int hace_codigo(struct cap *c, struct region *rg, uint32_t nr, struct mfs *m, int intento, struct deco_res *r, struct tx *mapa)
{
    uint32_t nb = c->n / 8 + 1;
    uint8_t *codigo = (uint8_t *)deco_alloc(nb * 2), *etiq = (uint8_t *)deco_alloc(nb), *en_graf = (uint8_t *)deco_alloc(nb);
    uint32_t *cob = (uint32_t *)deco_alloc(c->nu * COB_N * 4);
    if (!codigo || !etiq || !cob || !en_graf) { if (codigo) deco_free(codigo); if (etiq) deco_free(etiq); if (cob) deco_free(cob); if (en_graf) deco_free(en_graf); return DECO_E_MEMORIA; }
    dzero(codigo, nb * 2); dzero(etiq, nb); dzero(cob, c->nu * COB_N * 4); dzero(en_graf, nb);
    for (uint32_t i = 0; i < nr; i++) for (uint32_t k = 0; k < rg[i].len; k++) pon_bit(en_graf, rg[i].off + k);
    if (intento < 2) marca_codigo(c, en_graf, codigo, etiq);
    else { if (c->tabmap) dzero(c->tabmap, nb); if (c->tini) dzero(c->tini, nb); c->ntab = 0; }
    deco_free(en_graf);
    for (uint32_t o = 0; o < c->n; o++) if (bit(etiq, o) && !bit(codigo, o)) quita_bit(etiq, o);
    struct gen gn; dzero(&gn, sizeof gn); gn.c = c; gn.etiq = etiq; gn.intento = intento;
    uint32_t ir = 0;
    for (uint32_t u = 0; u < c->nu; u++) {
        uint32_t ini = u * c->U, fin = ini + c->U > c->n ? c->n : ini + c->U;
        struct tx t; dzero(&t, sizeof t);
        tx_pon(&t, "; codigo/banco_"); tx_hex(&t, u, cifras(c)); tx_pon(&t, ".asm: el banco "); tx_num(&t, u); tx_pon(&t, " del cartucho ("); tx_num(&t, c->U); tx_pon(&t, " bytes, $");
        tx_hex(&t, ini, 5); tx_pon(&t, "-$"); tx_hex(&t, fin - 1, 5); tx_pon(&t, "), que el 6507 ve en $"); tx_hex(&t, c->org[u], 4); tx_pon(&t, ".\n");
        tx_pon(&t, "; Hecho por el Deconstructor de SOMA. Lo que se ejecut\303\263 al jugar (y lo que se sigue de ah\303\255) va como instrucciones;\n");
        tx_pon(&t, "; lo dem\303\241s, como datos (db). Las etiquetas (L01_F012) son destinos: banco 1, direcci\303\263n $F012. Las cifras dicen el\n");
        tx_pon(&t, "; tama\303\261o: lda $80 es p\303\241gina cero y lda $0080 absoluto. Los dibujos de los jugadores van en tiles/jugador_*.png (una\n");
        tx_pon(&t, "; columna de 8 p\303\255xeles, una fila por byte). Se puede editar: \302\253Reconstruir\302\273 lo vuelve a montar.\n\n");
        tx_pon(&t, "    rom $"); tx_hex(&t, ini, 5); tx_pon(&t, "\n    org $"); tx_hex(&t, c->org[u], 4); tx_pon(&t, "\n\n");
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
            if ((en_rg || tb || l || np == 16) && np) { dato_linea(&t, pend, np); r->datos += np; cob[u * COB_N + COB_DATOS] += np; np = 0; }
            if (lab) { char e[24]; nombre_etiq(c, e, o); tx_pon(&t, e); tx_pon(&t, ":\n"); }
            if (en_rg) {
                tx_pon(&t, "    incpng \""); tx_pon(&t, rg[ir].archivo); tx_pon(&t, "\", 1bpp, "); tx_num(&t, rg[ir].len / 8); tx_c(&t, '\n');
                cob[u * COB_N + COB_GRAF] += rg[ir].len;
                o += rg[ir].len; ir++; continue;
            }
            if (tb) {
                int es_vec = tb->n == 1 && o + 4 >= fin;
                tx_pon(&t, es_vec ? "    ; vector\n" : "    ; tabla de saltos\n");
                for (uint32_t k = 0; k < tb->n; k++) {
                    uint32_t lo = tb->tipo == TB_HI ? tb->par : tb->off, hi = tb->tipo == TB_W ? NADA : tb->tipo == TB_HI ? tb->off : tb->par;
                    uint16_t dd = entrada(c, lo, hi, k, tb->menos1);
                    uint32_t tt = off_de(c, tb->u, dd);
                    int con = !intento && tt != NADA && tt < c->n && bit(etiq, tt) && dir_de(c, tt) == dd;
                    char e1[24]; if (con) nombre_etiq(c, e1, tt);
                    if (tb->tipo == TB_W) { tx_pon(&t, "    dw "); if (con) { tx_pon(&t, e1); if (tb->menos1) tx_pon(&t, "-1"); } else { tx_c(&t, '$'); tx_hex(&t, (uint32_t)(c->rom[o + k * 2] | c->rom[o + k * 2 + 1] << 8), 4); } }
                    else { tx_pon(&t, "    db "); if (con) { tx_c(&t, tb->tipo == TB_LO ? '<' : '>'); tx_pon(&t, e1); if (tb->menos1) tx_pon(&t, "-1"); } else { tx_c(&t, '$'); tx_hex(&t, c->rom[o + k], 2); } }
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

/* ---------------------------------------------------------------- todo */
static const char *const LEEME =
    "El Deconstructor de SOMA (Atari 2600)\n"
    "=====================================\n\n"
    "Esta carpeta es un juego desmontado. Con ella se vuelve a montar la ROM: en la ficha del juego, \302\253Reconstruir\302\273\n"
    "(o en la Terminal: megadrive reconstruye <juego>). Sin tocar nada, la ROM sale id\303\251ntica a la original.\n\n"
    "juego.txt      los datos del juego (tama\303\261o, tipo de cartucho: c\303\263mo cambia de banco) y su ficha de la Juegoteca\n"
    "mapa.txt       qu\303\251 hay en cada trozo de la ROM y en qu\303\251 archivo. No lo cambies.\n"
    "codigo/        el programa en ensamblador del 6507 (un 6502), un archivo por banco, con la direcci\303\263n en que se ejecuta.\n"
    "               Lo que se ejecut\303\263 al jugar va como instrucciones; lo dem\303\241s, como datos (db). Se puede editar.\n"
    "               Directivas: rom, org, db, dw, ds, incpng, incbin.\n"
    "tiles/         jugador_*.png: los dibujos de los dos jugadores (los sprites de la 2600) que se leyeron del cartucho al jugar,\n"
    "               en una columna de 8 p\303\255xeles con una fila por byte (blanco apagado, negro encendido). Muchos juegos los\n"
    "               guardan cabeza abajo. Se pueden editar: al montar, cada fila vuelve a su byte.\n"
    "fotos/         unas fotos de la pantalla mientras se jugaba (solo para ver).\n"
    "musica/        lo que son\303\263, por escenas, en WAV.\n"
    "cobertura.txt  cu\303\241nto de la ROM es c\303\263digo, tablas, dibujos o datos, banco a banco, y c\303\263mo se explor\303\263.\n"
    "vista_previa.png  un vistazo.\n\n"
    "Solo con juegos que tengas derecho a desmontar: los libres, o los tuyos.\n";
static void libera_cap(struct cap *c)
{
    if (c->s) deco_free(c->s);
    if (c->ejec) deco_free(c->ejec);
    if (c->ini_b) deco_free(c->ini_b);
    if (c->graf) deco_free(c->graf);
    if (c->cand) deco_free(c->cand);
    if (c->cuenta) deco_free(c->cuenta);
    if (c->visto) deco_free(c->visto);
    if (c->dmap) deco_free(c->dmap);
    if (c->wav) deco_free(c->wav);
    if (c->tab) deco_free(c->tab);
    if (c->tabmap) deco_free(c->tabmap);
    if (c->tini) deco_free(c->tini);
    for (uint32_t i = 0; i < c->nfotos; i++) deco_free(c->foto[i].px);
}
void deco_a26_suelta(void *cap) { struct cap *c = (struct cap *)cap; if (c) { libera_cap(c); deco_free(c); } }

int deco_a26_deshace(const uint8_t *rom, uint32_t n, const char *nombre, const char *ficha, const struct deco_es *es,
                     struct mfs *m, struct deco_res *r, char *err, uint32_t cap_err, int intento, void **captura)
{
    int sc = 0, tipo = a26_detecta(rom, n, &sc);
    if (tipo < 0 || n > A26_ROM_MAX || n < 2048) { derr(err, cap_err, "Esta ROM no es de Atari 2600 (o su tipo de cartucho no se sabe leer).", "", ""); return DECO_E_ROM; }
    struct cap *c = (struct cap *)*captura;
    if (!c) {
        c = (struct cap *)deco_alloc((uint32_t)sizeof *c);
        if (!c) return DECO_E_MEMORIA;
        dzero(c, sizeof *c);
        c->rom = rom; c->n = n; c->tipo = tipo;
        c->U = tipo == A26_E0 ? 1024u : tipo == A26_E7 || tipo == A26_3F || tipo == A26_2K ? 2048u : 4096u;
        if (c->U > n) c->U = n;
        c->nu = (n + c->U - 1) / c->U;
        c->s = (struct a26 *)deco_alloc((uint32_t)sizeof(struct a26));
        c->ejec = (uint8_t *)deco_alloc(n / 8 + 1); c->ini_b = (uint8_t *)deco_alloc(n / 8 + 1); c->graf = (uint8_t *)deco_alloc(n / 8 + 1);
        c->cand = (uint32_t (*)[4])deco_alloc(c->nu * 16); c->cuenta = (uint32_t (*)[4])deco_alloc(c->nu * 16);
        c->vb = c->nu / 8 + 1; c->visto = (uint8_t *)deco_alloc(c->vb);
        c->dmap_cap = 4096; c->dmap = (uint32_t *)deco_alloc(c->dmap_cap * 8);
        if (!c->s || !c->ejec || !c->ini_b || !c->graf || !c->cand || !c->cuenta || !c->visto || !c->dmap) { libera_cap(c); deco_free(c); return DECO_E_MEMORIA; }
        dzero(c->s, sizeof(struct a26)); dzero(c->ejec, n / 8 + 1); dzero(c->ini_b, n / 8 + 1); dzero(c->graf, n / 8 + 1);
        dzero(c->cand, c->nu * 16); dzero(c->cuenta, c->nu * 16); dzero(c->visto, c->vb); dzero(c->dmap, c->dmap_cap * 8);
        c->ult_off = NADA;
        int x = juega(c, es);
        if (x) { if (x == DECO_E_ROM) derr(err, cap_err, "La consola no arranca con esta ROM.", "", ""); libera_cap(c); deco_free(c); return x; }
        pon_orgs(c);
        *captura = c;
    }
    if (es->fase) es->fase(es->ctx, DECO_F_GRAFICOS, 0);
    for (uint32_t i = 0; i < n; i++) if (bit(c->ejec, i)) r->ejecutado++;
    struct region *rg = (struct region *)deco_alloc(2048 * (uint32_t)sizeof *rg);
    if (!rg) return DECO_E_MEMORIA;
    uint32_t nr = intento >= 2 ? 0 : regiones(c, rg, 2048);
    r->rom_tam = n; r->fondos = c->nfotos;
    int fallo = 0;
    for (uint32_t i = 0; i < nr && !fallo; i++) {                       /* una columna de 8 pixeles: un tile de 8x8 por cada 8 filas */
        uint32_t h = rg[i].len; uint32_t *px = (uint32_t *)deco_alloc(8 * h * 4);
        if (!px) { fallo = 1; break; }
        for (uint32_t y = 0; y < h; y++) for (uint32_t x = 0; x < 8; x++) px[y * 8 + x] = (rom[rg[i].off + y] >> (7 - x) & 1) ? 0xFF000000u : 0xFFFFFFFFu;
        if (mfs_png(m, rg[i].archivo, px, 8, h)) fallo = 1;
        deco_free(px);
        r->graficos++; r->tiles_rom += h / 8; r->sprites++;
    }
    for (uint32_t i = 0; i < c->nfotos && !fallo; i++) {
        struct tx rn; dzero(&rn, sizeof rn); tx_pon(&rn, "fotos/foto_"); tx_num(&rn, i + 1); tx_pon(&rn, ".png");
        char ruta[48]; dcp(ruta, rn.d ? rn.d : "", sizeof ruta); tx_libera(&rn);
        if (mfs_png(m, ruta, c->foto[i].px, (uint32_t)c->foto[i].w, (uint32_t)c->foto[i].h)) fallo = 1;
    }
    if (!fallo) { if (es->fase) es->fase(es->ctx, DECO_F_SONIDO, 0); r->musicas = musica(c, m); }
    struct tx mapa_t; dzero(&mapa_t, sizeof mapa_t);
    if (!fallo) {
        if (es->fase) es->fase(es->ctx, DECO_F_CODIGO, 0);
        tx_pon(&mapa_t, "# mapa.txt: lo que lee el Deconstructor de SOMA para volver a montar la ROM. No lo cambies.\n");
        tx_pon(&mapa_t, "formato: 1\nconsola: a26\nrom: "); tx_num(&mapa_t, n); tx_pon(&mapa_t, "\ncpu: 6502\n");
        struct tx cod; dzero(&cod, sizeof cod);
        if (hace_codigo(c, rg, nr, m, intento, r, &cod)) fallo = 1;
        tx_pon(&mapa_t, "resumen:");
        uint32_t v[] = { r->codigo_archivos, r->instrucciones, r->datos, r->graficos, r->tiles_rom, r->tiles_vistos, r->tiles_fuera, r->sprites, r->fondos, r->paletas, r->musicas, r->ondas, r->ejecutado, n };
        for (uint32_t i = 0; i < sizeof v / sizeof v[0]; i++) { tx_c(&mapa_t, ' '); tx_num(&mapa_t, v[i]); }
        tx_pon(&mapa_t, "\n# codigo, en este orden\n");
        tx_pon(&mapa_t, cod.d ? cod.d : ""); tx_libera(&cod);
        tx_pon(&mapa_t, "# los trozos de la ROM que no son codigo ni datos: desde hasta tipo archivo\n");
        for (uint32_t i = 0; i < nr; i++) { tx_pon(&mapa_t, "trozo "); tx_hex(&mapa_t, rg[i].off, 5); tx_c(&mapa_t, ' '); tx_hex(&mapa_t, rg[i].off + rg[i].len, 5); tx_pon(&mapa_t, " graficos "); tx_pon(&mapa_t, rg[i].archivo); tx_c(&mapa_t, '\n'); }
        if (mfs_texto(m, "mapa.txt", &mapa_t)) fallo = 1;
    }
    if (mapa_t.d) tx_libera(&mapa_t);
    if (!fallo) {
        struct tx t; dzero(&t, sizeof t);
        tx_pon(&t, "# juego.txt: hecho por el Deconstructor de SOMA (formato 1)\n");
        tx_pon(&t, "titulo: "); tx_pon(&t, nombre); tx_pon(&t, "\nconsola: Atari 2600\n");
        tx_pon(&t, "tama\303\261o: "); tx_num(&t, n); tx_pon(&t, " bytes\ncrc32: "); tx_hex(&t, deco_crc32(rom, n), 8); tx_pon(&t, "\nsha256: "); tx_sha(&t, rom, n); tx_c(&t, '\n');
        tx_pon(&t, "cartucho: "); tx_pon(&t, a26_tipo_nombre(tipo)); if (sc && tipo != A26_E7 && tipo != A26_FA) tx_pon(&t, " con RAM (SuperChip)"); else if (tipo == A26_E7) tx_pon(&t, " con 2 KB de RAM"); tx_pon(&t, " ("); tx_num(&t, c->nu); tx_pon(&t, " bancos de "); tx_num(&t, c->U); tx_pon(&t, " bytes)\n");
        tx_pon(&t, "\n# c\303\263mo se hizo\njugado: "); tx_num(&t, CUADROS); tx_pon(&t, " cuadros (30 segundos) con el mando y Reset a ratos, y ");
        tx_num(&t, c->cuadros_expl); tx_pon(&t, " explorando por ramas ("); tx_num(&t, c->ramas); tx_pon(&t, " partidas guardadas); ver cobertura.txt\n");
        tx_pon(&t, "ejecutado: "); tx_num(&t, r->ejecutado); tx_pon(&t, " bytes de la ROM\ninstrucciones: "); tx_num(&t, r->instrucciones); tx_pon(&t, "\ndatos: "); tx_num(&t, r->datos); tx_pon(&t, " bytes\n");
        tx_pon(&t, "dibujos de los jugadores: "); tx_num(&t, r->graficos); tx_pon(&t, " ("); tx_num(&t, c->filas); tx_pon(&t, " filas vistas)\npantallas: "); tx_num(&t, c->nfotos); tx_pon(&t, "\nmusica: "); tx_num(&t, r->musicas); tx_pon(&t, " escenas\n");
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
            if (c->nfotos) { const struct foto *f = &c->foto[c->nfotos - 1]; for (uint32_t y = 0; y < 172; y++) for (uint32_t x = 0; x < 230; x++) px[(4 + y) * W + 4 + x] = f->px[(y * (uint32_t)f->h / 172) * (uint32_t)f->w + x * (uint32_t)f->w / 230]; }
            uint32_t x = 240, y = 4;
            for (uint32_t i = 0; i < nr && x + 18 < W; i++) {
                uint32_t h = rg[i].len * 2 > 168 ? 168 : rg[i].len * 2;
                for (uint32_t yy = 0; yy < h; yy++) for (uint32_t xx = 0; xx < 16; xx++) px[(y + yy) * W + x + xx] = (rom[rg[i].off + yy / 2] >> (7 - xx / 2) & 1) ? 0xFFFFFFFFu : 0xFF303848u;
                x += 20;
            }
            if (mfs_png(m, "vista_previa.png", px, W, H)) fallo = 1;
            if (!intento) { if (r->previa) deco_free(r->previa); r->previa = px; r->prev_w = W; r->prev_h = H; } else deco_free(px);
        }
    }
    deco_free(rg);
    if (fallo) { derr(err, cap_err, "Sin memoria para hacer la carpeta.", "", ""); return DECO_E_MEMORIA; }
    return 0;
}
