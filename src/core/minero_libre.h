#ifndef SOMA_MINERO_LIBRE_H
#define SOMA_MINERO_LIBRE_H
/* SOMA_425_MINERO: lo libre de un volumen (NTFS, ext4, FAT y exFAT), para buscar por firmas solo ahi, como PhotoRec. Lo que esta
 * libre es donde quedan los archivos borrados; lo ocupado son los archivos que hay (que no hace falta rescatar asi). Se lee de su
 * mapa de ocupacion ($Bitmap, los mapas de bloques de cada grupo, la FAT, el mapa de exFAT), poco a poco. Solo lectura.
 * Prueba: tests/test_minero_425.py. */
#include <stdint.h>
#include "minero_core.h"

struct ml_mapa {
    struct mn_vol *v;
    uint64_t primer;                           /* sector del bit 0 (lo de antes, como la FAT, cuenta como ocupado) */
    uint32_t spb;                              /* sectores por bit (cluster o bloque) */
    uint64_t nbits;
    uint8_t *gd; uint32_t gd_n, resgdt;        /* ext4: los descriptores de grupo; bloques reservados para crecer */
    uint8_t *bits; uint64_t bits_ini; uint32_t bits_n;   /* lo cargado: 1 = ocupado */
};
int  ml_abre(struct ml_mapa *m, struct mn_vol *v);             /* v ya abierto con mn_abre; 0 o MN_E_* */
/* el siguiente tramo libre que empieza en sec o despues (sectores del volumen): 0 y *ini, *n; 1 si no hay mas; <0 error */
int  ml_siguiente(void *m, uint64_t sec, uint64_t *ini, uint64_t *n);
uint64_t ml_libres(struct ml_mapa *m);                          /* sectores libres (lo recorre entero) */
void ml_cierra(struct ml_mapa *m);
#endif
