/* SOMA_885_SIN_DESGARRO: la linea que barre la pantalla (grafica Intel), para volcar sin desgarro. Ver barrido.c */
#ifndef SOMA_BARRIDO_H
#define SOMA_BARRIDO_H
#include <stdint.h>
struct barrido_info {
    int ok, tuberia;
    uint32_t activas, totales, linea_ns, cuadro_us;
    uint32_t esperas, vencidas, max_us; uint64_t esperado_us;
    uint32_t ultima_linea;                                 /* la que vio la ultima espera al decidir */
    const char *why;
};
int  barrido_init(uint32_t alto_pantalla);                 /* 0 = se puede usar */
const struct barrido_info *barrido_estado(void);
int  barrido_linea(void);                                  /* la linea actual (-1 sin barrido) */
uint32_t barrido_espera_fuera(int32_t y0, int32_t y1);     /* hasta que el barrido no este en [y0, y1); us esperados */
#endif
