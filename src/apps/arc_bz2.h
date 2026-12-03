#ifndef SOMA_ARC_BZ2_H
#define SOMA_ARC_BZ2_H
/* SOMA_461_FORMATOS: bzip2 por bloques. Cada llamada descomprime los bloques ENTEROS que haya en la entrada (un bloque comprimido
 * ocupa como mucho ~1 MiB: hay que dar al menos ABZ_MIN_IN bytes salvo al final) y comprueba sus CRC; el estado (posicion del bit,
 * nivel, CRC combinado) es pequeno y plano, para viajar al servicio aislado zdec. Varios flujos seguidos (pbzip2) tambien. Si un
 * bloque no cabe en la salida, no se toca nada y e->necesita dice cuanto sitio hace falta. Todo acceso va comprobado. */
#include <stdint.h>

#define ABZ_MAGIC   0x325A4241u
#define ABZ_MIN_IN  (1200u * 1024u)
#define ABZ_TRABAJO (900000u * 5u + 65536u)     /* bytes de trabajo */
#define ABZ_SIGUE   0
#define ABZ_FIN     1
#define ABZ_E_DATOS (-1)
#define ABZ_E_CORTO (-2)
#define ABZ_E_ESTADO (-3)
#define ABZ_E_CRC   (-4)

struct abz_est { uint32_t magic, fase, nivel, bit, crc_comb, necesita, bloques, pad; };
void abz_ini(struct abz_est *e);
int  abz_paso(struct abz_est *e, const uint8_t *in, uint32_t n, int fin, uint8_t *out, uint32_t cap, void *trabajo, uint32_t trabajo_tam,
              uint32_t *usados, uint32_t *hechos);
uint32_t abz_crc(uint32_t crc, const uint8_t *p, uint32_t n);   /* el CRC de bzip2 (MSB primero); empieza con 0xFFFFFFFF, se niega al final */
#endif
