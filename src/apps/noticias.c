/* SOMA_337_NOTICIAS: estado y trabajo de la aplicacion de Noticias. Ver noticias.h. */
#include <stdint.h>
#include <stddef.h>
#include "noticias.h"
#include "noticias_rss.h"
#include "mem.h"
#include "mutex.h"
#include "thread.h"
#include "idt.h"
#include "fs.h"
#include "llm.h"
#include "web_net.h"
#include "net.h"
#include "netif.h"
#include "hora.h"
#include "zona.h"
#include "inv_tema.h"
#include "memoria.h"
#include "web_aislado.h"                               /* SOMA_493_NOTICIAS_DDG: bw_ddg_aislado (DuckDuckGo, leido en leesvc) */

#define NT_MAX   40                              /* titulares que se guardan por categoria */
#define NT_TMP   120                             /* los que se leen de todos los canales antes de quitar repetidos */
#define NT_RES   24000                           /* resumen */
#define NT_FRESCO_MS (10u * 60u * 1000u)         /* sin "forzar", no se vuelve a descargar antes de 10 min */

struct cat_est {
    struct nt_item *it; int n;
    volatile int estado; char err[120]; uint64_t cargada;
    volatile int pide_carga, pide_res, forzar;
    char *res; volatile int res_estado; uint32_t res_ver; char res_err[120]; uint64_t res_t;   /* SOMA_367: res_t = cuando se hizo */
    volatile int pide_guarda, guarda_estado; char guarda_msg[200];
    char fase[160];                                              /* SOMA_433_NOTICIAS_IA: lo que se esta haciendo (Buscar con IA) */
};
static struct cat_est g_cat[NTC_N + 1];                          /* SOMA_433_NOTICIAS_IA: + NTC_BUSCA (Buscar con IA) */
static struct nt_conf g_c; static int g_conf_ok;
static struct kmutex g_lk; static int g_lk_ok;
static volatile uint32_t g_ver;
static volatile int g_hilo;

static void lk(void) { if (!g_lk_ok) { kmutex_init(&g_lk, "noticias"); g_lk_ok = 1; } kmutex_lock(&g_lk); }
static void ulk(void) { kmutex_unlock(&g_lk); }
static void scpy(char *d, const char *s, uint32_t cap) { uint32_t i = 0; while (s && s[i] && i + 1 < cap) { d[i] = s[i]; i++; } if (cap) d[i] = 0; }
static void put(char *o, uint32_t cap, uint32_t *p, const char *s) { if (!cap) return; uint32_t q = *p; if (q >= cap) { o[cap - 1] = 0; return; } while (s && *s && q + 1 < cap) o[q++] = *s++; o[q] = 0; *p = q; }   /* SOMA_642_GCC15 */
static void putd(char *o, uint32_t cap, uint32_t *p, int64_t v) { char b[24]; int k = 0; if (v < 0) { put(o, cap, p, "-"); v = -v; } do { b[k++] = (char)('0' + v % 10); v /= 10; } while (v && k < 23); while (k) { char c[2] = { b[--k], 0 }; put(o, cap, p, c); } }
static int cat_ok(int c) { return c >= 0 && c <= NTC_BUSCA; }
/* SOMA_433_NOTICIAS_IA: lo que pide la busqueda con IA y su plan (tema, dias y busquedas) */
static char g_bus_pide[400]; static struct nt_plan g_bus_plan;
static volatile uint32_t g_bus_seq, g_bus_hecho, g_bus_fin; static volatile int g_bus_hilo;
const char *noticias_cat_nombre(int c) { return c == NTC_BUSCA ? "Buscar con IA" : nt_cat_nombre(c); }

static void conf_carga(void)
{
    if (g_conf_ok) return;
    char b[3200]; int n = vfs_read("/etc/noticias.conf", b, sizeof b - 1);
    if (n > 0) { b[n] = 0; nt_conf_lee(&g_c, b); } else nt_conf_defecto(&g_c);
    g_conf_ok = 1;
}
void noticias_conf(struct nt_conf *c) { lk(); conf_carga(); *c = g_c; ulk(); }
void noticias_pon_conf(const struct nt_conf *c)
{
    static char b[3200];
    lk();
    int lugar_cambia = 0; { const char *a = g_c.lugar, *x = c->lugar; while (*a && *a == *x) { a++; x++; } lugar_cambia = *a != *x; }
    g_c = *c; g_conf_ok = 1;
    if (lugar_cambia) { g_cat[NTC_LOCAL].n = 0; g_cat[NTC_LOCAL].estado = NTE_NADA; g_cat[NTC_LOCAL].cargada = 0; }
    g_cat[NTC_PORTADA].cargada = 0;                               /* los canales propios salen en Portada */
    uint32_t n = nt_conf_escribe(&g_c, b, sizeof b);
    ulk();
    (void)vfs_write("/etc/noticias.conf", b, n);
    g_ver++;
}
int64_t noticias_ahora(void) { return hora_utc_min(); }

/* ---------------------------------------------------------------- leer un canal (el XML, en leesvc: ring 3) */
#if defined(__x86_64__)
#include "sandbox.h"
static int rss_aislado(const char *xml, uint32_t len, struct nt_item *it, int max, const char *fdef)
{
    if (max <= 0 || len + 64u > SBX_IN_MAX) return -1;
    char *in = (char *)kmalloc(len + 64u);
    if (!in) return -1;
    memset(in, 0, 64); scpy(in, fdef ? fdef : "", 64); memcpy(in + 64, xml, len);
    struct sbx_call *c = (struct sbx_call *)kmalloc(sizeof *c);
    if (!c) { kfree(in); return -1; }
    uint32_t cap = (uint32_t)max * (uint32_t)sizeof *it;
    sbx_prepare(c, SBX_LEE_RSS, in, len + 64u, 0);
    c->in.arg[0] = (int32_t)cap; c->in.arg[1] = max;
    int n = -1;
    if (sbx_svc_call(SBX_SVC_LEE, c, 10000u) == 0 && c->out.status == 0) {
        int32_t k = c->out.val[0];
        if (k == 0) n = 0;
        else if (k > 0 && k <= max && c->out.data_len == (uint32_t)k * (uint32_t)sizeof *it && sbx_copy_data(c, it, c->out.data_len) == 0) n = k;   /* tiene que cuadrar exacto */
    }
    sbx_release(c); kfree(c); kfree(in);
    if (n > 0) nt_sanea(it, n);
    return n;
}
#else
static int rss_aislado(const char *xml, uint32_t len, struct nt_item *it, int max, const char *fdef) { int n = nt_rss(xml, len, it, max, fdef); nt_sanea(it, n); return n; }
#endif

static int hay_red(void) { return netif_active() && (net_ip[0] || net_ip[1] || net_ip[2] || net_ip[3]); }

/* SOMA_493_NOTICIAS_DDG: solo para las pruebas en QEMU (no hay Internet de verdad): con /etc/noticias_pruebas.conf
 * ("base=http://10.0.2.2:8000") cada descarga va a <base>/proxy?u=<direccion> (un servidor de pruebas con respuestas fijas). */
static char g_pr_base[96]; static int g_pr_leido;
static const char *url_real(const char *u, char *o, uint32_t cap)
{
    if (!g_pr_leido) {
        char b[160]; int n = vfs_read("/etc/noticias_pruebas.conf", b, sizeof b - 1); g_pr_leido = 1; g_pr_base[0] = 0;
        if (n > 5) { b[n] = 0; if (b[0] == 'b' && b[1] == 'a' && b[2] == 's' && b[3] == 'e' && b[4] == '=') { uint32_t k = 0; for (const char *c = b + 5; *c && *c != '\n' && *c != '\r' && *c != ' ' && k + 1 < sizeof g_pr_base; c++) g_pr_base[k++] = *c; g_pr_base[k] = 0; } }
    }
    if (!g_pr_base[0]) return u;
    static const char HX[] = "0123456789ABCDEF";
    uint32_t p = 0; put(o, cap, &p, g_pr_base); put(o, cap, &p, "/proxy?u=");
    for (const unsigned char *c = (const unsigned char *)u; *c && p + 4 < cap; c++) {
        if ((*c >= 'a' && *c <= 'z') || (*c >= 'A' && *c <= 'Z') || (*c >= '0' && *c <= '9') || *c == '-' || *c == '.' || *c == '_') o[p++] = (char)*c;
        else { o[p++] = '%'; o[p++] = HX[*c >> 4]; o[p++] = HX[*c & 15]; }
    }
    o[p] = 0;
    return o;
}
/* DuckDuckGo (version ligera): titulares sin fecha. >0 cuantos; 0 ninguno; <0 no se pudo descargar */
static int busca_ddg(const char *q, int en, int dias, struct nt_item *dst, int max)
{
    static char url[NT_URL], ur[NT_URL * 2], d[8192];
    if (max <= 0 || !nt_ddg_url(q, en, dias, url, sizeof url)) return -1;
    static struct wn_resp rs; struct wn_req rq;
    memset(&rq, 0, sizeof rq); memset(&rs, 0, sizeof rs);
    rq.url = url_real(url, ur, sizeof ur); rq.accept = "text/html"; rq.timeout_ms = 12000; rq.max_body = 393216; rq.direct = 1;
    int k = -1;
    if (wn_fetch_isolated(&rq, &rs) == 0 && rs.status == 200 && rs.body && rs.len) {
        d[0] = 0;
        int r = bw_ddg_aislado(rs.body, d, sizeof d, max < 15 ? max : 15);
        k = r > 0 ? nt_ddg_items(d, dst, max) : 0;
    }
    wn_free_isolated(&rs);
    return k;
}

/* un canal: titulares en dst (hasta max). >0 cuantos; 0 ninguno; <0 fallo (motivo en err) */
static int baja_canal(const char *url, struct nt_item *dst, int max, char *err, uint32_t ecap)
{
    static struct wn_resp rs; struct wn_req rq; static char ur[NT_FURL * 3];
    memset(&rq, 0, sizeof rq); memset(&rs, 0, sizeof rs);
    rq.url = url_real(url, ur, sizeof ur); rq.accept = "application/rss+xml, application/atom+xml, application/xml, text/xml;q=0.9, */*;q=0.5";
    rq.timeout_ms = 12000; rq.max_body = 3u << 20; rq.direct = 1;
    int k = -1;
    if (wn_fetch_isolated(&rq, &rs) == 0 && rs.status == 200 && rs.body && rs.len) {
        k = rss_aislado(rs.body, rs.len, dst, max, "");
        if (k <= 0) { scpy(err, k == 0 ? "El canal no trae noticias (o no es RSS)." : "No se pudo leer el canal.", ecap); k = k == 0 ? 0 : -1; }
    } else {
        uint32_t p = 0; err[0] = 0;
        if (rs.status > 0) { put(err, ecap, &p, "El servidor de noticias respondio "); putd(err, ecap, &p, rs.status); put(err, ecap, &p, "."); }
        else put(err, ecap, &p, "No se pudo descargar (sin red, DNS o tiempo agotado).");
    }
    wn_free_isolated(&rs);
    return k;
}
static void carga(int cat)
{
    struct cat_est *e = &g_cat[cat];
    char urls[1 + NT_EXTRA][NT_FURL]; int nu = 0;                  /* SOMA_432: NT_FURL (NT_URL es ahora el de los titulares) */
    lk(); conf_carga();
    if (nt_cat_url(cat, g_c.lugar, urls[0], NT_FURL)) nu = 1;
    if (cat == NTC_PORTADA) for (int i = 0; i < g_c.nextra && nu < 1 + NT_EXTRA; i++) scpy(urls[nu++], g_c.extra[i], NT_FURL);
    e->estado = NTE_CARGANDO; ulk(); g_ver++;
    if (!nu) { lk(); e->estado = NTE_ERROR; scpy(e->err, "Para las noticias locales, escribe arriba tu ciudad, provincia o regi\303\263n.", sizeof e->err); ulk(); g_ver++; return; }
    if (!hay_red()) { lk(); e->estado = NTE_ERROR; scpy(e->err, "Sin conexi\303\263n a Internet.", sizeof e->err); ulk(); g_ver++; return; }
    struct nt_item *tmp = (struct nt_item *)kmalloc(NT_TMP * sizeof *tmp);
    if (!tmp) { lk(); e->estado = NTE_ERROR; scpy(e->err, "Sin memoria.", sizeof e->err); ulk(); g_ver++; return; }
    int n = 0, fallos = 0, intentos = 0; char err[120]; err[0] = 0;
    /* SOMA_493_NOTICIAS_DDG: primero los canales de medios de la categoria; Google Noticias (urls[0]) solo completa si hay pocos.
     * Los canales propios de la persona (urls[1..]) se leen siempre. */
    for (int a = 0; nt_cat_alt(cat, a) && n < NT_TMP; a++) { intentos++; int k = baja_canal(nt_cat_alt(cat, a), tmp + n, NT_TMP - n, err, sizeof err); if (k > 0) n += k; else fallos++; }
    for (int i = 1; i < nu && n < NT_TMP; i++) { intentos++; int k = baja_canal(urls[i], tmp + n, NT_TMP - n, err, sizeof err); if (k > 0) n += k; else fallos++; }
    if (n < 15 && n < NT_TMP) { intentos++; int k = baja_canal(urls[0], tmp + n, NT_TMP - n, err, sizeof err); if (k > 0) n += k; else fallos++; }
    if (n > 0) fallos = 0;                                       /* con algo que ensenar, el fallo de un canal no se muestra como error */
    (void)intentos;
    n = nt_limpia(tmp, n);
    if (n > NT_MAX) n = NT_MAX;
    lk();
    if (!e->it) e->it = (struct nt_item *)kmalloc(NT_MAX * sizeof *e->it);
    if (e->it && n > 0) { memcpy(e->it, tmp, (size_t)n * sizeof *tmp); e->n = n; e->estado = NTE_BIEN; e->cargada = timer_get_uptime_ms(); e->err[0] = 0; if (fallos) scpy(e->err, err, sizeof e->err); }
    else if (!e->it) { e->estado = NTE_ERROR; scpy(e->err, "Sin memoria.", sizeof e->err); }
    else { e->estado = e->n ? NTE_BIEN : NTE_ERROR; scpy(e->err, err[0] ? err : "No hay noticias.", sizeof e->err); }
    ulk();
    kfree(tmp);
    g_ver++;
}

/* ---------------------------------------------------------------- SOMA_432_NOTICIAS_ENLACE: abrir la noticia en el medio
 * Un clic en un titular de Google Noticias abria news.google.com/rss/articles/... en el Navegador: Google pide aceptar cookies o
 * iniciar sesion y no deja pasar. Ahora se pide a Google la direccion de la noticia (como hace su propia pagina) en un hilo aparte
 * y se abre esa. Se descarga por netsvc y lo que responde Google se lee en leesvc (ring 3); el nucleo vuelve a validar la direccion.
 * Las ya conocidas se guardan (las ultimas AB_CACHE) y se abren al momento. */
#define AB_CACHE 12
struct ab_par { char g[NT_URL], u[NT_URL]; };
static struct ab_par *g_abc; static int g_abc_sig;
static char g_ab_pide[NT_URL], g_ab_res[NT_URL], g_ab_err[160];
static volatile uint32_t g_ab_seq, g_ab_hecho; static volatile int g_ab_estado, g_ab_hilo;
static uint64_t g_ab_t;
static int igual_txt(const char *a, const char *b) { while (*a && *a == *b) { a++; b++; } return *a == *b; }
static void ab_guarda(const char *g, const char *u)              /* con el cerrojo */
{
    if (!g_abc) { g_abc = (struct ab_par *)kmalloc(AB_CACHE * sizeof *g_abc); if (!g_abc) return; memset(g_abc, 0, AB_CACHE * sizeof *g_abc); }
    for (int i = 0; i < AB_CACHE; i++) if (igual_txt(g_abc[i].g, g)) { scpy(g_abc[i].u, u, NT_URL); return; }
    scpy(g_abc[g_abc_sig].g, g, NT_URL); scpy(g_abc[g_abc_sig].u, u, NT_URL);
    g_abc_sig = (g_abc_sig + 1) % AB_CACHE;
}
#if defined(__x86_64__)
#define AB_COOKIE "Cookie: CONSENT=YES+; SOCS=CAI\r\n"           /* sin el aviso de cookies de Google (en la UE) */
/* pide a leesvc que lea lo que respondio Google: op SBX_LEE_GN_FIRMA o SBX_LEE_GN_URL; o = el inline (con NUL al final) */
static int ab_lee(uint32_t op, const char *b, uint32_t n, char *o, uint32_t cap)
{
    int ok = 0;
    if (!n || n > SBX_IN_MAX) return 0;
    struct sbx_call *c = (struct sbx_call *)kmalloc(sizeof *c);
    if (!c) return 0;
    sbx_prepare(c, op, b, n, 0);
    c->in.arg[0] = 16;
    if (sbx_svc_call(SBX_SVC_LEE, c, 10000u) == 0 && c->out.status == 0 && c->out.val[0] == 1) {
        uint32_t k = c->out.inline_len < SBX_OUT_INLINE ? c->out.inline_len : SBX_OUT_INLINE;
        if (k && k <= cap) { for (uint32_t i = 0; i < k; i++) o[i] = (char)c->out.inline_data[i]; o[k - 1] = 0; ok = 1; }
    }
    sbx_release(c); kfree(c);
    return ok;
}
static int ab_resuelve(const char *url, char *o, uint32_t cap, char *err, uint32_t ecap)
{
    static char id[NT_GN_ID], pag[NT_URL], fs[NT_GN_SG + NT_GN_TS + 4];
    uint32_t p = 0; err[0] = 0; o[0] = 0;
    if (!nt_gn_id(url, id, sizeof id) || !nt_gn_pagina(id, pag, sizeof pag)) { put(err, ecap, &p, "el enlace no es de una noticia de Google Noticias"); return -1; }
    if (!hay_red()) { put(err, ecap, &p, "sin conexi\303\263n a Internet"); return -1; }
    static struct wn_resp rs; struct wn_req rq;
    /* 1) la pagina del articulo: su firma y su hora */
    memset(&rq, 0, sizeof rq); memset(&rs, 0, sizeof rs);
    rq.url = pag; rq.accept = "text/html,application/xhtml+xml;q=0.9,*/*;q=0.5"; rq.extra_headers = AB_COOKIE;
    rq.timeout_ms = 10000; rq.max_body = 3u << 20; rq.direct = 1;
    int ok = wn_fetch_isolated(&rq, &rs) == 0 && rs.status == 200 && rs.body && rs.len && ab_lee(SBX_LEE_GN_FIRMA, rs.body, rs.len, fs, sizeof fs);
    if (!ok) { if (rs.status > 0) { put(err, ecap, &p, "Google Noticias respondio "); putd(err, ecap, &p, rs.status); } else put(err, ecap, &p, "Google Noticias no responde"); }
    wn_free_isolated(&rs);
    if (!ok) return -1;
    const char *sg = fs, *ts = fs; while (*ts) ts++;
    ts++;
    if (ts >= fs + sizeof fs) { put(err, ecap, &p, "respuesta de Google no v\303\241lida"); return -1; }
    /* 2) la direccion, por batchexecute */
    char *cuerpo = (char *)kmalloc(8192);
    if (!cuerpo) { put(err, ecap, &p, "sin memoria"); return -1; }
    uint32_t bl = nt_gn_peticion(id, ts, sg, cuerpo, 8192);
    if (!bl) { kfree(cuerpo); put(err, ecap, &p, "respuesta de Google no v\303\241lida"); return -1; }
    memset(&rq, 0, sizeof rq); memset(&rs, 0, sizeof rs);
    rq.url = "https://news.google.com/_/DotsSplashUi/data/batchexecute?rpcids=Fbv4je"; rq.method = "POST";
    rq.body = cuerpo; rq.body_len = bl; rq.ctype = "application/x-www-form-urlencoded;charset=UTF-8";
    rq.referer = "https://news.google.com/"; rq.accept = "*/*"; rq.extra_headers = AB_COOKIE;
    rq.timeout_ms = 10000; rq.max_body = 1u << 20; rq.no_redirect = 1; rq.direct = 1;
    ok = wn_fetch_isolated(&rq, &rs) == 0 && rs.status == 200 && rs.body && rs.len && ab_lee(SBX_LEE_GN_URL, rs.body, rs.len, o, cap);
    if (!ok) { if (rs.status > 0) { put(err, ecap, &p, "Google Noticias respondio "); putd(err, ecap, &p, rs.status); } else put(err, ecap, &p, "Google Noticias no responde"); }
    wn_free_isolated(&rs); kfree(cuerpo);
    if (!ok) { o[0] = 0; return -1; }
    if (!nt_url_medio(o) || nt_gn_id(o, id, sizeof id)) { o[0] = 0; p = 0; put(err, ecap, &p, "Google no dio la direcci\303\263n del medio"); return -1; }   /* el nucleo lo vuelve a mirar */
    return 0;
}
#else
static int ab_resuelve(const char *url, char *o, uint32_t cap, char *err, uint32_t ecap)
{
    (void)url; (void)cap; o[0] = 0; uint32_t p = 0; err[0] = 0;
    put(err, ecap, &p, "en esta plataforma no se puede averiguar"); return -1;
}
#endif
static void hilo_ab(void *a)
{
    (void)a;
    static char url[NT_URL], res[NT_URL], err[160];
    for (;;) {
        lk();
        uint32_t s = g_ab_seq;
        if (s == g_ab_hecho) { g_ab_hilo = 0; ulk(); return; }
        g_ab_hecho = s; scpy(url, g_ab_pide, sizeof url);
        int ya = 0;                                                  /* otro clic en la misma mientras se averiguaba: ya esta */
        for (int i = 0; g_abc && i < AB_CACHE && !ya; i++) if (g_abc[i].g[0] && igual_txt(g_abc[i].g, url)) { scpy(res, g_abc[i].u, sizeof res); ya = 1; }
        ulk();
        int r = ya ? 0 : ab_resuelve(url, res, sizeof res, err, sizeof err);
        lk();
        if (r == 0) ab_guarda(url, res);
        if (s == g_ab_seq) {                                         /* si entretanto se pidio otra, esta ya no se abre */
            if (r == 0) { scpy(g_ab_res, res, sizeof g_ab_res); g_ab_estado = NTE_BIEN; }
            else { scpy(g_ab_err, err, sizeof g_ab_err); g_ab_estado = NTE_ERROR; }
        }
        ulk();
        g_ver++;
    }
}
int noticias_abre(const char *url, char *o, uint32_t cap)
{
    char id[NT_GN_ID];
    if (!url || !nt_gn_id(url, id, sizeof id)) { scpy(o, url, cap); return 1; }
    lk();
    for (int i = 0; g_abc && i < AB_CACHE; i++) if (g_abc[i].g[0] && igual_txt(g_abc[i].g, url)) { scpy(o, g_abc[i].u, cap); ulk(); return 1; }
    scpy(g_ab_pide, url, sizeof g_ab_pide); g_ab_seq++; g_ab_estado = NTE_CARGANDO; g_ab_err[0] = 0; g_ab_t = timer_get_uptime_ms();
    ulk();
    if (!__atomic_exchange_n(&g_ab_hilo, 1, __ATOMIC_ACQ_REL) && !thread_create("noticias-enlace", hilo_ab, 0)) {
        lk(); g_ab_hilo = 0; g_ab_estado = NTE_ERROR; scpy(g_ab_err, "no se pudo crear el hilo", sizeof g_ab_err); ulk();
    }
    g_ver++;
    return 0;
}
int noticias_abre_listo(char *o, uint32_t cap, char *err, uint32_t ecap)
{
    int r = 0;
    if (g_ab_estado != NTE_BIEN && g_ab_estado != NTE_ERROR) return 0;
    lk();
    if (g_ab_estado == NTE_BIEN) { if (timer_get_uptime_ms() - g_ab_t < 30000u) { scpy(o, g_ab_res, cap); r = 1; } g_ab_estado = NTE_NADA; }   /* tarde: ya no se abre */
    else if (g_ab_estado == NTE_ERROR) { scpy(err, g_ab_err, ecap); r = -1; g_ab_estado = NTE_NADA; }
    ulk();
    return r;
}
int noticias_abre_buscando(void) { return g_ab_estado == NTE_CARGANDO; }

/* ---------------------------------------------------------------- resumen con IA */
static const char SYS_RES[] =
    "Eres el redactor de noticias de SOMA. Te doy titulares recientes numerados [1], [2]... (medio, cuando y entradilla). Escribe en "
    "espanol un resumen claro de lo mas importante, en Markdown: empieza con dos o tres frases con lo principal; despues agrupa por "
    "temas con ### y vinetas breves. Pon la cita [n] detras de cada dato. No inventes nada que no este en los titulares ni lo completes "
    "con lo que sepas; si algo solo lo cuenta un medio, dilo. Termina con una seccion '## Fuentes' con la lista numerada: medio, "
    "[titular](enlace) de las que hayas usado (el enlace tal cual viene entre < >).";
static void pon_titulares(char *pr, uint32_t pc, uint32_t *p, const struct nt_item *it, int n)
{
    int64_t ya = noticias_ahora();
    for (int i = 0; i < n; i++) {
        const struct nt_item *x = &it[i]; char h[32]; nt_hace(ya, x->t, h, sizeof h);
        put(pr, pc, p, "["); putd(pr, pc, p, i + 1); put(pr, pc, p, "] ("); put(pr, pc, p, x->fuente[0] ? x->fuente : "?");
        if (h[0]) { put(pr, pc, p, ", "); put(pr, pc, p, h); }
        put(pr, pc, p, ") "); put(pr, pc, p, x->tit);
        if (x->desc[0]) { put(pr, pc, p, ". "); put(pr, pc, p, x->desc); }
        if (x->url[0]) { put(pr, pc, p, " <"); put(pr, pc, p, x->url); put(pr, pc, p, ">"); }
        put(pr, pc, p, "\n");
    }
}
static void pon_fecha(char *pr, uint32_t pc, uint32_t *p)
{
    struct rtc_time t; hora_local(&t); put(pr, pc, p, "\nFecha de hoy: "); putd(pr, pc, p, t.year); put(pr, pc, p, "-"); if (t.month < 10) put(pr, pc, p, "0"); putd(pr, pc, p, t.month); put(pr, pc, p, "-"); if (t.day < 10) put(pr, pc, p, "0"); putd(pr, pc, p, t.day);
}
/* SOMA_433_NOTICIAS_IA: el informe de "Buscar con IA" */
static const char SYS_BUS[] =
    "Eres el redactor de noticias de SOMA. La persona te ha pedido unas noticias concretas y te doy los titulares recientes que han "
    "salido de varias busquedas, numerados [1], [2]... (medio, cuando y entradilla). Escribe en espanol un informe en Markdown: "
    "empieza con dos o tres frases con lo mas importante y lo mas reciente de lo que ha pedido; despues agrupa por subtemas con ### "
    "y vinetas breves, de lo mas nuevo a lo mas viejo. Pon la cita [n] detras de cada dato. Usa solo los titulares que traten de lo "
    "que ha pedido e ignora los demas. No inventes nada que no este en los titulares ni lo completes con lo que sepas; si algo solo "
    "lo cuenta un medio, dilo. Si no hay nada del tema, dilo claramente. Termina con una seccion '## Fuentes' con la lista numerada "
    "(con su [n]) de las que hayas usado, cada una asi: medio: [titular](enlace), con el enlace tal cual viene entre < >.";
static void resume(int cat)
{
    struct cat_est *e = &g_cat[cat];
    lk();
    int n = e->n < (cat == NTC_BUSCA ? 40 : 25) ? e->n : (cat == NTC_BUSCA ? 40 : 25);
    if (!n) { e->res_estado = NTE_ERROR; scpy(e->res_err, "No hay titulares que resumir: actualiza primero.", sizeof e->res_err); ulk(); g_ver++; return; }
    uint32_t pc = 2048u + (uint32_t)n * (NT_TIT + NT_URL + NT_FTE + NT_DESC + 64u);
    char *pr = (char *)kmalloc(pc);
    if (!pr) { e->res_estado = NTE_ERROR; scpy(e->res_err, "Sin memoria.", sizeof e->res_err); ulk(); g_ver++; return; }
    uint32_t p = 0; int64_t ya = noticias_ahora();
    if (cat == NTC_BUSCA) {
        put(pr, pc, &p, "Lo que ha pedido la persona: "); put(pr, pc, &p, g_bus_pide);
        put(pr, pc, &p, "\nTema: "); put(pr, pc, &p, g_bus_plan.tema); put(pr, pc, &p, "\nPeriodo: los ultimos "); putd(pr, pc, &p, g_bus_plan.dias); put(pr, pc, &p, " dias");
    } else { put(pr, pc, &p, "Categoria: "); put(pr, pc, &p, nt_cat_nombre(cat)); }
    if (cat == NTC_LOCAL) { put(pr, pc, &p, " ("); put(pr, pc, &p, g_c.lugar); put(pr, pc, &p, ")"); }
    pon_fecha(pr, pc, &p);
    put(pr, pc, &p, "\n\nTitulares:\n");
    for (int i = 0; i < n; i++) {
        const struct nt_item *x = &e->it[i]; char h[32]; nt_hace(ya, x->t, h, sizeof h);
        put(pr, pc, &p, "["); putd(pr, pc, &p, i + 1); put(pr, pc, &p, "] ("); put(pr, pc, &p, x->fuente[0] ? x->fuente : "?");
        if (h[0]) { put(pr, pc, &p, ", "); put(pr, pc, &p, h); }
        put(pr, pc, &p, ") "); put(pr, pc, &p, x->tit);
        if (x->desc[0]) { put(pr, pc, &p, ". "); put(pr, pc, &p, x->desc); }
        if (x->url[0]) { put(pr, pc, &p, " <"); put(pr, pc, &p, x->url); put(pr, pc, &p, ">"); }   /* SOMA_493: tambien en Buscar (el informe enlaza cada fuente) */
        put(pr, pc, &p, "\n");
    }
    e->res_estado = NTE_CARGANDO;
    if (cat == NTC_BUSCA) scpy(e->fase, "La IA est\303\241 escribiendo el informe\342\200\246", sizeof e->fase);
    ulk(); g_ver++;
    char *r = (char *)kmalloc(NT_RES);
    if (!r) { kfree(pr); lk(); e->res_estado = NTE_ERROR; scpy(e->res_err, "Sin memoria.", sizeof e->res_err); ulk(); g_ver++; return; }
    r[0] = 0;
    llm_trace_tag("noticias");
    int ok = llm_chat_texto(cat == NTC_BUSCA ? SYS_BUS : SYS_RES, pr, 0, r, NT_RES, 300000u);   /* SOMA_565_IA_SIN_RAZONAR: solo el resumen */
    kfree(pr);
    lk();
    if (ok == 1) { if (e->res) kfree(e->res); e->res = r; r = 0; e->res_estado = NTE_BIEN; e->res_ver++; e->res_err[0] = 0; e->res_t = timer_get_uptime_ms(); }
    else { e->res_estado = NTE_ERROR; scpy(e->res_err, llm_last_error[0] ? llm_last_error : "El modelo de lenguaje no ha respondido.", sizeof e->res_err); }
    e->fase[0] = 0;
    ulk();
    if (r) kfree(r);
    g_ver++;
}

/* ---------------------------------------------------------------- hilo de trabajo */
static void hilo(void *a)
{
    (void)a;
    uint64_t libre = timer_get_uptime_ms();
    for (;;) {
        int hecho = 0;
        for (int c = 0; c <= NTC_BUSCA; c++) {                       /* SOMA_433: + Buscar con IA (sus busquedas van en su hilo) */
            if (g_cat[c].pide_carga && c == NTC_BUSCA) g_cat[c].pide_carga = 0;
            if (g_cat[c].pide_carga) {
                g_cat[c].pide_carga = 0; hecho = 1;
                if (!g_cat[c].forzar && g_cat[c].estado == NTE_BIEN && g_cat[c].cargada && timer_get_uptime_ms() - g_cat[c].cargada < NT_FRESCO_MS) continue;
                g_cat[c].forzar = 0;
                carga(c);
            }
            if (g_cat[c].pide_res) { g_cat[c].pide_res = 0; hecho = 1; resume(c); }
            if (g_cat[c].pide_guarda) {                               /* guardar calcula vectores: aqui, no en la ventana */
                g_cat[c].pide_guarda = 0; hecho = 1;
                char m[200]; int r = noticias_guarda(c, m, sizeof m);
                lk(); scpy(g_cat[c].guarda_msg, m, sizeof g_cat[c].guarda_msg); g_cat[c].guarda_estado = r == 0 ? NTE_BIEN : NTE_ERROR; ulk(); g_ver++;
            }
        }
        if (hecho) { libre = timer_get_uptime_ms(); continue; }
        if (timer_get_uptime_ms() - libre > 60000u) break;
        thread_sleep(50);
    }
    g_hilo = 0;
}
static void despierta(void)
{
    if (__atomic_exchange_n(&g_hilo, 1, __ATOMIC_ACQ_REL)) return;
    if (!thread_create("noticias", hilo, 0)) g_hilo = 0;
}
int noticias_busca_pide(const char *peticion);
void noticias_carga(int cat, int forzar)
{
    if (!cat_ok(cat)) return;
    if (cat == NTC_BUSCA) {                                         /* SOMA_433: "Actualizar" en Buscar con IA repite la busqueda */
        if (forzar && g_bus_pide[0] && g_cat[cat].estado != NTE_CARGANDO) { char b[sizeof g_bus_pide]; lk(); scpy(b, g_bus_pide, sizeof b); ulk(); noticias_busca_pide(b); }
        return;
    }
    if (forzar) g_cat[cat].forzar = 1;
    if (g_cat[cat].estado != NTE_CARGANDO) { if (g_cat[cat].estado == NTE_NADA || forzar) g_cat[cat].estado = NTE_CARGANDO; }
    g_cat[cat].pide_carga = 1; g_ver++;
    despierta();
}
int noticias_guarda_pide(int cat)
{
    if (!cat_ok(cat) || g_cat[cat].guarda_estado == NTE_CARGANDO) return -1;
    g_cat[cat].guarda_estado = NTE_CARGANDO; g_cat[cat].pide_guarda = 1; g_ver++;
    despierta();
    return 0;
}
int noticias_resume(int cat)
{
    if (!cat_ok(cat)) return -1;
    if (g_cat[cat].res_estado == NTE_CARGANDO) return 0;
    g_cat[cat].res_estado = NTE_CARGANDO; g_cat[cat].pide_res = 1; g_ver++;
    despierta();
    return 0;
}
void noticias_vista(int cat, struct nt_vista *v)
{
    v->estado = NTE_NADA; v->n = 0; v->err[0] = 0; v->cargada_ms = 0; v->res_estado = NTE_NADA; v->res_ver = 0; v->res_err[0] = 0;
    v->guarda_estado = NTE_NADA; v->guarda_msg[0] = 0; v->fase[0] = 0;
    if (!cat_ok(cat)) return;
    lk();
    const struct cat_est *e = &g_cat[cat];
    v->estado = e->estado; v->n = e->n; scpy(v->err, e->err, sizeof v->err); v->cargada_ms = e->cargada;
    v->res_estado = e->res_estado; v->res_ver = e->res_ver; scpy(v->res_err, e->res_err, sizeof v->res_err);
    v->guarda_estado = e->guarda_estado; scpy(v->guarda_msg, e->guarda_msg, sizeof v->guarda_msg);
    scpy(v->fase, e->fase, sizeof v->fase);
    ulk();
}
int noticias_item(int cat, int i, struct nt_item *o)
{
    if (!cat_ok(cat)) return 0;
    lk();
    int ok = g_cat[cat].it && i >= 0 && i < g_cat[cat].n;
    if (ok) *o = g_cat[cat].it[i];
    ulk();
    return ok;
}
uint32_t noticias_resumen(int cat, char *o, uint32_t cap)
{
    uint32_t p = 0; if (cap) o[0] = 0;
    if (!cat_ok(cat)) return 0;
    lk(); if (g_cat[cat].res) put(o, cap, &p, g_cat[cat].res); ulk();
    return p;
}
uint32_t noticias_version(void) { return g_ver; }

/* ---------------------------------------------------------------- SOMA_433_NOTICIAS_IA: buscar con IA
 * "Quiero las ultimas noticias sobre Apple": el modelo hace un plan (tema, cuantos dias y de 3 a 8 busquedas en espanol y en ingles:
 * nombres alternativos, productos, personas o hechos relacionados); cada busqueda va a Google Noticias (por netsvc; el XML se lee en
 * leesvc); se junta todo sin repetidos, solo lo del periodo, de lo mas nuevo a lo mas viejo, y el modelo escribe el informe citando
 * cada titular. Va en su propio hilo ("noticias-busca"): las categorias siguen cargando mientras tanto. */
#define NT_BUS_MAX 60                                            /* titulares que se guardan */
#define NT_BUS_TMP 240                                           /* los que se leen de todas las busquedas */
static const char SYS_PLAN[] =
    "Preparas busquedas de noticias para un buscador de noticias. Te doy lo que pide la persona y la fecha de hoy. Responde SOLO con "
    "estas lineas, sin nada mas:\n"
    "TEMA: <el tema en pocas palabras, en el idioma de la persona>\n"
    "DIAS: <1, 3, 7, 30 o 90: lo reciente que tienen que ser; 7 si no lo dice>\n"
    "ES: <busqueda en espanol>   (de 3 a 5 lineas ES: el tema y sus nombres alternativos, y productos, personas, empresas o hechos "
    "relacionados que sean noticia ahora)\n"
    "EN: <busqueda en ingles>   (1 o 2 lineas EN: si el tema tiene interes fuera de Espana)\n"
    "Cada busqueda tiene de 1 a 6 palabras, sin comillas ni operadores.";
static void bus_fase(const char *a, const char *b, int i, int n)
{
    lk();
    struct cat_est *e = &g_cat[NTC_BUSCA]; uint32_t p = 0; e->fase[0] = 0;
    put(e->fase, sizeof e->fase, &p, a);
    if (b) { put(e->fase, sizeof e->fase, &p, " \302\253"); put(e->fase, sizeof e->fase, &p, b); put(e->fase, sizeof e->fase, &p, "\302\273"); }
    if (n) { put(e->fase, sizeof e->fase, &p, " ("); putd(e->fase, sizeof e->fase, &p, i); put(e->fase, sizeof e->fase, &p, "/"); putd(e->fase, sizeof e->fase, &p, n); put(e->fase, sizeof e->fase, &p, ")"); }
    put(e->fase, sizeof e->fase, &p, "\342\200\246");
    ulk(); g_ver++;
}
static void bus_ejecuta(const char *pide)
{
    struct cat_est *e = &g_cat[NTC_BUSCA];
    static struct nt_plan pl; static char rep[3000], url[NT_URL], pr[900];
    if (!hay_red()) { lk(); e->estado = NTE_ERROR; scpy(e->err, "Sin conexi\303\263n a Internet.", sizeof e->err); e->fase[0] = 0; ulk(); g_ver++; return; }
    /* 1) el plan, con el modelo (si no contesta, de la propia frase) */
    bus_fase("La IA prepara las b\303\272squedas", 0, 0, 0);
    int con_ia = 0;
    {   uint32_t p = 0; struct rtc_time t; hora_local(&t);
        put(pr, sizeof pr, &p, "Fecha de hoy: "); putd(pr, sizeof pr, &p, t.year); put(pr, sizeof pr, &p, "-"); if (t.month < 10) put(pr, sizeof pr, &p, "0");
        putd(pr, sizeof pr, &p, t.month); put(pr, sizeof pr, &p, "-"); if (t.day < 10) put(pr, sizeof pr, &p, "0"); putd(pr, sizeof pr, &p, t.day);
        put(pr, sizeof pr, &p, "\nLo que pide: "); put(pr, sizeof pr, &p, pide);
        rep[0] = 0; llm_trace_tag("noticias");
        if (llm_chat_ex(SYS_PLAN, pr, 0, 0, 0, rep, sizeof rep, 90000u) == 1) { (void)it_sin_razonamiento(rep); con_ia = nt_busca_plan(rep, &pl) > 0; }
    }
    if (!con_ia) nt_busca_heur(pide, &pl);
    else if (!pl.tema[0]) { struct nt_plan h; nt_busca_heur(pide, &h); scpy(pl.tema, h.tema, sizeof pl.tema); }
    nt_busca_completa(&pl);
    if (!pl.n) { lk(); e->estado = NTE_ERROR; scpy(e->err, "No entiendo de qu\303\251 quieres las noticias: escribe el tema (por ejemplo, \302\253Apple\302\273).", sizeof e->err); e->fase[0] = 0; ulk(); g_ver++; return; }
    lk(); g_bus_plan = pl; ulk(); g_ver++;
    /* 2) las busquedas */
    struct nt_item *tmp = (struct nt_item *)kmalloc(NT_BUS_TMP * sizeof *tmp);
    if (!tmp) { lk(); e->estado = NTE_ERROR; scpy(e->err, "Sin memoria.", sizeof e->err); e->fase[0] = 0; ulk(); g_ver++; return; }
    int n = 0, fallos = 0; char err[120]; err[0] = 0;
    for (int i = 0; i < pl.n && n < NT_BUS_TMP; i++) {
        bus_fase(pl.en[i] ? "Buscando (en ingl\303\251s)" : "Buscando", pl.q[i], i + 1, pl.n);
        /* SOMA_493_NOTICIAS_DDG: DuckDuckGo primero; si trae poco, Google Noticias completa (con fecha) */
        int kd = busca_ddg(pl.q[i], pl.en[i], pl.dias, tmp + n, NT_BUS_TMP - n);
        if (kd > 0) n += kd;
        if (kd >= 4 || n >= NT_BUS_TMP) continue;
        if (!nt_busca_url(pl.q[i], pl.en[i], pl.dias, url, sizeof url)) continue;
        static struct wn_resp rs; struct wn_req rq; static char ur[NT_URL * 3];
        memset(&rq, 0, sizeof rq); memset(&rs, 0, sizeof rs);
        rq.url = url_real(url, ur, sizeof ur); rq.accept = "application/rss+xml, application/xml, text/xml;q=0.9, */*;q=0.5";
        rq.timeout_ms = 12000; rq.max_body = 3u << 20; rq.direct = 1;
        if (wn_fetch_isolated(&rq, &rs) == 0 && rs.status == 200 && rs.body && rs.len) {
            int k = rss_aislado(rs.body, rs.len, tmp + n, NT_BUS_TMP - n, "");
            if (k > 0) n += k;
        } else if (kd <= 0) {                                      /* ni DuckDuckGo ni Google */
            uint32_t p = 0; fallos++; err[0] = 0;
            if (rs.status > 0) { put(err, sizeof err, &p, "DuckDuckGo no trajo nada y Google Noticias respondi\303\263 "); putd(err, sizeof err, &p, rs.status); put(err, sizeof err, &p, " a alguna b\303\272squeda."); }
            else put(err, sizeof err, &p, "Alguna b\303\272squeda no se pudo descargar.");
        }
        wn_free_isolated(&rs);
    }
    /* 3) juntar: del periodo, sin repetidos, de lo mas nuevo a lo mas viejo */
    int64_t desde = noticias_ahora() - (int64_t)pl.dias * 1440 - 60;
    int m = 0; for (int i = 0; i < n; i++) if (tmp[i].t >= desde || tmp[i].t == 0) { if (m != i) tmp[m] = tmp[i]; m++; }   /* SOMA_493: los de DuckDuckGo no traen fecha (ya van filtrados por periodo) */
    n = nt_limpia(tmp, m);
    if (n > NT_BUS_MAX) n = NT_BUS_MAX;
    lk();
    if (!e->it) e->it = (struct nt_item *)kmalloc(NT_BUS_MAX * sizeof *e->it);
    if (e->it && n > 0) { memcpy(e->it, tmp, (size_t)n * sizeof *tmp); e->n = n; e->estado = NTE_BIEN; e->cargada = timer_get_uptime_ms(); e->err[0] = 0; if (fallos) scpy(e->err, err, sizeof e->err); }
    else if (!e->it) { e->n = 0; e->estado = NTE_ERROR; scpy(e->err, "Sin memoria.", sizeof e->err); }
    else {
        uint32_t p = 0; e->n = 0; e->estado = NTE_ERROR; e->err[0] = 0;
        if (fallos && fallos >= pl.n) put(e->err, sizeof e->err, &p, err[0] == 'A' ? "No se pudo descargar ninguna b\303\272squeda (sin red, DNS o tiempo agotado)." : err);
        else { put(e->err, sizeof e->err, &p, "No hay noticias de \302\253"); put(e->err, sizeof e->err, &p, pl.tema); put(e->err, sizeof e->err, &p, "\302\273 en los \303\272ltimos "); putd(e->err, sizeof e->err, &p, pl.dias); put(e->err, sizeof e->err, &p, " d\303\255as."); }
    }
    int hay = e->estado == NTE_BIEN;
    e->fase[0] = 0;
    ulk();
    kfree(tmp);
    g_ver++;
    /* 4) el informe */
    if (hay) resume(NTC_BUSCA);
}
static void hilo_bus(void *a)
{
    (void)a;
    static char pide[sizeof g_bus_pide];
    for (;;) {
        lk();
        uint32_t s = g_bus_seq;
        if (s == g_bus_hecho) { g_bus_hilo = 0; ulk(); return; }
        g_bus_hecho = s; scpy(pide, g_bus_pide, sizeof pide);
        ulk();
        bus_ejecuta(pide);
        g_bus_fin = s; g_ver++;
    }
}
int noticias_busca_pide(const char *peticion)
{
    while (peticion && (*peticion == ' ' || *peticion == '\t')) peticion++;
    if (!peticion || !*peticion) return -1;
    struct cat_est *e = &g_cat[NTC_BUSCA];
    lk();
    scpy(g_bus_pide, peticion, sizeof g_bus_pide);
    e->n = 0; e->estado = NTE_CARGANDO; e->err[0] = 0; e->res_estado = NTE_NADA; e->res_err[0] = 0; e->guarda_estado = NTE_NADA; e->guarda_msg[0] = 0;
    scpy(e->fase, "Empezando la b\303\272squeda\342\200\246", sizeof e->fase);
    g_bus_plan.tema[0] = 0; g_bus_plan.n = 0;
    g_bus_seq++;
    ulk();
    if (!__atomic_exchange_n(&g_bus_hilo, 1, __ATOMIC_ACQ_REL) && !thread_create("noticias-busca", hilo_bus, 0)) {
        lk(); g_bus_hilo = 0; e->estado = NTE_ERROR; scpy(e->err, "No se pudo crear el hilo de la b\303\272squeda.", sizeof e->err); e->fase[0] = 0; ulk();
    }
    g_ver++;
    return 0;
}
void noticias_busca_peticion(char *o, uint32_t cap) { lk(); scpy(o, g_bus_pide, cap); ulk(); }
void noticias_busca_plan(struct nt_plan *o) { lk(); *o = g_bus_plan; ulk(); }

/* ---------------------------------------------------------------- guardar en el cartucho "Noticias" */
int noticias_guarda(int cat, char *msg, uint32_t cap)
{
    uint32_t p = 0; if (cap) msg[0] = 0;
    if (!cat_ok(cat)) return -1;
    char fuente[96]; { uint32_t q = 0; struct rtc_time t; hora_local(&t); put(fuente, sizeof fuente, &q, "Noticias: "); put(fuente, sizeof fuente, &q, cat == NTC_BUSCA ? g_bus_plan.tema : nt_cat_nombre(cat));
        put(fuente, sizeof fuente, &q, ", "); putd(fuente, sizeof fuente, &q, t.day); put(fuente, sizeof fuente, &q, "/"); putd(fuente, sizeof fuente, &q, t.month); put(fuente, sizeof fuente, &q, "/"); putd(fuente, sizeof fuente, &q, t.year); }
    int guardados = 0, fallos = 0; char m[160]; m[0] = 0;
    char *res = (char *)kmalloc(NT_RES);
    if (!res) { put(msg, cap, &p, "Sin memoria."); return -1; }
    noticias_resumen(cat, res, NT_RES);
    {   /* el resumen, por trozos de parrafos (una celda de la memoria admite unos 1200 bytes); sin la lista de fuentes */
        char *f = res; for (char *s = res; *s; s++) if (s[0] == '#' && s[1] == '#' && s[2] == ' ' && s[3] == 'F' && (s == res || s[-1] == '\n')) { *s = 0; break; }
        (void)f;
        uint32_t L = 0; while (res[L]) L++;
        uint32_t a = 0;
        while (a < L) {
            uint32_t b = a + 1000u; if (b >= L) b = L;
            else { uint32_t c = b; while (c > a + 300u && !(res[c] == '\n' && res[c - 1] == '\n')) c--; if (c > a + 300u) b = c; else { while (b > a && ((unsigned char)res[b] & 0xC0) == 0x80) b--; } }
            char t[1100]; uint32_t k = 0; for (uint32_t i = a; i < b && k + 1 < sizeof t; i++) t[k++] = res[i]; t[k] = 0;
            uint32_t z = 0; while (t[z] == '\n' || t[z] == ' ') z++;
            if (t[z]) { if (memoria_guarda_en_cartucho("Noticias", "Noticias guardadas desde la aplicaci\303\263n Noticias", t + z, fuente, m, sizeof m) == 0) guardados++; else fallos++; }
            a = b;
        }
    }
    kfree(res);
    for (int i = 0; i < 10 && !fallos; i++) {                     /* y los diez primeros titulares */
        struct nt_item x; if (!noticias_item(cat, i, &x)) break;
        char t[1000]; uint32_t q = 0; char h[24]; nt_hace(noticias_ahora(), x.t, h, sizeof h);
        put(t, sizeof t, &q, x.tit); put(t, sizeof t, &q, " ("); put(t, sizeof t, &q, x.fuente); put(t, sizeof t, &q, ")");
        if (x.desc[0]) { put(t, sizeof t, &q, ": "); put(t, sizeof t, &q, x.desc); }
        if (x.url[0]) { put(t, sizeof t, &q, " "); put(t, sizeof t, &q, x.url); }
        if (memoria_guarda_en_cartucho("Noticias", "Noticias guardadas desde la aplicaci\303\263n Noticias", t, fuente, m, sizeof m) == 0) guardados++; else fallos++;
    }
    if (!guardados) { put(msg, cap, &p, m[0] ? m : "No hay nada que guardar: actualiza y resume primero."); return -1; }
    put(msg, cap, &p, "Guardado en el cartucho de memoria Noticias: "); putd(msg, cap, &p, guardados); put(msg, cap, &p, " recuerdos.");
    if (fallos) { put(msg, cap, &p, " Fallaron "); putd(msg, cap, &p, fallos); put(msg, cap, &p, " ("); put(msg, cap, &p, m); put(msg, cap, &p, ")."); }
    return 0;
}

/* ---------------------------------------------------------------- orden "noticias" */
static int pal(const char *a, const char *w) { while (*w && *a == *w) { a++; w++; } return !*w && (*a == 0 || *a == ' '); }
static const char *tras(const char *a) { while (*a && *a != ' ') a++; while (*a == ' ') a++; return a; }
static int espera(int cat, int resumen, uint32_t ms)
{
    for (uint32_t t = 0; t < ms; t += 100) {
        thread_sleep(100);
        int st = resumen ? g_cat[cat].res_estado : g_cat[cat].estado;
        int pend = resumen ? g_cat[cat].pide_res : g_cat[cat].pide_carga;
        if (st != NTE_CARGANDO && !pend) return st;
    }
    return NTE_CARGANDO;
}
static void lista(int cat, char *o, uint32_t cap, uint32_t *p, int max)
{
    int64_t ya = noticias_ahora();
    for (int i = 0; i < max; i++) {
        struct nt_item x; if (!noticias_item(cat, i, &x)) break;
        char h[24]; nt_hace(ya, x.t, h, sizeof h);
        put(o, cap, p, "  "); putd(o, cap, p, i + 1); put(o, cap, p, ". "); put(o, cap, p, x.tit); put(o, cap, p, "  ("); put(o, cap, p, x.fuente);
        if (h[0]) { put(o, cap, p, ", "); put(o, cap, p, h); }
        put(o, cap, p, ")\n");
    }
}
/* SOMA_433_NOTICIAS_IA: la orden "noticias busca" y el agente ("ultimas noticias sobre Apple"): busca, espera al informe y lo
 * devuelve con los titulares. ver: abrir la aplicacion en "Buscar con IA" si el escritorio esta en marcha. */
int gui_is_running(void);
void gui_open_noticias(void);
int noticias_busca_espera(const char *pide, int ver, char *o, uint32_t cap)
{
    uint32_t p = 0; if (cap) o[0] = 0;
    if (noticias_busca_pide(pide) != 0) { put(o, cap, &p, "uso: noticias busca <lo que quieres saber>   (por ejemplo: noticias busca las ultimas noticias sobre Apple)\n"); return 0; }
    uint32_t mio = g_bus_seq; int otra = 0;
    if (ver && gui_is_running()) { noticias_gui_muestra_busca(); gui_open_noticias(); }
    for (uint32_t t = 0; t < 600000u; t += 200) {
        thread_sleep(200);
        if (g_bus_seq != mio) { otra = 1; break; }
        if (g_bus_fin == mio && g_cat[NTC_BUSCA].res_estado != NTE_CARGANDO && !g_cat[NTC_BUSCA].pide_res) break;
    }
    struct nt_vista v; noticias_vista(NTC_BUSCA, &v); struct nt_plan pl; noticias_busca_plan(&pl);
    if (otra) { put(o, cap, &p, "Se ha empezado otra b\303\272squeda de noticias antes de que acabara esta.\n"); return 0; }
    if (v.estado == NTE_CARGANDO || v.res_estado == NTE_CARGANDO) { put(o, cap, &p, "La b\303\272squeda de noticias sigue en marcha: mira la aplicaci\303\263n Noticias (Buscar con IA).\n"); return 0; }
    if (v.estado != NTE_BIEN || !v.n) { put(o, cap, &p, v.err[0] ? v.err : "No se han encontrado noticias."); put(o, cap, &p, "\n"); return 0; }
    put(o, cap, &p, "Noticias de \302\253"); put(o, cap, &p, pl.tema); put(o, cap, &p, "\302\273 (\303\272ltimos "); putd(o, cap, &p, pl.dias);
    put(o, cap, &p, " d\303\255as): "); putd(o, cap, &p, v.n); put(o, cap, &p, " titulares de "); putd(o, cap, &p, pl.n); put(o, cap, &p, " b\303\272squedas.\n\n");
    if (v.res_estado == NTE_BIEN) {
        char *r = (char *)kmalloc(NT_RES);
        if (r) { noticias_resumen(NTC_BUSCA, r, NT_RES); put(o, cap, &p, r); put(o, cap, &p, "\n\n"); kfree(r); }
    } else { put(o, cap, &p, "(Sin informe de la IA: "); put(o, cap, &p, v.res_err[0] ? v.res_err : "el modelo no ha respondido"); put(o, cap, &p, ")\n\n"); }
    put(o, cap, &p, "**Titulares**\n\n");
    int64_t ya = noticias_ahora();
    for (int i = 0; i < 15; i++) {
        struct nt_item x; if (!noticias_item(NTC_BUSCA, i, &x)) break;
        char h[24]; nt_hace(ya, x.t, h, sizeof h);
        putd(o, cap, &p, i + 1); put(o, cap, &p, ". ");                /* SOMA_493: una lista (cada titular en su linea) */
        if (x.url[0]) { put(o, cap, &p, "["); put(o, cap, &p, x.tit); put(o, cap, &p, "]("); put(o, cap, &p, x.url); put(o, cap, &p, ")"); }   /* SOMA_493: enlazado */
        else put(o, cap, &p, x.tit);
        put(o, cap, &p, " ("); put(o, cap, &p, x.fuente);
        if (h[0]) { put(o, cap, &p, ", "); put(o, cap, &p, h); }
        put(o, cap, &p, ")\n");
    }
    if (ver && gui_is_running()) put(o, cap, &p, "\nUn clic en un titular lo abre en el Navegador; todos est\303\241n en la aplicaci\303\263n Noticias (Buscar con IA).\n");
    return 1;
}
int noticias_cmd(const char *a, char *o, uint32_t cap)
{
    uint32_t p = 0; if (cap) o[0] = 0;
    while (a && *a == ' ') a++;
    if (!a) a = "";
    struct nt_conf c; noticias_conf(&c);
    if (!*a) {
        put(o, cap, &p, "Noticias. Categorias activas:");
        for (int i = 0; i < NTC_N; i++) if (c.cats & (1u << i)) { put(o, cap, &p, " "); put(o, cap, &p, nt_cat_id(i)); }
        put(o, cap, &p, "\nLugar (para Local): "); put(o, cap, &p, c.lugar[0] ? c.lugar : "(sin elegir)");
        put(o, cap, &p, "\nCanales propios: "); putd(o, cap, &p, c.nextra);
        put(o, cap, &p, "\nuso: noticias <categoria> | resumen <categoria> | guardar <categoria> | busca <lo que quieras> | categorias a,b,c | lugar <ciudad> | fuente anadir <url> | fuente quitar <n>\n");
        return 1;
    }
    if (pal(a, "categorias")) {
        const char *v = tras(a);
        if (!*v) { put(o, cap, &p, "uso: noticias categorias portada,espana,local,mundo,economia,tecnologia,ciencia,salud,deportes,cultura\n"); return 1; }
        uint32_t m = 0; const char *s = v;
        while (*s) { int i = nt_cat_busca(s); if (i >= 0) m |= 1u << i; while (*s && *s != ',' && *s != ' ') s++; while (*s == ',' || *s == ' ') s++; }
        if (!m) { put(o, cap, &p, "noticias: ninguna categoria conocida\n"); return 1; }
        c.cats = m; noticias_pon_conf(&c); put(o, cap, &p, "Categorias guardadas.\n"); return 1;
    }
    if (pal(a, "lugar")) {
        const char *v = tras(a); scpy(c.lugar, v, sizeof c.lugar); c.cats |= *v ? (1u << NTC_LOCAL) : 0; noticias_pon_conf(&c);
        put(o, cap, &p, *v ? "Lugar guardado: Local buscara noticias de " : "Lugar borrado."); put(o, cap, &p, v); put(o, cap, &p, "\n"); return 1;
    }
    if (pal(a, "fuente")) {
        const char *v = tras(a);
        if (pal(v, "anadir") || pal(v, "a\303\261adir")) {
            const char *u = tras(v);
            if (!(u[0] == 'h' && u[1] == 't' && u[2] == 't' && u[3] == 'p')) { put(o, cap, &p, "noticias: la direccion del canal RSS empieza por http:// o https://\n"); return 1; }
            if (c.nextra >= NT_EXTRA) { put(o, cap, &p, "noticias: ya hay 8 canales propios; quita alguno antes\n"); return 1; }
            uint32_t k = 0; while (u[k] && u[k] != ' ' && k + 1 < NT_FURL) { c.extra[c.nextra][k] = u[k]; k++; } c.extra[c.nextra][k] = 0; c.nextra++;
            noticias_pon_conf(&c); put(o, cap, &p, "Canal anadido (sale en Portada).\n"); return 1;
        }
        if (pal(v, "quitar")) {
            const char *u = tras(v); int i = 0; while (*u >= '0' && *u <= '9') i = i * 10 + (*u++ - '0');
            if (i < 1 || i > c.nextra) { put(o, cap, &p, "noticias: no hay un canal con ese numero\n"); return 1; }
            for (int k = i - 1; k + 1 < c.nextra; k++) scpy(c.extra[k], c.extra[k + 1], NT_FURL);
            c.nextra--; noticias_pon_conf(&c); put(o, cap, &p, "Canal quitado.\n"); return 1;
        }
        for (int i = 0; i < c.nextra; i++) { putd(o, cap, &p, i + 1); put(o, cap, &p, ". "); put(o, cap, &p, c.extra[i]); put(o, cap, &p, "\n"); }
        if (!c.nextra) put(o, cap, &p, "Sin canales propios. noticias fuente anadir <url del RSS>\n");
        return 1;
    }
    if (pal(a, "leer")) {                                          /* un canal guardado en un archivo, por el lector aislado */
        const char *ruta = tras(a);
        uint32_t L = 0; char *x = vfs_read_alloc(ruta, &L);
        if (!x) { put(o, cap, &p, "noticias: no se puede leer "); put(o, cap, &p, ruta); put(o, cap, &p, "\n"); return 1; }
        struct nt_item *it = (struct nt_item *)kmalloc(30 * sizeof *it);
        int n = it ? rss_aislado(x, L, it, 30, "") : -1;
        kfree(x);
        if (n < 0) { put(o, cap, &p, "noticias: el lector no ha podido con ese archivo\n"); if (it) kfree(it); return 1; }
        n = nt_limpia(it, n);
        put(o, cap, &p, "Leidos (en ring 3): "); putd(o, cap, &p, n); put(o, cap, &p, "\n");
        int64_t ya = noticias_ahora();
        for (int i = 0; i < n; i++) { char h[24]; nt_hace(ya, it[i].t, h, sizeof h);
            put(o, cap, &p, "  "); putd(o, cap, &p, i + 1); put(o, cap, &p, ". "); put(o, cap, &p, it[i].tit); put(o, cap, &p, " | "); put(o, cap, &p, it[i].fuente);
            put(o, cap, &p, " | "); put(o, cap, &p, h[0] ? h : "sin fecha"); put(o, cap, &p, " | "); put(o, cap, &p, it[i].url[0] ? it[i].url : "sin enlace"); put(o, cap, &p, "\n"); }
        kfree(it);
        return 1;
    }
    if (pal(a, "busca") || pal(a, "buscar")) { (void)noticias_busca_espera(tras(a), 1, o, cap); return 1; }   /* SOMA_433_NOTICIAS_IA */
    int resumen = pal(a, "resumen"), guardar = pal(a, "guardar");
    const char *nom = (resumen || guardar) ? tras(a) : a;
    int cat = *nom ? nt_cat_busca(nom) : NTC_PORTADA;
    if (cat < 0) { put(o, cap, &p, "noticias: categoria desconocida: "); put(o, cap, &p, nom); put(o, cap, &p, "\n"); return 1; }
    if (guardar) { char m[200]; noticias_guarda(cat, m, sizeof m); put(o, cap, &p, m); put(o, cap, &p, "\n"); return 1; }
    noticias_carga(cat, 0);
    int st = espera(cat, 0, 30000);
    struct nt_vista v; noticias_vista(cat, &v);
    put(o, cap, &p, nt_cat_nombre(cat)); put(o, cap, &p, ": ");
    if (st == NTE_CARGANDO) { put(o, cap, &p, "sigue cargando...\n"); return 1; }
    if (v.estado == NTE_ERROR || !v.n) { put(o, cap, &p, v.err[0] ? v.err : "sin noticias"); put(o, cap, &p, "\n"); return 1; }
    putd(o, cap, &p, v.n); put(o, cap, &p, " titulares\n");
    if (!resumen) { lista(cat, o, cap, &p, 12); return 1; }
    noticias_resume(cat);
    st = espera(cat, 1, 300000);
    noticias_vista(cat, &v);
    if (v.res_estado != NTE_BIEN) { put(o, cap, &p, "Sin resumen: "); put(o, cap, &p, v.res_err[0] ? v.res_err : "el modelo no ha respondido"); put(o, cap, &p, "\n"); lista(cat, o, cap, &p, 12); return 1; }
    char *r = (char *)kmalloc(NT_RES); if (!r) return 1;
    noticias_resumen(cat, r, NT_RES); put(o, cap, &p, r); put(o, cap, &p, "\n"); kfree(r);
    return 1;
}

/* ---------------------------------------------------------------- SOMA_367_NOTICIAS_ORBE: respuesta para el orbe y el agente */
static int igual_pliegue(const char *a, const char *b)
{
    char x[80], y[80]; uint32_t i = 0, j = 0;
    for (; *a && i + 1 < sizeof x; a++) x[i++] = (*a >= 'A' && *a <= 'Z') ? (char)(*a + 32) : *a;
    for (; *b && j + 1 < sizeof y; b++) y[j++] = (*b >= 'A' && *b <= 'Z') ? (char)(*b + 32) : *b;
    x[i] = 0; y[j] = 0;
    if (i != j) return 0;
    for (uint32_t k = 0; k < i; k++) if (x[k] != y[k]) return 0;
    return 1;
}
static void cabecera(char *o, uint32_t cap, uint32_t *p, int cat, const char *lugar, int n)
{
    put(o, cap, p, "**Noticias \302\267 "); put(o, cap, p, nt_cat_nombre(cat));
    if (lugar && lugar[0]) { put(o, cap, p, " ("); put(o, cap, p, lugar); put(o, cap, p, ")"); }
    put(o, cap, p, "** \342\200\224 de la aplicaci\303\263n Noticias, "); putd(o, cap, p, n); put(o, cap, p, " titulares.\n\n");
}
/* un lugar que no es el de la configuracion: se consulta una vez, sin tocar Local */
static int responde_puntual(const char *lugar, char *o, uint32_t cap)
{
    uint32_t p = 0; char url[NT_URL], err[120]; err[0] = 0;
    if (!nt_cat_url(NTC_LOCAL, lugar, url, sizeof url)) { put(o, cap, &p, "No s\303\251 buscar noticias de ese lugar."); return 0; }
    if (!hay_red()) { put(o, cap, &p, "Sin conexi\303\263n a Internet: no puedo traer las noticias."); return 0; }
    struct nt_item *it = (struct nt_item *)kmalloc(NT_TMP * sizeof *it);
    if (!it) return 0;
    int n = baja_canal(url, it, NT_TMP, err, sizeof err);
    if (n <= 0) { put(o, cap, &p, "No he podido traer las noticias de "); put(o, cap, &p, lugar); put(o, cap, &p, ": "); put(o, cap, &p, err); kfree(it); return 0; }
    n = nt_limpia(it, n); if (n > 25) n = 25;
    uint32_t pc = 2048u + (uint32_t)n * (NT_TIT + NT_URL + NT_FTE + NT_DESC + 64u), q = 0;
    char *pr = (char *)kmalloc(pc), *r = (char *)kmalloc(NT_RES);
    if (!pr || !r) { if (pr) kfree(pr); if (r) kfree(r); kfree(it); return 0; }
    put(pr, pc, &q, "Categoria: Local ("); put(pr, pc, &q, lugar); put(pr, pc, &q, ")");
    pon_fecha(pr, pc, &q); put(pr, pc, &q, "\n\nTitulares:\n"); pon_titulares(pr, pc, &q, it, n);
    llm_trace_tag("noticias");
    int ok = llm_chat_texto(SYS_RES, pr, 0, r, NT_RES, 300000u);   /* SOMA_565_IA_SIN_RAZONAR */
    cabecera(o, cap, &p, NTC_LOCAL, lugar, n);
    if (ok == 1) put(o, cap, &p, r);
    else {
        put(o, cap, &p, "(Sin resumen: el modelo no ha respondido. Los titulares:)\n");
        int64_t ya = noticias_ahora();
        for (int i = 0; i < n && i < 10; i++) { char h[24]; nt_hace(ya, it[i].t, h, sizeof h); put(o, cap, &p, "- "); put(o, cap, &p, it[i].tit); put(o, cap, &p, " ("); put(o, cap, &p, it[i].fuente); if (h[0]) { put(o, cap, &p, ", "); put(o, cap, &p, h); } put(o, cap, &p, ")\n"); }
    }
    kfree(pr); kfree(r); kfree(it);
    return 1;
}
int noticias_responde(int cat, const char *lugar, char *o, uint32_t cap)
{
    uint32_t p = 0; if (cap) o[0] = 0;
    if (!cat_ok(cat)) cat = NTC_PORTADA;
    struct nt_conf c; noticias_conf(&c);
    if (cat == NTC_LOCAL && lugar && lugar[0] && !igual_pliegue(lugar, c.lugar)) return responde_puntual(lugar, o, cap);
    if (cat == NTC_LOCAL && !c.lugar[0]) { put(o, cap, &p, "Para las noticias locales necesito tu ciudad o tu provincia: preg\303\272ntame por ejemplo \302\253noticias de Le\303\263n\302\273, o d\303\255mela en la aplicaci\303\263n Noticias (Local)."); return 0; }
    noticias_carga(cat, 0);
    int st = espera(cat, 0, 30000);
    struct nt_vista v; noticias_vista(cat, &v);
    if (st == NTE_CARGANDO) { put(o, cap, &p, "Las noticias siguen cargando: vuelve a preguntarme en un momento."); return 0; }
    if (v.estado == NTE_ERROR || !v.n) { put(o, cap, &p, "No he podido traer las noticias: "); put(o, cap, &p, v.err[0] ? v.err : "no hay titulares."); return 0; }
    struct cat_est *e = &g_cat[cat];
    int fresco = e->res && e->res_estado == NTE_BIEN && e->res_t >= e->cargada && timer_get_uptime_ms() - e->res_t < NT_FRESCO_MS;
    if (!fresco) { noticias_resume(cat); st = espera(cat, 1, 300000); noticias_vista(cat, &v); }
    cabecera(o, cap, &p, cat, cat == NTC_LOCAL ? c.lugar : 0, v.n);
    if (e->res && (fresco || v.res_estado == NTE_BIEN)) {
        char *r = (char *)kmalloc(NT_RES);
        if (r) { noticias_resumen(cat, r, NT_RES); put(o, cap, &p, r); kfree(r); }
    } else {
        put(o, cap, &p, "(Sin resumen: "); put(o, cap, &p, v.res_err[0] ? v.res_err : "el modelo no ha respondido"); put(o, cap, &p, ". Los titulares:)\n");
        lista(cat, o, cap, &p, 10);
    }
    put(o, cap, &p, "\n\n_Todos los titulares, en la aplicaci\303\263n Noticias._");
    return 1;
}
