#ifndef SOMA_PEREZOSA_H
#define SOMA_PEREZOSA_H
/* SOMA_1628_BSS_PEREZOSO: las tablas grandes de las aplicaciones (biblioteca de la Juegoteca, catalogos, bancos de trabajo...) son
 * arrays estaticos a cero. Antes ocupaban su memoria desde el arranque, se abriera o no la aplicacion. Ahora gcc las aparta
 * (-mcmodel=medium -mlarge-data-threshold, ver GRANDES en el Makefile) en la seccion .perezoso, que vive en su propia zona de
 * direcciones (PZ_VA) sin memoria detras: la primera vez que se toca cada pagina, el fallo de pagina le da un marco a cero.
 * Para el codigo no cambia nada: siguen siendo arrays estaticos, a cero y en una direccion fija. */
#include <stdint.h>

#define PZ_VA 0x0000007000000000ULL        /* 448 GiB: lejos del monton (256), de las pilas (384) y de ACPI (511). Igual en linker_x86_64.ld */

void pz_inicia(void);                      /* prepara las tablas de paginas de la zona (tras pmm_init y vmm_init) */
int  pz_fallo(uint64_t cr2, uint64_t err); /* desde #PF en ring 0: 1 = pagina servida, 0 = no es de la zona o no hay memoria */
void pz_cuenta(uint64_t *total, uint64_t *usada);   /* bytes de la zona y bytes que de verdad tienen memoria */
#endif
