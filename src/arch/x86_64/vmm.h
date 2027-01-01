#ifndef MYOS_VMM_H
#define MYOS_VMM_H

#include <stdint.h>
#include <stddef.h>

#define VMM_PAGE_SIZE 4096ULL

/* Banderas de entrada en tabla de paginas x86_64 */
#define VMM_FLAG_PRESENT  (1ULL << 0)
#define VMM_FLAG_WRITABLE (1ULL << 1)
#define VMM_FLAG_USER     (1ULL << 2)
#define VMM_FLAG_SUCIA    (1ULL << 6)       /* SOMA_1343: la pone el procesador al escribir en la pagina */
#define VMM_FLAG_NX       (1ULL << 63)

#define VMM_FLAG_2M       (1ULL << 7)       /* SOMA_1637_BLOQUES_GRANDES: la entrada del directorio es una pagina de 2 MiB */

/* Inicializa el VMM enlazando con el CR3 activo */
void vmm_init(void);

/* Aplica protecciones NX y RO a las secciones .text, .rodata, .data y .bss */
void vmm_apply_protections(void);

/* Mapea una pagina virtual de 4 KiB a una direccion fisica */
int vmm_map_page(uint64_t virt_addr, uint64_t phys_addr, uint64_t flags);

/* Desmapea una pagina virtual de 4 KiB */
int vmm_unmap_page(uint64_t virt_addr);
uint64_t vmm_as_unmap(uint64_t as, uint64_t virt_addr);   /* PARCHE 139: quita la pagina de un espacio de proceso (inactivo); devuelve el marco o 0 */
uint64_t vmm_as_unmap_nucleo(uint64_t as, uint64_t virt_addr);   /* SOMA_878_TLB_PROCESO: sin avisar a los secundarios (pagina de raspado) */

/* SOMA_PARCHE_017_AS: espacios de direcciones por proceso.
 * Cada proceso tiene su propia PML4 (CR3). Copia las entradas del kernel (se comparten por puntero: lo que
 * el kernel mapee despues en sus tablas se ve en todos) y tiene la entrada VMM_USER_PML4_INDEX propia, que en
 * la PML4 del kernel esta SIEMPRE vacia: las paginas de usuario no existen en el espacio del kernel. */
#define VMM_USER_PML4_INDEX 1ULL                       /* 512 GiB .. 1 TiB */
#define VMM_USER_REGION_BASE 0x8000000000ULL

uint64_t vmm_as_create(void);                           /* devuelve la direccion fisica de la PML4 (0 si no hay memoria) */
int      vmm_as_map(uint64_t as, uint64_t virt_addr, uint64_t phys_addr, uint64_t flags);   /* pone el bit U en cada nivel */
int      vmm_as_map_nucleo(uint64_t as, uint64_t virt_addr, uint64_t phys_addr, uint64_t flags);   /* SOMA_876: la hoja sin bit U (solo el supervisor) */
uint64_t vmm_as_get_pte(uint64_t as, uint64_t virt_addr);
extern volatile uint64_t vmm_tablas_nucleo;               /* SOMA_640_GITHUB: tablas del nucleo pedidas (para las pruebas de fugas) */
int      vmm_as_sucias(uint64_t as, uint64_t va, uint32_t n, uint8_t *bits);   /* SOMA_1343: paginas escritas desde la ultima vez */
void     vmm_as_destroy(uint64_t as);                   /* libera sus tablas (NO las paginas hoja: son del proceso) */
void     vmm_load_as(uint64_t as);                      /* carga CR3 (solo si cambia) */
uint64_t vmm_kernel_as(void);
/* SOMA_862_NUCLEOS: sube cada vez que el nucleo 0 cambia una entrada de las tablas del nucleo (invlpg o recarga de CR3 tras
 * tocarlas). Los secundarios solo vacian su TLB antes de un trabajo si ha cambiado desde la ultima vez (smp.c). */
extern volatile uint64_t vmm_tlb_gen;
static inline void vmm_tlb_cambio(void) { __atomic_add_fetch(&vmm_tlb_gen, 1, __ATOMIC_RELEASE); }
int      vmm_kernel_user_region_empty(void);            /* 1 si la PML4 del kernel no tiene nada en la region de usuario */

/* Cambia las banderas de permisos de una pagina virtual mapeada */
int vmm_protect_page(uint64_t virt_addr, uint64_t flags);

/* Traduce una direccion virtual a direccion fisica caminando las tablas */
uint64_t vmm_virt_to_phys(uint64_t virt_addr);

/* Devuelve la entrada de tabla de paginas (PTE) de nivel 1 completa */
uint64_t vmm_get_pte(uint64_t virt_addr);
uint64_t *vmm_entrada(uint64_t virt_addr);               /* SOMA_1628_BSS_PEREZOSO: puntero a esa entrada (0 si no hay tabla) */

/* SOMA_1637_BLOQUES_GRANDES: la entrada de 2 MiB de esa direccion en el directorio de paginas (crea las tablas de encima; 0 sin memoria), y
 * ponerla (vacia la TLB de aqui y avisa a los demas nucleos). Solo para mem_grande.c, que sabe lo que habia antes en ella. */
uint64_t *vmm_entrada_2m(uint64_t virt_addr);
void     vmm_pon_2m(uint64_t virt_addr, uint64_t entrada);

/* Auto-test integral del VMM (traduccion MMU, 2 GiB y verificacion NX/RO) */
int vmm_test_self(void);

#endif
