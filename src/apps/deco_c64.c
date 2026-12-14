/* SOMA_791_DECO_C64: el Commodore 64 en el Deconstructor (ver deco.h). Vale para los cuatro archivos que abre SOMA: .crt (cartucho),
 * .prg (programa), .t64 (cinta) y .d64 (disco). Se juega con el KERNAL del jugador (y su BASIC y sus caracteres, si estan), que da
 * deco_pide_bios ("c64": 8 KB del KERNAL, 8 del BASIC y 4 de los caracteres, seguidos).
 *  1. Se juega 30 segundos (el joystick y el disparo a ratos) y luego por ramas. c64.c avisa de cada instruccion. Lo que ejecuta la
 *     CPU (de la RAM o de un banco del cartucho) se busca en el archivo, como en el Lynx y el 32X: el trozo que coincide queda con su
 *     direccion. Lo que es del KERNAL o del BASIC no es del juego y no se mira; lo que se descomprime no esta tal cual.
 *  2. El codigo: un archivo por cada 64 KB del archivo (codigo/c64_XX.asm), cada trozo con rom y org; el 6510 (el 6502 de la NES);
 *     etiquetas L03_0810 (trozo 3, $0810). Se sigue desde lo ejecutado.
 *  3. Los graficos que pinta el VIC-II, si estan tal cual en el archivo: los sprites (24x21, o 12x21 de 4 colores) y los juegos de
 *     caracteres (1 bit), en PNG editables. Fotos, lo que sono (WAV) y cobertura.txt. */
#include "deco.h"
#include "deco_int.h"
#include "c64.h"

#define CUADROS   1800
#define CADA      6
#define EXPLORA_CUADROS 7200
#define TRAMO     240
#define RAMAS     12
#define QUIETOS   10
#define UNIDAD    0x10000u
#define NADA      0xFFFFFFFFu
#define FOTOS     4
#define SEG_MAX   8192
#define DT_MAX    250
#define HASH      (1u << 18)
#define SPR_MAX   512
#define CAR_MAX   4096

struct seg { uint32_t off, len, ram; };
struct foto { uint32_t *px; int w, h; };
struct cap {
    struct c64 *s; const uint8_t *rom; uint32_t n; uint8_t *copia; int tipo;
    uint8_t *ini_b, *ejec, *cl; uint16_t dt[DT_MAX]; uint32_t ndt;
    uint32_t *hcab, *hsig;
    int32_t mseg[65536]; uint8_t fallo[65536 / 8];
    struct seg *seg; uint32_t nseg;
    uint32_t spr[SPR_MAX]; uint8_t spr_mc[SPR_MAX]; uint32_t nspr;      /* los sprites que se vieron: su sitio en el archivo */
    uint32_t car[CAR_MAX]; uint32_t ncar;                                 /* trozos de 64 bytes (8 caracteres) de los juegos de caracteres */
    struct foto foto[FOTOS]; uint32_t nfotos;
    int16_t *wav; uint32_t nwav, capwav;
    uint32_t nejec, ejec_base, cuadros_expl, tramos, tramos_nuevos, ramas, sin_trozo, estaticos;
    uint8_t sinv[65536 / 8];
};
static int bit(const uint8_t *m, uint32_t i) { return m[i >> 3] >> (i & 7) & 1; }
static void pon_bit(uint8_t *m, uint32_t i) { m[i >> 3] |= (uint8_t)(1u << (i & 7)); }
static void quita_bit(uint8_t *m, uint32_t i) { m[i >> 3] &= (uint8_t)~(1u << (i & 7)); }
static uint32_t h4(const uint8_t *p) { return ((uint32_t)p[0] << 24 ^ (uint32_t)p[1] << 16 ^ (uint32_t)p[2] << 8 ^ p[3]) * 2654435761u >> 14; }
static int trivial(const uint8_t *b, uint32_t n) { for (uint32_t i = 1; i < n; i++) if (b[i] != b[0]) return 0; return 1; }

/* el tipo de archivo (como c64_tipo_de, sin la ruta: lo que no es cartucho, cinta ni disco es un .prg) */
static int tipo_de(const uint8_t *d, uint32_t n)
{
    static const char F[] = "C64 CARTRIDGE";
    if (n >= 0x40) { int k = 0; while (F[k] && d[k] == (uint8_t)F[k]) k++; if (!F[k]) return C64_CRT; }
    if (n >= 0x60 && d[0] == 'C' && d[1] == '6' && d[2] == '4' && (d[3] == ' ' || d[3] == 'S')) return C64_T64;
    if (n == 174848 || n == 175531 || n == 196608 || n == 197376) return C64_D64;
    return n >= 3 && n <= 65536 + 2 ? C64_PRG : 0;
}
const char *deco_c64_ext(const uint8_t *d, uint32_t n) { int t = tipo_de(d, n); return t == C64_CRT ? "crt" : t == C64_T64 ? "t64" : t == C64_D64 ? "d64" : "prg"; }

/* ---------------------------------------------------------------- de donde sale cada instruccion */
static int ve(const struct cap *c, uint32_t a) { return a < 0x10000 ? c64_vista(c->s, (uint16_t)a) : -1; }
static int seg_vale(const struct cap *c, int32_t s, uint32_t a)
{
    if (s < 0) return 0;
    const struct seg *g = &c->seg[s];
    uint32_t d = a - g->ram;
    return d < g->len && ve(c, a) == c->rom[g->off + d];
}
static int32_t busca_trozo(struct cap *c, uint32_t a)
{
    uint8_t b[16]; uint32_t lim = 0;
    while (lim < 16) { int v = ve(c, a + lim); if (v < 0) break; b[lim++] = (uint8_t)v; }
    if (lim < 4 || trivial(b, lim) || bit(c->fallo, a)) return -1;
    uint32_t mejor = NADA, vistos = 0;
    for (uint32_t p = c->hcab[h4(b)]; p && vistos < 4096; p = c->hsig[p - 1], vistos++) {
        uint32_t o = p - 1;
        if (o + lim > c->n) continue;
        uint32_t k = 0; while (k < lim && c->rom[o + k] == b[k]) k++;
        if (k < lim) continue;
        int conocido = 0;
        for (uint32_t i = 0; i < c->nseg && !conocido; i++) if (c->seg[i].ram - c->seg[i].off == a - o) conocido = 1;
        if (mejor == NADA || conocido) mejor = o;
        if (conocido) break;
    }
    if (mejor == NADA) { pon_bit(c->fallo, a); return -1; }
    uint32_t lo = mejor, ra = a, hi = mejor, rb = a;
    while (lo > 0 && ra > 0 && ve(c, ra - 1) == c->rom[lo - 1]) { lo--; ra--; }
    while (hi < c->n && rb < 0x10000 && ve(c, rb) == c->rom[hi]) { hi++; rb++; }
    for (uint32_t i = 0; i < c->nseg; i++) {
        struct seg *g = &c->seg[i];
        if (g->ram - g->off == ra - lo && g->off <= lo && g->off + g->len >= hi) { for (uint32_t x = ra; x < rb; x++) c->mseg[x] = (int32_t)i; return (int32_t)i; }
    }
    if (c->nseg >= SEG_MAX) return -1;
    struct seg *g = &c->seg[c->nseg]; g->off = lo; g->len = hi - lo; g->ram = ra;
    for (uint32_t x = ra; x < rb; x++) c->mseg[x] = (int32_t)c->nseg;
    return (int32_t)c->nseg++;
}
static void traza(void *ctx, uint16_t pc)
{
    struct cap *c = (struct cap *)ctx;
    if (ve(c, pc) < 0) return;                                          /* el KERNAL, el BASIC o la E/S: no son del juego */
    int32_t s = c->mseg[pc];
    if (!seg_vale(c, s, pc)) { s = busca_trozo(c, pc); if (s < 0) { if (!bit(c->sinv, pc)) { pon_bit(c->sinv, pc); c->sin_trozo++; } return; } }
    uint32_t off = c->seg[s].off + (pc - c->seg[s].ram);
    if (c->cl[off]) return;
    uint16_t delta = (uint16_t)(pc - off); uint32_t i = 0;
    while (i < c->ndt && c->dt[i] != delta) i++;
    if (i == c->ndt) { if (c->ndt >= DT_MAX) return; c->dt[c->ndt++] = delta; }
    c->cl[off] = (uint8_t)(i + 1); pon_bit(c->ini_b, off); c->nejec++;
    char t[64]; uint16_t de; int fl;
    int l = m65_dis(c->rom + off, c->n - off, pc, t, sizeof t, 0, 0, &de, &fl); if (l < 1) l = 1;
    for (int k = 0; k < l && off + (uint32_t)k < c->n; k++) pon_bit(c->ejec, off + (uint32_t)k);
}
/* el VIC: los sprites encendidos y el juego de caracteres, buscados en el archivo */
static uint32_t busca_igual(const struct cap *c, const uint8_t *b, uint32_t n)
{
    if (trivial(b, n)) return NADA;
    uint32_t vistos = 0;
    for (uint32_t p = c->hcab[h4(b)]; p && vistos < 4096; p = c->hsig[p - 1], vistos++) {
        uint32_t o = p - 1; if (o + n > c->n) continue;
        uint32_t k = 0; while (k < n && c->rom[o + k] == b[k]) k++;
        if (k == n) return o;
    }
    return NADA;
}
static void mira_video(struct cap *c)
{
    const struct c64 *m = c->s;
    uint32_t banco = (uint32_t)(3 - ((m->cia[1].pra | (uint8_t)~m->cia[1].ddra) & 3)) * 0x4000u;
    uint32_t pant = banco + (uint32_t)((m->vic[0x18] >> 4) & 15) * 0x400u;
    for (int i = 0; i < 8; i++) {
        if (!(m->vic[0x15] >> i & 1)) continue;
        uint32_t a = banco + (uint32_t)m->ram[(pant + 0x3F8 + (uint32_t)i) & 0xFFFF] * 64u;
        if ((a & 0x7000) == 0x1000 && !(banco & 0x4000)) continue;       /* ahi el VIC ve la ROM de caracteres */
        uint32_t o = busca_igual(c, m->ram + (a & 0xFFFF), 63);
        if (o == NADA) continue;
        uint32_t k = 0; while (k < c->nspr && c->spr[k] != o) k++;
        if (k == c->nspr && c->nspr < SPR_MAX) { c->spr[c->nspr] = o; c->spr_mc[c->nspr] = (uint8_t)(m->vic[0x1C] >> i & 1); c->nspr++; }
    }
    uint32_t cb = banco + (uint32_t)((m->vic[0x18] >> 1) & 7) * 0x800u;
    if ((cb & 0x7000) == 0x1000 && !(banco & 0x4000)) return;
    for (uint32_t t = 0; t < 2048; t += 64) {
        uint32_t o = busca_igual(c, m->ram + ((cb + t) & 0xFFFF), 64);
        if (o == NADA) continue;
        uint32_t k = 0; while (k < c->ncar && c->car[k] != o) k++;
        if (k == c->ncar && c->ncar < CAR_MAX) c->car[c->ncar++] = o;
    }
}

/* ---------------------------------------------------------------- jugar */
static uint8_t mando(uint32_t f)
{
    if (f < 200) return 0;
    uint32_t k = f - 200; uint8_t b = 0;
    uint32_t m = (k / 30) % 8; b |= (uint8_t)(m < 3 ? C64_DCHA : m == 3 ? C64_ARRIBA : m == 4 ? C64_IZQ : m == 5 ? C64_ABAJO : 0);
    if (m >= 6 && k % 20 < 4) b |= C64_FUEGO;                          /* el disparo, quieto (con una direccion, solo explorando) */
    return b;
}
static void foto(struct cap *c)
{
    if (c->nfotos >= FOTOS) return;
    int w = C64_ANCHO, h = C64_ALTO;
    uint32_t *px = (uint32_t *)deco_alloc((uint32_t)(w * h) * 4); if (!px) return;
    for (int i = 0; i < w * h; i++) px[i] = 0xFF000000u | c->s->pantalla[i];
    c->foto[c->nfotos].px = px; c->foto[c->nfotos].w = w; c->foto[c->nfotos].h = h; c->nfotos++;
}
static void sonido(struct cap *c)
{
    int16_t tmp[4096];
    for (;;) {
        int k = c64_saca(c->s, tmp, 2048); if (k <= 0) break;
        if (c->nwav + (uint32_t)k > c->capwav) {
            uint32_t nc = c->capwav ? c->capwav * 2 : 44100 * 4; while (nc < c->nwav + (uint32_t)k) nc *= 2;
            int16_t *w = (int16_t *)deco_alloc(nc * 4); if (!w) return;
            if (c->wav) { dmov(w, c->wav, c->nwav * 4); deco_free(c->wav); }
            c->wav = w; c->capwav = nc;
        }
        dmov(c->wav + c->nwav * 2, tmp, (uint32_t)k * 4); c->nwav += (uint32_t)k;
    }
}
static uint32_t azar(uint32_t *s) { uint32_t x = *s; x ^= x << 13; x ^= x >> 17; x ^= x << 5; return *s = x ? x : 0x2545F491u; }
static const uint8_t COMBOS[] = { 0, C64_FUEGO, C64_ARRIBA, C64_ABAJO, C64_IZQ, C64_DCHA, C64_DCHA | C64_FUEGO, C64_IZQ | C64_FUEGO, C64_ARRIBA | C64_FUEGO, C64_FUEGO, C64_DCHA };
static int explora(struct cap *c, const struct deco_es *es)
{
    struct c64 *s = c->s;
    uint32_t tam = c64_estado_tam();
    uint8_t *est[RAMAS]; uint32_t pts[RAMAS], usos[RAMAS]; int k_n = 0;
    est[0] = (uint8_t *)deco_alloc(tam); uint8_t *hall = (uint8_t *)deco_alloc(tam);
    if (!est[0] || !hall) { if (est[0]) deco_free(est[0]); if (hall) deco_free(hall); return 0; }
    if (!c64_estado_guarda(s, est[0], tam)) { deco_free(est[0]); deco_free(hall); return 0; }
    pts[0] = 1; usos[0] = 0; k_n = 1;
    int ult = 0;
    uint32_t sem = 0x9E3779B9u ^ c->n ^ (uint32_t)c->rom[c->n / 2] << 8, quietos = 0;
    int16_t tmp[2048];
    while (c->cuadros_expl + TRAMO <= EXPLORA_CUADROS && quietos < QUIETOS) {
        if (es->cancela && es->cancela(es->ctx)) { for (int i = 0; i < k_n; i++) deco_free(est[i]); deco_free(hall); return DECO_E_CANCELA; }
        if (es->fase) es->fase(es->ctx, DECO_F_JUEGA, (int)((CUADROS + c->cuadros_expl) * 100 / (CUADROS + EXPLORA_CUADROS)));
        int k = 0;
        for (int i = 1; i < k_n; i++) if ((uint64_t)pts[i] * (usos[k] + 1) > (uint64_t)pts[k] * (usos[i] + 1)) k = i;
        if (c->tramos & 1) k = ult;
        if (c64_estado_carga(s, est[k], tam)) break;
        usos[k]++;
        uint32_t antes = c->nejec, visto = c->nejec, dura = 0; uint8_t bot = 0; int hay = 0;
        for (uint32_t f = 0; f < TRAMO; f++) {
            if (!dura) { uint32_t r = azar(&sem); dura = 4 + r % 28; bot = COMBOS[(r >> 8) % sizeof COMBOS]; }
            dura--;
            s->pad[0] = bot; c64_cuadro(s);
            while (c64_saca(s, tmp, 1024) > 0) { }
            if ((c->cuadros_expl + f) % 12 == 0) mira_video(c);
            if (c->nejec != visto) { visto = c->nejec; hay = c64_estado_guarda(s, hall, tam) != 0; }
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
static int juega(struct cap *c, const struct deco_es *es, const uint8_t *bios, uint32_t bn)
{
    struct c64 *s = c->s;
    c->copia = (uint8_t *)deco_alloc(c->n); if (!c->copia) return DECO_E_MEMORIA;
    dmov(c->copia, c->rom, c->n);
    static const char *const RUTA[5] = { "x", "x.prg", "x.t64", "x.d64", "x.crt" };
    if (c64_carga(s, c->copia, c->n, bios, bn >= 16384 ? bios + 8192 : 0, bn >= 20480 ? bios + 16384 : 0, RUTA[c->tipo])) return DECO_E_ROM;
    c64_pon_salida(s, 44100);
    s->deco_traza = traza; s->deco_ctx = c;
    for (uint32_t f = 0; f < CUADROS; f++) {
        if (es->cancela && es->cancela(es->ctx)) return DECO_E_CANCELA;
        if (es->fase && f % 60 == 0) es->fase(es->ctx, DECO_F_JUEGA, (int)(f * 100 / (CUADROS + EXPLORA_CUADROS)));
        s->pad[0] = mando(f); c64_cuadro(s);
        if (f == 400 || f == 800 || f == 1200 || f == 1790) foto(c);
        if (f % CADA == 0) mira_video(c);
        sonido(c);
    }
    c->ejec_base = c->nejec;
    int x = explora(c, es);
    s->deco_traza = 0;
    return x;
}

/* ---------------------------------------------------------------- los trozos */
struct trozo { uint32_t off, len; uint8_t dt; };
static uint32_t pon_trozos(const struct cap *c, struct trozo *t, uint32_t max)
{
    uint32_t nt = 0;
    for (uint32_t o = 0; o < c->n; o++) {
        if (!c->cl[o]) continue;
        uint8_t d = (uint8_t)(c->cl[o] - 1);
        if (nt && t[nt - 1].dt == d) continue;
        if (nt) t[nt - 1].len = o - t[nt - 1].off;
        if (nt >= max) break;
        t[nt].off = o; t[nt].dt = d; t[nt].len = 0; nt++;
    }
    if (nt) t[nt - 1].len = c->n - t[nt - 1].off;
    for (uint32_t i = 0; i < nt; i++) {                                  /* hasta 2 KB despues de su ultima instruccion, y sin pasar de $FFFF */
        uint32_t ult = t[i].off;
        for (uint32_t o = t[i].off; o < t[i].off + t[i].len; o++) if (c->cl[o]) ult = o;
        uint32_t lim = ult + 0x800; if (t[i].off + t[i].len > lim) t[i].len = lim - t[i].off;
        uint32_t org = (uint16_t)(t[i].off + c->dt[t[i].dt]);
        if (org + t[i].len > 0x10000) t[i].len = 0x10000 - org;
    }
    return nt;
}
static int32_t trozo_de(const struct trozo *t, uint32_t nt, uint32_t o)
{
    uint32_t a = 0, b = nt;
    while (a < b) { uint32_t m = (a + b) / 2; if (t[m].off + t[m].len <= o) a = m + 1; else b = m; }
    return a < nt && t[a].off <= o ? (int32_t)a : -1;
}
static uint16_t dir_de(const struct cap *c, const struct trozo *t, uint32_t o) { return (uint16_t)(o + c->dt[t->dt]); }
static uint32_t en_trozo(const struct cap *c, const struct trozo *t, uint16_t a) { uint32_t d = (uint16_t)(a - dir_de(c, t, t->off)); return d < t->len ? t->off + d : NADA; }

/* ---------------------------------------------------------------- seguir el codigo */
static int instr_ok(const struct cap *c, const struct trozo *t, uint32_t o, uint32_t fin, uint16_t *de, int *fl)
{
    if (o >= fin) return 0;
    uint16_t pc = dir_de(c, t, o); char x[64]; uint8_t b[8]; const char *e = 0;
    int l = m65_dis(c->rom + o, fin - o, pc, x, sizeof x, 0, 0, de, fl);
    if (!l) return 0;
    int k = m65_ensambla(x, pc, 0, 0, b, &e);
    if (k != l) return 0;
    for (int i = 0; i < l; i++) if (b[i] != c->rom[o + (uint32_t)i]) return 0;
    return l;
}
struct mc { struct cap *c; const struct trozo *t; uint32_t nt; uint8_t *codigo, *dentro, *etiq, *en_rg, *mirado; uint32_t *pila, np, cap, pasos; };
static void empuja(struct mc *q, uint32_t o) { if (q->np < q->cap && o < q->c->n && !bit(q->mirado, o)) q->pila[q->np++] = o; }
static void traza_cod(struct mc *q, uint32_t o)
{
    struct cap *c = q->c;
    int32_t ti = trozo_de(q->t, q->nt, o); if (ti < 0) return;
    const struct trozo *t = &q->t[ti]; uint32_t fin = t->off + t->len, arch = (o / UNIDAD + 1) * UNIDAD; if (fin > arch) fin = arch;
    for (int k = 0; k < 4096 && q->pasos < 4000000; k++, q->pasos++) {
        if (o >= fin || bit(q->dentro, o) || bit(q->en_rg, o) || (k && bit(q->mirado, o))) break;
        uint16_t de = 0; int fl = 0;
        int l = instr_ok(c, t, o, fin, &de, &fl);
        if (!l) break;
        int choca = 0; for (int x = 0; x < l; x++) if (bit(q->en_rg, o + (uint32_t)x) || (x && bit(q->codigo, o + (uint32_t)x))) choca = 1;
        if (choca) break;
        if (c->rom[o] == 0x00 && !bit(c->ini_b, o)) break;            /* brk: casi siempre son datos */
        if (!bit(q->codigo, o) && !bit(c->ini_b, o)) c->estaticos++;
        pon_bit(q->codigo, o); pon_bit(q->mirado, o);
        for (int x = 1; x < l; x++) pon_bit(q->dentro, o + (uint32_t)x);
        if (fl == DECO_FL_SALTO || fl == DECO_FL_SI || fl == DECO_FL_LLAMA) { uint32_t d = en_trozo(c, t, de); if (d != NADA) { pon_bit(q->etiq, d); empuja(q, d); } }
        if (fl == DECO_FL_SALTO || fl == DECO_FL_FIN) break;
        o += (uint32_t)l;
    }
}
enum { RG_SPR = 1, RG_CAR };
struct region { uint32_t off, len, n; int tipo, mc; char archivo[40]; };
static void marca_codigo(struct cap *c, const struct trozo *t, uint32_t nt, const struct region *rg, uint32_t nr, uint8_t *codigo, uint8_t *etiq)
{
    uint32_t nb = c->n / 8 + 1;
    struct mc q; dzero(&q, sizeof q); q.c = c; q.t = t; q.nt = nt; q.codigo = codigo; q.dentro = codigo + nb; q.etiq = etiq; q.cap = 65536;
    q.en_rg = (uint8_t *)deco_alloc(nb); q.mirado = (uint8_t *)deco_alloc(nb); q.pila = (uint32_t *)deco_alloc(q.cap * 4);
    c->estaticos = 0;
    if (q.en_rg && q.mirado && q.pila) {
        dzero(q.en_rg, nb); dzero(q.mirado, nb);
        for (uint32_t i = 0; i < nr; i++) for (uint32_t k = 0; k < rg[i].len; k++) pon_bit(q.en_rg, rg[i].off + k);
        for (uint32_t o = 0; o < c->n; o++) if (bit(c->ini_b, o) && !bit(q.en_rg, o) && !bit(q.mirado, o) && trozo_de(t, nt, o) >= 0) {
            traza_cod(&q, o); while (q.np) { uint32_t x = q.pila[--q.np]; if (!bit(q.mirado, x)) traza_cod(&q, x); } }
    }
    if (q.pila) deco_free(q.pila);
    if (q.en_rg) deco_free(q.en_rg);
    if (q.mirado) deco_free(q.mirado);
}

/* ---------------------------------------------------------------- los graficos */
static int ejecutado(const struct cap *c, uint32_t off, uint32_t len) { for (uint32_t i = 0; i < len; i++) if (off + i < c->n && bit(c->ejec, off + i)) return 1; return 0; }
static int solapa(const struct region *rg, uint32_t nr, uint32_t off, uint32_t len) { for (uint32_t i = 0; i < nr; i++) if (off < rg[i].off + rg[i].len && rg[i].off < off + len) return 1; return 0; }
static void ordena_u(uint32_t *v, uint32_t n) { for (uint32_t a = 1; a < n; a++) { uint32_t x = v[a], b = a; while (b > 0 && v[b - 1] > x) { v[b] = v[b - 1]; b--; } v[b] = x; } }
static uint32_t busca_regiones(struct cap *c, struct region *rg, uint32_t maxr)
{
    uint32_t nr = 0;
    /* los sprites: los que estan seguidos (cada 64 bytes) y son del mismo tipo van en un PNG */
    uint32_t idx[SPR_MAX]; for (uint32_t i = 0; i < c->nspr; i++) idx[i] = c->spr[i] << 1 | c->spr_mc[i];
    ordena_u(idx, c->nspr);
    for (uint32_t i = 0; i < c->nspr && nr < maxr; ) {
        uint32_t o = idx[i] >> 1, mc = idx[i] & 1, k = 1, j = i + 1;
        if (ejecutado(c, o, 63) || solapa(rg, nr, o, 63) || o / UNIDAD != (o + 62) / UNIDAD) { i++; continue; }
        while (j < c->nspr && (idx[j] >> 1) == o + k * 64 && (idx[j] & 1) == mc && !ejecutado(c, o + k * 64 - 1, 64) && o / UNIDAD == (o + k * 64 + 62) / UNIDAD && k < 32) { k++; j++; }
        struct region *r = &rg[nr++]; r->off = o; r->n = k; r->len = (k - 1) * 64 + 63; r->tipo = RG_SPR; r->mc = (int)mc;
        struct tx t; dzero(&t, sizeof t); tx_pon(&t, "tiles/sprites_"); tx_hex(&t, o, 5); tx_pon(&t, ".png"); dcp(r->archivo, t.d ? t.d : "", sizeof r->archivo); tx_libera(&t);
        i = j;
    }
    /* los caracteres: trozos de 64 bytes seguidos */
    ordena_u(c->car, c->ncar);
    for (uint32_t i = 0; i < c->ncar && nr < maxr; ) {
        uint32_t o = c->car[i], fin = o + 64, j = i + 1;
        while (j < c->ncar && c->car[j] == fin && fin / UNIDAD == (fin + 63) / UNIDAD) { fin += 64; j++; }
        if (o / UNIDAD != (fin - 1) / UNIDAD) { i = j; continue; }
        /* sin lo que se ejecuta ni lo que ya es otra region */
        uint32_t a = o; while (a < fin && (ejecutado(c, a, 8) || solapa(rg, nr, a, 8))) a += 8;
        uint32_t b = a; while (b < fin && !ejecutado(c, b, 8) && !solapa(rg, nr, b, 8)) b += 8;
        if (b - a >= 64) {
            struct region *r = &rg[nr++]; r->off = a; r->len = b - a; r->n = (b - a) / 8; r->tipo = RG_CAR;
            struct tx t; dzero(&t, sizeof t); tx_pon(&t, "tiles/caracteres_"); tx_hex(&t, a, 5); tx_pon(&t, ".png"); dcp(r->archivo, t.d ? t.d : "", sizeof r->archivo); tx_libera(&t);
        }
        i = j;
    }
    for (uint32_t a = 1; a < nr; a++) { struct region x = rg[a]; uint32_t b = a; while (b > 0 && rg[b - 1].off > x.off) { rg[b] = rg[b - 1]; b--; } rg[b] = x; }
    return nr;
}
/* SOMA_791: los sprites en PNG: uno al lado de otro (24x21); los de 4 colores, con cada punto doble */
uint32_t c64_spr_gris(int mc, int v) { static const uint32_t G2[2] = { 0xFFFFFFFFu, 0xFF000000u }, G4[4] = { 0xFFFFFFFFu, 0xFFAAAAAAu, 0xFF555555u, 0xFF000000u }; return mc ? G4[v & 3] : G2[v & 1]; }
void c64_spr_png(const uint8_t *d, int mc, uint32_t *px, uint32_t w, uint32_t x0)
{
    for (uint32_t y = 0; y < 21; y++) for (uint32_t x = 0; x < 24; x++) {
        uint8_t b = d[y * 3 + x / 8]; int v;
        if (mc) { uint32_t p = (x / 2) & 3; v = b >> (6 - 2 * p) & 3; } else v = b >> (7 - (x & 7)) & 1;
        px[y * w + x0 + x] = c64_spr_gris(mc, v);
    }
}
void c64_spr_bytes(const uint32_t *px, uint32_t w, uint32_t x0, int mc, uint8_t *d)
{
    uint32_t col[4]; int nc = mc ? 4 : 2; for (int i = 0; i < nc; i++) col[i] = c64_spr_gris(mc, i);
    for (uint32_t y = 0; y < 21; y++) for (uint32_t k = 0; k < 3; k++) {
        uint8_t b = 0;
        if (mc) for (int p = 0; p < 4; p++) b = (uint8_t)(b | color_cerca(px[y * w + x0 + k * 8 + (uint32_t)p * 2], col, 4) << (6 - 2 * p));
        else for (int p = 0; p < 8; p++) b = (uint8_t)(b | color_cerca(px[y * w + x0 + k * 8 + (uint32_t)p], col, 2) << (7 - p));
        d[y * 3 + k] = b;
    }
}

/* ---------------------------------------------------------------- el codigo */
struct gen { struct cap *c; const struct trozo *t; uint32_t ti; const uint8_t *etiq; int intento; char nom[24]; };
static void nombre_etiq(char *o, uint32_t ti, uint16_t a)
{
    struct tx t; dzero(&t, sizeof t);
    tx_c(&t, 'L'); tx_hex(&t, ti, ti > 0xFF ? 3 : 2); tx_c(&t, '_'); tx_hex(&t, a, 4);
    dcp(o, t.d ? t.d : "L", 24); tx_libera(&t);
}
static const char *etiqueta(void *ctx, uint16_t d)
{
    struct gen *gn = (struct gen *)ctx;
    if (gn->intento || !gn->t) return 0;
    uint32_t o = en_trozo(gn->c, gn->t, d);
    if (o == NADA || !bit(gn->etiq, o)) return 0;
    nombre_etiq(gn->nom, gn->ti, d);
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
static const char *const TIPO[5] = { "", "programa (.prg)", "cinta (.t64)", "disco (.d64)", "cartucho (.crt)" };
static int cobertura(struct cap *c, struct mfs *m, const uint32_t *cob, uint32_t nu, const struct trozo *t, uint32_t nt)
{
    struct tx x; dzero(&x, sizeof x);
    uint32_t tot[COB_N] = { 0 }, ej = 0, n = c->n;
    for (uint32_t u = 0; u < nu; u++) for (int k = 0; k < COB_N; k++) tot[k] += cob[u * COB_N + k];
    for (uint32_t i = 0; i < n; i++) if (bit(c->ejec, i)) ej++;
    tx_pon(&x, "# cobertura.txt: cu\303\241nto del archivo ha entendido el Deconstructor de SOMA\n\n");
    tx_pon(&x, "c\303\263mo se jug\303\263:\n  30 segundos con el joystick y el disparo a ratos (1.800 cuadros)\n");
    tx_pon(&x, "  y despu\303\251s, explorando por ramas: "); tx_num(&x, c->cuadros_expl); tx_pon(&x, " cuadros en "); tx_num(&x, c->tramos);
    tx_pon(&x, " tramos de 4 s; "); tx_num(&x, c->tramos_nuevos); tx_pon(&x, " dieron c\303\263digo nuevo y de ellos salieron "); tx_num(&x, c->ramas);
    tx_pon(&x, " ramas (partidas guardadas)\n");
    tx_pon(&x, "  instrucciones ejecutadas que salen del archivo: "); tx_num(&x, c->nejec); tx_pon(&x, " ("); tx_num(&x, c->ejec_base); tx_pon(&x, " en los 30 segundos)\n");
    tx_pon(&x, "  direcciones ejecutadas con algo que no est\303\241 tal cual en el archivo (descomprimido o hecho en la RAM): "); tx_num(&x, c->sin_trozo); tx_pon(&x, "\n\n");
    tx_pon(&x, "lo que se sigui\303\263 sin ejecutarlo:\n  instrucciones encontradas siguiendo el c\303\263digo: "); tx_num(&x, c->estaticos); tx_pon(&x, "\n\n");
    tx_pon(&x, "en todo el archivo ("); tx_num(&x, n); tx_pon(&x, " bytes, "); tx_pon(&x, TIPO[c->tipo]); tx_pon(&x, "):\n");
    static const char *const NOM[COB_N] = { "c\303\263digo (instrucciones)", "gr\303\241ficos (PNG editables)", "datos sin saber qu\303\251 son" };
    for (int k = 0; k < COB_N; k++) { tx_pon(&x, "  "); pct(&x, tot[k], n); tx_c(&x, ' '); tx_pon(&x, NOM[k]); tx_pon(&x, " ("); tx_num(&x, tot[k]); tx_pon(&x, " bytes)\n"); }
    tx_pon(&x, "  "); pct(&x, ej, n); tx_pon(&x, " se ejecut\303\263 al jugar\n\n");
    tx_pon(&x, "los trozos (d\303\263nde empiezan en el archivo, cu\303\241ntos bytes y en qu\303\251 direcci\303\263n los ve la CPU):\n");
    for (uint32_t i = 0; i < nt; i++) {
        tx_pon(&x, "  L"); tx_hex(&x, i, i > 0xFF ? 3 : 2); tx_pon(&x, ": $"); tx_hex(&x, t[i].off, 5); tx_c(&x, ' '); tx_num(&x, t[i].len); tx_pon(&x, " bytes en $"); tx_hex(&x, dir_de(c, &t[i], t[i].off), 4);
        uint32_t e = 0; for (uint32_t k = 0; k < t[i].len; k++) if (bit(c->ejec, t[i].off + k)) e++;
        tx_pon(&x, ", ejecutado"); pct(&x, e, t[i].len); tx_c(&x, '\n');
    }
    return mfs_texto(m, "cobertura.txt", &x) ? -1 : 0;
}
static int hace_codigo(struct cap *c, const struct trozo *t, uint32_t nt, const struct region *rg, uint32_t nr, struct mfs *m, int intento, struct deco_res *r, struct tx *mapa)
{
    uint32_t nb = c->n / 8 + 1, nu = (c->n + UNIDAD - 1) / UNIDAD;
    uint8_t *codigo = (uint8_t *)deco_alloc(nb * 2), *etiq = (uint8_t *)deco_alloc(nb);
    uint32_t *cob = (uint32_t *)deco_alloc(nu * COB_N * 4);
    if (!codigo || !etiq || !cob) { if (codigo) deco_free(codigo); if (etiq) deco_free(etiq); if (cob) deco_free(cob); return DECO_E_MEMORIA; }
    dzero(codigo, nb * 2); dzero(etiq, nb); dzero(cob, nu * COB_N * 4);
    if (intento < 2) marca_codigo(c, t, nt, rg, nr, codigo, etiq);
    for (uint32_t o = 0; o < c->n; o++) if (bit(etiq, o) && !bit(codigo, o)) quita_bit(etiq, o);
    struct gen gn; dzero(&gn, sizeof gn); gn.c = c; gn.etiq = etiq; gn.intento = intento;
    uint32_t ir = 0;
    for (uint32_t u = 0; u < nu; u++) {
        uint32_t ini = u * UNIDAD, fin = ini + UNIDAD > c->n ? c->n : ini + UNIDAD;
        struct tx x; dzero(&x, sizeof x);
        tx_pon(&x, "; codigo/c64_"); tx_hex(&x, u, 2); tx_pon(&x, ".asm: el archivo de $"); tx_hex(&x, ini, 5); tx_pon(&x, " a $"); tx_hex(&x, fin - 1, 5);
        tx_pon(&x, " ("); tx_pon(&x, TIPO[c->tipo]); tx_pon(&x, ").\n; Hecho por el Deconstructor de SOMA. Cada trozo que la CPU ejecut\303\263 desde la RAM o desde el cartucho lleva su\n");
        tx_pon(&x, "; direcci\303\263n (org); lo que se ejecut\303\263 (y lo que se sigue de ah\303\255) va como instrucciones del 6510; lo dem\303\241s, como datos (db).\n");
        tx_pon(&x, "; Las etiquetas (L03_0810) son destinos: trozo 3, $0810. Se puede editar: \302\253Reconstruir\302\273 lo monta.\n\n");
        tx_pon(&x, "    rom $"); tx_hex(&x, ini, 5); tx_c(&x, '\n');
        if (u == 0) tx_pon(&x, c->tipo == C64_PRG ? "; los dos primeros bytes: la direcci\303\263n donde se carga\n" : c->tipo == C64_CRT ? "; la cabecera del .crt (64 bytes) y, antes de cada banco, la de su CHIP (16)\n" : c->tipo == C64_T64 ? "; la cabecera de la cinta y su directorio\n" : "; el disco: sectores de 256 bytes (los dos primeros de cada uno dicen el siguiente)\n");
        uint8_t pend[16]; uint32_t np = 0; int32_t tact = -2;
        while (ir < nr && rg[ir].off + rg[ir].len <= ini) ir++;
        for (uint32_t o = ini; o < fin; ) {
            int32_t ti = trozo_de(t, nt, o);
            if (ti != tact) {
                if (np) { dato_linea(&x, pend, np); r->datos += np; cob[u * COB_N + COB_DATOS] += np; np = 0; }
                if (ti >= 0) {
                    tx_pon(&x, "\n; el trozo L"); tx_hex(&x, (uint32_t)ti, ti > 0xFF ? 3 : 2); tx_pon(&x, ": la CPU lo ve en $"); tx_hex(&x, dir_de(c, &t[ti], t[ti].off), 4);
                    tx_pon(&x, "\n    rom $"); tx_hex(&x, o, 5); tx_pon(&x, "\n    org $"); tx_hex(&x, dir_de(c, &t[ti], o), 4); tx_c(&x, '\n');
                } else if (tact >= 0) tx_pon(&x, "\n; (fuera de los trozos)\n");
                tact = ti;
            }
            uint32_t tfin = ti >= 0 ? t[ti].off + t[ti].len : fin; if (tfin > fin) tfin = fin;
            int en_rg = ir < nr && rg[ir].off == o;
            uint32_t sig = ir < nr && rg[ir].off < tfin ? rg[ir].off : tfin;
            if (ti < 0) for (uint32_t k = 0; k < nt; k++) if (t[k].off > o && t[k].off < sig) sig = t[k].off;
            int l = 0; uint16_t de; int fl;
            if (ti >= 0 && !en_rg && bit(codigo, o)) l = instr_ok(c, &t[ti], o, sig, &de, &fl);
            int lab = !intento && ti >= 0 && !en_rg && l && bit(etiq, o);
            if ((en_rg || l || np == 16) && np) { dato_linea(&x, pend, np); r->datos += np; cob[u * COB_N + COB_DATOS] += np; np = 0; }
            if (lab) { char e[24]; nombre_etiq(e, (uint32_t)ti, dir_de(c, &t[ti], o)); tx_pon(&x, e); tx_pon(&x, ":\n"); }
            if (en_rg) {
                const struct region *g = &rg[ir];
                if (g->tipo == RG_SPR) {
                    tx_pon(&x, "    incpng \""); tx_pon(&x, g->archivo); tx_pon(&x, "\", c64spr, "); tx_num(&x, g->n); tx_pon(&x, ", "); tx_num(&x, (uint32_t)g->mc);
                    for (uint32_t k = 0; k + 1 < g->n; k++) { tx_pon(&x, ", $"); tx_hex(&x, c->rom[g->off + k * 64 + 63], 2); }
                    tx_pon(&x, g->mc ? "    ; sprites de 4 colores (y el byte 64 de cada uno, menos del \303\272ltimo)\n" : "    ; sprites (y el byte 64 de cada uno, menos del \303\272ltimo)\n");
                } else { tx_pon(&x, "    incpng \""); tx_pon(&x, g->archivo); tx_pon(&x, "\", 1bpp, "); tx_num(&x, g->n); tx_pon(&x, "    ; caracteres\n"); }
                cob[u * COB_N + COB_GRAF] += g->len;
                o += g->len; ir++; continue;
            }
            if (l) {
                char ins[96]; gn.t = &t[ti]; gn.ti = (uint32_t)ti;
                m65_dis(c->rom + o, sig - o, dir_de(c, &t[ti], o), ins, sizeof ins, etiqueta, &gn, &de, &fl);
                tx_pon(&x, "    "); tx_pon(&x, ins); tx_c(&x, '\n');
                cob[u * COB_N + COB_CODIGO] += (uint32_t)l;
                r->instrucciones++; o += (uint32_t)l; continue;
            }
            pend[np++] = c->rom[o]; o++;
            if (o == sig && np) { dato_linea(&x, pend, np); r->datos += np; cob[u * COB_N + COB_DATOS] += np; np = 0; }
        }
        if (np) { dato_linea(&x, pend, np); r->datos += np; cob[u * COB_N + COB_DATOS] += np; }
        char ruta[40]; struct tx rn; dzero(&rn, sizeof rn); tx_pon(&rn, "codigo/c64_"); tx_hex(&rn, u, 2); tx_pon(&rn, ".asm"); dcp(ruta, rn.d ? rn.d : "", sizeof ruta); tx_libera(&rn);
        if (mfs_texto(m, ruta, &x)) { deco_free(codigo); deco_free(etiq); deco_free(cob); return DECO_E_MEMORIA; }
        tx_pon(mapa, "archivo "); tx_pon(mapa, ruta); tx_c(mapa, '\n');
        r->codigo_archivos++;
    }
    int y = cobertura(c, m, cob, nu, t, nt);
    deco_free(codigo); deco_free(etiq); deco_free(cob);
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
    "El Deconstructor de SOMA (Commodore 64)\n"
    "=======================================\n\n"
    "Esta carpeta es un juego desmontado. Con ella se vuelve a montar el archivo (.crt, .prg, .t64 o .d64): en la ficha del juego,\n"
    "\302\253Reconstruir\302\273 (o en la Terminal: megadrive reconstruye <juego>). Sin tocar nada, sale id\303\251ntico al original.\n\n"
    "El C64 carga el programa en la RAM (o lo ve en el cartucho) antes de ejecutarlo. Por eso el c\303\263digo va por trozos: los bytes del\n"
    "archivo que la CPU ejecut\303\263 tal cual, cada uno con su direcci\303\263n. Lo que el juego descomprime no est\303\241 tal cual.\n\n"
    "juego.txt      los datos del juego y su ficha\n"
    "mapa.txt       qu\303\251 hay en cada trozo y en qu\303\251 archivo. No lo cambies.\n"
    "codigo/        el programa en ensamblador del 6510 (el 6502): un archivo por cada 64 KB del archivo. Lo que se ejecut\303\263 al jugar\n"
    "               va como instrucciones; lo dem\303\241s, como datos (db). Se puede editar.\n"
    "tiles/         los sprites (24x21; los de 4 colores, con cada punto doble) y los juegos de caracteres que pint\303\263 el VIC-II,\n"
    "               en grises. Se pueden editar: al montar, cada punto vuelve a su sitio.\n"
    "fotos/         unas fotos de la pantalla mientras se jugaba (solo para ver).\n"
    "musica/        lo que son\303\263 (el SID), por escenas, en WAV.\n"
    "cobertura.txt  cu\303\241nto del archivo es c\303\263digo, gr\303\241ficos o datos, los trozos y c\303\263mo se explor\303\263.\n"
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
    if (c->seg) deco_free(c->seg);
    if (c->wav) deco_free(c->wav);
    for (uint32_t i = 0; i < c->nfotos; i++) deco_free(c->foto[i].px);
}
void deco_c64_suelta(void *cap) { struct cap *c = (struct cap *)cap; if (c) { libera_cap(c); deco_free(c); } }
int deco_c64_deshace(const uint8_t *rom, uint32_t n, const char *nombre, const char *ficha, const struct deco_es *es,
                     struct mfs *m, struct deco_res *r, char *err, uint32_t cap_err, int intento, void **captura)
{
    int tipo = tipo_de(rom, n);
    if (!tipo || n > C64_ROM_MAX || n < 3) { derr(err, cap_err, "Esto no es un archivo del Commodore 64 (.crt, .prg, .t64 o .d64).", "", ""); return DECO_E_ROM; }
    struct cap *c = (struct cap *)*captura;
    if (!c) {
        uint32_t bn = 0;
        const uint8_t *bios = deco_pide_bios ? deco_pide_bios("c64", &bn) : 0;
        if (!bios || bn < 8192) { derr(err, cap_err, "Falta la ROM del Commodore 64 (el KERNAL; y si puede ser, el BASIC y los caracteres): c\303\263piala en roms/bios, como para jugar.", "", ""); return DECO_E_BIOS; }
        c = (struct cap *)deco_alloc((uint32_t)sizeof *c);
        if (!c) return DECO_E_MEMORIA;
        dzero(c, sizeof *c);
        c->rom = rom; c->n = n; c->tipo = tipo;
        c->s = (struct c64 *)deco_alloc((uint32_t)sizeof(struct c64));
        c->ini_b = (uint8_t *)deco_alloc(n / 8 + 1); c->ejec = (uint8_t *)deco_alloc(n / 8 + 1); c->cl = (uint8_t *)deco_alloc(n);
        c->hcab = (uint32_t *)deco_alloc(HASH * 4); c->hsig = (uint32_t *)deco_alloc(n * 4);
        c->seg = (struct seg *)deco_alloc(SEG_MAX * (uint32_t)sizeof(struct seg));
        if (!c->s || !c->ini_b || !c->ejec || !c->cl || !c->hcab || !c->hsig || !c->seg) { libera_cap(c); deco_free(c); return DECO_E_MEMORIA; }
        dzero(c->s, sizeof(struct c64)); dzero(c->ini_b, n / 8 + 1); dzero(c->ejec, n / 8 + 1); dzero(c->cl, n); dzero(c->hcab, HASH * 4); dzero(c->hsig, n * 4);
        for (uint32_t i = 0; i < 65536; i++) c->mseg[i] = -1;
        if (n >= 4) for (uint32_t i = n - 4 + 1; i-- > 0; ) { uint32_t h = h4(rom + i); c->hsig[i] = c->hcab[h]; c->hcab[h] = i + 1; }
        int x = juega(c, es, bios, bn);
        if (x) { if (x == DECO_E_ROM) derr(err, cap_err, "El C64 no arranca con este archivo.", "", ""); libera_cap(c); deco_free(c); return x; }
        *captura = c;
    }
    if (es->fase) es->fase(es->ctx, DECO_F_GRAFICOS, 0);
    for (uint32_t i = 0; i < n; i++) if (bit(c->ejec, i)) r->ejecutado++;
    struct trozo *t = (struct trozo *)deco_alloc(65536 * (uint32_t)sizeof *t);
    struct region *rg = (struct region *)deco_alloc(1024 * (uint32_t)sizeof *rg);
    if (!t || !rg) { if (t) deco_free(t); if (rg) deco_free(rg); return DECO_E_MEMORIA; }
    uint32_t nt = pon_trozos(c, t, 65536);
    uint32_t nr = intento >= 2 ? 0 : busca_regiones(c, rg, 1024);
    r->rom_tam = n; r->fondos = c->nfotos;
    int fallo = 0;
    for (uint32_t i = 0; i < nr && !fallo; i++) {
        const struct region *g = &rg[i];
        if (g->tipo == RG_SPR) {
            uint32_t w = 24 * g->n; uint32_t *px = (uint32_t *)deco_alloc(w * 21 * 4); if (!px) { fallo = 1; break; }
            for (uint32_t k = 0; k < g->n; k++) c64_spr_png(rom + g->off + k * 64, g->mc, px, w, k * 24);
            if (mfs_png(m, g->archivo, px, w, 21)) fallo = 1;
            deco_free(px); r->sprites += g->n;
        } else {
            static const uint32_t G2[2] = { 0xFFFFFFFFu, 0xFF000000u };
            uint32_t w, h; uint32_t *px = hoja_hace(TEJA_1BPP, rom + g->off, g->n, G2, &w, &h);
            if (!px || mfs_png(m, g->archivo, px, w, h)) fallo = 1;
            if (px) deco_free(px);
            r->tiles_rom += g->n;
        }
        r->graficos++;
    }
    for (uint32_t i = 0; i < c->nfotos && !fallo; i++) {
        struct tx rn; dzero(&rn, sizeof rn); tx_pon(&rn, "fotos/foto_"); tx_num(&rn, i + 1); tx_pon(&rn, ".png");
        char ruta[48]; dcp(ruta, rn.d ? rn.d : "", sizeof ruta); tx_libera(&rn);
        if (mfs_png(m, ruta, c->foto[i].px, (uint32_t)c->foto[i].w, (uint32_t)c->foto[i].h)) fallo = 1;
    }
    if (!fallo) { if (es->fase) es->fase(es->ctx, DECO_F_SONIDO, 0); r->musicas = musica(c, m); }
    struct tx mapa; dzero(&mapa, sizeof mapa);
    if (!fallo) {
        if (es->fase) es->fase(es->ctx, DECO_F_CODIGO, 0);
        tx_pon(&mapa, "# mapa.txt: lo que lee el Deconstructor de SOMA para volver a montar el archivo. No lo cambies.\n");
        tx_pon(&mapa, "formato: 1\nconsola: c64\nrom: "); tx_num(&mapa, n); tx_pon(&mapa, "\ncpu: 6510\n");
        struct tx cod; dzero(&cod, sizeof cod);
        if (hace_codigo(c, t, nt, rg, nr, m, intento, r, &cod)) fallo = 1;
        tx_pon(&mapa, "resumen:");
        uint32_t v[] = { r->codigo_archivos, r->instrucciones, r->datos, r->graficos, r->tiles_rom, r->tiles_vistos, r->tiles_fuera, r->sprites, r->fondos, r->paletas, r->musicas, r->ondas, r->ejecutado, n };
        for (uint32_t i = 0; i < sizeof v / sizeof v[0]; i++) { tx_c(&mapa, ' '); tx_num(&mapa, v[i]); }
        tx_pon(&mapa, "\n# codigo, en este orden\n"); tx_pon(&mapa, cod.d ? cod.d : ""); tx_libera(&cod);
        tx_pon(&mapa, "# los trozos del archivo que no son codigo ni datos: desde hasta tipo archivo\n");
        for (uint32_t i = 0; i < nr; i++) { tx_pon(&mapa, "trozo "); tx_hex(&mapa, rg[i].off, 6); tx_c(&mapa, ' '); tx_hex(&mapa, rg[i].off + rg[i].len, 6); tx_pon(&mapa, " graficos "); tx_pon(&mapa, rg[i].archivo); tx_c(&mapa, '\n'); }
        if (mfs_texto(m, "mapa.txt", &mapa)) fallo = 1;
    }
    if (mapa.d) tx_libera(&mapa);
    if (!fallo) {
        struct tx x; dzero(&x, sizeof x);
        tx_pon(&x, "# juego.txt: hecho por el Deconstructor de SOMA (formato 1)\n");
        tx_pon(&x, "titulo: "); tx_pon(&x, nombre); tx_pon(&x, "\nconsola: Commodore 64\nformato: "); tx_pon(&x, TIPO[tipo]);
        if (tipo == C64_PRG) { tx_pon(&x, "\nse carga en: $"); tx_hex(&x, (uint32_t)(rom[0] | rom[1] << 8), 4); }
        if (tipo == C64_CRT && n >= 0x40) { char nm[33]; uint32_t k = 0; for (uint32_t i = 0; i < 32 && rom[0x20 + i]; i++) nm[k++] = (char)(rom[0x20 + i] >= 32 && rom[0x20 + i] < 127 ? rom[0x20 + i] : ' '); while (k && nm[k - 1] == ' ') k--; nm[k] = 0;
                                         tx_pon(&x, "\nnombre en el cartucho: "); tx_pon(&x, nm); tx_pon(&x, "\ntipo de cartucho: "); tx_num(&x, (uint32_t)(rom[0x16] << 8 | rom[0x17])); }
        tx_pon(&x, "\ntama\303\261o: "); tx_num(&x, n); tx_pon(&x, " bytes\ncrc32: "); tx_hex(&x, deco_crc32(rom, n), 8); tx_pon(&x, "\nsha256: "); tx_sha(&x, rom, n); tx_c(&x, '\n');
        tx_pon(&x, "\n# c\303\263mo se hizo\njugado: "); tx_num(&x, CUADROS); tx_pon(&x, " cuadros (30 segundos) con el joystick a ratos, y ");
        tx_num(&x, c->cuadros_expl); tx_pon(&x, " explorando por ramas ("); tx_num(&x, c->ramas); tx_pon(&x, " partidas guardadas); ver cobertura.txt\n");
        tx_pon(&x, "trozos: "); tx_num(&x, nt); tx_pon(&x, "\nejecutado: "); tx_num(&x, r->ejecutado); tx_pon(&x, " bytes del archivo\ninstrucciones: "); tx_num(&x, r->instrucciones); tx_pon(&x, "\ndatos: "); tx_num(&x, r->datos); tx_pon(&x, " bytes\n");
        tx_pon(&x, "graficos: "); tx_num(&x, r->graficos); tx_pon(&x, " PNG ("); tx_num(&x, r->sprites); tx_pon(&x, " sprites y "); tx_num(&x, r->tiles_rom); tx_pon(&x, " caracteres)\n");
        tx_pon(&x, "fotos: "); tx_num(&x, c->nfotos); tx_pon(&x, "\nmusica: "); tx_num(&x, r->musicas); tx_pon(&x, " escenas\n");
        if (intento == 1) tx_pon(&x, "nota: los saltos van con n\303\272meros, sin etiquetas (con etiquetas no sal\303\255a el mismo archivo)\n");
        if (intento >= 2) tx_pon(&x, "nota: todo el c\303\263digo va como datos (con instrucciones no sal\303\255a el mismo archivo)\n");
        if (ficha && ficha[0]) { tx_pon(&x, "\n# la ficha de la Juegoteca\n"); tx_pon(&x, ficha); if (ficha[dl(ficha) - 1] != '\n') tx_c(&x, '\n'); }
        if (mfs_texto(m, "juego.txt", &x)) fallo = 1;
        struct tx l; dzero(&l, sizeof l); tx_pon(&l, LEEME); if (mfs_texto(m, "LEEME.txt", &l)) fallo = 1;
    }
    if (!fallo) {
        uint32_t W = 320, H = 180; uint32_t *p = (uint32_t *)deco_alloc(W * H * 4);
        if (p) {
            for (uint32_t i = 0; i < W * H; i++) p[i] = 0xFF101826u;
            if (c->nfotos) { const struct foto *f = &c->foto[c->nfotos - 1]; uint32_t fw = (uint32_t)f->w, fh = (uint32_t)f->h;
                             for (uint32_t y = 0; y < 170; y++) for (uint32_t xx = 0; xx < 240; xx++) p[(5 + y) * W + 5 + xx] = f->px[(y * fh / 170) * fw + xx * fw / 240]; }
            if (mfs_png(m, "vista_previa.png", p, W, H)) fallo = 1;
            if (!intento) { if (r->previa) deco_free(r->previa); r->previa = p; r->prev_w = W; r->prev_h = H; } else deco_free(p);
        }
    }
    deco_free(t); deco_free(rg);
    if (fallo) { derr(err, cap_err, "Sin memoria para hacer la carpeta.", "", ""); return DECO_E_MEMORIA; }
    return 0;
}
