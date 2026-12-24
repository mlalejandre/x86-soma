#ifndef SOMA_OBS_GRABA_H
#define SOMA_OBS_GRABA_H
/* SOMA_1076_OBS_GRABADORA: lo que oye el equipo, apuntado tal cual en un archivo de texto, para poder repetirlo despues contra el calculo en
 * otra maquina (tests/test_obs_graba.c lo hace con una grabacion inventada). Una linea por cosa:
 *   M t i T d r1 r2 canal tx fijo   una medida: milisegundos, numero del emisor, W|L|C, tipo de direccion (0 publica, 1 fija al azar,
 *                                   2 rotatoria), intensidad de cada antena (-128 = no hay), canal, potencia dicha (127 = no), si es fijo
 *   E i clase conocido situado x y z zok ancla     como estaba un emisor (al empezar y al acabar)
 *   P t n x y z                     un punto del recorrido, donde dijo la persona que estaba (mm)
 *   Y t estado x y r68              donde calcula el programa que esta el equipo, cada segundo
 *   A t p_mil mx my celda           el movimiento, cada segundo que se vigila
 *   F t tipo a                      el foco
 *   C t vuelta calidad hex...       el perfil de una imagen de la camara al medir una habitacion (160 valores, dos cifras cada uno)
 *   K t vuelta tipo                 una marca de esa medida (0 esquina, 1 referencia, 2 cierre)
 *   # texto                         una nota
 * No lleva nombres ni direcciones: cada emisor es su numero de orden en esta sesion. Todo con enteros y sin memoria propia. */
#include <stdint.h>

struct obs_graba { char *b; uint32_t n, cap, lineas; uint8_t llena; };
struct obs_graba_m { uint64_t t; uint32_t i; char tipo; int dir, r1, r2, canal, tx, fijo; };

static inline void obs_graba_inicia(struct obs_graba *g, char *b, uint32_t cap) { g->b = b; g->n = 0; g->cap = cap; g->lineas = 0; g->llena = 0; }
static inline void obs_graba_c(struct obs_graba *g, char c) { if (g->n + 1 < g->cap) g->b[g->n++] = c; else g->llena = 1; }
static inline void obs_graba_num(struct obs_graba *g, int64_t v)
{
    char t[24]; int k = 0; uint64_t u = v < 0 ? (uint64_t)-v : (uint64_t)v;
    if (v < 0) obs_graba_c(g, '-');
    do { t[k++] = (char)('0' + u % 10); u /= 10; } while (u && k < 22);
    while (k) obs_graba_c(g, t[--k]);
    obs_graba_c(g, ' ');
}
/* una linea: la letra y sus numeros. Si no cabe entera, no se apunta (y la grabacion queda marcada como llena) */
static inline int obs_graba_linea(struct obs_graba *g, char letra, const int64_t *v, int n)
{
    uint32_t n0 = g->n; if (!g->b || g->llena) return 0;
    obs_graba_c(g, letra); obs_graba_c(g, ' ');
    for (int i = 0; i < n; i++) obs_graba_num(g, v[i]);
    if (g->llena) { g->n = n0; return 0; }
    g->b[g->n - 1] = '\n'; g->lineas++; return 1;
}
static inline int obs_graba_medida(struct obs_graba *g, const struct obs_graba_m *m)
{
    uint32_t n0 = g->n; if (!g->b || g->llena) return 0;
    obs_graba_c(g, 'M'); obs_graba_c(g, ' '); obs_graba_num(g, (int64_t)m->t); obs_graba_num(g, m->i); obs_graba_c(g, m->tipo); obs_graba_c(g, ' ');
    obs_graba_num(g, m->dir); obs_graba_num(g, m->r1); obs_graba_num(g, m->r2); obs_graba_num(g, m->canal); obs_graba_num(g, m->tx); obs_graba_num(g, m->fijo);
    if (g->llena) { g->n = n0; return 0; }
    g->b[g->n - 1] = '\n'; g->lineas++; return 1;
}
static inline int obs_graba_nota(struct obs_graba *g, const char *t)
{
    uint32_t n0 = g->n; if (!g->b || g->llena) return 0;
    obs_graba_c(g, '#'); obs_graba_c(g, ' '); for (int i = 0; t[i] && i < 200; i++) obs_graba_c(g, t[i] == '\n' ? ' ' : t[i]);
    obs_graba_c(g, '\n'); if (g->llena) { g->n = n0; return 0; }
    g->lineas++; return 1;
}
/* el perfil de una imagen: cada valor, partido por 8 y recortado a -127..127, en dos cifras hexadecimales */
static inline int obs_graba_perfil(struct obs_graba *g, uint64_t t, int vuelta, int calidad, const int16_t *p, int n)
{
    static const char H[] = "0123456789abcdef"; uint32_t n0 = g->n; if (!g->b || g->llena) return 0;
    obs_graba_c(g, 'C'); obs_graba_c(g, ' '); obs_graba_num(g, (int64_t)t); obs_graba_num(g, vuelta); obs_graba_num(g, calidad);
    for (int i = 0; i < n; i++) { int v = p[i] / 8; if (v > 127) v = 127; if (v < -127) v = -127; uint8_t u = (uint8_t)(int8_t)v; obs_graba_c(g, H[u >> 4]); obs_graba_c(g, H[u & 15]); }
    obs_graba_c(g, '\n'); if (g->llena) { g->n = n0; return 0; }
    g->lineas++; return 1;
}
/* --- leer --- */
static inline int obs_graba_lee_num(const char *l, uint32_t n, uint32_t *i, int64_t *v)
{
    uint32_t k = *i; int neg = 0, hay = 0; int64_t r = 0;
    while (k < n && l[k] == ' ') k++;
    if (k < n && l[k] == '-') { neg = 1; k++; }
    while (k < n && l[k] >= '0' && l[k] <= '9') { if (r > (int64_t)1 << 56) return 0; r = r * 10 + (l[k++] - '0'); hay = 1; }
    if (!hay) return 0;
    *i = k; *v = neg ? -r : r; return 1;
}
/* los numeros de una linea (tras su letra); devuelve cuantos */
static inline int obs_graba_lee(const char *l, uint32_t n, int64_t *v, int max)
{
    uint32_t i = 1; int c = 0; while (c < max && obs_graba_lee_num(l, n, &i, &v[c])) c++;
    return c;
}
static inline int obs_graba_lee_medida(const char *l, uint32_t n, struct obs_graba_m *m)
{
    uint32_t i = 1; int64_t v[8]; if (n < 12 || l[0] != 'M') return 0;
    if (!obs_graba_lee_num(l, n, &i, &v[0]) || !obs_graba_lee_num(l, n, &i, &v[1])) return 0;
    while (i < n && l[i] == ' ') i++;
    if (i >= n || (l[i] != 'W' && l[i] != 'L' && l[i] != 'C')) return 0;
    m->tipo = l[i++];
    for (int k = 2; k < 8; k++) if (!obs_graba_lee_num(l, n, &i, &v[k])) return 0;
    if (v[0] < 0 || v[1] < 0 || v[1] > 100000 || v[3] < -128 || v[3] > 20 || v[4] < -128 || v[4] > 20) return 0;
    m->t = (uint64_t)v[0]; m->i = (uint32_t)v[1]; m->dir = (int)v[2]; m->r1 = (int)v[3]; m->r2 = (int)v[4]; m->canal = (int)v[5]; m->tx = (int)v[6]; m->fijo = (int)v[7];
    return 1;
}
static inline int obs_graba_lee_perfil(const char *l, uint32_t n, uint64_t *t, int *vuelta, int *calidad, int16_t *p, int max)
{
    uint32_t i = 1; int64_t v[3]; int c = 0; if (n < 8 || l[0] != 'C') return 0;
    for (int k = 0; k < 3; k++) if (!obs_graba_lee_num(l, n, &i, &v[k])) return 0;
    while (i < n && l[i] == ' ') i++;
    for (; i + 1 < n && c < max; i += 2) {
        int a = l[i] <= '9' ? l[i] - '0' : l[i] - 'a' + 10, b = l[i + 1] <= '9' ? l[i + 1] - '0' : l[i + 1] - 'a' + 10; if (a < 0 || a > 15 || b < 0 || b > 15) return 0;
        p[c++] = (int16_t)((int8_t)(uint8_t)(a << 4 | b) * 8);
    }
    *t = (uint64_t)v[0]; *vuelta = (int)v[1]; *calidad = (int)v[2]; return c;
}
#endif
