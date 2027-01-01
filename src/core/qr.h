#ifndef SOMA_QR_H
#define SOMA_QR_H
/* SOMA_1634_QR_PANICO: codigos QR (ISO/IEC 18004), modo octeto, correccion L, versiones 1 a 20 (hasta 858 octetos). Sin memoria dinamica,
 * sin llamar a nada y con toda su memoria estatica: se usa en mitad de un panico. */
#include <stdint.h>
#define QR_LADO_MAX 97
/* codifica n octetos. Devuelve el lado en modulos (21 a 97) o 0 si no caben */
int qr_codifica(const uint8_t *d, uint32_t n);
/* 1 = modulo negro (del ultimo codificado) */
int qr_modulo(int x, int y);
#endif
