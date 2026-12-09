#ifndef SOMA_PROGMOD_H
#define SOMA_PROGMOD_H
/* SOMA_643_PROGRAMAS_MODULO: lo grande que viene en el modulo de arranque programas.mod (ver progmod.c). */
#include <stdint.h>
int progmod_busca(const char *nombre, const uint8_t **ini, uint32_t *largo);   /* 0 = esta y su huella es la buena */
const uint8_t *progmod_ini(const char *nombre);                                   /* 0 si no esta */
const uint8_t *progmod_fin(const char *nombre);
#endif
