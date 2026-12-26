/* SOMA_1216_PC_TECLADO: el teclado, usado como los instaladores y controladores de los 90 (tests/asm/pc_tecl_1216.asm). Lo encontro el instalador de MS-DOS 6.22. */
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
    for (int i = 0; i < 150; i++) (void)pcm_corre(&M, 10000);
    memcpy(RAM + 0x500, MINI, sizeof MINI); RAM[0x84] = 0; RAM[0x85] = 5; RAM[0x86] = RAM[0x87] = 0;
    memcpy(RAM + 0x20100, K, t); M.c.parado = 0; M.c.fl |= PF_I; for (int s = 0; s < 4; s++) { M.c.s[s].sel = 0x2000; M.c.s[s].base = 0x20000; } M.c.r[PC_SP].d = 0xFFF0; pcc_salta_a(&M.c, 0x2000, 0x100);
    for (int i = 0; i < 100; i++) (void)pcm_corre(&M, 10000);
    (void)pcm_texto(&M, T, sizeof T);
}
int main(void)
{
    static const uint8_t C[4] = { 0x1E, 0x2E, 0x1C, 0x3D };
    FILE *f = fopen("tests/pc_tecl_1216.dat", "rb"); size_t t = f ? fread(K, 1, sizeof K, f) : 0; if (f) fclose(f);
    if (t < 300) { puts("test_pc_tecl_1216: falta tests/pc_tecl_1216.dat"); return 1; }
    for (int p = PCP_VGA; p <= PCP_TURBO; p++) {
        corre(p, t); OK(strstr(T, "Listo"), "%s: preguntas al teclado", PC_PERFILES[p].nombre);
        for (int k = 0; k < 4; k++) for (int a = 1; a >= 0; a--) { pcm_tecla(&M, C[k], 0, a); for (int i = 0; i < 6; i++) (void)pcm_corre(&M, 10000); }
        (void)pcm_texto(&M, T, sizeof T); OK(strstr(T, "Teclado: bien"), "%s: las teclas", PC_PERFILES[p].nombre);
    }
    if (mal) { puts("test_pc_tecl_1216: MAL"); return 1; }
    puts("test_pc_tecl_1216: OK (identificacion, byte de ordenes, luces, INT 15h 4Fh e INT 9 propia)");
    return 0;
}
