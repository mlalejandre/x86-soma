/* SOMA_1602_CAMBIO_BUFER: las cuentas del cambio de bufer, en limpio (sin pantalla), para fb.c y para tests/test_cambio_1602.c.
 *
 * Con cambio de bufer hay DOS memorias de pantalla: la que se ve y la de atras. Cada cuadro se copia a la de atras y, cuando esta
 * entero, se pide ensenarla: nunca se ve un cuadro a medias. SOMA sigue componiendo en su bufer de dibujo y copiando solo lo que
 * cambia; lo unico nuevo es que la de atras va un cuadro retrasada, y que lo que se pinta encima de la pantalla sin tocar el dibujo
 * (el puntero, los destellos del borde) quedo pintado en ella la ultima vez que se uso. Asi que a la de atras hay que copiarle:
 *   - lo que cambia en este cuadro (lo de siempre);
 *   - lo que cambio en el cuadro anterior, que se copio a la otra (`pend`);
 *   - donde ella tiene pintado algo encima (`sobre`), para quitarlo.
 * Si se pierde la cuenta (se volco directamente a la que se ve, o no cabe en las listas), se rehace entera una vez. */
#ifndef SOMA_FB_CAMBIO_H
#define SOMA_FB_CAMBIO_H
#include <stdint.h>

struct cb_rect { int32_t x0, y0, x1, y1; };
#define CB_PEND  64                 /* lo que cambio en el cuadro anterior (fb.c junta como mucho 48 rectangulos) */
#define CB_SOBRE 32                 /* lo pintado encima de cada memoria: el puntero y cuatro tiras por destello */

/* SOMA_1614_INTEL_CAMBIO: hasta TRES memorias. Con dos, si el cambio no se ve hasta el retrazado (una grafica de verdad), un segundo cuadro
 * en el mismo refresco tendria que esperar. Con tres nunca: una se ve, otra esta pedida y la tercera esta libre; el panel ensena la ultima
 * pedida. Por eso cada memoria lleva su propia lista de lo que le falta (`pend`), y no solo lo del cuadro anterior. */
#define CB_MEMS 3
struct cb_estado {
    int n;                          /* cuantas memorias: 2 o 3 */
    int frente;                     /* la ultima que se ha pedido ensenar */
    int al_dia[CB_MEMS];            /* 1 = a esa solo le falta su `pend`; 0 = hay que rehacerla entera */
    int npend[CB_MEMS];
    struct cb_rect pend[CB_MEMS][CB_PEND];
    int nsobre[CB_MEMS], lleno[CB_MEMS];        /* lleno: `sobre` se quedo corta en esa memoria: se rehace entera */
    struct cb_rect sobre[CB_MEMS][CB_SOBRE];
};
typedef void (*cb_dano_fn)(void *ctx, int32_t x, int32_t y, int32_t w, int32_t h);

static inline void cb_inicia_n(struct cb_estado *e, int n)
{
    e->n = n < 2 ? 2 : n > CB_MEMS ? CB_MEMS : n; e->frente = 0;
    for (int i = 0; i < CB_MEMS; i++) { e->al_dia[i] = 0; e->npend[i] = 0; e->nsobre[i] = 0; e->lleno[i] = 1; }   /* de lo pintado encima hasta ahora no hay cuenta: se rehacen enteras la primera vez */
}
static inline void cb_inicia(struct cb_estado *e) { cb_inicia_n(e, 2); }
static inline int cb_dentro(const struct cb_rect *a, const struct cb_rect *b) { return a->x0 >= b->x0 && a->y0 >= b->y0 && a->x1 <= b->x1 && a->y1 <= b->y1; }   /* a cabe en b */
static inline void cb_falta(struct cb_estado *e, int m, const struct cb_rect *r)
{
    if (!e->al_dia[m]) return;
    for (int i = 0; i < e->npend[m]; i++) {
        if (cb_dentro(r, &e->pend[m][i])) return;
        if (cb_dentro(&e->pend[m][i], r)) { e->pend[m][i] = *r; return; }
    }
    if (e->npend[m] >= CB_PEND) { e->al_dia[m] = 0; e->npend[m] = 0; return; }
    e->pend[m][e->npend[m]++] = *r;
}
/* en cual se escribe el cuadro siguiente. vivo: la que el panel esta ensenando ahora (-1 = no se sabe). Nunca la pedida ni la que se ve; si
 * hay dos libres, la que menos trabajo da */
static inline int cb_libre(const struct cb_estado *e, int vivo)
{
    int k = -1;
    if (e->n == 2) return 1 - e->frente;
    for (int i = 0; i < e->n; i++) {
        if (i == e->frente || i == vivo) continue;
        if (k < 0 || (e->al_dia[i] && (!e->al_dia[k] || e->npend[i] < e->npend[k]))) k = i;
    }
    return k;
}
/* Empieza un cuadro que va a la memoria `atras`. `suyos` (n): lo que ha cambiado en el dibujo desde el cuadro anterior (n < 0: no se sabe).
 * Llama a `dano` con lo que hay que copiar ADEMAS para que esa memoria quede igual que el dibujo, y apunta lo de este cuadro a las demas */
static inline void cb_empieza_en(struct cb_estado *e, int atras, const struct cb_rect *suyos, int n, int32_t ancho, int32_t alto, cb_dano_fn dano, void *ctx)
{
    for (int m = 0; m < e->n; m++) {
        if (m == atras) continue;
        if (n < 0 || n > CB_PEND) { e->al_dia[m] = 0; e->npend[m] = 0; continue; }
        for (int i = 0; i < n; i++) cb_falta(e, m, &suyos[i]);
    }
    if (!e->al_dia[atras] || e->lleno[atras]) dano(ctx, 0, 0, ancho, alto);
    else {
        for (int i = 0; i < e->npend[atras]; i++) { const struct cb_rect *r = &e->pend[atras][i]; dano(ctx, r->x0, r->y0, r->x1 - r->x0, r->y1 - r->y0); }
        for (int i = 0; i < e->nsobre[atras]; i++) { const struct cb_rect *r = &e->sobre[atras][i]; dano(ctx, r->x0, r->y0, r->x1 - r->x0, r->y1 - r->y0); }
    }
    e->npend[atras] = 0; e->nsobre[atras] = 0; e->lleno[atras] = 0;      /* al copiarle todo eso queda limpia: lo de encima se apunta otra vez al pintarlo */
}
/* con dos memorias: la de atras es la otra. Devuelve cual es */
static inline int cb_empieza(struct cb_estado *e, const struct cb_rect *suyos, int n, int32_t ancho, int32_t alto, cb_dano_fn dano, void *ctx)
{
    const int atras = 1 - e->frente;
    cb_empieza_en(e, atras, suyos, n, ancho, alto, dano, ctx);
    return atras;
}
/* se ha pintado algo encima de esa memoria sin tocar el dibujo (el puntero, un destello) */
static inline void cb_sobre(struct cb_estado *e, int cual, int32_t x, int32_t y, int32_t w, int32_t h)
{
    if (w <= 0 || h <= 0 || cual < 0 || cual >= e->n) return;
    if (e->nsobre[cual] >= CB_SOBRE) { e->lleno[cual] = 1; return; }
    struct cb_rect *r = &e->sobre[cual][e->nsobre[cual]++];
    r->x0 = x; r->y0 = y; r->x1 = x + w; r->y1 = y + h;
}
/* el cuadro esta entero en la de atras y se ha pedido ensenarla: pasa a ser la que se ve */
static inline void cb_acaba(struct cb_estado *e, int atras) { e->frente = atras; e->al_dia[atras] = 1; }
/* un cuadro se ha volcado directamente a la que se ve (escala, accesibilidad, un programa a pantalla completa): las otras pierden la cuenta */
static inline void cb_directo(struct cb_estado *e)
{
    for (int m = 0; m < e->n; m++) if (m != e->frente) { e->al_dia[m] = 0; e->npend[m] = 0; }
    e->lleno[e->frente] = 1;                                          /* y lo pintado encima de la que se ve, tampoco se apunta */
}
#endif
