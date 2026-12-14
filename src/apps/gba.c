/* SOMA_710_GBA: la Game Boy Advance (ver gba.h): la memoria, la E/S, la DMA, los temporizadores, el sonido, las partidas del
 * cartucho y el tiempo. La imagen esta en gba_ppu.c y la BIOS propia en gba_bios.c. */
#include "gba.h"
#include "gba_int.h"
#include <stddef.h>

#define EST_MAGIA 0x30314147u           /* "GA10" */

static void cp(void *d, const void *s, uint32_t n) { uint8_t *a = (uint8_t *)d; const uint8_t *b = (const uint8_t *)s; while (n--) *a++ = *b++; }
static void cero(void *d, uint32_t n) { uint8_t *a = (uint8_t *)d; while (n--) *a++ = 0; }
static uint16_t rd16(const uint8_t *p) { return (uint16_t)(p[0] | p[1] << 8); }
static void wr16(uint8_t *p, uint16_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); }

/* ---------------------------------------------------------------- las interrupciones */
void gba_irq_mira(struct gba *g)
{
    uint16_t pend = (uint16_t)(rd16(&g->io[0x200]) & rd16(&g->io[0x202]) & 0x3FFF);
    g->cpu.irq = (g->io[0x208] & 1) && pend;
    if (pend) g->cpu.parado = 0;                                         /* HALT acaba con cualquier interrupcion pedida */
}
void gba_irq(struct gba *g, int bit) { wr16(&g->io[0x202], (uint16_t)(rd16(&g->io[0x202]) | (1u << bit))); gba_irq_mira(g); }

/* ---------------------------------------------------------------- lo que cuesta cada acceso */
static int espera_rom(const struct gba *g, int ancho32)
{
    uint16_t w = rd16(&g->io[0x204]);
    static const uint8_t N[4] = { 4, 3, 2, 8 };
    int s = (w & 0x10) ? 1 : 2, n = N[(w >> 2) & 3];
    if (w & 0x4000) return ancho32 ? 2 : 1;                              /* con la precarga, casi gratis */
    (void)n;
    return ancho32 ? 2 + 2 * s : 1 + s;
}
static void cuesta(struct gba *g, uint32_t a, int ancho32)
{
    int c;
    switch (a >> 24) {
    case 2: c = ancho32 ? 6 : 3; break;
    case 5: case 6: c = ancho32 ? 2 : 1; break;
    case 8: case 9: case 10: case 11: case 12: case 13: c = espera_rom(g, ancho32); break;
    case 14: case 15: c = 5; break;
    default: c = 1; break;
    }
    g->cpu.ciclos += c;
}

/* ---------------------------------------------------------------- las partidas del cartucho */
const char *gba_guarda_nombre(int t) { static const char *const N[] = { "sin partidas", "SRAM", "Flash de 64 KB", "Flash de 128 KB", "EEPROM" }; return t >= 0 && t <= 4 ? N[t] : "?"; }
uint32_t gba_guarda_tam(const struct gba *g)
{
    switch (g->tipo_guarda) { case GG_SRAM: return 32768; case GG_FLASH64: return 65536; case GG_FLASH128: return 131072; case GG_EEPROM: return g->ee_bits_dir == 6 ? 512 : 8192; default: return 0; }
}
static uint8_t guarda_lee(struct gba *g, uint32_t a)
{
    a &= 0xFFFF;
    if (g->tipo_guarda == GG_SRAM) return g->guarda[a & 0x7FFF];
    if (g->tipo_guarda == GG_FLASH64 || g->tipo_guarda == GG_FLASH128) {
        if (g->fl_id && a < 2) return g->tipo_guarda == GG_FLASH128 ? (a ? 0x13 : 0x62) : (a ? 0x1B : 0x32);   /* Sanyo / Panasonic */
        return g->guarda[(uint32_t)g->fl_banco * 0x10000u + a];
    }
    return 0xFF;
}
static void guarda_esc(struct gba *g, uint32_t a, uint8_t v)
{
    a &= 0xFFFF;
    if (g->tipo_guarda == GG_SRAM) { g->guarda[a & 0x7FFF] = v; g->guarda_sucia = 1; return; }
    if (g->tipo_guarda != GG_FLASH64 && g->tipo_guarda != GG_FLASH128) return;
    /* la Flash: AA en 5555, 55 en 2AAA y la orden en 5555 */
    if (g->fl_orden == 0xA0) { g->guarda[(uint32_t)g->fl_banco * 0x10000u + a] = v; g->guarda_sucia = 1; g->fl_orden = 0; return; }
    if (g->fl_orden == 0xB0 && a == 0) { if (g->tipo_guarda == GG_FLASH128) g->fl_banco = v & 1; g->fl_orden = 0; return; }
    if (g->fl_borrar && g->fl_paso == 2 && v == 0x30) {                  /* borrar un sector de 4 KB */
        uint32_t base = (uint32_t)g->fl_banco * 0x10000u + (a & 0xF000);
        for (uint32_t i = 0; i < 0x1000; i++) g->guarda[base + i] = 0xFF;
        g->guarda_sucia = 1; g->fl_borrar = 0; g->fl_paso = 0; return;
    }
    if (g->fl_paso == 0 && a == 0x5555 && v == 0xAA) { g->fl_paso = 1; return; }
    if (g->fl_paso == 1 && a == 0x2AAA && v == 0x55) { g->fl_paso = 2; return; }
    if (g->fl_paso == 2 && a == 0x5555) {
        g->fl_paso = 0;
        switch (v) {
        case 0x90: g->fl_id = 1; break;
        case 0xF0: g->fl_id = 0; break;
        case 0x80: g->fl_borrar = 1; break;
        case 0x10: if (g->fl_borrar) { for (uint32_t i = 0; i < sizeof g->guarda; i++) g->guarda[i] = 0xFF; g->guarda_sucia = 1; g->fl_borrar = 0; } break;
        case 0xA0: case 0xB0: g->fl_orden = v; break;
        default: break;
        }
        return;
    }
    g->fl_paso = 0;
}
/* la EEPROM: se le habla bit a bit (con la DMA 3) en 0D000000 */
static uint16_t eeprom_lee(struct gba *g)
{
    if (g->ee_modo != 2) return 1;                                       /* lista */
    uint16_t b;
    if (g->ee_n < 4) b = 0;
    else b = (uint16_t)((g->ee_buf >> (63 - (g->ee_n - 4))) & 1);
    if (++g->ee_n >= 68) { g->ee_modo = 0; g->ee_n = 0; }
    return b;
}
static void eeprom_esc(struct gba *g, uint16_t v)
{
    int bit = v & 1, ab = g->ee_bits_dir ? g->ee_bits_dir : 14;
    uint32_t tam = gba_guarda_tam(g); if (!tam) tam = 8192;
    if (g->ee_modo == 2) { g->ee_modo = 0; g->ee_n = 0; }
    if (g->ee_modo == 0) { g->ee_buf = 0; g->ee_n = 0; g->ee_modo = 1; }
    g->ee_buf = (g->ee_buf << 1) | (uint64_t)bit; g->ee_n++;
    int n = g->ee_n;
    if (n == 2) { g->ee_op = (uint8_t)(g->ee_buf & 3); g->ee_buf = 0; return; }              /* 11 leer, 10 escribir */
    if (n == 2 + ab) { g->ee_dir = (uint32_t)(g->ee_buf & ((1u << ab) - 1)) * 8u; g->ee_buf = 0; return; }
    if (g->ee_op == 3 && n == 2 + ab + 1) {                              /* leer: el 0 final y a sacar 4 + 64 bits */
        uint64_t d = 0; for (int i = 0; i < 8; i++) d = (d << 8) | g->guarda[(g->ee_dir + (uint32_t)i) % tam];
        g->ee_buf = d; g->ee_modo = 2; g->ee_n = 0; return;
    }
    if (g->ee_op == 2 && n == 2 + ab + 64) { g->ee_dato = g->ee_buf; return; }
    if (g->ee_op == 2 && n == 2 + ab + 65) {                             /* escribir: los 64 bits y el 0 final */
        uint64_t d = g->ee_dato;
        for (int i = 7; i >= 0; i--) { g->guarda[(g->ee_dir + (uint32_t)i) % tam] = (uint8_t)d; d >>= 8; }
        g->guarda_sucia = 1; g->ee_modo = 0; g->ee_n = 0; return;
    }
    if (n > 2 + 14 + 65) { g->ee_modo = 0; g->ee_n = 0; }
}
static int es_eeprom(const struct gba *g, uint32_t a)
{
    if (g->tipo_guarda != GG_EEPROM || (a >> 24) != 0x0D) return 0;
    return g->rom_tam <= 16u * 1024 * 1024 || (a & 0x00FFFF00) == 0x00FFFF00;
}

/* ---------------------------------------------------------------- la E/S */
static const uint8_t NR[0x40] = {                                        /* de 0x60 a 0x9F: el registro de la Game Boy */
    0x10, 0, 0x11, 0x12, 0x13, 0x14, 0, 0, 0x16, 0x17, 0, 0, 0x18, 0x19, 0, 0,
    0x1A, 0, 0x1B, 0x1C, 0x1D, 0x1E, 0, 0, 0x20, 0x21, 0, 0, 0x22, 0x23, 0, 0,
    0x24, 0x25, 0, 0, 0x26, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0x30, 0x31, 0x32, 0x33, 0x34, 0x35, 0x36, 0x37, 0x38, 0x39, 0x3A, 0x3B, 0x3C, 0x3D, 0x3E, 0x3F };
static uint8_t io_lee8(struct gba *g, uint32_t o)
{
    if (o >= 0x60 && o < 0xA0) { uint8_t r = NR[o - 0x60]; return r ? dmg_son_lee(&g->son, r) : 0; }
    switch (o) {
    case 0x04: { uint16_t yc = rd16(&g->io[4]) >> 8; uint8_t v = g->io[4] & 0x38;
                 if (g->linea >= 160 && g->linea < 227) v |= 1;
                 if (g->ciclo >= 1006) v |= 2;
                 if (g->linea == yc) v |= 4;
                 return v; }
    case 0x06: return (uint8_t)g->linea;
    case 0x07: return 0;
    case 0x100: case 0x104: case 0x108: case 0x10C: return (uint8_t)g->tem[(o - 0x100) >> 2].cnt;
    case 0x101: case 0x105: case 0x109: case 0x10D: return (uint8_t)(g->tem[(o - 0x100) >> 2].cnt >> 8);
    case 0x130: return (uint8_t)~g->teclas;
    case 0x131: return (uint8_t)((~g->teclas >> 8) & 3);
    default:
        if (o >= 0x400) return 0;
        return g->io[o];
    }
}
static void dma_corre(struct gba *g, int ch);
static void dma_activa(struct gba *g, int ch)
{
    uint32_t b = 0xB0 + (uint32_t)ch * 12;
    struct gba_dma *d = &g->dma[ch];
    d->org = (uint32_t)(rd16(&g->io[b]) | (uint32_t)rd16(&g->io[b + 2]) << 16) & (ch ? 0x0FFFFFFFu : 0x07FFFFFFu);
    d->dst = (uint32_t)(rd16(&g->io[b + 4]) | (uint32_t)rd16(&g->io[b + 6]) << 16) & (ch == 3 ? 0x0FFFFFFFu : 0x07FFFFFFu);
    uint32_t n = rd16(&g->io[b + 8]); if (ch < 3) n &= 0x3FFF;
    d->n = n ? n : (ch == 3 ? 0x10000u : 0x4000u);
    d->activa = 1;
    if (((rd16(&g->io[b + 10]) >> 12) & 3) == 0) dma_corre(g, ch);      /* inmediata */
}
static void timer_escribe(struct gba *g, int i, uint16_t v)
{
    uint16_t viejo = rd16(&g->io[0x102 + i * 4]);
    if (!(viejo & 0x80) && (v & 0x80)) { g->tem[i].cnt = rd16(&g->io[0x100 + i * 4]); g->tem[i].resto = 0; }
}
static void fifo_mete(struct gba *g, int f, uint8_t v) { if (g->fifo_n[f] < 32) { g->fifo[f][(g->fifo_lee[f] + g->fifo_n[f]) & 31] = (int8_t)v; g->fifo_n[f]++; } }
static void io_esc8(struct gba *g, uint32_t o, uint8_t v)
{
    if (o >= 0x400) return;
    if (o >= 0x60 && o < 0xA0) { uint8_t r = NR[o - 0x60]; if (r) dmg_son_esc(&g->son, r, v); g->io[o] = v; return; }
    if (o >= 0xA0 && o < 0xA8) { fifo_mete(g, o >= 0xA4, v); return; }
    switch (o) {
    case 0x04: g->io[4] = (uint8_t)((g->io[4] & 7) | (v & 0x38)); return;
    case 0x06: case 0x07: case 0x130: case 0x131: return;
    case 0x202: g->io[0x202] &= (uint8_t)~v; gba_irq_mira(g); return;
    case 0x203: g->io[0x203] &= (uint8_t)~v; gba_irq_mira(g); return;
    case 0x200: case 0x201: case 0x208: g->io[o] = v; gba_irq_mira(g); return;
    case 0x301: g->cpu.parado = 1; gba_irq_mira(g); if (rd16(&g->io[0x200]) & rd16(&g->io[0x202])) g->cpu.parado = 0; return;
    case 0x28: case 0x29: case 0x2A: case 0x2B: case 0x2C: case 0x2D: case 0x2E: case 0x2F:
    case 0x38: case 0x39: case 0x3A: case 0x3B: case 0x3C: case 0x3D: case 0x3E: case 0x3F: {
        g->io[o] = v;                                                    /* escribir el punto de referencia lo recarga */
        int bg = o >= 0x38, eje = (o & 4) ? 1 : 0;
        uint32_t b = bg ? 0x38 : 0x28;
        uint32_t r = (uint32_t)(g->io[b + eje * 4] | g->io[b + eje * 4 + 1] << 8 | g->io[b + eje * 4 + 2] << 16 | (uint32_t)(g->io[b + eje * 4 + 3] & 0x0F) << 24);
        g->ref[bg][eje] = (int32_t)(r << 4) >> 4;
        return;
    }
    default: break;
    }
    /* los registros de 16 bits con efecto al escribir el byte alto */
    if (o >= 0xB0 && o < 0xE0 && ((o - 0xB0) % 12) == 11) {               /* DMAxCNT_H, byte alto */
        int ch = (int)((o - 0xB0) / 12); uint8_t antes = g->io[o]; g->io[o] = v;
        if (!(antes & 0x80) && (v & 0x80)) dma_activa(g, ch);
        if (!(v & 0x80)) g->dma[ch].activa = 0;
        return;
    }
    if (o >= 0x102 && o < 0x110 && ((o - 0x100) & 3) == 2) { int i = (int)((o - 0x100) >> 2); timer_escribe(g, i, (uint16_t)(v | g->io[o + 1] << 8)); g->io[o] = v; return; }
    if (o == 0x83) {                                                     /* SOUNDCNT_H alto: vaciar las colas */
        if (v & 0x08) { g->fifo_n[0] = 0; g->fifo_lee[0] = 0; }
        if (v & 0x80) { g->fifo_n[1] = 0; g->fifo_lee[1] = 0; }
        g->io[o] = v & 0x77; return;
    }
    g->io[o] = v;
}
static void io_esc16(struct gba *g, uint32_t o, uint16_t v)
{
    if (o >= 0x102 && o < 0x110 && ((o - 0x100) & 3) == 2) { int i = (int)((o - 0x100) >> 2); timer_escribe(g, i, v); wr16(&g->io[o], v); return; }
    if (o == 0x202) { wr16(&g->io[0x202], (uint16_t)(rd16(&g->io[0x202]) & ~v)); gba_irq_mira(g); return; }
    if (o >= 0xA0 && o < 0xA8) { fifo_mete(g, o >= 0xA4, (uint8_t)v); fifo_mete(g, o >= 0xA4, (uint8_t)(v >> 8)); return; }
    io_esc8(g, o, (uint8_t)v); io_esc8(g, o + 1, (uint8_t)(v >> 8));
}

/* ---------------------------------------------------------------- el bus */
static const uint8_t *bios(const struct gba *g) { return g->bios_usuario ? g->bios_usuario : gba_bios_propia(); }
static uint32_t vram_dir(uint32_t a) { a &= 0x1FFFF; if (a >= 0x18000) a -= 0x8000; return a; }
static uint8_t lee8_sin(struct gba *g, uint32_t a)
{
    switch (a >> 24) {
    case 0: if (a < GBA_BIOS_TAM) { if (g->cpu.r[15] < 0x4000 + 8) return bios(g)[a]; return (uint8_t)(g->bios_ultimo >> ((a & 3) * 8)); } return 0;
    case 2: return g->ewram[a & 0x3FFFF];
    case 3: return g->iwram[a & 0x7FFF];
    case 4: return io_lee8(g, a & 0xFFFFFF);
    case 5: return g->pal[a & 0x3FF];
    case 6: return g->vram[vram_dir(a)];
    case 7: return g->oam[a & 0x3FF];
    case 8: case 9: case 10: case 11: case 12: case 13: {
        uint32_t d = a & 0x01FFFFFF;
        if (es_eeprom(g, a)) return (uint8_t)eeprom_lee(g);
        return d < g->rom_tam ? g->rom[d] : (uint8_t)((d >> 1) >> ((d & 1) * 8));
    }
    case 14: case 15: return guarda_lee(g, a);
    default: return 0;
    }
}
uint8_t gba_lee8(struct gba *g, uint32_t a) { cuesta(g, a, 0); return lee8_sin(g, a); }
uint16_t gba_lee16(struct gba *g, uint32_t a)
{
    uint32_t a0 = a;
    cuesta(g, a, 0); a &= ~1u;
    switch (a >> 24) {
    case 0:
        if (a < GBA_BIOS_TAM) { if (g->cpu.r[15] < 0x4000 + 8) { uint16_t v = rd16(&bios(g)[a]); g->bios_ultimo = v | (uint32_t)v << 16; return v; } return (uint16_t)(g->bios_ultimo >> ((a & 2) * 8)); }
        return 0;
    case 2: return rd16(&g->ewram[a & 0x3FFFF]);
    case 3: return rd16(&g->iwram[a & 0x7FFF]);
    case 4: return (uint16_t)(io_lee8(g, a & 0xFFFFFF) | io_lee8(g, (a & 0xFFFFFF) + 1) << 8);
    case 5: return rd16(&g->pal[a & 0x3FF]);
    case 6: return rd16(&g->vram[vram_dir(a)]);
    case 7: return rd16(&g->oam[a & 0x3FF]);
    case 8: case 9: case 10: case 11: case 12: case 13: {
        if (es_eeprom(g, a)) return eeprom_lee(g);
        uint32_t d = a & 0x01FFFFFF;
        return d + 1 < g->rom_tam ? rd16(&g->rom[d]) : (uint16_t)(d >> 1);
    }
    case 14: case 15: { uint8_t v = guarda_lee(g, a0); return (uint16_t)(v * 0x101); }   /* el bus de 8 bits: el mismo byte */
    default: return 0;
    }
}
uint32_t gba_lee32(struct gba *g, uint32_t a)
{
    if ((a >> 24) == 14 || (a >> 24) == 15) { cuesta(g, a, 0); return guarda_lee(g, a) * 0x01010101u; }
    a &= ~3u;
    switch (a >> 24) {
    case 0:
        cuesta(g, a, 1);
        if (a < GBA_BIOS_TAM) {
            if (g->cpu.r[15] < 0x4000 + 8) {
                const uint8_t *b = bios(g) + a; uint32_t v = (uint32_t)(b[0] | b[1] << 8 | b[2] << 16 | (uint32_t)b[3] << 24);
                if (a + 8 < GBA_BIOS_TAM) { const uint8_t *p = bios(g) + a + 8; g->bios_ultimo = (uint32_t)(p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24); }   /* la precarga */
                return v;
            }
            return g->bios_ultimo;
        }
        return 0;
    case 2: cuesta(g, a, 1); { const uint8_t *p = &g->ewram[a & 0x3FFFF]; return (uint32_t)(p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24); }
    case 3: cuesta(g, a, 1); { const uint8_t *p = &g->iwram[a & 0x7FFF]; return (uint32_t)(p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24); }
    case 8: case 9: case 10: case 11: case 12: case 13: {
        cuesta(g, a, 1);
        uint32_t d = a & 0x01FFFFFF;
        if (d + 3 < g->rom_tam) { const uint8_t *p = &g->rom[d]; return (uint32_t)(p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24); }
        return (uint32_t)((d >> 1) & 0xFFFF) | (uint32_t)(((d >> 1) + 1) & 0xFFFF) << 16;
    }
    default: {
        uint16_t l = gba_lee16(g, a), h = gba_lee16(g, a + 2);
        return (uint32_t)l | (uint32_t)h << 16;
    }
    }
}
void gba_esc8(struct gba *g, uint32_t a, uint8_t v)
{
    cuesta(g, a, 0);
    switch (a >> 24) {
    case 2: g->ewram[a & 0x3FFFF] = v; return;
    case 3: g->iwram[a & 0x7FFF] = v; return;
    case 4: io_esc8(g, a & 0xFFFFFF, v); return;
    case 5: wr16(&g->pal[a & 0x3FE], (uint16_t)(v * 0x101)); return;      /* un byte en la paleta: los dos */
    case 6: { uint32_t d = vram_dir(a); uint32_t lim = (g->io[0] & 7) >= 3 ? 0x14000 : 0x10000; if (d < lim) wr16(&g->vram[d & ~1u], (uint16_t)(v * 0x101)); return; }
    case 14: case 15: guarda_esc(g, a, v); return;
    default: return;                                                     /* OAM y ROM: los bytes no se escriben */
    }
}
void gba_esc16(struct gba *g, uint32_t a, uint16_t v)
{
    if ((a >> 24) == 14 || (a >> 24) == 15) { cuesta(g, a, 0); guarda_esc(g, a, (uint8_t)(v >> ((a & 1) * 8))); return; }
    cuesta(g, a, 0); a &= ~1u;
    switch (a >> 24) {
    case 2: wr16(&g->ewram[a & 0x3FFFF], v); return;
    case 3: wr16(&g->iwram[a & 0x7FFF], v); return;
    case 4: io_esc16(g, a & 0xFFFFFF, v); return;
    case 5: wr16(&g->pal[a & 0x3FF], v); return;
    case 6: wr16(&g->vram[vram_dir(a)], v); return;
    case 7: wr16(&g->oam[a & 0x3FF], v); return;
    case 8: case 9: case 10: case 11: case 12: case 13: if (es_eeprom(g, a)) eeprom_esc(g, v); return;
    default: return;
    }
}
void gba_esc32(struct gba *g, uint32_t a, uint32_t v)
{
    if ((a >> 24) == 14 || (a >> 24) == 15) { cuesta(g, a, 0); guarda_esc(g, a, (uint8_t)(v >> ((a & 3) * 8))); return; }
    a &= ~3u;
    if ((a >> 24) == 4 && (a & 0xFFFFFF) >= 0xA0 && (a & 0xFFFFFF) < 0xA8) {   /* la cola de sonido: 4 muestras */
        cuesta(g, a, 1); int f = (a & 0xFFFFFF) >= 0xA4;
        for (int i = 0; i < 4; i++) fifo_mete(g, f, (uint8_t)(v >> (i * 8)));
        return;
    }
    if ((a >> 24) == 2) { cuesta(g, a, 1); uint8_t *p = &g->ewram[a & 0x3FFFF]; p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); p[2] = (uint8_t)(v >> 16); p[3] = (uint8_t)(v >> 24); return; }
    if ((a >> 24) == 3) { cuesta(g, a, 1); uint8_t *p = &g->iwram[a & 0x7FFF]; p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); p[2] = (uint8_t)(v >> 16); p[3] = (uint8_t)(v >> 24); return; }
    gba_esc16(g, a, (uint16_t)v); gba_esc16(g, a + 2, (uint16_t)(v >> 16));
}
static uint32_t l32_cb(void *c, uint32_t a) { return gba_lee32((struct gba *)c, a); }
static uint16_t l16_cb(void *c, uint32_t a) { return gba_lee16((struct gba *)c, a); }
static uint8_t l8_cb(void *c, uint32_t a) { return gba_lee8((struct gba *)c, a); }
static void e32_cb(void *c, uint32_t a, uint32_t v) { gba_esc32((struct gba *)c, a, v); }
static void e16_cb(void *c, uint32_t a, uint16_t v) { gba_esc16((struct gba *)c, a, v); }
static void e8_cb(void *c, uint32_t a, uint8_t v) { gba_esc8((struct gba *)c, a, v); }

/* ---------------------------------------------------------------- la DMA */
static void dma_corre(struct gba *g, int ch)
{
    struct gba_dma *d = &g->dma[ch];
    uint32_t b = 0xB0 + (uint32_t)ch * 12;
    uint16_t ctrl = rd16(&g->io[b + 10]);
    int ancho = (ctrl & 0x400) ? 4 : 2, cd = (ctrl >> 5) & 3, co = (ctrl >> 7) & 3, cuando = (ctrl >> 12) & 3;
    uint32_t n = d->n;
    int sonido = cuando == 3 && (ch == 1 || ch == 2);
    if (sonido) { n = 4; ancho = 4; cd = 2; }
    if (ch == 3 && (d->dst >> 24) == 0x0D && g->tipo_guarda == GG_EEPROM && !g->ee_bits_dir) g->ee_bits_dir = (n == 9 || n == 73) ? 6 : 14;
    if (ch == 3 && (d->org >> 24) == 0x0D && g->tipo_guarda == GG_EEPROM && !g->ee_bits_dir) g->ee_bits_dir = 14;
    int32_t pd = cd == 1 ? -ancho : cd == 2 ? 0 : ancho, po = co == 1 ? -ancho : co == 2 ? 0 : ancho;
    for (uint32_t i = 0; i < n; i++) {
        if (ancho == 4) gba_esc32(g, d->dst, gba_lee32(g, d->org)); else gba_esc16(g, d->dst, gba_lee16(g, d->org));
        d->org += (uint32_t)po; d->dst += (uint32_t)pd;
    }
    if (ctrl & 0x4000) gba_irq(g, 8 + ch);
    if ((ctrl & 0x200) && cuando) {                                      /* repetir */
        uint32_t nn = rd16(&g->io[b + 8]); if (ch < 3) nn &= 0x3FFF;
        d->n = nn ? nn : (ch == 3 ? 0x10000u : 0x4000u);
        if (cd == 3) d->dst = (uint32_t)rd16(&g->io[b + 4]) | (uint32_t)rd16(&g->io[b + 6]) << 16;
    } else { d->activa = 0; g->io[b + 11] &= 0x7F; }
}
void gba_dma_momento(struct gba *g, int cuando)
{
    for (int ch = 0; ch < 4; ch++) {
        if (!g->dma[ch].activa) continue;
        uint16_t ctrl = rd16(&g->io[0xB0 + ch * 12 + 10]);
        if (((ctrl >> 12) & 3) == cuando && !(cuando == 3 && (ch == 1 || ch == 2))) dma_corre(g, ch);
    }
}

/* ---------------------------------------------------------------- los temporizadores y el sonido de muestras */
static void fifo_saca(struct gba *g, int f)
{
    if (g->fifo_n[f]) { g->ds[f] = g->fifo[f][g->fifo_lee[f]]; g->fifo_lee[f] = (uint8_t)((g->fifo_lee[f] + 1) & 31); g->fifo_n[f]--; }
    if (g->fifo_n[f] <= 16) {                                            /* pide mas a la DMA que la llena */
        uint32_t dir = f ? 0x040000A4u : 0x040000A0u;
        for (int ch = 1; ch <= 2; ch++) {
            uint16_t ctrl = rd16(&g->io[0xB0 + ch * 12 + 10]);
            if (g->dma[ch].activa && ((ctrl >> 12) & 3) == 3 && (g->dma[ch].dst & 0x0FFFFFFC) == dir) dma_corre(g, ch);
        }
    }
}
static void desborda(struct gba *g, int i)
{
    uint16_t ctrl = rd16(&g->io[0x102 + i * 4]);
    g->tem[i].cnt = rd16(&g->io[0x100 + i * 4]);
    if (ctrl & 0x40) gba_irq(g, 3 + i);
    if (i < 2) {
        uint16_t sc = rd16(&g->io[0x82]);
        if (((sc >> 10) & 1) == i) fifo_saca(g, 0);
        if (((sc >> 14) & 1) == i) fifo_saca(g, 1);
    }
    if (i < 3) {
        uint16_t sig = rd16(&g->io[0x102 + (i + 1) * 4]);
        if ((sig & 0x80) && (sig & 4) && !++g->tem[i + 1].cnt) desborda(g, i + 1);
    }
}
static void temporizadores(struct gba *g, int c)
{
    static const uint8_t D[4] = { 0, 6, 8, 10 };
    for (int i = 0; i < 4; i++) {
        uint16_t ctrl = rd16(&g->io[0x102 + i * 4]);
        if (!(ctrl & 0x80) || (i && (ctrl & 4))) continue;
        struct gba_tem *t = &g->tem[i];
        t->resto += c;
        int d = D[ctrl & 3];
        int32_t pasos = t->resto >> d; t->resto &= (1 << d) - 1;
        while (pasos > 0) {
            int32_t hasta = 0x10000 - t->cnt;
            if (pasos < hasta) { t->cnt = (uint16_t)(t->cnt + pasos); break; }
            pasos -= hasta; desborda(g, i);
        }
    }
}
static void sonido(struct gba *g, int c)
{
    g->son_resto += c;
    dmg_son_avanza(&g->son, g->son_resto >> 2); g->son_resto &= 3;
    g->son_sec += c;
    while (g->son_sec >= 32768) { g->son_sec -= 32768; dmg_son_secuencia(&g->son); }
    if (g->frec_salida <= 0) return;
    g->frac += (uint32_t)g->frec_salida * (uint32_t)c;
    while (g->frac >= 16777216u) {
        g->frac -= 16777216u;
        int pl, pr; dmg_son_mezcla(&g->son, &pl, &pr);
        uint16_t sc = rd16(&g->io[0x82]);
        int pv = sc & 3; if (pv == 3) pv = 2;
        pl = (pl * 2) >> (2 - pv); pr = (pr * 2) >> (2 - pv);
        int l = pl, r = pr;
        for (int f = 0; f < 2; f++) {
            int s = g->ds[f] * ((sc >> (2 + f)) & 1 ? 4 : 2);
            if (sc >> (9 + f * 4) & 1) l += s;
            if (sc >> (8 + f * 4) & 1) r += s;
        }
        l *= 24; r *= 24;
        g->hp_l = l - g->pa_l + (g->hp_l * 1020 >> 10); g->pa_l = l;
        g->hp_r = r - g->pa_r + (g->hp_r * 1020 >> 10); g->pa_r = r;
        if (g->n + 2 > 4096) continue;
        int32_t ol = g->hp_l > 32767 ? 32767 : g->hp_l < -32768 ? -32768 : g->hp_l;
        int32_t or_ = g->hp_r > 32767 ? 32767 : g->hp_r < -32768 ? -32768 : g->hp_r;
        g->buf[g->n++] = (int16_t)ol; g->buf[g->n++] = (int16_t)or_;
    }
}

/* ---------------------------------------------------------------- el tiempo */
static void linea_nueva(struct gba *g)
{
    g->linea = (g->linea + 1) % 228;
    uint16_t st = rd16(&g->io[4]);
    if (g->linea == 160) {                                               /* el retrazado */
        if (st & 8) gba_irq(g, 0);
        gba_dma_momento(g, 1);
        for (int b = 0; b < 2; b++) for (int e = 0; e < 2; e++) {
            uint32_t base = (b ? 0x38u : 0x28u) + (uint32_t)e * 4u;
            uint32_t r = (uint32_t)(g->io[base] | g->io[base + 1] << 8 | g->io[base + 2] << 16 | (uint32_t)(g->io[base + 3] & 0x0F) << 24);
            g->ref[b][e] = (int32_t)(r << 4) >> 4;
        }
        g->cuadro_listo = 1;
    }
    if (g->linea == (st >> 8) && (st & 0x20)) gba_irq(g, 2);
}
static void avanza(struct gba *g, int c)
{
    temporizadores(g, c);
    sonido(g, c);
    int32_t antes = g->ciclo;
    g->ciclo += c;
    if (antes < 1006 && g->ciclo >= 1006) {                              /* el horizontal */
        if (g->linea < 160) { if (g->destino) gba_linea(g, g->linea, g->destino + g->linea * GBA_ANCHO); gba_dma_momento(g, 2); gba_ppu_fin_linea(g); }
        if (rd16(&g->io[4]) & 0x10) gba_irq(g, 1);
    }
    while (g->ciclo >= 1232) {
        g->ciclo -= 1232;
        linea_nueva(g);
        if (g->ciclo >= 1006) {                                          /* un salto largo: tambien el horizontal de esta */
            if (g->linea < 160 && g->destino) gba_linea(g, g->linea, g->destino + g->linea * GBA_ANCHO);
            if (g->linea < 160) gba_ppu_fin_linea(g);
        }
    }
}
int gba_paso(struct gba *g)
{
    int c;
    if (g->cpu.parado && !g->cpu.irq) {
        c = g->ciclo < 1006 ? 1006 - g->ciclo : 1232 - g->ciclo;         /* parado: hasta lo siguiente que pase */
        if (c > 256) c = 256;
        if (c < 1) c = 1;
        /* lo que despierta a la CPU (IE & IF) aunque IME este a 0 */
        if (rd16(&g->io[0x200]) & rd16(&g->io[0x202])) g->cpu.parado = 0;
    } else {
        if (g->deco_traza) g->deco_traza(g->deco_ctx, g->cpu.r[15], g->cpu.cpsr);   /* SOMA_781 */
        c = arm7_paso(&g->cpu);
        if (c < 1) c = 1;
    }
    avanza(g, c);
    return c;
}
void gba_cuadro(struct gba *g)
{
    g->cuadro_listo = 0;
    int32_t hechos = 0;
    while (!g->cuadro_listo && hechos < 300000) hechos += gba_paso(g);
    g->cuadros++;
}
void gba_pon_salida(struct gba *g, int frec) { g->frec_salida = frec; g->frac = 0; g->n = 0; }
int gba_saca(struct gba *g, int16_t *o, int max)
{
    int n = g->n / 2; if (n > max) n = max;
    for (int i = 0; i < n * 2; i++) o[i] = g->buf[i];
    int resto = g->n - n * 2;
    for (int i = 0; i < resto; i++) g->buf[i] = g->buf[n * 2 + i];
    g->n = resto;
    return n;
}

/* ---------------------------------------------------------------- el cartucho */
int gba_cabecera(const uint8_t *r, uint32_t tam)
{
    if (tam < 0xC0 || r[0xB2] != 0x96) return 0;
    uint8_t s = 0; for (int i = 0xA0; i <= 0xBC; i++) s = (uint8_t)(s - r[i]);
    return (uint8_t)(s - 0x19) == r[0xBD];
}
static int busca(const uint8_t *r, uint32_t tam, const char *txt)
{
    uint32_t n = 0; while (txt[n]) n++;
    for (uint32_t i = 0; i + n <= tam; i += 4) {                          /* la cadena empieza alineada a 4 */
        uint32_t k = 0; while (k < n && r[i + k] == (uint8_t)txt[k]) k++;
        if (k == n) return 1;
    }
    return 0;
}
static void hle_arranque(struct gba *g)
{
    /* como deja la BIOS los registros al saltar al cartucho */
    arm7_reinicia(&g->cpu);
    arm7_modo(&g->cpu, M_IRQ); g->cpu.r[13] = 0x03007FA0;
    arm7_modo(&g->cpu, M_SVC); g->cpu.r[13] = 0x03007FE0;
    arm7_modo(&g->cpu, M_SYS); g->cpu.r[13] = 0x03007F00;
    g->cpu.cpsr = M_SYS; g->cpu.r[15] = 0x08000000;
    g->bios_ultimo = 0xE129F000u;                                        /* lo que deja la de verdad en el bus al saltar */
}
void gba_reinicia(struct gba *g)
{
    uint16_t teclas = g->teclas;
    uint32_t desde = (uint32_t)offsetof(struct gba, guarda), tras = (uint32_t)offsetof(struct gba, teclas);
    cero(g, desde);
    cero((uint8_t *)g + tras, (uint32_t)offsetof(struct gba, rom) - tras);
    g->teclas = teclas;
    g->cpu.ctx = g; g->cpu.lee32 = l32_cb; g->cpu.lee16 = l16_cb; g->cpu.lee8 = l8_cb; g->cpu.esc32 = e32_cb; g->cpu.esc16 = e16_cb; g->cpu.esc8 = e8_cb;
    g->cpu.swi = gba_swi;
    hle_arranque(g);
    dmg_son_reinicia(&g->son, 1);
    wr16(&g->io[0x88], 0x200);                                           /* SOUNDBIAS */
    wr16(&g->io[0x20], 0x100); wr16(&g->io[0x26], 0x100); wr16(&g->io[0x30], 0x100); wr16(&g->io[0x36], 0x100);   /* las matrices: identidad */
    g->linea = 0; g->ciclo = 0;
    gba_pon_salida(g, g->frec_salida);
}
int gba_carga(struct gba *g, const uint8_t *rom, uint32_t tam, const uint8_t *bios_u, uint32_t bios_tam, const char *ruta)
{
    if (tam < 0xC0 || tam > GBA_ROM_MAX || rom[0xB2] != 0x96) return -1;
    int fs = g->frec_salida;
    g->rom = rom; g->rom_tam = tam;
    g->deco_traza = 0; g->deco_ctx = 0;                                  /* SOMA_781 */
    g->bios_usuario = bios_u && bios_tam >= GBA_BIOS_TAM ? bios_u : 0;
    g->tipo_guarda = busca(rom, tam, "EEPROM_V") ? GG_EEPROM : busca(rom, tam, "FLASH1M_V") ? GG_FLASH128 :
                     (busca(rom, tam, "FLASH_V") || busca(rom, tam, "FLASH512_V")) ? GG_FLASH64 : busca(rom, tam, "SRAM_V") || busca(rom, tam, "SRAM_F_V") ? GG_SRAM : GG_NADA;
    for (uint32_t i = 0; i < sizeof g->guarda; i++) g->guarda[i] = 0xFF;
    g->ee_bits_dir = 0;
    g->frec_salida = fs;
    const char *n = ruta ? ruta : ""; for (const char *s = n; *s; s++) if (*s == '/') n = s + 1;
    int k = 0; while (n[k] && n[k] != '.' && k < 38) { g->titulo[k] = n[k]; k++; }
    g->titulo[k] = 0;
    for (int i = 0; i < 4; i++) g->codigo[i] = (char)rom[0xAC + i];
    g->codigo[4] = 0;
    g->guarda_sucia = 0;
    gba_reinicia(g);
    return 0;
}

/* ---------------------------------------------------------------- partidas guardadas */
#define EST_HASTA ((uint32_t)offsetof(struct gba, rom))
uint32_t gba_estado_tam(void) { return 8 + EST_HASTA; }
uint32_t gba_estado_guarda(const struct gba *g, uint8_t *b, uint32_t cap)
{
    uint32_t t = gba_estado_tam();
    if (cap < t) return 0;
    uint32_t m = EST_MAGIA; cp(b, &m, 4); cp(b + 4, &t, 4);
    cp(b + 8, g, EST_HASTA);
    return t;
}
int gba_estado_carga(struct gba *g, const uint8_t *b, uint32_t n)
{
    uint32_t m, t;
    if (n < 8) return -1;
    cp(&m, b, 4); cp(&t, b + 4, 4);
    if (m != EST_MAGIA || t != gba_estado_tam() || n < t) return -1;
    uint16_t teclas = g->teclas;
    cp(g, b + 8, EST_HASTA);
    g->teclas = teclas;
    g->cpu.ctx = g; g->cpu.lee32 = l32_cb; g->cpu.lee16 = l16_cb; g->cpu.lee8 = l8_cb; g->cpu.esc32 = e32_cb; g->cpu.esc16 = e16_cb; g->cpu.esc8 = e8_cb;
    g->cpu.swi = gba_swi;
    if (g->linea < 0 || g->linea >= 228) g->linea = 0;
    if (g->ciclo < 0 || g->ciclo >= 1232) g->ciclo = 0;
    for (int f = 0; f < 2; f++) { g->fifo_lee[f] &= 31; if (g->fifo_n[f] > 32) g->fifo_n[f] = 0; }
    for (int i = 0; i < 4; i++) if (g->tem[i].resto < 0 || g->tem[i].resto > 1024) g->tem[i].resto = 0;
    if (g->fl_banco > 1) g->fl_banco = 0;
    if (g->ee_n > 100) { g->ee_n = 0; g->ee_modo = 0; }
    if (g->ee_bits_dir != 6 && g->ee_bits_dir != 14) g->ee_bits_dir = 0;
    if (g->son_resto < 0 || g->son_resto > 3) g->son_resto = 0;
    if (g->son_sec < 0 || g->son_sec > 32768) g->son_sec = 0;
    dmg_son_sanea(&g->son);
    gba_irq_mira(g);
    g->frac = 0; g->n = 0; g->guarda_sucia = 1;
    return 0;
}
