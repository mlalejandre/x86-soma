/* SOMA_1400_NEOGEO_VIDEO: lo que el LSPC hace y SOMA no hacia: la contraccion vertical por la tabla de la placa, la ultima linea que
 * se repite, el bucle de los sprites de 33 casillas, la sombra y los cartuchos con 128 MiB de sprites. Sin BIOS ni ROM: la VRAM, a mano. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ng.h"

static int fallos, total;
#define CK(c, ...) do { total++; if (!(c)) { fallos++; printf("FALLO %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

static struct ng N;
static uint8_t C[128 * 33], LO[0x10000];

/* la casilla t entera del color t % 15 + 1, menos su ultima linea (15), que es del color 15 */
static void pinta_c(void)
{
    memset(C, 0, sizeof C);
    for (int t = 0; t < 32; t++) for (int ly = 0; ly < 16; ly++) for (int m = 0; m < 2; m++) {
        int v = ly == 15 ? 15 : t % 14 + 1; uint8_t *s = C + t * 128 + (m ? 0x40 : 0) + ly * 4;
        s[0] = v & 1 ? 0xFF : 0; s[2] = v & 2 ? 0xFF : 0; s[1] = v & 4 ? 0xFF : 0; s[3] = v & 8 ? 0xFF : 0;
    }
}
static int color(int y) { ng_linea(&N, y); uint32_t v = N.pantalla[y * NG_ANCHO + 100]; for (int i = 1; i < 16; i++) if (v == N.rgb[0][16 + i]) return i; return 0; }
/* un sprite en x = 100, linea 0 de la pantalla (barrido 16), con sus casillas 0..31 en orden */
static void sprite(int alto, int zy)
{
    memset(N.vram, 0, sizeof N.vram);
    for (int t = 0; t < 32; t++) { N.vram[64 + t * 2] = (uint16_t)t; N.vram[64 + t * 2 + 1] = 0x0100; }
    N.vram[0x8001] = (uint16_t)(0x0F00 | zy); N.vram[0x8201] = (uint16_t)(((0x200 - 16) << 7) | alto); N.vram[0x8401] = 100 << 7;
}
static int esp(int tile, int ly) { return ly == 15 ? 15 : tile % 14 + 1; }

int main(void)
{
    int t, l;
    /* sin contraer: cada linea, la suya; con tabla y sin ella */
    for (int i = 0; i < 0x10000; i++) { int z = i >> 8, k = i & 255; LO[i] = (uint8_t)(k > z ? 0xFF : k * 256 / (z + 1)); }
    for (int sl = 0; sl < 512; sl++) for (int k = 0; k < 2; k++) for (int alto = 32; alto <= 33; alto++) {
        ng_encoge(k ? LO : 0, sl, 255, alto, &t, &l);
        CK(t == sl >> 4 && l == (sl & 15), "sin contraer, linea %d: %d/%d", sl, t, l);
    }
    CK(ng_pieza_valida(NGP_LO, LO, sizeof LO), "una tabla buena");
    LO[0xFF10] = 3; CK(!ng_pieza_valida(NGP_LO, LO, sizeof LO) && !ng_pieza_valida(NGP_LO, LO, 0x8000), "una mala o corta, no"); LO[0xFF10] = 0x10;
    /* las lineas que documenta neogeodev de la tabla de verdad para $1B: 28 lineas y detras $FF; se usa la tabla, no la cuenta */
    static const struct { int sl; uint8_t v; } W[] = { { 0, 0x00 }, { 1, 0x08 }, { 2, 0x10 }, { 26, 0xE8 }, { 27, 0xF8 }, { 28, 0xFF }, { 29, 0xFF } };
    for (unsigned i = 0; i < sizeof W / sizeof *W; i++) LO[0x1B00 + W[i].sl] = W[i].v;
    for (unsigned i = 0; i < sizeof W / sizeof *W; i++) {
        ng_encoge(LO, W[i].sl, 0x1B, 2, &t, &l); CK((t << 4 | l) == W[i].v, "tabla, linea %d: %d/%d", W[i].sl, t, l);
        ng_encoge(LO, 511 - W[i].sl, 0x1B, 32, &t, &l); CK(t == 31 - (W[i].v >> 4) && l == 15 - (W[i].v & 15), "y al reves en la segunda mitad: %d/%d", t, l);
    }
    /* siempre dentro, con cualquier valor (tambien los que ningun juego pone) */
    for (int i = 0; i < 0x10000; i++) LO[i] = (uint8_t)(i * 31 + 7);
    int mal = 0;
    for (int zy = 0; zy < 256; zy++) for (int alto = 1; alto < 64; alto++) for (int sl = 0; sl < 512; sl += 7) for (int k = 0; k < 2; k++) {
        ng_encoge(k ? LO : 0, sl, zy, alto, &t, &l); if (t < 0 || t > 31 || l < 0 || l > 15) mal++; }
    CK(!mal, "%d valores fuera de la casilla", mal);

    /* dibujado */
    pinta_c(); N.c = C; N.c_tam = sizeof C; N.destino = N.pantalla; N.lspc_ctrl = 8;
    for (int i = 0; i < 4096; i++) N.rgb[0][i] = 0x010000u * (uint32_t)(i & 255) + 0x40u;
    N.rgb[0][4095] = 0x102030;
    sprite(2, 0x0F);                                                    /* ventana de 32 lineas y el dibujo contraido a 16 */
    for (int y = 0; y < 16; y++) CK(color(y) == esp(y, 0), "contraido, linea %d: %d", y, color(y));
    for (int y = 16; y < 32; y++) CK(color(y) == 15, "detras se repite la ultima linea de la casilla 15 (%d: %d)", y, color(y));
    CK(color(32) == 0, "y fuera de la ventana, nada");
    sprite(33, 0x7F);                                                   /* 33: 512 lineas a la mitad son 256, y vuelta a empezar */
    for (int y = 0; y < 224; y++) { int k = y & 255, e = k < 128 ? esp(k / 8, k * 2 % 16) : esp(31 - (255 - k) / 8, 15 - (255 - k) * 2 % 16); int c = color(y); CK(c == e, "en bucle, linea %d: %d y no %d", y, c, e); }
    sprite(33, 0x27);                                                   /* se repite cada 80 lineas, sin huecos */
    for (int y = 0; y + 80 < 224; y++) { int a = color(y), b = color(y + 80); CK(a && a == b, "33 casillas: la linea %d es la %d (%d %d)", y + 80, y, a, b); }
    /* el limite de 96 cuenta tambien las lineas repetidas */
    sprite(2, 0x0F);
    for (int i = 2; i <= 96; i++) { N.vram[0x8000 + i] = N.vram[0x8001]; N.vram[0x8200 + i] = N.vram[0x8201]; N.vram[0x8400 + i] = 0; }
    for (int k = 0; k < 2; k++) { int i = 97; for (int j = 0; j < 64; j++) N.vram[i * 64 + j] = N.vram[64 + j];
        N.vram[0x8000 + i] = 0x0FFF; N.vram[0x8200 + i] = N.vram[0x8201]; N.vram[0x8400 + i] = 200 << 7;
        ng_linea(&N, 20); CK((N.pantalla[20 * NG_ANCHO + 200] != 0x102030) == k, "el sprite 97 %s", k ? "sale si hay uno menos" : "no sale"); N.vram[0x8202] = 0; }
    /* sombra: toda la imagen al 56 %, y solo desde la linea en que se pone */
    sprite(2, 0xFF); ng_linea(&N, 3); uint32_t f = N.pantalla[3 * NG_ANCHO], p = N.pantalla[3 * NG_ANCHO + 100];
    ng_esc8(&N, 0x3A0011, 0); ng_linea(&N, 4); uint32_t fs = N.pantalla[4 * NG_ANCHO], ps = N.pantalla[4 * NG_ANCHO + 100];
    CK(f == 0x102030 && fs == 0x08111A, "la sombra oscurece el fondo: %06X", fs);
    CK(((p >> 16) * 143 >> 8) == ps >> 16 && ((p & 255) * 143 >> 8) == (ps & 255), "y los sprites: %06X %06X", p, ps);
    ng_esc8(&N, 0x3A0001, 0); ng_linea(&N, 5); CK(N.pantalla[5 * NG_ANCHO] == 0x102030, "y se quita");
    /* 128 MiB de sprites: la ultima casilla que direcciona el LSPC (20 bits) */
    uint8_t *g = calloc(1, 128u << 20);
    if (g) {
        memset(g + (128u << 20) - 128, 0xFF, 128); N.c = g; N.c_tam = 128u << 20;
        sprite(1, 0xFF); N.vram[64] = 0xFFFF; N.vram[65] = 0x01F0; CK(color(0) == 15, "la casilla $FFFFF");
        N.vram[64] = 0xFFFE; CK(color(0) == 0, "y la de antes, vacia"); free(g);
    }
    struct ng_neo h; uint8_t cab[4096]; memset(cab, 0, sizeof cab); memcpy(cab, "NEO\1", 4);
    uint32_t v[6] = { 9u << 20, 512u << 10, 4u << 20, 16u << 20, 16u << 20, 128u << 20 }, tam = 4096;
    for (int i = 0; i < 6; i++) { tam += v[i]; for (int b = 0; b < 4; b++) cab[4 + i * 4 + b] = (uint8_t)(v[i] >> (8 * b)); }
    CK(tam <= NG_ROM_MAX && ng_neo_cabecera(cab, tam, &h) == 0 && h.c == 128u << 20, "el cartucho mas grande cabe en un .neo (%u MiB)", tam >> 20);
    printf("%s Neo Geo, video (1400): %d comprobaciones, %d fallos\n", fallos ? "MAL" : "ok ", total, fallos);
    return fallos ? 1 : 0;
}
