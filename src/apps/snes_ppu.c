/* SOMA_380_SNES: la PPU de la Super Nintendo, por lineas. Cada capa (BG1-BG4 y los sprites) se pinta en su linea con su
 * prioridad; luego se componen la pantalla principal y la secundaria con las ventanas y se suman o restan los colores. */
#include "snes.h"

/* ================================================================ registros */
static uint16_t traduce(const struct snes_ppu *p, uint16_t a)
{
    switch ((p->vmain >> 2) & 3) {
    case 1: a = (uint16_t)((a & 0xFF00) | ((a & 0x001F) << 3) | ((a >> 5) & 7)); break;
    case 2: a = (uint16_t)((a & 0xFE00) | ((a & 0x003F) << 3) | ((a >> 6) & 7)); break;
    case 3: a = (uint16_t)((a & 0xFC00) | ((a & 0x007F) << 3) | ((a >> 7) & 7)); break;
    }
    return a & 0x7FFF;
}
static void vram_carga(struct snes_ppu *p)
{
    uint16_t a = traduce(p, p->vaddr);
    p->vbuf = (uint16_t)(p->vram[a * 2] | (p->vram[a * 2 + 1] << 8));
}
static void vram_avanza(struct snes_ppu *p)
{
    static const uint16_t PASO[4] = { 1, 32, 128, 128 };
    p->vaddr = (uint16_t)(p->vaddr + PASO[p->vmain & 3]);
}
static int vram_libre(const struct snes *s) { return (s->ppu.inidisp & 0x80) || s->vblank; }
static void multiplica(struct snes_ppu *p) { p->mult = (int32_t)p->m7a * (int8_t)(p->m7b >> 8); }

void snes_ppu_reinicia(struct snes *s)
{
    struct snes_ppu *p = &s->ppu;
    p->inidisp = 0x80; p->obsel = 0; p->bgmode = 0; p->mosaico = 0; p->vmain = 0x80; p->setini = 0;
    p->tm = p->ts = p->tmw = p->tsw = 0; p->cgwsel = 0; p->cgadsub = 0; p->fijo = 0;
    p->latch = 0; p->hflip = p->vflip = 0; p->cg_flip = 0; p->stat77 = 0;
    p->m7a = p->m7d = 0; p->m7b = p->m7c = 0;
}

void snes_ppu_vblank(struct snes *s)
{
    struct snes_ppu *p = &s->ppu;
    if (!(p->inidisp & 0x80)) p->oamaddr = p->oamaddr_ini;          /* la direccion de la OAM vuelve a la escrita */
}

uint8_t snes_ppu_lee(struct snes *s, uint8_t r)
{
    struct snes_ppu *p = &s->ppu;
    switch (r) {
    case 0x34: p->ppu1_ob = (uint8_t)p->mult; return p->ppu1_ob;
    case 0x35: p->ppu1_ob = (uint8_t)(p->mult >> 8); return p->ppu1_ob;
    case 0x36: p->ppu1_ob = (uint8_t)(p->mult >> 16); return p->ppu1_ob;
    case 0x37:
        if (s->wrio & 0x80) { p->hcont = (uint16_t)(s->h >> 2); p->vcont = (uint16_t)s->v; p->latch = 1; }
        return s->mdr;
    case 0x38: {
        uint16_t a = p->oamaddr & 0x3FF; uint8_t v = a < 0x200 ? p->oam[a] : p->oam[0x200 | (a & 0x1F)];
        p->oamaddr = (uint16_t)((p->oamaddr + 1) & 0x3FF); p->ppu1_ob = v; return v; }
    case 0x39: {
        uint8_t v = (uint8_t)p->vbuf;
        if (!(p->vmain & 0x80)) { vram_carga(p); vram_avanza(p); }
        p->ppu1_ob = v; return v; }
    case 0x3A: {
        uint8_t v = (uint8_t)(p->vbuf >> 8);
        if (p->vmain & 0x80) { vram_carga(p); vram_avanza(p); }
        p->ppu1_ob = v; return v; }
    case 0x3B: {
        uint8_t v;
        if (!p->cg_flip) v = p->cgram[p->cgaddr * 2];
        else { v = (uint8_t)((p->cgram[p->cgaddr * 2 + 1] & 0x7F) | (p->ppu2_ob & 0x80)); p->cgaddr++; }
        p->cg_flip ^= 1; p->ppu2_ob = v; return v; }
    case 0x3C: { uint8_t v = p->hflip ? (uint8_t)((p->hcont >> 8 & 1) | (p->ppu2_ob & 0xFE)) : (uint8_t)p->hcont; p->hflip ^= 1; p->ppu2_ob = v; return v; }
    case 0x3D: { uint8_t v = p->vflip ? (uint8_t)((p->vcont >> 8 & 1) | (p->ppu2_ob & 0xFE)) : (uint8_t)p->vcont; p->vflip ^= 1; p->ppu2_ob = v; return v; }
    case 0x3E: return (uint8_t)((p->stat77 & 0xC0) | (p->ppu1_ob & 0x10) | 0x01);
    case 0x3F: {
        uint8_t v = (uint8_t)((p->latch ? 0x40 : 0) | (p->ppu2_ob & 0x20) | (s->region_pal ? 0x10 : 0) | 0x03);
        p->latch = 0; p->hflip = p->vflip = 0;
        if (!(s->wrio & 0x80)) { }
        p->ppu2_ob = v; return v; }
    }
    if (r >= 0x04 && r <= 0x0A) return p->ppu1_ob;
    if ((r >= 0x14 && r <= 0x16) || (r >= 0x24 && r <= 0x26)) return p->ppu1_ob;
    return s->mdr;
}

void snes_ppu_esc(struct snes *s, uint8_t r, uint8_t v)
{
    struct snes_ppu *p = &s->ppu;
    switch (r) {
    case 0x00:
        if ((p->inidisp & 0x80) && !(v & 0x80) && s->v == s->alto + 1) p->oamaddr = p->oamaddr_ini;
        p->inidisp = v; break;
    case 0x01: p->obsel = v; break;
    case 0x02: p->oamaddr_ini = (uint16_t)((p->oamaddr_ini & 0x200) | (v << 1)); p->oamaddr = p->oamaddr_ini; break;
    case 0x03: p->oamaddr_ini = (uint16_t)(((v & 1) << 9) | (p->oamaddr_ini & 0x1FE)); p->oam_prio = v & 0x80; p->oamaddr = p->oamaddr_ini; break;
    case 0x04: {
        uint16_t a = p->oamaddr & 0x3FF;
        if (a < 0x200) {
            if (!(a & 1)) p->oam_lo = v;
            else { p->oam[a - 1] = p->oam_lo; p->oam[a] = v; }
        } else p->oam[0x200 | (a & 0x1F)] = v;
        p->oamaddr = (uint16_t)((p->oamaddr + 1) & 0x3FF);
        break; }
    case 0x05: p->bgmode = v; break;
    case 0x06: p->mosaico = v; p->mosaico_ini = (uint8_t)s->v; break;
    case 0x07: case 0x08: case 0x09: case 0x0A: p->bgsc[r - 7] = v; break;
    case 0x0B: p->bgnba[0] = v; break;
    case 0x0C: p->bgnba[1] = v; break;
    case 0x0D: case 0x0F: case 0x11: case 0x13: {
        int b = (r - 0x0D) >> 1;
        p->hofs[b] = (uint16_t)(((v << 8) | (p->ofs_ant & ~7) | (p->ofs_ant2 & 7)) & 0x3FF);
        p->ofs_ant = v; p->ofs_ant2 = v;
        if (r == 0x0D) { p->m7hofs = (uint16_t)(((v << 8) | p->m7ant) & 0x1FFF); p->m7ant = v; }
        break; }
    case 0x0E: case 0x10: case 0x12: case 0x14: {
        int b = (r - 0x0E) >> 1;
        p->vofs[b] = (uint16_t)(((v << 8) | p->ofs_ant) & 0x3FF);
        p->ofs_ant = v;
        if (r == 0x0E) { p->m7vofs = (uint16_t)(((v << 8) | p->m7ant) & 0x1FFF); p->m7ant = v; }
        break; }
    case 0x15: p->vmain = v; break;
    case 0x16: p->vaddr = (uint16_t)((p->vaddr & 0xFF00) | v); vram_carga(p); break;
    case 0x17: p->vaddr = (uint16_t)((p->vaddr & 0x00FF) | (v << 8)); vram_carga(p); break;
    case 0x18: if (vram_libre(s)) p->vram[traduce(p, p->vaddr) * 2] = v; if (!(p->vmain & 0x80)) vram_avanza(p); break;
    case 0x19: if (vram_libre(s)) p->vram[traduce(p, p->vaddr) * 2 + 1] = v; if (p->vmain & 0x80) vram_avanza(p); break;
    case 0x1A: p->m7sel = v; break;
    case 0x1B: p->m7a = (int16_t)((v << 8) | p->m7ant); p->m7ant = v; multiplica(p); break;
    case 0x1C: p->m7b = (int16_t)((v << 8) | p->m7ant); p->m7ant = v; multiplica(p); break;
    case 0x1D: p->m7c = (int16_t)((v << 8) | p->m7ant); p->m7ant = v; break;
    case 0x1E: p->m7d = (int16_t)((v << 8) | p->m7ant); p->m7ant = v; break;
    case 0x1F: p->m7x = (int16_t)((int)((((v << 8) | p->m7ant) ^ 0x1000) & 0x1FFF) - 0x1000); p->m7ant = v; break;   /* 13 bits con signo */
    case 0x20: p->m7y = (int16_t)((int)((((v << 8) | p->m7ant) ^ 0x1000) & 0x1FFF) - 0x1000); p->m7ant = v; break;
    case 0x21: p->cgaddr = v; p->cg_flip = 0; break;
    case 0x22:
        if (!p->cg_flip) p->cg_lo = v;
        else { p->cgram[p->cgaddr * 2] = p->cg_lo; p->cgram[p->cgaddr * 2 + 1] = v & 0x7F; p->cgaddr++; }
        p->cg_flip ^= 1; break;
    case 0x23: p->w12sel = v; break;
    case 0x24: p->w34sel = v; break;
    case 0x25: p->wobjsel = v; break;
    case 0x26: p->wh0 = v; break; case 0x27: p->wh1 = v; break; case 0x28: p->wh2 = v; break; case 0x29: p->wh3 = v; break;
    case 0x2A: p->wbglog = v; break; case 0x2B: p->wobjlog = v; break;
    case 0x2C: p->tm = v; break; case 0x2D: p->ts = v; break; case 0x2E: p->tmw = v; break; case 0x2F: p->tsw = v; break;
    case 0x30: p->cgwsel = v; break;
    case 0x31: p->cgadsub = v; break;
    case 0x32:
        if (v & 0x20) p->fijo = (uint16_t)((p->fijo & ~0x001F) | (v & 0x1F));
        if (v & 0x40) p->fijo = (uint16_t)((p->fijo & ~0x03E0) | ((v & 0x1F) << 5));
        if (v & 0x80) p->fijo = (uint16_t)((p->fijo & ~0x7C00) | ((v & 0x1F) << 10));
        break;
    case 0x33: p->setini = v; break;
    }
}

/* ================================================================ pintar una linea */
/* cada punto de cada capa: color BGR555 (bits 0-14), si admite la suma de colores (bit 15), prioridad (bits 16-23; 0 = nada) */
#define PX(color, z, mat) ((uint32_t)(color) | ((uint32_t)(mat) << 15) | ((uint32_t)(z) << 16))
enum { L_BG1, L_BG2, L_BG3, L_BG4, L_OBJ, L_N };

static uint32_t g_capa[L_N][512];
static int g_campo, g_entrelazado;          /* campo (0/1) de la fila que se pinta en modo entrelazado */
static uint8_t g_ventana[6][256];            /* BG1-4, OBJ, color: dentro de la ventana */

static inline uint16_t pal(const struct snes_ppu *p, int i) { return (uint16_t)(p->cgram[i * 2] | (p->cgram[i * 2 + 1] << 8)); }
static inline uint16_t vw(const struct snes_ppu *p, uint32_t w) { w &= 0x7FFF; return (uint16_t)(p->vram[w * 2] | (p->vram[w * 2 + 1] << 8)); }
static inline uint16_t directo(int idx, int palt)
{
    /* color directo: BBGGGRRR del indice + bits bajos de la paleta del mapa */
    int r = ((idx & 7) << 2) | ((palt & 1) << 1), g = ((idx >> 3 & 7) << 2) | ((palt >> 1 & 1) << 1), b = ((idx >> 6 & 3) << 3) | ((palt >> 2 & 1) << 2);
    return (uint16_t)(r | (g << 5) | (b << 10));
}

static void ventanas(struct snes *s)
{
    struct snes_ppu *p = &s->ppu;
    uint8_t sel[6] = { (uint8_t)(p->w12sel & 15), (uint8_t)(p->w12sel >> 4), (uint8_t)(p->w34sel & 15), (uint8_t)(p->w34sel >> 4), (uint8_t)(p->wobjsel & 15), (uint8_t)(p->wobjsel >> 4) };
    uint8_t log[6] = { (uint8_t)(p->wbglog & 3), (uint8_t)(p->wbglog >> 2 & 3), (uint8_t)(p->wbglog >> 4 & 3), (uint8_t)(p->wbglog >> 6 & 3), (uint8_t)(p->wobjlog & 3), (uint8_t)(p->wobjlog >> 2 & 3) };
    for (int l = 0; l < 6; l++) {
        int e1 = sel[l] & 2, i1 = sel[l] & 1, e2 = sel[l] & 8, i2 = sel[l] & 4;
        for (int x = 0; x < 256; x++) {
            int w1 = (x >= p->wh0 && x <= p->wh1) ^ (i1 != 0), w2 = (x >= p->wh2 && x <= p->wh3) ^ (i2 != 0), r;
            if (e1 && e2) {
                switch (log[l]) { case 0: r = w1 | w2; break; case 1: r = w1 & w2; break; case 2: r = w1 ^ w2; break; default: r = !(w1 ^ w2); break; }
            } else if (e1) r = w1; else if (e2) r = w2; else r = 0;
            g_ventana[l][x] = (uint8_t)r;
        }
    }
}

/* una capa de fondo normal (modos 0-6). bpp 2, 4 u 8; pz/pz2 = prioridad sin y con el bit del mapa; ancho 256 o 512 */
static void pinta_bg(struct snes *s, int b, int y, int bpp, int pz, int pz2, int ancho, int palbase)
{
    struct snes_ppu *p = &s->ppu;
    uint32_t *out = g_capa[b];
    int modo = p->bgmode & 7, hires = ancho == 512;
    int t16 = (p->bgmode >> (4 + b)) & 1;
    int tw = (t16 || hires) ? 16 : 8, th = t16 ? 16 : 8;
    uint32_t mapa = (uint32_t)(p->bgsc[b] & 0xFC) << 8, chr = (uint32_t)((p->bgnba[b >> 1] >> ((b & 1) * 4)) & 15) << 12;
    int sc = p->bgsc[b] & 3;
    int mos = (p->mosaico >> b) & 1 ? (p->mosaico >> 4) + 1 : 1;
    int yy = y;
    if (mos > 1) yy = y - ((y - 1) % mos);
    int opt = modo == 2 || modo == 4 || modo == 6;
    int palpaso = bpp == 2 ? 4 : bpp == 4 ? 16 : 0;
    int directo_on = (p->cgwsel & 1) && bpp == 8;
    uint32_t tile_w = (uint32_t)bpp * 4;              /* palabras por tile 8x8 */
    int ultimo_tx = -9999; uint16_t ent = 0; uint8_t planos[8] = { 0 };
    int ult_fila = -1; uint32_t ult_tile = 0xFFFFFFFF;
    for (int sx = 0; sx < ancho; sx++) {
        int x = sx;
        if (mos > 1) x = (hires ? sx - (sx % (mos * 2)) : sx - (sx % mos));
        int hofs = p->hofs[b], vofs = p->vofs[b];
        if (opt && b < 2) {
            int col = ((hires ? x / 2 : x) + (hofs & 7)) >> 3;
            if (col >= 1) {
                int h3 = p->hofs[2], v3 = p->vofs[2];
                uint32_t m3 = (uint32_t)(p->bgsc[2] & 0xFC) << 8; int sc3 = p->bgsc[2] & 3;
                int tx = ((col - 1) * 8 + (h3 & ~7)) >> 3, ty = v3 >> 3;
                uint32_t a = m3 + (uint32_t)((ty & 31) * 32 + (tx & 31));
                if ((tx & 32) && (sc3 & 1)) a += 0x400;
                if ((ty & 32) && (sc3 & 2)) a += (sc3 & 1) ? 0x800 : 0x400;
                uint16_t eh = vw(p, a), ev = 0;
                if (modo == 4) {
                    if (eh & (0x2000 << b)) { if (eh & 0x8000) vofs = eh & 0x3FF; else hofs = (eh & 0x3F8) | (hofs & 7); }
                } else {
                    uint32_t a2 = m3 + (uint32_t)(((ty + 1) & 31) * 32 + (tx & 31));
                    if ((tx & 32) && (sc3 & 1)) a2 += 0x400;
                    if (((ty + 1) & 32) && (sc3 & 2)) a2 += (sc3 & 1) ? 0x800 : 0x400;
                    ev = vw(p, a2);
                    if (eh & (0x2000 << b)) hofs = (eh & 0x3F8) | (hofs & 7);
                    if (ev & (0x2000 << b)) vofs = ev & 0x3FF;
                }
            }
        }
        int bx = hires ? x + hofs * 2 : x + hofs, by = (hires && g_entrelazado ? yy * 2 + g_campo : yy) + vofs;
        int tx = bx / tw, ty = by / th;
        int clave = (tx & 0x3FF) | ((ty & 0x3FF) << 10);
        if (clave != ultimo_tx) {
            ultimo_tx = clave;
            int mx = tx & 63, my = ty & 63;
            uint32_t a = mapa + (uint32_t)((my & 31) * 32 + (mx & 31));
            if ((mx & 32) && (sc & 1)) a += 0x400;
            if ((my & 32) && (sc & 2)) a += (sc & 1) ? 0x800 : 0x400;
            ent = vw(p, a);
        }
        int px = bx % tw, py = by % th;
        if (ent & 0x4000) px = tw - 1 - px;
        if (ent & 0x8000) py = th - 1 - py;
        uint32_t tile = ent & 0x3FF;
        if (px >= 8) tile += 1;
        if (py >= 8) tile += 16;
        int fila = py & 7;
        if (tile != ult_tile || fila != ult_fila) {
            ult_tile = tile; ult_fila = fila;
            uint32_t base = chr + (tile & 0x3FF) * tile_w + (uint32_t)fila;
            for (int k = 0; k < bpp / 2; k++) { uint16_t w = vw(p, base + (uint32_t)k * 8); planos[k * 2] = (uint8_t)w; planos[k * 2 + 1] = (uint8_t)(w >> 8); }
        }
        int bit = 7 - (px & 7), idx = 0;
        for (int k = 0; k < bpp; k++) idx |= ((planos[k] >> bit) & 1) << k;
        if (!idx) { out[sx] = 0; continue; }
        int palt = (ent >> 10) & 7;
        uint16_t color;
        if (directo_on) color = directo(idx, palt);
        else color = pal(p, (palbase + (bpp == 8 ? 0 : palt * palpaso) + idx) & 0xFF);
        out[sx] = PX(color, (ent & 0x2000) ? pz2 : pz, 1);
    }
}

static inline int clip10(int n) { return (n & 0x2000) ? (n | ~1023) : (n & 1023); }
static void pinta_m7(struct snes *s, int y, int ext, int z_bg1, int z_bg2l, int z_bg2h)
{
    struct snes_ppu *p = &s->ppu;
    int a = p->m7a, b = p->m7b, c = p->m7c, d = p->m7d;
    int hofs = (int)((p->m7hofs ^ 0x1000) & 0x1FFF) - 0x1000, vofs = (int)((p->m7vofs ^ 0x1000) & 0x1FFF) - 0x1000, cx = p->m7x, cy = p->m7y;
    int mos = (p->mosaico & 1) ? (p->mosaico >> 4) + 1 : 1;
    int yy = y; if (mos > 1) yy = y - ((y - 1) % mos);
    int ly = (p->m7sel & 2) ? 255 - yy : yy;
    int psx = ((a * clip10(hofs - cx)) & ~63) + ((b * clip10(vofs - cy)) & ~63) + ((b * ly) & ~63) + cx * 256;
    int psy = ((c * clip10(hofs - cx)) & ~63) + ((d * clip10(vofs - cy)) & ~63) + ((d * ly) & ~63) + cy * 256;
    int fuera = p->m7sel >> 6, directo_on = p->cgwsel & 1;
    for (int x = 0; x < 256; x++) {
        int sx = x; if (mos > 1) sx = x - (x % mos);
        int lx = (p->m7sel & 1) ? 255 - sx : sx;
        int px = (psx + a * lx) >> 8, py = (psy + c * lx) >> 8;
        int idx;
        if ((px | py) & ~1023) {
            if (fuera == 2) { g_capa[L_BG1][x] = 0; if (ext) g_capa[L_BG2][x] = 0; continue; }
            if (fuera == 3) { idx = p->vram[(((py & 7) << 3) | (px & 7)) * 2 + 1]; goto color; }
        }
        {
            uint8_t t = p->vram[((uint32_t)((py >> 3) & 127) * 128 + (uint32_t)((px >> 3) & 127)) * 2];
            idx = p->vram[((uint32_t)t * 64 + (uint32_t)((py & 7) << 3) + (uint32_t)(px & 7)) * 2 + 1];
        }
color:
        if (!idx) g_capa[L_BG1][x] = 0;
        else g_capa[L_BG1][x] = PX(directo_on ? directo(idx, 0) : pal(p, idx), z_bg1, 1);
        if (ext) {
            int i2 = idx & 0x7F;
            g_capa[L_BG2][x] = i2 ? PX(pal(p, i2), (idx & 0x80) ? z_bg2h : z_bg2l, 1) : 0;
        }
    }
}

/* los sprites de la linea y */
static void pinta_obj(struct snes *s, int y, const int *zobj)
{
    struct snes_ppu *p = &s->ppu;
    static const uint8_t TW[8][2] = { { 8, 16 }, { 8, 32 }, { 8, 64 }, { 16, 32 }, { 16, 64 }, { 32, 64 }, { 16, 32 }, { 16, 32 } };
    static const uint8_t TH[8][2] = { { 8, 16 }, { 8, 32 }, { 8, 64 }, { 16, 32 }, { 16, 64 }, { 32, 64 }, { 32, 64 }, { 32, 32 } };
    uint32_t *out = g_capa[L_OBJ];
    for (int x = 0; x < 256; x++) out[x] = 0;
    int tam = p->obsel >> 5;
    uint32_t base = (uint32_t)(p->obsel & 7) << 13, hueco = (uint32_t)(((p->obsel >> 3) & 3) + 1) << 12;
    int primero = p->oam_prio ? (p->oamaddr_ini >> 2) & 127 : 0;
    int lista[32], n = 0;
    for (int k = 0; k < 128; k++) {
        int i = (primero + k) & 127;
        const uint8_t *o = p->oam + i * 4;
        uint8_t alto8 = p->oam[0x200 + (i >> 2)] >> ((i & 3) * 2);
        int grande = (alto8 >> 1) & 1;
        int w = TW[tam][grande], h = TH[tam][grande];
        int sx = o[0] | ((alto8 & 1) << 8); if (sx >= 256) sx -= 512;
        int fila = (y - 1 - o[1]) & 0xFF;
        if (fila >= ((p->setini & 2) ? h / 2 : h)) continue;
        if (sx <= -w || sx >= 256) continue;
        if (n == 32) { p->stat77 |= 0x40; break; }
        lista[n++] = i;
    }
    /* de atras hacia delante: el de numero mas bajo queda encima */
    int trozos = 0;
    for (int k = n - 1; k >= 0; k--) {
        int i = lista[k];
        const uint8_t *o = p->oam + i * 4;
        uint8_t alto8 = p->oam[0x200 + (i >> 2)] >> ((i & 3) * 2);
        int grande = (alto8 >> 1) & 1;
        int w = TW[tam][grande], h = TH[tam][grande];
        int sx = o[0] | ((alto8 & 1) << 8); if (sx >= 256) sx -= 512;
        int fila = (y - 1 - o[1]) & 0xFF;
        if (p->setini & 2) fila = fila * 2 + g_campo;               /* sprites entrelazados: media altura */
        uint8_t at = o[3];
        if (at & 0x80) fila = h - 1 - fila;
        int pr = (at >> 4) & 3, palt = (at >> 1) & 7;
        int mat = palt >= 4;
        for (int cx = 0; cx < w / 8; cx++) {
            int x0 = sx + cx * 8;
            if (x0 <= -8 || x0 >= 256) continue;
            if (++trozos > 34) { p->stat77 |= 0x80; break; }
            int col = (at & 0x40) ? (w / 8 - 1 - cx) : cx;
            int t = o[2];
            t = (t & 0xF0) | ((t + col) & 0x0F);
            t = ((t + ((fila >> 3) << 4)) & 0xF0) | (t & 0x0F);
            uint32_t ta = base + ((at & 1) ? hueco : 0) + (uint32_t)t * 16 + (uint32_t)(fila & 7);
            uint16_t w0 = vw(p, ta), w1 = vw(p, ta + 8);
            for (int px = 0; px < 8; px++) {
                int x = x0 + px; if (x < 0 || x >= 256) continue;
                int bit = (at & 0x40) ? px : 7 - px;
                int idx = ((w0 >> bit) & 1) | (((w0 >> (8 + bit)) & 1) << 1) | (((w1 >> bit) & 1) << 2) | (((w1 >> (8 + bit)) & 1) << 3);
                if (!idx) continue;
                out[x] = PX(pal(p, 128 + palt * 16 + idx), zobj[pr], mat);
            }
        }
    }
}

static inline uint16_t mezcla(uint16_t a, uint16_t b, int resta, int mitad)
{
    int r1 = a & 31, g1 = (a >> 5) & 31, b1 = (a >> 10) & 31, r2 = b & 31, g2 = (b >> 5) & 31, b2 = (b >> 10) & 31, r, g, bl;
    if (!resta) { r = r1 + r2; g = g1 + g2; bl = b1 + b2; if (mitad) { r >>= 1; g >>= 1; bl >>= 1; } }
    else { r = r1 - r2; g = g1 - g2; bl = b1 - b2; if (r < 0) r = 0; if (g < 0) g = 0; if (bl < 0) bl = 0; if (mitad) { r >>= 1; g >>= 1; bl >>= 1; } }
    if (r > 31) r = 31;
    if (g > 31) g = 31;
    if (bl > 31) bl = 31;
    return (uint16_t)(r | (g << 5) | (bl << 10));
}

static void pinta_fila(struct snes *s, int y, int fila);
void snes_ppu_linea(struct snes *s, int y)
{
    g_entrelazado = s->entrelazado;
    if (!s->entrelazado) { g_campo = 0; pinta_fila(s, y, y - 1); return; }
    for (g_campo = 0; g_campo < 2; g_campo++) pinta_fila(s, y, 2 * (y - 1) + g_campo);
}
static void pinta_fila(struct snes *s, int y, int fila)
{
    struct snes_ppu *p = &s->ppu;
    uint32_t *dst = s->destino + (uint32_t)fila * SNES_ANCHO;
    int modo = p->bgmode & 7;
    int hires = modo == 5 || modo == 6, pseudo = (p->setini & 8) != 0;
    int ancho = (hires || pseudo) ? 512 : 256;
    s->linea_alta[fila] = (uint8_t)(ancho == 512);
    int brillo = p->inidisp & 15;
    if (p->inidisp & 0x80) { for (int x = 0; x < ancho; x++) dst[x] = 0; return; }
    int ab = hires ? 512 : 256;                     /* resolucion de los fondos */
    for (int l = 0; l < L_OBJ; l++) for (int x = 0; x < ab; x++) g_capa[l][x] = 0;
    /* prioridades (mas alto = delante); los sprites 0-3 en zobj */
    int zobj[4];
    uint8_t capas = (uint8_t)(p->tm | p->ts);
    switch (modo) {
    case 0:
        zobj[3] = 12; zobj[2] = 9; zobj[1] = 6; zobj[0] = 3;
        if (capas & 1) pinta_bg(s, 0, y, 2, 8, 11, ab, 0);
        if (capas & 2) pinta_bg(s, 1, y, 2, 7, 10, ab, 32);
        if (capas & 4) pinta_bg(s, 2, y, 2, 2, 5, ab, 64);
        if (capas & 8) pinta_bg(s, 3, y, 2, 1, 4, ab, 96);
        break;
    case 1:
        zobj[3] = 11; zobj[2] = 8; zobj[1] = 5; zobj[0] = 2;
        if (capas & 1) pinta_bg(s, 0, y, 4, 7, 10, ab, 0);
        if (capas & 2) pinta_bg(s, 1, y, 4, 6, 9, ab, 0);
        if (capas & 4) pinta_bg(s, 2, y, 2, 1, (p->bgmode & 8) ? 12 : 3, ab, 0);
        break;
    case 2: case 3: case 4: case 5:
        zobj[3] = 8; zobj[2] = 6; zobj[1] = 4; zobj[0] = 2;
        if (capas & 1) pinta_bg(s, 0, y, modo == 3 || modo == 4 ? 8 : 4, 3, 7, ab, 0);
        if (capas & 2) pinta_bg(s, 1, y, modo == 4 || modo == 5 ? 2 : 4, 1, 5, ab, 0);
        break;
    case 6:
        zobj[3] = 8; zobj[2] = 6; zobj[1] = 4; zobj[0] = 2;
        if (capas & 1) pinta_bg(s, 0, y, 4, 3, 7, ab, 0);
        break;
    default: {
        int ext = (p->setini & 0x40) != 0;
        zobj[3] = 8; zobj[2] = 6; zobj[1] = 4; zobj[0] = 2;
        pinta_m7(s, y, ext, 3, 1, 5);
        break; }
    }
    if (capas & 0x10) pinta_obj(s, y, zobj); else for (int x = 0; x < 256; x++) g_capa[L_OBJ][x] = 0;
    if ((p->tmw | p->tsw) & 0x1F || (p->cgwsel & 0xF0)) ventanas(s);
    else for (int x = 0; x < 256; x++) g_ventana[5][x] = 0;

    /* componer */
    uint16_t fondo = pal(p, 0);
    int resta = (p->cgadsub & 0x80) != 0, mitad = (p->cgadsub & 0x40) != 0, con_sub = (p->cgwsel & 2) != 0;
    int negro = (p->cgwsel >> 6) & 3, evita = (p->cgwsel >> 4) & 3;
    int hay_mat = (p->cgadsub & 0x3F) && evita != 3;
    int pide_sub = (hay_mat && con_sub) || ancho == 512;
    /* las capas de cada pantalla, de delante hacia atras no hace falta: se busca la de prioridad mayor */
    int nm = 0, ns = 0; int lm[L_N], ls[L_N]; const uint8_t *vm[L_N], *vs[L_N];
    for (int l = 0; l < L_N; l++) {
        if (p->tm >> l & 1) { lm[nm] = l; vm[nm] = (p->tmw >> l & 1) ? g_ventana[l] : 0; nm++; }
        if (pide_sub && (p->ts >> l & 1)) { ls[ns] = l; vs[ns] = (p->tsw >> l & 1) ? g_ventana[l] : 0; ns++; }
    }
    /* el brillo, en tabla */
    uint8_t lut[32];
    for (int k = 0; k < 32; k++) { int v = (k << 3) | (k >> 2); lut[k] = (uint8_t)(brillo >= 15 ? v : brillo ? v * (brillo + 1) / 16 : 0); }
    for (int x = 0; x < ancho; x++) {
        int sx = ancho == 512 ? x >> 1 : x;                 /* punto de 256 para ventanas y sprites */
        int xm = hires ? (x | 1) : sx, xs = hires ? (x & ~1) : sx;
        uint32_t mp = 0, sp = 0; int mcapa = 5, scapa = 5;
        for (int k = 0; k < nm; k++) {
            int l = lm[k]; uint32_t v = g_capa[l][l == L_OBJ ? sx : xm];
            if (v > mp && !(vm[k] && vm[k][sx])) { mp = v; mcapa = l; }
        }
        for (int k = 0; k < ns; k++) {
            int l = ls[k]; uint32_t v = g_capa[l][l == L_OBJ ? sx : xs];
            if (v > sp && !(vs[k] && vs[k][sx])) { sp = v; scapa = l; }
        }
        uint16_t cm = mcapa == 5 ? fondo : (uint16_t)(mp & 0x7FFF);
        uint16_t cs = scapa == 5 ? p->fijo : (uint16_t)(sp & 0x7FFF);
        int dentro = g_ventana[5][sx];
        int pon_negro = negro == 3 || (negro == 1 && !dentro) || (negro == 2 && dentro);
        if (pon_negro) cm = 0;
        uint16_t final = cm;
        if (hay_mat) {
            int sin_mat = (evita == 1 && !dentro) || (evita == 2 && dentro);
            int capa_mat = mcapa == 5 ? (p->cgadsub >> 5) & 1 : mcapa == L_OBJ ? ((p->cgadsub >> 4) & 1) && (mp & 0x8000) : (p->cgadsub >> mcapa) & 1;
            if (!sin_mat && capa_mat) {
                uint16_t otro = con_sub ? cs : p->fijo;
                int m = mitad && !pon_negro && !(con_sub && scapa == 5);
                final = mezcla(cm, otro, resta, m);
            }
        }
        if (ancho == 512 && !(x & 1)) final = scapa == 5 ? fondo : cs;   /* en 512, los pares son la pantalla secundaria */
        dst[x] = ((uint32_t)lut[final & 31] << 16) | ((uint32_t)lut[(final >> 5) & 31] << 8) | lut[(final >> 10) & 31];
    }

}
