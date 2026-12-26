/* SOMA_1121_GUARDA (incluido en web_page.c): guardar lo que se ve (una foto, un video, lo que hay tras un enlace, la pagina si es ella misma un archivo) para el
 * navegador autonomo. Se baja en una corrutina: la pagina no se para. De una foto se prueba primero la grande: a donde lleva su enlace, la que la pagina
 * guarda para ampliar, la mayor de srcset y, si ninguna es una imagen, la que se ve. Al acabar lo deja en baja_pon, como un enlace de descarga: quien escribe
 * en el disco es la ventana, que vuelve a mirar que es */
#include "archivo_tipo.h"
#define GUA_MAX (28u << 20)                                              /* lo mas grande, al gestor de descargas, que va a trozos */
#define GUA_C 8
struct guarda { struct wpage *p; uint64_t t0; char *c[GUA_C], *ref; int nc, foto, perm, est; volatile int hecho, grande; volatile uint32_t van; char nom[120], mot[160], url[WN_URL_MAX]; struct wn_resp rs; struct at_info ti; };   /* est: 1 en la red, 2 acabado bien, 3 no se pudo */
static struct guarda *s_gua;
static void gua_cab(void *ud, int st, const char *h, uint32_t n, const char *u)
{
    struct guarda *g = (struct guarda *)ud; (void)u; if (st < 200 || st > 299) return;
    for (uint32_t i = 0; i + 16 < n; i++) if ((!i || h[i - 1] == '\n') && wu_strnieq(h + i, "content-length:", 15)) { uint64_t v = 0; for (i += 15; i < n && (h[i] == ' ' || wu_isdigit(h[i])); i++) if (h[i] != ' ' && v < 1000000000000ull) v = v * 10 + (uint64_t)(h[i] - '0'); if (v > GUA_MAX) g->grande = 1; break; }
}
static void gua_dat(void *ud, const char *d, uint32_t n) { (void)d; ((struct guarda *)ud)->van += n; }
static void gua_job(void *a)
{
    struct guarda *g = (struct guarda *)a; wu_copy(g->mot, "no se pudo bajar", sizeof g->mot);
    for (int i = 0; i < g->nc && !g->hecho; i++) {
        struct wn_req rq; memset(&rq, 0, sizeof rq); struct wn_vivo v = { g, gua_cab, gua_dat }; g->van = 0; g->grande = 0;
        rq.url = g->c[i]; rq.referer = g->ref; rq.timeout_ms = 20000; rq.sigue = 1; rq.max_body = GUA_MAX; rq.want_binary = 1; rq.vivo = &v; rq.aborta = &g->grande;
        rq.accept = g->foto == 1 ? "image/jpeg,image/png,image/gif,image/*;q=0.8" : "*/*"; rq.sec_dest = g->foto == 1 ? "image" : "document"; rq.sec_modo = g->foto == 1 ? "no-cors" : "navigate"; rq.top_level = g->foto != 1;
        wn_free(&g->rs); int rc = wu_startsi(g->c[i], "data:") ? load_data_url(g->c[i], &g->rs) : hc_fetch(&rq, &g->rs); struct wn_resp *r = &g->rs;
        if (rc != 0 && !r->status && !wu_startsi(g->c[i], "data:")) { wn_free(r); rc = hc_fetch(&rq, r); }      /* SOMA_1124: la conexion no ha llegado a hacerse: otra vez (boe.es deja colgada una de cada tres) */
        if (g->grande || (rc == 0 && r->corte == WN_CORTE_TAMANO)) { if (g->foto == 1) continue; wn_free(r); g->grande = 1; wu_copy(g->url, g->c[i], sizeof g->url); g->hecho = 1; return; }
        if (rc != 0 || !r->body || !r->len) { wu_copy(g->mot, r->err[0] ? r->err : "error de red", sizeof g->mot); continue; }
        if (r->status < 200 || r->status > 299) { wu_copy(g->mot, "la web contesta con el error ", sizeof g->mot); uint32_t l = wu_strlen(g->mot); l += (uint32_t)wu_itoa(r->status, g->mot + l); g->mot[l] = 0; continue; }
        if (r->corte) { wu_copy(g->mot, "llego a medias", sizeof g->mot); continue; }
        (void)at_mira((const uint8_t *)r->body, r->len, &g->ti);
        if (g->foto == 1 && g->ti.clase != AT_IMAGEN) { wu_copy(g->mot, "ahi no hay una imagen", sizeof g->mot); continue; }
        if (g->foto == 1 && i + 1 < g->nc && g->ti.w && g->ti.w < 100 && g->ti.h < 100) continue;      /* un icono: la siguiente */
        if (g->ti.clase == AT_WEB) { wu_copy(g->mot, "eso es una p\303\241gina web, no un archivo: \303\241brela y guarda desde ella", sizeof g->mot); continue; }
        if (!g->perm && (g->ti.clase == AT_PROGRAMA || g->ti.clase == AT_COMPRIMIDO)) { wu_copy(g->mot, "PERMISO", sizeof g->mot); wn_free(r); break; }
        wu_copy(g->url, r->final_url[0] ? r->final_url : g->c[i], sizeof g->url); g->hecho = 1; return;
    }
    wn_free(&g->rs); g->hecho = 2;
}
static void gua_suelta(void) { struct guarda *g = s_gua; if (!g) return; s_gua = 0; for (int i = 0; i < g->nc; i++) kfree(g->c[i]); kfree(g->ref); wn_free(&g->rs); kfree(g); }
static void gua_mas(struct guarda *g, struct wpage *p, const char *u)
{
    if (!u || !*u || g->nc >= GUA_C || wu_startsi(u, "blob:") || wu_startsi(u, "javascript:")) return;
    char *a = (char *)kmalloc(WN_URL_MAX); if (!a) return;
    if (wu_startsi(u, "data:")) { kfree(a); a = sdup(u); if (!a) return; } else { abs_url(p, u, a, WN_URL_MAX); { char *q = (char *)wu_strchr(a, '#'); if (q) *q = 0; } if (!wu_startsi(a, "http://") && !wu_startsi(a, "https://") && !wu_startsi(a, "file:")) { kfree(a); return; } }
    for (int i = 0; i < g->nc; i++) if (wu_streq(g->c[i], a)) { kfree(a); return; }
    g->c[g->nc++] = a;
}
/* la mayor de un srcset; ancho: lo que mide si lo dice */
static int gua_mayor(const char *ss, char *o, uint32_t cap)
{
    int m = -1; o[0] = 0;
    for (const char *s = ss; s && *s; ) {
        while (wu_isspace(*s) || *s == ',') s++;
        const char *u = s; while (*s && !wu_isspace(*s)) s++;
        uint32_t l = (uint32_t)(s - u); int fin = 0; while (l && u[l - 1] == ',') { l--; fin = 1; }
        if (!l) continue;
        int v = 0, w = 0; if (!fin) { while (wu_isspace(*s)) s++; while (wu_isdigit(*s) && v < 100000) v = v * 10 + (*s++ - '0'); w = *s == 'w'; while (*s && *s != ',') s++; }
        if (l < cap && !wu_strnieq(u, "data:", 5) && (w ? v : v ? v * 10 : 10) > m) { m = w ? v : v ? v * 10 : 10; wu_copyn(o, u, l, cap); if (!w) m = m > 90 ? 90 : m; }
    }
    return m < 100 ? 0 : m;
}
static const struct wnode *gua_enlace(const struct wnode *n) { for (int g = 0; n && g < 12; n = n->parent, g++) if (n->type == WN_ELEM && n->tag == WT_A && wd_attr(n, "href")) return n; return 0; }
static int gua_es_foto(const char *u) { static const char *const E[] = { ".jpg", ".jpeg", ".png", ".webp", ".gif", 0 }; uint32_t n = 0; while (u && u[n] && u[n] != '?' && u[n] != '#') n++; for (int i = 0; E[i]; i++) { uint32_t k = wu_strlen(E[i]); if (n > k && wu_strnieq(u + n - k, E[i], k)) return 1; } return 0; }
static int gua_archivo(const char *u)                                    /* la direccion acaba como un archivo, no como una pagina */
{
    static const char *const P[] = { "html", "htm", "php", "asp", "aspx", "jsp", "shtml", "com", "es", "org", "net", 0 };
    uint32_t n = 0; while (u && u[n] && u[n] != '?' && u[n] != '#') n++;
    uint32_t i = n; while (i && u[i - 1] != '.' && u[i - 1] != '/') i--;
    if (!i || u[i - 1] != '.' || n - i < 2 || n - i > 5) return 0;
    for (int k = 0; P[k]; k++) if (wu_strlen(P[k]) == n - i && wu_strnieq(u + i, P[k], n - i)) return 0;
    for (uint32_t k = i; k < n; k++) if (!((u[k] | 32) >= 'a' && (u[k] | 32) <= 'z') && !wu_isdigit(u[k])) return 0;
    return 1;
}
static const char *gua_medio(const struct wnode *n) { const char *s = wd_attr(n, "src"); for (const struct wnode *q = n->first; q && !(s && *s); q = q->next) if (q->type == WN_ELEM && q->tag == WT_SOURCE) s = wd_attr(q, "src"); return s && *s && !wu_startsi(s, "blob:") ? s : 0; }
static void gua_foto(struct guarda *g, struct wpage *p, const struct wnode *n)
{
    static const char *const A[] = { "data-full", "data-full-src", "data-zoom-image", "data-zoom", "data-large", "data-large_image", "data-hires", "data-highres", "data-original", "data-src", 0 };
    static char u[WN_URL_MAX]; const struct wnode *a = gua_enlace(n); const char *h = a ? wd_attr(a, "href") : 0; if (gua_es_foto(h)) gua_mas(g, p, h);
    { const char *m = a ? wd_attr(a, "m") : 0; const char *q = m ? wu_find(m, "\"murl\":\"") : 0; if (q) { uint32_t k = 0; for (q += 8; *q && *q != '"' && k + 1 < sizeof u; q++) if (*q != '\\') u[k++] = *q; u[k] = 0; gua_mas(g, p, u); } }      /* Bing: la foto de la que es la miniatura */
    for (int i = 0; A[i]; i++) { const char *v = wd_attr(n, A[i]); if (v && (gua_es_foto(v) || i < 8) && !wu_strchr(v, ' ')) gua_mas(g, p, v); }
    int m = gua_mayor(wd_attr(n, "srcset"), u, sizeof u); static char w[WN_URL_MAX];
    if (n->parent && n->parent->tag == WT_PICTURE) for (const struct wnode *q = n->parent->first; q; q = q->next) if (q->type == WN_ELEM && q->tag == WT_SOURCE) { const char *t = wd_attr(q, "type"); if (t && (wu_findi(t, "avif") || wu_findi(t, "heic") || wu_findi(t, "jxl"))) continue; int k = gua_mayor(wd_attr(q, "srcset"), w, sizeof w); if (w[0] && (k > m || !u[0])) { m = k; wu_copy(u, w, sizeof u); } }
    if (u[0] && m) gua_mas(g, p, u);
    gua_mas(g, p, wl_img_src(n)); gua_mas(g, p, wd_attr(n, "src"));
}
static int gua_caja(struct wpage *p, struct wnode *n, struct wlcaja *k, int *x0, int *y0, int *x1, int *y1)      /* lo que se ve de una foto o un video, si es bastante */
{
    if (n->type != WN_ELEM || (n->tag != WT_IMG && n->tag != WT_VIDEO && n->tag != WT_AUDIO) || !n->st || n->st->display == D_NONE || n->st->visibility || !wl_caja(p->lay, n, p->sx, p->sy, k) || k->w < 60 || k->h < (n->tag == WT_AUDIO ? 20 : 48)) return 0;
    *x0 = k->x > 0 ? k->x : 0; *y0 = k->y > 0 ? k->y : 0; *x1 = k->x + k->w < p->vw ? k->x + k->w : p->vw; *y1 = k->y + k->h < p->vh ? k->y + k->h : p->vh;
    if (*x1 - *x0 < 40 || *y1 - *y0 < (n->tag == WT_AUDIO ? 16 : 40)) return 0;
    const struct wnode *h = wl_hit(p->lay, (*x0 + *x1) / 2 + p->sx, (*y0 + *y1) / 2 + p->sy, 0, 0); if (!h) return 0;      /* tapada (un aviso encima) o recortada (un carrusel) */
    const struct wnode *a = n; for (int i = 0; a && i < 5; i++, a = a->parent) { if (a->type == WN_ELEM && a->tag == WT_BODY && a != n->parent) break; if (el_dentro(h, a)) return 1; }
    return 0;
}
static void gua_lista(struct el_ctx *c, struct wpage *p)                /* detras de lo que se pulsa: "i" una imagen, un video o un sonido que se puede guardar con GUARDA */
{
    int g = 0, k = 0; char u[WN_URL_MAX]; struct wb *o = c->o;
    for (struct wnode *n = p->doc->root; n && g < 60000 && k < 40 && o->len + 700 < c->max; n = wd_walk_next(n, 0), g++) {
        struct wlcaja q; int x0, y0, x1, y1; if (!gua_caja(p, n, &q, &x0, &y0, &x1, &y1)) continue;
        const char *s = n->tag == WT_IMG ? wl_img_src(n) : gua_medio(n), *v; if (!s || !*s || (n->tag == WT_IMG && src_is_placeholder(s))) continue;
        k++; wb_add(o, "i\t0\t"); wb_addint(o, (x0 + x1) / 2); wb_addc(o, '\t'); wb_addint(o, (y0 + y1) / 2); wb_addc(o, '\t'); wb_addint(o, q.w); wb_addc(o, '\t'); wb_addint(o, q.h); wb_addc(o, '\t');
        uint32_t l0 = o->len; static const char *const A[] = { "alt", "title", "aria-label", 0 };
        for (int i = 0; A[i] && o->len == l0; i++) if ((v = wd_attr(n, A[i])) && *v) el_pon(o, l0, v, wu_strlen(v), 90);
        const struct wnode *a = n->parent; for (int i = 0; a && i < 6 && o->len == l0; i++, a = a->parent) if (a->type == WN_ELEM && a->tag != WT_BODY) {
            if ((v = wd_attr(a, "aria-label")) && *v) el_pon(o, l0, v, wu_strlen(v), 90); else if (a->tag == WT_A || (a->name && wu_strieq(a->name, "figure"))) { el_texto(o, l0, a, 90); } }
        if (o->len == l0) { const char *b = s; for (const char *z = s; *z && *z != '?' && *z != '#' && !wu_startsi(s, "data:"); z++) if (*z == '/') b = z + 1; char w[64]; uint32_t l = 0; for (; *b && *b != '?' && *b != '#' && l < 60; b++) w[l++] = *b == '%' ? (char)hex_de(&b) : *b; if (!wu_startsi(s, "data:")) el_pon(o, l0, w, l, 60); }
        el_recorta(o, l0); wb_addc(o, '\t');
        if (n->tag == WT_IMG) {
            abs_url(p, s, u, sizeof u); struct wp_img *e = img_find(p, u, wu_hash(u, wu_strlen(u))); int m = gua_mayor(wd_attr(n, "srcset"), u, sizeof u);
            if (e && e->w > 0) { wb_addint(o, e->w); wb_addc(o, 'x'); wb_addint(o, e->h); if (m > e->w) { wb_add(o, ", la hay de "); wb_addint(o, m); wb_add(o, " de ancho"); } }
        } else wb_add(o, n->tag == WT_VIDEO ? "v\303\255deo" : "sonido");
        wb_addc(o, '\t'); if (!wu_startsi(s, "data:")) { abs_url(p, s, u, sizeof u); l0 = o->len; el_pon(o, l0, u, wu_strlen(u), 200); }
        wb_add(o, "\t\t\n");
    }
}
/* empieza a guardar lo que hay en x, y (de la vista; x < 0: la direccion dir; vacia: la pagina misma). nom: como llamarlo. 1 = en marcha */
int wp_guarda(struct wpage *p, int x, int y, const char *dir, const char *nom, int perm)
{
    if (!p || !p->doc || (s_gua && s_gua->est == 1 && s_gua->p == p && s_gua->t0 == p->load_t0)) return 0;
    if (s_gua && s_gua->est == 1 && !s_gua->hecho) return 0;
    gua_suelta(); struct guarda *g = (struct guarda *)kmalloc(sizeof *g); if (!g) return 0;
    memset(g, 0, sizeof *g); g->p = p; g->t0 = p->load_t0; g->perm = perm & 1; g->ref = sdup(p->url); wu_copy(g->nom, nom ? nom : "", sizeof g->nom); s_gua = g;
    if (x >= 0) {
        struct wnode *m = 0, *lk = 0; int am = 0, k = 0; if (!p->lay || p->lay_busy) { gua_suelta(); return 0; }
        for (struct wnode *n = p->doc->root; n && k < 60000; n = wd_walk_next(n, 0), k++) { struct wlcaja q; int x0, y0, x1, y1; if (!gua_caja(p, n, &q, &x0, &y0, &x1, &y1) || x < x0 || x >= x1 || y < y0 || y >= y1) continue; int s = q.w / 4 * (q.h / 4); if (!m || s <= am) { m = n; am = s; } }
        if (perm & 2) {                                                   /* se ha senalado un enlace: si va a un archivo, ese; si va a otra pagina, la foto que lleva dentro */
            (void)wl_hit(p->lay, x + p->sx, y + p->sy, &lk, 0); if (!lk || !m || !el_dentro(m, lk) || gua_archivo(wd_attr(lk, "href"))) m = 0;
        }
        if (m && m->tag == WT_IMG) { g->foto = 1; gua_foto(g, p, m); }
        else if (m) { const char *s = gua_medio(m); g->foto = 2; gua_mas(g, p, s); if (!s) wu_copy(g->mot, "la p\303\241gina pone ese v\303\255deo a trozos: no hay un archivo que guardar", sizeof g->mot); }
        else { if (!lk) (void)wl_hit(p->lay, x + p->sx, y + p->sy, &lk, 0); if (lk) gua_mas(g, p, wd_attr(lk, "href")); }
    } else gua_mas(g, p, dir && *dir ? dir : p->url);
    if (!g->nc) { if (!g->mot[0]) wu_copy(g->mot, "ah\303\255 no hay nada que guardar", sizeof g->mot); g->est = 3; return 1; }
    g->est = 1;
#if defined(SOMA_DL)
    if (wdl_start(gua_job, g) != 0) { g->est = 3; wu_copy(g->mot, "hay demasiadas cosas en la red", sizeof g->mot); }
#else
    gua_job(g);
#endif
    return 1;
}
static int gua_gira(void)                                                /* en el turno de la pagina que se ve */
{
    struct guarda *g = s_gua; if (!g || g->est != 1) return -1;
#if defined(SOMA_DL)
    if (!g->hecho) wdl_pump();
#endif
    if (!g->hecho) return 4;
    if (!pag_viva(g->p)) { gua_suelta(); return -1; }
    if (g->hecho == 2) { g->est = 3; return -1; }
    char *d = g->rs.body; uint32_t n = g->rs.len; g->est = 2; char nom[180]; nom[0] = 0;
    if (g->nom[0]) { wu_copy(nom, g->nom, 120); uint32_t l = wu_strlen(nom), e = g->ti.ext ? wu_strlen(g->ti.ext) : 0; if (e && !(l > e && wu_strieq(nom + l - e, g->ti.ext))) wu_copy(nom + l, g->ti.ext, sizeof nom - l); }
    else if (g->rs.adj_nom[0]) wu_copy(nom, g->rs.adj_nom, sizeof nom);
    if (g->grande) { baja_pon(g->p, 0, 0, g->url, nom, 0); return -1; }
    if (!nom[0] && g->ti.ext && g->ti.ext[0]) {                          /* th?id=OIP.x: el nombre de la direccion con la terminacion de lo que es */
        const char *b = g->url; if (!wu_startsi(b, "data:")) for (const char *z = b; *z && *z != '?' && *z != '#'; z++) if (*z == '/') b = z + 1;
        if (wu_startsi(b, "data:")) b = "imagen";
        uint32_t l = 0; for (; *b && *b != '?' && *b != '#' && l < 120; b++) nom[l++] = *b == '%' ? (char)hex_de(&b) : *b; if (!l) l = wu_copy(nom, "archivo", sizeof nom); nom[l] = 0;
        uint32_t e = wu_strlen(g->ti.ext); int ya = (l > e && wu_strieq(nom + l - e, g->ti.ext)) || (l > 5 && wu_streq(g->ti.ext, ".jpg") && wu_strieq(nom + l - 5, ".jpeg")); if (!ya) { if (gua_es_foto(nom)) while (l && nom[l] != '.') l--; wu_copy(nom + l, g->ti.ext, sizeof nom - l); }      /* foto.jpeg que es un WebP */
    }
    g->rs.body = 0; baja_pon(g->p, d, n, g->url, nom, g->rs.ctype); return -1;
}
/* como va: 0 nada, 1 en marcha (o: los octetos que han llegado), 2 entregado a la ventana, 3 no se pudo (o: por que; "PERMISO": es un programa o un comprimido) */
int wp_guarda_va(char *o, uint32_t cap)
{
    struct guarda *g = s_gua; if (cap) o[0] = 0; if (!g) return 0;
    if (g->est == 1 && cap > 24) { int k = wu_itoa(g->van, o); o[k] = 0; }
    if (g->est == 3) wu_copy(o, g->mot, cap);
    return g->est;
}
