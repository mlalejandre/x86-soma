/* SOMA_1203_PC_VENTANA: el motor de SOMA PC: atiende las ordenes de la ventana (src/core/pc_abi.h) sobre la maquina (pc_maq.h). Puro.
 * Lo usan el proceso aislado (src/user/pcsvc.c) y, en AArch64, la ventana directamente. */
#ifndef SOMA_PC_MOTOR_H
#define SOMA_PC_MOTOR_H
#include "pc_maq.h"
#include "pc_red.h"
#include "pc_cd.h"
#include "maq_adelanto.h"
#include "../core/pc_abi.h"
struct pc_motor {
    struct pc_maq m;
    struct pc_cd cd;                                 /* SOMA_1219_PC_CD */
    struct pc_red red;                               /* SOMA_1205_PC_COMPARTIDA: la unidad S: */
    int (*archivo)(void *ctx, struct pcr_op *o, uint8_t *d);
    struct pc_ctl *c; uint8_t *img, *buf, *son;
    int pedido; uint32_t p_u, p_lba, p_n, p_e, p_t; struct adelanto ade; uint32_t cd_lba, cd_n, cd_sigue; uint8_t cd_b[16 * 2048];       /* p_t: los que se han pedido de verdad (SOMA_1256); el sector que se ha pedido fuera */
    int32_t ex, ey;                                  /* lo empujado que ya se le ha dado */
    uint8_t antes[32];                               /* las teclas que habia apretadas */
    uint8_t rep_c; uint64_t rep_t;                   /* la que se repite, y cuando toca */
    uint64_t firma; int pintada, nueva;              /* nueva: pintada y aun sin entregar */
};
uint32_t pcmo_ram(uint32_t perfil);                  /* bytes de memoria de ese perfil (0: no existe o no esta listo) */
/* 0 bien; -1 el perfil no vale */
int  pcmo_enciende(struct pc_motor *o, struct pc_ctl *c, uint8_t *img, uint8_t *buf, uint8_t *son, uint8_t *ram, uint32_t ram_n, const struct pc_req *q,
                   int (*archivo)(void *ctx, struct pcr_op *o, uint8_t *d));    /* archivo: las peticiones de S: (se llama con ctx = 0) */
void pcmo_orden(struct pc_motor *o, uint32_t cmd);
#endif
