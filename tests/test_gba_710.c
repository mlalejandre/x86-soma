/* SOMA_710_GBA: el ARM7TDMI (los programas de tests/gba_cpu_710.py, en ARM y en Thumb, contra el mismo C en el anfitrion), la
 * memoria, la DMA, los temporizadores, las interrupciones, la imagen (modos 0, 3 y 4, el afin, los sprites, las ventanas y la
 * mezcla), las partidas del cartucho (Flash y EEPROM), la BIOS propia (division, raiz, copias, LZ77, RLE, el giro) y el cartucho de
 * prueba de tests/gba_rom_710.py.
 *   test_gba_710 ROM.gba arm.bin thumb.bin [carpeta de gba-tests de jsmolka, opcional] */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "gba.h"
#include "gba_int.h"
#include "emu_sis.h"
int md_cabecera_ok(const uint8_t *c, uint32_t n, uint32_t tam);
int md_cabecera_ok(const uint8_t *c, uint32_t n, uint32_t tam) { (void)tam; return c && n > 0x104 && !memcmp(c + 0x100, "SEGA", 4); }
uint32_t prueba(uint32_t *sal);                                        /* tests/gba_cpu_710_prog.c, en el anfitrion */

static int checks, fails;
#define CK(c, m) do { checks++; if (!(c)) { fails++; printf("FALLO %d: %s\n", __LINE__, m); } } while (0)

static struct gba G;
static uint8_t R[1u << 20];
static uint32_t L[GBA_ANCHO];

/* una ROM minima con la cabecera bien y un bucle */
static uint32_t rom_minima(const char *guarda)
{
    memset(R, 0, 0x1000);
    R[0] = 0xFE; R[1] = 0xFF; R[2] = 0xFF; R[3] = 0xEA;                  /* B . */
    R[0xB2] = 0x96;
    uint8_t s = 0; for (int i = 0xA0; i <= 0xBC; i++) s = (uint8_t)(s - R[i]); R[0xBD] = (uint8_t)(s - 0x19);
    if (guarda) memcpy(R + 0x200, guarda, strlen(guarda));
    return 0x1000;
}
static void carga(const char *guarda) { memset(&G, 0, sizeof G); CK(gba_carga(&G, R, rom_minima(guarda), 0, 0, "/x/Prueba.gba") == 0, "carga"); }

static void prueba_cpu(const char *arm, const char *thumb)
{
    static uint32_t esperado[64]; uint32_t h = prueba(esperado);
    for (int k = 0; k < 2; k++) {
        FILE *f = fopen(k ? thumb : arm, "rb"); if (!f) { CK(0, "abrir el programa del ARM"); return; }
        memset(R, 0, sizeof R); uint32_t n = (uint32_t)fread(R, 1, sizeof R, f); fclose(f);
        memset(&G, 0, sizeof G); G.rom = R; G.rom_tam = n > 0x1000 ? n : 0x1000; gba_reinicia(&G);   /* sin cabecera: el programa entero */
        G.cpu.irq = 0;
        for (long i = 0; i < 2000000 && (G.cpu.r[15] & 0xFF000000) == 0x08000000; i++) {
            arm7_paso(&G.cpu);
            uint32_t fin = G.ewram[0x1000] | G.ewram[0x1001] << 8 | G.ewram[0x1002] << 16 | (uint32_t)G.ewram[0x1003] << 24;
            if (fin) break;
        }
        uint32_t r = G.ewram[0x1000] | G.ewram[0x1001] << 8 | G.ewram[0x1002] << 16 | (uint32_t)G.ewram[0x1003] << 24;
        CK(r == h, k ? "Thumb: el mismo resultado que el anfitrion" : "ARM: el mismo resultado que el anfitrion");
        CK(!memcmp(G.ewram, esperado, 48 * 4), k ? "Thumb: los 48 valores intermedios" : "ARM: los 48 valores intermedios");
    }
}

static void prueba_memoria(void)
{
    carga(0);
    CK(!strcmp(G.titulo, "Prueba") && G.tipo_guarda == GG_NADA, "titulo y sin partidas");
    gba_esc32(&G, 0x02000000, 0x11223344); CK(gba_lee32(&G, 0x02040000) == 0x11223344, "la EWRAM se repite cada 256 KB");
    gba_esc32(&G, 0x03000000, 0x55667788); CK(gba_lee16(&G, 0x03008002) == 0x5566, "la IWRAM cada 32 KB");
    gba_esc8(&G, 0x05000001, 0xAB); CK(gba_lee16(&G, 0x05000000) == 0xABAB, "un byte en la paleta escribe los dos");
    gba_esc8(&G, 0x07000000, 0xAB); CK(gba_lee16(&G, 0x07000000) == 0, "los bytes no llegan al OAM");
    gba_esc16(&G, 0x06010000, 0x1234); CK(gba_lee16(&G, 0x06018000) == 0x1234, "la VRAM 18000 es la 10000");
    CK(gba_lee32(&G, 0x08000001) == gba_lee32(&G, 0x08000000), "las lecturas se alinean");
    /* DMA 3 inmediata con origen decreciente */
    for (int i = 0; i < 4; i++) gba_esc16(&G, 0x02000100 + i * 2, (uint16_t)(0x100 + i));
    gba_esc32(&G, 0x040000D4, 0x02000106); gba_esc32(&G, 0x040000D8, 0x02000200); gba_esc32(&G, 0x040000DC, 4 | 0x80800000u);
    CK(gba_lee16(&G, 0x02000200) == 0x103 && gba_lee16(&G, 0x02000206) == 0x100 && !(gba_lee16(&G, 0x040000DE) & 0x8000), "DMA 3: origen decreciente y se apaga");
    /* DMA en el retrazado */
    gba_esc32(&G, 0x040000D4, 0x02000100); gba_esc32(&G, 0x040000D8, 0x02000300); gba_esc32(&G, 0x040000DC, 1 | 0x90000000u);
    CK(gba_lee16(&G, 0x02000300) == 0, "DMA de retrazado: espera");
    gba_cuadro(&G); CK(gba_lee16(&G, 0x02000300) == 0x100, "y llega en el retrazado");
    /* temporizadores: el 0 cada ciclo, el 1 encadenado */
    gba_esc16(&G, 0x04000100, 0xFF00); gba_esc16(&G, 0x04000102, 0x80);
    gba_esc16(&G, 0x04000104, 0); gba_esc16(&G, 0x04000106, 0x84);
    int c = 0; while (c < 256 * 10) c += gba_paso(&G);
    CK(gba_lee16(&G, 0x04000104) >= 9 && gba_lee16(&G, 0x04000104) <= 11, "el temporizador 1 cuenta los desbordes del 0");
    /* interrupciones: IME, IE, IF */
    gba_esc16(&G, 0x04000202, 0xFFFF); gba_esc16(&G, 0x04000200, 1); gba_esc16(&G, 0x04000004, 8);
    gba_cuadro(&G); CK((gba_lee16(&G, 0x04000202) & 1) && !G.cpu.irq, "el retrazado pide; sin IME no interrumpe");
    gba_esc16(&G, 0x04000208, 1); CK(G.cpu.irq, "con IME, si");
    gba_esc16(&G, 0x04000202, 1); CK(!(gba_lee16(&G, 0x04000202) & 1) && !G.cpu.irq, "escribir 1 en IF la reconoce");
    /* VCOUNT y DISPSTAT */
    gba_esc16(&G, 0x04000004, (uint16_t)(100 << 8)); while (gba_lee16(&G, 0x04000006) != 100) gba_paso(&G);
    CK(gba_lee16(&G, 0x04000004) & 4, "VCOUNT = LYC");
    G.teclas = GBA_A | GBA_L; CK(gba_lee16(&G, 0x04000130) == (0x3FF & ~(GBA_A | GBA_L)), "KEYINPUT");
}

static uint16_t col(int r, int g, int b) { return (uint16_t)(r | g << 5 | b << 10); }
static uint32_t rgb(uint16_t c) { uint32_t r = c & 31, g = (c >> 5) & 31, b = (c >> 10) & 31; return (r << 3 | r >> 2) << 16 | (g << 3 | g >> 2) << 8 | (b << 3 | b >> 2); }
static void prueba_imagen(void)
{
    carga(0);
    gba_esc16(&G, 0x05000000, col(0, 0, 31)); gba_esc16(&G, 0x05000002, col(31, 0, 0)); gba_esc16(&G, 0x05000004, col(0, 31, 0));
    /* modo 0, BG0: la casilla 1 con la columna 0 del color 1 */
    for (int f = 0; f < 8; f++) gba_esc32(&G, 0x06000000 + 32 + (uint32_t)f * 4, 0x00000001);
    for (int i = 0; i < 1024; i++) gba_esc16(&G, 0x0600F800 + (uint32_t)i * 2, 1);
    gba_esc16(&G, 0x04000008, 31 << 8); gba_esc16(&G, 0x04000000, 0x0100);
    gba_linea(&G, 0, L); CK(L[0] == rgb(col(31, 0, 0)) && L[1] == rgb(col(0, 0, 31)) && L[8] == rgb(col(31, 0, 0)), "modo 0: BG0");
    gba_esc16(&G, 0x04000010, 1); gba_linea(&G, 0, L); CK(L[7] == rgb(col(31, 0, 0)) && L[0] == rgb(col(0, 0, 31)), "BG0HOFS");
    gba_esc16(&G, 0x04000010, 0);
    /* el aclarado sobre BG0 */
    gba_esc16(&G, 0x04000050, 0x0081); gba_esc16(&G, 0x04000054, 16); gba_linea(&G, 0, L); CK(L[0] == 0xFFFFFF, "BLDY: aclarado al maximo");
    gba_esc16(&G, 0x04000050, 0);
    /* la ventana 0 de x 10 a 20 sin BG0 dentro */
    gba_esc16(&G, 0x04000040, (10 << 8) | 20); gba_esc16(&G, 0x04000044, (0 << 8) | 160); gba_esc16(&G, 0x04000048, 0x00); gba_esc16(&G, 0x0400004A, 0x01);
    gba_esc16(&G, 0x04000000, 0x2100); gba_linea(&G, 0, L); CK(L[16] == rgb(col(0, 0, 31)) && L[24] == rgb(col(31, 0, 0)), "la ventana 0 quita BG0");
    gba_esc16(&G, 0x04000000, 0x0100);
    /* un sprite de 8x8 del color 2 de los sprites en (40, 0), y semitransparente sobre BG0 */
    gba_esc16(&G, 0x05000204, col(0, 31, 0));
    for (int f = 0; f < 8; f++) gba_esc32(&G, 0x06010000 + 32 + (uint32_t)f * 4, 0x22222222);
    for (int i = 0; i < 128; i++) gba_esc16(&G, 0x07000000 + (uint32_t)i * 8, 0x200);
    gba_esc16(&G, 0x07000000, 0); gba_esc16(&G, 0x07000002, 40); gba_esc16(&G, 0x07000004, 1);
    gba_esc16(&G, 0x04000000, 0x1140); gba_linea(&G, 0, L);
    CK(L[40] == rgb(col(0, 31, 0)) && L[47] == rgb(col(0, 31, 0)) && L[48] == rgb(col(31, 0, 0)), "un sprite de 8x8");
    gba_esc16(&G, 0x07000000, 0x0400); gba_esc16(&G, 0x04000050, 0x0100); gba_esc16(&G, 0x04000052, 0x0808);
    gba_linea(&G, 0, L); CK(L[40] == rgb(col(15, 15, 0)), "semitransparente: la mitad de cada uno");
    gba_esc16(&G, 0x04000050, 0);
    /* sprite afin: doble tamano, escala 1: el mismo dibujo, centrado en 16x16 */
    gba_esc16(&G, 0x07000000, 0x0300); gba_esc16(&G, 0x07000002, 40); gba_esc16(&G, 0x07000006, 0x100); gba_esc16(&G, 0x0700000E, 0); gba_esc16(&G, 0x07000016, 0); gba_esc16(&G, 0x0700001E, 0x100);
    gba_linea(&G, 4, L); CK(L[44] == rgb(col(0, 31, 0)) && L[51] == rgb(col(0, 31, 0)) && L[52] != rgb(col(0, 31, 0)) && L[43] != rgb(col(0, 31, 0)), "sprite afin con doble tamano");
    /* modo 3: el mapa de bits */
    gba_esc16(&G, 0x04000000, 0x0403); gba_esc16(&G, 0x06000000 + (5 * 240 + 7) * 2, col(1, 2, 3));
    for (int b = 0; b < 2; b++) for (int e = 0; e < 2; e++) G.ref[b][e] = 0;
    gba_linea(&G, 0, L); CK(L[0] == rgb(0), "modo 3: negro donde no se ha pintado");
    G.ref[0][1] = 5 << 8; gba_linea(&G, 5, L); CK(L[7] == rgb(col(1, 2, 3)), "modo 3: el pixel (7, 5)");
    /* modo 4 con el marco 1 */
    gba_esc16(&G, 0x04000000, 0x0414); gba_esc8(&G, 0x0600A000 + 3, 2); G.ref[0][1] = 0;
    gba_linea(&G, 0, L); CK(L[3] == rgb(col(0, 31, 0)) && L[2] == rgb(col(0, 31, 0)) && L[4] == rgb(col(0, 0, 31)), "modo 4: el marco 1 (un byte escribe los dos pixeles)");
    /* modo 1: BG2 afin con zoom 2 */
    gba_esc16(&G, 0x04000000, 0x0401); gba_esc16(&G, 0x0400000C, (30 << 8) | 0x0000);
    for (int i = 0; i < 256; i++) gba_esc16(&G, 0x0600F000 + (uint32_t)i * 2, 0x0101);
    for (int i = 0; i < 64; i += 2) gba_esc16(&G, 0x06000040 + (uint32_t)i, (uint16_t)(i == 0 ? 0x0002 : 0x0000));   /* la casilla 1 (8 bits): el (0,0) del color 2 */
    gba_esc16(&G, 0x04000020, 0x80); G.ref[0][0] = 0; G.ref[0][1] = 0;
    gba_linea(&G, 0, L); CK(L[0] == rgb(col(0, 31, 0)) && L[1] == rgb(col(0, 31, 0)) && L[2] != rgb(col(0, 31, 0)), "afin: PA = 0.5 duplica");
}

static void prueba_guarda(void)
{
    /* la Flash de 128 KB: identificarse, escribir, cambiar de banco y borrar un sector */
    carga("FLASH1M_V102");
    CK(G.tipo_guarda == GG_FLASH128, "FLASH1M_V");
    gba_esc8(&G, 0x0E005555, 0xAA); gba_esc8(&G, 0x0E002AAA, 0x55); gba_esc8(&G, 0x0E005555, 0x90);
    CK(gba_lee8(&G, 0x0E000000) == 0x62 && gba_lee8(&G, 0x0E000001) == 0x13, "el identificador de Sanyo");
    gba_esc8(&G, 0x0E005555, 0xAA); gba_esc8(&G, 0x0E002AAA, 0x55); gba_esc8(&G, 0x0E005555, 0xF0);
    gba_esc8(&G, 0x0E005555, 0xAA); gba_esc8(&G, 0x0E002AAA, 0x55); gba_esc8(&G, 0x0E005555, 0xA0); gba_esc8(&G, 0x0E000123, 0x42);
    CK(gba_lee8(&G, 0x0E000123) == 0x42 && G.guarda_sucia, "escribir un byte");
    gba_esc8(&G, 0x0E005555, 0xAA); gba_esc8(&G, 0x0E002AAA, 0x55); gba_esc8(&G, 0x0E005555, 0xB0); gba_esc8(&G, 0x0E000000, 1);
    CK(gba_lee8(&G, 0x0E000123) == 0xFF, "el banco 1");
    gba_esc8(&G, 0x0E005555, 0xAA); gba_esc8(&G, 0x0E002AAA, 0x55); gba_esc8(&G, 0x0E005555, 0xB0); gba_esc8(&G, 0x0E000000, 0);
    gba_esc8(&G, 0x0E005555, 0xAA); gba_esc8(&G, 0x0E002AAA, 0x55); gba_esc8(&G, 0x0E005555, 0x80);
    gba_esc8(&G, 0x0E005555, 0xAA); gba_esc8(&G, 0x0E002AAA, 0x55); gba_esc8(&G, 0x0E000000, 0x30);
    CK(gba_lee8(&G, 0x0E000123) == 0xFF, "borrar el sector");
    /* la EEPROM de 8 KB: escribir y leer la palabra 5 por DMA 3, bit a bit */
    carga("EEPROM_V124");
    static uint16_t bits[100]; int n = 0;
    bits[n++] = 1; bits[n++] = 0;
    for (int i = 13; i >= 0; i--) bits[n++] = (uint16_t)((5 >> i) & 1);
    uint64_t d = 0x0123456789ABCDEFull; for (int i = 63; i >= 0; i--) bits[n++] = (uint16_t)((d >> i) & 1);
    bits[n++] = 0;
    for (int i = 0; i < n; i++) gba_esc16(&G, 0x02000000 + (uint32_t)i * 2, bits[i]);
    gba_esc32(&G, 0x040000D4, 0x02000000); gba_esc32(&G, 0x040000D8, 0x0D000000); gba_esc32(&G, 0x040000DC, (uint32_t)n | 0x80000000u);
    CK(G.ee_bits_dir == 14 && G.guarda[40] == 0x01 && G.guarda[47] == 0xEF, "EEPROM: escribir (y 14 bits de direccion por el largo de la DMA)");
    n = 0; bits[n++] = 1; bits[n++] = 1; for (int i = 13; i >= 0; i--) bits[n++] = (uint16_t)((5 >> i) & 1); bits[n++] = 0;
    for (int i = 0; i < n; i++) gba_esc16(&G, 0x02000000 + (uint32_t)i * 2, bits[i]);
    gba_esc32(&G, 0x040000D4, 0x02000000); gba_esc32(&G, 0x040000D8, 0x0D000000); gba_esc32(&G, 0x040000DC, (uint32_t)n | 0x80000000u);
    gba_esc32(&G, 0x040000D4, 0x0D000000); gba_esc32(&G, 0x040000D8, 0x02000400); gba_esc32(&G, 0x040000DC, 68 | 0x80000000u);
    uint64_t r = 0; for (int i = 4; i < 68; i++) r = (r << 1) | (gba_lee16(&G, 0x02000400 + (uint32_t)i * 2) & 1);
    CK(r == d, "EEPROM: leer");
    carga("SRAM_V113"); CK(G.tipo_guarda == GG_SRAM && gba_guarda_tam(&G) == 32768, "SRAM_V");
}

static void prueba_bios(void)
{
    carga(0);
    struct arm7 *c = &G.cpu;
    c->r[0] = (uint32_t)-1000; c->r[1] = 7; gba_swi(&G, c, 6); CK((int32_t)c->r[0] == -142 && (int32_t)c->r[1] == -6 && c->r[3] == 142, "Div");
    c->r[0] = 1000000; gba_swi(&G, c, 8); CK(c->r[0] == 1000, "Sqrt");
    c->r[0] = 0x4000; gba_swi(&G, c, 9); CK(c->r[0] >= 0x1FF0 && c->r[0] <= 0x2010, "ArcTan(1) = un octavo de vuelta");
    c->r[0] = 100; c->r[1] = 100; gba_swi(&G, c, 0xA); CK(c->r[0] >= 0x1FF0 && c->r[0] <= 0x2010, "ArcTan2(100, 100)");
    c->r[0] = 0; c->r[1] = 100; gba_swi(&G, c, 0xA); CK(c->r[0] == 0x4000, "ArcTan2(0, 100)");
    gba_esc32(&G, 0x02000000, 0xCAFE); c->r[0] = 0x02000000; c->r[1] = 0x02000100; c->r[2] = 4 | (1u << 24) | (1u << 26); gba_swi(&G, c, 0xB);
    CK(gba_lee32(&G, 0x0200010C) == 0xCAFE, "CpuSet: rellenar");
    static const uint8_t rl[] = { 0x30, 8, 0, 0, 0x83, 'X', 0x01, 'A', 'B' };   /* RLE: 6 X y AB */
    for (int i = 0; i < 9; i++) gba_esc8(&G, 0x02000200 + (uint32_t)i, rl[i]);
    c->r[0] = 0x02000200; c->r[1] = 0x02000300; gba_swi(&G, c, 0x14);
    CK(gba_lee8(&G, 0x02000305) == 'X' && gba_lee8(&G, 0x02000306) == 'A' && gba_lee8(&G, 0x02000307) == 'B', "RLUnComp");
    static const uint8_t lz[] = { 0x10, 8, 0, 0, 0x10, 'A', 'B', 'C', 0x20, 0x02 };   /* ABC y copiar 5 desde 3 atras: ABCABCAB */
    for (int i = 0; i < 10; i++) gba_esc8(&G, 0x02000400 + (uint32_t)i, lz[i]);
    c->r[0] = 0x02000400; c->r[1] = 0x06000000; gba_swi(&G, c, 0x12);
    CK(gba_lee16(&G, 0x06000000) == ('A' | 'B' << 8) && gba_lee16(&G, 0x06000006) == ('A' | 'B' << 8), "LZ77 a la VRAM (de 16 en 16)");
    /* ObjAffineSet: escala 1, angulo 0 */
    gba_esc16(&G, 0x02000500, 0x100); gba_esc16(&G, 0x02000502, 0x100); gba_esc16(&G, 0x02000504, 0);
    c->r[0] = 0x02000500; c->r[1] = 0x02000600; c->r[2] = 1; c->r[3] = 2; gba_swi(&G, c, 0xF);
    CK(gba_lee16(&G, 0x02000600) == 0x100 && gba_lee16(&G, 0x02000602) == 0 && gba_lee16(&G, 0x02000606) == 0x100, "ObjAffineSet");
    CK(gba_bios_propia()[0x1B] == 0xEA && gba_bios_propia()[0x13C] == 0x04, "la BIOS propia: el salto de la interrupcion y su vuelta en 13C");
}

static uint8_t T[0x4000];
static void prueba_rom(const char *ruta)
{
    FILE *f = fopen(ruta, "rb"); if (!f) { CK(0, "abrir el cartucho de prueba"); return; }
    uint32_t n = (uint32_t)fread(T, 1, sizeof T, f); fclose(f);
    CK(gba_cabecera(T, n), "la cabecera con su suma");
    memset(&G, 0, sizeof G);
    CK(gba_carga(&G, T, n, 0, 0, ruta) == 0 && G.tipo_guarda == GG_SRAM, "carga el cartucho de prueba (con SRAM)");
    G.destino = G.pantalla; gba_pon_salida(&G, 48000);
    static int16_t o[48000 * 2]; int k = 0;
    for (int i = 0; i < 60; i++) { gba_cuadro(&G); k += gba_saca(&G, o + k * 2, 48000 - k); }
#define RES(i) (G.ewram[(i) * 4] | G.ewram[(i) * 4 + 1] << 8 | G.ewram[(i) * 4 + 2] << 16 | (uint32_t)G.ewram[(i) * 4 + 3] << 24)
    CK(RES(0) == (uint32_t)-142 && RES(1) == 1000, "el programa usa la BIOS: Div y Sqrt");
    CK(RES(2) == 0x414D4F53u && RES(3) == 0x4153, "LZ77UnCompWram");
    CK(RES(4) == 0x100F, "DMA 3");
    CK(RES(5) == 0x5A, "la SRAM");
    uint32_t cu = G.ewram[0x114] | G.ewram[0x115] << 8, ti = G.ewram[0x118] | G.ewram[0x119] << 8;
    CK(cu >= 57 && cu <= 60, "una interrupcion de retrazado por cuadro (VBlankIntrWait)");
    CK(ti >= 14 && ti <= 17, "el temporizador 0: 16 por segundo");
    CK(G.pantalla[0] == 0xFF0000 && G.pantalla[4] == 0x0000FF, "BG0");
    CK(G.pantalla[60 * GBA_ANCHO + 100] == 0x00FF00 && G.pantalla[67 * GBA_ANCHO + 107] == 0x00FF00 && G.pantalla[60 * GBA_ANCHO + 108] != 0x00FF00, "el sprite");
    CK(k > 46000 && k < 49000, "un segundo de sonido");
    int cr = 0; for (int i = 1; i < k; i++) if ((o[i * 2] > 0) != (o[i * 2 - 2] > 0)) cr++;
    CK(cr > 850 && cr < 910, "440 Hz (la Game Boy y Direct Sound a la vez)");
    G.teclas = GBA_A | GBA_DCHA; gba_cuadro(&G); gba_cuadro(&G);
    CK(RES(6) == (0x3FF & ~(GBA_A | GBA_DCHA)), "el programa lee las teclas");
    static uint8_t e1[sizeof(struct gba) + 64];
    uint32_t t = gba_estado_guarda(&G, e1, sizeof e1);
    CK(t == gba_estado_tam() && t <= 1024u * 1024u, "guardar (cabe en el bufer del proceso)");
    uint32_t c0 = RES(7);
    for (int i = 0; i < 3; i++) gba_cuadro(&G);
    CK(gba_estado_carga(&G, e1, t) == 0 && RES(7) == c0, "cargar vuelve atras");
    gba_cuadro(&G); CK(RES(7) == c0 + 1, "y sigue");
    e1[0] ^= 1; CK(gba_estado_carga(&G, e1, t) != 0, "una partida ajena no se carga");
    CK(EMU_GBA.reconoce("a.gba", T, 0x100, n) == 2 && emu_detecta("a.gba", T, 0x100, n) == &EMU_GBA, ".gba");
}

/* las de jsmolka, si se dan (no van en el repositorio): r12 = 0 es que pasan todas */
static void jsmolka(const char *dir)
{
    static const char *const P[] = { "arm/arm.gba", "thumb/thumb.gba", "memory/memory.gba", "bios/bios.gba", "save/sram.gba", "save/flash64.gba", "save/flash128.gba", 0 };
    static uint8_t r[1u << 20];
    for (int k = 0; P[k]; k++) {
        char ruta[512]; snprintf(ruta, sizeof ruta, "%s/%s", dir, P[k]);
        FILE *f = fopen(ruta, "rb"); if (!f) { printf("   (no esta %s)\n", ruta); continue; }
        uint32_t n = (uint32_t)fread(r, 1, sizeof r, f); fclose(f);
        memset(&G, 0, sizeof G); gba_carga(&G, r, n, 0, 0, ruta);
        for (int i = 0; i < 120; i++) gba_cuadro(&G);
        CK(G.cpu.r[12] == 0, P[k]);
    }
}

int main(int argc, char **argv)
{
    if (argc > 3) prueba_cpu(argv[2], argv[3]);
    prueba_memoria();
    prueba_imagen();
    prueba_guarda();
    prueba_bios();
    if (argc > 1) prueba_rom(argv[1]);
    if (argc > 4) jsmolka(argv[4]);
    printf("%s  Game Boy Advance (710): %d comprobaciones, %d fallos\n", fails ? "MAL" : "ok", checks, fails);
    return fails ? 1 : 0;
}
