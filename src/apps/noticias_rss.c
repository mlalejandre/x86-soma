/* SOMA_337_NOTICIAS: lector de RSS/Atom y piezas puras de la aplicacion de Noticias. Ver noticias_rss.h. */
#include "noticias_rss.h"

static uint32_t nlen(const char *s) { uint32_t n = 0; while (s[n]) n++; return n; }
static int pre(const char *s, const char *e, const char *p) { while (*p) { if (s >= e || *s != *p) return 0; s++; p++; } return 1; }
static const char *busca(const char *s, const char *e, const char *p)
{
    uint32_t k = nlen(p);
    for (; s + k <= e; s++) if (pre(s, e, p)) return s;
    return 0;
}
static char minus(char c) { return (c >= 'A' && c <= 'Z') ? (char)(c + 32) : c; }

/* ---------------------------------------------------------------- texto */
static uint32_t utf8_pon(char *o, uint32_t cap, uint32_t n, uint32_t cp)
{
    char b[4]; uint32_t k = 0;
    if (cp == 0 || cp > 0x10FFFF || (cp >= 0xD800 && cp <= 0xDFFF)) return n;
    if (cp < 0x80) b[k++] = (char)cp;
    else if (cp < 0x800) { b[k++] = (char)(0xC0 | (cp >> 6)); b[k++] = (char)(0x80 | (cp & 63)); }
    else if (cp < 0x10000) { b[k++] = (char)(0xE0 | (cp >> 12)); b[k++] = (char)(0x80 | ((cp >> 6) & 63)); b[k++] = (char)(0x80 | (cp & 63)); }
    else { b[k++] = (char)(0xF0 | (cp >> 18)); b[k++] = (char)(0x80 | ((cp >> 12) & 63)); b[k++] = (char)(0x80 | ((cp >> 6) & 63)); b[k++] = (char)(0x80 | (cp & 63)); }
    if (n + k + 1 > cap) return n;
    for (uint32_t i = 0; i < k; i++) o[n++] = b[i];
    return n;
}
static const struct { const char *n; uint32_t cp; } ENT[] = {
    { "amp", '&' }, { "lt", '<' }, { "gt", '>' }, { "quot", '"' }, { "apos", '\'' }, { "nbsp", ' ' },
    { "aacute", 0xE1 }, { "eacute", 0xE9 }, { "iacute", 0xED }, { "oacute", 0xF3 }, { "uacute", 0xFA }, { "ntilde", 0xF1 }, { "uuml", 0xFC },
    { "Aacute", 0xC1 }, { "Eacute", 0xC9 }, { "Iacute", 0xCD }, { "Oacute", 0xD3 }, { "Uacute", 0xDA }, { "Ntilde", 0xD1 }, { "Uuml", 0xDC },
    { "agrave", 0xE0 }, { "egrave", 0xE8 }, { "ograve", 0xF2 }, { "ccedil", 0xE7 }, { "Ccedil", 0xC7 }, { "iexcl", 0xA1 }, { "iquest", 0xBF },
    { "laquo", 0xAB }, { "raquo", 0xBB }, { "hellip", 0x2026 }, { "mdash", 0x2014 }, { "ndash", 0x2013 }, { "lsquo", 0x2018 }, { "rsquo", 0x2019 },
    { "ldquo", 0x201C }, { "rdquo", 0x201D }, { "euro", 0x20AC }, { "copy", 0xA9 }, { "reg", 0xAE }, { "deg", 0xB0 }, { "middot", 0xB7 },
    { "bull", 0x2022 }, { "ordf", 0xAA }, { "ordm", 0xBA }, { "pound", 0xA3 }, { "times", 0xD7 },
};
/* &...; en s (s apunta a '&'): pone el caracter y devuelve cuantos bytes ocupaba (0 si no es una entidad) */
static uint32_t entidad(const char *s, const char *e, char *o, uint32_t cap, uint32_t *n)
{
    const char *f = s + 1; uint32_t k = 0;
    while (f + k < e && k < 10 && f[k] != ';' && f[k] != '&' && f[k] != '<' && f[k] != ' ') k++;
    if (f + k >= e || f[k] != ';' || !k) return 0;
    uint32_t cp = 0;
    if (f[0] == '#') {
        int hex = k > 1 && (f[1] == 'x' || f[1] == 'X');
        uint32_t i = hex ? 2 : 1; if (i >= k) return 0;
        for (; i < k; i++) {
            char c = f[i]; uint32_t d;
            if (c >= '0' && c <= '9') d = (uint32_t)(c - '0');
            else if (hex && minus(c) >= 'a' && minus(c) <= 'f') d = (uint32_t)(minus(c) - 'a' + 10);
            else return 0;
            cp = cp * (hex ? 16u : 10u) + d; if (cp > 0x10FFFF) return 0;
        }
    } else {
        int hallada = 0;
        for (uint32_t j = 0; j < sizeof ENT / sizeof ENT[0] && !hallada; j++) {
            const char *a = ENT[j].n; uint32_t z = 0; while (z < k && a[z] && a[z] == f[z]) z++;
            if (z == k && !a[z]) { cp = ENT[j].cp; hallada = 1; }
        }
        if (!hallada) return 0;
    }
    *n = utf8_pon(o, cap, *n, cp);
    return k + 2;
}
/* [a, e) -> o: CDATA desenvuelto, entidades resueltas. Si html, ademas las etiquetas fuera (y <br>/<p> como espacio). */
static uint32_t decodifica(const char *a, const char *e, char *o, uint32_t cap, int html)
{
    uint32_t n = 0;
    if (!cap) return 0;
    while (a < e && n + 1 < cap) {
        if (pre(a, e, "<![CDATA[")) {
            const char *f = busca(a + 9, e, "]]>"); if (!f) f = e;
            n += decodifica(a + 9, f, o + n, cap - n, html);     /* lo de dentro puede traer HTML (y entidades, si es HTML) */
            a = f < e ? f + 3 : e; continue;
        }
        if (*a == '<' && html) {                                 /* etiqueta: fuera (con > dentro de comillas no se rompe) */
            const char *f = a + 1; char q = 0;
            while (f < e && (q || *f != '>')) { if (q) { if (*f == q) q = 0; } else if (*f == '"' || *f == '\'') q = *f; f++; }
            if (n && o[n - 1] != ' ') o[n++] = ' ';
            a = f < e ? f + 1 : e; continue;
        }
        if (*a == '&') { uint32_t k = entidad(a, e, o, cap, &n); if (k) { a += k; continue; } }
        o[n++] = *a++;
    }
    o[n] = 0;
    return n;
}
/* espacios juntados y recortados; corta en cap sin partir un caracter */
static void limpia_txt(char *s, uint32_t cap)
{
    uint32_t n = 0, i = 0; int esp = 1;
    for (; s[i]; i++) {
        unsigned char c = (unsigned char)s[i];
        if (c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == 0x0B || c == 0x0C) { if (!esp) { s[n++] = ' '; esp = 1; } continue; }
        if (c < 32 || c == 127) continue;
        s[n++] = (char)c; esp = 0;
    }
    while (n && s[n - 1] == ' ') n--;
    if (n > cap - 1) { n = cap - 1; while (n && ((unsigned char)s[n] & 0xC0) == 0x80) n--; while (n && s[n - 1] == ' ') n--; }
    s[n] = 0;
}
/* texto de un campo: dos pasadas (RSS suele llevar HTML escapado: &lt;p&gt;...) */
static void campo(const char *a, const char *e, char *o, uint32_t cap, int html)
{
    static char t1[8192], t2[8192];
    if (e - a > 60000) e = a + 60000;
    decodifica(a, e, t1, sizeof t1, 0);
    decodifica(t1, t1 + nlen(t1), t2, sizeof t2, html);
    limpia_txt(t2, sizeof t2);
    uint32_t n = nlen(t2); if (n > cap - 1) { n = cap - 1; while (n && ((unsigned char)t2[n] & 0xC0) == 0x80) n--; }
    for (uint32_t i = 0; i < n; i++) o[i] = t2[i];
    o[n] = 0;
    limpia_txt(o, cap);
}
/* contenido de la primera <etq ...>...</etq> en [a, e); *attr: lo de dentro de la etiqueta de apertura */
static const char *elemento(const char *a, const char *e, const char *etq, const char **fin, const char **attr, const char **attr_fin)
{
    uint32_t k = nlen(etq);
    for (const char *s = a; s && s < e; ) {
        s = busca(s, e, "<"); if (!s) return 0;
        if (pre(s + 1, e, etq) && s + 1 + k < e && (s[1 + k] == '>' || s[1 + k] == ' ' || s[1 + k] == '/' || s[1 + k] == '\t' || s[1 + k] == '\n' || s[1 + k] == '\r')) {
            const char *g = s + 1 + k; char q = 0;
            while (g < e && (q || *g != '>')) { if (q) { if (*g == q) q = 0; } else if (*g == '"' || *g == '\'') q = *g; g++; }
            if (g >= e) return 0;
            if (attr) { *attr = s + 1 + k; *attr_fin = g; }
            if (g[-1] == '/') { *fin = g + 1; return g + 1; }       /* <link href="..."/> */
            const char *c = g + 1, *z = c;
            for (;;) {                                               /* </etq>, saltando CDATA */
                const char *cd = busca(z, e, "<![CDATA["), *ce = busca(z, e, "</");
                if (cd && (!ce || cd < ce)) { const char *f = busca(cd + 9, e, "]]>"); if (!f) { *fin = e; return c; } z = f + 3; continue; }
                if (!ce) { *fin = e; return c; }
                if (pre(ce + 2, e, etq) && ce + 2 + k < e && ce[2 + k] == '>') { *fin = ce; return c; }
                z = ce + 2;
            }
        }
        s++;
    }
    return 0;
}
static void atributo(const char *a, const char *e, const char *nom, char *o, uint32_t cap)
{
    if (cap) o[0] = 0;
    uint32_t k = nlen(nom);
    for (const char *s = a; s && s + k + 1 < e; s++) {
        if ((s == a || s[-1] == ' ' || s[-1] == '\t' || s[-1] == '\n') && pre(s, e, nom) && s[k] == '=') {
            const char *v = s + k + 1; char q = (*v == '"' || *v == '\'') ? *v++ : 0;
            const char *f = v; while (f < e && (q ? *f != q : (*f != ' ' && *f != '>' && *f != '/'))) f++;
            decodifica(v, f, o, cap, 0); limpia_txt(o, cap);
            return;
        }
    }
}
static int url_ok(const char *u) { return pre(u, u + 8, "https://") || pre(u, u + 7, "http://"); }

/* ---------------------------------------------------------------- fechas */
static int64_t dias(int y, int m, int d)
{
    int64_t yy = y - (m <= 2), era = (yy >= 0 ? yy : yy - 399) / 400, yoe = yy - era * 400;
    int64_t doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1, doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + doe - 719468;
}
static int num(const char **p, int max)
{
    int v = 0, k = 0;
    while (**p >= '0' && **p <= '9' && k < max) { v = v * 10 + (**p - '0'); (*p)++; k++; }
    return k ? v : -1;
}
static int zona_min(const char *z)               /* "GMT" "+0100" "-05:00" "Z" "EST"... -> minutos a restar para UTC */
{
    while (*z == ' ') z++;
    if (*z == '+' || *z == '-') {
        int sg = *z++ == '-' ? -1 : 1; const char *q = z;
        int h = num(&q, 2); if (h < 0) return 0;
        if (*q == ':') q++;
        int m = num(&q, 2); if (m < 0) m = 0;
        return sg * (h * 60 + m);
    }
    static const struct { const char *n; int m; } Z[] = { { "EST", -300 }, { "EDT", -240 }, { "CST", -360 }, { "CDT", -300 }, { "MST", -420 },
        { "MDT", -360 }, { "PST", -480 }, { "PDT", -420 }, { "CET", 60 }, { "CEST", 120 }, { "BST", 60 }, { "WET", 0 }, { "WEST", 60 } };
    for (uint32_t i = 0; i < sizeof Z / sizeof Z[0]; i++) { const char *a = Z[i].n, *b = z; while (*a && *a == *b) { a++; b++; } if (!*a && !(*b >= 'A' && *b <= 'Z')) return Z[i].m; }
    return 0;                                     /* GMT, UT, UTC, Z o desconocida */
}
int64_t nt_fecha(const char *s)
{
    if (!s) return 0;
    while (*s == ' ') s++;
    int y, mo, d, h = 0, mi = 0, se = 0;
    const char *p = s;
    if (p[0] >= '0' && p[0] <= '9' && p[1] >= '0' && p[1] <= '9' && p[2] >= '0' && p[2] <= '9' && p[3] >= '0' && p[3] <= '9' && p[4] == '-') {   /* ISO 8601 */
        y = num(&p, 4); p++; mo = num(&p, 2); if (*p != '-') return 0; p++; d = num(&p, 2);
        if (*p == 'T' || *p == ' ') { p++; h = num(&p, 2); if (*p == ':') { p++; mi = num(&p, 2); } if (*p == ':') { p++; se = num(&p, 2); } while (*p == '.' || (*p >= '0' && *p <= '9')) p++; }
    } else {                                                                                                                                 /* RFC 822 */
        while (*p && !(*p >= '0' && *p <= '9')) p++;                     /* "Tue, " */
        d = num(&p, 2); while (*p == ' ') p++;
        static const char *const M = "janfebmaraprmayjunjulaugsepoctnovdec";
        char m3[3] = { minus(p[0]), p[0] ? minus(p[1]) : 0, p[0] && p[1] ? minus(p[2]) : 0 };
        mo = -1; for (int i = 0; i < 12; i++) if (M[i * 3] == m3[0] && M[i * 3 + 1] == m3[1] && M[i * 3 + 2] == m3[2]) mo = i + 1;
        while (*p && *p != ' ') p++;
        while (*p == ' ') p++;
        y = num(&p, 4); if (y >= 0 && y < 100) y += y < 70 ? 2000 : 1900;
        while (*p == ' ') p++;
        h = num(&p, 2); if (*p == ':') { p++; mi = num(&p, 2); } if (*p == ':') { p++; se = num(&p, 2); }
    }
    if (y < 1970 || y > 2200 || mo < 1 || mo > 12 || d < 1 || d > 31 || h < 0 || h > 23 || mi < 0 || mi > 59 || se < 0 || se > 60) return 0;
    int64_t t = (dias(y, mo, d) * 24 + h) * 60 + mi - zona_min(p);
    return t > 0 ? t : 0;
}

/* ---------------------------------------------------------------- canal */
int nt_rss(const char *xml, uint32_t n, struct nt_item *it, int max, const char *fuente_def)
{
    if (!xml || !it || max <= 0) return 0;
    const char *e = xml + n; int k = 0;
    for (uint32_t i = 0; i < n; i++) if (!xml[i]) { e = xml + i; break; }   /* un NUL corta */
    char canal[NT_FTE]; canal[0] = 0;
    {   /* nombre del canal (antes del primer elemento) para la fuente */
        const char *pi = busca(xml, e, "<item"), *pe = busca(xml, e, "<entry"); const char *lim = pi && (!pe || pi < pe) ? pi : pe ? pe : e;
        const char *f, *c = elemento(xml, lim, "title", &f, 0, 0);
        if (c) campo(c, f, canal, sizeof canal, 1);
    }
    const char *s = xml;
    while (s < e && k < max) {
        const char *a = busca(s, e, "<item"), *b = busca(s, e, "<entry");
        const char *ini; int atom;
        if (a && (!b || a < b)) { ini = a; atom = 0; } else if (b) { ini = b; atom = 1; } else break;
        const char *t = ini + (atom ? 6 : 5);
        if (t < e && !(*t == '>' || *t == ' ' || *t == '\n' || *t == '\r' || *t == '\t')) { s = t; continue; }   /* <items>, <entryX> */
        const char *fin = busca(t, e, atom ? "</entry>" : "</item>"), *sig = busca(t, e, atom ? "<entry" : "<item");
        if (!fin || (sig && sig < fin)) fin = sig ? sig : e;
        struct nt_item *x = &it[k];
        x->tit[0] = x->url[0] = x->fuente[0] = x->desc[0] = x->img[0] = 0; x->t = 0;
        const char *f, *c, *at, *af;
        if ((c = elemento(t, fin, "title", &f, 0, 0)) != 0) campo(c, f, x->tit, sizeof x->tit, 1);
        if (!atom) {
            if ((c = elemento(t, fin, "link", &f, &at, &af)) != 0) campo(c, f, x->url, sizeof x->url, 0);
            if (!url_ok(x->url) && (c = elemento(t, fin, "guid", &f, 0, 0)) != 0) campo(c, f, x->url, sizeof x->url, 0);
        } else {                                                   /* <link rel="alternate" href="..."/> (o el primero) */
            const char *z = t;
            while (z < fin && (c = elemento(z, fin, "link", &f, &at, &af)) != 0) {
                char rel[24], href[NT_URL]; atributo(at, af, "rel", rel, sizeof rel); atributo(at, af, "href", href, sizeof href);
                if (url_ok(href) && (!x->url[0] || !rel[0] || (rel[0] == 'a' && rel[1] == 'l'))) { uint32_t q = 0; while (href[q] && q + 1 < sizeof x->url) { x->url[q] = href[q]; q++; } x->url[q] = 0; if (!rel[0] || rel[0] == 'a') break; }
                z = f > z ? f : z + 1;
            }
        }
        if (!url_ok(x->url)) x->url[0] = 0;
        {   /* SOMA_432_NOTICIAS_ENLACE: si el enlace de Google Noticias lleva dentro la direccion del medio, esa */
            static char id[NT_GN_ID], real[NT_URL];
            if (nt_gn_id(x->url, id, sizeof id) && nt_gn_directo(id, real, sizeof real)) { uint32_t q = 0; while (real[q] && q + 1 < sizeof x->url) { x->url[q] = real[q]; q++; } x->url[q] = 0; }
        }
        char fe[64]; fe[0] = 0;
        if ((c = elemento(t, fin, "pubDate", &f, 0, 0)) || (c = elemento(t, fin, "dc:date", &f, 0, 0)) || (c = elemento(t, fin, "published", &f, 0, 0)) || (c = elemento(t, fin, "updated", &f, 0, 0)))
            campo(c, f, fe, sizeof fe, 0);
        x->t = nt_fecha(fe);
        if ((c = elemento(t, fin, "description", &f, 0, 0)) || (c = elemento(t, fin, "summary", &f, 0, 0)) || (c = elemento(t, fin, "content:encoded", &f, 0, 0)) || (c = elemento(t, fin, "content", &f, 0, 0)))
            campo(c, f, x->desc, sizeof x->desc, 1);
        {   /* SOMA_367_NOTICIAS_ORBE: la imagen, si la trae: media:content / media:thumbnail / enclosure de imagen / <img> del resumen */
            if ((c = elemento(t, fin, "media:content", &f, &at, &af)) != 0 || (c = elemento(t, fin, "media:thumbnail", &f, &at, &af)) != 0) {
                char ty[32], me[16]; atributo(at, af, "type", ty, sizeof ty); atributo(at, af, "medium", me, sizeof me);
                if ((!ty[0] && !me[0]) || (ty[0] == 'i' && ty[1] == 'm') || (me[0] == 'i' && me[1] == 'm')) atributo(at, af, "url", x->img, sizeof x->img);
            }
            if (!url_ok(x->img) && (c = elemento(t, fin, "enclosure", &f, &at, &af)) != 0) {
                char ty[32]; atributo(at, af, "type", ty, sizeof ty);
                if (ty[0] == 'i' && ty[1] == 'm') atributo(at, af, "url", x->img, sizeof x->img);
            }
            if (!url_ok(x->img) && ((c = elemento(t, fin, "content:encoded", &f, 0, 0)) || (c = elemento(t, fin, "description", &f, 0, 0)) || (c = elemento(t, fin, "content", &f, 0, 0)))) {
                static char h[4096]; uint32_t L = decodifica(c, f, h, sizeof h, 0); h[L < sizeof h ? L : sizeof h - 1] = 0;
                const char *im = busca(h, h + L, "<img");
                if (im) { const char *sr = busca(im, h + L, "src="); if (sr && sr < h + L - 5) { sr += 4; char q = *sr == '"' || *sr == '\'' ? *sr++ : ' '; uint32_t k2 = 0; while (sr < h + L && *sr != q && *sr != '>' && k2 + 1 < sizeof x->img) x->img[k2++] = *sr++; x->img[k2] = 0; } }
            }
            if (!url_ok(x->img)) x->img[0] = 0;
        }
        if ((c = elemento(t, fin, "source", &f, 0, 0)) || (c = elemento(t, fin, "dc:creator", &f, 0, 0))) campo(c, f, x->fuente, sizeof x->fuente, 1);
        else if (atom && (c = elemento(t, fin, "author", &f, 0, 0)) != 0) { const char *f2, *c2 = elemento(c, f, "name", &f2, 0, 0); if (c2) campo(c2, f2, x->fuente, sizeof x->fuente, 1); }
        {   /* Google Noticias: "Titular - Medio" */
            uint32_t L = nlen(x->tit); int corte = -1;
            for (uint32_t i = 0; i + 3 <= L; i++) if (x->tit[i] == ' ' && x->tit[i + 1] == '-' && x->tit[i + 2] == ' ') corte = (int)i;
            if (corte > 10 && L - (uint32_t)corte - 3 < 50) {
                const char *m = x->tit + corte + 3;
                if (!x->fuente[0]) { uint32_t q = 0; while (m[q] && q + 1 < sizeof x->fuente) { x->fuente[q] = m[q]; q++; } x->fuente[q] = 0; x->tit[corte] = 0; }
                else { uint32_t q = 0; while (m[q] && minus(m[q]) == minus(x->fuente[q])) q++; if (!m[q] && !x->fuente[q]) x->tit[corte] = 0; }
            }
        }
        if (!x->fuente[0]) { const char *fd = fuente_def && *fuente_def ? fuente_def : canal; uint32_t q = 0; while (fd[q] && q + 1 < sizeof x->fuente) { x->fuente[q] = fd[q]; q++; } x->fuente[q] = 0; }
        {   /* un resumen que solo repite el titular no aporta */
            uint32_t q = 0; while (x->tit[q] && minus(x->tit[q]) == minus(x->desc[q])) q++;
            if (!x->tit[q] && (x->desc[q] == 0 || x->desc[q] == ' ')) { uint32_t L = nlen(x->desc); if (L < nlen(x->tit) + 40) x->desc[0] = 0; }
        }
        if (x->tit[0]) k++;
        s = fin > t ? fin : t;
    }
    return k;
}

void nt_sanea(struct nt_item *it, int n)
{
    for (int i = 0; i < n; i++) {
        it[i].tit[NT_TIT - 1] = 0; it[i].url[NT_URL - 1] = 0; it[i].fuente[NT_FTE - 1] = 0; it[i].desc[NT_DESC - 1] = 0; it[i].img[NT_URL - 1] = 0;
        if (it[i].t < 0) it[i].t = 0;
        if (!url_ok(it[i].url)) it[i].url[0] = 0;
        if (!url_ok(it[i].img)) it[i].img[0] = 0;                /* SOMA_367 */
    }
}
static void clave(const char *t, char *o, uint32_t cap)
{
    uint32_t n = 0;
    for (; *t && n + 1 < cap; t++) { char c = minus(*t); if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || ((unsigned char)c >= 0x80)) o[n++] = c; }
    o[n] = 0;
}
static int igual(const char *a, const char *b) { while (*a && *a == *b) { a++; b++; } return *a == *b; }
int nt_limpia(struct nt_item *it, int n)
{
    int m = 0;
    for (int i = 0; i < n; i++) {
        char ki[80]; clave(it[i].tit, ki, sizeof ki);
        if (!ki[0]) continue;
        int rep = 0;
        for (int j = 0; j < m && !rep; j++) { char kj[80]; clave(it[j].tit, kj, sizeof kj); if (igual(ki, kj) || (it[i].url[0] && igual(it[i].url, it[j].url))) rep = 1; }
        if (rep) continue;
        if (m != i) it[m] = it[i];
        m++;
    }
    for (int i = 1; i < m; i++) {                              /* insercion: de mas nuevo a mas viejo, estable */
        struct nt_item x = it[i]; int j = i;
        while (j > 0 && it[j - 1].t < x.t) { it[j] = it[j - 1]; j--; }
        it[j] = x;
    }
    return m;
}
static void pon(char *o, uint32_t cap, uint32_t *p, const char *s) { while (*s && *p + 1 < cap) o[(*p)++] = *s++; if (cap) o[*p < cap ? *p : cap - 1] = 0; }
static void pond(char *o, uint32_t cap, uint32_t *p, int64_t v) { char b[24]; int k = 0; if (v < 0) v = 0; do { b[k++] = (char)('0' + v % 10); v /= 10; } while (v && k < 23); while (k) { char c[2] = { b[--k], 0 }; pon(o, cap, p, c); } }
void nt_hace(int64_t ahora, int64_t t, char *o, uint32_t cap)
{
    uint32_t p = 0; if (cap) o[0] = 0;
    if (!t) return;
    int64_t d = ahora - t;
    if (d < 1) { pon(o, cap, &p, "ahora"); return; }
    if (d < 60) { pon(o, cap, &p, "hace "); pond(o, cap, &p, d); pon(o, cap, &p, " min"); return; }
    if (d < 24 * 60) { pon(o, cap, &p, "hace "); pond(o, cap, &p, d / 60); pon(o, cap, &p, " h"); return; }
    if (d < 48 * 60) { pon(o, cap, &p, "ayer"); return; }
    if (d < 7 * 24 * 60) { pon(o, cap, &p, "hace "); pond(o, cap, &p, d / 1440); pon(o, cap, &p, " dias"); return; }
    int64_t z = t / 1440 + 719468, era = (z >= 0 ? z : z - 146096) / 146097, doe = z - era * 146097;
    int64_t yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365, doy = doe - (365 * yoe + yoe / 4 - yoe / 100), mp = (5 * doy + 2) / 153;
    int dd = (int)(doy - (153 * mp + 2) / 5 + 1), mm = (int)(mp < 10 ? mp + 3 : mp - 9);
    if (dd < 10) pon(o, cap, &p, "0");
    pond(o, cap, &p, dd); pon(o, cap, &p, "/"); if (mm < 10) pon(o, cap, &p, "0"); pond(o, cap, &p, mm);
}

/* ---------------------------------------------------------------- categorias y configuracion */
static const struct { const char *id, *nombre, *tema; } CATS[NTC_N] = {
    { "portada", "Portada", 0 }, { "espana", "Espa\303\261a", "NATION" }, { "local", "Local", 0 }, { "mundo", "Mundo", "WORLD" },
    { "economia", "Econom\303\255a", "BUSINESS" }, { "tecnologia", "Tecnolog\303\255a", "TECHNOLOGY" }, { "ciencia", "Ciencia", "SCIENCE" },
    { "salud", "Salud", "HEALTH" }, { "deportes", "Deportes", "SPORTS" }, { "cultura", "Cultura", "ENTERTAINMENT" },
};
const char *nt_cat_nombre(int c) { return c >= 0 && c < NTC_N ? CATS[c].nombre : ""; }
const char *nt_cat_id(int c) { return c >= 0 && c < NTC_N ? CATS[c].id : ""; }
int nt_cat_busca(const char *s)
{
    char a[32]; uint32_t n = 0;
    if (!s) return -1;
    while (*s == ' ') s++;
    while (*s && *s != ' ' && *s != ',' && *s != '\n' && *s != '\r' && n + 1 < sizeof a) {
        unsigned char c = (unsigned char)*s;
        if (c == 0xC3 && s[1]) { unsigned char d = (unsigned char)s[1] | 0x20; a[n++] = d == 0xA1 ? 'a' : d == 0xA9 ? 'e' : d == 0xAD ? 'i' : d == 0xB3 ? 'o' : d == 0xBA ? 'u' : d == 0xB1 ? 'n' : '?'; s += 2; continue; }
        a[n++] = minus((char)c); s++;
    }
    a[n] = 0;
    if (!n) return -1;
    for (int i = 0; i < NTC_N; i++) { const char *b = CATS[i].id; uint32_t k = 0; while (k < n && a[k] == b[k]) k++; if (k == n && (n >= 4 || !b[k])) return i; }   /* "tecno" vale */
    return -1;
}
uint32_t nt_cat_url(int c, const char *lugar, char *o, uint32_t cap)
{
    uint32_t p = 0; if (cap) o[0] = 0;
    if (c < 0 || c >= NTC_N) return 0;
    if (c == NTC_PORTADA) pon(o, cap, &p, "https://news.google.com/rss?hl=es&gl=ES&ceid=ES:es");
    else if (c == NTC_LOCAL) {
        if (!lugar || !*lugar) return 0;
        pon(o, cap, &p, "https://news.google.com/rss/search?q=");
        static const char HX[] = "0123456789ABCDEF";
        for (const char *s = lugar; *s && p + 4 < cap; s++) {
            unsigned char b = (unsigned char)*s;
            if ((b >= 'a' && b <= 'z') || (b >= 'A' && b <= 'Z') || (b >= '0' && b <= '9') || b == '-' || b == '.' || b == '_') o[p++] = (char)b;
            else if (b == ' ') o[p++] = '+';
            else { o[p++] = '%'; o[p++] = HX[b >> 4]; o[p++] = HX[b & 15]; }
        }
        o[p] = 0;
        pon(o, cap, &p, "+when%3A2d&hl=es&gl=ES&ceid=ES:es");          /* lo de los ultimos dos dias */
    } else {
        pon(o, cap, &p, "https://news.google.com/rss/headlines/section/topic/"); pon(o, cap, &p, CATS[c].tema); pon(o, cap, &p, "?hl=es&gl=ES&ceid=ES:es");
    }
    return p;
}
void nt_conf_defecto(struct nt_conf *c)
{
    c->cats = (1u << NTC_PORTADA) | (1u << NTC_ESPANA) | (1u << NTC_MUNDO) | (1u << NTC_TECNO) | (1u << NTC_CIENCIA) | (1u << NTC_DEPORTES);
    c->lugar[0] = 0; c->nextra = 0;
}
static const char *linea(const char *t, const char *k)            /* valor de "k=" al principio de una linea */
{
    uint32_t n = nlen(k);
    for (const char *s = t; *s; ) {
        if (pre(s, s + n + 1, k) && s[n] == '=') return s + n + 1;
        while (*s && *s != '\n') s++;
        if (*s) s++;
    }
    return 0;
}
void nt_conf_lee(struct nt_conf *c, const char *t)
{
    nt_conf_defecto(c);
    if (!t) return;
    const char *v = linea(t, "categorias");
    if (v) {
        c->cats = 0;
        while (*v && *v != '\n') { int i = nt_cat_busca(v); if (i >= 0) c->cats |= 1u << i; while (*v && *v != ',' && *v != '\n') v++; if (*v == ',') v++; }
    }
    if ((v = linea(t, "lugar")) != 0) { uint32_t n = 0; while (*v && *v != '\n' && *v != '\r' && n + 1 < sizeof c->lugar) c->lugar[n++] = *v++; c->lugar[n] = 0; limpia_txt(c->lugar, sizeof c->lugar); }
    for (const char *s = t; *s && c->nextra < NT_EXTRA; ) {
        if (pre(s, s + 7, "fuente=")) {
            const char *a = s + 7; uint32_t n = 0; char *d = c->extra[c->nextra];
            while (*a && *a != '\n' && *a != '\r' && *a != ' ' && n + 1 < NT_FURL) d[n++] = *a++;   /* SOMA_432: NT_FURL */
            d[n] = 0;
            if (url_ok(d)) c->nextra++;
        }
        while (*s && *s != '\n') s++;
        if (*s) s++;
    }
}
uint32_t nt_conf_escribe(const struct nt_conf *c, char *o, uint32_t cap)
{
    uint32_t p = 0; if (cap) o[0] = 0;
    pon(o, cap, &p, "categorias=");
    int prim = 1;
    for (int i = 0; i < NTC_N; i++) if (c->cats & (1u << i)) { if (!prim) pon(o, cap, &p, ","); pon(o, cap, &p, CATS[i].id); prim = 0; }
    pon(o, cap, &p, "\nlugar="); pon(o, cap, &p, c->lugar); pon(o, cap, &p, "\n");
    for (int i = 0; i < c->nextra && i < NT_EXTRA; i++) { pon(o, cap, &p, "fuente="); pon(o, cap, &p, c->extra[i]); pon(o, cap, &p, "\n"); }
    return p;
}

/* ---------------------------------------------------------------- SOMA_367_NOTICIAS_ORBE: de que noticias habla una peticion */
/* minusculas sin tildes, para buscar palabras */
static void pliega(const char *s, char *o, uint32_t cap)
{
    uint32_t n = 0;
    while (*s && n + 1 < cap) {
        unsigned char c = (unsigned char)*s;
        if (c == 0xC3 && s[1]) { unsigned char d = (unsigned char)s[1] | 0x20; o[n++] = d == 0xA1 ? 'a' : d == 0xA9 ? 'e' : d == 0xAD ? 'i' : d == 0xB3 ? 'o' : d == 0xBA || d == 0xBC ? 'u' : d == 0xB1 ? 'n' : '?'; s += 2; continue; }
        if (c == 0xC2 && s[1]) { o[n++] = ' '; s += 2; continue; }                  /* signos de apertura */
        o[n++] = minus((char)c); s++;
    }
    o[n] = 0;
}
static int tiene(const char *f, const char *w)                     /* w esta en f empezando palabra */
{
    uint32_t wl = 0; while (w[wl]) wl++;
    for (const char *p = f; *p; p++) {
        if (p != f && ((p[-1] >= 'a' && p[-1] <= 'z') || (p[-1] >= '0' && p[-1] <= '9'))) continue;
        uint32_t k = 0; while (k < wl && p[k] == w[k]) k++;
        if (k == wl) return 1;
    }
    return 0;
}
static const char *strstr_n(const char *h, const char *a) { for (; *h; h++) { const char *x = h, *y = a; while (*y && *x == *y) { x++; y++; } if (!*y) return h; } return 0; }
static int tiene_alguno(const char *f, const char *const *l) { for (int i = 0; l[i]; i++) if (tiene(f, l[i])) return 1; return 0; }
static int mayus(const char *s) { unsigned char c = (unsigned char)s[0]; return (c >= 'A' && c <= 'Z') || (c == 0xC3 && s[1] && (unsigned char)s[1] >= 0x80 && (unsigned char)s[1] <= 0x9E); }
int nt_intencion(const char *pet, int *cat, char *lugar, uint32_t lcap)
{
    char f[600]; if (!pet) return 0;
    pliega(pet, f, sizeof f);
    if (lugar && lcap) lugar[0] = 0;
    static const char *const NOT[] = { "noticia", "titulares", "titular de", "actualidad", "ultima hora", "que ha pasado hoy", "que ha pasado en",
                                       "que pasa en el mundo", "que se cuenta", "periodico", "la prensa", "informativo", "telediario", 0 };
    if (!tiene_alguno(f, NOT)) return 0;
    /* lo que no es "dime las noticias": investigar a fondo, guardar, escribir sobre, o un tema concreto ("noticias sobre la vivienda") */
    static const char *const NO[] = { "investiga", "investigacion", "informe", "redacta", "escribe un", "escribe una", "guarda", "sobre la", "sobre el",
                                      "sobre los", "sobre las", "acerca de", "relacionadas con", "relacionada con", "noticia de que", "la noticia de", 0 };
    if (tiene_alguno(f, NO)) return 0;
    static const struct { const char *w; int c; } K[] = {
        { "locales", NTC_LOCAL }, { "local", NTC_LOCAL }, { "de mi ciudad", NTC_LOCAL }, { "de mi pueblo", NTC_LOCAL }, { "de mi zona", NTC_LOCAL },
        { "de mi provincia", NTC_LOCAL }, { "de mi region", NTC_LOCAL }, { "de aqui", NTC_LOCAL }, { "de por aqui", NTC_LOCAL }, { "cercanas", NTC_LOCAL },
        { "espana", NTC_ESPANA }, { "nacional", NTC_ESPANA }, { "nacionales", NTC_ESPANA }, { "espanolas", NTC_ESPANA },
        { "internacional", NTC_MUNDO }, { "internacionales", NTC_MUNDO }, { "del mundo", NTC_MUNDO }, { "mundiales", NTC_MUNDO }, { "mundo", NTC_MUNDO },
        { "economia", NTC_ECONOMIA }, { "economicas", NTC_ECONOMIA }, { "bolsa", NTC_ECONOMIA }, { "negocios", NTC_ECONOMIA }, { "financieras", NTC_ECONOMIA },
        { "tecnologia", NTC_TECNO }, { "tecnologias", NTC_TECNO }, { "tecnologicas", NTC_TECNO }, { "tecnologica", NTC_TECNO }, { "tecno", NTC_TECNO }, { "informatica", NTC_TECNO },
        { "ciencia", NTC_CIENCIA }, { "cientificas", NTC_CIENCIA }, { "salud", NTC_SALUD }, { "sanidad", NTC_SALUD }, { "medicina", NTC_SALUD },
        { "deportes", NTC_DEPORTES }, { "deportivas", NTC_DEPORTES }, { "futbol", NTC_DEPORTES }, { "baloncesto", NTC_DEPORTES }, { "tenis", NTC_DEPORTES },
        { "cultura", NTC_CULTURA }, { "culturales", NTC_CULTURA }, { "cine", NTC_CULTURA }, { "espectaculos", NTC_CULTURA }, { "musica", NTC_CULTURA },
        { "portada", NTC_PORTADA }, { "principales", NTC_PORTADA }, { "mas importantes", NTC_PORTADA }, { 0, 0 } };
    int c = -1;
    for (int i = 0; K[i].w && c < 0; i++) if (tiene(f, K[i].w)) c = K[i].c;
    /* "noticias de Villafranca del Bierzo", "que pasa en Leon": un lugar (con mayuscula en el texto original) */
    if (c < 0 || c == NTC_LOCAL) {
        static const char *const PRE[] = { " de ", " en ", " del ", 0 };
        for (int k = 0; PRE[k] && lugar && lcap && !lugar[0]; k++) {
            for (const char *p = pet; (p = strstr_n(p, PRE[k])) != 0; p++) {
                uint32_t pl = 0; while (PRE[k][pl]) pl++;
                const char *q = p + pl;
                if (!mayus(q)) continue;
                uint32_t n = 0; const char *s = q;
                for (int pal = 0; pal < 5 && *s; ) {                      /* palabras con mayuscula, y "de", "del", "la" entre medias */
                    const char *e = s; while (*e && *e != ' ' && *e != ',' && *e != '.' && *e != '?' && *e != '!' && *e != ';' && *e != ':') e++;
                    int conector = (e - s == 2 && s[0] == 'd' && s[1] == 'e') || (e - s == 3 && s[0] == 'd' && s[1] == 'e' && s[2] == 'l') || (e - s == 2 && s[0] == 'l' && s[1] == 'a');
                    if (!mayus(s) && !conector) break;
                    if (conector && !(*e == ' ' && mayus(e + 1))) break;
                    if (n) { if (n + 1 < lcap) lugar[n++] = ' '; }
                    while (s < e && n + 1 < lcap) lugar[n++] = *s++;
                    pal++;
                    if (*e != ' ') break;
                    s = e + 1;
                }
                lugar[n] = 0;
                /* un lugar que es una categoria ("de Espana") no es un lugar */
                if (lugar[0] && nt_cat_busca(lugar) >= 0 && nt_cat_busca(lugar) != NTC_LOCAL) { int cc = nt_cat_busca(lugar); lugar[0] = 0; if (c < 0) c = cc; break; }
                if (lugar[0]) { c = NTC_LOCAL; break; }
            }
        }
    }
    if (c < 0) c = NTC_PORTADA;
    *cat = c;
    return 1;
}
/* ---------------------------------------------------------------- SOMA_432_NOTICIAS_ENLACE: la direccion real de la noticia */
static int id_car(char c) { return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-' || c == '_'; }
int nt_url_medio(const char *u)
{
    if (!u || !url_ok(u)) return 0;
    const char *h = u + (u[4] == 's' ? 8 : 7);
    if (!id_car(*h) && *h != '[') return 0;                         /* hay que tener servidor */
    for (const unsigned char *q = (const unsigned char *)u; *q; q++) if (*q <= ' ' || *q == 127 || *q == '"' || *q == '<' || *q == '>' || *q == '\\') return 0;
    return 1;
}
static int es_google(const char *u)                                  /* servidor news.google.com (o www.) */
{
    if (!url_ok(u)) return 0;
    const char *h = u + (u[4] == 's' ? 8 : 7);
    if (pre(h, h + 4, "www.")) h += 4;
    if (!pre(h, h + 15, "news.google.com")) return 0;
    return h[15] == '/' || h[15] == 0 || h[15] == ':' || h[15] == '?';
}
int nt_gn_id(const char *url, char *id, uint32_t cap)
{
    if (cap) id[0] = 0;
    if (!url || !cap || !es_google(url)) return 0;
    const char *h = url + (url[4] == 's' ? 8 : 7), *p = h; while (*p && *p != '/' && *p != '?') p++;
    const char *e = p; while (*e && *e != '?' && *e != '#') e++;
    /* .../articles/<id> o .../read/<id> (con /rss delante o sin el) */
    const char *ult = 0, *pen = 0;
    for (const char *q = p; q < e; q++) if (*q == '/') { pen = ult; ult = q; }
    if (!ult || !pen || ult + 1 >= e) return 0;
    uint32_t k = (uint32_t)(ult - pen - 1);
    if (!((k == 8 && pre(pen + 1, ult, "articles")) || (k == 4 && pre(pen + 1, ult, "read")))) return 0;
    uint32_t n = (uint32_t)(e - ult - 1);
    if (n < 8 || n + 1 > cap) return 0;
    for (uint32_t i = 0; i < n; i++) { if (!id_car(ult[1 + i])) { id[0] = 0; return 0; } id[i] = ult[1 + i]; }
    id[n] = 0;
    return 1;
}
static int b64v(char c)
{
    if (c >= 'A' && c <= 'Z') return c - 'A';
    if (c >= 'a' && c <= 'z') return c - 'a' + 26;
    if (c >= '0' && c <= '9') return c - '0' + 52;
    if (c == '-' || c == '+') return 62;
    if (c == '_' || c == '/') return 63;
    return -1;
}
int nt_gn_directo(const char *id, char *o, uint32_t cap)
{
    static unsigned char b[NT_GN_ID];
    uint32_t n = 0, acc = 0; int bits = 0;
    if (cap) o[0] = 0;
    if (!id || cap < 16) return 0;
    for (const char *s = id; *s && *s != '='; s++) {
        int v = b64v(*s); if (v < 0) return 0;
        acc = (acc << 6) | (uint32_t)v; bits += 6;
        if (bits >= 8) { bits -= 8; if (n >= sizeof b) return 0; b[n++] = (unsigned char)(acc >> bits); acc &= (1u << bits) - 1u; }
    }
    /* 08 13 22 <largo en varint> <direccion> [d2 01 <largo> <direccion AMP>] */
    if (n < 5 || b[0] != 0x08 || b[1] != 0x13 || b[2] != 0x22) return 0;
    uint32_t i = 3, L = 0; int sh = 0;
    while (i < n && sh <= 21) { L |= (uint32_t)(b[i] & 0x7F) << sh; sh += 7; if (!(b[i++] & 0x80)) break; }
    if (sh > 28 || L < 11 || i + L > n || L + 1 > cap) return 0;
    for (uint32_t j = 0; j < L; j++) o[j] = (char)b[i + j];
    o[L] = 0;
    if (!nt_url_medio(o) || es_google(o)) { o[0] = 0; return 0; }    /* "AU_yqL..." (id nuevo): no lleva la direccion */
    return 1;
}
uint32_t nt_gn_pagina(const char *id, char *o, uint32_t cap)
{
    uint32_t p = 0; if (cap) o[0] = 0;
    if (!id || !*id) return 0;
    for (const char *s = id; *s; s++) if (!id_car(*s)) return 0;
    pon(o, cap, &p, "https://news.google.com/rss/articles/"); pon(o, cap, &p, id); pon(o, cap, &p, "?hl=es&gl=ES&ceid=ES:es");
    return p + 1 < cap ? p : 0;
}
/* valor de nom="..." en el HTML (la primera vez que sale); solo caracteres de id (o cifras, si cifras) */
static int attr_html(const char *h, const char *e, const char *nom, char *o, uint32_t cap, int cifras)
{
    uint32_t k = nlen(nom);
    for (const char *s = h; (s = busca(s, e, nom)) != 0; s += k) {
        const char *v = s + k; if (v + 2 > e || v[0] != '=' || (v[1] != '"' && v[1] != '\'')) continue;
        char q = v[1]; v += 2; uint32_t n = 0;
        while (v < e && *v != q) { if (n + 1 >= cap || !(cifras ? (*v >= '0' && *v <= '9') : id_car(*v))) { n = 0; break; } o[n++] = *v++; }
        if (v >= e || !n) { o[0] = 0; continue; }
        o[n] = 0; return 1;
    }
    if (cap) o[0] = 0;
    return 0;
}
int nt_gn_firma(const char *html, uint32_t n, char *sg, uint32_t sgcap, char *ts, uint32_t tscap)
{
    if (sgcap) sg[0] = 0;
    if (tscap) ts[0] = 0;
    if (!html || !sgcap || !tscap) return 0;
    const char *e = html + n;
    for (uint32_t i = 0; i < n; i++) if (!html[i]) { e = html + i; break; }
    if (attr_html(html, e, "data-n-a-sg", sg, sgcap, 0) && attr_html(html, e, "data-n-a-ts", ts, tscap, 1)) return 1;
    sg[0] = 0; ts[0] = 0;
    return 0;
}
/* f.req=[[["Fbv4je","[\"garturlreq\",[...],\"<id>\",<ts>,\"<sg>\"]",null,"generic"]]] en x-www-form-urlencoded */
uint32_t nt_gn_peticion(const char *id, const char *ts, const char *sg, char *o, uint32_t cap)
{
    static const char HX[] = "0123456789ABCDEF";
    static const char CTX[] = "[[\"X\",\"X\",[\"X\",\"X\"],null,null,1,1,\"US:en\",null,1,null,null,null,null,null,0,1],\"X\",\"X\",1,[1,1,1],1,1,null,0,0,null,0]";
    uint32_t p = 0; if (cap) o[0] = 0;
    if (!id || !ts || !sg || !*id || !*ts || !*sg) return 0;
    for (const char *s = id; *s; s++) if (!id_car(*s)) return 0;
    for (const char *s = sg; *s; s++) if (!id_car(*s)) return 0;
    for (const char *s = ts; *s; s++) if (*s < '0' || *s > '9') return 0;
    if (nlen(ts) > 15) return 0;
    static char j[2 * NT_GN_ID + 2 * NT_GN_SG + 400];
    uint32_t q = 0;
    pon(j, sizeof j, &q, "[[[\"Fbv4je\",\"[\\\"garturlreq\\\",");
    for (const char *s = CTX; *s; s++) { if (*s == '"') pon(j, sizeof j, &q, "\\\""); else { char c[2] = { *s, 0 }; pon(j, sizeof j, &q, c); } }
    pon(j, sizeof j, &q, ",\\\""); pon(j, sizeof j, &q, id); pon(j, sizeof j, &q, "\\\","); pon(j, sizeof j, &q, ts);
    pon(j, sizeof j, &q, ",\\\""); pon(j, sizeof j, &q, sg); pon(j, sizeof j, &q, "\\\"]\",null,\"generic\"]]]");
    if (q + 1 >= sizeof j) return 0;
    pon(o, cap, &p, "f.req=");
    for (uint32_t i = 0; i < q; i++) {
        unsigned char c = (unsigned char)j[i];
        if (p + 4 >= cap) { o[0] = 0; return 0; }
        if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' || c == '_' || c == '.' || c == '~') o[p++] = (char)c;
        else { o[p++] = '%'; o[p++] = HX[c >> 4]; o[p++] = HX[c & 15]; }
    }
    o[p] = 0;
    return p;
}
static int hexv(char c) { return c >= '0' && c <= '9' ? c - '0' : (minus(c) >= 'a' && minus(c) <= 'f') ? minus(c) - 'a' + 10 : -1; }
/* cadena JSON que empieza en s (tras la comilla) -> o (UTF-8). Devuelve donde acaba (tras la comilla de cierre) o 0. */
static const char *json_cad(const char *s, const char *e, char *o, uint32_t cap, uint32_t *n)
{
    *n = 0;
    while (s < e) {
        char c = *s++;
        if (c == '"') { o[*n] = 0; return s; }
        if ((unsigned char)c < 32) return 0;
        if (c == '\\') {
            if (s >= e) return 0;
            char d = *s++; uint32_t cp;
            switch (d) {
            case '"': case '\\': case '/': cp = (uint32_t)(unsigned char)d; break;
            case 'n': cp = '\n'; break; case 't': cp = '\t'; break; case 'r': cp = '\r'; break; case 'b': cp = 8; break; case 'f': cp = 12; break;
            case 'u': {
                if (e - s < 4) return 0;
                int a = hexv(s[0]), b = hexv(s[1]), cc = hexv(s[2]), dd = hexv(s[3]); if (a < 0 || b < 0 || cc < 0 || dd < 0) return 0;
                cp = (uint32_t)((a << 12) | (b << 8) | (cc << 4) | dd); s += 4;
                if (cp >= 0xD800 && cp <= 0xDBFF && e - s >= 6 && s[0] == '\\' && s[1] == 'u') {
                    int a2 = hexv(s[2]), b2 = hexv(s[3]), c2 = hexv(s[4]), d2 = hexv(s[5]);
                    if (a2 >= 0 && b2 >= 0 && c2 >= 0 && d2 >= 0) { uint32_t lo = (uint32_t)((a2 << 12) | (b2 << 8) | (c2 << 4) | d2); if (lo >= 0xDC00 && lo <= 0xDFFF) { cp = 0x10000 + ((cp - 0xD800) << 10) + (lo - 0xDC00); s += 6; } }
                }
                break; }
            default: return 0;
            }
            uint32_t m = utf8_pon(o, cap, *n, cp); if (m == *n) return 0; *n = m;
            continue;
        }
        if (*n + 2 > cap) return 0;
        o[(*n)++] = c;
    }
    return 0;
}
int nt_gn_respuesta(const char *txt, uint32_t n, char *o, uint32_t cap)
{
    static char in[8192];
    if (cap) o[0] = 0;
    if (!txt || cap < 16) return 0;
    const char *e = txt + n;
    for (uint32_t i = 0; i < n; i++) if (!txt[i]) { e = txt + i; break; }
    /* la respuesta es JSON con la respuesta de Fbv4je dentro como cadena: "[\"garturlres\",\"https://...\",1]" */
    for (const char *s = txt; (s = busca(s, e, "\"[\\\"garturlres\\\"")) != 0; s++) {
        uint32_t k; const char *f = json_cad(s + 1, e, in, sizeof in, &k);
        if (!f) continue;
        const char *a = in, *z = in + k;
        if (!pre(a, z, "[\"garturlres\"")) continue;
        a += 13; while (a < z && (*a == ' ' || *a == ',')) a++;
        if (a >= z || *a != '"') continue;
        uint32_t m; if (!json_cad(a + 1, z, o, cap, &m)) { o[0] = 0; continue; }
        if (nt_url_medio(o) && !es_google(o)) return 1;
        o[0] = 0;
    }
    return 0;
}

/* ---------------------------------------------------------------- SOMA_433_NOTICIAS_IA: buscar con IA */
/* minusculas y sin tildes (UTF-8 de las vocales con tilde, la ene y la u con dieresis); el resto, igual */
/* (y los signos de dos bytes como el de abrir pregunta o las comillas angulares, a espacio). mapa (si no es 0, cap entradas): de
 * cada caracter plegado, donde empieza en s; mapa[n] = donde acaba. */
static uint32_t pliega_m(const char *s, char *o, uint32_t cap, uint32_t *mapa)
{
    uint32_t n = 0;
    if (!cap) return 0;
    const unsigned char *p = (const unsigned char *)s;
    while (*p && n + 1 < cap) {
        unsigned char c = *p; uint32_t ini = (uint32_t)(p - (const unsigned char *)s);
        if (c == 0xC3 && p[1]) {
            unsigned char d = p[1] | 0x20; char r = 0;
            if (d == 0xA1 || d == 0xA0 || d == 0xA4) r = 'a'; else if (d == 0xA9 || d == 0xA8) r = 'e'; else if (d == 0xAD || d == 0xAC || d == 0xAF) r = 'i';
            else if (d == 0xB3 || d == 0xB2 || d == 0xB6) r = 'o'; else if (d == 0xBA || d == 0xB9 || d == 0xBC) r = 'u'; else if (d == 0xB1) r = 'n'; else if (d == 0xA7) r = 'c';
            if (r) { if (mapa) mapa[n] = ini; o[n++] = r; p += 2; continue; }
        }
        if (c == 0xC2 && p[1] >= 0xA0 && p[1] <= 0xBF) { if (mapa) mapa[n] = ini; o[n++] = ' '; p += 2; continue; }
        if (mapa) mapa[n] = ini;
        o[n++] = minus((char)c); p++;
    }
    if (mapa) mapa[n] = (uint32_t)(p - (const unsigned char *)s);
    o[n] = 0;
    return n;
}
static uint32_t plg(const char *s, char *o, uint32_t cap) { return pliega_m(s, o, cap, 0); }   /* (pliega es la de SOMA_367) */
static int es_letra(char c) { return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || (unsigned char)c >= 0x80; }
/* la palabra (o palabras) w esta en t (ya plegado) como palabra entera: posicion o -1 */
static int palabra_en(const char *t, const char *w)
{
    uint32_t k = nlen(w), n = nlen(t);
    for (uint32_t i = 0; i + k <= n; i++)
        if ((i == 0 || !es_letra(t[i - 1])) && pre(t + i, t + n, w) && (i + k == n || !es_letra(t[i + k]))) return (int)i;
    return -1;
}
/* copia una busqueda saneada: sin comillas, <, >, \, ni control; espacios juntados; corta sin partir un caracter */
static void q_limpia(const char *a, const char *e, char *o, uint32_t cap)
{
    uint32_t n = 0; int esp = 1;
    for (; a < e && n + 1 < cap; a++) {
        unsigned char c = (unsigned char)*a;
        if (c < 32 || c == 127 || c == '"' || c == '<' || c == '>' || c == '\\' || c == '`' || c == '*' || c == '#' || c == '[' || c == ']' || c == '{' || c == '}' || c == '|') c = ' ';
        if (c == ' ') { if (!esp) { o[n++] = ' '; esp = 1; } continue; }
        o[n++] = (char)c; esp = 0;
    }
    if (n + 1 >= cap) while (n && ((unsigned char)o[n] & 0xC0) == 0x80) n--;
    while (n && (o[n - 1] == ' ' || o[n - 1] == '.' || o[n - 1] == ',' || o[n - 1] == ';' || o[n - 1] == ':')) n--;
    o[n] = 0;
}
static int plan_tiene(const struct nt_plan *p, const char *q, int en)
{
    char a[NT_PLAN_Q], b[NT_PLAN_Q]; plg(q, a, sizeof a);
    for (int i = 0; i < p->n; i++) { plg(p->q[i], b, sizeof b); if (p->en[i] == en && igual(a, b)) return 1; }
    return 0;
}
static void plan_pon(struct nt_plan *p, const char *q, int en)
{
    if (p->n >= NT_PLAN_MAX || !q[0] || plan_tiene(p, q, en)) return;
    uint32_t i = 0; while (q[i] && i + 1 < NT_PLAN_Q) { p->q[p->n][i] = q[i]; i++; }
    p->q[p->n][i] = 0; p->en[p->n] = (uint8_t)(en ? 1 : 0); p->n++;
}
static int dias_ok(int d) { return d < 1 ? 1 : d > 90 ? 90 : d; }
int nt_busca_plan(const char *txt, struct nt_plan *p)
{
    p->tema[0] = 0; p->dias = 7; p->n = 0;
    if (!txt) return 0;
    const char *s = txt;
    while (*s) {
        const char *e = s; while (*e && *e != '\n') e++;
        const char *a = s;
        while (a < e && (*a == ' ' || *a == '\t' || *a == '-' || *a == '*' || *a == '#' || *a == '>' || (*a >= '0' && *a <= '9' && a + 1 < e && (a[1] == '.' || a[1] == ')')))) {
            if (*a >= '0' && *a <= '9') a++;
            a++;
        }
        const char *dp = a; while (dp < e && *dp != ':') dp++;
        if (dp < e && dp - a <= 8) {
            char k[12]; uint32_t kn = 0; for (const char *q = a; q < dp && kn + 1 < sizeof k; q++) if (*q != '*' && *q != ' ') k[kn++] = minus(*q);
            k[kn] = 0;
            const char *v = dp + 1; while (v < e && (*v == ' ' || *v == '*')) v++;
            char val[NT_PLAN_TEMA]; q_limpia(v, e, val, sizeof val);
            if (pre(k, k + kn + 1, "tema") && !k[4]) { uint32_t i = 0; while (val[i] && i + 1 < sizeof p->tema) { p->tema[i] = val[i]; i++; } p->tema[i] = 0; }
            else if ((pre(k, k + kn + 1, "dias") && !k[4]) || (pre(k, k + kn + 1, "periodo") && !k[7])) {
                int d = 0, h = 0; for (const char *q = val; *q >= '0' && *q <= '9' && d < 1000; q++) { d = d * 10 + (*q - '0'); h = 1; }
                if (h) p->dias = dias_ok(d);
            }
            else if (kn == 2 && (pre(k, k + 3, "es") || pre(k, k + 3, "en"))) { char q[NT_PLAN_Q]; q_limpia(val, val + nlen(val), q, sizeof q); plan_pon(p, q, k[1] == 'n'); }
        }
        s = *e ? e + 1 : e;
    }
    return p->n;
}
void nt_busca_completa(struct nt_plan *p)
{
    if (!p->tema[0] || plan_tiene(p, p->tema, 0)) return;
    if (p->n >= NT_PLAN_MAX) p->n = NT_PLAN_MAX - 1;
    for (int i = p->n; i > 0; i--) { uint32_t k = 0; while ((p->q[i][k] = p->q[i - 1][k]) != 0) k++; p->en[i] = p->en[i - 1]; }
    uint32_t i = 0; while (p->tema[i] && i + 1 < NT_PLAN_Q) { p->q[0][i] = p->tema[i]; i++; }
    p->q[0][i] = 0; p->en[0] = 0; p->n++;
}
void nt_busca_heur(const char *peticion, struct nt_plan *p)
{
    static const char *const MARCAS[] = { "noticias relacionadas con", "noticias relacionados con", "noticias acerca de", "noticias recientes sobre",
        "noticias hay de", "noticias hay sobre", "se sabe de", "se dice de",
        "noticias recientes de", "acerca de", "sobre", "relacionadas con", "relacionado con", "noticias del", "noticias de", "noticia de",
        "ultima hora de", "titulares de", "novedades de", "news about", "news on", 0 };
    static const char *const RELLENO[] = { "el", "la", "los", "las", "lo", "un", "una", "unos", "unas", "hoy", "ayer", "esta", "este", "semana", "mes", "ano",
        "ultima", "ultimas", "ultimo", "ultimos", "hora", "horas", "dia", "dias", "ahora", "mismo", "reciente", "recientes", "recientemente", "actualidad",
        "de", "del", "forma", "por", "favor", "que", "hay", "en", "y", "noticias", "noticia", "titulares", "novedades", 0 };
    static const char *const PEDIR[] = { "quiero", "que", "me", "encuentres", "encuentra", "encuentrame", "busca", "buscame", "buscar", "busques", "dame", "dime",
        "muestrame", "ensename", "traeme", "haz", "hazme", "una", "busqueda", "intensa", "por", "favor", "puedes", "podrias", "informacion", "info", "sobre",
        "acerca", "las", "los", "el", "la", "de", "del", "ultimas", "ultimos", "ultima", "noticias", "noticia", "titulares", "novedades", "recientes", "reciente",
        "hoy", "ayer", "esta", "este", "semana", "mes", "ano", "hora", "horas", "en", "internet", "relacionadas", "relacionados", "con", "forma", "y",
        "hay", "se", "sabe", "dice", "pasa", "esta pasando", 0 };
    char t[600], f[600]; uint32_t n = 0;
    p->tema[0] = 0; p->dias = 7; p->n = 0;
    if (!peticion) return;
    while (*peticion && n + 1 < sizeof t) t[n++] = *peticion++;
    t[n] = 0;
    uint32_t mapa[601];                                           /* se trabaja con el texto plegado; las posiciones, al original */
    pliega_m(t, f, sizeof f, mapa);
    if (palabra_en(f, "hoy") >= 0 || palabra_en(f, "ultima hora") >= 0 || palabra_en(f, "ultimas horas") >= 0 || palabra_en(f, "24 horas") >= 0) p->dias = 1;
    else if (palabra_en(f, "ayer") >= 0) p->dias = 2;
    else if (palabra_en(f, "este mes") >= 0 || palabra_en(f, "ultimo mes") >= 0 || palabra_en(f, "30 dias") >= 0 || palabra_en(f, "mes") >= 0) p->dias = 30;
    else if (palabra_en(f, "este ano") >= 0 || palabra_en(f, "ultimo ano") >= 0 || palabra_en(f, "ultimos meses") >= 0) p->dias = 90;
    /* lo que va detras de la ultima marca, hasta el primer signo */
    int pos = -1, len = 0;
    for (int i = 0; MARCAS[i]; i++) {
        uint32_t k = nlen(MARCAS[i]);
        for (uint32_t z = 0; f[z]; z++) if ((z == 0 || !es_letra(f[z - 1])) && pre(f + z, f + nlen(f), MARCAS[i]) && (!f[z + k] || !es_letra(f[z + k])) && (int)z > pos) { pos = (int)z; len = (int)k; }
    }
    char tema[NT_PLAN_TEMA]; tema[0] = 0;
    if (pos >= 0) {
        uint32_t a = (uint32_t)(pos + len), b = a;
        while (f[b] && f[b] != ',' && f[b] != '.' && f[b] != ';' && f[b] != '?' && f[b] != '!' && f[b] != '(' && f[b] != '\n' && f[b] != ':') b++;
        /* fuera palabras de relleno al principio y al final */
        for (;;) {
            while (a < b && f[a] == ' ') a++;
            uint32_t e = a; while (e < b && es_letra(f[e])) e++;
            int rel = 0; for (int i = 0; RELLENO[i] && e > a; i++) if (nlen(RELLENO[i]) == e - a && pre(f + a, f + e, RELLENO[i])) rel = 1;
            if (!rel || e == a) break;
            a = e;
        }
        for (;;) {
            while (b > a && (f[b - 1] == ' ' || f[b - 1] == '\'' || f[b - 1] == '"')) b--;
            uint32_t e = b; while (e > a && es_letra(f[e - 1])) e--;
            int rel = 0; for (int i = 0; RELLENO[i] && b > e; i++) if (nlen(RELLENO[i]) == b - e && pre(f + e, f + b, RELLENO[i])) rel = 1;
            if (!rel || e == b) break;
            b = e;
        }
        if (b > a) q_limpia(t + mapa[a], t + mapa[b], tema, sizeof tema);
    }
    if (!tema[0]) {                                               /* sin marca: la frase sin las palabras de pedir */
        uint32_t q = 0, z = 0, L = nlen(f);
        while (z < L) {
            while (z < L && !es_letra(f[z])) z++;
            uint32_t e = z; while (e < L && es_letra(f[e])) e++;
            if (e == z) break;
            int fuera = 0; for (int i = 0; PEDIR[i]; i++) if (nlen(PEDIR[i]) == e - z && pre(f + z, f + e, PEDIR[i])) fuera = 1;
            if (!fuera) { if (q && q + 1 < sizeof tema) tema[q++] = ' '; for (uint32_t i = mapa[z]; i < mapa[e] && q + 1 < sizeof tema; i++) tema[q++] = t[i]; }
            z = e;
        }
        tema[q] = 0;
        char c2[NT_PLAN_TEMA]; q_limpia(tema, tema + q, c2, sizeof c2); uint32_t i = 0; while ((tema[i] = c2[i]) != 0) i++;
    }
    { uint32_t i = 0; while (tema[i] && i + 1 < sizeof p->tema) { p->tema[i] = tema[i]; i++; } p->tema[i] = 0; }
    if (p->tema[0]) { plan_pon(p, p->tema, 0); plan_pon(p, p->tema, 1); }
}
uint32_t nt_busca_url(const char *q, int en, int dias, char *o, uint32_t cap)
{
    static const char HX[] = "0123456789ABCDEF";
    uint32_t p = 0; if (cap) o[0] = 0;
    if (!q || !*q) return 0;
    pon(o, cap, &p, "https://news.google.com/rss/search?q=");
    for (const char *s = q; *s; s++) {
        unsigned char b = (unsigned char)*s;
        if (p + 4 >= cap) { if (cap) o[0] = 0; return 0; }
        if ((b >= 'a' && b <= 'z') || (b >= 'A' && b <= 'Z') || (b >= '0' && b <= '9') || b == '-' || b == '.' || b == '_') o[p++] = (char)b;
        else if (b == ' ') o[p++] = '+';
        else { o[p++] = '%'; o[p++] = HX[b >> 4]; o[p++] = HX[b & 15]; }
    }
    o[p] = 0;
    pon(o, cap, &p, "+when%3A"); pond(o, cap, &p, dias_ok(dias)); pon(o, cap, &p, "d");
    pon(o, cap, &p, en ? "&hl=en-US&gl=US&ceid=US:en" : "&hl=es&gl=ES&ceid=ES:es");
    return p + 1 < cap ? p : 0;
}

/* ---- SOMA_493_NOTICIAS_DDG: DuckDuckGo primero; Google Noticias, al final ---- */
static void enc_q(char *o, uint32_t cap, uint32_t *p, const char *q)
{
    static const char HX[] = "0123456789ABCDEF";
    for (const char *s = q; *s && *p + 4 < cap; s++) {
        unsigned char b = (unsigned char)*s;
        if ((b >= 'a' && b <= 'z') || (b >= 'A' && b <= 'Z') || (b >= '0' && b <= '9') || b == '-' || b == '.' || b == '_') o[(*p)++] = (char)b;
        else if (b == ' ') o[(*p)++] = '+';
        else { o[(*p)++] = '%'; o[(*p)++] = HX[b >> 4]; o[(*p)++] = HX[b & 15]; }
    }
    if (cap) o[*p < cap ? *p : cap - 1] = 0;
}
uint32_t nt_ddg_url(const char *q, int en, int dias, char *o, uint32_t cap)
{
    uint32_t p = 0; if (cap) o[0] = 0;
    if (!q || !*q || cap < 128) return 0;
    pon(o, cap, &p, en ? "https://lite.duckduckgo.com/lite/?kl=us-en&q=" : "https://lite.duckduckgo.com/lite/?kl=es-es&q=");
    enc_q(o, cap, &p, q);
    pon(o, cap, &p, en ? "+news" : "+noticias");
    int d = dias_ok(dias);
    pon(o, cap, &p, d <= 1 ? "&df=d" : d <= 7 ? "&df=w" : d <= 31 ? "&df=m" : "&df=y");
    return p + 1 < cap ? p : 0;
}
/* el host de una direccion, sin "www." ni "m." (el nombre del medio cuando el buscador no lo dice) */
static void host_de(const char *u, char *o, uint32_t cap)
{
    uint32_t p = 0; if (cap) o[0] = 0;
    const char *s = u; while (*s && !(s[0] == ':' && s[1] == '/' && s[2] == '/')) s++;
    if (!*s) return;
    s += 3;
    if (s[0] == 'w' && s[1] == 'w' && s[2] == 'w' && s[3] == '.') s += 4;
    else if (s[0] == 'm' && s[1] == '.') s += 2;
    while (*s && *s != '/' && *s != ':' && *s != '?' && *s != '#' && p + 1 < cap) o[p++] = *s++;
    o[p] = 0;
}
int nt_ddg_items(const char *t, struct nt_item *it, int max)
{
    int n = 0;
    for (const char *l = t; l && *l && n < max; ) {
        const char *e = l; while (*e && *e != '\n') e++;
        if (l[0] == '-' && l[1] == ' ') {                          /* "- Titulo: resumen (url)" (bw_ddg_aislado) */
            const char *a = l + 2, *b = e;
            const char *u0 = 0, *u1 = 0;
            if (b > a && b[-1] == ')') {                            /* la direccion, entre los ultimos parentesis */
                const char *q = b - 1; while (q > a && *q != '(') q--;
                if (*q == '(' && q + 8 < b && (q[1] == 'h') && q[2] == 't' && q[3] == 't' && q[4] == 'p') { u0 = q + 1; u1 = b - 1; b = q; while (b > a && b[-1] == ' ') b--; }
            }
            if (u0) {
                struct nt_item *x = &it[n]; x->tit[0] = x->url[0] = x->fuente[0] = x->desc[0] = x->img[0] = 0; x->t = 0;
                uint32_t k = 0; for (const char *c = u0; c < u1 && k + 1 < NT_URL; c++) x->url[k++] = *c; x->url[k] = 0;
                for (uint32_t z = 0; x->url[z]; z++) if (x->url[z] == '&' && x->url[z + 1] == 'a' && x->url[z + 2] == 'm' && x->url[z + 3] == 'p' && x->url[z + 4] == ';') { uint32_t w = z + 1; while (x->url[w + 4]) { x->url[w] = x->url[w + 4]; w++; } x->url[w] = 0; }
                /* "Titulo: entradilla": la entradilla es lo que va tras el primer ": " si parece una frase (40 o mas bytes o acaba en
                 * punto); si no, los dos puntos son del propio titulo ("Ethereum: lo que hay que saber") */
                const char *sep = a; while (sep + 1 < b && !(sep[0] == ':' && sep[1] == ' ')) sep++;
                const char *te = (sep + 1 < b) ? sep : b;
                if (te < b && b - (te + 2) < 40 && b[-1] != '.') te = b;
                (void)decodifica(a, te, x->tit, NT_TIT, 0);             /* las entidades que el buscador deja (&eacute;, &#243;...) */
                if (te < b) (void)decodifica(te + 2, b, x->desc, NT_DESC, 0);
                host_de(x->url, x->fuente, NT_FTE);
                if (x->tit[0] && nt_url_medio(x->url)) n++;
            }
        }
        l = *e ? e + 1 : e;
    }
    return n;
}
/* Canales de medios (sin Google) por categoria: se leen antes que Google Noticias, que queda para completar. 0 al acabar. */
const char *nt_cat_alt(int c, int i)
{
#define EPS "https://feeds.elpais.com/mrss-s/pages/ep/site/elpais.com/section/"
    static const char *const T[NTC_N][3] = {
        [NTC_PORTADA]  = { "https://feeds.elpais.com/mrss-s/pages/ep/site/elpais.com/portada", "https://www.20minutos.es/rss/", "https://www.europapress.es/rss/rss.aspx" },
        [NTC_ESPANA]   = { EPS "espana/portada", "https://www.20minutos.es/rss/", 0 },
        [NTC_LOCAL]    = { 0, 0, 0 },
        [NTC_MUNDO]    = { EPS "internacional/portada", "https://feeds.bbci.co.uk/mundo/rss.xml", 0 },
        [NTC_ECONOMIA] = { EPS "economia/portada", 0, 0 },
        [NTC_TECNO]    = { EPS "tecnologia/portada", "https://www.xataka.com/feedburner.xml", 0 },
        [NTC_CIENCIA]  = { EPS "ciencia/portada", 0, 0 },
        [NTC_SALUD]    = { 0, 0, 0 },
        [NTC_DEPORTES] = { EPS "deportes/portada", "https://e00-marca.uecdn.es/rss/portada.xml", 0 },
        [NTC_CULTURA]  = { EPS "cultura/portada", 0, 0 },
    };
#undef EPS
    if (c < 0 || c >= NTC_N || i < 0 || i >= 3) return 0;
    return T[c][i];
}
