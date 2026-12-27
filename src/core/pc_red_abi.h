/* SOMA_1205_PC_COMPARTIDA: lo que la maquina de SOMA PC le pide a la ventana sobre la carpeta compartida (la unidad S: de DOS). La ruta es la de
 * DOS, desde la raiz de S:, en la pagina 437 y en mayusculas ("\JUEGOS\MONKEY.EXE"; "" es la raiz). La ventana solo trabaja dentro de
 * esa carpeta: cada trozo de la ruta tiene que ser un nombre de 8.3 (src/apps/pc_comparte.c). */
#ifndef SOMA_PC_RED_ABI_H
#define SOMA_PC_RED_ABI_H
#include <stdint.h>
enum { PCR_ATTR = 1, PCR_LISTA, PCR_LEE, PCR_ESCRIBE, PCR_CREA, PCR_BORRA, PCR_RENOMBRA, PCR_MKDIR, PCR_RMDIR, PCR_SITIO, PCR_FECHA,
       /* SOMA_1219_PC_CD: el lector de CD. off: sector; n: cuantos. res: los bytes que van en los datos */
       PCR_CD_TOC = 32, PCR_CD_LEE, PCR_CD_CRUDO };      /* struct pcr_toc; sectores de 2048; de 2352, tal cual (audio) */
#define PCR_RUTA  128
#define PCR_DATOS 1024u                    /* los datos, detras de struct pcr_op */
#define PCR_MAX   (65536u - PCR_DATOS)
struct pcr_ent { uint8_t nombre[11], attr; uint16_t hora, fecha; uint32_t tam; };   /* 20 bytes */
#define PCR_ENTS  (PCR_MAX / sizeof(struct pcr_ent))
struct pcr_toc { uint32_t n, fin; struct { uint32_t lba; uint8_t num, audio, nada[2]; } p[99]; };
struct pcr_op {
    uint32_t op, off, n;                   /* LISTA: off, desde que entrada. ESCRIBE con n = 0: el archivo pasa a medir off */
    int32_t  res;                          /* error de DOS en negativo (-2, -3, -5, -18...); LEE, ESCRIBE: bytes; LISTA: entradas */
    uint32_t mas;                          /* LISTA: 1 si quedan. SITIO: KB libres */
    struct pcr_ent e;                      /* ATTR: como esta. CREA, FECHA: hora y fecha */
    uint32_t total;                        /* SITIO: KB en total */
    char ruta[PCR_RUTA], a[PCR_RUTA];
};
#endif
