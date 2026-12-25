/* SOMA_1110_COLA_WIFI: la pila REAL (src/net/tcp.c, dns.c, udp.c, ip.c, net.c) y la cola de envio de la WiFi (src/drivers/wifi_cola.h) sobre una radio simulada, con reloj simulado.
 * En la radio solo habla uno a la vez y se reparte por turnos: el punto de acceso manda en cada turno un paquete de hasta 32 tramas; SOMA, una sola. Con un acuse por cada dos
 * segmentos la descarga va al paso de los acuses, y los nombres y los saludos esperan detras de ellos.
 *   cc ... tests/test_aire_1110.c tests/stubs_netif.c src/net/net.c src/net/ip.c src/net/udp.c src/net/tcp.c src/net/dns.c src/drivers/wifi_cola.c */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include "net.h"
#include "ip.h"
#include "tcp.h"
#include "udp.h"
#include "dns.h"
#include "mutex.h"
#include "thread.h"
#include "wifi_cola.h"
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
static uint32_t rx32 = 2463534242u;
uint32_t rng_u32(void) { static uint32_t x = 99991u; x ^= x << 13; x ^= x >> 17; x ^= x << 5; return x; }
uint64_t rng_u64(void) { return ((uint64_t)rng_u32() << 32) | rng_u32(); } void rng_add_event(uint64_t v) { (void)v; }
static uint32_t rnd(void) { rx32 ^= rx32 << 13; rx32 ^= rx32 >> 17; rx32 ^= rx32 << 5; return rx32; }

static int fails, checks;
#define CK(c, ...) do { checks++; if (!(c)) { fails++; printf("FALLO: " __VA_ARGS__); printf("\n"); } } while (0)
static uint16_t cks(const uint8_t *d, int n, uint32_t s) { for (int i = 0; i + 1 < n; i += 2) s += (uint32_t)(d[i] << 8 | d[i + 1]); if (n & 1) s += (uint32_t)d[n - 1] << 8; while (s >> 16) s = (s & 0xFFFF) + (s >> 16); return (uint16_t)~s; }
static void w16(uint8_t *p, uint16_t v) { p[0] = (uint8_t)(v >> 8); p[1] = (uint8_t)v; }
static void w32(uint8_t *p, uint32_t v) { w16(p, (uint16_t)(v >> 16)); w16(p + 2, (uint16_t)v); }
static uint16_t r16(const uint8_t *p) { return (uint16_t)(p[0] << 8 | p[1]); }
static uint32_t r32(const uint8_t *p) { return (uint32_t)r16(p) << 16 | r16(p + 2); }

/* ---- colas de tramas con hora */
struct tr { uint64_t t, t0; int n; uint8_t b[1600]; };
struct cola { struct tr *v; uint32_t h, t, cap; };
static struct cola WB = { 0, 0, 0, 16384 }, AP = { 0, 0, 0, 16384 }, RX = { 0, 0, 0, 16384 }, WS = { 0, 0, 0, 16384 }, HW = { 0, 0, 0, 256 };   /* Internet->AP, en el AP, ya en la tarjeta, SOMA->Internet, en la tarjeta por salir */
static uint32_t lleva(const struct cola *c) { return c->t - c->h; }
static int mete(struct cola *c, const uint8_t *f, int n, uint64_t t) { if (lleva(c) >= c->cap) return 0; struct tr *x = &c->v[c->t++ % c->cap]; x->t = t; x->t0 = g_us; x->n = n; memcpy(x->b, f, (size_t)n); return 1; }
static struct tr *mira(struct cola *c) { return &c->v[c->h % c->cap]; }

/* ---- lo que se prueba */
static int NUEVA;                                                     /* 0: una cola de 124 y, llena, se espera 20 ms y se tira (1108); 1: wifi_cola */
static struct wifi_cola wc; static uint8_t wc_mem[WIFI_COLA_N * WIFI_COLA_HUECO];
#define PRIO 3u                                                        /* SOMA usa la cola de voz: gana el turno el triple de veces que los demas */
static uint32_t VECINOS, FALLA; static uint64_t libre, wan_libre;       /* VECINOS: cuantos mas compiten por la radio; FALLA: por ciento de tramas de SOMA que hay que repetir */
static uint32_t n_env, n_acu, n_tir;
static void servidor(const uint8_t *f, int n);
static void bombea(void) { if (!NUEVA) return; const uint8_t *f; uint32_t n; while (lleva(&HW) < WIFI_COLA_VUELO && (f = wifi_cola_saca(&wc, &n, g_us / 1000))) mete(&HW, f, (int)n, 0); }
static int dentro;
static void radio(void)                                                /* todo lo que ha pasado hasta g_us */
{
    if (dentro) return;
    dentro = 1;
    for (;;) {
        while (lleva(&WB) && mira(&WB)->t <= (libre > g_us ? g_us : libre)) { struct tr *x = mira(&WB); mete(&AP, x->b, x->n, 0); WB.h++; }
        if (libre > g_us) break;
        int a = lleva(&AP) > 0, s = lleva(&HW) > 0;
        if (!a && !s) { if (!lleva(&WB) || mira(&WB)->t > g_us) { libre = g_us; break; } libre = mira(&WB)->t; continue; }
        uint32_t ps = s ? PRIO : 0, k = rnd() % ((uint32_t)a + ps + VECINOS), d;
        if (a && k == 0) {                                              /* el AP: hasta 32 tramas o 4 ms a 65 Mbit/s */
            d = 200; int m = 0; while (lleva(&AP) && m < 32 && d < 4000) { d += (uint32_t)mira(&AP)->n * 8u / 65u; m++; struct tr *x = mira(&AP); mete(&RX, x->b, x->n, libre + d); AP.h++; }
            for (uint32_t i = RX.t - (uint32_t)m; i != RX.t; i++) RX.v[i % RX.cap].t = libre + d;
        } else if (s && k < (uint32_t)a + ps) {                         /* SOMA: una */
            struct tr *x = mira(&HW); d = 250 + (uint32_t)x->n * 8u / 39u;
            if (rnd() % 100 >= FALLA) { uint64_t t = libre + d > wan_libre ? libre + d : wan_libre; wan_libre = t; mete(&WS, x->b, x->n, t + 8000); HW.h++; n_env++; }
        } else d = 1500;                                                /* un vecino */
        libre += d;
    }
    while (lleva(&WS) && mira(&WS)->t <= g_us) { struct tr *x = mira(&WS); servidor(x->b, x->n); WS.h++; }
    bombea(); dentro = 0;
}
int virtio_net_poll(void *o, uint16_t max, uint16_t *len) { radio(); if (!lleva(&RX) || mira(&RX)->t > g_us) return 0; struct tr *x = mira(&RX); int n = x->n > max ? max : x->n; memcpy(o, x->b, (size_t)n); *len = (uint16_t)n; RX.h++; return 1; }
int virtio_net_send(const void *f, uint16_t n)
{
    const uint8_t *p = f;
    if (n >= 42 && p[12] == 8 && p[13] == 6) return 1;
    if (n < 34) return 1;
    if (p[23] == 6 && n - 14 == 20 + (p[46] >> 4) * 4 && p[47] == 0x10) n_acu++;
    if (NUEVA) { if (!wifi_cola_mete(&wc, p, n, g_us / 1000)) n_tir++; radio(); return 1; }
    for (int v = 0; v < 20 && lleva(&HW) >= 124; v++) { g_us += 1000; radio(); }
    if (lleva(&HW) >= 124) { n_tir++; return 1; }
    mete(&HW, p, n, 0); radio(); return 1;
}
/* ---- Internet: un DNS y NC servidores que mandan lo que se les pide (arranque lento, sin perdidas propias) */
#define NC 24
#define MSS 1448
static struct srv { int on, est; uint16_t cli; uint32_t rcv, una, nxt, total, cwnd, wnd; uint64_t t; } V[NC];
static uint64_t baja_libre;
static void manda(uint8_t proto, uint8_t *l4, int n)
{
    uint8_t f[1600]; memcpy(f, K_MAC, 6); memcpy(f + 6, PMAC, 6); w16(f + 12, 0x0800); uint8_t *ip = f + 14; memset(ip, 0, 20); ip[0] = 0x45; w16(ip + 2, (uint16_t)(20 + n)); ip[8] = 64; ip[9] = proto;
    memcpy(ip + 12, proto == 17 ? net_dns : PEER, 4); memcpy(ip + 16, net_ip, 4); w16(ip + 10, cks(ip, 20, 0));
    int co = proto == 6 ? 16 : 6; w16(l4 + co, 0); uint32_t s = proto + (uint32_t)n; for (int i = 0; i < 4; i += 2) s += (uint32_t)r16(ip + 12 + i) + r16(ip + 16 + i);
    w16(l4 + co, cks(l4, n, s)); memcpy(ip + 20, l4, (size_t)n);
    if (baja_libre < g_us) baja_libre = g_us;
    baja_libre += (uint32_t)(34 + n) * 8u / 100u; mete(&WB, f, 34 + n, baja_libre + 8000);      /* 100 Mbit/s y 8 ms */
}
static void sale(struct srv *v, uint32_t seq, uint8_t fl, int n)
{
    uint8_t t[1600]; memset(t, 0, 28 + (size_t)n); w16(t, (uint16_t)(1000 + (v - V))); w16(t + 2, v->cli); w32(t + 4, seq); w32(t + 8, v->rcv); t[12] = 0x50; t[13] = fl; w16(t + 14, 60000); int h = 20;
    if (fl & 2) { static const uint8_t o[12] = { 2, 4, 5, 168, 1, 3, 3, 7, 1, 1, 4, 2 }; memcpy(t + 20, o, 12); h = 32; t[12] = 0x80; }
    for (int i = 0; i < n; i++) t[h + i] = (uint8_t)((seq + (uint32_t)i) * 7u);
    manda(6, t, h + n);
}
static void sigue(struct srv *v)
{
    uint32_t lim = v->cwnd < v->wnd ? v->cwnd : v->wnd;
    while (v->est == 2 && v->nxt - 9001 < v->total && v->nxt - v->una < lim) { uint32_t q = v->total - (v->nxt - 9001); int n = q < MSS ? (int)q : MSS; sale(v, v->nxt, 0x10, n); v->nxt += (uint32_t)n; }
}
static void servidor(const uint8_t *f, int n)
{
    const uint8_t *ip = f + 14, *l = ip + 20; (void)n;
    if (ip[9] == 17) {
        const uint8_t *q = l + 8; int qn = r16(l + 4) - 8; uint8_t u[600]; w16(u, 53); w16(u + 2, r16(l)); memcpy(u + 8, q, (size_t)qn); u[10] = 0x81; u[11] = 0x80; int k = 8 + qn;
        w16(u + 14, 1); static const uint8_t r[] = { 0xC0, 12, 0, 1, 0, 1, 0, 0, 1, 0, 0, 4, 10, 0, 2, 2 }; memcpy(u + k, r, 16); k += 16; w16(u + 4, (uint16_t)k); manda(17, u, k); return;
    }
    if (ip[9] != 6) return;
    int i = r16(l + 2) - 1000; if (i < 0 || i >= NC) return;
    struct srv *v = &V[i]; uint8_t fl = l[13]; int h = (l[12] >> 4) * 4, pl = r16(ip + 2) - 20 - h; uint32_t seq = r32(l + 4), ack = r32(l + 8);
    if (fl & 4) { v->est = 0; return; }
    if (fl & 2) { v->cli = r16(l); v->rcv = seq + 1; v->nxt = v->una = 9001; v->cwnd = 10 * MSS; v->est = 1; v->t = g_us; sale(v, 9000, 0x12, 0); return; }
    if (!v->est || r16(l) != v->cli) return;
    v->wnd = (uint32_t)r16(l + 14) << 5;
    if (pl > 0) { if (seq == v->rcv) { v->rcv += (uint32_t)pl; v->est = 2; } sale(v, v->nxt, 0x10, 0); }
    if ((int32_t)(ack - v->una) > 0 && (int32_t)(v->nxt - ack) >= 0) { v->cwnd += ack - v->una; if (v->cwnd > 400u * MSS) v->cwnd = 400u * MSS; v->una = ack; v->t = g_us; }
    sigue(v);
}

/* una portada: nn nombres, y con cada uno una conexion que baja `kb`. Devuelve lo que tarda todo (ms); y lo que tardan los nombres y los saludos */
static uint32_t portada(int nueva, uint32_t vecinos, uint32_t falla, int nn, uint32_t kb, uint32_t *nom, uint32_t *nom_max, uint32_t *sal)
{
    static uint32_t vez; vez++; struct { int e, h; uint64_t t; uint32_t n; } c[NC]; memset(c, 0, sizeof c); memset(V, 0, sizeof V);
    NUEVA = nueva; VECINOS = vecinos; FALLA = falla; WB.h = WB.t = AP.h = AP.t = RX.h = RX.t = WS.h = WS.t = HW.h = HW.t = 0; wifi_cola_pon(&wc, wc_mem); libre = wan_libre = baja_libre = g_us; n_env = n_acu = n_tir = 0; rx32 = 2463534242u + vez * 0;
    uint64_t t0 = g_us, sn = 0, ss = 0; uint32_t mx = 0; int quedan = nn; static uint8_t b[16384]; uint32_t mal = 0;
    for (int i = 0; i < nn; i++) { V[i].total = kb << 10; c[i].t = t0; }
    while (quedan && g_us - t0 < 60000000ull) {
        for (int i = 0; i < nn; i++) {
            if (i >= 4 && c[0].e + c[1].e + c[2].e + c[3].e < 8 && !c[i].e) { c[i].t = g_us; continue; }        /* los cuatro primeros ya bajan cuando se descubre el resto, como en una web */
            if (c[i].e == 0) { char nm[40]; uint8_t ip[4]; snprintf(nm, sizeof nm, "s%d-%u.es", i, vez); int r = dns_ya(nm, ip); if (r == 1) { uint32_t d = (uint32_t)((g_us - c[i].t) / 1000); sn += d; if (d > mx) mx = d; c[i].t = g_us; c[i].h = tcp_connect_start(ip, (uint16_t)(1000 + i)); c[i].e = 1; } else if (r < 0) { c[i].e = 9; quedan--; mal++; } }
            if (c[i].e == 1) { int r = tcp_connect_mira(c[i].h); if (r == 1) { ss += (g_us - c[i].t) / 1000; tcp_send_ya(c[i].h, "GET /", 5); c[i].e = 2; } else if (r < 0) { c[i].e = 9; quedan--; mal++; } }
            if (c[i].e == 2) { int n; while ((n = tcp_recv(c[i].h, b, sizeof b, 0)) > 0) { for (int k = 0; k < n; k++) if (b[k] != (uint8_t)((9001 + c[i].n + (uint32_t)k) * 7u)) mal++; c[i].n += (uint32_t)n; } if (c[i].n >= kb << 10) { c[i].e = 3; tcp_abort(c[i].h); quedan--; } }
        }
        while (net_poll()) { }
        g_us += 1000;
    }
    uint32_t d = (uint32_t)((g_us - t0) / 1000); CK(!quedan && !mal, "no llega todo (quedan %d, mal %u)", quedan, mal);
    *nom = (uint32_t)(sn / (uint32_t)nn); *nom_max = mx; *sal = (uint32_t)(ss / (uint32_t)nn); g_us += 70000000ull; while (net_poll()) { }
    return d;
}
/* la cola, pieza a pieza: tramas TCP y UDP de mentira */
static uint32_t pone(uint8_t *f, int proto, uint8_t host, uint16_t puerto, uint32_t ack, uint16_t wnd, uint8_t fl, int sack, int datos)
{
    int op = sack ? 12 : 0, th = proto == 6 ? 20 + op : 8; memset(f, 0, 200); f[12] = 8; uint8_t *ip = f + 14; ip[0] = 0x45; w16(ip + 2, (uint16_t)(20 + th + datos)); ip[9] = (uint8_t)proto; ip[12] = 10; ip[16] = 9; ip[19] = host;
    uint8_t *t = ip + 20; w16(t, 50000); w16(t + 2, puerto); if (proto == 6) { w32(t + 8, ack); t[12] = (uint8_t)((20 + op) << 2); t[13] = fl; w16(t + 14, wnd); if (sack) { t[20] = t[21] = 1; t[22] = 5; t[23] = 10; w32(t + 24, (uint32_t)sack); } }
    return (uint32_t)(34 + th + datos);
}
static void piezas(void)
{
    static uint8_t f[1600]; uint32_t n; const uint8_t *s; memset(&wc, 0, sizeof wc); wifi_cola_pon(&wc, wc_mem);
#define M(...) CK(wifi_cola_mete(&wc, f, pone(f, __VA_ARGS__), 100), "mete")
#define ACK() (s = wifi_cola_saca(&wc, &n, 107), s ? (int)r32(s + 42) : -1)
    CK(!wifi_cola_saca(&wc, &n, 0), "vacia");
    M(6, 1, 443, 1000, 50, 0x10, 0, 0); M(6, 2, 443, 5, 50, 0x10, 0, 0); M(6, 1, 443, 4000, 50, 0x10, 0, 0); CK(wifi_cola_lleva(&wc) == 2 && wc.juntados == 1 && ACK() == 4000 && ACK() == 5, "el acuse nuevo ocupa el sitio del viejo"); CK(wc.espera_max == 7, "lo que espera: %u", wc.espera_max);
    M(6, 1, 443, 4000, 50, 0x10, 0, 0); M(6, 1, 443, 3000, 50, 0x10, 0, 0); CK(ACK() == 4000 && ACK() == 3000, "uno mas viejo no pisa al nuevo");
    M(6, 1, 443, 7, 50, 0x10, 0, 0); M(6, 1, 443, 7, 50, 0x10, 0, 0); M(6, 1, 443, 7, 90, 0x10, 0, 0); CK(wifi_cola_lleva(&wc) == 2 && ACK() == 7 && r16(s + 48) == 90 && ACK() == 7, "repetido igual: van los dos; con otra ventana, vale el ultimo");
    for (int i = 1; i <= 9; i++) M(6, 1, 443, 7, 50, 0x10, i, 0);
    CK(wifi_cola_lleva(&wc) == 3 && ((void)ACK(), r32(s + 58)) == 1 && ((void)ACK(), r32(s + 58)) == 2 && ((void)ACK(), r32(s + 58)) == 9, "repetidos con SACK: los dos primeros y el ultimo");
    M(6, 1, 443, 10, 50, 0x10, 0, 0); M(6, 1, 443, 20, 50, 0x11, 0, 0); M(6, 1, 443, 30, 50, 0x12, 0, 0); M(6, 1, 443, 40, 50, 0x14, 0, 0); M(6, 1, 443, 50, 50, 0x18, 0, 30); M(17, 1, 53, 0, 0, 0, 0, 40);
    CK(wifi_cola_lleva(&wc) == 6 && ACK() == 20 && ACK() == 30 && ACK() == 40 && ACK() == 50 && ACK() == 10 && ACK() != -1 && s[23] == 17 && ACK() == -1, "FIN, SYN, RST, datos y nombres van antes y no se juntan; un acuse por cada cuatro");
    { uint32_t a = wc.tiradas; for (int i = 0; i < 300; i++) { M(6, (uint8_t)i, (uint16_t)(1000 + i), 1, 50, 0x10, 0, 0); }
      CK(wifi_cola_lleva(&wc) == WIFI_COLA_N && wc.tiradas == a + 44 && !wifi_cola_llena(&wc), "llena de acuses: se tira el mas viejo");
      for (uint32_t i = 0; i < WIFI_COLA_N; i++) { M(17, 1, 53, 0, 0, 0, 0, 40); }
      CK(wifi_cola_llena(&wc) && !wifi_cola_mete(&wc, f, 60, 0), "llena de lo demas: no cabe"); uint32_t k = 0; while (wifi_cola_saca(&wc, &n, 0)) k++;
      CK(k == WIFI_COLA_N, "salen %u", k); }
    for (uint32_t l = 0; l < 80; l++) { pone(f, 6, 1, 443, 1, 50, 0x10, 0, 0); for (int v = 0; v < 40; v++) { for (int i = 0; i < 4; i++) f[12 + rnd() % 46] = (uint8_t)rnd(); uint8_t *g = malloc(l ? l : 1); memcpy(g, f, l < 80 ? l : 80); (void)wifi_cola_mete(&wc, g, l, 0); free(g); if (rnd() & 1) (void)wifi_cola_saca(&wc, &n, 0); } }      /* tramas rotas: nada fuera de sitio (ASan) */
    CK(!wifi_cola_mete(&wc, f, 0, 0) && !wifi_cola_mete(&wc, f, WIFI_COLA_HUECO + 1, 0), "medidas imposibles");
}
int main(void)
{
    piezas();
    struct cola *q[] = { &WB, &AP, &RX, &WS, &HW }; for (int i = 0; i < 5; i++) q[i]->v = calloc(q[i]->cap, sizeof(struct tr));
    memcpy(net_ip, (uint8_t[]){ 10, 0, 2, 15 }, 4); memcpy(net_gateway, (uint8_t[]){ 10, 0, 2, 2 }, 4); memcpy(net_dns, (uint8_t[]){ 10, 0, 2, 2 }, 4); net_init();
    {   uint8_t f[64]; memset(f, 0, sizeof f); memcpy(f, K_MAC, 6); memcpy(f + 6, PMAC, 6); w16(f + 12, 0x0806);
        uint8_t *a = f + 14; w16(a, 1); w16(a + 2, 0x0800); a[4] = 6; a[5] = 4; w16(a + 6, 1); memcpy(a + 8, PMAC, 6); memcpy(a + 14, PEER, 4); memcpy(a + 24, net_ip, 4);
        mete(&RX, f, 42, 0); while (net_poll()) { } }
    static const struct { const char *n; uint32_t v, f; } E[] = { { "radio limpia", 0, 2 }, { "dos vecinos", 2, 10 }, { "seis vecinos", 6, 30 } };
    for (int e = 0; e < 3; e++) {
        uint32_t t[2], n[2], x[2], s[2];
        for (int k = 0; k < 2; k++) {
            t[k] = portada(k, E[e].v, E[e].f, 24, 150, &n[k], &x[k], &s[k]);
            printf("  %-13s %-6s todo en %5u ms | nombres: media %4u, peor %4u | saludos: media %4u | tramas enviadas %5u, acuses %5u, tiradas %u\n", E[e].n, k ? "ahora" : "antes", t[k], n[k], x[k], s[k], n_env, n_acu, n_tir);
        }
        CK(t[1] < t[0], "%s: no va mas rapido (%u, antes %u)", E[e].n, t[1], t[0]);
    }
    printf("test_aire_1110: %d comprobaciones, %d fallos\n", checks, fails); return fails != 0;
}
