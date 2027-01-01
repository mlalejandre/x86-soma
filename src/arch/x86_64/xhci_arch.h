#ifndef SOMA_XHCI_ARCH_H
#define SOMA_XHCI_ARCH_H
/* PARCHE 062: lo que xhci.c necesita de cada arquitectura (x86_64). */
#include <vmm.h>
#include "bootfb.h"
#include "mmio_alto.h"
#define PTE_PWT (1ULL << 3)
#define PTE_PCD (1ULL << 4)
#define XHCI_RELAX()          __asm__ volatile ("pause")
#define XHCI_VECTOR           68                                   /* SOMA_1640_USB_AVISA: el controlador avisa por MSI (idt.c llama a xhci_irq) */
#define XHCI_MB()             __asm__ volatile ("" ::: "memory")
#define XHCI_BUS(p)           ((uint64_t)(p))                      /* direccion fisica -> direccion que ve el controlador (identidad) */
#define XHCI_PCI_BUSES        256
#define XHCI_BAR_OK(bar)      ((bar) >= 0x40000000ULL)             /* fuera del mapa de identidad de 1 GiB */
#define XHCI_BAR_CPU(bar)     (bar)
static inline int xhci_arch_init(void) { return 0; }
#define XHCI_DMA_ALLOC(n) pmm_alloc_contig(n)
static inline int xhci_arch_alt_bar(uint64_t *bar) { (void)bar; return -1; }     /* PARCHE 067: sin controlador fuera de PCI en x86 */
static inline int xhci_map_mmio(uint64_t bar) { return mmio_pon(bar, 0x10000) ? 0 : -1; }
#define XHCI_VA(bar)          mmio_va(bar)                         /* donde se usan sus registros */
static inline unsigned long irq_save(void) { unsigned long f; __asm__ volatile ("pushfq; cli; popq %0" : "=r"(f) :: "memory"); return f; }
static inline void irq_restore(unsigned long f) { __asm__ volatile ("pushq %0; popfq" :: "r"(f) : "memory", "cc"); }
/* SOMA_868_USB_FLUIDO: 1 si se puede ceder la CPU mientras se espera al USB (interrupciones activas: ni en una interrupcion ni con
 * irq_save tomado) */
static inline int xhci_puede_ceder(void) { unsigned long f; __asm__ volatile ("pushfq; popq %0" : "=r"(f)); return (int)((f >> 9) & 1); }
#endif
