/* SOMA_451_PARTITURAS: los signos de la musica (cabezas, claves, alteraciones, silencios, corchetes...) dibujados con contornos
 * vectoriales y antialiasing (src/fonts/vraster.h), a cualquier tamano. La unidad es el espacio del pentagrama (sp, en pixeles). */
#ifndef SOMA_PARTITURA_GLIFOS_H
#define SOMA_PARTITURA_GLIFOS_H
#include <stdint.h>

enum {
    PG_NEGRA, PG_BLANCA, PG_REDONDA, PG_CRUZ,                          /* cabezas (en el centro) */
    PG_SOL, PG_FA, PG_DO,                                               /* claves: el ancla es su linea (sol: 2a, fa: 4a, do: 3a) */
    PG_SOST, PG_BEMOL, PG_BECUADRO, PG_DOBLE_SOST, PG_DOBLE_BEMOL,      /* alteraciones (centradas en la nota) */
    PG_SIL_NEGRA, PG_SIL_CORCHEA, PG_SIL_SEMICORCHEA, PG_SIL_FUSA, PG_SIL_SEMIFUSA,   /* silencios (en la linea del centro) */
    PG_CORCHETE_ARRIBA, PG_CORCHETE_ABAJO,                              /* corchete de una plica (el ancla es la punta de la plica) */
    PG_CALDERON, PG_ACENTO, PG_PUNTO,
    PG_N
};
/* dibuja el signo g con su ancla en (x, y) (pixeles, y hacia abajo), con espacios de sp pixeles */
void pg_glifo(int g, int32_t x, int32_t y, int sp, uint32_t rgb);
void pg_glifo_a(int g, int32_t x, int32_t y, int sp, uint32_t rgb, int alfa);
int  pg_ancho(int g, int sp);                                           /* ancho en pixeles */
/* un poligono cualquiera (coordenadas en 1/16 px) y un trazo de grosor variable (x, y, medio grosor; en 1/16 px) */
void pg_poligono(const int32_t *xy, int n, uint32_t rgb);
void pg_trazo(const int32_t *xyw, int n, uint32_t rgb);
void pg_limpia(void);                                                   /* vacia la cache de signos */
#endif
