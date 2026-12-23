/* SOMA_982_WEBSOCKET (RFC 6455), incluido en web_net.c. Una conexion abierta en los dos sentidos: corre entera en su corrutina (web_red.inc), que
 * lee tramas y, entre lectura y lectura, manda lo que la pagina haya dejado en la cola. */
static void ws_b64(const uint8_t *d, uint32_t n, char *o)
{
    static const char T[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/"; uint32_t k = 0;
    for (uint32_t i = 0; i < n; i += 3) { uint32_t v = (uint32_t)d[i] << 16 | (i + 1 < n ? (uint32_t)d[i + 1] << 8 : 0) | (i + 2 < n ? d[i + 2] : 0); o[k++] = T[v >> 18]; o[k++] = T[(v >> 12) & 63]; o[k++] = i + 1 < n ? T[(v >> 6) & 63] : '='; o[k++] = i + 2 < n ? T[v & 63] : '='; }
    o[k] = 0;
}
/* valor de una cabecera de la respuesta (n en minusculas, con dos puntos) */
static void ws_cab(const char *h, const char *fin, const char *n, char *o, uint32_t cap)
{
    uint32_t nl = wu_strlen(n); o[0] = 0;
    for (const char *l = h; l < fin; ) { const char *e = l; while (e < fin && *e != '\r') e++; if (wu_startsi(l, n)) { const char *v = l + nl; while (v < e && *v == ' ') v++; wu_copyn(o, v, (uint32_t)(e - v), cap); return; } l = e + 2; }
}
#define WS_MAX (64u << 20)
#ifdef WEB_HOST_TEST
#include <unistd.h>
static void web_azar(void *p, uint32_t n) { (void)!getentropy(p, n); }
#else
void rng_bytes(void *p, size_t n);
static void web_azar(void *p, uint32_t n) { rng_bytes(p, n); }
#endif
struct wscon { int h; struct tls13 *tls; struct tioctx ctx; struct wn_ws *w; struct wb ent, msj; int op, cerrando; };
static int ws_env(struct wscon *c, const void *d, uint32_t n) { const uint8_t *p = (const uint8_t *)d; while (n) { uint32_t k = n > 8192 ? 8192 : n; if ((c->tls ? tls13_send(c->tls, p, k) : tio_send(&c->ctx, p, k)) < 0) return -1; p += k; n -= k; } return 0; }
static int ws_trama(struct wscon *c, int op, const char *d, uint32_t n)  /* lo que sale del cliente va siempre con mascara */
{
    uint8_t m[4]; web_azar(m, 4); struct wb b = {0}; uint8_t h[14]; uint32_t k = 0; h[k++] = (uint8_t)(0x80 | op);
    if (n < 126) h[k++] = (uint8_t)(0x80 | n); else if (n < 65536) { h[k++] = 0x80 | 126; h[k++] = (uint8_t)(n >> 8); h[k++] = (uint8_t)n; } else { h[k++] = 0x80 | 127; for (int i = 0; i < 4; i++) h[k++] = 0; for (int i = 3; i >= 0; i--) h[k++] = (uint8_t)(n >> (8 * i)); }
    memcpy(h + k, m, 4); k += 4; wb_addn(&b, (const char *)h, k); wb_addn(&b, d, n); if (b.err) { wb_free(&b); return -1; }
    for (uint32_t i = 0; i < n; i++) b.p[k + i] = (char)((uint8_t)b.p[k + i] ^ m[i & 3]);
    int r = ws_env(c, b.p, b.len); wb_free(&b); return r;
}
static void ws_corta(struct wscon *c, int cod) { char q[2] = { (char)(cod >> 8), (char)cod }; if (!c->cerrando) (void)ws_trama(c, 8, q, 2); c->cerrando = 1; c->w->codigo = 1006; }
/* las tramas completas de c->ent. 1 = acabo la conexion */
static int ws_lee(struct wscon *c)
{
    struct wn_ws *w = c->w; uint32_t o = 0; int fin = 0;
    while (!fin) {
        const uint8_t *p = (const uint8_t *)c->ent.p + o; uint32_t n = c->ent.len - o, k = 2; if (n < 2) break;
        int op = p[0] & 15, ult = p[0] >> 7; uint64_t l = p[1] & 127;
        if ((p[0] & 0x70) || (p[1] & 128) || (op > 2 && op < 8) || op > 10 || (op >= 8 && (!ult || l > 125))) { ws_corta(c, 1002); fin = 1; break; }
        if (l == 126) { if (n < 4) break; l = (uint32_t)p[2] << 8 | p[3]; k = 4; } else if (l == 127) { if (n < 10) break; l = 0; for (int i = 0; i < 8; i++) l = l << 8 | p[2 + i]; k = 10; }
        if (l > WS_MAX || c->msj.len + l > WS_MAX) { ws_corta(c, 1009); fin = 1; break; }
        if (n - k < l) break;
        const char *d = (const char *)p + k; uint32_t dl = (uint32_t)l; o += k + dl;
        if (op == 9) { if (!c->cerrando) (void)ws_trama(c, 10, d, dl); continue; }
        if (op == 10) continue;
        if (op == 8) {
            w->codigo = dl >= 2 ? (uint8_t)d[0] << 8 | (uint8_t)d[1] : 1005; w->limpio = 1; if (dl > 2) wu_copyn(w->razon, d + 2, dl - 2, sizeof w->razon);
            if (!c->cerrando) (void)ws_trama(c, 8, d, dl >= 2 ? 2 : 0);
            c->cerrando = 1; fin = 1; break;
        }
        if ((op == 0) != (c->op != 0)) { ws_corta(c, 1002); fin = 1; break; }
        if (op) c->op = op;
        if (ult && !c->msj.len) { w->mensaje(w->ud, c->op == 2, d, dl); c->op = 0; continue; }      /* entero en una trama: sin copias */
        wb_addn(&c->msj, d, dl); if (c->msj.err) { ws_corta(c, 1009); fin = 1; break; }
        if (ult) { w->mensaje(w->ud, c->op == 2, c->msj.p ? c->msj.p : "", c->msj.len); wb_free(&c->msj); c->op = 0; }
    }
    if (o) { memmove(c->ent.p, c->ent.p + o, c->ent.len - o); c->ent.len -= o; if (!c->ent.len && c->ent.cap > (1u << 20)) wb_free(&c->ent); }
    return fin;
}
static int ws_corre(struct wn_ws *w)
{
    struct wn_url u; char url[WN_URL_MAX]; w->codigo = 1006; w->limpio = 0; w->razon[0] = 0;
    if (wu_startsi(w->url, "wss://")) { wu_copy(url, "https://", sizeof url); wu_copy(url + 8, w->url + 6, sizeof url - 8); } else if (wu_startsi(w->url, "ws://")) { wu_copy(url, "http://", sizeof url); wu_copy(url + 7, w->url + 5, sizeof url - 7); } else return -1;
    if (wn_url_parse(url, &u)) return -1;
    int seg = wu_streq(u.scheme, "https"); uint8_t ip[4]; if (seg && !https_direct()) return -14;      /* la pasarela de pruebas no lleva websockets */
    int pub = wn_ref_publica(w->origen); if (pub && web_host_privado(u.host)) return -15;
    if (!resolve_host(u.host, ip)) return -12;
    if (pub && web_ip_privada(ip)) return -15;                              /* como en fetch: Internet no entra en la red de casa */
    struct wscon c; memset(&c, 0, sizeof c); c.w = w; c.h = tcp_connect(ip, (uint16_t)u.port, 8000); if (c.h < 0) return -1;
    c.ctx.h = c.h;
    if (seg) {
        c.tls = (struct tls13 *)kmalloc(sizeof *c.tls); if (!c.tls) { tcp_close(c.h); return -3; }
        struct tls_io io = { &c.ctx, tio_send, tio_recv, tio_now, tio_yield };
#if !defined(SOMA_NETSVC) && !defined(WEB_HOST_TEST)
        tls_trust_setup();
#endif
        if (tls13_connect_web(c.tls, &io, u.host, 15000, 0)) { kfree(c.tls); tcp_close(c.h); return -14; }
    }
    struct wb r = {0}; uint8_t az[20]; char clave[32], ok[32], v[200]; web_azar(az, 16); ws_b64(az, 16, clave);
    { struct sha1_ctx s; sha1_init(&s); sha1_update(&s, clave, wu_strlen(clave)); sha1_update(&s, "258EAFA5-E914-47DA-95CA-C5AB0DC85B11", 36); sha1_final(&s, az); ws_b64(az, 20, ok); }
    wb_add(&r, "GET "); wb_add(&r, u.path[0] ? u.path : "/"); wb_add(&r, " HTTP/1.1\r\n");
    { char hv[160]; wu_copy(hv, u.host, sizeof hv - 8); if (u.port != (seg ? 443 : 80)) { uint32_t n = wu_strlen(hv); hv[n++] = ':'; wu_itoa(u.port, hv + n); } append_hdr(&r, "Host", hv); }
    append_hdr(&r, "Connection", "Upgrade"); append_hdr(&r, "Upgrade", "websocket"); append_hdr(&r, "Pragma", "no-cache"); append_hdr(&r, "Cache-Control", "no-cache");
    append_hdr(&r, "User-Agent", "Mozilla/5.0 (X11; SOMA) AppleWebKit/605.1.15 (KHTML, like Gecko) Version/26.0 SOMA-Browser/2.0 Safari/605.1.15"); append_hdr(&r, "Accept-Language", "es-ES,es;q=0.9,en;q=0.8");
    if (w->origen && *w->origen) append_hdr(&r, "Origin", w->origen);
    append_hdr(&r, "Sec-WebSocket-Version", "13"); append_hdr(&r, "Sec-WebSocket-Key", clave); if (w->protos && *w->protos) append_hdr(&r, "Sec-WebSocket-Protocol", w->protos);
    { static char ck[WN_GAL_CAB]; char oh[160]; wn_url_origin(url, oh, sizeof oh); struct wn_url d; int mismo = w->origen && !wn_url_parse(w->origen, &d) && wn_mismo_sitio(d.host, u.host); if (wn_cookie_header_ctx(url, ck, sizeof ck, mismo ? WN_GAL_PROPIA : WN_GAL_AJENA) > 0) append_hdr(&r, "Cookie", ck); }
    wb_add(&r, "\r\n"); int rc = r.err || ws_env(&c, r.p, r.len) ? -2 : 0; wb_free(&r);
    char *t = (char *)kmalloc(16384); if (!t) rc = -3;
    uint64_t lim = web_now_ms() + 15000; int hecho = 0;
    while (!rc && !hecho) {
        if (*w->cierra || web_now_ms() > lim) { rc = -13; break; }
        int n = c.tls ? tls13_recv(c.tls, t, 16384, 50) : tio_recv(&c.ctx, (uint8_t *)t, 16384, 50); if (n < 0) { rc = -2; break; }
        if (n) wb_addn(&c.ent, t, (uint32_t)n);
        int f = -1; for (uint32_t i = 3; i < c.ent.len && f < 0; i++) if (c.ent.p[i] == '\n' && !memcmp(c.ent.p + i - 3, "\r\n\r\n", 4)) f = (int)i + 1;
        if (f < 0) { if (c.ent.len > 32768 || c.ent.err) rc = -7; continue; }
        const char *h = c.ent.p, *e = h + f; int st = c.ent.len > 12 && !memcmp(h, "HTTP/1.1 ", 9) ? wu_atoi(h + 9) : 0;
        for (const char *l = h; l < e; ) { const char *q = l; while (q < e && *q != '\r') q++; if (wu_startsi(l, "set-cookie:")) { char s[512]; l += 11; while (*l == ' ') l++; wu_copyn(s, l, (uint32_t)(q - l), sizeof s); wn_cookie_store(url, s); } l = q + 2; }
        ws_cab(h, e, "sec-websocket-accept:", v, sizeof v); if (st != 101 || !wu_streq(v, ok)) { rc = -7; break; }
        ws_cab(h, e, "sec-websocket-protocol:", v, sizeof v);
        memmove(c.ent.p, c.ent.p + f, c.ent.len - (uint32_t)f); c.ent.len -= (uint32_t)f; hecho = 1; w->abre(w->ud, v);
    }
    uint64_t fin = 0;
    while (!rc) {
        if (c.ent.len && ws_lee(&c)) break;
        char *d; uint32_t n; int op; while (!c.cerrando && (op = w->saca(w->ud, &d, &n)) != 0) { int m = ws_trama(&c, op, d, n); kfree(d); if (m) { rc = -2; break; } if (op == 8) { c.cerrando = 1; fin = web_now_ms() + 3000; } }
        if (rc || *w->cierra == 2 || (fin && web_now_ms() > fin)) break;
        int k = c.tls ? tls13_recv(c.tls, t, 16384, 12) : tio_recv(&c.ctx, (uint8_t *)t, 16384, 12); if (k < 0) break;
        if (k) { wb_addn(&c.ent, t, (uint32_t)k); if (c.ent.err) { ws_corta(&c, 1009); break; } }
    }
    if (c.tls) kfree(c.tls);
    tcp_close(c.h); wb_free(&c.ent); wb_free(&c.msj); kfree(t); return rc;
}
struct ws_arg { struct wn_ws *w; int rc; };
static void ws_hilo(void *u) { struct ws_arg *a = (struct ws_arg *)u; a->rc = ws_corre(a->w); }
int wn_ws_corre(struct wn_ws *w)
{
    struct ws_arg a = { w, -3 };
#ifdef WN_FETCH_OWN_STACK
    char *stk = (char *)kmalloc(256u * 1024u); if (!stk) { w->codigo = 1006; return -3; }
    pila_canario_pon(stk); web_call_on_stack((char *)(((uintptr_t)stk + 256u * 1024u) & ~(uintptr_t)15), ws_hilo, &a);
    if (!pila_canario_ok(stk)) __builtin_trap();
    kfree(stk);
#else
    ws_hilo(&a);
#endif
    if (a.rc && web_diag_hook) { char m[200]; uint32_t k = wu_copy(m, a.rc == -12 ? "websocket: no se encuentra el servidor " : a.rc == -7 ? "websocket: el servidor no lo acepta " : a.rc == -15 ? "websocket: a la red de casa, no " : "websocket: sin conexion ", 60); k += wu_copy(m + k, w->url, sizeof m - k); web_diag_hook('H', m, k); }
    return a.rc;
}
