/* SOMA_PARCHE_NAVEGADOR: pagina web viva (red, HTML, CSS, scripts, maquetacion, imagenes, formularios, navegacion, interaccion). */
#include "web_page.h"
static int pag_viva(const struct wpage *p);                        /* web_ventanas.inc */
#include "web_fault.h"
#include "console.h"
#ifndef SOMA_WEB_PERF_LOG
#define SOMA_WEB_PERF_LOG 0
#endif
#include "web_async_151.h" /* SOMA_151_ASYNC_IMAGES */
#include "web_fluido_152.h" /* SOMA_152D */
#if SOMA_WEB_ASYNC_IMAGES
#include "thread.h"
#include "acct.h"
#endif
#include "web_raster_150.h" /* SOMA_150_WEB_RASTER */
#include "web_browser_transport.h" /* SOMA_143A_BROWSER_NET */
#include "web_ua.h"
#include "web_img.h"
#include "web_px.h"
#include "web_font.h"
#include "web_tipo.h"   /* SOMA_289_VISOR */
#include "web_cors.h"   /* SOMA_390_NAVEGADOR_ORIGEN */

#define WP_MAX_HTML (web_big_mem() ? (16u << 20) : (3u << 20))   /* SOMA_1117: eran 3 MB: de lo que pasara, la pagina se quedaba a medias */
#define WP_MAX_ADJ (3u << 20)
#define WP_MAX_FOTO (web_big_mem() ? (96u << 20) : (16u << 20))   /* SOMA_1117_FOTOS: eran 8 MB y 10 segundos en total: de una foto grande se veia solo la franja que habia llegado */
#define WP_MAX_RES (2u << 20)
/* SOMA_842_SCRIPTS_GRANDES: un script (y lo que pide fetch/XHR) puede ser mucho mayor que una hoja de estilo: el modulo base de YouTube
 * pasa de 2 MiB y llegaba cortado, con un SyntaxError "cadena sin cerrar" al final. */
#define WP_MAX_SCRIPT (web_big_mem() ? (16u << 20) : (6u << 20))
#define WP_MAX_CSS (web_big_mem() ? (12u << 20) : (4u << 20))   /* SOMA_992: era 1 MB; la hoja de YouTube son 3,8 */
#define WP_MAX_FETCH  (web_big_mem() ? (96u << 20) : (6u << 20))   /* SOMA_1118: eran 24: una pagina que baja un video o un archivo grande fallaba */
#define WP_IMG_BUDGET (web_img_budget())   /* SOMA_188: 192 MiB con memoria grande (portales de noticias pasaban de 20) */
#define WP_IMG_STORE_PIX (1024u * 768u)     /* SOMA_PARCHE_028_UI: una imagen se guarda con hasta ~0,8 Mpx (la pagina rara vez la muestra mayor) */
#define WP_IMG_MAX_PIXELS (2200u * 1600u)
#define WP_MAX_IMGS 3000      /* SOMA_1008: eran 160: en una portada larga, las demas no salian nunca */
#define WP_LOAD_BUDGET_MS 40000u
#define WP_MAX_SVG 256                   /* SOMA_180: antes 96 y 48 KiB */
#define WP_SVG_MAX_BYTES (256u * 1024u)
int wi_grande(void) { return web_big_mem(); }                         /* SOMA_1117 */
struct wp_svg { uint32_t hash; char *markup; uint32_t len; uint32_t color; };

__attribute__((weak)) int wp_fs_read(const char *path, char **out, uint32_t *len) { (void)path; *out = 0; *len = 0; return -1; }
__attribute__((weak)) void wp_log(int level, const char *msg) { (void)level; (void)msg; }
/* SOMA_187A: ultimos avisos y errores del navegador y de los scripts, visibles en about:log (diagnostico en el portatil, sin puerto serie) */
#define WLOG_N 160                      /* SOMA_827_CONSOLA: eran 48; ahora tambien console.log (nivel 0), para la consola */
static char s_wlog[WLOG_N][180]; static uint8_t s_wlog_lv[WLOG_N]; static uint32_t s_wlog_n;
static void wlog(int level, const char *msg);
/* SOMA_842: un script que llego incompleto no se ejecuta (daria un SyntaxError engañoso al final); se dice por que */
static int script_cortado(const struct wn_resp *rs, const char *u)
{
    if (!rs->corte) return 0;
    char m[180]; uint32_t k = wu_copy(m, rs->corte == WN_CORTE_TAMANO ? "script demasiado grande, no se ejecuta: " : rs->corte == WN_CORTE_TIEMPO ? "script cortado (tiempo agotado), no se ejecuta: " : "script cortado (la conexion se rompio), no se ejecuta: ", sizeof m);
    wu_copy(m + k, u ? u : "", sizeof m - k); wlog(2, m);
    return 1;
}
static void wlog(int level, const char *msg)
{
    if (msg && level >= 0) { uint32_t i = s_wlog_n++ % WLOG_N; wu_copy(s_wlog[i], msg, sizeof s_wlog[i]); s_wlog_lv[i] = (uint8_t)level; }
    wp_log(level, msg);
}
/* SOMA_827_CONSOLA: lo apuntado desde el numero `desde`: una linea por mensaje, "nivel<TAB>texto". *hasta: el numero siguiente */
uint32_t wp_consola(uint32_t desde, char *o, uint32_t cap, uint32_t *hasta)
{
    uint32_t p = 0, n = s_wlog_n, i = desde;
    if (n - i > WLOG_N) i = n - WLOG_N;
    for (; i < n && p + 190 < cap; i++) {
        uint32_t k = i % WLOG_N; o[p++] = (char)('0' + (s_wlog_lv[k] > 9 ? 9 : s_wlog_lv[k])); o[p++] = '\t';
        for (const char *m = s_wlog[k]; *m && p + 2 < cap; m++) o[p++] = (*m == '\n' || *m == '\t') ? ' ' : *m;
        o[p++] = '\n';
    }
    if (cap) o[p < cap ? p : cap - 1] = 0;
    if (hasta) *hasta = i;
    return p;
}

void wd_decode_entities(const char *s, uint32_t n, struct wb *out);

static uint64_t now_ms(void) { return web_now_ms(); }

/* ------------------------------------------------------------ almacenamiento web (localStorage persistente en memoria, sessionStorage por pagina) */
/* SOMA_961_GALLETAS: antes 160 claves para todas las webs juntas, 2 MiB en total y la clave cortada a unos 80 caracteres: una aplicacion
 * que guarda ahi su sesion la perdia sin saberlo. Ahora crece, con el limite de la copia que guarda el nucleo (W3_SAVE_MAX), y al
 * llenarse da el error de siempre (QuotaExceededError) */
#define ST_MAX_N 6000
#define ST_MAX_B (3500u << 10)
#define ST_MAX_K 1100
struct wp_store { char **k, **v; int n, cap; uint32_t bytes; };
static int store_sitio(struct wp_store *s)
{
    if (s->n < s->cap) return 1;
    if (s->n >= ST_MAX_N) return 0;
    int c = s->cap ? s->cap * 2 : 32; char **k = (char **)kmalloc(sizeof *k * (uint32_t)c), **v = (char **)kmalloc(sizeof *v * (uint32_t)c);
    if (!k || !v) { if (k) kfree(k); if (v) kfree(v); return 0; }
    if (s->n) { memcpy(k, s->k, sizeof *k * (uint32_t)s->n); memcpy(v, s->v, sizeof *v * (uint32_t)s->n); }
    if (s->k) kfree(s->k);
    if (s->v) kfree(s->v);
    s->k = k; s->v = v; s->cap = c; return 1;
}
static struct wp_store g_local;
static uint32_t g_store_gen;                        /* SOMA_203: cambia con cada escritura en localStorage o sessionStorage */

static char *sdup_n(const char *s, uint32_t n) { char *p = (char *)kmalloc(n + 1); if (p) { memcpy(p, s, n); p[n] = 0; } return p; }
static char *sdup(const char *s) { uint32_t n = wu_strlen(s); char *p = (char *)kmalloc(n + 1); if (p) memcpy(p, s, n + 1); return p; }
static void store_clear(struct wp_store *s) { for (int i = 0; i < s->n; i++) { kfree(s->k[i]); kfree(s->v[i]); } s->n = 0; s->bytes = 0; }

static const char *store_op(struct wp_store *s, const char *origin, const char *key, const char *val, int op)
{
    char full[ST_MAX_K]; uint32_t ol = wu_strlen(origin); if (ol > 120) ol = 120;
    memcpy(full, origin, ol); full[ol++] = 1; full[ol] = 0;      /* SOMA_961: faltaba el 0 final: length y clear miraban lo que hubiera en la pila */
    if (op == 5) { static char t[16]; int c = 0; for (int i = 0; i < s->n; i++) c += wu_starts(s->k[i], full); wu_itoa(c, t); return t; }   /* cuantas */
    if (op == 1 || op == 2 || op == 3) g_store_gen++;       /* SOMA_203 */
    if (op == 3) {                                  /* clear: solo las claves de este origen */
        for (int i = s->n - 1; i >= 0; i--) if (wu_starts(s->k[i], full) ) { s->bytes -= wu_strlen(s->k[i]) + wu_strlen(s->v[i]); kfree(s->k[i]); kfree(s->v[i]); s->n--; s->k[i] = s->k[s->n]; s->v[i] = s->v[s->n]; }
        return 0;
    }
    if (op == 4) {                                  /* key(i) */
        int want = wu_atoi(key), c = 0;
        for (int i = 0; i < s->n; i++) if (wu_starts(s->k[i], full)) { if (c++ == want) return s->k[i] + ol; }
        return 0;
    }
    wu_copy(full + ol, key, sizeof full - ol);
    int idx = -1; for (int i = 0; i < s->n; i++) if (wu_streq(s->k[i], full)) { idx = i; break; }
    if (op == 0) return idx >= 0 ? s->v[idx] : 0;
    if (op == 2) { if (idx >= 0) { s->bytes -= wu_strlen(s->k[idx]) + wu_strlen(s->v[idx]); kfree(s->k[idx]); kfree(s->v[idx]); s->n--; s->k[idx] = s->k[s->n]; s->v[idx] = s->v[s->n]; } return 0; }
    /* set */
    uint32_t vl = wu_strlen(val);
    if (vl > ST_MAX_B || wu_strlen(key) + ol + 1 >= sizeof full) return 0;
    if (idx >= 0) { char *nv = sdup(val); if (!nv) return 0; s->bytes = s->bytes - wu_strlen(s->v[idx]) + vl; kfree(s->v[idx]); s->v[idx] = nv; return 0; }
    if (s->bytes + vl > ST_MAX_B || !store_sitio(s)) return 0;
    char *nk = sdup(full), *nv = sdup(val); if (!nk || !nv) { if (nk) kfree(nk); if (nv) kfree(nv); return 0; }
    s->k[s->n] = nk; s->v[s->n] = nv; s->n++; s->bytes += wu_strlen(nk) + vl;
    return 0;
}

/* SOMA_203: copia de localStorage y sessionStorage para que el navegador aislado los conserve si su proceso se cae.
 * Formato: por cada almacen, u32 n y n veces { u32 lk, u32 lv, clave, valor }. Al importar se comprueba cada longitud. */
uint32_t wp_store_gen(void) { return g_store_gen; }
static void store_put(const struct wp_store *s, struct wb *o)
{
    uint32_t n = s ? (uint32_t)s->n : 0; wb_addn(o, (const char *)&n, 4);
    for (uint32_t i = 0; i < n; i++) { uint32_t lk = wu_strlen(s->k[i]), lv = wu_strlen(s->v[i]); wb_addn(o, (const char *)&lk, 4); wb_addn(o, (const char *)&lv, 4); wb_addn(o, s->k[i], lk); wb_addn(o, s->v[i], lv); }
}
void wp_store_export(const struct wpage *p, struct wb *o) { store_put(&g_local, o); store_put(p ? p->ss : 0, o); }
static int store_get(struct wp_store *s, const uint8_t *d, uint32_t len, uint32_t *pos)
{
    uint32_t n; if (len - *pos < 4) return -1;
    memcpy(&n, d + *pos, 4); *pos += 4; if (n > ST_MAX_N) return -1;
    for (uint32_t i = 0; i < n; i++) {
        uint32_t lk, lv; if (len - *pos < 8) return -1;
        memcpy(&lk, d + *pos, 4); memcpy(&lv, d + *pos + 4, 4); *pos += 8;
        if (lk == 0 || lk >= ST_MAX_K || lv > ST_MAX_B || len - *pos < lk || len - *pos - lk < lv) return -1;
        const char *ks = (const char *)d + *pos, *vs = ks + lk; *pos += lk + lv;
        if (!s || s->bytes + lk + lv > ST_MAX_B || !store_sitio(s)) continue;
        char *nk = (char *)kmalloc(lk + 1), *nv = (char *)kmalloc(lv + 1);
        if (!nk || !nv) { if (nk) kfree(nk); if (nv) kfree(nv); return -1; }
        memcpy(nk, ks, lk); nk[lk] = 0; memcpy(nv, vs, lv); nv[lv] = 0;
        if (wu_strlen(nk) != lk || wu_strlen(nv) != lv) { kfree(nk); kfree(nv); continue; }      /* con ceros dentro: no es nuestro */
        s->k[s->n] = nk; s->v[s->n] = nv; s->n++; s->bytes += lk + lv;
    }
    return 0;
}
int wp_store_import(struct wpage *p, const void *data, uint32_t len)
{
    uint32_t pos = 0; const uint8_t *d = (const uint8_t *)data;
    if (!p) return -1;
    if (!p->ss) { p->ss = (struct wp_store *)kmalloc(sizeof *p->ss); if (!p->ss) return -1; memset(p->ss, 0, sizeof *p->ss); }
    store_clear(&g_local); store_clear(p->ss);
    if (store_get(&g_local, d, len, &pos) || store_get(p->ss, d, len, &pos)) return -1;
    return 0;
}

/* ------------------------------------------------------------ URL / texto */
static int is_scheme_char(int c) { return wu_isalnum(c) || c == '+' || c == '-' || c == '.'; }
static int has_scheme(const char *u)
{
    const char *p = u; if (!wu_isalpha(*p)) return 0;
    while (is_scheme_char(*p)) p++;
    if (*p != ':') return 0;
    if (p - u == 1) return 0;                                         /* "c:" */
    const char *q = p + 1;                                            /* host:puerto no es un esquema */
    if (wu_isdigit(*q)) { while (wu_isdigit(*q)) q++; if (*q == 0 || *q == '/' || *q == '?' || *q == '#') return 0; }
    return 1;
}
static void pct_enc(struct wb *o, const char *s, int plus_space)
{
    static const char hx[] = "0123456789ABCDEF";
    for (; *s; s++) {
        unsigned char c = (unsigned char)*s;
        if (wu_isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~' || c == '*') wb_addc(o, (char)c);
        else if (c == ' ' && plus_space) wb_addc(o, '+');
        else { wb_addc(o, '%'); wb_addc(o, hx[c >> 4]); wb_addc(o, hx[c & 15]); }
    }
}
/* Normaliza lo escrito en la barra de direcciones. *implicit = 1 si se anadio el esquema. */
static void norm_url(const char *in, char *out, uint32_t max, int *implicit)
{
    while (*in == ' ' || *in == '\t') in++;
    uint32_t n = wu_strlen(in); while (n && (in[n - 1] == ' ' || in[n - 1] == '\t' || in[n - 1] == '\n' || in[n - 1] == '\r')) n--;
    char t[WN_URL_MAX]; wu_copyn(t, in, n, sizeof t);
    *implicit = 0;
    if (!t[0]) { out[0] = 0; return; }
    if (has_scheme(t)) { wu_copy(out, t, max); return; }
    if (t[0] == '/' && t[1] != '/') { wu_copy(out, "file://", max); uint32_t l = wu_strlen(out); wu_copy(out + l, t, max - l); return; }
    if (t[0] == '/' && t[1] == '/') { wu_copy(out, "https:", max); uint32_t l = wu_strlen(out); wu_copy(out + l, t, max - l); return; }
    if (t[0] == '#' || t[0] == '?') { wu_copy(out, t, max); return; }
    int dot = 0, sp = 0; for (const char *q = t; *q && *q != '/'; q++) if (*q == '.') dot = 1; for (const char *q = t; *q; q++) if (*q == ' ') sp = 1;
    int local = wu_startsi(t, "localhost") || wu_startsi(t, "10.") || wu_startsi(t, "192.168.") || wu_startsi(t, "127.");
    if (!sp && (dot || local || wu_find(t, ":"))) {
        const char *pre = local || wu_find(t, ":") ? "http://" : "https://";
        struct wb b = {0}; wb_add(&b, pre);
        for (const char *q = t; *q; q++) { if ((unsigned char)*q > 126 || *q == ' ') { char e[4] = { '%', "0123456789ABCDEF"[(*q >> 4) & 15], "0123456789ABCDEF"[*q & 15], 0 }; wb_add(&b, e); } else wb_addc(&b, *q); }
        wu_copy(out, b.p ? b.p : "", max); wb_free(&b); *implicit = 1; return;
    }
    /* texto libre: busqueda (version HTML sin JavaScript) */
    struct wb b = {0}; wb_add(&b, "https://html.duckduckgo.com/html/?q="); pct_enc(&b, t, 1);
    wu_copy(out, b.p ? b.p : "", max); wb_free(&b);
}
static void html_escape(struct wb *o, const char *s, uint32_t n)
{
    for (uint32_t i = 0; i < n; i++) {
        char c = s[i];
        if (c == '<') wb_add(o, "&lt;"); else if (c == '>') wb_add(o, "&gt;"); else if (c == '&') wb_add(o, "&amp;"); else if (c == '"') wb_add(o, "&quot;"); else wb_addc(o, c);
    }
}
static void set_status(struct wpage *p, int kind, const char *msg) { p->status_kind = kind; wu_copy(p->status, msg, sizeof p->status); }
/* SOMA_1008_DATOS: una direccion data: larga (una imagen o un script metidos en la propia pagina) no cabe en los WN_URL_MAX que tienen las direcciones: se
 * cortaba y la imagen no salia. Se guarda aparte y por dentro circula un nombre corto: data:tipo;larga=numero, */
#define LARGA_MIN (WN_URL_MAX / 2)
#define LARGA_N 512
#define LARGA_MEM (64u << 20)
struct larga { char *s; const char *de; uint32_t n, id, h, vale; uint64_t uso; };      /* SOMA_1299: de vale mientras wd_cad_sueltas sea vale */
static struct larga *g_lg; static uint32_t g_lg_id, g_lg_mem; static uint64_t g_lg_t;
static uint32_t larga_h(const char *s, uint32_t n) { uint32_t h = n * 2654435761u, d = n / 61 + 1; for (uint32_t i = 0; i < n; i += d) h = (h ^ (uint8_t)s[i]) * 16777619u; return (h ^ (uint8_t)s[n - 1]) * 16777619u; }      /* a saltos: solo para descartar */
static int larga_dice(struct larga *e, char *out, uint32_t max);
static int larga_mete(const char *s, uint32_t n, char *out, uint32_t max)
{
    if (!g_lg) { g_lg = (struct larga *)kmalloc(sizeof *g_lg * LARGA_N); if (!g_lg) return 0; memset(g_lg, 0, sizeof *g_lg * LARGA_N); }
    uint32_t h = larga_h(s, n); struct larga *e = 0;
    for (int i = 0; i < LARGA_N && !e; i++) if (g_lg[i].s && g_lg[i].n == n && g_lg[i].h == h && !memcmp(g_lg[i].s, s, n)) e = &g_lg[i];
    if (!e) {
        for (;;) { e = &g_lg[0]; for (int i = 1; i < LARGA_N; i++) if (!g_lg[i].s ? e->s != 0 : e->s && g_lg[i].uso < e->uso) e = &g_lg[i];
            if (!e->s && g_lg_mem + n <= LARGA_MEM) break;
            if (!e->s) { e = 0; for (int i = 0; i < LARGA_N; i++) if (g_lg[i].s && (!e || g_lg[i].uso < e->uso)) e = &g_lg[i]; if (!e) break; }
            g_lg_mem -= e->n; kfree(e->s); memset(e, 0, sizeof *e); }
        if (!e || !(e->s = (char *)kmalloc(n + 1))) return 0;
        memcpy(e->s, s, n); e->s[n] = 0; e->n = n; e->h = h; e->id = ++g_lg_id; g_lg_mem += n;
    }
    e->de = 0; return larga_dice(e, out, max);
}
static int larga_dice(struct larga *e, char *out, uint32_t max)
{
    const char *s = e->s; const uint32_t n = e->n; e->uso = ++g_lg_t;
    uint32_t k = 0; while (k < n && s[k] != ',' && s[k] != ';' && k < 80) k++;
    char b[128]; wu_copyn(b, s, k, sizeof b); k = wu_strlen(b); wu_copy(b + k, ";larga=", sizeof b - k); k = wu_strlen(b); k += (uint32_t)wu_itoa((int)e->id, b + k); b[k++] = ','; b[k] = 0; wu_copy(out, b, max); return 1;
}
/* SOMA_1299_IMAGENES: el src de una imagen incrustada de 2 MB se recorria entero para encontrarla cada vez que se pintaba o se usaba en un drawImage: 4 ms. La de un atributo
 * que sigue en su sitio se reconoce por su direccion */
static int larga_ya(struct wpage *p, const char *s, char *out, uint32_t max)
{
    const uint32_t n = wd_cad_largo(p->doc, s); if (n < LARGA_MIN) return 0;
    if (g_lg) for (int i = 0; i < LARGA_N; i++) if (g_lg[i].s && g_lg[i].de == s && g_lg[i].n == n && g_lg[i].vale == wd_cad_sueltas) return larga_dice(&g_lg[i], out, max);
    if (!wu_strnieq(s, "data:", 5) || !larga_mete(s, n, out, max)) return 0;
    for (int i = 0; i < LARGA_N; i++) if (g_lg[i].s && g_lg[i].uso == g_lg_t) { g_lg[i].de = s; g_lg[i].vale = wd_cad_sueltas; }
    return 1;
}
static int larga_pon(const char *s, uint32_t n, char *out, uint32_t max) { return n >= LARGA_MIN && wu_strnieq(s, "data:", 5) ? larga_mete(s, n, out, max) : 0; }     /* 0: no hace falta (o no hay memoria) */
static const char *larga_ve(const char *u)                                /* la entera; la misma u si no es de estas */
{
    const char *q = wu_starts(u, "data:") && g_lg ? wu_find(u, ";larga=") : 0; if (!q) return u;
    uint32_t id = (uint32_t)wu_atoi(q + 7); for (int i = 0; i < LARGA_N; i++) if (g_lg[i].s && g_lg[i].id == id) return g_lg[i].s;
    return u;
}
/* SOMA_1011: blob:soma/n: lo que un script tiene en la mano (una foto recien elegida, un dibujo). Se le pide y queda como un data: largo */
static int blob_url(struct wpage *p, const char *ref, char *out, uint32_t max)
{
    static struct { const void *js; uint32_t n; char c[128]; } H[64]; uint32_t n = (uint32_t)wu_atoi(ref + 10), k = n & 63; if (!p->js) return 0;
    if (H[k].js == p->js && H[k].n == n && larga_ve(H[k].c) != H[k].c) { wu_copy(out, H[k].c, max); return 1; }
    struct wb b = {0}; int ok = wjs_blob(p->js, ref, &b) && b.len && larga_mete(b.p, b.len, H[k].c, sizeof H[k].c); wb_free(&b); H[k].js = ok ? p->js : 0; H[k].n = n; if (ok) wu_copy(out, H[k].c, max);
    return ok;
}
static void abs_url(struct wpage *p, const char *ref, char *out, uint32_t max)
{
    if (!ref) { out[0] = 0; return; }
    while (wu_isspace(*ref)) ref++;
    if ((ref[0] | 32) == 'd' && larga_ya(p, ref, out, max)) return;
    if ((ref[0] | 32) == 'd' && ref[1] && ref[2] && ref[3] && ref[4] == ':' && larga_pon(ref, wu_strlen(ref), out, max)) return;
    if ((ref[0] | 32) == 'b' && wu_starts(ref, "blob:soma/") && blob_url(p, ref, out, max)) return;
    if (p->doc && p->doc->base[0]) { if (wn_url_resolve(p->doc->base, ref, out, max) == 0) return; }
    else if (p->url[0] && wn_url_resolve(p->url, ref, out, max) == 0) return;
    wu_copy(out, ref, max);
}
static int ext_is(const char *path, const char *ext)
{
    uint32_t n = wu_strlen(path), e = wu_strlen(ext);
    const char *q = wu_strchr(path, '?'); if (q) n = (uint32_t)(q - path);
    const char *h = wu_strchr(path, '#'); if (h && (uint32_t)(h - path) < n) n = (uint32_t)(h - path);
    return n >= e && wu_strnieq(path + n - e, ext, e);
}
static const char *guess_ctype(const char *path)
{
    if (ext_is(path, ".html") || ext_is(path, ".htm") || ext_is(path, ".xhtml")) return "text/html";
    if (ext_is(path, ".css")) return "text/css";
    if (ext_is(path, ".js") || ext_is(path, ".mjs")) return "application/javascript";
    if (ext_is(path, ".json")) return "application/json";
    if (ext_is(path, ".png")) return "image/png";
    if (ext_is(path, ".jpg") || ext_is(path, ".jpeg")) return "image/jpeg";
    if (ext_is(path, ".gif")) return "image/gif";
    if (ext_is(path, ".bmp")) return "image/bmp";
    if (ext_is(path, ".svg")) return "image/svg+xml";
    if (ext_is(path, ".webp")) return "image/webp";                       /* SOMA_289_VISOR */
    if (ext_is(path, ".pdf")) return "application/pdf";
    if (ext_is(path, ".tex") || ext_is(path, ".latex") || ext_is(path, ".ltx")) return "application/x-tex";
    if (ext_is(path, ".txt") || ext_is(path, ".md") || ext_is(path, ".c") || ext_is(path, ".h") || ext_is(path, ".soma")) return "text/plain";
    return "";
}

/* ------------------------------------------------------------ descarga de recursos (http, https, file, data) */
static int b64v(int c) { if (c >= 'A' && c <= 'Z') return c - 'A'; if (c >= 'a' && c <= 'z') return c - 'a' + 26; if (c >= '0' && c <= '9') return c - '0' + 52; if (c == '+' || c == '-') return 62; if (c == '/' || c == '_') return 63; return -1; }
static const char *larga_ve(const char *u);
static int load_data_url(const char *url, struct wn_resp *rs)
{
    url = larga_ve(url);
    const char *p = url + 5; const char *comma = wu_strchr(p, ',');
    if (!comma) return -1;
    int b64 = 0; char meta[100]; wu_copyn(meta, p, (uint32_t)(comma - p), sizeof meta);
    if (wu_findi(meta, ";base64")) b64 = 1;
    char *semi = (char *)wu_strchr(meta, ';'); if (semi) *semi = 0;
    wu_copy(rs->ctype, meta[0] ? meta : "text/plain", sizeof rs->ctype);
    const char *cs = wu_findi(comma - (comma - p) , "charset="); (void)cs;
    uint32_t n = wu_strlen(comma + 1); char *o = (char *)kmalloc(n + 1); if (!o) return -1; uint32_t k = 0;
    const char *s = comma + 1;
    if (b64) {
        uint32_t acc = 0; int bits = 0;
        for (; *s; s++) { int v = b64v((unsigned char)*s); if (*s == '%' && wu_ishex(s[1]) && wu_ishex(s[2])) { s += 2; continue; } if (v < 0) continue; acc = (acc << 6) | (uint32_t)v; bits += 6; if (bits >= 8) { bits -= 8; o[k++] = (char)((acc >> bits) & 255); } }
    } else {
        for (; *s; s++) { if (*s == '%' && wu_ishex(s[1]) && wu_ishex(s[2])) { o[k++] = (char)(wu_hexval(s[1]) * 16 + wu_hexval(s[2])); s += 2; } else o[k++] = *s; }
    }
    o[k] = 0; rs->body = o; rs->len = k; rs->status = 200; wu_copy(rs->final_url, url, 64); return 0;
}
/* SOMA_1334_PINZA: ampliar con dos dedos, como en una tableta: la pagina queda igual de colocada, mas grande, y se recorre desplazandola. Se consigue colocandola como si la
 * ventana midiera wp_pinza_pc por ciento de lo que mide, con el zoom subido lo mismo: en puntos de CSS la ventana no cambia (ni las consultas de medios, ni innerWidth), todo
 * sale wp_pinza_pc / 100 veces mayor y lo que no cabe se alcanza con el desplazamiento de siempre, a lo ancho y a lo alto. Es de todo el proceso, como el zoom. */
int wp_pinza_pc = 100; static int s_zoom_base = 100;
#define LVW(p) ((p)->marco_de || wp_pinza_pc == 100 ? (p)->vw : (int)((int64_t)(p)->vw * wp_pinza_pc / 100))
#define LVH(p) ((p)->marco_de || wp_pinza_pc == 100 ? (p)->vh : (int)((int64_t)(p)->vh * wp_pinza_pc / 100))
static void ancla_sigue(struct wpage *p, uint64_t now);      /* SOMA_1337_ANCLA */
/* SOMA_1335_FIJOS: una colocacion nueva hereda de la anterior donde estaba la ventana de colocar (lo fijo va con ella: ver web_layout.h) */
static void lv_pon(struct wpage *p, struct wlay *n, const struct wlay *vieja)
{
    n->fijo_on = !p->marco_de && wp_pinza_pc != 100; n->vis_w = p->vw; n->vis_h = p->vh;
    if (!n->fijo_on) return;
    n->scroll_x = p->sx; n->scroll_y = p->sy;
    if (vieja && vieja->fijo_on) { n->lvx = vieja->lvx; n->lvy = vieja->lvy; } else { n->lvx = p->sx; n->lvy = p->sy; }
}
static int load_file_url(const char *url, struct wn_resp *rs)
{
    const char *p = url; if (wu_startsi(p, "file:")) p += 5;
    while (p[0] == '/' && p[1] == '/') p++;
    char path[300]; wu_copy(path, p[0] == '/' ? p : p - 0, sizeof path);
    if (path[0] != '/') { char t[300]; wu_copy(t, "/", sizeof t); wu_copy(t + 1, path, sizeof t - 1); wu_copy(path, t, sizeof path); }
    uint32_t pn = wu_strlen(path); for (uint32_t i = 0; i < pn; i++) if (path[i] == '?' || path[i] == '#') { path[i] = 0; break; }
    char *buf = 0; uint32_t len = 0;
    if (wp_fs_read(path, &buf, &len) != 0 || !buf) { wu_copy(rs->err, "archivo no encontrado", sizeof rs->err); rs->status = 404; return -1; }
    rs->body = buf; rs->len = len; rs->status = 200; wu_copy(rs->ctype, guess_ctype(path), sizeof rs->ctype); wu_copy(rs->final_url, url, sizeof rs->final_url);
    return 0;
}
/* SOMA_191 (seguridad): frontera entre la web y los archivos locales. Antes cualquier pagina de internet podia leer cualquier archivo
 * del VFS (fetch("file:///etc/wifi.conf"), <script src="file:...">, <img>, hojas de estilo) y enviarlo fuera, y con
 * history.pushState podia ponerse la URL de otro sitio y leer sus cookies. Reglas:
 *   - un recurso local (file: o ruta absoluta) solo lo carga un documento local (file:, about: o la pagina vacia inicial);
 *   - una pagina web no navega a file: (enlaces, location, formularios); la barra de direcciones y el historial si pueden;
 *   - pushState/replaceState no salen del origen del documento. */
static int wp_url_is_local(const char *u) { if (!u) return 0; while (wu_isspace(*u)) u++; return wu_startsi(u, "file:") || u[0] == '/'; }
static int wp_doc_is_local(const struct wpage *p) { if (p->marco_de && !wu_startsi(p->url, "file:")) return p->marco_local && !wu_startsi(p->url, "http"); return !p->url[0] || wu_startsi(p->url, "file:") || wu_startsi(p->url, "about:"); }
static int wp_state_url_ok(const struct wpage *p, const char *url)
{
    if (wp_doc_is_local(p)) return wu_startsi(url, "file:") || wu_startsi(url, "about:");
    char a[320], b[320]; wn_url_origin(p->url, a, sizeof a); wn_url_origin(url, b, sizeof b);
    return a[0] && wu_streq(a, b);
}
static int load_res(struct wpage *p, const char *url, const char *method, const char *body, uint32_t blen, const char *ctype, int binary, uint32_t maxb, uint32_t tmo, struct wn_resp *rs);
/* Subrecursos pedidos por el CONTENIDO de la pagina (scripts, estilos, imagenes, fetch/XHR). La navegacion principal usa load_res. */
/* SOMA_347_NAVEGADOR_ICONOS: formatos de imagen que se piden. Desde el 180 SOMA dibuja WebP y SVG; las descargas seguian anunciando
 * solo PNG/JPEG/GIF y la pasarela convertia los SVG a PNG a su tamano de viewBox (se perdia que no tenian tamano propio). */
static int fmt180_off(void);
static const char *img_accept347(void)
{
    return fmt180_off() ? "image/png,image/jpeg,image/gif" : "image/webp,image/svg+xml,image/png,image/jpeg,image/gif,image/*;q=0.8";
}
#if defined(SOMA_WEBSVC)
#include "web_hcache.h"
#endif
#if defined(SOMA_WEBSVC) && defined(__x86_64__)
#define SOMA_PRECARGA 1                                             /* SOMA_1030_PRECARGA (web_precarga.inc) */
static int prec_coge(const struct wn_req *rq, struct wn_resp *rs, int *rc); static void prec_ojea(void *ud, const char *t, uint32_t n, const char *url);
#endif
#if defined(SOMA_WEBSVC)
/* SOMA_1105_CACHE: lo guardado que ya no vale se pregunta con su ETag o su fecha: si no ha cambiado, el servidor contesta sin cuerpo (304). Si ademas ha dicho que se puede
 * usar mientras tanto (stale-while-revalidate), se usa ya y se pregunta por detras */
int wdl_start(void (*fn)(void *), void *arg);
struct hc_luego { struct wn_req rq; char *url, *ref, *org, *acc, *dest, *cab, *doc, *mas; };
static int hc_pide(const struct wn_req *rq, struct wn_resp *rs, int espera);
static void hc_luego_job(void *a)
{
    struct hc_luego *l = (struct hc_luego *)a; struct wn_resp *rs = (struct wn_resp *)kmalloc(sizeof *rs); if (rs) { (void)hc_pide(&l->rq, rs, 0); wn_free(rs); kfree(rs); }
    kfree(l->url); kfree(l->ref); kfree(l->org); kfree(l->acc); kfree(l->dest); kfree(l->cab); kfree(l->doc); kfree(l->mas); kfree(l);
}
static void hc_por_detras(const struct wn_req *rq)
{
    struct hc_luego *l = (struct hc_luego *)kmalloc(sizeof *l); if (!l) return;
    memset(l, 0, sizeof *l); struct wn_req *q = &l->rq; *q = *rq; q->aborta = 0; q->vivo = 0; q->ojea = 0; q->fres = 0; q->method = 0;
    q->cab_pagina = l->cab = rq->cab_pagina ? sdup(rq->cab_pagina) : 0; q->origen_doc = l->doc = rq->origen_doc ? sdup(rq->origen_doc) : 0; q->quien_mas = l->mas = rq->quien_mas ? sdup(rq->quien_mas) : 0;      /* SOMA_1111: sec_modo es siempre un texto fijo */
    q->url = l->url = sdup(rq->url); q->referer = l->ref = rq->referer ? sdup(rq->referer) : 0; q->origin = l->org = rq->origin ? sdup(rq->origin) : 0; q->accept = l->acc = rq->accept ? sdup(rq->accept) : 0; q->sec_dest = l->dest = rq->sec_dest ? sdup(rq->sec_dest) : 0;
    if (!l->url || wdl_start(hc_luego_job, l) != 0) { kfree(l->url); kfree(l->ref); kfree(l->org); kfree(l->acc); kfree(l->dest); kfree(l->cab); kfree(l->doc); kfree(l->mas); kfree(l); }
}
/* SOMA_1111_FETCH_CACHE: quien escucha una respuesta segun llega (fetch) no tiene que enterarse del 304 con el que se ha comprobado lo guardado: con el 1105 la pagina recibia ese
 * 304 vacio en vez de su contenido, la segunda vez que pedia algo con ETag */
struct hc_oye { const struct wn_vivo *v; int calla; };
static void hc_oye_cab(void *ud, int st, const char *h, uint32_t n, const char *url) { struct hc_oye *o = (struct hc_oye *)ud; if (st == 304) o->calla = 1; else o->v->cab(o->v->ud, st, h, n, url); }
static void hc_oye_datos(void *ud, const char *d, uint32_t n) { struct hc_oye *o = (struct hc_oye *)ud; if (!o->calla) o->v->datos(o->v->ud, d, n); }
static uint32_t hc_h(const char *s, uint32_t por) { return s ? wu_hash(s, wu_strlen(s)) * por : 0; }
/* lo guardado lo pudo pedir otro (un <script>, otra pagina): sin permiso para leerlo, se pide a la red, y que lo diga el servidor */
static int hc_puede(const struct wn_req *rq, const struct wn_resp *rs)
{
    if (!rq->sec_modo || !wu_streq(rq->sec_modo, "cors") || !rq->origen_doc || !rq->origen_doc[0]) return 1;
    char o[160]; wn_url_origin(rs->final_url[0] ? rs->final_url : rq->url, o, sizeof o);
    return web_mismo_origen(rq->origen_doc, o) || web_cors_permite(rq->origen_doc, rs->acao, rs->acac, !rq->no_cookies && !rq->galletas_propias);
}
static int hc_pide(const struct wn_req *rq, struct wn_resp *rs, int espera)
{
    uint32_t quien = hc_h(rq->accept, 31u) + hc_h(rq->origin ? rq->origin : rq->sec_modo ? rq->origen_doc : 0, 7u) + hc_h(rq->sec_dest, 1u) + hc_h(rq->cab_pagina, 13u) + hc_h(rq->quien_mas, 17u);
    struct wn_fresca v, f; memset(&v, 0, sizeof v); memset(&f, 0, sizeof f); int k;
    if (rq->cache == 2) k = 0;
    else if (rq->cache == 3) k = whc_como_sea(rq->url, rq->want_binary, quien, rq->max_body, 0, &v) && (v.etag[0] || v.modif[0]) ? 3 : 0;
    else if (rq->cache >= 4) { k = whc_como_sea(rq->url, rq->want_binary, quien, rq->max_body, rs, 0); if (!k && rq->cache == 5) { memset(rs, 0, sizeof *rs); wu_copy(rs->err, "no esta guardada", sizeof rs->err); return -1; } }
    else k = whc_busca(rq->url, rq->want_binary, quien, rq->max_body, rs, &v);
    if ((k == 1 || k == 2) && !hc_puede(rq, rs)) { wn_free(rs); k = 0; }
    if (k == 1 || (k == 2 && espera)) { if (k == 2) hc_por_detras(rq); if (espera) return 0; wn_free(rs); return 0; }
    if (k == 2) wn_free(rs);
    struct wn_req q = *rq; q.fres = &f; if (k) { q.si_etag = v.etag; q.si_modif = v.modif; }
    struct hc_oye oye = { rq->vivo, 0 }; struct wn_vivo w = { &oye, hc_oye_cab, hc_oye_datos }; if (k && rq->vivo) q.vivo = &w;
    int rc = wb_network_fetch(&q, rs);
    if (rc == 0 && k && rs->status == 304) { wn_free(rs); if (whc_renueva(rq->url, rq->want_binary, quien, rq->max_body, &f, rs)) return 0; q.si_etag = q.si_modif = 0; q.vivo = rq->vivo; memset(&f, 0, sizeof f); rc = wb_network_fetch(&q, rs); }      /* la han echado entretanto: entera */
    if (rq->quien_mas) f.varia = 1;                                      /* SOMA_1111 */
    if (rc == 0 && !rs->corte) { if (f.visto && !rs->redirects) whc_pon(rq->url, rq->want_binary, quien, rs, &f); else whc_put(rq->url, rq->want_binary, rs); }   /* SOMA_842: lo cortado no se guarda */
    return rc;
}
#endif
/* la red, pasando por la cache de subrecursos (en el proceso del navegador) */
static int hc_red(const struct wn_req *rq, struct wn_resp *rs)
{
#if defined(SOMA_WEBSVC)
    /* SOMA_353_CACHE_HTTP: CSS, scripts, fuentes, imagenes y fetch/XHR GET que el servidor declara frescos (web_hcache.c) */
    int get = (!rq->method || !*rq->method || wu_streq(rq->method, "GET")) && !rq->body_len && !rq->extra_headers && !rq->via_gateway && !rq->no_redirect;
    if (!get || rq->cancel || rq->stream || rq->cache == 1) return wb_network_fetch(rq, rs);
    return hc_pide(rq, rs, 1);
#else
    return wb_network_fetch(rq, rs);
#endif
}
static int hc_fetch(const struct wn_req *rq, struct wn_resp *rs)
{
#if defined(SOMA_PRECARGA)
    int rc; if ((!rq->method || !*rq->method || wu_streq(rq->method, "GET")) && !rq->body_len && !rq->extra_headers && !rq->via_gateway && !rq->no_redirect && prec_coge(rq, rs, &rc)) return rc;      /* ya estaba pedida */
#endif
    return hc_red(rq, rs);
}
static int load_res_c(struct wpage *p, const char *url, const char *method, const char *body, uint32_t blen, const char *ctype, int binary, uint32_t maxb, uint32_t tmo, struct wn_resp *rs, int cached);
/* SOMA_390_NAVEGADOR_ORIGEN: lo que se pasa en `cached` de load_res_c */
#define WPF_CACHE  1     /* puede salir de la cache de subrecursos */
#define WPF_NAV    2     /* navegacion de la pagina (no es un subrecurso) */
#define WPF_CORS   4     /* fetch/XHR a otro origen: con la cabecera Origin y sin cookies... */
#define WPF_CRED   8     /* ...salvo que la pagina pida credenciales */
static int load_sub(struct wpage *p, const char *url, const char *method, const char *body, uint32_t blen, const char *ctype, int binary, uint32_t maxb, uint32_t tmo, struct wn_resp *rs)
{
    if (wp_url_is_local(url) && !wp_doc_is_local(p)) {
        memset(rs, 0, sizeof *rs); rs->status = 403; wu_copy(rs->err, "bloqueado: una pagina web no puede leer archivos locales", sizeof rs->err);
        wlog(1, "bloqueado: la pagina intento leer un archivo local");
        return -12;
    }
    return load_res_c(p, url, method, body, blen, ctype, binary, maxb, tmo, rs, WPF_CACHE);   /* SOMA_353: subrecurso: puede salir de la cache */
}
static int load_res(struct wpage *p, const char *url, const char *method, const char *body, uint32_t blen, const char *ctype, int binary, uint32_t maxb, uint32_t tmo, struct wn_resp *rs)
{
    return load_res_c(p, url, method, body, blen, ctype, binary, maxb, tmo, rs, WPF_NAV);
}
static int load_res_c(struct wpage *p, const char *url, const char *method, const char *body, uint32_t blen, const char *ctype, int binary, uint32_t maxb, uint32_t tmo, struct wn_resp *rs, int cached)
{
    memset(rs, 0, sizeof *rs);
    if (wu_startsi(url, "data:")) return load_data_url(url, rs);
    if (wu_startsi(url, "file:") || url[0] == '/') return load_file_url(url, rs);
    if (!wu_startsi(url, "http://") && !wu_startsi(url, "https://")) { wu_copy(rs->err, "protocolo no soportado", sizeof rs->err); return -11; }
    struct wn_req rq; memset(&rq, 0, sizeof rq);
    rq.url = url; rq.method = method; rq.body = body; rq.body_len = blen; rq.ctype = ctype; rq.referer = p->url; rq.timeout_ms = tmo; rq.sigue = 1; rq.max_body = maxb; rq.want_binary = binary; rq.aborta = &p->stop;      /* SOMA_1327 */
    if (binary) rq.accept = img_accept347();
    char org[160]; org[0] = 0;                                                     /* SOMA_390_NAVEGADOR_ORIGEN */
    rq.top_level = (cached & WPF_NAV) != 0;
    if (cached & (WPF_CORS | WPF_CRED)) { wn_url_origin(p->url, org, sizeof org); rq.origin = org; rq.no_cookies = !(cached & WPF_CRED); }
#if defined(SOMA_PRECARGA)
    if ((cached & WPF_NAV) && maxb == WP_MAX_HTML) { rq.ojea = prec_ojea; rq.ojea_ud = p; }   /* SOMA_1030: el documento se va leyendo segun llega */
#endif
    return (cached & WPF_CACHE) ? hc_fetch(&rq, rs) : wb_network_fetch(&rq, rs);
}

/* Convierte el cuerpo a UTF-8 segun el juego de caracteres declarado. Devuelve un bloque nuevo (kmalloc) y libera el original. */
static int es_utf8(const char *s, uint32_t n) { for (uint32_t i = 0; i < n;) { uint8_t c = (uint8_t)s[i++]; if (c < 0x80) continue; int k = c >= 0xC2 && c < 0xE0 ? 1 : c >= 0xE0 && c < 0xF0 ? 2 : c >= 0xF0 && c < 0xF5 ? 3 : 0; if (!k) return 0; while (k-- && i < n) if (((uint8_t)s[i++] & 0xC0) != 0x80) return 0; } return 1; }
/* de la pagina sale si es latin1 (p->latina); sus scripts y sus hojas, si no dicen nada, van como ella (SOMA_1008: aemet.es) */
static void to_utf8(struct wpage *p, struct wn_resp *rs, int is_html)
{
    if (!rs->body) return;
    int latin = 0;
    if (rs->charset[0]) latin = wu_startsi(rs->charset, "iso-8859") || wu_startsi(rs->charset, "latin") || wu_startsi(rs->charset, "windows-125") || wu_startsi(rs->charset, "cp125") || wu_streq(rs->charset, "us-ascii");
    else if (is_html) {
        uint32_t n = rs->len < 3000 ? rs->len : 3000; char head[3001]; memcpy(head, rs->body, n); head[n] = 0;
        const char *c = wu_findi(head, "charset=");
        if (c) { c += 8; if (*c == '"' || *c == '\'') c++; latin = wu_startsi(c, "iso-8859") || wu_startsi(c, "latin") || wu_startsi(c, "windows-125") || wu_startsi(c, "cp125"); }
        else latin = !es_utf8(rs->body, rs->len);
    } else if (p->latina) latin = !es_utf8(rs->body, rs->len);
    if (is_html) p->latina = latin != 0;
    if (!latin) {
        if (rs->len >= 3 && (uint8_t)rs->body[0] == 0xEF && (uint8_t)rs->body[1] == 0xBB && (uint8_t)rs->body[2] == 0xBF) { memmove(rs->body, rs->body + 3, rs->len - 3); rs->len -= 3; rs->body[rs->len] = 0; }
        return;
    }
    char *o = (char *)kmalloc(rs->len * 2 + 2); if (!o) return;
    uint32_t k = wd_latin1_to_utf8((const uint8_t *)rs->body, rs->len, o, rs->len * 2 + 1); o[k] = 0;
    kfree(rs->body); rs->body = o; rs->len = k;
}

/* ------------------------------------------------------------ cache de imagenes */
static void img_free_all(struct wpage *p)
{
    for (int i = 0; i < p->nimg; i++) { if (p->imgs[i].px) kfree(p->imgs[i].px); if (p->imgs[i].crudo) kfree(p->imgs[i].crudo); if (p->imgs[i].delay) kfree(p->imgs[i].delay); if (p->imgs[i].url) kfree(p->imgs[i].url); }
    if (p->imgs) kfree(p->imgs);
    p->imgs = 0; p->nimg = p->capimg = 0; p->img_bytes = 0; p->img_pending = 0; p->crudas = 0; p->crudas_b = 0;
    for (int i = 0; i < p->nsvg; i++) if (p->svgs[i].markup) kfree(p->svgs[i].markup);
    if (p->svgs) kfree(p->svgs);
    p->svgs = 0; p->nsvg = 0;
}
static struct wp_img *img_find(struct wpage *p, const char *url, uint32_t h)
{
    static struct { const struct wpage *p; int i; } c[4096]; uint32_t k = (h ^ h >> 12) & 4095u; int i = c[k].i;      /* SOMA_1008: donde estaba la ultima vez */
    if (c[k].p == p && i < p->nimg && p->imgs[i].hash == h && wu_streq(p->imgs[i].url, url)) return &p->imgs[i];
    for (i = 0; i < p->nimg; i++) if (p->imgs[i].hash == h && wu_streq(p->imgs[i].url, url)) { c[k].p = p; c[k].i = i; return &p->imgs[i]; }
    return 0;
}
static struct wp_img *img_add(struct wpage *p, const char *url, uint32_t h)
{
    if (p->nimg >= WP_MAX_IMGS) return 0;
    if (p->nimg == p->capimg) {
        int nc = p->capimg ? p->capimg * 2 : 16; if (nc > WP_MAX_IMGS) nc = WP_MAX_IMGS;
        struct wp_img *n = (struct wp_img *)kmalloc((uint32_t)nc * sizeof *n); if (!n) return 0;
        if (p->imgs) { memcpy(n, p->imgs, (uint32_t)p->nimg * sizeof *n); kfree(p->imgs); }
        memset(n + p->nimg, 0, (uint32_t)(nc - p->nimg) * sizeof *n); p->imgs = n; p->capimg = nc;
    }
    struct wp_img *e = &p->imgs[p->nimg]; memset(e, 0, sizeof *e); e->url = sdup(url); if (!e->url) return 0;
    e->hash = h; p->nimg++; return e;
}
/* SOMA_188: <svg> raiz con viewBox y sin width ni height: solo tiene proporcion (los navegadores le dan el ancho disponible) */
static int svg_ratio_only(const char *d, uint32_t n)
{
    const char *e = d + n, *s = 0;
    for (const char *p = d; p + 4 < e; p++) if (p[0] == '<' && (p[1] | 32) == 's' && (p[2] | 32) == 'v' && (p[3] | 32) == 'g' && (p[4] == ' ' || p[4] == '\t' || p[4] == '\n' || p[4] == '\r' || p[4] == '>')) { s = p + 4; break; }
    if (!s) return 0;
    int w = 0, h = 0, vb = 0;
    for (const char *p = s; p < e && *p != '>'; p++) {
        if (p[-1] != ' ' && p[-1] != '\t' && p[-1] != '\n' && p[-1] != '\r') continue;
        if (p + 6 < e && wu_strnieq(p, "width", 5) && (p[5] == '=' || p[5] == ' ')) w = 1;
        if (p + 7 < e && wu_strnieq(p, "height", 6) && (p[6] == '=' || p[6] == ' ')) h = 1;
        if (p + 8 < e && wu_strnieq(p, "viewbox", 7)) vb = 1;
    }
    return vb && !w && !h;
}
#include "../core/web_anillo.h"
#include "web_vivos.inc"   /* SOMA_1113_TROZOS */
static void foto_ya(struct wpage *p, struct wp_img *e); static void foto_ahora(struct wpage *p, struct wp_img *e);
/* SOMA_1336_ZOOM_QUIETO: una foto que ya se veia y se ha vuelto a pedir para verla mas grande (SOMA_1325) no se pierde si esta vez la red falla: se queda la que habia */
static int foto_se_queda(struct wpage *p, struct wp_img *e)
{
    if (!e->px || e->w <= 0 || e->h <= 0) return 0;
    e->state = 2; e->redraws = 9; p->img_ok++; return 1;
}
static int img_cb_u(struct wpage *p, const char *src, struct wimginfo *o, char *u)
{
    if (!src || !*src || wu_startsi(src, "about:") || wu_startsi(src, "javascript:")) { o->state = 3; return 0; }
    abs_url(p, src, u, WN_URL_MAX);
    uint32_t h = wu_hash(u, wu_strlen(u)); struct wp_img *e = img_find(p, u, h);
    if (!e) { e = img_add(p, u, h); if (!e) { o->state = 3; return 0; } e->state = 1; p->img_pending++; }
    if (o->fixed_w < 0 && o->fixed_h < 0) e->sin_fijo = 1;           /* SOMA_342_NAVEGADOR_AGIL: un uso a tamano natural: no se reduce por el fijo */
    if (o->fixed_w > e->fw) e->fw = o->fixed_w;
    if (o->fixed_h > e->fh) e->fh = o->fixed_h;
    if (o->ve_w > e->bw && o->ve_w <= 2048) { e->bw = o->ve_w; p->img_scan_key = 0; }     /* SOMA_981: fondos y mascaras en SVG */
    if (o->ve_h > e->bh && o->ve_h <= 2048) { e->bh = o->ve_h; p->img_scan_key = 0; }
    if (o->painting && !g_wl181_off) e->painted = 1;   /* SOMA_188: imagen de fondo a la vista: se carga como cercana */
    if (o->ahora && !e->px && (e->crudo || e->sacando)) foto_ahora(p, e);
    o->state = e->state;
    /* SOMA_1325: se sabe lo que mide aunque no tenga puntos (guardada como vino, soltada por estar lejos) o tenga los de antes (se ha pedido mas grande): el hueco no cambia */
    if (e->state != 3 && e->w > 0 && e->h > 0 && (e->px ? e->state != 2 : !o->painting)) {
        o->state = 2; o->w = e->w; o->h = e->h; o->ratio_only = e->ratio_only; o->has_alpha = 1; if (!e->px) return 1;
        o->px = e->px; o->has_alpha = e->has_alpha; o->pw = e->pw; o->ph = e->ph; o->serial = e->serial; return 1;
    }
    if (!e->px && e->state == 2) { if (o->painting && e->crudo) e->ya = 1; o->state = 1; return 0; }
    if (o->need_size && e->state != 2 && e->state != 3) e->size_dep = 1;   /* SOMA_152B: la maquetacion uso un hueco provisional */
    o->ratio_only = 0;
    if (e->state == 2) { o->w = e->w; o->h = e->h; o->px = e->px; o->has_alpha = e->has_alpha; o->pw = e->pw; o->ph = e->ph; o->serial = e->serial; o->ratio_only = e->ratio_only;
        if (e->frames > 1 && o->painting) vivo_apunta(p, (uint32_t)(e - p->imgs) + 1);
        if (e->frames > 1 && e->cur > 0 && e->cur < e->frames) { o->px = e->px + (size_t)e->cur * (size_t)e->pw * (size_t)e->ph; o->serial = e->serial + (uint32_t)e->cur; }   /* SOMA_180 */
        return 1; }
    return 0;
}
static int img_cb(void *ud, const char *src, struct wimginfo *o)          /* SOMA_1016_PILA: la maquetacion llama aqui desde muy adentro: la direccion (8 KiB), en el monton */
{
    char *u = (char *)kmalloc(WN_URL_MAX); if (!u) { o->state = 1; return 0; }
    int r = img_cb_u((struct wpage *)ud, src, o, u); kfree(u); return r;
}
/* PARCHE 085: pixeles ya decodificados de una imagen de la pagina (para "Guardar imagen como"). 1 = hay; url absoluta en abs. */
int wp_img_get(struct wpage *p, const char *src, const uint32_t **px, int *w, int *h, char *abs, uint32_t absmax)
{
    char u[WN_URL_MAX];
    if (!p || !src || !*src) return 0;
    abs_url(p, src, u, sizeof u);
    if (abs) { uint32_t i = 0; for (; u[i] && i + 1 < absmax; i++) abs[i] = u[i]; abs[i] = 0; }
    struct wp_img *e = img_find(p, u, wu_hash(u, wu_strlen(u)));
    if (e && e->crudo) foto_ya(p, e);
    if (!e || e->state != 2 || !e->px) return 0;
    *px = e->px; *w = e->pw ? e->pw : e->w; *h = e->ph ? e->ph : e->h;
    return 1;
}
static const char *img_kind(const uint8_t *d, uint32_t n)
{
    if (n >= 12 && !memcmp(d, "RIFF", 4) && !memcmp(d + 8, "WEBP", 4)) return "WebP danado";
    if (n >= 12 && !memcmp(d + 4, "ftyp", 4)) return "AVIF/HEIC (no soportado)";
    if (wi_is_svg(d, n)) return "SVG no dibujable";
    if (n >= 5 && (d[0] == '<' || !memcmp(d, "\xEF\xBB\xBF<", 4))) return "HTML (no es imagen)";
    if (n >= 4 && d[0] == 0x89 && d[1] == 'P') return "PNG no decodificable";
    if (n >= 3 && d[0] == 0xFF && d[1] == 0xD8) return "JPEG danado o no soportado (aritmetico o 12 bits)";
    if (n >= 3 && !memcmp(d, "GIF", 3)) return "GIF danado";
    return "formato desconocido";
}
static void img_note_fail(struct wpage *p, const char *url, const char *why, int status, uint32_t len)
{
    if (status >= 200 && status < 300 && !len && (wu_streq(why, "estado HTTP") || wu_streq(why, "vacia"))) return;      /* SOMA_1332: un contador de visitas, que contesta sin foto: no falta ninguna */
    p->img_fail++;
    if (!p->img_why[0]) { uint32_t k = 0; for (const char *s = why; *s && k < 30; s++) p->img_why[k++] = *s; if (status > 0) { p->img_why[k++] = ' '; k += (uint32_t)wu_itoa(status, p->img_why + k); } p->img_why[k] = 0; }   /* SOMA_345: sin el "0" de un fallo de conexion */
    if (p->img_logged >= 24) return;
    p->img_logged++;
    char m[200]; uint32_t k = 0; const char *a = "img KO: ";
    while (*a) m[k++] = *a++;
    for (const char *s = url; *s && k < 92; s++) m[k++] = *s;
    m[k++] = ' '; m[k++] = 'h'; m[k++] = '='; k += (uint32_t)wu_itoa(status, m + k);
    m[k++] = ' '; m[k++] = 'n'; m[k++] = '='; k += (uint32_t)wu_itoa((int64_t)len, m + k); m[k++] = ' ';
    for (const char *s = why; *s && k < sizeof m - 1; s++) m[k++] = *s;
    m[k] = 0; wlog(1, m);
}
/* SOMA_PARCHE_028_UI: reduccion por promedio de bloques f x f (las fotos grandes ocupan 1/f^2 de memoria) */
static void img_respira(void) { wu_tick(); }
static uint32_t *img_shrink(const uint32_t *src, int w, int h, int f, int *ow, int *oh)
{
    int nw = (w + f - 1) / f, nh = (h + f - 1) / f;
    uint32_t *dst = (uint32_t *)kmalloc((size_t)nw * nh * 4); if (!dst) return 0;
    px_encoge(src, w, h, f, 0, dst, img_respira);                          /* SOMA_1302 */
    *ow = nw; *oh = nh; return dst;
}
#define WP_FAR (1 << 28)
/* Libera imagenes ya cargadas que estan lejos de la zona visible (vuelven a quedar pendientes: si el usuario se acerca se
 * piden otra vez, normalmente de la cache de la pasarela). Devuelve los bytes liberados. */
/* SOMA_341_NAVEGADOR_MEMORIA: una imagen que no cabe y esta lejos de la vista ya no se da por perdida ("sin memoria para mas
 * imagenes" para siempre, aunque luego se fuera hasta ella): vuelve a pendiente y se carga al acercarse, cuando las lejanas ya se
 * han liberado. Con tope de intentos, para no descargarla una y otra vez. */
static int img_aplaza(struct wpage *p, struct wp_img *e)
{
    int lim = p->vh > 0 ? p->vh + p->vh / 2 : 900;                     /* la misma distancia con la que img_load_one carga */
    if (e->tries >= 4 || (p->lay && e->dist <= lim)) return 0;         /* a la vista, o ya lo intento varias veces: fallo de verdad */
    e->state = 1; e->aplazada = 1; p->img_pending++;
    return 1;
}
static uint32_t img_evict(struct wpage *p, uint32_t need, const struct wp_img *keep)
{
    uint32_t freed = 0; int lim = p->vh > 0 ? p->vh * 2 : 1200; if (lim < 1600) lim = 1600;   /* la pintura salta lo que esta a mas de 600 px */
    while (freed < need) {
        struct wp_img *far = 0;
        for (int i = 0; i < p->nimg; i++) { struct wp_img *x = &p->imgs[i]; if (x == keep || x->state != 2 || !x->px || x->dist <= lim) continue; if (!far || x->dist > far->dist) far = x; }
        if (!far) break;
        uint32_t by = (uint32_t)far->pw * (uint32_t)far->ph * 4 * (uint32_t)(far->frames > 1 ? far->frames : 1);
        kfree(far->px); far->px = 0; if (far->delay) { kfree(far->delay); far->delay = 0; } far->frames = 0; far->cur = 0; far->state = 1; p->img_pending++; if (p->img_ok > 0) p->img_ok--;
        p->img_bytes = p->img_bytes > by ? p->img_bytes - by : 0; freed += by;
    }
    return freed;
}
/* SOMA_1119: antes de dejar una foto sin poner, las guardadas a lo grande pasan a lo que se guardaba siempre (0,8 megapixeles) o a lo que se ve de ellas, si es mas. En
 * filmaffinity.com, con carteles de 1000x1500 que aun no se ven, las del final se quedaban en blanco */
static void img_aprieta(struct wpage *p, uint32_t need, const struct wp_img *keep)
{
    for (int i = 0; i < p->nimg && (p->img_bytes >= WP_IMG_BUDGET || WP_IMG_BUDGET - p->img_bytes < need); i++) {
        struct wp_img *x = &p->imgs[i]; if (x == keep || x->state != 2 || !x->px || x->is_svg || x->frames > 1) continue;
        uint64_t ve = x->dw > 0 && x->dh > 0 ? (uint64_t)x->dw * (uint64_t)x->dh : 0, tope = ve > WP_IMG_STORE_PIX ? ve : WP_IMG_STORE_PIX; int f = 1;
        while (f < 16 && (uint64_t)((x->pw + f - 1) / f) * (uint64_t)((x->ph + f - 1) / f) > tope) f++;
        if (f > 1 && ve > WP_IMG_STORE_PIX && (x->pw / f < x->dw || x->ph / f < x->dh)) f--;
        int nw = 0, nh = 0; uint32_t *nx = f > 1 ? img_shrink(x->px, x->pw, x->ph, f, &nw, &nh) : 0; if (!nx) continue;
        uint32_t by = ((uint32_t)x->pw * (uint32_t)x->ph - (uint32_t)nw * (uint32_t)nh) * 4u; kfree(x->px); x->px = nx; x->pw = nw; x->ph = nh; p->img_bytes = p->img_bytes > by ? p->img_bytes - by : 0;
        { static uint32_t s1119 = 0x60000000u; if (++s1119 >= 0x70000000u) s1119 = 0x60000000u; x->serial = s1119; }
    }
}
/* SOMA_180: soma.webimg=off (y el modo seguro) dejan los formatos como antes del parche: sin WebP, SVG, ICO ni animaciones */
/* SOMA_181: soma.weblayout=off (y el modo seguro): maquetacion y hoja base como antes del parche 181 */
static int lay181_off(void)
{
#if defined(__x86_64__) && !defined(WEB_HOST_TEST)
    extern int bootinfo_disabled(const char *name);
    static int v = -1; if (v < 0) v = bootinfo_disabled("weblayout") ? 1 : 0;
    g_wl181_off = v;
    return v;
#else
    return 0;
#endif
}
/* SOMA_182: soma.webfont=off (y el modo seguro): el contenido web usa DejaVu como antes del parche 182 */
static int wf182_off(void)
{
#if defined(__x86_64__) && !defined(WEB_HOST_TEST)
    extern int bootinfo_disabled(const char *name);
    static int v = -1; if (v < 0) v = bootinfo_disabled("webfont") ? 1 : 0;
    g_wf182_on = !v;
    return v;
#else
    g_wf182_on = 1;
    return 0;
#endif
}
static int fmt180_off(void)
{
#if defined(__x86_64__) && !defined(WEB_HOST_TEST)
    extern int bootinfo_disabled(const char *name);
    static int v = -1; if (v < 0) v = bootinfo_disabled("webimg") ? 1 : 0;
    return v;
#else
    return 0;
#endif
}
static int fmt180_is_new(const uint8_t *d, uint32_t n)
{
    return (n >= 12 && !memcmp(d, "RIFF", 4) && !memcmp(d + 8, "WEBP", 4)) || (n >= 4 && d[0] == 0 && d[1] == 0 && (d[2] == 1 || d[2] == 2) && d[3] == 0) || wi_is_svg(d, n);
}
/* a que tamano se quiere una imagen al decodificarla */
static void img_medida(const struct wp_img *e, int *pw, int *ph)
{
    /* PARCHE 086: los JPEG se reducen ya al decodificar hasta el tamano al que se muestran (o 1024x768 si aun no se sabe); si falta
     * memoria se liberan imagenes lejanas y se reintenta mas pequena, en vez de dar la imagen por danada */
    int mw = e->dw > 0 ? e->dw : 1024, mh = e->dh > 0 ? e->dh : 768;
    if ((e->size_dep || e->dw <= 0 || e->dh <= 0) && e->sin_fijo) { mw = mh = 4096; }      /* SOMA_1117: se va a ver a su tamano: si se encoge aqui, sale borrosa */
    /* SOMA_342_NAVEGADOR_AGIL: con el ancho fijado por CSS y el alto automatico (las portadas: img{width:240px}) la caja es provisional
     * y se decodificaba a tamano completo: 990x556 para verla a 240. El ancho fijo es de verdad: el JPEG sale ya reducido en el
     * dominio DCT (1/2, 1/4, 1/8: mucho menos trabajo), nunca por debajo de lo que se ve. Lo mismo con solo el alto fijo. */
    if ((e->size_dep || e->dw <= 0 || e->dh <= 0) && !e->sin_fijo) {
        if (e->fw > 0 && e->fh > 0) { mw = e->fw; mh = e->fh; }
        else if (e->fw > 0) { mw = e->fw; mh = 1; }
        else if (e->fh > 0) { mw = 1; mh = e->fh; }
    }
    *pw = mw; *ph = mh;
}
/* puntos que puede ocupar una animacion con sus fotogramas; 0 = no cabe */
static uint32_t anima_cabe(const struct wpage *p) { uint32_t m = p->img_bytes < WP_IMG_BUDGET ? (WP_IMG_BUDGET - p->img_bytes) / 8 : 0; if (m > WI_ANIM_MAX_PIXELS) m = WI_ANIM_MAX_PIXELS; return m >= 65536 ? m : 0; }
static void img_scan(struct wpage *p);
static struct wimg *s_ya; static int s_ya_dr;                          /* SOMA_1031: ya la ha decodificado un ayudante */
#include "web_fotos.inc"      /* SOMA_1325 */
static void img_decode_ya(struct wpage *p, struct wp_img *e, const uint8_t *data, uint32_t len)
{
    struct wimg im; memset(&im, 0, sizeof im); int mw, mh, dr = -1; img_medida(e, &mw, &mh);
    if (len > 8 && fmt180_off()) {
        if (fmt180_is_new(data, len)) { e->state = 3; img_note_fail(p, e->url, "formato desactivado (soma.webimg=off)", 200, len); return; }
        goto classic;
    }
    if (len > 8 && wi_is_svg(data, len)) {                      /* SOMA_180: SVG al tamano al que se muestra (o al natural) */
        e->ratio_only = (uint8_t)svg_ratio_only((const char *)data, len); e->is_svg = 1;       /* SOMA_188 */
        if (e->encaja && !e->w && wi_svg_mide(data, len, &e->w, &e->h)) { p->img_scan_key = 0; img_scan(p); }      /* SOMA_1342: ya se sabe lo que mide: a que tamano se pinta */
        int known = e->dw > 0 && e->dh > 0 && !e->size_dep;        /* si la caja aun es provisional (depende del tamano natural) no sirve */
        dr = wi_decode_svg(data, len, &im, known ? e->dw : 0, known ? e->dh : 0, p->svg_color);
        if (dr == -2) { wi_free(&im); img_evict(p, 8u << 20, e); dr = wi_decode_svg(data, len, &im, 0, 0, p->svg_color); }
        if (dr == -2) { wi_free(&im); if (img_aplaza(p, e)) return; e->state = 3; img_note_fail(p, e->url, "sin memoria para decodificarla", 200, len); return; }
    } else if (len > 8 && wi_anim_frames(data, len) > 1) {      /* SOMA_180: GIF/WebP animado: todos los fotogramas si caben */
        const uint32_t left0 = p->img_bytes < WP_IMG_BUDGET ? WP_IMG_BUDGET - p->img_bytes : 0, maxpix = anima_cabe(p);
        struct wimg an; memset(&an, 0, sizeof an); const int ya = s_ya != 0; if (ya) { an = *s_ya; memset(s_ya, 0, sizeof *s_ya); s_ya = 0; }
        if (maxpix && (ya || wi_decode_anim(data, len, &an, maxpix) == 0) && an.frames > 1 && an.px && an.delay) {
            uint32_t bytes = (uint32_t)an.w * (uint32_t)an.h * 4u * (uint32_t)an.frames, tot = 0;
            for (int i = 0; i < an.frames; i++) tot += an.delay[i];
            if (bytes <= left0 && tot > 0) {
                static uint32_t aserial = 0x40000000u; aserial += 1024; if (aserial < 0x40000000u) aserial = 0x40000000u;
                e->serial = aserial; e->px = an.px; e->delay = an.delay; e->frames = an.frames; e->cur = 0; e->total_ms = tot;
                e->w = an.nw > 0 ? an.nw : an.w; e->h = an.nh > 0 ? an.nh : an.h; e->pw = an.w; e->ph = an.h; e->state = 2; p->img_bytes += bytes; e->has_alpha = 1; p->img_ok++;
                return;
            }
        }
        wi_free(&an);
        dr = wi_decode_fit(data, len, &im, mw, mh);
        if (dr == -2) { wi_free(&im); img_evict(p, 8u << 20, e); dr = wi_decode_fit(data, len, &im, mw / 2, mh / 2); }
        if (dr == -2) { wi_free(&im); if (img_aplaza(p, e)) return; e->state = 3; img_note_fail(p, e->url, "sin memoria para decodificarla", 200, len); return; }
    } else if (len > 8) {
classic:
        if (s_ya) { im = *s_ya; dr = s_ya_dr; s_ya = 0; } else dr = wi_decode_fit(data, len, &im, mw, mh);
        for (int t = 0; dr == -2 && t < 3; t++) {
            wi_free(&im); img_evict(p, 8u << 20, e); mw /= 2; mh /= 2;
            dr = wi_decode_fit(data, len, &im, mw > 16 ? mw : 16, mh > 16 ? mh : 16);
        }
        if (dr == -2) { wi_free(&im); if (img_aplaza(p, e)) return; e->state = 3; img_note_fail(p, e->url, "sin memoria para decodificarla", 200, len); return; }
    }
    if (dr == 0 && im.px && im.w > 0 && im.h > 0) {
        int nat_w = im.nw > 0 ? im.nw : im.w, nat_h = im.nh > 0 ? im.nh : im.h;
        /* SOMA_PARCHE_028_UI: se guarda al tamano al que se muestra (si se conoce), con un tope por imagen y dentro del
         * presupuesto de la pagina; si no cabe, se liberan antes las imagenes lejanas. La maquetacion sigue usando el tamano
         * natural (e->w, e->h), asi que la pagina se ve igual. */
        int f = 1;
        if (e->dw > 0 && e->dh > 0 && !e->size_dep) { /* SOMA_180: una caja provisional (solo borde, sin tamano natural aun) no vale para reducir */ int fw = im.w / e->dw, fh = im.h / e->dh; f = fw < fh ? fw : fh; if (f < 1) f = 1; }
        /* SOMA_1117: el tope por imagen era siempre de 0,8 megapixeles, y una foto a lo ancho de la ventana salia borrosa. Ahora, una octava parte de lo que quede (hasta 16) */
        uint32_t libre = p->img_bytes < WP_IMG_BUDGET ? WP_IMG_BUDGET - p->img_bytes : 0, cabe = libre / 32u; if (cabe > 16u << 20) cabe = 16u << 20; if (cabe < WP_IMG_STORE_PIX) cabe = WP_IMG_STORE_PIX;
        for (;;) { uint64_t pix = (uint64_t)((im.w + f - 1) / f) * (uint64_t)((im.h + f - 1) / f); if (pix <= cabe || f >= 16) break; f++; }
        uint32_t need = (uint32_t)((im.w + f - 1) / f) * (uint32_t)((im.h + f - 1) / f) * 4;
        uint32_t left = p->img_bytes < WP_IMG_BUDGET ? WP_IMG_BUDGET - p->img_bytes : 0;
        if (need > left) { img_aprieta(p, need, e); left = p->img_bytes < WP_IMG_BUDGET ? WP_IMG_BUDGET - p->img_bytes : 0; }      /* SOMA_1119 */
        if (need > left) { img_evict(p, need - left, e); left = p->img_bytes < WP_IMG_BUDGET ? WP_IMG_BUDGET - p->img_bytes : 0; }
        while (need > left && f < 16) { f++; need = (uint32_t)((im.w + f - 1) / f) * (uint32_t)((im.h + f - 1) / f) * 4; }   /* ultimo recurso: mas pequena */
        int pw = im.w, ph = im.h; uint32_t *px = im.px;
        if (f > 1) { px = img_shrink(im.px, im.w, im.h, f, &pw, &ph); kfree(im.px); im.px = 0; }
        uint32_t bytes = (uint32_t)pw * (uint32_t)ph * 4;
        if (px && bytes <= left) {
            { static uint32_t serial152; if (++serial152 == 0) serial152 = 1; e->serial = serial152; }   /* SOMA_152: clave de la cache de imagenes escaladas */
            e->px = px; e->w = nat_w; e->h = nat_h; e->pw = pw; e->ph = ph; e->state = 2; e->aplazada = 0; p->img_bytes += bytes;
            int al = 0; for (int y = 0; y < ph && !al; y++) { const uint32_t *f = px + (size_t)y * (size_t)pw; uint32_t m = ~0u; for (int x = 0; x < pw; x++) m &= f[x]; al = (m >> 24) != 0xFF; }      /* SOMA_1136: todos los puntos; se miraba uno de cada siete, y lo transparente que caia entre medias salia opaco */
            e->has_alpha = al; p->img_ok++;
            return;
        }
        if (px) kfree(px);
        if (img_aplaza(p, e)) return;
        e->state = 3; img_note_fail(p, e->url, "sin memoria para mas imagenes", 200, len);
        return;
    }
    wi_free(&im); e->state = 3; img_note_fail(p, e->url, len > 8 ? img_kind(data, len) : "vacia", 200, len);
}
/* SOMA_PARCHE_028_UI: formatos que el motor no decodifica pero la pasarela si convierte */
static int img_needs_gateway(const uint8_t *d, uint32_t n)
{
    /* SOMA_180: WebP, ICO y SVG se decodifican aqui; la pasarela solo hace falta para AVIF/HEIC y JPEG raros */
    if (n >= 12 && !memcmp(d + 4, "ftyp", 4)) return 1;
    if (n >= 4 && d[0] == 0xFF && d[1] == 0xD8) {                                             /* JPEG CMYK o aritmetico */
        for (uint32_t i = 2; i + 9 < n; ) {
            if (d[i] != 0xFF) { i++; continue; }
            int m = d[i + 1]; if (m == 0xFF) { i++; continue; }
            if (m == 0xDA || m == 0xD9) break;
            uint32_t l = ((uint32_t)d[i + 2] << 8) | d[i + 3];
            if (m >= 0xC0 && m <= 0xCF && m != 0xC4 && m != 0xC8 && m != 0xCC) return (m >= 0xC9) || d[i + 9] == 4;
            i += 2 + l;
        }
    }
    return 0;
}
/* SOMA_151_ASYNC_IMAGES: solo la E/S HTTP va al hilo independiente.
 * No se comparten punteros a wpage, wdoc, wlay ni wp_img con ese hilo.
 * Al cambiar de pagina, la generacion invalida cualquier respuesta pendiente.
 * SOLO x86_64 y solo cuando se activa explicitamente el macro. */
#if SOMA_WEB_ASYNC_IMAGES
struct soma151_io {
    volatile int state, cancel;
    struct soma151_ticket ticket;
    struct wpage *owner; /* identidad opaca: el hilo IO nunca la desreferencia */
    char url[WN_URL_MAX], referer[WN_URL_MAX];
    struct wn_resp response;
    uint64_t submitted_ms, completed_ms;
    int rc;
};
static struct soma151_io soma151_io;
static uint32_t soma151_generation;
static int soma151_thread_started;

void web_call_on_stack(char *top, void (*fn)(void *), void *arg);
static void soma151_cancel(void)
{
    if (soma151_running(__atomic_load_n(&soma151_io.state, __ATOMIC_ACQUIRE)))
        __atomic_store_n(&soma151_io.cancel, 1, __ATOMIC_RELEASE);
}

static void soma151_io_thread_body(void *arg)
{
    (void)arg;
    for (;;) {
        if (__atomic_load_n(&soma151_io.state, __ATOMIC_ACQUIRE) != SOMA151_QUEUED) {
            thread_sleep(8); continue;
        }
        /* SOLO este hilo pone RUNNING. Publica READY al terminar. */
        __atomic_store_n(&soma151_io.state, SOMA151_RUNNING, __ATOMIC_RELEASE);
        struct wn_req rq; struct wn_resp rs;
        memset(&rq, 0, sizeof rq); memset(&rs, 0, sizeof rs);
        rq.url = soma151_io.url; rq.referer = soma151_io.referer;
        rq.timeout_ms = 10000; rq.max_body = 8u << 20; rq.want_binary = 1;
        rq.accept = "image/webp,image/svg+xml,image/png,image/jpeg,image/gif,image/*;q=0.8";   /* SOMA_180 */
        rq.cancel = &soma151_io.cancel;
        int rc = __atomic_load_n(&soma151_io.cancel, __ATOMIC_ACQUIRE) ? -13 : wb_network_fetch(&rq, &rs);
        if (rc == 0 && !__atomic_load_n(&soma151_io.cancel, __ATOMIC_ACQUIRE) && rs.body &&
            rs.status >= 200 && rs.status < 300 && !rs.via_gateway &&
            wu_startsi(rq.url, "http://") && img_needs_gateway((const uint8_t *)rs.body, rs.len)) {
            struct wn_req gw = rq; struct wn_resp converted;
            memset(&converted, 0, sizeof converted); gw.via_gateway = 1;
            if (wb_network_fetch(&gw, &converted) == 0 && converted.body &&
                converted.status >= 200 && converted.status < 300 &&
                !img_needs_gateway((const uint8_t *)converted.body, converted.len)) {
                wn_free(&rs); rs = converted;
            } else wn_free(&converted);
        }
        if (__atomic_load_n(&soma151_io.cancel, __ATOMIC_ACQUIRE)) {
            wn_free(&rs); rc = -13;
        }
        soma151_io.response = rs; soma151_io.rc = rc;
        soma151_io.completed_ms = now_ms();
        __atomic_store_n(&soma151_io.state, SOMA151_READY, __ATOMIC_RELEASE);
    }
}

/* Llamar solo desde el hilo web de la pagina. En caso de fallo de crear hilo,
 * se conserva la ruta sincrona existente, sin descartar imagenes. */
/* SOMA 188B: las URL pasan de 1024 a 8192 caracteres y la pila de un hilo del kernel (60 KiB) no da para los bufer de red:
 * el hilo de E/S corre en una pila propia de 256 KiB, igual que el trabajador del navegador. */
static void soma151_io_thread(void *arg)
{
    char *stk = (char *)kmalloc(256u * 1024u);
    if (!stk) { soma151_io_thread_body(arg); return; }
    web_call_on_stack((char *)(((uintptr_t)stk + 256u * 1024u) & ~(uintptr_t)15), soma151_io_thread_body, arg);
}
static int soma151_submit(struct wpage *p, int idx)
{
    if (__atomic_load_n(&soma151_io.state, __ATOMIC_ACQUIRE) != SOMA151_IDLE) return 0;
    if (!soma151_thread_started) {
        struct tcb *t = thread_create("web_img_io", soma151_io_thread, 0);
        if (!t) return 0;
        thread_set_owner(t, ACCT_WEB);
        soma151_thread_started = 1;
    }
    struct wp_img *e = &p->imgs[idx];
    soma151_io.ticket.generation = soma151_generation;
    soma151_io.ticket.index = idx;
    soma151_io.ticket.hash = e->hash;
    soma151_io.owner = p;
    wu_copy(soma151_io.url, e->url, sizeof soma151_io.url);
    wu_copy(soma151_io.referer, p->url, sizeof soma151_io.referer);
    memset(&soma151_io.response, 0, sizeof soma151_io.response);
    soma151_io.rc = 0;
    soma151_io.submitted_ms = now_ms();
    __atomic_store_n(&soma151_io.cancel, 0, __ATOMIC_RELEASE);
    __atomic_store_n(&soma151_io.state, SOMA151_QUEUED, __ATOMIC_RELEASE);
    return 1;
}

static int soma151_busy(const struct wpage *p)
{
    return soma151_io.owner == p && soma151_io.ticket.generation == soma151_generation &&
           soma151_running(__atomic_load_n(&soma151_io.state, __ATOMIC_ACQUIRE));
}
/* El cuerpo se decodifica exclusivamente en el hilo web (dueño del DOM). */
static int soma151_collect(struct wpage *p)
{
    if (__atomic_load_n(&soma151_io.state, __ATOMIC_ACQUIRE) != SOMA151_READY) return 0;
    struct wn_resp rs = soma151_io.response;
    int rc = soma151_io.rc, idx = soma151_io.ticket.index;
    int valid = soma151_io.owner == p && !p->stop &&
        idx >= 0 && idx < p->nimg && p->imgs[idx].state == 4 &&
        soma151_same_ticket(soma151_io.ticket, soma151_generation, idx, p->imgs[idx].hash) &&
        wu_streq(soma151_io.url, p->imgs[idx].url);
    __atomic_store_n(&soma151_io.state, SOMA151_IDLE, __ATOMIC_RELEASE);
    if (!valid) { wn_free(&rs); return 0; }
    struct wp_img *e = &p->imgs[idx];
    if (p->img_pending > 0) p->img_pending--;
    if (rc == 0 && rs.body && rs.status >= 200 && rs.status < 300)
        img_decode_into(p, e, (const uint8_t *)rs.body, rs.len);
    else {
        /* SOMA_180: un fallo de red (no un codigo HTTP) se reintenta una vez; el motivo lleva el codigo interno para poder diagnosticarlo */
        if (rc != -13 && rc != 0 && rs.status == 0 && e->tries < 2 && !p->stop) { e->state = 1; p->img_pending++; }
        else {
            char why[64]; const char *w = rc == -13 ? "cancelada" : (rs.err[0] ? rs.err : (rc ? "error de red" : "estado HTTP"));
            if (rc && rc != -13 && !rs.err[0]) { uint32_t k = wu_copy(why, "error de red rc=", sizeof why); k += (uint32_t)wu_itoa(rc, why + k); why[k] = 0; w = why; }
            if (!foto_se_queda(p, e)) { e->state = 3; img_note_fail(p, e->url, w, rs.status, rs.len); }
        }
    }
    wn_free(&rs);
#ifdef SOMA_WEB_ASYNC_PERF_LOG
    char msg[100] = "img151 io_ms="; uint32_t n = wu_strlen(msg);
    n += (uint32_t)wu_itoa((int64_t)(soma151_io.completed_ms - soma151_io.submitted_ms), msg + n);
    wu_copy(msg + n, " (recepcion lista)", sizeof msg - n);
    wlog(1, msg);
#endif
    return 1;
}
#endif /* SOMA_WEB_ASYNC_IMAGES */

/* SOMA_152D_SCRIPTS_RED: descarga de scripts en un hilo de entrada/salida propio ("web_js_io"), con el mismo protocolo
 * que el de imagenes (151): el hilo web publica la peticion (QUEUED), el hilo de red descarga y publica READY; el hilo web recoge.
 * Asi, mientras un script de 200-400 ms viaja por la red, el hilo del navegador sigue atendiendo clics, teclas, hover e
 * imagenes. Solo con SOMA_WEB_ASYNC_IMAGES=1 (usa los hilos y el cerrojo HTTP del 151). Sin el, descarga sincrona. */
#ifndef SOMA_WEB_ASYNC_SCRIPTS
#define SOMA_WEB_ASYNC_SCRIPTS SOMA_WEB_ASYNC_IMAGES
#endif
#if SOMA_WEB_ASYNC_SCRIPTS && !SOMA_WEB_ASYNC_IMAGES
#error "SOMA_WEB_ASYNC_SCRIPTS=1 requiere SOMA_WEB_ASYNC_IMAGES=1"
#endif
static uint32_t s152d_generation = 1;          /* cambia con cada documento: invalida respuestas viejas */
#if SOMA_WEB_ASYNC_SCRIPTS
struct s152d_io {
    volatile int state, cancel;
    uint32_t generation;
    struct wpage *owner; struct wnode *node;     /* identidad opaca: el hilo de E/S nunca las desreferencia */
    char url[WN_URL_MAX], referer[WN_URL_MAX];
    struct wn_resp response;
    int rc;
};
static struct s152d_io s152d_io;
static int s152d_thread_started;
static void s152d_cancel(void)
{
    if (soma151_running(__atomic_load_n(&s152d_io.state, __ATOMIC_ACQUIRE)))
        __atomic_store_n(&s152d_io.cancel, 1, __ATOMIC_RELEASE);
}
static void s152d_io_thread_body(void *arg)
{
    (void)arg;
    for (;;) {
        if (__atomic_load_n(&s152d_io.state, __ATOMIC_ACQUIRE) != SOMA151_QUEUED) { thread_sleep(4); continue; }
        __atomic_store_n(&s152d_io.state, SOMA151_RUNNING, __ATOMIC_RELEASE);
        struct wn_req rq; struct wn_resp rs;
        memset(&rq, 0, sizeof rq); memset(&rs, 0, sizeof rs);
        rq.url = s152d_io.url; rq.referer = s152d_io.referer;
        rq.timeout_ms = 12000; rq.max_body = WP_MAX_SCRIPT; rq.cancel = &s152d_io.cancel;
        int rc = __atomic_load_n(&s152d_io.cancel, __ATOMIC_ACQUIRE) ? -13 : wb_network_fetch(&rq, &rs);
        if (__atomic_load_n(&s152d_io.cancel, __ATOMIC_ACQUIRE)) { wn_free(&rs); rc = -13; }
        s152d_io.response = rs; s152d_io.rc = rc;
        __atomic_store_n(&s152d_io.state, SOMA151_READY, __ATOMIC_RELEASE);
    }
}
/* SOMA 188B: las URL pasan de 1024 a 8192 caracteres y la pila de un hilo del kernel (60 KiB) no da para los bufer de red:
 * el hilo de E/S corre en una pila propia de 256 KiB, igual que el trabajador del navegador. */
static void s152d_io_thread(void *arg)
{
    char *stk = (char *)kmalloc(256u * 1024u);
    if (!stk) { s152d_io_thread_body(arg); return; }
    web_call_on_stack((char *)(((uintptr_t)stk + 256u * 1024u) & ~(uintptr_t)15), s152d_io_thread_body, arg);
}
#endif
/* Pide (o recoge) un script de red. 1 = listo en rs y rc (el llamador hace wn_free), 0 = en camino (volver luego),
 * -1 = no se puede asincrono (hagalo el llamador de forma sincrona). Solo desde el hilo web. */
#if defined(SOMA_WEBSVC) && defined(__x86_64__)
static int script_fetch_dl(struct wpage *p, struct wnode *node, const char *url, struct wn_resp *rs, int *rc);   /* SOMA_344_SCRIPTS */
#endif
static int script_fetch152(struct wpage *p, struct wnode *node, const char *url, struct wn_resp *rs, int *rc)
{
#if SOMA_WEB_ASYNC_SCRIPTS
    if (!wu_startsi(url, "http://") && !wu_startsi(url, "https://")) return -1;
    int st = __atomic_load_n(&s152d_io.state, __ATOMIC_ACQUIRE);
    if (st == SOMA151_READY) {
        if (s152d_io.owner == p && s152d_io.node == node && s152d_io.generation == s152d_generation && wu_streq(s152d_io.url, url)) {
            *rs = s152d_io.response; *rc = s152d_io.rc; memset(&s152d_io.response, 0, sizeof s152d_io.response);
            __atomic_store_n(&s152d_io.state, SOMA151_IDLE, __ATOMIC_RELEASE);
            return 1;
        }
        if (s152d_io.owner != p || s152d_io.generation != s152d_generation) {      /* respuesta de otra pagina: tirar */
            wn_free(&s152d_io.response); memset(&s152d_io.response, 0, sizeof s152d_io.response);
            __atomic_store_n(&s152d_io.state, SOMA151_IDLE, __ATOMIC_RELEASE);
            st = SOMA151_IDLE;
        } else return 0;                                     /* es de otro script de esta pagina: que la recoja el */
    }
    if (st != SOMA151_IDLE) return 0;                        /* ocupado: esperar turno */
    if (!s152d_thread_started) {
        struct tcb *t = thread_create("web_js_io", s152d_io_thread, 0);
        if (!t) return -1;
        s152d_thread_started = 1;
    }
    s152d_io.generation = s152d_generation; s152d_io.owner = p; s152d_io.node = node;
    wu_copy(s152d_io.url, url, sizeof s152d_io.url); wu_copy(s152d_io.referer, p->url, sizeof s152d_io.referer);
    memset(&s152d_io.response, 0, sizeof s152d_io.response); s152d_io.rc = 0;
    __atomic_store_n(&s152d_io.cancel, 0, __ATOMIC_RELEASE);
    __atomic_store_n(&s152d_io.state, SOMA151_QUEUED, __ATOMIC_RELEASE);
    return 0;
#elif defined(SOMA_WEBSVC) && defined(__x86_64__)
    return script_fetch_dl(p, node, url, rs, rc);                /* SOMA_344_SCRIPTS: corrutinas de descarga del proceso del navegador */
#else
    (void)p; (void)node; (void)url; (void)rs; (void)rc;
    return -1;
#endif
}
static void script_io_reset152(void)
{
    s152d_generation++;
#if SOMA_WEB_ASYNC_SCRIPTS
    s152d_cancel();
#endif
}

/* Rasteriza en la pasarela un <svg> en linea (POST soma-gw:/svg) y lo deja como imagen de la pagina */
static void svg_load(struct wpage *p, int idx)
{
    struct wp_img *e = &p->imgs[idx]; struct wp_svg *sv = 0;
    uint32_t h = 0; for (const char *s = e->url + 9; wu_ishex(*s); s++) h = h * 16 + (uint32_t)wu_hexval(*s);
    for (int i = 0; i < p->nsvg; i++) if (p->svgs[i].hash == h) { sv = &p->svgs[i]; break; }
    if (!sv || !sv->markup) { e->state = 3; return; }
    p->svg_color = sv->color;                                  /* SOMA_180: currentColor = color del texto donde esta el <svg> */
    img_decode_into(p, &p->imgs[idx], (const uint8_t *)sv->markup, sv->len);
    p->svg_color = 0;
}
/* SOMA_PARCHE_028_UI: posicion de cada imagen respecto a la zona visible (con la ultima maquetacion). Se recalcula solo si
 * cambian la maquetacion, el desplazamiento o el numero de imagenes. */
#define IMG_TURNO 8                                                       /* SOMA_1302_PARONES: ms por turno para poner fotos: si llegaban seis juntas, la pagina se paraba hasta tenerlas todas */
static void img_scan(struct wpage *p)
{
    if (!p->lay || p->lay_busy || !p->doc) return;
    uint32_t key = p->gen * 2654435761u ^ (uint32_t)p->sy * 40503u ^ (uint32_t)p->vh * 97u ^ (uint32_t)p->nimg;
    if (key == p->img_scan_key && key) return;
    p->img_scan_key = key;
    for (int i = 0; i < p->nimg; i++) { p->imgs[i].dist = (p->imgs[i].painted || p->imgs[i].js_want == 1) ? 0 : p->imgs[i].js_want ? p->vh / 2 : WP_FAR; p->imgs[i].dw = p->imgs[i].dh = 0; }   /* SOMA_346: js_want */
    char u[WN_URL_MAX];
    for (struct wnode *m = p->doc->root, *n = m; m; ) {
        for (int z = 0; z < 3; z++) {                                    /* SOMA_1100_PAGINA: tambien su ::before y su ::after, y lo que lleva content: url(...) */
        n = !z ? m : m->type == WN_ELEM && m->st ? m->st->pse[z - 1] : 0; if (!n) continue;
        if (n->type == WN_ELEM && (n->tag == WT_IMG || n->tag == WT_SVG || n->tag == WT_INPUT || n->tag == WT_VIDEO || n->tag == WT_OBJECT || n->tag == WT_EMBED || (n->st && n->st->cont_u)) && n->box) {
            const char *src = n->tag == WT_VIDEO ? wd_attr(n, "poster") : wl_img_src(n);      /* SOMA_1032: y las portadas de los videos */
            if (src && *src) {
                abs_url(p, src, u, sizeof u);
                struct wp_img *e = img_find(p, u, wu_hash(u, wu_strlen(u)));
                int x, y, w, h;
                if (e && wl_node_rect(p->lay, n, &x, &y, &w, &h) && n->st && n->st->display != D_NONE) {
                    int d = y > p->sy + p->vh ? y - (p->sy + p->vh) : (y + h < p->sy ? p->sy - (y + h) : 0);
                    if (d < e->dist) e->dist = d;
                    if (n->tag == WT_IMG) { if (e->is_svg) (void)wl_img_pinta(n, e->w, e->h, &w, &h); else if (n->st->obj_fit || n->box->pl | n->box->pr | n->box->pt | n->box->pb) e->encaja = 1; }      /* SOMA_1342: se dibuja a este tamano: con el de la caja, un logotipo con object-fit: contain salia aplastado */
                    if (w > e->dw) e->dw = w;
                    if (h > e->dh) e->dh = h;
                }
            }
        }
        }
        m = wd_walk_next(m, 0);
    }
    /* SOMA_341_NAVEGADOR_MEMORIA: una foto con el ancho puesto por CSS y el alto automatico tiene una caja provisional hasta que llega
     * (size_dep), y entonces se guarda entera para no pixelarla: 990x556 son 2,2 MB aunque se vea a 240 px. Ya maquetada, se sabe su
     * caja de verdad: si se guarda al doble o mas de lo que se ve, se reduce (nunca por debajo de lo que se ve). En una portada de
     * periodico es la diferencia entre 15 fotos y todas. */
    const uint64_t t0 = now_ms();
    for (int i = 0; i < p->nimg; i++) {
        struct wp_img *x = &p->imgs[i];
        if (x->state != 2 || !x->px || x->is_svg || x->frames > 1 || x->size_dep || x->dw <= 0 || x->dh <= 0) continue;
        int f = x->pw / x->dw, fh = x->ph / x->dh; if (fh < f) f = fh;
        if (f < 2) continue;
        if (now_ms() - t0 >= IMG_TURNO) { p->img_scan_key = 0; break; }      /* SOMA_1302: las demas, en el siguiente */
        int nw = 0, nh = 0; uint32_t *nx = img_shrink(x->px, x->pw, x->ph, f, &nw, &nh);
        if (!nx) continue;
        uint32_t antes = (uint32_t)x->pw * (uint32_t)x->ph * 4, ahora = (uint32_t)nw * (uint32_t)nh * 4;
        kfree(x->px); x->px = nx; x->pw = nw; x->ph = nh;
        { static uint32_t s341 = 0x20000000u; if (++s341 >= 0x40000000u) s341 = 0x20000000u; x->serial = s341; }   /* otra clave en la cache de escaladas */
        p->img_bytes = p->img_bytes > antes - ahora ? p->img_bytes - (antes - ahora) : 0;
    }
    /* SOMA_188: un SVG que se muestra bastante mas grande de lo que se rasterizo se vuelve a dibujar a su tamano (sin pixelar) */
    for (int i = 0; i < p->nimg; i++) {
        struct wp_img *x = &p->imgs[i]; if (x->bw > x->dw) x->dw = x->bw;
        if (x->bh > x->dh) x->dh = x->bh;
        if (!x->is_svg || x->state != 2 || !x->px || x->frames > 1 || x->redraws >= 3 || x->dw <= 0 || x->dh <= 0 || x->dw > 2048 || x->dh > 2048) continue;
        if (x->dw <= x->pw + x->pw / 4 + 2 && x->dh <= x->ph + x->ph / 4 + 2) continue;
        uint32_t by = (uint32_t)x->pw * (uint32_t)x->ph * 4;
        kfree(x->px); x->px = 0; x->state = 1; x->redraws++; p->img_pending++; if (p->img_ok > 0) p->img_ok--;
        p->img_bytes = p->img_bytes > by ? p->img_bytes - by : 0;
    }
    /* SOMA_1325: una foto que ahora se ve bastante mas grande de lo que se guardo (la ventana ha crecido, se ha abierto) se pide otra vez; mientras, se ve la que hay */
    for (int i = 0; i < p->nimg; i++) {
        struct wp_img *x = &p->imgs[i];
        if (x->is_svg || x->state != 2 || !x->px || x->frames > 1 || x->sacando || x->redraws >= 3 || x->dist > foto_lim(p) || x->dw <= x->pw + x->pw / 8 || x->pw >= x->w || x->dw > 4096 || wu_strnieq(x->url, "data:", 5)) continue;
        x->state = 1; x->redraws++; p->img_pending++; if (p->img_ok > 0) p->img_ok--;
    }
}
/* carga en sincrono la imagen i (lo que hacia img_load_one con la elegida) */
static int img_load_index(struct wpage *p, int i)
{
    struct wp_img *e = &p->imgs[i];
    p->img_pending--; e->tries++;
    struct wn_resp rs;
    if (wu_starts(e->url, "soma-svg:")) { svg_load(p, i); return 1; }      /* SOMA_PARCHE_028_UI */
    int lr = load_sub(p, e->url, 0, 0, 0, 0, 1, 8u << 20, 10000, &rs);   /* SOMA_191 */
    if (lr == 0 && rs.body && rs.status >= 200 && rs.status < 300 && !rs.via_gateway && wu_startsi(e->url, "http://") && img_needs_gateway((const uint8_t *)rs.body, rs.len)) {
        /* SOMA_PARCHE_028_UI: WebP/AVIF/SVG servido por http:// -> segundo intento a traves de la pasarela, que lo convierte */
        struct wn_resp r2; struct wn_req rq; memset(&rq, 0, sizeof rq);
        rq.url = e->url; rq.referer = p->url; rq.timeout_ms = 10000; rq.max_body = 8u << 20; rq.want_binary = 1; rq.via_gateway = 1; rq.accept = "image/png,image/jpeg,image/gif";
        if (wb_network_fetch(&rq, &r2) == 0 && r2.body && r2.status >= 200 && r2.status < 300 && !img_needs_gateway((const uint8_t *)r2.body, r2.len)) { wn_free(&rs); rs = r2; }
        else wn_free(&r2);
    }
    if (lr == 0 && rs.body && rs.status >= 200 && rs.status < 300) img_decode_into(p, &p->imgs[i], (const uint8_t *)rs.body, rs.len);
    else if (!foto_se_queda(p, e)) { p->imgs[i].state = 3; img_note_fail(p, e->url, rs.err[0] ? rs.err : (lr ? "error de red" : "estado HTTP"), rs.status, rs.len); }
    wn_free(&rs);
    return 1;
}
/* SOMA_995_LETRAS: la cara de una @font-face con el grosor (y lo demas) que pide el elemento */
#define EJE(a, b, c, d) ((uint32_t)(a) << 24 | (uint32_t)(b) << 16 | (uint32_t)(c) << 8 | (uint32_t)(d))
static int instancia(const struct wcss *c, const struct wcfont *f, const struct wstyle *st)
{
    int a, b; uint32_t tag[24]; int32_t v[24]; int n = 0;
    if (wf_web_eje(f->face, EJE('w', 'g', 'h', 't'), &a, &b)) { int w = st->peso; if (w < f->w0) w = f->w0; if (w > f->w1) w = f->w1; tag[n] = EJE('w', 'g', 'h', 't'); v[n++] = w << 16; }
    if (wf_web_eje(f->face, EJE('w', 'd', 't', 'h'), &a, &b)) { tag[n] = EJE('w', 'd', 't', 'h'); v[n++] = (int32_t)st->fancho * 65536 / 10; }
    if (!st->fopt && wf_web_eje(f->face, EJE('o', 'p', 's', 'z'), &a, &b)) { int z = st->font_px; if (z > 24) z = z < 48 ? z & ~1 : z & ~7; tag[n] = EJE('o', 'p', 's', 'z'); v[n++] = z << 16; }
    if (f->italic && st->italic) {
        if (wf_web_eje(f->face, EJE('i', 't', 'a', 'l'), &a, &b)) { tag[n] = EJE('i', 't', 'a', 'l'); v[n++] = 1 << 16; }
        if (wf_web_eje(f->face, EJE('s', 'l', 'n', 't'), &a, &b)) { tag[n] = EJE('s', 'l', 'n', 't'); v[n++] = (a < -14 ? -14 : a) * 65536; }
    }
    for (const char *p = wc_fvar(c, st); p && *p && n < 24;) {          /* "wght" 650, "FILL" 1 */
        while (*p && *p != '"' && *p != '\'') p++;
        if (!*p || !p[1] || !p[2] || !p[3] || !p[4] || p[5] != *p) break;
        tag[n] = EJE(p[1], p[2], p[3], p[4]); p += 6; while (wu_isspace(*p)) p++;
        int neg = *p == '-', e = 0; if (*p == '-' || *p == '+') p++;
        while (wu_isdigit(*p)) { if (e < 30000) e = e * 10 + *p - '0'; p++; }
        int64_t fr = 0, d = 1; if (*p == '.') { p++; while (wu_isdigit(*p)) { if (d < 100000) { fr = fr * 10 + *p - '0'; d *= 10; } p++; } }
        int32_t x = (int32_t)(((int64_t)(e > 32000 ? 32000 : e) << 16) + (fr << 16) / d); v[n++] = neg ? -x : x;
        while (*p && *p != ',') p++;
    }
    return wf_web_inst(f->face, tag, v, n);
}
/* font-family como la devuelve getComputedStyle: los nombres que no son una sola palabra, entre comillas dobles */
static void familia_txt(const char *v, char *o, uint32_t max)
{
    uint32_t k = 0; if (!v) { wu_copy(o, "\"Times New Roman\"", max); return; }
    for (const char *p = v; *p;) {
        while (wu_isspace(*p) || *p == ',') p++;
        if (!*p) break;
        char q = *p == '"' || *p == '\'' ? *p++ : 0; const char *s = p; while (*p && (q ? *p != q : *p != ',')) p++;
        const char *e = p; if (q && *p) p++; while (!q && e > s && wu_isspace(e[-1])) e--;
        int com = e == s || wu_isdigit(*s); for (const char *z = s; z < e; z++) if (!wu_isalpha(*z) && !wu_isdigit(*z) && *z != '-' && *z != '_' && (unsigned char)*z < 0x80) com = 1;
        if (k + (uint32_t)(e - s) + 6 > max) break;
        if (k) { o[k++] = ','; o[k++] = ' '; }
        if (com) o[k++] = '"';
        memcpy(o + k, s, (size_t)(e - s)); k += (uint32_t)(e - s); if (com) o[k++] = '"';
        while (*p && *p != ',') p++;
    }
    o[k < max ? k : max - 1] = 0;
}
/* como lo devuelve getComputedStyle: por orden de eje, y el ultimo de cada uno */
static void fvar_txt(const char *v, char *o, uint32_t max, int ras)      /* ras: los de font-feature-settings (el 1 no se escribe) */
{
    const char *t[16]; int n = 0; uint32_t k = 0; if (!v) { wu_copy(o, "normal", max); return; }
    for (const char *p = v; *p && n < 16;) { while (*p && *p != '"' && *p != '\'') p++; if (!*p || wu_strlen(p) < 6) break; int i = 0; while (i < n && memcmp(t[i] + 1, p + 1, 4) < 0) i++; if (i == n || memcmp(t[i] + 1, p + 1, 4)) { for (int j = n++; j > i; j--) t[j] = t[j - 1]; } t[i] = p; while (*p && *p != ',') p++; }
    o[0] = 0;
    for (int i = 0; i < n; i++) { const char *p = t[i] + 6; while (wu_isspace(*p)) p++; const char *e = p; while (*e && *e != ',' && !wu_isspace(*e)) e++; if (k + 12 + (uint32_t)(e - p) > max) break; if (i) k += wu_copy(o + k, ", ", max - k); o[k++] = '"'; memcpy(o + k, t[i] + 1, 4); k += 4; o[k++] = '"'; if (ras && (e == p || (e == p + 1 && *p == '1') || (e == p + 2 && p[1] == 'n'))) { o[k] = 0; continue; } o[k++] = ' '; if (ras && *p == 'o') { p = "0"; e = p + 1; } memcpy(o + k, p, (size_t)(e - p)); k += (uint32_t)(e - p); o[k] = 0; }
}
#if defined(SOMA_WEBSVC) && defined(__x86_64__)
/* SOMA_343_DESCARGAS: en el proceso del navegador las imagenes se descargan de WDL_RES en WDL_RES, cada una en su corrutina (web_dl.h).
 * La descarga solo trae los bytes; decodificar se hace aqui, en el bucle principal, como antes. Cada trabajo lleva su propia copia
 * de la URL y del referente, y al recogerlo se comprueba que la pagina, la imagen y la URL siguen siendo las mismas. */
#define SOMA_DL 1
#include "web_dl.h"
static int url_blocked(const char *u);                           /* SOMA_344_SCRIPTS: definidas mas abajo */
static int under_template(const struct wnode *n); static int js_modules_on(struct wpage *p);
struct dlimg { int used, done, kind; struct wpage *p; uint64_t t0; int idx; uint32_t hash; struct wnode *node; char *url, *ref; struct wn_resp rs; int rc;
    int hilo, dr, mw, mh; uint32_t anima; struct wimg im; };   /* SOMA_1031_NUCLEOS: hilo: que ayudante la decodifica (+1); im y dr, lo que ha sacado */
enum { DLK_IMG = 0, DLK_SCRIPT = 1, DLK_FONT = 2 };              /* SOMA_344_SCRIPTS: tambien scripts; SOMA_348: y fuentes web */
static struct dlimg dl_jobs[WDL_RES];
/* SOMA_1117_FOTOS: se corto a medias (la red, o el servidor): se pide desde donde iba, hasta tres veces. Si el servidor no sabe seguir y la manda entera, vale esa */
static void foto_sigue(const struct wn_req *rq, struct wn_resp *rs, int rc)
{
    for (int v = 0; v < 3 && rc == 0 && rs->body && rs->status == 200 && (rs->corte == WN_CORTE_RED || rs->corte == WN_CORTE_TIEMPO) && rs->len >= 4096 && rs->len < rq->max_body; v++) {
        struct wn_req q = *rq; struct wn_resp r; char cab[64] = "range: bytes="; int k = 13; k += wu_itoa((int)rs->len, cab + k); wu_copy(cab + k, "-\r\n", sizeof cab - (uint32_t)k);
        memset(&r, 0, sizeof r); q.cab_pagina = cab; q.quiere_cab = 1; q.max_body = rq->max_body - rs->len;
        if (wb_network_fetch(&q, &r) != 0 || !r.body || !r.len) { wn_free(&r); return; }
        const char *cr = r.cab ? wu_findi(r.cab, "\ncontent-range:") : 0; if (cr) { cr += 15; while (*cr == ' ') cr++; if (wu_startsi(cr, "bytes ")) cr += 6; }
        if (r.status == 206 && cr && (uint32_t)wu_atoi(cr) == rs->len) {
            struct wb b = {0}; if (!wb_reserve(&b, rs->len + r.len + 1)) { wb_free(&b); wn_free(&r); return; }
            wb_addn(&b, rs->body, rs->len); wb_addn(&b, r.body, r.len); kfree(rs->body); rs->body = b.p; rs->len = b.len; rs->corte = r.corte; wn_free(&r);
        } else if (r.status == 200 && r.len > rs->len) { wn_free(rs); *rs = r; } else { wn_free(&r); return; }
    }
}
static void dl_img_job(void *arg)
{
    struct dlimg *j = (struct dlimg *)arg;
    struct wn_req rq; memset(&rq, 0, sizeof rq); memset(&j->rs, 0, sizeof j->rs);
    rq.url = j->url; rq.referer = j->ref; rq.timeout_ms = 15000; rq.sigue = 1; rq.max_body = WP_MAX_FOTO; rq.want_binary = 1; rq.accept = img_accept347(); rq.sec_dest = "image";
    j->rc = hc_fetch(&rq, &j->rs);   /* SOMA_353: puede salir de la cache */
    foto_sigue(&rq, &j->rs, j->rc);
    if (j->rc == 0 && j->rs.body && j->rs.status >= 200 && j->rs.status < 300 && !j->rs.via_gateway && wu_startsi(j->url, "http://") &&
        img_needs_gateway((const uint8_t *)j->rs.body, j->rs.len)) {                    /* como la carga en sincrono: WebP/AVIF por la pasarela */
        struct wn_resp r2; struct wn_req g = rq; g.via_gateway = 1;
        if (wb_network_fetch(&g, &r2) == 0 && r2.body && r2.status >= 200 && r2.status < 300 && !img_needs_gateway((const uint8_t *)r2.body, r2.len)) { wn_free(&j->rs); j->rs = r2; }
        else wn_free(&r2);
    }
    j->done = 1;
}
/* SOMA_348_FUENTES_WEB: descarga de una fuente de @font-face (en el hilo de descargas); se convierte al recogerla */
#include "web_wfont.h"
static void dl_font_job(void *arg)
{
    struct dlimg *j = (struct dlimg *)arg;
    struct wn_req rq; memset(&rq, 0, sizeof rq); memset(&j->rs, 0, sizeof j->rs);
    rq.url = j->url; rq.referer = j->ref; rq.timeout_ms = 15000; rq.sigue = 1; rq.max_body = WFF_MAX_IN; rq.want_binary = 1;
    rq.accept = "font/woff2,font/woff,font/ttf,application/font-woff;q=0.9,*/*;q=0.5"; rq.sec_dest = "font";
    j->rc = hc_fetch(&rq, &j->rs);   /* SOMA_353: puede salir de la cache */
    j->done = 1;
}
/* una fuente ya esta: sus grosores si la hoja no los dice, y los otros trozos (unicode-range) de la misma letra */
static void fuente_puesta(struct wcfont *f, int n, int i, int face)
{
    f[i].state = face ? 2 : 3; f[i].face = (uint8_t)face; if (!face) return;
    int a, b; if (f[i].autow && wf_web_eje(face, EJE('w', 'g', 'h', 't'), &a, &b)) { f[i].w0 = (int16_t)a; f[i].w1 = (int16_t)b; }
    for (int k = 0; k < n; k++) if (k != i && f[k].state == 2 && f[k].fam == f[i].fam && f[k].italic == f[i].italic && f[k].w0 == f[i].w0 && f[k].w1 == f[i].w1) wf_web_une(face, f[k].face);      /* SOMA_1126: tambien sin unicode-range: varias @font-face iguales son una sola letra (la "FontAwesome" de Font Awesome 6 son cuatro archivos) */
}
/* los signos que no estaban en el trozo cargado: se pide el que los tenga */
static void fuentes_faltan(struct wpage *p, struct wcfont *f, int n)
{
    if (p->falta_i > wf_nfalta) p->falta_i = 0;
    for (; p->falta_i < wf_nfalta; p->falta_i++) {
        uint32_t q = wf_falta[p->falta_i], cp = q & 0xFFFFFF; int b = (int)(q >> 24), j = -1;
        for (int i = 0; i < n && j < 0; i++) if (f[i].state == 2 && f[i].face == b) j = i;
        for (int i = n - 1; j >= 0 && i >= 0; i--) if (!f[i].state && !f[i].want && f[i].fam == f[j].fam && f[i].italic == f[j].italic && f[i].w0 == f[j].w0 && f[i].w1 == f[j].w1 && (!f[i].rango || wc_rango_tiene(f[i].rango, cp))) { f[i].want = 1; break; }
    }
    if (wf_nfalta >= 512) wf_nfalta = 0;
}
static int load_data_url(const char *url, struct wn_resp *rs);
static int fuente_datos(const char *u, int fl)                            /* @font-face con la fuente dentro (data:) */
{
    uint32_t key = wu_hash(u, wu_strlen(u)); int face = wf_web_find(key); if (face) return face;
    struct wn_resp rs; memset(&rs, 0, sizeof rs); if (load_data_url(u, &rs) != 0) return 0;
    uint8_t *sf = 0; uint32_t sn = 0; if (wff_to_sfnt((const uint8_t *)rs.body, rs.len, &sf, &sn) == 0 && !(face = wf_web_add(sf, sn, key, fl))) kfree(sf);
    wn_free(&rs); return face;
}
static void font_done(struct wpage *p, struct dlimg *j)
{
    uint32_t key = wu_hash(j->url, wu_strlen(j->url)); int face = 0; const char *why = 0;
    if (j->rc == 0 && j->rs.body && j->rs.status >= 200 && j->rs.status < 300) {
        uint8_t *sf = 0; uint32_t sn = 0; int r = wff_to_sfnt((const uint8_t *)j->rs.body, j->rs.len, &sf, &sn);
        if (r == 0) { face = wf_web_add(sf, sn, key, (int)j->hash); if (!face) { kfree(sf); why = "no cabe o no se puede leer"; } }
        else why = wff_error(r);
    } else why = j->rs.err[0] ? j->rs.err : "no se pudo descargar";
    if (!face) { char m[200]; uint32_t k = wu_copy(m, "fuente web: ", sizeof m); k += wu_copy(m + k, why, sizeof m - k); k += wu_copy(m + k, " (", sizeof m - k); k += wu_copy(m + k, j->url, 120 < sizeof m - k ? 120 : sizeof m - k); wu_copy(m + k, ")", sizeof m - k); wlog(1, m); }
    if (j->p != p || j->t0 != p->load_t0 || !p->css) return;           /* de otra pagina: queda en la cache de caras */
    int n; struct wcfont *f = wc_fonts(p->css, &n);
    for (int i = 0; i < n; i++) {
        if (f[i].state != 1) continue;
        char u[WN_URL_MAX]; abs_url(p, f[i].url, u, sizeof u);
        if (!wu_streq(u, j->url)) continue;
        if (!face && wc_fuente_otra(p->css, &f[i])) { f[i].state = 0; f[i].want = 1; continue; }      /* SOMA_1122: src: url(a.woff2), url(a.woff): si la primera falla, la siguiente */
        if (!face && j->rs.status >= 400 && j->rs.status < 500) f[i].nada = 1;
        fuente_puesta(f, n, i, face);
    }
    wc_inc_fuentes(p->css); p->recoloca = p->entera = 1; if (!p->need_style) p->need_style = 2;       /* se vuelve a maquetar con la fuente (font-display: swap) */
}
static int dl_free_slots(void);
static int dl_font_inflight(const struct wpage *p) { int k = 0; for (int i = 0; i < WDL_RES; i++) if (dl_jobs[i].used && dl_jobs[i].kind == DLK_FONT && dl_jobs[i].p == p) k++; return k; }
/* pide las fuentes de @font-face que usa algun elemento; las ya cargadas en otra pagina se toman de la cache */
static void fonts_scan(struct wpage *p)
{
    if (!p->css) return;
    int n, changed = 0, pedidas = 0; struct wcfont *f = wc_fonts(p->css, &n);
    fuentes_faltan(p, f, n);                                     /* SOMA_995 */
    for (int i = 0; i < n; i++) if (f[i].state) pedidas++;
    for (int i = 0; i < n; i++) {
        if (!f[i].want || f[i].state) continue;
        if (wu_strnieq(f[i].url, "data:", 5)) { fuente_puesta(f, n, i, fuente_datos(f[i].url, (f[i].w1 >= 600) | f[i].italic << 1)); changed = 1; continue; }   /* SOMA_995 */
        char u[WN_URL_MAX]; abs_url(p, f[i].url, u, sizeof u);
        int face = wf_web_find(wu_hash(u, wu_strlen(u)));
        if (face) { fuente_puesta(f, n, i, face); changed = 1; continue; }
        if (wp_url_is_local(u) && wp_doc_is_local(p)) {                  /* SOMA_1333: la letra de una pagina guardada en el equipo, que esta a su lado: no se cargaba nunca */
            struct wn_resp rs; memset(&rs, 0, sizeof rs); uint8_t *sf = 0; uint32_t sn = 0; face = 0;
            if (load_file_url(u, &rs) == 0 && wff_to_sfnt((const uint8_t *)rs.body, rs.len, &sf, &sn) == 0 && !(face = wf_web_add(sf, sn, wu_hash(u, wu_strlen(u)), (f[i].w1 >= 600) | f[i].italic << 1))) kfree(sf);
            wn_free(&rs); if (face) { fuente_puesta(f, n, i, face); changed = 1; } else f[i].state = 3;
            continue;
        }
        if ((!wu_startsi(u, "http://") && !wu_startsi(u, "https://")) || url_blocked(u) || pedidas >= 60) { f[i].state = 3; continue; }
        int dup = 0; for (int k = 0; k < n; k++) if (k != i && f[k].state == 1) { char u2[WN_URL_MAX]; abs_url(p, f[k].url, u2, sizeof u2); if (wu_streq(u, u2)) { dup = 1; break; } }
        if (dup) { f[i].state = 1; continue; }                           /* la misma fuente (variable) para varios pesos: una descarga */
        if (dl_font_inflight(p) >= 2 || dl_free_slots() <= 1) break;
        struct dlimg *j = 0; for (int k = 0; k < WDL_RES; k++) if (!dl_jobs[k].used) { j = &dl_jobs[k]; break; }
        if (!j) break;
        memset(j, 0, sizeof *j); j->kind = DLK_FONT;
        j->url = sdup(u); j->ref = sdup(p->url);
        if (!j->url || !j->ref) { kfree(j->url); kfree(j->ref); j->url = j->ref = 0; break; }
        j->p = p; j->t0 = p->load_t0; j->hash = (uint32_t)((f[i].w1 >= 600) | f[i].italic << 1); j->used = 1;
        if (wdl_start(dl_font_job, j) != 0) { kfree(j->url); kfree(j->ref); j->url = j->ref = 0; j->used = 0; break; }
        f[i].state = 1; pedidas++;
    }
    if (changed) { wc_inc_fuentes(p->css); p->recoloca = p->entera = 1; if (!p->need_style) p->need_style = 2; }
}
static int dl_busy(const struct wpage *p) { for (int i = 0; i < WDL_RES; i++) if (dl_jobs[i].used && (!dl_jobs[i].done || dl_jobs[i].hilo) && dl_jobs[i].p == p && dl_jobs[i].kind == DLK_IMG) return 1; return 0; }
static void dl_job_free(struct dlimg *j) { wn_free(&j->rs); kfree(j->url); kfree(j->ref); j->url = j->ref = 0; j->used = j->done = 0; }
/* SOMA_1031_NUCLEOS: las fotos se decodifican en otro nucleo mientras la pagina sigue: una grande para la pagina entera decimas de segundo, y al desplazar
 * se notaba. Los SVG, aqui (usan una estructura comun); las pequenas tambien, que cuesta mas pedir el nucleo */
#define IMG_HILO_MIN 6000
#if defined(SOMA_HILOS)
static void img_hilo(void *a) { struct dlimg *j = (struct dlimg *)a; if (j->anima) { j->dr = wi_decode_anim((const uint8_t *)j->rs.body, j->rs.len, &j->im, j->anima); return; } j->dr = wi_decode_fit((const uint8_t *)j->rs.body, j->rs.len, &j->im, j->mw, j->mh); }
#endif
/* 1 = esta en ello (o hay otras por delante): no se recoge todavia */
static int img_reparte(struct dlimg *j, const struct wp_img *e)
{
#if defined(SOMA_HILOS)
    const uint8_t *d = (const uint8_t *)j->rs.body; uint32_t n = j->rs.len; int w1325, h1325;
    if (!e->sacando && !e->px && (e->size_dep || e->js_want) && !e->painted && foto_mide(d, n, &w1325, &h1325)) return 0;      /* SOMA_1325: se guarda como viene */
    if (j->hilo < 0 || n < IMG_HILO_MIN || fmt180_off() || wi_is_svg(d, n)) return 0;
    j->anima = wi_anim_frames(d, n) > 1 ? anima_cabe(j->p) : 0; if (!j->anima && wi_anim_frames(d, n) > 1) return 0;      /* SOMA_1302: las animaciones tambien: un GIF de publicidad eran dos decimas */
    memset(&j->im, 0, sizeof j->im); img_medida(e, &j->mw, &j->mh);
    int h = wh_lanza(img_hilo, j); if (h >= 0) { j->hilo = h + 1; return 1; }
    int van = 0; for (int i = 0; i < WDL_RES; i++) van += dl_jobs[i].used && dl_jobs[i].hilo > 0;
    return van > 0 && n > 60000;                                       /* todos ocupados con otras: las grandes esperan; las demas, aqui */
#else
    (void)j; (void)e; return 0;
#endif
}
static void prec_barre(void);
static int dl_collect(struct wpage *p)
{
    int did = 0; prec_barre(); const uint64_t t0 = now_ms();
    for (int i = 0; i < WDL_RES; i++) {
        struct dlimg *j = &dl_jobs[i];
        if (!j->used || !j->done) continue;
        if (did && now_ms() - t0 >= IMG_TURNO) break;                      /* SOMA_1302: lo que queda, en el siguiente turno, que es enseguida */
#if defined(SOMA_HILOS)
        int ya = 0; if (j->hilo > 0) { int q = wh_sigue(j->hilo - 1); if (q == 1) continue; ya = q == 0; j->hilo = -1; if (q < 0) memset(&j->im, 0, sizeof j->im); }   /* si se ha muerto, se prueba aqui */
        if (ya && (j->p != p || p->load_t0 != j->t0)) { wi_free(&j->im); ya = 0; }
#endif
        if (j->p != p && pag_viva(j->p)) continue;                    /* SOMA_984: de otra pestana: la recoge ella */
        if (j->kind == DLK_SCRIPT) { if (j->p != p || j->t0 != p->load_t0) dl_job_free(j); continue; }   /* script de otra pagina: fuera; de esta, lo recoge su turno */
        if (j->kind == DLK_FONT) { font_done(p, j); dl_job_free(j); did = 1; continue; }   /* SOMA_348 */
        int valid = j->p == p && p->load_t0 == j->t0 && j->idx >= 0 && j->idx < p->nimg && (p->imgs[j->idx].state == 4 || p->imgs[j->idx].sacando) &&
                    p->imgs[j->idx].hash == j->hash && wu_streq(p->imgs[j->idx].url, j->url);
        if (valid) {
            struct wp_img *e = &p->imgs[j->idx]; int bien = j->rc == 0 && j->rs.body && j->rs.status >= 200 && j->rs.status < 300;
#if defined(SOMA_HILOS)
            if (bien && !ya && img_reparte(j, e)) continue;
            if (ya && j->anima && (j->dr != 0 || j->im.frames < 2)) { wi_free(&j->im); ya = 0; }      /* no ha salido: como siempre */
            if (ya) { s_ya = &j->im; s_ya_dr = j->dr; }
#endif
            if (p->img_pending > 0) p->img_pending--;
            if (bien) { img_decode_into(p, e, (const uint8_t *)j->rs.body, j->rs.len); s_ya = 0; }
            else if (j->rc != -13 && j->rc != 0 && j->rs.status == 0 && e->tries < 3 && !p->stop) {   /* un fallo de red: otra vez */
                e->state = 1; p->img_pending++;
                e->retry_at = (uint32_t)web_now_ms() + (e->tries < 2 ? 400u : 1500u); if (!e->retry_at) e->retry_at = 1;   /* SOMA_345: con espera */
            }
            else if (!foto_se_queda(p, e)) { e->state = 3; img_note_fail(p, e->url, j->rs.err[0] ? j->rs.err : (j->rc ? "error de red" : "estado HTTP"), j->rs.status, j->rs.len); }
            did = 1;
        }
#if defined(SOMA_HILOS)
        else if (ya) wi_free(&j->im);
#endif
        wn_free(&j->rs); kfree(j->url); kfree(j->ref);
        j->url = j->ref = 0; j->used = j->done = j->hilo = 0;
    }
    return did;
}
/* SOMA_1325: descodifica las guardadas que ya se sabe a que tamano se ven y estan cerca (por el mismo camino que las que acaban de bajar: en otro nucleo) */
static void foto_saca(struct wpage *p)
{
    img_scan(p); const int lim = foto_lim(p); int libres = 0; for (int i = 0; i < WDL_RES; i++) libres += !dl_jobs[i].used;
    while (libres-- > 0) {
        struct wp_img *e = 0; for (int i = 0; i < p->nimg; i++) { struct wp_img *x = &p->imgs[i]; if (x->crudo && (x->ya || (p->lay && !x->size_dep && x->dw > 0 && x->dh > 0 && x->dist <= lim)) && (!e || x->dist < e->dist)) e = x; }
        if (!e) return;
        struct dlimg *j = 0; for (int i = 0; i < WDL_RES; i++) if (!dl_jobs[i].used) { j = &dl_jobs[i]; break; }
        if (!j) return;
        memset(j, 0, sizeof *j); j->kind = DLK_IMG; j->url = sdup(e->url); j->ref = sdup(p->url); if (!j->url || !j->ref) { kfree(j->url); kfree(j->ref); j->url = j->ref = 0; return; }
        j->rs.body = (char *)e->crudo; j->rs.len = e->crudo_n; j->rs.status = 200; j->p = p; j->t0 = p->load_t0; j->idx = (int)(e - p->imgs); j->hash = e->hash; j->used = j->done = 1;
        p->crudas--; p->crudas_b -= e->crudo_n; e->crudo = 0; e->crudo_n = 0; e->sacando = 1; p->img_pending++;
    }
}
static int dl_submit(struct wpage *p, int idx)
{
    struct wp_img *e = &p->imgs[idx];
    if (!wu_startsi(e->url, "http://") && !wu_startsi(e->url, "https://")) return 0;
    struct dlimg *j = 0; for (int i = 0; i < WDL_RES; i++) if (!dl_jobs[i].used) { j = &dl_jobs[i]; break; }
    if (!j) return 0;
    memset(j, 0, sizeof *j); j->kind = DLK_IMG;
    j->url = sdup(e->url); j->ref = sdup(p->url);
    if (!j->url || !j->ref) { kfree(j->url); kfree(j->ref); j->url = j->ref = 0; return 0; }
    j->p = p; j->t0 = p->load_t0; j->idx = idx; j->hash = e->hash; j->used = 1;
    if (wdl_start(dl_img_job, j) != 0) { kfree(j->url); kfree(j->ref); j->url = j->ref = 0; j->used = 0; return 0; }
    e->state = 4; e->tries++;                                     /* en vuelo: img_pending se descuenta al recoger */
    return 1;
}
/* SOMA_344_SCRIPTS: los scripts externos se descargaban uno detras de otro (hasta 12 s cada uno) y la pagina no se maquetaba hasta
 * acabar. Ahora, al pedir uno, se adelantan los siguientes (como mucho 3, dejando siempre un hueco libre): se descargan a la vez y se
 * EJECUTAN en el orden del documento, como manda HTML. Si no hay hueco para el que toca, se descarga en sincrono (nunca espera a uno
 * adelantado: no puede quedarse atascado). */
static void dl_script_job(void *arg)
{
    struct dlimg *j = (struct dlimg *)arg;
    struct wn_req rq; memset(&rq, 0, sizeof rq); memset(&j->rs, 0, sizeof j->rs);
    rq.url = j->url; rq.referer = j->ref; rq.timeout_ms = 12000; rq.sigue = 1; rq.sec_dest = "script"; rq.max_body = WP_MAX_SCRIPT;   /* como load_sub para un script */
    j->rc = hc_fetch(&rq, &j->rs);   /* SOMA_353: puede salir de la cache */
    j->done = 1;
}
static struct dlimg *dl_find_script(struct wpage *p, struct wnode *node)
{
    for (int i = 0; i < WDL_RES; i++) { struct dlimg *j = &dl_jobs[i]; if (j->used && j->kind == DLK_SCRIPT && j->p == p && j->t0 == p->load_t0 && j->node == node) return j; }
    return 0;
}
static int dl_free_slots(void) { int n = 0; for (int i = 0; i < WDL_RES; i++) n += !dl_jobs[i].used; return n; }
static int dl_submit_script(struct wpage *p, struct wnode *node, const char *url)
{
    if (!wu_startsi(url, "http://") && !wu_startsi(url, "https://")) return 0;
    struct dlimg *j = 0; for (int i = 0; i < WDL_RES; i++) if (!dl_jobs[i].used) { j = &dl_jobs[i]; break; }
    if (!j) return 0;
    memset(j, 0, sizeof *j); j->kind = DLK_SCRIPT;
    j->url = sdup(url); j->ref = sdup(p->url);
    if (!j->url || !j->ref) { kfree(j->url); kfree(j->ref); j->url = j->ref = 0; return 0; }
    j->p = p; j->t0 = p->load_t0; j->node = node; j->used = 1;
    if (wdl_start(dl_script_job, j) != 0) { kfree(j->url); kfree(j->ref); j->url = j->ref = 0; j->used = 0; return 0; }
    return 1;
}
static int script_is_classic_or_module(struct wnode *s)
{
    const char *ty = wd_attr(s, "type");
    if (!ty || !*ty) return 1;
    return wu_strieq(ty, "module") || wu_findi(ty, "javascript") || wu_findi(ty, "ecmascript") || wu_findi(ty, "jscript");
}
/* adelanta las descargas de los siguientes scripts externos del documento (despues de `from`) */
static void dl_prefetch_scripts(struct wpage *p, struct wnode *from)
{
    int lanzados = 0;
    for (struct wnode *n = wd_walk_next(from, 0); n && lanzados < 3 && dl_free_slots() > 1; n = wd_walk_next(n, 0)) {
        if (n->type != WN_ELEM || n->tag != WT_SCRIPT || n->sel || under_template(n)) continue;
        { const char *t = wd_attr(n, "type"); if (t && wu_strieq(t, "module")) continue; }      /* SOMA_999: esos los pide su registro */
        const char *src = wd_attr(n, "src");
        if (!src || !*src || !script_is_classic_or_module(n) || (js_modules_on(p) && wd_attr(n, "nomodule"))) continue;      /* SOMA_1030: los nomodule no se ejecutan: se bajaban para nada */
        if (dl_find_script(p, n)) { lanzados++; continue; }
        char u[WN_URL_MAX]; abs_url(p, src, u, sizeof u);
        if (url_blocked(u)) continue;
        if (dl_submit_script(p, n, u)) lanzados++;
    }
}
static int script_fetch_dl(struct wpage *p, struct wnode *node, const char *url, struct wn_resp *rs, int *rc)
{
    wdl_pump();
    struct dlimg *j = dl_find_script(p, node);
    if (j && !wu_streq(j->url, url)) { dl_job_free(j); j = 0; }       /* el src cambio: no vale */
    if (j) {
        if (!j->done) { dl_prefetch_scripts(p, node); return 0; }   /* en camino: volver en el siguiente turno */
        *rs = j->rs; *rc = j->rc; memset(&j->rs, 0, sizeof j->rs);
        dl_job_free(j);
        dl_prefetch_scripts(p, node);
        return 1;
    }
    if (!dl_submit_script(p, node, url)) return -1;                   /* sin hueco (o no es http): en sincrono, como antes */
    dl_prefetch_scripts(p, node);
    return 0;
}
/* un turno a cada descarga, recoger lo terminado y lanzar las pendientes mas cercanas mientras haya hueco */
static int img_load_dl(struct wpage *p)
{
    wdl_pump();
    int got = dl_collect(p), started = 0, sync_best = -1;
    fonts_scan(p);                                               /* SOMA_348_FUENTES_WEB */
    img_scan(p);
    int lim = p->vh > 0 ? p->vh + p->vh / 2 : 900, waiting = 0;
    uint32_t now32 = (uint32_t)web_now_ms();
    for (int round = 0; round <= WDL_RES; round++) {
        int best = -1;
        for (int i = 0; i < p->nimg; i++) {
            struct wp_img *x = &p->imgs[i]; if (x->state != 1) continue;
            if (x->retry_at) { if ((int32_t)(now32 - x->retry_at) < 0) continue; x->retry_at = 0; }   /* SOMA_345: aun esperando para repetir */
            if (p->lay ? x->dist <= lim : !x->aplazada) { if (best < 0 || x->dist < p->imgs[best].dist) best = i; }
            else if (round == 0) waiting++;
        }
        if (round == 0) p->img_waiting = waiting;
        if (best < 0) break;
        if (dl_submit(p, best)) { started++; continue; }
        if (!wu_startsi(p->imgs[best].url, "http://") && !wu_startsi(p->imgs[best].url, "https://")) sync_best = best;   /* data:, soma-svg:, archivos */
        break;                                                     /* o no queda hueco: ya se lanzara al recoger */
    }
    if (got || started) return 1;
    if (sync_best >= 0) return img_load_index(p, sync_best);
    return 0;
}
#endif
/* hacen falta los puntos en este momento: si la tiene un ayudante, se le espera */
static void foto_ahora(struct wpage *p, struct wp_img *e)
{
    const int i = (int)(e - p->imgs); foto_ya(p, e);
#if defined(SOMA_DL)
    for (const uint64_t t0 = now_ms(); p->imgs[i].sacando && now_ms() - t0 < 3000;) if (!dl_collect(p)) web_yield();
#endif
    (void)i;
}
#if !defined(SOMA_DL)
static void foto_saca(struct wpage *p)                                   /* SOMA_1325: sin descargas a la vez: aqui, por turnos */
{
    img_scan(p); const int lim = foto_lim(p); const uint64_t t0 = now_ms();
    for (int i = 0; i < p->nimg && now_ms() - t0 < IMG_TURNO; i++) { struct wp_img *x = &p->imgs[i]; if (x->crudo && (x->ya || (p->lay && !x->size_dep && x->dw > 0 && x->dh > 0 && x->dist <= lim))) foto_ya(p, x); }
}
#endif
/* carga la imagen pendiente mas cercana a la pantalla; devuelve 1 si hizo algo (0 = no queda ninguna cerca) */
static int img_load_one(struct wpage *p)
{
#if defined(SOMA_DL)
    return img_load_dl(p);                                       /* SOMA_343_DESCARGAS */
#endif
#if SOMA_WEB_ASYNC_IMAGES
    /* Recoger una respuesta completada sin bloquear la cola de eventos. */
    if (soma151_collect(p)) return 1;
    if (soma151_busy(p)) return 0;
#endif
    img_scan(p);
    int best = -1, lim = p->vh > 0 ? p->vh + p->vh / 2 : 900, waiting = 0;
    for (int i = 0; i < p->nimg; i++) {
        struct wp_img *x = &p->imgs[i]; if (x->state != 1) continue;
        if (p->lay ? x->dist <= lim : !x->aplazada) { if (best < 0 || x->dist < p->imgs[best].dist) best = i; }   /* SOMA_341 */
        else waiting++;
    }
    p->img_waiting = waiting;
    for (int i = best; i >= 0; i = -1) {
#if SOMA_WEB_ASYNC_IMAGES
        struct wp_img *e = &p->imgs[i];
        if ((wu_startsi(e->url, "http://") || wu_startsi(e->url, "https://")) && soma151_submit(p, i)) {
            e->state = 4; /* en vuelo; img_pending se decrementa solo al recibir */
            e->tries++;
            return 0;
        }
#endif
        return img_load_index(p, i);
    }
    return 0;
}
static uint32_t s_med_col[2];                                           /* SOMA_1326: colocaciones de mas de 16 ms y la mas larga (con sus estilos) */
/* SOMA_1326_MEMORIA_JS: que para la pagina y en que se va la memoria, como texto; y se empieza a contar otra vez (navegador fluidez, navegador js) */
int wp_medidas(struct wpage *p, int modo, char *t, uint32_t cap)
{
    uint32_t m[10], k = 0; wjs_medidas(p->js, m, modo);
#define MD_T(x) k += wu_copy(t + k, x, cap - k)
#define MD_N(x) do { char n_[24]; wu_itoa((int64_t)(x), n_); MD_T(n_); } while (0)
    if (cap < 500) return 0;
    if (modo) { MD_T(m[9] ? "JavaScript por instrucciones" : "JavaScript por el \303\241rbol"); MD_T(", en las p\303\241ginas que se abran desde ahora."); return (int)k; }
    MD_T("  JavaScript ("); MD_T(m[9] ? "por instrucciones" : "por el \303\241rbol"); MD_T("): la tarea m\303\241s larga "); MD_N(m[1]); MD_T(" ms; de m\303\241s de 16 ms: "); MD_N(m[0]);
    MD_T("\n  recoger memoria: "); MD_N(m[2]); MD_T(" veces, "); MD_N(m[3]); MD_T(" ms en total, la peor "); MD_N(m[4]); MD_T(" ms; de 16 ms o m\303\241s: "); MD_N(m[5]); MD_T("; sin parar la p\303\241gina: "); MD_N(m[6]);      /* SOMA_1343 */
    if (m[7]) { MD_T("; FALTA "); MD_N(m[7]); }
    MD_T("\n  estilos y colocar: la vez m\303\241s larga "); MD_N(s_med_col[1]); MD_T(" ms; de m\303\241s de 16 ms: "); MD_N(s_med_col[0]);
    MD_T("\n  memoria: JavaScript "); MD_N(m[8] >> 10); MD_T(" MB, fotos "); MD_N(p->img_bytes >> 20); MD_T(" MB y "); MD_N(p->crudas_b >> 10); MD_T(" KB sin descodificar (de "); MD_N(p->crudas); MD_T(")\n");
#undef MD_T
#undef MD_N
    s_med_col[0] = s_med_col[1] = 0; return (int)k;
}
static void img_seed(struct wpage *p, const char *url, const char *data, uint32_t len)
{
    uint32_t h = wu_hash(url, wu_strlen(url)); struct wp_img *e = img_find(p, url, h); if (!e) e = img_add(p, url, h);
    if (e) img_decode_into(p, e, (const uint8_t *)data, len);
}

/* ------------------------------------------------------------ hojas de estilo */
static int css_deferida348(struct wnode *n);              /* SOMA_348: definidas mas abajo */
static const char *media_deferida348(struct wnode *n);
static int is_abs_ref(const char *s) { return has_scheme(s) || (s[0] == '/' && s[1] == '/') || s[0] == '#'; }
static void css_absolutize(const char *css, uint32_t n, const char *base, struct wb *o)
{
    for (uint32_t i = 0; i < n; ) {
        if (css[i] == '/' && i + 1 < n && css[i + 1] == '*') { uint32_t j = i + 2; while (j + 1 < n && !(css[j] == '*' && css[j + 1] == '/')) j++; j = j + 2 < n ? j + 2 : n; wb_addn(o, css + i, j - i); i = j; continue; }
        if (css[i] == '"' || css[i] == '\'') { uint32_t j = i + 1; while (j < n && css[j] != css[i] && css[j] != '\n') j += css[j] == '\\' ? 2 : 1; j = j + 1 < n ? j + 1 : n; wb_addn(o, css + i, j - i); i = j; continue; }   /* SOMA_989: los textos, tal cual */
        int imp = (i + 7 <= n && wu_strnieq(css + i, "@import", 7));
        int isurl = (i + 4 <= n && wu_strnieq(css + i, "url(", 4));
        if (imp) {
            uint32_t j = i + 7; wb_addn(o, css + i, 7);
            while (j < n && wu_isspace(css[j])) { wb_addc(o, css[j]); j++; }
            if (j < n && (css[j] == '"' || css[j] == '\'')) {
                char q = css[j]; uint32_t k = j + 1; while (k < n && css[k] != q) k++;
                char ref[WN_URL_MAX], res[WN_URL_MAX]; wu_copyn(ref, css + j + 1, k - j - 1 < sizeof ref - 1 ? k - j - 1 : sizeof ref - 1, sizeof ref);
                if (!is_abs_ref(ref) && wn_url_resolve(base, ref, res, sizeof res) == 0) { wb_addc(o, '"'); wb_add(o, res); wb_addc(o, '"'); } else wb_addn(o, css + j, k + 1 - j);
                i = k < n ? k + 1 : n; continue;
            }
            i = j; continue;
        }
        if (isurl) {
            uint32_t j = i + 4; while (j < n && wu_isspace(css[j])) j++;
            char q = 0; if (j < n && (css[j] == '"' || css[j] == '\'')) q = css[j++];
            /* SOMA_989: con sus \" dentro (los dibujos en data:), y sin cortar los largos: solo se rehace lo que es relativo */
            uint32_t k = j; while (k < n && (q ? css[k] != q : css[k] != ')')) k += css[k] == '\\' ? 2 : 1;
            if (k > n) k = n;
            uint32_t e = k; while (e > j && wu_isspace(css[e - 1])) e--;
            if (q && k < n) k++;
            while (k < n && css[k] != ')') k++;
            char ref[WN_URL_MAX], res[WN_URL_MAX]; uint32_t rl = e - j; wu_copyn(ref, css + j, rl < sizeof ref - 1 ? rl : sizeof ref - 1, sizeof ref);
            if (rl < sizeof ref - 1 && !is_abs_ref(ref) && ref[0] && wn_url_resolve(base, ref, res, sizeof res) == 0) { wb_add(o, "url(\""); wb_add(o, res); wb_add(o, "\")"); }
            else wb_addn(o, css + i, (k < n ? k + 1 : n) - i);
            i = k < n ? k + 1 : n; continue;
        }
        wb_addc(o, css[i]); i++;
    }
}
/* SOMA_1008: la hoja que se mete dentro de un @media {...} no puede salirse de el: fuera las llaves de cierre que sobran (la de imprimir de aemet.es tiene
 * una y desde ahi se aplicaba a la pantalla) y se cierran las que falten */
static void css_equilibra(struct wb *o, const char *s, uint32_t n)
{
    int d = 0; uint32_t a = 0;
    for (uint32_t i = 0; i < n; i++) {
        char c = s[i];
        if (c == '\\') i++;
        else if (c == '"' || c == '\'') { while (i + 1 < n && s[i + 1] != c && s[i + 1] != '\n') { i++; if (s[i] == '\\') i++; } i++; }
        else if (c == '/' && i + 1 < n && s[i + 1] == '*') { i += 2; while (i + 1 < n && !(s[i] == '*' && s[i + 1] == '/')) i++; i++; }
        else if (c == '{') d++;
        else if (c == '}') { if (d) d--; else { wb_addn(o, s + a, i - a); a = i + 1; } }
    }
    if (a < n) wb_addn(o, s + a, n - a);
    wb_add(o, "\n"); while (d-- > 0) wb_addc(o, '}');
}
static void add_sheet_text(struct wpage *p, const char *css, uint32_t n, const char *media, const char *base_for_urls)
{
    struct wb t = {0};
    const char *src = css; uint32_t sl = n;
    if (base_for_urls) { css_absolutize(css, n, base_for_urls, &t); src = t.p ? t.p : ""; sl = t.len; }
    int wrap = media && *media && !wu_strieq(media, "all") && !wu_strieq(media, "screen");
    if (wrap) {
        struct wb w = {0}; wb_add(&w, "@media "); wb_add(&w, media); wb_add(&w, "{"); css_equilibra(&w, src, sl); wb_add(&w, "}");
        if (w.p) wc_add_sheet(p->css, w.p, w.len, 1);
        wb_free(&w);
    } else if (sl) wc_add_sheet(p->css, src, sl, 1);
    if (!p->hover_rules && wu_find(src, ":hover")) p->hover_rules = 1;
    wb_free(&t);
}
static int rel_has(const char *rel, const char *tok)
{
    uint32_t tl = wu_strlen(tok); if (!rel) return 0;
    for (const char *s = rel; *s; ) {
        while (wu_isspace(*s)) s++;
        const char *e = s; while (*e && !wu_isspace(*e)) e++;
        if ((uint32_t)(e - s) == tl && wu_strnieq(s, tok, tl)) return 1;
        s = e;
    }
    return 0;
}
static void fetch_sheet(struct wpage *p, const char *url, const char *media)
{
    struct wn_resp rs; set_status(p, WPS_BUSY, "Descargando hoja de estilo...");
    if (load_sub(p, url, 0, 0, 0, 0, 0, WP_MAX_CSS, 12000, &rs) == 0 && rs.body && rs.status >= 200 && rs.status < 300) {   /* SOMA_191 */
        to_utf8(p, &rs, 0);
        add_sheet_text(p, rs.body, rs.len, media, rs.final_url[0] ? rs.final_url : url);
    } else { char m[160] = "CSS no disponible: "; wu_copy(m + 19, url, sizeof m - 19); wlog(1, m); }
    wn_free(&rs);
}
#if defined(SOMA_DL)
/* SOMA_352_MENOS_MAQUETAR: las hojas de estilo enlazadas se piden todas a la vez (hasta WDL_RES, en las corrutinas de web_dl) y se
 * anaden en el orden del documento, que es el de la cascada. Antes se bajaban una detras de otra: con 8 hojas a 300 ms, 2,4 s
 * antes de ver nada. Un trabajo que no se recoge (la pagina se paro, o ya no hace falta) se libera cuando termina. */
struct cssjob { int used, done, rc, orphan; struct wpage *p; uint64_t t0; struct wnode *node; char *url, *ref; struct wn_resp rs; };
static struct cssjob css_jobs[WDL_RES];
static void css_job_fn(void *arg)
{
    struct cssjob *j = (struct cssjob *)arg;
    struct wn_req rq; memset(&rq, 0, sizeof rq); memset(&j->rs, 0, sizeof j->rs);
    rq.url = j->url; rq.referer = j->ref; rq.timeout_ms = 12000; rq.sigue = 1; rq.max_body = WP_MAX_CSS; rq.sec_dest = "style"; rq.accept = "text/css,*/*;q=0.1";   /* como fetch_sheet */
    j->rc = hc_fetch(&rq, &j->rs);   /* SOMA_353: puede salir de la cache */
    j->done = 1;
}
static void css_job_free(struct cssjob *j) { wn_free(&j->rs); kfree(j->url); kfree(j->ref); j->url = j->ref = 0; j->used = j->done = j->orphan = 0; j->node = 0; j->p = 0; }
static int css_link_wanted(struct wnode *n)
{
    return n->type == WN_ELEM && n->sel != 7 && (n->flags & WNF_INDOC || n->parent) && n->tag == WT_LINK &&
           (rel_has(wd_attr(n, "rel"), "stylesheet") || css_deferida348(n)) && !rel_has(wd_attr(n, "rel"), "alternate");
}
static struct cssjob *css_job_of(struct wpage *p, struct wnode *n)
{
    for (int i = 0; i < WDL_RES; i++) { struct cssjob *j = &css_jobs[i]; if (j->used && !j->orphan && j->p == p && j->t0 == p->load_t0 && j->node == n) return j; }
    return 0;
}
static void css_prefetch(struct wpage *p)
{
    for (int i = 0; i < WDL_RES; i++) { struct cssjob *j = &css_jobs[i]; if (j->used && j->done && (j->orphan || (j->p != p && !pag_viva(j->p)) || (j->p == p && j->t0 != p->load_t0))) css_job_free(j); }
    int seen = 0;
    for (struct wnode *n = p->doc->root; n && seen < 30 && !p->stop; n = wd_walk_next(n, 0)) {
        if (!css_link_wanted(n)) continue;
        const char *href = wd_attr(n, "href"); if (!href || !*href) continue;
        seen++;
        if (css_job_of(p, n)) continue;
        char u[WN_URL_MAX]; abs_url(p, href, u, sizeof u);
        if (!wu_startsi(u, "http://") && !wu_startsi(u, "https://")) continue;
        struct cssjob *j = 0; for (int i = 0; i < WDL_RES; i++) if (!css_jobs[i].used) { j = &css_jobs[i]; break; }
        if (!j) return;
        memset(j, 0, sizeof *j); j->url = sdup(u); j->ref = sdup(p->url);
        if (!j->url || !j->ref) { kfree(j->url); kfree(j->ref); j->url = j->ref = 0; return; }
        j->p = p; j->t0 = p->load_t0; j->node = n; j->used = 1;
        if (wdl_start(css_job_fn, j) != 0) { kfree(j->url); kfree(j->ref); j->url = j->ref = 0; j->used = 0; return; }   /* sin hueco: el resto, como antes */
    }
}
/* 1 = la hoja de n llego por un trabajo adelantado (y ya esta anadida); 0 = hay que pedirla en sincrono */
static int css_take(struct wpage *p, struct wnode *n, const char *url, const char *media)
{
    struct cssjob *j = css_job_of(p, n);
    if (!j) return 0;
    if (!wu_streq(j->url, url)) { j->orphan = 1; return 0; }        /* el href cambio */
    set_status(p, WPS_BUSY, "Descargando hojas de estilo...");
    while (!j->done && !p->stop) unet_idle();                       /* mientras, avanzan las demas */
    if (!j->done) { j->orphan = 1; return 1; }                      /* pagina parada: se libera al terminar */
    if (j->rc == 0 && j->rs.body && j->rs.status >= 200 && j->rs.status < 300) {
        to_utf8(p, &j->rs, 0);
        add_sheet_text(p, j->rs.body, j->rs.len, media, j->rs.final_url[0] ? j->rs.final_url : url);
    } else { char m[160] = "CSS no disponible: "; wu_copy(m + 19, url, sizeof m - 19); wlog(1, m); n->f2 |= F2_FALLA; }
    css_job_free(j);
    css_prefetch(p);                                                /* hueco libre: la siguiente */
    return 1;
}
/* SOMA_1005_FLUIDO: 1 = las hojas que faltan ya han llegado y ponerlas no hara esperar a nadie. Si no, quedan pedidas y la pagina sigue mientras: antes, una
 * hoja metida por un script paraba la pagina entera hasta que llegaba */
static int css_listas(struct wpage *p)
{
    if (!p->doc || p->stop) return 1;
    css_prefetch(p); int seen = 0;
    for (struct wnode *n = p->doc->root; n && seen < 30; n = wd_walk_next(n, 0)) {
        if (!css_link_wanted(n)) continue;
        const char *href = wd_attr(n, "href"); if (!href || !*href) continue;
        seen++; struct cssjob *j = css_job_of(p, n); char u[WN_URL_MAX]; abs_url(p, href, u, sizeof u);
        if (!j) { if (wdl_live() && (wu_startsi(u, "http://") || wu_startsi(u, "https://"))) return 0; continue; }      /* sin hueco todavia */
        if (!j->done && wu_streq(j->url, u)) return 0;
    }
    return 1;
}
static void css_jobs_release(struct wpage *p) { for (int i = 0; i < WDL_RES; i++) { struct cssjob *j = &css_jobs[i]; if (j->used && j->p == p) { if (j->done) css_job_free(j); else j->orphan = 1; } } }
#else
#define css_listas(p) 1
#define wdl_pump() ((void)0)
#endif
#if defined(SOMA_PRECARGA)
#include "web_precarga.inc"   /* SOMA_1030_PRECARGA */
#endif
#include "web_hojas.inc"   /* SOMA_986_AMBITOS */
/* SOMA_1008: @import. Cada hoja se trae con las que ella importa delante, en profundidad (el orden de la cascada), y con su capa y su medio. Las de un
 * mismo nivel se piden a la vez. Antes iban de una en una, las de dentro detras de todas y 24 como mucho (rtve.es salia descolocada) */
static void imp_pide(struct wpage *p, const char *u)
{
#if defined(SOMA_DL)
    if (!wu_startsi(u, "http")) return;
    struct cssjob *j = 0; for (int i = 0; i < WDL_RES; i++) { struct cssjob *q = &css_jobs[i]; if (!q->used) { if (!j) j = q; } else if (!q->orphan && !q->node && q->p == p && q->url && wu_streq(q->url, u)) return; }
    if (!j) return;
    memset(j, 0, sizeof *j); j->url = sdup(u); j->ref = sdup(p->url); j->p = p; j->t0 = p->load_t0; j->used = 1;
    if (!j->url || !j->ref || wdl_start(css_job_fn, j) != 0) { kfree(j->url); kfree(j->ref); memset(j, 0, sizeof *j); }
#else
    (void)p; (void)u;
#endif
}
static int imp_coge(struct wpage *p, const char *u, struct wn_resp *rs)
{
#if defined(SOMA_DL)
    for (int i = 0; i < WDL_RES; i++) { struct cssjob *j = &css_jobs[i]; if (!j->used || j->orphan || j->node || j->p != p || !j->url || !wu_streq(j->url, u)) continue;
        while (!j->done && !p->stop) unet_idle();
        if (!j->done) { j->orphan = 1; return -1; }
        int rc = j->rc; if (rc == 0) { *rs = j->rs; memset(&j->rs, 0, sizeof j->rs); } css_job_free(j); return rc; }
#endif
    return load_sub(p, u, 0, 0, 0, 0, 0, WP_MAX_CSS, 12000, rs);
}
/* el siguiente @import de la cabecera de una hoja: 1 si lo hay (u: direccion; c: lo que sigue). *pp avanza; lo que no es @import se copia en o */
static int imp_sig(const char **pp, const char *e, const char **u, uint32_t *un, const char **c, uint32_t *cn, struct wb *o)
{
    const char *p = *pp;
    for (;;) {
        while (p < e && wu_isspace(*p)) p++;
        if (p + 1 < e && *p == '/' && p[1] == '*') { p += 2; while (p + 1 < e && !(*p == '*' && p[1] == '/')) p++; p = p + 2 < e ? p + 2 : e; continue; }
        *pp = p; int imp = e - p > 8 && wu_strnieq(p, "@import", 7);
        if (!imp && !(e - p > 9 && (wu_strnieq(p, "@charset", 8) || wu_strnieq(p, "@layer", 6)))) return 0;
        const char *q = p; int d = 0; while (q < e && (d || (*q != ';' && *q != '{'))) { if (*q == '(') d++; else if (*q == ')') { if (d) d--; } else if (*q == '"' || *q == '\'') { char k = *q++; while (q < e && *q != k) q++; } if (q < e) q++; }
        if (q >= e || *q == '{') return 0;
        if (!imp) { if (o) wb_addn(o, p, (uint32_t)(q + 1 - p)); *pp = p = q + 1; continue; }
        *pp = q + 1; p += 7; while (p < q && wu_isspace(*p)) p++;
        int url = q - p > 4 && wu_strnieq(p, "url(", 4); if (url) { p += 4; while (p < q && wu_isspace(*p)) p++; }
        char k = p < q && (*p == '"' || *p == '\'') ? *p++ : 0; if (!url && !k) { p = *pp; continue; }
        *u = p; while (p < q && (k ? *p != k : *p != ')' && !wu_isspace(*p))) p++;
        *un = (uint32_t)(p - *u); if (k && p < q) p++;
        if (url) { while (p < q && *p != ')') p++; if (p < q) p++; }
        while (p < q && wu_isspace(*p)) p++;
        *c = p; *cn = (uint32_t)(q - p); return 1;
    }
}
struct impc { const struct impc *up; const char *u; int prof; };
static void imp_trae(struct wpage *p, const char *url, const char *cola, uint32_t cn, struct wb *o, const struct impc *up)
{
    struct impc yo = { up, url, up ? up->prof + 1 : 0 }; if (yo.prof > 12 || p->stop || o->len > (16u << 20)) return;
    for (const struct impc *q = up; q; q = q->up) if (wu_streq(q->u, url)) return;
    struct wn_resp rs; memset(&rs, 0, sizeof rs); set_status(p, WPS_BUSY, "Descargando hoja de estilo...");
    if (imp_coge(p, url, &rs) != 0 || !rs.body || rs.status < 200 || rs.status >= 300) { char m[160] = "CSS no disponible: "; wu_copy(m + 19, url, sizeof m - 19); wlog(1, m); wn_free(&rs); return; }
    to_utf8(p, &rs, 0); struct wb t = {0}; css_absolutize(rs.body, rs.len, rs.final_url[0] ? rs.final_url : url, &t); wn_free(&rs); if (!t.p) return;
    /* la cola: layer | layer(x), supports(...), medio */
    int cierra = 0; const char *c = cola, *ce = cola + cn;
    if (cn >= 5 && wu_strnieq(c, "layer", 5) && (cn == 5 || c[5] == '(' || wu_isspace(c[5]))) { c += 5; wb_add(o, "@layer "); if (c < ce && *c == '(') { c++; while (c < ce && *c != ')') wb_addc(o, *c++); if (c < ce) c++; } wb_addc(o, '{'); cierra++; while (c < ce && wu_isspace(*c)) c++; }
    if (ce - c > 9 && wu_strnieq(c, "supports(", 9)) { c += 8; int d = 0; wb_add(o, "@supports "); const char *a = c; do { if (*c == '(') d++; else if (*c == ')') d--; c++; } while (c < ce && d); int decl = 0; for (const char *q = a + 1; q < c && *q != '('; q++) if (*q == ':') decl = 1;
        (void)decl; wb_addn(o, a, (uint32_t)(c - a)); wb_addc(o, '{'); cierra++; while (c < ce && wu_isspace(*c)) c++; }
    if (c < ce) { wb_add(o, "@media "); wb_addn(o, c, (uint32_t)(ce - c)); wb_addc(o, '{'); cierra++; }
    const char *s = t.p, *e = t.p + t.len, *u, *k; uint32_t un, kn;
    for (const char *q = s; imp_sig(&q, e, &u, &un, &k, &kn, 0);) { char *d = un && un < WN_URL_MAX ? sdup_n(u, un) : 0; if (d) { imp_pide(p, d); kfree(d); } }
    while (imp_sig(&s, e, &u, &un, &k, &kn, o)) if (un && un < WN_URL_MAX) { char *d = sdup_n(u, un); if (d) { imp_trae(p, d, k, kn, o, &yo); kfree(d); } }
    css_equilibra(o, s, (uint32_t)(e - s)); while (cierra--) wb_addc(o, '}');
    wb_free(&t);
}
static void scan_styles(struct wpage *p, int allow_net)
{
    if (!p->doc || !p->css) return;
#if defined(SOMA_DL)
    if (allow_net && !p->stop) css_prefetch(p);
#endif
    struct wnode *n = p->doc->root; int nlinks = 0;
    hojas_empieza(p);
    while (n) {
        struct wnode *adn = n == p->doc->root ? n : (n->type == WN_ELEM && n->shadow && (n->flags & WNF_INDOC)) ? n->shadow : 0;
        if (adn) {   /* SOMA_188: adoptedStyleSheets (del documento o de la raiz sombra del anfitrion n) */
            const char *ad = wd_attr(adn, "#adopted"); if (ad && *ad) hoja_adoptada(p, adn, ad);
        }
        if (n->type == WN_ELEM && (n->flags & WNF_INDOC || n->parent)) {
            if (n->tag == WT_STYLE) hoja_style(p, n);
            else if (n->tag == WT_LINK && (rel_has(wd_attr(n, "rel"), "stylesheet") || css_deferida348(n)) && !rel_has(wd_attr(n, "rel"), "alternate")) {
                const char *href = wd_attr(n, "href");
                if (n->f2 & F2_HOJA) hoja_style(p, n);                     /* SOMA_1124: un script ha cambiado sus reglas */
                if (n->f2 & F2_HOJA) { }
                else if (href && *href) {
                    char u[WN_URL_MAX]; abs_url(p, href, u, sizeof u); const char *med = media_deferida348(n);
                    uint32_t len = wu_strlen(u), h = wu_hash(u, len) ^ 0x1e55u ^ (med ? wu_hash(med, wu_strlen(med)) * 2654435761u : 0); int id = hoja_busca(p, h, len);
                    if (wd_attr(n, "disabled")) { n->sel = 7; id = 0; }
                    else if (id) n->sel = 7;
                    else if (!allow_net && !wu_startsi(href, "data:")) { p->styles_pending = 1; id = n->sel_anc; }   /* mientras llega la nueva, la de antes */
                    else { n->sel = 7; if (nlinks++ < 60 && !p->stop) { id = hoja_nueva(p, h, len, 0);
#if defined(SOMA_DL)
                        if (!css_take(p, n, u, med))
#endif
                        fetch_sheet(p, u, med); } }
                    n->sel_anc = id; hoja_pon(p, n, id, 0);
                } else n->sel = 7;
            }
        }
        n = wd_walk_next(n, 0);   /* SOMA_188: tambien los arboles sombra */
    }
    const char *imp; int guard = 0;
    if (allow_net) for (int i = 0; (imp = wc_mira_import(p->css, i)) != 0; i++) { char u[WN_URL_MAX]; abs_url(p, imp, u, sizeof u); imp_pide(p, u); }
    while (allow_net && guard++ < 600 && (imp = wc_next_import(p->css)) != 0 && !p->stop) {
        struct wb t = {0}; const char *cola = imp + wu_strlen(imp) + 1; { char u[WN_URL_MAX]; abs_url(p, imp, u, sizeof u); imp_trae(p, u, cola, wu_strlen(cola), &t, 0); }      /* las de un <style>, desde la pagina */
        if (t.len) add_sheet_text(p, t.p, t.len, 0, 0);
        wb_free(&t);
    }
#if defined(SOMA_DL)
    if (allow_net) css_jobs_release(p);                             /* lo que no se recogio en esta pasada no se espera */
#endif
}

/* SOMA_348_FUENTES_WEB: hojas de estilo "diferidas", el truco de carga asincrona de LiteSpeed, WP Rocket y loadCSS:
 *   <link rel="preload" as="style" onload="this.onload=null;this.rel='stylesheet'">   (copia normal dentro de <noscript>)
 *   <link rel="stylesheet" media="print" onload="this.media='all'">
 * El onload de un <link> no se ejecuta aqui, y <noscript> no se dibuja: la hoja no llegaba nunca (las fuentes de iconos y el CSS
 * no critico de El Bierzo Digital, 20minutos...). En Chrome acaba aplicada: se aplica desde el principio. */
static int css_deferida348(struct wnode *n)
{
    const char *rel = wd_attr(n, "rel"), *as = wd_attr(n, "as"), *ol = wd_attr(n, "onload");
    return rel_has(rel, "preload") && as && wu_strieq(as, "style") && ol && wu_findi(ol, "stylesheet");
}
static const char *media_deferida348(struct wnode *n)
{
    const char *m = wd_attr(n, "media"), *ol = wd_attr(n, "onload");
    if (m && wu_strieq(m, "print") && ol && wu_findi(ol, "media") && wu_findi(ol, "all")) return "all";
    return m;
}
/* ------------------------------------------------------------ preparacion del DOM */
/* de un srcset, la que toca para `ancho` px (0: sin sizes) en una pantalla de 1x: la de menor densidad que llegue a 1; si no hay, la mayor. Como en Chrome */
static const char *srcset_pick(const char *ss, int ancho, const char *src, char *out, uint32_t max, int *dens)
{
    int mejor = -1, hayw = 0, hay1 = 0; out[0] = 0; if (dens) *dens = 0;
    for (const char *s = ss; *s; ) {
        while (wu_isspace(*s) || *s == ',') s++;
        /* SOMA_346: como en el estandar, la URL llega hasta el primer espacio y solo se le quitan las comas del final (separan
         * candidatos). Antes se cortaba en la primera coma: "data:image/gif;base64,R0lG..." (El Bierzo Digital, WordPress) quedaba
         * en "data:image/gif;base64" y la imagen fallaba con "error de red". */
        const char *u = s; while (*s && !wu_isspace(*s)) s++;
        uint32_t ul = (uint32_t)(s - u); int fin = 0; while (ul && u[ul - 1] == ',') { ul--; fin = 1; }
        if (!ul) { if (!*s) break; continue; }
        int d = 1000;
        while (!fin && *s && *s != ',') {
            while (wu_isspace(*s)) s++;
            const char *q = s; int64_t m = 0; int k = -1; for (; wu_isdigit(*q) || *q == '.'; q++) if (*q == '.') k = 0; else if (k < 3) { if (m < 100000000) m = m * 10 + (*q - '0'); if (k >= 0) k++; }
            for (k = k < 0 ? 0 : k; k < 3; k++) m *= 10;
            if (q > s && *q == 'x') d = (int)m; else if (q > s && *q == 'w') { hayw = 1; d = ancho > 0 ? (int)(m / ancho) : (int)(m / 1000); }
            s = q; while (*s && !wu_isspace(*s) && *s != ',') s++;
            while (wu_isspace(*s)) s++;
        }
        if (d < 1) d = 1;
        if (d == 1000) hay1 = 1;
        if (wu_strnieq(u, "data:", 5) ? 0 : ul >= max) continue;
        if (mejor < 0 || (mejor < 1000 ? d > mejor : d >= 1000 && d < mejor)) { mejor = d; if (!larga_pon(u, ul, out, max)) wu_copyn(out, u, ul, max); }
    }
    if (src && *src && !hayw && !hay1 && (mejor < 0 || mejor != 1000)) { if (mejor < 1000 || mejor > 1000) { mejor = 1000; if (!larga_pon(src, wu_strlen(src), out, max)) wu_copy(out, src, max); } }   /* el src vale por 1x */
    if (dens && mejor != 1000 && mejor > 0) *dens = mejor;
    return out[0] ? out : 0;
}
static const char *const k_lazy_attrs[] = { "data-src", "data-lazy-src", "data-original", "data-lazy", "data-url", "data-img", "data-image", "data-hi-res-src", "data-full-src", 0 };
static const char *const k_lazy_sets[] = { "data-srcset", "data-lazy-srcset", "data-original-set", 0 };
static int src_is_placeholder(const char *s)
{
    if (!s || !*s) return 1;
    if (wu_starts(s, "data:")) return 1;
    if (wu_findi(s, "placeholder") || wu_findi(s, "blank.") || wu_findi(s, "spacer") || wu_findi(s, "transparent.") || wu_findi(s, "lazy.") || wu_findi(s, "1x1")) return 1;
    return 0;
}
static int ext_unsupported(const char *u)
{
    if (wu_starts(u, "data:")) return 0;                                  /* SOMA_1299: no tiene extension, y puede ser larguisima */
    uint32_t n = 0; while (u[n] && u[n] != '?' && u[n] != '#') n++;
    static const char *const bad[] = { ".avif", ".avif", ".heic", ".heic", 0 };   /* SOMA_180: .webp y .svg ya se dibujan aqui */
    int caps = wn_gateway_caps();                         /* SOMA_PARCHE_028_UI: con la pasarela nueva, WebP/AVIF/SVG si se pueden pedir */
    for (int i = 0; bad[i]; i++) {
        if ((i < 2 && (caps & WN_GW_IMAGES)) || (i == 2 && (caps & WN_GW_SVG))) continue;
        uint32_t l = wu_strlen(bad[i]); if (n > l) { uint32_t k = 0; while (k < l && ((u[n - l + k] | 0x20) == bad[i][k])) k++; if (k == l) return 1; } }
    return 0;
}
static void isrc_pon(struct wpage *p, struct wnode *n, const char *v, int dens)
{
    n->idens = v ? dens : 0; if (!v) { n->isrc = 0; return; }
    v = larga_ve(v);
    if (n->isrc && wu_streq(n->isrc, v)) return;
    n->isrc = wa_strdup(&p->doc->ar, v);
}
/* SOMA_1008: que imagen toca: la de <picture> por su media y su tipo, la de srcset por su sizes, o las diferidas (data-*). El atributo src no se toca */
static int hay_diferida(struct wnode *n) { for (int i = 0; k_lazy_attrs[i]; i++) if (wd_attr(n, k_lazy_attrs[i])) return 1; for (int i = 0; k_lazy_sets[i]; i++) if (wd_attr(n, k_lazy_sets[i])) return 1; return 0; }
static void elige_img(struct wpage *p, struct wnode *n)
{
    const char *src = wd_attr(n, "src"), *ss = wd_attr(n, "srcset"); int dens = 0, pic = n->parent && n->parent->tag == WT_PICTURE;
    if (!pic && !ss && src && !src_is_placeholder(src) && !ext_unsupported(src)) { n->isrc = 0; n->idens = 0; return; }
    char pick[WN_URL_MAX];
    /* SOMA_1336_ZOOM_ENTERO: en medidas de la pagina, sin el zoom. Con el zoom dentro, cada paso de la pinza elegia otro archivo (la foto desaparecia mientras llegaba el nuevo y todo
     * se movia), y la que tocaba salia sin ampliar. El zoom se le pone despues, como a todas (img_zoom, en web_layout.c) */
#define SINZ(v) (g_wc_zoom == 100 ? (v) : (int)((int64_t)(v) * 100 / g_wc_zoom))
#define ANCHO(e) (wd_attr(e, "sizes") && !wu_startsi(wd_attr(e, "sizes"), "auto") ? SINZ(wc_sizes(wd_attr(e, "sizes"), LVW(p), LVH(p))) : n->box && (n->flags & WNF_INDOC) && n->box->w > 1 && wd_attr(e, "sizes") ? SINZ(n->box->w) : SINZ(LVW(p)))
    if (pic) for (struct wnode *s = n->parent->first; s && s != n; s = s->next) {
        if (s->type != WN_ELEM || s->tag != WT_SOURCE) continue;
        const char *ty = wd_attr(s, "type"), *me = wd_attr(s, "media"); if (ty && (wu_findi(ty, "avif") || wu_findi(ty, "heic") || wu_findi(ty, "jxl"))) continue;   /* SOMA_180: webp y svg si */
        if (me && *me && !wc_media(me, wu_strlen(me), LVW(p), LVH(p))) continue;
        const char *q = wd_attr(s, "srcset"); if (!q || !*q) q = wd_attr(s, "data-srcset");
        if (q && srcset_pick(q, ANCHO(s), 0, pick, sizeof pick, &dens) && !ext_unsupported(pick)) { isrc_pon(p, n, pick, dens); return; }
    }
    if (ss && *ss && srcset_pick(ss, ANCHO(n), src, pick, sizeof pick, &dens) && !ext_unsupported(pick) && !(src_is_placeholder(pick) && src_is_placeholder(src) && hay_diferida(n))) { isrc_pon(p, n, pick, dens); return; }
    if (src_is_placeholder(src) || ext_unsupported(src)) {
        for (int i = 0; k_lazy_attrs[i]; i++) { const char *v = wd_attr(n, k_lazy_attrs[i]); if (v && *v && !wu_starts(v, "data:") && !ext_unsupported(v)) { isrc_pon(p, n, v, 0); return; } }
        for (int i = 0; k_lazy_sets[i]; i++) { const char *v = wd_attr(n, k_lazy_sets[i]); if (v && *v && srcset_pick(v, ANCHO(n), 0, pick, sizeof pick, &dens) && !ext_unsupported(pick)) { isrc_pon(p, n, pick, dens); return; } }
    }
    isrc_pon(p, n, 0, 0);
#undef ANCHO
#undef SINZ
}
static void radio_select(struct wpage *p, struct wnode *r);
static void prep_dom(struct wpage *p, int imgs_only)
{
    struct wnode *n = p->doc->root;
    while (n) {
        if (n->type == WN_ELEM) {
            if (n->tag == WT_INPUT) {
                const char *t = wd_attr(n, "type");
                if (!imgs_only && t && (wu_strieq(t, "checkbox") || wu_strieq(t, "radio")) && wd_attr(n, "checked") && !(n->flags & WNF_CHECKED)) { n->flags |= WNF_CHECKED; if (t[0] == 'r' || t[0] == 'R') radio_select(p, n); }   /* SOMA_989: de un grupo, el ultimo */
            } else if (n->tag == WT_IMG) elige_img(p, n);
        }
        if (n->first) { n = n->first; continue; }
        while (n && !n->next) n = n->parent;
        if (n) n = n->next;
    }
}

/* ------------------------------------------------------------ maquetacion */
static void update_title(struct wpage *p)
{
    const char *t = p->doc && p->doc->title ? p->doc->title : ""; uint32_t k = 0;
    for (const char *s = t; *s && k + 1 < sizeof p->title; s++) {   /* SOMA_188: espacios colapsados y recortados (como Chrome) */
        if (*s == '\n' || *s == '\r' || *s == '\t' || *s == ' ' || *s == '\f') { if (k && p->title[k - 1] != ' ') p->title[k++] = ' '; }
        else p->title[k++] = *s;
    }
    while (k && p->title[k - 1] == ' ') k--;
    p->title[k] = 0;
    if (p->hpos >= 0 && p->hpos < p->hn) wu_copy(p->hist[p->hpos].title, p->title, sizeof p->hist[0].title);
}
static int fire(struct wpage *p, struct wnode *t, const char *type, int x, int y, int key, const char *ks, int mods);
static void relayout_x(struct wpage *p, int allow_net, int cajas);
static void relayout(struct wpage *p, int allow_net) { relayout_x(p, allow_net, 0); }
int web_recoloca_no;                                                   /* SOMA_1036: 1 = siempre entera (el banco) */
static void mueve(struct wnode *n) { wl_marca(n, 0); }
static void relayout_cajas(struct wpage *p) { relayout_x(p, 0, 1); }      /* SOMA_964: solo las cajas: los estilos ya estan */
static void ensure_layout(struct wpage *p);
#include "web_anim.inc"   /* SOMA_964_ANIMACIONES */
#include "web_smil.inc"   /* SOMA_987_TRAZOS */
/* SOMA_1034_REPINTA: los atributos que solo cuentan por las reglas que los miran. Cualquier otro (width, src, colspan, d de un dibujo...) puede mover la pagina */
static int atributo_de_estilo(const char *a) { return wu_streq(a, "class") || wu_streq(a, "style") || wu_streq(a, "id") || wu_streq(a, "title") || wu_streq(a, "role") || wu_streq(a, "tabindex") || wu_starts(a, "data-") || wu_starts(a, "aria-") || a[0] == '#'; }
/* SOMA_1298_RATON: antes de cada pasada de estilos, aunque solo hubiera cambiado que hay bajo el raton, se volvia a leer entero el texto de cada <style> (correos.es: 3 ms) y a elegir la
 * foto de cada <img>. Aqui se apunta lo que obliga a mirarlo. Al meter o sacar un trozo se busca dentro; si es grande, por si acaso */
static void cambio_mira(struct wdoc *d, const struct wnode *n, int que, const char *nom)
{
    if (que == 1) { if (nom[0] == '#' || n->tag == WT_STYLE || n->tag == WT_LINK) d->hojas_mut++; if (n->tag == WT_IMG || n->tag == WT_SOURCE || n->tag == WT_PICTURE) d->imgs_mut++; return; }
    if (que == 4) { if (n->parent && n->parent->tag == WT_STYLE) d->hojas_mut++; return; }
    if (que != 2 && que != 3 && que != 6) return;
    if (n->type == WN_TEXT) { if (n->parent && n->parent->tag == WT_STYLE) d->hojas_mut++; return; }
    int k = 0; for (const struct wnode *q = n; q; q = wd_walk_next((struct wnode *)(uintptr_t)(const void *)q, (struct wnode *)(uintptr_t)(const void *)n)) {
        if (++k > 300 || q->shadow) { d->hojas_mut++; d->imgs_mut++; return; }
        if (q->tag == WT_STYLE || q->tag == WT_LINK) d->hojas_mut++; else if (q->tag == WT_IMG || q->tag == WT_SOURCE || q->tag == WT_PICTURE) d->imgs_mut++;
    }
}
static void cambio(struct wdoc *d, struct wnode *n, int que, const char *nom, const char *v0, const char *v1) { cambio_mira(d, n, que, nom); if (que != 5 && que != 8 && (que != 1 || !atributo_de_estilo(nom))) { d->muta = 1; if (que == 3) wl_marca(n->parent, 0); wl_marca(n, que == 2 || que == 6); } if (d->css_de) wc_cambio((struct wcss *)d->css_de, n, que, nom, v0, v1); }   /* SOMA_994 */
#ifdef WEB_HOST_TEST
uint32_t web_salta_mal;                                                    /* SOMA_1298: veces que si hacia falta mirar las hojas */
void (*web_comprueba_lay)(struct wpage *p);                               /* SOMA_1034: y la maquetacion que se queda con la que saldria */
void (*web_comprueba)(struct wpage *p);                                   /* SOMA_994: el banco compara la pasada corta con la entera */
static void calcula(struct wpage *p) { p->doc->css_de = p->css; wd_cambio = cambio; wc_instancia = instancia; wc_rasgos = wf_rasgos; wc_opcion = wl_opt_elegida; wc_compute(p->css, LVW(p), LVH(p)); if (web_comprueba) web_comprueba(p); }
#else
static void (*web_comprueba_lay)(struct wpage *p);
static void calcula(struct wpage *p) { p->doc->css_de = p->css; wd_cambio = cambio; wc_instancia = instancia; wc_rasgos = wf_rasgos; wc_opcion = wl_opt_elegida; wc_compute(p->css, LVW(p), LVH(p)); }
#endif
static void relayout_x(struct wpage *p, int allow_net, int cajas)
{
    if (!p->doc || !p->css || p->vw < 16) return;
    if (!wu_startsi(p->url, "about:")) web_fault_point(3);         /* SOMA_198: solo pruebas (panic web 3) */
    (void)lay181_off(); (void)wf182_off();
    if (!cajas) {
        const int igual = !allow_net && !p->styles_pending && !p->carga_lim && !p->script_phase && wd_cambio && p->hojas_d == p->doc && p->hojas_vis == p->doc->hojas_mut;      /* SOMA_1298 */
#ifdef WEB_HOST_TEST
        if (igual && web_comprueba) { uint32_t f = wc_amb_firma(p->css), g; int h = p->nhoja; scan_styles(p, 0); g = wc_amb_firma(p->css); if (f != g || h != p->nhoja) web_salta_mal++; } else
#endif
        if (!igual) scan_styles(p, allow_net);
        p->hojas_d = p->doc; p->hojas_vis = p->doc->hojas_mut;
    }
    uint64_t t0 = now_ms();
    p->lay_busy = 1;
    if (!cajas) {
        const int igual = p->imgs_d == p->doc && p->imgs_vis == p->doc->imgs_mut && p->imgs_lay == p->last_layout_ms && p->imgs_w == p->vw && p->imgs_h == p->vh && p->imgs_z == g_wc_zoom && wd_cambio;      /* SOMA_1298: tambien cuenta lo que mide cada caja */
        if (!igual) prep_dom(p, 1);
        p->imgs_d = p->doc; p->imgs_vis = p->doc->imgs_mut; p->imgs_lay = p->last_layout_ms; p->imgs_w = p->vw; p->imgs_h = p->vh; p->imgs_z = g_wc_zoom; an_antes(p);
    }
#if SOMA_WEB_PERF_LOG
    uint64_t ta = now_ms();
#endif
    int corta = !cajas && p->need_style == 2 && !p->recoloca && !p->doc->muta && !p->img_relayout_due && p->lay && p->lay->d == p->doc && p->lay->vw == LVW(p) && p->lay->vh == LVH(p) && p->lay->hecha;      /* SOMA_1034: puede que baste con pintar */
    int trozo = p->lay && p->lay->d == p->doc && p->lay->vw == LVW(p) && p->lay->vh == LVH(p) && p->lay->hecha && !p->entera && !web_recoloca_no;      /* SOMA_1036: se puede recolocar solo lo que cambie */
    wc_retoca = corta || trozo ? wl_retoca : 0; wc_mueve = mueve;
    if (!cajas) { if (p->need_style != 1) wc_inc_pide(p->css); calcula(p); an_despues(p); }
    wc_retoca = 0;
    if (corta && !p->doc->muta && wc_nivel(p->css) < 2) {
        int algo = wc_nivel(p->css) > 0; p->lay_busy = 0; if (algo) { p->gen++; p->lay->ord_ok = 0; wl_retocada(p->lay, wc_movido(p->css)); }
        p->need_style = 0; p->repintadas++; if (web_comprueba_lay) web_comprueba_lay(p);
        update_title(p); return;
    }
    p->recoloca = p->entera = 0; p->doc->muta = 0; if (trozo && !cajas && !wc_corta(p->css)) trozo = 0;
#if SOMA_WEB_PERF_LOG
    uint64_t tb = now_ms();
#endif
    struct wlay *nl = p->lay;
    if (trozo) { nl->focus = p->focus; nl->hover = p->hover; nl->caret_on = p->caret_on; nl->cur_b = 0; }
    if (trozo && wl_recoloca(nl)) { p->recolocadas++; nl->hecha = 1; if (web_comprueba_lay) web_comprueba_lay(p); nl = p->lay; goto puesta; }
    nl = wl_new(p->doc, p->css, img_cb, p);
    if (!nl) { p->lay_busy = 0; return; }
    { size_t m = kheap_max_bytes() / 8; nl->ar.limit = !web_big_mem() ? (14u << 20) : m < (48u << 20) ? (48u << 20) : m > (384u << 20) ? (384u << 20) : (uint32_t)m; }   /* SOMA_1004 */ if (p->lay) { nl->fecha_n = p->lay->fecha_n; memcpy(nl->fecha, p->lay->fecha, sizeof nl->fecha); nl->fecha_parte = p->lay->fecha_parte; nl->pop = p->lay->pop; }   /* SOMA_972 */
    nl->focus = p->focus; nl->hover = p->hover; nl->caret_on = p->caret_on;
    lv_pon(p, nl, p->lay); wl_layout(nl, LVW(p), LVH(p)); nl->hecha = 1;
#if SOMA_WEB_PERF_LOG
    { uint64_t tc = now_ms(); kprint("[web152] maquetacion: estilos="); kprint_dec((uint32_t)(tb - ta)); kprint("ms cajas="); kprint_dec((uint32_t)(tc - tb)); kprint("ms\n"); }
#endif
    { struct wlay *old = p->lay; p->lay = nl; if (old) wl_free(old); }
puesta:
    p->lay_busy = 0; p->gen++; p->layout_dur = (uint32_t)(now_ms() - t0); if (p->layout_dur > s_med_col[1]) s_med_col[1] = p->layout_dur; if (p->layout_dur > 16) s_med_col[0]++;      /* SOMA_1326 */
    p->img_relayout_due = 0;
    p->need_style = 0; p->last_layout_ms = now_ms();
    if (p->doc->rsel_hay || p->doc->sel_on) wl_sel_del_dom(nl);       /* SOMA_969: la seleccion y el cursor, en su sitio nuevo */
    if (wc_usa_contenedores(p->css) && !cajas) {                    /* SOMA_966: @container depende de lo que acaba de medir: si algo cambia, otra vez (como mucho dos) */
        static int vez; int otra = 0;
        for (struct wnode *n = p->doc->root; n; n = wd_walk_next(n, 0)) if (n->type == WN_ELEM && n->st && n->st->cont_t && n->box) { const struct wbox *b = n->box; if (wc_contenedor(n, b->w - b->bl - b->br - b->pl - b->pr, b->h - b->bt - b->bb - b->pt - b->pb)) { otra = 1; wc_inc_marca(n, 1); } }
        if (otra && vez < 2) { vez++; relayout_x(p, 0, 0); vez--; return; }
    }
    if (wc_usa_enganche(p->css)) for (struct wnode *n = p->doc->root; n; n = wd_walk_next(n, 0)) if (n->type == WN_ELEM && n->st && (n->st->snap_t & 3) && n->box && n != p->doc->html && n != p->doc->body) (void)wl_reengancha(nl, n);      /* SOMA_1124 */
    update_title(p);
    int mx = nl->doc_h - p->vh; if (mx < 0) mx = 0; if (p->sy > mx) p->sy = mx;
    mx = nl->doc_w - p->vw; if (mx < 0) mx = 0; if (p->sx > mx) p->sx = mx;
}
/* Un script que mide despues de cambiar algo obliga a maquetar otra vez, siempre. Habia un limite (SOMA_976: 40 veces, y luego 3 segundos por tarea) y a partir de ahi se
 * contestaban las medidas de antes: un «mientras no quepa, esconde uno mas» no acababa nunca y se comia los 30 segundos que se le dejan a un script (la cabecera de cnn.com).
 * SOMA_1339: sin limite aqui; el del script ya esta */
#ifdef WEB_HOST_TEST
struct wlay *wp_otra_prueba(struct wpage *p)                             /* SOMA_1034: la que saldria de hacerla entera, para que el banco la compare */
{
    struct wlay *o = p->lay, *n = wl_new(p->doc, p->css, img_cb, p); if (!n) return 0;
    n->ar.limit = o->ar.limit; n->fecha_n = o->fecha_n; memcpy(n->fecha, o->fecha, sizeof n->fecha); n->fecha_parte = o->fecha_parte; n->pop = o->pop; n->focus = p->focus; n->hover = p->hover; n->caret_on = p->caret_on;
    lv_pon(p, n, o); wl_layout(n, LVW(p), LVH(p)); n->hecha = 1; return n;
}
#endif
static void ensure_layout(struct wpage *p)
{
    if (!p->forced) p->forced_ms = 0;
    if (p->need_style) { uint64_t t0 = now_ms(); p->forced++; relayout(p, 0); p->forced_ms += (uint32_t)(now_ms() - t0); }
    if (p->an_vivas && !p->lay_busy) { uint64_t t = now_ms(); const int otra = p->an_tarea != js_tareas; p->an_tarea = js_tareas; if (!p->an_t || (otra && t - p->an_t >= 4)) { p->an_mira = 1; (void)an_paso(p, t); p->an_mira = 0; if (p->need_style) { p->forced++; relayout(p, 0); p->forced_ms += (uint32_t)(now_ms() - t); } } }   /* SOMA_964: lo que mira el JavaScript es lo de ahora. SOMA_1340: una vez en cada tarea, como en Chrome: medir mil cajas seguidas recalculaba mil veces lo que se mueve */
}

/* ------------------------------------------------------------ formularios */
static int ctl_disabled(const struct wnode *n) { return wf_deshabilitado(n) || ((n->flags & WNF_DISABLED) && wd_attr(n, "disabled")); }   /* SOMA_972: tambien por su <fieldset> */
/* SOMA_823_SUBIR: los archivos elegidos en los <input type=file> (todos los de la pagina, como mucho 16). La ruta la elige la persona
 * en el selector de la interfaz; el contenido se lee al enviar el formulario (con el motor aislado, por SYS_WEB_FS, que solo deja
 * leer las rutas que la persona eligio). Se olvidan al cambiar de pagina. */
#define SUB_MAX 16
static struct { struct wnode *n; struct wdoc *d; char ruta[256]; char nombre[96]; uint32_t tam; } g_sub[SUB_MAX];
static int g_nsub;
static const char *sub_tipo(const char *nom)
{
    static const char *const T[][2] = { { ".jpg", "image/jpeg" }, { ".jpeg", "image/jpeg" }, { ".png", "image/png" }, { ".gif", "image/gif" }, { ".webp", "image/webp" },
        { ".svg", "image/svg+xml" }, { ".pdf", "application/pdf" }, { ".txt", "text/plain" }, { ".html", "text/html" }, { ".csv", "text/csv" }, { ".json", "application/json" },
        { ".zip", "application/zip" }, { ".mp3", "audio/mpeg" }, { ".wav", "audio/wav" }, { ".mp4", "video/mp4" }, { ".doc", "application/msword" },
        { ".docx", "application/vnd.openxmlformats-officedocument.wordprocessingml.document" }, { ".xlsx", "application/vnd.openxmlformats-officedocument.spreadsheetml.sheet" } };
    uint32_t l = wu_strlen(nom);
    for (uint32_t i = 0; i < sizeof T / sizeof T[0]; i++) { uint32_t e = wu_strlen(T[i][0]); if (l > e && wu_strieq(nom + l - e, T[i][0])) return T[i][1]; }
    return "application/octet-stream";
}
static int sub_de(const struct wnode *n, int i, const char **nombre, uint32_t *tam, const char **tipo)   /* el i-esimo de ese campo */
{
    for (int k = 0; k < g_nsub; k++) if (g_sub[k].n == n) { if (i-- == 0) { if (nombre) *nombre = g_sub[k].nombre; if (tam) *tam = g_sub[k].tam; if (tipo) *tipo = sub_tipo(g_sub[k].nombre); return k; } }
    return -1;
}
static void sub_olvida(const struct wdoc *d) { int w = 0; for (int k = 0; k < g_nsub; k++) if (g_sub[k].d != d) g_sub[w++] = g_sub[k]; g_nsub = w; }
static int sub_hook(const struct wnode *n, int i, const char **nombre, uint32_t *tam, const char **tipo) { return sub_de(n, i, nombre, tam, tipo) >= 0; }
static void add_pair(struct wb *q, const char *name, const char *val, int multipart, const char *boundary);
static void add_archivos(struct wb *q, struct wnode *n, const char *name, int multipart, const char *boundary)
{
    int k = 0, hay = 0; const char *nom = 0;
    for (; sub_de(n, k, &nom, 0, 0) >= 0; k++) {
        hay = 1;
        if (!multipart) { add_pair(q, name, nom, 0, boundary); continue; }   /* sin multipart, solo el nombre (Chrome igual) */
        int e = sub_de(n, k, 0, 0, 0); char *dat = 0; uint32_t len = 0;
        if (wp_fs_read(g_sub[e].ruta, &dat, &len) != 0) { dat = 0; len = 0; }
        wb_add(q, "--"); wb_add(q, boundary); wb_add(q, "\r\nContent-Disposition: form-data; name=\""); wb_add(q, name);
        wb_add(q, "\"; filename=\""); wb_add(q, nom); wb_add(q, "\"\r\nContent-Type: "); wb_add(q, sub_tipo(nom)); wb_add(q, "\r\n\r\n");
        if (dat && len) wb_addn(q, dat, len);
        wb_add(q, "\r\n");
        if (dat) kfree(dat);
    }
    if (!hay && multipart) {                                       /* sin archivo: la parte vacia */
        wb_add(q, "--"); wb_add(q, boundary); wb_add(q, "\r\nContent-Disposition: form-data; name=\""); wb_add(q, name);
        wb_add(q, "\"; filename=\"\"\r\nContent-Type: application/octet-stream\r\n\r\n\r\n");
    }
}
/* la interfaz entrega lo elegido: rutas separadas por saltos de linea (vacio = cancelar). Devuelve cuantos */
int wp_set_files(struct wpage *p, const char *rutas)
{
    struct wnode *n = p ? p->pide_archivo : 0;
    if (!n || !(n->flags & WNF_INDOC)) return 0;
    p->pide_archivo = 0;
    if (!rutas || !rutas[0]) return 0;                             /* cancelado: lo de antes se queda (Chrome igual) */
    int w = 0; for (int k = 0; k < g_nsub; k++) if (g_sub[k].n != n) g_sub[w++] = g_sub[k];
    g_nsub = w;
    int multi = wd_attr(n, "multiple") != 0, cuantos = 0;
    for (const char *r = rutas; *r && g_nsub < SUB_MAX; ) {
        const char *e = r; while (*e && *e != '\n') e++;
        uint32_t l = (uint32_t)(e - r);
        if (l > 0 && l < sizeof g_sub[0].ruta) {
            char ruta[256]; memcpy(ruta, r, l); ruta[l] = 0;
            char *dat = 0; uint32_t len = 0;
            if (wp_fs_read(ruta, &dat, &len) == 0) {
                if (dat) kfree(dat);
                const char *b = ruta; for (const char *q = ruta; *q; q++) if (*q == '/') b = q + 1;
                g_sub[g_nsub].n = n; g_sub[g_nsub].d = p->doc; wu_copy(g_sub[g_nsub].ruta, ruta, sizeof g_sub[0].ruta);
                wu_copy(g_sub[g_nsub].nombre, b, sizeof g_sub[0].nombre); g_sub[g_nsub].tam = len; g_nsub++; cuantos++;
                if (!multi) break;
            }
        }
        r = *e ? e + 1 : e;
    }
    if (cuantos) {
        const char *nom = 0; sub_de(n, 0, &nom, 0, 0);
        char v[112]; if (cuantos == 1) wu_copy(v, nom, sizeof v); else { v[0] = (char)('0' + (cuantos > 9 ? 9 : cuantos)); v[1] = 0; wu_copy(v + 1, " archivos", sizeof v - 1); }
        wd_valor(p->doc, n, v, wu_strlen(v)); n->flags |= WNF_EDITED; p->need_style = 1;
        fire(p, n, "input", 0, 0, 0, 0, 0); fire(p, n, "change", 0, 0, 0, 0, 0);
    }
    return cuantos;
}
static void add_pair(struct wb *q, const char *name, const char *val, int multipart, const char *boundary)
{
    if (multipart) {
        wb_add(q, "--"); wb_add(q, boundary); wb_add(q, "\r\nContent-Disposition: form-data; name=\""); wb_add(q, name); wb_add(q, "\"\r\n\r\n"); wb_add(q, val); wb_add(q, "\r\n");
    } else {
        if (q->len) wb_addc(q, '&');
        pct_enc(q, name, 1); wb_addc(q, '='); pct_enc(q, val, 1);
    }
}
static void crlf_text(struct wb *o, const char *s) { for (; *s; s++) { if (*s == '\r') continue; if (*s == '\n') wb_add(o, "\r\n"); else wb_addc(o, *s); } }
static void form_data(struct wnode *form, struct wnode *submitter, struct wb *q, int multipart, const char *boundary)
{
    const struct wnode *lim = form; { const char *id = wd_attr(form, "id"); if (id && *id) while (lim->parent) lim = lim->parent; }   /* SOMA_972: puede tener campos fuera, con form="id" */
    struct wnode *n = lim->first;
    while (n) {
        if (n->type == WN_ELEM && !ctl_disabled(n) && (n->tag == WT_INPUT || n->tag == WT_SELECT || n->tag == WT_TEXTAREA || n->tag == WT_BUTTON) && wd_formulario(n) == form) {
            const char *name = wd_attr(n, "name");
            if (name && *name) {
                if (n->tag == WT_INPUT) {
                    const char *t = wd_attr(n, "type"); char tl[16]; wu_copy(tl, t ? t : "text", sizeof tl); for (char *c = tl; *c; c++) *c = (char)wu_lower(*c);
                    if (wu_streq(tl, "submit") || wu_streq(tl, "image") || wu_streq(tl, "button")) { if (n == submitter) { const char *v = wl_ctl_text(n); add_pair(q, name, v, multipart, boundary); } }
                    else if (wu_streq(tl, "file")) add_archivos(q, n, name, multipart, boundary);   /* SOMA_823_SUBIR */
                    else if (wu_streq(tl, "reset")) { }
                    else if (wu_streq(tl, "checkbox") || wu_streq(tl, "radio")) { if (n->flags & WNF_CHECKED) { const char *v = wd_attr(n, "value"); add_pair(q, name, v ? v : "on", multipart, boundary); } }
                    else add_pair(q, name, wl_ctl_text(n), multipart, boundary);
                } else if (n->tag == WT_TEXTAREA) {
                    struct wb t = {0}; crlf_text(&t, wl_ctl_text(n)); add_pair(q, name, t.p ? t.p : "", multipart, boundary); wb_free(&t);
                } else if (n->tag == WT_SELECT) {
                    int cnt = wl_select_count(n); int si = wl_select_index(n);
                    if (wd_attr(n, "multiple")) { for (int i = 0; i < cnt; i++) { struct wnode *o = wl_select_option(n, i); if (o && wl_opt_elegida(n, o) && !ctl_disabled(o)) { const char *v = wd_attr(o, "value"); struct wb tx = {0}; if (!v) { wd_text_content(o, &tx); v = tx.p; } add_pair(q, name, v ? v : "", multipart, boundary); wb_free(&tx); } } }
                    else if (cnt > 0) { struct wnode *o = wl_select_option(n, si); if (o && !ctl_disabled(o)) { const char *v = wd_attr(o, "value"); struct wb tx = {0}; if (!v) { wd_text_content(o, &tx); v = tx.p; } add_pair(q, name, v ? v : "", multipart, boundary); wb_free(&tx); } }
                } else if (n->tag == WT_BUTTON) { if (n == submitter) { const char *v = wd_attr(n, "value"); add_pair(q, name, v ? v : "", multipart, boundary); } }
            }
        }
        if (n->first) { n = n->first; continue; }
        while (n && n != lim && !n->next) n = n->parent;
        if (!n || n == lim) break;
        n = n->next;
    }
    if (multipart) { wb_add(q, "--"); wb_add(q, boundary); wb_add(q, "--\r\n"); }
}
static void queue_nav(struct wpage *p, const char *url, int mode)
{
    if (wp_url_is_local(url) && !wp_doc_is_local(p)) {          /* SOMA_191: enlaces, location= y formularios de una pagina web */
        set_status(p, WPS_ERR, "Bloqueado: una pagina web no puede abrir archivos locales");
        wlog(1, "bloqueado: la pagina intento navegar a un archivo local");
        return;
    }
    wu_copy(p->nav_url, url, sizeof p->nav_url); p->nav_mode = mode; p->nav_pending = 1; p->nav_at = 0;
}
/* SOMA_824_CLAVES: al enviar un formulario con una contrasena escrita, se ofrece guardarla (la interfaz pregunta). El usuario es el
 * campo de texto, correo o telefono con valor que va antes de la contrasena (o el que tenga autocomplete=username) */
static int es_texto_usuario(const struct wnode *n)
{
    if (!n || n->type != WN_ELEM || n->tag != WT_INPUT) return 0;
    const char *t = wd_attr(n, "type"); return !t || !*t || wu_strieq(t, "text") || wu_strieq(t, "email") || wu_strieq(t, "tel");
}
static void origen_de(const char *url, char *o, uint32_t cap)    /* esquema://sitio[:puerto] */
{
    uint32_t i = 0; const char *u = url; int barras = 0;
    for (; *u && i + 1 < cap; u++) { if (*u == '/' && ++barras == 3) break; o[i++] = *u; }
    o[i] = 0;
}
static void claves_captura(struct wpage *p, struct wnode *form)
{
    struct wnode *usuario = 0, *clave = 0, *ultimo_texto = 0;
    for (struct wnode *n = form->first; n; ) {
        if (n->type == WN_ELEM && n->tag == WT_INPUT) {
            const char *t = wd_attr(n, "type"), *ac = wd_attr(n, "autocomplete");
            const char *v = wl_ctl_text(n);
            if (t && wu_strieq(t, "password")) { if (!clave && v && v[0]) { clave = n; if (!usuario) usuario = ultimo_texto; } }
            else if (es_texto_usuario(n) && v && v[0]) { if (ac && wu_strieq(ac, "username")) usuario = n; else if (!clave) ultimo_texto = n; }
        }
        if (n->first) { n = n->first; continue; }
        while (n && n != form && !n->next) n = n->parent;
        if (!n || n == form) break;
        n = n->next;
    }
    if (!clave || !wu_starts(p->url, "http")) return;              /* solo paginas de la red */
    origen_de(p->url, p->cl_origen, sizeof p->cl_origen);
    wu_copy(p->cl_usuario, usuario ? wl_ctl_text(usuario) : "", sizeof p->cl_usuario);
    wu_copy(p->cl_clave, wl_ctl_text(clave), sizeof p->cl_clave);
    p->cl_seq++;
}
/* la interfaz rellena: el primer campo de contrasena vacio y, antes de el, el de usuario vacio. 1 = relleno */
int wp_autollena(struct wpage *p, const char *usuario, const char *clave)
{
    if (!p || !p->doc || !clave || !clave[0]) return 0;
    struct wnode *ult = 0, *pw = 0;
    for (struct wnode *n = p->doc->root; n && !pw; ) {
        if (n->type == WN_ELEM && n->tag == WT_INPUT && !ctl_disabled(n) && n->st && n->st->display != D_NONE) {
            const char *t = wd_attr(n, "type");
            if (t && wu_strieq(t, "password")) { const char *v = wl_ctl_text(n); if (!v || !v[0]) pw = n; }
            else if (es_texto_usuario(n)) ult = n;
        }
        if (n->first) { n = n->first; continue; }
        while (n && !n->next) n = n->parent;
        if (n) n = n->next;
    }
    if (!pw) return 0;
    if (ult && usuario && usuario[0]) { const char *v = wl_ctl_text(ult); if (!v || !v[0]) { wd_valor(p->doc, ult, usuario, wu_strlen(usuario)); ult->flags |= WNF_EDITED; ult->sel = (int32_t)wu_strlen(usuario); fire(p, ult, "input", 0, 0, 0, 0, 0); fire(p, ult, "change", 0, 0, 0, 0, 0); } }
    wd_valor(p->doc, pw, clave, wu_strlen(clave)); pw->flags |= WNF_EDITED; pw->sel = (int32_t)wu_strlen(clave);
    fire(p, pw, "input", 0, 0, 0, 0, 0); fire(p, pw, "change", 0, 0, 0, 0, 0);
    p->need_style = 1;
    return 1;
}
static struct wpage *pag_abre(struct wpage *p, const char *url, const char *nombre, int suelta); static struct wpage *marco_raiz(struct wpage *p); static struct wpage *pag_de(uint32_t id);
/* SOMA_1119: donde se ve la respuesta de un formulario: target (o formtarget, o el del <base>). Antes se miraba solo en los enlaces */
static struct wpage *form_destino(struct wpage *p, struct wnode *form, struct wnode *submitter, const char *url)
{
    const char *tg = submitter ? wd_attr(submitter, "formtarget") : 0; if (!tg) tg = wd_attr(form, "target");
    if (!tg && p->doc && p->doc->head) for (struct wnode *n = p->doc->head->first; n && !tg; n = n->next) if (n->type == WN_ELEM && n->tag == WT_BASE) tg = wd_attr(n, "target");
    if (!tg || !*tg || wu_strieq(tg, "_self")) return p;
    if (wu_strieq(tg, "_top") || wu_strieq(tg, "_parent")) { struct wpage *q = !p->marco_de ? p : tg[1] == 't' || tg[1] == 'T' ? marco_raiz(p) : pag_de(p->marco_de); return q ? q : p; }
    if (!wu_startsi(url, "http://") && !wu_startsi(url, "https://") && !wu_startsi(url, "file:")) return p;
    return pag_abre(p, url, tg, wu_strieq(tg, "_blank"));
}
static void form_submit(struct wpage *p, struct wnode *form, struct wnode *submitter)
{
    if (form) claves_captura(p, form);                              /* SOMA_824_CLAVES */
    if (!form) return;
    const char *meth = submitter ? wd_attr(submitter, "formmethod") : 0; if (!meth) meth = wd_attr(form, "method");
    const char *act = submitter ? wd_attr(submitter, "formaction") : 0; if (!act) act = wd_attr(form, "action");
    const char *enc = submitter ? wd_attr(submitter, "formenctype") : 0; if (!enc) enc = wd_attr(form, "enctype");
    char url[WN_URL_MAX];
    if (act && *act) abs_url(p, act, url, sizeof url); else wu_copy(url, p->url, sizeof url);
    int post = meth && wu_strieq(meth, "post"); int multipart = post && enc && wu_findi(enc, "multipart");
    const char *boundary = "----SomaFormBoundary7MA4YWxkTrZu0gW";
    struct wb q = {0}; form_data(form, submitter, &q, multipart, boundary);
    p = form_destino(p, form, submitter, url); if (!p) { wb_free(&q); return; }
    if (post) {
        if (p->nav_post) kfree(p->nav_post);
        p->nav_post = (char *)kmalloc(q.len + 1); if (!p->nav_post) { wb_free(&q); return; }
        memcpy(p->nav_post, q.p ? q.p : "", q.len); p->nav_post[q.len] = 0; p->nav_plen = q.len;
        if (multipart) { wu_copy(p->nav_ctype, "multipart/form-data; boundary=", sizeof p->nav_ctype); wu_copy(p->nav_ctype + 30, boundary, sizeof p->nav_ctype - 30); }
        else wu_copy(p->nav_ctype, "application/x-www-form-urlencoded", sizeof p->nav_ctype);
        queue_nav(p, url, 6);
    } else {
        char *hash = (char *)wu_strchr(url, '#'); char frag[128]; frag[0] = 0; if (hash) { wu_copy(frag, hash, sizeof frag); *hash = 0; }
        char *qm = (char *)wu_strchr(url, '?'); if (qm) *qm = 0;
        struct wb u = {0}; wb_add(&u, url); wb_addc(&u, '?'); wb_addn(&u, q.p ? q.p : "", q.len); wb_add(&u, frag);
        queue_nav(p, u.p ? u.p : url, 0); wb_free(&u);
    }
    wb_free(&q);
}
static void form_reset(struct wpage *p, struct wnode *form)
{
    if (fire(p, form, "reset", 0, 0, 0, 0, 0)) return;                    /* SOMA_972 */
    p->need_style = 1;
    struct wnode *n = form->first;
    while (n) {
        if (n->type == WN_ELEM) {
            if (n->tag == WT_OPTION) n->flags &= (uint16_t)~(WNF_EDITED | WNF_CHECKED);
            if (n->tag == WT_INPUT || n->tag == WT_TEXTAREA || n->tag == WT_SELECT) { n->f2 &= (uint16_t)~F2_TOCADO; n->sel_anc = 0; wd_valor(p->doc, n, 0, 0); n->flags &= (uint16_t)~(WNF_EDITED | WNF_CHECKED); n->sel = 0; if (n->tag == WT_INPUT && wd_attr(n, "checked")) n->flags |= WNF_CHECKED; }
        }
        if (n->first) { n = n->first; continue; }
        while (n && n != form && !n->next) n = n->parent;
        if (!n || n == form) break;
        n = n->next;
    }
    (void)p;
}
static struct wnode *enclosing_form(struct wnode *n) { return wd_formulario(n); }   /* SOMA_972: tambien form="id" */

/* ------------------------------------------------------------ estilo calculado para getComputedStyle */
static void fmt_color(uint32_t c, char *out, uint32_t max)
{
    struct wb b = {0}; uint32_t a = c >> 24;
    if (a == 0) { wu_copy(out, "rgba(0, 0, 0, 0)", max); return; }
    wb_add(&b, a == 255 ? "rgb(" : "rgba("); wb_addint(&b, (c >> 16) & 255); wb_add(&b, ", "); wb_addint(&b, (c >> 8) & 255); wb_add(&b, ", "); wb_addint(&b, c & 255);
    if (a != 255) { int h = (int)((a * 100 + 127) / 255); wb_add(&b, ", 0."); if (h < 10) wb_addc(&b, '0'); if (h % 10 == 0 && h >= 10) h /= 10; wb_addint(&b, h); }   /* SOMA_188: 0.4 como Chrome */
    wb_addc(&b, ')'); wu_copy(out, b.p ? b.p : "", max); wb_free(&b);
}
static void fmt_px(int v, char *out, uint32_t max) { char t[24]; int n = wu_itoa(v, t); t[n++] = 'p'; t[n++] = 'x'; t[n] = 0; wu_copy(out, t, max); }
/* SOMA_188: mas propiedades de getComputedStyle (frameworks: Popper, deteccion de scroll, temas con variables CSS...) */
static void fmt_len188(const struct wlen *l, int base, const char *autov, char *out, uint32_t max)
{
    if (l->kind == LK_AUTO || l->kind == LK_FIT || l->kind == LK_MINC) { wu_copy(out, autov, max); return; }
    if (l->kind == LK_NONE) { wu_copy(out, "none", max); return; }
    if (l->kind == LK_FR) { char t[24]; int k = wu_itoa(l->px / 100, t); t[k] = 0; wu_copy(out, t, max); wu_copy(out + wu_strlen(out), "fr", max - wu_strlen(out)); return; }
    if (l->pct && base < 0) { char t[24]; int k = wu_itoa(l->pct / 100, t); t[k++] = '%'; t[k] = 0; wu_copy(out, t, max); return; }
    fmt_px(l->px + (l->pct && base > 0 ? (int)((int64_t)base * l->pct / 10000) : 0), out, max);
}
/* SOMA_1019: margen o relleno usado de un lado: con auto o %, lo que ha salido al colocar la caja (jQuery, carruseles y menus parten de ahi) */
static int lado1019(const struct wnode *n, const struct wstyle *s, int relleno, int i)
{
    const struct wlen *l = relleno ? &s->padding[i] : &s->margin[i]; const struct wbox *b = n->box && (n->flags & WNF_INDOC) ? n->box : 0;
    if (b && (l->kind == LK_AUTO || l->pct) && s->display != D_INLINE) return relleno ? (i == 0 ? b->pt : i == 1 ? b->pr : i == 2 ? b->pb : b->pl) : (i == 0 ? b->mt : i == 1 ? b->mr : i == 2 ? b->mb : b->ml);
    return l->kind == LK_VAL ? l->px : 0;
}
/* top, right, bottom y left usados de una caja con posicion (CSSOM 9): la distancia de verdad a la caja que la contiene. 0 = que lo diga el estilo */
static int borde1019(struct wpage *p, struct wnode *n, const struct wstyle *s, int i, int *v)
{
    if (!n->box || !(n->flags & WNF_INDOC) || s->position == P_STATIC || s->position == P_STICKY) return 0;
    const struct wlen *L[4] = { &s->top, &s->right, &s->bottom, &s->left }; const struct wlen *l = L[i], *o = L[(i + 2) & 3];
    if (l->kind == LK_VAL && !l->pct) return 0;
    if (s->position == P_RELATIVE) {
        if (l->kind != LK_VAL && o->kind != LK_VAL) { *v = 0; return 1; }
        const struct wlen *q = l->kind == LK_VAL ? l : o; int r = q->px;
        if (q->pct) { const struct wnode *c = n->parent; if (!c || !c->box || !c->st || c->st->display == D_INLINE) return 0; const struct wbox *b = c->box; r += (int)((int64_t)((i & 1) ? b->w - b->bl - b->br - b->pl - b->pr : b->h - b->bt - b->bb - b->pt - b->pb) * q->pct / 10000); }
        *v = q == l ? r : -r; return 1;
    }
    int x, y, w, h, cx = 0, cy = 0, cw = LVW(p), ch = LVH(p); if (!wl_node_rect(p->lay, n, &x, &y, &w, &h)) return 0;
    if (s->position == P_FIXED) return 0;
    struct wnode *c = n->parent; while (c && !(c->type == WN_ELEM && c->st && c->st->position != P_STATIC)) c = c->parent;
    if (c) { if (!c->box || c->st->display == D_INLINE || !wl_node_rect(p->lay, c, &cx, &cy, &cw, &ch)) return 0; cx += c->box->bl; cy += c->box->bt; cw -= c->box->bl + c->box->br; ch -= c->box->bt + c->box->bb; }
    if (l->kind == LK_VAL) { *v = l->px + (int)((int64_t)((i & 1) ? cw : ch) * l->pct / 10000); return 1; }      /* SOMA_1100_PAGINA */
    *v = i == 0 ? y - n->box->mt - cy : i == 3 ? x - n->box->ml - cx : i == 1 ? cx + cw - x - w - n->box->mr : cy + ch - y - h - n->box->mb; return 1;
}
static int side188(const char *q) { return wu_startsi(q, "top") ? 0 : wu_startsi(q, "right") ? 1 : wu_startsi(q, "bottom") ? 2 : wu_startsi(q, "left") ? 3 : -1; }
/* SOMA_965: una lista de CSS tal como se escribio, separada por ", " */
static int lista188(const char *l, char *out, uint32_t max)
{
    uint32_t k = 0; int d = 0; char q = 0; for (; *l && k + 3 < max; l++) { if (q) { if (*l == q) q = 0; } else if (*l == '"' || *l == '\'') q = *l; else if (*l == '(') d++; else if (*l == ')') d--; if (wu_isspace(*l) && !q && k && (out[k - 1] == ' ' || out[k - 1] == '(')) continue; out[k++] = *l; if (*l == ',' && !q) out[k++] = ' '; }
    out[k] = 0; return 0;
}
static int host_computed(void *ud, struct wnode *n, const char *prop, char *out, uint32_t max);
/* SOMA_1126: getComputedStyle da las direcciones enteras y entre comillas: url(foto.jpg) es url("https://.../foto.jpg") */
static void urls_enteras(struct wpage *p, char *t, uint32_t max)
{
    if (!wu_find(t, "url(")) return;
    struct wb b = {0}; char ref[WN_URL_MAX], res[WN_URL_MAX]; const char *q = t;
    while (*q) {
        if (!wu_strnieq(q, "url(", 4)) { wb_addc(&b, *q++); continue; }
        const char *i = q + 4; while (wu_isspace(*i)) i++;
        char c = *i == '"' || *i == '\'' ? *i++ : 0; const char *f = i; while (*f && (c ? *f != c : *f != ')')) f++;
        const char *z = f; while (*z && *z != ')') z++; if (*z) z++;
        uint32_t n = (uint32_t)(f - i); while (!c && n && wu_isspace(i[n - 1])) n--;
        if (n >= sizeof ref - 1 || wu_strnieq(i, "data:", 5) || *i == '#') { wb_addn(&b, q, (uint32_t)(z - q)); q = z; continue; }
        wu_copyn(ref, i, n, sizeof ref); abs_url(p, ref, res, sizeof res); wb_add(&b, "url(\""); wb_add(&b, res); wb_add(&b, "\")"); q = z;
    }
    if (b.p && b.len < max) wu_copy(t, b.p, max);
    wb_free(&b);
}
/* SOMA_1100_PAGINA: las formas cortas, hechas con lo que contestan las largas. -2 = no es una de estas */
static int cortas1100(struct wpage *p, struct wnode *n, const struct wstyle *s, const char *prop, char *out, uint32_t max)
{
    if (wu_streq(prop, "flex")) { char a[24], b[24], c[40]; host_computed(p, n, "flex-grow", a, sizeof a); host_computed(p, n, "flex-shrink", b, sizeof b); host_computed(p, n, "flex-basis", c, sizeof c); uint32_t k = wu_copy(out, a, max); k += wu_copy(out + k, " ", max - k); k += wu_copy(out + k, b, max - k); k += wu_copy(out + k, " ", max - k); wu_copy(out + k, c, max - k); return 0; }
    if (wu_streq(prop, "gap") || wu_streq(prop, "grid-gap")) { char a[40], b[40]; host_computed(p, n, "row-gap", a, sizeof a); host_computed(p, n, "column-gap", b, sizeof b); uint32_t k = wu_copy(out, a, max); if (!wu_streq(a, b)) { k += wu_copy(out + k, " ", max - k); wu_copy(out + k, b, max - k); } return 0; }
    int in = wu_streq(prop, "inset"), ii = wu_streq(prop, "inset-inline"), ib = wu_streq(prop, "inset-block");
    if (in || ii || ib) {
        static const char *const L[] = { "top", "right", "bottom", "left" }; char v[4][40]; for (int i = 0; i < 4; i++) host_computed(p, n, L[i], v[i], sizeof v[0]);
        int o[4] = { 0, 1, 2, 3 }, c; if (in) c = !wu_streq(v[3], v[1]) ? 4 : !wu_streq(v[2], v[0]) ? 3 : !wu_streq(v[1], v[0]) ? 2 : 1; else { o[0] = ii ? 3 : 0; o[1] = ii ? 1 : 2; c = wu_streq(v[o[0]], v[o[1]]) ? 1 : 2; }
        uint32_t k = 0; out[0] = 0; for (int i = 0; i < c; i++) { if (i) k += wu_copy(out + k, " ", max - k); k += wu_copy(out + k, v[o[i]], max - k); } return 0; }
    if (wu_streq(prop, "margin-block") || wu_streq(prop, "margin-inline") || wu_streq(prop, "padding-block") || wu_streq(prop, "padding-inline")) {
        int mg = prop[0] == 'm', bl = wu_find(prop, "block") != 0, x = lado1019(n, s, mg ? 0 : 1, bl ? 0 : 3), y = lado1019(n, s, mg ? 0 : 1, bl ? 2 : 1);
        fmt_px(x, out, max); if (x != y) { uint32_t k = wu_strlen(out); k += wu_copy(out + k, " ", max - k); fmt_px(y, out + k, max - k); } return 0; }
    static const char *const LB[] = { "border-top", "border-right", "border-bottom", "border-left" };      /* SOMA_1124: las cortas salian siempre "0px none" */
    if (wu_starts(prop, "border-block") || wu_starts(prop, "border-inline")) {
        int en = prop[7] == 'i'; const char *r = prop + (en ? 13 : 12); char q[40], b[120]; int ini = wu_starts(r, "-start"), fin = wu_starts(r, "-end");
        if (ini || fin) { r += ini ? 6 : 4; wu_copy(q + wu_copy(q, LB[en ? ini ? 3 : 1 : ini ? 0 : 2], sizeof q), r, 12); return host_computed(p, n, q, out, max); }
        wu_copy(q + wu_copy(q, LB[en ? 3 : 0], sizeof q), r, 12); host_computed(p, n, q, out, max); wu_copy(q + wu_copy(q, LB[en ? 1 : 2], sizeof q), r, 12); host_computed(p, n, q, b, sizeof b); if (wu_streq(b, out)) return 0;
        if (!*r) { out[0] = 0; return 2; }
        uint32_t k = wu_strlen(out); k += wu_copy(out + k, " ", max - k); wu_copy(out + k, b, max - k); return 0;
    }
    if (wu_streq(prop, "border-style") || wu_streq(prop, "border-color") || wu_streq(prop, "border-width")) {
        char c[4][48], q[32]; uint32_t k = 0; for (int i = 0; i < 4; i++) { wu_copy(q + wu_copy(q, LB[i], sizeof q), prop + 6, 12); host_computed(p, n, q, c[i], sizeof c[i]); }
        int m = !wu_streq(c[3], c[1]) ? 4 : !wu_streq(c[2], c[0]) ? 3 : !wu_streq(c[1], c[0]) ? 2 : 1; for (int i = 0; i < m; i++) { if (i) k += wu_copy(out + k, " ", max - k); k += wu_copy(out + k, c[i], max - k); } return 0;
    }
    if (wu_starts(prop, "column-rule-")) {
        static const char *const E[] = { "none", "solid", "dashed", "dotted" }; const char *r = prop + 12;
        if (r[0] == 'w') fmt_px(s->crule_s || s->crule_w ? s->crule_w : wc_de_css(3), out, max); else if (r[0] == 's') wu_copy(out, s->crule_s < 4 ? E[s->crule_s] : "solid", max); else fmt_color(s->crule_c || s->crule_s ? s->crule_c : s->color, out, max);
        return 0;
    }
    if (wu_streq(prop, "border") || wu_streq(prop, "column-rule") || wu_streq(prop, LB[0]) || wu_streq(prop, LB[1]) || wu_streq(prop, LB[2]) || wu_streq(prop, LB[3])) {
        static const char *const T[] = { "-width", "-style", "-color" }; int todos = wu_streq(prop, "border"), regla = prop[0] == 'c'; char c[4][120], q[32], v[48];
        for (int i = 0; i < (todos ? 4 : 1); i++) { uint32_t k = 0; for (int j = 0; j < 3; j++) { wu_copy(q + wu_copy(q, todos ? LB[i] : prop, sizeof q), T[j], 8); host_computed(p, n, q, v, sizeof v); if (regla && j == 1 && wu_streq(v, "none")) continue; if (j) k += wu_copy(c[i] + k, " ", 2); k += wu_copy(c[i] + k, v, (uint32_t)sizeof c[i] - k); } }
        out[0] = 0; for (int i = 1; todos && i < 4; i++) if (!wu_streq(c[0], c[i])) return 2;      /* 2: vacio a proposito */
        wu_copy(out, c[0], max); return 0;
    }
    if (wu_streq(prop, "outline")) { char c[48]; host_computed(p, n, "outline-width", out, max); uint32_t k = wu_strlen(out); host_computed(p, n, "outline-style", c, sizeof c); k += wu_copy(out + k, " ", max - k); k += wu_copy(out + k, c, max - k); host_computed(p, n, "outline-color", c, sizeof c); k += wu_copy(out + k, " ", max - k); wu_copy(out + k, c, max - k); return 0; }
    if (wu_streq(prop, "transform-origin")) {
        const struct wbox *b = n->box && (n->flags & WNF_INDOC) && !(s->display == D_INLINE && n->box->kind == 0) ? n->box : 0; if (!b) { wu_copy(out, "50% 50%", max); return 0; }
        for (int i = 0, k = 0; i < 2; i++) { const struct wlen *l = i ? &s->to_y : &s->to_x; int64_t t = i ? b->h : b->w, m = l->kind == LK_VAL ? (int64_t)l->px * 1000 + t * l->pct / 10 : t * 500; if (i) out[k++] = ' ';
            if (m < 0) { out[k++] = '-'; m = -m; } k += wu_itoa((int)(m / 1000), out + k); m %= 1000; if (m) { char f[5] = { '.', (char)('0' + m / 100), (char)('0' + m / 10 % 10), (char)('0' + m % 10), 0 }; int z = 3; while (z > 1 && f[z] == '0') f[z--] = 0; k += (int)wu_copy(out + k, f, max - (uint32_t)k); } k += (int)wu_copy(out + k, "px", max - (uint32_t)k); }
        return 0; }
    if (wu_streq(prop, "background")) {
        static const char *const L[] = { "background-color", "background-image", "background-repeat", "background-attachment", "background-position", "/", "background-size", "background-origin", "background-clip" }; if (s->fo[0] && wu_strchr(s->fo[0], ',') && s->fon) return -2;
        char *t = (char *)kmalloc(max); if (!t) return -2; uint32_t k = 0; out[0] = 0; for (int i = 0; i < 9; i++) { if (i) k += wu_copy(out + k, " ", max - k); if (L[i][0] == '/') { k += wu_copy(out + k, "/", max - k); continue; } t[0] = 0; host_computed(p, n, L[i], t, max); k += wu_copy(out + k, t, max - k); } kfree(t); return 0; }
    if (wu_streq(prop, "content") && s->cont_u) { char *u = (char *)kmalloc(WN_URL_MAX); if (!u) return -2; abs_url(p, s->cont_u, u, WN_URL_MAX); uint32_t k = wu_copy(out, "url(\"", max); k += wu_copy(out + k, u, max - k); wu_copy(out + k, "\")", max - k); kfree(u); return 0; }
    return -2;
}
static int host_computed188(struct wpage *p, struct wnode *n, const struct wstyle *s, const char *prop, char *out, uint32_t max)
{
    static const char *JC[] = { "flex-start", "flex-end", "center", "space-between", "space-around", "space-evenly", "start", "end" };
    static const char *AI[] = { "normal", "flex-start", "flex-end", "center", "baseline", "auto" };
    static const char *WS[] = { "normal", "nowrap", "pre", "pre-wrap", "pre-line" };
    static const char *VA[] = { "baseline", "top", "middle", "bottom", "sub", "super", "text-top", "text-bottom" };
    static const char *LST[] = { "disc", "circle", "square", "decimal", "none", "lower-alpha", "lower-roman", "upper-alpha" };
    static const char *FD[] = { "row", "row-reverse", "column", "column-reverse" };
    static const char *BS[] = { "none", "solid", "dashed", "dotted", "inset", "outset", "double", "groove", "ridge", "inset", "outset", "hidden" };
    static const char *TT[] = { "none", "uppercase", "lowercase", "capitalize" };
    int pw = n->parent && (n->parent->flags & WNF_INDOC) && n->parent->box ? n->parent->box->w : -1;
    if (prop[0] == '-' && prop[1] == '-') return wc_custom_prop(s, prop, out, max);
    if (wu_streq(prop, "inline-size")) prop = "width"; else if (wu_streq(prop, "block-size")) prop = "height";
    if (wu_streq(prop, "width") || wu_streq(prop, "height")) {
        /* SOMA_1009: la medida del contenido (con box-sizing: border-box, la de la caja); sin caja, lo que diga el estilo. jQuery y muchas mas parten de aqui */
        int w = wu_streq(prop, "width"); const struct wlen *l = w ? &s->width : &s->height; const struct wbox *b = n->box && (n->flags & WNF_INDOC) ? n->box : 0;
        const struct wnode *pa = n->parent; while (pa && pa->type == WN_ELEM && pa->st && pa->st->display == D_CONTENTS) pa = pa->parent;
        int pd = pa && pa->type == WN_ELEM && pa->st ? pa->st->display : 0, enl = pd != D_FLEX && pd != D_INLINE_FLEX && pd != D_GRID && pd != D_INLINE_GRID;      /* SOMA_1124: <span> con un bloque dentro: tambien "auto" */
        if (b && !(s->display == D_INLINE && (b->kind == 0 || (b->kind == 1 && enl)) && !s->floating && s->position != P_ABSOLUTE && s->position != P_FIXED)) { int v = w ? b->w : b->h; if (!s->box_sizing) v -= w ? b->pl + b->pr + b->bl + b->br : b->pt + b->pb + b->bt + b->bb; fmt_px(v < 0 ? 0 : v, out, max); }
        else if (l->kind == LK_VAL && s->display != D_INLINE) { if (l->pct && !l->px) { uint32_t k = (uint32_t)wu_itoa(l->pct / 100, out); int f = l->pct % 100; if (f) { out[k++] = '.'; out[k++] = (char)('0' + f / 10); if (f % 10) out[k++] = (char)('0' + f % 10); } out[k++] = '%'; out[k] = 0; } else fmt_px(l->px, out, max); }
        else wu_copy(out, l->kind == LK_MINC ? "min-content" : "auto", max);
        return 0;
    }
    if (wu_streq(prop, "top") || wu_streq(prop, "right") || wu_streq(prop, "bottom") || wu_streq(prop, "left")) {
        int i = side188(prop); const struct wlen *l = i == 0 ? &s->top : i == 1 ? &s->right : i == 2 ? &s->bottom : &s->left;
        int v; if (borde1019(p, n, s, i, &v)) { fmt_px(v, out, max); return 0; }
        fmt_len188(l, (i & 1) ? pw : -1, "auto", out, max); return 0; }
    if (wu_startsi(prop, "grid-template-") && n->box && (n->flags & WNF_INDOC)) {
        int k = wu_streq(prop + 14, "rows") ? 1 : wu_streq(prop + 14, "columns") ? 0 : -1;
        if (k >= 0 && n->box->npst[k]) { uint32_t o = 0; for (int i = 0; i < n->box->npst[k] && o + 24 < max; i++) { int v = n->box->pst[k][i], f = v & 63; if (i) out[o++] = ' '; o += (uint32_t)wu_itoa(v >> 6, out + o); if (f) { f = f * 1000000 / 64; char t[8]; for (int z = 5; z >= 0; z--) { t[z] = (char)('0' + f % 10); f /= 10; } int z = 6; while (z && t[z - 1] == '0') z--; out[o++] = '.'; memcpy(out + o, t, (uint32_t)z); o += (uint32_t)z; } out[o++] = 'p'; out[o++] = 'x'; } out[o] = 0; return 0; }
    }
    if (wu_streq(prop, "word-break")) { static const char *const W[] = { "normal", "break-all", "keep-all", "break-word" }; wu_copy(out, W[s->wb_css & 3], max); return 0; }   /* SOMA_1008 */
    if (wu_streq(prop, "-webkit-line-clamp")) { if (s->line_clamp) out[wu_itoa(s->line_clamp, out)] = 0; else wu_copy(out, "none", max); return 0; }      /* SOMA_1039 */
    if (wu_streq(prop, "-webkit-box-orient")) { wu_copy(out, s->box_v ? "vertical" : "horizontal", max); return 0; }
    if (wu_streq(prop, "overflow-wrap") || wu_streq(prop, "word-wrap")) { wu_copy(out, s->ow_css == 1 ? "break-word" : s->ow_css ? "anywhere" : "normal", max); return 0; }
    if ((wu_streq(prop, "min-width") && !s->min_w_hay) || (wu_streq(prop, "min-height") && !s->min_h_hay)) { const struct wstyle *ps = n->parent && n->parent->type == WN_ELEM ? n->parent->st : 0; if (ps && (ps->display == D_FLEX || ps->display == D_GRID || ps->display == D_INLINE_FLEX || ps->display == D_INLINE_GRID)) { wu_copy(out, "auto", max); return 0; } }
    if (prop[0] == 'm' && wu_streq(prop + 3, "-width")) { const struct wlen *l = prop[1] == 'i' ? &s->min_w : &s->max_w; if (l->kind == LK_FIT || l->kind == LK_MINC) { wu_copy(out, l->kind == LK_MINC ? "min-content" : l->px ? "max-content" : "fit-content", max); return 0; } }
    if ((wu_starts(prop, "min-") || wu_starts(prop, "max-")) && (wu_streq(prop + 4, "width") || wu_streq(prop + 4, "height"))) {      /* SOMA_1124: con %, el % (en px salia lo que media) */
        int mi = prop[1] == 'i', an = prop[4] == 'w'; const struct wlen *l = mi ? an ? &s->min_w : &s->min_h : an ? &s->max_w : &s->max_h;
        if (l->kind != LK_VAL || !l->pct) { fmt_len188(l, -1, mi ? "auto" : "none", out, max); return 0; }
        char t[32]; int v = l->pct < 0 ? -l->pct : l->pct, k = 0; if (l->pct < 0) t[k++] = '-';
        k += wu_itoa(v / 100, t + k); if (v % 100) { t[k++] = '.'; t[k++] = (char)('0' + v / 10 % 10); if (v % 10) t[k++] = (char)('0' + v % 10); }
        t[k++] = '%'; t[k] = 0; if (!l->px) { wu_copy(out, t, max); return 0; }
        uint32_t o = wu_copy(out, "calc(", max); o += wu_copy(out + o, t, max - o); o += wu_copy(out + o, l->px < 0 ? " - " : " + ", max - o); fmt_px(l->px < 0 ? -l->px : l->px, out + o, max - o); o += wu_strlen(out + o); wu_copy(out + o, ")", max - o); return 0;
    }
    if (wu_streq(prop, "margin") || wu_streq(prop, "padding") || wu_streq(prop, "border-width")) {
        int v[4]; for (int i = 0; i < 4; i++) v[i] = prop[0] == 'm' ? lado1019(n, s, 0, i) : prop[0] == 'p' ? lado1019(n, s, 1, i) : (s->border_style[i] ? s->border_w[i] : 0);
        int k = (v[3] != v[1]) ? 4 : (v[2] != v[0]) ? 3 : (v[1] != v[0]) ? 2 : 1;
        struct wb b = {0}; for (int i = 0; i < k; i++) { if (i) wb_addc(&b, ' '); wb_addint(&b, v[i]); wb_add(&b, "px"); }
        wu_copy(out, b.p ? b.p : "0px", max); wb_free(&b); return 0; }
    if (wu_streq(prop, "empty-cells")) { wu_copy(out, s->sin_vacias ? "hide" : "show", max); return 0; }
    if (wu_streq(prop, "caption-side")) { wu_copy(out, s->titulo_abajo ? "bottom" : "top", max); return 0; }      /* SOMA_1126 */
    if (wu_streq(prop, "flex-direction")) { wu_copy(out, FD[s->flex_dir & 3], max); return 0; }
    if (wu_streq(prop, "flex-wrap")) { wu_copy(out, s->flex_wrap == 2 ? "wrap-reverse" : s->flex_wrap ? "wrap" : "nowrap", max); return 0; }
    if (wu_streq(prop, "justify-content")) { wu_copy(out, s->justify == JC_START ? s->jc_hay ? "flex-start" : "normal" : s->justify < 8 ? JC[s->justify] : "normal", max); return 0; }
    if (wu_streq(prop, "align-items")) { wu_copy(out, s->align_items < 6 ? AI[s->align_items] : "normal", max); return 0; }
    if (wu_streq(prop, "align-self")) { wu_copy(out, s->align_self == AI_AUTO ? "auto" : s->align_self < 6 ? AI[s->align_self] : "auto", max); return 0; }
    if (wu_streq(prop, "align-content")) { wu_copy(out, s->align_content ? (s->align_content < 6 ? JC[s->align_content] : "normal") : "normal", max); return 0; }
    if (wu_streq(prop, "flex-grow") || wu_streq(prop, "flex-shrink")) { int v = prop[5] == 'g' ? s->flex_grow : s->flex_shrink; struct wb b = {0}; wb_addint(&b, v / 100); if (v % 100) { wb_addc(&b, '.'); int f = v % 100; if (f < 10) wb_addc(&b, '0'); if (f % 10 == 0) f /= 10; wb_addint(&b, f); } wu_copy(out, b.p ? b.p : "0", max); wb_free(&b); return 0; }
    if (wu_streq(prop, "flex-basis")) { fmt_len188(&s->flex_basis, s->flex_basis.pct && !s->flex_basis.px ? -1 : pw, "auto", out, max); return 0; }
    if (wu_streq(prop, "column-count")) { char t[8]; int k = wu_itoa(s->col_n, t); t[k] = 0; wu_copy(out, s->col_n ? t : "auto", max); return 0; }      /* SOMA_1122 */
    if (wu_streq(prop, "aspect-ratio")) { char t[40]; int a = s->ar_w, b = s->ar_h, k; if (!a || !b) { wu_copy(out, "auto", max); return 0; } for (int q = 1000; q > 1; q /= 10) if (a % q == 0 && b % q == 0) { a /= q; b /= q; break; }
        k = wu_itoa(a, t); wu_copy(t + k, " / ", sizeof t - (uint32_t)k); k += 3; k += wu_itoa(b, t + k); t[k] = 0; wu_copy(out, t, max); return 0; }
    if (wu_streq(prop, "order")) { char t[16]; int k = wu_itoa(s->order, t); t[k] = 0; wu_copy(out, t, max); return 0; }
    if (wu_streq(prop, "row-gap") || wu_streq(prop, "column-gap")) { const struct wlen *l = prop[0] == 'r' ? &s->gap_r : &s->gap_c; if (l->kind == LK_VAL && !l->px && !l->pct && !(s->gap_hay & (prop[0] == 'r' ? 1 : 2))) wu_copy(out, "normal", max); else fmt_len188(l, pw, "normal", out, max); return 0; }
    if (wu_streq(prop, "white-space")) { wu_copy(out, s->white_space < 5 ? WS[s->white_space] : "normal", max); return 0; }
    if (wu_streq(prop, "text-transform")) { wu_copy(out, s->text_transform < 4 ? TT[s->text_transform] : "none", max); return 0; }
    if (wu_streq(prop, "letter-spacing")) { if (!s->letter_sp) { wu_copy(out, "normal", max); return 0; }
        int64_t m = ((int64_t)s->letter_sp * 1000 + (s->letter_sp < 0 ? -512 : 512)) / 1024; char t[32]; int k = 0; if (m < 0) { t[k++] = '-'; m = -m; } k += wu_itoa((int)(m / 1000), t + k); int d = (int)(m % 1000);
        if (d) { t[k++] = '.'; t[k++] = (char)('0' + d / 100); if (d % 100) { t[k++] = (char)('0' + d / 10 % 10); if (d % 10) t[k++] = (char)('0' + d % 10); } } t[k] = 0; wu_copy(out, t, max); wu_copy(out + wu_strlen(out), "px", max - wu_strlen(out)); return 0; }
    if (wu_streq(prop, "vertical-align")) { if (s->vertical_align == VA_LARGO) { fmt_px(s->va_px, out, max); return 0; } wu_copy(out, s->vertical_align < 8 ? VA[s->vertical_align] : "baseline", max); return 0; }
    if (wu_streq(prop, "list-style-type")) { wu_copy(out, s->list_style < 8 ? LST[s->list_style] : "disc", max); return 0; }
    if (wu_streq(prop, "pointer-events")) { wu_copy(out, s->no_ptr ? "none" : "auto", max); return 0; }
    if (wu_streq(prop, "clear")) { wu_copy(out, s->clear == 1 ? "left" : s->clear == 2 ? "right" : s->clear == 3 ? "both" : "none", max); return 0; }
    if (wu_streq(prop, "text-overflow")) { wu_copy(out, s->text_overflow ? "ellipsis" : "clip", max); return 0; }
    if (wu_streq(prop, "direction")) { wu_copy(out, "ltr", max); return 0; }
    if (wu_streq(prop, "writing-mode")) { wu_copy(out, "horizontal-tb", max); return 0; }
    if (wu_streq(prop, "content")) {                                     /* SOMA_989: el texto de ::before y ::after, entre comillas */
        const struct wnode *c = (n->flags & WNF_PSEUDO) ? n->first : 0; if (!(n->flags & WNF_PSEUDO)) { wu_copy(out, "normal", max); return 0; }
        uint32_t k = 0; out[k++] = '"'; for (; c; c = c->next) if (c->type == WN_TEXT) for (uint32_t i = 0; i < c->tlen && k + 4 < max; i++) { if (c->name[i] == '"' || c->name[i] == '\\') out[k++] = '\\'; out[k++] = c->name[i]; }
        out[k++] = '"'; out[k] = 0; return 0; }
    if (wu_streq(prop, "user-select") || wu_streq(prop, "-webkit-user-select")) { wu_copy(out, s->no_sel ? "none" : "auto", max); return 0; }
    if (wu_streq(prop, "background-image")) {
        if (s->fo[0] && (s->fon || !s->bg_image)) { int rc = lista188(s->fo[0], out, max); urls_enteras(p, out, max); return rc; }   /* SOMA_965 */
        if (!s->bg_image) { wu_copy(out, "none", max); return 0; }
        struct wb b = {0}; wb_add(&b, "url(\""); wb_add(&b, s->bg_image); wb_add(&b, "\")"); wu_copy(out, b.p ? b.p : "none", max); wb_free(&b); urls_enteras(p, out, max); return 0; }
    {   static const char *const FO[] = { "background-position", "background-size", "background-repeat", "background-attachment", "background-origin", "background-clip" }, *const FD0[] = { "0% 0%", "auto", "repeat", "scroll", "padding-box", "border-box" };
        for (int i = 0; i < 6; i++) if (wu_streq(prop, FO[i])) return lista188(s->fo[i + 1] ? s->fo[i + 1] : FD0[i], out, max);
        static const char *const RA[] = { "border-top-left-radius", "border-top-right-radius", "border-bottom-right-radius", "border-bottom-left-radius" };
        for (int i = 0; i < 4; i++) if (wu_streq(prop, RA[i])) { fmt_len188(&s->rad[0][i], -1, "0px", out, max); return 0; } }
    if (wu_streq(prop, "border-radius")) {
#define IG_(a, b) (s->rad[0][a].px == s->rad[0][b].px && s->rad[0][a].pct == s->rad[0][b].pct)
        int nr = !IG_(3, 1) ? 4 : !IG_(2, 0) ? 3 : !IG_(1, 0) ? 2 : 1;
#undef IG_
        uint32_t k = 0; for (int i = 0; i < nr; i++) { char t[24]; fmt_len188(&s->rad[0][i], -1, "0px", t, sizeof t); if (k && k + 1 < max) out[k++] = ' '; k += wu_copy(out + k, t, max - k); } return 0; }
    if (wu_streq(prop, "outline-style")) { wu_copy(out, s->ol_s ? BS[s->ol_s & 3] : "none", max); return 0; }
    if (wu_streq(prop, "outline-color")) { fmt_color(!s->ol_s || s->ol_c == 1 ? s->color : s->ol_c, out, max); return 0; }   /* SOMA_972 */
    if (wu_streq(prop, "text-indent")) { fmt_len188(&s->text_indent, -1, "0px", out, max); return 0; }
    if (wu_streq(prop, "outline-width")) { fmt_px(s->ol_s || s->ol_w ? s->ol_w : 3, out, max); return 0; }
    if (wu_startsi(prop, "border-") && (wu_find(prop, "-style") || wu_find(prop, "-color"))) {
        int i = side188(prop + 7); if (i < 0) i = 0;
        if (wu_find(prop, "-style")) wu_copy(out, s->border_style[i] < 12 ? BS[s->border_style[i]] : "solid", max);
        else fmt_color(s->border_color[i] == 1 ? s->color : s->border_color[i], out, max);
        return 0; }
    if (wu_streq(prop, "box-shadow")) {
        struct wb b = {0}; for (uint32_t i = 0; s->som && i < s->som->n; i++) {      /* SOMA_1122: la lista entera, tambien las de dentro */
            const struct wsombra *q = &s->som->s[i]; char col[48]; fmt_color(q->c, col, sizeof col); if (i) wb_add(&b, ", "); wb_add(&b, col);
            const int v[4] = { q->x, q->y, q->b, q->e }; for (int k = 0; k < 4; k++) { wb_addc(&b, ' '); wb_addint(&b, v[k]); wb_add(&b, "px"); } if (q->dentro) wb_add(&b, " inset"); }
        wu_copy(out, b.p ? b.p : "none", max); wb_free(&b); return 0; }
    if (wu_streq(prop, "filter") || wu_streq(prop, "backdrop-filter") || wu_streq(prop, "-webkit-backdrop-filter")) { struct wb b = {0}; wc_fil_txt(prop[0] == 'f' ? s->fil : s->bdf, &b, fmt_color); wu_copy(out, b.p ? b.p : "none", max); wb_free(&b); return 0; }   /* SOMA_981 */
    if (wu_streq(prop, "clip-path")) { wu_copy(out, s->ef[2] ? s->ef[2] : "none", max); return 0; }
    if (wu_streq(prop, "mask-image") || wu_streq(prop, "-webkit-mask-image")) return lista188(s->mk[0] ? s->mk[0] : "none", out, max);
    if (wu_streq(prop, "mix-blend-mode")) { wu_copy(out, wc_mez_nom(s->mezcla), max); return 0; }
    if (wu_streq(prop, "text-shadow")) {
        struct wb b = {0}; for (uint32_t i = 0; s->tsom && i < s->tsom->n; i++) { const struct wsombra *q = &s->tsom->s[i]; char col[48]; fmt_color(q->c, col, sizeof col); if (i) wb_add(&b, ", "); wb_add(&b, col); const int v[3] = { q->x, q->y, q->b }; for (int k = 0; k < 3; k++) { wb_addc(&b, ' '); wb_addint(&b, v[k]); wb_add(&b, "px"); } }
        wu_copy(out, b.p ? b.p : "none", max); wb_free(&b); return 0; }
    if (wu_startsi(prop, "transition") || wu_startsi(prop, "animation")) {   /* SOMA_964: las listas, como se escribieron */
        static const struct { const char *n; uint8_t an, i; const char *d; } K[] = { { "transition-property", 0, 0, "all" }, { "transition-duration", 0, 1, "0s" }, { "transition-timing-function", 0, 2, "ease" }, { "transition-delay", 0, 3, "0s" }, { "animation-name", 1, 0, "none" }, { "animation-duration", 1, 1, "0s" }, { "animation-timing-function", 1, 2, "ease" }, { "animation-delay", 1, 3, "0s" }, { "animation-iteration-count", 1, 4, "1" }, { "animation-direction", 1, 5, "normal" }, { "animation-fill-mode", 1, 6, "none" }, { "animation-play-state", 1, 7, "running" } };
        for (unsigned i = 0; i < sizeof K / sizeof K[0]; i++) if (wu_streq(prop, K[i].n)) {
            const char *v = K[i].an ? s->an[K[i].i] : s->tr[K[i].i]; if (!v) v = K[i].d; int t = K[i].i == 1 || K[i].i == 3; struct wb b = {0}; int d = 0;
            for (const char *q = v; *q; ) {                              /* separados por ", "; los tiempos, en segundos */
                while (*q == ' ') q++;
                const char *e = q; while (*e && (*e != ',' || d)) { if (*e == '(') d++; else if (*e == ')') d--; e++; }
                if (b.len) wb_add(&b, ", ");
                if (t) { int ms = wc_an_ms(q, (uint32_t)(e - q)); if (ms < 0) { wb_addc(&b, '-'); ms = -ms; } wb_addint(&b, ms / 1000); ms %= 1000; if (ms) { char f[5] = { '.', (char)('0' + ms / 100), (char)('0' + ms / 10 % 10), (char)('0' + ms % 10), 0 }; int k = 3; while (k > 1 && f[k] == '0') f[k--] = 0; wb_add(&b, f); } wb_addc(&b, 's'); }
                else { const char *z = e; while (z > q && z[-1] == ' ') z--; wb_addn(&b, q, (uint32_t)(z - q)); }
                q = *e ? e + 1 : e; }
            wu_copy(out, b.p ? b.p : K[i].d, max); wb_free(&b); return 0; }
        return -1; }
    if (wu_streq(prop, "transform") || wu_streq(prop, "rotate") || wu_streq(prop, "scale") || wu_streq(prop, "translate")) {   /* SOMA_963_TRANSFORMA */
        struct wstyle t = *s; int k = prop[0] == 'r' ? 1 : prop[0] == 's' ? 2 : prop[0] == 't' && prop[2] == 'a' && prop[4] == 's' && prop[5] == 'l' ? 0 : -1;
        const struct wtf *q = k < 0 ? s->tf : s->tfi[k]; if (!q) { wu_copy(out, "none", max); return 0; }
        t.tf = k < 0 ? s->tf : 0; for (int i = 0; i < 3; i++) t.tfi[i] = i == k ? s->tfi[i] : 0;
        int bw = n->box && (n->flags & WNF_INDOC) ? n->box->w : 0, bh = n->box && (n->flags & WNF_INDOC) ? n->box->h : 0; struct wmat m; (void)wc_tf_matriz(&t, bw, bh, 0, &m);
        int64_t v[6] = { m.a, m.b, m.c, m.d, m.e, m.f }; struct wb b = {0};
#define Q6(x) do { int64_t q_ = (x), u_ = ((q_ < 0 ? -q_ : q_) * 1000000 + 32768) >> 16; char f_[8]; if (q_ < 0 && u_) wb_addc(&b, '-'); if (q_ && (q_ & 0xFFFF)) u_ = (u_ + 5) / 10 * 10; wb_addint(&b, u_ / 1000000); u_ %= 1000000; if (u_) { for (int i_ = 5; i_ >= 0; i_--) { f_[i_] = (char)('0' + u_ % 10); u_ /= 10; } int l_ = 6; while (l_ && f_[l_ - 1] == '0') l_--; wb_addc(&b, '.'); wb_addn(&b, f_, (uint32_t)l_); } } while (0)
        if (k == 1) { Q6((int64_t)s->tfi[1]->op[0].v[0] * 65536 / 1000); wb_add(&b, "deg"); }
        else if (k == 2) { Q6(m.a); if (m.a != m.d) { wb_addc(&b, ' '); Q6(m.d); } }
        else if (k == 0) { Q6(m.e); wb_add(&b, "px"); if (m.f) { wb_addc(&b, ' '); Q6(m.f); wb_add(&b, "px"); } }
        else { wb_add(&b, "matrix("); for (int i = 0; i < 6; i++) { if (i) wb_add(&b, ", "); Q6(v[i]); } wb_addc(&b, ')'); }
#undef Q6
        wu_copy(out, b.p ? b.p : "none", max); wb_free(&b); return 0; }
    return -1;
}
static int host_computed(void *ud, struct wnode *n, const char *prop, char *out, uint32_t max)
{
    struct wpage *p = (struct wpage *)ud; ensure_layout(p);
    const struct wstyle *s = n ? n->st : 0; if (!s) return -1;
    { int r = cortas1100(p, n, s, prop, out, max); if (r != -2) return r; }
    static const char *DISP[] = { "none", "block", "inline", "inline-block", "list-item", "flex", "inline-flex", "table", "table-row", "table-cell", "table-row-group", "table-caption", "grid", "contents", "inline-table", "inline-grid" };
    static const char *POS[] = { "static", "relative", "absolute", "fixed", "sticky" };
    static const char *TA[] = { "start", "left", "right", "center", "justify", "end", "-webkit-left", "-webkit-center", "-webkit-right" };
    if (n->type == WN_ELEM && wc_svp_calculado(n, prop, out, max)) return 0;   /* SOMA_987 */
    if (wu_streq(prop, "display")) {
        int d = s->display; const struct wnode *q = n->parent; while (q && q->type == WN_ELEM && q->st && q->st->display == D_CONTENTS) q = q->parent;
        int pd = q && q->type == WN_ELEM && q->st ? q->st->display : 0;       /* SOMA_1008: dentro de un flex o una rejilla, flotante o absoluto, es un bloque */
        if (s->floating || s->position == P_ABSOLUTE || s->position == P_FIXED || pd == D_FLEX || pd == D_INLINE_FLEX || pd == D_GRID || pd == D_INLINE_GRID)
            d = d == D_INLINE || d == D_INLINE_BLOCK || (d >= D_TABLE_ROW && d <= D_TABLE_CAPTION) ? D_BLOCK : d == D_INLINE_FLEX ? D_FLEX : d == D_INLINE_GRID ? D_GRID : d == D_INLINE_TABLE ? D_TABLE : d;
        wu_copy(out, s->bfc == 2 ? d == D_INLINE_FLEX ? "-webkit-inline-box" : "-webkit-box" : s->bfc && d == D_BLOCK ? "flow-root" : d < 16 ? DISP[d] : "block", max);
    }
    else if (wu_streq(prop, "visibility")) wu_copy(out, s->visibility ? "hidden" : "visible", max);
    else if (wu_streq(prop, "position")) wu_copy(out, s->position < 5 ? POS[s->position] : "static", max);
    else if (wu_streq(prop, "float")) wu_copy(out, s->floating == FL_LEFT ? "left" : s->floating == FL_RIGHT ? "right" : "none", max);
    else if (wu_streq(prop, "color")) fmt_color(s->color, out, max);
    else if (wu_streq(prop, "background-color")) fmt_color(s->bg_color, out, max);
    else if (wu_streq(prop, "width") || wu_streq(prop, "height")) return host_computed188(p, n, s, prop, out, max);
    else if (wu_streq(prop, "font-size")) fmt_px(s->font_px, out, max);
    else if (wu_streq(prop, "font-weight")) { char t[16]; t[wu_itoa(s->peso, t)] = 0; wu_copy(out, t, max); }
    else if (wu_streq(prop, "font-variation-settings")) fvar_txt(wc_fvar(p->css, s), out, max, 0);
    else if (wu_streq(prop, "font-feature-settings")) fvar_txt(s->frasg ? wc_ftexto(p->css, s->frasg) : 0, out, max, 1);   /* SOMA_996 */
    else if (wu_starts(prop, "border-image")) {                           /* SOMA_998 */
        static const char *const N[] = { "source", "slice", "width", "outset", "repeat" }, *const D[] = { "none", "100%", "1", "0", "stretch" };
        if (!prop[12]) { if (!s->bi[0]) { wu_copy(out, "none", max); return 0; } uint32_t k = 0; for (int i = 0; i < 5; i++) { if (i) k += wu_copy(out + k, i == 2 || i == 3 ? " / " : " ", max - k); k += wu_copy(out + k, s->bi[i] ? s->bi[i] : D[i], max - k); } return 0; }
        for (int i = 0; i < 5; i++) if (wu_streq(prop + 13, N[i])) { wu_copy(out, s->bi[i] ? s->bi[i] : D[i], max); return 0; } }
    else if (wu_streq(prop, "text-wrap") || wu_streq(prop, "text-wrap-style")) { static const char *const R[] = { "auto", "balance", "pretty", "stable" }; int nw = s->white_space == WS_NOWRAP || s->white_space == WS_PRE; wu_copy(out, prop[9] ? R[s->reparto & 3] : nw ? "nowrap" : s->reparto ? R[s->reparto & 3] : "wrap", max); }   /* SOMA_1000 */
    else if (wu_streq(prop, "font-kerning")) wu_copy(out, s->fr_kern ? "none" : "auto", max);
    else if (wu_streq(prop, "font-variant-numeric") || wu_streq(prop, "font-variant-ligatures") || wu_streq(prop, "font-variant-caps")) {
        static const char *const N[] = { "lining-nums", "oldstyle-nums", "proportional-nums", "tabular-nums", "diagonal-fractions", "stacked-fractions", "ordinal", "slashed-zero" }, *const Li[] = { "no-common-ligatures", "discretionary-ligatures", "historical-ligatures", "no-contextual" }; uint32_t k = 0; out[0] = 0;
        if (prop[13] == 'c') { int c = s->fr_caps; wu_copy(out, c == 1 ? "small-caps" : c == 3 ? "all-small-caps" : c == 4 ? "petite-caps" : c == 12 ? "all-petite-caps" : c == 16 ? "unicase" : c == 32 ? "titling-caps" : "normal", max); return 0; }
        if (prop[13] == 'l' && s->fr_lig == 9) { wu_copy(out, "none", max); return 0; }
        int b = prop[13] == 'n' ? s->fr_num : s->fr_lig, m = prop[13] == 'n' ? 8 : 4; for (int i = 0; i < m; i++) if (b >> i & 1) { if (k) k += wu_copy(out + k, " ", max - k); k += wu_copy(out + k, m == 8 ? N[i] : Li[i], max - k); }
        if (!k) wu_copy(out, "normal", max); }
    else if (wu_streq(prop, "font-optical-sizing")) wu_copy(out, s->fopt ? "none" : "auto", max);
    else if (wu_streq(prop, "font-stretch")) { char t[24]; int k = wu_itoa(s->fancho / 10, t); if (s->fancho % 10) { t[k++] = '.'; t[k++] = (char)('0' + s->fancho % 10); } t[k++] = '%'; t[k] = 0; wu_copy(out, t, max); }
    else if (wu_streq(prop, "font")) {                                   /* SOMA_995: la forma corta: es lo que se le pone a un canvas para medir */
        char t[40]; uint32_t k = 0; out[0] = 0; if (s->italic) k += wu_copy(out + k, "italic ", max - k);
        if (s->peso != 400) { t[wu_itoa(s->peso, t)] = 0; k += wu_copy(out + k, t, max - k); k += wu_copy(out + k, " ", max - k); }
        fmt_px(s->font_px, t, sizeof t); k += wu_copy(out + k, t, max - k); if (s->lh_mode) { fmt_px(wc_line_px(s), t, sizeof t); k += wu_copy(out + k, " / ", max - k); k += wu_copy(out + k, t, max - k); }
        k += wu_copy(out + k, " ", max - k); familia_txt(wc_ffam(p->css, s), out + k, max - k); }
    else if (wu_streq(prop, "font-style")) wu_copy(out, s->italic ? "italic" : "normal", max);
    else if (wu_streq(prop, "font-family")) familia_txt(wc_ffam(p->css, s), out, max);
    else if (wu_streq(prop, "opacity")) { int v = s->opacity, c = (v * 100 + 127) / 255, m = (v * 1000 + 127) / 255; int r = c * 255; if (r / 100 == v || (r + 50) / 100 == v) m = c * 10; if (v == 255 || !v) wu_copy(out, v ? "1" : "0", max); else { char t[6] = { '0', '.', (char)('0' + m / 100), (char)('0' + m / 10 % 10), (char)('0' + m % 10), 0 }; int k = 4; while (k > 2 && t[k] == '0') t[k--] = 0; wu_copy(out, t, max); } }
    else if (wu_starts(prop, "overflow") && (!prop[8] || (prop[8] == '-' && (prop[9] == 'x' || prop[9] == 'y') && !prop[10]))) {   /* SOMA_988 */
        const char *q[2]; for (int k = 0; k < 2; k++) { int v = k ? s->overflow_y : s->overflow_x; q[k] = v == 1 ? (s->ov_clip >> k & 1 ? "clip" : "hidden") : v == 2 ? (s->ov_scr >> k & 1 ? "scroll" : "auto") : "visible"; }
        uint32_t k = wu_copy(out, q[prop[8] && prop[9] == 'y'], max); if (!prop[8] && !wu_streq(q[0], q[1]) && k + 10 < max) { out[k++] = ' '; wu_copy(out + k, q[1], max - k); } }
    else if (wu_starts(prop, "scroll-") || wu_starts(prop, "scrollbar-")) {
        const struct wlen *l = wu_streq(prop, "scroll-padding-top") ? &s->snap_pt : wu_streq(prop, "scroll-padding-left") ? &s->snap_pl : wu_streq(prop, "scroll-margin-top") ? &s->snap_mt : wu_streq(prop, "scroll-margin-left") ? &s->snap_ml : 0;
        if (l) { struct wb b = {0}; if (l->kind != LK_VAL) wb_add(&b, wu_starts(prop, "scroll-p") ? "auto" : "0px"); else if (l->pct) { wb_addint(&b, l->pct / 100); wb_addc(&b, '%'); } else { wb_addint(&b, l->px); wb_add(&b, "px"); } wu_copy(out, b.p ? b.p : "", max); wb_free(&b); }
        else if (wu_streq(prop, "scrollbar-width")) wu_copy(out, s->sin_barra ? "none" : s->barra_fina ? "thin" : "auto", max);
        else if (wu_streq(prop, "scroll-snap-type")) { wu_copy(out, !(s->snap_t & 3) ? "none" : (s->snap_t & 3) == 3 ? "both" : s->snap_t & 1 ? "x" : "y", max); if (s->snap_t & 4) wu_copy(out + wu_strlen(out), " mandatory", max - wu_strlen(out)); }
        else if (wu_streq(prop, "scroll-snap-align")) { static const char *A[] = { "none", "start", "center", "end" }; uint32_t k = wu_copy(out, A[s->snap_al >> 2 & 3], max); if ((s->snap_al & 3) != (s->snap_al >> 2 & 3)) { out[k++] = ' '; wu_copy(out + k, A[s->snap_al & 3], max - k); } }
        else if (wu_streq(prop, "scroll-behavior")) wu_copy(out, s->suave ? "smooth" : "auto", max);
        else return -1; }
    else if (wu_streq(prop, "text-align")) wu_copy(out, s->ta_kw < 9 ? TA[s->ta_kw] : "start", max);
    else if (wu_streq(prop, "z-index")) { if (s->z_index) { char t[16]; int k = wu_itoa(s->z_index, t); t[k] = 0; wu_copy(out, t, max); } else wu_copy(out, "auto", max); }
    else if (wu_streq(prop, "cursor")) wu_copy(out, s->pointer ? "pointer" : "auto", max);
    else if (wu_streq(prop, "box-sizing")) wu_copy(out, s->box_sizing ? "border-box" : "content-box", max);
    else if (wu_starts(prop, "text-decoration") || wu_streq(prop, "text-underline-offset") || wu_streq(prop, "caret-color")) {      /* SOMA_1112_SUBRAYADO */
        static const char *const E[5] = { "solid", "double", "dotted", "dashed", "wavy" }; const char *q = prop + 15; uint32_t k = 0; int todo = !*q; out[0] = 0;
        if (prop[0] == 'c') { fmt_color(s->caret_hay ? s->caret_c : s->color, out, max); return 0; }
        if (prop[5] == 'u') { if (s->dec_hay & 4) fmt_px(s->dec_off, out, max); else wu_copy(out, "auto", max); return 0; }
        if (todo || wu_streq(q, "-line")) { static const char *const L[3] = { "underline", "overline", "line-through" }; static const uint8_t B[3] = { 1, 4, 2 }; for (int i = 0; i < 3; i++) if (s->text_decor & B[i]) { if (k) k += wu_copy(out + k, " ", max - k); k += wu_copy(out + k, L[i], max - k); } if (!k) k = wu_copy(out, "none", max); }
        if ((todo && (s->dec_hay & 2)) || wu_streq(q, "-thickness")) { if (todo) k += wu_copy(out + k, " ", max - k); if (s->dec_hay & 2) fmt_px(s->dec_g, out + k, max - k); else wu_copy(out + k, "auto", max - k); k = wu_strlen(out); }
        if ((todo && s->dec_st) || wu_streq(q, "-style")) { if (todo) k += wu_copy(out + k, " ", max - k); k += wu_copy(out + k, E[s->dec_st], max - k); }
        if ((todo && (s->dec_hay & 1)) || wu_streq(q, "-color")) { if (todo) k += wu_copy(out + k, " ", max - k); fmt_color(s->dec_hay & 1 ? s->dec_c : s->color, out + k, max - k); }
        if (!out[0]) return -1; }
    else if (wu_streq(prop, "line-height")) { if (s->lh_mode == 0) wu_copy(out, "normal", max); else fmt_px(wc_line_px(s), out, max); }
    else if (wu_startsi(prop, "margin-")) { int i = wu_streq(prop + 7, "top") ? 0 : wu_streq(prop + 7, "right") ? 1 : wu_streq(prop + 7, "bottom") ? 2 : 3; fmt_px(lado1019(n, s, 0, i), out, max); }
    else if (wu_startsi(prop, "padding-")) { int i = wu_streq(prop + 8, "top") ? 0 : wu_streq(prop + 8, "right") ? 1 : wu_streq(prop + 8, "bottom") ? 2 : 3; fmt_px(lado1019(n, s, 1, i), out, max); }
    else if (wu_startsi(prop, "border-") && wu_find(prop, "-width")) { int i = wu_startsi(prop + 7, "top") ? 0 : wu_startsi(prop + 7, "right") ? 1 : wu_startsi(prop + 7, "bottom") ? 2 : 3; fmt_px(s->border_style[i] ? s->border_w[i] : 0, out, max); }
    else return host_computed188(p, n, s, prop, out, max);
    return 0;
}

/* ------------------------------------------------------------ servicios para el motor JS */
static void host_log(void *ud, int level, const char *msg) { (void)ud; wlog(level, msg); }
static void host_dirty(void *ud, int what) { struct wpage *p = (struct wpage *)ud; if (what == 1) p->need_style = 1; else if (what == 2 && !p->need_style) p->need_style = 2; }
static void same_doc_nav(struct wpage *p, const char *url, int replace);
static void host_navigate(void *ud, const char *url, int mode)
{
    struct wpage *p = (struct wpage *)ud;
    if (mode == 2 || mode == 3) {                       /* pushState / replaceState */
        if (!wp_state_url_ok(p, url)) { wlog(1, "bloqueado: pushState/replaceState hacia otro origen"); return; }   /* SOMA_191 */
        wu_copy(p->url, url, sizeof p->url); if (p->doc) wu_copy(p->doc->base, url, sizeof p->doc->base);
        if (mode == 3 && p->hpos >= 0 && p->hpos < p->hn) wu_copy(p->hist[p->hpos].url, url, sizeof p->hist[0].url);
        else if (mode == 2) {
            if (p->hpos >= 0) p->hn = p->hpos + 1;
            if (p->hn >= WP_HIST) { memmove(&p->hist[0], &p->hist[1], sizeof p->hist[0] * (WP_HIST - 1)); p->hn = WP_HIST - 1; }
            wu_copy(p->hist[p->hn].url, url, sizeof p->hist[0].url); wu_copy(p->hist[p->hn].title, p->title, sizeof p->hist[0].title); p->hist[p->hn].scroll_y = 0; p->hpos = p->hn; p->hn++;
        }
        return;
    }
    if (mode == 0 || mode == 1) {
        const char *a = p->url, *b = url; uint32_t la = 0, lb = 0; while (a[la] && a[la] != '#') la++; while (b[lb] && b[lb] != '#') lb++;
        if (la == lb && wu_strneq(a, b, la) && wu_strchr(url, '#') && p->doc) { same_doc_nav(p, url, mode == 1); return; }
    }
    queue_nav(p, url, mode == 4 ? 4 : mode);
}
static int host_fetch(void *ud, const char *method, const char *url, const char *body, uint32_t blen, const char *rct, int with_cred, int *status, char **out, uint32_t *outlen, char *ctype, uint32_t ctmax)
{
    struct wpage *p = (struct wpage *)ud; struct wn_resp rs;
    /* SOMA_390_NAVEGADOR_ORIGEN: a otro origen, con Origin, sin cookies si no se piden y sin la cache (la respuesta guardada no
     * tiene las cabeceras CORS); y la pagina solo ve la respuesta si el servidor lo permite */
    char o_doc[160], o_dst[160]; wn_url_origin(p->url, o_doc, sizeof o_doc); wn_url_origin(url, o_dst, sizeof o_dst);
    int cross = (wu_startsi(p->url, "http://") || wu_startsi(p->url, "https://")) && !web_mismo_origen(o_doc, o_dst) && !wu_startsi(url, "data:");
    int rc;
    if (with_cred == 2) cross = 0;                                       /* SOMA_1008: importScripts: un script, como los de <script src> */
    if (!cross) rc = load_sub(p, url, method, body, blen, rct, 1, WP_MAX_FETCH, 15000, &rs);   /* SOMA_191: fetch/XHR de la pagina */
    else if (wp_url_is_local(url)) { memset(&rs, 0, sizeof rs); rc = -12; }
    else rc = load_res_c(p, url, method, body, blen, rct, 1, WP_MAX_FETCH, 15000, &rs, with_cred ? WPF_CRED : WPF_CORS);
    if (rc != 0) { wn_free(&rs); return -1; }
    if (cross) {
        char o_fin[160]; wn_url_origin(rs.final_url[0] ? rs.final_url : url, o_fin, sizeof o_fin);
        if (!web_mismo_origen(o_doc, o_fin) && !web_cors_permite(o_doc, rs.acao, rs.acac, with_cred)) {
            wlog(1, "bloqueado: fetch/XHR a otro sitio sin permiso del servidor (Access-Control-Allow-Origin)");
            wn_free(&rs); return -1;
        }
    }
    if (rs.corte) { wlog(1, rs.corte == WN_CORTE_TAMANO ? "fetch/XHR: respuesta demasiado grande, se da como error de red" : "fetch/XHR: respuesta incompleta, se da como error de red"); wn_free(&rs); return -1; }   /* SOMA_842 */
    *status = rs.status; *out = rs.body; *outlen = rs.len; rs.body = 0; wu_copy(ctype, rs.ctype, ctmax);
    return 0;
}
static void foco_orig(struct wpage *p, const char *v) { const char *q = v ? wd_cad(p->doc, v, wu_strlen(v)) : 0; wd_cad_tira(p->doc, p->focus_orig); p->focus_orig = q; }   /* SOMA_980: una copia: lo del campo cambia y se devuelve */
#include "web_red.inc"   /* SOMA_960_FETCH */
static void host_submit(void *ud, struct wnode *form) { form_submit((struct wpage *)ud, form, 0); }
static void activate_node(struct wpage *p, struct wnode *n, int x, int y);
static void clic_en(struct wpage *p, struct wnode *n); static void campo_cambia(struct wpage *p);
static int host_clic(void *ud, struct wnode *n, int fase);
static void host_activate(void *ud, struct wnode *n) { activate_node((struct wpage *)ud, n, 0, 0); }
static void blur_focus(struct wpage *p);
static void host_focus(void *ud, struct wnode *n)
{
    struct wpage *p = (struct wpage *)ud; if (n && !p->con_raton) n->f2 |= F2_FOCO_V;   /* SOMA_972: el foco que pone el script se ve */
    p->focus = n; foco_orig(p, n ? (n->value ? n->value : wd_attr(n, "value")) : 0);
    if (p->lay) p->lay->focus = n;
}
static int url_blocked(const char *u);
static void dyn_script_run(struct wpage *p, struct wnode *s);
#ifndef SOMA_WEB_ASYNC_DYN_SCRIPTS
#define SOMA_WEB_ASYNC_DYN_SCRIPTS 1
#endif
/* SOMA_152C: un <script src> insertado por JS (asi cargan Google Tag Manager, la publicidad, la analitica y muchos
 * "cargadores") ya no se descarga y ejecuta DENTRO del appendChild del script que lo inserto: se encola y se ejecuta
 * despues, por turnos, como hacen los navegadores (los scripts dinamicos son async por defecto). Ademas pasan por la
 * misma lista de bloqueo de rastreadores que los del HTML, que antes se saltaban. */
static int es_modulo(const struct wnode *s) { const char *t = wd_attr(s, "type"); return t && wu_strieq(t, "module"); }
static void run_module(struct wpage *p, struct wnode *s, const char *url, const char *src, uint32_t len); static int js_modules_on(struct wpage *p);
static void mod_llama(struct wpage *p, struct wnode *s, const char *fn, const char *url, const char *src, uint32_t len, const char *cola);
static void host_load_script(void *ud, struct wnode *s)
{
    struct wpage *p = (struct wpage *)ud; const char *src = wd_attr(s, "src"); if ((!src && !es_modulo(s) && s->tag != WT_LINK) || !p->js) return;
#if SOMA_WEB_ASYNC_DYN_SCRIPTS
    if (p->dynq_n < (int)(sizeof p->dynq / sizeof p->dynq[0])) {
        p->dynq[(p->dynq_h + p->dynq_n) % (int)(sizeof p->dynq / sizeof p->dynq[0])] = s; p->dynq_n++;
        return;
    }
#endif
    dyn_script_run(p, s);                                   /* cola llena (o desactivado): como antes */
}
/* SOMA_152D: async = 1 -> la descarga puede ir al hilo de E/S; devuelve 0 si hay que volver mas tarde, 1 si termino */
/* SOMA_999: <link rel=modulepreload> y los <script type=module> que aun no tocan: se van pidiendo ya */
static void mod_pre(struct wpage *p, struct wnode *s)
{
    int sc = s->tag == WT_SCRIPT; const char *h = wd_attr(s, sc ? "src" : "href"); char u[WN_URL_MAX]; if (!h || !*h || !js_modules_on(p)) return;
    abs_url(p, h, u, sizeof u); if (!url_blocked(u)) mod_llama(p, 0, "__modPre", u, 0, 0, sc ? ",1" : 0);
}
static int dyn_script_step(struct wpage *p, struct wnode *s, int async);
static void dyn_script_run(struct wpage *p, struct wnode *s) { (void)dyn_script_step(p, s, 0); }
static int dyn_script_step(struct wpage *p, struct wnode *s, int async)
{
    const char *src = wd_attr(s, "src"); if (!p->js || wjs_halted(p->js)) return 1;
    if (s->tag == WT_LINK) { mod_pre(p, s); return 1; }                  /* SOMA_999 */
    if (!src || !*src) {                                                 /* SOMA_993: modulo en linea */
        if (!es_modulo(s)) return 1;
        struct wb mb = {0}; wd_text_content(s, &mb); static int nm; char mu[WN_URL_MAX + 32]; uint32_t k = wu_copy(mu, p->url, sizeof mu - 24); wu_copy(mu + k, "#modulo-din-", 14); k = wu_strlen(mu); k += (uint32_t)wu_itoa(++nm, mu + k); mu[k] = 0;
        if (mb.len) mod_llama(p, s, "__modDin", mu, mb.p, mb.len, 0);
        wb_free(&mb); return 1;                                          /* sin aviso load: es solo de los que vienen de fuera */
    }
    char u[WN_URL_MAX]; abs_url(p, src, u, sizeof u); struct wn_resp rs; int ok = 0, lrc = 0;
#if SOMA_WEB_PERF_LOG
    uint64_t t0 = now_ms();
#endif
    if (url_blocked(u)) {
#if SOMA_WEB_PERF_LOG
        { char m[96]; wu_copy(m, u, sizeof m); kprint("[web152] script bloqueado "); kprint(m); kprint("\n"); }
#endif
        wjs_dispatch(p->js, s, "error", 0, 0, 0, 0, 0); return 1;
    }
    if (es_modulo(s) && js_modules_on(p)) { mod_llama(p, s, "__modDin", u, 0, 0, ",undefined,document.currentScript"); return 1; }   /* SOMA_999 */
    int af = async ? script_fetch152(p, s, u, &rs, &lrc) : -1;
    if (af == 0) return 0;
    if (af < 0) lrc = load_sub(p, u, 0, 0, 0, 0, 0, WP_MAX_SCRIPT, 12000, &rs);   /* SOMA_191 */
    if (lrc == 0 && rs.body && rs.status >= 200 && rs.status < 300 && !script_cortado(&rs, u)) {
        to_utf8(p, &rs, 0); if (es_modulo(s)) run_module(p, s, u, rs.body, rs.len); else { if (p->doc) p->doc->sin_escribir = 1; wjs_set_script(p->js, s); wjs_eval(p->js, rs.body, rs.len, u); wjs_set_script(p->js, 0); if (p->doc) p->doc->sin_escribir = 0; } ok = 1;
    }
    wn_free(&rs);
    wjs_dispatch(p->js, s, ok ? "load" : "error", 0, 0, 0, 0, 0);
#if SOMA_WEB_PERF_LOG
    { uint32_t ms = (uint32_t)(now_ms() - t0); if (ms >= 20) { char m[96]; wu_copy(m, u, sizeof m); kprint("[web152] script dinamico "); kprint_dec(ms); kprint("ms "); kprint(m); kprint("\n"); } }
#endif
    return 1;
}
/* ejecuta scripts dinamicos pendientes hasta agotar budget_ms.
 * 0 = cola vacia, 1 = queda trabajo listo (se acabo el turno), 2 = esperando la red (el hilo web queda libre) */
static int dyn_scripts_pump(struct wpage *p, uint32_t budget_ms)
{
    uint64_t t0 = now_ms(); int cap = (int)(sizeof p->dynq / sizeof p->dynq[0]);
#if defined(SOMA_DL)
    wdl_pump();
#endif
    while (p->dynq_n > 0 && !p->stop && !p->nav_pending) {
        if (now_ms() - t0 >= budget_ms) return 1;
        int cual = 0;
#if defined(SOMA_DL)
        /* SOMA_993: los primeros de la cola bajan a la vez (antes, de uno en uno) y se ejecuta el que llegue; los de async = false, en su orden */
        int orden = 0, baja = 0; cual = -1;
        for (int i = 0; i < p->dynq_n && i < 16; i++) {
            struct wnode *q = p->dynq[(p->dynq_h + i) % cap]; const char *sr = wd_attr(q, "src"); int suelto = wd_attr(q, "async") || (q->f2 & F2_DIN); struct dlimg *j = dl_find_script(p, q);
            int listo = !sr || !*sr || es_modulo(q) || (j && j->done);
            if (!j && !listo) {
                char u[WN_URL_MAX]; abs_url(p, sr, u, sizeof u);
                if (url_blocked(u) || (!wu_startsi(u, "http://") && !wu_startsi(u, "https://"))) listo = 1;
                else if (baja < WDL_RES - 1 && (dl_free_slots() > 1 || (!baja && dl_free_slots())) && dl_submit_script(p, q, u)) baja++;
            } else if (j && !j->done) baja++;
            if (listo && cual < 0 && (suelto || !orden)) cual = i;
            if (!suelto) orden = 1;
        }
        if (cual < 0) { if (baja) return 2; if (dl_free_slots() < WDL_RES) return 2; cual = 0; }
#endif
        struct wnode *s = p->dynq[(p->dynq_h + cual) % cap];
        p->in_script = 1; int done = dyn_script_step(p, s, 1); p->in_script = 0;
        if (!done) return 2;
        for (int i = 0, ya = 0; i < p->dynq_n; i++) { int k = (p->dynq_h + i) % cap; if (ya) p->dynq[(k + cap - 1) % cap] = p->dynq[k]; else if (p->dynq[k] == s) ya = 1; }
        p->dynq_n--;
    }
    return p->dynq_n > 0;
}
static void host_history(void *ud, int delta) { struct wpage *p = (struct wpage *)ud; p->nav_delta = delta; p->nav_mode = 5; p->nav_pending = 1; }
static int host_ventana(void *ud, int op, uint32_t id, const char *a, uint32_t an, const char *b, char **out); static int host_oculta(void *ud); static int pag_reparte(struct wpage *p); static void pag_storage(struct wpage *p, const char *k, const char *antes, const char *v); static struct wpage *pag_abre(struct wpage *p, const char *url, const char *nombre, int suelta);
static void host_alert(void *ud, const char *msg) { struct wpage *p = (struct wpage *)ud; wu_copy(p->alert_msg, msg, sizeof p->alert_msg); p->alert_pending = 1; }
static void key_info(int key, const char *utf8, char *name, uint32_t max, int *kc);
#include "web_dialogo.inc"   /* SOMA_983_DIALOGOS */
static const char *host_get_cookie(void *ud, char *buf, uint32_t max) { struct wpage *p = (struct wpage *)ud; wn_cookie_header(p->url, buf, max, 1); return buf; }
static void host_set_cookie(void *ud, const char *c) { struct wpage *p = (struct wpage *)ud; wn_cookie_store_js(p->url, c); }
static const char *host_storage(void *ud, int local, const char *key, const char *val, int op)
{
    struct wpage *p = (struct wpage *)ud; char origin[160]; wn_url_origin(p->url, origin, sizeof origin);
    if (!local && !p->ss) { p->ss = (struct wp_store *)kmalloc(sizeof *p->ss); if (!p->ss) return 0; memset(p->ss, 0, sizeof *p->ss); }
    if (local && op >= 1 && op <= 3) {                                    /* SOMA_984: las otras pestanas de la misma web se enteran */
        const char *q = op == 3 ? 0 : store_op(&g_local, origin, key ? key : "", 0, 0); char *antes = q ? sdup(q) : 0;
        q = store_op(&g_local, origin, key ? key : "", val, op); if (op == 3 || !antes || op == 2 || !wu_streq(antes, val ? val : "")) pag_storage(p, op == 3 ? 0 : key, antes, op == 1 ? val : 0);
        if (antes) kfree(antes);
        return q;
    }
    return store_op(local ? &g_local : p->ss, origin, key ? key : "", val, op);
}
static void host_layout_rect(void *ud, struct wnode *n, int *x, int *y, int *w, int *h)
{
    struct wpage *p = (struct wpage *)ud; *x = *y = *w = *h = 0; ensure_layout(p);
    if (p->lay && !(n->type == WN_ELEM && n->st && n->st->display == D_CONTENTS)) wl_node_rect(p->lay, n, x, y, w, h);
}
static int host_svg(void *ud, struct wnode *n, int que, int64_t a, int64_t b, int64_t *r) { struct wpage *p = (struct wpage *)ud; if (que >= 20) { r[0] = smil_orden(p, n, que - 20, a); return 1; } ensure_layout(p); return p->lay ? wl_svg(p->lay, n, que, a, b, r) : 0; }   /* SOMA_979 */
static int host_caja(void *ud, struct wnode *n, struct wlcaja *c) { struct wpage *p = (struct wpage *)ud; ensure_layout(p); int r = p->lay && !(n->type == WN_ELEM && n->st && n->st->display == D_CONTENTS) ? wl_caja(p->lay, n, p->sx, p->sy, c) : 0; if (r && p->doc && n == p->doc->html && c->sh < p->lay->doc_h) c->sh = p->lay->doc_h;   /* SOMA_992: con html { height: 100% } decia medir la ventana */
    return r; }   /* SOMA_962_VISTA */
static int host_engancha(void *ud, struct wnode *n, int eje, int v, int dir) { struct wpage *p = (struct wpage *)ud; ensure_layout(p); if (dir == 9) { wl_rodando(n, eje, v); return v; } return p->lay ? wl_engancha(p->lay, n, eje, v, dir) : v; }      /* SOMA_1124 */
/* SOMA_1010_LETRAS: ver g_fuente y web_js_letras.js */
static int host_fuente(void *ud, int op, int i, const char *txt, const struct wcfont **o, const char **fam)
{
    struct wpage *p = (struct wpage *)ud; if (!p->css) return op == 2 ? -1 : 0;
    if (!op && !i && p->doc) ensure_layout(p);                                    /* las hojas que haya, al dia */
    int n, r = 1; struct wcfont *f = wc_fonts(p->css, &n);
    if (op == 2) { r = wc_fuente_pon(p->css, txt); return r; }
    if (i < 0 || i >= n) return 0;
    if (!op) { *o = &f[i]; return wc_fuente_vale(p->css, i, fam); }
    if (op == 1) {
        f[i].want = 1;
#if defined(SOMA_DL)
        if (!f[i].state && wu_strnieq(f[i].url, "data:", 5)) { fuente_puesta(f, n, i, fuente_datos(f[i].url, (f[i].w1 >= 600) | f[i].italic << 1)); p->recoloca = p->entera = 1; wc_inc_fuentes(p->css); if (!p->need_style) p->need_style = 2; }
#endif
    } else if (f[i].oculta != (txt != 0)) { f[i].oculta = txt != 0; p->recoloca = p->entera = 1; wc_inc_fuentes(p->css); if (!p->need_style) p->need_style = 2; }
    return r;
}
/* SOMA_1001_TIEMPOS: ver g_tiempo y web_js_tiempos.js */
static int host_medio(void *ud, int op, struct wnode *n, const int64_t *a, const char *txt, const uint8_t *d, uint32_t dn, int64_t *o, int max);   /* SOMA_1032: web_medios.inc */
static void medio_olvida(struct wpage *p);
static int host_tiempo(void *ud, int op, uint32_t i, int64_t *v, const char **tipo, const char **url)
{
    struct wpage *p = (struct wpage *)ud;
    if (op == 0) { v[0] = (int64_t)p->nav_tc; v[1] = (int64_t)p->nav_t1; v[2] = p->nav_n; v[3] = p->nav_h2; v[4] = p->nav_estado; return 1; }
    if (op == 2) { v[0] = (int64_t)p->t_pinta; return 1; }
    if (op == 3) { if ((int)i > p->tp_oye) p->tp_oye = (int)i; p->tp_n = ~wn_apuntes; return 1; }
    if (op == 4) { v[0] = (int64_t)p->load_t0; return 1; }
    const struct wn_apunte *a = wn_apunte_de(p, p->load_t0, &i); if (!a) return 0;
    v[0] = i; v[1] = (int64_t)a->t0; v[2] = (int64_t)a->tc; v[3] = (int64_t)a->t1; v[4] = a->n; v[5] = a->estado; v[6] = a->h2; *tipo = a->tipo; *url = a->url; return 1;
}
static struct wnode *host_bajo(void *ud, int x, int y)   /* SOMA_963 */
{
    struct wpage *p = (struct wpage *)ud; ensure_layout(p); if (p->lay) { p->lay->scroll_x = p->sx; p->lay->scroll_y = p->sy; }   /* SOMA_1023: lo fijo, donde esta tras desplazar y antes de pintar */
    struct wnode *n = p->lay ? wl_hit(p->lay, x + p->sx, y + p->sy, 0, 0) : 0;
    if (n && !n->box && n->name && wu_streq(n->name, "slot")) { struct wnode *r = n; while (r && !wd_is_shadow_root(r)) r = r->parent; if (r) n = r->parent; }   /* SOMA_1022_RANURAS: el texto metido en una ranura es, para elementFromPoint, del componente */
    return n;
}
#define CLIP_MAX_WEB (156u * 1024u)
/* SOMA_969_EDITAR: la seleccion y las medidas de texto que pide el script (web_js_sel.inc) */
static void caret_reset(struct wpage *p);
static int host_sel(void *ud, int op, struct wnode *a, uint32_t ao, struct wnode *b, uint32_t bo, int x, int y, int *out, int max, struct wnode **on)
{
    struct wpage *p = (struct wpage *)ud; if (op == 0 && p->lay && !p->need_style && !p->styles_pending) { wl_sel_del_dom(p->lay); caret_reset(p); return 0; }
    if (op == 0) return 0;                                              /* se pondra al maquetar */
    ensure_layout(p); if (!p->lay) return 0;
    if (op == 3) { uint32_t off = 0; *on = wl_punto(p->lay, x + p->sx, y + p->sy, a, &off); out[0] = (int)off; return *on != 0; }
    int n = op == 1 ? wl_rects(p->lay, a, ao, b, bo, out, max) : wl_cursor(p->lay, a, ao, out);
    for (int i = 0; i < n; i++) { out[i * 4] -= p->sx; out[i * 4 + 1] -= p->sy; }
    return n;
}
/* navigator.clipboard.writeText y execCommand("copy"): solo si la persona acaba de tocar algo (5 s), como en los demas navegadores */
static int host_copia(void *ud, const char *t, uint32_t n)
{
    struct wpage *p = (struct wpage *)ud; if (!p->t_gesto || now_ms() - p->t_gesto > 5000 || n > CLIP_MAX_WEB) return 0;
    char *c = (char *)kmalloc(n + 1); if (!c) return 0;
    memcpy(c, t, n); c[n] = 0; if (p->copia) kfree(p->copia);
    p->copia = c; p->copia_seq++; return 1;
}
static void host_captura(void *ud, struct wnode *n);
static void host_cuadro(void *ud, int que) { struct wpage *p = (struct wpage *)ud; if (que == 1) p->cd_pedido = 1; else p->cd_mira = que == 2; }
static int host_medios(void *ud, const char *q) { struct wpage *p = (struct wpage *)ud; return wc_media(q, wu_strlen(q), LVW(p), LVH(p)); }
/* la ventana que se ve, en puntos de pantalla. Lo que ven los scripts con zoom o con la pagina ampliada: jh_ventana, en web_medida.inc (SOMA_1338) */
static void host_viewport(void *ud, int *w, int *h, int *sx, int *sy) { struct wpage *p = (struct wpage *)ud; *w = p->vw; *h = p->vh; *sx = p->sx; *sy = p->sy; }
/* SOMA_346_NAVEGADOR_RENDER: load/error de las imagenes. Antes no se disparaban nunca: ni en las de la pagina (las webs que las tienen
 * transparentes hasta su onload, o que las marcan "cargada" ahi, no las mostraban) ni en las de new Image() (deteccion de WebP de EWWW
 * en WordPress, precargas, galerias). */
static struct wp_img *img_of_node(struct wpage *p, struct wnode *n, int add)
{
    if (n->tag == WT_IMG) elige_img(p, n);
    const char *src = wl_img_src(n); if (!src || !*src) src = wd_attr(n, "src");
    if (!src || !*src) return 0;
    char u[WN_URL_MAX]; abs_url(p, src, u, sizeof u); uint32_t h = wu_hash(u, wu_strlen(u));
    struct wp_img *e = img_find(p, u, h);
    if (!e && add && !ext_unsupported(u)) { e = img_add(p, u, h); if (e) { e->state = 1; p->img_pending++; } }
    return e;
}
static void host_img_src(void *ud, struct wnode *n)
{
    struct wpage *p = (struct wpage *)ud; if (n->flags & WNF_INDOC) p->img_ev_done = -1;      /* SOMA_1039: la misma direccion otra vez: otro load */
    for (int i = 0; i < p->njsimg; i++) if (p->jsimg[i] == n) return;
    if (p->njsimg == (int)(sizeof p->jsimg / sizeof p->jsimg[0])) { memmove(p->jsimg, p->jsimg + 1, sizeof p->jsimg - sizeof p->jsimg[0]); p->njsimg--; }   /* llena: sale la mas antigua */
    p->jsimg[p->njsimg++] = n;
}
/* SOMA_1039: las <img> ocultas (display: none hasta que llegan, precargas, pases de fotos) y las de lejos se cargan si alguien las espera; antes su load
 * no llegaba nunca: el reproductor de Dailymotion se quedaba debajo de su portada, y las galerias que esperan a todas sus fotos, invisibles */
static void host_img_mira(void *ud, struct wnode *n) { struct wpage *p = (struct wpage *)ud; if (!(n->f2 & F2_MIRADA)) { n->f2 |= F2_MIRADA; p->img_ev_done = -1; } }
static struct wp_img *img_mirada(struct wpage *p, struct wnode *n)
{
    if (!(n->f2 & F2_MIRADA) && !wd_attr(n, "onload") && !wd_attr(n, "onerror")) return 0;
    const char *l = wd_attr(n, "loading"); if (l && wu_strieq(l, "lazy")) return 0;
    struct wp_img *e = img_of_node(p, n, 1); if (e && e->state == 1 && !e->js_want) { e->js_want = 2; p->img_scan_key = 0; }
    return e;
}
static int host_img_info(void *ud, struct wnode *n, int *w, int *h)
{
    struct wpage *p = (struct wpage *)ud; *w = *h = 0; if (n->tag == WT_IMG) elige_img(p, n);
    const char *src = wl_img_src(n); if (!src || !*src) src = wd_attr(n, "src");
    if (!src || !*src) return 0;
    struct wp_img *e = img_of_node(p, n, 0);
    if (n->tag == WT_IMG && (!e || e->state == 1)) host_img_mira(ud, n);
    if (!e) return 1;                                            /* aun no se ha pedido: cargando */
    if (e->state == 2) { *w = e->w; *h = e->h; if (n->idens > 0 && n->tag == WT_IMG) { *w = (int)(((int64_t)*w * 1000 + n->idens / 2) / n->idens); *h = (int)(((int64_t)*h * 1000 + n->idens / 2) / n->idens); } return 2; }
    return e->state == 3 ? 3 : 1;
}
/* dispara load/error en las <img> cuya imagen ya llego (o fallo); 1 si disparo alguno */
static int img_events(struct wpage *p, uint64_t now)
{
    if (!p->js || !p->doc || p->in_script || p->lay_busy) return 0;
    int fired = 0;
    for (int i = 0; i < p->njsimg; ) {                            /* las del JS (tambien las que no estan en la pagina) */
        struct wnode *n = p->jsimg[i];
        struct wp_img *e = (n->flags & WNF_IMGEV) ? 0 : img_of_node(p, n, 1);
        if (e && !(n->flags & WNF_INDOC)) e->js_want = 1;
        if (!e || (n->flags & WNF_INDOC)) { if (!e || e->state == 2 || e->state == 3 || (n->flags & WNF_IMGEV)) { memmove(p->jsimg + i, p->jsimg + i + 1, (size_t)(p->njsimg - i - 1) * sizeof p->jsimg[0]); p->njsimg--; continue; } }
        if (e->state == 2 || e->state == 3) {
            n->flags |= WNF_IMGEV; wjs_dispatch(p->js, n, e->state == 2 ? "load" : "error", 0, 0, 0, 0, 0); fired = 1;
            memmove(p->jsimg + i, p->jsimg + i + 1, (size_t)(p->njsimg - i - 1) * sizeof p->jsimg[0]); p->njsimg--; continue;
        }
        i++;
    }
    int done = 0; for (int i = 0; i < p->nimg; i++) if (p->imgs[i].state == 2 || p->imgs[i].state == 3) done++;
    if ((done != p->img_ev_done || p->gen != p->img_ev_gen) && now - p->img_ev_t >= 100) {   /* las de la pagina, como mucho 10 veces por segundo */
        p->img_ev_done = done; p->img_ev_gen = p->gen; p->img_ev_t = now;
        for (struct wnode *n = p->doc->root; n; n = wd_walk_next(n, 0)) {
            if (n->type != WN_ELEM || n->tag != WT_IMG || (n->flags & WNF_IMGEV)) continue;
            if (!wd_attr(n, "src") && !wd_attr(n, "srcset") && !(n->parent && n->parent->tag == WT_PICTURE)) continue;      /* SOMA_1330: la foto de un data-src, que la pagina aun no ha pedido: se adelanta, pero sin avisar */
            struct wp_img *e = img_of_node(p, n, 0); if (!e || e->state == 1) e = img_mirada(p, n);
            if (e && (e->state == 2 || e->state == 3)) { n->flags |= WNF_IMGEV; if (e->js_want == 2) e->js_want = 0;
                wjs_dispatch(p->js, n, e->state == 2 ? "load" : "error", 0, 0, 0, 0, 0); fired = 1; }
        }
    }
    /* SOMA_858_CHATGPT: el load de las hojas de estilo <link rel=stylesheet>, cuando ya se pidieron (sel 7). No se disparaba nunca: los
     * cargadores de CSS por trozos (webpack/rspack: mini-css) esperan ese load para seguir, y ChatGPT no llegaba a pintar nada */
    if (p->gen != p->link_ev_gen || (p->link_ev_pend && now - p->link_ev_t >= 250)) {   /* (la hoja se pide en otra pasada: se vuelve a mirar) */
        p->link_ev_gen = p->gen; p->link_ev_t = now; p->link_ev_pend = 0;
        for (struct wnode *n = p->doc->root; n; n = wd_walk_next(n, 0)) {
            if (n->type != WN_ELEM || (n->tag != WT_LINK && n->tag != WT_STYLE) || (n->flags & WNF_IMGEV)) continue;
            /* SOMA_1005: tambien <style>, y los avisos de lo que la pagina pide por adelantado (preload, prefetch): hay quien espera su load */
            if (n->tag == WT_LINK && wd_attr(n, "href") && !css_deferida348(n)) { const char *re = wd_attr(n, "rel"); if (rel_has(re, "preload") || rel_has(re, "prefetch") || rel_has(re, "modulepreload")) { n->flags |= WNF_IMGEV; wjs_dispatch(p->js, n, "load", 0, 0, 0, 0, 0); fired = 1; continue; } }
            if (n->sel != 7) { if (rel_has(wd_attr(n, "rel"), "stylesheet") && n->parent) p->link_ev_pend = 1; continue; }
            n->flags |= WNF_IMGEV; wjs_dispatch(p->js, n, n->tag == WT_LINK && (n->f2 & F2_FALLA) ? "error" : "load", 0, 0, 0, 0, 0); fired = 1;
        }
    }
    return fired;
}
static void host_scroll_to(void *ud, int x, int y) { struct wpage *p = (struct wpage *)ud; p->sx = x < 0 ? 0 : x; p->sy = y < 0 ? 0 : y; ensure_layout(p);
    if (p->lay) { int m = p->lay->doc_h - p->vh, mx = p->lay->doc_w - p->vw; if (m < 0) m = 0; if (mx < 0) mx = 0; if (p->sy > m) p->sy = m; if (p->sx > mx) p->sx = mx; } }   /* SOMA_962: no mas alla del final */

#include "web_medida.inc"      /* SOMA_1338_MEDIDAS: lo que ven los scripts, en pixeles de la pagina */
static void host_init(struct wpage *p)
{
    struct wjs_host *h = &p->host; memset(h, 0, sizeof *h);
    h->ud = p; h->log = host_log; h->dirty = host_dirty; h->navigate = host_navigate; h->fetch = host_fetch; h->submit = host_submit; h->activate = host_activate; h->clic = host_clic;
    h->focus = host_focus; h->load_script = host_load_script; h->history = host_history; h->alert = host_alert; h->dialogo = host_dialogo; h->ventana = host_ventana; h->oculta = host_oculta; h->get_cookie = host_get_cookie; h->set_cookie = host_set_cookie;
    h->storage = host_storage; h->layout_rect = jh_rect; h->viewport = jh_ventana; h->scroll_to = jh_desplaza; h->computed = jh_estilo; h->vista = jh_vista;
    h->img_src = host_img_src; h->img_info = host_img_info; h->img_mira = host_img_mira;   /* SOMA_346 */
    h->url = p->url; h->ua = WEB_NOMBRE;      /* SOMA_1324: a la pagina, siempre el nuestro */ h->red = host_red; h->caja = jh_caja; h->engancha = host_engancha; h->tiempo = host_tiempo; h->fuente = host_fuente; h->medio = host_medio; h->svg = jh_svg; h->cuadro = host_cuadro; h->medios = host_medios; h->bajo = jh_bajo; h->sel = jh_sel; h->copia = host_copia; h->captura = host_captura; h->anima = host_anima; h->animas = host_animas;
}

/* ------------------------------------------------------------ documento */
static void marcos_fuera(struct wpage *p); static void marcos_protege(struct wpage *p); struct mtrae; static int marco_raton(struct wpage *p, int que, int px, int py, int boton, int mods, int nc, int *r); static struct wpage *marco_en(struct wpage *p, struct wpage *fijo, int px, int py, int *cx, int *cy); static struct wpage *marco_haz(struct wpage *p, struct wnode *n); static struct wpage *marco_raiz(struct wpage *p);   /* SOMA_991 (web_marcos.inc) */
static void reset_doc(struct wpage *p)
{
    marcos_fuera(p);
    struct wlay *l = p->lay; p->lay = 0;
    red_olvida(p); medio_olvida(p);                                     /* SOMA_960_FETCH, SOMA_1032_VIDEO */
    if (p->js) { wjs_free(p->js); p->js = 0; }
    if (l) wl_free(l);
    if (p->css) { { if (p->doc) p->doc->css_de = 0; wc_free(p->css); } p->css = 0; }
    an_olvida(p);
    if (p->doc) { sub_olvida(p->doc); wd_free(p->doc); p->doc = 0; }   /* SOMA_823_SUBIR: los archivos elegidos eran de ese documento */
    img_free_all(p); p->img_ok = p->img_fail = p->img_logged = 0; p->img_why[0] = 0;
    p->bar_n = 0; p->rat_en = p->rat_bajo = p->rat_cap = 0; p->rat_arr = p->rat_no = p->rat_hay = 0; p->rat_bot = 0; p->fdrag = 0; p->pide_archivo = 0;   /* SOMA_1024: el campo pulsado y el de elegir archivo eran del documento que se va (memoria ya libre) */
    p->destino = p->activo = 0; p->rango = 0; p->focus = p->hover = 0; p->dd_sel = 0; p->focus_orig = 0; p->hover_rules = 0; p->styles_pending = 0; p->need_style = 0; p->caret_on = 0; p->nav_at = 0; p->forced = 0;
    p->cd_pedido = p->cd_mira = 0; p->cd_sx = p->cd_sy = p->cd_vx = p->cd_vy = 0; p->cd_pin = wp_pinza_pc;               /* SOMA_962_VISTA */
    p->script_phase = 0; p->script_guard = 0; p->img_relayout_due = 0;   /* SOMA_152B */
    p->defer_ph347 = 0;                                                 /* SOMA_347_NAVEGADOR_DEFER */
    p->njsimg = 0; p->img_ev_done = 0; p->img_ev_gen = 0; p->img_ev_t = 0;   /* SOMA_346 */
    p->dynq_h = p->dynq_n = 0;                                          /* SOMA_152C */
    p->nhoja = 0;                                                       /* SOMA_986 */
    p->mod_de = 0; p->mod_async = p->mod_esp = p->mod_visto = 0; p->script_wait = 0; script_io_reset152();                           /* SOMA_152D */
}
static void check_meta_refresh(struct wpage *p)
{
    for (struct wnode *n = p->doc->head ? p->doc->head->first : 0; n; n = n->next) {
        if (n->type != WN_ELEM || n->tag != WT_META) continue;
        const char *he = wd_attr(n, "http-equiv"); if (!he || !wu_strieq(he, "refresh")) continue;
        const char *c = wd_attr(n, "content"); if (!c) continue;
        int secs = wu_atoi(c); const char *u = wu_findi(c, "url="); if (!u) continue; u += 4; if (*u == '\'' || *u == '"') u++;
        char ref[WN_URL_MAX]; uint32_t k = 0; while (*u && *u != '\'' && *u != '"' && k + 1 < sizeof ref) ref[k++] = *u++; ref[k] = 0;
        if (!ref[0]) continue;
        abs_url(p, ref, p->nav_url, sizeof p->nav_url); p->nav_mode = 1; p->nav_pending = 0; p->nav_at = now_ms() + (uint64_t)(secs < 0 ? 0 : secs > 10 ? 10 : secs) * 1000 + 50;
        return;
    }
}
static int build_document(struct wpage *p, const char *html, uint32_t len, const char *url)
{
    reset_doc(p);
    p->doc = wd_new(); if (!p->doc) return -1;
    p->doc_n++;                                                           /* SOMA_1334_PINZA: otro documento (la direccion puede ser la del anterior) */
    { size_t m = kheap_max_bytes() / 4; p->doc->ar.limit = !web_big_mem() ? (16u << 20) : m < (64u << 20) ? (64u << 20) : m > (768u << 20) ? (768u << 20) : (uint32_t)m; }   /* SOMA_188; SOMA_1004: eran 64 MiB fijos, y una web con mucho CSS los llenaba */
    wu_copy(p->doc->base, url, sizeof p->doc->base);
    wd_parse(p->doc, html, len);
    if (p->marco_de && p->doc->body) for (int i = 0; i < 2; i++) { const char *a = i ? "marginheight" : "marginwidth"; if (p->marco_marg[i][0] && !wd_attr(p->doc->body, a)) wd_set_attr(p->doc, p->doc->body, a, p->marco_marg[i]); }      /* SOMA_1124: <iframe marginwidth=0>, como Chrome */
    p->doc->raro = p->doc->dt != 1 && p->doc->dt != 3 && (wu_startsi(url, "http") || wu_startsi(url, "file:") || (p->marco_de && len > 16 && wu_strneq(html, "<!--soma-raro-->", 16))); p->doc->renglon = p->doc->raro || p->doc->dt == 3;      /* SOMA_1119: un srcdoc y las paginas de SOMA, siempre normales */
    wu_copy(p->doc->base, p->marco_de && wu_startsi(url, "about:") ? p->marco_base : url, sizeof p->doc->base);   /* SOMA_991: srcdoc: las direcciones son respecto a la de fuera */
    for (struct wnode *n = p->doc->head ? p->doc->head->first : 0; n; n = n->next) {          /* <base href> */
        if (n->type == WN_ELEM && n->tag == WT_BASE && wd_attr(n, "href")) { char b[WN_URL_MAX]; if (wn_url_resolve(url, wd_attr(n, "href"), b, sizeof b) == 0) wu_copy(p->doc->base, b, sizeof p->doc->base); break; }
    }
    p->css = wc_new(p->doc); if (!p->css) return -1;
    wc_letra(p->css, wu_startsi(url, "http") || wu_startsi(url, "file:") || wu_startsi(url, "about:") || wu_startsi(url, "blob:") || wu_startsi(url, "data:"));      /* SOMA_1324 */
    wc_vista(p->css, LVW(p), LVH(p));                                   /* SOMA_962_VISTA */
    wc_add_sheet(p->css, web_ua_css, (uint32_t)(sizeof web_ua_css - 1), 0);
    (void)wf182_off();
    if (lay181_off()) wc_add_sheet(p->css, web_ua_css_legacy, (uint32_t)(sizeof web_ua_css_legacy - 1), 0);   /* SOMA_181 */
    p->doc->sheets = p->css;
    prep_dom(p, 0);
    update_title(p);
    check_meta_refresh(p);
    return 0;
}

/* ------------------------------------------------------------ scripts */
static const char *const BLOCKED[] = {
    "google-analytics.com", "googletagmanager.com", "doubleclick.net", "googlesyndication.com", "adservice.google", "facebook.net", "connect.facebook",
    "hotjar.com", "scorecardresearch.com", "quantserve.com", "taboola.com", "outbrain.com", "criteo.", "amazon-adsystem", "clarity.ms", "segment.com",
    "mixpanel.com", "newrelic.com", "nr-data.net", "sentry.io", "optimizely.com", "addthis.com", "sharethis.com", "chartbeat", "krxd.net", "demdex.net",
    "pubmatic.com", "rubiconproject.com", "adnxs.com", "googleadservices.com", "ads-twitter.com", "analytics.twitter", "px.ads.linkedin", "bat.bing.com",
    /* SOMA_344_SCRIPTS: publicidad y medicion habituales en la prensa espanola (no los gestores de consentimiento: sin ellos algunas
     * paginas se quedan tapadas por el aviso de cookies) */
    "googletagservices.com", "smartadserver.com", "adform.net", "teads.tv", "seedtag.com", "permutive.com", "omnitagjs", "cxense.com",
    "gemius.", "effectivemeasure", "moatads.com", "doubleverify.com", "adsafeprotected.com", "casalemedia.com", "openx.net",
    "indexww.com", "id5-sync.com", "liadm.com", "rlcdn.com", "bidswitch.net", "sharethrough.com", "33across.com", "gumgum.com",
    "onetag-sys.com", "smartclip.net", "richaudience.com", "sunmedia.tv", "sensic.net", "mrf.io", "adnami.io", "yieldlove",
    "pbstck.com", "prebid", "analytics.tiktok.com", "snap.licdn.com", "connect.facebook.net", 0
};
/* SOMA_152D: lista de bloqueo del usuario en /etc/bloqueo_web.txt (se relee al cargar cada pagina).
 * Una linea por dominio o trozo de URL; '#' comenta; "!dominio" permite algo que la lista interna bloquea.
 * Ejemplo:  sensic.net   mrf.io   hb.20m.es   !googletagmanager.com */
#define UBL_MAX 160
static char s_ubl_buf[8192]; static const char *s_ubl[UBL_MAX]; static int s_ubl_n;
static uint64_t s_bl_h[256]; static uint8_t s_bl_v[256];                 /* SOMA_1038: mientras carga una pagina se pregunta por las mismas direcciones en cada vuelta */
static void user_blocklist_load(void)
{
    s_ubl_n = 0; s_ubl_buf[0] = 0; memset(s_bl_h, 0, sizeof s_bl_h);
    char *d = 0; uint32_t n = 0;
    if (wp_fs_read("/etc/bloqueo_web.txt", &d, &n) != 0 || !d) return;
    if (n >= sizeof s_ubl_buf) n = sizeof s_ubl_buf - 1;
    memcpy(s_ubl_buf, d, n); s_ubl_buf[n] = 0; kfree(d);
    s_ubl_n = soma152_blocklist_parse(s_ubl_buf, s_ubl, UBL_MAX);
}
static int url_blocked(const char *u)
{
    uint64_t h = 1469598103934665603ull; for (const char *q = u; *q; q++) { h ^= (uint8_t)*q; h *= 1099511628211ull; }
    if (!h) h = 1;
    uint32_t k = (uint32_t)(h ^ h >> 32) & 255u; if (s_bl_h[k] == h) return s_bl_v[k];
    int v = soma152_blocklist_verdict(u, s_ubl, s_ubl_n);
    if (v < 0) { v = 0; for (int i = 0; BLOCKED[i] && !v; i++) if (wu_find(u, BLOCKED[i])) v = 1; }
    s_bl_h[k] = h; s_bl_v[k] = (uint8_t)v; return v;
}
static int under_template(const struct wnode *n) { for (n = n->parent; n; n = n->parent) if (n->type == WN_ELEM && n->tag == WT_TEMPLATE) return 1; return 0; }
/* SOMA_347_NAVEGADOR_DEFER: los <script defer src> y los modulos (sin async) se ejecutan tras analizar el documento,
 * con document.readyState == "interactive" y antes de DOMContentLoaded, como en Chrome y Safari. Antes iban en orden
 * de documento con readyState "loading": el patron "loading"!==document.readyState?r():addEventListener(...,r)
 * (20minutos) llamaba a r(Event) y fallaba con "querySelectorAll no es una funcion". */
static int script_deferred(const struct wnode *s, int mods)
{
    if (wd_attr(s, "async")) return 0;
    const char *ty = wd_attr(s, "type"), *src = wd_attr(s, "src");
    if (ty && wu_strieq(ty, "module")) return mods;
    return src && *src && wd_attr(s, "defer") != 0;
}
static struct wnode *next_script(struct wnode *root, int skip_defer)
{
    struct wnode *n = root;
    while (n) {
        if (n->type == WN_ELEM && n->tag == WT_SCRIPT && !n->sel && !under_template(n) && !(skip_defer && script_deferred(n, skip_defer == 1))) return n;
        if (n->first) { n = n->first; continue; }
        while (n && !n->next) n = n->parent;
        if (n) n = n->next;
    }
    return 0;
}
#if defined(__x86_64__) && !defined(WEB_HOST_TEST)
extern int bootinfo_disabled(const char *name);
static int bootinfo_disabled_188(const char *n) { return bootinfo_disabled(n); }
#elif defined(WEB_HOST_TEST)
extern int bootinfo_disabled(const char *name);
static int bootinfo_disabled_188(const char *n) { return bootinfo_disabled(n); }
#else
static int bootinfo_disabled_188(const char *n) { (void)n; return 0; }
#endif
/* SOMA_188: ejecuta un modulo ES por el registro del preludio (__modEvalSrc(url, fuente)): la fuente va como cadena JS */
static int js_modules_on(struct wpage *p) { (void)p; return !bootinfo_disabled_188("jsmodule"); }
static void cad_js(struct wb *b, const char *src, uint32_t len)          /* un texto como cadena de JavaScript */
{
    wb_addc(b, '"');
    for (uint32_t i = 0; i < len && !b->err; i++) {
        unsigned char c = (unsigned char)src[i];
        if (c == '"' || c == '\\') { wb_addc(b, '\\'); wb_addc(b, (char)c); }
        else if (c == '\n') wb_add(b, "\\n"); else if (c == '\r') wb_add(b, "\\r"); else if (c == '\t') wb_add(b, "\\t");
        else if (c < 32) { char h[8] = { '\\', 'x', "0123456789abcdef"[c >> 4], "0123456789abcdef"[c & 15], 0 }; wb_add(b, h); }
        else if (c == 0xE2 && i + 2 < len && (unsigned char)src[i + 1] == 0x80 && ((unsigned char)src[i + 2] == 0xA8 || (unsigned char)src[i + 2] == 0xA9)) { wb_add(b, (unsigned char)src[i + 2] == 0xA8 ? "\\u2028" : "\\u2029"); i += 2; }
        else wb_addc(b, (char)c);
    }
    wb_addc(b, '"');
}
/* llama a una funcion del registro de modulos con la direccion y, si hay, la fuente; cola: lo que va detras */
static void mod_llama(struct wpage *p, struct wnode *s, const char *fn, const char *url, const char *src, uint32_t len, const char *cola)
{
    struct wb b = {0}; wb_add(&b, fn); wb_addc(&b, '('); cad_js(&b, url, wu_strlen(url)); if (src) { wb_addc(&b, ','); cad_js(&b, src, len); } if (cola) wb_add(&b, cola); wb_add(&b, ");");
    if (!b.err && b.p) { wjs_set_script(p->js, s); wjs_eval(p->js, b.p, b.len, url); wjs_set_script(p->js, 0); }
    else wlog(2, "modulo ES demasiado grande");
    wb_free(&b);
}
static void run_module(struct wpage *p, struct wnode *s, const char *url, const char *src, uint32_t len) { (void)s; mod_llama(p, 0, "__modEvalSrc", url, src, len, 0); }
/* SOMA_999_MODULOS: 1 = ya ha llegado el modulo con todos los que importa. La primera vez los pide */
static int mod_listo(struct wpage *p, struct wnode *s, const char *url, const char *src, uint32_t len)
{
    if (p->mod_de != s) { p->mod_de = s; p->mod_t0 = now_ms(); mod_llama(p, 0, "__modPrep", url, src, len, 0); return 0; }
    if (now_ms() - p->mod_t0 > 30000) { p->mod_de = 0; return 1; }        /* lo que falte, se pide al ejecutar */
    struct wb b = {0}; wb_add(&b, "__modListo("); cad_js(&b, url, wu_strlen(url)); wb_addc(&b, ')'); char o[8]; o[0] = 0; (void)wjs_eval_str(p->js, b.p ? b.p : "1", o, sizeof o); wb_free(&b);
    if (o[0] != '1') return 0;
    p->mod_de = 0; return 1;
}
static int mod_vivos(struct wpage *p) { char o[8]; o[0] = 0; if (now_ms() - p->load_t0 > 30000) return 0; (void)wjs_eval_str(p->js, "__modVivos()", o, sizeof o); return o[0] && o[0] != '0'; }
static int has_module_syntax(const char *s, uint32_t n)
{
    for (uint32_t i = 0; i + 7 < n; i++) {
        if ((i == 0 || s[i - 1] == '\n' || s[i - 1] == ';' || s[i - 1] == '}') && (wu_strneq(s + i, "import ", 7) || wu_strneq(s + i, "import{", 7) || wu_strneq(s + i, "export ", 7))) return 1;
    }
    return 0;
}
/* SOMA_152B: ejecuta scripts del documento en orden hasta agotar budget_ms (0 = todos). Devuelve 1 si quedan.
 * Entre llamadas el hilo trabajador atiende clics, teclas y el repintado: la pagina ya maquetada se puede usar mientras
 * se descargan y ejecutan los scripts (antes la carga entera bloqueaba la pestana hasta el ultimo script). */
static int run_scripts_budget(struct wpage *p, uint32_t budget_ms)
{
    if (!p->js) return 0;
    uint64_t t_start = now_ms(); int more = 0;
    p->in_script = 1; p->mod_esp = 0;
    if (budget_ms && !p->mod_visto && js_modules_on(p)) { p->mod_visto = 1; int k = 0; for (struct wnode *n = p->doc->root; n && k < 600; n = wd_walk_next(n, 0)) if (n->type == WN_ELEM && ((n->tag == WT_LINK && rel_has(wd_attr(n, "rel"), "modulepreload")) || (n->tag == WT_SCRIPT && es_modulo(n) && wd_attr(n, "src")))) { mod_pre(p, n); k++; } }
    for (; p->script_guard < 400 && !p->stop; p->script_guard++) {
        if (budget_ms && now_ms() - t_start >= budget_ms) { more = 1; break; }
        if (p->doc->tras && p->doc->tras != p->script_wait && (p->doc->tras->sel || !(p->doc->tras->flags & WNF_INDOC))) wjs_escribe_fin(p->js, p->doc, p->doc->tras);      /* SOMA_1331: uno escrito que no ha llegado a correr (404, otro lenguaje) */
        struct wnode *s = p->script_wait ? p->script_wait : next_script(p->doc->root, p->defer_ph347 ? 0 : (js_modules_on(p) ? 1 : 2));
        if (!s && !p->defer_ph347) {   /* SOMA_347: fin del analisis: readyState "interactive" y luego los diferidos */
            p->defer_ph347 = 1; wjs_set_ready(p->js, "interactive");
            s = next_script(p->doc->root, 0);
        }
        if (!s) { p->doc->analiza = 0; if (budget_ms && p->mod_async && mod_vivos(p)) { p->mod_esp = 1; more = 1; } else p->mod_async = 0; break; }      /* SOMA_999: los async tambien retrasan el final de la carga */
        p->doc->analiza = p->defer_ph347 ? 0 : s;                          /* SOMA_1124: hasta aqui ha llegado el analizador */
        int resumed = p->script_wait != 0; p->script_wait = 0;
#if SOMA_WEB_PERF_LOG
        uint64_t ts0 = now_ms(); const char *slog = wd_attr(s, "src");
#endif
        s->sel = 1; (void)resumed;
        if (wjs_halted(p->js)) break;
        const char *ty = wd_attr(s, "type"); int module = 0;
        int mods = js_modules_on(p);
        if (ty && *ty && wu_strieq(ty, "importmap") && mods) { struct wb im = {0}; wd_text_content(s, &im); if (im.p) { struct wb c = {0}; wb_add(&c, "__setImportMap("); wb_add(&c, "\""); for (uint32_t i = 0; i < im.len; i++) { char ch = im.p[i]; if (ch == '"' || ch == '\\') wb_addc(&c, '\\'); if (ch == '\n' || ch == '\r') { wb_add(&c, "\\n"); continue; } wb_addc(&c, ch); } wb_add(&c, "\");"); if (c.p) wjs_eval(p->js, c.p, c.len, "importmap"); wb_free(&c); } wb_free(&im); continue; }   /* SOMA_188 */
        if (mods && wd_attr(s, "nomodule")) continue;   /* SOMA_188: con modulos, los scripts nomodule (version antigua) no se ejecutan, como en Chrome */
        if (ty && *ty) {
            if (wu_strieq(ty, "module")) module = 1;
            else if (!(wu_strieq(ty, "text/javascript") || wu_strieq(ty, "application/javascript") || wu_strieq(ty, "application/x-javascript") || wu_strieq(ty, "text/ecmascript") || wu_strieq(ty, "application/ecmascript") || wu_strieq(ty, "text/jscript"))) continue;
        }
        const char *src = wd_attr(s, "src");
        if (module && src == 0 && wd_attr(s, "nomodule")) module = 0;
        if (src && *src) {
            if (!resumed && now_ms() - p->load_t0 > WP_LOAD_BUDGET_MS) { wlog(1, "script omitido: presupuesto de carga agotado"); continue; }
            char u[WN_URL_MAX]; abs_url(p, src, u, sizeof u);
            if (url_blocked(u)) continue;
#if SOMA_WEB_ASYNC_DYN_SCRIPTS
            /* SOMA_1330: <script async src>: cuando llegue, sin parar a los de detras (antes iba en su sitio, como uno corriente: la publicidad y las estadisticas retrasaban la pagina, y corrian antes que lo que
             * el documento prepara para ellas unos renglones mas abajo: googletag en tiempo.com) */
            if (budget_ms && !module && wd_attr(s, "async") && p->dynq_n < (int)(sizeof p->dynq / sizeof p->dynq[0])) { host_load_script(p, s); continue; }
#endif
            if (module && mods && budget_ms) {                           /* SOMA_999: cuando este todo lo que importa */
                if (wd_attr(s, "async")) { p->mod_async = 1; mod_llama(p, s, "__modDin", u, 0, 0, ",undefined,document.currentScript"); continue; }      /* cada uno cuando llegue, sin parar a los demas */
                p->phase = WP_SCRIPT; if (!mod_listo(p, s, u, 0, 0)) { p->script_wait = s; more = 1; break; }
                set_status(p, WPS_BUSY, "Ejecutando modulos..."); char o[8]; o[0] = 0; mod_llama(p, 0, "__modEvalSrc", u, 0, 0, 0); struct wb q = {0}; wb_add(&q, "__modEsta("); cad_js(&q, u, wu_strlen(u)); wb_addc(&q, ')'); (void)wjs_eval_str(p->js, q.p ? q.p : "1", o, sizeof o); wb_free(&q);
                wjs_dispatch(p->js, s, o[0] == '1' ? "load" : "error", 0, 0, 0, 0, 0); continue;
            }
            struct wn_resp rs; int lrc = 0; set_status(p, WPS_BUSY, "Descargando script..."); p->phase = WP_SCRIPT;
            /* SOMA_152D: si se puede, la descarga va al hilo de E/S y este turno termina; se retoma al llegar */
            int af = budget_ms ? script_fetch152(p, s, u, &rs, &lrc) : -1;
            if (af == 0) { p->script_wait = s; more = 1; break; }
            if (af < 0) lrc = load_sub(p, u, 0, 0, 0, 0, 0, WP_MAX_SCRIPT, 12000, &rs);   /* SOMA_191 */
            if (lrc == 0 && rs.body && rs.status >= 200 && rs.status < 300 && !script_cortado(&rs, u)) {
                to_utf8(p, &rs, 0);
                if (module && mods) { set_status(p, WPS_BUSY, "Ejecutando modulos..."); run_module(p, s, u, rs.body, rs.len); wjs_dispatch(p->js, s, "load", 0, 0, 0, 0, 0); wn_free(&rs); continue; }   /* SOMA_188 */
                if (module && has_module_syntax(rs.body, rs.len)) { wn_free(&rs); wjs_dispatch(p->js, s, "error", 0, 0, 0, 0, 0); continue; }
                set_status(p, WPS_BUSY, "Ejecutando scripts..."); wjs_set_script(p->js, s); wjs_eval(p->js, rs.body, rs.len, u); wjs_set_script(p->js, 0); if (p->doc) wjs_escribe_fin(p->js, p->doc, s);      /* SOMA_1331 */
                wjs_dispatch(p->js, s, "load", 0, 0, 0, 0, 0);
            } else wjs_dispatch(p->js, s, "error", 0, 0, 0, 0, 0);
            wn_free(&rs);
        } else {
            if (module && mods) {   /* SOMA_188: modulo en linea */
                struct wb mb = {0}; wd_text_content(s, &mb); char mu[WN_URL_MAX + 32]; static int seq; uint32_t k = wu_copy(mu, p->url, sizeof mu - 24); wu_copy(mu + k, "#modulo-", sizeof mu - k); k += 8; if (p->mod_de != s) p->mod_n = ++seq; k += (uint32_t)wu_itoa(p->mod_n, mu + k); mu[k] = 0;
                if (mb.len && budget_ms && !mod_listo(p, s, mu, mb.p, mb.len)) { wb_free(&mb); p->script_wait = s; more = 1; break; }      /* SOMA_999 */
                if (mb.len) run_module(p, s, mu, mb.p, mb.len);
                wb_free(&mb); continue;
            }
            if (module) continue;
            struct wb b = {0}; wd_text_content(s, &b);
            if (b.len && !(b.len > 20 && has_module_syntax(b.p, b.len) && module)) { wjs_set_script(p->js, s); wjs_eval(p->js, b.p, b.len, p->url[0] ? p->url : "script"); wjs_set_script(p->js, 0); if (p->doc) wjs_escribe_fin(p->js, p->doc, s); }
            wb_free(&b);
        }
#if SOMA_WEB_PERF_LOG
        { uint32_t ms = (uint32_t)(now_ms() - ts0);
          if (ms >= 20) { kprint("[web152] script "); kprint_dec(ms); kprint("ms "); if (slog) { char u[96]; wu_copy(u, slog, sizeof u); kprint(u); } else kprint("(en linea)"); kprint("\n"); } }
#endif
    }
    p->in_script = 0; if (!more && p->doc) p->doc->analiza = 0;
    return more;
}
static void run_scripts(struct wpage *p) { while (run_scripts_budget(p, 0)) { } }
static void start_js(struct wpage *p)
{
    if (p->sin_js) return;                                               /* SOMA_991: <iframe sandbox> sin allow-scripts */
    if (p->doc->nodes > 90000) { wlog(1, "documento muy grande: JavaScript desactivado"); return; }
    p->js = wjs_new(p->doc, &p->host);
    if (!p->js) { wlog(2, "no se pudo crear el motor JavaScript (memoria)"); return; }
    wjs_set_url(p->js, p->url);
    /* SOMA_1122: window, document, location y top no se pueden cambiar ni borrar (LegacyUnforgeable): `var window = {...}` en un script suelto dejaba la pagina sin
     * window.document ni window.addEventListener (metromadrid.es). window y document, como dato y no como funcion: se leen a todas horas. Aqui y no con lo demas: un worker no los tiene */
    static const char CIERRA[] = "(function(g){['window','document','top','location'].forEach(function(k){var d=Object.getOwnPropertyDescriptor(g,k);if(!d||!d.configurable)return;d.configurable=false;d.enumerable=true;"
        "if(d.get){if(k!='location')d.set=undefined}else if(k=='location')return;else d.writable=false;Object.defineProperty(g,k,d)})})(this)";
    (void)wjs_eval(p->js, CIERRA, sizeof CIERRA - 1, "soma");
}
static void fire_load(struct wpage *p)
{
    if (!p->js) return;
    struct wnode *b = p->doc->body; const char *ol = b ? wd_attr(b, "onload") : 0;
    if (ol && *ol) { struct wb c = {0}; wb_add(&c, "if(!window.onload)window.onload=function(event){"); wb_add(&c, ol); wb_add(&c, "\n};"); wjs_eval(p->js, c.p, c.len, "onload"); wb_free(&c); }
    wjs_fire_load(p->js, 2);
}
/* SOMA_1001: el load espera a las imagenes a la vista, a los scripts metidos por otros y a los marcos, como en los navegadores (10 s como mucho) */
#define CARGA_MAX 10000
static int carga_falta(struct wpage *p, uint64_t now)
{
    if (p->stop || now >= p->carga_lim) return 0;
#if defined(SOMA_DL)
    if (p->img_pending - p->img_waiting > 0 || p->dynq_n > 0 || p->styles_pending || dl_busy(p)) return 1;
#endif
    return 0;
}
static void carga_mira(struct wpage *p, uint64_t now)
{
    if (!p->carga_lim || carga_falta(p, now)) return;
    p->carga_lim = 0; fire_load(p); if (p->dead || p->nav_pending || !p->doc) return;
    if (p->need_style || p->styles_pending) relayout(p, css_listas(p));
}

/* ------------------------------------------------------------ paginas generadas */
static void page_error(struct wb *o, const char *title, const char *msg, const char *url, const char *hint)
{
    wb_add(o, "<!DOCTYPE html><html><head><meta charset=\"utf-8\"><title>"); html_escape(o, title, wu_strlen(title));
    wb_add(o, "</title><style>body{font-family:sans-serif;margin:48px;color:#333;background:#fafafa}h1{color:#b03a2e;font-size:26px}code{background:#e8e8e8;padding:2px 6px}p{font-size:15px;line-height:1.5}</style></head><body><h1>");
    html_escape(o, title, wu_strlen(title)); wb_add(o, "</h1><p>"); html_escape(o, msg, wu_strlen(msg)); wb_add(o, "</p><p><code>"); html_escape(o, url, wu_strlen(url)); wb_add(o, "</code></p>");
    if (hint && *hint) { wb_add(o, "<p>"); html_escape(o, hint, wu_strlen(hint)); wb_add(o, "</p>"); }
    wb_add(o, "</body></html>");
}
enum { K_HTML = 1, K_TEXT, K_IMAGE, K_BIN, K_SVG };
static void baja_pon(struct wpage *p, char *d, uint32_t n, const char *url, const char *nom, const char *ct);
static int kind_of(const char *ct, const char *b, uint32_t n)
{
    if (wu_findi(ct, "svg")) return K_IMAGE;                      /* SOMA_180: los SVG se muestran como imagen */
    if (wu_findi(ct, "html")) return K_HTML;
    if (wu_startsi(ct, "image/")) return K_IMAGE;
    if (wu_startsi(ct, "text/") || wu_findi(ct, "json") || wu_findi(ct, "javascript") || wu_findi(ct, "xml") || wu_findi(ct, "css")) return K_TEXT;
    if (n >= 12 && ((!memcmp(b, "RIFF", 4) && !memcmp(b + 8, "WEBP", 4)) || wi_is_svg((const uint8_t *)b, n))) return K_IMAGE;   /* SOMA_180 */
    if (n >= 8 && (!memcmp(b, "\x89PNG", 4) || !memcmp(b, "GIF8", 4) || ((uint8_t)b[0] == 0xFF && (uint8_t)b[1] == 0xD8) || (b[0] == 'B' && b[1] == 'M'))) return K_IMAGE;
    uint32_t i = 0; while (i < n && wu_isspace(b[i])) i++;
    if (i < n && b[i] == '<') return K_HTML;
    for (uint32_t k = 0; k < (n < 512 ? n : 512); k++) if (b[k] == 0) return K_BIN;
    return ct[0] == 0 || wu_findi(ct, "text") ? K_HTML : K_TEXT;
}

/* ------------------------------------------------------------ navegacion */
static void pon_destino(struct wpage *p, struct wnode *t)               /* SOMA_972: :target */
{
    if (p->destino == t) return;
    if (p->destino) p->destino->f2 &= (uint16_t)~F2_DESTINO;
    p->destino = t; if (t) t->f2 |= F2_DESTINO;
    p->need_style = 1;
}
static void anchor_scroll(struct wpage *p, const char *frag)
{
    if (!p->doc || !p->lay) return;
    if (!frag || !*frag) pon_destino(p, 0);
    if (!frag || !*frag) { p->sy = 0; return; }
    char id[200]; uint32_t k = 0;
    for (const char *s = frag; *s && k + 1 < sizeof id; s++) { if (*s == '%' && wu_ishex(s[1]) && wu_ishex(s[2])) { id[k++] = (char)(wu_hexval(s[1]) * 16 + wu_hexval(s[2])); s += 2; } else id[k++] = *s; }
    id[k] = 0;
    struct wnode *t = wd_by_id(p->doc->root, id);
    if (!t) { for (struct wnode *n = p->doc->root; n; ) { if (n->type == WN_ELEM && n->tag == WT_A && wd_attr(n, "name") && wu_streq(wd_attr(n, "name"), id)) { t = n; break; } if (n->first) { n = n->first; continue; } while (n && !n->next) n = n->parent; if (n) n = n->next; } }
    pon_destino(p, t); if (!t) { if (wu_strieq(id, "top")) p->sy = 0; return; }
    ensure_layout(p);
    int x, y, w, h; if (wl_node_rect(p->lay, t, &x, &y, &w, &h)) { const struct wstyle *hs = p->doc->html ? p->doc->html->st : 0; if (t->st && t->st->snap_mt.kind == LK_VAL) y -= t->st->snap_mt.px; if (hs && hs->snap_pt.kind == LK_VAL) y -= hs->snap_pt.px + hs->snap_pt.pct * p->vh / 10000; p->sy = y > 0 ? y : 0; }   /* SOMA_988: scroll-margin-top y scroll-padding-top; sin hueco propio, como en Chrome */
}
static void hist_push(struct wpage *p, const char *url)
{
    if (p->hpos >= 0 && p->hpos < p->hn) p->hn = p->hpos + 1; else p->hn = 0;
    if (p->hn >= WP_HIST) { memmove(&p->hist[0], &p->hist[1], sizeof p->hist[0] * (WP_HIST - 1)); p->hn = WP_HIST - 1; }
    struct wp_hist *h = &p->hist[p->hn]; wu_copy(h->url, url, sizeof h->url); h->scroll_y = 0; h->title[0] = 0; p->hpos = p->hn; p->hn++;
}
static void same_doc_nav(struct wpage *p, const char *url, int replace)
{
    if (p->hpos >= 0 && p->hpos < p->hn) p->hist[p->hpos].scroll_y = p->sy;
    char old[WN_URL_MAX]; wu_copy(old, p->url, sizeof old);
    wu_copy(p->url, url, sizeof p->url);
    if (replace && p->hpos >= 0 && p->hpos < p->hn) wu_copy(p->hist[p->hpos].url, url, sizeof p->hist[0].url); else hist_push(p, url);
    if (p->js) wjs_set_url(p->js, p->url);
    ensure_layout(p);
    const char *h = wu_strchr(url, '#'); anchor_scroll(p, h ? h + 1 : "");
    if (p->js && !wu_streq(old, url)) {   /* SOMA_188: antes se evaluaban 52 de 57 caracteres (error de sintaxis) y sin oldURL/newURL */
        struct wb b = {0}; wb_add(&b, "window.dispatchEvent(new HashChangeEvent('hashchange',{oldURL:'");
        for (const char *c = old; *c; c++) { if (*c == '\'' || *c == '\\') wb_addc(&b, '\\'); if ((unsigned char)*c >= 32) wb_addc(&b, *c); }
        wb_add(&b, "',newURL:'");
        for (const char *c = url; *c; c++) { if (*c == '\'' || *c == '\\') wb_addc(&b, '\\'); if ((unsigned char)*c >= 32) wb_addc(&b, *c); }
        wb_add(&b, "'}));");
        if (b.p) wjs_eval(p->js, b.p, b.len, "hashchange");
        wb_free(&b);
    }
}

#ifndef SOMA_WEB_SCRIPTS_TICK
#define SOMA_WEB_SCRIPTS_TICK 1                               /* SOMA_152B: 0 = todos los scripts dentro de la carga, como antes */
#endif
/* estado final de la carga (antes al final de nav_core) */
static void load_done_status(struct wpage *p, int http_status, int err)
{
    if (http_status >= 400) { char m[64] = "HTTP "; wu_itoa(http_status, m + 5); set_status(p, WPS_ERR, m); }
    else if (!err) { char m[64] = "Listo ("; uint32_t ms = (uint32_t)(now_ms() - p->load_t0); int k = 7; k += wu_itoa(ms / 1000, m + k); m[k++] = '.'; m[k++] = (char)('0' + (ms % 1000) / 100); m[k++] = ' '; m[k++] = 's'; m[k++] = ')'; m[k] = 0; set_status(p, WPS_OK, m); }
    p->progress = 100; p->phase = p->img_pending > 0 ? WP_IMAGES : WP_IDLE;
}
/* tras el ultimo script: maquetar si el DOM cambio, eventos de carga y otra maquetacion si estos tocaron algo */
/* SOMA_188: cursor de texto visible y reloj de parpadeo reiniciado (al hacer clic, escribir o mover el cursor), como los navegadores */
static void caret_reset(struct wpage *p) { p->caret_on = 1; p->caret_t = now_ms(); if (p->lay) p->lay->caret_on = 1; }
static void set_focus(struct wpage *p, struct wnode *n);
static int is_text_ctl(const struct wnode *n);
/* SOMA_188: autofocus. Al terminar la carga, el primer elemento visible con autofocus recibe el foco (como en Chrome):
 * en google.com se puede escribir en el cuadro de busqueda sin hacer clic. */
static void apply_autofocus(struct wpage *p)
{
    if (p->focus || !p->doc || !p->lay) return;
    for (struct wnode *n = p->doc->root; n; ) {
        if (n->type == WN_ELEM && wd_attr(n, "autofocus") && n->box && n->st && n->st->display != D_NONE && !n->st->visibility && !wd_attr(n, "disabled")) {
            set_focus(p, n); if (is_text_ctl(n)) { caret_reset(p); } return;
        }
        if (n->first) { n = n->first; continue; }
        while (n && !n->next) n = n->parent;
        if (n) n = n->next;
    }
}
static void scripts_finish(struct wpage *p)
{
    /* SOMA_152_WEB_FLUIDO: antes se maquetaba la pagina entera dos veces mas aunque los scripts no hubieran tocado
     * nada. Solo se vuelve a maquetar si el DOM/estilos cambiaron (touch -> need_style) o faltan hojas por cargar. */
    if (p->stop == 0) { if (p->need_style || p->styles_pending) relayout(p, css_listas(p)); if (p->js) { wjs_fire_load(p->js, 1); p->carga_lim = web_now_ms() + CARGA_MAX; if (p->need_style || p->styles_pending) relayout(p, css_listas(p)); } }
    if (p->js && p->doc && !p->dead && !p->nav_pending) carga_mira(p, web_now_ms());
    p->forced = 0; if (p->need_style || p->styles_pending) relayout(p, css_listas(p));
    apply_autofocus(p); p->af_until = web_now_ms() + 10000; p->user_acted = 0;
    p->an_nueva = p->an_vivas = 1;   /* SOMA_964: las animaciones que ya habia avisan ahora de que empezaron */
    update_title(p);
}
/* SOMA_190: Google responde a las busquedas automaticas con una pagina "trafico inusual" (/sorry, HTTP 429) que pide un reCAPTCHA que este
 * navegador no puede resolver. Si el destino final es esa pagina, se repite la busqueda en DuckDuckGo (version HTML, sin JavaScript).
 * soma.websorry=off lo desactiva. Devuelve 1 y la URL alternativa en out; 0 si no aplica. */
static int sorry190_off(void)
{
#if defined(__x86_64__) && !defined(WEB_HOST_TEST)
    extern int bootinfo_disabled(const char *name);
    static int v = -1; if (v < 0) v = bootinfo_disabled("websorry") ? 1 : 0;
    return v;
#else
    return 0;
#endif
}
/* SOMA_289_VISOR: un PDF o un .tex no se dibuja como pagina: se crea una pagina "marcador" (titulo con WT_MARCA, web_tipo.h) y el
 * navegador abre encima su visor. Si el visor no estuviera, la pagina explica que es y deja el enlace. */
static void visor_html(struct wb *o, int tipo, const char *url)
{
    char nom[160], tit[200]; wt_nombre(url, nom, sizeof nom); wt_marca(tit, sizeof tit, tipo, nom);
    wb_add(o, "<!DOCTYPE html><html><head><meta charset=\"utf-8\"><title>"); html_escape(o, tit, wu_strlen(tit));
    wb_add(o, "</title></head><body style=\"margin:0;background:#20262f;color:#e5eaf2;font-family:sans-serif\"><div style=\"margin:80px auto;max-width:520px;"
              "background:#111827;border-radius:14px;padding:28px 32px\"><h2 style=\"margin:0 0 10px 0\">");
    wb_add(o, tipo == WT_PDF ? "Documento PDF" : "Documento LaTeX");
    wb_add(o, "</h2><p style=\"color:#8592a8\">"); html_escape(o, nom, wu_strlen(nom));
    wb_add(o, "</p><p>Se abre en el visor de documentos del navegador.</p><p><a style=\"color:#38bdf8\" href=\""); html_escape(o, url, wu_strlen(url));
    wb_add(o, "\">"); html_escape(o, url, wu_strlen(url)); wb_add(o, "</a></p></div></body></html>");
}
static int visor_page(struct wpage *p, const char *url, int tipo, int flags)
{
    struct wb h = {0}; visor_html(&h, tipo, url);
    int r = h.p ? build_document(p, h.p, h.len, url) : -1; wb_free(&h);
    if (r != 0) return -1;
    wu_copy(p->url, url, sizeof p->url);
    if (!(flags & WPN_NOHIST)) { if ((flags & (WPN_REPLACE | WPN_RELOAD)) && p->hpos >= 0 && p->hpos < p->hn) wu_copy(p->hist[p->hpos].url, url, sizeof p->hist[0].url); else hist_push(p, url); }
    p->sx = 0; p->sy = 0;
    relayout(p, 0); update_title(p);
    set_status(p, WPS_OK, tipo == WT_PDF ? "Documento PDF" : "Documento LaTeX"); p->progress = 100; p->phase = WP_IDLE;
    return 0;
}
/* SOMA_992: "https://react.dev" es "https://react.dev/" (y el nombre, en minusculas): sin la barra, location.pathname no casaba con lo que mandaba el
 * servidor y los sitios hechos con React rehacian la pagina entera */
static void url_barra(char *u, uint32_t max)
{
    int k = wu_startsi(u, "https://") ? 8 : wu_startsi(u, "http://") ? 7 : 0; if (!k) return;
    for (int i = 0; i < k; i++) u[i] = (char)wu_lower(u[i]);
    while (u[k] && u[k] != '/' && u[k] != '?' && u[k] != '#') { u[k] = (char)wu_lower(u[k]); k++; }
    uint32_t n = wu_strlen(u); if (u[k] == '/' || n + 2 > max) return;
    memmove(u + k + 1, u + k, n - (uint32_t)k + 1); u[k] = '/';
}
static void mtrae_deja(struct wpage *c);
static int nav_core(struct wpage *p, const char *url_in, int flags, const char *post, uint32_t plen, const char *pctype)
{
    char url[WN_URL_MAX]; int implicit = 0; norm_url(url_in, url, sizeof url, &implicit); url_barra(url, sizeof url);
    if (!url[0]) return -1;
    if (!wu_startsi(url, "about:")) { web_fault_point(1); web_fault_point(4); web_fault_point(5); }   /* SOMA_198: solo pruebas (panic web N) */
    if (wu_startsi(url, "about:fallo")) {                          /* SOMA_198: aviso tras cerrar una pagina que hizo fallar al motor */
        struct wb h = {0};
        wb_add(&h, "<!DOCTYPE html><html><head><meta charset=\"utf-8\"><title>La pagina se ha cerrado</title></head><body style=\"font:15px sans-serif;margin:40px\">"
                   "<h2>La pagina se ha cerrado</h2><p>La pagina que estabas viendo ha provocado un fallo en el motor del navegador. "
                   "Se ha cerrado solo esa pagina: SOMA sigue funcionando y puedes seguir navegando.</p>"
                   "<p>Si vuelve a pasar con el mismo sitio, es un error del navegador con ese sitio.</p><p style=\"color:#888;font:13px monospace\">Detalle: ");
        wb_add(&h, web_fault_text()[0] ? web_fault_text() : "sin fallos registrados");
        wb_add(&h, "</p></body></html>");
        int r = h.p ? build_document(p, h.p, h.len, "about:fallo") : -1; wb_free(&h);
        if (r != 0) return -1;
        wu_copy(p->url, "about:fallo", sizeof p->url); relayout(p, 0);
        set_status(p, WPS_OK, "La pagina anterior se cerro por un fallo"); p->phase = WP_IDLE; return 0;
    }
    if (wu_startsi(url, "javascript:")) { char o[200]; wp_eval_js(p, url + 11, o, sizeof o); return 0; }
    if (url[0] == '#' || url[0] == '?') { char t[WN_URL_MAX]; abs_url(p, url, t, sizeof t); wu_copy(url, t, sizeof url); }
    if (wu_startsi(url, "about:log")) {   /* SOMA_187A */
        struct wb h = {0}; wb_add(&h, "<!DOCTYPE html><html><head><meta charset=\"utf-8\"><title>about:log</title></head><body style=\"font:14px monospace\"><h2>Registro del navegador</h2><p>Ultimos avisos y errores (el mas reciente abajo).</p><pre>");
        uint32_t cnt = s_wlog_n < WLOG_N ? s_wlog_n : WLOG_N, first = s_wlog_n - cnt;
        if (!cnt) wb_add(&h, "(vacio)\n");
        for (uint32_t k = 0; k < cnt; k++) {
            uint32_t i = (first + k) % WLOG_N; wb_add(&h, s_wlog_lv[i] >= 2 ? "[error] " : "[aviso] ");
            for (const char *c = s_wlog[i]; *c; c++) { if (*c == '<') wb_add(&h, "&lt;"); else if (*c == '&') wb_add(&h, "&amp;"); else wb_addc(&h, *c); }
            wb_addc(&h, '\n');
        }
        wb_add(&h, "</pre></body></html>");
        int r = h.p ? build_document(p, h.p, h.len, "about:log") : -1; wb_free(&h);
        if (r != 0) return -1;
        wu_copy(p->url, "about:log", sizeof p->url); relayout(p, 0);
        if (!(flags & WPN_NOHIST)) hist_push(p, p->url);
        set_status(p, WPS_OK, "Listo"); p->phase = WP_IDLE; return 0;
    }
    if (wu_startsi(url, "about:blank") || wu_streq(url, "about:")) {
        static const char blank[] = "<!DOCTYPE html><html><head><title>about:blank</title></head><body></body></html>";
        if (build_document(p, blank, sizeof blank - 1, "about:blank") != 0) return -1;
        wu_copy(p->url, "about:blank", sizeof p->url); relayout(p, 0);
        if (!(flags & WPN_NOHIST)) hist_push(p, p->url);
        set_status(p, WPS_OK, "Listo"); p->phase = WP_IDLE; return 0;
    }
    if (p->doc && !post && !(flags & WPN_RELOAD) && wu_strchr(url, '#')) {
        const char *a = p->url, *b = url; uint32_t la = 0, lb = 0; while (a[la] && a[la] != '#') la++; while (b[lb] && b[lb] != '#') lb++;
        if (la == lb && wu_strneq(a, b, la)) { same_doc_nav(p, url, (flags & WPN_REPLACE) != 0); return 0; }
    }
#if SOMA_WEB_ASYNC_IMAGES
    soma151_cancel(); /* invalidar resultados antes de liberar el documento anterior */
    soma151_generation++;
#endif
    if (!post && wu_startsi(url, "file:")) { int vt = wt_tipo_url(url); if (vt) { if (!(flags & WPN_NOHIST) && p->hpos >= 0 && p->hpos < p->hn) p->hist[p->hpos].scroll_y = p->sy; return visor_page(p, url, vt, flags); } }   /* SOMA_289_VISOR: un archivo local no se lee dos veces */
    if (!p->marco_de && p->trae) mtrae_deja(p);      /* SOMA_1332: se va a otro sitio */
    p->stop = 0; p->load_t0 = now_ms(); p->t_pinta = p->nav_t1 = p->nav_tc = 0; p->tp_oye = p->tp_p = 0; p->carga_lim = 0; p->nav_n = 0; wn_dueno = p; p->falta_i = 0; p->phase = WP_FETCH; p->progress = 5;
    user_blocklist_load();                                   /* SOMA_152D */
    if (!(flags & WPN_NOHIST) && p->hpos >= 0 && p->hpos < p->hn) p->hist[p->hpos].scroll_y = p->sy;
    int saved_scroll = (flags & WPN_NOHIST) && p->hpos >= 0 && p->hpos < p->hn ? p->hist[p->hpos].scroll_y : 0;
    set_status(p, WPS_BUSY, wu_startsi(url, "file:") ? "Leyendo archivo..." : "Conectando...");
#if defined(SOMA_PRECARGA)
    prec_empieza(p); if (!p->marco_de) wc_diag_vacia();
#endif
    struct wn_resp rs; int rc; if (p->traido) { rs = *p->traido; memset(p->traido, 0, sizeof *p->traido); rc = p->traido_rc; p->traido = 0; } else rc = load_res(p, url, post ? "POST" : 0, post, plen, pctype, 0, WP_MAX_HTML, 20000, &rs);   /* SOMA_991: lo de un marco ya viene bajado */
    if ((rc == -14 || rc == -7 || rc == -1) && !post && !rs.status && !p->stop && !p->marco_de) { wn_free(&rs); rc = load_res(p, url, 0, 0, 0, 0, 0, WP_MAX_HTML, 20000, &rs); }      /* SOMA_1124: cortada antes de contestar: otra vez (sepe.es, boe.es: una de cada tres) */
    if (rc != 0 && implicit && !post && wu_startsi(url, "https://") == 1) {          /* https implicito sin pasarela: se prueba http */
        char alt[WN_URL_MAX]; wu_copy(alt, "http://", sizeof alt); wu_copy(alt + 7, url + 8, sizeof alt - 7);
        wn_free(&rs); rc = load_res(p, alt, 0, 0, 0, 0, 0, WP_MAX_HTML, 20000, &rs); if (rc == 0) wu_copy(url, alt, sizeof url);
    }
    p->nav_t1 = now_ms(); p->nav_tc = rs.t_cab > p->load_t0 ? rs.t_cab : p->nav_t1; p->nav_n = rs.len; p->nav_h2 = rs.h2; p->nav_estado = rc ? 0 : rs.status;   /* SOMA_1001 */
    char final_url[WN_URL_MAX]; wu_copy(final_url, rs.final_url[0] ? rs.final_url : url, sizeof final_url); url_barra(final_url, sizeof final_url);
    if (!(flags & WPN_NOSORRY) && !post && rs.body) {                           /* SOMA_190: Google pide un reCAPTCHA: se busca en DuckDuckGo */
        char alt[WN_URL_MAX];
        if (!sorry190_off() && wu_google_sorry_alt(final_url, rs.status, alt, sizeof alt)) {
            wn_free(&rs);
            wlog(1, "Google pidio comprobar que eres una persona (trafico inusual): la busqueda se repite en DuckDuckGo");
            return nav_core(p, alt, flags | WPN_NOSORRY, 0, 0, 0);
        }
    }
    if (rc == 0 && rs.adjunto && rs.body && rs.status >= 200 && rs.status < 300) {        /* SOMA_1012: es para guardar: la pagina se queda como estaba */
        char *d = rs.corte || rs.len >= WP_MAX_ADJ ? 0 : rs.body; if (d) rs.body = 0;
        baja_pon(p, d, d ? rs.len : 0, final_url, rs.adj_nom, rs.ctype); wn_free(&rs); p->progress = 100; p->phase = WP_IDLE; return 0;
    }
    struct wb page = {0}; const char *html = 0; uint32_t hlen = 0; int seed_img = 0; int err = 0;
    {   /* SOMA_289_VISOR: un PDF o un .tex (por el tipo de contenido, la firma %PDF- o la extension si no es una pagina web) */
        int vt = post ? WT_NADA : wt_tipo_pagina(final_url, rs.ctype, (const uint8_t *)rs.body, rs.body ? rs.len : 0);
        if (vt) { wn_free(&rs); return visor_page(p, final_url, vt, flags); }
    }
    if (rc != 0 || !rs.body) {
        const char *hint = wu_startsi(url, "https://") && wn_https_directo() ? (wn_tls_last_error()[0] ? wn_tls_last_error() : "Conexion segura directa (TLS). Comprueba la red (WiFi o cable conectados y con direccion); algunos sitios antiguos solo admiten TLS 1.2.")   /* SOMA_849_RED_ACTUAL: en un equipo real no se habla de la pasarela de QEMU (antes solo con soma.tlsverificar=off) */ : wu_startsi(url, "https://") ? "Las paginas HTTPS pasan por la pasarela del equipo anfitrion (puerto 8096). ejecutar.py la arranca sola; si lanzas QEMU a mano, inicia antes tools/web_gateway.py." : "Comprueba la direccion y la conexion de red.";
        page_error(&page, "No se pudo cargar la pagina", rs.err[0] ? rs.err : "error de red", url, hint);
        html = page.p; hlen = page.len; err = 1; set_status(p, WPS_ERR, rs.err[0] ? rs.err : "Error de red"); wu_copy(final_url, url, sizeof final_url);
    } else {
        int kind = kind_of(rs.ctype, rs.body, rs.len);
        if (kind == K_HTML) {
            to_utf8(p, &rs, 1); html = rs.body; hlen = rs.len;
#if defined(SOMA_PRECARGA)
            if (hlen && rs.status < 400) { if (s_pmira && s_pmira->p == p) { s_pmira->pos = 0; s_pmira->cruda = 0; } prec_ojea(p, html, hlen, final_url); }   /* desde el principio: al pasarlo a UTF-8 puede haberse movido; lo ya pedido no se repite */
#endif
            if (hlen == 0 && rs.status >= 400) { page_error(&page, "Error HTTP", "El servidor no devolvio contenido.", url, 0); html = page.p; hlen = page.len; }
        } else if (kind == K_TEXT) {
            p->latina = 0; to_utf8(p, &rs, 0); wb_add(&page, "<!DOCTYPE html><html><head><meta charset=\"utf-8\"><title>"); const char *nm = final_url; const char *sl = nm; while (*sl) { if (*sl == '/') nm = sl + 1; sl++; } html_escape(&page, nm, wu_strlen(nm));
            wb_add(&page, "</title></head><body style=\"margin:8px\"><pre style=\"white-space:pre-wrap;font-family:monospace;font-size:13px\">"); html_escape(&page, rs.body, rs.len > (1u << 20) ? (1u << 20) : rs.len); wb_add(&page, "</pre></body></html>");
            html = page.p; hlen = page.len;
        } else if (kind == K_IMAGE) {
            if (rs.corte) seed_img = -1;                                  /* SOMA_1117: a medias no sirve: se pide como cualquier otra foto */
            wb_add(&page, "<!DOCTYPE html><html><head><title>"); html_escape(&page, final_url, wu_strlen(final_url)); wb_add(&page, "</title></head><body style=\"margin:0;background:#1c1c1c;text-align:center\"><img src=\""); html_escape(&page, final_url, wu_strlen(final_url)); wb_add(&page, "\" style=\"max-width:100%\"></body></html>");
            html = page.p; hlen = page.len; seed_img++;
        } else {
            page_error(&page, kind == K_SVG ? "Imagen SVG" : "Contenido no soportado", kind == K_SVG ? "Este navegador todavia no dibuja graficos SVG." : "El tipo de contenido no se puede mostrar en el navegador.", final_url, rs.ctype);
            html = page.p; hlen = page.len;
        }
        if (rs.status >= 400) { char m[64] = "HTTP "; wu_itoa(rs.status, m + 5); set_status(p, WPS_ERR, m); } else set_status(p, WPS_BUSY, "Procesando pagina...");
    }
    if (!html) { wn_free(&rs); wb_free(&page); return -1; }
    p->progress = 30;
#if SOMA_WEB_PERF_LOG
    uint64_t dbg_t1 = now_ms();
#endif
    if (build_document(p, html, hlen, final_url) != 0) { wn_free(&rs); wb_free(&page); set_status(p, WPS_ERR, "Sin memoria"); p->phase = WP_IDLE; return -1; }
    if (seed_img > 0) img_seed(p, final_url, rs.body, rs.len);
    int http_status = rs.status;
    wn_free(&rs); wb_free(&page);
    wu_copy(p->url, final_url, sizeof p->url);
    if (!(flags & WPN_NOHIST)) { if ((flags & (WPN_REPLACE | WPN_RELOAD)) && p->hpos >= 0 && p->hpos < p->hn) { wu_copy(p->hist[p->hpos].url, final_url, sizeof p->hist[0].url); } else hist_push(p, final_url); }
    p->sx = 0; p->sy = 0;
    /* estilos + primera maquetacion (se puede ver la pagina antes de ejecutar scripts) */
    p->phase = WP_RES; p->progress = 45; if (!err && http_status < 400) set_status(p, WPS_BUSY, "Cargando estilos...");
#if SOMA_WEB_PERF_LOG
    uint64_t dbg_t2 = now_ms();
#endif
    relayout(p, 1);
#if SOMA_WEB_PERF_LOG
    uint64_t dbg_t3 = now_ms();
#endif
    p->progress = 60;
    int scripts_later = 0;
    if (!err && !p->stop) {
        start_js(p);
#if SOMA_WEB_SCRIPTS_TICK
        if (p->js) { p->phase = WP_SCRIPT; set_status(p, WPS_BUSY, "Ejecutando scripts..."); p->script_phase = 1; p->script_guard = 0; scripts_later = 1; }
        else scripts_finish(p);
#else
        if (p->js) { p->phase = WP_SCRIPT; set_status(p, WPS_BUSY, "Ejecutando scripts..."); run_scripts(p); p->progress = 80; }
        scripts_finish(p);
#endif
    }
    update_title(p);
#if SOMA_WEB_PERF_LOG
    { uint64_t t4 = now_ms(); kprint("[web152] carga: red="); kprint_dec((uint32_t)(dbg_t1 - p->load_t0)); kprint(" html="); kprint_dec((uint32_t)(dbg_t2 - dbg_t1));
      kprint(" estilos+maquetacion="); kprint_dec((uint32_t)(dbg_t3 - dbg_t2)); kprint(" scripts+onload="); kprint_dec((uint32_t)(t4 - dbg_t3)); kprint(" visible_en="); kprint_dec((uint32_t)(t4 - p->load_t0)); kprint(" laydur="); kprint_dec(p->layout_dur); kprint("\n"); }
#endif
    if (saved_scroll) p->sy = saved_scroll;
    else { const char *h = wu_strchr(final_url, '#'); if (h && h[1]) anchor_scroll(p, h + 1); }
    if (p->lay) { int mx = p->lay->doc_h - p->vh; if (mx < 0) mx = 0; if (p->sy > mx) p->sy = mx; }
    p->script_status = http_status;
    if (scripts_later) { p->progress = 70; return 0; }           /* SOMA_152B: el resto lo hace wp_tick, por turnos */
    load_done_status(p, http_status, err);
    return err ? -1 : 0;
}
int wp_navigate(struct wpage *p, const char *url, int flags) { return nav_core(p, url, flags, 0, 0, 0); }
void wp_history_go(struct wpage *p, int delta)
{
    int t = p->hpos + delta; if (t < 0 || t >= p->hn) return;
    if (p->hpos >= 0 && p->hpos < p->hn) p->hist[p->hpos].scroll_y = p->sy;
    p->hpos = t; char u[WN_URL_MAX]; wu_copy(u, p->hist[t].url, sizeof u);
    nav_core(p, u, WPN_NOHIST, 0, 0, 0);
}
int wp_can_back(const struct wpage *p) { return p->hpos > 0; }
int wp_can_fwd(const struct wpage *p) { return p->hpos >= 0 && p->hpos + 1 < p->hn; }
static int marco_trae(struct wpage *c, const char *url, int modo); static int fondo_gira(struct wpage *p);
static void flush_nav(struct wpage *p)
{
    if (!p->nav_pending) return;
    p->nav_pending = 0; char u[WN_URL_MAX]; wu_copy(u, p->nav_url, sizeof u); int mode = p->nav_mode;
    if (p->marco_de && mode != 5 && mode != 6 && marco_trae(p, u, mode)) return;   /* SOMA_991 */
    if (!p->marco_de && p->oculta && mode != 5 && mode != 6 && marco_trae(p, u, mode == 1 ? WPN_REPLACE : mode == 4 ? WPN_RELOAD : 0)) return;      /* SOMA_1332: sin parar a la que se ve */
    if (mode == 5) { wp_history_go(p, p->nav_delta); return; }
    if (mode == 6) { char *post = p->nav_post; uint32_t pl = p->nav_plen; p->nav_post = 0; char ct[64]; wu_copy(ct, p->nav_ctype, sizeof ct); if (post) { nav_core(p, u, 0, post, pl, ct); kfree(post); } return; }
    nav_core(p, u, mode == 1 ? WPN_REPLACE : mode == 4 ? WPN_RELOAD : 0, 0, 0, 0);
}

#include "web_ventanas.inc"   /* SOMA_984_PESTANAS */
enum { RAT_MUEVE = 0, RAT_PULSA, RAT_SUELTA, RAT_RUEDA, RAT_FUERA, RAT_MENU };
int wp_raton(struct wpage *p, int que, int px, int py, int boton, int mods, int n_clics); static void set_focus(struct wpage *p, struct wnode *n); static int wp_tick0(struct wpage *p, uint64_t now);
#include "web_marcos.inc"   /* SOMA_991_MARCOS */
#include "web_completa.inc"   /* SOMA_1037_COMPLETA */
#include "web_medios.inc"   /* SOMA_1032_VIDEO */
#include "web_dibujos.inc"   /* SOMA_1119 */
static int gua_gira(void);      /* web_guarda.inc */
/* ------------------------------------------------------------ ciclo de vida */
/* base: el zoom de la pagina (Ctrl + y Ctrl -), en %; pinza: 100 a 500; (ax, ay): el punto de la ventana que se queda en su sitio */
/* SOMA_1338: lo desplazado dentro de cada caja se guarda en puntos de pantalla: va con el zoom, o la lista por la que se iba se queda en otro sitio */
static void rodado_zoom(struct wnode *r, int z, int antes)
{
    for (struct wnode *n = r; n;) {
        if (n->scx) n->scx = (int)((int64_t)n->scx * z / antes);
        if (n->scy) n->scy = (int)((int64_t)n->scy * z / antes);
        if (n->type == WN_ELEM && n->shadow) rodado_zoom(n->shadow, z, antes);
        if (n->first) { n = n->first; continue; }
        while (n && n != r && !n->next) n = n->parent;
        if (!n || n == r) break;
        n = n->next;
    }
}
void wp_ancla(struct wpage *p, int x, int y, uint32_t serie)
{
    p->anc_serie = serie ? serie : 1; p->anc_n = 0; p->anc_doc = p->doc_n; p->anc_x = p->sx + x; p->anc_y = p->sy + y; p->anc_pin = p->anc_pin0 = wp_pinza_pc; p->anc_ox = p->anc_oy = 0;
    if (!p->lay || p->lay_busy || !p->doc) return;
    p->lay->scroll_x = p->sx; p->lay->scroll_y = p->sy;
    const int px = p->anc_x, py = p->anc_y; int ox = 0, oy = 0, ow = 0, oh = 0; struct wnode *h = wl_hit(p->lay, px, py, 0, 0);
    for (; h && h != p->doc->root; h = h->parent) {                      /* el mas pequeno que tenga caja y contenga el punto */
        if (h->type != WN_ELEM || !h->box || !wl_node_rect(p->lay, h, &ox, &oy, &ow, &oh) || ow <= 0 || oh <= 0) continue;
        if (px >= ox && py >= oy && px < ox + ow && py < oy + oh) break;
    }
    if (!h || h == p->doc->root || wl_es_fijo(p->lay, h)) return;        /* lo fijo va con la ventana: no dice donde se esta en la pagina */
    /* si es grande (una columna entera, la lista de noticias), por dentro se recoloca a su manera: mejor el hijo que queda a esa altura, o el mas cercano por arriba o por abajo */
    for (int v = 0; v < 16 && oh > 160; v++) {
        struct wnode *m = 0; int dm = 1 << 30, mx = 0, my = 0, mw = 0, mh = 0;
        for (struct wnode *c = h->first; c; c = c->next) {
            int cx, cy, cw, ch; if (c->type != WN_ELEM || !c->box || !wl_node_rect(p->lay, c, &cx, &cy, &cw, &ch) || cw <= 0 || ch <= 0 || px < cx || px >= cx + cw) continue;
            const int d = py < cy ? cy - py : py >= cy + ch ? py - (cy + ch) + 1 : 0;
            if (d < dm && !wl_es_fijo(p->lay, c)) { dm = d; m = c; mx = cx; my = cy; mw = cw; mh = ch; }
        }
        if (!m || dm > 160) break;
        h = m; ox = mx; oy = my; ow = mw; oh = mh;
        if (dm) break;
    }
    const int qx = px < ox ? ox : px >= ox + ow ? ox + ow : px, qy = py < oy ? oy : py >= oy + oh ? oy + oh : py;      /* el punto de su caja mas cercano, y lo que falta hasta el de los dedos */
    p->anc_n = h; p->anc_fx = (int32_t)(((int64_t)(qx - ox) << 16) / ow); p->anc_fy = (int32_t)(((int64_t)(qy - oy) << 16) / oh); p->anc_ox = px - qx; p->anc_oy = py - qy;
}
uint32_t wp_ancla_donde(struct wpage *p, int *x, int *y)
{
    if (!p->anc_serie || p->anc_doc != p->doc_n) { p->anc_serie = 0; return 0; }
    struct wnode *h = p->anc_n; int ox, oy, ow, oh;
    if (h && p->lay && !p->lay_busy && (h->flags & WNF_INDOC) && h->type == WN_ELEM && h->box && wl_node_rect(p->lay, h, &ox, &oy, &ow, &oh) && ow > 0 && oh > 0 && p->anc_pin0 > 0) {
        p->anc_x = ox + (int)(((int64_t)p->anc_fx * ow) >> 16) + (int)((int64_t)p->anc_ox * wp_pinza_pc / p->anc_pin0);
        p->anc_y = oy + (int)(((int64_t)p->anc_fy * oh) >> 16) + (int)((int64_t)p->anc_oy * wp_pinza_pc / p->anc_pin0); p->anc_pin = wp_pinza_pc;
    } else if (p->anc_pin != wp_pinza_pc && p->anc_pin > 0) {            /* ya no esta: lo que saldria de multiplicar, desde donde se supo */
        p->anc_n = 0; p->anc_x = (int)((int64_t)p->anc_x * wp_pinza_pc / p->anc_pin); p->anc_y = (int)((int64_t)p->anc_y * wp_pinza_pc / p->anc_pin); p->anc_pin = wp_pinza_pc;
    }
    *x = p->anc_x; *y = p->anc_y; return p->anc_serie;
}
/* Tras ampliar, la pagina aun se mueve un poco sola (llegan las fotos a su tamano nuevo, se parte un renglon): durante un momento, lo que se cogio se mantiene donde lo dejaron los
 * dedos. Se deja en cuanto alguien desplaza la pagina (la persona o un script) */
static void ancla_sigue(struct wpage *p, uint64_t now)
{
    if (now > p->anc_hasta || p->sx != p->anc_sx || p->sy != p->anc_sy || !p->anc_serie) { p->anc_hasta = 0; return; }
    if (!p->lay || p->lay_busy) return;
    int ax, ay; if (!wp_ancla_donde(p, &ax, &ay) || !p->anc_n) return;
    int mx = p->lay->doc_w - p->vw, my = p->lay->doc_h - p->vh, sx = ax - p->anc_vx, sy = ay - p->anc_vy;
    sx = sx > mx ? mx : sx; sx = sx < 0 ? 0 : sx; sy = sy > my ? my : sy; sy = sy < 0 ? 0 : sy;
    if (sx != p->sx || sy != p->sy) { p->sx = sx; p->sy = sy; p->gen++; }
    p->anc_sx = p->sx; p->anc_sy = p->sy;
}
void wp_zoom(struct wpage *p, int base, int pinza, int modo, int x, int y)
{
    if (!base) base = s_zoom_base;
    if (!pinza) pinza = wp_pinza_pc;
    base = base < 30 ? 30 : base > 300 ? 300 : base; pinza = pinza < 100 ? 100 : pinza > 500 ? 500 : pinza;
    const int antes = wp_pinza_pc, z = (int)((int64_t)base * pinza / 100), igual = z == g_wc_zoom && pinza == antes;
    int64_t sx = modo == 1 ? x : ((int64_t)p->sx + x) * pinza / antes - x, sy = modo == 1 ? y : ((int64_t)p->sy + y) * pinza / antes - y;      /* modo 0: el punto (x, y) de la ventana no se mueve */
    if (!igual) {
        const int zv = g_wc_zoom;
        s_zoom_base = base; g_wc_zoom = z; wp_pinza_pc = pinza;
        for (int i = 0; i < PAG_N; i++) {
            struct wpage *q = s_pags[i]; if (!q) continue;
            q->need_style = 1; if (q->css) wc_vista(q->css, LVW(q), LVH(q));
            if (q->doc && q->doc->root && zv > 0) rodado_zoom(q->doc->root, z, zv);      /* SOMA_1338 */
            if (pinza == antes || q->marco_de) q->resized = 1;                   /* con Ctrl + la ventana mide otra cosa para la pagina, y se le dice; con los dedos, no */
            if (q != p && pinza != antes) { q->sx = (int)((int64_t)q->sx * pinza / antes); q->sy = (int)((int64_t)q->sy * pinza / antes); }      /* las que no se ven: en el mismo sitio de su pagina cuando se vuelvan a ver */
        }
        if (pinza == antes && modo != 1 && modo != 4) return;             /* solo el zoom de la pagina: se recoloca en la vuelta siguiente, como siempre */
        if (pinza != antes && p->doc && p->css && !p->lay_busy) {
            int lx = p->sx, ly = p->sy; if (p->lay && p->lay->fijo_on) { p->lay->scroll_x = p->sx; p->lay->scroll_y = p->sy; wl_vent_col(p->lay, &lx, &ly); }
            relayout(p, 0);
            if (p->lay && p->lay->fijo_on) { p->lay->lvx = (int)((int64_t)lx * pinza / antes); p->lay->lvy = (int)((int64_t)ly * pinza / antes); }      /* SOMA_1335_FIJOS: la ventana de colocar, en el mismo sitio de la pagina */
        }
    } else if (modo != 1 && modo != 4) return;
    if (modo == 4) { int ax, ay; if (wp_ancla_donde(p, &ax, &ay)) { sx = (int64_t)ax - x; sy = (int64_t)ay - y; } }      /* SOMA_1337_ANCLA: lo que se cogio, bajo los dedos */
    int mx = p->lay ? p->lay->doc_w - p->vw : 0x3FFFFFFF, my = p->lay ? p->lay->doc_h - p->vh : 0x3FFFFFFF;
    if (mx < 0) mx = 0;
    if (my < 0) my = 0;
    p->sx = (int)(sx < 0 ? 0 : sx > mx ? mx : sx); p->sy = (int)(sy < 0 ? 0 : sy > my ? my : sy); p->gen++;
    if (modo == 4) { p->anc_vx = x; p->anc_vy = y; p->anc_sx = p->sx; p->anc_sy = p->sy; p->anc_hasta = now_ms() + 1500; }
}
/* SOMA_1333_DESGASTE: las letras que tiene puestas alguna pagina abierta o alguno de sus marcos (para wf_web_poda) */
static void fuentes_usadas(uint8_t *u)
{
    for (int i = 0; i < PAG_N; i++) { struct wpage *q = s_pags[i]; int n = 0; if (!q || !q->css) continue; const struct wcfont *f = wc_fonts(q->css, &n); for (int k = 0; k < n; k++) if (f[k].state == 2 && f[k].face) u[f[k].face] = 1; }
}
struct wpage *wp_new(void)
{
    struct wpage *p = (struct wpage *)kmalloc(sizeof *p); if (!p) return 0;
    memset(p, 0, sizeof *p); host_init(p); p->hpos = -1; p->vw = 800; p->vh = 560; pag_alta(p); wf_web_marca = fuentes_usadas; p->id = ++s_pag_sig; p->t_visto = now_ms();
    wd_archivo = sub_hook;                                         /* SOMA_823_SUBIR */
#if SOMA_WEB_ASYNC_IMAGES
    wn_http_lock_init(); /* registrar mutex de cookies+HTTP ANTES de iniciar web_img_io */
#endif
    set_status(p, WPS_OK, "Listo"); return p;
}
void wp_free(struct wpage *p)
{
    if (!p) return;
    marcos_fuera(p); mtrae_deja(p);   /* SOMA_991 */
    pag_baja(p); red_olvida(p); medio_olvida(p);                  /* SOMA_984 */
    if (p->copia) kfree(p->copia);
    if (p->nombre) kfree(p->nombre);
    if (p->baja_d) kfree(p->baja_d);
    p->copia = 0;
    script_io_reset152();                                    /* SOMA_152D */
#if SOMA_WEB_ASYNC_SCRIPTS
    if (__atomic_load_n(&s152d_io.state, __ATOMIC_ACQUIRE) == SOMA151_READY && s152d_io.owner == p) {
        wn_free(&s152d_io.response); memset(&s152d_io.response, 0, sizeof s152d_io.response);
        __atomic_store_n(&s152d_io.state, SOMA151_IDLE, __ATOMIC_RELEASE);
    }
#endif
#if SOMA_WEB_ASYNC_IMAGES
    soma151_cancel();
    soma151_generation++;
    if (__atomic_load_n(&soma151_io.state, __ATOMIC_ACQUIRE) == SOMA151_READY &&
        soma151_io.owner == p) {
        wn_free(&soma151_io.response);
        __atomic_store_n(&soma151_io.state, SOMA151_IDLE, __ATOMIC_RELEASE);
    }
#endif
    reset_doc(p);
    if (p->nav_post) kfree(p->nav_post);
    if (p->ss) { store_clear(p->ss); kfree(p->ss); }
    kfree(p);
    if (wf_web_ocupa() > (24u << 20)) (void)wf_web_poda();      /* SOMA_1333: con ella se van las letras que solo usaba ella, si ya son muchas */
}
void wp_set_viewport(struct wpage *p, int vw, int vh)
{
    if (vw < 16) vw = 16;
    if (vh < 16) vh = 16;
    if (vw != p->vw || vh != p->vh) { p->vw = vw; p->vh = vh; p->need_style = 1; p->resized = 1; }
}
const char *wp_status(const struct wpage *p) { return p->status; }
void wp_paint(struct wpage *p, int sx, int sy, int sw, int sh) { if (p->lay) wl_paint(p->lay, sx, sy, sw, sh, p->sx, p->sy); }
int wp_doc_height(const struct wpage *p) { return p->lay ? p->lay->doc_h : 0; }
int wp_doc_width(const struct wpage *p) { return p->lay ? p->lay->doc_w : 0; }      /* SOMA_1334_PINZA */
void wp_scroll_by(struct wpage *p, int dx, int dy)
{ p->t_mano = now_ms();
    int mx = p->lay ? p->lay->doc_h - p->vh : 0, mxx = p->lay ? p->lay->doc_w - p->vw : 0; if (mx < 0) mx = 0; if (mxx < 0) mxx = 0;
    p->sy += dy; p->sx += dx; if (p->sy < 0) p->sy = 0; if (p->sy > mx) p->sy = mx; if (p->sx < 0) p->sx = 0; if (p->sx > mxx) p->sx = mxx;
}

/* ------------------------------------------------------------ eventos */
static int fire(struct wpage *p, struct wnode *t, const char *type, int x, int y, int key, const char *ks, int mods)
{
    if (p->smil_n && !(type[0] == 'm' && type[5] == 'm') && !wu_starts(type, "pointer")) smil_suceso(p, t, type);
    if (!p->js || wjs_halted(p->js)) return 0;
    if ((x || y) && !wc_js_crudo) { int lx, ly; lv_de(p, &lx, &ly); x = wc_a_css(x + p->sx - lx); y = wc_a_css(y + p->sy - ly); }      /* SOMA_1338 */
    return wjs_dispatch(p->js, t, type, x, y, key, ks, mods);
}
static int is_text_ctl(const struct wnode *n)
{
    if (!n || n->type != WN_ELEM) return 0;
    if (n->tag == WT_TEXTAREA) return 1;
    if (n->tag != WT_INPUT) return 0;
    const char *t = wd_attr(n, "type"); if (!t || !*t) return 1;
    static const char *const NT[] = { "checkbox", "radio", "submit", "button", "reset", "image", "file", "range", "color", "hidden", 0 };
    for (int i = 0; NT[i]; i++) if (wu_strieq(t, NT[i])) return 0;
    return 1;
}
static struct wnode *focusable(struct wnode *n)
{
    for (; n; n = wc_padre(n)) {   /* SOMA_1022_RANURAS */
        if (n->type != WN_ELEM) continue;
        if (ctl_disabled(n)) return 0;
        switch (n->tag) {
        case WT_INPUT: { const char *t = wd_attr(n, "type"); if (t && wu_strieq(t, "hidden")) return 0; return n; }
        case WT_TEXTAREA: case WT_SELECT: case WT_BUTTON: return n;
        case WT_SUMMARY: if (n->parent && n->parent->tag == WT_DETAILS) return n; break;
        case WT_A: if (wd_attr(n, "href")) return n; break;
        default: break;
        }
        const char *ti = wd_attr(n, "tabindex"); if (ti && *ti) return n;   /* SOMA_188: tabindex="-1" tambien recibe el foco con el raton */
        const char *ce = wd_attr(n, "contenteditable"); if (ce && !wu_strieq(ce, "false")) return n;
    }
    return 0;
}
static void blur_focus(struct wpage *p) { (void)p; }
static void fecha_abre(struct wpage *p, struct wnode *n);
/* SOMA_1298_RATON: con una sola regla que mirase lo escrito (:placeholder-shown, :invalid...), y Bootstrap las trae, cada letra rehacia los estilos de la pagina entera: de 27 a 134 ms
 * por tecla en webs de verdad. Ahora se marca a quien le puede importar: campo_va, ANTES del cambio (por los :has()); campo_cambia, despues */
static void campo_va(struct wpage *p, struct wnode *n)
{
    if (!p->css || !n) return;
    wc_cambio(p->css, n, 7, 0, 0, 0);
    struct wnode *f = (struct wnode *)(uintptr_t)(const void *)wd_formulario(n), *q = n; while (q && q != f) q = q->parent;
    if (f && !q) (void)wc_estado(p->css, f, 0, ~0u);                      /* <input form="x"> fuera de su formulario */
}
static void campo_cambia(struct wpage *p) { if (wc_mira_valor(p->css) && !p->need_style) p->need_style = 2; }   /* SOMA_972: :invalid, :placeholder-shown, :checked... */
static void set_focus(struct wpage *p, struct wnode *n)
{
    if (p->focus == n || (n && wl_inerte(p->doc, n))) return;
    struct wnode *old = p->focus;
    if (old) old->sel_anc = 0;                                   /* SOMA_819_CAMPOS: al salir del campo se pierde su seleccion (Chrome igual) */
    if (p->fdrag && p->fdrag != n) p->fdrag = 0;
    if (old) {
        const char *cur = old->value ? old->value : wd_attr(old, "value");
        if (is_text_ctl(old) && cur != p->focus_orig && (old->flags & WNF_EDITED) && !(cur && p->focus_orig && wu_streq(cur, p->focus_orig))) { campo_va(p, old); old->f2 |= F2_TOCADO; campo_cambia(p); fire(p, old, "change", 0, 0, 0, 0, 0); }
        wd_foco(p->doc, 0); fire(p, old, "blur", 0, 0, 0, 0, 0); fire(p, old, "focusout", 0, 0, 0, 0, 0);
    }
    p->focus = n; foco_orig(p, 0);
    if (p->css && wc_cambia_estado(p->css, 2, old, n) && !p->need_style) p->need_style = 2;
    if (n) {
        wd_foco(p->doc, n); foco_orig(p, n->value ? n->value : wd_attr(n, "value"));
        if (is_text_ctl(n) && !(n->flags & WNF_EDITED)) n->sel = (int32_t)wu_strlen(wl_ctl_text(n));
        fire(p, n, "focus", 0, 0, 0, 0, 0); fire(p, n, "focusin", 0, 0, 0, 0, 0);
    }
    if (p->focus != n) return;                                            /* un aviso lo ha movido a otro sitio */
    if (p->doc && p->doc->focus != n) wd_foco(p->doc, n);
    if (p->lay) p->lay->focus = n;
    if (n && is_text_ctl(n)) wl_campo_ve(n);
    if (p->lay) p->lay->fecha_n = 0;
    if (wl_tipo_fecha(n)) fecha_abre(p, n);
    caret_reset(p);
}
static void scroll_into_view(struct wpage *p, struct wnode *n)
{
    int x, y, w, h; if (!p->lay || !wl_node_rect(p->lay, n, &x, &y, &w, &h)) return;
    if (y < p->sy + 8) p->sy = y > 40 ? y - 40 : 0; else if (y + h > p->sy + p->vh - 8) p->sy = y + h - p->vh + 40;
    wp_scroll_by(p, 0, 0);
}
static int caret_from_click(struct wpage *p, struct wnode *n, int px, int py) { return wl_campo_en(p->lay, n, px, py); }   /* SOMA_972: web_campo.inc */
static void set_value(struct wpage *p, struct wnode *n, const char *s, uint32_t len, int caret)
{
    campo_va(p, n); wd_valor(p->doc, n, s, len); n->flags |= WNF_EDITED; n->sel = caret; n->sel_anc = 0; p->gen++; campo_cambia(p);   /* SOMA_975: al escribir ya no hay seleccion (tras un clic, la primera letra se perdia al llegar la segunda) */
    wl_campo_ve(n);
    caret_reset(p);
}
static void radio_select(struct wpage *p, struct wnode *r)
{
    const char *nm = wd_attr(r, "name"); struct wnode *form = enclosing_form(r);
    if (nm && *nm) for (struct wnode *n = p->doc->root; n; ) {
        if (n->type == WN_ELEM && n->tag == WT_INPUT && n != r) { const char *t = wd_attr(n, "type"); const char *m = wd_attr(n, "name"); if (t && wu_strieq(t, "radio") && m && wu_streq(m, nm) && enclosing_form(n) == form) { campo_va(p, n); n->flags &= (uint16_t)~WNF_CHECKED; } }
        if (n->first) { n = n->first; continue; }
        while (n && !n->next) n = n->parent;
        if (n) n = n->next;
    }
    campo_va(p, r); r->flags |= WNF_CHECKED;
}
/* SOMA_972: ensena por que no vale un campo: le da el foco y lo dice */
static void campo_avisa(struct wpage *p, struct wnode *n)
{
    struct wb b = {0}; wf_mensaje(p->doc, n, wf_validez(n), &b); n->f2 |= F2_TOCADO; p->need_style = 1;
    set_focus(p, n); scroll_into_view(p, n); set_status(p, WPS_ERR, b.p ? b.p : "Revisa este campo"); wb_free(&b);
}
/* 1 si se puede enviar; si no, avisa del primero que la pagina no atienda */
static int form_vale(struct wpage *p, struct wnode *form)
{
    const struct wnode *lim = form; const char *id = wd_attr(form, "id"); if (id && *id) while (lim->parent) lim = lim->parent;
    int ok = 1; struct wnode *malo = 0;
    for (struct wnode *n = lim->first; n; n = wd_walk_next(n, lim)) {
        if (n->type != WN_ELEM || !wf_candidato(n) || wd_formulario(n) != form) continue;
        if (!(n->f2 & F2_TOCADO)) campo_va(p, n);
        n->f2 |= F2_TOCADO; if (!wf_validez(n)) continue;
        ok = 0; if (!fire(p, n, "invalid", 0, 0, 0, 0, 0) && !malo) malo = n;
        if (p->dead) return 0;
    }
    if (malo) campo_avisa(p, malo);
    campo_cambia(p); return ok;
}
static void do_submit(struct wpage *p, struct wnode *form, struct wnode *submitter)
{
    if (!form) return;
    if (!wd_attr(form, "novalidate") && !(submitter && wd_attr(submitter, "formnovalidate")) && !form_vale(p, form)) return;
    if (p->js) wjs_envia(p->js, submitter);
    int no = fire(p, form, "submit", 0, 0, 0, 0, 0); if (p->js) wjs_envia(p->js, 0);
    if (no) return;
    form_submit(p, form, submitter);
}
static struct wnode *default_button(struct wnode *form)
{
    const struct wnode *lim = form; const char *id = wd_attr(form, "id"); if (id && *id) while (lim->parent) lim = lim->parent;
    for (struct wnode *n = lim->first; n; n = wd_walk_next(n, lim)) if (n->type == WN_ELEM && (n->tag == WT_BUTTON || n->tag == WT_INPUT) && !ctl_disabled(n) && wd_formulario(n) == form) {
        const char *t = wd_attr(n, "type"); if (n->tag == WT_BUTTON ? !t || !*t || wu_strieq(t, "submit") : t && (wu_strieq(t, "submit") || wu_strieq(t, "image"))) return n;
    }
    return 0;
}
/* SOMA_1012_BAJAR: deja en la pagina algo que guardar; la ventana lo recoge al ver subir baja_seq. d: de kmalloc, y pasa a ser suyo; sin d, lo baja el gestor */
static int hex_v(char c) { return c >= '0' && c <= '9' ? c - '0' : (c | 32) >= 'a' && (c | 32) <= 'f' ? (c | 32) - 'a' + 10 : -1; }
static int hex_de(const char **s) { int a = hex_v((*s)[1]), b = a < 0 ? -1 : hex_v((*s)[2]), v = a * 16 + b; if (b < 0 || v < 32 || v == '/' || v == 127) return '%'; *s += 2; return v; }
static void baja_pon(struct wpage *p, char *d, uint32_t n, const char *url, const char *nom, const char *ct)
{
    static const struct { const char *t, *e; } EXT[] = { { "csv", ".csv" }, { "json", ".json" }, { "html", ".html" }, { "plain", ".txt" }, { "png", ".png" }, { "jpeg", ".jpg" }, { "gif", ".gif" }, { "webp", ".webp" }, { "svg", ".svg" }, { "pdf", ".pdf" }, { "zip", ".zip" }, { "spreadsheetml", ".xlsx" }, { "wordprocessingml", ".docx" }, { "presentationml", ".pptx" }, { "xml", ".xml" }, { "mp4", ".mp4" }, { "mpeg", ".mp3" } };
    struct wpage *q = p->marco_de ? marco_raiz(p) : p; if (!q) q = p;
    if (q->baja_d) kfree(q->baja_d);
    q->baja_d = d; q->baja_n = n; wu_copy(q->baja_url, url && !wu_startsi(url, "data:") ? url : "", sizeof q->baja_url); char *o = q->baja_nom; uint32_t k = 0;
    int de_url = 0; if ((!nom || !*nom) && q->baja_url[0]) { de_url = 1; nom = q->baja_url; for (const char *z = nom; *z && *z != '?' && *z != '#'; z++) if (*z == '/') nom = z + 1; }
    for (; nom && *nom && *nom != '?' && *nom != '#' && k + 1 < sizeof q->baja_nom; nom++) o[k++] = *nom == '%' && de_url ? (char)hex_de(&nom) : *nom;      /* SOMA_1121: "Bach%2002.mp3" es "Bach 02.mp3" */
    o[k] = 0; if (!k) k = wu_copy(o, "descarga", sizeof q->baja_nom);
    int punto = 0; for (uint32_t i = k > 6 ? k - 6 : 1; i < k; i++) if (o[i] == '.') punto = 1;
    if (!punto && ct) for (unsigned i = 0; i < sizeof EXT / sizeof *EXT; i++) if (wu_findi(ct, EXT[i].t)) { wu_copy(o + k, EXT[i].e, sizeof q->baja_nom - k); break; }
    static uint32_t veces; q->baja_seq = ++veces; set_status(p, WPS_OK, "Guardando en Descargas...");
}
/* <a download>: lo que lleva la propia pagina (data:, blob:) y lo de su mismo sitio se guarda; lo de otro sitio se abre, como en todos */
static int baja_enlace(struct wpage *p, struct wnode *a, const char *u)
{
    const char *nom = wd_attr(a, "download"); if (!nom) return 0;
    if (wu_startsi(u, "data:")) {
        struct wn_resp rs; memset(&rs, 0, sizeof rs); if (load_data_url(u, &rs) != 0 || !rs.body) { wn_free(&rs); return 1; }
        char *d = rs.body; rs.body = 0; baja_pon(p, d, rs.len, 0, nom, rs.ctype); wn_free(&rs); return 1;
    }
    char x[160], y[160]; if (!wu_startsi(u, "http://") && !wu_startsi(u, "https://")) return 0;
    wn_url_origin(p->url, x, sizeof x); wn_url_origin(u, y, sizeof y); if (!web_mismo_origen(x, y)) return 0;
    struct wn_resp rs; int rc = load_res(p, u, 0, 0, 0, 0, 0, 32u << 20, 60000, &rs);     /* con las galletas de la pagina: lo que hay tras una cuenta tambien */
    if (rc == 0 && rs.body && rs.status >= 200 && rs.status < 300 && !rs.corte) { char *d = rs.body; rs.body = 0; baja_pon(p, d, rs.len, u, *nom ? nom : rs.adj_nom, rs.ctype); }
    else baja_pon(p, 0, 0, u, nom, 0);
    wn_free(&rs); return 1;
}
static void follow_link(struct wpage *p, struct wnode *a)
{
    const char *href = wd_attr(a, "href"); if (!href) return;
    while (wu_isspace(*href)) href++;
    if (wu_startsi(href, "javascript:")) { char o[160]; wp_eval_js(p, href + 11, o, sizeof o); return; }
    if (wu_startsi(href, "mailto:") || wu_startsi(href, "tel:") || wu_startsi(href, "sms:")) { set_status(p, WPS_ERR, "Enlace de correo/telefono: no soportado"); return; }
    char u[WN_URL_MAX]; abs_url(p, href, u, sizeof u); if (baja_enlace(p, a, u)) return;
    {   /* SOMA_984: target="_blank" (u otro nombre): en una pestana nueva */
        const char *tg = wd_attr(a, "target"), *rl = wd_attr(a, "rel"); if (!tg && p->doc && p->doc->head) for (struct wnode *n = p->doc->head->first; n && !tg; n = n->next) if (n->type == WN_ELEM && n->tag == WT_BASE) tg = wd_attr(n, "target");
        if (tg && p->marco_de && (wu_strieq(tg, "_top") || wu_strieq(tg, "_parent"))) { struct wpage *q = tg[1] == 't' || tg[1] == 'T' ? marco_raiz(p) : pag_de(p->marco_de); if (q && q != p) { queue_nav(q, u, 0); return; } }   /* SOMA_991 */
        if (tg && *tg && !wu_strieq(tg, "_self") && !wu_strieq(tg, "_top") && !wu_strieq(tg, "_parent") && (wu_startsi(u, "http://") || wu_startsi(u, "https://") || wu_startsi(u, "file:"))) { if (pag_abre(p, u, tg, wu_strieq(tg, "_blank") ? !(rl && wu_findi(rl, "opener") && !wu_findi(rl, "noopener")) : (rl && (wu_findi(rl, "noopener") || wu_findi(rl, "noreferrer"))))) return; }
    }
    host_navigate(p, u, 0);
}
/* SOMA_350_NAVEGADOR_VIDEO: clic en un <video>: su MP4 (src o el primer <source> MP4) va al reproductor nativo de SOMA (H.264 + AAC),
 * el mismo de "youtube mp4". La pagina lo deja en media_url/media_seq y la ventana del navegador (nucleo) lo abre: el motor de
 * ring 3 no puede abrir ventanas. HLS (.m3u8), WebM y blob: no los sabe reproducir: se dice en la barra de estado. */
static int video_mp4_ok(const char *u, const char *ty)
{
    if (ty && *ty) return wu_findi(ty, "mp4") != 0;
    uint32_t n = 0; while (u[n] && u[n] != '?' && u[n] != '#') n++;
    if (n > 5 && (wu_strnieq(u + n - 5, ".m3u8", 5) || wu_strnieq(u + n - 5, ".webm", 5))) return 0;
    if (n > 4 && (wu_strnieq(u + n - 4, ".ogv", 4) || wu_strnieq(u + n - 4, ".mpd", 4))) return 0;
    return 1;
}
static void video_play350(struct wpage *p, struct wnode *v)
{
    if (p->js) { wjs_medio_ev(p->js, v, 4, wd_attr(v, "controls") ? 1 : 3, 0, 0, 0, 0, 0); return; }      /* SOMA_1032_VIDEO: como si le dieran a play o a pausa */
    const char *src = wd_attr(v, "src"), *ty = wd_attr(v, "type");
    if (!src || !*src || !video_mp4_ok(src, ty)) {
        src = 0;
        for (struct wnode *c = v->first; c; c = c->next) {
            if (c->type != WN_ELEM || !c->name || !wu_strieq(c->name, "source")) continue;
            const char *cs = wd_attr(c, "src"); if (cs && *cs && video_mp4_ok(cs, wd_attr(c, "type"))) { src = cs; break; }
        }
    }
    char u[WN_URL_MAX]; if (src) abs_url(p, src, u, sizeof u);
    if (!src || (!wu_startsi(u, "http://") && !wu_startsi(u, "https://"))) { set_status(p, WPS_ERR, "Este video no esta en MP4 (H.264): SOMA no lo sabe reproducir"); return; }
    p->media_x = p->media_y = p->media_w = p->media_h = 0;               /* SOMA_832_VIDEO_EN_PAGINA: la ventana lo pinta ahi mismo */
    if (p->lay) { int x, y, w, h; if (wl_node_rect(p->lay, v, &x, &y, &w, &h) && w >= 32 && h >= 24) { p->media_x = x; p->media_y = y; p->media_w = w; p->media_h = h; } }
    wu_copy(p->media_url, u, sizeof p->media_url); p->media_seq++;
    set_status(p, WPS_OK, p->media_w ? "Reproduciendo el video..." : "Abriendo el video en el reproductor de SOMA...");
}
/* SOMA_972: las casillas cambian ANTES de avisar del clic y vuelven a como estaban si la pagina lo anula */
struct clic_era { struct wnode *n, *otro; uint16_t fl, f2; };
static struct wnode *radio_puesto(struct wpage *p, struct wnode *r)
{
    const char *nm = wd_attr(r, "name"); struct wnode *f = enclosing_form(r); if (!nm || !*nm) return 0;
    for (struct wnode *n = p->doc->root; n; n = wd_walk_next(n, p->doc->root)) if (n->type == WN_ELEM && n->tag == WT_INPUT && n != r && (n->flags & WNF_CHECKED)) { const char *t = wd_attr(n, "type"), *m = wd_attr(n, "name"); if (t && wu_strieq(t, "radio") && m && wu_streq(m, nm) && enclosing_form(n) == f) return n; }
    return 0;
}
static void clic_antes(struct wpage *p, struct wnode *n, struct clic_era *e)
{
    e->n = e->otro = 0; if (!n || n->type != WN_ELEM || n->tag != WT_INPUT || ctl_disabled(n)) return;
    const char *t = wd_attr(n, "type"); int c = t && wu_strieq(t, "checkbox"), r = t && wu_strieq(t, "radio"); if (!c && !r) return;
    e->n = n; e->fl = n->flags; e->f2 = n->f2; campo_va(p, n);
    if (c) { n->flags ^= WNF_CHECKED; n->f2 &= (uint16_t)~F2_MEDIAS; } else { e->otro = radio_puesto(p, n); radio_select(p, n); }
    n->flags |= WNF_EDITED; p->gen++; if (!p->need_style) p->need_style = 2;      /* SOMA_1298: marcar una casilla rehacia la pagina entera */
}
static void clic_despues(struct wpage *p, struct clic_era *e, int anulado)
{
    struct wnode *n = e->n; if (!n) return;
    if (anulado) { campo_va(p, n); n->flags = (uint16_t)((n->flags & ~WNF_CHECKED) | (e->fl & WNF_CHECKED)); n->f2 = (uint16_t)((n->f2 & ~F2_MEDIAS) | (e->f2 & F2_MEDIAS)); if (e->otro) radio_select(p, e->otro); p->gen++; if (!p->need_style) p->need_style = 2; return; }
    if ((e->fl & WNF_CHECKED) == (n->flags & WNF_CHECKED) || !(n->flags & WNF_INDOC)) return;
    if (!(n->f2 & F2_TOCADO)) campo_va(p, n);
    n->f2 |= F2_TOCADO; fire(p, n, "input", 0, 0, 0, 0, 0); fire(p, n, "change", 0, 0, 0, 0, 0);
}
static void clic_en(struct wpage *p, struct wnode *n)                    /* un clic que no viene del raton (teclado, etiqueta) */
{
    struct clic_era e; clic_antes(p, n, &e); int pr = fire(p, n, "click", 0, 0, 0, 0, 0); if (p->dead) return;
    clic_despues(p, &e, pr); if (!pr) activate_node(p, n, 0, 0);
}
static struct clic_era s_clic[8]; static int s_nclic;                    /* el.click(), que puede llamar a otro click() */
static int host_clic(void *ud, struct wnode *n, int fase)
{
    struct wpage *p = (struct wpage *)ud;
    if (fase == 0) { if (s_nclic < 8) clic_antes(p, n, &s_clic[s_nclic]); s_nclic++; return 1; }
    if (fase == 1 || fase == 2) { if (s_nclic > 0) s_nclic--; if (s_nclic < 8) clic_despues(p, &s_clic[s_nclic], fase == 2); if (fase == 1 && !p->dead) activate_node(p, n, 0, 0); return 1; }
    if (fase == 3) { campo_avisa(p, n); return 1; }
    return 0;
}
static void activate_node(struct wpage *p, struct wnode *n, int px, int py)
{
    (void)px; (void)py;
    for (struct wnode *a = n; a; a = wc_padre(a)) {   /* SOMA_1022_RANURAS */
        if (a->type != WN_ELEM) continue;
        switch (a->tag) {
        case WT_A: if (wd_attr(a, "href")) { follow_link(p, a); return; } break;
        case WT_VIDEO: { video_play350(p, a); return; }               /* SOMA_350_NAVEGADOR_VIDEO */
        case WT_BUTTON: {
            if (ctl_disabled(a)) return;
            const char *t = wd_attr(a, "type"); struct wnode *f = enclosing_form(a);
            if (!t || wu_strieq(t, "submit") || !*t) do_submit(p, f, a); else if (wu_strieq(t, "reset") && f) form_reset(p, f);
            return; }
        case WT_INPUT: {
            if (ctl_disabled(a)) return;
            const char *t = wd_attr(a, "type"); char tl[16]; wu_copy(tl, t ? t : "text", sizeof tl); for (char *c = tl; *c; c++) *c = (char)wu_lower(*c);
            if (wu_streq(tl, "checkbox") || wu_streq(tl, "radio")) { }      /* SOMA_972: ya lo ha hecho clic_antes */
            else if (wu_streq(tl, "submit") || wu_streq(tl, "image")) do_submit(p, enclosing_form(a), a);
            else if (wu_streq(tl, "reset")) { struct wnode *f = enclosing_form(a); if (f) form_reset(p, f); }
            else if (wu_streq(tl, "button") || wu_streq(tl, "hidden") || wu_streq(tl, "color")) { }
            else if (wu_streq(tl, "file")) {                    /* SOMA_823_SUBIR: lo pide a la interfaz, que abre el selector */
                p->pide_archivo = a; p->pide_seq++;
                const char *ac = wd_attr(a, "accept"); wu_copy(p->pide_acepta, ac ? ac : "", sizeof p->pide_acepta);
                p->pide_multi = wd_attr(a, "multiple") != 0;
            }
            else if (wu_streq(tl, "range")) { }                             /* rango_en, al pulsar */
            else set_focus(p, a);
            return; }
        case WT_TEXTAREA: if (!ctl_disabled(a)) set_focus(p, a); return;
        case WT_SELECT: if (!ctl_disabled(a)) { set_focus(p, a); if (!wl_es_lista(a)) p->dd_sel = a; } return;
        case WT_LABEL: {
            const char *f = wd_attr(a, "for"); struct wnode *t = 0;
            if (f && *f) { struct wnode *r = a; while (r->parent && !wd_is_shadow_root(r)) r = r->parent; t = wd_by_id(r, f); }      /* SOMA_1100_PAGINA: el de su mismo arbol */
            else for (struct wnode *c = a->first; c && !t; ) { if (c->type == WN_ELEM && (c->tag == WT_INPUT || c->tag == WT_SELECT || c->tag == WT_TEXTAREA || c->tag == WT_BUTTON)) t = c; else if (c->first) { c = c->first; continue; } while (c && c != a && !c->next) c = c->parent; if (!c || c == a) break; c = c->next; }
            if (t && t != n && !ctl_disabled(t)) { if (is_text_ctl(t) || t->tag == WT_SELECT) set_focus(p, t); clic_en(p, t); }   /* SOMA_972: con su suceso click, como en los navegadores */
            return; }
        case WT_SUMMARY: if (a->parent && a->parent->tag == WT_DETAILS) {   /* SOMA_972: el atributo es lo que manda (details[open], el.open) */
            struct wnode *d = a->parent, *q = d->first; while (q && !(q->type == WN_ELEM && q->tag == WT_SUMMARY)) q = q->next;
            if (q != a) break;
            if (p->js) wjs_conmuta(p->js, d); else if (wd_attr(d, "open")) wd_del_attr(d, "open"); else wd_set_attr(p->doc, d, "open", "");
            p->need_style = 1; return; } break;
        default: break;
        }
    }
}
void wp_select_choose(struct wpage *p, struct wnode *sel, int index)
{
    p->dd_sel = 0; if (!sel || index < 0 || index >= wl_select_count(sel)) return;
    int changed = wl_select_index(sel) != index;
    wl_select_pon(sel, index);
    if (changed) { fire(p, sel, "input", 0, 0, 0, 0, 0); fire(p, sel, "change", 0, 0, 0, 0, 0); }
    flush_nav(p);
}
/* SOMA_188: red de seguridad del clic. Si el elemento alcanzado no es interactivo pero el punto cae dentro del rectangulo
 * de un campo de texto visible que comparte bloque con el (hasta 6 niveles), ese campo es el destino: cubre capas
 * transparentes superpuestas y diferencias de maquetacion (barras de busqueda con decoraciones encima del <textarea>). */
static struct wnode *text_ctl_at(struct wpage *p, struct wnode *hit, int px, int py)
{
    struct wnode *top = hit; for (int i = 0; i < 6 && top && top->parent; i++) { top = top->parent; if (top->tag == WT_FORM || top->tag == WT_BODY) break; }
    if (!top) return 0;
    for (struct wnode *n = top->first; n; ) {
        if (n->type == WN_ELEM && is_text_ctl(n) && !ctl_disabled(n) && n->st && !n->st->visibility && n->st->display != D_NONE) {
            int x, y, w, h; if (p->lay && wl_node_rect(p->lay, n, &x, &y, &w, &h) && w > 4 && h > 4 && px >= x && px < x + w && py >= y && py < y + h) return n;
        }
        if (n->first) { n = n->first; continue; }
        while (n && n != top && !n->next) n = n->parent;
        if (!n || n == top) break;
        n = n->next;
    }
    return 0;
}
static int es_tipo_de(const struct wnode *n, const char *t) { const char *v = wd_attr(n, "type"); return v && wu_strieq(v, t); }
#include "web_teclas.inc"   /* SOMA_972_CONTROLES */
#include "web_raton.inc"   /* SOMA_970_RATON */
int wp_hit_cursor(struct wpage *p, int px, int py)
{
    p = wp_bajo(p, &px, &py);                                            /* SOMA_991 */
    if (!p->lay || p->dead) return WPK_NONE;
    struct wnode *link; struct wnode *n = wl_hit(p->lay, px, py, &link, 0);
    if (!n) return WPK_NONE;
    if (link) return WPK_LINK;
    for (struct wnode *a = n; a; a = wc_padre(a)) {   /* SOMA_1022_RANURAS */
        if (a->type != WN_ELEM) continue;
        if (is_text_ctl(a)) return WPK_TEXT;
        { const char *ce = wd_attr(a, "contenteditable"); if (ce && !wu_strieq(ce, "false")) return WPK_TEXT; }
        if (a->tag == WT_BUTTON || a->tag == WT_SELECT || a->tag == WT_LABEL || a->tag == WT_SUMMARY || (a->tag == WT_INPUT && !is_text_ctl(a))) return WPK_LINK;
        if (a->st && a->st->pointer) return WPK_LINK;
    }
    return WPK_NONE;
}

/* ------------------------------------------------------------ teclado */
static void key_info(int key, const char *utf8, char *name, uint32_t max, int *kc)
{
    *kc = 0; name[0] = 0;
    switch (key) {
    case 8: case 127: wu_copy(name, "Backspace", max); *kc = 8; return;
    case 9: wu_copy(name, "Tab", max); *kc = 9; return;
    case 10: case 13: wu_copy(name, "Enter", max); *kc = 13; return;
    case 16: wu_copy(name, "ArrowUp", max); *kc = 38; return;
    case 14: wu_copy(name, "ArrowDown", max); *kc = 40; return;
    case 2: wu_copy(name, "ArrowLeft", max); *kc = 37; return;
    case 6: wu_copy(name, "ArrowRight", max); *kc = 39; return;
    case 1: wu_copy(name, "Home", max); *kc = 36; return;
    case 5: wu_copy(name, "End", max); *kc = 35; return;
    case 28: wu_copy(name, "PageUp", max); *kc = 33; return;
    case 29: wu_copy(name, "PageDown", max); *kc = 34; return;
    case 4: wu_copy(name, "Delete", max); *kc = 46; return;
    case 27: wu_copy(name, "Escape", max); *kc = 27; return;
    default: break;
    }
    if (utf8 && utf8[0]) { wu_copy(name, utf8, max); unsigned char c = (unsigned char)utf8[0]; if (c < 128) *kc = (c >= 'a' && c <= 'z') ? c - 32 : c; }
}
/* SOMA_976_EMOJI: de signo en signo: un emoji compuesto (familia, bandera, tono de piel) se salta y se borra entero */
static int utf8_next(const char *s, int len, int i) { if (i >= len) return len; if (((unsigned char)s[i] & 0xC0) == 0x80) { while (i < len && ((unsigned char)s[i] & 0xC0) == 0x80) i++; return i; } int k = (int)wf_grupo(s + i, (uint32_t)(len - i)); return i + (k > 0 ? k : 1) > len ? len : i + (k > 0 ? k : 1); }
static int utf8_prev(const char *s, int i)
{
    if (i <= 0) return 0;
    if ((unsigned char)s[i - 1] < 0x80) return i - 1;
    int a = i; for (int k = 0; k < 24 && a > 0; k++) { a--; while (a > 0 && ((unsigned char)s[a] & 0xC0) == 0x80) a--; if ((unsigned char)s[a] < 0x80 && k) break; }
    int p = a; while (a < i) { p = a; a = utf8_next(s, i, a); }
    return p;
}
static int line_start(const char *s, int i) { while (i > 0 && s[i - 1] != '\n') i--; return i; }
static int line_end(const char *s, int len, int i) { while (i < len && s[i] != '\n') i++; return i; }
/* devuelve 1 si la tecla se consumio */
/* SOMA_819_CAMPOS: la seleccion de un campo de texto, ordenada; 0 = no hay */
static int fsel(const struct wnode *n, int len, int *a, int *b)
{
    if (!n || n->sel_anc <= 0) return 0;
    int x = n->sel_anc - 1, y = n->sel;
    if (x > len) x = len;
    if (y < 0) y = 0;
    if (y > len) y = len;
    if (x == y) return 0;
    *a = x < y ? x : y; *b = x < y ? y : x; return 1;
}
static int es_clave(const struct wnode *n) { const char *t = n ? wd_attr(n, "type") : 0; return n && n->tag == WT_INPUT && t && wu_strieq(t, "password"); }
static int palabra_ch(const char *t, int i);
static int palabra_a(const char *t, int len, int i, int dir)             /* al principio de la palabra de antes o al final de la que viene */
{
    if (dir < 0) { while (i > 0 && !palabra_ch(t, i - 1)) i--; while (i > 0 && palabra_ch(t, i - 1)) i--; return i; }
    while (i < len && !palabra_ch(t, i)) i++;
    while (i < len && palabra_ch(t, i)) i++;
    return i;
}
static int text_edit(struct wpage *p, struct wnode *n, int key, const char *utf8, int mods)
{
    if (wl_tipo_fecha(n)) return fecha_tecla(p, n, key, utf8, mods);
    if ((key == 16 || key == 14) && n->tag == WT_INPUT && es_tipo_de(n, "number")) return numero_paso(p, n, key == 16 ? 1 : -1);
    if (key != 16 && key != 14) p->col = -1;
    if (wd_attr(n, "readonly") && !(key == 2 || key == 6 || key == 1 || key == 5 || key == 16 || key == 14)) return key == 13 || key == 10 ? 0 : (key == 16 || key == 14 ? 0 : 1);
    const char *cur = wl_ctl_text(n); int len = (int)wu_strlen(cur); int c = n->sel < 0 ? 0 : n->sel > len ? len : n->sel; int multi = n->tag == WT_TEXTAREA;
    char *buf = (char *)kmalloc((uint32_t)len + 8 + (utf8 ? wu_strlen(utf8) : 0)); if (!buf) return 1;
    memcpy(buf, cur, (uint32_t)len + 1);
    int edit = 0, data = 0; int nc = c;
    {   /* SOMA_819_CAMPOS: Mayus + flechas, Inicio o Fin seleccionan; sin Mayus, la flecha deja el cursor en un extremo de lo seleccionado;
         * borrar, escribir, Intro y pegar sustituyen lo seleccionado */
        int sa = 0, sb = 0, has = fsel(n, len, &sa, &sb);
        int mueve = key == 2 || key == 6 || key == 1 || key == 5 || ((key == 16 || key == 14) && multi);
        if (mueve) {
            if (mods & 1) { if (n->sel_anc <= 0) n->sel_anc = c + 1; }
            else if (has && (key == 2 || key == 6)) { n->sel = key == 2 ? sa : sb; n->sel_anc = 0; caret_reset(p); kfree(buf); return 1; }
            else n->sel_anc = 0;
        } else if (has && (key == 8 || key == 127 || key == 4 || key == WPK_CORTAR || key == WPK_PEGAR || ((key == 13 || key == 10) && multi) ||
                           (utf8 && utf8[0] && (unsigned char)utf8[0] >= 32 && key != 27 && key != 9))) {
            memmove(buf + sa, buf + sb, (uint32_t)(len - sb + 1)); len -= sb - sa; c = nc = sa; n->sel_anc = 0; edit = 1;
            if (key == 8 || key == 127 || key == 4 || key == WPK_CORTAR) { set_value(p, n, buf, (uint32_t)len, nc); fire(p, n, "input", 0, 0, 0, 0, 0); kfree(buf); return 1; }
        } else if (key == WPK_CORTAR) { kfree(buf); return 1; }
        if (key == WPK_PEGAR) {                                  /* el texto pegado: en una linea, los saltos pasan a ser blancos */
            const char *ml = wd_attr(n, "maxlength"); int maxc = ml && wu_atoi(ml) > 0 ? wu_atoi(ml) : 1 << 30, chars = 0;
            for (int i = 0; i < len; i = utf8_next(buf, len, i)) chars++;
            uint32_t ul = utf8 ? wu_strlen(utf8) : 0;
            if (ul > 65536) ul = 65536;
            if (len + (int)ul > 200000) ul = 0;
            char *nb = (char *)kmalloc((uint32_t)len + ul + 8); if (!nb) { kfree(buf); return 1; }
            memcpy(nb, buf, (uint32_t)c); uint32_t k = (uint32_t)c;
            for (uint32_t i = 0; i < ul && chars < maxc; ) {
                unsigned char ch = (unsigned char)utf8[i];
                if (ch == '\r') { i++; continue; }
                if (ch < 32 && !(ch == '\n' && multi)) { if (ch == '\n' || ch == '\t') { nb[k++] = ' '; chars++; } i++; continue; }
                uint32_t e = i + 1; while (e < ul && ((unsigned char)utf8[e] & 0xC0) == 0x80) e++;
                memcpy(nb + k, utf8 + i, e - i); k += e - i; i = e; chars++;
            }
            int ins = (int)k - c;
            memcpy(nb + k, buf + c, (uint32_t)(len - c + 1));
            kfree(buf); buf = nb; len += ins; nc = c + ins;
            set_value(p, n, buf, (uint32_t)len, nc); fire(p, n, "input", 0, 0, 0, 0, 0);
            kfree(buf); return 1;
        }
    }
    if (key == 8 || key == 127) { if (c > 0) { int pc = (mods & 2) ? palabra_a(buf, len, c, -1) : utf8_prev(buf, c); memmove(buf + pc, buf + c, (uint32_t)(len - c + 1)); len -= c - pc; nc = pc; edit = 1; } }
    else if (key == 4) { if (c < len) { int nx = (mods & 2) ? palabra_a(buf, len, c, 1) : utf8_next(buf, len, c); memmove(buf + c, buf + nx, (uint32_t)(len - nx + 1)); len -= nx - c; edit = 1; } }
    else if (key == 2) { nc = (mods & 2) ? palabra_a(buf, len, c, -1) : utf8_prev(buf, c); n->sel = nc; wl_campo_ve(n); caret_reset(p); kfree(buf); return 1; }
    else if (key == 6) { nc = (mods & 2) ? palabra_a(buf, len, c, 1) : utf8_next(buf, len, c); n->sel = nc; wl_campo_ve(n); caret_reset(p); kfree(buf); return 1; }
    else if (key == 1) { int q = -1; n->sel = multi && !(mods & 2) ? wl_campo_sube(n, c, -2, &q) : 0; wl_campo_ve(n); caret_reset(p); kfree(buf); return 1; }
    else if (key == 5) { int q = -1; n->sel = multi && !(mods & 2) ? wl_campo_sube(n, c, 2, &q) : len; wl_campo_ve(n); caret_reset(p); kfree(buf); return 1; }
    else if (key == 16 || key == 14) {
        if (!multi) { kfree(buf); return 0; }
        n->sel = wl_campo_sube(n, c, key == 16 ? -1 : 1, &p->col); wl_campo_ve(n); caret_reset(p);   /* SOMA_972: por las lineas que se ven */
        kfree(buf); return 1;
    }
    else if (key == 13 || key == 10) {
        if (multi) { memmove(buf + c + 1, buf + c, (uint32_t)(len - c + 1)); buf[c] = '\n'; len++; nc = c + 1; edit = 1; data = 1; }
        else { kfree(buf); return 0; }
    }
    else if (utf8 && utf8[0] && (unsigned char)utf8[0] >= 32 && key != 27 && key != 9) {
        uint32_t ul = wu_strlen(utf8);
        const char *ml = wd_attr(n, "maxlength");
        if (ml && wu_atoi(ml) > 0) { int chars = 0; for (int i = 0; i < len; i = utf8_next(buf, len, i)) chars++; if (chars >= wu_atoi(ml)) { kfree(buf); return 1; } }
        const char *ty = wd_attr(n, "type");
        if (ty && wu_strieq(ty, "number") && !(wu_isdigit(utf8[0]) || utf8[0] == '-' || utf8[0] == '+' || utf8[0] == '.' || utf8[0] == 'e' || utf8[0] == 'E')) { kfree(buf); return 1; }
        if (len + (int)ul > 200000) { kfree(buf); return 1; }
        memmove(buf + c + ul, buf + c, (uint32_t)(len - c + 1)); memcpy(buf + c, utf8, ul); len += (int)ul; nc = c + (int)ul; edit = 1; data = 1;
    } else { kfree(buf); return 0; }
    if (edit) { set_value(p, n, buf, (uint32_t)len, nc); fire(p, n, "input", 0, 0, 0, data && utf8 ? utf8 : 0, 0); }
    kfree(buf); return 1;
}
static int tab_stop(const struct wdoc *d, const struct wnode *n)
{
    if (n->type != WN_ELEM || ctl_disabled(n) || !n->st || n->st->display == D_NONE || n->st->visibility) return 0;
    if (!(n->flags & WNF_INDOC)) return 0;   /* SOMA_188: fuera del documento (caja posiblemente liberada) */
    const char *ti = wd_attr(n, "tabindex"), *ce = wd_attr(n, "contenteditable"); if ((ti && wu_atoi(ti) < 0) || wl_inerte(d, n)) return 0;   /* SOMA_978 */
    if (ce && !wu_strieq(ce, "false")) return n->box != 0;
    if (n->tag == WT_A && wd_attr(n, "href")) return n->box != 0;
    if (n->tag == WT_INPUT) { const char *t = wd_attr(n, "type"); if (t && wu_strieq(t, "hidden")) return 0; return n->box != 0; }
    if (n->tag == WT_BUTTON || n->tag == WT_SELECT || n->tag == WT_TEXTAREA) return n->box != 0;
    if (n->tag == WT_SUMMARY && n->parent && n->parent->tag == WT_DETAILS) return n->box != 0;
    return ti && n->box != 0;
}
static void focus_move(struct wpage *p, int dir)
{
    struct wnode *first = 0, *last = 0, *prev = 0, *found = 0; int seen = 0;
    for (struct wnode *n = p->doc->root; n; ) {
        if (tab_stop(p->doc, n)) {
            if (!first) first = n;
            last = n;
            if (p->focus == n) seen = 1; else if (seen && !found && dir > 0) found = n;
            if (!seen) prev = n;
        }
        if (n->first) { n = n->first; continue; }
        while (n && !n->next) n = n->parent;
        if (n) n = n->next;
    }
    struct wnode *t = dir > 0 ? (found ? found : first) : (prev ? prev : last);
    if (t) { set_focus(p, t); if (p->focus == t) { t->f2 |= F2_FOCO_V; if (t->tag == WT_INPUT && is_text_ctl(t)) { int l = (int)wu_strlen(wl_ctl_text(t)); t->sel_anc = l ? 1 : 0; t->sel = l; } } scroll_into_view(p, t); }   /* SOMA_972: con el tabulador se selecciona lo escrito */
}
/* SOMA_188: "focus fixup": si el elemento enfocado ya no esta en el documento, nadie tiene el foco (como Chrome) */
static void focus_fixup(struct wpage *p)
{
    if (p->focus && !(p->focus->flags & WNF_INDOC)) { wd_foco(p->doc, 0); p->focus = 0; if (p->lay) p->lay->focus = 0; p->caret_on = 0; }
}
void wp_key(struct wpage *p, int key, const char *utf8, int mods)
{ p->t_mano = now_ms();
    if (p->marco_foco) { struct wpage *c = wp_foco(p, 0, 0); if (c != p) { c->late_en = 0; wp_key(c, key, utf8, mods); return; } }   /* SOMA_991 */
    if (!p->lay || p->dead) return;
    p->user_acted = 1; p->t_gesto = now_ms(); p->con_raton = 0;
    p->forced = 0; ensure_layout(p);
    focus_fixup(p);
    if ((key == WPK_CORTAR || key == WPK_PEGAR) && p->js && wjs_edita(p->js, 1, p->focus, key, utf8, 0, 0)) { flush_nav(p); return; }   /* SOMA_969: eventos paste y cut, y lo editable */
    if (key == WPK_CORTAR || key == WPK_PEGAR) {                 /* SOMA_819_CAMPOS: no son teclas: van al campo tal cual */
        if (p->focus && is_text_ctl(p->focus)) (void)text_edit(p, p->focus, key, utf8, 0);
        flush_nav(p); return;
    }
    char kn[24]; int kc; key_info(key, utf8, kn, sizeof kn, &kc);
    struct wnode *target = p->focus ? p->focus : p->doc->body ? p->doc->body : p->doc->root;
    int pd = fire(p, target, "keydown", 0, 0, kc, kn, mods);
    int printable = utf8 && utf8[0] && (unsigned char)utf8[0] >= 32 && key != 127;
    /* SOMA_187A: keypress va ANTES de la accion por defecto (puede cancelarla) y tambien se lanza para Enter, como en los navegadores */
    if (!pd && (printable || key == 13 || key == 10) && !(mods & 2)) pd = fire(p, target, "keypress", 0, 0, kc, kn, mods);
    if (!pd) {
        struct wnode *f = p->focus; int done = 0;
        if (key == 9) { focus_move(p, (mods & 1) ? -1 : 1); done = 1; }
        else if (f && is_text_ctl(f)) {
            done = text_edit(p, f, key, (mods & 2) ? 0 : utf8, mods);   /* SOMA_969: Ctrl+letra no escribe */
            if (!done && (key == 13 || key == 10) && f->tag == WT_INPUT) {
                fire(p, f, "change", 0, 0, 0, 0, 0); struct wnode *form = enclosing_form(f);
                if (form) do_submit(p, form, default_button(form));
                done = 1;
            }
        } else if (f && p->js && wl_editable(f)) {               /* SOMA_969_EDITAR: web_js_edita.js */
            done = wjs_edita(p->js, 1, f, key, utf8, mods, 0);
        } else if (f && (key == 13 || key == 10 || key == ' ')) {
            int chk = f->tag == WT_INPUT && wd_attr(f, "type") && (wu_strieq(wd_attr(f, "type"), "checkbox") || wu_strieq(wd_attr(f, "type"), "radio"));
            if (f->tag == WT_A) { if (key != ' ') { clic_en(p, f); done = 1; } }
            else if (chk) { if (key == ' ') clic_en(p, f); else { struct wnode *fo = enclosing_form(f); if (fo) do_submit(p, fo, default_button(fo)); } done = 1; }
            else if (f->tag == WT_SELECT && wl_es_lista(f)) done = lista_tecla(p, f, key, mods);
            else if (f->tag == WT_BUTTON || f->tag == WT_INPUT || f->tag == WT_SELECT || f->tag == WT_SUMMARY) { clic_en(p, f); done = 1; }
        } else if (f && f->tag == WT_SELECT && wl_es_lista(f)) done = lista_tecla(p, f, key, mods);
        else if (f && f->tag == WT_INPUT && es_tipo_de(f, "range")) done = rango_tecla(p, f, key);
        else if (f && f->tag == WT_INPUT && es_tipo_de(f, "radio") && (key == 16 || key == 14 || key == 2 || key == 6)) done = radio_tecla(p, f, key == 14 || key == 6 ? 1 : -1);
        else if (f && f->tag == WT_SELECT && (key == 16 || key == 14)) {
            int cnt = wl_select_count(f), cur = wl_select_index(f), t = cur + (key == 14 ? 1 : -1); if (t >= 0 && t < cnt) wp_select_choose(p, f, t); done = 1;
        }
        if (!done) {
            /* SOMA_152_WEB_FLUIDO: flechas, AvPag/RePag, espacio, Inicio y Fin se piden al hilo de la GUI, que los anima
             * igual que la rueda (sin SOMA_WEB_SMOOTH_SCROLL se aplican de golpe alli mismo). */
            int line = 40, page = p->vh > 120 ? p->vh - 40 : p->vh, req = 0;
            if (key == 16) req = -line; else if (key == 14) req = line;
            else if (key == 28) req = -page; else if (key == 29 || key == ' ') req = (mods & 1) ? -page : page;
            else if (key == 1) req = -(1 << 24); else if (key == 5) req = 1 << 24;
            if (req) __atomic_add_fetch(&p->scroll_req, req, __ATOMIC_RELEASE);
            else if (key == 2) wp_scroll_by(p, -line, 0); else if (key == 6) wp_scroll_by(p, line, 0);
        }
    }
    fire(p, target, "keyup", 0, 0, kc, kn, mods);
    flush_nav(p);
}

/* ------------------------------------------------------------ varios */
void wp_eval_js(struct wpage *p, const char *code, char *out, uint32_t max)
{
    out[0] = 0; if (!p->js) { if (p->doc) start_js(p); if (!p->js) return; }
    wjs_eval_str(p->js, code, out, max); flush_nav(p);
}
void wp_find_scroll(struct wpage *p, const char *text)
{
    if (!p->doc || !p->lay || !text || !*text) return;
    struct wnode *n = p->doc->root; int cnt = 0; int hit = 0;
    while (n) {
        if (n->type == WN_TEXT && n->tlen && wu_findi(n->name, text)) {
            int x, y, w, h; if (wl_node_rect(p->lay, n->parent ? n->parent : n, &x, &y, &w, &h) && y + h > p->sy + 4 + (cnt ? 0 : 0)) {
                if (y > p->sy + 4 || cnt) { p->sy = y > 60 ? y - 60 : 0; wp_scroll_by(p, 0, 0); hit = 1; break; }
            }
            cnt++;
        }
        if (n->first) { n = n->first; continue; }
        while (n && !n->next) n = n->parent;
        if (n) n = n->next;
    }
    set_status(p, hit ? WPS_OK : WPS_ERR, hit ? "Texto encontrado" : "Texto no encontrado");
}

/* ------------------------------------------------------------ latido */
/* SOMA_962_VISTA: un cuadro de la pagina (60 por segundo como mucho, y solo si hace falta): avisa del desplazamiento y del cambio de
 * tamano, ejecuta los requestAnimationFrame y mira los observadores. En ms, cuando volver; -1 si no hay nada. */
static int cuadro(struct wpage *p, uint64_t now)
{
    int que = 0;
    int lx, ly; lv_de(p, &lx, &ly);                                      /* SOMA_1338: con la pagina ampliada con los dedos, para la pagina solo se desplaza la ventana de colocar */
    if (lx != p->cd_sx || ly != p->cd_sy) que |= 1;
    if (p->cd_vx != p->sx - lx || p->cd_vy != p->sy - ly || p->cd_pin != wp_pinza_pc) que |= 32;      /* visualViewport */
    if (p->resized) que |= 2;
    if (p->cd_mira && p->gen != p->cd_gen) que |= 4;
    if (p->doc->nrodo) que |= 8;
    if (p->tp_oye && (p->tp_n != wn_apuntes || (!p->tp_p && p->t_pinta) || (p->tp_oye > 1 && p->gen != p->cd_gen))) { que |= 16; p->tp_n = wn_apuntes; p->tp_p = p->t_pinta != 0; }   /* SOMA_1001 */
    if (!que && !p->cd_pedido) return -1;
    if (now - p->cd_t < 16) return (int)(16 - (now - p->cd_t));
    p->cd_t = now; p->cd_sx = lx; p->cd_sy = ly; p->cd_vx = p->sx - lx; p->cd_vy = p->sy - ly; p->cd_pin = wp_pinza_pc; p->cd_gen = p->gen; p->cd_pedido = 0; p->resized = 0; p->forced = 0;
    wjs_cuadro(p->js, que);
    if (!p->dead && !p->nav_pending && p->doc && p->need_style && p->layout_dur < (!p->carga_lim && p->phase == WP_IDLE ? 16u : 8u)) { uint64_t t0 = now_ms(); relayout(p, 0); p->layout_dur = (uint32_t)(now_ms() - t0); }   /* lo que cambio el cuadro se ve en este cuadro */
    if (!p->cd_pedido) return 1;
    const uint64_t d = now_ms() - now; return d < 15 ? (int)(16 - d) : 1;    /* SOMA_1136: 16 ms desde que empezo este, no desde que acaba: una animacion que tarda 13 en dibujarse iba a 34 por segundo */
}
/* SOMA_980_MEMORIA: los nodos que la pagina tiene apuntados */
static void mem_protege(void *ud)
{
    struct wpage *p = (struct wpage *)ud; struct wnode *const N[] = { p->focus, p->llena_de, p->hover, p->destino, p->activo, p->rango, p->dd_sel, p->script_wait, p->fdrag, p->rat_en, p->rat_bajo, p->rat_cap, p->bar_n, p->pide_archivo, p->lay ? p->lay->hover : 0, p->lay ? p->lay->focus : 0, p->lay ? p->lay->fecha_n : 0 };
    for (unsigned i = 0; i < sizeof N / sizeof *N; i++) wd_protege(p->doc, N[i]);
    for (int i = 0; i < 64; i++) { if (i < p->njsimg) wd_protege(p->doc, p->jsimg[i]); if (i < p->dynq_n) wd_protege(p->doc, p->dynq[(p->dynq_h + i) & 63]); }   /* SOMA_1004: los que ya se han sacado de la cola pueden estar liberados */
    for (int i = 0; i < p->nanev; i++) wd_protege(p->doc, p->anev[i].n);   /* SOMA_1004: avisos de animacion por dar (weather.com) */
    for (int i = 0; i < SUB_MAX; i++) if (g_sub[i].d == p->doc) wd_protege(p->doc, g_sub[i].n);
    wjs_protege(p->js); wl_protege(p->lay); marcos_protege(p);
}
static void memoria(struct wpage *p) { if (p->doc && p->lay && p->js && !p->need_style && !p->in_script && !p->an_maq && !p->styles_pending && wd_por_reciclar(p->doc)) wd_recicla(p->doc, mem_protege, p); }
/* SOMA_1302: con scripts en cola no se colocaba nada hasta el ultimo: la pagina llevaba segundos cambiada y se seguia viendo la de antes. De vez en cuando, y sin pasar de una sexta parte del tiempo */
static void ve_viendo(struct wpage *p)
{
    if (!p->need_style || !p->lay || !p->doc || p->oculta || p->styles_pending || p->in_script || p->dead) return;
    const uint64_t t0 = now_ms(), falta = p->layout_dur * 5u > 200 ? p->layout_dur * 5u : 200; if (t0 - p->last_layout_ms < falta) return;
    relayout(p, 0); p->layout_dur = (uint32_t)(now_ms() - t0);
}
static int wp_tick0(struct wpage *p, uint64_t now)
{
    int next = 120; wn_dueno = p;
    if (!p->t_pinta && p->doc && p->lay && !p->oculta && p->phase != WP_FETCH && wl_hay_texto(p->lay)) p->t_pinta = now;   /* SOMA_1001 */
    if (p->dead) return 1000;
#if SOMA_WEB_ASYNC_IMAGES
    /* El boton STOP de browser.c escribe p->stop directamente. */
    if (p->stop && soma151_busy(p)) soma151_cancel();
#endif
    if (p->nav_at && now >= p->nav_at) { p->nav_at = 0; p->nav_pending = 1; }
    if (!p->focus && !p->user_acted && p->af_until && now < p->af_until && now >= p->af_next && !p->in_script && p->lay) { p->af_next = now + 250; apply_autofocus(p); }   /* SOMA_188 */
    if (p->nav_pending) { flush_nav(p); return 1; }
    if (p->doc && !p->in_script) {                                 /* SOMA_964_ANIMACIONES */
        p->an_nueva = 0; int t = p->oculta ? -1 : an_paso(p, now); if (t >= 0 && t < next) next = t;
        if (p->nanev) { an_dispara(p); next = 1; if (p->dead) return 1; if (p->nav_pending) { flush_nav(p); return 1; } }
    }
    if (p->trae && !p->marco_de) { const int f = fondo_gira(p); if (f == 1) return 1; if (f && next > 8) next = 8; }      /* SOMA_1332 */
    int scripting = 0;
    int netwait = 0;
    /* SOMA_993: mientras a la pagina le queden scripts suyos listos, van ellos primero (los insertados llegan por la red; Bing contaba con ello) */
    if (p->dynq_n > 0 && p->doc && !p->in_script && p->js && !(p->script_phase && !p->stop && !p->script_wait)) {  /* SOMA_152C: scripts insertados por JS, por turnos */
        int r = dyn_scripts_pump(p, 25);
        if (p->nav_pending) { flush_nav(p); return 1; }
        if (r == 1) { ve_viendo(p); return 1; }
        if (r == 2) netwait = 1;                              /* SOMA_152D: en la red: seguir con lo demas */
    }
    if (p->script_phase && p->doc && !p->in_script && !(p->fondo && p->oculta)) {         /* SOMA_1332: los de una abierta por detras, cuando se vea. SOMA_152B: scripts por turnos de ~25 ms */
        if (!p->stop && run_scripts_budget(p, 25)) {
            if (p->nav_pending) { flush_nav(p); return 1; }
            scripting = !p->script_wait && !p->mod_esp;           /* quedan: las imagenes siguen cargando en paralelo. SOMA_999: si solo se espera a la red, lo demas sigue (temporizadores, respuestas y pintado) */
        } else {
            p->script_phase = 0;
            if (p->nav_pending) { flush_nav(p); return 1; }
            if (!p->stop) scripts_finish(p);
            if (p->img_dirty || p->img_relayout_due) { p->img_dirty = 0; relayout(p, 0); }
#if SOMA_WEB_PERF_LOG
            kprint("[web152] scripts terminados: total="); kprint_dec((uint32_t)(now_ms() - p->load_t0)); kprint("ms\n");
#endif
            load_done_status(p, p->script_status, 0);
            return 1;
        }
    }
    if (p->msj && pag_reparte(p)) { next = 1; if (p->dead) return 1; if (p->nav_pending) { flush_nav(p); return 1; } }   /* SOMA_984 */
    /* SOMA_1302_PARONES: respuestas de la red, temporizadores y cuadro iban seguidos en el mismo turno, y tres tareas de un cuarto de segundo eran un paron de tres cuartos. Tras una larga,
     * la siguiente cede una vez, y entre medias se coloca, se pinta y se atiende a la mano */
    const uint64_t t_tarea = now_ms();
#define CEDE(b) (now_ms() - t_tarea >= 12 && !(p->cede & (b)) ? (p->cede |= (b), 1) : (p->cede &= (uint8_t)~(b), 0))
    { int e = red_pump(p, scripting); p->red_viva = e >= 0; if (e >= 0 && e < next) next = e; if (p->dead) return 1; if (p->nav_pending) { flush_nav(p); return 1; } }   /* SOMA_960_FETCH */
    if (!p->in_script && !scripting) { int e = llena_paso(p); if (p->dead) return 1; if (e >= 0 && e < next) next = e; }      /* SOMA_1037 */
    if (p->js && p->doc && !p->in_script && !scripting) { medio_nuevos(p); if (p->dead) return 1; int e = medio_sondas(p); if (e >= 0 && e < next) next = e; if (p->dead) return 1; }   /* SOMA_1032_VIDEO */
    if (p->doc) { int e = dib_gira(p); if (e >= 0 && e < next) next = e; }      /* SOMA_1119 */
    { int e = gua_gira(); if (e >= 0 && e < next) next = e; }                   /* SOMA_1121_GUARDA */
    if (p->js && p->doc && !p->in_script) { int e = medio_bombea(p); if (e >= 0 && e < next) next = e; }
    if (!scripting && p->js && !p->in_script && p->doc && ((p->cede & 2) || CEDE(1))) next = 1;      /* si el cuadro ha cedido, va el primero */
    else if (!scripting && p->js && !p->in_script && p->doc) {
        int ran = 0; p->forced = 0; int t = wjs_pump(p->js, now, &ran);
        if (t >= 0 && t < next) next = t;
        if (p->nav_pending) { flush_nav(p); return 1; }
    }
    if (!scripting && p->doc && p->styles_pending) { if (css_listas(p)) { p->styles_pending = 0; relayout(p, 1); } else { wdl_pump(); if (next > 4) next = 4; } }
    if (!scripting && p->doc && p->js && !p->in_script && !p->oculta && CEDE(2)) next = 1;
    else if (!scripting && p->doc && p->js && !p->in_script && !p->oculta) { int t = cuadro(p, now); if (t >= 0 && t < next) next = t; if (p->dead) return 1; if (p->nav_pending) { flush_nav(p); return 1; } }   /* SOMA_962_VISTA (el "resize" sale de ahi) */
    /* SOMA_1297_RITMO: mientras carga, tres veces lo que cuesta colocar, para que la carga avance; ya cargada, una; y si es la respuesta a la mano, nada */
    const int cargada = !p->carga_lim && p->phase == WP_IDLE; uint32_t gap = now - p->t_mano < 400 ? 1 : cargada ? p->layout_dur : p->layout_dur * 3; if (gap < 16 && now - p->t_mano >= 400) gap = 16;
    if (scripting) ve_viendo(p);                                  /* SOMA_152B: se maqueta al acabar los scripts */
    else if (p->oculta && p->phase == WP_IDLE && p->lay) { }          /* SOMA_984: lo que no se ve no se maqueta hasta que se vea (o lo pregunte el script) */
    else if (p->doc && p->need_style && now - p->last_layout_ms >= gap) {
        uint64_t t0 = now_ms(); relayout(p, 0); p->layout_dur = (uint32_t)(now_ms() - t0);
    } else if (p->need_style) { int f = (int)(gap - (uint32_t)(now - p->last_layout_ms)); if (f < 1) f = 1; if (f > 10) f = 10; if (f < next) next = f; }
#if SOMA_WEB_ASYNC_IMAGES
    /* Una respuesta antigua puede terminar cuando la pagina nueva no tiene imagenes. */
    if (__atomic_load_n(&soma151_io.state, __ATOMIC_ACQUIRE) == SOMA151_READY &&
        (soma151_io.owner != p || soma151_io.ticket.generation != soma151_generation || p->img_pending == 0))
        (void)soma151_collect(p);
#endif
    if (!scripting) memoria(p);                                    /* SOMA_980 */
    if (img_events(p, now)) next = 1;                              /* SOMA_346_NAVEGADOR_RENDER */
    if (p->carga_lim && p->js && p->doc && !p->in_script && !scripting) { carga_mira(p, now); if (p->dead) return 1; if (p->nav_pending) { flush_nav(p); return 1; } if (p->carga_lim && next > 16) next = 16; }
#if defined(SOMA_DL)
    if (p->doc && p->css && !p->stop && !p->img_pending) {        /* SOMA_992: las fuentes solo se pedian si quedaban imagenes: sin ellas no llegaban nunca */
        fonts_scan(p); if (dl_font_inflight(p)) { wdl_pump(); (void)dl_collect(p); if (next > 2) next = 2; }
    }
#endif
    if (p->crudas > 0 && p->doc && !p->stop && !p->lay_busy) foto_saca(p);      /* SOMA_1325 */
    if (p->doc && p->img_pending > 0 && !p->stop) {
        int did = 0;
        for (int k = 0; k < SOMA_WEB_IMAGES_PER_TICK && p->img_pending > 0; k++) did |= img_load_one(p);
        /* SOMA_152B: solo hace falta volver a maquetar si llego (o fallo) una imagen cuyo tamano natural uso la maquetacion.
         * Las que ya tenian ancho y alto fijados (lo habitual en portales: <img width height> o CSS) solo se repintan. */
        for (int i = 0; i < p->nimg; i++) if (p->imgs[i].size_dep && (p->imgs[i].state == 2 || p->imgs[i].state == 3)) { p->imgs[i].size_dep = 0; p->img_relayout_due = 1; }
        uint64_t since_layout = now >= p->last_img_layout ? now - p->last_img_layout : 0;
        struct soma150_image_progress pr = soma150_progress(did, p->img_pending, p->img_dirty, since_layout, p->layout_dur);
        if (did) {
            if (!scripting) { p->phase = WP_IMAGES; char m[64] = "Cargando imagenes ("; int k = 19; k += wu_itoa(p->img_pending - p->img_waiting > 0 ? p->img_pending - p->img_waiting : 0, m + k); m[k++] = ')'; m[k] = 0; set_status(p, WPS_BUSY, m); }
            if (scripting) { if (p->img_relayout_due) p->img_dirty = 1; }   /* SOMA_152B: maquetar al acabar los scripts */
            else if (p->img_relayout_due) {
                if (pr.reflow_now) { p->last_img_layout = now_ms(); p->img_dirty = 0; relayout(p, 0); }
                else p->img_dirty = 1;  /* agrupar maquetaciones; los bitmaps ya cargados son visibles en paint */
            }
            next = 1;
        }
        /* La maquetacion puede descubrir nuevas imagenes; comprobar el estado
         * actualizado, no solo la instantanea previa a relayout(). */
#if SOMA_WEB_ASYNC_IMAGES
        /* Una peticion en vuelo no implica que se hayan acabado las imagenes. */
        int io_busy = soma151_busy(p);
        if (io_busy && next > 16) next = 16;
#elif defined(SOMA_DL)
        int io_busy = dl_busy(p);                                 /* SOMA_343_DESCARGAS: descargas en vuelo: volver pronto a darles turno */
        if (io_busy && next > 2) next = 2;
#else
        int io_busy = 0;
#endif
        if ((p->img_pending == 0 || (!did && !io_busy)) && p->phase == WP_IMAGES) { p->phase = WP_IDLE;
            if (pr.reflow_finish) relayout(p, 0); /* sin segunda maquetacion cuando termino la ultima imagen */
            p->img_dirty = 0;
            { char m[112] = "Listo - imagenes: "; uint32_t k = 18; k += (uint32_t)wu_itoa(p->img_ok, m + k); wu_copy(m + k, " ok, ", sizeof m - k); k = wu_strlen(m); k += (uint32_t)wu_itoa(p->img_fail, m + k); wu_copy(m + k, " fallan", sizeof m - k);
              if (p->img_fail && p->img_why[0]) { k = wu_strlen(m); wu_copy(m + k, " (", sizeof m - k); k += 2; wu_copy(m + k, p->img_why, sizeof m - k); k = wu_strlen(m); if (k + 2 < sizeof m) { m[k++] = ')'; m[k] = 0; } }
              set_status(p, p->img_fail ? WPS_BUSY : WPS_OK, m); } }
    }
    if (p->doc && p->nimg > 0) {                              /* SOMA_180: fotograma actual de las imagenes animadas visibles */
        int changed = 0, any = 0;
        for (int i = 0; i < p->nimg && !any; i++) any = p->imgs[i].state == 2 && p->imgs[i].frames > 1;
        if (any || !p->img_scan_key) img_scan(p);                   /* SOMA_981: o un fondo SVG que hay que dibujar mas grande */
        for (int i = 0; i < p->nimg; i++) {
            struct wp_img *e = &p->imgs[i]; if (e->state != 2 || e->frames < 2 || !e->delay || !e->total_ms) continue;
            if (p->viv_on && !vivo_cerca(p, (uint32_t)i + 1)) continue;      /* SOMA_1113: se sabe donde se ha pintado, y no es a la vista */
            if (p->lay && e->dist > 200 && e->dist < WP_FAR) continue;   /* fuera de la vista: no gasta repintados (WP_FAR = fondo CSS: posicion desconocida) */
            uint32_t t = (uint32_t)(now % e->total_ms), acc = 0; int f = 0;
            for (; f < e->frames - 1; f++) { acc += e->delay[f]; if (t < acc) break; }
            if (f >= e->frames - 1) acc = e->total_ms;
            if (f != e->cur) { e->cur = f; changed = 1; vivo_cambia(p, (uint32_t)i + 1); }
            int wait = (int)(acc - t); if (wait < 8) wait = 8;
            if (wait < next) next = wait;
        }
        if (changed) p->anim_tick++;
    }
    if (p->focus && (is_text_ctl(p->focus) || (p->lay && p->lay->cur_b)) && now - p->caret_t >= 530) { p->caret_t = now; p->caret_on = !p->caret_on; if (p->lay) p->lay->caret_on = p->caret_on; }
    if (p->nav_at && (int)(p->nav_at - now) < next) next = (int)(p->nav_at - now) > 0 ? (int)(p->nav_at - now) : 1;
    if (p->an_nueva && next > 16) next = 16;                  /* SOMA_964: ha empezado alguna */
    if (netwait && next > 4) next = 4;                        /* SOMA_152D: volver pronto a recoger la descarga */
    if ((p->script_wait || p->mod_esp) && next > 4) next = 4;
    /* SOMA_1004: un rato sin nada que hacer y sin nadie tocando: se recoge la memoria de los scripts ahora y no en medio de un gesto */
    if (!scripting && next >= 60 && p->js && !p->in_script && !p->script_phase && !p->carga_lim && now - p->t_mano > 1500 && now - p->t_ocio > 4000) { p->t_ocio = now; wjs_ocio(p->js); }
    return scripting ? 1 : next;
}

/* SOMA_818_SELECCION */
/* SOMA_819_CAMPOS: dentro de un campo de texto con el foco, la seleccion es la del campo: arrastrar, doble clic (palabra), triple
 * clic y Ctrl+A (todo el campo) */
static int campo_bajo(struct wpage *p, struct wnode *f, int px, int py)
{
    int x, y, w, h;
    return f && is_text_ctl(f) && p->lay && wl_node_rect(p->lay, f, &x, &y, &w, &h) && px >= x && px < x + w && py >= y && py < y + h;
}
static int palabra_ch(const char *t, int i) { unsigned char c = (unsigned char)t[i]; return c >= 0x80 || (c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_'; }
static int sel_campo(struct wpage *p, int kind, int px, int py)
{
    struct wnode *f = p->focus;
    if (kind == WSEL_START) p->fdrag = 0;
    if (kind == WSEL_EXTEND && p->fdrag && p->fdrag == f) {
        int c = caret_from_click(p, f, px, py);
        if (c == f->sel) return 1;
        f->sel = c; wl_campo_ve(f); caret_reset(p); return 1;
    }
    if (!f || !is_text_ctl(f)) return 0;
    if (wl_tipo_fecha(f)) return campo_bajo(p, f, px, py) || kind == WSEL_ALL;
    const char *t = wl_ctl_text(f); int len = (int)wu_strlen(t);
    if (kind == WSEL_ALL) { f->sel_anc = 1; f->sel = len; if (!len) f->sel_anc = 0; caret_reset(p); return 1; }
    if (!campo_bajo(p, f, px, py)) return 0;
    if (kind == WSEL_START) { p->fdrag = f; f->sel_anc = f->sel + 1; return 1; }   /* el clic ya puso el cursor */
    if (kind == WSEL_WORD) {
        int c = f->sel < 0 ? 0 : f->sel > len ? len : f->sel, a = c, b = c;
        if (es_clave(f)) { a = 0; b = len; }                     /* en una contrasena, todo (Chrome igual) */
        else if ((c < len && palabra_ch(t, c)) || (c > 0 && palabra_ch(t, c - 1))) {
            if (!(c < len && palabra_ch(t, c))) a = b = c - 1;
            while (a > 0 && palabra_ch(t, a - 1)) a--;
            while (b < len && palabra_ch(t, b)) b++;
        } else if (c < len) b = utf8_next(t, len, c);
        f->sel_anc = a + 1; f->sel = b; p->fdrag = f; caret_reset(p); return 1;
    }
    if (kind == WSEL_PARA) {                                     /* la linea (en un area de texto) o el campo entero */
        int c = f->sel < 0 ? 0 : f->sel > len ? len : f->sel, a = 0, b = len;
        if (f->tag == WT_TEXTAREA) { a = line_start(t, c); b = line_end(t, len, c); }
        f->sel_anc = a + 1; f->sel = b; p->fdrag = f; caret_reset(p); return 1;
    }
    return 0;
}
int wp_sel(struct wpage *p, int kind, int px, int py)
{
    if (p->marco_foco) { int dx, dy; struct wpage *c = wp_foco(p, &dx, &dy); if (c != p) return wp_sel(c, kind, px - dx, py - dy); }   /* SOMA_991 */
    if (!p || !p->lay || p->lay_busy) return 0;
    if (p->rat_no && kind != WSEL_ALL && kind != WSEL_CLEAR) return 0;   /* SOMA_970: la pagina se ha quedado con el raton (o es un texto que no se selecciona) */
    if (sel_campo(p, kind, px, py)) { (void)wl_sel(p->lay, WSEL_CLEAR, 0, 0); return 1; }   /* SOMA_819_CAMPOS */
    /* SOMA_969_EDITAR: el script ve la misma seleccion (getSelection, selectionchange) y, en lo editable, el cursor va donde se pulsa */
    struct wdoc *d = p->doc; struct wnode *ed = p->focus ? wl_editable(p->focus) : 0; int r;
    if (kind == WSEL_ALL && ed) { d->rsel.n[0] = d->rsel.n[1] = ed; d->rsel.o[0] = 0; d->rsel.o[1] = 0; for (struct wnode *c = ed->first; c; c = c->next) d->rsel.o[1]++; d->rsel_hay = 1; d->rsel_atras = 0; wd_rsel_viva(d); wl_sel_del_dom(p->lay); d->sel_an = 0; r = 1; }
    else {
        r = wl_sel(p->lay, kind, px, py); int otra = wl_sel_al_dom(p->lay);
        if (kind == WSEL_START) {
            uint32_t off = 0; struct wnode *h = wl_hit(p->lay, px, py, 0, 0), *n = h && wl_editable(h) ? wl_punto(p->lay, px, py, 0, &off) : 0;
            if (n && (!d->rsel_hay || d->rsel.n[0] != n || d->rsel.o[0] != off)) { d->rsel.n[0] = d->rsel.n[1] = n; d->rsel.o[0] = d->rsel.o[1] = off; d->rsel_hay = 1; d->rsel_atras = 0; wd_rsel_viva(d); otra = 1; }
        }
        if (d->rsel_hay && !d->sel_on) wl_sel_del_dom(p->lay);
        caret_reset(p); if (!otra) return r;
    }
    if (p->js && !p->in_script) { (void)wjs_edita(p->js, 0, 0, 0, 0, 0, 0); flush_nav(p); }
    return r;
}
int wp_sel_text(struct wpage *p, char *out, uint32_t max)
{
    if (!out || !max) return 0;
    out[0] = 0;
    if (p && p->focus && is_text_ctl(p->focus)) {                /* SOMA_819_CAMPOS: lo seleccionado en el campo (nunca de una contrasena) */
        const char *t = wl_ctl_text(p->focus); int len = (int)wu_strlen(t), a, b;
        if (fsel(p->focus, len, &a, &b)) {
            if (es_clave(p->focus)) return 0;
            uint32_t n = (uint32_t)(b - a); if (n > max - 1) n = max - 1;
            memcpy(out, t + a, n); out[n] = 0; return (int)n;
        }
    }
    if (!p || !p->lay || p->lay_busy || !wl_sel_has(p->lay)) return 0;
    struct wb b = { 0, 0, 0, 0 };
    int n = wl_sel_text(p->lay, &b, max - 1);
    if (n > 0 && b.p) memcpy(out, b.p, (uint32_t)n); else n = 0;
    out[n] = 0; wb_free(&b);
    return n;
}

int wp_copia(struct wpage *p, char *out, uint32_t max)
{
    if (!out || !max) return 0;
    out[0] = 0;
    if (p && p->js && !p->in_script && !p->lay_busy) {              /* SOMA_969: evento copy: la pagina puede poner otra cosa */
        char *t = 0; if (wjs_edita(p->js, 2, p->focus, 0, 0, 0, &t) && t) { uint32_t n = wu_copy(out, t, max); while (n && ((unsigned char)out[n - 1] & 0xC0) == 0x80 && t[n]) out[--n] = 0; kfree(t); return (int)n; }
    }
    return wp_sel_text(p, out, max);
}

#include "fb.h"                                                   /* SOMA_826_PDF: pintar en un buffer propio */
/* SOMA_826_PDF: "Guardar como PDF". La pagina se maqueta al ancho del papel y se pinta trozo a trozo (i: el trozo, de alto
 * `alto`) en buf. i < 0: vuelve al tamano de antes. Devuelve el alto del documento (o -1) */
int wp_imprime(struct wpage *p, int ancho, int alto, int i, uint32_t *buf)
{
    static int vw0, vh0, sy0, activo;
    if (!p) return -1;
    if (i < 0) { if (activo) { wp_set_viewport(p, vw0, vh0); p->sy = sy0; activo = 0; } return 0; }
    if (!activo) { vw0 = p->vw; vh0 = p->vh; sy0 = p->sy; activo = 1; }
    wp_set_viewport(p, ancho, alto);
    p->forced = 0; ensure_layout(p);
    if (!p->lay || p->lay_busy || !buf) return -1;
    fb_target_begin(buf, (uint32_t)ancho, (uint32_t)alto);
    fb_fill_rect(0, 0, (uint32_t)ancho, (uint32_t)alto, 0x00FFFFFF);
    wl_paint(p->lay, 0, 0, ancho, alto, 0, i * alto);
    fb_target_end();
    return p->lay->doc_h;
}

/* SOMA_828_IA: el texto de la pagina para preguntar a SOMA */
static int texto_de(struct wpage *p, char *out, uint32_t max, int lectura, int y0, int y1)
{
    if (!out || !max) return 0;
    out[0] = 0;
    if (!p || !p->lay || p->lay_busy) return 0;
    struct wb b = { 0, 0, 0, 0 };
    int n = y1 > y0 ? wl_texto_tramo(p->lay, &b, max - 1, y0, y1) : wl_texto_vis(p->lay, &b, max - 1, lectura);
    if (n > 0 && b.p) memcpy(out, b.p, (uint32_t)n); else n = 0;
    out[n] = 0; wb_free(&b);
    return n;
}
int wp_texto(struct wpage *p, char *out, uint32_t max, int lectura) { return texto_de(p, out, max, lectura, 0, 0); }
int wp_texto_tramo(struct wpage *p, char *out, uint32_t max, int y0, int y1) { return texto_de(p, out, max, 0, y0, y1); }   /* SOMA_1024_AGENTE */

#include "web_elems.inc"   /* SOMA_1023_ELEMENTOS */

/* SOMA_830_BUSCAR: buscar en la pagina; lleva la vista a la coincidencia actual si no se ve. Devuelve cuantas */
int wp_busca(struct wpage *p, const char *q, int dir, int *total, int *actual)
{
    if (total) *total = 0;
    if (actual) *actual = 0;
    if (!p || !p->lay || p->lay_busy) return 0;
    int x = -1, y = -1;
    int n = wl_busca(p->lay, q, dir, p->sy, total, actual, &x, &y);
    if (n && y >= 0 && (y < p->sy + 30 || y > p->sy + p->vh - 60)) {
        int m = wp_doc_height(p) - p->vh; if (m < 0) m = 0;
        int sy = y - p->vh / 3; if (sy < 0) sy = 0; if (sy > m) sy = m;
        p->sy = sy; wp_scroll_by(p, 0, 0);
    }
    return n;
}

/* ------------------------------------------------------------ SOMA_831_PRIVADO: el modo privado
 * Al entrar se aparta lo que la navegacion normal tenia (cookies y localStorage/sessionStorage) y se empieza sin nada; al salir se
 * tira lo de la sesion privada y vuelve lo apartado. La cache de subrecursos se vacia al entrar y al salir (no debe servir para
 * reconocer al usuario de un lado a otro). Mientras dura, websvc no entrega copias al nucleo (wp_es_privado). */
static uint8_t *g_priv_ck; static uint32_t g_priv_ckn;
static struct wb g_priv_st;
static int g_priv;
int wp_es_privado(void) { return g_priv; }
int wp_privado(struct wpage *p, int on)
{
    on = on ? 1 : 0;
    if (on == g_priv) return g_priv;
    if (on) {
        /* SOMA_943_PRIVADO_SEGURO: solo se borra lo normal si quedo guardado entero (cookies y almacenamiento). Antes, sin memoria
         * para la copia, se entraba igual: se borraban las cookies normales y al salir no habia nada que devolver. */
        { uint32_t n = wn_cookie_export(0, 0); g_priv_ck = (uint8_t *)kmalloc(n); g_priv_ckn = g_priv_ck ? wn_cookie_export(g_priv_ck, n) : 0; }
        memset(&g_priv_st, 0, sizeof g_priv_st);
        if (g_priv_ckn) wp_store_export(p, &g_priv_st);
        if (!g_priv_ckn || g_priv_st.err) {
            if (g_priv_ck) kfree(g_priv_ck);
            g_priv_ck = 0; g_priv_ckn = 0; wb_free(&g_priv_st);
            return g_priv;                                             /* sigue en normal: quien llama ve que no entro */
        }
        wn_cookie_clear(); store_clear(&g_local); if (p && p->ss) store_clear(p->ss);
    } else {
        wn_cookie_clear(); store_clear(&g_local); if (p && p->ss) store_clear(p->ss);
        if (g_priv_ck) { if (g_priv_ckn) (void)wn_cookie_import(g_priv_ck, g_priv_ckn); kfree(g_priv_ck); g_priv_ck = 0; g_priv_ckn = 0; }
        if (p && !g_priv_st.err && g_priv_st.p) (void)wp_store_import(p, g_priv_st.p, g_priv_st.len);
        wb_free(&g_priv_st);
    }
#if defined(SOMA_WEBSVC)
    whc_clear();                                                       /* la cache solo existe en el proceso del motor */
#endif
    g_store_gen++;
    g_priv = on;
    return g_priv;
}
