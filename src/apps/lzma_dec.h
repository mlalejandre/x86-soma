/* SOMA_453_SRCFS_LZMA: descompresor LZMA (el de 7-Zip y xz, flujo "crudo": sin cabecera) para las fuentes del sistema (SRCFS v03).
 * En x86_64 corre en el servicio aislado zdec (ring 3); en aarch64, en el nucleo. Todo acceso va comprobado: con datos rotos
 * devuelve error y nunca escribe ni lee fuera de los buferes. Sin memoria dinamica: el que llama da el espacio de trabajo. */
#ifndef SOMA_LZMA_DEC_H
#define SOMA_LZMA_DEC_H
#include <stdint.h>

#define LZMA_LCLP_MAX   4                                      /* lc + lp (las probabilidades de los literales crecen con 0x300 << (lc+lp)) */
#define LZMA_TRABAJO    ((0x300u << LZMA_LCLP_MAX) * 2u + 4096u)   /* bytes de trabajo que hacen falta */

/* props = (pb * 5 + lp) * 9 + lc (el byte de propiedades de LZMA). Descomprime exactamente `tam` bytes en `out` (que hace de diccionario:
 * ninguna distancia puede ir mas atras del principio). Devuelve `tam` si todo cuadra, o <0: -1 parametros, -2 datos corruptos,
 * -3 faltan datos de entrada. Lo que venga detras (la marca de fin, si la hay) no se lee. */
int64_t lzma_descomprime(const uint8_t *in, uint32_t n, uint32_t props, uint8_t *out, uint32_t tam, void *trabajo, uint32_t trabajo_tam);
#endif
