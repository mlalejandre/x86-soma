/* SOMA_PARCHE_NAVEGADOR: cliente HTTP/1.1 (redirecciones, chunked, gzip, cookies). HTTPS mediante la pasarela del host. */
#include "web_net.h"
#include "web_inflate.h"
#include "web_diag.h"
#if defined(SOMA_WEBSVC)
#include "web_dl.h"
#endif
#include "tcp.h"
#include "tls13.h"      /* SOMA_176A: HTTPS directo (TLS 1.3 propio) */
#if defined(SOMA_WEBSVC) && (!defined(WEB_HOST_TEST) || defined(BANCO_BROTLI))   /* SOMA_1126: el banco tambien, que hay servidores que mandan Brotli se pida o no */
#define WN_BROTLI 1
#include "web_wfont.h"   /* SOMA_348: wbr_decode */
#endif
#include "dns.h"
#include "net.h"
#include "web_cors.h"   /* SOMA_390_NAVEGADOR_ORIGEN */
#if SOMA_WEB_ASYNC_IMAGES
#include "mutex.h"
#include "thread.h"
/* Protege cookie-jar, DNS cache, estado de pasarela y las peticiones del propio
 * navegador cuando hay hilo de imagenes. El net_client_lock sigue protegiendo TCP.
 * Se registra ANTES de arrancar el hilo para poder liberar el mutex tras un kill. */
static struct kmutex soma151_http_mutex;
static int soma151_http_ready;
void wn_http_lock_init(void)
{
    if (soma151_http_ready) return;
    kmutex_init(&soma151_http_mutex, "web_http_151");
    soma151_http_ready = 1;
}
static void soma151_http_lock(void) { if (soma151_http_ready) kmutex_lock(&soma151_http_mutex); }
static void soma151_http_unlock(void) { if (soma151_http_ready) kmutex_unlock(&soma151_http_mutex); }
#else
static void soma151_http_lock(void) { }
static void soma151_http_unlock(void) { }
#endif
static int soma151_is_cancelled(const volatile int *flag)
{
    return flag && __atomic_load_n(flag, __ATOMIC_ACQUIRE);
}

/* ------------------------------ URL ------------------------------ */
int wn_url_parse(const char *url, struct wn_url *u)
{
    memset(u, 0, __builtin_offsetof(struct wn_url, path)); u->path[0] = u->frag[0] = 0; u->has_host = 0;   /* SOMA_1038: no los 8 KB de la ruta */
    const char *p = url; while (wu_isspace(*p)) p++;
    const char *c = p; while (wu_isalnum(*c) || *c == '+' || *c == '-' || *c == '.') c++;
    if (*c == ':' && c > p) {
        uint32_t l = (uint32_t)(c - p); if (l >= sizeof u->scheme) return -1;
        for (uint32_t i = 0; i < l; i++) u->scheme[i] = (char)wu_lower(p[i]);
        p = c + 1;
    } else return -1;
    if (p[0] == '/' && p[1] == '/') {
        p += 2; u->has_host = 1; const char *e = p; while (*e && *e != '/' && *e != '?' && *e != '#') e++;
        const char *at = 0; for (const char *q = p; q < e; q++) if (*q == '@') at = q; if (at) p = at + 1;
        const char *colon = 0; for (const char *q = p; q < e; q++) if (*q == ':') colon = q;
        const char *he = colon && e > colon ? colon : e;
        if (p < e && *p == '[') { he = e; colon = 0; }
        uint32_t hl = (uint32_t)(he - p); if (hl >= sizeof u->host) hl = sizeof u->host - 1;
        for (uint32_t i = 0; i < hl; i++) u->host[i] = (char)wu_lower(p[i]);
        u->host[hl] = 0;
        if (colon) u->port = wu_atoi(colon + 1);
        p = e;
    }
    if (!u->port) u->port = wu_streq(u->scheme, "https") ? 443 : (wu_streq(u->scheme, "http") ? 80 : 0);
    const char *f = p; while (*f && *f != '#') f++;
    uint32_t pl = (uint32_t)(f - p); if (pl >= sizeof u->path) pl = sizeof u->path - 1;
    memcpy(u->path, p, pl); u->path[pl] = 0;
    if (*f == '#') wu_copy(u->frag, f + 1, sizeof u->frag);
    if (u->has_host && !u->path[0]) { u->path[0] = '/'; u->path[1] = 0; }
    if (u->has_host && u->path[0] == '?') { memmove(u->path + 1, u->path, wu_strlen(u->path) + 1); u->path[0] = '/'; }
    return 0;
}
static int scheme_is_hier(const char *s) { return wu_streq(s, "http") || wu_streq(s, "https") || wu_streq(s, "file") || wu_streq(s, "ftp"); }
void wn_url_origin(const char *url, char *out, uint32_t max)
{
    out[0] = 0; struct wn_url *u = (struct wn_url *)kmalloc(sizeof *u); if (!u) return;          /* SOMA_1016_PILA: 8 KiB fuera de la pila */
    if (wn_url_parse(url, u) || !u->has_host) { kfree(u); return; }
    uint32_t n = wu_copy(out, u->scheme, max); wu_copy(out + n, "://", max - n); n = wu_strlen(out); n += wu_copy(out + n, u->host, max - n);
    int def = wu_streq(u->scheme, "https") ? 443 : 80;
    if (u->port && u->port != def && n + 2 < max) { out[n++] = ':'; char t[12]; wu_itoa(u->port, t); wu_copy(out + n, t, max - n); }
    kfree(u);
}
/* SOMA 188B: con URL de 8192 la resolucion necesitaba ~80 KiB de pila (la llaman hilos con 60). Los bufer de trabajo viven en el
 * monton: un bloque que se reserva una vez y se reutiliza; si esta ocupado (otro hilo o la llamada recursiva de "//host") se usa
 * uno temporal. */
struct wn_rscr { char r[WN_URL_MAX + 64]; struct wn_url ru, bu; char path[WN_URL_MAX + 64]; char refn[WN_URL_MAX + 64]; char t[WN_URL_MAX + 80]; char bp[WN_URL_MAX]; char o[WN_URL_MAX + 300]; char tail[WN_URL_MAX]; char res[WN_URL_MAX]; };
static void remove_dots(char *path, char *tail, char *res)
{
    char *q = path; while (*q && *q != '?') q++;
    wu_copy(tail, q, WN_URL_MAX); *q = 0;
    uint32_t rl = 0;
    const char *s = path;
    while (*s) {
        if (s[0] == '.' && s[1] == '.' && (s[2] == '/' || !s[2])) { while (rl > 0 && res[rl - 1] != '/') rl--; if (rl > 0) rl--; while (rl > 0 && res[rl - 1] != '/') rl--; s += s[2] ? 3 : 2; continue; }
        if (s[0] == '.' && (s[1] == '/' || !s[1])) { s += s[1] ? 2 : 1; continue; }
        if (s[0] == '/' && s[1] == '.' && s[2] == '.' && (s[3] == '/' || !s[3])) { while (rl > 0 && res[rl - 1] != '/') rl--; if (rl > 0) rl--; s += 3; if (!*s) res[rl++] = '/'; continue; }
        if (s[0] == '/' && s[1] == '.' && (s[2] == '/' || !s[2])) { s += 2; if (!*s) res[rl++] = '/'; continue; }
        if (rl + 1 < WN_URL_MAX) res[rl++] = *s;
        s++;
    }
    res[rl] = 0; if (!res[0]) { res[0] = '/'; res[1] = 0; }
    wu_copy(path, res, WN_URL_MAX); uint32_t l = wu_strlen(path); wu_copy(path + l, tail, WN_URL_MAX - l);
}
int wn_url_resolve(const char *base, const char *ref, char *out, uint32_t max);
static int resolve_impl(const char *base, const char *ref, char *out, uint32_t max, struct wn_rscr *S)
{
    char *r = S->r, *path = S->path, *refn = S->refn, *bp = S->bp, *o = S->o;
#define ru (S->ru)
#define bu (S->bu)
    while (wu_isspace(*ref)) ref++;
    uint32_t rl = wu_strlen(ref); while (rl && wu_isspace(ref[rl - 1])) rl--;
    wu_copyn(r, ref, rl, sizeof S->r);
    if (!wn_url_parse(r, &ru)) {   /* referencia absoluta */
        if (!scheme_is_hier(ru.scheme)) { wu_copy(out, r, max); return 0; }
        if (ru.has_host) { remove_dots(ru.path, S->tail, S->res); char org[200]; wn_url_origin(r, org, sizeof org); wu_copy(o, org, sizeof S->o); uint32_t n = wu_strlen(o); wu_copy(o + n, ru.path, sizeof S->o - n); n = wu_strlen(o); const char *al = wu_strchr(r, '#'); if (al && al[1]) wu_copy(o + n, al, sizeof S->o - n); wu_copy(out, o, max); return 0; }      /* SOMA_1039: lo de detras de # entero (iba por un sitio de 127 letras: el marco de los anuncios de Google lleva ahi su configuracion) */
    }
    if (wn_url_parse(base, &bu)) { wu_copy(out, r, max); return -1; }
    char org[200]; if (bu.has_host) wn_url_origin(base, org, sizeof org); else { wu_copy(org, bu.scheme, sizeof org); uint32_t n = wu_strlen(org); org[n++] = ':'; org[n] = 0; }
    const char *frag = 0;
    char *hash = 0; for (char *q = r; *q; q++) if (*q == '#') { hash = q; break; }
    wu_copy(refn, r, sizeof S->refn); if (hash) { refn[hash - r] = 0; frag = hash + 1; }
    if (r[0] == '/' && r[1] == '/') { char *t = S->t; wu_copy(t, bu.scheme, sizeof S->t); uint32_t n = wu_strlen(t); t[n++] = ':'; wu_copy(t + n, r, sizeof S->t - n); return wn_url_resolve(base, t, out, max); }
    if (!refn[0]) wu_copy(path, bu.path, sizeof S->path);
    else if (refn[0] == '/') wu_copy(path, refn, sizeof S->path);
    else if (refn[0] == '?') { wu_copy(bp, bu.path, sizeof S->bp); for (char *q = bp; *q; q++) if (*q == '?') { *q = 0; break; } wu_copy(path, bp, sizeof S->path); uint32_t n = wu_strlen(path); wu_copy(path + n, refn, sizeof S->path - n); }
    else {
        wu_copy(bp, bu.path, sizeof S->bp); for (char *q = bp; *q; q++) if (*q == '?') { *q = 0; break; }
        char *sl = 0; for (char *q = bp; *q; q++) if (*q == '/') sl = q;
        if (sl) sl[1] = 0; else { bp[0] = '/'; bp[1] = 0; }
        if (!bu.has_host && !bp[0]) { bp[0] = '/'; bp[1] = 0; }
        wu_copy(path, bp, sizeof S->path); uint32_t n = wu_strlen(path); wu_copy(path + n, refn, sizeof S->path - n);
    }
    if (refn[0]) remove_dots(path, S->tail, S->res);
    wu_copy(o, org, sizeof S->o); uint32_t n = wu_strlen(o);
    wu_copy(o + n, path, sizeof S->o - n); n = wu_strlen(o);
    if (frag && *frag) { o[n++] = '#'; wu_copy(o + n, frag, sizeof S->o - n); }
    wu_copy(out, o, max); return 0;
}
#undef ru
#undef bu
int wn_url_resolve(const char *base, const char *ref, char *out, uint32_t max)
{
    static struct wn_rscr *cache; static int busy;
    struct wn_rscr *S = 0; int own = 0;
    if (!__atomic_exchange_n(&busy, 1, __ATOMIC_ACQUIRE)) {
        if (!cache) cache = (struct wn_rscr *)kmalloc(sizeof *cache);
        if (cache) { S = cache; own = 1; } else __atomic_store_n(&busy, 0, __ATOMIC_RELEASE);
    }
    if (!S) { S = (struct wn_rscr *)kmalloc(sizeof *S); if (!S) { wu_copy(out, ref, max); return -1; } }
    int rc = resolve_impl(base, ref, out, max, S);
    if (own) __atomic_store_n(&busy, 0, __ATOMIC_RELEASE); else kfree(S);
    return rc;
}
void wn_url_encode(const char *s, char *out, uint32_t max)
{
    static const char hx[] = "0123456789ABCDEF"; uint32_t k = 0;
    for (; *s && k + 4 < max; s++) {
        unsigned char c = (unsigned char)*s;
        if (wu_isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~') out[k++] = (char)c;
        else { out[k++] = '%'; out[k++] = hx[c >> 4]; out[k++] = hx[c & 15]; }
    }
    out[k] = 0;
}

/* ------------------------------ cookies ------------------------------ */
#include "web_galletas.inc"   /* SOMA_961_GALLETAS */
/* ------------------------------ transporte ------------------------------ */
static uint8_t gw_ip[4] = { 10, 0, 2, 2 };
static int raw_gw_state = -1;     /* -1 desconocido, 0 no disponible, 1 disponible (puerto 8096) */
static uint64_t raw_gw_t;         /* SOMA_PARCHE_028_UI: cuando se vio que no estaba (se vuelve a probar pasado un rato) */
static int gw_caps;
int wn_gateway_caps(void) { soma151_http_lock(); int n = raw_gw_state == 1 ? gw_caps : 0; soma151_http_unlock(); return n; }

struct wn_medida wn_medida;                                             /* SOMA_1104_TIEMPOS */
#define WN_MIDE(q, t) do { uint32_t d_ = (uint32_t)(web_now_ms() - (t)); wn_medida.q.n++; wn_medida.q.suma += d_; if (d_ > wn_medida.q.max) wn_medida.q.max = d_; } while (0)
uint32_t wn_medida_texto(char *o, uint32_t cap)
{
    struct wb b = {0}; char d[16]; const struct wn_medida *m = &wn_medida;
#define N(v) (wu_itoa((int)(v), d), wb_add(&b, d))
#define G(t, q) do { wb_add(&b, t); N(m->q.n); if (m->q.n) { wb_add(&b, " (media "); N(m->q.suma / m->q.n); wb_add(&b, " ms, m\303\241ximo "); N(m->q.max); wb_add(&b, ")"); } } while (0)
    wb_add(&b, "Red: "); N(m->pet); wb_add(&b, " peticiones, "); N(m->octetos >> 10); wb_add(&b, " KB, "); N(m->reusadas); wb_add(&b, " por conexiones ya abiertas\n");
    G("  nombres (DNS): ", dns); G("; conexiones: ", tcp); G("; saludos cifrados: ", tls);
    uint32_t t = m->t0 ? (uint32_t)(web_now_ms() - m->t0) : 0; wb_add(&b, "\nMotor: trabajando "); N(t > m->ocio ? t - m->ocio : 0); wb_add(&b, " ms de "); N(t);
    wb_add(&b, "; pintando la ventana "); N(m->pin_n); wb_add(&b, " veces ("); N(m->pin_ms); wb_add(&b, " ms) y solo un trozo "); N(m->tro_n); wb_add(&b, " ("); N(m->tro_ms); wb_add(&b, " ms)\n");   /* SOMA_1113 */
#undef N
#undef G
    uint32_t n = b.p && !b.err ? wu_copy(o, b.p, cap) : 0; wb_free(&b); return n;
}
struct dnse { char host[96]; uint8_t ip[4]; uint64_t t; };
#define DNSC_N 128                /* SOMA_1101: eran 16; una portada usa veinte servidores, y cada uno olvidado se volvia a preguntar */
static struct dnse dnsc[DNSC_N]; static uint32_t dnsc_n;
static int resolve_host(const char *host, uint8_t *ip)
{
    int dots = 0, isip = 1; for (const char *s = host; *s; s++) { if (*s == '.') dots++; else if (!wu_isdigit(*s)) isip = 0; }
    if (isip && dots == 3) { const char *s = host; for (int i = 0; i < 4; i++) { int v = 0; while (wu_isdigit(*s)) v = v * 10 + (*s++ - '0'); ip[i] = (uint8_t)v; if (*s == '.') s++; } return 1; }
    uint64_t now = web_now_ms();
    for (int i = 0; i < DNSC_N; i++) if (dnsc[i].host[0] && wu_streq(dnsc[i].host, host) && now - dnsc[i].t < 300000) { memcpy(ip, dnsc[i].ip, 4); return 1; }
    if (!dns_resolve(host, ip, 4000)) { if (!dns_resolve(host, ip, 4000)) return 0; }
    WN_MIDE(dns, now);
    struct dnse *e = &dnsc[dnsc_n % DNSC_N]; for (int i = 0; i < DNSC_N; i++) if (wu_streq(dnsc[i].host, host)) { e = &dnsc[i]; break; }
    if (e == &dnsc[dnsc_n % DNSC_N]) dnsc_n++;
    if (wu_strlen(host) >= sizeof e->host) return 1;
    wu_copy(e->host, host, sizeof e->host); memcpy(e->ip, ip, 4); e->t = web_now_ms(); return 1;
}

static int find_hdr_end(const char *p, uint32_t n)
{
    for (uint32_t i = 0; i + 3 < n; i++) if (p[i] == '\r' && p[i + 1] == '\n' && p[i + 2] == '\r' && p[i + 3] == '\n') return (int)i + 4;
    return -1;
}
/* SOMA_176A: HTTPS directo. En QEMU (red 10.0.2.x) las paginas https siguen yendo por la pasarela del anfitrion; en una red real
 * (el portatil) no existe pasarela y SOMA habla TLS 1.3 directamente con el sitio. El certificado NO se verifica (ver tls13.c). */
#ifdef SOMA_NETSVC      /* SOMA_316_RED_AISLADA: servicio aislado de ring 3 (netsvc.elf): con TLS propio; si la red es real lo dice el nucleo */
extern int netsvc_https_directo;
static int https_direct(void) { return netsvc_https_directo; }
#else
extern uint8_t net_ip[4];
#ifdef __x86_64__
#include "bootfb.h"
#endif
static int https_direct(void)
{
#ifdef __x86_64__
    if (bootinfo_disabled("httpsdirecto")) return 0;                    /* soma.httpsdirecto=off: https solo por la pasarela, como antes */
#endif
#ifdef SOMA_FORCE_HTTPS_DIRECT
    return 1;                                                           /* solo pruebas en QEMU */
#else
    return !(net_ip[0] == 10 && net_ip[1] == 0 && net_ip[2] == 2);   /* SOMA_849_RED_ACTUAL: sin direccion todavia tampoco hay pasarela de QEMU: directo (y el error dira que mires la red) */
#endif
}
#endif
#if !defined(SOMA_NETSVC) && !defined(WEB_HOST_TEST)
#include "tls_trust.h"
int wn_https_unverified(void) { return https_direct() && !tls13_verify; }   /* SOMA_194: candado ambar solo con soma.tlsverificar=off; si no, verde = certificado verificado */
int wn_https_directo(void) { return https_direct(); }                    /* SOMA_316_RED_AISLADA: se lo dice a netsvc */
#else
int wn_https_unverified(void) { return https_direct(); }                 /* para el candado del navegador */
int wn_https_directo(void) { return https_direct(); }                    /* SOMA_849_RED_ACTUAL: tambien para el aviso de error */
#endif
static char tls_last_err[96];
const char *wn_tls_last_error(void) { return tls_last_err; }
struct tioctx { int h; };
static int tio_send(void *c, const uint8_t *d, uint32_t n) { int h = ((struct tioctx *)c)->h; while (n) { uint32_t k = n > 4096 ? 4096 : n; if (tcp_send(h, d, k) < 0) return -1; d += k; n -= k; } return 0; }
static int tio_recv(void *c, uint8_t *d, uint32_t max, uint32_t to) { int r = tcp_recv(((struct tioctx *)c)->h, d, (uint16_t)(max > 16384 ? 16384 : max), to); return r == TCP_EOF ? TLS_IO_EOF : r == TCP_ERR ? TLS_IO_ERR : r; }
static uint64_t tio_now(void) { return web_now_ms(); }
static void tio_yield(void) { web_yield(); }

/* SOMA_343_DESCARGAS: conexiones que siguen abiertas despues de una respuesta (HTTP/1.1 keep-alive). Cada peticion abria su TCP
 * (y en la red real su TLS 1.3 entero) y lo cerraba: en una portada, cien apretones TLS con el mismo servidor. Ahora una conexion
 * con respuesta completa (Content-Length o trozos), sin "Connection: close", se guarda hasta KA_IDLE_MS y la siguiente peticion GET
 * al mismo servidor (IP, puerto y nombre TLS) la reutiliza. Si al reutilizarla el servidor ya la habia cerrado, se repite con una
 * nueva (solo GET: un POST nunca se repite). Pocas: el nucleo tiene 16 conexiones TCP para todo el sistema. */
#define KA_N 12                       /* SOMA_1101: eran 4 */
#define KA_IDLE_MS 15000
struct kaconn { int used; uint8_t ip[4]; uint16_t port; char sni[96]; int h; struct tls13 *tls; struct tioctx ctx; uint64_t t; uint32_t gen; };
/* Solo en el proceso del navegador (que cierra las caducadas en su bucle). En el nucleo y en netsvc, como antes: una conexion por peticion. */
#if defined(SOMA_WEBSVC)
#define KA_ON 1
extern uint32_t tls_trust_gen;
static uint32_t ka_gen(void) { return tls_trust_gen ^ ((uint32_t)tls13_verify * 0x9E3779B9u); }
#else
#define KA_ON 0
static uint32_t ka_gen(void) { return 0; }
#endif
#if KA_ON
static void h2_poda(void);
#endif
static struct kaconn ka[KA_N];
static uint32_t ka_reused, ka_new;
static int ka_same(const struct kaconn *k, const uint8_t *ip, uint16_t port, const char *sni)
{
    return k->used && !memcmp(k->ip, ip, 4) && k->port == port && ((!sni && !k->sni[0]) || (sni && wu_streq(k->sni, sni)));
}
static void ka_close(struct kaconn *k)
{
    if (k->tls) { k->tls->io.ctx = &k->ctx; tls13_close(k->tls); kfree(k->tls); }
    tcp_close(k->h); k->used = 0; k->tls = 0;
}
static int ka_take(const uint8_t *ip, uint16_t port, const char *sni, struct tls13 **tls)
{
    uint64_t now = web_now_ms();
    for (int i = 0; i < KA_N; i++) {
        struct kaconn *k = &ka[i];
        if (!ka_same(k, ip, port, sni)) continue;
        if (now - k->t > KA_IDLE_MS || (sni && k->gen != ka_gen())) { ka_close(k); continue; }   /* caducada, o la confianza cambio */
        k->used = 0; *tls = k->tls; k->tls = 0; return k->h;
    }
    return -1;
}
static int ka_put(const uint8_t *ip, uint16_t port, const char *sni, int h, struct tls13 *tls)
{
    if (sni && wu_strlen(sni) >= sizeof ka[0].sni) return 0;
    struct kaconn *k = 0;
    for (int i = 0; i < KA_N; i++) if (!ka[i].used) { k = &ka[i]; break; }
    if (!k) { uint64_t o = ~0ull; for (int i = 0; i < KA_N; i++) if (ka[i].t < o) { o = ka[i].t; k = &ka[i]; } ka_close(k); }   /* la mas antigua sale */
    memcpy(k->ip, ip, 4); k->port = port; wu_copy(k->sni, sni ? sni : "", sizeof k->sni); k->h = h; k->tls = tls;
    k->ctx.h = h; if (tls) tls->io.ctx = &k->ctx; k->t = web_now_ms(); k->gen = ka_gen(); k->used = 1;
    return 1;
}
/* SOMA_345_NAVEGADOR_REAL: cierra la guardada que lleva mas tiempo sin usarse; 0 si no habia ninguna. El proceso del navegador tiene
 * un numero fijo de sockets (USER_MAX_SOCKETS_WEB): las guardadas no pueden impedir abrir una conexion nueva con otro servidor. */
static int ka_drop_oldest(void)
{
    struct kaconn *k = 0; uint64_t o = ~0ull;
    for (int i = 0; i < KA_N; i++) if (ka[i].used && ka[i].t < o) { o = ka[i].t; k = &ka[i]; }
    if (!k) return 0;
    ka_close(k); return 1;
}
/* cierra las guardadas que llevan demasiado sin usarse (el bucle del navegador lo llama de vez en cuando) */
void wn_keepalive_prune(void)
{
    uint64_t now = web_now_ms();
    for (int i = 0; i < KA_N; i++) if (ka[i].used && now - ka[i].t > KA_IDLE_MS) ka_close(&ka[i]);
#if KA_ON
    h2_poda();                                                           /* SOMA_1000 */
#endif
}
void wn_keepalive_stats(uint32_t *reused, uint32_t *nuevas) { if (reused) *reused = ka_reused; if (nuevas) *nuevas = ka_new; }
/* Una conexion completa: envia `req` y recoge la respuesta (cabeceras + cuerpo en bruto, completo segun CL/chunked/EOF). */
void (*wn_prog_hook)(const char *raw, uint32_t len, int fase);     /* SOMA_364_CHAT_VIVO */
/* SOMA_598_LLM_SIN_CORTES: por que acabo la ultima respuesta sin estar completa (0 = completa). Antes, al agotarse el tiempo o
 * llenarse el maximo, lo recibido se daba por bueno sin decir nada: una respuesta larga del modelo llegaba cortada. Y con
 * wn_inactividad (streaming), el plazo cuenta desde lo ultimo que llego: mientras el modelo escribe, no se acaba. */
/* SOMA_960_FETCH: con varias descargas a la vez (corrutinas) una variable global mezclaba el corte y el plazo de unas y otras: van en
 * wn_curso, que tambien lleva la lectura por trozos de una respuesta que se entrega segun llega. */
struct wn_curso { int corte, inactividad; uint64_t tope; const struct wn_vivo *vivo; const volatile int *aborta; const char *url; int no_redir;
                  int empezado, entregado, trozos; uint32_t pos; int64_t resto; uint64_t t_cab; int h2;
                  void (*ojea)(void *ud, const char *t, uint32_t n, const char *url); void *ojea_ud; uint32_t oj_sig; };   /* SOMA_1030: oj_sig: con cuanto cuerpo toca volver a mirar */
/* entrega lo nuevo del cuerpo (out[hl..]) a quien escucha, quitando el troceado */
static void curso_entrega(struct wn_curso *C, const char *p, uint32_t len)
{
    if (!C->empezado) return;
    if (!C->trozos) { if (len > C->pos) { C->vivo->datos(C->vivo->ud, p + C->pos, len - C->pos); C->pos = len; } return; }
    while (C->pos < len) {
        if (C->resto > 0) { uint32_t n = len - C->pos; if ((int64_t)n > C->resto) n = (uint32_t)C->resto; C->vivo->datos(C->vivo->ud, p + C->pos, n); C->pos += n; C->resto -= n; if (C->resto == 0) C->resto = -2; continue; }
        uint32_t i = C->pos;
        if (C->resto == -2) { if (len - i < 2) return; i += p[i] == '\r' ? 2 : 1; C->pos = i; C->resto = 0; continue; }   /* el CRLF que cierra el trozo */
        uint32_t e = i; while (e < len && p[e] != '\n') e++;
        if (e >= len) return;                                            /* la linea del tamano aun no esta entera */
        int64_t sz = 0; for (; i < e; i++) { int h = wu_ishex(p[i]) ? wu_hexval(p[i]) : -1; if (h < 0) break; sz = sz * 16 + h; if (sz > 0x7fffffff) return; }
        if (sz == 0) { C->pos = len; C->empezado = 0; return; }
        C->pos = e + 1; C->resto = sz;
    }
}
/* SOMA_960_FETCH: sin comprimir (y sin redirigir) se entrega segun llega; comprimida, al final */
static void cab_viva(struct wn_curso *C, const char *hp, int hl, int trozos)
{
    C->t_cab = web_now_ms(); if (!C->vivo) return;
    const char *he = hp + hl, *lo = wu_findi(hp, "\nlocation:"), *ce = wu_findi(hp, "\ncontent-encoding:"), *xs = wu_findi(hp, "\nx-soma-status:"); int st = wu_atoi(hp + 9);
    if ((hl > 12 && hp[9] == '3' && lo && lo < he && !C->no_redir) || (ce && ce < he && !wu_starts(ce + 18, " identity")) || (xs && xs < he)) return;
    C->empezado = C->entregado = 1; C->trozos = trozos; C->pos = (uint32_t)hl; C->resto = 0; C->vivo->cab(C->vivo->ud, st, hp, (uint32_t)hl, C->url);
}
static int dechunk(const char *p, uint32_t n, struct wb *out);
/* SOMA_1030_PRECARGA: deja leer lo que ha llegado de una pagina. Cada vez se descomprime desde el principio, pero solo cuando hay el doble que la anterior:
 * en total, como mucho otra vez lo que cuesta la pagina (unos milisegundos), y a cambio lo que pide sale una o dos idas y vueltas antes */
static void curso_mira(struct wn_curso *C, const char *p, uint32_t len, int hl);
/* SOMA_1341_AMEDIAS: se mira una copia. Descomprimir y analizar ceden el turno, y entonces otra descarga que lee de la misma conexion HTTP/2 puede traer mas de esta pagina: `out` cambiaba
 * de sitio a mitad y se seguia leyendo de donde ya no estaba. Entre reservar y copiar no se cede. */
static void curso_ojea(struct wn_curso *C, const struct wb *out, int hl)
{
    const uint32_t len = out->len; if (!C->ojea || hl <= 0 || len < (uint32_t)hl + (C->oj_sig ? C->oj_sig : 1500)) return;
    char *q = (char *)kmalloc((size_t)len + 1); if (!q) return;
    memcpy(q, out->p, len); q[len] = 0; curso_mira(C, q, len, hl); kfree(q);
}
static void curso_mira(struct wn_curso *C, const char *p, uint32_t len, int hl)
{
    const char *he = p + hl, *ct = wu_findi(p, "\ncontent-type:"), *ce = wu_findi(p, "\ncontent-encoding:"), *te = wu_findi(p, "\ntransfer-encoding:");
    if (wu_atoi(p + 9) != 200 || !ct || ct >= he || !wu_startsi(ct + 14 + (ct[14] == ' '), "text/html")) { C->ojea = 0; return; }
    const char *b = he; uint32_t n = len - (uint32_t)hl; struct wb d = {0}, u = {0}; C->oj_sig = n * 2;
    if (te && te < he && wu_findi(te, "chunked") && wu_findi(te, "chunked") < he) { (void)dechunk(b, n, &d); b = d.p; n = d.len; }
    if (ce && ce < he && n) {
        const char *v = ce + 18; while (*v == ' ') v++;
        if (wu_startsi(v, "gzip") || wu_startsi(v, "deflate")) { (void)wz_inflate((const uint8_t *)b, n, wu_startsi(v, "gzip") ? 2 : 3, &u, 4u << 20); b = u.p; n = u.len; }
#ifdef WN_BROTLI
        else if (wu_startsi(v, "br")) { (void)wbr_decode((const uint8_t *)b, n, &u, 4u << 20); b = u.p; n = u.len; }
#endif
        else if (!wu_startsi(v, "identity")) n = 0;
    }
    if (b && n) C->ojea(C->ojea_ud, b, n, C->url);
    wb_free(&d); wb_free(&u);
}
#if KA_ON
#include "web_h2.inc"   /* SOMA_1000_HTTP2 */
#endif
static int http_exchange1(const uint8_t *ip, uint16_t port, const char *req, uint32_t reqlen, const char *body, uint32_t blen,
                         struct wb *out, uint32_t max_total, uint32_t timeout_ms, int *hdr_len_out,
                         const volatile int *cancel, const char *tls_sni, struct wn_curso *C, int con_h2)
{
    (void)con_h2;
    uint64_t deadline = web_now_ms() + timeout_ms;
    net_client_lock();
    int es_head = reqlen > 5 && !memcmp(req, "HEAD ", 5);                             /* SOMA_960: su respuesta no trae cuerpo aunque diga su tamano */
    int keep_ok = KA_ON && !cancel && !blen && reqlen > 4 && !memcmp(req, "GET ", 4);   /* SOMA_343_DESCARGAS: solo GET se reutiliza o repite */
#if KA_ON && !defined(WEB_HOST_TEST)
    if (keep_ok && tls_sni) tls_trust_setup();                       /* la generacion de la confianza, al dia antes de reutilizar */
#endif
    int reused = 0, tried_fresh = 0;
again:;
    int h = -1;
    struct tls13 *tls = 0; struct tioctx tctx = { -1 };
    if (keep_ok && !tried_fresh) { h = ka_take(ip, port, tls_sni, &tls); reused = h >= 0; }
    if (reused) { tctx.h = h; if (tls) tls->io.ctx = &tctx; ka_reused++; goto conectada; }
    ka_new++;
#if SOMA_WEB_ASYNC_IMAGES
    if (cancel) {
        h = tcp_connect_start(ip, port);
        uint64_t connect_deadline = web_now_ms() + (timeout_ms > 8000 ? 8000 : timeout_ms);
        if (h >= 0) {
            int st = 0;
            while (!soma151_is_cancelled(cancel) && web_now_ms() < connect_deadline &&
                   (st = tcp_connect_poll(h)) == 0) thread_sleep(1);
            if (st != 1) {
                if (st == 0) tcp_close(h); /* tcp_connect_poll libera por si mismo en error */
                net_client_unlock(); return soma151_is_cancelled(cancel) ? -13 : -1;
            }
        }
    } else
#endif
    { uint64_t t_c = web_now_ms(); h = tcp_connect(ip, port, timeout_ms > 8000 ? 8000 : timeout_ms); if (h >= 0) WN_MIDE(tcp, t_c); }
#if KA_ON
    if (h < 0 && (ka_drop_oldest() || h2_suelta_vieja())) { tried_fresh = 1; goto again; }   /* SOMA_345: sin hueco; se cierra una guardada y otra vez */
#endif
#if defined(SOMA_WEBSVC)
    /* SOMA_960_FETCH: el proceso tiene 8 conexiones (SOMA_1101: 32); con varias descargas vivas, no abrir a la primera suele ser que no queda hueco: se espera */
    if (h < 0 && wdl_live() > 3 && web_now_ms() + 4000 < deadline) { uint64_t fin = web_now_ms() + 4000; while (h < 0 && web_now_ms() < fin && !(C->aborta && *C->aborta)) { uint64_t t = web_now_ms() + 40; while (web_now_ms() < t) unet_idle(); h = tcp_connect(ip, port, 8000); } }
#endif
    if (h < 0) { net_client_unlock(); return -1; }
    tctx.h = h;
    if (tls_sni) {                                                       /* SOMA_176A: apreton de manos TLS 1.3 sobre la conexion TCP */
        tls = (struct tls13 *)kmalloc(sizeof *tls);
        if (!tls) { tcp_close(h); net_client_unlock(); return -3; }
        struct tls_io io = { &tctx, tio_send, tio_recv, tio_now, tio_yield };
        uint64_t left = deadline > web_now_ms() ? deadline - web_now_ms() : 1000; if (left > 20000) left = 20000;
        uint64_t t_s = web_now_ms();
#if !defined(SOMA_NETSVC) && !defined(WEB_HOST_TEST)
        tls_trust_setup();                                               /* SOMA_194: autoridades de confianza, reloj y politica */
#endif
#if KA_ON
        if (tls13_connect_web(tls, &io, tls_sni, (uint32_t)left, !cancel && con_h2)) {      /* SOMA_1018: TLS 1.3, y 1.2 para quien no lo sepa */
#else
        if (tls13_connect_web(tls, &io, tls_sni, (uint32_t)left, 0)) {
#endif
            const char *en = tls13_err_name(tls->err); uint32_t k = 0; while (en[k] && k < 86) { tls_last_err[k] = en[k]; k++; } tls_last_err[k] = 0;
            if (tls->alert) { tls_last_err[k++] = ' '; tls_last_err[k++] = '('; k += wu_itoa(tls->alert, tls_last_err + k); tls_last_err[k++] = ')'; tls_last_err[k] = 0; }
            kfree(tls); tcp_close(h); net_client_unlock(); return -14;
        }
        WN_MIDE(tls, t_s);
#if KA_ON
        if (!cancel && con_h2) {                                         /* SOMA_1000: el servidor habla HTTP/2: la conexion pasa a ser de todas */
            h2_apunta(tls_sni, tls->h2 ? 1 : 2, 0);
            if (tls->h2) { net_client_unlock(); if (h2_nueva(ip, port, tls_sni, h, tls)) return -101; tls13_close(tls); kfree(tls); tcp_close(h); return -102; }
        }
#endif
    }
conectada:;
    if (!reqlen) {                                                        /* SOMA_1104: solo habia que abrirla (wn_preconecta): se guarda para quien la pida */
        if (KA_ON && ka_put(ip, port, tls_sni, h, tls)) { net_client_unlock(); return 0; }
        if (tls) { tls13_close(tls); kfree(tls); } tcp_close(h); net_client_unlock(); return -1;
    }
    int rc = 0, fin_ok = 0, conn_close = 0;
#define XSEND(d, n) (tls ? tls13_send(tls, (d), (n)) : tcp_send(h, (d), (n)))
    if (XSEND(req, reqlen) < 0) {
        if (reused) { if (tls) kfree(tls); tcp_close(h); reused = 0; tried_fresh = 1; goto again; }   /* la guardada ya no servia */
        rc = -2;
    }
    else if (blen) {
        uint32_t off = 0; while (off < blen && rc == 0) { uint32_t c = blen - off > 1200 ? 1200 : blen - off; if (XSEND(body + off, c) < 0) rc = -2; off += c; }
    }
    int hl = -1; int chunked = 0; int64_t clen = -1;
    char *tmp = (char *)kmalloc(16384); if (!tmp) { tcp_close(h); net_client_unlock(); return -3; }
    while (rc == 0) {
        if (soma151_is_cancelled(cancel) || (C->aborta && *C->aborta)) { rc = -13; break; }
        if (web_now_ms() > deadline) { rc = out->len ? 0 : -4; C->corte = WN_CORTE_TIEMPO; break; }
        /* 100 ms en el hilo IO permite reaccionar a un cambio de pagina.
         * El contrato de tcp_recv(0) es: no hay datos todavia. */
        int n = tls ? tls13_recv(tls, tmp, 16384, cancel || C->aborta ? 100 : 3000) : tcp_recv(h, tmp, 16384, cancel || C->aborta ? 100 : 3000);
        if (tls) { if (n == TLS_IO_EOF) n = TCP_EOF; else if (n == TLS_IO_ERR) n = TCP_ERR; }
        if (n > 0) {
            if (out->len + (uint32_t)n > max_total) { rc = 0; C->corte = WN_CORTE_TAMANO; break; }
            if (C->inactividad) { deadline = web_now_ms() + timeout_ms; if (C->tope && deadline > C->tope) deadline = C->tope; }    /* SOMA_598: llega algo: el plazo vuelve a empezar */
            if (wn_prog_hook) wn_prog_hook(out->p, out->len, 0);          /* SOMA_364_CHAT_VIVO */
            wb_addn(out, tmp, (uint32_t)n); if (out->err) { rc = -3; break; }
            if (wn_prog_hook) wn_prog_hook(out->p, out->len, 1);
            wu_tick();                 /* SOMA_PARCHE_028_UI: con datos llegando sin pausa el bucle no cedia nunca la CPU */
            if (hl < 0) {
                hl = find_hdr_end(out->p, out->len);
                if (hl > 0) {
                    const char *hp = out->p; const char *he = out->p + hl;
                    if (!wu_starts(hp, "HTTP/1.1")) conn_close = 1;          /* SOMA_343: HTTP/1.0 cierra al acabar */
                    for (const char *l = hp; l < he; ) {
                        const char *e = l; while (e < he && *e != '\r') e++;
                        if (wu_startsi(l, "connection:") && wu_findi(l, "close") && wu_findi(l, "close") < e) conn_close = 1;
                        if (wu_startsi(l, "content-length:")) clen = wu_atoi(l + 15);
                        else if (wu_startsi(l, "transfer-encoding:") && wu_findi(l, "chunked") && wu_findi(l, "chunked") < e) chunked = 1;
                        l = e + 2;
                    }
                    if (es_head) { clen = 0; chunked = 0; }
                    cab_viva(C, hp, hl, chunked);
                    if (wu_starts(hp, "HTTP/1.1 204") || wu_starts(hp, "HTTP/1.1 304") || wu_starts(hp, "HTTP/1.0 204")) clen = 0;
                }
            }
            if (hl > 0) {
                curso_entrega(C, out->p, out->len); curso_ojea(C, out, hl);
                if (clen >= 0 && out->len >= (uint32_t)hl + (uint32_t)clen) { fin_ok = out->len == (uint32_t)hl + (uint32_t)clen; break; }
                if (chunked && out->len >= 5 && out->len > (uint32_t)hl && !memcmp(out->p + out->len - 5, "0\r\n\r\n", 5)) { fin_ok = 1; break; }
            }
            continue;
        }
        if (n == TCP_EOF || n == TCP_ERR) {
            if (reused && !out->len) {                                  /* SOMA_343: el servidor cerro la guardada: otra vez con una nueva */
                kfree(tmp); if (tls) kfree(tls); tcp_close(h); reused = 0; tried_fresh = 1; goto again;
            }
            if (!out->len && n == TCP_ERR) rc = -5;
            if (out->len && n == TCP_ERR) C->corte = WN_CORTE_RED;          /* SOMA_598: la conexion se rompio a medias */
            break;
        }
        web_yield();
    }
    kfree(tmp);
    if (rc == 0 && keep_ok && fin_ok && !conn_close && ka_put(ip, port, tls_sni, h, tls)) {   /* SOMA_343: se guarda abierta */
        net_client_unlock();
        *hdr_len_out = hl;
        return 0;
    }
    if (tls) { if (rc == 0 || rc == -4) tls13_close(tls); kfree(tls); }   /* SOMA_176A */
    /* Si se cancela un recurso, evitar esperar los tres RTO de tcp_close.
     * Este hilo de IO solo posee la conexion de esta imagen. */
#if SOMA_WEB_ASYNC_IMAGES
    if (rc == -13 && cancel && thread_current() && tcp_owner(h) == thread_current()->tid)
        tcp_cleanup_for_thread(thread_current()->tid);
    else
#endif
        tcp_close(h);
    net_client_unlock();
    *hdr_len_out = hl;
    if (rc == 0 && hl < 0) rc = -6;
    return rc;
}
/* SOMA_1000_HTTP2: por la conexion HTTP/2 que ya haya con ese servidor; si no, una nueva. Las de HTTP/1.1 esperan su turno aqui */
static int http_exchange(const uint8_t *ip, uint16_t port, const char *req, uint32_t reqlen, const char *body, uint32_t blen, struct wb *out, uint32_t max_total, uint32_t timeout_ms, int *hdr_len_out, const volatile int *cancel, const char *tls_sni, struct wn_curso *C)
{
#if KA_ON
    static int h1_vivas; static uint32_t h1_de[32]; int con_h2 = tls_sni && !cancel; uint64_t fin = web_now_ms() + timeout_ms;
    if (cancel) return http_exchange1(ip, port, req, reqlen, body, blen, out, max_total, timeout_ms, hdr_len_out, cancel, tls_sni, C, 0);
#if !defined(WEB_HOST_TEST)
    if (tls_sni) tls_trust_setup();
#endif
    for (int v = 0; v < 6;) {
        if (con_h2) {
            struct h2con *c = h2_busca(ip, port, tls_sni);
            if (c) { int r = h2_pide(c, req, reqlen, body, blen, out, max_total, timeout_ms, hdr_len_out, C); if (r != -100) return r; out->len = 0; v++; continue; }
            int i = h2_sabe(tls_sni); if (i >= 0 && s_h2_sabe[i].si != 2 && s_h2_sabe[i].conectando && web_now_ms() - s_h2_sabe[i].conectando < 9000 && web_now_ms() < fin && !(C->aborta && *C->aborta)) { unet_idle(); continue; }   /* otra esta abriendo la conexion: se espera a ver cual es */
        }
        /* SOMA_1101_RED_SIN_ESPERAS: con 32 conexiones, a la vez hasta 24 menos las de HTTP/2 (y no menos de 10) y seis por servidor, como los demas navegadores. Antes, entre 3 y 5 en total */
        int n2 = 0, mias = 0; for (int i = 0; i < H2_CON; i++) n2 += s_h2[i].uso;
        uint32_t cual = 2166136261u ^ port; if (tls_sni) for (const char *q = tls_sni; *q; q++) cual = (cual ^ (uint8_t)*q) * 16777619u; else for (int i = 0; i < 4; i++) cual = (cual ^ ip[i]) * 16777619u;
        for (int i = 0; i < 32; i++) mias += h1_de[i] == cual;
        int cabe = 24 - n2 < 10 ? 10 : 24 - n2;
        if ((h1_vivas >= cabe || mias >= 6) && wdl_inside() && !(C->aborta && *C->aborta)) { fin = web_now_ms() + timeout_ms; unet_idle(); continue; }
        if (con_h2) h2_apunta(tls_sni, 0, 1);
        int mio = 0; while (mio < 31 && h1_de[mio]) mio++;
        h1_vivas++; h1_de[mio] = cual ? cual : 1; int r = http_exchange1(ip, port, req, reqlen, body, blen, out, max_total, timeout_ms, hdr_len_out, cancel, tls_sni, C, con_h2); h1_vivas--; h1_de[mio] = 0;
        if (r != -101 && r != -102) { if (con_h2) { int i = h2_sabe(tls_sni); if (i >= 0 && s_h2_sabe[i].si != 1) s_h2_sabe[i].conectando = 0; } return r; }
        if (r == -102) con_h2 = 0;
        v++;
    }
    return -5;
#else
    return http_exchange1(ip, port, req, reqlen, body, blen, out, max_total, timeout_ms, hdr_len_out, cancel, tls_sni, C, 0);
#endif
}
/* SOMA_1104_CIFRADO_RAPIDO: la conexion con el servidor de url abierta antes de que haga falta (<link rel=preconnect>, y los servidores de las imagenes que se ven venir en
 * el HTML): cuando se pide algo, ya estan hechos el DNS, el TCP y el saludo cifrado. solo_dns: nada mas que el nombre. Desde una corrutina de web_dl */
void wn_preconecta(const char *url, int solo_dns)
{
#if KA_ON
    struct wn_url u; uint8_t ip[4]; if (wn_url_parse(url, &u) || !u.has_host || !wu_streq(u.scheme, "https") || !https_direct() || web_host_privado(u.host) || wu_strlen(u.host) >= 96) return;
    if (!resolve_host(u.host, ip) || solo_dns || web_ip_privada(ip)) return;
    int i = h2_sabe(u.host); if (h2_busca(ip, (uint16_t)u.port, u.host) || (i >= 0 && s_h2_sabe[i].conectando && web_now_ms() - s_h2_sabe[i].conectando < 9000)) return;
    for (int k = 0; k < KA_N; k++) if (ka_same(&ka[k], ip, (uint16_t)u.port, u.host)) return;
    int n = 0; for (int k = 0; k < H2_CON; k++) n += s_h2[k].uso; for (int k = 0; k < KA_N; k++) n += ka[k].used; if (n > 18) return;      /* que no le quiten el sitio a lo que hace falta ya */
#if !defined(WEB_HOST_TEST)
    tls_trust_setup();
#endif
    struct wb o = {0}; int hl = -1; struct wn_curso C; memset(&C, 0, sizeof C);
    h2_apunta(u.host, 0, 1); (void)http_exchange1(ip, (uint16_t)u.port, "", 0, 0, 0, &o, 0, 8000, &hl, 0, u.host, &C, 1);
    i = h2_sabe(u.host); if (i >= 0) s_h2_sabe[i].conectando = 0;
    wb_free(&o);
#else
    (void)url; (void)solo_dns;
#endif
}
static int hexv(int c) { return wu_ishex(c) ? wu_hexval(c) : -1; }
static int dechunk(const char *p, uint32_t n, struct wb *out)
{
    uint32_t i = 0;
    for (;;) {
        int64_t sz = 0; int any = 0;
        while (i < n && hexv(p[i]) >= 0) { sz = sz * 16 + hexv(p[i]); i++; any = 1; if (sz > 0x7fffffff) return -1; }
        if (!any) return out->len ? 0 : -1;
        while (i < n && p[i] != '\n') i++;
        if (i >= n) return out->len ? 0 : -1;         /* SOMA_201: la linea del tamano no termina (respuesta cortada u hostil). Antes i pasaba de n
                                                        * y n - i daba la vuelta: se copiaban 4 GiB desde el final del bufer (escritura fuera del heap del nucleo) */
        i++;
        if (sz == 0) return 0;
        if ((uint64_t)i + (uint64_t)sz > n) { wb_addn(out, p + i, n - i); return 0; }
        wb_addn(out, p + i, (uint32_t)sz); i += (uint32_t)sz;
        if (i < n && p[i] == '\r') i++;
        if (i < n && p[i] == '\n') i++;
    }
}

void wn_free(struct wn_resp *rs) { if (rs && rs->cab) { kfree(rs->cab); rs->cab = 0; rs->cab_n = 0; } if (rs && rs->body) { kfree(rs->body); rs->body = 0; rs->len = 0; } }

static void append_hdr(struct wb *r, const char *k, const char *v) { wb_add(r, k); wb_add(r, ": "); wb_add(r, v); wb_add(r, "\r\n"); }

/* un salto de peticion: devuelve 0 con status/cuerpo/cabeceras de interes */
/* SOMA_390_NAVEGADOR_ORIGEN: origenes de la red local que se han abierto como pagina (un nombre como nas.lan solo se sabe que es local
 * al resolverlo). Sus subrecursos de la red local se permiten. */
#define WN_LOCALES 16
static char wn_locales[WN_LOCALES][128]; static uint32_t wn_locales_rr;
static void wn_local_marca(const char *url)
{
    char o[160]; wn_url_origin(url, o, sizeof o);
    if (!o[0] || wu_strlen(o) >= sizeof wn_locales[0]) return;
    soma151_http_lock();
    int ya = 0; for (int i = 0; i < WN_LOCALES; i++) if (web_mismo_origen(wn_locales[i], o)) ya = 1;
    if (!ya) { wu_copy(wn_locales[wn_locales_rr % WN_LOCALES], o, sizeof wn_locales[0]); wn_locales_rr++; }
    soma151_http_unlock();
}
/* 1 si `ref` es una pagina de Internet (http o https, ni de la red local por su nombre ni abierta antes desde la red local) */
static int wn_ref_publica(const char *ref)
{
    char h[130], o[160];
    if (!ref || !(wu_startsi(ref, "http://") || wu_startsi(ref, "https://"))) return 0;
    if (!web_url_host(ref, h, sizeof h)) return 0;
    if (web_host_privado(h)) return 0;
    wn_url_origin(ref, o, sizeof o);
    soma151_http_lock();
    int local = 0; for (int i = 0; i < WN_LOCALES; i++) if (web_mismo_origen(wn_locales[i], o)) local = 1;
    soma151_http_unlock();
    return !local;
}
/* SOMA_587_HORA_RED: la cabecera Date ("Sun, 06 Nov 1994 08:49:37 GMT", RFC 9110) -> segundos desde 1970 (UTC); 0 si no se entiende */
int64_t wn_http_fecha(const char *v, uint32_t n)
{
    static const char M[] = "janfebmaraprmayjunjulaugsepoctnovdec";
    uint32_t i = 0;
    while (i < n && v[i] != ',') i++;
    if (i >= n) return 0;
    i++; while (i < n && v[i] == ' ') i++;
    int d = 0, y = 0, hh = 0, mm = 0, ss = 0, mo = -1, k;
    for (k = 0; k < 2 && i < n && v[i] >= '0' && v[i] <= '9'; k++) d = d * 10 + (v[i++] - '0');
    if (!k || i >= n || v[i] != ' ') return 0;
    i++;
    if (i + 3 > n) return 0;
    for (int m = 0; m < 12; m++) { int ok = 1; for (int j = 0; j < 3; j++) { char c = v[i + j]; if (c >= 'A' && c <= 'Z') c = (char)(c + 32); if (c != M[m * 3 + j]) ok = 0; } if (ok) mo = m; }
    if (mo < 0) return 0;
    i += 3; if (i >= n || v[i] != ' ') return 0; i++;
    for (k = 0; k < 4 && i < n && v[i] >= '0' && v[i] <= '9'; k++) y = y * 10 + (v[i++] - '0');
    if (k != 4 || i >= n || v[i] != ' ') return 0;
    i++;
    if (i + 8 > n || v[i + 2] != ':' || v[i + 5] != ':') return 0;
    for (int j = 0; j < 8; j++) if (j != 2 && j != 5 && (v[i + j] < '0' || v[i + j] > '9')) return 0;
    hh = (v[i] - '0') * 10 + (v[i + 1] - '0'); mm = (v[i + 3] - '0') * 10 + (v[i + 4] - '0'); ss = (v[i + 6] - '0') * 10 + (v[i + 7] - '0');
    if (y < 1970 || y > 9999 || d < 1 || d > 31 || hh > 23 || mm > 59 || ss > 60) return 0;
    int64_t yy = y, mo1 = mo + 1;                                /* dias desde 1970 (algoritmo de Howard Hinnant) */
    yy -= mo1 <= 2; int64_t era = (yy >= 0 ? yy : yy - 399) / 400; int64_t yoe = yy - era * 400;
    int64_t doy = (153 * (mo1 + (mo1 > 2 ? -3 : 9)) + 2) / 5 + d - 1, doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    int64_t dias = era * 146097 + doe - 719468;
    return dias * 86400 + hh * 3600 + mm * 60 + ss;
}
struct hop { int entregado; char *cab; uint32_t cab_n; int corte; int status; char location[WN_URL_MAX]; struct wb body; char ctype[96]; int32_t cache_s; char acao[200]; int acac, ip_private; int64_t fecha; uint64_t t_cab; int h2; int adjunto; char adj_nom[160]; };   /* SOMA_587: fecha (Date) */   /* SOMA_353: cache_s; SOMA_390: CORS y red local */
/* SOMA_1105_CACHE: cuanto vale una respuesta y como preguntar por ella despues (RFC 9111), como los demas navegadores: Cache-Control y, si no dice nada, Expires o una decima
 * parte de su edad (Last-Modified). Lo caducado o con no-cache que trae ETag o Last-Modified se guarda para preguntar si ha cambiado. Que ponga una galleta no impide
 * guardarla: la galleta ya se ha apuntado. Vary solo cuenta para las cabeceras que SOMA no manda siempre igual (varia: hay que mirar tambien quien la pidio) */
static int cab_token(const char **q, const char *e, const char **w)      /* el siguiente trozo entre comas, sin espacios: su longitud (0 = no hay mas) */
{
    while (*q < e && (**q == ' ' || **q == ',' || **q == '\t')) (*q)++;
    *w = *q; int com = 0; while (*q < e && (com || **q != ',')) { if (**q == '"') com = !com; (*q)++; }
    const char *z = *q; while (z > *w && (z[-1] == ' ' || z[-1] == '\t')) z--;
    return (int)(z - *w);
}
static int32_t cab_num(const char *s, const char *e) { int64_t v = 0; if (s < e && *s == '"') s++; for (; s < e && *s >= '0' && *s <= '9'; s++) v = v > 2000000000 ? v : v * 10 + (*s - '0'); return v > 2000000000 ? 2000000000 : (int32_t)v; }
void wn_cache_lee(const char *hdrs, uint32_t len, int status, struct wn_fresca *f)
{
    memset(f, 0, sizeof *f); f->visto = 1;
    int32_t max_age = -1, age = 0; int no_store = 0, no_cache = 0, hay_cc = 0, hay_exp = 0; int64_t fecha = 0, expira = 0, modif = 0;
    const char *he = hdrs + len;
    for (const char *l = hdrs; l < he; ) {
        const char *e = l; while (e < he && *e != '\r' && *e != '\n') e++;
        uint32_t ll = (uint32_t)(e - l); const char *q, *w; int n;
        if (ll >= 14 && wu_strnieq(l, "cache-control:", 14)) {
            for (q = l + 14; (n = cab_token(&q, e, &w)) > 0; ) {
                hay_cc = 1;
                if (n == 8 && wu_strnieq(w, "no-store", 8)) no_store = 1;
                else if (n >= 8 && wu_strnieq(w, "no-cache", 8)) no_cache = 1;
                else if (n > 8 && wu_strnieq(w, "max-age=", 8)) max_age = cab_num(w + 8, w + n);
                else if (n > 23 && wu_strnieq(w, "stale-while-revalidate=", 23)) f->mientras = cab_num(w + 23, w + n);
            }
        }
        else if (ll >= 7 && wu_strnieq(l, "pragma:", 7)) { for (q = l + 7; (n = cab_token(&q, e, &w)) > 0; ) if (n == 8 && wu_strnieq(w, "no-cache", 8)) no_cache |= 2; }
        else if (ll >= 4 && wu_strnieq(l, "age:", 4)) { q = l + 4; while (q < e && *q == ' ') q++; age = cab_num(q, e); }
        else if (ll >= 8 && wu_strnieq(l, "expires:", 8)) { hay_exp = 1; expira = wn_http_fecha(l + 8, ll - 8); }
        else if (ll >= 5 && wu_strnieq(l, "date:", 5)) fecha = wn_http_fecha(l + 5, ll - 5);
        else if (ll >= 14 && wu_strnieq(l, "last-modified:", 14)) { q = l + 14; if ((n = (int)(e - q)) > 0) { while (n && *q == ' ') { q++; n--; } modif = wn_http_fecha(q, (uint32_t)n); if (modif && n < (int)sizeof f->modif) { memcpy(f->modif, q, (uint32_t)n); f->modif[n] = 0; } } }
        else if (ll >= 5 && wu_strnieq(l, "etag:", 5)) { q = l + 5; n = (int)(e - q); while (n && *q == ' ') { q++; n--; } while (n && (q[n - 1] == ' ' || q[n - 1] == '\t')) n--; if (n > 1 && n < (int)sizeof f->etag) { memcpy(f->etag, q, (uint32_t)n); f->etag[n] = 0; } }
        else if (ll >= 5 && wu_strnieq(l, "vary:", 5)) for (q = l + 5; (n = cab_token(&q, e, &w)) > 0; ) {
#define ES(s) (n == (int)sizeof s - 1 && wu_strnieq(w, s, sizeof s - 1))
            if (ES("*") || ES("cookie") || ES("authorization") || ES("referer") || ES("range")) no_store = 1;
            else if (!ES("accept-encoding") && !ES("user-agent") && !(n > 12 && wu_strnieq(w, "x-forwarded-", 12)) && !(n > 15 && wu_strnieq(w, "access-control-", 15))) f->varia = 1;      /* SOMA_1111: todas las demas las puede poner una pagina con fetch */
#undef ES
        }
        l = e; while (l < he && (*l == '\r' || *l == '\n')) l++;
    }
    if (hay_cc) no_cache &= 1;                                           /* Pragma solo cuenta sin Cache-Control */
    if ((status != 200 && status != 304) || no_store) { memset(f, 0, sizeof *f); f->visto = 1; f->no = 1; return; }
    if (max_age >= 0) f->secs = max_age > age ? max_age - age : 0;
    else if (hay_exp) f->secs = expira && fecha && expira > fecha + age ? (int32_t)(expira - fecha - age > 2000000000 ? 2000000000 : expira - fecha - age) : 0;
    else if (modif && fecha > modif && !no_cache) { int64_t s = (fecha - modif) / 10; if (s > 7 * 86400) s = 7 * 86400; f->secs = s > age ? (int32_t)s - age : 0; }
    if (no_cache) f->secs = f->mientras = 0;
}
int32_t wn_cache_secs(const char *hdrs, uint32_t len, int status) { struct wn_fresca f; wn_cache_lee(hdrs, len, status, &f); return status == 200 ? f.secs : 0; }
/* Escapa espacios, controles y bytes no ASCII de una URL (un formulario o un enlace pueden traer "q=el pais" sin codificar) */
static void url_sanitize(const char *s, char *out, uint32_t max)
{
    static const char hx[] = "0123456789ABCDEF"; uint32_t k = 0;
    for (; *s && k + 4 < max; s++) {
        unsigned char c = (unsigned char)*s;
        if (c <= 0x20 || c >= 0x7F || c == '"' || c == '<' || c == '>' || c == '\\' || c == '^' || c == '`' || c == '{' || c == '|' || c == '}') { out[k++] = '%'; out[k++] = hx[c >> 4]; out[k++] = hx[c & 15]; }
        else out[k++] = (char)c;
    }
    out[k] = 0;
}
static int cab_tiene(const char *c, const char *n)                      /* SOMA_960: la pagina pone la cabecera n ("accept:") */
{
    uint32_t l = wu_strlen(n);
    while (c && *c) { if (wu_strnieq(c, n, l)) return 1; while (*c && *c != '\n') c++; if (*c) c++; }
    return 0;
}
/* SOMA_1012: attachment; filename="x.csv"; filename*=UTF-8''x%20y.csv (esta manda) */
static void adjunto_lee(const char *v, struct hop *H)
{
    while (wu_isspace(*v)) v++;
    if (!wu_strnieq(v, "attachment", 10)) return;
    H->adjunto = 1; const char *q = wu_findi(v, "filename*="); uint32_t k = 0;
    if (q) { const char *c = wu_strchr(q, '\''); c = c ? wu_strchr(c + 1, '\'') : 0; if (c) { for (c++; *c && *c != ';' && *c != ' ' && k + 1 < sizeof H->adj_nom; c++) { if (*c == '%' && wu_ishex(c[1]) && wu_ishex(c[2])) { H->adj_nom[k++] = (char)(wu_hexval(c[1]) * 16 + wu_hexval(c[2])); c += 2; } else H->adj_nom[k++] = *c; } } }
    if (!k && (q = wu_findi(v, "filename="))) { q += 9; char x = *q == '"' ? *q++ : 0; for (; *q && (x ? *q != x : *q != ';') && k + 1 < sizeof H->adj_nom; q++) { if (*q == '\\' && q[1]) q++; H->adj_nom[k++] = *q; } }
    H->adj_nom[k] = 0;
}
static const char *sec_sitio(const char *de, const char *a)
{
    char x[160], y[160]; wn_url_origin(de, x, sizeof x); wn_url_origin(a, y, sizeof y); if (web_mismo_origen(x, y)) return "same-origin";
    if (!web_url_host(de, x, sizeof x) || !web_url_host(a, y, sizeof y)) return "cross-site";
    return wn_mismo_sitio(x, y) ? "same-site" : "cross-site";
}
static int do_hop_ck(const struct wn_req *rq, const char *url_in, const char *method, int use_body, struct hop *H, int *via_gw, char *cookie)
{
    if (soma151_is_cancelled(rq->cancel)) return -13;
    char url[WN_URL_MAX * 3]; url_sanitize(url_in, url, sizeof url);
    int gwcmd = wu_starts(url_in, "soma-gw:/");              /* SOMA_PARCHE_028_UI: orden directa a la pasarela */
    struct wn_url u; if (gwcmd) memset(&u, 0, sizeof u); else if (wn_url_parse(url, &u) || !u.has_host) return -10;
    if (raw_gw_state == 0 && web_now_ms() - raw_gw_t > 20000) raw_gw_state = -1;   /* la pasarela pudo arrancar despues */
    /* SOMA_961_GALLETAS: antes cabian 900 bytes. Lo que sale de una pagina de otro sitio solo lleva las que lo permiten (SameSite) */
    { char hr[130]; const char *de = rq->origen_doc && *rq->origen_doc ? rq->origen_doc : rq->referer; int ctx = WN_GAL_PROPIA;
      if (de && web_url_host(de, hr, sizeof hr) && !wn_mismo_sitio(hr, u.host)) ctx = !rq->top_level ? WN_GAL_AJENA : wu_streq(method, "GET") ? WN_GAL_LLEGA : WN_GAL_LLEGA_POST;
      wn_cookie_header_ctx(url, cookie, WN_GAL_CAB, ctx); }
    if (rq->extra_headers) cookie[0] = 0;                               /* SOMA_195: las peticiones del LLM no llevan las cookies del navegador */
    int sin_ck = rq->no_cookies;
    if (rq->galletas_propias && rq->origen_doc) { char oh[160]; wn_url_origin(url, oh, sizeof oh); if (!web_mismo_origen(rq->origen_doc, oh)) sin_ck = 1; }   /* SOMA_960: tambien tras redirigir */
    if (sin_ck) cookie[0] = 0;                                  /* SOMA_390: fetch/XHR a otro origen sin credenciales */
    int priv = !gwcmd && web_host_privado(u.host);                      /* SOMA_390: localhost, 192.168.x.x escritos tal cual... */
    int ref_pub = !rq->top_level && wn_ref_publica(rq->referer);        /* ...pedido por una pagina de Internet (no es navegacion) */
    if (priv && ref_pub) return -15;
    uint8_t ip[4]; const char *connect_host = u.host; uint16_t port = (uint16_t)u.port; char path[WN_URL_MAX * 3 + 64];
    int gateway = 0; int legacy = 0; int direct_tls = 0;
    if (gwcmd || wu_streq(u.scheme, "https")) {
        if (!gwcmd && !rq->via_gateway && (https_direct() || rq->direct)) direct_tls = 1;   /* SOMA_176A: red real: TLS 1.3 propio, sin pasarela. SOMA_195: o si se pide */
        else gateway = 1;
    } else if (!wu_streq(u.scheme, "http")) return -11;
    else if (rq->via_gateway) gateway = 1;
    if ((gwcmd || rq->via_gateway) && (raw_gw_state == 0 || https_direct())) return -1;
    if (gateway && rq->extra_headers && rq->extra_headers[0]) return -1;   /* SOMA_195: una clave de API no pasa por la pasarela (va en claro hasta el anfitrion) */
    struct wb req = {0};
    char enc[WN_URL_MAX * 3 + 8];
    if (gateway) {
        memcpy(ip, gw_ip, 4); connect_host = "10.0.2.2"; port = 8096;
        wn_url_encode(url, enc, sizeof enc);
        wu_copy(path, "/raw?url=", sizeof path); uint32_t n = wu_strlen(path); wu_copy(path + n, enc, sizeof path - n);
        if (gwcmd) wu_copy(path, url_in + 8, sizeof path);
        if (raw_gw_state == 0) { legacy = 1; port = 8095; if (rq->want_binary) { wu_copy(path, "/fetch?url=", sizeof path); n = wu_strlen(path); wu_copy(path + n, enc, sizeof path - n); } else { wu_copy(path, "/web?q=", sizeof path); n = wu_strlen(path); wu_copy(path + n, url, sizeof path - n); } }
    } else {
        if (!resolve_host(u.host, ip)) { wb_free(&req); return -12; }
        if (web_ip_privada(ip)) priv = 1;                               /* SOMA_390: ... o un nombre que resuelve a la red local */
        if (priv && ref_pub) { wb_free(&req); return -15; }
        if (soma151_is_cancelled(rq->cancel)) { wb_free(&req); return -13; }
        wu_copy(path, u.path, sizeof path);
    }
    wb_add(&req, method); wb_add(&req, " "); wb_add(&req, path); wb_add(&req, " HTTP/1.1\r\n");
    char hostv[160]; if (gateway) wu_copy(hostv, "10.0.2.2", sizeof hostv); else { wu_copy(hostv, u.host, sizeof hostv); if (u.port != (direct_tls ? 443 : 80)) { uint32_t n = wu_strlen(hostv); hostv[n++] = ':'; wu_itoa(u.port, hostv + n); } }
    append_hdr(&req, "Host", hostv);
    append_hdr(&req, "User-Agent", web_nombre(u.host));      /* SOMA_1324. SOMA_1119: Google Fonts elige el formato por este nombre: a un parecido a Chrome le da el WOFF2 por trozos */
    if (!cab_tiene(rq->cab_pagina, "accept:")) append_hdr(&req, "Accept", rq->accept ? rq->accept : "text/html,application/xhtml+xml,application/xml;q=0.9,image/*;q=0.8,*/*;q=0.5");
    if (!cab_tiene(rq->cab_pagina, "accept-language:")) append_hdr(&req, "Accept-Language", "es-ES,es;q=0.9,en;q=0.8");
#ifdef WN_BROTLI
    append_hdr(&req, "Accept-Encoding", legacy || rq->stream ? "identity" : (gateway ? "gzip, deflate" : "gzip, deflate, br"));   /* SOMA_348: Brotli sin pasarela */
#else
    append_hdr(&req, "Accept-Encoding", legacy || rq->stream ? "identity" : "gzip, deflate");
#endif
    if (rq->referer && *rq->referer) append_hdr(&req, "Referer", rq->referer);
    if (rq->origin && *rq->origin) append_hdr(&req, gateway && !legacy ? "X-Soma-Origin" : "Origin", rq->origin);   /* SOMA_390 */
    if (rq->extra_headers && !gateway) wb_add(&req, rq->extra_headers);   /* SOMA_195 */
    if (rq->origen_doc && *rq->origen_doc) {                              /* SOMA_960_FETCH: Origin en lo que no es GET o va a otro origen */
        char oh[160]; wn_url_origin(url, oh, sizeof oh); int otro = !web_mismo_origen(rq->origen_doc, oh);
        if (otro || !(wu_streq(method, "GET") || wu_streq(method, "HEAD"))) append_hdr(&req, gateway && !legacy ? "X-Soma-Origin" : "Origin", rq->origen_doc);
        if (rq->sec_modo && !gateway) { append_hdr(&req, "Sec-Fetch-Site", sec_sitio(rq->origen_doc, url)); append_hdr(&req, "Sec-Fetch-Mode", rq->sec_modo); append_hdr(&req, "Sec-Fetch-Dest", rq->sec_dest ? rq->sec_dest : "empty"); }
    }
    if (!rq->sec_modo && !gateway && direct_tls && (rq->top_level || rq->sec_dest)) {      /* SOMA_1009: como todos los navegadores: para que es lo que se pide. Hay webs que sin ello contestan con un error */
        int nav = rq->top_level || wu_streq(rq->sec_dest, "iframe");
        append_hdr(&req, "Sec-Fetch-Site", rq->referer && *rq->referer ? sec_sitio(rq->referer, url) : "none");
        append_hdr(&req, "Sec-Fetch-Mode", nav ? "navigate" : wu_streq(rq->sec_dest, "font") ? "cors" : "no-cors"); append_hdr(&req, "Sec-Fetch-Dest", rq->sec_dest ? rq->sec_dest : "document");
        if (nav) append_hdr(&req, "Upgrade-Insecure-Requests", "1");
    }
    if (rq->cab_pagina && !gateway) wb_add(&req, rq->cab_pagina);
    if (rq->si_etag && *rq->si_etag && !gateway) append_hdr(&req, "If-None-Match", rq->si_etag);           /* SOMA_1105: ha cambiado? */
    if (rq->si_modif && *rq->si_modif && !gateway) append_hdr(&req, "If-Modified-Since", rq->si_modif);
    if (gateway && !legacy) {
        append_hdr(&req, "X-Soma-Method", method);
        if (cookie[0]) append_hdr(&req, "X-Soma-Cookie", cookie);
        if (rq->referer && *rq->referer) append_hdr(&req, "X-Soma-Referer", rq->referer);
        append_hdr(&req, "X-Soma-Accept", rq->accept ? rq->accept : "*/*");
    } else if (cookie[0] && !legacy) append_hdr(&req, "Cookie", cookie);
    if (use_body && rq->body_len) {
        char t[16]; wu_itoa(rq->body_len, t); append_hdr(&req, "Content-Length", t);
        append_hdr(&req, "Content-Type", rq->ctype ? rq->ctype : "application/x-www-form-urlencoded");
    } else if (wu_streq(method, "POST") || wu_streq(method, "PUT") || wu_streq(method, "PATCH")) append_hdr(&req, "Content-Length", "0");
    append_hdr(&req, "Connection", (!KA_ON || use_body || legacy || !(wu_streq(method, "GET") || wu_streq(method, "HEAD"))) ? "close" : "keep-alive"); wb_add(&req, "\r\n");   /* SOMA_343 */
    if (req.err) { wb_free(&req); return -3; }
    struct wb raw = {0}; int hl = -1;
    uint32_t tmo = rq->timeout_ms ? rq->timeout_ms : 15000, maxb = rq->max_body ? rq->max_body : (8u << 20);
    struct wn_curso C; memset(&C, 0, sizeof C); C.inactividad = rq->stream || rq->vivo || rq->sigue; if (rq->sigue) C.tope = web_now_ms() + WN_SIGUE_MAX; C.vivo = rq->vivo; C.aborta = rq->aborta; C.url = url; C.no_redir = rq->no_redirect; C.ojea = rq->ojea; C.ojea_ud = rq->ojea_ud;   /* SOMA_598, SOMA_960, SOMA_1030 */
    int rc = http_exchange(ip, port, req.p, req.len, use_body ? rq->body : 0, use_body ? rq->body_len : 0, &raw, maxb + 65536, tmo, &hl, rq->cancel, direct_tls ? u.host : 0, &C);
    H->corte = C.corte; H->entregado = C.entregado; H->t_cab = C.t_cab; H->h2 = C.h2;
    wb_free(&req);
    if (gateway && rc == -1 && raw_gw_state == -1 && !legacy) {
        /* no hay pasarela binaria: se prueba el proxy antiguo. SOMA_345_NAVEGADOR_REAL: solo si nunca ha respondido; antes, un fallo
         * suelto con la pasarela ya en marcha (p. ej. sin hueco para otra conexion) la daba por caida 20 s y todo iba al proxy antiguo,
         * que casi nunca esta: fallaban todas las imagenes seguidas */
        raw_gw_state = 0; raw_gw_t = web_now_ms(); wb_free(&raw);
        if (gwcmd || rq->via_gateway) return -1;
        return do_hop_ck(rq, url, method, use_body, H, via_gw, cookie);
    }
    if (gateway && rc == 0 && !legacy) raw_gw_state = 1;
    if (rc < 0) { wb_free(&raw); return rc; }
    /* analisis de cabeceras */
    H->status = 0; H->location[0] = 0; H->ctype[0] = 0; H->acao[0] = 0; H->acac = 0; H->ip_private = priv; H->fecha = 0; H->adjunto = 0; H->adj_nom[0] = 0; int chunked = 0, enc_gz = 0, enc_df = 0, enc_br = 0;
    const char *p = raw.p; if (raw.len < 12 || !wu_starts(p, "HTTP/1.")) { wb_free(&raw); return -7; }
    const char *sp = p; while (*sp && *sp != ' ') sp++; H->status = wu_atoi(sp);
    const char *he = p + hl;
    for (const char *l = p; l < he; ) {
        const char *e = l; while (e < he && *e != '\r') e++;
        if (wu_startsi(l, "location:")) { const char *v = l + 9; while (*v == ' ') v++; wu_copyn(H->location, v, (uint32_t)(e - v), sizeof H->location); }
        else if (wu_startsi(l, "content-type:")) { const char *v = l + 13; while (*v == ' ') v++; wu_copyn(H->ctype, v, (uint32_t)(e - v), sizeof H->ctype); }
        else if (wu_startsi(l, "content-disposition:")) { char v[400]; wu_copyn(v, l + 20, (uint32_t)(e - l - 20), sizeof v); adjunto_lee(v, H); }   /* SOMA_1012 */
        else if (wu_startsi(l, "transfer-encoding:")) { if (wu_findi(l, "chunked")) chunked = 1; }
        else if (wu_startsi(l, "date:")) H->fecha = wn_http_fecha(l + 5, (uint32_t)(e - l - 5));   /* SOMA_587_HORA_RED */
        else if (wu_startsi(l, "access-control-allow-origin:")) { const char *v = l + 28; while (*v == ' ') v++; wu_copyn(H->acao, v, (uint32_t)(e - v), sizeof H->acao); }   /* SOMA_390 */
        else if (wu_startsi(l, "access-control-allow-credentials:")) { const char *v = l + 33; while (*v == ' ') v++; H->acac = (e - v) >= 4 && wu_strnieq(v, "true", 4); }
        else if (wu_startsi(l, "content-encoding:")) { char t[40]; wu_copyn(t, l + 17, (uint32_t)(e - l - 17), sizeof t); if (wu_findi(t, "gzip")) enc_gz = 1; else if (wu_findi(t, "deflate")) enc_df = 1; else if (wu_findi(t, "br")) enc_br = 1; }
        else if (!sin_ck && (wu_startsi(l, "set-cookie:") || wu_startsi(l, "x-soma-set-cookie:"))) {   /* SOMA_390: sin credenciales tampoco se guardan */ const char *v = l + (l[0] == 'x' || l[0] == 'X' ? 18 : 11); while (*v == ' ') v++; char t[512]; wu_copyn(t, v, (uint32_t)(e - v), sizeof t); wn_cookie_store(url, t); }
        else if (gateway && !legacy && wu_startsi(l, "x-soma-status:")) H->status = wu_atoi(l + 14);
        else if (gateway && !legacy && wu_startsi(l, "x-soma-gateway:")) {
            char t[96]; wu_copyn(t, l + 15, (uint32_t)(e - l - 15), sizeof t);
            gw_caps = WN_GW_PRESENT | (wu_findi(t, "webp") ? WN_GW_IMAGES : 0) | (wu_findi(t, "svg") ? WN_GW_SVG : 0);
        }
        l = e + 2;
    }
    if (rq->fres) wn_cache_lee(p, (uint32_t)hl, H->status, rq->fres);      /* SOMA_1105 */
    H->cache_s = wn_cache_secs(p, (uint32_t)hl, H->status);   /* SOMA_353_CACHE_HTTP */
    const char *bp = p + hl; uint32_t bl = raw.len - (uint32_t)hl;
    struct wb body = {0};
    if (chunked) { if (dechunk(bp, bl, &body) < 0 && !body.len) { wb_addn(&body, bp, bl); } } else wb_addn(&body, bp, bl);
    if (rq->quiere_cab || (rq->vivo && !H->entregado)) { H->cab = (char *)kmalloc((uint32_t)hl + 1); if (H->cab) { memcpy(H->cab, p, (uint32_t)hl); H->cab[hl] = 0; H->cab_n = (uint32_t)hl; } }   /* SOMA_960 */
    wb_free(&raw);
#ifdef WN_BROTLI
    if (enc_br && body.len) {                                              /* SOMA_348_FUENTES_WEB: Brotli */
        struct wb un = {0}; int br = wbr_decode((const uint8_t *)body.p, body.len, &un, maxb + 65536);
        if (br < 0 && !un.len) { wb_free(&un); wb_free(&body); return -8; }
        if (un.len > maxb) H->corte = WN_CORTE_TAMANO;                    /* SOMA_842: descomprimido llego al tope: esta cortado */
        wb_free(&body); body = un;
    }
#else
    (void)enc_br;
#endif
    if ((enc_gz || enc_df) && body.len) {
        struct wb un = {0}; int zr = wz_inflate((const uint8_t *)body.p, body.len, enc_gz ? 2 : 3, &un, maxb + 65536);
        if (zr < 0 && !un.len) { wb_free(&un); wb_free(&body); return -8; }
        if (un.len > maxb) H->corte = WN_CORTE_TAMANO;                    /* SOMA_842 */
        wb_free(&body); body = un;
    }
    H->body = body; *via_gw = gateway; (void)connect_host;
    return 0;
}

static int do_hop(const struct wn_req *rq, const char *url_in, const char *method, int use_body, struct hop *H, int *via_gw)
{
    char *ck = (char *)kmalloc(WN_GAL_CAB); if (!ck) return -3;
    int r = do_hop_ck(rq, url_in, method, use_body, H, via_gw, ck); kfree(ck); return r;
}

static int wn_fetch_impl(const struct wn_req *rq, struct wn_resp *rs)
{
    memset(rs, 0, sizeof *rs); struct wn_req sin_cab;
    char cur[WN_URL_MAX]; wu_copy(cur, rq->url, sizeof cur);
    const char *method = rq->method && *rq->method ? rq->method : "GET"; char mbuf[8]; wu_copy(mbuf, method, sizeof mbuf); method = mbuf;
    int use_body = rq->body_len > 0 && !wu_streq(method, "GET") && !wu_streq(method, "HEAD");   /* SOMA_960: antes solo POST; un PUT o un PATCH llegaban vacios */
    for (int hop = 0; hop < 10; hop++) {
        if (soma151_is_cancelled(rq->cancel)) { wu_copy(rs->err, "cancelada", sizeof rs->err); return -13; }
        struct hop H; memset(&H, 0, sizeof H); int via = 0;
        int rc = do_hop(rq, cur, method, use_body, &H, &via);
        if (rc < 0) {
            const char *m = rc == -13 ? "cancelada" : rc == -1 ? "no se pudo conectar" : rc == -12 ? "no se pudo resolver el nombre" : rc == -4 ? "tiempo agotado" : rc == -14 ? "no se pudo establecer la conexion segura (TLS)" : rc == -11 ? "protocolo no soportado" : rc == -15 ? "bloqueado: una pagina de Internet no puede pedir nada a la red local" : "error de red";   /* SOMA_390 */
            uint32_t ke = wu_copy(rs->err, rc == -14 && tls_last_err[0] ? "sin conexion segura (TLS): " : m, sizeof rs->err);
            if (rc == -14 && tls_last_err[0]) wu_copy(rs->err + ke, tls_last_err, sizeof rs->err - ke);      /* SOMA_1109: y por que */
            wu_copy(rs->final_url, cur, sizeof rs->final_url); return rc;
        }
        rs->via_gateway = via;
        if (H.status >= 300 && H.status < 400 && H.location[0] && !rq->no_redirect) {
            char nxt[WN_URL_MAX]; wn_url_resolve(cur, H.location, nxt, sizeof nxt); wb_free(&H.body); kfree(H.cab); H.cab = 0;
            if (H.status == 303 || ((H.status == 301 || H.status == 302) && wu_streq(method, "POST"))) { wu_copy(mbuf, "GET", sizeof mbuf); use_body = 0; }
            if (rq->cab_pagina) {                                        /* SOMA_960: lo que la pagina puso (claves incluidas) no sigue a otro servidor */
                char o1[160], o2[160]; wn_url_origin(cur, o1, sizeof o1); wn_url_origin(nxt, o2, sizeof o2);
                if (!web_mismo_origen(o1, o2)) { sin_cab = *rq; sin_cab.cab_pagina = 0; rq = &sin_cab; }
            }
            wu_copy(cur, nxt, sizeof cur); rs->redirects++; continue;
        }
        rs->status = H.status; rs->adjunto = H.adjunto; wu_copy(rs->adj_nom, H.adj_nom, sizeof rs->adj_nom); wu_copy(rs->final_url, cur, sizeof rs->final_url); wu_copy(rs->ctype, H.ctype, sizeof rs->ctype);
        wu_copy(rs->acao, H.acao, sizeof rs->acao); rs->acac = H.acac; rs->ip_private = H.ip_private;   /* SOMA_390 */
        rs->fecha = H.fecha;                                                                           /* SOMA_587_HORA_RED */
        rs->cab = H.cab; rs->cab_n = H.cab_n;                                                          /* SOMA_960_FETCH */
        if (rq->vivo && !H.entregado) { rq->vivo->cab(rq->vivo->ud, H.status, H.cab ? H.cab : "", H.cab_n, cur); if (H.body.len) rq->vivo->datos(rq->vivo->ud, H.body.p, H.body.len); }
        rs->t_cab = H.t_cab; rs->h2 = H.h2;
        rs->corte = H.corte;                                                                           /* SOMA_598_LLM_SIN_CORTES */
        if (rq->top_level && H.ip_private) wn_local_marca(cur);
        const char *cs = wu_findi(H.ctype, "charset="); if (cs) { cs += 8; if (*cs == '"') cs++; uint32_t k = 0; while (cs[k] && cs[k] != ';' && cs[k] != '"' && k + 1 < sizeof rs->charset) { rs->charset[k] = (char)wu_lower(cs[k]); k++; } rs->charset[k] = 0; }
        for (char *q = rs->ctype; *q; q++) if (*q == ';') { *q = 0; break; }
        for (char *q = rs->ctype; *q; q++) *q = (char)wu_lower(*q);
        rs->body = H.body.p; rs->len = H.body.len; if (!rs->body) { rs->body = (char *)kmalloc(1); if (rs->body) rs->body[0] = 0; }
        /* SOMA_353_CACHE_HTTP: solo un GET sin cuerpo, sin redirecciones y sin cabeceras propias */
        rs->cache_s = (!use_body && wu_streq(method, "GET") && !rs->redirects && !rq->extra_headers) ? H.cache_s : 0;
        return 0;
    }
    wu_copy(rs->err, "demasiadas redirecciones", sizeof rs->err); return -9;
}

/* SOMA 188B: con URL de 8192 la peticion necesita unos 150 KiB de pila (bufer de URL, ruta codificada, redirecciones) y un hilo
 * del kernel tiene 60: en el nucleo wn_fetch se ejecuta en una pila propia de 256 KiB (la consola 'tls'/'descargar' lo llama desde
 * su hilo). En las pruebas del anfitrion y en netsvc (URL de 1024) se llama directamente. */
#if (defined(__x86_64__) || defined(__aarch64__)) && !defined(WEB_HOST_TEST) && !defined(SOMA_HOST_TEST) && !defined(SOMA_NETSVC)
#define WN_FETCH_OWN_STACK 1
#include "pila_canario.h"   /* SOMA_306_PILAS */
#if defined(SOMA_WEBSVC)
#define WN_PILA_AVISO(m) ((void)0)                                /* navegador aislado (ring 3): basta con parar el proceso */
#else
#include "console.h"
#define WN_PILA_AVISO(m) kprint(m)
#endif
void web_call_on_stack(char *top, void (*fn)(void *), void *arg);
struct wn_fetch_args { const struct wn_req *rq; struct wn_resp *rs; int rc; };
static void wn_fetch_thunk(void *u) { struct wn_fetch_args *a = (struct wn_fetch_args *)u; a->rc = wn_fetch_impl(a->rq, a->rs); }
#endif
#if KA_ON
/* SOMA_1001_TIEMPOS */
#define WN_AP 1024
const void *wn_dueno; uint32_t wn_apuntes; static struct wn_apunte *s_ap;
const struct wn_apunte *wn_apunte_de(const void *dueno, uint64_t desde, uint32_t *i)
{
    if (!s_ap) return 0;
    if (wn_apuntes > WN_AP && *i < wn_apuntes - WN_AP) *i = wn_apuntes - WN_AP;
    for (; *i < wn_apuntes; (*i)++) { struct wn_apunte *a = &s_ap[*i % WN_AP]; if (a->dueno == dueno && a->t0 >= desde && a->url) return a; }
    return 0;
}
static void wn_apunta(const struct wn_req *rq, const struct wn_resp *rs, const void *dueno, uint64_t t0)
{
    if (!dueno || !rq->url || !wu_starts(rq->url, "http") || rq->top_level) return;      /* SOMA_1030: la propia pagina no es un recurso suyo; y los hay pedidos antes de que acabe de llegar */
    if (!s_ap && !(s_ap = (struct wn_apunte *)kmalloc(WN_AP * sizeof *s_ap))) return;
    if (!wn_apuntes) memset(s_ap, 0, WN_AP * sizeof *s_ap);
    struct wn_apunte *a = &s_ap[wn_apuntes % WN_AP]; uint32_t n = wu_strlen(rq->url); if (a->url) kfree(a->url);
    a->url = (char *)kmalloc(n + 1); if (a->url) memcpy(a->url, rq->url, n + 1);
    a->dueno = dueno; a->t0 = t0; a->t1 = web_now_ms(); a->tc = rs->t_cab; a->n = rs->len; a->estado = rs->status; a->h2 = (uint8_t)rs->h2; wu_copy(a->tipo, rq->sec_modo ? "fetch" : rs->ctype, sizeof a->tipo); wn_apuntes++;
}
#else
const void *wn_dueno; uint32_t wn_apuntes;
const struct wn_apunte *wn_apunte_de(const void *dueno, uint64_t desde, uint32_t *i) { (void)dueno; (void)desde; (void)i; return 0; }
#endif
int wn_fetch(const struct wn_req *rq, struct wn_resp *rs)
{
#if KA_ON
    uint64_t t_ap = web_now_ms(); const void *due = wn_dueno;
    if (rq->top_level) { memset(&wn_medida, 0, sizeof wn_medida); wn_medida.t0 = t_ap; }
    wn_medida.pet++; uint32_t con_antes = wn_medida.tcp.n;
#endif
    soma151_http_lock();
#ifdef WN_FETCH_OWN_STACK
    int rc; char *stk = (char *)kmalloc(256u * 1024u);
    if (stk) {
        struct wn_fetch_args a = { rq, rs, 0 };
        pila_canario_pon(stk);                                   /* SOMA_306_PILAS: esta pila no tiene pagina de guarda */
        web_call_on_stack((char *)(((uintptr_t)stk + 256u * 1024u) & ~(uintptr_t)15), wn_fetch_thunk, &a); rc = a.rc;
        if (!pila_canario_ok(stk)) { WN_PILA_AVISO("\n[PILA] desbordada la pila de 256 KiB de wn_fetch (el monton de debajo esta corrupto)\n"); __builtin_trap(); }
        kfree(stk);
    }
    else { memset(rs, 0, sizeof *rs); wu_copy(rs->err, "sin memoria", sizeof rs->err); rc = -3; }
#else
    int rc = wn_fetch_impl(rq, rs);
#endif
#if KA_ON
    wn_medida.octetos += rs->len; if (wn_medida.tcp.n == con_antes) wn_medida.reusadas++;
    wn_apunta(rq, rs, due, t_ap);
#endif
    soma151_http_unlock();
    if (web_diag_hook && rq->url && (rc || rs->status >= 400 || rs->corte)) {              /* SOMA_959_DIAGNOSTICO: que descarga fallo y por que */
        char m[200]; uint32_t k = 0;
        if (rc) k += wu_copy(m, rs->err[0] ? rs->err : "sin respuesta", 80); else { if (rs->corte) k += wu_copy(m, "incompleta, ", 20); k += wu_itoa((uint32_t)rs->status, m + k); }
        m[k++] = ' '; m[k] = 0; k += wu_copy(m + k, rq->url, sizeof m - k); web_diag_hook('H', m, k);
    }
    return rc;
}
#if defined(SOMA_WEBSVC)
#include "crypto.h"
#include "web_ws.inc"   /* SOMA_982_WEBSOCKET */
#else
int wn_ws_corre(struct wn_ws *w) { w->codigo = 1006; w->limpio = 0; w->razon[0] = 0; return -1; }
#endif
