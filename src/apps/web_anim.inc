/* SOMA_964_ANIMACIONES: transiciones, @keyframes y element.animate() (incluido en web_page.c). Antes solo se avisaba de que "habian acabado":
 * nada se movia. Cada elemento que tiene algo de esto lleva un wmov con su estilo sin animar (base) y sus tramos. Al recalcular estilos,
 * an_nodo compara el estilo nuevo con el anterior (y ahi empiezan las transiciones); an_paso, en cada cuadro, pone en n->st lo que toca.
 * Lo que solo cambia el dibujo (opacidad, transform, colores) no vuelve a maquetar; un ancho maqueta sin recalcular estilos. */
struct wtramo {
    struct wtramo *sig; uint8_t clase, dir, fill, quieto, avisado, acabado, ini_ok, nuevo;   /* clase: 1 transicion, 2 @keyframes, 3 JavaScript; dir: bit0 al reves, bit1 alterna; fill: bit0 antes, bit1 despues */
    uint64_t g; int64_t t0, local, local0; int32_t ms, delay, fin; int64_t veces, vez, vel; const char *cv, *ecv; uint32_t cn, ecn;   /* t0: hora en que local = 0; vel: Q16 */
    const char *nom; const struct wkfs *K; struct wa_arena ar; int32_t rf; uint32_t id; struct wstyle *A, *B, *R;
};
struct wmov { struct wnode *n; struct wmov *sig, *ant; struct wtramo *t; uint32_t vuelta; uint8_t visto, toco; struct wstyle base; struct wsvgp bsv; struct wmzb txt[SVP_N]; };   /* SOMA_987: bsv, los textos de base; txt, donde van los mezclados */
struct west2 { struct wstyle s; struct wsvgp v; };
static struct wstyle *est_nuevo(const struct wstyle *s) { struct west2 *e = (struct west2 *)kmalloc(sizeof *e); if (!e) return 0; memset(&e->v, 0, sizeof e->v); wc_est_copia(&e->s, &e->v, s); return &e->s; }
enum { AV_TRUN = 0, AV_TSTART, AV_TEND, AV_TCANCEL, AV_ASTART, AV_AITER, AV_AEND, AV_ACANCEL, AV_SBEGIN, AV_SEND };
struct wanev { struct wnode *n; uint8_t que; const char *nom; int32_t ms; };
#define AN_MAX 6000

static int an_off(void) { static int v = -1; if (v < 0) v = web_feat_off("anima"); return v || g_wl181_off; }
static void an_avisa(struct wpage *p, struct wnode *n, int que, const char *nom, int64_t ms)
{
    if (!p->js || !nom) return;
    if (p->nanev >= p->capanev) { int k = p->capanev ? p->capanev * 2 : 64; if (k > 16384) return; struct wanev *q = (struct wanev *)kmalloc(sizeof *q * (uint32_t)k); if (!q) return; if (p->anev) { memcpy(q, p->anev, sizeof *q * (uint32_t)p->nanev); kfree(p->anev); } p->anev = q; p->capanev = k; }
    struct wanev *e = &p->anev[p->nanev++]; e->n = n; e->que = (uint8_t)que; e->nom = nom; e->ms = (int32_t)(ms < 0 ? 0 : ms > 2000000000 ? 2000000000 : ms);
}
static void an_avisa_g(struct wpage *p, struct wnode *n, int que, uint64_t g, int64_t ms)
{
    for (int k = 0; g; k++, g >>= 1) if (g & 1) { const char *s; for (int i = 0; (s = wc_ag_nombre(k, i)) != 0; i++) an_avisa(p, n, que, s, ms); }
}
static void tr_suelta(struct wtramo *t) { if (t->R && t->R != t->A) kfree(t->R); if (t->A) kfree(t->A); if (t->B) kfree(t->B); if (t->clase == 3) wa_free_all(&t->ar); kfree(t); }
static void tr_quita(struct wpage *p, struct wmov *m, struct wtramo *t, int avisa)
{
    for (struct wtramo **k = &m->t; *k; k = &(*k)->sig) if (*k == t) { *k = t->sig; break; }
    if (avisa && !t->acabado) { if (t->clase == 1) an_avisa_g(p, m->n, AV_TCANCEL, t->g, t->local - t->delay); else if (t->clase == 2) an_avisa(p, m->n, AV_ACANCEL, t->nom, t->local - t->delay); }
    tr_suelta(t);
}
static void mov_quita(struct wpage *p, struct wmov *m, int avisa)
{
    while (m->t) tr_quita(p, m, m->t, avisa);
    if (m->ant) m->ant->sig = m->sig; else p->movs = m->sig;
    if (m->sig) m->sig->ant = m->ant;
    struct wstyle *st = m->n->st;
    for (int k = 0; k < SVP_N; k++) if (m->txt[k].p) { if (st && st->svp && (st->svp_hay >> k & 1) && st->svp->v[k] == m->txt[k].p) { if (m->base.svp_hay >> k & 1) st->svp->v[k] = m->bsv.v[k]; else st->svp_hay &= ~(1ull << k); } kfree(m->txt[k].p); }
    m->n->mov = 0; p->nmov--; kfree(m);
}
static void smil_olvida(struct wpage *p); static void smil_mira(struct wpage *p); static int smil_paso(struct wpage *p, int64_t ya, int64_t *luego);   /* SOMA_987 (web_smil.inc) */
static void an_olvida(struct wpage *p) { smil_olvida(p); while (p->movs) mov_quita(p, p->movs, 0); if (p->anev) kfree(p->anev); p->anev = 0; p->nanev = p->capanev = 0; p->an_vivas = 0; p->an_maq = 0; }
static struct wmov *mov_de(struct wpage *p, struct wnode *n)
{
    if (n->mov) return n->mov;
    if (p->nmov >= AN_MAX) return 0;
    struct wmov *m = (struct wmov *)kmalloc(sizeof *m); if (!m) return 0;
    memset(m, 0, sizeof *m); m->n = n; m->sig = p->movs; if (p->movs) p->movs->ant = m; p->movs = m; p->nmov++; n->mov = m; return m;
}
static struct wtramo *tr_nuevo(struct wmov *m, int clase)            /* al final de los suyos: transiciones, @keyframes, JavaScript */
{
    struct wtramo *t = (struct wtramo *)kmalloc(sizeof *t); if (!t) return 0; memset(t, 0, sizeof *t); t->clase = (uint8_t)clase; t->vel = 65536; t->veces = 65536; t->rf = 65536; t->vez = -1;
    static uint32_t s_id; t->id = ++s_id; struct wtramo **k = &m->t; while (*k && (*k)->clase <= clase) k = &(*k)->sig; t->sig = *k; *k = t; return t;
}
/* donde esta: 0 antes, 1 durante, 2 despues. *x: el punto (Q16) si ahora pone algo; si no, -1ll << 40 */
#define AN_NADA (-(1ll << 40))
static int tr_fase(struct wtramo *t, int64_t now, int64_t *x)
{
    if (t->nuevo) { if (!t->quieto) t->local = t->local0; } else if (!t->quieto) t->local = (now - t->t0) * t->vel / 65536;
    int64_t a = t->local - t->delay, act = t->veces < 0 ? 1ll << 40 : (int64_t)t->ms * t->veces / 65536, v, k; int f = a < 0 || (t->vel < 0 && a == 0 && 0) ? 0 : a >= act ? 2 : 1;
    *x = AN_NADA;
    if (f == 0) { if (!(t->fill & 1)) return 0; v = 0; k = 0; }
    else if (f == 2) { if (!(t->fill & 2)) return 2; v = t->veces / 65536; k = t->veces % 65536; if (!k && v > 0) { v--; k = 65536; } }
    else { v = a / t->ms; k = (a % t->ms) * 65536 / t->ms; }
    int rev = (t->dir & 1) ^ ((t->dir & 2) && (v & 1)); if (rev) k = 65536 - k;
    if (f == 1) t->vez = v;
    *x = t->ecv ? wc_curva(t->ecv, t->ecn, k) : k; return f;
}
/* SOMA_1008: la que ya acabo y no se queda puesta no hace capa: la cabecera de renfe.com quedaba debajo de la foto cuando acababa de aparecer */
static int tr_viva(struct wtramo *t, int64_t now) { int64_t x; return tr_fase(t, now, &x) != 2 || (t->fill & 2); }
static uint64_t tr_pone(struct wpage *p, struct wmov *m, struct wtramo *t, int64_t now, struct wstyle *st, const struct wstyle *par, int otra)
{
    int64_t x; (void)tr_fase(t, now, &x); if (x == AN_NADA) return 0;
    wc_mz_buf = st == m->n->st ? m->txt : 0;
    if (t->clase == 1) wc_mezcla(p->css, st, t->A, t->B, wc_curva(t->cv, t->cn, x), t->g); else wc_kf_aplica(p->css, t->K, x, &m->base, par, t->cv, t->cn, st, otra);
    wc_mz_buf = 0;
    return t->g;
}
static void an_lee(struct wtramo *t, const struct wstyle *st, int i, int64_t now)     /* los datos de la animacion i de la lista (pueden cambiar en marcha) */
{
    uint32_t n; const char *s = wc_an_de(st, 1, i, &n); t->ms = wc_an_ms(s, n); if (t->ms < 0) t->ms = 0;
    t->cv = wc_an_de(st, 2, i, &t->cn); s = wc_an_de(st, 3, i, &n); t->delay = wc_an_ms(s, n); s = wc_an_de(st, 4, i, &n); t->veces = t->ms ? wc_an_veces(s, n) : 0;
    s = wc_an_de(st, 5, i, &n); t->dir = (uint8_t)(!s ? 0 : n >= 9 && wu_strnieq(s, "alternate", 9) ? (n > 9 ? 3 : 2) : n == 7 ? 1 : 0);
    s = wc_an_de(st, 6, i, &n); t->fill = (uint8_t)(!s ? 0 : n == 8 ? 2 : n == 9 ? 1 : n == 4 && (*s == 'b' || *s == 'B') ? 3 : 0);
    s = wc_an_de(st, 7, i, &n); int q = s && n == 6 && (*s == 'p' || *s == 'P');
    if (q && !t->quieto) { t->local = t->nuevo ? 0 : now - t->t0; t->quieto = 1; } else if (!q && t->quieto) { t->t0 = now - t->local; t->quieto = 0; }
}
/* SOMA_1336_ZOOM_QUIETO: al cambiar el zoom o ampliar con los dedos todas las medidas cambian a la vez, pero para la pagina no ha cambiado nada: no es motivo para
 * una transicion (con «transition: all» los bloques se iban estirando poco a poco hasta su tamano nuevo). Las que estaban a medias se dan por acabadas (an_salta, en an_antes) */
static void an_nodo(void *ud, struct wnode *n, struct wstyle *st, const struct wstyle *par, const struct wstyle *ini)
{
    struct wpage *p = (struct wpage *)ud; struct wmov *m = n->mov; int64_t now = p->an_ahora; int na = wc_an_n(st), tr = wc_tr_hay(st);
    if (!m && !na && !tr) return;
    if (an_off()) return;
    if (st->oculto) { if (m) { m->vuelta = p->an_vuelta; m->visto = 0; wc_est_copia(&m->base, &m->bsv, st); for (struct wtramo *t = m->t, *s; t; t = s) { s = t->sig; if (t->clase != 3) tr_quita(p, m, t, 1); } } return; }
    if (!m && !(m = mov_de(p, n))) return;
    m->vuelta = p->an_vuelta;
    static struct wstyle V; static struct wsvgp VS; int antes = m->visto; wc_svp_atributos(p->css, n, st); uint64_t g = antes ? wc_difiere(&m->base, st) : ini ? wc_difiere(ini, st) : 0;
    p->an_nueva = 1;
    if (p->an_salta && antes) { g = 0; for (struct wtramo *t = m->t, *s; t; t = s) { s = t->sig; if (t->clase == 1) tr_quita(p, m, t, 1); } }      /* SOMA_1336_ZOOM_QUIETO */
    if (g) {                                                             /* algo ha cambiado: lo que tenga transicion va desde lo que se ve ahora */
        wc_est_copia(&V, &VS, antes ? &m->base : ini); uint64_t van = wc_mezclable(&V, st, g); struct wtramo *ult = 0; for (struct wtramo *t = m->t; t; t = t->sig) if (t->clase == 1) ult = t;
        for (struct wtramo *t = m->t; t && t->clase == 1; t = t->sig) if (t->g & g) (void)tr_pone(p, m, t, now, &V, par, 0);
        uint32_t tope = ult ? ult->id : 0;                             /* los de despues son los que empiezan ahora */
        for (int k = 0; k < 64; k++) {
            uint64_t b = 1ull << k; int32_t ms, de; const char *cv; uint32_t cn; if (!(van & b) || !wc_tr_de(st, k, &ms, &de, &cv, &cn)) continue;
            int32_t rf = 65536; struct wtramo *r = 0;
            for (struct wtramo *t = m->t; t && t->clase == 1 && t->id <= tope; t = t->sig) if ((t->g & b) && !(wc_difiere(t->R, st) & b)) {   /* media vuelta: tarda lo que habia tardado en llegar */
                int64_t x; (void)tr_fase(t, now, &x); if (x == AN_NADA) x = 0; int64_t y = wc_curva(t->cv, t->cn, x) * t->rf / 65536 + (65536 - t->rf); if (y < 0) y = -y; if (y > 65536) y = 65536;
                rf = (int32_t)y; ms = (int32_t)((int64_t)ms * rf / 65536); if (de < 0) de = (int32_t)((int64_t)de * rf / 65536); r = t; }
            struct wtramo *t = m->t; for (; t && t->clase == 1; t = t->sig) if (t->id > tope && t->ms == ms && t->delay == de && t->cv == cv && t->rf == rf && (rf == 65536) == (t->R == t->A)) break;
            if (!t || t->clase != 1) {
                if (!(t = tr_nuevo(m, 1))) break;
                t->A = est_nuevo(&V); t->B = est_nuevo(st); t->R = r ? est_nuevo(r->B) : t->A;
                if (!t->A || !t->B || !t->R) { tr_quita(p, m, t, 0); break; }
                t->ms = ms; t->delay = de; t->cv = cv; t->cn = cn; t->rf = rf; t->fill = 3; t->t0 = now; t->nuevo = 1;
            }
            t->g |= b;
        }
        for (struct wtramo *t = m->t, *s; t && t->clase == 1; t = s) { s = t->sig;
            if (t->id > tope) { an_avisa_g(p, n, AV_TRUN, t->g, t->delay < 0 ? -t->delay : 0); continue; }
            uint64_t q = t->g & g; if (!q) continue;
            if (q == t->g) tr_quita(p, m, t, 1); else { an_avisa_g(p, n, AV_TCANCEL, q, t->local - t->delay); t->g &= ~q; } }
    }
    wc_est_copia(&m->base, &m->bsv, st); m->visto = 1;
    /* @keyframes: las que siguen en la lista siguen donde iban; las nuevas empiezan ahora */
    for (struct wtramo *t = m->t; t; t = t->sig) if (t->clase == 2) t->ini_ok = 0;
    for (int i = 0; i < na && i < 24; i++) {
        uint32_t k; const char *s = wc_an_de(st, 0, i, &k); if (!s || !k || (k == 4 && wu_strnieq(s, "none", 4))) continue;
        const struct wkfs *K = wc_keyframes(p->css, s, k); if (!K) continue;
        struct wtramo *t = m->t; for (; t; t = t->sig) if (t->clase == 2 && !t->ini_ok && wu_streq(t->nom, K->nom)) break;
        if (!t) { if (!(t = tr_nuevo(m, 2))) break; t->t0 = now; t->nom = K->nom; t->nuevo = 1; }
        t->ini_ok = 1; t->K = K; t->g = K->g; an_lee(t, st, i, now); int64_t x; if (t->acabado && tr_fase(t, now, &x) != 2) t->acabado = 0;
    }
    for (struct wtramo *t = m->t, *s; t; t = s) { s = t->sig; if (t->clase == 2 && !t->ini_ok) tr_quita(p, m, t, 1); }
    uint64_t cap = 0; for (struct wtramo *t = m->t; t; t = t->sig) { if (tr_viva(t, now)) cap |= t->g; (void)tr_pone(p, m, t, now, st, par, 1); if (!t->acabado) p->an_vivas = 1; }
    st->capa = (cap & wc_ag_clase(2)) != 0;
    if (!m->t && !tr) mov_quita(p, m, 0);
}
/* antes y despues de wc_compute */
static void pide_col(struct wpage *p, struct wnode *n, int sub);
static void pide_est(struct wpage *p, struct wnode *n, int sub) { wc_inc_marca(n, sub); if (!p->need_style) p->need_style = 2; }   /* SOMA_994: basta con el (y con lo que hereden de el) */
static int an_quieto(void *ud, struct wnode *n) { struct wmov *m = n->mov; if (m->t) return 0; m->vuelta = ((struct wpage *)ud)->an_vuelta; return 1; }
static void an_antes(struct wpage *p) { wc_mov_quieto = an_quieto; p->an_vuelta++; p->an_ahora = (int64_t)now_ms(); p->an_salta = p->an_zoom && p->an_zoom != g_wc_zoom; p->an_zoom = g_wc_zoom; wc_anima(p->css, an_nodo, p); }
static void an_despues(struct wpage *p)
{
    for (struct wmov *m = p->movs, *s; m; m = s) { s = m->sig; if (m->vuelta != p->an_vuelta) { struct wnode *n = m->n; if (!(n->flags & WNF_INDOC)) { for (struct wtramo *t = m->t; t; t = t->sig) if (t->clase == 3) { m->visto = 0; n = 0; break; } } if (n) mov_quita(p, m, 1); } }   /* ya no esta, o ya no tiene nada */
    smil_mira(p);
}
/* color y visibilidad: los hijos que lo heredaban llevan el mismo valor que tenia el padre (al acabar se recalcula todo, por si alguno coincidia) */
static int an_hereda(struct wpage *p, struct wnode *n, const struct wstyle *a, const struct wstyle *b, uint64_t g, int prof, int *svg)
{
    int toco = 0; if (prof > 60) return 0;
    for (int r = 0; r < 4; r++) {
        struct wnode *c = r == 0 ? n->first : r == 1 ? (n->shadow ? n->shadow->first : 0) : n->st ? n->st->pse[r - 2] : 0;
        for (; c; c = r < 2 ? c->next : 0) {
            if (c->type != WN_ELEM || !c->st) continue;
            if (c->tag == WT_SVG) *svg = 1;
            struct wstyle *s = c->st; int q = 0;
            if ((g & wc_ag_clase(4)) && !(c->mov && c->mov->t)) {
                if (a->color != b->color && s->color == a->color) { s->color = b->color; q = 1; for (int i = 0; i < 4; i++) if (s->border_color[i] == a->color) s->border_color[i] = b->color; }
                if (a->visibility != b->visibility && s->visibility == a->visibility) { s->visibility = b->visibility; q = 1; }
                if (a->svg_fill != b->svg_fill && s->svg_fill == a->svg_fill) { s->svg_fill = b->svg_fill; q = 1; }
                if (a->svg_stroke != b->svg_stroke && s->svg_stroke == a->svg_stroke) { s->svg_stroke = b->svg_stroke; q = 1; }
            }
            if (q) { toco = 1; wc_svg_gen += s->en_svg; (void)an_hereda(p, c, a, b, g, prof + 1, svg); }
        }
    }
    return toco;
}
/* SOMA_1034: lo animado se escribe en el estilo que ya usa la maquetacion: al recalcularlo sale igual, y hay que recolocar aunque no se vea diferencia */
static void pide_col(struct wpage *p, struct wnode *n, int sub) { p->recoloca = 1; wl_marca(n, 0); pide_est(p, n, sub); }
/* un cuadro. En ms, cuando volver; -1 si no se mueve nada */
static int an_paso(struct wpage *p, uint64_t ahora)
{
    if (!p->an_vivas || !p->css || !p->lay) return -1;
    uint32_t paso = p->an_maq_ms * 2 > 16 ? p->an_maq_ms * 2 : 16; if (paso > 100) paso = 100;
    if (!p->an_mira && ahora - p->an_t < paso) return (int)(paso - (uint32_t)(ahora - p->an_t));
    p->an_t = ahora; p->an_nueva = 1; int64_t now = (int64_t)ahora; int vivas = 0, svg = 0; int64_t luego = 1000; static struct wstyle V;
    for (struct wmov *m = p->movs, *sm; m; m = sm) {
        sm = m->sig; if (!m->t || !m->n->st || !(m->n->flags & WNF_INDOC)) continue;
        struct wnode *n = m->n; struct wstyle *st = n->st; uint64_t g = 0, fin = 0; int mueve = 0;
        for (struct wtramo *t = m->t; t; t = t->sig) {
            if (t->nuevo && !p->an_mira) { t->nuevo = 0; if (!t->quieto) t->t0 = now - t->local0 * 65536 / t->vel; }   /* el reloj empieza en su primer cuadro, no a mitad de un script */
            if (t->acabado) continue;
            int64_t x, vez = t->vez; int f = tr_fase(t, now, &x); if (t->quieto) { if (t->clase == 3) { mueve = 1; t->acabado = 1; } else if (f && !t->avisado && p->js) { mueve = 1; t->avisado = 1; an_avisa(p, n, AV_ASTART, t->nom, 0); } continue; }
            mueve = 1; if (!p->js && f) { if (f == 1) vivas = 2; else if (!vivas) vivas = 1; continue; }   /* sin JavaScript todavia: los avisos, cuando lo haya */
            if (f == 0 && t->delay - t->local < luego && t->vel > 0) luego = t->delay - t->local;
            if (f && !t->avisado) { t->avisado = 1; int64_t e = t->delay < 0 ? -t->delay : 0; if (t->clase == 1) an_avisa_g(p, n, AV_TSTART, t->g, e); else if (t->clase == 2) an_avisa(p, n, AV_ASTART, t->nom, e); }
            else if (t->clase == 2 && f == 1 && t->vez != vez && vez >= 0) an_avisa(p, n, AV_AITER, t->nom, t->vez * t->ms);
            if (f == 1) vivas = 2; else if (f == 0 && !vivas) vivas = 1;
            if (f == 2 && t->vel >= 0) { t->acabado = 1; if (t->clase == 1) an_avisa_g(p, n, AV_TEND, t->g, t->ms); else if (t->clase == 2) an_avisa(p, n, AV_AEND, t->nom, (int64_t)t->ms * t->veces / 65536); }
        }
        if (!mueve) continue;
        V = *st; for (struct wtramo *t = m->t; t; t = t->sig) g |= t->g;
        wc_mezcla(p->css, st, &m->base, &m->base, 0, g & ~wc_ag_clase(5));
        const struct wnode *pn = n->parent; if (wd_is_shadow_root(pn)) pn = pn->parent;
        for (struct wtramo *t = m->t, *s; t; t = s) { s = t->sig; if (t->clase == 1 && t->acabado) { fin |= t->g; tr_quita(p, m, t, 0); } else if (tr_pone(p, m, t, now, st, pn && pn->st ? pn->st : &m->base, 0) & wc_ag_clase(5)) { if (!t->acabado) { if (now - p->last_layout_ms >= 90) pide_col(p, m->n, 0); } else pide_col(p, m->n, 0); } else if (t->acabado) fin |= t->g; }
        if (st->capa) { int q = 0; for (struct wtramo *t = m->t; t && !q; t = t->sig) q = (t->g & wc_ag_clase(2)) && tr_viva(t, now); if (!q) { st->capa = 0; p->an_pinta = 1; p->lay->ord_ok = 0; } }
        uint64_t d = (wc_difiere(&V, st) | (g & wc_ag_clase(6))) & ~wc_ag_clase(5);   /* los textos se escriben en el mismo sitio: no se comparan */
        if (d & wc_ag_clase(4)) { if (n->tag == WT_SVG) svg = 1; m->toco |= (uint8_t)an_hereda(p, n, &V, st, d, 0, &svg); }
        if (m->toco && (fin & wc_ag_clase(1))) { m->toco = 0; pide_est(p, m->n, 1); }
        if (d & wc_ag_clase(3)) pide_col(p, m->n, 0); else if (d & wc_ag_clase(0)) { p->an_maq = 1; wl_marca(m->n, 0); }
        else if (d) {
            if (d & wc_ag_clase(2)) wl_mueve(p->lay, n, &V, st);
            int x, y, w, h; if (!p->an_pinta && (!wl_node_rect(p->lay, n, &x, &y, &w, &h) || !w || !h || (d & wc_ag_clase(2)) || (y < p->sy + p->vh + 80 && y + h > p->sy - 80))) p->an_pinta = 1;
        }
    }
    { int z = smil_paso(p, now, &luego); if (z > vivas) vivas = z; }
    p->an_vivas = vivas != 0;
    (void)svg;
    if (p->need_style) { if (p->an_maq) p->recoloca = 1; }             /* la maquetacion entera, en wp_tick */
    else if (p->an_maq) { uint64_t t0 = now_ms(); relayout_cajas(p); p->an_maq_ms = (uint32_t)(now_ms() - t0); }
    else if (p->an_pinta) { p->anim_tick++; p->anim_todo++; }
    p->an_maq = p->an_pinta = 0;
    return vivas == 2 ? 16 : vivas == 1 ? (int)(luego < 1 ? 1 : luego) : -1;
}
static int an_dispara(struct wpage *p)                                /* los avisos, fuera de todo calculo */
{
    static const char *const T[] = { "transitionrun", "transitionstart", "transitionend", "transitioncancel", "animationstart", "animationiteration", "animationend", "animationcancel", "beginEvent", "endEvent" };
    if (!p->nanev) return 0;
    struct wanev *l = p->anev; int n = p->nanev; p->anev = 0; p->nanev = p->capanev = 0;
    for (int i = 0; i < n && !p->dead && !p->nav_pending; i++) {
        struct wnode *q = l[i].n; const char *ps = q->flags & WNF_PSEUDO ? q->name : ""; if (*ps) q = q->parent;
        if (q && (q->flags & WNF_INDOC)) { char b[96]; uint32_t k = wu_copy(b, l[i].nom, sizeof b - 12); if (*ps) { b[k++] = '\n'; wu_copy(b + k, ps, (uint32_t)sizeof b - k); } fire(p, q, T[l[i].que], 0, 0, l[i].ms, b, 0); }
    }
    kfree(l); return 1;
}
/* element.animate() y getAnimations() (web_js_anima.js). op 0: pone la animacion `id` (0 = nueva) con texto = "0%{...}100%{...}" (0 = los
 * mismos fotogramas), curva y v = { local, vel (milesimas), parada, ms, retardo, veces (Q16, -1 sin fin), dir, fill }; devuelve su numero.
 * op 1: la quita. op 2: la transicion o @keyframes `id` salta al final (v[0] = 1) o se cancela (0) */
static int host_anima(void *ud, struct wnode *n, int op, int id, const char *txt, const char *curva, const int64_t *v)
{
    struct wpage *p = (struct wpage *)ud; if (!n || !p->css || !p->doc || an_off()) return 0;
    struct wmov *m = n->mov; struct wtramo *t = 0; if (m && id) for (t = m->t; t && t->id != (uint32_t)id; t = t->sig) { }
    if (op == 1) { if (t) { uint64_t g = t->g; tr_quita(p, m, t, 0); if (n->st) wc_mezcla(p->css, n->st, &m->base, &m->base, 0, g & ~wc_ag_clase(5)); pide_col(p, n, 0); } return 0; }
    if (op == 2) { if (!t) return 0; int64_t fin = t->delay + (t->veces < 0 ? 0 : (int64_t)t->ms * t->veces / 65536); if (v[0]) { t->nuevo = 0; t->quieto = 0; t->t0 = (int64_t)now_ms() - fin; } else tr_quita(p, m, t, 1); p->an_vivas = 1; p->an_t = 0; if (!v[0]) pide_est(p, n, 0); return 1; }
    if (!m) { if (!(m = mov_de(p, n))) return 0; if (n->st) { wc_svp_atributos(p->css, n, n->st); wc_est_copia(&m->base, &m->bsv, n->st); m->visto = !n->st->oculto && (n->flags & WNF_INDOC); } m->vuelta = p->an_vuelta; }
    int nueva = !t; if (!t) { if (!txt || !(t = tr_nuevo(m, 3))) return 0; }
    if (txt) {
        wa_free_all(&t->ar); memset(&t->ar, 0, sizeof t->ar); t->ecv = 0; uint32_t k = wu_strlen(txt), d = 2; for (const char *q = txt; *q; q++) if (*q == ';' || *q == '}') d++;
        uint32_t z = k + d * 120 + 512; struct wa_chunk *c = (struct wa_chunk *)kmalloc(sizeof *c + z); if (c) { memset(c, 0, sizeof *c + z); c->size = z; t->ar.head = c; t->ar.total = z; }   /* justo: puede haber cientos */
        t->K = wc_kf_texto(p->css, &t->ar, txt, k); if (!t->K) { tr_quita(p, m, t, 0); return 0; } t->g = t->K->g; }
    if (curva) { uint32_t k = wu_strlen(curva); t->ecv = wa_strndup(&t->ar, curva, k); t->ecn = k; }
    int64_t now = (int64_t)now_ms(); t->vel = v[1] * 65536 / 1000; if (!t->vel) t->vel = 1; t->quieto = v[2] != 0; t->local = v[0]; t->t0 = now - v[0] * 65536 / t->vel; t->local0 = v[0]; if (nueva) t->nuevo = 1; t->ms = (int32_t)(v[3] < 1 ? 1 : v[3]); t->delay = (int32_t)v[4]; t->veces = v[3] < 1 && v[5] >= 0 ? 0 : v[5]; t->dir = (uint8_t)v[6]; t->fill = (uint8_t)v[7];
    if (!t->cv) { t->cv = "linear"; t->cn = 6; }
    t->acabado = 0; p->an_vivas = p->an_nueva = 1; p->an_t = 0; if (n->st && (n->flags & WNF_INDOC) && (t->g & wc_ag_clase(2)) && !n->st->capa) { n->st->capa = 1; if (p->lay) p->lay->ord_ok = 0; }
    if (t->g & (wc_ag_clase(1) | wc_ag_clase(5))) pide_col(p, n, 0);
    return (int)t->id;
}
/* lo que se esta moviendo en n: transiciones y @keyframes. "id clase local ms retardo veces nombre\n" por cada una */
static void host_animas(void *ud, struct wnode *n, struct wb *o)
{
    struct wpage *p = (struct wpage *)ud; ensure_layout(p); if (!n || !n->mov) return; int64_t now = (int64_t)now_ms(), x;
    for (struct wtramo *t = n->mov->t; t; t = t->sig) { if (t->clase == 3 || t->acabado) continue; (void)tr_fase(t, now, &x); int64_t v[6] = { t->id, t->clase, t->local, t->ms, t->delay, t->veces };
        for (int i = 0; i < 6; i++) { if (v[i] < 0) wb_addc(o, '-'); wb_addint(o, (int)((v[i] < 0 ? -v[i] : v[i]) & 0x7fffffff)); wb_addc(o, ' '); }
        if (t->clase == 2) wb_add(o, t->nom); else { uint64_t g = t->g; int c = 0; for (int k = 0; g; k++, g >>= 1) if (g & 1) { if (c++) wb_addc(o, ','); wb_add(o, wc_ag_nombre(k, 0)); } }
        wb_addc(o, '\n'); }
}
