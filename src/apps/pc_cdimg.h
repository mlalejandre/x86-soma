/* SOMA_1219_PC_CD: la imagen de CD que hay en el lector de SOMA PC, por el lado de SOMA: .iso, .cue (con sus .bin o .wav) o un .bin suelto. */
#ifndef SOMA_PC_CDIMG_H
#define SOMA_PC_CDIMG_H
#include <stdint.h>
#include "../core/pc_red_abi.h"
int  pci_abre(const char *ruta, const char **error);      /* 0 bien; si no, error dice por que */
void pci_cierra(void);
uint32_t pci_sectores(void);                              /* 0: no hay disco */
int  pci_audio(void);                                     /* cuantas pistas de musica lleva */
void pci_atiende(struct pcr_op *o, uint8_t *d);           /* PCR_CD_* */
#endif
