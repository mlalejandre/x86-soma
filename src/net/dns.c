#include <stdint.h>

#include "console.h"
#include "rng.h"
#include "dns.h"
#include "net.h"
#include "udp.h"
#include "idt.h"
#include "mem.h"
#include "vpn.h"                            /* SOMA_371_VPN: con la VPN, el DNS del perfil (por el tunel) */
#include "dns_ip.h"                         /* SOMA_411_DNS_IP */
#include "dns_proto.h"                      /* SOMA_340_RED_HOSTIL: la respuesta se lee con una funcion pura probada con datos hostiles */


#define DNS_PORT          53
#define DNS_LOCAL_PORT    40053


uint8_t net_dns[4] = { 10, 0, 2, 3 };
uint8_t net_dns2[4];                        /* SOMA_1110_COLA_WIFI: el segundo que da el router (DHCP); a cero, no hay. Se le pregunta cuando el primero no contesta a la primera */

/* PARCHE 031: el ID de consulta era secuencial (0x1000, 0x1001, ...) y el puerto local fijo: cualquiera que pudiera enviar
 * paquetes al sistema podia falsificar una respuesta DNS y redirigir al navegador. Ahora ID y puerto local son impredecibles
 * y solo se aceptan respuestas que vienen del servidor DNS y de su puerto 53. */
/* SOMA_192: el ID y el puerto salian de un xorshift de 32 bits sembrado con el tiempo de arranque (adivinable). Ahora, del
 * generador unico del nucleo (rng.h). */
static uint32_t dns_rand(void) { return rng_u32(); }


static const uint8_t *dns_otro(const uint8_t *srv) { return !vpn_dns() && !memcmp(srv, net_dns, 4) && (net_dns2[0] | net_dns2[1] | net_dns2[2] | net_dns2[3]) ? net_dns2 : srv; }      /* con la VPN, solo el del tunel */
static void wr16(uint8_t *p, uint16_t v)
{
    p[0] = (uint8_t)(v >> 8);
    p[1] = (uint8_t)v;
}


static int dns_build_query(const char *name, uint16_t id, uint8_t *q, int cap)
{
    int n = 0;

    wr16(q + 0, id);
    wr16(q + 2, 0x0100);        /* recursion deseada */
    wr16(q + 4, 1);             /* QDCOUNT */
    wr16(q + 6, 0);
    wr16(q + 8, 0);
    wr16(q + 10, 0);

    n = DNS_HEADER_LEN;

    int label_pos = n++;
    int count = 0;

    for (const char *p = name; ; ++p) {

        if (*p == '.' || *p == '\0') {

            if (count == 0) {
                return -1;
            }

            q[label_pos] = (uint8_t)count;

            if (*p == '\0') {
                break;
            }

            if (n >= cap - 6) {
                return -1;
            }

            label_pos = n++;
            count = 0;

        } else {

            if (count >= 63 || n >= cap - 6) {
                return -1;
            }

            q[n++] = (uint8_t)*p;
            ++count;
        }
    }

    q[n++] = 0;
    wr16(q + n, DNS_TYPE_A);
    n += 2;
    wr16(q + n, DNS_CLASS_IN);
    n += 2;

    return n;
}


static int dns_resolve_unlocked(const char *name, uint8_t *ip_out, uint32_t timeout_ms)
{
    uint16_t lport = (uint16_t)(20000u + dns_rand() % 40000u);
    if (udp_bind(lport) != 0) {
        kprint("DNS: cannot bind local port\n");
        return 0;
    }

    uint32_t per_try = timeout_ms / 3;
    if (per_try < 1000) {
        per_try = 1000;
    }

    int ok = 0;
    uint8_t query[256];
    uint8_t resp[512];
    uint8_t from_ip[4];
    uint16_t from_port;

    for (int attempt = 0; attempt < 3 && !ok; ++attempt) {
        uint16_t id = (uint16_t)(dns_rand() >> 8);
        int qlen = dns_build_query(name, id, query, sizeof(query));

        if (qlen < 0) {
            kprint("DNS: invalid name\n");
            udp_unbind(lport);
            return 0;
        }

        const uint8_t *srv = vpn_dns() ? vpn_dns() : attempt & 1 ? dns_otro(net_dns) : net_dns;      /* SOMA_1110 */
        if (udp_sendto(srv, DNS_PORT, lport, query,
                       (uint16_t)qlen) != 0)
        {
            kprint("DNS: send failed\n");
            continue;
        }

        for (int tries = 0; tries < 4 && !ok; ++tries) {

            int len = udp_recvfrom(lport, resp, sizeof(resp),
                                   from_ip, &from_port, per_try);

            if (len <= 0) {
                break;
            }

            if (from_port != DNS_PORT || memcmp(from_ip, srv, 4) != 0) {
                continue;       /* no viene del servidor DNS configurado */
            }

            uint16_t rcode = 0;
            int r = dns_respuesta_a(resp, len, id, ip_out, &rcode);
            if (r == DNS_R_AJENA) {
                continue;       /* respuesta ajena: seguir esperando */
            }
            if (r != DNS_R_OK && !vpn_dns() && srv != net_dns) break;         /* SOMA_1110: el de reserva no decide que no existe */
            if (r == DNS_R_ERROR) {
                kprint("DNS: server error, rcode=");
                kprint_dec(rcode);
                kprint("\n");
                udp_unbind(lport);
                return 0;
            }
            ok = r == DNS_R_OK;

            if (!ok) {
                kprint("DNS: no A record in response\n");
                udp_unbind(lport);
                return 0;
            }
        }
    }

    if (!ok) {
        kprint("DNS: timeout\n");
    }

    udp_unbind(lport);

    return ok;
}



int dns_resolve(const char *name, uint8_t *ip_out, uint32_t timeout_ms)
{
    if (dns_ip_literal(name, ip_out)) return 1;    /* SOMA_411_DNS_IP: una IP escrita no se pregunta al DNS */
    net_client_lock();
    int r = dns_resolve_unlocked(name, ip_out, timeout_ms);
    net_client_unlock();
    return r;
}

/* SOMA_1101_RED_SIN_ESPERAS: preguntar sin esperar. La primera llamada manda la pregunta y las siguientes miran si ha llegado: 1 resuelto, 0 todavia no,
 * -1 no existe o no contesta. Con dns_resolve, el navegador entero (descargas incluidas) se paraba en cada servidor nuevo hasta que contestaba el DNS, y una
 * portada usa veinte. Lo ya resuelto vale 60 s; lo fallido, 5. Cada pregunta, con su puerto y su identificador al azar (PARCHE 031). */
#define DNSQ_N 64                                                       /* SOMA_1110: eran 32 */
static struct dnsq { char n[254]; uint8_t est, veces, ip[4], srv[4]; uint16_t id, puerto; uint32_t t0, t; } dnsq[DNSQ_N];   /* est: 0 libre, 1 preguntando, 2 resuelto, 3 fallido */
uint64_t timer_get_uptime_ms(void);
static uint32_t dns_rep; uint32_t dns_repetidas(void) { return dns_rep; }       /* SOMA_1108 */
static uint32_t dns_tn, dns_ts, dns_tm;                                  /* SOMA_1110: respuestas, lo que tardaron desde la primera pregunta (suma y la peor, ms); hasta que llegan, no hasta que alguien las mira */
void dns_tardanza(uint32_t *n, uint32_t *media, uint32_t *peor) { *n = dns_tn; *media = dns_tn ? dns_ts / dns_tn : 0; *peor = dns_tm; dns_tn = dns_ts = dns_tm = 0; }
static void dnsq_manda(struct dnsq *q)
{
    if (q->veces) dns_rep++;
    uint8_t b[300]; if (!q->veces) q->id = (uint16_t)(dns_rand() >> 8); q->veces++;      /* al repetir, el mismo: asi vale cualquiera de las respuestas */ q->t = (uint32_t)timer_get_uptime_ms();
    int k = dns_build_query(q->n, q->id, b, sizeof b); if (k > 0) (void)udp_sendto(q->veces & 1 ? q->srv : dns_otro(q->srv), DNS_PORT, q->puerto, b, (uint16_t)k);      /* SOMA_1110: una vez a cada uno */
}
static void dnsq_acaba(struct dnsq *q, int est) { if (q->puerto) udp_unbind(q->puerto); q->puerto = 0; q->est = (uint8_t)est; q->t = (uint32_t)timer_get_uptime_ms(); }
int dns_ya(const char *name, uint8_t *ip_out)
{
    if (dns_ip_literal(name, ip_out)) return 1;
    uint32_t now = (uint32_t)timer_get_uptime_ms(), l = 0; const uint8_t *srv = vpn_dns() ? vpn_dns() : net_dns;
    while (name[l]) if (++l > 253) return -1;
    struct dnsq *q = 0, *v = 0; uint32_t nv = 0;
    for (int i = 0; i < DNSQ_N; i++) {
        struct dnsq *e = &dnsq[i];
        if (e->est >= 2 && now - e->t > (e->est == 2 ? 60000u : 5000u)) e->est = 0;
        if (e->est == 1 && now - e->t0 > 8000u) dnsq_acaba(e, 3);       /* quien preguntaba se fue */
        if (e->est && !memcmp(e->srv, srv, 4) && !memcmp(e->n, name, l + 1u)) q = e;
        uint32_t ne = !e->est ? 0xFFFFFFFFu : e->est == 1 ? 0 : 1u + now - e->t; if (!v || ne > nv) { v = e; nv = ne; }      /* un hueco libre; si no, el resuelto hace mas tiempo */
    }
    if (!q) {
        if (v->est == 1) return 0;                                      /* todos los huecos preguntando: que lo intente luego */
        q = v; memset(q, 0, sizeof *q); memcpy(q->n, name, l + 1u); memcpy(q->srv, srv, 4);
        uint8_t b[300]; if (dns_build_query(name, 0, b, sizeof b) < 0) return -1;
        uint16_t p = 0; for (int i = 0; i < 4 && !p; i++) { uint16_t x = (uint16_t)(20000u + dns_rand() % 40000u); if (udp_bind(x) == 0) p = x; }
        if (!p) { q->est = 0; return 0; }
        q->puerto = p; q->est = 1; q->t0 = now; dnsq_manda(q); return 0;
    }
    if (q->est == 2) { memcpy(ip_out, q->ip, 4); return 1; }
    if (q->est == 3) return -1;
    uint8_t r[512], de[4]; uint16_t dp; int n;
    for (int i = 0; i < 4 && (n = udp_recvfrom(q->puerto, r, sizeof r, de, &dp, 0)) > 0; i++) {
        if (dp != DNS_PORT || (memcmp(de, q->srv, 4) && (q->veces < 2 || memcmp(de, dns_otro(q->srv), 4)))) continue;      /* solo de quien se ha preguntado */
        uint16_t rc = 0; int k = dns_respuesta_a(r, n, q->id, q->ip, &rc);
        if (k == DNS_R_AJENA) continue;
        if (k != DNS_R_OK && memcmp(de, q->srv, 4)) continue;                  /* que el de reserva no lo conozca no vale: puede ser un nombre de casa */
        { uint32_t t = udp_llego_ms - q->t0; dns_tn++; dns_ts += t; if (t > dns_tm) dns_tm = t; }
        dnsq_acaba(q, k == DNS_R_OK ? 2 : 3); if (k != DNS_R_OK) return -1;
        memcpy(ip_out, q->ip, 4); return 1;
    }
    if (now - q->t0 >= 5000u) { dnsq_acaba(q, 3); return -1; }
    { static const uint16_t E[5] = { 250, 500, 1000, 1500, 1500 }; if (q->veces < 5 && now - q->t >= E[q->veces - 1]) dnsq_manda(q); }      /* SOMA_1108: a los 0,25, 0,75, 1,75 y 3,25 s */
    return 0;
}
