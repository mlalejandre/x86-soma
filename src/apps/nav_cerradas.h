/* SOMA_942_PRIVADO_CERRADAS: las pestanas cerradas del navegador (Ctrl+Mayus+T las reabre), con el modo privado APARTE.
 * Al entrar en privado las cerradas normales se guardan y la lista empieza vacia; al salir se sueltan todas las privadas y vuelven
 * las normales tal cual. Antes era una sola lista de 10 para los dos modos: llena en privado, una privada echaba a una normal y,
 * al salir, alguna privada se quedaba (se podia reabrir despues) y faltaban normales. Sin dependencias: lo prueba
 * tests/test_privado_cerradas_942.c en el anfitrion. */
#ifndef SOMA_NAV_CERRADAS_H
#define SOMA_NAV_CERRADAS_H

#define NC_MAX 10

struct nav_cerradas {
    void *t[NC_MAX]; int n;                  /* las del modo actual (la ultima cerrada al final) */
    void *normal[NC_MAX]; int nn;            /* las normales mientras se esta en privado */
    int privado;
};

static inline void nc_pon(struct nav_cerradas *c, void *t, void (*suelta)(void *))
{
    if (!t) return;
    if (c->n == NC_MAX) { suelta(c->t[0]); for (int k = 1; k < NC_MAX; k++) c->t[k - 1] = c->t[k]; c->n--; }
    c->t[c->n++] = t;
}
static inline void *nc_saca(struct nav_cerradas *c) { if (c->n <= 0) return 0; void *t = c->t[--c->n]; c->t[c->n] = 0; return t; }
static inline void *nc_ultima(const struct nav_cerradas *c) { return c->n > 0 ? c->t[c->n - 1] : 0; }
static inline void nc_entra_privado(struct nav_cerradas *c)
{
    if (c->privado) return;
    for (int i = 0; i < c->n; i++) { c->normal[i] = c->t[i]; c->t[i] = 0; }
    c->nn = c->n; c->n = 0; c->privado = 1;
}
static inline void nc_sale_privado(struct nav_cerradas *c, void (*suelta)(void *))
{
    if (!c->privado) return;
    while (c->n > 0) { suelta(c->t[--c->n]); c->t[c->n] = 0; }
    for (int i = 0; i < c->nn; i++) { c->t[i] = c->normal[i]; c->normal[i] = 0; }
    c->n = c->nn; c->nn = 0; c->privado = 0;
}
#endif
