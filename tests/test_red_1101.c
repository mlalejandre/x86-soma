/* SOMA_1101_RED_SIN_ESPERAS: envio, cierre y DNS sin esperas de la pila REAL (src/net/tcp.c, dns.c, udp.c, ip.c, net.c) contra un servidor simulado a 15 ms de ida
 * y 15 de vuelta, con perdidas y con un reloj simulado: nada depende de la maquina donde corre.
 *   cc ... tests/test_red_1101.c tests/stubs_netif.c src/net/net.c src/net/ip.c src/net/udp.c src/net/tcp.c src/net/dns.c */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include "net.h"
#include "ip.h"
#include "tcp.h"
#include "udp.h"
#include "dns.h"
#include "tcp_policy.h"
#include "mutex.h"
#include "thread.h"
uint64_t tsc_ticks_per_ms = 1000000;
static uint64_t g_us = 1000000;
uint64_t timer_get_uptime_ms(void) { return g_us / 1000; }
void *kmalloc(size_t n) { return malloc(n ? n : 1); } void kfree(void *p) { free(p); }
void kheap_stats(size_t *u, size_t *f) { if (u) *u = 0; if (f) *f = 0; }
void pmm_get_stats(size_t *a, size_t *b, size_t *c) { if (a) *a = 0; if (b) *b = 0; if (c) *c = 0; }
void kprint(const char *s) { (void)s; } void kprint_dec(uint32_t v) { (void)v; } void kprint_ip(const uint8_t *p) { (void)p; } void kprint_mac(const uint8_t *p) { (void)p; } void kprint_hex32(uint32_t v) { (void)v; }
void kmutex_init(struct kmutex *m, const char *nm) { (void)m; (void)nm; } void kmutex_lock(struct kmutex *m) { (void)m; } void kmutex_unlock(struct kmutex *m) { (void)m; } int kmutex_trylock(struct kmutex *m) { (void)m; return 1; }
int kmutex_lock_timeout(struct kmutex *m, uint32_t t) { (void)m; (void)t; return 1; }
static struct tcb g_tcb = { .tid = 7 };
struct tcb *thread_current(void) { return &g_tcb; }
struct tcb *thread_create(const char *n, thread_func_t f, void *a) { (void)n; (void)f; (void)a; return &g_tcb; }
void thread_yield(void) { g_us += 5; } void thread_sleep(uint32_t ms) { g_us += (uint64_t)ms * 1000; }
int vfs_format_list_ext(char *o, uint32_t m, int x) { (void)o; (void)m; (void)x; return 0; }
int vfs_get_stats(void *a, void *b) { (void)a; (void)b; return 0; }
int vfs_read(const char *p, void *b, uint32_t m) { (void)p; (void)b; (void)m; return -1; }
int virtio_net_init(void) { return 1; }
static const uint8_t K_MAC[6] = { 0x52, 0x54, 0, 0x12, 0x34, 0x56 }, PMAC[6] = { 0x52, 0x55, 10, 0, 2, 2 }, PEER[4] = { 10, 0, 2, 2 };
const uint8_t *virtio_net_mac(void) { return K_MAC; }
void virtio_net_stats(uint32_t *a, uint32_t *b, uint64_t *c, uint64_t *d) { (void)a; (void)b; (void)c; (void)d; }
uint32_t rng_u32(void) { static uint32_t x = 2463534242u; x ^= x << 13; x ^= x >> 17; x ^= x << 5; return x; }
uint64_t rng_u64(void) { return ((uint64_t)rng_u32() << 32) | rng_u32(); } void rng_add_event(uint64_t v) { (void)v; }

static int fails, checks;
#define CK(c, ...) do { checks++; if (!(c)) { fails++; printf("FALLO: " __VA_ARGS__); printf("\n"); } } while (0)
static uint64_t S = 88172645463325252ULL; static uint32_t rnd(void) { S ^= S << 13; S ^= S >> 7; S ^= S << 17; return (uint32_t)(S >> 11); }
static uint16_t cks(const uint8_t *d, int n, uint32_t s) { for (int i = 0; i + 1 < n; i += 2) s += (uint32_t)(d[i] << 8 | d[i + 1]); if (n & 1) s += (uint32_t)d[n - 1] << 8; while (s >> 16) s = (s & 0xFFFF) + (s >> 16); return (uint16_t)~s; }
static void w16(uint8_t *p, uint16_t v) { p[0] = (uint8_t)(v >> 8); p[1] = (uint8_t)v; }
static void w32(uint8_t *p, uint32_t v) { w16(p, (uint16_t)(v >> 16)); w16(p + 2, (uint16_t)v); }
static uint16_t r16(const uint8_t *p) { return (uint16_t)(p[0] << 8 | p[1]); }
static uint32_t r32(const uint8_t *p) { return (uint32_t)r16(p) << 16 | r16(p + 2); }

/* la red: tramas en vuelo en los dos sentidos */
#define ON 15000u
struct tr { uint64_t t; int n; uint8_t b[1600]; };
static struct tr A[4096], B[4096]; static uint32_t ah, at_, bh, bt; static uint32_t PIERDE;   /* A: hacia SOMA; B: hacia el servidor. PIERDE: por mil */
static void a_soma(const uint8_t *f, int n) { if (PIERDE && rnd() % 1000 < PIERDE) return; struct tr *x = &A[at_++ % 4096]; x->t = g_us + ON; x->n = n; memcpy(x->b, f, (size_t)n); }
static void servidor(const uint8_t *f, int n);
static void red(void) { while (bh != bt && B[bh % 4096].t <= g_us) { struct tr *x = &B[bh++ % 4096]; servidor(x->b, x->n); } }
int virtio_net_poll(void *o, uint16_t max, uint16_t *len) { red(); if (ah == at_ || A[ah % 4096].t > g_us) return 0; struct tr *x = &A[ah++ % 4096]; int n = x->n > max ? max : x->n; memcpy(o, x->b, (size_t)n); *len = (uint16_t)n; return 1; }
static int g_pierde_syn;
int virtio_net_send(const void *f, uint16_t n)
{
    const uint8_t *p = f;
    if (n >= 42 && p[12] == 8 && p[13] == 6 && p[21] == 1) {                /* ARP: quien tiene esta IP */
        struct tr *x = &A[at_++ % 4096]; x->t = g_us; x->n = 42; uint8_t *a = x->b; memcpy(a, K_MAC, 6); memcpy(a + 6, PMAC, 6); memcpy(a + 12, p + 12, 8); w16(a + 20, 2); memcpy(a + 22, PMAC, 6); memcpy(a + 28, p + 38, 4); memcpy(a + 32, K_MAC, 6); memcpy(a + 38, net_ip, 4); return 1;
    }
    if (n < 34 || p[12] != 8 || p[13]) return 1;
    if (g_pierde_syn && p[23] == 6 && p[34 + 13] == 2) { g_pierde_syn--; return 1; }
    if (PIERDE && rnd() % 1000 < PIERDE) return 1;
    struct tr *x = &B[bt++ % 4096]; x->t = g_us + ON; x->n = n; memcpy(x->b, f, n); return 1;
}
static uint8_t g_de[4];                                                  /* a quien se pregunto el nombre */
static void manda(uint8_t proto, uint8_t *l4, int n)
{
    uint8_t f[1600]; memcpy(f, K_MAC, 6); memcpy(f + 6, PMAC, 6); w16(f + 12, 0x0800); uint8_t *ip = f + 14; memset(ip, 0, 20); ip[0] = 0x45; w16(ip + 2, (uint16_t)(20 + n)); ip[8] = 64; ip[9] = proto;
    const uint8_t *de = proto == 17 ? g_de : PEER;
    memcpy(ip + 12, de, 4); memcpy(ip + 16, net_ip, 4); w16(ip + 10, cks(ip, 20, 0));
    int co = proto == 6 ? 16 : 6; w16(l4 + co, 0); uint32_t s = proto + (uint32_t)n; for (int i = 0; i < 4; i += 2) s += (uint32_t)r16(ip + 12 + i) + r16(ip + 16 + i);
    w16(l4 + co, cks(l4, n, s)); memcpy(ip + 20, l4, (size_t)n); a_soma(f, 34 + n);
}
/* el servidor TCP: recibe en orden, contesta ACK (retrasado 40 ms si se pide), se puede quedar sin ventana */
static struct { uint16_t cli; uint32_t rcv, nxt; uint8_t *d; uint32_t n; uint32_t wnd; int fin, cierra, syn, rst; uint32_t segs; } P;
static void tcp_a(uint8_t fl, const void *d, int n) { uint8_t t[1500]; memset(t, 0, 20); w16(t, 443); w16(t + 2, P.cli); w32(t + 4, P.nxt); w32(t + 8, P.rcv); t[12] = 0x50; t[13] = fl; w16(t + 14, (uint16_t)P.wnd); int h = 20; if (fl & 2) { t[12] = 0x60; t[20] = 2; t[21] = 4; w16(t + 22, 1460); h = 24; } if (n) memcpy(t + h, d, (size_t)n); manda(6, t, h + n); P.nxt += (uint32_t)n + (fl & 2 ? 1u : 0u) + (fl & 1); }
static int g_dns_calla, g_dns_no, g_dns_n, g_dns1_mudo, g_dns2_n;
static void servidor(const uint8_t *f, int n)
{
    const uint8_t *ip = f + 14, *l = ip + 20;
    if (ip[9] == 17) {
        g_dns_n++; memcpy(g_de, ip + 16, 4); if (g_de[3] == 4) g_dns2_n++; else if (g_dns1_mudo) return;
        if (g_dns_calla) { g_dns_calla--; return; }
        const uint8_t *q = l + 8; int qn = r16(l + 4) - 8; uint8_t u[600]; w16(u, 53); w16(u + 2, r16(l)); memcpy(u + 8, q, (size_t)qn); u[10] = 0x81; u[11] = g_dns_no ? 0x83 : 0x80; int k = 8 + qn;
        if (!g_dns_no) { w16(u + 8 + 6, 1); static const uint8_t r[] = { 0xC0, 12, 0, 1, 0, 1, 0, 0, 1, 0, 0, 4, 93, 184, 216, 34 }; memcpy(u + k, r, 16); k += 16; }
        w16(u + 4, (uint16_t)k); manda(17, u, k); return;
    }
    if (ip[9] != 6) return;
    uint32_t seq = r32(l + 4); uint8_t fl = l[13]; int h = (l[12] >> 4) * 4, pl = r16(ip + 2) - 20 - h; (void)n;
    if (fl & 4) { P.rst++; return; }
    if (fl & 2) { if (!P.syn || P.cli != r16(l)) { P.cli = r16(l); P.rcv = seq + 1; P.nxt = 9000; P.syn = 1; } else P.nxt = 9000; tcp_a(0x12, 0, 0); P.nxt = 9001; return; }
    if (r16(l) != P.cli) return;
    if (pl > 0 || (fl & 1)) {
        P.segs++;
        if (seq == P.rcv && (uint32_t)pl <= P.wnd) { if (pl) { P.d = realloc(P.d, P.n + (uint32_t)pl); memcpy(P.d + P.n, l + h, (size_t)pl); P.n += (uint32_t)pl; P.rcv += (uint32_t)pl; } if (fl & 1) { P.rcv++; P.fin = 1; } }
        if (P.fin && P.cierra == 1) { tcp_a(0x11, 0, 0); P.cierra = 2; } else tcp_a(0x10, 0, 0);
    }
}
static void anda(uint32_t ms) { uint64_t f = g_us + (uint64_t)ms * 1000; while (g_us < f) { while (net_poll()) { } g_us += 1000; } }
static int abre(void) { free(P.d); memset(&P, 0, sizeof P); P.wnd = 60000; P.cierra = 1; int h = tcp_connect_start(PEER, 443); uint64_t f = g_us + 9000000; int r = 0; while (h >= 0 && g_us < f && !(r = tcp_connect_mira(h))) anda(1); return r == 1 ? h : -1; }
static int en_uso(void) { int u; tcp_get_stats(0, 0, 0, &u); return u; }

int main(void)
{
    memcpy(net_ip, (uint8_t[]){ 10, 0, 2, 15 }, 4);
    memcpy(net_dns, (uint8_t[]){ 10, 0, 2, 3 }, 4);
    int h = abre(); CK(h >= 0, "no conecta");
    /* 1. cien peticiones seguidas no cuestan tiempo */
    uint64_t t0 = g_us; char q[300]; memset(q, 'q', sizeof q); for (int i = 0; i < 100; i++) CK(tcp_send_ya(h, q, 300) == 300, "peticion %d", i);
    CK(g_us - t0 < 3000, "cien envios han tardado %u us", (unsigned)(g_us - t0)); anda(400); CK(P.n == 30000, "han llegado %u de 30000", P.n); CK(!tcp_pendiente(), "sigue algo pendiente");
    CK(!(tcp_listos(7) >> h & 1), "listos sin datos"); tcp_a(0x18, "hola", 4); anda(40); CK(tcp_listos(7) >> h & 1, "listos con datos"); char r[8]; CK(tcp_recv(h, r, 8, 0) == 4 && !memcmp(r, "hola", 4), "recibir");
    /* 2. cerrar no espera, y la ranura se libera sola */
    t0 = g_us; int u = en_uso(); tcp_close_ya(h); CK(g_us - t0 < 1000 && tcp_owner(h) == 0, "cerrar espera"); anda(200); CK(P.fin && en_uso() == u - 1, "el cierre no ha acabado (fin %d, en uso %d)", P.fin, en_uso());
    /* 3. 400 KB con un 3 % de perdidas en los dos sentidos: llegan enteros */
    for (int v = 0; v < 6; v++) {
        PIERDE = 0; h = abre(); CK(h >= 0, "no conecta (%d)", v); PIERDE = v < 3 ? 30 : 100; uint32_t T = 400000, k = 0; uint8_t *d = malloc(T); for (uint32_t i = 0; i < T; i++) d[i] = (uint8_t)(i * 131 + (i >> 9));
        t0 = g_us; while (k < T && g_us - t0 < 300000000ull) { int n = tcp_send_ya(h, d + k, T - k > 16384 ? 16384 : T - k); if (n < 0) break; k += (uint32_t)n; anda(1); }
        tcp_close_ya(h); CK(k == T, "se corta en %u (%d)", k, v); anda(40000); CK(P.n == T && !memcmp(P.d, d, T), "llegan %u de %u o mal (%d)", P.n, T, v); free(d); PIERDE = 0; anda(6000);
    }
    /* 4. ventana cerrada: espera, sondea y sigue */
    h = abre(); P.wnd = 0; CK(tcp_send_ya(h, q, 300) == 300, "ventana"); anda(100); tcp_send_ya(h, q, 300); anda(3000); uint32_t antes = P.n; P.wnd = 60000; tcp_a(0x10, 0, 0); anda(300); CK(antes <= 300 && P.n == 600, "ventana cero: antes %u, despues %u", antes, P.n);
    /* 5. el bufer lleno devuelve 0 y no se pierde nada */
    P.wnd = 0; tcp_a(0x10, 0, 0); anda(40); { static uint8_t z[65536]; int n, s = 0; while ((n = tcp_send_ya(h, z, sizeof z)) > 0) s += n; CK(n == 0 && s == 131072, "lleno: %d tras %d", n, s); P.wnd = 60000; uint32_t a = P.n; tcp_a(0x10, 0, 0); anda(2000); CK(P.n - a == 131072, "del bufer lleno llegan %u", P.n - a); }
    /* 6. cerrar con datos sin leer corta (RST), y si el otro no cierra nunca se suelta igual */
    tcp_a(0x18, "x", 1); anda(40); tcp_close_ya(h); anda(40); CK(P.rst == 1, "sin RST"); h = abre(); P.cierra = 0; u = en_uso(); tcp_close_ya(h); anda(1000); CK(en_uso() == u, "aun se espera"); anda(5000); CK(en_uso() == u - 1, "no se suelta");
    /* 7. si el otro desaparece, no se queda para siempre */
    h = abre(); PIERDE = 1000; tcp_send_ya(h, q, 300); uint64_t f = g_us + 120000000ull; while (g_us < f && !(tcp_listos(7) >> h & 1)) anda(10); CK(tcp_recv(h, r, 8, 0) == TCP_ERR, "no se entera"); PIERDE = 0; tcp_close_ya(h);
    /* 8. un SYN perdido cuesta 0,3 s */
    g_pierde_syn = 1; t0 = g_us; h = abre(); CK(h >= 0 && g_us - t0 < 400000, "SYN perdido: %u ms", (unsigned)((g_us - t0) / 1000)); tcp_close_ya(h); anda(500);
    /* 9. DNS: pregunta sin esperar, recuerda, repite si se pierde y sabe decir que no */
    uint8_t ip[4]; t0 = g_us; CK(dns_ya("www.ejemplo.es", ip) == 0 && g_us - t0 < 3000, "dns espera"); CK(dns_ya("otro.ejemplo.es", ip) == 0, "dos a la vez"); anda(40);
    CK(dns_ya("www.ejemplo.es", ip) == 1 && ip[0] == 93 && ip[3] == 34, "dns no llega"); CK(dns_ya("otro.ejemplo.es", ip) == 1, "el segundo no llega"); int n = g_dns_n; CK(dns_ya("www.ejemplo.es", ip) == 1 && g_dns_n == n, "dns no recuerda");
    g_dns_calla = 1; CK(dns_ya("tarda.es", ip) == 0, "?"); t0 = g_us; int k; while (!(k = dns_ya("tarda.es", ip)) && g_us - t0 < 9000000) anda(1); CK(k == 1 && g_us - t0 < 400000, "repetida: %d en %u ms", k, (unsigned)((g_us - t0) / 1000));
    g_dns_no = 1; dns_ya("noexiste.es", ip); anda(40); CK(dns_ya("noexiste.es", ip) == -1, "deberia decir que no"); g_dns_no = 0;
    g_dns_calla = 99; t0 = g_us; while (!(k = dns_ya("mudo.es", ip)) && g_us - t0 < 9000000) anda(1); CK(k == -1 && g_us - t0 < 5200000, "mudo: %d en %u", k, (unsigned)((g_us - t0) / 1000)); g_dns_calla = 0;
    CK(dns_ya("1.2.3.4", ip) == 1 && ip[3] == 4, "una IP"); CK(dns_ya("..", ip) == -1, "nombre malo");
    for (int i = 0; i < 100; i++) { char nm[32]; snprintf(nm, sizeof nm, "h%d.es", i); int z = 0; t0 = g_us; while (!(z = dns_ya(nm, ip)) && g_us - t0 < 3000000) anda(1); CK(z == 1, "muchos nombres: %d", i); }
    /* 10. SOMA_1110: cuarenta nombres a la vez, y a todos se les pregunta ya: con 16 huecos, de la 17 en adelante esperaban a que contestaran las otras */
    anda(9000); n = g_dns_n; for (int i = 0; i < 40; i++) { char nm[32]; snprintf(nm, sizeof nm, "v%d.es", i); CK(dns_ya(nm, ip) == 0, "?"); } anda(20); CK(g_dns_n - n == 40, "salen %d de 40", g_dns_n - n);
    anda(20); for (int i = 0; i < 40; i++) { char nm[32]; snprintf(nm, sizeof nm, "v%d.es", i); CK(dns_ya(nm, ip) == 1, "no esta el %d", i); }
    { uint32_t a, m, pe; dns_tardanza(&a, &m, &pe); dns_ya("mide.es", ip); anda(200); CK(dns_ya("mide.es", ip) == 1, "mide"); dns_tardanza(&a, &m, &pe); CK(a == 1 && m >= 30 && m <= 32 && pe == m, "lo que tarda es hasta que llega, no hasta que se mira: %u %u %u", a, m, pe); }
    /* 11. el servidor de reserva: solo si el primero calla; y si dice que no existe, no se le hace caso */
    { extern uint8_t net_dns2[4]; memcpy(net_dns2, (uint8_t[]){ 10, 0, 2, 4 }, 4); n = g_dns2_n; dns_ya("uno.es", ip); anda(40); CK(dns_ya("uno.es", ip) == 1 && g_dns2_n == n, "pregunta al segundo sin hacer falta");
      g_dns1_mudo = 1; t0 = g_us; while (!(k = dns_ya("dos.es", ip)) && g_us - t0 < 9000000) anda(1); CK(k == 1 && g_us - t0 < 320000 && g_dns2_n == n + 1, "reserva: %d en %u ms", k, (unsigned)((g_us - t0) / 1000));
      g_dns_no = 1; dns_ya("casa.lan", ip); anda(300); k = dns_ya("casa.lan", ip); anda(100); CK(k == 0 && dns_ya("casa.lan", ip) == 0, "el de reserva no decide que no existe"); g_dns_no = 0; g_dns1_mudo = 0; memset(net_dns2, 0, 4); }
    printf("test_red_1101: %d comprobaciones, %d fallos\n", checks, fails); return fails != 0;
}
