/* SOMA_787_DECO_NG: la Neo Geo en el Deconstructor (ver deco.h). Un juego de Neo Geo es un .neo: una cabecera de 4 KB y detras sus
 * ROM: P (el programa del 68000), S (la capa fija), M (el programa del Z80, el del sonido), V1 y V2 (las muestras ADPCM) y C (los
 * sprites). Como en la Mega Drive (deco_md.c, de donde sale lo del 68000) y la Master System (el Z80):
 *  1. Se juega con la BIOS del jugador (deco_pide_bios; SOMA_1402: si no hay, con la de SOMA), 30 segundos con el mando a ratos (Start, A, B, C, D)
 *     y luego por ramas. ng.c avisa de cada instruccion del 68000 y del Z80.
 *  2. P: un archivo por cada 64 KB (codigo/p_XX.asm), con la direccion en que se ve: el primer mega en $000000 y el segundo en
 *     $200000 (los demas megas, los bancos que se cambian, como datos en un archivo aparte). Lo ejecutado y lo que se sigue de ahi
 *     (los vectores, las entradas de la cabecera de la Neo Geo en $122-$134 y las tablas de saltos) va como instrucciones.
 *  3. M: el Z80 (codigo/m.asm, con la directiva "cpu z80"): la parte fija ($0000-$7FFF), lo ejecutado y lo que se sigue de ahi.
 *  4. S y C son todo graficos: salen enteros en PNG editables (tiles/fija_XX.png, 8x8, y tiles/sprites_XXX.png, 16x16; 16
 *     colores en grises), con los formatos neofix y neospr de incpng. V1 y V2, en muestras/ (incbin).
 *  5. Fotos de la pantalla, lo que sono (WAV) y cobertura.txt. */
#include "deco.h"
#include "deco_int.h"
#include "ng.h"

#define CUADROS   1800
#define EXPLORA_CUADROS 7200
#define TRAMO     240
#define RAMAS     12
#define QUIETOS   10
#define TABLA_MAX 256
#define ARCH_TAM  0x10000u
#define FOTOS     4
#define CAB       4096u                                               /* la cabecera del .neo */
#define S_HOJA    0x8000u                                             /* una hoja de la capa fija: 1024 letras */
#define C_HOJA    0x20000u                                            /* una hoja de sprites: 1024 de 16x16 */

enum { TB_L = 1, TB_W };
struct tabla { uint32_t off, n, base; int tipo; };
struct foto { uint32_t *px; int w, h; };
struct cap {
    struct ng *s; const uint8_t *todo; uint32_t todo_n; struct ng_neo h;
    uint8_t *v; const uint8_t *rom; uint32_t n;                       /* la ROM P como la ve el 68000: $000000 y $200000 (el hueco, a $FF) */
    uint32_t p_tam, p_dir2;                                           /* p_dir2: lo que hay del segundo mega en $200000 */
    uint8_t *ini;                                                     /* bits: inicio de instruccion ejecutada (en v) */
    uint8_t *zini; uint32_t m_fija;                                   /* el Z80: inicios ejecutados en la parte fija de M */
    struct foto foto[FOTOS]; uint32_t nfotos;
    int16_t *wav; uint32_t nwav, capwav;
    uint32_t nejec, ejec_base, nzejec, cuadros_expl, tramos, tramos_nuevos, ramas;
    uint32_t estaticos, vectores, tablas, entradas, zestaticos;
    struct tabla *tab; uint32_t ntab, tab_cap; uint8_t *tabmap;
    uint8_t *der;                                                     /* SOMA_1421_NEOGEO_CALIBRA: el .neo con la P derecha, si la trae como MAME (los bytes de cada palabra cambiados) */
    uint8_t *bios;                                                    /* SOMA_1402: se jugo con la de SOMA (0: con la del jugador) */
};
static int bit(const uint8_t *m, uint32_t i) { return m[i >> 3] >> (i & 7) & 1; }
static void pon_bit(uint8_t *m, uint32_t i) { m[i >> 3] |= (uint8_t)(1u << (i & 7)); }
static void quita_bit(uint8_t *m, uint32_t i) { m[i >> 3] &= (uint8_t)~(1u << (i & 7)); }
static const uint32_t *grises16(void) { static uint32_t g[16]; for (int i = 0; i < 16; i++) { uint32_t v = (uint32_t)(255 - i * 255 / 15); g[i] = 0xFF000000u | v << 16 | v << 8 | v; } return g; }
/* el sitio en el .neo de una direccion de v (sin el hueco); NADA si es el hueco */
static uint32_t neo_de(const struct cap *c, uint32_t a) { return a < 0x100000u ? (a < c->p_tam ? CAB + a : 0xFFFFFFFFu) : a >= 0x200000u && a - 0x200000u < c->p_dir2 ? CAB + 0x100000u + (a - 0x200000u) : 0xFFFFFFFFu; }

/* ---------------------------------------------------------------- jugar */
static void traza68(void *ctx, uint32_t pc)
{
    struct cap *c = (struct cap *)ctx; struct ng *s = c->s;
    pc &= 0xFFFFFF;
    if (pc & 1) return;
    if (pc < 0x100000u) { if (pc < 0x80 && !s->vec_cart) return; if (pc >= c->p_tam) return; }
    else if (pc >= 0x200000u && pc < 0x300000u) { if (s->p_tam > 0x200000u && s->p_banco) return; if (pc - 0x200000u >= c->p_dir2) return; }
    else return;
    if (!bit(c->ini, pc)) { pon_bit(c->ini, pc); c->nejec++; }
}
static void trazaz(void *ctx, uint16_t pc)
{
    struct cap *c = (struct cap *)ctx;
    if (pc < c->m_fija && !bit(c->zini, pc)) { pon_bit(c->zini, pc); c->nzejec++; }
}
static uint16_t mando(uint32_t f)
{
    if (f < 120) return 0;
    uint32_t k = f - 120; uint16_t b = 0;
    if ((k < 600 && k % 120 < 6) || k % 400 < 6) b |= NG_START;
    if (k > 200 && k % 37 < 4) b |= NG_A;
    if (k > 300 && k % 89 < 3) b |= NG_B;
    if (k > 400 && k % 113 < 3) b |= NG_C;
    if (k > 240) { uint32_t m = (k / 30) % 8; b |= (uint16_t)(m < 4 ? NG_DCHA : m == 4 ? NG_IZQ : m == 5 ? NG_ARRIBA : m == 6 ? NG_ABAJO : 0); }
    return b;
}
static void un_cuadro(struct cap *c, uint16_t b) { c->s->mandos[0] = b; ng_cuadro(c->s); }
static void foto(struct cap *c)
{
    if (c->nfotos >= FOTOS) return;
    uint32_t w = NG_ANCHO, h = NG_ALTO, *px = (uint32_t *)deco_alloc(w * h * 4); if (!px) return;
    for (uint32_t i = 0; i < w * h; i++) px[i] = 0xFF000000u | c->s->pantalla[i];
    c->foto[c->nfotos].px = px; c->foto[c->nfotos].w = (int)w; c->foto[c->nfotos].h = (int)h; c->nfotos++;
}
static uint32_t azar(uint32_t *s) { uint32_t x = *s; x ^= x << 13; x ^= x >> 17; x ^= x << 5; return *s = x ? x : 0x2545F491u; }
static const uint16_t COMBOS[] = { 0, NG_A, NG_B, NG_C, NG_D, NG_START, NG_SELECT, NG_DCHA, NG_IZQ, NG_ARRIBA, NG_ABAJO, NG_DCHA | NG_A, NG_IZQ | NG_B,
                                   NG_ARRIBA | NG_C, NG_ABAJO | NG_A, NG_A | NG_B, NG_A, NG_DCHA };
static int explora(struct cap *c, const struct deco_es *es)
{
    struct ng *s = c->s;
    uint32_t tam = ng_estado_tam();
    uint8_t *est[RAMAS]; uint32_t pts[RAMAS], usos[RAMAS]; int k_n = 0;
    est[0] = (uint8_t *)deco_alloc(tam); uint8_t *hall = (uint8_t *)deco_alloc(tam);
    if (!est[0] || !hall) { if (est[0]) deco_free(est[0]); if (hall) deco_free(hall); return 0; }
    if (!ng_estado_guarda(s, est[0], tam)) { deco_free(est[0]); deco_free(hall); return 0; }
    pts[0] = 1; usos[0] = 0; k_n = 1;
    int ult = 0;
    uint32_t sem = 0x9E3779B9u ^ c->todo_n ^ (uint32_t)c->rom[c->p_tam / 2] << 8, quietos = 0;
    int16_t tmp[2048];
    ng_son_pon_salida(&s->son, 0);
    while (c->cuadros_expl + TRAMO <= EXPLORA_CUADROS && quietos < QUIETOS) {
        if (es->cancela && es->cancela(es->ctx)) { for (int i = 0; i < k_n; i++) deco_free(est[i]); deco_free(hall); return DECO_E_CANCELA; }
        if (es->fase) es->fase(es->ctx, DECO_F_JUEGA, (int)((CUADROS + c->cuadros_expl) * 100 / (CUADROS + EXPLORA_CUADROS)));
        int k = 0;
        for (int i = 1; i < k_n; i++) if ((uint64_t)pts[i] * (usos[k] + 1) > (uint64_t)pts[k] * (usos[i] + 1)) k = i;
        if (c->tramos & 1) k = ult;
        if (ng_estado_carga(s, est[k], tam)) break;
        usos[k]++;
        uint32_t antes = c->nejec + c->nzejec, visto = antes, dura = 0; uint16_t bot = 0; int hay = 0;
        for (uint32_t f = 0; f < TRAMO; f++) {
            if (!dura) { uint32_t r = azar(&sem); dura = 4 + r % 28; bot = COMBOS[(r >> 8) % (sizeof COMBOS / sizeof COMBOS[0])]; }
            dura--;
            un_cuadro(c, bot);
            while (ng_son_saca(&s->son, tmp, 1024) > 0) { }
            if (c->nejec + c->nzejec != visto) { visto = c->nejec + c->nzejec; hay = ng_estado_guarda(s, hall, tam) != 0; }
        }
        c->cuadros_expl += TRAMO; c->tramos++;
        uint32_t nuevos = c->nejec + c->nzejec - antes;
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
    struct ng *s = c->s;
    uint32_t bn = 0;
    const uint8_t *bios = deco_pide_bios ? deco_pide_bios("neo-geo.rom", &bn) : 0;
    if (!bios || !ng_pieza_valida(NGP_BIOS, bios, bn)) {                /* SOMA_1402_NEOGEO_BIOS: la de SOMA */
        if (!(c->bios = (uint8_t *)deco_alloc(NG_BIOS_TAM))) return DECO_E_MEMORIA;
        ng_bios_soma(c->bios, 0); bios = c->bios; bn = NG_BIOS_TAM;
    }
    const uint8_t *pz[NGP_N] = { bios, 0, 0, 0 }; uint32_t ptam[NGP_N] = { bn, 0, 0, 0 };
    if (ng_carga(s, c->todo, c->todo_n, pz, ptam, 0)) return DECO_E_ROM;
    ng_son_pon_salida(&s->son, 44100);
    s->deco_traza = traza68; s->deco_ztraza = trazaz; s->deco_ctx = c;
    int16_t tmp[4096];
    for (uint32_t f = 0; f < CUADROS; f++) {
        if (es->cancela && es->cancela(es->ctx)) return DECO_E_CANCELA;
        if (es->fase && f % 60 == 0) es->fase(es->ctx, DECO_F_JUEGA, (int)(f * 100 / (CUADROS + EXPLORA_CUADROS)));
        int fotea = f == 300 || f == 700 || f == 1200 || f == 1790;
        s->destino = fotea ? s->pantalla : 0;
        un_cuadro(c, mando(f));
        if (fotea) foto(c);
        for (;;) {
            int k = ng_son_saca(&s->son, tmp, 2048); if (k <= 0) break;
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
    s->deco_traza = 0; s->deco_ztraza = 0;
    return x;
}

/* ---------------------------------------------------------------- el 68000 (como en la Mega Drive) */
struct region { uint32_t off, len; };
struct gen { struct cap *c; const uint8_t *etiq; int intento; char nom[16]; };
static void nombre_etiq(char *o, uint32_t off) { struct tx t; dzero(&t, sizeof t); tx_pon(&t, "L_"); tx_hex(&t, off, 6); dcp(o, t.d ? t.d : "L", 16); tx_libera(&t); }
static const char *etiqueta(void *ctx, uint32_t d)
{
    struct gen *gn = (struct gen *)ctx;
    if (!gn || gn->intento || d >= gn->c->n || !gn->etiq || !bit(gn->etiq, d)) return 0;
    nombre_etiq(gn->nom, d); return gn->nom;
}
/* una instruccion en o que se puede escribir (su texto vuelve a dar sus bytes). Su largo, 0 si no */
static int instr_ok_t(const struct cap *c, uint32_t o, uint32_t hasta, uint32_t *destino, int *flujo, char *t)
{
    if (o & 1 || o >= hasta) return 0;
    uint32_t de; int l = m68_dis(c->rom + o, hasta - o, o, t, 160, 0, 0, &de);
    if (!l) return 0;
    uint8_t b[24]; const char *e = 0; int k = m68_ensambla(t, o, 0, 0, b, &e);
    if (k != l || e) return 0;
    for (int i = 0; i < l; i++) if (b[i] != c->rom[o + (uint32_t)i]) return 0;
    if (destino) *destino = de;
    if (flujo) {                                                         /* 0 sigue, 1 salta y sigue (condicional, llamada), 2 no sigue */
        *flujo = 0;
        if ((t[0] == 'r' && t[1] == 't') || (t[0] == 'j' && t[1] == 'm' && t[2] == 'p') || (t[0] == 'b' && t[1] == 'r' && t[2] == 'a') || (t[0] == 's' && t[1] == 't' && t[2] == 'o' && t[3] == 'p') || (t[0] == 'i' && t[1] == 'l')) *flujo = 2;
        else if (de != 0xFFFFFFFFu && (t[0] == 'b' || (t[0] == 'd' && t[1] == 'b') || (t[0] == 'j' && t[1] == 's'))) *flujo = 1;
    }
    return l;
}
static int instr_ok(const struct cap *c, uint32_t o, uint32_t hasta, uint32_t *destino, int *flujo) { char t[160]; return instr_ok_t(c, o, hasta, destino, flujo, t); }
/* SOMA_776_DECO_MD_COMPLETO: seguir el codigo sin ejecutarlo. Se recorre en orden lo que se ejecuto (cada tramo seguido, como
 * se escribio), despues los vectores del 68000 y lo que se va encontrando: destinos de saltos y llamadas, y las tablas de saltos.
 * Para las tablas se lleva, en cada tramo, que tabla hay en cada registro:
 *   lea tabla(pc),an / lea (tabla).l,an                  an apunta a una tabla
 *   movea.l d(an,xn),am / movea.l tabla(pc,xn),am         am sale de una tabla de direcciones: jmp (am) o jsr (am) la usan
 *   move.w d(an,xn),dm / move.w tabla(pc,xn),dm           dm sale de una tabla de desplazamientos: jmp/jsr base(pc,dm.w) o d(an,dm.w)
 *   jmp/jsr tabla(pc,xn) sin lo anterior                   la tabla son instrucciones bra.w (o jmp (x).l) seguidas
 * y cmpi.w #n,dn delante dice cuantas entradas hay (n+1). Una entrada vale si lleva a algo que se puede escribir como instruccion
 * (y, en las de direcciones, a algo que empieza como una rutina: tras un rts, o ya ejecutado); la tabla se acaba en la primera
 * que no vale, o donde empieza el codigo al que salta. */
struct reg_t { uint32_t lea[8], tw[8], tl[8], tope[8], cmp[8]; uint8_t edad_cmp[8]; };
static uint16_t be16(const uint8_t *p) { return (uint16_t)(p[0] << 8 | p[1]); }
static uint32_t be32(const uint8_t *p) { return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3]; }
#define NADA 0xFFFFFFFFu
struct mc { struct cap *c; uint8_t *codigo, *dentro, *etiq, *en_rg; uint32_t *pila, np, cap; };
static int libre(struct mc *q, uint32_t o, uint32_t l)
{
    for (uint32_t i = 0; i < l; i++) { uint32_t x = o + i; if (x >= q->c->n || bit(q->codigo, x) || bit(q->dentro, x) || bit(q->en_rg, x) || bit(q->c->tabmap, x)) return 0; }
    return 1;
}
static void empuja(struct mc *q, uint32_t d) { if (q->np < q->cap && !bit(q->codigo, d) && !bit(q->dentro, d)) q->pila[q->np++] = d; }
/* empieza como una rutina: ya se ejecuto, o va detras de rts/rte/jmp/bra, o es link/movem */
static int rutina(const struct cap *c, uint32_t d)
{
    if (bit(c->ini, d)) return 1;
    uint16_t w = be16(c->rom + d), a = be16(c->rom + d - 2);
    return a == 0x4E75 || a == 0x4E73 || (a & 0xFF00) == 0x6000 || w == 0x4E56 || w == 0x48E7 || (be16(c->rom + d - 6) == 0x4EF9) || (be16(c->rom + d - 4) & 0xFF00) == 0x6000;
}
static int destino_ok(struct mc *q, uint32_t d, int de_rutina)
{
    struct cap *c = q->c;
    if (d < 0x200 || d >= c->n || (d & 1) || bit(q->en_rg, d) || bit(c->tabmap, d) || bit(q->dentro, d)) return 0;
    if (bit(q->codigo, d) || bit(c->ini, d)) return 1;
    if (!instr_ok(c, d, c->n, 0, 0)) return 0;
    return !de_rutina || rutina(c, d);
}
/* lee una tabla en off; tipo TB_L (direcciones) o TB_W (desplazamientos desde base). Devuelve las entradas (0: no hay tabla) */
static uint32_t lee_tabla(struct mc *q, uint32_t off, int tipo, uint32_t base, uint32_t tope)
{
    struct cap *c = q->c; uint32_t paso = tipo == TB_L ? 4 : 2, n = 0, menor = NADA;
    if (off & 1 || off < 0x200) return 0;
    if (tope > TABLA_MAX) tope = TABLA_MAX;
    for (uint32_t i = 0; i < c->ntab; i++) if (c->tab[i].off == off) return 0;   /* ya leida */
    for (; n < tope; n++) {
        uint32_t e = off + n * paso;
        if (e + paso > c->n || e >= menor || !libre(q, e, paso)) break;
        uint32_t d = tipo == TB_L ? be32(c->rom + e) : (base + (uint32_t)(int32_t)(int16_t)be16(c->rom + e)) & 0xFFFFFFu;
        if (d >= off && d < e + paso) break;                           /* a la propia tabla: no */
        if (!destino_ok(q, d, tipo == TB_L)) break;
        if (d > off && d < menor) menor = d;
    }
    if (!n) return 0;
    if (c->ntab >= c->tab_cap) {
        uint32_t nc = c->tab_cap ? c->tab_cap * 2 : 64; struct tabla *t = (struct tabla *)deco_alloc(nc * (uint32_t)sizeof *t);
        if (!t) return 0;
        if (c->tab) { dmov(t, c->tab, c->ntab * (uint32_t)sizeof *t); deco_free(c->tab); }
        c->tab = t; c->tab_cap = nc;
    }
    struct tabla *t = &c->tab[c->ntab++]; t->off = off; t->n = n; t->tipo = tipo; t->base = base;
    for (uint32_t i = 0; i < n * paso; i++) pon_bit(c->tabmap, off + i);
    pon_bit(q->etiq, off);
    if (tipo == TB_W) pon_bit(q->etiq, base);
    for (uint32_t k = 0; k < n; k++) {
        uint32_t e = off + k * paso, d = tipo == TB_L ? be32(c->rom + e) : (base + (uint32_t)(int32_t)(int16_t)be16(c->rom + e)) & 0xFFFFFFu;
        pon_bit(q->etiq, d); empuja(q, d);
    }
    c->tablas++; c->entradas += n;
    return n;
}
/* la tabla de instrucciones en base (jmp tabla(pc,dn) sin desplazamientos): bra.w o jmp (x).l seguidos */
static void tabla_bra(struct mc *q, uint32_t base, uint32_t tope)
{
    struct cap *c = q->c; uint32_t n = 0, menor = NADA;
    if (tope > TABLA_MAX) tope = TABLA_MAX;
    uint16_t w0 = base + 6 <= c->n ? be16(c->rom + base) : 0; uint32_t paso = w0 == 0x6000 ? 4 : w0 == 0x4EF9 ? 6 : 0;
    if (!paso) return;
    for (uint32_t o = base; n < tope && o + paso <= c->n && o < menor && be16(c->rom + o) == w0; o += paso, n++) {
        uint32_t d = paso == 4 ? (o + 2 + (uint32_t)(int32_t)(int16_t)be16(c->rom + o + 2)) & 0xFFFFFFu : be32(c->rom + o + 2);
        if (!destino_ok(q, o, 0) || !destino_ok(q, d, 0)) break;
        if (d > base && d < menor) menor = d;
        empuja(q, o);
    }
    if (n) { c->tablas++; c->entradas += n; }
}
/* el registro que escribe una instruccion (por su texto: lo que va tras la ultima coma, o el unico operando): 0-7 d, 8-15 a, -1 */
static int escribe_reg(const char *t)
{
    const char *u = 0, *p = t; int par = 0;
    if ((t[0] == 'c' && t[1] == 'm' && t[2] == 'p') || (t[0] == 't' && t[1] == 's' && t[2] == 't') || (t[0] == 'b' && t[1] == 't' && t[2] == 's')) return -1;
    while (*p && *p != ' ') p++;
    if (!*p) return -1;
    const char *op = p + 1; u = op;
    for (p = op; *p; p++) { if (*p == '(') par++; else if (*p == ')') par--; else if (*p == ',' && !par) u = p + 1; }
    if ((u[0] == 'd' || u[0] == 'a') && u[1] >= '0' && u[1] <= '7' && !u[2]) return (u[0] == 'a' ? 8 : 0) + (u[1] - '0');
    if (u[0] == 's' && u[1] == 'p' && !u[2]) return 15;
    return -1;
}
static void olvida(struct reg_t *r, int k)
{
    if (k < 0) return;
    if (k >= 8) { r->lea[k - 8] = NADA; r->tl[k - 8] = NADA; }
    else { r->tw[k] = NADA; }
}
static void traza_tramo(struct mc *q, uint32_t o)
{
    struct cap *c = q->c; struct reg_t r;
    for (int i = 0; i < 8; i++) { r.lea[i] = r.tw[i] = r.tl[i] = r.cmp[i] = NADA; r.tope[i] = TABLA_MAX; r.edad_cmp[i] = 0; }
    for (int k = 0; k < 4096 && o < c->n; k++) {
        if (bit(q->codigo, o) || bit(q->dentro, o) || bit(c->tabmap, o)) break;    /* ya seguido, o dentro de otra instruccion o tabla */
        uint32_t de = NADA; int fl = 0; char t[160];
        int l = instr_ok_t(c, o, c->n, &de, &fl, t);
        if (!l) break;
        int choca = 0; for (int x = 0; x < l; x++) if (bit(q->en_rg, o + (uint32_t)x) || bit(c->tabmap, o + (uint32_t)x) || (x && bit(q->codigo, o + (uint32_t)x))) choca = 1;
        if (choca) break;
        pon_bit(q->codigo, o);
        if (!bit(c->ini, o)) c->estaticos++;
        for (int x = 1; x < l; x++) pon_bit(q->dentro, o + (uint32_t)x);
        if (de != NADA && de < c->n && !(de & 1)) { pon_bit(q->etiq, de); if (fl && !bit(q->en_rg, de)) empuja(q, de); }
        /* las tablas */
        const uint8_t *b = c->rom + o; uint16_t w = be16(b); int ea = w & 0x3F, rd = w >> 9 & 7;
        uint16_t x2 = l >= 4 ? be16(b + 2) : 0; int xi = x2 >> 12 & 15; uint32_t d8 = (uint32_t)(int32_t)(int8_t)(x2 & 0xFF);
        int escrito = escribe_reg(t);
        for (int i = 0; i < 8; i++) if (r.edad_cmp[i] && ++r.edad_cmp[i] > 10) { r.edad_cmp[i] = 0; r.cmp[i] = NADA; }
        if ((w & 0xFFF8) == 0x0C40 || (w & 0xFFF8) == 0x0C80 || (w & 0xF1FF) == 0xB07C) {   /* cmpi.w/.l #n,dn; cmp.w #n,dn */
            int dn = (w & 0xF000) == 0xB000 ? rd : (w & 7);
            uint32_t v = (w & 0xFFF8) == 0x0C80 ? be32(b + 2) : x2;
            r.cmp[dn] = v; r.edad_cmp[dn] = 1;
        }
        uint32_t tope = xi < 8 && r.cmp[xi] != NADA && r.cmp[xi] < TABLA_MAX ? r.cmp[xi] + 1 : TABLA_MAX;
        if ((w & 0xF1FF) == 0x41FA) { olvida(&r, 8 + rd); r.lea[rd] = (o + 2 + (uint32_t)(int32_t)(int16_t)x2) & 0xFFFFFFu; }
        else if ((w & 0xF1FF) == 0x41F9) { olvida(&r, 8 + rd); r.lea[rd] = be32(b + 2); }
        else if ((w & 0xF1FF) == 0x41F8) { olvida(&r, 8 + rd); r.lea[rd] = (uint32_t)(int32_t)(int16_t)x2 & 0xFFFFFFu; }
        else if ((w & 0xF1FF) == 0x207C) { olvida(&r, 8 + rd); r.lea[rd] = be32(b + 2); }       /* movea.l #tabla,an */
        else if ((w & 0xF1FF) == 0x207B && !(x2 & 0x0700)) { olvida(&r, 8 + rd); r.tl[rd] = (o + 2 + d8) & 0xFFFFFFu; r.tope[rd] = tope; }
        else if ((w & 0xF1F8) == 0x2070 && !(x2 & 0x0700)) { uint32_t L = r.lea[w & 7]; olvida(&r, 8 + rd); if (L != NADA) { r.tl[rd] = (L + d8) & 0xFFFFFFu; r.tope[rd] = tope; } }
        else if ((w & 0xF1FF) == 0x303B && !(x2 & 0x0700)) { olvida(&r, rd); r.tw[rd] = (o + 2 + d8) & 0xFFFFFFu; r.tope[rd] = tope; }
        else if ((w & 0xF1F8) == 0x3030 && !(x2 & 0x0700)) { uint32_t L = r.lea[w & 7]; olvida(&r, rd); if (L != NADA) { r.tw[rd] = (L + d8) & 0xFFFFFFu; r.tope[rd] = tope; } }
        else if ((w & 0xFF80) == 0x4E80) {                            /* jsr (0x4E80) / jmp (0x4EC0) */
            if ((ea & 0x38) == 0x10) { int an = ea & 7; if (r.tl[an] != NADA) lee_tabla(q, r.tl[an], TB_L, 0, r.tope[an]); }
            else if (ea == 0x3B && !(x2 & 0x0700)) {
                uint32_t base = (o + 2 + d8) & 0xFFFFFFu;
                if (xi < 8 && r.tw[xi] != NADA) lee_tabla(q, r.tw[xi], TB_W, base, r.tope[xi]);
                else tabla_bra(q, base, tope);
            } else if ((ea & 0x38) == 0x30 && !(x2 & 0x0700) && r.lea[ea & 7] != NADA) {
                uint32_t base = (r.lea[ea & 7] + d8) & 0xFFFFFFu;
                if (xi < 8 && r.tw[xi] != NADA) lee_tabla(q, r.tw[xi], TB_W, base, r.tope[xi]);
                else tabla_bra(q, base, tope);
            }
        }
        else if (escrito >= 0) olvida(&r, escrito);
        if ((w & 0xFFC0) == 0x4E80 || (w & 0xFF00) == 0x6100) { olvida(&r, 0); olvida(&r, 1); olvida(&r, 8); olvida(&r, 9); }   /* una llamada: d0-d1/a0-a1 */
        if (fl == 2) break;
        o += (uint32_t)l;
    }
}
static void marca_codigo(struct cap *c, uint8_t *codigo, uint8_t *etiq)
{
    uint32_t nb = c->n / 8 + 1;
    struct mc q; dzero(&q, sizeof q); q.c = c; q.codigo = codigo; q.dentro = codigo + nb; q.etiq = etiq;
    q.en_rg = (uint8_t *)deco_alloc(nb); q.cap = 65536; q.pila = (uint32_t *)deco_alloc(q.cap * 4);
    if (!c->tabmap) c->tabmap = (uint8_t *)deco_alloc(nb);
    if (!q.en_rg || !q.pila || !c->tabmap) { if (q.en_rg) deco_free(q.en_rg); if (q.pila) deco_free(q.pila); return; }
    dzero(q.en_rg, nb); dzero(c->tabmap, nb);
    for (uint32_t a = 0x100000u; a < 0x200000u && a < c->n; a++) pon_bit(q.en_rg, a);   /* el hueco entre $100000 y $200000 */
    c->ntab = 0; c->estaticos = 0; c->vectores = 0; c->tablas = 0; c->entradas = 0;
    for (uint32_t o = 0x200; o < c->n; o += 2) if (bit(c->ini, o) && !bit(q.en_rg, o)) traza_tramo(&q, o);   /* lo ejecutado, en orden */
    for (uint32_t v = 4; v < 0x100; v += 4) {                          /* los vectores del cartucho (si los usa: los de la BIOS van a $C0xxxx) */
        uint32_t d = be32(c->rom + v);
        if (destino_ok(&q, d, 0)) { pon_bit(etiq, d); if (!bit(codigo, d)) { traza_tramo(&q, d); if (bit(codigo, d)) c->vectores++; } }
    }
    static const uint16_t ENT[4] = { 0x122, 0x128, 0x12E, 0x134 };    /* la cabecera: USER, PLAYER_START, DEMO_END, COIN_SOUND (jmp) */
    for (int i = 0; i < 4; i++) if (ENT[i] + 6u <= c->n && be16(c->rom + ENT[i]) == 0x4EF9) {
        uint32_t d = be32(c->rom + ENT[i] + 2);
        if (!bit(codigo, ENT[i])) traza_tramo(&q, ENT[i]);
        if (destino_ok(&q, d, 0)) { pon_bit(etiq, d); if (!bit(codigo, d)) { traza_tramo(&q, d); if (bit(codigo, d)) c->vectores++; } }
    }
    uint32_t pasos = 0;
    while (q.np && pasos++ < 400000) traza_tramo(&q, q.pila[--q.np]);
    deco_free(q.pila); deco_free(q.en_rg);
}
enum { COB_CODIGO, COB_TABLA, COB_GRAF, COB_OTRO, COB_DATOS, COB_N };
static void pct(struct tx *t, uint32_t a, uint32_t b)
{
    uint32_t p = b ? (uint32_t)((uint64_t)a * 1000 / b) : 0;
    tx_c(t, ' '); if (p < 1000) tx_c(t, ' '); if (p < 100) tx_c(t, ' ');
    tx_num(t, p / 10); tx_c(t, ','); tx_num(t, p % 10); tx_c(t, '%');
}
static void dato_linea(struct tx *t, const uint8_t *p, uint32_t n) { tx_pon(t, "    dc.b "); for (uint32_t i = 0; i < n; i++) { if (i) tx_pon(t, ","); tx_c(t, '$'); tx_hex(t, p[i], 2); } tx_c(t, '\n'); }
static void db_linea(struct tx *t, const uint8_t *p, uint32_t n) { tx_pon(t, "    db "); for (uint32_t i = 0; i < n; i++) { if (i) tx_pon(t, ", "); tx_c(t, '$'); tx_hex(t, p[i], 2); } tx_c(t, '\n'); }
/* la ROM P, por trozos de 64 KB (sin el hueco de $100000 a $200000) */
static int hace_p(struct cap *c, struct mfs *m, int intento, struct deco_res *r, struct tx *mapa, uint32_t *cob)
{
    uint32_t nb = c->n / 8 + 1;
    uint8_t *codigo = (uint8_t *)deco_alloc(nb * 2), *etiq = (uint8_t *)deco_alloc(nb), *tini = (uint8_t *)deco_alloc(nb);
    if (!codigo || !etiq || !tini) { if (codigo) deco_free(codigo); if (etiq) deco_free(etiq); if (tini) deco_free(tini); return DECO_E_MEMORIA; }
    dzero(codigo, nb * 2); dzero(etiq, nb); dzero(tini, nb);
    if (intento < 2) { marca_codigo(c, codigo, etiq); for (uint32_t i = 0; i < c->ntab; i++) if (c->tab[i].n) pon_bit(tini, c->tab[i].off); }
    else { c->ntab = 0; if (c->tabmap) dzero(c->tabmap, nb); }
    for (uint32_t o = 0; o < c->n; o++) if (bit(etiq, o) && !bit(codigo, o) && !bit(tini, o)) quita_bit(etiq, o);
    struct gen gn; dzero(&gn, sizeof gn); gn.c = c; gn.etiq = etiq; gn.intento = intento;
    for (uint32_t a = 0; a < c->n; a += ARCH_TAM) {
        if (a >= 0x100000u && a < 0x200000u) continue;                   /* el hueco */
        uint32_t ini = a, fin = ini + ARCH_TAM > c->n ? c->n : ini + ARCH_TAM;
        if (a < 0x100000u && fin > c->p_tam) fin = c->p_tam;
        if (fin <= ini) continue;
        uint32_t ia = a >> 16;
        struct tx t; dzero(&t, sizeof t);
        tx_pon(&t, "; codigo/p_"); tx_hex(&t, ia, 2); tx_pon(&t, ".asm: la ROM P de $"); tx_hex(&t, ini, 6); tx_pon(&t, " a $"); tx_hex(&t, fin - 1, 6); tx_pon(&t, " (Motorola 68000).\n");
        tx_pon(&t, "; Hecho por el Deconstructor de SOMA. Lo que se ejecut\303\263 al jugar (y lo que se sigue de ah\303\255) va como instrucciones;\n");
        tx_pon(&t, "; lo dem\303\241s, como datos (dc.b). Las etiquetas (L_000200) son destinos de saltos: su direcci\303\263n. Las tablas de saltos van\n");
        tx_pon(&t, "; como dc.l L_... o dc.w L_...-L_.... Los tama\303\261os van siempre (.b .w .l; .s o .w) para que salgan los mismos bytes.\n");
        tx_pon(&t, "; Se puede editar: \302\253Reconstruir\302\273 lo vuelve a montar. Si cambias el tama\303\261o de algo, lo de detr\303\241s se mueve.\n\n");
        tx_pon(&t, "    rom $"); tx_hex(&t, neo_de(c, ini), 6); tx_pon(&t, "\n    org $"); tx_hex(&t, ini, 6); tx_pon(&t, "\n\n");
        if (a == 0) tx_pon(&t, "    ; los vectores del 68000 ($000-$0FF; la BIOS usa los suyos hasta que el juego pide estos) y la cabecera de la Neo Geo\n    ; ($100: NEO-GEO, el n\303\272mero NGH, el tama\303\261o, la memoria de partidas; $122-$134: los saltos USER, PLAYER_START, DEMO_END y COIN_SOUND)\n");
        uint8_t pend[16]; uint32_t np = 0;
        for (uint32_t o = ini; o < fin; ) {
            int l = 0;
            if (bit(tini, o)) {
                const struct tabla *tb = 0; for (uint32_t i = 0; i < c->ntab; i++) if (c->tab[i].off == o && c->tab[i].n) { tb = &c->tab[i]; break; }
                uint32_t paso = tb && tb->tipo == TB_L ? 4 : 2;
                if (tb && o + tb->n * paso <= fin) {
                    if (np) { dato_linea(&t, pend, np); r->datos += np; np = 0; }
                    if (!intento && bit(etiq, o)) { char e[16]; nombre_etiq(e, o); tx_pon(&t, e); tx_pon(&t, ":\n"); }
                    tx_pon(&t, "    ; tabla de saltos ("); tx_num(&t, tb->n); tx_pon(&t, tb->tipo == TB_L ? " direcciones)\n" : " desplazamientos)\n");
                    for (uint32_t k = 0; k < tb->n; k++) {
                        uint32_t e = o + k * paso, d = tb->tipo == TB_L ? be32(c->rom + e) : (tb->base + (uint32_t)(int32_t)(int16_t)be16(c->rom + e)) & 0xFFFFFFu;
                        int con = !intento && d < c->n && bit(etiq, d) && (tb->tipo == TB_L || bit(etiq, tb->base));
                        tx_pon(&t, tb->tipo == TB_L ? "    dc.l " : "    dc.w ");
                        if (con) { char e1[16]; nombre_etiq(e1, d); tx_pon(&t, e1); if (tb->tipo == TB_W) { nombre_etiq(e1, tb->base); tx_c(&t, '-'); tx_pon(&t, e1); } }
                        else { tx_c(&t, '$'); if (tb->tipo == TB_L) tx_hex(&t, be32(c->rom + e), 8); else tx_hex(&t, be16(c->rom + e), 4); }
                        tx_c(&t, '\n');
                    }
                    cob[ia * COB_N + COB_TABLA] += tb->n * paso;
                    o += tb->n * paso; continue;
                }
            }
            if (bit(codigo, o)) { l = instr_ok(c, o, fin, 0, 0); }
            if ((l || np == 16) && np) { dato_linea(&t, pend, np); r->datos += np; np = 0; }
            if (l) {
                if (!intento && bit(etiq, o)) { char e[16]; nombre_etiq(e, o); tx_pon(&t, e); tx_pon(&t, ":\n"); }
                char ins[160]; m68_dis(c->rom + o, fin - o, o, ins, sizeof ins, etiqueta, &gn, 0);
                tx_pon(&t, "    "); tx_pon(&t, ins); tx_c(&t, '\n');
                cob[ia * COB_N + COB_CODIGO] += (uint32_t)l;
                r->instrucciones++; o += (uint32_t)l; continue;
            }
            pend[np++] = c->rom[o]; o++;
            cob[ia * COB_N + COB_DATOS]++;
        }
        if (np) { dato_linea(&t, pend, np); r->datos += np; }
        char ruta[40]; struct tx rn; dzero(&rn, sizeof rn); tx_pon(&rn, "codigo/p_"); tx_hex(&rn, ia, 2); tx_pon(&rn, ".asm"); dcp(ruta, rn.d ? rn.d : "", sizeof ruta); tx_libera(&rn);
        if (mfs_texto(m, ruta, &t)) { deco_free(codigo); deco_free(etiq); deco_free(tini); return DECO_E_MEMORIA; }
        tx_pon(mapa, "archivo "); tx_pon(mapa, ruta); tx_c(mapa, '\n');
        r->codigo_archivos++;
    }
    deco_free(codigo); deco_free(etiq); deco_free(tini);
    return 0;
}

/* ---------------------------------------------------------------- el Z80: la parte fija de M */
struct zg { const uint8_t *etiq; uint32_t n; int intento; char nom[16]; };
static const char *zetiqueta(void *ctx, uint16_t d)
{
    struct zg *g = (struct zg *)ctx;
    if (g->intento || d >= g->n || !bit(g->etiq, d)) return 0;
    struct tx t; dzero(&t, sizeof t); tx_pon(&t, "M_"); tx_hex(&t, d, 4); dcp(g->nom, t.d ? t.d : "M", sizeof g->nom); tx_libera(&t);
    return g->nom;
}
static int zinstr(const uint8_t *m, uint32_t n, uint32_t o, uint16_t *d, int *fl)
{
    char t[64]; uint8_t b[8]; const char *e = 0;
    int l = z80_dis(m + o, n - o, (uint16_t)o, t, sizeof t, 0, 0);
    if (!l) return 0;
    int k = z80_ensambla(t, (uint16_t)o, 0, 0, b, &e);
    if (k != l || e) return 0;
    for (int i = 0; i < l; i++) if (b[i] != m[o + (uint32_t)i]) return 0;
    if (fl) { uint16_t dd = 0; *fl = z80_flujo(m + o, n - o, (uint16_t)o, &dd); if (d) *d = dd; }
    return l;
}
static int hace_m(struct cap *c, struct mfs *m, int intento, struct deco_res *r, struct tx *mapa, uint32_t *mcob)
{
    const uint8_t *z = c->todo + CAB + c->h.p + c->h.s; uint32_t n = c->h.m, nf = c->m_fija, nb = nf / 8 + 1;
    uint8_t *cod = (uint8_t *)deco_alloc(nb * 3), *etiq = (uint8_t *)deco_alloc(nb); uint16_t *pila = (uint16_t *)deco_alloc(8192 * 2);
    if (!cod || !etiq || !pila) { if (cod) deco_free(cod); if (etiq) deco_free(etiq); if (pila) deco_free(pila); return DECO_E_MEMORIA; }
    dzero(cod, nb * 3); dzero(etiq, nb);
    uint8_t *dentro = cod + nb, *visto = cod + 2 * nb; uint32_t np = 0;
    c->zestaticos = 0;
    if (intento < 2) {
        for (uint32_t o = 0; o < nf && np < 8192; o++) if (bit(c->zini, o)) pila[np++] = (uint16_t)o;
        static const uint16_t VZ[3] = { 0x0000, 0x0038, 0x0066 };      /* el arranque, la INT del YM2610 y la NMI (las ordenes del 68000) */
        for (int i = 0; i < 3; i++) if (VZ[i] < nf && np < 8192) pila[np++] = VZ[i];
        while (np) {
            uint32_t o = pila[--np];
            for (int k = 0; k < 4096 && o < nf; k++) {
                if (bit(visto, o) || bit(dentro, o)) break;
                uint16_t d = 0; int fl = 0; int l = zinstr(z, nf, o, &d, &fl);
                if (!l || o + (uint32_t)l > nf) break;
                int choca = 0; for (int x = 1; x < l; x++) if (bit(cod, o + (uint32_t)x)) choca = 1;
                if (choca) break;
                pon_bit(visto, o); pon_bit(cod, o); for (int x = 1; x < l; x++) pon_bit(dentro, o + (uint32_t)x);
                if (!bit(c->zini, o)) c->zestaticos++;
                if ((fl == DECO_FL_SALTO || fl == DECO_FL_SI || fl == DECO_FL_LLAMA) && d < nf) { pon_bit(etiq, d); if (np < 8192) pila[np++] = d; }
                if (fl == DECO_FL_SALTO || fl == DECO_FL_FIN) break;
                o += (uint32_t)l;
            }
        }
    }
    struct zg g; dzero(&g, sizeof g); g.etiq = etiq; g.n = nf; g.intento = intento;
    struct tx t; dzero(&t, sizeof t);
    tx_pon(&t, "; codigo/m.asm: la ROM M, el programa del Z80 (el del sonido: recibe las \303\263rdenes del 68000 y maneja el YM2610).\n");
    tx_pon(&t, "; Hecho por el Deconstructor de SOMA. La parte fija ($0000-$7FFF): lo que se ejecut\303\263 al jugar (y lo que se sigue de\n");
    tx_pon(&t, "; ah\303\255) va como instrucciones, con etiquetas M_XXXX; lo dem\303\241s y los bancos ($8000 en adelante), como datos (db).\n\n");
    tx_pon(&t, "    cpu z80\n    rom $"); tx_hex(&t, CAB + c->h.p + c->h.s, 6); tx_pon(&t, "\n    org $0000\n\n");
    uint8_t pend[16]; uint32_t npd = 0;
    for (uint32_t o = 0; o < n; ) {
        int l = 0;
        if (o < nf && bit(cod, o)) { l = zinstr(z, nf, o, 0, 0); if (o + (uint32_t)l > nf) l = 0; }
        if ((l || npd == 16 || o == nf) && npd) { db_linea(&t, pend, npd); r->datos += npd; npd = 0; }
        if (o == nf && nf < n) tx_pon(&t, "\n    ; los bancos del Z80 (se ven en $8000-$F7FF)\n    org $8000\n");
        if (l) {
            if (!intento && bit(etiq, o)) { char e[16]; struct tx q; dzero(&q, sizeof q); tx_pon(&q, "M_"); tx_hex(&q, o, 4); dcp(e, q.d ? q.d : "M", sizeof e); tx_libera(&q); tx_pon(&t, e); tx_pon(&t, ":\n"); }
            char ins[64]; z80_dis(z + o, nf - o, (uint16_t)o, ins, sizeof ins, zetiqueta, &g);
            tx_pon(&t, "    "); tx_pon(&t, ins); tx_c(&t, '\n');
            mcob[0] += (uint32_t)l; r->instrucciones++; o += (uint32_t)l; continue;
        }
        pend[npd++] = z[o]; o++; mcob[1]++;
    }
    if (npd) { db_linea(&t, pend, npd); r->datos += npd; }
    deco_free(cod); deco_free(etiq); deco_free(pila);
    if (mfs_texto(m, "codigo/m.asm", &t)) return DECO_E_MEMORIA;
    tx_pon(mapa, "archivo codigo/m.asm\n"); r->codigo_archivos++;
    return 0;
}

/* ---------------------------------------------------------------- cobertura */
static int cobertura(struct cap *c, struct mfs *m, const uint32_t *cob, const uint32_t *mcob)
{
    struct tx t; dzero(&t, sizeof t);
    uint32_t tot[COB_N] = { 0 }, ej = 0, n = c->p_tam > 0x200000u ? 0x200000u : c->p_tam, narch = (c->n + ARCH_TAM - 1) / ARCH_TAM;
    for (uint32_t a = 0; a < narch; a++) for (int k = 0; k < COB_N; k++) tot[k] += cob[a * COB_N + k];
    for (uint32_t i = 0; i < c->n; i++) if (bit(c->ini, i)) ej++;
    tx_pon(&t, "# cobertura.txt: cu\303\241nto del juego ha entendido el Deconstructor de SOMA\n\n");
    tx_pon(&t, "c\303\263mo se jug\303\263:\n");
    tx_pon(&t, c->bios ? "  con la BIOS de SOMA" : "  con tu BIOS"); tx_pon(&t, ", 30 segundos con el mando a ratos (1.800 cuadros)\n");
    tx_pon(&t, "  y despu\303\251s, explorando por ramas: "); tx_num(&t, c->cuadros_expl); tx_pon(&t, " cuadros en "); tx_num(&t, c->tramos);
    tx_pon(&t, " tramos de 4 s; "); tx_num(&t, c->tramos_nuevos); tx_pon(&t, " dieron c\303\263digo nuevo y de ellos salieron "); tx_num(&t, c->ramas);
    tx_pon(&t, " ramas (partidas guardadas)\n");
    tx_pon(&t, "  instrucciones del 68000 ejecutadas: "); tx_num(&t, c->nejec); tx_pon(&t, " ("); tx_num(&t, c->ejec_base); tx_pon(&t, " en los 30 segundos y ");
    tx_num(&t, c->nejec - c->ejec_base); tx_pon(&t, " m\303\241s explorando); del Z80: "); tx_num(&t, c->nzejec); tx_pon(&t, "\n\n");
    tx_pon(&t, "lo que se sigui\303\263 sin ejecutarlo:\n");
    tx_pon(&t, "  instrucciones del 68000 encontradas siguiendo el c\303\263digo: "); tx_num(&t, c->estaticos); tx_c(&t, '\n');
    tx_pon(&t, "  vectores y entradas de la cabecera que llevan a c\303\263digo no ejecutado: "); tx_num(&t, c->vectores); tx_c(&t, '\n');
    tx_pon(&t, "  tablas de saltos: "); tx_num(&t, c->tablas); tx_pon(&t, "; "); tx_num(&t, c->entradas); tx_pon(&t, " entradas en total\n");
    tx_pon(&t, "  instrucciones del Z80 encontradas siguiendo el c\303\263digo: "); tx_num(&t, c->zestaticos); tx_pon(&t, "\n\n");
    tx_pon(&t, "la ROM P a la vista ("); tx_num(&t, n); tx_pon(&t, " bytes):\n");
    static const char *const NOM[COB_N] = { "c\303\263digo (instrucciones)", "tablas de saltos", "", "", "datos sin saber qu\303\251 son" };
    for (int k = 0; k < COB_N; k++) if (NOM[k][0]) { tx_pon(&t, "  "); pct(&t, tot[k], n); tx_c(&t, ' '); tx_pon(&t, NOM[k]); tx_pon(&t, " ("); tx_num(&t, tot[k]); tx_pon(&t, " bytes)\n"); }
    tx_pon(&t, "  "); pct(&t, ej * 4, n); tx_pon(&t, " se ejecut\303\263 al jugar (contando 4 bytes por instrucci\303\263n)\n");
    if (c->p_tam > 0x200000u) { tx_pon(&t, "  y "); tx_num(&t, c->p_tam - 0x200000u); tx_pon(&t, " bytes m\303\241s de bancos ($200000, cambiados), como datos (datos/p_bancos.bin)\n"); }
    tx_pon(&t, "\nla ROM M (Z80, "); tx_num(&t, c->h.m); tx_pon(&t, " bytes):"); pct(&t, mcob[0], c->h.m); tx_pon(&t, " c\303\263digo,"); pct(&t, mcob[1], c->h.m); tx_pon(&t, " datos\n");
    tx_pon(&t, "la ROM S (capa fija, "); tx_num(&t, c->h.s); tx_pon(&t, " bytes) y la C (sprites, "); tx_num(&t, c->h.c); tx_pon(&t, " bytes): gr\303\241ficos enteros (PNG editables)\n");
    tx_pon(&t, "las ROM V1 y V2 (muestras ADPCM, "); tx_num(&t, c->h.v1 + c->h.v2); tx_pon(&t, " bytes): en muestras/, tal cual\n\n");
    tx_pon(&t, "trozo a trozo de 64 KB de P (c\303\263digo, tablas, datos; d\303\263nde se ve):\n");
    for (uint32_t a = 0; a < narch; a++) {
        uint32_t ini = a * ARCH_TAM; if (ini >= 0x100000u && ini < 0x200000u) continue;
        uint32_t fin = ini + ARCH_TAM > c->n ? c->n : ini + ARCH_TAM; if (ini < 0x100000u && fin > c->p_tam) fin = c->p_tam;
        if (fin <= ini) continue;
        tx_pon(&t, "  p_"); tx_hex(&t, a, 2); tx_c(&t, ':'); pct(&t, cob[a * COB_N + COB_CODIGO], fin - ini); pct(&t, cob[a * COB_N + COB_TABLA], fin - ini); pct(&t, cob[a * COB_N + COB_DATOS], fin - ini);
        tx_pon(&t, "   $"); tx_hex(&t, ini, 6); tx_c(&t, '\n');
    }
    return mfs_texto(m, "cobertura.txt", &t) ? -1 : 0;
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
    "El Deconstructor de SOMA (Neo Geo)\n"
    "==================================\n\n"
    "Esta carpeta es un juego de Neo Geo (.neo) desmontado. Con ella se vuelve a montar: en la ficha del juego, \302\253Reconstruir\302\273\n"
    "(o en la Terminal: megadrive reconstruye <juego>). Sin tocar nada, el .neo sale id\303\251ntico al original.\n\n"
    "juego.txt      los datos del juego (la cabecera del .neo: nombre, fabricante, a\303\261o, NGH y el tama\303\261o de cada ROM) y su ficha\n"
    "mapa.txt       qu\303\251 hay en cada trozo y en qu\303\251 archivo. No lo cambies.\n"
    "codigo/        cabecera.asm: los 4 KB de la cabecera del .neo. p_XX.asm: la ROM P, el programa del 68000, por trozos de 64 KB\n"
    "               con su direcci\303\263n ($000000; el segundo mega en $200000). m.asm: la ROM M, el programa del Z80 (el sonido).\n"
    "               s.asm, v.asm y c.asm meten los gr\303\241ficos y las muestras. Lo que se ejecut\303\263 al jugar va como instrucciones;\n"
    "               lo dem\303\241s, como datos. Se puede editar. Directivas: rom, org, cpu (z80 o 68000), dc.b/dc.w/dc.l, db, incpng, incbin.\n"
    "tiles/         fija_XX.png: la capa fija (letras de 8x8); sprites_XXX.png: los sprites (trozos de 16x16). 16 colores en grises\n"
    "               (blanco el 0, que es transparente), 16 por fila. Se pueden editar: al montar, cada trozo vuelve a su sitio.\n"
    "muestras/      v1.bin y v2.bin: las muestras ADPCM del YM2610, tal cual.\n"
    "fotos/         unas fotos de la pantalla mientras se jugaba (solo para ver).\n"
    "musica/        lo que son\303\263, por escenas, en WAV.\n"
    "cobertura.txt  cu\303\241nto del programa es c\303\263digo, tablas o datos, y c\303\263mo se explor\303\263.\n"
    "vista_previa.png  un vistazo.\n\n"
    "La BIOS de la Neo Geo no est\303\241 en esta carpeta: se juega con la tuya o, si no tienes, con la de SOMA.\n"
    "Solo con juegos que tengas derecho a desmontar: los libres, o los tuyos.\n";
static void libera_cap(struct cap *c)
{
    if (c->s) deco_free(c->s);
    if (c->der) deco_free(c->der);
    if (c->v) deco_free(c->v);
    if (c->ini) deco_free(c->ini);
    if (c->zini) deco_free(c->zini);
    if (c->wav) deco_free(c->wav);
    if (c->tab) deco_free(c->tab);
    if (c->tabmap) deco_free(c->tabmap);
    if (c->bios) deco_free(c->bios);
    for (uint32_t i = 0; i < c->nfotos; i++) deco_free(c->foto[i].px);
}
void deco_ng_suelta(void *cap) { struct cap *c = (struct cap *)cap; if (c) { libera_cap(c); deco_free(c); } }
/* una copia de unos bytes del juego como archivo de la carpeta */
static int mfs_pon_copia(struct mfs *m, const char *ruta, const uint8_t *d, uint32_t n)
{
    uint8_t *x = (uint8_t *)deco_alloc(n ? n : 1); if (!x) return -1;
    dmov(x, d, n);
    return mfs_pon(m, ruta, x, n);
}

/* SOMA_1421_NEOGEO_CALIBRA: la ROM P trae los bytes de cada palabra cambiados (asi las guarda MAME) */
static int ng_reves(const uint8_t *rom, uint32_t n) { return n > CAB + 0x108u && rom[CAB + 0x100] == 'E' && rom[CAB + 0x101] == 'N'; }
void deco_ng_al_reves(uint8_t *rom, uint32_t n)
{
    struct ng_neo h; if (ng_neo_cabecera(rom, n, &h)) return;
    for (uint32_t i = CAB; i + 1 < CAB + h.p && i + 1 < n; i += 2) { uint8_t t = rom[i]; rom[i] = rom[i + 1]; rom[i + 1] = t; }
}
int deco_ng_deshace(const uint8_t *rom, uint32_t n, const char *nombre, const char *ficha, const struct deco_es *es,
                    struct mfs *m, struct deco_res *r, char *err, uint32_t cap_err, int intento, void **captura)
{
    struct ng_neo h;
    if (n > NG_ROM_MAX || ng_neo_cabecera(rom, n, &h)) { derr(err, cap_err, "Esto no es un juego de Neo Geo (.neo).", "", ""); return DECO_E_ROM; }
    uint32_t total = CAB + h.p + h.s + h.m + h.v1 + h.v2 + h.c;
    struct cap *c = (struct cap *)*captura; const uint8_t *orig = rom;
    if (c && c->der) rom = c->der;
    if (!c) {
        c = (struct cap *)deco_alloc((uint32_t)sizeof *c);
        if (!c) return DECO_E_MEMORIA;
        dzero(c, sizeof *c);
        if (ng_reves(rom, n)) { if (!(c->der = (uint8_t *)deco_alloc(n))) { deco_free(c); return DECO_E_MEMORIA; } dmov(c->der, rom, n); deco_ng_al_reves(c->der, n); rom = c->der; }   /* la carpeta va derecha; el .neo se monta como estaba */
        c->todo = rom; c->todo_n = n; c->h = h; c->p_tam = h.p;
        c->p_dir2 = h.p > 0x100000u ? (h.p - 0x100000u > 0x100000u ? 0x100000u : h.p - 0x100000u) : 0;
        c->n = c->p_dir2 ? 0x200000u + c->p_dir2 : h.p;
        c->m_fija = h.m > 0x8000u ? 0x8000u : h.m;
        c->s = (struct ng *)deco_alloc((uint32_t)sizeof(struct ng));
        c->v = (uint8_t *)deco_alloc(c->n); c->ini = (uint8_t *)deco_alloc(c->n / 8 + 1); c->zini = (uint8_t *)deco_alloc(0x8000 / 8 + 1);
        if (!c->s || !c->v || !c->ini || !c->zini) { libera_cap(c); deco_free(c); return DECO_E_MEMORIA; }
        dzero(c->s, sizeof(struct ng)); dzero(c->ini, c->n / 8 + 1); dzero(c->zini, 0x8000 / 8 + 1);
        for (uint32_t i = 0; i < c->n; i++) c->v[i] = 0xFF;
        dmov(c->v, rom + CAB, h.p < 0x100000u ? h.p : 0x100000u);
        if (c->p_dir2) dmov(c->v + 0x200000u, rom + CAB + 0x100000u, c->p_dir2);
        c->rom = c->v;
        int x = juega(c, es);
        if (x) {
            if (x == DECO_E_ROM) derr(err, cap_err, "La Neo Geo no arranca con este juego.", "", "");
            libera_cap(c); deco_free(c); return x;
        }
        *captura = c;
    }
    if (es->fase) es->fase(es->ctx, DECO_F_GRAFICOS, 0);
    for (uint32_t i = 0; i < c->n; i++) if (bit(c->ini, i)) r->ejecutado += 2;
    r->rom_tam = n; r->fondos = c->nfotos;
    int fallo = 0;
    const uint32_t *G = grises16();
    struct tx mapa; dzero(&mapa, sizeof mapa);
    tx_pon(&mapa, "# mapa.txt: lo que lee el Deconstructor de SOMA para volver a montar el juego. No lo cambies.\n");
    tx_pon(&mapa, "formato: 1\nconsola: ng\nrom: "); tx_num(&mapa, n); tx_pon(&mapa, "\ncpu: 68000\n"); if (c->der) tx_pon(&mapa, "bits: al reves   (la ROM P viene como en MAME, con los bytes de cada palabra cambiados: la carpeta va derecha y el .neo se monta como estaba)\n");
    struct tx cod; dzero(&cod, sizeof cod);
    /* la cabecera del .neo */
    { struct tx t; dzero(&t, sizeof t);
      tx_pon(&t, "; codigo/cabecera.asm: la cabecera del .neo (4 KB): NEO 1, el tama\303\261o de P, S, M, V1, V2 y C, el a\303\261o, el g\303\251nero,\n; el n\303\272mero NGH, el nombre y el fabricante. Si cambias el tama\303\261o de una ROM, cambia tambi\303\251n aqu\303\255.\n\n    rom $0000000\n");
      for (uint32_t o = 0; o < CAB; o += 16) db_linea(&t, rom + o, 16);
      if (mfs_texto(m, "codigo/cabecera.asm", &t)) fallo = 1;
      tx_pon(&cod, "archivo codigo/cabecera.asm\n"); r->codigo_archivos++; }
    /* P */
    uint32_t narch = (c->n + ARCH_TAM - 1) / ARCH_TAM;
    uint32_t *cob = (uint32_t *)deco_alloc(narch * COB_N * 4 + 4); uint32_t mcob[2] = { 0, 0 };
    if (!cob) fallo = 1; else dzero(cob, narch * COB_N * 4);
    if (!fallo && es->fase) es->fase(es->ctx, DECO_F_CODIGO, 0);
    if (!fallo && hace_p(c, m, intento, r, &cod, cob)) fallo = 1;
    if (!fallo && h.p > 0x200000u) {                                   /* los bancos de P que no se ven de una vez: tal cual */
        if (mfs_pon_copia(m, "datos/p_bancos.bin", rom + CAB + 0x200000u, h.p - 0x200000u)) fallo = 1;
        struct tx t; dzero(&t, sizeof t);
        tx_pon(&t, "; codigo/p_bancos.asm: la ROM P a partir del tercer mega: los bancos que el juego pone en $200000 (cambiando $2FFFF0).\n; Van tal cual en datos/p_bancos.bin.\n\n    rom $");
        tx_hex(&t, CAB + 0x200000u, 7); tx_pon(&t, "\n    incbin \"datos/p_bancos.bin\", "); tx_num(&t, h.p - 0x200000u); tx_c(&t, '\n');
        if (mfs_texto(m, "codigo/p_bancos.asm", &t)) fallo = 1;
        tx_pon(&cod, "archivo codigo/p_bancos.asm\n"); r->codigo_archivos++;
    }
    /* S */
    if (!fallo && h.s) {
        struct tx t; dzero(&t, sizeof t);
        tx_pon(&t, "; codigo/s.asm: la ROM S, la capa fija (letras de 8x8 de 16 colores), entera en tiles/fija_XX.png.\n\n    rom $"); tx_hex(&t, CAB + h.p, 7); tx_c(&t, '\n');
        for (uint32_t o = 0, k = 0; o < h.s && !fallo; o += S_HOJA, k++) {
            uint32_t nt = (h.s - o > S_HOJA ? S_HOJA : h.s - o) / 32, w, hh;
            struct tx rn; dzero(&rn, sizeof rn); tx_pon(&rn, "tiles/fija_"); tx_hex(&rn, k, 2); tx_pon(&rn, ".png"); char ruta[40]; dcp(ruta, rn.d ? rn.d : "", sizeof ruta); tx_libera(&rn);
            uint32_t *px = hoja_hace(TEJA_NEOFIX, rom + CAB + h.p + o, nt, G, &w, &hh);
            if (!px || mfs_png(m, ruta, px, w, hh)) fallo = 1;
            if (px) deco_free(px);
            tx_pon(&t, "    incpng \""); tx_pon(&t, ruta); tx_pon(&t, "\", neofix, "); tx_num(&t, nt); tx_c(&t, '\n');
            r->graficos++; r->tiles_rom += nt;
        }
        if (h.s % 32) { tx_pon(&t, "    ; lo que sobra\n"); for (uint32_t o = h.s - h.s % 32; o < h.s; o += 16) db_linea(&t, rom + CAB + h.p + o, h.s - o > 16 ? 16 : h.s - o); }
        if (mfs_texto(m, "codigo/s.asm", &t)) fallo = 1;
        tx_pon(&cod, "archivo codigo/s.asm\n"); r->codigo_archivos++;
    }
    /* M */
    if (!fallo && h.m && hace_m(c, m, intento, r, &cod, mcob)) fallo = 1;
    /* V1 y V2 */
    if (!fallo && (h.v1 || h.v2)) {
        struct tx t; dzero(&t, sizeof t);
        tx_pon(&t, "; codigo/v.asm: las ROM V1 y V2, las muestras ADPCM del YM2610 (A: efectos y voces; B: m\303\272sica), tal cual.\n\n    rom $"); tx_hex(&t, CAB + h.p + h.s + h.m, 7); tx_c(&t, '\n');
        if (h.v1) { if (mfs_pon_copia(m, "muestras/v1.bin", rom + CAB + h.p + h.s + h.m, h.v1)) fallo = 1; tx_pon(&t, "    incbin \"muestras/v1.bin\", "); tx_num(&t, h.v1); tx_c(&t, '\n'); }
        if (h.v2) { if (mfs_pon_copia(m, "muestras/v2.bin", rom + CAB + h.p + h.s + h.m + h.v1, h.v2)) fallo = 1; tx_pon(&t, "    incbin \"muestras/v2.bin\", "); tx_num(&t, h.v2); tx_c(&t, '\n'); }
        if (mfs_texto(m, "codigo/v.asm", &t)) fallo = 1;
        tx_pon(&cod, "archivo codigo/v.asm\n"); r->codigo_archivos++; r->ondas = (h.v1 ? 1u : 0u) + (h.v2 ? 1u : 0u);
    }
    /* C */
    if (!fallo && h.c) {
        uint32_t c0 = CAB + h.p + h.s + h.m + h.v1 + h.v2;
        struct tx t; dzero(&t, sizeof t);
        tx_pon(&t, "; codigo/c.asm: la ROM C, los sprites (trozos de 16x16 de 16 colores; C1 y C2 entrelazadas), entera en tiles/sprites_XXX.png.\n\n    rom $"); tx_hex(&t, c0, 7); tx_c(&t, '\n');
        for (uint32_t o = 0, k = 0; o + 128 <= h.c && !fallo; o += C_HOJA, k++) {
            uint32_t nt = (h.c - o > C_HOJA ? C_HOJA : h.c - o) / 128, w, hh;
            struct tx rn; dzero(&rn, sizeof rn); tx_pon(&rn, "tiles/sprites_"); tx_hex(&rn, k, 3); tx_pon(&rn, ".png"); char ruta[40]; dcp(ruta, rn.d ? rn.d : "", sizeof ruta); tx_libera(&rn);
            uint32_t *px = hoja_hace(TEJA_NEOSPR, rom + c0 + o, nt, G, &w, &hh);
            if (!px || mfs_png(m, ruta, px, w, hh)) fallo = 1;
            if (px) deco_free(px);
            tx_pon(&t, "    incpng \""); tx_pon(&t, ruta); tx_pon(&t, "\", neospr, "); tx_num(&t, nt); tx_c(&t, '\n');
            r->graficos++; r->sprites += nt;
            if (es->fase) es->fase(es->ctx, DECO_F_GRAFICOS, (int)((uint64_t)o * 100 / h.c));
        }
        if (h.c % 128) { tx_pon(&t, "    ; lo que sobra\n"); for (uint32_t o = h.c - h.c % 128; o < h.c; o += 16) db_linea(&t, rom + c0 + o, h.c - o > 16 ? 16 : h.c - o); }
        if (mfs_texto(m, "codigo/c.asm", &t)) fallo = 1;
        tx_pon(&cod, "archivo codigo/c.asm\n"); r->codigo_archivos++;
    }
    if (!fallo && total < n) {                                         /* lo que haya detras de las ROM */
        struct tx t; dzero(&t, sizeof t); tx_pon(&t, "; codigo/resto.asm: lo que va detr\303\241s de las ROM en el .neo.\n\n    rom $"); tx_hex(&t, total, 7); tx_c(&t, '\n');
        for (uint32_t o = total; o < n; o += 16) db_linea(&t, rom + o, n - o > 16 ? 16 : n - o);
        if (mfs_texto(m, "codigo/resto.asm", &t)) fallo = 1;
        tx_pon(&cod, "archivo codigo/resto.asm\n"); r->codigo_archivos++;
    }
    if (!fallo && cob && cobertura(c, m, cob, mcob)) fallo = 1;
    if (cob) deco_free(cob);
    for (uint32_t i = 0; i < c->nfotos && !fallo; i++) {
        struct tx rn; dzero(&rn, sizeof rn); tx_pon(&rn, "fotos/foto_"); tx_num(&rn, i + 1); tx_pon(&rn, ".png");
        char ruta[48]; dcp(ruta, rn.d ? rn.d : "", sizeof ruta); tx_libera(&rn);
        if (mfs_png(m, ruta, c->foto[i].px, (uint32_t)c->foto[i].w, (uint32_t)c->foto[i].h)) fallo = 1;
    }
    if (!fallo) { if (es->fase) es->fase(es->ctx, DECO_F_SONIDO, 0); r->musicas = musica(c, m); }
    if (!fallo) {
        tx_pon(&mapa, "resumen:");
        uint32_t v[] = { r->codigo_archivos, r->instrucciones, r->datos, r->graficos, r->tiles_rom, r->tiles_vistos, r->tiles_fuera, r->sprites, r->fondos, r->paletas, r->musicas, r->ondas, r->ejecutado, n };
        for (uint32_t i = 0; i < sizeof v / sizeof v[0]; i++) { tx_c(&mapa, ' '); tx_num(&mapa, v[i]); }
        tx_pon(&mapa, "\n# codigo, en este orden\n"); tx_pon(&mapa, cod.d ? cod.d : "");
        if (mfs_texto(m, "mapa.txt", &mapa)) fallo = 1;
    }
    tx_libera(&cod); if (mapa.d) tx_libera(&mapa);
    if (!fallo) {
        struct tx t; dzero(&t, sizeof t);
        tx_pon(&t, "# juego.txt: hecho por el Deconstructor de SOMA (formato 1)\n");
        tx_pon(&t, "titulo: "); tx_pon(&t, nombre); tx_pon(&t, "\nconsola: Neo Geo\n");
        tx_pon(&t, "tama\303\261o: "); tx_num(&t, n); tx_pon(&t, " bytes\ncrc32: "); tx_hex(&t, deco_crc32(orig, n), 8); tx_pon(&t, "\nsha256: "); tx_sha(&t, orig, n); tx_c(&t, '\n');
        tx_pon(&t, "nombre en el .neo: "); tx_pon(&t, h.nombre); tx_pon(&t, "\nfabricante: "); tx_pon(&t, h.fabricante); tx_pon(&t, "\na\303\261o: "); tx_num(&t, h.anio);
        tx_pon(&t, "\nNGH: "); tx_hex(&t, h.ngh, 4); tx_pon(&t, "\nROM: P "); tx_num(&t, h.p); tx_pon(&t, ", S "); tx_num(&t, h.s); tx_pon(&t, ", M "); tx_num(&t, h.m);
        tx_pon(&t, ", V1 "); tx_num(&t, h.v1); tx_pon(&t, ", V2 "); tx_num(&t, h.v2); tx_pon(&t, ", C "); tx_num(&t, h.c); tx_pon(&t, " bytes\n");
        tx_pon(&t, "\n# c\303\263mo se hizo\njugado: con "); tx_pon(&t, c->bios ? "la BIOS de SOMA, " : "tu BIOS, "); tx_num(&t, CUADROS); tx_pon(&t, " cuadros (30 segundos) con el mando a ratos, y ");
        tx_num(&t, c->cuadros_expl); tx_pon(&t, " explorando por ramas ("); tx_num(&t, c->ramas); tx_pon(&t, " partidas guardadas); ver cobertura.txt\n");
        tx_pon(&t, "instrucciones: "); tx_num(&t, r->instrucciones); tx_pon(&t, " (del 68000 y del Z80)\ndatos: "); tx_num(&t, r->datos); tx_pon(&t, " bytes\n");
        tx_pon(&t, "graficos: "); tx_num(&t, r->graficos); tx_pon(&t, " hojas ("); tx_num(&t, r->tiles_rom); tx_pon(&t, " letras de la capa fija y "); tx_num(&t, r->sprites); tx_pon(&t, " trozos de sprite)\nfotos: ");
        tx_num(&t, c->nfotos); tx_pon(&t, "\nmusica: "); tx_num(&t, r->musicas); tx_pon(&t, " escenas\n");
        if (intento == 1) tx_pon(&t, "nota: los saltos van con n\303\272meros, sin etiquetas (con etiquetas no sal\303\255a el mismo juego)\n");
        if (intento >= 2) tx_pon(&t, "nota: todo el c\303\263digo va como datos (con instrucciones no sal\303\255a el mismo juego)\n");
        if (ficha && ficha[0]) { tx_pon(&t, "\n# la ficha de la Juegoteca\n"); tx_pon(&t, ficha); if (ficha[dl(ficha) - 1] != '\n') tx_c(&t, '\n'); }
        if (mfs_texto(m, "juego.txt", &t)) fallo = 1;
        struct tx l; dzero(&l, sizeof l); tx_pon(&l, LEEME); if (mfs_texto(m, "LEEME.txt", &l)) fallo = 1;
    }
    if (!fallo) {
        uint32_t W = 320, H = 180; uint32_t *px = (uint32_t *)deco_alloc(W * H * 4);
        if (px) {
            for (uint32_t i = 0; i < W * H; i++) px[i] = 0xFF101826u;
            if (c->nfotos) { const struct foto *f = &c->foto[c->nfotos - 1]; for (uint32_t y = 0; y < 150; y++) for (uint32_t x = 0; x < 214; x++) px[(4 + y) * W + 4 + x] = f->px[(y * (uint32_t)f->h / 150) * (uint32_t)f->w + x * (uint32_t)f->w / 214]; }
            if (h.c >= 128) {                                          /* unos sprites, a la derecha */
                uint32_t c0 = CAB + h.p + h.s + h.m + h.v1 + h.v2;
                for (uint32_t k = 0; k < 24 && (k + 1) * 128 <= h.c; k++) {
                    uint8_t idx[256]; teja_lee(TEJA_NEOSPR, rom + c0 + k * 128, idx);
                    uint32_t x0 = 224 + (k % 4) * 22, y0 = 4 + (k / 4) * 22;
                    for (uint32_t y = 0; y < 16; y++) for (uint32_t x = 0; x < 16; x++) if (idx[y * 16 + x]) px[(y0 + y) * W + x0 + x] = G[15 - idx[y * 16 + x]];
                }
            }
            if (mfs_png(m, "vista_previa.png", px, W, H)) fallo = 1;
            if (!intento) { if (r->previa) deco_free(r->previa); r->previa = px; r->prev_w = W; r->prev_h = H; } else deco_free(px);
        }
    }
    if (fallo) { derr(err, cap_err, "Sin memoria para hacer la carpeta.", "", ""); return DECO_E_MEMORIA; }
    return 0;
}
