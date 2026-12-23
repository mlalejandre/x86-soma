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

/* SOMA_1060_CAMBIOS: quien y cuando ("SOMA" es quien usa SOMA) -> la revision + 1. Solo en el cuerpo (los encabezados y las notas se leen con todo aceptado) */
static uint16_t rev_de(struct dc_doc *d, const char *au, const char *fe)
{
    char f[24]; cpy(f, sizeof f, fe); uint32_t n = 0; while (f[n]) n++;
    if (n == 19 && f[10] == 'T') { f[19] = 'Z'; f[20] = 0; } else if (n > 20 && f[19] == '.') { f[19] = 'Z'; f[20] = 0; }   /* LibreOffice: con fracciones y sin la Z */
    return (uint16_t)(dc_rev_nueva(d, igual(au, "SOMA") ? "" : au, f) + 1);
}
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
    { int k = fx_busca(v); if (k >= 0 && !DCL_X_REPITE(k)) return DCL_X0 + k; }   /* SOMA_517_FUENTES: las familias anadidas, por su nombre */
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
    if (baja(v[0]) == 't' && baja(v[1]) == 'o' && baja(v[2]) == 'c') {   /* SOMA_456_INDICE: "TOC1", "toc 2"; "TOC Heading" (el titulo del indice), normal */
        const char *z = v + 3; while (*z == ' ') z++;
        if (*z == '1') return DCE_IND1;
        if (*z == '2') return DCE_IND2;
        if (*z >= '3' && *z <= '9') return DCE_IND3;
        return -1;
    }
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
struct docx_ctx { struct dc_marca *mar; uint32_t nmar;               /* SOMA_456_INDICE: las marcas de los titulos */
                  struct numdef *nd; uint32_t nn; int abs_bullet[256]; struct dst *de; uint32_t nde; char *t;
                  const uint8_t *zip; uint32_t nzip; const char *rels; uint32_t nrels; const char *dir;   /* SOMA_445_IMAGENES: el ZIP y las relaciones de la parte */
                  int32_t *fn_id; uint32_t fn_cap;                    /* SOMA_459_NOTAS: el id (en footnotes.xml) de cada nota del cuerpo */
                  int32_t *cm_id; uint32_t cm_cap; uint16_t cm_act; };   /* SOMA_934_COMENTARIOS: el w:id de cada comentario (en d->com) y el abierto (+1) */
static int docx_rel(const char *rels, uint32_t n, const char *id, char *ruta, uint32_t cap);
/* SOMA_455_VINCULOS: la direccion de un vinculo: su relacion (Target, tal cual) o la marca (#marca) */
static uint16_t docx_enl(const char *rels, uint32_t n, const char *id)
{
    if (!rels || !id[0]) return 0;
    struct xr x; zero(&x, sizeof x); x.s = rels; x.n = n; char v[DC_URL_MAX + 2];
    while (xr_sig(&x)) {
        if (x.cierra || !igual(x.tag, "Relationship") || !xr_attr(&x, "Id", v, sizeof v) || !igual(v, id) || !xr_attr(&x, "Target", v, sizeof v)) continue;
        return dc_url_id(v, sl(v));
    }
    return 0;
}
static uint16_t docx_ancla(const char *a) { char v[DC_URL_MAX + 2]; v[0] = '#'; cpy(v + 1, sizeof v - 1, a); return dc_url_id(v, sl(v)); }
static uint16_t instr_enl(const char *s)                             /* " HYPERLINK "https://..." \o ..." -> su direccion */
{
    while (*s == ' ') s++;
    static const char H[] = "HYPERLINK"; for (int k = 0; H[k]; k++) if (baja(s[k]) != baja(H[k])) return 0;
    s += 9; char v[DC_URL_MAX + 2]; uint32_t n = 0; int ancla = 0;
    while (*s) {
        while (*s == ' ') s++;
        if (s[0] == '\\' && baja(s[1]) == 'l') { ancla = 1; s += 2; continue; }
        if (s[0] == '\\') { s += 2; while (*s == ' ') s++; if (*s == '"') { s++; while (*s && *s != '"') s++; if (*s) s++; } continue; }
        if (*s == '"') { s++; if (ancla) v[n++] = '#'; while (*s && *s != '"' && n + 1 < sizeof v) v[n++] = *s++; break; }
        if (*s) { if (ancla) v[n++] = '#'; while (*s && *s != ' ' && n + 1 < sizeof v) v[n++] = *s++; break; }
    }
    return n ? dc_url_id(v, n) : 0;
}
/* SOMA_445_IMAGENES: una imagen del ZIP (ruta) al final del documento, de ancho x alto twips (0: su tamano a 96 ppp) */
static void pon_img(struct dc_doc *d, const uint8_t *zip, uint32_t nzip, const char *ruta, int32_t ancho, int32_t alto, uint16_t f)
{
    uint32_t l = 0; uint8_t *b = zr_lee(zip, nzip, ruta, &l); if (!b) return;
    int k = dc_img_nueva(d, b, l, ancho, alto); hj_free(b);
    if (k >= 0) dc_inserta_img(d, dc_fin(d), k, f);
}
/* SOMA_459_NOTAS: una nota recien leida: sin el blanco del principio ni los parrafos vacios del final; sin tablas (su texto) */
static void nota_arregla(struct dc_doc *z)
{
    if (!z->np && dc_nuevo(z)) return;
    if (z->ntb) {
        struct dc_doc t; char *tx = (char *)hj_alloc(64 * 1024);
        if (tx && !dc_nuevo(&t)) { struct dc_pos a0 = { 0, 0 }; uint32_t m = dc_texto(z, a0, dc_fin(z), tx, 64 * 1024); for (uint32_t q = 0; q < m; q++) if (tx[q] == '\n' || tx[q] == '\t') tx[q] = ' '; dc_inserta(&t, a0, tx, m, 0); dc_libera(z); *z = t; }
        if (tx) hj_free(tx);
    }
    while (z->p[0].n && (z->p[0].t[0] == ' ' || z->p[0].t[0] == '\t')) { struct dc_pos a0 = { 0, 0 }, a1 = { 0, 1 }; dc_borra(z, a0, a1); }   /* (Word y LibreOffice ponen un tabulador detras del numero) */
    while (z->np > 1 && !z->p[z->np - 1].n) { struct dc_pos a0 = { z->np - 2, z->p[z->np - 2].n }, a1 = { z->np - 1, 0 }; dc_borra(z, a0, a1); }
}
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
static uint16_t enl_campo(const uint16_t *e, int n) { for (int k = (n > 8 ? 8 : n) - 1; k >= 0; k--) if (e[k]) return e[k]; return 0; }
static void docx_parrafos(struct dc_doc *d, const char *xml, uint32_t len, struct docx_ctx *c, struct docx_sec *sec)
{
    uint16_t act_ins = 0, act_del = 0, par_ins = 0, par_del = 0;      /* SOMA_1060_CAMBIOS: el w:ins y el w:del abiertos; los del fin de este parrafo */
    struct numdef *nd = c->nd; uint32_t nn = c->nn; struct dst *de = c->de; uint32_t nde = c->nde; char *t = c->t;
    enum { NMAX = 256 };
    struct xr x; zero(&x, sizeof x); x.s = xml; x.n = len;
    int en_p = 0, en_ppr = 0, en_rpr = 0, salta = 0; struct dc_atr ra; zero(&ra, sizeof ra); uint16_t f = 0;
    struct dc_pfmt ppf; zero(&ppf, sizeof ppf); uint32_t par0 = 0; int en_ppr_rpr = 0, br_pag = 0, salto_sig = 0;   /* SOMA_439_PARRAFO */ int estilo = DCE_NORMAL, alin = DCA_IZQ, hay_num = 0, num_id = 0;
    /* SOMA_440_PAGINA: la seccion y los campos (w:fldSimple; w:fldChar begin / instrText / separate / end, anidados) */
    struct docx_sec ts; zero(&ts, sizeof ts); int en_sec = 0;
    int fs_campo = 0, fs_puesto = 0, fs_en = 0; uint8_t fmodo[8]; uint16_t fini[8]; int nfld = 0; char instr[DC_URL_MAX + 64]; uint32_t ninstr = 0;   /* SOMA_455_VINCULOS: cabe un HYPERLINK largo */
    enum { FM_INSTR = 1, FM_FUERA, FM_DEJA };
    char v[64], pst[64];
    int primero = 1;
    char img_rid[64]; int32_t img_cx = 0, img_cy = 0; int en_drawing = 0; img_rid[0] = 0;   /* SOMA_445_IMAGENES */
    uint16_t hl = 0, fs_enl = 0, fld_enl[8] = { 0 };                 /* SOMA_455_VINCULOS: w:hyperlink, w:fldSimple y los campos HYPERLINK */
#define ENL_AHORA() (hl ? hl : fs_enl ? fs_enl : enl_campo(fld_enl, nfld))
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
        if (salta) { if (igual(g, "txbxContent") || igual(g, "Fallback")) salta += x.cierra ? -1 : (x.vacia ? 0 : 1); continue; }
        if (!x.cierra && !x.vacia && (igual(g, "txbxContent") || igual(g, "Fallback"))) { salta = 1; continue; }   /* cuadros de texto: fuera (SOMA_445_IMAGENES: los dibujos ya no, por sus imagenes) */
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
            en_p = 1; estilo = DCE_NORMAL; alin = DCA_IZQ; hay_num = 0; num_id = 0; pst[0] = 0; zero(&ppf, sizeof ppf); en_ppr_rpr = 0; par_ins = par_del = 0;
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
            d->p[d->np - 1].mins = par_ins; d->p[d->np - 1].mdel = par_del;   /* SOMA_1060_CAMBIOS */
            en_p = 0; continue;
        }
        if (igual(g, "pPr")) { en_ppr = !x.cierra && !x.vacia; continue; }
        if (en_ppr) {
            if (igual(g, "rPr") || igual(g, "pPrChange")) { en_ppr_rpr = !x.cierra && !x.vacia; continue; }   /* la letra de la marca o lo de antes de un cambio */
            if (en_ppr_rpr && d->rastreo == DC_REV_CRUDO && !x.cierra && (igual(g, "ins") || igual(g, "del") || igual(g, "moveTo") || igual(g, "moveFrom"))) {   /* SOMA_1060_CAMBIOS: su fin de parrafo */
                char au[DC_COM_AUTOR], fe[40]; if (!xr_attr(&x, "author", au, sizeof au)) au[0] = 0;
                if (!xr_attr(&x, "date", fe, sizeof fe)) fe[0] = 0;
                if (igual(g, "ins") || igual(g, "moveTo")) par_ins = rev_de(d, au, fe); else par_del = rev_de(d, au, fe);
                continue;
            }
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
        if (igual(g, "bookmarkStart") && !x.cierra && c->mar && c->nmar < 512 && d->np) {   /* SOMA_456_INDICE */
            struct dc_marca *mk = &c->mar[c->nmar]; if (xr_attr(&x, "name", mk->nom, sizeof mk->nom) && mk->nom[0]) { mk->p = d->np - 1; c->nmar++; }
            continue;
        }
        if (igual(g, "hyperlink")) {                                     /* SOMA_455_VINCULOS */
            if (x.cierra) { hl = 0; continue; }
            if (x.vacia) continue;
            hl = xr_attr(&x, "id", v, sizeof v) && v[0] ? docx_enl(c->rels, c->nrels, v) : 0;
            if (!hl) { char an[200]; if (xr_attr(&x, "anchor", an, sizeof an) && an[0]) hl = docx_ancla(an); }
            continue;
        }
        if (c->cm_id && (igual(g, "commentRangeStart") || igual(g, "commentRangeEnd")) && !x.cierra) {   /* SOMA_934_COMENTARIOS */
            char vi[16]; if (!xr_attr(&x, "id", vi, sizeof vi) || !vi[0]) continue;
            int32_t id = num(vi); int k = -1;
            for (uint32_t z = 0; z < d->ncom && z < c->cm_cap; z++) if (c->cm_id[z] == id) { k = (int)z; break; }
            if (igual(g, "commentRangeEnd")) { if (k >= 0 && c->cm_act == (uint16_t)(k + 1)) c->cm_act = 0; continue; }
            if (k < 0 && d->ncom < c->cm_cap) { k = dc_com_nuevo(d, "", 0, "", ""); if (k >= 0) c->cm_id[k] = id; }
            if (k >= 0) c->cm_act = (uint16_t)(k + 1);                  /* (uno dentro de otro: el de dentro) */
            continue;
        }
        if (d->rastreo == DC_REV_CRUDO && !en_rpr && (igual(g, "ins") || igual(g, "del") || igual(g, "moveTo") || igual(g, "moveFrom"))) {   /* SOMA_1060_CAMBIOS: lo de dentro, insertado o borrado (mover = borrar e insertar) */
            uint16_t *w = igual(g, "ins") || igual(g, "moveTo") ? &act_ins : &act_del;
            if (x.cierra) { *w = 0; continue; }
            if (x.vacia) continue;
            char au[DC_COM_AUTOR], fe[40]; if (!xr_attr(&x, "author", au, sizeof au)) au[0] = 0;
            if (!xr_attr(&x, "date", fe, sizeof fe)) fe[0] = 0;
            *w = rev_de(d, au, fe); continue;
        }
        if (igual(g, "r") && !x.cierra) { zero(&ra, sizeof ra); ra.enl = ENL_AHORA(); ra.com = c->cm_act; ra.ins = act_ins; ra.del = act_del; f = ra.enl || ra.com || ra.ins || ra.del ? dc_atr_id(d, &ra) : 0; continue; }   /* SOMA_934: y su comentario */
        if (igual(g, "footnoteReference") && !x.cierra && c->fn_id && d->np) {   /* SOMA_459_NOTAS: la llamada; su texto, al final (lee_docx) */
            char vi[16]; int k = xr_attr(&x, "id", vi, sizeof vi) && vi[0] != '-' ? dc_nota_nueva(d) : -1;
            if (k >= 0 && (uint32_t)k < c->fn_cap) { c->fn_id[k] = num(vi); struct dc_atr na = ra; na.fl &= (uint8_t)~(DCF_SUP | DCF_SUB); dc_inserta_nota(d, dc_fin(d), k, dc_atr_id(d, &na)); }
            continue;
        }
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
        /* SOMA_445_IMAGENES: w:drawing (wp:inline o wp:anchor) con wp:extent y a:blip r:embed; y las de VML (v:imagedata r:id) */
        if (igual(g, "drawing") || igual(g, "pict")) {
            if (x.vacia) continue;
            if (!x.cierra) { en_drawing++; img_rid[0] = 0; img_cx = img_cy = 0; continue; }
            if (en_drawing) en_drawing--;
            if (!en_drawing && img_rid[0] && c->rels && c->zip) {
                char ruta[200];
                if (docx_rel(c->rels, c->nrels, img_rid, ruta, sizeof ruta)) pon_img(d, c->zip, c->nzip, ruta, (int32_t)(((int64_t)img_cx + 317) / 635), (int32_t)(((int64_t)img_cy + 317) / 635), f);
            }
            img_rid[0] = 0; continue;
        }
        if (en_drawing && !x.cierra) {
            if (igual(g, "extent")) { char w[24]; int64_t a = 0, b2 = 0; if (xr_attr(&x, "cx", w, sizeof w)) for (char *z = w; *z >= '0' && *z <= '9' && a < 100000000000LL; z++) a = a * 10 + (*z - '0');
                                      if (xr_attr(&x, "cy", w, sizeof w)) for (char *z = w; *z >= '0' && *z <= '9' && b2 < 100000000000LL; z++) b2 = b2 * 10 + (*z - '0');
                                      img_cx = (int32_t)(a > 2000000000 ? 2000000000 : a); img_cy = (int32_t)(b2 > 2000000000 ? 2000000000 : b2); }
            else if (igual(g, "blip") && !img_rid[0]) { if (!xr_attr(&x, "embed", img_rid, sizeof img_rid)) img_rid[0] = 0; }
            else if (igual(g, "imagedata") && !img_rid[0]) { if (!xr_attr(&x, "id", img_rid, sizeof img_rid)) img_rid[0] = 0; }
        }
        if (en_drawing) continue;                                      /* lo demas del dibujo no es texto del parrafo */
        /* SOMA_440_PAGINA: campos */
        if (igual(g, "fldSimple")) {
            if (x.cierra) { if (fs_en && fs_campo && !fs_puesto) pon_txt(d, CAMPO_TXT[fs_campo], 3, f); fs_en = 0; fs_campo = 0; fs_enl = 0; continue; }
            char vi[DC_URL_MAX + 40];
            if (!xr_attr(&x, "instr", vi, sizeof vi)) vi[0] = 0;
            cpy(v, sizeof v, vi);
            int k = campo_instr(v);
            if (!x.vacia && !k) fs_enl = instr_enl(vi);                   /* SOMA_455_VINCULOS: HYPERLINK "direccion" */
            if (x.vacia) { if (k) pon_txt(d, CAMPO_TXT[k], 3, 0); continue; }
            fs_en = 1; fs_campo = k; fs_puesto = 0; continue;
        }
        if (igual(g, "fldChar") && !x.cierra) {
            char ty[16]; ty[0] = 0; (void)xr_attr(&x, "fldCharType", ty, sizeof ty);
            if (igual(ty, "begin")) { if (nfld < 8) { fmodo[nfld] = FM_INSTR; fini[nfld] = f; fld_enl[nfld] = 0; } nfld++; ninstr = 0; instr[0] = 0; }   /* el campo, con la letra de su principio */
            else if (igual(ty, "separate") && nfld > 0) {
                if (nfld <= 8 && fmodo[nfld - 1] == FM_INSTR) fld_enl[nfld - 1] = instr_enl(instr);   /* SOMA_455_VINCULOS: lo de detras, con su direccion */
                if (nfld <= 8 && fmodo[nfld - 1] == FM_INSTR) { int k = campo_instr(instr); fmodo[nfld - 1] = k ? FM_FUERA : FM_DEJA; if (k) { int fuera = 0; for (int q = 0; q < nfld - 1 && q < 8; q++) if (fmodo[q] != FM_DEJA) fuera = 1; if (!fuera) pon_txt(d, CAMPO_TXT[k], 3, fini[nfld - 1]); } }
            }
            else if (igual(ty, "end") && nfld > 0) {
                if (nfld <= 8 && fmodo[nfld - 1] == FM_INSTR) { int k = campo_instr(instr); int fuera = 0; for (int q = 0; q < nfld - 1 && q < 8; q++) if (fmodo[q] != FM_DEJA) fuera = 1; if (k && !fuera) pon_txt(d, CAMPO_TXT[k], 3, fini[nfld - 1]); }
                if (nfld <= 8) fld_enl[nfld - 1] = 0;
                nfld--; ninstr = 0; instr[0] = 0;
            }
            continue;
        }
        if (igual(g, "instrText") && !x.cierra && !x.vacia) {
            uint32_t k = xr_texto(&x, "instrText", t, DC_URL_MAX + 64);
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
        else if (act_del && igual(g, "delText") && !x.vacia) { uint32_t k = xr_texto(&x, "delText", t, DC_MAXN); pon_txt(d, t, k, f); }   /* SOMA_1060_CAMBIOS */
        else if (igual(g, "tab")) pon_txt(d, "\t", 1, f);
        else if (igual(g, "br") && xr_attr(&x, "type", v, sizeof v) && igual(v, "page")) br_pag = 1;   /* SOMA_439_PARRAFO: lo que siga, en otra pagina */
        else if (igual(g, "br") || igual(g, "cr")) pon_txt(d, " ", 1, f);
        else if (igual(g, "noBreakHyphen")) pon_txt(d, "-", 1, f);
        else if (igual(g, "sym")) pon_txt(d, "?", 1, f);
    }
#undef CELDA_VACIA
#undef ENL_AHORA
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
/* SOMA_934_COMENTARIOS: el texto, el autor y la fecha de cada comentario del cuerpo (word/comments.xml: sus parrafos, una linea
 * cada uno) y si esta resuelto (word/commentsExtended.xml: w15:done del w14:paraId de su ultimo parrafo) */
static void docx_comentarios(struct dc_doc *d, const uint8_t *s, uint32_t n, const int32_t *ids)
{
    if (!d->ncom) return;
    uint32_t cl = 0; uint8_t *cx = zr_lee(s, n, "word/comments.xml", &cl);
    uint32_t el = 0; uint8_t *ex = zr_lee(s, n, "word/commentsExtended.xml", &el);
    char *t = (char *)hj_alloc(DC_COM_TXT + 1), *w = (char *)hj_alloc(DC_COM_TXT + 1);
    uint32_t *pid = (uint32_t *)hj_alloc(d->ncom * 4u);                 /* el paraId del ultimo parrafo de cada uno */
    if (cx && t && w && pid) {
        for (uint32_t k = 0; k < d->ncom; k++) pid[k] = 0;
        struct xr x; zero(&x, sizeof x); x.s = (const char *)cx; x.n = cl;
        int k = -1; uint32_t nt = 0, pars = 0; char au[DC_COM_AUTOR], fe[24], v[64];
        while (xr_sig(&x)) {
            if (igual(x.tag, "comment")) {
                if (x.cierra) { if (k >= 0) { dc_com_texto(d, k, t, nt); dc_com_meta(d, k, au, fe); } k = -1; continue; }
                if (x.vacia) continue;
                char vi[16]; k = -1; nt = 0; pars = 0;
                if (xr_attr(&x, "id", vi, sizeof vi) && vi[0]) { int32_t id = num(vi); for (uint32_t z = 0; z < d->ncom; z++) if (ids[z] == id) { k = (int)z; break; } }
                if (!xr_attr(&x, "author", au, sizeof au)) au[0] = 0;
                if (!xr_attr(&x, "date", fe, sizeof fe)) fe[0] = 0;
                continue;
            }
            if (k < 0 || x.cierra) continue;
            if (igual(x.tag, "p")) {
                if (pars++ && nt < DC_COM_TXT) t[nt++] = '\n';
                if (xr_attr(&x, "paraId", v, sizeof v)) { uint32_t h = 0; for (int q = 0; v[q]; q++) { char ch = v[q]; h = h << 4 | (uint32_t)(ch >= '0' && ch <= '9' ? ch - '0' : ch >= 'A' && ch <= 'F' ? ch - 'A' + 10 : ch >= 'a' && ch <= 'f' ? ch - 'a' + 10 : 0); } pid[k] = h; }
                continue;
            }
            if (igual(x.tag, "t") && !x.vacia) { uint32_t m = xr_texto(&x, "t", w, DC_COM_TXT); for (uint32_t q = 0; q < m && nt < DC_COM_TXT; q++) t[nt++] = w[q]; }
            else if (igual(x.tag, "tab") && nt < DC_COM_TXT) t[nt++] = '\t';
            else if ((igual(x.tag, "br") || igual(x.tag, "cr")) && nt < DC_COM_TXT) t[nt++] = '\n';
        }
        if (ex) {
            struct xr y; zero(&y, sizeof y); y.s = (const char *)ex; y.n = el;
            while (xr_sig(&y)) {
                if (y.cierra || !igual(y.tag, "commentEx") || !xr_attr(&y, "paraId", v, sizeof v)) continue;
                uint32_t h = 0; for (int q = 0; v[q]; q++) { char ch = v[q]; h = h << 4 | (uint32_t)(ch >= '0' && ch <= '9' ? ch - '0' : ch >= 'A' && ch <= 'F' ? ch - 'A' + 10 : ch >= 'a' && ch <= 'f' ? ch - 'a' + 10 : 0); }
                char dn[8]; int hecho = xr_attr(&y, "done", dn, sizeof dn) && dn[0] == '1';
                for (uint32_t z = 0; z < d->ncom; z++) if (pid[z] && pid[z] == h) d->com[z].hecho = (uint8_t)hecho;
            }
        }
    }
    if (cx) hj_free(cx);
    if (ex) hj_free(ex);
    if (t) hj_free(t);
    if (w) hj_free(w);
    if (pid) hj_free(pid);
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
    uint32_t rl = 0; uint8_t *rels = zr_lee(s, n, "word/_rels/document.xml.rels", &rl);   /* SOMA_445_IMAGENES: para las imagenes */
    c.zip = s; c.nzip = n; c.rels = (const char *)rels; c.nrels = rl;
    c.mar = (struct dc_marca *)hj_alloc(512u * (uint32_t)sizeof *c.mar); c.nmar = 0;   /* SOMA_456_INDICE */
    c.fn_cap = DC_NOTA_MAX; c.fn_id = (int32_t *)hj_alloc(c.fn_cap * 4u); if (!c.fn_id) c.fn_cap = 0;   /* SOMA_459_NOTAS */
    c.cm_cap = DC_COM_MAX; c.cm_id = (int32_t *)hj_alloc(c.cm_cap * 4u); if (!c.cm_id) c.cm_cap = 0;   /* SOMA_934_COMENTARIOS */
    {   uint32_t sl_ = 0; uint8_t *st = zr_lee(s, n, "word/settings.xml", &sl_);   /* SOMA_1060_CAMBIOS: sigue marcando lo que se edite */
        if (st) { struct xr y; zero(&y, sizeof y); y.s = (const char *)st; y.n = sl_; while (xr_sig(&y)) if (igual(y.tag, "trackRevisions") && !y.cierra) d->marcar = (uint8_t)on_val(&y); hj_free(st); } }
    d->rastreo = DC_REV_CRUDO;
    docx_parrafos(d, (const char *)xml, len, &c, &sec);
    d->rastreo = 0;
    hj_free(xml);
    if (c.cm_id) { docx_comentarios(d, s, n, c.cm_id); hj_free(c.cm_id); c.cm_id = 0; c.cm_cap = 0; } c.cm_act = 0;   /* (los encabezados, pies y notas, sin comentarios) */
    if (c.fn_id && d->nnota) {                                          /* SOMA_459_NOTAS: el texto de cada nota, de word/footnotes.xml */
        uint32_t fl = 0, frl = 0; uint8_t *fx = zr_lee(s, n, "word/footnotes.xml", &fl), *fr = zr_lee(s, n, "word/_rels/footnotes.xml.rels", &frl);
        uint32_t nnota = d->nnota; int32_t *ids = c.fn_id; c.fn_id = 0;
        const char *r0 = c.rels; uint32_t nr0 = c.nrels; c.rels = (const char *)fr; c.nrels = frl; struct dc_marca *m0 = c.mar; c.mar = 0;
        for (uint32_t k = 0; fx && k < nnota; k++) {
            struct xr x; zero(&x, sizeof x); x.s = (const char *)fx; x.n = fl; uint32_t ini = 0, fin = 0; int dentro = 0; char vi[16];
            while (xr_sig(&x)) {
                if (!igual(x.tag, "footnote")) continue;
                if (!x.cierra && !x.vacia && xr_attr(&x, "id", vi, sizeof vi) && vi[0] != '-' && num(vi) == ids[k]) { ini = x.p; dentro = 1; continue; }
                if (x.cierra && dentro) { fin = x.p; break; }
            }
            if (!fin || !d->nota[k]) continue;
            struct dc_doc *z = d->nota[k]; dc_libera(z); if (dc_nuevo(z)) continue;
            docx_parrafos(z, (const char *)fx + ini, fin - ini, &c, 0);
            nota_arregla(z);                                            /* (el blanco de detras del numero, fuera) */
        }
        c.rels = r0; c.nrels = nr0; c.mar = m0;
        hj_free(ids);
        if (fx) hj_free(fx);
        if (fr) hj_free(fr);
    } else if (c.fn_id) { hj_free(c.fn_id); c.fn_id = 0; }
    if (c.mar) { dc_marcas_resuelve(d, c.mar, c.nmar); hj_free(c.mar); c.mar = 0; }
    if (sec.hay) {                                                      /* SOMA_440_PAGINA: la pagina, y sus encabezados y pies */
        struct dc_pag g; dc_pag_defecto(&g);
        if (sec.w > 0) g.ancho = (uint16_t)(sec.w > DC_MAXMED ? DC_MAXMED : sec.w);
        if (sec.h > 0) g.alto = (uint16_t)(sec.h > DC_MAXMED ? DC_MAXMED : sec.h);
        int m[6] = { sec.sup, sec.inf, sec.izq, sec.der, sec.cab, sec.pie }; uint16_t *o[6] = { &g.sup, &g.inf, &g.izq, &g.der, &g.cab, &g.pie };
        for (int k = 0; k < 6; k++) if (m[k] >= 0) *o[k] = (uint16_t)(m[k] > DC_MAXMED ? DC_MAXMED : m[k]);
        if (sec.inicio >= 0) g.inicio = (uint16_t)(sec.inicio > 9999 ? 9999 : sec.inicio);
        if (sec.primera) g.marcas |= DCG_PRIMERA;
        dc_pag_pon(d, &g);
        for (int z = 0; rels && z < DCZ_N; z++) {
            char ruta[200];
            if (!sec.rid[z][0] || !docx_rel((const char *)rels, rl, sec.rid[z], ruta, sizeof ruta)) continue;
            if (z >= DCZ_CAB1 && !sec.primera) continue;
            uint32_t hl = 0; uint8_t *hx = zr_lee(s, n, ruta, &hl); if (!hx) continue;
            struct dc_doc *zd = dc_zona(d, z, 1);
            char rr[240]; uint32_t q = 0, barra = 0;                     /* SOMA_445_IMAGENES: las relaciones de esa parte (word/_rels/header1.xml.rels) */
            for (uint32_t k = 0; ruta[k]; k++) if (ruta[k] == '/') barra = k + 1;
            for (uint32_t k = 0; k < barra && q < 200; k++) rr[q++] = ruta[k];
            for (const char *w = "_rels/"; *w; w++) rr[q++] = *w;
            for (uint32_t k = barra; ruta[k] && q < 230; k++) rr[q++] = ruta[k];
            for (const char *w = ".rels"; *w; w++) rr[q++] = *w;
            rr[q] = 0;
            uint32_t zl = 0; uint8_t *zr = zr_lee(s, n, rr, &zl);
            c.rels = (const char *)zr; c.nrels = zl;
            if (zd) docx_parrafos(zd, (const char *)hx, hl, &c, 0);
            if (zr) hj_free(zr);
            c.rels = 0; c.nrels = 0;
            hj_free(hx);
            if (zd && dc_zona_vacia(zd)) dc_zona_quita(d, z);
        }
    }
    if (rels) hj_free(rels);
    hj_free(c.t); if (c.nd) hj_free(c.nd); if (c.de) hj_free(c.de);
    return 0;
}

/* ---------------------------------------------------------------- ODT */
#define OST_MAX 1024
struct ost { char nom[48]; char padre[48]; struct dc_atr a; struct dc_pfmt pf; uint8_t alin, lista, comun; int8_t estilo; char maestra[48]; int32_t num_pag; int32_t ancho_col; uint32_t fondo_celda; uint8_t bordes; };   /* SOMA_444_TABLAS: columna y celda */   /* SOMA_440_PAGINA: pagina maestra y numero (-1 = no lo dice) */   /* SOMA_439_PARRAFO: pf, con las tabulaciones desde la sangria */   /* SOMA_431_FORMATO: a = formato de letra */   /* comun: de styles.xml */   /* lista: 1 viñetas, 2 numerada */
struct odt_an { char nom[64]; int k; struct dc_pos a; int cerrado; };   /* SOMA_935_ODT_COMENTARIOS: cada office:annotation del cuerpo */
#define ODT_AN_MAX 2000u
struct odt_cam;
struct odt { struct ost *e; uint32_t n; const uint8_t *zip; uint32_t nzip; struct dc_marca *mar; uint32_t nmar; int tabs_margen;
             struct odt_cam *cam; uint32_t ncam;                         /* SOMA_1060_CAMBIOS */
             struct odt_an *an; uint32_t nan; };   /* tabs_margen: SOMA_456_INDICE, ver lee_odt */   /* SOMA_445_IMAGENES: el ZIP, para Pictures/; SOMA_456_INDICE: las marcas */
static struct ost *ost_busca(struct odt *o, const char *nom) { for (uint32_t i = 0; i < o->n; i++) if (igual(o->e[i].nom, nom)) return &o->e[i]; return 0; }
static int odt_estilo_nombre(const char *v)
{
    if (contiene(v, "contents_20_heading") || contiene(v, "contents heading")) return -1;   /* SOMA_456_INDICE */
    if (contiene(v, "contents_20_1") || contiene(v, "contents 1")) return DCE_IND1;
    if (contiene(v, "contents_20_2") || contiene(v, "contents 2")) return DCE_IND2;
    if (contiene(v, "contents_20_") || contiene(v, "contents ")) return DCE_IND3;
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
/* SOMA_1060_CAMBIOS: las regiones de text:tracked-changes: su nombre, que es, quien y cuando y, de lo borrado, donde esta su texto en el XML */
struct odt_cam { char id[40]; uint8_t borra, abierto; uint16_t rev, rev2; uint32_t ini, fin; struct dc_pos a; };
#define ODT_CAM_MAX 6000u
static void odt_cambios(struct dc_doc *d, struct odt *o, struct xr *x)
{
    struct odt_cam *c = 0; char au[DC_COM_AUTOR], fe[40]; au[0] = fe[0] = 0; int en_info = 0;
    if (!o->cam) o->cam = (struct odt_cam *)hj_alloc(ODT_CAM_MAX * (uint32_t)sizeof *o->cam);
    for (uint32_t a = x->p; xr_sig(x); a = x->p) {                     /* a: donde empieza esta etiqueta (o el texto de delante) */
        const char *g = x->tag;
        if (igual(g, "tracked-changes")) break;
        if (igual(g, "changed-region")) {
            if (x->cierra) { c = 0; continue; }
            if (!o->cam || o->ncam >= ODT_CAM_MAX) { c = 0; continue; }
            c = &o->cam[o->ncam]; zero(c, sizeof *c); if (xr_attr(x, "id", c->id, sizeof c->id) && c->id[0]) o->ncam++; else c = 0;
            au[0] = fe[0] = 0; continue;
        }
        if (!c) continue;
        if (igual(g, "change-info")) { en_info = !x->cierra && !x->vacia; if (x->cierra) { if (!c->rev) c->rev = rev_de(d, au, fe); else if (c->abierto) c->rev2 = rev_de(d, au, fe); c->abierto = 0; if (c->borra && !c->ini) c->ini = x->p; } continue; }
        if (en_info) { if (x->cierra || x->vacia) continue; if (igual(g, "creator")) (void)xr_texto(x, "creator", au, sizeof au); else if (igual(g, "date")) (void)xr_texto(x, "date", fe, sizeof fe); continue; }
        if (igual(g, "insertion") && !x->cierra) { c->abierto = 1; au[0] = fe[0] = 0; }   /* detras de un deletion: lo borrado lo habia insertado otro */
        else if (igual(g, "deletion")) { if (!x->cierra) { c->borra = 1; } else if (c->ini && !c->fin) { c->fin = a; while (c->fin < x->n && x->s[c->fin] != '<') c->fin++; } }
    }
}
static struct odt_cam *odt_cam_busca(struct odt *o, struct xr *x) { char id[40]; if (!o->cam || !xr_attr(x, "change-id", id, sizeof id)) return 0; for (uint32_t z = o->ncam; z-- > 0; ) if (igual(o->cam[z].id, id)) return &o->cam[z]; return 0; }
/* [a, el final) queda con esa marca, tambien los fines de parrafo de en medio */
static void odt_cam_marca(struct dc_doc *d, struct dc_pos a, int campo, uint16_t r)
{
    struct dc_pos b = dc_fin(d); if (dc_pos_cmp(a, b) >= 0) return;
    (void)dc_pon(d, a, b, campo, r);
    for (uint32_t i = a.p; i < b.p; i++) if (campo == DCC_INS) d->p[i].mins = r; else d->p[i].mdel = r;
}
/* los parrafos (y listas) de content.xml (cuerpo: desde <office:text>) o de un encabezado o pie de styles.xml (todo el trozo).
 * maestra / num_pag: los del primer parrafo */
static void odt_parrafos(struct dc_doc *d, struct odt *o, const char *xml, uint32_t ini, uint32_t len, int cuerpo, char *t, const char **maestra, int32_t *num_pag)
{
    struct xr x; zero(&x, sizeof x); x.s = xml; x.n = len; x.p = ini;
    /* pila de spans (formato) y de listas (tipo) */
    struct dc_atr fs[32]; uint16_t fid[32]; int nf = 0;   /* SOMA_431_FORMATO: el atributo y su numero en d */ int listas[16]; int nl = 0;
    int en_cuerpo = !cuerpo, en_p = 0, salta = 0, esp = 1, primero = 1, campo = 0; char v[64]; int32_t fr_w = 0, fr_h = 0; int fr_dentro = 0;   /* SOMA_445_IMAGENES */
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
        int sv = fr_dentro && (igual(g, "title") || igual(g, "desc"));  /* SOMA_445_IMAGENES: el titulo y la descripcion de un marco */
        if (cuerpo && !salta && igual(g, "tracked-changes") && !x.cierra) {   /* SOMA_1060_CAMBIOS */
            char tc[8]; d->marcar = !(xr_attr(&x, "track-changes", tc, sizeof tc) && igual(tc, "false"));
            if (!x.vacia) odt_cambios(d, o, &x);
            continue;
        }
        if (cuerpo && !salta && !campo && (igual(g, "change-start") || igual(g, "change-end") || igual(g, "change")) && !x.cierra) {
            struct odt_cam *c = odt_cam_busca(o, &x); if (!c || !c->rev) continue;
            if (igual(g, "change-start")) { if (!c->borra) { c->a = dc_fin(d); c->abierto = en_p ? 1 : 2; } continue; }
            if (igual(g, "change-end")) { if (c->abierto) { if (c->abierto == 2) { c->a.p++; c->a.o = 0; } odt_cam_marca(d, c->a, DCC_INS, c->rev); } c->abierto = 0; continue; }
            if (!c->borra || !c->ini || c->fin <= c->ini || !en_p) continue;   /* lo borrado, otra vez en su sitio */
            struct dc_doc z; if (dc_nuevo(&z)) continue;
            struct dc_marca *m0 = o->mar; o->mar = 0; odt_parrafos(&z, o, xml, c->ini, c->fin, 0, t, 0, 0); o->mar = m0;
            for (uint32_t i = 0; i < z.np; i++) { z.p[i].tabla = 0; z.p[i].fila = 0; z.p[i].col = 0; z.p[i].fondo = 0; } z.ntb = 0;   /* (una tabla borrada, sus parrafos) */
            struct dc_pos a = dc_fin(d), b; struct dc_par pr = d->p[a.p];
            if (d->np + z.np < DC_MAXP && !dc_inserta_doc(d, a, &z, &b)) {
                if (!a.o) { d->p[a.p].estilo = pr.estilo; d->p[a.p].alin = pr.alin; d->p[a.p].pf = pr.pf; }   /* el parrafo empieza por lo borrado: sigue con su estilo */
                odt_cam_marca(d, a, DCC_DEL, c->rev); if (c->rev2) odt_cam_marca(d, a, DCC_INS, c->rev2);
            }
            dc_libera(&z); c->ini = 0; continue;                         /* (una vez cada una) */
        }
        if (cuerpo && o->an && en_p && !salta && !campo && igual(g, "annotation") && !x.cierra && !x.vacia) {   /* SOMA_935_ODT_COMENTARIOS */
            char au[DC_COM_AUTOR], fe[40], nom[64], rs[8], *tx = (char *)hj_alloc(DC_COM_TXT + 1), *w = (char *)hj_alloc(DC_COM_TXT + 1);
            uint32_t nt = 0, pars = 0, fin = 0; int prof = 1; au[0] = fe[0] = 0;
            if (!xr_attr(&x, "name", nom, sizeof nom)) nom[0] = 0;
            int hecho = xr_attr(&x, "resolved", rs, sizeof rs) && igual(rs, "true");
            struct xr y = x;
            while (xr_sig(&y)) {
                if (igual(y.tag, "annotation") && !y.vacia) { prof += y.cierra ? -1 : 1; if (!prof) { fin = y.p; break; } continue; }
                if (y.cierra || y.vacia) continue;
                if (igual(y.tag, "creator")) (void)xr_texto(&y, "creator", au, sizeof au);
                else if (igual(y.tag, "date")) (void)xr_texto(&y, "date", fe, sizeof fe);
                else if (igual(y.tag, "p") && tx && w) { uint32_t m = xr_texto(&y, "p", w, DC_COM_TXT); if (pars++ && nt < DC_COM_TXT) tx[nt++] = '\n'; for (uint32_t q = 0; q < m && nt < DC_COM_TXT; q++) tx[nt++] = w[q]; }
            }
            if (tx && o->nan < ODT_AN_MAX) {
                int k = dc_com_nuevo(d, tx, nt, au, fe);
                if (k >= 0) { struct odt_an *n_ = &o->an[o->nan++]; d->com[k].hecho = (uint8_t)hecho; cpy(n_->nom, sizeof n_->nom, nom); n_->k = k; n_->a = dc_fin(d); n_->cerrado = 0; }
            }
            if (tx) hj_free(tx);
            if (w) hj_free(w);
            x.p = fin ? fin : x.n;
            continue;
        }
        if (cuerpo && o->an && igual(g, "annotation-end") && !x.cierra) {   /* SOMA_935: donde acaba el suyo */
            char nom[64];
            if (xr_attr(&x, "name", nom, sizeof nom) && nom[0])
                for (uint32_t z = o->nan; z-- > 0; ) if (!o->an[z].cerrado && igual(o->an[z].nom, nom)) { dc_com_pon(d, o->an[z].a, dc_fin(d), o->an[z].k); o->an[z].cerrado = 1; break; }
            continue;
        }
        if (cuerpo && en_p && !salta && !campo && igual(g, "note") && !x.cierra && !x.vacia) {   /* SOMA_459_NOTAS: la nota, con su texto (text:note-body) */
            int k = dc_nota_nueva(d);
            struct xr y = x; uint32_t bi = 0, bf = 0, fin = 0; int prof = 1;
            while (xr_sig(&y)) {
                if (igual(y.tag, "note-body") && !y.cierra && !y.vacia && !bi) bi = y.p;
                else if (igual(y.tag, "note-body") && y.cierra && bi && !bf) bf = y.p;
                if (igual(y.tag, "note") && !y.vacia) { prof += y.cierra ? -1 : 1; if (!prof) { fin = y.p; break; } }
            }
            if (k >= 0) {
                uint16_t f = nf ? fid[nf - 1] : 0;
                dc_inserta_nota(d, dc_fin(d), k, f); esp = 0;
                if (bi && bf) { struct dc_marca *m0 = o->mar; o->mar = 0; odt_parrafos(d->nota[k], o, xml, bi, bf, 0, t, 0, 0); o->mar = m0; }
                nota_arregla(d->nota[k]);
            }
            x.p = fin ? fin : x.n;
            continue;
        }
        if (salta) { if (igual(g, "note-body") || igual(g, "tracked-changes") || igual(g, "annotation") || sv) salta += x.cierra ? -1 : (x.vacia ? 0 : 1); continue; }
        if (!x.cierra && !x.vacia && (igual(g, "note-body") || igual(g, "tracked-changes") || igual(g, "annotation") || sv)) { salta = 1; continue; }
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
            for (uint32_t k = 0; k < pf.ntab; k++) { int32_t tt = pf.tab[k].pos + ((pf.pon & DCP_IZQ) && !o->tabs_margen ? pf.izq : 0); pf.tab[k].pos = (int16_t)(tt < 0 ? 0 : tt); }   /* desde la sangria -> desde el margen */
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
        if ((igual(g, "bookmark") || igual(g, "bookmark-start")) && !x.cierra && o->mar && o->nmar < 512 && d->np) {   /* SOMA_456_INDICE */
            struct dc_marca *mk = &o->mar[o->nmar]; if (xr_attr(&x, "name", mk->nom, sizeof mk->nom) && mk->nom[0]) { mk->p = d->np - 1; o->nmar++; }
            continue;
        }
        if (igual(g, "a")) {                                             /* SOMA_455_VINCULOS: text:a, con su direccion */
            if (x.cierra) { if (nf > 1) nf--; continue; }
            if (x.vacia) continue;
            struct dc_atr f = nf ? fs[nf - 1] : fs[0]; if (!nf) zero(&f, sizeof f);
            char u[DC_URL_MAX + 2]; f.enl = xr_attr(&x, "href", u, sizeof u) ? dc_url_id(u, sl(u)) : 0;
            if (nf < 32) { fs[nf] = f; fid[nf] = dc_atr_id(d, &f); nf++; }
            continue;
        }
        if (igual(g, "span")) {
            if (x.cierra) { if (nf > 1) nf--; continue; }
            if (x.vacia) continue;
            struct dc_atr f; zero(&f, sizeof f);
            if (xr_attr(&x, "style-name", v, sizeof v)) {
                int de_vinculo = nf && fs[nf - 1].enl && (igual(v, "Internet_20_link") || igual(v, "Visited_20_Internet_20_Link"));   /* SOMA_455_VINCULOS: su azul y su raya ya los pone el vinculo */
                if (!de_vinculo) ost_resuelve(o, v, &f, 0, 0, 0);
            }
            if (nf) { struct dc_atr pa = fs[nf - 1]; pa.fl |= f.fl; if (f.fuente) pa.fuente = f.fuente; if (f.tam) pa.tam = f.tam; if (f.color) pa.color = f.color; if (f.fondo) pa.fondo = f.fondo; f = pa; }
            dc_atr_norma(&f);
            if (nf < 32) { fs[nf] = f; fid[nf] = dc_atr_id(d, &f); nf++; }
            continue;
        }
        if (x.cierra) { if (igual(g, "frame") && fr_dentro) fr_dentro--; continue; }   /* SOMA_445_IMAGENES */
        uint16_t f = nf ? fid[nf - 1] : 0;
        if (igual(g, "frame")) {                                       /* SOMA_445_IMAGENES: su tamano; la imagen, en draw:image */
            if (!x.vacia) fr_dentro++;
            fr_w = fr_h = 0;
            if (xr_attr(&x, "width", v, sizeof v)) (void)largo_tw(v, &fr_w);
            if (xr_attr(&x, "height", v, sizeof v)) (void)largo_tw(v, &fr_h);
            continue;
        }
        if (igual(g, "image")) {
            char ruta[200];
            if (o->zip && xr_attr(&x, "href", ruta, sizeof ruta) && ruta[0] && !contiene(ruta, "://")) pon_img(d, o->zip, o->nzip, ruta[0] == '.' && ruta[1] == '/' ? ruta + 2 : ruta, fr_w, fr_h, f);
            esp = 0; continue;
        }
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
    o.zip = s; o.nzip = n;                                             /* SOMA_445_IMAGENES */
    o.e = (struct ost *)hj_alloc(OST_MAX * (uint32_t)sizeof *o.e);
    char *t = (char *)hj_alloc(64 * 1024);
    if (!o.e || !t) { hj_free(xml); if (o.e) hj_free(o.e); if (t) hj_free(t); cpy(err, cap, "Sin memoria."); return -2; }
    uint32_t slen = 0; uint8_t *sty = zr_lee(s, n, "styles.xml", &slen);
    {   /* SOMA_456_INDICE: LibreOffice, con lo que viene de Word, cuenta los tabuladores desde el margen (TabsRelativeToIndent = false) */
        uint32_t cl = 0; uint8_t *cf = zr_lee(s, n, "settings.xml", &cl);
        if (cf) {
            static const char K[] = "config:name=\"TabsRelativeToIndent\"";
            for (uint32_t i = 0; i + sizeof K < cl; i++) {
                uint32_t k = 0; while (K[k] && cf[i + k] == (uint8_t)K[k]) k++;
                if (K[k]) continue;
                uint32_t j = i + k; while (j < cl && cf[j] != '>') j++;
                if (j + 6 < cl && cf[j + 1] == 'f' && cf[j + 2] == 'a' && cf[j + 3] == 'l' && cf[j + 4] == 's' && cf[j + 5] == 'e') o.tabs_margen = 1;
                break;
            }
            hj_free(cf);
        }
    }
    if (sty) odt_estilos(&o, (const char *)sty, slen, 1);
    odt_estilos(&o, (const char *)xml, len, 0);
    const char *maestra = 0; int32_t num_pag = -1;
    o.mar = (struct dc_marca *)hj_alloc(512u * (uint32_t)sizeof *o.mar); o.nmar = 0;   /* SOMA_456_INDICE */
    o.an = (struct odt_an *)hj_alloc(ODT_AN_MAX * (uint32_t)sizeof *o.an); o.nan = 0;   /* SOMA_935_ODT_COMENTARIOS */
    d->rastreo = DC_REV_CRUDO; odt_parrafos(d, &o, (const char *)xml, 0, len, 1, t, &maestra, &num_pag); d->rastreo = 0;   /* SOMA_1060_CAMBIOS */
    if (o.cam) { hj_free(o.cam); o.cam = 0; }
    for (uint32_t z = 0; o.an && z < o.nan; z++) {                    /* SOMA_935: uno sin fin (un punto): la palabra de detras o la de delante */
        if (o.an[z].cerrado) continue;
        struct dc_pos a = dc_ajusta(d, o.an[z].a), b = a; const struct dc_par *p = &d->p[a.p];
        while (b.o < p->n && p->t[b.o] != ' ' && p->t[b.o] != '\t') b.o++;
        if (b.o == a.o) { while (a.o > 0 && p->t[a.o - 1] == ' ') a.o--; b = a; while (a.o > 0 && p->t[a.o - 1] != ' ' && p->t[a.o - 1] != '\t') a.o--; }
        if (b.o > a.o) dc_com_pon(d, dc_ajusta(d, a), dc_ajusta(d, b), o.an[z].k);
    }
    if (o.an) { hj_free(o.an); o.an = 0; }
    if (o.mar) { dc_marcas_resuelve(d, o.mar, o.nmar); hj_free(o.mar); o.mar = 0; }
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
            struct odt oz; zero(&oz, sizeof oz); oz.e = (struct ost *)hj_alloc(OST_MAX * (uint32_t)sizeof *oz.e); oz.zip = s; oz.nzip = n;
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
static int dc_de_html(struct dc_doc *d, const char *s, uint32_t n);    /* SOMA_458_CONVIERTE (al final) */
static int dc_de_latex(struct dc_doc *d, const char *s, uint32_t n);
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
    if (tipo != DCF_MD && tipo != DCF_TXT && tipo != DCF_HTML && tipo != DCF_TEX) { dc_nuevo(d); cpy(err, cap, "No s\303\251 leer ese formato (DOCX, ODT, Markdown, HTML, LaTeX o texto)."); return -1; }
    const uint8_t *t = s; uint32_t tn = n; char *conv = 0;
    if (tn >= 3 && t[0] == 0xEF && t[1] == 0xBB && t[2] == 0xBF) { t += 3; tn -= 3; }   /* BOM */
    if (!utf8_valido(t, tn)) { conv = latin1(t, tn, &tn); if (!conv) { dc_nuevo(d); cpy(err, cap, "Sin memoria."); return -2; } t = (const uint8_t *)conv; }
    int r = tipo == DCF_MD ? dc_de_markdown(d, (const char *)t, tn) : tipo == DCF_HTML ? dc_de_html(d, (const char *)t, tn) : tipo == DCF_TEX ? dc_de_latex(d, (const char *)t, tn) : dc_de_texto(d, (const char *)t, tn);
    if (conv) hj_free(conv);
    if (r) { if (!d->np) dc_nuevo(d); cpy(err, cap, "Sin memoria."); return -2; }
    return 0;
}

/* ================================================================ SOMA_458_CONVIERTE: HTML y LaTeX -> documento editable
 * Lo que hace el maquetador (y lo que llega de fuera) se convierte en un documento del procesador: titulos, parrafos, listas, citas,
 * tablas, negrita, cursiva, subrayado, tachado, superindice y subindice, letra de maquina, vinculos, alineacion, saltos de pagina e
 * imagenes en linea (data:). En LaTeX, las formulas se escriben con letras griegas, simbolos, superindices y subindices. Lo que no
 * tiene equivalente (estilos de la casa, SVG, colores de CSS) se deja; nunca se ejecuta nada. Se lee en el lector aislado. */
struct cb {
    struct dc_doc *d; int primero, abierto, estilo, alin, salto, sp, en_pre;
    uint8_t fl; uint8_t mono; uint16_t enl;
    struct dc_atr ex;                                                 /* color, resaltado, tamano y fuente (los de style="...") */
    int nlista; int lista[8];
    uint16_t tb; int tb_fila, tb_col, tb_ncol, tc_pars, tb_cab;
};
static uint16_t cb_f(struct cb *c)
{
    if (!c->mono && !c->enl && !c->ex.color && !c->ex.fondo && !c->ex.tam && !c->ex.fuente) return c->fl;
    struct dc_atr a = c->ex; a.fl = c->fl; if (c->mono) a.fuente = DCL_MONO; a.enl = c->enl;
    dc_atr_norma(&a);
    return dc_atr_id(c->d, &a);
}
static int cb_par(struct cb *c)                                       /* el parrafo donde escribir (lo crea si hace falta) */
{
    if (c->abierto) return 0;
    if (c->primero) c->primero = 0; else if (nuevo_par(c->d, c->estilo, c->alin)) return -1;
    struct dc_par *p = &c->d->p[c->d->np - 1];
    p->estilo = (uint8_t)c->estilo; p->alin = (uint8_t)c->alin; zero(&p->pf, sizeof p->pf);
    if (c->salto) { p->pf.marcas |= DCM_SALTO; c->salto = 0; }
    if (c->tb && c->tb_col >= 0) { p->tabla = c->tb; p->fila = (uint16_t)c->tb_fila; p->col = (uint8_t)c->tb_col; c->tc_pars++; }
    else { p->tabla = 0; p->fila = 0; p->col = 0; }
    p->fondo = 0;
    c->abierto = 1; c->sp = 1;
    return 0;
}
static void cb_txt(struct cb *c, const char *s, uint32_t n)           /* texto (los blancos seguidos, uno; al principio, ninguno) */
{
    for (uint32_t i = 0; i < n; ) {
        if (!c->en_pre && (s[i] == ' ' || s[i] == '\t' || s[i] == '\n' || s[i] == '\r')) { if (c->abierto && !c->sp) { pon_txt(c->d, " ", 1, cb_f(c)); c->sp = 1; } i++; continue; }
        uint32_t j = i; while (j < n && (c->en_pre || (s[j] != ' ' && s[j] != '\t' && s[j] != '\n' && s[j] != '\r'))) { if (c->en_pre && (s[j] == '\n' || s[j] == '\r')) break; j++; }
        if (c->en_pre && j == i) { c->abierto = 0; i++; continue; }     /* <pre>: cada linea, un parrafo */
        if (cb_par(c)) return;
        pon_txt(c->d, s + i, j - i, cb_f(c)); c->sp = 0; i = j;
    }
}
static void cb_fin_par(struct cb *c)                                  /* el parrafo acaba: sin el blanco del final */
{
    if (c->abierto && c->d->np) { struct dc_par *p = &c->d->p[c->d->np - 1]; if (p->n && p->t[p->n - 1] == ' ') { struct dc_pos a = { c->d->np - 1, p->n - 1 }, b = { c->d->np - 1, p->n }; dc_borra(c->d, a, b); } }
    c->abierto = 0;
}
static void cb_bloque(struct cb *c, int estilo, int alin) { cb_fin_par(c); c->estilo = estilo; c->alin = alin; }
static void cb_celda_vacia(struct cb *c) { cb_fin_par(c); if (!cb_par(c)) cb_fin_par(c); }
static int64_t b64_v(const char *s, uint32_t n, uint8_t *o)
{
    uint32_t k = 0, v = 0; int bits = 0;
    for (uint32_t i = 0; i < n; i++) {
        char ch = s[i]; int x = ch >= 'A' && ch <= 'Z' ? ch - 'A' : ch >= 'a' && ch <= 'z' ? ch - 'a' + 26 : ch >= '0' && ch <= '9' ? ch - '0' + 52 : ch == '+' ? 62 : ch == '/' ? 63 : -1;
        if (ch == '=' ) break;
        if (x < 0) { if (ch == ' ' || ch == '\n' || ch == '\r') continue; return -1; }
        v = v << 6 | (uint32_t)x; bits += 6;
        if (bits >= 8) { bits -= 8; o[k++] = (uint8_t)(v >> bits); }
    }
    return k;
}
/* una imagen de fuera (un archivo junto al documento): aqui no se puede leer; queda "[imagen: ruta, N mm]" y quien abre el documento
 * la busca y la pone (doc.c) */
static void cb_marca_img(struct cb *c, const char *r, uint32_t n, uint32_t mm)
{
    if (!n || n > 150) return;
    for (uint32_t k = 0; k < n; k++) if ((uint8_t)r[k] < 32 || r[k] == ']') return;
    char t[200]; uint32_t k = 0; const char *pre = "[imagen: "; while (*pre) t[k++] = *pre++;
    for (uint32_t z = 0; z < n; z++) t[k++] = r[z];
    if (mm && mm < 1000) { t[k++] = ','; t[k++] = ' '; if (mm >= 100) t[k++] = (char)('0' + mm / 100); if (mm >= 10) t[k++] = (char)('0' + mm / 10 % 10); t[k++] = (char)('0' + mm % 10); t[k++] = ' '; t[k++] = 'm'; t[k++] = 'm'; }
    t[k++] = ']';
    if (!cb_par(c)) { pon_txt(c->d, t, k, cb_f(c)); c->sp = 0; }
}
/* ---------------------------------------------------------------- HTML */
static int h_ent(const char *s, uint32_t n, uint32_t *i, char *o)    /* &...; en s[*i]: lo escribe en o (UTF-8); bytes o 0 */
{
    static const struct { const char *n; uint32_t c; } E[] = { { "amp", '&' }, { "lt", '<' }, { "gt", '>' }, { "quot", '"' }, { "apos", '\'' }, { "nbsp", 0xA0 },
        { "aacute", 0xE1 }, { "eacute", 0xE9 }, { "iacute", 0xED }, { "oacute", 0xF3 }, { "uacute", 0xFA }, { "ntilde", 0xF1 }, { "uuml", 0xFC },
        { "Aacute", 0xC1 }, { "Eacute", 0xC9 }, { "Iacute", 0xCD }, { "Oacute", 0xD3 }, { "Uacute", 0xDA }, { "Ntilde", 0xD1 }, { "Uuml", 0xDC },
        { "iexcl", 0xA1 }, { "iquest", 0xBF }, { "laquo", 0xAB }, { "raquo", 0xBB }, { "ordf", 0xAA }, { "ordm", 0xBA }, { "deg", 0xB0 }, { "middot", 0xB7 },
        { "copy", 0xA9 }, { "reg", 0xAE }, { "euro", 0x20AC }, { "mdash", 0x2014 }, { "ndash", 0x2013 }, { "hellip", 0x2026 }, { "lsquo", 0x2018 }, { "rsquo", 0x2019 },
        { "ldquo", 0x201C }, { "rdquo", 0x201D }, { "bull", 0x2022 }, { "times", 0xD7 }, { "divide", 0xF7 }, { "plusmn", 0xB1 }, { "le", 0x2264 }, { "ge", 0x2265 },
        { "rarr", 0x2192 }, { "larr", 0x2190 }, { "check", 0x2713 }, { "agrave", 0xE0 }, { "egrave", 0xE8 }, { "ccedil", 0xE7 }, { "auml", 0xE4 }, { "ouml", 0xF6 } };
    uint32_t a = *i + 1, b = a; while (b < n && b - a < 12 && s[b] != ';' && s[b] != '&' && s[b] != ' ' && s[b] != '<') b++;
    if (b >= n || s[b] != ';' || b == a) return 0;
    uint32_t cp = 0;
    if (s[a] == '#') {
        uint32_t q = a + 1; int hex = q < b && (s[q] == 'x' || s[q] == 'X'); if (hex) q++;
        for (; q < b; q++) { int h = hexv(s[q]); if (h < 0 || (!hex && h > 9)) return 0; cp = cp * (hex ? 16u : 10u) + (uint32_t)h; if (cp > 0x10FFFF) return 0; }
        if (!cp || (cp >= 0xD800 && cp <= 0xDFFF)) return 0;
    } else {
        for (uint32_t k = 0; k < sizeof E / sizeof E[0] && !cp; k++) { uint32_t L = sl(E[k].n); if (L == b - a) { uint32_t z = 0; while (z < L && s[a + z] == E[k].n[z]) z++; if (z == L) cp = E[k].c; } }
        if (!cp) return 0;
    }
    if (cp == 0xA0) cp = ' ';
    *i = b + 1;
    if (cp < 0x80) { o[0] = (char)cp; return 1; }
    if (cp < 0x800) { o[0] = (char)(0xC0 | cp >> 6); o[1] = (char)(0x80 | (cp & 63)); return 2; }
    if (cp < 0x10000) { o[0] = (char)(0xE0 | cp >> 12); o[1] = (char)(0x80 | ((cp >> 6) & 63)); o[2] = (char)(0x80 | (cp & 63)); return 3; }
    o[0] = (char)(0xF0 | cp >> 18); o[1] = (char)(0x80 | ((cp >> 12) & 63)); o[2] = (char)(0x80 | ((cp >> 6) & 63)); o[3] = (char)(0x80 | (cp & 63)); return 4;
}
static int h_attr(const char *t, uint32_t n, const char *nom, char *o, uint32_t cap)   /* el atributo nom de la etiqueta t (sin "<"), sus entidades */
{
    uint32_t ln = sl(nom), i = 0; if (cap) o[0] = 0;
    while (i < n && t[i] != ' ' && t[i] != '\t' && t[i] != '\n' && t[i] != '/' && t[i] != '>') i++;   /* el nombre de la etiqueta */
    while (i < n) {
        while (i < n && (t[i] == ' ' || t[i] == '\t' || t[i] == '\n' || t[i] == '\r' || t[i] == '/')) i++;
        uint32_t a = i; while (i < n && t[i] != '=' && t[i] != ' ' && t[i] != '>' && t[i] != '\t' && t[i] != '\n') i++;
        uint32_t an = i - a; while (i < n && (t[i] == ' ' || t[i] == '\t')) i++;
        uint32_t va = i, vn = 0;
        if (i < n && t[i] == '=') {
            i++; while (i < n && (t[i] == ' ' || t[i] == '\t')) i++;
            if (i < n && (t[i] == '"' || t[i] == '\'')) { char q = t[i++]; va = i; while (i < n && t[i] != q) i++; vn = i - va; if (i < n) i++; }
            else { va = i; while (i < n && t[i] != ' ' && t[i] != '>' && t[i] != '\t' && t[i] != '\n') i++; vn = i - va; }
        }
        if (!an) { if (i == a) i++; continue; }
        int ok = an == ln; for (uint32_t z = 0; ok && z < ln; z++) if (baja(t[a + z]) != nom[z]) ok = 0;
        if (!ok) continue;
        uint32_t k = 0;
        for (uint32_t z = 0; z < vn && k + 5 < cap; ) { if (t[va + z] == '&') { char e[4]; uint32_t q = va + z; int m = h_ent(t, va + vn, &q, e); if (m) { for (int w = 0; w < m; w++) o[k++] = e[w]; z = q - va; continue; } } o[k++] = t[va + z]; z++; }
        if (cap) o[k < cap ? k : cap - 1] = 0;
        return 1;
    }
    return 0;
}
static int h_nombre(const char *t, uint32_t n, char *o)                /* el nombre de la etiqueta, en minusculas (o[16]) */
{
    uint32_t i = 0, k = 0; while (i < n && k < 15 && ((t[i] >= 'a' && t[i] <= 'z') || (t[i] >= 'A' && t[i] <= 'Z') || (t[i] >= '0' && t[i] <= '9'))) o[k++] = baja(t[i++]);
    o[k] = 0; return (int)k;
}
static uint32_t h_salta(const char *s, uint32_t n, uint32_t i, const char *nom)   /* detras de </nom> (o el final) */
{
    uint32_t ln = sl(nom);
    for (; i + 2 + ln <= n; i++) {
        if (s[i] != '<' || s[i + 1] != '/') continue;
        uint32_t z = 0; while (z < ln && baja(s[i + 2 + z]) == nom[z]) z++;
        if (z == ln) { while (i < n && s[i] != '>') i++; return i < n ? i + 1 : n; }
    }
    return n;
}
static int h_columnas(const char *s, uint32_t n, uint32_t i)          /* las columnas de la tabla que empieza en i (la fila mas ancha) */
{
    int prof = 0, mejor = 0, fila = 0;
    while (i < n) {
        if (s[i] != '<') { i++; continue; }
        uint32_t a = i + 1, e = a; while (e < n && s[e] != '>') e++;
        int cierra = a < n && s[a] == '/'; char nm[16]; h_nombre(s + a + cierra, e - a - (uint32_t)cierra, nm);
        if (igual(nm, "table")) { if (cierra) { if (--prof == 0) break; } else prof++; }
        else if (prof == 1 && igual(nm, "tr")) { if (!cierra) fila = 0; else if (fila > mejor) mejor = fila; }
        else if (prof == 1 && !cierra && (igual(nm, "td") || igual(nm, "th"))) { char v[8]; int sp = h_attr(s + a, e - a, "colspan", v, sizeof v) ? num(v) : 1; fila += sp < 1 ? 1 : sp > 32 ? 32 : sp; if (fila > mejor) mejor = fila; }
        i = e + 1;
    }
    return mejor < 1 ? 1 : mejor > DC_MAXCOL ? DC_MAXCOL : mejor;
}
static void h_pagina(struct dc_doc *d, const char *v)                 /* <meta name="soma-pagina" content="A5; ..."> */
{
    struct dc_pag g; dc_pag_de(d, &g);
    if (contiene(v, "a5")) { g.ancho = 8391; g.alto = 11906; }
    else if (contiene(v, "carta") || contiene(v, "letter")) { g.ancho = 12240; g.alto = 15840; }
    if (contiene(v, "apaisad") || contiene(v, "16:9") || contiene(v, "horizontal")) { uint16_t t = g.ancho; if (g.alto > g.ancho) { g.ancho = g.alto; g.alto = t; } }
    for (const char *q = v; *q; q++) if ((q[0] | 32) == 'm' && (q[1] | 32) == 'a' && (q[2] | 32) == 'r' && (q[3] | 32) == 'g' && (q[4] | 32) == 'e' && (q[5] | 32) == 'n' && q[6] == '=') {   /* SOMA_458: margen=N (mm) */
        int mm = num(q + 7);
        if (mm >= 5 && mm <= 60) { uint16_t t = (uint16_t)(mm * 5669 / 100); g.izq = g.der = g.sup = g.inf = t; }
        break;
    }
    dc_pag_pon(d, &g);
}
static int h_hex(char ch) { return ch >= '0' && ch <= '9' ? ch - '0' : (ch | 32) >= 'a' && (ch | 32) <= 'f' ? (ch | 32) - 'a' + 10 : -1; }
static uint32_t h_color(const char *v)                                /* #rgb o #rrggbb; 0 si no */
{
    while (*v == ' ') v++;
    if (*v != '#') return 0;
    v++; uint32_t c = 0; int k = 0; while (k < 6 && h_hex(v[k]) >= 0) k++;
    if (k == 6) { for (int z = 0; z < 6; z++) c = c << 4 | (uint32_t)h_hex(v[z]); return DC_RGB(c); }
    if (k == 3) { for (int z = 0; z < 3; z++) c = c << 8 | (uint32_t)h_hex(v[z]) * 17u; return DC_RGB(c); }
    return 0;
}
static void h_estilo(const char *st, struct dc_atr *x)               /* color, background, font-size (pt o px), font-family */
{
    for (const char *q = st; *q; ) {
        while (*q == ' ' || *q == ';') q++;
        const char *pn = q; while (*q && *q != ':' && *q != ';') q++;
        uint32_t ln = (uint32_t)(q - pn); while (ln && pn[ln - 1] == ' ') ln--;
        if (*q != ':') continue;
        const char *v = ++q; while (*q && *q != ';') q++;
        char nm[24]; uint32_t k = ln < 23 ? ln : 23; for (uint32_t z = 0; z < k; z++) nm[z] = (char)(pn[z] | 32); nm[k] = 0;
        char val[64]; uint32_t lv = (uint32_t)(q - v) < 63 ? (uint32_t)(q - v) : 63; for (uint32_t z = 0; z < lv; z++) val[z] = v[z]; val[lv] = 0;
        if (igual(nm, "color")) { uint32_t c = h_color(val); if (c) x->color = c; }
        else if (igual(nm, "background") || igual(nm, "background-color")) { uint32_t c = h_color(val); if (c) x->fondo = c; }
        else if (igual(nm, "font-size")) {
            const char *z = val; while (*z == ' ') z++;
            int ent = 0, med = 0; while (*z >= '0' && *z <= '9' && ent < 1000) ent = ent * 10 + (*z++ - '0');
            if (*z == '.') { z++; med = *z >= '5' && *z <= '9'; while (*z >= '0' && *z <= '9') z++; }
            int t = ent * 2 + med;                                     /* medios puntos */
            if (z[0] == 'p' && z[1] == 'x') t = t * 3 / 4;
            else if (!(z[0] == 'p' && z[1] == 't')) t = 0;
            if (t >= (int)DC_TAM_MIN && t <= (int)DC_TAM_MAX) x->tam = (uint16_t)t;
        }
        else if (igual(nm, "font-family")) { if (contiene(val, "mono")) x->fuente = DCL_MONO; else if (contiene(val, "sans")) x->fuente = DCL_SANS; else if (contiene(val, "serif")) x->fuente = DCL_SERIF; }
    }
}
/* SOMA_459_NOTAS: las notas en HTML: la llamada, <a href="#id"> dentro de un <sup> (o con clase footnote-ref / nota), y su texto,
 * <li id="id"> dentro de un bloque con clase "notas" o "footnotes" (el de SOMA, el de pandoc, el de Markdown...) */
static int h_id_nota(const char *id) { static const char *const P[] = { "nota", "fn", "footnote", "note", "ftn", "_ftn", 0 }; for (int k = 0; P[k]; k++) { uint32_t z = 0; while (P[k][z] && baja(id[z]) == P[k][z]) z++; if (!P[k][z]) return 1; } return 0; }
static int x_vacia(const char *t, uint32_t tn) { return tn && t[tn - 1] == '/'; }
static uint32_t h_fin(const char *s, uint32_t n, uint32_t i, const char *nom)   /* detras de la </nom> que cierra la que se abrio antes de i */
{
    uint32_t ln = sl(nom); int prof = 1;
    for (; i + 2 + ln <= n; i++) {
        if (s[i] != '<') continue;
        int cierra = s[i + 1] == '/'; uint32_t a = i + 1 + (uint32_t)cierra, z = 0;
        while (z < ln && a + z < n && baja(s[a + z]) == nom[z]) z++;
        if (z < ln || a + z >= n || !(s[a + z] == '>' || s[a + z] == ' ' || s[a + z] == '\t' || s[a + z] == '\n' || s[a + z] == '\r' || s[a + z] == '/')) continue;
        if (!cierra) { prof++; continue; }
        if (--prof == 0) { while (i < n && s[i] != '>') i++; return i < n ? i + 1 : n; }
    }
    return n;
}
#define HN_MAX 512
struct hnota { char id[48]; int k; };
static int g_html_prof;                                            /* dc_de_html dentro de dc_de_html (el texto de una nota) */
static int dc_de_html_(struct dc_doc *d, const char *s, uint32_t n, struct hnota *hn, uint32_t *nhn);
static int dc_de_html(struct dc_doc *d, const char *s, uint32_t n)
{
    struct hnota *hn = g_html_prof ? 0 : (struct hnota *)hj_alloc(HN_MAX * (uint32_t)sizeof *hn); uint32_t nhn = 0;
    int r = dc_de_html_(d, s, n, hn, &nhn);
    if (hn) hj_free(hn);
    if (!r && d->nnota) dc_notas_limpia(d);
    return r;
}
static void h_nota_texto(struct dc_doc *d, struct hnota *hn, uint32_t nhn, const char *id, const char *s, uint32_t a, uint32_t b)   /* el <li> de esa nota */
{
    for (uint32_t q = 0; q < nhn; q++) {
        if (!igual(hn[q].id, id) || hn[q].k < 0 || (uint32_t)hn[q].k >= d->nnota) continue;
        struct dc_doc t; g_html_prof++; int r = dc_de_html(&t, s + a, b - a); g_html_prof--;
        if (r) return;
        for (uint32_t i = 0; i < t.np; i++) {                           /* fuera la flecha de vuelta (pandoc: "↩︎") y los vinculos a la llamada */
            struct dc_par *p = &t.p[i];
            for (int vuelta = 0; vuelta < 4; vuelta++) {
                while (p->n && p->t[p->n - 1] == ' ') { struct dc_pos x0 = { i, p->n - 1 }, x1 = { i, p->n }; dc_borra(&t, x0, x1); p = &t.p[i]; }
                uint32_t L = p->n >= 3 && (uint8_t)p->t[p->n - 3] == 0xEF && (uint8_t)p->t[p->n - 2] == 0xB8 && (uint8_t)p->t[p->n - 1] == 0x8E ? 3u : p->n >= 3 && (uint8_t)p->t[p->n - 3] == 0xE2 && (uint8_t)p->t[p->n - 2] == 0x86 && (uint8_t)p->t[p->n - 1] == 0xA9 ? 3u : 0u;
                if (!L) break;
                struct dc_pos x0 = { i, p->n - L }, x1 = { i, p->n }; dc_borra(&t, x0, x1); p = &t.p[i];
            }
        }
        nota_arregla(&t);
        struct dc_doc *z = d->nota[hn[q].k]; dc_libera(z); *z = t;
        hn[q].k = -1;                                                  /* ya tiene su texto */
        return;
    }
}
static int dc_de_html_(struct dc_doc *d, const char *s, uint32_t n, struct hnota *hn, uint32_t *nhn)
{
    if (dc_nuevo(d)) return -2;
    struct cb c; zero(&c, sizeof c); c.d = d; c.primero = 1; c.sp = 1;
    uint8_t pila[32]; uint16_t epila[32]; struct dc_atr xpila[32]; int np = 0;   /* las marcas de antes de cada etiqueta en linea */
    int tb_prof = 0;
    for (uint32_t i = 0; i < n; ) {
        if (s[i] == '&') { char e[4]; uint32_t q = i; int m = h_ent(s, n, &q, e); if (m) { cb_txt(&c, e, (uint32_t)m); i = q; continue; } }
        if (s[i] != '<') { uint32_t j = i + 1; while (j < n && s[j] != '<' && s[j] != '&') j++; cb_txt(&c, s + i, j - i); i = j; continue; }
        if (i + 3 < n && s[i + 1] == '!' && s[i + 2] == '-' && s[i + 3] == '-') {   /* comentario */
            uint32_t j = i + 4; while (j + 2 < n && !(s[j] == '-' && s[j + 1] == '-' && s[j + 2] == '>')) j++; i = j + 3; continue; }
        uint32_t a = i + 1, e = a; char q = 0;
        while (e < n && (q || s[e] != '>')) { if (!q && (s[e] == '"' || s[e] == '\'')) q = s[e]; else if (q && s[e] == q) q = 0; e++; }
        int cierra = a < n && s[a] == '/'; char nm[16]; h_nombre(s + a + cierra, e - a - (uint32_t)cierra, nm);
        const char *t = s + a; uint32_t tn = e - a;
        i = e < n ? e + 1 : n;
        if (!nm[0]) continue;
        if (!cierra && (igual(nm, "script") || igual(nm, "style") || igual(nm, "svg") || igual(nm, "noscript") || igual(nm, "template") || igual(nm, "iframe") || igual(nm, "object") || igual(nm, "title"))) { i = h_salta(s, n, i, nm); continue; }
        if (!cierra && igual(nm, "meta")) { char v[120]; if (h_attr(t, tn, "name", v, sizeof v) && igual(v, "soma-pagina") && h_attr(t, tn, "content", v, sizeof v)) h_pagina(d, v); continue; }
        char cl[120]; cl[0] = 0; if (!cierra) (void)h_attr(t, tn, "class", cl, sizeof cl);
        if (hn && !cierra && !x_vacia(t, tn) && (contiene(cl, "notas") || contiene(cl, "footnotes")) && (igual(nm, "section") || igual(nm, "div") || igual(nm, "ol") || igual(nm, "aside") || igual(nm, "footer"))) {   /* SOMA_459_NOTAS: el texto de las notas */
            uint32_t fin = h_fin(s, n, i, nm);
            for (uint32_t q = i; q + 3 < fin; q++) {
                if (s[q] != '<' || baja(s[q + 1]) != 'l' || baja(s[q + 2]) != 'i' || !(s[q + 3] == ' ' || s[q + 3] == '>')) continue;
                uint32_t e = q + 1; char qq = 0; while (e < fin && (qq || s[e] != '>')) { if (!qq && (s[e] == '"' || s[e] == '\'')) qq = s[e]; else if (qq && s[e] == qq) qq = 0; e++; }
                char id[48]; uint32_t lf = h_fin(s, fin, e + 1, "li");
                if (h_attr(s + q + 1, e - q - 1, "id", id, sizeof id)) h_nota_texto(d, hn, *nhn, id, s, e + 1 < fin ? e + 1 : fin, lf > e + 1 ? lf : e + 1);
                q = lf > q ? lf - 1 : q;
            }
            i = fin; continue;
        }
        char st[160]; st[0] = 0; if (!cierra) (void)h_attr(t, tn, "style", st, sizeof st);
        if (contiene(cl, "salto-pagina") || contiene(cl, "diapositiva") || contiene(st, "page-break-before") || contiene(st, "break-before")) { if (c.abierto || d->np > 1 || d->p[0].n) { cb_fin_par(&c); c.salto = 1; } }
        int al = contiene(st, "text-align:center") || contiene(st, "text-align: center") ? DCA_CENTRO : contiene(st, "text-align:right") || contiene(st, "text-align: right") ? DCA_DER : contiene(st, "justify") ? DCA_JUST : DCA_IZQ;
        int h = nm[0] == 'h' && nm[1] >= '1' && nm[1] <= '6' && !nm[2] ? nm[1] - '0' : 0;
        if (h) { if (cierra) cb_bloque(&c, DCE_NORMAL, DCA_IZQ); else cb_bloque(&c, h == 1 ? DCE_T1 : h == 2 ? DCE_T2 : DCE_T3, al); continue; }
        if (igual(nm, "p") || igual(nm, "div") || igual(nm, "section") || igual(nm, "article") || igual(nm, "header") || igual(nm, "footer") || igual(nm, "main") || igual(nm, "aside") || igual(nm, "figure") || igual(nm, "figcaption") || igual(nm, "nav") || igual(nm, "address") || igual(nm, "dd") || igual(nm, "dt") || igual(nm, "caption")) {
            int en_lista = c.nlista > 0 && c.estilo != DCE_NORMAL;
            if (cierra) { cb_fin_par(&c); if (!en_lista) { c.estilo = c.nlista ? c.estilo : DCE_NORMAL; c.alin = DCA_IZQ; } }
            else if (!en_lista) cb_bloque(&c, c.estilo == DCE_CITA ? DCE_CITA : DCE_NORMAL, al);
            continue;
        }
        if (igual(nm, "blockquote")) { if (cierra) cb_bloque(&c, DCE_NORMAL, DCA_IZQ); else cb_bloque(&c, DCE_CITA, al); continue; }
        if (igual(nm, "pre")) { cb_bloque(&c, DCE_NORMAL, DCA_IZQ); c.en_pre = !cierra; c.mono = !cierra; continue; }
        if (igual(nm, "br")) { if (c.abierto) cb_fin_par(&c); else if (!cb_par(&c)) cb_fin_par(&c); continue; }   /* un salto: otro parrafo (dos: uno vacio) */
        if (igual(nm, "hr")) { cb_fin_par(&c); continue; }
        if (igual(nm, "ul") || igual(nm, "ol")) {
            cb_fin_par(&c);
            if (!cierra) { if (c.nlista < 8) c.lista[c.nlista] = igual(nm, "ol") ? DCE_NUMERADA : DCE_VINETA; c.nlista++; }
            else if (c.nlista) c.nlista--;
            c.estilo = c.nlista ? c.lista[(c.nlista > 8 ? 8 : c.nlista) - 1] : DCE_NORMAL; continue;
        }
        if (igual(nm, "li")) { if (!cierra) cb_bloque(&c, c.nlista ? c.lista[(c.nlista > 8 ? 8 : c.nlista) - 1] : DCE_VINETA, DCA_IZQ); else cb_fin_par(&c); continue; }
        if (igual(nm, "table")) {
            if (!cierra) {
                tb_prof++;
                if (tb_prof == 1) {
                    cb_fin_par(&c);
                    struct dc_tbl td; zero(&td, sizeof td); td.ncol = (uint8_t)h_columnas(s, n, a - 1); td.marcas = DCB_TODOS;
                    int32_t w = 9000 / td.ncol; if (w < DC_COL_MIN) w = DC_COL_MIN; for (int k = 0; k < td.ncol; k++) td.ancho[k] = (uint16_t)w;
                    c.tb = (uint16_t)dc_tabla_def(d, &td); c.tb_ncol = td.ncol; c.tb_fila = -1; c.tb_col = -1; c.tb_cab = 0;
                    c.estilo = DCE_NORMAL; c.alin = DCA_IZQ;
                }
            } else if (tb_prof > 0 && --tb_prof == 0) {
                cb_fin_par(&c);
                if (c.tb && c.tb_col >= 0) while (c.tb_col + 1 < c.tb_ncol) { c.tb_col++; c.tc_pars = 0; cb_celda_vacia(&c); }
                if (c.tb && c.tb_cab) d->tb[c.tb - 1].marcas |= DCT_CAB;
                c.tb = 0; c.tb_col = -1; c.estilo = DCE_NORMAL;
            }
            continue;
        }
        if (tb_prof == 1 && c.tb && igual(nm, "tr")) {
            cb_fin_par(&c);
            if (!cierra) { if (c.tb_fila >= 0 && c.tb_col >= 0) while (c.tb_col + 1 < c.tb_ncol) { c.tb_col++; c.tc_pars = 0; cb_celda_vacia(&c); } c.tb_fila++; c.tb_col = -1; if (c.tb_fila > 60000) c.tb = 0; }
            else { while (c.tb_col + 1 < c.tb_ncol) { c.tb_col++; c.tc_pars = 0; cb_celda_vacia(&c); } }
            continue;
        }
        if (tb_prof == 1 && c.tb && (igual(nm, "td") || igual(nm, "th"))) {
            if (!cierra) {
                cb_fin_par(&c);
                if (c.tb_fila < 0) { c.tb_fila = 0; c.tb_col = -1; }
                if (c.tb_col + 1 >= c.tb_ncol) continue;              /* sobra: su texto va a la ultima celda */
                c.tb_col++; c.tc_pars = 0; c.estilo = DCE_NORMAL; c.alin = al;
                if (igual(nm, "th") && c.tb_fila == 0) c.tb_cab = 1;
                char v[8]; int sp = h_attr(t, tn, "colspan", v, sizeof v) ? num(v) : 1;
                for (int k = 1; k < sp && c.tb_col + 1 < c.tb_ncol; k++) { cb_celda_vacia(&c); c.tb_col++; c.tc_pars = 0; }   /* combinada: las de antes, vacias */
            } else { if (!c.tc_pars) cb_celda_vacia(&c); cb_fin_par(&c); }
            continue;
        }
        if (tb_prof > 1 && (igual(nm, "td") || igual(nm, "th"))) { if (!cierra) cb_txt(&c, " ", 1); continue; }   /* tablas de dentro: texto */
        if (igual(nm, "img") && !cierra) {
            char src[160]; uint32_t L = 0; src[0] = 0;
            int hay = h_attr(t, tn, "src", src, sizeof src), es_data = (src[0] | 32) == 'd' && (src[1] | 32) == 'a' && (src[2] | 32) == 't' && (src[3] | 32) == 'a' && src[4] == ':';
            if (hay && !es_data && !contiene(src, "://") && src[0]) {   /* SOMA_458: un archivo de al lado */
                char v[16]; uint32_t px = h_attr(t, tn, "width", v, sizeof v) ? (uint32_t)num(v) : 0;
                cb_marca_img(&c, src, sl(src), px ? (px * 254 + 480) / 960 : 0);
            }
            else if (hay && es_data) {   /* las de dentro (data:...;base64,) */
                const char *z = 0; for (uint32_t q = a; q + 7 < e; q++) if (s[q] == ';' && s[q + 1] == 'b' && s[q + 2] == 'a' && s[q + 3] == 's' && s[q + 4] == 'e' && s[q + 5] == '6' && s[q + 6] == '4' && s[q + 7] == ',') { z = s + q + 8; break; }
                if (z) {
                    const char *f = z; while (f < s + e && *f != '"' && *f != '\'' && *f != ' ' && *f != '>') f++;
                    L = (uint32_t)(f - z);
                    uint8_t *b = L && L / 4 * 3 <= DC_IMG_BYTES ? (uint8_t *)hj_alloc(L / 4 * 3 + 4) : 0;
                    int64_t m = b ? b64_v(z, L, b) : -1;
                    char v[16]; int32_t an = h_attr(t, tn, "width", v, sizeof v) ? num(v) * 15 : 0, alt = h_attr(t, tn, "height", v, sizeof v) ? num(v) * 15 : 0;
                    { int pw = 0, ph = 0; if (m > 0 && dc_img_medidas(b, (uint32_t)m, &pw, &ph) && pw > 0 && ph > 0) { if (an && !alt) alt = (int32_t)((int64_t)an * ph / pw); else if (alt && !an) an = (int32_t)((int64_t)alt * pw / ph); } }   /* SOMA_458: con solo el ancho (o el alto), en proporcion */
                    int k = m > 0 ? dc_img_nueva(d, b, (uint32_t)m, an, alt) : -1;
                    if (b) hj_free(b);
                    if (k >= 0 && !cb_par(&c)) { dc_inserta_img(d, dc_fin(d), k, cb_f(&c)); c.sp = 0; }
                }
            }
            continue;
        }
        /* en linea: marcas y vinculos */
        uint8_t m = igual(nm, "b") || igual(nm, "strong") ? DCF_B : igual(nm, "i") || igual(nm, "em") || igual(nm, "cite") || igual(nm, "var") ? DCF_I : igual(nm, "u") || igual(nm, "ins") ? DCF_U :
                    igual(nm, "s") || igual(nm, "strike") || igual(nm, "del") ? DCF_S : igual(nm, "sup") ? DCF_SUP : igual(nm, "sub") ? DCF_SUB : 0;
        int es_mono = igual(nm, "code") || igual(nm, "kbd") || igual(nm, "tt") || igual(nm, "samp");
        int es_a = igual(nm, "a");
        if (m || es_mono || es_a || igual(nm, "span") || igual(nm, "mark") || igual(nm, "small") || igual(nm, "abbr") || igual(nm, "q")) {
            if (!cierra) {
                if (np < 32) { pila[np] = (uint8_t)(c.fl | (c.mono ? 0x80 : 0)); epila[np] = c.enl; xpila[np] = c.ex; } np++;
                if (st[0]) h_estilo(st, &c.ex);
                if (m) { c.fl |= m; if (m == DCF_SUP) c.fl &= (uint8_t)~DCF_SUB; if (m == DCF_SUB) c.fl &= (uint8_t)~DCF_SUP; }
                if (es_mono) c.mono = 1;
                if (contiene(st, "font-weight:bold") || contiene(st, "font-weight: bold") || contiene(st, "font-weight:700")) c.fl |= DCF_B;
                if (contiene(st, "italic")) c.fl |= DCF_I;
                if (es_a) {
                    char u[DC_URL_MAX + 2];
                    if (hn && h_attr(t, tn, "href", u, sizeof u) && u[0] == '#' && u[1] && sl(u) < 48 && (contiene(cl, "footnote-ref") || contiene(cl, "nota") || contiene(cl, "noteref") || ((c.fl & DCF_SUP) && h_id_nota(u + 1)))) {   /* SOMA_459_NOTAS: una llamada */
                        int k = *nhn < HN_MAX ? dc_nota_nueva(d) : -1;
                        if (k >= 0 && !cb_par(&c)) { cpy(hn[*nhn].id, sizeof hn[*nhn].id, u + 1); hn[*nhn].k = k; (*nhn)++; uint8_t f0 = c.fl; c.fl &= (uint8_t)~(DCF_SUP | DCF_SUB); dc_inserta_nota(d, dc_fin(d), k, cb_f(&c)); c.fl = f0; c.sp = 0; }
                        np--; if (np < 32) { c.fl = (uint8_t)(pila[np] & 0x7F); c.mono = (pila[np] & 0x80) != 0; c.enl = epila[np]; c.ex = xpila[np]; }
                        i = h_fin(s, n, i, "a"); continue;                       /* lo de dentro (el numero) fuera */
                    }
                    if (h_attr(t, tn, "href", u, sizeof u)) { uint16_t id = dc_url_id(u, sl(u)); if (id) c.enl = id; }
                }
                if (igual(nm, "q")) cb_txt(&c, "\302\253", 2);
            } else {
                if (igual(nm, "q")) cb_txt(&c, "\302\273", 2);
                if (np > 0) { np--; if (np < 32) { c.fl = (uint8_t)(pila[np] & 0x7F); c.mono = (pila[np] & 0x80) != 0; c.enl = epila[np]; c.ex = xpila[np]; } }
            }
            continue;
        }
        /* lo demas (html, body, head, link, font...): nada */
    }
    cb_fin_par(&c);
    tablas_fuera(d);
    if (!d->np) dc_nuevo(d);
    return 0;
}
/* ---------------------------------------------------------------- LaTeX */
static const struct { const char *n; const char *u; } TXS[] = {
    { "alpha", "\316\261" }, { "beta", "\316\262" }, { "gamma", "\316\263" }, { "delta", "\316\264" }, { "epsilon", "\316\265" }, { "varepsilon", "\316\265" }, { "zeta", "\316\266" },
    { "eta", "\316\267" }, { "theta", "\316\270" }, { "vartheta", "\317\221" }, { "iota", "\316\271" }, { "kappa", "\316\272" }, { "lambda", "\316\273" }, { "mu", "\316\274" },
    { "nu", "\316\275" }, { "xi", "\316\276" }, { "pi", "\317\200" }, { "rho", "\317\201" }, { "sigma", "\317\203" }, { "tau", "\317\204" }, { "upsilon", "\317\205" },
    { "phi", "\317\206" }, { "varphi", "\317\225" }, { "chi", "\317\207" }, { "psi", "\317\210" }, { "omega", "\317\211" },
    { "Gamma", "\316\223" }, { "Delta", "\316\224" }, { "Theta", "\316\230" }, { "Lambda", "\316\233" }, { "Xi", "\316\236" }, { "Pi", "\316\240" }, { "Sigma", "\316\243" },
    { "Phi", "\316\246" }, { "Psi", "\316\250" }, { "Omega", "\316\251" },
    { "infty", "\342\210\236" }, { "sum", "\342\210\221" }, { "prod", "\342\210\217" }, { "int", "\342\210\253" }, { "oint", "\342\210\256" }, { "partial", "\342\210\202" },
    { "nabla", "\342\210\207" }, { "pm", "\302\261" }, { "mp", "\342\210\223" }, { "times", "\303\227" }, { "cdot", "\302\267" }, { "div", "\303\267" }, { "ast", "\342\210\227" },
    { "leq", "\342\211\244" }, { "le", "\342\211\244" }, { "geq", "\342\211\245" }, { "ge", "\342\211\245" }, { "neq", "\342\211\240" }, { "ne", "\342\211\240" },
    { "approx", "\342\211\210" }, { "equiv", "\342\211\241" }, { "sim", "\342\210\274" }, { "propto", "\342\210\235" }, { "to", "\342\206\222" }, { "rightarrow", "\342\206\222" },
    { "leftarrow", "\342\206\220" }, { "Rightarrow", "\342\207\222" }, { "Leftarrow", "\342\207\220" }, { "iff", "\342\207\224" }, { "implies", "\342\207\222" },
    { "leftrightarrow", "\342\206\224" }, { "mapsto", "\342\206\246" }, { "in", "\342\210\210" }, { "notin", "\342\210\211" }, { "subset", "\342\212\202" }, { "subseteq", "\342\212\206" },
    { "supset", "\342\212\203" }, { "cup", "\342\210\252" }, { "cap", "\342\210\251" }, { "emptyset", "\342\210\205" }, { "forall", "\342\210\200" }, { "exists", "\342\210\203" },
    { "neg", "\302\254" }, { "land", "\342\210\247" }, { "lor", "\342\210\250" }, { "ldots", "\342\200\246" }, { "dots", "\342\200\246" }, { "cdots", "\342\213\257" },
    { "circ", "\342\210\230" }, { "degree", "\302\260" }, { "prime", "\342\200\262" }, { "langle", "\342\237\250" }, { "rangle", "\342\237\251" }, { "ell", "\342\204\223" },
    { "hbar", "\342\204\217" }, { "perp", "\342\212\245" }, { "parallel", "\342\210\245" }, { "angle", "\342\210\240" }, { "bullet", "\342\200\242" }, { "star", "\342\213\206" },
    { "euro", "\342\202\254" }, { "copyright", "\302\251" }, { "S", "\302\247" }, { "textbackslash", "\\" }, { "textasciitilde", "~" }, { "textasciicircum", "^" }, { "textless", "<" }, { "textgreater", ">" }, { "textbar", "|" }, { "LaTeX", "LaTeX" }, { "TeX", "TeX" },
    { "sin", "sin" }, { "cos", "cos" }, { "tan", "tan" }, { "log", "log" }, { "ln", "ln" }, { "exp", "exp" }, { "lim", "lim" }, { "max", "max" }, { "min", "min" },
    { "det", "det" }, { "sup", "sup" }, { "inf", "inf" }, { "arg", "arg" }, { "deg", "deg" }, { "gcd", "gcd" }, { "mod", "mod" },
    { "quad", " " }, { "qquad", "  " }, { "enspace", " " }, { "lbrace", "{" }, { "rbrace", "}" }, { "vert", "|" }, { "mid", "|" }, { "backslash", "\\" } };
struct tx { const char *s; uint32_t n; struct cb c; uint32_t ta, tb, aa, ab, fa, fb; int prof, en_nota; };
static int tx_letra(char ch) { return (ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z'); }
static uint32_t tx_blancos(const struct tx *x, uint32_t i, uint32_t b) { while (i < b && (x->s[i] == ' ' || x->s[i] == '\t' || x->s[i] == '\n' || x->s[i] == '\r')) i++; return i; }
static int tx_grupo(const struct tx *x, uint32_t *i, uint32_t b, char ab, char ci, uint32_t *ga, uint32_t *gb)   /* {...} (o [...]) en *i */
{
    uint32_t j = tx_blancos(x, *i, b);
    if (j >= b || x->s[j] != ab) return 0;
    int prof = 0; uint32_t k = j;
    for (; k < b; k++) {
        char ch = x->s[k];
        if (ch == '\\' && k + 1 < b) { k++; continue; }
        if (ch == '%') { while (k < b && x->s[k] != '\n') k++; continue; }
        if (ch == ab) prof++; else if (ch == ci && --prof == 0) break;
    }
    if (k >= b) return 0;
    *ga = j + 1; *gb = k; *i = k + 1; return 1;
}
static uint32_t tx_fin_entorno(const struct tx *x, uint32_t i, uint32_t b, const char *env, uint32_t ln, uint32_t *tras)   /* donde empieza su \end{env} */
{
    int prof = 1;
    for (uint32_t k = i; k + 5 + ln < b; k++) {
        if (x->s[k] == '%') { while (k < b && x->s[k] != '\n') k++; continue; }
        if (x->s[k] != '\\') continue;
        int ini = x->s[k + 1] == 'b' && k + 7 + ln <= b && x->s[k + 2] == 'e' && x->s[k + 3] == 'g' && x->s[k + 4] == 'i' && x->s[k + 5] == 'n' && x->s[k + 6] == '{';
        int fin = x->s[k + 1] == 'e' && x->s[k + 2] == 'n' && x->s[k + 3] == 'd' && x->s[k + 4] == '{';
        uint32_t q = k + (ini ? 7 : fin ? 5 : 0);
        if (!ini && !fin) { k++; continue; }
        if (q + ln >= b || x->s[q + ln] != '}') continue;
        uint32_t z = 0; while (z < ln && x->s[q + z] == env[z]) z++;
        if (z < ln) continue;
        if (ini) prof++;
        else if (--prof == 0) { *tras = q + ln + 1; return k; }
    }
    *tras = b; return b;
}
static void tx_cuerpo(struct tx *x, uint32_t a, uint32_t b);
static void tx_salida(struct tx *x, const char *t) { cb_txt(&x->c, t, sl(t)); }
static void tx_con(struct tx *x, uint32_t a, uint32_t b, uint8_t fl, int mono, uint16_t enl)   /* el grupo con esas marcas */
{
    uint8_t f0 = x->c.fl, m0 = x->c.mono; uint16_t e0 = x->c.enl;
    x->c.fl |= fl; if (fl & DCF_SUP) x->c.fl &= (uint8_t)~DCF_SUB; if (fl & DCF_SUB) x->c.fl &= (uint8_t)~DCF_SUP;
    if (mono) x->c.mono = 1;
    if (enl) x->c.enl = enl;
    tx_cuerpo(x, a, b);
    x->c.fl = f0; x->c.mono = m0; x->c.enl = e0;
}
static void tx_acento(struct tx *x, char ac, char letra)
{
    static const char *const L = "aeiouAEIOUnN";
    static const char *const AG[] = { "\303\241", "\303\251", "\303\255", "\303\263", "\303\272", "\303\201", "\303\211", "\303\215", "\303\223", "\303\232" };
    static const char *const DI[] = { "\303\244", "\303\253", "\303\257", "\303\266", "\303\274", "\303\204", "\303\213", "\303\217", "\303\226", "\303\234" };
    static const char *const GR[] = { "\303\240", "\303\250", "\303\254", "\303\262", "\303\271", "\303\200", "\303\210", "\303\214", "\303\222", "\303\231" };
    int k = -1; for (int i = 0; L[i]; i++) if (L[i] == letra) k = i;
    if (ac == '~' && (letra == 'n' || letra == 'N')) { tx_salida(x, letra == 'n' ? "\303\261" : "\303\221"); return; }
    if (letra == 'i' && ac != '~') k = 2;
    if (k >= 0 && k < 10) { tx_salida(x, ac == '\'' ? AG[k] : ac == '"' ? DI[k] : ac == '`' ? GR[k] : AG[k]); return; }
    char t[2] = { letra, 0 }; tx_salida(x, t);
}
static void tx_math(struct tx *x, uint32_t a, uint32_t b);
static void tx_math_arg(struct tx *x, uint32_t *i, uint32_t b, uint8_t fl)   /* ^{...} o ^x */
{
    uint32_t ga, gb; uint8_t f0 = x->c.fl;
    x->c.fl = (uint8_t)((x->c.fl & ~(DCF_SUP | DCF_SUB)) | fl);
    if (tx_grupo(x, i, b, '{', '}', &ga, &gb)) tx_math(x, ga, gb);
    else { uint32_t j = tx_blancos(x, *i, b); if (j < b) { uint32_t e = j + 1; if (x->s[j] == '\\') { e = j + 1; while (e < b && tx_letra(x->s[e])) e++; if (e == j + 1 && e < b) e++; } else { uint32_t L = u8_largo(x->s, j, b); e = j + (L ? L : 1); } tx_math(x, j, e); *i = e; } }
    x->c.fl = f0;
}
static void tx_math(struct tx *x, uint32_t a, uint32_t b)            /* una formula, en texto: simbolos, superindices y subindices */
{
    if (++x->prof > 48) { x->prof--; return; }
    for (uint32_t i = a; i < b; ) {
        char ch = x->s[i];
        if (ch == '^' || ch == '_') { i++; tx_math_arg(x, &i, b, ch == '^' ? DCF_SUP : DCF_SUB); continue; }
        if (ch == '{' ) { uint32_t ga, gb; if (tx_grupo(x, &i, b, '{', '}', &ga, &gb)) tx_math(x, ga, gb); else i++; continue; }
        if (ch == '}' || ch == '$') { i++; continue; }
        if (ch == '&') { cb_txt(&x->c, " ", 1); i++; continue; }
        if (ch == '%') { while (i < b && x->s[i] != '\n') i++; continue; }
        if (ch == '\\') {
            uint32_t j = i + 1; while (j < b && tx_letra(x->s[j])) j++;
            if (j == i + 1) { if (j < b && x->s[j] == '\\') { cb_fin_par(&x->c); x->c.alin = DCA_CENTRO; } else if (j < b && (x->s[j] == '{' || x->s[j] == '}' || x->s[j] == '%' || x->s[j] == '$' || x->s[j] == '#' || x->s[j] == '&' || x->s[j] == '_')) cb_txt(&x->c, x->s + j, 1); else cb_txt(&x->c, " ", 1); i = j + 1; continue; }
            char nm[24]; uint32_t L = j - i - 1 < 23 ? j - i - 1 : 23; for (uint32_t z = 0; z < L; z++) nm[z] = x->s[i + 1 + z]; nm[L] = 0;
            i = j;
            uint32_t ga, gb, ha, hb;
            if (igual(nm, "frac") || igual(nm, "dfrac") || igual(nm, "tfrac") || igual(nm, "cfrac") || igual(nm, "binom")) {
                if (tx_grupo(x, &i, b, '{', '}', &ga, &gb) && tx_grupo(x, &i, b, '{', '}', &ha, &hb)) {
                    int c1 = gb - ga > 1, c2 = hb - ha > 1, bin = igual(nm, "binom");
                    if (c1 || bin) cb_txt(&x->c, "(", 1);
                    tx_math(x, ga, gb);
                    if (c1 && !bin) cb_txt(&x->c, ")", 1);
                    cb_txt(&x->c, bin ? " sobre " : "/", bin ? 7 : 1);
                    if (c2 && !bin) cb_txt(&x->c, "(", 1);
                    tx_math(x, ha, hb);
                    if (c2 || bin) cb_txt(&x->c, ")", 1);
                }
                continue;
            }
            if (igual(nm, "sqrt")) { (void)tx_grupo(x, &i, b, '[', ']', &ga, &gb); if (tx_grupo(x, &i, b, '{', '}', &ga, &gb)) { tx_salida(x, "\342\210\232("); tx_math(x, ga, gb); cb_txt(&x->c, ")", 1); } continue; }
            if (igual(nm, "mathbf") || igual(nm, "boldsymbol") || igual(nm, "bm")) { if (tx_grupo(x, &i, b, '{', '}', &ga, &gb)) { uint8_t f0 = x->c.fl; x->c.fl |= DCF_B; tx_math(x, ga, gb); x->c.fl = f0; } continue; }
            if (igual(nm, "text") || igual(nm, "mathrm") || igual(nm, "mathit") || igual(nm, "mathsf") || igual(nm, "mathtt") || igual(nm, "mathcal") || igual(nm, "mathbb") || igual(nm, "operatorname") || igual(nm, "mbox") || igual(nm, "textrm")) { if (tx_grupo(x, &i, b, '{', '}', &ga, &gb)) tx_cuerpo(x, ga, gb); continue; }
            if (igual(nm, "left") || igual(nm, "right") || igual(nm, "big") || igual(nm, "Big") || igual(nm, "bigg") || igual(nm, "Bigg") || igual(nm, "bigl") || igual(nm, "bigr") || igual(nm, "displaystyle") || igual(nm, "textstyle") || igual(nm, "limits") || igual(nm, "nolimits") || igual(nm, "label") || igual(nm, "nonumber") || igual(nm, "notag")) {
                if (igual(nm, "label")) (void)tx_grupo(x, &i, b, '{', '}', &ga, &gb);
                else if (i < b && x->s[i] == '.') i++;
                continue;
            }
            if (igual(nm, "hat") || igual(nm, "bar") || igual(nm, "vec") || igual(nm, "tilde") || igual(nm, "dot") || igual(nm, "overline") || igual(nm, "widehat") || igual(nm, "underline")) { if (tx_grupo(x, &i, b, '{', '}', &ga, &gb)) tx_math(x, ga, gb); continue; }
            const char *u = 0; for (uint32_t k = 0; k < sizeof TXS / sizeof TXS[0]; k++) if (igual(nm, TXS[k].n)) { u = TXS[k].u; break; }
            static const char *const REL[] = { "leq", "le", "geq", "ge", "neq", "ne", "approx", "equiv", "sim", "propto", "to", "rightarrow", "leftarrow", "Rightarrow", "Leftarrow", "iff", "implies",
                "leftrightarrow", "mapsto", "in", "notin", "subset", "subseteq", "supset", "cup", "cap", "times", "cdot", "div", "pm", "mp", "land", "lor", 0 };
            int rel = 0; for (int k = 0; REL[k]; k++) if (igual(nm, REL[k])) rel = 1;
            if (rel) cb_txt(&x->c, " ", 1);
            if (u) tx_salida(x, u); else tx_salida(x, nm);
            if (rel) { cb_txt(&x->c, " ", 1); x->c.sp = 1; }
            continue;
        }
        if (ch == ' ' || ch == '\n' || ch == '\t' || ch == '\r') { i++; continue; }  /* en las formulas los blancos no cuentan */
        uint32_t L = u8_largo(x->s, i, b); if (!L) L = 1;
        if (ch == '=' || ch == '+' || ch == '<' || ch == '>' || (ch == '-' && i > a)) { cb_txt(&x->c, " ", 1); cb_txt(&x->c, x->s + i, 1); cb_txt(&x->c, " ", 1); x->c.sp = 1; }
        else { if (cb_par(&x->c)) { x->prof--; return; } pon_txt(x->c.d, x->s + i, L, cb_f(&x->c)); x->c.sp = 0; }
        i += L;
    }
    x->prof--;
}
static void tx_tabla(struct tx *x, uint32_t sa, uint32_t sb, uint32_t a, uint32_t b)   /* \begin{tabular}{spec} ... */
{
    int nc = 0; for (uint32_t k = sa; k < sb; k++) { char ch = x->s[k]; if (ch == '{') { int p = 1; while (++k < sb && p) { if (x->s[k] == '{') p++; else if (x->s[k] == '}') p--; } k--; continue; } if (ch == 'l' || ch == 'c' || ch == 'r' || ch == 'p' || ch == 'm' || ch == 'b' || ch == 'X') nc++; }
    if (nc < 1) nc = 1;
    if (nc > DC_MAXCOL) nc = DC_MAXCOL;
    if (x->c.tb) { tx_cuerpo(x, a, b); return; }                     /* una tabla dentro de otra: texto */
    cb_fin_par(&x->c);
    struct dc_tbl td; zero(&td, sizeof td); td.ncol = (uint8_t)nc; td.marcas = DCB_TODOS;
    int32_t w = 9000 / nc; if (w < DC_COL_MIN) w = DC_COL_MIN; for (int k = 0; k < nc; k++) td.ancho[k] = (uint16_t)w;
    x->c.tb = (uint16_t)dc_tabla_def(x->c.d, &td); if (!x->c.tb) { tx_cuerpo(x, a, b); return; }
    x->c.tb_ncol = nc; x->c.tb_fila = -1;
    int e0 = x->c.estilo, a0 = x->c.alin; x->c.estilo = DCE_NORMAL;
    uint32_t i = a;
    while (i < b) {
        uint32_t fin = i; int prof = 0;                               /* la fila: hasta \\ fuera de llaves */
        while (fin < b) { char ch = x->s[fin]; if (ch == '{') prof++; else if (ch == '}') prof--; else if (ch == '\\' && fin + 1 < b) { if (x->s[fin + 1] == '\\' && prof <= 0) break; fin++; } else if (ch == '%') { while (fin < b && x->s[fin] != '\n') fin++; continue; } fin++; }
        int vacia = 1; for (uint32_t k = i; k < fin; ) { if (x->s[k] == '\\') { uint32_t j = k + 1; while (j < fin && tx_letra(x->s[j])) j++; char nm[16]; uint32_t L = j - k - 1 < 15 ? j - k - 1 : 15; for (uint32_t z = 0; z < L; z++) nm[z] = x->s[k + 1 + z]; nm[L] = 0;
                if (igual(nm, "hline") || igual(nm, "toprule") || igual(nm, "midrule") || igual(nm, "bottomrule")) { k = j; continue; }
                if (igual(nm, "cline") || igual(nm, "cmidrule")) { k = j; uint32_t ga, gb; (void)tx_grupo(x, &k, fin, '(', ')', &ga, &gb); (void)tx_grupo(x, &k, fin, '{', '}', &ga, &gb); continue; } }
            if (x->s[k] != ' ' && x->s[k] != '\n' && x->s[k] != '\t' && x->s[k] != '\r') { vacia = 0; break; } k++; }
        if (!vacia) {
            x->c.tb_fila++; x->c.tb_col = -1;
            uint32_t ca = i; prof = 0;
            for (uint32_t k = i; k <= fin; k++) {
                char ch = k < fin ? x->s[k] : '&';
                if (k < fin && ch == '\\' && k + 1 < fin) { k++; continue; }
                if (ch == '{') prof++; else if (ch == '}') prof--;
                if (ch != '&' || (prof > 0 && k < fin)) continue;
                if (x->c.tb_col + 1 < nc) { x->c.tb_col++; x->c.tc_pars = 0; x->c.alin = DCA_IZQ; tx_cuerpo(x, ca, k); if (!x->c.tc_pars) cb_celda_vacia(&x->c); cb_fin_par(&x->c); }
                else tx_cuerpo(x, ca, k);
                ca = k + 1;
            }
            while (x->c.tb_col + 1 < nc) { x->c.tb_col++; x->c.tc_pars = 0; cb_celda_vacia(&x->c); }
            if (x->c.tb_fila > 60000) break;
        }
        i = fin + 2;
    }
    cb_fin_par(&x->c);
    if (x->c.tb_fila < 0) { x->c.tb_fila = 0; for (int k = 0; k < nc; k++) { x->c.tb_col = k; x->c.tc_pars = 0; cb_celda_vacia(&x->c); } }
    else if (x->c.tb_fila > 0) {                                      /* la primera fila toda en negrita: la de encabezado (como la escribe SOMA) */
        struct dc_doc *d = x->c.d; uint32_t a = d->np, z = 0; int toda = 1;
        for (uint32_t k = d->np; k-- > 0 && d->p[k].tabla == x->c.tb; ) { a = k; }
        for (z = a; z < d->np && d->p[z].tabla == x->c.tb && d->p[z].fila == 0; z++) {
            const struct dc_par *p = &d->p[z]; if (!p->n) { toda = 0; break; }
            for (uint32_t q = 0; q < p->n && toda; q++) if (!(dc_atr_de(d, p->f[q])->fl & DCF_B)) toda = 0;
        }
        if (toda && z > a) {
            d->tb[x->c.tb - 1].marcas |= DCT_CAB;
            for (uint32_t k = a; k < z; k++) { struct dc_pos p0 = { k, 0 }, p1 = { k, d->p[k].n }; dc_formato(d, p0, p1, DCF_B, 0); d->p[k].fm = (uint16_t)(d->p[k].fm & ~DCF_B); }
        }
    }
    x->c.tb = 0; x->c.tb_col = -1; x->c.estilo = e0; x->c.alin = a0;
}
static int tx_salta_cmd(const char *nm)                               /* ordenes sin texto: se saltan con sus argumentos */
{
    static const char *const S[] = { "label", "ref", "eqref", "pageref", "vspace", "hspace", "vskip", "hskip", "setlength", "addtolength", "setcounter", "addtocounter",
        "usepackage", "documentclass", "newcommand", "renewcommand", "providecommand", "newenvironment", "pagestyle", "thispagestyle", "bibliographystyle", "bibliography",
        "includegraphics", "color", "geometry", "hypersetup", "graphicspath", "linespread", "fontsize", "selectfont", "cline", "cmidrule", "input", "include", "index",
        "tableofcontents", "listoffigures", "listoftables", "maketitle", "newline", "linebreak", "noindent", "indent", "centering", "raggedright", "raggedleft",
        "small", "footnotesize", "scriptsize", "tiny", "large", "Large", "LARGE", "huge", "Huge", "normalsize", "bfseries", "itshape", "ttfamily", "rmfamily", "sffamily",
        "hline", "toprule", "midrule", "bottomrule", "smallskip", "medskip", "bigskip", "hfill", "vfill", "par", "relax", "protect", "today", "appendix", "nocite", 0 };
    for (int k = 0; S[k]; k++) if (igual(nm, S[k])) return 1;
    return 0;
}
static void tx_titulo(struct tx *x)                                   /* \maketitle */
{
    if (x->tb > x->ta) { cb_bloque(&x->c, DCE_T1, DCA_CENTRO); tx_cuerpo(x, x->ta, x->tb); }
    if (x->ab > x->aa) { cb_bloque(&x->c, DCE_NORMAL, DCA_CENTRO); tx_cuerpo(x, x->aa, x->ab); }
    if (x->fb > x->fa) { cb_bloque(&x->c, DCE_NORMAL, DCA_CENTRO); tx_cuerpo(x, x->fa, x->fb); }
    cb_bloque(&x->c, DCE_NORMAL, DCA_IZQ);
}
static void tx_cuerpo(struct tx *x, uint32_t a, uint32_t b)
{
    if (++x->prof > 64) { x->prof--; return; }
    for (uint32_t i = a; i < b; ) {
        char ch = x->s[i];
        if (ch == '%') { while (i < b && x->s[i] != '\n') i++; continue; }
        if (ch == '\n') {                                             /* una linea en blanco: otro parrafo */
            uint32_t j = i + 1; while (j < b && (x->s[j] == ' ' || x->s[j] == '\t' || x->s[j] == '\r')) j++;
            if (j < b && x->s[j] == '\n') { int e = x->c.estilo; cb_fin_par(&x->c); if (DCE_ES_TITULO(e)) x->c.estilo = DCE_NORMAL; i = j + 1; continue; }
            cb_txt(&x->c, " ", 1); i++; continue;
        }
        if (ch == '~') { cb_txt(&x->c, " ", 1); i++; continue; }
        if (ch == '{' || ch == '}') { i++; continue; }
        if (ch == '-' && i + 1 < b && x->s[i + 1] == '-') { if (i + 2 < b && x->s[i + 2] == '-') { tx_salida(x, "\342\200\224"); i += 3; } else { tx_salida(x, "\342\200\223"); i += 2; } continue; }
        if (ch == '`' && i + 1 < b && x->s[i + 1] == '`') { tx_salida(x, "\342\200\234"); i += 2; continue; }
        if (ch == '\'' && i + 1 < b && x->s[i + 1] == '\'') { tx_salida(x, "\342\200\235"); i += 2; continue; }
        if (ch == '$') {                                              /* $...$ y $$...$$ */
            int doble = i + 1 < b && x->s[i + 1] == '$'; uint32_t ia = i + (doble ? 2 : 1), j = ia;
            while (j < b && !(x->s[j] == '$' && x->s[j - 1] != '\\')) j++;
            if (doble) { cb_bloque(&x->c, x->c.estilo, DCA_CENTRO); tx_math(x, ia, j); cb_bloque(&x->c, DCE_NORMAL, DCA_IZQ); i = j + 2 < b ? j + 2 : b; }
            else { tx_math(x, ia, j); i = j + 1; }
            continue;
        }
        if (ch != '\\') { uint32_t j = i + 1; while (j < b && x->s[j] != '\\' && x->s[j] != '%' && x->s[j] != '\n' && x->s[j] != '$' && x->s[j] != '{' && x->s[j] != '}' && x->s[j] != '~' && x->s[j] != '-' && x->s[j] != '`' && x->s[j] != '\'') j++; cb_txt(&x->c, x->s + i, j - i); i = j; continue; }
        /* una orden */
        uint32_t j = i + 1;
        if (j >= b) break;
        char c1 = x->s[j];
        if (c1 == '\\') { cb_fin_par(&x->c); i = j + 1; (void)tx_grupo(x, &i, b, '[', ']', &j, &j); continue; }
        if (c1 == '(' || c1 == '[') {                                 /* \( \) y \[ \] */
            char ci = c1 == '(' ? ')' : ']'; uint32_t k = j + 1; while (k + 1 < b && !(x->s[k] == '\\' && x->s[k + 1] == ci)) k++;
            if (c1 == '[') { cb_bloque(&x->c, x->c.estilo, DCA_CENTRO); tx_math(x, j + 1, k); cb_bloque(&x->c, DCE_NORMAL, DCA_IZQ); } else tx_math(x, j + 1, k);
            i = k + 2; continue;
        }
        if (c1 == '\'' || c1 == '"' || c1 == '`' || c1 == '^' || c1 == '~') {   /* acentos */
            uint32_t k = j + 1, ga, gb; char letra = 0;
            if (tx_grupo(x, &k, b, '{', '}', &ga, &gb)) { if (gb > ga) letra = x->s[ga] == '\\' && ga + 1 < gb ? x->s[ga + 1] : x->s[ga]; }
            else if (k < b) { letra = x->s[k]; k++; }
            if (letra) tx_acento(x, c1, letra);
            i = k; continue;
        }
        if (!tx_letra(c1)) { if (c1 == ',' || c1 == ';' || c1 == ':' || c1 == ' ' || c1 == '!') cb_txt(&x->c, " ", c1 == '!' ? 0u : 1u); else cb_txt(&x->c, x->s + j, 1); i = j + 1; continue; }
        while (j < b && tx_letra(x->s[j])) j++;
        int estrella = j < b && x->s[j] == '*'; uint32_t L = j - i - 1;
        char nm[24]; if (L > 23) L = 23; for (uint32_t z = 0; z < L; z++) nm[z] = x->s[i + 1 + z]; nm[L] = 0;
        i = j + (uint32_t)estrella;
        uint32_t ga, gb, ha, hb;
        if (igual(nm, "section") || igual(nm, "subsection") || igual(nm, "subsubsection") || igual(nm, "chapter") || igual(nm, "part")) {
            (void)tx_grupo(x, &i, b, '[', ']', &ga, &gb);
            if (tx_grupo(x, &i, b, '{', '}', &ga, &gb)) { int e = nm[0] == 'c' || nm[0] == 'p' || igual(nm, "section") ? DCE_T1 : igual(nm, "subsection") ? DCE_T2 : DCE_T3, al = x->c.alin; cb_bloque(&x->c, e, al); tx_cuerpo(x, ga, gb); cb_bloque(&x->c, DCE_NORMAL, al); }
            continue;
        }
        if (igual(nm, "paragraph") || igual(nm, "subparagraph")) { if (tx_grupo(x, &i, b, '{', '}', &ga, &gb)) { cb_fin_par(&x->c); tx_con(x, ga, gb, DCF_B, 0, 0); cb_txt(&x->c, " ", 1); } continue; }
        if (igual(nm, "title")) { (void)tx_grupo(x, &i, b, '[', ']', &ga, &gb); if (tx_grupo(x, &i, b, '{', '}', &ga, &gb)) { x->ta = ga; x->tb = gb; } continue; }
        if (igual(nm, "author")) { if (tx_grupo(x, &i, b, '{', '}', &ga, &gb)) { x->aa = ga; x->ab = gb; } continue; }
        if (igual(nm, "date")) { if (tx_grupo(x, &i, b, '{', '}', &ga, &gb)) { x->fa = ga; x->fb = gb; } continue; }
        if (igual(nm, "maketitle")) { tx_titulo(x); continue; }
        if (igual(nm, "and")) { int ab = x->c.abierto; cb_fin_par(&x->c); x->c.abierto = ab; x->c.sp = 0; cb_txt(&x->c, ", ", 2); continue; }   /* sin el blanco de antes */
        uint8_t m = igual(nm, "textbf") || igual(nm, "bf") ? DCF_B : igual(nm, "textit") || igual(nm, "emph") || igual(nm, "textsl") || igual(nm, "it") ? DCF_I : igual(nm, "underline") || igual(nm, "uline") ? DCF_U :
                    igual(nm, "sout") || igual(nm, "st") ? DCF_S : igual(nm, "textsuperscript") ? DCF_SUP : igual(nm, "textsubscript") ? DCF_SUB : 0;
        int mono = igual(nm, "texttt") || igual(nm, "verb");
        if (igual(nm, "verb") && i < b) { char del = x->s[i]; uint32_t k = i + 1; while (k < b && x->s[k] != del) k++; uint8_t m0 = x->c.mono; x->c.mono = 1; cb_txt(&x->c, x->s + i + 1, k - i - 1); x->c.mono = m0; i = k + 1; continue; }
        if (m || mono || igual(nm, "textsc") || igual(nm, "textsf") || igual(nm, "textrm") || igual(nm, "textnormal") || igual(nm, "mbox") || igual(nm, "text") || igual(nm, "textup")) {
            if (tx_grupo(x, &i, b, '{', '}', &ga, &gb)) tx_con(x, ga, gb, m, mono, 0);
            continue;
        }
        if (igual(nm, "textcolor")) {
            uint32_t oa = 0, ob = 0; int hx = tx_grupo(x, &i, b, '[', ']', &oa, &ob);
            if (tx_grupo(x, &i, b, '{', '}', &ga, &gb) && tx_grupo(x, &i, b, '{', '}', &ha, &hb)) {
                uint32_t col = 0;
                if (hx && ob - oa == 4 && (x->s[oa] | 32) == 'h' && gb - ga == 6) { col = 0; for (uint32_t q = ga; q < gb; q++) { int v = h_hex(x->s[q]); if (v < 0) { col = 0; break; } col = col << 4 | (uint32_t)v; } col = DC_RGB(col); }
                else { static const struct { const char *n; uint32_t c; } C[] = { { "red", 0xDC2626 }, { "blue", 0x1D4ED8 }, { "green", 0x15803D }, { "orange", 0xEA580C }, { "purple", 0x7E22CE }, { "gray", 0x6B7280 }, { "grey", 0x6B7280 }, { "cyan", 0x0891B2 }, { "magenta", 0xC026D3 }, { "brown", 0x92400E }, { "teal", 0x0F766E } };
                       char cn[12]; uint32_t L2 = gb - ga < 11 ? gb - ga : 11; for (uint32_t z = 0; z < L2; z++) cn[z] = x->s[ga + z]; cn[L2] = 0;
                       for (uint32_t k = 0; k < sizeof C / sizeof C[0]; k++) if (igual(cn, C[k].n)) col = DC_RGB(C[k].c); }
                uint32_t c0 = x->c.ex.color; if (col) x->c.ex.color = col; tx_cuerpo(x, ha, hb); x->c.ex.color = c0;
            }
            continue;
        }
        if (igual(nm, "href")) {
            if (tx_grupo(x, &i, b, '{', '}', &ga, &gb) && tx_grupo(x, &i, b, '{', '}', &ha, &hb)) { char u[DC_URL_MAX + 1]; uint32_t k = 0; for (uint32_t q = ga; q < gb && k < DC_URL_MAX; q++) if (x->s[q] != '\\') u[k++] = x->s[q]; u[k] = 0; tx_con(x, ha, hb, 0, 0, dc_url_id(u, k)); }
            continue;
        }
        if (igual(nm, "url")) { if (tx_grupo(x, &i, b, '{', '}', &ga, &gb)) { uint16_t id = dc_url_id(x->s + ga, gb - ga); uint16_t e0 = x->c.enl; uint8_t m0 = x->c.mono; x->c.enl = id; x->c.mono = 1; cb_txt(&x->c, x->s + ga, gb - ga); x->c.enl = e0; x->c.mono = m0; } continue; }
        if (igual(nm, "footnote")) {                                     /* SOMA_459_NOTAS: una nota de verdad (dentro de otra, entre parentesis) */
            (void)tx_grupo(x, &i, b, '[', ']', &ga, &gb);
            if (!tx_grupo(x, &i, b, '{', '}', &ga, &gb)) continue;
            int k = x->en_nota || x->c.tb ? -1 : dc_nota_nueva(x->c.d);
            if (k < 0 || cb_par(&x->c)) { cb_txt(&x->c, " (", 2); tx_cuerpo(x, ga, gb); cb_txt(&x->c, ")", 1); continue; }
            uint8_t f0 = x->c.fl; x->c.fl &= (uint8_t)~(DCF_SUP | DCF_SUB);
            while (x->c.d->p[x->c.d->np - 1].n && x->c.d->p[x->c.d->np - 1].t[x->c.d->p[x->c.d->np - 1].n - 1] == ' ' && x->c.sp) { struct dc_par *pp = &x->c.d->p[x->c.d->np - 1]; struct dc_pos a0 = { x->c.d->np - 1, pp->n - 1 }, a1 = { x->c.d->np - 1, pp->n }; dc_borra(x->c.d, a0, a1); }   /* sin blanco delante */
            dc_inserta_nota(x->c.d, dc_fin(x->c.d), k, cb_f(&x->c)); x->c.fl = f0; x->c.sp = 0;
            struct cb c0 = x->c; struct dc_doc *nd = c0.d->nota[k];
            zero(&x->c, sizeof x->c); x->c.d = nd; x->c.primero = 1; x->c.sp = 1; x->c.tb_col = -1; x->en_nota = 1;
            tx_cuerpo(x, ga, gb); cb_fin_par(&x->c); tablas_fuera(nd); nota_arregla(nd);
            x->en_nota = 0; x->c = c0;
            continue;
        }
        if (igual(nm, "cite")) { (void)tx_grupo(x, &i, b, '[', ']', &ga, &gb); if (tx_grupo(x, &i, b, '{', '}', &ga, &gb)) { cb_txt(&x->c, "[", 1); cb_txt(&x->c, x->s + ga, gb - ga); cb_txt(&x->c, "]", 1); } continue; }
        if (igual(nm, "caption")) { (void)tx_grupo(x, &i, b, '[', ']', &ga, &gb); if (tx_grupo(x, &i, b, '{', '}', &ga, &gb)) { int e = x->c.estilo, al = x->c.alin; cb_bloque(&x->c, DCE_NORMAL, DCA_CENTRO); tx_con(x, ga, gb, DCF_I, 0, 0); cb_bloque(&x->c, e, al); } continue; }
        if (igual(nm, "item")) {
            int e = x->c.nlista ? x->c.lista[(x->c.nlista > 8 ? 8 : x->c.nlista) - 1] : DCE_VINETA;
            cb_bloque(&x->c, e == DCE_NORMAL ? DCE_NORMAL : e, DCA_IZQ);
            if (tx_grupo(x, &i, b, '[', ']', &ga, &gb)) { tx_con(x, ga, gb, DCF_B, 0, 0); cb_txt(&x->c, " ", 1); }
            continue;
        }
        if (igual(nm, "includegraphics")) {                          /* SOMA_458: el archivo, para quien abre el documento */
            uint32_t mm = 0;
            if (tx_grupo(x, &i, b, '[', ']', &ga, &gb)) for (uint32_t q = ga; q + 6 < gb; q++) if (x->s[q] == 'w' && x->s[q + 1] == 'i' && x->s[q + 2] == 'd' && x->s[q + 3] == 't' && x->s[q + 4] == 'h' && x->s[q + 5] == '=') {
                uint32_t z = q + 6, v = 0, fr = 0, fd = 1; while (z < gb && x->s[z] >= '0' && x->s[z] <= '9' && v < 10000) v = v * 10 + (uint32_t)(x->s[z++] - '0');
                if (z < gb && x->s[z] == '.') { z++; while (z < gb && x->s[z] >= '0' && x->s[z] <= '9' && fd < 1000) { fr = fr * 10 + (uint32_t)(x->s[z++] - '0'); fd *= 10; } }
                uint32_t mil = v * 1000 + fr * 1000 / fd;                    /* milesimas de la unidad */
                if (z + 1 < gb && x->s[z] == 'm' && x->s[z + 1] == 'm') mm = mil / 1000;
                else if (z + 1 < gb && x->s[z] == 'c' && x->s[z + 1] == 'm') mm = mil / 100;
                else if (z + 1 < gb && x->s[z] == 'i' && x->s[z + 1] == 'n') mm = mil * 254 / 10000;
                else if (z < gb && x->s[z] == '\\') mm = mil * 150 / 1000;   /* \textwidth y compania: unos 15 cm */
                break;
            }
            if (tx_grupo(x, &i, b, '{', '}', &ga, &gb)) cb_marca_img(&x->c, x->s + ga, gb - ga, mm);
            continue;
        }
        if (igual(nm, "bibitem")) { (void)tx_grupo(x, &i, b, '[', ']', &ga, &gb); (void)tx_grupo(x, &i, b, '{', '}', &ga, &gb); cb_bloque(&x->c, DCE_NUMERADA, DCA_IZQ); continue; }
        if (igual(nm, "newpage") || igual(nm, "clearpage") || igual(nm, "pagebreak") || igual(nm, "cleardoublepage")) { cb_fin_par(&x->c); x->c.salto = 1; continue; }
        if (igual(nm, "par")) { cb_fin_par(&x->c); continue; }
        if (igual(nm, "centering")) { x->c.alin = DCA_CENTRO; continue; }
        if (igual(nm, "begin")) {
            if (!tx_grupo(x, &i, b, '{', '}', &ga, &gb)) continue;
            char env[24]; uint32_t le = gb - ga < 23 ? gb - ga : 23; for (uint32_t z = 0; z < le; z++) env[z] = x->s[ga + z]; env[le] = 0;
            uint32_t tras, fin = tx_fin_entorno(x, i, b, x->s + ga, gb - ga, &tras);
            int e0 = x->c.estilo, a0 = x->c.alin;
            if (igual(env, "document")) tx_cuerpo(x, i, fin);
            else if (igual(env, "itemize") || igual(env, "enumerate") || igual(env, "description")) {
                cb_fin_par(&x->c);
                if (x->c.nlista < 8) x->c.lista[x->c.nlista] = igual(env, "enumerate") ? DCE_NUMERADA : igual(env, "description") ? DCE_NORMAL : DCE_VINETA;
                x->c.nlista++;
                (void)tx_grupo(x, &i, fin, '[', ']', &ha, &hb);
                tx_cuerpo(x, i, fin); cb_fin_par(&x->c); x->c.nlista--; x->c.estilo = e0;
            }
            else if (igual(env, "quote") || igual(env, "quotation") || igual(env, "verse")) { cb_bloque(&x->c, DCE_CITA, DCA_IZQ); tx_cuerpo(x, i, fin); cb_bloque(&x->c, e0, a0); }
            else if (igual(env, "abstract")) { cb_bloque(&x->c, DCE_NORMAL, DCA_CENTRO); { uint8_t f0 = x->c.fl; x->c.fl |= DCF_B; tx_salida(x, "Resumen"); x->c.fl = f0; } cb_bloque(&x->c, DCE_CITA, DCA_JUST); tx_cuerpo(x, i, fin); cb_bloque(&x->c, e0, a0); }
            else if (igual(env, "center") || igual(env, "flushright") || igual(env, "flushleft")) { cb_bloque(&x->c, x->c.estilo, env[0] == 'c' ? DCA_CENTRO : env[5] == 'r' ? DCA_DER : DCA_IZQ); tx_cuerpo(x, i, fin); cb_bloque(&x->c, e0, a0); }
            else if (igual(env, "tabular") || igual(env, "tabularx") || igual(env, "longtable") || igual(env, "tabular*")) {
                if (env[7] == 'x' || env[7] == '*') (void)tx_grupo(x, &i, fin, '{', '}', &ha, &hb);   /* el ancho */
                (void)tx_grupo(x, &i, fin, '[', ']', &ha, &hb);
                if (tx_grupo(x, &i, fin, '{', '}', &ha, &hb)) tx_tabla(x, ha, hb, i, fin);
            }
            else if (igual(env, "equation") || igual(env, "equation*") || igual(env, "align") || igual(env, "align*") || igual(env, "displaymath") || igual(env, "gather") || igual(env, "gather*") || igual(env, "multline") || igual(env, "multline*") || igual(env, "eqnarray") || igual(env, "eqnarray*")) {
                cb_bloque(&x->c, DCE_NORMAL, DCA_CENTRO); tx_math(x, i, fin); cb_bloque(&x->c, e0, a0);
            }
            else if (igual(env, "verbatim") || igual(env, "lstlisting") || igual(env, "minted")) {
                (void)tx_grupo(x, &i, fin, '[', ']', &ha, &hb); if (igual(env, "minted")) (void)tx_grupo(x, &i, fin, '{', '}', &ha, &hb);
                cb_bloque(&x->c, DCE_NORMAL, DCA_IZQ); uint8_t m0 = x->c.mono; int p0 = x->c.en_pre; x->c.mono = 1; x->c.en_pre = 1;
                uint32_t k = i; if (k < fin && x->s[k] == '\n') k++;
                cb_txt(&x->c, x->s + k, fin - k); x->c.mono = m0; x->c.en_pre = p0; cb_bloque(&x->c, e0, a0);
            }
            else if (igual(env, "thebibliography")) { (void)tx_grupo(x, &i, fin, '{', '}', &ha, &hb); cb_bloque(&x->c, DCE_T1, DCA_IZQ); tx_salida(x, "Referencias"); cb_bloque(&x->c, DCE_NORMAL, DCA_IZQ); tx_cuerpo(x, i, fin); cb_bloque(&x->c, e0, a0); }
            else if (igual(env, "figure") || igual(env, "figure*") || igual(env, "table") || igual(env, "table*")) { (void)tx_grupo(x, &i, fin, '[', ']', &ha, &hb); tx_cuerpo(x, i, fin); cb_bloque(&x->c, e0, a0); }
            else if (igual(env, "tikzpicture") || igual(env, "comment")) {}
            else tx_cuerpo(x, i, fin);
            i = tras; continue;
        }
        if (igual(nm, "end")) { (void)tx_grupo(x, &i, b, '{', '}', &ga, &gb); continue; }
        const char *u = 0; for (uint32_t k = 0; k < sizeof TXS / sizeof TXS[0]; k++) if (igual(nm, TXS[k].n)) { u = TXS[k].u; break; }
        if (u && !igual(nm, "S") && !igual(nm, "sup") && !igual(nm, "inf") && !igual(nm, "int") && !igual(nm, "in") && !igual(nm, "to") && !igual(nm, "le") && !igual(nm, "ge") && !igual(nm, "ne")) { tx_salida(x, u); if (i < b && x->s[i] == '{' && i + 1 < b && x->s[i + 1] == '}') i += 2; continue; }
        if (tx_salta_cmd(nm)) { while (tx_grupo(x, &i, b, '[', ']', &ga, &gb) || tx_grupo(x, &i, b, '{', '}', &ga, &gb)) {} continue; }
        /* otra orden: su ultimo argumento entre llaves, como texto (\textcolor, \multicolumn, \mbox...) */
        (void)tx_grupo(x, &i, b, '[', ']', &ga, &gb);
        uint32_t la = 0, lb = 0; while (tx_grupo(x, &i, b, '{', '}', &ga, &gb)) { la = ga; lb = gb; }
        if (lb > la) tx_cuerpo(x, la, lb);
    }
    x->prof--;
}
static int dc_de_latex(struct dc_doc *d, const char *s, uint32_t n)
{
    if (dc_nuevo(d)) return -2;
    struct tx x; zero(&x, sizeof x); x.s = s; x.n = n; x.c.d = d; x.c.primero = 1; x.c.sp = 1; x.c.tb_col = -1;
    uint32_t i = 0, ini = 0;                                          /* el preambulo: solo el titulo, el autor y la fecha */
    for (uint32_t k = 0; k + 16 <= n; k++) if (s[k] == '\\' && s[k + 1] == 'b' && s[k + 2] == 'e' && s[k + 3] == 'g' && s[k + 4] == 'i' && s[k + 5] == 'n' && s[k + 6] == '{' && s[k + 7] == 'd' && s[k + 8] == 'o' && s[k + 9] == 'c') { ini = k; break; }
    for (i = 0; i < ini; ) {
        if (s[i] == '%') { while (i < ini && s[i] != '\n') i++; continue; }
        if (s[i] != '\\') { i++; continue; }
        uint32_t j = i + 1; while (j < ini && tx_letra(s[j])) j++;
        char nm[16]; uint32_t L = j - i - 1 < 15 ? j - i - 1 : 15; for (uint32_t z = 0; z < L; z++) nm[z] = s[i + 1 + z]; nm[L] = 0;
        i = j; uint32_t ga, gb;
        if (igual(nm, "title")) { (void)tx_grupo(&x, &i, ini, '[', ']', &ga, &gb); if (tx_grupo(&x, &i, ini, '{', '}', &ga, &gb)) { x.ta = ga; x.tb = gb; } }
        else if (igual(nm, "author")) { if (tx_grupo(&x, &i, ini, '{', '}', &ga, &gb)) { x.aa = ga; x.ab = gb; } }
        else if (igual(nm, "date")) { if (tx_grupo(&x, &i, ini, '{', '}', &ga, &gb)) { x.fa = ga; x.fb = gb; } }
        else if (igual(nm, "documentclass")) { (void)tx_grupo(&x, &i, ini, '[', ']', &ga, &gb); if (tx_grupo(&x, &i, ini, '{', '}', &ga, &gb)) { uint32_t q = ga; (void)q; } }
        else if (igual(nm, "geometry") || igual(nm, "usepackage")) { char o[80]; o[0] = 0; uint32_t k = i; if (tx_grupo(&x, &k, ini, '[', ']', &ga, &gb)) { uint32_t m = gb - ga < 79 ? gb - ga : 79; for (uint32_t z = 0; z < m; z++) o[z] = s[ga + z]; o[m] = 0; if (contiene(o, "a5paper")) h_pagina(d, "A5"); if (contiene(o, "letterpaper")) h_pagina(d, "carta"); if (contiene(o, "landscape")) h_pagina(d, "apaisado");
                    const char *mg = 0; for (const char *q = o; *q && !mg; q++) if ((q[0] == 'l' && q[1] == 'e' && q[2] == 'f' && q[3] == 't' && q[4] == '=') || (q[0] == 'm' && q[1] == 'a' && q[2] == 'r' && q[3] == 'g' && q[4] == 'i' && q[5] == 'n' && q[6] == '=')) mg = q + (q[0] == 'l' ? 5 : 7);
                    if (mg) { int v = num(mg); while (*mg >= '0' && *mg <= '9') mg++; int mm = mg[0] == 'm' && mg[1] == 'm' ? v : mg[0] == 'c' && mg[1] == 'm' ? v * 10 : mg[0] == 'i' && mg[1] == 'n' ? v * 254 / 10 : 0;
                              if (mm >= 5 && mm <= 60) { char t[16] = "margen="; t[7] = (char)('0' + mm / 10); t[8] = (char)('0' + mm % 10); t[9] = 0; h_pagina(d, t); } } } }
    }
    tx_cuerpo(&x, ini, n);
    cb_fin_par(&x.c);
    tablas_fuera(d);
    if (d->nnota) dc_notas_limpia(d);                                 /* SOMA_459_NOTAS */
    if (!d->np) dc_nuevo(d);
    return 0;
}
