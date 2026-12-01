/* SOMA_368_DOCUMENTOS: escribir DOCX y ODT (en el nucleo) y reconocer formatos. Ver doc_fmt.h */
#include "doc_fmt.h"
#include "hoja_fmt.h"            /* zw_*, gb_* */
#include "hoja_core.h"

static uint32_t sl(const char *s) { uint32_t n = 0; while (s && s[n]) n++; return n; }
static char baja(char c) { return c >= 'A' && c <= 'Z' ? (char)(c + 32) : c; }
static int termina(const char *s, const char *suf) { uint32_t a = sl(s), b = sl(suf); if (b > a) return 0; for (uint32_t i = 0; i < b; i++) if (baja(s[a - b + i]) != suf[i]) return 0; return 1; }
static void zero(void *p, uint32_t n) { uint8_t *q = (uint8_t *)p; while (n--) *q++ = 0; }

int dc_formato_nombre(const char *r)
{
    if (!r) return DCF_DESCONOCIDO;
    if (termina(r, ".docx") || termina(r, ".docm") || termina(r, ".dotx")) return DCF_DOCX;
    if (termina(r, ".odt") || termina(r, ".ott")) return DCF_ODT;
    if (termina(r, ".md") || termina(r, ".markdown")) return DCF_MD;
    if (termina(r, ".txt") || termina(r, ".text")) return DCF_TXT;
    if (termina(r, ".sdoc")) return DCF_SOMA;
    return DCF_DESCONOCIDO;
}
static int empieza(const uint8_t *d, uint32_t n, const char *p) { uint32_t k = sl(p); if (n < k) return 0; for (uint32_t i = 0; i < k; i++) if (d[i] != (uint8_t)p[i]) return 0; return 1; }
/* el nombre de una entrada en el directorio central del ZIP (sin descomprimir: el nucleo no lee ZIP de fuera) */
static int zip_tiene(const uint8_t *d, uint32_t n, const char *nombre)
{
    uint32_t k = sl(nombre);
    for (uint32_t i = 0; i + 46 + k <= n; i++) {
        if (d[i] != 'P' || d[i + 1] != 'K' || d[i + 2] != 1 || d[i + 3] != 2) continue;
        uint32_t ln = (uint32_t)d[i + 28] | ((uint32_t)d[i + 29] << 8);
        if (ln == k && empieza(d + i + 46, n - i - 46, nombre)) return 1;
    }
    return 0;
}
int dc_formato_de(const uint8_t *d, uint32_t n, const char *nombre)
{
    if (empieza(d, n, "SOMA-DOC 1\n") || empieza(d, n, "SOMA-DOC 2\n") || empieza(d, n, "SOMA-DOC 3\n") || empieza(d, n, "SOMA-DOC 4\n")) return DCF_SOMA;   /* SOMA_431_FORMATO, SOMA_439_PARRAFO, SOMA_440_PAGINA */
    if (n >= 4 && d[0] == 'P' && d[1] == 'K' && d[2] == 3 && d[3] == 4) {
        if (n > 77 && empieza(d + 30, n - 30, "mimetype")) return empieza(d + 38, n - 38, "application/vnd.oasis.opendocument.text") ? DCF_ODT : DCF_DESCONOCIDO;   /* .ods, .odp...: no */
        if (zip_tiene(d, n, "word/document.xml")) return DCF_DOCX;
        if (zip_tiene(d, n, "content.xml") && !zip_tiene(d, n, "xl/workbook.xml")) return DCF_ODT;
        return DCF_DESCONOCIDO;
    }
    int f = dc_formato_nombre(nombre);
    if (f == DCF_DOCX || f == DCF_ODT) return DCF_DESCONOCIDO;  /* dice serlo pero no es un ZIP */
    return f ? f : DCF_TXT;
}

/* ---------------------------------------------------------------- comun */
static int pon(struct zw *z, const char *nom, struct gb *b) { int r = b->err || zw_pon(z, nom, (const uint8_t *)b->p, b->n, 1); gb_libera(b); zero(b, sizeof *b); return r; }
static int pon_s(struct zw *z, const char *nom, const char *s) { return zw_pon(z, nom, (const uint8_t *)s, sl(s), 1); }
/* texto de un tramo del parrafo, escapado; tab aparte (cada formato lo escribe a su manera) */
static void esc_n(struct gb *b, const char *t, uint32_t n)
{
    char tmp[257]; uint32_t k = 0;
    for (uint32_t i = 0; i < n; i++) { tmp[k++] = t[i]; if (k == 256) { tmp[k] = 0; gb_esc(b, tmp); k = 0; } }
    tmp[k] = 0; if (k) gb_esc(b, tmp);
}

/* SOMA_431_FORMATO: colores, tamanos y fuentes */
static void hex6(struct gb *b, uint32_t c) { static const char H[] = "0123456789ABCDEF"; for (int k = 20; k >= 0; k -= 4) gb_c(b, H[(c >> k) & 15]); }
static void medios_pt(struct gb *b, uint32_t t) { gb_n(b, t / 2); if (t & 1) gb_s(b, ".5"); gb_s(b, "pt"); }
static const char *nombre_fuente(int f) { return f == DCL_SANS ? "Liberation Sans" : f == DCL_SERIF ? "Liberation Serif" : f == DCL_MONO ? "Liberation Mono" : 0; }
/* los colores de resaltado de Word (w:highlight); otro color va como sombreado (w:shd) */
static const struct { const char *n; uint32_t c; } RESALTE[] = { { "yellow", 0xFFFF00 }, { "green", 0x00FF00 }, { "cyan", 0x00FFFF }, { "magenta", 0xFF00FF }, { "blue", 0x0000FF }, { "red", 0xFF0000 },
    { "darkBlue", 0x000080 }, { "darkCyan", 0x008080 }, { "darkGreen", 0x008000 }, { "darkMagenta", 0x800080 }, { "darkRed", 0x800000 }, { "darkYellow", 0x808000 },
    { "darkGray", 0x808080 }, { "lightGray", 0xC0C0C0 }, { "black", 0x000000 }, { "white", 0xFFFFFF } };
/* que atributos usa el documento (para escribir solo sus estilos); hj_alloc, 0 si no hay memoria */
static uint8_t *usados(const struct dc_doc *d, uint32_t *n)
{
    *n = DC_ATR_FIJOS + d->nat; uint8_t *u = (uint8_t *)hj_alloc(*n); if (!u) return 0;
    zero(u, *n);
    for (uint32_t i = 0; i < d->np; i++) for (uint32_t q = 0; q < d->p[i].n; q++) if (d->p[i].f[q] < *n) u[d->p[i].f[q]] = 1;
    return u;
}

/* ---------------------------------------------------------------- DOCX */
static const char *jc(int a) { return a == DCA_CENTRO ? "center" : a == DCA_DER ? "right" : a == DCA_JUST ? "both" : 0; }
static void docx_rpr(struct gb *b, const struct dc_atr *a)       /* SOMA_431_FORMATO: en el orden que pide el esquema */
{
    gb_s(b, "<w:rPr>");
    const char *fu = nombre_fuente(a->fuente);
    if (fu) { gb_s(b, "<w:rFonts w:ascii=\""); gb_s(b, fu); gb_s(b, "\" w:hAnsi=\""); gb_s(b, fu); gb_s(b, "\" w:cs=\""); gb_s(b, fu); gb_s(b, "\"/>"); }
    if (a->fl & DCF_B) gb_s(b, "<w:b/>");
    if (a->fl & DCF_I) gb_s(b, "<w:i/>");
    if (a->fl & DCF_S) gb_s(b, "<w:strike/>");
    if (a->color) { gb_s(b, "<w:color w:val=\""); hex6(b, a->color); gb_s(b, "\"/>"); }
    if (a->tam) { gb_s(b, "<w:sz w:val=\""); gb_n(b, a->tam); gb_s(b, "\"/><w:szCs w:val=\""); gb_n(b, a->tam); gb_s(b, "\"/>"); }
    const char *hl = 0;
    if (a->fondo) for (uint32_t k = 0; k < sizeof RESALTE / sizeof RESALTE[0]; k++) if (RESALTE[k].c == (a->fondo & 0xFFFFFFu)) hl = RESALTE[k].n;
    if (hl) { gb_s(b, "<w:highlight w:val=\""); gb_s(b, hl); gb_s(b, "\"/>"); }
    if (a->fl & DCF_U) gb_s(b, "<w:u w:val=\"single\"/>");
    if (a->fondo && !hl) { gb_s(b, "<w:shd w:val=\"clear\" w:color=\"auto\" w:fill=\""); hex6(b, a->fondo); gb_s(b, "\"/>"); }
    if (a->fl & (DCF_SUP | DCF_SUB)) gb_s(b, a->fl & DCF_SUP ? "<w:vertAlign w:val=\"superscript\"/>" : "<w:vertAlign w:val=\"subscript\"/>");
    gb_s(b, "</w:rPr>");
}
/* SOMA_439_PARRAFO: tabulaciones, espaciado e interlineado, sangrias */
static const char *const TAB_W[DCT_N] = { "left", "center", "right", "decimal" };
static const char *const REL_W[DCR_N] = { 0, "dot", "hyphen", "underscore" };
static void docx_ppr(struct gb *b, const struct dc_pfmt *pf)
{
    if (pf->ntab) {
        gb_s(b, "<w:tabs>");
        for (uint32_t k = 0; k < pf->ntab; k++) {
            gb_s(b, "<w:tab w:val=\""); gb_s(b, TAB_W[pf->tab[k].tipo]); gb_s(b, "\"");
            if (REL_W[pf->tab[k].relleno]) { gb_s(b, " w:leader=\""); gb_s(b, REL_W[pf->tab[k].relleno]); gb_s(b, "\""); }
            gb_s(b, " w:pos=\""); gb_n(b, pf->tab[k].pos); gb_s(b, "\"/>");
        }
        gb_s(b, "</w:tabs>");
    }
    if (pf->pon & (DCP_ANTES | DCP_DESPUES | DCP_INTER)) {
        gb_s(b, "<w:spacing");
        if (pf->pon & DCP_ANTES) { gb_s(b, " w:before=\""); gb_n(b, pf->antes); gb_s(b, "\""); }
        if (pf->pon & DCP_DESPUES) { gb_s(b, " w:after=\""); gb_n(b, pf->despues); gb_s(b, "\""); }
        if (pf->pon & DCP_INTER) {
            gb_s(b, " w:line=\""); gb_n(b, pf->inter_modo == DCI_MULT ? (pf->inter * 240 + 50) / 100 : pf->inter);
            gb_s(b, pf->inter_modo == DCI_MULT ? "\" w:lineRule=\"auto\"" : pf->inter_modo == DCI_MINIMO ? "\" w:lineRule=\"atLeast\"" : "\" w:lineRule=\"exact\"");
        }
        gb_s(b, "/>");
    }
    if (pf->pon & (DCP_IZQ | DCP_DER | DCP_PRI)) {
        gb_s(b, "<w:ind");
        if (pf->pon & DCP_IZQ) { gb_s(b, " w:left=\""); gb_n(b, pf->izq); gb_s(b, "\""); }
        if (pf->pon & DCP_DER) { gb_s(b, " w:right=\""); gb_n(b, pf->der); gb_s(b, "\""); }
        if (pf->pon & DCP_PRI) { gb_s(b, pf->pri < 0 ? " w:hanging=\"" : " w:firstLine=\""); gb_n(b, pf->pri < 0 ? -pf->pri : pf->pri); gb_s(b, "\""); }
        gb_s(b, "/>");
    }
}
static void docx_runs(struct gb *b, const struct dc_doc *d, const struct dc_par *p)
{
    for (uint32_t i = 0; i < p->n; ) {
        uint16_t f = p->f[i];
        uint32_t j = i; while (j < p->n && p->f[j] == f) j++;
        /* el tramo [i, j) con el mismo formato; dentro, los tabuladores son <w:tab/> y los campos, un w:fldSimple aparte */
        for (uint32_t a = i; a < j; ) {
            int k = dc_campo(p, a);
            if (k) {                                                     /* SOMA_440_PAGINA: numero de pagina o de paginas */
                gb_s(b, k == DCK_PAG ? "<w:fldSimple w:instr=\" PAGE \"><w:r>" : "<w:fldSimple w:instr=\" NUMPAGES \"><w:r>");
                if (f) docx_rpr(b, dc_atr_de(d, f));
                gb_s(b, "<w:t>1</w:t></w:r></w:fldSimple>"); a += 3; continue;
            }
            gb_s(b, "<w:r>");
            if (f) docx_rpr(b, dc_atr_de(d, f));
            while (a < j && !dc_campo(p, a)) {
                if (p->t[a] == '\t') { gb_s(b, "<w:tab/>"); a++; continue; }
                uint32_t e = a; while (e < j && p->t[e] != '\t' && !dc_campo(p, e)) e++;
                gb_s(b, "<w:t xml:space=\"preserve\">"); esc_n(b, p->t + a, e - a); gb_s(b, "</w:t>");
                a = e;
            }
            gb_s(b, "</w:r>");
        }
        i = j;
    }
}
/* los parrafos de un documento (el cuerpo, un encabezado o un pie); lista: la ultima lista numerada usada (numId) */
static uint32_t docx_listas(const struct dc_doc *d) { uint32_t n = 0; for (uint32_t i = 0; i < d->np; i++) if (d->p[i].estilo == DCE_NUMERADA && (i == 0 || d->p[i - 1].estilo != DCE_NUMERADA)) n++; return n; }
static void docx_par(struct gb *b, const struct dc_doc *d, uint32_t i, uint32_t *lista)
{
    {
        const struct dc_par *p = &d->p[i];
        if (p->estilo == DCE_NUMERADA && (i == 0 || d->p[i - 1].estilo != DCE_NUMERADA)) (*lista)++;
        gb_s(b, "<w:p>");
        const char *st = p->estilo == DCE_T1 ? "Heading1" : p->estilo == DCE_T2 ? "Heading2" : p->estilo == DCE_T3 ? "Heading3" : p->estilo == DCE_CITA ? "Quote" : (p->estilo == DCE_VINETA || p->estilo == DCE_NUMERADA) ? "ListParagraph" : 0;
        const struct dc_pfmt *pf = &p->pf;
        if (st || jc(p->alin) || pf->pon || pf->marcas || pf->ntab) {
            gb_s(b, "<w:pPr>");                                          /* en el orden del esquema */
            if (st) { gb_s(b, "<w:pStyle w:val=\""); gb_s(b, st); gb_s(b, "\"/>"); }
            if (pf->marcas & DCM_JUNTO) gb_s(b, "<w:keepNext/>");         /* SOMA_439_PARRAFO */
            if (pf->marcas & DCM_ENTERO) gb_s(b, "<w:keepLines/>");
            if (pf->marcas & DCM_SALTO) gb_s(b, "<w:pageBreakBefore/>");
            if (p->estilo == DCE_VINETA) gb_s(b, "<w:numPr><w:ilvl w:val=\"0\"/><w:numId w:val=\"1\"/></w:numPr>");
            if (p->estilo == DCE_NUMERADA) { gb_s(b, "<w:numPr><w:ilvl w:val=\"0\"/><w:numId w:val=\""); gb_n(b, *lista); gb_s(b, "\"/></w:numPr>"); }
            docx_ppr(b, pf);
            if (jc(p->alin)) { gb_s(b, "<w:jc w:val=\""); gb_s(b, jc(p->alin)); gb_s(b, "\"/>"); }
            gb_s(b, "</w:pPr>");
        }
        docx_runs(b, d, p);
        gb_s(b, "</w:p>");
    }
}
/* SOMA_444_TABLAS: una tabla (parrafos [a, z]) como w:tbl: ancho fijo, rejilla, bordes, fila de encabezado y sombreado */
static void docx_borde(struct gb *b, const char *lado, int on) { gb_s(b, "<w:"); gb_s(b, lado); gb_s(b, on ? " w:val=\"single\" w:sz=\"4\" w:space=\"0\" w:color=\"auto\"/>" : " w:val=\"nil\"/>"); }
static void docx_tabla(struct gb *b, const struct dc_doc *d, uint32_t a, uint32_t z, uint32_t *lista)
{
    const struct dc_tbl *t = dc_tabla_de(d, a); int m = t->marcas & 3;
    uint32_t tot = 0; for (uint32_t c = 0; c < t->ncol; c++) tot += t->ancho[c];
    gb_s(b, "<w:tbl><w:tblPr><w:tblW w:w=\""); gb_n(b, tot); gb_s(b, "\" w:type=\"dxa\"/><w:tblBorders>");
    docx_borde(b, "top", m != DCB_NADA); docx_borde(b, "left", m != DCB_NADA); docx_borde(b, "bottom", m != DCB_NADA); docx_borde(b, "right", m != DCB_NADA);
    docx_borde(b, "insideH", m == DCB_TODOS); docx_borde(b, "insideV", m == DCB_TODOS);
    gb_s(b, "</w:tblBorders><w:tblLayout w:type=\"fixed\"/><w:tblCellMar><w:left w:w=\"108\" w:type=\"dxa\"/><w:right w:w=\"108\" w:type=\"dxa\"/></w:tblCellMar><w:tblLook w:val=\"04A0\"/></w:tblPr><w:tblGrid>");
    for (uint32_t c = 0; c < t->ncol; c++) { gb_s(b, "<w:gridCol w:w=\""); gb_n(b, t->ancho[c]); gb_s(b, "\"/>"); }
    gb_s(b, "</w:tblGrid>");
    for (uint32_t i = a; i <= z && !b->err; i++) {
        const struct dc_par *p = &d->p[i];
        int nueva_fila = i == a || d->p[i - 1].fila != p->fila, nueva_celda = nueva_fila || d->p[i - 1].col != p->col;
        if (nueva_fila) { gb_s(b, "<w:tr>"); if (p->fila == 0 && (t->marcas & DCT_CAB)) gb_s(b, "<w:trPr><w:tblHeader/></w:trPr>"); }
        if (nueva_celda) {
            gb_s(b, "<w:tc><w:tcPr><w:tcW w:w=\""); gb_n(b, t->ancho[p->col < t->ncol ? p->col : 0]); gb_s(b, "\" w:type=\"dxa\"/>");
            if (p->fondo) { gb_s(b, "<w:shd w:val=\"clear\" w:color=\"auto\" w:fill=\""); hex6(b, p->fondo); gb_s(b, "\"/>"); }
            gb_s(b, "</w:tcPr>");
        }
        docx_par(b, d, i, lista);
        int fin_celda = i == z || d->p[i + 1].fila != p->fila || d->p[i + 1].col != p->col;
        if (fin_celda) gb_s(b, "</w:tc>");
        if (i == z || d->p[i + 1].fila != p->fila) gb_s(b, "</w:tr>");
    }
    gb_s(b, "</w:tbl>");
}
static void docx_parrafos(struct gb *b, const struct dc_doc *d, uint32_t *lista)
{
    for (uint32_t i = 0; i < d->np && !b->err; i++) {
        if (d->p[i].tabla && dc_tabla_de(d, i)) {
            uint32_t a, z; dc_tabla_rango(d, i, &a, &z); docx_tabla(b, d, a, z, lista); i = z;
            if (i + 1 == d->np) gb_s(b, "<w:p/>");                       /* Word quiere un parrafo detras de la ultima tabla */
            continue;
        }
        docx_par(b, d, i, lista);
    }
}
/* SOMA_440_PAGINA: que encabezados y pies se escriben (los de la primera pagina, si es distinta y hay algo arriba o abajo) */
static int docx_zona_sale(const struct dc_doc *d, const struct dc_pag *g, int z)
{
    if (z == DCZ_CAB || z == DCZ_PIE) return !dc_zona_vacia(d->zona[z]);
    if (!(g->marcas & DCG_PRIMERA)) return 0;
    return !dc_zona_vacia(d->zona[z]) || !dc_zona_vacia(d->zona[z - 2]);
}
static const char *const ZONA_DOCX[DCZ_N] = { "word/header1.xml", "word/footer1.xml", "word/header2.xml", "word/footer2.xml" };
uint8_t *dc_escribe_docx(const struct dc_doc *d, const char *titulo, uint32_t *nout)
{
    *nout = 0;
    struct zw *z = zw_nuevo(); if (!z) return 0;
    int mal = 0; struct gb b; zero(&b, sizeof b);
    struct dc_pag g; dc_pag_de(d, &g);                                 /* SOMA_440_PAGINA */
    int sale[DCZ_N]; for (int k = 0; k < DCZ_N; k++) sale[k] = docx_zona_sale(d, &g, k);
#define XW "xmlns:w=\"http://schemas.openxmlformats.org/wordprocessingml/2006/main\" xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\""
    gb_s(&b, "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n<Types xmlns=\"http://schemas.openxmlformats.org/package/2006/content-types\">"
        "<Default Extension=\"rels\" ContentType=\"application/vnd.openxmlformats-package.relationships+xml\"/><Default Extension=\"xml\" ContentType=\"application/xml\"/>"
        "<Override PartName=\"/word/document.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml\"/>"
        "<Override PartName=\"/word/styles.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.wordprocessingml.styles+xml\"/>"
        "<Override PartName=\"/word/numbering.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.wordprocessingml.numbering+xml\"/>");
    for (int k = 0; k < DCZ_N; k++) if (sale[k]) {
        gb_s(&b, "<Override PartName=\"/"); gb_s(&b, ZONA_DOCX[k]); gb_s(&b, k & 1 ? "\" ContentType=\"application/vnd.openxmlformats-officedocument.wordprocessingml.footer+xml\"/>" : "\" ContentType=\"application/vnd.openxmlformats-officedocument.wordprocessingml.header+xml\"/>");
    }
    gb_s(&b, "<Override PartName=\"/docProps/core.xml\" ContentType=\"application/vnd.openxmlformats-package.core-properties+xml\"/>"
        "<Override PartName=\"/docProps/app.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.extended-properties+xml\"/></Types>");
    if (pon(z, "[Content_Types].xml", &b)) mal = 1;
    static const char RELS[] = "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">"
        "<Relationship Id=\"rId1\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument\" Target=\"word/document.xml\"/>"
        "<Relationship Id=\"rId2\" Type=\"http://schemas.openxmlformats.org/package/2006/relationships/metadata/core-properties\" Target=\"docProps/core.xml\"/>"
        "<Relationship Id=\"rId3\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/extended-properties\" Target=\"docProps/app.xml\"/></Relationships>";
    static const char APP[] = "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n<Properties xmlns=\"http://schemas.openxmlformats.org/officeDocument/2006/extended-properties\"><Application>SOMA</Application></Properties>";
    static const char STY[] = "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n<w:styles xmlns:w=\"http://schemas.openxmlformats.org/wordprocessingml/2006/main\">"
        "<w:docDefaults><w:rPrDefault><w:rPr><w:rFonts w:ascii=\"Liberation Sans\" w:hAnsi=\"Liberation Sans\" w:cs=\"Liberation Sans\"/><w:sz w:val=\"22\"/><w:lang w:val=\"es-ES\"/></w:rPr></w:rPrDefault>"
        "<w:pPrDefault><w:pPr><w:spacing w:after=\"120\" w:line=\"276\" w:lineRule=\"auto\"/></w:pPr></w:pPrDefault></w:docDefaults>"
        "<w:style w:type=\"paragraph\" w:default=\"1\" w:styleId=\"Normal\"><w:name w:val=\"Normal\"/><w:qFormat/></w:style>"
        "<w:style w:type=\"paragraph\" w:styleId=\"Heading1\"><w:name w:val=\"heading 1\"/><w:basedOn w:val=\"Normal\"/><w:next w:val=\"Normal\"/><w:qFormat/><w:pPr><w:keepNext/><w:spacing w:before=\"240\" w:after=\"120\"/><w:outlineLvl w:val=\"0\"/></w:pPr><w:rPr><w:b/><w:sz w:val=\"36\"/></w:rPr></w:style>"
        "<w:style w:type=\"paragraph\" w:styleId=\"Heading2\"><w:name w:val=\"heading 2\"/><w:basedOn w:val=\"Normal\"/><w:next w:val=\"Normal\"/><w:qFormat/><w:pPr><w:keepNext/><w:spacing w:before=\"200\" w:after=\"100\"/><w:outlineLvl w:val=\"1\"/></w:pPr><w:rPr><w:b/><w:sz w:val=\"30\"/></w:rPr></w:style>"
        "<w:style w:type=\"paragraph\" w:styleId=\"Heading3\"><w:name w:val=\"heading 3\"/><w:basedOn w:val=\"Normal\"/><w:next w:val=\"Normal\"/><w:qFormat/><w:pPr><w:keepNext/><w:spacing w:before=\"160\" w:after=\"80\"/><w:outlineLvl w:val=\"2\"/></w:pPr><w:rPr><w:b/><w:sz w:val=\"26\"/></w:rPr></w:style>"
        "<w:style w:type=\"paragraph\" w:styleId=\"ListParagraph\"><w:name w:val=\"List Paragraph\"/><w:basedOn w:val=\"Normal\"/><w:qFormat/><w:pPr><w:spacing w:after=\"40\"/><w:ind w:left=\"720\"/></w:pPr></w:style>"
        "<w:style w:type=\"paragraph\" w:styleId=\"Quote\"><w:name w:val=\"Quote\"/><w:basedOn w:val=\"Normal\"/><w:qFormat/><w:pPr><w:spacing w:before=\"120\" w:after=\"120\"/><w:ind w:left=\"567\" w:right=\"567\"/></w:pPr><w:rPr><w:i/><w:color w:val=\"555555\"/></w:rPr></w:style>"
        "</w:styles>";
    if (!mal && zw_pon(z, "_rels/.rels", (const uint8_t *)RELS, sizeof RELS - 1, 1)) mal = 1;
    if (!mal) {                                                         /* SOMA_440_PAGINA: con los encabezados y pies (rId10 + zona) */
        gb_s(&b, "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">"
            "<Relationship Id=\"rId1\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/styles\" Target=\"styles.xml\"/>"
            "<Relationship Id=\"rId2\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/numbering\" Target=\"numbering.xml\"/>");
        for (int k = 0; k < DCZ_N; k++) if (sale[k]) {
            gb_s(&b, "<Relationship Id=\"rId"); gb_n(&b, 10 + k); gb_s(&b, k & 1 ? "\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/footer\" Target=\"" : "\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/header\" Target=\"");
            gb_s(&b, ZONA_DOCX[k] + 5); gb_s(&b, "\"/>");
        }
        gb_s(&b, "</Relationships>");
        if (pon(z, "word/_rels/document.xml.rels", &b)) mal = 1;
    }
    if (!mal && (pon_s(z, "word/styles.xml", STY) || pon_s(z, "docProps/app.xml", APP))) mal = 1;
    if (!mal) {
        gb_s(&b, "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n<cp:coreProperties xmlns:cp=\"http://schemas.openxmlformats.org/package/2006/metadata/core-properties\" xmlns:dc=\"http://purl.org/dc/elements/1.1/\"><dc:title>");
        gb_esc(&b, titulo ? titulo : ""); gb_s(&b, "</dc:title><dc:creator>SOMA</dc:creator></cp:coreProperties>");
        if (pon(z, "docProps/core.xml", &b)) mal = 1;
    }
    /* numeracion: 1 = viñetas; 2.. = una lista numerada por cada tramo de parrafos numerados (cada una empieza en 1), del cuerpo y de
     * los encabezados y pies */
    uint32_t listas = docx_listas(d);
    for (int k = 0; k < DCZ_N; k++) if (sale[k] && d->zona[k]) listas += docx_listas(d->zona[k]);
    if (!mal) {
        gb_s(&b, "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n<w:numbering xmlns:w=\"http://schemas.openxmlformats.org/wordprocessingml/2006/main\">"
            "<w:abstractNum w:abstractNumId=\"0\"><w:multiLevelType w:val=\"singleLevel\"/><w:lvl w:ilvl=\"0\"><w:start w:val=\"1\"/><w:numFmt w:val=\"bullet\"/><w:lvlText w:val=\"\342\200\242\"/><w:lvlJc w:val=\"left\"/><w:pPr><w:ind w:left=\"720\" w:hanging=\"360\"/></w:pPr></w:lvl></w:abstractNum>"
            "<w:abstractNum w:abstractNumId=\"1\"><w:multiLevelType w:val=\"singleLevel\"/><w:lvl w:ilvl=\"0\"><w:start w:val=\"1\"/><w:numFmt w:val=\"decimal\"/><w:lvlText w:val=\"%1.\"/><w:lvlJc w:val=\"left\"/><w:pPr><w:ind w:left=\"720\" w:hanging=\"360\"/></w:pPr></w:lvl></w:abstractNum>"
            "<w:num w:numId=\"1\"><w:abstractNumId w:val=\"0\"/></w:num>");
        for (uint32_t k = 0; k < listas; k++) { gb_s(&b, "<w:num w:numId=\""); gb_n(&b, (int64_t)k + 2); gb_s(&b, "\"><w:abstractNumId w:val=\"1\"/><w:lvlOverride w:ilvl=\"0\"><w:startOverride w:val=\"1\"/></w:lvlOverride></w:num>"); }
        gb_s(&b, "</w:numbering>");
        if (pon(z, "word/numbering.xml", &b)) mal = 1;
    }
    uint32_t lista = 1;
    if (!mal) {
        gb_s(&b, "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n<w:document " XW "><w:body>");
        docx_parrafos(&b, d, &lista);
        gb_s(&b, "<w:sectPr>");                                            /* SOMA_440_PAGINA: la pagina */
        static const char *const TIPO[DCZ_N] = { "<w:headerReference w:type=\"default\" r:id=\"rId", "<w:footerReference w:type=\"default\" r:id=\"rId", "<w:headerReference w:type=\"first\" r:id=\"rId", "<w:footerReference w:type=\"first\" r:id=\"rId" };
        for (int k = 0; k < DCZ_N; k++) if (sale[k]) { gb_s(&b, TIPO[k]); gb_n(&b, 10 + k); gb_s(&b, "\"/>"); }
        gb_s(&b, "<w:pgSz w:w=\""); gb_n(&b, g.ancho); gb_s(&b, "\" w:h=\""); gb_n(&b, g.alto); gb_s(&b, g.ancho > g.alto ? "\" w:orient=\"landscape\"/>" : "\"/>");
        gb_s(&b, "<w:pgMar w:top=\""); gb_n(&b, g.sup); gb_s(&b, "\" w:right=\""); gb_n(&b, g.der); gb_s(&b, "\" w:bottom=\""); gb_n(&b, g.inf); gb_s(&b, "\" w:left=\""); gb_n(&b, g.izq);
        gb_s(&b, "\" w:header=\""); gb_n(&b, g.cab); gb_s(&b, "\" w:footer=\""); gb_n(&b, g.pie); gb_s(&b, "\" w:gutter=\"0\"/>");
        if (g.inicio != 1) { gb_s(&b, "<w:pgNumType w:start=\""); gb_n(&b, g.inicio); gb_s(&b, "\"/>"); }
        if (g.marcas & DCG_PRIMERA) gb_s(&b, "<w:titlePg/>");
        gb_s(&b, "</w:sectPr></w:body></w:document>");
        if (pon(z, "word/document.xml", &b)) mal = 1;
    }
    for (int k = 0; k < DCZ_N && !mal; k++) {                           /* SOMA_440_PAGINA: cada encabezado y pie, su parte */
        if (!sale[k]) continue;
        gb_s(&b, k & 1 ? "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n<w:ftr " XW ">" : "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n<w:hdr " XW ">");
        if (!dc_zona_vacia(d->zona[k])) docx_parrafos(&b, d->zona[k], &lista); else gb_s(&b, "<w:p/>");
        gb_s(&b, k & 1 ? "</w:ftr>" : "</w:hdr>");
        if (pon(z, ZONA_DOCX[k], &b)) mal = 1;
    }
#undef XW
    gb_libera(&b);
    uint8_t *r = zw_cierra(z, nout);
    if (mal && r) { hj_free(r); r = 0; *nout = 0; }
    return r;
}

/* ---------------------------------------------------------------- ODT */
static int campo_t(const char *t, uint32_t a, uint32_t n) { struct dc_par p; zero(&p, sizeof p); p.t = (char *)t; p.n = n; return dc_campo(&p, a); }
static void odt_texto(struct gb *b, const char *t, uint32_t n, int *esp)
{
    for (uint32_t a = 0; a < n; ) {
        if (t[a] == '\t') { gb_s(b, "<text:tab/>"); a++; *esp = 0; continue; }
        int k = campo_t(t, a, n);                                       /* SOMA_440_PAGINA: los campos */
        if (k) { gb_s(b, k == DCK_PAG ? "<text:page-number text:select-page=\"current\">1</text:page-number>" : "<text:page-count>1</text:page-count>"); a += 3; *esp = 0; continue; }
        if (t[a] == ' ' && (*esp || a + 1 >= n || t[a + 1] == ' ')) {   /* espacios seguidos (o al principio): <text:s/> */
            uint32_t e = a; while (e < n && t[e] == ' ') e++;
            uint32_t k = e - a;
            if (!*esp) { gb_c(b, ' '); k--; }
            if (k) { gb_s(b, "<text:s text:c=\""); gb_n(b, k); gb_s(b, "\"/>"); }
            *esp = 1; a = e; continue;
        }
        uint32_t e = a; while (e < n && t[e] != '\t' && !(t[e] == ' ' && e + 1 < n && t[e + 1] == ' ') && !campo_t(t, e, n)) e++;
        if (e == a) e = a + 1;
        esc_n(b, t + a, e - a); *esp = t[e - 1] == ' ';
        a = e;
    }
}
/* SOMA_439_PARRAFO: los parrafos con formato propio llevan un estilo automatico "Q<k>": uno por cada combinacion distinta */
struct odt_q { uint32_t *id; uint32_t *tabla; uint32_t nt, n; };   /* id[i]: el estilo del parrafo i (0 = el P<estilo><alin> de siempre) */
static int con_pf(const struct dc_par *p) { return p->pf.pon || p->pf.marcas || p->pf.ntab; }
static int mismo_q(const struct dc_par *a, const struct dc_par *b) { return a->estilo == b->estilo && a->alin == b->alin && dc_pfmt_igual(&a->pf, &b->pf); }
static uint32_t hash_q(const struct dc_par *p) { uint32_t h = 2166136261u; const uint8_t *x = (const uint8_t *)&p->pf; for (uint32_t k = 0; k < sizeof p->pf; k++) { h ^= x[k]; h *= 16777619u; } return (h ^ p->estilo * 31u ^ p->alin * 7u) * 16777619u; }
static int odt_q_hace(struct odt_q *q, const struct dc_doc *d)
{
    zero(q, sizeof *q);
    q->id = (uint32_t *)hj_alloc((d->np ? d->np : 1) * 4); q->nt = 16; while (q->nt < d->np * 2) q->nt *= 2;
    q->tabla = (uint32_t *)hj_alloc(q->nt * 4);                       /* el primer parrafo de cada combinacion + 1 */
    if (!q->id || !q->tabla) return -1;
    zero(q->tabla, q->nt * 4);
    for (uint32_t i = 0; i < d->np; i++) {
        q->id[i] = 0; if (!con_pf(&d->p[i])) continue;
        uint32_t h = hash_q(&d->p[i]) & (q->nt - 1);
        while (q->tabla[h] && !mismo_q(&d->p[q->tabla[h] - 1], &d->p[i])) h = (h + 1) & (q->nt - 1);
        if (!q->tabla[h]) { q->tabla[h] = i + 1; q->n++; q->id[i] = q->n; }
        else q->id[i] = q->id[q->tabla[h] - 1];
    }
    return 0;
}
static void odt_q_libera(struct odt_q *q) { if (q->id) hj_free(q->id); if (q->tabla) hj_free(q->tabla); zero(q, sizeof *q); }
static void cm_odt(struct gb *b, int32_t tw)                       /* twips -> "1.270cm" (SOMA_440_PAGINA: exacto, 1 cm = 1440 / 2,54) */
{
    int64_t v = ((int64_t)tw * 127 + (tw >= 0 ? 36 : -36)) / 72;    /* milesimas de cm */
    if (v < 0) { gb_c(b, '-'); v = -v; }
    gb_n(b, v / 1000); gb_c(b, '.'); gb_c(b, (char)('0' + v / 100 % 10)); gb_c(b, (char)('0' + v / 10 % 10)); gb_c(b, (char)('0' + v % 10)); gb_s(b, "cm");
}
static void odt_ppr(struct gb *b, const struct dc_par *p, uint32_t num_pag)   /* num_pag: el numero de esta pagina (0 = sigue) */
{
    const struct dc_pfmt *pf = &p->pf;
    gb_s(b, "<style:paragraph-properties");
    if (p->alin) { gb_s(b, " fo:text-align=\""); gb_s(b, p->alin == DCA_CENTRO ? "center" : p->alin == DCA_DER ? "end" : "justify"); gb_s(b, "\""); }
    if (pf->pon & DCP_IZQ) { gb_s(b, " fo:margin-left=\""); cm_odt(b, pf->izq); gb_s(b, "\""); }
    if (pf->pon & DCP_DER) { gb_s(b, " fo:margin-right=\""); cm_odt(b, pf->der); gb_s(b, "\""); }
    if (pf->pon & DCP_PRI) { gb_s(b, " fo:text-indent=\""); cm_odt(b, pf->pri); gb_s(b, "\""); }
    if (pf->pon & DCP_ANTES) { gb_s(b, " fo:margin-top=\""); cm_odt(b, pf->antes); gb_s(b, "\""); }
    if (pf->pon & DCP_DESPUES) { gb_s(b, " fo:margin-bottom=\""); cm_odt(b, pf->despues); gb_s(b, "\""); }
    if (pf->pon & DCP_INTER) {
        if (pf->inter_modo == DCI_MULT) { gb_s(b, " fo:line-height=\""); gb_n(b, pf->inter); gb_s(b, "%\""); }
        else { gb_s(b, pf->inter_modo == DCI_MINIMO ? " style:line-height-at-least=\"" : " fo:line-height=\""); cm_odt(b, pf->inter); gb_s(b, "\""); }
    }
    if (pf->marcas & DCM_SALTO) gb_s(b, " fo:break-before=\"page\"");
    if (pf->marcas & DCM_JUNTO) gb_s(b, " fo:keep-with-next=\"always\"");
    if (pf->marcas & DCM_ENTERO) gb_s(b, " fo:keep-together=\"always\"");
    if (num_pag) { gb_s(b, " style:page-number=\""); gb_n(b, num_pag); gb_s(b, "\""); }   /* SOMA_440_PAGINA */
    if (!pf->ntab) { gb_s(b, "/>"); return; }
    gb_s(b, "><style:tab-stops>");                                      /* en ODT cuentan desde la sangria izquierda puesta */
    for (uint32_t k = 0; k < pf->ntab; k++) {
        int32_t pos = pf->tab[k].pos - ((pf->pon & DCP_IZQ) ? pf->izq : 0);
        gb_s(b, "<style:tab-stop style:position=\""); cm_odt(b, pos); gb_s(b, "\"");
        if (pf->tab[k].tipo == DCT_CENTRO) gb_s(b, " style:type=\"center\""); else if (pf->tab[k].tipo == DCT_DER) gb_s(b, " style:type=\"right\""); else if (pf->tab[k].tipo == DCT_DECIMAL) gb_s(b, " style:type=\"char\" style:char=\",\"");
        if (pf->tab[k].relleno == DCR_PUNTOS) gb_s(b, " style:leader-style=\"dotted\" style:leader-text=\".\"");
        else if (pf->tab[k].relleno == DCR_GUIONES) gb_s(b, " style:leader-style=\"dash\" style:leader-text=\"-\"");
        else if (pf->tab[k].relleno == DCR_RAYA) gb_s(b, " style:leader-style=\"solid\" style:leader-text=\"_\"");
        gb_s(b, "/>");
    }
    gb_s(b, "</style:tab-stops></style:paragraph-properties>");
}
/* SOMA_440_PAGINA: los nombres de los estilos automaticos llevan delante el de su documento ("" el cuerpo; "Z0".."Z3" cada
 * encabezado o pie, en styles.xml); pm: este parrafo lleva el estilo "PM" (el primero: la pagina maestra y su numero) */
static void odt_par(struct gb *b, const struct dc_doc *d, const struct dc_par *p, uint32_t q, const char *pre, int pm)
{
    int h = p->estilo == DCE_T1 ? 1 : p->estilo == DCE_T2 ? 2 : p->estilo == DCE_T3 ? 3 : 0;
    if (h) { gb_s(b, "<text:h text:outline-level=\""); gb_n(b, h); gb_s(b, "\""); } else gb_s(b, "<text:p");
    if (pm) gb_s(b, " text:style-name=\"PM\">");
    else if (q) { gb_s(b, " text:style-name=\""); gb_s(b, pre); gb_s(b, "Q"); gb_n(b, q); gb_s(b, "\">"); }
    else { gb_s(b, " text:style-name=\""); gb_s(b, pre); gb_s(b, "P"); gb_n(b, p->estilo); gb_n(b, p->alin); gb_s(b, "\">"); }
    int esp = 1;
    for (uint32_t i = 0; i < p->n; ) {
        uint16_t f = p->f[i]; uint32_t j = i; while (j < p->n && p->f[j] == f) j++;
        if (f >= DC_ATR_FIJOS + d->nat) f = 0;
        if (f) { gb_s(b, "<text:span text:style-name=\""); gb_s(b, pre); gb_s(b, "T"); gb_n(b, f); gb_s(b, "\">"); }
        odt_texto(b, p->t + i, j - i, &esp);
        if (f) gb_s(b, "</text:span>");
        i = j;
    }
    gb_s(b, h ? "</text:h>" : "</text:p>");
}
static const char *odt_padre(int e) { return e == DCE_T1 ? "Heading_20_1" : e == DCE_T2 ? "Heading_20_2" : e == DCE_T3 ? "Heading_20_3" : e == DCE_CITA ? "Quotations" : e == DCE_VINETA || e == DCE_NUMERADA ? "List_20_Paragraph" : "Standard"; }
/* los estilos automaticos de un documento: P<estilo><alin>, T<atributo> (los usados), Q<n> y las listas L1 y L2 */
/* SOMA_444_TABLAS: los bordes de una celda (1 izquierda, 2 derecha, 4 arriba, 8 abajo). Con todos, como los escribe
 * LibreOffice: izquierda y abajo siempre, arriba en la primera fila y derecha en la ultima columna (sin rayas dobles) */
static unsigned celda_bordes(const struct dc_tbl *t, uint32_t fila, uint32_t filas, uint32_t col)
{
    int m = t->marcas & 3; unsigned b = 0;
    if (m == DCB_TODOS) { b = 1 | 8; if (!fila) b |= 4; if (col + 1 == t->ncol) b |= 2; }
    else if (m == DCB_FUERA) { if (!col) b |= 1; if (col + 1 == t->ncol) b |= 2; if (!fila) b |= 4; if (fila + 1 == filas) b |= 8; }
    return b;
}
static void celda_estilo(struct gb *b, const char *pre, unsigned bits, uint32_t fondo)   /* el nombre: <pre>C<bits>_<RRGGBB|N> */
{
    gb_s(b, pre); gb_s(b, "C"); gb_n(b, bits); gb_s(b, "_"); if (fondo) hex6(b, fondo); else gb_s(b, "N");
}
static void odt_tablas_auto(struct gb *b, const struct dc_doc *d, const char *pre, const char *maestra, uint32_t num_pag)
{
    struct { unsigned bits; uint32_t fondo; } vistos[256]; uint32_t nv = 0;
    uint32_t n = 0;
    for (uint32_t i = 0; i < d->np; i++) {
        if (!d->p[i].tabla || !dc_tabla_de(d, i)) continue;
        uint32_t a, z; dc_tabla_rango(d, i, &a, &z); const struct dc_tbl *t = dc_tabla_de(d, i); n++;
        uint32_t tot = 0; for (uint32_t c = 0; c < t->ncol; c++) tot += t->ancho[c];
        gb_s(b, "<style:style style:name=\""); gb_s(b, pre); gb_s(b, "Tb"); gb_n(b, n); gb_s(b, "\" style:family=\"table\"");
        if (maestra && a == 0) { gb_s(b, " style:master-page-name=\""); gb_s(b, maestra); gb_s(b, "\""); }
        gb_s(b, "><style:table-properties style:width=\""); cm_odt(b, (int32_t)tot); gb_s(b, "\" table:align=\"left\"");
        if (maestra && a == 0 && num_pag) { gb_s(b, " style:page-number=\""); gb_n(b, num_pag); gb_s(b, "\""); }
        gb_s(b, "/></style:style>");
        for (uint32_t c = 0; c < t->ncol; c++) {
            gb_s(b, "<style:style style:name=\""); gb_s(b, pre); gb_s(b, "Tb"); gb_n(b, n); gb_s(b, "."); gb_n(b, c);
            gb_s(b, "\" style:family=\"table-column\"><style:table-column-properties style:column-width=\""); cm_odt(b, t->ancho[c]); gb_s(b, "\"/></style:style>");
        }
        uint32_t filas = d->p[z].fila + 1u;
        for (uint32_t k = a; k <= z; k++) {
            if (k > a && d->p[k - 1].fila == d->p[k].fila && d->p[k - 1].col == d->p[k].col) continue;   /* una vez por celda */
            unsigned bits = celda_bordes(t, d->p[k].fila, filas, d->p[k].col); uint32_t fo = d->p[k].fondo;
            int ya = 0; for (uint32_t v = 0; v < nv; v++) if (vistos[v].bits == bits && vistos[v].fondo == fo) ya = 1;
            if (ya || nv >= 256) continue;
            vistos[nv].bits = bits; vistos[nv].fondo = fo; nv++;
            gb_s(b, "<style:style style:name=\""); celda_estilo(b, pre, bits, fo); gb_s(b, "\" style:family=\"table-cell\"><style:table-cell-properties fo:padding-left=\"0.191cm\" fo:padding-right=\"0.191cm\" fo:padding-top=\"0cm\" fo:padding-bottom=\"0cm\"");
            static const char *const LADO[4] = { " fo:border-left=\"", " fo:border-right=\"", " fo:border-top=\"", " fo:border-bottom=\"" };
            for (int l = 0; l < 4; l++) { gb_s(b, LADO[l]); gb_s(b, (bits >> l) & 1 ? "0.5pt solid #000000\"" : "none\""); }
            if (fo) { gb_s(b, " fo:background-color=\"#"); hex6(b, fo); gb_s(b, "\""); }
            gb_s(b, "/></style:style>");
        }
        i = z;
    }
}
static int odt_auto(struct gb *b, const struct dc_doc *d, const char *pre, struct odt_q *q, const char *maestra, uint32_t num_pag)
{
    for (int e = 0; e < DCE_N; e++) for (int a = 0; a < DCA_N; a++) {
        gb_s(b, "<style:style style:name=\""); gb_s(b, pre); gb_s(b, "P"); gb_n(b, e); gb_n(b, a); gb_s(b, "\" style:family=\"paragraph\" style:parent-style-name=\""); gb_s(b, odt_padre(e)); gb_s(b, "\"");
        if (e == DCE_VINETA || e == DCE_NUMERADA) { gb_s(b, " style:list-style-name=\""); gb_s(b, pre); gb_s(b, e == DCE_VINETA ? "L1\"" : "L2\""); }
        gb_s(b, ">");
        if (a) { gb_s(b, "<style:paragraph-properties fo:text-align=\""); gb_s(b, a == DCA_CENTRO ? "center" : a == DCA_DER ? "end" : "justify"); gb_s(b, "\"/>"); }
        gb_s(b, "</style:style>");
    }
    uint32_t nu = 0; uint8_t *u = usados(d, &nu); if (!u) return -1;   /* SOMA_431_FORMATO: un estilo por atributo usado */
    for (uint32_t f = 1; f < nu; f++) {
        if (!u[f]) continue;
        const struct dc_atr *a = dc_atr_de(d, (uint16_t)f);
        gb_s(b, "<style:style style:name=\""); gb_s(b, pre); gb_s(b, "T"); gb_n(b, f); gb_s(b, "\" style:family=\"text\"><style:text-properties");
        if (a->fl & DCF_B) gb_s(b, " fo:font-weight=\"bold\" style:font-weight-asian=\"bold\" style:font-weight-complex=\"bold\"");
        if (a->fl & DCF_I) gb_s(b, " fo:font-style=\"italic\" style:font-style-asian=\"italic\" style:font-style-complex=\"italic\"");
        if (a->fl & DCF_U) gb_s(b, " style:text-underline-style=\"solid\" style:text-underline-width=\"auto\" style:text-underline-color=\"font-color\"");
        if (a->fl & DCF_S) gb_s(b, " style:text-line-through-style=\"solid\" style:text-line-through-type=\"single\"");
        if (a->fl & (DCF_SUP | DCF_SUB)) gb_s(b, a->fl & DCF_SUP ? " style:text-position=\"super 58%\"" : " style:text-position=\"sub 58%\"");
        if (nombre_fuente(a->fuente)) { gb_s(b, " style:font-name=\""); gb_s(b, nombre_fuente(a->fuente)); gb_s(b, "\""); }
        if (a->tam) { gb_s(b, " fo:font-size=\""); medios_pt(b, a->tam); gb_s(b, "\" style:font-size-asian=\""); medios_pt(b, a->tam); gb_s(b, "\" style:font-size-complex=\""); medios_pt(b, a->tam); gb_s(b, "\""); }
        if (a->color) { gb_s(b, " fo:color=\"#"); hex6(b, a->color); gb_s(b, "\""); }
        if (a->fondo) { gb_s(b, " fo:background-color=\"#"); hex6(b, a->fondo); gb_s(b, "\""); }
        gb_s(b, "/></style:style>");
    }
    hj_free(u);
    /* SOMA_439_PARRAFO: un estilo de parrafo por combinacion con formato propio */
    if (odt_q_hace(q, d)) return -1;
    for (uint32_t i = 0, hechos = 0; i < d->np; i++) {
        if (q->id[i] != hechos + 1) continue;                            /* los numeros salen en orden: la primera vez de cada uno */
        hechos++;
        const struct dc_par *p = &d->p[i];
        gb_s(b, "<style:style style:name=\""); gb_s(b, pre); gb_s(b, "Q"); gb_n(b, q->id[i]); gb_s(b, "\" style:family=\"paragraph\" style:parent-style-name=\""); gb_s(b, odt_padre(p->estilo)); gb_s(b, "\"");
        if (p->estilo == DCE_VINETA || p->estilo == DCE_NUMERADA) { gb_s(b, " style:list-style-name=\""); gb_s(b, pre); gb_s(b, p->estilo == DCE_VINETA ? "L1\"" : "L2\""); }
        gb_s(b, ">"); odt_ppr(b, p, 0); gb_s(b, "</style:style>");
    }
    odt_tablas_auto(b, d, pre, maestra, num_pag);                     /* SOMA_444_TABLAS */
    gb_s(b, "<text:list-style style:name=\""); gb_s(b, pre); gb_s(b, "L1\"><text:list-level-style-bullet text:level=\"1\" text:bullet-char=\"\342\200\242\"><style:list-level-properties text:list-level-position-and-space-mode=\"label-alignment\"><style:list-level-label-alignment text:label-followed-by=\"listtab\" fo:text-indent=\"-0.635cm\" fo:margin-left=\"1.27cm\"/></style:list-level-properties></text:list-level-style-bullet></text:list-style>");
    gb_s(b, "<text:list-style style:name=\""); gb_s(b, pre); gb_s(b, "L2\"><text:list-level-style-number text:level=\"1\" style:num-suffix=\".\" style:num-format=\"1\"><style:list-level-properties text:list-level-position-and-space-mode=\"label-alignment\"><style:list-level-label-alignment text:label-followed-by=\"listtab\" fo:text-indent=\"-0.635cm\" fo:margin-left=\"1.27cm\"/></style:list-level-properties></text:list-level-style-number></text:list-style>");
    return 0;
}
/* los parrafos [a, z] (las listas, juntas en su text:list) */
static void odt_tramo(struct gb *b, const struct dc_doc *d, uint32_t a, uint32_t z, const char *pre, const struct odt_q *q, int pm)
{
    for (uint32_t i = a; i <= z && !b->err; ) {
        const struct dc_par *p = &d->p[i];
        if (p->estilo == DCE_VINETA || p->estilo == DCE_NUMERADA) {
            int e = p->estilo;
            gb_s(b, "<text:list text:style-name=\""); gb_s(b, pre); gb_s(b, e == DCE_VINETA ? "L1\">" : "L2\">");
            while (i <= z && d->p[i].estilo == e) { gb_s(b, "<text:list-item>"); odt_par(b, d, &d->p[i], q->id[i], pre, pm && i == 0); gb_s(b, "</text:list-item>"); i++; }
            gb_s(b, "</text:list>");
            continue;
        }
        odt_par(b, d, p, q->id[i], pre, pm && i == 0); i++;
    }
}
static void odt_cuerpo(struct gb *b, const struct dc_doc *d, const char *pre, const struct odt_q *q, int pm)
{
    uint32_t n = 0;
    for (uint32_t i = 0; i < d->np && !b->err; ) {
        if (!d->p[i].tabla || !dc_tabla_de(d, i)) { uint32_t j = i; while (j + 1 < d->np && !d->p[j + 1].tabla) j++; odt_tramo(b, d, i, j, pre, q, pm && i == 0); i = j + 1; continue; }
        /* SOMA_444_TABLAS: table:table, con sus columnas, la fila de encabezado y las celdas */
        uint32_t a, z; dc_tabla_rango(d, i, &a, &z); const struct dc_tbl *t = dc_tabla_de(d, i); n++;
        uint32_t filas = d->p[z].fila + 1u;
        gb_s(b, "<table:table table:name=\""); gb_s(b, pre); gb_s(b, "Tabla"); gb_n(b, n); gb_s(b, "\" table:style-name=\""); gb_s(b, pre); gb_s(b, "Tb"); gb_n(b, n); gb_s(b, "\">");
        for (uint32_t c = 0; c < t->ncol; c++) { gb_s(b, "<table:table-column table:style-name=\""); gb_s(b, pre); gb_s(b, "Tb"); gb_n(b, n); gb_s(b, "."); gb_n(b, c); gb_s(b, "\"/>"); }
        for (uint32_t k = a; k <= z && !b->err; ) {
            const struct dc_par *p = &d->p[k];
            int cab = p->fila == 0 && (t->marcas & DCT_CAB);
            if (cab) gb_s(b, "<table:table-header-rows>");
            gb_s(b, "<table:table-row>");
            while (k <= z && d->p[k].fila == p->fila) {
                uint32_t x, y; dc_celda_rango(d, k, &x, &y); if (y > z) y = z;
                gb_s(b, "<table:table-cell table:style-name=\""); celda_estilo(b, pre, celda_bordes(t, d->p[k].fila, filas, d->p[k].col), d->p[k].fondo); gb_s(b, "\" office:value-type=\"string\">");
                odt_tramo(b, d, x, y, pre, q, 0);
                gb_s(b, "</table:table-cell>");
                k = y + 1;
            }
            gb_s(b, "</table:table-row>");
            if (cab) gb_s(b, "</table:table-header-rows>");
        }
        gb_s(b, "</table:table>");
        i = z + 1;
    }
}
/* SOMA_440_PAGINA: la pagina en ODF. El margen de arriba de la pagina es la distancia del encabezado al borde; el encabezado mide
 * (margen de arriba - esa distancia), con su separacion del texto dentro (asi lo entiende LibreOffice). Sin encabezado, el margen
 * de arriba es el del texto. Lo mismo abajo. */
#define ODT_SEP 142                                                    /* 0,25 cm entre el encabezado (o el pie) y el texto */
static void odt_layout(struct gb *b, const char *nombre, const struct dc_pag *g, int cab, int pie)
{
    gb_s(b, "<style:page-layout style:name=\""); gb_s(b, nombre); gb_s(b, "\"><style:page-layout-properties fo:page-width=\""); cm_odt(b, g->ancho);
    gb_s(b, "\" fo:page-height=\""); cm_odt(b, g->alto); gb_s(b, g->ancho > g->alto ? "\" style:print-orientation=\"landscape\"" : "\" style:print-orientation=\"portrait\"");
    gb_s(b, " fo:margin-top=\""); cm_odt(b, cab && g->cab < g->sup ? g->cab : g->sup); gb_s(b, "\" fo:margin-bottom=\""); cm_odt(b, pie && g->pie < g->inf ? g->pie : g->inf);
    gb_s(b, "\" fo:margin-left=\""); cm_odt(b, g->izq); gb_s(b, "\" fo:margin-right=\""); cm_odt(b, g->der); gb_s(b, "\"/>");
    for (int k = 0; k < 2; k++) {
        if (!(k ? pie : cab)) continue;
        int32_t hueco = k ? (int32_t)g->inf - g->pie : (int32_t)g->sup - g->cab; if (hueco < 0) hueco = 0;
        int32_t sep = hueco < ODT_SEP ? hueco : ODT_SEP;
        gb_s(b, k ? "<style:footer-style><style:header-footer-properties fo:min-height=\"" : "<style:header-style><style:header-footer-properties fo:min-height=\"");
        cm_odt(b, hueco); gb_s(b, k ? "\" fo:margin-top=\"" : "\" fo:margin-bottom=\""); cm_odt(b, sep);
        gb_s(b, k ? "\" style:dynamic-spacing=\"false\"/></style:footer-style>" : "\" style:dynamic-spacing=\"false\"/></style:header-style>");
    }
    gb_s(b, "</style:page-layout>");
}
static void odt_zona(struct gb *b, const struct dc_doc *d, int z, const struct odt_q *q)
{
    static const char *const PRE[DCZ_N] = { "Z0", "Z1", "Z2", "Z3" };
    gb_s(b, z & 1 ? "<style:footer>" : "<style:header>");
    odt_cuerpo(b, d->zona[z], PRE[z], q, 0);
    gb_s(b, z & 1 ? "</style:footer>" : "</style:header>");
}
uint8_t *dc_escribe_odt(const struct dc_doc *d, const char *titulo, uint32_t *nout)
{
    *nout = 0;
    struct zw *z = zw_nuevo(); if (!z) return 0;
    static const char MIME[] = "application/vnd.oasis.opendocument.text";
    int mal = zw_pon(z, "mimetype", (const uint8_t *)MIME, sizeof MIME - 1, 0) != 0;     /* el primero y sin comprimir */
    struct gb b; zero(&b, sizeof b); struct odt_q q; zero(&q, sizeof q);
    struct odt_q qz[DCZ_N]; zero(qz, sizeof qz);
    struct dc_pag g; dc_pag_de(d, &g);                                 /* SOMA_440_PAGINA */
    int hay[DCZ_N]; for (int k = 0; k < DCZ_N; k++) hay[k] = !dc_zona_vacia(d->zona[k]) && ((g.marcas & DCG_PRIMERA) || k < DCZ_CAB1);
    int primera = (g.marcas & DCG_PRIMERA) != 0, pm = primera || g.inicio != 1;
#define FUENTES_ODT "<office:font-face-decls><style:font-face style:name=\"Liberation Sans\" svg:font-family=\"&apos;Liberation Sans&apos;\" style:font-family-generic=\"swiss\" style:font-pitch=\"variable\"/>" \
    "<style:font-face style:name=\"Liberation Serif\" svg:font-family=\"&apos;Liberation Serif&apos;\" style:font-family-generic=\"roman\" style:font-pitch=\"variable\"/>" \
    "<style:font-face style:name=\"Liberation Mono\" svg:font-family=\"&apos;Liberation Mono&apos;\" style:font-family-generic=\"modern\" style:font-pitch=\"fixed\"/></office:font-face-decls>"
#define NS " xmlns:office=\"urn:oasis:names:tc:opendocument:xmlns:office:1.0\" xmlns:style=\"urn:oasis:names:tc:opendocument:xmlns:style:1.0\" xmlns:text=\"urn:oasis:names:tc:opendocument:xmlns:text:1.0\" xmlns:fo=\"urn:oasis:names:tc:opendocument:xmlns:xsl-fo-compatible:1.0\" xmlns:dc=\"http://purl.org/dc/elements/1.1/\" xmlns:meta=\"urn:oasis:names:tc:opendocument:xmlns:meta:1.0\" xmlns:svg=\"urn:oasis:names:tc:opendocument:xmlns:svg-compatible:1.0\" xmlns:table=\"urn:oasis:names:tc:opendocument:xmlns:table:1.0\" office:version=\"1.2\""
    if (!mal) {
        gb_s(&b, "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<office:document-content" NS ">" FUENTES_ODT "<office:automatic-styles>");
        if (odt_auto(&b, d, "", &q, pm && d->p[0].tabla ? (primera ? "First_20_Page" : "Standard") : 0, g.inicio)) mal = 1;   /* SOMA_444_TABLAS: si empieza con una tabla, la abre ella */
        if (!mal && pm && !d->p[0].tabla) {                              /* SOMA_440_PAGINA: el primer parrafo abre la pagina maestra */
            const struct dc_par *p = &d->p[0];
            gb_s(&b, "<style:style style:name=\"PM\" style:family=\"paragraph\" style:parent-style-name=\""); gb_s(&b, odt_padre(p->estilo)); gb_s(&b, "\"");
            if (p->estilo == DCE_VINETA || p->estilo == DCE_NUMERADA) gb_s(&b, p->estilo == DCE_VINETA ? " style:list-style-name=\"L1\"" : " style:list-style-name=\"L2\"");
            gb_s(&b, primera ? " style:master-page-name=\"First_20_Page\">" : " style:master-page-name=\"Standard\">");
            odt_ppr(&b, p, g.inicio ? g.inicio : 0); gb_s(&b, "</style:style>");
        }
        gb_s(&b, "</office:automatic-styles><office:body><office:text>");
        if (!mal) odt_cuerpo(&b, d, "", &q, pm && !d->p[0].tabla);
        gb_s(&b, "</office:text></office:body></office:document-content>");
        if (pon(z, "content.xml", &b)) mal = 1;
    }
    if (!mal) {
        gb_s(&b, "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<office:document-styles" NS ">" FUENTES_ODT "<office:styles>"
            "<style:default-style style:family=\"paragraph\"><style:paragraph-properties fo:margin-bottom=\"0.212cm\" fo:line-height=\"115%\"/><style:text-properties style:font-name=\"Liberation Sans\" fo:font-family=\"'Liberation Sans'\" fo:font-size=\"11pt\" fo:language=\"es\" fo:country=\"ES\"/></style:default-style>"
            "<style:style style:name=\"Standard\" style:family=\"paragraph\" style:class=\"text\"/>"
            "<style:style style:name=\"Heading\" style:family=\"paragraph\" style:parent-style-name=\"Standard\" style:next-style-name=\"Standard\" style:class=\"text\"><style:paragraph-properties fo:keep-with-next=\"always\"/><style:text-properties fo:font-weight=\"bold\"/></style:style>"
            "<style:style style:name=\"Heading_20_1\" style:display-name=\"Heading 1\" style:family=\"paragraph\" style:parent-style-name=\"Heading\" style:next-style-name=\"Standard\" style:default-outline-level=\"1\" style:class=\"text\"><style:paragraph-properties fo:margin-top=\"0.423cm\" fo:margin-bottom=\"0.212cm\"/><style:text-properties fo:font-size=\"18pt\" fo:font-weight=\"bold\"/></style:style>"
            "<style:style style:name=\"Heading_20_2\" style:display-name=\"Heading 2\" style:family=\"paragraph\" style:parent-style-name=\"Heading\" style:next-style-name=\"Standard\" style:default-outline-level=\"2\" style:class=\"text\"><style:paragraph-properties fo:margin-top=\"0.353cm\" fo:margin-bottom=\"0.176cm\"/><style:text-properties fo:font-size=\"15pt\" fo:font-weight=\"bold\"/></style:style>"
            "<style:style style:name=\"Heading_20_3\" style:display-name=\"Heading 3\" style:family=\"paragraph\" style:parent-style-name=\"Heading\" style:next-style-name=\"Standard\" style:default-outline-level=\"3\" style:class=\"text\"><style:paragraph-properties fo:margin-top=\"0.282cm\" fo:margin-bottom=\"0.141cm\"/><style:text-properties fo:font-size=\"13pt\" fo:font-weight=\"bold\"/></style:style>"
            "<style:style style:name=\"List_20_Paragraph\" style:display-name=\"List Paragraph\" style:family=\"paragraph\" style:parent-style-name=\"Standard\" style:class=\"list\"><style:paragraph-properties fo:margin-bottom=\"0.071cm\"/></style:style>"
            "<style:style style:name=\"Quotations\" style:family=\"paragraph\" style:parent-style-name=\"Standard\" style:class=\"html\"><style:paragraph-properties fo:margin-left=\"1cm\" fo:margin-right=\"1cm\" fo:margin-top=\"0.212cm\" fo:margin-bottom=\"0.212cm\"/><style:text-properties fo:font-style=\"italic\" fo:color=\"#555555\"/></style:style>"
            "</office:styles><office:automatic-styles>");
        static const char *const PRE[DCZ_N] = { "Z0", "Z1", "Z2", "Z3" };   /* SOMA_440_PAGINA: los estilos de los encabezados y pies */
        for (int k = 0; k < DCZ_N && !mal; k++) if (hay[k] && odt_auto(&b, d->zona[k], PRE[k], &qz[k], 0, 0)) mal = 1;
        odt_layout(&b, "pm1", &g, hay[DCZ_CAB], hay[DCZ_PIE]);
        if (primera) odt_layout(&b, "pm2", &g, hay[DCZ_CAB1], hay[DCZ_PIE1]);
        gb_s(&b, "</office:automatic-styles><office:master-styles><style:master-page style:name=\"Standard\" style:page-layout-name=\"pm1\">");
        if (!mal && hay[DCZ_CAB]) odt_zona(&b, d, DCZ_CAB, &qz[DCZ_CAB]);
        if (!mal && hay[DCZ_PIE]) odt_zona(&b, d, DCZ_PIE, &qz[DCZ_PIE]);
        gb_s(&b, "</style:master-page>");
        if (primera) {
            gb_s(&b, "<style:master-page style:name=\"First_20_Page\" style:display-name=\"First Page\" style:page-layout-name=\"pm2\" style:next-style-name=\"Standard\">");
            if (!mal && hay[DCZ_CAB1]) odt_zona(&b, d, DCZ_CAB1, &qz[DCZ_CAB1]);
            if (!mal && hay[DCZ_PIE1]) odt_zona(&b, d, DCZ_PIE1, &qz[DCZ_PIE1]);
            gb_s(&b, "</style:master-page>");
        }
        gb_s(&b, "</office:master-styles></office:document-styles>");
        if (pon(z, "styles.xml", &b)) mal = 1;
    }
    if (!mal) {
        gb_s(&b, "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<office:document-meta" NS "><office:meta><meta:generator>SOMA</meta:generator><dc:title>");
        gb_esc(&b, titulo ? titulo : ""); gb_s(&b, "</dc:title></office:meta></office:document-meta>");
        if (pon(z, "meta.xml", &b)) mal = 1;
    }
    if (!mal) {
        static const char MAN[] = "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<manifest:manifest xmlns:manifest=\"urn:oasis:names:tc:opendocument:xmlns:manifest:1.0\" manifest:version=\"1.2\">"
            "<manifest:file-entry manifest:full-path=\"/\" manifest:version=\"1.2\" manifest:media-type=\"application/vnd.oasis.opendocument.text\"/>"
            "<manifest:file-entry manifest:full-path=\"content.xml\" manifest:media-type=\"text/xml\"/><manifest:file-entry manifest:full-path=\"styles.xml\" manifest:media-type=\"text/xml\"/>"
            "<manifest:file-entry manifest:full-path=\"meta.xml\" manifest:media-type=\"text/xml\"/></manifest:manifest>";
        if (zw_pon(z, "META-INF/manifest.xml", (const uint8_t *)MAN, sizeof MAN - 1, 1)) mal = 1;
    }
#undef NS
#undef FUENTES_ODT
    odt_q_libera(&q);
    for (int k = 0; k < DCZ_N; k++) odt_q_libera(&qz[k]);
    gb_libera(&b);
    uint8_t *r = zw_cierra(z, nout);
    if (mal && r) { hj_free(r); r = 0; *nout = 0; }
    return r;
}
