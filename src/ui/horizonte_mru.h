/* horizonte_mru.h: SOMA_470_HZ_IDENT: registro de uso reciente de las ventanas (logica pura, sin estado global).
 *
 * Cada ventana del escritorio tiene un numero fijo (wid) que no cambia al apartarla, traerla o moverla en la pila de ventanas,
 * y que no se reutiliza. Este registro guarda los wid de mas reciente a menos reciente. Lo usan Alt+Tab, la lista de todo lo
 * abierto y la vuelta del foco al cerrar una superficie de Horizonte. Ningun modulo guarda indices ni punteros a ventanas entre
 * fotogramas: guarda el wid y lo resuelve en el momento. Prueba del anfitrion: tests/test_hz_mru_470.c. */
#ifndef HORIZONTE_MRU_H
#define HORIZONTE_MRU_H
#include <stdint.h>

#define HZ_MRU_MAX 64            /* >= ventanas visibles (24) + apartadas (32) (SOMA_805; antes 32 = 10 + 16) */

struct hz_mru { uint32_t id[HZ_MRU_MAX]; int n; };

static inline int hz_mru_pos(const struct hz_mru *m, uint32_t wid)
{
    for (int i = 0; i < m->n; ++i) if (m->id[i] == wid) return i;
    return -1;
}

/* la ventana wid se acaba de usar: pasa la primera (si no estaba, entra; si no cabe, sale la menos reciente) */
static inline void hz_mru_usa(struct hz_mru *m, uint32_t wid)
{
    if (!wid) return;
    int p = hz_mru_pos(m, wid);
    if (p == 0) return;
    if (p < 0) { p = m->n < HZ_MRU_MAX ? m->n++ : HZ_MRU_MAX - 1; }
    for (int i = p; i > 0; --i) m->id[i] = m->id[i - 1];
    m->id[0] = wid;
}

/* la ventana wid existe pero no se ha usado: entra la ultima (si no estaba y cabe) */
static inline void hz_mru_anade(struct hz_mru *m, uint32_t wid)
{
    if (!wid || hz_mru_pos(m, wid) >= 0 || m->n >= HZ_MRU_MAX) return;
    m->id[m->n++] = wid;
}

static inline void hz_mru_quita(struct hz_mru *m, uint32_t wid)
{
    int p = hz_mru_pos(m, wid);
    if (p < 0) return;
    for (int i = p; i < m->n - 1; ++i) m->id[i] = m->id[i + 1];
    m->n--;
}

/* quita las que ya no existen (viva(wid) == 0) sin cambiar el orden de las demas */
static inline void hz_mru_limpia(struct hz_mru *m, int (*viva)(uint32_t))
{
    int k = 0;
    for (int i = 0; i < m->n; ++i) if (viva(m->id[i])) m->id[k++] = m->id[i];
    m->n = k;
}

/* la siguiente a `wid` en el orden de uso (para recorrer con Alt+Tab); 0 si no hay otra */
static inline uint32_t hz_mru_siguiente(const struct hz_mru *m, uint32_t wid)
{
    if (m->n < 2) return 0;
    int p = hz_mru_pos(m, wid);
    if (p < 0) return m->id[0];
    return m->id[(p + 1) % m->n];
}
#endif
