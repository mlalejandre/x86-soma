/* SOMA_703_SG1000: ver tms9918.h */
#include "tms9918.h"

/* la paleta de la TMS9918A (la habitual de los emuladores, medida de una consola) */
static const uint32_t PAL[16] = { 0x000000, 0x000000, 0x21C842, 0x5EDC78, 0x5455ED, 0x7D76FC, 0xD4524D, 0x42EBF5,
                                  0xFC5554, 0xFF7978, 0xD4C154, 0xE6CE80, 0x21B03B, 0xC95BBA, 0xCCCCCC, 0xFFFFFF };
uint32_t tms_color(int i) { return PAL[i & 15]; }

static void irq(struct tms9918 *t) { t->irq = (t->estado & 0x80) && (t->reg[1] & 0x20); }
void tms_reinicia(struct tms9918 *t)
{
    uint8_t *p = (uint8_t *)t; for (uint32_t i = 0; i < sizeof *t; i++) p[i] = 0;
}
void tms_ctrl(struct tms9918 *t, uint8_t v)
{
    if (!t->latch) { t->primero = v; t->dir = (uint16_t)((t->dir & 0x3F00) | v); t->latch = 1; return; }
    t->latch = 0;
    if (v & 0x80) { t->reg[v & 7] = t->primero; irq(t); return; }
    t->dir = (uint16_t)(((v & 0x3F) << 8) | t->primero);
    t->escribe = (v & 0x40) != 0;
    if (!t->escribe) { t->buffer = t->vram[t->dir]; t->dir = (uint16_t)((t->dir + 1) & 0x3FFF); }   /* lectura anticipada */
}
void tms_dato(struct tms9918 *t, uint8_t v)
{
    t->latch = 0;
    t->vram[t->dir] = v; t->buffer = v;
    t->dir = (uint16_t)((t->dir + 1) & 0x3FFF);
}
uint8_t tms_lee(struct tms9918 *t)
{
    t->latch = 0;
    uint8_t r = t->buffer;
    t->buffer = t->vram[t->dir];
    t->dir = (uint16_t)((t->dir + 1) & 0x3FFF);
    return r;
}
uint8_t tms_estado(struct tms9918 *t)
{
    uint8_t r = t->estado;
    t->estado &= 0x1F; t->latch = 0;
    irq(t);
    return r;
}
void tms_fin_cuadro(struct tms9918 *t) { t->estado |= 0x80; irq(t); }

/* los sprites de la linea: los dibuja en ci (indices de color, 0 = nada) y apunta colision y quinto sprite */
static void sprites(struct tms9918 *t, int y, uint8_t *ci)
{
    const uint8_t *r = t->reg;
    int sat = (r[5] & 0x7F) << 7, spg = (r[6] & 7) << 11;
    int grande = (r[1] & 2) != 0, mag = (r[1] & 1) != 0;
    int tam = (grande ? 16 : 8) << mag;
    uint8_t ocupado[TMS_ANCHO]; for (int x = 0; x < TMS_ANCHO; x++) ocupado[x] = 0;
    int n = 0, ultimo = 31;
    for (int i = 0; i < 32; i++) {
        const uint8_t *s = &t->vram[(sat + i * 4) & 0x3FFF];
        if (s[0] == 208) { ultimo = i; break; }
        int sy = s[0] + 1; if (sy > 0xE1) sy -= 256;                    /* por encima de la pantalla */
        if (y < sy || y >= sy + tam) continue;
        if (n == 4) {                                                   /* el quinto: no se dibuja */
            if (!(t->estado & 0x40)) t->estado = (uint8_t)((t->estado & 0xA0) | 0x40 | i);
            return;
        }
        n++;
        int fila = (y - sy) >> mag;
        int pat = grande ? (s[2] & 0xFC) : s[2];
        int sx = s[1] - ((s[3] & 0x80) ? 32 : 0), col = s[3] & 15;
        int ancho = grande ? 16 : 8;
        for (int px = 0; px < ancho; px++) {
            int bloque = px >> 3;                                       /* 16x16: el derecho son los patrones +2 y +3 */
            uint8_t b = t->vram[(spg + (pat + bloque * 2) * 8 + fila) & 0x3FFF];
            if (grande && fila >= 8) b = t->vram[(spg + (pat + bloque * 2 + 1) * 8 + (fila - 8)) & 0x3FFF];
            if (!((b << (px & 7)) & 0x80)) continue;
            for (int m = 0; m <= mag; m++) {
                int x = sx + (px << mag) + m;
                if (x < 0 || x >= TMS_ANCHO) continue;
                if (ocupado[x] & 1) t->estado |= 0x20;                 /* dos sprites en el mismo pixel */
                ocupado[x] |= 1;
                if (col && !(ocupado[x] & 2)) { ci[x] = (uint8_t)col; ocupado[x] |= 2; }
            }
        }
    }
    if (!(t->estado & 0x40)) t->estado = (uint8_t)((t->estado & 0xE0) | (ultimo & 0x1F));
}

void tms_linea(struct tms9918 *t, int y, uint32_t *o)
{
    const uint8_t *r = t->reg, *v = t->vram;
    int fondo = r[7] & 15;
    uint8_t ci[TMS_ANCHO];
    int m1 = (r[1] & 0x10) != 0, m2 = (r[1] & 0x08) != 0, m3 = (r[0] & 0x02) != 0;
    if (!(r[1] & 0x40)) { if (o) for (int x = 0; x < TMS_ANCHO; x++) o[x] = PAL[fondo]; return; }
    int nt = (r[2] & 0x0F) << 10, ct = r[3] << 6, pg = (r[4] & 7) << 11;
    if (m1) {                                                           /* texto: 40 x 24 de 6 pixeles, sin sprites */
        int fg = r[7] >> 4;
        for (int x = 0; x < TMS_ANCHO; x++) ci[x] = (uint8_t)fondo;
        for (int c = 0; c < 40; c++) {
            int nombre = v[(nt + (y >> 3) * 40 + c) & 0x3FFF];
            int pgb = m3 ? (((r[4] & 4) << 11) | ((((y >> 6) << 8 | nombre) & (((r[4] & 3) << 8) | 0xFF)) << 3)) : pg + nombre * 8;
            uint8_t b = v[(pgb + (y & 7)) & 0x3FFF];
            for (int k = 0; k < 6; k++) if ((b << k) & 0x80) ci[8 + c * 6 + k] = (uint8_t)fg;
        }
        if (o) for (int x = 0; x < TMS_ANCHO; x++) o[x] = PAL[ci[x] ? ci[x] : 0];
        return;
    }
    for (int c = 0; c < 32; c++) {
        int nombre = v[(nt + (y >> 3) * 32 + c) & 0x3FFF];
        uint8_t b, color;
        if (m2) {                                                       /* multicolor: bloques de 4 x 4 */
            int pgb = m3 ? (((r[4] & 4) << 11) | ((((y >> 6) << 8 | nombre) & (((r[4] & 3) << 8) | 0xFF)) << 3)) : pg + nombre * 8;
            color = v[(pgb + ((y >> 3) & 3) * 2 + ((y >> 2) & 1)) & 0x3FFF];
            b = 0xF0;
        } else if (m3) {                                                /* grafico II: tres tercios, patron y color por linea */
            int ch = (y >> 6) << 8 | nombre;
            b = v[((((r[4] & 4) << 11) | ((ch & (((r[4] & 3) << 8) | 0xFF)) << 3)) + (y & 7)) & 0x3FFF];
            color = v[((((r[3] & 0x80) << 6) | ((ch & (((r[3] & 0x7F) << 3) | 7)) << 3)) + (y & 7)) & 0x3FFF];
        } else {                                                        /* grafico I: un color por cada 8 patrones */
            b = v[(pg + nombre * 8 + (y & 7)) & 0x3FFF];
            color = v[(ct + (nombre >> 3)) & 0x3FFF];
        }
        int fg = color >> 4, bg = color & 15;
        for (int k = 0; k < 8; k++) { int p = (b << k) & 0x80 ? fg : bg; ci[c * 8 + k] = (uint8_t)(p ? p : fondo); }
    }
    uint8_t sp[TMS_ANCHO]; for (int x = 0; x < TMS_ANCHO; x++) sp[x] = 0;
    sprites(t, y, sp);
    if (o) for (int x = 0; x < TMS_ANCHO; x++) o[x] = PAL[sp[x] ? sp[x] : ci[x]];
}
