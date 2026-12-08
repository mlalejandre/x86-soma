/* SOMA_608_BLUETOOTH_AUDIO: codifica PCM (16 bits, estereo o mono, de la entrada) a SBC (a la salida) con src/core/sbc_enc.c.
 *   sbc_cli FREC BLOQUES MODO REPARTO BITPOOL < pcm > sbc        (lo usa tests/test_sbc_608.py) */
#include <stdio.h>
#include <stdlib.h>
#include "sbc_enc.h"
int main(int argc, char **argv)
{
    if (argc < 6) return 2;
    static struct sbc_enc e;
    if (sbc_enc_inicia(&e, atoi(argv[1]), atoi(argv[2]), atoi(argv[3]), atoi(argv[4]), atoi(argv[5]))) { fprintf(stderr, "configuracion\n"); return 1; }
    int nch = e.modo == SBC_MONO ? 1 : 2; unsigned n = sbc_enc_muestras(&e) * nch;
    int16_t pcm[256]; uint8_t out[1024];
    while (fread(pcm, 2, n, stdin) == n) {
        int k = sbc_enc_trama(&e, pcm, out, sizeof out);
        if (k < 0) { fprintf(stderr, "trama\n"); return 1; }
        fwrite(out, 1, (size_t)k, stdout);
    }
    return 0;
}
