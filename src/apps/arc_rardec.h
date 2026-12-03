#ifndef SOMA_ARC_RARDEC_H
#define SOMA_ARC_RARDEC_H
/* SOMA_462_RAR: los descompresores de RAR por trozos, con el estado en una estructura plana (como arc_lzma.h): RAR 5.0 (y el de
 * RAR 7 con distancias largas) y RAR 2.9/3.x/4.x (LZ, PPMd y la cabecera de los filtros de la maquina virtual). La historia
 * (el diccionario) la lleva quien llama: buf[0..hist) = lo ultimo producido, lo nuevo va detras.
 *  - Un simbolo solo se descodifica si quedan al menos ARD_MARGEN bytes de entrada (o el bloque entero esta, o es el final):
 *    nunca hay que volver atras. El estado guarda el bit en el que se va del primer byte que no se ha gastado entero.
 *  - Los filtros (E8, E8E9, ARM, Delta, Itanium, RGB, audio) NO se aplican aqui: se anotan (struct ard_filtro, posicion dentro
 *    del archivo) y quien llama los aplica a la salida (la historia tiene que quedar sin filtrar).
 *  - Archivos "solidos": el estado sigue de un archivo al siguiente (ard_archivo).
 * Basado en el formato de RAR tal y como lo leen unrar (Alexander Roshal) y libarchive; codigo propio. */
#include <stdint.h>
#include "arc_ppmd.h"

#define ARD_TAM_NO 0xFFFFFFFFFFFFFFFFull
#define ARD_MARGEN5 4096u
#define ARD_MARGEN3 32768u
#define ARD_MAXCOPIA 4200u                 /* la coincidencia mas larga (RAR5: 4100) */
#define ARD_NFIL 64                        /* filtros anotados por llamada (quien llama los recoge) */

#define ARD_SIGUE   0
#define ARD_FIN     1
#define ARD_E_DATOS (-1)
#define ARD_E_CORTO (-2)
#define ARD_E_ESTADO (-3)

/* filtros (los mismos numeros para RAR5 y RAR3) */
#define ARD_F_DELTA 1
#define ARD_F_E8    2
#define ARD_F_E8E9  3
#define ARD_F_ARM   4
#define ARD_F_ITANIUM 5
#define ARD_F_RGB   6
#define ARD_F_AUDIO 7
#define ARD_F_RARO  8                      /* un programa de la maquina virtual que no es de los conocidos */
struct ard_filtro { uint64_t ini; uint32_t len, tipo, r0, r1; };

struct ard_tabla {                         /* Huffman "a lo RAR" */
    uint32_t maxnum, qbits;
    uint32_t len[16], pos[16];
    uint8_t  qlen[512];
    uint16_t qnum[512];
    uint16_t num[306];
};

struct ard5_est {
    uint32_t magic, fase, bit, v7, tablas_ok, ultimo, blk_bits, lastlen;
    int64_t  blk_ult;                      /* el ultimo byte del bloque, contado desde la entrada de esta llamada */
    uint64_t dic, total, fpos, tam;
    uint64_t olddist[4];
    struct ard_tabla ld, dd, ldd, rd;
};
#define ARD3_NPROG 1024
struct ard3_est {
    uint32_t magic, fase, bit, tablas_ok, bloque, esc, ppm_ok;
    uint32_t lastlen, prevlow, lowrep, lastfilter, nprog;
    uint64_t dic, total, fpos, tam;
    uint32_t olddist[4];
    uint8_t  oldtable[404];
    uint8_t  prog_tipo[ARD3_NPROG];
    uint32_t prog_len[ARD3_NPROG];
    struct ard_tabla ld, dd, ldd, rd;
    struct appm_est ppm;
};

/* RAR5: dic = tamano del diccionario; v7 = algoritmo de RAR 7 (80 codigos de distancia). tam = lo que mide el archivo */
int ard5_ini(struct ard5_est *e, uint64_t dic, int v7, uint64_t tam);
int ard3_ini(struct ard3_est *e, uint64_t dic, uint64_t tam);
/* el siguiente archivo de un bloque solido: sigue con la ventana, las tablas (y el modelo PPMd) */
void ard5_archivo(struct ard5_est *e, uint64_t tam);
void ard3_archivo(struct ard3_est *e, uint64_t tam);
/* buf[0..hist) historia, lo nuevo en buf[hist..cap); in[0..n), fin = no hay mas. fil/nfil: los filtros anotados (se anaden).
 * RAR3: monton/mtam = la memoria del modelo PPMd; si hace falta mas, *pide = los bytes y se vuelve sin gastar nada. */
int ard5_paso(struct ard5_est *e, uint8_t *buf, uint32_t hist, uint32_t cap, const uint8_t *in, uint32_t n, int fin,
              uint32_t *usados, uint32_t *hechos, struct ard_filtro *fil, uint32_t *nfil);
int ard3_paso(struct ard3_est *e, uint8_t *monton, uint32_t mtam, uint32_t *pide, uint8_t *buf, uint32_t hist, uint32_t cap,
              const uint8_t *in, uint32_t n, int fin, uint32_t *usados, uint32_t *hechos, struct ard_filtro *fil, uint32_t *nfil);
#endif
