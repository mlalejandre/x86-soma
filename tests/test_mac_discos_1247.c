/* SOMA_1247_MAC_DISCOS: los discos que ya estan puestos al encender se le anuncian al Mac hasta que los monta (antes, no: el disco duro no salia en el escritorio). El controlador,
 * como lo llama su tarea de cada medio segundo, con la lista de volumenes hecha a mano. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "mac_maq.h"
static int fallos; static struct mac_maq *M; static uint8_t sec[64 * 512]; static uint32_t lecturas;
#define OK(x) do { if (!(x)) { printf("test_mac_discos_1247: FALLO linea %d (%s): %s\n", __LINE__, M->p->corto, #x); if (++fallos > 20) exit(1); } } while (0)
static int sectores(void *x, int u, uint32_t lba, uint32_t n, uint8_t *b, int esc) { (void)x; (void)u; (void)lba; if (!esc) memset(b, 0, n * 512); lecturas++; return 0; }
static uint32_t avisa(uint32_t ms) { M->t += mac_us(ms * 1000); mad_hook(M, 5); return M->rd[0]; }
static uint32_t busca(uint32_t ms) { for (uint32_t i = 0; i < ms; i += 500) { uint32_t u = avisa(500); if (u) return u; } return 0; }
static void lee(uint32_t u) { uint32_t pb = 0x6000; M->ra[0] = pb; M->ra[1] = 0x6200; mac_e16(M, pb + 6, 0xA002); mac_e16(M, pb + 22, u); mac_e32(M, pb + 32, 0x7000); mac_e32(M, pb + 36, 512); mac_e16(M, pb + 44, 1); mac_e32(M, 0x6210, 1024); mad_hook(M, 2); OK(M->rd[0] == 0); }
int main(void)
{
    static const struct { int mod; const char *rom; uint32_t n; } S[3] = { { MACP_PLUS, "tests/mac_rom_1222.dat", 131072 }, { MACP_IICX, "tests/mac_rom_1226.dat", 262144 }, { MACP_512, "tests/mac_rom_1222.dat", 65536 } };
    uint8_t *ram = malloc((8u << 20) + MAI_MAS), *rom = malloc(524288); M = malloc(sizeof *M);
    for (int k = 0; k < 3; k++) {
        FILE *f = fopen(S[k].rom, "rb"); if (!f) return 2; memset(rom, 0, 524288); if (!fread(rom, 1, 524288, f)) return 2; fclose(f); const struct mac_perfil *p = &MAC_PERFILES[S[k].mod]; memset(M, 0, sizeof *M); M->sectores = sectores; M->sec = sec;
        mac_disco(M, 0, 0, 1600, 0); if (!p->viejo) { mac_disco(M, 2, 0, 40960, 0); mac_disco(M, 5, 0, 8192, 0); } else mac_disco(M, 1, 0, 800, 0);
        OK(!mac_enciende(M, S[k].mod, ram, p->ram_kb * 1024, rom, p->rom_n, 0)); uint32_t f_; for (int i = 0; i < 400; i++) (void)mac_corre(M, 10000, &f_);
        M->cubre = 0; mac_e32(M, 0x358, 0); M->ra[2] = 0x8000; mad_hook(M, 1); OK(!busca(5000));      /* sin ningun volumen montado, a esperar */
        mac_e32(M, 0x358, 0x9000); mac_e32(M, 0x9000, 0); mac_e16(M, 0x9000 + 72, 1);                 /* ya esta el del arranque, el disquete */
        if (p->viejo) { OK(busca(1000) == 2); OK(!busca(2000)); OK(busca(2000) == 2); mac_e32(M, 0x9000, 0x9100); mac_e32(M, 0x9100, 0); mac_e16(M, 0x9100 + 72, 2); OK(!busca(20000)); continue; }
        OK(busca(1000) == 3); OK(busca(1000) == 6); OK(!busca(1500)); OK(busca(2500) == 3);          /* los dos que faltan; y otra vez, porque nadie ha hecho caso */
        mac_e32(M, 0x9000, 0x9100); mac_e32(M, 0x9100, 0); mac_e16(M, 0x9100 + 72, 3); OK(busca(6000) == 6); lee(6); OK(!busca(30000));      /* el duro ya esta montado, y al otro ha ido a mirarlo */
        mac_e32(M, 0x9000, 0); OK(!busca(20000));                /* a la papelera: no vuelve solo */
        mac_disco(M, 0, 0, 0, 0); mac_e16(M, 0x9000 + 72, 3); mac_disco(M, 0, 0, 2880, 0); OK(busca(1000) == 1); lee(1); OK(!busca(9000));      /* el segundo disquete de un instalador */
    }
    free(M); free(ram); free(rom); if (fallos) return 1;
    puts("test_mac_discos_1247: OK (los discos puestos al encender se anuncian hasta que el Mac los monta)"); return 0;
}
