/* SOMA_1002_CIFRADO: AES-128-GCM por el procesador (src/user/web_aes.c) y por software (src/core/tlscrypto.c): lo mismo, octeto a octeto. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <time.h>
#include "tlscrypto.h"
extern int (*tls_gcm_hw)(int, const uint8_t *, const uint8_t *, const uint8_t *, size_t, const uint8_t *, size_t, uint8_t *, uint8_t *);
int web_aes_pon(void);
static uint32_t s = 1; static uint32_t r(void) { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
static double seg(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (double)t.tv_sec + (double)t.tv_nsec / 1e9; }
int main(void)
{
    static uint8_t in[17000], a[17000], b[17000], c[17000], ad[64]; uint8_t k[16], iv[12], ta[16], tb[16]; int mal = 0;
    if (!web_aes_pon()) { puts("test_gcm_hw_1002: este procesador no tiene AES-NI y PCLMUL: nada que comparar"); return 0; }
    int (*hw)(int, const uint8_t *, const uint8_t *, const uint8_t *, size_t, const uint8_t *, size_t, uint8_t *, uint8_t *) = tls_gcm_hw;
    /* caso 4 de la especificacion de GCM (McGrew y Viega) */
    { static const uint8_t K[16] = { 0xfe,0xff,0xe9,0x92,0x86,0x65,0x73,0x1c,0x6d,0x6a,0x8f,0x94,0x67,0x30,0x83,0x08 }, I[12] = { 0xca,0xfe,0xba,0xbe,0xfa,0xce,0xdb,0xad,0xde,0xca,0xf8,0x88 },
        P[60] = { 0xd9,0x31,0x32,0x25,0xf8,0x84,0x06,0xe5,0xa5,0x59,0x09,0xc5,0xaf,0xf5,0x26,0x9a,0x86,0xa7,0xa9,0x53,0x15,0x34,0xf7,0xda,0x2e,0x4c,0x30,0x3d,0x8a,0x31,0x8a,0x72,0x1c,0x3c,0x0c,0x95,0x95,0x68,0x09,0x53,0x2f,0xcf,0x0e,0x24,0x49,0xa6,0xb5,0x25,0xb1,0x6a,0xed,0xf5,0xaa,0x0d,0xe6,0x57,0xba,0x63,0x7b,0x39 },
        A[20] = { 0xfe,0xed,0xfa,0xce,0xde,0xad,0xbe,0xef,0xfe,0xed,0xfa,0xce,0xde,0xad,0xbe,0xef,0xab,0xad,0xda,0xd2 }, T[16] = { 0x5b,0xc9,0x4f,0xbc,0x32,0x21,0xa5,0xdb,0x94,0xfa,0xe9,0x5a,0xe7,0x12,0x1a,0x47 };
      gcm128_seal(K, I, A, 20, P, 60, a, ta); if (memcmp(ta, T, 16)) { mal++; puts("MAL caso 4"); } }
    for (int i = 0; i < 4000; i++) {
        size_t n = i < 400 ? (size_t)i : r() % (i % 20 ? 700 : 16641), al = r() % 40; for (int j = 0; j < 16; j++) k[j] = (uint8_t)r();
        for (int j = 0; j < 12; j++) iv[j] = (uint8_t)r();
        for (size_t j = 0; j < n; j++) in[j] = (uint8_t)r();
        for (size_t j = 0; j < al; j++) ad[j] = (uint8_t)r();
        memset(a, 7, sizeof a); memset(b, 7, sizeof b); tls_gcm_hw = 0; gcm128_seal(k, iv, ad, al, in, n, a, ta); tls_gcm_hw = hw; gcm128_seal(k, iv, ad, al, in, n, b, tb);
        if (memcmp(a, b, sizeof a) || memcmp(ta, tb, 16)) { mal++; printf("MAL cifrar n=%zu\n", n); }
        if (gcm128_open(k, iv, ad, al, a, n, ta, c) || memcmp(c, in, n)) { mal++; printf("MAL abrir n=%zu\n", n); }
        memcpy(c, in, n); gcm128_seal(k, iv, ad, al, c, n, c, tb); if (memcmp(c, a, n) || memcmp(ta, tb, 16)) { mal++; puts("MAL en el sitio"); }
        ta[r() & 15] ^= (uint8_t)(1u << (r() & 7)); memset(c, 9, 32); if (!gcm128_open(k, iv, ad, al, a, n, ta, c) || c[0] != 9) { mal++; puts("MAL: admite una huella falsa"); }
    }
    double t0 = seg(); int v = 0; for (; seg() - t0 < 0.2; v++) gcm128_open(k, iv, ad, 5, a, 16384, ta, c), gcm128_seal(k, iv, ad, 5, in, 16384, b, tb);
    printf("test_gcm_hw_1002: %d mal; %d MB/s\n", mal, (int)(v * 16384.0 / 1e6 / (seg() - t0))); return mal != 0;
}
