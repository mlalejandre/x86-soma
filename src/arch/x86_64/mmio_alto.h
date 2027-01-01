#ifndef SOMA_MMIO_ALTO_H
#define SOMA_MMIO_ALTO_H
/* SOMA_1640_USB_AVISA: los registros de los aparatos se usan en su direccion fisica (proyectados tal cual), y asi sigue siendo por debajo de 512 GiB. Pero hay firmwares (OVMF, servidores)
 * que los ponen mas arriba, y la zona de 512 GiB a 1 TiB es la de los programas: cada uno tiene ahi lo suyo y no los registros. Con sondeo no se notaba (solo los tocaban hilos del
 * nucleo); una interrupcion puede llegar con un programa en marcha, y era un fallo de pagina en el nucleo. Esos van en una zona propia, a 2,5 TiB, que esta en todos los espacios:
 * kheap_init crea su entrada de la PML4 antes del primer proceso. (Dos aparatos a mas de 512 GiB uno de otro podrian coincidir; las ventanas PCI son seguidas.) */
#include <stdint.h>
#include "vmm.h"
#define MMIO_ALTO     0x28000000000ULL
#ifndef MMIO_DIRECTO                     /* las pruebas del anfitrion ponen los registros en su propia memoria */
#define MMIO_DIRECTO  (1ULL << 39)
#endif
static inline uint64_t mmio_va(uint64_t fis) { return fis < MMIO_DIRECTO ? fis : MMIO_ALTO | (fis & (MMIO_DIRECTO - 1)); }
static inline uint64_t mmio_pon(uint64_t fis, uint64_t n)        /* proyecta n octetos, sin cache: la direccion donde se usan, o 0 */
{
    uint64_t va = mmio_va(fis);
    for (uint64_t o = 0; o < n; o += 4096)
        if (vmm_map_page(va + o, fis + o, VMM_FLAG_PRESENT | VMM_FLAG_WRITABLE | VMM_FLAG_NX | (1ULL << 3) | (1ULL << 4)) != 0) return 0;
    return va;
}
#endif
