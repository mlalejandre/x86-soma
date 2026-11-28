/* SOMA_370_SSH: firmas Ed25519 (RFC 8032) para SSH: verificar la clave del servidor (ssh-ed25519) y firmar con la clave de SOMA
 * para entrar sin contrasena. Basado en TweetNaCl (Bernstein, van Gastel, Janssen, Lange, Schwabe, Smetsers; dominio publico).
 * Sin estado; memoria con kmalloc (la pone cada entorno). Pruebas: tests/test_ssh_370.c (vectores del RFC y contra OpenSSL). */
#ifndef SOMA_ED25519_H
#define SOMA_ED25519_H
#include <stdint.h>
#include <stddef.h>
void ed25519_publica(const uint8_t semilla[32], uint8_t pub[32]);
/* 0 = bien, -1 sin memoria */
int  ed25519_firma(const uint8_t semilla[32], const uint8_t *m, size_t n, uint8_t firma[64]);
/* 1 si la firma es buena */
int  ed25519_verifica(const uint8_t pub[32], const uint8_t *m, size_t n, const uint8_t firma[64]);
#endif
