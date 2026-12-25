/* SOMA_1119 (incluido en web_page.c): <use href="iconos.svg#campana">: dibujos que estan en otro archivo del mismo sitio. Se piden la primera vez que hay que pintar uno (el
 * pintado solo lo apunta: la red va en el turno de la pagina) y cada archivo se lee una vez, en su propio documento, aparte del de la pagina */
#define DIB_N 24
#define DIB_MAX (8u << 20)
struct dibf { struct wpage *p; uint64_t t0; char *url, *ref; int est; volatile int hecho; struct wn_resp rs; struct wdoc *d; struct wnode *r; };      /* est: 0 apuntado, 1 en la red, 2 leido, 3 no se puede */
static struct dibf *s_dib[DIB_N]; static int s_dib_n;
static void dib_job(void *a)
{
    struct dibf *j = (struct dibf *)a; struct wn_req rq; memset(&rq, 0, sizeof rq); rq.url = j->url; rq.referer = j->ref; rq.timeout_ms = 15000; rq.sigue = 1; rq.max_body = DIB_MAX; rq.want_binary = 1; rq.accept = "image/svg+xml,*/*;q=0.8"; rq.sec_dest = "image";
    if (hc_fetch(&rq, &j->rs) != 0 || j->rs.status < 200 || j->rs.status >= 300 || j->rs.corte) wn_free(&j->rs);
    j->hecho = 1;
}
static void dib_suelta(int i) { struct dibf *j = s_dib[i]; s_dib[i] = 0; s_dib_n--; if (j->est == 1) wn_free(&j->rs); if (j->d) wd_free(j->d); kfree(j->url); kfree(j->ref); kfree(j); }
/* el nodo de href ("iconos.svg#campana"); 0 = aun no esta, o no puede ser */
const struct wnode *wl_svg_fuera(void *ud, const char *href)
{
    struct wpage *p = (struct wpage *)ud; const char *h = href ? wu_strchr(href, '#') : 0; if (!p || !p->doc || !h || h == href || !h[1] || wu_startsi(href, "data:")) return 0;
    char u[WN_URL_MAX], a[164], b[164]; abs_url(p, href, u, sizeof u); { char *q = (char *)wu_strchr(u, '#'); if (q) *q = 0; }
    int hueco = -1; for (int i = 0; i < DIB_N; i++) { struct dibf *j = s_dib[i]; if (!j) { if (hueco < 0) hueco = i; continue; } if (j->p == p && j->t0 == p->load_t0 && wu_streq(j->url, u)) return j->est == 2 ? wd_by_id(j->r, h + 1) : 0; }
    if (hueco < 0 || wu_streq(u, p->url)) return 0;
    origen_de(u, a, sizeof a); origen_de(p->url, b, sizeof b); struct dibf *j = (struct dibf *)kmalloc(sizeof *j); if (!j) return 0;
    memset(j, 0, sizeof *j); j->p = p; j->t0 = p->load_t0; j->url = sdup(u); j->ref = sdup(p->url); if (!j->url || !j->ref) { kfree(j->url); kfree(j->ref); kfree(j); return 0; }
    if (!wu_streq(a, b)) { j->est = 3; wlog(1, "un <use> no puede traer dibujos de otro sitio"); }
    s_dib[hueco] = j; s_dib_n++; return 0;
}
static int dib_gira(struct wpage *p)                                     /* en cuantos ms volver; -1: nada */
{
    int r = -1; if (!s_dib_n) return -1;
    for (int i = 0; i < DIB_N; i++) {
        struct dibf *j = s_dib[i]; if (!j) continue;
        int mia = j->p == p && j->t0 == p->load_t0;
        if (!mia) { if ((j->p == p || !pag_viva(j->p)) && (j->est != 1 || j->hecho)) dib_suelta(i); continue; }
        if (j->est == 0) {
            j->est = 1;
#if defined(SOMA_DL)
            if (wdl_start(dib_job, j) != 0) j->est = 0;
#else
            dib_job(j);
#endif
            r = 4;
        }
        if (j->est != 1) continue;
        r = 4;
#if defined(SOMA_DL)
        if (!j->hecho) wdl_pump();                                     /* sin otra cosa en la red, nadie mas lo mueve */
#endif
        if (!j->hecho) continue;
        j->est = 3; if (j->rs.body && j->rs.len && (j->d = wd_new()) != 0) { j->r = wd_doc_nuevo(j->d, (const char *)j->rs.body, j->rs.len, 1); if (!j->r) j->r = wd_doc_nuevo(j->d, (const char *)j->rs.body, j->rs.len, 0); if (j->r) j->est = 2; }
        wn_free(&j->rs); memset(&j->rs, 0, sizeof j->rs); if (j->est == 2) { wd_gen++; p->gen++; }
    }
    return r;
}
