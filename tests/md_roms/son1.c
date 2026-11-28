/* sonido: FM en el canal 1 (desde la 68000), tono del PSG y una sierra por el DAC que mueve el Z80 con el temporizador A */
#include "md.h"
#include "z80dac.h"
static volatile int cuadros;
void vint(void) { cuadros++; }
void hint(void) {}
static void ym(int parte, int r, int v)
{
    volatile uint8_t *p = (volatile uint8_t *)0xA04000 + parte * 2;
    while (p[0] & 0x80) ;
    p[0] = (uint8_t)r; p[1] = (uint8_t)v;
}
int main(void)
{
    vreg(1, 0x64); vreg(12, 0x81); vreg(7, 1); cram_dir(2); VDP_DATA = 0x00E; cram_dir(4); VDP_DATA = 0x0E0; cram_dir(6); VDP_DATA = 0xE00; cram_dir(8); VDP_DATA = 0x0EE;
    Z80_RESET = 0x100; Z80_BUSREQ = 0x100;
    while (Z80_BUSREQ & 0x100) ;
    vreg(7, 4);
    for (unsigned i = 0; i < sizeof z80prog; i++) Z80_RAM[i] = z80prog[i];
    Z80_RESET = 0x000; for (volatile int i = 0; i < 10; i++) ; Z80_RESET = 0x100;   /* el Z80 empieza en 0 al soltar el bus */
    /* canal 1: algoritmo 7 con un solo operador (C2) a todo volumen, el resto callados */
    ym(0, 0x22, 0); ym(0, 0x27, 0); ym(0, 0x28, 0);
    for (int op = 0; op < 4; op++) {
        int r = op * 4;
        ym(0, 0x30 + r, 0x01); ym(0, 0x40 + r, op == 3 ? 0x00 : 0x7F); ym(0, 0x50 + r, 0x1F); ym(0, 0x60 + r, 0x00); ym(0, 0x70 + r, 0x00); ym(0, 0x80 + r, 0x0F); ym(0, 0x90 + r, 0);
    }
    ym(0, 0xB0, 0x07); ym(0, 0xB4, 0xC0);
    ym(0, 0xA4, 0x22); ym(0, 0xA0, 0x69);        /* bloque 4, fnum 0x269 = 617: 617*53267*16/2^21... ~ 440 Hz */
    ym(0, 0x28, 0xF0);                            /* tecla del canal 1 */
    /* canal 2: algoritmo 4 con realimentacion, para oir los moduladores */
    for (int op = 0; op < 4; op++) {
        int r = op * 4 + 1;
        ym(0, 0x30 + r, op == 0 ? 0x02 : 0x01); ym(0, 0x40 + r, (op & 1) ? 0x10 : 0x20); ym(0, 0x50 + r, 0x1F); ym(0, 0x60 + r, 0x05); ym(0, 0x70 + r, 0x02); ym(0, 0x80 + r, 0x2F); ym(0, 0x90 + r, 0);
    }
    ym(0, 0xB1, 0x2C); ym(0, 0xB5, 0xC0); ym(0, 0xA5, 0x1A); ym(0, 0xA1, 0x08); ym(0, 0x28, 0xF1);
    Z80_BUSREQ = 0x000;
    vreg(7, 2);
    /* PSG: tono 1 a 1 kHz (3579545/32/1000 = 112) y volumen medio */
    PSG = 0x80 | (112 & 15); PSG = 112 >> 4; PSG = 0x90 | 4;
    __asm__ volatile ("move.w #0x2000, %sr");
    vreg(7, 3);
    for (;;) ;
}
