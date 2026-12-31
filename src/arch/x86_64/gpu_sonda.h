/* SOMA_1600_GPU_SONDA: sonda de la grafica Intel, SOLO LECTURA. Deja escrito como ha dejado el firmware la parte de pantalla de la
 * grafica (tuberias, planos, puntero, escaladores), su memoria y su ahorro de energia, para decidir con datos los pasos del plan
 * docs/GRAFICA_PLAN.md. No escribe ningun registro. Ver gpu_sonda.c y docs/PARCHE_1600_GPU_SONDA.md. */
#ifndef SOMA_GPU_SONDA_H
#define SOMA_GPU_SONDA_H
#include <stdint.h>

/* como se llega al hardware: el nucleo pone los accesos de verdad y la prueba del anfitrion (tests/test_gpu_sonda_1600.c) unos simulados */
struct gs_acceso {
    uint32_t (*pci)(void *ctx, uint32_t dev, uint32_t off);   /* 32 bits de la configuracion PCI de 00:dev.0 */
    uint32_t (*reg)(void *ctx, uint32_t off);                 /* un registro de BAR0 (desplazamiento multiplo de 4, por debajo de 2 MiB) */
    uint64_t (*gtt)(void *ctx, uint32_t indice);              /* una entrada de la tabla de direcciones de la grafica */
    void     (*espera_ms)(void *ctx, uint32_t ms);
    void *ctx;
};

/* lo que SOMA ya sabe de la pantalla (bootfb y el barrido del 885) */
struct gs_pantalla {
    uint32_t ancho, alto, bpp; uint64_t fb_fis;
    int barrido_ok, tuberia;                                  /* tuberia: 0 = A, 1 = B, 2 = C */
    uint32_t cuadro_us, lineas_tot, lineas_act;
};

#define GS_REG_MAX 0x200000u                                  /* los registros ocupan los 2 primeros MiB de BAR0 */

uint32_t gpu_sonda_texto(const struct gs_acceso *a, const struct gs_pantalla *pt, char *o, uint32_t cap);   /* el informe entero; devuelve su longitud */
uint32_t gpu_sonda_lee_texto(const struct gs_acceso *a, uint32_t off, uint32_t n, char *o, uint32_t cap);    /* n registros seguidos desde off, en crudo */

#ifndef GPU_SONDA_PRUEBA
uint32_t gpu_sonda_informe(char *o, uint32_t cap);            /* con los accesos de verdad; tarda ~1/4 s (mira si el contador de reposo avanza) */
uint32_t gpu_sonda_lee(uint32_t off, uint32_t n, char *o, uint32_t cap);
void gpu_sonda_guarda_async(void);                            /* genera el informe y lo guarda en GRAFICA.TXT del pendrive y /grafica.txt */
int  gpu_sonda_ocupada(void);                                 /* SOMA_1608_INFORMES: 1 mientras se genera y se guarda */
const char *gpu_sonda_estado(void);                           /* donde quedo guardado el ultimo */
#endif
#endif
