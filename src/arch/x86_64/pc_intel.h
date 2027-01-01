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
enum { PI_NO_INTEL = -1, PI_TUBERIAS = -2, PI_PLANO = -3, PI_AHORRO = -4, PI_MEMORIA = -5, PI_SITIO = -6, PI_TABLA = -7, PI_PROYECTA = -8, PI_NO_OBEDECE = -9, PI_NO_VUELVE = -10, PI_REPARTO = -11, PI_HAMBRE = -12 };
/* mira que todo es como se espera y deja la tabla lista para tres pantallas (sin gtt_pon solo mira: gtt_faltan). No cambia nada de lo que se ve. fb_fis: donde esta la del firmware */
int  pi_prepara(const struct pi_acceso *a, struct pi_estado *e, uint32_t ancho, uint32_t alto, uint32_t paso, uint64_t fb_fis);
void pi_ensena(const struct pi_acceso *a, struct pi_estado *e, int cual);
int  pi_visible(const struct pi_acceso *a, const struct pi_estado *e);     /* la que ensena el panel; -1 si no es ninguna de las tres */
int  pi_prueba(const struct pi_acceso *a, struct pi_estado *e);            /* segunda, tercera y primera; 0 si el panel obedece. Siempre acaba pidiendo la primera */
const char *pi_motivo(int r);
int  pi_probada(uint32_t id);      /* SOMA_1622_INTEL_DE_SERIE: 1 = vista bien en un equipo de verdad: se usa sin pedirlo. id: fabricante y modelo PCI (0xMMMM8086) */

/* SOMA_1616_INTEL_PUNTERO: el puntero por hardware. Dos imagenes de 64x64 en el hueco que queda tras la primera pantalla */
#define PI_PUN_LADO  64u
#define PI_PUN_BYTES (PI_PUN_LADO * PI_PUN_LADO * 4u)
#define PI_PUN_BLOQ  32u                                               /* lo que se le reparte del bufer de la pantalla */
struct pi_puntero {
    int ok, puesto, cual;                                              /* cual: la imagen que se ensena, 0 o 1 */
    uint32_t sup[2];                                                   /* donde estan, en direcciones de la grafica */
    uint32_t buf_antes, wm_antes;                                      /* como estaban sus dos registros de reparto */
    uint32_t movs;
};
/* mira si se puede (con pi_prepara ya hecho) y dice donde van las imagenes. No escribe nada */
int  pi_pun_prepara(const struct pi_acceso *a, const struct pi_estado *e, struct pi_puntero *p);
/* la forma de SOMA (0xAARRGGBB sin premultiplicar) en la imagen de 64x64 que pide la grafica (premultiplicada). 0 = cabe */
int  pi_pun_imagen(volatile uint32_t *d, const uint32_t *argb, int32_t ancho, int32_t alto);
void pi_pun_ensena(const struct pi_acceso *a, const struct pi_estado *e, struct pi_puntero *p, int cual, int32_t x, int32_t y);   /* cual < 0: la misma */
int  pi_pun_mueve(const struct pi_acceso *a, const struct pi_estado *e, struct pi_puntero *p, int32_t x, int32_t y);             /* 0 = hecho */
void pi_pun_quita(const struct pi_acceso *a, const struct pi_estado *e, struct pi_puntero *p);
/* lo ensena un momento (con la imagen 0, que tiene que ser transparente) y mira que el panel lo toma y no se queda sin datos */
int  pi_pun_prueba(const struct pi_acceso *a, const struct pi_estado *e, struct pi_puntero *p);
/* SOMA_1617_INTEL_PLANO: el plano 2, estirado por el escalador 2, encima de la pantalla. La imagen va en memoria normal (tres, para no
 * esperar), que la grafica ve a traves de su tabla a partir de PI_PLA_GGTT */
#define PI_PLA_GGTT   (64u * 1024u * 1024u)                            /* lejos de la memoria reservada, y dentro de la ventana de 256 MiB */
#define PI_PLA_TOPE   (30u * 1024u * 1024u)
struct pi_plano {
    int ok, puesto, cual;                                              /* cual: la ultima pedida */
    uint32_t bl_de, bl_a;                                              /* los bloques del bufer de la pantalla que se le dan: [de, a) */
    uint32_t hueco, paginas;                                           /* de una imagen a otra; paginas puestas en la tabla */
    uint32_t esc1[3]; int esc1_fuera;                                  /* el escalador 1, como lo dejo el firmware */
    uint32_t cuadros;
};
int  pi_pla_prepara(const struct pi_acceso *a, const struct pi_estado *e, struct pi_plano *p);      /* mira; no escribe */
int  pi_pla_tabla(const struct pi_acceso *a, struct pi_plano *p, uint32_t bytes, uint64_t (*pagina)(void *c, uint32_t i), void *c);   /* tres imagenes de bytes */
void pi_pla_suelta_tabla(const struct pi_acceso *a, struct pi_plano *p);
int  pi_pla_libre(const struct pi_acceso *a, const struct pi_estado *e, const struct pi_plano *p);  /* en cual se puede copiar */
int  pi_pla_ensena(const struct pi_acceso *a, const struct pi_estado *e, struct pi_plano *p, int cual, int32_t w, int32_t h, uint32_t paso, int32_t x, int32_t y, int32_t dw, int32_t dh);
void pi_pla_quita(const struct pi_acceso *a, const struct pi_estado *e, struct pi_plano *p);
void pi_pla_deja(const struct pi_acceso *a, const struct pi_estado *e, struct pi_plano *p);         /* y el escalador 1, como estaba */
int  pi_pla_prueba(const struct pi_acceso *a, const struct pi_estado *e, struct pi_plano *p);       /* con la imagen 0 de 16x16 ya copiada */
/* el aviso de la grafica de que el panel se ha quedado sin datos (FIFO underrun) */
void pi_hambre_vigila(const struct pi_acceso *a, const struct pi_estado *e);
int  pi_hambre(const struct pi_acceso *a, const struct pi_estado *e);  /* 1 = ha pasado desde la ultima vez que se pregunto */

int  pc_intel_activa(void);           /* 0 = ofrecido a fb.c (SOMA_1622: encendido en las de pi_probada; en las demas, apagado hasta que se pida); si no, por que no */
int  pc_intel_motivo(void);           /* lo que dijo pc_intel_activa o la ultima preparacion */
uint32_t pc_intel_texto(char *o, uint32_t cap);
const struct pi_acceso *pc_intel_acceso(void);   /* SOMA_1620_INTEL_MOTOR: 0 si la grafica no es de las conocidas */
void pc_cambio_prueba_async(void);    /* pantalla cambio prueba: 20 segundos con cambio de bufer, avisando al empezar y al acabar */
#endif
