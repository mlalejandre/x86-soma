#ifndef SOMA_ARC_PPMD_H
#define SOMA_ARC_PPMD_H
/* SOMA_462_RAR: PPMd variante H (la de RAR 3.x/4.x), solo descomprimir, con el descodificador de rango de RAR. Basado en Ppmd7.c de
 * Igor Pavlov (dominio publico; tambien en libarchive) y en PPMd var.H de Dmitry Shkarin (dominio publico), reescrito para SOMA:
 *  - todo el estado "pequeno" en una estructura plana (struct appm_est) y el monton del modelo en un bufer aparte (el que pide el
 *    flujo: (MaxMB + 1) MiB), con referencias de 32 bits dentro de el: asi el estado viaja con cada trozo al servicio aislado;
 *  - cada acceso al monton se comprueba (fuera de el: error, nunca se sale); los bucles tienen tope: un modelo estropeado (o un
 *    flujo malicioso) acaba en error, no en un cuelgue ni en una lectura fuera.
 * La entrada la da quien llama (appm_ent): bytes, cuantos hay y si es el final (lo que se lee pasado el final vale 0). */
#include <stdint.h>

#define APPM_NIDX 38
struct appm_see { uint16_t summ; uint8_t shift, count; };
struct appm_est {
    uint32_t magic;
    uint32_t min_ctx, max_ctx, found;                 /* referencias dentro del monton */
    uint32_t order_fall, init_esc, prev_success, max_order, hibits;
    int32_t  run_length, init_rl;
    uint32_t size, glue_count, align;
    uint32_t lo_unit, hi_unit, text, units_start;
    uint8_t  indx2units[APPM_NIDX], units2indx[128];
    uint32_t free_list[APPM_NIDX];
    uint8_t  ns2indx[256], ns2bsindx[256], hb2flag[256];
    struct appm_see dummy, see[25][16];
    uint16_t binsumm[128][64];
    uint32_t range, code, low, bottom;               /* el descodificador de rango (el de RAR) */
};
/* lo que hace falta para una llamada: el estado, el monton y la entrada */
struct appm {
    struct appm_est *e;
    uint8_t *m; uint32_t mtam;                       /* el monton y su tamano */
    const uint8_t *in; uint32_t n, pos; int fin;     /* entrada (la posicion avanza) */
    int err;
};
#define APPM_MAGIC 0x444D5050u
/* bytes de monton para un modelo de `tam` bytes (tam = (MaxMB + 1) << 20) */
static inline uint32_t appm_monton(uint32_t tam) { return tam + 4u + 12u; }
/* prepara un modelo nuevo (orden 2..64); el monton ya tiene que tener appm_monton(tam) bytes. 0 bien */
int  appm_ini(struct appm *p, uint32_t tam, uint32_t orden);
/* el descodificador de rango (lee 4 bytes) */
void appm_rango_ini(struct appm *p);
/* un simbolo (0..255), o <0 si los datos estan mal (o el modelo) */
int  appm_simbolo(struct appm *p);
/* sanea el estado que llega (las referencias dentro del monton); 0 bien */
int  appm_sano(struct appm *p);
#endif
