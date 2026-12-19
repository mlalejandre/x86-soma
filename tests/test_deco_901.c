/* SOMA_901_DECO_IPS: el parche IPS del mod. Se hace el parche entre dos ROM y se aplica: tiene que dar la segunda, byte a byte, con
 * cambios sueltos, trozos largos (mas de 65535 bytes), trozos de un mismo byte repetido, un cambio justo en $454F46 (que no puede
 * ser el principio de un trozo: se leeria como "EOF"), una ROM mas larga y una mas corta. Y que el formato es el de siempre
 * (empieza por PATCH y acaba en EOF). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "soma_test.h"
#include "deco.h"

void *deco_alloc(uint32_t n) { return malloc(n ? n : 1); }
void  deco_free(void *p) { free(p); }

static uint32_t sem = 1;
static uint32_t azar(void) { sem = sem * 1103515245u + 12345u; return sem >> 8; }
static int prueba(const char *que, const uint8_t *a, uint32_t na, const uint8_t *b, uint32_t nb)
{
    uint32_t cap = nb + nb / 4 + 65536; uint8_t *p = malloc(cap), *c = malloc(nb + 65536);
    int k = deco_ips_hace(a, na, b, nb, p, cap);
    int ok = k >= 8 && !memcmp(p, "PATCH", 5) && !memcmp(p + k - (nb < na ? 6 : 3), "EOF", 3);
    int m = ok ? deco_ips_aplica(a, na, p, (uint32_t)k, c, nb + 65536) : -1;
    ok = ok && m == (int)nb && !memcmp(c, b, nb);
    /* y ningun trozo empieza en $454F46 */
    for (uint32_t i = 5; ok && i + 3 <= (uint32_t)k; ) {
        uint32_t off = (uint32_t)p[i] << 16 | (uint32_t)p[i + 1] << 8 | p[i + 2];
        if (off == 0x454F46) { ok = i + 3 == (uint32_t)k || i + 6 == (uint32_t)k; break; }   /* el final (con o sin tamano) */
        uint32_t L = (uint32_t)p[i + 3] << 8 | p[i + 4]; i += 5 + (L ? L : 3);
    }
    printf("   %-38s parche de %d bytes: %s\n", que, k, ok ? "bien" : "MAL");
    free(p); free(c);
    return ok;
}

int main(void)
{
    const uint32_t N = 0x500000;                                         /* 5 MB: pasa de $454F46 */
    uint8_t *a = malloc(N), *b = malloc(N + 4096);
    for (uint32_t i = 0; i < N; i++) a[i] = (uint8_t)azar();
    memcpy(b, a, N);
    CHECK(prueba("igual", a, N, b, N));
    for (int k = 0; k < 200; k++) b[azar() % N] ^= 0x5A;                  /* cambios sueltos */
    CHECK(prueba("200 cambios sueltos", a, N, b, N));
    for (uint32_t i = 0x10000; i < 0x10000 + 70000; i++) b[i] = (uint8_t)~a[i];   /* un trozo de mas de 65535 */
    CHECK(prueba("y un trozo de 70000 bytes", a, N, b, N));
    memset(b + 0x200000, 0xAB, 5000);                                    /* un mismo byte repetido */
    CHECK(prueba("y 5000 bytes iguales", a, N, b, N));
    b[0x454F46] ^= 1;                                                    /* justo en "EOF" */
    CHECK(prueba("y un cambio en $454F46", a, N, b, N));
    for (uint32_t i = N; i < N + 4096; i++) b[i] = (uint8_t)azar();
    CHECK(prueba("y 4 KB mas larga", a, N, b, N + 4096));
    CHECK(prueba("mas corta (1 MB)", a, N, b, 0x100000));
    /* un parche roto no se aplica */
    {   uint8_t p[16] = { 'P', 'A', 'T', 'C', 'H', 0, 0, 1, 0, 9, 1 }; uint8_t c[64];
        CHECK(deco_ips_aplica(a, 32, p, 11, c, 64) < 0); }
    free(a); free(b);
    printf("[deco_901] %d comprobaciones, %d fallos\n", soma_t_checks, soma_t_fails);
    return soma_t_fails ? 1 : 0;
}
