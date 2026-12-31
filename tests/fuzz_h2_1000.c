/* SOMA_1000_HTTP2: el cliente HTTP/2 del navegador (src/apps/web_h2.inc) en el anfitrion, con ASan y UBSan.
 * 1) los ejemplos de la RFC 7541 (C.4 y C.6); 2) cabeceras al azar de ida y vuelta, con tablas que desalojan;
 * 3) peticiones contra un servidor simulado que contesta bien; 4) el mismo servidor, con lo que manda roto al azar.
 * Uso: fuzz_h2_1000 [iteraciones] [semilla] */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <unistd.h>
#include <sys/random.h>   /* getentropy en un Mac */
#define SOMA_WEBSVC 1
#include "../src/apps/web_net.c"
void *kmalloc(size_t n) { return n > (64u << 20) ? 0 : calloc(1, n ? n : 1); }
void kfree(void *p) { free(p); }
static uint64_t g_now = 1000; uint64_t web_now_ms(void) { return g_now += 3; }
void web_yield(void) {}
void unet_idle(void) { g_now += 10; }
int wdl_inside(void) { return 0; }
void net_client_lock(void) {} void net_client_unlock(void) {}
uint8_t net_ip[4] = { 10, 0, 2, 15 }; uint32_t tls_trust_gen;
int bootinfo_disabled(const char *f) { (void)f; return 0; }
int dns_resolve(const char *name, uint8_t *ip, uint32_t t) { (void)name; (void)ip; (void)t; return 0; }
static uint32_t rs = 1;
static uint32_t rnd(void) { rs ^= rs << 13; rs ^= rs >> 17; rs ^= rs << 5; return rs; }
static uint32_t rn(uint32_t n) { return n ? rnd() % n : 0; }
int tcp_connect(const uint8_t *ip, uint16_t port, uint32_t t) { (void)ip; (void)port; (void)t; return 3; }
int tcp_send(int h, const void *d, uint32_t len) { (void)h; (void)d; return (int)len; }
int tcp_recv(int h, void *buf, uint16_t max, uint32_t t) { (void)h; (void)buf; (void)max; (void)t; return 0; }
int tcp_close(int h) { (void)h; return 0; }
/* solo los usa el WebSocket */
void sha1_init(struct sha1_ctx *c) { (void)c; } void sha1_update(struct sha1_ctx *c, const void *d, size_t n) { (void)c; (void)d; (void)n; } void sha1_final(struct sha1_ctx *c, uint8_t *o) { (void)c; memset(o, 0, 20); }
int tls13_verify = 1;
const char *tls13_err_name(int e) { (void)e; return "tls"; }

/* el servidor: junta lo que le llega, contesta a cada peticion con su camino como cuerpo repetido */
static struct wb s_ent, s_sal; static struct hp_tab s_te, s_ts; static uint32_t s_pos; static int s_ini, s_roto, s_subida, s_malas, s_html; static uint32_t s_cuerpo = 40000;
static void s_trama(int tipo, int mar, uint32_t id, const char *d, uint32_t n) { h2_cab(&s_sal, n, tipo, mar, id); wb_addn(&s_sal, d, n); }
static void s_contesta(uint32_t id, const char *cam)
{
    struct wb b = {0}; char v[64]; hp_pon(&s_ts, &b, ":status", 7, "200", 3, 1); hp_pon(&s_ts, &b, "content-type", 12, s_html ? "text/html" : "text/plain", s_html ? 9 : 10, 1);
    for (int i = 0; i < 12; i++) { snprintf(v, sizeof v, "x-%u", rn(40)); char w[64]; snprintf(w, sizeof w, "valor %u", rn(9)); hp_pon(&s_ts, &b, v, (uint32_t)strlen(v), w, (uint32_t)strlen(w), (int)rn(2)); }
    uint32_t c = rn(b.len); s_trama(1, 0, id, b.p, c); s_trama(9, 4, id, b.p + c, b.len - c); wb_free(&b);
    uint32_t cl = (uint32_t)strlen(cam); char t[3000]; for (uint32_t i = 0; i < s_cuerpo;) { uint32_t n = 1 + rn(2999); if (n > s_cuerpo - i) n = s_cuerpo - i; for (uint32_t k = 0; k < n; k++) t[k] = cam[(i + k) % cl]; i += n; if (rn(5) == 0) s_trama(6, 0, 0, "12345678", 8); s_trama(0, i >= s_cuerpo && rn(2) ? 1 : 0, id, t, n); if (s_sal.p[s_sal.len - n - 5] & 1) return; }
    s_trama(0, 1, id, "", 0);
}
static void s_mira(void)
{
    if (!s_ini) { if (s_ent.len < 24) return; if (memcmp(s_ent.p, "PRI * HTTP/2.0\r\n\r\nSM\r\n\r\n", 24)) { s_malas++; return; } s_ini = 1; memmove(s_ent.p, s_ent.p + 24, s_ent.len -= 24); s_te.max = s_ts.max = 4096; char a[12] = { 0, 1, 0, 0, 1, 0, 0, 3, 0, 0, 0, 50 }; s_trama(4, 0, 0, a, 12); }
    while (s_ent.len >= 9) {
        const uint8_t *b = (const uint8_t *)s_ent.p; uint32_t l = (uint32_t)b[0] << 16 | (uint32_t)b[1] << 8 | b[2], id = rd32(b + 5); if (s_ent.len < 9 + l) return;
        if (b[3] == 1) { struct wb t = {0}; int st; if (hp_lee(&s_te, b + 9, l, &t, &st)) s_malas++; wb_free(&t); if (b[4] & 1) { char cam[32]; snprintf(cam, sizeof cam, "/camino-%u;", id); s_contesta(id, cam); } }
        if (b[3] == 0) { s_subida += (int)l; if (l) { char q[4] = { 0, 0, (char)(l >> 8), (char)l }; s_trama(8, 0, id, q, 4); s_trama(8, 0, 0, q, 4); } if (b[4] & 1) s_contesta(id, "subido;"); }
        memmove(s_ent.p, s_ent.p + 9 + l, s_ent.len -= 9 + l);
    }
}
static void s_nueva(void) { s_ent.len = s_sal.len = 0; s_pos = 0; s_ini = 0; hp_vacia(&s_te); hp_vacia(&s_ts); }
int tls13_connect(struct tls13 *t, const struct tls_io *io, const char *sni, uint32_t to) { (void)io; (void)sni; (void)to; t->h2 = 0; return -1; }
int tls13_connect_h2(struct tls13 *t, const struct tls_io *io, const char *sni, uint32_t to) { (void)io; (void)sni; (void)to; s_nueva(); t->h2 = 1; return 0; }
int tls13_connect_web(struct tls13 *t, const struct tls_io *io, const char *sni, uint32_t to, int h2) { return h2 ? tls13_connect_h2(t, io, sni, to) : tls13_connect(t, io, sni, to); }   /* SOMA_1018 */
int tls13_send(struct tls13 *t, const void *d, uint32_t n) { (void)t; if (s_roto && !rn(60)) return -1; wb_addn(&s_ent, d, n); s_mira(); return 0; }
int tls13_recv(struct tls13 *t, void *buf, uint32_t max, uint32_t to)
{
    (void)t; if (s_pos >= s_sal.len) { g_now += to; return s_roto && !rn(6) ? TLS_IO_EOF : 0; }
    uint32_t n = 1 + rn(rn(3) ? 16000 : 30); if (n > max) n = max; if (n > s_sal.len - s_pos) n = s_sal.len - s_pos;
    memcpy(buf, s_sal.p + s_pos, n); s_pos += n;
    if (s_roto) for (uint32_t i = 0; i < n; i++) if (!rn(90)) ((uint8_t *)buf)[i] = (uint8_t)(rn(2) ? rnd() : ((uint8_t *)buf)[i] ^ (1 << rn(8)));
    return (int)n;
}
void tls13_close(struct tls13 *t) { (void)t; }

static int mal; static void ve(int ok, const char *q) { if (!ok) { mal++; printf("MAL %s\n", q); } }
static uint32_t hex(const char *s, uint8_t *d) { uint32_t n = 0; for (; *s; s += 2) { unsigned v; sscanf(s, "%2x", &v); d[n++] = (uint8_t)v; } return n; }
static void rfc(void)
{
    static const char *const P[3][2] = {
        { "828684418cf1e3c2e5f23a6ba0ab90f4ff", "" }, { "828684be5886a8eb10649cbf", "cache-control: no-cache\r\n" }, { "828785bf408825a849e95ba97d7f8925a849e95bb8e8b4bf", "custom-key: custom-value\r\n" } };
    static const char *const R[3][2] = {
        { "488264025885aec3771a4b6196d07abe941054d444a8200595040b8166e082a62d1bff6e919d29ad171863c78f0b97c8e9ae82ae43d3", "cache-control: private\r\ndate: Mon, 21 Oct 2013 20:13:21 GMT\r\nlocation: https://www.example.com\r\n" },
        { "4883640effc1c0bf", "cache-control: private\r\ndate: Mon, 21 Oct 2013 20:13:21 GMT\r\nlocation: https://www.example.com\r\n" },
        { "88c16196d07abe941054d444a8200595040b8166e084a62d1bffc05a839bd9ab77ad94e7821dd7f2e6c7b335dfdfcd5b3960d5af27087f3672c1ab270fb5291f9587316065c003ed4ee5b1063d5007",
          "cache-control: private\r\ndate: Mon, 21 Oct 2013 20:13:22 GMT\r\nlocation: https://www.example.com\r\ncontent-encoding: gzip\r\nset-cookie: foo=ASDJKHQKBZXOQWEOPIUAXQWEOIU; max-age=3600; version=1\r\n" } };
    static const int E[3] = { 302, 307, 200 }; uint8_t d[400]; int st; struct hp_tab t; memset(&t, 0, sizeof t); t.max = 4096;
    for (int i = 0; i < 3; i++) { struct wb o = {0}; uint32_t n = hex(P[i][0], d); ve(!hp_lee(&t, d, n, &o, &st) && !strcmp(o.p ? o.p : "", P[i][1]), "RFC 7541 C.4"); wb_free(&o); }
    hp_vacia(&t); t.max = 256;
    for (int i = 0; i < 3; i++) { struct wb o = {0}; uint32_t n = hex(R[i][0], d); ve(!hp_lee(&t, d, n, &o, &st) && st == E[i] && !strcmp(o.p ? o.p : "", R[i][1]), "RFC 7541 C.6"); wb_free(&o); }
    ve(t.num == 3 && t.oct == 215, "RFC 7541 C.6: tabla"); hp_vacia(&t);
}
static void vuelta(void)
{
    struct hp_tab a, b; memset(&a, 0, sizeof a); memset(&b, 0, sizeof b); a.max = b.max = 100 + rn(4000);
    for (int v = 0; v < 30; v++) {
        struct wb o = {0}, q = {0}, r = {0}; int st;
        for (uint32_t i = rn(20); i; i--) { char n[40], w[400]; snprintf(n, sizeof n, rn(3) ? "x-cab-%u" : "accept", rn(30)); uint32_t k = rn(rn(5) ? 20 : 399); memset(w, 'a' + (int)rn(3), k); w[k] = 0; hp_pon(&a, &o, n, (uint32_t)strlen(n), w, k, (int)rn(3)); wb_add(&q, n); wb_add(&q, ": "); wb_add(&q, w); wb_add(&q, "\r\n"); }
        ve(!hp_lee(&b, (const uint8_t *)o.p, o.len, &r, &st) && r.len == q.len && !memcmp(r.p ? r.p : "", q.p ? q.p : "", q.len), "cabeceras de ida y vuelta"); ve(a.num == b.num && a.oct == b.oct, "tablas iguales");
        wb_free(&o); wb_free(&q); wb_free(&r);
    }
    hp_vacia(&a); hp_vacia(&b);
}
/* SOMA_1341_AMEDIAS: mientras se mira una pagina a medio bajar se cede el turno, y otra descarga lee de la misma conexion: le llega mas a esta. Lo que se mira no puede cambiar ni irse */
static int s_ojeadas;
static uint32_t suma(const char *t, uint32_t n) { uint32_t h = n; for (uint32_t i = 0; i < n; i++) h = h * 31 + (uint8_t)t[i]; return h; }
static void ojea(void *ud, const char *t, uint32_t n, const char *url)
{
    (void)ud; (void)url; const uint32_t h = suma(t, n); s_ojeadas++;
    for (int i = 0; i < H2_CON; i++) if (s_h2[i].uso && !s_h2[i].leyendo) for (int k = 0; k < 6; k++) h2_lee(&s_h2[i], 1);
    ve(suma(t, n) == h, "lo que se mira de una pagina a medias no cambia");
}
static int pide(uint32_t bn, int *hl, struct wb *o)
{
    static const uint8_t ip[4] = { 1, 2, 3, 4 }; static char cuerpo[200000]; struct wn_curso C; memset(&C, 0, sizeof C); if (s_html) C.ojea = ojea;
    char req[400]; int n = snprintf(req, sizeof req, "%s /a%u HTTP/1.1\r\nHost: h2.test\r\nUser-Agent: prueba\r\nCookie: a=%u\r\nConnection: keep-alive\r\n%s\r\n", bn ? "POST" : "GET", rn(5), rn(3), bn ? "Content-Type: text/plain\r\n" : "");
    int r = http_exchange(ip, 443, req, (uint32_t)n, bn ? cuerpo : 0, bn, o, 8u << 20, 8000, hl, 0, "h2.test", &C); return r ? r : C.corte ? 100 + C.corte : 0;
}
int main(int argc, char **argv)
{
    int it = argc > 1 ? atoi(argv[1]) : 3000; rs = argc > 2 ? (uint32_t)atoi(argv[2]) * 2654435761u | 1 : 1;
    rfc(); for (int i = 0; i < 60; i++) vuelta();
    for (int i = 0; i < 40; i++) { int hl = 0; struct wb o = {0}; uint32_t bn = i % 4 == 3 ? 1 + rn(190000) : 0; s_subida = 0; int r = pide(bn, &hl, &o); ve(!r && hl > 0 && o.len == (uint32_t)hl + s_cuerpo && !strncmp(o.p, "HTTP/1.1 200 \r\n", 15) && !strncmp(o.p + hl, bn ? "subido;" : "/camino-", 7) && s_subida == (int)bn, "peticion entera"); wb_free(&o); }
    s_html = 1; s_cuerpo = 400000; for (int i = 0; i < 20; i++) { int hl = 0; struct wb o = {0}; int r = pide(0, &hl, &o); ve(!r && hl > 0 && o.len == (uint32_t)hl + s_cuerpo, "peticion que se mira a medias"); wb_free(&o); }
    ve(s_ojeadas > 40, "se mira varias veces"); s_html = 0;
    ve(!s_malas, "lo que se manda se entiende"); s_roto = 1; s_cuerpo = 3000;
    int bien = 0; for (int i = 0; i < it; i++) { int hl = 0; struct wb o = {0}; if (!pide(rn(4) ? 0 : rn(40000), &hl, &o)) bien++; wb_free(&o); if (!rn(20)) g_now += 70000, wn_keepalive_prune(); }
    printf("fuzz_h2_1000: %d iteraciones, %d enteras, %d mal\n", it, bien, mal); return mal != 0;
}
