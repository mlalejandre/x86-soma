/* SOMA_443_I219_RESCATE: la I219 del Dell OptiPlex 5090 recibia pero no enviaba (TDH quieto en 0). Lo que faltaba de Linux:
 * TCTL sobre su valor de fabrica (con RTLC), las dos colas iguales, GCR con snoop, PBA de 26 KiB, KABGTXD tras el reinicio, la
 * latencia LTR con el enlace, los descriptores y tramas llevados a memoria (clflush), un hueco libre en el anillo; y si aun asi
 * la transmision no avanza, dos rescates: montarla de nuevo y reiniciar MAC y PHY a la vez. Bus PCI de mentira y MMIO en memoria.
 *   cc ... tests/test_e1000e_443.c */
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <stdlib.h>
static uint16_t g_ven = 0xFFFF, g_dev; static uint32_t g_clase, g_bar0, g_bar1;
static int es_lpc(uint8_t b, uint8_t s, uint8_t f) { return !b && s == 31 && f == 0; }
static int es_red(uint8_t b, uint8_t s, uint8_t f) { return !b && s == 31 && f == 6; }
uint32_t pci_config_read32(uint8_t b, uint8_t s, uint8_t f, uint8_t off)
{
    if (es_lpc(b, s, f)) return off == 0 ? 0x43848086u : off == 8 ? 0x06010000u : off == 12 ? 0x00800000u : 0;
    if (!es_red(b, s, f)) return 0xFFFFFFFFu;
    if (off == 0xA8) return 0x10031003u;                            /* LTR maximo de la plataforma: 3 x 2^20 ns */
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
uint64_t timer_get_uptime_ms(void) { static uint64_t t = 1000; return t += 1; }
int bootinfo_disabled(const char *n) { (void)n; return 0; }
static char g_log[4096]; static size_t g_nlog;
void kprint(const char *s) { while (*s && g_nlog + 1 < sizeof g_log) g_log[g_nlog++] = *s++; g_log[g_nlog] = 0; }
void kprint_hex16(uint16_t v) { (void)v; }
void kprint_hex32(uint32_t v) { (void)v; }
void kprint_dec(uint32_t v) { (void)v; }
#define MMIO_DIRECTO (1ULL << 62)   /* SOMA_1640: sus registros estan en memoria del anfitrion */
#include "../src/drivers/e1000e.c"

static int fails, checks;
#define CK(c, m) do { checks++; if (!(c)) { fails++; printf("FALLO %d: %s\n", __LINE__, m); } } while (0)
static uint8_t *mmio;
static uint32_t R(uint32_t r) { return *(volatile uint32_t *)(mm + r); }
static void W(uint32_t r, uint32_t v) { *(volatile uint32_t *)(mmio + r) = v; }
static void arranca(void)
{
    if (!mmio) mmio = aligned_alloc(4096, 0x20000);
    memset(mmio, 0, 0x20000);
    W(R_STATUS, 0x00080483u); W(R_EECD, 1u << 9); W(R_FWSM, 0x0000C24Cu);   /* como el Dell: enlace a 1000, ME, PHY reiniciable */
    W(R_RAL0, 0x33221100u); W(R_RAH0, 0x80005544u);
    W(R_GCR, 0x0040002Bu);                                        /* el firmware dejo lecturas "no snoop" (bits 0, 1, 3, 5) */
    W(R_TDFHS, 0x1234u);
    uint64_t a = (uint64_t)(uintptr_t)mmio;
    g_ven = 0x8086; g_dev = 0x15F9; g_clase = 0x020000; g_bar0 = (uint32_t)a | 4u; g_bar1 = (uint32_t)(a >> 32);
    ok = 0; why = "no iniciada"; fase_rescate = 0; rescates = 0; sin_salida_dicho = 0; tx_atasco_dicho = 0; st_tx = st_txerr = 0; g_nlog = 0; g_log[0] = 0;
    e_init();
}
int main(void)
{
    uint8_t fr[60]; memset(fr, 0xFF, sizeof fr);
    arranca();
    CK(ok && pch, "la I219 arranca");
    CK((R(R_GCR) & 0x3Fu) == 0 && (R(R_GCR) & 0xFFFFFFC0u) == 0xFFFFFFC0u, "GCR: todo con snoop, como e1000e_set_pcie_no_snoop de Linux");
    CK(R(R_PBA) == 26, "PBA: 26 KiB para recibir");
    CK((R(R_KABGTXD) & 0x00050000u) == 0x00050000u, "KABGTXD.BGSQLBIAS tras el reinicio");
    CK(R(R_TXDCTL1) == R(R_TXDCTL0), "las dos colas de transmision igual");
    CK((R(R_TCTL) & ((1u << 1) | (1u << 3) | (1u << 24))) == ((1u << 1) | (1u << 3) | (1u << 24)) && ((R(R_TCTL) >> 4) & 0xFF) == 0x0F && ((R(R_TCTL) >> 12) & 0x3FF) == 0x3F,
       "TCTL: EN, PSP, RTLC, umbral 15 y distancia 63");
    ini_tctl = 0xA503F0F8u;                                        /* lo que deja el reinicio en una I219 */
    CK((tctl_valor() & 0xFFC00000u) == (0xA503F0F8u & 0xFFC00000u) && (tctl_valor() & 0x01000002u) == 0x01000002u, "TCTL conserva lo de fabrica (MULR, RRTHRESH, reservados)");
    CK(!(R(R_STATUS) & (1u << 10)), "PHYRA borrado tras el reinicio");
    /* la latencia (LTR): a 1000 Mbit/s, (26 KiB - 2 tramas) * 8 bits = 188640 ns -> escala 2 (1024 ns), valor 185 */
    CK(e_link() == 1 && ltr_valor == (0xC0008000u | 0x8B9u | (0x8B9u << 16)), "LTR con enlace a 1000 Mbit/s: 185 x 1024 ns, snoop y no snoop");
    W(R_STATUS, 0x00080481u); CK(e_link() == 0 && ltr_valor == 0x40000000u, "sin enlace: LTR sin peticion");
    W(R_STATUS, 0x00080483u); (void)e_link();
    /* la transmision: un hueco siempre libre */
    for (int k = 0; k < NTX - 1; k++) CK(e_send(fr, sizeof fr) == 0, "cabe");
    CK(st_tx == NTX - 1 && R(R_TDT) == NTX - 1 && fase_rescate == 0, "31 tramas en vuelo y TDT no alcanza a TDH");
    /* la tarjeta las envia (DD): dejan de estar en vuelo */
    for (int k = 0; k < NTX; k++) tx[k].status |= 1;
    CK(e_send(fr, sizeof fr) == 0 && tx_sucio == NTX - 1 && fase_rescate == 0, "las enviadas se liberan, sin rescates");
    tx[NTX - 1].status |= 1;
    /* atasco: el descriptor no sale en 200 ms con el enlace arriba -> rescate 1 (montarla de nuevo) */
    arranca();
    CK(e_send(fr, sizeof fr) == 0 && R(R_TDT) == 1, "una trama");
    t_tx[0] -= 1000;
    CK(e_send(fr, sizeof fr) == 0 && fase_rescate == 1 && rescates == 1 && tx_atasco_dicho == 1 && R(R_TDT) == 1 && tx_sucio == 0,
       "rescate 1: el anillo de nuevo, y la trama sale en el primer hueco");
    CK(strstr(g_log, "la transmision no avanza") && strstr(g_log, "rescate 1"), "lo dice en dmesg");
    CK((R(R_TCTL) & 2u) && R(R_TDLEN) == NTX * 16, "TCTL encendido y el anillo en su sitio");
    /* sigue atascada -> rescate 2: reinicio de MAC y PHY, y todo programado otra vez */
    W(R_RDT, 0); rx_next = 5; t_tx[0] -= 1000;
    CK(e_send(fr, sizeof fr) == 0 && fase_rescate == 2 && rescates == 2 && R(R_RDT) == NRX - 1 && rx_next == 0 && R(R_TDT) == 1,
       "rescate 2: reinicio completo, recepcion y transmision de nuevo");
    CK(strstr(g_log, "rescate 2") && !(R(R_CTRL) & CTRL_PHY_RST) && (R(R_CTRL) & CTRL_SLU), "el PHY_RST no se queda puesto y el enlace se pide");
    CK(reiniciando == 0, "la recepcion vuelve a sondearse");
    /* y si tampoco: se dice una vez y se sigue (sin bucles) */
    t_tx[0] -= 1000;
    CK(e_send(fr, sizeof fr) == 0 && sin_salida_dicho == 1 && rescates == 2 && strstr(g_log, "sigue sin avanzar"), "tras los dos rescates, solo se cuenta");
    /* sin enlace no es un atasco */
    arranca(); W(R_STATUS, 0x00080481u);
    e_send(fr, sizeof fr); t_tx[0] -= 1000;
    CK(e_send(fr, sizeof fr) == 0 && fase_rescate == 0, "sin enlace, lo que espera no se rescata");
    W(R_STATUS, 0x00080483u);
    CK(e_send(fr, sizeof fr) == 0 && fase_rescate == 0, "y al volver el enlace se cuentan 200 ms desde entonces");
    /* en el informe */
    printf("test_e1000e_443: %d comprobaciones, %d fallos\n", checks, fails);
    return fails != 0;
}
