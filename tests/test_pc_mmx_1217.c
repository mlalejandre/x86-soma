/* SOMA_1217_PC_286_MMX: el 286 (tests/asm/pc_286_1217.asm: como se le reconoce, LOADALL, modo protegido y vuelta) y el Pentium MMX: el programa del Pentium
 * (pc_586_1213.asm) y el resumen de 400.000 cuentas MMX. Contra un procesador de verdad, tools/pc_prueba_mmx.c. */
#include <stdio.h>
#include <string.h>
#include "../src/apps/pc_maq.h"
static struct pc_maq M; static uint8_t RAM[65536 * 1024], K[4096]; static char T[8192]; static int mal;
#define RESUMEN 0x4D312D3D9EDE7C9Bull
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
static size_t lee(const char *r) { FILE *f = fopen(r, "rb"); size_t t = f ? fread(K, 1, sizeof K, f) : 0; if (f) fclose(f); return t; }
int main(void)
{
    size_t t = lee("tests/pc_286_1217.dat"); if (t < 300) { puts("test_pc_mmx_1217: falta tests/pc_286_1217.dat"); return 1; }
    corre(PCP_286, t); OK(strstr(T, "286: bien"), "el 286"); OK(strstr(T, "LOADALL: bien"), "LOADALL"); OK(strstr(T, "Protegido: bien"), "modo protegido");
    t = lee("tests/pc_586_1213.dat"); corre(PCP_MMX, t); OK(strstr(T, "GenuineIntel Pentium") && strstr(T, "65536") && strstr(T, "\n200") && strstr(T, "Todo bien"), "Pentium MMX");
    OK(M.c.nivel == PCN_586M, "nivel");
    {   /* todas las MMX, de registro a registro, sobre valores que se van mezclando */
        static const uint8_t OP[] = { 0x60, 0x61, 0x62, 0x63, 0x64, 0x65, 0x66, 0x67, 0x68, 0x69, 0x6A, 0x6B, 0x74, 0x75, 0x76, 0xD1, 0xD2, 0xD3, 0xD5, 0xD8, 0xD9, 0xDB, 0xDC, 0xDD, 0xDF, 0xE1, 0xE2, 0xE5, 0xE8, 0xE9, 0xEB, 0xEC, 0xED, 0xEF, 0xF1, 0xF2, 0xF3, 0xF5, 0xF8, 0xF9, 0xFA, 0xFC, 0xFD, 0xFE };
        uint64_t R = 88172645463325252ull, H = 1469598103934665603ull; struct pcc *c = &M.c; c->cr0 &= ~12u;
        for (int i = 0; i < 400000; i++) {
            R ^= R << 13; R ^= R >> 7; R ^= R << 17; uint32_t g = R >> 20 & 7, b = R >> 24 & 7; if (i % 3 == 0) c->fpu.r[g].m = R;
            if (i % 7 == 0) c->fpu.r[b].m = R >> 40 & 0x4F;
            RAM[0x600] = 0x0F; RAM[0x601] = OP[(R >> 32) % sizeof OP]; RAM[0x602] = (uint8_t)(0xC0 | g << 3 | b); c->parado = 0; c->fl &= ~(uint32_t)PF_I; pcc_salta_a(c, 0, 0x600); (void)pcc_corre(c, 1);
            for (int k = 0; k < 8; k++) H = (H ^ c->fpu.r[k].m) * 1099511628211ull;
        }
        OK(H == RESUMEN, "resumen de las cuentas MMX: %016llX", (unsigned long long)H); OK(c->fpu.hay == 0xFF && !c->fpu.top, "los registros del coprocesador");
        RAM[0x601] = 0x77; pcc_salta_a(c, 0, 0x600); (void)pcc_corre(c, 1); OK(!c->fpu.hay, "EMMS");
    }
    if (mal) { puts("test_pc_mmx_1217: MAL"); return 1; }
    puts("test_pc_mmx_1217: OK (286: LOADALL, modo protegido y vuelta; Pentium MMX: 200 MHz, 64 MB y sus instrucciones)");
    return 0;
}
