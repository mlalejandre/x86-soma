/* SOMA_788_DECO_WS: la WonderSwan y la WonderSwan Color en el Deconstructor (ver deco.h), con lo de las demas consolas:
 *  1. Se juega 30 segundos con los botones a ratos (Start, A, B y las dos cruces) y luego por ramas. ws.c avisa de cada instruccion
 *     del V30MZ (CS e IP: la direccion de 20 bits dice que banco de 64 KB de la ROM se ejecuta). Cada 6 cuadros se miran las
 *     casillas de la memoria de video: las de 2 bits ($2000) y, en la Color, las de 4 ($4000, planas o empaquetadas).
 *  2. Las casillas vistas se buscan en la ROM (tiles/rom_*.png, con los formatos 2bpp, sms (4 planos) y 4bpp (empaquetadas)).
 *  3. El codigo: un archivo por banco de 64 KB (codigo/banco_XX.asm), con la IP en que se ejecuta (casi siempre $0000 al principio
 *     del banco), el V30MZ de deco_v30.c, las etiquetas L03_1234 (banco 3, IP $1234). Se sigue desde lo ejecutado, el salto del
 *     arranque ($FFFF0) y las tablas de saltos (jmp/call word [bx+tabla]: una tabla de IP del mismo banco). Los saltos lejanos a otro
 *     banco, con lo que se vio al jugar. La cabecera de los ultimos 16 bytes (y su suma, que se rehace al montar si estaba bien).
 *  4. Unas fotos de la pantalla, lo que sono (WAV) y cobertura.txt, banco a banco. */
#include "deco.h"
#include "deco_int.h"
#include "ws.h"

#define CUADROS   1800
#define CADA      6
#define TV_MAX    8192
#define MATCH_MAX (1u << 20)
#define EXPLORA_CUADROS 7200
#define TRAMO     240
#define RAMAS     12
#define QUIETOS   10
#define TABLA_MAX 256
#define UNIDAD    0x10000u
#define NADA      0xFFFFFFFFu
#define FOTOS     4

enum { F2 = 0, F4P, F4E, FN };                                         /* 2 bits, 4 en planos, 4 empaquetados */
static const int FMT_TEJA[FN] = { TEJA_2BPP, TEJA_SMS, TEJA_4BPP };
static const uint32_t FMT_TB[FN] = { 16, 32, 32 };
static const char *const FMT_NOM[FN] = { "2bpp", "sms", "4bpp" };
struct tv { uint8_t b[32]; uint32_t h; int32_t off; int fmt; };
struct foto { uint32_t *px; int w, h; };
struct cap {
    struct ws *s; const uint8_t *rom; uint32_t n, nu;
    uint8_t *ejec, *ini_b;
    uint32_t (*ipc)[4], (*ipn)[4];                                      /* por banco: las IP del principio del banco que se vieron */
    uint32_t vent[16][4], ventn[16][4];                                 /* por ventana de 64 KB: que bancos se vieron */
    uint32_t *dmap, dmap_cap, ndmap; uint32_t prev; int prev_salta;
    struct tv *tv; uint32_t ntv; uint32_t *tvh, tvh_cap;
    struct foto foto[FOTOS]; uint32_t nfotos;
    int16_t *wav; uint32_t nwav, capwav;
    uint32_t nejec, ejec_base, cuadros_expl, tramos, tramos_nuevos, ramas;
    uint32_t estaticos, vectores, tablas, entradas;
    uint8_t *tabw;
    uint16_t org[256]; int fijo[16];
};
static int bit(const uint8_t *m, uint32_t i) { return m[i >> 3] >> (i & 7) & 1; }
static void pon_bit(uint8_t *m, uint32_t i) { m[i >> 3] |= (uint8_t)(1u << (i & 7)); }
static void quita_bit(uint8_t *m, uint32_t i) { m[i >> 3] &= (uint8_t)~(1u << (i & 7)); }
static int trivial(const uint8_t *b, uint32_t n) { for (uint32_t i = 1; i < n; i++) if (b[i] != b[0]) return 0; return 1; }
static const uint32_t *grises16(void) { static uint32_t g[16]; for (int i = 0; i < 16; i++) { uint32_t v = (uint32_t)(255 - i * 255 / 15); g[i] = 0xFF000000u | v << 16 | v << 8 | v; } return g; }
static const uint32_t *grises4(void) { static uint32_t g[4] = { 0xFFFFFFFFu, 0xFFAAAAAAu, 0xFF555555u, 0xFF000000u }; return g; }

/* ---------------------------------------------------------------- donde esta cada cosa */
static uint32_t banco_de(uint32_t o) { return o / UNIDAD; }
static uint16_t ip_de(const struct cap *c, uint32_t o) { return (uint16_t)(c->org[banco_de(o) & 255] + (o & 0xFFFF)); }
static uint32_t off_ip(const struct cap *c, uint32_t u, uint16_t ip) { uint32_t t = u * UNIDAD + (uint16_t)(ip - c->org[u & 255]); return t < c->n ? t : NADA; }
/* una direccion de 20 bits (un salto lejano): el banco que se vio en esa ventana */
static uint32_t off_lin(const struct cap *c, uint32_t lin)
{
    lin &= 0xFFFFF; uint32_t w = lin >> 16;
    if (w < 2 || c->fijo[w] < 0) return NADA;
    uint32_t t = (uint32_t)c->fijo[w] * UNIDAD + (lin & 0xFFFF);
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
/* el destino de un salto: cercano (en el mismo banco) o lejano (por la ventana, o por lo que se vio al jugar) */
static uint32_t destino(const struct cap *c, uint32_t o, uint32_t de)
{
    if (de == NADA) return NADA;
    if (de & 0x10000000u) { uint32_t t = dmap_busca(c, o); return t != NADA ? t : off_lin(c, de & 0xFFFFF); }
    return off_ip(c, banco_de(o), (uint16_t)de);
}

/* ---------------------------------------------------------------- jugar */
static void traza(void *ctx, uint16_t cs, uint16_t ip)
{
    struct cap *c = (struct cap *)ctx;
    uint32_t lin = ((uint32_t)cs << 4) + ip, o = ws_rom_dir(c->s, lin);
    if (o == NADA || o >= c->n) { c->prev_salta = 0; return; }
    uint32_t u = banco_de(o), w = (lin & 0xFFFFF) >> 16;
    if (c->prev_salta && banco_de(c->prev) != u) dmap_pon(c, c->prev, o);
    if (u < c->nu) {                                                    /* la IP del principio del banco */
        uint32_t b = (uint16_t)(ip - (o & 0xFFFF)) + 1u; int k = 0;
        for (; k < 4; k++) if (c->ipc[u][k] == b || !c->ipc[u][k]) break;
        if (k < 4) { c->ipc[u][k] = b; if (c->ipn[u][k] < 0xFFFFFFF0u) c->ipn[u][k]++; }
        int j = 0; for (; j < 4; j++) if (c->vent[w][j] == u + 1 || !c->vent[w][j]) break;
        if (j < 4) { c->vent[w][j] = u + 1; c->ventn[w][j]++; }
    }
    if (!bit(c->ini_b, o)) {
        pon_bit(c->ini_b, o); c->nejec++;
        int l = v30_largo(c->rom + o, c->n - o); if (l < 1) l = 1;
        for (int k = 0; k < l && o + (uint32_t)k < c->n; k++) pon_bit(c->ejec, o + (uint32_t)k);
    }
    uint8_t op = c->rom[o]; c->prev_salta = op == 0xEA || op == 0x9A; c->prev = o;
}
static int32_t tv_pon(struct cap *c, const uint8_t *b, int fmt)
{
    uint32_t tb = FMT_TB[fmt], h = fnv(b, tb) ^ (uint32_t)fmt * 0x9E3779B9u, i = h & (c->tvh_cap - 1);
    while (c->tvh[i]) { struct tv *t = &c->tv[c->tvh[i] - 1]; if (t->fmt == fmt && t->h == h) { int ig = 1; for (uint32_t k = 0; k < tb; k++) if (t->b[k] != b[k]) { ig = 0; break; } if (ig) return (int32_t)(c->tvh[i] - 1); } i = (i + 1) & (c->tvh_cap - 1); }
    if (c->ntv >= TV_MAX) return -1;
    struct tv *t = &c->tv[c->ntv]; dmov(t->b, b, tb); t->h = h; t->off = -1; t->fmt = fmt;
    c->tvh[i] = ++c->ntv;
    return (int32_t)(c->ntv - 1);
}
/* las casillas de la memoria de video: las de 2 bits siempre; las de 4 en el modo de 16 colores de la Color */
static void mira_video(struct cap *c)
{
    const struct ws *w = c->s;
    int color = w->color && (w->io[0x60] & 0x80), cuatro = color && (w->io[0x60] & 0x40), emp = cuatro && (w->io[0x60] & 0x20);
    if (cuatro) { for (uint32_t t = 0; t < 1024; t++) { const uint8_t *b = w->ram + 0x4000 + t * 32; if (!trivial(b, 32)) tv_pon(c, b, emp ? F4E : F4P); } }
    else { uint32_t nt = color ? 1024 : 512; for (uint32_t t = 0; t < nt; t++) { const uint8_t *b = w->ram + 0x2000 + t * 16; if (!trivial(b, 16)) tv_pon(c, b, F2); } }
}
static uint16_t mando(uint32_t f)
{
    if (f < 120) return 0;
    uint32_t k = f - 120; uint16_t b = 0;
    if ((k < 600 && k % 120 < 6) || k % 400 < 6) b |= WS_START;
    if (k > 200 && k % 37 < 4) b |= WS_A;
    if (k > 300 && k % 89 < 3) b |= WS_B;
    if (k > 240) { uint32_t m = (k / 30) % 8; b |= (uint16_t)(m < 4 ? WS_X2 : m == 4 ? WS_X4 : m == 5 ? WS_X1 : m == 6 ? WS_X3 : 0); }
    return b;
}
static void un_cuadro(struct cap *c, uint16_t b) { uint16_t antes = c->s->botones; c->s->botones = b; if (b & ~antes) ws_tecla(c->s); ws_cuadro(c->s); }
static void foto(struct cap *c)
{
    if (c->nfotos >= FOTOS) return;
    int w, h; const uint32_t *p = ws_imagen(c->s, &w, &h);
    uint32_t *px = (uint32_t *)deco_alloc((uint32_t)(w * h) * 4); if (!px) return;
    for (int i = 0; i < w * h; i++) px[i] = 0xFF000000u | p[i];
    c->foto[c->nfotos].px = px; c->foto[c->nfotos].w = w; c->foto[c->nfotos].h = h; c->nfotos++;
}
static uint32_t azar(uint32_t *s) { uint32_t x = *s; x ^= x << 13; x ^= x >> 17; x ^= x << 5; return *s = x ? x : 0x2545F491u; }
static const uint16_t COMBOS[] = { 0, WS_A, WS_B, WS_START, WS_X1, WS_X2, WS_X3, WS_X4, WS_Y1, WS_Y2, WS_Y3, WS_Y4, WS_X2 | WS_A, WS_X4 | WS_A, WS_X1 | WS_B, WS_A | WS_B, WS_A, WS_X2 };
static int explora(struct cap *c, const struct deco_es *es)
{
    struct ws *s = c->s;
    uint32_t tam = ws_estado_tam();
    uint8_t *est[RAMAS]; uint32_t pts[RAMAS], usos[RAMAS]; int k_n = 0;
    est[0] = (uint8_t *)deco_alloc(tam); uint8_t *hall = (uint8_t *)deco_alloc(tam);
    if (!est[0] || !hall) { if (est[0]) deco_free(est[0]); if (hall) deco_free(hall); return 0; }
    if (!ws_estado_guarda(s, est[0], tam)) { deco_free(est[0]); deco_free(hall); return 0; }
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
        if (ws_estado_carga(s, est[k], tam)) break;
        usos[k]++; c->prev_salta = 0;
        uint32_t antes = c->nejec, visto = c->nejec, dura = 0; uint16_t bot = 0; int hay = 0;
        for (uint32_t f = 0; f < TRAMO; f++) {
            if (!dura) { uint32_t r = azar(&sem); dura = 4 + r % 28; bot = COMBOS[(r >> 8) % (sizeof COMBOS / sizeof COMBOS[0])]; }
            dura--;
            un_cuadro(c, bot);
            while (ws_saca(s, tmp, 1024) > 0) { }
            if ((c->cuadros_expl + f) % 12 == 0) mira_video(c);
            if (c->nejec != visto) { visto = c->nejec; hay = ws_estado_guarda(s, hall, tam) != 0; }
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
    struct ws *s = c->s;
    if (ws_carga(s, c->rom, c->n, -1, "deco")) return DECO_E_ROM;
    ws_pon_salida(s, 44100);
    s->deco_traza = traza; s->deco_ctx = c;
    int16_t tmp[4096];
    for (uint32_t f = 0; f < CUADROS; f++) {
        if (es->cancela && es->cancela(es->ctx)) return DECO_E_CANCELA;
        if (es->fase && f % 60 == 0) es->fase(es->ctx, DECO_F_JUEGA, (int)(f * 100 / (CUADROS + EXPLORA_CUADROS)));
        un_cuadro(c, mando(f));
        if (f == 300 || f == 700 || f == 1200 || f == 1790) foto(c);
        if (f % CADA == 0) mira_video(c);
        for (;;) {
            int k = ws_saca(s, tmp, 2048); if (k <= 0) break;
            if (c->nwav + (uint32_t)k > c->capwav) {
                uint32_t nc = c->capwav ? c->capwav * 2 : 44100 * 4; while (nc < c->nwav + (uint32_t)k) nc *= 2;
                int16_t *w = (int16_t *)deco_alloc(nc * 4); if (!w) return DECO_E_MEMORIA;
                if (c->wav) { dmov(w, c->wav, c->nwav * 4); deco_free(c->wav); }
                c->wav = w; c->capwav = nc;
            }
            dmov(c->wav + c->nwav * 2, tmp, (uint32_t)k * 4); c->nwav += (uint32_t)k;
        }
    }
    c->ejec_base = c->nejec;
    int x = explora(c, es);
    s->deco_traza = 0;
    return x;
}
static void pon_orgs(struct cap *c)
{
    for (uint32_t u = 0; u < c->nu && u < 256; u++) {                  /* la IP del principio: la que mas se vio (si no, $0000) */
        uint32_t mx = 0; c->org[u] = 0;
        for (int k = 0; k < 4; k++) if (c->ipc[u][k] && c->ipn[u][k] > mx) { mx = c->ipn[u][k]; c->org[u] = (uint16_t)(c->ipc[u][k] - 1); }
    }
    for (int w = 0; w < 16; w++) {                                     /* el banco de cada ventana: el unico que se vio en ella */
        int cual = -1, cuantos = 0;
        for (int j = 0; j < 4; j++) if (c->vent[w][j]) { cual = (int)c->vent[w][j] - 1; cuantos++; }
        c->fijo[w] = cuantos == 1 ? cual : -1;
    }
    if (c->fijo[15] < 0) c->fijo[15] = (int)(c->nu - 1);             /* $F0000: el ultimo banco, el del arranque */
}

/* ---------------------------------------------------------------- las casillas en la ROM */
struct region { uint32_t off, len; int fmt; char archivo[40]; uint32_t ntejas; };
struct match { uint32_t off, tv; };
static void ordena(struct match *m, uint32_t n)
{
    for (uint32_t i = n / 2; i-- > 0; ) { uint32_t r = i; for (;;) { uint32_t h = 2 * r + 1; if (h >= n) break; if (h + 1 < n && m[h + 1].off > m[h].off) h++; if (m[r].off >= m[h].off) break; struct match t = m[r]; m[r] = m[h]; m[h] = t; r = h; } }
    for (uint32_t k = n; k-- > 1; ) { struct match t = m[0]; m[0] = m[k]; m[k] = t; uint32_t r = 0; for (;;) { uint32_t h = 2 * r + 1; if (h >= k) break; if (h + 1 < k && m[h + 1].off > m[h].off) h++; if (m[r].off >= m[h].off) break; struct match q = m[r]; m[r] = m[h]; m[h] = q; r = h; } }
}
static int ejecutado(const struct cap *c, uint32_t off, uint32_t len) { for (uint32_t i = 0; i < len; i++) if (off + i < c->n && bit(c->ejec, off + i)) return 1; return 0; }
static int solapa(const struct region *rg, uint32_t nr, uint32_t off, uint32_t len) { for (uint32_t i = 0; i < nr; i++) if (off < rg[i].off + rg[i].len && rg[i].off < off + len) return 1; return 0; }
static void orden_rg(struct region *rg, uint32_t nr) { for (uint32_t a = 1; a < nr; a++) { struct region t = rg[a]; uint32_t b = a; while (b > 0 && rg[b - 1].off > t.off) { rg[b] = rg[b - 1]; b--; } rg[b] = t; } }
static uint32_t busca_regiones(struct cap *c, struct region *rg, uint32_t maxr)
{
    uint32_t nr = 0;
    struct match *m = (struct match *)deco_alloc(MATCH_MAX * (uint32_t)sizeof *m);
    uint32_t cap = 1; while (cap < c->ntv * 2 + 2) cap <<= 1;
    uint32_t *tab = (uint32_t *)deco_alloc(cap * 4);
    if (!m || !tab) { if (m) deco_free(m); if (tab) deco_free(tab); return 0; }
    for (int fmt = 0; fmt < FN && nr < maxr; fmt++) {
        uint32_t tb = FMT_TB[fmt], nm = 0, hay = 0;
        for (uint32_t i = 0; i < cap; i++) tab[i] = 0;
        for (uint32_t i = 0; i < c->ntv; i++) if (c->tv[i].fmt == fmt) { uint32_t h = fnv(c->tv[i].b, tb) & (cap - 1); while (tab[h]) h = (h + 1) & (cap - 1); tab[h] = i + 1; hay++; }
        if (!hay) continue;
        for (uint32_t o = 0; o + tb <= c->n && nm < MATCH_MAX; o++) {
            uint32_t h = fnv(c->rom + o, tb), j = h & (cap - 1);
            while (tab[j]) { const struct tv *t = &c->tv[tab[j] - 1]; int ig = 1; for (uint32_t k = 0; k < tb; k++) if (t->b[k] != c->rom[o + k]) { ig = 0; break; } if (ig) { m[nm].off = o; m[nm].tv = tab[j] - 1; nm++; break; } j = (j + 1) & (cap - 1); }
        }
        ordena(m, nm);
        for (uint32_t i = 0; i < nm && nr < maxr; ) {
            uint32_t ini = m[i].off, fin = ini + tb, cuantos = 1, j = i + 1;
            if (ejecutado(c, ini, tb)) { i++; continue; }
            while (j < nm) {
                uint32_t o = m[j].off;
                if (o < fin) { j++; continue; }
                if ((o - ini) % tb || o - fin > 8 * tb || banco_de(o + tb - 1) != banco_de(ini) || ejecutado(c, fin, o + tb - fin)) break;
                fin = o + tb; cuantos++; j++;
            }
            if (cuantos >= 2 && banco_de(fin - 1) == banco_de(ini) && !solapa(rg, nr, ini, fin - ini) && fin <= (c->n > 16 ? c->n - 16 : 0)) {
                struct region *r = &rg[nr++]; r->off = ini; r->len = fin - ini; r->fmt = fmt; r->ntejas = r->len / tb;
                struct tx t; dzero(&t, sizeof t); tx_pon(&t, "tiles/rom_"); tx_hex(&t, ini, 6); tx_pon(&t, ".png"); dcp(r->archivo, t.d ? t.d : "", sizeof r->archivo); tx_libera(&t);
                for (uint32_t k = i; k < j; k++) if (m[k].off >= ini && m[k].off < fin && (m[k].off - ini) % tb == 0 && c->tv[m[k].tv].off < 0) c->tv[m[k].tv].off = (int32_t)m[k].off;
            }
            i = j;
        }
    }
    deco_free(m); deco_free(tab);
    orden_rg(rg, nr);
    return nr;
}

/* ---------------------------------------------------------------- seguir el codigo */
static int instr_ok(const struct cap *c, uint32_t o, uint32_t *de, int *fl)
{
    if (o >= c->n) return 0;
    uint32_t fin = (banco_de(o) + 1) * UNIDAD; if (fin > c->n) fin = c->n;
    char t[128]; uint8_t b[16]; const char *e = 0;
    int l = v30_dis(c->rom + o, fin - o, ip_de(c, o), t, sizeof t, 0, 0, de, fl);
    if (!l) return 0;
    int k = v30_ensambla(t, ip_de(c, o), 0, 0, b, &e);
    if (k != l) return 0;
    for (int i = 0; i < l; i++) if (b[i] != c->rom[o + (uint32_t)i]) return 0;
    return l;
}
struct mc { struct cap *c; uint8_t *codigo, *dentro, *etiq, *en_rg, *mirado; uint32_t *pila, np, cap, pasos; };
static void empuja(struct mc *q, uint32_t t) { if (q->np < q->cap && t < q->c->n && !bit(q->mirado, t)) q->pila[q->np++] = t; }
static int destino_ok(struct mc *q, uint32_t t)
{
    struct cap *c = q->c;
    if (t == NADA || t >= c->n || bit(q->en_rg, t) || bit(c->tabw, t) || bit(q->dentro, t)) return 0;
    if (bit(q->codigo, t) || bit(c->ini_b, t)) return 1;
    uint32_t o = t;
    for (int k = 0; k < 3; k++) { uint32_t d; int fl; int l = instr_ok(c, o, &d, &fl); if (!l || c->rom[o] == 0x00 || c->rom[o] == 0xFF) return 0; if (fl == DECO_FL_SALTO || fl == DECO_FL_FIN) return 1; o += (uint32_t)l; }
    return 1;
}
/* una tabla de IP en s0 (del banco u): cada palabra que lleva a algo que parece codigo */
static uint32_t lee_tabla(struct mc *q, uint32_t s0, uint32_t u)
{
    struct cap *c = q->c; uint32_t k = 0, s = s0, menor = NADA;
    if (s0 >= c->n) return 0;
    for (; k < TABLA_MAX && s + 2 <= (banco_de(s0) + 1) * UNIDAD && s + 2 <= c->n && s < menor; k++, s += 2) {
        if (bit(q->en_rg, s) || bit(q->en_rg, s + 1) || bit(c->ini_b, s) || bit(c->ini_b, s + 1) || bit(q->codigo, s) || bit(q->codigo, s + 1) || bit(q->dentro, s) || bit(c->tabw, s)) break;
        uint16_t d = (uint16_t)(c->rom[s] | c->rom[s + 1] << 8);
        uint32_t t = off_ip(c, u, d);
        if (!destino_ok(q, t) || (t >= s0 && t < s + 2)) break;
        if (t > s0 && t < menor) menor = t;
    }
    if (k < 2) return 0;
    for (uint32_t i = 0; i < k; i++) { uint32_t e = s0 + i * 2, t = off_ip(c, u, (uint16_t)(c->rom[e] | c->rom[e + 1] << 8)); pon_bit(c->tabw, e); pon_bit(q->etiq, t); empuja(q, t); }
    pon_bit(q->etiq, s0);
    c->tablas++; c->entradas += k;
    return k;
}
static void traza_cod(struct mc *q, uint32_t o)
{
    struct cap *c = q->c;
    for (int k = 0; k < 4096 && q->pasos < 4000000; k++, q->pasos++) {
        if (o >= c->n || bit(q->dentro, o) || bit(c->tabw, o) || (k && bit(q->mirado, o))) break;
        uint32_t de = NADA; int fl = 0;
        int l = instr_ok(c, o, &de, &fl);
        if (!l) break;
        int choca = 0; for (int x = 0; x < l; x++) if (bit(q->en_rg, o + (uint32_t)x) || bit(c->tabw, o + (uint32_t)x) || (x && bit(q->codigo, o + (uint32_t)x))) choca = 1;
        if (choca) break;
        if (!bit(q->codigo, o) && !bit(c->ini_b, o)) c->estaticos++;
        pon_bit(q->codigo, o); pon_bit(q->mirado, o);
        for (int x = 1; x < l; x++) pon_bit(q->dentro, o + (uint32_t)x);
        if (fl == DECO_FL_SALTO || fl == DECO_FL_SI || fl == DECO_FL_LLAMA) { uint32_t t = destino(c, o, de); if (t != NADA) { pon_bit(q->etiq, t); empuja(q, t); } }
        /* jmp/call word [bx|si|di+tabla] o cs:[...]: una tabla de IP del mismo banco */
        { uint32_t p = 0; if (c->rom[o] == 0x2E) p = 1;
          if (o + p + 4 <= c->n && c->rom[o + p] == 0xFF) { uint8_t mr = c->rom[o + p + 1]; int reg = mr >> 3 & 7, mod = mr >> 6, rm = mr & 7;
              if ((reg == 2 || reg == 4) && mod == 2 && (rm == 4 || rm == 5 || rm == 7)) { uint16_t tb = (uint16_t)(c->rom[o + p + 2] | c->rom[o + p + 3] << 8); uint32_t t = off_ip(c, banco_de(o), tb); if (t != NADA) lee_tabla(q, t, banco_de(o)); } } }
        if (fl == DECO_FL_SALTO || fl == DECO_FL_FIN) break;
        o += (uint32_t)l;
        if (banco_de(o) != banco_de(o - 1)) break;
    }
}
static void marca_codigo(struct cap *c, const struct region *rg, uint32_t nr, uint8_t *codigo, uint8_t *etiq)
{
    uint32_t nb = c->n / 8 + 1;
    struct mc q; dzero(&q, sizeof q); q.c = c; q.codigo = codigo; q.dentro = codigo + nb; q.etiq = etiq; q.cap = 65536;
    q.en_rg = (uint8_t *)deco_alloc(nb); q.mirado = (uint8_t *)deco_alloc(nb); q.pila = (uint32_t *)deco_alloc(q.cap * 4);
    if (!c->tabw) c->tabw = (uint8_t *)deco_alloc(nb);
    c->estaticos = c->vectores = c->tablas = c->entradas = 0;
    if (q.en_rg && q.mirado && q.pila && c->tabw) {
        dzero(q.en_rg, nb); dzero(q.mirado, nb); dzero(c->tabw, nb);
        for (uint32_t i = 0; i < nr; i++) for (uint32_t k = 0; k < rg[i].len; k++) pon_bit(q.en_rg, rg[i].off + k);
        for (uint32_t o = c->n - 11; o < c->n; o++) pon_bit(q.en_rg, o);  /* la cabecera (detras del salto del arranque) */
        for (uint32_t o = 0; o < c->n; o++) if (bit(c->ini_b, o) && !bit(q.en_rg, o) && !bit(q.mirado, o)) { traza_cod(&q, o); while (q.np) { uint32_t t = q.pila[--q.np]; if (!bit(q.mirado, t)) traza_cod(&q, t); } }
        uint32_t ar = c->n - 16;                                       /* el salto del arranque, en $FFFF0 */
        if (!bit(q.mirado, ar)) { traza_cod(&q, ar); if (bit(codigo, ar)) c->vectores++; }
        while (q.np) { uint32_t t = q.pila[--q.np]; if (!bit(q.mirado, t)) traza_cod(&q, t); }
    }
    if (q.pila) deco_free(q.pila);
    if (q.en_rg) deco_free(q.en_rg);
    if (q.mirado) deco_free(q.mirado);
}

/* ---------------------------------------------------------------- el codigo */
struct gen { struct cap *c; const uint8_t *etiq; uint32_t o; int intento; char nom[24]; };
static void nombre_etiq(const struct cap *c, char *o, uint32_t off)
{
    struct tx t; dzero(&t, sizeof t);
    tx_c(&t, 'L'); tx_hex(&t, banco_de(off), 2); tx_c(&t, '_'); tx_hex(&t, ip_de(c, off), 4);
    dcp(o, t.d ? t.d : "L", 24); tx_libera(&t);
}
static const char *etiqueta(void *ctx, uint32_t d)
{
    struct gen *gn = (struct gen *)ctx;
    if (gn->intento) return 0;
    uint32_t t = off_ip(gn->c, banco_de(gn->o), (uint16_t)d);
    if (t == NADA || !bit(gn->etiq, t)) return 0;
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
    uint32_t tot[COB_N] = { 0 }, ej = 0, n = c->n;
    for (uint32_t u = 0; u < c->nu; u++) for (int k = 0; k < COB_N; k++) tot[k] += cob[u * COB_N + k];
    for (uint32_t i = 0; i < c->n; i++) if (bit(c->ejec, i)) ej++;
    tx_pon(&t, "# cobertura.txt: cu\303\241nto de la ROM ha entendido el Deconstructor de SOMA\n\n");
    tx_pon(&t, "c\303\263mo se jug\303\263:\n  30 segundos con los botones a ratos (1.800 cuadros)\n");
    tx_pon(&t, "  y despu\303\251s, explorando por ramas: "); tx_num(&t, c->cuadros_expl); tx_pon(&t, " cuadros en "); tx_num(&t, c->tramos);
    tx_pon(&t, " tramos de 4 s; "); tx_num(&t, c->tramos_nuevos); tx_pon(&t, " dieron c\303\263digo nuevo y de ellos salieron "); tx_num(&t, c->ramas);
    tx_pon(&t, " ramas (partidas guardadas)\n");
    tx_pon(&t, "  instrucciones ejecutadas: "); tx_num(&t, c->nejec); tx_pon(&t, " ("); tx_num(&t, c->ejec_base); tx_pon(&t, " en los 30 segundos y ");
    tx_num(&t, c->nejec - c->ejec_base); tx_pon(&t, " m\303\241s explorando)\n\n");
    tx_pon(&t, "lo que se sigui\303\263 sin ejecutarlo:\n");
    tx_pon(&t, "  instrucciones encontradas siguiendo el c\303\263digo: "); tx_num(&t, c->estaticos); tx_c(&t, '\n');
    tx_pon(&t, "  el salto del arranque, si lleva a c\303\263digo no ejecutado: "); tx_num(&t, c->vectores); tx_c(&t, '\n');
    tx_pon(&t, "  tablas de saltos (jmp/call word [bx+tabla]): "); tx_num(&t, c->tablas); tx_pon(&t, "; "); tx_num(&t, c->entradas); tx_pon(&t, " entradas en total\n\n");
    tx_pon(&t, "en toda la ROM ("); tx_num(&t, n); tx_pon(&t, " bytes):\n");
    static const char *const NOM[COB_N] = { "c\303\263digo (instrucciones)", "tablas de saltos", "gr\303\241ficos (PNG editables)", "datos sin saber qu\303\251 son" };
    for (int k = 0; k < COB_N; k++) { tx_pon(&t, "  "); pct(&t, tot[k], n); tx_c(&t, ' '); tx_pon(&t, NOM[k]); tx_pon(&t, " ("); tx_num(&t, tot[k]); tx_pon(&t, " bytes)\n"); }
    tx_pon(&t, "  "); pct(&t, ej, n); tx_pon(&t, " se ejecut\303\263 al jugar\n\n");
    tx_pon(&t, "banco a banco de 64 KB (c\303\263digo, tablas, gr\303\241ficos, datos, ejecutado; la IP del principio):\n");
    for (uint32_t u = 0; u < c->nu; u++) {
        uint32_t ini = u * UNIDAD, fin = ini + UNIDAD > c->n ? c->n : ini + UNIDAD, eb = 0;
        for (uint32_t i = ini; i < fin; i++) if (bit(c->ejec, i)) eb++;
        tx_pon(&t, "  banco_"); tx_hex(&t, u, 2); tx_c(&t, ':');
        for (int k = 0; k < COB_N; k++) pct(&t, cob[u * COB_N + k], fin - ini);
        tx_pon(&t, "   ej."); pct(&t, eb, fin - ini); tx_pon(&t, "   $"); tx_hex(&t, c->org[u & 255], 4); tx_c(&t, '\n');
    }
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
    for (uint32_t o = 0; o < c->n; o++) if (bit(etiq, o) && !bit(codigo, o) && !(c->tabw && bit(c->tabw, o))) quita_bit(etiq, o);
    struct gen gn; dzero(&gn, sizeof gn); gn.c = c; gn.etiq = etiq; gn.intento = intento;
    uint32_t ir = 0;
    for (uint32_t u = 0; u < c->nu; u++) {
        uint32_t ini = u * UNIDAD, fin = ini + UNIDAD > c->n ? c->n : ini + UNIDAD;
        struct tx t; dzero(&t, sizeof t);
        tx_pon(&t, "; codigo/banco_"); tx_hex(&t, u, 2); tx_pon(&t, ".asm: el banco "); tx_num(&t, u); tx_pon(&t, " de la ROM (64 KB, $"); tx_hex(&t, ini, 6);
        tx_pon(&t, "-$"); tx_hex(&t, fin - 1, 6); tx_pon(&t, "), con la IP en que se ejecuta (NEC V30MZ).\n");
        tx_pon(&t, "; Hecho por el Deconstructor de SOMA. Lo que se ejecut\303\263 al jugar (y lo que se sigue de ah\303\255) va como instrucciones;\n");
        tx_pon(&t, "; lo dem\303\241s, como datos (db). Las etiquetas (L03_1234) son destinos: banco 3, IP $1234. Las cifras dicen el tama\303\261o\n");
        tx_pon(&t, "; ($12 un byte, $1234 dos) y .d, la forma con el destino en el registro. Se puede editar: \302\253Reconstruir\302\273 lo monta.\n\n");
        tx_pon(&t, "    rom $"); tx_hex(&t, ini, 6); tx_pon(&t, "\n    org $"); tx_hex(&t, c->org[u & 255], 4); tx_pon(&t, "\n\n");
        uint8_t pend[16]; uint32_t np = 0;
        while (ir < nr && rg[ir].off + rg[ir].len <= ini) ir++;
        for (uint32_t o = ini; o < fin; ) {
            int en_rg = ir < nr && rg[ir].off == o;
            uint32_t sig = ir < nr && rg[ir].off < fin ? rg[ir].off : fin;
            int tw = !en_rg && c->tabw && bit(c->tabw, o) && o + 2 <= sig;
            int l = 0; uint32_t de; int fl;
            if (!en_rg && !tw && bit(codigo, o)) { l = instr_ok(c, o, &de, &fl); if (o + (uint32_t)l > sig) l = 0; for (int x = 1; x < l; x++) if (c->tabw && bit(c->tabw, o + (uint32_t)x)) l = 0; }
            int lab = !intento && !en_rg && (l || tw) && bit(etiq, o);
            if ((en_rg || tw || l || np == 16 || o == c->n - 16 || o == c->n - 11) && np) { dato_linea(&t, pend, np); r->datos += np; cob[u * COB_N + COB_DATOS] += np; np = 0; }
            if (lab) { char e[24]; nombre_etiq(c, e, o); tx_pon(&t, e); tx_pon(&t, ":\n"); }
            if (o == c->n - 16) tx_pon(&t, "    ; el arranque ($FFFF0) y la cabecera: el editor, si es para la Color, el n\303\272mero, la versi\303\263n, el tama\303\261o,\n    ; la memoria de partidas, en vertical o no, el reloj y la suma (que se rehace al montar)\n");
            if (en_rg) {
                tx_pon(&t, "    incpng \""); tx_pon(&t, rg[ir].archivo); tx_pon(&t, "\", "); tx_pon(&t, FMT_NOM[rg[ir].fmt]); tx_pon(&t, ", "); tx_num(&t, rg[ir].ntejas); tx_c(&t, '\n');
                cob[u * COB_N + COB_GRAF] += rg[ir].len;
                o += rg[ir].len; ir++; continue;
            }
            if (tw) {
                uint16_t dd = (uint16_t)(c->rom[o] | c->rom[o + 1] << 8); uint32_t tt = off_ip(c, u, dd);
                tx_pon(&t, "    dw ");
                if (!intento && tt != NADA && bit(etiq, tt)) { char e1[24]; nombre_etiq(c, e1, tt); tx_pon(&t, e1); } else { tx_c(&t, '$'); tx_hex(&t, dd, 4); }
                tx_pon(&t, "    ; tabla de saltos\n");
                cob[u * COB_N + COB_TABLA] += 2; o += 2; continue;
            }
            if (l) {
                char ins[128]; gn.o = o; v30_dis(c->rom + o, fin - o, ip_de(c, o), ins, sizeof ins, etiqueta, &gn, 0, 0);
                tx_pon(&t, "    "); tx_pon(&t, ins); tx_c(&t, '\n');
                cob[u * COB_N + COB_CODIGO] += (uint32_t)l;
                r->instrucciones++; o += (uint32_t)l; continue;
            }
            pend[np++] = c->rom[o]; o++;
        }
        if (np) { dato_linea(&t, pend, np); r->datos += np; cob[u * COB_N + COB_DATOS] += np; }
        char ruta[40]; struct tx rn; dzero(&rn, sizeof rn); tx_pon(&rn, "codigo/banco_"); tx_hex(&rn, u, 2); tx_pon(&rn, ".asm"); dcp(ruta, rn.d ? rn.d : "", sizeof ruta); tx_libera(&rn);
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

/* ---------------------------------------------------------------- la suma de la cabecera */
static uint16_t suma_ws(const uint8_t *rom, uint32_t n) { uint16_t s = 0; for (uint32_t i = 0; i + 2 < n; i++) s = (uint16_t)(s + rom[i]); return s; }
void deco_ws_sumas(uint8_t *rom, uint32_t n) { if (n < 16) return; uint16_t s = suma_ws(rom, n); rom[n - 2] = (uint8_t)s; rom[n - 1] = (uint8_t)(s >> 8); }

/* ---------------------------------------------------------------- todo */
static const char *const LEEME =
    "El Deconstructor de SOMA (WonderSwan)\n"
    "=====================================\n\n"
    "Esta carpeta es un juego desmontado. Con ella se vuelve a montar la ROM: en la ficha del juego, \302\253Reconstruir\302\273\n"
    "(o en la Terminal: megadrive reconstruye <juego>). Sin tocar nada, la ROM sale id\303\251ntica a la original.\n\n"
    "juego.txt      los datos del juego (la cabecera de los \303\272ltimos 16 bytes: editor, n\303\272mero, Color o no, suma) y su ficha\n"
    "mapa.txt       qu\303\251 hay en cada trozo de la ROM y en qu\303\251 archivo. No lo cambies.\n"
    "codigo/        el programa en ensamblador del NEC V30MZ (un 80186, sintaxis de Intel), un archivo por banco de 64 KB, con la\n"
    "               IP en que se ejecuta. Lo que se ejecut\303\263 al jugar va como instrucciones; lo dem\303\241s, como datos (db). Las cifras\n"
    "               de los n\303\272meros dicen su tama\303\261o ($12 o $1234) y .d marca la forma con el destino en el registro.\n"
    "               Se puede editar. Directivas: rom, org, db, dw, ds, incpng, incbin.\n"
    "tiles/         las casillas que est\303\241n en la ROM, 16 por fila: las de 2 bits en 4 grises; las de 4 (de la Color) en 16 grises.\n"
    "               Se pueden editar: al montar, cada casilla vuelve a su sitio.\n"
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
    if (c->ipc) deco_free(c->ipc);
    if (c->ipn) deco_free(c->ipn);
    if (c->dmap) deco_free(c->dmap);
    if (c->tv) deco_free(c->tv);
    if (c->tvh) deco_free(c->tvh);
    if (c->wav) deco_free(c->wav);
    if (c->tabw) deco_free(c->tabw);
    for (uint32_t i = 0; i < c->nfotos; i++) deco_free(c->foto[i].px);
}
void deco_ws_suelta(void *cap) { struct cap *c = (struct cap *)cap; if (c) { libera_cap(c); deco_free(c); } }

int deco_ws_deshace(const uint8_t *rom, uint32_t n, const char *nombre, const char *ficha, const struct deco_es *es,
                    struct mfs *m, struct deco_res *r, char *err, uint32_t cap_err, int intento, void **captura)
{
    if (!ws_cabecera(rom, n) || n > WS_ROM_MAX) { derr(err, cap_err, "Esta ROM no es de WonderSwan (su tama\303\261o no es de bancos de 64 KB, o no acaba con el salto del arranque).", "", ""); return DECO_E_ROM; }
    struct cap *c = (struct cap *)*captura;
    if (c) for (uint32_t i = 0; i < c->ntv; i++) c->tv[i].off = -1;
    else {
        c = (struct cap *)deco_alloc((uint32_t)sizeof *c);
        if (!c) return DECO_E_MEMORIA;
        dzero(c, sizeof *c);
        c->rom = rom; c->n = n; c->nu = n / UNIDAD;
        c->s = (struct ws *)deco_alloc((uint32_t)sizeof(struct ws));
        c->ejec = (uint8_t *)deco_alloc(n / 8 + 1); c->ini_b = (uint8_t *)deco_alloc(n / 8 + 1);
        c->ipc = (uint32_t (*)[4])deco_alloc(c->nu * 16); c->ipn = (uint32_t (*)[4])deco_alloc(c->nu * 16);
        c->dmap_cap = 16384; c->dmap = (uint32_t *)deco_alloc(c->dmap_cap * 8);
        c->tv = (struct tv *)deco_alloc(TV_MAX * (uint32_t)sizeof(struct tv)); c->tvh_cap = TV_MAX * 2; c->tvh = (uint32_t *)deco_alloc(c->tvh_cap * 4);
        if (!c->s || !c->ejec || !c->ini_b || !c->ipc || !c->ipn || !c->dmap || !c->tv || !c->tvh) { libera_cap(c); deco_free(c); return DECO_E_MEMORIA; }
        dzero(c->s, sizeof(struct ws)); dzero(c->ejec, n / 8 + 1); dzero(c->ini_b, n / 8 + 1); dzero(c->ipc, c->nu * 16); dzero(c->ipn, c->nu * 16);
        dzero(c->dmap, c->dmap_cap * 8); dzero(c->tvh, c->tvh_cap * 4);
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
    r->rom_tam = n; r->tiles_vistos = c->ntv; r->fondos = c->nfotos;
    int fallo = 0;
    for (uint32_t i = 0; i < nr && !fallo; i++) {
        uint32_t w, h; uint32_t *px = hoja_hace(FMT_TEJA[rg[i].fmt], rom + rg[i].off, rg[i].ntejas, rg[i].fmt == F2 ? grises4() : grises16(), &w, &h);
        if (!px || mfs_png(m, rg[i].archivo, px, w, h)) fallo = 1;
        if (px) deco_free(px);
        r->graficos++; r->tiles_rom += rg[i].ntejas;
    }
    {   uint32_t nf = 0; for (uint32_t i = 0; i < c->ntv; i++) if (c->tv[i].off < 0) nf++;
        r->tiles_fuera = nf; }
    for (uint32_t i = 0; i < c->nfotos && !fallo; i++) {
        struct tx rn; dzero(&rn, sizeof rn); tx_pon(&rn, "fotos/foto_"); tx_num(&rn, i + 1); tx_pon(&rn, ".png");
        char ruta[48]; dcp(ruta, rn.d ? rn.d : "", sizeof ruta); tx_libera(&rn);
        if (mfs_png(m, ruta, c->foto[i].px, (uint32_t)c->foto[i].w, (uint32_t)c->foto[i].h)) fallo = 1;
    }
    if (!fallo) { if (es->fase) es->fase(es->ctx, DECO_F_SONIDO, 0); r->musicas = musica(c, m); }
    struct tx mapa; dzero(&mapa, sizeof mapa);
    const uint8_t *hd = rom + n - 16; int bien = suma_ws(rom, n) == (uint16_t)(hd[14] | hd[15] << 8);
    if (!fallo) {
        if (es->fase) es->fase(es->ctx, DECO_F_CODIGO, 0);
        tx_pon(&mapa, "# mapa.txt: lo que lee el Deconstructor de SOMA para volver a montar la ROM. No lo cambies.\n");
        tx_pon(&mapa, "formato: 1\nconsola: ws\nrom: "); tx_num(&mapa, n); tx_pon(&mapa, "\ncpu: v30\n");
        tx_pon(&mapa, bien ? "sumas: si\n" : "sumas: no   (la ROM original no la tra\303\255a bien: se deja como est\303\251)\n");
        struct tx cod; dzero(&cod, sizeof cod);
        if (hace_codigo(c, rg, nr, m, intento, r, &cod)) fallo = 1;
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
        struct tx t; dzero(&t, sizeof t);
        tx_pon(&t, "# juego.txt: hecho por el Deconstructor de SOMA (formato 1)\n");
        tx_pon(&t, "titulo: "); tx_pon(&t, nombre); tx_pon(&t, hd[7] & 1 ? "\nconsola: WonderSwan Color\n" : "\nconsola: WonderSwan\n");
        tx_pon(&t, "tama\303\261o: "); tx_num(&t, n); tx_pon(&t, " bytes ("); tx_num(&t, c->nu); tx_pon(&t, " bancos de 64 KB)\ncrc32: "); tx_hex(&t, deco_crc32(rom, n), 8); tx_pon(&t, "\nsha256: "); tx_sha(&t, rom, n); tx_c(&t, '\n');
        tx_pon(&t, "arranque: jmp far $"); tx_hex(&t, (uint32_t)(hd[3] | hd[4] << 8), 4); tx_c(&t, ':'); tx_c(&t, '$'); tx_hex(&t, (uint32_t)(hd[1] | hd[2] << 8), 4);
        tx_pon(&t, "\neditor: $"); tx_hex(&t, hd[6], 2); tx_pon(&t, "; juego: $"); tx_hex(&t, hd[8], 2); tx_pon(&t, "; versi\303\263n: "); tx_num(&t, hd[9]);
        tx_pon(&t, "; memoria de partidas: $"); tx_hex(&t, hd[11], 2); tx_pon(&t, hd[12] & 1 ? "; en vertical" : "; en horizontal");
        tx_pon(&t, "\nsuma: $"); tx_hex(&t, (uint32_t)(hd[14] | hd[15] << 8), 4); tx_pon(&t, bien ? " (bien)\n" : " (no cuadra)\n");
        tx_pon(&t, "\n# c\303\263mo se hizo\njugado: "); tx_num(&t, CUADROS); tx_pon(&t, " cuadros (30 segundos) con los botones a ratos, y ");
        tx_num(&t, c->cuadros_expl); tx_pon(&t, " explorando por ramas ("); tx_num(&t, c->ramas); tx_pon(&t, " partidas guardadas); ver cobertura.txt\n");
        tx_pon(&t, "ejecutado: "); tx_num(&t, r->ejecutado); tx_pon(&t, " bytes de la ROM\ninstrucciones: "); tx_num(&t, r->instrucciones); tx_pon(&t, "\ndatos: "); tx_num(&t, r->datos); tx_pon(&t, " bytes\n");
        tx_pon(&t, "graficos: "); tx_num(&t, r->graficos); tx_pon(&t, " regiones, "); tx_num(&t, r->tiles_rom); tx_pon(&t, " casillas (de "); tx_num(&t, r->tiles_vistos); tx_pon(&t, " vistas; "); tx_num(&t, r->tiles_fuera); tx_pon(&t, " no est\303\241n tal cual en la ROM)\n");
        tx_pon(&t, "fotos: "); tx_num(&t, c->nfotos); tx_pon(&t, "\nmusica: "); tx_num(&t, r->musicas); tx_pon(&t, " escenas\n");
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
            if (c->nfotos) { const struct foto *f = &c->foto[c->nfotos - 1]; uint32_t fw = (uint32_t)f->w, fh = (uint32_t)f->h, dw = fw > fh ? 224 : 144, dh = fw > fh ? 144 : 224 > 172 ? 172 : 224;
                             for (uint32_t y = 0; y < dh; y++) for (uint32_t x = 0; x < dw; x++) px[(4 + y) * W + 4 + x] = f->px[(y * fh / dh) * fw + x * fw / dw]; }
            if (mfs_png(m, "vista_previa.png", px, W, H)) fallo = 1;
            if (!intento) { if (r->previa) deco_free(r->previa); r->previa = px; r->prev_w = W; r->prev_h = H; } else deco_free(px);
        }
    }
    deco_free(rg);
    if (fallo) { derr(err, cap_err, "Sin memoria para hacer la carpeta.", "", ""); return DECO_E_MEMORIA; }
    return 0;
}
