/* SOMA_1136_WEBGL: del texto a simbolos, con el preprocesador (#define, #if, #extension...). Incluido en sl.c */
enum { T_FIN, T_ID, T_INT, T_UINT, T_FLT, T_OP, T_MAL };
struct mac { int fn, np, nt, off; struct tk *t; struct idn **par; };
struct idn { struct idn *sig; const char *s; uint32_t n; uint16_t kw; struct mac *m; struct sim *sim; };
struct tk { uint8_t t, bol, esp; int32_t lin; struct idn *id; uint32_t v; };
struct tkl { struct tk *v; int n, cap; };

struct trozo { struct trozo *sig; uint32_t n, cap; uint8_t d[]; };
struct sl {
    struct sl_prog *P; struct trozo *ar; struct idn *ids[256]; const char *src; uint32_t n; int gl2, ver, mal; uint32_t ext, disp;
    struct tkl cru, tok; int tp;
    struct sim *amb; int prof;                                             /* nombres por ambitos */
    uint8_t pfloat, pint; struct fn *main, *fact; int bucle, selec;
    int nmas;
    struct cg *g;
};
static void *al(struct sl *S, uint32_t n)
{
    n = (n + 15u) & ~15u; struct trozo *t = S->ar;
    if (!t || t->n + n > t->cap) { uint32_t c = n > 65000 ? n : 65536; t = (struct trozo *)kmalloc(sizeof *t + c); if (!t) { S->mal = 2; static uint8_t nada[1 << 16]; memset(nada, 0, sizeof nada); return nada; } t->n = 0; t->cap = c; t->sig = S->ar; S->ar = t; }
    void *p = t->d + t->n; t->n += n; memset(p, 0, n); return p;
}
static void lg(struct sl_prog *P, const char *s) { while (*s && P->nlog + 1 < sizeof P->log) P->log[P->nlog++] = *s++; P->log[P->nlog] = 0; }
static void lgn(struct sl_prog *P, int v) { char b[12]; int k = 11; b[k] = 0; unsigned u = v < 0 ? 0u - (unsigned)v : (unsigned)v; do b[--k] = (char)('0' + u % 10); while (u /= 10); if (v < 0) b[--k] = '-'; lg(P, b + k); }
static void falla(struct sl *S, int lin, const char *tok, const char *m)
{
    if (S->mal) return;
    S->mal = 1; S->P->err = 1; lg(S->P, "ERROR: 0:"); lgn(S->P, lin); lg(S->P, ": '"); lg(S->P, tok ? tok : ""); lg(S->P, "' : "); lg(S->P, m); lg(S->P, "\n");
    S->tp = S->tok.n ? S->tok.n - 1 : 0;
}
static struct idn *idde(struct sl *S, const char *s, uint32_t n)
{
    uint32_t h = 5381; for (uint32_t i = 0; i < n; i++) h = h * 33u ^ (uint8_t)s[i];
    struct idn **c = &S->ids[(h ^ h >> 11) & 255], *q; for (q = *c; q; q = q->sig) if (q->n == n && !memcmp(q->s, s, n)) return q;
    q = (struct idn *)al(S, sizeof *q); char *t = (char *)al(S, n + 1); memcpy(t, s, n); q->s = t; q->n = n; q->sig = *c; *c = q; return q;
}
static struct tk *tkmete(struct sl *S, struct tkl *l, struct tk t)
{
    if (l->n >= l->cap) { int c = l->cap ? l->cap * 2 : 1024; struct tk *v = c > 4000000 ? 0 : (struct tk *)kmalloc((size_t)c * sizeof *v); if (!v) { S->mal = 2; l->n = 0; return l->v; } if (l->v) { memcpy(v, l->v, (size_t)l->n * sizeof *v); kfree(l->v); } l->v = v; l->cap = c; }
    l->v[l->n] = t; return &l->v[l->n++];
}
static int let(int c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_'; }
static int dig(int c) { return c >= '0' && c <= '9'; }
static float fde(const char *s, const char *e)
{
    double m = 0; int ex = 0, pt = 0;
    for (; s < e; s++) {
        if (*s == '.') { pt = 1; continue; }
        if (*s == 'e' || *s == 'E') { int ng = 0, x = 0; s++; if (s < e && (*s == '+' || *s == '-')) ng = *s++ == '-'; for (; s < e && dig(*s); s++) if (x < 1000) x = x * 10 + *s - '0'; ex += ng ? -x : x; break; }
        if (!dig(*s)) break;
        if (m < 1e18) { m = m * 10 + (*s - '0'); if (pt) ex--; } else if (!pt) ex++;
    }
    if (m == 0) return 0;
    double p = 10, r = 1; int k = ex < 0 ? -ex : ex; if (k > 400) k = 400; for (; k; k >>= 1, p *= p) if (k & 1) r *= p;
    return (float)(ex < 0 ? m / r : m * r);
}
static uint32_t fb(float f) { uint32_t u; memcpy(&u, &f, 4); return u; }
static float bf(uint32_t u) { float f; memcpy(&f, &u, 4); return f; }
static void lexico(struct sl *S)
{
    const char *p = S->src, *e = p + S->n; int lin = 1, bol = 1, esp = 0; static const char *const O3[] = { "<<=", ">>=" }, *const O2[] = { "++", "--", "<=", ">=", "==", "!=", "&&", "||", "^^", "+=", "-=", "*=", "/=", "%=", "&=", "|=", "^=", "<<", ">>", "##" };
    while (p < e && !S->mal) {
        int c = (uint8_t)*p;
        if (c == '\n' || c == '\r') { if (c == '\r' && p + 1 < e && p[1] == '\n') p++; p++; lin++; bol = 1; continue; }
        if (c == ' ' || c == '\t' || c == '\v' || c == '\f') { p++; esp = 1; continue; }
        if (c == '\\' && p + 1 < e && (p[1] == '\n' || p[1] == '\r')) { p += p[1] == '\r' && p + 2 < e && p[2] == '\n' ? 3 : 2; lin++; continue; }
        if (c == '/' && p + 1 < e && p[1] == '/') { while (p < e && *p != '\n' && *p != '\r') { if (*p == '\\' && p + 1 < e && p[1] == '\n') { p++; lin++; } p++; } continue; }
        if (c == '/' && p + 1 < e && p[1] == '*') { p += 2; while (p + 1 < e && !(p[0] == '*' && p[1] == '/')) { if (*p == '\n') lin++; p++; } if (p + 1 >= e) { falla(S, lin, "", "unexpected end of file found in comment"); return; } p += 2; esp = 1; continue; }
        struct tk t; memset(&t, 0, sizeof t); t.lin = lin; t.bol = (uint8_t)bol; t.esp = (uint8_t)esp; bol = esp = 0; const char *q = p;
        if (let(c)) { while (p < e && (let(*p) || dig(*p))) p++; t.t = T_ID; t.id = idde(S, q, (uint32_t)(p - q)); }
        else if (dig(c) || (c == '.' && p + 1 < e && dig(p[1]))) {
            int fl = 0;
            if (c == '0' && p + 1 < e && (p[1] | 32) == 'x') { p += 2; uint32_t v = 0; for (; p < e; p++) { int h = *p | 32, d = dig(*p) ? *p - '0' : h >= 'a' && h <= 'f' ? h - 'a' + 10 : -1; if (d < 0) break; v = v * 16 + (uint32_t)d; } t.v = v; t.t = T_INT; }
            else {
                while (p < e && dig(*p)) p++;
                if (p < e && *p == '.') { fl = 1; p++; while (p < e && dig(*p)) p++; }
                if (p < e && (*p | 32) == 'e' && p + 1 < e && (dig(p[1]) || ((p[1] == '+' || p[1] == '-') && p + 2 < e && dig(p[2])))) { fl = 1; p += 2; while (p < e && dig(*p)) p++; }
                if (fl) { t.t = T_FLT; t.v = fb(fde(q, p)); if (p < e && (*p | 32) == 'f') p++; }
                else { uint32_t v = 0; int b = *q == '0' ? 8 : 10; for (const char *k = q; k < p; k++) v = v * (uint32_t)b + (uint32_t)(*k - '0'); t.v = v; t.t = T_INT; if (p < e && (*p | 32) == 'f') { p++; t.t = T_FLT; t.v = fb(fde(q, p - 1)); } }
            }
            if (t.t == T_INT && p < e && (*p | 32) == 'u') { p++; t.t = T_UINT; }
            if (p < e && let(*p)) { while (p < e && (let(*p) || dig(*p))) p++; t.t = T_MAL; }
            t.id = idde(S, q, (uint32_t)(p - q));
        } else {
            int l = 1; for (unsigned i = 0; i < sizeof O2 / sizeof *O2 && l == 1; i++) if (p + 1 < e && p[0] == O2[i][0] && p[1] == O2[i][1]) l = 2;
            for (unsigned i = 0; i < 2; i++) if (p + 2 < e && !memcmp(p, O3[i], 3)) l = 3;
            t.t = c < 128 && c > 32 && c != '@' && c != '$' && c != '"' && c != '\'' && c != '`' && c != '\\' ? T_OP : T_MAL; for (int i = 0; i < l; i++) t.v |= (uint32_t)(uint8_t)p[i] << (8 * i);
            p += l; t.id = idde(S, q, (uint32_t)l);
        }
        tkmete(S, &S->cru, t);
    }
    struct tk f; memset(&f, 0, sizeof f); f.t = T_FIN; f.bol = 1; f.lin = lin; f.id = idde(S, "", 0); tkmete(S, &S->cru, f);
}
static int es_id(const struct tk *t, const char *s) { return t->t == T_ID && !strcmp(t->id->s, s); }
static void mac_num(struct sl *S, const char *n, uint32_t v)
{
    struct mac *m = (struct mac *)al(S, sizeof *m); m->nt = 1; m->t = (struct tk *)al(S, sizeof *m->t); m->t->t = T_INT; m->t->v = v; m->t->id = idde(S, "1", 1); idde(S, n, (uint32_t)strlen(n))->m = m;
}
/* expande de in[*i] a out; fin: hasta donde se puede leer */
static void expande(struct sl *S, const struct tk *in, int *i, int fin, struct tkl *out, int prof)
{
    const struct tk *t = &in[*i]; struct mac *m = t->t == T_ID ? t->id->m : 0; if (S->mal) { *i = fin; return; }
    if (prof > 64 || S->tok.n > 2000000) { falla(S, t->lin, t->id->s, "macro expansion too deep"); *i = fin; return; }
    if (!m || m->off || (m->fn && !(*i + 1 < fin && in[*i + 1].t == T_OP && in[*i + 1].v == '('))) { tkmete(S, out, *t); ++*i; return; }
    struct tkl arg[64]; int na = 0, lin = t->lin; memset(arg, 0, sizeof(struct tkl) * (size_t)(m->np < 64 ? m->np + 1 : 64));
    if (m->fn) {
        int k = *i + 2, ab = 1, ini = k;
        for (; k < fin; k++) {
            if (in[k].t == T_OP && in[k].v == '(') ab++;
            int cierra = in[k].t == T_OP && in[k].v == ')' && !--ab;
            if (cierra || (ab == 1 && in[k].t == T_OP && in[k].v == ',')) { if (na >= 63 || na > m->np) break; if (na < m->np) for (int q = ini; q < k; ) expande(S, in, &q, k, &arg[na], prof + 1); if (na < m->np || k > ini) na++; ini = k + 1; }
            if (cierra) break;
        }
        if (k >= fin) falla(S, lin, t->id->s, "unterminated macro argument list"); else if (na != m->np && !(m->np == 0 && !na)) falla(S, lin, t->id->s, "wrong number of macro arguments");
        *i = k + 1;
    } else ++*i;
    if (!S->mal) {
        struct tkl b = { 0, 0, 0 };
        for (int k = 0; k < m->nt; k++) {
            int p = -1; for (int q = 0; q < m->np && m->t[k].t == T_ID; q++) if (m->par[q] == m->t[k].id) p = q;
            if (p >= 0) for (int q = 0; q < arg[p].n; q++) { struct tk x = arg[p].v[q]; x.lin = lin; tkmete(S, &b, x); } else { struct tk x = m->t[k]; x.lin = lin; if (x.t == T_ID && !strcmp(x.id->s, "__LINE__")) { x.t = T_INT; x.v = (uint32_t)lin; } tkmete(S, &b, x); }
        }
        m->off = 1; for (int q = 0; q < b.n && !S->mal; ) expande(S, b.v, &q, b.n, out, prof + 1); m->off = 0; if (b.v) kfree(b.v);
    }
    for (int q = 0; q < na && q < 64; q++) if (arg[q].v) kfree(arg[q].v);
}
static int64_t pp_ev(struct sl *S, const struct tk *t, int *i, int n, int niv)
{
    int64_t a = 0;
    if (niv == 10) {
        if (*i >= n) { falla(S, t[0].lin, "", "syntax error in #if"); return 0; }
        const struct tk *q = &t[(*i)++];
        if (q->t == T_INT || q->t == T_UINT) return (int32_t)q->v;
        if (q->t == T_OP) switch (q->v) { case '(': a = pp_ev(S, t, i, n, 0); if (*i < n && t[*i].v == ')') ++*i; else falla(S, q->lin, "", "missing ) in #if"); return a; case '!': return !pp_ev(S, t, i, n, 10); case '-': return -pp_ev(S, t, i, n, 10); case '+': return pp_ev(S, t, i, n, 10); case '~': return ~pp_ev(S, t, i, n, 10); }
        if (q->t == T_ID && S->ver < 300) return 0;
        falla(S, q->lin, q->id->s, "unexpected token in conditional expression"); return 0;
    }
    a = pp_ev(S, t, i, n, niv + 1);
    while (*i < n && t[*i].t == T_OP && !S->mal) {
        static const struct { uint32_t o; int n; } T[] = { { '|' | '|' << 8, 0 }, { '&' | '&' << 8, 1 }, { '|', 2 }, { '^', 3 }, { '&', 4 }, { '=' | '=' << 8, 5 }, { '!' | '=' << 8, 5 }, { '<', 6 }, { '>', 6 }, { '<' | '=' << 8, 6 }, { '>' | '=' << 8, 6 }, { '<' | '<' << 8, 7 }, { '>' | '>' << 8, 7 }, { '+', 8 }, { '-', 8 }, { '*', 9 }, { '/', 9 }, { '%', 9 } };
        uint32_t o = t[*i].v; int k = -1; for (unsigned q = 0; q < sizeof T / sizeof *T; q++) if (T[q].o == o) k = T[q].n; if (k != niv) break;
        ++*i; int64_t b = pp_ev(S, t, i, n, niv + 1);
        switch (o) { case '|' | '|' << 8: a = a || b; break; case '&' | '&' << 8: a = a && b; break; case '|': a |= b; break; case '^': a ^= b; break; case '&': a &= b; break; case '=' | '=' << 8: a = a == b; break; case '!' | '=' << 8: a = a != b; break;
        case '<': a = a < b; break; case '>': a = a > b; break; case '<' | '=' << 8: a = a <= b; break; case '>' | '=' << 8: a = a >= b; break; case '<' | '<' << 8: a = (int32_t)((uint32_t)a << (b & 31)); break; case '>' | '>' << 8: a = (int32_t)a >> (b & 31); break;
        case '+': a += b; break; case '-': a -= b; break; case '*': a *= b; break; default: if (!b) { falla(S, t[0].lin, "", "division by zero in #if"); return 0; } a = o == '/' ? a / b : a % b; }
    }
    return a;
}
static const struct { const char *n; int gl; uint32_t b; const char *mac; } EXTS[] = { { "GL_OES_standard_derivatives", 1, SLX_DERIV, 0 }, { "GL_EXT_frag_depth", 1, SLX_FDEPTH, 0 }, { "GL_EXT_draw_buffers", 1, SLX_DBUF, 0 }, { "GL_EXT_shader_texture_lod", 1, SLX_LOD, 0 } };
static void preprocesa(struct sl *S)
{
    lexico(S); if (S->mal) return;
    struct tk *t = S->cru.v; int n = S->cru.n, i = 0, np = 0, pri = 1; uint8_t pila[64]; int activo = 1;      /* pila: 0 aun no, 1 en el que vale, 2 ya paso; +4: #else visto; +8: el de fuera estaba apagado */
    S->ver = 100;
    while (i < n && !S->mal) {
        if (t[i].t == T_FIN) break;
        if (!(t[i].bol && t[i].t == T_OP && t[i].v == '#')) { pri = 0; if (activo) { if (t[i].t == T_MAL) { falla(S, t[i].lin, t[i].id->s, "syntax error"); break; } if (t[i].t == T_ID && !strcmp(t[i].id->s, "__LINE__")) { t[i].t = T_INT; t[i].v = (uint32_t)t[i].lin; } expande(S, t, &i, n - 1, &S->tok, 0); } else i++; continue; }
        int f = i + 1; while (!t[f].bol) f++;
        const struct tk *d = &t[i + 1]; int nd = f - i - 1, lin = t[i].lin; const int era = pri; pri = 0; i = f; if (!nd) continue;
        const char *w = d->t == T_ID ? d->id->s : "";
        if (!strcmp(w, "ifdef") || !strcmp(w, "ifndef") || !strcmp(w, "if") || !strcmp(w, "elif")) {
            int el = !strcmp(w, "elif"), v = 0; if (el && (!np || pila[np - 1] & 4)) { falla(S, lin, "elif", "unexpected #elif"); break; }
            int mira = el ? !(pila[np - 1] & 8) && (pila[np - 1] & 3) == 0 : activo;
            if (mira) {
                if (w[2] == 'd' || w[2] == 'n') { if (nd < 2 || d[1].t != T_ID) { falla(S, lin, w, "missing macro name"); break; } v = (d[1].id->m != 0) == (w[2] == 'd'); }
                else {
                    struct tkl l = { 0, 0, 0 };
                    for (int k = 1; k < nd && !S->mal; ) {
                        if (es_id(&d[k], "defined")) { int p = k + 1 < nd && d[k + 1].v == '(' && d[k + 1].t == T_OP, q = k + 1 + p; if (q >= nd || d[q].t != T_ID || (p && !(q + 1 < nd && d[q + 1].v == ')'))) { falla(S, lin, "defined", "syntax error"); break; } struct tk x = d[k]; x.t = T_INT; x.v = d[q].id->m != 0; tkmete(S, &l, x); k = q + 1 + p; }
                        else expande(S, d, &k, nd, &l, 0);
                    }
                    int k = 0; if (!S->mal) { if (!l.n) falla(S, lin, w, "missing expression"); else { v = pp_ev(S, l.v, &k, l.n, 0) != 0; if (k < l.n) falla(S, lin, l.v[k].id->s, "unexpected token after conditional expression"); } }
                    if (l.v) kfree(l.v);
                }
            }
            if (el) { if (mira) pila[np - 1] = (uint8_t)((pila[np - 1] & ~3) | (v ? 1 : 0)); else if ((pila[np - 1] & 3) == 1) pila[np - 1] = (uint8_t)((pila[np - 1] & ~3) | 2); }
            else { if (np >= 64) { falla(S, lin, w, "too many nested conditionals"); break; } pila[np++] = (uint8_t)(activo ? v ? 1 : 0 : 8 | 2); }
            activo = !(pila[np - 1] & 8) && (pila[np - 1] & 3) == 1; continue;
        }
        if (!strcmp(w, "else")) { if (!np || pila[np - 1] & 4) { falla(S, lin, "else", "unexpected #else"); break; } uint8_t *p = &pila[np - 1]; *p = (uint8_t)((*p & 8) | 4 | ((*p & 3) == 0 ? 1 : 2)); activo = !(*p & 8) && (*p & 3) == 1; continue; }
        if (!strcmp(w, "endif")) { if (!np) { falla(S, lin, "endif", "unexpected #endif"); break; } np--; activo = !np || (!(pila[np - 1] & 8) && (pila[np - 1] & 3) == 1); continue; }
        if (!activo) continue;
        if (!strcmp(w, "define")) {
            if (nd < 2 || d[1].t != T_ID) { falla(S, lin, "define", "missing macro name"); break; }
            struct idn *id = d[1].id; if (!strncmp(id->s, "GL_", 3) || !strcmp(id->s, "defined") || !strncmp(id->s, "__LINE", 6) || !strncmp(id->s, "__VERS", 6) || !strncmp(id->s, "__FILE", 6)) { falla(S, lin, id->s, "macro name is reserved"); break; }
            struct mac *m = (struct mac *)al(S, sizeof *m); int k = 2; struct idn *pa[64];
            if (k < nd && d[k].t == T_OP && d[k].v == '(' && !d[k].esp) { m->fn = 1; k++; if (k < nd && d[k].v == ')' && d[k].t == T_OP) k++; else for (;;) { if (k + 1 >= nd || d[k].t != T_ID || m->np >= 64) { falla(S, lin, id->s, "bad macro parameters"); break; } pa[m->np++] = d[k++].id; if (d[k].v == ')') { k++; break; } if (d[k].v != ',') { falla(S, lin, id->s, "bad macro parameters"); break; } k++; } }
            if (S->mal) break;
            m->par = (struct idn **)al(S, sizeof(void *) * (uint32_t)(m->np + 1)); memcpy(m->par, pa, sizeof(void *) * (size_t)m->np); m->nt = nd - k; m->t = (struct tk *)al(S, (uint32_t)sizeof(struct tk) * (uint32_t)(m->nt + 1)); memcpy(m->t, d + k, sizeof(struct tk) * (size_t)m->nt);
            if (id->m) { int ig = id->m->fn == m->fn && id->m->np == m->np && id->m->nt == m->nt; for (int q = 0; ig && q < m->np; q++) ig = m->par[q] == id->m->par[q]; for (int q = 0; ig && q < m->nt; q++) ig = m->t[q].t == id->m->t[q].t && m->t[q].id == id->m->t[q].id; if (!ig) { falla(S, lin, id->s, "macro redefined"); break; } }
            id->m = m; continue;
        }
        if (!strcmp(w, "undef")) { if (nd < 2 || d[1].t != T_ID) falla(S, lin, "undef", "missing macro name"); else if (!strncmp(d[1].id->s, "GL_", 3) || !strncmp(d[1].id->s, "__", 2)) falla(S, lin, d[1].id->s, "cannot undefine a predefined macro"); else d[1].id->m = 0; continue; }
        if (!strcmp(w, "version")) { int v = nd > 1 && d[1].t == T_INT ? (int)d[1].v : 0; if (!era || lin != t[0].lin || t[0].v != '#') { falla(S, lin, "version", "#version directive must occur on the first line of the shader"); break; } if (!(v == 100 && nd == 2) && !(v == 300 && S->gl2 && nd == 3 && es_id(&d[2], "es"))) { falla(S, lin, nd > 1 ? d[1].id->s : "", "client/version number not supported"); break; } S->ver = v; mac_num(S, "__VERSION__", (uint32_t)v); continue; }
        if (!strcmp(w, "extension")) {
            if (nd < 4 || d[1].t != T_ID || d[2].v != ':' || d[3].t != T_ID) { falla(S, lin, "extension", "invalid extension directive"); break; }
            const char *x = d[1].id->s, *c = d[3].id->s; uint32_t b = 0; for (unsigned q = 0; q < sizeof EXTS / sizeof *EXTS; q++) if (!strcmp(x, EXTS[q].n) && S->ver == 100 && !S->gl2 && (S->disp & EXTS[q].b)) b = EXTS[q].b;
            if (!strcmp(x, "all")) continue;
            if (!b) { if (!strcmp(c, "require")) falla(S, lin, x, "extension is not supported"); continue; }
            if (strcmp(c, "disable")) S->ext |= b; else S->ext &= ~b; continue;
        }
        if (!strcmp(w, "error")) { char b[200]; int k = 0; for (int q = 1; q < nd && k < 150; q++) { for (const char *c = d[q].id->s; *c && k < 190; ) b[k++] = *c++; b[k++] = ' '; } b[k] = 0; falla(S, lin, "error", b); break; }
        if (!strcmp(w, "pragma") || !strcmp(w, "line")) continue;
        falla(S, lin, w, "invalid directive name");
    }
    if (np && !S->mal) falla(S, t[n - 1].lin, "", "unexpected end of file found in conditional block");
    struct tk f = t[n - 1]; tkmete(S, &S->tok, f);
}
