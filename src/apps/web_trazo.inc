/* SOMA_987_TRAZOS (incluido en web_mueve.inc): las propiedades de los dibujos SVG (stroke-dashoffset, r, d...) se guardan como texto (struct wsvgp), y aqui
 * se mezclan: numero a numero si los dos textos tienen la misma forma, y si no, de golpe a la mitad. Tambien, su valor calculado (getComputedStyle). */
struct wmzb *wc_mz_buf;                                                  /* donde se escriben las mezclas del nodo que se mueve (uno por propiedad); 0: se guardan */
static int svp_grupo(int k)
{
    switch (k) {
    case SVP_FILL: return AG_FILL; case SVP_STROKE: return AG_STROKE; case SVP_STROKE_WIDTH: return AG_SW; case SVP_DASH: return AG_DASH; case SVP_DASHOFF: return AG_DASHO;
    case SVP_R: case SVP_CX: case SVP_CY: case SVP_X: case SVP_Y: case SVP_RX: case SVP_RY: case SVP_D: return AG_GEO;
    case SVP_FILL_OPACITY: case SVP_STROKE_OPACITY: case SVP_STOPO: case SVP_STOPC: case SVP_MITER: return AG_TINTA;
    }
    return -1;
}
static const char *const SVP_NOM[] = {
#define X(a, b) b,
    SVPLIST(X)
#undef X
};
#define SVP_COLOR(k) ((k) == SVP_FILL || (k) == SVP_STROKE || (k) == SVP_STOPC)
static const char *svp_ini(int k)
{
    switch (k) {
    case SVP_FILL: case SVP_STOPC: return "black"; case SVP_STROKE: case SVP_DASH: case SVP_CLIP_PATH: case SVP_MASK: case SVP_FILTER: case SVP_VEFF: case SVP_MSTART: case SVP_MMID: case SVP_MEND: case SVP_D: return "none";
    case SVP_STROKE_WIDTH: case SVP_FILL_OPACITY: case SVP_STROKE_OPACITY: case SVP_STOPO: return "1"; case SVP_MITER: return "4"; case SVP_LINECAP: return "butt"; case SVP_LINEJOIN: return "miter"; case SVP_FILL_RULE: case SVP_CLIP_RULE: return "nonzero";
    case SVP_ANCHOR: return "start"; case SVP_DBASE: case SVP_ABASE: case SVP_PTR: case SVP_RX: case SVP_RY: return "auto"; case SVP_PAINTO: return "normal"; case SVP_TBOX: return "view-box";
    }
    return "0";
}
/* copia de un estilo con sus textos aparte (si no, los dos escribirian en los mismos) */
void wc_est_copia(struct wstyle *o, struct wsvgp *sv, const struct wstyle *s)
{
    *o = *s; if (!s->en_svg && !s->svp) return;
    if (s->svp) *sv = *s->svp; else memset(sv, 0, sizeof *sv);
    o->svp = sv;
}
/* los atributos del nodo (r="5") son el punto de partida de sus animaciones: al estilo, donde el CSS no dice nada */
void wc_svp_atributos(struct wcss *c, struct wnode *n, struct wstyle *st)
{
    if (!st->en_svg) return;
    if (!st->svp) { st->svp = (struct wsvgp *)wa_zalloc(&c->d->ar, sizeof *st->svp); if (!st->svp) return; }
    for (int k = 0; k < SVP_N; k++) {
        if (st->svp_hay >> k & 1 || svp_grupo(k) < 0) continue;
        const char *a = wd_attr(n, SVP_NOM[k]); if (!a || !*a || wu_find(a, "var(") || wu_streq(a, "inherit")) continue;
        st->svp->v[k] = css_guarda(c, a, wu_strlen(a)); if (st->svp->v[k]) st->svp_hay |= 1ull << k;
    }
}
/* numeros de un texto, en diezmilesimas; lo de en medio, sin espacios, comas ni "px" */
static const char *tz_num(const char *p, int64_t *v)
{
    const char *q = p; int neg = 0, hay = 0; int64_t n = 0, f = 10000; if (*q == '-' || *q == '+') neg = *q++ == '-';
    while (wu_isdigit(*q)) { if (n < 1000000000000ll) n = n * 10 + (*q - '0'); q++; hay = 1; }
    n *= 10000; if (*q == '.' && wu_isdigit(q[1])) { q++; hay = 1; while (wu_isdigit(*q)) { f /= 10; n += (*q++ - '0') * f; } }
    if (!hay) return 0;
    if ((*q == 'e' || *q == 'E') && (wu_isdigit(q[1]) || (q[1] == '-' && wu_isdigit(q[2])))) { int e = wu_atoi(q + 1); q += 2; while (wu_isdigit(*q)) q++; for (; e < 0 && n; e++) n /= 10; for (; e > 0 && n < 1000000000000000ll; e--) n *= 10; }
    *v = neg ? -n : n; return q;
}
static const char *tz_junta(const char *p) { for (;;) { while (wu_isspace(*p) || *p == ',') p++; if (p[0] == 'p' && p[1] == 'x' && !wu_isalpha(p[2])) p += 2; else return p; } }
static int tz_es_num(const char *p) { return wu_isdigit(*p) || (*p == '.' && wu_isdigit(p[1])) || ((*p == '-' || *p == '+') && (wu_isdigit(p[1]) || (p[1] == '.' && wu_isdigit(p[2])))); }
static void tz_pon(struct wb *o, int64_t v)
{
    if (v < 0) { wb_addc(o, '-'); v = -v; }
    wb_addint(o, (int)(v / 10000)); int f = (int)(v % 10000); if (!f) return;
    wb_addc(o, '.'); for (int d = 1000; f; d /= 10) { wb_addc(o, (char)('0' + f / d)); f %= d; }
}
static int tz_lista(const char *s, int64_t *v, int max)                  /* "1px, 200px" -> 2; -1 si hay otra cosa */
{
    int n = 0; for (s = tz_junta(s); *s; s = tz_junta(s)) { if (n >= max || !tz_es_num(s) || !(s = tz_num(s, &v[n]))) return -1; n++; }
    return n;
}
static const char *tz_ruta(const char *s, const char **fin)              /* lo de dentro de path("..."); *fin: donde acaba (0: al final) */
{
    *fin = 0; if (!wu_startsi(s, "path(")) return s;
    s += 5; while (wu_isspace(*s)) s++; char q = *s == '"' || *s == '\'' ? *s++ : 0; const char *e = s; while (*e && *e != (q ? q : ')')) e++;
    *fin = e; return s;
}
/* 1 = mezclado en o */
static int tz_mezcla(int k, const char *a, const char *b, const struct wstyle *A, const struct wstyle *B, int64_t t, struct wb *o)
{
    if (SVP_COLOR(k)) {
        int oa = 0, ob = 0; uint32_t ca = is_kw(a, wu_strlen(a), "currentcolor") ? (oa = 1, A->color) : wc_parse_color(a, &oa), cb = is_kw(b, wu_strlen(b), "currentcolor") ? (ob = 1, B->color) : wc_parse_color(b, &ob); if (!oa || !ob) return 0;
        uint32_t c = mz_color(ca, cb, t); wb_add(o, "rgba("); for (int s = 16; s >= 0; s -= 8) { wb_addint(o, (int)(c >> s & 255)); wb_addc(o, ','); } tz_pon(o, (int64_t)(c >> 24) * 10000 / 255); wb_addc(o, ')'); return 1;
    }
    if (k == SVP_DASH) {                                                   /* listas de distinto largo: se repiten hasta que coinciden */
        int64_t x[16], y[16]; int n = tz_lista(a, x, 16), m = tz_lista(b, y, 16); if (n < 1 || m < 1) return 0;
        int l = n; while (l % m) l += n;
        if (l > 64) return 0;
        for (int i = 0; i < l; i++) { int64_t v = mz_n(x[i % n], y[i % m], t); if (i) wb_addc(o, ' '); tz_pon(o, v < 0 ? 0 : v); }
        return 1;
    }
    const char *fa = 0, *fb = 0; if (k == SVP_D) { a = tz_ruta(a, &fa); b = tz_ruta(b, &fb); }   /* path("...") o el atributo tal cual */
    char u = 0;
    for (;;) {
        a = tz_junta(a); b = tz_junta(b); int64_t x, y;
        if ((!*a || a == fa) && (!*b || b == fb)) return o->len > 0;
        if (!*a || !*b || a == fa || b == fb) return 0;
        if (tz_es_num(a) && tz_es_num(b)) {
            a = tz_num(a, &x); b = tz_num(b, &y); if (!a || !b || (*a == '%') != (*b == '%')) return 0;
            x = mz_n(x, y, t); if (u && (wu_isdigit(u) || u == '.' || u == '%')) wb_addc(o, ' '); tz_pon(o, x); u = '0'; if (*a == '%') { wb_addc(o, '%'); a++; b++; u = '%'; }
        } else { if (*a != *b) return 0; wb_addc(o, *a); u = *a; a++; b++; }
    }
}
/* para web_smil.inc: mezcla de dos valores del atributo nom */
int wc_txt_mezcla(const char *nom, const char *a, const char *b, const struct wstyle *st, int64_t t, struct wb *o)
{
    static struct wstyle z; if (!st) st = &z;
    int k = wu_streq(nom, "stroke-dasharray") ? SVP_DASH : wu_streq(nom, "fill") || wu_streq(nom, "stroke") || wu_streq(nom, "color") || (wu_strlen(nom) > 6 && wu_streq(nom + wu_strlen(nom) - 6, "-color")) ? SVP_FILL : SVP_R;
    if (t == 0) { wb_add(o, a); return 1; }
    if (tz_mezcla(k, a, b, st, st, t, o)) return 1;
    o->len = 0; if (o->p) o->p[0] = 0;
    return 0;
}
const char *wc_svp_defecto(const char *nom) { for (int k = 0; nom && k < SVP_N; k++) if (wu_streq(SVP_NOM[k], nom)) return svp_ini(k); return nom && wu_streq(nom, "opacity") ? "1" : "0"; }
/* los textos de o, para los grupos g */
static void svp_mezcla(struct wcss *c, struct wstyle *o, const struct wstyle *A, const struct wstyle *B, int64_t t, uint64_t g)
{
    uint64_t q = A->svp_hay | B->svp_hay; if (!q || !(g & (AB(AG_FILL) | AB(AG_STROKE) | AB(AG_SW) | AB(AG_DASH) | AB(AG_DASHO) | AB(AG_GEO) | AB(AG_TINTA)))) return;
    if (!o->svp) { o->svp = (struct wsvgp *)wa_zalloc(&c->d->ar, sizeof *o->svp); if (!o->svp) return; }
    for (; q; q &= q - 1) {
        int k = __builtin_ctzll(q), r = svp_grupo(k); if (r < 0 || !(g & AB(r))) continue;
        const char *a = A->svp_hay >> k & 1 ? A->svp->v[k] : 0, *b = B->svp_hay >> k & 1 ? B->svp->v[k] : 0, *v = t < 32768 ? a : b;
        if (a != b && t != 0 && t != Q1) {
            struct wb w = {0};
            if (tz_mezcla(k, a ? a : svp_ini(k), b ? b : svp_ini(k), A, B, t, &w) && w.p) {
                if (!wc_mz_buf) v = css_guarda(c, w.p, w.len);
                else { struct wmzb *z = &wc_mz_buf[k]; if (z->cap <= w.len) { char *p = (char *)kmalloc(w.len * 2 + 32); if (p) { if (z->p) kfree(z->p); z->p = p; z->cap = w.len * 2 + 32; } } if (z->cap > w.len) { memcpy(z->p, w.p, w.len + 1); v = z->p; } }
            }
            wb_free(&w);
        }
        if (v) { o->svp->v[k] = v; o->svp_hay |= 1ull << k; } else o->svp_hay &= ~(1ull << k);
    }
}
static uint64_t svp_difiere(const struct wstyle *A, const struct wstyle *B)
{
    uint64_t g = 0;
    for (uint64_t q = A->svp_hay | B->svp_hay; q; q &= q - 1) {
        int k = __builtin_ctzll(q), r = svp_grupo(k); if (r < 0) continue;
        const char *a = A->svp_hay >> k & 1 ? A->svp->v[k] : svp_ini(k), *b = B->svp_hay >> k & 1 ? B->svp->v[k] : svp_ini(k); if (a != b && !wu_streq(a, b)) g |= AB(r);
    }
    return g;
}
/* el valor calculado de una propiedad de dibujo: 1 = lo es */
int wc_svp_calculado(const struct wnode *n, const char *prop, char *out, uint32_t max)
{
    int k = 0; while (k < SVP_N && !wu_streq(SVP_NOM[k], prop)) k++;
    if (k >= SVP_N || k == SVP_CLIP_PATH || k == SVP_MASK || k == SVP_FILTER || k == SVP_PTR || k == SVP_MARK || !n->st) return 0;
    int her = !(k == SVP_R || k == SVP_CX || k == SVP_CY || k == SVP_X || k == SVP_Y || k == SVP_RX || k == SVP_RY || k == SVP_D || k == SVP_STOPC || k == SVP_STOPO || k == SVP_VEFF || k == SVP_DBASE || k == SVP_ABASE || k == SVP_TBOX);
    const char *v = 0; const struct wnode *q = n; char t[48];
    for (; q && q->st; q = her ? q->parent : 0) {
        if (q->st->svp_hay >> k & 1) { v = q->st->svp->v[k]; break; }
        if (q->st->en_svg) { v = wd_attr(q, SVP_NOM[k]); if (v && *v && !wu_streq(v, "inherit")) break; v = 0; }
        else if (k == SVP_FILL || k == SVP_STROKE) { uint32_t c = k == SVP_FILL ? q->st->svg_fill : q->st->svg_stroke; if (!c) break; if (c == 1) v = "none"; else if (c == 2) v = "currentcolor"; else { t[0] = '#'; for (int i = 0; i < 6; i++) t[1 + i] = "0123456789abcdef"[c >> (20 - 4 * i) & 15]; t[7] = 0; if (c >> 24 < 255) { t[7] = "0123456789abcdef"[c >> 28]; t[8] = "0123456789abcdef"[c >> 24 & 15]; t[9] = 0; } v = t; } break; }
        if (!q->parent || q->parent->type != WN_ELEM) break;
    }
    if (!v) v = svp_ini(k);
    struct wb o = {0};
    if (SVP_COLOR(k)) {
        int ok = 0; uint32_t c = is_kw(v, wu_strlen(v), "currentcolor") ? (ok = 1, n->st->color) : wc_parse_color(v, &ok);
        if (ok) { wb_add(&o, c >> 24 == 255 ? "rgb(" : "rgba("); for (int s = 16; s >= 0; s -= 8) { wb_addint(&o, (int)(c >> s & 255)); if (s) wb_add(&o, ", "); } if (c >> 24 != 255) { wb_add(&o, ", "); tz_pon(&o, ((int64_t)(c >> 24) * 1000 / 255 + 5) / 10 * 100); } wb_addc(&o, ')'); }
        else wb_add(&o, v);
    } else if (k == SVP_D && !wu_streq(v, "none")) {
        const char *e, *p = tz_ruta(v, &e); int64_t x; wb_add(&o, "path(\""); int prim = 1;
        for (p = tz_junta(p); *p && p != e; p = tz_junta(p)) { if (!prim) wb_addc(&o, ' '); prim = 0; if (tz_es_num(p)) { const char *z = tz_num(p, &x); if (!z) break; tz_pon(&o, x); p = z; } else wb_addc(&o, *p++); }
        wb_add(&o, "\")");
    }
    else if (k == SVP_DASH || k == SVP_DASHOFF || k == SVP_STROKE_WIDTH || k == SVP_R || k == SVP_CX || k == SVP_CY || k == SVP_X || k == SVP_Y || k == SVP_RX || k == SVP_RY) {
        const char *p = v; int64_t x;
        for (p = tz_junta(p); *p; p = tz_junta(p)) { if (!tz_es_num(p)) { o.len = 0; wb_add(&o, v); break; } if (o.len) wb_add(&o, ", "); p = tz_num(p, &x); tz_pon(&o, x); if (*p == '%') { wb_addc(&o, '%'); p++; } else if (wu_isalpha(*p) && !(p[0] == 'p' && p[1] == 'x')) { o.len = 0; wb_add(&o, v); break; } else wb_add(&o, "px"); }
    } else wb_add(&o, v);
    wu_copy(out, o.p ? o.p : "", max); wb_free(&o); return 1;
}
