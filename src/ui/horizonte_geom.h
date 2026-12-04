/* horizonte_geom.h: SOMA_471_HZ_BARRA: geometria pura de SOMA Horizonte (sin estado, sin dibujo).
 *
 * Una sola fuente de medidas para dibujar y para saber que hay bajo el raton. La barra va arriba (por defecto) o abajo, de lado a lado:
 *   [ orbe SOMA y su estado ] [ fichas de lo abierto ... (+N) ]                      [ red ] [ hora ] [ ? ] [ apagar ]
 * SOMA_489_HZ_UNICO: el orbe de SOMA ocupa el sitio del antiguo campo «¿Que quieres hacer?» (los dos abrian el panel de SOMA).
 * El orden no cambia nunca. Si no caben las fichas, la ultima visible es «+N». Con poco ancho el texto del estado de SOMA
 * desaparece (queda el orbe); «+N» y el orbe no desaparecen nunca. Prueba del anfitrion: tests/test_hz_geom_471.c. */
#ifndef HORIZONTE_GEOM_H
#define HORIZONTE_GEOM_H
#include <stdint.h>

struct hz_rect { int32_t x, y, w, h; };
static inline int hz_dentro(struct hz_rect r, int32_t px, int32_t py) { return px >= r.x && py >= r.y && px < r.x + r.w && py < r.y + r.h; }

#define HZ_FICHAS_MAX   32
#define HZ_MAS_W        52      /* la ficha «+N» */

struct hz_barra_g {
    struct hz_rect barra;        /* toda la barra */
    struct hz_rect fichas;       /* la zona de las fichas */
    struct hz_rect soma;         /* orbe pequeno y estado de SOMA (a la izquierda: abre el panel de SOMA) */
    struct hz_rect red, hora, ayuda, apagar;
    int soma_texto;              /* 1 = cabe el texto del estado de SOMA */
};

/* alto de la barra segun el alto de la pantalla: 40 px a 720..1399, 48 desde 1400, 36 por debajo de 600 */
static inline int32_t hz_barra_alto(uint32_t alto)
{
    if (alto >= 1400u) return 48;
    if (alto < 600u) return 36;
    return 40;
}

/* SOMA_489_HZ_UNICO: la barra arriba (por defecto) o abajo. Una sola variable para todo el escritorio (gui.c es una sola unidad
 * de compilacion; cada prueba del anfitrion tiene la suya). */
static int hz_barra_arriba = 1;
/* y de la barra (arriba: 0; abajo: alto - su alto) */
static inline int32_t hz_barra_y(uint32_t alto) { return hz_barra_arriba ? 0 : (int32_t)alto - hz_barra_alto(alto); }

/* y esta sobre la barra (con un margen de m px hacia el escritorio) */
static inline int hz_y_en_barra(int32_t y, uint32_t alto, int32_t m)
{
    int32_t by = hz_barra_y(alto), bh = hz_barra_alto(alto);
    return hz_barra_arriba ? (y >= 0 && y < bh + m) : (y >= by - m && y < (int32_t)alto);
}
/* donde poner una caja de alto h pegada a la barra, del lado del escritorio, con una separacion sep */
static inline int32_t hz_junto_barra_y(uint32_t alto, int32_t h, int32_t sep)
{
    return hz_barra_arriba ? hz_barra_alto(alto) + sep : (int32_t)alto - hz_barra_alto(alto) - h - sep;
}

/* area util para las ventanas con la barra puesta (toda la pantalla menos la barra) */
static inline struct hz_rect hz_area_util(uint32_t ancho, uint32_t alto)
{
    struct hz_rect r = { 0, hz_barra_arriba ? hz_barra_alto(alto) : 0, (int32_t)ancho, (int32_t)alto - hz_barra_alto(alto) };
    if (r.h < 0) r.h = 0;
    return r;
}

/* tw_soma: ancho del texto del estado de SOMA (negativo = sin texto: solo el orbe); tw_hora: ancho de la hora (px) */
static inline void hz_barra_geom(uint32_t ancho, uint32_t alto, int32_t tw_soma, int32_t tw_hora, struct hz_barra_g *g)
{
    int32_t W = (int32_t)ancho, H = (int32_t)alto, bh = hz_barra_alto(alto);
    int32_t by = hz_barra_arriba ? 0 : H - bh;                /* SOMA_489_HZ_UNICO */
    int32_t m = 6, ih = bh - 2 * m, y = by + m;
    g->barra.x = 0; g->barra.y = by; g->barra.w = W; g->barra.h = bh;
    /* de derecha a izquierda: apagar, ayuda, hora, red */
    int32_t x = W - 6;
    g->apagar.w = ih; x -= g->apagar.w; g->apagar.x = x; g->apagar.y = y; g->apagar.h = ih;
    x -= 4; g->ayuda.w = ih; x -= g->ayuda.w; g->ayuda.x = x; g->ayuda.y = y; g->ayuda.h = ih;
    x -= 6; g->hora.w = tw_hora + 16; x -= g->hora.w; g->hora.x = x; g->hora.y = y; g->hora.h = ih;
    x -= 4; g->red.w = ih; x -= g->red.w; g->red.x = x; g->red.y = y; g->red.h = ih;
    x -= 10;
    /* a la izquierda, SOMA (orbe y estado) */
    int32_t libre = x - 8;
    g->soma_texto = tw_soma >= 0 && libre - (tw_soma + 40) >= 220;   /* con el texto, que queden al menos 220 px para las fichas */
    g->soma.x = 8; g->soma.y = y; g->soma.h = ih;
    g->soma.w = g->soma_texto ? tw_soma + 40 : ih + 8;
    g->fichas.x = g->soma.x + g->soma.w + 10; g->fichas.y = y; g->fichas.h = ih;
    g->fichas.w = x - g->fichas.x;
    if (g->fichas.w < HZ_MAS_W) g->fichas.w = HZ_MAS_W;
}

/* Reparto de las fichas: `n` fichas con los anchos que querrian (deseado[i], ya con icono y margenes). Devuelve cuantas se ven;
 * si no caben todas, la ultima posicion es «+N» (en *mas el rectangulo, con w > 0). Cada ficha mide entre 72 y 200 px; si no
 * caben con su ancho se estrechan todas por igual hasta 72 antes de recurrir a «+N». */
static inline int hz_fichas_reparto(struct hz_rect zona, int n, const int32_t *deseado, struct hz_rect *out, struct hz_rect *mas)
{
    const int32_t gap = 6, minw = 72, maxw = 200;
    mas->x = mas->y = mas->w = mas->h = 0;
    if (n <= 0) return 0;
    if (n > HZ_FICHAS_MAX) n = HZ_FICHAS_MAX;
    int32_t w[HZ_FICHAS_MAX], total = 0;
    for (int i = 0; i < n; ++i) { w[i] = deseado[i] < minw ? minw : deseado[i] > maxw ? maxw : deseado[i]; total += w[i] + (i ? gap : 0); }
    int vis = n;
    if (total > zona.w) {
        /* estrechar por igual */
        int32_t igual = (zona.w - gap * (n - 1)) / n;
        if (igual >= minw) { for (int i = 0; i < n; ++i) if (w[i] > igual) w[i] = igual; }
        else {
            vis = (zona.w - HZ_MAS_W) / (minw + gap);
            if (vis < 0) vis = 0;
            if (vis > n - 1) vis = n - 1;
            for (int i = 0; i < vis; ++i) w[i] = minw;
            if (vis > 0) {                                 /* lo que sobra, repartido entre las visibles */
                int32_t sobra = zona.w - HZ_MAS_W - gap - vis * (minw + gap) + gap;
                int32_t extra = sobra / vis; if (extra > maxw - minw) extra = maxw - minw;
                if (extra > 0) for (int i = 0; i < vis; ++i) w[i] += extra;
            }
        }
    }
    int32_t x = zona.x;
    for (int i = 0; i < vis; ++i) { out[i].x = x; out[i].y = zona.y; out[i].w = w[i]; out[i].h = zona.h; x += w[i] + gap; }
    if (vis < n) { mas->x = x; mas->y = zona.y; mas->w = HZ_MAS_W; mas->h = zona.h; }
    return vis;
}

/* La ventana (x, y, w, h) con la barra puesta: dentro del area util, con su titulo siempre alcanzable. No la agranda; la
 * achica solo si es mas alta o mas ancha que el area. min_w/min_h: lo minimo que admite la aplicacion. */
static inline void hz_encaja(struct hz_rect area, int32_t min_w, int32_t min_h, int32_t *x, int32_t *y, int32_t *w, int32_t *h)
{
    if (*w > area.w) *w = area.w;
    if (*h > area.h) *h = area.h;
    if (*w < min_w && min_w <= area.w) *w = min_w;
    if (*h < min_h && min_h <= area.h) *h = min_h;
    if (*x + *w > area.x + area.w) *x = area.x + area.w - *w;
    if (*y + *h > area.y + area.h) *y = area.y + area.h - *h;
    if (*x < area.x) *x = area.x;
    if (*y < area.y) *y = area.y;
}

/* ---- SOMA_476_HZ_COLUMNAS: columnas (nunca filas). Dos como norma; tres con 1920 px de ancho util o mas. ----
 * Los cortes son las x de separacion entre columnas (n-1 cortes, absolutos). Hueco de HZ_COL_HUECO px entre columnas y en los bordes. */
#define HZ_COL_HUECO    6
#define HZ_COL_MAX      3
static inline int hz_col_num(struct hz_rect a) { return a.w >= 1920 ? 3 : 2; }
static inline void hz_col_cortes_iguales(struct hz_rect a, int n, int32_t *corte)
{
    for (int i = 0; i < n - 1; ++i) corte[i] = a.x + (int32_t)((int64_t)a.w * (i + 1) / n);
}
/* rectangulo de la columna c (0..n-1) */
static inline struct hz_rect hz_col_rect(struct hz_rect a, int n, const int32_t *corte, int c)
{
    const int32_t H = HZ_COL_HUECO;
    int32_t x0 = c == 0 ? a.x + H : corte[c - 1] + H / 2;
    int32_t x1 = c == n - 1 ? a.x + a.w - H : corte[c] - H / 2;
    struct hz_rect r = { x0, a.y + H, x1 - x0, a.h - 2 * H };
    if (r.w < 0) r.w = 0;
    if (r.h < 0) r.h = 0;
    return r;
}
/* 1 si todas las columnas tienen al menos el ancho minimo que piden (min[c] = 0: columna libre) */
static inline int hz_col_caben(struct hz_rect a, int n, const int32_t *corte, const int32_t *min)
{
    for (int c = 0; c < n; ++c) if (min[c] > 0 && hz_col_rect(a, n, corte, c).w < min[c]) return 0;
    return 1;
}
/* mueve el corte k hasta x sin dejar ninguna columna por debajo de su minimo ni sin orden; devuelve el corte resultante */
static inline int32_t hz_col_mueve_corte(struct hz_rect a, int n, int32_t *corte, int k, int32_t x, const int32_t *min)
{
    if (n < 2 || n > HZ_COL_MAX || k < 0 || k >= n - 1) return 0;
    const int32_t H = HZ_COL_HUECO;
    int32_t izq_x0 = k == 0 ? a.x + H : corte[k - 1] + H / 2;
    int32_t der_x1 = k + 1 == n - 1 ? a.x + a.w - H : corte[k + 1] - H / 2;
    int32_t mi = min[k] > 120 ? min[k] : 120, md = min[k + 1] > 120 ? min[k + 1] : 120;   /* nunca una columna de menos de 120 px */
    int32_t lo = izq_x0 + mi + H / 2, hi = der_x1 - md - H / 2;
    if (lo > hi) return corte[k];                            /* no hay margen: no se mueve */
    if (x < lo) x = lo;
    if (x > hi) x = hi;
    corte[k] = x;
    return x;
}
#endif
