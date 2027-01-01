#include "pci.h"

#define PCI_CONFIG_ADDRESS 0xCF8
#define PCI_CONFIG_DATA    0xCFC

static inline void outl(uint16_t port, uint32_t value)
{
    __asm__ volatile (
        "outl %0, %1"
        :
        : "a"(value), "Nd"(port)
    );
}

static inline uint32_t inl(uint16_t port)
{
    uint32_t value;

    __asm__ volatile (
        "inl %1, %0"
        : "=a"(value)
        : "Nd"(port)
    );

    return value;
}

uint32_t pci_config_read32(
    uint8_t bus,
    uint8_t slot,
    uint8_t function,
    uint8_t offset
)
{
    uint32_t address =
        (1U << 31) |
        ((uint32_t)bus << 16) |
        ((uint32_t)slot << 11) |
        ((uint32_t)function << 8) |
        (offset & 0xFC);

    outl(PCI_CONFIG_ADDRESS, address);

    return inl(PCI_CONFIG_DATA);
}

void pci_config_write32(uint8_t bus, uint8_t slot, uint8_t function, uint8_t offset, uint32_t value)
{
    uint32_t address = (1U << 31) | ((uint32_t)bus << 16) | ((uint32_t)slot << 11) | ((uint32_t)function << 8) | (offset & 0xFC);
    outl(PCI_CONFIG_ADDRESS, address);
    outl(PCI_CONFIG_DATA, value);
}

uint16_t pci_vendor_id(
    uint8_t bus,
    uint8_t slot,
    uint8_t function
)
{
    uint32_t value =
        pci_config_read32(
            bus,
            slot,
            function,
            0x00
        );

    return (uint16_t)(value & 0xFFFF);
}

uint16_t pci_device_id(
    uint8_t bus,
    uint8_t slot,
    uint8_t function
)
{
    uint32_t value =
        pci_config_read32(
            bus,
            slot,
            function,
            0x00
        );

    return (uint16_t)((value >> 16) & 0xFFFF);
}
uint32_t pci_bar0(
    uint8_t bus,
    uint8_t slot,
    uint8_t function
)
{
    return pci_config_read32(
        bus,
        slot,
        function,
        0x10
    );
}
/* SOMA_575_RED_AVISA: interrupciones por mensaje (MSI o MSI-X) hacia el LAPIC del procesador de arranque, con el vector dado.
 * No necesitan el IOAPIC ni las tablas de enrutado de ACPI (_PRT). Solo con el modo APIC activo (el LAPIC encendido y con EOI).
 * solo_msi = 1: aunque tenga MSI-X, MSI (los e1000e reparten las causas de MSI-X con IVAR; con MSI no hace falta).
 * Devuelve 1 = MSI, 2 = MSI-X (todas las entradas de la tabla al mismo vector), 0 = el dispositivo no tiene ninguna. */
#include "apic.h"
#include "vmm.h"
#include "mmio_alto.h"     /* SOMA_1640 */
static uint8_t pci_cap(uint8_t b, uint8_t s, uint8_t f, uint8_t id)
{
    if (!((pci_config_read32(b, s, f, 0x04) >> 16) & 0x10)) return 0;          /* sin lista de capacidades */
    uint8_t p = (uint8_t)(pci_config_read32(b, s, f, 0x34) & 0xFC);
    for (int n = 0; p >= 0x40 && n < 48; n++) {
        uint32_t c = pci_config_read32(b, s, f, p);
        if ((c & 0xFF) == id) return p;
        p = (uint8_t)((c >> 8) & 0xFC);
    }
    return 0;
}
int pci_msi_pon(uint8_t b, uint8_t s, uint8_t f, uint8_t vector, int solo_msi)
{
    const struct apic_sys_info *ai = apic_system_info();
    if (!ai || !ai->active || ai->lapic_id > 255u) return 0;
    uint32_t addr = 0xFEE00000u | (ai->lapic_id << 12), data = vector;          /* fijo, por flanco, a ese LAPIC */
    uint8_t p = solo_msi ? 0 : pci_cap(b, s, f, 0x11);
    if (p) {                                                                    /* MSI-X */
        uint32_t c = pci_config_read32(b, s, f, p), t = pci_config_read32(b, s, f, (uint8_t)(p + 4));
        uint32_t n = ((c >> 16) & 0x7FF) + 1, bir = t & 7, off = t & ~7u;
        if (bir > 5) return 0;
        uint32_t lo = pci_config_read32(b, s, f, (uint8_t)(0x10 + 4 * bir));
        if (lo & 1) return 0;
        uint64_t bar = lo & ~0xFULL;
        if (((lo >> 1) & 3) == 2 && bir < 5) bar |= (uint64_t)pci_config_read32(b, s, f, (uint8_t)(0x10 + 4 * bir + 4)) << 32;
        if (!bar) return 0;
        uint64_t tab = bar + off, ini = tab & ~0xFFFULL, fin = (tab + 16ull * n + 0xFFF) & ~0xFFFULL;
        for (uint64_t a = ini; a < fin; a += 4096)
            if (vmm_map_page(mmio_va(a), a, VMM_FLAG_PRESENT | VMM_FLAG_WRITABLE | VMM_FLAG_NX | (1ULL << 3) | (1ULL << 4)) != 0) return 0;
        pci_config_write32(b, s, f, 0x04, pci_config_read32(b, s, f, 0x04) | 0x6);   /* memoria y bus master */
        pci_config_write32(b, s, f, p, c | (1u << 30) | (1u << 31));          /* activa, con todo enmascarado mientras se programa */
        volatile uint32_t *e = (volatile uint32_t *)(uintptr_t)mmio_va(tab);
        for (uint32_t i = 0; i < n; i++) { e[4 * i] = addr; e[4 * i + 1] = 0; e[4 * i + 2] = data; e[4 * i + 3] = 0; }
        pci_config_write32(b, s, f, p, (c | (1u << 31)) & ~(1u << 30));
        return 2;
    }
    p = pci_cap(b, s, f, 0x05);
    if (!p) return 0;
    uint32_t c = pci_config_read32(b, s, f, p);
    int l64 = (c >> 23) & 1;
    pci_config_write32(b, s, f, (uint8_t)(p + 4), addr);
    if (l64) pci_config_write32(b, s, f, (uint8_t)(p + 8), 0);
    uint8_t dp = (uint8_t)(p + (l64 ? 12 : 8));
    uint32_t d = pci_config_read32(b, s, f, dp);
    pci_config_write32(b, s, f, dp, (d & 0xFFFF0000u) | data);
    pci_config_write32(b, s, f, p, (c & ~(0x7u << 20)) | (1u << 16));         /* una sola, activa */
    pci_config_write32(b, s, f, 0x04, pci_config_read32(b, s, f, 0x04) | (1u << 10) | 0x4);   /* sin INTx; bus master */
    return 1;
}
