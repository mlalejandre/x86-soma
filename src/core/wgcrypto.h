/* SOMA_371_VPN: primitivas de WireGuard que faltaban: ChaCha20-Poly1305 (RFC 8439), BLAKE2s (RFC 7693), su HMAC y la KDF de Noise.
 * Puras y sin estado global (se prueban en el anfitrion contra OpenSSL y hashlib: tests/test_vpn_371.py). */
#ifndef SOMA_WGCRYPTO_H
#define SOMA_WGCRYPTO_H
#include <stdint.h>
#include <stddef.h>

void chacha20_xor(const uint8_t key[32], uint32_t contador, const uint8_t nonce[12], const uint8_t *in, uint8_t *out, size_t n);
void poly1305(uint8_t mac[16], const uint8_t *m, size_t n, const uint8_t key[32]);
void aead_sella(const uint8_t key[32], const uint8_t nonce[12], const uint8_t *ad, size_t adn, const uint8_t *in, size_t n, uint8_t *out, uint8_t tag[16]);
int  aead_abre(const uint8_t key[32], const uint8_t nonce[12], const uint8_t *ad, size_t adn, const uint8_t *in, size_t n, const uint8_t tag[16], uint8_t *out);   /* 0 = bien */

struct blake2s { uint32_t h[8], t[2], f; uint8_t b[64]; uint32_t c, outlen; };
void blake2s_ini(struct blake2s *s, uint32_t outlen, const uint8_t *key, uint32_t keylen);
void blake2s_mas(struct blake2s *s, const void *d, size_t n);
void blake2s_fin(struct blake2s *s, uint8_t *out);
void blake2s(uint8_t *out, uint32_t outlen, const uint8_t *key, uint32_t keylen, const void *in, size_t n);
void hmac_blake2s(const uint8_t *key, size_t klen, const void *in, size_t n, uint8_t out[32]);
/* KDF de WireGuard: t1, t2, t3 (los que no hagan falta, 0) */
void wg_kdf(const uint8_t ck[32], const uint8_t *in, size_t n, uint8_t *t1, uint8_t *t2, uint8_t *t3);
#endif
