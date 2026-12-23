/* SOMA_845_F64_HW: el camino por SSE2 de web_f64.c (el que usa el navegador de ring 3) tiene que dar exactamente los mismos bits
 * que el de software (el del nucleo y el de siempre). Este programa incluye web_f64.c compilado con SOMA_F64_HW y con los nombres
 * cambiados a hw_*, se enlaza con el web_f64.c normal, y compara las dos versiones en:
 *  - todos los pares de una lista de valores especiales (ceros con signo, subnormales, el mayor finito, infinitos, NaN, potencias
 *    de dos, enteros grandes, 0.1...);
 *  - millones de pares al azar: patrones de bits cualquiera, enteros pequenos, fracciones y numeros cercanos entre si (restas con
 *    cancelacion) o de exponentes extremos (resultados subnormales y desbordamientos);
 *  - las funciones compuestas (exp, log, pow, sin, atan2, floor, round, %, conversion a texto...), que se apoyan en las basicas.
 *   test_f64_hw_845 [--tiempo] */
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <time.h>
#define f64_acos hw_f64_acos
#define f64_add hw_f64_add
#define f64_asin hw_f64_asin
#define f64_atan hw_f64_atan
#define f64_atan2 hw_f64_atan2
#define f64_ceil hw_f64_ceil
#define f64_cos hw_f64_cos
#define f64_div hw_f64_div
#define f64_eq hw_f64_eq
#define f64_exp hw_f64_exp
#define f64_expm1 hw_f64_expm1
#define f64_log1p hw_f64_log1p
#define f64_log10 hw_f64_log10
#define f64_floor hw_f64_floor
#define f64_from_i64 hw_f64_from_i64
#define f64_from_u64 hw_f64_from_u64
#define f64_is_finite hw_f64_is_finite
#define f64_is_inf hw_f64_is_inf
#define f64_is_int hw_f64_is_int
#define f64_is_nan hw_f64_is_nan
#define f64_le hw_f64_le
#define f64_log hw_f64_log
#define f64_lt hw_f64_lt
#define f64_mod hw_f64_mod
#define f64_mul hw_f64_mul
#define f64_parse hw_f64_parse
#define f64_pow hw_f64_pow
#define f64_round hw_f64_round
#define f64_sin hw_f64_sin
#define f64_sqrt hw_f64_sqrt
#define f64_sub hw_f64_sub
#define f64_tan hw_f64_tan
#define f64_to_exponential hw_f64_to_exponential
#define f64_to_fixed hw_f64_to_fixed
#define f64_to_i32 hw_f64_to_i32
#define f64_to_i64 hw_f64_to_i64
#define f64_to_precision hw_f64_to_precision
#define f64_to_str hw_f64_to_str
#define f64_to_u32 hw_f64_to_u32
#define f64_trunc hw_f64_trunc
#define SOMA_F64_HW 1
#include "../src/apps/web_f64.c"
#undef f64_acos
#undef f64_add
#undef f64_asin
#undef f64_atan
#undef f64_atan2
#undef f64_ceil
#undef f64_cos
#undef f64_div
#undef f64_eq
#undef f64_exp
#undef f64_expm1
#undef f64_log1p
#undef f64_log10
#undef f64_floor
#undef f64_from_i64
#undef f64_from_u64
#undef f64_is_finite
#undef f64_is_inf
#undef f64_is_int
#undef f64_is_nan
#undef f64_le
#undef f64_log
#undef f64_lt
#undef f64_mod
#undef f64_mul
#undef f64_parse
#undef f64_pow
#undef f64_round
#undef f64_sin
#undef f64_sqrt
#undef f64_sub
#undef f64_tan
#undef f64_to_exponential
#undef f64_to_fixed
#undef f64_to_i32
#undef f64_to_i64
#undef f64_to_precision
#undef f64_to_str
#undef f64_to_u32
#undef f64_trunc
/* las de software, del web_f64.c normal */
f64 f64_add(f64, f64); f64 f64_sub(f64, f64); f64 f64_mul(f64, f64); f64 f64_div(f64, f64); f64 f64_mod(f64, f64); f64 f64_sqrt(f64);
int f64_eq(f64, f64); int f64_lt(f64, f64); int f64_le(f64, f64); f64 f64_from_i64(int64_t); f64 f64_from_u64(uint64_t);
f64 f64_exp(f64); f64 f64_log(f64); f64 f64_pow(f64, f64); f64 f64_sin(f64); f64 f64_cos(f64); f64 f64_tan(f64); f64 f64_atan(f64);
f64 f64_atan2(f64, f64); f64 f64_asin(f64); f64 f64_acos(f64); f64 f64_floor(f64); f64 f64_ceil(f64); f64 f64_round(f64); f64 f64_trunc(f64);
int32_t f64_to_i32(f64); int64_t f64_to_i64(f64); f64 f64_parse(const char *, const char **); int f64_to_str(f64, char *, int);

static uint64_t semilla = 0x9E3779B97F4A7C15ull;
static uint64_t azar(void) { semilla ^= semilla << 13; semilla ^= semilla >> 7; semilla ^= semilla << 17; return semilla; }
static long fallos, casos;
static void mal(const char *op, f64 a, f64 b, uint64_t sw, uint64_t hw)
{
    if (++fallos <= 20) printf("FAIL %s(%016llx, %016llx): software %016llx, SSE2 %016llx\n", op, (unsigned long long)a, (unsigned long long)b, (unsigned long long)sw, (unsigned long long)hw);
}
#define C2(nom, sw, hw) do { uint64_t x = (uint64_t)(sw(a, b)), y = (uint64_t)(hw(a, b)); casos++; if (x != y) mal(nom, a, b, x, y); } while (0)
#define C1(nom, sw, hw) do { uint64_t x = (uint64_t)(sw(a)), y = (uint64_t)(hw(a)); casos++; if (x != y) mal(nom, a, 0, x, y); } while (0)
static void basicas(f64 a, f64 b)
{
    C2("add", f64_add, hw_f64_add); C2("sub", f64_sub, hw_f64_sub); C2("mul", f64_mul, hw_f64_mul); C2("div", f64_div, hw_f64_div);
    C2("eq", f64_eq, hw_f64_eq); C2("lt", f64_lt, hw_f64_lt); C2("le", f64_le, hw_f64_le);
    C1("sqrt", f64_sqrt, hw_f64_sqrt);
}
static void compuestas(f64 a, f64 b)
{
    C2("mod", f64_mod, hw_f64_mod); C2("pow", f64_pow, hw_f64_pow); C2("atan2", f64_atan2, hw_f64_atan2);
    C1("exp", f64_exp, hw_f64_exp); C1("log", f64_log, hw_f64_log); C1("sin", f64_sin, hw_f64_sin); C1("cos", f64_cos, hw_f64_cos);
    C1("tan", f64_tan, hw_f64_tan); C1("atan", f64_atan, hw_f64_atan); C1("asin", f64_asin, hw_f64_asin); C1("acos", f64_acos, hw_f64_acos);
    C1("floor", f64_floor, hw_f64_floor); C1("ceil", f64_ceil, hw_f64_ceil); C1("round", f64_round, hw_f64_round);
    C1("to_i32", f64_to_i32, hw_f64_to_i32);
}
static f64 genera(int k)
{
    uint64_t r = azar();
    switch (k % 8) {
    case 0: return r;                                                          /* bits cualquiera (NaN, infinitos, subnormales...) */
    case 1: return f64_from_i64((int64_t)(r % 2000001) - 1000000);            /* enteros pequenos */
    case 2: return f64_div(f64_from_i64((int64_t)(r % 20001) - 10000), f64_from_i64((int64_t)((r >> 20) % 999) + 1));   /* fracciones */
    case 3: return (r & 0x800FFFFFFFFFFFFFull) | ((uint64_t)(1023 + (int)((r >> 52) % 61) - 30) << 52);   /* cerca de 1 */
    case 4: return (r & 0x800FFFFFFFFFFFFFull) | ((uint64_t)((r >> 52) % 64) << 52);                      /* casi subnormales */
    case 5: return (r & 0x800FFFFFFFFFFFFFull) | ((uint64_t)(2046 - (r >> 52) % 64) << 52);               /* casi desbordan */
    case 6: return r & 0x800FFFFFFFFFFFFFull;                                  /* subnormales */
    default: return f64_from_u64(r >> (r & 63));                              /* enteros de todos los tamanos */
    }
}
int main(int argc, char **argv)
{
    static const f64 esp[] = { 0, 0x8000000000000000ull, 1, 0x8000000000000001ull, 0x000FFFFFFFFFFFFFull, 0x0010000000000000ull, 0x7FEFFFFFFFFFFFFFull,
        0xFFEFFFFFFFFFFFFFull, 0x7FF0000000000000ull, 0xFFF0000000000000ull, 0x7FF8000000000000ull, 0xFFF8000000000001ull, 0x7FF0000000000001ull,
        0x3FF0000000000000ull, 0xBFF0000000000000ull, 0x4000000000000000ull, 0x3FE0000000000000ull, 0x3FB999999999999Aull, 0x4340000000000000ull,
        0x4340000000000001ull, 0x433FFFFFFFFFFFFFull, 0x41DFFFFFFFC00000ull, 0xC1E0000000000000ull, 0x3CB0000000000000ull, 0x3FEFFFFFFFFFFFFFull,
        0x3FF0000000000001ull, 0x400921FB54442D18ull, 0x7FE0000000000000ull, 0x0008000000000000ull, 0x0000000000000003ull };
    int n = (int)(sizeof esp / sizeof esp[0]);
    for (int i = 0; i < n; i++) for (int j = 0; j < n; j++) { basicas(esp[i], esp[j]); compuestas(esp[i], esp[j]); }
    for (int64_t v = -70000; v <= 70000; v++) { f64 a = (f64)v; casos++; if (f64_from_i64(v) != hw_f64_from_i64(v)) mal("from_i64", a, 0, f64_from_i64(v), hw_f64_from_i64(v)); }
    for (int i = 0; i < 2000000; i++) { uint64_t r = azar() >> (azar() & 63); int64_t s = (int64_t)azar() >> (azar() & 63); casos += 2;
        if (f64_from_u64(r) != hw_f64_from_u64(r)) mal("from_u64", r, 0, f64_from_u64(r), hw_f64_from_u64(r));
        if (f64_from_i64(s) != hw_f64_from_i64(s)) mal("from_i64", (f64)s, 0, f64_from_i64(s), hw_f64_from_i64(s)); }
    for (int i = 0; i < 1500000; i++) { f64 a = genera((int)(azar() & 7)), b = genera((int)(azar() & 7));
        if (azar() & 1) b = a ^ (azar() & 0xFFFF);                              /* vecinos: restas con cancelacion */
        basicas(a, b); if ((i & 31) == 0) compuestas(a, b); }
    char t1[1200], t2[1200];
    for (int i = 0; i < 60000; i++) { f64 a = genera((int)(azar() & 7)); casos++;
        f64_to_str(a, t1, 10); hw_f64_to_str(a, t2, 10); if (strcmp(t1, t2)) mal("to_str", a, 0, 0, 1);
        f64 p1 = f64_parse(t1, 0), p2 = hw_f64_parse(t1, 0); casos++; if (p1 != p2) mal("parse", a, 0, p1, p2); }
    if (argc > 1 && !strcmp(argv[1], "--tiempo")) {
        struct timespec q0, q1; f64 s1 = 0, s2 = 0, x = 0x3FF0000000000001ull;
        clock_gettime(CLOCK_MONOTONIC, &q0); for (int i = 0; i < 20000000; i++) s1 = f64_add(f64_mul(s1, x), x); clock_gettime(CLOCK_MONOTONIC, &q1);
        double tsw = (q1.tv_sec - q0.tv_sec) * 1e3 + (q1.tv_nsec - q0.tv_nsec) / 1e6;
        clock_gettime(CLOCK_MONOTONIC, &q0); for (int i = 0; i < 20000000; i++) s2 = hw_f64_add(hw_f64_mul(s2, x), x); clock_gettime(CLOCK_MONOTONIC, &q1);
        double thw = (q1.tv_sec - q0.tv_sec) * 1e3 + (q1.tv_nsec - q0.tv_nsec) / 1e6;
        printf("20 M de producto+suma: software %.0f ms, SSE2 %.0f ms (x%.1f) %s\n", tsw, thw, tsw / thw, s1 == s2 ? "iguales" : "DISTINTOS");
    }
    if (fallos) { printf("test_f64_hw_845: %ld de %ld casos distintos\n", fallos, casos); return 1; }
    printf("test_f64_hw_845: %ld casos, software y SSE2 dan los mismos bits\n", casos);
    return 0;
}
