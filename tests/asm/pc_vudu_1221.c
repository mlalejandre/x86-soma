/* SOMA_1221_PC_VOODOO: VUDU.COM, la parte de 32 bits: un cubo con textura y luz que gira sobre un suelo que se pierde en la niebla. Habla con la tarjeta por
 * sus registros, como Glide. Hasta que se pulsa una tecla; devuelve los cuadros por segundo, por 10. Con 387; ver tests/asm/pc_vudu_1221.py */
typedef unsigned int u32; typedef unsigned char u8;
static volatile u32 *V; static u32 BASE;
u32 empieza(u32 placa, u32 base, u32 dev);
__attribute__((section(".text.0"))) u32 entrada(u32 placa, u32 base, u32 dev) { return empieza(placa, base, dev); }
static inline void o32(unsigned short p, u32 v) { __asm__ volatile("outl %0, %1" :: "a"(v), "Nd"(p)); }
static inline void o8(unsigned short p, u8 v) { __asm__ volatile("outb %0, %1" :: "a"(v), "Nd"(p)); }
static inline u8 i8(unsigned short p) { u8 v; __asm__ volatile("inb %1, %0" : "=a"(v) : "Nd"(p)); return v; }
static void S(u32 r, u32 v) { V[r / 4] = v; }
static void F(u32 r, float v) { union { float f; u32 u; } x; x.f = v; V[r / 4 + 32] = x.u; }
static float sen(float a) { float r; __asm__("fsin" : "=t"(r) : "0"(a)); return r; }
static float cose(float a) { float r; __asm__("fcos" : "=t"(r) : "0"(a)); return r; }
static float ciclos(void) { u32 a, d; __asm__ volatile("rdtsc" : "=a"(a), "=d"(d)); return (float)d * 4294967296.f + (float)a; }
static u32 pit(void) { o8(0x43, 0); u32 t = i8(0x40); return t | (u32)i8(0x40) << 8; }       /* el contador 0, que baja: en el modo 3, de dos en dos */
struct pto { float x, y, z, s, t, l; };                         /* en el espacio, delante del ojo */
static void tri(const struct pto *a, const struct pto *b, const struct pto *c)
{
    const struct pto *p[3] = { a, b, c }; float v[3][10]; static const u8 R[8] = { 0, 4, 8, 12, 16, 20, 24, 28 };
    for (int i = 0; i < 3; i++) { float o = 1.f / p[i]->z; v[i][0] = 320.f + p[i]->x * 420.f * o; v[i][1] = 240.f - p[i]->y * 420.f * o; v[i][2] = v[i][3] = v[i][4] = p[i]->l; v[i][5] = 65535.f * (1.f - o); v[i][6] = 255.f; v[i][7] = p[i]->s * o; v[i][8] = p[i]->t * o; v[i][9] = o; }
    float x1 = v[1][0] - v[0][0], y1 = v[1][1] - v[0][1], x2 = v[2][0] - v[0][0], y2 = v[2][1] - v[0][1], d = x1 * y2 - x2 * y1; if (d == 0) return;
    float q = 1.f / d; for (int i = 0; i < 3; i++) { F(8 + i * 8, v[i][0]); F(12 + i * 8, v[i][1]); }
    for (int k = 0; k < 8; k++) { float m = v[1][k + 2] - v[0][k + 2], n = v[2][k + 2] - v[0][k + 2]; F(0x20 + R[k], v[0][k + 2]); F(0x40 + R[k], (m * y2 - n * y1) * q); F(0x60 + R[k], (n * x1 - m * x2) * q); }
    F(0x80, d);
}
/* recorta contra el plano de delante (z = 0,2) y dibuja */
static void cara(const struct pto *p, int n)
{
    static struct pto o[8]; int k = 0; for (int i = 0; i < n; i++) { const struct pto *a = &p[i], *b = &p[(i + 1) % n]; int A = a->z > .2f, B = b->z > .2f; if (A) o[k++] = *a; if (A != B) { float f = (.2f - a->z) / (b->z - a->z); const float *x = &a->x, *y = &b->x; float *z = &o[k++].x; for (int j = 0; j < 6; j++) z[j] = x[j] + (y[j] - x[j]) * f; } }
    for (int i = 2; i < k; i++) tri(&o[0], &o[i - 1], &o[i]);
}
/* las letras de SOMA PC, de 5 x 7 */
static const u8 LET[7][7] = { { 15, 16, 16, 14, 1, 1, 30 }, { 14, 17, 17, 17, 17, 17, 14 }, { 17, 27, 21, 21, 17, 17, 17 }, { 14, 17, 17, 31, 17, 17, 17 }, { 0, 0, 0, 0, 0, 0, 0 }, { 30, 17, 17, 30, 16, 16, 16 }, { 14, 17, 16, 16, 16, 17, 14 } };
static u32 chip(int s, int t)                                   /* 565: un microchip con su nombre */
{
    int x = s < 128 ? s : 255 - s, y = t < 128 ? t : 255 - t, r, g, b;
    if (x < 22 || y < 22) { int pata = ((x < 22 ? t : s) & 15) < 8 && (x < 22 ? y : x) >= 24; r = pata ? 210 : 16; g = pata ? 190 : 60; b = pata ? 120 : 40; }
    else { int e = x < 26 || y < 26; r = e ? 70 : 34 + ((s * 7 ^ t * 13) & 7); g = e ? 76 : 38 + ((s * 5 ^ t * 3) & 7); b = e ? 90 : 48; int c = (s - 37) / 26, l = (t - 100) / 8, k = ((s - 37) % 26) / 5; if (s >= 37 && c < 7 && t >= 100 && l < 7 && k < 5 && (LET[c][l] >> (4 - k) & 1)) { r = 120; g = 255; b = 190; } }
    return (u32)(r >> 3 << 11 | g >> 2 << 5 | b >> 3);
}
static u32 suelo(int s, int t) { int k = ((s >> 6) ^ (t >> 6)) & 1, n = (s * 31 ^ t * 17) & 15, r = k ? 150 : 40, g = k ? 170 : 60, b = k ? 210 : 110; return (u32)((r + n) >> 3 << 11 | (g + n) >> 2 << 5 | (b + n) >> 3); }
static u32 media(u32 (*f)(int, int), int l, int s, int t) { u32 r = 0, g = 0, b = 0; int n = l > 3 ? 8 : 1 << l, p = (1 << l) / n; for (int y = 0; y < n; y++) for (int x = 0; x < n; x++) { u32 c = f((s << l) + x * p, (t << l) + y * p); r += c >> 11; g += c >> 5 & 63; b += c & 31; } n *= n; return r / (u32)n << 11 | g / (u32)n << 5 | b / (u32)n; }
static void textura(u32 donde, u32 (*f)(int, int))
{
    S(0x300, 10 << 8); S(0x304, 8 << 8); S(0x30C, donde >> 3);
    for (int l = 0; l <= 8; l++) for (int t = 0; t < 256 >> l; t++) for (int s = 0; s < 256 >> l; s += 2) V[0x200000 + (l << 15 | t << 7 | s >> 1)] = media(f, l, s, t) | media(f, l, s + 1, t) << 16;
}
static void espera(void) { while (V[0] & 0x380) { } }
u32 empieza(u32 placa, u32 base, u32 dev)
{
    BASE = base; V = (volatile u32 *)(placa - base); u32 q = 0x80000000u | (dev & 0xFF) << 8; o32(0xCF8, q | 4); o32(0xCFC, 2); o32(0xCF8, q | 0x40); o32(0xCFC, 3);
    S(0x214, 10 << 4 | 0x200000); S(0x218, 0x96 << 11); S(0x20C, 480u << 16 | 639); for (u32 i = 0; i < 33; i++) S(0x228, i << 24 | (i < 32 ? i * 8 : 255) * 0x010101);
    S(0x118, 640); S(0x11C, 480); S(0x114, 0); S(0x140, 0); S(0x10C, 0); textura(0, chip); textura(0x40000, suelo);
    for (u32 i = 0; i < 32; i++) { u32 a = i < 5 ? 0 : (i - 5) * 34, b = i < 5 ? 0 : (i - 5) * 34 + 17; if (a > 255) a = 255; if (b > 255) b = 255; S(0x160 + i * 4, b << 24 | (i < 5 || b == 255 ? 0 : 68) << 16 | a << 8 | (i < 5 || a == 255 ? 0 : 68)); }
    S(0x12C, 0x182848); S(0x210, 0x411); while (i8(0x64) & 1) i8(0x60);
    u32 n = 0; float tic = ciclos(), g = 0; { u32 a = pit(); while (((a - pit()) & 0xFFFF) < 47727) { } } tic = (ciclos() - tic) * 25.f; float t0 = ciclos();      /* cuantos ciclos hay en un segundo: 40 ms, por 25 */
    for (;;) {
        S(0x110, 0x4000 | 1 | 0x10 | 1 << 5 | 0x700); S(0x148, 0x182848); S(0x130, 0xFFFF); S(0x124, 0);
        float a = g, e = .45f + .25f * sen(g * .7f), ca = cose(a), sa = sen(a), ce = cose(e), se = sen(e);
        /* el suelo, a trozos: textura con niveles y niebla */
        S(0x104, 1 << 28 | 1 << 27 | 1 << 26 | 1); S(0x108, 1); S(0x300, 10 << 8 | 0x41000 | 0x41 << 21 | 7); S(0x304, 8 << 8); S(0x30C, 0x40000 >> 3);
        for (int k = 0; k < 6; k++) { float z0 = .9f * (float)(1 << k), z1 = z0 * 2.f, w = z0, x = z1, d = g * 60.f; d -= (float)((int)(d / 256.f) * 256); struct pto p[4] = { { -w, -1.7f, z0, -w * 64, z0 * 64 + d, 255 }, { w, -1.7f, z0, w * 64, z0 * 64 + d, 255 }, { x, -1.7f, z1, x * 64, z1 * 64 + d, 255 }, { -x, -1.7f, z1, -x * 64, z1 * 64 + d, 255 } }; cara(p, 4); }
        /* el cubo: textura por luz */
        S(0x104, 1 << 28 | 1 << 27 | 1 << 26 | 1 | 1 << 10 | 1 << 13); S(0x108, 0); S(0x30C, 0);
        for (int c = 0; c < 6; c++) {
            struct pto p[4]; int j = c >> 1; float m[3] = { 0, 0, 0 }; m[j] = c & 1 ? 1.f : -1.f; float nz = m[0] * -sa + m[2] * ca, ny = m[1] * ce - nz * se, nx = m[0] * ca + m[2] * sa; nz = m[1] * se + nz * ce;
            for (int i = 0; i < 4; i++) { float u = i == 1 || i == 2 ? 1.f : -1.f, w = i > 1 ? 1.f : -1.f, P[3]; P[j] = c & 1 ? 1.f : -1.f; P[j ? 0 : 2] = j != 1 && (c & 1) == (j == 2) ? -u : u; P[j == 1 ? 2 : 1] = j == 1 && !(c & 1) ? -w : w; float X = P[0] * ca + P[2] * sa, Z = P[2] * ca - P[0] * sa, Y = P[1] * ce - Z * se; Z = P[1] * se + Z * ce; float l = 90.f + 130.f * (-.5f * nz + .6f * ny + .3f * nx) + 25.f * Y; p[i].x = X; p[i].y = Y + .2f; p[i].z = Z + 4.3f; p[i].s = (u + 1.f) * 127.5f; p[i].t = (1.f - w) * 127.5f; p[i].l = l < 40 ? 40 : l > 255 ? 255 : l; }
            cara(p, 4);
        }
        S(0x128, 1); espera(); n++; g += .02f;
        if (i8(0x64) & 1) { u8 k = i8(0x60); if (!(k & 0x80)) break; }
    }
    t0 = ciclos() - t0; espera(); S(0x210, 0x410); return (u32)((float)n * 10.f * tic / t0);
}
