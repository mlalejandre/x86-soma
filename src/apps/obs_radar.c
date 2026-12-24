/* SOMA_1065_OBS_APP: el lienzo del radar. Ver obs_radar.h. */
#include "obs_radar.h"
#include "mem.h"

#define R0 26                                   /* el hueco del centro, para el equipo */
static const uint32_t AN[] = { 1000, 2000, 5000, 10000, 20000, 50000, 100000, 200000, 500000 };
#define NAN_ ((int)(sizeof AN / sizeof AN[0]))

static uint32_t raiz(uint64_t v) { uint64_t r = 0, b = (uint64_t)1 << 40; while (b > v) b >>= 2; while (b) { if (v >= r + b) { v -= r + b; r = (r >> 1) + b; } else r >>= 1; b >>= 2; } return (uint32_t)r; }
static int angulo(int x, int y)                 /* 0..4095 desde arriba, en el sentido de las agujas (y hacia abajo) */
{
    int ax = x < 0 ? -x : x, ay = y < 0 ? -y : y; if (!ax && !ay) return 0;
    int mn = ax < ay ? ax : ay, mx = ax < ay ? ay : ax; int64_t t = ((int64_t)mn << 12) / mx;     /* q12 */
    int a = (int)((t * (634 * 4096 - ((125 * t * t) >> 12))) >> 24);                               /* 0..512 */
    if (ax > ay) a = 1024 - a;                  /* desde la vertical */
    if (y > 0) a = 2048 - a;
    if (x < 0) a = 4096 - a;
    return a & 4095;
}
static int log2_q8(uint32_t v) { int e = 0; while (v >> (e + 1)) e++; uint32_t f = e >= 8 ? v >> (e - 8) : v << (8 - e); int x = (int)(f & 255); return e * 256 + x + (x * (256 - x) * 88 >> 16); }   /* error < 0,01 */
int obs_radar_px(const struct obs_radar *R, uint32_t mm)
{
    if (mm > R->max_mm) mm = R->max_mm;
    int b = log2_q8(700), a = log2_q8(mm + 700) - b, m = log2_q8(R->max_mm + 700) - b;
    return R0 + (R->r - R0) * a / (m > 0 ? m : 1);
}
int obs_radar_anillos(uint32_t max_mm, uint32_t *mm, int max) { int n = 0; for (int i = 0; i < NAN_ && n < max; i++) if (AN[i] <= max_mm) mm[n++] = AN[i]; return n; }
uint32_t obs_radar_ajusta(uint32_t l) { for (int i = 3; i < NAN_; i++) if (l <= AN[i]) return AN[i]; return AN[NAN_ - 1]; }

static uint32_t mez(uint32_t a, uint32_t b, int k)                 /* a + (b - a) k / 256 */
{
    uint32_t rb = a & 0xFF00FF, g = a & 0x00FF00, rb2 = b & 0xFF00FF, g2 = b & 0x00FF00; uint32_t q = (uint32_t)(256 - k), z = (uint32_t)k;
    return (((rb * q + rb2 * z) >> 8) & 0xFF00FF) | (((g * q + g2 * z) >> 8) & 0x00FF00);
}
void obs_radar_libera(struct obs_radar *R)
{
    if (R->px) kfree(R->px);
    if (R->fondo) kfree(R->fondo);
    if (R->dis) kfree(R->dis);
    if (R->ang) kfree(R->ang);
    R->px = R->fondo = 0; R->dis = R->ang = 0; R->lado = 0;
}
static void fondo(struct obs_radar *R)
{
    int n = R->lado * R->lado, r8 = R->r * 8; uint32_t mm[NAN_]; int na = obs_radar_anillos(R->max_mm, mm, NAN_), pa[NAN_ + 1];
    for (int i = 0; i < na; i++) pa[i] = obs_radar_px(R, mm[i]) * 8;
    pa[na] = r8; if (na && pa[na - 1] >= r8 - 8) na--;
    for (int i = 0; i < n; i++) {
        int d = R->dis[i];
        if (d > r8 + 12) { R->fondo[i] = 0x00070B14; continue; }
        uint32_t c = mez(0x00102444, 0x00080E1C, d * 256 / (r8 + 12));   /* mas claro hacia el centro */
        for (int k = 0; k <= na; k++) { int e = d - pa[k]; if (e < 0) e = -e; if (e < 8) c = mez(c, k == na ? 0x003A6EA5 : 0x0027456E, (8 - e) * (k == na ? 30 : 24)); }
        int a = R->ang[i] & 511; if (a > 256) a = 512 - a;               /* ocho radios muy tenues, de un pixel de ancho */
        int e = (int)((int64_t)a * d * 101 / 65536); if (d > R0 * 8 && e < 8) c = mez(c, 0x0027456E, (8 - e) * 12);
        if (d > r8) c = mez(c, 0x00070B14, (d - r8) * 256 / 13);
        R->fondo[i] = c;
    }
}
/* SOMA_1070_OBS_ESFERA: la misma escala, para un radio cualquiera: a cuantos pixeles del centro cae esa distancia (r0: el hueco del centro) */
int obs_radar_escala(uint32_t mm, uint32_t max_mm, int r0, int r)
{
    if (mm > max_mm) mm = max_mm;
    int b = log2_q8(700), a = log2_q8(mm + 700) - b, m = log2_q8(max_mm + 700) - b;
    return r0 + (r - r0) * a / (m > 0 ? m : 1);
}
void obs_radar_alcance(struct obs_radar *R, uint32_t m) { if (m < 5000) m = 5000; if (m == R->max_mm || !R->lado) { R->max_mm = m; return; } R->max_mm = m; fondo(R); }
int obs_radar_tam(struct obs_radar *R, int lado)
{
    lado &= ~1;
    if (lado < 120) lado = 120;
    if (lado > 1400) lado = 1400;
    if (R->lado == lado) return 0;
    obs_radar_libera(R);
    uint32_t n = (uint32_t)lado * (uint32_t)lado;
    R->px = (uint32_t *)kmalloc(n * 4); R->fondo = (uint32_t *)kmalloc(n * 4); R->dis = (uint16_t *)kmalloc(n * 2); R->ang = (uint16_t *)kmalloc(n * 2);
    if (!R->px || !R->fondo || !R->dis || !R->ang) { obs_radar_libera(R); return -1; }
    R->lado = lado; R->r = lado / 2 - 3;
    for (int y = 0; y < lado; y++) for (int x = 0; x < lado; x++) {
        int dx = 2 * x + 1 - lado, dy = 2 * y + 1 - lado; uint32_t d = raiz((uint64_t)((int64_t)dx * dx + (int64_t)dy * dy) * 16);
        R->dis[y * lado + x] = (uint16_t)(d > 65535 ? 65535 : d); R->ang[y * lado + x] = (uint16_t)angulo(dx, dy);
    }
    if (!R->max_mm) R->max_mm = 20000;
    fondo(R);
    return 0;
}
void obs_radar_pinta(struct obs_radar *R, int barr, const struct obs_banda *b)
{
    int n = R->lado * R->lado, r8 = R->r * 8;
    if (!R->lado) return;
    memcpy(R->px, R->fondo, (uint32_t)n * 4);
    if (b && b->hay) {
        int lo = obs_radar_px(R, b->lo_mm) * 8, hi = obs_radar_px(R, b->hi_mm) * 8, ac = b->rumbo * 4096 / 360, ab = b->abre * 4096 / 360;
        for (int i = 0; i < n; i++) {
            int d = R->dis[i]; if (d < lo - 8 || d > hi + 8 || d > r8) continue;
            int k = 34;
            if (b->rumbo >= 0) { int q = (R->ang[i] - ac + 6144) % 4096 - 2048; if (q < 0) q = -q; if (q > ab) continue; if (q > ab - 60) k = k * (ab - q) / 60; }
            int borde = d - lo; if (hi - d < borde) borde = hi - d;
            if (borde < 0) k = k * (8 + borde) / 8; else if (borde < 10) k += (10 - borde) * 7;
            R->px[i] = mez(R->px[i], b->rgb, k < 0 ? 0 : k > 255 ? 255 : k);
        }
    }
    if (barr >= 0) for (int i = 0; i < n; i++) {
        int d = R->dis[i]; if (d >= r8) continue;
        int q = (barr - R->ang[i]) & 4095; if (q > 900) continue;       /* la estela: unos 80 grados */
        int k = (900 - q) * (900 - q) / 9000; if (q < 10) k += (10 - q) * 9;
        if (d < R0 * 16) k = k * d / (R0 * 16);
        R->px[i] = mez(R->px[i], 0x0038BDF8, k > 200 ? 200 : k);
    }
}
