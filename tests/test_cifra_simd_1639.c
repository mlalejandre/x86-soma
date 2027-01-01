/* SOMA_1639_CIFRADO_AGIL: ChaCha20 con SSE2 y AVX2 (cifra_simd.c) da lo mismo que los bucles de wgcrypto.c: todas las longitudes de 0 a 1600, desde cualquier sitio, sobre si mismo y con
 * el contador dando la vuelta; y el ejemplo de la RFC 8439. La suma CRC32C de ext4 con la instruccion, lo mismo que bit a bit. Con "banco", los tiempos. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "soma_test.h"
#include "../src/core/wgcrypto.h"
#include "../src/core/ext4.h"
static uint64_t sem = 1639; static uint32_t az(void) { sem ^= sem << 13; sem ^= sem >> 7; sem ^= sem << 17; return (uint32_t)(sem >> 16); }
static int dejan; static int puede(void) { return dejan; }
static int usados; static size_t (*real)(const uint32_t[16], const uint8_t *, uint8_t *, size_t);
static size_t espia(const uint32_t s[16], const uint8_t *in, uint8_t *out, size_t n) { usados++; return real(s, in, out, n); }
static uint32_t bit_a_bit(uint32_t c, const uint8_t *b, size_t n) { while (n--) { c ^= *b++; for (int k = 0; k < 8; k++) c = c & 1 ? c >> 1 ^ 0x82F63B78u : c >> 1; } return c; }
int main(int argc, char **argv)
{
    static uint8_t a[4096], b[4096], d[4096], e[4096]; uint8_t k[32], n[12];
    int hay2 = __builtin_cpu_supports("avx2") != 0;
    for (size_t i = 0; i < sizeof a; i++) a[i] = (uint8_t)az();
    for (int v = 0; v <= hay2; v++) {
        int mal = 0;
        for (size_t l = 0; l <= 1600; l++) {
            for (int i = 0; i < 32; i++) k[i] = (uint8_t)az();
            for (int i = 0; i < 12; i++) n[i] = (uint8_t)az();
            uint32_t c = l % 3 ? az() : 0xFFFFFFFFu - az() % 20; size_t x = az() % 33, y = az() % 33;
            memset(b, 0x5A, sizeof b); memset(d, 0x5A, sizeof d);
            chacha_bloques = 0; chacha20_xor(k, c, n, a + x, b + y, l);
            chacha_simd_pon(v, 0); real = chacha_bloques; chacha_bloques = espia; chacha20_xor(k, c, n, a + x, d + y, l);
            mal += memcmp(b, d, sizeof b) != 0;
            memcpy(e, a, sizeof e); chacha20_xor(k, c, n, e + x, e + x, l); mal += memcmp(e + x, b + y, l) != 0;       /* sobre si mismo */
        }
        CHECK_EQ_INT(mal, 0);
    }
    CHECK(usados > 1000);
    /* RFC 8439, 2.4.2 */
    for (int i = 0; i < 32; i++) k[i] = (uint8_t)i;
    memset(n, 0, sizeof n); n[7] = 0x4a; memset(a, 0, 512); chacha20_xor(k, 1, n, a, b, 512);
    static const uint8_t r[16] = { 0x22, 0x4f, 0x51, 0xf3, 0x40, 0x1b, 0xd9, 0xe1, 0x2f, 0xde, 0x27, 0x6f, 0xb8, 0x63, 0x1d, 0xed }; CHECK(!memcmp(b, r, 16));
    /* dentro de un proceso no se usa */
    chacha_simd_pon(hay2, puede); real = chacha_bloques; chacha_bloques = espia; usados = 0; dejan = 0; chacha20_xor(k, 1, n, a, d, 512); CHECK(usados == 0 && !memcmp(b, d, 512)); dejan = 1; chacha20_xor(k, 1, n, a, d, 512); CHECK(usados == 1 && !memcmp(b, d, 512));
    /* ext4 */
    CHECK(~ext4_crc32c(0xFFFFFFFFu, "123456789", 9) == 0xE3069283u); int mal = 0;
    for (uint32_t l = 0; l < 700; l++) { uint32_t c = az(), x = az() % 17; mal += ext4_crc32c(c, d + x, l) != bit_a_bit(c, d + x, l); }
    CHECK_EQ_INT(mal, 0);
    if (argc > 1 && !strcmp(argv[1], "banco")) for (int v = -1; v <= hay2; v++) {
        if (v < 0) chacha_bloques = 0; else chacha_simd_pon(v, 0);
        uint8_t t[16]; struct timespec x, y; clock_gettime(CLOCK_MONOTONIC, &x); for (int i = 0; i < 40000; i++) aead_sella(k, n, a, 0, a, 1420, b, t); clock_gettime(CLOCK_MONOTONIC, &y);
        printf("  paquete de VPN (1420 octetos) %s: %.0f MB/s\n", v < 0 ? "bucles" : v ? "AVX2" : "SSE2", 40000 * 1420 / 1e6 / ((double)(y.tv_sec - x.tv_sec) + (double)(y.tv_nsec - x.tv_nsec) / 1e9));
    }
    if (argc > 1) { static uint8_t g[1 << 20]; struct timespec x, y; clock_gettime(CLOCK_MONOTONIC, &x); uint32_t c = 0; for (int i = 0; i < 200; i++) c = ext4_crc32c(c, g, sizeof g); clock_gettime(CLOCK_MONOTONIC, &y); printf("  CRC32C: %.0f MB/s (%08x)\n", 209.7 / ((double)(y.tv_sec - x.tv_sec) + (double)(y.tv_nsec - x.tv_nsec) / 1e9), c); }
    TEST_MAIN_END("cifra_simd_1639");
}
