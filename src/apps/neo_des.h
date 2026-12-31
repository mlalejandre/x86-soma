/* SOMA_1434_NEOGEO_DESMONTADO: ver neo_des.c */
#ifndef SOMA_NEO_DES_H
#define SOMA_NEO_DES_H
#include "deco_int.h"
#include "neo_proy.h"
/* monta una carpeta del Deconstructor (de un juego de Neo Geo) y deja en salida/ lo mismo que neo_proy_monta. 0 bien o DECO_E_* */
int neo_des_monta(const struct deco_es *es, int con_chips, struct deco_res *r, char *err, uint32_t cap);
/* en neo_proy.c: un archivo por chip, de un .neo ya montado (el programa como va en los .neo) */
int neo_proy_chips(const struct deco_es *es, uint8_t *neo, uint32_t p, uint32_t s, uint32_t m, uint32_t v1, uint32_t v2, uint32_t c, uint32_t ngh, struct deco_res *r, char *err, uint32_t cap);
#endif
