/* SOMA_713_NGP: ver ngp.h */
#include "ngp.h"
#include "../fonts/font_classic.h"

#define TICS_LINEA 515                 /* estados de la CPU (6,144 MHz) por linea */
static void cp(void *d, const void *o, uint32_t n) { uint8_t *a = (uint8_t *)d; const uint8_t *b = (const uint8_t *)o; while (n--) *a++ = *b++; }
static void cero(void *d, uint32_t n) { uint8_t *a = (uint8_t *)d; while (n--) *a++ = 0; }
static uint8_t r8(struct ngp *g, uint32_t a) { return ngp_lee(g, a); }
static uint32_t r32(struct ngp *g, uint32_t a) { return (uint32_t)r8(g, a) | (uint32_t)r8(g, a + 1) << 8 | (uint32_t)r8(g, a + 2) << 16 | (uint32_t)r8(g, a + 3) << 24; }
static void w8(struct ngp *g, uint32_t a, uint8_t v) { ngp_esc(g, a, v); }
static void w32(struct ngp *g, uint32_t a, uint32_t v) { for (int i = 0; i < 4; i++) w8(g, a + (uint32_t)i, (uint8_t)(v >> (8 * i))); }

/* ---------------------------------------------------------------- interrupciones y micro DMA */
static void dma_paso(struct ngp *g, int ch)
{
    struct tlcs900 *c = &g->cpu;
    int modo = (c->dmam[ch] >> 2) & 7, t = c->dmam[ch] & 3;
    int n = t == 0 ? 1 : t == 1 ? 2 : 4;
    if (t > 2) t = 2;
    if (modo <= 4) {
        uint32_t s = c->dmas[ch], d = c->dmad[ch];
        if (t == 0) tl_esc8(c, d, tl_lee8(c, s)); else if (t == 1) tl_esc16(c, d, tl_lee16(c, s)); else tl_esc32(c, d, tl_lee32(c, s));
        switch (modo) {
        case 0: c->dmad[ch] += (uint32_t)n; break;
        case 1: c->dmad[ch] -= (uint32_t)n; break;
        case 2: c->dmas[ch] += (uint32_t)n; break;
        case 3: c->dmas[ch] -= (uint32_t)n; break;
        default: break;
        }
    } else if (modo == 5) c->dmas[ch]++;
    c->dmac[ch]--;
    if (c->dmac[ch] == 0) {
        tl_interrupcion(c, r32(g, 0x6FB8 + (uint32_t)(14 + ch) * 4), 7);
        g->hdma[ch] = 0; g->io[0x7C + ch] = 0;
    }
}
static void revisa(struct ngp *g)
{
    static const uint8_t IDX[8] = { 5, 6, 7, 8, 9, 10, 11, 12 };
    static const uint8_t REG[8] = { 0x71, 0x71, 0x73, 0x73, 0x74, 0x74, 0x77, 0x77 };
    int iff = TL_IFF(&g->cpu);
    for (int k = 0; k < 8; k++) {
        int i = IDX[k]; if (!g->ipend[i]) continue;
        int pr = (g->io[REG[k]] >> ((k & 1) ? 4 : 0)) & 7;
        if (pr && pr != 7 && iff <= pr) {
            g->ipend[i] = 0;
            tl_interrupcion(&g->cpu, r32(g, 0x6FB8 + (uint32_t)i * 4), pr);
            return;
        }
    }
}
static void pide(struct ngp *g, int idx, uint8_t vec)        /* la interrupcion, o la micro DMA que espera ese vector */
{
    for (int ch = 0; ch < 4; ch++) if (g->hdma[ch] && g->hdma[ch] == vec) { dma_paso(g, ch); return; }
    g->ipend[idx] = 1;
    revisa(g);
}

/* ---------------------------------------------------------------- el reloj (desde el 1 de enero de 2000, al ritmo del juego) */
static uint8_t bcd(int v) { return (uint8_t)((v / 10) << 4 | (v % 10)); }
static uint8_t rtc(struct ngp *g, uint32_t a)
{
    uint64_t s = g->cuadros / 60;
    int seg = (int)(s % 60), min = (int)(s / 60 % 60), hora = (int)(s / 3600 % 24);
    uint64_t dias = s / 86400;
    int anyo = 0, mes = 0;
    static const uint8_t DM[12] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };
    for (;;) { int b = (anyo % 4 == 0) ? 366 : 365; if (dias < (uint64_t)b) break; dias -= (uint64_t)b; anyo++; if (anyo > 99) anyo = 0; }
    for (;;) { int d = DM[mes] + (mes == 1 && anyo % 4 == 0); if (dias < (uint64_t)d) break; dias -= (uint64_t)d; mes++; }
    int dsem = (int)((s / 86400 + 6) % 7);              /* 1-1-2000 fue sabado */
    switch (a) {
    case 0x91: return bcd(anyo);
    case 0x92: return bcd(mes + 1);
    case 0x93: return bcd((int)dias + 1);
    case 0x94: return bcd(hora);
    case 0x95: return bcd(min);
    case 0x96: return bcd(seg);
    case 0x97: return (uint8_t)((anyo % 4) << 4 | dsem);
    default: return 0;
    }
}

/* ---------------------------------------------------------------- el T6W28 */
static const int VOL[16] = { 8191, 6506, 5168, 4105, 3261, 2590, 2057, 1634, 1298, 1031, 819, 650, 516, 410, 326, 0 };
static void son_izq(struct ngp *g, uint8_t v)
{
    if (v & 0x80) g->latch_l = v;
    int i = (g->latch_l >> 5) & 3;
    if (g->latch_l & 0x10) { if (i < 3) g->sq[i].vol_l = VOL[v & 15]; else g->ruido_l = VOL[v & 15]; }
    else if (i < 3) {
        if (v & 0x80) g->sq[i].periodo = (uint16_t)((g->sq[i].periodo & 0x3F0) | (v & 15));
        else g->sq[i].periodo = (uint16_t)((g->sq[i].periodo & 15) | (v & 0x3F) << 4);
    }
}
static void son_dch(struct ngp *g, uint8_t v)
{
    if (v & 0x80) g->latch_r = v;
    int i = (g->latch_r >> 5) & 3;
    if (g->latch_r & 0x10) { if (i < 3) g->sq[i].vol_r = VOL[v & 15]; else g->ruido_r = VOL[v & 15]; }
    else if (i == 2) {
        if (v & 0x80) g->ruido_extra = (uint16_t)((g->ruido_extra & 0x3F0) | (v & 15));
        else g->ruido_extra = (uint16_t)((g->ruido_extra & 15) | (v & 0x3F) << 4);
    } else if (i == 3) { g->ruido_sel = v & 3; g->ruido_toma = (v & 4) != 0; g->ruido_lfsr = 0x4000; }
}
static void son_paso(struct ngp *g)                  /* 192 kHz: un paso de los contadores */
{
    for (int i = 0; i < 3; i++) {
        struct t6w28_osc *o = &g->sq[i];
        if (--o->cnt <= 0) { o->cnt = o->periodo ? o->periodo : 1; o->fase ^= 1; }
    }
    if (--g->ruido_cnt <= 0) {
        int p = g->ruido_sel == 0 ? 16 : g->ruido_sel == 1 ? 32 : g->ruido_sel == 2 ? 64 : (g->ruido_extra ? g->ruido_extra : 1);
        g->ruido_cnt = p * 2;
        int fb = g->ruido_toma ? ((g->ruido_lfsr ^ (g->ruido_lfsr >> 1)) & 1) : (g->ruido_lfsr & 1);
        g->ruido_sal = g->ruido_lfsr & 1;
        g->ruido_lfsr = (uint16_t)((g->ruido_lfsr >> 1) | fb << 14);
    }
}
static void son_linea(struct ngp *g)
{
    if (g->frec <= 0) return;
    /* 515 estados de CPU = 257,5 del Z80 = 16,1 pasos de 192 kHz; las muestras a frec */
    g->son_frac += (uint32_t)g->frec * TICS_LINEA;
    while (g->son_frac >= 6144000u) {
        g->son_frac -= 6144000u;
        for (int k = 0; k < 4; k++) son_paso(g);        /* 192000 / 48000 */
        int32_t l = 0, r = 0;
        if (g->son_on) {
            for (int i = 0; i < 3; i++) { int s = g->sq[i].fase ? 1 : -1; l += s * g->sq[i].vol_l; r += s * g->sq[i].vol_r; }
            int s = g->ruido_sal ? 1 : -1; l += s * g->ruido_l; r += s * g->ruido_r;
        }
        l += ((int)g->dac_l - 0x80) * 40; r += ((int)g->dac_r - 0x80) * 40;
        if (g->n < 4096) { g->buf[g->n * 2] = (int16_t)(l > 32767 ? 32767 : l < -32768 ? -32768 : l); g->buf[g->n * 2 + 1] = (int16_t)(r > 32767 ? 32767 : r < -32768 ? -32768 : r); g->n++; }
    }
}

/* ---------------------------------------------------------------- el K2GE */
static uint8_t k2_lee(struct ngp *g, uint32_t a)
{
    if (a >= 0xA000) return g->chr[a - 0xA000];
    if (a >= 0x9000) return g->scr[a - 0x9000];
    if (a >= 0x8C00 && a < 0x8C40) return g->sprc[a - 0x8C00];
    if (a >= 0x8800 && a < 0x8900) return g->spr[a - 0x8800];
    if (a >= 0x8200 && a < 0x8400) return g->pal[a - 0x8200];
    switch (a) {
    case 0x8008: return (uint8_t)((TICS_LINEA - (int)g->t_linea) >> 2);
    case 0x8009: return (uint8_t)g->linea;
    case 0x8010: return (uint8_t)((g->c_ovr ? 0x80 : 0) | (g->blnk ? 0x40 : 0));
    case 0x87E2: return g->k2ge_modo;
    default: return a < 0x8200 ? g->vreg[a - 0x8000] : 0;
    }
}
static void k2_esc(struct ngp *g, uint32_t a, uint8_t v)
{
    if (a >= 0xA000) { g->chr[a - 0xA000] = v; return; }
    if (a >= 0x9000) { g->scr[a - 0x9000] = v; return; }
    if (a >= 0x8C00 && a < 0x8C40) { g->sprc[a - 0x8C00] = v & 15; return; }
    if (a >= 0x8800 && a < 0x8900) { g->spr[a - 0x8800] = v; return; }
    if (a >= 0x8200 && a < 0x8400) { g->pal[a - 0x8200] = v; return; }
    if (a == 0x87E2) { g->k2ge_modo = v & 0x80; return; }
    if (a >= 0x8200) return;
    switch (a) {
    case 0x8000: v &= 0xC0; break;
    case 0x8012: v &= 0x87; break;
    case 0x8030: v &= 0x80; break;
    case 0x8118: v &= 0xC7; break;
    default: if (a >= 0x8100 && a < 0x8118) v &= 7; break;
    }
    g->vreg[a - 0x8000] = v;
}
static void toma(struct ngp *g)                        /* lo que el K2GE toma al principio de la linea */
{
    uint8_t *R = g->vreg;
    g->wx = R[2]; g->wy = R[3]; g->ww = R[4]; g->wh = R[5];
    g->s1x = R[0x32]; g->s1y = R[0x33]; g->s2x = R[0x34]; g->s2y = R[0x35];
    g->spx = R[0x20]; g->spy = R[0x21]; g->cambia = R[0x30] & 0x80; g->bgc = R[0x118];
    g->oowc = R[0x12] & 7; g->neg = R[0x12] & 0x80;
}
static uint32_t rgb12(uint16_t c) { uint32_t r = c & 15, gg = (c >> 4) & 15, b = (c >> 8) & 15; return (r * 17) << 16 | (gg * 17) << 8 | (b * 17); }
static uint16_t palw(const struct ngp *g, int o) { return (uint16_t)(g->pal[o] | g->pal[o + 1] << 8); }
static uint16_t gris(const struct ngp *g, uint8_t tono) { (void)g; uint16_t x = (uint16_t)((tono & 7) << 1); return (uint16_t)(~(x | x << 4 | x << 8) & 0xFFF); }
static void pon_patron(struct ngp *g, uint16_t *lin, uint8_t *z, int x, int tile, int fila, int espejo, int paleta, int prof, int pal_base, int mono_hi, const uint8_t *mono)
{
    if (x > 0xF8) x -= 256;
    if (x >= NGP_ANCHO) return;
    uint16_t d = (uint16_t)(g->chr[(tile * 16 + fila * 2) & 0x1FFF] | g->chr[(tile * 16 + fila * 2 + 1) & 0x1FFF] << 8);
    int izq = g->wx, der = g->wx + g->ww; if (der > NGP_ANCHO) der = NGP_ANCHO;
    for (int i = 0; i < 8; i++) {
        int px = x + i; if (px < izq || px >= der || px < 0) continue;
        int k = espejo ? i : 7 - i;
        int idx = (d >> (2 * k)) & 3;
        if (!idx || prof <= z[px]) continue;
        z[px] = (uint8_t)prof;
        uint16_t c = mono ? gris(g, mono[(mono_hi ? 3 : 0) + idx - 1]) : palw(g, pal_base + paleta * 8 + idx * 2);
        lin[px] = g->neg ? (uint16_t)(~c & 0xFFF) : c;
    }
}
static void dibuja_linea(struct ngp *g, int y)
{
    uint16_t lin[NGP_ANCHO]; uint8_t z[256];
    int mono = g->k2ge_modo != 0;
    cero(z, sizeof z);
    uint16_t fuera = mono ? gris(g, g->oowc) : palw(g, 0x1F0 + g->oowc * 2);
    if (g->neg) fuera = (uint16_t)(~fuera & 0xFFF);
    for (int x = 0; x < NGP_ANCHO; x++) lin[x] = fuera;
    if (y >= g->wy && y < g->wy + g->wh) {
        uint16_t fondo = 0x0FFF;
        if (mono) { if ((g->bgc & 0xC0) == 0x80) fondo = gris(g, g->bgc); }
        else fondo = palw(g, 0x1E0 + (g->bgc & 7) * 2);
        if (g->neg) fondo = (uint16_t)(~fondo & 0xFFF);
        int der = g->wx + g->ww; if (der > NGP_ANCHO) der = NGP_ANCHO;
        for (int x = g->wx; x < der; x++) lin[x] = fondo;
        for (int p = 0; p < 2; p++) {                       /* el de detras y el de delante */
            int plano = (p == 0) ? (g->cambia ? 1 : 2) : (g->cambia ? 2 : 1);
            int prof = p == 0 ? 3 : 5;
            uint8_t sx = plano == 1 ? g->s1x : g->s2x, sy = plano == 1 ? g->s1y : g->s2y;
            uint8_t l = (uint8_t)(y + sy); int fila = l & 7;
            int base = plano == 1 ? 0 : 0x800;
            for (int i = 0; i < 32; i++) {
                int o = base + ((i + ((l >> 3) << 5)) << 1);
                uint16_t d = (uint16_t)(g->scr[o] | g->scr[o + 1] << 8);
                pon_patron(g, lin, z, (uint8_t)((i << 3) - sx), d & 0x1FF, (d & 0x4000) ? 7 - fila : fila, d & 0x8000,
                           (d >> 9) & 15, prof, plano == 1 ? 0x80 : 0x100, d & 0x2000, mono ? &g->vreg[plano == 1 ? 0x108 : 0x110] : 0);
            }
        }
        int ux = 0, uy = 0;
        for (int s = 0; s < 64; s++) {
            uint16_t d = (uint16_t)(g->spr[s * 4] | g->spr[s * 4 + 1] << 8);
            int x = g->spr[s * 4 + 2], yy = g->spr[s * 4 + 3];
            int pri = (d >> 11) & 3;
            if (d & 0x0400) x = ux + x;
            if (d & 0x0200) yy = uy + yy;
            ux = x; uy = yy;
            if (!pri) continue;
            x += g->spx; yy += g->spy;
            x = (x > 248 && x < 256) ? x - 256 : (x & 0xFF);
            yy = (yy > 248 && yy < 256) ? yy - 256 : (yy & 0xFF);
            if (y < yy || y > yy + 7) continue;
            int fila = (y - yy) & 7;
            pon_patron(g, lin, z, (uint8_t)x, d & 0x1FF, (d & 0x4000) ? 7 - fila : fila, d & 0x8000, g->sprc[s] & 15, pri << 1, 0,
                       d & 0x2000, mono ? &g->vreg[0x100] : 0);
        }
    }
    uint32_t *o = g->destino + y * NGP_ANCHO;
    for (int x = 0; x < NGP_ANCHO; x++) o[x] = rgb12(lin[x]);
}

/* ---------------------------------------------------------------- el mapa de la CPU */
uint8_t ngp_lee(struct ngp *g, uint32_t a)
{
    a &= 0xFFFFFF;
    if (a >= 0x200000 && a < 0x400000) { uint32_t o = a - 0x200000; return o < g->rom_tam ? g->rom[o] : 0xFF; }
    if (a >= 0xFF0000) return g->bios[a & 0xFFFF];
    if (a >= 0x4000 && a < 0x8000) return g->ram[a - 0x4000];
    if (a >= 0x8000 && a < 0xC000) return k2_lee(g, a);
    if (a >= 0x800000 && a < 0xA00000) { uint32_t o = 0x200000 + (a - 0x800000); return o < g->rom_tam ? g->rom[o] : 0xFF; }
    if (a < 0x100) {
        switch (a) {
        case 0x20: return g->io[0x20];
        case 0x29: return g->io[0x29];
        case 0x50: return g->io[0x50];
        case 0x71: return (uint8_t)((g->ipend[5] ? 0x08 : 0) | (g->ipend[6] ? 0x80 : 0));
        case 0x73: return (uint8_t)((g->ipend[7] ? 0x08 : 0) | (g->ipend[8] ? 0x80 : 0));
        case 0x74: return (uint8_t)((g->ipend[9] ? 0x08 : 0) | (g->ipend[10] ? 0x80 : 0));
        case 0x77: return (uint8_t)((g->ipend[11] ? 0x08 : 0) | (g->ipend[12] ? 0x80 : 0));
        case 0xBC: return g->com;
        default:
            if (a >= 0x90 && a <= 0x97) return rtc(g, a);
            if (a >= 0x21 && a <= 0x28) return 4;
            return 0;
        }
    }
    return 0;
}
void ngp_esc(struct ngp *g, uint32_t a, uint8_t v)
{
    a &= 0xFFFFFF;
    if (a >= 0x4000 && a < 0x8000) { g->ram[a - 0x4000] = v; return; }
    if (a >= 0x8000 && a < 0xC000) { k2_esc(g, a, v); return; }
    if (a >= 0x100) return;                                    /* la ROM y la flash se escriben por la BIOS */
    switch (a) {
    case 0x20:
        g->io[0x20] = v;
        for (int i = 0; i < 4; i++) if (!(v >> i & 1)) g->tcont[i] = 0;
        return;
    case 0x22: g->tumbral[0] = v; return;
    case 0x23: g->tumbral[1] = v; return;
    case 0x24: g->io[0x24] = v; return;
    case 0x25: g->io[0x25] = v & 0x33; return;
    case 0x26: g->tumbral[2] = v; return;
    case 0x27: g->tumbral[3] = v; return;
    case 0x28: g->io[0x28] = v; return;
    case 0x29: g->io[0x29] = v; return;
    case 0x50: g->io[0x50] = v; return;
    case 0xB2: g->io[0xB2] = v & 1; return;
    case 0xB8: if (v == 0x55) g->son_on = 1; else if (v == 0xAA) g->son_on = 0; return;
    case 0xB9: if (v == 0x55) g->z80_on = 1; else if (v == 0xAA) { g->z80_on = 0; z80_reinicia(&g->z); } return;
    case 0xBA: if (g->z80_on) z80_nmi(&g->z); return;
    case 0xBC: g->com = v; return;
    case 0xA0: if (!g->z80_on) son_dch(g, v); return;
    case 0xA1: if (!g->z80_on) son_izq(g, v); return;
    case 0xA2: if (!g->z80_on) g->dac_l = v; return;
    case 0xA3: if (!g->z80_on) g->dac_r = v; return;
    default: break;
    }
    if (a >= 0x70 && a <= 0x7F) {
        if (a == 0x71) { if (!(v & 0x08)) g->ipend[5] = 0; if (!(v & 0x80)) g->ipend[6] = 0; }
        if (a == 0x73) { if (!(v & 0x08)) g->ipend[7] = 0; if (!(v & 0x80)) g->ipend[8] = 0; }
        if (a == 0x74) { if (!(v & 0x08)) g->ipend[9] = 0; if (!(v & 0x80)) g->ipend[10] = 0; }
        if (a == 0x77) { if (!(v & 0x08)) g->ipend[11] = 0; if (!(v & 0x80)) g->ipend[12] = 0; }
        if (a >= 0x7C) g->hdma[a - 0x7C] = v;
        g->io[a] = v;
        revisa(g);
        return;
    }
    g->io[a] = v;
}

/* ---------------------------------------------------------------- el Z80 */
static uint8_t z_lee(void *x, uint16_t a)
{
    struct ngp *g = (struct ngp *)x;
    if (a < 0x1000) return g->ram[0x3000 + a];
    if (a == 0x8000) return g->com;
    return 0;
}
static void z_esc(void *x, uint16_t a, uint8_t v)
{
    struct ngp *g = (struct ngp *)x;
    if (a < 0x1000) { g->ram[0x3000 + a] = v; return; }
    switch (a) {
    case 0x8000: g->com = v; return;
    case 0x4001: son_izq(g, v); return;
    case 0x4000: son_dch(g, v); return;
    case 0xC000: pide(g, 6, 0x0C); return;
    default: return;
    }
}
static uint8_t z_ent(void *x, uint16_t p) { (void)x; (void)p; return 0; }
static void z_sal(void *x, uint16_t p, uint8_t v) { (void)p; (void)v; ((struct ngp *)x)->z.irq = 0; }

/* ---------------------------------------------------------------- temporizadores (por estados de la CPU) */
static void temporizadores(struct ngp *g, int tics)
{
    static const uint32_t T1 = 8 * 32, T4 = 32 * 32, T16 = 128 * 32, T256 = 2048 * 32;
    uint8_t trun = g->io[0x20], m01 = g->io[0x24], m23 = g->io[0x28];
    g->treloj[0] += (uint32_t)tics; g->treloj[1] += (uint32_t)tics; g->treloj[2] += (uint32_t)tics; g->treloj[3] += (uint32_t)tics;
    g->t0 = 0; g->t2 = 0;
    if (trun & 1) {
        uint32_t p = 0;
        switch (m01 & 3) { case 0: if (g->hint) { g->tcont[0]++; g->hint = 0; } g->treloj[0] = 0; break; case 1: p = T1; break; case 2: p = T4; break; default: p = T16; break; }
        if (p) while (g->treloj[0] >= p) { g->tcont[0]++; g->treloj[0] -= p; }
        if (g->tumbral[0] && g->tcont[0] >= g->tumbral[0]) { g->tcont[0] = 0; g->t0 = 1; pide(g, 7, 0x10); }
    }
    if (trun & 2) {
        uint32_t p = 0;
        switch ((m01 >> 2) & 3) { case 0: g->tcont[1] = (uint8_t)(g->tcont[1] + g->t0); g->treloj[1] = 0; break; case 1: p = T1; break; case 2: p = T16; break; default: p = T256; break; }
        if (p) while (g->treloj[1] >= p) { g->tcont[1]++; g->treloj[1] -= p; }
        if (g->tumbral[1] && g->tcont[1] >= g->tumbral[1]) { g->tcont[1] = 0; pide(g, 8, 0x11); }
    }
    if (trun & 4) {
        uint32_t p = 0;
        switch (m23 & 3) { case 0: break; case 1: p = T1 / 2; break; case 2: p = T4; break; default: p = T16; break; }
        if (p) while (g->treloj[2] >= p) { g->tcont[2]++; g->treloj[2] -= p; }
        if (g->tumbral[2] && g->tcont[2] >= g->tumbral[2]) { g->tcont[2] = 0; g->t2 = 1; pide(g, 9, 0x12); }
    }
    if (trun & 8) {
        uint32_t p = 0;
        switch ((m23 >> 2) & 3) { case 0: g->tcont[3] = (uint8_t)(g->tcont[3] + g->t2); g->treloj[3] = 0; break; case 1: p = T1; break; case 2: p = T16; break; default: p = T256; break; }
        if (p) while (g->treloj[3] >= p) { g->tcont[3]++; g->treloj[3] -= p; }
        if (g->tumbral[3] && g->tcont[3] >= g->tumbral[3]) { g->tcont[3] = 0; g->z.irq = 1; pide(g, 10, 0x13); }
    }
}

/* ---------------------------------------------------------------- la BIOS propia */
enum { V_APAGA = 0xFF27A2, V_RELOJ = 0xFF1440, V_PRIO = 0xFF1222, V_FUENTE = 0xFF8D8A, V_FLASH = 0xFF6FD8, V_FLASH_TODO = 0xFF7042,
       V_FLASH_BLQ = 0xFF7082, V_COM_DATO = 0xFF2C86, V_COM_LEE = 0xFF2CB4, V_COM_EST1 = 0xFF2D3A, V_COM_EST2 = 0xFF2D4E,
       V_COM_BUF1 = 0xFF2D6C, V_COM_BUF2 = 0xFF2D85 };
static const uint32_t TABLA[0x1B] = {
    0xFF27A2, 0xFF1030, 0xFF1440, 0xFF12B4, 0xFF1222, 0xFF8D8A, 0xFF6FD8, 0xFF7042, 0xFF7082, 0xFF149B, 0xFF1033, 0xFF1487, 0xFF731F,
    0xFF70CA, 0xFF17C4, 0xFF1032, 0xFF2BBD, 0xFF2C0C, 0xFF2C44, 0xFF2C86, 0xFF2CB4, 0xFF2D27, 0xFF2D33, 0xFF2D3A, 0xFF2D4E, 0xFF2D6C,
    0xFF2D85 };
static void hace_bios(struct ngp *g)
{
    cero(g->bios, sizeof g->bios);
    for (int i = 0; i < 0x1B; i++) {
        uint32_t v = TABLA[i];
        for (int k = 0; k < 4; k++) g->bios[0xFE00 + i * 4 + k] = (uint8_t)(v >> (8 * k));
        g->bios[v & 0xFFFF] = 0x1F;                                       /* la llamada se hace en C */
    }
    for (int c = 32; c < 128; c++) for (int f = 0; f < 8; f++) g->bios[0x8DCF + c * 8 + f] = font_glyph_classic[c - 32][f];   /* la fuente del sistema */
    g->bios[0x23DF] = 0x07;                                               /* RETI: la interrupcion por defecto */
    g->bios[0xFFFE] = 0x68; g->bios[0xFFFF] = 0xFE;                       /* JR $ */
}
static uint32_t *xr3(struct ngp *g, int r) { return &g->cpu.banco[3][r]; }   /* XWA3 XBC3 XDE3 XHL3 */
static void ra3(struct ngp *g, uint8_t v) { *xr3(g, 0) = (*xr3(g, 0) & ~0xFFu) | v; }
static void bios_llamada(void *x)
{
    struct ngp *g = (struct ngp *)x;
    struct tlcs900 *c = &g->cpu;
    uint32_t dir = (c->pc - 1) & 0xFFFFFF;
    if ((dir & 0xFF0000) != 0xFF0000) return;
    uint8_t a3 = (uint8_t)*xr3(g, 0), b3 = (uint8_t)(*xr3(g, 1) >> 8), c3 = (uint8_t)*xr3(g, 1);
    switch (dir) {
    case V_APAGA: c->pc = dir; c->parado = 1; return;                      /* se queda aqui */
    case V_RELOJ: { uint32_t d = *xr3(g, 3); if (d < 0xC000) for (int i = 0; i < 7; i++) w8(g, d + (uint32_t)i, rtc(g, 0x91 + (uint32_t)i)); break; }
    case V_PRIO: {
        static const uint8_t REG[10] = { 0x70, 0x71, 0x73, 0x73, 0x74, 0x74, 0x79, 0x79, 0x7A, 0x7A };
        if (c3 < 10) {
            uint8_t r = REG[c3], v = g->io[r];
            int alto = c3 & 1;
            v = alto ? (uint8_t)((v & 0x0F) | (b3 & 7) << 4) : (uint8_t)((v & 0xF0) | (b3 & 7));
            w8(g, r, v);
        }
        break; }
    case V_FUENTE: {                                                       /* la fuente en las casillas 0-255 con los colores de RA3 */
        int ca = a3 & 3, cb = a3 >> 4 & 3;
        for (int i = 0; i < 0x800; i++) {
            uint8_t f = g->bios[0x8DCF + i]; uint16_t w = 0;
            for (int b = 0; b < 8; b++) w = (uint16_t)(w << 2 | ((f << b & 0x80) ? ca : cb));
            g->chr[i * 2] = (uint8_t)w; g->chr[i * 2 + 1] = (uint8_t)(w >> 8);
        }
        break; }
    case V_FLASH: {                                                        /* copia BC3 * 256 bytes de (XHL3) a la flash (XDE3) */
        uint32_t o = (*xr3(g, 2) & 0x1FFFFF) + (a3 == 1 ? 0x200000u : 0), n = (*xr3(g, 1) & 0xFFFF) * 256u, s = *xr3(g, 3);
        for (uint32_t i = 0; i < n; i++) if (o + i < g->rom_tam) g->rom[o + i] = r8(g, s + i);
        g->sram_sucia = 1; ra3(g, 0);
        break; }
    case V_FLASH_TODO: ra3(g, 0); break;
    case V_FLASH_BLQ: {                                                    /* borra un bloque (los de 64 KB, y los pequenos del final) */
        uint32_t base = a3 == 1 ? 0x200000u : 0, blq = b3, ini, tam;
        uint32_t total = g->rom_tam > 0x200000 ? 0x200000 : g->rom_tam;
        uint32_t grandes = total / 0x10000;
        if (blq + 1 < grandes) { ini = blq * 0x10000; tam = 0x10000; }
        else {                                                             /* el ultimo de 64 KB: 32, 8, 8 y 16 KB */
            uint32_t k = blq - (grandes ? grandes - 1 : 0), fin = (grandes ? grandes - 1 : 0) * 0x10000;
            static const uint32_t P[4] = { 0x8000, 0x2000, 0x2000, 0x4000 };
            ini = fin; for (uint32_t i = 0; i < k && i < 4; i++) ini += P[i];
            tam = k < 4 ? P[k] : 0;
        }
        for (uint32_t i = 0; i < tam; i++) if (base + ini + i < g->rom_tam) g->rom[base + ini + i] = 0xFF;
        g->sram_sucia = 1; ra3(g, 0);
        break; }
    case 0xFF149B: case 0xFF1487: case 0xFF70CA: case 0xFF2BBD: ra3(g, 0); break;
    case V_COM_DATO: ra3(g, 0); break;
    case V_COM_LEE: ra3(g, 1); break;                                      /* no hay cable: vacio */
    case V_COM_EST1: case V_COM_EST2: *xr3(g, 0) &= ~0xFFFFu; break;
    case V_COM_BUF1: case V_COM_BUF2: break;
    case 0xFF2D27: w8(g, 0xB2, 0); break;
    case 0xFF2D33: w8(g, 0xB2, 1); break;
    default: break;
    }
    c->pc = tl_lee32(c, c->gpr[3]) & 0xFFFFFF; c->gpr[3] += 4;             /* RET */
}
static void cambio_iff(void *x) { revisa((struct ngp *)x); }
static uint8_t c_lee(void *x, uint32_t a) { return ngp_lee((struct ngp *)x, a); }
static void c_esc(void *x, uint32_t a, uint8_t v) { ngp_esc((struct ngp *)x, a, v); }
static void enlaza(struct ngp *g)
{
    g->cpu.ctx = g; g->cpu.lee = c_lee; g->cpu.esc = c_esc; g->cpu.hle = bios_llamada; g->cpu.swi = 0; g->cpu.ei = cambio_iff;
    g->z.ctx = g; g->z.lee = z_lee; g->z.esc = z_esc; g->z.ent = z_ent; g->z.sal = z_sal;
    g->destino = g->pantalla;
}

/* ---------------------------------------------------------------- carga, reinicio y cuadro */
void ngp_reinicia(struct ngp *g)
{
    uint8_t *R = g->rom;
    cero(g->ram, sizeof g->ram); cero(g->io, sizeof g->io); cero(g->vreg, sizeof g->vreg); cero(g->pal, sizeof g->pal);
    cero(g->spr, sizeof g->spr); cero(g->sprc, sizeof g->sprc); cero(g->scr, sizeof g->scr); cero(g->chr, sizeof g->chr);
    cero(g->tcont, 4); cero(g->tumbral, 4); cero(g->treloj, sizeof g->treloj); cero(g->ipend, sizeof g->ipend); cero(g->hdma, 4);
    g->t0 = g->t2 = g->hint = 0; g->linea = 0; g->blnk = g->c_ovr = 0; g->t_linea = 0;
    g->z80_on = 0; g->son_on = 1; g->com = 0; g->z80_t = 0;
    cero(g->sq, sizeof g->sq); for (int i = 0; i < 3; i++) g->sq[i].vol_l = g->sq[i].vol_r = 0;
    g->ruido_sel = 0; g->ruido_toma = 0; g->ruido_extra = 0; g->ruido_lfsr = 0x4000; g->ruido_cnt = 0; g->ruido_l = g->ruido_r = 0; g->ruido_sal = 0;
    g->latch_l = g->latch_r = 0; g->dac_l = g->dac_r = 0x80; g->son_frac = 0;
    g->flash_cmd = g->flash_estado = 0; g->cuadros = 0; g->n = 0;
    hace_bios(g);
    enlaza(g);
    z80_reinicia(&g->z);
    uint32_t inicio = (uint32_t)(R[0x1C] | R[0x1D] << 8 | R[0x1E] << 16 | (uint32_t)R[0x1F] << 24) & 0xFFFFFF;
    tl_reinicia(&g->cpu, inicio);
    g->cpu.gpr[0] = 0xFF23C3; g->cpu.gpr[1] = 0xFF23DF; g->cpu.gpr[2] = 0x006480; g->cpu.gpr[3] = 0x6C00;
    /* lo que deja la BIOS: los registros del chip, su espacio de trabajo y el K2GE */
    g->io[0x70] = 0x02; g->io[0x71] = 0x32;
    w32(g, 0x6C00, inicio);
    w8(g, 0x6C04, R[0x20]); w8(g, 0x6C05, R[0x21]); w8(g, 0x6E82, R[0x20]); w8(g, 0x6E83, R[0x21]);
    w8(g, 0x6C06, R[0x22]); w8(g, 0x6E84, R[0x22]);
    for (int i = 0; i < 12; i++) w8(g, 0x6C08 + (uint32_t)i, R[0x24 + i]);
    w8(g, 0x6C58, 1); w8(g, 0x6C59, g->rom_tam > 0x200000); w8(g, 0x6C55, 1);
    w8(g, 0x6F80, 0xFF); w8(g, 0x6F81, 0x03); w8(g, 0x6F84, 0x40); w8(g, 0x6F85, 0); w8(g, 0x6F86, 0);
    w8(g, 0x6F87, 1);                                                      /* en ingles */
    w8(g, 0x6F91, R[0x23]); w8(g, 0x6F95, R[0x23]);
    for (uint32_t i = 0; i < 0x12; i++) w32(g, 0x6FB8 + i * 4, 0xFF23DF);
    k2_esc(g, 0x8000, 0xC0); k2_esc(g, 0x8004, 0xFF); k2_esc(g, 0x8005, 0xFF); k2_esc(g, 0x8006, 0xC6);
    k2_esc(g, 0x8118, 0x80);
    g->pal[0x1E0] = 0xFF; g->pal[0x1E1] = 0x0F; g->pal[0x1F0] = 0xFF; g->pal[0x1F1] = 0x0F;
    g->k2ge_modo = g->color ? 0 : 0x80;
    for (int i = 0; i < 6; i++) { g->vreg[0x101 + i + (i >= 3)] = 7; g->vreg[0x109 + i + (i >= 3)] = 7; g->vreg[0x111 + i + (i >= 3)] = 7; }
    toma(g);
}
int ngp_carga(struct ngp *g, uint8_t *rom, uint32_t tam, const char *ruta)
{
    (void)ruta;
    if (tam < 0x40 || tam > NGP_ROM_MAX) return -1;
    static const char C[] = "COPYRIGHT BY SNK CORPORATION", L[] = " LICENSED BY SNK CORPORATION";
    int ok1 = 1, ok2 = 1;
    for (int i = 0; i < 28; i++) { if (rom[i] != (uint8_t)C[i]) ok1 = 0; if (rom[i] != (uint8_t)L[i]) ok2 = 0; }
    if (!ok1 && !ok2) return -1;
    g->rom = rom; g->rom_tam = tam;
    g->color = rom[0x23] == 0x10;
    int k = 0; for (int i = 0; i < 12; i++) { uint8_t ch = rom[0x24 + i]; g->titulo[k++] = (char)(ch >= 32 && ch < 127 ? ch : ' '); }
    while (k && g->titulo[k - 1] == ' ') k--;
    g->titulo[k] = 0;
    ngp_reinicia(g);
    return 0;
}
static void fin_linea(struct ngp *g)
{
    uint8_t ctrl = g->vreg[0];
    if (g->linea < NGP_ALTO - 1 || g->linea == g->vreg[6]) { toma(g); if (ctrl & 0x40) g->hint = 1; }
    if (g->linea < NGP_ALTO && g->destino) dibuja_linea(g, g->linea);
    son_linea(g);
    g->linea++;
    if (g->linea == NGP_ALTO) { g->blnk = 1; if (ctrl & 0x80) pide(g, 5, 0x0B); }
    if (g->linea > g->vreg[6]) { g->linea = 0; g->c_ovr = 0; g->blnk = 0; }
}
void ngp_cuadro(struct ngp *g)
{
    g->ram[0x6F82 - 0x4000] = g->mandos;
    int lineas = 0, total = g->vreg[6] + 1;
    if (total < 153) total = 199;
    while (lineas < total) {
        if (g->deco_traza) g->deco_traza(g->deco_ctx, g->cpu.pc);         /* SOMA_793 */
        int c = tl_paso(&g->cpu);
        temporizadores(g, c);
        if (g->z80_on) { g->z80_t += c; while (g->z80_t > 0) g->z80_t -= 2 * z80_paso(&g->z); }
        g->t_linea += (uint32_t)c;
        if (g->t_linea >= TICS_LINEA) { g->t_linea -= TICS_LINEA; fin_linea(g); lineas++; }
    }
    g->cuadros++;
}
void ngp_pon_salida(struct ngp *g, int frec) { g->frec = frec; g->n = 0; g->son_frac = 0; }
int ngp_saca(struct ngp *g, int16_t *o, int max)
{
    int k = g->n < max ? g->n : max;
    for (int i = 0; i < k * 2; i++) o[i] = g->buf[i];
    for (int i = 0; i < (g->n - k) * 2; i++) g->buf[i] = g->buf[k * 2 + i];
    g->n -= k;
    return k;
}
uint8_t *ngp_sram(struct ngp *g, uint32_t *tam)
{
    uint32_t t = g->rom_tam < 0x10000 ? g->rom_tam : 0x10000;
    *tam = t;
    return g->rom + (g->rom_tam - t);
}

/* ---------------------------------------------------------------- partidas guardadas (con la flash del final) */
#define EST_MAGIA 0x4E475031u              /* "NGP1" */
#define EST_TAM ((uint32_t)__builtin_offsetof(struct ngp, rom))
uint32_t ngp_estado_tam(void) { return 8 + EST_TAM + 0x10000; }
uint32_t ngp_estado_guarda(const struct ngp *g, uint8_t *b, uint32_t cap)
{
    if (cap < ngp_estado_tam()) return 0;
    uint32_t m = EST_MAGIA, t = ngp_estado_tam();
    cp(b, &m, 4); cp(b + 4, &t, 4); cp(b + 8, g, EST_TAM);
    uint32_t st; uint8_t *s = ngp_sram((struct ngp *)(uintptr_t)g, &st);
    cero(b + 8 + EST_TAM, 0x10000); cp(b + 8 + EST_TAM, s, st);
    return t;
}
int ngp_estado_carga(struct ngp *g, const uint8_t *b, uint32_t n)
{
    uint32_t m, t;
    if (n < 8) return -1;
    cp(&m, b, 4); cp(&t, b + 4, 4);
    if (m != EST_MAGIA || t != ngp_estado_tam() || n < t) return -1;
    cp(g, b + 8, EST_TAM);
    uint32_t st; uint8_t *s = ngp_sram(g, &st); cp(s, b + 8 + EST_TAM, st);
    enlaza(g);
    if (g->linea < 0 || g->linea > 255) g->linea = 0;
    if (g->t_linea > TICS_LINEA) g->t_linea = 0;
    if (g->z80_t > 64 || g->z80_t < -4096) g->z80_t = 0;                  /* SOMA_917_PARTIDAS_SEGURAS: unos ciclos; de una partida, 2^47 = un bucle sin fin */
    g->cpu.pc &= 0xFFFFFF;
    g->n = 0;
    return 0;
}
