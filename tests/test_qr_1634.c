/* SOMA_1634_QR_PANICO: lee de la entrada un texto y escribe el QR de src/core/qr.c como una imagen PBM (con su borde). Lo usa
 * tests/test_qr_1634.py. Sin argumentos: comprobaciones que no necesitan un lector. */
#include <stdio.h>
#include <string.h>
#include "qr.h"
static int n_comp, fallos;
#define CHECK(c, m) do { n_comp++; if (!(c)) { printf("FALLO: %s (linea %d)\n", m, __LINE__); fallos++; } } while (0)
int main(int argc, char **argv)
{
    static uint8_t b[2000];
    if (argc > 1) {
        (void)argv; uint32_t n = (uint32_t)fread(b, 1, sizeof b, stdin); int l = qr_codifica(b, n); if (!l) return 3;
        printf("P1\n%d %d\n", l + 8, l + 8); for (int y = -4; y < l + 4; y++) { for (int x = -4; x < l + 4; x++) printf("%d ", qr_modulo(x, y)); printf("\n"); }
        return 0;
    }
    for (unsigned i = 0; i < sizeof b; i++) b[i] = (uint8_t)(i * 37 + 11);
    CHECK(qr_codifica(b, 17) == 21 && qr_codifica(b, 18) == 25, "version 1: 17 octetos, ni uno mas");
    CHECK(qr_codifica(b, 230) == 53 && qr_codifica(b, 231) == 57, "version 9 a 10: cambia el tamano de la cuenta");
    CHECK(qr_codifica(b, 858) == 97, "version 20: 858");
    CHECK(qr_codifica(b, 859) == 0 && !qr_modulo(0, 0), "no cabe: lo dice");
    for (uint32_t n = 0; n <= 858; n += 7) CHECK(qr_codifica(b, n) >= 21, "todos los tamanos");
    CHECK(!qr_modulo(-1, 0) && !qr_modulo(97, 97), "fuera, blanco");
    printf("[qr_1634] %d comprobaciones, %d fallos\n", n_comp, fallos);
    return fallos ? 1 : 0;
}
