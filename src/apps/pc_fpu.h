/* SOMA_1212_PC_X87: el coprocesador x87 de SOMA PC (387, 486 y Pentium), con numeros de 80 bits y solo con enteros: el nucleo de SOMA no usa coma
 * flotante. Aqui, las cuentas; las instrucciones D8-DF estan en pc_cpu_fpu.inc. Puro. Se compara con el x87 del procesador del anfitrion
 * (tools/pc_prueba_x87.c). */
#ifndef SOMA_PC_FPU_H
#define SOMA_PC_FPU_H
#include <stdint.h>
struct f80 { uint64_t m; uint16_t se; };                              /* se: signo (bit 15) y exponente */
/* palabra de estado: banderas de excepcion y C0-C3 */
enum { FX_IE = 1, FX_DE = 2, FX_ZE = 4, FX_OE = 8, FX_UE = 16, FX_PE = 32, FX_SF = 64, FX_ES = 128, FX_C0 = 0x100, FX_C1 = 0x200, FX_C2 = 0x400, FX_C3 = 0x4000 };
struct fx { uint16_t cw, ex; };                                       /* cw: la palabra de control; ex: lo que ha pasado (excepciones y C0-C3), se acumula */
/* 0: sin resultado (una excepcion no tapada de las que dejan el destino como estaba) */
int  fx_suma(struct fx *x, struct f80 a, struct f80 b, int resta, struct f80 *r);
int  fx_mul(struct fx *x, struct f80 a, struct f80 b, struct f80 *r);
int  fx_div(struct fx *x, struct f80 a, struct f80 b, struct f80 *r);
int  fx_raiz(struct fx *x, struct f80 a, struct f80 *r);
void fx_compara(struct fx *x, struct f80 a, struct f80 b, int callado);      /* C3 C2 C0; callado: los NaN silenciosos no son error (FUCOM) */
int  fx_resto(struct fx *x, struct f80 a, struct f80 b, int ieee, struct f80 *r);   /* FPREM y FPREM1 */
int  fx_entero(struct fx *x, struct f80 a, struct f80 *r);            /* FRNDINT */
int  fx_escala(struct fx *x, struct f80 a, struct f80 b, struct f80 *r);     /* FSCALE */
int  fx_extrae(struct fx *x, struct f80 a, struct f80 *sig, struct f80 *ex);  /* FXTRACT */
/* 0 no hay; las trigonometricas ponen C2 si el angulo es demasiado grande (y tampoco hay resultado) */
int  fx_seno(struct fx *x, struct f80 a, struct f80 *s, struct f80 *c);      /* s o c, 0 si no se quieren */
int  fx_tan(struct fx *x, struct f80 a, struct f80 *r);
int  fx_atan(struct fx *x, struct f80 y, struct f80 xx, struct f80 *r);
int  fx_2xm1(struct fx *x, struct f80 a, struct f80 *r);
int  fx_yl2x(struct fx *x, struct f80 a, struct f80 y, int mas1, struct f80 *r);
/* SOMA_1225_MAC_030: las del 68881 que el x87 no tiene */
enum { FXM_EXP = 0, FXM_EXPM1, FXM_2X, FXM_10X, FXM_LN, FXM_LN1P, FXM_LOG10, FXM_LOG2, FXM_SINH, FXM_COSH, FXM_TANH, FXM_ASIN, FXM_ACOS, FXM_ATANH };
int  fx_mas(struct fx *x, int fun, struct f80 a, struct f80 *r);
/* pasar de unos a otros */
struct f80 fx_crudo32(uint32_t v, int *den);
struct f80 fx_crudo64(uint64_t v, int *den);
int  fx_carga(struct fx *x, struct f80 v, int den, struct f80 *r);
struct f80 fx_deint(int64_t v);
int  fx_a32(struct fx *x, struct f80 a, uint32_t *r);
int  fx_a64(struct fx *x, struct f80 a, uint64_t *r);
int  fx_aint(struct fx *x, struct f80 a, int bits, int corta, int64_t *r);    /* 16, 32 o 64; corta: FISTTP */
struct f80 fx_debcd(const uint8_t *b);
int  fx_abcd(struct fx *x, struct f80 a, uint8_t *b);
struct f80 fx_const(struct fx *x, int k);                             /* 0 a 6: 1, log2 10, log2 e, pi, log10 2, ln 2 y 0 */
int  fx_clase(struct f80 a);                                          /* 0 raro, 1 NaN, 2 normal, 3 infinito, 4 cero, 5 vacio (no lo da), 6 desnormal */
#endif
