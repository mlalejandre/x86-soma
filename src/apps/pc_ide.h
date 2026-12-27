/* SOMA_1220_PC_IDE: los puertos de los discos de SOMA PC, para los sistemas que no pasan por la BIOS (Windows, Linux, OS/2...): dos canales IDE (el disco
 * duro en 1F0h con la IRQ 14 y el lector de CD, ATAPI, en 170h con la 15) y la controladora de disquetes (3F0h, IRQ 6 y DMA 2). La BIOS sigue por su camino. */
#ifndef SOMA_PC_IDE_H
#define SOMA_PC_IDE_H
#include <stdint.h>
struct pc_maq;
struct pc_ide_c {
    uint8_t err, feat, cnt, sec, cl, ch, dev, st, ctl, ord;    /* la caja de registros, y la orden en curso */
    uint8_t fase, multi, irq, cd;                              /* cd: aqui hay un ATAPI */
    uint32_t lba, quedan, bloque, i, n, tope;                  /* quedan: sectores; bloque: hasta donde llega este DRQ, en bytes; i: por donde va; n: lo que hay en b */
    uint32_t cab[2], spt[2];                                   /* la geometria que ha dicho el programa */
    uint64_t t;                                                /* cuando acaba lo que esta haciendo (0: nada) */
    uint8_t pkt[12], clave, asc, ascq, veces; uint32_t cr;     /* ATAPI: el paquete, el ultimo error, y bytes por sector */
    uint8_t b[65536];
};
struct pc_fdc {
    uint8_t dor, rate, cmd[16], ci, cn, res[16], ri, rn, st0, cil[4], hds, sensa, irq, conf, param; uint8_t cambio[4], cil_p;
    uint8_t fase, ord, c, h, r, n, eot, d; uint32_t i, hay, base; int u, mt; uint64_t t;
    uint8_t b[36 * 512];
};
struct pc_ide { struct pc_ide_c k[2]; struct pc_fdc f; };
void pcid_reinicia(struct pc_maq *m);
int  pcid_in(struct pc_maq *m, uint32_t p, int n);              /* -1: no es suyo. n: bytes (el dato, de 1, 2 o 4) */
int  pcid_out(struct pc_maq *m, uint32_t p, uint32_t v, int n); /* 1: era suyo */
int  pcid_pasa(struct pc_maq *m);                               /* lo que toque ya. 1: espera un sector de fuera */
uint64_t pcid_proximo(const struct pc_maq *m);                  /* cuando hay que volver a mirar (0: nada pendiente) */
#endif
