/* SOMA_446_RED_RAPIDA: la recepcion TCP de la pila REAL (src/net/tcp.c, ip.c, net.c) contra un servidor simulado con su red: ancho de
 * banda, retardo de ida y vuelta, perdidas, y un emisor como el de Linux (arranque lento, SACK, reenvio rapido, NewReno y RTO). El
 * tiempo es simulado (us): se mide la velocidad de verdad que saca la pila, sin red ni reloj de verdad.
 *   - con escala de ventana y 1 MiB: 400 Mbit/s y 20 ms dan mas de 250 Mbit/s (con la ventana de 64 KiB de antes, ~26)
 *   - perdidas (0,05 % y 0,5 %) con SACK: se recupera solo lo que falta, sin reenviar lo demas, y los datos llegan enteros
 *   - un servidor sin escala de ventana o sin SACK: funciona (mas lento: 64 KiB por viaje)
 *   - ACK retrasado: como mucho un ACK por cada dos segmentos en orden
 *   - las opciones del SYN (MSS, escala 5, SACK permitido) y los bloques SACK de los ACK
 *     cc ... tests/test_tcp_446.c tests/stubs_netif.c src/net/net.c src/net/ip.c src/net/udp.c src/net/tcp.c */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include "net.h"
#include "ip.h"
#include "tcp.h"
#include "udp.h"
#include "mutex.h"
#include "thread.h"

/* ---- reloj simulado (us) y stubs del kernel ---- */
uint64_t tsc_ticks_per_ms = 1000000;
static uint64_t g_us = 1000000;
uint64_t timer_get_uptime_ms(void) { return g_us / 1000; }
void *kmalloc(size_t n) { return malloc(n ? n : 1); } void kfree(void *p) { free(p); }
void kheap_stats(size_t *u, size_t *f) { if (u) *u = 0; if (f) *f = 0; }
void pmm_get_stats(size_t *a, size_t *b, size_t *c) { if (a) *a = 0; if (b) *b = 0; if (c) *c = 0; }
void kprint(const char *s) { (void)s; } void kprint_dec(uint32_t v) { (void)v; } void kprint_ip(const uint8_t *p) { (void)p; } void kprint_mac(const uint8_t *p) { (void)p; }
void kprint_hex32(uint32_t v) { (void)v; }
void kmutex_init(struct kmutex *m, const char *nm) { (void)m; (void)nm; } void kmutex_lock(struct kmutex *m) { (void)m; } void kmutex_unlock(struct kmutex *m) { (void)m; } int kmutex_lock_timeout(struct kmutex *m, uint32_t t) { (void)m; (void)t; return 1; }
static struct tcb g_tcb = { .tid = 1 };
struct tcb *thread_current(void) { return &g_tcb; }
struct tcb *thread_create(const char *n, thread_func_t f, void *a) { (void)n; (void)f; (void)a; return &g_tcb; }
static void sim(void);
void thread_yield(void) { g_us += 5; sim(); }
void thread_sleep(uint32_t ms) { g_us += (uint64_t)ms * 1000; sim(); }   /* como netd: duerme 1 ms y luego vacia la cola de golpe */
int vfs_format_list_ext(char *o, uint32_t m, int x) { (void)o; (void)m; (void)x; return 0; }
int vfs_get_stats(void *a, void *b) { (void)a; (void)b; return 0; }
int vfs_read(const char *p, void *b, uint32_t m) { (void)p; (void)b; (void)m; return -1; }
int virtio_net_init(void) { return 1; }
static const uint8_t K_MAC[6] = { 0x52, 0x54, 0x00, 0x12, 0x34, 0x56 };
const uint8_t *virtio_net_mac(void) { return K_MAC; }
void virtio_net_stats(uint32_t *a, uint32_t *b, uint64_t *c, uint64_t *d) { (void)a; (void)b; (void)c; (void)d; }

static int fails, checks;
#define CK(c, ...) do { checks++; if (!(c)) { fails++; printf("FALLO: " __VA_ARGS__); printf("\n"); } } while (0)
static uint64_t S = 88172645463325252ULL;
static uint32_t rnd(void) { S ^= S << 13; S ^= S >> 7; S ^= S << 17; return (uint32_t)(S >> 11); }
static uint16_t cks(const uint8_t *d, int n, uint32_t init) { uint32_t s = init; for (int i = 0; i + 1 < n; i += 2) s += (d[i] << 8) | d[i + 1]; if (n & 1) s += d[n - 1] << 8; while (s >> 16) s = (s & 0xFFFF) + (s >> 16); return (uint16_t)~s; }
static void w16(uint8_t *p, uint16_t v) { p[0] = v >> 8; p[1] = (uint8_t)v; }
static void w32(uint8_t *p, uint32_t v) { p[0] = v >> 24; p[1] = v >> 16; p[2] = v >> 8; p[3] = (uint8_t)v; }
static uint16_t r16(const uint8_t *p) { return (uint16_t)(p[0] << 8 | p[1]); }
static uint32_t r32(const uint8_t *p) { return ((uint32_t)p[0] << 24) | (p[1] << 16) | (p[2] << 8) | p[3]; }
static const uint8_t PEER[4] = { 10, 0, 2, 2 };
static const uint8_t PMAC[6] = { 0x52, 0x55, 10, 0, 2, 2 };
static uint8_t pat(uint32_t i) { return (uint8_t)(i * 131u + (i >> 9)); }

/* ---- la red: tramas hacia SOMA con su hora de llegada ---- */
#define QN 8192
static uint8_t *qd[QN]; static uint16_t ql[QN]; static uint64_t qt_us[QN]; static uint32_t qh, qt;
static uint64_t link_free;                   /* el enlace hacia SOMA esta ocupado hasta... (serializacion) */
static uint32_t BW_MBIT = 400, OWD_US = 10000, LOSS_PPM = 0;  /* ancho de banda, retardo de ida, perdidas (por millon) */
static uint32_t g_perdidas;                  /* tramas que la red tiro de verdad */
int virtio_net_poll(void *out, uint16_t max, uint16_t *len)
{
    sim();
    if (qh == qt || qt_us[qh % QN] > g_us) return 0;
    uint16_t n = ql[qh % QN]; if (n > max) n = max;
    memcpy(out, qd[qh % QN], n); *len = n; free(qd[qh % QN]); qh++;
    return 1;
}
static void to_soma(const uint8_t *f, int n, int perdible)
{
    uint64_t t0 = link_free > g_us ? link_free : g_us;
    link_free = t0 + (uint64_t)n * 8u / BW_MBIT;             /* us por trama (bits / Mbit/s) */
    if (perdible && LOSS_PPM && rnd() % 1000000u < LOSS_PPM) { g_perdidas++; return; }
    if (qt - qh >= QN) return;                                /* la cola del enlace llena: se pierde */
    uint8_t *b = malloc((size_t)n); memcpy(b, f, (size_t)n);
    qd[qt % QN] = b; ql[qt % QN] = (uint16_t)n; qt_us[qt % QN] = link_free + OWD_US; qt++;
}
static int build(uint8_t *f, const uint8_t *l4, int l4n)
{
    memcpy(f, K_MAC, 6); memcpy(f + 6, PMAC, 6); w16(f + 12, 0x0800);
    uint8_t *ip = f + 14; ip[0] = 0x45; ip[1] = 0; w16(ip + 2, (uint16_t)(20 + l4n)); w16(ip + 4, (uint16_t)rnd()); w16(ip + 6, 0); ip[8] = 64; ip[9] = 6; w16(ip + 10, 0);
    memcpy(ip + 12, PEER, 4); memcpy(ip + 16, net_ip, 4); w16(ip + 10, cks(ip, 20, 0)); memcpy(ip + 20, l4, (size_t)l4n);
    uint8_t *l = ip + 20; w16(l + 16, 0);
    uint32_t ps = 0; for (int i = 0; i < 4; i += 2) ps += (ip[12 + i] << 8) | ip[13 + i]; for (int i = 0; i < 4; i += 2) ps += (ip[16 + i] << 8) | ip[17 + i]; ps += 6u + (uint32_t)l4n;
    w16(l + 16, cks(l, l4n, ps));
    return 14 + 20 + l4n;
}

/* ---- el servidor: un emisor TCP como el de Linux ---- */
#define MSS 1448
static struct {
    int on, syn_ws, syn_sack;                 /* lo que ofrece en el SYN+ACK */
    uint16_t lport, rport; uint32_t isn, irs;
    uint32_t una, nxt, total, rwnd, cwnd, ssthresh, recover, high_rtx; int dup, rec, ws_ok, sack_ok;
    uint8_t *sacked;                          /* por segmento */
    uint64_t t_prog;
    uint32_t data_sent, retrans, acks_rx, sack_blocks_rx, max_inflight, rtos, fastrec;
} P;
static uint32_t soma_ws; static int soma_sackp; static uint16_t soma_mss;
struct ev { uint64_t t; uint8_t b[128]; int n; };
#define EN 65536
static struct ev *evq; static uint32_t eh, et;       /* ACK de SOMA camino del servidor (en orden: mismo retardo) */
int virtio_net_send(const void *f, uint16_t len)
{
    if (len > 128 || et - eh >= EN) return 1;
    struct ev *e = &evq[et % EN]; e->t = g_us + OWD_US; memcpy(e->b, f, len); e->n = len; et++;
    return 1;
}
static void seg_out(uint32_t seq, uint32_t n, uint8_t fl)
{
    static uint8_t t[60 + 1500], f[1600];
    int ol = 0;
    memset(t, 0, 20); w16(t, P.lport); w16(t + 2, P.rport); w32(t + 4, seq); w32(t + 8, P.irs); t[13] = fl;
    if (fl & 0x02) {                                                     /* SYN+ACK: MSS y lo que ofrezca */
        t[20] = 2; t[21] = 4; w16(t + 22, MSS); ol = 4;
        if (P.syn_ws) { t[24] = 1; t[25] = 3; t[26] = 3; t[27] = 7; ol += 4; }
        if (P.syn_sack) { t[20 + ol] = 1; t[21 + ol] = 1; t[22 + ol] = 4; t[23 + ol] = 2; ol += 4; }
    }
    t[12] = (uint8_t)(((20 + ol) / 4) << 4); w16(t + 14, 65535);
    for (uint32_t i = 0; i < n; i++) t[20 + ol + i] = pat(seq - P.isn - 1 + i);
    int k = build(f, t, 20 + ol + (int)n);
    to_soma(f, k, n > 0);
}
static void peer_send(void)
{
    if (!P.on || !P.ws_ok) return;
    uint32_t lim = P.cwnd < P.rwnd ? P.cwnd : P.rwnd;
    while (P.nxt - P.una < lim && P.nxt - (P.isn + 1) < P.total) {
        uint32_t off = P.nxt - P.isn - 1, n = P.total - off < MSS ? P.total - off : MSS;
        if (P.nxt - P.una + n > lim && P.nxt != P.una) break;
        seg_out(P.nxt, n, 0x18); P.data_sent++; P.nxt += n;
        if (P.nxt - P.una > P.max_inflight) P.max_inflight = P.nxt - P.una;
    }
}
static int seg_sacked(uint32_t seq) { uint32_t i = (seq - P.isn - 1) / MSS; return P.sacked[i]; }
static void rtx_hole(void)                     /* el siguiente hueco perdido (RFC 6675: con 3 segmentos confirmados por SACK detras), una vez */
{
    uint32_t s = P.high_rtx > P.una ? P.high_rtx : P.una;
    while (s < P.nxt && P.sack_ok && seg_sacked(s)) s += MSS;
    if (s >= P.nxt) return;
    uint32_t off = s - P.isn - 1, n = P.total - off < MSS ? P.total - off : MSS;
    if (P.sack_ok && s != P.una) {
        int hay = 0; for (uint32_t x = s + MSS; x < P.nxt && hay < 3; x += MSS) if (seg_sacked(x)) hay++;
        if (hay < 3) return;
    }
    seg_out(s, n, 0x18); P.retrans++; P.high_rtx = s + n;
}
static void peer_ack(const uint8_t *f, int n)
{
    if (n < 54) return;
    const uint8_t *t = f + 14 + 20; int hl = (t[12] >> 4) * 4; uint8_t fl = t[13];
    if (fl & 0x02) {                                                    /* el SYN de SOMA: sus opciones */
        P.lport = r16(t + 2); P.rport = r16(t); P.irs = r32(t + 4) + 1;
        for (int i = 20; i < hl; ) { uint8_t k = t[i]; if (k == 0) break; if (k == 1) { i++; continue; } uint8_t l = t[i + 1]; if (l < 2) break;
            if (k == 2) soma_mss = r16(t + i + 2);
            if (k == 3) soma_ws = t[i + 2];
            if (k == 4) soma_sackp = 1;
            i += l; }
        P.ws_ok = 0; P.isn = 777000; P.una = P.nxt = P.isn + 1; P.high_rtx = 0;
        P.cwnd = 10 * MSS; P.ssthresh = 0xFFFFFFFFu; P.t_prog = g_us;
        seg_out(P.isn, 0, 0x12); P.nxt = P.isn + 1;
        return;
    }
    if (!(fl & 0x10)) return;
    uint32_t ack = r32(t + 8), w = r16(t + 14);
    if (!P.ws_ok) { if (ack == P.isn + 1) { P.ws_ok = 1; P.sack_ok = P.syn_sack && soma_sackp; } else return; }
    P.acks_rx++;
    uint32_t prev_rwnd = P.rwnd;
    P.rwnd = (P.syn_ws && soma_ws != 0xFF) ? w << soma_ws : w;
    int nsack = 0;
    for (int i = 20; i < hl; ) { uint8_t k = t[i]; if (k == 0) break; if (k == 1) { i++; continue; } uint8_t l = t[i + 1]; if (l < 2) break;
        if (k == 5 && P.sack_ok) for (int b = 0; b + 8 <= l - 2; b += 8) { uint32_t s = r32(t + i + 2 + b), e = r32(t + i + 6 + b); nsack++;
            for (uint32_t x = s; x + MSS <= e || (x < e && e - P.isn - 1 == P.total); x += MSS) if (x - P.isn - 1 < P.total) P.sacked[(x - P.isn - 1) / MSS] = 1; }
        i += l; }
    P.sack_blocks_rx += (uint32_t)nsack;
    if ((int32_t)(ack - P.una) > 0) {
        uint32_t d = ack - P.una; P.una = ack; P.dup = 0; P.t_prog = g_us;
        if (P.rec) { if ((int32_t)(P.una - P.recover) >= 0) { P.rec = 0; P.cwnd = P.ssthresh; } else rtx_hole(); }
        else if (P.cwnd < P.ssthresh) P.cwnd += d; else P.cwnd += MSS * MSS / P.cwnd + 1;
        if (P.cwnd > 64u << 20) P.cwnd = 64u << 20;
    } else if (ack == P.una && P.nxt != P.una && (P.rwnd == prev_rwnd || nsack)) {   /* ACK duplicado (RFC 5681: no lo es una actualizacion de ventana) */
        P.dup++;
        if (P.dup == 3 && !P.rec) { P.fastrec++; P.rec = 1; P.recover = P.nxt; P.ssthresh = (P.nxt - P.una) / 2 > 2 * MSS ? (P.nxt - P.una) / 2 : 2 * MSS; P.cwnd = P.ssthresh; P.high_rtx = 0; rtx_hole(); }
        else if (P.rec) rtx_hole();
    }
    peer_send();
}
static void sim(void)
{
    while (eh != et && evq[eh % EN].t <= g_us) { struct ev *e = &evq[eh % EN]; peer_ack(e->b, e->n); eh++; }
    if (P.on && P.ws_ok && P.nxt != P.una && g_us - P.t_prog > 300000) {   /* RTO: vuelta a empezar desde lo no confirmado */
        P.ssthresh = (P.nxt - P.una) / 2 > 2 * MSS ? (P.nxt - P.una) / 2 : 2 * MSS; P.cwnd = MSS; P.nxt = P.una; P.rec = 0; P.dup = 0; P.t_prog = g_us; P.retrans++; P.rtos++;
        memset(P.sacked, 0, P.total / MSS + 2);
    }
    peer_send();
}

/* una descarga de total bytes: Mbit/s, comprobando cada byte */
static double descarga(uint32_t total, int ws, int sack, uint32_t bw, uint32_t owd, uint32_t loss, uint32_t *acks, uint32_t *segs)
{
    memset(&P, 0, sizeof P); P.on = 1; P.syn_ws = ws; P.syn_sack = sack; P.total = total; P.sacked = calloc(total / MSS + 2, 1);
    BW_MBIT = bw; OWD_US = owd; LOSS_PPM = loss; g_perdidas = 0; soma_ws = 0xFF; soma_sackp = 0; soma_mss = 0; link_free = 0;
    while (qh != qt) free(qd[qh++ % QN]);
    eh = et = 0;
    int h = tcp_connect_start(PEER, 80);
    int r = 0; uint64_t lim = g_us + 5000000;
    while ((r = tcp_connect_poll(h)) == 0 && g_us < lim) ;
    if (r != 1) { printf("  no se abrio la conexion\n"); free(P.sacked); return 0; }
    uint64_t t0 = g_us; uint32_t got = 0, malos = 0; static uint8_t buf[16384];
    while (got < total && g_us - t0 < 120000000ull) {
        int n = tcp_recv(h, buf, sizeof buf, 50);
        if (n > 0) { for (int i = 0; i < n; i++) if (buf[i] != pat(got + (uint32_t)i)) malos++; got += (uint32_t)n; }
        else if (n < 0) break;
    }
    double s = (double)(g_us - t0) / 1e6;
    CK(got == total && !malos, "llegan los %u bytes enteros y en orden (llegaron %u, %u distintos)", total, got, malos);
    if (acks) *acks = P.acks_rx;
    if (segs) *segs = P.data_sent;
    tcp_abort(h);
    free(P.sacked); P.on = 0;
    return s > 0 ? (double)got * 8.0 / s / 1e6 : 0;
}

int main(void)
{
    evq = calloc(EN, sizeof *evq);
    memcpy(net_ip, (uint8_t[]){ 10, 0, 2, 15 }, 4); memcpy(net_gateway, (uint8_t[]){ 10, 0, 2, 2 }, 4); net_init();
    {   uint8_t f[64]; memset(f, 0, sizeof f); memcpy(f, K_MAC, 6); memcpy(f + 6, PMAC, 6); w16(f + 12, 0x0806);
        uint8_t *a = f + 14; w16(a, 1); w16(a + 2, 0x0800); a[4] = 6; a[5] = 4; w16(a + 6, 1); memcpy(a + 8, PMAC, 6); memcpy(a + 14, PEER, 4); memcpy(a + 24, net_ip, 4);
        uint8_t *b = malloc(42); memcpy(b, f, 42); qd[qt % QN] = b; ql[qt % QN] = 42; qt_us[qt % QN] = 0; qt++;
        while (net_poll()) { } }
    uint32_t acks, segs;
    double v = descarga(20u << 20, 1, 1, 400, 10000, 0, &acks, &segs);
    printf("  400 Mbit/s, 20 ms, sin perdidas: %.0f Mbit/s, %u ACK para %u segmentos, en vuelo hasta %u bytes\n", v, acks, segs, P.max_inflight);
    CK(soma_ws == 5 && soma_sackp && soma_mss == 1460, "el SYN ofrece escala de ventana 5, SACK y MSS 1460 (%u %d %u)", soma_ws, soma_sackp, soma_mss);
    CK(v > 250, "con 1 MiB y escala de ventana pasa de 250 Mbit/s (%.0f; con 64 KiB serian ~26)", v);
    CK(P.max_inflight > 600000, "el servidor llega a tener mas de 600 KB en vuelo (%u)", P.max_inflight);
    CK(acks * 10 < segs * 7, "ACK retrasado: menos de 0,7 ACK por segmento (%u / %u)", acks, segs);
    v = descarga(10u << 20, 1, 1, 400, 5000, 500, &acks, &segs);
    printf("  400 Mbit/s, 10 ms, 0,05 %% de perdidas: %.0f Mbit/s, %u perdidas, %u reenvios, %u bloques SACK recibidos, %u RTO, %u recuperaciones\n", v, g_perdidas, P.retrans, P.sack_blocks_rx, P.rtos, P.fastrec);
    CK(P.sack_blocks_rx > 0 && P.retrans < segs / 100 + 20, "con perdidas: SACK, y solo se reenvia lo que falta (%u reenvios de %u)", P.retrans, segs);
    CK(v > 40, "con 0,05 %% de perdidas y 10 ms, mas de 40 Mbit/s (%.0f; el limite de Reno ronda los 100)", v);
    v = descarga(4u << 20, 1, 1, 200, 5000, 5000, &acks, &segs);
    printf("  200 Mbit/s, 10 ms, 0,5 %% de perdidas: %.0f Mbit/s, %u reenvios\n", v, P.retrans);
    CK(v > 10, "con 0,5 %% de perdidas sigue (%.0f Mbit/s)", v);
    v = descarga(4u << 20, 0, 1, 400, 10000, 0, 0, 0);
    printf("  servidor sin escala de ventana: %.0f Mbit/s (en vuelo hasta %u, %u ACK, %u RTO, %u rec, %u reenvios)\n", v, P.max_inflight, P.acks_rx, P.rtos, P.fastrec, P.retrans);
    CK(v > 15 && v < 40, "sin escala de ventana: 64 KiB por viaje (%.0f Mbit/s)", v);
    v = descarga(4u << 20, 1, 0, 400, 10000, 500, 0, 0);
    printf("  servidor sin SACK, 0,05 %% de perdidas: %.0f Mbit/s\n", v);
    CK(v > 5, "sin SACK tambien llega (%.0f Mbit/s)", v);
    v = descarga(20u << 20, 1, 1, 100, 1000, 0, 0, 0);
    printf("  100 Mbit/s, 2 ms (red de casa): %.0f Mbit/s\n", v);
    CK(v > 85, "una red de 100 Mbit/s se aprovecha (%.0f)", v);
    { uint32_t o, d, fr, cn, ws, sk; tcp_get_stats2(&o, &d, &fr, &cn, &ws, &sk);
      CK(o > 0, "las estadisticas cuentan lo que llego fuera de orden (%u)", o);
      CK(cn == 6 && ws == 5 && sk == 5, "6 conexiones: 5 con escala de ventana y 5 con SACK (%u %u %u)", cn, ws, sk); }
    printf("%s: %d comprobaciones, %d fallos\n", fails ? "FALLO" : "OK", checks, fails);
    return fails != 0;
}
