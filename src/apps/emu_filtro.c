/* SOMA_695_FILTROS: ver emu_filtro.h */
#include "emu_filtro.h"

const char *ef_nombre(int m)
{
    static const char *const N[EF_N] = { "N\303\255tida", "Suave", "L\303\255neas", "CRT", "LCD", "P\303\255xel art" };
    return m >= 0 && m < EF_N ? N[m] : N[0];
}

/* ---------------------------------------------------------------- colores */
static uint32_t mezcla(uint32_t a, uint32_t b, uint32_t f)          /* a + (b - a) * f / 256, f 0..256 */
{
    uint32_t g = 256 - f;
    uint32_t rb = ((a & 0xFF00FFu) * g + (b & 0xFF00FFu) * f) >> 8;
    uint32_t gg = ((a & 0x00FF00u) * g + (b & 0x00FF00u) * f) >> 8;
    return (rb & 0xFF00FFu) | (gg & 0x00FF00u);
}
static uint32_t escala(uint32_t c, uint32_t m)                     /* c * m / 256, m 0..256 */
{
    return ((((c & 0xFF00FFu) * m) >> 8) & 0xFF00FFu) | ((((c & 0x00FF00u) * m) >> 8) & 0x00FF00u);
}

/* ---------------------------------------------------------------- tablas */
static int lim_(int v, int a, int b) { return v < a ? a : v > b ? b : v; }
static void crt_tabla(struct ef_estado *e, int w, int h, int ow, int oh);
int ef_crt_tablas = 1;
static void tablas(struct ef_estado *e, int modo, int w, int h, int ow, int oh)
{
    if (e->modo == modo && e->sw == w && e->sh == h && e->ow == ow && e->oh == oh) return;
    e->modo = modo; e->sw = w; e->sh = h; e->ow = ow; e->oh = oh; e->hay_ant = 0; e->crt_ok = 0;
    for (int x = 0; x < ow; x++) {
        e->cx[x] = (int32_t)(((int64_t)(2 * x + 1) * w * 65536) / (2 * ow)) - 32768;   /* centro del pixel, 16.16 */
        int32_t n = (int32_t)(((int64_t)(2 * x + 1 - ow) * 32768) / ow);              /* -1..1 en Q15 */
        int32_t n2 = (int32_t)(((int64_t)n * n) >> 15);
        e->nx[x] = n; e->fx[x] = 32768 + ((n2 * 1311) >> 15);                       /* curvatura: 1 + 0,04 x^2 */
        int32_t n4 = (int32_t)(((int64_t)n2 * n2) >> 15);
        e->vx[x] = (uint16_t)(4096 - ((n4 * 1100) >> 15));                          /* vineta: hasta un 27 % en el borde */
    }
    for (int x = 0; x < ow; x++) {                                    /* SOMA_717: lo que no cambia de una fila a otra */
        int32_t sx = e->cx[x]; int a = sx >> 16, f = (sx >> 8) & 255;
        if (sx < 0) { a = 0; f = 0; }
        if (a >= w) a = w - 1;
        e->x0[x] = (int16_t)a; e->x1[x] = (int16_t)(a + 1 < w ? a + 1 : w - 1); e->fxb[x] = (uint8_t)f;
        e->cerca[x] = (int16_t)lim_((e->cx[x] + 32768) >> 16, 0, w - 1);
    }
    for (int x = 0; x < ow; x++) e->borde[x] = (uint8_t)(x + 1 < ow && e->cerca[x + 1] != e->cerca[x] && ow >= 2 * w);
    for (int y = 0; y < oh; y++) {
        e->cy[y] = (int32_t)(((int64_t)(2 * y + 1) * h * 65536) / (2 * oh)) - 32768;
        int32_t n = (int32_t)(((int64_t)(2 * y + 1 - oh) * 32768) / oh);
        int32_t n2 = (int32_t)(((int64_t)n * n) >> 15);
        e->ny[y] = n; e->fy[y] = 32768 + ((n2 * 1311) >> 15);
        int32_t n4 = (int32_t)(((int64_t)n2 * n2) >> 15);
        e->vy[y] = (uint16_t)(4096 - ((n4 * 1100) >> 15));
    }
    if (modo == EF_CRT && w <= 512 && h <= 512) crt_tabla(e, w, h, ow, oh);   /* SOMA_797_CRT */
}
static int lim(int v, int a, int b) { return v < a ? a : v > b ? b : v; }

/* ---------------------------------------------------------------- los modos */
/* SOMA_797_CRT: cada modo, de la fila y0 a la y1 (para repartirlo entre dos nucleos) */
static void nitida(struct ef_estado *e, const uint32_t *s, int w, int h, int st, uint32_t *d, int ow, int y0, int y1)
{
    (void)w;                                                          /* las columnas ya vienen en e->cerca */
    for (int y = y0; y < y1; y++) {
        const uint32_t *f = s + (uint32_t)lim((e->cy[y] + 32768) >> 16, 0, h - 1) * (uint32_t)st;
        uint32_t *o = d + (uint32_t)y * (uint32_t)ow;
        for (int x = 0; x < ow; x++) o[x] = f[e->cerca[x]];
    }
}
static void suave(struct ef_estado *e, const uint32_t *s, int w, int h, int st, uint32_t *d, int ow, int y_0, int y_1, uint32_t *fila)
{
    /* SOMA_717: primero la mezcla vertical de la fila de origen (w puntos) y luego una sola mezcla por punto de salida */
    if (w > (int)(sizeof e->fila / sizeof e->fila[0])) { nitida(e, s, w, h, st, d, ow, y_0, y_1); return; }
    int y0a = -1, fya = -1;
    for (int y = y_0; y < y_1; y++) {
        int32_t sy = e->cy[y]; int y0 = sy >> 16, fy = (sy >> 8) & 255;
        if (sy < 0) { y0 = 0; fy = 0; }
        int y1 = y0 + 1 < h ? y0 + 1 : h - 1; if (y0 >= h) y0 = h - 1;
        if (y0 != y0a || fy != fya) {
            const uint32_t *f0 = s + (uint32_t)y0 * (uint32_t)st, *f1 = s + (uint32_t)y1 * (uint32_t)st;
            for (int x = 0; x < w; x++) fila[x] = mezcla(f0[x], f1[x], (uint32_t)fy);
            y0a = y0; fya = fy;
        }
        uint32_t *o = d + (uint32_t)y * (uint32_t)ow;
        for (int x = 0; x < ow; x++) o[x] = mezcla(fila[e->x0[x]], fila[e->x1[x]], e->fxb[x]);
    }
}
static void lineas(struct ef_estado *e, const uint32_t *s, int w, int h, int st, uint32_t *d, int ow, int y0, int y1)
{
    (void)w;
    for (int y = y0; y < y1; y++) {
        int32_t sy = e->cy[y] + 32768; int fila = lim(sy >> 16, 0, h - 1), t = (sy >> 8) & 255;
        uint32_t m = t < 150 ? 256 : t < 190 ? 190 : 110;             /* el hueco oscuro al final de cada linea */
        const uint32_t *f = s + (uint32_t)fila * (uint32_t)st;
        uint32_t *o = d + (uint32_t)y * (uint32_t)ow;
        if (m == 256) for (int x = 0; x < ow; x++) o[x] = f[e->cerca[x]];
        else for (int x = 0; x < ow; x++) o[x] = escala(f[e->cerca[x]], m);
    }
}
/* perfil de la linea de barrido: brillante en el centro, oscura entre lineas (32 pasos, Q8) */
static const uint8_t PERFIL[32] = { 120, 140, 160, 178, 195, 210, 222, 232, 240, 246, 251, 254, 255, 255, 255, 255,
                                    255, 255, 255, 255, 254, 251, 246, 240, 232, 222, 210, 195, 178, 160, 140, 120 };
/* SOMA_797_CRT: el CRT costaba 5,7 ms por cuadro en el T480s (Super Nintendo a 1121x841), casi el doble que emular: en cada punto se
 * calculaban la curvatura del cristal, de que punto y fila del juego sale, el perfil de la linea y la vineta, y nada de eso depende
 * del juego. Ahora se calcula una vez por tamano: por cada punto de la salida, en tmp, la columna y la fila de origen y el peso de
 * la mezcla (bit 31: fuera del cristal), y en crt_m su brillo. En cada cuadro queda la mezcla de dos puntos y la mascara. Sale
 * exactamente lo mismo que antes (tests/test_filtro_695.c lo compara punto a punto); con un juego de mas de 512 de ancho o alto (no
 * cabe en la tabla), como antes. */
#define CRT_FUERA 0x80000000u
static void crt_tabla(struct ef_estado *e, int w, int h, int ow, int oh)
{
    for (int y = 0; y < oh; y++) {
        int32_t ny = e->ny[y], fy = e->fy[y]; uint32_t vy = e->vy[y];
        uint32_t *t = e->tmp + (uint32_t)y * (uint32_t)ow; uint8_t *mm = e->crt_m + (uint32_t)y * (uint32_t)ow;
        for (int x = 0; x < ow; x++) {
            int32_t ux = (e->nx[x] * fy) >> 15, uy = (ny * e->fx[x]) >> 15;
            if (ux <= -32768 || ux >= 32768 || uy <= -32768 || uy >= 32768) { t[x] = CRT_FUERA; mm[x] = 0; continue; }
            int32_t sx = (ux + 32768) * w - 32768, sy = (uy + 32768) * h;
            int x0 = sx >> 16, fx = (sx >> 8) & 255;
            if (sx < 0) { x0 = 0; fx = 0; }
            if (x0 >= w) x0 = w - 1;
            int fila = lim(sy >> 16, 0, h - 1);
            uint32_t pf = PERFIL[(sy >> 11) & 31];
            t[x] = (uint32_t)x0 | (uint32_t)fila << 9 | (uint32_t)fx << 18;
            mm[x] = (uint8_t)((pf * ((vy * e->vx[x]) >> 12)) >> 12);
        }
    }
    e->crt_ok = 1;
}
static void crt_rapido(struct ef_estado *e, const uint32_t *s, int w, int st, uint32_t *d, int ow, int y0, int y1)
{
    uint16_t alto[256], bajo[256];                                    /* el brillo con la mascara: el subpixel encendido y los otros */
    for (uint32_t m = 0; m < 256; m++) { alto[m] = (uint16_t)((m * 358) >> 8); bajo[m] = (uint16_t)((m * 270) >> 8); }
    for (int y = y0; y < y1; y++) {
        const uint32_t *t = e->tmp + (uint32_t)y * (uint32_t)ow; const uint8_t *mm = e->crt_m + (uint32_t)y * (uint32_t)ow;
        uint32_t *o = d + (uint32_t)y * (uint32_t)ow;
        int k = 0;
        for (int x = 0; x < ow; x++, k = k == 2 ? 0 : k + 1) {
            uint32_t v = t[x];
            if (v & CRT_FUERA) { o[x] = 0; continue; }
            int x0 = (int)(v & 511u), x1 = x0 + 1 < w ? x0 + 1 : w - 1;
            const uint32_t *f = s + (v >> 9 & 511u) * (uint32_t)st;
            uint32_t c = mezcla(f[x0], f[x1], v >> 18 & 255u);
            uint32_t a = alto[mm[x]], b = bajo[mm[x]];
            uint32_t r = ((c >> 16 & 255) * (k == 0 ? a : b)) >> 8, g = ((c >> 8 & 255) * (k == 1 ? a : b)) >> 8, bl = ((c & 255) * (k == 2 ? a : b)) >> 8;
            o[x] = (r > 255 ? 255 : r) << 16 | (g > 255 ? 255 : g) << 8 | (bl > 255 ? 255 : bl);
        }
    }
}
static void crt(struct ef_estado *e, const uint32_t *s, int w, int h, int st, uint32_t *d, int ow, int y0, int y1)
{
    if (e->crt_ok && ef_crt_tablas) { crt_rapido(e, s, w, st, d, ow, y0, y1); return; }   /* SOMA_797_CRT */
    for (int y = y0; y < y1; y++) {
        uint32_t *o = d + (uint32_t)y * (uint32_t)ow;
        int32_t ny = e->ny[y], fy = e->fy[y]; uint32_t vy = e->vy[y];
        int k = 0;
        for (int x = 0; x < ow; x++, k = k == 2 ? 0 : k + 1) {            /* SOMA_717: multiplicaciones de 32 bits (caben) y sin el modulo */
            int32_t ux = (e->nx[x] * fy) >> 15, uy = (ny * e->fx[x]) >> 15;
            if (ux <= -32768 || ux >= 32768 || uy <= -32768 || uy >= 32768) { o[x] = 0; continue; }   /* fuera del cristal */
            int32_t sx = (ux + 32768) * w - 32768, sy = (uy + 32768) * h;   /* 16.16 */
            int x0 = sx >> 16, fx = (sx >> 8) & 255;
            if (sx < 0) { x0 = 0; fx = 0; }
            int x1 = x0 + 1 < w ? x0 + 1 : w - 1; if (x0 >= w) x0 = w - 1;
            int fila = lim(sy >> 16, 0, h - 1);
            const uint32_t *f = s + (uint32_t)fila * (uint32_t)st;
            uint32_t c = mezcla(f[x0], f[x1], (uint32_t)fx);
            uint32_t pf = PERFIL[(sy >> 11) & 31];
            uint32_t m = (pf * ((vy * e->vx[x]) >> 12)) >> 12;          /* perfil x vineta, Q8 */
            /* mascara de apertura: un subpixel de cada tres; el brillo, compensado (x 1,4) */
            uint32_t alto = (m * 358) >> 8, bajo = (m * 270) >> 8;      /* SOMA_717: dos productos por punto, no seis */
            uint32_t r = ((c >> 16 & 255) * (k == 0 ? alto : bajo)) >> 8, g = ((c >> 8 & 255) * (k == 1 ? alto : bajo)) >> 8, b = ((c & 255) * (k == 2 ? alto : bajo)) >> 8;
            o[x] = (r > 255 ? 255 : r) << 16 | (g > 255 ? 255 : g) << 8 | (b > 255 ? 255 : b);
        }
    }
}
static void lcd(struct ef_estado *e, const uint32_t *s, int w, int h, int st, uint32_t *d, int ow, int oh)
{
    /* la estela: cada pixel es 3/4 el de ahora y 1/4 el de antes */
    if (w * h > EF_SRC_MAX) { nitida(e, s, w, h, st, d, ow, 0, oh); return; }
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
        uint32_t c = s[(uint32_t)y * (uint32_t)st + (uint32_t)x], *a = &e->ant[y * w + x];
        uint32_t v = e->hay_ant ? mezcla(c, *a, 64) : c;
        *a = c; e->tmp[y * w + x] = v;
    }
    e->hay_ant = 1;
    for (int y = 0; y < oh; y++) {
        int fy = lim((e->cy[y] + 32768) >> 16, 0, h - 1), fy2 = y + 1 < oh ? lim((e->cy[y + 1] + 32768) >> 16, 0, h - 1) : -1;
        int borde_y = fy2 != fy && oh >= 2 * h;
        const uint32_t *f = e->tmp + fy * w;
        uint32_t *o = d + (uint32_t)y * (uint32_t)ow;
        if (borde_y) for (int x = 0; x < ow; x++) o[x] = escala(f[e->cerca[x]], 170);   /* la rejilla entre pixeles */
        else for (int x = 0; x < ow; x++) o[x] = e->borde[x] ? escala(f[e->cerca[x]], 170) : f[e->cerca[x]];
    }
}
/* AdvMAME Scale2x / Scale3x: agranda sin emborronar, redondeando las diagonales */
static void scale2x(const uint32_t *s, int w, int h, int st, uint32_t *o)
{
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
        uint32_t E = s[y * st + x], B = y ? s[(y - 1) * st + x] : E, H = y + 1 < h ? s[(y + 1) * st + x] : E;
        uint32_t D = x ? s[y * st + x - 1] : E, F = x + 1 < w ? s[y * st + x + 1] : E;
        uint32_t e0 = E, e1 = E, e2 = E, e3 = E;
        if (B != H && D != F) { if (D == B) e0 = D; if (B == F) e1 = F; if (D == H) e2 = D; if (H == F) e3 = F; }
        uint32_t *p = o + (uint32_t)(2 * y) * (uint32_t)(2 * w) + (uint32_t)(2 * x);
        p[0] = e0; p[1] = e1; p[2 * w] = e2; p[2 * w + 1] = e3;
    }
}
static void scale3x(const uint32_t *s, int w, int h, int st, uint32_t *o)
{
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
        int xa = x ? x - 1 : x, xb = x + 1 < w ? x + 1 : x, ya = y ? y - 1 : y, yb = y + 1 < h ? y + 1 : y;
        uint32_t A = s[ya * st + xa], B = s[ya * st + x], C = s[ya * st + xb], D = s[y * st + xa], E = s[y * st + x], F = s[y * st + xb];
        uint32_t G = s[yb * st + xa], H = s[yb * st + x], I = s[yb * st + xb];
        uint32_t r[9] = { E, E, E, E, E, E, E, E, E };
        if (B != H && D != F) {
            r[0] = D == B ? D : E;
            r[1] = (D == B && E != C) || (B == F && E != A) ? B : E;
            r[2] = B == F ? F : E;
            r[3] = (D == B && E != G) || (D == H && E != A) ? D : E;
            r[5] = (B == F && E != I) || (H == F && E != C) ? F : E;
            r[6] = D == H ? D : E;
            r[7] = (D == H && E != I) || (H == F && E != G) ? H : E;
            r[8] = H == F ? F : E;
        }
        uint32_t *p = o + (uint32_t)(3 * y) * (uint32_t)(3 * w) + (uint32_t)(3 * x);
        for (int j = 0; j < 3; j++) for (int i = 0; i < 3; i++) p[(uint32_t)j * (uint32_t)(3 * w) + (uint32_t)i] = r[j * 3 + i];
    }
}
static void pixel(struct ef_estado *e, const uint32_t *s, int w, int h, int st, uint32_t *d, int ow, int oh)
{
    int k = w * 3 <= EF_MAX_W && h * 3 <= EF_MAX_H && ow >= w * 3 ? 3 : w * 2 <= EF_MAX_W && h * 2 <= EF_MAX_H ? 2 : 1;
    if (k == 1) { nitida(e, s, w, h, st, d, ow, 0, oh); return; }
    if (k == 3) scale3x(s, w, h, st, e->tmp); else scale2x(s, w, h, st, e->tmp);
    int tw = w * k, th = h * k;
    for (int x = 0; x < ow; x++) e->px[x] = (int16_t)lim((int)(((int64_t)(2 * x + 1) * tw) / (2 * ow)), 0, tw - 1);   /* SOMA_717: una vez por cuadro */
    for (int y = 0; y < oh; y++) {
        const uint32_t *f = e->tmp + (uint32_t)lim((int)(((int64_t)(2 * y + 1) * th) / (2 * oh)), 0, th - 1) * (uint32_t)tw;
        uint32_t *o = d + (uint32_t)y * (uint32_t)ow;
        for (int x = 0; x < ow; x++) o[x] = f[e->px[x]];
    }
}

/* SOMA_797_CRT: las tablas y si el modo se puede repartir por filas (los que no miran mas que su fila de origen) */
int ef_prepara(struct ef_estado *e, int modo, int w, int h, int st, int ow, int oh)
{
    if (w <= 0 || h <= 0 || st < w || ow <= 0 || oh <= 0 || ow > EF_MAX_W || oh > EF_MAX_H) return 0;
    if (modo < 0 || modo >= EF_N) modo = EF_NITIDA;
    tablas(e, modo, w, h, ow, oh);
    return modo != EF_LCD && modo != EF_PIXEL;
}
void ef_filas(struct ef_estado *e, int modo, const uint32_t *src, int w, int h, int st, uint32_t *dst, int ow, int oh, int y0, int y1, int parte)
{
    if (!src || !dst || w <= 0 || h <= 0 || st < w || ow <= 0 || oh <= 0 || ow > EF_MAX_W || oh > EF_MAX_H) return;
    if (y0 < 0) y0 = 0;
    if (y1 > oh) y1 = oh;
    if (y0 >= y1) return;
    switch (modo) {
    case EF_SUAVE: suave(e, src, w, h, st, dst, ow, y0, y1, parte ? e->fila2 : e->fila); break;
    case EF_LINEAS: lineas(e, src, w, h, st, dst, ow, y0, y1); break;
    case EF_CRT: crt(e, src, w, h, st, dst, ow, y0, y1); break;
    default: nitida(e, src, w, h, st, dst, ow, y0, y1); break;
    }
}
void ef_aplica(struct ef_estado *e, int modo, const uint32_t *src, int w, int h, int st, uint32_t *dst, int ow, int oh)
{
    if (!src || !dst || w <= 0 || h <= 0 || st < w || ow <= 0 || oh <= 0) return;
    if (ow > EF_MAX_W) ow = EF_MAX_W;
    if (oh > EF_MAX_H) oh = EF_MAX_H;
    if (modo < 0 || modo >= EF_N) modo = EF_NITIDA;
    tablas(e, modo, w, h, ow, oh);
    switch (modo) {
    case EF_LCD: lcd(e, src, w, h, st, dst, ow, oh); break;
    case EF_PIXEL: pixel(e, src, w, h, st, dst, ow, oh); break;
    default: ef_filas(e, modo, src, w, h, st, dst, ow, oh, 0, oh, 0); break;
    }
}
