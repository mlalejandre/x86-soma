/* SOMA_991_MARCOS (incluido en web_page.c): <iframe>. Lo de dentro es otra pagina entera (struct wpage) con su documento, sus estilos y su JavaScript,
 * como una pestana mas pero pintada en el hueco del marco. La lleva su madre: le da su tamano, su turno, el raton y el teclado; se hablan con postMessage
 * (web_ventanas.inc). Lo que baja de la red va en una corrutina, para que la pagina de fuera no se pare. */
#define MARCO_N 16                                                       /* en toda la pagina */
#define MARCO_HONDO 3
struct mtrae { int hecho, rc, huerfano, usado, modo, fl; char *url, *ref; struct wn_resp rs; };
static struct mtrae *s_mhuer[8];                                         /* las que ya no quiere nadie: se sueltan al acabar */
static int wmax_i(int a, int b) { return a > b ? a : b; }
static void mtrae_suelta(struct mtrae *t) { wn_free(&t->rs); if (t->url) kfree(t->url); if (t->ref) kfree(t->ref); kfree(t); }
static void mtrae_deja(struct wpage *c)                                  /* ya no hace falta: se suelta cuando acabe */
{
    struct mtrae *t = c->trae; c->trae = 0; if (!t) return;
    t->huerfano = t->usado = 1; if (t->hecho) mtrae_suelta(t); else for (int i = 0; i < 8; i++) if (!s_mhuer[i]) { s_mhuer[i] = t; break; }
}
static int marco_vivo(const struct wpage *p) { return p && pag_viva(p); }
static struct wpage *marco_de(const struct wnode *n) { for (int i = 0; n && i < PAG_N; i++) if (s_pags[i] && s_pags[i]->marco_de && s_pags[i]->marco_n == n) return s_pags[i]; return 0; }
static void marco_suelta(struct wpage *c)
{
    struct wpage *p = pag_de(c->marco_de); if (p) { if (p->marco_sobre == c) p->marco_sobre = 0; if (p->marco_foco == c) p->marco_foco = 0; if (p->marco_cap == c) p->marco_cap = 0; }
    wp_free(c);
}
static void marcos_fuera(struct wpage *p) { for (int i = 0; i < PAG_N; i++) if (s_pags[i] && p->id && s_pags[i]->marco_de == p->id) marco_suelta(s_pags[i]); p->marco_sobre = p->marco_foco = p->marco_cap = 0; }
static void marcos_protege(struct wpage *p) { for (int i = 0; i < PAG_N; i++) if (s_pags[i] && s_pags[i]->marco_de == p->id && s_pags[i]->marco_n) wd_protege(p->doc, s_pags[i]->marco_n); }
static struct wpage *marco_raiz(struct wpage *p) { for (int g = 0; p->marco_de && g < 8; g++) { struct wpage *q = pag_de(p->marco_de); if (!q) break; p = q; } return p; }
#if defined(SOMA_DL)
static void mtrae_fn(void *a)
{
    struct mtrae *t = (struct mtrae *)a; struct wn_req rq; memset(&rq, 0, sizeof rq); rq.url = t->url; rq.referer = t->ref; rq.timeout_ms = 20000; rq.sigue = 1; rq.max_body = WP_MAX_HTML; rq.quiere_cab = 1; rq.sec_dest = t->fl < 0 ? "iframe" : "document"; rq.top_level = t->fl >= 0;
    t->rc = wb_network_fetch(&rq, &t->rs); t->hecho = 1;
}
#endif
static void marco_red(void)
{
#if defined(SOMA_DL)
    wdl_pump();
#endif
}
/* deja meter esta respuesta en un marco de esa pagina? (X-Frame-Options y frame-ancestors) */
static int marco_deja(struct wpage *c, const struct wn_resp *rs)
{
    if (!rs->cab) return 1;
    char a[164], b[164]; struct wpage *p = pag_de(c->marco_de); wn_url_origin(rs->final_url, a, sizeof a); if (p) pag_origen(p, b, sizeof b); else b[0] = 0;
    const char *fa = wu_findi(rs->cab, "frame-ancestors"), *x = wu_findi(rs->cab, "\nx-frame-options:"); int mismo = wu_streq(a, b);
    if (fa && wu_findi(rs->cab, "\ncontent-security-policy:")) {
        fa += 15; char v[400]; uint32_t k = 0; while (*fa && *fa != ';' && *fa != '\r' && *fa != '\n' && k + 1 < sizeof v) v[k++] = *fa++;
        v[k] = 0; if (wu_findi(v, "'none'")) return 0;
        const char *h = wu_find(b, "://"); h = h ? h + 3 : b;            /* se mira por el nombre del sitio: "*.sitio.com", "https://sitio.com", "*", "https:" */
        for (const char *q = v; *q;) { while (*q == ' ') q++; const char *z = q; while (*z && *z != ' ') z++; uint32_t n = (uint32_t)(z - q); if (!n) break;
            if ((n == 1 && *q == '*') || (n >= 6 && wu_strnieq(q, "'self'", 6) && mismo) || (n == 6 && wu_strnieq(q, "https:", 6) && wu_starts(b, "https:"))) return 1;
            const char *s = q; for (const char *r = q; r + 2 < z; r++) if (r[0] == ':' && r[1] == '/' && r[2] == '/') s = r + 3;
            uint32_t sl = (uint32_t)(z - s), hl = wu_strlen(h); if (sl > 2 && s[0] == '*' && s[1] == '.') { s++; sl--; if (hl >= sl && wu_strnieq(h + hl - sl, s, sl)) return 1; } else if (sl && hl == sl && wu_strnieq(h, s, sl)) return 1;
            q = z; }
        return 0;
    }
    if (x) { x += 17; while (*x == ' ') x++; if (wu_startsi(x, "deny")) return 0; if (wu_startsi(x, "sameorigin")) return mismo; }
    return 1;
}
/* el marco va a esa direccion. 1 = ya esta en ello (bajando); 0 = que siga nav_core */
static int marco_trae(struct wpage *c, const char *url, int modo)
{
#if defined(SOMA_DL)
    if ((!c->marco_de && !c->oculta) || (!wu_startsi(url, "http://") && !wu_startsi(url, "https://"))) return 0;
    if (c->doc && wu_strchr(url, '#')) { uint32_t la = 0, lb = 0; while (c->url[la] && c->url[la] != '#') la++; while (url[lb] && url[lb] != '#') lb++; if (la == lb && wu_strneq(c->url, url, la)) return 0; }
    mtrae_deja(c);
    struct mtrae *t = (struct mtrae *)kmalloc(sizeof *t); if (!t) return 0;
    memset(t, 0, sizeof *t); struct wpage *p = pag_de(c->marco_de); t->url = sdup(url); t->ref = sdup(c->doc && wu_startsi(c->url, "http") ? c->url : p ? p->url : ""); t->modo = modo; t->fl = c->marco_de ? -1 : modo;
    if (!t->url || !t->ref || wdl_start(mtrae_fn, t) != 0) { mtrae_suelta(t); return 0; }
    c->trae = t; if (!c->marco_de) { c->stop = 0; c->phase = WP_FETCH; c->progress = 5; set_status(c, WPS_BUSY, "Conectando..."); }
    return 1;
#else
    (void)c; (void)url; (void)modo; return 0;
#endif
}
/* llego: se monta */
static void marco_monta(struct wpage *c)
{
    struct mtrae *t = c->trae; c->trae = 0; if (!t) return;
    if (t->fl < 0 && t->rc == 0 && !marco_deja(c, &t->rs)) { wn_free(&t->rs); memset(&t->rs, 0, sizeof t->rs); t->rs.status = 200; t->rs.body = sdup("<!DOCTYPE html><body style=\"font:14px sans-serif;color:#666;background:#f6f6f6;padding:16px\">Este sitio no permite verse dentro de otra p\303\241gina."); t->rs.len = t->rs.body ? wu_strlen(t->rs.body) : 0; wu_copy(t->rs.ctype, "text/html; charset=utf-8", sizeof t->rs.ctype); wu_copy(t->rs.final_url, t->url, sizeof t->rs.final_url); wlog(1, "iframe: el sitio no deja que lo metan en otra pagina"); }
    c->traido = &t->rs; c->traido_rc = t->rc; char *u = sdup(t->url); if (u) { nav_core(c, u, t->fl >= 0 ? t->fl : t->modo == 1 || !c->doc ? WPN_REPLACE : 0, 0, 0, 0); kfree(u); }
    c->traido = 0; mtrae_suelta(t);
}
/* SOMA_1332_FONDO: una pestana que no se ve va a una direccion sin parar a la que se ve: el documento baja como el de un marco (en una corrutina) y se monta al llegar. Sus scripts esperan a que
 * se mire (p->fondo): todo va en el mismo proceso, y arrancar una web pesada por detras se notaria en la de delante. Estilos, fotos y lo que se puede adelantar, si bajan. 1 = en ello */
#define FL_PRUEBA_HTTP 0x4000                                            /* escrita sin http ni https: si https no va, http */
int wp_abre_fondo(struct wpage *vista, uint32_t id, const char *u0, int flags)
{
    struct wpage *p = pag_de(id); if (p == vista) return 0;
    char url[WN_URL_MAX]; int implicita = 0; norm_url(u0, url, sizeof url, &implicita); url_barra(url, sizeof url); if (implicita) flags |= FL_PRUEBA_HTTP;
    if (!p) { int n = 0; for (int i = 0; i < PAG_N; i++) n += s_pags[i] && !s_pags[i]->marco_de; if (n >= 24 || !(p = wp_new())) return 0; p->id = id; p->oculta = 1; if (vista) wp_set_viewport(p, vista->vw, vista->vh); }
    if (p->in_script) return 0;
    p->fondo = 1; if (!p->doc) wu_copy(p->url, url, sizeof p->url);
    if (p->hpos >= 0 && p->hpos < p->hn && wu_streq(p->hist[p->hpos].url, url)) flags |= WPN_REPLACE;      /* se corto a medias: ya esta en el historial */
    if (!marco_trae(p, url, flags)) queue_nav(p, url, 0);
    p->late_en = 0; return 1;
}
/* la bajada de una pestana. 0 = nada; 1 = se acaba de montar (o ha fallado); 2 = sigue */
static int fondo_gira(struct wpage *p)
{
    if (!p->trae || p->marco_de) return 0;
    if (p->stop) { mtrae_deja(p); p->stop = 0; p->phase = WP_IDLE; p->progress = 100; set_status(p, WPS_OK, "Detenido"); return 1; }
    if (!p->trae->hecho) { marco_red(); if (!p->trae->hecho) return 2; }
    if (p->trae->rc != 0 && (p->trae->fl & FL_PRUEBA_HTTP) && wu_startsi(p->trae->url, "https://")) {
        char alt[WN_URL_MAX]; const int fl = p->trae->fl & ~FL_PRUEBA_HTTP; wu_copy(alt, "http://", sizeof alt); wu_copy(alt + 7, p->trae->url + 8, sizeof alt - 7);
        const int o = p->oculta; p->oculta = 1; const int r = marco_trae(p, alt, fl); p->oculta = o; if (r) return 2;
    }
    if (p->trae) p->trae->fl &= ~FL_PRUEBA_HTTP;
    marco_monta(p); return 1;
}
static uint32_t marco_huella(const char *src, const char *sd) { return sd ? wu_hash(sd, wu_strlen(sd)) ^ 0x5dc0u : wu_hash(src, wu_strlen(src)); }
static void marco_ve_a(struct wpage *p, struct wpage *c, const char *src, const char *sd)
{
    for (int i = 0; i < 2; i++) { const char *m = c->marco_n ? wd_attr(c->marco_n, i ? "marginheight" : "marginwidth") : 0; wu_copy(c->marco_marg[i], m ? m : "", sizeof c->marco_marg[i]); }
    c->marco_h = marco_huella(sd ? "" : src, sd); c->marco_load = 0; pag_origen(p, c->abre_origen, sizeof c->abre_origen); wu_copy(c->marco_base, p->doc->base, sizeof c->marco_base); c->marco_local = (uint8_t)wp_doc_is_local(p);
    if (sd) {
        struct wn_resp r; memset(&r, 0, sizeof r); r.body = sdup(sd); if (!r.body) return;
        r.len = wu_strlen(r.body); r.status = 200; wu_copy(r.ctype, "text/html; charset=utf-8", sizeof r.ctype); wu_copy(r.final_url, "about:srcdoc", sizeof r.final_url); c->traido = &r; c->traido_rc = 0; nav_core(c, "about:srcdoc", WPN_REPLACE, 0, 0, 0); c->traido = 0; return; }
    char u[WN_URL_MAX]; abs_url(p, src, u, sizeof u); if (wp_url_is_local(u) && !wp_doc_is_local(p)) { wlog(1, "bloqueado: un iframe no puede abrir archivos locales"); return; }
    for (struct wpage *q = p; q; q = q->marco_de ? pag_de(q->marco_de) : 0) if (wu_streq(q->url, u)) return;   /* se mete a si misma */
    if (!marco_trae(c, u, 1)) nav_core(c, u, WPN_REPLACE, 0, 0, 0);
}
/* el marco de n, creandolo si hace falta (contentWindow lo puede pedir antes de la maquetacion) */
static struct wpage *marco_haz2(struct wpage *p, struct wnode *n, int vacio)      /* vacio: SOMA_1119: sin cargar nada: quien lo pide le dice a donde ir */
{
    struct wpage *c = marco_de(n); if (c) return c;
    const char *src = wd_attr(n, "src"), *sd = wd_attr(n, "srcdoc"); if (src) while (wu_isspace(*src)) src++;
    if (!vacio && !sd && (!src || !*src || wu_startsi(src, "about:") || wu_startsi(src, "javascript:"))) return 0;
    int hondo = 0, hay = 0; for (struct wpage *q = p; q && q->marco_de; q = pag_de(q->marco_de)) hondo++;
    struct wpage *z = marco_raiz(p); for (int i = 0; i < PAG_N; i++) hay += s_pags[i] && s_pags[i]->marco_de && marco_raiz(s_pags[i]) == z;
    if (hondo >= MARCO_HONDO || hay >= MARCO_N) return 0;
    int libres = 0; for (int i = 0; i < PAG_N; i++) libres += !s_pags[i]; if (libres < 4) return 0;
    if (!n->box && (n->flags & WNF_INDOC) && !p->lay_busy) ensure_layout(p);
    if (!(c = wp_new())) return 0;
    n->flags |= WNF_IMGEV; c->marco_de = p->id; c->marco_n = n; c->oculta = p->oculta; const char *nm = wd_attr(n, "name"), *sb = wd_attr(n, "sandbox"); if (nm) pag_nombra(c, nm, wu_strlen(nm));
    c->sin_js = sb && !wu_findi(sb, "allow-scripts"); if (n->box) { c->vw = wmax_i(16, n->box->w - n->box->bl - n->box->br - n->box->pl - n->box->pr); c->vh = wmax_i(16, n->box->cont_h); } else { c->vw = 300; c->vh = 150; }
    if (vacio) c->marco_h = marco_huella(sd ? "" : src ? src : "", sd); else marco_ve_a(p, c, src ? src : "", sd);
    return c;
}
static struct wpage *marco_haz(struct wpage *p, struct wnode *n) { return marco_haz2(p, n, 0); }
/* SOMA_1119: el <iframe name=...> de esta pagina, o de otra del mismo arbol: a donde va un target="nombre" y un open(url, "nombre") */
static struct wpage *marco_llamado(struct wpage *p, const char *nombre)
{
    struct wpage *z = marco_raiz(p); if (!nombre || !*nombre || nombre[0] == '_') return 0;
    for (int v = 0; v < 2; v++) for (int i = 0; i < PAG_N; i++) {
        struct wpage *q = s_pags[i]; if (!q || (q == p) != !v || q->dead || !q->doc || !q->doc->hay_marco || marco_raiz(q) != z) continue;
        for (struct wnode *n = q->doc->root; n; n = wd_walk_next(n, 0)) if (n->type == WN_ELEM && n->tag == WT_IFRAME && (n->flags & WNF_INDOC)) { const char *nm = wd_attr(n, "name"); if (nm && wu_streq(nm, nombre)) { struct wpage *c = marco_haz2(q, n, 1); if (c && c->id == p->id) return 0; if (c) return c; } }
    }
    return 0;
}
#define VIV_MARCO(c) (0x80000000u | (uint32_t)((uintptr_t)(c) >> 4))
static uint64_t marco_vista(const struct wpage *c) { uint64_t k = c->gen; k = k * 31 + (uintptr_t)c->lay; k = k * 31 + (uint64_t)c->img_ok; k = k * 31 + c->anim_tick; k = k * 31 + (uint64_t)c->caret_on; k = k * 31 + (uint64_t)c->sy; k = k * 31 + (c->lay ? wl_inner_gen(c->lay) : 0); return k * 31 + (c->focus ? (uintptr_t)c->focus->value + (uint64_t)c->focus->sel : 0); }
/* cuales hay, su tamano y su direccion */
static void marcos_mira(struct wpage *p)
{
    if (!p->doc || !p->lay || !p->doc->hay_marco || p->script_phase) return;
    for (struct wnode *n = p->doc->root; n; n = wd_walk_next(n, 0)) {
        if (n->type != WN_ELEM || n->tag != WT_IFRAME || !(n->flags & WNF_INDOC)) continue;
        const char *src = wd_attr(n, "src"), *sd = wd_attr(n, "srcdoc"), *lz = wd_attr(n, "loading"); struct wpage *c = marco_de(n);
        if (!c) {
            if (lz && wu_strieq(lz, "lazy")) { int x, y, w, h; if (!wl_node_rect(p->lay, n, &x, &y, &w, &h) || y > p->sy + p->vh * 2 || y + h < p->sy - p->vh) continue; }
            if (!(c = marco_haz(p, n))) { if (!(n->flags & WNF_IMGEV)) { n->flags |= WNF_IMGEV; if (p->js) (void)wjs_dispatch(p->js, n, "load", 0, 0, 0, 0, 0); if (!p->doc || p->dead || p->nav_pending) return; } continue; }
        } else { if (src) while (wu_isspace(*src)) src++; if ((sd || (src && *src)) && (!(n->flags & WNF_IMGEV) || marco_huella(sd ? "" : src, sd) != c->marco_h)) { n->flags |= WNF_IMGEV; marco_ve_a(p, c, src ? src : "", sd); } }
        if (n->box) { int w = wmax_i(16, n->box->w - n->box->bl - n->box->br - n->box->pl - n->box->pr), h = wmax_i(16, n->box->cont_h); if (w != c->vw || h != c->vh) wp_set_viewport(c, w, h); }
    }
    for (int i = 0; i < PAG_N; i++) { struct wpage *c = s_pags[i]; if (c && c->marco_de == p->id && !(c->marco_n->flags & WNF_INDOC) && !c->in_script) marco_suelta(c); }
}
/* el turno de los marcos de p, tras el suyo. Devuelve en cuantos ms volver */
static int marcos_gira(struct wpage *p, uint64_t ahora, int r)
{
#if defined(SOMA_DL)
    for (int i = 0; i < 8; i++) if (s_mhuer[i] && s_mhuer[i]->hecho) { mtrae_suelta(s_mhuer[i]); s_mhuer[i] = 0; }
#endif
    if (p->dead || !p->doc || p->in_script || p->dlg.on) return r;
    uint64_t k = ((uint64_t)p->gen << 32) ^ (uintptr_t)p->lay ^ ((uint64_t)(uint32_t)(p->sy / 200) << 8) ^ p->script_phase ^ ((uint64_t)wd_marco_src << 40); if (p->doc->hay_marco && k != p->marco_k) { p->marco_k = k; marcos_mira(p); if (p->dead || !p->doc || p->nav_pending) return 1; }
    if (!p->doc->hay_marco) return r;
    for (int i = 0; i < PAG_N; i++) {
        struct wpage *c = s_pags[i]; if (!c || c->marco_de != p->id || c->dead) continue;
        if (c->oculta != p->oculta) pag_visible(c, !p->oculta);
        if (c->trae) { if (!c->trae->hecho) marco_red(); if (c->trae->hecho) marco_monta(c); else { if (r > 8) r = 8; continue; } if (s_pags[i] != c) continue; }
        int n = c->late_en > ahora ? (int)(c->late_en - ahora) : wp_tick(c, ahora); if (s_pags[i] != c) continue;
        if (c->late_en <= ahora) c->late_en = ahora + (uint64_t)(p->oculta ? 1000 : n < 1 ? 1 : n);
        if (n < r) r = n;
        if (c->marco_t0 != c->load_t0) { c->marco_t0 = c->load_t0; c->marco_load = 0; }      /* SOMA_1129: otra carga (un enlace con target, uno de dentro, location): otro load, y cuando este */
        if (!c->marco_load && c->doc && !c->nav_pending && !c->script_phase && c->phase != WP_FETCH && c->phase != WP_RES && c->phase != WP_SCRIPT) { c->marco_load = 1; if (p->js) { (void)wjs_dispatch(p->js, c->marco_n, "load", 0, 0, 0, 0, 0); if (p->dead || !p->doc || p->nav_pending) return 1; if (s_pags[i] != c) continue; } }
        uint64_t v = marco_vista(c); if (v != c->marco_v) { c->marco_v = v; p->anim_tick++; vivo_cambia(p, VIV_MARCO(c)); r = r > 4 ? 4 : r; }
        if (c->media_seq != c->marco_media) { int x, y, w, h; c->marco_media = c->media_seq; if (wl_node_rect(p->lay, c->marco_n, &x, &y, &w, &h)) { wu_copy(p->media_url, c->media_url, sizeof p->media_url); p->media_x = c->media_x + x; p->media_y = c->media_y + y; p->media_w = c->media_w; p->media_h = c->media_h; p->media_seq++; } }
        if (c->scroll_req) { p->scroll_req += c->scroll_req; c->scroll_req = 0; }
    }
    return r;
}
int wp_tick(struct wpage *p, uint64_t now) { int r = wp_tick0(p, now); if (pag_viva(p) && p->anc_hasta) ancla_sigue(p, now); return pag_viva(p) ? marcos_gira(p, now, r) : r; }
/* pintar: lo llama web_layout.c. 1 = pintado */
int wl_marco_pinta(const struct wnode *n, int x, int y, int w, int h)
{
    struct wpage *c = marco_de(n); if (!c) return 0;
    if (s_viv_p && s_viv_p->id == c->marco_de) vivo_apunta(s_viv_p, VIV_MARCO(c));      /* SOMA_1113: tambien si aun esta en blanco: ahi saldra */
    if (!c->lay || w <= 0 || h <= 0) return 0;
    c->lay->marco = 1; wl_paint(c->lay, x, y, w, h, c->sx, c->sy);
    int t = c->lay->doc_h; if (t > h + 1 && h > 30) { int b = h * h / t; if (b < 18) b = 18; fb_fill_rrect_aa(x + w - 7, y + 1 + (int)((int64_t)(h - b - 2) * c->sy / (t - h)), 5, b, 2, 0x66808080u); }   /* su barra */
    return 1;
}
/* el marco bajo ese punto de la pagina p, y el punto en la suya */
static struct wpage *marco_en(struct wpage *p, struct wpage *fijo, int px, int py, int *cx, int *cy)
{
    if (!p->lay || p->lay_busy || !p->doc || !p->doc->hay_marco) return 0;
    struct wpage *c = fijo; if (!c) { struct wnode *n = wl_hit(p->lay, px, py, 0, 0); if (!n || n->tag != WT_IFRAME || !(c = marco_de(n))) return 0; }
    struct wlcaja k; if (!c->lay || !wl_caja(p->lay, c->marco_n, p->sx, p->sy, &k)) return 0;
    *cx = px - p->sx - k.x - k.bl - k.pl + c->sx; *cy = py - p->sy - k.y - k.bt - k.pt + c->sy; return c;
}
/* baja hasta la pagina que de verdad esta bajo el punto */
struct wpage *wp_bajo(struct wpage *p, int *x, int *y) { for (int g = 0; g < 5; g++) { int cx, cy; struct wpage *c = marco_en(p, 0, *x, *y, &cx, &cy); if (!c) break; p = c; *x = cx; *y = cy; } return p; }
/* la que tiene el teclado; dx, dy: donde cae su origen en la de fuera */
struct wpage *wp_foco(struct wpage *p, int *dx, int *dy)
{
    int x = 0, y = 0; for (int g = 0; g < 5 && p->marco_foco && marco_vivo(p->marco_foco); g++) { struct wpage *c = p->marco_foco; int cx, cy; if (!marco_en(p, c, 0, 0, &cx, &cy)) break; x -= cx; y -= cy; p = c; }
    if (dx) *dx = x;
    if (dy) *dy = y;
    return p;
}
/* el raton: 1 = es de un marco (*r: lo que dijo) */
static int marco_raton(struct wpage *p, int que, int px, int py, int boton, int mods, int nc, int *r)
{
    if (!p->doc || (!p->doc->hay_marco && !p->marco_sobre)) return 0;
    int cx = 0, cy = 0; if (p->marco_sobre && !marco_vivo(p->marco_sobre)) p->marco_sobre = 0;
    if (p->marco_foco && !marco_vivo(p->marco_foco)) p->marco_foco = 0;
    if (p->marco_cap && !marco_vivo(p->marco_cap)) p->marco_cap = 0;
    if (que == RAT_FUERA) { if (p->marco_sobre) { (void)wp_raton(p->marco_sobre, RAT_FUERA, 0, 0, 0, 0, 0); p->marco_sobre = 0; } return 0; }
    struct wpage *c = p->rat_bot || p->rango || p->bar_n ? 0 : marco_en(p, p->marco_cap, px, py, &cx, &cy);
    if (que == RAT_MUEVE && c != p->marco_sobre) {
        if (p->marco_sobre) (void)wp_raton(p->marco_sobre, RAT_FUERA, 0, 0, 0, 0, 0);
        int entra = c && !p->marco_sobre; p->marco_sobre = c; if (entra) { p->marco_paso = 1; (void)wp_raton(p, que, px, py, boton, mods, nc); p->marco_paso = 0; if (!marco_vivo(c)) return 1; }   /* la de fuera ve entrar en el <iframe>, y ya no se entera de mas */
    }
    if (que == RAT_PULSA) { if (c != p->marco_foco && p->marco_foco) { struct wpage *a = p->marco_foco; p->marco_foco = 0; set_focus(a, 0); if (!marco_vivo(c)) c = 0; } if (c) { p->user_acted = 1; p->t_gesto = now_ms(); p->rat_no = 1; if (p->focus) set_focus(p, 0); p->marco_foco = c; p->marco_cap = c; } }
    if (!c) return 0;
    int v = wp_raton(c, que, cx, cy, boton, mods, nc); if (que == RAT_SUELTA) p->marco_cap = 0;
    if (r) *r = v;
    return 1;
}
