/* SOMA_379_NES: ver nes.h */
#include "nes.h"
#include <stddef.h>

#define EST_MAGIA 0x3153454Eu              /* "NES1" */
#define CPU_FREC 1789773
static int g_sync_c, g_sync_d;           /* ciclos (APU) y puntos (PPU) de la instruccion en curso ya adelantados */
static int g_en_instr;                    /* se esta ejecutando una instruccion (para saber si un flanco de NMI llega en su ultimo ciclo) */

static void cp(void *d, const void *s, uint32_t n) { uint8_t *a = (uint8_t *)d; const uint8_t *b = (const uint8_t *)s; while (n--) *a++ = *b++; }
static void cero(void *d, uint32_t n) { uint8_t *a = (uint8_t *)d; while (n--) *a++ = 0; }

/* la paleta de la 2C02 (la de casi todos los emuladores) */
static const uint32_t PALETA[64] = {
    0x7C7C7C, 0x0000FC, 0x0000BC, 0x4428BC, 0x940084, 0xA80020, 0xA81000, 0x881400, 0x503000, 0x007800, 0x006800, 0x005800, 0x004058, 0x000000, 0x000000, 0x000000,
    0xBCBCBC, 0x0078F8, 0x0058F8, 0x6844FC, 0xD800CC, 0xE40058, 0xF83800, 0xE45C10, 0xAC7C00, 0x00B800, 0x00A800, 0x00A844, 0x008888, 0x000000, 0x000000, 0x000000,
    0xF8F8F8, 0x3CBCFC, 0x6888FC, 0x9878F8, 0xF878F8, 0xF85898, 0xF87858, 0xFCA044, 0xF8B800, 0xB8F818, 0x58D854, 0x58F898, 0x00E8D8, 0x787878, 0x000000, 0x000000,
    0xFCFCFC, 0xA4E4FC, 0xB8B8F8, 0xD8B8F8, 0xF8B8F8, 0xF8A4C0, 0xF0D0B0, 0xFCE0A8, 0xF8D878, 0xD8F878, 0xB8F8B8, 0xB8F8D8, 0x00FCFC, 0xF8D8F8, 0x000000, 0x000000 };

uint32_t nes_color(int i) { return PALETA[i & 63]; }   /* SOMA_777_DECO_NES */

/* ================================================================ cartucho y mapeadores */
static void bancos(struct nes *n)
{
    uint32_t pt = n->prg_tam, nb8 = pt / 8192, nb16 = pt / 16384, nb32 = pt / 32768;
    uint32_t ct = n->chr_tam, c1 = ct / 1024;
    if (!nb8) nb8 = 1;
    if (!nb16) nb16 = 1;
    if (!nb32) nb32 = 1;
    if (!c1) c1 = 1;
#define P8(i, b) n->prg_off[i] = ((uint32_t)(b) % nb8) * 8192u
#define P16(i, b) do { uint32_t _b = ((uint32_t)(b) % nb16) * 16384u; n->prg_off[i] = _b; n->prg_off[(i) + 1] = _b + 8192u; } while (0)
#define P32(b) do { uint32_t _b = ((uint32_t)(b) % nb32) * 32768u; for (int _i = 0; _i < 4; _i++) n->prg_off[_i] = _b + (uint32_t)_i * 8192u; } while (0)
#define C1(i, b) n->chr_off[i] = ((uint32_t)(b) % c1) * 1024u
#define C4(i, b) do { for (int _k = 0; _k < 4; _k++) C1((i) + _k, (uint32_t)(b) * 4u + (uint32_t)_k); } while (0)
#define C8(b) do { for (int _k = 0; _k < 8; _k++) C1(_k, (uint32_t)(b) * 8u + (uint32_t)_k); } while (0)
    switch (n->mapper) {
    case 1: {
        uint32_t base = (pt > 262144 && (n->m1_chr0 & 0x10)) ? 16 : 0;          /* SUROM: 512 KB en dos mitades */
        int modo = (n->m1_ctrl >> 2) & 3, p = n->m1_prg & 15;
        if (modo < 2) P32((base + (uint32_t)(p & 14)) >> 1);
        else if (modo == 2) { P16(0, base); P16(2, base + (uint32_t)p); }
        else { P16(0, base + (uint32_t)p); P16(2, pt > 262144 ? base + 15 : nb16 - 1); }
        if (n->m1_ctrl & 0x10) { C4(0, n->m1_chr0); C4(4, n->m1_chr1); }
        else C8((n->m1_chr0 & 0x1E) >> 1);
        static const int ESP[4] = { 2, 3, 1, 0 };
        n->espejo = ESP[n->m1_ctrl & 3];
        n->prg_ram_on = !(n->m1_prg & 0x10);
        break;
    }
    case 2: P16(0, n->m_reg); P16(2, nb16 - 1); C8(0); break;
    case 3: P32(0); C8(n->m_reg); break;
    case 4: {
        if (n->m3_sel & 0x40) { P8(0, nb8 - 2); P8(1, n->m3_r[7]); P8(2, n->m3_r[6]); P8(3, nb8 - 1); }
        else { P8(0, n->m3_r[6]); P8(1, n->m3_r[7]); P8(2, nb8 - 2); P8(3, nb8 - 1); }
        int inv = (n->m3_sel & 0x80) ? 4 : 0;
        C1(0 ^ inv, n->m3_r[0] & 0xFE); C1(1 ^ inv, n->m3_r[0] | 1); C1(2 ^ inv, n->m3_r[1] & 0xFE); C1(3 ^ inv, n->m3_r[1] | 1);
        C1(4 ^ inv, n->m3_r[2]); C1(5 ^ inv, n->m3_r[3]); C1(6 ^ inv, n->m3_r[4]); C1(7 ^ inv, n->m3_r[5]);
        break;
    }
    case 7: P32(n->m_reg & 15); C8(0); n->espejo = (n->m_reg & 0x10) ? 3 : 2; break;
    case 11: P32(n->m_reg & 3); C8(n->m_reg >> 4); break;
    case 66: P32((n->m_reg >> 4) & 3); C8(n->m_reg & 3); break;
    case 71: P16(0, n->m_reg); P16(2, nb16 - 1); C8(0); break;
    default: P32(0); if (pt <= 16384) { n->prg_off[2] = 0; n->prg_off[3] = 8192u % (pt ? pt : 1); } C8(0); break;   /* NROM: 16 KB repetidos */
    }
}
static void mapper_esc(struct nes *n, uint16_t a, uint8_t v)
{
    switch (n->mapper) {
    case 1:
        if (v & 0x80) { n->m1_sh = 0; n->m1_n = 0; n->m1_ctrl |= 0x0C; break; }
        n->m1_sh = (uint8_t)((n->m1_sh >> 1) | ((v & 1) << 4));
        if (++n->m1_n == 5) {
            switch ((a >> 13) & 3) { case 0: n->m1_ctrl = n->m1_sh; break; case 1: n->m1_chr0 = n->m1_sh; break; case 2: n->m1_chr1 = n->m1_sh; break; default: n->m1_prg = n->m1_sh; break; }
            n->m1_sh = 0; n->m1_n = 0;
        }
        break;
    case 4:
        switch (a & 0xE001) {
        case 0x8000: n->m3_sel = v; break;
        case 0x8001: n->m3_r[n->m3_sel & 7] = v; break;
        case 0xA000: if (n->espejo != 4) n->espejo = (v & 1) ? 0 : 1; break;
        case 0xA001: n->prg_ram_on = (v & 0x80) != 0; break;
        case 0xC000: n->m3_latch = v; break;
        case 0xC001: n->m3_cont = 0; n->m3_recarga = 1; break;
        case 0xE000: n->m3_irq_on = 0; n->m3_irq = 0; break;
        default: n->m3_irq_on = 1; break;
        }
        break;
    case 71: if (a >= 0xC000) n->m_reg = v; else if (a >= 0x9000 && a < 0xA000) n->espejo = (v & 0x10) ? 3 : 2; break;   /* Fire Hawk: una pantalla */
    case 2: case 3: case 7: case 11: case 66: n->m_reg = v; break;
    default: break;
    }
    bancos(n);
}
static void mmc3_linea(struct nes *n)
{
    if (!n->m3_cont || n->m3_recarga) { n->m3_cont = n->m3_latch; n->m3_recarga = 0; }
    else n->m3_cont--;
    if (!n->m3_cont && n->m3_irq_on) n->m3_irq = 1;
}

/* ================================================================ la PPU */
static uint16_t nt_dir(const struct nes *n, uint16_t a)
{
    a &= 0x0FFF;
    switch (n->espejo) {
    case 0: return (uint16_t)(((a >> 1) & 0x400) | (a & 0x3FF));      /* horizontal: 2000=2400, 2800=2C00 */
    case 1: return (uint16_t)(a & 0x7FF);                               /* vertical */
    case 2: return (uint16_t)(a & 0x3FF);
    case 3: return (uint16_t)(0x400 | (a & 0x3FF));
    default: return a;                                                  /* cuatro pantallas */
    }
}
static void mmc3_linea(struct nes *n);
static void a12(struct nes *n, uint16_t a)
{
    int alto = (a & 0x1000) != 0;
    if (alto && !n->a12_ant && n->ppu_t - n->a12_bajo >= 10 && n->mapper == 4) mmc3_linea(n);   /* subida tras estar bajo un rato */
    if (!alto && n->a12_ant) n->a12_bajo = n->ppu_t;
    n->a12_ant = alto;
}
uint8_t nes_ppu_lee(struct nes *n, uint16_t a)
{
    a &= 0x3FFF;
    a12(n, a);
    if (a < 0x2000) { const uint8_t *c = n->chr_es_ram ? n->chr_ram : n->chr; return c[(n->chr_off[(a >> 10) & 7] + (a & 0x3FF)) % (n->chr_tam ? n->chr_tam : 8192)]; }
    if (a < 0x3F00) return n->ppu.vram[nt_dir(n, a)];
    a &= 0x1F; if ((a & 0x13) == 0x10) a &= 0x0F;
    return n->ppu.pal[a];
}
static void ppu_esc_mem(struct nes *n, uint16_t a, uint8_t v)
{
    a &= 0x3FFF;
    a12(n, a);
    if (a < 0x2000) { if (n->chr_es_ram) n->chr_ram[(n->chr_off[(a >> 10) & 7] + (a & 0x3FF)) & 8191] = v; return; }
    if (a < 0x3F00) { n->ppu.vram[nt_dir(n, a)] = v; return; }
    a &= 0x1F; if ((a & 0x13) == 0x10) a &= 0x0F;
    n->ppu.pal[a] = (uint8_t)(v & 0x3F);
}
static void nmi_comprueba(struct nes *n)
{
    int l = (n->ppu.estado & 0x80) && (n->ppu.ctrl & 0x80);
    if (l && !n->ppu.nmi_linea) { n->cpu.nmi_pend = 1; if (g_en_instr && g_sync_d >= (n->cpu.op_ciclos - 1) * 3) n->cpu.nmi_retrasa = 1; }
    n->ppu.nmi_linea = l;
}
static uint8_t ppu_reg_lee(struct nes *n, uint16_t r)
{
    struct nes_ppu *p = &n->ppu;
    switch (r & 7) {
    case 2: {
        int vbl = n->pal ? 241 : 241;
        if (p->linea == vbl && p->punto == 1) p->suprime = 1;                       /* carrera: la vblank no llega a ponerse */
        uint8_t v = (uint8_t)((p->estado & 0xE0) | (p->bus & 0x1F));
        if (p->linea == vbl && (p->punto == 2 || p->punto == 3)) n->cpu.nmi_pend = 0;   /* ni su NMI */
        p->estado &= 0x7F; p->w = 0; nmi_comprueba(n); p->bus = v; return v;
    }
    case 4: p->bus = p->oam[p->oam_dir]; return p->bus;
    case 7: {
        uint16_t a = p->v & 0x3FFF; uint8_t v;
        if (a < 0x3F00) { v = p->buffer; p->buffer = nes_ppu_lee(n, a); }
        else { v = (uint8_t)((nes_ppu_lee(n, a) & 0x3F) | (p->bus & 0xC0)); p->buffer = nes_ppu_lee(n, (uint16_t)(a - 0x1000)); }
        p->v = (uint16_t)((p->v + ((p->ctrl & 4) ? 32 : 1)) & 0x7FFF);
        p->bus = v; return v;
    }
    default: return p->bus;
    }
}
static void ppu_reg_esc(struct nes *n, uint16_t r, uint8_t v)
{
    struct nes_ppu *p = &n->ppu;
    p->bus = v;
    switch (r & 7) {
    case 0: if (!(v & 0x80) && p->linea == 241 && p->punto <= 3) n->cpu.nmi_pend = 0;   /* apagar la NMI justo al empezar la vblank la cancela */
            p->ctrl = v; p->t = (uint16_t)((p->t & 0xF3FF) | ((v & 3) << 10)); nmi_comprueba(n); break;
    case 1: p->mask = v; break;
    case 3: p->oam_dir = v; break;
    case 4: p->oam[p->oam_dir++] = v; break;
    case 5:
        if (!p->w) { p->t = (uint16_t)((p->t & 0xFFE0) | (v >> 3)); p->x = (uint8_t)(v & 7); p->w = 1; }
        else { p->t = (uint16_t)((p->t & 0x8C1F) | ((v & 7) << 12) | ((v & 0xF8) << 2)); p->w = 0; }
        break;
    case 6:
        if (!p->w) { p->t = (uint16_t)((p->t & 0x00FF) | ((v & 0x3F) << 8)); p->w = 1; }
        else { p->t = (uint16_t)((p->t & 0xFF00) | v); p->v = p->t; p->w = 0; a12(n, p->v); }
        break;
    case 7: ppu_esc_mem(n, p->v, v); p->v = (uint16_t)((p->v + ((p->ctrl & 4) ? 32 : 1)) & 0x7FFF); a12(n, p->v); break;
    default: break;
    }
}
static void inc_x(struct nes_ppu *p) { if ((p->v & 0x1F) == 31) { p->v &= (uint16_t)~0x1F; p->v ^= 0x0400; } else p->v++; }
static void inc_y(struct nes_ppu *p)
{
    if ((p->v & 0x7000) != 0x7000) { p->v += 0x1000; return; }
    p->v &= (uint16_t)~0x7000;
    int y = (p->v & 0x3E0) >> 5;
    if (y == 29) { y = 0; p->v ^= 0x0800; } else if (y == 31) y = 0; else y++;
    p->v = (uint16_t)((p->v & ~0x3E0) | (y << 5));
}
/* punto 257: que sprites hay en la linea siguiente (los 8 primeros; el noveno marca el desbordamiento) */
static void evalua_sprites(struct nes *n)
{
    struct nes_ppu *p = &n->ppu;
    int h = (p->ctrl & 0x20) ? 16 : 8, cuenta = 0, linea = p->linea >= 240 ? -100 : p->linea;
    p->nspr = 0; p->spr0 = 0;
    for (int i = 0; i < 64; i++) {
        int fila = linea - p->oam[i * 4];
        if (fila < 0 || fila >= h) continue;
        if (cuenta == 8) { p->estado |= 0x20; break; }
        p->spr_lo[cuenta] = (uint8_t)i;                    /* de momento, el indice; los patrones se leen en el punto 261 */
        if (i == 0) p->spr0 = 1;
        cuenta++;
    }
    p->nspr = cuenta;
}
/* puntos 261..: los patrones de esos sprites (y los huecos leen el patron $FF: el MMC3 lo nota en A12) */
static void lee_sprites(struct nes *n)
{
    struct nes_ppu *p = &n->ppu;
    int h = (p->ctrl & 0x20) ? 16 : 8, linea = p->linea;
    for (int k = 0; k < 8; k++) {
        if (k >= p->nspr) {
            uint16_t dir = (uint16_t)(h == 16 ? 0x1000 + 0xFE * 16 : ((p->ctrl & 8) ? 0x1000 : 0) + 0xFF * 16);
            (void)nes_ppu_lee(n, dir); (void)nes_ppu_lee(n, (uint16_t)(dir + 8));
            continue;
        }
        int i = p->spr_lo[k], fila = linea - p->oam[i * 4];
        uint8_t tile = p->oam[i * 4 + 1], attr = p->oam[i * 4 + 2];
        if (attr & 0x80) fila = h - 1 - fila;
        uint16_t dir;
        if (h == 16) dir = (uint16_t)(((tile & 1) ? 0x1000 : 0) + (tile & 0xFE) * 16 + (fila >= 8 ? 16 : 0) + (fila & 7));
        else dir = (uint16_t)(((p->ctrl & 8) ? 0x1000 : 0) + tile * 16 + fila);
        p->spr_lo[k] = nes_ppu_lee(n, dir); p->spr_hi[k] = nes_ppu_lee(n, (uint16_t)(dir + 8));
        p->spr_x[k] = p->oam[i * 4 + 3]; p->spr_attr[k] = attr;
    }
}
/* los bits de enfasis de $2001 oscurecen (a un 81 %) los colores que no se enfatizan; en PAL el rojo y el verde van cambiados */
static uint32_t enfasis(uint32_t c, int e, int pal)
{
    if (pal) e = (e & 4) | ((e & 1) << 1) | ((e & 2) >> 1);
    uint32_t r = (c >> 16) & 255, g = (c >> 8) & 255, b = c & 255;
    if (e & 6) r = r * 209 / 256;               /* se enfatiza el verde o el azul: baja el rojo */
    if (e & 5) g = g * 209 / 256;
    if (e & 3) b = b * 209 / 256;
    return (c & 0xFF000000u) | (r << 16) | (g << 8) | b;
}
static void pixel(struct nes *n, int x)
{
    struct nes_ppu *p = &n->ppu;
    int bg = 0, sp = 0, prio = 0, es0 = 0;
    if ((p->mask & 8) && (x >= 8 || (p->mask & 2))) {
        int b = 15 - (p->x & 7);                                       /* SOMA_571_FUZZ_ARCHIVOS: x es de 3 bits (una partida danada traia otra cosa) */
        int c = ((p->sh_lo >> b) & 1) | ((p->sh_hi >> b) & 1) << 1;
        if (c) bg = c | (((p->sh_alo >> b) & 1) | ((p->sh_ahi >> b) & 1) << 1) << 2;
    }
    if ((p->mask & 0x10) && (x >= 8 || (p->mask & 4))) {
        for (int i = 0; i < p->nspr; i++) {
            int off = x - p->spr_x[i];
            if (off < 0 || off > 7) continue;
            int b = (p->spr_attr[i] & 0x40) ? off : 7 - off;
            int c = ((p->spr_lo[i] >> b) & 1) | ((p->spr_hi[i] >> b) & 1) << 1;
            if (!c) continue;
            sp = 0x10 | (p->spr_attr[i] & 3) << 2 | c; prio = p->spr_attr[i] & 0x20; es0 = i == 0 && p->spr0;
            break;
        }
    }
    if (es0 && bg && x != 255) p->estado |= 0x40;
    int idx = !bg && !sp ? 0 : !bg ? sp : !sp ? bg : (prio ? bg : sp);
    if (!n->destino) return;
    int pi = idx & 0x1F; if ((pi & 0x13) == 0x10) pi &= 0x0F;
    uint8_t c = p->pal[pi];
    if (p->mask & 1) c &= 0x30;
    uint32_t col = PALETA[c & 63];
    if (p->mask & 0xE0) col = enfasis(col, p->mask >> 5, n->pal);
    n->destino[p->linea * NES_ANCHO + x] = col;
}
static void ppu_punto(struct nes *n)
{
    struct nes_ppu *p = &n->ppu;
    n->ppu_t++;
    int render = (p->mask & 0x18) != 0, visible = p->linea < 240, pre = p->linea == (n->pal ? 311 : 261), d = p->punto;
    if (render && (visible || pre)) {
        /* orden de cada punto: desplazar, recargar (cada 8) y pintar */
        if ((d >= 2 && d <= 257) || (d >= 322 && d <= 337)) { p->sh_lo <<= 1; p->sh_hi <<= 1; p->sh_alo <<= 1; p->sh_ahi <<= 1; }
        if (((d >= 9 && d <= 257) || d == 329 || d == 337) && ((d - 1) & 7) == 0) {   /* recarga: 9, 17... 257, 329 y 337 */
            p->sh_lo = (uint16_t)((p->sh_lo & 0xFF00) | p->plo); p->sh_hi = (uint16_t)((p->sh_hi & 0xFF00) | p->phi);
            p->sh_alo = (uint16_t)((p->sh_alo & 0xFF00) | ((p->at & 1) ? 0xFF : 0)); p->sh_ahi = (uint16_t)((p->sh_ahi & 0xFF00) | ((p->at & 2) ? 0xFF : 0));
        }
        if (visible && d >= 1 && d <= 256) pixel(n, d - 1);
        if ((d >= 1 && d <= 256) || (d >= 321 && d <= 336)) {
            switch ((d - 1) & 7) {
            case 0:
                p->nt = nes_ppu_lee(n, (uint16_t)(0x2000 | (p->v & 0x0FFF)));
                break;
            case 2: { uint8_t at = nes_ppu_lee(n, (uint16_t)(0x23C0 | (p->v & 0x0C00) | ((p->v >> 4) & 0x38) | ((p->v >> 2) & 7)));
                      p->at = (uint8_t)((at >> (((p->v >> 4) & 4) | (p->v & 2))) & 3); break; }
            case 4: p->plo = nes_ppu_lee(n, (uint16_t)(((p->ctrl & 0x10) ? 0x1000 : 0) + p->nt * 16 + ((p->v >> 12) & 7))); break;
            case 6: p->phi = nes_ppu_lee(n, (uint16_t)(((p->ctrl & 0x10) ? 0x1000 : 0) + p->nt * 16 + ((p->v >> 12) & 7) + 8)); break;
            case 7: inc_x(p); break;
            default: break;
            }
        }
        if (d == 256) inc_y(p);
        if (d == 257) { p->v = (uint16_t)((p->v & ~0x041F) | (p->t & 0x041F)); evalua_sprites(n); }   /* en la linea previa no hay sprites, pero si las lecturas */
        if (d == 261) lee_sprites(n);
        if (d == 337 || d == 339) (void)0;
        if (pre && d >= 280 && d <= 304) p->v = (uint16_t)((p->v & ~0x7BE0) | (p->t & 0x7BE0));
    } else if (visible && d >= 1 && d <= 256 && n->destino) {
        /* con la pantalla apagada se ve el color 0 (o el de la paleta a la que apunta v) */
        uint16_t a = p->v & 0x3FFF; int c = a >= 0x3F00 ? nes_ppu_lee(n, a) : n->ppu.pal[0];
        n->destino[p->linea * NES_ANCHO + d - 1] = PALETA[c & 63];
    }
    if (p->linea == 241 && d == 1) { if (!p->suprime) p->estado |= 0x80; p->suprime = 0; nmi_comprueba(n); n->cuadro_listo = 1; }
    if (pre && d == 1) { p->estado &= 0x1F; nmi_comprueba(n); }
    /* avanzar */
    if (pre && d == 339 && p->impar && render && !n->pal) p->punto = 340;
    if (++p->punto > 340) {
        p->punto = 0;
        if (++p->linea > (n->pal ? 311 : 261)) { p->linea = 0; p->impar ^= 1; }
    }
}

/* ================================================================ la APU */
static const uint8_t LARGOS[32] = { 10, 254, 20, 2, 40, 4, 80, 6, 160, 8, 60, 10, 14, 12, 26, 14, 12, 16, 24, 18, 48, 20, 96, 22, 192, 24, 72, 26, 16, 28, 32, 30 };
static const uint8_t DUTY[4][8] = { { 0, 1, 0, 0, 0, 0, 0, 0 }, { 0, 1, 1, 0, 0, 0, 0, 0 }, { 0, 1, 1, 1, 1, 0, 0, 0 }, { 1, 0, 0, 1, 1, 1, 1, 1 } };
static const uint16_t RUIDO[16] = { 4, 8, 16, 32, 64, 96, 128, 160, 202, 254, 380, 508, 762, 1016, 2034, 4068 };
static const uint16_t DMC[16] = { 428, 380, 340, 320, 286, 254, 226, 214, 190, 160, 142, 128, 106, 84, 72, 54 };
static const uint8_t TRI[32] = { 15, 14, 13, 12, 11, 10, 9, 8, 7, 6, 5, 4, 3, 2, 1, 0, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15 };
static int32_t MEZ_P[31], MEZ_T[203]; static int g_mez_listo;
static void mezcla_ini(void)
{
    if (g_mez_listo) return;
    /* pulso: 95.52 / (8128 / n + 100); triangulo+ruido+DMC: 163.67 / (24329 / n + 100); en 1/32768 */
    for (int i = 1; i < 31; i++) MEZ_P[i] = (int32_t)((int64_t)9552 * 32768 / ((int64_t)812800 / i + 10000));
    for (int i = 1; i < 203; i++) MEZ_T[i] = (int32_t)((int64_t)16367 * 32768 / ((int64_t)2432900 / i + 10000));
    g_mez_listo = 1;
}
static void envolvente(int *ini, int *div, int *nivel, int per, int bucle)
{
    if (*ini) { *ini = 0; *nivel = 15; *div = per; return; }
    if (*div > 0) { (*div)--; return; }                                /* SOMA_571_FUZZ_ARCHIVOS: negativo (partida danada) = recarga */
    *div = per;
    if (*nivel) (*nivel)--; else if (bucle) *nivel = 15;
}
static int barrido_destino(const struct nes_pulso *q, int uno)
{
    int c = q->periodo >> q->sw_sh;
    return q->sw_neg ? q->periodo - c - (uno ? 1 : 0) : q->periodo + c;
}
static void cuarto(struct nes *n)
{
    struct nes_apu *a = &n->apu;
    for (int i = 0; i < 2; i++) envolvente(&a->p[i].env_ini, &a->p[i].env_div, &a->p[i].env_nivel, a->p[i].env_per, a->p[i].halt);
    envolvente(&a->r_env_ini, &a->r_env_div, &a->r_env_nivel, a->r_env_per, a->r_halt);
    if (a->t_lin_recarga) a->t_lin = a->t_lin_per; else if (a->t_lin) a->t_lin--;
    if (!a->t_ctrl) a->t_lin_recarga = 0;
}
static void medio(struct nes *n)
{
    struct nes_apu *a = &n->apu;
    for (int i = 0; i < 2; i++) {
        struct nes_pulso *q = &a->p[i];
        if (!q->halt && q->largo) q->largo--;
        int dst = barrido_destino(q, i == 0);
        if (!q->sw_div && q->sw_on && q->sw_sh && q->periodo >= 8 && dst <= 0x7FF) q->periodo = dst;
        if (!q->sw_div || q->sw_recarga) { q->sw_div = q->sw_per; q->sw_recarga = 0; } else q->sw_div--;
    }
    if (!a->t_ctrl && a->t_largo) a->t_largo--;
    if (!a->r_halt && a->r_largo) a->r_largo--;
}
static void apu_ciclo(struct nes *n)
{
    struct nes_apu *a = &n->apu;
    /* contador de cuadros (en ciclos de CPU) */
    a->fc_ciclo++;
    if (!a->fc_modo) {
        if (a->fc_ciclo == 7457) cuarto(n);
        else if (a->fc_ciclo == 14913) { cuarto(n); medio(n); }
        else if (a->fc_ciclo == 22371) cuarto(n);
        else if (a->fc_ciclo == 29829) { cuarto(n); medio(n); if (!a->fc_inhibe) a->fc_irq = 1; }
        else if (a->fc_ciclo >= 29830) { a->fc_ciclo = 0; if (!a->fc_inhibe) a->fc_irq = 1; }
    } else {
        if (a->fc_ciclo == 7457) cuarto(n);
        else if (a->fc_ciclo == 14913) { cuarto(n); medio(n); }
        else if (a->fc_ciclo == 22371) cuarto(n);
        else if (a->fc_ciclo == 37281) { cuarto(n); medio(n); }
        else if (a->fc_ciclo >= 37282) a->fc_ciclo = 0;
    }
    /* triangulo: cada ciclo de CPU */
    if (a->t_timer) a->t_timer--;
    else { a->t_timer = a->t_periodo; if (a->t_largo && a->t_lin && a->t_periodo >= 2) a->t_paso = (a->t_paso + 1) & 31; }
    /* DMC */
    if (a->d_timer) a->d_timer--;
    else {
        a->d_timer = a->d_periodo - 1;
        if (!a->d_silencio) { if (a->d_sh & 1) { if (a->d_nivel <= 125) a->d_nivel += 2; } else if (a->d_nivel >= 2) a->d_nivel -= 2; }
        a->d_sh >>= 1;
        if (--a->d_bits <= 0) {
            a->d_bits = 8;
            if (a->d_hay_buffer) { a->d_silencio = 0; a->d_sh = a->d_buffer; a->d_hay_buffer = 0; } else a->d_silencio = 1;
        }
    }
    if (!a->d_hay_buffer && a->d_quedan) {
        a->d_buffer = n->cpu.lee(n->cpu.ctx, (uint16_t)a->d_dir); a->d_hay_buffer = 1;
        a->d_dir = a->d_dir == 0xFFFF ? 0x8000 : a->d_dir + 1;
        if (!--a->d_quedan) { if (a->d_bucle) { a->d_dir = a->d_dir_ini; a->d_quedan = a->d_largo_ini; } else if (a->d_irq_on) a->d_irq = 1; }
    }
    /* pulsos y ruido: cada dos ciclos */
    a->ciclo_par ^= 1;
    if (a->ciclo_par) {
        for (int i = 0; i < 2; i++) { struct nes_pulso *q = &a->p[i]; if (q->timer) q->timer--; else { q->timer = q->periodo; q->paso = (q->paso + 1) & 7; } }
        if (a->r_timer) a->r_timer--;
        else {
            a->r_timer = a->r_periodo;
            int fb = (a->r_lfsr & 1) ^ ((a->r_lfsr >> (a->r_modo ? 6 : 1)) & 1);
            a->r_lfsr = (uint16_t)((a->r_lfsr >> 1) | (fb << 14));
        }
    }
    if (!n->frec_salida) return;
    /* la mezcla */
    int s[2];
    for (int i = 0; i < 2; i++) {
        struct nes_pulso *q = &a->p[i];
        int muda = !q->largo || q->periodo < 8 || barrido_destino(q, i == 0) > 0x7FF || !DUTY[q->duty][q->paso];
        s[i] = muda ? 0 : (q->constante ? q->vol : q->env_nivel);
    }
    int tri = TRI[a->t_paso];
    int ru = (!a->r_largo || (a->r_lfsr & 1)) ? 0 : (a->r_constante ? a->r_vol : a->r_env_nivel);
    int32_t m = MEZ_P[s[0] + s[1]] + MEZ_T[3 * tri + 2 * ru + a->d_nivel];
    n->acc += m; n->acc_n++;
    n->pos_rs += (uint32_t)n->frec_salida;
    if (n->pos_rs >= CPU_FREC) {
        n->pos_rs -= CPU_FREC;
        int32_t x = n->acc_n ? (int32_t)(n->acc / n->acc_n) : 0;
        n->acc = 0; n->acc_n = 0;
        int32_t y = x - n->hp_x + ((n->hp_y * 1015) >> 10);     /* sin la componente continua */
        n->hp_x = x; n->hp_y = y;
        int v = y; if (v > 32767) v = 32767; if (v < -32768) v = -32768;
        if (n->n + 2 <= (int)(sizeof n->buf / sizeof n->buf[0])) { n->buf[n->n++] = (int16_t)v; n->buf[n->n++] = (int16_t)v; }
    }
}
static void apu_esc(struct nes *n, uint16_t r, uint8_t v)
{
    struct nes_apu *a = &n->apu;
    if (r <= 0x4007) {
        struct nes_pulso *q = &a->p[(r >> 2) & 1];
        switch (r & 3) {
        case 0: q->duty = v >> 6; q->halt = (v >> 5) & 1; q->constante = (v >> 4) & 1; q->vol = q->env_per = v & 15; break;
        case 1: q->sw_on = v >> 7; q->sw_per = (v >> 4) & 7; q->sw_neg = (v >> 3) & 1; q->sw_sh = v & 7; q->sw_recarga = 1; break;
        case 2: q->periodo = (q->periodo & 0x700) | v; break;
        default: q->periodo = (q->periodo & 0xFF) | (v & 7) << 8; if (q->on) q->largo = LARGOS[v >> 3]; q->paso = 0; q->env_ini = 1; break;
        }
        return;
    }
    switch (r) {
    case 0x4008: a->t_ctrl = v >> 7; a->t_lin_per = v & 0x7F; break;
    case 0x400A: a->t_periodo = (a->t_periodo & 0x700) | v; break;
    case 0x400B: a->t_periodo = (a->t_periodo & 0xFF) | (v & 7) << 8; if (a->t_on) a->t_largo = LARGOS[v >> 3]; a->t_lin_recarga = 1; break;
    case 0x400C: a->r_halt = (v >> 5) & 1; a->r_constante = (v >> 4) & 1; a->r_vol = a->r_env_per = v & 15; break;
    case 0x400E: a->r_modo = v >> 7; a->r_periodo = RUIDO[v & 15]; break;
    case 0x400F: if (a->r_on) a->r_largo = LARGOS[v >> 3]; a->r_env_ini = 1; break;
    case 0x4010: a->d_irq_on = v >> 7; a->d_bucle = (v >> 6) & 1; a->d_periodo = DMC[v & 15]; if (!a->d_irq_on) a->d_irq = 0; break;
    case 0x4011: a->d_nivel = v & 0x7F; break;
    case 0x4012: a->d_dir_ini = 0xC000 + v * 64; break;
    case 0x4013: a->d_largo_ini = v * 16 + 1; break;
    case 0x4015:
        a->p[0].on = v & 1; a->p[1].on = (v >> 1) & 1; a->t_on = (v >> 2) & 1; a->r_on = (v >> 3) & 1;
        if (!a->p[0].on) a->p[0].largo = 0;
        if (!a->p[1].on) a->p[1].largo = 0;
        if (!a->t_on) a->t_largo = 0;
        if (!a->r_on) a->r_largo = 0;
        a->d_irq = 0;
        if (!(v & 0x10)) a->d_quedan = 0;
        else if (!a->d_quedan) { a->d_dir = a->d_dir_ini; a->d_quedan = a->d_largo_ini; }
        break;
    case 0x4017:
        a->fc_modo = v >> 7; a->fc_inhibe = (v >> 6) & 1; a->fc_ciclo = (n->cpu.ciclos & 1) ? -2 : -1;   /* el cambio llega 3 o 4 ciclos despues */
        if (a->fc_inhibe) a->fc_irq = 0;
        if (a->fc_modo) { cuarto(n); medio(n); }
        break;
    default: break;
    }
}
static uint8_t apu_estado(struct nes *n)
{
    struct nes_apu *a = &n->apu;
    uint8_t v = (uint8_t)((a->p[0].largo ? 1 : 0) | (a->p[1].largo ? 2 : 0) | (a->t_largo ? 4 : 0) | (a->r_largo ? 8 : 0) | (a->d_quedan ? 16 : 0) |
                          (a->fc_irq ? 0x40 : 0) | (a->d_irq ? 0x80 : 0));
    a->fc_irq = 0;
    return v;
}

/* ================================================================ el bus de la CPU */
static int g_dma_ciclos;
#define SYNC_K 2                          /* el acceso a la PPU cae en el segundo punto del ultimo ciclo */
static void ppu_punto(struct nes *n);
static void apu_ciclo(struct nes *n);
static void puntos(struct nes *n, int d)
{
    if (!n->pal) { for (int i = 0; i < d; i++) { ppu_punto(n); g_sync_d++; } return; }
    for (int i = 0; i < d; i++) { n->puntos_resto += 16; while (n->puntos_resto >= 15) { n->puntos_resto -= 15; ppu_punto(n); } g_sync_d++; }   /* PAL: 16/15 por punto NTSC */
}
static void sincroniza(struct nes *n)
{
    int c = n->cpu.op_ciclos - 1, d = c * 3 + SYNC_K;
    while (g_sync_c < c) { apu_ciclo(n); g_sync_c++; }
    if (d > g_sync_d) puntos(n, d - g_sync_d);
}
uint8_t nes_lee(struct nes *n, uint16_t a)
{
    if (a < 0x2000) return n->ram[a & 0x7FF];
    if (a < 0x4000) { sincroniza(n); return ppu_reg_lee(n, a); }
    if (a == 0x4015) { sincroniza(n); return apu_estado(n); }
    if (a == 0x4016 || a == 0x4017) {
        int j = a & 1;
        uint8_t v;
        if (n->estrobo) v = (uint8_t)(n->botones[j] & 1);
        else { v = (uint8_t)(n->sh_mando[j] & 1); n->sh_mando[j] = (uint8_t)(0x80 | (n->sh_mando[j] >> 1)); }
        return (uint8_t)(v | 0x40);
    }
    if (a < 0x6000) return (uint8_t)(a >> 8);                    /* bus abierto */
    if (a < 0x8000) return n->prg_ram_on ? n->prg_ram[a & 0x1FFF] : (uint8_t)(a >> 8);
    return n->prg[(n->prg_off[(a >> 13) & 3] + (a & 0x1FFF)) % n->prg_tam];
}
void nes_esc(struct nes *n, uint16_t a, uint8_t v)
{
    if (a < 0x2000) { n->ram[a & 0x7FF] = v; return; }
    if (a < 0x4000) { sincroniza(n); ppu_reg_esc(n, a, v); return; }
    if (a == 0x4014) {                                       /* DMA de la OAM: 256 bytes, 513 ciclos */
        for (int i = 0; i < 256; i++) n->ppu.oam[(uint8_t)(n->ppu.oam_dir + i)] = nes_lee(n, (uint16_t)(v << 8 | i));
        g_dma_ciclos += 513 + (int)(n->cpu.ciclos & 1);
        return;
    }
    if (a == 0x4016) {
        int e = v & 1;
        if (n->estrobo && !e) { n->sh_mando[0] = n->botones[0]; n->sh_mando[1] = n->botones[1]; }
        n->estrobo = e;
        if (e) { n->sh_mando[0] = n->botones[0]; n->sh_mando[1] = n->botones[1]; }
        return;
    }
    if (a <= 0x4017) { sincroniza(n); if (n->deco_oye) n->deco_oye(n->deco_ctx, a, v, n->cpu.ciclos); apu_esc(n, a, v); return; }   /* SOMA_777 */
    if (a < 0x6000) return;
    if (a < 0x8000) { if (n->prg_ram_on) { n->prg_ram[a & 0x1FFF] = v; n->prg_ram_sucia = 1; } return; }
    mapper_esc(n, a, v);
}
static uint8_t c_lee(void *c, uint16_t a) { return nes_lee((struct nes *)c, a); }
static void c_esc(void *c, uint16_t a, uint8_t v) { nes_esc((struct nes *)c, a, v); }

int nes_paso(struct nes *n)
{
    n->cpu.irq = n->apu.fc_irq || n->apu.d_irq || n->m3_irq;
    g_dma_ciclos = 0; g_sync_c = 0; g_sync_d = 0; g_en_instr = 1;
    int c = c6502_paso(&n->cpu) + g_dma_ciclos;
    while (g_sync_c < c) { apu_ciclo(n); g_sync_c++; }                /* lo que falta de la instruccion */
    if (c * 3 > g_sync_d) puntos(n, c * 3 - g_sync_d);
    g_en_instr = 0;
    return c;
}
void nes_cuadro(struct nes *n)
{
    n->cuadro_listo = 0;
    for (int guarda = 0; !n->cuadro_listo && guarda < 200000; guarda++) nes_paso(n);
    n->cuadros++;
}

/* ================================================================ carga */
int nes_cabecera(const uint8_t *r, uint32_t tam, int *mapper, uint32_t *prg, uint32_t *chr)
{
    if (tam < 16 || r[0] != 'N' || r[1] != 'E' || r[2] != 'S' || r[3] != 0x1A) return 0;
    int m = (r[6] >> 4) | (r[7] & 0xF0);
    uint32_t p = r[4], c = r[5];
    if ((r[7] & 0x0C) == 0x08) { m |= (r[8] & 15) << 8; p |= (uint32_t)(r[9] & 15) << 8; c |= (uint32_t)(r[9] >> 4) << 8; }
    else if (r[12] || r[13] || r[14] || r[15]) m &= 15;                  /* cabeceras viejas con basura ("DiskDude!") */
    if (mapper) *mapper = m;
    if (prg) *prg = p * 16384u;
    if (chr) *chr = c * 8192u;
    return 1;
}
void nes_reinicia(struct nes *n)
{
    cero(&n->ppu, sizeof n->ppu); cero(&n->apu, sizeof n->apu); cero(n->ram, sizeof n->ram);
    n->apu.r_lfsr = 1; n->apu.d_periodo = DMC[0]; n->apu.d_bits = 8; n->apu.r_periodo = RUIDO[0];
    n->m1_ctrl = 0x0C; n->m1_sh = 0; n->m1_n = 0; n->m1_prg = 0; n->m1_chr0 = n->m1_chr1 = 0;
    for (int i = 0; i < 8; i++) n->m3_r[i] = 0;
    n->m3_sel = 0; n->m3_irq = n->m3_irq_on = 0; n->m3_cont = n->m3_latch = 0; n->m3_recarga = 0; n->m_reg = 0;
    n->prg_ram_on = 1;
    bancos(n);
    n->cpu.ctx = n; n->cpu.lee = c_lee; n->cpu.esc = c_esc; n->cpu.decimal = 0;
    c6502_reinicia(&n->cpu);
    n->cuadros = 0; n->n = 0; n->acc = 0; n->acc_n = 0;
    mezcla_ini();
}
int nes_carga(struct nes *n, uint8_t *rom, uint32_t tam, int region)
{
    int m; uint32_t pt, ct;
    if (!nes_cabecera(rom, tam, &m, &pt, &ct)) return -1;
    uint32_t ini = 16 + ((rom[6] & 4) ? 512u : 0u);
    if (!pt || ini + pt > tam) return -1;
    if (ini + pt + ct > tam) ct = (tam - ini - pt) / 8192u * 8192u;       /* CHR cortada: lo que haya */
    if (m != 0 && m != 1 && m != 2 && m != 3 && m != 4 && m != 7 && m != 11 && m != 66 && m != 71) return -2;
    int frec = n->frec_salida;
    cero(n, (uint32_t)offsetof(struct nes, pantalla));
    n->frec_salida = frec;
    n->prg = rom + ini; n->prg_tam = pt;
    n->chr_es_ram = ct == 0;
    n->chr = n->chr_es_ram ? n->chr_ram : rom + ini + pt; n->chr_tam = ct ? ct : 8192;
    n->mapper = m;
    n->espejo = (rom[6] & 8) ? 4 : (rom[6] & 1) ? 1 : 0;
    n->bateria = (rom[6] & 2) != 0;
    int pal = (rom[7] & 0x0C) == 0x08 ? (rom[12] & 3) == 1 : (rom[9] & 1);
    n->pal = region == 2 ? 1 : region >= 0 ? 0 : pal;
    for (int i = 0; i < 8192; i++) n->prg_ram[i] = 0;
    n->titulo[0] = 0;
    nes_reinicia(n);
    return 0;
}
void nes_pon_salida(struct nes *n, int frec) { n->frec_salida = frec; n->n = 0; n->pos_rs = 0; n->acc = 0; n->acc_n = 0; mezcla_ini(); }
int nes_saca(struct nes *n, int16_t *out, int max)
{
    int k = n->n / 2; if (k > max) k = max;
    for (int i = 0; i < k * 2; i++) out[i] = n->buf[i];
    int resto = n->n - k * 2;
    for (int i = 0; i < resto; i++) n->buf[i] = n->buf[k * 2 + i];
    n->n = resto;
    return k;
}

/* ================================================================ partidas guardadas */
#define EST_HASTA ((uint32_t)offsetof(struct nes, buf))
uint32_t nes_estado_tam(void) { return 8 + EST_HASTA; }
uint32_t nes_estado_guarda(const struct nes *n, uint8_t *b, uint32_t cap)
{
    uint32_t t = nes_estado_tam();
    if (cap < t) return 0;
    uint32_t m = EST_MAGIA; cp(b, &m, 4); cp(b + 4, &t, 4); cp(b + 8, n, EST_HASTA);
    return t;
}
int nes_estado_carga(struct nes *n, const uint8_t *b, uint32_t len)
{
    uint32_t m, t;
    if (len < 8) return -1;
    cp(&m, b, 4); cp(&t, b + 4, 4);
    if (m != EST_MAGIA || t != nes_estado_tam() || len < t) return -1;
    /* que sea del mismo cartucho (se mira en el bufer: copiar a una struct temporal costaria otros 280 KB) */
    int mp, ram; uint32_t pt, ct;
    cp(&mp, b + 8 + offsetof(struct nes, mapper), sizeof mp); cp(&ram, b + 8 + offsetof(struct nes, chr_es_ram), sizeof ram);
    cp(&pt, b + 8 + offsetof(struct nes, prg_tam), sizeof pt); cp(&ct, b + 8 + offsetof(struct nes, chr_tam), sizeof ct);
    if (mp != n->mapper || pt != n->prg_tam || ct != n->chr_tam || ram != n->chr_es_ram) return -1;
    uint8_t *prg = n->prg, *chr = n->chr; int frec = n->frec_salida; uint8_t bot[2] = { n->botones[0], n->botones[1] }; uint32_t *dest = n->destino;
    cp(n, b + 8, EST_HASTA);
    n->prg = prg; n->chr = n->chr_es_ram ? n->chr_ram : chr; n->destino = dest; n->botones[0] = bot[0]; n->botones[1] = bot[1];
    n->cpu.ctx = n; n->cpu.lee = c_lee; n->cpu.esc = c_esc;
    n->frec_salida = frec; n->n = 0; n->pos_rs = 0; n->acc = 0; n->acc_n = 0;
    /* saneado */
    if (n->ppu.linea < 0 || n->ppu.linea > 311) n->ppu.linea = 0;
    if (n->ppu.punto < 0 || n->ppu.punto > 340) n->ppu.punto = 0;
    if (n->ppu.nspr < 0 || n->ppu.nspr > 8) n->ppu.nspr = 0;
    for (int i = 0; i < 2; i++) { n->apu.p[i].duty &= 3; n->apu.p[i].paso &= 7; n->apu.p[i].periodo &= 0x7FF; n->apu.p[i].sw_sh &= 7; }
    n->apu.t_paso &= 31; n->apu.d_nivel &= 0x7F;
    if (n->apu.d_periodo < 1) n->apu.d_periodo = DMC[0];
    if (n->espejo < 0 || n->espejo > 4) n->espejo = 1;
    bancos(n);
    return 0;
}
