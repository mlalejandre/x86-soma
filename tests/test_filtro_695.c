/* SOMA_695_FILTROS: prueba de anfitrion de los modos de imagen de Consolas (emu_filtro.c): lo que hace cada uno, a mano. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "emu_filtro.h"

static int fallos, total;
#define CK(c, ...) do { total++; if (!(c)) { fallos++; printf("FALLO %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

static struct ef_estado E;
static uint32_t src[64 * 64], out[EF_MAX_W * EF_MAX_H];
static int rojo(uint32_t c) { return (int)(c >> 16 & 255); }
static int verde(uint32_t c) { return (int)(c >> 8 & 255); }
static int azul(uint32_t c) { return (int)(c & 255); }
static int luz(uint32_t c) { return rojo(c) + verde(c) + azul(c); }

int main(void)
{
    /* un tablero de 8 x 8 de blanco y negro */
    for (int y = 0; y < 8; y++) for (int x = 0; x < 8; x++) src[y * 8 + x] = ((x + y) & 1) ? 0xFFFFFF : 0x000000;
    ef_aplica(&E, EF_NITIDA, src, 8, 8, 8, out, 16, 16);
    int ok = 1; for (int y = 0; y < 16; y++) for (int x = 0; x < 16; x++) if (out[y * 16 + x] != src[(y / 2) * 8 + x / 2]) ok = 0;
    CK(ok, "nitida al doble: cada pixel, 2 x 2");
    ef_aplica(&E, EF_SUAVE, src, 8, 8, 8, out, 32, 32);
    int grises = 0; for (int i = 0; i < 32 * 32; i++) if (luz(out[i]) > 60 && luz(out[i]) < 700) grises++;
    CK(grises > 100, "suave: grises entre blanco y negro (%d)", grises);
    for (int i = 0; i < 64; i++) src[i] = 0x406080;
    ef_aplica(&E, EF_SUAVE, src, 8, 8, 8, out, 24, 24);
    ok = 1; for (int i = 0; i < 24 * 24; i++) if (out[i] != 0x406080) ok = 0;
    CK(ok, "suave: un color liso queda igual");
    /* lineas: con el triple de alto, la ultima fila de cada linea del juego es mas oscura */
    for (int i = 0; i < 64; i++) src[i] = 0xC0C0C0;
    ef_aplica(&E, EF_LINEAS, src, 8, 8, 8, out, 24, 24);
    CK(out[0] == 0xC0C0C0 && out[24] == 0xC0C0C0 && luz(out[2 * 24]) < luz(out[0]) * 3 / 4, "lineas: dos claras y una oscura (%06X %06X)", out[24], out[48]);
    /* CRT: esquinas negras (curvatura), mascara RGB y vineta */
    for (int i = 0; i < 64 * 64; i++) src[i] = 0xA0A0A0;
    ef_aplica(&E, EF_CRT, src, 64, 48, 64, out, 640, 480);
    CK(out[0] == 0 && out[639] == 0 && out[479 * 640] == 0, "CRT: esquinas fuera del cristal");
    int c0 = 240 * 640 + 321;                                            /* el centro, en una fila brillante */
    { int mejor = c0; for (int y = 236; y < 244; y++) if (luz(out[y * 640 + 321]) > luz(out[mejor])) mejor = y * 640 + 321; c0 = mejor; }
    int k = (c0 % 640) % 3;
    uint32_t a = out[c0], b = out[c0 + 1], c = out[c0 + 2];
    int dom = k == 0 ? (rojo(a) > verde(a) && verde(b) > rojo(b)) : k == 1 ? (verde(a) > rojo(a) && azul(b) > verde(b)) : (azul(a) > verde(a) && rojo(b) > azul(b));
    CK(dom, "CRT: mascara de apertura (%06X %06X %06X)", a, b, c);
    long centro = 0, borde = 0;
    for (int y = 230; y < 250; y++) { centro += luz(out[y * 640 + 320]); borde += luz(out[y * 640 + 40]); }
    CK(centro > borde, "CRT: vineta (centro %ld, borde %ld)", centro, borde);
    int perfil_ok = 0; for (int y = 200; y < 210; y++) if (luz(out[y * 640 + 320]) * 10 < luz(out[c0]) * 8) perfil_ok = 1;
    CK(perfil_ok, "CRT: entre lineas, mas oscuro");
    /* LCD: rejilla y estela */
    for (int i = 0; i < 64; i++) src[i] = 0xFFFFFF;
    memset(&E, 0, sizeof E);
    ef_aplica(&E, EF_LCD, src, 8, 8, 8, out, 32, 32);
    CK(out[0] == 0xFFFFFF && out[3] != 0xFFFFFF && out[3 * 32] != 0xFFFFFF, "LCD: la rejilla al final de cada pixel (%06X %06X)", out[0], out[3]);
    for (int i = 0; i < 64; i++) src[i] = 0x000000;
    ef_aplica(&E, EF_LCD, src, 8, 8, 8, out, 32, 32);
    CK(luz(out[0]) > 100 && luz(out[0]) < 765, "LCD: estela del cuadro anterior (%06X)", out[0]);
    /* PIXEL: Scale2x redondea una diagonal: en la esquina entre dos pixeles negros en diagonal, el hueco se rellena */
    for (int i = 0; i < 64; i++) src[i] = 0xFFFFFF;
    src[3 * 8 + 3] = 0; src[4 * 8 + 4] = 0; src[3 * 8 + 4] = 0xFFFFFF; src[4 * 8 + 3] = 0xFFFFFF;
    src[2 * 8 + 2] = 0; src[5 * 8 + 5] = 0;
    ef_aplica(&E, EF_PIXEL, src, 8, 8, 8, out, 16, 16);
    int negros = 0; for (int i = 0; i < 256; i++) if (!out[i]) negros++;
    CK(negros > 4 * 4 && negros < 4 * 4 * 2, "pixel art: la diagonal sin escalones (%d negros)", negros);
    ef_aplica(&E, EF_PIXEL, src, 8, 8, 8, out, 24, 24);
    CK(out[0] == 0xFFFFFF, "pixel art al triple");
    /* limites */
    ef_aplica(&E, EF_CRT, src, 8, 8, 8, out, 99999, 99999);
    ef_aplica(&E, 77, src, 8, 8, 8, out, 16, 16);
    CK(out[0] == 0xFFFFFF, "un modo que no existe: nitida");
    ef_aplica(&E, EF_SUAVE, src, 0, 8, 8, out, 16, 16);
    ef_aplica(&E, EF_SUAVE, 0, 8, 8, 8, out, 16, 16);
    CK(!strcmp(ef_nombre(EF_CRT), "CRT") && ef_nombre(-3), "nombres");
    printf("%s filtros (695): %d comprobaciones, %d fallos\n", fallos ? "MAL" : "ok ", total, fallos);
    return fallos ? 1 : 0;
}
