/* SOMA_447_WIFI_HT: el camino de recepcion de la WiFi Intel 8265 de verdad (src/arch/x86_64/iwl.c entero, sin la tarjeta): las
 * tramas entran como las entrega el firmware (REPLY_RX_MPDU) y se mira lo que llega a la pila IP.
 *   - balizas con HT/VHT/WMM: la lista de redes guarda lo que anuncia cada AP
 *   - el contador de repeticion (PN) es por TID: tramas buenas de dos TID no se pisan; una repetida se tira
 *   - con Block Ack, las tramas de un A-MPDU desordenadas salen en orden y pasan la comprobacion del PN
 *   - Block Ack Request (trama de control de 20 bytes) y espera agotada
 *   - A-MSDU (tambien de 3800 bytes) y el A-MSDU inyectado
 *   - ADDBA y DELBA del AP
 *   - la velocidad de lo recibido (RX_PHY)
 *     cc -w ... tests/test_iwl_rx_447.c src/drivers/wifi_ht.c src/core/ccmp.c src/core/crypto.c src/core/wpa.c src/core/iwl_fw.c src/net/dhcp_proto.c */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include "../src/arch/x86_64/iwl.c"

/* ---- lo que iwl.c usa del resto del nucleo ---- */
uint64_t tsc_ticks_per_ms = 1000000;
static uint64_t g_ms = 5000;
uint64_t timer_get_uptime_ms(void) { return g_ms; }
void thread_sleep(uint32_t ms) { g_ms += ms; }
struct tcb *thread_create(const char *n, thread_func_t f, void *a) { (void)n; (void)f; (void)a; return 0; }
void kprint(const char *s) { (void)s; } void kprint_dec(uint32_t v) { (void)v; } void kprint_hex8(uint8_t v) { (void)v; } void kprint_hex16(uint16_t v) { (void)v; }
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

/* SOMA_1642_AHORRO_A_PRUEBA (su prueba, test_iwl_avisa_1642) */
void despertador_espera(struct despertador *d, uint32_t ms) { (void)d; g_ms += ms; } void despertador_avisa(struct despertador *d) { (void)d; }
int apic_system_active(void) { return 0; } int pci_msi_pon(uint8_t b, uint8_t s, uint8_t f, uint8_t v, int m) { (void)b; (void)s; (void)f; (void)v; (void)m; return 0; }
void pci_msi_quita(uint8_t b, uint8_t s, uint8_t f) { (void)b; (void)s; (void)f; } void (*volatile netif_aviso_irq)(void);

static int fails, checks;
#define CK(c, ...) do { checks++; if (!(c)) { fails++; printf("FALLO: " __VA_ARGS__); printf("\n"); } } while (0)
static const uint8_t ME[6] = { 0x02, 0x11, 0x22, 0x33, 0x44, 0x55 }, AP[6] = { 0x02, 0xAA, 0xBB, 0xCC, 0xDD, 0x01 }, SRC[6] = { 0x02, 0x99, 0, 0, 0, 7 };
static uint8_t pkt[8192];
static void entra(const uint8_t *f, uint32_t n, uint32_t stat)       /* REPLY_RX_MPDU: largo, reservado, la trama, estado */
{
    pkt[0] = (uint8_t)n; pkt[1] = (uint8_t)(n >> 8); pkt[2] = pkt[3] = 0;
    memcpy(pkt + 4, f, n); memcpy(pkt + 4 + n, &stat, 4);
    rx_mpdu(pkt, 4 + n + 4);
}
#define HW_OK (0x200u | 0x40u | 3u)
/* trama de datos QoS cifrada (la tarjeta ya la descifro: cabecera CCMP y MIC siguen ahi). Cuerpo: LLC + IPv4 + marca */
static uint32_t qos(uint8_t *f, int tid, uint16_t seq, uint64_t pn, uint32_t marca, int amsdu, const uint8_t *body, uint32_t bl)
{
    uint32_t n = 0;
    f[n++] = 0x88; f[n++] = 0x02 | 0x40; f[n++] = 0; f[n++] = 0;
    memcpy(f + n, ME, 6); n += 6; memcpy(f + n, AP, 6); n += 6; memcpy(f + n, SRC, 6); n += 6;
    f[n++] = (uint8_t)(seq << 4); f[n++] = (uint8_t)(seq >> 4);
    f[n++] = (uint8_t)(tid | (amsdu ? 0x80 : 0)); f[n++] = 0;
    f[n++] = (uint8_t)pn; f[n++] = (uint8_t)(pn >> 8); f[n++] = 0; f[n++] = 0x20; f[n++] = (uint8_t)(pn >> 16); f[n++] = (uint8_t)(pn >> 24); f[n++] = (uint8_t)(pn >> 32); f[n++] = (uint8_t)(pn >> 40);
    if (body) { memcpy(f + n, body, bl); n += bl; }
    else {
        const uint8_t llc[8] = { 0xAA, 0xAA, 0x03, 0, 0, 0, 0x08, 0x00 }; memcpy(f + n, llc, 8); n += 8;
        memset(f + n, 0, 28); f[n] = 0x45; memcpy(f + n + 20, &marca, 4); n += 28;
    }
    memset(f + n, 0xEE, 8); n += 8;                                      /* MIC */
    return n;
}
static int sale(uint32_t *marca, uint8_t *da)                          /* lo siguiente que recogeria la pila */
{
    if (rxq_tail == rxq_head) return 0;
    uint8_t *b = rxq_buf[rxq_tail % rxq_cap]; uint16_t n = rxq_len[rxq_tail % rxq_cap]; rxq_tail++;
    if (da) memcpy(da, b, 6);
    if (marca) { *marca = 0; if (n >= 14 + 24) memcpy(marca, b + 14 + 20, 4); }
    return n;
}
static int cuantas(void) { return (int)(rxq_head - rxq_tail); }
static void vacia(void) { while (sale(0, 0)) { } }

static void t_baliza(void)
{
    uint8_t f[300]; uint32_t n = 0;
    f[n++] = 0x80; f[n++] = 0; f[n++] = 0; f[n++] = 0; memset(f + n, 0xFF, 6); n += 6; memcpy(f + n, AP, 6); n += 6; memcpy(f + n, AP, 6); n += 6; f[n++] = 0; f[n++] = 0;
    memset(f + n, 0, 8); n += 8; f[n++] = 100; f[n++] = 0; f[n++] = 0x11; f[n++] = 0x04;
    const uint8_t ies[] = { 0, 4, 'c', 'a', 's', 'a', 1, 4, 0x8C, 0x12, 0x98, 0x24, 3, 1, 36,
        45, 26, 0xEF, 0x09, 0x17, 0xFF, 0xFF, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
        61, 22, 36, 0x05, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
        191, 12, 0xB2, 0x01, 0x80, 0x33, 0xFA, 0xFF, 0, 0, 0xFA, 0xFF, 0, 0,
        192, 5, 1, 42, 0, 0, 0,
        221, 7, 0x00, 0x50, 0xF2, 2, 0, 1, 0 };
    memcpy(f + n, ies, sizeof ies); n += sizeof ies;
    last_phy_chan = 36;
    entra(f, n, 3);
    CK(nbss == 1 && bss[0].chan == 36 && bss[0].ht.ht && bss[0].ht.vht && bss[0].ht.wmm && bss[0].ht.vht_seg0 == 42, "la red guarda HT, VHT y WMM del AP");
    struct wifi_ht_link l; wifi_ht_negotiate(&bss[0].ht, 36, 1, 2, 1, &l);
    CK(l.vht && l.width == WHT_W80 && l.nss == 2, "y con eso SOMA se asociaria en 802.11ac a 80 MHz con 2 flujos");
}

/* SOMA_1115_BANDA: entre los puntos de una misma red, el que promete mas; el que falla, detras; y lo de antes si se pide */
static void punto(int i, const char *ssid, int chan, int rssi, int sec)
{
    struct wifi_ap_ht h = bss[63].ht; struct iwl_bss *b = &bss[i]; memset(b, 0, sizeof *b); snprintf(b->ssid, 33, "%s", ssid); b->bssid[0] = (uint8_t)(0x10 + i); b->bssid[5] = (uint8_t)i;
    b->chan = (uint8_t)chan; b->rssi = (int8_t)rssi; b->sec = (uint8_t)sec; b->group = 4; b->ht = h; if (chan <= 14) { b->ht.vht = 0; b->ht.vht_width = 0; } else b->ht.vht_seg0 = (uint8_t)(chan + 6);
}
static const char *orden(const char *ssid, int espera, int max)
{
    static char o[40]; const struct iwl_bss *c[8]; int n = candidatos(ssid, espera, c, max); o[0] = 0;
    for (int i = 0; i < n; i++) snprintf(o + strlen(o), sizeof o - strlen(o), "%d ", c[i]->chan);
    return o;
}
static void t_banda(void)
{
    struct iwl_bss antes = bss[0]; int na = nbss; bss[63].ht = antes.ht; fw.phy_sku = 3u << 20; ht_loaded = 1; banda_leida = 1;
    punto(0, "casa", 6, -55, SEC_WPA2_PSK); punto(1, "casa", 36, -66, SEC_WPA2_PSK); punto(2, "otra", 44, -40, SEC_WPA2_PSK); punto(3, "casa", 100, -50, SEC_WPA2_PSK); punto(4, "casa", 1, -45, SEC_WPA3_SAE); nbss = 5;
#define ORD(x, que) CK(!strcmp(orden("casa", 1, 4), x), que ": %s", orden("casa", 1, 4))
    /* SOMA_1135_RADAR: el del T480s: 2,4 a -65 (32) y el 116 a -62 (234, cuenta 117); y sin tanta ventaja, el que no tiene radar */
    ORD("100 36 6 ", "SOMA_1135: el de radar, primero si da mas del doble; ni otra red ni solo WPA3");
    bss[3].rssi = -62; ORD("36 100 6 ", "SOMA_1135: si no llega al doble, antes el que no tiene radar, pero delante de 2,4");
    bss[0].rssi = -65; bss[1].rssi = -128; bss[3].chan = 116; ORD("116 6 36 ", "SOMA_1135: la red del informe del 26-12 va por el 116"); banda = BANDA_SENAL; ORD("6 36 116 ", "SOMA_1135: con wifi banda senal, el de radar el ultimo"); banda = BANDA_AUTO;
    castiga(bss[3].bssid, g_ms); ORD("6 36 116 ", "SOMA_1135: si el de radar falla, a 2,4"); g_ms += 600001; bss[0].rssi = -55; bss[1].rssi = -66; bss[3].chan = 100; bss[3].rssi = -81;
    ORD("36 6 100 ", "5 GHz antes que 2,4 aunque se oiga menos; con todos, del mas rapido al menos");
    CK(!strcmp(orden("casa", 1, 2), "36 6 "), "si no caben todos, los mejores");
    bss[1].rssi = -79; ORD("6 36 100 ", "con el de 5 GHz lejos, el de 2,4");
    bss[1].rssi = -66; banda = BANDA_SENAL; ORD("6 36 100 ", "wifi banda senal: como antes"); banda = BANDA_2; ORD("6 36 100 ", "wifi banda 2");
    banda = BANDA_5; bss[1].rssi = -78; ORD("36 6 100 ", "wifi banda 5"); banda = BANDA_AUTO; bss[1].rssi = -66;
    castiga(bss[1].bssid, g_ms); ORD("6 100 36 ", "uno que ha fallado va detras, pero sigue ahi"); castiga(bss[0].bssid, g_ms); ORD("100 36 6 ", "si han fallado los dos, el tercero, y luego otra vez el mejor");
    g_ms += 600001; ORD("36 6 100 ", "a los diez minutos se olvida");
    for (int i = 0; i < 20; i++) { uint8_t b[6] = { 9, 9, 9, 9, 9, (uint8_t)i }; castiga(b, g_ms); } ORD("36 6 100 ", "muchos castigos no se salen de la lista");
    bss[3].sec = SEC_OPEN; ORD("36 6 ", "con clave guardada, nunca uno abierto"); punto(5, "casa", 11, -128, SEC_WPA2_PSK); nbss = 6; ORD("36 6 11 ", "sin medida de senal, detras");
    memcpy(cn.ssid, "casa", 5); uint8_t yo[6]; memcpy(yo, cn.bssid, 6); memcpy(cn.bssid, bss[0].bssid, 6); cn.chan = 6; char t[600]; t[0] = 0; punto(2, "casa_5G", 44, -60, SEC_WPA2_PSK); memcpy(bss[2].bssid, bss[0].bssid, 5);
    uint32_t n = otros_puntos(t, 0, sizeof t); CK(n == strlen(t) && strstr(t, "canal 36 (5 GHz) a -66 dBm, esperables 175 Mbit/s;") && strstr(t, "canal 44") && strstr(t, "con otro nombre: casa_5G"), "el informe dice los otros puntos: %s", t);
    for (uint32_t c = 1; c < 400; c += 7) { char q[420]; memset(q, 'x', sizeof q); q[0] = 0; n = otros_puntos(q, 0, c); CK(n < c && q[n] == 0 && q[c] == 'x', "no se sale de %u", c); }
    memcpy(cn.bssid, yo, 6); bss[0] = antes; nbss = na; fw.phy_sku = 0;
}

/* SOMA_1063_OBS_WIFI: cada baliza, con la intensidad de cada antena, al anillo del Observatorio (y solo si esta escuchando) */
static void fisica(int a, int b, int canal)
{
    uint8_t p[64]; memset(p, 0, sizeof p); p[22] = (uint8_t)canal;
    uint32_t w = (uint32_t)(a ? -a : 0) | (uint32_t)(b ? -b : 0) << 8; memcpy(p + 28, &w, 4);
    rx_phy(p, sizeof p);
}
static uint32_t baliza(uint8_t *f, uint8_t ult, const char *ssid)
{
    uint32_t n = 0; uint8_t l = (uint8_t)strlen(ssid);
    f[n++] = 0x80; f[n++] = 0; f[n++] = 0; f[n++] = 0; memset(f + n, 0xFF, 6); n += 6; memcpy(f + n, AP, 6); f[n + 5] = ult; n += 6; memcpy(f + n, AP, 6); f[n + 5] = ult; n += 6; f[n++] = 0; f[n++] = 0;
    memset(f + n, 0, 8); n += 8; f[n++] = 100; f[n++] = 0; f[n++] = 0x01; f[n++] = 0x04;
    f[n++] = 0; f[n++] = l; memcpy(f + n, ssid, l); n += l; f[n++] = 1; f[n++] = 1; f[n++] = 0x82;
    return n;
}
/* SOMA_1135_RADAR: el router avisa de que se va a otro canal */
static void t_salto(void)
{
    uint8_t f[300]; const uint32_t n = baliza(f, 1, "casa"); const uint8_t c0 = cn.chan; cn.chan = 116; cn.lost = 0;
    entra(f, n, 3); CK(!cn.lost && cn.have_bcn, "una baliza corriente no corta nada");
    memcpy(f + n, (uint8_t[]){ 37, 3, 1, 116, 5 }, 5); entra(f, n + 5, 3); CK(!cn.lost, "un aviso para el mismo canal, tampoco");
    f[n + 3] = 36; f[n + 1] = 9; entra(f, n + 5, 3); CK(!cn.lost, "un aviso cortado no se lee"); f[n + 1] = 3;
    uint8_t g[300]; memcpy(g, f, n + 5); g[15] = 9; entra(g, n + 5, 3); CK(!cn.lost, "ni el de otro router");
    entra(f, n + 5, 3); CK(cn.lost && strstr(cn.why, "cambia de canal"), "el aviso del nuestro: se suelta y se busca"); cn.lost = 0;
    memcpy(f + n, (uint8_t[]){ 60, 4, 1, 115, 36, 5 }, 6); entra(f, n + 6, 3); CK(cn.lost, "y con el aviso largo"); cn.lost = 0; cn.chan = c0; cn.why = "";
}
static void t_observatorio(void)
{
    uint8_t f[300]; struct obs_wifi_ev e; struct obs_wifi_estado es; uint32_t n = baliza(f, 0x21, "vecina");
    fisica(-50, -60, 6); entra(f, n, 3); CK(!iwl_obs_lee(&e), "sin Observatorio no se guarda nada");
    iwl_obs_pon(1, 0);
    g_ms = 9000; fisica(-50, -63, 6); entra(f, n, 3);
    CK(iwl_obs_lee(&e) && e.t_ms == 9000 && e.a == -50 && e.b == -63 && e.canal == 6 && e.bssid[5] == 0x21 && !strcmp(e.ssid, "vecina") && e.seg == SEC_OPEN && e.tx == 127, "la baliza llega con sus dos antenas");
    { uint8_t g[300]; memcpy(g, f, n); g[n] = 35; g[n + 1] = 2; g[n + 2] = 17; g[n + 3] = 0; fisica(-50, -63, 6); entra(g, n + 4, 3); CK(iwl_obs_lee(&e) && e.tx == 17, "y con la potencia que dice el router (TPC Report)");
      g[n + 2] = 100; fisica(-50, -63, 6); entra(g, n + 4, 3); CK(iwl_obs_lee(&e) && e.tx == 127, "una potencia imposible no se cree"); }
    CK(e.m.clientes == 0xFFFF && !e.m.hay_carga && e.m.intervalo == 100 && e.m.tsf == 0 && e.m.gen == 0, "lo que una baliza no dice de si misma no se inventa");
    { uint8_t g[300]; memcpy(g, f, n); uint32_t k = n;                  /* SOMA_1068_OBS_METADATOS: clientes, ocupacion, pais, Wi-Fi 4 y su reloj */
      g[k++] = 11; g[k++] = 5; g[k++] = 9; g[k++] = 0; g[k++] = 128; g[k++] = 0; g[k++] = 0;
      g[k++] = 7; g[k++] = 3; g[k++] = 'E'; g[k++] = 'S'; g[k++] = ' ';
      g[k++] = 45; g[k++] = 26; memset(g + k, 0, 26); g[k + 3] = 0xFF; k += 26;
      uint64_t tsf = 86400ull * 1000000 * 3 + 5; memcpy(g + 24, &tsf, 8);
      uint8_t p[64]; memset(p, 0, sizeof p); p[22] = 6; uint32_t w = 50u | 63u << 8, gp = 123456789; memcpy(p + 28, &w, 4); memcpy(p + 4, &gp, 4); rx_phy(p, sizeof p);
      entra(g, k, 3);
      CK(iwl_obs_lee(&e) && e.m.clientes == 9 && e.m.hay_carga && e.m.ocup == 128 && !strcmp(e.m.pais, "ES") && e.m.gen == 4 && e.m.flujos == 1, "la baliza dice sus clientes, lo ocupado del canal, el pais y que Wi-Fi es");
      CK(e.m.tsf == tsf && e.m.gp2 == gp, "y la hora de su reloj, con la de nuestra tarjeta al recibirla"); }
    CK(!iwl_obs_lee(&e), "una sola vez");
    entra(f, n, 3); CK(!iwl_obs_lee(&e), "sin medida de intensidad no vale");
    fisica(-70, 0, 6); entra(f, n, 3); CK(iwl_obs_lee(&e) && e.a == -70 && e.b == -128, "una antena que no la oye");
    fisica(-70, -71, 6); entra(f, n, 0); CK(!iwl_obs_lee(&e), "una trama con error no cuenta");
    for (int k = 0; k < 700; k++) { n = baliza(f, (uint8_t)k, "x"); fisica(-40, -41, 1); entra(f, n, 3); }
    int c = 0; while (iwl_obs_lee(&e)) c++;
    iwl_obs_estado(&es); CK(c == 512 && es.perdidas == 188, "lleno: se cuentan las perdidas (%d, %u)", c, es.perdidas);
    CK(nbss == IWL_MAX_BSS, "con la lista de redes llena, el Observatorio sigue recibiendo");
    obs_paso(10000); CK(!obs_sc, "sin tarjeta no hay barrido");
    /* con el firmware en marcha: el fin del barrido, el que no acaba y el que para la tarjeta */
    st.up = 1; obs_sc = 1; obs_sc_red = 0; obs_t0 = 9000; scan_done = 1; obs_paso(13000); CK(!obs_sc && obs_barridos == 1 && obs_dura == 4000 && obs_sig == 13500, "barrido acabado: el siguiente, enseguida");
    {   /* SOMA_1074_OBS_FOCO: centrarse en unos canales: quince barridos cortos (solo esos, y el siguiente enseguida) y uno entero (SOMA_1080_OBS_ARREGLOS) */
        static const uint8_t C[5] = { 6, 44, 6, 200, 11 }; struct obs_wifi_estado q; iwl_obs_canales(C, 5); iwl_obs_estado(&q);
        CK(obs_foco_n == 3 && obs_foco[0] == 6 && obs_foco[1] == 44 && obs_foco[2] == 11 && q.foco == 3, "canales repetidos o que no existen no cuentan (%d)", obs_foco_n);
        int cortos = 0, enteros = 0; uint64_t t = 20000; uint32_t b0 = obs_barridos;
        for (int v = 0; v < 16; v++) {                               /* dieciseis barridos seguidos: se mira cual toca y se da por acabado */
            int corto = obs_toca_corto(); if (corto) cortos++; else enteros++;
            obs_sc = 1; obs_sc_red = 0; obs_sc_foco = (uint8_t)corto; obs_t0 = t; scan_done = 1; t += 300; obs_paso(t);
            CK(!obs_sc && obs_sig == t + (corto ? 100u : 500u), "tras un barrido %s, el siguiente a su tiempo", corto ? "corto" : "entero");
        }
        iwl_obs_estado(&q); CK(cortos == 15 && enteros == 1 && q.barridos_foco == 15 && obs_barridos == b0 + 16, "quince de cada dieciseis son cortos (%d y %d)", cortos, enteros);
        obs_sc = 1; obs_sc_red = 1; obs_sc_foco = 1; scan_done = 1; obs_paso(t + 50); CK(obs_sig == t + 50 + 1000, "con la red puesta, el corto se repite al segundo");
        iwl_obs_canales(0, 0); iwl_obs_estado(&q); obs_entero = 0; CK(!q.foco && !obs_toca_corto(), "sin foco y sin un barrido entero antes, entero"); obs_barridos = 1; obs_sc_foco = 0;
        /* SOMA_1078_OBS_REPASO: con un entero hecho, tres de cada cuatro miran solo los canales con routers; midiendo un punto, todos */
        obs_oc_n = 0; obs_canal_oido(11); obs_canal_oido(100); obs_canal_oido(11); obs_canal_oido(200); iwl_obs_estado(&q);
        CK(q.canales == 2 && obs_oc[0] == 11 && obs_oc[1] == 100, "canales con routers, sin repetir ni inventados (%u)", q.canales);
        obs_entero = 1; obs_barridos = 0; CK(obs_toca_corto() == 2, "repaso"); obs_barridos = 3; CK(!obs_toca_corto(), "el cuarto, entero");
        iwl_obs_medir(1); CK(obs_toca_corto() == 2, "midiendo un punto, tambien el cuarto");
        uint32_t bf = obs_barridos_foco; obs_sc = 1; obs_sc_red = 1; obs_sc_foco = 2; scan_done = 1; obs_paso(t + 100);
        CK(obs_sig == t + 100 + 500 && obs_barridos_foco == bf, "midiendo, seguidos; el repaso no cuenta como foco");
        iwl_obs_medir(0); obs_entero = 0; obs_oc_n = 0; obs_barridos = 1; obs_sc_foco = 0;
    }
    int est = cn.state; cn.state = W_UP; obs_paso(20000); CK(!obs_sc, "conectada y sin permiso para barrer: no se barre");
    obs_red = 1; obs_sc = 1; obs_sc_red = 1; obs_firmware_parado(); CK(!obs_sc && !obs_red && obs_porque[0], "si la tarjeta se para barriendo con la red puesta, no se repite");
    iwl_obs_pon(1, 1); CK(obs_red && !obs_porque[0], "se puede volver a permitir");
    cn.state = est; st.up = 0; iwl_obs_pon(0, 0); fisica(-40, -40, 1); entra(f, n, 3); CK(!iwl_obs_lee(&e), "apagado");
    nbss = 0; g_ms = 5000;
}

static void t_pn(void)
{
    uint8_t f[4200]; uint32_t n, m;
    vacia();
    n = qos(f, 0, 1, 100, 1, 0, 0, 0); entra(f, n, HW_OK);
    n = qos(f, 5, 1, 50, 2, 0, 0, 0); entra(f, n, HW_OK);
    CK(cuantas() == 2, "TID 0 con PN 100 y TID 5 con PN 50: llegan las dos (el PN es por TID)");
    sale(&m, 0); CK(m == 1, "la del TID 0 primero"); sale(&m, 0); CK(m == 2, "luego la del TID 5");
    n = qos(f, 0, 1, 100, 3, 0, 0, 0); entra(f, n, HW_OK);
    CK(cuantas() == 0, "la misma PN otra vez en el TID 0: repetida, fuera");
    n = qos(f, 0, 2, 101, 4, 0, 0, 0); entra(f, n, HW_OK); CK(cuantas() == 1, "la siguiente si"); vacia();
    n = qos(f, 0, 3, 102, 5, 0, 0, 0); f[0] = 0x08; memmove(f + 24, f + 26, n - 26); n -= 2; entra(f, n, HW_OK);
    CK(cuantas() == 1, "una sin QoS lleva su propio contador"); vacia();
    n = qos(f, 0, 4, 103, 6, 0, 0, 0); entra(f, n, 0x200u | 3u);
    CK(cuantas() == 0 && cn.rx_hw_bad > 0, "si la tarjeta no la dio por buena (MIC) y no hay clave de verdad: fuera");
}

static uint8_t robm[WIFI_ROB_MAX * WIFI_ROB_SLOT];
static void t_reordena(void)
{
    uint8_t f[4200]; uint32_t n, m;
    vacia(); mzero(cn.pn_rx_uc, sizeof cn.pn_rx_uc);
    wifi_rob_start(&rob[0], robm, 10, 64);                              /* lo que deja ba_work tras aceptar el ADDBA */
    const int orden[] = { 10, 12, 13, 11, 14, 17, 16, 15 };
    for (int i = 0; i < 8; i++) { n = qos(f, 0, (uint16_t)orden[i], 200u + (uint32_t)orden[i], (uint32_t)orden[i], 0, 0, 0); entra(f, n, HW_OK); }
    int ok = cuantas() == 8;
    for (int s = 10; s < 18; s++) { sale(&m, 0); if (m != (uint32_t)s) ok = 0; }
    CK(ok, "A-MPDU desordenado (10 12 13 11 14 17 16 15): salen 10..17 en orden y todas pasan el PN");
    /* sin reordenacion la 11 (PN 211) llegaria despues de la 13 (PN 213) y se tiraria como repetida */
    n = qos(f, 0, 20, 220, 20, 0, 0, 0); entra(f, n, HW_OK); n = qos(f, 0, 21, 221, 21, 0, 0, 0); entra(f, n, HW_OK);
    CK(cuantas() == 0 && rob[0].stored == 2, "faltan la 18 y la 19: se esperan");
    uint8_t bar[20] = { 0x84, 0, 0, 0 }; memcpy(bar + 4, ME, 6); memcpy(bar + 10, AP, 6); bar[16] = 0x04; bar[17] = 0x00; bar[18] = (uint8_t)(20 << 4); bar[19] = (uint8_t)(20 >> 4);
    entra(bar, 20, 3);
    CK(cuantas() == 2 && cn.bar_n == 1, "Block Ack Request con SSN 20 (trama de control de 20 bytes): salen la 20 y la 21");
    vacia();
    n = qos(f, 0, 24, 224, 24, 0, 0, 0); entra(f, n, HW_OK);
    g_ms += 50; rob_tick_all(); CK(cuantas() == 0, "a los 50 ms la 24 aun espera");
    g_ms += 60; rob_tick_all(); CK(cuantas() == 1 && rob[0].head == 25, "a los 110 ms sale sola (la 22 y la 23 se dan por perdidas)");
    vacia();
    uint8_t g[4200]; n = qos(g, 0, 30, 230, 30, 0, 0, 0); g[4] = 0x01; entra(g, n, HW_OK);
    CK(cuantas() == 1 && rob[0].stored == 0, "una de grupo no pasa por la reordenacion");
    vacia();
    n = qos(f, 3, 7, 300, 77, 0, 0, 0); entra(f, n, HW_OK);
    CK(cuantas() == 1, "otro TID sin sesion: tal cual"); vacia();
}

static void t_amsdu(void)
{
    uint8_t f[4400], b[4400]; uint32_t n, k = 0, m; uint8_t da[6];
    vacia();
    for (int i = 0; i < 3; i++) {
        uint8_t *s = b + k; memset(s, 0, 6); s[0] = 0x02; s[5] = (uint8_t)(i + 1); memcpy(s + 6, SRC, 6);
        uint32_t l = 8 + 28 + (uint32_t)i; s[12] = (uint8_t)(l >> 8); s[13] = (uint8_t)l;
        const uint8_t llc[8] = { 0xAA, 0xAA, 0x03, 0, 0, 0, 0x08, 0x00 }; memcpy(s + 14, llc, 8); memset(s + 22, 0, 28 + (uint32_t)i); s[22] = 0x45;
        uint32_t mk = 100u + (uint32_t)i; memcpy(s + 22 + 20, &mk, 4);
        k += 14 + l; if (i < 2) while (k & 3) b[k++] = 0;
    }
    n = qos(f, 6, 1, 400, 0, 1, b, k); entra(f, n, HW_OK);
    CK(cuantas() == 3 && cn.amsdu_n == 1, "A-MSDU de 3: tres tramas a la pila (%d)", cuantas());
    int ok = 1; for (int i = 0; i < 3; i++) { sale(&m, da); if (m != 100u + (uint32_t)i || da[5] != i + 1) ok = 0; }
    CK(ok, "cada una con su destino y su contenido");
    k = 0;
    for (int i = 0; i < 2; i++) {                                       /* 2 x 1880 = un A-MSDU de 3800 bytes */
        uint8_t *s = b + k; memcpy(s, ME, 6); memcpy(s + 6, SRC, 6); uint32_t l = 1880; s[12] = (uint8_t)(l >> 8); s[13] = (uint8_t)l;
        const uint8_t llc[8] = { 0xAA, 0xAA, 0x03, 0, 0, 0, 0x08, 0x00 }; memcpy(s + 14, llc, 8); memset(s + 22, 0x11, l - 8);
        k += 14 + l; if (!i) while (k & 3) b[k++] = 0;
    }
    n = qos(f, 6, 2, 401, 0, 1, b, k); entra(f, n, HW_OK);
    CK(k > 3700 && cuantas() == 0 && cn.amsdu_bad == 0 && cn.rx_qfull == 0, "un A-MSDU de %u bytes no desborda nada (tramas de 1880: mas grandes que Ethernet, la pila no las coge)", k);
    vacia();
    memset(b, 0, 64); const uint8_t snap[6] = { 0xAA, 0xAA, 0x03, 0, 0, 0 }; memcpy(b, snap, 6); memcpy(b + 6, SRC, 6); b[13] = 36; memset(b + 14, 0, 36);
    n = qos(f, 6, 3, 402, 0, 1, b, 50); entra(f, n, HW_OK);
    CK(cuantas() == 0 && cn.amsdu_bad == 1, "A-MSDU inyectado (DA = cabecera LLC): fuera entero");
    n = qos(f, 6, 4, 403, 0, 0, b, 4096 + 40 - 8); entra(f, n, HW_OK);
    CK(cuantas() == 0 && cn.rx_big == 1, "una trama mas grande que el bufer de descifrado: fuera (sin desbordar)");
}

static void t_addba(void)
{
    uint8_t f[64]; uint32_t n = 0;
    f[n++] = 0xD0; f[n++] = 0; f[n++] = 0; f[n++] = 0; memcpy(f + n, ME, 6); n += 6; memcpy(f + n, AP, 6); n += 6; memcpy(f + n, AP, 6); n += 6; f[n++] = 0; f[n++] = 0;
    uint16_t pa = (uint16_t)((1u << 1) | (2u << 2) | (64u << 6));
    f[n++] = 3; f[n++] = 0; f[n++] = 9; f[n++] = (uint8_t)pa; f[n++] = (uint8_t)(pa >> 8); f[n++] = 0; f[n++] = 0; f[n++] = (uint8_t)(77 << 4); f[n++] = (uint8_t)(77 >> 4);
    entra(f, n, 3);
    CK(ba_start[2].pend && ba_start[2].a.ssn == 77 && ba_start[2].a.bufsz == 64 && cn.ba_req == 1 && ba_pending(), "ADDBA Request del AP (TID 2, SSN 77): queda para el hilo de la WiFi");
    ba_start[2].pend = 0;
    wifi_rob_start(&rob[2], robm, 77, 64);
    uint8_t g[64]; memcpy(g, f, 24); n = 24;
    g[n++] = 3; g[n++] = 2; g[n++] = 0; g[n++] = (uint8_t)((2u << 4) | 0x08); g[n++] = 39; g[n++] = 0;
    entra(g, n, 3);
    CK(!rob[2].on && ba_stop_pend[2] && cn.ba_del == 1, "DELBA del AP: la sesion se cierra y se avisa a la tarjeta");
    ba_stop_pend[2] = 0;
    g[24 + 3] = (uint8_t)(2u << 4); entra(g, n, 3);
    CK(cn.ba_del == 1, "un DELBA de nuestro lado de envio (que no existe) no cierra nada");
    f[1] = 0x40; ba_start[2].pend = 0; entra(f, 24 + 9, 3);
    CK(!ba_start[2].pend, "una accion protegida (sin PMF no deberia llegar) se ignora");
    ba_reset(); CK(!ba_pending() && !rob[0].on, "al reconectar no queda ninguna sesion");
}

static void t_velocidad(void)
{
    uint8_t p[64]; memset(p, 0, sizeof p);
    uint32_t r = 9u | (1u << 4) | WIFI_RATE_VHT | (2u << 11) | WIFI_RATE_SGI; memcpy(p + 56, &r, 4);
    rx_phy(p, 60);
    uint8_t f[200]; uint32_t n = qos(f, 0, 100, 900, 9, 0, 0, 0); entra(f, n, HW_OK);
    CK(cn.rx_rate == r && wifi_rate_kbps(cn.rx_rate) / 1000 == 866, "la velocidad de lo recibido: %u Mbit/s", wifi_rate_kbps(cn.rx_rate) / 1000);
    { uint32_t b = 10u | (1u << 9); uint8_t q[64]; memset(q, 0, sizeof q); memcpy(q + 56, &b, 4); rx_phy(q, 60); f[4] |= 1; entra(f, n, HW_OK); f[4] &= 0xFE;
      CK(cn.rx_rate == r, "SOMA_1113: un aviso a todos (siempre a 1 Mbit/s) no cambia la velocidad que se ensena"); rx_phy(p, 60); }
    rx_phy(p, 40); CK(last_phy_rate == r, "un RX_PHY corto no se lee fuera");
    cn.lk.ht = 1; cn.lk.vht = 1; cn.lk.width = WHT_W80; cn.lk.nss = 2; ht_print();
    cn.rate_lvl = 7; CK(tx_mbps() == 65 && rate_flags(0) == (7u | WIFI_RATE_HT | WIFI_RATE_ANT_A), "envio de datos en HT MCS 7");
    tx_pm_mgmt = 1; CK(!(rate_flags(0) & WIFI_RATE_HT), "EAPOL en 11a/g"); tx_pm_mgmt = 0;
    CK(rate_flags(1) == (13u | (1u << 14)) || rate_flags(1) == (10u | (1u << 9) | (1u << 14)), "gestion en 11a/g");
    cn.lk.ht = 0; CK(tx_mbps() == 54 && !(rate_flags(0) & WIFI_RATE_HT), "sin HT: 54 como mucho");
}

/* SOMA_1110_COLA_WIFI: enviar con el controlador de verdad: 16 en la tarjeta, lo demas en la cola; las respuestas (tambien si se pierde alguna) hacen sitio */
static uint8_t bar[0x2000]; static uint8_t tfds[256 * 128], bcs[31 * 640 + 4096], sttsm[64];
static void resp(uint32_t idx, uint8_t reint) { uint8_t p[8 + 40]; memset(p, 0, sizeof p); p[0] = 44; p[4] = 0x1C; p[6] = (uint8_t)idx; p[7] = QD; p[8 + 3] = reint; p[8 + 36] = 1; pkt_dispatch(p, sizeof p); }
static uint32_t manda_tcp(uint32_t ack, uint8_t host, int datos)
{
    uint8_t f[400]; memset(f, 0, sizeof f); f[12] = 8; f[14] = 0x45; uint32_t l = 40u + (uint32_t)datos; f[16] = (uint8_t)(l >> 8); f[17] = (uint8_t)l; f[23] = 6; f[33] = host; f[42] = (uint8_t)(ack >> 24); f[43] = (uint8_t)(ack >> 16); f[44] = (uint8_t)(ack >> 8); f[45] = (uint8_t)ack; f[46] = 0x50; f[47] = 0x10;
    return (uint32_t)wl_send(f, (uint16_t)(14 + l));
}
static void t_envio(void)
{
    mm = bar; tfd[QD] = (uintptr_t)tfds; bc_tbl = (uintptr_t)bcs; rb_stts = (volatile uint16_t *)sttsm; rx_read = 0; cn.state = W_UP; cn.sw_tx = 0; cn.inflight = 0; dq_wp = 0; g_ms = 50000; tx_resp_ms = g_ms;
    for (uint32_t i = 0; i < 40; i++) CK(!manda_tcp(1, 1, 100), "envia %u", i);
    CK(cn.inflight == 16 && dq_wp == 16 && wifi_cola_lleva(&wcola) == 24, "16 en la tarjeta y 24 esperando (%u, %u)", cn.inflight, wifi_cola_lleva(&wcola));
    for (uint32_t i = 0; i < 100; i++) manda_tcp(1000 + i, 2, 0);
    CK(wifi_cola_lleva(&wcola) == 25 && wcola.juntados == 99, "cien acuses: queda el ultimo");
    resp(0, 3); CK(cn.inflight == 15 && tx_reint == 3, "una respuesta"); cola_bombea(); CK(cn.inflight == 16 && dq_wp == 17, "y sale la siguiente");
    resp(5, 0); CK(cn.inflight == 11, "se han perdido cuatro respuestas: la cuenta se pone bien (%u)", cn.inflight);
    cola_bombea(); CK(cn.inflight == 16 && dq_wp == 22, "y siguen saliendo");
    g_ms += 150; cola_bombea(); CK(dq_wp == 22, "150 ms sin respuesta: se espera"); g_ms += 100; cola_bombea(); CK(dq_wp == 23 && cn.inflight == 17, "250 ms: una mas para volver a contar (%u)", dq_wp);
    resp(22, 0); CK(!cn.inflight, "y con la suya, todo al dia"); cola_bombea(); while (cn.inflight) { resp((dq_wp - cn.inflight) & 0xFF, 0); cola_bombea(); }
    CK(!wifi_cola_lleva(&wcola) && dq_wp == 41, "sale todo: 40 y un acuse (%u)", dq_wp);
    char t[700]; uint32_t n = iwl_medida_texto(t, sizeof t); CK(n > 200 && n < 600 && strstr(t, "acuses ahorrados 99") && strstr(t, "reintentos 3"), "el informe (%u): %s", n, t); char c[20]; iwl_medida_texto(c, sizeof c); CK(strlen(c) == 19, "no se sale");
    iwl_medida_texto(t, sizeof t); CK(!strstr(t, "cola off"), "con la cola nueva no dice nada"); cola_on = 0; iwl_medida_texto(t, sizeof t); CK(strstr(t, "wifi cola off") != 0, "y apagada, si"); for (uint32_t i = 0; i < 40; i++) manda_tcp(1, 1, 100); CK(cn.inflight == 40, "wifi cola off: como antes"); cola_on = 1; cn.inflight = 0;
}
int main(void)
{
    memcpy(st.mac, ME, 6); memcpy(cn.bssid, AP, 6);
    cn.configured = 1; cn.state = W_UP; cn.keys = 1; cn.open = 0; cn.lk.ht = 1; cn.band5 = 1;
    t_baliza(); t_banda(); t_salto(); t_observatorio(); t_pn(); t_reordena(); t_amsdu(); t_addba(); t_velocidad(); t_envio();
    printf("%s: %d comprobaciones, %d fallos\n", fails ? "FALLO" : "OK", checks, fails);
    return fails != 0;
}
