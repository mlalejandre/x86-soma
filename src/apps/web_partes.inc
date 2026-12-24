/* SOMA_990_PARTES (incluido en web_css.c): los trozos de un control que se visten desde CSS: ::-webkit-slider-thumb, ::file-selector-button, ::marker,
 * ::selection, ::-webkit-scrollbar... Un estilo entero ocupa mucho y suelen ser iguales en toda la pagina: se comparten (la clave son sus reglas y lo que
 * heredan) y el nodo solo guarda cual le toca (wstyle.par). Se rehacen en cada calculo de estilos. */
static const struct { const char *n; uint8_t k; } PT_NOM[] = {
    { "-webkit-slider-thumb", PT_BOTON }, { "-moz-range-thumb", PT_BOTON }, { "-webkit-slider-runnable-track", PT_CARRIL }, { "-moz-range-track", PT_CARRIL }, { "file-selector-button", PT_ARCHIVO }, { "-webkit-file-upload-button", PT_ARCHIVO },
    { "marker", PT_MARCA }, { "selection", PT_SELEC }, { "-moz-selection", PT_SELEC }, { "-webkit-scrollbar", PT_BARRA }, { "-webkit-scrollbar-thumb", PT_BARRA_B }, { "-webkit-progress-bar", PT_PROG }, { "-webkit-meter-bar", PT_PROG },
    { "-webkit-progress-value", PT_PROG_V }, { "-webkit-meter-optimum-value", PT_PROG_V } };
/* 16 + cual, o 0. Las de Mozilla no se entienden en Chrome ni en Safari: tampoco aqui */
static int parte_de(const char *nm) { if (wu_starts(nm, "-moz-")) return 0; for (unsigned i = 0; i < sizeof PT_NOM / sizeof *PT_NOM; i++) if (wu_streq(PT_NOM[i].n, nm)) return 16 + PT_NOM[i].k; return 0; }
struct wparte { uint64_t clave; struct wparte *sig; struct wstyle st; const char *txt; };
static int parte_sirve(const struct wnode *n, const struct wstyle *st, int k)
{
    const char *t = n->tag == WT_INPUT ? wd_attr(n, "type") : 0;
    switch (k) {
    case PT_BOTON: case PT_CARRIL: return t && wu_strieq(t, "range"); case PT_ARCHIVO: return t && wu_strieq(t, "file"); case PT_PROG: case PT_PROG_V: return n->tag == WT_PROGRESS || n->tag == WT_METER;
    case PT_MARCA: return st->display == D_LIST_ITEM; case PT_BARRA: case PT_BARRA_B: return st->overflow_x == 2 || st->overflow_y == 2 || n->tag == WT_TEXTAREA || n->tag == WT_HTML || n->tag == WT_BODY;
    }
    return 1;
}
static void parte_haz(struct wcss *c, struct wnode *n, struct wstyle *st, int k, struct wrule **m, int nm)
{
    if (!parte_sirve(n, st, k)) return;
    sort_rules(c, m, nm);
    uint64_t h = 1469598103934665603ull ^ (uint64_t)k;
#define PM(x) (h = (h ^ (uint64_t)(x)) * 1099511628211ull, h ^= h >> 31)
    for (int i = 0; i < nm; i++) PM((uintptr_t)m[i]);
    PM(st->color); PM(st->font_px); PM((uintptr_t)st->vars); PM(st->bold | st->italic << 1 | st->mono << 2 | st->serif << 3 | st->wfam << 8); PM(st->peso); PM(st->fvar | st->fancho << 8); PM(st->frasg | st->fr_num << 8 | st->fr_lig << 16); PM(st->fr_caps | st->fr_kern << 8); PM(st->letter_sp); PM(st->acento); PM(st->lh_val); PM(st->lh_mode); PM(st->width.px); PM(st->sin_ap);
#undef PM
    for (int i = 0; i < c->npar; i++) if (c->par[i]->clave == h) { st->par[k] = (uint16_t)(i + 1); return; }
    if (c->npar >= 1000) return;
    if (c->npar >= c->cpar) {
        int q = c->cpar ? c->cpar * 2 : 32; struct wparte **t = (struct wparte **)kmalloc(sizeof *t * (size_t)q); if (!t) return;
        memset(t, 0, sizeof *t * (size_t)q); if (c->par) { memcpy(t, c->par, sizeof *t * (size_t)c->cpar); kfree(c->par); }
        c->par = t; c->cpar = q;
    }
    struct wparte *p = c->par[c->npar]; if (!p) { p = (struct wparte *)wa_zalloc(&c->d->ar, sizeof *p); if (!p) return; c->par[c->npar] = p; }
    p->clave = h; st->par[k] = (uint16_t)++c->npar;
    init_style(&p->st, st); p->st.sin_ap = 0; p->st.box_sizing = k == PT_BOTON || k == PT_CARRIL; if (k == PT_SELEC) p->st.color = 1;
    struct actx a; a.par = st; a.c = c; a.lc.root_px = c->root_px ? c->root_px : (int)WZ(16); a.lc.vw = c->vw; a.lc.vh = c->vh; a.lc.font_px = st->font_px; a.lc.cqw = c->vw; a.lc.cqh = c->vh;
    c->pc_len = -1; cascade_pass(c, &p->st, &a, m, nm, 0, 0, 0); cascade_pass(c, &p->st, &a, m, nm, 0, 0, 1);
    for (int i = 0; i < 4; i++) if (p->st.border_color[i] == 1) p->st.border_color[i] = p->st.color;
    font_resolve(c, &p->st); tf_fija(&p->st); fo_fija(&a, &p->st); ef_fija(&a, &p->st); pi_fija(&a, &p->st);
    char txt[128]; int tl = k == PT_MARCA && c->pc_len >= 0 ? eval_content(c, n, c->pc, c->pc_len, txt, (int)sizeof txt - 1) : -1; p->txt = tl >= 0 ? css_guarda(c, txt, (uint32_t)tl) : 0;
}
const struct wstyle *wc_parte(const struct wcss *c, const struct wstyle *st, int k) { int i = c && st ? st->par[k] : 0; return i && i <= c->npar ? &c->par[i - 1]->st : 0; }
const char *wc_parte_txt(const struct wcss *c, const struct wstyle *st, int k) { int i = c && st ? st->par[k] : 0; return i && i <= c->npar ? c->par[i - 1]->txt : 0; }
static void partes_fuentes(struct wcss *c) { for (int i = 0; i < c->npar; i++) font_resolve(c, &c->par[i]->st); }      /* SOMA_1038 */
