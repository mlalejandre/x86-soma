/* SOMA_1224_MAC_VENTANA: las ordenes de la ventana (src/core/mac_abi.h) sobre la maquina (mac_maq.h). Puro. */
#ifndef SOMA_MAC_MOTOR_H
#define SOMA_MAC_MOTOR_H
#include "mac_maq.h"
#include "ap_maq.h"
#include "lisa_maq.h"
#include "maq_adelanto.h"
#include "../core/mac_abi.h"
struct mac_motor { struct mac_maq m; struct ap_maq a; struct lisa_maq l; int ap; struct maq_ctl *c; uint8_t *img, *buf, *son; uint8_t sec[64 * 512], antes[16]; int pedido, pintada, usa; uint32_t p_u, p_lba, p_n, p_e, p_t, fuera; uint64_t firma; struct adelanto ade; };      /* p_t: los sectores que se han pedido de verdad (SOMA_1256) */
uint32_t mamo_ram(uint32_t modelo);                  /* 0: no existe */
int  mamo_enciende(struct mac_motor *o, struct maq_ctl *c, uint8_t *img, uint8_t *buf, uint8_t *son, uint8_t *ram, const struct mac_req *q, const uint8_t *rom);
void mamo_orden(struct mac_motor *o, uint32_t cmd);
#endif
