/* SOMA_987_TRAZOS (incluido en web_page.c): las animaciones escritas dentro del dibujo (<animate>, <animateTransform>, <animateMotion>, <set>): ruedas de
 * espera, sobre todo. Cada una deja su valor en un texto propio que el dibujante mira antes que el atributo (wl_smil); el DOM no se toca. El reloj de
 * cada <svg> empieza cuando aparece. Los comienzos encadenados ("a.end+0.2s") se siguen en orden, tambien si dan la vuelta. */
#include "web_svg.h"
#define SM_NADA (-(1ll << 60))
struct wsmil {
    struct wsmil *sig; struct wpage *p; struct wnode *n, *obj; uint32_t vuelta, gen; uint8_t tipo, act, listo, veces_fin;   /* tipo: 0 animate, 1 transform, 2 motion, 3 set */
    int64_t t0, ini, fin, prox; const char *nom; struct wb val, ruta; struct svg *S; int64_t largo;
};
static struct wsmil *s_smil; static uint32_t s_smil_v;
static int sm_es(const struct wnode *n)                                  /* 0 = no; si no, tipo + 1 */
{
    const char *s = n->type == WN_ELEM ? n->name : 0; if (!s || (s[0] != 'a' && s[0] != 's')) return 0;
    return wu_streq(s, "animate") || wu_streq(s, "animatecolor") ? 1 : wu_streq(s, "animatetransform") ? 2 : wu_streq(s, "animatemotion") ? 3 : wu_streq(s, "set") ? 4 : 0;
}
static void sm_suelta(struct wsmil *a) { wb_free(&a->val); wb_free(&a->ruta); if (a->S) svgd_cierra(a->S); kfree(a); }
static void smil_olvida(struct wpage *p) { for (struct wsmil **k = &s_smil; *k;) { struct wsmil *a = *k; if (a->p == p) { *k = a->sig; sm_suelta(a); } else k = &a->sig; } p->smil_n = 0; }
/* el valor i-esimo animado de n (para web_svgdom.inc) */
const char *wl_smil(const struct wnode *n, int i, const char **nom)
{
    for (struct wsmil *a = s_smil; a; a = a->sig) if (a->obj == n && a->act && a->val.p && a->nom && i-- == 0) { *nom = a->nom; return a->val.p; }
    return 0;
}
static uint64_t sm_raiz(uint64_t v) { uint64_t r = 0, b = 1ull << 62; while (b > v) b >>= 2; while (b) { if (v >= r + b) { v -= r + b; r = (r >> 1) + b; } else r >>= 1; b >>= 2; } return r; }
static void sm_q16(struct wb *o, int64_t v) { if (v < 0) { wb_addc(o, '-'); v = -v; } wb_addint(o, (int)(v >> 16)); int f = (int)((v & 65535) * 10000 >> 16); if (f) { wb_addc(o, '.'); for (int d = 1000; d; d /= 10) wb_addc(o, (char)('0' + f / d % 10)); } }
static int64_t sm_ms(const char *s, uint32_t n)                          /* "2s", "300ms", "0:01.5", "1.5min"; SM_NADA si no es un tiempo */
{
    while (n && wu_isspace(*s)) { s++; n--; }
    int neg = 0; if (n && (*s == '+' || *s == '-')) { neg = *s == '-'; s++; n--; while (n && wu_isspace(*s)) { s++; n--; } }
    if (!n || !(wu_isdigit(*s) || *s == '.')) return SM_NADA;
    int64_t tot = 0, v = 0, f = 1000; int pt = 0; uint32_t i = 0;
    for (; i < n; i++) { char c = s[i]; if (wu_isdigit(c)) { if (pt) { f /= 10; v += (c - '0') * f; } else v = v * 10 + (c - '0') * 1000; if (v > 1000000000000ll) v = 1000000000000ll; } else if (c == '.' && !pt) pt = 1; else if (c == ':') { tot = (tot + v) * 60; v = 0; pt = 0; f = 1000; } else break; }
    tot += v; while (n > i && wu_isspace(s[n - 1])) n--;
    uint32_t u = n - i; if (u == 2 && wu_strnieq(s + i, "ms", 2)) tot /= 1000; else if (u == 3 && wu_strnieq(s + i, "min", 3)) tot *= 60; else if (u == 1 && (s[i] == 'h' || s[i] == 'H')) tot *= 3600; else if (u && !(u == 1 && (s[i] == 's' || s[i] == 'S'))) return SM_NADA;
    return neg ? -tot : tot;
}
/* el elemento i de una lista con ; */
static const char *sm_i(const char *l, int i, uint32_t *n)
{
    while (i-- > 0) { while (*l && *l != ';') l++; if (!*l) return 0; l++; }
    while (wu_isspace(*l)) l++;
    const char *e = l; while (*e && *e != ';') e++;
    while (e > l && wu_isspace(e[-1])) e--;
    *n = (uint32_t)(e - l); return l;
}
static int sm_cuantos(const char *l) { if (!l || !*l) return 0; int k = 1; const char *u = l; for (; *l; l++) if (*l == ';') { k++; u = l + 1; } while (wu_isspace(*u)) u++; return *u ? k : k - 1; }
static int64_t sm_dur(const struct wsmil *a) { const char *d = wd_attr(a->n, "dur"); int64_t v = d ? sm_ms(d, wu_strlen(d)) : SM_NADA; return v > 0 ? v : -1; }   /* -1: sin fin */
static int64_t sm_mill(const char *s) { int64_t v = 0, f = 1000; int pt = 0; for (; wu_isdigit(*s) || *s == '.'; s++) if (*s == '.') pt = 1; else if (pt) { f /= 10; v += (*s - '0') * f; } else if (v < 1000000000) v = v * 10 + (*s - '0') * 1000; return v; }
static int64_t sm_activa(const struct wsmil *a)                          /* cuanto dura con sus repeticiones; -1 sin fin */
{
    int64_t d = sm_dur(a), t = d; const char *r = wd_attr(a->n, "repeatcount"), *q = wd_attr(a->n, "repeatdur"); int64_t rq = SM_NADA;
    if (!r) r = wd_attr(a->n, "repeatCount");
    if (!q) q = wd_attr(a->n, "repeatDur");
    if (d < 0) return -1;
    if (q && !wu_streq(q, "indefinite")) rq = sm_ms(q, wu_strlen(q));
    if (r) t = wu_streq(r, "indefinite") ? -1 : d * sm_mill(r) / 1000; else if (q) t = -1;
    if (rq > 0 && (t < 0 || rq < t)) t = rq;
    return t;
}
static void sm_empieza(struct wsmil *a, int64_t t);
/* lo que cuelga de que a empiece o acabe en t */
static void sm_encadena(struct wsmil *a, int64_t t, int fin)
{
    const char *id = wd_attr(a->n, "id"); if (!id || !*id) return;
    uint32_t il = wu_strlen(id);
    for (struct wsmil *b = s_smil; b; b = b->sig) if (b->p == a->p) for (int w = 0; w < 2; w++) {
        const char *l = wd_attr(b->n, w ? "end" : "begin"); if (!l) continue;
        uint32_t n; const char *s; for (int i = 0; (s = sm_i(l, i, &n)) != 0; i++) {
            if (n <= il + 1 || memcmp(s, id, il) || s[il] != '.') continue;
            const char *q = s + il + 1; uint32_t m = n - il - 1, k = fin ? 3 : 5; if (m < k || !wu_strnieq(q, fin ? "end" : "begin", k)) continue;
            int64_t o = m > k ? sm_ms(q + k, m - k) : 0; if (o == SM_NADA) continue;
            o += t - a->t0; if (w) { if (b->act && !b->veces_fin && (b->fin < 0 || o < b->fin) && o >= b->ini) b->fin = o; } else if (b->prox == SM_NADA || o < b->prox) b->prox = o;
        }
    }
}
static void sm_empieza(struct wsmil *a, int64_t t)                       /* t: en el reloj del dibujo */
{
    const char *r = wd_attr(a->n, "restart"); if (a->act && !a->veces_fin && r && wu_streq(r, "whenNotActive")) return;
    if (r && wu_streq(r, "never") && a->ini != SM_NADA) return;
    int64_t d = sm_activa(a); a->ini = t; a->fin = d < 0 ? -1 : t + d; a->act = 1; a->veces_fin = 0; a->prox = SM_NADA;
    const char *l = wd_attr(a->n, "end"); uint32_t n; const char *s; for (int i = 0; l && (s = sm_i(l, i, &n)) != 0; i++) { int64_t e = sm_ms(s, n); if (e != SM_NADA && e > t && (a->fin < 0 || e < a->fin)) a->fin = e; }
    if (d >= 0 && a->fin <= 0) { a->act = 0; }                       /* acabo antes de empezar el reloj: no cuenta */
    /* otro comienzo mas adelante en su propia lista */
    l = wd_attr(a->n, "begin"); for (int i = 0; l && (s = sm_i(l, i, &n)) != 0; i++) { int64_t b = sm_ms(s, n); if (b != SM_NADA && b > t && (a->prox == SM_NADA || b < a->prox)) a->prox = b; }
    sm_encadena(a, a->t0 + t, 0);
}
/* un clic (o lo que sea) en t: begin="click", begin="boton.click" */
static void smil_suceso(struct wpage *p, struct wnode *t, const char *tipo)
{
    if (!p->smil_n || !t) return;
    uint32_t tl = wu_strlen(tipo); int64_t ya = (int64_t)now_ms();
    for (struct wsmil *a = s_smil; a; a = a->sig) if (a->p == p) {
        const char *l = wd_attr(a->n, "begin"), *s; uint32_t n; for (int i = 0; l && (s = sm_i(l, i, &n)) != 0; i++) {
            const char *pt = 0; for (uint32_t k = 0; k < n; k++) if (s[k] == '.' && k && k + 1 < n && wu_isalpha(s[k + 1])) { pt = s + k; break; }
            const char *q = pt ? pt + 1 : s; uint32_t m = (uint32_t)(s + n - q), k = tl; if (m < k || !wu_strnieq(q, tipo, k) || (m > k && q[k] != '+' && q[k] != '-' && !wu_isspace(q[k]))) continue;
            int64_t o = m > k ? sm_ms(q + k, m - k) : 0; if (o == SM_NADA) o = 0;
            for (struct wnode *x = t; x; x = x->parent) { const char *id = pt ? wd_attr(x, "id") : 0; if (pt ? id && wu_strlen(id) == (uint32_t)(pt - s) && !memcmp(id, s, (size_t)(pt - s)) : x == a->obj) { a->prox = ya - a->t0 + o; p->an_vivas = 1; p->an_t = 0; break; } }
        }
    }
}
/* beginElement() y endElement(): que 0 y 1; 2: getStartTime; 3: getCurrentTime (en ms) */
static int64_t smil_orden(struct wpage *p, struct wnode *n, int que, int64_t ms)
{
    int64_t ya = (int64_t)now_ms();
    for (struct wsmil *a = s_smil; a; a = a->sig) if (a->n == n || (que == 3 && a->p == p)) { int64_t t = ya - a->t0; if (que == 2) return a->ini == SM_NADA ? -1 : a->ini; if (que == 3) return t; if (que == 0) a->prox = t + ms; else if (a->act && !a->veces_fin) a->fin = t + ms; p->an_vivas = 1; p->an_t = 0; return t; }
    return -1;
}
/* cuales hay (tras cada calculo de estilos) */
static void smil_mira(struct wpage *p)
{
    if (!p->doc || (!p->doc->hay_smil && !p->smil_n) || an_off()) return;
    uint32_t v = ++s_smil_v; int64_t ya = (int64_t)now_ms(); int c = 0;
    for (struct wnode *n = p->doc->root; n && c < 400; n = wd_walk_next(n, 0)) {
        int q = sm_es(n); if (!q || !n->parent || !n->parent->st || !n->parent->st->en_svg) continue;
        struct wsmil *a = s_smil; while (a && a->n != n) a = a->sig;
        if (!a) {
            if (!(a = (struct wsmil *)kmalloc(sizeof *a))) break;
            memset(a, 0, sizeof *a); a->p = p; a->n = n; a->tipo = (uint8_t)(q - 1); a->ini = a->prox = SM_NADA; a->t0 = ya;
            for (struct wsmil *b = s_smil; b; b = b->sig) if (b->p == p && b->obj && n->parent && wl_svg_raiz(b->obj) == wl_svg_raiz(n->parent)) { a->t0 = b->t0; break; }
            struct wsmil **k = &s_smil; while (*k) k = &(*k)->sig; *k = a;
            const char *l = wd_attr(n, "begin"), *s; uint32_t m; if (!l || !*l) a->prox = 0;
            for (int i = 0; l && (s = sm_i(l, i, &m)) != 0; i++) { int64_t b = sm_ms(s, m); if (b != SM_NADA && (a->prox == SM_NADA || b < a->prox)) a->prox = b; }
        }
        a->vuelta = v; c++;
        const char *h = wd_attr(n, "href"); if (!h) h = wd_attr(n, "xlink:href"); struct wnode *o = h && *h == '#' ? wd_by_id(p->doc->root, h + 1) : 0; a->obj = o ? o : n->parent;
        const char *at = wd_attr(n, "attributename"); if (!at) at = wd_attr(n, "attributeName"); a->nom = a->tipo == 1 ? (at && *at ? at : "transform") : a->tipo == 2 ? "transform" : at;
    }
    for (struct wsmil **k = &s_smil; *k;) { struct wsmil *a = *k; if (a->p == p && a->vuelta != v) { *k = a->sig; sm_suelta(a); } else k = &a->sig; }
    p->smil_n = c; if (c) p->an_vivas = 1;
}
static void sm_valor(struct wsmil *a, int64_t t)
{
    struct wnode *n = a->n; int64_t d = sm_dur(a), x = t - a->ini, k; a->val.len = 0;
    const char *vals = wd_attr(n, "values"), *to = wd_attr(n, "to"), *from = wd_attr(n, "from"), *by = wd_attr(n, "by"), *base = a->nom ? wd_attr(a->obj, a->nom) : 0, *ad = wd_attr(n, "additive"), *mo = wd_attr(n, "calcmode"); if (!mo) mo = wd_attr(n, "calcMode");
    if (a->tipo == 3) { if (to) wb_add(&a->val, to); return; }
    if (d <= 0) k = 0; else if (a->veces_fin) { int64_t z = a->fin - a->ini; k = z % d; k = !k && z ? 65536 : k * 65536 / d; } else k = x % d * 65536 / d;
    int nv = sm_cuantos(vals), disc = mo && wu_streq(mo, "discrete"); uint32_t l0 = 0, l1 = 0; const char *v0 = 0, *v1 = 0; int64_t f = k;
    const char *kt = wd_attr(n, "keytimes"), *ks = wd_attr(n, "keysplines"), *kp = wd_attr(n, "keypoints"); if (!kt) kt = wd_attr(n, "keyTimes"); if (!ks) ks = wd_attr(n, "keySplines"); if (!kp) kp = wd_attr(n, "keyPoints");
    if (a->tipo == 2 && kp) { vals = kp; nv = sm_cuantos(kp); }
    if (nv) {
        int nt = sm_cuantos(kt), i = 0; uint32_t m; const char *s;
        if (nt == nv) { int64_t t0 = 0, t1 = 65536; for (i = 0; i + 1 < nt; i++) { s = sm_i(kt, i + 1, &m); t1 = s ? sm_mill(s) * 65536 / 1000 : 65536; if (k < t1) break; t0 = t1; } if (i > nv - 1) i = nv - 1; f = t1 > t0 ? (k - t0) * 65536 / (t1 - t0) : 0; }
        else if (disc) { i = (int)(k * nv >> 16); if (i >= nv) i = nv - 1; f = 0; } else { int64_t z = k * (nv - 1); i = (int)(z >> 16); f = z & 65535; if (i >= nv - 1) { i = nv - 1; f = 0; } }
        v0 = sm_i(vals, i, &l0); v1 = i + 1 < nv ? sm_i(vals, i + 1, &l1) : 0;
        if (ks && mo && wu_streq(mo, "spline") && (s = sm_i(ks, i, &m)) != 0 && m && m < 80) { char b[100]; uint32_t q = wu_copy(b, "cubic-bezier(", sizeof b); int coma = 0; for (uint32_t j = 0; j < m; j++) { char ch = s[j]; if (wu_isspace(ch) || ch == ',') { coma = 1; continue; } if (coma) { b[q++] = ','; coma = 0; } if (q < 97) b[q++] = ch; } b[q++] = ')'; b[q] = 0; f = wc_curva(b, q, f); }
    } else if (a->tipo != 2) {
        v0 = from ? from : base ? base : wc_svp_defecto(a->nom); l0 = v0 ? wu_strlen(v0) : 0; v1 = to ? to : 0; l1 = to ? wu_strlen(to) : 0;
    }
    struct wb p0 = {0}, p1 = {0}; if (v0) wb_addn(&p0, v0, l0); if (v1) wb_addn(&p1, v1, l1); if (!p0.p) wb_add(&p0, "");
    if (!nv && !to && by && a->tipo != 2) { struct wb z = {0}; if (wc_txt_mezcla(a->tipo ? "" : a->nom, p0.p, by, a->obj->st, 32768, &z)) { (void)wc_txt_mezcla(a->tipo ? "" : a->nom, "0", z.p, a->obj->st, 131072, &p1); if (!p1.p) { wb_add(&p1, by); } } wb_free(&z); }
    struct wb *o = &a->val;
    if (a->tipo == 2) {
        const char *ru = wd_attr(n, "path"), *ro = wd_attr(n, "rotate"); struct wb pr = {0}; const char *dd = ru;
        if (!dd) for (struct wnode *c = n->first; c; c = c->next) if (c->type == WN_ELEM && c->name && wu_streq(c->name, "mpath")) { const char *h = wd_attr(c, "href"); if (!h) h = wd_attr(c, "xlink:href"); struct wnode *q = h && *h == '#' ? wd_by_id(a->p->doc->root, h + 1) : 0; dd = q ? wd_attr(q, "d") : 0; }
        if (!dd) { if (nv && !kp) { for (int i = 0; i < nv; i++) { uint32_t m; const char *s = sm_i(vals, i, &m); if (s) { wb_add(&pr, i ? "L" : "M"); wb_addn(&pr, s, m); } } } else if (to || by) { wb_add(&pr, "M"); wb_add(&pr, from ? from : "0,0"); wb_add(&pr, to ? "L" : "l"); wb_add(&pr, to ? to : by); } dd = pr.p; }
        if (dd && (!a->S || a->gen != wu_hash(dd, wu_strlen(dd)))) { if (a->S) svgd_cierra(a->S); a->gen = wu_hash(dd, wu_strlen(dd)); a->S = svgd_abre(2, 2, 0); a->ruta.len = 0; wb_add(&a->ruta, dd); if (a->S && svgd_nodo(a->S, -1, "svg", 0) >= 0 && svgd_nodo(a->S, 0, "path", 0) == 1) { svgd_atr(a->S, "d", a->ruta.p); int64_t v[2] = { 100 << 16, 100 << 16 }; a->largo = svgd_largo(a->S, 1, v, 0, 0); } else a->largo = -1; }
        wb_free(&pr);
        if (a->S && a->largo >= 0) {
            int64_t v[2] = { 100 << 16, 100 << 16 }, q[2] = { 0, 0 }, r[2], e = k; if (kp && p0.p) { int64_t k0 = sm_mill(p0.p) * 65536 / 1000, k1 = p1.p ? sm_mill(p1.p) * 65536 / 1000 : k0; e = k0 + ((k1 - k0) * f >> 16); }
            int64_t en = (a->largo >> 8) * e >> 8; (void)svgd_largo(a->S, 1, v, en, q);
            wb_add(o, "translate("); sm_q16(o, q[0]); wb_addc(o, ' '); sm_q16(o, q[1]); wb_addc(o, ')');
            if (ro && (wu_streq(ro, "auto") || wu_streq(ro, "auto-reverse"))) { int64_t h = a->largo / 200 + 64, e0 = en - h < 0 ? 0 : en - h, e1 = en + h > a->largo ? a->largo : en + h; int64_t s0[2]; (void)svgd_largo(a->S, 1, v, e0, s0); (void)svgd_largo(a->S, 1, v, e1, r); int64_t dx = r[0] - s0[0], dy = r[1] - s0[1], mod = (int64_t)sm_raiz((uint64_t)((dx >> 4) * (dx >> 4) + (dy >> 4) * (dy >> 4))) << 4;
                if (mod > 0) { int64_t cs = (dx << 16) / mod, sn = (dy << 16) / mod; if (wu_streq(ro, "auto-reverse")) { cs = -cs; sn = -sn; } wb_add(o, " matrix("); sm_q16(o, cs); wb_addc(o, ' '); sm_q16(o, sn); wb_addc(o, ' '); sm_q16(o, -sn); wb_addc(o, ' '); sm_q16(o, cs); wb_add(o, " 0 0)"); } }
            else if (ro && *ro) { wb_add(o, " rotate("); wb_add(o, ro); wb_addc(o, ')'); }
            if (base) { wb_addc(o, ' '); wb_add(o, base); }
        }
    } else {
        struct wb z = {0}; const char *ty = a->tipo == 1 ? wd_attr(n, "type") : 0, *rs = p0.p; if (a->tipo == 1 && !ty) ty = "translate";
        if (p1.p && !disc && f) { if (wc_txt_mezcla(ty ? "" : a->nom, p0.p, p1.p, a->obj->st, f, &z) && z.p) rs = z.p; else if (!nv && f >= 32768) rs = p1.p; }
        else if (p1.p && disc && !nv) rs = k >= 32768 ? p1.p : p0.p;
        if (a->tipo == 1) { if (base && ((ad && wu_streq(ad, "sum")) || (!nv && !from && by))) { wb_add(o, base); wb_addc(o, ' '); } wb_add(o, ty); wb_addc(o, '('); wb_add(o, rs); wb_addc(o, ')'); }
        else wb_add(o, rs ? rs : "");
        wb_free(&z);
    }
    wb_free(&p0); wb_free(&p1);
}
/* un cuadro: 0 = nada se mueve ya, 1 = hay algo por empezar (en *luego ms), 2 = en marcha */
static int smil_paso(struct wpage *p, int64_t ya, int64_t *luego)
{
    int vivas = 0, toco = 0; if (!p->smil_n) return 0;
    for (int v = 0; v < 2000; v++) {                                      /* lo que ha pasado desde el cuadro anterior, por orden */
        struct wsmil *g = 0; int64_t gt = 0; int fin = 0;
        for (struct wsmil *a = s_smil; a; a = a->sig) if (a->p == p) {
            if (a->act && !a->veces_fin && a->fin >= 0 && a->fin + a->t0 <= ya && (!g || a->fin + a->t0 < gt)) { g = a; gt = a->fin + a->t0; fin = 1; }
            if (a->prox != SM_NADA && a->prox + a->t0 <= ya && (!g || a->prox + a->t0 < gt)) { g = a; gt = a->prox + a->t0; fin = 0; }
        }
        if (!g) break;
        toco = 1;
        if (fin) { const char *fi = wd_attr(g->n, "fill"); g->veces_fin = 1; if (!fi || !wu_streq(fi, "freeze")) g->act = 0; else sm_valor(g, g->fin); sm_encadena(g, gt, 1); an_avisa(p, g->n, AV_SEND, "", 0); }
        else { int64_t t = g->prox; g->prox = SM_NADA; sm_empieza(g, t); an_avisa(p, g->n, AV_SBEGIN, "", 0); }
    }
    for (struct wsmil *a = s_smil; a; a = a->sig) if (a->p == p) {
        if (a->act && !a->veces_fin) { if (a->tipo != 3 && sm_dur(a) > 0) vivas = 2; else if (a->fin >= 0) { int64_t f = a->fin + a->t0 - ya; if (!vivas) vivas = 1; if (f < *luego) *luego = f; } sm_valor(a, ya - a->t0); toco = 1; }
        if (a->prox != SM_NADA) { int64_t f = a->prox + a->t0 - ya; if (!vivas) vivas = 1; if (f < *luego) *luego = f; }
    }
    if (toco) { wc_est_gen++; wc_svg_gen++; p->an_pinta = 1; }
    return vivas;
}
