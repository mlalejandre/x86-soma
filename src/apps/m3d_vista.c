/* SOMA_813_MODELADO_3D: ver m3d_vista.h */
#include <stdint.h>
#include <stddef.h>
#include "m3d_vista.h"
#include "mem.h"

#define CERCA   30              /* mm: el plano cercano */
#define SUB     16              /* subpixeles por pixel */
#define LIM_XY  (1LL << 28)     /* coordenadas de pantalla (subpixeles) antes de recortar */

/* ---------------------------------------------------------------- la camara */
void m3d_cam_inicial(struct m3d_cam *C) { C->giro = -35; C->altura = 25; C->dist = 7000; C->centro[0] = 0; C->centro[1] = 0; C->centro[2] = 500; }
void m3d_cam_ejes(const struct m3d_cam *C, int32_t R[3], int32_t U[3], int32_t F[3])
{
    int32_t st = m3d_sen(C->giro), ct = m3d_cos(C->giro), sp = m3d_sen(C->altura), cp = m3d_cos(C->altura);
    R[0] = ct; R[1] = -st; R[2] = 0;
    F[0] = (int32_t)(((int64_t)st * cp) >> 16); F[1] = (int32_t)(((int64_t)ct * cp) >> 16); F[2] = -sp;
    U[0] = (int32_t)(((int64_t)st * sp) >> 16); U[1] = (int32_t)(((int64_t)ct * sp) >> 16); U[2] = cp;
}
void m3d_cam_orbita(struct m3d_cam *C, int dg, int da)
{
    C->giro = (C->giro + dg) % 360; if (C->giro > 180) C->giro -= 360; if (C->giro < -180) C->giro += 360;
    C->altura += da; if (C->altura > 89) C->altura = 89; if (C->altura < -89) C->altura = -89;
}
void m3d_cam_acerca(struct m3d_cam *C, int pasos)
{
    while (pasos > 0) { C->dist = (int32_t)((int64_t)C->dist * 85 / 100); pasos--; }
    while (pasos < 0) { C->dist = (int32_t)((int64_t)C->dist * 118 / 100); pasos++; }
    if (C->dist < 150) C->dist = 150;
    if (C->dist > 900000) C->dist = 900000;
}
static int32_t focal(int alto) { return (int32_t)alto * 115 / 100 + 1; }
void m3d_cam_desplaza(struct m3d_cam *C, int dx, int dy, int alto_px)
{
    int32_t R[3], U[3], F[3]; m3d_cam_ejes(C, R, U, F);
    int64_t mmpx = ((int64_t)C->dist << 16) / focal(alto_px > 0 ? alto_px : 600);   /* mm por pixel (Q16) a la distancia del centro */
    for (int e = 0; e < 3; e++) C->centro[e] -= (int32_t)((((int64_t)dx * R[e] - (int64_t)dy * U[e]) >> 16) * mmpx >> 16);
}
void m3d_cam_encuadra(struct m3d_cam *C, const struct m3d_escena *E)
{
    int32_t mn[3], mx[3];
    if (!m3d_caja_escena(E, mn, mx)) { m3d_cam_inicial(C); return; }
    uint64_t r2 = 0;
    for (int e = 0; e < 3; e++) { C->centro[e] = (int32_t)(((int64_t)mn[e] + mx[e]) / 2); int64_t h = ((int64_t)mx[e] - mn[e]) / 2; r2 += (uint64_t)(h * h); }
    int64_t r = m3d_isqrt64(r2);
    int64_t d = r * 21 / 10 + 300; if (d < 600) d = 600; if (d > 900000) d = 900000;
    C->dist = (int32_t)d;
}

/* ---------------------------------------------------------------- el bufer */
int m3d_vista_tam(struct m3d_vista *V, int w, int h)
{
    if (w < 1) w = 1;
    if (h < 1) h = 1;
    int n = w * h;
    if (n > V->cap) {
        m3d_vista_libera(V);
        V->px = (uint32_t *)kmalloc((size_t)n * 4u); V->z = (uint32_t *)kmalloc((size_t)n * 4u); V->id = (uint16_t *)kmalloc((size_t)n * 2u);
        if (!V->px || !V->z || !V->id) { m3d_vista_libera(V); return -1; }
        V->cap = n;
    }
    V->ancho = w; V->alto = h;
    return 0;
}
void m3d_vista_libera(struct m3d_vista *V)
{
    if (V->px) kfree(V->px);
    if (V->z) kfree(V->z);
    if (V->id) kfree(V->id);
    V->px = 0; V->z = 0; V->id = 0; V->cap = 0; V->ancho = V->alto = 0;
}
int m3d_vista_objeto(const struct m3d_vista *V, int x, int y)
{
    if (!V->id || x < 0 || y < 0 || x >= V->ancho || y >= V->alto) return -1;
    return (int)V->id[y * V->ancho + x] - 1;
}

/* ---------------------------------------------------------------- la proyeccion */
struct q { int32_t R[3], U[3], F[3]; int64_t ojo[3]; int64_t f16; int64_t cx16, cy16; int w, h; };
static void prepara(struct q *Q, const struct m3d_vista *V, const struct m3d_cam *C)
{
    m3d_cam_ejes(C, Q->R, Q->U, Q->F);
    for (int e = 0; e < 3; e++) Q->ojo[e] = C->centro[e] - (((int64_t)C->dist * Q->F[e]) >> 16);
    Q->f16 = (int64_t)focal(V->alto) * SUB;
    Q->cx16 = (int64_t)V->ancho * SUB / 2; Q->cy16 = (int64_t)V->alto * SUB / 2;
    Q->w = V->ancho; Q->h = V->alto;
}
static void a_cam(const struct q *Q, const int32_t p[3], int64_t c[3])
{
    int64_t d0 = p[0] - Q->ojo[0], d1 = p[1] - Q->ojo[1], d2 = p[2] - Q->ojo[2];
    c[0] = (d0 * Q->R[0] + d1 * Q->R[1] + d2 * Q->R[2]) >> 16;
    c[1] = (d0 * Q->U[0] + d1 * Q->U[1] + d2 * Q->U[2]) >> 16;
    c[2] = (d0 * Q->F[0] + d1 * Q->F[1] + d2 * Q->F[2]) >> 16;
}
struct sv { int64_t x, y, w; };                            /* un vertice en la pantalla: subpixeles y 1/z (Q0) */
static int64_t lim(int64_t v) { return v > LIM_XY ? LIM_XY : v < -LIM_XY ? -LIM_XY : v; }
static void proyecta(const struct q *Q, const int64_t c[3], struct sv *o)
{
    int64_t z = c[2] < CERCA ? CERCA : c[2];
    o->x = lim(Q->cx16 + c[0] * Q->f16 / z);
    o->y = lim(Q->cy16 - c[1] * Q->f16 / z);
    o->w = ((int64_t)1 << 26) / z;
}
int m3d_vista_proyecta(const struct m3d_vista *V, const struct m3d_cam *C, const int32_t p[3], int *sx, int *sy)
{
    struct q Q; prepara(&Q, V, C);
    int64_t c[3]; a_cam(&Q, p, c);
    if (c[2] < CERCA) return 0;
    struct sv s; proyecta(&Q, c, &s);
    *sx = (int)(s.x / SUB); *sy = (int)(s.y / SUB);
    return 1;
}
int64_t m3d_vista_mm_px(const struct m3d_vista *V, const struct m3d_cam *C, const int32_t p[3])
{
    struct q Q; prepara(&Q, V, C);
    int64_t c[3]; a_cam(&Q, p, c);
    int64_t z = c[2] < CERCA ? C->dist : c[2];
    return (z << 16) / focal(V->alto);
}
/* recorta un poligono contra x (k = 0) o y (k = 1): lado < 0 quiere v >= l; lado > 0 quiere v <= l */
static int recorta(const struct sv *in, int n, struct sv *out, int k, int64_t l, int lado)
{
    int m = 0;
    for (int i = 0; i < n; i++) {
        const struct sv *a = &in[i], *b = &in[(i + 1) % n];
        int64_t va = k ? a->y : a->x, vb = k ? b->y : b->x;
        int da = lado < 0 ? va >= l : va <= l, db = lado < 0 ? vb >= l : vb <= l;
        if (da) out[m++] = *a;
        if (da != db) {
            int64_t num = l - va, den = vb - va;
            struct sv p;
            p.x = a->x + (b->x - a->x) * num / den; p.y = a->y + (b->y - a->y) * num / den; p.w = a->w + (b->w - a->w) * num / den;
            if (k) p.y = l; else p.x = l;
            out[m++] = p;
        }
    }
    return m;
}

/* ---------------------------------------------------------------- triangulos */
/* SOMA_1626_MODELADO_RAPIDO: el triangulo se prepara una vez (tri_prepara) y se pinta despues, junto con los demas y en varios nucleos: cada uno, sus
 * filas, de 16 en 16 (tri_filas). En cada punto se miran en el mismo orden que antes: sale lo mismo */
struct tri { int32_t x0, x1, y0, y1; int64_t e0[3], ex[3], ey[3], w0, wx, wy; uint32_t col; uint16_t id; };
#define TRIS_MAX 6000
#define FAJA 16
struct lote { struct m3d_vista *V; struct tri *t; int n; int cy0, cy1, cx0, cx1, marca; };   /* c*: la caja de lo elegido (marca: su numero) */
void (*m3d_reparte)(void (*f)(int parte, int de, void *arg), void *arg);
static void en_partes(void (*f)(int, int, void *), void *arg) { if (m3d_reparte) m3d_reparte(f, arg); else f(0, 1, arg); }
static void tri_filas(const struct m3d_vista *V, const struct tri *t, int ya, int yb)
{
    if (ya < t->y0) ya = t->y0;
    if (yb > t->y1 + 1) yb = t->y1 + 1;
    if (ya >= yb) return;
    const int64_t d = ya - t->y0, ex0 = t->ex[0], ex1 = t->ex[1], ex2 = t->ex[2], wx = t->wx; const int ini = t->x0, fin = t->x1; const uint32_t col = t->col; const uint16_t id = t->id;
    int64_t a0 = t->e0[0] + d * t->ey[0], a1 = t->e0[1] + d * t->ey[1], a2 = t->e0[2] + d * t->ey[2], w0 = t->w0 + d * t->wy;
    for (int y = ya; y < yb; y++) {
        int64_t E0 = a0, E1 = a1, E2 = a2, W = w0;
        uint32_t *pp = V->px + y * V->ancho, *zz = V->z + y * V->ancho; uint16_t *ii = V->id + y * V->ancho;
        for (int x = ini; x <= fin; x++) {
            if ((E0 | E1 | E2) >= 0) {
                int64_t wz = W >> 8;
                uint32_t z = wz <= 0 ? 1u : wz > 0xFFFFFFFFLL ? 0xFFFFFFFFu : (uint32_t)wz;
                if (z > zz[x]) { zz[x] = z; pp[x] = col; ii[x] = id; }
            }
            E0 += ex0; E1 += ex1; E2 += ex2; W += wx;
        }
        a0 += t->ey[0]; a1 += t->ey[1]; a2 += t->ey[2]; w0 += t->wy;
    }
}
static void lote_parte(int parte, int de, void *arg)
{
    const struct lote *L = (const struct lote *)arg;
    for (int y = parte * FAJA; y < L->V->alto; y += de * FAJA) for (int i = 0; i < L->n; i++) tri_filas(L->V, &L->t[i], y, y + FAJA);
}
static void lote_pinta(struct lote *L) { if (L->n) en_partes(lote_parte, L); L->n = 0; }
static void raster(struct lote *L, struct sv a, struct sv b, struct sv c, uint32_t col, uint16_t id)
{
    const struct m3d_vista *V = L->V;
    int64_t area = (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);
    if (area == 0) return;
    if (area < 0) { struct sv t = b; b = c; c = t; area = -area; }
    int64_t mnx = a.x < b.x ? (a.x < c.x ? a.x : c.x) : (b.x < c.x ? b.x : c.x);
    int64_t mxx = a.x > b.x ? (a.x > c.x ? a.x : c.x) : (b.x > c.x ? b.x : c.x);
    int64_t mny = a.y < b.y ? (a.y < c.y ? a.y : c.y) : (b.y < c.y ? b.y : c.y);
    int64_t mxy = a.y > b.y ? (a.y > c.y ? a.y : c.y) : (b.y > c.y ? b.y : c.y);
    int x0 = (int)(mnx / SUB), x1 = (int)((mxx + SUB - 1) / SUB), y0 = (int)(mny / SUB), y1 = (int)((mxy + SUB - 1) / SUB);
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 > V->ancho - 1) x1 = V->ancho - 1;
    if (y1 > V->alto - 1) y1 = V->alto - 1;
    if (x0 > x1 || y0 > y1) return;
    /* la profundidad (1/z) como plano en la pantalla, Q16 por subpixel */
    int64_t gx = (((b.w - a.w) * (c.y - a.y) - (c.w - a.w) * (b.y - a.y)) * 65536) / area;
    int64_t gy = (((c.w - a.w) * (b.x - a.x) - (b.w - a.w) * (c.x - a.x)) * 65536) / area;
    const int64_t GM = (int64_t)1 << 38;                     /* astillas casi sin area: sin desbordar (su profundidad da igual) */
    if (gx > GM) gx = GM;
    if (gx < -GM) gx = -GM;
    if (gy > GM) gy = GM;
    if (gy < -GM) gy = -GM;
    int64_t px0 = (int64_t)x0 * SUB + SUB / 2, py0 = (int64_t)y0 * SUB + SUB / 2;
    /* las tres aristas: E(P) = (q.x - p.x)(P.y - p.y) - (q.y - p.y)(P.x - p.x) */
    const struct sv *P[3] = { &b, &c, &a }, *Qv[3] = { &c, &a, &b };
    int64_t e0[3], ex[3], ey[3];
    for (int k = 0; k < 3; k++) {
        ex[k] = -(Qv[k]->y - P[k]->y) * SUB; ey[k] = (Qv[k]->x - P[k]->x) * SUB;
        e0[k] = (Qv[k]->x - P[k]->x) * (py0 - P[k]->y) - (Qv[k]->y - P[k]->y) * (px0 - P[k]->x);
    }
    int64_t w0 = ((int64_t)a.w << 16) + gx * (px0 - a.x) + gy * (py0 - a.y);
    int64_t wx = gx * SUB, wy = gy * SUB;
    struct tri uno, *t = L->t ? &L->t[L->n] : &uno;
    t->x0 = x0; t->x1 = x1; t->y0 = y0; t->y1 = y1; t->w0 = w0; t->wx = wx; t->wy = wy; t->col = col; t->id = id;
    for (int k = 0; k < 3; k++) { t->e0[k] = e0[k]; t->ex[k] = ex[k]; t->ey[k] = ey[k]; }
    if (id == L->marca) { if (x0 < L->cx0) L->cx0 = x0; if (x1 > L->cx1) L->cx1 = x1; if (y0 < L->cy0) L->cy0 = y0; if (y1 > L->cy1) L->cy1 = y1; }
    if (!L->t) { tri_filas(V, t, 0, V->alto); return; }                /* sin memoria para la lista: como antes, uno a uno */
    if (++L->n >= TRIS_MAX) lote_pinta(L);
}
static int poligono_pantalla(const struct q *Q, const int64_t c[][3], int n, struct sv *out)
{
    struct sv a[12], b[12];
    for (int i = 0; i < n; i++) proyecta(Q, c[i], &a[i]);
    int64_t G = (int64_t)(Q->w > Q->h ? Q->w : Q->h) * SUB * 2;   /* banda de guarda: no hace falta recortar al borde exacto */
    int m = recorta(a, n, b, 0, -G, -1);
    m = recorta(b, m, a, 0, (int64_t)Q->w * SUB + G, 1);
    m = recorta(a, m, b, 1, -G, -1);
    m = recorta(b, m, a, 1, (int64_t)Q->h * SUB + G, 1);
    for (int i = 0; i < m; i++) out[i] = a[i];
    return m;
}
/* recorta contra el plano cercano (en el espacio de la camara) */
static int cerca(const int64_t in[][3], int n, int64_t out[][3])
{
    int m = 0;
    for (int i = 0; i < n; i++) {
        const int64_t *a = in[i], *b = in[(i + 1) % n];
        int da = a[2] >= CERCA, db = b[2] >= CERCA;
        if (da) { out[m][0] = a[0]; out[m][1] = a[1]; out[m][2] = a[2]; m++; }
        if (da != db) {
            int64_t num = CERCA - a[2], den = b[2] - a[2];
            out[m][0] = a[0] + (b[0] - a[0]) * num / den; out[m][1] = a[1] + (b[1] - a[1]) * num / den; out[m][2] = CERCA; m++;
        }
    }
    return m;
}
struct ctx { struct lote *L; struct m3d_vista *V; const struct q *Q; uint32_t col; uint16_t id; int dos_caras, alambre; uint32_t col_alambre; };
static void linea_pant(struct m3d_vista *V, struct sv a, struct sv b, uint32_t col, int prof);
static uint32_t sombrea(uint32_t c, int i) { if (i > 255) i = 255; if (i < 0) i = 0; uint32_t r = ((c >> 16) & 255u) * (uint32_t)i / 255u, g = ((c >> 8) & 255u) * (uint32_t)i / 255u, b = (c & 255u) * (uint32_t)i / 255u; return r << 16 | g << 8 | b; }
static const int32_t LUZ[3] = { 22938, -36045, 49807 };     /* (0.35, -0.55, 0.76) normalizado */
static void tri_mundo(void *arg, const int32_t t[9])
{
    struct ctx *X = (struct ctx *)arg;
    const struct q *Q = X->Q;
    int64_t nx, ny, nz;
    {   int64_t ux = (int64_t)t[3] - t[0], uy = (int64_t)t[4] - t[1], uz = (int64_t)t[5] - t[2], vx = (int64_t)t[6] - t[0], vy = (int64_t)t[7] - t[1], vz = (int64_t)t[8] - t[2];
        while (ux > (1 << 29) || ux < -(1 << 29) || uy > (1 << 29) || uy < -(1 << 29) || uz > (1 << 29) || uz < -(1 << 29) ||
               vx > (1 << 29) || vx < -(1 << 29) || vy > (1 << 29) || vy < -(1 << 29) || vz > (1 << 29) || vz < -(1 << 29)) { ux >>= 2; uy >>= 2; uz >>= 2; vx >>= 2; vy >>= 2; vz >>= 2; }
        nx = uy * vz - uz * vy; ny = uz * vx - ux * vz; nz = ux * vy - uy * vx; }
    if (!nx && !ny && !nz) return;
    while (nx > (1 << 30) || nx < -(1 << 30) || ny > (1 << 30) || ny < -(1 << 30) || nz > (1 << 30) || nz < -(1 << 30)) { nx >>= 2; ny >>= 2; nz >>= 2; }
    /* de cara o de espaldas a la camara */
    int64_t vx = t[0] - Q->ojo[0], vy = t[1] - Q->ojo[1], vz = t[2] - Q->ojo[2];
    while (vx > (1 << 28) || vx < -(1 << 28) || vy > (1 << 28) || vy < -(1 << 28) || vz > (1 << 28) || vz < -(1 << 28)) { vx >>= 2; vy >>= 2; vz >>= 2; }
    int64_t dot = nx * vx + ny * vy + nz * vz;
    if (dot >= 0 && !X->alambre) {
        if (!X->dos_caras) return;
        nx = -nx; ny = -ny; nz = -nz;
    }
    int64_t c[3][3], cc[8][3];
    for (int k = 0; k < 3; k++) a_cam(Q, t + k * 3, c[k]);
    if (c[0][2] < CERCA && c[1][2] < CERCA && c[2][2] < CERCA) return;
    int n = cerca((const int64_t (*)[3])c, 3, cc);
    if (n < 3) return;
    struct sv s[12];
    int m = poligono_pantalla(Q, (const int64_t (*)[3])cc, n, s);
    if (m < 3) return;
    if (X->alambre) {
        for (int i = 0; i < m; i++) linea_pant(X->V, s[i], s[(i + 1) % m], X->col_alambre, 0);
        X->V->tris++;
        return;
    }
    uint32_t L = m3d_isqrt64((uint64_t)(nx * nx) + (uint64_t)(ny * ny) + (uint64_t)(nz * nz));
    if (!L) return;
    int64_t qx = nx * 65536 / L, qy = ny * 65536 / L, qz = nz * 65536 / L;
    int64_t dl = (qx * LUZ[0] + qy * LUZ[1] + qz * LUZ[2]) >> 16;
    int64_t dc = -((qx * Q->F[0] + qy * Q->F[1] + qz * Q->F[2]) >> 16);
    int I = 62 + (int)((dl > 0 ? dl : 0) * 150 >> 16) + (int)((dc > 0 ? dc : 0) * 70 >> 16);
    uint32_t col = sombrea(X->col, I);
    for (int i = 1; i + 1 < m; i++) raster(X->L, s[0], s[i], s[i + 1], col, X->id);
    X->V->tris++;
}

/* ---------------------------------------------------------------- lineas */
static void linea_pant(struct m3d_vista *V, struct sv a, struct sv b, uint32_t col, int prof)
{
    /* recorte al rectangulo de la vista */
    int64_t X0 = 0, X1 = (int64_t)V->ancho * SUB - 1, Y0 = 0, Y1 = (int64_t)V->alto * SUB - 1;
    for (int it = 0; it < 4; it++) {
        int ca = (a.x < X0) | (a.x > X1) << 1 | (a.y < Y0) << 2 | (a.y > Y1) << 3;
        int cb = (b.x < X0) | (b.x > X1) << 1 | (b.y < Y0) << 2 | (b.y > Y1) << 3;
        if (!(ca | cb)) break;
        if (ca & cb) return;
        struct sv *p = ca ? &a : &b; int cp = ca ? ca : cb; struct sv o = ca ? b : a;
        int64_t l; int k;
        if (cp & 1) { l = X0; k = 0; } else if (cp & 2) { l = X1; k = 0; } else if (cp & 4) { l = Y0; k = 1; } else { l = Y1; k = 1; }
        int64_t vp = k ? p->y : p->x, vo = k ? o.y : o.x, den = vo - vp;
        if (!den) return;
        int64_t num = l - vp;
        p->x = p->x + (o.x - p->x) * num / den; p->y = p->y + (o.y - p->y) * num / den; p->w = p->w + (o.w - p->w) * num / den;
        if (k) p->y = l; else p->x = l;
    }
    if (a.x < 0 || a.y < 0 || b.x < 0 || b.y < 0 || a.x > (int64_t)V->ancho * SUB || b.x > (int64_t)V->ancho * SUB || a.y > (int64_t)V->alto * SUB || b.y > (int64_t)V->alto * SUB) return;
    int64_t dx = b.x - a.x, dy = b.y - a.y;
    int64_t adx = dx < 0 ? -dx : dx, ady = dy < 0 ? -dy : dy;
    int64_t pasos = (adx > ady ? adx : ady) / SUB + 1;
    if (pasos > 20000) pasos = 20000;
    for (int64_t i = 0; i <= pasos; i++) {
        int x = (int)((a.x + dx * i / pasos) / SUB), y = (int)((a.y + dy * i / pasos) / SUB);
        if (x < 0 || y < 0 || x >= V->ancho || y >= V->alto) continue;
        int o = y * V->ancho + x;
        if (prof) {
            int64_t w = a.w + (b.w - a.w) * i / pasos;
            uint32_t z = (uint32_t)((w << 16) >> 8);
            if (V->z[o] && V->z[o] + (z >> 9) >= z) continue;   /* con margen: lo que esta sobre el suelo tapa la rejilla */
        }
        V->px[o] = col;
    }
}
static void linea_mundo(struct m3d_vista *V, const struct q *Q, const int32_t A[3], const int32_t B[3], uint32_t col)
{
    int64_t a[3], b[3]; a_cam(Q, A, a); a_cam(Q, B, b);
    if (a[2] < CERCA && b[2] < CERCA) return;
    if (a[2] < CERCA || b[2] < CERCA) {
        int64_t *p = a[2] < CERCA ? a : b, *o = a[2] < CERCA ? b : a;
        int64_t num = CERCA - p[2], den = o[2] - p[2];
        p[0] += (o[0] - p[0]) * num / den; p[1] += (o[1] - p[1]) * num / den; p[2] = CERCA;
    }
    struct sv sa, sb; proyecta(Q, a, &sa); proyecta(Q, b, &sb);
    linea_pant(V, sa, sb, col, 1);
}
static uint32_t mezcla(uint32_t a, uint32_t b, int t)   /* t de 0 (a) a 256 (b) */
{
    uint32_t r = (((a >> 16) & 255u) * (uint32_t)(256 - t) + ((b >> 16) & 255u) * (uint32_t)t) >> 8;
    uint32_t g = (((a >> 8) & 255u) * (uint32_t)(256 - t) + ((b >> 8) & 255u) * (uint32_t)t) >> 8;
    uint32_t c = ((a & 255u) * (uint32_t)(256 - t) + (b & 255u) * (uint32_t)t) >> 8;
    return r << 16 | g << 8 | c;
}
#define FONDO_ARRIBA 0x2B3342u
#define FONDO_ABAJO  0x161B25u
static void rejilla(struct m3d_vista *V, const struct q *Q, const struct m3d_cam *C)
{
    /* de cerca, cada 10 cm; de lejos cada metro (y cada 10 m si se esta muy lejos) */
    int32_t paso = C->dist < 2500 ? 100 : C->dist > 60000 ? 10000 : 1000;
    int N = 24;
    int32_t cx = (C->centro[0] / paso) * paso, cy = (C->centro[1] / paso) * paso;
    for (int i = -N; i <= N; i++) {
        int32_t x = cx + i * paso, y = cy + i * paso;
        int32_t A[3] = { x, cy - N * paso, 0 }, B[3] = { x, cy + N * paso, 0 };
        int mayor = (x % (paso * 10)) == 0;
        uint32_t col = x == 0 ? 0x6BA84Fu : mayor ? 0x4A5364u : 0x343B48u;    /* el eje Y, verde */
        linea_mundo(V, Q, A, B, col);
        int32_t A2[3] = { cx - N * paso, y, 0 }, B2[3] = { cx + N * paso, y, 0 };
        mayor = (y % (paso * 10)) == 0;
        col = y == 0 ? 0xC4504Du : mayor ? 0x4A5364u : 0x343B48u;           /* el eje X, rojo */
        linea_mundo(V, Q, A2, B2, col);
    }
}
static void ejes_esquina(struct m3d_vista *V, const struct q *Q)
{
    if (V->ancho < 120 || V->alto < 120) return;
    int cx = V->ancho - 46, cy = 46;
    static const uint32_t COL[3] = { 0xE0605Cu, 0x7BC05Eu, 0x5B8FE0u };
    int orden[3] = { 0, 1, 2 }; int64_t prof[3];
    for (int e = 0; e < 3; e++) prof[e] = Q->F[e];
    for (int i = 0; i < 3; i++) for (int j = i + 1; j < 3; j++) if (prof[orden[j]] > prof[orden[i]]) { int t = orden[i]; orden[i] = orden[j]; orden[j] = t; }
    for (int k = 0; k < 3; k++) {
        int e = orden[k];
        struct sv a = { (int64_t)cx * SUB, (int64_t)cy * SUB, 0 }, b;
        b.x = a.x + (int64_t)Q->R[e] * 30 * SUB / 65536; b.y = a.y - (int64_t)Q->U[e] * 30 * SUB / 65536; b.w = 0;
        linea_pant(V, a, b, COL[e], 0);
        struct sv a2 = a, b2 = b; a2.x += SUB; b2.x += SUB; linea_pant(V, a2, b2, COL[e], 0);
        int bx = (int)(b.x / SUB), by = (int)(b.y / SUB);
        for (int dy = -3; dy <= 3; dy++) for (int dx = -3; dx <= 3; dx++) {
            if (dx * dx + dy * dy > 10) continue;
            int x = bx + dx, y = by + dy; if (x >= 0 && y >= 0 && x < V->ancho && y < V->alto) V->px[y * V->ancho + x] = COL[e];
        }
    }
}

/* ---------------------------------------------------------------- todo */
static void fondo_parte(int parte, int de, void *arg)
{
    struct m3d_vista *V = (struct m3d_vista *)arg; const int W = V->ancho, Hh = V->alto, a = Hh * parte / de, b = Hh * (parte + 1) / de;
    for (int y = a; y < b; y++) {
        uint32_t c = mezcla(FONDO_ARRIBA, FONDO_ABAJO, Hh > 1 ? y * 256 / (Hh - 1) : 0);
        uint32_t *p = V->px + y * W;
        for (int x = 0; x < W; x++) p[x] = c;
    }
    __builtin_memset(V->z + a * W, 0, (size_t)W * (size_t)(b - a) * 4u);
    __builtin_memset(V->id + a * W, 0, (size_t)W * (size_t)(b - a) * 2u);
}
/* el contorno del elegido: los pixeles de fuera que tocan los suyos (2 px). Solo alrededor de el */
static void contorno_parte(int parte, int de, void *arg)
{
    const struct lote *L = (const struct lote *)arg; struct m3d_vista *V = L->V; const int W = V->ancho, Hh = V->alto; const uint16_t s = (uint16_t)L->marca;
    const int xa = L->cx0 > 2 ? L->cx0 - 2 : 0, xb = L->cx1 + 3 < W ? L->cx1 + 3 : W, ya = L->cy0 > 2 ? L->cy0 - 2 : 0, yb = L->cy1 + 3 < Hh ? L->cy1 + 3 : Hh, n = yb - ya;
    if (n <= 0) return;
    for (int y = ya + n * parte / de; y < ya + n * (parte + 1) / de; y++) for (int x = xa; x < xb; x++) {
        int o = y * W + x;
        if (V->id[o] == s) continue;
        int toca = 0;
        for (int d = 1; d <= 2 && !toca; d++) {
            if (x >= d && V->id[o - d] == s) toca = 1;
            else if (x + d < W && V->id[o + d] == s) toca = 1;
            else if (y >= d && V->id[o - d * W] == s) toca = 1;
            else if (y + d < Hh && V->id[o + d * W] == s) toca = 1;
        }
        if (toca) V->px[o] = 0xFFA033u;
    }
}
void m3d_vista_pinta(struct m3d_vista *V, const struct m3d_escena *E, const struct m3d_cam *C, int sel, int modo)
{
    if (!V->px) return;
    int W = V->ancho, Hh = V->alto;
    en_partes(fondo_parte, V);
    V->tris = 0;
    struct q Q; prepara(&Q, V, C);
    struct lote L = { V, 0, 0, Hh, -1, W, -1, sel >= 0 ? sel + 1 : 0 };
    if (modo != M3D_V_ALAMBRE) L.t = (struct tri *)kmalloc(TRIS_MAX * sizeof(struct tri));
    struct ctx X; X.L = &L; X.V = V; X.Q = &Q; X.alambre = modo == M3D_V_ALAMBRE;
    if (X.alambre) rejilla(V, &Q, C);                       /* en alambre, debajo de todo (no hay caras que la tapen) */
    for (int i = 0; i < E->n; i++) {
        const struct m3d_obj *o = &E->o[i];
        X.col = o->color; X.id = (uint16_t)(i + 1);
        X.dos_caras = o->tipo == M3D_PLANO || o->tipo == M3D_MALLA;
        X.col_alambre = i == sel ? 0xFFA033u : mezcla(o->color, 0xFFFFFFu, 96);
        m3d_mundo(o, tri_mundo, &X);
    }
    lote_pinta(&L);
    if (!X.alambre) rejilla(V, &Q, C);                      /* despues de los objetos: la tapan */
    if (sel >= 0 && sel < E->n && !X.alambre) en_partes(contorno_parte, &L);
    if (L.t) kfree(L.t);
    ejes_esquina(V, &Q);
}
