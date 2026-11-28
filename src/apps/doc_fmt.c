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
    if (empieza(d, n, "SOMA-DOC 1\n")) return DCF_SOMA;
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

/* ---------------------------------------------------------------- DOCX */
static const char *jc(int a) { return a == DCA_CENTRO ? "center" : a == DCA_DER ? "right" : a == DCA_JUST ? "both" : 0; }
static void docx_runs(struct gb *b, const struct dc_par *p)
{
    for (uint32_t i = 0; i < p->n; ) {
        uint8_t f = p->f[i];
        uint32_t j = i; while (j < p->n && p->f[j] == f) j++;
        /* el tramo [i, j) con el mismo formato; dentro, los tabuladores son <w:tab/> */
        gb_s(b, "<w:r>");
        if (f) { gb_s(b, "<w:rPr>"); if (f & DCF_B) gb_s(b, "<w:b/>"); if (f & DCF_I) gb_s(b, "<w:i/>"); if (f & DCF_S) gb_s(b, "<w:strike/>"); if (f & DCF_U) gb_s(b, "<w:u w:val=\"single\"/>"); gb_s(b, "</w:rPr>"); }
        for (uint32_t a = i; a < j; ) {
            if (p->t[a] == '\t') { gb_s(b, "<w:tab/>"); a++; continue; }
            uint32_t e = a; while (e < j && p->t[e] != '\t') e++;
            gb_s(b, "<w:t xml:space=\"preserve\">"); esc_n(b, p->t + a, e - a); gb_s(b, "</w:t>");
            a = e;
        }
        gb_s(b, "</w:r>");
        i = j;
    }
}
uint8_t *dc_escribe_docx(const struct dc_doc *d, const char *titulo, uint32_t *nout)
{
    *nout = 0;
    struct zw *z = zw_nuevo(); if (!z) return 0;
    int mal = 0; struct gb b; zero(&b, sizeof b);
    static const char CT[] = "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n<Types xmlns=\"http://schemas.openxmlformats.org/package/2006/content-types\">"
        "<Default Extension=\"rels\" ContentType=\"application/vnd.openxmlformats-package.relationships+xml\"/><Default Extension=\"xml\" ContentType=\"application/xml\"/>"
        "<Override PartName=\"/word/document.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml\"/>"
        "<Override PartName=\"/word/styles.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.wordprocessingml.styles+xml\"/>"
        "<Override PartName=\"/word/numbering.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.wordprocessingml.numbering+xml\"/>"
        "<Override PartName=\"/docProps/core.xml\" ContentType=\"application/vnd.openxmlformats-package.core-properties+xml\"/>"
        "<Override PartName=\"/docProps/app.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.extended-properties+xml\"/></Types>";
    static const char RELS[] = "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">"
        "<Relationship Id=\"rId1\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument\" Target=\"word/document.xml\"/>"
        "<Relationship Id=\"rId2\" Type=\"http://schemas.openxmlformats.org/package/2006/relationships/metadata/core-properties\" Target=\"docProps/core.xml\"/>"
        "<Relationship Id=\"rId3\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/extended-properties\" Target=\"docProps/app.xml\"/></Relationships>";
    static const char DRELS[] = "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">"
        "<Relationship Id=\"rId1\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/styles\" Target=\"styles.xml\"/>"
        "<Relationship Id=\"rId2\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/numbering\" Target=\"numbering.xml\"/></Relationships>";
    static const char APP[] = "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n<Properties xmlns=\"http://schemas.openxmlformats.org/officeDocument/2006/extended-properties\"><Application>SOMA</Application></Properties>";
    static const char STY[] = "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n<w:styles xmlns:w=\"http://schemas.openxmlformats.org/wordprocessingml/2006/main\">"
        "<w:docDefaults><w:rPrDefault><w:rPr><w:rFonts w:ascii=\"Liberation Sans\" w:hAnsi=\"Liberation Sans\" w:cs=\"Liberation Sans\"/><w:sz w:val=\"22\"/><w:lang w:val=\"es-ES\"/></w:rPr></w:rPrDefault>"
        "<w:pPrDefault><w:pPr><w:spacing w:after=\"120\" w:line=\"276\" w:lineRule=\"auto\"/></w:pPr></w:pPrDefault></w:docDefaults>"
        "<w:style w:type=\"paragraph\" w:default=\"1\" w:styleId=\"Normal\"><w:name w:val=\"Normal\"/><w:qFormat/></w:style>"
        "<w:style w:type=\"paragraph\" w:styleId=\"Heading1\"><w:name w:val=\"heading 1\"/><w:basedOn w:val=\"Normal\"/><w:next w:val=\"Normal\"/><w:qFormat/><w:pPr><w:keepNext/><w:spacing w:before=\"240\" w:after=\"120\"/><w:outlineLvl w:val=\"0\"/></w:pPr><w:rPr><w:b/><w:sz w:val=\"36\"/></w:rPr></w:style>"
        "<w:style w:type=\"paragraph\" w:styleId=\"Heading2\"><w:name w:val=\"heading 2\"/><w:basedOn w:val=\"Normal\"/><w:next w:val=\"Normal\"/><w:qFormat/><w:pPr><w:keepNext/><w:spacing w:before=\"200\" w:after=\"100\"/><w:outlineLvl w:val=\"1\"/></w:pPr><w:rPr><w:b/><w:sz w:val=\"30\"/></w:rPr></w:style>"
        "<w:style w:type=\"paragraph\" w:styleId=\"Heading3\"><w:name w:val=\"heading 3\"/><w:basedOn w:val=\"Normal\"/><w:next w:val=\"Normal\"/><w:qFormat/><w:pPr><w:keepNext/><w:spacing w:before=\"160\" w:after=\"80\"/><w:outlineLvl w:val=\"2\"/></w:pPr><w:rPr><w:b/><w:sz w:val=\"26\"/></w:rPr></w:style>"
        "<w:style w:type=\"paragraph\" w:styleId=\"ListParagraph\"><w:name w:val=\"List Paragraph\"/><w:basedOn w:val=\"Normal\"/><w:qFormat/><w:pPr><w:spacing w:after=\"40\"/><w:ind w:left=\"720\"/></w:pPr></w:style>"
        "<w:style w:type=\"paragraph\" w:styleId=\"Quote\"><w:name w:val=\"Quote\"/><w:basedOn w:val=\"Normal\"/><w:qFormat/><w:pPr><w:ind w:left=\"720\" w:right=\"720\"/></w:pPr><w:rPr><w:i/><w:color w:val=\"555555\"/></w:rPr></w:style>"
        "</w:styles>";
    if (zw_pon(z, "[Content_Types].xml", (const uint8_t *)CT, sizeof CT - 1, 1) || zw_pon(z, "_rels/.rels", (const uint8_t *)RELS, sizeof RELS - 1, 1)) mal = 1;
    if (!mal && (pon_s(z, "word/_rels/document.xml.rels", DRELS) || pon_s(z, "word/styles.xml", STY) || pon_s(z, "docProps/app.xml", APP))) mal = 1;
    if (!mal) {
        gb_s(&b, "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n<cp:coreProperties xmlns:cp=\"http://schemas.openxmlformats.org/package/2006/metadata/core-properties\" xmlns:dc=\"http://purl.org/dc/elements/1.1/\"><dc:title>");
        gb_esc(&b, titulo ? titulo : ""); gb_s(&b, "</dc:title><dc:creator>SOMA</dc:creator></cp:coreProperties>");
        if (pon(z, "docProps/core.xml", &b)) mal = 1;
    }
    /* numeracion: 1 = viñetas; 2.. = una lista numerada por cada tramo de parrafos numerados (cada una empieza en 1) */
    uint32_t listas = 0;
    for (uint32_t i = 0; i < d->np; i++) if (d->p[i].estilo == DCE_NUMERADA && (i == 0 || d->p[i - 1].estilo != DCE_NUMERADA)) listas++;
    if (!mal) {
        gb_s(&b, "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n<w:numbering xmlns:w=\"http://schemas.openxmlformats.org/wordprocessingml/2006/main\">"
            "<w:abstractNum w:abstractNumId=\"0\"><w:multiLevelType w:val=\"singleLevel\"/><w:lvl w:ilvl=\"0\"><w:start w:val=\"1\"/><w:numFmt w:val=\"bullet\"/><w:lvlText w:val=\"\342\200\242\"/><w:lvlJc w:val=\"left\"/><w:pPr><w:ind w:left=\"720\" w:hanging=\"360\"/></w:pPr></w:lvl></w:abstractNum>"
            "<w:abstractNum w:abstractNumId=\"1\"><w:multiLevelType w:val=\"singleLevel\"/><w:lvl w:ilvl=\"0\"><w:start w:val=\"1\"/><w:numFmt w:val=\"decimal\"/><w:lvlText w:val=\"%1.\"/><w:lvlJc w:val=\"left\"/><w:pPr><w:ind w:left=\"720\" w:hanging=\"360\"/></w:pPr></w:lvl></w:abstractNum>"
            "<w:num w:numId=\"1\"><w:abstractNumId w:val=\"0\"/></w:num>");
        for (uint32_t k = 0; k < listas; k++) { gb_s(&b, "<w:num w:numId=\""); gb_n(&b, (int64_t)k + 2); gb_s(&b, "\"><w:abstractNumId w:val=\"1\"/><w:lvlOverride w:ilvl=\"0\"><w:startOverride w:val=\"1\"/></w:lvlOverride></w:num>"); }
        gb_s(&b, "</w:numbering>");
        if (pon(z, "word/numbering.xml", &b)) mal = 1;
    }
    if (!mal) {
        gb_s(&b, "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n<w:document xmlns:w=\"http://schemas.openxmlformats.org/wordprocessingml/2006/main\"><w:body>");
        uint32_t lista = 1;
        for (uint32_t i = 0; i < d->np && !b.err; i++) {
            const struct dc_par *p = &d->p[i];
            if (p->estilo == DCE_NUMERADA && (i == 0 || d->p[i - 1].estilo != DCE_NUMERADA)) lista++;
            gb_s(&b, "<w:p>");
            const char *st = p->estilo == DCE_T1 ? "Heading1" : p->estilo == DCE_T2 ? "Heading2" : p->estilo == DCE_T3 ? "Heading3" : p->estilo == DCE_CITA ? "Quote" : (p->estilo == DCE_VINETA || p->estilo == DCE_NUMERADA) ? "ListParagraph" : 0;
            if (st || jc(p->alin)) {
                gb_s(&b, "<w:pPr>");
                if (st) { gb_s(&b, "<w:pStyle w:val=\""); gb_s(&b, st); gb_s(&b, "\"/>"); }
                if (p->estilo == DCE_VINETA) gb_s(&b, "<w:numPr><w:ilvl w:val=\"0\"/><w:numId w:val=\"1\"/></w:numPr>");
                if (p->estilo == DCE_NUMERADA) { gb_s(&b, "<w:numPr><w:ilvl w:val=\"0\"/><w:numId w:val=\""); gb_n(&b, lista); gb_s(&b, "\"/></w:numPr>"); }
                if (jc(p->alin)) { gb_s(&b, "<w:jc w:val=\""); gb_s(&b, jc(p->alin)); gb_s(&b, "\"/>"); }
                gb_s(&b, "</w:pPr>");
            }
            docx_runs(&b, p);
            gb_s(&b, "</w:p>");
        }
        gb_s(&b, "<w:sectPr><w:pgSz w:w=\"11906\" w:h=\"16838\"/><w:pgMar w:top=\"1417\" w:right=\"1701\" w:bottom=\"1417\" w:left=\"1701\" w:header=\"708\" w:footer=\"708\" w:gutter=\"0\"/></w:sectPr></w:body></w:document>");
        if (pon(z, "word/document.xml", &b)) mal = 1;
    }
    gb_libera(&b);
    uint8_t *r = zw_cierra(z, nout);
    if (mal && r) { hj_free(r); r = 0; *nout = 0; }
    return r;
}

/* ---------------------------------------------------------------- ODT */
static void odt_texto(struct gb *b, const char *t, uint32_t n, int *esp)
{
    for (uint32_t a = 0; a < n; ) {
        if (t[a] == '\t') { gb_s(b, "<text:tab/>"); a++; *esp = 0; continue; }
        if (t[a] == ' ' && (*esp || a + 1 >= n || t[a + 1] == ' ')) {   /* espacios seguidos (o al principio): <text:s/> */
            uint32_t e = a; while (e < n && t[e] == ' ') e++;
            uint32_t k = e - a;
            if (!*esp) { gb_c(b, ' '); k--; }
            if (k) { gb_s(b, "<text:s text:c=\""); gb_n(b, k); gb_s(b, "\"/>"); }
            *esp = 1; a = e; continue;
        }
        uint32_t e = a; while (e < n && t[e] != '\t' && !(t[e] == ' ' && e + 1 < n && t[e + 1] == ' ')) e++;
        if (e == a) e = a + 1;
        esc_n(b, t + a, e - a); *esp = t[e - 1] == ' ';
        a = e;
    }
}
static void odt_par(struct gb *b, const struct dc_par *p)
{
    int h = p->estilo == DCE_T1 ? 1 : p->estilo == DCE_T2 ? 2 : p->estilo == DCE_T3 ? 3 : 0;
    if (h) { gb_s(b, "<text:h text:outline-level=\""); gb_n(b, h); gb_s(b, "\""); } else gb_s(b, "<text:p");
    gb_s(b, " text:style-name=\"P"); gb_n(b, p->estilo); gb_n(b, p->alin); gb_s(b, "\">");
    int esp = 1;
    for (uint32_t i = 0; i < p->n; ) {
        uint8_t f = p->f[i]; uint32_t j = i; while (j < p->n && p->f[j] == f) j++;
        if (f) { gb_s(b, "<text:span text:style-name=\"T"); gb_n(b, f); gb_s(b, "\">"); }
        odt_texto(b, p->t + i, j - i, &esp);
        if (f) gb_s(b, "</text:span>");
        i = j;
    }
    gb_s(b, h ? "</text:h>" : "</text:p>");
}
static const char *odt_padre(int e) { return e == DCE_T1 ? "Heading_20_1" : e == DCE_T2 ? "Heading_20_2" : e == DCE_T3 ? "Heading_20_3" : e == DCE_CITA ? "Quotations" : e == DCE_VINETA || e == DCE_NUMERADA ? "List_20_Paragraph" : "Standard"; }
uint8_t *dc_escribe_odt(const struct dc_doc *d, const char *titulo, uint32_t *nout)
{
    *nout = 0;
    struct zw *z = zw_nuevo(); if (!z) return 0;
    static const char MIME[] = "application/vnd.oasis.opendocument.text";
    int mal = zw_pon(z, "mimetype", (const uint8_t *)MIME, sizeof MIME - 1, 0) != 0;     /* el primero y sin comprimir */
    struct gb b; zero(&b, sizeof b);
#define NS " xmlns:office=\"urn:oasis:names:tc:opendocument:xmlns:office:1.0\" xmlns:style=\"urn:oasis:names:tc:opendocument:xmlns:style:1.0\" xmlns:text=\"urn:oasis:names:tc:opendocument:xmlns:text:1.0\" xmlns:fo=\"urn:oasis:names:tc:opendocument:xmlns:xsl-fo-compatible:1.0\" xmlns:dc=\"http://purl.org/dc/elements/1.1/\" xmlns:meta=\"urn:oasis:names:tc:opendocument:xmlns:meta:1.0\" office:version=\"1.2\""
    if (!mal) {
        gb_s(&b, "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<office:document-content" NS "><office:automatic-styles>");
        for (int e = 0; e < DCE_N; e++) for (int a = 0; a < DCA_N; a++) {
            gb_s(&b, "<style:style style:name=\"P"); gb_n(&b, e); gb_n(&b, a); gb_s(&b, "\" style:family=\"paragraph\" style:parent-style-name=\""); gb_s(&b, odt_padre(e)); gb_s(&b, "\"");
            if (e == DCE_VINETA) gb_s(&b, " style:list-style-name=\"L1\""); else if (e == DCE_NUMERADA) gb_s(&b, " style:list-style-name=\"L2\"");
            gb_s(&b, ">");
            if (a) { gb_s(&b, "<style:paragraph-properties fo:text-align=\""); gb_s(&b, a == DCA_CENTRO ? "center" : a == DCA_DER ? "end" : "justify"); gb_s(&b, "\"/>"); }
            gb_s(&b, "</style:style>");
        }
        for (int f = 1; f <= (int)DCF_TODO; f++) {
            gb_s(&b, "<style:style style:name=\"T"); gb_n(&b, f); gb_s(&b, "\" style:family=\"text\"><style:text-properties");
            if (f & DCF_B) gb_s(&b, " fo:font-weight=\"bold\" style:font-weight-asian=\"bold\" style:font-weight-complex=\"bold\"");
            if (f & DCF_I) gb_s(&b, " fo:font-style=\"italic\" style:font-style-asian=\"italic\" style:font-style-complex=\"italic\"");
            if (f & DCF_U) gb_s(&b, " style:text-underline-style=\"solid\" style:text-underline-width=\"auto\" style:text-underline-color=\"font-color\"");
            if (f & DCF_S) gb_s(&b, " style:text-line-through-style=\"solid\" style:text-line-through-type=\"single\"");
            gb_s(&b, "/></style:style>");
        }
        gb_s(&b, "<text:list-style style:name=\"L1\"><text:list-level-style-bullet text:level=\"1\" text:bullet-char=\"\342\200\242\"><style:list-level-properties text:list-level-position-and-space-mode=\"label-alignment\"><style:list-level-label-alignment text:label-followed-by=\"listtab\" fo:text-indent=\"-0.635cm\" fo:margin-left=\"1.27cm\"/></style:list-level-properties></text:list-level-style-bullet></text:list-style>"
            "<text:list-style style:name=\"L2\"><text:list-level-style-number text:level=\"1\" style:num-suffix=\".\" style:num-format=\"1\"><style:list-level-properties text:list-level-position-and-space-mode=\"label-alignment\"><style:list-level-label-alignment text:label-followed-by=\"listtab\" fo:text-indent=\"-0.635cm\" fo:margin-left=\"1.27cm\"/></style:list-level-properties></text:list-level-style-number></text:list-style>"
            "</office:automatic-styles><office:body><office:text>");
        for (uint32_t i = 0; i < d->np && !b.err; ) {
            const struct dc_par *p = &d->p[i];
            if (p->estilo == DCE_VINETA || p->estilo == DCE_NUMERADA) {
                int e = p->estilo;
                gb_s(&b, e == DCE_VINETA ? "<text:list text:style-name=\"L1\">" : "<text:list text:style-name=\"L2\">");
                while (i < d->np && d->p[i].estilo == e) { gb_s(&b, "<text:list-item>"); odt_par(&b, &d->p[i]); gb_s(&b, "</text:list-item>"); i++; }
                gb_s(&b, "</text:list>");
                continue;
            }
            odt_par(&b, p); i++;
        }
        gb_s(&b, "</office:text></office:body></office:document-content>");
        if (pon(z, "content.xml", &b)) mal = 1;
    }
    if (!mal) {
        static const char STY[] = "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<office:document-styles" NS "><office:styles>"
            "<style:default-style style:family=\"paragraph\"><style:paragraph-properties fo:margin-bottom=\"0.21cm\"/><style:text-properties style:font-name=\"Liberation Sans\" fo:font-family=\"'Liberation Sans'\" fo:font-size=\"11pt\" fo:language=\"es\" fo:country=\"ES\"/></style:default-style>"
            "<style:style style:name=\"Standard\" style:family=\"paragraph\" style:class=\"text\"/>"
            "<style:style style:name=\"Heading\" style:family=\"paragraph\" style:parent-style-name=\"Standard\" style:next-style-name=\"Standard\" style:class=\"text\"><style:paragraph-properties fo:margin-top=\"0.42cm\" fo:margin-bottom=\"0.21cm\" fo:keep-with-next=\"always\"/><style:text-properties fo:font-weight=\"bold\"/></style:style>"
            "<style:style style:name=\"Heading_20_1\" style:display-name=\"Heading 1\" style:family=\"paragraph\" style:parent-style-name=\"Heading\" style:next-style-name=\"Standard\" style:default-outline-level=\"1\" style:class=\"text\"><style:text-properties fo:font-size=\"18pt\" fo:font-weight=\"bold\"/></style:style>"
            "<style:style style:name=\"Heading_20_2\" style:display-name=\"Heading 2\" style:family=\"paragraph\" style:parent-style-name=\"Heading\" style:next-style-name=\"Standard\" style:default-outline-level=\"2\" style:class=\"text\"><style:text-properties fo:font-size=\"15pt\" fo:font-weight=\"bold\"/></style:style>"
            "<style:style style:name=\"Heading_20_3\" style:display-name=\"Heading 3\" style:family=\"paragraph\" style:parent-style-name=\"Heading\" style:next-style-name=\"Standard\" style:default-outline-level=\"3\" style:class=\"text\"><style:text-properties fo:font-size=\"13pt\" fo:font-weight=\"bold\"/></style:style>"
            "<style:style style:name=\"List_20_Paragraph\" style:display-name=\"List Paragraph\" style:family=\"paragraph\" style:parent-style-name=\"Standard\" style:class=\"list\"><style:paragraph-properties fo:margin-bottom=\"0.07cm\"/></style:style>"
            "<style:style style:name=\"Quotations\" style:family=\"paragraph\" style:parent-style-name=\"Standard\" style:class=\"html\"><style:paragraph-properties fo:margin-left=\"1cm\" fo:margin-right=\"1cm\"/><style:text-properties fo:font-style=\"italic\" fo:color=\"#555555\"/></style:style>"
            "</office:styles><office:automatic-styles><style:page-layout style:name=\"pm1\"><style:page-layout-properties fo:page-width=\"21cm\" fo:page-height=\"29.7cm\" fo:margin-top=\"2.5cm\" fo:margin-bottom=\"2.5cm\" fo:margin-left=\"3cm\" fo:margin-right=\"3cm\"/></style:page-layout></office:automatic-styles>"
            "<office:master-styles><style:master-page style:name=\"Standard\" style:page-layout-name=\"pm1\"/></office:master-styles></office:document-styles>";
        if (zw_pon(z, "styles.xml", (const uint8_t *)STY, sizeof STY - 1, 1)) mal = 1;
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
    gb_libera(&b);
    uint8_t *r = zw_cierra(z, nout);
    if (mal && r) { hj_free(r); r = 0; *nout = 0; }
    return r;
}
