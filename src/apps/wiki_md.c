/* SOMA_438_WIKIPEDIA: un articulo de Wikipedia (HTML de una ZIM de Kiwix) pasado a Markdown para la ventana y a texto para la IA.
 * Corre en el servicio aislado leesvc (ring 3). Titulos, parrafos, listas, negritas, imagenes (como ![pie](zimg:N), con su ruta en
 * la lista de imagenes), pies de figura y tablas en lineas. Fuera: scripts, estilos, cajas de navegacion, notas [1], "editar". */
#include "wiki_md.h"

static int baja(int c) { return c >= 'A' && c <= 'Z' ? c + 32 : c; }
static int igual_ci(const char *a, uint32_t n, const char *b) { uint32_t i = 0; for (; i < n && b[i]; i++) if (baja((unsigned char)a[i]) != b[i]) return 0; return i == n && !b[i]; }
static int esp(char c) { return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\f'; }

struct wout { char *o; uint32_t cap, n; int sp, linea; };       /* sp: hay un espacio pendiente; linea: estamos al principio de linea */
static void put_c(struct wout *w, char c) { if (w->n + 1 < w->cap) w->o[w->n++] = c; }
static void put_s(struct wout *w, const char *s) { while (*s) put_c(w, *s++); }
static void salto(struct wout *w, int dos)                     /* fin de bloque: una o dos lineas */
{
    while (w->n && w->o[w->n - 1] == ' ') w->n--;
    int ya = 0; for (uint32_t i = w->n; i > 0 && w->o[i - 1] == '\n' && ya < 2; i--) ya++;
    if (!w->n) { w->linea = 1; w->sp = 0; return; }
    while (ya < (dos ? 2 : 1)) { put_c(w, '\n'); ya++; }
    w->linea = 1; w->sp = 0;
}
static void texto_c(struct wout *w, unsigned char c)
{
    if (esp((char)c)) { if (!w->linea) w->sp = 1; return; }
    if (w->sp) { put_c(w, ' '); w->sp = 0; }
    if (c == '*' || c == '_' || c == '$' || c == '\\' || c == '`' || c == '|' || c == '[' || c == ']' || (c == '#' && w->linea)) put_c(w, '\\');   /* SOMA_513: [ ] tambien (enlaces) */
    put_c(w, (char)c);
    w->linea = 0;
}
static void utf8(struct wout *w, uint32_t cp)
{
    if (cp == 0xA0) cp = ' ';
    if (cp < 0x80) { texto_c(w, (unsigned char)cp); return; }
    if (w->sp) { put_c(w, ' '); w->sp = 0; }
    if (cp < 0x800) { put_c(w, (char)(0xC0 | (cp >> 6))); put_c(w, (char)(0x80 | (cp & 63))); }
    else if (cp < 0x10000) { put_c(w, (char)(0xE0 | (cp >> 12))); put_c(w, (char)(0x80 | ((cp >> 6) & 63))); put_c(w, (char)(0x80 | (cp & 63))); }
    else if (cp < 0x110000) { put_c(w, (char)(0xF0 | (cp >> 18))); put_c(w, (char)(0x80 | ((cp >> 12) & 63))); put_c(w, (char)(0x80 | ((cp >> 6) & 63))); put_c(w, (char)(0x80 | (cp & 63))); }
    w->linea = 0;
}
/* entidad en s[i..] ('&' incluido); devuelve los bytes consumidos */
static uint32_t entidad(const char *s, uint32_t n, uint32_t *cp)
{
    static const struct { const char *e; uint32_t c; } T[] = { { "amp", '&' }, { "lt", '<' }, { "gt", '>' }, { "quot", '"' }, { "apos", '\'' }, { "nbsp", 0xA0 },
        { "ndash", 0x2013 }, { "mdash", 0x2014 }, { "laquo", 0xAB }, { "raquo", 0xBB }, { "middot", 0xB7 }, { "deg", 0xB0 }, { "times", 0xD7 }, { "minus", 0x2212 },
        { "hellip", 0x2026 }, { "copy", 0xA9 }, { "euro", 0x20AC }, { "shy", 0 }, { "aacute", 0xE1 }, { "eacute", 0xE9 }, { "iacute", 0xED },
        { "oacute", 0xF3 }, { "uacute", 0xFA }, { "ntilde", 0xF1 }, { "uuml", 0xFC }, { "ccedil", 0xE7 }, { "iexcl", 0xA1 }, { "iquest", 0xBF },
        { "ordf", 0xAA }, { "ordm", 0xBA }, { "sup2", 0xB2 }, { "sup3", 0xB3 }, { "lsquo", 0x2018 }, { "rsquo", 0x2019 }, { "ldquo", 0x201C }, { "rdquo", 0x201D } };
    uint32_t j = 1; while (j < n && j < 12 && s[j] != ';' && !esp(s[j]) && s[j] != '&' && s[j] != '<') j++;
    if (j >= n || s[j] != ';') return 0;
    if (s[1] == '#') {
        uint32_t v = 0, k = 2; int hex = k < j && (s[k] == 'x' || s[k] == 'X'); if (hex) k++;
        if (k >= j) return 0;
        for (; k < j; k++) { char c = s[k]; int d = c >= '0' && c <= '9' ? c - '0' : hex && baja(c) >= 'a' && baja(c) <= 'f' ? baja(c) - 'a' + 10 : -1; if (d < 0) return 0; v = v * (hex ? 16u : 10u) + (uint32_t)d; if (v > 0x10FFFF) return 0; }
        *cp = v; return j + 1;
    }
    for (unsigned i = 0; i < sizeof T / sizeof T[0]; i++) if (igual_ci(s + 1, j - 1, T[i].e)) { *cp = T[i].c; return j + 1; }
    return 0;
}
/* valor de un atributo dentro de la etiqueta [a, b) */
static int atributo(const char *a, const char *b, const char *nombre, char *o, uint32_t cap)
{
    uint32_t ln = 0; while (nombre[ln]) ln++;
    for (const char *p = a; p + ln < b; p++) {
        if (!esp(p[-1]) || !igual_ci(p, ln, nombre)) continue;
        const char *q = p + ln; while (q < b && esp(*q)) q++;
        if (q >= b || *q != '=') continue;
        q++; while (q < b && esp(*q)) q++;
        char cierre = (q < b && (*q == '"' || *q == '\'')) ? *q++ : 0;
        uint32_t k = 0;
        while (q < b && (cierre ? *q != cierre : !esp(*q) && *q != '>') && k + 1 < cap) o[k++] = *q++;
        o[k] = 0; return 1;
    }
    if (cap) o[0] = 0;
    return 0;
}
static int clase_tiene(const char *a, const char *b, const char *pal)
{
    char c[200]; if (!atributo(a, b, "class", c, sizeof c)) return 0;
    uint32_t lp = 0; while (pal[lp]) lp++;
    for (char *p = c; *p; p++) {
        if (p != c && !esp(p[-1])) continue;
        uint32_t k = 0; while (k < lp && p[k] == pal[k]) k++;
        if (k == lp && (!p[k] || esp(p[k]))) return 1;
    }
    return 0;
}

/* SOMA_513_WIKI: los enlaces a otros articulos se quedan, como [texto](wiki:href) (href tal cual, con ( ) espacios y corchetes en
 * %XX): la ventana los hace clicables. Fuera los de la propia pagina (#nota), los externos y los que envuelven una imagen. */
static int href_interno(const char *h)
{
    if (!h[0] || h[0] == '#') return 0;
    for (const char *p = h; *p; p++) { if (*p == ':' && p[1] == '/' && p[2] == '/') return 0; if (*p == '?' ) return 0; }
    if (igual_ci(h, 7, "mailto:") || igual_ci(h, 11, "javascript:")) return 0;
    return 1;
}
static void cierra_enlace(struct wout *w, uint32_t ini, const char *href)
{
    while (ini < w->n && w->o[ini] == ' ') ini++;
    if (ini >= w->n || w->n + 8 >= w->cap) return;
    for (uint32_t i = ini; i < w->n; i++) if (w->o[i] == '\n' || (w->o[i] == '!' && i + 1 < w->n && w->o[i + 1] == '[')) return;
    uint32_t l = 0; for (const char *p = href; *p; p++) l += (*p == '(' || *p == ')' || *p == ' ' || *p == '[' || *p == ']' || *p == '<' || *p == '>') ? 3u : 1u;
    if (w->n + 1 + 7 + l + 1 + 1 >= w->cap) return;
    for (uint32_t i = w->n; i > ini; i--) w->o[i] = w->o[i - 1];      /* el [ delante del texto */
    w->o[ini] = '['; w->n++;
    put_s(w, "](wiki:");
    static const char HX[] = "0123456789ABCDEF";
    for (const char *p = href; *p; p++) {
        char c = *p;
        if (c == '(' || c == ')' || c == ' ' || c == '[' || c == ']' || c == '<' || c == '>') { put_c(w, '%'); put_c(w, HX[(unsigned char)c >> 4]); put_c(w, HX[c & 15]); }
        else put_c(w, c);
    }
    put_c(w, ')');
}
uint32_t wmd_convierte(const char *s, uint32_t n, char *out, uint32_t cap, char (*img)[WMD_IMG_RUTA], int *nimg, int maxi, char *titulo, uint32_t tcap)
{
    struct wout w = { out, cap, 0, 0, 1 };
    int en_a = 0; uint32_t a_ini = 0; char a_href[WMD_IMG_RUTA]; a_href[0] = 0;   /* SOMA_513_WIKI: el enlace abierto */
    int ni = 0, salta = 0, en_titulo = 0, tk = 0, en_tabla = 0, celda = 0;
    char salta_tag[16] = { 0 };
    if (titulo && tcap) titulo[0] = 0;
    for (uint32_t i = 0; i < n; ) {
        char c = s[i];
        if (c == '<') {
            if (i + 3 < n && s[i + 1] == '!' && s[i + 2] == '-' && s[i + 3] == '-') {      /* comentario */
                uint32_t j = i + 4; while (j + 2 < n && !(s[j] == '-' && s[j + 1] == '-' && s[j + 2] == '>')) j++;
                i = j + 3; continue;
            }
            uint32_t j = i + 1; char comilla = 0;
            while (j < n && (comilla || s[j] != '>')) { if (comilla) { if (s[j] == comilla) comilla = 0; } else if (s[j] == '"' || s[j] == '\'') comilla = s[j]; j++; }
            if (j >= n) break;
            const char *a = s + i + 1, *b = s + j;                  /* dentro de < > */
            int cierra = *a == '/'; if (cierra) a++;
            const char *nm = a; uint32_t ln = 0; while (nm + ln < b && !esp(nm[ln]) && nm[ln] != '/' && nm[ln] != '>') ln++;
            char tag[12]; uint32_t k = 0; for (; k < ln && k + 1 < sizeof tag; k++) tag[k] = (char)baja((unsigned char)nm[k]);
            tag[k] = 0;
            i = j + 1;
            if (salta) {                                               /* dentro de algo que no se lee: solo se espera su cierre */
                int mismo = 1; for (uint32_t q = 0; q < sizeof salta_tag && (tag[q] || salta_tag[q]); q++) if (tag[q] != salta_tag[q]) { mismo = 0; break; }
                if (mismo) salta += cierra ? -1 : 1;
                continue;
            }
            int es = !cierra;
            /* lo que no se lee entero */
            if (es && (igual_ci(tag, k, "script") || igual_ci(tag, k, "style") || igual_ci(tag, k, "noscript") || igual_ci(tag, k, "template") ||
                       (igual_ci(tag, k, "sup") && clase_tiene(nm, b, "reference")) || clase_tiene(nm, b, "navbox") || clase_tiene(nm, b, "mw-editsection") ||
                       clase_tiene(nm, b, "references") || clase_tiene(nm, b, "reflist") || clase_tiene(nm, b, "noprint") || clase_tiene(nm, b, "metadata") ||
                       clase_tiene(nm, b, "mw-references-wrap") || clase_tiene(nm, b, "hatnote"))) {
                if (b[-1] != '/') { salta = 1; for (uint32_t q = 0; q < sizeof salta_tag; q++) salta_tag[q] = q < sizeof tag ? tag[q] : 0; }
                continue;
            }
            if (igual_ci(tag, k, "title")) { en_titulo = es; continue; }
            if (igual_ci(tag, k, "a")) {                               /* SOMA_513_WIKI */
                if (es) {
                    char h[WMD_IMG_RUTA]; h[0] = 0; atributo(nm, b, "href", h, sizeof h);
                    en_a = href_interno(h);
                    if (en_a) { uint32_t q = 0; while (h[q] && q + 1 < sizeof a_href) { a_href[q] = h[q]; q++; } a_href[q] = 0; if (w.sp) { put_c(&w, ' '); w.sp = 0; } a_ini = w.n; }
                } else if (en_a) { en_a = 0; cierra_enlace(&w, a_ini, a_href); }
                continue;
            }
            if (tag[0] == 'h' && tag[1] >= '1' && tag[1] <= '6' && !tag[2]) {
                salto(&w, 1);
                if (es) { int nv = tag[1] - '0'; if (nv > 4) nv = 4; for (int q = 0; q < nv; q++) put_c(&w, '#'); put_c(&w, ' '); w.linea = 0; w.sp = 0; }
                continue;
            }
            if (igual_ci(tag, k, "p") || igual_ci(tag, k, "div") || igual_ci(tag, k, "section") || igual_ci(tag, k, "blockquote") || igual_ci(tag, k, "dl")) { salto(&w, 1); continue; }
            if (igual_ci(tag, k, "br")) { salto(&w, 0); continue; }
            if (igual_ci(tag, k, "ul") || igual_ci(tag, k, "ol")) { salto(&w, 1); continue; }
            if (igual_ci(tag, k, "li") || igual_ci(tag, k, "dd") || igual_ci(tag, k, "dt")) { salto(&w, 0); if (es) { put_s(&w, "- "); w.linea = 0; } continue; }
            if (igual_ci(tag, k, "b") || igual_ci(tag, k, "strong")) { if (w.sp && es) { put_c(&w, ' '); w.sp = 0; } put_s(&w, "**"); w.linea = 0; continue; }
            if (igual_ci(tag, k, "table")) { salto(&w, 1); en_tabla = es; continue; }
            if (igual_ci(tag, k, "tr")) { salto(&w, 0); celda = 0; continue; }
            if (igual_ci(tag, k, "td") || igual_ci(tag, k, "th")) { if (es && en_tabla) { if (celda++) put_s(&w, " \302\267 "); w.sp = 0; } continue; }
            if (igual_ci(tag, k, "figcaption")) { if (es) { salto(&w, 0); put_c(&w, '*'); w.linea = 0; } else { put_c(&w, '*'); salto(&w, 1); } continue; }
            if (es && igual_ci(tag, k, "img")) {
                char src[WMD_IMG_RUTA], alt[160], an[16], al[16];
                atributo(nm, b, "src", src, sizeof src); atributo(nm, b, "alt", alt, sizeof alt);
                atributo(nm, b, "width", an, sizeof an); atributo(nm, b, "height", al, sizeof al);
                int wi = 0, hi = 0; for (char *q = an; *q >= '0' && *q <= '9'; q++) wi = wi * 10 + (*q - '0');
                for (char *q = al; *q >= '0' && *q <= '9'; q++) hi = hi * 10 + (*q - '0');
                if (!src[0] || (wi && wi < 40) || (hi && hi < 40) || ni >= maxi) continue;    /* iconos y banderitas fuera */
                for (int q = 0; q < WMD_IMG_RUTA; q++) img[ni][q] = src[q];
                salto(&w, 1); put_s(&w, "![");
                for (char *q = alt; *q; q++) if (*q != ']' && *q != '[' && *q != '\n') put_c(&w, *q);
                put_s(&w, "](zimg:"); { char d[8]; int dk = 0, v = ni; do { d[dk++] = (char)('0' + v % 10); v /= 10; } while (v); while (dk) put_c(&w, d[--dk]); }
                if (wi > 0 && hi > 0 && wi <= 4000 && hi <= 4000) {   /* SOMA_515_FLUIDEZ: su tamano (el hueco no cambia al llegar la imagen) */
                    char d[16]; int dk; put_c(&w, '@');
                    dk = 0; { int v = wi; do { d[dk++] = (char)('0' + v % 10); v /= 10; } while (v); } while (dk) put_c(&w, d[--dk]);
                    put_c(&w, 'x');
                    dk = 0; { int v = hi; do { d[dk++] = (char)('0' + v % 10); v /= 10; } while (v); } while (dk) put_c(&w, d[--dk]);
                }
                put_c(&w, ')'); ni++; salto(&w, 1);
                continue;
            }
            continue;                                                  /* el resto de etiquetas no cambian nada */
        }
        if (salta) { i++; continue; }
        if (en_titulo) {
            if (titulo && tk + 1 < (int)tcap) titulo[tk++] = c;
            if (titulo) titulo[tk] = 0;
            i++; continue;
        }
        if (c == '&') { uint32_t cp; uint32_t k = entidad(s + i, n - i, &cp); if (k) { if (cp) utf8(&w, cp); i += k; continue; } }
        texto_c(&w, (unsigned char)c);
        i++;
    }
    while (w.n && (w.o[w.n - 1] == '\n' || w.o[w.n - 1] == ' ')) w.n--;
    if (cap) w.o[w.n < cap ? w.n : cap - 1] = 0;
    if (nimg) *nimg = ni;
    return w.n;
}

/* ---------------------------------------------------------------- el listado de download.kiwix.org/zim/wikipedia/ */
static int pre(const char *s, const char *p) { while (*p) if (*s++ != *p++) return 0; return 1; }
int wmd_kiwix(const char *s, uint32_t n, struct wmd_var *v, int max)
{
    static const char *const VAR[3] = { "mini", "nopic", "maxi" };
    int nv = 0;
    for (int k = 0; k < 3 && k < max; k++) { v[k].nombre[0] = 0; v[k].fecha[0] = 0; v[k].tam[0] = 0; v[k].variante = k; }
    if (max < 3) return 0;
    static const char P[] = "wikipedia_es_all_";
    for (uint32_t i = 0; i + 40 < n; i++) {
        if (s[i] != 'w' || !pre(s + i, P)) continue;
        if (i > 0 && s[i - 1] != '"' && s[i - 1] != '/' && s[i - 1] != '>') continue;
        const char *q = s + i + sizeof P - 1;
        int k = -1; for (int t = 0; t < 3; t++) { uint32_t l = 0; while (VAR[t][l]) l++; if (pre(q, VAR[t]) && q[l] == '_') { k = t; q += l + 1; break; } }
        if (k < 0) continue;
        /* AAAA-MM.zim */
        int ok = 1; for (int t = 0; t < 7; t++) { char c = q[t]; if (t == 4 ? c != '-' : !(c >= '0' && c <= '9')) ok = 0; }
        if (!ok || !pre(q + 7, ".zim") || (q[11] != '"' && q[11] != '<')) continue;
        char f[8]; for (int t = 0; t < 7; t++) f[t] = q[t];
        f[7] = 0;
        int mejor = 0; for (int t = 0; t < 7; t++) { if (f[t] != v[k].fecha[t]) { mejor = (unsigned char)f[t] > (unsigned char)v[k].fecha[t]; break; } }
        if (!v[k].fecha[0]) mejor = 1;
        /* tamano: lo primero que parece un numero con K/M/G (o bytes) despues del enlace, en la misma linea */
        char tam[16]; tam[0] = 0;
        const char *z = q + 11; int saltos = 0;
        for (; z < s + n && *z != '\n' && saltos < 400; z++, saltos++) {
            if (*z == '<') { while (z < s + n && *z != '>') z++; continue; }
            if (*z >= '0' && *z <= '9' && (z[-1] == ' ' || z[-1] == '>' || z[-1] == '\t')) {
                const char *e = z; while (e < s + n && ((*e >= '0' && *e <= '9') || *e == '.')) e++;
                int fecha = e < s + n && (*e == '-' || *e == ':');
                if (fecha) { z = e; continue; }
                uint32_t t = 0; while (z < e && t + 2 < sizeof tam) tam[t++] = *z++;
                if (e < s + n && (*e == 'K' || *e == 'M' || *e == 'G' || *e == 'T')) tam[t++] = *e;
                tam[t] = 0; break;
            }
        }
        if (!mejor) continue;
        uint32_t t = 0; const char *a = s + i; while (a < q + 11 && t + 1 < sizeof v[k].nombre) v[k].nombre[t++] = *a++;
        v[k].nombre[t] = 0;
        for (int u = 0; u < 8; u++) v[k].fecha[u] = f[u];
        for (int u = 0; u < 16; u++) v[k].tam[u] = tam[u];
    }
    for (int k = 0; k < 3; k++) if (v[k].nombre[0]) nv++;
    return nv;
}
