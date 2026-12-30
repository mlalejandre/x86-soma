/* SOMA_692_NEOGEO: ver ng.h */
#include <stddef.h>
#include "ng.h"
#include "ng_bios.h"            /* SOMA_1402_NEOGEO_BIOS */
#include "pc_letra8.h"

#define EST_MAGIA 0x31474E53u             /* "SNG1" */
#define LINEAS 264
#define C68_LINEA 768                     /* 12 MHz: ciclos del 68000 por linea (384 pixeles a 6 MHz) */
#define CZ_LINEA 256                      /* 4 MHz: los del Z80 */
#define PRIMERA 16                        /* primera linea visible */
#define VBL 240                           /* empieza la VBL (IRQ1) */
#define TIM_PARADO (-1)

static void cero(void *p, uint32_t n) { uint8_t *b = (uint8_t *)p; for (uint32_t i = 0; i < n; i++) b[i] = 0; }
static void cp(void *d, const void *s, uint32_t n) { uint8_t *a = (uint8_t *)d; const uint8_t *b = (const uint8_t *)s; for (uint32_t i = 0; i < n; i++) a[i] = b[i]; }
static uint32_t le32(const uint8_t *p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }

/* ================================================================ ROM */
static uint16_t rom16(const uint8_t *r, uint32_t tam, uint32_t off, int swap)
{
    if (!r || off + 1 >= tam) return 0xFFFF;
    return swap ? (uint16_t)(r[off] | r[off + 1] << 8) : (uint16_t)(r[off] << 8 | r[off + 1]);
}
static uint16_t p16(struct ng *n, uint32_t off) { return rom16(n->p, n->p_tam, off, n->p_swap); }
static uint16_t bios16(struct ng *n, uint32_t off) { return rom16(n->bios, NG_BIOS_TAM, off & 0x1FFFF, n->bios_swap); }

#include "ng_chip.inc"                     /* SOMA_1406_NEOGEO_CHIPS */
int ng_neo_cabecera(const uint8_t *r, uint32_t tam, struct ng_neo *h)
{
    if (tam < 4096 || r[0] != 'N' || r[1] != 'E' || r[2] != 'O' || r[3] != 1) return -1;
    h->p = le32(r + 4); h->s = le32(r + 8); h->m = le32(r + 12); h->v1 = le32(r + 16); h->v2 = le32(r + 20); h->c = le32(r + 24);
    h->anio = le32(r + 28); h->genero = le32(r + 32); h->ngh = le32(r + 40);
    uint64_t total = 4096ull + h->p + h->s + h->m + h->v1 + h->v2 + h->c;
    if (!h->p || h->p > (16u << 20) || h->s > (2u << 20) || h->m > (4u << 20) || total > tam) return -1;
    for (int i = 0; i < 33; i++) { char c = (char)r[44 + i]; h->nombre[i] = c >= 32 && c < 127 ? c : 0; }
    h->nombre[33] = 0;
    for (int i = 0; i < 17; i++) { char c = (char)r[77 + i]; h->fabricante[i] = c >= 32 && c < 127 ? c : 0; }
    h->fabricante[17] = 0;
    return 0;
}
int ng_pieza_valida(int id, const uint8_t *d, uint32_t tam)
{
    if (!d) return 0;
    switch (id) {
    case NGP_BIOS:                                                 /* 128 KB y el PC de arranque en $C0xxxx */
        return tam == NG_BIOS_TAM && ((d[4] == 0x00 && d[5] == 0xC0) || (d[4] == 0xC0 && d[5] == 0x00));
    case NGP_SFIX: return tam == 0x20000;
    case NGP_SM1: return tam >= 0x10000 && tam <= 0x20000;
    case NGP_LO:                                                   /* SOMA_1400: ahora se usa; sin contraer (tabla 255), cada linea es la suya */
        if (tam < 0x10000) return 0;
        for (uint32_t i = 0; i < 256; i++) if (d[0xFF00 + i] != i) return 0;
        return 1;
    default: return 0;
    }
}

/* ================================================================ color */
uint32_t ng_color(uint16_t c)
{
    uint32_t r = ((c >> 7) & 0x1E) | ((c >> 14) & 1), g = ((c >> 3) & 0x1E) | ((c >> 13) & 1), b = ((c << 1) & 0x1E) | ((c >> 12) & 1);
    r = r << 3 | r >> 2; g = g << 3 | g >> 2; b = b << 3 | b >> 2;
    if (c & 0x8000) { r -= r >> 4; g -= g >> 4; b -= b >> 4; }    /* el bit oscuro baja un poco las tres */
    return r << 16 | g << 8 | b;
}

/* ================================================================ el LSPC: dibujar una linea */
/* contraccion horizontal: que pixeles de los 16 se dibujan con cada valor (0 = 1 pixel ... 15 = los 16) */
static const uint8_t ZOOM_X[16][16] = {
    { 0,0,0,0,0,0,0,0,1,0,0,0,0,0,0,0 }, { 0,0,0,0,1,0,0,0,1,0,0,0,0,0,0,0 }, { 0,0,0,0,1,0,0,0,1,0,0,0,1,0,0,0 },
    { 0,0,1,0,1,0,0,0,1,0,0,0,1,0,0,0 }, { 0,0,1,0,1,0,0,0,1,0,0,0,1,0,1,0 }, { 0,0,1,0,1,0,1,0,1,0,0,0,1,0,1,0 },
    { 0,0,1,0,1,0,1,0,1,0,1,0,1,0,1,0 }, { 1,0,1,0,1,0,1,0,1,0,1,0,1,0,1,0 }, { 1,0,1,0,1,0,1,0,1,1,1,0,1,0,1,0 },
    { 1,0,1,1,1,0,1,0,1,1,1,0,1,0,1,0 }, { 1,0,1,1,1,0,1,0,1,1,1,0,1,0,1,1 }, { 1,0,1,1,1,0,1,1,1,1,1,0,1,0,1,1 },
    { 1,0,1,1,1,0,1,1,1,1,1,0,1,1,1,1 }, { 1,1,1,1,1,0,1,1,1,1,1,0,1,1,1,1 }, { 1,1,1,1,1,0,1,1,1,1,1,1,1,1,1,1 },
    { 1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1 } };
/* un pixel (0..15) de la linea ly (0..15) de un sprite: ROM C entrelazada (C1 en los pares, C2 en los impares), bit 0 = izquierda */
static int pix_sprite(const struct ng *n, uint32_t base, int ly, int x)
{
    uint32_t o = base + (x < 8 ? 0x40u : 0u) + (uint32_t)ly * 4u;
    if (o + 3 >= n->c_tam) return 0;
    const uint8_t *s = n->c + o; int b = x & 7;
    if (n->c_cd) return ((s[1] >> b) & 1) | ((s[0] >> b) & 1) << 1 | ((s[3] >> b) & 1) << 2 | ((s[2] >> b) & 1) << 3;   /* SOMA_715: la RAM de sprites del CD */
    return ((s[0] >> b) & 1) | ((s[2] >> b) & 1) << 1 | ((s[1] >> b) & 1) << 2 | ((s[3] >> b) & 1) << 3;
}
/* SOMA_1400_NEOGEO_VIDEO: contraccion vertical como la hace el LSPC. La tabla de la placa (000-lo.lo: 256 tablas de 256 bytes, una
 * por valor de contraccion) dice, para cada linea del sprite, que casilla (4 bits altos) y que linea de ella (4 bajos) se leen.
 * Pasado el dibujo contraido, la tabla da $FF: se repite la ultima linea de la casilla 15 mientras dure la ventana del sprite. La
 * segunda mitad (lineas 256-511) se lee al reves. Con 33 casillas de alto, el dibujo contraido se repite en bucle hasta llenar la
 * pantalla. Sin la tabla (no hay una libre), se calcula: el tamano es exacto, pero no siempre se salta la misma linea. */
void ng_encoge(const uint8_t *lo, int sl, int zy, int alto, int *tile, int *ly)
{
    int inv;
    zy &= 0xFF; sl &= 0x1FF;
    if (alto > 0x20) { int per = 2 * (zy + 1); sl %= per; inv = sl > zy; if (inv) sl = per - 1 - sl; }
    else { inv = sl >> 8; sl &= 0xFF; if (inv) sl = 0xFF - sl; }
    int b = lo ? lo[zy << 8 | sl] : sl > zy ? 0xFF : sl * 256 / (zy + 1);
    *tile = b >> 4; *ly = b & 15;
    if (inv) { *tile = 31 - *tile; *ly = 15 - *ly; }
}
/* SOMA_1400: la sombra ($3A0011) mete una resistencia de 150 ohmios a masa en cada color, junto a las cinco del valor (220, 470,
 * 1000, 2200 y 3900): toda la imagen baja al 56 % (143/256) */
static uint32_t en_sombra(uint32_t c) { return (((c & 0xFF00FFu) * 143u >> 8) & 0xFF00FFu) | (((c & 0xFF00u) * 143u >> 8) & 0xFF00u); }
void ng_linea(struct ng *n, int y)
{
    if (!n->destino || y < 0 || y >= NG_ALTO) return;
    uint32_t *fila = n->destino + (uint32_t)y * NG_ANCHO;
    const uint32_t *pal = n->rgb[n->pal_banco & 1];
    uint32_t fondo = pal[4095];
    for (int x = 0; x < NG_ANCHO; x++) fila[x] = fondo;
    int scan = y + PRIMERA;
    /* sprites: los de numero mas alto, encima */
    int x = 0, sy = 0, alto = 0, zy = 0xFF, xz = 15, cuantos = 0;
    int anim = n->anim_cuadro;
    for (int i = 1; i <= 381; i++) {
        uint16_t yc = n->vram[0x8200 + i], zc = n->vram[0x8000 + i];
        if (yc & 0x40) x = (x + xz + 1) & 0x1FF;                     /* encadenado: a la derecha del anterior (lo que ocupo contraido) */
        else { sy = (0x200 - (yc >> 7)) & 0x1FF; alto = yc & 0x3F; zy = zc & 0xFF; x = n->vram[0x8400 + i] >> 7; }
        xz = (zc >> 8) & 15;
        if (!alto) continue;
        int sl = (scan - sy) & 0x1FF;
        int lim = alto > 0x20 ? 0x200 : alto * 16;
        if (sl >= lim) continue;
        int tile, ly; ng_encoge(n->lo, sl, zy, alto, &tile, &ly);     /* SOMA_1400 */
        if (++cuantos > 96) break;                                    /* el LSPC no saca mas de 96 por linea */
        uint16_t attr = n->vram[(uint32_t)i * 64u + (uint32_t)tile * 2u + 1u];
        uint32_t code = n->vram[(uint32_t)i * 64u + (uint32_t)tile * 2u] | (uint32_t)(attr & 0xF0) << 12;
        if (n->c_cd) code &= 0x7FFFu;                                 /* SOMA_715: 4 MB de sprites en el CD */
        if (!(n->lspc_ctrl & 8)) {                                   /* autoanimacion */
            if (attr & 8) code = (code & ~7u) | (uint32_t)(anim & 7);
            else if (attr & 4) code = (code & ~3u) | (uint32_t)(anim & 3);
        }
        if (attr & 2) ly = 15 - ly;
        const uint32_t *pp = pal + ((attr >> 8) << 4);
        uint32_t base = code * 128u;
        int sx = x >= 0x1F0 ? x - 0x200 : x;
        for (int k = 0, dx = 0; k < 16; k++) {
            if (!ZOOM_X[xz][k]) continue;
            int px = sx + dx++;
            if (px < 0 || px >= NG_ANCHO) continue;
            int v = pix_sprite(n, base, ly, (attr & 1) ? 15 - k : k);
            if (v) fila[px] = pp[v];
        }
    }
    /* la capa fija, encima de todo */
    int cart = (n->fix_cart || n->c_cd) && n->s;                     /* SOMA_715: en el CD, siempre la RAM de la capa fija */
    const uint8_t *fx = cart ? n->s : n->sfix;
    uint32_t fxt = cart ? n->s_tam : (n->sfix ? 0x20000u : 0u);
    if (fx && fxt) {
        int fil = scan >> 3, fy = scan & 7;
        static const uint8_t COL[4] = { 0x10, 0x18, 0x00, 0x08 };
        int tipo = cart && fxt > 0x20000u ? n->fija_tipo : 0;        /* SOMA_1406: la capa fija de 512 KB (NEO-CMC) */
        uint32_t fb = tipo == 1 ? fija_banco1(n, fil) : 0;
        for (int col = 0; col < 40; col++) {
            uint16_t e = n->vram[0x7000 + col * 32 + fil];
            if (tipo == 2) fb = fija_banco2(n, fil, col);
            const uint32_t *pp = pal + ((e >> 12) << 4);
            uint32_t o = (((e & 0xFFFu) + fb) << 5) | (uint32_t)fy;
            for (int k = 0; k < 4; k++) {
                uint32_t q = o + COL[k];
                if (q >= fxt) continue;
                uint8_t d = fx[q];
                if (d & 15) fila[col * 8 + k * 2] = pp[d & 15];
                if (d >> 4) fila[col * 8 + k * 2 + 1] = pp[d >> 4];
            }
        }
    }
    if (n->sombra) for (int k = 0; k < NG_ANCHO; k++) fila[k] = en_sombra(fila[k]);   /* SOMA_1400: linea a linea: vale para efectos de raster */
}

/* ================================================================ el bus del 68000 */
static uint8_t entradas_p(const struct ng *n, int j)            /* P1CNT/P2CNT: 0 = pulsado */
{
    uint16_t b = n->mandos[j]; uint8_t v = 0xFF;
    if (b & NG_ARRIBA) v &= (uint8_t)~1u;
    if (b & NG_ABAJO) v &= (uint8_t)~2u;
    if (b & NG_IZQ) v &= (uint8_t)~4u;
    if (b & NG_DCHA) v &= (uint8_t)~8u;
    if (b & NG_A) v &= (uint8_t)~16u;
    if (b & NG_B) v &= (uint8_t)~32u;
    if (b & NG_C) v &= (uint8_t)~64u;
    if (b & NG_D) v &= (uint8_t)~128u;
    return v;
}
/* ================================================================ SOMA_724_BARRAS_NEOGEO: el reloj uPD4990 (MVS)
 * Por REG_RTCCTRL ($380051: bit 0 DATA IN, 1 CLK, 2 STB) entra en serie, el bit de abajo primero, por el de arriba de un registro de
 * 52 bits: 48 de fecha y, encima, los 4 de la orden, que se hace al subir STB. Con cada subida de CLK sale el bit 0 por DATA OUT
 * (bit 7 de REG_STATUS_A) y todo baja un bit. El bit 6 es TP, la senal de tiempo (1 Hz al encender). */
static int bcd_a(uint8_t b) { return (b >> 4) * 10 + (b & 15); }
static uint8_t a_bcd(int v) { return (uint8_t)((v / 10) << 4 | v % 10); }
static int dias_mes(int m, int a) { static const uint8_t D[12] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 }; return m == 2 && !(a & 3) ? 29 : D[(m - 1) % 12]; }
static void rtc_segundo(struct ng *n)
{
    uint8_t *t = n->rtc.t;
    int s = bcd_a(t[0]) + 1, mi = bcd_a(t[1]), h = bcd_a(t[2]), d = bcd_a(t[3]), me = t[4] >> 4, sd = t[4] & 15, a = bcd_a(t[5]);
    if (s >= 60) { s = 0; mi++; }
    if (mi >= 60) { mi = 0; h++; }
    if (h >= 24) { h = 0; d++; sd = (sd + 1) % 7; }
    if (me < 1 || me > 12) me = 1;
    if (d > dias_mes(me, a)) { d = 1; me++; }
    if (me > 12) { me = 1; a = (a + 1) % 100; }
    t[0] = a_bcd(s); t[1] = a_bcd(mi); t[2] = a_bcd(h); t[3] = a_bcd(d); t[4] = (uint8_t)(me << 4 | sd); t[5] = a_bcd(a);
}
void ng_rtc_pon(struct ng *n, int64_t seg)
{
    struct ng_rtc *r = &n->rtc;
    if (seg <= 0) seg = 1767225600;                                  /* 1/1/2026 */
    int64_t d = seg / 86400, sd = seg % 86400;
    int ds = (int)((d + 4) % 7);                                     /* 1/1/1970 fue jueves (0 = domingo) */
    int64_t z = d + 719468, era = z / 146097, doe = z - era * 146097, yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    int64_t doy = doe - (365 * yoe + yoe / 4 - yoe / 100), mp = (5 * doy + 2) / 153;
    int dia = (int)(doy - (153 * mp + 2) / 5 + 1), mes = (int)(mp < 10 ? mp + 3 : mp - 9), an = (int)(yoe + era * 400 + (mes <= 2));
    r->t[0] = a_bcd((int)(sd % 60)); r->t[1] = a_bcd((int)(sd / 60 % 60)); r->t[2] = a_bcd((int)(sd / 3600));
    r->t[3] = a_bcd(dia); r->t[4] = (uint8_t)(mes << 4 | ds); r->t[5] = a_bcd(an % 100);
    r->us = 0; r->tp_hz = 0; r->tp_per = 1; r->modo = 0;
}
static uint64_t rtc_hora_bits(const struct ng_rtc *r) { uint64_t v = 0; for (int i = 5; i >= 0; i--) v = v << 8 | r->t[i]; return v; }
static void rtc_ctrl(struct ng *n, uint8_t v)
{
    struct ng_rtc *r = &n->rtc;
    int din = v & 1, clk = (v >> 1) & 1, stb = (v >> 2) & 1;
    if (clk && !r->clk) {                                            /* sube CLK: sale un bit, entra otro */
        r->reg = (r->reg >> 1) | (uint64_t)din << 51;
        if (r->modo) r->dout = (int)(r->reg & 1);
    }
    if (stb && !r->stb) {                                            /* sube STB: la orden */
        int o = (int)(r->reg >> 48) & 15; r->orden = o;
        switch (o) {
        case 0: r->modo = 0; break;                                  /* retener */
        case 1: r->modo = 1; break;                                  /* desplazar */
        case 2: {                                                    /* poner la hora */
            uint64_t b = r->reg; for (int i = 0; i < 6; i++) { r->t[i] = (uint8_t)b; b >>= 8; }
            r->us = 0; r->modo = 0; break; }
        case 3: r->reg = (r->reg & ~0xFFFFFFFFFFFFull) | rtc_hora_bits(r); r->modo = 1; break;   /* leerla */
        case 4: r->tp_hz = 64; break;
        case 5: r->tp_hz = 256; break;
        case 6: r->tp_hz = 2048; break;
        case 7: r->tp_hz = 4096; break;
        case 8: r->tp_hz = 0; r->tp_per = 1; break;
        case 9: r->tp_hz = 0; r->tp_per = 10; break;
        case 10: r->tp_hz = 0; r->tp_per = 30; break;
        case 11: r->tp_hz = 0; r->tp_per = 60; break;
        default: break;                                              /* 12-15: el intervalo y la prueba: sin efecto */
        }
        r->dout = r->modo ? (int)(r->reg & 1) : 0;
    }
    r->din = din; r->clk = clk; r->stb = stb;
}
static int rtc_tp(const struct ng *n)
{
    const struct ng_rtc *r = &n->rtc;
    uint64_t us = n->cuadros * 16896u + (uint64_t)(n->linea < 0 ? 0 : n->linea) * 64u;
    if (r->tp_hz) return (int)((us * (uint64_t)r->tp_hz * 2u / 1000000u) & 1u);
    return (int)((us / (500000ull * (uint64_t)(r->tp_per > 0 ? r->tp_per : 1))) & 1u);
}
static uint8_t estado_a(const struct ng *n)                      /* monedas (MVS) y el reloj */
{
    uint8_t v = 0x3F;
    if (n->mvs && (n->mandos[0] & NG_SELECT)) v &= (uint8_t)~1u;
    if (n->mvs && (n->mandos[1] & NG_SELECT)) v &= (uint8_t)~2u;
    if (rtc_tp(n)) v |= 0x40;                                     /* TP del uPD4990 (SOMA_724: con su frecuencia) */
    if (n->rtc.modo ? n->rtc.dout : rtc_tp(n)) v |= 0x80;         /* SOMA_724: DATA OUT (reteniendo, la senal de 1 Hz) */
    return v;
}
static uint8_t estado_b(const struct ng *n)
{
    uint8_t v = 0x0F;
    if (n->mandos[0] & NG_START) v &= (uint8_t)~1u;
    if (!n->mvs && (n->mandos[0] & NG_SELECT)) v &= (uint8_t)~2u;
    if (n->mandos[1] & NG_START) v &= (uint8_t)~4u;
    if (!n->mvs && (n->mandos[1] & NG_SELECT)) v &= (uint8_t)~8u;
    /* bits 4-5: tarjeta de memoria puesta (0); bit 6: no protegida; bit 7: MVS */
    if (n->mvs) v |= 0x80;
    return v;
}
static uint16_t lspc_lee(struct ng *n, uint32_t a)
{
    switch (a & 0xE) {
    case 0: case 2: return n->vram[n->vram_dir];
    case 4: return n->vram_mod;
    case 6: { uint32_t l = 0x100u + (uint32_t)n->linea; if (l >= 0x200u) l -= LINEAS; return (uint16_t)(l << 7 | (uint32_t)(n->anim_cuadro & 7)); }   /* SOMA_1421_NEOGEO_CALIBRA: la primera linea que se ve es la $110, y tras la $1FF viene la $F8 */
    default: return 0xFFFF;
    }
}
uint16_t ng_lee16(struct ng *n, uint32_t a)
{
    a &= 0xFFFFFE;
    switch (a >> 20) {
    case 0x0:
        if (n->chip == NGC_KOF98 && (a & 0xFFFFC) == 0x100) return kof98_cabecera(n, a);   /* SOMA_1406 */
        return a < 0x80 && !n->vec_cart ? bios16(n, a) : p16(n, a);
    case 0x1: return (uint16_t)(n->ram[a & 0xFFFF] << 8 | n->ram[(a & 0xFFFF) + 1]);
    case 0x2:
        if (n->chip) return chip_lee(n, a);                          /* SOMA_1406 */
        return p16(n, (n->p_tam > 0x200000 ? 0x100000u + n->p_banco * 0x100000u : 0x100000u) + (a & 0xFFFFF));
    case 0x3:
        switch (a & 0xFE0000) {
        case 0x300000: return (uint16_t)(entradas_p(n, 0) << 8 | 0xFF);
        case 0x320000: return (uint16_t)(n->resp << 8 | estado_a(n));
        case 0x340000: return (uint16_t)(entradas_p(n, 1) << 8 | 0xFF);
        case 0x380000: return (uint16_t)(estado_b(n) << 8 | 0xFF);
        case 0x3C0000: return lspc_lee(n, a);
        default: return 0xFFFF;
        }
    case 0x4: return n->pal[n->pal_banco & 1][(a >> 1) & 0xFFF];
    case 0x8: case 0x9: case 0xA: case 0xB: return (uint16_t)(0xFF00 | n->tarjeta[(a >> 1) & 0x7FF]);
    case 0xC: return bios16(n, a);
    case 0xD: return a < 0xD10000 ? (uint16_t)(n->sram[a & 0xFFFF] << 8 | n->sram[(a & 0xFFFF) + 1]) : 0xFFFF;
    default: return 0xFFFF;
    }
}
uint8_t ng_lee8(struct ng *n, uint32_t a)
{
    uint16_t v = ng_lee16(n, a);
    return (a & 1) ? (uint8_t)v : (uint8_t)(v >> 8);
}
static void sistema(struct ng *n, uint32_t a)                     /* los pestillos de $3A00xx (impares) */
{
    switch (a & 0x1F) {
    case 0x01: n->sombra = 0; break;
    case 0x11: n->sombra = 1; break;
    case 0x03: n->vec_cart = 0; break;
    case 0x13: n->vec_cart = 1; break;
    case 0x0B: n->fix_cart = 0; break;
    case 0x1B: n->fix_cart = 1; break;
    case 0x0D: n->sram_bloq = 1; break;
    case 0x1D: n->sram_bloq = 0; break;
    case 0x0F: n->pal_banco = 1; break;
    case 0x1F: n->pal_banco = 0; break;
    default: break;
    }
}
static void lspc_esc(struct ng *n, uint32_t a, uint16_t v)
{
    switch (a & 0xE) {
    case 0: n->vram_dir = v; break;
    case 2: n->vram[n->vram_dir] = v; n->vram_dir = (uint16_t)((n->vram_dir & 0x8000) | ((n->vram_dir + n->vram_mod) & 0x7FFF)); break;
    case 4: n->vram_mod = v; break;
    case 6: n->lspc_ctrl = v; break;
    case 8: n->tim_carga = (n->tim_carga & 0xFFFF) | (int64_t)v << 16; break;
    case 0xA: n->tim_carga = (n->tim_carga & 0xFFFF0000ll) | v; if (n->lspc_ctrl & 0x20) n->tim_cont = n->tim_carga; break;
    case 0xC: if (v & 1) n->irq_ini = 0; if (v & 2) n->irq_tim = 0; if (v & 4) n->irq_vbl = 0; break;
    default: break;
    }
}
static void orden_sonido(struct ng *n, uint8_t v) { n->cmd = v; n->nmi_pend = 1; }
void ng_esc16(struct ng *n, uint32_t a, uint16_t v)
{
    a &= 0xFFFFFE;
    switch (a >> 20) {
    case 0x1: n->ram[a & 0xFFFF] = (uint8_t)(v >> 8); n->ram[(a & 0xFFFF) + 1] = (uint8_t)v; return;
    case 0x2: if (n->chip && chip_escribe(n, a, v, 0xFFFF)) return;   /* SOMA_1406 */
        if (a >= 0x2FFFF0) n->p_banco = v & 7u;
        return;
    case 0x3:
        switch (a & 0xFE0000) {
        case 0x320000: orden_sonido(n, (uint8_t)(v >> 8)); return;
        case 0x3A0000: sistema(n, a | 1); return;
        case 0x380000: if ((a & 0x7E) == 0x50) rtc_ctrl(n, (uint8_t)v); return;   /* SOMA_724: REG_RTCCTRL */
        case 0x3C0000: lspc_esc(n, a, v); return;
        default: return;
        }
    case 0x4: { uint32_t i = (a >> 1) & 0xFFF, b = n->pal_banco & 1u; n->pal[b][i] = v; n->rgb[b][i] = ng_color(v); return; }
    case 0x8: case 0x9: case 0xA: case 0xB: n->tarjeta[(a >> 1) & 0x7FF] = (uint8_t)v; n->tarjeta_sucia = 1; return;
    case 0xD: if (a < 0xD10000 && !n->sram_bloq) { n->sram[a & 0xFFFF] = (uint8_t)(v >> 8); n->sram[(a & 0xFFFF) + 1] = (uint8_t)v; n->sram_sucia = 1; } return;
    default: return;
    }
}
void ng_esc8(struct ng *n, uint32_t a, uint8_t v)
{
    a &= 0xFFFFFF;
    switch (a >> 20) {
    case 0x1: n->ram[a & 0xFFFF] = v; return;
    case 0x2:                                                        /* SOMA_1406: al chip, el byte y en que mitad va */
        if (n->chip && chip_escribe(n, a & ~1u, (uint16_t)(v << 8 | v), a & 1 ? 0x00FF : 0xFF00)) return;
        if (a >= 0x2FFFF0) n->p_banco = v & 7u;
        return;
    case 0x3:
        if ((a & 0xFE0000) == 0x320000) { if (!(a & 1)) orden_sonido(n, v); return; }
        if ((a & 0xFE0000) == 0x3A0000) { if (a & 1) sistema(n, a); return; }
        if ((a & 0xFE0000) == 0x380000) { if ((a & 0x7F) == 0x51) rtc_ctrl(n, v); return; }   /* SOMA_724: REG_RTCCTRL */
        if ((a & 0xFE0000) == 0x3C0000) { lspc_esc(n, a & ~1u, (uint16_t)(v << 8 | v)); return; }
        return;
    case 0x4: {
        uint16_t *p = &n->pal[n->pal_banco & 1][(a >> 1) & 0xFFF];
        *p = (a & 1) ? (uint16_t)((*p & 0xFF00) | v) : (uint16_t)((*p & 0xFF) | v << 8);
        n->rgb[n->pal_banco & 1][(a >> 1) & 0xFFF] = ng_color(*p);
        return; }
    case 0x8: case 0x9: case 0xA: case 0xB: if (a & 1) { n->tarjeta[(a >> 1) & 0x7FF] = v; n->tarjeta_sucia = 1; } return;
    case 0xD: if (a < 0xD10000 && !n->sram_bloq) { n->sram[a & 0xFFFF] = v; n->sram_sucia = 1; } return;
    default: ng_esc16(n, a & ~1u, (uint16_t)(v << 8 | v)); return;
    }
}

/* ================================================================ el Z80 */
static uint8_t z_rom(const struct ng *n, uint32_t off)
{
    const uint8_t *m = n->m ? n->m : n->sm1; uint32_t t = n->m ? n->m_tam : (n->sm1 ? 0x20000u : 0u);
    if (!m || !t) return 0xFF;
    return m[off % t];
}
static uint8_t z_lee(void *x, uint16_t a)
{
    const struct ng *n = (const struct ng *)x;
    if (a < 0x8000) return z_rom(n, a);
    if (a < 0xC000) return z_rom(n, (uint32_t)n->zb[3] * 0x4000u + (a & 0x3FFFu));
    if (a < 0xE000) return z_rom(n, (uint32_t)n->zb[2] * 0x2000u + (a & 0x1FFFu));
    if (a < 0xF000) return z_rom(n, (uint32_t)n->zb[1] * 0x1000u + (a & 0x0FFFu));
    if (a < 0xF800) return z_rom(n, (uint32_t)n->zb[0] * 0x0800u + (a & 0x07FFu));
    return n->zram[a & 0x7FF];
}
static void z_esc(void *x, uint16_t a, uint8_t v) { struct ng *n = (struct ng *)x; if (a >= 0xF800) n->zram[a & 0x7FF] = v; }
static uint8_t z_ent(void *x, uint16_t puerto)
{
    struct ng *n = (struct ng *)x; uint8_t p = (uint8_t)puerto;
    switch (p & 0x0F) {
    case 0x00: return n->cmd;
    case 0x04: case 0x05: case 0x06: case 0x07: return ng_son_lee(&n->son, p & 3);
    case 0x08: case 0x09: case 0x0A: case 0x0B: n->zb[p & 3] = (uint8_t)(puerto >> 8); return 0;   /* el banco va en la parte alta */
    default: return 0;
    }
}
static void z_sal(void *x, uint16_t puerto, uint8_t v)
{
    struct ng *n = (struct ng *)x; uint8_t p = (uint8_t)puerto;
    if ((p & 0x0C) == 0x04) { ng_son_esc(&n->son, p & 3, v); return; }
    if (p == 0x08) n->nmi_on = 1;
    else if (p == 0x18) n->nmi_on = 0;
    else if ((p & 0x0F) == 0x0C) n->resp = v;
}

/* ================================================================ SOMA_1401_NEOGEO_INSPECTOR: medir lo que gasta el juego */
void ng_mide(struct ng *n, int si) { cero(&n->med, sizeof n->med); cero(&n->medt, sizeof n->medt); n->med_on = si != 0; }
/* los sprites que pide una linea, los dibuje el LSPC o no (ng_linea se para en el 96), y las paletas que usan */
static void mide_linea(struct ng *n, int y)
{
    int scan = y + PRIMERA, sy = 0, alto = 0, zy = 0xFF, x = 0, xz = 15; uint32_t cuantos = 0;
    for (int i = 1; i <= 381; i++) {
        uint16_t yc = n->vram[0x8200 + i], zc = n->vram[0x8000 + i];
        if (yc & 0x40) x = (x + xz + 1) & 0x1FF;
        else { sy = (0x200 - (yc >> 7)) & 0x1FF; alto = yc & 0x3F; zy = zc & 0xFF; x = n->vram[0x8400 + i] >> 7; }
        xz = (zc >> 8) & 15;
        int sl = (scan - sy) & 0x1FF;
        if (!alto || sl >= (alto > 0x20 ? 0x200 : alto * 16)) continue;
        cuantos++;                                                   /* fuera de la pantalla por los lados tambien cuenta */
        if (x >= NG_ANCHO && x + xz < 0x200) continue;
        int tile, ly; ng_encoge(n->lo, sl, zy, alto, &tile, &ly);
        uint32_t pal = n->vram[(uint32_t)i * 64u + (uint32_t)tile * 2u + 1u] >> 8;
        n->medt.spr[i >> 3] |= (uint8_t)(1u << (i & 7)); n->medt.pals[pal >> 3] |= (uint8_t)(1u << (pal & 7));
    }
    if (!(scan & 7)) for (int c = 0; c < 40; c++) { uint32_t pal = n->vram[0x7000 + c * 32 + (scan >> 3)] >> 12; n->medt.pals[pal >> 3] |= (uint8_t)(1u << (pal & 7)); }
    if (cuantos > n->med.lineas[y]) n->med.lineas[y] = (uint16_t)cuantos;
    if (cuantos > n->medt.cuadro_n) n->medt.cuadro_n = cuantos;
    if (cuantos > n->med.peor_n) { n->med.peor_n = cuantos; n->med.peor_linea = (uint32_t)y; n->med.peor_cuadro = n->med.cuadros + 1; }
}
static uint32_t bits(const uint8_t *b, int k) { uint32_t s = 0; for (int i = 0; i < k; i++) for (uint8_t v = b[i]; v; v &= (uint8_t)(v - 1)) s++; return s; }
/* en cada VBL se cierra un cuadro: es donde empieza a trabajar el juego */
static void mide_vbl(struct ng *n)
{
    struct ng_medida *m = &n->med;
    if (n->medt.empezado) {
        uint32_t u = n->medt.cic - n->medt.ocio, s = bits(n->medt.spr, 48), p = bits(n->medt.pals, 32);
        m->cuadros++; m->cpu_ult = u; m->cpu_suma += u;
        if (u > m->cpu_max) m->cpu_max = u;
        if (n->medt.ocio < NGM_CUADRO / 100) m->cuadros_llenos++;
        if (n->medt.cuadro_n > NGM_TOPE) m->cuadros_mal++;
        if (s > m->sprites_max) m->sprites_max = s;
        if (p > m->paletas_max) m->paletas_max = p;
    } else { cero(m, sizeof *m); n->medt.empezado = 1; }
    if (++n->medt.perro > m->perro_max) m->perro_max = n->medt.perro;
    n->medt.cic = n->medt.ocio = n->medt.cuadro_n = 0; cero(n->medt.spr, 48); cero(n->medt.pals, 32);
}
static void mide_escribe(struct ng *n, uint32_t a)               /* el perro guardian no cuenta como trabajo: muchos juegos lo tocan mientras esperan */
{
    if ((a & 0xFE0000) == 0x300000) n->medt.perro = 0; else n->medt.escr++;
}
/* el 68000 espera cuando esta en STOP o cuando una vuelta de un bucle corto acaba con todos los registros como empezo y sin escribir nada:
 * la siguiente hara lo mismo hasta que una interrupcion cambie algo */
static void mide_paso(struct ng *n, uint32_t pc0, int c)
{
    const struct m68k *k = &n->cpu;
    n->medt.cic += (uint32_t)c;
    if (k->parado) { n->medt.ocio += (uint32_t)c; return; }
    n->medt.vuelta += (uint32_t)c;
    if (k->pc > pc0 || pc0 - k->pc > 128) return;
    int igual = n->medt.a_pc == k->pc && n->medt.a_escr == n->medt.escr && n->medt.a_sr == k->sr;
    for (int i = 0; i < 8; i++) {
        if (n->medt.a_r[i] != k->d[i] || n->medt.a_r[8 + i] != k->a[i]) igual = 0;
        n->medt.a_r[i] = k->d[i]; n->medt.a_r[8 + i] = k->a[i];
    }
    if (igual) n->medt.ocio += n->medt.vuelta < n->medt.cic ? n->medt.vuelta : n->medt.cic;   /* una vuelta a caballo de dos cuadros */
    n->medt.a_pc = k->pc; n->medt.a_escr = n->medt.escr; n->medt.a_sr = k->sr; n->medt.vuelta = 0;
}

/* ================================================================ enganches del 68000 */
static uint8_t c_lee8(void *x, uint32_t a) { return ng_lee8((struct ng *)x, a); }
static uint16_t c_lee16(void *x, uint32_t a) { return ng_lee16((struct ng *)x, a); }
static void c_esc8(void *x, uint32_t a, uint8_t v) { struct ng *n = (struct ng *)x; if (n->med_on) mide_escribe(n, a); ng_esc8(n, a, v); }
static void c_esc16(void *x, uint32_t a, uint16_t v) { struct ng *n = (struct ng *)x; if (n->med_on) mide_escribe(n, a); ng_esc16(n, a, v); }
void ng_enlaza(struct ng *n)
{
    n->cpu.ctx = n; n->cpu.lee8 = c_lee8; n->cpu.lee16 = c_lee16; n->cpu.esc8 = c_esc8; n->cpu.esc16 = c_esc16; n->cpu.ack = 0; n->cpu.reset_ext = 0;
    n->cpu.ti = 0; n->cpu.ti_mem = 0; n->cpu.ti_esc = 0;                 /* SOMA_917_PARTIDAS_SEGURAS: el rastreo del 896 no es de la Neo Geo; de una partida, un puntero cualquiera */
    n->z.ctx = n; n->z.lee = z_lee; n->z.esc = z_esc; n->z.ent = z_ent; n->z.sal = z_sal;
}
void ng_reinicia(struct ng *n)
{
    ng_enlaza(n);
    cero(n->ram, sizeof n->ram); cero(n->vram, sizeof n->vram); cero(n->pal, sizeof n->pal); cero(n->rgb, sizeof n->rgb); cero(n->zram, sizeof n->zram);
    n->vram_dir = 0; n->vram_mod = 1; n->lspc_ctrl = 0; n->anim_cont = 0; n->anim_cuadro = 0;
    n->tim_carga = 0; n->tim_cont = TIM_PARADO;
    n->irq_vbl = n->irq_tim = 0; n->irq_ini = 1;                     /* la IRQ3 del arranque */
    n->vec_cart = 0; n->fix_cart = 0; n->pal_banco = 0; n->sombra = 0; n->p_banco = 0; n->sram_bloq = 1;
    chip_reinicia(n);                                                /* SOMA_1406 */
    n->cmd = 0; n->resp = 0; n->nmi_on = 0; n->nmi_pend = 0;
    n->zb[0] = 0x1E; n->zb[1] = 0x0E; n->zb[2] = 0x06; n->zb[3] = 0x02;
    ng_son_reinicia(&n->son);
    z80_reinicia(&n->z);
    n->linea = 0; n->ciclos68 = 0; n->ciclosz = 0; n->cuadros = 0; n->rtc_cont = 0;
    m68k_reinicia(&n->cpu);
}
int ng_carga(struct ng *n, const uint8_t *rom, uint32_t tam, const uint8_t *const *pz, const uint32_t *ptam, int mvs)
{
    struct ng_neo h;
    if (ng_neo_cabecera(rom, tam, &h)) return -1;
    if (!pz || !ng_pieza_valida(NGP_BIOS, pz[NGP_BIOS], ptam[NGP_BIOS])) return -2;
    cero(n, (uint32_t)offsetof(struct ng, pantalla));
    n->neo = h;
    const uint8_t *d = rom + 4096;
    n->p = d; n->p_tam = h.p; d += h.p;
    n->s = h.s ? d : 0; n->s_tam = h.s; d += h.s;
    n->m = h.m ? d : 0; n->m_tam = h.m; d += h.m;
    n->v.a = h.v1 ? d : 0; n->v.a_tam = h.v1; d += h.v1;            /* V1 y V2: el sonido ADPCM (ng_son.c) */
    n->v.b = h.v2 ? d : 0; n->v.b_tam = h.v2; d += h.v2;
    n->c = h.c ? d : 0; n->c_tam = h.c;
    n->bios = pz[NGP_BIOS];
    n->bios_swap = n->bios[4] == 0xC0;                             /* el PC de arranque, $00C0xxxx, leido al reves */
    n->sfix = ng_pieza_valida(NGP_SFIX, pz[NGP_SFIX], ptam[NGP_SFIX]) ? pz[NGP_SFIX] : 0;
    n->sm1 = ng_pieza_valida(NGP_SM1, pz[NGP_SM1], ptam[NGP_SM1]) ? pz[NGP_SM1] : 0;
    n->lo = ng_pieza_valida(NGP_LO, pz[NGP_LO], ptam[NGP_LO]) ? pz[NGP_LO] : 0;
    /* la ROM P: la cabecera de los cartuchos dice "NEO-GEO" en $100 (al reves si los bytes estan cambiados) */
    n->p_swap = h.p > 0x108 && n->p[0x100] == 'E' && n->p[0x101] == 'N';
    chip_elige(n, 0);                                                /* SOMA_1406_NEOGEO_CHIPS */
    n->mvs = mvs;
    ng_rtc_pon(n, 0);                                                /* SOMA_724: el reloj (la hora de verdad la pone quien carga) */
    int k = 0;
    for (int i = 0; h.nombre[i] && k < (int)sizeof n->titulo - 1; i++) n->titulo[k++] = h.nombre[i];
    while (k && n->titulo[k - 1] == ' ') k--;
    n->titulo[k] = 0;
    for (uint32_t i = 0; i < sizeof n->sram; i++) n->sram[i] = 0;
    for (uint32_t i = 0; i < sizeof n->tarjeta; i++) n->tarjeta[i] = 0xFF;
    ng_reinicia(n);
    return 0;
}

void ng_cartucho(struct ng *n, int v) { chip_elige(n, v != 0); chip_reinicia(n); }   /* SOMA_1406 */
int ng_cartucho_dos(const struct ng *n) { return n->sma && (n->sma->ngh == 0x253 || n->sma->ngh == 0x256); }

/* SOMA_1402_NEOGEO_BIOS */
void ng_bios_soma(uint8_t *b, uint8_t *fx)
{
    for (uint32_t i = 0; i < NG_BIOS_TAM; i++) b[i] = i < NG_BIOS_SOMA_TAM ? NG_BIOS_SOMA[i] : 0xFF;
    if (!fx) return;
    cero(fx, NG_SFIX_TAM);
    static const uint8_t COL[4] = { 0x10, 0x18, 0x00, 0x08 };             /* donde esta cada par de columnas de una casilla (ver ng_linea) */
    for (uint32_t c = 0; c < 256; c++) for (uint32_t y = 0; y < 8; y++) for (uint32_t k = 0; k < 4; k++) {
        uint8_t l = PC_LETRA8[c][y];
        fx[c * 32 + COL[k] + y] = (uint8_t)(((l >> (7 - k * 2)) & 1) | ((l >> (6 - k * 2)) & 1) << 4);
    }
}

/* ================================================================ un cuadro */
static int nivel(const struct ng *n) { return n->irq_ini ? 3 : n->irq_tim ? 2 : n->irq_vbl ? 1 : 0; }
static void corre_68k(struct ng *n, int64_t hasta)
{
    int guarda = 0;
    while (n->ciclos68 < hasta && guarda++ < 4096) {
        n->cpu.ipl = nivel(n);
        if (n->deco_traza) n->deco_traza(n->deco_ctx, n->cpu.pc);       /* SOMA_787 */
        uint32_t pc0 = n->cpu.pc; int c = m68k_paso(&n->cpu);
        n->ciclos68 += c;
        if (n->med_on) mide_paso(n, pc0, c);                            /* SOMA_1401 */
    }
    if (n->ciclos68 < hasta) n->ciclos68 = hasta;                  /* la CPU parada (STOP) o atascada: el tiempo sigue */
}
static void corre_z80(struct ng *n, int64_t hasta)
{
    int guarda = 0;
    while (n->ciclosz < hasta && guarda++ < 4096) {
        if (n->nmi_pend && n->nmi_on) { n->nmi_pend = 0; int c = z80_nmi(&n->z); n->ciclosz += c; ng_son_avanza(&n->son, c, &n->v); }
        n->z.irq = ng_son_irq(&n->son);
        if (n->deco_ztraza) n->deco_ztraza(n->deco_ctx, n->z.pc);      /* SOMA_787 */
        int c = z80_paso(&n->z);
        n->ciclosz += c;
        ng_son_avanza(&n->son, c, &n->v);
    }
    if (n->ciclosz < hasta) n->ciclosz = hasta;
}
static void temporizador(struct ng *n)                             /* el temporizador de linea llega a cero */
{
    if (n->lspc_ctrl & 0x10) n->irq_tim = 1;
    n->tim_cont = (n->lspc_ctrl & 0x80) ? n->tim_carga + 1 : TIM_PARADO;
}
void ng_cuadro(struct ng *n)
{
    if (n->deco_cuadro) n->deco_cuadro(n->deco_ctx);                     /* SOMA_1426_NEOGEO_PASOS */
    for (int l = 0; l < LINEAS; l++) {
        n->linea = l;
        int64_t ini = n->ciclos68 - (n->ciclos68 % C68_LINEA), fin = ini + C68_LINEA;
        if (l == VBL) {
            if (n->med_on) mide_vbl(n);                              /* SOMA_1401 */
            n->irq_vbl = 1;
            if (n->lspc_ctrl & 0x40) n->tim_cont = n->tim_carga + 1;
            if (++n->anim_cont > (n->lspc_ctrl >> 8)) { n->anim_cont = 0; n->anim_cuadro++; }
        }
        /* el temporizador cuenta pixeles (dos ciclos del 68000 cada uno): si llega a cero en esta linea, la IRQ2 cae en su sitio */
        int px = 0;
        while (n->tim_cont >= 0 && px + n->tim_cont < 384) {
            px += (int)n->tim_cont;
            corre_68k(n, ini + (int64_t)px * 2);
            temporizador(n);                                         /* recarga con carga + 1 (al menos 1) o se para */
        }
        if (n->tim_cont >= 0) n->tim_cont -= 384 - px;
        corre_68k(n, fin);
        corre_z80(n, (int64_t)(l + 1) * CZ_LINEA + (int64_t)n->cuadros * LINEAS * CZ_LINEA);
        if (l >= PRIMERA && l < PRIMERA + NG_ALTO) { if (n->med_on) mide_linea(n, l - PRIMERA); ng_linea(n, l - PRIMERA); }
    }
    n->rtc_cont++;
    n->rtc.us += 16896;                                                  /* SOMA_724: un cuadro de la Neo Geo (59,19 Hz) */
    while (n->rtc.us >= 1000000) { n->rtc.us -= 1000000; rtc_segundo(n); }
    n->cuadros++;
}

/* ================================================================ partidas guardadas */
#define EST_HASTA ((uint32_t)offsetof(struct ng, p))
/* SOMA_1406: detras va lo del chip del cartucho. Las partidas de antes, sin esa parte, valen si el juego no lleva chip */
#define EST_VIEJA (8 + EST_HASTA)
uint32_t ng_estado_tam(void) { return EST_VIEJA + (uint32_t)sizeof(struct ng_chip_est); }
uint32_t ng_estado_guarda(const struct ng *n, uint8_t *b, uint32_t cap)
{
    uint32_t t = ng_estado_tam();
    if (cap < t) return 0;
    uint32_t m = EST_MAGIA; cp(b, &m, 4); cp(b + 4, &t, 4); cp(b + 8, n, EST_HASTA); cp(b + EST_VIEJA, &n->ce, sizeof n->ce);
    return t;
}
int ng_estado_carga(struct ng *n, const uint8_t *b, uint32_t len)
{
    uint32_t m, t;
    if (len < 8) return -1;
    cp(&m, b, 4); cp(&t, b + 4, 4);
    if (m != EST_MAGIA || len < t || (t != ng_estado_tam() && (t != EST_VIEJA || n->chip))) return -1;
    char tit[40]; cp(tit, b + 8 + offsetof(struct ng, titulo), sizeof tit);   /* que sea del mismo juego */
    for (int i = 0; i < 40; i++) { if (tit[i] != n->titulo[i]) return -1; if (!tit[i]) break; }
    uint16_t man[2] = { n->mandos[0], n->mandos[1] }; int mvs = n->mvs, frec = n->son.frec_salida;
    cp(n, b + 8, EST_HASTA);
    if (t != EST_VIEJA) cp(&n->ce, b + EST_VIEJA, sizeof n->ce);
    n->ce.base &= 0xFFFFFEu;                                         /* SOMA_1406: p16 no lee fuera de la ROM; lo demas vale cualquier cosa */
    ng_enlaza(n);
    n->mandos[0] = man[0]; n->mandos[1] = man[1]; n->mvs = mvs;
    n->titulo[sizeof n->titulo - 1] = 0;
    if (n->linea < 0 || n->linea >= LINEAS) n->linea = 0;
    if (n->ciclos68 < 0) n->ciclos68 = 0;
    if (n->ciclosz < 0) n->ciclosz = 0;
    n->cuadros = (uint64_t)(n->ciclos68 / ((int64_t)C68_LINEA * LINEAS));   /* los dos relojes, otra vez juntos */
    n->ciclosz = (int64_t)n->cuadros * LINEAS * CZ_LINEA;
    n->p_banco &= 7; n->pal_banco &= 1;
    if (n->tim_cont < TIM_PARADO) n->tim_cont = TIM_PARADO;
    ng_son_sanea(&n->son);
    ng_son_pon_salida(&n->son, frec);
    for (int b = 0; b < 2; b++) for (int i = 0; i < 4096; i++) n->rgb[b][i] = ng_color(n->pal[b][i]);
    return 0;
}
