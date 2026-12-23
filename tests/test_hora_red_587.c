/* SOMA_587_HORA_RED: la hora por la red.
 * 1) wn_http_fecha: la cabecera Date (RFC 9110, IMF-fixdate) a segundos UTC, y lo que no es una fecha valida.
 * 2) El cliente HTTP (src/apps/web_net.c) con una red simulada: que rs.fecha trae la Date de la respuesta (y 0 si no viene).
 * 3) hora_red_decide: hacen falta dos fuentes que coincidan en 5 s; una sola, o fuentes que no coinciden, no tocan el reloj. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include "soma_test.h"
#include "web_net.h"
#include "web_util.h"
#include "tcp.h"
#include "tls13.h"
#include "hora_red.h"

/* ---------------------------------------------------------------- red simulada (como tests/fuzz_http_201.c) */
void *kmalloc(size_t n) { return calloc(1, n ? n : 1); }
void kfree(void *p) { free(p); }
static uint64_t g_now; uint64_t web_now_ms(void) { return g_now += 7; }
void web_yield(void) {}
void net_client_lock(void) {} void net_client_unlock(void) {}
uint8_t net_ip[4] = { 10, 0, 2, 15 };
int bootinfo_disabled(const char *f) { (void)f; return 0; }
static int g_dns;
int dns_resolve(const char *name, uint8_t *ip, uint32_t t)
{
    (void)t; g_dns++;
    static const struct { const char *n; uint8_t ip[4]; } T[] = {
        { "publico.test", { 93, 184, 216, 34 } }, { "otro.test", { 151, 101, 1, 1 } },
        { "router.test", { 192, 168, 1, 1 } },    { "nas.lan", { 192, 168, 1, 5 } }, { "intra.test", { 10, 1, 2, 3 } },
    };
    for (unsigned i = 0; i < sizeof T / sizeof T[0]; i++) if (!strcmp(name, T[i].n)) { memcpy(ip, T[i].ip, 4); return 1; }
    return 0;
}
static char g_resp[4096]; static uint32_t g_rl, g_rp; static int g_conns;
static char g_sent[8192]; static uint32_t g_sl;
static void responde(const char *extra)
{
    snprintf(g_resp, sizeof g_resp, "HTTP/1.1 200 OK\r\nContent-Type: text/plain\r\n%sContent-Length: 4\r\nConnection: close\r\n\r\nhola", extra ? extra : "");
    g_rl = (uint32_t)strlen(g_resp);
}
int tcp_connect(const uint8_t *ip, uint16_t port, uint32_t t) { (void)ip; (void)port; (void)t; g_rp = 0; g_sl = 0; g_conns++; return 3; }
int tcp_send(int h, const void *d, uint32_t len) { (void)h; if (g_sl + len < sizeof g_sent) { memcpy(g_sent + g_sl, d, len); g_sl += len; g_sent[g_sl] = 0; } return (int)len; }
int tcp_recv(int h, void *buf, uint16_t max, uint32_t t) { (void)h; (void)t; if (g_rp >= g_rl) return TCP_EOF; uint32_t n = g_rl - g_rp; if (n > max) n = max; memcpy(buf, g_resp + g_rp, n); g_rp += n; return (int)n; }
int tcp_close(int h) { (void)h; return 0; }
int tls13_verify = 1;
const char *tls13_err_name(int e) { (void)e; return "tls"; }
int tls13_connect(struct tls13 *t, const struct tls_io *io, const char *sni, uint32_t to) { (void)t; (void)io; (void)sni; (void)to; return -3; }
int tls13_connect_web(struct tls13 *t, const struct tls_io *io, const char *sni, uint32_t to, int h2) { (void)h2; return tls13_connect(t, io, sni, to); }   /* SOMA_1018 */
int tls13_send(struct tls13 *t, const void *d, uint32_t n) { (void)t; (void)d; (void)n; return 0; }
int tls13_recv(struct tls13 *t, void *buf, uint32_t max, uint32_t to) { (void)t; (void)buf; (void)max; (void)to; return 0; }
void tls13_close(struct tls13 *t) { (void)t; }

static int64_t F(const char *s) { return wn_http_fecha(s, (uint32_t)strlen(s)); }

int main(void)
{
    /* 1) fechas */
    CHECK(F(" Sun, 06 Nov 1994 08:49:37 GMT") == 784111777LL);
    CHECK(F("Thu, 01 Jan 1970 00:00:00 GMT") == 0);
    CHECK(F("Mon, 07 Dec 2026 12:34:56 GMT") == 1796646896LL);
    CHECK(F("Tue, 29 Feb 2028 23:59:59 GMT") == 1835481599LL);
    CHECK(F("wed, 1 jan 2031 00:00:00 gmt") == 1924992000LL);           /* minusculas y dia de una cifra */
    CHECK(F("Sunday, 06-Nov-94 08:49:37 GMT") == 0);                     /* formatos viejos: no */
    CHECK(F("Sun Nov  6 08:49:37 1994") == 0);
    CHECK(F("Sun, 06 Nov 1994 25:49:37 GMT") == 0);
    CHECK(F("Sun, 32 Nov 1994 08:49:37 GMT") == 0);
    CHECK(F("Sun, 06 Xyz 1994 08:49:37 GMT") == 0);
    CHECK(F("Sun, 06 Nov 1994 08:4") == 0);                               /* cortada */
    CHECK(F("") == 0); CHECK(F(",") == 0); CHECK(F("Sun, 06 Nov 0999 08:49:37 GMT") == 0);
    { const char *s = "Sun, 06 Nov 1994 08:49:37 GMT"; CHECK(wn_http_fecha(s, 20) == 0); }   /* no lee mas alla de n */

    /* 2) la cabecera llega a la respuesta */
    struct wn_resp rs; struct wn_req rq; int r;
    responde("Date: Mon, 07 Dec 2026 12:34:56 GMT\r\n");
    memset(&rq, 0, sizeof rq); rq.url = "http://publico.test/"; rq.timeout_ms = 1000; rq.sin_fechas = 1;
    r = wn_fetch(&rq, &rs); CHECK_EQ_INT(r, 0); CHECK_EQ_INT(rs.status, 200); CHECK(rs.fecha == 1796646896LL); wn_free(&rs);
    responde(0);
    r = wn_fetch(&rq, &rs); CHECK_EQ_INT(r, 0); CHECK(rs.fecha == 0); wn_free(&rs);
    responde("date: basura\r\n");
    r = wn_fetch(&rq, &rs); CHECK_EQ_INT(r, 0); CHECK(rs.fecha == 0); wn_free(&rs);

    /* 3) acuerdo entre fuentes */
    int64_t x;
    { int64_t d[3] = { 1000000, 1001000, 0 }; CHECK_EQ_INT(hora_red_decide(d, 3, &x), 2); CHECK(x == 1000000 || x == 1001000); }
    { int64_t d[3] = { 1000000, 0, 0 }; x = 7; CHECK_EQ_INT(hora_red_decide(d, 3, &x), 0); CHECK(x == 7); }   /* una sola: no */
    { int64_t d[3] = { 1000000, 9000000, 50000000 }; CHECK_EQ_INT(hora_red_decide(d, 3, &x), 0); }            /* nadie coincide */
    { int64_t d[3] = { 1000000, 1002000, 999000000 }; CHECK_EQ_INT(hora_red_decide(d, 3, &x), 2); CHECK(x >= 1000000 && x <= 1002000); }   /* uno miente: gana el par */
    { int64_t d[3] = { 1000000, 1001000, 1004000 }; CHECK_EQ_INT(hora_red_decide(d, 3, &x), 3); CHECK(x == 1001000); }   /* mediana */
    { int64_t d[3] = { 0, 0, 0 }; CHECK_EQ_INT(hora_red_decide(d, 3, &x), 0); }
    { int64_t d[3] = { 1000000, 1005000, 0 }; CHECK_EQ_INT(hora_red_decide(d, 3, &x), 0); }                  /* justo 5 s: no */
    TEST_MAIN_END("hora_red_587");
}
