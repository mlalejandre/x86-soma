/* SOMA_885_SIN_DESGARRO: la linea que barre la pantalla (grafica Intel), para volcar sin desgarro. Ver barrido.c */
#ifndef SOMA_BARRIDO_H
#define SOMA_BARRIDO_H
#include <stdint.h>
#include "medida_barrido.h"
struct barrido_info {
    int ok, tuberia;
    uint32_t activas, totales, linea_ns, cuadro_us;
    uint32_t esperas, vencidas, max_us; uint64_t esperado_us;
    uint32_t ultima_linea;                                 /* la que vio la ultima espera al decidir */
    const char *why;
};
int  barrido_init(uint32_t alto_pantalla);                 /* 0 = se puede usar */
int  barrido_reintenta(void);                              /* SOMA_904_LEER_BARRIDO: volver a probar si no se pudo; 0 = ya se puede usar */
uint32_t barrido_diag(char *o, uint32_t cap);              /* SOMA_904: los registros de las tuberias, en texto (pantalla barrido) */
const struct barrido_info *barrido_estado(void);
int  barrido_linea(void);                                  /* la linea actual (-1 sin barrido) */
uint32_t barrido_espera_fuera(int32_t y0, int32_t y1);     /* hasta que el barrido no este en [y0, y1); us esperados */
/* SOMA_903_MEDIR_VOLCADO: medir cada copia de la zona [y0, y1) (justo despues de barrido_espera_fuera y justo al acabar), y cada cuadro
 * nuevo del juego que ya esta en la pantalla. fb.c los llama mientras se juega; megadrive medir los lee. */
void barrido_copia_empieza(int32_t y0, int32_t y1);
void barrido_copia_acaba(void);
void barrido_cuadro_visto(void);                           /* el cuadro de la ultima copia acabada era uno nuevo del juego */
void barrido_medida_cero(void);
uint32_t barrido_espera_cruce(int32_t linea);             /* SOMA_905_ATAR_RETRAZADO: hasta que el barrido pase por esa linea; us */
void barrido_holgado(int si);                              /* SOMA_1618_SIN_GIRAR */
uint32_t barrido_panel_us(void);                           /* SOMA_905: un cuadro del panel (0 sin barrido) */
void barrido_medida_lee(struct barrido_medida *o);
extern const struct barrido_med_ops barrido_med_ops;
#endif
