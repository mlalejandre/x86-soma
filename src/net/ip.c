#include "cortafuegos.h"   /* SOMA_611_CORTAFUEGOS */
#pragma weak cf_permite
#pragma weak cf_sigilo
#pragma weak cf_bloqueado_cerrado
#include <stdint.h>

#include "console.h"
#include "io.h"
#include "ip.h"
#include "mem.h"
#include "net.h"
#include "udp.h"
#include "tcp.h"
#include "virtio_net.h"
#include "vpn.h"                      /* SOMA_371_VPN */


#define ETH_HLEN          14
#define IP_HLEN           20
#define IP_MTU            1500
#define ETHERTYPE_IPV4    0x0800

#define IP_PROTO_ICMP     1

#define ICMP_ECHO_REPLY   0
#define ICMP_ECHO_REQUEST 8
#define ICMP_HLEN         8

#define PING_ID           0x534F
#define PING_DATA_LEN     32

/* Aproximacion bajo QEMU/TCG: ~1 tick de TSC por ns. */
extern uint64_t tsc_ticks_per_ms;
#define TSC_PER_MS        tsc_ticks_per_ms
#define TSC_PER_US        (tsc_ticks_per_ms / 1000ULL > 0 ? tsc_ticks_per_ms / 1000ULL : 1ULL)


uint8_t net_netmask[4] = { 255, 255, 255, 0 };   /* PARCHE 081: la fija DHCP */

static uint16_t ip_ident;

/* SOMA_450_RED_SIN_FRENAR: las ultimas respuestas de ping (quien espera ya no tiene el cerrojo de los clientes: dos pings a la vez
 * no se pisan la respuesta) */
#define PING_R 8
static struct { uint16_t seq, len; uint8_t ttl, from[4]; } ping_r[PING_R];
static volatile uint32_t ping_rn;


static uint16_t rd16(const uint8_t *p)
{
    return (uint16_t)(((uint16_t)p[0] << 8) | p[1]);
}


static void wr16(uint8_t *p, uint16_t v)
{
    p[0] = (uint8_t)(v >> 8);
    p[1] = (uint8_t)v;
}


uint16_t ip_checksum(const void *data, uint16_t len)
{
    const uint8_t *p = (const uint8_t *)data;
    uint32_t sum = 0;

    while (len > 1) {
        sum += (uint32_t)(((uint32_t)p[0] << 8) | p[1]);
        p += 2;
        len = (uint16_t)(len - 2);
    }

    if (len == 1) {
        sum += (uint32_t)p[0] << 8;
    }

    while (sum >> 16) {
        sum = (sum & 0xFFFF) + (sum >> 16);
    }

    return (uint16_t)~sum;
}


/* Construye y envia un datagrama IPv4 a una MAC ya conocida. */
static int ip_send_to_mac(
    const uint8_t *dst_mac,
    const uint8_t *dst_ip,
    uint8_t proto,
    const void *payload,
    uint16_t plen
)
{
    if (plen > (IP_MTU - IP_HLEN)) {
        return -1;
    }

    uint8_t f[ETH_HLEN + IP_MTU];

    memcpy(f, dst_mac, 6);
    memcpy(f + 6, net_mac, 6);
    wr16(f + 12, ETHERTYPE_IPV4);

    uint8_t *ip = f + ETH_HLEN;

    ip[0] = 0x45;                           /* IPv4, IHL = 5 */
    ip[1] = 0;                              /* TOS */
    wr16(ip + 2, (uint16_t)(IP_HLEN + plen));
    wr16(ip + 4, ip_ident++);
    wr16(ip + 6, 0x4000);                   /* Don't Fragment */
    ip[8] = 64;                             /* TTL */
    ip[9] = proto;
    wr16(ip + 10, 0);
    memcpy(ip + 12, net_ip, 4);
    memcpy(ip + 16, dst_ip, 4);

    wr16(ip + 10, ip_checksum(ip, IP_HLEN));

    memcpy(ip + IP_HLEN, payload, plen);

    return virtio_net_send(f, (uint16_t)(ETH_HLEN + IP_HLEN + plen));
}


static int is_on_link(const uint8_t *ip)
{
    for (int i = 0; i < 4; ++i) {

        if ((ip[i] & net_netmask[i]) != (net_ip[i] & net_netmask[i])) {
            return 0;
        }
    }

    return 1;
}


int ip_send(
    const uint8_t *dst_ip,
    uint8_t proto,
    const void *payload,
    uint16_t len
)
{
    if (dst_ip[0] == 255 && dst_ip[1] == 255 && dst_ip[2] == 255 && dst_ip[3] == 255) {   /* PARCHE 081: difusion (DHCP) */
        static const uint8_t bc[6] = { 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF };
        return ip_send_to_mac(bc, dst_ip, proto, payload, len);
    }
    if (vpn_ruta(dst_ip)) return vpn_envia(dst_ip, proto, payload, len);   /* SOMA_371_VPN: por el tunel */
    const uint8_t *next_hop = is_on_link(dst_ip) ? dst_ip : net_gateway;

    uint8_t mac[6];

    if (!arp_resolve(next_hop, mac, 1500)) {
        kprint("IP: ARP failed for next hop ");
        kprint_ip(next_hop);
        kprint("\n");
        return -1;
    }

    return ip_send_to_mac(mac, dst_ip, proto, payload, len);
}


/* ---------------------------------------------------------------- */
/* ICMP                                                             */
/* ---------------------------------------------------------------- */

static void icmp_input(
    const uint8_t *src_mac,
    const uint8_t *src_ip,
    uint8_t ttl,
    const uint8_t *icmp,
    uint16_t len
)
{
    if (len < ICMP_HLEN) {
        return;
    }

    if (ip_checksum(icmp, len) != 0) {
        kprint("ICMP: bad checksum, dropped\n");
        return;
    }

    uint8_t type = icmp[0];

    if (type == ICMP_ECHO_REQUEST) {
        if (cf_permite && !cf_permite(CF_PING, src_ip)) return;                       /* SOMA_611_CORTAFUEGOS: sin contestar */

        uint8_t reply[IP_MTU - IP_HLEN];

        if (len > sizeof(reply)) {
            return;
        }

        memcpy(reply, icmp, len);

        reply[0] = ICMP_ECHO_REPLY;
        wr16(reply + 2, 0);
        wr16(reply + 2, ip_checksum(reply, len));

        kprint("ICMP: echo request from ");
        kprint_ip(src_ip);
        kprint(", replying\n");

        if (src_mac) ip_send_to_mac(src_mac, src_ip, IP_PROTO_ICMP, reply, len);
        else ip_send(src_ip, IP_PROTO_ICMP, reply, len);     /* SOMA_371_VPN: llego por el tunel, vuelve por el tunel */

        return;
    }

    if (type == ICMP_ECHO_REPLY && rd16(icmp + 4) == PING_ID) {

        uint32_t k = ping_rn % PING_R;                                  /* SOMA_450 */
        memcpy(ping_r[k].from, src_ip, 4); ping_r[k].seq = rd16(icmp + 6); ping_r[k].ttl = ttl; ping_r[k].len = len;
        __asm__ volatile ("" ::: "memory");
        ping_rn++;
    }
}


/* ---------------------------------------------------------------- */
/* IPv4                                                             */
/* ---------------------------------------------------------------- */

void ip_input(const uint8_t *frame, uint16_t len)
{
    if (len < ETH_HLEN + IP_HLEN) {
        return;
    }

    const uint8_t *ip = frame + ETH_HLEN;

    if ((ip[0] >> 4) != 4) {
        return;
    }

    uint16_t ihl = (uint16_t)((ip[0] & 0x0F) * 4);

    if (ihl < IP_HLEN) {
        return;
    }

    uint16_t total = rd16(ip + 2);

    if (total < ihl || total > (uint16_t)(len - ETH_HLEN)) {
        return;
    }

    if (ip_checksum(ip, ihl) != 0) {
        return;
    }

    /* Sin soporte de fragmentacion: descartar MF u offset != 0. */
    if ((rd16(ip + 6) & 0x3FFF) != 0) {
        return;
    }

    if (memcmp(ip + 16, net_ip, 4) != 0) {
        /* PARCHE 081: UDP de difusion o, sin direccion todavia, cualquier UDP (respuestas DHCP) */
        static const uint8_t bc[4] = { 255, 255, 255, 255 }, none[4] = { 0, 0, 0, 0 };
        if (ip[9] != 17 || (memcmp(ip + 16, bc, 4) != 0 && memcmp(net_ip, none, 4) != 0)) return;
    }

    if (ip[9] == IP_PROTO_ICMP) {
        icmp_input(frame + 6, ip + 12, ip[8], ip + ihl,
                   (uint16_t)(total - ihl));
    }

    if (ip[9] == 17) {
        udp_input(ip + 12, ip + 16, ip + ihl,
                  (uint16_t)(total - ihl));
    }

    if (ip[9] == 6) {
        tcp_input(ip + 12, ip + 16, ip + ihl,
                  (uint16_t)(total - ihl));
    }
}


/* SOMA_371_VPN: un paquete IP que salio descifrado del tunel (sin cabecera Ethernet). Las mismas comprobaciones que ip_input y
 * tiene que ir a la IP del tunel. */
void ip_entrada_tunel(const uint8_t *ip, uint16_t len)
{
    const uint8_t *yo = vpn_ip();
    if (!yo || len < IP_HLEN || (ip[0] >> 4) != 4) return;
    uint16_t ihl = (uint16_t)((ip[0] & 0x0F) * 4), total = rd16(ip + 2);
    if (ihl < IP_HLEN || total < ihl || total > len || ip_checksum(ip, ihl) != 0) return;
    if ((rd16(ip + 6) & 0x3FFF) != 0 || memcmp(ip + 16, yo, 4) != 0) return;
    if (ip[9] == IP_PROTO_ICMP) icmp_input(0, ip + 12, ip[8], ip + ihl, (uint16_t)(total - ihl));
    else if (ip[9] == 17) udp_input(ip + 12, ip + 16, ip + ihl, (uint16_t)(total - ihl));
    else if (ip[9] == 6) tcp_input(ip + 12, ip + 16, ip + ihl, (uint16_t)(total - ihl));
}


/* ---------------------------------------------------------------- */
/* Ping                                                             */
/* ---------------------------------------------------------------- */

/* SOMA_450_RED_SIN_FRENAR: el cerrojo de los clientes solo para enviar; la respuesta se espera sin el (antes se tenia hasta 2 s
 * y, mientras, ni el navegador ni el correo podian abrir una conexion ni preguntar al DNS). */
int icmp_ping_ex(const uint8_t *dst_ip, uint16_t seq, uint32_t timeout_ms, int quiet)
{
    uint8_t req[ICMP_HLEN + PING_DATA_LEN];

    req[0] = ICMP_ECHO_REQUEST;
    req[1] = 0;
    wr16(req + 2, 0);
    wr16(req + 4, PING_ID);
    wr16(req + 6, seq);

    for (int i = 0; i < PING_DATA_LEN; ++i) {
        req[ICMP_HLEN + i] = (uint8_t)('a' + (i % 26));
    }

    wr16(req + 2, ip_checksum(req, sizeof(req)));

    uint32_t vistas = ping_rn;

    net_client_lock();
    int e = ip_send(dst_ip, IP_PROTO_ICMP, req, sizeof(req));
    net_client_unlock();
    if (e != 0) {
        return -1;
    }

    uint64_t start = rdtsc();
    uint64_t limit = (uint64_t)timeout_ms * TSC_PER_MS;

    while ((rdtsc() - start) < limit) {

        net_wait_step();                                                /* duerme 1 ms si no llega nada */

        for (; vistas != ping_rn; vistas++) {
            uint32_t k = vistas % PING_R;
            if (ping_rn - vistas > PING_R) continue;                    /* se las salto: ya se han sobrescrito */
            if (ping_r[k].seq != seq || memcmp(ping_r[k].from, dst_ip, 4) != 0) continue;

            uint64_t us = (rdtsc() - start) / TSC_PER_US;
            if (!quiet) {
                kprint("Reply from ");
                kprint_ip(ping_r[k].from);
                kprint(": bytes=");
                kprint_dec((uint32_t)(ping_r[k].len - ICMP_HLEN));
                kprint(" ttl=");
                kprint_dec(ping_r[k].ttl);
                kprint(" seq=");
                kprint_dec(seq);
                kprint(" time~");
                kprint_dec((uint32_t)us);
                kprint("us\n");
            }
            return 1;
        }

        cpu_pause();
    }

    return 0;
}
int icmp_ping(const uint8_t *dst_ip, uint16_t seq, uint32_t timeout_ms)
{
    return icmp_ping_ex(dst_ip, seq, timeout_ms, 0);
}
