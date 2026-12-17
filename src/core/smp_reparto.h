#ifndef SOMA_SMP_REPARTO_H
#define SOMA_SMP_REPARTO_H
/* SOMA_862_NUCLEOS: que nucleos secundarios reciben los trozos de smp_parallel (x86_64; logica pura, con prueba del anfitrion
 * en tests/test_smp_reparto_862.c).
 *
 * Antes: los trozos iban a los secundarios 1..n-1 en el orden de la tabla del firmware (MADT) y, en cuanto habia un solo hilo de
 * usuario (la IA, la voz, un emulador), todo se calculaba en el nucleo 0. Ahora:
 *  - orden: primero un secundario por cada nucleo fisico distinto (y distinto del fisico del 0), luego los hermanos de
 *    hyperthreading. Un reparto de 4 trozos en un procesador de 4 nucleos y 8 hilos cae en los 4 nucleos fisicos;
 *  - se usan los secundarios libres aunque otros esten ocupados (hilo de usuario o el nucleo reservado de la consola);
 *  - nunca se usa el hermano de un nucleo ocupado: le quitaria a ese trabajo (la IA, la consola) casi la mitad del nucleo
 *    fisico, que es lo que el 361 y el 857 evitan al repartir los hilos de usuario.
 * fisico[c] = identificador del nucleo fisico del procesador logico c (c = 0 es el nucleo del sistema). */
#include <stdint.h>

#define SMPR_MAX     16
#define SMPR_LIBRE   0
#define SMPR_OCUPADO 1        /* hilo de usuario o trabajo reservado (smp_kjob) */
#define SMPR_FUERA   2        /* no arranco */

/* orden[0..] = los secundarios (1..ncpu-1) en el orden en que conviene usarlos; devuelve cuantos */
static inline int smpr_orden(const uint32_t *fisico, int ncpu, int *orden)
{
    if (ncpu > SMPR_MAX) ncpu = SMPR_MAX;
    uint8_t puesto[SMPR_MAX] = { 0 };
    int n = 0;
    for (int c = 1; c < ncpu; c++) {
        if (fisico[c] == fisico[0]) continue;
        int visto = 0;
        for (int i = 0; i < n; i++) if (fisico[orden[i]] == fisico[c]) visto = 1;
        if (visto) continue;
        orden[n++] = c; puesto[c] = 1;
    }
    for (int c = 1; c < ncpu; c++) if (!puesto[c]) orden[n++] = c;
    return n;
}

/* Hasta max secundarios para un reparto, en el orden de smpr_orden: libres y sin un hermano ocupado. Devuelve cuantos (en sal). */
static inline int smpr_elige(const int *orden, int norden, const uint32_t *fisico, const uint8_t *estado, int ncpu, int max, int *sal)
{
    if (ncpu > SMPR_MAX) ncpu = SMPR_MAX;
    int k = 0;
    for (int i = 0; i < norden && k < max; i++) {
        int c = orden[i];
        if (c < 1 || c >= ncpu || estado[c] != SMPR_LIBRE) continue;
        int hermano = 0;
        for (int h = 1; h < ncpu; h++) if (h != c && fisico[h] == fisico[c] && estado[h] == SMPR_OCUPADO) hermano = 1;
        if (hermano) continue;
        sal[k++] = c;
    }
    return k;
}
#endif
