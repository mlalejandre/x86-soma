/* SOMA_1030_PRECARGA (incluido en web_page.c, solo en el proceso del navegador): lo que la pagina va a necesitar se pide en cuanto se ve escrito en su
 * HTML, sin esperar a que el documento este entero, analizado y con sus estilos puestos. Antes las hojas salian al acabar de analizar, y los scripts
 * detras de ellas y de tres en tres: bbc.com (60 scripts en la cabecera) tardaba setecientos milisegundos solo en pedirlos.
 *
 * prec_mira lee el texto del HTML por encima (web_net.c lo da segun llega, tambien si viene comprimido) y busca <link> y <script src>. Cada cosa va en una
 * corrutina de web_dl; cuando el motor la pide de verdad, hc_fetch la coge de aqui (acabada o en camino) y nadie nota la diferencia. Nada se
 * ejecuta ni se aplica antes de tiempo: solo se adelantan los bytes. Lo que al final no pide nadie se tira. */
#define PREC_N 128                     /* apuntadas a la vez */
#define PREC_VIVAS 20                  /* bajando a la vez: quedan corrutinas para lo que pide el motor */
#define PREC_CADUCA 30000              /* ms que espera algo ya bajado a que lo pidan */
enum { PD_HOJA, PD_SCRIPT, PD_FUENTE };
struct prec { int que, tarde, sale, hecha, esperan, tirada, rc; const void *p; uint64_t t; char *url, *ref; struct wn_resp rs; };
static struct prec *s_prec[PREC_N]; int web_prec_no;                   /* web_prec_no: apagada (pruebas y medidas) */
static uint32_t s_prec_n, s_prec_cogidas;                               /* pedidas por adelantado y aprovechadas, desde el principio */

static void prec_libera(int i) { struct prec *q = s_prec[i]; s_prec[i] = 0; wn_free(&q->rs); kfree(q->url); kfree(q->ref); kfree(q); }
static void prec_barre(void) { for (int i = 0; i < PREC_N; i++) { struct prec *q = s_prec[i]; if (q && !q->esperan && (q->hecha || !q->sale) && (q->tirada || (q->hecha && now_ms() > q->t + PREC_CADUCA))) prec_libera(i); } }
static void prec_lanza(void);
static void prec_job(void *arg)
{
    struct prec *q = (struct prec *)arg; struct wn_req rq; memset(&rq, 0, sizeof rq);
    rq.url = q->url; rq.referer = q->ref;                               /* iguales que las de css_job_fn, dl_script_job y dl_font_job */
    if (q->que == PD_HOJA) { rq.timeout_ms = 12000; rq.sigue = 1; rq.max_body = WP_MAX_CSS; rq.sec_dest = "style"; rq.accept = "text/css,*/*;q=0.1"; }
    else if (q->que == PD_SCRIPT) { rq.timeout_ms = 12000; rq.sigue = 1; rq.max_body = WP_MAX_SCRIPT; rq.sec_dest = "script"; }
    else { rq.timeout_ms = 15000; rq.sigue = 1; rq.max_body = WFF_MAX_IN; rq.want_binary = 1; rq.accept = "font/woff2,font/woff,font/ttf,application/font-woff;q=0.9,*/*;q=0.5"; rq.sec_dest = "font"; }
    q->rc = hc_red(&rq, &q->rs); q->t = now_ms(); q->hecha = 1;
    prec_lanza();
}
/* pone en marcha las que caben: primero las que paran la pagina (hojas, scripts normales, fuentes) */
static void prec_lanza(void)
{
    int vivas = 0; for (int i = 0; i < PREC_N; i++) if (s_prec[i] && s_prec[i]->sale && !s_prec[i]->hecha) vivas++;
    for (int tarde = 0; tarde < 2; tarde++) for (int i = 0; i < PREC_N && vivas < PREC_VIVAS; i++) {
        struct prec *q = s_prec[i]; if (!q || q->sale || q->tirada || q->tarde != tarde) continue;
        q->sale = 1; if (wdl_start(prec_job, q) != 0) { q->sale = 0; return; }
        vivas++;
    }
}
static struct prec *prec_de(const char *url, int *cual) { for (int i = 0; i < PREC_N; i++) if (s_prec[i] && !s_prec[i]->tirada && wu_streq(s_prec[i]->url, url)) { if (cual) *cual = i; return s_prec[i]; } return 0; }
static void prec_pide(const void *p, int que, int tarde, const char *url, const char *ref)
{
    if (!wu_startsi(url, "http://") && !wu_startsi(url, "https://")) return;
    if (prec_de(url, 0) || (que != PD_HOJA && url_blocked(url))) return;
    int i = 0; while (i < PREC_N && s_prec[i]) i++;
    if (i == PREC_N) return;
    struct prec *q = (struct prec *)kmalloc(sizeof *q); if (!q) return;
    memset(q, 0, sizeof *q); q->p = p; q->que = que; q->tarde = tarde; q->url = sdup(url); q->ref = sdup(ref); s_prec[i] = q; s_prec_n++;
    if (!q->url || !q->ref) prec_libera(i);
}
/* la pagina se va: lo suyo que no haya cogido nadie, fuera (lo que esta bajando se libera al acabar) */
static void prec_tira(const void *p) { for (int i = 0; i < PREC_N; i++) if (s_prec[i] && s_prec[i]->p == p) s_prec[i]->tirada = 1; prec_barre(); }
/* 1 = estaba pedida: rs y rc son los suyos */
static int prec_coge(const struct wn_req *rq, struct wn_resp *rs, int *rc)
{
    int i; struct prec *q = prec_de(rq->url, &i); if (!q) return 0;
    if (!q->sale) { prec_libera(i); return 0; }                          /* aun en la cola: la pide quien la necesita */
    q->esperan++; while (!q->hecha && !(rq->aborta && *rq->aborta)) unet_idle();
    q->esperan--;
    if (!q->hecha) return 0;
    int vale = q->rc == 0 && q->rs.body && !q->tirada && !q->rs.corte && (!rq->max_body || q->rs.len <= rq->max_body);
    if (vale) { *rs = q->rs; memset(&q->rs, 0, sizeof q->rs); *rc = 0; q->tirada = 1; s_prec_cogidas++; } else if (!q->esperan) q->tirada = 1;
    if (!q->esperan && s_prec[i] == q) prec_libera(i);
    return vale;                                                         /* si salio mal, se intenta como siempre */
}

/* SOMA_1104: las conexiones por adelantado: <link rel=preconnect>, <link rel=dns-prefetch> y los servidores de las imagenes. Cada servidor, una vez, y como mucho 12 por documento */
struct pconx { int dns; char url[1]; };
static void pconx_job(void *a) { struct pconx *q = (struct pconx *)a; wn_preconecta(q->url, q->dns); kfree(q); }
/* ---- leer el HTML por encima ---- */
struct pmira { const void *p; uint32_t pos; const char *cruda; char base[WN_URL_MAX]; int con_base; uint32_t conx[12]; int nconx; };   /* cruda: dentro de que elemento se quedo (su texto no son etiquetas) */
static int pm_atr(const char *s, const char *e, const char *n, char *o, uint32_t max)       /* el atributo n de una etiqueta (s: tras el nombre). -1 = no esta */
{
    uint32_t nl = wu_strlen(n); if (max) o[0] = 0;
    while (s < e) {
        while (s < e && (wu_isspace(*s) || *s == '/')) s++;
        const char *a = s; while (s < e && !wu_isspace(*s) && *s != '=' && *s != '/') s++;
        uint32_t al = (uint32_t)(s - a); if (!al) { if (s < e) s++; continue; }
        while (s < e && wu_isspace(*s)) s++;
        const char *v = s, *ve = s;
        if (s < e && *s == '=') {
            s++; while (s < e && wu_isspace(*s)) s++;
            if (s < e && (*s == '"' || *s == '\'')) { char c = *s++; v = s; while (s < e && *s != c) s++; ve = s; if (s < e) s++; }
            else { v = s; while (s < e && !wu_isspace(*s)) s++; ve = s; }
        }
        if (al != nl || !wu_strnieq(a, n, nl)) continue;
        struct wb b = {0}; wd_decode_entities(v, (uint32_t)(ve - v), &b); int r = (int)b.len;
        if (b.err || b.len + 1 > max) r = max ? -1 : 0; else { memcpy(o, b.p ? b.p : "", b.len); o[b.len] = 0; }
        wb_free(&b); return r;
    }
    return -1;
}
static int pm_nombre(const char *s, const char *e, const char *n) { uint32_t l = wu_strlen(n); return (uint32_t)(e - s) > l && wu_strnieq(s, n, l) && (wu_isspace(s[l]) || s[l] == '>' || s[l] == '/'); }
static void pm_conecta(struct pmira *m, const char *href, int dns)
{
    char *u = (char *)kmalloc(WN_URL_MAX), a[160], b[160]; if (!u) return;
    if (m->nconx < 12 && wn_url_resolve(m->base, href, u, WN_URL_MAX) == 0 && wu_startsi(u, "https://") && !url_blocked(u)) {
        wn_url_origin(u, a, sizeof a); wn_url_origin(m->base, b, sizeof b); uint32_t h = wu_hash(a, wu_strlen(a)); int ya = web_mismo_origen(a, b);
        for (int i = 0; i < m->nconx; i++) ya |= m->conx[i] == h;
        struct pconx *q = ya ? 0 : (struct pconx *)kmalloc(sizeof *q + wu_strlen(a) + 2);
        if (q) { q->dns = dns; wu_copy(q->url, a, wu_strlen(a) + 1); m->conx[m->nconx++] = h; if (wdl_start(pconx_job, q) != 0) kfree(q); }
    }
    kfree(u);
}
static void pm_etiqueta(struct pmira *m, const char *s, const char *e, int script)
{
    char v[200]; char *r = (char *)kmalloc(WN_URL_MAX * 2); if (!r) return;
    char *u = r + WN_URL_MAX; int que = -1, tarde = 0;
    if (script) {
        int ty = pm_atr(s, e, "type", v, sizeof v), mod = ty > 0 && wu_strieq(v, "module");
        if (pm_atr(s, e, "src", r, WN_URL_MAX) > 0 && pm_atr(s, e, "nomodule", v, sizeof v) < 0) {
            (void)pm_atr(s, e, "type", v, sizeof v);
            if (ty <= 0 || mod || wu_findi(v, "javascript") || wu_findi(v, "ecmascript") || wu_findi(v, "jscript")) { que = PD_SCRIPT; tarde = mod || pm_atr(s, e, "async", v, 0) >= 0 || pm_atr(s, e, "defer", v, 0) >= 0; }
        }
        if (que >= 0 && mod) { wn_url_resolve(m->base, r, u, WN_URL_MAX); char a[160], b[160]; wn_url_origin(u, a, sizeof a); wn_url_origin(m->base, b, sizeof b); if (!web_mismo_origen(a, b)) que = -1; }   /* los de fuera van con CORS */
    } else if (pm_atr(s, e, "href", r, WN_URL_MAX) > 0 && pm_atr(s, e, "rel", v, sizeof v) > 0) {
        if (rel_has(v, "stylesheet")) { if (!rel_has(v, "alternate") && pm_atr(s, e, "disabled", v, 0) < 0) que = PD_HOJA; }
        else if (rel_has(v, "preconnect") || rel_has(v, "dns-prefetch")) pm_conecta(m, r, !rel_has(v, "preconnect"));
        else if (rel_has(v, "preload")) {
            if (pm_atr(s, e, "as", v, sizeof v) > 0) { que = wu_strieq(v, "style") ? PD_HOJA : wu_strieq(v, "script") ? PD_SCRIPT : wu_strieq(v, "font") ? PD_FUENTE : -1; tarde = que == PD_SCRIPT; }
            if (pm_atr(s, e, "media", v, sizeof v) > 0 && !wu_strieq(v, "all") && !wu_strieq(v, "screen")) que = -1;
        }
    }
    if (que >= 0 && wn_url_resolve(m->base, r, u, WN_URL_MAX) == 0) prec_pide(m->p, que, tarde, u, m->base);
    kfree(r);
}
/* t: el HTML desde el principio, lo que haya (puede crecer de una llamada a otra). Se sigue por donde se quedo */
static void prec_mira(struct pmira *m, const char *t, uint32_t n)
{
    static const char *const crudas[] = { "script", "style", "textarea", "title", "noscript", "template", "xmp", "iframe", 0 };
    if (web_prec_no) return;
    prec_barre(); const char *e = t + n; uint32_t i = m->pos;
    for (;;) {
        if (m->cruda) {                                                  /* hasta su cierre */
            uint32_t l = wu_strlen(m->cruda); while (i + l + 2 < n && !(t[i] == '<' && t[i + 1] == '/' && wu_strnieq(t + i + 2, m->cruda, l))) i++;
            m->pos = i; if (i + l + 2 >= n) break;
            i += l + 2; m->cruda = 0;
        }
        while (i < n && t[i] != '<') i++;
        m->pos = i; if (i + 4 > n) break;
        const char *s = t + i + 1;
        if (s[0] == '!' && s[1] == '-' && s[2] == '-') { const char *f = s + 3; while (f + 2 < e && !(f[0] == '-' && f[1] == '-' && f[2] == '>')) f++; if (f + 2 >= e) break; i = (uint32_t)(f + 3 - t); continue; }
        if (!wu_isalpha(*s)) { i++; continue; }
        const char *f = s; char c = 0; while (f < e && (c || *f != '>')) { if (c) { if (*f == c) c = 0; } else if ((*f == '"' || *f == '\'') && f[-1] == '=') c = *f; f++; }
        if (f >= e) break;                                               /* la etiqueta aun no ha llegado entera */
        i = (uint32_t)(f + 1 - t);
        if (pm_nombre(s, e, "link")) pm_etiqueta(m, s + 4, f, 0);
        else if (pm_nombre(s, e, "base") && !m->con_base) { char *r = (char *)kmalloc(WN_URL_MAX * 2); if (r) { if (pm_atr(s + 4, f, "href", r, WN_URL_MAX) > 0 && wn_url_resolve(m->base, r, r + WN_URL_MAX, WN_URL_MAX) == 0) { wu_copy(m->base, r + WN_URL_MAX, sizeof m->base); m->con_base = 1; } kfree(r); } }
        else if (pm_nombre(s, e, "img")) { char *r = m->nconx < 12 ? (char *)kmalloc(WN_URL_MAX) : 0; if (r) { if (pm_atr(s + 3, f, "src", r, WN_URL_MAX) > 0) pm_conecta(m, r, 0); kfree(r); } }
        else for (int k = 0; crudas[k]; k++) if (pm_nombre(s, e, crudas[k])) { if (!k) pm_etiqueta(m, s + 6, f, 1); m->cruda = crudas[k]; }
    }
    prec_lanza();
}
/* para la carga de un documento (nav_core): mientras llega (wn_req.ojea) y otra vez con el entero, que es el mismo texto mas lo que faltaba */
static struct pmira *s_pmira;
static void prec_empieza(const void *p) { prec_tira(p); if (!s_pmira) s_pmira = (struct pmira *)kmalloc(sizeof *s_pmira); if (s_pmira) { memset(s_pmira, 0, sizeof *s_pmira); s_pmira->p = p; } }
static void prec_ojea(void *ud, const char *t, uint32_t n, const char *url)
{
    struct pmira *m = s_pmira; if (!m || m->p != ud) return;
    if (!m->base[0]) wu_copy(m->base, url, sizeof m->base);
    prec_mira(m, t, n);
}
