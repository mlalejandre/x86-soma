/* SOMA_734_DECONSTRUCTOR_MD: la Mega Drive en el Deconstructor (ver deco.h; la Game Boy esta en deco_gb.c, que hace lo mismo).
 *  1. Se juega solo 30 segundos (1800 cuadros) con pulsaciones de mando a ratos: el nucleo de la Mega Drive (md_core.c) avisa de
 *     cada instruccion del 68000 (que bytes de la ROM son codigo) y de cada escritura al YM2612 y al SN76489 (para el VGM); cada 6
 *     cuadros se mira la VRAM (tiles de 4 bits), la CRAM (las 4 paletas), la tabla de sprites y el plano A.
 *  2. Los tiles vistos se buscan en la ROM (32 bytes): las tiradas son regiones de graficos (tiles/, incpng 4bpp). Las paletas
 *     de 16 colores que esten en la ROM, en texto (paletas/, incpal).
 *  3. El codigo: un archivo por cada 64 KB (codigo/rom_00.asm...), con el ensamblador del 68000 de deco_68k.c. Cada instruccion se
 *     comprueba antes de escribirla (el texto vuelve a dar sus bytes); si no, va como datos.
 *  4. La musica: VGM (YM2612 y SN76489, como la consola) y WAV de lo que sono.
 * SOMA_776_DECO_MD_COMPLETO: lo mismo que la Game Boy en el 774 y el 775: tras los 30 segundos se explora por ramas (partidas
 * guardadas donde aparece codigo nuevo y pulsaciones al azar, siempre las mismas para la misma ROM); el codigo se sigue tambien
 * desde los vectores del 68000 y por las tablas de saltos (lea tabla,an ... jmp (an); jmp tabla(pc,dn.w) con una tabla de
 * desplazamientos o de bra); las zonas con forma de tiles de 4 bits que no se vieron salen como tiles/parece_*.png; y
 * cobertura.txt cuenta cuanto es codigo, tablas, graficos o datos y cuanto se ejecuto. */
#include "deco.h"
#include "deco_int.h"
#include "md_core.h"
#ifdef DED_DBG
#include <stdio.h>
#endif


#define CUADROS   1800
#define CADA      6
#define TV_MAX    16384
#define SPR_MAX   240
#define FON_MAX   12
#define PAL_MAX   256
#define EV_MAX    (1u << 21)
#define MATCH_MAX (1u << 20)
#define MCLK      53693175u
#define TRANSP    0xFFFF00FFu
#define ARCH_TAM  0x10000u                                               /* cada archivo de codigo: 64 KB */
/* SOMA_776_DECO_MD_COMPLETO */
#define EXPLORA_CUADROS 10800
#define TRAMO     240
#define RAMAS     12
#define QUIETOS   12
#define TABLA_MAX 256
/* SOMA_887_DECO_MUSICA */
#define SNAP_CADA 60                                                     /* una partida guardada cada segundo de los 30 primeros */
#define SNAP_N    (CUADROS / SNAP_CADA)
#define BUZ_N     0x12000u                                               /* la RAM del 68000 (64 KB) y la del Z80 (8 KB) */
#define PRUEBA_CUADROS 180                                               /* 3 s para ver si un numero hace algo */
#define CANCION_MAX    3600                                              /* cada cancion, como mucho 60 s */
#define CANCION_SIL    180                                               /* y se corta tras 3 s de silencio */
#define WAV_MUESTRA    15                                                /* el WAV de cada una: 15 s, mono, 22050 Hz */
#define MUSICA_PRESUP  (72u << 20)                                       /* lo que pueden ocupar todas (VGM y WAV) */
struct buz { uint16_t nnz, ncons; uint32_t f_ult, pc_ult, f_req0; uint8_t pend, v_ult; };
/* SOMA_900_DECO_PERSONAJES: cada vez que se ve un grupo de sprites en una foto: donde (el centro), su tamano, su paleta y que cuadro
 * es (el sprite de c->spr). Siguiendo los de una foto a la siguiente salen los objetos; sus cuadros, la hoja de cada personaje. */
#define APAR_MAX 65536u
struct apar { uint32_t foto; int16_t cx, cy; uint16_t w, h, spr; uint8_t pal; };

/* SOMA_896_DECO_ORIGEN: de cada tile visto, de donde salio (por el rastreo): o_tipo 0 sin mirar, OR_TAL (tal cual en la ROM, desde
 * o_dir), OR_DERIV (salio de leer la ROM entre o_lo y o_hi: descomprimido o calculado a partir de ahi), OR_NADA (no viene de la ROM) */
enum { OR_TAL = 1, OR_DERIV, OR_NADA };
struct tv { uint8_t b[32]; uint32_t h; int32_t off; int32_t o_dir; uint32_t o_lo, o_hi; uint8_t o_tipo; };
struct celda { uint16_t x, y; uint32_t tv; uint8_t fl; uint32_t col[16]; uint32_t hash; };
struct vista { uint32_t *px; uint16_t w, h; struct celda *c; uint32_t nc; uint32_t firma; };
struct ev { uint32_t t; uint8_t chip, puerto, v; };
/* SOMA_898_DECO_TABLAS: la compresion propia de cada juego, leida con su propio codigo. Al jugar se apunta, de cada rutina a la que se
 * llama (jsr/bsr), los registros de la entrada cuando alguno de a0-a6 apunta a datos de la ROM (una receta: la rutina, el registro y
 * su valor), y de cada 64 bytes de la ROM, que rutinas los leyeron (la mas interna y las tres de fuera). Despues, para cada trozo
 * que el rastreo (SOMA_896) vio descomprimir, se busca la rutina que lo leyo y una entrada suya con el registro apuntando al
 * principio del trozo: se vuelve a llamar a esa rutina en una copia de la consola (sin interrupciones, hasta que vuelve) y, si da los
 * mismos tiles que se vieron, la receta vale. Con ella se leen los demas trozos que apunten las tablas de la ROM donde esta la
 * direccion del visto (y los lea/movea.l del codigo al mismo registro): las fases, los personajes y los fondos que no se vieron. */
#define DED_PILA   64
#define DED_REC    16384u
#define DED_RH     65536u
#define DED_RC     32
#define DED_SENT   0x00A5A5A4u                                           /* la vuelta de la rutina en la copia: ahi se para */
#define DED_LIM    3000000u                                              /* instrucciones como mucho por llamada */
#define DED_SAL    (256u << 10)                                          /* lo que puede dar una llamada */
#define DED_PRUEBAS 3000u                                                /* llamadas como mucho en total */
struct ded_marco { uint32_t e, sp; };
struct ded_rec { uint32_t e, v, d[8], a[8]; uint8_t r; };
struct receta { uint32_t rec; uint32_t lo, hi; };                       /* la entrada que vale y el trozo visto con ella */
#define DED_DAT    256
struct ded_dato { uint32_t x, rc, n; };                                 /* un trozo que no es de graficos (niveles, mapas...) */

/* SOMA_776: una tabla de saltos: de direcciones (dc.l L_x) o de desplazamientos desde base (dc.w L_x-L_base) */
enum { TB_L = 1, TB_W };
struct tabla { uint32_t off, n, base; int tipo; };
struct cap {
    struct md *m; const uint8_t *rom; uint32_t n;
    uint8_t *ini;                                                       /* bits: inicio de instruccion ejecutada */
    struct tv *tv; uint32_t ntv; uint32_t *tvh; uint32_t tvh_cap;
    struct vista spr[SPR_MAX]; uint32_t nspr;
    struct vista fon[FON_MAX]; uint32_t nfon; uint32_t *fon_ult;
    uint8_t pal[PAL_MAX][32]; uint32_t npal;
    struct ev *ev; uint32_t nev;
    int16_t *wav; uint32_t nwav, capwav;
    int sin_mem;
    /* SOMA_776_DECO_MD_COMPLETO */
    uint32_t nejec, ejec_base, cuadros_expl, tramos, tramos_nuevos, ramas;
    uint32_t partidas, cuadros_part, ejec_part;                        /* SOMA_907_DECO_RECORRIDO: tus partidas jugadas y lo nuevo que dieron */
    uint32_t estaticos, vectores, tablas, entradas, parece_zonas, parece_tejas;
    struct tabla *tab; uint32_t ntab, tab_cap; uint8_t *tabmap;          /* las tablas de saltos que se leyeron (y sus bytes) */
    /* SOMA_887_DECO_MUSICA: el buzon del sonido y la prueba de sonido (ver prueba_sonido) */
    struct buz *buz; uint32_t f_actual; int modo_buz; uint32_t buz_dir; int buz_cons;
    uint32_t bloq[8], nbloq;                                             /* todas las candidatas: el juego no pide nada por ninguna */
    uint8_t *snap[SNAP_N]; uint32_t tam_est;
    struct ev *pev; uint32_t npev, cap_pev; int64_t pev_t0;               /* los eventos de una prueba (tiempos desde su principio) */
    uint32_t buzon, canciones, efectos, alias; int buzon_z80, buzon_hallado;
    uint8_t *copia;                                                      /* la ROM que usa el nucleo (para volver a jugar) */
    struct mfs *pmfs; uint8_t *pinf; uint32_t npinf; int prueba_hecha;   /* lo que dio la prueba (se hace una vez para todos los intentos) */
    /* SOMA_889_DECO_MD_COMPRIMIDOS */
    uint32_t n_nem, n_kos, tejas_comp, vistos_comp;                      /* cuantos trozos, sus tiles y los vistos que salen de ahi */
    /* SOMA_896_DECO_ORIGEN: las etiquetas del rastreo (ver md_origen_pon) y lo que dio */
    uint32_t *ti_ram, *ti_vram, *ti_cram, *ti_reg;
    uint32_t or_tal, or_tal_nuevos, or_comp, or_desc, or_nada, or_bloques, or_bloques_desc;
    /* SOMA_898_DECO_TABLAS: las llamadas vistas, quien lee cada trozo de la ROM, las recetas y la copia de la consola donde se prueban */
    struct ded_marco *ded_pila; uint32_t ded_np, ded_pc_ant;
    uint32_t *ded_lect; struct ded_rec *ded_rec; uint32_t ded_nrec, *ded_rh;
    struct receta ded_rc[DED_RC]; uint32_t ded_nrc;
    struct md *sb; uint8_t *sb_est; int sb_on; uint32_t sb_x, sb_sp;
    uint8_t *sb_esc, *sb_pag; uint16_t *sb_ult; uint8_t *sb_out; uint32_t sb_nout, sb_ndato, sb_nesc;
    uint32_t ded_pruebas, ded_bloques, ded_tejas, ded_datos, ded_vistos, ded_bytes, ded_slz;
    struct ded_dato ded_dat[DED_DAT];
    /* SOMA_900_DECO_PERSONAJES */
    struct apar *apar; uint32_t napar, nfotos; uint32_t personajes, pers_cuadros;
    /* SOMA_902_DECO_SONIDO_RUTINA: las rutinas que escriben en la RAM del Z80 (pedir algo al controlador de sonido) y cuantas veces */
    uint32_t son_rut[32], son_cnt[32], nson_rut; uint32_t rut_canciones, rut_efectos; int rut_hallado;
};
static int bit(const uint8_t *m, uint32_t i) { return m[i >> 3] >> (i & 7) & 1; }
static void pon_bit(uint8_t *m, uint32_t i) { m[i >> 3] |= (uint8_t)(1u << (i & 7)); }
static void quita_bit(uint8_t *m, uint32_t i) { m[i >> 3] &= (uint8_t)~(1u << (i & 7)); }
static uint32_t rgb9(uint16_t w) { uint32_t r = (w >> 1 & 7) * 36, g = (w >> 5 & 7) * 36, b = (w >> 9 & 7) * 36; return 0xFF000000u | r << 16 | g << 8 | b; }

static void ded_traza(struct cap *c, uint32_t pc);                     /* SOMA_898_DECO_TABLAS */
static void ded_lee(void *ctx, uint32_t dir);
static void traza(void *ctx, uint32_t pc) { struct cap *c = (struct cap *)ctx; if (pc < c->n && !(pc & 1) && !bit(c->ini, pc)) { pon_bit(c->ini, pc); c->nejec++; } if (c->ded_lect) ded_traza(c, pc); }
static void oye(void *ctx, int chip, int puerto, uint8_t v, int64_t mclk)
{
    struct cap *c = (struct cap *)ctx;
    if (c->nev >= EV_MAX || mclk < 0) return;
    struct ev *e = &c->ev[c->nev++]; e->t = (uint32_t)((uint64_t)mclk * 44100u / MCLK); e->chip = (uint8_t)chip; e->puerto = (uint8_t)puerto; e->v = v;
}
/* SOMA_887_DECO_MUSICA: las escrituras en la RAM. Al jugar los 30 s (modo 1) se busca el buzon del sonido: una direccion donde una
 * rutina deja un numero distinto de 0 y, como mucho 4 cuadros despues, OTRA rutina (el controlador de sonido) la pone a 0 al
 * recogerlo (asi funciona SMPS, el de Sonic, y la mayoria). En la prueba de sonido (modo 2) no deja que el juego escriba ahi
 * (solo el numero que se prueba, puesto a mano) y apunta si el controlador lo recogio. */
static int esc_ram(void *ctx, uint32_t dir, uint8_t v, uint32_t pc)
{
    struct cap *c = (struct cap *)ctx;
    if (c->modo_buz == 2) {
        if (dir == c->buz_dir) { if (v) return 1; c->buz_cons = 1; return 0; }   /* el juego no pide nada mientras se prueba */
        if (v) for (uint32_t i = 0; i < c->nbloq; i++) if (c->bloq[i] == dir) return 1;   /* (ni por otro hueco de la cola: en Sonic, el
                                                                         SEGA va por uno y la musica de la portada por otro) */
        return 0;
    }
    if (c->modo_buz == 3) return dir >= 0x10000u && !(pc & 0x80000000u);   /* SOMA_902: el juego no pide nada al Z80 mientras se prueba */
    if (c->modo_buz == 1 && dir >= 0x10000u && !(pc & 0x80000000u) && c->ded_pila) {   /* SOMA_902: quien escribe en la RAM del Z80 */
        uint32_t sp = c->m->cpu.a[7];
        while (c->ded_np && c->ded_pila[c->ded_np - 1].sp < sp) c->ded_np--;
        for (uint32_t k = 0; k < 4 && k < c->ded_np; k++) {
            uint32_t e = c->ded_pila[c->ded_np - 1 - k].e, z = 0;
            for (; z < c->nson_rut; z++) if (c->son_rut[z] == e) { c->son_cnt[z]++; break; }
            if (z == c->nson_rut && c->nson_rut < 32) { c->son_rut[z] = e; c->son_cnt[z] = 1; c->nson_rut++; }
        }
    }
    if (c->modo_buz != 1 || dir >= BUZ_N || !c->buz) return 0;
    struct buz *b = &c->buz[dir];
    if (v) { if (b->nnz < 65535) b->nnz++; b->f_ult = c->f_actual; b->pc_ult = pc; b->v_ult = v; b->pend = 1; }
    else if (b->pend) {
        b->pend = 0;
        if (pc != b->pc_ult && c->f_actual - b->f_ult <= 4) { if (b->ncons < 65535) b->ncons++; if (!b->f_req0) b->f_req0 = b->f_ult + 1; }
    }
    return 0;
}
static void oye_prueba(void *ctx, int chip, int puerto, uint8_t v, int64_t mclk)
{
    struct cap *c = (struct cap *)ctx;
    if (c->npev >= c->cap_pev || mclk < c->pev_t0) return;
    struct ev *e = &c->pev[c->npev++]; e->t = (uint32_t)((uint64_t)(mclk - c->pev_t0) * 44100u / MCLK); e->chip = (uint8_t)chip; e->puerto = (uint8_t)puerto; e->v = v;
}
static uint16_t mando(uint32_t f)
{
    if (f < 120) return 0;
    uint32_t k = f - 120; uint16_t b = 0;
    if ((k < 600 && k % 120 < 6) || k % 600 < 6) b |= MD_START;
    if (k > 200 && k % 37 < 4) b |= MD_A;
    if (k > 260 && k % 41 < 4) b |= MD_C;
    if (k > 300 && k % 89 < 3) b |= MD_B;
    if (k > 240) { uint32_t m = (k / 30) % 8; b |= m < 4 ? MD_DCHA : m == 4 ? MD_IZQ : m == 5 ? MD_ARRIBA : m == 6 ? MD_ABAJO : 0; }
    return b;
}
/* ---------------------------------------------------------------- tiles vistos */
static int trivial(const uint8_t *b, uint32_t n) { for (uint32_t i = 1; i < n; i++) if (b[i] != b[0]) return 0; return 1; }
static int32_t tv_pon(struct cap *c, const uint8_t *b)
{
    uint32_t h = fnv(b, 32), i = h & (c->tvh_cap - 1);
    while (c->tvh[i]) { struct tv *t = &c->tv[c->tvh[i] - 1]; int ig = 1; for (int k = 0; k < 32; k++) if (t->b[k] != b[k]) { ig = 0; break; } if (ig) return (int32_t)(c->tvh[i] - 1); i = (i + 1) & (c->tvh_cap - 1); }
    if (c->ntv >= TV_MAX) return -1;
    struct tv *t = &c->tv[c->ntv]; dmov(t->b, b, 32); t->h = h; t->off = -1; t->o_tipo = 0; t->o_dir = -1; t->o_lo = t->o_hi = 0;
    c->tvh[i] = ++c->ntv;
    return (int32_t)(c->ntv - 1);
}
/* SOMA_896_DECO_ORIGEN: de las 32 etiquetas de un tile en la VRAM, de donde salio. Tal cual: las 32 seguidas (byte k desde la
 * direccion de la ROM del byte 0 + k). Si no, de que trozo de la ROM se estaba leyendo: el grupo mas grande de etiquetas a menos de
 * 4 KB unas de otras (las tablas que use el descompresor quedan fuera, si son pocas). */
static void origen_tile(struct cap *c, struct tv *t, const uint32_t *g)
{
    (void)c;
    int seguidas = g[0] != 0;
    for (int k = 1; k < 32 && seguidas; k++) if (g[k] != g[0] + (uint32_t)k) seguidas = 0;
    if (seguidas) { t->o_tipo = OR_TAL; t->o_dir = (int32_t)(g[0] - 1); return; }
    uint32_t v[32]; int nv = 0;
    for (int k = 0; k < 32; k++) if (g[k]) v[nv++] = g[k] - 1;
    if (nv < 8) { if (!t->o_tipo) t->o_tipo = OR_NADA; return; }
    for (int a = 1; a < nv; a++) { uint32_t x = v[a]; int b = a; while (b > 0 && v[b - 1] > x) { v[b] = v[b - 1]; b--; } v[b] = x; }
    int mi = 0, mn = 0;
    for (int a = 0, b = 0; a < nv; a++) { if (b < a) b = a; while (b + 1 < nv && v[b + 1] - v[a] <= 4096) b++; if (b - a + 1 > mn) { mn = b - a + 1; mi = a; } }
    if (mn < 6) { if (!t->o_tipo) t->o_tipo = OR_NADA; return; }
    t->o_tipo = OR_DERIV; t->o_lo = v[mi]; t->o_hi = v[mi + mn - 1];
}
static void dibuja(uint32_t *px, uint32_t w, uint32_t x0, uint32_t y0, const uint8_t *tb, int fl, const uint32_t *col, int transp)
{
    uint8_t idx[64]; teja_lee(TEJA_4BPP, tb, idx);
    for (int y = 0; y < 8; y++) for (int x = 0; x < 8; x++) {
        uint8_t v = idx[(fl & 2 ? 7 - y : y) * 8 + (fl & 1 ? 7 - x : x)];
        if (transp && !v) continue;
        px[(y0 + (uint32_t)y) * w + x0 + (uint32_t)x] = col[v];
    }
}
/* se puede volver del dibujo al tile: cada color que usa el tile se lee como su indice (paletas con colores repetidos) */
static int reversible(const uint8_t *tb, const uint32_t *col)
{
    uint8_t idx[64]; teja_lee(TEJA_4BPP, tb, idx);
    for (int i = 0; i < 64; i++) if (color_cerca(col[idx[i]], col, 16) != idx[i]) return 0;
    return 1;
}
static uint32_t celda_hash(const uint32_t *px, uint32_t w, uint32_t x0, uint32_t y0, const uint32_t *col)
{
    uint8_t idx[64];
    for (int y = 0; y < 8; y++) for (int x = 0; x < 8; x++) idx[y * 8 + x] = (uint8_t)color_cerca(px[(y0 + (uint32_t)y) * w + x0 + (uint32_t)x], col, 16);
    return fnv(idx, 64);
}
static void paleta(const struct vdp *v, int p, uint32_t *col) { for (int k = 0; k < 16; k++) col[k] = rgb9(v->cram[p * 16 + k]); }
/* ---------------------------------------------------------------- una foto de la memoria de video */
static void foto(struct cap *c)
{
    struct vdp *v = &c->m->vdp;
    if (!(v->reg[1] & 0x40)) return;                                     /* pantalla apagada */
    /* SOMA_889: las tablas que se estan usando (los mapas de los planos A y B, el de la ventana si se ve, la tabla de sprites y la
     * del scroll horizontal) no son tiles: no se cuentan como vistos (si no, salian en no_en_rom.png) */
    uint8_t tabla[2048 / 8]; dzero(tabla, sizeof tabla);
    {   static const uint32_t CEL[4] = { 32, 64, 32, 128 };
        uint32_t pw = CEL[v->reg[16] & 3], ph = CEL[v->reg[16] >> 4 & 3], plano = pw * ph * 2;
        uint32_t ini[6], lar[6], nt = 0;
        ini[nt] = (uint32_t)(v->reg[2] & 0x38) << 10; lar[nt++] = plano;
        ini[nt] = (uint32_t)(v->reg[4] & 7) << 13; lar[nt++] = plano;
        if ((v->reg[17] & 0x9F) || (v->reg[18] & 0x9F)) { ini[nt] = (uint32_t)(v->reg[3] & ((v->reg[12] & 1) ? 0x3C : 0x3E)) << 10; lar[nt++] = ((v->reg[12] & 1) ? 64u : 32u) * 32 * 2; }
        ini[nt] = (uint32_t)(v->reg[13] & 0x3F) << 10; lar[nt++] = (v->reg[11] & 3) ? 896 : 4;
        for (uint32_t t = 0; t < nt; t++) for (uint32_t k = ini[t] / 32; k <= (ini[t] + lar[t] - 1) / 32 && k < 2048; k++) pon_bit(tabla, k);
        uint32_t sat = (v->reg[12] & 1) ? (uint32_t)(v->reg[5] & 0x7E) << 9 : (uint32_t)(v->reg[5] & 0x7F) << 9;
        for (uint32_t i = 0, k = 0; k < 80; k++) { uint32_t d = (sat + i * 8) & 0xFFFF; pon_bit(tabla, d / 32); uint32_t link = v->vram[d + 3] & 0x7F; if (!link || link >= 80) break; i = link; }
    }
    for (uint32_t i = 0; i < 2048; i++) {
        const uint8_t *b = v->vram + i * 32; if (bit(tabla, i) || trivial(b, 32)) continue;
        int32_t k = tv_pon(c, b);
        if (k >= 0 && c->ti_vram && c->tv[k].o_tipo != OR_TAL) origen_tile(c, &c->tv[k], c->ti_vram + i * 32);   /* SOMA_896 */
    }
    for (int p = 0; p < 4; p++) {
        uint8_t b[32]; for (int k = 0; k < 16; k++) { b[k * 2] = (uint8_t)(v->cram[p * 16 + k] >> 8); b[k * 2 + 1] = (uint8_t)v->cram[p * 16 + k]; }
        if (trivial(b, 32)) continue;
        uint32_t j = 0; for (; j < c->npal; j++) { int ig = 1; for (int x = 0; x < 32; x++) if (c->pal[j][x] != b[x]) { ig = 0; break; } if (ig) break; }
        if (j == c->npal && c->npal < PAL_MAX) dmov(c->pal[c->npal++], b, 32);
    }
    int h40 = v->reg[12] & 1;
    c->nfotos++;                                                         /* SOMA_900 */
    /* los sprites: la lista enlazada de la tabla; los que se tocan, juntos */
    {
        uint32_t sat = h40 ? (uint32_t)(v->reg[5] & 0x7E) << 9 : (uint32_t)(v->reg[5] & 0x7F) << 9;
        int maxs = h40 ? 80 : 64, n = 0, x[80], y[80], w[80], hh[80], grupo[80]; uint16_t at[80];
        for (int i = 0, k = 0; k < maxs; k++) {
            const uint8_t *e = v->vram + ((sat + (uint32_t)i * 8) & 0xFFFF);
            int yy = ((e[0] << 8 | e[1]) & 0x3FF) - 128, xx = ((e[6] << 8 | e[7]) & 0x1FF) - 128, sz = e[2], link = e[3] & 0x7F;
            at[n] = (uint16_t)(e[4] << 8 | e[5]); w[n] = ((sz >> 2) & 3) + 1; hh[n] = (sz & 3) + 1; x[n] = xx; y[n] = yy;
            if (xx > -32 && xx < 320 && yy > -32 && yy < 240) { grupo[n] = n; n++; }
            if (!link || link >= maxs) break;
            i = link;
        }
        /* SOMA_900_DECO_PERSONAJES: juntos, los que se tocan y tienen la misma paleta: asi un texto o un efecto con otra paleta que
         * pasa por encima ya no se pega al personaje */
        for (int i = 0; i < n; i++) for (int j = i + 1; j < n; j++)
            if ((at[i] >> 13 & 3) == (at[j] >> 13 & 3) && x[i] <= x[j] + w[j] * 8 && x[j] <= x[i] + w[i] * 8 && y[i] <= y[j] + hh[j] * 8 && y[j] <= y[i] + hh[i] * 8) { int a = grupo[i], b = grupo[j]; if (a != b) for (int k = 0; k < n; k++) if (grupo[k] == b) grupo[k] = a; }
        for (int gr = 0; gr < n; gr++) {
            int x0 = 9999, y0 = 9999, x1 = -9999, y1 = -9999, cuantos = 0;
            for (int i = 0; i < n; i++) if (grupo[i] == gr) { cuantos++; if (x[i] < x0) x0 = x[i]; if (y[i] < y0) y0 = y[i]; if (x[i] + w[i] * 8 > x1) x1 = x[i] + w[i] * 8; if (y[i] + hh[i] * 8 > y1) y1 = y[i] + hh[i] * 8; }
            if (!cuantos || x1 - x0 > 128 || y1 - y0 > 128) continue;
            uint32_t W = (uint32_t)(x1 - x0), H = (uint32_t)(y1 - y0);
            uint32_t *px = (uint32_t *)deco_alloc(W * H * 4); struct celda *ce = (struct celda *)deco_alloc(256 * (uint32_t)sizeof *ce);
            if (!px || !ce) { if (px) deco_free(px); if (ce) deco_free(ce); c->sin_mem = 1; return; }
            for (uint32_t k = 0; k < W * H; k++) px[k] = TRANSP;
            uint32_t nc = 0;
            for (int i = n - 1; i >= 0; i--) {                            /* el primero de la lista, encima */
                if (grupo[i] != gr) continue;
                int fl = (at[i] & 0x800 ? 1 : 0) | (at[i] & 0x1000 ? 2 : 0); uint32_t col[16]; paleta(v, at[i] >> 13 & 3, col); col[0] = TRANSP;
                for (int tx_ = 0; tx_ < w[i]; tx_++) for (int ty = 0; ty < hh[i]; ty++) {
                    int cx = fl & 1 ? w[i] - 1 - tx_ : tx_, cy = fl & 2 ? hh[i] - 1 - ty : ty;   /* los tiles van por columnas */
                    uint32_t t = ((uint32_t)(at[i] & 0x7FF) + (uint32_t)(tx_ * hh[i] + ty)) & 0x7FF;
                    const uint8_t *tb = v->vram + t * 32;
                    uint32_t px0 = (uint32_t)(x[i] - x0 + cx * 8), py0 = (uint32_t)(y[i] - y0 + cy * 8);
                    dibuja(px, W, px0, py0, tb, fl, col, 1);
                    if (!trivial(tb, 32) && nc < 256 && reversible(tb, col)) { int32_t k = tv_pon(c, tb); if (k >= 0) { struct celda *q = &ce[nc++]; q->x = (uint16_t)px0; q->y = (uint16_t)py0; q->tv = (uint32_t)k; q->fl = (uint8_t)fl; dmov(q->col, col, 64); } }
                }
            }
            for (uint32_t k = 0; k < nc; k++) ce[k].hash = celda_hash(px, W, ce[k].x, ce[k].y, ce[k].col);
            uint32_t firma = fnv((const uint8_t *)px, W * H * 4) ^ W * 131 ^ H;
            int repe = -1; for (uint32_t k = 0; k < c->nspr; k++) if (c->spr[k].firma == firma && c->spr[k].w == W && c->spr[k].h == H) { repe = (int)k; break; }
            if (repe < 0 && nc && c->nspr < SPR_MAX) {
                struct vista *vv = &c->spr[c->nspr]; vv->px = px; vv->w = (uint16_t)W; vv->h = (uint16_t)H; vv->c = ce; vv->nc = nc; vv->firma = firma;
                repe = (int)c->nspr++; px = 0; ce = 0;
            }
            if (px) deco_free(px);
            if (ce) deco_free(ce);
            if (repe >= 0 && c->apar && c->napar < APAR_MAX) {               /* SOMA_900_DECO_PERSONAJES: donde se vio este cuadro */
                int big = -1, area = -1; for (int i = 0; i < n; i++) if (grupo[i] == gr && w[i] * hh[i] > area) { area = w[i] * hh[i]; big = i; }
                struct apar *ap = &c->apar[c->napar++]; ap->foto = c->nfotos; ap->cx = (int16_t)((x0 + x1) / 2); ap->cy = (int16_t)((y0 + y1) / 2);
                ap->w = (uint16_t)W; ap->h = (uint16_t)H; ap->spr = (uint16_t)repe; ap->pal = (uint8_t)(big >= 0 ? at[big] >> 13 & 3 : 0);
            }
        }
    }
    /* el plano A entero */
    {
        static const int TAM[4] = { 32, 64, 0, 128 };
        int pw = TAM[v->reg[16] & 3], ph = TAM[v->reg[16] >> 4 & 3]; if (!pw) pw = 32; if (!ph) ph = 32;
        if (pw * ph > 4096) { if (pw == 128) pw = 64; ph = 4096 / pw; }
        uint32_t base = (uint32_t)(v->reg[2] & 0x38) << 10, nt = (uint32_t)(pw * ph), cambia = 0;
        for (uint32_t i = 0; i < nt; i++) { uint32_t e = (uint32_t)v->vram[(base + i * 2) & 0xFFFF] << 8 | v->vram[(base + i * 2 + 1) & 0xFFFF]; if (c->fon_ult[i] != e) cambia++; }
        if ((c->nfon == 0 || cambia > 200) && c->nfon < FON_MAX) {
            uint32_t W = (uint32_t)pw * 8, H = (uint32_t)ph * 8;
            uint32_t *px = (uint32_t *)deco_alloc(W * H * 4); struct celda *ce = (struct celda *)deco_alloc(nt * (uint32_t)sizeof *ce);
            if (!px || !ce) { if (px) deco_free(px); if (ce) deco_free(ce); c->sin_mem = 1; return; }
            uint32_t nc = 0;
            for (uint32_t i = 0; i < nt; i++) {
                uint32_t e = (uint32_t)v->vram[(base + i * 2) & 0xFFFF] << 8 | v->vram[(base + i * 2 + 1) & 0xFFFF];
                int fl = (e & 0x800 ? 1 : 0) | (e & 0x1000 ? 2 : 0); uint32_t col[16]; paleta(v, (int)(e >> 13 & 3), col);
                const uint8_t *tb = v->vram + (e & 0x7FF) * 32;
                uint32_t cx = (i % (uint32_t)pw) * 8, cy = (i / (uint32_t)pw) * 8;
                dibuja(px, W, cx, cy, tb, fl, col, 0);
                if (!trivial(tb, 32) && reversible(tb, col)) { int32_t k = tv_pon(c, tb); if (k >= 0) { struct celda *q = &ce[nc++]; q->x = (uint16_t)cx; q->y = (uint16_t)cy; q->tv = (uint32_t)k; q->fl = (uint8_t)fl; dmov(q->col, col, 64); } }
                c->fon_ult[i] = e;
            }
            if (nc < 4) { deco_free(px); deco_free(ce); return; }
            for (uint32_t k = 0; k < nc; k++) ce[k].hash = celda_hash(px, W, ce[k].x, ce[k].y, ce[k].col);
            struct vista *vv = &c->fon[c->nfon++]; vv->px = px; vv->w = (uint16_t)W; vv->h = (uint16_t)H; vv->c = ce; vv->nc = nc; vv->firma = 0;
        }
    }
}
/* ---------------------------------------------------------------- jugar */
/* SOMA_776_DECO_MD_COMPLETO: explorar por ramas (como deco_gb.c): la rama que mas da, tramos de 4 s con pulsaciones al azar, y
 * una rama nueva donde aparece codigo nuevo. Sin sonido. */
static uint32_t azar(uint32_t *s) { uint32_t x = *s; x ^= x << 13; x ^= x >> 17; x ^= x << 5; return *s = x ? x : 0x2545F491u; }
static const uint16_t COMBOS[] = { 0, MD_A, MD_B, MD_C, MD_START, MD_DCHA, MD_IZQ, MD_ARRIBA, MD_ABAJO, MD_DCHA | MD_A, MD_IZQ | MD_B,
                                   MD_DCHA | MD_C, MD_ARRIBA | MD_A, MD_ABAJO | MD_B, MD_A | MD_B | MD_C, MD_B | MD_C, MD_A | MD_C, MD_A | MD_B, MD_A, MD_DCHA, MD_START };
static int explora(struct cap *c, const struct deco_es *es)
{
    struct md *m = c->m;
    uint32_t tam = md_estado_tam();
    uint8_t *est[RAMAS]; uint32_t pts[RAMAS], usos[RAMAS]; int n = 0;
    est[0] = (uint8_t *)deco_alloc(tam);
    uint8_t *hall = (uint8_t *)deco_alloc(tam);                      /* la partida justo donde aparecio lo ultimo nuevo del tramo */
    if (!est[0] || !hall) { if (est[0]) deco_free(est[0]); if (hall) deco_free(hall); return 0; }
    if (!md_estado_guarda(m, est[0], tam)) { deco_free(est[0]); deco_free(hall); return 0; }
    pts[0] = 1; usos[0] = 0; n = 1;
    int ult = 0;                                                     /* la ultima rama guardada: la que mas lejos ha llegado */
    uint32_t sem = 0x9E3779B9u ^ c->n ^ (uint32_t)c->rom[0x18E] << 8 ^ c->rom[0x18F], quietos = 0;
    int16_t tmp[2048];
    while (c->cuadros_expl + TRAMO <= EXPLORA_CUADROS && quietos < QUIETOS) {
        if (es->cancela && es->cancela(es->ctx)) { for (int i = 0; i < n; i++) deco_free(est[i]); deco_free(hall); return DECO_E_CANCELA; }
        if (es->fase) es->fase(es->ctx, DECO_F_JUEGA, (int)((CUADROS + c->cuadros_expl) * 100 / (CUADROS + EXPLORA_CUADROS)));
        int k = 0;
        for (int i = 1; i < n; i++) if ((uint64_t)pts[i] * (usos[k] + 1) > (uint64_t)pts[k] * (usos[i] + 1)) k = i;
        if (c->tramos & 1) k = ult;                                    /* un tramo de cada dos, desde la ultima */
        if (md_estado_carga(m, est[k], tam)) break;
        usos[k]++;
        uint32_t antes = c->nejec, visto = c->nejec, dura = 0; uint16_t bot = 0; int hay = 0;
        for (uint32_t f = 0; f < TRAMO; f++) {
            if (!dura) { uint32_t r = azar(&sem); dura = 4 + r % 28; bot = COMBOS[(r >> 8) % (sizeof COMBOS / sizeof COMBOS[0])]; }
            dura--;
            m->pad[0].botones = bot;
            md_cuadro(m);
            while (son_saca(&m->son, tmp, 1024) > 0) { }
            if ((c->cuadros_expl + f) % 12 == 0) foto(c);
            if (c->sin_mem) { for (int i = 0; i < n; i++) deco_free(est[i]); deco_free(hall); return DECO_E_MEMORIA; }
            if (c->nejec != visto) { visto = c->nejec; hay = md_estado_guarda(m, hall, tam); }
        }
        c->cuadros_expl += TRAMO; c->tramos++;
        uint32_t nuevos = c->nejec - antes;
        if (!nuevos) { quietos++; continue; }
        quietos = 0; c->tramos_nuevos++; pts[k] += nuevos;
        int s = n;
        if (n < RAMAS) { est[n] = (uint8_t *)deco_alloc(tam); if (est[n]) n++; else s = -1; }
        else { s = -1; for (int i = 0; i < n; i++) if (i != k && (s < 0 || (uint64_t)pts[i] * (usos[s] + 1) < (uint64_t)pts[s] * (usos[i] + 1))) s = i; }
        if (s >= 0 && hay) { uint8_t *x = est[s]; est[s] = hall; hall = x; pts[s] = nuevos; usos[s] = 0; c->ramas++; ult = s; }
        else if (s == n - 1 && s > 0 && !hay) { deco_free(est[--n]); }
    }
    for (int i = 0; i < n; i++) deco_free(est[i]);
    deco_free(hall);
    return 0;
}
/* SOMA_907_DECO_RECORRIDO: las partidas que guardaste tu (o Consolas por el camino, cada 45 s de juego), copiadas a la carpeta como
 * partidas/NN.est: desde cada una, PARTIDA_CUADROS cuadros con el mando a ratos, como al explorar. Asi salen los graficos, los
 * personajes y el codigo de las fases a las que llegaste; jugando el solo desde el principio no pasa de la primera pantalla. */
#define PARTIDA_CUADROS 900                                              /* 15 s desde cada una */
#define PARTIDAS_MAX    42
static int recorre_partidas(struct cap *c, const struct deco_es *es)
{
    if (!es->lee) return 0;
    struct md *m = c->m;
    uint32_t tam = md_estado_tam(), sem = 0x51ED270Bu ^ c->n;
    int16_t tmp[2048];
    for (uint32_t i = 0; i < PARTIDAS_MAX; i++) {
        char rel[24] = "partidas/00.est"; rel[9] = (char)('0' + i / 10); rel[10] = (char)('0' + i % 10);
        uint8_t *d = 0; int n = es->lee(es->ctx, rel, &d);
        if (n <= 0) { if (d) deco_free(d); break; }                     /* van seguidas: la primera que falta, el final */
        int vale = (uint32_t)n == tam && !md_estado_carga(m, d, tam);
        deco_free(d);
        if (!vale) continue;
        if (es->cancela && es->cancela(es->ctx)) return DECO_E_CANCELA;
        /* el rastreo de origen (896) no va en las partidas: lo que trae esta, de origen desconocido (0); lo que cargue al jugar, con el suyo */
        if (c->ti_ram) { dzero(c->ti_ram, 65536 * 4); dzero(c->ti_vram, 65536 * 4); dzero(c->ti_cram, 64 * 4); dzero(c->ti_reg, 64 * 4); }
        c->partidas++;
        uint32_t antes = c->nejec, dura = 0; uint16_t bot = 0;
        for (uint32_t f = 0; f < PARTIDA_CUADROS; f++) {
            if (!dura) { uint32_t r = azar(&sem); dura = 4 + r % 28; bot = COMBOS[(r >> 8) % (sizeof COMBOS / sizeof COMBOS[0])]; }
            dura--;
            m->pad[0].botones = bot;
            md_cuadro(m);
            while (son_saca(&m->son, tmp, 1024) > 0) { }
            if (f % 12 == 0) foto(c);
            if (c->sin_mem) return DECO_E_MEMORIA;
        }
        c->cuadros_part += PARTIDA_CUADROS; c->ejec_part += c->nejec - antes;
    }
    return 0;
}
static int juega(struct cap *c, const struct deco_es *es)
{
    struct md *m = c->m;
    uint8_t *copia = (uint8_t *)deco_alloc(MD_ROM_MAX);
    if (!copia) return DECO_E_MEMORIA;
    dzero(copia, MD_ROM_MAX); dmov(copia, c->rom, c->n);
    if (md_carga(m, copia, c->n, -1)) { deco_free(copia); return DECO_E_ROM; }
    for (uint32_t i = 0; i < c->n; i++) if (copia[i] != c->rom[i]) { deco_free(copia); return DECO_E_FORMATO; }   /* entrelazada (.smd) */
    son_pon_salida(&m->son, 44100);
    m->deco_traza = traza; m->deco_oye = oye; m->deco_ctx = c;
    c->ti_ram = (uint32_t *)deco_alloc(65536 * 4); c->ti_vram = (uint32_t *)deco_alloc(65536 * 4);   /* SOMA_896_DECO_ORIGEN */
    c->ti_cram = (uint32_t *)deco_alloc(64 * 4); c->ti_reg = (uint32_t *)deco_alloc(64 * 4);
    if (c->ti_ram && c->ti_vram && c->ti_cram && c->ti_reg) {
        dzero(c->ti_ram, 65536 * 4); dzero(c->ti_vram, 65536 * 4); dzero(c->ti_cram, 64 * 4); dzero(c->ti_reg, 64 * 4);
        md_origen_pon(m, c->ti_ram, c->ti_vram, c->ti_cram, c->ti_reg);
    }
    if (c->buz) { m->deco_esc = esc_ram; c->modo_buz = 1; }               /* SOMA_887_DECO_MUSICA */
    if (c->ti_ram) {                                                     /* SOMA_898_DECO_TABLAS: con el rastreo */
        c->ded_pila = (struct ded_marco *)deco_alloc(DED_PILA * (uint32_t)sizeof(struct ded_marco));
        c->ded_lect = (uint32_t *)deco_alloc((c->n / 64 + 1) * 16); c->ded_rec = (struct ded_rec *)deco_alloc(DED_REC * (uint32_t)sizeof(struct ded_rec));
        c->ded_rh = (uint32_t *)deco_alloc(DED_RH * 4);
        if (c->ded_pila && c->ded_lect && c->ded_rec && c->ded_rh) {
            dzero(c->ded_lect, (c->n / 64 + 1) * 16); dzero(c->ded_rh, DED_RH * 4); c->ded_np = 0; c->ded_nrec = 0; c->ded_pc_ant = 0xFFFFFFFFu;
            m->deco_lee = ded_lee;
        } else {
            if (c->ded_pila) deco_free(c->ded_pila);
            if (c->ded_lect) deco_free(c->ded_lect);
            if (c->ded_rec) deco_free(c->ded_rec);
            if (c->ded_rh) deco_free(c->ded_rh);
            c->ded_pila = 0; c->ded_lect = 0; c->ded_rec = 0; c->ded_rh = 0;
        }
    }
    int16_t tmp[4096];
    for (uint32_t f = 0; f < CUADROS; f++) {
        c->f_actual = f;                                                 /* SOMA_887: y una partida guardada cada segundo */
        if (f % SNAP_CADA == 0 && c->tam_est) { uint8_t *s = (uint8_t *)deco_alloc(c->tam_est); if (s && !md_estado_guarda(m, s, c->tam_est)) { deco_free(s); s = 0; } c->snap[f / SNAP_CADA] = s; }
        if (es->cancela && es->cancela(es->ctx)) { m->deco_traza = 0; m->deco_oye = 0; m->deco_lee = 0; deco_free(copia); return DECO_E_CANCELA; }
        if (es->fase && f % 60 == 0) es->fase(es->ctx, DECO_F_JUEGA, (int)(f * 100 / (CUADROS + EXPLORA_CUADROS)));
        m->pad[0].botones = mando(f);
        md_cuadro(m);
        for (;;) {
            int k = son_saca(&m->son, tmp, 2048); if (k <= 0) break;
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
    m->deco_oye = 0;
    m->deco_esc = 0; c->modo_buz = 0;                                    /* SOMA_887 */
    c->ejec_base = c->nejec;
    int x = explora(c, es);                                          /* SOMA_776 */
    if (!x) x = recorre_partidas(c, es);                             /* SOMA_907_DECO_RECORRIDO */
    m->deco_traza = 0; m->deco_lee = 0;                              /* SOMA_898 */
    c->copia = copia;                                                /* SOMA_887: la prueba de sonido vuelve a jugar */
    return x;
}

/* ---------------------------------------------------------------- las regiones de la ROM que no son codigo */
enum { RG_GRAF = 1, RG_PAL, RG_NEM, RG_KOS, RG_JUEGO };                  /* SOMA_889: graficos con Nemesis o Kosinski; SOMA_898: con la del juego */
struct region { uint32_t off, len; int tipo; char archivo[48]; uint32_t ntejas, desde; uint32_t rc, h, sal; uint8_t fmt; };   /* SOMA_899: fmt 1 = SLZ */
struct match { uint32_t off, tv; };
static void ordena(struct match *m, uint32_t n)
{
    for (uint32_t i = n / 2; i-- > 0; ) { uint32_t r = i; for (;;) { uint32_t h = 2 * r + 1; if (h >= n) break; if (h + 1 < n && m[h + 1].off > m[h].off) h++; if (m[r].off >= m[h].off) break; struct match t = m[r]; m[r] = m[h]; m[h] = t; r = h; } }
    for (uint32_t k = n; k-- > 1; ) { struct match t = m[0]; m[0] = m[k]; m[k] = t; uint32_t r = 0; for (;;) { uint32_t h = 2 * r + 1; if (h >= k) break; if (h + 1 < k && m[h + 1].off > m[h].off) h++; if (m[r].off >= m[h].off) break; struct match q = m[r]; m[r] = m[h]; m[h] = q; r = h; } }
}
static int ejecutado(const struct cap *c, const uint8_t *codigo, uint32_t off, uint32_t len) { for (uint32_t i = 0; i < len; i++) if (off + i < c->n && codigo && bit(codigo, off + i)) return 1; return 0; }
static int solapa(const struct region *rg, uint32_t nr, uint32_t off, uint32_t len) { for (uint32_t i = 0; i < nr; i++) if (off < rg[i].off + rg[i].len && rg[i].off < off + len) return 1; return 0; }
static void nombre_off(char *o, uint32_t cap, const char *pre, uint32_t off, const char *ext)
{
    struct tx t; dzero(&t, sizeof t); tx_pon(&t, pre); tx_hex(&t, off, 6); tx_pon(&t, ext); dcp(o, t.d ? t.d : "", cap); tx_libera(&t);
}
static uint32_t busca_regiones(struct cap *c, const uint8_t *ocupa, struct region *rg, uint32_t maxr)
{
    uint32_t cap = 1; while (cap < c->ntv * 2 + 2) cap <<= 1;
    uint32_t *tab = (uint32_t *)deco_alloc(cap * 4); struct match *m = (struct match *)deco_alloc(MATCH_MAX * (uint32_t)sizeof *m);
    if (!tab || !m) { if (tab) deco_free(tab); if (m) deco_free(m); return 0; }
    dzero(tab, cap * 4);
    for (uint32_t i = 0; i < c->ntv; i++) { uint32_t j = c->tv[i].h & (cap - 1); while (tab[j]) j = (j + 1) & (cap - 1); tab[j] = i + 1; }
    uint32_t nm = 0;
    for (uint32_t o = 0; o + 32 <= c->n && nm < MATCH_MAX; o += 2) {
        if (ocupa && bit(ocupa, o)) continue;
        uint32_t h = fnv(c->rom + o, 32), j = h & (cap - 1);
        while (tab[j]) {
            struct tv *t = &c->tv[tab[j] - 1];
            if (t->h == h) { int ig = 1; for (int k = 0; k < 32; k++) if (t->b[k] != c->rom[o + (uint32_t)k]) { ig = 0; break; } if (ig) { m[nm].off = o; m[nm].tv = tab[j] - 1; nm++; break; } }
            j = (j + 1) & (cap - 1);
        }
    }
    deco_free(tab);
    ordena(m, nm);
    uint32_t nr = 0;
    for (uint32_t i = 0; i < nm && nr < maxr; ) {
        uint32_t ini = m[i].off, fin = ini + 32, j = i + 1;
        while (j < nm && m[j].off < fin + 8 * 32) { if ((m[j].off - ini) % 32 == 0 && m[j].off >= fin) fin = m[j].off + 32; j++; }
        uint32_t nt = (fin - ini) / 32;
        if (nt >= 2 && !ejecutado(c, ocupa, ini, fin - ini) && !solapa(rg, nr, ini, fin - ini)) {
            struct region *r = &rg[nr++]; r->off = ini; r->len = fin - ini; r->tipo = RG_GRAF; r->ntejas = nt; nombre_off(r->archivo, sizeof r->archivo, "tiles/rom_", ini, ".png");
            for (uint32_t k = i; k < j; k++) if (m[k].off >= ini && m[k].off < fin && (m[k].off - ini) % 32 == 0 && c->tv[m[k].tv].off < 0) c->tv[m[k].tv].off = (int32_t)m[k].off;
        }
        i = j;
    }
    deco_free(m);
    for (uint32_t p = 0; p < c->npal && nr < maxr; p++)
        for (uint32_t o = 0; o + 32 <= c->n; o += 2) {
            int ig = 1; for (int k = 0; k < 32; k++) if (c->rom[o + (uint32_t)k] != c->pal[p][k]) { ig = 0; break; }
            if (!ig || ejecutado(c, ocupa, o, 32) || solapa(rg, nr, o, 32)) continue;
            struct region *r = &rg[nr++]; r->off = o; r->len = 32; r->tipo = RG_PAL; nombre_off(r->archivo, sizeof r->archivo, "paletas/pal_", o, ".txt");
            break;
        }
    for (uint32_t a = 1; a < nr; a++) { struct region t = rg[a]; uint32_t b = a; while (b > 0 && rg[b - 1].off > t.off) { rg[b] = rg[b - 1]; b--; } rg[b] = t; }
    return nr;
}

/* ---------------------------------------------------------------- el codigo */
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
/* ---------------------------------------------------------------- SOMA_898_DECO_TABLAS: al jugar */
static void ded_apunta(struct cap *c, uint32_t e, uint32_t v, int r)
{
    uint32_t h = (e * 2654435761u) ^ (v * 40503u) ^ (uint32_t)r, i = h & (DED_RH - 1);
    while (c->ded_rh[i]) { const struct ded_rec *q = &c->ded_rec[c->ded_rh[i] - 1]; if (q->e == e && q->v == v && q->r == r) return; i = (i + 1) & (DED_RH - 1); }
    if (c->ded_nrec >= DED_REC) return;
    struct ded_rec *q = &c->ded_rec[c->ded_nrec++]; const struct m68k *k = &c->m->cpu;
    q->e = e; q->v = v; q->r = (uint8_t)r;
    for (int j = 0; j < 8; j++) { q->d[j] = k->d[j]; q->a[j] = k->a[j]; }
    c->ded_rh[i] = c->ded_nrec;
}
static void ded_traza(struct cap *c, uint32_t pc)
{
    uint32_t pp = c->ded_pc_ant; c->ded_pc_ant = pc;
    if (pp + 2 > c->n || (pp & 1)) return;
    uint16_t op = be16(c->rom + pp);
    if ((op & 0xFFC0) != 0x4E80 && (op & 0xFF00) != 0x6100) return;   /* jsr / bsr: pc es la entrada de una rutina */
    const struct m68k *k = &c->m->cpu; uint32_t sp = k->a[7];
    while (c->ded_np && c->ded_pila[c->ded_np - 1].sp <= sp) c->ded_np--;   /* las que ya volvieron */
    if (c->ded_np < DED_PILA) { c->ded_pila[c->ded_np].e = pc; c->ded_pila[c->ded_np].sp = sp; c->ded_np++; }
    for (int r = 0; r < 7; r++) { uint32_t v = k->a[r] & 0xFFFFFFu; if (v >= 0x200 && v < c->n && !bit(c->ini, v & ~1u)) ded_apunta(c, pc, v, r); }
}
static void ded_lee(void *ctx, uint32_t dir)
{
    struct cap *c = (struct cap *)ctx;
    if (dir >= c->n) return;
    if (c->sb_on) {                                                     /* en la copia: que paginas de 256 bytes desde x se leen */
        if (dir >= c->sb_x && dir - c->sb_x < 1024u * 256u) { uint32_t o = dir - c->sb_x; pon_bit(c->sb_pag, o >> 8); if ((o & 255) + 1 > c->sb_ult[o >> 8]) c->sb_ult[o >> 8] = (uint16_t)((o & 255) + 1); }
        return;
    }
    uint32_t sp = c->m->cpu.a[7];
    while (c->ded_np && c->ded_pila[c->ded_np - 1].sp < sp) c->ded_np--;
    uint32_t *L = c->ded_lect + (dir >> 6) * 4;
    for (uint32_t k = 0; k < 4; k++) L[k] = k < c->ded_np ? c->ded_pila[c->ded_np - 1 - k].e + 1 : 0;
}
static int sb_esc(void *ctx, uint32_t dir, uint8_t v, uint32_t pc)
{
    (void)v; (void)pc;
    struct cap *c = (struct cap *)ctx;
    if (dir < 0x10000u && !(dir <= (c->sb_sp & 0xFFFFu) + 4 && dir + 4096 > (c->sb_sp & 0xFFFFu))) { pon_bit(c->sb_esc, dir); c->sb_nesc++; }   /* la pila no cuenta */
    return 0;
}
static void sb_dato(void *ctx, uint16_t v)
{
    struct cap *c = (struct cap *)ctx;
    if (c->sb_ndato + 2 <= DED_SAL) { c->sb_out[c->sb_ndato] = (uint8_t)(v >> 8); c->sb_out[c->sb_ndato + 1] = (uint8_t)v; }
    c->sb_ndato += 2;
}
/* Llama a la rutina de la receta con el registro apuntando a x, en la copia de la consola. Lo que da queda en c->sb_out (c->sb_nout
 * bytes: lo escrito por el puerto de datos del VDP o el trozo mas largo escrito en la RAM) y devuelve los bytes de la ROM leidos
 * seguidos desde x; 0 si no vuelve, se cuelga o no da nada. */
static uint32_t sb_llama(struct cap *c, const struct ded_rec *q, uint32_t x)
{
    struct md *s = c->sb;
    if (!s || !c->sb_est || c->ded_pruebas >= DED_PRUEBAS) return 0;
    c->ded_pruebas++;
    if (md_estado_carga(s, c->sb_est, c->tam_est)) return 0;
    uint32_t sp = q->a[7] & 0xFFFFFFu;
    if (sp < 0xE00000u || (sp & 1)) return 0;
    struct m68k *k = &s->cpu;
    for (int j = 0; j < 8; j++) { k->d[j] = q->d[j]; k->a[j] = q->a[j]; }
    k->a[q->r] = x;
    m68k_pon_sr(k, 0x2700); k->a[7] = sp; k->ipl = 0; k->parado = 0; k->pc = q->e;
    for (int b = 0; b < 4; b++) s->ram[(sp + (uint32_t)b) & 0xFFFF] = (uint8_t)(DED_SENT >> (24 - 8 * b));
    dzero(c->sb_esc, 65536 / 8); dzero(c->sb_pag, 1024 / 8); dzero(c->sb_ult, 1024 * 2);
    c->sb_ndato = 0; c->sb_nout = 0; c->sb_nesc = 0; c->sb_x = x; c->sb_sp = sp; c->sb_on = 1;
    s->deco_traza = 0; s->deco_oye = 0; s->deco_esc = sb_esc; s->deco_dato = sb_dato; s->deco_lee = ded_lee; s->deco_ctx = c;
    uint32_t i = 0;
    for (; i < DED_LIM; i++) {
        if ((k->pc & 0xFFFFFFu) == DED_SENT) break;
        if (k->doble_fallo || k->parado || c->sb_ndato > DED_SAL) break;
        if (i == 300000u && !c->sb_nesc && !c->sb_ndato) break;            /* sin escribir nada: no esta descomprimiendo */
        m68k_paso(k);
    }
    c->sb_on = 0;
    s->deco_esc = 0; s->deco_dato = 0; s->deco_lee = 0;
    if ((k->pc & 0xFFFFFFu) != DED_SENT) return 0;
    if (c->sb_ndato >= 64 && c->sb_ndato <= DED_SAL) c->sb_nout = c->sb_ndato;
    else {                                                              /* lo escrito en la RAM: el trozo seguido mas largo */
        uint32_t mi = 0, mn = 0;
        for (uint32_t a = 0; a < 65536; ) {
            if (!bit(c->sb_esc, a)) { a++; continue; }
            uint32_t b = a, f = a; while (b < 65536 && (bit(c->sb_esc, b) || (b + 1 < 65536 && bit(c->sb_esc, b + 1)))) { if (bit(c->sb_esc, b)) f = b; b++; }
            if (f + 1 - a > mn) { mn = f + 1 - a; mi = a; }
            a = b;
        }
        if (mn < 64) return 0;
        dmov(c->sb_out, s->ram + mi, mn); c->sb_nout = mn;
    }
    uint32_t pg = 0; while (pg < 1024 && bit(c->sb_pag, pg)) pg++;     /* las paginas seguidas desde x; de la ultima, hasta lo ultimo leido */
    return pg ? (pg - 1) * 256u + c->sb_ult[pg - 1] : 0;
}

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
static void marca_codigo(struct cap *c, const struct region *rg, uint32_t nr, uint8_t *codigo, uint8_t *etiq)
{
    uint32_t nb = c->n / 8 + 1;
    struct mc q; dzero(&q, sizeof q); q.c = c; q.codigo = codigo; q.dentro = codigo + nb; q.etiq = etiq;
    q.en_rg = (uint8_t *)deco_alloc(nb); q.cap = 65536; q.pila = (uint32_t *)deco_alloc(q.cap * 4);
    if (!c->tabmap) c->tabmap = (uint8_t *)deco_alloc(nb);
    if (!q.en_rg || !q.pila || !c->tabmap) { if (q.en_rg) deco_free(q.en_rg); if (q.pila) deco_free(q.pila); return; }
    dzero(q.en_rg, nb); dzero(c->tabmap, nb);
    c->ntab = 0; c->estaticos = 0; c->vectores = 0; c->tablas = 0; c->entradas = 0;
    for (uint32_t i = 0; i < nr; i++) for (uint32_t k = 0; k < rg[i].len; k++) pon_bit(q.en_rg, rg[i].off + k);
    for (uint32_t o = 0x200; o < c->n; o += 2) if (bit(c->ini, o) && !bit(q.en_rg, o)) traza_tramo(&q, o);   /* lo ejecutado, en orden */
    for (uint32_t v = 4; v < 0x100; v += 4) {                          /* los vectores: arranque, excepciones, interrupciones, trap */
        uint32_t d = be32(c->rom + v);
        if (destino_ok(&q, d, 0)) { pon_bit(etiq, d); if (!bit(codigo, d)) { traza_tramo(&q, d); if (bit(codigo, d)) c->vectores++; } }
    }
    uint32_t pasos = 0;
    while (q.np && pasos++ < 400000) traza_tramo(&q, q.pila[--q.np]);
    deco_free(q.pila); deco_free(q.en_rg);
}
/* SOMA_776_DECO_MD_COMPLETO: cobertura.txt, como en la Game Boy (deco_gb.c), por trozos de 64 KB */
enum { COB_CODIGO, COB_TABLA, COB_GRAF, COB_OTRO, COB_DATOS, COB_N };
static void pct(struct tx *t, uint32_t a, uint32_t b)
{
    uint32_t p = b ? (uint32_t)((uint64_t)a * 1000 / b) : 0;
    tx_c(t, ' '); if (p < 1000) tx_c(t, ' '); if (p < 100) tx_c(t, ' ');
    tx_num(t, p / 10); tx_c(t, ','); tx_num(t, p % 10); tx_c(t, '%');
}
static int cobertura(struct cap *c, struct mfs *m, const uint32_t *cob, uint32_t narch)
{
    struct tx t; dzero(&t, sizeof t);
    uint32_t tot[COB_N] = { 0 }, ej = 0;
    for (uint32_t a = 0; a < narch; a++) for (int k = 0; k < COB_N; k++) tot[k] += cob[a * COB_N + k];
    for (uint32_t i = 0; i < c->n; i += 2) if (bit(c->ini, i)) ej += 2;
    tx_pon(&t, "# cobertura.txt: cu\303\241nto de la ROM ha entendido el Deconstructor de SOMA\n\n");
    tx_pon(&t, "c\303\263mo se jug\303\263:\n");
    tx_pon(&t, "  30 segundos con pulsaciones de mando a ratos (1.800 cuadros)\n");
    tx_pon(&t, "  y despu\303\251s, explorando por ramas: "); tx_num(&t, c->cuadros_expl); tx_pon(&t, " cuadros en "); tx_num(&t, c->tramos);
    tx_pon(&t, " tramos de 4 s; "); tx_num(&t, c->tramos_nuevos); tx_pon(&t, " dieron c\303\263digo nuevo y de ellos salieron "); tx_num(&t, c->ramas);
    tx_pon(&t, " ramas (partidas guardadas)\n");
    tx_pon(&t, "  ejecutado: "); tx_num(&t, ej); tx_pon(&t, " bytes ("); tx_num(&t, c->ejec_base * 2); tx_pon(&t, " en los 30 segundos y ");
    tx_num(&t, c->nejec > c->ejec_base ? (c->nejec - c->ejec_base) * 2 : 0); tx_pon(&t, " m\303\241s explorando)\n\n");
    tx_pon(&t, "lo que se sigui\303\263 sin ejecutarlo:\n");
    tx_pon(&t, "  instrucciones encontradas siguiendo el c\303\263digo: "); tx_num(&t, c->estaticos); tx_c(&t, '\n');
    tx_pon(&t, "  vectores del 68000 que llevan a c\303\263digo no ejecutado: "); tx_num(&t, c->vectores); tx_c(&t, '\n');
    tx_pon(&t, "  tablas de saltos (jmp/jsr con una tabla de direcciones, de desplazamientos o de bra): "); tx_num(&t, c->tablas);
    tx_pon(&t, "; "); tx_num(&t, c->entradas); tx_pon(&t, " entradas en total\n\n");
    tx_pon(&t, "en toda la ROM ("); tx_num(&t, c->n); tx_pon(&t, " bytes):\n");
    static const char *const NOM[COB_N] = { "c\303\263digo (instrucciones)", "tablas de saltos", "gr\303\241ficos (PNG editables)", "paletas", "datos sin saber qu\303\251 son" };
    for (int k = 0; k < COB_N; k++) { tx_pon(&t, "  "); pct(&t, tot[k], c->n); tx_c(&t, ' '); tx_pon(&t, NOM[k]); tx_pon(&t, " ("); tx_num(&t, tot[k]); tx_pon(&t, " bytes)\n"); }
    tx_pon(&t, "  "); pct(&t, ej, c->n); tx_pon(&t, " se ejecut\303\263 al jugar\n");
    uint32_t vacio = 0; for (uint32_t i = 0; i < c->n; ) { uint8_t v = c->rom[i]; uint32_t j = i; while (j < c->n && c->rom[j] == v) j++; if (j - i >= 64 && (v == 0xFF || v == 0x00)) vacio += j - i; i = j; }
    if (c->parece_zonas) { tx_pon(&t, "  de los gr\303\241ficos, "); tx_num(&t, c->parece_tejas); tx_pon(&t, " tiles en "); tx_num(&t, c->parece_zonas);
                           tx_pon(&t, " zonas no se vieron al jugar pero lo parecen (tiles/parece_*.png)\n"); }
    tx_pon(&t, "  de los datos, "); tx_num(&t, vacio); tx_pon(&t, " bytes son relleno ($FF o $00 seguidos): sitio libre del cartucho\n\n");
    tx_pon(&t, "archivo a archivo (c\303\263digo, tablas, gr\303\241ficos, paletas, datos, ejecutado):\n");
    for (uint32_t a = 0; a < narch; a++) {
        uint32_t ini = a * ARCH_TAM, fin = ini + ARCH_TAM > c->n ? c->n : ini + ARCH_TAM, eb = 0;
        for (uint32_t i = ini; i < fin; i += 2) if (bit(c->ini, i)) eb += 2;
        tx_pon(&t, "  rom_"); tx_hex(&t, a, 2); tx_pon(&t, ".asm:");
        for (int k = 0; k < COB_N; k++) pct(&t, cob[a * COB_N + k], fin - ini);
        tx_pon(&t, "   ej."); pct(&t, eb, fin - ini); tx_c(&t, '\n');
    }
    tx_pon(&t, "\nLo que queda como datos puede ser c\303\263digo al que no se lleg\303\263 (niveles posteriores, saltos calculados que no se\n");
    tx_pon(&t, "pudieron seguir), gr\303\241ficos comprimidos, textos, mapas o la m\303\272sica. Se monta igual y se puede editar a mano.\n");
    return mfs_texto(m, "cobertura.txt", &t) ? -1 : 0;
}
static void dato_linea(struct tx *t, const uint8_t *p, uint32_t n) { tx_pon(t, "    dc.b "); for (uint32_t i = 0; i < n; i++) { if (i) tx_pon(t, ","); tx_c(t, '$'); tx_hex(t, p[i], 2); } tx_c(t, '\n'); }
static int hace_codigo(struct cap *c, struct region *rg, uint32_t nr, struct mfs *m, int intento, struct deco_res *r, struct tx *mapa)
{
    uint32_t nb = c->n / 8 + 1;
    uint8_t *codigo = (uint8_t *)deco_alloc(nb * 2), *etiq = (uint8_t *)deco_alloc(nb);   /* codigo: inicios, y detras "dentro de" */
    if (!codigo || !etiq) { if (codigo) deco_free(codigo); if (etiq) deco_free(etiq); return DECO_E_MEMORIA; }
    dzero(codigo, nb * 2); dzero(etiq, nb);
    if (intento < 2) marca_codigo(c, rg, nr, codigo, etiq);
    if (intento < 2) for (uint32_t i = 0; i < c->ntab; i++) { uint32_t f = c->tab[i].off + c->tab[i].n * (c->tab[i].tipo == TB_L ? 4u : 2u);   /* SOMA_776 */
        for (uint32_t k = 0; k < nr; k++) if (c->tab[i].off < rg[k].off + rg[k].len && rg[k].off < f) { c->tab[i].n = 0; break; } }
    uint8_t *tini = (uint8_t *)deco_alloc(nb); if (!tini) { deco_free(codigo); deco_free(etiq); return DECO_E_MEMORIA; }
    dzero(tini, nb);
    if (intento < 2) for (uint32_t i = 0; i < c->ntab; i++) if (c->tab[i].n) pon_bit(tini, c->tab[i].off);
    for (uint32_t o = 0; o < c->n; o++) if (bit(etiq, o) && !bit(codigo, o) && !bit(tini, o)) quita_bit(etiq, o);   /* etiquetas solo en inicios (y tablas) */
    for (uint32_t i = 0; i < nr; i++) for (uint32_t k = 0; k < rg[i].len; k++) quita_bit(etiq, rg[i].off + k);
    struct gen gn; dzero(&gn, sizeof gn); gn.c = c; gn.etiq = etiq; gn.intento = intento;
    uint32_t narch = (c->n + ARCH_TAM - 1) / ARCH_TAM, ir = 0, hasta = 0;   /* hasta: donde acaba el ultimo trozo escrito */
    uint32_t *cob = (uint32_t *)deco_alloc(narch * COB_N * 4);
    if (!cob) { deco_free(codigo); deco_free(etiq); deco_free(tini); return DECO_E_MEMORIA; }
    dzero(cob, narch * COB_N * 4);
    for (uint32_t a = 0; a < narch; a++) {
        uint32_t ini = a * ARCH_TAM, fin = ini + ARCH_TAM > c->n ? c->n : ini + ARCH_TAM;
        struct tx t; dzero(&t, sizeof t);
        tx_pon(&t, "; codigo/rom_"); tx_hex(&t, a, 2); tx_pon(&t, ".asm: la ROM de $"); tx_hex(&t, ini, 6); tx_pon(&t, " a $"); tx_hex(&t, fin - 1, 6); tx_pon(&t, " (Motorola 68000).\n");
        tx_pon(&t, "; Hecho por el Deconstructor de SOMA. Lo que se ejecut\303\263 al jugar (y lo que se sigue de ah\303\255) va como instrucciones;\n");
        tx_pon(&t, "; lo dem\303\241s, como datos (dc.b). Las etiquetas (L_000200) son destinos de saltos: su direcci\303\263n.\n");
        tx_pon(&t, "; Las tablas de saltos van como dc.l L_... (direcciones) o dc.w L_...-L_... (desplazamientos).\n");   /* SOMA_776 */
        tx_pon(&t, "; Los tama\303\261os van siempre (.b .w .l; los saltos .s o .w) para que salgan los mismos bytes. Se puede editar:\n");
        tx_pon(&t, "; \302\253Reconstruir\302\273 lo vuelve a montar. Si cambias el tama\303\261o de algo, lo de detr\303\241s se mueve.\n\n");
        tx_pon(&t, "    rom $"); tx_hex(&t, ini, 6); tx_pon(&t, "\n    org $"); tx_hex(&t, ini, 6); tx_pon(&t, "\n\n");
        if (a == 0) tx_pon(&t, "    ; los vectores del 68000 ($000-$0FF: pila, arranque, interrupciones) y la cabecera de Sega ($100-$1FF)\n");
        uint8_t pend[16]; uint32_t np = 0;
        while (ir < nr && rg[ir].off + rg[ir].len <= ini) ir++;
        uint32_t o0 = ini;                                                 /* SOMA_889: un trozo que viene del archivo de antes */
        if (hasta > ini) { o0 = hasta < fin ? hasta : fin;
            tx_pon(&t, "    ; lo de antes de aqu\303\255 es el final de un trozo del archivo anterior\n    rom $"); tx_hex(&t, o0, 6); tx_pon(&t, "\n    org $"); tx_hex(&t, o0, 6); tx_pon(&t, "\n\n"); }
        for (uint32_t o = o0; o < fin; ) {
            int en_rg = ir < nr && rg[ir].off == o;
            uint32_t sig = ir < nr && rg[ir].off < fin ? rg[ir].off : fin;
            int l = 0;
            if (!en_rg && bit(tini, o)) {                                  /* SOMA_776: una tabla de saltos */
                const struct tabla *tb = 0; for (uint32_t i = 0; i < c->ntab; i++) if (c->tab[i].off == o && c->tab[i].n) { tb = &c->tab[i]; break; }
                uint32_t paso = tb && tb->tipo == TB_L ? 4 : 2;
                if (tb && o + tb->n * paso <= sig) {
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
                    cob[a * COB_N + COB_TABLA] += tb->n * paso;
                    o += tb->n * paso; continue;
                }
            }
            if (!en_rg && bit(codigo, o)) { l = instr_ok(c, o, c->n, 0, 0); if (o + (uint32_t)l > sig) l = 0; }
            int lab = !intento && !en_rg && l && bit(etiq, o);
            if ((en_rg || l || np == 16) && np) { dato_linea(&t, pend, np); r->datos += np; np = 0; }
            if (lab) { char e[16]; nombre_etiq(e, o); tx_pon(&t, e); tx_pon(&t, ":\n"); }
            if (o == 0x200 && a == 0) tx_pon(&t, "    ; aqu\303\255 suele empezar el programa (el vector de arranque dice d\303\263nde)\n");
            if (en_rg) {
                struct region *q = &rg[ir];
                if (q->tipo == RG_GRAF) {
                    if (q->archivo[6] == 'p') tx_pon(&t, "    ; parecen gr\303\241ficos: no se vieron al jugar\n");
                    tx_pon(&t, "    incpng \""); tx_pon(&t, q->archivo); tx_pon(&t, "\", 4bpp, "); tx_num(&t, q->ntejas); tx_c(&t, '\n'); }
                else if (q->tipo == RG_NEM || q->tipo == RG_KOS) {          /* SOMA_889 */
                    tx_pon(&t, q->tipo == RG_NEM ? "    ; gr\303\241ficos comprimidos (Nemesis): el PNG es lo que sale al descomprimir\n" : "    ; gr\303\241ficos comprimidos (Kosinski): el PNG es lo que sale al descomprimir\n");
                    tx_pon(&t, "    incpng \""); tx_pon(&t, q->archivo); tx_pon(&t, q->tipo == RG_NEM ? "\", nemesis, " : "\", kosinski, ");
                    tx_num(&t, q->len); tx_pon(&t, ", "); tx_num(&t, q->ntejas); tx_pon(&t, ", "); tx_num(&t, q->desde); tx_c(&t, '\n'); }
                else if (q->tipo == RG_JUEGO) {                              /* SOMA_898_DECO_TABLAS */
                    tx_pon(&t, "    ; gr\303\241ficos con la compresi\303\263n propia del juego (los descomprime su rutina $");
                    tx_hex(&t, c->ded_rec[c->ded_rc[q->rc].rec].e, 6); tx_pon(&t, "): el PNG es lo que sale");
                    if (q->sal) { tx_pon(&t, "\n    ; (desde el byte "); tx_num(&t, q->sal); tx_pon(&t, " de lo descomprimido: delante va otra cosa, como un mapa de tiles)"); }
                    tx_pon(&t, ". Se ve y se\n");
                    if (q->fmt == 1) {                                           /* SOMA_899_DECO_SLZ */
                        tx_pon(&t, "    ; cambiar: es SLZ (la de los juegos de Sik): se vuelve a comprimir al montar, sin pasarse de lo que ocupaba\n");
                        tx_pon(&t, "    incpng \""); tx_pon(&t, q->archivo); tx_pon(&t, "\", slz, "); tx_num(&t, q->len); tx_pon(&t, ", "); tx_num(&t, q->ntejas);
                        tx_pon(&t, ", "); tx_num(&t, q->desde); tx_pon(&t, ", "); tx_num(&t, q->sal); tx_c(&t, '\n');
                    } else {
                    tx_pon(&t, "    ; puede copiar, pero esta compresi\303\263n a\303\272n no se sabe rehacer: si lo cambias, no se monta\n");
                    tx_pon(&t, "    incpng \""); tx_pon(&t, q->archivo); tx_pon(&t, "\", juego, "); tx_num(&t, q->len); tx_pon(&t, ", "); tx_num(&t, q->ntejas);
                    tx_pon(&t, ", "); tx_num(&t, q->desde); tx_pon(&t, ", $"); tx_hex(&t, q->h, 8); tx_c(&t, '\n'); } }
                else { tx_pon(&t, "    incpal \""); tx_pon(&t, q->archivo); tx_pon(&t, "\", 16\n"); }
                cob[a * COB_N + (q->tipo != RG_PAL ? COB_GRAF : COB_OTRO)] += q->len;
                o += q->len; hasta = o; ir++; continue;
            }
            if (l) {
                char ins[160]; m68_dis(c->rom + o, c->n - o, o, ins, sizeof ins, etiqueta, &gn, 0);
                tx_pon(&t, "    "); tx_pon(&t, ins); tx_c(&t, '\n');
                cob[a * COB_N + COB_CODIGO] += (uint32_t)l;
                r->instrucciones++; o += (uint32_t)l; continue;
            }
            pend[np++] = c->rom[o]; o++;
            cob[a * COB_N + COB_DATOS]++;
        }
        if (np) { dato_linea(&t, pend, np); r->datos += np; }
        char ruta[40]; struct tx rn; dzero(&rn, sizeof rn); tx_pon(&rn, "codigo/rom_"); tx_hex(&rn, a, 2); tx_pon(&rn, ".asm"); dcp(ruta, rn.d ? rn.d : "", sizeof ruta); tx_libera(&rn);
        if (mfs_texto(m, ruta, &t)) { deco_free(codigo); deco_free(etiq); return DECO_E_MEMORIA; }
        tx_pon(mapa, "archivo "); tx_pon(mapa, ruta); tx_c(mapa, '\n');
        r->codigo_archivos++;
    }
    int x = cobertura(c, m, cob, narch);
    deco_free(codigo); deco_free(etiq); deco_free(tini); deco_free(cob);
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
/* el estado de los chips en un momento (para empezar una escena con el sonido como estaba) */
struct estado { int16_t ym[2][256]; uint8_t addr[2]; int16_t psg[8]; int psg_lat; };
static void aplica(struct estado *s, const struct ev *e)
{
    if (e->chip == 0) { int b = e->puerto >> 1; if (!(e->puerto & 1)) s->addr[b] = e->v; else s->ym[b][s->addr[b]] = e->v; return; }
    if (e->v & 0x80) { s->psg_lat = e->v >> 4 & 7; s->psg[s->psg_lat] = (int16_t)((s->psg[s->psg_lat] < 0 ? 0 : s->psg[s->psg_lat] & 0x3F0) | (e->v & 15)); }
    else if (s->psg_lat >= 0) { int r = s->psg_lat; if (r & 1 || r == 6) s->psg[r] = e->v & 15; else s->psg[r] = (int16_t)(((e->v & 0x3F) << 4) | (s->psg[r] < 0 ? 0 : s->psg[r] & 15)); }
}
static int hace_vgm_ev(const struct ev *ev, uint32_t nev, struct mfs *m, const char *ruta, uint32_t s0, uint32_t s1);
static int hace_vgm(struct cap *c, struct mfs *m, const char *ruta, uint32_t s0, uint32_t s1) { return hace_vgm_ev(c->ev, c->nev, m, ruta, s0, s1); }
static int hace_vgm_ev(const struct ev *ev, uint32_t nev, struct mfs *m, const char *ruta, uint32_t s0, uint32_t s1)   /* SOMA_887 */
{
    struct tx t; dzero(&t, sizeof t);
    for (int i = 0; i < 0x100; i++) tx_c(&t, 0);
    struct estado st; for (int b = 0; b < 2; b++) for (int r = 0; r < 256; r++) st.ym[b][r] = -1;
    st.addr[0] = st.addr[1] = 0; for (int i = 0; i < 8; i++) st.psg[i] = -1; st.psg_lat = -1;
    uint32_t e = 0;
    for (; e < nev && ev[e].t < s0; e++) aplica(&st, &ev[e]);
    for (int b = 0; b < 2; b++) for (int r = 0x21; r < 0xB8; r++) if (st.ym[b][r] >= 0 && r != 0x28 && r != 0x2A) { tx_c(&t, (char)(0x52 + b)); tx_c(&t, (char)r); tx_c(&t, (char)st.ym[b][r]); }
    for (int r = 0; r < 8; r++) if (st.psg[r] >= 0) {
        if (r & 1 || r == 6) { tx_c(&t, 0x50); tx_c(&t, (char)(0x80 | r << 4 | (st.psg[r] & 15))); }
        else { tx_c(&t, 0x50); tx_c(&t, (char)(0x80 | r << 4 | (st.psg[r] & 15))); tx_c(&t, 0x50); tx_c(&t, (char)(st.psg[r] >> 4 & 0x3F)); }
    }
    uint32_t ahora = s0; uint8_t addr[2] = { st.addr[0], st.addr[1] };
    for (; e < nev && ev[e].t < s1; e++) {
        const struct ev *v = &ev[e];
        if (v->t > ahora) { vgm_espera(&t, v->t - ahora); ahora = v->t; }
        if (v->chip == 1) { tx_c(&t, 0x50); tx_c(&t, (char)v->v); continue; }
        int b = v->puerto >> 1;
        if (!(v->puerto & 1)) { addr[b] = v->v; continue; }
        tx_c(&t, (char)(0x52 + b)); tx_c(&t, (char)addr[b]); tx_c(&t, (char)v->v);
    }
    if (s1 > ahora) vgm_espera(&t, s1 - ahora);
    tx_c(&t, (char)0x66);
    if (t.err || !t.d) { tx_libera(&t); return -1; }
    uint8_t *h = (uint8_t *)t.d;
    h[0] = 'V'; h[1] = 'g'; h[2] = 'm'; h[3] = ' ';
    le32(h + 0x04, t.n - 4); le32(h + 0x08, 0x161); le32(h + 0x0C, 3579545); le32(h + 0x18, s1 - s0);
    h[0x28] = 0x09; h[0x29] = 0; h[0x2A] = 16;                            /* el SN76489 de Sega */
    le32(h + 0x2C, 7670453); le32(h + 0x34, 0x100 - 0x34);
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

/* ================================================================ SOMA_887_DECO_MUSICA: la prueba de sonido
 * Antes solo salia la musica que sonaba en los 30 s que se juegan (musica/escena_*). Ahora se piden al controlador de sonido todas
 * sus canciones y efectos, uno a uno, como una prueba de sonido:
 *  1. el buzon: lo apunto esc_ram al jugar (una direccion donde el juego deja un numero y el controlador lo recoge poniendola a 0);
 *     puede haber varias candidatas: vale la primera en la que dejar su numero hace sonar algo distinto;
 *  2. se vuelve al cuadro justo antes de la primera peticion (el controlador ya esta listo y suele estar en silencio: S) con las
 *     partidas guardadas cada segundo y el mismo mando;
 *  3. para cada numero de 1 a 255: desde S, se deja en el buzon (sin dejar que el juego pida nada) y se oyen 3 s. Si el
 *     controlador lo recogio y suena distinto que sin pedir nada, es una cancion o un efecto; si suena igual que otro numero, es
 *     el mismo (un alias);
 *  4. cada una se graba entera (hasta 60 s, o hasta 3 s de silencio): VGM (con el estado de los chips en S delante) y WAV de muestra.
 * Todo es la misma emulacion de siempre y sale siempre igual para la misma ROM. */
static void drena(struct md *m) { int16_t t[2048]; while (son_saca(&m->son, t, 1024) > 0) { } }
static int pon_snap(struct cap *c, uint32_t f_obj)                     /* el nucleo, al principio del cuadro f_obj de los 30 s */
{
    struct md *m = c->m;
    uint32_t k = f_obj / SNAP_CADA; if (k >= SNAP_N) k = SNAP_N - 1;
    while (k > 0 && !c->snap[k]) k--;
    if (!c->snap[k] || md_estado_carga(m, c->snap[k], c->tam_est)) return -1;
    m->deco_traza = 0; m->deco_oye = 0; m->deco_esc = 0;
    for (uint32_t f = k * SNAP_CADA; f < f_obj; f++) { m->pad[0].botones = mando(f); md_cuadro(m); drena(m); }
    return 0;
}
static void pev_pon(struct cap *c, uint8_t chip, uint8_t puerto, uint8_t v) { if (c->npev < c->cap_pev) { struct ev *e = &c->pev[c->npev++]; e->t = 0; e->chip = chip; e->puerto = puerto; e->v = v; } }
/* el estado de los chips en S (de lo que sono en los 30 s hasta ese momento), como eventos en t = 0: el VGM empieza con los
 * instrumentos y ajustes que el controlador habia puesto antes */
static void siembra(struct cap *c, uint32_t t_s)
{
    struct estado st; for (int b = 0; b < 2; b++) for (int r = 0; r < 256; r++) st.ym[b][r] = -1;
    st.addr[0] = st.addr[1] = 0; for (int i = 0; i < 8; i++) st.psg[i] = -1; st.psg_lat = -1;
    for (uint32_t e = 0; e < c->nev && c->ev[e].t < t_s; e++) aplica(&st, &c->ev[e]);
    for (int b = 0; b < 2; b++) for (int r = 0x21; r < 0xB8; r++) if (st.ym[b][r] >= 0 && r != 0x28 && r != 0x2A) { pev_pon(c, 0, (uint8_t)(b * 2), (uint8_t)r); pev_pon(c, 0, (uint8_t)(b * 2 + 1), (uint8_t)st.ym[b][r]); }
    for (int r = 0; r < 8; r++) if (st.psg[r] >= 0) {
        pev_pon(c, 1, 0, (uint8_t)(0x80 | r << 4 | (st.psg[r] & 15)));
        if (!(r & 1) && r != 6) pev_pon(c, 1, 0, (uint8_t)(st.psg[r] >> 4 & 0x3F));
    }
}
struct oido { uint32_t hash, sonando, cuadros; int recogido; int16_t *muestra; uint32_t nmuestra; };
/* desde S: deja v en el buzon (0 = nada) y juega `cuadros` sin mando. Con o->muestra, guarda el WAV de muestra (mono, 22050 Hz) y
 * para tras CANCION_SIL cuadros de silencio */
static int oye_numero(struct cap *c, const uint8_t *S, uint32_t t_s, uint8_t v, uint32_t cuadros, struct oido *o)
{
    struct md *m = c->m;
    if (md_estado_carga(m, S, c->tam_est)) return -1;
    c->npev = 0; siembra(c, t_s);
    uint32_t base = c->npev;
    c->pev_t0 = m->mclk_68k; c->modo_buz = 2; c->buz_cons = 0;
    m->deco_traza = 0; m->deco_oye = oye_prueba; m->deco_esc = esc_ram; m->deco_ctx = c;
    if (v) { if (c->buz_dir < 0x10000u) m->ram[c->buz_dir] = v; else m->zram[c->buz_dir & 0x1FFF] = v; }
    uint32_t sil = 0, f = 0, ult_son = 0; int16_t t[2048];
    for (; f < cuadros; f++) {
        m->pad[0].botones = 0;
        md_cuadro(m);
        int pico = 0;
        for (;;) {
            int k = son_saca(&m->son, t, 1024); if (k <= 0) break;
            for (int i = 0; i < k; i++) {
                int a = t[2 * i], b = t[2 * i + 1], x = a < 0 ? -a : a, y = b < 0 ? -b : b;
                if (x > pico) pico = x;
                if (y > pico) pico = y;
                if (o->muestra && (i & 1) == 0 && o->nmuestra < WAV_MUESTRA * 22050u) o->muestra[o->nmuestra++] = (int16_t)((a + b) / 2);
            }
        }
        if (pico > 300) { sil = 0; ult_son = f + 1; } else sil++;
        if (o->muestra && f >= 120 && sil >= CANCION_SIL) { f++; break; }
    }
    m->deco_oye = 0; m->deco_esc = 0; c->modo_buz = 0;
    uint32_t h = 2166136261u;
    for (uint32_t e = base; e < c->npev; e++) { const struct ev *x = &c->pev[e]; uint32_t w = (uint32_t)x->chip << 24 | (uint32_t)x->puerto << 16 | (uint32_t)x->v << 8 | (x->t >> 7 & 0xFF);
                                                for (int k = 0; k < 4; k++) { h ^= (w >> (8 * k)) & 0xFF; h *= 16777619u; } }
    o->hash = h ^ (c->npev - base); o->sonando = ult_son; o->cuadros = f; o->recogido = c->buz_cons;
    return 0;
}
static void hex2(struct tx *t, uint32_t v) { const char *H = "0123456789ABCDEF"; tx_c(t, H[v >> 4 & 15]); tx_c(t, H[v & 15]); }
static int hace_wav_mono(struct mfs *m, const char *ruta, const int16_t *s, uint32_t n)
{
    uint32_t tam = 44 + n * 2; uint8_t *d = (uint8_t *)deco_alloc(tam); if (!d) return -1;
    const char *cab = "RIFF"; for (int i = 0; i < 4; i++) d[i] = (uint8_t)cab[i];
    le32(d + 4, tam - 8); d[8] = 'W'; d[9] = 'A'; d[10] = 'V'; d[11] = 'E'; d[12] = 'f'; d[13] = 'm'; d[14] = 't'; d[15] = ' ';
    le32(d + 16, 16); d[20] = 1; d[21] = 0; d[22] = 1; d[23] = 0; le32(d + 24, 22050); le32(d + 28, 22050 * 2); d[32] = 2; d[33] = 0; d[34] = 16; d[35] = 0;
    d[36] = 'd'; d[37] = 'a'; d[38] = 't'; d[39] = 'a'; le32(d + 40, n * 2);
    dmov(d + 44, s, n * 2);
    return mfs_pon(m, ruta, d, tam);
}
static uint32_t prueba_sonido_hace(struct cap *c, struct mfs *mf, const struct deco_es *es, struct tx *inf);
static uint32_t candidatos(const struct cap *c, const uint8_t *ocupa, uint32_t v, int r, uint32_t *cd, uint32_t cap, uint32_t llama);   /* SOMA_902 */
static uint32_t cand_pon(uint32_t *cd, uint32_t nc, uint32_t cap, uint32_t v);
/* la primera vez la hace (en c->pmfs); en cada intento copia sus archivos a la carpeta */
static uint32_t prueba_sonido(struct cap *c, struct mfs *m, const struct deco_es *es)
{
    if (!c->prueba_hecha) {
        c->prueba_hecha = 1;
        c->pmfs = (struct mfs *)deco_alloc((uint32_t)sizeof(struct mfs));
        if (!c->pmfs) return 0;
        dzero(c->pmfs, sizeof *c->pmfs);
        struct tx inf; dzero(&inf, sizeof inf);
        (void)prueba_sonido_hace(c, c->pmfs, es, &inf);
        if (inf.d && !inf.err) { c->pinf = (uint8_t *)deco_alloc(inf.n); if (c->pinf) { dmov(c->pinf, inf.d, inf.n); c->npinf = inf.n; } }
        tx_libera(&inf);
    }
    if (!c->pmfs) return 0;
    for (uint32_t i = 0; i < c->pmfs->n; i++) {
        uint8_t *d = (uint8_t *)deco_alloc(c->pmfs->a[i].n ? c->pmfs->a[i].n : 1);
        if (!d) return 0;
        dmov(d, c->pmfs->a[i].d, c->pmfs->a[i].n);
        if (mfs_pon(m, c->pmfs->a[i].ruta, d, c->pmfs->a[i].n)) return 0;
    }
    if (c->pinf && (c->buzon_hallado || c->rut_hallado)) { uint8_t *d = (uint8_t *)deco_alloc(c->npinf); if (d) { dmov(d, c->pinf, c->npinf); (void)mfs_pon(m, "musica/prueba_de_sonido.txt", d, c->npinf); } }
    return c->canciones + c->efectos + c->rut_canciones + c->rut_efectos;   /* SOMA_902 */
}
/* ---------------------------------------------------------------- SOMA_902_DECO_SONIDO_RUTINA */
/* Algunos controladores de sonido no piden la cancion por un numero sino por su direccion en la ROM (Echo, el de Dragon's Castle:
 * a0 con la direccion de la cancion, y el 68000 la deja en la RAM del Z80). Al jugar se apunta que rutinas escriben en la RAM del
 * Z80 (son_rut) y, por SOMA_898, con que registros se las llamo. Aqui, desde S: se llama a una de ellas con el registro apuntando a
 * x (con los demas registros como cuando el juego la llamo: el mismo comando), se deja la 68000 como estaba en S y se juega sin
 * que el juego pida nada mas al Z80; lo que suena es esa cancion o ese efecto. */
static int oye_rutina(struct cap *c, const uint8_t *S, uint32_t t_s, const struct ded_rec *q, uint32_t x, uint32_t cuadros, struct oido *o)
{
    struct md *m = c->m;
    if (md_estado_carga(m, S, c->tam_est)) return -1;
    c->npev = 0; siembra(c, t_s);
    uint32_t base = c->npev;
    c->pev_t0 = m->mclk_68k;
    m->deco_traza = 0; m->deco_oye = oye_prueba; m->deco_esc = 0; m->deco_lee = 0; m->deco_ctx = c;
    if (q) {
        struct m68k cpu0 = m->cpu; struct m68k *k = &m->cpu;
        uint32_t sp = ((m->cpu.a[7] & 0xFFFFFFu) - 512u) & ~1u;      /* por debajo de la pila del juego: no la pisa */
        if (sp < 0xE00000u) { m->deco_oye = 0; return -1; }
        uint8_t guarda[4]; for (int b = 0; b < 4; b++) guarda[b] = m->ram[(sp + (uint32_t)b) & 0xFFFF];
        for (int j = 0; j < 8; j++) { k->d[j] = q->d[j]; k->a[j] = q->a[j]; }
        k->a[q->r] = x; m68k_pon_sr(k, 0x2700); k->a[7] = sp; k->ipl = 0; k->parado = 0; k->pc = q->e;
        for (int b = 0; b < 4; b++) m->ram[(sp + (uint32_t)b) & 0xFFFF] = (uint8_t)(DED_SENT >> (24 - 8 * b));
        for (uint32_t i = 0; i < 2000000u && (k->pc & 0xFFFFFFu) != DED_SENT && !k->doble_fallo && !k->parado; i++) m68k_paso(k);
        int vuelve = (k->pc & 0xFFFFFFu) == DED_SENT;
        for (int b = 0; b < 4; b++) m->ram[(sp + (uint32_t)b) & 0xFFFF] = guarda[b];
        m->cpu = cpu0;                                                  /* la 68000 sigue donde estaba */
        if (!vuelve) { m->deco_oye = 0; return -1; }
    }
    c->modo_buz = 3; m->deco_esc = esc_ram;
    uint32_t sil = 0, f = 0, ult_son = 0; int16_t t[2048];
    for (; f < cuadros; f++) {
        m->pad[0].botones = 0;
        md_cuadro(m);
        int pico = 0;
        for (;;) {
            int k2 = son_saca(&m->son, t, 1024); if (k2 <= 0) break;
            for (int i = 0; i < k2; i++) {
                int a = t[2 * i], b = t[2 * i + 1], xx = a < 0 ? -a : a, y = b < 0 ? -b : b;
                if (xx > pico) pico = xx;
                if (y > pico) pico = y;
                if (o->muestra && (i & 1) == 0 && o->nmuestra < WAV_MUESTRA * 22050u) o->muestra[o->nmuestra++] = (int16_t)((a + b) / 2);
            }
        }
        if (pico > 300) { sil = 0; ult_son = f + 1; } else sil++;
        if (o->muestra && f >= 120 && sil >= CANCION_SIL) { f++; break; }
    }
    m->deco_oye = 0; m->deco_esc = 0; c->modo_buz = 0;
    uint32_t h = 2166136261u;
    for (uint32_t e = base; e < c->npev; e++) { const struct ev *xe = &c->pev[e]; uint32_t w = (uint32_t)xe->chip << 24 | (uint32_t)xe->puerto << 16 | (uint32_t)xe->v << 8 | (xe->t >> 7 & 0xFF);
                                                for (int k = 0; k < 4; k++) { h ^= (w >> (8 * k)) & 0xFF; h *= 16777619u; } }
    o->hash = h ^ (c->npev - base); o->sonando = ult_son; o->cuadros = f; o->recogido = 1;
    return 0;
}
static uint32_t prueba_por_rutina(struct cap *c, struct mfs *mf, const struct deco_es *es, struct tx *inf, uint8_t *S)
{
    c->rut_canciones = c->rut_efectos = 0; c->rut_hallado = 0;
    if (!c->ded_rec || !c->ded_nrec || !c->nson_rut) return 0;
    /* S: el final de los 30 s (lo que sonaba entonces es la referencia) */
    if (pon_snap(c, CUADROS - 1) || !md_estado_guarda(c->m, S, c->tam_est)) return 0;
    uint32_t t_s = (uint32_t)((uint64_t)c->m->mclk_68k * 44100u / MCLK);
    struct oido o0; dzero(&o0, sizeof o0);
    if (oye_rutina(c, S, t_s, 0, 0, PRUEBA_CUADROS, &o0)) return 0;
    uint8_t *nada = (uint8_t *)deco_alloc(c->n / 8 + 1); uint32_t *cd = (uint32_t *)deco_alloc(512 * 4);
    if (!nada || !cd) { if (nada) deco_free(nada); if (cd) deco_free(cd); return 0; }
    dzero(nada, c->n / 8 + 1);
    /* las recetas: rutina (de las que escriben en el Z80, de la mas usada a la menos) y registro; vale si con lo visto suena algo */
    uint32_t orden[32]; for (uint32_t i = 0; i < c->nson_rut; i++) orden[i] = i;
    for (uint32_t i = 1; i < c->nson_rut; i++) for (uint32_t j = i; j > 0 && c->son_cnt[orden[j]] > c->son_cnt[orden[j - 1]]; j--) { uint32_t x = orden[j]; orden[j] = orden[j - 1]; orden[j - 1] = x; }
    static uint32_t hashes[256]; uint32_t nd = 0, pruebas = 0;
    static struct { uint32_t rec, x; } hallo[256];
    for (uint32_t oi = 0; oi < c->nson_rut && nd < 256 && pruebas < 600; oi++) {
        uint32_t e = c->son_rut[orden[oi]];
        for (int r = 0; r < 7 && nd < 256; r++) {
            uint32_t semillas = 0; int vale = 0;
            for (uint32_t i = 0; i < c->ded_nrec && pruebas < 600 && nd < 256; i++) {
                const struct ded_rec *q = &c->ded_rec[i];
                if (q->e != e || q->r != r) continue;
                semillas++;
                if (!vale) {                                            /* la vista: si suena algo, la receta vale */
                    struct oido o; dzero(&o, sizeof o); pruebas++;
                    if (oye_rutina(c, S, t_s, q, q->v, PRUEBA_CUADROS, &o) || o.hash == o0.hash || !o.sonando) { if (semillas >= 3) break; continue; }
                    vale = 1;
                }
                uint32_t nc = candidatos(c, nada, q->v, r, cd, 512, e);  /* la vista y sus hermanas (tablas, y lea del codigo que llaman a la rutina) */
                for (uint32_t k = 0; k < nc && pruebas < 600 && nd < 256; k++) {
                    if (es->cancela && es->cancela(es->ctx)) break;
                    int ya = 0; for (uint32_t z = 0; z < nd; z++) if (hallo[z].x == cd[k]) ya = 1;
                    if (ya) continue;
                    struct oido o; dzero(&o, sizeof o); pruebas++;
                    if (oye_rutina(c, S, t_s, q, cd[k], PRUEBA_CUADROS, &o) || o.hash == o0.hash || !o.sonando) continue;
                    int visto = 0; for (uint32_t z = 0; z < nd; z++) if (hashes[z] == o.hash) visto = 1;
                    if (visto) continue;
                    hashes[nd] = o.hash; hallo[nd].rec = i; hallo[nd].x = cd[k]; nd++;
                }
            }
        }
    }
    deco_free(nada); deco_free(cd);
    if (!nd) return 0;
    c->rut_hallado = 1;
    tx_pon(inf, "Este juego pide la m\303\272sica con la direcci\303\263n de cada canci\303\263n (SOMA_902): se llama a su rutina con cada direcci\303\263n\n"
                "que dicen sus tablas y se graba lo que suena.\n");
    tx_pon(inf, "direccion  rutina   archivo                       dura    que es\n");
    int16_t *mu = (int16_t *)deco_alloc(WAV_MUESTRA * 22050u * 2u);
    uint32_t gastado = 0;
    for (uint32_t k = 0; k < nd && mu; k++) {
        if (es->cancela && es->cancela(es->ctx)) break;
        if (es->fase) es->fase(es->ctx, DECO_F_SONIDO, (int)(50 + k * 50 / nd));
        struct oido o; dzero(&o, sizeof o); o.muestra = mu;
        const struct ded_rec *q = &c->ded_rec[hallo[k].rec];
        if (oye_rutina(c, S, t_s, q, hallo[k].x, CANCION_MAX, &o)) continue;
        uint32_t fin = o.sonando ? o.sonando : o.cuadros, s1 = fin * 735u + 735u;
        char r1[48], r2[48]; struct tx t; dzero(&t, sizeof t);
        tx_pon(&t, "musica/sonido_"); tx_hex(&t, hallo[k].x, 6); dcp(r1, t.d ? t.d : "", sizeof r1); tx_libera(&t);
        dcp(r2, r1, sizeof r2); { uint32_t qq = dl(r1); dcp(r1 + qq, ".vgm", sizeof r1 - qq); dcp(r2 + qq, ".wav", sizeof r2 - qq); }
        uint32_t nmu = o.nmuestra; if (nmu > fin * 368u + 368u) nmu = fin * 368u + 368u;
        if (gastado + c->npev * 3u + nmu * 2u > MUSICA_PRESUP) { tx_pon(inf, "(no caben mas: el resto no se graba)\n"); break; }
        if (hace_vgm_ev(c->pev, c->npev, mf, r1, 1, s1) || hace_wav_mono(mf, r2, mu, nmu)) break;
        gastado += c->npev * 3u + nmu * 2u;
        int corta = fin < 6u * 60u;
        if (corta) c->rut_efectos++; else c->rut_canciones++;
        tx_c(inf, '$'); tx_hex(inf, hallo[k].x, 6); tx_pon(inf, "    $"); tx_hex(inf, q->e, 6); tx_pon(inf, "  "); tx_pon(inf, r1 + 7); tx_pon(inf, "  ");
        tx_num(inf, fin / 60); tx_c(inf, ','); tx_num(inf, fin % 60 * 10 / 60); tx_pon(inf, " s   ");
        tx_pon(inf, corta ? "efecto (corto)" : fin + 1 >= CANCION_MAX ? "cancion (60 s o mas: se corta ahi)" : "cancion"); tx_c(inf, '\n');
    }
    if (mu) deco_free(mu);
    tx_pon(inf, "\n"); tx_num(inf, c->rut_canciones); tx_pon(inf, " canciones y "); tx_num(inf, c->rut_efectos); tx_pon(inf, " efectos.\n");
    tx_pon(inf, "Cada .vgm empieza con los chips como estaban (instrumentos y ajustes) y se oye con cualquier reproductor de VGM;\n"
                "cada .wav es una muestra de 15 s (mono, 22050 Hz).\n");
    return c->rut_canciones + c->rut_efectos;
}
static uint32_t prueba_sonido_hace(struct cap *c, struct mfs *mf, const struct deco_es *es, struct tx *inf)
{
    if (!c->buz || !c->copia || !c->tam_est) return 0;
    /* las candidatas: alguna peticion recogida, pocas escrituras (no una variable que cambia sin parar) y casi todas recogidas */
    uint32_t cand[8], nc = 0;
    for (uint32_t pasada = 0; pasada < 2 && nc < 8; pasada++)
        for (uint32_t d = 0; d < BUZ_N && nc < 8; d++) {
            const struct buz *b = &c->buz[d];
            if (!b->ncons || !b->f_req0 || b->nnz > 200 || (uint32_t)b->ncons * 4u < (uint32_t)b->nnz * 3u) continue;
            if ((pasada == 0) != (b->ncons >= 2)) continue;                /* primero las que recogieron varias peticiones */
            cand[nc++] = d;
        }
    for (uint32_t i = 1; i < nc; i++) for (uint32_t j = i; j > 0 && c->buz[cand[j]].f_req0 < c->buz[cand[j - 1]].f_req0; j--) { uint32_t x = cand[j]; cand[j] = cand[j - 1]; cand[j - 1] = x; }
    for (uint32_t i = 0; i < nc; i++) c->bloq[i] = cand[i];
    c->nbloq = nc;
    uint8_t *S = (uint8_t *)deco_alloc(c->tam_est);
    c->cap_pev = 1u << 21; c->pev = (struct ev *)deco_alloc(c->cap_pev * (uint32_t)sizeof(struct ev));
    if (!S || !c->pev) { if (S) deco_free(S); return 0; }
    struct oido o0, o; int hallado = 0; uint32_t t_s = 0;
    for (uint32_t i = 0; i < nc && !hallado; i++) {
        const struct buz *b = &c->buz[cand[i]];
        if (pon_snap(c, b->f_req0 - 1) || !md_estado_guarda(c->m, S, c->tam_est)) continue;
        t_s = (uint32_t)((uint64_t)c->m->mclk_68k * 44100u / MCLK);
        c->buz_dir = cand[i];
        dzero(&o0, sizeof o0); dzero(&o, sizeof o);
        if (oye_numero(c, S, t_s, 0, PRUEBA_CUADROS, &o0) || oye_numero(c, S, t_s, b->v_ult, PRUEBA_CUADROS, &o)) continue;
        if (o.recogido && o.hash != o0.hash && o.sonando) hallado = 1;
    }
    tx_pon(inf, "La prueba de sonido (SOMA_887): cada numero que acepta el controlador de sonido del juego, grabado aparte.\n");
    if (!hallado) {
        uint32_t x = prueba_por_rutina(c, mf, es, inf, S);              /* SOMA_902_DECO_SONIDO_RUTINA */
        if (!x) tx_pon(inf, "No se encontro el buzon del sonido (la direccion donde el juego pide las canciones): solo esta la musica de los 30 s (escena_*).\n");
        deco_free(S); return x;
    }
    c->buzon = c->buz_dir; c->buzon_z80 = c->buz_dir >= 0x10000u; c->buzon_hallado = 1;
    tx_pon(inf, "buzon: "); tx_pon(inf, c->buzon_z80 ? "RAM del Z80, $A0" : "RAM del 68000, $FF");
    { uint32_t d = c->buz_dir & 0xFFFF; hex2(inf, d >> 8); hex2(inf, d & 255); }
    tx_pon(inf, "\nnumero  archivo                      dura    que es\n");
    /* los numeros que hacen algo, y cuales son el mismo */
    uint32_t hashes[256], vals[256], nd = 0;
    for (uint32_t v = 1; v < 256; v++) {
        if (es->cancela && es->cancela(es->ctx)) break;
        if (es->fase && v % 8 == 0) es->fase(es->ctx, DECO_F_SONIDO, (int)(v * 50 / 255));
        dzero(&o, sizeof o);
        if (oye_numero(c, S, t_s, (uint8_t)v, PRUEBA_CUADROS, &o) || !o.recogido || o.hash == o0.hash || !o.sonando) continue;
        int visto = 0; for (uint32_t k = 0; k < nd; k++) if (hashes[k] == o.hash) visto = 1;
        if (visto) { c->alias++; continue; }
        hashes[nd] = o.hash; vals[nd++] = v;
    }
    /* cada una, entera */
    int16_t *mu = (int16_t *)deco_alloc(WAV_MUESTRA * 22050u * 2u);
    uint32_t gastado = 0;
    for (uint32_t k = 0; k < nd && mu; k++) {
        if (es->cancela && es->cancela(es->ctx)) break;
        if (es->fase) es->fase(es->ctx, DECO_F_SONIDO, (int)(50 + k * 50 / nd));
        dzero(&o, sizeof o); o.muestra = mu;
        if (oye_numero(c, S, t_s, (uint8_t)vals[k], CANCION_MAX, &o)) break;
        uint32_t fin = o.sonando ? o.sonando : o.cuadros;
        uint32_t s1 = fin * 735u + 735u;
        char r1[48], r2[48]; struct tx t; dzero(&t, sizeof t);
        tx_pon(&t, "musica/prueba_"); hex2(&t, vals[k]); dcp(r1, t.d ? t.d : "", sizeof r1); tx_libera(&t);
        dcp(r2, r1, sizeof r2); { uint32_t q = dl(r1); dcp(r1 + q, ".vgm", sizeof r1 - q); dcp(r2 + q, ".wav", sizeof r2 - q); }
        uint32_t nmu = o.nmuestra; if (nmu > fin * 368u + 368u) nmu = fin * 368u + 368u;
        if (gastado + c->npev * 3u + nmu * 2u > MUSICA_PRESUP) { tx_pon(inf, "(no caben mas: el resto no se graba)\n"); break; }
        if (hace_vgm_ev(c->pev, c->npev, mf, r1, 1, s1) || hace_wav_mono(mf, r2, mu, nmu)) break;
        gastado += c->npev * 3u + nmu * 2u;
        int corta = fin < 6u * 60u;
        if (corta) c->efectos++; else c->canciones++;
        tx_pon(inf, "$"); hex2(inf, vals[k]); tx_pon(inf, "     "); tx_pon(inf, r1 + 7); tx_pon(inf, "    "); tx_num(inf, fin / 60); tx_c(inf, ','); tx_num(inf, fin % 60 * 10 / 60); tx_pon(inf, " s   ");
        tx_pon(inf, corta ? "efecto (corto)" : fin + 1 >= CANCION_MAX ? "cancion (60 s o mas: se corta ahi)" : "cancion"); tx_c(inf, '\n');
    }
    tx_pon(inf, "\n"); tx_num(inf, c->canciones); tx_pon(inf, " canciones y "); tx_num(inf, c->efectos); tx_pon(inf, " efectos; ");
    tx_num(inf, c->alias); tx_pon(inf, " numeros mas suenan igual que otro (el mismo)\n");
    tx_pon(inf, "Cada .vgm empieza con los chips como estaban (instrumentos y ajustes) y se oye con cualquier reproductor de VGM;\n"
                "cada .wav es una muestra de 15 s (mono, 22050 Hz).\n");
    if (mu) deco_free(mu);
    deco_free(S);
    return c->canciones + c->efectos;
}

/* ---------------------------------------------------------------- los textos */
static const char *const LEEME =
    "El Deconstructor de SOMA (Mega Drive)\n"
    "=====================================\n\n"
    "Esta carpeta es un juego desmontado. Con ella se vuelve a montar la ROM: en la ficha del juego, \302\253Reconstruir\302\273\n"
    "(o en la Terminal: megadrive reconstruye <juego>). Sin tocar nada, la ROM sale id\303\251ntica a la original.\n\n"
    "juego.txt      los datos del juego (la cabecera de Sega, tama\303\261o, sumas) y su ficha de la Juegoteca\n"
    "mapa.txt       qu\303\251 hay en cada trozo de la ROM y en qu\303\251 archivo. No lo cambies.\n"
    "codigo/        el programa en ensamblador del Motorola 68000, un archivo por cada 64 KB de la ROM. Lo que se\n"
    "               ejecut\303\263 al jugar va como instrucciones; lo dem\303\241s, como datos (dc.b). Se puede editar.\n"
    "               Los tama\303\261os van siempre: move.w, bra.s/bra.w, ($FF0000).l... para que salgan los mismos bytes.\n"
    "               Directivas: rom, org, dc.b/dc.w/dc.l, ds, incpng (tiles de un PNG), incpal (una paleta), incbin.\n"
    "tiles/         los gr\303\241ficos que est\303\241n en la ROM (tiles de 8x8 y 16 colores), 16 por fila, en 16 grises: cada\n"
    "               gris es un color del tile (blanco el 0, negro el 15). Ed\303\255talos sin cambiar el tama\303\261o del PNG.\n"
    "               nem_XXXXXX.png y kos_XXXXXX.png: los que la ROM guarda comprimidos (Nemesis o Kosinski, XXXXXX es\n"
    "               d\303\263nde), ya descomprimidos. Tambi\303\251n se editan: \302\253Reconstruir\302\273 los vuelve a comprimir si cambian\n"
    "               (y tienen que caber donde estaban); comprimidos.bin guarda los bytes de verdad. No lo cambies.\n"
    "               no_en_rom.png: los que se vieron pero no est\303\241n en la ROM ni tal cual ni en un comprimido conocido.\n"
    "sprites/       los sprites como se vieron, con sus colores. Si cambias p\303\255xeles (con los colores de su paleta),\n"
    "               \302\253Reconstruir\302\273 los lleva a su tile de la ROM. vistas.txt dice de d\303\263nde sale cada trozo.\n"
    "personajes/    una hoja por personaje (o cosa que se mueve) con todos sus cuadros que se vieron, juntos. Se edita\n"
    "               como los sprites; personajes.txt dice qu\303\251 sprites son.\n"
    "fondos/        el plano A de la pantalla, entero, con sus colores. Igual que los sprites.\n"
    "paletas/       paletas.png (las que se vieron) y pal_XXXXXX.txt: las de la ROM, editables (16 colores $0BGR).\n"
    "musica/        escena_*: lo que son\303\263 en los 30 s jugados, en VGM (YM2612 y SN76489, como la consola) y en WAV.\n"
    "               prueba_XX: TODAS las canciones y efectos del juego (XX, el n\303\272mero con que se piden al controlador de\n"
    "               sonido), en VGM y una muestra en WAV; prueba_de_sonido.txt dice cu\303\241l es cada uno.\n"
    "cobertura.txt  cu\303\241nto de la ROM es c\303\263digo, tablas de saltos, gr\303\241ficos o datos, y cu\303\241nto se ejecut\303\263 al jugar.\n"
    "               tiles/parece_*.png: gr\303\241ficos que no se vieron al jugar pero lo parecen (si no lo eran, dan igual).\n"
    "reconstruida.md  la ROM vuelta a montar (tras \302\253Reconstruir\302\273).\n"
    "mod.ips        si cambiaste algo: el mod como parche IPS (el formato de siempre). Se comparte sin la ROM: quien tenga\n"
    "               el juego lo aplica con cualquier programa de parches. original.bin es la ROM de partida: no la cambies.\n\n"
    "La m\303\272sica se cambia en el c\303\263digo (los datos del motor de sonido del juego); el VGM y el WAV son para escucharla.\n";
static void texto_cab(struct tx *t, const char *et, const uint8_t *p, uint32_t n)
{
    tx_pon(t, et); uint32_t k = n; while (k && (p[k - 1] == ' ' || p[k - 1] == 0)) k--;
    for (uint32_t i = 0; i < k; i++) tx_c(t, p[i] >= 32 && p[i] < 127 ? (char)p[i] : '?');
    tx_c(t, '\n');
}
static uint16_t suma_md(const uint8_t *rom, uint32_t n) { uint16_t s = 0; for (uint32_t i = 0x200; i + 1 < n; i += 2) s = (uint16_t)(s + (rom[i] << 8 | rom[i + 1])); return s; }
void deco_md_sumas(uint8_t *rom, uint32_t n) { if (n < 0x200) return; uint16_t s = suma_md(rom, n); rom[0x18E] = (uint8_t)(s >> 8); rom[0x18F] = (uint8_t)s; }
static void cab_md(struct tx *t, const uint8_t *rom, uint32_t n)
{
    texto_cab(t, "sistema: ", rom + 0x100, 16); texto_cab(t, "copyright: ", rom + 0x110, 16);
    texto_cab(t, "nombre (Jap\303\263n): ", rom + 0x120, 48); texto_cab(t, "nombre (fuera): ", rom + 0x150, 48);
    texto_cab(t, "serie: ", rom + 0x180, 14); texto_cab(t, "mandos: ", rom + 0x190, 16); texto_cab(t, "regiones: ", rom + 0x1F0, 3);
    uint32_t a = (uint32_t)rom[0x1A4] << 24 | (uint32_t)rom[0x1A5] << 16 | (uint32_t)rom[0x1A6] << 8 | rom[0x1A7];
    tx_pon(t, "fin de la rom (cabecera): $"); tx_hex(t, a, 8); tx_c(t, '\n');
    uint16_t s = suma_md(rom, n), h = (uint16_t)(rom[0x18E] << 8 | rom[0x18F]);
    tx_pon(t, "suma: $"); tx_hex(t, h, 4); tx_pon(t, s == h ? " (bien)" : " (no cuadra)"); tx_c(t, '\n');
    uint32_t pc = (uint32_t)rom[4] << 24 | (uint32_t)rom[5] << 16 | (uint32_t)rom[6] << 8 | rom[7];
    tx_pon(t, "arranque: $"); tx_hex(t, pc, 6); tx_c(t, '\n');
}

/* ---------------------------------------------------------------- todo */
static void escala(uint32_t *d, uint32_t dw, uint32_t dx, uint32_t dy, uint32_t w, uint32_t h, const uint32_t *s, uint32_t sw, uint32_t sh)
{
    for (uint32_t y = 0; y < h; y++) for (uint32_t x = 0; x < w; x++) { uint32_t v = s[(y * sh / h) * sw + x * sw / w]; if (v != TRANSP) d[(dy + y) * dw + dx + x] = v; }
}
static void libera_cap(struct cap *c)
{    if (c->copia) { deco_free(c->copia); c->copia = 0; }                 /* SOMA_887_DECO_MUSICA */
    if (c->m) md_origen_pon(c->m, 0, 0, 0, 0);                           /* SOMA_896_DECO_ORIGEN */
    if (c->ti_ram) deco_free(c->ti_ram);
    if (c->ti_vram) deco_free(c->ti_vram);
    if (c->ti_cram) deco_free(c->ti_cram);
    if (c->ti_reg) deco_free(c->ti_reg);
    if (c->apar) { deco_free(c->apar); c->apar = 0; }                      /* SOMA_900_DECO_PERSONAJES */
    if (c->ded_pila) deco_free(c->ded_pila);                             /* SOMA_898_DECO_TABLAS */
    if (c->ded_lect) deco_free(c->ded_lect);
    if (c->ded_rec) deco_free(c->ded_rec);
    if (c->ded_rh) deco_free(c->ded_rh);
    c->ded_pila = 0; c->ded_lect = 0; c->ded_rec = 0; c->ded_rh = 0;
    if (c->sb) deco_free(c->sb);
    if (c->sb_est) deco_free(c->sb_est);
    if (c->sb_esc) deco_free(c->sb_esc);
    if (c->sb_pag) deco_free(c->sb_pag);
    if (c->sb_ult) deco_free(c->sb_ult);
    if (c->sb_out) deco_free(c->sb_out);
    c->sb = 0; c->sb_est = 0; c->sb_esc = 0; c->sb_pag = 0; c->sb_ult = 0; c->sb_out = 0;
    c->ti_ram = c->ti_vram = c->ti_cram = c->ti_reg = 0;
    if (c->buz) { deco_free(c->buz); c->buz = 0; }
    for (uint32_t i = 0; i < SNAP_N; i++) if (c->snap[i]) { deco_free(c->snap[i]); c->snap[i] = 0; }
    if (c->pev) { deco_free(c->pev); c->pev = 0; }
    if (c->pmfs) { mfs_libera(c->pmfs); deco_free(c->pmfs); c->pmfs = 0; }
    if (c->pinf) { deco_free(c->pinf); c->pinf = 0; }

    if (c->m) deco_free(c->m);
    if (c->ini) deco_free(c->ini);
    if (c->tv) deco_free(c->tv);
    if (c->tvh) deco_free(c->tvh);
    if (c->fon_ult) deco_free(c->fon_ult);
    if (c->ev) deco_free(c->ev);
    if (c->wav) deco_free(c->wav);
    if (c->tab) deco_free(c->tab);
    if (c->tabmap) deco_free(c->tabmap);
    for (uint32_t i = 0; i < c->nspr; i++) { deco_free(c->spr[i].px); deco_free(c->spr[i].c); }
    for (uint32_t i = 0; i < c->nfon; i++) { deco_free(c->fon[i].px); deco_free(c->fon[i].c); }
}
static void dos(struct tx *t, uint32_t v) { if (v < 100) tx_c(t, '0'); if (v < 10) tx_c(t, '0'); tx_num(t, v); }
void deco_md_suelta(void *cap) { struct cap *c = (struct cap *)cap; if (c) { libera_cap(c); deco_free(c); } }
static const uint32_t *grises16(void) { static uint32_t g[16]; for (int i = 0; i < 16; i++) { uint32_t v = (uint32_t)(255 - i * 255 / 15); g[i] = 0xFF000000u | v << 16 | v << 8 | v; } return g; }
/* SOMA_776_DECO_MD_COMPLETO: los graficos que no se vieron al jugar, como en la Game Boy (775), con tiles de 4 bits por pixel
 * (32 bytes: 8 filas de 8 pixeles, dos por byte). En un dibujo de verdad casi ningun pixel esta solo (tiene al lado, arriba o
 * abajo otro de su color), hay pocos colores y las filas se repiten; en el codigo y los datos no. Se descartan ademas las tablas
 * de palabras (columnas 0 y 4 fijas, numeros seguidos, bytes con signo pequenos). Una zona: 8 o mas seguidos, 3 de cada 4 que
 * lo parecen, tan parecidos en vertical como en horizontal, y con filas repetidas (lo comprimido no repite nada). */
static int teja_parece4(const uint8_t *b)
{
    int ceros = 0, unos = 0; for (int k = 0; k < 32; k++) { if (!b[k]) ceros++; else if (b[k] == 0xFF) unos++; }
    if (ceros >= 24 || unos >= 24) return -1;                       /* casi vacio (o relleno): ni si ni no */
    uint8_t p[8][8]; uint32_t usados = 0; int cero = 0, pe = 0, pos = 0, neg = 0, txt = 0, fuera = 0;
    for (int y = 0; y < 8; y++) for (int x = 0; x < 4; x++) { uint8_t v = b[y * 4 + x]; p[y][x * 2] = v >> 4; p[y][x * 2 + 1] = v & 15; }
    for (int k = 0; k < 32; k++) {
        if (b[k] >= 0x20 && b[k] < 0x7F) { txt++; if ((b[k] & 15) < 2 || (b[k] & 15) > 7) fuera++; }
        if (b[k] <= 4 || b[k] >= 0xFC) pe++;
        if (b[k] >= 1 && b[k] <= 4) pos = 1;
        if (b[k] >= 0xFC) neg = 1;
    }
    if (pe >= 28 && pos && neg) return 0;
    if (txt >= 28 && fuera >= 8) return 0;                          /* un texto (un dibujo con los colores 2 a 7 tambien es ASCII) */                            /* bytes con signo pequenos: velocidades, choques... */
    int inc = 0; for (int k = 0; k + 3 < 32; k += 2) if ((uint16_t)(be16(b + k + 2)) == (uint16_t)(be16(b + k) + 1)) inc++;
    if (inc >= 3) return 0;                                         /* numeros seguidos: un mapa de tiles */
    int col = p[0][0], fija = 1; uint32_t otras = 0;
    for (int y = 0; y < 8; y++) { if (p[y][0] != col || p[y][4] != col) fija = 0; for (int x = 0; x < 8; x++) if (x != 0 && x != 4) otras |= 1u << p[y][x]; }
    int no = 0; for (int k = 0; k < 16; k++) if (otras >> k & 1) no++;
    if (fija && no >= 3) return 0;                                  /* columnas 0 y 4 fijas: palabras ($0XXX) */
    int iso = 0, isonz = 0, iso2 = 0, rid = 0;
    for (int y = 0; y < 8; y++) for (int x = 0; x < 8; x++) {
        uint8_t v = p[y][x]; usados |= 1u << v; if (!v) cero++;
        int vert = (y > 0 && p[y - 1][x] == v) || (y < 7 && p[y + 1][x] == v);
        int lado = (x > 0 && p[y][x - 1] == v) || (x < 7 && p[y][x + 1] == v);
        int fuera = (!(x & 1) && x > 0 && p[y][x - 1] == v) || ((x & 1) && x < 7 && p[y][x + 1] == v);   /* al lado, en otro byte */
        if (!vert && !lado) { iso++; if (v) isonz++; }
        if (v && !vert && !fuera) iso2++;
    }
    for (int y = 1; y < 8; y++) { int ig = 1; for (int x = 0; x < 8; x++) if (p[y][x] != p[y - 1][x]) ig = 0; rid += ig; }
    int u = 0; for (int k = 0; k < 16; k++) if (usados >> k & 1) u++;
    int nz = 64 - cero;
    return iso <= 12 && u <= 12 && rid < 7 && isonz * 4 <= nz && iso2 * 2 <= nz;
}
static void parecidos(const uint8_t *b, uint32_t *he, uint32_t *ve)
{
    for (int y = 0; y < 8; y++) for (int x = 0; x < 8; x++) {
        uint8_t v = (uint8_t)(x & 1 ? b[y * 4 + x / 2] & 15 : b[y * 4 + x / 2] >> 4);
        if (x < 7) { uint8_t w = (uint8_t)(x & 1 ? b[y * 4 + x / 2 + 1] >> 4 : b[y * 4 + x / 2] & 15); if (v == w) (*he)++; }
        if (y > 0) { uint8_t w = (uint8_t)(x & 1 ? b[(y - 1) * 4 + x / 2] & 15 : b[(y - 1) * 4 + x / 2] >> 4); if (v == w) (*ve)++; }
    }
}
static void ordena32(uint32_t *a, uint32_t n)
{
    for (uint32_t h = n / 2; h > 0; h /= 2) for (uint32_t i = h; i < n; i++) { uint32_t t = a[i], j = i; while (j >= h && a[j - h] > t) { a[j] = a[j - h]; j -= h; } a[j] = t; }
}
/* SOMA_896_DECO_ORIGEN: los tiles que el rastreo vio llegar tal cual desde la ROM (por la DMA, por el puerto de datos o copiados a la
 * RAM y de ahi a la VRAM) y que la busqueda por contenido no encontro (sueltos, o repetidos en otro sitio): su region, aunque sea de
 * un solo tile. Los de seguido (huecos de hasta 8 tiles) van juntos. */
static uint32_t origen_regiones(struct cap *c, const uint8_t *ocupa, struct region *rg, uint32_t nr, uint32_t maxr)
{
    struct match *m = (struct match *)deco_alloc(MATCH_MAX * (uint32_t)sizeof *m);
    if (!m) return nr;
    uint32_t nm = 0;
    for (uint32_t i = 0; i < c->ntv && nm < MATCH_MAX; i++) {
        struct tv *t = &c->tv[i];
        if (t->o_tipo != OR_TAL || t->off >= 0 || t->o_dir < 0 || (uint32_t)t->o_dir + 32 > c->n || (t->o_dir & 1)) continue;
        int ig = 1; for (int k = 0; k < 32; k++) if (c->rom[(uint32_t)t->o_dir + (uint32_t)k] != t->b[k]) { ig = 0; break; }
        if (!ig) continue;
        m[nm].off = (uint32_t)t->o_dir; m[nm].tv = i; nm++;
    }
    ordena(m, nm);
    uint32_t nr0 = nr;
    for (uint32_t i = 0; i < nm && nr < maxr; ) {
        uint32_t ini = m[i].off, fin = ini + 32, j = i + 1;
        while (j < nm && m[j].off < fin + 8 * 32) { if ((m[j].off - ini) % 32 == 0 && m[j].off >= fin) fin = m[j].off + 32; j++; }
        int vale = !ejecutado(c, ocupa, ini, fin - ini) && !solapa(rg, nr, ini, fin - ini);
        if (vale) {
            struct region *r = &rg[nr++]; r->off = ini; r->len = fin - ini; r->tipo = RG_GRAF; r->ntejas = (fin - ini) / 32; r->desde = 0;
            nombre_off(r->archivo, sizeof r->archivo, "tiles/rom_", ini, ".png");
            for (uint32_t k = i; k < j; k++) if (m[k].off >= ini && m[k].off < fin && (m[k].off - ini) % 32 == 0 && c->tv[m[k].tv].off < 0) { c->tv[m[k].tv].off = (int32_t)m[k].off; c->or_tal_nuevos++; }
        }
        i = j;
    }
    deco_free(m);
    if (nr > nr0) for (uint32_t a = 1; a < nr; a++) { struct region t = rg[a]; uint32_t b = a; while (b > 0 && rg[b - 1].off > t.off) { rg[b] = rg[b - 1]; b--; } rg[b] = t; }
    return nr;
}
/* SOMA_896: de donde salio cada tile visto que no esta tal cual: un trozo comprimido conocido o uno que no se sabe leer (los de cerca,
 * juntos). En tiles/origen.txt, y las cuentas en juego.txt. Devuelve los bytes de la ROM de los trozos sin leer (para la cobertura) */
struct bloque { uint32_t lo, hi, tejas; };
static uint32_t origen_informe(struct cap *c, const struct region *rg, uint32_t nr, struct tx *o)
{
    c->or_tal = c->or_comp = c->or_desc = c->or_nada = c->or_bloques = c->or_bloques_desc = 0;
    struct bloque *b = (struct bloque *)deco_alloc(4096 * (uint32_t)sizeof *b); uint32_t nb = 0;
    for (uint32_t i = 0; i < c->ntv; i++) {
        struct tv *t = &c->tv[i];
        if (t->o_tipo == OR_TAL) { c->or_tal++; continue; }
        if (t->o_tipo != OR_DERIV) { if (t->off < 0 && t->off != -2) c->or_nada++; continue; }
        int conocido = t->off == -2;
        for (uint32_t k = 0; k < nr && !conocido; k++) if ((rg[k].tipo == RG_NEM || rg[k].tipo == RG_KOS || rg[k].tipo == RG_JUEGO) && t->o_lo + 64 >= rg[k].off && t->o_hi < rg[k].off + rg[k].len + 64) conocido = 1;   /* SOMA_898 */
        if (conocido) { c->or_comp++; continue; }
        if (t->off >= 0) { c->or_tal++; continue; }                     /* esta tal cual (otra copia) */
        c->or_desc++;
        if (!b) continue;
        uint32_t j = 0; for (; j < nb; j++) if (t->o_lo <= b[j].hi + 256 && b[j].lo <= t->o_hi + 256) break;
        if (j == nb) { if (nb >= 4096) continue; b[nb].lo = t->o_lo; b[nb].hi = t->o_hi; b[nb].tejas = 0; nb++; }
        if (t->o_lo < b[j].lo) b[j].lo = t->o_lo;
        if (t->o_hi > b[j].hi) b[j].hi = t->o_hi;
        b[j].tejas++;
    }
    uint32_t bytes = 0;
    if (b) {
        for (int pasa = 1; pasa; ) {                                     /* juntar los que se tocan */
            pasa = 0;
            for (uint32_t i = 0; i < nb; i++) for (uint32_t j = i + 1; j < nb; j++) if (b[i].lo <= b[j].hi + 256 && b[j].lo <= b[i].hi + 256) {
                if (b[j].lo < b[i].lo) b[i].lo = b[j].lo;
                if (b[j].hi > b[i].hi) b[i].hi = b[j].hi;
                b[i].tejas += b[j].tejas; b[j] = b[--nb]; pasa = 1; j--;
            }
        }
        for (uint32_t a = 1; a < nb; a++) { struct bloque x = b[a]; uint32_t k = a; while (k > 0 && b[k - 1].lo > x.lo) { b[k] = b[k - 1]; k--; } b[k] = x; }
        c->or_bloques_desc = nb;
        tx_pon(o, "# origen.txt: de d\303\263nde de la ROM sale lo que se vio en pantalla (rastreando cada byte desde la ROM hasta la memoria de\n");
        tx_pon(o, "# v\303\255deo). Estos trozos llevan gr\303\241ficos guardados con una compresi\303\263n que el Deconstructor a\303\272n no sabe leer: se\n");
        tx_pon(o, "# ven al jugar (en no_en_rom.png) pero no se pueden editar todav\303\255a.\n# desde hasta tiles_vistos\n");
        for (uint32_t i = 0; i < nb; i++) {
            tx_pon(o, "comprimido_desconocido $"); tx_hex(o, b[i].lo, 6); tx_pon(o, " $"); tx_hex(o, b[i].hi + 1, 6); tx_c(o, ' '); tx_num(o, b[i].tejas); tx_c(o, '\n');
            bytes += b[i].hi + 1 - b[i].lo;
        }
        deco_free(b);
    }
    return bytes;
}
/* SOMA_889_DECO_MD_COMPRIMIDOS: se prueba en cada direccion par a descomprimir con Nemesis y con Kosinski. Vale si sale entero, sin
 * pasar por codigo ni por otro trozo, ocupa menos que lo que da y lo que da tiene forma de tiles (como en parecen_graficos). */
#define COMP_MAX 0x10000u
static int comp_vale(const uint8_t *o, uint32_t n, uint32_t usados)
{
    if (n < 64 || (n & 31) || usados > n) return 0;
    uint32_t si = 0, no = 0; for (uint32_t k = 0; k < n; k += 32) { int v = teja_parece4(o + k); if (v == 1) si++; else if (v == 0) no++; }
    return si >= 1 && si * 3 >= (si + no) * 2;
}
static uint32_t busca_comprimidos(struct cap *c, const uint8_t *ocupa0, struct region *rg, uint32_t nr, uint32_t maxr)
{
    uint32_t nb = c->n / 8 + 1;
    uint8_t *ocupa = (uint8_t *)deco_alloc(nb), *o = (uint8_t *)deco_alloc(COMP_MAX);
    if (!ocupa || !o) { if (ocupa) deco_free(ocupa); if (o) deco_free(o); return nr; }
    if (ocupa0) dmov(ocupa, ocupa0, nb); else dzero(ocupa, nb);
    for (uint32_t i = 0; i < nr; i++) for (uint32_t k = 0; k < rg[i].len; k++) pon_bit(ocupa, rg[i].off + k);
    uint32_t nuevas = 0;
    for (uint32_t p = 0x200; p + 8 <= c->n && nr < maxr; p += 2) {
        if (bit(ocupa, p)) continue;
        const uint8_t *d = c->rom + p; uint32_t resto = c->n - p, u = 0;
        int tipo = 0, x = -1;
        uint32_t cab = (uint32_t)d[0] << 8 | d[1];
        if ((cab & 0x7FFF) && (cab & 0x7FFF) <= COMP_MAX / 32 && d[2] >= 0x80 && d[2] < 0x90) {
            x = md_nem_lee(d, resto, o, COMP_MAX, &u, 1);
            if (x > 0 && comp_vale(o, (uint32_t)x, u)) tipo = RG_NEM;
        }
        if (!tipo) {
            int igual = 1; for (int k = 1; k < 8; k++) if (d[k] != d[0]) { igual = 0; break; }
            if (!igual && (d[0] & 1)) {                                    /* lo primero siempre es un byte tal cual */
                x = md_kos_lee(d, resto, o, COMP_MAX, &u);
                if (x > 0 && comp_vale(o, (uint32_t)x, u)) tipo = RG_KOS;
            }
        }
        if (!tipo) continue;
        int libre = 1; for (uint32_t k = 0; k < u; k++) if (bit(ocupa, p + k)) { libre = 0; break; }
        if (!libre) continue;
        struct region *r = &rg[nr++]; r->off = p; r->len = u; r->tipo = tipo; r->ntejas = (uint32_t)x / 32; r->desde = 0;
        nombre_off(r->archivo, sizeof r->archivo, tipo == RG_NEM ? "tiles/nem_" : "tiles/kos_", p, ".png");
        for (uint32_t k = 0; k < u; k++) pon_bit(ocupa, p + k);
        if (tipo == RG_NEM) c->n_nem++; else c->n_kos++;
        c->tejas_comp += r->ntejas; nuevas++;
        p += (u + 1) & ~1u; p -= 2;
    }
    if (nuevas) for (uint32_t a = 1; a < nr; a++) { struct region t = rg[a]; uint32_t b = a; while (b > 0 && rg[b - 1].off > t.off) { rg[b] = rg[b - 1]; b--; } rg[b] = t; }
    deco_free(ocupa); deco_free(o);
    return nr;
}
/* ---------------------------------------------------------------- SOMA_900_DECO_PERSONAJES: una hoja por personaje */
#define PERS_MAX    48
#define PERS_CUADROS 64
static uint32_t uf_raiz(uint16_t *p, uint32_t i) { while (p[i] != i) { p[i] = p[p[i]]; i = p[i]; } return i; }
/* Los grupos de sprites de una foto que en la siguiente estan casi en el mismo sitio (24 pixeles), con la misma paleta y un tamano
 * parecido son el mismo objeto: sus cuadros son de un mismo personaje (y los que comparten un cuadro, tambien: otro enemigo igual).
 * Cada personaje con 2 cuadros o mas va a personajes/personaje_NN.png, todos sus cuadros en una hoja, con sus colores; vistas.txt
 * dice de que tile de la ROM sale cada trozo de 8x8, asi que se edita como los sprites. */
static int personajes(struct cap *c, struct mfs *m, struct tx *vis)
{
    c->personajes = c->pers_cuadros = 0;
    if (!c->apar || c->nspr < 2) return 0;
    uint16_t par[SPR_MAX]; for (uint32_t i = 0; i < SPR_MAX; i++) par[i] = (uint16_t)i;
    uint32_t ant0 = 0, ant1 = 0, act0 = 0;                               /* [ant0, ant1): las de la foto anterior */
    for (uint32_t i = 0; i < c->napar; i++) {
        if (i > act0 && c->apar[i].foto != c->apar[act0].foto) { ant0 = act0; ant1 = i; act0 = i; }
        const struct apar *a = &c->apar[i];
        if (ant1 <= ant0 || c->apar[ant0].foto + 1 != a->foto) continue;
        int mejor = -1; uint32_t md = 24 * 24 + 1;
        for (uint32_t k = ant0; k < ant1; k++) {
            const struct apar *b = &c->apar[k];
            if (b->pal != a->pal || b->w > a->w + 32 || a->w > b->w + 32 || b->h > a->h + 32 || a->h > b->h + 32) continue;
            int dx = a->cx - b->cx, dy = a->cy - b->cy; uint32_t d2 = (uint32_t)(dx * dx + dy * dy);
            if (d2 < md) { md = d2; mejor = (int)k; }
        }
        if (mejor >= 0) { uint32_t x = uf_raiz(par, a->spr), y = uf_raiz(par, c->apar[mejor].spr); if (x != y) par[x > y ? x : y] = (uint16_t)(x < y ? x : y); }
    }
    /* los personajes, por orden de aparicion: la raiz de cada uno y sus cuadros */
    uint16_t raiz[PERS_MAX]; uint32_t np = 0;
    struct tx lst; dzero(&lst, sizeof lst);
    tx_pon(&lst, "# personajes.txt: cada personaje (o cosa que se mueve) que se vio, con todos sus cuadros en una hoja. Se sigue a cada\n");
    tx_pon(&lst, "# objeto de una foto a la siguiente: los que comparten un cuadro son el mismo personaje (otro enemigo igual). Las hojas\n");
    tx_pon(&lst, "# se editan como los sprites (con los colores de su paleta); \302\253Reconstruir\302\273 lleva lo cambiado a su tile de la ROM.\n");
    int fallo = 0;
    for (uint32_t i = 0; i < c->napar && np < PERS_MAX && !fallo; i++) {
        uint32_t r = uf_raiz(par, c->apar[i].spr);
        uint32_t k = 0; for (; k < np; k++) if (raiz[k] == r) break;
        if (k < np) continue;
        raiz[np] = (uint16_t)r;
        uint16_t cu[PERS_CUADROS]; uint32_t nc = 0;
        for (uint32_t j = i; j < c->napar && nc < PERS_CUADROS; j++) {     /* sus cuadros, por orden de aparicion */
            if (uf_raiz(par, c->apar[j].spr) != r) continue;
            uint32_t z = 0; for (; z < nc; z++) if (cu[z] == c->apar[j].spr) break;
            if (z == nc) cu[nc++] = c->apar[j].spr;
        }
        {   /* los que tienen los mismos tiles en el mismo sitio y solo cambian de color (un fundido): uno, el mas claro */
            uint32_t forma[PERS_CUADROS], luz[PERS_CUADROS];
            for (uint32_t z = 0; z < nc; z++) {
                const struct vista *v = &c->spr[cu[z]]; uint32_t h = 2166136261u ^ v->w * 31u ^ v->h, l = 0;
                for (uint32_t k2 = 0; k2 < v->nc; k2++) { const struct celda *q = &v->c[k2]; h = (h ^ (q->x | (uint32_t)q->y << 10 | (uint32_t)q->fl << 20)) * 16777619u; h = (h ^ q->tv) * 16777619u; }
                for (uint32_t k2 = 0; k2 < (uint32_t)v->w * v->h; k2++) if (v->px[k2] != TRANSP) l += (v->px[k2] >> 16 & 255) + (v->px[k2] >> 8 & 255) + (v->px[k2] & 255);
                forma[z] = h; luz[z] = l;
            }
            uint32_t k3 = 0;
            for (uint32_t z = 0; z < nc; z++) {
                uint32_t y = 0; for (; y < k3; y++) if (forma[y] == forma[z]) break;
                if (y < k3) { if (luz[z] > luz[y]) { cu[y] = cu[z]; luz[y] = luz[z]; } continue; }
                cu[k3] = cu[z]; forma[k3] = forma[z]; luz[k3] = luz[z]; k3++;
            }
            nc = k3;
        }
        if (nc < 2) continue;
        np++;
        uint32_t cw = 0, ch = 0; for (uint32_t z = 0; z < nc; z++) { if (c->spr[cu[z]].w > cw) cw = c->spr[cu[z]].w; if (c->spr[cu[z]].h > ch) ch = c->spr[cu[z]].h; }
        cw += 4; ch += 4;
        uint32_t col = nc < 8 ? nc : 8, filas = (nc + col - 1) / col, W = col * cw, H = filas * ch;
        uint32_t *px = (uint32_t *)deco_alloc(W * H * 4);
        if (!px) { fallo = 1; break; }
        for (uint32_t z = 0; z < W * H; z++) px[z] = TRANSP;
        struct tx rn; dzero(&rn, sizeof rn); tx_pon(&rn, "personajes/personaje_"); dos(&rn, np); tx_pon(&rn, ".png");
        char ruta[48]; dcp(ruta, rn.d ? rn.d : "", sizeof ruta); tx_libera(&rn);
        tx_pon(vis, "vista \""); tx_pon(vis, ruta); tx_pon(vis, "\" 4bpp\n");
        tx_pon(&lst, ruta); tx_pon(&lst, ": "); tx_num(&lst, nc); tx_pon(&lst, " cuadros (de los sprites");
        for (uint32_t z = 0; z < nc; z++) {
            const struct vista *v = &c->spr[cu[z]];
            uint32_t ox = (z % col) * cw + 2, oy = (z / col) * ch + 2;
            for (uint32_t y = 0; y < v->h; y++) for (uint32_t x = 0; x < v->w; x++) px[(oy + y) * W + ox + x] = v->px[y * v->w + x];
            for (uint32_t k2 = 0; k2 < v->nc; k2++) {
                const struct celda *q = &v->c[k2]; int32_t off = c->tv[q->tv].off;
                if (off < 0) continue;
                tx_pon(vis, "c "); tx_num(vis, q->x + ox); tx_c(vis, ' '); tx_num(vis, q->y + oy); tx_c(vis, ' '); tx_hex(vis, (uint32_t)off, 6); tx_c(vis, ' '); tx_num(vis, q->fl); tx_c(vis, ' ');
                tx_hex(vis, q->hash, 8);
                for (int zz = 0; zz < 16; zz++) { tx_c(vis, ' '); tx_hex(vis, q->col[zz] & 0xFFFFFF, 6); }
                tx_c(vis, '\n');
            }
            tx_c(&lst, ' '); tx_num(&lst, cu[z] + 1u);
        }
        tx_pon(&lst, ")\n");
        if (mfs_png(m, ruta, px, W, H)) fallo = 1;
        deco_free(px);
        c->personajes++; c->pers_cuadros += nc;
    }
    if (!fallo && c->personajes && mfs_texto(m, "personajes/personajes.txt", &lst)) fallo = 1;
    if (lst.d) tx_libera(&lst);
    return fallo;
}
/* ---------------------------------------------------------------- SOMA_898_DECO_TABLAS: deducir los trozos que no se vieron */
static int puntero_ok(const struct cap *c, const uint8_t *ocupa, uint32_t v) { return v >= 0x200 && v < c->n && !bit(ocupa, v) && !bit(c->ini, v & ~1u); }
static uint32_t cand_pon(uint32_t *cd, uint32_t nc, uint32_t cap, uint32_t v) { for (uint32_t i = 0; i < nc; i++) if (cd[i] == v) return nc; if (nc < cap) cd[nc++] = v; return nc; }
/* las direcciones hermanas de v: las tablas de la ROM donde esta v (de 4 a 16 bytes por entrada, la que deje mas seguidas) y los
 * lea (xxx).l / movea.l #xxx / lea xxx(pc) al mismo registro en el codigo */
/* SOMA_902: con llama (una rutina; NADA = cualquiera), solo los lea/movea.l seguidos (en 24 bytes) de un jsr/bsr a ella */
static int llama_cerca(const struct cap *c, uint32_t p, uint32_t llama)
{
    if (llama == NADA) return 1;
    for (uint32_t q = p + 6; q + 6 <= c->n && q < p + 30; q += 2) {
        uint16_t op = be16(c->rom + q); uint32_t d = NADA;
        if (op == 0x4EB9) d = be32(c->rom + q + 2) & 0xFFFFFFu;
        else if (op == 0x4EB8) d = (uint32_t)(int32_t)(int16_t)be16(c->rom + q + 2) & 0xFFFFFFu;
        else if (op == 0x6100) d = (q + 2 + (uint32_t)(int32_t)(int16_t)be16(c->rom + q + 2)) & 0xFFFFFFu;
        else if ((op & 0xFF00) == 0x6100) d = (q + 2 + (uint32_t)(int32_t)(int8_t)(op & 0xFF)) & 0xFFFFFFu;
        if (d == llama) return 1;
    }
    return 0;
}
static uint32_t candidatos(const struct cap *c, const uint8_t *ocupa, uint32_t v, int r, uint32_t *cd, uint32_t cap, uint32_t llama)
{
    uint32_t nc = 0;
    nc = cand_pon(cd, nc, cap, v);
    for (uint32_t p = 0; p + 4 <= c->n && nc < cap; p += 2) {
        if (be32(c->rom + p) != v) continue;
        static const uint32_t PASOS[] = { 4, 6, 8, 10, 12, 16 };
        uint32_t mejor = 0, mpaso = 4, mini = p;
        for (uint32_t z = 0; z < sizeof PASOS / sizeof PASOS[0]; z++) {
            uint32_t s_ = PASOS[z], ini = p, fin = p;
            while (ini >= s_ && ini - s_ >= 0x200 && puntero_ok(c, ocupa, be32(c->rom + ini - s_) & 0xFFFFFFu) && be32(c->rom + ini - s_) < 0x1000000u && (p - ini) / s_ < 256) ini -= s_;
            while (fin + s_ + 4 <= c->n && puntero_ok(c, ocupa, be32(c->rom + fin + s_) & 0xFFFFFFu) && be32(c->rom + fin + s_) < 0x1000000u && (fin - p) / s_ < 256) fin += s_;
            uint32_t k = (fin - ini) / s_ + 1;
            if (k > mejor) { mejor = k; mpaso = s_; mini = ini; }
        }
        if (mejor >= 2) for (uint32_t k = 0; k < mejor && nc < cap; k++) nc = cand_pon(cd, nc, cap, be32(c->rom + mini + k * mpaso) & 0xFFFFFFu);
    }
    for (uint32_t p = 0x200; p + 6 <= c->n && nc < cap; p += 2) {
        /* en toda la ROM: tambien el codigo al que no llego ni el analisis (lo que no sea, lo descarta la prueba) */
        uint16_t op = be16(c->rom + p); uint32_t x;
        if (op == (uint16_t)(0x41F9 | r << 9) || op == (uint16_t)(0x207C | r << 9)) x = be32(c->rom + p + 2) & 0xFFFFFFu;
        else if (op == (uint16_t)(0x41FA | r << 9)) x = (p + 2 + (uint32_t)(int32_t)(int16_t)be16(c->rom + p + 2)) & 0xFFFFFFu;
        else continue;
        if (puntero_ok(c, ocupa, x) && llama_cerca(c, p, llama)) nc = cand_pon(cd, nc, cap, x);
    }
    return nc;
}
/* cuantos de los tiles que da la copia se vieron en pantalla (de 4 en 4 para no tardar) */
static uint32_t vistos_en(const struct cap *c, const uint8_t *o, uint32_t n, uint32_t *tot)
{
    uint32_t si = 0, k = 0;
    for (uint32_t a = 0; a + 32 <= n; a += 32, k++) {
        uint32_t h = fnv(o + a, 32), i = h & (c->tvh_cap - 1);
        while (c->tvh[i]) { const struct tv *t = &c->tv[c->tvh[i] - 1]; if (t->h == h) { int ig = 1; for (int z = 0; z < 32; z++) if (t->b[z] != o[a + (uint32_t)z]) { ig = 0; break; } if (ig) { si++; break; } } i = (i + 1) & (c->tvh_cap - 1); }
    }
    *tot = k;
    return si;
}
/* lo descomprimido puede llevar otras cosas (un mapa de tiles delante, como el fondo de niebla de Dragon's Castle): el tramo seguido
 * mas largo con forma de tiles (de 32 en 32, desde cualquier par de bytes; hasta 1 de cada 8 que no lo parezca). 0 si no hay 8 */
static int parece_t(const uint8_t *b) { for (int k = 1; k < 32; k++) if (b[k] != b[0]) return teja_parece4(b); return -1; }   /* un tile liso: ni si ni no */
static uint32_t tramo_tejas(const uint8_t *o, uint32_t n, uint32_t *ini)
{
    /* primero, los que llegan justo hasta el final (lo normal: el mapa delante y los tiles detras), contando hacia atras */
    if (n >= 256 && n % 2 == 0) {
        uint32_t k = n / 32, a = n % 32, si = 0, no = 0, ult = k;        /* ult: la primera (desde el final) que lo parece */
        while (k > 0) {
            int v = parece_t(o + a + (k - 1) * 32);
            if (v == 1) { si++; ult = k - 1; } else if (v == 0) no++;
            if (no * 8 > si + no + 8) break;
            k--;
        }
        if (si >= 8 && (n - a) / 32 - ult >= 8) {
            uint32_t u = ult; while (u > 0 && ult - u < 4 && parece_t(o + a + (u - 1) * 32) < 0) u--;   /* los casi vacios de delante (el tile 0 en blanco) */
            if (u == 0 || parece_t(o + a + (u - 1) * 32) == 0) ult = u;                                 /* si detras empieza otra cosa */
            *ini = a + ult * 32; return (n - a) / 32 - ult;
        }
    }
    uint32_t mejor = 0;
    for (uint32_t a = 0; a < 32 && a + 256 <= n; a += 2) {
        uint32_t k0 = 0, si = 0, no = 0, ult = 0;                          /* desde la teja k0; ult: la ultima que lo parece */
        for (uint32_t k = 0; a + (k + 1) * 32 <= n; k++) {
            int v = parece_t(o + a + k * 32);
            if (v == 1) { si++; ult = k + 1; }
            else if (v == 0) no++;
            if (no * 8 > si + no + 8) { k0 = k + 1; si = no = 0; ult = k + 1; continue; }
            if (ult > k0 && ult - k0 > mejor && si >= 8) { mejor = ult - k0; *ini = a + k0 * 32; }
        }
    }
    return mejor;
}
static uint32_t deduce_tablas(struct cap *c, const uint8_t *ocupa, struct region *rg, uint32_t nr, uint32_t maxr)
{
    c->ded_nrc = c->ded_bloques = c->ded_tejas = c->ded_datos = c->ded_vistos = c->ded_bytes = c->ded_pruebas = c->ded_slz = 0;
    if (!c->ded_lect || !c->ded_nrec || !c->copia) return nr;
    /* los trozos que el rastreo vio descomprimir y aun no se saben leer (como en origen_informe) */
    struct bloque *b = (struct bloque *)deco_alloc(512 * (uint32_t)sizeof *b); uint32_t nb = 0;
    if (!b) return nr;
    for (uint32_t i = 0; i < c->ntv; i++) {
        const struct tv *t = &c->tv[i];
        if (t->o_tipo != OR_DERIV || t->off >= 0 || t->off == -2) continue;
        int conocido = 0; for (uint32_t k = 0; k < nr && !conocido; k++) if (rg[k].tipo != RG_PAL && rg[k].tipo != RG_GRAF && t->o_lo + 64 >= rg[k].off && t->o_hi < rg[k].off + rg[k].len + 64) conocido = 1;
        if (conocido) continue;
        uint32_t j = 0; for (; j < nb; j++) if (t->o_lo <= b[j].hi + 256 && b[j].lo <= t->o_hi + 256) break;
        if (j == nb) { if (nb >= 512) continue; b[nb].lo = t->o_lo; b[nb].hi = t->o_hi; b[nb].tejas = 0; nb++; }
        if (t->o_lo < b[j].lo) b[j].lo = t->o_lo;
        if (t->o_hi > b[j].hi) b[j].hi = t->o_hi;
        b[j].tejas++;
    }
    if (!nb) { deco_free(b); return nr; }
    /* la copia de la consola: el estado del final de la partida */
    c->sb = (struct md *)deco_alloc((uint32_t)sizeof(struct md)); c->sb_est = (uint8_t *)deco_alloc(c->tam_est);
    c->sb_esc = (uint8_t *)deco_alloc(65536 / 8); c->sb_pag = (uint8_t *)deco_alloc(1024 / 8); c->sb_ult = (uint16_t *)deco_alloc(1024 * 2); c->sb_out = (uint8_t *)deco_alloc(DED_SAL + 64);
    uint32_t *cd = (uint32_t *)deco_alloc(1024 * 4);
    int ok = c->sb && c->sb_est && c->sb_esc && c->sb_pag && c->sb_ult && c->sb_out && cd;
    if (ok) { dzero(c->sb, sizeof(struct md)); ok = !md_carga(c->sb, c->copia, c->n, -1) && md_estado_guarda(c->m, c->sb_est, c->tam_est); }
    if (ok && c->ti_ram) md_origen_pon(c->sb, c->ti_ram, c->ti_vram, c->ti_cram, c->ti_reg);   /* para que se vea que lee de la ROM */
    if (!ok) { deco_free(b); if (cd) deco_free(cd); return nr; }
    uint32_t nr0 = nr;
    /* 1. las recetas: entradas de las rutinas que leyeron cada trozo con un registro apuntando dentro (o justo antes): la que da tiles
     *    que se vieron vale; con una receta ya buena, las demas direcciones que recibio esa rutina en ese registro son semillas */
    uint32_t *sem = (uint32_t *)deco_alloc(DED_RC * 64 * 4), nsem[DED_RC];
    if (!sem) { deco_free(b); deco_free(cd); return nr; }
    for (uint32_t z = 0; z < DED_RC; z++) nsem[z] = 0;
    for (uint32_t bi = 0; bi < nb; bi++) {
        uint32_t ent[16], ne = 0;
        for (uint32_t a = b[bi].lo & ~63u; a <= b[bi].hi; a += 64) for (uint32_t k = 0; k < 4; k++) {
            uint32_t e = c->ded_lect[(a >> 6) * 4 + k]; if (!e) continue; e--;
            uint32_t z = 0; for (; z < ne; z++) if (ent[z] == e) break;
            if (z == ne && ne < 16) ent[ne++] = e;
        }
        uint32_t intentos = 0;
        for (uint32_t i = 0; i < c->ded_nrec && intentos < 24; i++) {
            const struct ded_rec *q = &c->ded_rec[i];
            if (q->v > b[bi].hi + 64 || q->v + 512 < b[bi].lo) continue;
            uint32_t z = 0; for (; z < ne; z++) if (ent[z] == q->e) break;
            if (z == ne) continue;
            uint32_t k = 0; for (; k < c->ded_nrc; k++) if (c->ded_rec[c->ded_rc[k].rec].e == q->e && c->ded_rec[c->ded_rc[k].rec].r == q->r) break;
            if (k == c->ded_nrc) {                                       /* aun no hay receta para esta rutina y registro: se prueba */
                if (c->ded_nrc >= DED_RC) continue;
                intentos++;
                if (!sb_llama(c, q, q->v)) continue;
                uint32_t tot, vis = vistos_en(c, c->sb_out, c->sb_nout & ~31u, &tot);
#ifdef DED_DBG
                fprintf(stderr, "  prueba rutina %06X a%u=%06X: %u bytes, %u tiles, %u vistos\n", q->e, q->r, q->v, c->sb_nout, tot, vis);
#endif
                if (!(vis >= 2 || (vis >= 1 && tot <= 2))) continue;  /* no da lo que se vio: no vale */
                {   uint32_t h1 = fnv(c->sb_out, c->sb_nout), n1 = c->sb_nout;   /* y el registro manda: movido 2 bytes, sale otra cosa */
                    uint32_t u2 = sb_llama(c, q, q->v + 2);
                    if (u2 && c->sb_nout == n1 && fnv(c->sb_out, c->sb_nout) == h1) continue; }
                c->ded_rc[k].rec = i; c->ded_rc[k].lo = b[bi].lo; c->ded_rc[k].hi = b[bi].hi; c->ded_nrc++;
            }
            if (nsem[k] < 64) { uint32_t y = 0; for (; y < nsem[k]; y++) if (sem[k * 64 + y] == q->v) break; if (y == nsem[k]) sem[k * 64 + nsem[k]++] = q->v; }
        }
    }
    uint8_t *slz = (uint8_t *)deco_alloc(DED_SAL + 64);                 /* SOMA_899_DECO_SLZ */
    /* 2. con cada receta: sus semillas y las direcciones hermanas (tablas de la ROM y lea/movea.l del codigo) */
    for (uint32_t k = 0; k < c->ded_nrc && nr < maxr; k++) {
        const struct ded_rec *q = &c->ded_rec[c->ded_rc[k].rec];
        uint32_t nc = 0;
        for (uint32_t y = 0; y < nsem[k]; y++) nc = cand_pon(cd, nc, 1024, sem[k * 64 + y]);
        for (uint32_t y = 0; y < nsem[k] && nc < 1024; y++) {
            uint32_t tmp[256], nt = candidatos(c, ocupa, sem[k * 64 + y], q->r, tmp, 256, NADA);
            for (uint32_t t = 0; t < nt; t++) nc = cand_pon(cd, nc, 1024, tmp[t]);
        }
        for (uint32_t i = 0; i < nc && nr < maxr; i++) {
            uint32_t x = cd[i];
            int ya = 0; for (uint32_t z = 0; z < nr; z++) if (x >= rg[z].off && x < rg[z].off + rg[z].len) { ya = 1; break; }
            if (ya) continue;
            uint32_t usados = sb_llama(c, q, x);
#ifdef DED_DBG
            fprintf(stderr, "  candidato %06X: usados %u sale %u ejec %d solapa %d\n", x, usados, c->sb_nout, usados ? ejecutado(c, ocupa, x, usados) : -1, usados ? solapa(rg, nr, x, usados) : -1);
#endif
            if (!usados || x + usados > c->n || ejecutado(c, ocupa, x, usados) || solapa(rg, nr, x, usados)) continue;
            uint32_t n32 = c->sb_nout & ~31u;
            uint32_t tot_, vis_ = n32 >= 32 ? vistos_en(c, c->sb_out, n32, &tot_) : 0;
            int semilla = 0; for (uint32_t y = 0; y < nsem[k]; y++) if (sem[k * 64 + y] == x) semilla = 1;
            uint32_t t0 = 0, nt = n32 / 32;
            int es_graf = n32 >= 64 && (comp_vale(c->sb_out, n32, 0) || vis_);   /* con forma de tiles, o con tiles que se vieron */
            if (!es_graf) { uint32_t m_ = tramo_tejas(c->sb_out, c->sb_nout, &t0); if (m_ >= 8 && m_ * 32 * 5 >= c->sb_nout * 2) { es_graf = 1; nt = m_; } else t0 = 0; }
            if (es_graf) {
                struct region *r = &rg[nr++]; r->off = x; r->len = usados; r->tipo = RG_JUEGO; r->ntejas = nt; r->desde = 0; r->rc = k; r->sal = t0;
                r->h = fnv(c->sb_out + t0, nt * 32); r->fmt = 0;
                if (slz) { uint32_t u = 0; int z = md_slz_lee(c->rom + x, x + usados + 2 <= c->n ? usados + 2 : c->n - x, slz, DED_SAL, &u);   /* SOMA_899_DECO_SLZ: es SLZ si da lo mismo */
                           if (z == (int)c->sb_nout && u >= usados && u <= usados + 1) { int ig = 1; for (uint32_t b2 = 0; b2 < c->sb_nout && ig; b2++) if (slz[b2] != c->sb_out[b2]) ig = 0; if (ig) { r->fmt = 1; r->len = u; c->ded_slz++; } } }
                nombre_off(r->archivo, sizeof r->archivo, "tiles/juego_", x, ".png");
                c->ded_bloques++; c->ded_tejas += r->ntejas; c->ded_bytes += usados;
                if (semilla || vis_) c->ded_vistos++;
            } else if (c->ded_datos < DED_DAT) { c->ded_dat[c->ded_datos].x = x; c->ded_dat[c->ded_datos].rc = k; c->ded_dat[c->ded_datos].n = usados; c->ded_datos++; }
        }
    }
    deco_free(sem);
    if (slz) deco_free(slz);
    deco_free(b); deco_free(cd);
    if (nr > nr0) for (uint32_t a = 1; a < nr; a++) { struct region t = rg[a]; uint32_t k = a; while (k > 0 && rg[k - 1].off > t.off) { rg[k] = rg[k - 1]; k--; } rg[k] = t; }
    return nr;
}
static uint32_t parecen_graficos(struct cap *c, const uint8_t *ocupa0, struct region *rg, uint32_t nr, uint32_t maxr)
{
    uint32_t nb = c->n / 8 + 1;
    uint8_t *ocupa = (uint8_t *)deco_alloc(nb); if (!ocupa) return nr;
    dmov(ocupa, ocupa0, nb);
    for (uint32_t i = 0; i < nr; i++) for (uint32_t k = 0; k < rg[i].len; k++) pon_bit(ocupa, rg[i].off + k);
    for (uint32_t o = 0; o < 0x200 && o < c->n; o++) pon_bit(ocupa, o);   /* los vectores y la cabecera */
    uint32_t nuevas = 0;
    for (uint32_t fase = 0; fase < 32 && nr < maxr; fase += 2) {
        for (uint32_t o = 0x200 + fase; o + 32 <= c->n && nr < maxr; ) {
            int ocu = 0; for (int k = 0; k < 32; k++) if (bit(ocupa, o + (uint32_t)k)) { ocu = 1; break; }
            if (ocu || teja_parece4(c->rom + o) != 1) { o += 32; continue; }
            /* una zona: se para en algo ocupado, en otro archivo de 64 KB, tras 3 que no lo parecen o 8 vacios */
            uint32_t ini = o, ult = o, malos = 0, vacios = 0;
            for (uint32_t q = o; q + 32 <= c->n && q / ARCH_TAM == ini / ARCH_TAM && (q + 31) / ARCH_TAM == ini / ARCH_TAM; q += 32) {
                int ocq = 0; for (int k = 0; k < 32; k++) if (bit(ocupa, q + (uint32_t)k)) { ocq = 1; break; }
                if (ocq) break;
                int v = teja_parece4(c->rom + q);
                if (v == 1) { ult = q; malos = 0; vacios = 0; }
                else if (v == 0) { if (++malos >= 3) break; }
                else if (++vacios >= 8) break;
            }
            uint32_t n = (ult - ini) / 32 + 1, si = 0, no = 0, he = 0, ve = 0;
            for (uint32_t q = ini; q <= ult; q += 32) { int v = teja_parece4(c->rom + q); if (v == 1) si++; else if (v == 0) no++; parecidos(c->rom + q, &he, &ve); }
            int vale = n >= 8 && si * 4 >= (si + no) * 3 && ve * 5 >= he * 4 && ve <= he * 2;
            if (vale) {                                                 /* filas repetidas: al menos 8 de cada 100 */
                uint32_t nf = n * 8, rep = 0; uint32_t *f = (uint32_t *)deco_alloc(nf * 4);
                if (!f) vale = 0;
                else {
                    for (uint32_t k = 0; k < nf; k++) f[k] = be32(c->rom + ini + k * 4);
                    ordena32(f, nf);
                    for (uint32_t k = 0; k < nf; ) { uint32_t j = k; while (j < nf && f[j] == f[k]) j++; if (j - k > 1) rep += j - k; k = j; }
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
    if (nuevas) for (uint32_t a = 1; a < nr; a++) { struct region t = rg[a]; uint32_t b = a; while (b > 0 && rg[b - 1].off > t.off) { rg[b] = rg[b - 1]; b--; } rg[b] = t; }
    deco_free(ocupa);
    return nr;
}
int deco_md_deshace(const uint8_t *rom, uint32_t n, const char *nombre, const char *ficha, const struct deco_es *es,
                    struct mfs *m, struct deco_res *r, char *err, uint32_t cap_err, int intento, void **captura)
{
    if (n < 0x400 || n > (4u << 20) || (n & 1)) { derr(err, cap_err, "Esta ROM no es de Mega Drive (o pasa de 4 MB).", "", ""); return DECO_E_ROM; }
    struct cap *c = (struct cap *)*captura;
    if (c) for (uint32_t i = 0; i < c->ntv; i++) c->tv[i].off = -1;
    else {
        c = (struct cap *)deco_alloc((uint32_t)sizeof *c);
        if (!c) return DECO_E_MEMORIA;
        dzero(c, sizeof *c);
        c->rom = rom; c->n = n;
        c->m = (struct md *)deco_alloc((uint32_t)sizeof(struct md)); c->ini = (uint8_t *)deco_alloc(n / 8 + 1);
        c->tv = (struct tv *)deco_alloc(TV_MAX * (uint32_t)sizeof(struct tv)); c->tvh_cap = TV_MAX * 2; c->tvh = (uint32_t *)deco_alloc(c->tvh_cap * 4);
        c->fon_ult = (uint32_t *)deco_alloc(4096 * 4); c->ev = (struct ev *)deco_alloc(EV_MAX * (uint32_t)sizeof(struct ev));
        if (!c->m || !c->ini || !c->tv || !c->tvh || !c->fon_ult || !c->ev) { libera_cap(c); deco_free(c); return DECO_E_MEMORIA; }
        dzero(c->m, sizeof(struct md)); dzero(c->ini, n / 8 + 1); dzero(c->tvh, c->tvh_cap * 4);
        for (int i = 0; i < 4096; i++) c->fon_ult[i] = 0xFFFFFFFFu;
        c->tam_est = md_estado_tam();                                      /* SOMA_887_DECO_MUSICA: el buzon y las partidas guardadas */
        c->apar = (struct apar *)deco_alloc(APAR_MAX * (uint32_t)sizeof(struct apar)); c->napar = 0; c->nfotos = 0;   /* SOMA_900 */
        c->buz = (struct buz *)deco_alloc(BUZ_N * (uint32_t)sizeof(struct buz));
        if (c->buz) dzero(c->buz, BUZ_N * sizeof(struct buz));
        int x = juega(c, es);
        if (x) {
            if (x == DECO_E_ROM) derr(err, cap_err, "La Mega Drive no arranca con esta ROM.", "", "");
            if (x == DECO_E_FORMATO) derr(err, cap_err, "Esta ROM est\303\241 entrelazada (.smd): convi\303\251rtela antes a .md o .bin.", "", "");
            libera_cap(c); deco_free(c); return x;
        }
        *captura = c;
    }
    if (es->fase) es->fase(es->ctx, DECO_F_GRAFICOS, 0);
    /* el codigo primero (lo ejecutado no es grafico): las instrucciones seguidas desde lo que se ejecuto */
    uint8_t *ocupa = 0;
    if (intento < 2) {
        uint32_t nb = n / 8 + 1; uint8_t *cod = (uint8_t *)deco_alloc(nb * 2), *et = (uint8_t *)deco_alloc(nb);
        if (cod && et) { dzero(cod, nb * 2); dzero(et, nb); marca_codigo(c, 0, 0, cod, et); ocupa = (uint8_t *)deco_alloc(nb); if (ocupa) for (uint32_t i = 0; i < nb; i++) ocupa[i] = (uint8_t)(cod[i] | cod[nb + i] | c->ini[i] | (c->tabmap ? c->tabmap[i] : 0)); }
        if (cod) deco_free(cod);
        if (et) deco_free(et);
    }
    for (uint32_t i = 0; i < n; i += 2) if (bit(c->ini, i)) r->ejecutado += 2;
    struct region *rg = (struct region *)deco_alloc(4096 * (uint32_t)sizeof *rg);
    if (!rg) { if (ocupa) deco_free(ocupa); return DECO_E_MEMORIA; }
    uint32_t nr = intento >= 2 ? 0 : busca_regiones(c, ocupa, rg, 4096);
    c->or_tal_nuevos = 0;
    if (intento < 2) nr = origen_regiones(c, ocupa, rg, nr, 4096);        /* SOMA_896_DECO_ORIGEN */
    uint32_t cob_cod = 0; if (ocupa) for (uint32_t i = 0; i < n; i++) if (bit(ocupa, i)) cob_cod++;
    c->parece_zonas = c->parece_tejas = 0;
    c->n_nem = c->n_kos = c->tejas_comp = c->vistos_comp = 0;
    if (ocupa && intento < 2) nr = busca_comprimidos(c, ocupa, rg, nr, 4096);  /* SOMA_889 */
    if (ocupa && intento < 2) nr = deduce_tablas(c, ocupa, rg, nr, 4096);      /* SOMA_898_DECO_TABLAS */
    if (ocupa && intento < 2) nr = parecen_graficos(c, ocupa, rg, nr, 4096);   /* SOMA_776 */
    if (ocupa) deco_free(ocupa);
    r->rom_tam = n; r->tiles_vistos = c->ntv; r->sprites = c->nspr; r->fondos = c->nfon; r->paletas = c->npal;
    int fallo = 0;
    const uint32_t *G = grises16();
    /* SOMA_889: los comprimidos, descomprimidos (PNG); sus bytes de verdad, todos seguidos en tiles/comprimidos.bin */
    uint32_t ncomp = 0; for (uint32_t i = 0; i < nr; i++) if (rg[i].tipo == RG_NEM || rg[i].tipo == RG_KOS || rg[i].tipo == RG_JUEGO) ncomp += rg[i].len;   /* SOMA_898 */
    uint8_t *cbin = ncomp ? (uint8_t *)deco_alloc(ncomp) : 0, *cdes = ncomp ? (uint8_t *)deco_alloc(COMP_MAX) : 0;
    uint32_t *chash = 0, chcap = 1; while (chcap < (c->tejas_comp + c->ded_tejas) * 2 + 2) chcap <<= 1;
    c->ded_pruebas = 0;
    if (ncomp) { chash = (uint32_t *)deco_alloc(chcap * 4); if (chash) dzero(chash, chcap * 4); }
    if (ncomp && (!cbin || !cdes || !chash)) fallo = 1;
    uint32_t cpos = 0;
    for (uint32_t i = 0; i < nr && !fallo; i++) {
        struct region *q = &rg[i];
        if (q->tipo == RG_NEM || q->tipo == RG_KOS) {
            int x = q->tipo == RG_NEM ? md_nem_lee(rom + q->off, q->len, cdes, COMP_MAX, 0, 1) : md_kos_lee(rom + q->off, q->len, cdes, COMP_MAX, 0);
            if (x != (int)q->ntejas * 32) { fallo = 1; break; }
            uint32_t w, h; uint32_t *px = hoja_hace(TEJA_4BPP, cdes, q->ntejas, G, &w, &h);
            if (!px || mfs_png(m, q->archivo, px, w, h)) fallo = 1;
            if (px) deco_free(px);
            dmov(cbin + cpos, rom + q->off, q->len); q->desde = cpos; cpos += q->len;
            for (uint32_t k = 0; k < q->ntejas; k++) { uint32_t hh = fnv(cdes + k * 32, 32) | 1, j = hh & (chcap - 1); while (chash[j] && chash[j] != hh) j = (j + 1) & (chcap - 1); chash[j] = hh; }
            r->graficos++; r->tiles_rom += q->ntejas;
            continue;
        }
        if (q->tipo == RG_JUEGO) {                                     /* SOMA_898_DECO_TABLAS: lo vuelve a descomprimir el juego */
            uint32_t tb = q->ntejas * 32;
            if (!sb_llama(c, &c->ded_rec[c->ded_rc[q->rc].rec], q->off) || c->sb_nout < q->sal + tb || fnv(c->sb_out + q->sal, tb) != q->h) { fallo = 1; break; }
            uint32_t w, h; uint32_t *px = hoja_hace(TEJA_4BPP, c->sb_out + q->sal, q->ntejas, G, &w, &h);
            if (!px || mfs_png(m, q->archivo, px, w, h)) fallo = 1;
            if (px) deco_free(px);
            dmov(cbin + cpos, rom + q->off, q->len); q->desde = cpos; cpos += q->len;
            for (uint32_t k = 0; k < q->ntejas; k++) { uint32_t hh = fnv(c->sb_out + q->sal + k * 32, 32) | 1, j = hh & (chcap - 1); while (chash[j] && chash[j] != hh) j = (j + 1) & (chcap - 1); chash[j] = hh; }
            r->graficos++; r->tiles_rom += q->ntejas;
            continue;
        }
        if (q->tipo == RG_GRAF) {
            uint32_t w, h; uint32_t *px = hoja_hace(TEJA_4BPP, rom + q->off, q->ntejas, G, &w, &h);
            if (!px || mfs_png(m, q->archivo, px, w, h)) fallo = 1;
            if (px) deco_free(px);
            r->graficos++; r->tiles_rom += q->ntejas;
        } else {
            struct tx t; dzero(&t, sizeof t);
            tx_pon(&t, "; una paleta de la Mega Drive que est\303\241 en la ROM ($"); tx_hex(&t, q->off, 6); tx_pon(&t, "): 16 colores, uno por l\303\255nea,\n");
            tx_pon(&t, "; en el formato de la consola: $0BGR (3 bits por color, en los bits 1-3, 5-7 y 9-11). Al lado, como #RRGGBB.\n");
            for (int k = 0; k < 16; k++) { uint16_t v = (uint16_t)(rom[q->off + (uint32_t)k * 2] << 8 | rom[q->off + (uint32_t)k * 2 + 1]); tx_c(&t, '$'); tx_hex(&t, v, 4); tx_pon(&t, "    ; #"); tx_hex(&t, rgb9(v) & 0xFFFFFF, 6); tx_c(&t, '\n'); }
            if (mfs_texto(m, q->archivo, &t)) fallo = 1;
        }
    }
    for (uint32_t i = 0; i < c->ded_datos && !fallo; i++) {             /* SOMA_898_DECO_TABLAS: los trozos que no son graficos */
        const struct ded_dato *dd = &c->ded_dat[i];
        if (!sb_llama(c, &c->ded_rec[c->ded_rc[dd->rc].rec], dd->x)) continue;
        char ruta[48]; nombre_off(ruta, sizeof ruta, "datos/juego_", dd->x, ".bin");
        uint8_t *cp = (uint8_t *)deco_alloc(c->sb_nout); if (!cp) { fallo = 1; break; }
        dmov(cp, c->sb_out, c->sb_nout);
        if (mfs_pon(m, ruta, cp, c->sb_nout)) fallo = 1;                  /* (mfs_pon se lo queda) */
    }
    if (!fallo && cbin) { if (mfs_pon(m, "tiles/comprimidos.bin", cbin, cpos)) fallo = 1; cbin = 0; }   /* SOMA_889 (mfs_pon se lo queda) */
    if (cbin) deco_free(cbin);
    if (cdes) deco_free(cdes);
    {   uint32_t nf = 0;
        for (uint32_t i = 0; i < c->ntv; i++) if (c->tv[i].off < 0) {
            int en = 0;                                                    /* SOMA_889: los que salen de un comprimido no faltan */
            if (chash) { uint32_t hh = fnv(c->tv[i].b, 32) | 1, j = hh & (chcap - 1); while (chash[j]) { if (chash[j] == hh) { en = 1; break; } j = (j + 1) & (chcap - 1); } }
            if (en) { c->vistos_comp++; c->tv[i].off = -2; } else nf++;
        }
        r->tiles_fuera = nf;
        if (nf && !fallo) {
            uint8_t *d = (uint8_t *)deco_alloc(nf * 32);
            if (d) { uint32_t k = 0; for (uint32_t i = 0; i < c->ntv; i++) if (c->tv[i].off == -1) dmov(d + 32 * k++, c->tv[i].b, 32);
                     uint32_t w, h; uint32_t *px = hoja_hace(TEJA_4BPP, d, nf, G, &w, &h);
                     if (!px || mfs_png(m, "tiles/no_en_rom.png", px, w, h)) fallo = 1;
                     if (px) deco_free(px);
                     deco_free(d); }
        }
    }
    if (chash) deco_free(chash);
    uint32_t cob_desc = 0;                                               /* SOMA_896_DECO_ORIGEN */
    {   struct tx ot; dzero(&ot, sizeof ot);
        cob_desc = origen_informe(c, rg, nr, &ot);
        if (!fallo && ot.d && c->or_bloques_desc && mfs_texto(m, "tiles/origen.txt", &ot)) fallo = 1;
        if (ot.d) tx_libera(&ot); }
    /* sprites/, fondos/ y vistas.txt */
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
            tx_pon(&vis, "vista \""); tx_pon(&vis, ruta); tx_pon(&vis, "\" 4bpp\n");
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
    if (!fallo && personajes(c, m, &vis)) fallo = 1;                     /* SOMA_900_DECO_PERSONAJES */
    if (!fallo && mfs_texto(m, "vistas.txt", &vis)) fallo = 1;
    if (vis.d) tx_libera(&vis);
    if (!fallo && c->npal) {
        uint32_t w = 16 * 16, h = c->npal * 16; uint32_t *px = (uint32_t *)deco_alloc(w * h * 4);
        if (px) {
            for (uint32_t p = 0; p < c->npal; p++) for (int k = 0; k < 16; k++) { uint32_t col = rgb9((uint16_t)(c->pal[p][k * 2] << 8 | c->pal[p][k * 2 + 1])); for (uint32_t y = 0; y < 16; y++) for (uint32_t x = 0; x < 16; x++) px[(p * 16 + y) * w + (uint32_t)k * 16 + x] = col; }
            if (mfs_png(m, "paletas/paletas.png", px, w, h)) fallo = 1;
            deco_free(px);
        }
    }
    if (!fallo) { if (es->fase) es->fase(es->ctx, DECO_F_SONIDO, 0); r->musicas = musica(c, m); r->musicas += prueba_sonido(c, m, es); }   /* SOMA_887 */
    struct tx mapa; dzero(&mapa, sizeof mapa);
    if (!fallo) {
        if (es->fase) es->fase(es->ctx, DECO_F_CODIGO, 0);
        tx_pon(&mapa, "# mapa.txt: lo que lee el Deconstructor de SOMA para volver a montar la ROM. No lo cambies.\n");
        tx_pon(&mapa, "formato: 1\nconsola: md\nrom: "); tx_num(&mapa, n); tx_pon(&mapa, "\ncpu: m68000\n");
        tx_pon(&mapa, suma_md(rom, n) == (uint16_t)(rom[0x18E] << 8 | rom[0x18F]) ? "sumas: si\n" : "sumas: no   (la ROM original no la tra\303\255a bien: se deja como est\303\241)\n");
        struct tx cod; dzero(&cod, sizeof cod);
        if (hace_codigo(c, rg, nr, m, intento, r, &cod)) fallo = 1;
        tx_pon(&mapa, "resumen:");
        uint32_t v[] = { r->codigo_archivos, r->instrucciones, r->datos, r->graficos, r->tiles_rom, r->tiles_vistos, r->tiles_fuera, r->sprites, r->fondos, r->paletas, r->musicas, r->ondas, r->ejecutado, n };
        for (uint32_t i = 0; i < sizeof v / sizeof v[0]; i++) { tx_c(&mapa, ' '); tx_num(&mapa, v[i]); }
        tx_pon(&mapa, "\n# codigo, en este orden\n");
        tx_pon(&mapa, cod.d ? cod.d : ""); tx_libera(&cod);
        tx_pon(&mapa, "# los trozos de la ROM que no son codigo ni datos: desde hasta tipo archivo\n");
        for (uint32_t i = 0; i < nr; i++) { tx_pon(&mapa, "trozo "); tx_hex(&mapa, rg[i].off, 6); tx_c(&mapa, ' '); tx_hex(&mapa, rg[i].off + rg[i].len, 6); tx_pon(&mapa, rg[i].tipo == RG_PAL ? " paleta " : " graficos "); tx_pon(&mapa, rg[i].archivo); tx_c(&mapa, '\n'); }
        if (mfs_texto(m, "mapa.txt", &mapa)) fallo = 1;
    }
    if (mapa.d) tx_libera(&mapa);
    if (!fallo) {
        struct tx t; dzero(&t, sizeof t);
        tx_pon(&t, "# juego.txt: hecho por el Deconstructor de SOMA (formato 1)\n");
        tx_pon(&t, "titulo: "); tx_pon(&t, nombre); tx_pon(&t, "\nconsola: Mega Drive\n");
        tx_pon(&t, "tama\303\261o: "); tx_num(&t, n); tx_pon(&t, " bytes\ncrc32: "); tx_hex(&t, deco_crc32(rom, n), 8); tx_pon(&t, "\nsha256: "); tx_sha(&t, rom, n); tx_c(&t, '\n');
        cab_md(&t, rom, n);
        if (c->partidas) { tx_pon(&t, "\n# tus partidas (SOMA_907)\npartidas: "); tx_num(&t, c->partidas); tx_pon(&t, ", jugadas "); tx_num(&t, c->cuadros_part); tx_pon(&t, " cuadros desde ellas; dieron "); tx_num(&t, c->ejec_part); tx_pon(&t, " bytes de c\303\263digo nuevo\n"); }
        else tx_pon(&t, "\n# tus partidas (SOMA_907)\npartidas: ninguna. Juega con Consolas (guarda una cada 45 s de juego) o guarda en las ranuras y deconstruye otra vez: saldr\303\241n las fases a las que llegues\n");
        tx_pon(&t, "\n# c\303\263mo se hizo\njugado: "); tx_num(&t, CUADROS); tx_pon(&t, " cuadros (30 segundos) con pulsaciones de mando a ratos, y ");
        tx_num(&t, c->cuadros_expl); tx_pon(&t, " explorando por ramas ("); tx_num(&t, c->ramas); tx_pon(&t, " partidas guardadas); ver cobertura.txt\n");   /* SOMA_776 */
        tx_pon(&t, "ejecutado: "); tx_num(&t, r->ejecutado); tx_pon(&t, " bytes (inicios de instrucci\303\263n)\ninstrucciones: "); tx_num(&t, r->instrucciones); tx_pon(&t, "\ndatos: "); tx_num(&t, r->datos); tx_pon(&t, " bytes\n");
        tx_pon(&t, "graficos: "); tx_num(&t, r->graficos); tx_pon(&t, " regiones, "); tx_num(&t, r->tiles_rom); tx_pon(&t, " tiles (de "); tx_num(&t, r->tiles_vistos); tx_pon(&t, " vistos; "); tx_num(&t, r->tiles_fuera); tx_pon(&t, " no est\303\241n tal cual en la ROM)\n");
        if (c->n_nem || c->n_kos) {                                     /* SOMA_889 */
            tx_pon(&t, "comprimidos: "); tx_num(&t, c->n_nem); tx_pon(&t, " con Nemesis y "); tx_num(&t, c->n_kos); tx_pon(&t, " con Kosinski, ");
            tx_num(&t, c->tejas_comp); tx_pon(&t, " tiles (est\303\241n en la cuenta de arriba); "); tx_num(&t, c->vistos_comp); tx_pon(&t, " de los vistos salen de ah\303\255\n"); }
        if (c->ti_vram) {                                                /* SOMA_896_DECO_ORIGEN */
            tx_pon(&t, "origen de lo visto (rastreado desde la ROM): "); tx_num(&t, c->or_tal); tx_pon(&t, " tiles tal cual en la ROM (");
            tx_num(&t, c->or_tal_nuevos); tx_pon(&t, " encontrados solo por el rastreo), "); tx_num(&t, c->or_comp); tx_pon(&t, " de comprimidos que se saben leer, ");
            tx_num(&t, c->or_desc); tx_pon(&t, " de "); tx_num(&t, c->or_bloques_desc); tx_pon(&t, " trozos con una compresi\303\263n que a\303\272n no se sabe leer (tiles/origen.txt), ");
            tx_num(&t, c->or_nada); tx_pon(&t, " hechos por el juego (no vienen de la ROM)\n");
            if (c->ded_nrc) {                                            /* SOMA_898_DECO_TABLAS */
                tx_pon(&t, "le\303\255do con el c\303\263digo del juego: "); tx_num(&t, c->ded_nrc); tx_pon(&t, c->ded_nrc == 1 ? " compresi\303\263n propia (su rutina), " : " compresiones propias (sus rutinas), ");
                tx_num(&t, c->ded_bloques); tx_pon(&t, " trozos de gr\303\241ficos con "); tx_num(&t, c->ded_tejas); tx_pon(&t, " tiles (tiles/juego_*.png); ");
                tx_num(&t, c->ded_bloques > c->ded_vistos ? c->ded_bloques - c->ded_vistos : 0); tx_pon(&t, " de esos trozos no se vieron al jugar (los dicen las tablas de la ROM)");
                if (c->ded_datos) { tx_pon(&t, "; y "); tx_num(&t, c->ded_datos); tx_pon(&t, " trozos que no son gr\303\241ficos (niveles, mapas...)"); }
                if (c->ded_slz) { tx_pon(&t, ". "); tx_num(&t, c->ded_slz); tx_pon(&t, c->ded_slz == 1 ? " es SLZ: se puede cambiar" : " son SLZ: se pueden cambiar"); }   /* SOMA_899 */
                tx_c(&t, '\n');
            }
            uint32_t cg = 0; for (uint32_t i = 0; i < nr; i++) cg += rg[i].len;
            uint32_t pc_ = (uint32_t)((uint64_t)cob_cod * 1000 / n), pg = (uint32_t)((uint64_t)cg * 1000 / n), pd = (uint32_t)((uint64_t)cob_desc * 1000 / n);
            uint32_t pr = pc_ + pg + pd > 1000 ? 0 : 1000 - pc_ - pg - pd;
            tx_pon(&t, "la ROM: "); tx_num(&t, pc_ / 10); tx_c(&t, ','); tx_num(&t, pc_ % 10); tx_pon(&t, " % c\303\263digo, ");
            tx_num(&t, pg / 10); tx_c(&t, ','); tx_num(&t, pg % 10); tx_pon(&t, " % gr\303\241ficos y paletas, ");
            tx_num(&t, pd / 10); tx_c(&t, ','); tx_num(&t, pd % 10); tx_pon(&t, " % comprimido sin leer, ");
            tx_num(&t, pr / 10); tx_c(&t, ','); tx_num(&t, pr % 10); tx_pon(&t, " % sin identificar (datos, sonido, niveles...)\n");
        }
        if (c->personajes) { tx_pon(&t, "personajes: "); tx_num(&t, c->personajes); tx_pon(&t, " con "); tx_num(&t, c->pers_cuadros); tx_pon(&t, " cuadros en total (personajes/: una hoja por personaje con todos sus cuadros)\n"); }   /* SOMA_900 */
        tx_pon(&t, "sprites: "); tx_num(&t, r->sprites); tx_pon(&t, "\nfondos: "); tx_num(&t, r->fondos); tx_pon(&t, "\npaletas: "); tx_num(&t, r->paletas); tx_pon(&t, "\nmusica: "); tx_num(&t, r->musicas - c->canciones - c->efectos - c->rut_canciones - c->rut_efectos); tx_pon(&t, " escenas de los 30 s; prueba de sonido: ");   /* SOMA_887 */
        if (c->buzon_hallado) { tx_num(&t, c->canciones); tx_pon(&t, " canciones y "); tx_num(&t, c->efectos); tx_pon(&t, " efectos (musica/prueba_de_sonido.txt)\n"); }
        else if (c->rut_hallado) { tx_num(&t, c->rut_canciones); tx_pon(&t, " canciones y "); tx_num(&t, c->rut_efectos); tx_pon(&t, " efectos, pedidos a la rutina del juego con la direcci\303\263n de cada uno (musica/prueba_de_sonido.txt)\n"); }   /* SOMA_902 */
        else tx_pon(&t, "no se encontro el buzon del sonido (donde el juego pide las canciones): solo la musica de los 30 s\n");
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
                           uint32_t fw = c->fon[mj].w < 320 ? c->fon[mj].w : 320, fh = c->fon[mj].h < 224 ? c->fon[mj].h : 224;   /* lo que se ve (hasta 320x224) */
                           uint32_t *rec = (uint32_t *)deco_alloc(fw * fh * 4);
                           if (rec) { for (uint32_t y = 0; y < fh; y++) for (uint32_t x = 0; x < fw; x++) rec[y * fw + x] = c->fon[mj].px[y * c->fon[mj].w + x];
                                      uint32_t dw = 172 * fw / fh; if (dw > 200) dw = 200; escala(px, W, 4, 4, dw, 172, rec, fw, fh); deco_free(rec); } }
            uint32_t x = 212, y = 4, alto = 0;
            for (uint32_t i = 0; i < c->nspr; i++) {
                uint32_t w = c->spr[i].w, h = c->spr[i].h;
                if (x + w > W - 4) { x = 212; y += alto + 4; alto = 0; }
                if (y + h > H - 4) break;
                escala(px, W, x, y, w, h, c->spr[i].px, c->spr[i].w, c->spr[i].h);
                x += w + 4; if (h > alto) alto = h;
            }
            if (mfs_png(m, "vista_previa.png", px, W, H)) fallo = 1;
            if (!intento) { if (r->previa) deco_free(r->previa); r->previa = px; r->prev_w = W; r->prev_h = H; } else deco_free(px);
        }
    }
    deco_free(rg);
    if (fallo) { derr(err, cap_err, "Sin memoria para la carpeta.", "", ""); return DECO_E_MEMORIA; }
    return 0;
}

/* SOMA_889_DECO_MD_COMPRIMIDOS: los dos formatos con los que la mayoria de los juegos de Mega Drive guardan los graficos (los de
 * Sonic, por ejemplo). Nemesis: una palabra (bit 15: cada fila va con XOR de la anterior; el resto, cuantos tiles), una tabla de
 * codigos (0x80|color, luego (veces-1)<<4|largo y el codigo; 0xFF al final) y los bits: cada codigo da "veces" pixeles del mismo
 * color; 111111 y 7 bits ((veces-1)<<4|color) para los que no estan en la tabla. Kosinski: un LZ con una palabra de 16 bits de
 * banderas (al reves, la de abajo primero; la siguiente se lee nada mas gastar la ultima): 1 = un byte tal cual; 00 + 2 bits + un
 * byte = 2 a 5 bytes de hasta 256 atras; 01 + 2 bytes = 3 a 9 bytes de hasta 8 KB atras, o con un tercer byte: 0 = fin, 1 = nada,
 * n = n+1 bytes. Lo leen y lo hacen estas funciones (deco_md.c al deconstruir y deco.c al volver a montar). */
int md_nem_lee(const uint8_t *d, uint32_t n, uint8_t *o, uint32_t cap, uint32_t *usados, int estricto)
{
    if (n < 4) return -1;
    uint32_t cab = (uint32_t)d[0] << 8 | d[1], tejas = cab & 0x7FFF; int xr = cab >> 15;
    if (!tejas || tejas * 32 > cap) return -1;
    uint16_t tab[256]; dzero(tab, sizeof tab);
    uint32_t p = 2, nent = 0; int pal = -1;
    for (;;) {
        if (p >= n) return -1;
        uint8_t b = d[p++];
        if (b == 0xFF) break;
        if (b & 0x80) { if (estricto && (b & 0x70)) return -1; pal = b & 15; continue; }
        if (pal < 0 || p >= n) return -1;
        uint32_t lar = b & 15, veces = (b >> 4 & 7) + 1, cod = d[p++];
        if (lar < 1 || lar > 8 || cod >> lar) return -1;
        uint32_t s = cod << (8 - lar), k = 1u << (8 - lar);
        if (s + k > 0xFC) return -1;                                     /* 111111 es la salida a los de 7 bits */
        for (uint32_t i = 0; i < k; i++) { if (tab[s + i]) return -1; tab[s + i] = (uint16_t)(0x8000u | lar << 8 | (veces - 1) << 4 | (uint32_t)pal); }
        nent++;
    }
    if (estricto && !nent) return -1;
    uint64_t bit = (uint64_t)p * 8, fin = (uint64_t)n * 8;
    uint32_t total = tejas * 64, hechos = 0, fila = 0, nib = 0, prev = 0, w = 0;
    while (hechos < total) {
        uint32_t v = 0;
        for (int i = 0; i < 8; i++) { uint64_t q = bit + (uint64_t)i; v = v << 1 | (q < fin ? (uint32_t)(d[q >> 3] >> (7 - (q & 7)) & 1) : 0u); }
        uint32_t veces, color;
        if (v >= 0xFC) {
            bit += 6; uint32_t s = 0;
            for (int i = 0; i < 7; i++) { if (bit >= fin) return -1; s = s << 1 | (uint32_t)(d[bit >> 3] >> (7 - (bit & 7)) & 1); bit++; }
            veces = (s >> 4) + 1; color = s & 15;
        } else {
            uint16_t e = tab[v]; if (!e) return -1;
            bit += (uint32_t)(e >> 8 & 15); if (bit > fin) return -1;
            veces = (uint32_t)(e >> 4 & 7) + 1; color = e & 15;
        }
        for (uint32_t i = 0; i < veces && hechos < total; i++) {
            fila = fila << 4 | color; hechos++;
            if (++nib == 8) { if (xr) { prev ^= fila; fila = prev; } o[w] = (uint8_t)(fila >> 24); o[w + 1] = (uint8_t)(fila >> 16); o[w + 2] = (uint8_t)(fila >> 8); o[w + 3] = (uint8_t)fila; w += 4; nib = 0; fila = 0; }
        }
    }
    if (usados) *usados = (uint32_t)((bit + 7) / 8);
    return (int)w;
}
/* las longitudes de un Huffman (a lo sumo 129 simbolos, con pesos) */
static void huff_largos(const uint32_t *peso, uint32_t n, uint8_t *lar)
{
    uint64_t pw[258]; int16_t padre[258]; uint8_t vivo[258]; uint32_t nn = n;
    for (uint32_t i = 0; i < n; i++) { pw[i] = peso[i]; padre[i] = -1; vivo[i] = 1; }
    if (n == 1) { lar[0] = 1; return; }
    for (uint32_t r = 1; r < n; r++) {
        int a = -1, b = -1;
        for (uint32_t i = 0; i < nn; i++) if (vivo[i]) { if (a < 0 || pw[i] < pw[a]) { b = a; a = (int)i; } else if (b < 0 || pw[i] < pw[b]) b = (int)i; }
        pw[nn] = pw[a] + pw[b]; padre[nn] = -1; vivo[nn] = 1; vivo[a] = vivo[b] = 0; padre[a] = padre[b] = (int16_t)nn; nn++;
    }
    for (uint32_t i = 0; i < n; i++) { uint32_t L = 0; for (int k = (int)i; padre[k] >= 0; k = padre[k]) L++; lar[i] = (uint8_t)(L > 255 ? 255 : L); }
}
struct nem_bits { uint8_t *o; uint32_t cap, n; uint32_t acc, nb; int mal; };
static void nb_pon(struct nem_bits *b, uint32_t v, uint32_t nbits)
{
    for (uint32_t i = nbits; i-- > 0; ) {
        b->acc = b->acc << 1 | (v >> i & 1);
        if (++b->nb == 8) { if (b->n < b->cap) b->o[b->n++] = (uint8_t)b->acc; else b->mal = 1; b->acc = 0; b->nb = 0; }
    }
}
static int nem_modo(const uint8_t *in, uint32_t tejas, int xr, uint8_t *o, uint32_t cap)
{
    uint32_t filas = tejas * 8, frec[128]; dzero(frec, sizeof frec);
    /* las tiradas: (color, veces) */
    #define NEM_FILA(i) ((uint32_t)in[(i) * 4] << 24 | (uint32_t)in[(i) * 4 + 1] << 16 | (uint32_t)in[(i) * 4 + 2] << 8 | in[(i) * 4 + 3])
    #define NEM_RECORRE(HAZ) { uint32_t ant = 0, cur = 16, cnt = 0; \
        for (uint32_t f = 0; f < filas; f++) { uint32_t fl = NEM_FILA(f), r = xr ? fl ^ ant : fl; ant = fl; \
            for (int k = 7; k >= 0; k--) { uint32_t c = r >> (k * 4) & 15; \
                if (c == cur && cnt < 8) cnt++; else { if (cnt) { uint32_t sim = cur * 8 + cnt - 1; HAZ } cur = c; cnt = 1; } } } \
        if (cnt) { uint32_t sim = cur * 8 + cnt - 1; HAZ } }
    NEM_RECORRE(frec[sim]++;)
    uint32_t orden[128], ns = 0;
    for (uint32_t s = 0; s < 128; s++) if (frec[s]) orden[ns++] = s;
    for (uint32_t a = 1; a < ns; a++) { uint32_t t = orden[a], b = a; while (b > 0 && frec[orden[b - 1]] < frec[t]) { orden[b] = orden[b - 1]; b--; } orden[b] = t; }
    uint8_t mejor_lar[128]; uint32_t mejor_k = 0; uint64_t mejor = ~0ull;
    for (uint32_t k = 0; k <= ns; k++) {
        uint32_t peso[129]; uint8_t lar[129]; uint32_t resto = 0;
        for (uint32_t i = 0; i < k; i++) peso[i] = frec[orden[i]];
        for (uint32_t i = k; i < ns; i++) resto += frec[orden[i]];
        peso[k] = resto; huff_largos(peso, k + 1, lar);
        if (lar[k] > 6) continue;
        int vale = 1; uint64_t kraft = 0;
        for (uint32_t i = 0; i < k; i++) { if (lar[i] > 8) { vale = 0; break; } kraft += 1u << (8 - lar[i]); }
        if (!vale || kraft > 0xFC) continue;
        uint64_t bits = (uint64_t)resto * 13 + 8 * (2 + 1 + (uint64_t)k * 2 + 16);
        for (uint32_t i = 0; i < k; i++) bits += (uint64_t)frec[orden[i]] * lar[i];
        if (bits < mejor) { mejor = bits; mejor_k = k; for (uint32_t i = 0; i < k; i++) mejor_lar[i] = lar[i]; }
    }
    /* codigos canonicos: de los cortos a los largos, desde 0 (quedan por debajo de 111111) */
    uint32_t idx[128], k = mejor_k; for (uint32_t i = 0; i < k; i++) idx[i] = i;
    for (uint32_t a = 1; a < k; a++) { uint32_t t = idx[a], b = a; while (b > 0 && mejor_lar[idx[b - 1]] > mejor_lar[t]) { idx[b] = idx[b - 1]; b--; } idx[b] = t; }
    int16_t cod_de[128]; uint8_t lar_de[128]; for (int i = 0; i < 128; i++) cod_de[i] = -1;
    uint32_t c = 0, lprev = 0;
    for (uint32_t a = 0; a < k; a++) { uint32_t i = idx[a], L = mejor_lar[i]; if (a) { c++; c <<= (L - lprev); } else c = 0; lprev = L; cod_de[orden[i]] = (int16_t)c; lar_de[orden[i]] = (uint8_t)L; }
    struct nem_bits b; dzero(&b, sizeof b); b.o = o; b.cap = cap;
    if (cap < 3) return -1;
    o[0] = (uint8_t)((xr ? 0x80 : 0) | tejas >> 8); o[1] = (uint8_t)tejas; b.n = 2;
    for (uint32_t pal = 0; pal < 16; pal++) {
        int puesto = 0;
        for (uint32_t s = pal * 8; s < pal * 8 + 8; s++) if (cod_de[s] >= 0) {
            if (!puesto) { if (b.n < cap) o[b.n++] = (uint8_t)(0x80 | pal); puesto = 1; }
            if (b.n + 1 < cap) { o[b.n++] = (uint8_t)((s & 7) << 4 | lar_de[s]); o[b.n++] = (uint8_t)cod_de[s]; } else b.mal = 1;
        }
    }
    if (b.n < cap) o[b.n++] = 0xFF; else b.mal = 1;
    NEM_RECORRE(if (cod_de[sim] >= 0) nb_pon(&b, (uint32_t)cod_de[sim], lar_de[sim]); else { nb_pon(&b, 0x3F, 6); nb_pon(&b, (sim & 7) << 4 | sim >> 3, 7); })
    #undef NEM_RECORRE
    #undef NEM_FILA
    if (b.nb) nb_pon(&b, 0, 8 - b.nb);
    return b.mal ? -1 : (int)b.n;
}
int md_nem_hace(const uint8_t *in, uint32_t tejas, uint8_t *o, uint32_t cap)
{
    if (!tejas || tejas > 0x7FFF) return -1;
    uint8_t *t = (uint8_t *)deco_alloc(cap + 16); if (!t) return -1;
    int a = nem_modo(in, tejas, 0, o, cap), b = nem_modo(in, tejas, 1, t, cap);
    if (b >= 0 && (a < 0 || b < a)) { dmov(o, t, (uint32_t)b); a = b; }
    deco_free(t);
    return a;
}
int md_kos_lee(const uint8_t *d, uint32_t n, uint8_t *o, uint32_t cap, uint32_t *usados)
{
    uint32_t p = 0, w = 0, desc, nb;
    #define KOS_BIT(v) { if (!nb) { if (p + 2 > n) return -1; desc = (uint32_t)d[p] | (uint32_t)d[p + 1] << 8; p += 2; nb = 16; } \
                         v = desc & 1; desc >>= 1; nb--; if (!nb) { if (p + 2 > n) return -1; desc = (uint32_t)d[p] | (uint32_t)d[p + 1] << 8; p += 2; nb = 16; } }
    if (n < 2) return -1;
    desc = (uint32_t)d[0] | (uint32_t)d[1] << 8; p = 2; nb = 16;
    for (;;) {
        uint32_t b; KOS_BIT(b);
        if (b) { if (p >= n || w >= cap) return -1; o[w++] = d[p++]; continue; }
        KOS_BIT(b);
        int32_t dist; uint32_t cnt;
        if (!b) {
            uint32_t b1, b0; KOS_BIT(b1); KOS_BIT(b0);
            if (p >= n) return -1;
            cnt = (b1 << 1 | b0) + 2; dist = 0x100 - d[p++];
        } else {
            if (p + 2 > n) return -1;
            uint32_t lo = d[p], hi = d[p + 1]; p += 2;
            dist = (int32_t)(0x2000 - ((hi & 0xF8) << 5 | lo));
            if (hi & 7) cnt = (hi & 7) + 2;
            else { if (p >= n) return -1; uint32_t x = d[p++]; if (!x) break; if (x == 1) continue; cnt = x + 1; }
        }
        if ((uint32_t)dist > w || w + cnt > cap) return -1;
        for (uint32_t i = 0; i < cnt; i++, w++) o[w] = o[w - (uint32_t)dist];
    }
    #undef KOS_BIT
    if (usados) *usados = p;
    return (int)w;
}
struct kos_esc { uint8_t *o; uint32_t cap, n, dpos, nb; uint32_t desc; int mal; };
static void ke_byte(struct kos_esc *k, uint8_t v) { if (k->n < k->cap) k->o[k->n++] = v; else k->mal = 1; }
static void ke_desc(struct kos_esc *k) { if (k->dpos + 1 < k->cap) { k->o[k->dpos] = (uint8_t)k->desc; k->o[k->dpos + 1] = (uint8_t)(k->desc >> 8); } }
static void ke_bit(struct kos_esc *k, uint32_t b)
{
    k->desc |= (b & 1) << k->nb;
    if (++k->nb == 16) { ke_desc(k); k->dpos = k->n; ke_byte(k, 0); ke_byte(k, 0); k->desc = 0; k->nb = 0; }
}
int md_kos_hace(const uint8_t *in, uint32_t n, uint8_t *o, uint32_t cap)
{
    /* el mejor camino (en bits) de atras adelante: en cada byte, tal cual (9 bits), o una copia de 2 a 256 bytes con la forma mas
     * barata (corta: 12 bits, hasta 5 bytes de hasta 256 atras; larga: 18, hasta 9; con tercer byte: 26) */
    struct kos_esc k; dzero(&k, sizeof k); k.o = o; k.cap = cap;
    ke_byte(&k, 0); ke_byte(&k, 0);
    int32_t *cab = (int32_t *)deco_alloc(65536 * 4), *sig = (int32_t *)deco_alloc((n + 1) * 4);
    uint32_t *coste = (uint32_t *)deco_alloc((n + 1) * 4), *elige = (uint32_t *)deco_alloc((n + 1) * 4), *bestd = (uint32_t *)deco_alloc(257 * 4);
    if (!cab || !sig || !coste || !elige || !bestd) { if (cab) deco_free(cab); if (sig) deco_free(sig); if (coste) deco_free(coste); if (elige) deco_free(elige); if (bestd) deco_free(bestd); return -1; }
    for (int i = 0; i < 65536; i++) cab[i] = -1;
    #define KOS_H(i) ((((uint32_t)in[i] << 8) ^ in[(i) + 1] ^ ((uint32_t)in[(i) + 2] << 5)) & 65535)
    for (uint32_t i = 0; i + 2 < n; i++) { uint32_t h = KOS_H(i); sig[i] = cab[h]; cab[h] = (int32_t)i; }   /* sig: el anterior con el mismo hash */
    coste[n] = 0;
    for (uint32_t i = n; i-- > 0; ) {
        uint32_t mejor = 9 + coste[i + 1], el = 0;                       /* el = largo<<16 | distancia (0: tal cual) */
        uint32_t maxl = 1;
        for (uint32_t l = 0; l <= 256; l++) bestd[l] = 0;
        uint32_t lim = i < 256 ? i : 256;
        for (uint32_t d = 1; d <= lim && maxl < 2; d++) if (i + 1 < n && in[i - d] == in[i] && in[i - d + 1] == in[i + 1]) { bestd[2] = d; maxl = 2; }
        if (i + 2 < n) {
            int vueltas = 48;
            for (int32_t j = sig[i]; j >= 0 && vueltas-- > 0; j = sig[j]) {
                uint32_t d = i - (uint32_t)j; if (d > 0x2000) break;
                uint32_t L = 0; while (i + L < n && L < 256 && in[(uint32_t)j + L] == in[i + L]) L++;
                for (uint32_t l = maxl + 1; l <= L; l++) bestd[l] = d;
                if (L > maxl) maxl = L;
                if (maxl == 256) break;
            }
        }
        for (uint32_t l = 2; l <= maxl; l++) {
            uint32_t d = bestd[l], b;
            if (!d) continue;
            if (l <= 5 && d <= 256) b = 12; else if (l < 3) continue; else if (l <= 9) b = 18; else b = 26;
            if (l <= 5 && d > 256) {                                     /* quiza haya una mas cerca para la corta */
                for (uint32_t q = 1; q <= lim; q++) { uint32_t L = 0; while (L < l && in[i - q + L] == in[i + L]) L++; if (L == l) { d = q; b = 12; break; } }
            }
            if (b + coste[i + l] < mejor) { mejor = b + coste[i + l]; el = l << 16 | d; }
        }
        coste[i] = mejor; elige[i] = el;
    }
    #undef KOS_H
    for (uint32_t i = 0; i < n; ) {
        uint32_t l = elige[i] >> 16, d = elige[i] & 0xFFFF;
        if (!l) { ke_bit(&k, 1); ke_byte(&k, in[i]); i++; continue; }
        if (l <= 5 && d <= 256) { ke_bit(&k, 0); ke_bit(&k, 0); ke_bit(&k, (l - 2) >> 1); ke_bit(&k, (l - 2) & 1); ke_byte(&k, (uint8_t)(0x100 - d)); }
        else {
            uint32_t x = 0x2000 - d;
            ke_bit(&k, 0); ke_bit(&k, 1);
            if (l <= 9) { ke_byte(&k, (uint8_t)x); ke_byte(&k, (uint8_t)((x >> 8) << 3 | (l - 2))); }
            else { ke_byte(&k, (uint8_t)x); ke_byte(&k, (uint8_t)((x >> 8) << 3)); ke_byte(&k, (uint8_t)(l - 1)); }
        }
        i += l;
    }
    ke_bit(&k, 0); ke_bit(&k, 1); ke_byte(&k, 0x00); ke_byte(&k, 0xF0); ke_byte(&k, 0x00);
    ke_desc(&k);
    deco_free(cab); deco_free(sig); deco_free(coste); deco_free(elige); deco_free(bestd);
    return k.mal ? -1 : (int)k.n;
}

/* SOMA_899_DECO_SLZ: SLZ, la compresion de los juegos de Sik (Dragon's Castle, Miniplanets...). 2 bytes con lo que ocupa
 * descomprimido (big endian); despues, de 8 en 8, un byte de banderas (la de mas peso primero): 0 = un byte tal cual; 1 = una copia
 * en 2 bytes: los 12 bits altos son la distancia hacia atras menos 3 (3 a 4098) y los 4 bajos el largo menos 3 (3 a 18). */
int md_slz_lee(const uint8_t *d, uint32_t n, uint8_t *o, uint32_t cap, uint32_t *usados)
{
    if (n < 2) return -1;
    uint32_t tam = (uint32_t)d[0] << 8 | d[1], p = 2, k = 0, quedan = 0; uint8_t tok = 0;
    if (tam > cap) return -1;
    while (k < tam) {
        if (!quedan) { if (p >= n) return -1; tok = d[p++]; quedan = 8; }
        quedan--;
        if (tok & 0x80) {
            if (p + 2 > n) return -1;
            uint32_t v = (uint32_t)d[p] << 8 | d[p + 1]; p += 2;
            uint32_t dist = (v >> 4) + 3, l = (v & 15) + 3;
            if (dist > k || l > tam - k) return -1;
            for (uint32_t i = 0; i < l; i++, k++) o[k] = o[k - dist];
        } else { if (p >= n) return -1; o[k++] = d[p++]; }
        tok = (uint8_t)(tok << 1);
    }
    if (usados) *usados = p;
    return (int)k;
}
int md_slz_hace(const uint8_t *in, uint32_t n, uint8_t *o, uint32_t cap)
{
    if (n > 0xFFFF || cap < 2) return -1;
    /* el mejor camino de atras adelante, en bits: tal cual 9, copia 17 (las banderas van de 8 en 8 en un byte) */
    int32_t *cab = (int32_t *)deco_alloc(65536 * 4), *sig = (int32_t *)deco_alloc((n + 1) * 4);
    uint32_t *coste = (uint32_t *)deco_alloc((n + 1) * 4), *elige = (uint32_t *)deco_alloc((n + 1) * 4);
    if (!cab || !sig || !coste || !elige) { if (cab) deco_free(cab); if (sig) deco_free(sig); if (coste) deco_free(coste); if (elige) deco_free(elige); return -1; }
    for (int i = 0; i < 65536; i++) cab[i] = -1;
    #define SLZ_H(i) ((((uint32_t)in[i] << 8) ^ in[(i) + 1] ^ ((uint32_t)in[(i) + 2] << 5)) & 65535)
    for (uint32_t i = 0; i + 2 < n; i++) { uint32_t h = SLZ_H(i); sig[i] = cab[h]; cab[h] = (int32_t)i; }
    #undef SLZ_H
    coste[n] = 0;
    for (uint32_t i = n; i-- > 0; ) {
        uint32_t mejor = 9 + coste[i + 1], el = 0, maxl = 0, md = 0;
        int vueltas = 4096;
        for (int32_t j = i + 2 < n ? sig[i] : -1; j >= 0 && vueltas-- > 0; j = sig[j]) {
            uint32_t d = i - (uint32_t)j;
            if (d < 3) continue;
            if (d > 4098) break;
            uint32_t L = 0; while (i + L < n && L < 18 && in[(uint32_t)j + L] == in[i + L]) L++;
            if (L > maxl) { maxl = L; md = d; if (L == 18) break; }
        }
        for (uint32_t l = 3; l <= maxl; l++) if (17 + coste[i + l] < mejor) { mejor = 17 + coste[i + l]; el = l << 16 | md; }
        coste[i] = mejor; elige[i] = el;
    }
    uint32_t w = 0, tp = 0, nb = 8; int mal = 0;
    o[w++] = (uint8_t)(n >> 8); o[w++] = (uint8_t)n;
    for (uint32_t i = 0; i < n; ) {
        if (nb == 8) { if (w >= cap) { mal = 1; break; } tp = w; o[w++] = 0; nb = 0; }
        uint32_t l = elige[i] >> 16, d = elige[i] & 0xFFFF;
        if (!l) { if (w >= cap) { mal = 1; break; } o[w++] = in[i]; i++; }
        else {
            if (w + 2 > cap) { mal = 1; break; }
            uint32_t v = (d - 3) << 4 | (l - 3);
            o[tp] |= (uint8_t)(0x80 >> nb); o[w++] = (uint8_t)(v >> 8); o[w++] = (uint8_t)v; i += l;
        }
        nb++;
    }
    deco_free(cab); deco_free(sig); deco_free(coste); deco_free(elige);
    return mal ? -1 : (int)w;
}
