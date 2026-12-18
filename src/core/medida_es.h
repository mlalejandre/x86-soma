#ifndef SOMA_MEDIDA_ES_H
#define SOMA_MEDIDA_ES_H
/* SOMA_890_MEDIR_LECTURA: cuentas de una medida (cuantas veces, suma y maximo) y lo que hace falta para contarlas, puro (lo usa
 * "planificador lectura" en el nucleo y lo prueba tests/test_medida_es_890.c en el anfitrion). Las unidades las pone quien llama
 * (microsegundos, ordenes, sectores...). */
#include <stdint.h>

struct me_acum { uint64_t n, suma, max; };

static inline void me_cero(struct me_acum *a) { a->n = a->suma = a->max = 0; }
static inline void me_pon(struct me_acum *a, uint64_t v) { a->n++; a->suma += v; if (v > a->max) a->max = v; }
static inline uint64_t me_media(const struct me_acum *a) { return a->n ? a->suma / a->n : 0; }

/* lo que costaria hacerlo con 'total' elementos si 'hechos' han costado 'coste' (0 si no se hizo ninguno) */
static inline uint64_t me_extrapola(uint64_t coste, uint32_t hechos, uint32_t total)
{
    if (!hechos) return 0;
    return coste / hechos * total + coste % hechos * total / hechos;
}

/* cada cuantos elementos de una lista de 'total' se mira uno para mirar unos 'muestra' repartidos por toda la lista (1 = todos) */
static inline uint32_t me_paso(uint32_t total, uint32_t muestra)
{
    if (!muestra || total <= muestra) return 1;
    return (total + muestra - 1) / muestra;
}

/* microsegundos como "M.D ms" (una cifra decimal, redondeada) al final de o[0..cap) desde *p; siempre deja o terminado en 0 */
static inline void me_fmt_ms(char *o, uint32_t cap, uint32_t *p, uint64_t us)
{
    uint64_t d = (us + 50u) / 100u;                               /* decimas de ms */
    char t[32]; int n = 0;
    t[n++] = 's'; t[n++] = 'm'; t[n++] = ' ';
    t[n++] = (char)('0' + d % 10u); t[n++] = '.';
    uint64_t e = d / 10u;
    do { t[n++] = (char)('0' + e % 10u); e /= 10u; } while (e && n < 30);
    if (!cap) return;
    while (n && *p + 1 < cap) o[(*p)++] = t[--n];
    o[*p < cap ? *p : cap - 1] = 0;
}
#endif
