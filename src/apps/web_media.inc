/* SOMA_962_VISTA: consultas de medios (incluido en web_css.c). Antes una consulta se reducia a un rango de anchuras: las de altura,
 * proporcion, "or", "not" con parentesis o "400px <= width < 900px" se daban por ciertas o falsas segun cayera, y no cambiaban al cambiar
 * el tamano de la ventana. Ahora cada regla recuerda su condicion (c->mq) y se evalua al calcular los estilos; matchMedia usa lo mismo. */
struct mqx { const char *p, *e; int vw, vh; };
int g_wc_oscuro;                                                       /* prefers-color-scheme: dark (lo pone quien pinta) */
int g_wc_quieto;                                                       /* prefers-reduced-motion: reduce */
static void mq_ws(struct mqx *m) { while (m->p < m->e && wu_isspace(*m->p)) m->p++; }
static int mq_pal(struct mqx *m, const char *w)                        /* la palabra w en este punto; avanza */
{
    mq_ws(m); uint32_t l = wu_strlen(w); if ((uint32_t)(m->e - m->p) < l || !wu_strnieq(m->p, w, l)) return 0;
    if (m->p + l < m->e && (wu_isalnum(m->p[l]) || m->p[l] == '-')) return 0;
    m->p += l; return 1;
}
/* SOMA_1098_ENCAJE: en @media, em y ch son los de 16 px; en @container, los del contenedor ("inline-size < 15ch": los botones de casadellibro.com salian "Aniad...") */
static int s_mq_fpx = 16;
static int mq_largo(const char *t) { struct lctx cx = { s_mq_fpx, 16, 1024, 768, 0, 0 }; struct wlen l; return !parse_len(t, wu_strlen(t), &cx, &l, 1) || l.kind != LK_VAL ? 0 : l.px; }
/* un valor en milesimas. *cl: 'l' longitud (px), 'n' numero o "a / b", 'r' resolucion, 'k' no es un valor */
static int64_t mq_valor(const char *a, const char *b, char *cl)
{
    char t[64]; while (a < b && wu_isspace(*a)) a++; while (b > a && wu_isspace(b[-1])) b--;
    uint32_t n = (uint32_t)(b - a); if (!n || n >= sizeof t) { *cl = 'k'; return 0; }
    memcpy(t, a, n); t[n] = 0;
    if (wu_startsi(t, "calc(")) { *cl = 'l'; return (int64_t)mq_largo(t) * 1000; }
    if (!(wu_isdigit(t[0]) || t[0] == '.' || t[0] == '-' || t[0] == '+')) { *cl = 'k'; return 0; }
    const char *q = t; int32_t v = 0; if (!parse_num(&q, &v)) { *cl = 'k'; return 0; }
    while (wu_isspace(*q)) q++;
    if (!*q) { *cl = 'n'; return v; }
    for (const char *z = q; *z; z++) if (*z == '\\') { *cl = 'k'; return 0; }          /* SOMA_1124: "min-width: 0\\0" es solo para Internet Explorer */
    if (*q == '/') { q++; while (wu_isspace(*q)) q++; int32_t w = 0; if (!parse_num(&q, &w) || w <= 0) { *cl = 'k'; return 0; } *cl = 'n'; return (int64_t)v * 1000 / w; }
    if (wu_strieq(q, "dppx") || wu_strieq(q, "x")) { *cl = 'r'; return v; }
    if (wu_strieq(q, "dpi")) { *cl = 'r'; return v / 96; }
    if (wu_strieq(q, "dpcm")) { *cl = 'r'; return (int64_t)v * 254 / 9600; }
    *cl = 'l'; if (wu_strieq(q, "px")) return (int64_t)v * g_wc_zoom / 100;
    return (int64_t)mq_largo(t) * 1000;
}
#define F(s) (n == sizeof s - 1 && wu_strnieq(f, s, n))
static int64_t mq_mide(const char *f, uint32_t n, int vw, int vh)      /* el rasgo en esta pantalla; -1 = no es numerico */
{
    if (F("width") || F("device-width") || F("inline-size")) return (int64_t)vw * 1000;
    if (F("height") || F("device-height") || F("block-size")) return (int64_t)vh * 1000;
    if (F("aspect-ratio") || F("device-aspect-ratio")) return vh > 0 ? (int64_t)vw * 1000 / vh : 0;
    if (F("resolution") || F("device-pixel-ratio") || F("-webkit-device-pixel-ratio")) return 1000;
    if (F("horizontal-viewport-segments") || F("vertical-viewport-segments")) return 1000;
    if (F("color")) return 8000;
    if (F("monochrome") || F("grid") || F("color-index")) return 0;
    return -1;
}
/* 1 cierta, 0 falsa, -1 no se entiende (cuenta como falsa, tambien con "not") */
static int mq_rasgo(const char *a, const char *b, int vw, int vh)
{
    while (a < b && wu_isspace(*a)) a++;
    while (b > a && wu_isspace(b[-1])) b--;
#define BUSCA_OP(v, desde) const char *v = desde; { int d = 0; while (v < b && !(!d && (*v == '<' || *v == '>' || *v == '='))) { if (*v == '(') d++; else if (*v == ')') d--; v++; } }
    BUSCA_OP(op, a)
    if (op < b) {                                                       /* "width >= 400px", "400px <= width < 900px" */
        const char *o1 = op + 1; char c1 = *op; int eq1 = c1 == '='; if (!eq1 && o1 < b && *o1 == '=') { eq1 = 1; o1++; }
        BUSCA_OP(o2, o1)
        const char *n1 = op; while (n1 > a && wu_isspace(n1[-1])) n1--;
        char cl; int64_t m = mq_mide(a, (uint32_t)(n1 - a), vw, vh);
        if (m >= 0) { int64_t v = mq_valor(o1, o2, &cl); if (cl == 'k' || o2 < b) return -1; return c1 == '=' ? m == v : c1 == '<' ? (eq1 ? m <= v : m < v) : (eq1 ? m >= v : m > v); }
        int64_t v = mq_valor(a, op, &cl); if (cl == 'k') return -1;
        const char *f0 = o1, *f1 = o2; while (f0 < f1 && wu_isspace(*f0)) f0++; while (f1 > f0 && wu_isspace(f1[-1])) f1--;
        m = mq_mide(f0, (uint32_t)(f1 - f0), vw, vh); if (m < 0) return -1;
        int r = c1 == '=' ? m == v : c1 == '<' ? (eq1 ? v <= m : v < m) : (eq1 ? v >= m : v > m);
        if (o2 < b) { const char *o3 = o2 + 1; int eq2 = o3 < b && *o3 == '='; if (eq2) o3++; int64_t w = mq_valor(o3, b, &cl); if (cl == 'k' || *o2 != c1) return -1; r = r && (c1 == '<' ? (eq2 ? m <= w : m < w) : (eq2 ? m >= w : m > w)); }
        return r;
    }
#undef BUSCA_OP
    const char *c = a; while (c < b && *c != ':') c++;
    const char *f = a, *fe = c; while (fe > f && wu_isspace(fe[-1])) fe--;
    const char *v = c < b ? c + 1 : b; while (v < b && wu_isspace(*v)) v++;
    uint32_t n = (uint32_t)(fe - f), vl = (uint32_t)(b - v); int pre = 0;
    if (n > 4 && wu_strnieq(f, "min-", 4)) { pre = 1; f += 4; n -= 4; } else if (n > 4 && wu_strnieq(f, "max-", 4)) { pre = 2; f += 4; n -= 4; }
    else if (n > 12 && wu_strnieq(f, "-webkit-min-", 12)) { pre = 1; f += 12; n -= 12; } else if (n > 12 && wu_strnieq(f, "-webkit-max-", 12)) { pre = 2; f += 12; n -= 12; }
    int64_t m = mq_mide(f, n, vw, vh);
    if (m >= 0) { if (!vl) return pre ? -1 : m != 0; char cl; int64_t w = mq_valor(v, b, &cl); if (cl == 'k') return -1; return pre == 1 ? m >= w : pre == 2 ? m <= w : m == w; }
    if (pre) return -1;
#define V(s) (vl == sizeof s - 1 && wu_strnieq(v, s, vl))
    if (F("orientation")) return !vl ? 1 : V("portrait") ? vh >= vw : V("landscape") ? vw > vh : -1;
    if (F("prefers-color-scheme")) return !vl ? 1 : V("dark") ? g_wc_oscuro != 0 : V("light") ? !g_wc_oscuro : -1;
    if (F("prefers-reduced-motion")) return !vl ? g_wc_quieto != 0 : V("reduce") ? g_wc_quieto != 0 : V("no-preference") ? !g_wc_quieto : -1;
    if (F("prefers-contrast") || F("prefers-reduced-transparency") || F("prefers-reduced-data")) return !vl ? 0 : V("no-preference");
    if (F("forced-colors") || F("inverted-colors")) return !vl ? 0 : V("none");
    if (F("hover") || F("any-hover")) return !vl ? 1 : V("hover");
    if (F("pointer") || F("any-pointer")) return !vl ? 1 : V("fine");
    if (F("display-mode")) return !vl ? 1 : V("browser");
    if (F("update")) return !vl ? 1 : V("fast");
    if (F("scripting")) return !vl ? 1 : V("enabled");
    if (F("overflow-block") || F("overflow-inline")) return !vl ? 1 : V("scroll");
    if (F("color-gamut")) return !vl ? 1 : V("srgb");
    if (F("dynamic-range") || F("video-dynamic-range")) return !vl ? 1 : V("standard");
    if (F("scan")) return !vl ? 1 : V("progressive");
#undef V
    return -1;
}
#undef F
static int mq_cond(struct mqx *m, int prof);
static void mq_salta(struct mqx *m) { int d = 0; do { if (*m->p == '(') d++; else if (*m->p == ')') d--; m->p++; } while (m->p < m->e && d); }
static int mq_grupo(struct mqx *m, int prof)                           /* "(...)": otra condicion o un rasgo */
{
    mq_ws(m); if (m->p >= m->e) return -1;
    if (*m->p != '(') { while (m->p < m->e && *m->p != '(' && !wu_isspace(*m->p)) m->p++; if (m->p < m->e && *m->p == '(') mq_salta(m); return -1; }   /* una funcion o algo raro */
    const char *a = m->p + 1; mq_salta(m); const char *b = m->p > a && m->p[-1] == ')' ? m->p - 1 : m->p;
    if (prof > 12) return -1;
    struct mqx s = { a, b, m->vw, m->vh }, t = s; mq_ws(&t);
    if (t.p < t.e && *t.p == '(') return mq_cond(&s, prof + 1);
    if (mq_pal(&t, "not")) { mq_ws(&t); if (t.p < t.e && *t.p == '(') return mq_cond(&s, prof + 1); }
    return mq_rasgo(a, b, m->vw, m->vh);
}
static int mq_cond(struct mqx *m, int prof)
{
    if (mq_pal(m, "not")) { int r = mq_grupo(m, prof); return r < 0 ? r : !r; }
    int r = mq_grupo(m, prof);
    if (mq_pal(m, "and")) { do { int s = mq_grupo(m, prof); r = r == 0 || s == 0 ? 0 : r < 0 || s < 0 ? -1 : 1; } while (mq_pal(m, "and")); }
    else if (mq_pal(m, "or")) { do { int s = mq_grupo(m, prof); r = r == 1 || s == 1 ? 1 : r < 0 || s < 0 ? -1 : 0; } while (mq_pal(m, "or")); }
    return r;
}
static int mq_empieza_not(const char *a, const char *b) { return b - a >= 3 && wu_strnieq(a, "not", 3); }
static int mq_una(const char *a, const char *b, int vw, int vh)
{
    struct mqx m = { a, b, vw, vh }; mq_ws(&m); if (m.p >= m.e) return 1;
    const char *ini = m.p; int neg = 0, r;
    if (mq_pal(&m, "not")) { mq_ws(&m); if (m.p < m.e && *m.p == '(') m.p = ini; else neg = 1; } else (void)mq_pal(&m, "only");
    mq_ws(&m);
    if (m.p < m.e && *m.p != '(' && !(m.p == ini && mq_empieza_not(ini, b))) goto tipo;
    r = mq_cond(&m, 0) == 1; goto fin;
tipo: {
        const char *t = m.p; while (m.p < m.e && (wu_isalnum(*m.p) || *m.p == '-')) m.p++;
        uint32_t n = (uint32_t)(m.p - t); if (!n) return 0;
        r = (n == 3 && wu_strnieq(t, "all", 3)) || (n == 6 && wu_strnieq(t, "screen", 6));
        if (mq_pal(&m, "and")) { int s = mq_cond(&m, 0); r = r && s == 1; }
    }
fin:
    mq_ws(&m); if (m.p < m.e) return 0;                                   /* sobra algo: consulta mal escrita */
    return neg ? !r : r;
}
int wc_media(const char *s, uint32_t n, int vw, int vh)
{
    const char *p = s, *e = s + n; while (p < e && wu_isspace(*p)) p++;
    if (p >= e) return 1;
    while (p <= e) { const char *q = p; int d = 0; while (q < e && !(*q == ',' && !d)) { if (*q == '(') d++; else if (*q == ')') d--; q++; } if (mq_una(p, q, vw, vh)) return 1; p = q + 1; }
    return 0;
}
/* las condiciones de las reglas: indice en c->mq (0 = siempre); `padre` = la de fuera (@media dentro de @media) */
static int mq_pon(struct wcss *c, const char *s, uint32_t n, int padre, int cq)
{
    while (n && wu_isspace(*s)) { s++; n--; }
    while (n && wu_isspace(s[n - 1])) n--;
    if (!n) return padre;
    for (int i = c->nmq - 1; i > 0 && i > c->nmq - 400; i--) if (c->mq[i].n == n && c->mq[i].padre == padre && c->mq[i].cq == cq && !memcmp(c->mq[i].s, s, n)) return i;
    if (c->nmq >= 60000) return padre;
    if (c->nmq + 1 >= c->capmq) {
        int k = c->capmq ? c->capmq * 2 : 64; struct wmq *q = (struct wmq *)kmalloc(sizeof *q * (uint32_t)k); if (!q) return padre;
        memset(q, 0, sizeof *q * (uint32_t)k); if (c->mq) { memcpy(q, c->mq, sizeof *q * (uint32_t)c->nmq); kfree(c->mq); } c->mq = q; c->capmq = k;
    }
    if (!c->nmq) { c->mq[0].ok = 1; c->nmq = 1; }
    struct wmq *q = &c->mq[c->nmq]; q->s = s; q->n = n; q->padre = padre; q->cq = (uint8_t)cq; q->hay_cq = (uint8_t)(cq || (padre && c->mq[padre].hay_cq)); if (cq) c->usa_cq = 1;
    q->ok = (uint8_t)((!padre || c->mq[padre].ok) && (cq || wc_media(s, n, c->vw, c->vh))); return c->nmq++;
}
static void mq_repasa(struct wcss *c)                                  /* al calcular los estilos */
{
    for (int i = 1; i < c->nmq; i++) c->mq[i].ok = (uint8_t)((!c->mq[i].padre || c->mq[c->mq[i].padre].ok) && (c->mq[i].cq || wc_media(c->mq[i].s, c->mq[i].n, c->vw, c->vh)));
}
