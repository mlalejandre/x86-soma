/* SOMA_1623_INTEL_CALCULO: programas propios en los nucleos de la grafica Intel de generacion 9. Ver pc_intel_calculo.c */
#ifndef SOMA_PC_INTEL_CALCULO_H
#define SOMA_PC_INTEL_CALCULO_H
#include <stdint.h>
#include "pc_intel_motor.h"
#define PC_CTL_N 4                                                     /* paginas de ordenes, descripciones y programa */
#define PC_PT_N  16                                                    /* tablas de paginas: 2 MiB cada una */
#define PC_ZONAS 6
struct pc_mem { struct pm_mem *m; uint64_t ctl_fis[PC_CTL_N], pt_fis[PC_PT_N]; volatile uint32_t *ctl[PC_CTL_N], *pt[PC_PT_N]; };
/* lo que el programa ve como su memoria 0, 1, 2...: paginas sueltas. Lo que haya escrito el procesador en ellas ya tiene que estar en la memoria */
struct pc_vista { const uint64_t *fis; uint32_t desde, paginas; };      /* fis[desde .. desde + paginas) */
enum { PC_SIN_SITIO = -24, PC_DISTINTO = -25, PC_NUCLEOS = -26, PC_OCUPADO = -27 };
int pc_puede(uint32_t id);                                             /* 1: de las que tienen 24 nucleos (id: 0xMMMM8086) */
/* ejecuta el programa gx x gy veces, 16 puntos cada una; us_gpu: lo que ha tardado la grafica, segun su reloj */
int pc_calcula(const struct pi_acceso *a, const struct pc_mem *c, const uint32_t *prog, uint32_t bytes, const struct pc_vista *z, int nz, uint32_t gx, uint32_t gy, uint32_t tope_us, void (*cede)(void), struct pm_res *s, uint32_t *us_gpu);
const char *pc_motivo(int r);

/* ---- los modos de imagen de Consolas (src/apps/emu_filtro.h), con las mismas cuentas */
#define PF_TABLA_N 4096u                                               /* numeros de cuatro palabras en la tabla: 64 KiB */
/* rellena la tabla: 0 bien, -1 si no cabe o el modo no se hace aqui. paso: puntos por fila del destino */
int pf_prepara(int32_t *t, int modo, int w, int h, int st, int ow, int oh, int paso);
int pf_modo(int modo);                                                 /* 1: lo hace la grafica (Nitida, Lineas, CRT, LCD) */
uint32_t pf_punto(const int32_t *t, const uint32_t *s, int x, int y);  /* lo que tiene que salir en ese punto: la referencia */
/* los colores de un fotograma YUV 4:2:0 sin relleno: lo que tiene que salir en ese punto */
uint32_t pv_punto(const uint8_t *yuv, int w, int h, int x, int y);
void pv_prepara(int32_t *t, int w, int h, int paso);                    /* la cabecera que lee su programa: 16 numeros */
const uint32_t *pv_programa(uint32_t *bytes);
const uint32_t *pf_programa(const int32_t *t, uint32_t *bytes);
uint32_t pc_intel_calculo_prueba(char *o, uint32_t cap);               /* pantalla motor: en texto */
int pc_intel_calculo_bien(void);                                       /* 1: la ultima prueba salio igual que el procesador */
/* un cuadro con un modo de imagen, en las paginas dst[desde ..] (paso: puntos por fila). 0 = hecho; si no, por que no */
int pc_intel_filtra(int modo, const uint32_t *px, int w, int h, int st, int ow, int oh, int paso, const uint64_t *dst, uint32_t desde, uint32_t paginas, uint32_t *us, uint32_t *us_gpu);
int pc_intel_video(const uint8_t *yuv, int w, int h, int paso, const uint64_t *dst, uint32_t desde, uint32_t paginas, uint32_t *us, uint32_t *us_gpu);
#endif
