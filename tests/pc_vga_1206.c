/* SOMA_1206_PC_VGA: arranca una escena en SOMA PC y deja la pantalla en PPM: pc_vga_1206 DISQUETE SALIDA. Para tools/pc_prueba_vga.py */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../src/apps/pc_maq.h"
static struct pc_maq M; static uint8_t D[8192]; static uint32_t px[PC_IMG_W * PC_IMG_H];
static int sec(void *x, int u, uint32_t l, uint32_t n, uint8_t *b, int e) { (void)x; (void)u; if (e || (l + n) * 512 > sizeof D) return -1; memcpy(b, D + l * 512, n * 512); return 0; }
int main(int argc, char **av)
{
    if (argc < 3) return 2;
    FILE *f = fopen(av[1], "rb"); if (!f || fread(D, 1, sizeof D, f) < 512) return 2;
    fclose(f);
    static struct pc_perfil q; q = PC_PERFILES[0]; q.ipms = 20000; uint8_t *ram = malloc(q.ram_kb * 1024u); M.sectores = sec; pcm_disco(&M, 0, 2880, 1); pcm_enciende(&M, &q, ram, q.ram_kb * 1024u);
    for (int i = 0; i < 300; i++) (void)pcm_corre(&M, 10000);
    int w, h; pcm_imagen(&M, px, &w, &h, 0);
    f = fopen(av[2], "wb"); if (!f) return 2;
    fprintf(f, "P6 %d %d 255\n", w, h); for (int i = 0; i < w * h; i++) { uint8_t c[3] = { (uint8_t)(px[i] >> 16), (uint8_t)(px[i] >> 8), (uint8_t)px[i] }; fwrite(c, 3, 1, f); }
    fclose(f); free(ram); return 0;
}
