/* SOMA_371_VPN: cliente WireGuard de prueba en el anfitrion con wg_core.c: saludo con wireguard-go real, ping y UDP por el tunel.
 * uso: wg_cli_371 archivo.conf ip_destino [puerto_udp] */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <poll.h>
#include "wg_core.h"
static void rng(uint8_t *d, size_t n) { int f = open("/dev/urandom", O_RDONLY); if (read(f, d, n) != (ssize_t)n) exit(9); close(f); }
static uint64_t ms(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (uint64_t)t.tv_sec * 1000 + t.tv_nsec / 1000000; }
static uint16_t csum(const uint8_t *p, int n, uint32_t s) { for (int i = 0; i + 1 < n; i += 2) s += (uint32_t)p[i] << 8 | p[i + 1]; if (n & 1) s += (uint32_t)p[n - 1] << 8; while (s >> 16) s = (s & 0xffff) + (s >> 16); return (uint16_t)~s; }
static int ipv4(uint8_t *b, int proto, const uint8_t src[4], const uint8_t dst[4], int plen)
{
    memset(b, 0, 20); b[0] = 0x45; int t = 20 + plen; b[2] = t >> 8; b[3] = t; b[4] = 0x12; b[5] = 0x34; b[8] = 64; b[9] = proto;
    memcpy(b + 12, src, 4); memcpy(b + 16, dst, 4); uint16_t c = csum(b, 20, 0); b[10] = c >> 8; b[11] = c; return t;
}
int main(int argc, char **argv)
{
    static char txt[8192]; FILE *f = fopen(argv[1], "r"); size_t n = fread(txt, 1, sizeof txt - 1, f); txt[n] = 0; fclose(f);
    struct wg_conf c; char err[128];
    if (wg_conf_lee(txt, &c, err, sizeof err)) { printf("CONF_ERR %s\n", err); return 1; }
    printf("CONF_OK %s:%u perm=%d mtu=%d ka=%u\n", c.endpoint, c.puerto, c.nperm, c.mtu, c.keepalive);
    uint8_t dst[4]; inet_pton(AF_INET, argv[2], dst);
    int s = socket(AF_INET, SOCK_DGRAM, 0);
    struct sockaddr_in sa = { .sin_family = AF_INET, .sin_port = htons(c.puerto) }; inet_pton(AF_INET, c.endpoint, &sa.sin_addr);
    connect(s, (struct sockaddr *)&sa, sizeof sa);
    static struct wg w; wg_inicia(&w, &c, rng);
    uint8_t m[2048], ip[2048], out[2048]; uint32_t on;
    struct timespec rt; clock_gettime(CLOCK_REALTIME, &rt);
    uint8_t tai[12]; wg_tai64n((uint64_t)rt.tv_sec, (uint32_t)rt.tv_nsec, tai);
    int k = wg_saludo(&w, ms(), tai, m); send(s, m, k, 0);
    int listo = 0, pings = 0, udp = 0, rep = 0, malos = 0;
    uint64_t t0 = ms(); int seq = 0; int fase = 0;
    while (ms() - t0 < 8000) {
        struct pollfd p = { s, POLLIN, 0 };
        if (poll(&p, 1, 100) > 0) {
            int r = recv(s, m, sizeof m, 0);
            int e = wg_recibe(&w, m, r, ms(), out, &on);
            if (e == WG_LISTO) { listo = 1; printf("HS_OK\n"); }
            if (e == WG_IP) {
                if (out[9] == 1 && out[20] == 0 && !memcmp(out + 12, dst, 4)) { pings++; printf("PING_OK seq=%d\n", out[27]); }
                if (out[9] == 17) { udp++; printf("UDP_OK %.*s\n", (int)on - 28, out + 28); }
            }
            /* repeticion: el mismo paquete otra vez no puede volver a pasar */
            if (e == WG_IP && !rep) { rep = 1; if (wg_recibe(&w, m, r, ms(), out, &on) != WG_NADA) malos++; else printf("REPLAY_OK\n"); }
            /* paquete manipulado */
            if (e == WG_IP && rep == 1) { rep = 2; m[r - 1] ^= 1; if (wg_recibe(&w, m, r, ms(), out, &on) != WG_NADA) malos++; else printf("TAMPER_OK\n"); }
        }
        if (listo && fase < 6 && ms() - t0 > 300u * (unsigned)fase) {
            uint8_t *q = ip + 20; int pl;
            if (fase % 2 == 0) { memset(q, 0, 64); q[0] = 8; q[6] = 0; q[7] = seq++; memcpy(q + 8, "soma-vpn-prueba-icmp", 20); uint16_t cs = csum(q, 64, 0); q[2] = cs >> 8; q[3] = cs; pl = 64; ipv4(ip, 1, c.dir, dst, pl); }
            else if (argc > 3) { int port = atoi(argv[3]); const char *msg = "hola por el tunel"; int ml = strlen(msg); q[0] = 0x9c; q[1] = 0x40; q[2] = port >> 8; q[3] = port; q[4] = (8 + ml) >> 8; q[5] = 8 + ml; q[6] = q[7] = 0; memcpy(q + 8, msg, ml); pl = 8 + ml; ipv4(ip, 17, c.dir, dst, pl); }
            else { fase++; continue; }
            int t = 20 + pl; int z = wg_cifra(&w, ip, t, ms(), m, sizeof m); if (z > 0) send(s, m, z, 0);
            fase++;
        }
        if (pings >= 3 && (argc <= 3 || udp >= 3)) break;
    }
    /* keepalive */
    int z = wg_cifra(&w, ip, 0, ms(), m, sizeof m); if (z == 32) { send(s, m, z, 0); printf("KEEPALIVE_OK\n"); }
    printf("FIN hs=%d pings=%d udp=%d malos=%d env=%llu rec=%llu\n", listo, pings, udp, malos, (unsigned long long)w.paquetes_env, (unsigned long long)w.paquetes_rec);
    return !(listo && pings >= 3 && !malos);
}
