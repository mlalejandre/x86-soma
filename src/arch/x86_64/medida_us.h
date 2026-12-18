#ifndef SOMA_MEDIDA_US_H
#define SOMA_MEDIDA_US_H
/* SOMA_890_MEDIR_LECTURA: el contador de ciclos para medir lo que tarda el pendrive con mas detalle que el reloj de 1 ms, y su paso
 * a microsegundos. arch_cycle_counter: el TSC en x86_64, cntvct_el0 en aarch64 (que usa este mismo xhci.c y usbdisk.c); en las dos,
 * tsc_ticks_per_ms dice cuantos van en un ms (si no esta calibrado, se toma 2 GHz). */
#include <stdint.h>
#include "arch.h"
extern uint64_t tsc_ticks_per_ms;
static inline uint64_t mus_ciclos(void) { return arch_cycle_counter(); }
static inline uint64_t mus_us(uint64_t ciclos)
{
    uint64_t t = tsc_ticks_per_ms > 1000u ? tsc_ticks_per_ms : 2000000u;
    return ciclos / t * 1000u + ciclos % t * 1000u / t;
}
#endif
