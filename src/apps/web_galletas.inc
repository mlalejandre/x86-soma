/* SOMA_961_GALLETAS: el tarro de cookies (incluido en web_net.c). El de antes guardaba 96 en total, con nombre de hasta 47 caracteres y
 * valor de hasta 255 (lo que pasaba se cortaba sin avisar), y mandaba como mucho 900 bytes: la sesion de Claude, ChatGPT, Google o
 * Microsoft no cabia y no se podia entrar. Ahora: 180 por sitio y 2000 en total, 4096 bytes cada una, caducidad, SameSite, prefijos
 * __Secure- y __Host-, y el orden de la norma (RFC 6265bis). */
#define GAL_MAX 2000
#define GAL_POR_SITIO 180
#define GAL_BYTES (768u << 10)
#define GAL_MAGIA 0x314C4147u                      /* "GAL1": formato de la copia que guarda el nucleo */
enum { GF_SOLOHOST = 1, GF_SEGURA = 2, GF_HTTP = 4, GF_NONE = 8, GF_LAX = 16, GF_STRICT = 32 };
struct galleta { char *t; uint16_t ln, lv, lh, lp; int64_t caduca, creada, usada; uint8_t f; };   /* t = nombre\0valor\0host\0ruta\0; caduca en s (0 = de sesion) */
static struct galleta *gal; static int gal_n, gal_cap; static uint32_t gal_bytes; static int64_t gal_orden;
static uint32_t jar_gen;                                                /* SOMA_203: cambia con cada cookie guardada o borrada */
__attribute__((weak)) uint64_t web_epoch_ms(void) { return 0; }        /* quien no tiene reloj: nada caduca */
#define G_N(g) ((g)->t)
#define G_V(g) ((g)->t + (g)->ln + 1)
#define G_H(g) ((g)->t + (g)->ln + (g)->lv + 2)
#define G_P(g) ((g)->t + (g)->ln + (g)->lv + (g)->lh + 3)

static int domain_match(const char *host, const char *dom, int hostonly)
{
    if (hostonly) return wu_streq(host, dom);
    uint32_t hl = wu_strlen(host), dl = wu_strlen(dom);
    if (hl < dl || !dl) return 0;
    if (!wu_streq(host + hl - dl, dom)) return 0;
    if (hl == dl) return 1;
    uint8_t ip[4]; return host[hl - dl - 1] == '.' && !web_ip_literal(host, ip);
}
static int path_match(const char *rp, const char *cp)
{
    uint32_t cl = wu_strlen(cp); if (!wu_strneq(rp, cp, cl)) return 0;
    return cl == 0 || cp[cl - 1] == '/' || rp[cl] == '/' || rp[cl] == 0 || rp[cl] == '?';
}
/* el sitio de un host: "a.b.claude.ai" -> "claude.ai", "www.bbc.co.uk" -> "bbc.co.uk". Sin la lista completa de sufijos: un pais (2
 * letras) con un segundo nivel de los de siempre cuenta como sufijo, y los alojamientos donde cada subdominio es de alguien distinto */
static const char *gal_sitio(const char *h)
{
    static const char *const SUF[] = { "github.io", "vercel.app", "netlify.app", "pages.dev", "workers.dev", "herokuapp.com", "web.app", "firebaseapp.com", "blogspot.com", "azurewebsites.net", "cloudfront.net", "appspot.com", "gitlab.io", "onrender.com", "fly.dev", 0 };
    static const char *const SEG[] = { "co", "com", "org", "net", "gov", "gob", "edu", "ac", "nom", "or", "ne", "go", "gouv", "mil", 0 };
    uint8_t ip[4]; if (web_ip_literal(h, ip)) return h;
    const char *p[4]; int n = 0; uint32_t l = wu_strlen(h);              /* donde empiezan las ultimas etiquetas */
    for (uint32_t i = l; i > 0 && n < 4; i--) if (h[i - 1] == '.') p[n++] = h + i;
    if (n < 2) return h;                                                  /* "localhost", "claude.ai" */
    int k = 1;
    for (int i = 0; SUF[i]; i++) if (wu_streq(p[1], SUF[i])) k = 2;
    if (k == 1 && wu_strlen(p[0]) == 2) for (int i = 0; SEG[i]; i++) { uint32_t s = wu_strlen(SEG[i]); if (wu_strneq(p[1], SEG[i], s) && p[1][s] == '.') k = 2; }
    if (k == 2 && n < 3) return h;
    return p[k];
}
int wn_mismo_sitio(const char *a, const char *b) { return wu_streq(gal_sitio(a), gal_sitio(b)); }
static int es_sufijo(const char *d) { char t[140]; if (!wu_find(d, ".")) return !wu_streq(d, "localhost"); t[0] = 'x'; t[1] = '.'; wu_copy(t + 2, d, sizeof t - 2); return gal_sitio(t) == t; }   /* "com", "co.uk", "github.io": no se puede poner una cookie para todos */

static void gal_quita(int i) { struct galleta *g = &gal[i]; gal_bytes -= (uint32_t)(g->ln + g->lv + g->lh + g->lp + 4); kfree(g->t); gal[i] = gal[--gal_n]; }
static int64_t gal_ahora(void) { return (int64_t)(web_epoch_ms() / 1000); }
static void gal_caducadas(void) { int64_t t = gal_ahora(); if (t) for (int i = gal_n - 1; i >= 0; i--) if (gal[i].caduca && gal[i].caduca <= t) gal_quita(i); }
static void gal_hueco(const char *host)                                  /* sitio para una mas: primero las caducadas, luego la que lleva mas sin usarse */
{
    gal_caducadas();
    for (;;) {
        int mia = 0, v = -1, vs = -1; const char *s = gal_sitio(host);
        for (int i = 0; i < gal_n; i++) { if (v < 0 || gal[i].usada < gal[v].usada) v = i; if (wu_streq(gal_sitio(G_H(&gal[i])), s)) { mia++; if (vs < 0 || gal[i].usada < gal[vs].usada) vs = i; } }
        if (mia >= GAL_POR_SITIO) gal_quita(vs); else if (gal_n >= GAL_MAX || gal_bytes > GAL_BYTES) gal_quita(v); else return;
    }
}
static int gal_mete(const char *n, uint32_t ln, const char *v, uint32_t lv, const char *h, const char *p, int f, int64_t caduca, int64_t creada, int64_t usada)
{
    uint32_t lh = wu_strlen(h), lp = wu_strlen(p);
    if (gal_n == gal_cap) { int c = gal_cap ? gal_cap * 2 : 64; struct galleta *q = (struct galleta *)kmalloc(sizeof *q * (uint32_t)c); if (!q) return 0; if (gal) { memcpy(q, gal, sizeof *q * (uint32_t)gal_n); kfree(gal); } gal = q; gal_cap = c; }
    struct galleta *g = &gal[gal_n]; g->t = (char *)kmalloc(ln + lv + lh + lp + 4); if (!g->t) return 0;
    char *o = g->t; memcpy(o, n, ln); o[ln] = 0; o += ln + 1; memcpy(o, v, lv); o[lv] = 0; o += lv + 1; memcpy(o, h, lh + 1); o += lh + 1; memcpy(o, p, lp + 1);
    g->ln = (uint16_t)ln; g->lv = (uint16_t)lv; g->lh = (uint16_t)lh; g->lp = (uint16_t)lp; g->f = (uint8_t)f; g->caduca = caduca; g->creada = creada; g->usada = usada;
    gal_n++; gal_bytes += ln + lv + lh + lp + 4; return 1;
}
void wn_cookie_clear(void) { soma151_http_lock(); while (gal_n) gal_quita(gal_n - 1); jar_gen++; soma151_http_unlock(); }
uint32_t wn_cookie_gen(void) { return jar_gen; }
/* SOMA_203: el tarro entero, para que el navegador aislado lo conserve si su proceso se cae. out = 0: cuanto ocupa. Al importar no se
 * cree nada: longitudes, caracteres y total se comprueban, y una entrada mala se salta. */
uint32_t wn_cookie_export(void *out, uint32_t max)
{
    soma151_http_lock();
    uint32_t n = 8, hd[2] = { GAL_MAGIA, (uint32_t)gal_n };
    for (int i = 0; i < gal_n; i++) n += 33u + (uint32_t)(gal[i].ln + gal[i].lv + gal[i].lh + gal[i].lp + 4);
    if (out && max >= n) {
        uint8_t *o = (uint8_t *)out; memcpy(o, hd, 8); o += 8;
        for (int i = 0; i < gal_n; i++) {
            struct galleta *g = &gal[i]; uint16_t l[4] = { g->ln, g->lv, g->lh, g->lp }; int64_t t[3] = { g->caduca, g->creada, g->usada }; uint32_t k = (uint32_t)(l[0] + l[1] + l[2] + l[3] + 4);
            memcpy(o, l, 8); memcpy(o + 8, t, 24); o[32] = g->f; memcpy(o + 33, g->t, k); o += 33 + k;
        }
    } else if (out) n = 0;
    soma151_http_unlock(); return n;
}
static int gal_texto_ok(const char *s, uint32_t n) { for (uint32_t i = 0; i < n; i++) if ((uint8_t)s[i] < 32 || s[i] == 127) return 0; return s[n] == 0; }
int wn_cookie_import(const void *in, uint32_t len)
{
    const uint8_t *d = (const uint8_t *)in; uint32_t hd[2], pos = 8;
    if (len < 8) return -1;
    memcpy(hd, d, 8); if (hd[0] != GAL_MAGIA || hd[1] > GAL_MAX) return -1;
    for (uint32_t i = 0; i < hd[1]; i++) { uint16_t l[4]; if (len - pos < 33) return -1; memcpy(l, d + pos, 8); uint32_t k = (uint32_t)l[0] + l[1] + l[2] + l[3] + 4; if (len - pos - 33 < k) return -1; pos += 33 + k; }
    if (pos != len) return -1;
    soma151_http_lock();
    while (gal_n) gal_quita(gal_n - 1);
    pos = 8;
    for (uint32_t i = 0; i < hd[1]; i++) {
        uint16_t l[4]; int64_t t[3]; memcpy(l, d + pos, 8); memcpy(t, d + pos + 8, 24); int f = d[pos + 32] & 63; const char *s = (const char *)d + pos + 33; pos += 33u + (uint32_t)l[0] + l[1] + l[2] + l[3] + 4;
        const char *v = s + l[0] + 1, *h = v + l[1] + 1, *p = h + l[2] + 1;
        if (l[0] + l[1] > 4096 || !l[2] || l[2] > 127 || !l[3] || l[3] > 1024 || p[0] != '/' || !gal_texto_ok(s, l[0]) || !gal_texto_ok(v, l[1]) || !gal_texto_ok(h, l[2]) || !gal_texto_ok(p, l[3]) || gal_bytes > GAL_BYTES) continue;
        if (t[1] > gal_orden) gal_orden = t[1] < (int64_t)1 << 60 ? t[1] : gal_orden;
        (void)gal_mete(s, l[0], v, l[1], h, p, f, t[0] < 0 ? 0 : t[0], t[1], t[2]);
    }
    jar_gen++; soma151_http_unlock(); return 0;
}
static void gal_recorta(const char **a, const char **b) { while (*a < *b && (**a == ' ' || **a == '\t')) (*a)++; while (*b > *a && ((*b)[-1] == ' ' || (*b)[-1] == '\t')) (*b)--; }
static int gal_attr(const char *a, const char *e, const char *n) { uint32_t l = wu_strlen(n); return (uint32_t)(e - a) >= l && wu_strnieq(a, n, l) && (a + l == e || a[l] == '=' || a[l] == ' '); }
static int64_t gal_fecha(const char *v, uint32_t n)                      /* "Wed, 21 Oct 2026 07:28:00 GMT" y las viejas "Wed, 21-Oct-26 ..." */
{
    char t[48]; uint32_t k = 0; int guiones = 0;
    for (uint32_t i = 0; i < n && k + 3 < sizeof t; i++) {
        if (v[i] == '-') { guiones++; t[k++] = ' '; if (guiones == 2 && i + 3 < n && v[i + 3] == ' ') { int d = v[i + 1] - '0'; t[k++] = d >= 7 ? '1' : '2'; t[k++] = d >= 7 ? '9' : '0'; } }
        else t[k++] = v[i];
    }
    t[k] = 0; return wn_http_fecha(t, k);
}
static void wn_cookie_store_impl(const char *url, const char *sc, int de_js)
{
    struct wn_url *u = (struct wn_url *)kmalloc(sizeof *u); if (!u) return;
    if (wn_url_parse(url, u) || !u->has_host) { kfree(u); return; }
    char host[128], ruta[1024]; int f = GF_SOLOHOST, https = wu_streq(u->scheme, "https"), borra = 0, con_ruta = 0; int64_t caduca = 0, edad_puesta = 0, t = gal_ahora();
    wu_copy(host, u->host, sizeof host); wu_copy(ruta, u->path, sizeof ruta); kfree(u);
    for (char *q = ruta; *q; q++) if (*q == '?') { *q = 0; break; }
    { char *sl = 0; for (char *q = ruta; *q; q++) if (*q == '/') sl = q; if (sl && sl != ruta) *sl = 0; else { ruta[0] = '/'; ruta[1] = 0; } }
    const char *p = sc, *e = p; while (*e && *e != ';') e++;
    const char *n0 = p, *n1 = p; while (n1 < e && *n1 != '=') n1++;
    const char *v0 = n1 < e ? n1 + 1 : p, *v1 = e; if (n1 == e) n1 = n0;                       /* "valor" sin "=": una cookie sin nombre */
    gal_recorta(&n0, &n1); gal_recorta(&v0, &v1);
    uint32_t ln = (uint32_t)(n1 - n0), lv = (uint32_t)(v1 - v0);
    if (ln + lv == 0 || ln + lv > 4096) return;
    for (const char *q = sc; q < e; q++) if (((uint8_t)*q < 32 && *q != '\t') || *q == 127) return;
    while (*e) {
        e++; const char *a = e; while (*e && *e != ';') e++;
        const char *z = e; gal_recorta(&a, &z); const char *v = a; while (v < z && *v != '=') v++;
        if (v < z) v++;
        gal_recorta(&v, &z);
        if (gal_attr(a, z, "domain")) {
            if (v < z && *v == '.') v++;
            char d[128]; if (v >= z || (uint32_t)(z - v) >= sizeof d) continue;
            wu_copyn(d, v, (uint32_t)(z - v), sizeof d); for (char *q = d; *q; q++) *q = (char)wu_lower(*q);
            if (!domain_match(host, d, 0)) return;
            if (es_sufijo(d)) { if (!wu_streq(host, d)) return; f |= GF_SOLOHOST; } else { wu_copy(host, d, sizeof host); f &= ~GF_SOLOHOST; }
        } else if (gal_attr(a, z, "path")) { if (v < z && *v == '/' && (uint32_t)(z - v) < sizeof ruta) wu_copyn(ruta, v, (uint32_t)(z - v), sizeof ruta); con_ruta = wu_streq(ruta, "/"); }
        else if (gal_attr(a, z, "max-age")) {
            int neg = v < z && *v == '-'; int64_t s = 0; const char *q = v + neg; if (q >= z || !wu_isdigit(*q)) continue;
            for (; q < z && wu_isdigit(*q); q++) if (s < 1000000000) s = s * 10 + (*q - '0');
            if (s > 400 * 86400) s = 400 * 86400;
            edad_puesta = 1; borra = neg || s == 0; caduca = t ? t + s : 0;
        } else if (gal_attr(a, z, "expires")) { if (!edad_puesta) { int64_t s = gal_fecha(v, (uint32_t)(z - v)); if (s || wu_findi(a, "1970")) { borra = s <= t || (!t && s < 1000000000); caduca = s; if (t && caduca > t + 400 * 86400) caduca = t + 400 * 86400; } } }
        else if (gal_attr(a, z, "secure")) f |= GF_SEGURA;
        else if (gal_attr(a, z, "httponly")) f |= GF_HTTP;
        else if (gal_attr(a, z, "samesite")) { f &= ~(GF_NONE | GF_LAX | GF_STRICT); f |= z - v == 4 && wu_strnieq(v, "none", 4) ? GF_NONE : z - v == 6 && wu_strnieq(v, "strict", 6) ? GF_STRICT : z - v == 3 && wu_strnieq(v, "lax", 3) ? GF_LAX : 0; }
    }
    if (de_js && (f & GF_HTTP)) return;
    if ((f & GF_SEGURA) && !https && !web_host_privado(host)) return;
    if ((f & GF_NONE) && !(f & GF_SEGURA)) f &= ~GF_NONE;
    if (ln >= 9 && wu_strnieq(n0, "__secure-", 9) && !((f & GF_SEGURA) && https)) return;
    if (ln >= 7 && wu_strnieq(n0, "__host-", 7) && !((f & GF_SEGURA) && https && (f & GF_SOLOHOST) && con_ruta)) return;
    int64_t creada = ++gal_orden;
    for (int i = 0; i < gal_n; i++) {
        struct galleta *g = &gal[i];
        if (g->ln == ln && !memcmp(G_N(g), n0, ln) && wu_streq(G_H(g), host) && wu_streq(G_P(g), ruta)) { if (de_js && (g->f & GF_HTTP)) return; creada = g->creada; gal_quita(i); break; }
    }
    if (borra) return;
    gal_hueco(host); (void)gal_mete(n0, ln, v0, lv, host, ruta, f, caduca, creada, t);
}
void wn_cookie_store(const char *url, const char *sc) { soma151_http_lock(); wn_cookie_store_impl(url, sc, 0); jar_gen++; soma151_http_unlock(); }
void wn_cookie_store_js(const char *url, const char *sc) { soma151_http_lock(); wn_cookie_store_impl(url, sc, 1); jar_gen++; soma151_http_unlock(); }
/* ctx: WN_GAL_*: desde donde sale la peticion */
static int wn_cookie_header_impl(const char *url, char *out, uint32_t max, int for_js, int ctx)
{
    out[0] = 0; struct wn_url *u = (struct wn_url *)kmalloc(sizeof *u); if (!u) return 0;
    if (wn_url_parse(url, u) || !u->has_host) { kfree(u); return 0; }
    gal_caducadas();
    int https = wu_streq(u->scheme, "https") || web_host_privado(u->host); uint32_t n = 0; int64_t t = gal_ahora(); int ult_l = 1 << 20; int64_t ult_c = -1;
    for (;;) {                                                             /* en orden: la ruta mas larga primero y, a igual ruta, la mas antigua */
        int m = -1;
        for (int i = 0; i < gal_n; i++) {
            struct galleta *g = &gal[i]; int l = g->lp;
            if (!(l < ult_l || (l == ult_l && g->creada > ult_c))) continue;
            if (m >= 0 && !(l > gal[m].lp || (l == gal[m].lp && g->creada < gal[m].creada))) continue;
            if (!domain_match(u->host, G_H(g), g->f & GF_SOLOHOST) || !path_match(u->path, G_P(g))) continue;
            if (((g->f & GF_SEGURA) && !https) || (for_js && (g->f & GF_HTTP))) continue;
            if (ctx == WN_GAL_AJENA && !(g->f & GF_NONE)) continue;
            if (ctx == WN_GAL_LLEGA && (g->f & GF_STRICT)) continue;
            if (ctx == WN_GAL_LLEGA_POST && !(g->f & GF_NONE) && ((g->f & (GF_LAX | GF_STRICT)) || t - g->usada > 120)) continue;
            m = i;
        }
        if (m < 0) break;
        struct galleta *g = &gal[m]; ult_l = g->lp; ult_c = g->creada;
        uint32_t need = (uint32_t)(g->ln + g->lv) + 4; if (n + need >= max) continue;                  /* no cabe: se salta esa, no todas */
        if (n) { out[n++] = ';'; out[n++] = ' '; }
        if (g->ln) { memcpy(out + n, G_N(g), g->ln); n += g->ln; out[n++] = '='; }
        memcpy(out + n, G_V(g), g->lv); n += g->lv; if (ctx != WN_GAL_LLEGA_POST) g->usada = t;
    }
    out[n] = 0; kfree(u); return (int)n;
}
int wn_cookie_header(const char *url, char *out, uint32_t max, int for_js) { soma151_http_lock(); int n = wn_cookie_header_impl(url, out, max, for_js, WN_GAL_PROPIA); soma151_http_unlock(); return n; }
int wn_cookie_header_ctx(const char *url, char *out, uint32_t max, int ctx) { soma151_http_lock(); int n = wn_cookie_header_impl(url, out, max, 0, ctx); soma151_http_unlock(); return n; }
