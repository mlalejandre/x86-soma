/* SOMA_710_GBA: funciones de prueba del ARM7TDMI: el mismo C se compila para el anfitrion y para el ARM (en ARM y en Thumb, con
 * arm-none-eabi-gcc y tests/asm/gba_cpu_710.s) y los resultados tienen que coincidir (tests/test_gba_710.c). */
#include <stdint.h>
typedef struct { int32_t a; int16_t b; int8_t c; uint8_t d; } par;
static uint32_t semilla = 12345;
static uint32_t azar(void) { semilla = semilla * 1103515245u + 12345u; return semilla >> 8; }
uint32_t prueba(uint32_t *sal)
{
    uint32_t h = 2166136261u; int k = 0;
    for (int i = 0; i < 200; i++) {
        uint32_t a = azar(), b = azar() | 1; int32_t sa = (int32_t)a - 0x400000, sb = (int32_t)(b % 1000) - 500;
        if (!sb) sb = 7;
        uint32_t r[12];
        r[0] = a / b; r[1] = a % b; r[2] = (uint32_t)(sa / sb); r[3] = (uint32_t)(sa % sb);
        r[4] = (uint32_t)((uint64_t)a * b >> 32); r[5] = (uint32_t)(((int64_t)sa * sb) >> 16);
        r[6] = (a << (b & 31)) ^ (a >> (b & 15)) ^ (uint32_t)(sa >> (b & 7));
        r[7] = (a & 0xFF) * 3 + (b & 0xFFFF) - (a >> 3);
        r[8] = a > b ? 1 : (sa < sb ? 2 : 3);
        r[9] = (uint32_t)(int16_t)a + (uint32_t)(int8_t)b;
        r[10] = __builtin_popcount(a) + (uint32_t)(a == b);
        par p = { sa, (int16_t)sb, (int8_t)a, (uint8_t)b }; par q = p; q.a += q.b * q.c + q.d;
        r[11] = (uint32_t)q.a;
        for (int j = 0; j < 12; j++) { h ^= r[j]; h *= 16777619u; }
        if (i < 4) for (int j = 0; j < 12; j++) sal[k++] = r[j];
    }
    /* switch, recursion y punteros a funcion */
    static int (*const f[3])(int) = { 0, 0, 0 };
    (void)f;
    int fib[20]; fib[0] = 0; fib[1] = 1; for (int i = 2; i < 20; i++) fib[i] = fib[i - 1] + fib[i - 2];
    h ^= (uint32_t)fib[19];
    sal[k++] = h;
    return h;
}
