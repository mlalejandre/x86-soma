/* SOMA_611_CORTAFUEGOS: la decision del cortafuegos, pura (se prueba en el anfitrion). */
#ifndef SOMA_CORTAFUEGOS_POL_H
#define SOMA_CORTAFUEGOS_POL_H
#include <stdint.h>

enum { CF_NADIE = 0, CF_LOCAL = 1, CF_TODOS = 2 };     /* quien puede entrar a un servicio */

/* la red local: la misma subred que la nuestra o una direccion de enlace local (169.254/16). Sin IP o sin mascara, nada es local. */
static inline int cf_es_local(const uint8_t ip[4], const uint8_t mia[4], const uint8_t mascara[4])
{
    if (ip[0] == 169 && ip[1] == 254) return 1;
    if (!(mia[0] | mia[1] | mia[2] | mia[3]) || !(mascara[0] | mascara[1] | mascara[2] | mascara[3])) return 0;
    if (ip[0] == 127) return 1;
    for (int i = 0; i < 4; i++) if ((ip[i] & mascara[i]) != (mia[i] & mascara[i])) return 0;
    if ((ip[0] | ip[1] | ip[2] | ip[3]) == 0) return 0;
    return 1;
}
/* 1 = se deja entrar. cerrado = todo lo de entrada bloqueado (el interruptor general) */
static inline int cf_decide(int regla, int cerrado, const uint8_t ip[4], const uint8_t mia[4], const uint8_t mascara[4])
{
    if (cerrado) return 0;
    if (regla == CF_TODOS) return 1;
    if (regla == CF_LOCAL) return cf_es_local(ip, mia, mascara);
    return 0;
}
#endif
