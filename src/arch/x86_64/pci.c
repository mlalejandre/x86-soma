#include "pci.h"

#define PCI_CONFIG_ADDRESS 0xCF8
#define PCI_CONFIG_DATA    0xCFC

#ifdef PCI_PRUEBA                                  /* SOMA_1642: tests/test_ahorro_pci_1642.c, contra aparatos simulados */
void outl(uint16_t port, uint32_t value); uint32_t inl(uint16_t port);
#else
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
#endif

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
#include "thread.h"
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

/* ---------------------------------------------------------------- SOMA_1642_AHORRO_A_PRUEBA */
void pci_msi_quita(uint8_t b, uint8_t s, uint8_t f)
{
    uint8_t p = pci_cap(b, s, f, 0x05); if (p) pci_config_write32(b, s, f, p, pci_config_read32(b, s, f, p) & ~(1u << 16));
    p = pci_cap(b, s, f, 0x11); if (p) pci_config_write32(b, s, f, p, pci_config_read32(b, s, f, p) & ~(1u << 31));
}
/* ASPM L1: el enlace PCIe se apaga solo cuando lleva un rato sin trafico. Cada enlace tiene dos extremos (el puerto y el aparato) y los dos tienen que decir que lo admiten. Se
 * enciende primero arriba y luego abajo, y se apaga al reves, como manda la norma. Lo que hubiera puesto el firmware se guarda y se repone */
static struct { uint8_t b, s, f, p; uint16_t era; } g_aspm[32]; static int g_aspm_n;
static uint16_t lnk_lee(int i) { return (uint16_t)pci_config_read32(g_aspm[i].b, g_aspm[i].s, g_aspm[i].f, (uint8_t)(g_aspm[i].p + 0x10)); }
static void lnk_pon(int i, uint16_t v) { uint8_t o = (uint8_t)(g_aspm[i].p + 0x10); pci_config_write32(g_aspm[i].b, g_aspm[i].s, g_aspm[i].f, o, v); }   /* la mitad alta es el estado: escribir ceros no cambia nada */
static int l1_apunta(uint8_t b, uint8_t s, uint8_t f)
{
    uint8_t p = pci_cap(b, s, f, 0x10); if (!p || g_aspm_n >= 32) return 0;
    if (!((pci_config_read32(b, s, f, (uint8_t)(p + 0x0C)) >> 11) & 1)) return 0;      /* LNKCAP: L1 */
    g_aspm[g_aspm_n].b = b; g_aspm[g_aspm_n].s = s; g_aspm[g_aspm_n].f = f; g_aspm[g_aspm_n].p = p; g_aspm_n++; g_aspm[g_aspm_n - 1].era = lnk_lee(g_aspm_n - 1);
    return 1;
}
int pci_aspm(int on)
{
    if (!on) { for (int i = g_aspm_n; i-- > 0;) lnk_pon(i, g_aspm[i].era); g_aspm_n = 0; return 0; }
    if (g_aspm_n) return g_aspm_n / 2;
    for (int s = 0; s < 32; s++) for (int f = 0; f < 8; f++) {                           /* los puertos raiz, en el bus 0 */
        if (pci_vendor_id(0, (uint8_t)s, (uint8_t)f) == 0xFFFF) { if (!f) break; continue; }
        uint32_t cab = pci_config_read32(0, (uint8_t)s, (uint8_t)f, 0x0C); if (((cab >> 16) & 0x7F) != 1) { if (!f && !((cab >> 23) & 1)) break; continue; }
        uint8_t sec = (uint8_t)(pci_config_read32(0, (uint8_t)s, (uint8_t)f, 0x18) >> 8); if (!sec || pci_vendor_id(sec, 0, 0) == 0xFFFF) continue;
        int n0 = g_aspm_n, todos = l1_apunta(0, (uint8_t)s, (uint8_t)f);
        for (int g = 0; todos && g < 8; g++) if (pci_vendor_id(sec, 0, (uint8_t)g) != 0xFFFF) { if (!l1_apunta(sec, 0, (uint8_t)g)) todos = 0; }
        if (!todos) { g_aspm_n = n0; continue; }
        for (int i = n0; i < g_aspm_n; i++) lnk_pon(i, (uint16_t)((g_aspm[i].era & ~3u) | 2u));
    }
    return g_aspm_n / 2;
}
/* un aparato que no se usa, a D3hot: lo mas dormido que puede estar sin cortarle la corriente. Al volver puede haber olvidado sus direcciones (como tras encenderlo): se le
 * reponen. Quien vaya a usarlo lo despierta antes (nvme_probe) */
static struct { int hay; uint8_t b, s, f, pm, pcie; uint16_t lnk; uint32_t cfg[16]; } g_d3;
int pci_duerme_bdf(void) { return g_d3.hay ? g_d3.b << 8 | g_d3.s << 3 | g_d3.f : -1; }
int pci_duerme(uint8_t b, uint8_t s, uint8_t f, int on)
{
    if (!on) {
        if (!g_d3.hay || g_d3.b != b || g_d3.s != s || g_d3.f != f) return 0;
        pci_config_write32(b, s, f, (uint8_t)(g_d3.pm + 4), pci_config_read32(b, s, f, (uint8_t)(g_d3.pm + 4)) & 0xFFFFu & ~0x8003u);
        thread_sleep(12);                                                   /* la norma pide 10 ms */
        for (int i = 15; i >= 4; i--) if (i < 10 || i == 15) pci_config_write32(b, s, f, (uint8_t)(i * 4), g_d3.cfg[i]);
        pci_config_write32(b, s, f, 0x0C, g_d3.cfg[3]); pci_config_write32(b, s, f, 0x04, g_d3.cfg[1] & 0xFFFFu);
        if (g_d3.pcie) pci_config_write32(b, s, f, (uint8_t)(g_d3.pcie + 0x10), g_d3.lnk);
        g_d3.hay = 0; return 0;
    }
    if (g_d3.hay) return pci_duerme_bdf() == (b << 8 | s << 3 | f) ? 1 : -1;
    uint8_t p = pci_cap(b, s, f, 0x01); if (!p) return -1;
    for (int i = 0; i < 16; i++) g_d3.cfg[i] = pci_config_read32(b, s, f, (uint8_t)(i * 4));
    g_d3.b = b; g_d3.s = s; g_d3.f = f; g_d3.pm = p; g_d3.pcie = pci_cap(b, s, f, 0x10);
    g_d3.lnk = g_d3.pcie ? (uint16_t)pci_config_read32(b, s, f, (uint8_t)(g_d3.pcie + 0x10)) : 0;
    pci_config_write32(b, s, f, 0x04, g_d3.cfg[1] & 0xFFFFu & ~4u);          /* sin accesos a memoria desde ya */
    pci_config_write32(b, s, f, (uint8_t)(p + 4), (pci_config_read32(b, s, f, (uint8_t)(p + 4)) & 0xFFFFu & ~0x8003u) | 3u);
    thread_sleep(12);
    g_d3.hay = 1;
    if ((pci_config_read32(b, s, f, (uint8_t)(p + 4)) & 3u) != 3u) { (void)pci_duerme(b, s, f, 0); return -1; }
    return 1;
}
