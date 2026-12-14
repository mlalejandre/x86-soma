/* SOMA_800_ESCRITORIO_MEDIR: medir el escritorio mientras se usa (orden: escritorio medir), como megadrive medir para Consolas.
 * El escritorio es un hilo cooperativo del nucleo 0: mientras pinta una ventana, nada mas avanza en ese nucleo. Para saber que
 * ventana lo frena se apunta:
 *   - cada vuelta del bucle del escritorio: lo que trabajo (sin lo que durmio);
 *   - cada vez que se pinta el cuerpo de una ventana (todas pasan por her_render_app_body): de que aplicacion y cuanto tardo;
 *   - las recomposiciones enteras y los volcados a la pantalla (fb_present).
 * Parte pura: se prueba en el anfitrion (tests/test_esc_medida_800.c). */
#ifndef SOMA_ESC_MEDIDA_H
#define SOMA_ESC_MEDIDA_H
#include <stdint.h>
#include "medidas.h"

#define ESC_APPS 64

struct esc_coste { uint32_t n, max_us; uint64_t suma_us; };

struct esc_med {
    int activa;
    uint64_t t0_us;                                      /* cuando empezo */
    struct med_hist trabajo;                             /* ms trabajando en cada vuelta del escritorio */
    struct esc_coste vuelta;                             /* lo mismo, en us (media y peor exactas) */
    struct esc_coste app[ESC_APPS];                      /* pintar el cuerpo de la ventana de cada aplicacion */
    struct esc_coste recomp;                             /* recomponer el escritorio entero */
    struct esc_coste volcado;                            /* fb_present */
    uint64_t volcado_px;                                 /* puntos volcados a la pantalla */
    uint32_t lat_completos, lat_barra, lat_al_dia;       /* SOMA_801_LATIDO_JUSTO: latidos completos, solo de la barra, y veces que la
                                                          * ventana de arriba se pinto sola y el latido no tuvo que volver a pintarla */
};

void escm_reinicia(struct esc_med *m, uint64_t ahora_us);
void escm_vuelta(struct esc_med *m, uint32_t trabajo_us);
void escm_pinta(struct esc_med *m, int app, uint32_t us);
void escm_recompone(struct esc_med *m, uint32_t us);
void escm_volcado(struct esc_med *m, uint32_t us, uint64_t px);
/* el informe; nombre(app) da el nombre de cada aplicacion. Devuelve la longitud */
uint32_t escm_informe(const struct esc_med *m, uint64_t ahora_us, const char *(*nombre)(int), char *o, uint32_t cap);
#endif
