/* SOMA_1642_AHORRO_A_PRUEBA: la WiFi por interrupciones, con el iwl.c de verdad y una tarjeta 8265 simulada (registro de causas que se borra con unos, mascara, un aviso por flanco y
 * hasta 2 ms juntando avisos). Se mira cuanto tarda el hilo en recoger cada trama y cuantas veces se despierta: apagado, encendido, con una tarjeta que nunca avisa, con una que deja
 * de avisar y al quitarlo. */
#include <setjmp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#define IWL_PRUEBA_REG
#include "../src/arch/x86_64/iwl.c"

uint64_t tsc_ticks_per_ms = 1000000;
static uint64_t g_ms = 1000, g_fin; static jmp_buf salida;
static int fails, checks;
#define CK(c, ...) do { checks++; if (!(c)) { fails++; printf("FALLO: " __VA_ARGS__); printf("\n"); } } while (0)

/* ---- la tarjeta ---- */
static struct { uint32_t csr, mask, fh; int msi, vec, rota, linea; uint64_t junta; uint32_t llegadas; uint64_t cuando[4096]; } T;
static uint64_t peor; static uint32_t recogidas, vueltas, avisos, red_n;
static uint16_t stts[2];
static void flanco(void) { int l = (T.csr & T.mask) != 0; int sube = l && !T.linea; T.linea = l; if (sube && T.msi && !T.rota) { avisos++; iwl_irq(); } }
static uint32_t r32(uint32_t r) { return r == CSR_INT ? T.csr : r == CSR_INT_MASK ? T.mask : r == CSR_FH_INT_STATUS ? T.fh : 0; }
static void w32(uint32_t r, uint32_t v)
{
    if (r == CSR_INT) { T.csr &= ~v; flanco(); } else if (r == CSR_FH_INT_STATUS) T.fh &= ~v; else if (r == CSR_INT_MASK) { T.mask = v; flanco(); }
}
static void llega(void) { T.cuando[T.llegadas++ % 4096] = g_ms; stts[0] = (uint16_t)((stts[0] + 1) & (RXQ - 1)); if (!T.junta) T.junta = g_ms + 1 + T.llegadas % 2; }
static int modo;                                                         /* 0 solo balizas; 1 con rafagas */
static void recoge_cuenta(void)
{
    uint32_t pend = (stts[0] - rx_read) & (RXQ - 1), hasta = T.llegadas - pend;
    while (recogidas < hasta) { uint64_t d = g_ms - T.cuando[recogidas++ % 4096]; if (d > peor) peor = d; }
}
static void pasa(void)                                                   /* un ms */
{
    recoge_cuenta(); g_ms++;
    if (g_ms % 102 == 0) llega();
    if (modo && (g_ms / 500) % 3 == 1 && g_ms % 7 < 2) llega();
    if (T.junta && g_ms >= T.junta) { T.junta = 0; T.csr |= INT_FH_RX; T.fh |= 1u << 16; flanco(); }
    cn.last_tx_ms = g_ms;
    if (g_ms >= g_fin) longjmp(salida, 1);
}
void thread_sleep(uint32_t ms) { if (ms == 1500) return; vueltas++;          /* la espera del arranque */
    while (ms--) pasa(); }
void despertador_espera(struct despertador *d, uint32_t ms) { vueltas++; while (ms-- && !d->aviso) pasa(); d->aviso = 0; }
void despertador_avisa(struct despertador *d) { d->aviso = 1; }
static int activo = 1, quitada;
int apic_system_active(void) { return activo; }
int pci_msi_pon(uint8_t b, uint8_t s, uint8_t f, uint8_t v, int m) { CK(b == 2 && !s && !f && v == 71 && m == 1, "MSI de la tarjeta, vector 71"); T.msi = 1; return 1; }
void pci_msi_quita(uint8_t b, uint8_t s, uint8_t f) { CK(b == 2 && !s && !f, "el MSI de la tarjeta"); T.msi = 0; quitada++; }
static void red(void) { red_n++; } void (*volatile netif_aviso_irq)(void) = red;

/* ---- lo demas que iwl.c usa del nucleo ---- */
uint64_t timer_get_uptime_ms(void) { return g_ms; }
struct tcb *thread_create(const char *n, thread_func_t f, void *a) { (void)n; (void)f; (void)a; return 0; }
static char dicho[4096];
void kprint(const char *s) { strncat(dicho, s, sizeof dicho - strlen(dicho) - 1); } void kprint_dec(uint32_t v) { (void)v; } void kprint_hex8(uint8_t v) { (void)v; } void kprint_hex16(uint16_t v) { (void)v; }
void kprint_hex32(uint32_t v) { (void)v; } void kprint_ip(const uint8_t *p) { (void)p; }
void *acpi_sys_map_mmio(uint64_t p, uint64_t l) { (void)p; (void)l; return 0; }
int bootinfo_disabled(const char *f) { (void)f; return 0; }
int bootinfo_module(const char *n, uint64_t *s, uint64_t *l) { (void)n; (void)s; (void)l; return -1; }
uint8_t net_ip[4], net_gateway[4], net_dns[4], net_mac[6], net_netmask[4];
const struct netif_ops *netif_active(void) { return 0; }
const char *netmgr_state(void) { return "-"; }
void net_arp_flush(void) { }
int dhcp_run(int v) { (void)v; return -1; }
uint32_t pci_config_read32(uint8_t b, uint8_t s, uint8_t f, uint8_t o) { (void)b; (void)s; (void)f; (void)o; return 0xFFFFFFFFu; }
void pci_config_write32(uint8_t b, uint8_t s, uint8_t f, uint8_t o, uint32_t v) { (void)b; (void)s; (void)f; (void)o; (void)v; }
uint16_t pci_vendor_id(uint8_t b, uint8_t d, uint8_t f) { (void)b; (void)d; (void)f; return 0xFFFF; }
uint16_t pci_device_id(uint8_t b, uint8_t d, uint8_t f) { (void)b; (void)d; (void)f; return 0xFFFF; }
uintptr_t pmm_alloc_contig(size_t n) { return (uintptr_t)aligned_alloc(4096, n * 4096); }
uintptr_t pmm_alloc_frame(void) { return pmm_alloc_contig(1); }
int vmm_map_page(uint64_t v, uint64_t p, uint64_t f) { (void)v; (void)p; (void)f; return -1; }
int vfs_read(const char *p, char *b, uint32_t m) { (void)p; (void)b; (void)m; return -1; }
int vfs_write(const char *n, const char *d, uint32_t l) { (void)n; (void)d; (void)l; return 0; }

/* el hilo de verdad durante `s` segundos. Devuelve los despertares por segundo; `peor`, lo que ha esperado la trama que mas */
static uint32_t corre(uint32_t s)
{
    recoge_cuenta(); peor = 0; vueltas = avisos = 0; g_fin = g_ms + s * 1000u;
    if (!setjmp(salida)) mgr_thread(0);
    io_lock = 0; return vueltas / s;
}
int main(void)
{
    static uint8_t regs[64]; mm = regs; rb_stts = stts; av_bus = 2;
    st.dev_id = 0x24FD; st.up = 1; cn.state = W_UP; cn.configured = 1; cn.up_ms = 1; T.mask = MASCARA_RT;
    /* g_fin corta a mitad de una espera: cada tanda empieza con el hilo de nuevo */
    for (modo = 0; modo < 2; modo++) {
        uint32_t v; uint64_t e;
        v = corre(20); e = peor; CK(iwl_avisa_estado() == 0 && !avisos && v >= 110 && T.mask == MASCARA_RT, "apagado: como siempre (%u por segundo, sin tocar la mascara)", v);
        CK(iwl_avisa(1) == 1 && iwl_avisa_estado() == 2, "encendido, a prueba");
        (void)corre(5); CK(iwl_avisa_estado() == 3, "se fia");
        uint32_t v1 = corre(40);
        printf("  %s: antes %u despertares/s, ahora %u; la trama que mas espera, antes %u ms y ahora %u\n", modo ? "con rafagas" : "solo balizas", v, v1, (unsigned)e, (unsigned)peor);
        CK(iwl_avisa_estado() == 3 && v1 < (modo ? 110 : 40), "encendido: %u despertares por segundo", v1);
        CK(recogidas + 64 >= T.llegadas, "no se queda nada sin recoger");
        T.rota = 1; dicho[0] = 0; (void)corre(5);                        /* deja de avisar */
        CK(iwl_avisa_estado() == 1 && strstr(dicho, "no siempre avisa"), "deja de avisar: se vuelve a mirar, y lo dice");
        (void)corre(5); CK(peor <= 9, "y como antes (%u ms)", (unsigned)peor);
        quitada = 0; CK(iwl_avisa(0) == 0 && quitada == 1 && T.mask == MASCARA_RT && iwl_avisa_estado() == 0, "quitado: el MSI fuera y la mascara como estaba");
        (void)iwl_avisa(1); (void)corre(10); CK(iwl_avisa_estado() == 2 && peor <= 12, "una tarjeta que nunca avisa: nadie se fia, y se recoge a tiempo (%u ms)", (unsigned)peor);
        (void)iwl_avisa(0); T.rota = 0;
    }
    (void)iwl_avisa(1); (void)corre(5); (void)corre(20); CK(iwl_avisa_estado() == 3 && peor <= 12, "con avisos, ninguna trama espera mas de 12 ms (%u)", (unsigned)peor);
    av_arma = 1; T.mask = 5; stop_device(); T.mask = MASCARA_RT; iwl_irq(); CK(T.mask == MASCARA_RT, "al recargar el firmware, la interrupcion no toca la mascara");
    (void)iwl_avisa(0); activo = 0; CK(iwl_avisa(1) == -1 && !T.msi, "sin APIC, no"); activo = 1; st.up = 0; CK(iwl_avisa(1) == -1, "sin firmware, tampoco");
    printf("%s test_iwl_avisa_1642: %d comprobaciones, %d fallos\n", fails ? "FALLO" : "ok ", checks, fails);
    return fails != 0;
}
