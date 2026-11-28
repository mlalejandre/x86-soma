/* prueba de VDP: planos A/B con desplazamiento por linea y por columnas, ventana, sprites (tamanos, giros, prioridad, mascara),
 * paletas, DMA de 68k, relleno y copia de VRAM, interrupcion H cambiando el color de fondo */
#include "md.h"
#ifndef F
#define F 0xFF
#endif
/* F: 1 desplazamiento H por linea, 2 V por columnas, 4 ventana, 8 sprites, 16 plano A, 32 int H, 64 sombra/brillo, 128 DMA relleno/copia */
static volatile int cuadros, linea_h;
static const uint16_t paleta[64] = {
    0x000,0x00E,0x0E0,0xE00,0x0EE,0xEE0,0xE0E,0xEEE,0x444,0x008,0x080,0x800,0x088,0x880,0x808,0x888,
    0x222,0x02E,0x2E2,0xE22,0x2EE,0xEE2,0xE2E,0xAAA,0x666,0x04A,0x4A4,0xA44,0x4AA,0xAA4,0xA4A,0xCCC,
    0x000,0x0AE,0xAE0,0xEA0,0x0EA,0xE0A,0xA0E,0x246,0x642,0x426,0x264,0x462,0x624,0x8AC,0xCA8,0xEEE,
    0x000,0xE8E,0x8EE,0xEE8,0x88E,0xE88,0x8E8,0x468,0x864,0x648,0x486,0x684,0x846,0xACE,0xECA,0x222 };
static uint32_t tiles[32 * 8];
static uint16_t fila[64];
void vint(void) { cuadros++; linea_h = 0; if (F & 32) vreg(7, 0); }
void hint(void) { linea_h++; if (F & 32) vreg(7, linea_h & 0x3F); }
int main(void)
{
    vreg(0, (F & 32) ? 0x14 : 0x04); vreg(1, 0x34); vreg(2, 0xC000 >> 10); vreg(3, 0xB000 >> 10); vreg(4, 0xE000 >> 13); vreg(5, (F & 2048) ? (0xF000 >> 9) : (0xF800 >> 9));
    vreg(7, 0x00); vreg(10, 7); vreg(11, ((F & 1) ? 3 : 0) | ((F & 2) ? 4 : 0)); vreg(12, ((F & 64) ? 0x08 : 0) | ((F & 256) ? 0x00 : 0x81)); vreg(13, 0xFC00 >> 10); vreg(15, 2); vreg(16, (F & 512) ? 0x03 : 0x01);
    vreg(17, (F & 4) ? ((F & 1024) ? 0x86 : 0x04) : 0); vreg(18, (F & 4) ? ((F & 1024) ? 0x99 : 0x03) : 0);
    /* 32 patrones: rayas, cuadros, degradados, un borde */
    for (int t = 0; t < 32; t++) for (int y = 0; y < 8; y++) {
        uint32_t v = 0;
        for (int x = 0; x < 8; x++) {
            int c;
            switch (t & 7) {
            case 0: c = (x + y + t) & 15; break;
            case 1: c = ((x ^ y) & 1) ? (t & 15) : 15 - (t & 15); break;
            case 2: c = (x == 0 || y == 0) ? 1 + (t & 7) : 0; break;
            case 3: c = y < 4 ? x + 1 : 0; break;
            case 4: c = (x * y + t) & 15; break;
            case 5: c = (x > y) ? 3 : (x == y ? 0 : 9); break;
            case 6: c = (y * 2 + (x >> 2)) & 15; break;
            default: c = ((x >> 1) + (y >> 1) * 4) & 15; break;
            }
            v = v << 4 | (uint32_t)c;
        }
        tiles[t * 8 + y] = v;
    }
    dma_vram(0x0020, tiles, sizeof tiles / 2);
    dma_cram(0, paleta, 64);
    /* plano A (64x32) y B: con prioridad, paleta y giros variados */
    for (int y = 0; y < 32; y++) {
        for (int x = 0; x < 64; x++) fila[x] = (uint16_t)(((x + y) & 31) + 1 | ((x & 3) << 13) | (((x + y) % 5 == 0) << 15) | ((y & 1) << 11) | ((x & 4) << 10));
        if (F & 16) { vram_dir((uint16_t)(0xC000 + y * 128)); for (int x = 0; x < 64; x++) VDP_DATA = fila[x]; }
        for (int x = 0; x < 64; x++) fila[x] = (uint16_t)(((x * 3 + y) & 31) + 1 | (((x + 1) & 3) << 13) | (((x * y) % 7 == 0) << 15));
        vram_dir((uint16_t)(0xE000 + y * 128)); for (int x = 0; x < 64; x++) VDP_DATA = fila[x];
    }
    /* ventana: arriba (3 filas) y a la izquierda (4 columnas de 2 celdas) */
    vram_dir(0xB000); for (int i = 0; i < 64 * 32; i++) VDP_DATA = (uint16_t)(((i >> 6) & 7) + 9 | 0x6000 | 0x8000);
    /* desplazamiento horizontal por linea (ola) y vertical por columnas */
    vram_dir(0xFC00);
    for (int l = 0; l < 224; l++) { int o = (l * 7) % 23 - 11; VDP_DATA = (uint16_t)(o * 2 - l / 3); VDP_DATA = (uint16_t)(-o + l / 5); }
    vsram_dir(0); for (int c = 0; c < 20; c++) { VDP_DATA = (uint16_t)(c * 3); VDP_DATA = (uint16_t)(-c * 2 + 5); }
    /* sprites: 24, con todos los tamanos */
    vram_dir((F & 2048) ? 0xF000 : 0xF800);
    int NS = (F & 2048) ? 70 : 24;
    for (int s = 0; s < ((F & 8) ? NS : 1); s++) {
        int tam = s & 15, x = 128 + 10 + (s % 6) * 50 + (s & 1) * 3, y = 128 + 20 + (s / 6) * 45;
        if (F & 2048) { tam = (s & 3) << 2 | 1; x = 120 + s * 5; y = 128 + 100 + (s & 7); }
        if (s == 23 && !(F & 2048)) { x = 0; y = 128 + 160; }          /* mascara: tapa los siguientes de su linea */
        if (!(F & 8)) y = 0;
        VDP_DATA = (uint16_t)y; VDP_DATA = (uint16_t)(tam << 8 | (s + 1 < NS && (F & 8) ? s + 1 : 0));
        VDP_DATA = (uint16_t)(1 + (s * 5 % 31) | ((s & 3) << 13) | ((s & 4) << 9) | ((s & 8) << 9) | ((s % 3 == 0) << 15)); VDP_DATA = (uint16_t)x;
    }
    /* relleno y copia por DMA dentro de la VRAM (patron 33 y su copia en el 34) */
    if (F & 128) { dma_fill(0x0420, 32, 0x5A); dma_copia(0x0440, 0x0080, 32); }
    vreg(1, 0x74);
    __asm__ volatile ("move.w #0x2000, %sr");
    for (;;) ;
}
