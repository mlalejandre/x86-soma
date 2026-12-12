/* SOMA_712_LYNX: el 65SC02 (el 6502 CMOS de VLSI que lleva el Atari Lynx). Todas las instrucciones del 65C02 menos las de bits de
 * Rockwell (RMB, SMB, BBR, BBS), que en este procesador no hacen nada, como WAI y STP; el modo decimal con N y Z buenos; JMP (abs)
 * sin el fallo de pagina; los ciclos de cada instruccion (con las paginas cruzadas y los saltos tomados). Puro: el bus lo pone quien
 * lo usa (con la RAM por debajo de io para ir deprisa); se prueba en el anfitrion (tests/test_lynx_712.c). */
#ifndef SOMA_W65C02_H
#define SOMA_W65C02_H
#include <stdint.h>

struct w65c02 {
    uint16_t pc; uint8_t a, x, y, s, p;
    int irq;                       /* la linea de interrupcion (nivel) */
    int nmi_pend;
    uint32_t ciclos;               /* los de la ultima instruccion */
    uint8_t *ram; uint16_t io;     /* por debajo de io se lee y se escribe ram[] directamente */
    void *ctx;
    uint8_t (*lee)(void *ctx, uint16_t a);
    void (*esc)(void *ctx, uint16_t a, uint8_t v);
};
enum { WC_C = 1, WC_Z = 2, WC_I = 4, WC_D = 8, WC_B = 16, WC_U = 32, WC_V = 64, WC_N = 128 };
void w65c02_reinicia(struct w65c02 *c);
int  w65c02_paso(struct w65c02 *c);          /* una instruccion (o la interrupcion); devuelve los ciclos */
#endif
