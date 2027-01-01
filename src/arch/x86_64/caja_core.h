#ifndef SOMA_CAJA_CORE_H
#define SOMA_CAJA_CORE_H
/* SOMA_1632_CAJA_NEGRA: logica pura de la caja negra (sin nucleo; la prueba del anfitrion usa este mismo codigo). Ver caja.h.
 *
 * Dos ranuras iguales. Cada arranque usa la que NO tiene el registro del anterior, asi que leerlo no exige copiar nada ni memoria
 * dinamica. Lo que hay en la RAM al encender puede ser cualquier cosa: solo vale una cabecera entera, coherente y con su suma. */
#include <stdint.h>

#define CAJA_MAGIA   0x4147454E414A4143ULL      /* "CAJANEGA" */
#define CAJA_CAB     64u
enum { CAJA_ARRANCANDO = 1, CAJA_EN_MARCHA = 2, CAJA_PANICO = 3, CAJA_APAGADO = 4 };

struct caja_cab {
    uint64_t magia;
    uint32_t version, cap;                      /* octetos de texto de la ranura */
    uint64_t total;                             /* escritos desde el arranque (la posicion es total % cap) */
    uint32_t arranque, estado, etapa, hora;     /* numero de arranque (crece), como acabo, etapa, hora RTC empaquetada */
    uint32_t suma, relleno[5];                  /* de todo lo anterior */
};
_Static_assert(sizeof(struct caja_cab) == CAJA_CAB, "cabecera de 64 octetos: una linea de cache");

static inline uint32_t caja_suma(const struct caja_cab *c)
{
    const uint8_t *p = (const uint8_t *)c; uint32_t h = 2166136261u;
    for (uint32_t i = 0; i < __builtin_offsetof(struct caja_cab, suma); i++) { h ^= p[i]; h *= 16777619u; }
    return h;
}
static inline int caja_vale(const struct caja_cab *c, uint32_t cap)
{
    return c->magia == CAJA_MAGIA && c->version == 1 && c->cap == cap && c->total > 0 && c->total < (1ULL << 40) &&
           c->estado >= CAJA_ARRANCANDO && c->estado <= CAJA_APAGADO && c->suma == caja_suma(c);
}
/* la ranura con el registro del arranque anterior (0, 1) o -1 */
static inline int caja_anterior(const struct caja_cab *a, const struct caja_cab *b, uint32_t cap)
{
    int va = caja_vale(a, cap), vb = caja_vale(b, cap);
    if (va && vb) return (int32_t)(b->arranque - a->arranque) > 0 ? 1 : 0;
    return va ? 0 : vb ? 1 : -1;
}
static inline void caja_empieza(struct caja_cab *c, uint32_t cap, uint32_t arranque, uint32_t hora)
{
    c->magia = CAJA_MAGIA; c->version = 1; c->cap = cap; c->total = 0; c->arranque = arranque; c->estado = CAJA_ARRANCANDO; c->etapa = 0; c->hora = hora;
    for (int i = 0; i < 5; i++) c->relleno[i] = 0;
    c->suma = caja_suma(c);
}
/* el texto de una ranura, en orden y solo con lo que se puede imprimir (un bit suelto no debe estropear el informe). Devuelve los octetos */
static inline uint32_t caja_lee(const struct caja_cab *c, const char *txt, char *out, uint32_t max)
{
    if (!max) return 0;
    uint64_t hay = c->total < c->cap ? c->total : c->cap; if (hay > max - 1) hay = max - 1;
    for (uint64_t i = 0; i < hay; i++) {
        char x = txt[(c->total - hay + i) % c->cap];
        out[i] = (x == '\n' || x == '\t' || x == 27 || (unsigned char)x >= 32) && x != 127 ? x : '.';
    }
    out[hay] = 0;
    return (uint32_t)hay;
}
#endif
