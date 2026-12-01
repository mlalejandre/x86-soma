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
/* SOMA_431_FORMATO: fuente, tamano, colores */
static int hexv(char c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1; }
static uint32_t color_de(const char *v)                            /* "RRGGBB" o "#RRGGBB" -> DC_RGB; 0 si no es un color */
{
    if (v[0] == '#') v++;
    uint32_t c = 0; for (int k = 0; k < 6; k++) { int h = hexv(v[k]); if (h < 0) return 0; c = c << 4 | (uint32_t)h; }
    return v[6] ? 0 : DC_RGB(c);
}
static int fuente_de(const char *v)                                /* por el nombre; las de palo seco, las del estilo */
{
    if (contiene(v, "liberation sans")) return DCL_SANS;
    if (contiene(v, "mono") || contiene(v, "courier") || contiene(v, "consol") || contiene(v, "menlo") || contiene(v, "code")) return DCL_MONO;
    if (contiene(v, "sans")) return DCL_ESTILO;
    if (contiene(v, "serif") || contiene(v, "times") || contiene(v, "georgia") || contiene(v, "cambria") || contiene(v, "garamond") || contiene(v, "palatino") || contiene(v, "book") || contiene(v, "baskerville") || contiene(v, "roman")) return DCL_SERIF;
    return DCL_ESTILO;
}
/* "12pt", "11.5pt" -> medios puntos (0 si no se entiende) */
static uint32_t medios_de(const char *v)
{
    uint32_t e = 0, d = 0; int k = 0, hay = 0;
    while (v[k] >= '0' && v[k] <= '9' && e < 10000) { e = e * 10 + (uint32_t)(v[k++] - '0'); hay = 1; }
    if (v[k] == '.') { k++; if (v[k] >= '0' && v[k] <= '9') { d = (uint32_t)(v[k] - '0'); hay = 1; } while (v[k] >= '0' && v[k] <= '9') k++; }
    if (!hay || v[k] != 'p' || v[k + 1] != 't') return 0;
    uint32_t t = e * 2 + (d >= 3 && d < 8 ? 1 : d >= 8 ? 2 : 0);
    return t < DC_TAM_MIN ? DC_TAM_MIN : t > DC_TAM_MAX ? DC_TAM_MAX : t;
}
/* SOMA_439_PARRAFO: numeros con signo (twips de DOCX) y medidas de ODT ("1.27cm", "-0.5in", "12pt") a twips */
static int numsig(const char *v) { return v[0] == '-' ? -num(v + 1) : num(v); }
static int largo_tw(const char *v, int32_t *out)
{
    int neg = 0; if (*v == '-') { neg = 1; v++; } else if (*v == '+') v++;
    int64_t e = 0, fr = 0, div = 1; int hay = 0;
    while (*v >= '0' && *v <= '9' && e < 100000) { e = e * 10 + (*v++ - '0'); hay = 1; }
    if (*v == '.') { v++; while (*v >= '0' && *v <= '9') { if (div < 100000) { fr = fr * 10 + (*v - '0'); div *= 10; } v++; hay = 1; } }
    if (!hay) return 0;
    int64_t m = e * div + fr, t;                                    /* el numero = m / div */
    int64_t mul, dv = div;                                           /* redondeado al twip mas cercano */
    if (v[0] == 'c' && v[1] == 'm') { mul = 72000; dv = div * 127; }  /* SOMA_440_PAGINA: exacto (1 cm = 1440 / 2,54 twips) */
    else if (v[0] == 'm' && v[1] == 'm') { mul = 7200; dv = div * 127; }
    else if (v[0] == 'i' && v[1] == 'n') mul = 1440;
    else if (v[0] == 'p' && v[1] == 't') mul = 20;
    else if (v[0] == 'p' && v[1] == 'c') mul = 240;
    else if (v[0] == 'p' && v[1] == 'x') mul = 15;
    else return 0;
    t = (m * mul + dv / 2) / dv;
    if (t > DC_MAXMED) t = DC_MAXMED;
    *out = (int32_t)(neg ? -t : t); return 1;
}
/* SOMA_440_PAGINA: el largo de un caracter UTF-8 bien formado en s[i] (0 si esta roto: las mismas reglas que dc_carga) */
static uint32_t u8_largo(const char *s, uint32_t i, uint32_t n)
{
    unsigned char c = (unsigned char)s[i];
    uint32_t k = c < 0x80 ? 1 : (c & 0xE0) == 0xC0 ? 2 : (c & 0xF0) == 0xE0 ? 3 : (c & 0xF8) == 0xF0 ? 4 : 0;
    if (!k || i + k > n || (k == 2 && c < 0xC2)) return 0;
    for (uint32_t j = 1; j < k; j++) if (((unsigned char)s[i + j] & 0xC0) != 0x80) return 0;
    return k;
}
static void pon_txt(struct dc_doc *d, const char *s, uint32_t n, uint16_t f)
{
    struct dc_pos x = dc_fin(d);
    for (uint32_t i = 0; i < n; ) {                              /* sin saltos: un salto de linea dentro del parrafo es un espacio */
        uint32_t j = i;
        while (j < n && s[j] != '\n' && s[j] != '\r') { uint32_t k = u8_largo(s, j, n); if (!k) break; j += k; }
        if (j > i) x = dc_inserta(d, x, s + i, j - i, f);
        if (j < n) { x = dc_inserta(d, x, s[j] == '\n' || s[j] == '\r' ? " " : "?", 1, f); j++; }   /* un byte roto (archivo danado): "?" */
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
/* SOMA_444_TABLAS: detras de la ultima tabla, un parrafo fuera; y si algo quedo a medias (un archivo cortado), las tablas se
 * aplanan: su texto se queda */
static void tablas_fuera(struct dc_doc *d)
{
    if (d->np && d->p[d->np - 1].tabla && !nuevo_par(d, DCE_NORMAL, DCA_IZQ)) { struct dc_par *u = &d->p[d->np - 1]; u->tabla = 0; u->fila = 0; u->col = 0; u->fondo = 0; zero(&u->pf, sizeof u->pf); }
    if (!dc_tablas_ok(d)) for (uint32_t i = 0; i < d->np; i++) { d->p[i].tabla = 0; d->p[i].fila = 0; d->p[i].col = 0; d->p[i].fondo = 0; }
}
/* SOMA_440_PAGINA: lo que se lee de un documento de Word: la numeracion y los estilos (de todo el archivo) y la ultima seccion */
struct docx_ctx { struct numdef *nd; uint32_t nn; int abs_bullet[256]; struct dst *de; uint32_t nde; char *t; };
struct docx_sec { int hay, w, h, sup, inf, izq, der, cab, pie, inicio, primera; char rid[DCZ_N][40]; };
static int campo_instr(const char *s)                              /* " PAGE \* MERGEFORMAT " -> DCK_PAG */
{
    while (*s == ' ') s++;
    char w[16]; int k = 0; while (s[k] && s[k] != ' ' && s[k] != '\\' && k < 15) { w[k] = (char)(s[k] >= 'a' && s[k] <= 'z' ? s[k] - 32 : s[k]); k++; } w[k] = 0;
    if (igual(w, "PAGE")) return DCK_PAG;
    if (igual(w, "NUMPAGES") || igual(w, "SECTIONPAGES")) return DCK_NPAG;
    return DCK_NADA;
}
static const char *const CAMPO_TXT[3] = { "", DC_CAMPO_PAG, DC_CAMPO_NPAG };
/* los parrafos de document.xml, de un encabezado o de un pie (d ya tiene su primer parrafo vacio) */
static void docx_parrafos(struct dc_doc *d, const char *xml, uint32_t len, struct docx_ctx *c, struct docx_sec *sec)
{
    struct numdef *nd = c->nd; uint32_t nn = c->nn; struct dst *de = c->de; uint32_t nde = c->nde; char *t = c->t;
    enum { NMAX = 256 };
    struct xr x; zero(&x, sizeof x); x.s = xml; x.n = len;
    int en_p = 0, en_ppr = 0, en_rpr = 0, salta = 0; struct dc_atr ra; zero(&ra, sizeof ra); uint16_t f = 0;
    struct dc_pfmt ppf; zero(&ppf, sizeof ppf); uint32_t par0 = 0; int en_ppr_rpr = 0, br_pag = 0, salto_sig = 0;   /* SOMA_439_PARRAFO */ int estilo = DCE_NORMAL, alin = DCA_IZQ, hay_num = 0, num_id = 0;
    /* SOMA_440_PAGINA: la seccion y los campos (w:fldSimple; w:fldChar begin / instrText / separate / end, anidados) */
    struct docx_sec ts; zero(&ts, sizeof ts); int en_sec = 0;
    int fs_campo = 0, fs_puesto = 0, fs_en = 0; uint8_t fmodo[8]; uint16_t fini[8]; int nfld = 0; char instr[64]; uint32_t ninstr = 0;
    enum { FM_INSTR = 1, FM_FUERA, FM_DEJA };
    char v[64], pst[64];
    int primero = 1;
    /* SOMA_444_TABLAS: la tabla de fuera (las de dentro se aplanan en su celda) */
    int tb_prof = 0, tb_fila = -1, tb_col = -1, tc_pars = 0, tc_span = 1, en_tcpr = 0, en_tblpr = 0, en_bordes = 0, b_dentro = 0, b_fuera = 0, b_rejilla = 0;
    int filas_abajo = 0, ult_abajo = -1;                               /* las filas con raya abajo: si no es solo la ultima, hay rayas dentro */
    uint16_t tb_id = 0; uint32_t tc_fondo = 0; struct dc_tbl tdef; zero(&tdef, sizeof tdef);
#define CELDA_VACIA(F, C) do { int hecho_ = 1; if (primero) primero = 0; else if (nuevo_par(d, DCE_NORMAL, DCA_IZQ)) hecho_ = 0; if (!hecho_) break; struct dc_par *cq = &d->p[d->np - 1]; \
        cq->estilo = DCE_NORMAL; cq->alin = DCA_IZQ; zero(&cq->pf, sizeof cq->pf); cq->tabla = tb_id; cq->fila = (uint16_t)(F); cq->col = (uint8_t)(C); cq->fondo = 0; } while (0)
    while (xr_sig(&x)) {
        const char *g = x.tag;
        if (igual(g, "tbl")) {                                         /* SOMA_444_TABLAS */
            if (x.vacia) continue;
            if (!x.cierra) { if (++tb_prof == 1) { zero(&tdef, sizeof tdef); tb_id = 0; tb_fila = -1; b_dentro = b_fuera = b_rejilla = 0; filas_abajo = 0; ult_abajo = -1; } continue; }
            if (filas_abajo > 1 || (ult_abajo >= 0 && ult_abajo != tb_fila)) b_dentro = 1;
            if (tb_prof == 1 && tb_id) d->tb[tb_id - 1].marcas = (uint8_t)((d->tb[tb_id - 1].marcas & DCT_CAB) | (b_dentro || b_rejilla ? DCB_TODOS : b_fuera ? DCB_FUERA : DCB_NADA));
            if (tb_prof > 0 && --tb_prof == 0) tb_id = 0;
            continue;
        }
        if (tb_prof == 1 && !en_p) {
            if (igual(g, "tblPr")) { en_tblpr = !x.cierra && !x.vacia; continue; }
            if (igual(g, "tblBorders") || igual(g, "tcBorders")) { en_bordes = !x.cierra && !x.vacia; continue; }
            if (en_bordes && !x.cierra) {
                int on = !(xr_attr(&x, "val", v, sizeof v) && (igual(v, "nil") || igual(v, "none")));
                if (on) {
                    if (igual(g, "insideH") || igual(g, "insideV")) b_dentro = 1;
                    else if (!en_tcpr) b_fuera = 1;
                    else {                                                    /* el borde de una celda: dentro o en el borde de la tabla */
                        uint32_t nc = tb_id ? d->tb[tb_id - 1].ncol : 1; b_fuera = 1;
                        if (((igual(g, "left") || igual(g, "start")) && tb_col > 0) || (igual(g, "top") && tb_fila > 0) || ((igual(g, "right") || igual(g, "end")) && tb_col + 1 < (int)nc)) b_dentro = 1;
                        if (igual(g, "bottom") && ult_abajo != tb_fila) { filas_abajo++; ult_abajo = tb_fila; }
                    }
                }
                continue;
            }
            if (en_tblpr && !x.cierra && igual(g, "tblStyle") && xr_attr(&x, "val", v, sizeof v) && (contiene(v, "grid") || contiene(v, "cuadr") || contiene(v, "rejilla"))) { b_rejilla = 1; continue; }
            if (!x.cierra && igual(g, "gridCol") && !tb_id && tdef.ncol < DC_MAXCOL) { int w = xr_attr(&x, "w", v, sizeof v) ? num(v) : 0; tdef.ancho[tdef.ncol++] = (uint16_t)(w < DC_COL_MIN ? DC_COL_MIN : w > DC_MAXMED ? DC_MAXMED : w); continue; }
            if (igual(g, "tr")) {
                if (!x.cierra) {
                    if (!tb_id) { if (!tdef.ncol) { tdef.ncol = 1; tdef.ancho[0] = 9000; } tdef.marcas = DCB_TODOS; tb_id = (uint16_t)dc_tabla_def(d, &tdef); }
                    tb_fila++; tb_col = -1; if (tb_fila > 65000) tb_id = 0;
                } else if (tb_id) { uint32_t nc = d->tb[tb_id - 1].ncol; while (tb_col + 1 < (int)nc) { tb_col++; CELDA_VACIA(tb_fila, tb_col); } }
                continue;
            }
            if (igual(g, "tblHeader") && !x.cierra && tb_id && tb_fila == 0 && on_val(&x)) { d->tb[tb_id - 1].marcas |= DCT_CAB; continue; }
            if (igual(g, "tc") && tb_id) {
                uint32_t nc = d->tb[tb_id - 1].ncol;
                if (!x.cierra) { if (tb_col + 1 < (int)nc) tb_col++; tc_pars = 0; tc_span = 1; tc_fondo = 0; if (x.vacia) { CELDA_VACIA(tb_fila, tb_col); } continue; }
                if (!tc_pars) CELDA_VACIA(tb_fila, tb_col);
                for (int k = 1; k < tc_span && tb_col + 1 < (int)nc; k++) { tb_col++; CELDA_VACIA(tb_fila, tb_col); }   /* combinada: el resto, vacio */
                continue;
            }
            if (igual(g, "tcPr")) { en_tcpr = !x.cierra && !x.vacia; continue; }
            if (en_tcpr && !x.cierra) {
                if (igual(g, "gridSpan") && xr_attr(&x, "val", v, sizeof v)) { tc_span = num(v); if (tc_span < 1) tc_span = 1; }
                else if (igual(g, "shd") && xr_attr(&x, "fill", v, sizeof v)) tc_fondo = color_de(v);
                continue;
            }
        }
        if (salta) { if (igual(g, "txbxContent") || igual(g, "Fallback") || igual(g, "drawing") || igual(g, "pict")) salta += x.cierra ? -1 : (x.vacia ? 0 : 1); continue; }
        if (!x.cierra && !x.vacia && (igual(g, "txbxContent") || igual(g, "Fallback") || igual(g, "drawing") || igual(g, "pict"))) { salta = 1; continue; }   /* cuadros de texto y dibujos: fuera */
        if (igual(g, "sectPr")) {                                       /* SOMA_440_PAGINA: la ultima seccion es la del cuerpo */
            if (!x.cierra && !x.vacia) { zero(&ts, sizeof ts); ts.hay = 1; ts.inicio = ts.sup = ts.inf = ts.izq = ts.der = ts.cab = ts.pie = -1; en_sec = 1; }
            else if (x.cierra && en_sec) { en_sec = 0; if (sec) *sec = ts; }
            continue;
        }
        if (en_sec) {
            if (x.cierra) continue;
            if (igual(g, "pgSz")) { if (xr_attr(&x, "w", v, sizeof v)) ts.w = num(v); if (xr_attr(&x, "h", v, sizeof v)) ts.h = num(v); }
            else if (igual(g, "pgMar")) {
                if (xr_attr(&x, "top", v, sizeof v)) ts.sup = num(v[0] == '-' ? v + 1 : v);   /* negativo: fijo (aqui, igual) */
                if (xr_attr(&x, "bottom", v, sizeof v)) ts.inf = num(v[0] == '-' ? v + 1 : v);
                if (xr_attr(&x, "left", v, sizeof v) || xr_attr(&x, "start", v, sizeof v)) ts.izq = num(v);
                if (xr_attr(&x, "right", v, sizeof v) || xr_attr(&x, "end", v, sizeof v)) ts.der = num(v);
                if (xr_attr(&x, "header", v, sizeof v)) ts.cab = num(v);
                if (xr_attr(&x, "footer", v, sizeof v)) ts.pie = num(v);
                if (xr_attr(&x, "gutter", v, sizeof v) && ts.izq >= 0) ts.izq += num(v);
            }
            else if (igual(g, "pgNumType")) { if (xr_attr(&x, "start", v, sizeof v)) ts.inicio = num(v); }
            else if (igual(g, "titlePg")) ts.primera = on_val(&x);
            else if (igual(g, "headerReference") || igual(g, "footerReference")) {
                char ty[16]; ty[0] = 0; (void)xr_attr(&x, "type", ty, sizeof ty);
                int z = igual(g, "headerReference") ? DCZ_CAB : DCZ_PIE;
                if (igual(ty, "first")) z += 2; else if (ty[0] && !igual(ty, "default")) z = -1;   /* "even": no */
                if (z >= 0 && xr_attr(&x, "id", v, sizeof v)) cpy(ts.rid[z], sizeof ts.rid[z], v);
            }
            continue;
        }
        if (igual(g, "p") && !x.cierra) {
            en_p = 1; estilo = DCE_NORMAL; alin = DCA_IZQ; hay_num = 0; num_id = 0; pst[0] = 0; zero(&ppf, sizeof ppf); en_ppr_rpr = 0;
            if (primero) primero = 0; else if (nuevo_par(d, DCE_NORMAL, DCA_IZQ)) break;
            par0 = d->np - 1;
            {   struct dc_par *cq = &d->p[par0];                            /* SOMA_444_TABLAS: su celda (o fuera de las tablas) */
                if (tb_prof && tb_id && tb_col >= 0) { cq->tabla = tb_id; cq->fila = (uint16_t)tb_fila; cq->col = (uint8_t)tb_col; cq->fondo = tc_fondo; tc_pars++; }
                else { cq->tabla = 0; cq->fila = 0; cq->col = 0; cq->fondo = 0; } }
            if (salto_sig) { d->p[par0].pf.marcas |= DCM_SALTO; salto_sig = 0; }   /* el salto del final del anterior */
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
            if (hay_num && (estilo == DCE_NORMAL || estilo == DCE_VINETA || estilo == DCE_NUMERADA) && num_id) { e = estilo == DCE_NUMERADA ? DCE_NUMERADA : DCE_VINETA; for (uint32_t k = 0; k < nn; k++) if (nd[k].id == num_id) { e = nd[k].abs >= 0 && nd[k].abs < NMAX && c->abs_bullet[nd[k].abs] == 0 ? DCE_NUMERADA : DCE_VINETA; break; } if (num_id == 0) e = estilo; }
            if (br_pag) { salto_sig = 1; br_pag = 0; }                  /* un salto de pagina al final: es del parrafo siguiente */
            dc_pfmt_norma(&ppf);
            for (uint32_t k = par0; k < d->np; k++) {                    /* SOMA_439_PARRAFO: un salto de pagina dentro del parrafo lo partio */
                uint8_t salto = d->p[k].pf.marcas & DCM_SALTO;
                d->p[k].estilo = (uint8_t)e; d->p[k].alin = (uint8_t)alin; d->p[k].pf = ppf;
                if (k > par0) d->p[k].pf.marcas = (uint8_t)((ppf.marcas & ~DCM_SALTO) | salto); else d->p[k].pf.marcas |= salto;
            }
            en_p = 0; continue;
        }
        if (igual(g, "pPr")) { en_ppr = !x.cierra && !x.vacia; continue; }
        if (en_ppr) {
            if (igual(g, "rPr") || igual(g, "pPrChange")) { en_ppr_rpr = !x.cierra && !x.vacia; continue; }   /* la letra de la marca o lo de antes de un cambio */
            if (en_ppr_rpr) continue;
            /* SOMA_439_PARRAFO */
            if (!x.cierra && (igual(g, "keepNext") || igual(g, "keepLines") || igual(g, "pageBreakBefore"))) {
                uint8_t m = igual(g, "keepNext") ? DCM_JUNTO : igual(g, "keepLines") ? DCM_ENTERO : DCM_SALTO;
                if (on_val(&x)) ppf.marcas |= m; else ppf.marcas &= (uint8_t)~m;
                continue;
            }
            if (!x.cierra && igual(g, "spacing")) {
                if (xr_attr(&x, "before", v, sizeof v)) { ppf.antes = (uint16_t)(num(v) > DC_MAXMED ? DC_MAXMED : num(v)); ppf.pon |= DCP_ANTES; }
                if (xr_attr(&x, "after", v, sizeof v)) { ppf.despues = (uint16_t)(num(v) > DC_MAXMED ? DC_MAXMED : num(v)); ppf.pon |= DCP_DESPUES; }
                if (xr_attr(&x, "line", v, sizeof v)) {
                    int l = num(v); char rr[16]; rr[0] = 0; (void)xr_attr(&x, "lineRule", rr, sizeof rr);
                    if (!rr[0] || igual(rr, "auto")) { ppf.inter_modo = DCI_MULT; ppf.inter = (uint16_t)((l * 100 + 120) / 240); }
                    else { ppf.inter_modo = igual(rr, "exact") ? DCI_EXACTO : DCI_MINIMO; ppf.inter = (uint16_t)(l > DC_MAXMED ? DC_MAXMED : l); }
                    ppf.pon |= DCP_INTER;
                }
                continue;
            }
            if (!x.cierra && igual(g, "ind")) {
                if (xr_attr(&x, "left", v, sizeof v) || xr_attr(&x, "start", v, sizeof v)) { ppf.izq = (int16_t)numsig(v); ppf.pon |= DCP_IZQ; }
                if (xr_attr(&x, "right", v, sizeof v) || xr_attr(&x, "end", v, sizeof v)) { ppf.der = (int16_t)numsig(v); ppf.pon |= DCP_DER; }
                if (xr_attr(&x, "hanging", v, sizeof v)) { ppf.pri = (int16_t)-num(v); ppf.pon |= DCP_PRI; }
                else if (xr_attr(&x, "firstLine", v, sizeof v)) { ppf.pri = (int16_t)num(v); ppf.pon |= DCP_PRI; }
                continue;
            }
            if (!x.cierra && igual(g, "tab") && ppf.ntab < DC_MAXTAB && xr_attr(&x, "pos", v, sizeof v)) {
                int pos = numsig(v); char tv[16], le[16]; tv[0] = le[0] = 0; (void)xr_attr(&x, "val", tv, sizeof tv); (void)xr_attr(&x, "leader", le, sizeof le);
                if (igual(tv, "clear") || igual(tv, "bar") || pos < 0) continue;
                struct dc_tab *tb = &ppf.tab[ppf.ntab++]; tb->pos = (int16_t)(pos > DC_MAXMED ? DC_MAXMED : pos);
                tb->tipo = (uint8_t)(igual(tv, "center") ? DCT_CENTRO : (igual(tv, "right") || igual(tv, "end")) ? DCT_DER : igual(tv, "decimal") ? DCT_DECIMAL : DCT_IZQ);
                tb->relleno = (uint8_t)(igual(le, "dot") || igual(le, "middleDot") ? DCR_PUNTOS : igual(le, "hyphen") ? DCR_GUIONES : (igual(le, "underscore") || igual(le, "heavy")) ? DCR_RAYA : DCR_NADA);
                continue;
            }
            if (!x.cierra && igual(g, "pStyle") && xr_attr(&x, "val", v, sizeof v)) { cpy(pst, sizeof pst, v); int e = docx_estilo(v); if (e >= 0) estilo = e; }
            else if (!x.cierra && igual(g, "jc") && xr_attr(&x, "val", v, sizeof v)) alin = igual(v, "center") ? DCA_CENTRO : (igual(v, "right") || igual(v, "end")) ? DCA_DER : (igual(v, "both") || igual(v, "distribute")) ? DCA_JUST : DCA_IZQ;
            else if (!x.cierra && igual(g, "numId") && xr_attr(&x, "val", v, sizeof v)) { hay_num = 1; num_id = num(v); }
            else if (!x.cierra && igual(g, "outlineLvl") && xr_attr(&x, "val", v, sizeof v)) estilo = v[0] == '0' ? DCE_T1 : v[0] == '1' ? DCE_T2 : DCE_T3;
            continue;
        }
        if (igual(g, "r") && !x.cierra) { zero(&ra, sizeof ra); f = 0; continue; }
        if (igual(g, "rPr")) { en_rpr = !x.cierra && !x.vacia; if (x.cierra) f = dc_atr_id(d, &ra); continue; }
        if (en_rpr) {
            if (x.cierra) continue;
            if (igual(g, "b")) { if (on_val(&x)) ra.fl |= DCF_B; else ra.fl &= (uint8_t)~DCF_B; }
            else if (igual(g, "i")) { if (on_val(&x)) ra.fl |= DCF_I; else ra.fl &= (uint8_t)~DCF_I; }
            else if (igual(g, "u")) { if (on_val(&x)) ra.fl |= DCF_U; else ra.fl &= (uint8_t)~DCF_U; }
            else if (igual(g, "strike") || igual(g, "dstrike")) { if (on_val(&x)) ra.fl |= DCF_S; else ra.fl &= (uint8_t)~DCF_S; }
            /* SOMA_431_FORMATO */
            else if (igual(g, "rFonts")) { if (xr_attr(&x, "ascii", v, sizeof v) || xr_attr(&x, "hAnsi", v, sizeof v)) ra.fuente = (uint8_t)fuente_de(v); }
            else if (igual(g, "sz")) { if (xr_attr(&x, "val", v, sizeof v)) { int tm = num(v); ra.tam = (uint16_t)(tm < (int)DC_TAM_MIN ? 0 : tm > (int)DC_TAM_MAX ? (int)DC_TAM_MAX : tm); } }
            else if (igual(g, "color")) { if (xr_attr(&x, "val", v, sizeof v)) ra.color = color_de(v); }
            else if (igual(g, "highlight")) {
                static const struct { const char *n; uint32_t c; } H[] = { { "yellow", 0xFFFF00 }, { "green", 0x00FF00 }, { "cyan", 0x00FFFF }, { "magenta", 0xFF00FF }, { "blue", 0x0000FF }, { "red", 0xFF0000 },
                    { "darkBlue", 0x000080 }, { "darkCyan", 0x008080 }, { "darkGreen", 0x008000 }, { "darkMagenta", 0x800080 }, { "darkRed", 0x800000 }, { "darkYellow", 0x808000 },
                    { "darkGray", 0x808080 }, { "lightGray", 0xC0C0C0 }, { "black", 0x000000 }, { "white", 0xFFFFFF } };
                ra.fondo = 0;
                if (xr_attr(&x, "val", v, sizeof v)) for (uint32_t k = 0; k < sizeof H / sizeof H[0]; k++) if (igual(v, H[k].n)) ra.fondo = DC_RGB(H[k].c);
            }
            else if (igual(g, "shd")) { if (!ra.fondo && xr_attr(&x, "fill", v, sizeof v)) ra.fondo = color_de(v); }
            else if (igual(g, "vertAlign") && xr_attr(&x, "val", v, sizeof v)) ra.fl = (uint8_t)((ra.fl & ~(DCF_SUP | DCF_SUB)) | (igual(v, "superscript") ? DCF_SUP : igual(v, "subscript") ? DCF_SUB : 0));
            continue;
        }
        /* SOMA_440_PAGINA: campos */
        if (igual(g, "fldSimple")) {
            if (x.cierra) { if (fs_en && fs_campo && !fs_puesto) pon_txt(d, CAMPO_TXT[fs_campo], 3, f); fs_en = 0; fs_campo = 0; continue; }
            if (!xr_attr(&x, "instr", v, sizeof v)) v[0] = 0;
            int k = campo_instr(v);
            if (x.vacia) { if (k) pon_txt(d, CAMPO_TXT[k], 3, 0); continue; }
            fs_en = 1; fs_campo = k; fs_puesto = 0; continue;
        }
        if (igual(g, "fldChar") && !x.cierra) {
            char ty[16]; ty[0] = 0; (void)xr_attr(&x, "fldCharType", ty, sizeof ty);
            if (igual(ty, "begin")) { if (nfld < 8) { fmodo[nfld] = FM_INSTR; fini[nfld] = f; } nfld++; ninstr = 0; instr[0] = 0; }   /* el campo, con la letra de su principio */
            else if (igual(ty, "separate") && nfld > 0) {
                if (nfld <= 8 && fmodo[nfld - 1] == FM_INSTR) { int k = campo_instr(instr); fmodo[nfld - 1] = k ? FM_FUERA : FM_DEJA; if (k) { int fuera = 0; for (int q = 0; q < nfld - 1 && q < 8; q++) if (fmodo[q] != FM_DEJA) fuera = 1; if (!fuera) pon_txt(d, CAMPO_TXT[k], 3, fini[nfld - 1]); } }
            }
            else if (igual(ty, "end") && nfld > 0) {
                if (nfld <= 8 && fmodo[nfld - 1] == FM_INSTR) { int k = campo_instr(instr); int fuera = 0; for (int q = 0; q < nfld - 1 && q < 8; q++) if (fmodo[q] != FM_DEJA) fuera = 1; if (k && !fuera) pon_txt(d, CAMPO_TXT[k], 3, fini[nfld - 1]); }
                nfld--; ninstr = 0; instr[0] = 0;
            }
            continue;
        }
        if (igual(g, "instrText") && !x.cierra && !x.vacia) {
            uint32_t k = xr_texto(&x, "instrText", t, 256);
            for (uint32_t q = 0; q < k && ninstr + 1 < sizeof instr; q++) instr[ninstr++] = t[q];
            instr[ninstr] = 0; continue;
        }
        if (x.cierra) continue;
        { int fuera = fs_en && fs_campo; for (int q = 0; q < nfld && q < 8; q++) if (fmodo[q] != FM_DEJA) fuera = 1;
          if (fuera) {                                                    /* el resultado de un campo que se escribe como campo: fuera */
              if (fs_en && fs_campo && !fs_puesto && igual(g, "t")) { pon_txt(d, CAMPO_TXT[fs_campo], 3, f); fs_puesto = 1; }
              if (igual(g, "t") && !x.vacia) (void)xr_texto(&x, "t", t, DC_MAXN);
              continue;
          } }
        if (br_pag && (igual(g, "t") || igual(g, "tab") || igual(g, "br") || igual(g, "cr") || igual(g, "noBreakHyphen") || igual(g, "sym"))) {
            br_pag = 0;                                                  /* hay algo detras del salto: el parrafo se parte ahi */
            if (d->p[d->np - 1].n && !nuevo_par(d, DCE_NORMAL, DCA_IZQ)) d->p[d->np - 1].pf.marcas |= DCM_SALTO;
            else if (!d->p[d->np - 1].n) d->p[d->np - 1].pf.marcas |= DCM_SALTO;
        }
        if (igual(g, "t") && !x.vacia) { uint32_t k = xr_texto(&x, "t", t, DC_MAXN); pon_txt(d, t, k, f); }
        else if (igual(g, "tab")) pon_txt(d, "\t", 1, f);
        else if (igual(g, "br") && xr_attr(&x, "type", v, sizeof v) && igual(v, "page")) br_pag = 1;   /* SOMA_439_PARRAFO: lo que siga, en otra pagina */
        else if (igual(g, "br") || igual(g, "cr")) pon_txt(d, " ", 1, f);
        else if (igual(g, "noBreakHyphen")) pon_txt(d, "-", 1, f);
        else if (igual(g, "sym")) pon_txt(d, "?", 1, f);
    }
#undef CELDA_VACIA
    tablas_fuera(d);
}
/* word/_rels/document.xml.rels: Id -> la ruta dentro del ZIP ("word/header1.xml") */
static int docx_rel(const char *rels, uint32_t n, const char *id, char *ruta, uint32_t cap)
{
    struct xr x; zero(&x, sizeof x); x.s = rels; x.n = n; char v[160];
    while (xr_sig(&x)) {
        if (x.cierra || !igual(x.tag, "Relationship") || !xr_attr(&x, "Id", v, sizeof v) || !igual(v, id) || !xr_attr(&x, "Target", v, sizeof v)) continue;
        if (v[0] == '/') cpy(ruta, cap, v + 1);
        else { cpy(ruta, cap, "word/"); uint32_t k = sl(ruta); cpy(ruta + k, cap - k, v); }
        return 1;
    }
    return 0;
}
static int lee_docx(struct dc_doc *d, const uint8_t *s, uint32_t n, char *err, uint32_t cap)
{
    uint32_t len = 0; uint8_t *xml = zr_lee(s, n, "word/document.xml", &len);
    if (!xml) { cpy(err, cap, "No es un DOCX (falta word/document.xml) o est\303\241 cifrado."); return -1; }
    /* numeracion: numId -> si es de viñetas */
    enum { NMAX = 256 };
    struct docx_ctx c; zero(&c, sizeof c);
    c.nd = (struct numdef *)hj_alloc(NMAX * (uint32_t)sizeof *c.nd);
    for (int i = 0; i < NMAX; i++) c.abs_bullet[i] = -1;
    uint32_t nlen = 0; uint8_t *numx = zr_lee(s, n, "word/numbering.xml", &nlen);
    if (numx && c.nd) {
        struct xr x; zero(&x, sizeof x); x.s = (const char *)numx; x.n = nlen;
        int abs = -1, nid = -1, lvl = -1; char v[32];
        while (xr_sig(&x)) {
            if (!x.cierra && igual(x.tag, "abstractNum")) { abs = xr_attr(&x, "abstractNumId", v, sizeof v) ? num(v) : -1; }
            else if (!x.cierra && igual(x.tag, "lvl")) { lvl = xr_attr(&x, "ilvl", v, sizeof v) ? num(v) : 0; }
            else if (!x.cierra && igual(x.tag, "numFmt") && abs >= 0 && abs < NMAX && lvl == 0 && xr_attr(&x, "val", v, sizeof v)) c.abs_bullet[abs] = igual(v, "bullet") || igual(v, "none");
            else if (!x.cierra && igual(x.tag, "num")) { nid = xr_attr(&x, "numId", v, sizeof v) ? num(v) : -1; }
            else if (!x.cierra && igual(x.tag, "abstractNumId") && nid >= 0 && c.nn < NMAX && xr_attr(&x, "val", v, sizeof v)) { c.nd[c.nn].id = nid; c.nd[c.nn].abs = num(v); c.nn++; }
            else if (x.cierra && igual(x.tag, "abstractNum")) abs = -1;
        }
    }
    if (numx) hj_free(numx);
    c.de = (struct dst *)hj_alloc(DST_MAX * (uint32_t)sizeof *c.de);
    uint32_t dlen = 0; uint8_t *dsx = zr_lee(s, n, "word/styles.xml", &dlen);
    if (dsx && c.de) c.nde = docx_estilos(c.de, (const char *)dsx, dlen);
    if (dsx) hj_free(dsx);
    c.t = (char *)hj_alloc(DC_MAXN + 1);
    if (!c.t) { hj_free(xml); if (c.nd) hj_free(c.nd); if (c.de) hj_free(c.de); cpy(err, cap, "Sin memoria."); return -2; }
    struct docx_sec sec; zero(&sec, sizeof sec);
    docx_parrafos(d, (const char *)xml, len, &c, &sec);
    hj_free(xml);
    if (sec.hay) {                                                      /* SOMA_440_PAGINA: la pagina, y sus encabezados y pies */
        struct dc_pag g; dc_pag_defecto(&g);
        if (sec.w > 0) g.ancho = (uint16_t)(sec.w > DC_MAXMED ? DC_MAXMED : sec.w);
        if (sec.h > 0) g.alto = (uint16_t)(sec.h > DC_MAXMED ? DC_MAXMED : sec.h);
        int m[6] = { sec.sup, sec.inf, sec.izq, sec.der, sec.cab, sec.pie }; uint16_t *o[6] = { &g.sup, &g.inf, &g.izq, &g.der, &g.cab, &g.pie };
        for (int k = 0; k < 6; k++) if (m[k] >= 0) *o[k] = (uint16_t)(m[k] > DC_MAXMED ? DC_MAXMED : m[k]);
        if (sec.inicio >= 0) g.inicio = (uint16_t)(sec.inicio > 9999 ? 9999 : sec.inicio);
        if (sec.primera) g.marcas |= DCG_PRIMERA;
        dc_pag_pon(d, &g);
        uint32_t rl = 0; uint8_t *rels = zr_lee(s, n, "word/_rels/document.xml.rels", &rl);
        for (int z = 0; rels && z < DCZ_N; z++) {
            char ruta[200];
            if (!sec.rid[z][0] || !docx_rel((const char *)rels, rl, sec.rid[z], ruta, sizeof ruta)) continue;
            if (z >= DCZ_CAB1 && !sec.primera) continue;
            uint32_t hl = 0; uint8_t *hx = zr_lee(s, n, ruta, &hl); if (!hx) continue;
            struct dc_doc *zd = dc_zona(d, z, 1);
            if (zd) docx_parrafos(zd, (const char *)hx, hl, &c, 0);
            hj_free(hx);
            if (zd && dc_zona_vacia(zd)) dc_zona_quita(d, z);
        }
        if (rels) hj_free(rels);
    }
    hj_free(c.t); if (c.nd) hj_free(c.nd); if (c.de) hj_free(c.de);
    return 0;
}

/* ---------------------------------------------------------------- ODT */
#define OST_MAX 1024
struct ost { char nom[48]; char padre[48]; struct dc_atr a; struct dc_pfmt pf; uint8_t alin, lista, comun; int8_t estilo; char maestra[48]; int32_t num_pag; int32_t ancho_col; uint32_t fondo_celda; uint8_t bordes; };   /* SOMA_444_TABLAS: columna y celda */   /* SOMA_440_PAGINA: pagina maestra y numero (-1 = no lo dice) */   /* SOMA_439_PARRAFO: pf, con las tabulaciones desde la sangria */   /* SOMA_431_FORMATO: a = formato de letra */   /* comun: de styles.xml */   /* lista: 1 viñetas, 2 numerada */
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
/* los estilos de styles.xml y content.xml (automaticos): nombre -> formato, alineacion, padre, tipo de lista.
 * SOMA_440_PAGINA: modo 0 = content.xml (automaticos); 1 = styles.xml para el cuerpo (sin sus automaticos, que son de los
 * encabezados y pies y pueden llamarse igual que los de content.xml); 2 = styles.xml para los encabezados y pies (con ellos) */
static void odt_estilos(struct odt *o, const char *s, uint32_t n, int modo)
{
    struct xr x; zero(&x, sizeof x); x.s = s; x.n = n;
    struct ost *cur = 0; char v[64]; int en_auto = 0;
    while (xr_sig(&x)) {
        if (igual(x.tag, "automatic-styles")) { en_auto = !x.cierra && !x.vacia; cur = 0; continue; }
        if (igual(x.tag, "master-styles")) { if (!x.cierra && !x.vacia) break; continue; }   /* lo demas es de las paginas */
        if (modo == 1 && en_auto) continue;
        if (x.cierra) { if (igual(x.tag, "style") || igual(x.tag, "list-style")) cur = 0; continue; }
        if (igual(x.tag, "style") || igual(x.tag, "list-style")) {
            cur = 0;
            if (o->n < OST_MAX && xr_attr(&x, "name", v, sizeof v)) {
                cur = &o->e[o->n++]; zero(cur, sizeof *cur); cpy(cur->nom, sizeof cur->nom, v); cur->estilo = -1; cur->comun = (uint8_t)(modo == 0 ? 0 : modo == 2 && en_auto ? 0 : 1); cur->num_pag = -1;
                if (xr_attr(&x, "master-page-name", v, sizeof v)) cpy(cur->maestra, sizeof cur->maestra, v);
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
            if (xr_attr(&x, "font-weight", v, sizeof v)) { if (igual(v, "bold") || (v[0] >= '6' && v[0] <= '9')) cur->a.fl |= DCF_B; }
            if (xr_attr(&x, "font-style", v, sizeof v) && (igual(v, "italic") || igual(v, "oblique"))) cur->a.fl |= DCF_I;
            if (xr_attr(&x, "text-underline-style", v, sizeof v) && !igual(v, "none")) cur->a.fl |= DCF_U;
            if (xr_attr(&x, "text-line-through-style", v, sizeof v) && !igual(v, "none")) cur->a.fl |= DCF_S;
            /* SOMA_431_FORMATO */
            if (xr_attr(&x, "text-position", v, sizeof v)) { if (contiene(v, "super") || (v[0] >= '1' && v[0] <= '9')) cur->a.fl |= DCF_SUP; else if (contiene(v, "sub") || v[0] == '-') cur->a.fl |= DCF_SUB; }
            if (xr_attr(&x, "font-name", v, sizeof v) || xr_attr(&x, "font-family", v, sizeof v)) cur->a.fuente = (uint8_t)fuente_de(v);
            if (xr_attr(&x, "font-size", v, sizeof v)) cur->a.tam = (uint16_t)medios_de(v);
            if (xr_attr(&x, "color", v, sizeof v)) cur->a.color = color_de(v);
            if (xr_attr(&x, "background-color", v, sizeof v)) cur->a.fondo = color_de(v);
        } else if (igual(x.tag, "paragraph-properties")) {
            if (xr_attr(&x, "text-align", v, sizeof v)) cur->alin = (uint8_t)(igual(v, "center") ? DCA_CENTRO : (igual(v, "end") || igual(v, "right")) ? DCA_DER : igual(v, "justify") ? DCA_JUST : DCA_IZQ);
            /* SOMA_439_PARRAFO */
            struct dc_pfmt *pf = &cur->pf; int32_t t;
            if (xr_attr(&x, "margin-left", v, sizeof v) && largo_tw(v, &t)) { pf->izq = (int16_t)t; pf->pon |= DCP_IZQ; }
            if (xr_attr(&x, "margin-right", v, sizeof v) && largo_tw(v, &t)) { pf->der = (int16_t)t; pf->pon |= DCP_DER; }
            if (xr_attr(&x, "text-indent", v, sizeof v) && largo_tw(v, &t)) { pf->pri = (int16_t)t; pf->pon |= DCP_PRI; }
            if (xr_attr(&x, "margin-top", v, sizeof v) && largo_tw(v, &t)) { pf->antes = (uint16_t)(t < 0 ? 0 : t); pf->pon |= DCP_ANTES; }
            if (xr_attr(&x, "margin-bottom", v, sizeof v) && largo_tw(v, &t)) { pf->despues = (uint16_t)(t < 0 ? 0 : t); pf->pon |= DCP_DESPUES; }
            if (xr_attr(&x, "line-height", v, sizeof v)) {
                uint32_t k = sl(v);
                if (k && v[k - 1] == '%') { pf->inter_modo = DCI_MULT; pf->inter = (uint16_t)num(v); pf->pon |= DCP_INTER; }
                else if (igual(v, "normal")) { pf->inter_modo = DCI_MULT; pf->inter = 100; pf->pon |= DCP_INTER; }
                else if (largo_tw(v, &t) && t > 0) { pf->inter_modo = DCI_EXACTO; pf->inter = (uint16_t)t; pf->pon |= DCP_INTER; }
            }
            if (xr_attr(&x, "line-height-at-least", v, sizeof v) && largo_tw(v, &t) && t > 0) { pf->inter_modo = DCI_MINIMO; pf->inter = (uint16_t)t; pf->pon |= DCP_INTER; }
            if (xr_attr(&x, "break-before", v, sizeof v) && igual(v, "page")) pf->marcas |= DCM_SALTO;
            if (xr_attr(&x, "keep-with-next", v, sizeof v) && igual(v, "always")) pf->marcas |= DCM_JUNTO;
            if (xr_attr(&x, "keep-together", v, sizeof v) && igual(v, "always")) pf->marcas |= DCM_ENTERO;
            if (xr_attr(&x, "page-number", v, sizeof v)) cur->num_pag = v[0] >= '0' && v[0] <= '9' ? num(v) : 0;   /* SOMA_440_PAGINA ("auto" = sigue) */
        } else if (igual(x.tag, "table-column-properties")) {           /* SOMA_444_TABLAS */
            int32_t t; if (xr_attr(&x, "column-width", v, sizeof v) && largo_tw(v, &t)) cur->ancho_col = t;
        } else if (igual(x.tag, "table-cell-properties")) {
            if (xr_attr(&x, "background-color", v, sizeof v)) cur->fondo_celda = color_de(v);
            static const char *const L[4] = { "border-left", "border-right", "border-top", "border-bottom" };
            int todo = xr_attr(&x, "border", v, sizeof v) && !igual(v, "none") && !contiene(v, "hidden");
            for (int l = 0; l < 4; l++) { int on = todo; if (xr_attr(&x, L[l], v, sizeof v)) on = !igual(v, "none") && !contiene(v, "hidden"); if (on) cur->bordes |= (uint8_t)(1u << l); }
        } else if (igual(x.tag, "tab-stop")) {
            int32_t t; struct dc_pfmt *pf = &cur->pf;
            if (pf->ntab < DC_MAXTAB && xr_attr(&x, "position", v, sizeof v) && largo_tw(v, &t)) {
                struct dc_tab *tb = &pf->tab[pf->ntab++]; tb->pos = (int16_t)t; tb->tipo = DCT_IZQ; tb->relleno = DCR_NADA;
                if (xr_attr(&x, "type", v, sizeof v)) tb->tipo = (uint8_t)(igual(v, "center") ? DCT_CENTRO : igual(v, "right") ? DCT_DER : igual(v, "char") ? DCT_DECIMAL : DCT_IZQ);
                char ls[24]; ls[0] = 0; int estilo_l = xr_attr(&x, "leader-style", ls, sizeof ls) && !igual(ls, "none");
                if (estilo_l && xr_attr(&x, "leader-text", v, sizeof v) && v[0] && v[0] != ' ') tb->relleno = (uint8_t)(v[0] == '.' ? DCR_PUNTOS : v[0] == '-' ? DCR_GUIONES : DCR_RAYA);   /* el caracter manda */
                else if (estilo_l) tb->relleno = (uint8_t)(igual(ls, "dotted") ? DCR_PUNTOS : (igual(ls, "dash") || igual(ls, "long-dash")) ? DCR_GUIONES : DCR_RAYA);
            }
        } else if (igual(x.tag, "list-level-style-bullet")) { if (xr_attr(&x, "level", v, sizeof v) && igual(v, "1")) cur->lista = 1; }
        else if (igual(x.tag, "list-level-style-number")) { if (xr_attr(&x, "level", v, sizeof v) && igual(v, "1")) { cur->lista = 2; if (xr_attr(&x, "num-format", v, sizeof v) && !v[0]) cur->lista = 1; } }
    }
}
/* parrafo: el formato de letra solo de los estilos automaticos (el de "Titulo 1" o "Cita" ya lo pone el estilo del parrafo) */
static void ost_resuelve(struct odt *o, const char *nom, struct dc_atr *f, int *estilo, int *alin, struct dc_pfmt *pf)
{
    for (int prof = 0; prof < 16 && nom && nom[0]; prof++) {
        struct ost *e = ost_busca(o, nom); if (!e) return;
        if (pf && !e->comun && e->estilo < 0) {                         /* SOMA_439_PARRAFO: el formato de parrafo de los estilos automaticos */
            const struct dc_pfmt *q = &e->pf; uint8_t nuevo = (uint8_t)(q->pon & ~pf->pon);
            if (nuevo & DCP_IZQ) pf->izq = q->izq;
            if (nuevo & DCP_DER) pf->der = q->der;
            if (nuevo & DCP_PRI) pf->pri = q->pri;
            if (nuevo & DCP_ANTES) pf->antes = q->antes;
            if (nuevo & DCP_DESPUES) pf->despues = q->despues;
            if (nuevo & DCP_INTER) { pf->inter_modo = q->inter_modo; pf->inter = q->inter; }
            pf->pon |= nuevo; pf->marcas |= q->marcas;
            if (!pf->ntab && q->ntab) { pf->ntab = q->ntab; for (uint32_t k = 0; k < q->ntab; k++) pf->tab[k] = q->tab[k]; }
        }
        if (f && (!estilo || (!e->comun && e->estilo < 0))) {      /* SOMA_431_FORMATO: lo del hijo manda sobre el padre */
            f->fl |= e->a.fl;
            if (!f->fuente) f->fuente = e->a.fuente;
            if (!f->tam) f->tam = e->a.tam;
            if (!f->color) f->color = e->a.color;
            if (!f->fondo) f->fondo = e->a.fondo;
        }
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
/* SOMA_440_PAGINA: la pagina maestra y su numero que pide un estilo de parrafo (o sus padres) */
static void ost_maestra(struct odt *o, const char *nom, const char **maestra, int32_t *num_pag)
{
    for (int prof = 0; prof < 16 && nom && nom[0]; prof++) {
        struct ost *e = ost_busca(o, nom); if (!e) return;
        if (!*maestra && e->maestra[0]) *maestra = e->maestra;
        if (*num_pag < 0 && e->num_pag >= 0) *num_pag = e->num_pag;
        nom = e->padre;
    }
}
/* los parrafos (y listas) de content.xml (cuerpo: desde <office:text>) o de un encabezado o pie de styles.xml (todo el trozo).
 * maestra / num_pag: los del primer parrafo */
static void odt_parrafos(struct dc_doc *d, struct odt *o, const char *xml, uint32_t ini, uint32_t len, int cuerpo, char *t, const char **maestra, int32_t *num_pag)
{
    struct xr x; zero(&x, sizeof x); x.s = xml; x.n = len; x.p = ini;
    /* pila de spans (formato) y de listas (tipo) */
    struct dc_atr fs[32]; uint16_t fid[32]; int nf = 0;   /* SOMA_431_FORMATO: el atributo y su numero en d */ int listas[16]; int nl = 0;
    int en_cuerpo = !cuerpo, en_p = 0, salta = 0, esp = 1, primero = 1, campo = 0; char v[64];
    /* SOMA_444_TABLAS: la tabla de fuera (las de dentro se aplanan en su celda) */
    int tb_prof = 0, tb_fila = -1, tb_col = -1, tc_pars = 0, tc_rep = 1, tb_cab = 0, b_dentro = 0, b_fuera = 0; uint16_t tb_id = 0; uint32_t tc_fondo = 0;
    struct dc_tbl tdef; zero(&tdef, sizeof tdef);
#define CELDA_VACIA(F, C) do { int hecho_ = 1; if (primero) primero = 0; else if (nuevo_par(d, DCE_NORMAL, DCA_IZQ)) hecho_ = 0; if (!hecho_) break; struct dc_par *cq = &d->p[d->np - 1]; \
        cq->estilo = DCE_NORMAL; cq->alin = DCA_IZQ; zero(&cq->pf, sizeof cq->pf); cq->tabla = tb_id; cq->fila = (uint16_t)(F); cq->col = (uint8_t)(C); cq->fondo = tc_fondo; } while (0)
    for (;;) {
        if (en_p && !salta && !campo) {                           /* el texto hasta la siguiente etiqueta */
            uint32_t a = x.p; while (x.p < x.n && x.s[x.p] != '<') x.p++;
            if (x.p > a) { uint16_t f = nf ? fid[nf - 1] : 0; uint32_t k = odt_trozo(x.s + a, x.p - a, t, 64 * 1024, &esp); if (k) pon_txt(d, t, k, f); }
        }
        if (!xr_sig(&x)) break;
        const char *g = x.tag;
        if (!en_cuerpo) { if (igual(g, "text") && !x.cierra && !x.vacia) en_cuerpo = 1; continue; }
        if (cuerpo && igual(g, "text") && x.cierra) break;
        if (salta) { if (igual(g, "note-body") || igual(g, "tracked-changes") || igual(g, "annotation")) salta += x.cierra ? -1 : (x.vacia ? 0 : 1); continue; }
        if (!x.cierra && !x.vacia && (igual(g, "note-body") || igual(g, "tracked-changes") || igual(g, "annotation"))) { salta = 1; continue; }
        if (campo) { if (x.cierra && (igual(g, "page-number") || igual(g, "page-count"))) campo = 0; continue; }   /* SOMA_440_PAGINA: lo de dentro de un campo, fuera */
        if (igual(g, "table") && !en_p) {                               /* SOMA_444_TABLAS */
            if (x.vacia) continue;
            if (!x.cierra) { if (++tb_prof == 1) { zero(&tdef, sizeof tdef); tb_id = 0; tb_fila = -1; tb_cab = 0; b_dentro = b_fuera = 0; } continue; }
            if (tb_prof == 1 && tb_id) d->tb[tb_id - 1].marcas = (uint8_t)((tb_cab ? DCT_CAB : 0) | (b_dentro ? DCB_TODOS : b_fuera ? DCB_FUERA : DCB_NADA));
            if (tb_prof > 0 && --tb_prof == 0) tb_id = 0;
            continue;
        }
        if (tb_prof == 1 && !en_p) {
            if (igual(g, "table-column") && !x.cierra && !tb_id) {
                int rep = xr_attr(&x, "number-columns-repeated", v, sizeof v) ? num(v) : 1; int32_t w = 0;
                if (xr_attr(&x, "style-name", v, sizeof v)) { struct ost *e = ost_busca(o, v); if (e) w = e->ancho_col; }
                if (w < DC_COL_MIN) w = w <= 0 ? 2268 : DC_COL_MIN;
                if (w > DC_MAXMED) w = DC_MAXMED;
                for (int k = 0; k < rep && tdef.ncol < DC_MAXCOL; k++) tdef.ancho[tdef.ncol++] = (uint16_t)w;
                continue;
            }
            if (igual(g, "table-header-rows")) { if (!x.cierra && !x.vacia) tb_cab = 1; continue; }
            if (igual(g, "table-row")) {
                if (!x.cierra) {
                    if (!tb_id) { if (!tdef.ncol) { tdef.ncol = 1; tdef.ancho[0] = 9000; } tb_id = (uint16_t)dc_tabla_def(d, &tdef); }
                    tb_fila++; tb_col = -1; if (tb_fila > 65000) tb_id = 0;
                    if (x.vacia && tb_id) { uint32_t nc = d->tb[tb_id - 1].ncol; tc_fondo = 0; while (tb_col + 1 < (int)nc) { tb_col++; CELDA_VACIA(tb_fila, tb_col); } }
                } else if (tb_id) { uint32_t nc = d->tb[tb_id - 1].ncol; tc_fondo = 0; while (tb_col + 1 < (int)nc) { tb_col++; CELDA_VACIA(tb_fila, tb_col); } }
                continue;
            }
            if ((igual(g, "table-cell") || igual(g, "covered-table-cell")) && tb_id) {
                uint32_t nc = d->tb[tb_id - 1].ncol;
                if (!x.cierra) {
                    if (tb_col + 1 < (int)nc) tb_col++;
                    tc_pars = 0; tc_fondo = 0; tc_rep = xr_attr(&x, "number-columns-repeated", v, sizeof v) ? num(v) : 1; if (tc_rep < 1) tc_rep = 1;
                    if (xr_attr(&x, "style-name", v, sizeof v)) {
                        struct ost *e = ost_busca(o, v);
                        if (e) { tc_fondo = e->fondo_celda; unsigned bb = e->bordes;
                            if (bb) b_fuera = 1;
                            if (((bb & 1) && tb_col > 0) || ((bb & 4) && tb_fila > 0) || ((bb & 2) && tb_col + 1 < (int)nc)) b_dentro = 1; }
                    }
                    if (x.vacia) { CELDA_VACIA(tb_fila, tb_col); for (int k = 1; k < tc_rep && tb_col + 1 < (int)nc; k++) { tb_col++; CELDA_VACIA(tb_fila, tb_col); } }
                    continue;
                }
                if (!tc_pars) CELDA_VACIA(tb_fila, tb_col);
                for (int k = 1; k < tc_rep && tb_col + 1 < (int)nc; k++) { tb_col++; CELDA_VACIA(tb_fila, tb_col); }
                continue;
            }
        }
        if (igual(g, "list")) {
            if (x.cierra) { if (nl) nl--; continue; }
            int tipo = nl ? listas[nl - 1] : 1;
            if (xr_attr(&x, "style-name", v, sizeof v)) { struct ost *e = ost_busca(o, v); if (e && e->lista) tipo = e->lista; }
            if (nl < 16) listas[nl++] = tipo;
            continue;
        }
        if (igual(g, "p") || igual(g, "h")) {
            if (x.cierra) { en_p = 0; nf = 0; continue; }
            int estilo = -1, alin = -1; struct dc_atr f; zero(&f, sizeof f);
            if (igual(g, "h")) { estilo = xr_attr(&x, "outline-level", v, sizeof v) ? (v[0] == '1' && !v[1] ? DCE_T1 : v[0] == '2' ? DCE_T2 : DCE_T3) : DCE_T1; }
            struct dc_pfmt pf; zero(&pf, sizeof pf);
            if (xr_attr(&x, "style-name", v, sizeof v)) { ost_resuelve(o, v, &f, &estilo, &alin, &pf); if (primero && maestra) ost_maestra(o, v, maestra, num_pag); }
            for (uint32_t k = 0; k < pf.ntab; k++) { int32_t tt = pf.tab[k].pos + ((pf.pon & DCP_IZQ) ? pf.izq : 0); pf.tab[k].pos = (int16_t)(tt < 0 ? 0 : tt); }   /* desde la sangria -> desde el margen */
            dc_pfmt_norma(&pf);
            if (nl && estilo < 0) estilo = listas[nl - 1] == 2 ? DCE_NUMERADA : DCE_VINETA;
            if (estilo < 0) estilo = DCE_NORMAL;
            if (alin < 0) alin = DCA_IZQ;
            if (primero) primero = 0; else if (nuevo_par(d, DCE_NORMAL, DCA_IZQ)) break;
            d->p[d->np - 1].estilo = (uint8_t)estilo; d->p[d->np - 1].alin = (uint8_t)alin; d->p[d->np - 1].pf = pf;
            {   struct dc_par *cq = &d->p[d->np - 1];                      /* SOMA_444_TABLAS: su celda (o fuera de las tablas) */
                if (tb_prof && tb_id && tb_col >= 0) { cq->tabla = tb_id; cq->fila = (uint16_t)tb_fila; cq->col = (uint8_t)tb_col; cq->fondo = tc_fondo; tc_pars++; }
                else { cq->tabla = 0; cq->fila = 0; cq->col = 0; cq->fondo = 0; } }
            dc_atr_norma(&f); fs[0] = f; fid[0] = dc_atr_id(d, &f); nf = 1; esp = 1;
            en_p = !x.vacia;
            continue;
        }
        if (!en_p) continue;
        if (igual(g, "span")) {
            if (x.cierra) { if (nf > 1) nf--; continue; }
            if (x.vacia) continue;
            struct dc_atr f; zero(&f, sizeof f);
            if (xr_attr(&x, "style-name", v, sizeof v)) ost_resuelve(o, v, &f, 0, 0, 0);
            if (nf) { struct dc_atr pa = fs[nf - 1]; pa.fl |= f.fl; if (f.fuente) pa.fuente = f.fuente; if (f.tam) pa.tam = f.tam; if (f.color) pa.color = f.color; if (f.fondo) pa.fondo = f.fondo; f = pa; }
            dc_atr_norma(&f);
            if (nf < 32) { fs[nf] = f; fid[nf] = dc_atr_id(d, &f); nf++; }
            continue;
        }
        if (x.cierra) continue;
        uint16_t f = nf ? fid[nf - 1] : 0;
        if (igual(g, "page-number") || igual(g, "page-count")) { pon_txt(d, igual(g, "page-number") ? DC_CAMPO_PAG : DC_CAMPO_NPAG, 3, f); esp = 0; campo = !x.vacia; }
        else if (igual(g, "s")) { uint32_t k = 1; if (xr_attr(&x, "c", v, sizeof v)) { k = 0; for (char *z = v; *z >= '0' && *z <= '9'; z++) k = k * 10 + (uint32_t)(*z - '0'); if (k > 1000) k = 1000; } while (k--) pon_txt(d, " ", 1, f); esp = 1; }
        else if (igual(g, "tab")) { pon_txt(d, "\t", 1, f); esp = 1; }
        else if (igual(g, "line-break")) { pon_txt(d, " ", 1, f); esp = 1; }
    }
#undef CELDA_VACIA
    tablas_fuera(d);                                                  /* SOMA_444_TABLAS */
}
/* SOMA_440_PAGINA: las paginas de styles.xml: los diseños (tamano, margenes, alto del encabezado y del pie) y las paginas maestras
 * (su diseño, la siguiente y donde estan sus encabezados y pies) */
#define OPAG_MAX 16
struct olay { char nom[48]; int32_t w, h, mt, mb, ml, mr, z_h[2]; };
struct omaestra { char nom[48], lay[48], sig[48]; uint32_t ini[DCZ_N], fin[DCZ_N]; uint8_t hay[DCZ_N]; };
struct opag { struct olay l[OPAG_MAX]; struct omaestra m[OPAG_MAX]; uint32_t nl, nm; };
static void odt_paginas(struct opag *o, const char *s, uint32_t n)
{
    struct xr x; zero(&x, sizeof x); x.s = s; x.n = n;
    struct olay *L = 0; struct omaestra *M = 0; int sub = -1, zona = -1; char v[64]; int32_t t;
    while (xr_sig(&x)) {
        const char *g = x.tag;
        if (igual(g, "page-layout")) {
            L = 0; if (x.cierra || x.vacia || o->nl >= OPAG_MAX || !xr_attr(&x, "name", v, sizeof v)) continue;
            L = &o->l[o->nl++]; zero(L, sizeof *L); cpy(L->nom, sizeof L->nom, v); L->w = L->h = L->mt = L->mb = L->ml = L->mr = -1; continue;
        }
        if (L && !x.cierra && igual(g, "page-layout-properties")) {
            if (xr_attr(&x, "page-width", v, sizeof v) && largo_tw(v, &t)) L->w = t;
            if (xr_attr(&x, "page-height", v, sizeof v) && largo_tw(v, &t)) L->h = t;
            if (xr_attr(&x, "margin", v, sizeof v) && largo_tw(v, &t)) L->mt = L->mb = L->ml = L->mr = t;
            if (xr_attr(&x, "margin-top", v, sizeof v) && largo_tw(v, &t)) L->mt = t;
            if (xr_attr(&x, "margin-bottom", v, sizeof v) && largo_tw(v, &t)) L->mb = t;
            if (xr_attr(&x, "margin-left", v, sizeof v) && largo_tw(v, &t)) L->ml = t;
            if (xr_attr(&x, "margin-right", v, sizeof v) && largo_tw(v, &t)) L->mr = t;
            continue;
        }
        if (L && (igual(g, "header-style") || igual(g, "footer-style"))) { sub = x.cierra || x.vacia ? -1 : igual(g, "footer-style"); continue; }
        if (L && sub >= 0 && !x.cierra && igual(g, "header-footer-properties")) {
            if ((xr_attr(&x, "min-height", v, sizeof v) || xr_attr(&x, "height", v, sizeof v)) && largo_tw(v, &t)) L->z_h[sub] = t < 0 ? 0 : t;
            continue;
        }
        if (igual(g, "master-page")) {
            M = 0; zona = -1; if (x.cierra || o->nm >= OPAG_MAX || !xr_attr(&x, "name", v, sizeof v)) continue;
            M = &o->m[o->nm++]; zero(M, sizeof *M); cpy(M->nom, sizeof M->nom, v);
            if (xr_attr(&x, "page-layout-name", v, sizeof v)) cpy(M->lay, sizeof M->lay, v);
            if (xr_attr(&x, "next-style-name", v, sizeof v)) cpy(M->sig, sizeof M->sig, v);
            if (x.vacia) M = 0;
            continue;
        }
        if (!M) continue;
        int z = igual(g, "header") ? DCZ_CAB : igual(g, "footer") ? DCZ_PIE : igual(g, "header-first") ? DCZ_CAB1 : igual(g, "footer-first") ? DCZ_PIE1 : -1;
        if (z < 0) continue;
        if (!x.cierra) {
            if (zona >= 0) continue;
            if (xr_attr(&x, "display", v, sizeof v) && igual(v, "false")) continue;
            M->hay[z] = 1; M->ini[z] = M->fin[z] = x.p;
            if (!x.vacia) zona = z;
        } else if (zona == z) {
            const char *lt = x.attr; while (lt > x.s && *lt != '<') lt--;
            M->fin[z] = (uint32_t)(lt - x.s); zona = -1;
        }
    }
}
static struct omaestra *maestra_busca(struct opag *o, const char *nom) { for (uint32_t i = 0; nom && i < o->nm; i++) if (igual(o->m[i].nom, nom)) return &o->m[i]; return 0; }
static struct olay *lay_busca(struct opag *o, const char *nom) { for (uint32_t i = 0; nom && i < o->nl; i++) if (igual(o->l[i].nom, nom)) return &o->l[i]; return 0; }
static int lee_odt(struct dc_doc *d, const uint8_t *s, uint32_t n, char *err, uint32_t cap)
{
    uint32_t len = 0; uint8_t *xml = zr_lee(s, n, "content.xml", &len);
    if (!xml) { cpy(err, cap, "No es un ODT (falta content.xml) o est\303\241 cifrado."); return -1; }
    struct odt o; zero(&o, sizeof o);
    o.e = (struct ost *)hj_alloc(OST_MAX * (uint32_t)sizeof *o.e);
    char *t = (char *)hj_alloc(64 * 1024);
    if (!o.e || !t) { hj_free(xml); if (o.e) hj_free(o.e); if (t) hj_free(t); cpy(err, cap, "Sin memoria."); return -2; }
    uint32_t slen = 0; uint8_t *sty = zr_lee(s, n, "styles.xml", &slen);
    if (sty) odt_estilos(&o, (const char *)sty, slen, 1);
    odt_estilos(&o, (const char *)xml, len, 0);
    const char *maestra = 0; int32_t num_pag = -1;
    odt_parrafos(d, &o, (const char *)xml, 0, len, 1, t, &maestra, &num_pag);
    /* SOMA_440_PAGINA: la pagina: la maestra del primer parrafo (si tiene otra siguiente, es la de la primera pagina) o "Standard" */
    struct opag *pg = sty ? (struct opag *)hj_alloc((uint32_t)sizeof *pg) : 0;
    if (pg) {
        zero(pg, sizeof *pg); odt_paginas(pg, (const char *)sty, slen);
        struct omaestra *m1 = maestra_busca(pg, maestra), *mm = m1;
        if (m1 && m1->sig[0] && !igual(m1->sig, m1->nom) && maestra_busca(pg, m1->sig)) mm = maestra_busca(pg, m1->sig); else m1 = 0;
        if (!mm) mm = maestra_busca(pg, "Standard");
        if (!mm && pg->nm) mm = &pg->m[0];
        struct olay *L = mm ? lay_busca(pg, mm->lay) : 0;
        if (mm && L) {
            struct dc_pag g; dc_pag_defecto(&g);
            if (L->w > 0) g.ancho = (uint16_t)(L->w > DC_MAXMED ? DC_MAXMED : L->w);
            if (L->h > 0) g.alto = (uint16_t)(L->h > DC_MAXMED ? DC_MAXMED : L->h);
            if (L->ml >= 0) g.izq = (uint16_t)(L->ml > DC_MAXMED ? DC_MAXMED : L->ml);
            if (L->mr >= 0) g.der = (uint16_t)(L->mr > DC_MAXMED ? DC_MAXMED : L->mr);
            int32_t mt = L->mt >= 0 ? L->mt : 1134, mb = L->mb >= 0 ? L->mb : 1134;
            int32_t sup = mt + (mm->hay[DCZ_CAB] ? L->z_h[0] : 0), inf = mb + (mm->hay[DCZ_PIE] ? L->z_h[1] : 0);   /* la separacion va dentro */
            g.sup = (uint16_t)(sup > DC_MAXMED ? DC_MAXMED : sup); g.inf = (uint16_t)(inf > DC_MAXMED ? DC_MAXMED : inf);
            g.cab = (uint16_t)(mm->hay[DCZ_CAB] ? (mt > DC_MAXMED ? DC_MAXMED : mt) : 708); g.pie = (uint16_t)(mm->hay[DCZ_PIE] ? (mb > DC_MAXMED ? DC_MAXMED : mb) : 708);
            if (num_pag > 0) g.inicio = (uint16_t)(num_pag > 9999 ? 9999 : num_pag);
            if (m1 || mm->hay[DCZ_CAB1] || mm->hay[DCZ_PIE1]) g.marcas |= DCG_PRIMERA;
            dc_pag_pon(d, &g);
            /* los encabezados y pies, con los estilos de styles.xml (los suyos automaticos incluidos) */
            struct odt oz; zero(&oz, sizeof oz); oz.e = (struct ost *)hj_alloc(OST_MAX * (uint32_t)sizeof *oz.e);
            if (oz.e) {
                odt_estilos(&oz, (const char *)sty, slen, 2);
                for (int z = 0; z < DCZ_N; z++) {
                    struct omaestra *q = mm; int zz = z;
                    if (z >= DCZ_CAB1) { if (m1) { q = m1; zz = z - 2; } else if (!mm->hay[z]) continue; }
                    if (!q->hay[zz] || q->fin[zz] <= q->ini[zz]) continue;
                    struct dc_doc *zd = dc_zona(d, z, 1);
                    if (zd) odt_parrafos(zd, &oz, (const char *)sty, q->ini[zz], q->fin[zz], 0, t, 0, 0);
                    if (zd && dc_zona_vacia(zd)) dc_zona_quita(d, z);
                }
                hj_free(oz.e);
            }
        }
        hj_free(pg);
    }
    if (sty) hj_free(sty);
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
