/* SOMA_613_SMB: MD4 y MD5 (RFC 1320 y 1321) y HMAC-MD5 (RFC 2104): los pide NTLMv2, la autenticacion de las carpetas compartidas.
 * Solo para eso (son funciones rotas como resumen; NTLMv2 las usa dentro de HMAC). */
#ifndef SOMA_SMB_MD_H
#define SOMA_SMB_MD_H
#include <stdint.h>
#include <stddef.h>
void md4(const void *m, size_t n, uint8_t out[16]);
void md5(const void *m, size_t n, uint8_t out[16]);
void hmac_md5(const uint8_t *k, size_t kn, const void *m, size_t n, uint8_t out[16]);
#endif
