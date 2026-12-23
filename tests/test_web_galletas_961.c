/* SOMA_961_GALLETAS: el tarro de cookies (src/apps/web_galletas.inc, dentro de web_net.c): tamanos, caducidad, SameSite, dominios y
 * sufijos, prefijos, limites y la copia que guarda el nucleo. Lo que ve una pagina, en tests/web/961_sesiones.html. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include "soma_test.h"
#include "web_net.h"
#include "web_util.h"
#include "tcp.h"
#include "tls13.h"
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
int tls13_recv(struct tls13 *t, void *b, uint32_t m, uint32_t to) { (void)t; (void)b; (void)m; (void)to; return -1; }
void tls13_close(struct tls13 *t) { (void)t; }
static uint64_t g_ahora = 1798000000000ull;                            /* diciembre de 2026 */
uint64_t web_epoch_ms(void) { return g_ahora; }
static char o[20000];
static const char *H(const char *u, int ctx) { wn_cookie_header_ctx(u, o, sizeof o, ctx); return o; }
#define EQ(u, ctx, s) do { const char *r_ = H(u, ctx); if (strcmp(r_, s)) printf("  linea %d: \"%s\"\n", __LINE__, r_); CHECK(!strcmp(r_, s)); } while (0)
int main(void)
{
    /* tamanos: una sesion de verdad (varios miles de caracteres, nombre largo) */
    static char v[4300], sc[4600]; memset(v, 'a', 3900); snprintf(sc, sizeof sc, "__Secure-next-auth.session-token.0.un_nombre_bien_largo_para_probar=%s; Path=/; Secure; HttpOnly; SameSite=Lax", v);
    wn_cookie_store("https://chat.sitio.com/", sc); H("https://chat.sitio.com/", 0); CHECK(strlen(o) > 3900 && strstr(o, "probar=aaa"));
    CHECK(wn_cookie_header("https://chat.sitio.com/", o, sizeof o, 1) == 0);                     /* HttpOnly: el JavaScript no la ve */
    wn_cookie_store_js("https://chat.sitio.com/", "__Secure-next-auth.session-token.0.un_nombre_bien_largo_para_probar=robada; Secure"); H("https://chat.sitio.com/", 0); CHECK(!strstr(o, "robada"));
    memset(v, 'b', 4200); snprintf(sc, sizeof sc, "enorme=%s", v); wn_cookie_clear(); wn_cookie_store("https://a.com/", sc); EQ("https://a.com/", 0, "");
    /* SameSite */
    wn_cookie_clear(); wn_cookie_store("https://banco.com/", "s=1; SameSite=Strict"); wn_cookie_store("https://banco.com/", "l=1; SameSite=Lax"); wn_cookie_store("https://banco.com/", "n=1; SameSite=None; Secure"); wn_cookie_store("https://banco.com/", "d=1"); wn_cookie_store("https://banco.com/", "x=1; SameSite=None");
    EQ("https://banco.com/", WN_GAL_PROPIA, "s=1; l=1; n=1; d=1; x=1"); EQ("https://banco.com/", WN_GAL_AJENA, "n=1"); EQ("https://banco.com/", WN_GAL_LLEGA, "l=1; n=1; d=1; x=1");
    EQ("https://banco.com/", WN_GAL_LLEGA_POST, "n=1; d=1; x=1"); g_ahora += 300000; EQ("https://banco.com/", WN_GAL_LLEGA_POST, "n=1");
    CHECK(wn_mismo_sitio("a.b.claude.ai", "claude.ai")); CHECK(!wn_mismo_sitio("uno.github.io", "dos.github.io")); CHECK(wn_mismo_sitio("www.bbc.co.uk", "static.bbc.co.uk")); CHECK(!wn_mismo_sitio("bbc.co.uk", "itv.co.uk")); CHECK(!wn_mismo_sitio("10.0.0.1", "11.0.0.1")); CHECK(wn_mismo_sitio("www.ejemplo.es", "ejemplo.es"));
    /* dominio */
    wn_cookie_clear(); wn_cookie_store("https://www.sitio.com/", "a=1; Domain=.sitio.com"); wn_cookie_store("https://www.sitio.com/", "b=1"); wn_cookie_store("https://www.sitio.com/", "c=1; Domain=com"); wn_cookie_store("https://www.sitio.co.uk/", "c=1; Domain=co.uk"); wn_cookie_store("https://yo.github.io/", "c=1; Domain=github.io");
    EQ("https://api.sitio.com/", 0, "a=1"); EQ("https://www.sitio.com/", 0, "a=1; b=1"); EQ("https://otro.com/", 0, ""); EQ("https://otro.co.uk/", 0, ""); EQ("https://tu.github.io/", 0, ""); EQ("https://malsitio.com/", 0, "");
    /* Secure y prefijos */
    wn_cookie_clear(); wn_cookie_store("http://s.com/", "a=1; Secure"); wn_cookie_store("https://s.com/", "b=1; Secure"); EQ("https://s.com/", 0, "b=1"); EQ("http://s.com/", 0, "");
    wn_cookie_store("https://s.com/", "__Host-a=1; Secure; Path=/"); wn_cookie_store("https://s.com/", "__Host-b=1; Secure; Path=/x"); wn_cookie_store("https://s.com/", "__Host-c=1; Secure; Path=/; Domain=s.com"); wn_cookie_store("https://s.com/", "__Secure-d=1"); EQ("https://s.com/", 0, "b=1; __Host-a=1");
    /* caducidad y orden */
    wn_cookie_clear(); wn_cookie_store("https://t.com/", "a=1; Max-Age=60"); wn_cookie_store("https://t.com/", "b=1; Max-Age=600; Expires=Thu, 01 Jan 1970 00:00:00 GMT"); wn_cookie_store("https://t.com/p/q", "c=1; Path=/p"); EQ("https://t.com/p/z", 0, "c=1; a=1; b=1"); g_ahora += 61000; EQ("https://t.com/p", 0, "c=1; b=1"); EQ("https://t.com/pz", 0, "b=1");
    wn_cookie_store("https://t.com/", "b=2"); EQ("https://t.com/", 0, "b=2");
    /* la copia: vuelve igual; una rota no se acepta */
    uint32_t n = wn_cookie_export(0, 0); uint8_t *b = malloc(n); CHECK_EQ_INT(wn_cookie_export(b, n), n); CHECK_EQ_INT(wn_cookie_export(b, n - 1), 0); (void)wn_cookie_export(b, n); wn_cookie_clear(); CHECK_EQ_INT(wn_cookie_import(b, n), 0); EQ("https://t.com/p", 0, "c=1; b=2"); CHECK(wn_cookie_import(b, n - 1) != 0); b[0] ^= 1; CHECK(wn_cookie_import(b, n) != 0); free(b); EQ("https://t.com/p", 0, "c=1; b=2");
    /* limites: 180 por sitio (sale la menos usada) y no se queda sin sitio para otros */
    wn_cookie_clear(); for (int i = 0; i < 300; i++) { snprintf(sc, sizeof sc, "k%d=1", i); g_ahora += 1000; wn_cookie_store("https://m.com/", sc); }
    H("https://m.com/", 0); int k = 0; for (char *q = o; (q = strstr(q, "=1")); q++) k++; CHECK_EQ_INT(k, 180); CHECK(strstr(o, "k299=1") && !strstr(o, "k0=1"));
    for (int i = 0; i < 2500; i++) { snprintf(sc, sizeof sc, "https://s%d.com/", i); wn_cookie_store(sc, "a=1"); } EQ("https://s2499.com/", 0, "a=1");
    wn_cookie_clear(); TEST_MAIN_END("web_galletas_961");
}
