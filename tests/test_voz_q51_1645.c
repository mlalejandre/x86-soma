/* SOMA_1645_RECONOCER_AGIL: el producto de una fila del modelo por cuatro columnas a la vez (ggml_vec_dot_q5_1_q8_1_x4) da, bit a bit, lo mismo que
 * cuatro productos sueltos. Si no fuera asi, el dictado podria escribir otra cosa. Solo x86_64 con AVX2 (en otro equipo no hay nada que comparar). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include "ggml.h"
#include "ggml-quants.h"
#include "ggml-cpu.h"
#include "quants.h"
#include <immintrin.h>

/* lo que quants.c pide del resto de ggml: la tabla de media precision (se llena abajo) y piezas de otros formatos que aqui no se usan */
float ggml_table_f32_f16[1 << 16]; float ggml_table_f32_e8m0_half[1 << 8]; float ggml_table_f32_ue4m3[1 << 8];
void quantize_row_q8_K_ref(const float *x, block_q8_K *y, int64_t k) { (void)x; (void)y; (void)k; abort(); }

static uint32_t sem = 1645;
static uint32_t al(void) { sem ^= sem << 13; sem ^= sem >> 17; sem ^= sem << 5; return sem; }

int main(void)
{
    enum { COL = 4, NB = 48 };
    static block_q5_1 x[NB]; static block_q8_1 y[COL][NB + 3];
    int fallos = 0, n = 0;
    if (!__builtin_cpu_supports("avx2") || !__builtin_cpu_supports("fma") || !__builtin_cpu_supports("f16c")) { printf("[voz 1645] este procesador no tiene AVX2: SE OMITE\n"); return 0; }
    for (uint32_t i = 0; i < 65536; ++i) ggml_table_f32_f16[i] = _cvtsh_ss((unsigned short)i);
    for (int vez = 0; vez < 4000; ++vez) {
        const int nb = 1 + (int)(al() % NB);
        for (int b = 0; b < nb; ++b) {
            /* escalas de todos los tamanos que salen en un modelo (media precision, sin infinitos) y los 5 bits al azar */
            x[b].d = (ggml_fp16_t)((al() & 0x83FF) | ((6 + al() % 12) << 10)); x[b].m = (ggml_fp16_t)((al() & 0x83FF) | ((6 + al() % 12) << 10));
            for (size_t k = 0; k < sizeof x[b].qs; ++k) x[b].qs[k] = (uint8_t)al();
            for (size_t k = 0; k < sizeof x[b].qh; ++k) x[b].qh[k] = (uint8_t)al();
            for (int c = 0; c < COL; ++c) {
                y[c][b].d = (ggml_fp16_t)((al() & 0x3FF) | ((6 + al() % 12) << 10)); y[c][b].s = (ggml_fp16_t)((al() & 0x83FF) | ((6 + al() % 14) << 10));
                for (int k = 0; k < QK8_1; ++k) y[c][b].qs[k] = (int8_t)(al() % 255 - 127);
            }
        }
        float junto[4], suelto[4];
        ggml_vec_dot_q5_1_q8_1_x4(nb * QK8_1, junto, x, y, sizeof y[0]);
        for (int c = 0; c < COL; ++c) ggml_vec_dot_q5_1_q8_1(nb * QK8_1, &suelto[c], 0, x, 0, y[c], 0, 1);
        ++n; if (memcmp(junto, suelto, sizeof junto)) { if (!fallos++) printf("FALLO: vez %d, %d bloques: %.9g %.9g\n", vez, nb, (double)junto[0], (double)suelto[0]); }
    }
    printf("[voz 1645: cuatro columnas a la vez] %d comparaciones bit a bit, %d distintas\n", n * COL, fallos);
    return fallos ? 1 : 0;
}
