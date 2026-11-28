/* SOMA_379_NES: el MOS 6502 (el 2A03 de la NES, sin modo decimal; el modo decimal se puede activar para otras maquinas).
 * Interprete con todas las instrucciones oficiales y las no oficiales estables (LAX, SAX, DCP, ISB, SLO, RLA, SRE, RRA, ANC, ALR,
 * ARR, AXS, los NOP de varios bytes y SBC $EB), sus ciclos (con el cruce de pagina y los saltos), NMI por flanco e IRQ por nivel.
 * Puro: se prueba con nestest (tests/test_nes_379.c compara el registro instruccion a instruccion). */
#ifndef SOMA_CPU6502_H
#define SOMA_CPU6502_H
#include <stdint.h>

struct c6502 {
    uint16_t pc; uint8_t a, x, y, s, p;
    int nmi_pend;                       /* flanco de NMI pendiente */
    int nmi_retrasa;                    /* SOMA_379: el flanco llego en el ultimo ciclo: se atiende tras la siguiente instruccion */
    int irq;                            /* linea IRQ (nivel; se suman las fuentes fuera) */
    int decimal;                        /* 1 = el modo decimal funciona (no en la NES) */
    int atascada;                       /* instruccion KIL: la CPU se para */
    uint64_t ciclos;
    int op_ciclos;                      /* SOMA_379: ciclos base de la instruccion en curso (la maquina adelanta el reloj hasta el acceso) */
    void *ctx;
    uint8_t (*lee)(void *ctx, uint16_t dir);
    void    (*esc)(void *ctx, uint16_t dir, uint8_t v);
};
enum { C6_C = 1, C6_Z = 2, C6_I = 4, C6_D = 8, C6_B = 16, C6_U = 32, C6_V = 64, C6_N = 128 };
void c6502_reinicia(struct c6502 *c);        /* lee el vector de reset */
int  c6502_paso(struct c6502 *c);            /* una instruccion (o la interrupcion pendiente); devuelve los ciclos */
#endif
