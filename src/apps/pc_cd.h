/* SOMA_1219_PC_CD: el lector de CD-ROM de SOMA PC por el lado de DOS: lo que hace MSCDEX (INT 2Fh, AH=15h), el controlador del lector, los archivos del disco
 * (ISO 9660), que DOS ve por el mismo redirector que S: (pc_red.c), y la musica del CD (pistas de audio) mezclada con la tarjeta de sonido. */
#ifndef SOMA_PC_CD_H
#define SOMA_PC_CD_H
#include "pc_maq.h"
#include "../core/pc_red_abi.h"
#define PCD_CACHE 24
#define PCD_CRUDOS 27                         /* sectores de audio que se piden de una vez: 0,36 s */
struct pc_cd {
    void *ctx; int (*pide)(void *ctx, struct pcr_op *o, uint8_t *d);      /* sincrono, como los archivos de S: (0: no hay lector) */
    uint8_t veces;                            /* SOMA_1220_PC_IDE: cuantas veces han cambiado el disco */
    int hay, cambiado, letra, mira;           /* hay: disco puesto; mira: hay que leer su tabla en cuanto la ventana escuche (al encender, aun no); letra: la unidad (0 = A:), -1 sin instalar */
    struct pcr_toc toc;
    uint32_t cab;                             /* seg:desp de la cabecera de dispositivo, en S.COM */
    /* audio */
    int suena, pausa; uint32_t ini, fin, pos, sub, fase;      /* sectores; sub: pareja dentro del sector (0 a 587); fase: 44100 frente a PCS_HZ */
    uint8_t canal[8];
    int16_t ult[2]; uint32_t a_lba, a_n; uint8_t a[PCD_CRUDOS * 2352u];
    /* datos */
    struct { uint32_t lba, uso; uint8_t d[2048]; } c[PCD_CACHE]; uint32_t uso;
    char u_ruta[PCR_RUTA]; uint32_t u_lba, u_tam; struct pcr_ent u_e;     /* el ultimo buscado */
    struct pcr_op o; uint8_t d[PCR_MAX];
};
void pcd_disco(struct pc_cd *d, int hay);                       /* lo han metido o sacado: lee la tabla de pistas */
int  pcd_archivo(struct pc_cd *d, struct pcr_op *o, uint8_t *b);  /* ATTR, LISTA, LEE y SITIO, como pc_comparte.c; lo que escribe, -19 */
int  pcd_etiqueta(struct pc_cd *d, uint8_t *t);                 /* el nombre del disco, 11 letras. 0 si lo hay */
int  pcd_int2f(struct pc_cd *d, struct pc_maq *m);              /* AH = 15h: 0 hecho, >0 error, -1 no es para el */
void pcd_mezcla(struct pc_cd *d, int32_t *i, int32_t *r);       /* una muestra de su musica, a PCS_HZ */
void pcd_reinicia(struct pc_cd *d);
/* SOMA_1220_PC_IDE: para el lector por sus puertos (pc_ide.c) */
int  pcd_sectores(struct pc_cd *d, uint32_t lba, uint32_t n, uint8_t *b, int crudo);     /* hasta 27. 0 bien */
int  pcd_toca(struct pc_cd *d, uint32_t ini, uint32_t fin);                             /* 0: ahi no hay musica */
uint32_t pcd_pista(const struct pc_cd *d, uint32_t lba);
#endif
