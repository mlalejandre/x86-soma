/* SOMA_1212_PC_X87: el coprocesador: un programa de DOS que lo usa (tests/asm/pc_x87_1212.asm) y el resumen de 300.000 cuentas al azar,
 * que tiene que ser el mismo en cualquier equipo y compilador. Contra un x87 de verdad se comprueba con tools/pc_prueba_x87.c y tools/pc_prueba_x87i.c. */
#include <stdio.h>
#include <string.h>
#include "../src/apps/pc_maq.h"
static struct pc_maq M; static uint8_t RAM[4096 * 1024], K[4096]; static char T[8192]; static int mal;
#define RESUMEN 0xE09B386C679EC903ull
/* INT 21h: AH = 2 y 9 por INT 10h; lo demas, se para */
static const uint8_t MINI[] = { 0x80, 0xFC, 0x09, 0x74, 0x09, 0x80, 0xFC, 0x02, 0x74, 0x1A, 0xFB, 0xF4, 0xEB, 0xFC, 0x56, 0x50, 0x53, 0x89, 0xD6, 0xAC, 0x3C, 0x24, 0x74, 0x08, 0xB4, 0x0E, 0x31, 0xDB, 0xCD, 0x10, 0xEB, 0xF3, 0x5B, 0x58, 0x5E, 0xCF, 0x50, 0x53, 0x88, 0xD0, 0xB4, 0x0E, 0x31, 0xDB, 0xCD, 0x10, 0x5B, 0x58, 0xCF };
#define OK(c, ...) do { if (!(c)) { mal++; printf("  MAL (%d): ", __LINE__); printf(__VA_ARGS__); printf("\n%s\n", T); } } while (0)
static int sec(void *x, int u, uint32_t l, uint32_t n, uint8_t *b, int e) { (void)x; (void)u; (void)l; (void)n; (void)b; (void)e; return -1; }
static void corre(int perfil, size_t t)
{
    memset(&M, 0, sizeof M); M.sectores = sec; pcm_enciende(&M, &PC_PERFILES[perfil], RAM, sizeof RAM);
    for (int i = 0; i < 150; i++) (void)pcm_corre(&M, 10000);
    memcpy(RAM + 0x500, MINI, sizeof MINI); RAM[0x84] = 0; RAM[0x85] = 5; RAM[0x86] = RAM[0x87] = 0;
    memcpy(RAM + 0x20100, K, t); M.c.parado = 0; M.c.fl |= PF_I; for (int s = 0; s < 4; s++) { M.c.s[s].sel = 0x2000; M.c.s[s].base = 0x20000; } M.c.r[PC_SP].d = 0xFFF0; pcc_salta_a(&M.c, 0x2000, 0x100);
    for (int i = 0; i < 300; i++) (void)pcm_corre(&M, 10000);
    (void)pcm_texto(&M, T, sizeof T);
}
static uint64_t R = 88172645463325252ull; static uint64_t rn(void) { R ^= R << 13; R ^= R >> 7; R ^= R << 17; return R; }
static uint64_t H = 1469598103934665603ull; static void h(uint64_t v) { for (int i = 0; i < 8; i++) { H = (H ^ (v & 255)) * 1099511628211ull; v >>= 8; } }
static struct f80 azar(void)
{
    struct f80 a; uint64_t k = rn(); a.m = rn() | 1ull << 63; if (k % 7 == 1) a.m = (a.m & ~0ull << (k >> 8 & 63)) | 1ull << 63;
    a.se = (uint16_t)((k >> 20 & 1) << 15 | (k % 5 == 0 ? k >> 24 & 0x7FFF : 16383 + (k >> 24) % 21 - 10)); if (k % 37 == 0) { a.m = 0; a.se &= 0x8000; } if (k % 37 == 1) a.se &= 0x8000;
    return a;
}
int main(void)
{
    FILE *f = fopen("tests/pc_x87_1212.dat", "rb"); size_t t = f ? fread(K, 1, sizeof K, f) : 0; if (f) fclose(f);
    if (t < 400) { puts("test_pc_x87_1212: falta tests/pc_x87_1212.dat"); return 1; }
    corre(PCP_VGA, t);
    OK(strstr(T, "386") && strstr(T, "y coprocesador"), "la BIOS lo dice"); OK(strstr(T, "Coprocesador: 387"), "lo encuentra"); OK(strstr(T, "Pi: 314159265358979324"), "pi"); OK(strstr(T, "Cuentas: bien"), "cuentas");
    OK(strstr(T, "Estado: bien"), "FSAVE y FRSTOR"); OK(strstr(T, "Errores: bien"), "IRQ 13"); OK(strstr(T, "Tareas: bien"), "TS e INT 7");
    corre(PCP_CLASSIC, t); OK(strstr(T, "Sin coprocesador"), "el Classic no tiene");
    for (int i = 0; i < 300000; i++) {
        struct f80 a = azar(), b = azar(), q = { 0, 0 }, p = { 0, 0 }; uint64_t k = rn(); struct fx x = { (uint16_t)(0x7F | (k >> 8 & 3) << 10 | (k >> 10 & 3 ? 3 : 2) << 8), 0 }; int64_t v = 0; uint32_t w = 0; uint64_t d = 0; int r = 0;
        switch (k % 19) {
        case 0: r = fx_suma(&x, a, b, 0, &q); break; case 1: r = fx_suma(&x, a, b, 1, &q); break; case 2: r = fx_mul(&x, a, b, &q); break; case 3: r = fx_div(&x, a, b, &q); break; case 4: r = fx_raiz(&x, a, &q); break;
        case 5: fx_compara(&x, a, b, 0); break; case 6: r = fx_resto(&x, a, b, (int)(k >> 12 & 1), &q); break; case 7: r = fx_entero(&x, a, &q); break; case 8: r = fx_escala(&x, a, b, &q); break; case 9: r = fx_extrae(&x, a, &q, &p); break;
        case 10: r = fx_a32(&x, a, &w); break; case 11: r = fx_a64(&x, a, &d); break; case 12: r = fx_aint(&x, a, k >> 12 & 1 ? 64 : 32, 0, &v); break; case 13: r = fx_seno(&x, a, &q, &p); break; case 14: r = fx_tan(&x, a, &q); break;
        case 15: r = fx_atan(&x, a, b, &q); break; case 16: if ((a.se & 0x7FFF) > 16382) a.se = (uint16_t)((a.se & 0x8000) | 16382); r = fx_2xm1(&x, a, &q); break; case 17: r = fx_yl2x(&x, a, b, 0, &q); break; default: q = fx_const(&x, (int)(k >> 12 & 255) % 7); break;
        }
        h(q.m); h(q.se); h(p.m); h(p.se); h((uint64_t)v ^ w ^ d); h((uint64_t)x.ex << 1 | (unsigned)r);
    }
    OK(H == RESUMEN, "resumen de las cuentas: %016llX", (unsigned long long)H);
    if (mal) { puts("test_pc_x87_1212: MAL"); return 1; }
    puts("test_pc_x87_1212: OK (387: deteccion, cuentas, errores por la IRQ 13, estado y 300.000 cuentas iguales en todos los equipos)");
    return 0;
}
