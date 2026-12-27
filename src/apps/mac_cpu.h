/* SOMA_1225_MAC_030: los procesadores de los Mac de color: 68020 y 68030, con el coprocesador 68882 y la MMU del 68030; y SOMA_1248_MAC_040, el 68040 y el 68LC040. Interprete completo de las instrucciones de
 * usuario y de supervisor, con todos los modos de direccionamiento, las excepciones con sus formatos de pila y la vuelta a empezar tras un fallo de bus. Solo enteros;
 * las cuentas de coma flotante son las de pc_fpu.c. Escrito a partir de los manuales de Motorola (M68000PRM, MC68020UM, MC68030UM y MC68881UM) y comparado con
 * qemu-m68k, que hace de juez (tools/mac_prueba_cpu.py). Puro: la memoria, por funciones. */
#ifndef SOMA_MAC_CPU_H
#define SOMA_MAC_CPU_H
#include <stdint.h>
#include "pc_fpu.h"
#define MCPU_TLB 512u
struct mcpu_tlb { uint32_t tag; uint8_t *p; };                /* tag: la pagina de 4 KB, | 1, | 2 en supervisor; p: donde esta en la memoria del anfitrion */
struct mcpu {
    uint32_t r[16], pc, pc0, usp, msp, isp, vbr, cacr, caar;  /* D0-D7 y A0-A7; r[15] es la pila activa */
    uint32_t n, nz, v; uint8_t cf, x;                         /* las banderas: n y v, en su bit 31; nz, cero si Z; C y X, 0 o 1 */
    uint8_t s, m, t, ipm, sfc, dfc, parado, doble_fallo;      /* t: los dos bits de traza */
    int modelo, ipl, cic; int32_t queda, hechos; uint16_t ir;         /* modelo: 20, 30 o 40; queda: ciclos por hacer (la maquina lo pone a cero para que se pare tras la instruccion); hechos: los de la ultima llamada */
    uint8_t con_fpu, err; uint32_t f_dir, f_dato; uint8_t f_fc, f_esc, f_n, f_ins, f_atc;      /* el fallo de la instruccion en curso: 1, de bus; 2, direccion impar */
    uint32_t ea, ipag; uint8_t *iptr;
    struct mcpu_tlb tl[MCPU_TLB], te[MCPU_TLB];
    struct { uint32_t r[16], n, nz, v, sp[3]; uint8_t cf, x, s, m, t, ipm; } g;    /* como estaba al empezar la instruccion */
    struct f80 fp[8]; uint32_t fpcr, fpsr, fpiar; uint8_t fp_pend, fpu_nula;      /* fp_pend: la excepcion que espera a la siguiente instruccion del coprocesador */
    uint32_t tc, tt[2]; uint64_t crp, srp; uint16_t mmusr;
    uint32_t tc4, urp, srp4, itt[2], dtt[2], mmusr4;          /* la del 68040 (mac_cpu_040.inc) */
    uint16_t trap[48]; uint8_t i_tr;                          /* las ultimas llamadas al sistema */
    uint32_t cuenta_exc[64];                                  /* cuantas de cada una, para el informe */
    void *ctx;
    uint8_t *(*pagina)(void *ctx, uint32_t fis, int que);     /* la pagina de 4 KB de esa direccion fisica, si es memoria; que: 0 leer, 1 escribir, 2 ejecutar. 0: no lo es */
    int (*lee)(void *ctx, uint32_t fis, int n, uint32_t *v);  /* lo demas: 1, 2 o 4 bytes, alineados. -1: fallo de bus */
    int (*esc)(void *ctx, uint32_t fis, int n, uint32_t v);
    void (*reset_ext)(void *ctx);
    int (*gancho)(void *ctx, uint16_t n);                     /* 4AFB (no es de nadie) y un numero: 1 si la maquina la ha hecho suya */
};
void mcpu_reinicia(struct mcpu *c);
void mcpu_corre(struct mcpu *c, int32_t ciclos);              /* hasta gastarlos, o hasta que queda <= 0 */
void mcpu_vacia(struct mcpu *c);                              /* ha cambiado que hay en cada direccion: a olvidar las paginas */
uint32_t mcpu_sr(const struct mcpu *c);
void mcpu_pon_sr(struct mcpu *c, uint32_t sr);
/* para la maquina: la memoria como la ve un programa (con la MMU), sin fallos: 0 si no la hay */
uint32_t mcpu_l8(struct mcpu *c, uint32_t a); void mcpu_e8(struct mcpu *c, uint32_t a, uint32_t v);
#endif
