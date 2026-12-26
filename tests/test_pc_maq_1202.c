/* SOMA_1202_PC_MAQUINA: el ordenador de SOMA PC entero, sin SOMA alrededor: la BIOS arranca de un disquete de prueba
 * (tests/asm/pc_prog_1202.asm) que usa memoria, equipo, discos, reloj y teclado como lo hace DOS; los sectores llegan tarde (como en
 * el proceso aislado); el tiempo va a su ritmo; sin disco, lo dice y espera; y la imagen, con su cursor. Con PC_DOS=imagen.img, ademas
 * arranca ese DOS y escribe un archivo. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../src/apps/pc_maq.h"
#include "pc_prog_1202.h"
static struct pc_maq M; static uint8_t *ram, *img; static uint32_t img_n; static int tarde, pedidos, fallos; static char T[4096]; static uint32_t px[PC_IMG_W * PC_IMG_H];
#define OK(x) do { if (!(x)) { printf("test_pc_maq_1202: FALLO linea %d: %s\n%s\n", __LINE__, #x, T); fallos++; } } while (0)
static int sec(void *x, int u, uint32_t l, uint32_t n, uint8_t *b, int e)
{
    (void)x; (void)u;
    if (tarde && !(++pedidos & 1)) return 1;          /* una de cada dos veces, «aun no» */
    if ((l + n) * 512u > img_n) return -1;
    if (e) memcpy(img + l * 512u, b, n * 512u); else memcpy(b, img + l * 512u, n * 512u);
    return 0;
}
static void corre(double s) { for (double t = 0; t < s; t += .01) while (pcm_corre(&M, 10000)) { } pcm_texto(&M, T, sizeof T); }
static void tecla(uint8_t c) { pcm_tecla(&M, c, 0, 1); corre(.03); pcm_tecla(&M, c, 0, 0); corre(.03); }

int main(void)
{
    const struct pc_perfil *p = &PC_PERFILES[PCP_CLASSIC];
    uint32_t rn = p->ram_kb * 1024u;
    ram = (uint8_t *)malloc(rn); img_n = 1440 * 1024; img = (uint8_t *)calloc(1, img_n); if (!ram || !img) return 2;
    M.sectores = sec; M.hora0 = 1798288496;            /* 26-12-2026, 12:34:56 */
    /* sin disco */
    pcm_enciende(&M, p, ram, rn); corre(2);
    OK(strstr(T, "SOMA PC BIOS")); OK(strstr(T, "640 KB correcta")); OK(strstr(T, "No hay ning")); OK(M.c.parado);
    /* se mete el disquete y se pulsa una tecla */
    memcpy(img, PC_PROG, sizeof PC_PROG); tarde = 1;
    pcm_disco(&M, 0, img_n / 512, 0); tecla(0x39); corre(1);
    OK(strstr(T, "HOLA 0280 0061 4F12 0102 0001")); OK(strstr(T, "TECLAS"));
    /* a; Mayus+A; Ctrl+C; F1; flecha arriba (gris); Alt+X; Bloq Mayus y b */
    tecla(0x1E); pcm_tecla(&M, 0x2A, 0, 1); tecla(0x1E); pcm_tecla(&M, 0x2A, 0, 0); pcm_tecla(&M, 0x1D, 0, 1); tecla(0x2E); pcm_tecla(&M, 0x1D, 0, 0);
    tecla(0x3B); pcm_tecla(&M, 0x48, 1, 1); corre(.05); pcm_tecla(&M, 0x48, 1, 0); pcm_tecla(&M, 0x38, 0, 1); tecla(0x2D); pcm_tecla(&M, 0x38, 0, 0); tecla(0x3A); tecla(0x30); corre(.2);
    OK(strstr(T, "TECLAS 1E61 1E41 2E03 3B00 4800 2D00 3042"));
    tecla(0x1C); corre(1);
    OK(strstr(T, "0000 IGUAL 0104 0101"));
    OK(!memcmp(img + 512, img + 1024, 512));
    /* parada en HLT, un segundo de maquina cuesta 18 interrupciones, no 330.000 instrucciones */
    uint64_t h = M.c.hechas, t = M.t; corre(1); OK(M.c.hechas - h < 2000 && M.t - t > PC_HZ * 99 / 100 && M.t - t < PC_HZ * 102 / 100);
    /* los tics de la BIOS van con la hora */
    { uint32_t k = ram[0x46C] | (uint32_t)ram[0x46D] << 8 | (uint32_t)ram[0x46E] << 16; double s = k * 65536.0 / PC_HZ, q = 12 * 3600 + 34 * 60 + 56 + M.t / (double)PC_HZ; OK(s > q - 1.5 && s < q + 1.5); }
    { int y, mo, d, hh, mi, s, ds; pcm_fecha(&M, &y, &mo, &d, &hh, &mi, &s, &ds); OK(y == 2026 && mo == 12 && d == 26 && hh == 12 && ds == 6); }
    /* la imagen: el cursor parpadea y hay letras en gris */
    { int w, a; uint32_t n = 0, m = 0; pcm_imagen(&M, px, &w, &a, 0); OK(w == 720 && a == 400); for (int i = 0; i < w * a; i++) n += px[i] == 0xAAAAAA; pcm_imagen(&M, px, &w, &a, 8); for (int i = 0; i < w * a; i++) m += px[i] == 0xAAAAAA; OK(n > 1000 && n - m == 18); }
    /* Ctrl+Alt+Supr reinicia */
    pcm_tecla(&M, 0x1D, 0, 1); pcm_tecla(&M, 0x38, 0, 1); pcm_tecla(&M, 0x53, 0, 1); corre(1.5); OK(strstr(T, "HOLA"));
    /* geometrias */
    { struct pc_maq *m = &M; pcm_disco(m, 1, 720, 1); OK(m->d[1].cil == 40 && m->d[1].cab == 2 && m->d[1].sec == 9); pcm_disco(m, 1, 9999, 0); OK(!m->d[1].total);
      pcm_disco(m, 2, 65536, 0); OK(m->d[2].cab == 16 && m->d[2].sec == 63 && m->d[2].cil == 65);
      uint8_t s[512] = { 0 }; s[510] = 0x55; s[511] = 0xAA; uint8_t *q = s + 446; q[1] = 1; q[2] = 1; q[4] = 6; q[5] = 3; q[6] = 17; q[8] = 17; pcm_geometria(&m->d[2], s); OK(m->d[2].cab == 4 && m->d[2].sec == 17 && m->d[2].cil == 963); }
    if (getenv("PC_DOS")) {
        FILE *f = fopen(getenv("PC_DOS"), "rb"); if (!f) return 2;
        img_n = (uint32_t)fread(img, 1, img_n, f); fclose(f); memset(&M, 0, sizeof M); M.sectores = sec; M.hora0 = 1798288496; M.arranque = 0;
        pcm_disco(&M, 0, img_n / 512, 0); pcm_enciende(&M, p, ram, rn); corre(60); puts(T); OK(strstr(T, "A:\\>"));
    }
    free(ram); free(img);
    if (fallos) return 1;
    printf("test_pc_maq_1202: OK (la BIOS arranca, y discos, reloj, teclado y pantalla responden)\n");
    return 0;
}
