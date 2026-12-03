/* SOMA_451_PARTITURAS: los signos musicales (ver partitura_glifos.h). Cada signo se describe en unidades de 1/64 de espacio
 * (y hacia arriba): elipses (cabezas), trazos de grosor variable por una curva suave (claves, silencios, corchetes, bemol) y
 * poligonos (sostenido, becuadro). Se rasteriza con vraster.h a una mascara de cobertura y se guarda en una cache por tamano. */
#include "partitura_glifos.h"
#include "fb.h"
#include "mem.h"
#include "fonts/vraster.h"

#define U(x) ((int32_t)((x) * 64))                                       /* espacios -> unidades (solo con constantes) */

/* ------------------------------------------------------------------------------------------------ geometria */
static int32_t sen1000(int g)
{
    static const int16_t T[91] = { 0,17,35,52,70,87,105,122,139,156,174,191,208,225,242,259,276,292,309,326,342,358,375,391,407,423,438,454,469,485,
        500,515,530,545,559,574,588,602,616,629,643,656,669,682,695,707,719,731,743,755,766,777,788,799,809,819,829,839,848,857,866,875,883,891,899,906,
        914,921,927,934,940,946,951,956,961,966,970,974,978,982,985,988,990,993,995,996,998,999,999,1000,1000 };
    g %= 360; if (g < 0) g += 360;
    if (g <= 90) return T[g];
    if (g <= 180) return T[180 - g];
    if (g <= 270) return -T[g - 180];
    return -T[360 - g];
}
static int32_t cos1000(int g) { return sen1000(g + 90); }

/* los poligonos de un signo, en unidades (y hacia arriba) */
#define MAXP 4000
static int32_t px_[MAXP], py_[MAXP];
static int16_t pini[1000]; static int16_t pn_[1000];
static int np_, npol;
static void pol_empieza(void) { if (npol < 1000) { pini[npol] = (int16_t)np_; pn_[npol] = 0; } }
static void pol_punto(int32_t x, int32_t y) { if (np_ < MAXP && npol < 1000) { px_[np_] = x; py_[np_] = y; np_++; pn_[npol]++; } }
static void pol_cierra(void)                                             /* todos en el mismo sentido (si no, se anularian al cruzarse) */
{
    if (npol >= 1000) return;
    int a = pini[npol], n = pn_[npol];
    if (n < 3) { np_ = a; return; }
    int64_t area = 0; for (int i = 0; i < n; i++) { int j = (i + 1) % n; area += (int64_t)px_[a + i] * py_[a + j] - (int64_t)px_[a + j] * py_[a + i]; }
    if (area < 0) for (int i = 0; i < n / 2; i++) { int32_t t = px_[a + i]; px_[a + i] = px_[a + n - 1 - i]; px_[a + n - 1 - i] = t; t = py_[a + i]; py_[a + i] = py_[a + n - 1 - i]; py_[a + n - 1 - i] = t; }
    npol++;
}
static void pol_hueco(void)                                              /* el ultimo poligono, al reves: hace un hueco */
{
    if (!npol) return;
    int a = pini[npol - 1], n = pn_[npol - 1];
    for (int i = 0; i < n / 2; i++) { int32_t t = px_[a + i]; px_[a + i] = px_[a + n - 1 - i]; px_[a + n - 1 - i] = t; t = py_[a + i]; py_[a + i] = py_[a + n - 1 - i]; py_[a + n - 1 - i] = t; }
}
static void elipse(int32_t cx, int32_t cy, int32_t rx, int32_t ry, int rot, int n)
{
    pol_empieza();
    for (int i = 0; i < n; i++) {
        int g = i * 360 / n; int32_t ex = rx * cos1000(g) / 1000, ey = ry * sen1000(g) / 1000;
        pol_punto(cx + (ex * cos1000(rot) - ey * sen1000(rot)) / 1000, cy + (ex * sen1000(rot) + ey * cos1000(rot)) / 1000);
    }
    pol_cierra();
}
static void cuad(int32_t x0, int32_t y0, int32_t x1, int32_t y1, int32_t x2, int32_t y2, int32_t x3, int32_t y3)
{
    pol_empieza(); pol_punto(x0, y0); pol_punto(x1, y1); pol_punto(x2, y2); pol_punto(x3, y3); pol_cierra();
}
static int32_t isq(int64_t v) { if (v <= 0) return 0; int64_t r = 1; while (r * r < v) r <<= 1; while (r * r > v) r = (r + v / r) / 2; while (r * r > v) r--; return (int32_t)r; }
/* trazo por una curva suave (Catmull-Rom) que pasa por los puntos (x, y, medio grosor) */
static void trazo(const int32_t *p, int n, int pasos)
{
    int32_t qx[600], qy[600], qw[600]; int m = 0;
    for (int i = 0; i + 1 < n && m < 590; i++) {
        const int32_t *a = &p[3 * (i ? i - 1 : 0)], *b = &p[3 * i], *c = &p[3 * (i + 1)], *d = &p[3 * (i + 2 < n ? i + 2 : n - 1)];
        for (int k = 0; k < pasos && m < 590; k++) {
            int64_t t = (int64_t)k * 1000 / pasos, t2 = t * t / 1000, t3 = t2 * t / 1000;
            for (int e = 0; e < 2; e++) {
                int64_t v = (2 * b[e] * 1000 + (-a[e] + c[e]) * t + (2 * a[e] - 5 * b[e] + 4 * c[e] - d[e]) * t2 + (-a[e] + 3 * b[e] - 3 * c[e] + d[e]) * t3) / 2000;
                if (e == 0) qx[m] = (int32_t)v; else qy[m] = (int32_t)v;
            }
            qw[m] = (int32_t)(b[2] + (c[2] - b[2]) * t / 1000);
            m++;
        }
    }
    qx[m] = p[3 * (n - 1)]; qy[m] = p[3 * (n - 1) + 1]; qw[m] = p[3 * (n - 1) + 2]; m++;
    for (int i = 0; i + 1 < m; i++) {                                    /* cada tramo, un cuadrilatero */
        int64_t dx = qx[i + 1] - qx[i], dy = qy[i + 1] - qy[i]; int32_t l = isq(dx * dx + dy * dy); if (!l) continue;
        int32_t nx0 = (int32_t)(-dy * qw[i] / l), ny0 = (int32_t)(dx * qw[i] / l), nx1 = (int32_t)(-dy * qw[i + 1] / l), ny1 = (int32_t)(dx * qw[i + 1] / l);
        cuad(qx[i] + nx0, qy[i] + ny0, qx[i + 1] + nx1, qy[i + 1] + ny1, qx[i + 1] - nx1, qy[i + 1] - ny1, qx[i] - nx0, qy[i] - ny0);
    }
    for (int i = 0; i < m; i += 1) if (qw[i] > 6) elipse(qx[i], qy[i], qw[i], qw[i], 0, 10);   /* juntas redondas */
}
static void barra(int32_t x0, int32_t y0, int32_t x1, int32_t y1, int32_t medio)   /* tramo recto de grosor fijo (vertical en y) */
{
    cuad(x0, y0 - medio, x1, y1 - medio, x1, y1 + medio, x0, y0 + medio);
}
static void vertical(int32_t x, int32_t y0, int32_t y1, int32_t medio) { cuad(x - medio, y0, x + medio, y0, x + medio, y1, x - medio, y1); }

/* ------------------------------------------------------------------------------------------------ los signos */
static void construye(int g)
{
    np_ = 0; npol = 0;
    switch (g) {
    case PG_NEGRA: elipse(0, 0, U(0.62), U(0.43), 20, 28); break;
    case PG_BLANCA: elipse(0, 0, U(0.62), U(0.43), 20, 28); elipse(0, 0, U(0.50), U(0.19), 30, 24); pol_hueco(); break;
    case PG_REDONDA: elipse(0, 0, U(0.82), U(0.48), 0, 32); elipse(0, 0, U(0.40), U(0.27), -55, 24); pol_hueco(); break;
    case PG_CRUZ: barra(-U(0.5), -U(0.42), U(0.5), U(0.42), U(0.07)); barra(-U(0.5), U(0.42), U(0.5), -U(0.42), U(0.07)); break;
    case PG_SOL: {
        static const int32_t S[] = {
            U(1.18), U(0.12), U(0.03),  U(0.62), U(0.40), U(0.07),  U(0.78), U(1.12), U(0.09),  U(1.42), U(1.22), U(0.12),
            U(1.88), U(0.62), U(0.17),  U(1.86), U(-0.38), U(0.20), U(1.20), U(-0.98), U(0.17), U(0.36), U(-0.82), U(0.15),
            U(-0.05), U(0.05), U(0.19), U(0.20), U(1.05), U(0.16),  U(0.88), U(2.02), U(0.11),  U(1.46), U(3.02), U(0.08),
            U(1.50), U(3.95), U(0.07),  U(1.12), U(4.42), U(0.05),  U(0.78), U(3.90), U(0.06),  U(0.84), U(2.70), U(0.08),
            U(1.02), U(1.05), U(0.09),  U(1.18), U(-0.75), U(0.09), U(1.16), U(-2.05), U(0.08), U(0.88), U(-2.62), U(0.07),
            U(0.45), U(-2.58), U(0.06), U(0.30), U(-2.25), U(0.05) };
        trazo(S, (int)(sizeof S / sizeof S[0]) / 3, 8);
        elipse(U(0.55), U(-2.22), U(0.30), U(0.30), 0, 16);
        break; }
    case PG_FA: {
        static const int32_t F[] = { U(0.30), U(0.0), U(0.10), U(0.48), U(0.58), U(0.11), U(1.10), U(0.92), U(0.15), U(1.80), U(0.56), U(0.23),
            U(1.92), U(-0.30), U(0.24), U(1.50), U(-1.20), U(0.18), U(0.85), U(-1.85), U(0.10), U(0.15), U(-2.35), U(0.03) };
        trazo(F, 8, 8);
        elipse(U(0.32), U(0.0), U(0.30), U(0.30), 0, 16);
        elipse(U(2.38), U(0.50), U(0.16), U(0.16), 0, 12); elipse(U(2.38), U(-0.50), U(0.16), U(0.16), 0, 12);
        break; }
    case PG_DO: {
        vertical(U(0.22), -U(2.0), U(2.0), U(0.22)); vertical(U(0.66), -U(2.0), U(2.0), U(0.07));
        static const int32_t A[] = { U(0.75), U(0.05), U(0.05), U(1.05), U(0.60), U(0.08), U(1.10), U(1.30), U(0.10), U(1.40), U(1.95), U(0.14), U(1.95), U(1.75), U(0.18), U(1.95), U(1.15), U(0.14), U(1.62), U(1.05), U(0.06) };
        static const int32_t B[] = { U(0.75), U(-0.05), U(0.05), U(1.05), U(-0.60), U(0.08), U(1.10), U(-1.30), U(0.10), U(1.40), U(-1.95), U(0.14), U(1.95), U(-1.75), U(0.18), U(1.95), U(-1.15), U(0.14), U(1.62), U(-1.05), U(0.06) };
        trazo(A, 7, 6); trazo(B, 7, 6);
        break; }
    case PG_SOST:
        vertical(U(0.32), -U(1.40), U(1.15), U(0.055)); vertical(U(0.78), -U(1.15), U(1.40), U(0.055));
        barra(U(0.0), -U(0.48), U(1.10), -U(0.16), U(0.13)); barra(U(0.0), U(0.30), U(1.10), U(0.62), U(0.13));
        break;
    case PG_BEMOL: {
        vertical(U(0.06), -U(0.52), U(1.85), U(0.055));
        static const int32_t B[] = { U(0.06), U(-0.50), U(0.03), U(0.55), U(-0.05), U(0.10), U(0.82), U(0.38), U(0.10), U(0.52), U(0.56), U(0.07), U(0.08), U(0.22), U(0.04) };
        trazo(B, 5, 8);
        break; }
    case PG_BECUADRO:
        vertical(U(0.06), -U(0.60), U(1.45), U(0.055)); vertical(U(0.70), -U(1.45), U(0.60), U(0.055));
        barra(U(0.0), U(0.26), U(0.76), U(0.52), U(0.12)); barra(U(0.0), -U(0.52), U(0.76), -U(0.26), U(0.12));
        break;
    case PG_DOBLE_SOST: barra(0, -U(0.45), U(0.9), U(0.45), U(0.09)); barra(0, U(0.45), U(0.9), -U(0.45), U(0.09));
        elipse(U(0.1), U(0.36), U(0.13), U(0.13), 0, 10); elipse(U(0.8), U(0.36), U(0.13), U(0.13), 0, 10); elipse(U(0.1), -U(0.36), U(0.13), U(0.13), 0, 10); elipse(U(0.8), -U(0.36), U(0.13), U(0.13), 0, 10); break;
    case PG_DOBLE_BEMOL: {
        for (int k = 0; k < 2; k++) {
            int32_t dx = k * U(0.75);
            vertical(dx + U(0.06), -U(0.52), U(1.85), U(0.055));
            int32_t B[] = { dx + U(0.06), U(-0.50), U(0.03), dx + U(0.55), U(-0.05), U(0.10), dx + U(0.82), U(0.38), U(0.10), dx + U(0.52), U(0.56), U(0.07), dx + U(0.08), U(0.22), U(0.04) };
            trazo(B, 5, 6);
        }
        break; }
    case PG_SIL_NEGRA: {
        static const int32_t R[] = { U(0.30), U(1.50), U(0.04), U(0.82), U(0.82), U(0.08), U(0.42), U(0.30), U(0.20), U(0.80), U(-0.42), U(0.08),
            U(0.42), U(-0.55), U(0.12), U(0.45), U(-1.05), U(0.10), U(0.70), U(-1.35), U(0.04) };
        trazo(R, 7, 6);
        break; }
    case PG_SIL_CORCHEA: case PG_SIL_SEMICORCHEA: case PG_SIL_FUSA: case PG_SIL_SEMIFUSA: {
        int nb = g - PG_SIL_CORCHEA + 1;
        int32_t top = U(0.85) + (nb - 1) * U(0.25), largo = U(1.8) + (nb - 1) * U(0.9);
        int32_t xt = U(1.0) + (nb - 1) * U(0.2), xb = xt - largo * 32 / 100;
        barra(xb, top - largo, xt, top, U(0.07));
        for (int k = 0; k < nb; k++) {
            int32_t yk = top - k * U(0.95), xk = xt - (top - yk) * 32 / 100;
            elipse(xk - U(0.78), yk - U(0.22), U(0.27), U(0.27), 0, 14);
            int32_t C[] = { xk - U(0.80), yk - U(0.40), U(0.08), xk - U(0.40), yk - U(0.36), U(0.09), xk - U(0.04), yk - U(0.06), U(0.06) };
            trazo(C, 3, 6);
        }
        break; }
    case PG_CORCHETE_ARRIBA: case PG_CORCHETE_ABAJO: {
        int s = g == PG_CORCHETE_ARRIBA ? 1 : -1;
        int32_t C[] = { U(0.06), 0, U(0.10), U(0.30), -s * U(0.50), U(0.20), U(0.92), -s * U(1.10), U(0.17), U(1.08), -s * U(1.90), U(0.10), U(0.80), -s * U(2.70), U(0.03) };
        trazo(C, 5, 8);
        break; }
    case PG_CALDERON: {
        int32_t A[24 * 3]; int n = 0;
        for (int k = 0; k <= 12; k++) { int gg = 180 - k * 15; A[3 * n] = U(1.0) * cos1000(gg) / 1000; A[3 * n + 1] = U(0.95) * sen1000(gg) / 1000; A[3 * n + 2] = k == 6 ? U(0.11) : U(0.05); n++; }
        trazo(A, n, 3);
        elipse(0, U(0.15), U(0.16), U(0.16), 0, 12);
        break; }
    case PG_ACENTO: barra(-U(0.6), U(0.35), U(0.6), 0, U(0.06)); barra(-U(0.6), -U(0.35), U(0.6), 0, U(0.06)); break;
    case PG_PUNTO: elipse(0, 0, U(0.20), U(0.20), 0, 12); break;
    default: break;
    }
}

/* ------------------------------------------------------------------------------------------------ cache y dibujo */
struct entrada { int16_t g, sp; int16_t ox, oy, w, h; uint8_t *m; };
#define NC 96
static struct entrada cache[NC]; static int sig;
void pg_limpia(void) { for (int i = 0; i < NC; i++) { if (cache[i].m) kfree(cache[i].m); cache[i].m = 0; cache[i].sp = 0; } }
static const struct entrada *dame(int g, int sp)
{
    for (int i = 0; i < NC; i++) if (cache[i].m && cache[i].g == g && cache[i].sp == sp) return &cache[i];
    construye(g);
    if (!npol) return 0;
    int32_t k = sp * 4;                                                  /* unidad -> 1/256 px */
    int32_t x0 = 0x7FFFFFFF, x1 = -0x7FFFFFFF, y0 = 0x7FFFFFFF, y1 = -0x7FFFFFFF;
    for (int i = 0; i < np_; i++) { int32_t x = px_[i] * k, y = -py_[i] * k; if (x < x0) x0 = x; if (x > x1) x1 = x; if (y < y0) y0 = y; if (y > y1) y1 = y; }
    int ox = (x0 >> 8) - 1, oy = (y0 >> 8) - 1, w = (x1 >> 8) - ox + 2, h = (y1 >> 8) - oy + 2;
    if (w > VR_MAX_DIM || h > VR_MAX_DIM || w <= 0 || h <= 0) return 0;
    uint8_t *m = (uint8_t *)kmalloc((uint32_t)(w * h)); if (!m) return 0;
    vr_reset();
    for (int p = 0; p < npol; p++) {
        int a = pini[p], n = pn_[p];
        for (int i = 0; i < n; i++) {
            int j = (i + 1) % n;
            vr_line(px_[a + i] * k - ox * 256, -py_[a + i] * k - oy * 256, px_[a + j] * k - ox * 256, -py_[a + j] * k - oy * 256);
        }
    }
    vr_fill(m, w, h);
    struct entrada *e = &cache[sig]; sig = (sig + 1) % NC;
    if (e->m) kfree(e->m);
    e->g = (int16_t)g; e->sp = (int16_t)sp; e->ox = (int16_t)ox; e->oy = (int16_t)oy; e->w = (int16_t)w; e->h = (int16_t)h; e->m = m;
    return e;
}
void pg_glifo_a(int g, int32_t x, int32_t y, int sp, uint32_t rgb, int alfa)
{
    if (g < 0 || g >= PG_N || sp < 2) return;
    if (sp > 26) sp = 26;
    const struct entrada *e = dame(g, sp);
    if (e) fb_draw_mask8(x + e->ox, y + e->oy, e->m, e->w, e->h, rgb & 0xFFFFFF, (uint32_t)alfa);
}
void pg_glifo(int g, int32_t x, int32_t y, int sp, uint32_t rgb) { pg_glifo_a(g, x, y, sp, rgb, 255); }
int pg_ancho(int g, int sp)
{
    if (sp > 26) sp = 26;
    const struct entrada *e = dame(g, sp);
    return e ? e->w - 2 : sp;
}
static void rasteriza_px16(uint32_t rgb)                                  /* los poligonos ya en 1/16 px (absolutos) */
{
    int32_t x0 = 0x7FFFFFFF, x1 = -0x7FFFFFFF, y0 = 0x7FFFFFFF, y1 = -0x7FFFFFFF;
    for (int i = 0; i < np_; i++) { if (px_[i] < x0) x0 = px_[i]; if (px_[i] > x1) x1 = px_[i]; if (py_[i] < y0) y0 = py_[i]; if (py_[i] > y1) y1 = py_[i]; }
    int ox = (x0 >> 4) - 1, oy = (y0 >> 4) - 1, w = (x1 >> 4) - ox + 2, h = (y1 >> 4) - oy + 2;
    for (int bx = 0; bx < w; bx += VR_MAX_DIM) for (int by = 0; by < h; by += VR_MAX_DIM) {   /* en trozos de 192 x 192 */
        int ww = w - bx < VR_MAX_DIM ? w - bx : VR_MAX_DIM, hh = h - by < VR_MAX_DIM ? h - by : VR_MAX_DIM;
        static uint8_t m[VR_MAX_DIM * VR_MAX_DIM];
        vr_reset();
        for (int p = 0; p < npol; p++) {
            int a = pini[p], n = pn_[p];
            for (int i = 0; i < n; i++) { int j = (i + 1) % n; vr_line((px_[a + i] - (ox + bx) * 16) * 16, (py_[a + i] - (oy + by) * 16) * 16, (px_[a + j] - (ox + bx) * 16) * 16, (py_[a + j] - (oy + by) * 16) * 16); }
        }
        vr_fill(m, ww, hh);
        fb_draw_mask8(ox + bx, oy + by, m, ww, hh, rgb & 0xFFFFFF, 255);
    }
}
void pg_poligono(const int32_t *xy, int n, uint32_t rgb)
{
    np_ = 0; npol = 0;
    pol_empieza(); for (int i = 0; i < n; i++) pol_punto(xy[2 * i], xy[2 * i + 1]); pol_cierra();
    if (npol) rasteriza_px16(rgb);
}
void pg_trazo(const int32_t *xyw, int n, uint32_t rgb)
{
    if (n < 2) return;
    np_ = 0; npol = 0;
    trazo(xyw, n, 6);
    if (npol) rasteriza_px16(rgb);
}
