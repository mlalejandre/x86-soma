/* SOMA_371_VPN: ver vpn.h. El estado del tunel va bajo net_lock (recursivo): lo tocan el hilo de red al recibir y los hilos que
 * envian. Las claves no salen de aqui; al apagar se borran. */
#include <stdint.h>
#include "vpn.h"
#include "wg_core.h"
#include "net.h"
#include "ip.h"
#include "udp.h"
#include "dns.h"
#include "mem.h"
#include "rng.h"
#include "thread.h"
#include "tls13.h"

uint64_t timer_get_uptime_ms(void);
void ip_entrada_tunel(const uint8_t *pkt, uint16_t len);

static struct wg g_w;
static int g_estado = VPN_APAGADA, g_hubo_saludo;
static char g_nombre[64], g_err[160];
static uint8_t g_srv[4];
static uint16_t g_lport;
static uint64_t g_t_enciende;
static int g_en_rx;
static uint8_t g_tai_ult[12];

static uint32_t sl(const char *s) { uint32_t n = 0; while (s && s[n]) n++; return n; }
static void cpy(char *d, const char *s, uint32_t cap) { uint32_t k = 0; if (!cap) return; while (s && s[k] && k + 1 < cap) { d[k] = s[k]; k++; } d[k] = 0; }
static void rng(uint8_t *d, size_t n) { rng_bytes(d, n); }

static int encendida(void) { return g_estado == VPN_ACTIVA || g_estado == VPN_SIN_RESPUESTA; }
int vpn_ruta(const uint8_t dst[4])
{
    if (!encendida()) return 0;
    return wg_decide(&g_w.c, g_srv, net_ip, net_netmask, dst);
}
const uint8_t *vpn_origen(const uint8_t dst[4]) { return vpn_ruta(dst) ? g_w.c.dir : net_ip; }
const uint8_t *vpn_ip(void) { return encendida() ? g_w.c.dir : 0; }
const uint8_t *vpn_dns(void) { return encendida() && g_w.c.hay_dns ? g_w.c.dns : 0; }
uint16_t vpn_mss(const uint8_t dst[4]) { return vpn_ruta(dst) ? (uint16_t)(g_w.c.mtu - 40) : 1460; }

static void tai_ahora(uint8_t t[12])
{
    uint64_t s = tls13_unix_time ? tls13_unix_time() : 0;
    uint64_t up = timer_get_uptime_ms();
    if (!s) s = 1700000000ULL + up / 1000u;                /* sin hora fiable: al menos crece */
    wg_tai64n(s, (uint32_t)(up % 1000u) * 1000000u, t);
    /* nunca igual ni menor que el anterior (el servidor lo tomaria por una repeticion) */
    int mayor = 0; for (int i = 0; i < 12; i++) { if (t[i] != g_tai_ult[i]) { mayor = t[i] > g_tai_ult[i]; break; } }
    if (!mayor) { for (int i = 0; i < 12; i++) t[i] = g_tai_ult[i]; for (int i = 11; i >= 8; i--) if (++t[i]) break; }
    for (int i = 0; i < 12; i++) g_tai_ult[i] = t[i];
}
static void manda_saludo(uint64_t ahora)
{
    uint8_t m[148], tai[12];
    tai_ahora(tai);
    wg_saludo(&g_w, ahora, tai, m);
    (void)udp_sendto(g_srv, g_w.c.puerto, g_lport, m, sizeof m);
}

int vpn_enciende(const struct wg_conf *c, const char *nombre, char *err, uint32_t ecap)
{
    if (ecap) err[0] = 0;
    if (!net_ip[0] && !net_ip[1] && !net_ip[2] && !net_ip[3]) { cpy(err, "No hay red: con\303\251ctate a una red primero.", ecap); return -1; }
    vpn_apaga();
    uint8_t srv[4]; int es_ip = 1;
    {   const char *s = c->endpoint; for (int i = 0; i < 4 && es_ip; i++) { uint32_t v = 0; int d = 0; while (*s >= '0' && *s <= '9' && d < 4) { v = v * 10 + (uint32_t)(*s++ - '0'); d++; }
            if (!d || v > 255) es_ip = 0; else srv[i] = (uint8_t)v; if (i < 3) { if (*s == '.') s++; else es_ip = 0; } }
        if (*s) es_ip = 0; }
    if (!es_ip && !dns_resolve(c->endpoint, srv, 4000)) {
        cpy(err, "No encuentro el servidor de la VPN (", ecap); uint32_t k = sl(err); cpy(err + k, c->endpoint, ecap > k ? ecap - k : 0); k = sl(err); cpy(err + k, ")", ecap > k ? ecap - k : 0);
        return -1;
    }
    net_lock();
    wg_inicia(&g_w, c, rng);
    for (int i = 0; i < 4; i++) g_srv[i] = srv[i];
    g_lport = (uint16_t)(49152u + rng_u32() % 16000u);
    cpy(g_nombre, nombre && *nombre ? nombre : "VPN", sizeof g_nombre);
    g_err[0] = 0; g_hubo_saludo = 0;
    g_t_enciende = timer_get_uptime_ms();
    g_estado = VPN_CONECTANDO;
    manda_saludo(g_t_enciende);
    net_unlock();
    return 0;
}
void vpn_apaga(void)
{
    net_lock();
    wg_olvida(&g_w);
    g_estado = VPN_APAGADA; g_hubo_saludo = 0;
    net_unlock();
}
int vpn_estado(void) { return g_estado; }
int vpn_espera(uint32_t ms)
{
    uint64_t t0 = timer_get_uptime_ms();
    while (g_estado == VPN_CONECTANDO && timer_get_uptime_ms() - t0 < ms) thread_sleep(20);
    return g_estado;
}
void vpn_info(struct vpn_info *i)                           /* sin cerrojo: la pantalla no espera a un ARP del hilo de red */
{
    for (uint32_t k = 0; k < sizeof *i; k++) ((uint8_t *)i)[k] = 0;
    i->estado = g_estado;
    cpy(i->nombre, g_nombre, sizeof i->nombre); cpy(i->err, g_err, sizeof i->err);
    if (g_estado != VPN_APAGADA) {
        cpy(i->servidor, g_w.c.endpoint, sizeof i->servidor);
        for (int k = 0; k < 4; k++) { i->ip[k] = g_w.c.dir[k]; i->srv_ip[k] = g_srv[k]; i->dns[k] = g_w.c.dns[k]; }
        i->pref = g_w.c.pref; i->puerto = g_w.c.puerto; i->hay_dns = g_w.c.hay_dns;
        for (int k = 0; k < g_w.c.nperm; k++) if (!g_w.c.perm[k].pref) i->todo = 1;
        i->bytes_env = g_w.bytes_env; i->bytes_rec = g_w.bytes_rec; i->paq_env = g_w.paquetes_env; i->paq_rec = g_w.paquetes_rec;
        uint64_t ahora = timer_get_uptime_ms();
        i->saludo_hace_s = g_hubo_saludo ? (uint32_t)((ahora - g_w.t_hs_ok) / 1000u) : 0xFFFFFFFFu;
        i->encendida_s = (uint32_t)((ahora - g_t_enciende) / 1000u);
    }
}

/* ---------------------------------------------------------------- enviar */
int vpn_envia(const uint8_t dst[4], uint8_t proto, const void *d, uint16_t n)
{
    static uint8_t ip[WG_MTU], out[WG_MTU + 64];
    static uint16_t ident;
    net_lock();
    if (!encendida() || (uint32_t)n + 20 > (uint32_t)g_w.c.mtu) { net_unlock(); return -1; }
    ip[0] = 0x45; ip[1] = 0; ip[2] = (uint8_t)((n + 20) >> 8); ip[3] = (uint8_t)(n + 20);
    ident++; ip[4] = (uint8_t)(ident >> 8); ip[5] = (uint8_t)ident; ip[6] = 0x40; ip[7] = 0; ip[8] = 64; ip[9] = proto; ip[10] = ip[11] = 0;
    for (int i = 0; i < 4; i++) { ip[12 + i] = g_w.c.dir[i]; ip[16 + i] = dst[i]; }
    uint16_t ck = ip_checksum(ip, 20); ip[10] = (uint8_t)(ck >> 8); ip[11] = (uint8_t)ck;
    memcpy(ip + 20, d, n);
    uint64_t ahora = timer_get_uptime_ms();
    int k = wg_cifra(&g_w, ip, (uint32_t)n + 20, ahora, out, sizeof out);
    int r = -1;
    if (k > 0) r = udp_sendto(g_srv, g_w.c.puerto, g_lport, out, (uint16_t)k);
    else if (!g_w.hs_activo) manda_saludo(ahora);          /* sin sesion: se pide una (el paquete se pierde; TCP lo repite) */
    net_unlock();
    return r;
}

/* ---------------------------------------------------------------- recibir (hilo de red, con net_lock) */
int vpn_udp_entrada(const uint8_t src[4], uint16_t sport, uint16_t dport, const uint8_t *d, uint16_t n)
{
    if (g_estado == VPN_APAGADA || g_estado == VPN_ERROR || dport != g_lport || sport != g_w.c.puerto || memcmp(src, g_srv, 4) != 0) return 0;
    static uint8_t in[WG_MTU + 64];
    if (g_en_rx) return 1;                                   /* anidado (una espera de ARP dentro de la entrada): se descarta */
    g_en_rx = 1;
    net_lock();
    uint32_t on = 0;
    int r = wg_recibe(&g_w, d, n, timer_get_uptime_ms(), in, &on);
    if (r == WG_LISTO) {
        g_hubo_saludo = 1;
        if (g_estado != VPN_ACTIVA) g_estado = VPN_ACTIVA;
        /* el que inicia confirma la sesion mandando algo: un keepalive */
        uint8_t ka[64]; int k = wg_cifra(&g_w, ka, 0, timer_get_uptime_ms(), ka, sizeof ka);
        if (k > 0) (void)udp_sendto(g_srv, g_w.c.puerto, g_lport, ka, (uint16_t)k);
    }
    net_unlock();
    if (r == WG_IP && on >= 20) ip_entrada_tunel(in, (uint16_t)on);
    g_en_rx = 0;
    return 1;
}

/* ---------------------------------------------------------------- tiempos (hilo de red) */
void vpn_tick(void)
{
    static uint64_t ult;
    if (g_estado == VPN_APAGADA || g_estado == VPN_ERROR) return;
    uint64_t ahora = timer_get_uptime_ms();
    if (ahora - ult < 250) return;
    ult = ahora;
    net_lock();
    if (g_estado == VPN_CONECTANDO && ahora - g_t_enciende > 16000) {
        wg_olvida(&g_w);
        cpy(g_err, "El servidor de la VPN no contesta (\302\277est\303\241 bien la clave p\303\272blica del servidor y la direcci\303\263n? \302\277tiene tu clave p\303\272blica?).", sizeof g_err);
        g_estado = VPN_ERROR;
        net_unlock();
        return;
    }
    int t = wg_tarea(&g_w, ahora);
    if (t == WG_T_SALUDO) {
        if (g_estado == VPN_ACTIVA && !(g_w.actual.valido && ahora - g_w.actual.t_creado <= 180000u)) g_estado = VPN_SIN_RESPUESTA;
        manda_saludo(ahora);
    } else if (t == WG_T_KEEPALIVE) {
        uint8_t ka[64]; int k = wg_cifra(&g_w, ka, 0, ahora, ka, sizeof ka);
        if (k > 0) (void)udp_sendto(g_srv, g_w.c.puerto, g_lport, ka, (uint16_t)k);
    }
    if (g_estado == VPN_SIN_RESPUESTA && g_w.actual.valido && ahora - g_w.actual.t_creado < 180000u) g_estado = VPN_ACTIVA;
    net_unlock();
}
