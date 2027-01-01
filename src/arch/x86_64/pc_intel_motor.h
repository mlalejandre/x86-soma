/* SOMA_1620_INTEL_MOTOR: primer contacto con los motores de la grafica Intel de generacion 9. Ver pc_intel_motor.c */
#ifndef SOMA_PC_INTEL_MOTOR_H
#define SOMA_PC_INTEL_MOTOR_H
#include <stdint.h>
#include "pc_intel.h"
enum { PM_COPIAS = 0, PM_3D = 1, PM_N = 2 };
/* la memoria: PM_PAG paginas sueltas, con su direccion fisica y donde las ve el procesador */
enum { PM_ESTADO = 0, PM_CTX = 1, PM_CTX_N = 22, PM_ANILLO = 23, PM_SELLO = 24, PM_PD = 25, PM_PD_VACIO = 26, PM_PT = 27, PM_LIENZO = 28, PM_LIENZO_N = 4, PM_PAG = 32 };
struct pm_mem { uint64_t fis[PM_PAG]; volatile uint32_t *p[PM_PAG]; void (*a_memoria)(volatile void *p, uint32_t n); };   /* a_memoria: lo que haya en la cache de esas direcciones, fuera */
#define PM_GGTT   (112u * 1024u * 1024u)                               /* donde se ponen, en la tabla de la grafica: tras las imagenes del plano */
#define PM_VA     0x00100000u                                          /* donde ve el lienzo la orden de pintar (su propia tabla, la del contexto) */
#define PM_LADO   64u
struct pm_res { int r; uint32_t us; uint32_t acthd, ipehr, eir, esr, rctl, estado; int bien, mal; uint32_t mhz; };   /* r: 0 contesto y pinto bien */
enum { PM_SIN_DESPERTAR = -20, PM_SIN_REINICIO = -21, PM_NO_CONTESTA = -22, PM_PINTA_MAL = -23 };
int  pm_prepara(const struct pi_acceso *a, const struct pm_mem *m);   /* la tabla de la grafica: 0, o PI_TABLA si ya hay algo ahi */
int  pm_contacto(const struct pi_acceso *a, const struct pm_mem *m, int motor, uint32_t color, struct pm_res *s);
/* SOMA_1623_INTEL_CALCULO: las ordenes que haya en el anillo (cola: bytes, hasta 4088), hasta que escriban `sello` en la pagina PM_SELLO (tabla comun) */
int  pm_ejecuta(const struct pi_acceso *a, const struct pm_mem *m, int motor, uint32_t cola, uint32_t sello, uint32_t tope_us, void (*cede)(void), struct pm_res *s);
uint32_t pm_ggtt(int pag);                                             /* donde ve la tabla comun esa pagina */
void pm_directorio_limpia(const struct pm_mem *m); void pm_directorio(const struct pm_mem *m, uint32_t va, uint64_t tabla_fis);   /* la tabla propia, de 2 MiB en 2 MiB */
const char *pm_motivo(int r);
struct pm_mem *pc_intel_motor_mem(int *por);                            /* 0 si no se puede: el motivo, en *por */
uint32_t pc_intel_motor_prueba(char *o, uint32_t cap);                 /* pantalla motor: los dos motores, en texto */
#endif
