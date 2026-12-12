/* SOMA_708_ATARI7800: MARIA (los seis modos, el modo de caracteres, el DMA con huecos, el canguro, las paletas), el RIOT
 * (joysticks, interruptores, temporizador), los botones, WSYNC, el SuperGame con RAM, el sonido y el cartucho de prueba de
 * tests/a78_rom_708.py.
 *   test_a78_708 ROM.a78 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "a78.h"
#include "emu_sis.h"
int md_cabecera_ok(const uint8_t *c, uint32_t n, uint32_t tam);
int md_cabecera_ok(const uint8_t *c, uint32_t n, uint32_t tam) { (void)tam; return c && n > 0x104 && !memcmp(c + 0x100, "SEGA", 4); }

static int checks, fails;
#define CK(c, m) do { checks++; if (!(c)) { fails++; printf("FALLO %d: %s\n", __LINE__, m); } } while (0)

static struct a78 M;
static uint8_t R[0x20000 + 128];
static uint32_t L[A78_ANCHO];
/* un cartucho de 32 KB sin cabecera que se queda en un bucle */
static void minimo(void)
{
    memset(R, 0xEA, 0x8000);
    R[0x7FFC] = 0x00; R[0x7FFD] = 0x80;                                 /* reset en 8000 */
    R[0] = 0x4C; R[1] = 0x00; R[2] = 0x80;                              /* JMP 8000 */
    memset(&M, 0, sizeof M);
    CK(a78_carga(&M, R, 0x8000, -1, "/x/Prueba.a78") == 0, "carga un cartucho de 32 KB");
}
static void ram(uint16_t a, const uint8_t *d, int n) { for (int i = 0; i < n; i++) a78_esc(&M, (uint16_t)(a + i), d[i]); }
static uint32_t col(uint8_t c) { return M.paleta[c]; }

static void prueba_maria(void)
{
    minimo();
    CK(!strcmp(M.titulo, "Prueba"), "el titulo");
    a78_esc(&M, 0x20, 0x00); a78_esc(&M, 0x21, 0x34); a78_esc(&M, 0x22, 0xC8); a78_esc(&M, 0x23, 0x0F);
    a78_esc(&M, 0x25, 0x46); a78_esc(&M, 0x26, 0x86); a78_esc(&M, 0x27, 0x1A);   /* la paleta 1 */
    CK(a78_lee(&M, 0x21) == 0x34, "las paletas de MARIA");
    /* 160A: un objeto de 2 bytes en x = 10 desde 2000 */
    static const uint8_t g[] = { 0x1B, 0xC0 };                          /* 0 1 2 3 | 3 0 0 0 */
    ram(0x2000, g, 2);
    static const uint8_t dl[] = { 0x00, (0 << 5) | 30, 0x20, 10, 0x00, 0x00 };
    ram(0x1900, dl, 6); M.dl = 0x1900; M.zona_ofs = 0; M.zona_h16 = M.zona_h8 = 0;
    a78_esc(&M, 0x3C, 0x40);
    int dma = a78_linea_dma(&M, L);
    CK(L[20] == col(0) && L[22] == col(0x34) && L[24] == col(0xC8) && L[26] == col(0x0F) && L[28] == col(0x0F) && L[30] == col(0), "160A: cuatro pixeles por byte, de dos de ancho");
    CK(L[23] == L[22], "160A: cada pixel ocupa dos de 320");
    CK(dma > 16 && dma < 60, "el DMA de la linea");
    /* la paleta del objeto */
    static const uint8_t dl1[] = { 0x00, (1 << 5) | 30, 0x20, 10, 0x00, 0x00 };
    ram(0x1900, dl1, 6); a78_linea_dma(&M, L); CK(L[22] == col(0x46), "la paleta 1");
    /* el desplazamiento de la zona: la linea con offset 2 lee la pagina 22 */
    a78_esc(&M, 0x2200, 0xFF); ram(0x1900, dl, 6); M.zona_ofs = 2; a78_linea_dma(&M, L);
    CK(L[20] == col(0x0F) && L[26] == col(0x0F), "el offset de la zona sube la pagina");
    /* 320A: 8 pixeles de 1 bit con el color 2 */
    M.zona_ofs = 0; a78_esc(&M, 0x3C, 0x43); a78_esc(&M, 0x2000, 0xA0);
    static const uint8_t dl2[] = { 0x00, 31, 0x20, 0, 0x00, 0x00 };
    ram(0x1900, dl2, 6); a78_linea_dma(&M, L);
    CK(L[0] == col(0xC8) && L[1] == col(0) && L[2] == col(0xC8) && L[3] == col(0), "320A");
    /* 320D (modo de lectura 2, escritura 0): 8 pixeles de 1 bit; el otro bit, de la paleta (SOMA_740: antes se tomaba por 320B) */
    a78_esc(&M, 0x3C, 0x42); a78_esc(&M, 0x2000, 0x98);                 /* 1001 1000 */
    a78_linea_dma(&M, L); CK(L[0] == col(0xC8) && L[1] == col(0) && L[2] == col(0) && L[3] == col(0xC8) && L[4] == col(0xC8) && L[5] == col(0), "SOMA_740: 320D");
    /* 320B (modo de lectura 2, escritura 1): 4 pixeles con dos bits (7-3, 6-2...) */
    static const uint8_t dlb[] = { 0x00, 0xC0, 0x20, (0 << 5) | 31, 0, 0x00, 0x00 };
    ram(0x1900, dlb, 7); a78_linea_dma(&M, L);                         /* 1001 1000: pixel 0 = 11, 1 = 00, 2 = 00, 3 = 10 */
    CK(L[0] == col(0x0F) && L[1] == col(0) && L[2] == col(0) && L[3] == col(0xC8), "320B");
    M.wm = 0;
    /* 160B con cabecera de 5 bytes (WM = 1): 2 pixeles de 160 (dos puntos de 320 cada uno) con la paleta en el byte */
    a78_esc(&M, 0x3C, 0x40); a78_esc(&M, 0x2000, 0x41);                 /* pixel 0: color 1 paleta 0; pixel 1: color 0 */
    static const uint8_t dl5[] = { 0x00, 0xC0, 0x20, (0 << 5) | 31, 0, 0x00, 0x00 };
    ram(0x1900, dl5, 7); a78_linea_dma(&M, L);
    CK(L[0] == col(0x34) && L[1] == col(0x34) && L[2] == col(0) && L[3] == col(0), "160B con cabecera de 5 bytes (SOMA_740: 4 puntos por byte, antes 8)");
    a78_esc(&M, 0x2000, 0x45); a78_linea_dma(&M, L); CK(L[0] == col(0x46), "160B: la paleta en el byte");
    /* el modo de caracteres: los bytes son indices sobre CHARBASE */
    a78_esc(&M, 0x3C, 0x40); a78_esc(&M, 0x34, 0x30);                   /* CHARBASE 30 */
    a78_esc(&M, 0x2100, 0x05); a78_esc(&M, 0x3005, 0xFF);
    static const uint8_t dli[] = { 0x00, 0x60, 0x21, (0 << 5) | 31, 0, 0x00, 0x00 };
    ram(0x1900, dli, 7); a78_linea_dma(&M, L);
    CK(L[0] == col(0x0F) && L[7] == col(0x0F) && L[8] == col(0), "el modo de caracteres");
    /* el DMA con huecos: en 8000-FFFF con A12 (holey 16) se lee 0 */
    static const uint8_t dlh[] = { 0x00, 31, 0x90, 0, 0x00, 0x00 };
    ram(0x1900, dlh, 6); M.zona_h16 = 1; a78_linea_dma(&M, L); CK(L[0] == col(0), "DMA con huecos");
    M.zona_h16 = 0; a78_linea_dma(&M, L); CK(L[0] == col(0x0F), "sin huecos se lee el cartucho (EA: el color 3)");
    /* el canguro: el color 0 pinta el fondo encima */
    a78_esc(&M, 0x20, 0x86); a78_esc(&M, 0x2000, 0xFF); a78_esc(&M, 0x2001, 0x00);
    static const uint8_t dlk[] = { 0x00, 31, 0x20, 0, 0x01, 30, 0x20, 0, 0x00, 0x00 };   /* el segundo, de 2 bytes con 00, encima */
    ram(0x1900, dlk, 10); a78_esc(&M, 0x3C, 0x40); a78_linea_dma(&M, L);
    CK(L[0] == col(0x0F), "sin canguro el 0 es transparente");
    a78_esc(&M, 0x3C, 0x44); a78_linea_dma(&M, L); CK(L[0] == col(0x86), "con canguro el 0 pinta el fondo");
    /* SOMA_725_CONSOLAS_REVISION: el modo de escritura lo pone una cabecera de 5 bytes y sigue para las de 4 (y en las lineas siguientes) */
    a78_esc(&M, 0x3C, 0x40); a78_esc(&M, 0x2000, 0x41); a78_esc(&M, 0x2001, 0x41);
    static const uint8_t dlw[] = { 0x00, 0xC0, 0x20, (0 << 5) | 31, 0, 0x01, 31, 0x20, 40, 0x00, 0x00 };   /* 160B en 0, y una de 4 bytes en x = 40 */
    ram(0x1900, dlw, 11); a78_linea_dma(&M, L);
    CK(L[80] == col(0x34) && L[81] == col(0x34) && L[82] == col(0x86), "la cabecera de 4 bytes sigue en 160B");
    static const uint8_t dl4[] = { 0x01, 31, 0x20, 40, 0x00, 0x00 };
    ram(0x1900, dl4, 6); a78_linea_dma(&M, L);
    CK(L[80] == col(0x34) && L[81] == col(0x34) && L[82] == col(0x86), "y en la linea siguiente tambien (MARIA no lo olvida)");
    a78_reinicia(&M); CK(M.wm == 0, "al reiniciar, 160A");
}
/* SOMA_725: los cartuchos SuperGame de 144 KB: el banco 0 fijo en 4000 y los que se eligen, uno mas arriba */
static void prueba_144k(void)
{
    static struct a78 G; static uint8_t r[144 * 1024 + 128];
    memset(r, 0, sizeof r); memcpy(r + 1, "ATARI7800", 9); r[54] = 2;
    for (int b = 0; b < 9; b++) r[128 + b * 0x4000] = (uint8_t)(0xB0 + b);
    r[128 + 8 * 0x4000 + 0x3FFC] = 0x00; r[128 + 8 * 0x4000 + 0x3FFD] = 0xC0;
    CK(a78_carga(&G, r, sizeof r, -1, "x.a78") == 0 && G.sg144, "144 KB: SuperGame de 9 bancos");
    CK(a78_lee(&G, 0x4000) == 0xB0, "en 4000, el banco 0");
    CK(a78_lee(&G, 0xC000) == 0xB8, "en C000, el ultimo");
    a78_esc(&G, 0x8000, 0); CK(a78_lee(&G, 0x8000) == 0xB1, "elegir el 0 da el 1");
    a78_esc(&G, 0x8000, 6); CK(a78_lee(&G, 0x8000) == 0xB7, "y el 6, el 7");
    static struct a78 H; static uint8_t q[128 * 1024 + 128];
    memset(q, 0, sizeof q); memcpy(q + 1, "ATARI7800", 9); q[54] = 2;
    for (int b = 0; b < 8; b++) q[128 + b * 0x4000] = (uint8_t)(0xA0 + b);
    CK(a78_carga(&H, q, sizeof q, -1, "y.a78") == 0 && !H.sg144 && a78_lee(&H, 0x4000) == 0xA6, "128 KB: como antes (el 6 en 4000)");
    a78_esc(&H, 0x8000, 3); CK(a78_lee(&H, 0x8000) == 0xA3, "128 KB: el banco elegido");
}

static void prueba_riot(void)
{
    minimo();
    M.botones[0] = A78_ARRIBA | A78_B1; M.botones[1] = A78_DCHA | A78_B2;
    CK(a78_lee(&M, 0x280) == 0xE7, "SWCHA: arriba del 1 y derecha del 2");
    CK(a78_lee(&M, 0x09) == 0x80 && a78_lee(&M, 0x08) == 0 && a78_lee(&M, 0x0A) == 0x80 && a78_lee(&M, 0x0C) == 0, "los botones");
    M.consola = A78_RESET | A78_PAUSA; CK(a78_lee(&M, 0x282) == 0xF6, "SWCHB: Reset y Pausa");
    a78_esc(&M, 0x296, 10);                                              /* TIM64T: 10 */
    CK(a78_lee(&M, 0x284) == 10, "el temporizador empieza");
    a78_cuadro(&M); CK(M.t_irq && a78_lee(&M, 0x285) == 0x80, "y se acaba");
    a78_esc(&M, 0x40, 0x5A); CK(M.ram[0x840] == 0x5A && a78_lee(&M, 0x2040) == 0x5A, "la pagina cero es 2040");
    /* WSYNC */
    static const uint8_t w[] = { 0x85, 0x24, 0xE6, 0x80, 0x4C, 0x00, 0x80 };   /* STA WSYNC; INC $80; JMP */
    memset(R, 0xEA, 0x8000); memcpy(R, w, sizeof w); R[0x7FFC] = 0; R[0x7FFD] = 0x80;
    memset(&M, 0, sizeof M); a78_carga(&M, R, 0x8000, 0, "w.a78");
    a78_cuadro(&M); CK(M.ram[0x880] == (uint8_t)M.lineas || M.ram[0x880] == (uint8_t)(M.lineas - 1), "WSYNC: una vuelta por linea");
    /* SuperGame de 128 KB con RAM en 4000 (la cabecera) */
    memset(R, 0, sizeof R);
    memcpy(R + 1, "ATARI7800", 9); R[54] = 0x06; R[57] = 1;
    for (int b = 0; b < 8; b++) memset(R + 128 + b * 0x4000, 0x10 + b, 0x4000);
    R[128 + 7 * 0x4000 + 0x3FFC] = 0x00; R[128 + 7 * 0x4000 + 0x3FFD] = 0xC0;
    memset(&M, 0, sizeof M);
    CK(a78_carga(&M, R, 0x20000 + 128, -1, "sg.a78") == 0 && M.supergame && M.ram4000 && M.pal, "SuperGame con RAM y PAL, por la cabecera");
    CK(a78_lee(&M, 0xC000) == 0x17, "el ultimo banco fijo en C000");
    a78_esc(&M, 0x8000, 3); CK(a78_lee(&M, 0x8000) == 0x13, "el banco 3 en 8000");
    a78_esc(&M, 0x4000, 0x77); CK(a78_lee(&M, 0x4000) == 0x77, "la RAM en 4000");
    CK(M.lineas == 313, "PAL: 313 lineas");
}

static uint8_t T[40000];
static void prueba_rom(const char *ruta)
{
    FILE *f = fopen(ruta, "rb"); if (!f) { CK(0, "abrir el cartucho de prueba"); return; }
    uint32_t n = (uint32_t)fread(T, 1, sizeof T, f); fclose(f);
    CK(a78_cabecera(T, n), "la cabecera ATARI7800");
    memset(&M, 0, sizeof M);
    CK(a78_carga(&M, T, n, -1, ruta) == 0 && !M.supergame && !M.pal, "carga el cartucho de prueba");
    M.destino = M.pantalla; a78_pon_salida(&M, 48000);
    static int16_t o[48000 * 2]; int k = 0;
    for (int i = 0; i < 60; i++) { a78_cuadro(&M); k += a78_saca(&M, o + k * 2, 48000 - k); }
    CK(M.ram[0xA01] >= 58 && M.ram[0xA01] <= 60, "un cuadro por cuadro (MSTAT)");
    CK(M.ram[0xA00] >= 58 && M.ram[0xA00] <= 60, "una DLI por cuadro");
    {   /* SOMA_740_A7800_MARIA: MARIA ensena cada linea en la siguiente, y la primera del cuadro repite la de la zona: la primera
         * zona (8 lineas) sale en las filas 1 a 9 */
        const uint32_t *f1 = M.pantalla + A78_ANCHO;
        CK(f1[80] == M.paleta[0x34] && f1[88] == M.paleta[0xC8] && f1[96] == M.paleta[0x0F] && f1[104] == M.paleta[0x86], "el objeto pintado");
        CK(M.pantalla[80] != M.paleta[0x34], "SOMA_740: la fila 0 no tiene DMA de antes");
        CK(M.pantalla[9 * A78_ANCHO + 80] == M.paleta[0x34] && M.pantalla[10 * A78_ANCHO + 80] == M.paleta[0x86], "la zona de 8 lineas"); }
    {   /* SOMA_740_A7800_DLI: la DLI de una zona salta al leer su entrada (al acabar la zona de antes), no al acabar la zona.
         * 15 zonas de 16 lineas (240) y una 16.a con DLI que empieza en la linea 240 y no llega a acabar: antes no saltaba nunca */
        for (int z = 0; z < 16; z++) { M.ram[z * 3] = z == 15 ? 0x8F : 0x0F; M.ram[z * 3 + 1] = 0x27; M.ram[z * 3 + 2] = 0xF0; }
        memset(M.ram + 0xFF0, 0, 16);
        uint8_t n0 = M.ram[0xA00]; for (int i = 0; i < 10; i++) a78_cuadro(&M);
        CK((uint8_t)(M.ram[0xA00] - n0) == 10, "SOMA_740: la DLI salta al empezar su zona (10 en 10 cuadros)");
        for (int z = 0; z < 16; z++) M.ram[z * 3] = 0x0F;
        M.ram[14 * 3] = 0x8F; n0 = M.ram[0xA00]; for (int i = 0; i < 10; i++) a78_cuadro(&M);
        CK((uint8_t)(M.ram[0xA00] - n0) == 10, "SOMA_740: y la de una zona del medio, una vez por cuadro");
        for (int z = 0; z < 32; z++) { M.ram[z * 3] = z == 1 ? 0x87 : 0x07; M.ram[z * 3 + 1] = 0x19; M.ram[z * 3 + 2] = z ? 0x10 : 0x00; }   /* como lo deja el cartucho */
        a78_cuadro(&M); }
    M.botones[0] = A78_IZQ | A78_B1; a78_cuadro(&M);
    CK(M.ram[0xA02] == 0xBF && M.ram[0xA03] == 0 && M.ram[0xA04] == 0x80, "el programa lee el joystick y los botones");
    CK(k > 46000 && k < 49000, "un segundo de sonido");
    int cr = 0; for (int i = 1; i < k; i++) if ((o[i * 2] > 0) != (o[i * 2 - 2] > 0)) cr++;
    CK(cr > 940 && cr < 1020, "el tono de unos 490 Hz");
    static uint8_t e1[sizeof(struct a78) + 64];
    uint32_t t = a78_estado_guarda(&M, e1, sizeof e1);
    CK(t == a78_estado_tam(), "guardar");
    uint8_t c0 = M.ram[0xA01];
    for (int i = 0; i < 3; i++) a78_cuadro(&M);
    CK(a78_estado_carga(&M, e1, t) == 0 && M.ram[0xA01] == c0, "cargar vuelve atras");
    a78_cuadro(&M); CK(M.ram[0xA01] == (uint8_t)(c0 + 1), "y sigue");
    e1[0] ^= 1; CK(a78_estado_carga(&M, e1, t) != 0, "una partida ajena no se carga");
    CK(EMU_A78.reconoce("x.a78", T, 128, n) == 2 && emu_detecta("x.a78", T, 128, n) == &EMU_A78, "la ficha reconoce .a78");
}

int main(int argc, char **argv)
{
    prueba_maria();
    prueba_riot();
    prueba_144k();
    if (argc > 1) prueba_rom(argv[1]);
    printf("%s  Atari 7800 (708): %d comprobaciones, %d fallos\n", fails ? "MAL" : "ok", checks, fails);
    return fails ? 1 : 0;
}
