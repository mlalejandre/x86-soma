#!/usr/bin/env python3
"""SOMA_1625_VIDEO_GRAFICA: los colores del video por la grafica, en el PC. La funcion REAL del reproductor (vp_yuv_a_xrgb, src/user/vplay/vp_vdec.c) da los
fotogramas de referencia y, con vp_crudo, los mismos en YUV seguido; con eso:
  - pv_punto (pc_intel_calculo.c: la referencia del nucleo) da lo mismo que el reproductor, punto a punto;
  - el programa de la grafica, en un interprete de sus nucleos (eu_simulada.h), tambien. Con medidas pares e impares.
    python3 tests/test_video_grafica_1625.py"""
import os, re, subprocess, sys, tempfile
R = os.path.dirname(os.path.dirname(os.path.abspath(__file__))); CC = os.environ.get("HOST_CC", "cc").split()
s = open(os.path.join(R, "src", "user", "vplay", "vp_vdec.c"), encoding="utf-8").read()
i = s.index("int vp_crudo;"); f = s[i:s.index("\n}\n", i) + 3]
C = r'''
#define PC_INTEL_PRUEBA
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "pc_intel_motor.h"
#include "pc_intel_calculo.c"
#include "eu_simulada.h"
#define VP_SIMD_X86 0
static int vp_simd_nivel(void) { return 0; }
''' + f + r'''
const char *pm_motivo(int r) { (void)r; return ""; } uint32_t pm_ggtt(int p) { return (uint32_t)p; }
void pm_directorio_limpia(const struct pm_mem *m) { (void)m; } void pm_directorio(const struct pm_mem *m, uint32_t v, uint64_t t) { (void)m; (void)v; (void)t; }
int pm_ejecuta(const struct pi_acceso *a, const struct pm_mem *m, int k, uint32_t c, uint32_t s, uint32_t t, void (*q)(void), struct pm_res *r) { (void)a; (void)m; (void)k; (void)c; (void)s; (void)t; (void)q; (void)r; return 0; }
static int32_t T[16]; static uint8_t Y[700 * 400], U[400 * 220], V[400 * 220]; static uint32_t A[700 * 400], F[700 * 400], D[720 * 400]; static uint32_t nf;
static uint32_t *mem(void *c, uint32_t s, uint32_t b, int w) { (void)c; if (s == 0 && !w && b < sizeof T) return (uint32_t *)T + b / 4; if (s == 1 && !w && b / 4 < nf) return F + b / 4; if (s == 2 && w && b < sizeof D) return D + b / 4; printf("fuera: %u %u %d\n", s, b, w); exit(1); }
int main(void)
{
    static const int M[][2] = { { 640, 360 }, { 641, 361 }, { 16, 16 }, { 353, 200 }, { 426, 240 } }; int mal = 0;
    for (int k = 0; k < (int)sizeof Y; k++) Y[k] = (uint8_t)(rand() >> 7);
    for (int k = 0; k < (int)sizeof U; k++) { U[k] = (uint8_t)(rand() >> 7); V[k] = (uint8_t)(rand() >> 7); }
    for (int m = 0; m < 5; m++) {
        const int w = M[m][0], h = M[m][1], paso = (w + 15) & ~15; int q = 0, p = 0;
        vp_crudo = 0; vp_yuv_a_xrgb(Y, 700, U, V, 400, (uint32_t)w, (uint32_t)h, A, (uint32_t)w);
        memset(F, 0xEE, sizeof F); vp_crudo = 1; vp_yuv_a_xrgb(Y, 700, U, V, 400, (uint32_t)w, (uint32_t)h, F, (uint32_t)w);
        const uint32_t n = (uint32_t)(w * h + 2 * ((w + 1) / 2) * ((h + 1) / 2)); nf = (n + 3) / 4; if (((uint8_t *)F)[n] != 0xEE) { puts("  escribe de mas"); mal++; }
        for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) q += pv_punto((const uint8_t *)F, w, h, x, y) != A[y * w + x];
        pv_prepara(T, w, h, paso); uint32_t b; const uint32_t *P = pv_programa(&b); static struct eu e; e.mem = mem;
        for (int y = 0; y < h; y++) for (int x = 0; x < (w + 15) / 16; x++) { memset(e.g, 0xCD, sizeof e.g); const uint32_t r0[8] = { 0, (uint32_t)x, 0, 0, 0, 0, (uint32_t)y, 0 }; memcpy(e.g, r0, 32); e.pasos = 0; if (eu_hilo(&e, P, b, 0xFFFFu)) { printf("  el programa: %s en 0x%x\n", e.mal, e.ip); return 1; } }
        for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) p += D[y * paso + x] != A[y * w + x];
        if (q || p) { printf("  FALLO %dx%d: %d puntos distintos en la referencia y %d en el programa\n", w, h, q, p); mal++; }
    }
    printf("test_video_grafica_1625: %s\n", mal ? "MAL" : "bien"); return mal != 0;
}'''
with tempfile.TemporaryDirectory() as d:
    open(d + "/t.c", "w", encoding="utf-8").write(C)
    subprocess.check_call(CC + ["-std=gnu11", "-O2", "-Wno-unused-function", "-fsanitize=address,undefined", "-fno-sanitize-recover=undefined"] + ["-I" + os.path.join(R, x) for x in ("src/arch/x86_64", "src/drivers", "tests")] + [d + "/t.c", "-o", d + "/t", "-lm"])
    sys.exit(subprocess.call([d + "/t"]))
