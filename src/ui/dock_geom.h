/* dock_geom.h: SOMA_772_DOCK: las cuentas del dock (puro; tests/test_dock_772.c y tests/test_dock_794.c).
 * SOMA_794_DOCK_SOLAPA: el dock es una solapa del color de la barra que sale del borde de la pantalla opuesto a la barra (abajo si
 * la barra va arriba, arriba si va abajo), en la esquina derecha, pegada a los dos bordes, como los cajones que salen de la barra
 * (507). Lleva los
 * lanzadores que se elijan (indices del catalogo de aplicaciones) y, al final, tras una raya, la Papelera. Escondida, queda una
 * pestana pequena en el borde. */
#ifndef DOCK_GEOM_H
#define DOCK_GEOM_H
#include <stdint.h>

#define DOCK_MAX    12      /* lanzadores */
#define DOCK_ICO    44      /* cada icono */
#define DOCK_PAD    12      /* margen dentro de la solapa, a los lados */
#define DOCK_GAP    8       /* entre iconos */
#define DOCK_SEP    17      /* la raya antes de la Papelera */
#define DOCK_ALTO   (DOCK_ICO + 20)
#define DOCK_PEST_W 76      /* la pestana que queda escondida */
#define DOCK_PEST_H 9

enum { DOCK_FUERA = -1, DOCK_PAPELERA = -2, DOCK_HUECO = -3 };

struct dock_g { int32_t x, y, w, h; int abajo; };

/* n lanzadores; barra_arriba: donde esta la barra; barra_alto: su alto. abajo = 1: sale del borde de abajo */
static inline void dock_geom(int32_t W, int32_t H, int barra_arriba, int32_t barra_alto, int n, struct dock_g *g)
{
    (void)barra_alto;
    g->w = 2 * DOCK_PAD + n * (DOCK_ICO + DOCK_GAP) + (n ? DOCK_SEP - DOCK_GAP : 0) + DOCK_ICO;
    g->h = DOCK_ALTO;
    g->x = W - g->w;                             /* a la derecha, pegada a la esquina */
    g->abajo = barra_arriba;
    g->y = barra_arriba ? H - g->h : 0;          /* pegada al borde */
}
/* la pestana que queda en el borde cuando esta escondida (centrada bajo la solapa) */
static inline void dock_pestana(const struct dock_g *g, int32_t H, int32_t *x, int32_t *y, int32_t *w, int32_t *h)
{
    *w = DOCK_PEST_W; *h = DOCK_PEST_H;
    *x = g->x + g->w / 2 - DOCK_PEST_W / 2;
    *y = g->abajo ? H - DOCK_PEST_H : 0;
}
/* el centro del icono i (0..n-1) o de la Papelera (DOCK_PAPELERA) */
static inline int32_t dock_cx(const struct dock_g *g, int n, int i)
{
    if (i == DOCK_PAPELERA || i >= n) return g->x + g->w - DOCK_PAD - DOCK_ICO / 2;
    return g->x + DOCK_PAD + i * (DOCK_ICO + DOCK_GAP) + DOCK_ICO / 2;
}
static inline int32_t dock_cy(const struct dock_g *g) { return g->y + g->h / 2 + (g->abajo ? -1 : 1); }   /* un poco hacia fuera: el punto de abierta va del lado del borde */
/* que hay en (x, y): un lanzador (0..n-1), la Papelera, el hueco de la pastilla o fuera */
static inline int dock_hit(const struct dock_g *g, int n, int32_t x, int32_t y)
{
    if (x < g->x || x >= g->x + g->w || y < g->y || y >= g->y + g->h) return DOCK_FUERA;
    int32_t px = dock_cx(g, n, DOCK_PAPELERA);
    if (x >= px - DOCK_ICO / 2 - 3 && x < px + DOCK_ICO / 2 + 3) return DOCK_PAPELERA;
    for (int i = 0; i < n; ++i) {
        int32_t cx = dock_cx(g, n, i);
        if (x >= cx - DOCK_ICO / 2 - DOCK_GAP / 2 && x < cx + DOCK_ICO / 2 + DOCK_GAP / 2) return i;
    }
    return DOCK_HUECO;
}
/* donde caeria algo soltado en x: el hueco 0..n (antes del icono k) */
static inline int dock_hueco(const struct dock_g *g, int n, int32_t x)
{
    for (int i = 0; i < n; ++i) if (x < dock_cx(g, n, i)) return i;
    return n;
}
/* poner v en la posicion k (si ya estaba, se mueve); 1 si ha cambiado algo */
static inline int dock_pon(int *it, int *n, int k, int v)
{
    int ya = -1;
    for (int i = 0; i < *n; ++i) if (it[i] == v) ya = i;
    if (ya < 0 && *n >= DOCK_MAX) return 0;
    if (k < 0) k = 0;
    if (ya >= 0) {
        if (k > ya) k--;                         /* al quitarlo, lo de detras se corre */
        if (k == ya) return 0;
        for (int i = ya; i + 1 < *n; ++i) it[i] = it[i + 1];
        (*n)--;
    }
    if (k > *n) k = *n;
    for (int i = *n; i > k; --i) it[i] = it[i - 1];
    it[k] = v; (*n)++;
    return 1;
}
static inline int dock_quita(int *it, int *n, int v)
{
    for (int i = 0; i < *n; ++i) if (it[i] == v) { for (int j = i; j + 1 < *n; ++j) it[j] = it[j + 1]; (*n)--; return 1; }
    return 0;
}
/* modos de ocultarse */
enum { DOCK_VISIBLE = 0, DOCK_SI_TAPA = 1, DOCK_SIEMPRE = 2 };
/* se ve: siempre visible; o si no lo tapa una ventana (modo 1); o el raton (o lo que se arrastra) esta en el o en su borde */
static inline int dock_se_ve(int modo, int tapado, int raton, int ocupado)
{
    if (ocupado || raton || modo == DOCK_VISIBLE) return 1;
    if (modo == DOCK_SI_TAPA) return !tapado;
    return 0;
}
/* el raton llama al dock oculto: en el borde de la pantalla de su lado, a lo ancho de la solapa (con margen), o sobre la pestana */
static inline int dock_llama(const struct dock_g *g, int32_t W, int32_t H, int32_t x, int32_t y)
{
    (void)W;
    if (x < g->x - 40 || x >= g->x + g->w + 40) return 0;
    int32_t px, py, pw, ph; dock_pestana(g, H, &px, &py, &pw, &ph);
    if (x >= px - 6 && x < px + pw + 6 && (g->abajo ? y >= py - 6 : y < py + ph + 6)) return 1;
    return g->abajo ? y >= H - 3 : y <= 2;
}
/* el raton sigue cerca de la solapa ya sacada (m px de margen): no se esconde todavia */
static inline int dock_cerca(const struct dock_g *g, int32_t x, int32_t y, int32_t m)
{
    if (x < g->x - m || x >= g->x + g->w + m) return 0;
    return g->abajo ? y >= g->y - m : y < g->y + g->h + m;
}
#endif
