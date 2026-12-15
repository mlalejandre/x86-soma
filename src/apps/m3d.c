/* SOMA_813_MODELADO_3D: ver m3d.h */
#include <stdint.h>
#include <stddef.h>
#include "m3d.h"
#include "mem.h"

/* ---------------------------------------------------------------- ayudas de texto */
static uint32_t sl(const char *s) { uint32_t n = 0; while (s && s[n]) n++; return n; }
static void cpy(char *d, const char *s, uint32_t cap) { uint32_t i = 0; if (!cap) return; while (s && s[i] && i + 1 < cap) { d[i] = s[i]; i++; } d[i] = 0; }
static void put(char *d, uint32_t cap, uint32_t *p, const char *s) { while (s && *s && *p + 1 < cap) d[(*p)++] = *s++; if (cap) d[*p < cap ? *p : cap - 1] = 0; }
static void putn(char *d, uint32_t cap, uint32_t *p, int64_t v)
{
    char t[24]; int k = 0; uint64_t u;
    if (v < 0) { put(d, cap, p, "-"); u = (uint64_t)(-(v + 1)) + 1u; } else u = (uint64_t)v;
    do { t[k++] = (char)('0' + u % 10u); u /= 10u; } while (u && k < 22);
    char r[24]; int j = 0; while (k) r[j++] = t[--k]; r[j] = 0; put(d, cap, p, r);
}
static int baja(int c) { return c >= 'A' && c <= 'Z' ? c + 32 : c; }
/* minusculas y sin tildes (para comparar palabras) */
static void pliega(const char *s, uint32_t n, char *o, uint32_t cap)
{
    uint32_t k = 0;
    for (uint32_t i = 0; i < n && s[i] && k + 1 < cap; i++) {
        unsigned char c = (unsigned char)s[i];
        if (c == 0xC3 && i + 1 < n) {
            unsigned char d = (unsigned char)s[++i];
            o[k++] = (d == 0xA1 || d == 0x81) ? 'a' : (d == 0xA9 || d == 0x89) ? 'e' : (d == 0xAD || d == 0x8D) ? 'i' : (d == 0xB3 || d == 0x93) ? 'o' :
                     (d == 0xBA || d == 0x9A || d == 0xBC || d == 0x9C) ? 'u' : (d == 0xB1 || d == 0x91) ? 'n' : '?';
            continue;
        }
        o[k++] = (char)baja(c);
    }
    o[k] = 0;
}
static int igual(const char *a, const char *b) { while (*a && *a == *b) { a++; b++; } return !*a && !*b; }

/* ---------------------------------------------------------------- trigonometria (Q16, grados enteros) */
static const int32_t SEN90[91] = {
    0,1144,2287,3430,4572,5712,6850,7987,9121,10252,11380,12505,13626,14742,15855,16962,18064,19161,20252,21336,22415,23486,24550,
    25607,26656,27697,28729,29753,30767,31772,32768,33754,34729,35693,36647,37590,38521,39441,40348,41243,42126,42995,43852,44695,
    45525,46341,47143,47930,48703,49461,50203,50931,51643,52339,53020,53684,54332,54963,55578,56175,56756,57319,57865,58393,58903,
    59396,59870,60326,60764,61183,61584,61966,62328,62672,62997,63303,63589,63856,64104,64332,64540,64729,64898,65048,65177,65287,
    65376,65446,65496,65526,65536 };
int32_t m3d_sen(int g)
{
    g %= 360; if (g < 0) g += 360;
    if (g <= 90) return SEN90[g];
    if (g <= 180) return SEN90[180 - g];
    if (g <= 270) return -SEN90[g - 180];
    return -SEN90[360 - g];
}
int32_t m3d_cos(int g) { return m3d_sen(g + 90); }
uint32_t m3d_isqrt64(uint64_t v)
{
    uint64_t r = 0, b = (uint64_t)1 << 62;
    while (b > v) b >>= 2;
    while (b) { if (v >= r + b) { v -= r + b; r = (r >> 1) + b; } else r >>= 1; b >>= 2; }
    return (uint32_t)r;
}

/* ---------------------------------------------------------------- las primitivas en el cubo unidad (Q16: -32768..32768) */
#define H 32768
struct prim { int32_t *v; uint32_t ntri; };
static struct prim g_prim[M3D_MALLA];
static int g_prim_ok;
struct gen { int32_t *v; uint32_t n, cap; };
static void tri(struct gen *g, const int32_t a[3], const int32_t b[3], const int32_t c[3])
{
    if (g->n >= g->cap) return;
    int32_t *t = g->v + g->n * 9u;
    for (int k = 0; k < 3; k++) { t[k] = a[k]; t[3 + k] = b[k]; t[6 + k] = c[k]; }
    g->n++;
}
static void quad(struct gen *g, const int32_t a[3], const int32_t b[3], const int32_t c[3], const int32_t d[3]) { tri(g, a, b, c); tri(g, a, c, d); }
static void pt(int32_t o[3], int32_t x, int32_t y, int32_t z) { o[0] = x; o[1] = y; o[2] = z; }
#define SEG 24          /* 15 grados */
#define ANILLOS 12
static int gen_empieza(struct gen *g, uint32_t cap) { g->n = 0; g->cap = cap; g->v = (int32_t *)kmalloc(cap * 9u * sizeof(int32_t)); return g->v ? 0 : -1; }
static void gen_cubo(struct gen *g)
{
    int32_t P[8][3];
    for (int i = 0; i < 8; i++) pt(P[i], (i & 1) ? H : -H, (i & 2) ? H : -H, (i & 4) ? H : -H);
    /* cada cara en sentido antihorario vista desde fuera */
    quad(g, P[0], P[4], P[6], P[2]);   /* -X */
    quad(g, P[1], P[3], P[7], P[5]);   /* +X */
    quad(g, P[0], P[1], P[5], P[4]);   /* -Y */
    quad(g, P[2], P[6], P[7], P[3]);   /* +Y */
    quad(g, P[0], P[2], P[3], P[1]);   /* -Z */
    quad(g, P[4], P[5], P[7], P[6]);   /* +Z */
}
static void esf(int32_t o[3], int i, int j)               /* anillo i (0 = polo de abajo), meridiano j */
{
    int th = i * 180 / ANILLOS, ph = j * 360 / SEG;
    int32_t r = (int32_t)(((int64_t)H * m3d_sen(th)) >> 16);
    pt(o, (int32_t)(((int64_t)r * m3d_cos(ph)) >> 16), (int32_t)(((int64_t)r * m3d_sen(ph)) >> 16), (int32_t)(-((int64_t)H * m3d_cos(th)) >> 16));
}
static void gen_esfera(struct gen *g)
{
    for (int i = 0; i < ANILLOS; i++) for (int j = 0; j < SEG; j++) {
        int32_t a[3], b[3], c[3], d[3];
        esf(a, i, j); esf(b, i, j + 1); esf(c, i + 1, j + 1); esf(d, i + 1, j);
        if (i > 0) tri(g, a, b, c);                      /* en los polos uno de los dos es un punto */
        if (i < ANILLOS - 1) tri(g, a, c, d);
    }
}
static void aro(int32_t o[3], int j, int32_t r, int32_t z) { int ph = j * 360 / SEG; pt(o, (int32_t)(((int64_t)r * m3d_cos(ph)) >> 16), (int32_t)(((int64_t)r * m3d_sen(ph)) >> 16), z); }
static void gen_cilindro(struct gen *g)
{
    int32_t cb[3], ct[3]; pt(cb, 0, 0, -H); pt(ct, 0, 0, H);
    for (int j = 0; j < SEG; j++) {
        int32_t a[3], b[3], c[3], d[3];
        aro(a, j, H, -H); aro(b, j + 1, H, -H); aro(c, j + 1, H, H); aro(d, j, H, H);
        quad(g, a, b, c, d);
        tri(g, ct, d, c);
        tri(g, cb, b, a);
    }
}
static void gen_cono(struct gen *g)
{
    int32_t cb[3], cima[3]; pt(cb, 0, 0, -H); pt(cima, 0, 0, H);
    for (int j = 0; j < SEG; j++) {
        int32_t a[3], b[3];
        aro(a, j, H, -H); aro(b, j + 1, H, -H);
        tri(g, a, b, cima);
        tri(g, cb, b, a);
    }
}
static void gen_plano(struct gen *g)
{
    int32_t a[3], b[3], c[3], d[3];
    pt(a, -H, -H, 0); pt(b, H, -H, 0); pt(c, H, H, 0); pt(d, -H, H, 0);
    quad(g, a, b, c, d);
}
static void tor(int32_t o[3], int j, int i)
{
    const int32_t R = 24576, r = 8192;                   /* 0.375 y 0.125 del cubo unidad: por fuera llega a 0.5 */
    int u = j * 360 / SEG, v = i * 360 / ANILLOS;
    int32_t rr = R + (int32_t)(((int64_t)r * m3d_cos(v)) >> 16);
    pt(o, (int32_t)(((int64_t)rr * m3d_cos(u)) >> 16), (int32_t)(((int64_t)rr * m3d_sen(u)) >> 16), (int32_t)(((int64_t)H * m3d_sen(v)) >> 16));
}
static void gen_toro(struct gen *g)
{
    for (int j = 0; j < SEG; j++) for (int i = 0; i < ANILLOS; i++) {
        int32_t a[3], b[3], c[3], d[3];
        tor(a, j, i); tor(b, j + 1, i); tor(c, j + 1, i + 1); tor(d, j, i + 1);
        quad(g, a, b, c, d);
    }
}
static void gen_piramide(struct gen *g)
{
    int32_t a[3], b[3], c[3], d[3], cima[3];
    pt(a, -H, -H, -H); pt(b, H, -H, -H); pt(c, H, H, -H); pt(d, -H, H, -H); pt(cima, 0, 0, H);
    tri(g, a, b, cima); tri(g, b, c, cima); tri(g, c, d, cima); tri(g, d, a, cima);
    tri(g, a, d, c); tri(g, a, c, b);
}
static void prim_init(void)
{
    if (g_prim_ok) return;
    static const uint32_t CAP[M3D_MALLA] = { 12, SEG * ANILLOS * 2, SEG * 4, SEG * 2, 2, SEG * ANILLOS * 2, 6 };
    static void (*const GEN[M3D_MALLA])(struct gen *) = { gen_cubo, gen_esfera, gen_cilindro, gen_cono, gen_plano, gen_toro, gen_piramide };
    for (int t = 0; t < M3D_MALLA; t++) {
        struct gen g;
        if (gen_empieza(&g, CAP[t])) return;
        GEN[t](&g);
        g_prim[t].v = g.v; g_prim[t].ntri = g.n;
    }
    g_prim_ok = 1;
}
#undef H

/* ---------------------------------------------------------------- tipos y colores */
static const char *const TIPO[M3D_NTIPOS] = { "cubo", "esfera", "cilindro", "cono", "plano", "toro", "piramide", "malla" };
const char *m3d_tipo_nombre(int t) { return t >= 0 && t < M3D_NTIPOS ? TIPO[t] : "?"; }
int m3d_tipo_de(const char *w)
{
    char p[24]; pliega(w, sl(w), p, sizeof p);
    for (int t = 0; t < M3D_NTIPOS; t++) if (igual(p, TIPO[t])) return t;
    static const struct { const char *p; int t; } ALIAS[] = {
        { "caja", M3D_CUBO }, { "cubo", M3D_CUBO }, { "prisma", M3D_CUBO }, { "bloque", M3D_CUBO }, { "box", M3D_CUBO }, { "cube", M3D_CUBO },
        { "bola", M3D_ESFERA }, { "sphere", M3D_ESFERA }, { "cylinder", M3D_CILINDRO }, { "tubo", M3D_CILINDRO }, { "cone", M3D_CONO },
        { "suelo", M3D_PLANO }, { "plane", M3D_PLANO }, { "anillo", M3D_TORO }, { "donut", M3D_TORO }, { "torus", M3D_TORO },
        { "pyramid", M3D_PIRAMIDE }, { "mesh", M3D_MALLA }, { 0, 0 } };
    for (int i = 0; ALIAS[i].p; i++) if (igual(p, ALIAS[i].p)) return ALIAS[i].t;
    return -1;
}
static const struct { const char *n; uint32_t c; } COLOR[] = {
    { "rojo", 0xE53935 }, { "verde", 0x43A047 }, { "azul", 0x1E88E5 }, { "amarillo", 0xFDD835 }, { "naranja", 0xFB8C00 },
    { "morado", 0x8E24AA }, { "rosa", 0xEC407A }, { "blanco", 0xF2F2F2 }, { "negro", 0x262626 }, { "gris", 0x9E9E9E },
    { "marron", 0x795548 }, { "madera", 0xA0703C }, { "piedra", 0x9AA0A6 }, { "cristal", 0x9ADCF0 }, { "dorado", 0xD4AF37 },
    { "plateado", 0xC0C4CC }, { "celeste", 0x81D4FA }, { "beige", 0xD7C4A3 }, { "turquesa", 0x26A69A }, { "granate", 0x8B1E2B },
    { "crema", 0xF3E9D2 }, { "metal", 0x8C949C }, { "hierba", 0x6AA84F }, { "agua", 0x3D8BD9 }, { "ladrillo", 0xB5553C },
    { "hormigon", 0xA8A8A0 }, { "arena", 0xD8C38E }, { "oliva", 0x7A8B3A }, { "violeta", 0x7E57C2 }, { "cobre", 0xB87333 },
    { 0, 0 } };
static int hexv(int c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1; }
int m3d_color_de(const char *s, uint32_t *rgb)
{
    if (!s || !*s) return -1;
    if (s[0] == '#' || (s[0] == '0' && (s[1] == 'x' || s[1] == 'X'))) {
        const char *h = s + (s[0] == '#' ? 1 : 2); uint32_t v = 0; int k = 0;
        while (k < 6 && hexv(h[k]) >= 0) { v = v * 16u + (uint32_t)hexv(h[k]); k++; }
        if (k == 3) { uint32_t r = (v >> 8) & 15u, g = (v >> 4) & 15u, b = v & 15u; v = (r * 17u) << 16 | (g * 17u) << 8 | b * 17u; }
        else if (k != 6) return -1;
        *rgb = v; return 0;
    }
    char p[24]; pliega(s, sl(s), p, sizeof p);
    uint32_t n;
    for (int i = 0; COLOR[i].n; i++) if (igual(p, COLOR[i].n)) { *rgb = COLOR[i].c; return 0; }
    /* femeninos y plurales: roja, blanca, amarilla, negra, rojas... */
    char q[24]; cpy(q, p, sizeof q); n = sl(q);
    if (n > 2 && q[n - 1] == 's') q[--n] = 0;
    if (n > 2 && q[n - 1] == 'a') { q[n - 1] = 'o'; for (int i = 0; COLOR[i].n; i++) if (igual(q, COLOR[i].n)) { *rgb = COLOR[i].c; return 0; } q[n - 1] = 'a'; }
    if (igual(q, "grise")) { *rgb = 0x9E9E9E; return 0; }
    for (int i = 0; COLOR[i].n; i++) if (igual(q, COLOR[i].n)) { *rgb = COLOR[i].c; return 0; }
    return -1;
}
const char *m3d_color_nombre(uint32_t rgb) { for (int i = 0; COLOR[i].n; i++) if (COLOR[i].c == (rgb & 0xFFFFFFu)) return COLOR[i].n; return 0; }

/* ---------------------------------------------------------------- numeros: metros con punto -> mm */
int m3d_num_mm(const char *s, int32_t *mm, const char **fin)
{
    const char *p = s; int neg = 0;
    while (*p == ' ') p++;
    if (*p == '+' || *p == '-') { neg = *p == '-'; p++; }
    if (!((*p >= '0' && *p <= '9') || (*p == '.' && p[1] >= '0' && p[1] <= '9'))) return -1;
    int64_t ent = 0, fr = 0; int nd = 0;
    while (*p >= '0' && *p <= '9') { if (ent < 100000000) ent = ent * 10 + (*p - '0'); p++; }
    if (*p == '.') { p++; while (*p >= '0' && *p <= '9') { if (nd < 4) { fr = fr * 10 + (*p - '0'); nd++; } p++; } }
    while (nd < 4) { fr *= 10; nd++; }                    /* fr: diezmilesimas */
    int64_t um10 = ent * 10000 + fr;                       /* en 1/10000 de la unidad */
    int64_t div = 10;                                      /* metros: 1/10000 m = 0.1 mm */
    if (p[0] == 'c' && p[1] == 'm') { div = 1000; p += 2; }
    else if (p[0] == 'm' && p[1] == 'm') { div = 10000; p += 2; }
    else if (p[0] == 'm' && !(p[1] >= 'a' && p[1] <= 'z')) p += 1;
    int64_t v = (um10 + div / 2) / div;
    if (div == 10000) v = um10 / 10000 + ((um10 % 10000) >= 5000);   /* mm: redondeo */
    if (v > 2000000000) v = 2000000000;
    *mm = (int32_t)(neg ? -v : v);
    if (fin) *fin = p;
    return 0;
}
void m3d_mm_txt(int32_t mm, char *out, uint32_t cap)
{
    uint32_t p = 0; if (cap) out[0] = 0;
    int64_t v = mm; if (v < 0) { put(out, cap, &p, "-"); v = -v; }
    putn(out, cap, &p, v / 1000);
    int32_t f = (int32_t)(v % 1000);
    if (f) {
        char d[5]; d[0] = (char)('0' + f / 100); d[1] = (char)('0' + f / 10 % 10); d[2] = (char)('0' + f % 10); d[3] = 0;
        int k = 2; while (k > 0 && d[k] == '0') d[k--] = 0;
        put(out, cap, &p, "."); put(out, cap, &p, d);
    }
}

/* ---------------------------------------------------------------- la escena */
struct m3d_escena *m3d_nueva(void)
{
    struct m3d_escena *E = (struct m3d_escena *)kmalloc(sizeof *E);
    if (!E) return 0;
    __builtin_memset(E, 0, sizeof *E);
    prim_init();
    return E;
}
void m3d_malla_suelta(struct m3d_malla *m)
{
    if (!m) return;
    if (--m->usos > 0) return;
    if (m->v) kfree(m->v);
    kfree(m);
}
void m3d_vacia(struct m3d_escena *E)
{
    for (int i = 0; i < E->n; i++) if (E->o[i].malla) { m3d_malla_suelta(E->o[i].malla); E->o[i].malla = 0; }
    E->n = 0; E->titulo[0] = 0;
}
void m3d_libera(struct m3d_escena *E) { if (!E) return; m3d_vacia(E); kfree(E); }
int m3d_copia(struct m3d_escena *D, const struct m3d_escena *S)
{
    if (D == S) return 0;
    m3d_vacia(D);
    cpy(D->titulo, S->titulo, sizeof D->titulo);
    for (int i = 0; i < S->n; i++) { D->o[i] = S->o[i]; if (D->o[i].malla) D->o[i].malla->usos++; }
    D->n = S->n;
    return 0;
}
int m3d_busca(const struct m3d_escena *E, const char *nombre)
{
    for (int i = 0; i < E->n; i++) if (igual(E->o[i].nombre, nombre)) return i;
    return -1;
}
void m3d_nombre_libre(const struct m3d_escena *E, const char *base, char *out, uint32_t cap)
{
    char b[M3D_NOMBRE]; cpy(b, base && *base ? base : "objeto", sizeof b);
    /* sin el sufijo .NNN que pudiera traer */
    uint32_t n = sl(b);
    if (n > 4 && b[n - 4] == '.' && b[n - 3] >= '0' && b[n - 3] <= '9' && b[n - 2] >= '0' && b[n - 1] >= '0') b[n - 4] = 0;
    if (m3d_busca(E, b) < 0) { cpy(out, b, cap); return; }
    for (int k = 1; k < 1000; k++) {
        char t[M3D_NOMBRE + 8]; uint32_t p = 0; t[0] = 0;
        char bb[M3D_NOMBRE - 4]; cpy(bb, b, sizeof bb);
        put(t, sizeof t, &p, bb); put(t, sizeof t, &p, ".");
        put(t, sizeof t, &p, k < 10 ? "00" : k < 100 ? "0" : ""); putn(t, sizeof t, &p, k);
        if (m3d_busca(E, t) < 0) { cpy(out, t, cap); return; }
    }
    cpy(out, b, cap);
}
static void defecto(struct m3d_obj *o, int tipo)
{
    __builtin_memset(o, 0, sizeof *o);
    o->tipo = (uint8_t)tipo;
    o->tam[0] = o->tam[1] = o->tam[2] = 1000;
    if (tipo == M3D_PLANO) { o->tam[0] = o->tam[1] = 2000; o->tam[2] = 0; }
    if (tipo == M3D_TORO) o->tam[2] = 250;
    o->pos[2] = o->tam[2] / 2;
    o->color = tipo == M3D_PLANO ? 0x8A929C : 0xB8C0CC;
}
int m3d_anade(struct m3d_escena *E, int tipo, int32_t x, int32_t y)
{
    if (E->n >= M3D_MAX_OBJ || tipo < 0 || tipo >= M3D_MALLA) return -1;
    struct m3d_obj *o = &E->o[E->n];
    defecto(o, tipo);
    o->pos[0] = x; o->pos[1] = y;
    m3d_nombre_libre(E, TIPO[tipo], o->nombre, sizeof o->nombre);
    return E->n++;
}
int m3d_duplica(struct m3d_escena *E, int i)
{
    if (i < 0 || i >= E->n || E->n >= M3D_MAX_OBJ) return -1;
    struct m3d_obj *o = &E->o[E->n];
    *o = E->o[i];
    if (o->malla) o->malla->usos++;
    m3d_nombre_libre(E, E->o[i].nombre, o->nombre, sizeof o->nombre);
    int32_t paso = o->tam[0] + 200; if (paso < 300) paso = 300;
    o->pos[0] += paso;
    return E->n++;
}
void m3d_quita(struct m3d_escena *E, int i)
{
    if (i < 0 || i >= E->n) return;
    if (E->o[i].malla) m3d_malla_suelta(E->o[i].malla);
    for (int k = i; k + 1 < E->n; k++) E->o[k] = E->o[k + 1];
    E->n--;
}

/* ---------------------------------------------------------------- leer el texto */
#define FALTA_TAM 1                                        /* lo que no dijo la linea (para las mallas: se toma del archivo) */
#define FALTA_POS 2
static void mala(struct m3d_lectura *L, int linea, const char *por, const char *que)
{
    if (!L) return;
    if (L->malas < M3D_MALAS) {
        uint32_t p = 0; L->mala_linea[L->malas] = linea; L->mala_por[L->malas][0] = 0;
        put(L->mala_por[L->malas], 80, &p, por);
        if (que && *que) { put(L->mala_por[L->malas], 80, &p, ": "); char q[40]; cpy(q, que, sizeof q); put(L->mala_por[L->malas], 80, &p, q); }
    }
    L->malas++;
}
/* tres numeros "x,y,z" (o uno solo: los tres iguales). Devuelve cuantos leyo */
static int vec(const char *v, int32_t o[3])
{
    const char *p = v; int k = 0;
    if (*p == '(' || *p == '[') p++;
    while (k < 3) {
        int32_t x; const char *f;
        if (m3d_num_mm(p, &x, &f)) break;
        o[k++] = x; p = f;
        while (*p == ' ') p++;
        if (*p == ',' || *p == ';') { p++; continue; }
        break;
    }
    if (k == 1) { o[1] = o[2] = o[0]; }
    return k;
}
static int16_t grados(int32_t t)                           /* t: grados por mil (lo da m3d_num_mm); de -180 a 180 */
{
    int32_t g = t >= 0 ? (t + 500) / 1000 : -((-t + 500) / 1000);
    g %= 360; if (g > 180) g -= 360; if (g < -180) g += 360;
    return (int16_t)g;
}
static int si(const char *v) { char p[8]; pliega(v, sl(v), p, sizeof p); return igual(p, "si") || igual(p, "s") || igual(p, "1") || igual(p, "true") || igual(p, "yes"); }
static int32_t tam_ok(int32_t v) { if (v < 0) v = -v; if (v > M3D_TAM_MAX) v = M3D_TAM_MAX; return v; }
/* aplica "clave=valor" a o. 0 bien, -1 clave desconocida, -2 valor malo */
static int atributo(struct m3d_obj *o, const char *k, const char *v, uint8_t *dado)
{
    char c[16]; pliega(k, sl(k), c, sizeof c);
    if (igual(c, "pos") || igual(c, "posicion") || igual(c, "en") || igual(c, "centro") || igual(c, "position")) {
        int32_t t[3] = { o->pos[0], o->pos[1], o->pos[2] };
        int n = vec(v, t); if (n != 3 && n != 2) return -2;
        if (n == 2) t[2] = o->pos[2];
        o->pos[0] = t[0]; o->pos[1] = t[1]; o->pos[2] = t[2]; *dado |= FALTA_POS; return 0;
    }
    if (igual(c, "tam") || igual(c, "tamano") || igual(c, "medidas") || igual(c, "dim") || igual(c, "size") || igual(c, "escala")) {
        int32_t t[3]; int n = vec(v, t); if (n != 3 && n != 1) return -2;
        for (int i = 0; i < 3; i++) o->tam[i] = tam_ok(t[i]);
        *dado |= FALTA_TAM; return 0;
    }
    if (igual(c, "rot") || igual(c, "giro") || igual(c, "rotacion") || igual(c, "rotation")) {
        int32_t t[3]; int k = vec(v, t);
        if (k == 1) { o->rot[0] = 0; o->rot[1] = 0; o->rot[2] = grados(t[0]); return 0; }   /* "rot=45": en planta (en Z) */
        if (k != 3) return -2;
        for (int i = 0; i < 3; i++) o->rot[i] = grados(t[i]);
        return 0;
    }
    if (igual(c, "color") || igual(c, "colour")) { uint32_t rgb; if (m3d_color_de(v, &rgb)) return -2; o->color = rgb; return 0; }
    if (igual(c, "flota") || igual(c, "cuelga")) { o->flota = (uint8_t)si(v); return 0; }
    int32_t x;
    if (igual(c, "ancho") || igual(c, "largo")) { if (m3d_num_mm(v, &x, 0)) return -2; o->tam[0] = tam_ok(x); *dado |= FALTA_TAM; return 0; }
    if (igual(c, "fondo") || igual(c, "profundidad")) { if (m3d_num_mm(v, &x, 0)) return -2; o->tam[1] = tam_ok(x); *dado |= FALTA_TAM; return 0; }
    if (igual(c, "alto") || igual(c, "altura") || igual(c, "grosor")) { if (m3d_num_mm(v, &x, 0)) return -2; o->tam[2] = tam_ok(x); *dado |= FALTA_TAM; return 0; }
    if (igual(c, "radio") || igual(c, "diametro")) {
        if (m3d_num_mm(v, &x, 0)) return -2;
        int32_t d = tam_ok(igual(c, "radio") ? x * 2 : x);
        o->tam[0] = o->tam[1] = d; if (o->tam[2] == 0 || o->tipo == M3D_ESFERA) o->tam[2] = d;
        *dado |= FALTA_TAM; return 0;
    }
    if (igual(c, "x") || igual(c, "y") || igual(c, "z")) { if (m3d_num_mm(v, &x, 0)) return -2; o->pos[c[0] - 'x'] = x; *dado |= FALTA_POS; return 0; }
    if (igual(c, "archivo") || igual(c, "file")) { (void)0; return 0; }   /* lo trata quien llama */
    return -1;
}
/* parte una linea en palabras; un valor puede llevar comillas, parentesis y espacios tras las comas ("pos=0, 0, 1") */
#define MAXP 24
#define LPAL (M3D_RUTA + 16)
static int palabras(const char *l, uint32_t n, char (*w)[LPAL])
{
    int k = 0; uint32_t i = 0;
    while (i < n && k < MAXP) {
        while (i < n && (l[i] == ' ' || l[i] == '\t')) i++;
        if (i >= n) break;
        uint32_t j = 0; char q = 0;
        while (i < n && j + 1 < LPAL) {
            char c = l[i];
            if (q) { if (c == q) { q = 0; i++; continue; } w[k][j++] = c; i++; continue; }
            if (c == '"' || c == '\'') { q = c; i++; continue; }
            if (c == ' ' || c == '\t') {
                /* "pos=0, 0, 1": tras una coma se sigue */
                if (j && (w[k][j - 1] == ',' || w[k][j - 1] == '(' || w[k][j - 1] == '=')) { i++; continue; }
                uint32_t z = i; while (z < n && (l[z] == ' ' || l[z] == '\t')) z++;
                if (z < n && (l[z] == ',' || l[z] == ')')) { i = z; continue; }
                break;
            }
            if (c == ')' || c == ']') { i++; continue; }
            w[k][j++] = c; i++;
        }
        w[k][j] = 0;
        if (j) k++;
    }
    return k;
}
static void nombre_limpio(const char *s, char *o, uint32_t cap)
{
    uint32_t k = 0;
    for (; *s && k + 1 < cap; s++) { char c = *s; if (c == ' ' || c == '=' || c == '"' || c == '\'' || c == '#') c = '_'; o[k++] = c; }
    while (k && ((uint8_t)o[k - 1] & 0xC0) == 0x80) {          /* sin cortar una letra UTF-8 a medias */
        uint32_t q = k; while (q && ((uint8_t)o[q - 1] & 0xC0) == 0x80) q--;
        if (q && (uint8_t)o[q - 1] >= 0xC0) { uint8_t c0 = (uint8_t)o[q - 1]; uint32_t len = c0 >= 0xF0 ? 4 : c0 >= 0xE0 ? 3 : 2; if (k - (q - 1) < len) k = q - 1; }
        break;
    }
    o[k] = 0;
}
static int es_clave(const char *w) { for (const char *p = w; *p; p++) if (*p == '=' || *p == ':') return 1; return 0; }
static void linea(struct m3d_escena *E, const char *l, uint32_t n, int nl, struct m3d_lectura *L, char (*w)[LPAL])
{
    int nw = palabras(l, n, w);
    if (!nw) return;
    if (L) L->lineas++;
    char p0[24]; pliega(w[0], sl(w[0]), p0, sizeof p0);
    if (igual(p0, "titulo") || igual(p0, "title") || igual(p0, "escena")) {
        const char *t = l; while (*t == ' ') t++; while (*t && *t != ' ') t++; while (*t == ' ') t++;
        uint32_t k = 0; char b[M3D_TITULO]; while (t + k < l + n && t[k] && k + 1 < sizeof b) { b[k] = t[k]; k++; }
        while (k && (b[k - 1] == ' ' || b[k - 1] == '\r')) k--;
        b[k] = 0;
        if (k && b[0] == '"' && b[k - 1] == '"' && k >= 2) { b[k - 1] = 0; cpy(E->titulo, b + 1, sizeof E->titulo); }
        else cpy(E->titulo, b, sizeof E->titulo);
        return;
    }
    if (igual(p0, "borra") || igual(p0, "borrar") || igual(p0, "quita") || igual(p0, "elimina")) {
        if (nw < 2) { mala(L, nl, "falta el nombre", w[0]); return; }
        int i = m3d_busca(E, w[1]);
        if (i < 0) { mala(L, nl, "no hay ningun objeto que se llame", w[1]); return; }
        m3d_quita(E, i); if (L) L->borrados++;
        return;
    }
    int tipo = es_clave(w[0]) ? -1 : m3d_tipo_de(w[0]);
    int i, nuevo = 0, k0;
    struct m3d_obj o;
    if (tipo >= 0) {
        char nom[M3D_NOMBRE];
        if (nw >= 2 && !es_clave(w[1])) { nombre_limpio(w[1], nom, sizeof nom); k0 = 2; }
        else { nom[0] = 0; k0 = 1; }
        i = nom[0] ? m3d_busca(E, nom) : -1;
        defecto(&o, tipo);
        if (nom[0] && i < 0) cpy(o.nombre, nom, sizeof o.nombre);
        else if (!nom[0]) m3d_nombre_libre(E, TIPO[tipo], o.nombre, sizeof o.nombre);
        else cpy(o.nombre, nom, sizeof o.nombre);     /* el mismo nombre: se sustituye */
        nuevo = 1;
    } else {
        i = m3d_busca(E, w[0]);
        if (i < 0) {
            int hay_igual = 0; for (uint32_t z = 0; z < n; z++) if (l[z] == '=') hay_igual = 1;
            if (!hay_igual) { if (L) L->lineas--; return; }  /* una frase ("Claro, aqui la tienes:"): no es una pieza ni un error */
            mala(L, nl, es_clave(w[0]) ? "falta el tipo (cubo, esfera...)" : "no entiendo", w[0]); return;
        }
        o = E->o[i]; k0 = 1;
    }
    uint8_t dado = 0; char archivo[M3D_RUTA]; archivo[0] = 0;
    for (int k = k0; k < nw; k++) {
        char *eq = w[k]; while (*eq && *eq != '=' && *eq != ':') eq++;
        if (!*eq) { mala(L, nl, "sobra", w[k]); continue; }
        *eq = 0; const char *v = eq + 1;
        char kp[16]; pliega(w[k], sl(w[k]), kp, sizeof kp);
        if (igual(kp, "archivo") || igual(kp, "file")) { cpy(archivo, v, sizeof archivo); continue; }
        int r = atributo(&o, w[k], v, &dado);
        if (r == -1) mala(L, nl, "no conozco", w[k]);
        else if (r == -2) mala(L, nl, "valor que no entiendo en", w[k]);
    }
    if (nuevo) {
        if (!(dado & FALTA_POS) && o.tipo != M3D_MALLA) o.pos[2] = o.tam[2] / 2;      /* sin posicion: apoyado en el suelo */
        if (o.tipo == M3D_PLANO && !(dado & FALTA_TAM)) { /* el de serie */ }
        if (o.tipo == M3D_MALLA) {
            if (!archivo[0] && (i < 0 || !E->o[i].malla)) { mala(L, nl, "una malla necesita archivo=", o.nombre); return; }
            o.malla = 0;
        }
        if (i >= 0) {                                    /* sustituye al que tenia ese nombre */
            if (E->o[i].malla) m3d_malla_suelta(E->o[i].malla);
            E->o[i] = o; E->o[i].falta = (uint8_t)(~dado & 3u);
        } else {
            if (E->n >= M3D_MAX_OBJ) { mala(L, nl, "no caben mas objetos", o.nombre); return; }
            i = E->n++; E->o[i] = o; E->o[i].falta = (uint8_t)(~dado & 3u);
        }
        if (o.tipo == M3D_MALLA) { struct m3d_malla *m = (struct m3d_malla *)kmalloc(sizeof *m);
            if (m) { __builtin_memset(m, 0, sizeof *m); m->usos = 1; cpy(m->archivo, archivo, sizeof m->archivo); }
            E->o[i].malla = m; }                         /* sin triangulos aun: los carga m3d_carga_mallas */
        if (L) L->objetos++;
    } else {
        E->o[i] = o;
        if (L) L->cambios++;
    }
}
int m3d_lee(struct m3d_escena *E, const char *txt, uint32_t n, struct m3d_lectura *L)
{
    prim_init();
    if (L) __builtin_memset(L, 0, sizeof *L);
    char (*w)[LPAL] = (char (*)[LPAL])kmalloc(MAXP * LPAL);   /* sin estaticos: la IA lee en su hilo y la ventana en el suyo */
    if (!w) { if (L) mala(L, 0, "sin memoria", ""); return -1; }
    uint32_t i = 0; int nl = 0;
    while (i < n && txt[i]) {
        uint32_t a = i; while (i < n && txt[i] && txt[i] != '\n') i++;
        uint32_t b = i; if (i < n && txt[i] == '\n') i++;
        nl++;
        while (a < b && (txt[a] == ' ' || txt[a] == '\t' || txt[a] == '-' || txt[a] == '*')) a++;   /* listas de markdown */
        while (b > a && (txt[b - 1] == '\r' || txt[b - 1] == ' ')) b--;
        if (a >= b || txt[a] == '#' || (txt[a] == '/' && a + 1 < b && txt[a + 1] == '/')) continue;
        if (b - a >= 3 && txt[a] == '`' && txt[a + 1] == '`' && txt[a + 2] == '`') continue;          /* vallas de codigo */
        { char c4[6]; pliega(txt + a, b - a < 5 ? b - a : 5, c4, sizeof c4); if (c4[0] == 'n' && c4[1] == 'o' && c4[2] == 't' && c4[3] == 'a' && c4[4] == ':') continue; }
        linea(E, txt + a, b - a, nl, L, w);
    }
    kfree(w);
    return (L && L->malas && !L->objetos && !L->cambios && !L->borrados) ? -1 : 0;
}
int m3d_escribe_obj(const struct m3d_obj *o, char *out, uint32_t cap)
{
    uint32_t p = 0; if (cap) out[0] = 0;
    char t[24];
    put(out, cap, &p, TIPO[o->tipo < M3D_NTIPOS ? o->tipo : 0]); put(out, cap, &p, " "); put(out, cap, &p, o->nombre);
    if (o->tipo == M3D_MALLA && o->malla && o->malla->archivo[0]) {
        int esp = 0; for (const char *z = o->malla->archivo; *z; z++) if (*z == ' ') esp = 1;
        put(out, cap, &p, esp ? " archivo=\"" : " archivo="); put(out, cap, &p, o->malla->archivo); if (esp) put(out, cap, &p, "\"");
    }
    put(out, cap, &p, " pos=");
    for (int k = 0; k < 3; k++) { m3d_mm_txt(o->pos[k], t, sizeof t); if (k) put(out, cap, &p, ","); put(out, cap, &p, t); }
    put(out, cap, &p, " tam=");
    for (int k = 0; k < 3; k++) { m3d_mm_txt(o->tam[k], t, sizeof t); if (k) put(out, cap, &p, ","); put(out, cap, &p, t); }
    if (o->rot[0] || o->rot[1] || o->rot[2]) {
        put(out, cap, &p, " rot=");
        for (int k = 0; k < 3; k++) { if (k) put(out, cap, &p, ","); putn(out, cap, &p, o->rot[k]); }
    }
    const char *cn = m3d_color_nombre(o->color);
    put(out, cap, &p, " color=");
    if (cn) put(out, cap, &p, cn);
    else { static const char HX[] = "0123456789ABCDEF"; char h[8]; h[0] = '#'; for (int k = 0; k < 6; k++) h[1 + k] = HX[(o->color >> (20 - 4 * k)) & 15u]; h[7] = 0; put(out, cap, &p, h); }
    if (o->flota) put(out, cap, &p, " flota=si");
    return p + 1 < cap ? (int)p : -1;
}
int m3d_escribe(const struct m3d_escena *E, char *out, uint32_t cap)
{
    uint32_t p = 0; if (cap) out[0] = 0;
    put(out, cap, &p, "# SOMA-3D 1\n");
    if (E->titulo[0]) { put(out, cap, &p, "titulo "); put(out, cap, &p, E->titulo); put(out, cap, &p, "\n"); }
    char l[M3D_RUTA + 200];
    for (int i = 0; i < E->n; i++) {
        if (m3d_escribe_obj(&E->o[i], l, sizeof l) < 0) return -1;
        put(out, cap, &p, l); put(out, cap, &p, "\n");
    }
    return p + 1 < cap ? (int)p : -1;
}

/* ---------------------------------------------------------------- mallas: OBJ y STL */
/* un numero con decimales y exponente ("-1.5e-3") en micras, multiplicado por `escala` (1000000 si viene en metros, 1000 en mm) */
static int num_um(const char **pp, int64_t escala, int64_t *um)
{
    const char *p = *pp; int neg = 0;
    while (*p == ' ' || *p == '\t') p++;
    if (*p == '+' || *p == '-') { neg = *p == '-'; p++; }
    if (!((*p >= '0' && *p <= '9') || (*p == '.' && p[1] >= '0' && p[1] <= '9'))) return -1;
    int64_t m = 0; int e = 0, nd = 0;
    while (*p >= '0' && *p <= '9') { if (nd < 17) { m = m * 10 + (*p - '0'); if (m) nd++; } else e++; p++; }
    if (*p == '.') { p++; while (*p >= '0' && *p <= '9') { if (nd < 17) { m = m * 10 + (*p - '0'); e--; if (m) nd++; } p++; } }
    if (*p == 'e' || *p == 'E') {
        const char *q = p + 1; int en = 0, x = 0;
        if (*q == '+' || *q == '-') { en = *q == '-'; q++; }
        if (*q >= '0' && *q <= '9') { while (*q >= '0' && *q <= '9') { if (x < 400) x = x * 10 + (*q - '0'); q++; } e += en ? -x : x; p = q; }
    }
    /* m * 10^e * escala; escala = 10^k */
    int k = 0; for (int64_t s = escala; s > 1; s /= 10) k++;
    e += k;
    int64_t v = m;
    while (e > 0) { if (v > 922337203685477LL) { v = 9000000000000000000LL; break; } v *= 10; e--; }
    while (e < 0) { if (e == -1) { v = (v + 5) / 10; e++; break; } v /= 10; e++; }
    while (e < 0) { v /= 10; e++; }
    if (v > 2000000000000LL) v = 2000000000000LL;      /* 2000 km */
    *um = neg ? -v : v; *pp = p;
    return 0;
}
/* el float32 de un STL binario (bits) en micras, sin coma flotante (el STL va en mm) */
static int64_t f32_um(uint32_t b)
{
    int neg = (int)(b >> 31), ex = (int)((b >> 23) & 0xFF);
    uint64_t m = b & 0x7FFFFFu;
    if (ex == 0) return 0;                                 /* cero o subnormal */
    if (ex == 255) return 0;                               /* infinito o NaN */
    m |= 0x800000u;
    m *= 1000u;                                            /* mm -> micras */
    int sh = ex - 150;                                     /* valor = m * 2^(ex-127-23) */
    int64_t v;
    if (sh >= 0) { if (sh > 20) sh = 20; v = (int64_t)(m << sh); }
    else { sh = -sh; v = sh >= 63 ? 0 : (int64_t)((m + ((uint64_t)1 << (sh - 1))) >> sh); }
    if (v > 2000000000000LL) v = 2000000000000LL;
    return neg ? -v : v;
}
struct vlist { int64_t *v; uint32_t n, cap; };
static int vl_pon(struct vlist *l, int64_t x, int64_t y, int64_t z)
{
    if (l->n >= l->cap) {
        uint32_t nc = l->cap ? l->cap * 2u : 1024u;
        if (nc > 600000u) return -1;
        int64_t *t = (int64_t *)kmalloc((size_t)nc * 3u * sizeof(int64_t));
        if (!t) return -1;
        if (l->v) { __builtin_memcpy(t, l->v, (size_t)l->n * 3u * sizeof(int64_t)); kfree(l->v); }
        l->v = t; l->cap = nc;
    }
    l->v[l->n * 3u] = x; l->v[l->n * 3u + 1] = y; l->v[l->n * 3u + 2] = z; l->n++;
    return 0;
}
struct m3d_malla *m3d_malla_de(const char *d, uint32_t n, int32_t centro[3], int32_t medidas[3], char *por, uint32_t pcap)
{
    struct vlist V = { 0, 0, 0 }, T = { 0, 0, 0 };        /* T: los triangulos, ya como coordenadas (tres vertices) */
    if (pcap) por[0] = 0;
    int stl_bin = 0, stl = 0;
    if (n >= 84) { uint32_t c = (uint32_t)(uint8_t)d[80] | (uint32_t)(uint8_t)d[81] << 8 | (uint32_t)(uint8_t)d[82] << 16 | (uint32_t)(uint8_t)d[83] << 24;
                   if ((uint64_t)84 + (uint64_t)c * 50u == n && c) stl_bin = 1; }
    if (!stl_bin && n >= 5 && d[0] == 's' && d[1] == 'o' && d[2] == 'l' && d[3] == 'i' && d[4] == 'd') stl = 1;
    int malo = 0;
    if (stl_bin) {
        uint32_t c = (uint32_t)(n - 84) / 50u;
        for (uint32_t t = 0; t < c && !malo; t++) {
            const uint8_t *q = (const uint8_t *)d + 84 + t * 50u + 12;
            for (int k = 0; k < 3; k++) {
                int64_t xyz[3];
                for (int e = 0; e < 3; e++) { const uint8_t *f = q + k * 12 + e * 4; xyz[e] = f32_um((uint32_t)f[0] | (uint32_t)f[1] << 8 | (uint32_t)f[2] << 16 | (uint32_t)f[3] << 24); }
                if (vl_pon(&T, xyz[0], xyz[1], xyz[2])) malo = 1;
            }
        }
    } else {
        uint32_t i = 0;
        int32_t cara[64];
        while (i < n && !malo) {
            uint32_t a = i; while (i < n && d[i] != '\n') i++;
            uint32_t b = i; if (i < n) i++;
            char l[512]; uint32_t k = 0; while (a < b && k + 1 < sizeof l) l[k++] = d[a++]; l[k] = 0;
            const char *p = l; while (*p == ' ' || *p == '\t') p++;
            if (stl) {
                if (p[0] == 'v' && p[1] == 'e' && p[2] == 'r' && p[3] == 't' && p[4] == 'e' && p[5] == 'x') {
                    p += 6; int64_t x, y, z;
                    if (num_um(&p, 1000, &x) || num_um(&p, 1000, &y) || num_um(&p, 1000, &z)) continue;
                    if (vl_pon(&T, x, y, z)) malo = 1;
                }
                continue;
            }
            if (p[0] == 'v' && (p[1] == ' ' || p[1] == '\t')) {
                p += 2; int64_t x, y, z;
                if (num_um(&p, 1000000, &x) || num_um(&p, 1000000, &y) || num_um(&p, 1000000, &z)) continue;
                if (vl_pon(&V, x, -z, y)) malo = 1;            /* OBJ va con Y hacia arriba: SOMA (y Blender) con Z */
            } else if (p[0] == 'f' && (p[1] == ' ' || p[1] == '\t')) {
                p += 2; int nc = 0;
                while (*p && nc < 64) {
                    while (*p == ' ' || *p == '\t') p++;
                    if (!*p || *p == '\r') break;
                    int neg = 0; if (*p == '-') { neg = 1; p++; }
                    int64_t v = 0; int dig = 0; while (*p >= '0' && *p <= '9') { if (v < 100000000) v = v * 10 + (*p - '0'); p++; dig = 1; }
                    while (*p && *p != ' ' && *p != '\t') p++;
                    if (!dig) break;
                    int64_t idx = neg ? (int64_t)V.n - v : v - 1;
                    if (idx < 0 || idx >= (int64_t)V.n) { nc = -1; break; }
                    cara[nc++] = (int32_t)idx;
                }
                for (int t = 1; t + 1 < nc && !malo; t++) {     /* en abanico */
                    const int32_t q3[3] = { cara[0], cara[t], cara[t + 1] };
                    for (int e = 0; e < 3; e++) if (vl_pon(&T, V.v[q3[e] * 3], V.v[q3[e] * 3 + 1], V.v[q3[e] * 3 + 2])) malo = 1;
                }
            }
        }
    }
    if (V.v) kfree(V.v);
    uint32_t ntri = T.n / 3u;
    if (malo || !ntri || ntri > M3D_MAX_TRI_MALLA) {
        if (pcap) cpy(por, malo ? "es demasiado grande" : !ntri ? "no tiene triangulos (OBJ o STL)" : "tiene demasiados triangulos (mas de 65536)", pcap);
        if (T.v) kfree(T.v);
        return 0;
    }
    int64_t mn[3], mx[3];
    for (int e = 0; e < 3; e++) { mn[e] = mx[e] = T.v[e]; }
    for (uint32_t k = 0; k < T.n; k++) for (int e = 0; e < 3; e++) { int64_t v = T.v[k * 3u + e]; if (v < mn[e]) mn[e] = v; if (v > mx[e]) mx[e] = v; }
    struct m3d_malla *m = (struct m3d_malla *)kmalloc(sizeof *m);
    int32_t *v = (int32_t *)kmalloc((size_t)ntri * 9u * sizeof(int32_t));
    if (!m || !v) { if (m) kfree(m); if (v) kfree(v); if (T.v) kfree(T.v); if (pcap) cpy(por, "sin memoria", pcap); return 0; }
    __builtin_memset(m, 0, sizeof *m);
    for (int e = 0; e < 3; e++) {
        int64_t c = (mn[e] + mx[e]) / 2, s = mx[e] - mn[e];
        centro[e] = (int32_t)(c / 1000); medidas[e] = (int32_t)((s + 500) / 1000); if (medidas[e] < 1) medidas[e] = 1;
        for (uint32_t k = 0; k < T.n; k++) v[k * 3u + e] = s ? (int32_t)((T.v[k * 3u + e] - c) * 65536 / s) : 0;
    }
    kfree(T.v);
    m->v = v; m->ntri = ntri; m->usos = 0;
    return m;
}
int m3d_carga_mallas(struct m3d_escena *E, m3d_lee_fn lee)
{
    int malas = 0;
    for (int i = 0; i < E->n; i++) {
        struct m3d_obj *o = &E->o[i];
        if (o->tipo != M3D_MALLA || !o->malla || o->malla->v) continue;
        uint32_t n = 0; char *d = lee ? lee(o->malla->archivo, &n) : 0;
        int32_t c[3], s[3]; char por[80];
        struct m3d_malla *m = d ? m3d_malla_de(d, n, c, s, por, sizeof por) : 0;
        if (d) kfree(d);
        if (!m) { malas++; continue; }
        cpy(m->archivo, o->malla->archivo, sizeof m->archivo);
        m->usos = o->malla->usos;
        /* los demas objetos que compartian la vacia pasan a esta */
        struct m3d_malla *vieja = o->malla;
        for (int j = i; j < E->n; j++) if (E->o[j].malla == vieja) E->o[j].malla = m;
        kfree(vieja);
        if (o->falta & FALTA_TAM) { o->tam[0] = s[0]; o->tam[1] = s[1]; o->tam[2] = s[2]; }
        if (o->falta & FALTA_POS) { o->pos[0] = 0; o->pos[1] = 0; o->pos[2] = o->tam[2] / 2; }
        o->falta = 0;
    }
    return malas;
}

/* ---------------------------------------------------------------- al mundo */
static void matriz(const int16_t r[3], int32_t M[9])
{
    int32_t cx = m3d_cos(r[0]), sx = m3d_sen(r[0]), cy = m3d_cos(r[1]), sy = m3d_sen(r[1]), cz = m3d_cos(r[2]), sz = m3d_sen(r[2]);
    /* R = Rz * Ry * Rx (Euler XYZ de Blender) */
#define MUL(a, b) ((int32_t)(((int64_t)(a) * (b)) >> 16))
    M[0] = MUL(cz, cy); M[1] = MUL(MUL(cz, sy), sx) - MUL(sz, cx); M[2] = MUL(MUL(cz, sy), cx) + MUL(sz, sx);
    M[3] = MUL(sz, cy); M[4] = MUL(MUL(sz, sy), sx) + MUL(cz, cx); M[5] = MUL(MUL(sz, sy), cx) - MUL(cz, sx);
    M[6] = -sy;         M[7] = MUL(cy, sx);                       M[8] = MUL(cy, cx);
#undef MUL
}
static void unidad(const struct m3d_obj *o, const int32_t **v, uint32_t *n)
{
    *v = 0; *n = 0;
    if (o->tipo == M3D_MALLA) { if (o->malla && o->malla->v) { *v = o->malla->v; *n = o->malla->ntri; } return; }
    prim_init();
    if (o->tipo < M3D_MALLA && g_prim_ok) { *v = g_prim[o->tipo].v; *n = g_prim[o->tipo].ntri; }
}
uint32_t m3d_triangulos(const struct m3d_obj *o) { const int32_t *v; uint32_t n; unidad(o, &v, &n); return n; }
uint32_t m3d_mundo(const struct m3d_obj *o, m3d_tri_fn f, void *a)
{
    const int32_t *u; uint32_t n; unidad(o, &u, &n);
    if (!u) return 0;
    int32_t M[9]; matriz(o->rot, M);
    int giro = o->rot[0] || o->rot[1] || o->rot[2];
    int32_t t[9];
    for (uint32_t k = 0; k < n; k++) {
        const int32_t *q = u + k * 9u;
        for (int e = 0; e < 3; e++) {
            int64_t l0 = ((int64_t)q[e * 3] * o->tam[0]) >> 16, l1 = ((int64_t)q[e * 3 + 1] * o->tam[1]) >> 16, l2 = ((int64_t)q[e * 3 + 2] * o->tam[2]) >> 16;
            if (giro) {
                t[e * 3]     = (int32_t)((M[0] * l0 + M[1] * l1 + M[2] * l2) >> 16) + o->pos[0];
                t[e * 3 + 1] = (int32_t)((M[3] * l0 + M[4] * l1 + M[5] * l2) >> 16) + o->pos[1];
                t[e * 3 + 2] = (int32_t)((M[6] * l0 + M[7] * l1 + M[8] * l2) >> 16) + o->pos[2];
            } else { t[e * 3] = (int32_t)l0 + o->pos[0]; t[e * 3 + 1] = (int32_t)l1 + o->pos[1]; t[e * 3 + 2] = (int32_t)l2 + o->pos[2]; }
        }
        f(a, t);
    }
    return n;
}
struct caja_st { int32_t mn[3], mx[3]; int hay; };
static void caja_tri(void *a, const int32_t t[9])
{
    struct caja_st *c = (struct caja_st *)a;
    for (int k = 0; k < 3; k++) {
        for (int e = 0; e < 3; e++) {
            int32_t v = t[k * 3 + e];
            if (!c->hay || v < c->mn[e]) c->mn[e] = v;
            if (!c->hay || v > c->mx[e]) c->mx[e] = v;
        }
        c->hay = 1;
    }
}
void m3d_caja(const struct m3d_obj *o, int32_t mn[3], int32_t mx[3])
{
    struct caja_st c; __builtin_memset(&c, 0, sizeof c);
    m3d_mundo(o, caja_tri, &c);
    if (!c.hay) for (int e = 0; e < 3; e++) { c.mn[e] = o->pos[e] - o->tam[e] / 2; c.mx[e] = o->pos[e] + o->tam[e] / 2; }
    for (int e = 0; e < 3; e++) { mn[e] = c.mn[e]; mx[e] = c.mx[e]; }
}
int m3d_caja_escena(const struct m3d_escena *E, int32_t mn[3], int32_t mx[3])
{
    if (!E->n) return 0;
    for (int i = 0; i < E->n; i++) {
        int32_t a[3], b[3]; m3d_caja(&E->o[i], a, b);
        for (int e = 0; e < 3; e++) { if (!i || a[e] < mn[e]) mn[e] = a[e]; if (!i || b[e] > mx[e]) mx[e] = b[e]; }
    }
    return 1;
}

/* ---------------------------------------------------------------- exportar */
struct exp_st { char *out; uint32_t cap, p; uint32_t nv; int stl; };
static void metros4(char *d, uint32_t cap, uint32_t *p, int32_t mm)   /* 1234 -> "1.234" (siempre con 3 decimales) */
{
    int64_t v = mm; if (v < 0) { put(d, cap, p, "-"); v = -v; }
    putn(d, cap, p, v / 1000); put(d, cap, p, ".");
    char f[4]; int32_t r = (int32_t)(v % 1000); f[0] = (char)('0' + r / 100); f[1] = (char)('0' + r / 10 % 10); f[2] = (char)('0' + r % 10); f[3] = 0;
    put(d, cap, p, f);
}
static void decimal4(char *d, uint32_t cap, uint32_t *p, int32_t q16)  /* Q16 -> "-0.7071" */
{
    int64_t v = q16; if (v < 0) { put(d, cap, p, "-"); v = -v; }
    int64_t e = v >> 16, f = ((v & 0xFFFF) * 10000 + 32768) >> 16;
    if (f >= 10000) { e++; f -= 10000; }
    putn(d, cap, p, e); put(d, cap, p, ".");
    char t[5]; t[0] = (char)('0' + f / 1000); t[1] = (char)('0' + f / 100 % 10); t[2] = (char)('0' + f / 10 % 10); t[3] = (char)('0' + f % 10); t[4] = 0;
    put(d, cap, p, t);
}
static void exp_tri(void *a, const int32_t t[9])
{
    struct exp_st *s = (struct exp_st *)a;
    if (s->stl) {
        int64_t ux = t[3] - t[0], uy = t[4] - t[1], uz = t[5] - t[2], vx = t[6] - t[0], vy = t[7] - t[1], vz = t[8] - t[2];
        int64_t nx = uy * vz - uz * vy, ny = uz * vx - ux * vz, nz = ux * vy - uy * vx;
        while (nx > 2000000000 || nx < -2000000000 || ny > 2000000000 || ny < -2000000000 || nz > 2000000000 || nz < -2000000000) { nx >>= 4; ny >>= 4; nz >>= 4; }
        uint32_t L = m3d_isqrt64((uint64_t)(nx * nx) + (uint64_t)(ny * ny) + (uint64_t)(nz * nz));
        int32_t q[3] = { 0, 0, 0 }; if (L) { q[0] = (int32_t)(nx * 65536 / L); q[1] = (int32_t)(ny * 65536 / L); q[2] = (int32_t)(nz * 65536 / L); }
        put(s->out, s->cap, &s->p, "  facet normal ");
        for (int e = 0; e < 3; e++) { if (e) put(s->out, s->cap, &s->p, " "); decimal4(s->out, s->cap, &s->p, q[e]); }
        put(s->out, s->cap, &s->p, "\n    outer loop\n");
        for (int k = 0; k < 3; k++) {
            put(s->out, s->cap, &s->p, "      vertex ");
            for (int e = 0; e < 3; e++) { if (e) put(s->out, s->cap, &s->p, " "); putn(s->out, s->cap, &s->p, t[k * 3 + e]); }
            put(s->out, s->cap, &s->p, "\n");
        }
        put(s->out, s->cap, &s->p, "    endloop\n  endfacet\n");
        return;
    }
    for (int k = 0; k < 3; k++) {                         /* OBJ con Y hacia arriba: (x, z, -y) */
        put(s->out, s->cap, &s->p, "v ");
        metros4(s->out, s->cap, &s->p, t[k * 3]); put(s->out, s->cap, &s->p, " ");
        metros4(s->out, s->cap, &s->p, t[k * 3 + 2]); put(s->out, s->cap, &s->p, " ");
        metros4(s->out, s->cap, &s->p, -t[k * 3 + 1]); put(s->out, s->cap, &s->p, "\n");
    }
    put(s->out, s->cap, &s->p, "f "); putn(s->out, s->cap, &s->p, s->nv + 1); put(s->out, s->cap, &s->p, " ");
    putn(s->out, s->cap, &s->p, s->nv + 2); put(s->out, s->cap, &s->p, " "); putn(s->out, s->cap, &s->p, s->nv + 3); put(s->out, s->cap, &s->p, "\n");
    s->nv += 3;
}
static void hex6(char *h, uint32_t c) { static const char HX[] = "0123456789ABCDEF"; for (int k = 0; k < 6; k++) h[k] = HX[(c >> (20 - 4 * k)) & 15u]; h[6] = 0; }
uint32_t m3d_cap_obj(const struct m3d_escena *E)
{
    uint64_t t = 512;
    for (int i = 0; i < E->n; i++) t += (uint64_t)m3d_triangulos(&E->o[i]) * 260u + 160u;   /* el STL es el mas largo */
    return t > 0x7FFFFFF0u ? 0x7FFFFFF0u : (uint32_t)t;
}
int m3d_a_obj(const struct m3d_escena *E, const char *mtl, char *out, uint32_t cap)
{
    struct exp_st s = { out, cap, 0, 0, 0 }; if (cap) out[0] = 0;
    put(out, cap, &s.p, "# SOMA OS - Modelado 3D");
    if (E->titulo[0]) { put(out, cap, &s.p, ": "); put(out, cap, &s.p, E->titulo); }
    put(out, cap, &s.p, "\n# metros, Y hacia arriba (Blender lo importa con Z hacia arriba)\n");
    if (mtl && *mtl) { put(out, cap, &s.p, "mtllib "); put(out, cap, &s.p, mtl); put(out, cap, &s.p, "\n"); }
    for (int i = 0; i < E->n; i++) {
        char h[8]; hex6(h, E->o[i].color);
        put(out, cap, &s.p, "o "); put(out, cap, &s.p, E->o[i].nombre); put(out, cap, &s.p, "\nusemtl c_"); put(out, cap, &s.p, h); put(out, cap, &s.p, "\n");
        m3d_mundo(&E->o[i], exp_tri, &s);
    }
    return s.p + 1 < cap ? (int)s.p : -1;
}
int m3d_a_mtl(const struct m3d_escena *E, char *out, uint32_t cap)
{
    uint32_t p = 0; if (cap) out[0] = 0;
    put(out, cap, &p, "# SOMA OS - Modelado 3D\n");
    for (int i = 0; i < E->n; i++) {
        int visto = 0; for (int j = 0; j < i; j++) if (E->o[j].color == E->o[i].color) visto = 1;
        if (visto) continue;
        char h[8]; hex6(h, E->o[i].color);
        put(out, cap, &p, "newmtl c_"); put(out, cap, &p, h); put(out, cap, &p, "\nKd");
        for (int k = 0; k < 3; k++) { uint32_t b = (E->o[i].color >> (16 - 8 * k)) & 255u; put(out, cap, &p, " "); decimal4(out, cap, &p, (int32_t)(b * 65536u / 255u)); }
        put(out, cap, &p, "\nKa 0.0000 0.0000 0.0000\nKs 0.1000 0.1000 0.1000\nNs 20\nd 1.0000\nillum 2\n\n");
    }
    return p + 1 < cap ? (int)p : -1;
}
int m3d_a_stl(const struct m3d_escena *E, char *out, uint32_t cap)
{
    struct exp_st s = { out, cap, 0, 0, 1 }; if (cap) out[0] = 0;
    put(out, cap, &s.p, "solid SOMA\n");
    for (int i = 0; i < E->n; i++) m3d_mundo(&E->o[i], exp_tri, &s);
    put(out, cap, &s.p, "endsolid SOMA\n");
    return s.p + 1 < cap ? (int)s.p : -1;
}

/* ---------------------------------------------------------------- lo que no cuadra */
int m3d_problemas(const struct m3d_escena *E, char *out, uint32_t cap)
{
    uint32_t p = 0; int n = 0; if (cap) out[0] = 0;
    if (!E->n) { put(out, cap, &p, "- La escena esta vacia: no hay ningun objeto.\n"); return 1; }
    int32_t (*mn)[3] = (int32_t (*)[3])kmalloc((size_t)E->n * 6u * sizeof(int32_t));
    if (!mn) { put(out, cap, &p, "- Sin memoria para comprobarla.\n"); return 1; }
    int32_t (*mx)[3] = mn + E->n;
    for (int i = 0; i < E->n; i++) m3d_caja(&E->o[i], mn[i], mx[i]);
    char t[24];
    for (int i = 0; i < E->n && n < 12; i++) {
        const struct m3d_obj *o = &E->o[i];
        int cero = (o->tam[0] < M3D_TAM_MIN || o->tam[1] < M3D_TAM_MIN || (o->tam[2] < M3D_TAM_MIN && o->tipo != M3D_PLANO));
        if (cero) { put(out, cap, &p, "- \""); put(out, cap, &p, o->nombre); put(out, cap, &p, "\" tiene una medida cero (tam=x,y,z en metros, todas mayores que 0).\n"); n++; continue; }
        if (o->flota) continue;
        if (mn[i][2] < -10) {
            put(out, cap, &p, "- \""); put(out, cap, &p, o->nombre); put(out, cap, &p, "\" atraviesa el suelo: su parte de abajo esta en z=");
            m3d_mm_txt(mn[i][2], t, sizeof t); put(out, cap, &p, t); put(out, cap, &p, " (subelo ");
            m3d_mm_txt(-mn[i][2], t, sizeof t); put(out, cap, &p, t); put(out, cap, &p, " m: su pos z seria ");
            m3d_mm_txt(o->pos[2] - mn[i][2], t, sizeof t); put(out, cap, &p, t); put(out, cap, &p, ").\n"); n++; continue;
        }
        if (mn[i][2] > 10) {
            int apoyo = 0;
            for (int j = 0; j < E->n && !apoyo; j++) {
                if (j == i) continue;
                if (mx[j][0] < mn[i][0] - 10 || mn[j][0] > mx[i][0] + 10 || mx[j][1] < mn[i][1] - 10 || mn[j][1] > mx[i][1] + 10) continue;
                if (mx[j][2] >= mn[i][2] - 20 && mn[j][2] < mn[i][2]) apoyo = 1;
            }
            if (!apoyo) {
                put(out, cap, &p, "- \""); put(out, cap, &p, o->nombre); put(out, cap, &p, "\" flota: su parte de abajo esta a ");
                m3d_mm_txt(mn[i][2], t, sizeof t); put(out, cap, &p, t);
                put(out, cap, &p, " m del suelo y no hay nada debajo que lo sostenga. Bajalo hasta que se apoye (pos z=");
                m3d_mm_txt(o->pos[2] - mn[i][2], t, sizeof t); put(out, cap, &p, t);
                put(out, cap, &p, " para el suelo) o, si de verdad cuelga o vuela, pon flota=si.\n"); n++;
            }
        }
    }
    kfree(mn);
    return n;
}
