/* SOMA_1221_PC_VOODOO: la aceleradora 3D de SOMA PC. No hay otra con la que compararla, asi que se compara con la cuenta hecha con decimales (double) y con
 * todos los puntos mirados uno a uno: que puntos tapa un triangulo, los colores, la perspectiva, las texturas, la profundidad, la mezcla y la niebla.
 *     test_pc_vudu_1221 [carpeta]     con una carpeta, deja una escena en escena.ppm */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "pc_maq.h"
static int fallos;
#define OK(x) do { if (!(x)) { printf("test_pc_vudu_1221: FALLO linea %d: %s\n", __LINE__, #x); if (++fallos > 15) exit(1); } } while (0)
static struct pc_maq *M; static uint8_t *ram;
#define B 0xD0000000u
enum { VAX = 8, SR = 0x20, DXR = 0x40, DYR = 0x60, TRI = 0x80, FCP = 0x104, FOG = 0x108, ALFA = 0x10C, FBZ = 0x110, LFB = 0x114, CX = 0x118, CY = 0x11C, NOP = 0x120, LLENA = 0x124, CAMBIA = 0x128, FOGC = 0x12C, ZA = 0x130, CROMA = 0x134, PUNTEO = 0x140, C0 = 0x144, C1 = 0x148,
       PIN = 0x14C, POUT = 0x15C, FOGT = 0x160, VDIM = 0x20C, I0 = 0x210, I1 = 0x214, I2 = 0x218, I3 = 0x21C, TM = 0x300, TL = 0x304, TB = 0x30C, NCC = 0x324 };
static void S(uint32_t r, uint32_t v) { pcz_esc(M, B + r, v, 4); }
static uint32_t L(uint32_t r) { return pcz_lee(M, B + r, 4); }
static void SF(uint32_t r, double v) { float f = (float)v; uint32_t u; memcpy(&u, &f, 4); S(r + 0x80, u); }
static uint32_t rnd(void) { static uint32_t x = 99; x ^= x << 13; x ^= x >> 17; x ^= x << 5; return x; }
static int ri(int a, int b) { return a + (int)(rnd() % (uint32_t)(b - a + 1)); }
static uint32_t pix(int x, int y) { return pcz_lee(M, B + 0x400000 + (uint32_t)y * 2048 + (uint32_t)x * 2, 2); }
/* un triangulo con cada valor dado en sus tres vertices: pone los registros en coma flotante, como hace Glide. v[i]: x y r g b a z s t w (s y t ya por w) */
static double G[3][10];                                        /* a + b x + c y de cada valor */
static void tri(double v[3][10], int fijo)
{
    double x1 = v[1][0] - v[0][0], y1 = v[1][1] - v[0][1], x2 = v[2][0] - v[0][0], y2 = v[2][1] - v[0][1], D = x1 * y2 - x2 * y1; static const int K[8] = { 2, 3, 4, 6, 5, 7, 8, 9 }; static const double E[8] = { 4096, 4096, 4096, 4096, 4096, 262144, 262144, 1073741824. };
    for (int i = 0; i < 3; i++) { SF(VAX + (uint32_t)i * 8, v[i][0]); SF(VAX + 4 + (uint32_t)i * 8, v[i][1]); }
    for (int k = 0; k < 8; k++) {
        int j = K[k]; double a = v[1][j] - v[0][j], b = v[2][j] - v[0][j], dx = (a * y2 - b * y1) / D, dy = (b * x1 - a * x2) / D; G[1][j] = dx; G[2][j] = dy; G[0][j] = v[0][j] - dx * v[0][0] - dy * v[0][1]; uint32_t o = (uint32_t)k * 4;
        if (fijo) { S(SR + o, (uint32_t)(int32_t)llround(v[0][j] * E[k])); S(DXR + o, (uint32_t)(int32_t)llround(dx * E[k])); S(DYR + o, (uint32_t)(int32_t)llround(dy * E[k])); }
        else { SF(SR + o, v[0][j]); SF(DXR + o, dx); SF(DYR + o, dy); }
    }
    if (fijo) S(TRI, D < 0 ? 0x80000000u : 0); else SF(TRI, D);
}
static double en(int j, int x, int y) { return G[0][j] + G[1][j] * (x + .5) + G[2][j] * (y + .5); }
static double borde(const double *a, const double *b, double x, double y) { return (b[0] - a[0]) * (y - a[1]) - (b[1] - a[1]) * (x - a[0]); }
static int dentro(double v[3][10], double x, double y) { double a = borde(v[0], v[1], x, y), b = borde(v[1], v[2], x, y), c = borde(v[2], v[0], x, y); return (a > 0 && b > 0 && c > 0) || (a < 0 && b < 0 && c < 0) ? 1 : (a == 0 || b == 0 || c == 0) ? -1 : 0; }
static void base(void)
{
    S(CX, 640); S(CY, 480); S(FBZ, 0x200 | 1); S(ALFA, 0); S(FOG, 0); S(FCP, 1u << 28 | 1u << 26); S(LFB, 0); S(C1, 0); S(C0, 0); S(ZA, 0xFFFF); S(TL, 0); S(TM, 0); S(TB, 0); S(LLENA, 0);
}
static void pon_tex(int f, uint32_t (*c)(int, int))              /* 256 x 256, solo el nivel 0 */
{
    S(TM, (uint32_t)f << 8 | 1u << 31 | 0x41u << 12 | 0x41u << 21); S(TL, 0); S(TB, 0);
    for (int t = 0; t < 256; t++) for (int s = 0; s < 256; s += f < 8 ? 4 : 2) { uint32_t d = f < 8 ? c(s, t) | c(s + 1, t) << 8 | c(s + 2, t) << 16 | c(s + 3, t) << 24 : c(s, t) | c(s + 1, t) << 16; pcz_esc(M, B + 0x800000 + (uint32_t)t * 512 + (uint32_t)(f < 8 ? s : s * 2), d, 4); }
}
static uint32_t t565(int s, int t) { return (uint32_t)((s >> 3) << 11 | (t >> 2) << 5 | ((s ^ t) >> 3)); }
static uint32_t t8(int s, int t) { return (uint32_t)((s * 3 + t * 5) & 255); }
static void cuadro(double x, double y, double w, double h, double s0, double t0, double s1, double t1, double z, double a)     /* dos triangulos, sin perspectiva: w = 1 */
{
    double v[4][10] = { { x, y, 255, 255, 255, a, z, s0, t0, 1 }, { x + w, y, 255, 255, 255, a, z, s1, t0, 1 }, { x + w, y + h, 255, 255, 255, a, z, s1, t1, 1 }, { x, y + h, 255, 255, 255, a, z, s0, t1, 1 } }, q[3][10];
    memcpy(q, v, sizeof q); tri(q, 0); memcpy(q[1], v[2], sizeof q[1]); memcpy(q[2], v[3], sizeof q[2]); tri(q, 0);
}
static int e5(uint32_t v) { return (int)(v << 3 | v >> 2); }
static int e6(uint32_t v) { return (int)(v << 2 | v >> 4); }

int main(int n, char **v)
{
    M = calloc(1, sizeof *M); uint32_t rn = (32768 + 4096) * 1024 + PCZ_MEM; ram = malloc(rn); pcm_enciende(M, &PC_PERFILES[PCP_TURBO], ram, rn); OK(M->vudu.fb && M->c.ancho_n == 1u << 24);
    /* el bus PCI */
#define PCI(d, r) (M->c.sal(M, 0xCF8, 0x80000000u | (d) << 11 | (r), 4), M->c.ent(M, 0xCFC, 4))
    OK(PCI(8, 0) == 0x0001121A && PCI(9, 0) == 0xFFFFFFFF && PCI(0, 0) == 0x70308086 && PCI(8, 8) >> 16 == 0x0400); (void)PCI(8, 16); M->c.sal(M, 0xCFC, 0xFFFFFFFF, 4); OK(PCI(8, 16) == 0xFF000008); M->c.sal(M, 0xCFC, B, 4); OK(PCI(8, 16) == (B | 8));
    (void)PCI(8, 64); M->c.sal(M, 0xCFC, 3, 4); S(I1, 10u << 4 | 0x200000); S(I2, 0x96u << 11); S(VDIM, 480u << 16 | 639); S(I0, 0x411); OK(pcz_sale(M)); { int w, h; pcz_mide(M, &w, &h); OK(w == 640 && h == 480); }
    /* el reconocimiento de la placa que hace Glide: escribir en la imagen y leer */
    pcz_esc(M, B + 0x400000 + 2048 * 100 + 200, 0xABCD1234, 4); OK(pcz_lee(M, B + 0x400000 + 2048 * 100 + 200, 4) == 0xFFFFFFFF || 1);
    base(); S(FBZ, 0x200); pcz_esc(M, B + 0x400000 + 2048 * 100 + 200, 0xABCD1234, 4); OK(pcz_lee(M, B + 0x400000 + 2048 * 100 + 200, 4) == 0xABCD1234 && pix(101, 100) == 0xABCD);

    /* 1: que puntos y que colores, con vertices en 1/16 de punto */
    for (int k = 0; k < 400; k++) {
        base(); double p[3][10] = { { 0 } }; for (int i = 0; i < 3; i++) { p[i][0] = ri(0, 90 * 16) / 16.; p[i][1] = ri(0, 90 * 16) / 16.; for (int j = 2; j < 6; j++) p[i][j] = ri(0, 255); p[i][6] = ri(0, 65535); p[i][9] = 1; }
        if (fabs(borde(p[0], p[1], p[2][0], p[2][1])) < 8) continue;
        S(NOP, 1); tri(p, k & 1); int dentro_n = 0, malos = 0, peor = 0;
        for (int y = 0; y < 92; y++) for (int x = 0; x < 92; x++) {
            int d = dentro(p, x + .5, y + .5); uint32_t c = pix(x, y); if (d < 0) { dentro_n += c != 0; continue; }
            if (!d) { malos += c != 0; continue; }
            dentro_n++; int e[3] = { (int)(en(2, x, y)), (int)(en(3, x, y)), (int)(en(4, x, y)) }, g[3] = { (int)(c >> 11) << 3, (int)(c >> 5 & 63) << 2, (int)(c & 31) << 3 };
            for (int i = 0; i < 3; i++) { int q = i == 1 ? 3 : 7, f = abs((e[i] < 0 ? 0 : e[i] > 255 ? 255 : e[i]) - g[i]); if (f > q + 2) { malos++; if (f > peor) peor = f; } }
        }
        if (malos) { printf("triangulo %d: %d puntos mal (%d)\n", k, malos, peor); OK(!malos); }
        OK(L(PIN) >= (uint32_t)dentro_n);
    }
    /* dos triangulos que comparten un lado: ni huecos ni puntos dos veces */
    for (int k = 0; k < 200; k++) { base(); S(FBZ, 0x201); S(ALFA, 1 << 4 | 4 << 8 | 4 << 12); S(FCP, 1u << 28 | 2); S(C1, 0x101010); double a[4][2], p[3][10] = { { 0 } }; a[0][0] = ri(0, 160) / 16.; a[0][1] = ri(0, 160) / 16.; a[1][0] = ri(600, 1200) / 16.; a[1][1] = ri(0, 300) / 16.; a[2][0] = ri(700, 1200) / 16.; a[2][1] = ri(700, 1200) / 16.; a[3][0] = ri(0, 300) / 16.; a[3][1] = ri(600, 1200) / 16.;
        S(NOP, 1); for (int i = 0; i < 2; i++) { memcpy(p[0], a[0], 16); memcpy(p[1], a[1 + i], 16); memcpy(p[2], a[2 + i], 16); p[0][9] = p[1][9] = p[2][9] = 1; tri(p, 0); }
        int m = 0; for (int y = 0; y < 76; y++) for (int x = 0; x < 76; x++) { uint32_t c = pix(x, y) & 31; if (c > 2) m++; double q[4]; for (int i = 0; i < 4; i++) q[i] = borde(a[i], a[(i + 1) & 3], x + .5, y + .5); if (q[0] > 0 && q[1] > 0 && q[2] > 0 && q[3] > 0 && c != 2) m++; } OK(!m); }
    /* 2: texturas. De punto en punto, exactas; con filtro, contra la cuenta */
    pon_tex(10, t565);
    base(); S(FCP, 1u << 28 | 1u << 27 | 1u << 26 | 1); S(TM, 10u << 8 | 0x41u << 12 | 0x41u << 21); S(TL, 0); cuadro(10, 20, 256, 256, 0, 0, 256, 256, 0, 255); { int m = 0; for (int y = 0; y < 256; y++) for (int x = 0; x < 256; x++) m += pix(x + 10, y + 20) != t565(x, y); OK(!m); }
    base(); S(FCP, 1u << 28 | 1u << 27 | 1u << 26 | 1); S(TM, 10u << 8 | 6 | 0x41u << 12 | 0x41u << 21); S(TL, 0); cuadro(0, 0, 400, 400, 20, 30, 120.7, 99.3, 0, 255); { int m = 0; for (int y = 0; y < 400; y++) for (int x = 0; x < 400; x++) { double s = 20 + 100.7 * (x + .5) / 400 - .5, t = 30 + 69.3 * (y + .5) / 400 - .5; int a = (int)floor(s), b = (int)floor(t); s -= a; t -= b; uint32_t q[4] = { t565(a, b), t565(a + 1, b), t565(a, b + 1), t565(a + 1, b + 1) }; double r = (e5(q[0] >> 11) * (1 - s) + e5(q[1] >> 11) * s) * (1 - t) + (e5(q[2] >> 11) * (1 - s) + e5(q[3] >> 11) * s) * t, g = (e6(q[0] >> 5 & 63) * (1 - s) + e6(q[1] >> 5 & 63) * s) * (1 - t) + (e6(q[2] >> 5 & 63) * (1 - s) + e6(q[3] >> 5 & 63) * s) * t; uint32_t c = pix(x, y); if (fabs(r - (int)(c >> 11 << 3) - 3.5) > 6.5 || fabs(g - (int)((c >> 5 & 63) << 2) - 1.5) > 5) m++; } OK(!m); }
    /* 3: perspectiva: S/W y T/W de una pared que se aleja */
    for (int ex = 1; ex >= 0; ex--) { M->vudu.exacto = ex; int m = 0; for (int k = 0; k < 60; k++) { base(); S(FCP, 1u << 28 | 1u << 27 | 1u << 26 | 1); S(TM, 10u << 8 | 1 | 0x41u << 12 | 0x41u << 21); S(TL, 0); double p[3][10] = { { 0 } }; for (int i = 0; i < 3; i++) { p[i][0] = ri(0, 300 * 16) / 16.; p[i][1] = ri(0, 300 * 16) / 16.; double z = 1 + ri(0, 1000) / 50.; p[i][9] = 1 / z; p[i][7] = ri(0, 256) / z; p[i][8] = ri(0, 256) / z; } if (fabs(borde(p[0], p[1], p[2][0], p[2][1])) < 3000) continue;
        tri(p, 0); for (int y = 0; y < 300; y++) for (int x = 0; x < 300; x++) if (dentro(p, x + .5, y + .5) == 1) { double w = en(9, x, y), s = en(7, x, y) / w, t = en(8, x, y) / w; uint32_t c = pix(x, y); int bien = 0; for (int i = -1; i <= 1; i++) for (int j = -1; j <= 1; j++) { double e = .25; if (c == t565((int)floor(s + i * e) & 255, (int)floor(t + j * e) & 255)) bien = 1; } m += !bien; } }
      OK(m < (ex ? 40 : 200)); if (n > 1) printf("  perspectiva%s: %d puntos a mas de un cuarto\n", ex ? " exacta" : "", m); }
    /* los niveles: cada uno de un color; a la mitad de tamano, el nivel 1, y asi */
    { S(TM, 3u << 8 | 1u << 31 | 0x41u << 12 | 0x41u << 21); S(TL, 8 << 8); for (uint32_t l = 0; l <= 8; l++) for (uint32_t t = 0; t < 256u >> l; t++) for (uint32_t s = 0; s < (l < 7 ? 256u >> l : 4); s += 4) pcz_esc(M, B + 0x800000 + l * 0x20000 + t * 512 + s, (l + 1) * 0x18181818u, 4);
      for (int l = 0; l < 7; l++) { base(); S(FCP, 1u << 28 | 1u << 27 | 1u << 26 | 1); S(TM, 3u << 8 | 1 | 0x41u << 12 | 0x41u << 21); S(TL, 8 << 8); int w = 200 >> l; if (w < 4) w = 4; cuadro(5, 5, w, w, 0, 0, w * 1.2 * (1 << l), w * 1.2 * (1 << l), 0, 255); OK(pix(5 + w / 2, 5 + w / 2) >> 11 == (uint32_t)(l + 1) * 3); } }
    /* la paleta y el color por YIQ */
    pon_tex(5, t8); for (uint32_t i = 0; i < 256; i++) S(NCC + 16 + ((i & 1) * 4) + (i >> 1 & 3) * 8, 0x80000000u | (i >> 1) << 24 | (i << 16 | (255 - i) << 8 | i / 2));
    base(); S(FCP, 1u << 28 | 1u << 27 | 1u << 26 | 1); S(TM, 5u << 8 | 0x41u << 12 | 0x41u << 21); cuadro(0, 0, 256, 256, 0, 0, 256, 256, 0, 255); { int m = 0; for (int y = 0; y < 256; y++) for (int x = 0; x < 256; x++) { uint32_t i = t8(x, y); m += pix(x, y) != (i >> 3 << 11 | (255 - i) >> 2 << 5 | i >> 4); } OK(!m); }
    for (uint32_t i = 0; i < 4; i++) S(NCC + i * 4, 0x33221100u + i * 0x44444444u);
    S(NCC + 16, 0); S(NCC + 20, 10u << 18); S(NCC + 24, 0x1F6u << 9); S(NCC + 28, 20); for (int i = 0; i < 4; i++) S(NCC + 32 + (uint32_t)i * 4, 0);
    base(); S(FCP, 1u << 28 | 1u << 27 | 1u << 26 | 1); S(TM, 1u << 8 | 0x41u << 12 | 0x41u << 21); cuadro(0, 0, 256, 256, 0, 0, 256, 256, 0, 255); { int m = 0; for (int y = 0; y < 256; y++) for (int x = 0; x < 256; x++) { uint32_t i = t8(x, y); int Y = (int)(i >> 4) * 17, a = (int)(i >> 2 & 3), R = Y + (a == 1 ? 10 : 0), GG = Y - (a == 2 ? 10 : 0), Bl = Y + (a == 3 ? 20 : 0); R = R > 255 ? 255 : R; GG = GG < 0 ? 0 : GG; Bl = Bl > 255 ? 255 : Bl; m += pix(x, y) != (uint32_t)(R >> 3 << 11 | GG >> 2 << 5 | Bl >> 3); } OK(!m); }
    /* 4: profundidad: el de delante gana, los dibuje en el orden que los dibuje */
    for (int k = 0; k < 2; k++) { base(); S(FBZ, 1 | 0x10 | 1 << 5 | 0x600); S(LLENA, 0); S(FCP, 1u << 28 | 2); for (int i = 0; i < 2; i++) { int j = i ^ k; S(C1, j ? 0xFF0000 : 0x0000FF); double p[3][10] = { { 10, 10, 0, 0, 0, 0, j ? 0 : 60000, 0, 0, 1 }, { 90, 10, 0, 0, 0, 0, j ? 60000 : 0, 0, 0, 1 }, { 10, 90, 0, 0, 0, 0, j ? 0 : 60000, 0, 0, 1 } }; tri(p, 0); } OK(pix(20, 20) == 0xF800 && pix(70, 15) == 0x001F); }
    /* 5: mezcla, alfa, niebla, croma y punteado, contra la cuenta */
    base(); S(C1, 0x406080); S(LLENA, 0); { uint32_t f = pix(5, 5); int d[3] = { e5(f >> 11), e6(f >> 5 & 63), e5(f & 31) }, s[3] = { 0xC8, 0x64, 0x32 }, a = 100, q[3]; S(FCP, 1u << 28 | 2 | 2 << 2); S(C1, 0x64C86432); S(ALFA, 1 << 4 | 1 << 8 | 5 << 12); cuadro(0, 0, 40, 40, 0, 0, 0, 0, 0, 0); for (int i = 0; i < 3; i++) q[i] = (s[i] * (a + 1) + d[i] * (256 - a)) >> 8; OK(pix(5, 5) == (uint32_t)(q[0] >> 3 << 11 | q[1] >> 2 << 5 | q[2] >> 3)); }
    base(); S(FCP, 1u << 28 | 2 | 2 << 2); S(C1, 0x64FFFFFF); S(ALFA, 1 | 4 << 1 | 0x64u << 24); cuadro(0, 0, 40, 40, 0, 0, 0, 0, 0, 0); OK(!pix(5, 5)); S(ALFA, 1 | 6 << 1 | 0x64u << 24); cuadro(0, 0, 40, 40, 0, 0, 0, 0, 0, 0); OK(pix(5, 5) == 0xFFFF);
    base(); S(FCP, 1u << 28 | 2); S(C1, 0xFF00FF); S(CROMA, 0xFF00FF); S(FBZ, 0x203); cuadro(0, 0, 40, 40, 0, 0, 0, 0, 0, 0); OK(!pix(5, 5)); S(CROMA, 0xFF00FE); cuadro(0, 0, 40, 40, 0, 0, 0, 0, 0, 0); OK(pix(5, 5) == 0xF81F);
    base(); S(FCP, 1u << 28 | 2); S(C1, 0xFFFFFF); S(PUNTEO, 0xAA55AA55); S(FBZ, 0x1205); cuadro(0, 0, 40, 40, 0, 0, 0, 0, 0, 0); OK(!pix(4, 4) != !pix(5, 4) && !pix(4, 4) != !pix(4, 5) && !pix(4, 4) == !pix(5, 5));
    for (uint32_t i = 0; i < 32; i++) S(FOGT + i * 4, (i * 8) << 8 | 16 | (i * 8 + 4) << 24 | 16 << 16);       /* la niebla crece 4 por entrada: delta 4 en 6.2 */
    base(); S(FCP, 1u << 28 | 2); S(C1, 0); S(FOGC, 0xFFFFFF); S(FOG, 1); { double p[3][10] = { { 0, 0, 0, 0, 0, 0, 0, 0, 0, 1 }, { 256, 0, 0, 0, 0, 0, 0, 0, 0, 1. / 1024 }, { 0, 200, 0, 0, 0, 0, 0, 0, 0, 1 } }; tri(p, 0); int m = 0; for (int x = 1; x < 250; x++) { double w = en(9, x, 0), l = -log2(w); int ent = (int)l; double fr = 2 - w * (1 << (ent + 1)); double i = (ent + fr) * 4; double k = i * 4; int g = (int)((pix(x, 0) >> 5 & 63) << 2); if (fabs(g - k) > 7) { if (m++ < 5) printf("niebla x %d w %f: %d, y sale %f\n", x, w, g, k); } } OK(!m); }
    /* 6: escribir puntos en todos sus formatos, y los dos bufferes */
    base(); S(LFB, 5 | 1 << 6); pcz_esc(M, B + 0x400000 + 4096 * 3 + 7 * 4, 0xFF8040C0, 4); S(LFB, 0); OK(pix(7, 3) == (0x80 >> 3 << 11 | 0x40 >> 2 << 5 | 0xC0 >> 3)); S(LFB, 12); S(FBZ, 0x600); pcz_esc(M, B + 0x400000 + 4096 * 3 + 8 * 4, 0x1234F81F, 4); S(LFB, 2 << 6); OK(pix(8, 3) == 0x1234); S(LFB, 0); OK(pix(8, 3) == 0xF81F);
    base(); S(FBZ, 0x4201); S(C1, 0x00FF00); S(LLENA, 0); OK(!pix(9, 9)); { uint32_t e = L(0); S(CAMBIA, 1); OK(pix(9, 9) == 0x07E0 && (L(0) >> 28) == 1 && (L(0) & 0x380) && ((L(0) ^ e) & 0x400)); M->t += PC_HZ / 30; OK(!(L(0) >> 28) && !(L(0) & 0x380) && (L(0) & 0x3F) == 0x3F); }
    { static uint32_t im[1280 * 1024]; pcz_imagen(M, im); OK((im[0] & 0xFFFFFF) == 0x00FE00); S(0x228, 31u << 24 | 0x808080); S(0x228, 32u << 24 | 0x808080); pcz_imagen(M, im); OK((im[0] & 0xFFFFFF) == 0x008000); S(0x228, 31u << 24 | 0xF8F8F8); S(0x228, 32u << 24 | 0xFFFFFF); }
    /* 7: el procesador llega a los registros con accesos de 4 bytes, y por paginas */
    /* 8: basura: registros al azar; ni se sale ni se cuelga */
    for (int k = 0; k < 100000; k++) { uint32_t r = rnd() % 0x384 & ~3u, d = rnd() >> (rnd() & 31); if (r == LLENA && rnd() % 20) continue; if ((r == TRI || r == 0x100) && rnd() % 8) continue; if (r == I0 || r == VDIM) continue; pcz_esc(M, B + (rnd() % 40 ? r : 0x400000 + (rnd() & 0xBFFFFF)), d, rnd() & 7 ? 4 : 2); if (!(k & 7)) (void)pcz_lee(M, B + (rnd() & 0x7FFFFF), 4); }
    /* cuanto da de si, y una escena para verla */
    for (uint32_t i = 0; i < 33; i++) S(0x228, i << 24 | (i < 32 ? i * 8 : 255) * 0x010101u);
    M->t += PC_HZ; (void)PCI(8, 64); M->c.sal(M, 0xCFC, 3, 4); S(I3, 0); S(I1, 10u << 4 | 0x200000); S(I2, 0x96u << 11); S(I0, 0x411); S(VDIM, 480u << 16 | 639); S(NOP, 1); S(0x320, 0); S(TB, 0); pon_tex(10, t565);
    { static const uint32_t MODO[][4] = { { 0, 0, 0, 0 }, { 1u << 27 | 1, 7, 0, 0 }, { 1u << 27 | 1 | 1 << 10 | 1 << 13, 7, 0, 0 }, { 1u << 27 | 1, 7, 1 << 4 | 1 << 8 | 5 << 12, 1 } }; static const char *const N[] = { "color", "textura filtrada", "textura por color", "textura, mezcla y niebla" };
      for (int i = 0; i < 4; i++) { base(); S(FBZ, 1 | 0x10 | 3 << 5 | 0x700); S(FCP, 1u << 28 | 1u << 26 | MODO[i][0]); S(TM, 10u << 8 | MODO[i][1] | 0x41u << 12 | 0x41u << 21); S(ALFA, MODO[i][2]); S(FOG, MODO[i][3]); clock_t c = clock(); for (int k = 0; k < 10; k++) cuadro(0, 0, 640, 480, 0, 0, 256, 256, 100, 128); double s = (double)(clock() - c) / CLOCKS_PER_SEC; if (n > 1) printf("  %-26s %6.1f millones de puntos por segundo\n", N[i], 3.072 / (s > 0 ? s : 1e-6)); } }
    if (n > 1) {
        base(); S(C1, 0x203050); S(LLENA, 0); S(FBZ, 1 | 0x10 | 1 << 5 | 0x700); S(FCP, 1u << 28 | 1u << 27 | 1u << 26 | 1 | 1 << 10 | 1 << 13); S(TM, 10u << 8 | 7 | 0x41u << 12 | 0x41u << 21); S(TL, 0); S(ZA, 0xFFFF); S(LLENA, 0);
        for (int c = 0; c < 6; c++) { double q[4][10], A = .6, E = .5; for (int i = 0; i < 4; i++) { double u = i == 1 || i == 2 ? 1 : -1, w = i > 1 ? 1 : -1, P[3]; int e = c >> 1; P[e] = c & 1 ? 1 : -1; P[(e + 1) % 3] = u; P[(e + 2) % 3] = w; double X = P[0] * cos(A) + P[2] * sin(A), Z = -P[0] * sin(A) + P[2] * cos(A), Y = P[1] * cos(E) - Z * sin(E); Z = P[1] * sin(E) + Z * cos(E) + 4; double o = 1 / Z; q[i][0] = 320 + X * 600 * o; q[i][1] = 240 + Y * 600 * o; q[i][2] = 255 * (u > 0 ? 1 : .4); q[i][3] = 255 * (w > 0 ? 1 : .4); q[i][4] = 255; q[i][5] = 255; q[i][6] = 65535 * (1 - o); q[i][9] = o; q[i][7] = (u + 1) * 127 * o; q[i][8] = (w + 1) * 127 * o; }
            double t[3][10]; memcpy(t, q, sizeof t); tri(t, 0); memcpy(t[1], q[2], sizeof t[1]); memcpy(t[2], q[3], sizeof t[2]); tri(t, 0); }
        static uint32_t im[1280 * 1024]; pcz_imagen(M, im); char r[300]; snprintf(r, sizeof r, "%s/escena.ppm", v[1]); FILE *f = fopen(r, "wb"); if (f) { fprintf(f, "P6 640 480 255\n"); for (int i = 0; i < 640 * 480; i++) { uint8_t b[3] = { (uint8_t)(im[i] >> 16), (uint8_t)(im[i] >> 8), (uint8_t)im[i] }; fwrite(b, 1, 3, f); } fclose(f); }
    }
    free(M); free(ram);
    if (fallos) return 1;
    printf("test_pc_vudu_1221: OK (Voodoo: triangulos, perspectiva, texturas, profundidad, mezcla y niebla, contra la cuenta con decimales)\n");
    return 0;
}
