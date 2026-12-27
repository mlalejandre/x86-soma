/* SOMA_1243_APPLE_1_Y_II: el Apple 1 y el Apple II con sus ROM de prueba propias (tests/ap_rom_1243.dat): el terminal, el teclado, la tarjeta de lenguaje, los mandos, el altavoz,
 * arrancar de un disquete (en orden de DOS, de ProDOS y grupo a grupo), leerlo y escribirlo como lo hace el DOS, y las tres clases de imagen. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ap_maq.h"
static int fallos, tarda; static struct ap_maq *M; static uint8_t ram[AP_RAM], rom[12800], dat[2560], D[2][232960]; static uint32_t nd;
#define OK(x) do { if (!(x)) { static char t[2000]; ap_informe(M, t, sizeof t); printf("test_apple_1243: FALLO linea %d: %s\n%s\n", __LINE__, #x, t); if (++fallos > 10) exit(1); } } while (0)
static int sectores(void *x, int u, uint32_t lba, uint32_t n, uint8_t *b, int esc) { static int va; (void)x; if (tarda && ++va % 3) return 1; if ((lba + n) * 512 > nd) return -1; if (esc) memcpy(D[u] + lba * 512, b, n * 512); else memcpy(b, D[u] + lba * 512, n * 512); return 0; }
static void corre(int ms) { while (ms-- > 0) { uint32_t f, us = 1000; while (ap_corre(M, us, &f)) us = f; } }
static uint8_t lee(uint16_t a) { return M->c.lee(M, a); }
/* como el DOS: espera un grupo, y escribe uno cada 32 ciclos */
static uint8_t grupo(void) { for (int i = 0; i < 1000; i++) { uint8_t v = lee(0xC0EC); M->t += 7; if (v & 0x80) return v; } return 0; }
static void pon(uint8_t v) { M->c.esc(M, 0xC0ED, v); (void)lee(0xC0EC); M->t += 32; }
static void pista(int p) { uint8_t f = 0; lee(0xC0E9); for (int i = 0; i < 80; i++) { lee((uint16_t)(0xC0E1 + ((p * 2 < M->d[M->unidad].media ? M->d[M->unidad].media - 1 : p * 2 > M->d[M->unidad].media ? M->d[M->unidad].media + 1 : f) & 3) * 2)); for (int k = 0; k < 4; k++) lee((uint16_t)(0xC0E0 + k * 2)); if (M->d[M->unidad].media == p * 2) break; } }
static int busca(int s) { for (int v = 0; v < 40000; v++) { if (grupo() != 0xD5 || grupo() != 0xAA || grupo() != 0x96) continue; uint8_t c[8]; for (int i = 0; i < 8; i++) c[i] = grupo(); if (((c[4] << 1 | 1) & c[5]) == s) { OK(((c[2] << 1 | 1) & c[3]) == M->d[M->unidad].media / 2 && ((c[0] << 1 | 1) & c[1]) == 254); return 1; } } return 0; }
static void enciende(int mod, int n280, int modo) { memset(M, 0, sizeof *M); M->sectores = sectores; M->factor = 1; ap_disco(M, 0, (uint32_t)n280, modo); ap_disco(M, 1, (uint32_t)n280, modo); OK(!ap_enciende(M, mod, ram, mod == AP_UNO ? dat : rom, mod == AP_UNO ? 256 : 12288)); }
static int g_fotos, g_malas; static void al_cuadro(void *x) { (void)x; g_fotos++; if (M->linea != 192) g_malas++; }
int main(void)
{
    M = calloc(1, sizeof *M); FILE *f = fopen("tests/ap_rom_1243.dat", "rb"); if (!f || fread(dat, 1, sizeof dat, f) != sizeof dat) return 2; fclose(f); memcpy(rom + 10240, dat + 256, 2048); static uint32_t px[AP_W * AP_H];
    /* el Apple 1: escribe, enseña lo que se teclea y salta al BASIC si se le pide */
    enciende(AP_UNO, 0, 0); corre(300); OK(!memcmp(M->txt[0], "SOMA ", 5) && M->txt[1][0] == '>'); OK(ap_tecla(M, 'h') && !ap_tecla(M, 'o')); corre(60); OK(ap_tecla(M, 'I')); corre(60); OK(!memcmp(M->txt[1], ">HI ", 4) && M->cx == 3);
    for (int i = 0; i < 30; i++) { OK(ap_tecla(M, 13)); corre(60); } OK(ap_tecla(M, 'Z')); corre(60); OK(M->txt[23][0] == 'Z' && M->txt[22][0] == ' ' && M->txt[0][0] == ' '); ap_imagen(M, px); OK(px[AP_W * 368 + 2] == 0xFFFFFF && px[0] == 0);
    { static uint8_t r[256 + 4096]; memcpy(r, dat, 256); r[256] = 0xE6; r[257] = 0x40; r[258] = 0x4C; r[259] = 0; r[260] = 0xE0; memset(M, 0, sizeof *M); M->factor = 4; OK(!ap_enciende(M, AP_UNO, ram, r, sizeof r)); corre(300); OK(ap_tecla(M, 'B')); corre(60); uint8_t a = ram[0x40]; corre(5); OK(ram[0x40] != a); }
    /* el Apple II sin disquete: tarjeta de lenguaje, mandos, altavoz, teclado y RESET */
    enciende(AP_DOS, 0, 0); M->mx = 32768; M->bot = 1; corre(100); OK(!memcmp(ram + 0x400, "\xD3\xCF\xCD\xC1\xA0", 5)); OK(ram[0x10] == 0xA5 && ram[0x11] == 0x5A && ram[0x12] == rom[0]); OK(ram[0x13] > 60 && ram[0x13] < 140 && (ram[0x14] & 0x80));
    { int s = 0; for (uint32_t i = 1; i < M->son_n; i++) s += M->son[i] > 0 && M->son[i - 1] <= 0; OK(s > 15 && s < 25 && M->son_n > 2000); }
    OK(ap_tecla(M, 'q')); corre(5); OK(ram[0x480] == 0xD1 && !(M->tecla & 0x80)); ap_imagen(M, px); OK(px[2 + AP_W * 2] == 0xFFFFFF || px[4] == 0xFFFFFF); M->pant = 1; ap_imagen(M, px); { int v = 0; for (uint32_t i = 0; i < AP_W * AP_H; i++) v += px[i] == 0x4CF07A; OK(v > 100); } M->pant = 0;
    ram[0x480] = 0; OK(ap_tecla(M, 0x80)); corre(100); OK(!memcmp(ram + 0x400, "\xD3\xCF\xCD\xC1\xA0", 5) && ram[0x480] == 0xA0); OK(M->rd[0xC6] == 0);
    /* arrancar, y leer los 16 sectores de la pista 0 con un programa de verdad */
    for (int c = 0; c < 6; c++) {
        tarda = c & 1; int modo = c / 2; nd = 143360; for (int u = 0; u < 2; u++) for (uint32_t i = 0; i < nd; i++) D[u][i] = (uint8_t)(i * 7 + (i >> 8) * 13 + u); memcpy(D[0], dat + 2304, 256);
        if (modo == 2) {      /* una imagen grupo a grupo, hecha con la propia maquina */
            static uint8_t N[232960]; enciende(AP_DOS, 280, 0); corre(300); for (int p = 0; p < 35; p++) { pista(p); (void)grupo(); corre(1); (void)busca(0); OK(M->d[0].pista == p); memset(N + p * 6656, 0xFF, 6656); memcpy(N + p * 6656, M->d[0].n, 6400); } memcpy(D[0], N, sizeof N); nd = 232960;
        }
        enciende(AP_DOS, modo == 2 ? 455 : 280, modo == 1 ? 2 : 0); ram[0x24] = 0; corre(1500); OK(ram[0x20] == (uint8_t)(1 + ((0x20 & 2) ? 0xFF : 0)) && ram[0x800] == 2 && ram[0x24] == 0xFF && M->c.pc > 0x800 && M->c.pc < 0x900);
        { static const uint8_t DO[16] = { 0, 7, 14, 6, 13, 5, 12, 4, 11, 3, 10, 2, 9, 1, 8, 15 }; int l = modo == 1 ? 8 : DO[1]; if (modo < 2) OK(!memcmp(ram + 0x900, D[0] + l * 256, 256)); }
        OK((M->modos & 9) == 8); ap_imagen(M, px); if (modo == 2) continue;
        /* escribir un sector como lo escribe el DOS: busca su cabecera y suelta los grupos seguidos. Y luego se vuelve a leer, y esta en la imagen */
        pista(17); OK(M->d[0].media == 34); (void)grupo(); corre(1); OK(busca(5)); OK(grupo() == 0xDE && grupo() == 0xAA); static struct ap_disco q; q = M->d[0]; uint32_t k = 0; int l = modo == 1 ? 10 : 5; (void)l;
        for (k = 0; k < q.largo && !(q.n[k] == 0xD5 && q.n[k + 1] == 0xAA && q.n[k + 2] == 0x96 && ((q.n[k + 7] << 1 | 1) & q.n[k + 8]) == 9); k++) { }      /* los del sector 9, encima del 5 */
        M->t += 60; lee(0xC0ED); lee(0xC0EE); M->c.esc(M, 0xC0EF, 0xFF); (void)lee(0xC0EC); M->t += 40; for (int i = 0; i < 4; i++) { M->c.esc(M, 0xC0ED, 0xFF); (void)lee(0xC0EC); M->t += 40; }
        for (uint32_t i = 0; i < 349; i++) pon(q.n[k + 21 + i]);
        lee(0xC0EE); lee(0xC0EC); OK(busca(6) && busca(5)); { uint8_t v[3]; do v[0] = grupo(); while (v[0] != 0xD5); v[1] = grupo(); v[2] = grupo(); OK(v[1] == 0xAA && v[2] == 0xAD); for (int i = 0; i < 343; i++) OK(grupo() == q.n[k + 24 + (uint32_t)i]); }
        corre(500); int a = modo == 1 ? 8 + 2 : 5, b = modo == 1 ? 8 + 4 : 3; { static const uint8_t DO[16] = { 0, 7, 14, 6, 13, 5, 12, 4, 11, 3, 10, 2, 9, 1, 8, 15 }; if (modo == 0) { a = DO[5]; b = DO[9]; } } OK(!M->d[0].sucia && !memcmp(D[0] + 17 * 4096 + a * 256, D[0] + 17 * 4096 + b * 256, 256));
        for (uint32_t i = 256; i < nd; i++) if (i >> 8 != (uint32_t)(17 * 16 + a) && D[0][i] != (uint8_t)(i * 7 + (i >> 8) * 13)) { OK(!"ha tocado otro sector"); break; }
        lee(0xC0E8); corre(1200); OK(!M->motor);
    }
    /* SOMA_1255_CUADRO: la foto, una por cuadro y justo al acabar la imagen */
    { ap_disco(M, 0, 280, 0); M->cuadro = al_cuadro; uint64_t c0 = M->cuadros; g_fotos = g_malas = 0; corre(2000); OK(g_fotos == (int)(M->cuadros - c0) && g_fotos > 115 && g_fotos < 125 && !g_malas); M->cuadro = 0; }
    /* la segunda, protegida; y lo que no es un disquete */
    nd = 143360; ap_disco(M, 1, 280, 1); lee(0xC0EB); lee(0xC0ED); OK(lee(0xC0EE) == 0xFF); lee(0xC0EA); OK((lee(0xC0ED), lee(0xC0EE)) == 0); ap_disco(M, 0, 1600, 0); OK(!M->d[0].sect); OK(ap_enciende(M, AP_DOS, ram, rom, 256) == -1);
    if (fallos) return 1;
    printf("test_apple_1243: OK (Apple 1 y Apple II: terminal, tarjeta de lenguaje, altavoz y Disk II)\n"); return 0;
}
