/* SOMA_1251_LISA: el Lisa con su ROM de prueba propia (tests/lisa_rom_1251.dat): la MMU y sus fallos de bus, el retorno de la pantalla, el numero de serie leido al compas, el COPS, la disquetera, el
 * ProFile, la paridad, el puerto serie, el altavoz y el raton; a una velocidad y a cuatro; con las dos clases de imagen de ProFile; y accesos al azar a todos sus registros */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "lisa_maq.h"
#define NF 419284u
#define NP (9728u * 532u)
static int fallos, tarda; static struct lisa_maq *M; static uint8_t *ram, rom[16384], flo[820 * 512], pro[84 + 9728 * 532 + 512], pram[256]; static uint32_t np; static char inf[4000];
#define OK(x) do { if (!(x)) { lisa_informe(M, inf, sizeof inf); printf("test_lisa_1251: FALLO linea %d: %s\n%s", __LINE__, #x, inf); if (++fallos > 8) exit(1); } } while (0)
static int sectores(void *x, int u, uint32_t l, uint32_t n, uint8_t *b, int esc)
{
    static int va; (void)x; if (tarda && ++va % 3) return 1;
    uint8_t *d = u ? pro : flo; uint32_t m = u ? (np + 511) / 512 : 819; if (!n || n > 64 || l + n > m || (u && u != 2)) { printf("test_lisa_1251: sector %u + %u fuera (%d)\n", l, n, u); fallos++; return -1; }
    if (esc) memcpy(d + l * 512, b, n * 512); else memcpy(b, d + l * 512, n * 512);
    return 0;
}
static uint32_t g(uint32_t a) { return (uint32_t)ram[a] << 24 | (uint32_t)ram[a + 1] << 16 | (uint32_t)ram[a + 2] << 8 | ram[a + 3]; }
static uint32_t R(int i) { return g(0x1000 + (uint32_t)i * 4); }
static uint32_t w(uint32_t a) { return (uint32_t)ram[a] << 8 | ram[a + 1]; }
static void p32(uint8_t *p, uint32_t v) { p[0] = (uint8_t)(v >> 24); p[1] = (uint8_t)(v >> 16); p[2] = (uint8_t)(v >> 8); p[3] = (uint8_t)v; }
static uint32_t suma(const uint8_t *p, uint32_t n) { uint32_t s = 0; for (uint32_t i = 0; i < n; i += 2) { s += (uint32_t)p[i] << 8 | p[i + 1]; s = s >> 1 | s << 31; } return s; }
static uint32_t lee32(const uint8_t *p) { return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3]; }
static void corre(int ms) { while (ms-- > 0) { uint32_t f, us = 1000; while (lisa_corre(M, us, &f)) us = f; M->son_n = 0; } }
static void discos(int dc)
{
    memset(flo, 0, sizeof flo); flo[0] = 4; flo[0x52] = 1; p32(flo + 0x40, 409600); p32(flo + 0x44, 9600); for (uint32_t i = 0; i < 409600; i++) flo[84 + i] = (uint8_t)(i * 7 + (i >> 9)); for (uint32_t i = 0; i < 9600; i++) flo[84 + 409600 + i] = (uint8_t)(i / 12 + i % 12);
    memset(pro, 0, sizeof pro); np = dc ? 84 + NP : NP; for (uint32_t b = 0; b < 9728; b++) for (uint32_t i = 0; i < 532; i++) pro[!dc ? b * 532 + i : i < 20 ? 84 + 9728 * 512 + b * 20 + i : 84 + b * 512 + i - 20] = (uint8_t)(b * 3 + i);
    if (dc) { pro[0] = 2; pro[0x52] = 1; p32(pro + 0x40, 9728 * 512); p32(pro + 0x44, 9728 * 20); }
}
static void enciende(uint32_t v, int dc) { discos(dc); memset(M, 0, sizeof *M); M->sectores = sectores; M->factor = v; lisa_disco(M, 0, 819, 0); lisa_disco(M, 2, (np + 511) / 512, 0); OK(!lisa_enciende(M, ram, rom, sizeof rom, 3850000000u, pram)); }
/* el marco de un fallo de bus: donde, con que instruccion y que PC deja */
static int marco(int k, uint32_t dir, uint32_t ir, uint32_t pc) { uint32_t a = 0x1200 + (uint32_t)k * 32; return g(a + 2) == dir && w(a + 6) == ir && g(a + 10) == pc; }
int main(void)
{
    M = calloc(1, sizeof *M); ram = malloc(LISA_RAM); FILE *f = fopen("tests/lisa_rom_1251.dat", "rb"); if (!f || fread(rom, 1, sizeof rom, f) < 1000) return 2; fclose(f); static uint32_t px[LISA_W * LISA_H]; pram[7] = 0x5C;
    for (int c = 0; c < 4; c++) {
        tarda = c & 1; enciende(c & 2 ? 4 : 1, c & 1); OK(M->f[0xC7] == 0x5C); corre(9000); OK(R(0) == 0x4C495341 && R(40) == 0x46494E);
        OK(R(1) == 1 && R(2) == 1 && R(43) == 1 && ram[0x1100] == 15 && ram[0x1104] == 8 && ram[0x110D] == 0 && ram[0x110F] == 15 && ram[0x1119] == 2);      /* la pantalla y el numero de serie */
        OK(R(3) == 1 && R(4) == 1 && R(5) == 3 && ram[0x1120] == 0x80 && ram[0x1121] == 0xBF && ram[0x1122] == 0x87);
        OK(!R(6) && ram[0x1130] == 0x80 && ram[0x1131] == 0xE6 && ram[0x1132] == 0x36 && ram[0x1133] == 0x50 && ram[0x1134] == 0x42); OK(ram[0x1141] == 0xE4 && ram[0x1142] == 0x12 && ram[0x1143] == 0x32 && ram[0x1144] == 0x15 && (ram[0x1145] == 0x43));      /* 2025, dia 365, las 4:26; y la que se le pone: 1984, dia 123, 21:54 */
        OK(R(7) == 512 && R(8) == 1 && (R(9) & 2) == 0 && R(10) == 0x30300 >> 5 && R(11) == 1);                                                              /* el puerto serie y la paridad */
        OK(R(12) == 6 && R(15) == 8 && R(13) == 0xBEEF && !R(14)); OK(marco(0, 0xFC0000, 0x3011, g(0x120A)) && w(0x1200 + 2 * 32) == 0 && w(0x1200 + 3 * 32) == 0 && w(0x1200 + 8 * 32) == 0);
        OK(g(0x1222) == 0x7F010 && w(0x1226) == 0x4A69 && (w(0x1220) & 31) == 0x15); OK(g(0x1282) == 0x80000 && (w(0x1280) & 31) == 0x05);                       /* leer y escribir */
        OK(g(0x12C2) == 0x40000 && w(0x12C6) == 0x4EB9 && (w(0x12C0) & 31) == 0x16); OK(g(0x12E2) == 0x40100 && w(0x12E6) == 0x4E75);                            /* saltar a donde no hay nada: el PC es el del salto */
        OK(g(0x1322) == 0x5000 && g(0x132A) == 0x10A && (w(0x1320) & 31) == 1 && g(0x1342) == 0x3002);                                                       /* un programa de usuario, en su contexto */
        OK((R(16) & 0xFF) == 0xA8 && !(R(16) >> 8) && R(17) == 1 && R(18) == 0xFF && !R(19) && R(20) == 0x70E15 && ram[0x1160] == 0 && ram[0x116B] == 11); OK(!R(21) && R(22) == (uint32_t)(flo[84 + 799 * 512] << 8 | flo[84 + 799 * 512 + 511])); OK(R(23) == 3 && R(24) == 5 && !R(25) && !R(26) && R(27) == 0xCB0F);
        OK(!R(28) && !R(29) && R(30) == 0x04050607 && R(31) == 0x14151617 && !R(32) && !memcmp(ram + 0x1180, "PROFILE      \0\0\0\3\x98\0\x26\0\2\x14\x20", 24)); OK(!R(33) && !R(34) && !R(35) && R(36) == 532 && R(37) == 0x400);
        { uint32_t s = (12 * 16 + 1 * 11 + 3); OK(flo[84 + s * 512 + 5] == 15 && flo[84 + 409600 + s * 12 + 11] == 0xCB && suma(flo + 84, 409600) == lee32(flo + 0x48) && suma(flo + 84 + 409600 + 12, 9600 - 12) == lee32(flo + 0x4C)); }      /* a la imagen, y con sus sumas al dia */
        OK(!R(38) && !R(39) && M->saca == 2 && !M->flo_n); M->saca = 0; lisa_disco(M, 0, 819, 1); corre(100); OK(M->f[0x20] == 0xFF);
        OK(c & 1 ? pro[84 + 77 * 512 + 3] == (uint8_t)(23 * 5 + 1) && pro[84 + 9728 * 512 + 77 * 20 + 3] == 16 : pro[77 * 532 + 3] == 16);
        /* el raton, el teclado y el altavoz */
        uint32_t n0 = R(41); lisa_raton(M, 500, 100, 0); corre(4000); int x = 0, y = 0; for (uint32_t i = n0; i + 2 < R(41); i += 3) { OK(!ram[0x2000 + i]); int a = (int8_t)ram[0x2001 + i], b = (int8_t)ram[0x2002 + i]; x += a; y += b * 5 / 8 + (b % 8 ? b < 0 ? -1 : 1 : 0); } OK(x == 140 && y == -82);
        n0 = R(41); lisa_raton(M, 500, 100, 1); lisa_tecla(M, 0, 1); lisa_tecla(M, 0, 0); lisa_raton(M, 500, 100, 0); lisa_boton(M); corre(100); OK(R(41) == n0 + 6 && ram[0x2000 + n0] == 0x86 && ram[0x2001 + n0] == 0xF0 && ram[0x2002 + n0] == 0x70 && ram[0x2003 + n0] == 0x06 && ram[0x2005 + n0] == 0xFB);
        { uint32_t v = R(42), k = 0, us; M->son_n = 0; for (int i = 0; i < 100; i++) while (lisa_corre(M, 1000, &us)) { } for (uint32_t i = 1; i < M->son_n; i++) k += M->son[i] > 0 && M->son[i - 1] <= 0; OK(k > 28 && k < 36 && M->son_n > 2200); M->son_n = 0; OK(R(42) - v >= 5 * M->factor && R(42) - v <= 7 * M->factor);      /* 509 kHz / (2 x 98 x 8) = 325 Hz. La ROM acelerada lo ve todo acelerado */
          uint32_t pc = M->c.pc; ram[0x2A00] = 0x60; ram[0x2A01] = 0xFE; M->c.pc = 0x2A00; uint32_t q = M->cuadros; corre(1000); OK(M->cuadros - q >= 59 && M->cuadros - q <= 61 && M->c.pc == 0x2A00); M->c.pc = pc; }      /* y un programa, no: 60 cuadros por segundo */
        lisa_imagen(M, px); OK(px[0] == 0xFEFEFE - 0 || (px[0] & 255) > 250); OK((px[LISA_W] & 255) > 100 && (px[LISA_W] & 255) < 150 && px[LISA_W * 2] == 0 && px[16] == 0); ram[0x2900] = 1; corre(200); OK(M->apagado);
    }
    /* al azar: que no se salga de ningun sitio */
    tarda = 0; enciende(2, 0); uint32_t s = 12345; for (int i = 0; i < 1200000; i++) {
        s = s * 1103515245u + 12345u; uint32_t z = s >> 8, a = i % 7 < 5 ? 0xFC0000 | (z & 0xFFFF) : z % 7 == 0 ? (z >> 3 & 127) << 17 | 0x8000 | (z & 15) : z & 0xFFFFFF; if (i % 7 < 4) a |= 0xC000;
        if (i == 1000) { M->puesta = 1; M->c.esc16(M, 126u << 17 | 0x8000, 0x900); M->c.esc16(M, 126u << 17 | 0x8008, 0); }
        if (i % 1000 == 0) { M->c.sr = (uint16_t)(z & 1 ? 0x2000 : 0); M->puesta = 0; for (uint32_t k = 0; k < 4; k++) { M->slr[k][126] = 0x900; M->sor[k][126] = 0; } M->ctx = 0; M->puesta = 1; M->c.esc16(M, 126u << 17 | 0x8000, 0x900); M->puesta = 0; }
        if (s >> 30 & 1) { if (s & 16) M->c.esc8(M, a, (uint8_t)(s >> 16)); else M->c.esc16(M, a & ~1u, (uint16_t)(s >> 12)); } else if (s & 16) (void)M->c.lee8(M, a); else (void)M->c.lee16(M, a & ~1u);
        m68k_fallo_bus(0); M->t += 4; M->d += 4; M->sub = 0; if (i % 64 == 0) { uint32_t q; M->c.parado = 1; M->c.sr |= 0x700; M->nmi = 0; M->apagado = 0; lisa_corre(M, 20, &q); if (M->saca == 2) M->saca = 0; if (i % 64000 == 0) { lisa_disco(M, 0, i / 64000 & 1 ? 819 : 0, 0); lisa_informe(M, inf, sizeof inf); lisa_imagen(M, px); } }
    }
    if (fallos) return 1;
    /* SOMA_1253_DISQUETES: justo despues de escribir en el disquete, aun no esta en la imagen; al pedirselo, si, y con las sumas al dia */
    { tarda = 1; enciende(1, 1); int v = 0, su = 0; while (v < 9000 && !su) { corre(1); v++; for (uint32_t i = 0; i < sizeof M->flo_su; i++) su |= M->flo_su[i]; } OK(su && suma(flo + 84, 409600) != lee32(flo + 0x48)); static uint8_t antes[sizeof flo]; memcpy(antes, flo, sizeof flo);
      for (v = 0; v < 2000 && lisa_guarda(M); v++) { } OK(v < 2000 && memcmp(antes, flo, sizeof flo) && suma(flo + 84, 409600) == lee32(flo + 0x48) && suma(flo + 84 + 409600 + 12, 9600 - 12) == lee32(flo + 0x4C)); for (uint32_t i = 0; i < sizeof M->flo_su; i++) OK(!M->flo_su[i]); }
    if (fallos) return 1;
    printf("test_lisa_1251: OK (el Apple Lisa: MMU, fallos de bus, COPS, disquete, ProFile, numero de serie, paridad y altavoz)\n"); return 0;
}
