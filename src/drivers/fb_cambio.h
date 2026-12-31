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

struct cb_estado {
    int frente;                     /* cual de las dos se ve: 0 o 1 */
    int al_dia;                     /* 1 = a la de atras solo le falta `pend`; 0 = hay que rehacerla entera */
    int al_dia_sig;                 /* como quedara la que ahora se ve cuando pase a ser la de atras */
    int npend, nsig;
    struct cb_rect pend[CB_PEND], sig[CB_PEND];
    int nsobre[2], lleno[2];        /* lleno: `sobre` se quedo corta en esa memoria: se rehace entera */
    struct cb_rect sobre[2][CB_SOBRE];
};
typedef void (*cb_dano_fn)(void *ctx, int32_t x, int32_t y, int32_t w, int32_t h);

static inline void cb_inicia(struct cb_estado *e)
{
    e->frente = 0; e->al_dia = 0; e->al_dia_sig = 0; e->npend = 0; e->nsig = 0;
    e->nsobre[0] = e->nsobre[1] = 0;
    e->lleno[0] = e->lleno[1] = 1;                  /* de lo pintado encima hasta ahora no hay cuenta: las dos se rehacen enteras la primera vez */
}

/* Empieza un cuadro que va a la memoria de atras. `suyos` (n): lo que ha cambiado en el dibujo desde el cuadro anterior. Llama a
 * `dano` con lo que hay que copiar ADEMAS para que la de atras quede igual que el dibujo. Devuelve cual es la de atras (0 o 1). */
static inline int cb_empieza(struct cb_estado *e, const struct cb_rect *suyos, int n, int32_t ancho, int32_t alto, cb_dano_fn dano, void *ctx)
{
    const int atras = 1 - e->frente;
    /* lo de este cuadro se guarda ANTES de mezclarlo con lo pendiente: es lo que le faltara a la que ahora se ve */
    if (n >= 0 && n <= CB_PEND) { for (int i = 0; i < n; i++) e->sig[i] = suyos[i]; e->nsig = n; e->al_dia_sig = 1; }
    else { e->nsig = 0; e->al_dia_sig = 0; }
    if (!e->al_dia || e->lleno[atras]) dano(ctx, 0, 0, ancho, alto);
    else {
        for (int i = 0; i < e->npend; i++) dano(ctx, e->pend[i].x0, e->pend[i].y0, e->pend[i].x1 - e->pend[i].x0, e->pend[i].y1 - e->pend[i].y0);
        for (int i = 0; i < e->nsobre[atras]; i++) {
            const struct cb_rect *r = &e->sobre[atras][i];
            dano(ctx, r->x0, r->y0, r->x1 - r->x0, r->y1 - r->y0);
        }
    }
    e->nsobre[atras] = 0; e->lleno[atras] = 0;      /* al copiarle todo eso queda limpia: lo de encima se apunta otra vez al pintarlo */
    return atras;
}
/* se ha pintado algo encima de esa memoria sin tocar el dibujo (el puntero, un destello) */
static inline void cb_sobre(struct cb_estado *e, int cual, int32_t x, int32_t y, int32_t w, int32_t h)
{
    if (w <= 0 || h <= 0 || cual < 0 || cual > 1) return;
    if (e->nsobre[cual] >= CB_SOBRE) { e->lleno[cual] = 1; return; }
    struct cb_rect *r = &e->sobre[cual][e->nsobre[cual]++];
    r->x0 = x; r->y0 = y; r->x1 = x + w; r->y1 = y + h;
}
/* el cuadro esta entero en la de atras y se ha pedido ensenarla: pasa a ser la que se ve */
static inline void cb_acaba(struct cb_estado *e, int atras)
{
    e->frente = atras;
    e->npend = e->nsig; for (int i = 0; i < e->nsig; i++) e->pend[i] = e->sig[i];
    e->al_dia = e->al_dia_sig;
}
/* un cuadro se ha volcado directamente a la que se ve (escala, accesibilidad, un programa a pantalla completa): la otra pierde la cuenta */
static inline void cb_directo(struct cb_estado *e) { e->al_dia = 0; e->lleno[e->frente] = 1; }   /* y lo pintado encima de la que se ve, tampoco se apunta */
#endif
