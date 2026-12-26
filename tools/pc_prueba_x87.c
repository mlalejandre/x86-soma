/* SOMA_1212_PC_X87: el coprocesador de SOMA PC contra el x87 de este equipo (solo x86). Casos al azar con todas las precisiones, redondeos y mascaras, y con
 * ceros, infinitos, NaN y desnormales. Las cuentas basicas tienen que salir iguales bit a bit, con sus banderas; las trascendentes, a una unidad del ultimo bit
 * como mucho (cada procesador da la suya).
 *   gcc -O2 -fwrapv tools/pc_prueba_x87.c src/apps/pc_fpu.c -o /tmp/x87 && /tmp/x87 [millones] */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../src/apps/pc_fpu.h"
typedef struct { uint64_t m; uint16_t se; uint16_t p[3]; } __attribute__((packed)) T;
static uint64_t R = 88172645463325252ull; static uint64_t rn(void) { R ^= R << 13; R ^= R >> 7; R ^= R << 17; return R; }
static struct f80 azar(void)
{
    static const struct f80 E[] = { { 0, 0 }, { 0, 0x8000 }, { 1ull << 63, 0x7FFF }, { 1ull << 63, 0xFFFF }, { 3ull << 62, 0xFFFF }, { 1ull << 63, 16383 }, { 1ull << 63, 16383 | 0x8000 }, { 1ull << 63, 16384 }, { 1ull << 63, 16382 }, { ~0ull, 0x7FFE }, { 1, 0 }, { 1ull << 63, 1 }, { ~0ull >> 1, 0 }, { 0xA000000000000001ull, 0x7FFF }, { 1ull << 63, 0 }, { 5, 100 } };
    struct f80 a; uint64_t k = rn();
    if (k % 13 == 0) return E[(k >> 8) % 16];
    a.m = rn() | 1ull << 63; if (k % 7 == 1) a.m &= ~0ull << (k >> 8 & 63); if (k % 7 == 2) a.m = ~0ull << (k >> 8 & 63) | 1ull << 63; a.m |= 1ull << 63;
    int e = k % 5 == 0 ? (int)(rn() % 32767) : k % 5 == 1 ? 16383 + (int)(rn() % 21) - 10 : k % 5 == 2 ? 16383 + (int)(rn() % 141) - 70 : 16383 + (int)(rn() % 5) - 2;
    if (k % 41 == 0) { e = 0; a.m >>= 1 + (k >> 9) % 60; } else if (k % 41 == 1) e = 1 + (int)(rn() % 70); else if (k % 41 == 2) e = 32766 - (int)(rn() % 70);
    a.se = (uint16_t)((rn() & 1) << 15 | (uint32_t)e); return a;
}
static T a80(struct f80 a) { T t; memset(&t, 0, sizeof t); t.m = a.m; t.se = a.se; return t; }
#define CARGA "fninit; fldcw %[cw]; "
#define SACA "fnstsw %[sw]; fnclex; "
#define UNO(op) __asm__ volatile (CARGA "fldt %[a]; fnclex; " op "; " SACA "fstpt %[r]" : [sw] "=m"(sw), [r] "=m"(r) : [cw] "m"(cw), [a] "m"(a) : "st", "st(1)", "st(2)", "st(3)")
#define DOS(op) __asm__ volatile (CARGA "fldt %[b]; fldt %[a]; fnclex; " op "; " SACA "fstpt %[r]" : [sw] "=m"(sw), [r] "=m"(r) : [cw] "m"(cw), [a] "m"(a), [b] "m"(b) : "st", "st(1)", "st(2)", "st(3)")
static long cuantos[40], dif[40]; static int dichos[40]; static double peor[40];
static const char *const N[] = { "suma", "resta", "mul", "div", "raiz", "fcom", "fucom", "fprem", "fprem1", "frndint", "fscale", "fxtract", "fst32", "fst64", "fist16", "fist32", "fist64", "fbstp", "fld32", "fld64", "fild64", "fbld", "const",
    "fsin", "fcos", "fptan", "fpatan", "f2xm1", "fyl2x", "fyl2xp1", "fsincos" };
static void mira(int op, struct f80 a, struct f80 b, uint16_t cw, int k, struct f80 q, uint16_t ex, T r, uint16_t sw, uint16_t mas, int ulp)
{
    cuantos[op]++;
    int malo = (ex & mas) != (sw & mas);
    if (k && (q.m != r.m || q.se != r.se)) { if (!ulp || q.se != r.se) { if (ulp && (q.m == 1ull << 63 || r.m == 1ull << 63) && abs(q.se - r.se) == 1) ; else malo = 1; } else { uint64_t d = q.m > r.m ? q.m - r.m : r.m - q.m; if ((double)d > peor[op]) peor[op] = (double)d; if (d > (uint64_t)ulp) malo = 1; } }
    if (malo) { dif[op]++; if (dichos[op]++ < 4) printf("  %-8s cw %04X a %04X:%016lX b %04X:%016lX  yo %04X:%016lX %04X  x87 %04X:%016lX %04X %s\n", N[op], cw, a.se, a.m, b.se, b.m, q.se, q.m, ex & mas, r.se, r.m, sw & mas, k ? "" : "(sin resultado)"); }
}
int main(int argc, char **av)
{
    long n = (argc > 1 ? atol(av[1]) : 2) * 1000000 / 20;
    for (long i = 0; i < n; i++) for (int op = 0; op < 31; op++) {
        struct f80 fa = azar(), fb = azar(), q = { 0, 0 }, q2 = { 0, 0 }; T a, b, r, r2; uint16_t cw = (uint16_t)((rn() % 4 ? 0x3F : rn() & 0x3F) | (rn() & 3) << 10 | (rn() % 4 == 0 ? 3 : (rn() % 3 ? 3 : rn() % 2 * 2)) << 8 | 0x40), sw = 0;
        if (rn() % 9 == 0) { fb = fa; if (rn() & 1) fb.se ^= 0x8000; if (rn() & 1) fb.m ^= rn() % 4 * (fb.m >> 63); }
        int k = 1; struct fx x = { cw, 0 }; const uint16_t M = 0x3F | FX_C1;
        if (op >= 23) { x.cw = cw = (uint16_t)(cw | 0x33F); if (op == 27 && (fa.se & 0x7FFF) > 16383) fa.se = (uint16_t)((fa.se & 0x8000) | 16382); if (op == 29 && ((fa.se & 0x7FFF) > 16381)) fa.se = (uint16_t)((fa.se & 0x8000) | (16381 - rn() % 30)); if (op == 23 || op == 24 || op == 25 || op == 30) if ((fa.se & 0x7FFF) > 16383 + 20 && (fa.se & 0x7FFF) < 16383 + 62) fa.se = (uint16_t)((fa.se & 0x8000) | (16383 + rn() % 20)); }
        a = a80(fa); b = a80(fb); memset(&r, 0, sizeof r); memset(&r2, 0, sizeof r2);
        switch (op) {
        case 0: DOS("fadd %%st(1), %%st"); k = fx_suma(&x, fa, fb, 0, &q); mira(op, fa, fb, cw, k, q, x.ex, r, sw, M, 0); break;
        case 1: DOS("fsub %%st(1), %%st"); k = fx_suma(&x, fa, fb, 1, &q); mira(op, fa, fb, cw, k, q, x.ex, r, sw, M, 0); break;
        case 2: DOS("fmul %%st(1), %%st"); k = fx_mul(&x, fa, fb, &q); mira(op, fa, fb, cw, k, q, x.ex, r, sw, M, 0); break;
        case 3: DOS("fdiv %%st(1), %%st"); k = fx_div(&x, fa, fb, &q); mira(op, fa, fb, cw, k, q, x.ex, r, sw, M, 0); break;
        case 4: UNO("fsqrt"); k = fx_raiz(&x, fa, &q); mira(op, fa, fb, cw, k, q, x.ex, r, sw, M, 0); break;
        case 5: DOS("fcom %%st(1)"); fx_compara(&x, fa, fb, 0); mira(op, fa, fb, cw, 0, q, x.ex, r, sw, 0x3F | FX_C0 | FX_C2 | FX_C3, 0); break;
        case 6: DOS("fucom %%st(1)"); fx_compara(&x, fa, fb, 1); mira(op, fa, fb, cw, 0, q, x.ex, r, sw, 0x3F | FX_C0 | FX_C2 | FX_C3, 0); break;
        case 7: DOS("fprem"); k = fx_resto(&x, fa, fb, 0, &q); mira(op, fa, fb, cw, k, q, x.ex, r, sw, k && !(x.ex & 1) ? 0x3F | (x.ex & FX_C2 ? FX_C2 : FX_C0 | FX_C1 | FX_C2 | FX_C3) : 0x3F, 0); break;
        case 8: DOS("fprem1"); k = fx_resto(&x, fa, fb, 1, &q); mira(op, fa, fb, cw, k, q, x.ex, r, sw, k && !(x.ex & 1) ? 0x3F | (x.ex & FX_C2 ? FX_C2 : FX_C0 | FX_C1 | FX_C2 | FX_C3) : 0x3F, 0); break;
        case 9: UNO("frndint"); k = fx_entero(&x, fa, &q); mira(op, fa, fb, cw, k, q, x.ex, r, sw, M, 0); break;
        case 10: DOS("fscale"); k = fx_escala(&x, fa, fb, &q); mira(op, fa, fb, cw, k, q, x.ex, r, sw, M, 0); break;
        case 11: __asm__ volatile (CARGA "fldt %[a]; fnclex; fxtract; " SACA "fstpt %[r]; fstpt %[r2]" : [sw] "=m"(sw), [r] "=m"(r), [r2] "=m"(r2) : [cw] "m"(cw), [a] "m"(a) : "st", "st(1)", "st(2)"); k = fx_extrae(&x, fa, &q, &q2);
            if (k) { mira(op, fa, fb, cw, k, q, x.ex, r, sw, 0x3F, 0); mira(op, fa, fb, cw, k, q2, x.ex, r2, sw, 0x3F, 0); } break;
        case 12: { uint32_t v = 0x11111111, w = v; __asm__ volatile (CARGA "fldt %[a]; fnclex; fsts %[v]; " SACA : [sw] "=m"(sw), [v] "+m"(v) : [cw] "m"(cw), [a] "m"(a) : "st"); k = fx_a32(&x, fa, &w); r.m = v; q.m = w; mira(op, fa, fb, cw, k, q, x.ex, r, sw, M, 0); break; }
        case 13: { uint64_t v = 0x11111111, w = v; __asm__ volatile (CARGA "fldt %[a]; fnclex; fstl %[v]; " SACA : [sw] "=m"(sw), [v] "+m"(v) : [cw] "m"(cw), [a] "m"(a) : "st"); k = fx_a64(&x, fa, &w); r.m = v; q.m = w; mira(op, fa, fb, cw, k, q, x.ex, r, sw, M, 0); break; }
        case 14: { int16_t v = 0x1111; int64_t w = 0; __asm__ volatile (CARGA "fldt %[a]; fnclex; fists %[v]; " SACA : [sw] "=m"(sw), [v] "+m"(v) : [cw] "m"(cw), [a] "m"(a) : "st"); k = fx_aint(&x, fa, 16, 0, &w); r.m = (uint64_t)(int64_t)v; q.m = (uint64_t)w; mira(op, fa, fb, cw, k, q, x.ex, r, sw, M, 0); break; }
        case 15: { int32_t v = 0x1111; int64_t w = 0; __asm__ volatile (CARGA "fldt %[a]; fnclex; fistl %[v]; " SACA : [sw] "=m"(sw), [v] "+m"(v) : [cw] "m"(cw), [a] "m"(a) : "st"); k = fx_aint(&x, fa, 32, 0, &w); r.m = (uint64_t)(int64_t)v; q.m = (uint64_t)w; mira(op, fa, fb, cw, k, q, x.ex, r, sw, M, 0); break; }
        case 16: { int64_t v = 0x1111, w = 0; __asm__ volatile (CARGA "fldt %[a]; fnclex; fistpll %[v]; " SACA : [sw] "=m"(sw), [v] "+m"(v) : [cw] "m"(cw), [a] "m"(a) : "st"); k = fx_aint(&x, fa, 64, 0, &w); r.m = (uint64_t)v; q.m = (uint64_t)w; mira(op, fa, fb, cw, k, q, x.ex, r, sw, M, 0); break; }
        case 17: { uint8_t v[16] = { 0 }, w[16] = { 0 }; __asm__ volatile (CARGA "fldt %[a]; fnclex; fbstp %[v]; " SACA : [sw] "=m"(sw), [v] "+m"(v) : [cw] "m"(cw), [a] "m"(a) : "st"); k = fx_abcd(&x, fa, w); memcpy(&r, v, 10); memcpy(&q.m, w, 8); memcpy(&q.se, w + 8, 2); mira(op, fa, fb, cw, k, q, x.ex, r, sw, M, 0); break; }
        case 18: { uint32_t v = (uint32_t)rn(); if (rn() % 5 == 0) v &= 0x807FFFFF; if (rn() % 5 == 0) v |= 0x7F800000; __asm__ volatile (CARGA "flds %[v]; " SACA "fstpt %[r]" : [sw] "=m"(sw), [r] "=m"(r) : [cw] "m"(cw), [v] "m"(v) : "st"); { int d; struct f80 w = fx_crudo32(v, &d); k = fx_carga(&x, w, d, &q); } fa.m = v; mira(op, fa, fb, cw, k, q, x.ex, r, sw, 0x3F, 0); break; }
        case 19: { uint64_t v = rn(); if (rn() % 5 == 0) v &= 0x800FFFFFFFFFFFFFull; if (rn() % 5 == 0) v |= 0x7FF0000000000000ull; __asm__ volatile (CARGA "fldl %[v]; " SACA "fstpt %[r]" : [sw] "=m"(sw), [r] "=m"(r) : [cw] "m"(cw), [v] "m"(v) : "st"); { int d; struct f80 w = fx_crudo64(v, &d); k = fx_carga(&x, w, d, &q); } fa.m = v; mira(op, fa, fb, cw, k, q, x.ex, r, sw, 0x3F, 0); break; }
        case 20: { int64_t v = (int64_t)rn() >> (rn() & 63); __asm__ volatile (CARGA "fildll %[v]; " SACA "fstpt %[r]" : [sw] "=m"(sw), [r] "=m"(r) : [cw] "m"(cw), [v] "m"(v) : "st"); q = fx_deint(v); mira(op, fa, fb, cw, 1, q, 0, r, sw, 0x3F, 0); break; }
        case 21: { uint8_t v[16] = { 0 }; for (int j = 0; j < 9; j++) v[j] = (uint8_t)(rn() % 10 << 4 | rn() % 10); v[9] = rn() & 1 ? 0x80 : 0; __asm__ volatile (CARGA "fbld %[v]; " SACA "fstpt %[r]" : [sw] "=m"(sw), [r] "=m"(r) : [cw] "m"(cw), [v] "m"(v) : "st"); q = fx_debcd(v); mira(op, fa, fb, cw, 1, q, 0, r, sw, 0x3F, 0); break; }
        case 22: { int c = (int)(rn() % 7);
#define KT(o) __asm__ volatile (CARGA o "; " SACA "fstpt %[r]" : [sw] "=m"(sw), [r] "=m"(r) : [cw] "m"(cw) : "st")
            if (c == 0) KT("fld1"); else if (c == 1) KT("fldl2t"); else if (c == 2) KT("fldl2e"); else if (c == 3) KT("fldpi"); else if (c == 4) KT("fldlg2"); else if (c == 5) KT("fldln2"); else KT("fldz");
            q = fx_const(&x, c); fa.m = (uint64_t)c; mira(op, fa, fb, cw, 1, q, 0, r, sw, 0x3F, 0); break; }
        case 23: UNO("fsin"); k = fx_seno(&x, fa, &q, 0); mira(op, fa, fb, cw, k, q, x.ex, r, sw, 1 | 4 | FX_C2, 1); break;
        case 24: UNO("fcos"); k = fx_seno(&x, fa, 0, &q); mira(op, fa, fb, cw, k, q, x.ex, r, sw, 1 | 4 | FX_C2, 1); break;
        case 25: if ((fa.se & 0x7FFF) >= 16383 + 63 || !(fa.se & 0x7FFF)) break; __asm__ volatile (CARGA "fldt %[a]; fnclex; fptan; " SACA "fstp %%st(0); fstpt %[r]" : [sw] "=m"(sw), [r] "=m"(r) : [cw] "m"(cw), [a] "m"(a) : "st", "st(1)", "st(2)"); k = fx_tan(&x, fa, &q); mira(op, fa, fb, cw, k, q, x.ex, r, sw, 1 | 4 | FX_C2, 1); break;
        case 26: DOS("fpatan"); k = fx_atan(&x, fb, fa, &q); mira(op, fa, fb, cw, k, q, x.ex, r, sw, 1 | 4, 1); break;
        case 27: UNO("f2xm1"); k = fx_2xm1(&x, fa, &q); mira(op, fa, fb, cw, k, q, x.ex, r, sw, 1 | 4, 1); break;
        case 28: DOS("fyl2x"); k = fx_yl2x(&x, fa, fb, 0, &q); mira(op, fa, fb, cw, k, q, x.ex, r, sw, 1 | 4, 1); break;
        case 29: DOS("fyl2xp1"); k = fx_yl2x(&x, fa, fb, 1, &q); mira(op, fa, fb, cw, k, q, x.ex, r, sw, 1 | 4, 1); break;
        case 30: if ((fa.se & 0x7FFF) >= 16383 + 63) break; __asm__ volatile (CARGA "fldt %[a]; fnclex; fsincos; " SACA "fstpt %[r2]; fstpt %[r]" : [sw] "=m"(sw), [r] "=m"(r), [r2] "=m"(r2) : [cw] "m"(cw), [a] "m"(a) : "st", "st(1)", "st(2)"); k = fx_seno(&x, fa, &q, &q2); mira(op, fa, fb, cw, k, q, x.ex, r, sw, 1 | 4 | FX_C2, 1); mira(op, fa, fb, cw, k, q2, x.ex, r2, sw, 1 | 4 | FX_C2, 1); break;
        default: break;
        }
    }
    long t = 0, m = 0; for (int i = 0; i < 31; i++) { t += cuantos[i]; m += dif[i]; if (dif[i] || i >= 23) printf("%-8s %9ld casos, %ld distintos%s\n", N[i], cuantos[i], dif[i], i >= 23 ? peor[i] <= 1 ? " (como mucho, 1 en el ultimo bit)" : "" : ""); }
    printf("pc_prueba_x87: %ld casos, %ld distintos\n", t, m); return m != 0;
}
