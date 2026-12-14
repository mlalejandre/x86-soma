/* SOMA_786_DECO_A78: el Atari 7800 en el Deconstructor (ver deco.h), con lo de las demas consolas que tiene sentido en el:
 *  1. Se juega 30 segundos con la palanca, los botones y los interruptores (Reset, Select, Pausa) a ratos, y luego por ramas. a78.c
 *     avisa de cada instruccion del 6502 y de cada byte de graficos que lee MARIA (con el modo de escritura y el de lectura).
 *  2. Los graficos del 7800 no son tiles: MARIA lee cada linea de una zona en la pagina de 256 bytes siguiente (el DMA "holey"),
 *     asi que un dibujo de 16 lineas ocupa el mismo sitio en 16 paginas seguidas. Los bytes que leyo MARIA se juntan en trozos de
 *     paginas seguidas y columnas comunes, que salen en un PNG con una fila por pagina (arriba la mas alta, que es la primera linea
 *     que se ve) y 4 pixeles de 2 bits por byte (o 8 de 1 bit si se leyeron en 320A): incpng "...", a78, fila, n en cada pagina.
 *  3. El codigo: un archivo por banco (16 KB; los cartuchos pequenos, enteros), con la direccion en que se ve, el 6502 de la NES, los
 *     vectores ($FFFA NMI, $FFFC arranque, $FFFE IRQ) y las tablas de saltos (jmp (zp) partido, el truco de rts). Los SuperGame,
 *     con su ultimo banco fijo en $C000 y los demas en $8000. La cabecera .a78 (128 bytes) va en codigo/cabecera.asm.
 *  4. Unas fotos de la pantalla, lo que sono (WAV) y cobertura.txt, banco a banco. */
#include "deco.h"
#include "deco_int.h"
#include "a78.h"

#define CUADROS   1800
#define EXPLORA_CUADROS 7200
#define TRAMO     240
#define RAMAS     12
#define QUIETOS   10
#define TABLA_MAX 128
#define NADA      0xFFFFFFFFu
#define FOTOS     4
#define ZP0       0x40                                                /* la pagina cero que es RAM: $40-$FF */

enum { TB_W = 1, TB_LO, TB_HI };
struct tabla { uint32_t off, n, par, u; int tipo, menos1; };
struct foto { uint32_t *px; int w, h; };
struct cap {
    struct a78 *s; const uint8_t *rom; uint32_t n, U, nu, ini; int sg, sg144, ram4000; const uint8_t *todo; uint32_t todo_n;
    uint8_t *ejec, *ini_b, *graf, *g320;                             /* graf: bytes que leyo MARIA; g320: leidos en 320A */
    uint32_t (*cand)[4], (*cuenta)[4]; uint8_t *visto; uint32_t vb;
    uint32_t *dmap, dmap_cap, ndmap, prev_o; int prev_salta;
    uint16_t pc_ins; int largo_ins; uint32_t n_ins, ult_off, ult_ins; uint8_t ult_v;
    struct foto foto[FOTOS]; uint32_t nfotos;
    int16_t *wav; uint32_t nwav, capwav;
    uint32_t nejec, ejec_base, cuadros_expl, tramos, tramos_nuevos, ramas, filas, n320;
    uint32_t estaticos, vectores, tablas, entradas;
    struct tabla *tab; uint32_t ntab, tab_cap; uint8_t *tabmap, *tini;
    int fijo[4]; uint32_t org[512];                                  /* org: la direccion en que se ve cada banco; fijo: por ventana de 16 KB */
};
static int bit(const uint8_t *m, uint32_t i) { return m[i >> 3] >> (i & 7) & 1; }
static void pon_bit(uint8_t *m, uint32_t i) { m[i >> 3] |= (uint8_t)(1u << (i & 7)); }
static void quita_bit(uint8_t *m, uint32_t i) { m[i >> 3] &= (uint8_t)~(1u << (i & 7)); }

/* ---------------------------------------------------------------- donde esta cada cosa */
static uint32_t banco_de(const struct cap *c, uint32_t o) { return o / c->U; }
static int en_rom(const struct cap *c, uint32_t o) { return o < c->n; }
static uint32_t fin_banco(const struct cap *c, uint32_t o) { uint32_t f = (o / c->U + 1) * c->U; return f > c->n ? c->n : f; }
static uint16_t dir_de(const struct cap *c, uint32_t o) { return (uint16_t)(c->org[banco_de(c, o)] + (o % c->U)); }
/* el sitio de la direccion d vista desde el banco u: el mismo banco (si cae en el) o el fijo de esa ventana de 16 KB */
static uint32_t off_de(const struct cap *c, uint32_t u, uint16_t d)
{
    if (d < 0x4000) return NADA;
    if (u < c->nu && (uint32_t)d - c->org[u] < c->U) return u * c->U + (d - c->org[u]);
    int f = c->fijo[d >> 14];
    if (f >= 0 && (uint32_t)d - c->org[f] < c->U) { uint32_t t = (uint32_t)f * c->U + (d - c->org[f]); return t < c->n ? t : NADA; }
    return NADA;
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
    uint32_t o = a78_rom_dir(c->s, pc);
    if (o == NADA || o >= c->n) { c->prev_salta = 0; return; }
    uint32_t u = o / c->U;
    int l = m65_largo(c->rom + o, c->n - o); if (l < 1) l = 1;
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
static void graf(void *ctx, uint16_t d, int wm, int rm)
{
    struct cap *c = (struct cap *)ctx;
    uint32_t o = a78_rom_dir(c->s, d);
    if (o == NADA || o >= c->n || bit(c->graf, o)) return;
    pon_bit(c->graf, o); c->filas++;
    if (!wm && rm == 3) { pon_bit(c->g320, o); c->n320++; }
}
static uint8_t mando(uint32_t f)
{
    if (f < 60) return 0;
    uint32_t k = f - 60; uint8_t b = 0;
    if ((k < 600 && k % 150 < 6) || k % 500 < 6) b |= 0x40;            /* Reset */
    if (k > 200 && k % 37 < 4) b |= A78_B1;
    if (k > 300 && k % 89 < 3) b |= A78_B2;
    if (k > 240) { uint32_t m = (k / 30) % 8; b |= (uint8_t)(m < 4 ? A78_DCHA : m == 4 ? A78_IZQ : m == 5 ? A78_ARRIBA : m == 6 ? A78_ABAJO : 0); }
    return b;
}
/* los botones de aqui: la palanca 1 y, en los bits altos, Reset (0x40) y Select (0x80) */
static void un_cuadro(struct cap *c, uint8_t b) { c->s->botones[0] = (uint8_t)(b & 0x3F); c->s->consola = (uint8_t)((b & 0x40 ? A78_RESET : 0) | (b & 0x80 ? A78_SELECT : 0)); a78_cuadro(c->s); }
static void foto(struct cap *c)
{
    if (c->nfotos >= FOTOS) return;
    uint32_t w = A78_ANCHO, h = A78_ALTO;
    uint32_t *px = (uint32_t *)deco_alloc(w * h * 4); if (!px) return;
    for (uint32_t i = 0; i < w * h; i++) px[i] = 0xFF000000u | c->s->pantalla[i];
    c->foto[c->nfotos].px = px; c->foto[c->nfotos].w = (int)w; c->foto[c->nfotos].h = (int)h; c->nfotos++;
}
static uint32_t azar(uint32_t *s) { uint32_t x = *s; x ^= x << 13; x ^= x >> 17; x ^= x << 5; return *s = x ? x : 0x2545F491u; }
static const uint8_t COMBOS[] = { 0, A78_B1, A78_B2, 0x40, 0x80, A78_DCHA, A78_IZQ, A78_ARRIBA, A78_ABAJO, A78_DCHA | A78_B1, A78_IZQ | A78_B1,
                                  A78_ARRIBA | A78_B1, A78_ABAJO | A78_B1, A78_B1 | A78_B2, A78_B1, A78_DCHA, A78_IZQ };
static int explora(struct cap *c, const struct deco_es *es)
{
    struct a78 *s = c->s;
    uint32_t tam = a78_estado_tam();
    uint8_t *est[RAMAS]; uint32_t pts[RAMAS], usos[RAMAS]; int k_n = 0;
    est[0] = (uint8_t *)deco_alloc(tam); uint8_t *hall = (uint8_t *)deco_alloc(tam);
    if (!est[0] || !hall) { if (est[0]) deco_free(est[0]); if (hall) deco_free(hall); return 0; }
    if (!a78_estado_guarda(s, est[0], tam)) { deco_free(est[0]); deco_free(hall); return 0; }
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
        if (a78_estado_carga(s, est[k], tam)) break;
        usos[k]++; c->prev_salta = 0;
        uint32_t antes = c->nejec, visto = c->nejec, dura = 0; uint8_t bot = 0; int hay = 0;
        for (uint32_t f = 0; f < TRAMO; f++) {
            if (!dura) { uint32_t r = azar(&sem); dura = 4 + r % 28; bot = COMBOS[(r >> 8) % (sizeof COMBOS / sizeof COMBOS[0])]; }
            dura--;
            un_cuadro(c, bot);
            while (a78_saca(s, tmp, 1024) > 0) { }
            if (c->nejec != visto) { visto = c->nejec; hay = a78_estado_guarda(s, hall, tam) != 0; }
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
    struct a78 *s = c->s;
    if (a78_carga(s, c->todo, c->todo_n, -1, "deco")) return DECO_E_ROM;
    a78_pon_salida(s, 44100);
    s->deco_traza = traza_pc; s->deco_graf = graf; s->deco_ctx = c;
    int16_t tmp[4096];
    for (uint32_t f = 0; f < CUADROS; f++) {
        if (es->cancela && es->cancela(es->ctx)) return DECO_E_CANCELA;
        if (es->fase && f % 60 == 0) es->fase(es->ctx, DECO_F_JUEGA, (int)(f * 100 / (CUADROS + EXPLORA_CUADROS)));
        int fotea = f == 300 || f == 700 || f == 1200 || f == 1790;
        s->destino = fotea ? s->pantalla : 0;
        un_cuadro(c, mando(f));
        if (fotea) foto(c);
        for (;;) {
            int k = a78_saca(s, tmp, 2048); if (k <= 0) break;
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
    s->deco_traza = 0; s->deco_graf = 0;
    return x;
}
static void pon_orgs(struct cap *c)
{
    for (uint32_t w = 0; w < 4; w++) c->fijo[w] = -1;
    if (!c->sg) {                                                      /* sin bancos: la ROM acaba en $FFFF */
        uint32_t base = 0x10000u - c->n;
        for (uint32_t u = 0; u < c->nu; u++) { c->org[u] = base + u * c->U; for (uint32_t w = c->org[u] >> 14; w <= (c->org[u] + c->U - 1) >> 14 && w < 4; w++) c->fijo[w] = (int)u; }
        return;
    }
    /* SuperGame: el ultimo en $C000; en $4000, el penultimo (o el 0 en los de 144 KB), si no hay RAM; los demas en $8000 */
    uint32_t f4 = c->sg144 ? 0 : (c->nu >= 2 ? c->nu - 2 : 0);
    c->fijo[3] = (int)(c->nu - 1); if (!c->ram4000) c->fijo[1] = (int)f4;
    for (uint32_t u = 0; u < c->nu && u < 512; u++) c->org[u] = u + 1 == c->nu ? 0xC000 : (!c->ram4000 && u == f4) ? 0x4000 : 0x8000;
    int cual = -1, cuantos = 0;
    for (uint32_t u = 0; u < c->nu; u++) if (c->org[u] == 0x8000 && (bit(c->visto, u) || c->cuenta[u][0])) { cual = (int)u; cuantos++; }
    c->fijo[2] = cuantos == 1 ? cual : -1;
    /* uno que se ejecuto en otro sitio (el de $4000 puede ser tambien uno de $8000): donde mas */
    for (uint32_t u = 0; u + 1 < c->nu && u < 512; u++) {
        int mejor = -1; uint32_t mx = 0;
        for (int k = 0; k < 4; k++) if (c->cand[u][k] && c->cuenta[u][k] > mx) { mx = c->cuenta[u][k]; mejor = k; }
        if (mejor >= 0) c->org[u] = (c->cand[u][mejor] - 1) & 0xFFFF;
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
        int ram = a != NADA && a >= ZP0 && a < 0xFF;
        if (op == 0xBD || op == 0xB9) { lda = off_de(c, u, (uint16_t)(c->rom[o + 1] | c->rom[o + 2] << 8)); edad_lda = 0; }
        else if (op == 0x48) { if (edad_lda <= 1 && lda != NADA) { push[0] = push[1]; push[1] = lda; edad_push = 0; } else { push[0] = push[1] = NADA; } }
        else if (ram && edad_lda <= 1 && lda != NADA) { q->de[a - ZP0] = lda; q->de_cuando[(a - ZP0) * 2] = id; q->de_cuando[(a - ZP0) * 2 + 1] = (uint32_t)k; }
        else if (ram) q->de_cuando[(a - ZP0) * 2] = 0;
        if (op == 0x60 && edad_push <= 4 && push[0] != NADA && push[1] != NADA) {   /* el truco de rts */
            uint32_t hi = push[0], lo = push[1];
            if (hi == lo + 1) lee_tabla(q, lo, NADA, u, 1, 2); else lee_tabla(q, lo, hi, u, 1, 2);
        }
        if (op == 0x6C) {                                                   /* jmp (zp): las dos mitades salieron de tablas */
            uint32_t p = (uint32_t)(c->rom[o + 1] | c->rom[o + 2] << 8);
            if (p >= ZP0 && p < 0xFE && DE_VALE(p - ZP0) && DE_VALE(p + 1 - ZP0)) {
                uint32_t lo = q->de[p - ZP0], hi = q->de[p + 1 - ZP0];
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
    q.de = (uint32_t *)deco_alloc(0x100 * 4); q.de_cuando = (uint32_t *)deco_alloc(0x100 * 8);
    if (!c->tabmap) c->tabmap = (uint8_t *)deco_alloc(nb);
    if (!c->tini) c->tini = (uint8_t *)deco_alloc(nb);
    c->ntab = 0; c->estaticos = c->vectores = c->tablas = c->entradas = 0;
    if (q.en_rg && q.mirado && q.pila && q.de && q.de_cuando && c->tabmap && c->tini) {
        dzero(q.mirado, nb); dzero(c->tabmap, nb); dzero(c->tini, nb); dzero(q.de_cuando, 0x100 * 8);
        dmov(q.en_rg, en_graf, nb);
        for (uint32_t o = 0; o < c->n; o++) {                            /* lo ejecutado primero, tal cual */
            if (!bit(c->ini_b, o) || bit(q.dentro, o) || bit(q.en_rg, o)) continue;
            int l = instr_ok(c, o, 0, 0); if (!l) continue;
            int choca = 0; for (int x = 0; x < l; x++) if (bit(q.en_rg, o + (uint32_t)x)) choca = 1;
            if (choca) continue;
            pon_bit(codigo, o); for (int x = 1; x < l; x++) pon_bit(q.dentro, o + (uint32_t)x);
        }
        for (uint32_t o = 0; o < c->n; o++) if (bit(codigo, o) && bit(c->ini_b, o) && !bit(q.mirado, o)) { traza(&q, o); vacia(&q); }
        /* los vectores, al final del banco que se ve en $C000: NMI ($FFFA), el arranque ($FFFC) e IRQ ($FFFE) */
        for (uint32_t u = 0; u < c->nu; u++) {
            if (c->org[u] + c->U != 0x10000u) continue;
            uint32_t vt = u * c->U + c->U - 6; if (vt + 6 > c->n) continue;
            for (uint32_t i = 0; i < 3; i++) {
                uint32_t e = vt + i * 2; uint16_t dd = (uint16_t)(c->rom[e] | c->rom[e + 1] << 8);
                uint32_t t = off_de(c, u, dd);
                if (t == NADA || bit(c->tabmap, e) || bit(q.dentro, e) || bit(codigo, e) || bit(q.en_rg, e) || dir_de(c, t) != dd || !destino_ok(&q, t)) continue;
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

/* ---------------------------------------------------------------- los graficos: hojas de paginas */
/* una region: en la pagina de off, los len bytes de la fila "fila" (de "filas") de la hoja "archivo" */
struct region { uint32_t off, len, fila, filas, hoja; int fmt; char archivo[40]; };
struct hoja { uint32_t p0, filas, c0, ancho; int fmt; char archivo[40]; };
static uint32_t regiones(struct cap *c, struct region *rg, uint32_t maxr, struct hoja *hj, uint32_t maxh, uint32_t *nh)
{
    uint32_t nr = 0, np = (c->n + 255) / 256; *nh = 0;
    uint8_t *usa = (uint8_t *)deco_alloc(np + 1); if (!usa) return 0;
    for (uint32_t p = 0; p < np; p++) { usa[p] = 0; for (uint32_t i = p * 256; i < p * 256 + 256 && i < c->n; i++) if (bit(c->graf, i)) { usa[p] = 1; break; } }
    for (uint32_t p = 0; p < np && nr < maxr && *nh < maxh; ) {
        if (!usa[p]) { p++; continue; }
        uint32_t p1 = p;                                               /* paginas seguidas del mismo banco, 16 como mucho */
        while (p1 + 1 < np && usa[p1 + 1] && p1 + 1 - p < 16 && banco_de(c, (p1 + 1) * 256) == banco_de(c, p * 256)) p1++;
        uint32_t c0 = 256, c1 = 0, n320 = 0, nt = 0;
        for (uint32_t q = p; q <= p1; q++) for (uint32_t k = 0; k < 256 && q * 256 + k < c->n; k++) if (bit(c->graf, q * 256 + k)) { if (k < c0) c0 = k; if (k + 1 > c1) c1 = k + 1; nt++; if (bit(c->g320, q * 256 + k)) n320++; }
        int vale = c1 > c0 && p1 > p;                                  /* una pagina sola no es un dibujo de MARIA */
        for (uint32_t q = p; vale && q <= p1; q++) for (uint32_t k = c0; k < c1; k++) { uint32_t o = q * 256 + k; if (o >= c->n || bit(c->ejec, o) || (c->org[banco_de(c, o)] + (o % c->U) >= 0xFFFA)) { vale = 0; break; } }
        if (vale && nr + (p1 - p + 1) <= maxr) {
            struct hoja *h = &hj[(*nh)++]; h->p0 = p; h->filas = p1 - p + 1; h->c0 = c0; h->ancho = c1 - c0; h->fmt = n320 * 2 > nt ? TEJA_A78H : TEJA_A78;
            struct tx t; dzero(&t, sizeof t); tx_pon(&t, "tiles/paginas_"); tx_hex(&t, p * 256 + c0, 5); tx_pon(&t, ".png"); dcp(h->archivo, t.d ? t.d : "", sizeof h->archivo); tx_libera(&t);
            for (uint32_t q = p; q <= p1; q++) {
                struct region *r = &rg[nr++]; r->off = q * 256 + c0; r->len = c1 - c0; r->fila = p1 - q; r->filas = h->filas; r->hoja = *nh - 1; r->fmt = h->fmt;
                dcp(r->archivo, h->archivo, sizeof r->archivo);
            }
        }
        p = p1 + 1;
    }
    deco_free(usa);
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
    tx_pon(&t, "  30 segundos con la palanca, los botones y Reset a ratos (1.800 cuadros)\n");
    tx_pon(&t, "  y despu\303\251s, explorando por ramas: "); tx_num(&t, c->cuadros_expl); tx_pon(&t, " cuadros en "); tx_num(&t, c->tramos);
    tx_pon(&t, " tramos de 4 s; "); tx_num(&t, c->tramos_nuevos); tx_pon(&t, " dieron c\303\263digo nuevo y de ellos salieron "); tx_num(&t, c->ramas);
    tx_pon(&t, " ramas (partidas guardadas)\n");
    tx_pon(&t, "  instrucciones ejecutadas: "); tx_num(&t, c->nejec); tx_pon(&t, " ("); tx_num(&t, c->ejec_base); tx_pon(&t, " en los 30 segundos y ");
    tx_num(&t, c->nejec - c->ejec_base); tx_pon(&t, " m\303\241s explorando)\n");
    tx_pon(&t, "  bytes de gr\303\241ficos que ley\303\263 MARIA del cartucho: "); tx_num(&t, c->filas); tx_pon(&t, " (en 320A: "); tx_num(&t, c->n320); tx_pon(&t, ")\n\n");
    tx_pon(&t, "lo que se sigui\303\263 sin ejecutarlo:\n");
    tx_pon(&t, "  instrucciones encontradas siguiendo el c\303\263digo: "); tx_num(&t, c->estaticos); tx_c(&t, '\n');
    tx_pon(&t, "  vectores que llevan a c\303\263digo no ejecutado: "); tx_num(&t, c->vectores); tx_c(&t, '\n');
    tx_pon(&t, "  tablas de saltos (jmp (zp) sacado de una tabla, el truco de rts): "); tx_num(&t, c->tablas);
    tx_pon(&t, "; "); tx_num(&t, c->entradas); tx_pon(&t, " entradas en total\n\n");
    tx_pon(&t, "en toda la ROM ("); tx_num(&t, n); tx_pon(&t, " bytes):\n");
    static const char *const NOM[COB_N] = { "c\303\263digo (instrucciones)", "tablas de saltos y vectores", "gr\303\241ficos (PNG editables)", "datos sin saber qu\303\251 son" };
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
    tx_pon(&t, "\nLo que queda como datos son las listas de MARIA (zonas y objetos), los colores, los textos, la m\303\272sica, gr\303\241ficos\n");
    tx_pon(&t, "que no salieron al jugar o c\303\263digo al que no se lleg\303\263. Se monta igual y se puede editar a mano.\n");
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
        tx_pon(&t, "; codigo/banco_"); tx_hex(&t, u, cifras(c)); tx_pon(&t, ".asm: el banco "); tx_num(&t, u); tx_pon(&t, " del cartucho ("); tx_num(&t, fin - ini); tx_pon(&t, " bytes, $");
        tx_hex(&t, ini, 5); tx_pon(&t, "-$"); tx_hex(&t, fin - 1, 5); tx_pon(&t, " sin la cabecera), que el 6502 ve en $"); tx_hex(&t, c->org[u], 4); tx_pon(&t, ".\n");
        tx_pon(&t, "; Hecho por el Deconstructor de SOMA. Lo que se ejecut\303\263 al jugar (y lo que se sigue de ah\303\255) va como instrucciones;\n");
        tx_pon(&t, "; lo dem\303\241s, como datos (db). Las etiquetas (L01_8012) son destinos: banco 1, direcci\303\263n $8012. Las cifras dicen el\n");
        tx_pon(&t, "; tama\303\261o: lda $80 es p\303\241gina cero y lda $0080 absoluto. Los gr\303\241ficos van en tiles/paginas_*.png (una fila por\n");
        tx_pon(&t, "; p\303\241gina de 256 bytes): cada incpng mete una fila. Se puede editar: \302\253Reconstruir\302\273 lo vuelve a montar.\n\n");
        tx_pon(&t, "    rom $"); tx_hex(&t, ini + c->ini, 5); tx_pon(&t, "\n    org $"); tx_hex(&t, c->org[u], 4); tx_pon(&t, "\n\n");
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
                tx_pon(&t, "    incpng \""); tx_pon(&t, rg[ir].archivo); tx_pon(&t, rg[ir].fmt == TEJA_A78H ? "\", a78h, " : "\", a78, "); tx_num(&t, rg[ir].fila); tx_pon(&t, ", "); tx_num(&t, rg[ir].len); tx_c(&t, '\n');
                cob[u * COB_N + COB_GRAF] += rg[ir].len;
                o += rg[ir].len; ir++; continue;
            }
            if (tb) {
                int es_vec = tb->n == 1 && o + 6 >= fin;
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
    "El Deconstructor de SOMA (Atari 7800)\n"
    "=====================================\n\n"
    "Esta carpeta es un juego desmontado. Con ella se vuelve a montar la ROM: en la ficha del juego, \302\253Reconstruir\302\273\n"
    "(o en la Terminal: megadrive reconstruye <juego>). Sin tocar nada, la ROM sale id\303\251ntica a la original.\n\n"
    "juego.txt      los datos del juego (tama\303\261o, si es un SuperGame, la cabecera .a78) y su ficha de la Juegoteca\n"
    "mapa.txt       qu\303\251 hay en cada trozo de la ROM y en qu\303\251 archivo. No lo cambies.\n"
    "codigo/        el programa en ensamblador del 6502, un archivo por banco, con la direcci\303\263n en que se ve; cabecera.asm, los\n"
    "               128 bytes de la cabecera .a78 (si la tiene). Lo que se ejecut\303\263 al jugar va como instrucciones; lo dem\303\241s,\n"
    "               como datos (db). Se puede editar. Directivas: rom, org, db, dw, ds, incpng, incbin.\n"
    "tiles/         paginas_*.png: los gr\303\241ficos que ley\303\263 MARIA. El 7800 guarda cada l\303\255nea de un dibujo en la p\303\241gina de\n"
    "               256 bytes siguiente, as\303\255 que cada hoja tiene una fila por p\303\241gina (arriba, la primera l\303\255nea que se ve) y los\n"
    "               bytes de izquierda a derecha: 4 p\303\255xeles de 2 bits por byte en 4 grises (blanco el 0), o 8 de 1 bit en los que\n"
    "               se leyeron en 320A. Se pueden editar: al montar, cada fila vuelve a su p\303\241gina.\n"
    "fotos/         unas fotos de la pantalla mientras se jugaba (solo para ver).\n"
    "musica/        lo que son\303\263, por escenas, en WAV.\n"
    "cobertura.txt  cu\303\241nto de la ROM es c\303\263digo, tablas, gr\303\241ficos o datos, banco a banco, y c\303\263mo se explor\303\263.\n"
    "vista_previa.png  un vistazo.\n\n"
    "Solo con juegos que tengas derecho a desmontar: los libres, o los tuyos.\n";
static void libera_cap(struct cap *c)
{
    if (c->s) deco_free(c->s);
    if (c->ejec) deco_free(c->ejec);
    if (c->ini_b) deco_free(c->ini_b);
    if (c->graf) deco_free(c->graf);
    if (c->g320) deco_free(c->g320);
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
void deco_a78_suelta(void *cap) { struct cap *c = (struct cap *)cap; if (c) { libera_cap(c); deco_free(c); } }

int deco_a78_deshace(const uint8_t *rom, uint32_t n, const char *nombre, const char *ficha, const struct deco_es *es,
                     struct mfs *m, struct deco_res *r, char *err, uint32_t cap_err, int intento, void **captura)
{
    int cab = a78_cabecera(rom, n); uint32_t ini = cab ? 128u : 0u, tam = n - ini;
    if (n < ini + 2048 || tam > 512u * 1024u) { derr(err, cap_err, "Esta ROM no es de Atari 7800 (o es demasiado grande).", "", ""); return DECO_E_ROM; }
    uint8_t tipo = cab ? rom[54] : 0;
    int sg = (tipo & 2) || tam > 0xC000u;
    if (sg && (tam % 0x4000u || tam < 0x8000u)) { derr(err, cap_err, "Este SuperGame del 7800 no tiene un n\303\272mero entero de bancos de 16 KB.", "", ""); return DECO_E_ROM; }
    struct cap *c = (struct cap *)*captura;
    if (!c) {
        c = (struct cap *)deco_alloc((uint32_t)sizeof *c);
        if (!c) return DECO_E_MEMORIA;
        dzero(c, sizeof *c);
        c->todo = rom; c->todo_n = n; c->rom = rom + ini; c->n = tam; c->ini = ini; c->sg = sg; c->ram4000 = (tipo & 4) != 0;
        c->U = sg || tam >= 0x4000u ? 0x4000u : tam;
        c->nu = (tam + c->U - 1) / c->U; c->sg144 = sg && c->nu == 9;
        c->s = (struct a78 *)deco_alloc((uint32_t)sizeof(struct a78));
        c->ejec = (uint8_t *)deco_alloc(tam / 8 + 1); c->ini_b = (uint8_t *)deco_alloc(tam / 8 + 1); c->graf = (uint8_t *)deco_alloc(tam / 8 + 1); c->g320 = (uint8_t *)deco_alloc(tam / 8 + 1);
        c->cand = (uint32_t (*)[4])deco_alloc(c->nu * 16); c->cuenta = (uint32_t (*)[4])deco_alloc(c->nu * 16);
        c->vb = c->nu / 8 + 1; c->visto = (uint8_t *)deco_alloc(c->vb);
        c->dmap_cap = 4096; c->dmap = (uint32_t *)deco_alloc(c->dmap_cap * 8);
        if (!c->s || !c->ejec || !c->ini_b || !c->graf || !c->g320 || !c->cand || !c->cuenta || !c->visto || !c->dmap) { libera_cap(c); deco_free(c); return DECO_E_MEMORIA; }
        dzero(c->s, sizeof(struct a78)); dzero(c->ejec, tam / 8 + 1); dzero(c->ini_b, tam / 8 + 1); dzero(c->graf, tam / 8 + 1); dzero(c->g320, tam / 8 + 1);
        dzero(c->cand, c->nu * 16); dzero(c->cuenta, c->nu * 16); dzero(c->visto, c->vb); dzero(c->dmap, c->dmap_cap * 8);
        int x = juega(c, es);
        if (x) { if (x == DECO_E_ROM) derr(err, cap_err, "La consola no arranca con esta ROM.", "", ""); libera_cap(c); deco_free(c); return x; }
        pon_orgs(c);
        *captura = c;
    }
    if (es->fase) es->fase(es->ctx, DECO_F_GRAFICOS, 0);
    for (uint32_t i = 0; i < tam; i++) if (bit(c->ejec, i)) r->ejecutado++;
    struct region *rg = (struct region *)deco_alloc(4096 * (uint32_t)sizeof *rg); struct hoja *hj = (struct hoja *)deco_alloc(512 * (uint32_t)sizeof *hj);
    if (!rg || !hj) { if (rg) deco_free(rg); if (hj) deco_free(hj); return DECO_E_MEMORIA; }
    uint32_t nh = 0, nr = intento >= 2 ? 0 : regiones(c, rg, 4096, hj, 512, &nh);
    r->rom_tam = n; r->fondos = c->nfotos;
    int fallo = 0;
    for (uint32_t i = 0; i < nh && !fallo; i++) {                       /* cada hoja: una fila por pagina, la mas alta arriba */
        const struct hoja *h = &hj[i]; uint32_t ppb = h->fmt == TEJA_A78H ? 8 : 4, w = h->ancho * ppb;
        uint32_t *px = (uint32_t *)deco_alloc(w * h->filas * 4);
        if (!px) { fallo = 1; break; }
        for (uint32_t f = 0; f < h->filas; f++) a78_fila_px(h->fmt, c->rom + (h->p0 + h->filas - 1 - f) * 256 + h->c0, h->ancho, px + f * w);
        if (mfs_png(m, h->archivo, px, w, h->filas)) fallo = 1;
        deco_free(px);
        r->graficos++; r->tiles_rom += h->filas;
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
        tx_pon(&mapa_t, "formato: 1\nconsola: a78\nrom: "); tx_num(&mapa_t, n); tx_pon(&mapa_t, "\ncpu: 6502\n");
        struct tx cod; dzero(&cod, sizeof cod);
        if (ini) {                                                     /* la cabecera .a78, como datos */
            struct tx t; dzero(&t, sizeof t);
            tx_pon(&t, "; codigo/cabecera.asm: la cabecera .a78 (128 bytes): la versi\303\263n, \"ATARI7800\", el t\303\255tulo, el tama\303\261o, el tipo de\n");
            tx_pon(&t, "; cartucho (bit 1: SuperGame; bit 2: RAM en $4000), los mandos y la norma de la tele. No es del juego: la usan los emuladores.\n\n    rom $00000\n");
            for (uint32_t o = 0; o < 128; o += 16) dato_linea(&t, rom + o, 16);
            if (mfs_texto(m, "codigo/cabecera.asm", &t)) fallo = 1;
            tx_pon(&cod, "archivo codigo/cabecera.asm\n"); r->codigo_archivos++;
        }
        if (!fallo && hace_codigo(c, rg, nr, m, intento, r, &cod)) fallo = 1;
        tx_pon(&mapa_t, "resumen:");
        uint32_t v[] = { r->codigo_archivos, r->instrucciones, r->datos, r->graficos, r->tiles_rom, r->tiles_vistos, r->tiles_fuera, r->sprites, r->fondos, r->paletas, r->musicas, r->ondas, r->ejecutado, n };
        for (uint32_t i = 0; i < sizeof v / sizeof v[0]; i++) { tx_c(&mapa_t, ' '); tx_num(&mapa_t, v[i]); }
        tx_pon(&mapa_t, "\n# codigo, en este orden\n");
        tx_pon(&mapa_t, cod.d ? cod.d : ""); tx_libera(&cod);
        tx_pon(&mapa_t, "# las hojas de graficos: desde (pagina y columna) filas bytes archivo\n");
        for (uint32_t i = 0; i < nh; i++) { tx_pon(&mapa_t, "hoja "); tx_hex(&mapa_t, ini + hj[i].p0 * 256 + hj[i].c0, 5); tx_c(&mapa_t, ' '); tx_num(&mapa_t, hj[i].filas); tx_c(&mapa_t, ' '); tx_num(&mapa_t, hj[i].ancho); tx_c(&mapa_t, ' '); tx_pon(&mapa_t, hj[i].archivo); tx_c(&mapa_t, '\n'); }
        if (mfs_texto(m, "mapa.txt", &mapa_t)) fallo = 1;
    }
    if (mapa_t.d) tx_libera(&mapa_t);
    if (!fallo) {
        struct tx t; dzero(&t, sizeof t);
        tx_pon(&t, "# juego.txt: hecho por el Deconstructor de SOMA (formato 1)\n");
        tx_pon(&t, "titulo: "); tx_pon(&t, nombre); tx_pon(&t, "\nconsola: Atari 7800\n");
        tx_pon(&t, "tama\303\261o: "); tx_num(&t, n); tx_pon(&t, " bytes\ncrc32: "); tx_hex(&t, deco_crc32(rom, n), 8); tx_pon(&t, "\nsha256: "); tx_sha(&t, rom, n); tx_c(&t, '\n');
        if (cab) { char ti[33]; uint32_t k = 0; for (; k < 32 && rom[17 + k] >= 0x20 && rom[17 + k] < 0x7F; k++) ti[k] = (char)rom[17 + k]; ti[k] = 0; while (k && ti[k - 1] == ' ') ti[--k] = 0;
                   tx_pon(&t, "cabecera: .a78 (128 bytes); t\303\255tulo interno: "); tx_pon(&t, ti); tx_pon(&t, "; tipo $"); tx_hex(&t, tipo, 2); tx_c(&t, '\n'); }
        else tx_pon(&t, "cabecera: no tiene (solo la ROM)\n");
        if (sg) { tx_pon(&t, "cartucho: SuperGame ("); tx_num(&t, c->nu); tx_pon(&t, " bancos de 16 KB: el \303\272ltimo fijo en $C000, los dem\303\241s en $8000"); if (c->ram4000) tx_pon(&t, "; RAM en $4000"); tx_pon(&t, ")\n"); }
        else { tx_pon(&t, "cartucho: sin bancos (desde $"); tx_hex(&t, 0x10000u - tam, 4); tx_pon(&t, " hasta $FFFF)\n"); }
        tx_pon(&t, "\n# c\303\263mo se hizo\njugado: "); tx_num(&t, CUADROS); tx_pon(&t, " cuadros (30 segundos) con la palanca, los botones y Reset a ratos, y ");
        tx_num(&t, c->cuadros_expl); tx_pon(&t, " explorando por ramas ("); tx_num(&t, c->ramas); tx_pon(&t, " partidas guardadas); ver cobertura.txt\n");
        tx_pon(&t, "ejecutado: "); tx_num(&t, r->ejecutado); tx_pon(&t, " bytes de la ROM\ninstrucciones: "); tx_num(&t, r->instrucciones); tx_pon(&t, "\ndatos: "); tx_num(&t, r->datos); tx_pon(&t, " bytes\n");
        tx_pon(&t, "graficos: "); tx_num(&t, r->graficos); tx_pon(&t, " hojas, "); tx_num(&t, r->tiles_rom); tx_pon(&t, " p\303\241ginas ("); tx_num(&t, c->filas); tx_pon(&t, " bytes que ley\303\263 MARIA)\nfotos: "); tx_num(&t, c->nfotos); tx_pon(&t, "\nmusica: "); tx_num(&t, r->musicas); tx_pon(&t, " escenas\n");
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
            uint32_t y = 4;
            for (uint32_t i = 0; i < nh && y + hj[i].filas * 2 < H; i++) {   /* las hojas, a la derecha */
                const struct hoja *h = &hj[i]; uint32_t ppb = h->fmt == TEJA_A78H ? 8 : 4, w = h->ancho * ppb; if (w > 160) w = 160;
                uint32_t fila[2048];
                for (uint32_t f = 0; f < h->filas; f++) {
                    a78_fila_px(h->fmt, c->rom + (h->p0 + h->filas - 1 - f) * 256 + h->c0, h->ancho, fila);
                    for (uint32_t x = 0; x < w / 2 && 240 + x < W; x++) px[(y + f) * W + 240 + x] = fila[x * 2] == 0xFFFFFFFFu ? 0xFF303848u : 0xFF000000u | (~fila[x * 2] & 0xFFFFFF);
                }
                y += h->filas + 4;
            }
            if (mfs_png(m, "vista_previa.png", px, W, H)) fallo = 1;
            if (!intento) { if (r->previa) deco_free(r->previa); r->previa = px; r->prev_w = W; r->prev_h = H; } else deco_free(px);
        }
    }
    deco_free(rg); deco_free(hj);
    if (fallo) { derr(err, cap_err, "Sin memoria para hacer la carpeta.", "", ""); return DECO_E_MEMORIA; }
    return 0;
}
