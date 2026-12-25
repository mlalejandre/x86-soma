/* SOMA_411_DNS_IP: una direccion IP escrita ("192.168.1.99") no se pregunta al servidor DNS.
 * Compila el src/net/dns.c de verdad con una red falsa que cuenta los paquetes: con una IP no sale ninguno y la respuesta es la
 * propia IP (antes salia una consulta, y un router de casa contesta "no existe": la aplicacion SSH no encontraba el equipo).
 * Con un nombre sigue saliendo la consulta, y la respuesta (falsa) se lee como siempre. */
#include <stdio.h>
#include <string.h>
#include <stdint.h>
#include "dns.h"
#include "dns_ip.h"
#include "udp.h"

static int enviados, fallos, n;
static uint16_t g_id, g_puerto;
#define CK(c) do { n++; if (!(c)) { fallos++; fprintf(stderr, "FALLA %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)

void kprint(const char *s) { (void)s; }
void kprint_dec(uint32_t v) { (void)v; }
uint32_t udp_llego_ms;                                                          /* SOMA_1110 */
uint64_t timer_get_uptime_ms(void) { static uint64_t t; return t += 1; }      /* SOMA_1103_MAC_ENLAZA: dns_ya */
uint32_t rng_u32(void) { static uint32_t x = 12345; x = x * 1103515245u + 12345u; return x; }
void net_client_lock(void) { }
void net_client_unlock(void) { }
const uint8_t *vpn_dns(void) { return 0; }
int udp_bind(uint16_t port) { g_puerto = port; return 0; }
void udp_unbind(uint16_t port) { (void)port; }
int udp_sendto(const uint8_t *dst_ip, uint16_t dst_port, uint16_t src_port, const void *data, uint16_t len)
{
    (void)dst_ip; (void)dst_port; (void)src_port; (void)len;
    const uint8_t *q = data; g_id = (uint16_t)(q[0] << 8 | q[1]);
    enviados++;
    return 0;
}
/* el "servidor": contesta 10.20.30.40 a cualquier nombre */
int udp_recvfrom(uint16_t port, void *buf, uint16_t max, uint8_t *src_ip, uint16_t *src_port, uint32_t timeout_ms)
{
    (void)port; (void)timeout_ms;
    static const uint8_t qname[] = { 7, 'e', 'j', 'e', 'm', 'p', 'l', 'o', 3, 'c', 'o', 'm', 0 };
    uint8_t r[128]; int k = 0;
    r[k++] = (uint8_t)(g_id >> 8); r[k++] = (uint8_t)g_id; r[k++] = 0x81; r[k++] = 0x80;
    r[k++] = 0; r[k++] = 1; r[k++] = 0; r[k++] = 1; r[k++] = 0; r[k++] = 0; r[k++] = 0; r[k++] = 0;
    memcpy(r + k, qname, sizeof qname); k += (int)sizeof qname;
    r[k++] = 0; r[k++] = 1; r[k++] = 0; r[k++] = 1;
    r[k++] = 0xC0; r[k++] = 12; r[k++] = 0; r[k++] = 1; r[k++] = 0; r[k++] = 1; r[k++] = 0; r[k++] = 0; r[k++] = 1; r[k++] = 0;
    r[k++] = 0; r[k++] = 4; r[k++] = 10; r[k++] = 20; r[k++] = 30; r[k++] = 40;
    if (k > max) return -1;
    memcpy(buf, r, (size_t)k);
    memcpy(src_ip, net_dns, 4); *src_port = 53;
    return k;
}

int main(void)
{
    uint8_t ip[4] = { 0, 0, 0, 0 };
    /* la funcion pura */
    CK(dns_ip_literal("192.168.1.99", ip) && ip[0] == 192 && ip[1] == 168 && ip[2] == 1 && ip[3] == 99);
    CK(dns_ip_literal("0.0.0.0", ip) && dns_ip_literal("255.255.255.255", ip) && ip[3] == 255);
    CK(dns_ip_literal("10.0.2.2", ip) && ip[0] == 10 && ip[3] == 2);
    static const char *const malas[] = { "", "1.2.3", "1.2.3.4.5", "256.1.1.1", "1.2.3.4a", "1..2.3", ".1.2.3", "1.2.3.", "1.2.3.1000",
                                         "0001.2.3.4", "a.b.c.d", "3com.com", "1.2.3.4 ", " 1.2.3.4", "1.2.3.-4", "servidor.lan" };
    for (unsigned i = 0; i < sizeof malas / sizeof malas[0]; i++) {
        uint8_t o[4] = { 7, 7, 7, 7 };
        CK(!dns_ip_literal(malas[i], o) && o[0] == 7 && o[3] == 7);           /* y no toca la salida */
        if (dns_ip_literal(malas[i], o)) fprintf(stderr, "  acepto \"%s\"\n", malas[i]);
    }
    CK(!dns_ip_literal(0, ip));
    /* dns_resolve: con una IP no sale ningun paquete */
    enviados = 0; memset(ip, 0, 4);
    CK(dns_resolve("192.168.1.99", ip, 3000) == 1 && ip[0] == 192 && ip[3] == 99 && enviados == 0);
    /* con un nombre si, y la respuesta se lee */
    enviados = 0; memset(ip, 0, 4);
    CK(dns_resolve("ejemplo.com", ip, 3000) == 1 && enviados == 1 && ip[0] == 10 && ip[1] == 20 && ip[2] == 30 && ip[3] == 40);
    printf("[dns_ip_411] %d comprobaciones, %d fallos\n", n, fallos);
    return fallos ? 1 : 0;
}
