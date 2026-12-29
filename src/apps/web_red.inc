/* SOMA_960_FETCH: fetch y XMLHttpRequest de verdad (incluido en web_page.c). Antes una peticion del JavaScript paraba la pagina entera
 * hasta tener la respuesta completa, no enviaba las cabeceras puestas por la pagina ni le daba las de la respuesta, y no se podia
 * cancelar ni leer segun llegaba. Ahora cada peticion es un trabajo: corre en su corrutina (web_dl.h), junta lo que llega y red_pump, en
 * el bucle de la pagina, se lo entrega al JavaScript (wjs_red_ev): 1 cabeceras, 2 un trozo del cuerpo, 3 fin, 4 error.
 *
 * Al poder llevar cabeceras propias hace falta la consulta previa (CORS, OPTIONS) a otro origen, que antes no hacia falta. */
#define RED_N 512                  /* SOMA_999: con 96, la que hacia 97 fallaba */
#define RED_VIVAS 24 /* SOMA_1000: era 5 */                /* a la vez: el proceso tiene 8 conexiones y las comparte con imagenes, hojas y scripts */
#define RED_MAX_JUNTO (4u << 20)
struct redj {
    int id; uint8_t estado, cab_lista, cab_dada, propia, cred, modo, redir, simple, espera, cache; volatile int aborta;   /* estado: 1 en cola, 2 en marcha, 3 acabada */
    struct wpage *p; struct wjs *js; char *url, *metodo, *cab, *tipo, *cuerpo, *ref;      /* js: SOMA_1032: el worker que la pidio (0 = la pagina) */
    uint32_t cuerpo_n; char origen[160];
    int status; char *hdrs; uint32_t hdrs_n; char *final; struct wb datos; int rc; char err[96];
};
static struct redj *s_red[RED_N]; static int s_red_id;
static struct { uint32_t h; uint64_t hasta; } s_red_pre[32]; static uint32_t s_red_pre_rr;   /* consultas previas ya concedidas */

static void redj_free(struct redj *j) { kfree(j->url); kfree(j->metodo); kfree(j->cab); kfree(j->tipo); kfree(j->cuerpo); kfree(j->ref); kfree(j->hdrs); kfree(j->final); wb_free(&j->datos); kfree(j); }
/* valor de la cabecera n (en minusculas) dentro de un bloque: copia en o; 1 = esta */
static int red_cab(const char *h, uint32_t hn, const char *n, char *o, uint32_t cap)
{
    uint32_t nl = wu_strlen(n), k = 0; int hay = 0; o[0] = 0;
    for (uint32_t i = 0; i < hn; ) {
        uint32_t e = i; while (e < hn && h[e] != '\r' && h[e] != '\n') e++;
        if (e - i > nl && h[i + nl] == ':' && wu_strnieq(h + i, n, nl)) {
            uint32_t v = i + nl + 1; while (v < e && (h[v] == ' ' || h[v] == '\t')) v++;
            if (hay && k + 2 < cap) { o[k++] = ','; }
            hay = 1; while (v < e && k + 1 < cap) o[k++] = h[v++];
            o[k] = 0;
        }
        i = e; while (i < hn && (h[i] == '\r' || h[i] == '\n')) i++;
    }
    return hay;
}
static int red_lista_tiene(const char *l, const char *w, uint32_t wl)   /* "a, b, *": tiene w? */
{
    while (*l) {
        while (*l == ' ' || *l == ',' || *l == '\t') l++;
        const char *e = l; while (*e && *e != ',') e++;
        const char *z = e; while (z > l && (z[-1] == ' ' || z[-1] == '\t')) z--;
        if ((uint32_t)(z - l) == wl && wu_strnieq(l, w, wl)) return 1;
        l = e;
    }
    return 0;
}
static int red_otro_origen(const struct redj *j, const char *u)
{
    char o[160]; if (!j->origen[0]) return 0;                            /* la pagina no es http(s): sin origen que comparar */
    wn_url_origin(u, o, sizeof o); return !web_mismo_origen(j->origen, o);
}
static int red_permitida(const struct redj *j, const char *h, uint32_t hn)
{
    char a[200], c[16]; (void)red_cab(h, hn, "access-control-allow-origin", a, sizeof a);
    int ac = red_cab(h, hn, "access-control-allow-credentials", c, sizeof c) && wu_streq(c, "true");
    return web_cors_permite(j->origen, a, ac, j->cred == 2);
}
/* lo que avisa web_net.c desde la corrutina: solo se guarda; al JavaScript se le llama en red_pump */
static void redj_cab(void *ud, int status, const char *h, uint32_t n, const char *url)
{
    struct redj *j = (struct redj *)ud; j->status = status;
    int otro = red_otro_origen(j, url);
    if (otro && j->modo == 2) { wu_copy(j->err, "otro origen", sizeof j->err); j->aborta = 1; return; }
    if (otro && j->modo == 0 && !red_permitida(j, h, n)) { wu_copy(j->err, "cors", sizeof j->err); j->aborta = 1; return; }
    j->propia = !otro;
    if (otro && j->modo == 1) { j->propia = 2; j->cab_lista = 1; return; }        /* no-cors: la pagina no ve nada */
    if (j->redir && status >= 300 && status < 400) { if (j->redir == 1) { wu_copy(j->err, "redirigida", sizeof j->err); j->aborta = 1; return; } j->propia = 3; j->cab_lista = 1; return; }
    j->hdrs = (char *)kmalloc(n + 1); if (j->hdrs) { memcpy(j->hdrs, h, n); j->hdrs[n] = 0; j->hdrs_n = n; }
    j->final = sdup(url); j->cab_lista = 1;
}
static void redj_datos(void *ud, const char *d, uint32_t n) { struct redj *j = (struct redj *)ud; if (!j->aborta && j->propia < 2) wb_addn(&j->datos, d, n); }

/* consulta previa: pregunta al otro servidor si acepta el metodo y las cabeceras de la pagina. 1 = si */
static int red_previa(struct redj *j)
{
    char no[160]; wn_url_origin(j->url, no, sizeof no);
    struct wb nom = {0};                                                 /* nombres de las cabeceras que no son de las simples */
    for (const char *c = j->cab ? j->cab : ""; *c; ) {
        const char *d = c; while (*d && *d != ':' && *d != '\n') d++;
        uint32_t l = (uint32_t)(d - c);
        if (*d == ':' && !(l == 6 && wu_strnieq(c, "accept", 6)) && !(l == 15 && wu_strnieq(c, "accept-language", 15)) && !(l == 16 && wu_strnieq(c, "content-language", 16))) { if (nom.len) wb_addc(&nom, ','); for (uint32_t i = 0; i < l; i++) wb_addc(&nom, (char)wu_lower(c[i])); }
        while (*d && *d != '\n') d++;
        c = *d ? d + 1 : d;
    }
    if (j->tipo && j->tipo[0] && !wu_startsi(j->tipo, "text/plain") && !wu_startsi(j->tipo, "application/x-www-form-urlencoded") && !wu_startsi(j->tipo, "multipart/form-data")) { if (nom.len) wb_addc(&nom, ','); wb_add(&nom, "content-type"); }
    struct wb k = {0}; wb_add(&k, j->origen); wb_add(&k, " "); wb_add(&k, j->url); wb_add(&k, " "); wb_add(&k, j->metodo); wb_add(&k, " "); wb_add(&k, nom.p ? nom.p : ""); wb_addc(&k, (char)('0' + j->cred));
    uint32_t h = wu_hash(k.p ? k.p : "", k.len); wb_free(&k); if (!h) h = 1;
    for (int i = 0; i < 32; i++) if (s_red_pre[i].h == h && s_red_pre[i].hasta > now_ms()) { wb_free(&nom); return 1; }
    struct wb c = {0}; wb_add(&c, "Access-Control-Request-Method: "); wb_add(&c, j->metodo); wb_add(&c, "\r\n");
    if (nom.len) { wb_add(&c, "Access-Control-Request-Headers: "); wb_add(&c, nom.p); wb_add(&c, "\r\n"); }
    struct wn_req rq; struct wn_resp rs; memset(&rq, 0, sizeof rq); memset(&rs, 0, sizeof rs);
    rq.url = j->url; rq.method = "OPTIONS"; rq.accept = "*/*"; rq.referer = j->ref; rq.no_cookies = 1; rq.no_redirect = 1; rq.timeout_ms = 15000; rq.max_body = 65536; rq.want_binary = 1;
    rq.cab_pagina = c.p; rq.origen_doc = j->origen; rq.quiere_cab = 1; rq.aborta = &j->aborta; rq.sec_modo = "cors";
    int ok = wb_network_fetch(&rq, &rs) == 0 && rs.status >= 200 && rs.status < 300 && rs.cab && red_permitida(j, rs.cab, rs.cab_n);
    if (ok) {
        char v[800]; int comodin = j->cred != 2;
        if (!wu_streq(j->metodo, "GET") && !wu_streq(j->metodo, "HEAD") && !wu_streq(j->metodo, "POST")) {
            (void)red_cab(rs.cab, rs.cab_n, "access-control-allow-methods", v, sizeof v);
            ok = red_lista_tiene(v, j->metodo, wu_strlen(j->metodo)) || (comodin && red_lista_tiene(v, "*", 1));
        }
        (void)red_cab(rs.cab, rs.cab_n, "access-control-allow-headers", v, sizeof v); int todas = comodin && red_lista_tiene(v, "*", 1);
        for (const char *q = nom.p ? nom.p : ""; ok && *q; ) { const char *e = q; while (*e && *e != ',') e++; uint32_t l = (uint32_t)(e - q); if (!red_lista_tiene(v, q, l) && (!todas || (l == 13 && wu_strnieq(q, "authorization", 13)))) ok = 0; q = *e ? e + 1 : e; }
        if (ok) { int s = red_cab(rs.cab, rs.cab_n, "access-control-max-age", v, sizeof v) ? wu_atoi(v) : 5; if (s > 7200) s = 7200; if (s > 0) { uint32_t i = s_red_pre_rr++ % 32; s_red_pre[i].h = h; s_red_pre[i].hasta = now_ms() + (uint64_t)s * 1000; } }
    }
    wn_free(&rs); wb_free(&c); wb_free(&nom); return ok;
}
static void red_trabajo(void *arg)
{
    struct redj *j = (struct redj *)arg; int cruza = red_otro_origen(j, j->url);
    if (cruza && j->modo == 2) { wu_copy(j->err, "otro origen", sizeof j->err); j->rc = -1; j->estado = 3; return; }
    if (cruza && j->modo == 0 && !j->simple && !red_previa(j)) { wu_copy(j->err, "cors", sizeof j->err); j->rc = -1; j->estado = 3; return; }
    struct wn_vivo v = { j, redj_cab, redj_datos };
    struct wn_req rq; struct wn_resp rs; memset(&rq, 0, sizeof rq); memset(&rs, 0, sizeof rs);
    rq.url = j->url; rq.method = j->metodo; rq.body = j->cuerpo; rq.body_len = j->cuerpo_n; rq.ctype = j->tipo; rq.referer = j->ref; rq.accept = "*/*";
    rq.timeout_ms = 120000; rq.sigue = 1; rq.stream = 0; rq.max_body = WP_MAX_FETCH; rq.want_binary = 1; rq.no_redirect = j->redir != 0;
    rq.origen_doc = j->origen; rq.no_cookies = j->cred == 0; rq.galletas_propias = j->cred == 1; rq.aborta = &j->aborta; rq.sec_modo = j->modo == 0 ? "cors" : j->modo == 1 ? "no-cors" : "same-origin";
    rq.cab_pagina = j->cab && j->cab[0] ? j->cab : 0; rq.vivo = &v;
    /* un texto que se va escribiendo (Claude, ChatGPT): sin comprimir, para poder leerlo segun llega, y el plazo cuenta desde lo ultimo recibido */
    { const char *a = j->cab ? wu_findi(j->cab, "text/event-stream") : 0; if (a || (j->cab && wu_findi(j->cab, "x-ndjson"))) { rq.stream = 1; rq.timeout_ms = 300000; rq.max_body = 64u << 20; } }
    /* SOMA_1111_FETCH_CACHE: todo GET pasa por la cache, tambien a otro origen y con cabeceras, menos si la pagina pregunta ella (If-None-Match...) o pide un trozo. Lo que lleva
     * una clave (Authorization) o las galletas de otro sitio solo le vale a quien lo pidio igual */
    static const char *const SUYAS[] = { "if-none-match", "if-modified-since", "if-match", "if-unmodified-since", "if-range", "range", "cache-control", "pragma" };
    int plano = wu_streq(j->metodo, "GET") && j->redir == 0; for (int i = 0; i < 8 && plano; i++) { char v[8]; if (rq.cab_pagina && red_cab(rq.cab_pagina, wu_strlen(rq.cab_pagina), SUYAS[i], v, sizeof v)) plano = 0; }
    { char v[8]; if (rq.cab_pagina && red_cab(rq.cab_pagina, wu_strlen(rq.cab_pagina), "authorization", v, sizeof v)) rq.quien_mas = "clave"; else if (cruza && j->cred == 2) rq.quien_mas = "galletas"; }
    rq.cache = j->cache; rq.quiere_cab = plano;
#if defined(SOMA_WEBSVC)
    j->rc = !plano ? wb_network_fetch(&rq, &rs) : cruza || rq.cab_pagina || j->cache ? hc_red(&rq, &rs) : hc_fetch(&rq, &rs);
#else
    j->rc = wb_network_fetch(&rq, &rs);
#endif
    if (plano && j->rc == 0 && !j->cab_lista && !j->aborta) {                    /* salio de la cache: nadie aviso */
        struct wb h = {0}; if (!rs.cab) { wb_add(&h, "HTTP/1.1 200 OK\r\ncontent-type: "); wb_add(&h, rs.ctype); if (rs.charset[0]) { wb_add(&h, ";charset="); wb_add(&h, rs.charset); } if (rs.acao[0]) { wb_add(&h, "\r\naccess-control-allow-origin: "); wb_add(&h, rs.acao); if (rs.acac) wb_add(&h, "\r\naccess-control-allow-credentials: true"); } wb_add(&h, "\r\n\r\n"); }
        redj_cab(j, rs.status, rs.cab ? rs.cab : h.p ? h.p : "", rs.cab ? rs.cab_n : h.len, rs.final_url[0] ? rs.final_url : j->url); if (rs.len) redj_datos(j, rs.body, rs.len); wb_free(&h);
    }
    if (j->rc == 0 && rs.corte) { j->rc = -1; wu_copy(j->err, "la respuesta llego incompleta", sizeof j->err); }
    if (j->rc && !j->err[0]) wu_copy(j->err, rs.err[0] ? rs.err : "sin respuesta", sizeof j->err);
    wn_free(&rs); j->estado = 3;
}
static void red_arranca(void)
{
    int vivas = 0; for (int i = 0; i < RED_N; i++) if (s_red[i] && s_red[i]->estado == 2) vivas++;
    while (vivas < RED_VIVAS) {
        struct redj *j = 0; for (int i = 0; i < RED_N; i++) if (s_red[i] && s_red[i]->estado == 1 && (!j || s_red[i]->id < j->id)) j = s_red[i];
        if (!j) return;
#if defined(SOMA_DL)
        j->estado = 2; if (wdl_start(red_trabajo, j) != 0) { j->estado = 1; return; }
#else
        j->estado = 2; red_trabajo(j);
#endif
        vivas++;
    }
}
/* entrega lo que haya de j; 1 = entrego algo. Acabada y entregada, se libera. */
static int red_entrega(struct wpage *p, int i)
{
    struct redj *j = s_red[i]; int hubo = 0, id = j->id; struct wjs *a = j->js ? j->js : p->js;
    if (j->cab_lista && !j->cab_dada && !(j->estado == 3 && j->rc && j->err[0] && j->aborta)) { j->cab_dada = 1; hubo = 1; wjs_red_ev(a, id, 1, j->status | j->propia << 16, j->hdrs ? j->hdrs : "", j->hdrs_n, j->final ? j->final : j->url); if (s_red[i] != j) return 1; }
    if (j->cab_dada && j->datos.len) { struct wb d = j->datos; memset(&j->datos, 0, sizeof j->datos); hubo = 1; wjs_red_ev(a, id, 2, 0, d.p, d.len, ""); wb_free(&d); if (s_red[i] != j) return 1; }
    if (j->estado == 3 && !j->datos.len) {
        int mal = j->rc != 0 || j->aborta; char e[96]; wu_copy(e, j->err, sizeof e); s_red[i] = 0;
        if (wu_streq(e, "cors")) { char m[180]; uint32_t k = wu_copy(m, "bloqueado: el servidor no permite a esta p\303\241gina leer ", sizeof m); wu_copy(m + k, j->url, sizeof m - k); wlog(1, m); }
        redj_free(j); wjs_red_ev(a, id, mal ? 4 : 3, 0, "", 0, e); hubo = 1;
    }
    return hubo;
}
/* un turno: arranca lo que espera, da paso a las descargas y entrega. Devuelve en cuantos ms volver (-1: nada en marcha) */
static int ws_reparte(struct wpage *p, int entrega);
static int red_pump(struct wpage *p, int solo_red)
{
    int hay = 0, w = ws_reparte(p, !p->in_script && !solo_red); if (p->dead || p->nav_pending) return 1;
    for (int i = 0; i < RED_N; i++) if (s_red[i]) hay = 1;
    if (!hay && w < 0) return -1;
    red_arranca();
#if defined(SOMA_DL)
    wdl_pump();
#endif
    static uint64_t ultimo; int algo = w > 0; hay = w >= 0;
    static int desde; const uint64_t t0 = now_ms(); const int d0 = desde;      /* SOMA_1302: si han llegado varias respuestas y dar una ya ha costado, las otras en el siguiente turno, empezando por ellas */
    for (int k = 0; k < RED_N; k++) {
        const int i = (d0 + k) % RED_N; struct redj *j = s_red[i]; if (!j) continue;
        if (algo && now_ms() - t0 >= 12) { hay = 1; desde = i; break; }
        if (j->p && j->p != p) continue;                              /* SOMA_984: de otra pestana */
        if (!j->p || !p->js) { if (j->estado != 2) { s_red[i] = 0; redj_free(j); } else { j->aborta = 1; hay = 1; } continue; }   /* de una pagina que ya no esta */
        if (!p->in_script && !solo_red && !(j->js && wjs_ocupado(j->js))) algo |= red_entrega(p, i);
        if (p->dead || p->nav_pending || !p->js) return 1;
        if (s_red[i]) hay = 1;
    }
    uint64_t t = now_ms(); if (algo) ultimo = t;
    return !hay ? -1 : algo ? 1 : t - ultimo < 1500 ? 2 : 8;               /* un chat abierto y callado no debe gastar CPU */
}
static void ws_olvida(struct wpage *p);
static void red_olvida(struct wpage *p)                                    /* la pagina se va: lo suyo se cancela */
{
    ws_olvida(p);
    for (int i = 0; i < RED_N; i++) { struct redj *j = s_red[i]; if (!j || j->p != p) continue; if (j->estado == 2) { j->aborta = 1; j->p = 0; } else { s_red[i] = 0; redj_free(j); } }
}
/* SOMA_982_WEBSOCKET: las conexiones abiertas. Lo que llega se guarda en una lista y ws_reparte se lo da al JavaScript: 11 abierta, 12 texto,
 * 13 binario, 14 cerrada (num: codigo, y 1 << 16 si limpia) */
#define WS_N 3
#if defined(SOMA_DL)
#define WS_ESPERA() unet_idle()
#else
#define WS_ESPERA() break                                                /* aqui no hay websockets: host_ws dice que no */
#endif
#define WS_COLA_MAX (32u << 20)
struct wsm { struct wsm *sig; int op; uint32_t n; char d[]; };
struct wsj { int id, estado, abierta; volatile int cierra; struct wpage *p; struct wjs *js; char *url, *protos; char origen[160], proto[80]; struct wsm *ent, **fe, *sal, **fs; uint32_t ent_n; struct wn_ws w; };   /* estado: 2 en marcha, 3 acabada */
static struct wsj *s_ws[WS_N];
static int wsm_pon(struct wsm ***f, int op, const char *d, uint32_t n) { struct wsm *m = (struct wsm *)kmalloc(sizeof *m + n + 1); if (!m) return 0; m->sig = 0; m->op = op; m->n = n; memcpy(m->d, d, n); m->d[n] = 0; **f = m; *f = &m->sig; return 1; }
static void wsj_libera(struct wsj *j) { for (struct wsm *m = j->ent, *s; m; m = s) { s = m->sig; kfree(m); } for (struct wsm *m = j->sal, *s; m; m = s) { s = m->sig; kfree(m); } kfree(j->url); kfree(j->protos); kfree(j); }
static void wsj_abre(void *ud, const char *proto) { struct wsj *j = (struct wsj *)ud; wu_copy(j->proto, proto, sizeof j->proto); j->abierta = 1; (void)wsm_pon(&j->fe, 11, j->proto, wu_strlen(j->proto)); }
static void wsj_msj(void *ud, int bin, const char *d, uint32_t n)
{
    struct wsj *j = (struct wsj *)ud; while (j->ent_n > WS_COLA_MAX && !j->cierra) WS_ESPERA();   /* la pagina no da abasto: el servidor espera */
    if (wsm_pon(&j->fe, 12 + bin, d, n)) j->ent_n += n;
}
static int wsj_saca(void *ud, char **d, uint32_t *n) { struct wsj *j = (struct wsj *)ud; struct wsm *m = j->sal; if (!m) return 0; char *q = (char *)kmalloc(m->n + 1); if (!q) return 0; memcpy(q, m->d, m->n); *d = q; *n = m->n; int op = m->op; j->sal = m->sig; if (!j->sal) j->fs = &j->sal; kfree(m); return op; }
static void ws_trabajo(void *arg) { struct wsj *j = (struct wsj *)arg; j->w.url = j->url; j->w.origen = j->origen; j->w.protos = j->protos; j->w.ud = j; j->w.cierra = &j->cierra; j->w.abre = wsj_abre; j->w.mensaje = wsj_msj; j->w.saca = wsj_saca; (void)wn_ws_corre(&j->w); j->estado = 3; }
static int ws_reparte(struct wpage *p, int entrega)                       /* 1 = dio algo; 0 = hay abiertas; -1 = no hay */
{
    int r = -1;
    for (int i = 0; i < WS_N; i++) {
        struct wsj *j = s_ws[i]; if (!j) continue;
        if (j->p && j->p != p) continue;
        if (!j->p || !p->js) { j->cierra = 2; if (j->estado == 3) { s_ws[i] = 0; wsj_libera(j); } else if (r < 0) r = 0; continue; }
        if (r < 0) r = 0;
        if (j->js && wjs_ocupado(j->js)) continue;
        struct wjs *a = j->js ? j->js : p->js;
        for (int k = 0; entrega && j->ent && k < 200; k++) { struct wsm *m = j->ent; j->ent = m->sig; if (!j->ent) j->fe = &j->ent; if (m->op > 11) j->ent_n -= m->n; int id = j->id; r = 1; wjs_red_ev(a, id, m->op, 0, m->d, m->n, ""); kfree(m); if (s_ws[i] != j || p->dead || p->nav_pending) return 1; }
        if (entrega && j->estado == 3 && !j->ent) { int id = j->id, c = j->w.codigo | j->w.limpio << 16; char z[128]; wu_copy(z, j->w.razon, sizeof z); s_ws[i] = 0; wsj_libera(j); r = 1; wjs_red_ev(a, id, 14, c, "", 0, z); if (p->dead || p->nav_pending) return 1; }
    }
    return r;
}
static void ws_olvida(struct wpage *p) { for (int i = 0; i < WS_N; i++) if (s_ws[i] && s_ws[i]->p == p) { s_ws[i]->p = 0; s_ws[i]->cierra = 2; } }
static int host_ws(struct wpage *p, int op, int id, const struct wjs_red *q)   /* 3 abrir, 4 mandar (simple: binario), 5 cerrar (cuerpo: codigo y razon) */
{
    int i; if (op == 3) {
#if defined(SOMA_DL)
        for (i = 0; i < WS_N && s_ws[i]; i++) { }
        if (i == WS_N) { wlog(1, "WebSocket: demasiadas conexiones abiertas a la vez"); return -1; }
        struct wsj *j = (struct wsj *)kmalloc(sizeof *j); if (!j) return -1;
        memset(j, 0, sizeof *j); j->p = p; j->js = q->para; j->id = ++s_red_id; j->fe = &j->ent; j->fs = &j->sal; j->url = sdup(q->url); j->protos = sdup(q->cab ? q->cab : ""); wn_url_origin(p->url, j->origen, sizeof j->origen); j->estado = 2;
        if (!j->url || !j->protos || wdl_start(ws_trabajo, j) != 0) { wsj_libera(j); return -1; }
        s_ws[i] = j; return j->id;
#else
        (void)q; return -1;
#endif
    }
    for (i = 0; i < WS_N && !(s_ws[i] && s_ws[i]->id == id && s_ws[i]->p == p); i++) { }
    if (i == WS_N) return -1;
    struct wsj *j = s_ws[i]; if (op == 5 && !j->abierta) { j->cierra = 1; return 0; }
    return wsm_pon(&j->fs, op == 5 ? 8 : q->simple ? 2 : 1, q->cuerpo ? q->cuerpo : "", q->cuerpo_n) ? 0 : -1;
}
static int host_red(void *ud, int op, int id, const struct wjs_red *q)
{
    struct wpage *p = (struct wpage *)ud; int i;
    if (op == 9) {                                                       /* SOMA_1032: un worker que se cierra: lo suyo se cancela */
        for (i = 0; i < RED_N; i++) { struct redj *j = s_red[i]; if (!j || !q->para || j->js != q->para) continue; if (j->estado == 2) { j->aborta = 1; j->p = 0; j->js = 0; } else { s_red[i] = 0; redj_free(j); } }
        for (i = 0; i < WS_N; i++) if (s_ws[i] && q->para && s_ws[i]->js == q->para) { s_ws[i]->p = 0; s_ws[i]->js = 0; s_ws[i]->cierra = 2; }
        return 0;
    }
    if (op >= 3) return host_ws(p, op, id, q);
    if (op == 0) {
        if (!wu_startsi(q->url, "http://") && !wu_startsi(q->url, "https://")) return -1;      /* data: y file: van por el camino de siempre */
        for (i = 0; i < RED_N && s_red[i]; i++) { }
        if (i == RED_N) return -1;
        struct redj *j = (struct redj *)kmalloc(sizeof *j); if (!j) return -1;
        memset(j, 0, sizeof *j); j->p = p; j->js = q->para; j->id = ++s_red_id; j->estado = 1; j->modo = (uint8_t)q->modo; j->cred = (uint8_t)q->cred; j->redir = (uint8_t)q->redir; j->simple = (uint8_t)q->simple; j->cache = (uint8_t)q->cache;
        j->url = sdup(q->url); j->metodo = sdup(q->metodo); j->cab = sdup(q->cab ? q->cab : ""); j->tipo = sdup(q->tipo ? q->tipo : "");
        for (char *c = j->url; *c; c++) if (*c == '#') { *c = 0; break; }
        if (wu_startsi(p->url, "http://") || wu_startsi(p->url, "https://")) wn_url_origin(p->url, j->origen, sizeof j->origen);
        if (red_otro_origen(j, j->url)) { char r[168]; uint32_t k = wu_copy(r, j->origen, 160); r[k++] = '/'; r[k] = 0; j->ref = sdup(r); }   /* a otro sitio solo se le dice de que sitio, no que pagina */
        else { j->ref = sdup(p->url); for (char *c = j->ref; c && *c; c++) if (*c == '#') { *c = 0; break; } }
        if (q->cuerpo_n) { j->cuerpo = (char *)kmalloc(q->cuerpo_n + 1); if (j->cuerpo) { memcpy(j->cuerpo, q->cuerpo, q->cuerpo_n); j->cuerpo[q->cuerpo_n] = 0; j->cuerpo_n = q->cuerpo_n; } }
        if (!j->url || !j->metodo || !j->cab || !j->tipo || !j->ref || (q->cuerpo_n && !j->cuerpo)) { redj_free(j); return -1; }
        s_red[i] = j; return j->id;
    }
    for (i = 0; i < RED_N && !(s_red[i] && s_red[i]->id == id); i++) { }
    if (i == RED_N) return -1;
    if (op == 1) { if (s_red[i]->estado == 2) { s_red[i]->aborta = 1; s_red[i]->p = 0; } else { struct redj *j = s_red[i]; s_red[i] = 0; redj_free(j); } return 0; }
    /* op 2: XMLHttpRequest sincrono: la pagina espera de verdad, como en los demas navegadores */
    struct redj *j = s_red[i]; uint64_t t0 = now_ms();
#if defined(SOMA_DL)
    if (j->estado == 1) { j->estado = 2; if (wdl_start(red_trabajo, j) != 0) red_trabajo(j); }
    while (j->estado != 3 && !p->stop && now_ms() - t0 < 60000) unet_idle();
    if (j->estado != 3) { j->aborta = 1; j->p = 0; return -1; }
#else
    (void)t0; if (j->estado == 1) { j->estado = 2; red_trabajo(j); }
#endif
    while (s_red[i] == j) if (!red_entrega(p, i)) break;
    return 0;
}
