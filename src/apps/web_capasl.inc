/* SOMA_966_HOJAS (incluido en web_css.c): @layer, @property y @container. */
/* ---- capas de la cascada: en el orden en que aparecen; dentro de cada una, sus subcapas van antes que lo suyo. Lo que no esta en ninguna gana */
struct wcapan { const char *nom; uint32_t n; int padre; uint8_t rk; };
static int capa_pon(struct wcss *c, const char *s, uint32_t n, int padre)   /* "a.b": crea lo que falte; n = 0: anonima */
{
    while (n && wu_isspace(*s)) { s++; n--; }
    while (n && wu_isspace(s[n - 1])) n--;
    if (!c->capas) { c->capas = (struct wcapan *)kmalloc(sizeof(struct wcapan) * 200u); if (!c->capas) return padre; memset(c->capas, 0, sizeof(struct wcapan) * 200u); c->ncapas = 1; }
    do {
        uint32_t k = 0; while (k < n && s[k] != '.') k++;
        int q = 0; if (n) for (int i = 1; i < c->ncapas; i++) if (c->capas[i].padre == padre && c->capas[i].n == k && k && !memcmp(c->capas[i].nom, s, k)) { q = i; break; }
        if (!q) { if (c->ncapas >= 200) return padre; q = c->ncapas++; c->capas[q].nom = s; c->capas[q].n = k; c->capas[q].padre = padre; }
        padre = q; if (k < n) { s += k + 1; n -= k + 1; } else n = 0;
    } while (n);
    return padre;
}
static void capa_rango(struct wcss *c, int padre, int *r) { for (int i = 1; i < c->ncapas; i++) if (c->capas[i].padre == padre) { capa_rango(c, i, r); c->capas[i].rk = (uint8_t)(*r < 254 ? (*r)++ : 254); } }
static uint64_t regla_clave(const struct wcss *c, const struct wrule *r, int imp)
{
    uint32_t k = r->capa ? c->capas[r->capa].rk : 255; if (imp) k = 255 - k;
    int fuera = !(r->sel && r->sel->parts[0].esp & (ESP_HOST | ESP_SLOT)); if (imp) fuera = !fuera;      /* SOMA_986: lo de fuera gana a lo que el componente dice de su anfitrion */
    return ((uint64_t)r->origin << 58) | ((uint64_t)fuera << 57) | ((uint64_t)k << 49) | ((uint64_t)(r->sel ? r->sel->spec : 0) << 24);   /* SOMA_992: los atributos de un dibujo no traen selector */
}
/* a igual peso: el sitio de su hoja en la pagina, lo que trae con @import antes que lo suyo, y el orden dentro de ella */
static uint64_t regla_sitio(const struct wcss *c, const struct wrule *r) { return ((uint64_t)(r->amb && c->amb_ord ? c->amb_ord[r->amb] : 0) << 33) | ((uint64_t)!r->traida << 32) | (uint32_t)r->order; }
static void reglas_ordena(const struct wcss *c, struct wrule **m, int nm, int imp)     /* insercion: las listas vienen casi en orden */
{
    for (int i = 1; i < nm; i++) {
        struct wrule *x = m[i]; int j = i - 1; uint64_t kx = regla_clave(c, x, imp), sx = regla_sitio(c, x);
        for (; j >= 0; j--) { uint64_t kj = regla_clave(c, m[j], imp); if (kj < kx || (kj == kx && regla_sitio(c, m[j]) <= sx)) break; m[j + 1] = m[j]; }
        m[j + 1] = x;
    }
}

/* ---- @property: valor inicial y si se hereda */
struct wpreg { struct wpreg *sig; struct wvar v; uint32_t nl; uint8_t hereda, hay; };
static struct wpreg **s_preg;                                          /* las del documento cuyos estilos se estan calculando */
static struct wpreg *preg_de(struct wpreg **t, const char *n, uint32_t nl) { if (!t) return 0; for (struct wpreg *q = t[wu_hash(n, nl) & 63]; q; q = q->sig) if (q->nl == nl && !memcmp(q->v.name, n, nl)) return q; return 0; }
static void preg_pon(struct wcss *c, const char *n, uint32_t nl, const char *val, uint32_t vl, int hereda, int hay)
{
    if (nl < 3) return;
    c->npreg++;
    if (!c->preg) { c->preg = (struct wpreg **)wa_zalloc(&c->d->ar, sizeof(void *) * 64u); if (!c->preg) return; s_preg = c->preg; }
    struct wpreg *q = preg_de(c->preg, n, nl); if (!q) { q = (struct wpreg *)wa_zalloc(&c->d->ar, sizeof *q); if (!q) return; q->v.name = wa_strndup(&c->d->ar, n, nl); q->nl = nl; struct wpreg **k = &c->preg[wu_hash(n, nl) & 63]; q->sig = *k; *k = q; }
    q->v.val = wa_strndup(&c->d->ar, val ? val : "", vl); q->hereda = (uint8_t)hereda; q->hay = (uint8_t)hay;
}
static void preg_lee(struct wcss *c, const char *s, const char *e, const char *p, const char *pe)
{
    while (s < e && wu_isspace(*s)) s++;
    while (e > s && wu_isspace(e[-1])) e--;
    const char *val = 0; uint32_t vl = 0; int her = 1, hay = 0;
    while (p < pe) {
        while (p < pe && (wu_isspace(*p) || *p == ';')) p++;
        const char *n = p; while (p < pe && *p != ':' && *p != ';') p++;
        const char *ne = p; if (p >= pe) break;
        if (*p == ';') continue;
        p++; int d = 0; const char *v = p; char q = 0; while (p < pe && (*p != ';' || d || q)) { if (q) { if (*p == q) q = 0; } else if (*p == '"' || *p == '\'') q = *p; else if (*p == '(') d++; else if (*p == ')') d--; p++; }
        const char *ve = p; while (v < ve && wu_isspace(*v)) v++;
        while (ve > v && wu_isspace(ve[-1])) ve--;
        while (ne > n && wu_isspace(ne[-1])) ne--;
        if (is_kw(n, (uint32_t)(ne - n), "inherits")) her = is_kw(v, (uint32_t)(ve - v), "true"); else if (is_kw(n, (uint32_t)(ne - n), "initial-value")) { val = v; vl = (uint32_t)(ve - v); hay = 1; }
    }
    preg_pon(c, s, (uint32_t)(e - s), val, vl, her, hay);
}

/* ---- @container: la condicion se mira en el contenedor de cada elemento, con el tamano que tuvo en la ultima maquetacion */
static int cq_vale(struct wcss *c, const struct wmq *q, const struct wnode *cont)
{
    const char *p = q->s, *e = q->s + q->n; while (p < e && wu_isspace(*p)) p++;
    const char *nom = p; uint32_t nn = 0; if (p < e && *p != '(' && !wu_strnieq(p, "not ", 4) && !(e - p > 6 && wu_strnieq(p, "style(", 6))) { while (p < e && !wu_isspace(*p) && *p != '(') p++; nn = (uint32_t)(p - nom); while (p < e && wu_isspace(*p)) p++; }
    for (; cont && nn; cont = cont->st ? cont->st->cqn : 0) { const char *l = cont->st->cont_n; int ok = 0; while (l && *l) { while (*l == ' ') l++; const char *a = l; while (*l && *l != ' ') l++; if ((uint32_t)(l - a) == nn && !memcmp(a, nom, nn)) ok = 1; } if (ok) break; }
    if (!cont || !cont->cq_ok) return 0;
    if (p >= e) return 1;
    struct mqx m = { p, e, cont->cqw, cont->cqh }; s_mq_fpx = cont->st && cont->st->font_px > 0 ? cont->st->font_px : 16; int neg = mq_pal(&m, "not"), r = mq_cond(&m, 0); s_mq_fpx = 16; (void)c; return neg ? r == 0 : r == 1;
}
static int mq_vale(struct wcss *c, int i, const struct wnode *cont) { for (; i; i = c->mq[i].padre) { if (!c->mq[i].ok) return 0; if (c->mq[i].cq && !cq_vale(c, &c->mq[i], cont)) return 0; } return 1; }
/* tras maquetar: apunta el tamano de cada contenedor; 1 = alguno ha cambiado (hay que volver a calcular) */
int wc_contenedor(struct wnode *n, int w, int h) { int r = !n->cq_ok || n->cqw != w || n->cqh != h; n->cq_ok = 1; n->cqw = w; n->cqh = h; return r; }
int wc_usa_contenedores(const struct wcss *c) { return c->usa_cq; }
int wc_usa_enganche(const struct wcss *c) { return c->usa_eng; }           /* SOMA_1124 */
