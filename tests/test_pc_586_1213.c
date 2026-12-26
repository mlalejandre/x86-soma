/* SOMA_1213_PC_PENTIUM: los cuatro ordenadores con un mismo programa de DOS (tests/asm/pc_586_1213.asm): que procesador es, la memoria, el reloj CMOS con su
 * IRQ 8, la espera de la BIOS, la excepcion 16 y lo del Pentium. */
#include <stdio.h>
#include <string.h>
#include "../src/apps/pc_maq.h"
static struct pc_maq M; static uint8_t RAM[32768 * 1024], K[4096]; static char T[8192]; static int mal;
/* INT 21h: AH = 2 y 9 por INT 10h; lo demas, se para */
static const uint8_t MINI[] = { 0x80, 0xFC, 0x09, 0x74, 0x09, 0x80, 0xFC, 0x02, 0x74, 0x1A, 0xFB, 0xF4, 0xEB, 0xFC, 0x56, 0x50, 0x53, 0x89, 0xD6, 0xAC, 0x3C, 0x24, 0x74, 0x08, 0xB4, 0x0E, 0x31, 0xDB, 0xCD, 0x10, 0xEB, 0xF3, 0x5B, 0x58, 0x5E, 0xCF, 0x50, 0x53, 0x88, 0xD0, 0xB4, 0x0E, 0x31, 0xDB, 0xCD, 0x10, 0x5B, 0x58, 0xCF };
#define OK(c, ...) do { if (!(c)) { mal++; printf("  MAL (%d): ", __LINE__); printf(__VA_ARGS__); printf("\n%s\n", T); } } while (0)
static int sec(void *x, int u, uint32_t l, uint32_t n, uint8_t *b, int e) { (void)x; (void)u; (void)l; (void)n; (void)b; (void)e; return -1; }
static void corre(int perfil, size_t t)
{
    memset(&M, 0, sizeof M); M.sectores = sec; pcm_enciende(&M, &PC_PERFILES[perfil], RAM, sizeof RAM);
    for (int i = 0; i < 200; i++) (void)pcm_corre(&M, 10000);
    memcpy(RAM + 0x500, MINI, sizeof MINI); RAM[0x84] = 0; RAM[0x85] = 5; RAM[0x86] = RAM[0x87] = 0;
    memcpy(RAM + 0x20100, K, t); M.c.parado = 0; M.c.fl |= PF_I; for (int s = 0; s < 4; s++) { M.c.s[s].sel = 0x2000; M.c.s[s].base = 0x20000; } M.c.r[PC_SP].d = 0xFFF0; pcc_salta_a(&M.c, 0x2000, 0x100);
    for (int i = 0; i < 500; i++) (void)pcm_corre(&M, 10000);
    (void)pcm_texto(&M, T, sizeof T);
}
int main(void)
{
    static const char *const Q[3][4] = { { "386", "4096", "Aviso: bien", "Todo bien" }, { "GenuineIntel 486", "16384", "Excepcion 16: bien", "Todo bien" }, { "GenuineIntel Pentium", "32768", "\n133", "Todo bien" } };
    FILE *f = fopen("tests/pc_586_1213.dat", "rb"); size_t t = f ? fread(K, 1, sizeof K, f) : 0; if (f) fclose(f);
    if (t < 600) { puts("test_pc_586_1213: falta tests/pc_586_1213.dat"); return 1; }
    for (int p = PCP_VGA; p <= PCP_TURBO; p++) {
        corre(p, t); for (int k = 0; k < 4; k++) OK(strstr(T, Q[p - 1][k]), "%s: %s", PC_PERFILES[p].nombre, Q[p - 1][k]);
        OK(strstr(T, "Reloj: bien"), "%s: IRQ 8", PC_PERFILES[p].nombre);
    }
    if (mal) { puts("test_pc_586_1213: MAL"); return 1; }
    puts("test_pc_586_1213: OK (386, 486 y Pentium: CPUID, RDTSC, CMPXCHG8B, excepcion 16, 4, 16 y 32 MB y el reloj CMOS)");
    return 0;
}
