/* SOMA_710_GBA: el ARM7TDMI de la Game Boy Advance (ARMv4T): las instrucciones ARM (proceso de datos con su desplazador, MRS y
 * MSR, MUL, MLA y las largas, SWP, LDR y STR de palabra, byte y media palabra con signo, LDM y STM con los bancos de usuario, B,
 * BL, BX, SWI) y las Thumb (los 19 formatos), los modos (usuario, FIQ, IRQ, supervisor, abort, indefinido y sistema) con sus
 * registros propios, la IRQ y SWI. Los ciclos los cuenta quien da la memoria (cada acceso devuelve los suyos). Puro; se prueba en
 * tests/test_gba_710.c (con codigo de arm-none-eabi-gcc comparado con el mismo C en el anfitrion). */
#ifndef SOMA_ARM7_H
#define SOMA_ARM7_H
#include <stdint.h>

enum { ARM_N = 1u << 31, ARM_Z = 1u << 30, ARM_C = 1u << 29, ARM_V = 1u << 28, ARM_I = 1u << 7, ARM_F = 1u << 6, ARM_T = 1u << 5 };
enum { M_USR = 0x10, M_FIQ = 0x11, M_IRQ = 0x12, M_SVC = 0x13, M_ABT = 0x17, M_UND = 0x1B, M_SYS = 0x1F };

struct arm7 {
    uint32_t r[16], cpsr, spsr;
    uint32_t fiq_r8[5], usr_r8[5];      /* r8-r12 de FIQ y de los demas */
    uint32_t b_sp[6], b_lr[6], b_spsr[6];   /* usuario/sistema, FIQ, IRQ, supervisor, abort, indefinido */
    int irq;                            /* la linea de IRQ (nivel) */
    int parado;                         /* HALT: hasta que llegue una IRQ */
    int32_t ciclos;                     /* los de la instruccion en curso (los suma la memoria) */
    void *ctx;
    uint32_t (*lee32)(void *ctx, uint32_t a);
    uint16_t (*lee16)(void *ctx, uint32_t a);
    uint8_t  (*lee8)(void *ctx, uint32_t a);
    void (*esc32)(void *ctx, uint32_t a, uint32_t v);
    void (*esc16)(void *ctx, uint32_t a, uint16_t v);
    void (*esc8)(void *ctx, uint32_t a, uint8_t v);
    /* SWI: si devuelve 1, la hizo quien da la memoria (la BIOS de alto nivel) y no se salta al vector */
    int (*swi)(void *ctx, struct arm7 *c, uint32_t n);
};

void arm7_reinicia(struct arm7 *c);          /* supervisor, en 0 */
void arm7_modo(struct arm7 *c, uint32_t modo);   /* cambia de modo guardando y cargando los registros de cada uno */
int  arm7_paso(struct arm7 *c);              /* una instruccion (o la IRQ); los ciclos */
void arm7_salta(struct arm7 *c, uint32_t pc);    /* PC = pc (con el bit 0, a Thumb) */
uint32_t arm7_pc(const struct arm7 *c);      /* la direccion de la siguiente instruccion */
#endif
