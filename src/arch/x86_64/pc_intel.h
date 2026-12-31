/* SOMA_1614_INTEL_CAMBIO: cambio de bufer en las graficas Intel de generacion 9 (la UHD 620 del T480s). Ver pc_intel.c */
#ifndef SOMA_PC_INTEL_H
#define SOMA_PC_INTEL_H
#include <stdint.h>

/* todo pasa por aqui: asi la prueba del anfitrion pone una grafica simulada */
struct pi_acceso {
    uint32_t (*pci)(void *ctx, uint32_t dev, uint32_t off);      /* configuracion PCI de 00:dev.0 */
    uint32_t (*lee)(void *ctx, uint32_t off);                    /* registros de BAR0 */
    void     (*pon)(void *ctx, uint32_t off, uint32_t v);
    uint64_t (*gtt)(void *ctx, uint32_t i);                      /* la tabla de direcciones de la grafica */
    void     (*gtt_pon)(void *ctx, uint32_t i, uint64_t v);
    void     (*espera_us)(void *ctx, uint32_t us);
    void *ctx;
};
struct pi_estado {
    int ok, tuberia;
    uint32_t sup[3];                                              /* las tres superficies, en direcciones de la grafica */
    uint32_t bytes, hueco;                                        /* lo que ocupa una pantalla y la distancia entre dos */
    uint32_t gtt_faltan, gtt_puestas, gtt_ya;                     /* entradas de la tabla vacias, las que se han puesto y las que ya estaban */
    uint32_t pedidos, tardo_us;                                   /* cambios pedidos; lo que tardo el peor de la prueba */
};
enum { PI_NO_INTEL = -1, PI_TUBERIAS = -2, PI_PLANO = -3, PI_AHORRO = -4, PI_MEMORIA = -5, PI_SITIO = -6, PI_TABLA = -7, PI_PROYECTA = -8, PI_NO_OBEDECE = -9, PI_NO_VUELVE = -10 };
/* mira que todo es como se espera y deja la tabla lista para tres pantallas (sin gtt_pon solo mira: gtt_faltan). No cambia nada de lo que se ve. fb_fis: donde esta la del firmware */
int  pi_prepara(const struct pi_acceso *a, struct pi_estado *e, uint32_t ancho, uint32_t alto, uint32_t paso, uint64_t fb_fis);
void pi_ensena(const struct pi_acceso *a, struct pi_estado *e, int cual);
int  pi_visible(const struct pi_acceso *a, const struct pi_estado *e);     /* la que ensena el panel; -1 si no es ninguna de las tres */
int  pi_prueba(const struct pi_acceso *a, struct pi_estado *e);            /* segunda, tercera y primera; 0 si el panel obedece. Siempre acaba pidiendo la primera */
const char *pi_motivo(int r);

int  pc_intel_activa(void);           /* 0 = ofrecido a fb.c (apagado hasta que se pida); si no, por que no */
int  pc_intel_motivo(void);           /* lo que dijo pc_intel_activa o la ultima preparacion */
uint32_t pc_intel_texto(char *o, uint32_t cap);
void pc_cambio_prueba_async(void);    /* pantalla cambio prueba: 20 segundos con cambio de bufer, avisando al empezar y al acabar */
#endif
