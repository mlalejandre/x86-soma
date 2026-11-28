/* mandos: lee el mando 1 con la secuencia de 6 botones y pinta cada lectura (8 fases x 8 bits) como casillas */
#include "md.h"
static volatile uint8_t lect[8];
static const uint32_t lleno[8] = { 0x11111111, 0x11111111, 0x11111111, 0x11111111, 0x11111111, 0x11111111, 0x11111111, 0x00000000 };
static const uint32_t vacio[8] = { 0x22222222, 0x20000002, 0x20000002, 0x20000002, 0x20000002, 0x20000002, 0x22222222, 0x00000000 };
void hint(void) {}
void vint(void)
{
    for (int i = 0; i < 8; i++) { PAD1_DATA = (i & 1) ? 0x00 : 0x40; __asm__ volatile ("nop; nop; nop; nop"); lect[i] = PAD1_DATA; }
    PAD1_DATA = 0x40;
    for (int f = 0; f < 8; f++) { vram_dir((uint16_t)(0xC000 + (4 + f * 2) * 128 + 8)); for (int b = 7; b >= 0; b--) VDP_DATA = (lect[f] >> b) & 1 ? 1 : 2; }
}
int main(void)
{
    vreg(0, 0x04); vreg(1, 0x64); vreg(2, 0x30); vreg(4, 0x07); vreg(5, 0x7C); vreg(12, 0x81); vreg(15, 2); vreg(16, 0x01); vreg(7, 0);
    cram_dir(2); VDP_DATA = 0x0E0; VDP_DATA = 0x444;
    vram_dir(0x20); for (int i = 0; i < 8; i++) { VDP_DATA = (uint16_t)(lleno[i] >> 16); VDP_DATA = (uint16_t)lleno[i]; }
    for (int i = 0; i < 8; i++) { VDP_DATA = (uint16_t)(vacio[i] >> 16); VDP_DATA = (uint16_t)vacio[i]; }
    PAD1_CTRL = 0x40; PAD1_DATA = 0x40;
    __asm__ volatile ("move.w #0x2000, %sr");
    for (;;) ;
}
