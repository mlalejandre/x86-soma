/* SOMA_984_PESTANAS (incluido en web_page.c): varias paginas vivas en el mismo proceso, una por pestana. La interfaz elige cual se ve (wp_pag_ve); las
 * demas siguen con su JavaScript, su red y sus temporizadores, mas despacio y sin pintarse (wp_pags_late). Aqui estan tambien window.open, opener,
 * postMessage entre ventanas, BroadcastChannel y el evento storage. Los numeros de pestana los pone la interfaz; los de las que abre una web, PAG_WEB. */
#define PAG_N 48
#define PAG_WEB 0x40000000u
#define PAG_COLA (16u << 20)
struct wpmsj { struct wpmsj *sig; uint32_t de, n; int que; char origen[164]; char d[]; };      /* que: 21 postMessage, 22 canal ("nombre\\0datos"), 23 storage, 24 visible o no */
static struct wpage *s_pags[PAG_N]; static uint32_t s_pag_sig = PAG_WEB;
uint32_t wp_pag_gen;                                                    /* sube cuando la interfaz tiene que mirar la lista: titulo nuevo, ventana nueva, cerrar */
static void pag_alta(struct wpage *p) { for (int i = 0; i < PAG_N; i++) if (!s_pags[i]) { s_pags[i] = p; return; } }
static void pag_vacia(struct wpage *p) { for (struct wpmsj *m = p->msj, *s; m; m = s) { s = m->sig; kfree(m); } p->msj = 0; p->msj_n = 0; }
static void pag_baja(struct wpage *p) { pag_vacia(p); for (int i = 0; i < PAG_N; i++) if (s_pags[i] == p) s_pags[i] = 0; }
static int pag_viva(const struct wpage *p) { for (int i = 0; i < PAG_N; i++) if (p && s_pags[i] == p) return 1; return 0; }
static struct wpage *pag_de(uint32_t id) { for (int i = 0; i < PAG_N; i++) if (s_pags[i] && s_pags[i]->id == id && id && !(s_pags[i]->quiere & WPQ_CERRAR)) return s_pags[i]; return 0; }
static void pag_origen(const struct wpage *p, char *o, uint32_t cap)
{
    if (wu_startsi(p->url, "http://") || wu_startsi(p->url, "https://")) wn_url_origin(p->url, o, cap); else if (p->abre_origen[0]) wu_copy(o, p->abre_origen, cap); else wu_copy(o, "null", cap);
}
static void pag_manda(struct wpage *q, uint32_t de, int que, const char *origen, const char *d, uint32_t n)
{
    if (!q || q->msj_n + n > PAG_COLA) return;
    struct wpmsj *m = (struct wpmsj *)kmalloc(sizeof *m + n + 1), **f = &q->msj; if (!m) return;
    m->sig = 0; m->de = de; m->que = que; m->n = n; wu_copy(m->origen, origen, sizeof m->origen); memcpy(m->d, d, n); m->d[n] = 0; while (*f) f = &(*f)->sig; *f = m; q->msj_n += n;
}
/* a las demas del mismo origen */
static void pag_difunde(struct wpage *p, int que, const char *d, uint32_t n)
{
    char o[164], q[164]; pag_origen(p, o, sizeof o); if (wu_streq(o, "null")) return;
    for (int i = 0; i < PAG_N; i++) if (s_pags[i] && s_pags[i] != p && s_pags[i]->js) { pag_origen(s_pags[i], q, sizeof q); if (wu_streq(o, q)) pag_manda(s_pags[i], p->id, que, o, d, n); }
}
static void pag_storage(struct wpage *p, const char *k, const char *antes, const char *v)     /* k = 0: clear. "K<clave>\\0A<antes>\\0V<nuevo>\\0"; en minusculas: null */
{
    int hay = 0; for (int i = 0; i < PAG_N; i++) hay += s_pags[i] && s_pags[i] != p; if (!hay) return;
    struct wb b = {0}; const char *L[3] = { k, antes, v }; for (int i = 0; i < 3; i++) { wb_addc(&b, L[i] ? "KAV"[i] : "kav"[i]); wb_add(&b, L[i] ? L[i] : ""); wb_addc(&b, 0); }
    if (!b.err) pag_difunde(p, 23, b.p, b.len);
    wb_free(&b);
}
static int pag_reparte(struct wpage *p)                                  /* lo que le ha llegado a p; 1 = algo */
{
    int r = 0; if (!p->js || !p->doc || p->in_script || p->script_phase) return 0;
    for (int k = 0; p->msj && k < 100; k++) { struct wpmsj *m = p->msj; p->msj = m->sig; p->msj_n -= m->n; r = 1; wjs_red_ev(p->js, (int)m->de, m->que, 0, m->d, m->n, m->origen); kfree(m); if (p->dead || p->nav_pending) break; }
    return r;
}
/* una pagina abre otra. Solo con un gesto del usuario: lo demas son anuncios */
static void pag_nombra(struct wpage *p, const char *s, uint32_t n) { char *q = n && n < (4u << 20) ? (char *)kmalloc(n + 1) : 0; if (q) { memcpy(q, s, n); q[n] = 0; } if (p->nombre) kfree(p->nombre); p->nombre = q; }
static struct wpage *marco_llamado(struct wpage *p, const char *nombre);
static struct wpage *pag_abre(struct wpage *p, const char *url, const char *nombre, int suelta)
{
    { struct wpage *c = marco_llamado(p, nombre); if (c) { if (url[0]) queue_nav(c, url, 0); return c; } }      /* SOMA_1119 */
    if (nombre && *nombre && nombre[0] != '_') for (int i = 0; i < PAG_N; i++) { struct wpage *q = s_pags[i]; if (q && q != p && q->nombre && wu_streq(q->nombre, nombre) && (q->abridor == p->id || p->abridor == q->id) && !(q->quiere & WPQ_CERRAR)) { if (url[0]) queue_nav(q, url, 0); q->quiere |= WPQ_FOCO; wp_pag_gen++; return q; } }
    if (wp_url_is_local(url) && !wp_doc_is_local(p)) { wlog(1, "bloqueado: la pagina intento abrir un archivo local"); return 0; }
    if (!p->t_gesto || now_ms() - p->t_gesto > 5000) { set_status(p, WPS_ERR, "Ventana emergente bloqueada"); wlog(1, "ventana emergente bloqueada: no la pidio el usuario"); return 0; }
    int n = 0; for (int i = 0; i < PAG_N; i++) n += s_pags[i] && !s_pags[i]->marco_de;
    if (n >= 22) return 0;
    struct wpage *q = wp_new(); if (!q) return 0;
    wp_set_viewport(q, p->vw, p->vh); q->abridor = suelta ? 0 : p->id; q->oculta = 1; q->quiere = WPQ_NUEVA | WPQ_FOCO; pag_origen(p, q->abre_origen, sizeof q->abre_origen); if (nombre && nombre[0] != '_') pag_nombra(q, nombre, wu_strlen(nombre));
    wu_copy(q->nav_url, url[0] ? url : "about:blank", sizeof q->nav_url); q->nav_mode = 0; q->nav_pending = 1; wu_copy(q->url, q->nav_url, sizeof q->url);
    wp_pag_gen++; return q;
}
/* op: 0 abrir (a: url, b: nombre, id: 1 sin opener) -> numero o 0; 1 postMessage (a: datos, b: a que origen); 2 cerrada?; 3 cerrar (id 0: esta); 4 foco; 5 ir a (a);
 * 6 su direccion, si es del mismo origen, en *out; 7 canal (a); 8 la que abrio esta; 9 nombre de esta (a, si no es null) en *out */
static int host_ventana(void *ud, int op, uint32_t id, const char *a, uint32_t an, const char *b, char **out)
{
    struct wpage *p = (struct wpage *)ud, *q = id ? pag_de(id) : p; char o[164], m[164];
    switch (op) {
    case 0: { char u[WN_URL_MAX]; if (a[0]) abs_url(p, a, u, sizeof u); else u[0] = 0; q = pag_abre(p, u, b, (int)id); return q ? (int)q->id : 0; }
    case 1: if (!q) return 0;
        if (b[0] && b[0] != '*') { pag_origen(q, m, sizeof m); if (b[0] == '/') pag_origen(p, o, sizeof o); else wn_url_origin(b, o, sizeof o); if (!wu_streq(o, m)) { wlog(1, "postMessage: el destino es de otro origen"); return 0; } }
        pag_origen(p, o, sizeof o); pag_manda(q, p->id, 21, o, a, an); return 1;
    case 2: return !q;
    case 3: if (!q || (q == p && !p->abridor && p->hn > 1)) return 0; q->quiere |= WPQ_CERRAR; wp_pag_gen++; return 1;
    case 4: if (q && p->t_gesto && now_ms() - p->t_gesto < 5000) { q->quiere |= WPQ_FOCO; wp_pag_gen++; } return 0;
    case 5: if (q) { char u[WN_URL_MAX]; abs_url(p, a, u, sizeof u); if (!wu_startsi(u, "javascript:")) queue_nav(q, u, 0); } return 0;
    case 6: if (!q) return 0; pag_origen(p, o, sizeof o); pag_origen(q, m, sizeof m); if (!wu_streq(o, m)) return 0; *out = sdup(q->url); return 1;
    case 7: pag_difunde(p, 22, a, an); return 1;
    case 8: return p->abridor && pag_de(p->abridor) ? (int)p->abridor : 0;
    case 10: return (int)p->marco_de;                                     /* SOMA_991: la de fuera, la primera, y la que hay en un <iframe> (a: su nodo) */
    case 11: return p->marco_de ? (int)marco_raiz(p)->id : 0;
    case 12: { struct wpage *c = a ? marco_haz(p, (struct wnode *)(uintptr_t)a) : 0; return c ? (int)c->id : 0; }
    case 13: case 14: {                                                  /* SOMA_1119: el documento de un marco del mismo sitio: 13, como esta (cambios, estado, medidas); 14, su HTML */
        if (!q || q == p || !q->doc || !q->doc->root) return 0;
        pag_origen(p, o, sizeof o); pag_origen(q, m, sizeof m); if (!wu_streq(o, m)) return 0;
        if (op == 14) { struct wb w = {0}; for (const struct wnode *n = q->doc->root->first; n; n = n->next) wd_outer_html(n, &w, 0); if (w.err || !w.p) { wb_free(&w); return 0; } *out = w.p; return 1; }
        char t[160]; int k = 0; const int64_t v[6] = { q->gen, q->script_phase || q->phase == WP_FETCH ? 0 : q->phase == WP_IDLE ? 2 : 1, q->lay ? q->lay->doc_w : 0, q->lay ? q->lay->doc_h : 0, q->vw, q->vh };
        for (int i = 0; i < 6; i++) { if (i) t[k++] = ' '; k += wu_itoa(v[i], t + k); }
        t[k] = 0; *out = sdup(t); return 1; }
    case 9: if (a) pag_nombra(p, a, wu_strlen(a)); *out = sdup(p->nombre ? p->nombre : ""); return 1;
    }
    return 0;
}
static int host_oculta(void *ud) { return ((struct wpage *)ud)->oculta; }
/* ---- para la interfaz (websvc.c, el banco) */
struct wpage *wp_pag_id(uint32_t id) { return pag_de(id); }
static void pag_visible(struct wpage *p, int si) { if (p->oculta == !si) return; p->oculta = !si; p->t_visto = now_ms(); if (p->js) pag_manda(p, 0, 24, "", si ? "1" : "0", 1); }
/* la pestana id pasa a ser la que se ve. *viva: 1 = seguia aqui; 0 = es nueva y vacia (o no hay memoria: 0) */
struct wpage *wp_pag_ve(uint32_t id, int vw, int vh, int *viva)
{
    struct wpage *p = pag_de(id); *viva = p ? p->fondo ? 2 : 1 : 0; if (!p) { p = wp_new(); if (!p) return 0; p->id = id; }
    for (int i = 0; i < PAG_N; i++) if (s_pags[i] && s_pags[i] != p && !s_pags[i]->marco_de) pag_visible(s_pags[i], 0);   /* los marcos siguen a su pagina */
    p->quiere &= WPQ_CERRAR; if (p->vw != vw || p->vh != vh) wp_set_viewport(p, vw, vh);
    if (p->fondo) { p->fondo = 0; if (!p->trae) p->load_t0 = now_ms(); }      /* SOMA_1332: el tiempo de sus scripts empieza ahora */
    pag_visible(p, 1); return p;
}
#ifdef WEB_HOST_TEST
int wp_marcos(struct wpage **o, int max) { int n = 0; for (int i = 0; i < PAG_N && n < max; i++) if (s_pags[i] && s_pags[i]->marco_de) o[n++] = s_pags[i]; return n; }      /* SOMA_1039: el banco: motor -F */
#endif
int wp_pags(struct wpage **o, int max) { int n = 0; for (int i = 0; i < PAG_N && n < max; i++) if (s_pags[i] && !s_pags[i]->marco_de) o[n++] = s_pags[i]; return n; }
/* las que no se ven: cada una cuando le toca (con red en marcha, pronto; si no, una vez por segundo). Devuelve en cuantos ms volver */
int wp_pags_late(struct wpage *vista, uint64_t ahora)
{
    int r = 1000;
    for (int i = 0; i < PAG_N; i++) {
        struct wpage *q = s_pags[i]; if (!q || q == vista || q->dead || q->dlg.on || q->marco_de) continue;
        if (ahora >= q->late_en) { int n = wp_tick(q, ahora), carga = q->script_phase || q->nav_pending || q->phase != WP_IDLE, calma = q->trae || (q->fondo && q->script_phase); if (s_pags[i] != q) continue;
            if (!q->dead && q->doc) update_title(q);
            uint32_t g = wu_hash(q->title, wu_strlen(q->title)); q->late_en = ahora + (uint64_t)(calma ? (n < 8 ? 8 : n > 100 ? 100 : n) : carga ? 1 : q->red_viva ? (n < 30 ? 30 : n > 250 ? 250 : n) : 1000); if (g != q->tit_h) { q->tit_h = g; wp_pag_gen++; } }
        int f = q->late_en > ahora ? (int)(q->late_en - ahora) : 1; if (f < r) r = f;
    }
    return r;
}
/* hace falta memoria: fuera la que lleva mas tiempo sin verse (al volver a ella se carga otra vez). 0 = no hay cual */
int wp_pags_desaloja(const struct wpage *vista)
{
    struct wpage *m = 0; for (int i = 0; i < PAG_N; i++) { struct wpage *q = s_pags[i]; if (!q || q == vista || q->marco_de || q->in_script || q->dlg.on || (vista && (q->abridor == vista->id || vista->abridor == q->id))) continue; if (!m || q->t_visto < m->t_visto) m = q; }
    if (!m) return 0;
    wp_free(m); return 1;
}
