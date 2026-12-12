/* SOMA_709_WONDERSWAN: el NEC V30MZ de la WonderSwan, compatible con el 80186: las instrucciones del 8086 y las del 186 (PUSHA,
 * POPA, BOUND, PUSH inmediato, IMUL de tres operandos, desplazamientos por inmediato, ENTER, LEAVE, INS y OUTS), los prefijos de
 * segmento, REP, las interrupciones por vector (la division por cero, INT, INTO, la linea externa con su vector) y HLT. Los ciclos
 * son aproximados a los del V30MZ, que hace casi todo en uno o dos. Puro; se prueba en tests/test_ws_709.c. */
#ifndef SOMA_V30MZ_H
#define SOMA_V30MZ_H
#include <stdint.h>

enum { V_AX, V_CX, V_DX, V_BX, V_SP, V_BP, V_SI, V_DI };
enum { V_ES, V_CS, V_SS, V_DS };
enum { VF_C = 0x001, VF_P = 0x004, VF_A = 0x010, VF_Z = 0x040, VF_S = 0x080, VF_T = 0x100, VF_I = 0x200, VF_D = 0x400, VF_O = 0x800 };

struct v30 {
    uint16_t r[8], s[4], ip, f;
    uint8_t parado;                    /* HLT: hasta la siguiente interrupcion */
    uint8_t irq;                       /* la linea de interrupcion externa (nivel) */
    uint8_t irq_vec;                   /* su vector */
    uint8_t sti_espera;                /* STI: la interrupcion llega tras la instruccion siguiente */
    void *ctx;
    uint8_t (*lee)(void *ctx, uint32_t dir);
    void (*esc)(void *ctx, uint32_t dir, uint8_t v);
    uint8_t (*ent)(void *ctx, uint16_t puerto);
    void (*sal)(void *ctx, uint16_t puerto, uint8_t v);
};

void v30_reinicia(struct v30 *c);     /* CS:IP = FFFF:0000 */
int  v30_paso(struct v30 *c);         /* una instruccion (o la interrupcion pendiente); los ciclos */
void v30_int(struct v30 *c, uint8_t n);   /* llama al vector n (como INT n) */
#endif
