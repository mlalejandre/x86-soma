/* SOMA_710_GBA: la imagen de la Game Boy Advance (ver gba.h): los seis modos, los sprites, las ventanas y la mezcla, linea a
 * linea. */
#include "gba_int.h"

#define TRANSP 0x8000u
static uint16_t r16(const uint8_t *p) { return (uint16_t)(p[0] | p[1] << 8); }
static uint16_t reg(const struct gba *g, uint32_t o) { return r16(&g->io[o]); }
static uint16_t paleta(const struct gba *g, uint32_t i) { return (uint16_t)(r16(&g->pal[(i * 2) & 0x3FF]) & 0x7FFF); }

/* ---------------------------------------------------------------- los planos */
static void plano_texto(const struct gba *g, int bg, int y, uint16_t *o)
{
    uint16_t cnt = reg(g, 0x08 + (uint32_t)bg * 2);
    uint32_t cbase = ((cnt >> 2) & 3) * 0x4000u, sbase = ((cnt >> 8) & 31) * 0x800u;
    int c256 = (cnt & 0x80) != 0, tam = cnt >> 14;
    int an = (tam & 1) ? 512 : 256, al = (tam & 2) ? 512 : 256;
    int hofs = reg(g, 0x10 + (uint32_t)bg * 4) & 0x1FF, vofs = reg(g, 0x12 + (uint32_t)bg * 4) & 0x1FF;
    if (cnt & 0x40) { int m = (reg(g, 0x4C) >> 4 & 15) + 1; y -= y % m; }   /* el mosaico vertical */
    int py = (y + vofs) & (al - 1);
    int mx = (cnt & 0x40) ? (reg(g, 0x4C) & 15) + 1 : 1;
    for (int x = 0; x < GBA_ANCHO; x++) {
        int xs = x - x % mx;
        int px = (xs + hofs) & (an - 1), tx = px >> 3, ty = py >> 3;
        uint32_t sb = (uint32_t)(tx >> 5) + (uint32_t)(ty >> 5) * (an == 512 ? 2u : 1u);
        uint32_t e_dir = sbase + sb * 0x800u + (uint32_t)((ty & 31) * 32 + (tx & 31)) * 2u;
        uint16_t e = r16(&g->vram[e_dir & 0xFFFF]);
        int fx = px & 7, fy = py & 7;
        if (e & 0x400) fx = 7 - fx;
        if (e & 0x800) fy = 7 - fy;
        uint32_t t = e & 0x3FF; int c;
        if (c256) {
            uint32_t d = cbase + t * 64u + (uint32_t)(fy * 8 + fx);
            c = d < 0x10000 ? g->vram[d] : 0;
            o[x] = c ? paleta(g, (uint32_t)c) : TRANSP;
        } else {
            uint32_t d = cbase + t * 32u + (uint32_t)(fy * 4 + (fx >> 1));
            uint8_t b = d < 0x10000 ? g->vram[d] : 0;
            c = (fx & 1) ? b >> 4 : b & 15;
            o[x] = c ? paleta(g, (uint32_t)((e >> 12) * 16 + c)) : TRANSP;
        }
    }
}
static void plano_afin(const struct gba *g, int bg, uint16_t *o)
{
    uint16_t cnt = reg(g, 0x08 + (uint32_t)bg * 2);
    uint32_t cbase = ((cnt >> 2) & 3) * 0x4000u, sbase = ((cnt >> 8) & 31) * 0x800u;
    int tam = 128 << (cnt >> 14), envuelve = (cnt & 0x2000) != 0;
    uint32_t b = bg == 2 ? 0x20u : 0x30u;
    int32_t pa = (int16_t)reg(g, b), pc = (int16_t)reg(g, b + 4);
    int32_t x0 = g->ref[bg - 2][0], y0 = g->ref[bg - 2][1];
    for (int x = 0; x < GBA_ANCHO; x++) {
        int32_t tx = (x0 + pa * x) >> 8, ty = (y0 + pc * x) >> 8;
        if (envuelve) { tx &= tam - 1; ty &= tam - 1; }
        else if (tx < 0 || ty < 0 || tx >= tam || ty >= tam) { o[x] = TRANSP; continue; }
        uint8_t t = g->vram[(sbase + (uint32_t)((ty >> 3) * (tam >> 3) + (tx >> 3))) & 0xFFFF];
        uint8_t c = g->vram[(cbase + (uint32_t)t * 64u + (uint32_t)((ty & 7) * 8 + (tx & 7))) & 0xFFFF];
        o[x] = c ? paleta(g, c) : TRANSP;
    }
}
static void plano_bits(const struct gba *g, int modo, uint16_t *o)
{
    int32_t pa = (int16_t)reg(g, 0x20), pc = (int16_t)reg(g, 0x24);
    int32_t x0 = g->ref[0][0], y0 = g->ref[0][1];
    uint32_t marco = (reg(g, 0) & 0x10) ? 0xA000u : 0;
    int an = modo == 5 ? 160 : 240, al = modo == 5 ? 128 : 160;
    for (int x = 0; x < GBA_ANCHO; x++) {
        int32_t tx = (x0 + pa * x) >> 8, ty = (y0 + pc * x) >> 8;
        if (tx < 0 || ty < 0 || tx >= an || ty >= al) { o[x] = TRANSP; continue; }
        if (modo == 4) { uint8_t c = g->vram[marco + (uint32_t)(ty * 240 + tx)]; o[x] = c ? paleta(g, c) : TRANSP; }
        else { uint32_t d = (modo == 5 ? marco : 0) + (uint32_t)(ty * an + tx) * 2u; o[x] = (uint16_t)(r16(&g->vram[d]) & 0x7FFF); }
    }
}
void gba_ppu_fin_linea(struct gba *g)
{
    for (int i = 0; i < 2; i++) {
        uint32_t b = i ? 0x30u : 0x20u;
        g->ref[i][0] += (int16_t)reg(g, b + 2); g->ref[i][1] += (int16_t)reg(g, b + 6);
    }
}

/* ---------------------------------------------------------------- los sprites */
static const uint8_t TAM_OBJ[3][4][2] = {
    { { 8, 8 }, { 16, 16 }, { 32, 32 }, { 64, 64 } },
    { { 16, 8 }, { 32, 8 }, { 32, 16 }, { 64, 32 } },
    { { 8, 16 }, { 8, 32 }, { 16, 32 }, { 32, 64 } } };
static void sprites(const struct gba *g, int y, uint16_t *col, uint8_t *prio, uint8_t *semi, uint8_t *ventana)
{
    uint16_t dc = reg(g, 0);
    int unidim = (dc & 0x40) != 0, mapa_bits = (dc & 7) >= 3;
    for (int x = 0; x < GBA_ANCHO; x++) { col[x] = TRANSP; prio[x] = 4; semi[x] = 0; ventana[x] = 0; }
    for (int i = 0; i < 128; i++) {
        const uint8_t *e = &g->oam[i * 8];
        uint16_t a0 = r16(e), a1 = r16(e + 2), a2 = r16(e + 4);
        int afin = (a0 & 0x100) != 0;
        if (!afin && (a0 & 0x200)) continue;
        int forma = (a0 >> 14) & 3; if (forma == 3) continue;
        int w = TAM_OBJ[forma][a1 >> 14][0], h = TAM_OBJ[forma][a1 >> 14][1];
        int bw = w, bh = h; if (afin && (a0 & 0x200)) { bw *= 2; bh *= 2; }
        int oy = a0 & 0xFF; if (oy + bh > 256) oy -= 256;
        if (y < oy || y >= oy + bh) continue;
        int ox = a1 & 0x1FF; if (ox >= 240) ox -= 512;
        int modo = (a0 >> 10) & 3, c256 = (a0 & 0x2000) != 0, pr = (a2 >> 10) & 3, palb = a2 >> 12;
        uint32_t tile = a2 & 0x3FF;
        if (mapa_bits && tile < 512) continue;
        int fila = y - oy;
        int32_t pa = 256, pb = 0, pc = 0, pd = 256;
        if (afin) { const uint8_t *m = &g->oam[((a1 >> 9) & 31) * 32]; pa = (int16_t)r16(m + 6); pb = (int16_t)r16(m + 14); pc = (int16_t)r16(m + 22); pd = (int16_t)r16(m + 30); }
        for (int k = 0; k < bw; k++) {
            int x = ox + k; if (x < 0 || x >= GBA_ANCHO) continue;
            int tx, ty;
            if (afin) {
                int cx = k - bw / 2, cy = fila - bh / 2;
                tx = ((pa * cx + pb * cy) >> 8) + w / 2; ty = ((pc * cx + pd * cy) >> 8) + h / 2;
                if (tx < 0 || ty < 0 || tx >= w || ty >= h) continue;
            } else {
                tx = (a1 & 0x1000) ? w - 1 - k : k; ty = (a1 & 0x2000) ? h - 1 - fila : fila;
            }
            uint32_t t; int c;
            if (c256) {
                t = unidim ? tile + (uint32_t)(((ty >> 3) * (w >> 3) + (tx >> 3)) * 2) : (tile & ~1u) + (uint32_t)((ty >> 3) * 32 + (tx >> 3) * 2);
                c = g->vram[0x10000 + ((t & 0x3FF) * 32u + (uint32_t)((ty & 7) * 8 + (tx & 7))) % 0x8000];
            } else {
                t = unidim ? tile + (uint32_t)((ty >> 3) * (w >> 3) + (tx >> 3)) : tile + (uint32_t)((ty >> 3) * 32 + (tx >> 3));
                uint8_t b = g->vram[0x10000 + ((t & 0x3FF) * 32u + (uint32_t)((ty & 7) * 4 + ((tx & 7) >> 1))) % 0x8000];
                c = (tx & 1) ? b >> 4 : b & 15;
            }
            if (!c) continue;
            if (modo == 2) { ventana[x] = 1; continue; }
            if (col[x] != TRANSP && prio[x] <= pr) continue;
            col[x] = paleta(g, (uint32_t)(256 + (c256 ? c : palb * 16 + c)));
            prio[x] = (uint8_t)pr; semi[x] = modo == 1;
        }
    }
}

/* ---------------------------------------------------------------- la mezcla */
static uint32_t rgb(uint16_t c)
{
    uint32_t r = c & 31, v = (c >> 5) & 31, a = (c >> 10) & 31;
    return (r << 3 | r >> 2) << 16 | (v << 3 | v >> 2) << 8 | (a << 3 | a >> 2);
}
static uint16_t alfa(uint16_t a, uint16_t b, int ea, int eb)
{
    uint16_t r = 0;
    for (int s = 0; s < 15; s += 5) { int v = (((a >> s) & 31) * ea + ((b >> s) & 31) * eb) >> 4; if (v > 31) v = 31; r |= (uint16_t)(v << s); }
    return r;
}
static uint16_t luz(uint16_t a, int ey, int sube)
{
    uint16_t r = 0;
    for (int s = 0; s < 15; s += 5) { int v = (a >> s) & 31; v = sube ? v + (((31 - v) * ey) >> 4) : v - ((v * ey) >> 4); r |= (uint16_t)(v << s); }
    return r;
}
void gba_linea(struct gba *g, int y, uint32_t *o)
{
    uint16_t dc = reg(g, 0);
    if (dc & 0x80) { for (int x = 0; x < GBA_ANCHO; x++) o[x] = 0xFFFFFF; return; }   /* en blanco forzado */
    int modo = dc & 7;
    static uint16_t capa[4][GBA_ANCHO];
    static uint16_t ocol[GBA_ANCHO]; static uint8_t opri[GBA_ANCHO], osemi[GBA_ANCHO], oven[GBA_ANCHO];
    int hay[4] = { 0, 0, 0, 0 };
    for (int bg = 0; bg < 4; bg++) {
        if (!(dc & (0x100 << bg))) continue;
        if (modo == 0) { plano_texto(g, bg, y, capa[bg]); hay[bg] = 1; }
        else if (modo == 1) { if (bg < 2) { plano_texto(g, bg, y, capa[bg]); hay[bg] = 1; } else if (bg == 2) { plano_afin(g, 2, capa[2]); hay[2] = 1; } }
        else if (modo == 2) { if (bg >= 2) { plano_afin(g, bg, capa[bg]); hay[bg] = 1; } }
        else if (modo <= 5) { if (bg == 2) { plano_bits(g, modo, capa[2]); hay[2] = 1; } }
    }
    int obj = (dc & 0x1000) != 0;
    if (obj || (dc & 0x8000)) sprites(g, y, ocol, opri, osemi, oven);
    int prio_bg[4]; for (int bg = 0; bg < 4; bg++) prio_bg[bg] = reg(g, 0x08 + (uint32_t)bg * 2) & 3;
    /* las ventanas */
    int ventanas = (dc >> 13) & 7;
    uint16_t win_in = reg(g, 0x48), win_out = reg(g, 0x4A);
    int dentro[2] = { 0, 0 };
    for (int w = 0; w < 2; w++) {
        if (!(ventanas >> w & 1)) continue;
        uint16_t v = reg(g, 0x44 + (uint32_t)w * 2); int y1 = v >> 8, y2 = v & 0xFF;
        dentro[w] = y1 <= y2 ? (y >= y1 && y < y2) : (y >= y1 || y < y2);
    }
    uint16_t bld = reg(g, 0x50), ba = reg(g, 0x52); int ea = ba & 31, eb = (ba >> 8) & 31, ey = reg(g, 0x54) & 31;
    if (ea > 16) ea = 16;
    if (eb > 16) eb = 16;
    if (ey > 16) ey = 16;
    int efecto = (bld >> 6) & 3;
    uint16_t fondo = paleta(g, 0);
    for (int x = 0; x < GBA_ANCHO; x++) {
        int capas = 0x3F;                                               /* BG0-3, OBJ y los efectos */
        if (ventanas) {
            int w = -1;
            for (int k = 0; k < 2 && w < 0; k++) {
                if (!dentro[k]) continue;
                uint16_t hv = reg(g, 0x40 + (uint32_t)k * 2); int x1 = hv >> 8, x2 = hv & 0xFF;
                if (x1 <= x2 ? (x >= x1 && x < x2) : (x >= x1 || x < x2)) w = k;
            }
            if (w >= 0) capas = (win_in >> (w * 8)) & 0x3F;
            else if ((ventanas & 4) && oven[x]) capas = (win_out >> 8) & 0x3F;
            else capas = win_out & 0x3F;
        }
        /* las dos capas de arriba: por prioridad; a igual prioridad, los sprites delante y luego BG0, BG1... */
        uint16_t c1 = fondo, c2 = fondo; int t1 = 5, t2 = 5, semi = 0, n = 0;
        for (int p = 0; p < 4 && n < 2; p++) {
            if (obj && (capas & 16) && ocol[x] != TRANSP && opri[x] == p) {
                if (!n) { c1 = ocol[x]; t1 = 4; semi = osemi[x]; } else { c2 = ocol[x]; t2 = 4; }
                n++;
            }
            for (int bg = 0; bg < 4 && n < 2; bg++) {
                if (!hay[bg] || prio_bg[bg] != p || !(capas >> bg & 1) || capa[bg][x] == TRANSP) continue;
                if (!n) { c1 = capa[bg][x]; t1 = bg; } else { c2 = capa[bg][x]; t2 = bg; }
                n++;
            }
        }
        uint16_t c = c1;
        int segunda = (bld >> (8 + t2)) & 1, primera = (bld >> t1) & 1;
        if (semi && segunda) c = alfa(c1, c2, ea, eb);
        else if ((capas & 32) && primera) {
            if (efecto == 1 && segunda) c = alfa(c1, c2, ea, eb);
            else if (efecto == 2) c = luz(c1, ey, 1);
            else if (efecto == 3) c = luz(c1, ey, 0);
        }
        o[x] = rgb(c);
    }
}
