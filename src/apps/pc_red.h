/* SOMA_1205_PC_COMPARTIDA: la unidad S: por el lado de DOS: el redirector de red (INT 2Fh, AH=11h), la interfaz con la que DOS habla con las
 * redes y con MSCDEX. Dentro de la maquina solo hay un programa residente de menos de 200 bytes (S.COM, tests/asm/pc_s_1205.asm) que pasa las
 * llamadas a la BIOS de SOMA PC; todo lo demas esta aqui. Los archivos se piden fuera (archivo, sincrono). */
#ifndef SOMA_PC_RED_H
#define SOMA_PC_RED_H
#include "pc_maq.h"
#include "../core/pc_red_abi.h"
#define PCN_ASAS 60
#define PCN_LISTAS 6
struct pc_cd;
struct pc_red {
    struct pc_cd *cd; int en_cd;                      /* SOMA_1219_PC_CD: el lector; en_cd: la llamada en curso es para el */
    int puesta, unidad;                               /* S.COM esta residente, y en que letra (0 = A:; -1, sin carpeta compartida) */
    int gancho, veces; uint32_t pet;                  /* SOMA_1261_UNIDADES: la BIOS se ha enganchado; cuantas veces se ha intentado; la peticion al controlador del CD */
    uint32_t sda;                                     /* el area de datos de DOS (lineal) */
    char asa[PCN_ASAS][PCR_RUTA];                     /* archivos abiertos: su ruta */
    struct { char ruta[PCR_RUTA]; uint32_t n, uso; uint16_t id; struct pcr_ent e[PCR_ENTS]; } l[PCN_LISTAS];
    uint32_t uso; uint16_t id;
    struct pcr_op o; uint8_t d[PCR_MAX];
    void *ctx;
    int (*archivo)(void *ctx, struct pcr_op *o, uint8_t *d);   /* 0 hecho (con o->res); -1: no hay carpeta compartida */
};
void pcn_reinicia(struct pc_red *r);
void pcn_vigila(struct pc_red *r, struct pc_maq *m);        /* con cada tic del reloj: D: y S:, en cuanto hay un interprete de ordenes */
int  pcn_servicio(struct pc_red *r, struct pc_maq *m, uint8_t n);   /* 80h: INT 2Fh/11h; 81h: S.COM se instala; 82h: ya lo esta?; FFh: la maquina se reinicia */
#endif
