/* SOMA_441_I219: el driver Ethernet Intel reconoce las I219 nuevas (Comet Lake 12 a Lunar Lake 21; la 8086:15F9 del Dell OptiPlex
 * 5090) y, si hay un Ethernet Intel que no conoce, lo dice con su numero. Se incluye el driver con un bus PCI de mentira.
 *   cc ... tests/test_e1000e_441.c */
#include <stdio.h>
#include <stdint.h>
#include <string.h>
static uint16_t g_ven = 0xFFFF, g_dev; static uint32_t g_clase, g_bar0;
/* 00:1F.0 el puente LPC y 00:1F.6 la tarjeta (como en el Dell) */
static int es_lpc(uint8_t b, uint8_t s, uint8_t f) { return !b && s == 31 && f == 0; }
static int es_red(uint8_t b, uint8_t s, uint8_t f) { return !b && s == 31 && f == 6; }
uint32_t pci_config_read32(uint8_t b, uint8_t s, uint8_t f, uint8_t off)
{
    if (es_lpc(b, s, f)) return off == 0 ? 0x43848086u : off == 8 ? 0x06010000u : off == 12 ? 0x00800000u : 0;   /* multifuncion */
    if (!es_red(b, s, f)) return 0xFFFFFFFFu;
    return off == 0 ? (uint32_t)g_dev << 16 | g_ven : off == 8 ? g_clase << 8 : off == 0x10 ? g_bar0 : 0;
}
void pci_config_write32(uint8_t b, uint8_t s, uint8_t f, uint8_t off, uint32_t v) { (void)b; (void)s; (void)f; (void)off; (void)v; }
uint16_t pci_vendor_id(uint8_t b, uint8_t s, uint8_t f) { return (uint16_t)pci_config_read32(b, s, f, 0); }
uint16_t pci_device_id(uint8_t b, uint8_t s, uint8_t f) { return (uint16_t)(pci_config_read32(b, s, f, 0) >> 16); }
int pci_msi_pon(uint8_t b, uint8_t s, uint8_t f, uint8_t v, int solo_msi) { (void)b; (void)s; (void)f; (void)v; (void)solo_msi; return 0; }   /* SOMA_575_AVISOS */
void netif_irq_confirma_pon(void (*f)(void)) { (void)f; }
int vmm_map_page(uint64_t v, uint64_t p, uint64_t fl) { (void)v; (void)p; (void)fl; return -1; }
uintptr_t pmm_alloc_frame(void) { return 0; }
uintptr_t pmm_alloc_contig(uint64_t n) { (void)n; return 0; }
uint64_t timer_get_uptime_ms(void) { static uint64_t t; return t += 1; }
int bootinfo_disabled(const char *n) { (void)n; return 0; }
void kprint(const char *s) { (void)s; }
void kprint_hex16(uint16_t v) { (void)v; }
void kprint_hex32(uint32_t v) { (void)v; }
void kprint_dec(uint32_t v) { (void)v; }
#include "../src/drivers/e1000e.c"

static int fails, checks;
#define CK(c, m) do { checks++; if (!(c)) { fails++; printf("FALLO %d: %s\n", __LINE__, m); } } while (0)
static const char *prueba(uint16_t ven, uint16_t dev, uint32_t clase, uint32_t bar0) { g_ven = ven; g_dev = dev; g_clase = clase; g_bar0 = bar0; ok = 0; why = "no iniciada"; e_init(); return why; }
int main(void)
{
    static const uint16_t NUEVAS[] = { 0x0D53, 0x0D55, 0x15FB, 0x15FC, 0x15F9, 0x15FA, 0x15F4, 0x15F5, 0x1A1E, 0x1A1F, 0x1A1C, 0x1A1D, 0x550C, 0x550D,
                                       0x0DC7, 0x0DC8, 0x0DC5, 0x0DC6, 0x550A, 0x550B, 0x550E, 0x550F, 0x5510, 0x5511 };
    for (unsigned i = 0; i < sizeof NUEVAS / sizeof NUEVAS[0]; i++) { int p = 0; char m[64]; snprintf(m, sizeof m, "8086:%04X, I219 del chipset", NUEVAS[i]); CK(known(NUEVAS[i], &p) && p == 1, m); }
    { int p = 0; CK(known(0x15D7, &p) && p == 1 && known(0x10D3, &p) && p == 0 && e1000e_pci_known(0x15F9) && !e1000e_pci_known(0x1533), "las de antes siguen igual; la I210 (1533) no es de esta familia"); }
    /* el Dell OptiPlex 5090: se acepta y pasa a mirar su BAR0 (aqui de E/S a proposito, para parar ahi) */
    CK(!strcmp(prueba(0x8086, 0x15F9, 0x020000, 0x3001), "BAR0 no es de memoria") && dev_id == 0x15F9 && pch == 1, "la 8086:15F9 se reconoce (I219-LM de Tiger Lake)");
    CK(!strcmp(prueba(0x8086, 0x15F9, 0x020000, 0xF0000000u), "no se pudo proyectar el MMIO"), "y sigue arrancandola");
    /* un Ethernet Intel que no conoce: lo dice con su numero */
    CK(!strcmp(prueba(0x8086, 0x125C, 0x020000, 0xF0000000u), "hay un Ethernet Intel 8086:125C que este driver aun no conoce (mandalo en el informe)"), "un Ethernet Intel desconocido, con su numero");
    CK(!strcmp(prueba(0x8086, 0x125C, 0x028000, 0xF0000000u), "no hay tarjeta Intel e1000/e1000e"), "un WiFi Intel no es un Ethernet");
    CK(!strcmp(prueba(0x10EC, 0x8168, 0x020000, 0xF0000000u), "no hay tarjeta Intel e1000/e1000e"), "un Realtek no es de este driver");
    printf("test_e1000e_441: %d comprobaciones, %d fallos\n", checks, fails);
    return fails != 0;
}
