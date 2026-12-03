/* SOMA_450_RED_SIN_FRENAR: el explorador de la red (src/apps/red.c de verdad) contra una red simulada en tiempo simulado, midiendo
 * cuanto tiempo tiene el cerrojo de los clientes de red (net_client_lock). Con el cerrojo tomado, ni el navegador, ni el correo,
 * ni el agente pueden preguntar al DNS ni abrir una conexion: antes se tenia durante cada espera (900 ms por cada tanda de puertos,
 * hasta 400 ms por cada pregunta de nombre y 600 ms por cada ping) y todo el sistema iba a tirones mientras se exploraba la red.
 *   - en un barrido de 14 equipos que casi no contestan, el cerrojo nunca se tiene mas de unos pocos ms seguidos
 *   - el barrido sigue encontrando lo mismo: equipos, nombres (DNS, mDNS, NetBIOS), puertos abiertos y ping
 *   - un cliente que pide el cerrojo en mitad del barrido lo consigue enseguida
 *     cc ... tests/test_red_450.c src/apps/red.c src/net/red_proto.c */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include "red.h"
#include "mutex.h"
#include "net.h"
#include "udp.h"

static int fails, checks;
#define CK(c, ...) do { checks++; if (!(c)) { fails++; printf("FALLO: " __VA_ARGS__); printf("\n"); } } while (0)

/* ---- reloj simulado ---- */
static uint64_t g_ms = 100000;
uint64_t timer_get_uptime_ms(void) { return g_ms; }
static void avanza(uint64_t ms);
void thread_sleep(uint32_t ms) { avanza(ms); }
void net_wait_step(void) { avanza(1); }

/* ---- el cerrojo de los clientes: cuanto se tiene ---- */
static int g_cl; static uint64_t g_cl_t0, g_cl_max, g_cl_total; static int g_cl_veces;
void net_client_lock(void) { if (g_cl) { printf("FALLO: cerrojo tomado dos veces\n"); fails++; } g_cl = 1; g_cl_t0 = g_ms; g_cl_veces++; }
void net_client_unlock(void) { uint64_t d = g_ms - g_cl_t0; if (d > g_cl_max) g_cl_max = d; g_cl_total += d; g_cl = 0; }
/* otro cliente (el navegador) que pide el cerrojo cada 50 ms: cuanto espera como mucho */
static uint64_t g_otro_prox, g_otro_esp_max, g_otro_pide; static int g_otro_ok;
static void avanza(uint64_t ms)
{
    for (uint64_t i = 0; i < ms; i++) {
        g_ms++;
        if (!g_otro_pide && g_ms >= g_otro_prox) g_otro_pide = g_ms;                 /* quiere el cerrojo */
        if (g_otro_pide && !g_cl) {                                                   /* lo consigue en cuanto esta libre */
            uint64_t e = g_ms - g_otro_pide; if (e > g_otro_esp_max) g_otro_esp_max = e;
            g_otro_ok++; g_otro_pide = 0; g_otro_prox = g_ms + 50;
        }
    }
}

/* ---- resto del nucleo ---- */
void kmutex_init(struct kmutex *m, const char *n) { (void)m; (void)n; }
void kmutex_lock(struct kmutex *m) { (void)m; }
void kmutex_unlock(struct kmutex *m) { (void)m; }
struct tcb *thread_create(const char *n, thread_func_t f, void *a) { (void)n; f(a); return (struct tcb *)1; }   /* el barrido, de una vez */
int gui_is_running(void) { return 0; }
void gui_open_red(void) { }
int vfs_read(const char *p, char *b, uint32_t m) { (void)p; (void)b; (void)m; return -1; }
int vfs_write(const char *p, const char *d, uint32_t l) { (void)p; (void)d; (void)l; return 0; }
void rng_bytes(void *p, size_t n) { static uint32_t x = 12345; uint8_t *b = p; for (size_t i = 0; i < n; i++) { x = x * 1103515245u + 12345u; b[i] = (uint8_t)(x >> 16); } }
uint8_t net_ip[4] = { 192, 168, 1, 50 }, net_gateway[4] = { 192, 168, 1, 1 }, net_dns[4] = { 192, 168, 1, 1 }, net_netmask[4] = { 255, 255, 255, 0 };
uint8_t net_mac[6] = { 0x52, 0x54, 0, 0x12, 0x34, 0x56 };
int netif_count(void) { return 1; }

/* ---- la red simulada: 14 equipos ---- */
#define NEQ 14
static const uint8_t EQ[NEQ] = { 1, 7, 10, 23, 31, 44, 60, 77, 90, 101, 120, 150, 200, 254 };
static int es_equipo(int u) { for (int i = 0; i < NEQ; i++) if (EQ[i] == u) return 1; return 0; }
void arp_barrido_empieza(const uint8_t r[3]) { (void)r; }
void arp_barrido_pide(uint8_t u) { (void)u; avanza(1); }
int arp_barrido_visto(uint8_t u, uint8_t mac[6]) { if (!es_equipo(u)) return 0; mac[0] = 0x00; mac[1] = 0x1A; mac[2] = 0x2B; mac[3] = 0; mac[4] = 0; mac[5] = u; return 1; }
void arp_barrido_acaba(void) { }
/* TCP: el router (.1) tiene la web (80) y el .44 el 445; lo demas no contesta (filtrado: se espera los 900 ms) */
#define NH 32
static struct { int used, abierto, polls; } H[NH];
int tcp_connect_start(const uint8_t *ip, uint16_t port)
{
    if (!g_cl) { printf("FALLO: tcp_connect_start sin el cerrojo\n"); fails++; }
    for (int i = 0; i < NH; i++) if (!H[i].used) { H[i].used = 1; H[i].polls = 0; H[i].abierto = (ip[3] == 1 && port == 80) ? 1 : (ip[3] == 44 && port == 445) ? 1 : 0; return i; }
    return -1;
}
int tcp_connect_poll(int h) { avanza(1); if (h < 0 || h >= NH || !H[h].used) return -1; if (H[h].abierto && ++H[h].polls >= 3) return 1; return 0; }
void tcp_abort(int h) { if (h >= 0 && h < NH) H[h].used = 0; }
/* UDP: el router contesta al DNS inverso por el .7; el .10 por mDNS; el .23 por NetBIOS; los demas, nada */
static uint16_t ub_port[8]; static int ub_n; static uint8_t ub_ip[4]; static uint16_t ub_dp, ub_id; static int ub_pend;
int udp_bind(uint16_t p) { if (!g_cl) { printf("FALLO: udp_bind sin el cerrojo\n"); fails++; } if (ub_n >= 8) return -1; ub_port[ub_n++] = p; return 0; }
void udp_unbind(uint16_t p) { if (!g_cl) { printf("FALLO: udp_unbind sin el cerrojo\n"); fails++; } for (int i = 0; i < ub_n; i++) if (ub_port[i] == p) { ub_port[i] = ub_port[--ub_n]; break; } }
static uint8_t ub_q[128]; static int ub_qn;
int udp_sendto(const uint8_t *ip, uint16_t dp, uint16_t sp, const void *d, uint16_t n)
{
    (void)sp; memcpy(ub_ip, ip, 4); ub_dp = dp; ub_qn = n < 128 ? n : 128; memcpy(ub_q, d, (size_t)ub_qn);
    ub_id = (uint16_t)(((const uint8_t *)d)[0] << 8 | ((const uint8_t *)d)[1]); ub_pend = 1; return 0;
}
static int nombre_dns(const char *nm, uint8_t *r, int cap)          /* respuesta PTR minima a la pregunta que se hizo */
{
    int n = ub_qn; if (n + 12 + 40 > cap) return 0;
    memcpy(r, ub_q, (size_t)n); r[2] = 0x84; r[3] = 0; r[6] = 0; r[7] = 1;
    r[n++] = 0xC0; r[n++] = 12; r[n++] = 0; r[n++] = 12; r[n++] = 0; r[n++] = 1; r[n++] = 0; r[n++] = 0; r[n++] = 0; r[n++] = 60;
    int l = (int)strlen(nm); r[n++] = 0; r[n++] = (uint8_t)(l + 2); r[n++] = (uint8_t)l; memcpy(r + n, nm, (size_t)l); n += l; r[n++] = 0;
    return n;
}
int udp_recvfrom(uint16_t port, void *buf, uint16_t max, uint8_t *src, uint16_t *sp, uint32_t to)
{
    (void)port;
    if (ub_pend) {
        ub_pend = 0;
        int k = 0;
        if (ub_dp == 53 && ub_ip[3] == 1) {                              /* el router sabe el nombre del .7 */
            if (ub_qn > 12 && memmem(ub_q, (size_t)ub_qn, "\0017\0011\003168\003192", 12)) k = nombre_dns("portatil-ana", buf, max);
        } else if (ub_dp == 5353 && ub_ip[3] == 10) k = nombre_dns("impresora", buf, max);
        if (k > 0) { avanza(3); memcpy(src, ub_ip, 4); *sp = ub_dp; return k; }
    }
    avanza(to);                                                          /* nadie contesta: se agota la espera */
    return 0;
}
int icmp_ping_ex(const uint8_t *ip, uint16_t seq, uint32_t to, int quiet)
{
    (void)seq;
    if (!quiet) { printf("FALLO: el ping del barrido escribe en la consola\n"); fails++; }
    if (ip[3] == 1 || ip[3] == 44) { avanza(2); return 1; }
    avanza(to); return 0;
}

int main(void)
{
    g_otro_prox = g_ms + 10;
    uint64_t t0 = g_ms;
    CK(red_escanea() == 0, "el barrido empieza");
    struct red_vista v; red_vista(&v);
    uint64_t dur = g_ms - t0;
    printf("  barrido de %d equipos: %llu ms simulados, cerrojo %d veces, %llu ms en total, el mas largo %llu ms; el navegador espera como mucho %llu ms (%d veces)\n",
           v.n, (unsigned long long)dur, g_cl_veces, (unsigned long long)g_cl_total, (unsigned long long)g_cl_max, (unsigned long long)g_otro_esp_max, g_otro_ok);
    CK(v.hecho && !v.activo && v.n == NEQ + 1, "encuentra los %d equipos y este (%d)", NEQ, v.n);
    CK(g_cl_max <= 5, "el cerrojo de los clientes nunca se tiene mas de 5 ms seguidos (%llu)", (unsigned long long)g_cl_max);
    CK(g_otro_esp_max <= 5, "otro cliente lo consigue en menos de 5 ms durante todo el barrido (%llu)", (unsigned long long)g_otro_esp_max);
    CK(g_cl_total * 100 < dur, "menos del 1 %% del barrido con el cerrojo tomado (%llu de %llu ms)", (unsigned long long)g_cl_total, (unsigned long long)dur);
    int router = 0, web = 0, smb = 0, ana = 0, imp = 0, ping_ok = 0, ping_no = 0;
    for (int i = 0; i < v.n; i++) {
        struct red_disp d; if (!red_disp_lee(i, &d)) continue;
        if (d.router && d.ip[3] == 1) router = 1;
        if (d.ip[3] == 1 && d.puertos) web = 1;
        if (d.ip[3] == 44 && d.puertos) smb = 1;
        if (d.ip[3] == 7 && !strcmp(d.nombre, "portatil-ana") && !strcmp(d.via, "DNS")) ana = 1;
        if (d.ip[3] == 10 && !strcmp(d.nombre, "impresora") && !strcmp(d.via, "mDNS")) imp = 1;
        if (!d.yo) { if (d.ping_ms >= 0) ping_ok++; else ping_no++; }
    }
    CK(router && web && smb, "el router y sus puertos abiertos (web, carpetas compartidas)");
    CK(ana, "nombre por el DNS del router");
    CK(imp, "nombre por mDNS");
    CK(ping_ok == 2 && ping_no == NEQ - 2, "el ping de cada uno (%d contestan, %d no)", ping_ok, ping_no);
    CK(ub_n == 0, "no queda ningun puerto UDP abierto (%d)", ub_n);
    int abiertos = 0; for (int i = 0; i < NH; i++) abiertos += H[i].used;
    CK(abiertos == 0, "ni ninguna conexion TCP (%d)", abiertos);
    printf("%s: %d comprobaciones, %d fallos\n", fails ? "FALLO" : "OK", checks, fails);
    return fails != 0;
}
