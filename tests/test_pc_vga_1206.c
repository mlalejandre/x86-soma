/* SOMA_1206_PC_VGA: la VGA y el raton de SOMA PC. Las escenas de tests/asm/pc_vga_1206.asm (los modos de la BIOS, Mode X, los cuatro modos de
 * escritura, paginas, pantalla partida, paletas) se compararon punto por punto con la VGA de QEMU (tools/pc_prueba_vga.py) y aqui se guarda el
 * resumen de cada pantalla; aparte, lo que QEMU no hace (la panoramica por puntos, la mascara del DAC) y el raton (INT 33h, su IRQ, su flecha). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../src/apps/pc_maq.h"
static struct pc_maq M; static uint8_t D[1474560], RAM[640 * 1024]; static uint32_t px[PC_IMG_W * PC_IMG_H], p2[PC_IMG_W * PC_IMG_H]; static int mal;
#define OK(c, ...) do { if (!(c)) { mal++; printf("  MAL (%d): ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)
static int sec(void *x, int u, uint32_t l, uint32_t n, uint8_t *b, int e) { (void)x; (void)u; if (e || (l + n) * 512 > sizeof D) return -1; memcpy(b, D + l * 512, n * 512); return 0; }
static struct pc_perfil Q;
static void arranca(int escena, int ms)
{
    D[3] = (uint8_t)escena; memset(&M, 0, sizeof M); Q = PC_PERFILES[0]; Q.ipms = 20000; M.sectores = sec; pcm_disco(&M, 0, 2880, 1); pcm_enciende(&M, &Q, RAM, sizeof RAM);
    for (int i = 0; i < ms; i += 10) (void)pcm_corre(&M, 10000);
}
static uint32_t firma(const uint32_t *p, int n) { uint32_t h = 2166136261u; for (int i = 0; i < n; i++) h = (h ^ (p[i] & 0xFFFFFF)) * 16777619u; return h; }
static uint16_t w(uint32_t d) { return (uint16_t)(RAM[d] | RAM[d + 1] << 8); }
int main(int argc, char **av)
{
    static const struct { int w, h; uint32_t f; } E[15] = {
#include "pc_vga_1206.h"
    };
    FILE *f = fopen("tests/pc_vga_1206.dat", "rb"); if (!f || fread(D, 1, 4096, f) != 4096) { puts("test_pc_vga_1206: falta tests/pc_vga_1206.dat"); return 1; }
    fclose(f);
    for (int i = 0; i < 15; i++) {                       /* la 14 es la del raton */
        int an, al; arranca(i < 14 ? i : 15, 1500); pcm_imagen(&M, px, &an, &al, 0); uint32_t h = firma(px, an * al);
        if (argc > 1 && !strcmp(av[1], "genera")) { printf("        { %d, %d, 0x%08X },\n", an, al, h); continue; }
        OK(an == E[i].w && al == E[i].h && h == E[i].f, "escena %d: %dx%d 0x%08X", i, an, al, h);
    }
    if (argc > 1) return 0;
    int an, al;
    /* la panoramica: 3 puntos de 320 a la izquierda, en EGA y en Mode X */
    for (int k = 0; k < 2; k++) {
        arranca(k ? 7 : 9, 1500); pcm_imagen(&M, px, &an, &al, 0); M.attr[19] = k ? 6 : 3; pcm_imagen(&M, p2, &an, &al, 0); int n = 0;
        for (int y = 0; y < al; y++) for (int x = 0; x + 6 < an; x++) n += p2[y * an + x] != px[y * an + x + 6];
        OK(!n && memcmp(px, p2, (size_t)(an * al) * 4), "panoramica %d: %d puntos", k, n);
    }
    /* la mascara del DAC y leer la paleta */
    arranca(10, 1500); pcv_out(&M, 0x3C6, 0x0F); pcm_imagen(&M, px, &an, &al, 0); OK(px[0x35 * 2] == px[5 * 2], "mascara"); pcv_out(&M, 0x3C6, 0xFF); pcm_imagen(&M, px, &an, &al, 0); OK(px[0x35 * 2] != px[5 * 2], "sin mascara");
    pcv_out(&M, 0x3C7, 9); { uint8_t a = pcv_in(&M, 0x3C9), b = pcv_in(&M, 0x3C9), c = pcv_in(&M, 0x3C9), d = pcv_in(&M, 0x3C9); OK(a == 2 && b == 9 && c == 54 && d == 2, "paleta leida: %d %d %d %d", a, b, c, d); }
    /* la proteccion de los registros 0-7 del CRTC */
    pcv_out(&M, 0x3D4, 0x11); pcv_out(&M, 0x3D5, 0x8E); pcv_out(&M, 0x3D4, 1); pcv_out(&M, 0x3D5, 0x55); OK(pcv_in(&M, 0x3D5) == 79, "crtc protegido");
    /* la foto, justo al acabar la pantalla */
    for (int i = 0; i < 200; i++) { uint32_t v = pcv_retrazo(&M, 16000); if (v < 16000) { (void)pcm_corre(&M, v + 5); OK(pcv_in(&M, 0x3DA) & 1, "retrazo %u", v); } (void)pcm_corre(&M, 16000 - v + 77); }
    /* el raton */
    arranca(14, 1500);
    OK(w(0x620) == 0x5A5A && w(0x600) == 0xFFFF && w(0x602) == 2, "INT 33h: %04X %04X %04X", w(0x620), w(0x600), w(0x602));
    pcm_raton(&M, 32768, 32768, 0); (void)pcm_corre(&M, 5000); OK(w(0x606) == 320 && w(0x608) == 100, "centro: %u,%u", w(0x606), w(0x608));
    pcm_raton(&M, 40960, 16384, 1); (void)pcm_corre(&M, 5000);
    OK(w(0x604) == 1 && w(0x606) == 400 && w(0x608) == 50 && (w(0x610) & 3) == 3 && w(0x612) == 1 && w(0x614) == 400 && w(0x616) == 50, "clic: %u en %u,%u; rutina %X %u %u,%u", w(0x604), w(0x606), w(0x608), w(0x610), w(0x612), w(0x614), w(0x616));
    pcm_raton(&M, 65535, 0, 2); (void)pcm_corre(&M, 5000); OK(w(0x604) == 2 && w(0x606) == 500 && w(0x608) == 0 && (w(0x610) & 0x0F) == 0x0F && w(0x618) >= 2, "tope: %u,%u %X", w(0x606), w(0x608), w(0x610));
    { uint16_t n = w(0x618); pcm_raton(&M, 65535, 0, 2); (void)pcm_corre(&M, 5000); OK(w(0x618) == n, "quieto no avisa"); }
    OK(pcr_usa(&M), "usa el raton");
    pcm_raton(&M, 32768, 32768, 0); (void)pcm_corre(&M, 5000); pcm_imagen(&M, px, &an, &al, 0); { int n = 0; for (int y = 200; y < 232; y++) for (int x = 320; x < 352; x++) n += px[y * an + x] == 0xFFFFFF; OK(n > 100 && n < 500 && px[0] == 0, "la flecha: %d", n); }
    /* SOMA_1257_RATON_JUEGOS: lo movido, con el puntero encerrado en un punto; contra el borde; y con un juego que lo devuelve al centro cada vez */
    { struct pc_raton *r = &M.raton; pcm_raton(&M, 32768, 32768, 0); r->x0 = r->x1 = 320; r->mx = r->my = 0; pcm_raton(&M, 32768 + 6554, 32768, 0); OK(r->mx == 64 && r->x == 320, "encerrado: %d", r->mx); r->x0 = 0; r->x1 = 639;
      pcm_raton(&M, 65535, 32768, 0); r->mx = 0; pcm_raton(&M, 65535, 32768, 0); OK(r->mx == 0, "quieto: %d", r->mx); pcm_raton_empuja(&M, 50, -30); pcm_raton(&M, 65535, 32768, 0); OK(r->mx == 50 && r->my == -30 && r->x == 639, "contra el borde: %d %d", r->mx, r->my);
      int giro = 0; for (int i = 0; i < 40; i++) { if (i >= 20) { giro += r->x - 320; pcm_raton_empuja(&M, 10, 0); } M.c.r[PC_AX].w = 4; M.c.r[PC_CX].w = 320; M.c.r[PC_DX].w = 100; pcr_int33(&M); if (i >= 20) pcm_raton_empuja(&M, 7, 0); pcm_raton(&M, 65535, 32768, 0); M.t += PC_HZ / 60; } OK(giro == 19 * 7, "vuelve al centro: %d", giro);
      M.t += 3ull * PC_HZ; pcm_raton(&M, 16384, 32768, 0); OK(r->x == 160, "y luego, donde esta: %d", r->x); }
    /* SOMA_1259_WINDOWS_95: las nubes, con DOS escribiendo su texto por detras: se ven las nubes */
    { M.raton.ver = 0; (void)pcv_modo(&M, 0x13, 1); for (uint32_t i = 0; i < 262144; i++) M.vga[i] = 0x2A; for (uint32_t i = 0; i < 32768; i += 2) { M.vram[i] = ' '; M.vram[i + 1] = 7; } M.gc[6] = 0x0F; M.crtc[9] = 0x40;
      int an = 0, al = 0; pcm_imagen(&M, px, &an, &al, 0); uint32_t igual = 0; for (int i = 0; i < an * al; i++) igual += px[i] == px[0]; OK(an == 640 && al == 400 && igual == 640 * 400 && px[0], "las nubes: %d x %d, %u iguales", an, al, igual); }
    /* los vectores que contestan y los que no, y el informe de un salto a la nada */
    { arranca(14, 1500); OK((M.ram[0x68 * 4 + 3]) == 0xF0 && !M.ram[0x60 * 4 + 3] && M.ram[0xE0 * 4 + 3] == 0xF0, "vectores"); static const uint8_t K[] = { 0xB8, 0x00, 0x43, 0xCD, 0x68, 0xCD, 0x60, 0xF4 }; memcpy(M.ram + 0x70000, K, sizeof K); M.c.parado = 0; pcc_salta_a(&M.c, 0x7000, 0); M.c.perd.hay = 0; (void)pcm_corre(&M, 100);
      static char inf[6000]; (void)pcm_informe(&M, inf, sizeof inf); OK(strstr(inf, "PERDIDO: desde 7000:0005 con INT 60 AX 4300 a 0000:0000") && strstr(inf, "68/4300@7000:0003"), "el informe: %s", inf); }
    if (mal) { printf("test_pc_vga_1206: %d MAL\n", mal); return 1; }
    puts("test_pc_vga_1206: OK (15 pantallas como la VGA de QEMU, panoramica, paletas, retrazo y raton)");
    return 0;
}
