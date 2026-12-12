/* SOMA_707_GAMEBOY: la Game Boy y la Game Boy Color (ver gb.h) */
#include "gb.h"
#include <stddef.h>

#define RELOJ 4194304u
#define CICLOS_CUADRO 70224
#define EST_MAGIA 0x37304247u           /* "GB07" */
enum { FZ = 0x80, FN = 0x40, FH = 0x20, FC = 0x10 };
enum { I_VBLANK = 1, I_STAT = 2, I_TIMER = 4, I_SERIE = 8, I_MANDO = 16 };
#define LCDC g->io[0x40]
#define STAT g->io[0x41]
#define LY   g->io[0x44]

static void cp(void *d, const void *s, uint32_t n) { uint8_t *a = (uint8_t *)d; const uint8_t *b = (const uint8_t *)s; while (n--) *a++ = *b++; }
static void cero(void *d, uint32_t n) { uint8_t *a = (uint8_t *)d; while (n--) *a++ = 0; }

/* ---------------------------------------------------------------- el cartucho */
enum { MBC_NADA, MBC_1, MBC_2, MBC_3, MBC_5 };
const char *gb_mbc_nombre(int m) { static const char *const N[] = { "sin mapeador", "MBC1", "MBC2", "MBC3", "MBC5" }; return m >= 0 && m <= 4 ? N[m] : "?"; }
static int tipo_mbc(uint8_t t)
{
    if (t >= 1 && t <= 3) return MBC_1;
    if (t == 5 || t == 6) return MBC_2;
    if (t >= 0x0F && t <= 0x13) return MBC_3;
    if (t >= 0x19 && t <= 0x1E) return MBC_5;
    return MBC_NADA;
}
static int con_pilas(uint8_t t) { return t == 3 || t == 6 || t == 9 || t == 0x0D || t == 0x0F || t == 0x10 || t == 0x13 || t == 0x1B || t == 0x1E; }
static uint8_t rom_lee(const struct gb *g, uint32_t banco, uint16_t a)
{
    uint32_t d = (banco % g->rom_bancos) * 0x4000u + (a & 0x3FFFu);
    return d < g->rom_tam ? g->rom[d] : 0xFF;
}
static uint8_t ram_lee(struct gb *g, uint16_t a)
{
    if (!g->ram_on) return 0xFF;
    if (g->mbc == MBC_2) return (uint8_t)(0xF0 | g->sram[a & 0x1FF]);
    if (g->mbc == MBC_3 && g->rtc_sel >= 8) return g->rtc_lat[(g->rtc_sel - 8) % 5];
    if (!g->ram_tam) return 0xFF;
    uint32_t b = g->mbc == MBC_1 ? (g->modo1 ? g->banco2 : 0) : g->rtc_sel;
    return g->sram[(b * 0x2000u + (a & 0x1FFFu)) % g->ram_tam];
}
static void ram_esc(struct gb *g, uint16_t a, uint8_t v)
{
    if (!g->ram_on) return;
    if (g->mbc == MBC_2) { g->sram[a & 0x1FF] = v & 15; g->sram_sucia = 1; return; }
    if (g->mbc == MBC_3 && g->rtc_sel >= 8) { int r = (g->rtc_sel - 8) % 5; g->rtc[r] = v; g->rtc_lat[r] = v; if (r == 0) g->rtc_ciclos = 0; return; }
    if (!g->ram_tam) return;
    uint32_t b = g->mbc == MBC_1 ? (g->modo1 ? g->banco2 : 0) : g->rtc_sel;
    g->sram[(b * 0x2000u + (a & 0x1FFFu)) % g->ram_tam] = v; g->sram_sucia = 1;
}
static void mbc_esc(struct gb *g, uint16_t a, uint8_t v)
{
    switch (g->mbc) {
    case MBC_1:
        if (a < 0x2000) g->ram_on = (v & 15) == 0xA;
        else if (a < 0x4000) { g->banco = v & 0x1F; if (!g->banco) g->banco = 1; }
        else if (a < 0x6000) g->banco2 = v & 3;
        else g->modo1 = v & 1;
        break;
    case MBC_2:
        if (a < 0x4000) { if (a & 0x100) { g->banco = v & 15; if (!g->banco) g->banco = 1; } else g->ram_on = (v & 15) == 0xA; }
        break;
    case MBC_3:
        if (a < 0x2000) g->ram_on = (v & 15) == 0xA;
        else if (a < 0x4000) { g->banco = v & 0x7F; if (!g->banco) g->banco = 1; }
        else if (a < 0x6000) g->rtc_sel = v & 0x0F;
        else { if (!g->rtc_latch_ant && v == 1) cp(g->rtc_lat, g->rtc, 5); g->rtc_latch_ant = v; }
        break;
    case MBC_5:
        if (a < 0x2000) g->ram_on = (v & 15) == 0xA;
        else if (a < 0x3000) g->banco = (uint16_t)((g->banco & 0x100) | v);
        else if (a < 0x4000) g->banco = (uint16_t)((g->banco & 0xFF) | (v & 1) << 8);
        else if (a < 0x6000) g->rtc_sel = v & 0x0F;
        break;
    default: break;
    }
}
static void rtc_avanza(struct gb *g, uint32_t c)
{
    if (g->mbc != MBC_3 || (g->rtc[4] & 0x40)) return;
    g->rtc_ciclos += c;
    while (g->rtc_ciclos >= RELOJ) {
        g->rtc_ciclos -= RELOJ;
        if (++g->rtc[0] < 60) continue;
        g->rtc[0] = 0; if (++g->rtc[1] < 60) continue;
        g->rtc[1] = 0; if (++g->rtc[2] < 24) continue;
        g->rtc[2] = 0; uint16_t dia = (uint16_t)(g->rtc[3] | (g->rtc[4] & 1) << 8); dia++;
        if (dia > 511) { dia = 0; g->rtc[4] |= 0x80; }
        g->rtc[3] = (uint8_t)dia; g->rtc[4] = (uint8_t)((g->rtc[4] & 0xFE) | (dia >> 8));
    }
}

/* ---------------------------------------------------------------- el sonido (dmg_son.c, SOMA_710) */
static void apu_muestra(struct gb *g)
{
    int l, r;
    dmg_son_mezcla(&g->son, &l, &r);
    l *= 64; r *= 64;
    /* sin la continua, como el condensador de la salida */
    g->hp_l = l - g->pa_l + (g->hp_l * 1018 >> 10); g->pa_l = l;
    g->hp_r = r - g->pa_r + (g->hp_r * 1018 >> 10); g->pa_r = r;
    if (g->n + 2 > 4096) return;
    int32_t ol = g->hp_l > 32767 ? 32767 : g->hp_l < -32768 ? -32768 : g->hp_l;
    int32_t or_ = g->hp_r > 32767 ? 32767 : g->hp_r < -32768 ? -32768 : g->hp_r;
    g->buf[g->n++] = (int16_t)ol; g->buf[g->n++] = (int16_t)or_;
}
static void apu_avanza(struct gb *g, int t)
{
    dmg_son_avanza(&g->son, t);
    if (g->frec_salida > 0) {
        g->frac += (uint32_t)g->frec_salida * (uint32_t)t;
        while (g->frac >= RELOJ) { g->frac -= RELOJ; apu_muestra(g); }
    }
}

/* ---------------------------------------------------------------- la imagen */
static uint32_t rgb15(const uint8_t *p) { uint16_t c = (uint16_t)(p[0] | p[1] << 8); uint32_t r = c & 31, v = (c >> 5) & 31, a = (c >> 10) & 31; return (r << 3 | r >> 2) << 16 | (v << 3 | v >> 2) << 8 | (a << 3 | a >> 2); }
static void linea(struct gb *g)
{
    uint8_t y = LY;
    uint8_t ci[GB_ANCHO], at[GB_ANCHO];                                   /* el indice del fondo (0-3) y sus atributos */
    uint32_t *o = g->destino ? g->destino + y * GB_ANCHO : 0;
    int fondo = (LCDC & 1) || g->cgb;
    for (int x = 0; x < GB_ANCHO; x++) { ci[x] = 0; at[x] = 0; }
    if (fondo) {
        int win = (LCDC & 0x20) && g->io[0x4A] <= y && g->io[0x4B] <= 166, wx = g->io[0x4B] - 7;
        for (int x = 0; x < GB_ANCHO; x++) {
            int en_win = win && x >= wx;
            uint16_t mapa; uint8_t px, py;
            if (en_win) { mapa = (LCDC & 0x40) ? 0x1C00 : 0x1800; px = (uint8_t)(x - wx); py = g->ventana_linea; }
            else { mapa = (LCDC & 0x08) ? 0x1C00 : 0x1800; px = (uint8_t)(x + g->io[0x43]); py = (uint8_t)(y + g->io[0x42]); }
            uint16_t m = (uint16_t)(mapa + (py >> 3) * 32 + (px >> 3));
            uint8_t t = g->vram[m], a = g->cgb ? g->vram[0x2000 + m] : 0;
            uint16_t dir = (LCDC & 0x10) ? (uint16_t)(t * 16) : (uint16_t)(0x1000 + (int8_t)t * 16);
            int fy = py & 7; if (a & 0x40) fy = 7 - fy;
            if (a & 0x08) dir += 0x2000;
            uint8_t b0 = g->vram[dir + fy * 2], b1 = g->vram[dir + fy * 2 + 1];
            int bit = 7 - (px & 7); if (a & 0x20) bit = 7 - bit;
            ci[x] = (uint8_t)((b0 >> bit & 1) | (b1 >> bit & 1) << 1); at[x] = a;
        }
        if (win && wx < GB_ANCHO) g->ventana_linea++;
    }
    uint32_t col[GB_ANCHO];
    for (int x = 0; x < GB_ANCHO; x++) {
        if (g->cgb) col[x] = rgb15(&g->cram_bg[(at[x] & 7) * 8 + ci[x] * 2]);
        else col[x] = fondo ? g->paleta_dmg[(g->io[0x47] >> (ci[x] * 2)) & 3] : g->paleta_dmg[0];
    }
    if (LCDC & 2) {                                                     /* los sprites */
        int alto = (LCDC & 4) ? 16 : 8, lista[10], n = 0;
        for (int i = 0; i < 40 && n < 10; i++) { int sy = g->oam[i * 4] - 16; if (y >= sy && y < sy + alto) lista[n++] = i; }
        if (!g->cgb) for (int i = 1; i < n; i++) {                       /* la Game Boy: manda la X mas pequena */
            int v = lista[i], j = i - 1;
            while (j >= 0 && g->oam[lista[j] * 4 + 1] > g->oam[v * 4 + 1]) { lista[j + 1] = lista[j]; j--; }
            lista[j + 1] = v;
        }
        uint8_t hecho[GB_ANCHO]; for (int x = 0; x < GB_ANCHO; x++) hecho[x] = 0;
        for (int k = 0; k < n; k++) {
            const uint8_t *s = &g->oam[lista[k] * 4];
            int sx = s[1] - 8, fy = y - (s[0] - 16); uint8_t t = s[2], a = s[3];
            if (alto == 16) t &= 0xFE;
            if (a & 0x40) fy = alto - 1 - fy;
            uint16_t dir = (uint16_t)(t * 16 + fy * 2); if (g->cgb && (a & 8)) dir += 0x2000;
            uint8_t b0 = g->vram[dir], b1 = g->vram[dir + 1];
            for (int k2 = 0; k2 < 8; k2++) {
                int x = sx + k2; if (x < 0 || x >= GB_ANCHO || hecho[x]) continue;
                int bit = (a & 0x20) ? k2 : 7 - k2;
                int c = (b0 >> bit & 1) | (b1 >> bit & 1) << 1;
                if (!c) continue;
                hecho[x] = 1;
                if (ci[x]) {
                    if (g->cgb) { if ((LCDC & 1) && ((at[x] & 0x80) || (a & 0x80))) continue; }
                    else if (a & 0x80) continue;
                }
                col[x] = g->cgb ? rgb15(&g->cram_obj[(a & 7) * 8 + c * 2]) : g->paleta_dmg[(g->io[(a & 0x10) ? 0x49 : 0x48] >> (c * 2)) & 3];
            }
        }
    }
    if (o) for (int x = 0; x < GB_ANCHO; x++) o[x] = col[x];
}
static void hdma_bloque(struct gb *g)
{
    for (int i = 0; i < 16; i++) g->vram[g->vbanco * 0x2000 + ((g->hdma_dst + i) & 0x1FFF)] = gb_bus_lee(g, (uint16_t)(g->hdma_org + i));
    g->hdma_org = (uint16_t)(g->hdma_org + 16); g->hdma_dst = (uint16_t)((g->hdma_dst + 16) & 0x1FFF);
}
static void stat_mira(struct gb *g)
{
    int igual = LY == g->io[0x45];
    STAT = (uint8_t)((STAT & ~4) | (igual ? 4 : 0));
    int m = STAT & 3;
    uint8_t s = (uint8_t)(((STAT & 0x40) && igual) || ((STAT & 0x08) && m == 0) || ((STAT & 0x10) && m == 1) || ((STAT & 0x20) && m == 2));
    if (s && !g->stat_linea_ant) g->ifl |= I_STAT;
    g->stat_linea_ant = s;
}
static void modo(struct gb *g, int m) { STAT = (uint8_t)((STAT & ~3) | m); }
static void ppu_avanza(struct gb *g, int t)
{
    if (!(LCDC & 0x80)) return;
    while (t > 0) {
        int32_t p = g->ppu_ciclos, lim = LY >= 144 ? 456 : p < 80 ? 80 : p < 252 ? 252 : 456;
        int paso = lim - p < t ? lim - p : t;
        g->ppu_ciclos += paso; t -= paso;
        if (g->ppu_ciclos >= 456) {
            g->ppu_ciclos = 0;
            LY = (uint8_t)(LY + 1);
            if (LY == 154) { LY = 0; g->ventana_linea = 0; }
            if (LY == 144) { modo(g, 1); g->ifl |= I_VBLANK; g->cuadro_listo = 1; }
            else if (LY < 144) modo(g, 2);
        } else if (LY < 144) {
            if (g->ppu_ciclos == 80) modo(g, 3);
            else if (g->ppu_ciclos == 252) {
                modo(g, 0); linea(g);
                if (g->hdma_on) { hdma_bloque(g); if (!--g->hdma_n) g->hdma_on = 0; }
            }
        }
        stat_mira(g);
    }
}

/* ---------------------------------------------------------------- el bus */
static uint8_t io_lee(struct gb *g, uint8_t r)
{
    switch (r) {
    case 0x00: {
        uint8_t v = (uint8_t)(0xC0 | (g->io[0] & 0x30) | 0x0F), b = g->botones;
        if (!(g->io[0] & 0x10)) v &= (uint8_t)~(b & 15);
        if (!(g->io[0] & 0x20)) v &= (uint8_t)~(b >> 4);
        return v;
    }
    case 0x01: return g->io[1];
    case 0x02: return (uint8_t)(g->io[2] | (g->cgb ? 0x7C : 0x7E));
    case 0x04: return (uint8_t)(g->div >> 8);
    case 0x05: case 0x06: return g->io[r];
    case 0x07: return (uint8_t)(g->io[7] | 0xF8);
    case 0x0F: return (uint8_t)(g->ifl | 0xE0);
    case 0x41: return (uint8_t)(STAT | 0x80);
    case 0x4D: return g->cgb ? (uint8_t)(g->doble << 7 | (g->io[0x4D] & 1) | 0x7E) : 0xFF;
    case 0x4F: return g->cgb ? (uint8_t)(0xFE | g->vbanco) : 0xFF;
    case 0x55: return g->cgb ? (g->hdma_on ? (uint8_t)((g->hdma_n - 1) & 0x7F) : 0xFF) : 0xFF;
    case 0x68: case 0x6A: return g->cgb ? (uint8_t)(g->io[r] | 0x40) : 0xFF;
    case 0x69: return g->cgb ? g->cram_bg[g->io[0x68] & 63] : 0xFF;
    case 0x6B: return g->cgb ? g->cram_obj[g->io[0x6A] & 63] : 0xFF;
    case 0x70: return g->cgb ? (uint8_t)(0xF8 | g->wbanco) : 0xFF;
    default:
        if (r >= 0x10 && r < 0x40) return dmg_son_lee(&g->son, r);
        if (r >= 0x40 && r <= 0x4B) return g->io[r];
        return 0xFF;
    }
}
uint8_t gb_bus_lee(struct gb *g, uint16_t a)
{
    if (a < 0x4000) return rom_lee(g, (g->mbc == MBC_1 && g->modo1) ? (uint32_t)g->banco2 << 5 : 0, a);
    if (a < 0x8000) return rom_lee(g, g->mbc == MBC_1 ? (uint32_t)(g->banco2 << 5 | g->banco) : g->mbc == MBC_NADA ? 1 : g->banco, a);
    if (a < 0xA000) return g->vram[g->vbanco * 0x2000 + (a & 0x1FFF)];
    if (a < 0xC000) return ram_lee(g, a);
    if (a < 0xFE00) { uint16_t w = a & 0x1FFF; return w < 0x1000 ? g->wram[w] : g->wram[(g->wbanco ? g->wbanco : 1) * 0x1000 + (w & 0xFFF)]; }
    if (a < 0xFEA0) return g->oam[a - 0xFE00];
    if (a < 0xFF00) return 0xFF;
    if (a < 0xFF80) return io_lee(g, (uint8_t)(a & 0x7F));
    if (a < 0xFFFF) return g->hram[a & 0x7F];
    return g->ie;
}
static void io_esc(struct gb *g, uint8_t r, uint8_t v)
{
    switch (r) {
    case 0x00: g->io[0] = v & 0x30; return;
    case 0x01: g->io[1] = v; return;
    case 0x02: g->io[2] = v & 0x83; if ((v & 0x81) == 0x81) g->serie = 8 * 512; return;
    case 0x04: {                                                        /* poner DIV a 0 puede hacer avanzar TIMA */
        static const uint8_t B[4] = { 9, 3, 5, 7 };
        if ((g->io[7] & 4) && (g->div >> B[g->io[7] & 3] & 1)) { if (!++g->io[5]) { g->io[5] = g->io[6]; g->ifl |= I_TIMER; } }
        g->div = 0; return;
    }
    case 0x05: case 0x06: g->io[r] = v; return;
    case 0x07: g->io[7] = v & 7; return;
    case 0x0F: g->ifl = v & 0x1F; return;
    case 0x40:
        if ((g->io[0x40] & 0x80) && !(v & 0x80)) { LY = 0; g->ppu_ciclos = 0; modo(g, 0); g->ventana_linea = 0; }
        if (!(g->io[0x40] & 0x80) && (v & 0x80)) { LY = 0; g->ppu_ciclos = 0; modo(g, 2); stat_mira(g); }
        g->io[0x40] = v; return;
    case 0x41: STAT = (uint8_t)((STAT & 7) | (v & 0x78)); stat_mira(g); return;
    case 0x44: return;
    case 0x45: g->io[0x45] = v; if (LCDC & 0x80) stat_mira(g); return;
    case 0x46: for (int i = 0; i < 0xA0; i++) g->oam[i] = gb_bus_lee(g, (uint16_t)(v << 8 | i)); g->io[0x46] = v; return;
    case 0x4D: if (g->cgb) g->io[0x4D] = v & 1; return;
    case 0x4F: if (g->cgb) g->vbanco = v & 1; return;
    case 0x51: g->hdma_org = (uint16_t)((g->hdma_org & 0xFF) | v << 8); return;
    case 0x52: g->hdma_org = (uint16_t)((g->hdma_org & 0xFF00) | (v & 0xF0)); return;
    case 0x53: g->hdma_dst = (uint16_t)((g->hdma_dst & 0xFF) | (v & 0x1F) << 8); return;
    case 0x54: g->hdma_dst = (uint16_t)((g->hdma_dst & 0x1F00) | (v & 0xF0)); return;
    case 0x55:
        if (!g->cgb) return;
        if (g->hdma_on && !(v & 0x80)) { g->hdma_on = 0; return; }
        if (v & 0x80) { g->hdma_on = 1; g->hdma_n = (uint8_t)((v & 0x7F) + 1); }
        else for (int k = 0; k <= (v & 0x7F); k++) hdma_bloque(g);
        return;
    case 0x68: case 0x6A: g->io[r] = v & 0xBF; return;
    case 0x69: case 0x6B: {
        if (!g->cgb) return;
        uint8_t *p = r == 0x69 ? g->cram_bg : g->cram_obj, *ix = &g->io[r - 1];
        p[*ix & 63] = v; if (*ix & 0x80) *ix = (uint8_t)(0x80 | ((*ix + 1) & 63));
        return;
    }
    case 0x70: if (g->cgb) g->wbanco = v & 7; return;
    default:
        if (r >= 0x10 && r < 0x40) { dmg_son_esc(&g->son, r, v); return; }
        if (r >= 0x42 && r <= 0x4B) g->io[r] = v;
        return;
    }
}
void gb_bus_esc(struct gb *g, uint16_t a, uint8_t v)
{
    if (a < 0x8000) { mbc_esc(g, a, v); return; }
    if (a < 0xA000) { g->vram[g->vbanco * 0x2000 + (a & 0x1FFF)] = v; return; }
    if (a < 0xC000) { ram_esc(g, a, v); return; }
    if (a < 0xFE00) { uint16_t w = a & 0x1FFF; if (w < 0x1000) g->wram[w] = v; else g->wram[(g->wbanco ? g->wbanco : 1) * 0x1000 + (w & 0xFFF)] = v; return; }
    if (a < 0xFEA0) { g->oam[a - 0xFE00] = v; return; }
    if (a < 0xFF00) return;
    if (a < 0xFF80) { if (g->oye && a >= 0xFF10 && a < 0xFF40) g->oye(g->oye_ctx, (uint8_t)a, v); io_esc(g, (uint8_t)(a & 0x7F), v); return; }   /* SOMA_731 */
    if (a < 0xFFFF) { g->hram[a & 0x7F] = v; return; }
    g->ie = v;
}
uint32_t gb_rom_dir(const struct gb *g, uint16_t a)                   /* SOMA_731_DECONSTRUCTOR: como gb_bus_lee, pero el sitio */
{
    if (a >= 0x8000 || !g->rom || !g->rom_tam) return 0xFFFFFFFFu;
    uint32_t b = a < 0x4000 ? ((g->mbc == MBC_1 && g->modo1) ? (uint32_t)g->banco2 << 5 : 0)
                            : (g->mbc == MBC_1 ? (uint32_t)(g->banco2 << 5 | g->banco) : g->mbc == MBC_NADA ? 1u : g->banco);
    uint32_t o = (b % (g->rom_bancos ? g->rom_bancos : 1)) * 0x4000u + (a & 0x3FFFu);
    return o < g->rom_tam ? o : 0xFFFFFFFFu;
}

/* ---------------------------------------------------------------- el tiempo */
static void avanza(struct gb *g, int c)
{
    static const uint8_t B[4] = { 9, 3, 5, 7 };
    int bit_sec = g->doble ? 13 : 12;
    for (int k = 0; k < c; k += 4) {
        uint16_t ant = g->div; g->div = (uint16_t)(g->div + 4);
        if ((g->io[7] & 4) && (ant >> B[g->io[7] & 3] & 1) && !(g->div >> B[g->io[7] & 3] & 1)) {
            if (!++g->io[5]) { g->io[5] = g->io[6]; g->ifl |= I_TIMER; }
        }
        if ((ant >> bit_sec & 1) && !(g->div >> bit_sec & 1)) dmg_son_secuencia(&g->son);
    }
    if (g->serie > 0 && (g->serie -= c) <= 0) { g->serie = 0; g->io[1] = 0xFF; g->io[2] &= 0x7F; g->ifl |= I_SERIE; }
    int t = g->doble ? c >> 1 : c;                                      /* la imagen y el sonido no van mas rapido */
    ppu_avanza(g, t);
    apu_avanza(g, t);
    rtc_avanza(g, (uint32_t)t);
}

/* ---------------------------------------------------------------- el procesador */
/* cada acceso a la memoria gasta su ciclo de maquina (4) antes de hacerse: el temporizador y la imagen se ven a su tiempo */
static uint8_t rd(struct gb *g, uint16_t a) { avanza(g, 4); g->usados += 4; return gb_bus_lee(g, a); }
static void wr(struct gb *g, uint16_t a, uint8_t v) { avanza(g, 4); g->usados += 4; gb_bus_esc(g, a, v); }
static uint8_t f8(struct gb *g) { uint8_t v = rd(g, g->pc); if (g->fallo_halt) g->fallo_halt = 0; else g->pc++; return v; }
static uint16_t f16(struct gb *g) { uint16_t l = f8(g); return (uint16_t)(l | f8(g) << 8); }
static void push(struct gb *g, uint16_t v) { g->sp--; wr(g, g->sp, (uint8_t)(v >> 8)); g->sp--; wr(g, g->sp, (uint8_t)v); }
static uint16_t pop(struct gb *g) { uint16_t l = rd(g, g->sp++); return (uint16_t)(l | rd(g, g->sp++) << 8); }
static uint16_t HL(const struct gb *g) { return (uint16_t)(g->h << 8 | g->l); }
static uint8_t r8(struct gb *g, int i)
{
    switch (i) { case 0: return g->b; case 1: return g->c; case 2: return g->d; case 3: return g->e; case 4: return g->h; case 5: return g->l; case 6: return rd(g, HL(g)); default: return g->a; }
}
static void w8(struct gb *g, int i, uint8_t v)
{
    switch (i) { case 0: g->b = v; break; case 1: g->c = v; break; case 2: g->d = v; break; case 3: g->e = v; break; case 4: g->h = v; break; case 5: g->l = v; break; case 6: wr(g, HL(g), v); break; default: g->a = v; break; }
}
static uint16_t rp(const struct gb *g, int p)
{
    switch (p) { case 0: return (uint16_t)(g->b << 8 | g->c); case 1: return (uint16_t)(g->d << 8 | g->e); case 2: return HL(g); default: return g->sp; }
}
static void wrp(struct gb *g, int p, uint16_t v)
{
    switch (p) { case 0: g->b = (uint8_t)(v >> 8); g->c = (uint8_t)v; break; case 1: g->d = (uint8_t)(v >> 8); g->e = (uint8_t)v; break; case 2: g->h = (uint8_t)(v >> 8); g->l = (uint8_t)v; break; default: g->sp = v; break; }
}
static int cond(const struct gb *g, int y) { switch (y & 3) { case 0: return !(g->f & FZ); case 1: return (g->f & FZ) != 0; case 2: return !(g->f & FC); default: return (g->f & FC) != 0; } }
static void alu(struct gb *g, int op, uint8_t v)
{
    uint8_t a = g->a; int c = (g->f & FC) ? 1 : 0, r;
    switch (op) {
    case 0: r = a + v; g->f = (uint8_t)((((uint8_t)r) ? 0 : FZ) | (((a & 15) + (v & 15)) > 15 ? FH : 0) | (r > 255 ? FC : 0)); g->a = (uint8_t)r; break;
    case 1: r = a + v + c; g->f = (uint8_t)((((uint8_t)r) ? 0 : FZ) | (((a & 15) + (v & 15) + c) > 15 ? FH : 0) | (r > 255 ? FC : 0)); g->a = (uint8_t)r; break;
    case 2: r = a - v; g->f = (uint8_t)(FN | (((uint8_t)r) ? 0 : FZ) | ((a & 15) < (v & 15) ? FH : 0) | (r < 0 ? FC : 0)); g->a = (uint8_t)r; break;
    case 3: r = a - v - c; g->f = (uint8_t)(FN | (((uint8_t)r) ? 0 : FZ) | ((a & 15) < (v & 15) + c ? FH : 0) | (r < 0 ? FC : 0)); g->a = (uint8_t)r; break;
    case 4: g->a = a & v; g->f = (uint8_t)((g->a ? 0 : FZ) | FH); break;
    case 5: g->a = a ^ v; g->f = g->a ? 0 : FZ; break;
    case 6: g->a = a | v; g->f = g->a ? 0 : FZ; break;
    default: r = a - v; g->f = (uint8_t)(FN | (((uint8_t)r) ? 0 : FZ) | ((a & 15) < (v & 15) ? FH : 0) | (r < 0 ? FC : 0)); break;
    }
}
static int cb(struct gb *g)
{
    uint8_t op = f8(g); int x = op >> 6, y = (op >> 3) & 7, z = op & 7;
    uint8_t v = r8(g, z), r = v, c;
    switch (x) {
    case 0:
        switch (y) {
        case 0: c = v >> 7; r = (uint8_t)(v << 1 | c); break;
        case 1: c = v & 1; r = (uint8_t)(v >> 1 | c << 7); break;
        case 2: c = v >> 7; r = (uint8_t)(v << 1 | ((g->f & FC) ? 1 : 0)); break;
        case 3: c = v & 1; r = (uint8_t)(v >> 1 | ((g->f & FC) ? 0x80 : 0)); break;
        case 4: c = v >> 7; r = (uint8_t)(v << 1); break;
        case 5: c = v & 1; r = (uint8_t)((v >> 1) | (v & 0x80)); break;
        case 6: c = 0; r = (uint8_t)(v << 4 | v >> 4); break;
        default: c = v & 1; r = v >> 1; break;
        }
        g->f = (uint8_t)((r ? 0 : FZ) | (c ? FC : 0));
        w8(g, z, r);
        return z == 6 ? 16 : 8;
    case 1: g->f = (uint8_t)((g->f & FC) | FH | ((v >> y & 1) ? 0 : FZ)); return z == 6 ? 12 : 8;
    case 2: w8(g, z, (uint8_t)(v & ~(1 << y))); return z == 6 ? 16 : 8;
    default: w8(g, z, (uint8_t)(v | 1 << y)); return z == 6 ? 16 : 8;
    }
}
static int ejecuta(struct gb *g)
{
    uint8_t op = f8(g);
    int x = op >> 6, y = (op >> 3) & 7, z = op & 7, p = y >> 1, q = y & 1;
    if (x == 1) {
        if (op == 0x76) {                                                /* HALT */
            if (!g->ime && (g->ie & g->ifl & 0x1F)) g->fallo_halt = 1;
            else g->parado = 1;
            return 4;
        }
        w8(g, y, r8(g, z)); return (y == 6 || z == 6) ? 8 : 4;
    }
    if (x == 2) { alu(g, y, r8(g, z)); return z == 6 ? 8 : 4; }
    if (x == 0) {
        switch (z) {
        case 0:
            switch (y) {
            case 0: return 4;
            case 1: { uint16_t a = f16(g); wr(g, a, (uint8_t)g->sp); wr(g, (uint16_t)(a + 1), (uint8_t)(g->sp >> 8)); return 20; }
            case 2:                                                     /* STOP: el cambio de velocidad de la Color */
                f8(g);
                if (g->cgb && (g->io[0x4D] & 1)) { g->doble ^= 1; g->io[0x4D] = 0; g->div = 0; }
                return 4;
            case 3: { int8_t d = (int8_t)f8(g); g->pc = (uint16_t)(g->pc + d); return 12; }
            default: { int8_t d = (int8_t)f8(g); if (cond(g, y)) { g->pc = (uint16_t)(g->pc + d); return 12; } return 8; }
            }
        case 1:
            if (!q) { wrp(g, p, f16(g)); return 12; }
            { uint32_t hl = HL(g), v = rp(g, p), r = hl + v;
              g->f = (uint8_t)((g->f & FZ) | (((hl & 0xFFF) + (v & 0xFFF)) > 0xFFF ? FH : 0) | (r > 0xFFFF ? FC : 0)); wrp(g, 2, (uint16_t)r); return 8; }
        case 2: {
            uint16_t a = p == 0 ? rp(g, 0) : p == 1 ? rp(g, 1) : HL(g);
            if (!q) wr(g, a, g->a); else g->a = rd(g, a);
            if (p == 2) wrp(g, 2, (uint16_t)(a + 1)); else if (p == 3) wrp(g, 2, (uint16_t)(a - 1));
            return 8;
        }
        case 3: wrp(g, p, (uint16_t)(rp(g, p) + (q ? -1 : 1))); return 8;
        case 4: { uint8_t v = r8(g, y), r = (uint8_t)(v + 1); g->f = (uint8_t)((g->f & FC) | (r ? 0 : FZ) | ((v & 15) == 15 ? FH : 0)); w8(g, y, r); return y == 6 ? 12 : 4; }
        case 5: { uint8_t v = r8(g, y), r = (uint8_t)(v - 1); g->f = (uint8_t)((g->f & FC) | FN | (r ? 0 : FZ) | ((v & 15) == 0 ? FH : 0)); w8(g, y, r); return y == 6 ? 12 : 4; }
        case 6: w8(g, y, f8(g)); return y == 6 ? 12 : 8;
        default:
            switch (y) {
            case 0: { uint8_t c = g->a >> 7; g->a = (uint8_t)(g->a << 1 | c); g->f = c ? FC : 0; return 4; }
            case 1: { uint8_t c = g->a & 1; g->a = (uint8_t)(g->a >> 1 | c << 7); g->f = c ? FC : 0; return 4; }
            case 2: { uint8_t c = g->a >> 7; g->a = (uint8_t)(g->a << 1 | ((g->f & FC) ? 1 : 0)); g->f = c ? FC : 0; return 4; }
            case 3: { uint8_t c = g->a & 1; g->a = (uint8_t)(g->a >> 1 | ((g->f & FC) ? 0x80 : 0)); g->f = c ? FC : 0; return 4; }
            case 4: {                                                   /* DAA */
                int a = g->a; uint8_t f = g->f;
                if (!(f & FN)) { if ((f & FC) || a > 0x99) { a += 0x60; f |= FC; } if ((f & FH) || (a & 15) > 9) a += 6; }
                else { if (f & FC) a -= 0x60; if (f & FH) a -= 6; }
                g->a = (uint8_t)a; g->f = (uint8_t)((f & (FN | FC)) | (g->a ? 0 : FZ)); return 4;
            }
            case 5: g->a = (uint8_t)~g->a; g->f |= FN | FH; return 4;
            case 6: g->f = (uint8_t)((g->f & FZ) | FC); return 4;
            default: g->f = (uint8_t)((g->f & FZ) | ((g->f & FC) ? 0 : FC)); return 4;
            }
        }
    }
    /* x == 3 */
    switch (z) {
    case 0:
        if (y < 4) { if (cond(g, y)) { g->pc = pop(g); return 20; } return 8; }
        if (y == 4) { wr(g, (uint16_t)(0xFF00 | f8(g)), g->a); return 12; }
        if (y == 6) { g->a = rd(g, (uint16_t)(0xFF00 | f8(g))); return 12; }
        {
            int8_t d = (int8_t)f8(g); uint16_t sp = g->sp, r = (uint16_t)(sp + d);
            g->f = (uint8_t)((((sp & 15) + ((uint8_t)d & 15)) > 15 ? FH : 0) | (((sp & 0xFF) + (uint8_t)d) > 0xFF ? FC : 0));
            if (y == 5) { g->sp = r; return 16; }
            wrp(g, 2, r); return 12;
        }
    case 1:
        if (!q) { uint16_t v = pop(g); if (p == 3) { g->a = (uint8_t)(v >> 8); g->f = (uint8_t)(v & 0xF0); } else wrp(g, p, v); return 12; }
        switch (p) {
        case 0: g->pc = pop(g); return 16;
        case 1: g->pc = pop(g); g->ime = 1; return 16;
        case 2: g->pc = HL(g); return 4;
        default: g->sp = HL(g); return 8;
        }
    case 2:
        if (y < 4) { uint16_t a = f16(g); if (cond(g, y)) { g->pc = a; return 16; } return 12; }
        if (y == 4) { wr(g, (uint16_t)(0xFF00 | g->c), g->a); return 8; }
        if (y == 5) { wr(g, f16(g), g->a); return 16; }
        if (y == 6) { g->a = rd(g, (uint16_t)(0xFF00 | g->c)); return 8; }
        g->a = rd(g, f16(g)); return 16;
    case 3:
        if (y == 0) { g->pc = f16(g); return 16; }
        if (y == 1) return 4 + cb(g);
        if (y == 6) { g->ime = 0; g->ime_pend = 0; return 4; }
        if (y == 7) { g->ime_pend = 2; return 4; }
        return 4;                                                        /* las que no existen */
    case 4:
        if (y < 4) { uint16_t a = f16(g); if (cond(g, y)) { push(g, g->pc); g->pc = a; return 24; } return 12; }
        return 4;
    case 5:
        if (!q) { uint16_t v = p == 3 ? (uint16_t)(g->a << 8 | (g->f & 0xF0)) : rp(g, p); push(g, v); return 16; }
        if (p == 0) { uint16_t a = f16(g); push(g, g->pc); g->pc = a; return 24; }
        return 4;
    case 6: alu(g, y, f8(g)); return 8;
    default: push(g, g->pc); g->pc = (uint16_t)(y * 8); return 16;
    }
}
int gb_paso(struct gb *g)
{
    int c;
    if (g->ime_pend) { if (--g->ime_pend == 0) g->ime = 1; }           /* EI: vale tras la siguiente instruccion */
    uint8_t pend = g->ie & g->ifl & 0x1F;
    if (g->parado) {
        if (!pend) { avanza(g, 4); return 4; }
        g->parado = 0;
    }
    if (g->ime && pend) {
        int i = 0; while (!(pend >> i & 1)) i++;
        g->ime = 0; g->ifl &= (uint8_t)~(1 << i);
        g->usados = 0; push(g, g->pc); g->pc = (uint16_t)(0x40 + i * 8);
        avanza(g, 20 - g->usados); return 20;
    }
    g->usados = 0;
    c = ejecuta(g);
    if (c > g->usados) avanza(g, c - g->usados);                         /* los ciclos sin acceso a la memoria */
    return c;
}

/* ---------------------------------------------------------------- un cuadro */
void gb_cuadro(struct gb *g)
{
    g->cuadro_listo = 0;
    int32_t hechos = 0, tope = CICLOS_CUADRO * (g->doble ? 2 : 1);
    while (!g->cuadro_listo && hechos < tope + 1000) hechos += gb_paso(g);
    /* con la pantalla apagada, en blanco */
    if (!(LCDC & 0x80) && g->destino) for (int i = 0; i < GB_ANCHO * GB_ALTO; i++) g->destino[i] = g->cgb ? 0xFFFFFF : g->paleta_dmg[0];
    g->cuadros++;
}
void gb_pon_salida(struct gb *g, int frec) { g->frec_salida = frec; g->frac = 0; g->n = 0; }
int gb_saca(struct gb *g, int16_t *o, int max)
{
    int n = g->n / 2; if (n > max) n = max;
    for (int i = 0; i < n * 2; i++) o[i] = g->buf[i];
    int resto = g->n - n * 2;
    for (int i = 0; i < resto; i++) g->buf[i] = g->buf[n * 2 + i];
    g->n = resto;
    return n;
}

/* ---------------------------------------------------------------- el cartucho y el arranque */
static const uint8_t LOGO[48] = {
    0xCE, 0xED, 0x66, 0x66, 0xCC, 0x0D, 0x00, 0x0B, 0x03, 0x73, 0x00, 0x83, 0x00, 0x0C, 0x00, 0x0D, 0x00, 0x08, 0x11, 0x1F, 0x88, 0x89, 0x00, 0x0E,
    0xDC, 0xCC, 0x6E, 0xE6, 0xDD, 0xDD, 0xD9, 0x99, 0xBB, 0xBB, 0x67, 0x63, 0x6E, 0x0E, 0xEC, 0xCC, 0xDD, 0xDC, 0x99, 0x9F, 0xBB, 0xB9, 0x33, 0x3E };
int gb_cabecera_ok(const uint8_t *rom, uint32_t tam)
{
    if (tam < 0x150) return 0;
    for (int i = 0; i < 48; i++) if (rom[0x104 + i] != LOGO[i]) return 0;
    uint8_t s = 0; for (int i = 0x134; i <= 0x14C; i++) s = (uint8_t)(s - rom[i] - 1);
    return s == rom[0x14D];
}
int gb_es_color(const uint8_t *rom, uint32_t tam) { if (tam < 0x150) return 0; return rom[0x143] == 0xC0 ? 2 : rom[0x143] == 0x80 ? 1 : 0; }
void gb_reinicia(struct gb *g)
{
    uint8_t *rom = g->rom; uint32_t tam = g->rom_tam, rb = g->rom_bancos, rt = g->ram_tam; int pil = g->pilas, fs = g->frec_salida;
    uint32_t *dest = g->destino; char tit[40]; cp(tit, g->titulo, 40);
    uint8_t mbc = g->mbc, cgb = g->cgb, bot = g->botones;
    /* la RAM del cartucho se queda (las pilas) */
    uint32_t hasta = (uint32_t)offsetof(struct gb, sram), desde = (uint32_t)offsetof(struct gb, ppu_ciclos);
    cero(g, hasta); cero((uint8_t *)g + desde, (uint32_t)offsetof(struct gb, rom) - desde);
    g->rom = rom; g->rom_tam = tam; g->rom_bancos = rb; g->ram_tam = rt; g->pilas = pil; g->destino = dest; cp(g->titulo, tit, 40);
    g->mbc = mbc; g->cgb = cgb; g->botones = bot;
    /* como los deja la ROM de arranque */
    g->a = cgb ? 0x11 : 0x01; g->f = 0xB0; g->b = 0x00; g->c = 0x13; g->d = 0x00; g->e = 0xD8; g->h = 0x01; g->l = 0x4D;
    if (cgb) { g->f = 0x80; g->c = 0x00; g->d = 0xFF; g->e = 0x56; g->h = 0x00; g->l = 0x0D; }
    g->sp = 0xFFFE; g->pc = 0x100;
    g->banco = 1; g->wbanco = 1; g->div = 0xABCC;
    dmg_son_reinicia(&g->son, 0);
    g->io[0x40] = 0x91; g->io[0x47] = 0xFC; g->io[0x48] = 0xFF; g->io[0x49] = 0xFF; modo(g, 1); LY = 0x90;   /* como si acabara de empezar el retrazado */
    g->ppu_ciclos = 0;
    for (int i = 0; i < 64; i++) g->cram_bg[i] = 0xFF;
    gb_pon_salida(g, fs);
}
int gb_carga(struct gb *g, uint8_t *rom, uint32_t tam, int modo_, const char *ruta)
{
    if (tam < 0x8000 || tam > GB_ROM_MAX) return -1;
    if (!gb_cabecera_ok(rom, tam)) {
        int i = 0; while (i < 48 && rom[0x104 + i] == LOGO[i]) i++;
        if (i < 24) return -1;                                          /* ni la mitad del logotipo: no es de Game Boy */
    }
    g->rom = rom; g->rom_tam = tam;
    uint32_t b = 2; while (b * 0x4000u < tam) b <<= 1;
    g->rom_bancos = b;
    g->mbc = (uint8_t)tipo_mbc(rom[0x147]);
    static const uint32_t RAM[6] = { 0, 2048, 8192, 32768, 131072, 65536 };
    g->ram_tam = rom[0x149] < 6 ? RAM[rom[0x149]] : 0;
    if (g->mbc == MBC_2) g->ram_tam = 512;
    if (g->mbc == MBC_1 && g->ram_tam > 32768) g->ram_tam = 32768;
    g->pilas = con_pilas(rom[0x147]);
    g->cgb = (uint8_t)(modo_ == 1 ? 1 : modo_ == 0 ? 0 : gb_es_color(rom, tam) != 0);
    static const uint32_t VERDE[4] = { 0xE0F8D0, 0x88C070, 0x346856, 0x081820 };
    for (int i = 0; i < 4; i++) g->paleta_dmg[i] = VERDE[i];
    for (uint32_t i = 0; i < GB_RAM_MAX; i++) g->sram[i] = 0xFF;
    const char *n = ruta ? ruta : ""; for (const char *s = n; *s; s++) if (*s == '/') n = s + 1;
    int k = 0; while (n[k] && n[k] != '.' && k < 38) { g->titulo[k] = n[k]; k++; }
    g->titulo[k] = 0;
    g->sram_sucia = 0;
    gb_reinicia(g);
    return 0;
}

/* ---------------------------------------------------------------- partidas guardadas */
#define EST_HASTA ((uint32_t)offsetof(struct gb, rom))
uint32_t gb_estado_tam(void) { return 8 + EST_HASTA; }
uint32_t gb_estado_guarda(const struct gb *g, uint8_t *b, uint32_t cap)
{
    uint32_t t = gb_estado_tam();
    if (cap < t) return 0;
    uint32_t m = EST_MAGIA; cp(b, &m, 4); cp(b + 4, &t, 4);
    cp(b + 8, g, EST_HASTA);
    return t;
}
int gb_estado_carga(struct gb *g, const uint8_t *b, uint32_t n)
{
    uint32_t m, t;
    if (n < 8) return -1;
    cp(&m, b, 4); cp(&t, b + 4, 4);
    if (m != EST_MAGIA || t != gb_estado_tam() || n < t) return -1;
    uint8_t mbc = g->mbc, cgb = g->cgb, bot = g->botones;
    if (b[8 + offsetof(struct gb, mbc)] != mbc || b[8 + offsetof(struct gb, cgb)] != cgb) return -1;
    cp(g, b + 8, EST_HASTA);
    g->botones = bot;
    /* lo que podria venir torcido */
    g->vbanco &= 1; g->wbanco &= 7; g->doble &= 1; g->banco2 &= 3; g->rtc_sel &= 15; g->banco &= 0x1FF; dmg_son_sanea(&g->son);
    g->hdma_dst &= 0x1FFF; if (g->hdma_n > 128) g->hdma_n = 128;
    if (g->ppu_ciclos < 0 || g->ppu_ciclos >= 456) g->ppu_ciclos = 0;
    if (LY > 153) LY = 0;
    g->frac = 0; g->n = 0; g->sram_sucia = 1;
    return 0;
}
