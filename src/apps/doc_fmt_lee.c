/* SOMA_368_DOCUMENTOS: leer DOCX, ODT, Markdown y texto. En x86_64 esto corre SOLO en mimesvc (ring 3, aislado): el archivo
 * viene de fuera y no se fia de nada. Ver doc_fmt.h */
#include "doc_fmt.h"
#include "hoja_fmt.h"
#include "hoja_core.h"

static uint32_t sl(const char *s) { uint32_t n = 0; while (s && s[n]) n++; return n; }
static void zero(void *p, uint32_t n) { uint8_t *q = (uint8_t *)p; while (n--) *q++ = 0; }
static char baja(char c) { return c >= 'A' && c <= 'Z' ? (char)(c + 32) : c; }
static int igual(const char *a, const char *b) { while (*a && *a == *b) { a++; b++; } return *a == *b; }
static int contiene(const char *s, const char *w) { uint32_t n = sl(w); for (; *s; s++) { uint32_t i = 0; while (i < n && s[i] && baja(s[i]) == w[i]) i++; if (i == n) return 1; } return 0; }
static int num(const char *v) { int a = 0; for (; *v >= '0' && *v <= '9' && a < 100000; v++) a = a * 10 + (*v - '0'); return a; }
static void cpy(char *d, uint32_t cap, const char *s) { uint32_t i = 0; if (!cap) return; while (s[i] && i + 1 < cap) { d[i] = s[i]; i++; } d[i] = 0; }

/* parrafo nuevo al final */
static int nuevo_par(struct dc_doc *d, int estilo, int alin)
{
    if (d->np >= DC_MAXP) return -1;
    struct dc_pos x = dc_fin(d);
    struct dc_pos y = dc_inserta(d, x, "\n", 1, 0);
    if (y.p == x.p) return -1;
    d->p[y.p].estilo = (uint8_t)estilo; d->p[y.p].alin = (uint8_t)alin;
    return 0;
}
static void pon_txt(struct dc_doc *d, const char *s, uint32_t n, uint8_t f)
{
    struct dc_pos x = dc_fin(d);
    for (uint32_t i = 0; i < n; ) {                              /* sin saltos: un salto de linea dentro del parrafo es un espacio */
        uint32_t j = i; while (j < n && s[j] != '\n' && s[j] != '\r') j++;
        x = dc_inserta(d, x, s + i, j - i, f);
        if (j < n) { x = dc_inserta(d, x, " ", 1, f); j++; }
        i = j;
    }
}

/* ---------------------------------------------------------------- DOCX */
struct numdef { int id, abs; };
static int on_val(const struct xr *x)                             /* <w:b/> = si; <w:b w:val="0|false|none"/> = no */
{
    char v[16]; if (!xr_attr(x, "val", v, sizeof v)) return 1;
    return !(igual(v, "0") || igual(v, "false") || igual(v, "off") || igual(v, "none"));
}
static int docx_estilo(const char *v)
{
    if (contiene(v, "heading") || contiene(v, "titulo") || contiene(v, "t\303\255tulo") || contiene(v, "ttulo")) {
        for (const char *z = v; *z; z++) { if (*z == '1') return DCE_T1; if (*z == '2') return DCE_T2; if (*z >= '3' && *z <= '9') return DCE_T3; }
        return DCE_T1;
    }
    if (igual(v, "Title")) return DCE_T1;
    if (igual(v, "Subtitle")) return DCE_T2;
    if (contiene(v, "quot") || contiene(v, "cita")) return DCE_CITA;
    if (contiene(v, "list bullet") || contiene(v, "listbullet")) return DCE_VINETA;
    if (contiene(v, "list number") || contiene(v, "listnumber")) return DCE_NUMERADA;
    return -1;
}
/* word/styles.xml: estilo de parrafo -> estilo de SOMA y numeracion (las listas de Word suelen ir en el estilo, no en el parrafo) */
#define DST_MAX 512
struct dst { char id[48], padre[48]; int8_t estilo; int num; };
static uint32_t docx_estilos(struct dst *e, const char *s, uint32_t n)
{
    struct xr x; zero(&x, sizeof x); x.s = s; x.n = n;
    uint32_t k = 0; struct dst *cur = 0; char v[64];
    while (xr_sig(&x)) {
        if (igual(x.tag, "style")) {
            cur = 0;
            if (x.cierra || x.vacia || k >= DST_MAX) continue;
            if (!xr_attr(&x, "type", v, sizeof v) || !igual(v, "paragraph") || !xr_attr(&x, "styleId", v, sizeof v)) continue;
            cur = &e[k++]; zero(cur, sizeof *cur); cpy(cur->id, sizeof cur->id, v); cur->estilo = (int8_t)docx_estilo(v); cur->num = -1;
            continue;
        }
        if (!cur || x.cierra) continue;
        if (igual(x.tag, "name") && xr_attr(&x, "val", v, sizeof v)) { int q = docx_estilo(v); if (q >= 0) cur->estilo = (int8_t)q; }
        else if (igual(x.tag, "basedOn") && xr_attr(&x, "val", v, sizeof v)) cpy(cur->padre, sizeof cur->padre, v);
        else if (igual(x.tag, "numId") && xr_attr(&x, "val", v, sizeof v)) cur->num = num(v);
        else if (igual(x.tag, "outlineLvl") && xr_attr(&x, "val", v, sizeof v) && cur->estilo < 0) cur->estilo = (int8_t)(v[0] == '0' ? DCE_T1 : v[0] == '1' ? DCE_T2 : DCE_T3);
    }
    return k;
}
static void docx_resuelve(const struct dst *e, uint32_t ne, const char *id, int *estilo, int *numid)
{
    for (int prof = 0; prof < 16 && id && id[0]; prof++) {
        const struct dst *q = 0; for (uint32_t i = 0; i < ne; i++) if (igual(e[i].id, id)) { q = &e[i]; break; }
        if (!q) return;
        if (*estilo < 0 && q->estilo >= 0) *estilo = q->estilo;
        if (*numid < 0 && q->num >= 0) *numid = q->num;
        id = q->padre;
    }
}
static int lee_docx(struct dc_doc *d, const uint8_t *s, uint32_t n, char *err, uint32_t cap)
{
    uint32_t len = 0; uint8_t *xml = zr_lee(s, n, "word/document.xml", &len);
    if (!xml) { cpy(err, cap, "No es un DOCX (falta word/document.xml) o est\303\241 cifrado."); return -1; }
    /* numeracion: numId -> si es de viñetas */
    enum { NMAX = 256 };
    struct numdef *nd = (struct numdef *)hj_alloc(NMAX * (uint32_t)sizeof *nd); uint32_t nn = 0;
    int abs_bullet[NMAX]; for (int i = 0; i < NMAX; i++) abs_bullet[i] = -1;
    uint32_t nlen = 0; uint8_t *numx = zr_lee(s, n, "word/numbering.xml", &nlen);
    if (numx && nd) {
        struct xr x; zero(&x, sizeof x); x.s = (const char *)numx; x.n = nlen;
        int abs = -1, nid = -1, lvl = -1; char v[32];
        while (xr_sig(&x)) {
            if (!x.cierra && igual(x.tag, "abstractNum")) { abs = xr_attr(&x, "abstractNumId", v, sizeof v) ? num(v) : -1; }
            else if (!x.cierra && igual(x.tag, "lvl")) { lvl = xr_attr(&x, "ilvl", v, sizeof v) ? num(v) : 0; }
            else if (!x.cierra && igual(x.tag, "numFmt") && abs >= 0 && abs < NMAX && lvl == 0 && xr_attr(&x, "val", v, sizeof v)) abs_bullet[abs] = igual(v, "bullet") || igual(v, "none");
            else if (!x.cierra && igual(x.tag, "num")) { nid = xr_attr(&x, "numId", v, sizeof v) ? num(v) : -1; }
            else if (!x.cierra && igual(x.tag, "abstractNumId") && nid >= 0 && nn < NMAX && xr_attr(&x, "val", v, sizeof v)) { nd[nn].id = nid; nd[nn].abs = num(v); nn++; }
            else if (x.cierra && igual(x.tag, "abstractNum")) abs = -1;
        }
    }
    if (numx) hj_free(numx);
    struct dst *de = (struct dst *)hj_alloc(DST_MAX * (uint32_t)sizeof *de); uint32_t nde = 0;
    uint32_t dlen = 0; uint8_t *dsx = zr_lee(s, n, "word/styles.xml", &dlen);
    if (dsx && de) nde = docx_estilos(de, (const char *)dsx, dlen);
    if (dsx) hj_free(dsx);
    struct xr x; zero(&x, sizeof x); x.s = (const char *)xml; x.n = len;
    int en_p = 0, en_ppr = 0, en_rpr = 0, salta = 0; uint8_t f = 0; int estilo = DCE_NORMAL, alin = DCA_IZQ, hay_num = 0, num_id = 0;
    char v[64], pst[64];
    char *t = (char *)hj_alloc(DC_MAXN + 1);
    if (!t) { hj_free(xml); if (nd) hj_free(nd); if (de) hj_free(de); cpy(err, cap, "Sin memoria."); return -2; }
    int primero = 1;
    while (xr_sig(&x)) {
        const char *g = x.tag;
        if (salta) { if (igual(g, "txbxContent") || igual(g, "Fallback") || igual(g, "drawing") || igual(g, "pict")) salta += x.cierra ? -1 : (x.vacia ? 0 : 1); continue; }
        if (!x.cierra && !x.vacia && (igual(g, "txbxContent") || igual(g, "Fallback") || igual(g, "drawing") || igual(g, "pict"))) { salta = 1; continue; }   /* cuadros de texto y dibujos: fuera */
        if (igual(g, "p") && !x.cierra) {
            en_p = 1; estilo = DCE_NORMAL; alin = DCA_IZQ; hay_num = 0; num_id = 0; pst[0] = 0;
            if (primero) primero = 0; else if (nuevo_par(d, DCE_NORMAL, DCA_IZQ)) break;
            if (x.vacia) en_p = 0;
            continue;
        }
        if (!en_p) continue;
        if (igual(g, "p") && x.cierra) {
            if (pst[0] && de) {                                    /* lo que no dice el parrafo lo dice su estilo */
                int es = -1, ni = -1; docx_resuelve(de, nde, pst, &es, &ni);
                if (estilo == DCE_NORMAL && es >= 0) estilo = es;
                if (!hay_num && ni >= 0) { hay_num = 1; num_id = ni; }
            }
            if ((estilo == DCE_VINETA || estilo == DCE_NUMERADA) && hay_num && num_id == 0) estilo = DCE_NORMAL;
            int e = estilo;
            if (hay_num && (estilo == DCE_NORMAL || estilo == DCE_VINETA || estilo == DCE_NUMERADA) && num_id) { e = estilo == DCE_NUMERADA ? DCE_NUMERADA : DCE_VINETA; for (uint32_t k = 0; k < nn; k++) if (nd[k].id == num_id) { e = nd[k].abs >= 0 && nd[k].abs < NMAX && abs_bullet[nd[k].abs] == 0 ? DCE_NUMERADA : DCE_VINETA; break; } if (num_id == 0) e = estilo; }
            d->p[d->np - 1].estilo = (uint8_t)e; d->p[d->np - 1].alin = (uint8_t)alin;
            en_p = 0; continue;
        }
        if (igual(g, "pPr")) { en_ppr = !x.cierra && !x.vacia; continue; }
        if (en_ppr) {
            if (igual(g, "rPr")) continue;
            if (!x.cierra && igual(g, "pStyle") && xr_attr(&x, "val", v, sizeof v)) { cpy(pst, sizeof pst, v); int e = docx_estilo(v); if (e >= 0) estilo = e; }
            else if (!x.cierra && igual(g, "jc") && xr_attr(&x, "val", v, sizeof v)) alin = igual(v, "center") ? DCA_CENTRO : (igual(v, "right") || igual(v, "end")) ? DCA_DER : (igual(v, "both") || igual(v, "distribute")) ? DCA_JUST : DCA_IZQ;
            else if (!x.cierra && igual(g, "numId") && xr_attr(&x, "val", v, sizeof v)) { hay_num = 1; num_id = num(v); }
            else if (!x.cierra && igual(g, "outlineLvl") && xr_attr(&x, "val", v, sizeof v)) estilo = v[0] == '0' ? DCE_T1 : v[0] == '1' ? DCE_T2 : DCE_T3;
            continue;
        }
        if (igual(g, "r") && !x.cierra) { f = 0; continue; }
        if (igual(g, "rPr")) { en_rpr = !x.cierra && !x.vacia; continue; }
        if (en_rpr) {
            if (x.cierra) continue;
            if (igual(g, "b")) { if (on_val(&x)) f |= DCF_B; else f &= (uint8_t)~DCF_B; }
            else if (igual(g, "i")) { if (on_val(&x)) f |= DCF_I; else f &= (uint8_t)~DCF_I; }
            else if (igual(g, "u")) { if (on_val(&x)) f |= DCF_U; else f &= (uint8_t)~DCF_U; }
            else if (igual(g, "strike") || igual(g, "dstrike")) { if (on_val(&x)) f |= DCF_S; else f &= (uint8_t)~DCF_S; }
            continue;
        }
        if (x.cierra) continue;
        if (igual(g, "t") && !x.vacia) { uint32_t k = xr_texto(&x, "t", t, DC_MAXN); pon_txt(d, t, k, f); }
        else if (igual(g, "tab")) pon_txt(d, "\t", 1, f);
        else if (igual(g, "br") || igual(g, "cr")) pon_txt(d, " ", 1, f);
        else if (igual(g, "noBreakHyphen")) pon_txt(d, "-", 1, f);
        else if (igual(g, "sym")) pon_txt(d, "?", 1, f);
    }
    hj_free(t); hj_free(xml); if (nd) hj_free(nd); if (de) hj_free(de);
    return 0;
}

/* ---------------------------------------------------------------- ODT */
#define OST_MAX 1024
struct ost { char nom[48]; char padre[48]; uint8_t f, alin, lista, comun; int8_t estilo; };   /* comun: de styles.xml */   /* lista: 1 viñetas, 2 numerada */
struct odt { struct ost *e; uint32_t n; };
static struct ost *ost_busca(struct odt *o, const char *nom) { for (uint32_t i = 0; i < o->n; i++) if (igual(o->e[i].nom, nom)) return &o->e[i]; return 0; }
static int odt_estilo_nombre(const char *v)
{
    if (contiene(v, "heading_20_1") || igual(v, "Heading 1") || igual(v, "Title")) return DCE_T1;
    if (contiene(v, "heading_20_2") || igual(v, "Heading 2") || igual(v, "Subtitle")) return DCE_T2;
    if (contiene(v, "heading_20_") || contiene(v, "heading ")) return DCE_T3;
    if (contiene(v, "quotations") || contiene(v, "quote") || contiene(v, "cita")) return DCE_CITA;
    return -1;
}
/* los estilos de styles.xml y content.xml (automaticos): nombre -> formato, alineacion, padre, tipo de lista */
static void odt_estilos(struct odt *o, const char *s, uint32_t n, int comun)
{
    struct xr x; zero(&x, sizeof x); x.s = s; x.n = n;
    struct ost *cur = 0; char v[64];
    while (xr_sig(&x)) {
        if (x.cierra) { if (igual(x.tag, "style") || igual(x.tag, "list-style")) cur = 0; continue; }
        if (igual(x.tag, "style") || igual(x.tag, "list-style")) {
            cur = 0;
            if (o->n < OST_MAX && xr_attr(&x, "name", v, sizeof v)) {
                cur = &o->e[o->n++]; zero(cur, sizeof *cur); cpy(cur->nom, sizeof cur->nom, v); cur->estilo = -1; cur->comun = (uint8_t)comun;
                if (xr_attr(&x, "parent-style-name", v, sizeof v)) cpy(cur->padre, sizeof cur->padre, v);
                if (xr_attr(&x, "display-name", v, sizeof v) && odt_estilo_nombre(v) >= 0) cur->estilo = (int8_t)odt_estilo_nombre(v);
                if (cur->estilo < 0 && odt_estilo_nombre(cur->nom) >= 0) cur->estilo = (int8_t)odt_estilo_nombre(cur->nom);
                if (xr_attr(&x, "default-outline-level", v, sizeof v)) cur->estilo = (int8_t)(v[0] == '1' ? DCE_T1 : v[0] == '2' ? DCE_T2 : DCE_T3);
                if (x.vacia) cur = 0;
            }
            continue;
        }
        if (!cur) continue;
        if (igual(x.tag, "text-properties")) {
            if (xr_attr(&x, "font-weight", v, sizeof v)) { if (igual(v, "bold") || (v[0] >= '6' && v[0] <= '9')) cur->f |= DCF_B; }
            if (xr_attr(&x, "font-style", v, sizeof v) && (igual(v, "italic") || igual(v, "oblique"))) cur->f |= DCF_I;
            if (xr_attr(&x, "text-underline-style", v, sizeof v) && !igual(v, "none")) cur->f |= DCF_U;
            if (xr_attr(&x, "text-line-through-style", v, sizeof v) && !igual(v, "none")) cur->f |= DCF_S;
        } else if (igual(x.tag, "paragraph-properties")) {
            if (xr_attr(&x, "text-align", v, sizeof v)) cur->alin = (uint8_t)(igual(v, "center") ? DCA_CENTRO : (igual(v, "end") || igual(v, "right")) ? DCA_DER : igual(v, "justify") ? DCA_JUST : DCA_IZQ);
        } else if (igual(x.tag, "list-level-style-bullet")) { if (xr_attr(&x, "level", v, sizeof v) && igual(v, "1")) cur->lista = 1; }
        else if (igual(x.tag, "list-level-style-number")) { if (xr_attr(&x, "level", v, sizeof v) && igual(v, "1")) { cur->lista = 2; if (xr_attr(&x, "num-format", v, sizeof v) && !v[0]) cur->lista = 1; } }
    }
}
/* parrafo: el formato de letra solo de los estilos automaticos (el de "Titulo 1" o "Cita" ya lo pone el estilo del parrafo) */
static void ost_resuelve(struct odt *o, const char *nom, uint8_t *f, int *estilo, int *alin)
{
    for (int prof = 0; prof < 16 && nom && nom[0]; prof++) {
        struct ost *e = ost_busca(o, nom); if (!e) return;
        if (f && (!estilo || (!e->comun && e->estilo < 0))) *f |= e->f;
        if (estilo && *estilo < 0 && e->estilo >= 0) *estilo = e->estilo;
        if (alin && *alin < 0 && e->alin) *alin = e->alin;
        nom = e->padre;
    }
}
/* texto entre etiquetas (XML desescapado; los blancos se juntan como manda ODF) */
static uint32_t odt_trozo(const char *s, uint32_t n, char *o, uint32_t cap, int *esp)
{
    uint32_t k = 0;
    for (uint32_t i = 0; i < n && k + 4 < cap; ) {
        char c = s[i];
        if (c == '\n' || c == '\r' || c == '\t' || c == ' ') { if (!*esp) { o[k++] = ' '; *esp = 1; } i++; continue; }
        *esp = 0;
        if (c == '&') {
            uint32_t j = i + 1; while (j < n && j < i + 12 && s[j] != ';') j++;
            if (j < n && s[j] == ';') {
                const char *e = s + i + 1; uint32_t el = j - i - 1; uint32_t cp = 0;
                if (el == 3 && e[0] == 'a' && e[1] == 'm' && e[2] == 'p') cp = '&'; else if (el == 2 && e[0] == 'l' && e[1] == 't') cp = '<'; else if (el == 2 && e[0] == 'g' && e[1] == 't') cp = '>';
                else if (el == 4 && e[0] == 'q') cp = '"'; else if (el == 4 && e[0] == 'a') cp = '\'';
                else if (el >= 2 && e[0] == '#') { int hx = e[1] == 'x' || e[1] == 'X'; for (uint32_t q = hx ? 2 : 1; q < el; q++) { char h = e[q]; int dv = h >= '0' && h <= '9' ? h - '0' : hx && h >= 'a' && h <= 'f' ? h - 'a' + 10 : hx && h >= 'A' && h <= 'F' ? h - 'A' + 10 : -1; if (dv < 0) { cp = 0; break; } cp = cp * (hx ? 16 : 10) + (uint32_t)dv; if (cp > 0x10FFFF) { cp = 0; break; } } }
                if (cp && !(cp >= 0xD800 && cp <= 0xDFFF)) {
                    if (cp < 32) cp = ' ';
                    if (cp < 0x80) o[k++] = (char)cp;
                    else if (cp < 0x800) { o[k++] = (char)(0xC0 | (cp >> 6)); o[k++] = (char)(0x80 | (cp & 63)); }
                    else if (cp < 0x10000) { o[k++] = (char)(0xE0 | (cp >> 12)); o[k++] = (char)(0x80 | ((cp >> 6) & 63)); o[k++] = (char)(0x80 | (cp & 63)); }
                    else { o[k++] = (char)(0xF0 | (cp >> 18)); o[k++] = (char)(0x80 | ((cp >> 12) & 63)); o[k++] = (char)(0x80 | ((cp >> 6) & 63)); o[k++] = (char)(0x80 | (cp & 63)); }
                    i = j + 1; continue;
                }
            }
        }
        o[k++] = c; i++;
    }
    return k;
}
static int lee_odt(struct dc_doc *d, const uint8_t *s, uint32_t n, char *err, uint32_t cap)
{
    uint32_t len = 0; uint8_t *xml = zr_lee(s, n, "content.xml", &len);
    if (!xml) { cpy(err, cap, "No es un ODT (falta content.xml) o est\303\241 cifrado."); return -1; }
    struct odt o; zero(&o, sizeof o);
    o.e = (struct ost *)hj_alloc(OST_MAX * (uint32_t)sizeof *o.e);
    char *t = (char *)hj_alloc(64 * 1024);
    if (!o.e || !t) { hj_free(xml); if (o.e) hj_free(o.e); if (t) hj_free(t); cpy(err, cap, "Sin memoria."); return -2; }
    uint32_t slen = 0; uint8_t *sty = zr_lee(s, n, "styles.xml", &slen);
    if (sty) { odt_estilos(&o, (const char *)sty, slen, 1); hj_free(sty); }
    odt_estilos(&o, (const char *)xml, len, 0);
    struct xr x; zero(&x, sizeof x); x.s = (const char *)xml; x.n = len;
    /* pila de spans (formato) y de listas (tipo) */
    uint8_t fs[32]; int nf = 0; int listas[16]; int nl = 0;
    int en_cuerpo = 0, en_p = 0, salta = 0, esp = 1, primero = 1; char v[64];
    for (;;) {
        if (en_p && !salta) {                                     /* el texto hasta la siguiente etiqueta */
            uint32_t a = x.p; while (x.p < x.n && x.s[x.p] != '<') x.p++;
            if (x.p > a) { uint8_t f = nf ? fs[nf - 1] : 0; uint32_t k = odt_trozo(x.s + a, x.p - a, t, 64 * 1024, &esp); if (k) pon_txt(d, t, k, f); }
        }
        if (!xr_sig(&x)) break;
        const char *g = x.tag;
        if (!en_cuerpo) { if (igual(g, "text") && !x.cierra && !x.vacia) en_cuerpo = 1; continue; }
        if (igual(g, "text") && x.cierra) break;
        if (salta) { if (igual(g, "note-body") || igual(g, "tracked-changes") || igual(g, "annotation")) salta += x.cierra ? -1 : (x.vacia ? 0 : 1); continue; }
        if (!x.cierra && !x.vacia && (igual(g, "note-body") || igual(g, "tracked-changes") || igual(g, "annotation"))) { salta = 1; continue; }
        if (igual(g, "list")) {
            if (x.cierra) { if (nl) nl--; continue; }
            int tipo = nl ? listas[nl - 1] : 1;
            if (xr_attr(&x, "style-name", v, sizeof v)) { struct ost *e = ost_busca(&o, v); if (e && e->lista) tipo = e->lista; }
            if (nl < 16) listas[nl++] = tipo;
            continue;
        }
        if (igual(g, "p") || igual(g, "h")) {
            if (x.cierra) { en_p = 0; nf = 0; continue; }
            int estilo = -1, alin = -1; uint8_t f = 0;
            if (igual(g, "h")) { estilo = xr_attr(&x, "outline-level", v, sizeof v) ? (v[0] == '1' && !v[1] ? DCE_T1 : v[0] == '2' ? DCE_T2 : DCE_T3) : DCE_T1; }
            if (xr_attr(&x, "style-name", v, sizeof v)) ost_resuelve(&o, v, &f, &estilo, &alin);
            if (nl && estilo < 0) estilo = listas[nl - 1] == 2 ? DCE_NUMERADA : DCE_VINETA;
            if (estilo < 0) estilo = DCE_NORMAL;
            if (alin < 0) alin = DCA_IZQ;
            if (primero) primero = 0; else if (nuevo_par(d, DCE_NORMAL, DCA_IZQ)) break;
            d->p[d->np - 1].estilo = (uint8_t)estilo; d->p[d->np - 1].alin = (uint8_t)alin;
            fs[0] = f; nf = 1; esp = 1;
            en_p = !x.vacia;
            continue;
        }
        if (!en_p) continue;
        if (igual(g, "span")) {
            if (x.cierra) { if (nf > 1) nf--; continue; }
            if (x.vacia) continue;
            uint8_t f = nf ? fs[nf - 1] : 0;
            if (xr_attr(&x, "style-name", v, sizeof v)) ost_resuelve(&o, v, &f, 0, 0);
            if (nf < 32) fs[nf++] = f;
            continue;
        }
        if (x.cierra) continue;
        uint8_t f = nf ? fs[nf - 1] : 0;
        if (igual(g, "s")) { uint32_t k = 1; if (xr_attr(&x, "c", v, sizeof v)) { k = 0; for (char *z = v; *z >= '0' && *z <= '9'; z++) k = k * 10 + (uint32_t)(*z - '0'); if (k > 1000) k = 1000; } while (k--) pon_txt(d, " ", 1, f); esp = 1; }
        else if (igual(g, "tab")) { pon_txt(d, "\t", 1, f); esp = 1; }
        else if (igual(g, "line-break")) { pon_txt(d, " ", 1, f); esp = 1; }
    }
    hj_free(t); hj_free(o.e); hj_free(xml);
    return 0;
}

static int utf8_valido(const uint8_t *t, uint32_t n)
{
    for (uint32_t i = 0; i < n; ) {
        uint8_t c = t[i]; uint32_t k = c < 0x80 ? 1 : (c & 0xE0) == 0xC0 ? 2 : (c & 0xF0) == 0xE0 ? 3 : (c & 0xF8) == 0xF0 ? 4 : 0;
        if (!k || i + k > n || (k == 2 && c < 0xC2)) return 0;
        for (uint32_t j = 1; j < k; j++) if ((t[i + j] & 0xC0) != 0x80) return 0;
        i += k;
    }
    return 1;
}
/* texto en Latin-1 / Windows-1252 -> UTF-8 (hj_alloc) */
static char *latin1(const uint8_t *s, uint32_t n, uint32_t *on)
{
    char *o = (char *)hj_alloc(n * 2 + 1); if (!o) return 0;
    uint32_t k = 0;
    for (uint32_t i = 0; i < n; i++) { uint8_t c = s[i]; if (c < 0x80) o[k++] = (char)c; else if (c < 0xA0) o[k++] = '?'; else { o[k++] = (char)(0xC0 | (c >> 6)); o[k++] = (char)(0x80 | (c & 63)); } }
    o[k] = 0; *on = k; return o;
}
int dc_lee_archivo(struct dc_doc *d, const uint8_t *s, uint32_t n, int tipo, char *err, uint32_t cap)
{
    if (cap) err[0] = 0;
    zero(d, sizeof *d);
    if (n > DC_MAX_ENTRADA) { dc_nuevo(d); cpy(err, cap, "El archivo es demasiado grande (48 MB como mucho)."); return -1; }
    if (!tipo) tipo = dc_formato_de(s, n, 0);
    if (tipo == DCF_SOMA) { if (dc_carga(d, (const char *)s, n) == 0) return 0; dc_nuevo(d); cpy(err, cap, "El documento de SOMA est\303\241 da\303\261ado."); return -1; }
    if (tipo == DCF_DOCX || tipo == DCF_ODT) {
        if (dc_nuevo(d)) { cpy(err, cap, "Sin memoria."); return -2; }
        if (!zr_es_zip(s, n)) { cpy(err, cap, tipo == DCF_DOCX ? "No es un DOCX (\302\277es un .doc antiguo? Gu\303\241rdalo como .docx)." : "No es un ODT."); return -1; }
        return tipo == DCF_DOCX ? lee_docx(d, s, n, err, cap) : lee_odt(d, s, n, err, cap);
    }
    if (tipo != DCF_MD && tipo != DCF_TXT) { dc_nuevo(d); cpy(err, cap, "No s\303\251 leer ese formato (DOCX, ODT, Markdown o texto)."); return -1; }
    const uint8_t *t = s; uint32_t tn = n; char *conv = 0;
    if (tn >= 3 && t[0] == 0xEF && t[1] == 0xBB && t[2] == 0xBF) { t += 3; tn -= 3; }   /* BOM */
    if (!utf8_valido(t, tn)) { conv = latin1(t, tn, &tn); if (!conv) { dc_nuevo(d); cpy(err, cap, "Sin memoria."); return -2; } t = (const uint8_t *)conv; }
    int r = tipo == DCF_MD ? dc_de_markdown(d, (const char *)t, tn) : dc_de_texto(d, (const char *)t, tn);
    if (conv) hj_free(conv);
    if (r) { if (!d->np) dc_nuevo(d); cpy(err, cap, "Sin memoria."); return -2; }
    return 0;
}
