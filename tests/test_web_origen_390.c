/* SOMA_390_NAVEGADOR_ORIGEN: mismo origen (CORS) y red local en el navegador.
 * 1) Las funciones puras de src/apps/web_cors.h.
 * 2) El cliente HTTP (src/apps/web_net.c) con una red simulada: que un subrecurso de una pagina de Internet no llega a la red local
 *    (ni siquiera abre la conexion), que la navegacion si, que una pagina abierta desde la red local carga lo suyo, que sin cookies
 *    no salen cookies, que sale la cabecera Origin y que se leen Access-Control-Allow-Origin/-Credentials. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include "soma_test.h"
#include "web_net.h"
#include "web_util.h"
#include "web_cors.h"
#include "tcp.h"
#include "tls13.h"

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

static int pide(const char *url, const char *referer, int top, int no_cookies, const char *origin, struct wn_resp *rs)
{
    struct wn_req rq; memset(&rq, 0, sizeof rq);
    rq.url = url; rq.referer = referer; rq.top_level = top; rq.no_cookies = no_cookies; rq.origin = origin; rq.timeout_ms = 1000;
    return wn_fetch(&rq, rs);
}

int main(void)
{
    /* ---- 1. funciones puras */
    { uint8_t a[4] = { 192, 168, 0, 1 }, b[4] = { 10, 9, 9, 9 }, c[4] = { 172, 16, 0, 1 }, d[4] = { 172, 32, 0, 1 }, e[4] = { 127, 0, 0, 1 },
      f[4] = { 169, 254, 1, 1 }, g[4] = { 100, 64, 0, 1 }, h[4] = { 100, 128, 0, 1 }, i[4] = { 8, 8, 8, 8 }, j[4] = { 0, 0, 0, 0 }, k[4] = { 172, 31, 255, 255 };
      CHECK(web_ip_privada(a)); CHECK(web_ip_privada(b)); CHECK(web_ip_privada(c)); CHECK(!web_ip_privada(d)); CHECK(web_ip_privada(e));
      CHECK(web_ip_privada(f)); CHECK(web_ip_privada(g)); CHECK(!web_ip_privada(h)); CHECK(!web_ip_privada(i)); CHECK(web_ip_privada(j)); CHECK(web_ip_privada(k)); }
    { uint8_t ip[4];
      CHECK(web_ip_literal("192.168.1.1", ip) && ip[3] == 1); CHECK(!web_ip_literal("192.168.1", ip)); CHECK(!web_ip_literal("192.168.1.256", ip));
      CHECK(!web_ip_literal("1.2.3.4.5", ip)); CHECK(!web_ip_literal("1.2.3.4x", ip)); CHECK(!web_ip_literal("", ip)); CHECK(!web_ip_literal("0001.2.3.4", ip)); }
    CHECK(web_host_privado("localhost")); CHECK(web_host_privado("LocalHost")); CHECK(web_host_privado("panel.localhost"));
    CHECK(web_host_privado("192.168.1.1")); CHECK(web_host_privado("127.0.0.1")); CHECK(web_host_privado("[::1]"));
    CHECK(!web_host_privado("example.com")); CHECK(!web_host_privado("8.8.8.8")); CHECK(!web_host_privado("localhost.example.com")); CHECK(!web_host_privado(""));
    { char h[130];
      CHECK(web_url_host("https://Usuario:clave@Host.Example:8443/x?y#z", h, sizeof h) && !strcmp(h, "host.example"));
      CHECK(web_url_host("http://[::1]:8080/", h, sizeof h) && !strcmp(h, "[::1]"));
      CHECK(web_url_host("http://192.168.1.1", h, sizeof h) && !strcmp(h, "192.168.1.1"));
      CHECK(web_url_host("https://a.example?q=@x.y", h, sizeof h) && !strcmp(h, "a.example"));
      CHECK(!web_url_host("about:blank", h, sizeof h)); CHECK(!web_url_host("http:///x", h, sizeof h)); CHECK(!web_url_host(0, h, sizeof h));
      char t[4]; CHECK(!web_url_host("http://demasiado.largo/", t, sizeof t)); }
    CHECK(web_mismo_origen("https://a.example", "HTTPS://A.example")); CHECK(!web_mismo_origen("https://a.example", "https://a.example:8443"));
    CHECK(!web_mismo_origen("https://a.example", "http://a.example")); CHECK(!web_mismo_origen("", ""));
    /* CORS */
    CHECK(web_cors_permite("https://a.example", "*", 0, 0));
    CHECK(!web_cors_permite("https://a.example", "*", 1, 1));                  /* el comodin no vale con cookies */
    CHECK(web_cors_permite("https://a.example", "https://a.example", 0, 0));
    CHECK(web_cors_permite("https://a.example", " https://a.example/ ", 0, 0));
    CHECK(!web_cors_permite("https://a.example", "https://a.example", 0, 1));   /* con cookies hace falta Allow-Credentials */
    CHECK(web_cors_permite("https://a.example", "https://a.example", 1, 1));
    CHECK(!web_cors_permite("https://a.example", "https://b.example", 1, 1));
    CHECK(!web_cors_permite("https://a.example", "https://a.example.malo", 0, 0));
    CHECK(!web_cors_permite("https://a.example", "null", 0, 0));
    CHECK(!web_cors_permite("https://a.example", "", 0, 0)); CHECK(!web_cors_permite("https://a.example", 0, 0, 0)); CHECK(!web_cors_permite("", "*", 0, 0));
    CHECK(web_red_local_permitida(0, 0)); CHECK(web_red_local_permitida(1, 1)); CHECK(!web_red_local_permitida(1, 0));

    /* ---- 2. el cliente HTTP con la red simulada */
    struct wn_resp rs; int r;
    responde(0);
    /* una pagina de Internet no llega a la red local: ni por IP, ni por nombre que resuelve alli, ni localhost; y no se conecta */
    g_conns = 0;
    r = pide("http://192.168.1.1/admin", "http://publico.test/", 0, 0, 0, &rs); CHECK_EQ_INT(r, -15); wn_free(&rs);
    r = pide("http://router.test/cgi?reboot=1", "http://publico.test/x", 0, 0, 0, &rs); CHECK_EQ_INT(r, -15); wn_free(&rs);
    r = pide("http://localhost:8090/api/fs", "http://publico.test/", 0, 0, 0, &rs); CHECK_EQ_INT(r, -15); wn_free(&rs);
    r = pide("http://intra.test/", "http://otro.test/", 0, 0, 0, &rs); CHECK_EQ_INT(r, -15); CHECK(strstr(rs.err, "red local") != 0); wn_free(&rs);
    CHECK_EQ_INT(g_conns, 0);
    /* lo de Internet, desde Internet: si */
    r = pide("http://otro.test/a.js", "http://publico.test/", 0, 0, 0, &rs); CHECK_EQ_INT(r, 0); CHECK_EQ_INT(rs.status, 200); CHECK(!rs.ip_private); wn_free(&rs);
    /* sin pagina (ordenes del sistema: curl, el LLM local) o desde file:/about: la red local se puede */
    r = pide("http://192.168.1.1/", 0, 0, 0, 0, &rs); CHECK_EQ_INT(r, 0); CHECK(rs.ip_private); wn_free(&rs);
    r = pide("http://192.168.1.1/", "about:blank", 0, 0, 0, &rs); CHECK_EQ_INT(r, 0); wn_free(&rs);
    r = pide("http://192.168.1.1/", "file:///usuario/a.html", 0, 0, 0, &rs); CHECK_EQ_INT(r, 0); wn_free(&rs);
    /* navegar (barra, enlace) a la red local desde una pagina de Internet: si */
    r = pide("http://router.test/", "http://publico.test/", 1, 0, 0, &rs); CHECK_EQ_INT(r, 0); CHECK(rs.ip_private); wn_free(&rs);
    /* una pagina abierta desde la red local carga lo suyo (nas.lan solo se sabe que es local al resolverlo) */
    r = pide("http://nas.lan/app.js", "http://nas.lan/", 0, 0, 0, &rs); CHECK_EQ_INT(r, -15); wn_free(&rs);   /* aun no se ha abierto */
    r = pide("http://nas.lan/", 0, 1, 0, 0, &rs); CHECK_EQ_INT(r, 0); wn_free(&rs);
    r = pide("http://nas.lan/app.js", "http://nas.lan/", 0, 0, 0, &rs); CHECK_EQ_INT(r, 0); wn_free(&rs);
    r = pide("http://192.168.1.1/", "http://nas.lan/panel", 0, 0, 0, &rs); CHECK_EQ_INT(r, 0); wn_free(&rs);
    r = pide("http://192.168.1.1/", "http://192.168.1.5/", 0, 0, 0, &rs); CHECK_EQ_INT(r, 0); wn_free(&rs);    /* IP local escrita tal cual */
    /* cookies y Origin */
    wn_cookie_clear();
    wn_cookie_store("http://otro.test/", "sesion=secreta; Path=/");
    r = pide("http://otro.test/api", "http://otro.test/", 0, 0, 0, &rs); CHECK_EQ_INT(r, 0); CHECK(strstr(g_sent, "Cookie: sesion=secreta") != 0); wn_free(&rs);
    /* SOMA_961_GALLETAS: pedida desde otro sitio ya no viaja (SameSite=Lax si no dice nada), y al llegar por un enlace si */
    r = pide("http://otro.test/api", "http://publico.test/", 0, 0, 0, &rs); CHECK_EQ_INT(r, 0); CHECK(strstr(g_sent, "Cookie:") == 0); wn_free(&rs);
    r = pide("http://otro.test/", "http://publico.test/", 1, 0, 0, &rs); CHECK_EQ_INT(r, 0); CHECK(strstr(g_sent, "Cookie: sesion=secreta") != 0); wn_free(&rs);
    r = pide("http://otro.test/api", "http://publico.test/", 0, 1, "http://publico.test", &rs); CHECK_EQ_INT(r, 0);
    CHECK(strstr(g_sent, "Cookie:") == 0); CHECK(strstr(g_sent, "\r\nOrigin: http://publico.test\r\n") != 0); wn_free(&rs);
    /* una respuesta pedida sin credenciales no deja cookies (Fetch: credentials "omit") */
    { char ck[256];
      responde("Set-Cookie: rastreo=1; Path=/\r\n");
      r = pide("http://otro.test/px", "http://publico.test/", 0, 1, "http://publico.test", &rs); CHECK_EQ_INT(r, 0); wn_free(&rs);
      wn_cookie_header("http://otro.test/", ck, sizeof ck, 0); CHECK(strstr(ck, "rastreo") == 0);
      r = pide("http://otro.test/px", "http://publico.test/", 0, 0, 0, &rs); CHECK_EQ_INT(r, 0); wn_free(&rs);
      wn_cookie_header("http://otro.test/", ck, sizeof ck, 0); CHECK(strstr(ck, "rastreo=1") != 0); }
    /* cabeceras CORS de la respuesta */
    responde("Access-Control-Allow-Origin: http://publico.test\r\nAccess-Control-Allow-Credentials: true\r\n");
    r = pide("http://otro.test/api", "http://publico.test/", 0, 0, "http://publico.test", &rs); CHECK_EQ_INT(r, 0);
    CHECK(!strcmp(rs.acao, "http://publico.test")); CHECK(rs.acac); CHECK(web_cors_permite("http://publico.test", rs.acao, rs.acac, 1)); wn_free(&rs);
    responde("access-control-allow-origin: *\r\n");
    r = pide("http://otro.test/api", "http://publico.test/", 0, 1, "http://publico.test", &rs); CHECK_EQ_INT(r, 0);
    CHECK(!strcmp(rs.acao, "*")); CHECK(!rs.acac); CHECK(web_cors_permite("http://publico.test", rs.acao, rs.acac, 0)); CHECK(!web_cors_permite("http://publico.test", rs.acao, rs.acac, 1)); wn_free(&rs);
    responde(0);
    r = pide("http://otro.test/api", "http://publico.test/", 0, 1, "http://publico.test", &rs); CHECK_EQ_INT(r, 0);
    CHECK(rs.acao[0] == 0); CHECK(!web_cors_permite("http://publico.test", rs.acao, rs.acac, 0)); wn_free(&rs);
    TEST_MAIN_END("web_origen_390");
}
