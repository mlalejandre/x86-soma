/* SOMA_442_I219_TX: el arranque de las I219 deja la transmision como Linux (e1000_initialize_hw_bits_ich8lan, e1000_init_hw_ich8lan,
 * e1000_configure_tx y e1000_flush_desc_rings): los bits obligatorios de TXDCTL y CTRL_EXT, TARC0 con 2 peticiones (la errata
 * de SPT/KBL; antes se ponian 3), escritura de descriptores de uno en uno, DRV_LOAD, sin el filtro NFS, ECC, y si el
 * firmware dejo la DMA a medias, los anillos se vacian. El driver, incluido, con un bus PCI de mentira y el MMIO en memoria.
 *   cc ... tests/test_e1000e_442.c */
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <stdlib.h>
static uint16_t g_ven = 0xFFFF, g_dev; static uint32_t g_clase, g_bar0, g_bar1; static int g_anillo;
/* 00:1F.0 el puente LPC y 00:1F.6 la tarjeta (como en el Dell) */
static int es_lpc(uint8_t b, uint8_t s, uint8_t f) { return !b && s == 31 && f == 0; }
static int es_red(uint8_t b, uint8_t s, uint8_t f) { return !b && s == 31 && f == 6; }
uint32_t pci_config_read32(uint8_t b, uint8_t s, uint8_t f, uint8_t off)
{
    if (es_lpc(b, s, f)) return off == 0 ? 0x43848086u : off == 8 ? 0x06010000u : off == 12 ? 0x00800000u : 0;   /* multifuncion */
    if (!es_red(b, s, f)) return 0xFFFFFFFFu;
    if (off == 0xE4) return g_anillo ? (g_anillo--, 0x100u) : 0;     /* PCICFG_DESC_RING_STATUS: pide vaciar las primeras veces */
    return off == 0 ? (uint32_t)g_dev << 16 | g_ven : off == 8 ? g_clase << 8 : off == 0x10 ? g_bar0 : off == 0x14 ? g_bar1 : 0;
}
void pci_config_write32(uint8_t b, uint8_t s, uint8_t f, uint8_t off, uint32_t v) { (void)b; (void)s; (void)f; (void)off; (void)v; }
uint16_t pci_vendor_id(uint8_t b, uint8_t s, uint8_t f) { return (uint16_t)pci_config_read32(b, s, f, 0); }
uint16_t pci_device_id(uint8_t b, uint8_t s, uint8_t f) { return (uint16_t)(pci_config_read32(b, s, f, 0) >> 16); }
int pci_msi_pon(uint8_t b, uint8_t s, uint8_t f, uint8_t v, int solo_msi) { (void)b; (void)s; (void)f; (void)v; (void)solo_msi; return 0; }   /* SOMA_575_AVISOS */
void netif_irq_confirma_pon(void (*f)(void)) { (void)f; }
int vmm_map_page(uint64_t v, uint64_t p, uint64_t fl) { (void)v; (void)p; (void)fl; return 0; }
uintptr_t pmm_alloc_frame(void) { return (uintptr_t)aligned_alloc(4096, 4096); }
uintptr_t pmm_alloc_contig(uint64_t n) { return (uintptr_t)aligned_alloc(4096, n * 4096); }
uint64_t timer_get_uptime_ms(void) { static uint64_t t; return t += 1; }
int bootinfo_disabled(const char *n) { (void)n; return 0; }
void kprint(const char *s) { (void)s; }
void kprint_hex16(uint16_t v) { (void)v; }
void kprint_hex32(uint32_t v) { (void)v; }
void kprint_dec(uint32_t v) { (void)v; }
#define MMIO_DIRECTO (1ULL << 62)   /* SOMA_1640: sus registros estan en memoria del anfitrion */
#include "../src/drivers/e1000e.c"

static int fails, checks;
#define CK(c, m) do { checks++; if (!(c)) { fails++; printf("FALLO %d: %s\n", __LINE__, m); } } while (0)
static uint32_t R(uint32_t r) { return *(volatile uint32_t *)(mm + r); }
static void arranca(int anillo, uint32_t tarc0, uint32_t txdctl)
{
    static uint8_t *mmio; if (!mmio) mmio = aligned_alloc(4096, 0x20000); memset(mmio, 0, 0x20000);
    *(uint32_t *)(mmio + R_STATUS) = 0x80080483u;                 /* LAN_INIT_DONE y enlace */
    *(uint32_t *)(mmio + R_EECD) = 1u << 9;
    *(uint32_t *)(mmio + R_RAL0) = 0x33221100u; *(uint32_t *)(mmio + R_RAH0) = 0x80005544u;
    *(uint32_t *)(mmio + R_TARC0) = tarc0; *(uint32_t *)(mmio + R_TXDCTL0) = txdctl;
    uint64_t a = (uint64_t)(uintptr_t)mmio;
    g_ven = 0x8086; g_dev = 0x15F9; g_clase = 0x020000; g_bar0 = (uint32_t)a | 4u; g_bar1 = (uint32_t)(a >> 32); g_anillo = anillo;
    ok = 0; vaciado = 0; why = "no iniciada"; e_init();
}
int main(void)
{
    arranca(0, 0x30000000u, 0x00010000u);                         /* como lo dejaria el arranque anterior: 3 peticiones */
    CK(ok && !strcmp(why, "operativa") && pch == 1, "la I219 de Tiger Lake arranca");
    uint32_t t0 = R(R_TARC0), td = R(R_TXDCTL0), ce = R(R_CTRL_EXT);
    CK((t0 & 0x30000000u) == 0x20000000u, "TARC0: 2 peticiones pendientes (la errata de SPT/KBL), no 3");
    CK((t0 & ((1u << 23) | (1u << 24) | (1u << 26) | (1u << 27))) == ((1u << 23) | (1u << 24) | (1u << 26) | (1u << 27)), "TARC0: los bits 23, 24, 26 y 27");
    CK((td & (1u << 22)) && (R(R_TXDCTL1) & (1u << 22)), "TXDCTL: el bit 22 obligatorio en las dos colas");
    CK((td & 0x003F0000u) == 0x00010000u && (td & (1u << 24)) && (td & 0x3Fu) == 0x1Fu, "TXDCTL: descriptores escritos de uno en uno, prefetch 31");
    CK((ce & (1u << 22)) && (ce & (1u << 28)) && (ce & 0x00100000u), "CTRL_EXT: bit 22, DRV_LOAD y PHYPDEN");
    CK((R(R_TARC1) & ((1u << 24) | (1u << 26) | (1u << 30) | (1u << 28))) == ((1u << 24) | (1u << 26) | (1u << 30) | (1u << 28)), "TARC1 (sin MULR: con el bit 28)");
    CK((R(R_RFCTL) & 0xC0u) == 0xC0u && (R(R_PBECCSTS) & (1u << 16)) && (R(R_CTRL) & (1u << 19)), "sin el filtro NFS, ECC y MEHE");
    CK((R(R_IOSFPC) & 0x00010000u) && (R(R_TCTL) & 2u) && (R(R_RCTL) & 2u) && R(R_TDLEN) == NTX * 16 && !R(R_TDT), "IOSFPC, transmision y recepcion encendidas, el anillo propio");
    CK(R(R_FEXTNVM11) & 0x00002000u, "FEXTNVM11: sin el arreglo MULR");
    CK(vaciado == 0, "sin DMA a medias, no se vacia nada");
    arranca(1, 0, 0);
    CK(ok && vaciado == 1 && estado_anillo == 0x100u, "la DMA a medias: se vacia la transmision (con una trama de relleno)");
    CK(!R(R_TDT) && R(R_TDLEN) == NTX * 16, "y despues el anillo vuelve a empezar");
    arranca(2, 0, 0);
    CK(ok && vaciado == 2 && (R(R_RXDCTL0) & 0x3FFFu) == (0x1Fu | (1u << 8)) && (R(R_RXDCTL0) & (1u << 24)), "si sigue atascada, tambien la recepcion");
    /* la transmision que no avanza lo dice una vez en dmesg (aqui, el hardware de mentira no la hace avanzar) */
    /* (SOMA_443_I219_RESCATE: el anillo deja siempre un hueco, y el atasco se rescata: ver test_e1000e_443) */
    { uint8_t fr[60]; memset(fr, 0xFF, sizeof fr); arranca(0, 0, 0); for (int k = 0; k < NTX - 1; k++) e_send(fr, sizeof fr);
      CK(st_tx == NTX - 1 && !st_txerr && R(R_TDT) == NTX - 1, "31 tramas llenan el anillo (uno siempre libre)"); }
    printf("test_e1000e_442: %d comprobaciones, %d fallos\n", checks, fails);
    return fails != 0;
}
