/* SOMA_1627_INTEL_PANEL: preguntar al panel del portatil que sabe hacer. Ver pc_intel_panel.c */
#ifndef SOMA_PC_INTEL_PANEL_H
#define SOMA_PC_INTEL_PANEL_H
#include <stdint.h>
#include "pc_intel.h"
enum { PN_SIN_PANEL = -30, PN_OCUPADO = -31, PN_NO_CONTESTA = -32, PN_DICE_NO = -33 };
/* n (1 a 16) octetos desde dir de la memoria del panel. 0 = leidos */
int pn_lee(const struct pi_acceso *a, uint32_t dir, uint8_t *o, uint32_t n);
const char *pn_motivo(int r);
uint32_t pn_texto(const struct pi_acceso *a, char *o, uint32_t cap);   /* pantalla panel */
#endif
