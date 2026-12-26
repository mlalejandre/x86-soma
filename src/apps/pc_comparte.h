/* SOMA_1205_PC_COMPARTIDA: la carpeta de SOMA que DOS ve como la unidad S:, en vivo (src/core/pc_red_abi.h) */
#ifndef SOMA_PC_COMPARTE_H
#define SOMA_PC_COMPARTE_H
#include "../core/pc_red_abi.h"
#define PCS_CARPETA "/usuario/SOMA PC/Compartida"
void pcs_atiende(struct pcr_op *o, uint8_t *datos);      /* datos: PCR_MAX bytes */
void pcs_alias(const char *nombre, uint8_t *e);          /* el nombre de 8.3 con el que lo ve DOS */
#endif
