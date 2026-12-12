/* SOMA_710_GBA: lo que comparten gba.c, gba_ppu.c y gba_bios.c (no es para fuera) */
#ifndef SOMA_GBA_INT_H
#define SOMA_GBA_INT_H
#include "gba.h"
void gba_irq(struct gba *g, int bit);
void gba_irq_mira(struct gba *g);
void gba_dma_momento(struct gba *g, int cuando);
void gba_ppu_fin_linea(struct gba *g);                 /* los puntos de referencia afines avanzan una linea */
const uint8_t *gba_bios_propia(void);
int  gba_swi(void *ctx, struct arm7 *c, uint32_t n);
#endif
