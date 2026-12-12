/* SOMA_715_NEOGEO_CD: ver ngcd.h */
#include <stddef.h>
#include "ngcd.h"

#define EST_MAGIA 0x3144434Eu             /* "NCD1" */
#define LINEAS 264
#define C68_LINEA 768
#define CZ_LINEA 256
#define PRIMERA 16
#define VBL 240
#define TIM_PARADO (-1)
#define RELOJ68 12083200u                 /* 24,1664 MHz / 2 */
#define PILA 0x0010F300u
#define ILEGAL 0x4AFC
#define RTS 0x4E75
#define RTE 0x4E73

/* las variables de la BIOS que miran los juegos */
#define V_MODO      0x10FD80u             /* lo que le pide la BIOS al juego, con el bit 7 */
#define V_MVS       0x10FD82u
#define V_PAIS      0x10FD83u
#define V_PETICION  0x10FDAEu
#define V_MODO_J    0x10FDAFu             /* el juego ya ha entrado */
#define V_JUGADORES 0x10FDB4u
#define V_CUADROS   0x10FCF8u
#define V_P1        0x10FD94u             /* cada jugador: +1 antes, +2 ahora, +3 lo que se acaba de pulsar, +4 con repeticion */
#define V_P2        0x10FD9Au
#define V_START     0x10FDACu
#define V_PISTAS    0x10F570u
#define V_CD_MODO   0x10F6F6u
#define V_CD_PISTA  0x10F64Bu
#define V_CD_BLOQUE 0x10F6EAu
#define BLOQUE_CD   0x00E1FDF0u           /* la orden del Z80 para el CD: $FEF8 de su RAM, vista por la ventana */

static void cero(void *p, uint32_t n) { uint8_t *b = (uint8_t *)p; for (uint32_t i = 0; i < n; i++) b[i] = 0; }
static void cp(void *d, const void *s, uint32_t n) { uint8_t *a = (uint8_t *)d; const uint8_t *b = (const uint8_t *)s; for (uint32_t i = 0; i < n; i++) a[i] = b[i]; }
static char may(char c) { return c >= 'a' && c <= 'z' ? (char)(c - 32) : c; }

/* ================================================================ la ventana de $E00000 y los registros */
enum { A_SPR = 1, A_PCM = 2, A_Z80 = 4, A_FIX = 8 };
static int ventana(const struct ngcd *c) { return c->area & c->bus; }
static uint8_t ven_lee8(struct ngcd *c, uint32_t a)
{
    switch (ventana(c)) {
    case A_SPR: return c->spr[((uint32_t)(c->spr_banco & 3) * 0x100000u + a) & 0x3FFFFFu];
    case A_FIX: return (a & 1) ? c->fix[(a >> 1) & 0x1FFFF] : 0xFF;
    case A_Z80: return (a & 1) ? c->zram[(a >> 1) & 0xFFFF] : 0xFF;
    case A_PCM: return (a & 1) ? c->pcm[((a >> 1) + (uint32_t)(c->pcm_banco & 1) * 0x80000u) & 0xFFFFF] : 0xFF;
    default: return 0xFF;
    }
}
static uint16_t ven_lee16(struct ngcd *c, uint32_t a)
{
    if (ventana(c) == A_SPR) { uint32_t o = ((uint32_t)(c->spr_banco & 3) * 0x100000u + a) & 0x3FFFFEu; return (uint16_t)(c->spr[o] << 8 | c->spr[o + 1]); }
    return ventana(c) ? (uint16_t)(0xFF00 | ven_lee8(c, a | 1)) : 0xFFFF;
}
static void ven_esc8(struct ngcd *c, uint32_t a, uint8_t v)
{
    switch (ventana(c)) {
    case A_SPR: c->spr[((uint32_t)(c->spr_banco & 3) * 0x100000u + a) & 0x3FFFFFu] = v; return;
    case A_FIX: if (a & 1) c->fix[(a >> 1) & 0x1FFFF] = v; return;
    case A_Z80: if (a & 1) c->zram[(a >> 1) & 0xFFFF] = v; return;
    case A_PCM: if (a & 1) c->pcm[((a >> 1) + (uint32_t)(c->pcm_banco & 1) * 0x80000u) & 0xFFFFF] = v; return;
    default: return;
    }
}
static void ven_esc16(struct ngcd *c, uint32_t a, uint16_t v)
{
    if (ventana(c) == A_SPR) { uint32_t o = ((uint32_t)(c->spr_banco & 3) * 0x100000u + a) & 0x3FFFFEu; c->spr[o] = (uint8_t)(v >> 8); c->spr[o + 1] = (uint8_t)v; return; }
    ven_esc8(c, a | 1, (uint8_t)v);
}
static void z80_arranca(struct ngcd *c)
{
    c->z80_on = 1;
    z80_reinicia(&c->ng.z);
    ng_son_reinicia(&c->ng.son);
    ng_son_pon_salida(&c->ng.son, c->frec);
}
static void dma(struct ngcd *c);
static uint16_t reg_lee16(struct ngcd *c, uint32_t a)
{
    switch (a) {
    case 0x0004: return c->mask2;
    case 0x011C: return (uint16_t)((~(unsigned)c->pais & 7u) << 8 | 0x1000u);   /* la nacionalidad y la bandeja cerrada */
    default: return 0;
    }
}
static void reg_esc8(struct ngcd *c, uint32_t a, uint8_t v)
{
    switch (a) {
    case 0x0061: if (v == 0x40) dma(c); else if (!v) { c->dma_fte = c->dma_dst = c->dma_largo = 0; c->dma_patron = 0; cero(c->dma_conf, sizeof c->dma_conf); } return;
    case 0x0105: c->area = v == 0 ? A_SPR : v == 1 ? A_PCM : v == 4 ? A_Z80 : v == 5 ? A_FIX : 0; return;
    case 0x0111: c->spr_off = v != 0; return;
    case 0x0115: c->fix_off = v != 0; return;
    case 0x0119: c->vid_on = v != 0; return;
    case 0x0121: c->bus |= A_SPR; return;
    case 0x0123: c->bus |= A_PCM; return;
    case 0x0127: c->bus |= A_Z80; return;
    case 0x0129: c->bus |= A_FIX; return;
    case 0x0141: c->bus &= (uint8_t)~A_SPR; return;
    case 0x0143: c->bus &= (uint8_t)~A_PCM; return;
    case 0x0147: c->bus &= (uint8_t)~A_Z80; return;
    case 0x0149: c->bus &= (uint8_t)~A_FIX; return;
    case 0x0183: if (!v) c->z80_on = 0; else z80_arranca(c); return;
    case 0x01A1: c->spr_banco = v; return;
    case 0x01A3: c->pcm_banco = v; return;
    default: return;                                                  /* el CD (lo hace la BIOS), el perro guardian... */
    }
}
static void reg_esc16(struct ngcd *c, uint32_t a, uint16_t v)
{
    switch (a) {
    case 0x0002: c->mask1 = v; return;
    case 0x0004: c->mask2 = v; return;
    case 0x0064: c->dma_dst = (c->dma_dst & 0xFFFF) | (uint32_t)v << 16; return;
    case 0x0066: c->dma_dst = (c->dma_dst & 0xFFFF0000u) | v; return;
    case 0x0068: c->dma_fte = (c->dma_fte & 0xFFFF) | (uint32_t)v << 16; return;
    case 0x006A: c->dma_fte = (c->dma_fte & 0xFFFF0000u) | v; return;
    case 0x006C: c->dma_patron = v; return;
    case 0x0070: c->dma_largo = (c->dma_largo & 0xFFFF) | (uint32_t)v << 16; return;
    case 0x0072: c->dma_largo = (c->dma_largo & 0xFFFF0000u) | v; return;
    default:
        if (a >= 0x007E && a <= 0x008E && !(a & 1)) { c->dma_conf[(a - 0x7E) >> 1] = v; return; }
        reg_esc8(c, a | 1, (uint8_t)v);
        return;
    }
}

/* ================================================================ el bus del 68000 */
static uint16_t bios16(const struct ngcd *c, uint32_t a) { a &= NGCD_BIOS_TAM - 2; return (uint16_t)(c->bios[a] << 8 | c->bios[a + 1]); }
uint16_t ngcd_lee16(struct ngcd *c, uint32_t a)
{
    a &= 0xFFFFFE;
    switch (a >> 20) {
    case 0x0: case 0x1:
        if (a < 0x80 && !c->ng.vec_cart) return bios16(c, a);
        return (uint16_t)(c->prg[a] << 8 | c->prg[a + 1]);
    case 0x3: case 0x4: return ng_lee16(&c->ng, a);
    case 0x8: return (uint16_t)(0xFF00 | c->copia[(a >> 1) & 0x1FFF]);
    case 0xC: return bios16(c, a);
    case 0xE: return ven_lee16(c, a & 0xFFFFF);
    case 0xF: return a >= 0xFF0000 ? reg_lee16(c, a & 0xFFFF) : 0xFFFF;
    default: return 0xFFFF;
    }
}
uint8_t ngcd_lee8(struct ngcd *c, uint32_t a)
{
    a &= 0xFFFFFF;
    switch (a >> 20) {
    case 0x0: case 0x1:
        if (a < 0x80 && !c->ng.vec_cart) return c->bios[a];
        return c->prg[a];
    case 0x8: return (a & 1) ? c->copia[(a >> 1) & 0x1FFF] : 0xFF;
    case 0xC: return c->bios[a & (NGCD_BIOS_TAM - 1)];
    case 0xE: return ven_lee8(c, a & 0xFFFFF);
    case 0xF: return 0;
    default: { uint16_t v = ngcd_lee16(c, a); return (a & 1) ? (uint8_t)v : (uint8_t)(v >> 8); }
    }
}
void ngcd_esc16(struct ngcd *c, uint32_t a, uint16_t v)
{
    a &= 0xFFFFFE;
    switch (a >> 20) {
    case 0x0: case 0x1: c->prg[a] = (uint8_t)(v >> 8); c->prg[a + 1] = (uint8_t)v; return;
    case 0x3: case 0x4: ng_esc16(&c->ng, a, v); return;
    case 0x8: c->copia[(a >> 1) & 0x1FFF] = (uint8_t)v; c->copia_sucia = 1; return;
    case 0xE: ven_esc16(c, a & 0xFFFFF, v); return;
    case 0xF: if (a >= 0xFF0000) reg_esc16(c, a & 0xFFFF, v); return;
    default: return;
    }
}
void ngcd_esc8(struct ngcd *c, uint32_t a, uint8_t v)
{
    a &= 0xFFFFFF;
    switch (a >> 20) {
    case 0x0: case 0x1: c->prg[a] = v; return;
    case 0x3: case 0x4: ng_esc8(&c->ng, a, v); return;
    case 0x8: if (a & 1) { c->copia[(a >> 1) & 0x1FFF] = v; c->copia_sucia = 1; } return;
    case 0xE: ven_esc8(c, a & 0xFFFFF, v); return;
    case 0xF: if (a >= 0xFF0000) reg_esc8(c, a & 0xFFFF, v); return;
    default: return;
    }
}
static uint32_t lee32(struct ngcd *c, uint32_t a) { return (uint32_t)ngcd_lee16(c, a) << 16 | ngcd_lee16(c, a + 2); }
static void esc32(struct ngcd *c, uint32_t a, uint32_t v) { ngcd_esc16(c, a, (uint16_t)(v >> 16)); ngcd_esc16(c, a + 2, (uint16_t)v); }
static uint8_t *ram(struct ngcd *c, uint32_t a) { return &c->prg[a & 0x1FFFFF]; }

/* la DMA del CD: las operaciones que usan los juegos (las de copiar del bufer del CD, las hace la BIOS) */
static void dma(struct ngcd *c)
{
    uint32_t n = c->dma_largo > 0x200000u ? 0x200000u : c->dma_largo;
    uint32_t f = c->dma_dst & 0xFFFFFE, d = c->dma_fte & 0xFFFFFE;     /* al copiar, el origen va en el registro de destino */
    switch (c->dma_conf[0]) {
    case 0xFE3D: case 0xFE6D:                                          /* copiar palabras */
        for (uint32_t i = 0; i < n; i++, f += 2, d += 2) ngcd_esc16(c, d, ngcd_lee16(c, f));
        break;
    case 0xE2DD: case 0xF2DD:                                          /* copiar a bytes impares */
        for (uint32_t i = 0; i < n; i++, f += 2) { uint16_t v = ngcd_lee16(c, f); ngcd_esc16(c, d, (uint16_t)(v >> 8 | v << 8)); ngcd_esc16(c, d + 2, v); d += 4; }
        break;
    case 0xFEF5:                                                       /* llenar con la direccion */
        d = f;
        for (uint32_t i = 0; i < n; i++) { ngcd_esc16(c, d, (uint16_t)(f >> 16)); ngcd_esc16(c, d + 2, (uint16_t)f); d += 4; f += 4; }
        break;
    case 0xFFCD: case 0xFFDD:                                          /* llenar con el patron */
        for (uint32_t i = 0; i < n; i++, f += 2) ngcd_esc16(c, f, c->dma_patron);
        break;
    case 0xCFFD:                                                       /* llenar bytes impares con la direccion */
        d = f;
        for (uint32_t i = 0; i < n; i++) {
            ngcd_esc16(c, d, (uint16_t)(f >> 24)); ngcd_esc16(c, d + 2, (uint16_t)(f >> 16)); ngcd_esc16(c, d + 4, (uint16_t)(f >> 8)); ngcd_esc16(c, d + 6, (uint16_t)f);
            d += 8; f += 8;
        }
        break;
    default: break;
    }
}

/* ================================================================ enganches */
static uint8_t c_lee8(void *x, uint32_t a) { return ngcd_lee8((struct ngcd *)x, a); }
static uint16_t c_lee16(void *x, uint32_t a) { return ngcd_lee16((struct ngcd *)x, a); }
static void c_esc8(void *x, uint32_t a, uint8_t v) { ngcd_esc8((struct ngcd *)x, a, v); }
static void c_esc16(void *x, uint32_t a, uint16_t v) { ngcd_esc16((struct ngcd *)x, a, v); }
/* el Z80 lee con el contexto de la Neo Geo (sus puertos son los de ng.c): la RAM, por la estructura que la contiene */
static uint8_t z_lee_ng(void *x, uint16_t a) { return ((struct ngcd *)(void *)((uint8_t *)x - offsetof(struct ngcd, ng)))->zram[a]; }
static void z_esc_ng(void *x, uint16_t a, uint8_t v) { ((struct ngcd *)(void *)((uint8_t *)x - offsetof(struct ngcd, ng)))->zram[a] = v; }
static void enlaza(struct ngcd *c)
{
    struct ng *n = &c->ng;
    ng_enlaza(n);                                                      /* los puertos del Z80 (ordenes, YM2610) son los de la Neo Geo */
    n->cpu.ctx = c; n->cpu.lee8 = c_lee8; n->cpu.lee16 = c_lee16; n->cpu.esc8 = c_esc8; n->cpu.esc16 = c_esc16;
    n->z.lee = z_lee_ng; n->z.esc = z_esc_ng; n->z.ctx = n;            /* el Z80: 64 KB de RAM, sin bancos */
    n->c = c->spr; n->c_tam = sizeof c->spr; n->c_cd = 1;
    n->s = c->fix; n->s_tam = sizeof c->fix;
    n->v.a = c->pcm; n->v.a_tam = sizeof c->pcm; n->v.b = c->pcm; n->v.b_tam = sizeof c->pcm;
}

/* ================================================================ la BIOS de SOMA */
static void pon16(uint8_t *r, uint32_t a, uint16_t v) { a -= NGCD_BIOS; r[a] = (uint8_t)(v >> 8); r[a + 1] = (uint8_t)v; }
static void pon32r(uint8_t *r, uint32_t a, uint32_t v) { pon16(r, a, (uint16_t)(v >> 16)); pon16(r, a + 2, (uint16_t)v); }
static void entrada(uint8_t *r, uint32_t a, uint16_t fin) { pon16(r, a, ILEGAL); pon16(r, a + 2, fin); }
static const uint16_t SENO[65] = {                                     /* seno de 0 a 90 grados en 1/256 de vuelta, 0x10000 = 1 */
    0x0000, 0x0648, 0x0C90, 0x12D5, 0x1918, 0x1F56, 0x2590, 0x2BC4, 0x31F1, 0x3817, 0x3E34, 0x4447, 0x4A50, 0x504D, 0x563E, 0x5C22,
    0x61F8, 0x67BE, 0x6D74, 0x731A, 0x78AD, 0x7E2F, 0x839C, 0x88F6, 0x8E3A, 0x9368, 0x9880, 0x9D80, 0xA268, 0xA736, 0xABEB, 0xB086,
    0xB505, 0xB968, 0xBDAF, 0xC1D8, 0xC5E4, 0xC9D1, 0xCD9F, 0xD14D, 0xD4DB, 0xD848, 0xDB94, 0xDEBE, 0xE1C6, 0xE4AA, 0xE76C, 0xEA0A,
    0xEC83, 0xEED9, 0xF109, 0xF314, 0xF4FA, 0xF6BA, 0xF854, 0xF9C8, 0xFB15, 0xFC3B, 0xFD3B, 0xFE13, 0xFEC4, 0xFF4E, 0xFFB1, 0xFFEC, 0x0001 };
static void arma_bios(uint8_t *r)
{
    for (uint32_t i = 0; i < NGCD_BIOS_TAM; i += 2) { r[i] = ILEGAL >> 8; r[i + 1] = ILEGAL & 0xFF; }   /* lo que no es nada, se para */
    pon32r(r, NGCD_BIOS, PILA); pon32r(r, NGCD_BIOS + 4, NB_ARRANQUE);
    for (uint32_t v = 2; v < 64; v++) pon32r(r, NGCD_BIOS + v * 4, NB_NADA);
    pon32r(r, NGCD_BIOS + 0x64, NB_VBL);
    entrada(r, NB_ARRANQUE, RTS); entrada(r, NB_VBL, RTE); entrada(r, NB_NADA, RTE); entrada(r, NB_VUELTA, RTS);
    pon16(r, NB_PARADA, 0x60FE); pon16(r, NB_ESPERA, 0x60FE);         /* BRA.S a si misma */
    static const uint32_t RTS_[] = { NB_RETORNO, NB_ES, NB_CUADRO, NB_CREDITO, NB_LEE_RELOJ, NB_PON_RELOJ, NB_TARJETA, NB_TARJETA_ERR, NB_COMO, NB_SUMA,
                                     NB_BORRA_TEXTO, NB_BORRA_SPR, NB_CD_Q2, NB_SUBE, NB_LEE_ARCH, NB_LEE_ARCH2, NB_PISTA, NB_CD_Q1, NB_SONIDO };
    for (unsigned i = 0; i < sizeof RTS_ / sizeof RTS_[0]; i++) entrada(r, RTS_[i], RTS);
    entrada(r, NB_INT1, RTE); entrada(r, NB_INT2, RTE);
    entrada(r, NB_EXC, RTS);
    for (uint32_t i = 1; i < 8; i++) entrada(r, NB_EXC + i * 6, RTE);
    entrada(r, NB_CD_IRQ54, RTE); entrada(r, NB_CD_IRQ58, RTE); entrada(r, NB_CD_IRQ5C, RTE); entrada(r, NB_CD_IRQ60, RTE);
    for (uint32_t i = 0; i < 5; i++) entrada(r, NB_TRAP + i * 6, RTE);
    /* la tabla del seno ($C04000), que los juegos leen de la ROM: 256 palabras, la del cuarto de vuelta y sus espejos (con las dos
     * erratas de la de verdad: los juegos leen lo que siempre han leido) */
    for (uint32_t k = 0; k < 256; k++) {
        uint32_t m = k & 127; if (m > 64) m = 128 - m;
        uint16_t v = SENO[m];
        if ((k & 127) == 94) v = 0xBDFA;
        if ((k & 127) == 110) v = 0x67D4;
        pon16(r, NB_SENO + k * 2, v);
    }
    /* la tabla de numeros al azar ($C04200): los 256 valores, una vez cada uno, barajados (el orden es el de SOMA) */
    uint8_t *t = r + (NB_AZAR - NGCD_BIOS); uint32_t e = 0x2545F491u;
    for (uint32_t i = 0; i < 256; i++) t[i] = (uint8_t)i;
    for (uint32_t i = 255; i > 0; i--) { e ^= e << 13; e ^= e >> 17; e ^= e << 5; uint32_t j = e % (i + 1); uint8_t x = t[i]; t[i] = t[j]; t[j] = x; }
}

/* ---------------------------------------------------------------- cargar archivos del disco */
static int busca(struct ngcd *c, const char *nombre, uint32_t *lba, uint32_t *tam) { return disco_busca(&c->disco, nombre, lba, tam); }
static uint32_t lee_archivo(struct ngcd *c, uint32_t lba, uint32_t tam, uint8_t *dst, uint32_t cap, uint32_t off)
{
    /* copia tam bytes del archivo a dst (un anillo de cap bytes, desde off) */
    uint32_t hecho = 0;
    while (hecho < tam) {
        const uint8_t *s = disco_datos(&c->disco, lba + hecho / 2048u);
        if (!s) return hecho;
        uint32_t i = hecho % 2048u, k = 2048u - i; if (k > tam - hecho) k = tam - hecho;
        for (uint32_t j = 0; j < k; j++) dst[(off + hecho + j) & (cap - 1)] = s[i + j];
        hecho += k;
    }
    return hecho;
}
static uint8_t byte_archivo(struct ngcd *c, uint32_t lba, uint32_t i)
{
    const uint8_t *s = disco_datos(&c->disco, lba + i / 2048u);
    return s ? s[i % 2048u] : 0;
}
static void pon_driver(struct ngcd *c, uint32_t donde, uint32_t ini, uint32_t fin)   /* una muestra en la tabla del programa del Z80 */
{
    if (fin) fin--;
    if (donde + 3 >= sizeof c->zram) return;
    c->zram[donde] = (uint8_t)ini; c->zram[donde + 1] = (uint8_t)(ini >> 8); c->zram[donde + 2] = (uint8_t)fin; c->zram[donde + 3] = (uint8_t)(fin >> 8);
}
int ngcd_carga_archivo(struct ngcd *c, const char *nombre, uint32_t banco, uint32_t off)
{
    uint32_t lba, tam;
    if (busca(c, nombre, &lba, &tam)) return -1;
    char ext[4] = { 0, 0, 0, 0 }; int k = -1;
    for (int i = 0; nombre[i] && nombre[i] != ';'; i++) if (nombre[i] == '.') k = i;
    for (int i = 0; k >= 0 && i < 3 && nombre[k + 1 + i] && nombre[k + 1 + i] != ';'; i++) ext[i] = may(nombre[k + 1 + i]);
    uint8_t *dst = 0; uint32_t cap = 0;
    if (ext[0] == 'P' && ext[1] == 'R' && ext[2] == 'G') { dst = c->prg; cap = sizeof c->prg; }
    else if (ext[0] == 'F' && ext[1] == 'I' && ext[2] == 'X') { dst = c->fix; cap = sizeof c->fix; }
    else if (ext[0] == 'S' && ext[1] == 'P' && ext[2] == 'R') { dst = c->spr; cap = sizeof c->spr; off += banco * 0x100000u; }
    else if (ext[0] == 'Z' && ext[1] == '8' && ext[2] == '0') { dst = c->zram; cap = sizeof c->zram; }
    else if (ext[0] == 'P' && ext[1] == 'C' && ext[2] == 'M') { dst = c->pcm; cap = sizeof c->pcm; off = (off >> 1) + (banco & 1) * 0x80000u; }
    else if (ext[0] == 'P' && ext[1] == 'A' && ext[2] == 'T') {
        /* no es una paleta: le dice al programa del Z80 donde quedaron las muestras del .PCM que va con el. Cada registro (10 bytes):
         * donde, principio y fin, y otro principio y fin (si no son cero) 5 bytes mas alla; en bytes del archivo (dos por muestra) */
        uint32_t base = (((banco & 1) * 0x80000u) + (off >> 1)) >> 8;
        for (uint32_t i = 0; i + 10 <= tam && i < 0x10000; i += 10) {
            uint32_t donde = (uint32_t)byte_archivo(c, lba, i) << 8 | byte_archivo(c, lba, i + 1);
            if (!donde || donde == 0xFFFF) continue;
            for (int m = 0; m < 2; m++) {
                uint32_t f = i + 2 + (uint32_t)m * 4;
                uint32_t ini = (uint32_t)byte_archivo(c, lba, f) << 8 | byte_archivo(c, lba, f + 1);
                uint32_t fin = (uint32_t)byte_archivo(c, lba, f + 2) << 8 | byte_archivo(c, lba, f + 3);
                if (m && !ini && !fin) break;
                pon_driver(c, donde + (uint32_t)m * 5, base + (ini >> 1), base + (fin >> 1));
            }
        }
        c->latido = 30;
        return 0;
    } else return 0;                                                  /* otro: no va a ninguna memoria */
    if (tam > cap) return -1;
    off &= cap - 1;                                                    /* un banco de mas da la vuelta, como el registro de 2 bits */
    if (lee_archivo(c, lba, tam, dst, cap, off) != tam) return -1;
    c->ocupado += (int)(((tam + 2047u) / 2048u) * 60u / 75u) + 1;      /* lo que tardaria el lector (75 sectores por segundo) */
    if (c->ocupado > 90) c->ocupado = 90;
    c->latido = 30;
    return 0;
}
static int lee_ipl(struct ngcd *c, int carga)                          /* IPL.TXT: NOMBRE,banco,desplazamiento (en hexadecimal) */
{
    uint32_t lba, tam;
    if (busca(c, "IPL.TXT", &lba, &tam) || !tam || tam > 0x10000) return -1;
    char lin[64]; int k = 0, n = 0;
    for (uint32_t i = 0; i <= tam; i++) {
        char ch = i < tam ? (char)byte_archivo(c, lba, i) : '\n';
        if (ch != '\n' && ch != '\r' && ch != 0x1A) { if (k < (int)sizeof lin - 1) lin[k++] = ch; continue; }
        lin[k] = 0;
        if (k) {
            int c1 = -1, c2 = -1;
            for (int j = 0; j < k; j++) if (lin[j] == ',') { if (c1 < 0) c1 = j; else if (c2 < 0) c2 = j; }
            if (c1 > 0 && c2 > c1) {
                uint32_t banco = 0, off = 0;
                for (int j = c1 + 1; j < c2; j++) if (lin[j] >= '0' && lin[j] <= '9') banco = banco * 10 + (uint32_t)(lin[j] - '0');
                for (int j = c2 + 1; j < k; j++) {
                    char h = may(lin[j]);
                    if (h >= '0' && h <= '9') off = off << 4 | (uint32_t)(h - '0');
                    else if (h >= 'A' && h <= 'F') off = off << 4 | (uint32_t)(h - 'A' + 10);
                }
                int e = c1; while (e > 0 && lin[e - 1] == ' ') e--;
                lin[e] = 0;
                if (carga && ngcd_carga_archivo(c, lin, banco, off)) return -1;
                n++;
            }
        }
        k = 0;
    }
    return n ? 0 : -1;
}
/* los archivos que pide un juego al cambiar de pantalla: nombre, 0, banco, (par) destino de 32 bits */
static void lee_lista(struct ngcd *c, uint32_t a)
{
    uint32_t v = lee32(c, 0x68);                                       /* la BIOS aparca aqui el vector del nivel 2 mientras lee */
    esc32(c, 0x10F6EE, v);
    for (int g = 0; g < 64 && ngcd_lee8(c, a); g++) {
        char nom[33]; int k = 0;
        for (int i = 0; i < 32; i++) { char ch = (char)ngcd_lee8(c, a++); if (!ch) break; nom[k++] = may(ch); }
        if (k == 32) while (ngcd_lee8(c, a)) a++;
        nom[k] = 0;
        uint32_t banco = ngcd_lee8(c, a++);
        a = (a + 1) & ~1u;
        uint32_t off = lee32(c, a); a += 4;
        if (!k) break;
        ngcd_carga_archivo(c, nom, banco, off);
    }
}

/* ---------------------------------------------------------------- las variables de la BIOS */
static uint8_t bcd(uint32_t v) { return (uint8_t)((v / 10) << 4 | (v % 10)); }
static void pon_tiempo(uint8_t *p, uint32_t lba) { uint32_t s = (lba + 150) / 75; p[0] = bcd(s / 60); p[1] = bcd(s % 60); }
static void tabla_pistas(struct ngcd *c)
{
    uint32_t alta = 0;
    for (int i = 0; i < c->disco.n; i++) {
        uint32_t t = c->disco.p[i].num;
        if (!t || t > 98) continue;
        pon_tiempo(ram(c, V_PISTAS + t * 2), c->disco.p[i].lba);
        if (t > alta) alta = t;
    }
    if (alta) {
        pon_tiempo(ram(c, V_PISTAS + (alta + 1) * 2), c->disco.fin);
        pon_tiempo(ram(c, 0x10F642), c->disco.fin);
        *ram(c, 0x10F64A) = bcd(alta);
    }
}
static void prepara_ram(struct ngcd *c)
{
    cero(ram(c, 0x10F300), 0xD00);
    *ram(c, 0x10F6D9) = 1; *ram(c, 0x10F781) = 1; *ram(c, 0x10F785) = 0x49; *ram(c, 0x10FD81) = 2;
    esc32(c, V_CD_BLOQUE, BLOQUE_CD);
    *ram(c, V_CD_MODO) = 0xFF;                                         /* el CD, parado y escuchando */
    *ram(c, V_MVS) = 0; *ram(c, V_PAIS) = (uint8_t)c->pais; *ram(c, V_MODO) = 0;
    /* los ajustes del juego para su pais: la cabecera ($116) apunta a su tabla; de alli, 6 bytes tal cual y 10 de nibble alto */
    uint32_t src = lee32(c, 0x116 + (uint32_t)c->pais * 4) + 0x10;
    for (uint32_t k = 0; k < 6; k++) *ram(c, 0x10FD84 + k) = ngcd_lee8(c, src + k);
    for (uint32_t k = 0; k < 10; k++) *ram(c, 0x10FD8A + k) = (uint8_t)(ngcd_lee8(c, src + 6 + k) >> 4);
    /* constantes que la BIOS deja en su zona de trabajo y que algunos juegos leen */
    static const uint16_t K[][2] = { { 0x04, 0x80 }, { 0x0E, 0x01 }, { 0x0F, 0x0F }, { 0x10, 0x14 }, { 0x12, 0x18 }, { 0x14, 0x1A }, { 0x16, 0x1C },
        { 0x1F, 0x20 }, { 0xBB, 0x01 }, { 0xBD, 0x02 }, { 0xBE, 0x01 }, { 0xDF, 0x02 }, { 0xE1, 0x0A } };
    for (unsigned i = 0; i < sizeof K / sizeof K[0]; i++) *ram(c, 0x10FE00u + K[i][0]) = (uint8_t)K[i][1];
    esc32(c, 0x10FEC0, 0x00C0A2A4); esc32(c, 0x10FEC6, 0x0010FECA);
    c->z80_on = 0;
    c->vid_on = 1; c->spr_off = 0; c->fix_off = 0;
    c->mask1 = 0x50; c->mask2 = 0x330;                                 /* la VBL y la interrupcion de linea, abiertas */
}
static uint8_t pulsados(const struct ngcd *c, int j)
{
    uint16_t b = c->ng.mandos[j]; uint8_t v = 0;
    if (b & NG_ARRIBA) v |= 1;
    if (b & NG_ABAJO) v |= 2;
    if (b & NG_IZQ) v |= 4;
    if (b & NG_DCHA) v |= 8;
    if (b & NG_A) v |= 16;
    if (b & NG_B) v |= 32;
    if (b & NG_C) v |= 64;
    if (b & NG_D) v |= 128;
    return v;
}
static void lee_mandos(struct ngcd *c)
{
    uint8_t p[2] = { pulsados(c, 0), pulsados(c, 1) };
    uint8_t st = 0;
    if (c->ng.mandos[0] & NG_START) st |= 1;
    if (c->ng.mandos[0] & NG_SELECT) st |= 2;
    if (c->ng.mandos[1] & NG_START) st |= 4;
    if (c->ng.mandos[1] & NG_SELECT) st |= 8;
    for (int j = 0; j < 2; j++) {
        uint8_t *b = ram(c, j ? V_P2 : V_P1);
        b[1] = c->ult[j]; b[2] = p[j]; b[3] = (uint8_t)(p[j] & ~c->ult[j]);
        if (p[j] != c->ult[j]) { b[4] = p[j]; c->rep_t[j] = 16; }         /* con repeticion: al cambiar, a los 16 cuadros y luego cada 8 */
        else if (c->rep_t[j]) { c->rep_t[j]--; b[4] = 0; }
        else { c->rep_t[j] = 8; b[4] = p[j]; }
        b[5] = c->rep_t[j];
        c->ult[j] = p[j];
    }
    uint8_t cambio = (uint8_t)(st & ~c->ult[2]);
    c->inicio |= cambio;
    *ram(c, V_START) = st; *ram(c, V_START + 1) = cambio;
    c->ult[2] = st;
}
static void llama_juego(struct ngcd *c, uint8_t pet)                  /* 0: que se prepare; 2: que juegue */
{
    if (pet == 2) z80_arranca(c);                                       /* el Z80, con su programa ya cargado */
    c->inicio = 0;
    *ram(c, V_MODO) = (uint8_t)(pet | 0x80);
    if (pet == 2) {
        *ram(c, V_MODO_J) = 1; *ram(c, 0x10FEE1) = 0x0A; *ram(c, 0x10F675) = 1;
        cero(ram(c, 0x10FDB6), 8);
    }
    *ram(c, V_PETICION) = pet;
    esc32(c, PILA, NB_VUELTA);                                         /* por si vuelve con RTS */
    m68k_pon_sr(&c->ng.cpu, 0x2700);
    c->ng.cpu.a[7] = PILA;
    c->ng.cpu.pc = 0x122;
}

/* ---------------------------------------------------------------- el CD de audio */
static int pista_idx(const struct ngcd *c, uint8_t t_bcd)
{
    uint32_t t = (uint32_t)(t_bcd >> 4) * 10u + (t_bcd & 15u);
    for (int i = 0; i < c->disco.n; i++) if (c->disco.p[i].num == t) return i;
    return -1;
}
static void cd_pide(struct ngcd *c, uint8_t modo, uint8_t pista, int bloque)
{
    *ram(c, V_CD_MODO) = modo;
    if (!(modo & 2)) { *ram(c, V_CD_PISTA) = pista; *ram(c, 0x10F6F8) = pista; *ram(c, 0x10F6F7) = modo; }
    else {
        pista = *ram(c, V_CD_PISTA);                                   /* el bit 1: la pista que ya estaba */
        if (!(modo & 4)) { c->sonando = 0; return; }                    /* parar */
    }
    if (!pista) return;
    int i = pista_idx(c, pista);
    if (i < 0 || c->disco.p[i].tipo != DP_AUDIO) return;
    uint32_t ini = c->disco.p[i].lba, fin = ini + c->disco.p[i].sectores;
    if (c->sonando && c->cd_lba >= ini && c->cd_lba < fin) { c->bucle = bloque; return; }   /* la misma: sigue */
    c->sonando = 1; c->bucle = bloque; c->cd_lba = ini; c->cd_hasta = fin; c->cd_m = 0;
}
static void cd_bloque(struct ngcd *c)                                   /* lo que pide el programa del Z80 en su RAM */
{
    uint32_t p = lee32(c, V_CD_BLOQUE);
    if (p < 0xE00000 || p > 0xEFFFFF) return;
    uint32_t a = (p >> 1) & 0xFFFF;
    if (a + 1 >= sizeof c->zram) return;
    uint8_t orden = c->zram[a], pista = c->zram[a + 1];
    if (orden == 0xFF || (!orden && !pista) || (!(orden & 2) && !pista)) return;
    c->zram[a] = 0; c->zram[a + 1] = 0;
    orden &= 0x7F;
    if (orden <= 7) cd_pide(c, orden, pista, 1);
}
static void cd_cuadro(struct ngcd *c)                                   /* las muestras del CD de este cuadro (44100 Hz) */
{
    c->cd_acum += 44100ull * (uint64_t)(LINEAS * C68_LINEA);
    int n = (int)(c->cd_acum / RELOJ68);
    c->cd_acum -= (uint64_t)n * RELOJ68;
    if (n > NGCD_CDDA_MAX) n = NGCD_CDDA_MAX;
    c->cdda_n = n;
    for (int i = 0; i < n; i++) {
        int16_t l = 0, r = 0;
        if (c->sonando) {
            if (c->cd_lba >= c->cd_hasta) {
                int k = disco_pista(&c->disco, c->cd_hasta ? c->cd_hasta - 1 : 0);
                if (c->bucle && k >= 0) { c->cd_lba = c->disco.p[k].lba; c->cd_m = 0; } else c->sonando = 0;
            }
            const uint8_t *s = c->sonando ? disco_audio(&c->disco, c->cd_lba) : 0;
            if (s) { l = (int16_t)(s[c->cd_m * 4] | s[c->cd_m * 4 + 1] << 8); r = (int16_t)(s[c->cd_m * 4 + 2] | s[c->cd_m * 4 + 3] << 8); }
            if (c->sonando && ++c->cd_m == 588) { c->cd_m = 0; c->cd_lba++; }
        }
        c->cdda[i * 2] = l; c->cdda[i * 2 + 1] = r;
    }
}

/* ---------------------------------------------------------------- las entradas */
static void sube(struct ngcd *c)                                         /* NB_SUBE: copia lo que el juego dejo preparado */
{
    uint8_t tipo = *ram(c, 0x10FEDA) & 15, banco = *ram(c, 0x10FEDB);
    uint32_t f = lee32(c, 0x10FEF8), d = lee32(c, 0x10FEF4), n = lee32(c, 0x10FEFC);
    if (n > 0x400000) n = 0x400000;
    if (tipo == 0) {                                                     /* RAM del programa */
        for (uint32_t i = 0; i + 1 < n; i += 2) ngcd_esc16(c, d + i, ngcd_lee16(c, f + i));
        esc32(c, 0x10FEF8, f + n); esc32(c, 0x10FEF4, d + n); esc32(c, 0x10FEFC, 0);
        return;
    }
    if (tipo == 5) {                                                     /* el mapa de muestras del programa del Z80 (como los .PAT) */
        uint32_t base = (((uint32_t)(banco & 1) << 20) | (d & 0xFFFFF)) >> 8;
        for (uint32_t i = 0; i < 256 * 10; i += 10) {
            uint32_t donde = ngcd_lee16(c, f + i);
            if (!donde || donde == 0xFFFF) break;
            for (int m = 0; m < 2; m++) {
                uint32_t q = f + i + 2 + (uint32_t)m * 4, ini = ngcd_lee16(c, q), fin = ngcd_lee16(c, q + 2);
                if (m && !ini && !fin) break;
                pon_driver(c, donde + (uint32_t)m * 5, (ini + base) >> 1, (fin + base) >> 1);
            }
        }
        esc32(c, 0x10FEFC, 0);
        return;
    }
    if (tipo == 1 || tipo == 3 || tipo == 4) {                          /* capa fija, Z80, muestras: un byte por posicion */
        for (uint32_t i = 0; i < n; i++) {
            uint32_t a = (d >> 1) + i; uint8_t v = ngcd_lee8(c, f + i);
            if (tipo == 1) c->fix[a & 0x1FFFF] = v;
            else if (tipo == 3) { if (a < sizeof c->zram) c->zram[a] = v; }
            else c->pcm[(a + (uint32_t)(banco & 1) * 0x80000u) & 0xFFFFF] = v;
        }
        uint32_t lin = (uint32_t)(banco & 1) * 0x100000u + d + n * 2;
        if (tipo == 4) { *ram(c, 0x10FEDB) = (uint8_t)(lin >> 20); c->pcm_banco = (uint8_t)(lin >> 20); }
        esc32(c, 0x10FEF8, f + n); esc32(c, 0x10FEF4, tipo == 4 ? (lin & 0xFFFFF) : d + n * 2); esc32(c, 0x10FEFC, 0);
        return;
    }
    for (uint32_t i = 0; i + 1 < n; i += 2) {                            /* sprites: palabras, pasando de banco */
        if (d >= 0x100000) { d -= 0x100000; banco++; *ram(c, 0x10FEDB) = banco; }
        uint32_t o = ((uint32_t)(banco & 3) * 0x100000u + d) & 0x3FFFFEu;
        uint16_t v = ngcd_lee16(c, f);
        c->spr[o] = (uint8_t)(v >> 8); c->spr[o + 1] = (uint8_t)v;
        f += 2; d += 2;
    }
    if (tipo == 2) c->spr_banco = banco;
    esc32(c, 0x10FEF8, f); esc32(c, 0x10FEF4, d); esc32(c, 0x10FEFC, 0);
}
static void suelta_vbl(struct ngcd *c) { c->ng.irq_vbl = 0; }
/* devuelve 1 si el PC ya va a donde tiene que ir (si no, sigue por el RTS o el RTE de detras) */
static int bios(struct ngcd *c, uint32_t pc)
{
    struct m68k *cpu = &c->ng.cpu;
    switch (pc) {
    case NB_ARRANQUE:
        for (uint32_t i = 0; i < sizeof c->pcm; i++) c->pcm[i] = 0x08;   /* el silencio del ADPCM */
        if (lee_ipl(c, 1)) { c->fallo = NB_ARRANQUE; cpu->pc = NB_PARADA; return 1; }
        prepara_ram(c);
        tabla_pistas(c);
        c->ng.vec_cart = 1;                                             /* los vectores, los del juego (en la RAM) */
        c->arrancado = 1; c->peticion = 0;
        llama_juego(c, 0);
        return 1;
    case NB_VUELTA: case NB_RETORNO:                                    /* el juego devuelve el control */
        if (c->peticion == 0) c->peticion = 2;
        *ram(c, V_MODO) &= 0x7F;
        c->espera = 5;                                                  /* la BIOS espera unos cuadros antes de volver a entrar */
        m68k_pon_sr(cpu, 0x2000); cpu->a[7] = PILA; cpu->pc = NB_ESPERA;
        return 1;
    case NB_VBL: {
        lee_mandos(c);
        esc32(c, V_CUADROS, lee32(c, V_CUADROS) + 1);
        suelta_vbl(c);
        return 0; }
    case NB_NADA: c->ng.irq_tim = 0; return 0;
    case NB_PISTA: cd_pide(c, (uint8_t)(cpu->d[0] >> 8), (uint8_t)cpu->d[0], 0); return 0;
    case NB_SUBE: sube(c); return 0;
    case NB_BORRA_SPR:
        for (uint32_t i = 0; i < 0x200; i++) { c->ng.vram[0x8000 + i] = 0x0FFF; c->ng.vram[0x8200 + i] = 0; c->ng.vram[0x8400 + i] = 0xB000; }
        c->ng.vram_mod = 1; c->ng.vram_dir = 0x8600;
        return 0;
    case NB_BORRA_TEXTO:
        for (uint32_t i = 0; i < 0x4C0; i++) c->ng.vram[(0x701E + i) & 0xFFFF] = 0x00FF;
        for (uint32_t i = 0; i < 0x20; i++) { c->ng.vram[(0x74DE + i) & 0xFFFF] = 0x0020; c->ng.vram[(0x6FFE + i) & 0xFFFF] = 0x0020; }
        c->ng.vram_mod = 1; c->ng.vram_dir = 0x701E;
        return 0;
    case NB_SONIDO: ngcd_esc8(c, 0x320000, (uint8_t)cpu->d[0]); return 0;
    case NB_LEE_ARCH: case NB_LEE_ARCH2:
        lee_lista(c, cpu->a[0]);
        *ram(c, 0x10FDDC) = 1; *ram(c, 0x10FDDD) = 0; *ram(c, 0x10FE88) = 0; *ram(c, 0x10F6DB) = 1; *ram(c, 0x10FEC4) = 1;
        cero(ram(c, 0x10F742), 8);
        return 0;
    case NB_ES: {                                                       /* cada cuadro: los mandos, el CD y el Start */
        lee_mandos(c);
        cd_bloque(c);
        if (c->ocupado) c->ocupado--;
        uint8_t st = 0;
        for (int b = 0; b < 4; b++) if (c->inicio & (1u << (b * 2))) st |= (uint8_t)(1u << b);
        if (st && !c->ocupado && !*ram(c, 0x10F67A) && !*ram(c, 0x10F67B) && *ram(c, V_MODO_J) && *ram(c, 0x10F6D9)
            && lee32(c, 0x68) != 0x00C0A518u && c->peticion == 2 && !c->espera) {
            *ram(c, V_JUGADORES) = st; c->inicio = 0;
            cpu->a[7] -= 4; esc32(c, cpu->a[7], NB_ES + 2);               /* llamada: vuelve al RTS de esta entrada */
            cpu->pc = 0x128;
            return 1;
        }
        return 0; }
    case NB_INT1:                                                       /* el final de la VBL del juego */
        *ram(c, 0x10F6D8) = 0;
        if (*ram(c, V_MODO) == 0x82 && !c->z80_on) z80_arranca(c);
        cd_bloque(c);
        if (c->ocupado) c->ocupado--;
        if (c->espera && !--c->espera) { lee_mandos(c); suelta_vbl(c); llama_juego(c, c->peticion); return 1; }
        ++*ram(c, 0x10F749);                                            /* un contador por cuadro (los juegos siembran el azar con el) */
        if (c->sonando || c->ocupado || c->latido) {                    /* el latido del lector, que miran algunos juegos */
            if (c->latido) c->latido--;
            uint8_t *h = ram(c, 0x10FE84);
            if (!++h[0]) h[1] = 0;
            h[1]++;
        }
        lee_mandos(c);
        suelta_vbl(c);
        return 0;
    case NB_CD_IRQ54: case NB_CD_IRQ58: case NB_CD_IRQ5C: case NB_CD_IRQ60: return 0;
    case NB_INT2: suelta_vbl(c); return 0;
    case NB_TARJETA_ERR:
        esc32(c, 0x10F3F6, cpu->a[7]); *ram(c, 0x10FDC7) = *ram(c, 0x10FDC6);
        return 0;
    case NB_TARJETA:                                                    /* no hay tarjeta */
        *ram(c, 0x10F3F4) = 0xFF; esc32(c, 0x10F3F6, cpu->a[7]); *ram(c, 0x10FDC6) = 0x80;
        return 0;
    case NB_CUADRO: case NB_CREDITO: case NB_LEE_RELOJ: case NB_PON_RELOJ: case NB_COMO: case NB_SUMA: case NB_CD_Q1: case NB_CD_Q2:
        return 0;                                                       /* en una consola, en la BIOS de verdad son un RTS */
    default:
        if (pc >= NB_EXC && pc < NB_EXC + 48 && (pc - NB_EXC) % 6 == 0) return 0;
        if (pc >= NB_TRAP && pc < NB_TRAP + 30 && (pc - NB_TRAP) % 6 == 0) return 0;
        c->fallo = pc;                                                  /* una entrada que no existe: se para alli */
        m68k_pon_sr(cpu, 0x2700); cpu->a[7] = PILA; cpu->pc = NB_PARADA;
        return 1;
    }
}

/* ================================================================ un cuadro */
static int nivel(const struct ngcd *c) { return c->ng.irq_tim ? 3 : c->ng.irq_vbl ? 1 : 0; }
static void corre_68k(struct ngcd *c, int64_t hasta)
{
    struct ng *n = &c->ng; int guarda = 0;
    while (n->ciclos68 < hasta && guarda++ < 4096) {
        uint32_t pc = n->cpu.pc & 0xFFFFFF;
        if (pc - NGCD_BIOS < NGCD_BIOS_TAM && bios16(c, pc) == ILEGAL) {
            if (!bios(c, pc)) n->cpu.pc = pc + 2;                       /* y sigue por su RTS o RTE */
            n->ciclos68 += 40;
            continue;
        }
        n->cpu.ipl = nivel(c);
        n->ciclos68 += m68k_paso(&n->cpu);
    }
    if (n->ciclos68 < hasta) n->ciclos68 = hasta;
}
static void corre_z80(struct ngcd *c, int64_t hasta)
{
    struct ng *n = &c->ng; int guarda = 0;
    if (!c->z80_on) { n->ciclosz = hasta; return; }
    while (n->ciclosz < hasta && guarda++ < 4096) {
        if (n->nmi_pend && n->nmi_on) { n->nmi_pend = 0; int k = z80_nmi(&n->z); n->ciclosz += k; ng_son_avanza(&n->son, k, &n->v); }
        n->z.irq = ng_son_irq(&n->son);
        int k = z80_paso(&n->z);
        n->ciclosz += k;
        ng_son_avanza(&n->son, k, &n->v);
    }
    if (n->ciclosz < hasta) n->ciclosz = hasta;
}
static void linea(struct ngcd *c, int y)
{
    struct ng *n = &c->ng;
    if (!n->destino) return;
    if (!c->vid_on) { uint32_t *f = n->destino + (uint32_t)y * NG_ANCHO; for (int x = 0; x < NG_ANCHO; x++) f[x] = 0; return; }
    uint32_t ct = n->c_tam, st = n->s_tam;
    if (c->spr_off) n->c_tam = 0;
    if (c->fix_off) n->s_tam = 0;
    ng_linea(n, y);
    n->c_tam = ct; n->s_tam = st;
}
void ngcd_cuadro(struct ngcd *c)
{
    struct ng *n = &c->ng;
    for (int l = 0; l < LINEAS; l++) {
        n->linea = l;
        int64_t ini = n->ciclos68 - (n->ciclos68 % C68_LINEA), fin = ini + C68_LINEA;
        if (l == VBL) {
            if ((c->mask2 & 0x30) == 0x30) n->irq_vbl = 1;
            if (n->lspc_ctrl & 0x40) n->tim_cont = n->tim_carga + 1;
            if (++n->anim_cont > (n->lspc_ctrl >> 8)) { n->anim_cont = 0; n->anim_cuadro++; }
        }
        int px = 0;
        while (n->tim_cont >= 0 && px + n->tim_cont < 384) {
            px += (int)n->tim_cont;
            corre_68k(c, ini + (int64_t)px * 2);
            if ((n->lspc_ctrl & 0x10) && (c->mask2 & 0x300) == 0x300) n->irq_tim = 1;
            n->tim_cont = (n->lspc_ctrl & 0x80) ? n->tim_carga + 1 : TIM_PARADO;
        }
        if (n->tim_cont >= 0) n->tim_cont -= 384 - px;
        corre_68k(c, fin);
        corre_z80(c, (int64_t)(l + 1) * CZ_LINEA + (int64_t)n->cuadros * LINEAS * CZ_LINEA);
        if (l >= PRIMERA && l < PRIMERA + NG_ALTO) linea(c, l - PRIMERA);
    }
    cd_cuadro(c);
    n->cuadros++;
}
void ngcd_salida(struct ngcd *c, int frec) { c->frec = frec; ng_son_pon_salida(&c->ng.son, frec); }
int ngcd_saca(struct ngcd *c, int16_t *o, int max)
{
    int k = ng_son_saca(&c->ng.son, o, max);
    if (k > 0 && c->cdda_n > 0) {                                       /* el CD de audio, estirado a lo que dio el YM2610 */
        for (int i = 0; i < k; i++) {
            int j = (int)((int64_t)i * c->cdda_n / k);
            for (int h = 0; h < 2; h++) {
                int v = o[i * 2 + h] + c->cdda[j * 2 + h] * 3 / 4;
                o[i * 2 + h] = (int16_t)(v > 32767 ? 32767 : v < -32768 ? -32768 : v);
            }
        }
    }
    c->cdda_n = 0;
    return k;
}

/* ================================================================ cargar y reiniciar */
void ngcd_reinicia(struct ngcd *c)
{
    struct ng *n = &c->ng;
    ng_reinicia(n);
    cero(c->prg, sizeof c->prg); cero(c->spr, sizeof c->spr); cero(c->fix, sizeof c->fix); cero(c->pcm, sizeof c->pcm); cero(c->zram, sizeof c->zram);
    c->area = 0; c->bus = 0; c->spr_banco = 0; c->pcm_banco = 0;
    c->z80_on = 0; c->vid_on = 1; c->spr_off = 0; c->fix_off = 0; c->mask1 = 0; c->mask2 = 0;
    c->dma_fte = c->dma_dst = c->dma_largo = 0; c->dma_patron = 0; cero(c->dma_conf, sizeof c->dma_conf);
    c->arrancado = 0; c->espera = 0; c->ocupado = 0; c->latido = 0; c->peticion = 0; c->inicio = 0;
    cero(c->ult, sizeof c->ult); cero(c->rep_t, sizeof c->rep_t);
    c->fallo = 0; c->sonando = 0; c->bucle = 0; c->cd_lba = c->cd_hasta = c->cd_m = 0; c->cd_acum = 0; c->cdda_n = 0;
    enlaza(c);
    n->irq_ini = 0; n->vec_cart = 0; n->sram_bloq = 1;
    m68k_reinicia(&n->cpu);                                             /* SSP y PC de la BIOS de SOMA */
}
int ngcd_carga(struct ngcd *c, const uint8_t *img, uint32_t tam, int pais)
{
    cero(c, (uint32_t)offsetof(struct ngcd, bios));
    if (disco_abre(&c->disco, img, tam)) return -1;
    if (lee_ipl(c, 0)) return -2;
    arma_bios(c->bios);
    c->pais = pais >= 0 && pais <= 2 ? pais : 1;
    int k = 0;
    for (int i = 0; c->disco.volumen[i] && k < (int)sizeof c->titulo - 1; i++) { char ch = c->disco.volumen[i]; c->titulo[k++] = ch == '_' ? ' ' : ch; }
    c->titulo[k] = 0;
    for (int i = 0; i < 40 && c->titulo[i]; i++) c->ng.titulo[i] = c->titulo[i];
    for (uint32_t i = 0; i < sizeof c->copia; i++) c->copia[i] = 0;
    c->frec = 0;
    ngcd_reinicia(c);
    return 0;
}

/* ================================================================ partidas guardadas */
#define NG_HASTA ((uint32_t)offsetof(struct ng, p))
#define CD_DESDE ((uint32_t)offsetof(struct ngcd, prg))
#define CD_HASTA ((uint32_t)offsetof(struct ngcd, disco))
uint32_t ngcd_estado_tam(void) { return 8 + NG_HASTA + (CD_HASTA - CD_DESDE); }
uint32_t ngcd_estado_guarda(const struct ngcd *c, uint8_t *b, uint32_t cap)
{
    uint32_t t = ngcd_estado_tam();
    if (cap < t) return 0;
    uint32_t m = EST_MAGIA; cp(b, &m, 4); cp(b + 4, &t, 4);
    cp(b + 8, &c->ng, NG_HASTA);
    cp(b + 8 + NG_HASTA, (const uint8_t *)c + CD_DESDE, CD_HASTA - CD_DESDE);
    return t;
}
int ngcd_estado_carga(struct ngcd *c, const uint8_t *b, uint32_t len)
{
    uint32_t m, t;
    if (len < 8) return -1;
    cp(&m, b, 4); cp(&t, b + 4, 4);
    if (m != EST_MAGIA || t != ngcd_estado_tam() || len < t) return -1;
    const char *tit = (const char *)b + 8 + NG_HASTA + (offsetof(struct ngcd, titulo) - CD_DESDE);   /* que sea del mismo disco */
    for (int i = 0; i < 40; i++) { if (tit[i] != c->titulo[i]) return -1; if (!tit[i]) break; }
    uint16_t man[2] = { c->ng.mandos[0], c->ng.mandos[1] }; int frec = c->frec;
    cp(&c->ng, b + 8, NG_HASTA);
    cp((uint8_t *)c + CD_DESDE, b + 8 + NG_HASTA, CD_HASTA - CD_DESDE);
    struct ng *n = &c->ng;
    enlaza(c);
    n->mandos[0] = man[0]; n->mandos[1] = man[1]; n->mvs = 0;
    n->titulo[sizeof n->titulo - 1] = 0; c->titulo[sizeof c->titulo - 1] = 0;
    if (n->linea < 0 || n->linea >= LINEAS) n->linea = 0;
    if (n->ciclos68 < 0) n->ciclos68 = 0;
    n->cuadros = (uint64_t)(n->ciclos68 / ((int64_t)C68_LINEA * LINEAS));
    n->ciclosz = (int64_t)n->cuadros * LINEAS * CZ_LINEA;
    n->pal_banco &= 1;
    if (n->tim_cont < TIM_PARADO) n->tim_cont = TIM_PARADO;
    if (c->cdda_n < 0 || c->cdda_n > NGCD_CDDA_MAX) c->cdda_n = 0;
    if (c->cd_m >= 588) c->cd_m = 0;
    if (c->espera < 0) c->espera = 0;
    if (c->ocupado < 0) c->ocupado = 0;
    ng_son_sanea(&n->son);
    ng_son_pon_salida(&n->son, frec);
    c->frec = frec;
    for (int k = 0; k < 2; k++) for (int i = 0; i < 4096; i++) n->rgb[k][i] = ng_color(n->pal[k][i]);
    return 0;
}
