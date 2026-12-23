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
    if (termina(r, ".html") || termina(r, ".htm")) return DCF_HTML;     /* SOMA_458_CONVIERTE */
    if (termina(r, ".tex")) return DCF_TEX;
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
static const char *nombre_fuente(int f) { return f == DCL_SANS ? "Liberation Sans" : f == DCL_SERIF ? "Liberation Serif" : f == DCL_MONO ? "Liberation Mono" : DCL_ES_X(f) ? fx_nombre(f - DCL_X0) : 0; }   /* SOMA_517_FUENTES */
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
static int g_en_indice;                                            /* SOMA_456_INDICE: se escribe una linea del indice */
static void docx_rpr(struct gb *b, const struct dc_atr *a)       /* SOMA_431_FORMATO: en el orden que pide el esquema */
{
    gb_s(b, "<w:rPr>");
    if (a->enl && !g_en_indice) gb_s(b, "<w:rStyle w:val=\"Hyperlink\"/>");   /* SOMA_456_INDICE: en el indice, sin (como Word) */             /* SOMA_455_VINCULOS: el estilo de los vinculos (azul y subrayado) */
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
/* SOMA_445_IMAGENES: una imagen en linea (w:drawing / wp:inline), con r:embed="rIdI<k>" en las relaciones de su parte */
static uint32_t g_docpr;
static const char *g_rid_img = "";                                 /* SOMA_459_NOTAS: el prefijo de las relaciones de las imagenes (las de cada nota) */
/* SOMA_934_COMENTARIOS: el comentario abierto en el cuerpo (numero + 1): sus marcas pueden ir de un parrafo a otro. En Word, el
 * tramo va entre <w:commentRangeStart w:id/> y <w:commentRangeEnd w:id/>, con una llamada (w:commentReference) detras; su texto,
 * en word/comments.xml (w:id = su numero en d->com) y, si esta resuelto, w15:done en word/commentsExtended.xml */
static uint32_t g_docx_com;
static void docx_com_cierra(struct gb *b)
{
    if (!g_docx_com) return;
    gb_s(b, "<w:commentRangeEnd w:id=\""); gb_n(b, g_docx_com - 1); gb_s(b, "\"/><w:r><w:rPr><w:rStyle w:val=\"CommentReference\"/></w:rPr><w:commentReference w:id=\"");
    gb_n(b, g_docx_com - 1); gb_s(b, "\"/></w:r>");
    g_docx_com = 0;
}
static uint32_t g_docx_nota, g_docx_ref;                           /* SOMA_459_NOTAS: la ultima nota escrita; 1 = la primera linea de una nota (lleva su numero) */
static const char *img_ext(int fmt) { return fmt == DCIM_PNG ? "png" : fmt == DCIM_GIF ? "gif" : "jpeg"; }
static void docx_img(struct gb *b, const struct dc_doc *d, int k, uint16_t f)
{
    const struct dc_img *m = &d->img[k]; uint32_t id = ++g_docpr;
    int64_t cx = (int64_t)m->ancho * 635, cy = (int64_t)m->alto * 635;
    gb_s(b, "<w:r>"); if (f) docx_rpr(b, dc_atr_de(d, f));
    gb_s(b, "<w:drawing><wp:inline distT=\"0\" distB=\"0\" distL=\"0\" distR=\"0\"><wp:extent cx=\""); gb_n(b, cx); gb_s(b, "\" cy=\""); gb_n(b, cy);
    gb_s(b, "\"/><wp:effectExtent l=\"0\" t=\"0\" r=\"0\" b=\"0\"/><wp:docPr id=\""); gb_n(b, id); gb_s(b, "\" name=\"Imagen "); gb_n(b, id);
    gb_s(b, "\"/><wp:cNvGraphicFramePr><a:graphicFrameLocks xmlns:a=\"http://schemas.openxmlformats.org/drawingml/2006/main\" noChangeAspect=\"1\"/></wp:cNvGraphicFramePr>"
            "<a:graphic xmlns:a=\"http://schemas.openxmlformats.org/drawingml/2006/main\"><a:graphicData uri=\"http://schemas.openxmlformats.org/drawingml/2006/picture\">"
            "<pic:pic xmlns:pic=\"http://schemas.openxmlformats.org/drawingml/2006/picture\"><pic:nvPicPr><pic:cNvPr id=\""); gb_n(b, id);
    gb_s(b, "\" name=\"imagen"); gb_n(b, k); gb_s(b, "."); gb_s(b, img_ext(m->fmt)); gb_s(b, "\"/><pic:cNvPicPr/></pic:nvPicPr><pic:blipFill><a:blip r:embed=\"rIdI"); gb_s(b, g_rid_img); gb_n(b, k);
    gb_s(b, "\"/><a:stretch><a:fillRect/></a:stretch></pic:blipFill><pic:spPr><a:xfrm><a:off x=\"0\" y=\"0\"/><a:ext cx=\""); gb_n(b, cx); gb_s(b, "\" cy=\""); gb_n(b, cy);
    gb_s(b, "\"/></a:xfrm><a:prstGeom prst=\"rect\"><a:avLst/></a:prstGeom></pic:spPr></pic:pic></a:graphicData></a:graphic></wp:inline></w:drawing></w:r>");
}
/* SOMA_1060_CAMBIOS: en Word, lo insertado va entre <w:ins> y lo borrado entre <w:del> (con w:delText), con autor y fecha; el fin de un parrafo, en la
 * letra de su marca (w:pPr / w:rPr). g_docx_cam: el numero de cada uno (w:id) */
static uint32_t g_docx_cam;
static void docx_cam(struct gb *b, const struct dc_doc *d, const char *que, uint16_t r, int suelta)
{
    const struct dc_rev *v = &d->rev[r - 1];
    gb_s(b, "<w:"); gb_s(b, que); gb_s(b, " w:id=\""); gb_n(b, 900000 + ++g_docx_cam); gb_s(b, "\" w:author=\""); gb_esc(b, v->autor[0] ? v->autor : "SOMA"); gb_s(b, "\"");
    if (v->fecha[0]) { gb_s(b, " w:date=\""); gb_esc(b, v->fecha); gb_s(b, "\""); }
    gb_s(b, suelta ? "/>" : ">");
}
static uint16_t rev_ok(const struct dc_doc *d, uint16_t r) { return r <= d->nrev ? r : 0; }
static int especial(const struct dc_par *p, uint32_t a) { return dc_campo(p, a) || dc_img_en(p, a) || dc_nota_en(p, a); }
/* SOMA_455_VINCULOS: un vinculo es <w:hyperlink r:id="rIdU<numero>"> (la relacion, externa) o w:anchor="marca" (#marca) alrededor
 * de sus tramos */
static void docx_enl_abre(struct gb *b, uint16_t e)
{
    const char *u = dc_url(e);
    if (u[0] == '#') { char nm[16]; dc_ancla_nombre(u, nm); gb_s(b, "<w:hyperlink w:anchor=\""); gb_s(b, nm); gb_s(b, "\" w:history=\"1\">"); }   /* SOMA_456_INDICE: la marca del titulo */
    else { gb_s(b, "<w:hyperlink r:id=\"rIdU"); gb_n(b, e); gb_s(b, "\" w:history=\"1\">"); }
}
static void docx_runs(struct gb *b, const struct dc_doc *d, const struct dc_par *p)
{
    uint16_t ve = 0; g_en_indice = DCE_ES_INDICE(p->estilo);
    for (uint32_t i = 0; i <= p->n; ) {
        uint16_t e = i < p->n ? dc_atr_de(d, p->f[i])->enl : 0;
        if (i < p->n) {                                                  /* SOMA_934_COMENTARIOS: empieza o acaba uno */
            uint32_t c = dc_atr_de(d, p->f[i])->com; if (c > d->ncom) c = 0;
            if (c != g_docx_com) { if (ve) { gb_s(b, "</w:hyperlink>"); ve = 0; } docx_com_cierra(b); if (c) { gb_s(b, "<w:commentRangeStart w:id=\""); gb_n(b, c - 1); gb_s(b, "\"/>"); g_docx_com = c; } }
        }
        if (e != ve) { if (ve) gb_s(b, "</w:hyperlink>"); if (e) docx_enl_abre(b, e); ve = e; }
        if (i == p->n) {                                                 /* SOMA_934: se cierra si el parrafo siguiente no sigue con el */
            const struct dc_par *sg = p + 1 < d->p + d->np ? p + 1 : 0;
            uint32_t c2 = sg && sg->n ? dc_atr_de(d, sg->f[0])->com : 0;
            if (g_docx_com && c2 != g_docx_com) docx_com_cierra(b);
            break;
        }
        uint16_t f = p->f[i];
        uint32_t j = i; while (j < p->n && p->f[j] == f) j++;
        uint16_t cin = rev_ok(d, dc_atr_de(d, f)->ins), cde = rev_ok(d, dc_atr_de(d, f)->del);   /* SOMA_1060_CAMBIOS */
        if (cin) docx_cam(b, d, "ins", cin, 0);
        if (cde) docx_cam(b, d, "del", cde, 0);
        /* el tramo [i, j) con el mismo formato; dentro, los tabuladores son <w:tab/> y los campos, un w:fldSimple aparte */
        for (uint32_t a = i; a < j; ) {
            int k = dc_campo(p, a);
            if (k && cde) { a += 3; continue; }                          /* (un campo borrado no se guarda) */
            if (k) {                                                     /* SOMA_440_PAGINA: numero de pagina o de paginas */
                gb_s(b, k == DCK_PAG ? "<w:fldSimple w:instr=\" PAGE \"><w:r>" : "<w:fldSimple w:instr=\" NUMPAGES \"><w:r>");
                if (f) docx_rpr(b, dc_atr_de(d, f));
                gb_s(b, "<w:t>1</w:t></w:r></w:fldSimple>"); a += 3; continue;
            }
            int im = dc_img_en(p, a);                                    /* SOMA_445_IMAGENES */
            if (im) { if ((uint32_t)im <= d->nimg) docx_img(b, d, im - 1, f); a += 3; continue; }
            if (dc_nota_en(p, a)) {                                      /* SOMA_459_NOTAS: la llamada (su numero es su id en footnotes.xml) */
                gb_s(b, "<w:r><w:rPr><w:rStyle w:val=\"FootnoteReference\"/></w:rPr><w:footnoteReference w:id=\""); gb_n(b, ++g_docx_nota); gb_s(b, "\"/></w:r>");
                a += 3; continue;
            }
            gb_s(b, "<w:r>");
            if (f) docx_rpr(b, dc_atr_de(d, f));
            while (a < j && !especial(p, a)) {
                if (p->t[a] == '\t') { gb_s(b, "<w:tab/>"); a++; continue; }
                uint32_t e = a; while (e < j && p->t[e] != '\t' && !especial(p, e)) e++;
                gb_s(b, cde ? "<w:delText xml:space=\"preserve\">" : "<w:t xml:space=\"preserve\">"); esc_n(b, p->t + a, e - a); gb_s(b, cde ? "</w:delText>" : "</w:t>");
                a = e;
            }
            gb_s(b, "</w:r>");
        }
        if (cde) gb_s(b, "</w:del>");
        if (cin) gb_s(b, "</w:ins>");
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
        const char *st = g_docx_ref && p->estilo == DCE_NORMAL ? "FootnoteText" : p->estilo == DCE_T1 ? "Heading1" : p->estilo == DCE_T2 ? "Heading2" : p->estilo == DCE_T3 ? "Heading3" : p->estilo == DCE_CITA ? "Quote" : (p->estilo == DCE_VINETA || p->estilo == DCE_NUMERADA) ? "ListParagraph"
                       : p->estilo == DCE_IND1 ? "TOC1" : p->estilo == DCE_IND2 ? "TOC2" : p->estilo == DCE_IND3 ? "TOC3" : 0;   /* SOMA_456_INDICE */
        const struct dc_pfmt *pf = &p->pf;
        uint16_t mi = rev_ok(d, p->mins), md = rev_ok(d, p->mdel);          /* SOMA_1060_CAMBIOS */
        if (st || jc(p->alin) || pf->pon || pf->marcas || pf->ntab || mi || md) {
            gb_s(b, "<w:pPr>");                                          /* en el orden del esquema */
            if (st) { gb_s(b, "<w:pStyle w:val=\""); gb_s(b, st); gb_s(b, "\"/>"); }
            if (pf->marcas & DCM_JUNTO) gb_s(b, "<w:keepNext/>");         /* SOMA_439_PARRAFO */
            if (pf->marcas & DCM_ENTERO) gb_s(b, "<w:keepLines/>");
            if (pf->marcas & DCM_SALTO) gb_s(b, "<w:pageBreakBefore/>");
            if (p->estilo == DCE_VINETA) gb_s(b, "<w:numPr><w:ilvl w:val=\"0\"/><w:numId w:val=\"1\"/></w:numPr>");
            if (p->estilo == DCE_NUMERADA) { gb_s(b, "<w:numPr><w:ilvl w:val=\"0\"/><w:numId w:val=\""); gb_n(b, *lista); gb_s(b, "\"/></w:numPr>"); }
            docx_ppr(b, pf);
            if (jc(p->alin)) { gb_s(b, "<w:jc w:val=\""); gb_s(b, jc(p->alin)); gb_s(b, "\"/>"); }
            if (mi || md) { gb_s(b, "<w:rPr>"); if (mi) docx_cam(b, d, "ins", mi, 1); if (md) docx_cam(b, d, "del", md, 1); gb_s(b, "</w:rPr>"); }
            gb_s(b, "</w:pPr>");
        }
        /* SOMA_456_INDICE: el indice, dentro de un campo TOC (Word lo puede actualizar); cada titulo, con su marca */
        int ind = DCE_ES_INDICE(p->estilo), ind_ini = ind && (i == 0 || !DCE_ES_INDICE(d->p[i - 1].estilo)), ind_fin = ind && (i + 1 >= d->np || !DCE_ES_INDICE(d->p[i + 1].estilo));
        if (ind_ini) gb_s(b, "<w:r><w:fldChar w:fldCharType=\"begin\"/></w:r><w:r><w:instrText xml:space=\"preserve\"> TOC \\o \"1-3\" \\h \\z \\u </w:instrText></w:r><w:r><w:fldChar w:fldCharType=\"separate\"/></w:r>");
        char an[420]; uint32_t la = DCE_ES_TITULO(p->estilo) ? dc_ancla(d, i, an, sizeof an) : 0;
        if (la) { char nm[16]; dc_ancla_nombre(an, nm); gb_s(b, "<w:bookmarkStart w:id=\""); gb_n(b, i + 1); gb_s(b, "\" w:name=\""); gb_s(b, nm); gb_s(b, "\"/>"); }
        if (g_docx_ref == 1) { gb_s(b, "<w:r><w:rPr><w:rStyle w:val=\"FootnoteReference\"/></w:rPr><w:footnoteRef/></w:r><w:r><w:t xml:space=\"preserve\"> </w:t></w:r>"); g_docx_ref = 2; }   /* SOMA_459_NOTAS */
        docx_runs(b, d, p);
        if (la) { gb_s(b, "<w:bookmarkEnd w:id=\""); gb_n(b, i + 1); gb_s(b, "\"/>"); }
        if (ind_fin) gb_s(b, "<w:r><w:fldChar w:fldCharType=\"end\"/></w:r>");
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
/* SOMA_445_IMAGENES: word/media/<pre>imagen<k>.<ext> y su relacion rIdI<k> */
static void media_nombre(char *o, const char *dir, const char *pre, uint32_t k, int fmt)
{
    uint32_t q = 0; while (*dir) o[q++] = *dir++; while (*pre) o[q++] = *pre++;
    const char *s = "imagen"; while (*s) o[q++] = *s++;
    char t[12]; int n = 0; do { t[n++] = (char)('0' + k % 10); k /= 10; } while (k); while (n) o[q++] = t[--n];
    o[q++] = '.'; s = img_ext(fmt); while (*s) o[q++] = *s++; o[q] = 0;
}
static int tiene_enl(const struct dc_doc *d) { for (uint32_t a = 0; a < d->nat; a++) if (d->at[a].enl) return 1; return 0; }
static void docx_rels_enl(struct gb *b, const struct dc_doc *d)    /* SOMA_455_VINCULOS: una relacion por direccion (sin repetir) */
{
    for (uint32_t a = 0; a < d->nat; a++) {
        uint16_t e = d->at[a].enl; if (!e || dc_url(e)[0] == '#') continue;
        int ya = 0; for (uint32_t z = 0; z < a; z++) if (d->at[z].enl == e) { ya = 1; break; }
        if (ya) continue;
        gb_s(b, "<Relationship Id=\"rIdU"); gb_n(b, e); gb_s(b, "\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/hyperlink\" Target=\"");
        gb_esc(b, dc_url(e)); gb_s(b, "\" TargetMode=\"External\"/>");
    }
}
static void docx_rels_img(struct gb *b, const struct dc_doc *d, const char *pre)
{
    for (uint32_t k = 0; k < d->nimg; k++) {
        char nom[64]; media_nombre(nom, "media/", pre, k, d->img[k].fmt);
        gb_s(b, "<Relationship Id=\"rIdI"); gb_s(b, g_rid_img); gb_n(b, k); gb_s(b, "\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/image\" Target=\""); gb_s(b, nom); gb_s(b, "\"/>");
    }
}
static int docx_media(struct zw *z, const struct dc_doc *d, const char *pre, uint32_t k)
{
    char nom[64]; media_nombre(nom, "word/media/", pre, k, d->img[k].fmt);
    return zw_pon(z, nom, d->img[k].dat->b, d->img[k].dat->n, 0) != 0;
}
/* SOMA_459_NOTAS: la nota n (1, 2...) del texto, por orden: su documento (0 si no hay) */
static const struct dc_doc *nota_n(const struct dc_doc *d, uint32_t n)
{
    uint32_t c = 0;
    for (uint32_t i = 0; i < d->np; i++) for (uint32_t q = 0; q + 3 <= d->p[i].n; q++) {
        int x = dc_nota_en(&d->p[i], q); if (!x) continue;
        q += 2; if (++c == n) return (uint32_t)x <= d->nnota ? d->nota[x - 1] : 0;
    }
    return 0;
}
static void nota_pre(char *o, uint32_t n) { char t[12]; int k = 0; uint32_t q = 0; o[q++] = 'n'; do { t[k++] = (char)('0' + n % 10); n /= 10; } while (n); while (k) o[q++] = t[--k]; o[q++] = '_'; o[q] = 0; }
uint8_t *dc_escribe_docx(const struct dc_doc *d, const char *titulo, uint32_t *nout)
{
    uint32_t nnotas = dc_notas_hay(d);                                  /* SOMA_459_NOTAS */
    int lcom[1]; uint32_t ncoms = dc_com_lista(d, lcom, 0);             /* SOMA_934_COMENTARIOS */
    *nout = 0;
    struct zw *z = zw_nuevo(); if (!z) return 0;
    int mal = 0; struct gb b; zero(&b, sizeof b);
    struct dc_pag g; dc_pag_de(d, &g);                                 /* SOMA_440_PAGINA */
    int sale[DCZ_N]; for (int k = 0; k < DCZ_N; k++) sale[k] = docx_zona_sale(d, &g, k);
#define XW "xmlns:w=\"http://schemas.openxmlformats.org/wordprocessingml/2006/main\" xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\" xmlns:wp=\"http://schemas.openxmlformats.org/drawingml/2006/wordprocessingDrawing\""
    g_docpr = 0; g_docx_cam = 0;                                       /* SOMA_445_IMAGENES */
    int fmts = 0; for (uint32_t k = 0; k < d->nimg; k++) fmts |= 1 << d->img[k].fmt;
    for (int k = 0; k < DCZ_N; k++) if (sale[k] && d->zona[k]) for (uint32_t q = 0; q < d->zona[k]->nimg; q++) fmts |= 1 << d->zona[k]->img[q].fmt;
    for (uint32_t k = 0; k < d->nnota; k++) if (d->nota[k]) for (uint32_t q = 0; q < d->nota[k]->nimg; q++) fmts |= 1 << d->nota[k]->img[q].fmt;   /* SOMA_459_NOTAS */
    gb_s(&b, "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n<Types xmlns=\"http://schemas.openxmlformats.org/package/2006/content-types\">"
        "<Default Extension=\"rels\" ContentType=\"application/vnd.openxmlformats-package.relationships+xml\"/><Default Extension=\"xml\" ContentType=\"application/xml\"/>");
    if (fmts & (1 << DCIM_PNG)) gb_s(&b, "<Default Extension=\"png\" ContentType=\"image/png\"/>");
    if (fmts & (1 << DCIM_JPEG)) gb_s(&b, "<Default Extension=\"jpeg\" ContentType=\"image/jpeg\"/>");
    if (fmts & (1 << DCIM_GIF)) gb_s(&b, "<Default Extension=\"gif\" ContentType=\"image/gif\"/>");
    gb_s(&b, "<Override PartName=\"/word/document.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml\"/>"
        "<Override PartName=\"/word/styles.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.wordprocessingml.styles+xml\"/>"
        "<Override PartName=\"/word/numbering.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.wordprocessingml.numbering+xml\"/>");
    if (d->marcar) gb_s(&b, "<Override PartName=\"/word/settings.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.wordprocessingml.settings+xml\"/>");   /* SOMA_1060_CAMBIOS */
    if (nnotas) gb_s(&b, "<Override PartName=\"/word/footnotes.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.wordprocessingml.footnotes+xml\"/>");   /* SOMA_459_NOTAS */
    if (ncoms) gb_s(&b, "<Override PartName=\"/word/comments.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.wordprocessingml.comments+xml\"/>"
                        "<Override PartName=\"/word/commentsExtended.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.wordprocessingml.commentsExtended+xml\"/>");   /* SOMA_934_COMENTARIOS */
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
        "<w:style w:type=\"paragraph\" w:styleId=\"TOC1\"><w:name w:val=\"toc 1\"/><w:basedOn w:val=\"Normal\"/><w:next w:val=\"Normal\"/><w:uiPriority w:val=\"39\"/><w:unhideWhenUsed/><w:pPr><w:spacing w:after=\"60\"/></w:pPr></w:style>"   /* SOMA_456_INDICE */
        "<w:style w:type=\"paragraph\" w:styleId=\"TOC2\"><w:name w:val=\"toc 2\"/><w:basedOn w:val=\"Normal\"/><w:next w:val=\"Normal\"/><w:uiPriority w:val=\"39\"/><w:unhideWhenUsed/><w:pPr><w:spacing w:after=\"40\"/><w:ind w:left=\"240\"/></w:pPr></w:style>"
        "<w:style w:type=\"paragraph\" w:styleId=\"TOC3\"><w:name w:val=\"toc 3\"/><w:basedOn w:val=\"Normal\"/><w:next w:val=\"Normal\"/><w:uiPriority w:val=\"39\"/><w:unhideWhenUsed/><w:pPr><w:spacing w:after=\"40\"/><w:ind w:left=\"480\"/></w:pPr></w:style>"
        "<w:style w:type=\"character\" w:styleId=\"Hyperlink\"><w:name w:val=\"Hyperlink\"/><w:uiPriority w:val=\"99\"/><w:unhideWhenUsed/><w:rPr><w:color w:val=\"0563C1\"/><w:u w:val=\"single\"/></w:rPr></w:style>"   /* SOMA_455_VINCULOS */
        "<w:style w:type=\"paragraph\" w:styleId=\"FootnoteText\"><w:name w:val=\"footnote text\"/><w:basedOn w:val=\"Normal\"/><w:uiPriority w:val=\"99\"/><w:unhideWhenUsed/><w:pPr><w:spacing w:after=\"0\" w:line=\"240\" w:lineRule=\"auto\"/></w:pPr><w:rPr><w:sz w:val=\"18\"/></w:rPr></w:style>"   /* SOMA_459_NOTAS */
        "<w:style w:type=\"character\" w:styleId=\"FootnoteReference\"><w:name w:val=\"footnote reference\"/><w:uiPriority w:val=\"99\"/><w:unhideWhenUsed/><w:rPr><w:vertAlign w:val=\"superscript\"/></w:rPr></w:style>"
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
        docx_rels_img(&b, d, "");
        docx_rels_enl(&b, d);                                            /* SOMA_455_VINCULOS */
        if (d->marcar) gb_s(&b, "<Relationship Id=\"rIdS\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/settings\" Target=\"settings.xml\"/>");   /* SOMA_1060_CAMBIOS */
        if (nnotas) gb_s(&b, "<Relationship Id=\"rIdF\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/footnotes\" Target=\"footnotes.xml\"/>");   /* SOMA_459_NOTAS */
        if (ncoms) gb_s(&b, "<Relationship Id=\"rIdC\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/comments\" Target=\"comments.xml\"/>"
                            "<Relationship Id=\"rIdCE\" Type=\"http://schemas.microsoft.com/office/2011/relationships/commentsExtended\" Target=\"commentsExtended.xml\"/>");   /* SOMA_934 */
        gb_s(&b, "</Relationships>");
        if (pon(z, "word/_rels/document.xml.rels", &b)) mal = 1;
    }
    for (uint32_t k = 0; k < d->nimg && !mal; k++) if (docx_media(z, d, "", k)) mal = 1;   /* SOMA_445_IMAGENES: sus bytes, tal cual */
    for (int k = 0; k < DCZ_N && !mal; k++) {                           /* y las de los encabezados y pies, con sus relaciones */
        if (!sale[k] || !d->zona[k] || (!d->zona[k]->nimg && !tiene_enl(d->zona[k]))) continue;   /* SOMA_455_VINCULOS: tambien por sus vinculos */
        char pre[4] = { 'z', (char)('0' + k), '_', 0 }, nom[48];
        gb_s(&b, "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">");
        docx_rels_img(&b, d->zona[k], pre); docx_rels_enl(&b, d->zona[k]); gb_s(&b, "</Relationships>");
        uint32_t q = 0; const char *r = "word/_rels/"; while (*r) nom[q++] = *r++; r = ZONA_DOCX[k] + 5; while (*r) nom[q++] = *r++; r = ".rels"; while (*r) nom[q++] = *r++; nom[q] = 0;
        if (pon(z, nom, &b)) mal = 1;
        for (uint32_t m = 0; m < d->zona[k]->nimg && !mal; m++) if (docx_media(z, d->zona[k], pre, m)) mal = 1;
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
    for (uint32_t k = 1; k <= nnotas; k++) { const struct dc_doc *x = nota_n(d, k); if (x) listas += docx_listas(x); }   /* SOMA_459_NOTAS */
    if (!mal) {
        gb_s(&b, "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n<w:numbering xmlns:w=\"http://schemas.openxmlformats.org/wordprocessingml/2006/main\">"
            "<w:abstractNum w:abstractNumId=\"0\"><w:multiLevelType w:val=\"singleLevel\"/><w:lvl w:ilvl=\"0\"><w:start w:val=\"1\"/><w:numFmt w:val=\"bullet\"/><w:lvlText w:val=\"\342\200\242\"/><w:lvlJc w:val=\"left\"/><w:pPr><w:ind w:left=\"720\" w:hanging=\"360\"/></w:pPr></w:lvl></w:abstractNum>"
            "<w:abstractNum w:abstractNumId=\"1\"><w:multiLevelType w:val=\"singleLevel\"/><w:lvl w:ilvl=\"0\"><w:start w:val=\"1\"/><w:numFmt w:val=\"decimal\"/><w:lvlText w:val=\"%1.\"/><w:lvlJc w:val=\"left\"/><w:pPr><w:ind w:left=\"720\" w:hanging=\"360\"/></w:pPr></w:lvl></w:abstractNum>"
            "<w:num w:numId=\"1\"><w:abstractNumId w:val=\"0\"/></w:num>");
        for (uint32_t k = 0; k < listas; k++) { gb_s(&b, "<w:num w:numId=\""); gb_n(&b, (int64_t)k + 2); gb_s(&b, "\"><w:abstractNumId w:val=\"1\"/><w:lvlOverride w:ilvl=\"0\"><w:startOverride w:val=\"1\"/></w:lvlOverride></w:num>"); }
        gb_s(&b, "</w:numbering>");
        if (pon(z, "word/numbering.xml", &b)) mal = 1;
        if (!mal && d->marcar) {                                         /* SOMA_1060_CAMBIOS: Word tambien sigue marcando */
            gb_s(&b, "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n<w:settings xmlns:w=\"http://schemas.openxmlformats.org/wordprocessingml/2006/main\"><w:trackRevisions/></w:settings>");
            if (pon(z, "word/settings.xml", &b)) mal = 1;
        }
    }
    uint32_t lista = 1;
    if (!mal) {
        gb_s(&b, "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n<w:document " XW "><w:body>");
        g_docx_nota = 0;                                                   /* SOMA_459_NOTAS */
        g_docx_com = 0;                                                    /* SOMA_934_COMENTARIOS */
        docx_parrafos(&b, d, &lista);
        docx_com_cierra(&b);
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
    if (!mal && nnotas) {                                               /* SOMA_459_NOTAS: word/footnotes.xml (los separadores, -1 y 0; las notas, 1..n) */
        gb_s(&b, "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n<w:footnotes " XW ">"
            "<w:footnote w:type=\"separator\" w:id=\"-1\"><w:p><w:pPr><w:spacing w:after=\"0\" w:line=\"240\" w:lineRule=\"auto\"/></w:pPr><w:r><w:separator/></w:r></w:p></w:footnote>"
            "<w:footnote w:type=\"continuationSeparator\" w:id=\"0\"><w:p><w:pPr><w:spacing w:after=\"0\" w:line=\"240\" w:lineRule=\"auto\"/></w:pPr><w:r><w:continuationSeparator/></w:r></w:p></w:footnote>");
        for (uint32_t k = 1; k <= nnotas && !b.err; k++) {
            const struct dc_doc *x = nota_n(d, k); char pre[16]; nota_pre(pre, k);
            gb_s(&b, "<w:footnote w:id=\""); gb_n(&b, k); gb_s(&b, "\">");
            g_docx_ref = 1; g_rid_img = pre;
            if (x) for (uint32_t i = 0; i < x->np && !b.err; i++) docx_par(&b, x, i, &lista);
            else gb_s(&b, "<w:p><w:pPr><w:pStyle w:val=\"FootnoteText\"/></w:pPr><w:r><w:rPr><w:rStyle w:val=\"FootnoteReference\"/></w:rPr><w:footnoteRef/></w:r></w:p>");
            g_docx_ref = 0; g_rid_img = "";
            gb_s(&b, "</w:footnote>");
        }
        gb_s(&b, "</w:footnotes>");
        if (pon(z, "word/footnotes.xml", &b)) mal = 1;
        int con_rels = 0;
        for (uint32_t k = 1; k <= nnotas; k++) { const struct dc_doc *x = nota_n(d, k); if (x && (x->nimg || tiene_enl(x))) con_rels = 1; }
        if (!mal && con_rels) {                                         /* sus imagenes (n<k>_imagen<i>) y sus vinculos, sin repetir */
            gb_s(&b, "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">");
            uint8_t *visto = (uint8_t *)hj_alloc(DC_URL_N / 8 + 1); if (visto) zero(visto, DC_URL_N / 8 + 1);
            for (uint32_t k = 1; k <= nnotas && visto; k++) {
                const struct dc_doc *x = nota_n(d, k); if (!x) continue;
                char pre[16]; nota_pre(pre, k); g_rid_img = pre; docx_rels_img(&b, x, pre); g_rid_img = "";
                for (uint32_t a = 0; a < x->nat; a++) {
                    uint16_t e = x->at[a].enl; if (!e || e > DC_URL_N || dc_url(e)[0] == '#' || (visto[e / 8] & (1u << (e % 8)))) continue;
                    visto[e / 8] |= (uint8_t)(1u << (e % 8));
                    gb_s(&b, "<Relationship Id=\"rIdU"); gb_n(&b, e); gb_s(&b, "\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/hyperlink\" Target=\""); gb_esc(&b, dc_url(e)); gb_s(&b, "\" TargetMode=\"External\"/>");
                }
            }
            if (visto) hj_free(visto); else mal = 1;
            gb_s(&b, "</Relationships>");
            if (pon(z, "word/_rels/footnotes.xml.rels", &b)) mal = 1;
        }
        for (uint32_t k = 1; k <= nnotas && !mal; k++) { const struct dc_doc *x = nota_n(d, k); char pre[16]; nota_pre(pre, k); for (uint32_t m = 0; x && m < x->nimg && !mal; m++) if (docx_media(z, x, pre, m)) mal = 1; }
    }
    if (!mal && ncoms) {                                                /* SOMA_934_COMENTARIOS: word/comments.xml y commentsExtended.xml */
        int *lista_c = (int *)hj_alloc(ncoms * (uint32_t)sizeof(int)); if (!lista_c) mal = 1;
        if (!mal) {
            dc_com_lista(d, lista_c, ncoms);
            gb_s(&b, "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n<w:comments xmlns:w=\"http://schemas.openxmlformats.org/wordprocessingml/2006/main\" xmlns:w14=\"http://schemas.microsoft.com/office/word/2010/wordml\">");
            for (uint32_t z_ = 0; z_ < ncoms && !b.err; z_++) {
                const struct dc_com *c = &d->com[lista_c[z_]];
                gb_s(&b, "<w:comment w:id=\""); gb_n(&b, lista_c[z_]); gb_s(&b, "\" w:author=\""); gb_esc(&b, c->autor[0] ? c->autor : "SOMA"); gb_s(&b, "\"");
                if (c->fecha[0]) { gb_s(&b, " w:date=\""); gb_esc(&b, c->fecha); gb_s(&b, "\""); }
                gb_s(&b, ">");
                uint32_t a = 0, linea = 0;
                do {                                                        /* una linea, un parrafo; el ultimo lleva el w14:paraId */
                    uint32_t e = a; while (e < c->n && c->t[e] != '\n') e++;
                    if (e >= c->n) { gb_s(&b, "<w:p w14:paraId=\""); char h[9]; uint32_t v = 0x10000000u + (uint32_t)lista_c[z_]; for (int q = 7; q >= 0; q--) { h[q] = "0123456789ABCDEF"[v & 15]; v >>= 4; } h[8] = 0; gb_s(&b, h); gb_s(&b, "\">"); }
                    else gb_s(&b, "<w:p>");
                    gb_s(&b, "<w:pPr><w:pStyle w:val=\"CommentText\"/></w:pPr>");
                    if (!linea) gb_s(&b, "<w:r><w:rPr><w:rStyle w:val=\"CommentReference\"/></w:rPr><w:annotationRef/></w:r>");
                    if (e > a) { gb_s(&b, "<w:r><w:t xml:space=\"preserve\">"); esc_n(&b, c->t + a, e - a); gb_s(&b, "</w:t></w:r>"); }
                    gb_s(&b, "</w:p>");
                    a = e + 1; linea++;
                } while (a <= c->n && !b.err);
                gb_s(&b, "</w:comment>");
            }
            gb_s(&b, "</w:comments>");
            if (pon(z, "word/comments.xml", &b)) mal = 1;
        }
        if (!mal) {
            gb_s(&b, "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n<w15:commentsEx xmlns:w15=\"http://schemas.microsoft.com/office/word/2012/wordml\">");
            for (uint32_t z_ = 0; z_ < ncoms; z_++) {
                char h[9]; uint32_t v = 0x10000000u + (uint32_t)lista_c[z_]; for (int q = 7; q >= 0; q--) { h[q] = "0123456789ABCDEF"[v & 15]; v >>= 4; } h[8] = 0;
                gb_s(&b, "<w15:commentEx w15:paraId=\""); gb_s(&b, h); gb_s(&b, d->com[lista_c[z_]].hecho ? "\" w15:done=\"1\"/>" : "\" w15:done=\"0\"/>");
            }
            gb_s(&b, "</w15:commentsEx>");
            if (pon(z, "word/commentsExtended.xml", &b)) mal = 1;
        }
        if (lista_c) hj_free(lista_c);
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
static int g_odt_nota;                                              /* SOMA_459_NOTAS: se escriben los estilos de una nota */
static struct odt_q *g_odt_qn; static uint32_t g_odt_n, g_odt_nn;  /* los de cada nota (por orden), la ultima escrita y cuantas */
static void pre_nota(char *pn, uint32_t k) { uint32_t z = 0; char t2[12]; int m = 0; pn[z++] = 'N'; do { t2[m++] = (char)('0' + k % 10); k /= 10; } while (k); while (m) pn[z++] = t2[--m]; pn[z++] = '_'; pn[z] = 0; }
static void odt_cuerpo(struct gb *b, const struct dc_doc *d, const char *pre, const struct odt_q *q, int pm);
/* SOMA_935_ODT_COMENTARIOS: un comentario en ODT es <office:annotation office:name> (con dc:creator, dc:date y sus text:p) donde
 * empieza el tramo y <office:annotation-end office:name/> donde acaba; resuelto, loext:resolved="true" (LibreOffice). g_odt_com: el
 * abierto (numero + 1), que puede seguir en el parrafo siguiente */
static uint32_t g_odt_com;
static void odt_com_nombre(struct gb *b, uint32_t k) { gb_s(b, "__Annotation__"); gb_n(b, k); }
static void odt_com_abre(struct gb *b, const struct dc_doc *d, uint32_t c)
{
    const struct dc_com *m = &d->com[c - 1];
    gb_s(b, "<office:annotation office:name=\""); odt_com_nombre(b, c - 1); gb_s(b, m->hecho ? "\" loext:resolved=\"true\">" : "\">");
    gb_s(b, "<dc:creator>"); gb_esc(b, m->autor[0] ? m->autor : "SOMA"); gb_s(b, "</dc:creator>");
    if (m->fecha[0]) { char f[24]; uint32_t k = 0; while (m->fecha[k] && m->fecha[k] != 'Z' && k < sizeof f - 1) { f[k] = m->fecha[k]; k++; } f[k] = 0; gb_s(b, "<dc:date>"); gb_esc(b, f); gb_s(b, "</dc:date>"); }
    uint32_t a = 0;
    do { uint32_t e = a; while (e < m->n && m->t[e] != '\n') e++; gb_s(b, "<text:p>"); esc_n(b, m->t + a, e - a); gb_s(b, "</text:p>"); a = e + 1; } while (a <= m->n && !b->err);
    gb_s(b, "</office:annotation>");
    g_odt_com = c;
}
static void odt_com_cierra(struct gb *b) { if (!g_odt_com) return; gb_s(b, "<office:annotation-end office:name=\""); odt_com_nombre(b, g_odt_com - 1); gb_s(b, "\"/>"); g_odt_com = 0; }
/* SOMA_1060_CAMBIOS: en ODT cada cambio es una region (text:changed-region, con quien y cuando) en text:tracked-changes, delante del cuerpo. Lo
 * insertado sigue en su sitio, entre text:change-start y text:change-end; lo borrado se lleva a su region y en su sitio queda un text:change.
 * Un fin de parrafo borrado: los dos parrafos, juntos en el cuerpo, y en la region dos vacios (el segundo, con su estilo) */
static struct gb g_odt_reg; static uint32_t g_odt_nreg;
static void gb_mas(struct gb *b, const struct gb *x) { if (x->err) b->err = 1; else if (x->n) gb_s(b, x->p); }
static void odt_info(const struct dc_doc *d, uint16_t r, const char *que)
{
    struct gb *b = &g_odt_reg; const struct dc_rev *v = &d->rev[r - 1];
    gb_s(b, "<text:"); gb_s(b, que); gb_s(b, "><office:change-info><dc:creator>"); gb_esc(b, v->autor[0] ? v->autor : "SOMA"); gb_s(b, "</dc:creator>");
    { char f[24]; uint32_t k = 0; while (v->fecha[k] && v->fecha[k] != 'Z' && k < sizeof f - 1) { f[k] = v->fecha[k]; k++; } f[k] = 0; if (k) { gb_s(b, "<dc:date>"); gb_esc(b, f); gb_s(b, "</dc:date>"); } }
    gb_s(b, "</office:change-info>");
}
static uint32_t odt_region(const struct dc_doc *d, uint16_t r, const char *que)
{
    struct gb *b = &g_odt_reg; uint32_t n = ++g_odt_nreg;
    gb_s(b, "<text:changed-region xml:id=\"ct"); gb_n(b, n); gb_s(b, "\" text:id=\"ct"); gb_n(b, n); gb_s(b, "\">"); odt_info(d, r, que); return n;
}
/* ins: lo borrado lo habia insertado antes otro (como lo escribe LibreOffice: un text:insertion detras del text:deletion) */
static void odt_region_borrado(const struct dc_doc *d, uint16_t ins) { gb_s(&g_odt_reg, "</text:deletion>"); if (ins) { odt_info(d, ins, "insertion"); gb_s(&g_odt_reg, "</text:insertion>"); } gb_s(&g_odt_reg, "</text:changed-region>"); }
static void odt_region_fin(const char *que) { gb_s(&g_odt_reg, "</text:"); gb_s(&g_odt_reg, que); gb_s(&g_odt_reg, "></text:changed-region>"); }
static void odt_marca(struct gb *b, const char *que, uint32_t n) { gb_s(b, "<text:"); gb_s(b, que); gb_s(b, " text:change-id=\"ct"); gb_n(b, n); gb_s(b, "\"/>"); }
static uint32_t g_odt_ini;                                          /* el fin de parrafo insertado que se cierra al empezar el siguiente */
static int odt_lista(const struct dc_par *p) { return p->estilo == DCE_VINETA || p->estilo == DCE_NUMERADA; }
static int odt_unido(const struct dc_doc *d, const struct dc_par *p)   /* su fin esta borrado y se puede escribir unido al siguiente */
{
    if (p < d->p || p + 1 >= d->p + d->np || !p->mdel || p->mdel > d->nrev || odt_lista(p) || odt_lista(p + 1)) return 0;
    return p->tabla == p[1].tabla && (!p->tabla || (p->fila == p[1].fila && p->col == p[1].col));
}
static void odt_par_estilo(struct gb *b, const struct dc_par *p, uint32_t q, const char *pre)
{
    gb_s(b, " text:style-name=\""); gb_s(b, pre); if (q) { gb_s(b, "Q"); gb_n(b, q); } else { gb_s(b, "P"); gb_n(b, p->estilo); gb_n(b, p->alin); } gb_s(b, "\"");
}
static void odt_par(struct gb *b, const struct dc_doc *d, const struct dc_par *p, uint32_t q, const char *pre, int pm, const struct odt_q *qs)
{
    int cuerpo = d->nrev && p >= d->p && p < d->p + d->np, sigue = cuerpo && p > d->p && odt_unido(d, p - 1), une = cuerpo && odt_unido(d, p);
    int h = p->estilo == DCE_T1 ? 1 : p->estilo == DCE_T2 ? 2 : p->estilo == DCE_T3 ? 3 : 0;
    if (sigue) { }                                                     /* SOMA_1060: sigue en el mismo text:p */
    else if (h) { gb_s(b, "<text:h text:outline-level=\""); gb_n(b, h); gb_s(b, "\""); } else gb_s(b, "<text:p");
    if (sigue) { }
    else if (pm) gb_s(b, " text:style-name=\"PM\">");
    else if (q) { gb_s(b, " text:style-name=\""); gb_s(b, pre); gb_s(b, "Q"); gb_n(b, q); gb_s(b, "\">"); }
    else { gb_s(b, " text:style-name=\""); gb_s(b, pre); gb_s(b, "P"); gb_n(b, p->estilo); gb_n(b, p->alin); gb_s(b, "\">"); }
    if (h && p >= d->p && p < d->p + d->np) {                         /* SOMA_456_INDICE: la marca del titulo (para el indice) */
        char an[420]; if (dc_ancla(d, (uint32_t)(p - d->p), an, sizeof an)) { char nm[16]; dc_ancla_nombre(an, nm); gb_s(b, "<text:bookmark text:name=\""); gb_s(b, nm); gb_s(b, "\"/>"); }
    }
    if (g_odt_ini && cuerpo) { odt_marca(b, "change-end", g_odt_ini); g_odt_ini = 0; }   /* SOMA_1060_CAMBIOS */
    int esp = 1; uint16_t ve = 0; struct gb *b0 = b;
    for (uint32_t i = 0; i <= p->n; ) {
        uint16_t e = i < p->n ? dc_atr_de(d, p->f[i])->enl : 0;    /* SOMA_455_VINCULOS: <text:a> alrededor de sus tramos */
        if (d->ncom && i < p->n) {                                       /* SOMA_935_ODT_COMENTARIOS: empieza o acaba uno */
            uint32_t c = dc_atr_de(d, p->f[i])->com; if (c > d->ncom) c = 0;
            if (c != g_odt_com) { if (ve) { gb_s(b, "</text:a>"); ve = 0; } odt_com_cierra(b); if (c) odt_com_abre(b, d, c); }
        }
        if (d->ncom && i == p->n && g_odt_com) {                         /* se cierra si el parrafo siguiente no sigue con el */
            const struct dc_par *sg = p + 1 < d->p + d->np ? p + 1 : 0;
            if (!(sg && sg->n && dc_atr_de(d, sg->f[0])->com == g_odt_com)) { if (ve) { gb_s(b, "</text:a>"); ve = 0; } odt_com_cierra(b); }
        }
        if (e != ve) {
            if (ve) gb_s(b, "</text:a>");
            if (e && dc_url(e)[0] == '#') { char nm[16]; dc_ancla_nombre(dc_url(e), nm); gb_s(b, "<text:a xlink:type=\"simple\" xlink:href=\"#"); gb_s(b, nm); gb_s(b, "\" text:style-name=\"Index_20_Link\">"); }   /* SOMA_456_INDICE */
            else if (e) { gb_s(b, "<text:a xlink:type=\"simple\" xlink:href=\""); gb_esc(b, dc_url(e)); gb_s(b, "\" text:style-name=\"Internet_20_link\" text:visited-style-name=\"Visited_20_Internet_20_Link\">"); }
            ve = e;
        }
        if (i == p->n) break;
        uint16_t f = p->f[i]; uint32_t j = i; while (j < p->n && p->f[j] == f) j++;
        if (f >= DC_ATR_FIJOS + d->nat) f = 0;
        uint16_t cin = cuerpo ? rev_ok(d, dc_atr_de(d, f)->ins) : 0, cde = cuerpo ? rev_ok(d, dc_atr_de(d, f)->del) : 0; uint32_t ni = 0; int esp0 = esp;   /* SOMA_1060_CAMBIOS */
        if (cin && !cde) { ni = odt_region(d, cin, "insertion"); odt_region_fin("insertion"); odt_marca(b, "change-start", ni); }
        if (cde) { uint32_t nd = odt_region(d, cde, "deletion"); odt_marca(b, "change", nd); b = &g_odt_reg; gb_s(b, "<text:p>"); esp = 1; }
        if (f) { gb_s(b, "<text:span text:style-name=\""); gb_s(b, pre); gb_s(b, "T"); gb_n(b, f); gb_s(b, "\">"); }
        for (uint32_t a = i; a < j; ) {                                  /* SOMA_445_IMAGENES: las imagenes, como marcos en linea */
            uint32_t e = a; while (e < j && !dc_img_en(p, e) && !dc_nota_en(p, e)) e++;
            if (e > a) odt_texto(b, p->t + a, e - a, &esp);
            if (e >= j) break;
            int nk = dc_nota_en(p, e);
            if (nk) {                                                    /* SOMA_459_NOTAS: text:note, con su texto dentro */
                if ((uint32_t)nk <= d->nnota && d->nota[nk - 1] && g_odt_n < g_odt_nn) {
                    uint32_t n = ++g_odt_n; char pn[16]; pre_nota(pn, n);
                    gb_s(b, "<text:note text:id=\"ftn"); gb_n(b, n); gb_s(b, "\" text:note-class=\"footnote\"><text:note-citation>"); gb_n(b, n); gb_s(b, "</text:note-citation><text:note-body>");
                    odt_cuerpo(b, d->nota[nk - 1], pn, &g_odt_qn[n - 1], 0);
                    gb_s(b, "</text:note-body></text:note>");
                }
                esp = 0; a = e + 3; continue;
            }
            int k = dc_img_en(p, e) - 1;
            if ((uint32_t)k < d->nimg) {
                char nom[64]; media_nombre(nom, "Pictures/", pre, (uint32_t)k, d->img[k].fmt);
                gb_s(b, "<draw:frame draw:name=\""); gb_s(b, pre); gb_s(b, "Imagen"); gb_n(b, ++g_docpr); gb_s(b, "\" text:anchor-type=\"as-char\" svg:width=\"");
                cm_odt(b, d->img[k].ancho); gb_s(b, "\" svg:height=\""); cm_odt(b, d->img[k].alto);
                gb_s(b, "\" draw:z-index=\"0\"><draw:image xlink:href=\""); gb_s(b, nom); gb_s(b, "\" xlink:type=\"simple\" xlink:show=\"embed\" xlink:actuate=\"onLoad\"/></draw:frame>");
                esp = 0;
            }
            a = e + 3;
        }
        if (f) gb_s(b, "</text:span>");
        if (cde) { gb_s(b, "</text:p>"); odt_region_borrado(d, cin); b = b0; esp = esp0; }
        if (cin && !cde) odt_marca(b, "change-end", ni);
        i = j;
    }
    if (cuerpo && !une && rev_ok(d, p->mins) && p + 1 < d->p + d->np) { g_odt_ini = odt_region(d, p->mins, "insertion"); odt_region_fin("insertion"); odt_marca(b, "change-start", g_odt_ini); }   /* SOMA_1060: su fin, insertado */
    if (une) {                                                          /* o borrado: en el cuerpo sigue el siguiente */
        uint32_t nd = odt_region(d, p->mdel, "deletion"); odt_marca(b, "change", nd);
        gb_s(&g_odt_reg, "<text:p"); odt_par_estilo(&g_odt_reg, p, q, pre); gb_s(&g_odt_reg, "/>");
        const struct dc_par *g = p + 1; int hg = DCE_ES_TITULO(g->estilo) ? g->estilo - DCE_T1 + 1 : 0;
        if (hg) { gb_s(&g_odt_reg, "<text:h text:outline-level=\""); gb_n(&g_odt_reg, hg); gb_s(&g_odt_reg, "\""); } else gb_s(&g_odt_reg, "<text:p");
        odt_par_estilo(&g_odt_reg, g, qs->id[g - d->p], pre); gb_s(&g_odt_reg, "/>"); odt_region_borrado(d, rev_ok(d, p->mins));
        return;
    }
    { const struct dc_par *a = p; while (cuerpo && a > d->p && odt_unido(d, a - 1)) a--; h = DCE_ES_TITULO(a->estilo); }   /* se cierra lo que abrio el primero */
    gb_s(b, h ? "</text:h>" : "</text:p>");
}
static const char *odt_padre(int e) { return g_odt_nota && e == DCE_NORMAL ? "Footnote" : e == DCE_T1 ? "Heading_20_1" : e == DCE_T2 ? "Heading_20_2" : e == DCE_T3 ? "Heading_20_3" : e == DCE_CITA ? "Quotations" : e == DCE_VINETA || e == DCE_NUMERADA ? "List_20_Paragraph"
                                            : e == DCE_IND1 ? "Contents_20_1" : e == DCE_IND2 ? "Contents_20_2" : e == DCE_IND3 ? "Contents_20_3" : "Standard"; }   /* SOMA_456_INDICE */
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
            while (i <= z && d->p[i].estilo == e) { gb_s(b, "<text:list-item>"); odt_par(b, d, &d->p[i], q->id[i], pre, pm && i == 0, q); gb_s(b, "</text:list-item>"); i++; }
            gb_s(b, "</text:list>");
            continue;
        }
        odt_par(b, d, p, q->id[i], pre, pm && i == 0, q); i++;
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
    g_docpr = 0; g_docx_cam = 0;                                       /* SOMA_445_IMAGENES */
    static const char MIME[] = "application/vnd.oasis.opendocument.text";
    int mal = zw_pon(z, "mimetype", (const uint8_t *)MIME, sizeof MIME - 1, 0) != 0;     /* el primero y sin comprimir */
    struct gb b; zero(&b, sizeof b); struct odt_q q; zero(&q, sizeof q);
    struct odt_q qz[DCZ_N]; zero(qz, sizeof qz);
    struct dc_pag g; dc_pag_de(d, &g);                                 /* SOMA_440_PAGINA */
    int hay[DCZ_N]; for (int k = 0; k < DCZ_N; k++) hay[k] = !dc_zona_vacia(d->zona[k]) && ((g.marcas & DCG_PRIMERA) || k < DCZ_CAB1);
    int primera = (g.marcas & DCG_PRIMERA) != 0, pm = primera || g.inicio != 1;
/* SOMA_517_FUENTES: las familias anadidas (fuentes_lista.h; Liberation Serif ya esta) */
#define FUENTES_ODT_X "<style:font-face style:name=\"Roboto\" svg:font-family=\"&apos;Roboto&apos;\" style:font-family-generic=\"swiss\" style:font-pitch=\"variable\"/>" \
    "<style:font-face style:name=\"Open Sans\" svg:font-family=\"&apos;Open Sans&apos;\" style:font-family-generic=\"swiss\" style:font-pitch=\"variable\"/>" \
    "<style:font-face style:name=\"Fira Sans\" svg:font-family=\"&apos;Fira Sans&apos;\" style:font-family-generic=\"swiss\" style:font-pitch=\"variable\"/>" \
    "<style:font-face style:name=\"Montserrat\" svg:font-family=\"&apos;Montserrat&apos;\" style:font-family-generic=\"swiss\" style:font-pitch=\"variable\"/>" \
    "<style:font-face style:name=\"DM Sans\" svg:font-family=\"&apos;DM Sans&apos;\" style:font-family-generic=\"swiss\" style:font-pitch=\"variable\"/>" \
    "<style:font-face style:name=\"Comic Relief\" svg:font-family=\"&apos;Comic Relief&apos;\" style:font-family-generic=\"script\" style:font-pitch=\"variable\"/>" \
    "<style:font-face style:name=\"Anton\" svg:font-family=\"&apos;Anton&apos;\" style:font-family-generic=\"decorative\" style:font-pitch=\"variable\"/>" \
    "<style:font-face style:name=\"Archivo Black\" svg:font-family=\"&apos;Archivo Black&apos;\" style:font-family-generic=\"decorative\" style:font-pitch=\"variable\"/>" \
    "<style:font-face style:name=\"DejaVu Serif\" svg:font-family=\"&apos;DejaVu Serif&apos;\" style:font-family-generic=\"roman\" style:font-pitch=\"variable\"/>" \
    "<style:font-face style:name=\"Caladea\" svg:font-family=\"&apos;Caladea&apos;\" style:font-family-generic=\"roman\" style:font-pitch=\"variable\"/>" \
    "<style:font-face style:name=\"Crimson Text\" svg:font-family=\"&apos;Crimson Text&apos;\" style:font-family-generic=\"roman\" style:font-pitch=\"variable\"/>" \
    "<style:font-face style:name=\"Gelasio\" svg:font-family=\"&apos;Gelasio&apos;\" style:font-family-generic=\"roman\" style:font-pitch=\"variable\"/>" \
    "<style:font-face style:name=\"Cardo\" svg:font-family=\"&apos;Cardo&apos;\" style:font-family-generic=\"roman\" style:font-pitch=\"variable\"/>"
#define FUENTES_ODT "<office:font-face-decls><style:font-face style:name=\"Liberation Sans\" svg:font-family=\"&apos;Liberation Sans&apos;\" style:font-family-generic=\"swiss\" style:font-pitch=\"variable\"/>" \
    "<style:font-face style:name=\"Liberation Serif\" svg:font-family=\"&apos;Liberation Serif&apos;\" style:font-family-generic=\"roman\" style:font-pitch=\"variable\"/>" \
    "<style:font-face style:name=\"Liberation Mono\" svg:font-family=\"&apos;Liberation Mono&apos;\" style:font-family-generic=\"modern\" style:font-pitch=\"fixed\"/>" FUENTES_ODT_X "</office:font-face-decls>"
#define NS " xmlns:office=\"urn:oasis:names:tc:opendocument:xmlns:office:1.0\" xmlns:style=\"urn:oasis:names:tc:opendocument:xmlns:style:1.0\" xmlns:text=\"urn:oasis:names:tc:opendocument:xmlns:text:1.0\" xmlns:fo=\"urn:oasis:names:tc:opendocument:xmlns:xsl-fo-compatible:1.0\" xmlns:dc=\"http://purl.org/dc/elements/1.1/\" xmlns:loext=\"urn:org:documentfoundation:names:experimental:office:xmlns:loext:1.0\" xmlns:meta=\"urn:oasis:names:tc:opendocument:xmlns:meta:1.0\" xmlns:svg=\"urn:oasis:names:tc:opendocument:xmlns:svg-compatible:1.0\" xmlns:table=\"urn:oasis:names:tc:opendocument:xmlns:table:1.0\" xmlns:draw=\"urn:oasis:names:tc:opendocument:xmlns:drawing:1.0\" xmlns:xlink=\"http://www.w3.org/1999/xlink\" office:version=\"1.2\""
    if (!mal) {
        gb_s(&b, "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<office:document-content" NS ">" FUENTES_ODT "<office:automatic-styles>");
        if (odt_auto(&b, d, "", &q, pm && d->p[0].tabla ? (primera ? "First_20_Page" : "Standard") : 0, g.inicio)) mal = 1;   /* SOMA_444_TABLAS: si empieza con una tabla, la abre ella */
        g_odt_com = 0;                                                     /* SOMA_935_ODT_COMENTARIOS */
        g_odt_nn = dc_notas_hay(d); g_odt_n = 0; g_odt_qn = 0;            /* SOMA_459_NOTAS: los estilos de cada nota, N<k>_... */
        if (!mal && g_odt_nn) {
            g_odt_qn = (struct odt_q *)hj_alloc(g_odt_nn * (uint32_t)sizeof *g_odt_qn);
            if (!g_odt_qn) mal = 1; else zero(g_odt_qn, g_odt_nn * (uint32_t)sizeof *g_odt_qn);
            for (uint32_t k = 1; k <= g_odt_nn && !mal; k++) {
                const struct dc_doc *x = nota_n(d, k); if (!x) continue;
                char pn[16]; pre_nota(pn, k);
                g_odt_nota = 1; if (odt_auto(&b, x, pn, &g_odt_qn[k - 1], 0, 0)) mal = 1; g_odt_nota = 0;
            }
        }
        if (!mal && pm && !d->p[0].tabla) {                              /* SOMA_440_PAGINA: el primer parrafo abre la pagina maestra */
            const struct dc_par *p = &d->p[0];
            gb_s(&b, "<style:style style:name=\"PM\" style:family=\"paragraph\" style:parent-style-name=\""); gb_s(&b, odt_padre(p->estilo)); gb_s(&b, "\"");
            if (p->estilo == DCE_VINETA || p->estilo == DCE_NUMERADA) gb_s(&b, p->estilo == DCE_VINETA ? " style:list-style-name=\"L1\"" : " style:list-style-name=\"L2\"");
            gb_s(&b, primera ? " style:master-page-name=\"First_20_Page\">" : " style:master-page-name=\"Standard\">");
            odt_ppr(&b, p, g.inicio ? g.inicio : 0); gb_s(&b, "</style:style>");
        }
        gb_s(&b, "</office:automatic-styles><office:body><office:text>");
        zero(&g_odt_reg, sizeof g_odt_reg); g_odt_nreg = 0; g_odt_ini = 0;    /* SOMA_1060_CAMBIOS: las regiones van delante, y salen al escribir el cuerpo */
        struct gb cu; zero(&cu, sizeof cu);
        if (!mal) odt_cuerpo(&cu, d, "", &q, pm && !d->p[0].tabla);
        if (g_odt_nreg || d->marcar) { gb_s(&b, d->marcar ? "<text:tracked-changes>" : "<text:tracked-changes text:track-changes=\"false\">"); gb_mas(&b, &g_odt_reg); gb_s(&b, "</text:tracked-changes>"); }
        gb_mas(&b, &cu); gb_libera(&cu); gb_libera(&g_odt_reg);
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
            "<style:style style:name=\"Contents_20_1\" style:display-name=\"Contents 1\" style:family=\"paragraph\" style:parent-style-name=\"Standard\" style:class=\"index\"><style:paragraph-properties fo:margin-left=\"0cm\" fo:margin-bottom=\"0.106cm\"/></style:style>"   /* SOMA_456_INDICE */
            "<style:style style:name=\"Contents_20_2\" style:display-name=\"Contents 2\" style:family=\"paragraph\" style:parent-style-name=\"Standard\" style:class=\"index\"><style:paragraph-properties fo:margin-left=\"0.423cm\" fo:margin-bottom=\"0.071cm\"/></style:style>"
            "<style:style style:name=\"Contents_20_3\" style:display-name=\"Contents 3\" style:family=\"paragraph\" style:parent-style-name=\"Standard\" style:class=\"index\"><style:paragraph-properties fo:margin-left=\"0.847cm\" fo:margin-bottom=\"0.071cm\"/></style:style>"
            "<style:style style:name=\"Footnote\" style:family=\"paragraph\" style:parent-style-name=\"Standard\" style:class=\"extra\"><style:paragraph-properties fo:margin-left=\"0.598cm\" fo:text-indent=\"-0.598cm\" fo:margin-bottom=\"0cm\" fo:line-height=\"100%\"/><style:text-properties fo:font-size=\"10pt\"/></style:style>"   /* SOMA_459_NOTAS */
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
        gb_s(&b, "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<manifest:manifest xmlns:manifest=\"urn:oasis:names:tc:opendocument:xmlns:manifest:1.0\" manifest:version=\"1.2\">"
            "<manifest:file-entry manifest:full-path=\"/\" manifest:version=\"1.2\" manifest:media-type=\"application/vnd.oasis.opendocument.text\"/>"
            "<manifest:file-entry manifest:full-path=\"content.xml\" manifest:media-type=\"text/xml\"/><manifest:file-entry manifest:full-path=\"styles.xml\" manifest:media-type=\"text/xml\"/>"
            "<manifest:file-entry manifest:full-path=\"meta.xml\" manifest:media-type=\"text/xml\"/>");
        for (uint32_t k = 1; k <= g_odt_nn && !mal; k++) {                 /* SOMA_459_NOTAS: las imagenes de las notas */
            const struct dc_doc *x = nota_n(d, k); if (!x) continue;
            char pn[16]; pre_nota(pn, k);
            for (uint32_t m = 0; m < x->nimg && !mal; m++) {
                char nom[64]; media_nombre(nom, "Pictures/", pn, m, x->img[m].fmt);
                if (zw_pon(z, nom, x->img[m].dat->b, x->img[m].dat->n, 0)) mal = 1;
                gb_s(&b, "<manifest:file-entry manifest:full-path=\""); gb_s(&b, nom); gb_s(&b, "\" manifest:media-type=\"image/"); gb_s(&b, img_ext(x->img[m].fmt)); gb_s(&b, "\"/>");
            }
        }
        static const char *const PREZ[DCZ_N + 1] = { "", "Z0", "Z1", "Z2", "Z3" };   /* SOMA_445_IMAGENES: Pictures/ */
        for (int k = 0; k <= DCZ_N && !mal; k++) {
            const struct dc_doc *x = k ? (hay[k - 1] ? d->zona[k - 1] : 0) : d;
            for (uint32_t m = 0; x && m < x->nimg && !mal; m++) {
                char nom[64]; media_nombre(nom, "Pictures/", PREZ[k], m, x->img[m].fmt);
                if (zw_pon(z, nom, x->img[m].dat->b, x->img[m].dat->n, 0)) mal = 1;
                gb_s(&b, "<manifest:file-entry manifest:full-path=\""); gb_s(&b, nom); gb_s(&b, "\" manifest:media-type=\"image/"); gb_s(&b, img_ext(x->img[m].fmt)); gb_s(&b, "\"/>");
            }
        }
        gb_s(&b, "</manifest:manifest>");
        if (!mal && pon(z, "META-INF/manifest.xml", &b)) mal = 1;
    }
#undef NS
#undef FUENTES_ODT
#undef FUENTES_ODT_X
    odt_q_libera(&q);
    for (int k = 0; k < DCZ_N; k++) odt_q_libera(&qz[k]);
    if (g_odt_qn) { for (uint32_t k = 0; k < g_odt_nn; k++) odt_q_libera(&g_odt_qn[k]); hj_free(g_odt_qn); g_odt_qn = 0; }   /* SOMA_459_NOTAS */
    g_odt_nn = g_odt_n = 0;
    gb_libera(&b);
    uint8_t *r = zw_cierra(z, nout);
    if (mal && r) { hj_free(r); r = 0; *nout = 0; }
    return r;
}

/* ---------------------------------------------------------------- SOMA_458_CONVIERTE: HTML y LaTeX (los del maquetador) */
static const char B64[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
static void gb_b64(struct gb *b, const uint8_t *s, uint32_t n)
{
    char t[4];
    for (uint32_t i = 0; i < n && !b->err; i += 3) {
        uint32_t v = (uint32_t)s[i] << 16 | (i + 1 < n ? (uint32_t)s[i + 1] << 8 : 0) | (i + 2 < n ? s[i + 2] : 0);
        t[0] = B64[v >> 18]; t[1] = B64[(v >> 12) & 63]; t[2] = i + 1 < n ? B64[(v >> 6) & 63] : '='; t[3] = i + 2 < n ? B64[v & 63] : '=';
        for (int k = 0; k < 4; k++) gb_c(b, t[k]);
    }
}
static void gb_esc_n(struct gb *b, const char *t, uint32_t n) { esc_n(b, t, n); }
static uint32_t mm_de(uint32_t tw) { return (tw * 254u + 7200u) / 14400u; }
/* la pagina, para el maquetador: "A4; margen=25" (y apaisado, A5 o carta) */
static void pagina_meta(struct gb *b, const struct dc_doc *d)
{
    struct dc_pag g; dc_pag_de(d, &g);
    uint32_t w = g.ancho < g.alto ? g.ancho : g.alto;
    gb_s(b, g.ancho > g.alto ? "A4 apaisado" : w < 9500 ? "A5" : w > 12000 && w < 12500 ? "carta" : "A4");
    gb_s(b, "; margen="); gb_n(b, mm_de(g.izq));
}
static int lista_de(int e) { return e == DCE_VINETA ? 1 : e == DCE_NUMERADA ? 2 : 0; }
static uint32_t fin_indice(const struct dc_par *p) { if (!DCE_ES_INDICE(p->estilo)) return p->n; for (uint32_t q = 0; q < p->n; q++) if (p->t[q] == '\t') return q; return p->n; }   /* las lineas del indice, sin su pagina */

/* ---- HTML */
static void html_atr_abre(struct gb *b, const struct dc_atr *a)
{
    if (a->fl & DCF_B) gb_s(b, "<strong>");
    if (a->fl & DCF_I) gb_s(b, "<em>");
    if (a->fl & DCF_U) gb_s(b, "<u>");
    if (a->fl & DCF_S) gb_s(b, "<s>");
    if (a->fl & DCF_SUP) gb_s(b, "<sup>"); else if (a->fl & DCF_SUB) gb_s(b, "<sub>");
    if (a->fuente == DCL_MONO) gb_s(b, "<code>");
    if (a->color || a->fondo || a->tam || a->fuente == DCL_SANS || a->fuente == DCL_SERIF || DCL_ES_X(a->fuente)) {
        gb_s(b, "<span style=\"");
        if (DCL_ES_X(a->fuente)) { gb_s(b, "font-family:'"); gb_s(b, fx_nombre(a->fuente - DCL_X0)); gb_s(b, "',"); gb_s(b, fx_generica(a->fuente - DCL_X0)); gb_s(b, ";"); }   /* SOMA_517 */
        if (a->color) { gb_s(b, "color:#"); hex6(b, a->color); gb_s(b, ";"); }
        if (a->fondo) { gb_s(b, "background:#"); hex6(b, a->fondo); gb_s(b, ";"); }
        if (a->tam) { gb_s(b, "font-size:"); medios_pt(b, a->tam); gb_s(b, ";"); }
        if (a->fuente == DCL_SANS || a->fuente == DCL_SERIF) gb_s(b, a->fuente == DCL_SANS ? "font-family:'Liberation Sans',sans-serif;" : "font-family:'Liberation Serif',serif;");
        gb_s(b, "\">");
    }
}
static void html_atr_cierra(struct gb *b, const struct dc_atr *a)
{
    if (a->color || a->fondo || a->tam || a->fuente == DCL_SANS || a->fuente == DCL_SERIF || DCL_ES_X(a->fuente)) gb_s(b, "</span>");
    if (a->fuente == DCL_MONO) gb_s(b, "</code>");
    if (a->fl & DCF_SUP) gb_s(b, "</sup>"); else if (a->fl & DCF_SUB) gb_s(b, "</sub>");
    if (a->fl & DCF_S) gb_s(b, "</s>");
    if (a->fl & DCF_U) gb_s(b, "</u>");
    if (a->fl & DCF_I) gb_s(b, "</em>");
    if (a->fl & DCF_B) gb_s(b, "</strong>");
}
static void html_img(struct gb *b, const struct dc_doc *d, int k)
{
    const struct dc_img *x = &d->img[k];
    if (!x->dat) return;
    gb_s(b, "<img src=\"data:image/"); gb_s(b, x->fmt == DCIM_PNG ? "png" : x->fmt == DCIM_GIF ? "gif" : "jpeg"); gb_s(b, ";base64,");
    gb_b64(b, x->dat->b, x->dat->n);
    gb_s(b, "\" width=\""); gb_n(b, (x->ancho + 7) / 15); gb_s(b, "\" height=\""); gb_n(b, (x->alto + 7) / 15); gb_s(b, "\" alt=\"imagen\">");
}
static uint32_t g_html_nota;                                        /* SOMA_459_NOTAS: las llamadas escritas */
static void html_texto(struct gb *b, const struct dc_doc *d, const struct dc_par *p)   /* el texto del parrafo, por tramos del mismo formato */
{
    uint32_t n = fin_indice(p);
    for (uint32_t q = 0; q < n; ) {
        if (dc_nota_en(p, q)) {                                          /* SOMA_459_NOTAS: <sup class="nota"><a href="#nota-1" id="llamada-1">1</a></sup> */
            uint32_t k = ++g_html_nota;
            gb_s(b, "<sup class=\"nota\"><a href=\"#nota-"); gb_n(b, k); gb_s(b, "\" id=\"llamada-"); gb_n(b, k); gb_s(b, "\">"); gb_n(b, k); gb_s(b, "</a></sup>");
            q += 3; continue;
        }
        uint16_t f = p->f[q]; const struct dc_atr *a = dc_atr_de(d, f);
        uint32_t e = q; while (e < n && p->f[e] == f && !dc_img_en(p, e) && !dc_nota_en(p, e)) e++;
        int im = e == q ? dc_img_en(p, q) : 0;
        if (im) e = q + 3 <= n ? q + 3 : n;
        const char *u = a->enl ? dc_url(a->enl) : "";
        if (u[0]) { gb_s(b, "<a href=\""); gb_esc(b, u); gb_s(b, "\">"); }
        html_atr_abre(b, a);
        if (im && (uint32_t)im <= d->nimg) html_img(b, d, im - 1);
        else for (uint32_t z = q; z < e; ) {
            uint32_t y = z; while (y < e && p->t[y] != '\t') y++;
            gb_esc_n(b, p->t + z, y - z);
            if (y < e) { gb_s(b, "&emsp;"); y++; }
            z = y;
        }
        html_atr_cierra(b, a);
        if (u[0]) gb_s(b, "</a>");
        q = e;
    }
}
static int todo_mono(const struct dc_doc *d, const struct dc_par *p)   /* un parrafo de codigo: todo en Liberation Mono, sin mas (en HTML, <pre>) */
{
    if (!p->n || p->tabla || p->estilo != DCE_NORMAL || p->alin != DCA_IZQ || (p->pf.marcas & DCM_SALTO)) return 0;
    for (uint32_t q = 0; q < p->n; q++) { const struct dc_atr *a = dc_atr_de(d, p->f[q]); if (a->fuente != DCL_MONO || a->fl || a->enl || a->color || a->fondo || a->tam || dc_img_en(p, q)) return 0; }
    return 1;
}
#define SALTO_CSS "break-before:page;page-break-before:always;"
static void html_alin(struct gb *b, const struct dc_par *p, int def, int salto)   /* style="..." con la alineacion (si no es def) y el salto de pagina */
{
    if (p->alin == def && !salto) return;
    gb_s(b, " style=\"");
    if (p->alin != def) gb_s(b, p->alin == DCA_CENTRO ? "text-align:center;" : p->alin == DCA_DER ? "text-align:right;" : p->alin == DCA_JUST ? "text-align:justify;" : "text-align:left;");
    if (salto) gb_s(b, SALTO_CSS);
    gb_c(b, '"');
}
static void html_tabla(struct gb *b, const struct dc_doc *d, uint32_t a, uint32_t z)
{
    const struct dc_tbl *t = dc_tabla_de(d, a);
    gb_s(b, (t->marcas & 3) == DCB_NADA ? "<table class=\"sin-bordes\"" : "<table");
    gb_s(b, (d->p[a].pf.marcas & DCM_SALTO) ? " style=\"" SALTO_CSS "\">\n" : ">\n");
    int cab = (t->marcas & DCT_CAB) != 0;
    for (uint32_t i = a; i <= z; ) {
        uint32_t fila = d->p[i].fila;
        if (cab && fila == 0) gb_s(b, "<thead>");
        gb_s(b, "<tr>");
        while (i <= z && d->p[i].fila == fila) {
            uint32_t ca, cz; dc_celda_rango(d, i, &ca, &cz); if (cz > z) cz = z;
            const struct dc_par *p = &d->p[ca];
            const char *et = cab && fila == 0 ? "th" : "td";
            gb_c(b, '<'); gb_s(b, et);
            if (p->alin != DCA_IZQ || p->fondo) {
                gb_s(b, " style=\"");
                if (p->alin != DCA_IZQ) gb_s(b, p->alin == DCA_CENTRO ? "text-align:center;" : p->alin == DCA_DER ? "text-align:right;" : "text-align:justify;");
                if (p->fondo) { gb_s(b, "background:#"); hex6(b, p->fondo); gb_s(b, ";"); }
                gb_c(b, '"');
            }
            gb_c(b, '>');
            for (uint32_t k = ca; k <= cz; k++) { if (k > ca) gb_s(b, "<br>"); html_texto(b, d, &d->p[k]); }
            gb_s(b, "</"); gb_s(b, et); gb_s(b, ">");
            i = cz + 1;
        }
        gb_s(b, "</tr>");
        if (cab && fila == 0) gb_s(b, "</thead>");
        gb_c(b, '\n');
    }
    gb_s(b, "</table>\n");
}
uint8_t *dc_escribe_html(const struct dc_doc *d, const char *titulo, uint32_t *nout)
{
    *nout = 0;
    struct gb b; zero(&b, sizeof b);
    gb_s(&b, "<!DOCTYPE html>\n<html lang=\"es\">\n<head>\n<meta charset=\"utf-8\">\n<title>"); gb_esc(&b, titulo && titulo[0] ? titulo : "Documento"); gb_s(&b, "</title>\n");
    gb_s(&b, "<meta name=\"generator\" content=\"SOMA OS\">\n<meta name=\"soma-pagina\" content=\""); pagina_meta(&b, d); gb_s(&b, "\">\n");
    g_html_nota = 0;                                                  /* SOMA_459_NOTAS */
    gb_s(&b, "<style>\nbody{font-family:'Liberation Serif',serif;line-height:1.4}\ntable{border-collapse:collapse;margin:6pt 0}\ntd,th{border:1px solid #9ca3af;padding:3pt 6pt;vertical-align:top}\n"
             "sup.nota a{text-decoration:none}\nsection.notas{font-size:0.85em;border-top:1px solid #9ca3af;margin-top:2em}\n"
             "table.sin-bordes td,table.sin-bordes th{border:0}\n.indice-2{margin-left:2em}.indice-3{margin-left:4em}\n</style>\n</head>\n<body>\n");
    for (uint32_t i = 0; i < d->np && !b.err; i++) {
        const struct dc_par *p = &d->p[i];
        int salto = (p->pf.marcas & DCM_SALTO) != 0;                /* en el estilo del bloque (un <div> vacio no lo ve el maquetador) */
        if (p->tabla && dc_tabla_de(d, i)) { uint32_t a, z; dc_tabla_rango(d, i, &a, &z); html_tabla(&b, d, a, z); i = z; continue; }
        int l = lista_de(p->estilo);
        if (l) {                                                     /* las vinetas o numeros seguidos, una lista */
            gb_s(&b, l == 1 ? "<ul" : "<ol"); gb_s(&b, salto ? " style=\"" SALTO_CSS "\">\n" : ">\n");
            for (uint32_t k0 = i; i < d->np && !d->p[i].tabla && lista_de(d->p[i].estilo) == l; i++) {
                if (i > k0 && (d->p[i].pf.marcas & DCM_SALTO)) break;
                gb_s(&b, "<li"); html_alin(&b, &d->p[i], DCA_IZQ, 0); gb_c(&b, '>'); html_texto(&b, d, &d->p[i]); gb_s(&b, "</li>\n");
            }
            i--;
            gb_s(&b, l == 1 ? "</ul>\n" : "</ol>\n");
            continue;
        }
        if (todo_mono(d, p)) {                                       /* las lineas de codigo seguidas, un <pre> (con sus blancos) */
            gb_s(&b, "<pre>");
            for (uint32_t k = i; k < d->np && todo_mono(d, &d->p[k]); k++) { if (k > i) gb_c(&b, '\n'); gb_esc_n(&b, d->p[k].t, d->p[k].n); i = k; }
            gb_s(&b, "</pre>\n");
            continue;
        }
        if (DCE_ES_TITULO(p->estilo)) {
            char h[4] = { 'h', (char)('0' + p->estilo), 0, 0 }, an[300];
            gb_c(&b, '<'); gb_s(&b, h);
            uint32_t k = dc_ancla(d, i, an, sizeof an);
            if (k > 1) { gb_s(&b, " id=\""); gb_esc(&b, an + 1); gb_c(&b, '"'); }
            html_alin(&b, p, DCA_IZQ, salto); gb_c(&b, '>'); html_texto(&b, d, p); gb_s(&b, "</"); gb_s(&b, h); gb_s(&b, ">\n");
            continue;
        }
        if (p->estilo == DCE_CITA) { gb_s(&b, salto ? "<blockquote style=\"" SALTO_CSS "\"><p" : "<blockquote><p"); html_alin(&b, p, DCA_IZQ, 0); gb_c(&b, '>'); html_texto(&b, d, p); gb_s(&b, "</p></blockquote>\n"); continue; }
        if (DCE_ES_INDICE(p->estilo)) { gb_s(&b, "<p class=\"indice-"); gb_c(&b, (char)('1' + p->estilo - DCE_IND1)); gb_c(&b, '"'); html_alin(&b, p, DCA_IZQ, salto); gb_c(&b, '>'); html_texto(&b, d, p); gb_s(&b, "</p>\n"); continue; }
        gb_s(&b, "<p"); html_alin(&b, p, DCA_IZQ, salto); gb_c(&b, '>');
        if (!p->n) gb_s(&b, "<br>"); else html_texto(&b, d, p);
        gb_s(&b, "</p>\n");
    }
    if (g_html_nota) {                                                /* SOMA_459_NOTAS: el texto de las notas, al final */
        gb_s(&b, "<section class=\"notas nota-pie\">\n<ol>\n");
        for (uint32_t k = 1; k <= g_html_nota && !b.err; k++) {
            const struct dc_doc *x = nota_n(d, k);
            gb_s(&b, "<li id=\"nota-"); gb_n(&b, k); gb_s(&b, "\">");
            for (uint32_t i = 0; x && i < x->np; i++) { if (i) gb_s(&b, "<br>"); html_texto(&b, x, &x->p[i]); }
            gb_s(&b, " <a href=\"#llamada-"); gb_n(&b, k); gb_s(&b, "\">\342\206\251</a></li>\n");
        }
        gb_s(&b, "</ol>\n</section>\n");
    }
    gb_s(&b, "</body>\n</html>\n");
    if (b.err) { gb_libera(&b); return 0; }
    *nout = b.n; return (uint8_t *)b.p;
}

/* ---- LaTeX: solo lo que entiende el motor del maquetador (tex.c) y compila con pdflatex */
static void tex_esc(struct gb *b, const char *t, uint32_t n)
{
    for (uint32_t i = 0; i < n; i++) {
        char c = t[i];
        switch (c) {
        case '#': case '$': case '%': case '&': case '_': case '{': case '}': gb_c(b, '\\'); gb_c(b, c); break;
        case '\\': gb_s(b, "\\textbackslash{}"); break;
        case '~': gb_s(b, "\\textasciitilde{}"); break;
        case '^': gb_s(b, "\\textasciicircum{}"); break;
        case '\t': gb_s(b, " "); break;
        case '<': gb_s(b, "\\textless{}"); break;                   /* SOMA_459: sin pasar por las formulas */
        case '>': gb_s(b, "\\textgreater{}"); break;
        case '|': gb_s(b, "\\textbar{}"); break;
        default: if ((uint8_t)c >= 32 || c == '\n') gb_c(b, c);
        }
    }
}
static void tex_url(struct gb *b, const char *u)
{
    for (; *u; u++) { if (*u == '#' || *u == '%') gb_c(b, '\\'); if (*u != '\\' && *u != '{' && *u != '}') gb_c(b, *u); }   /* en \\href, solo # y % */
}
static void tex_texto(struct gb *b, const struct dc_doc *d, const struct dc_par *p, const char *base, int celda)
{
    (void)celda;
    uint32_t n = fin_indice(p);
    for (uint32_t q = 0; q < n; ) {
        int nk = dc_nota_en(p, q);
        if (nk) {                                                        /* SOMA_459_NOTAS: \footnote{...} (sin sus imagenes) */
            if ((uint32_t)nk <= d->nnota && d->nota[nk - 1]) {
                const struct dc_doc *x = d->nota[nk - 1];
                gb_s(b, "\\footnote{");
                for (uint32_t i = 0; i < x->np; i++) { if (i) gb_c(b, ' '); tex_texto(b, x, &x->p[i], 0, 1); }
                gb_c(b, '}');
            }
            q += 3; continue;
        }
        uint16_t f = p->f[q]; const struct dc_atr *a = dc_atr_de(d, f);
        uint32_t e = q; while (e < n && p->f[e] == f && !dc_img_en(p, e) && !dc_nota_en(p, e)) e++;
        int im = e == q ? dc_img_en(p, q) : 0;
        if (im) {
            e = q + 3 <= n ? q + 3 : n;
            if ((uint32_t)im <= d->nimg && d->img[im - 1].dat && base) {
                const struct dc_img *x = &d->img[im - 1];
                gb_s(b, "\\includegraphics[width="); gb_n(b, mm_de((uint32_t)x->ancho)); gb_s(b, "mm]{"); gb_s(b, base); gb_s(b, "-img"); gb_n(b, im);
                gb_s(b, x->fmt == DCIM_PNG ? ".png}" : x->fmt == DCIM_GIF ? ".gif}" : ".jpg}");
            }
            q = e; continue;
        }
        uint32_t z = q; while (z < e && (p->t[z] == ' ')) z++;           /* los blancos de fuera, sin marcas */
        if (z > q) gb_c(b, ' ');
        uint32_t y = e; while (y > z && p->t[y - 1] == ' ') y--;
        if (y > z) {
            const char *u = a->enl ? dc_url(a->enl) : "";
            int cierra = 0;
            if (u[0] && u[0] != '#') { gb_s(b, "\\href{"); tex_url(b, u); gb_s(b, "}{"); cierra++; }
            if (a->fl & (DCF_SUP | DCF_SUB)) { gb_s(b, a->fl & DCF_SUP ? "$^{\\text{" : "$_{\\text{"); tex_esc(b, p->t + z, y - z); gb_s(b, "}}$"); }
            else {
                int k = 0;
                if (a->color) { gb_s(b, "\\textcolor[HTML]{"); hex6(b, a->color); gb_s(b, "}{"); k++; }
                if (a->fl & DCF_B) { gb_s(b, "\\textbf{"); k++; }
                if (a->fl & DCF_I) { gb_s(b, "\\textit{"); k++; }
                if (a->fl & DCF_U) { gb_s(b, "\\uline{"); k++; }
                if (a->fl & DCF_S) { gb_s(b, "\\sout{"); k++; }
                if (a->fuente == DCL_MONO) { gb_s(b, "\\texttt{"); k++; }
                tex_esc(b, p->t + z, y - z);
                while (k--) gb_c(b, '}');
            }
            while (cierra--) gb_c(b, '}');
        }
        if (e > y && y >= z) gb_c(b, ' ');
        q = e;
    }
}
static void tex_tabla(struct gb *b, const struct dc_doc *d, uint32_t a, uint32_t z, const char *base)
{
    const struct dc_tbl *t = dc_tabla_de(d, a);
    int bordes = (t->marcas & 3) != DCB_NADA;
    gb_s(b, "\n\\begin{center}\n\\begin{tabular}{");
    if (bordes) gb_c(b, '|');
    for (uint32_t c = 0; c < t->ncol; c++) {
        uint32_t mm = mm_de(t->ancho[c]); mm = mm > 10 ? mm - 5 : 5;
        gb_s(b, "p{"); gb_n(b, mm); gb_s(b, "mm}"); if (bordes) gb_c(b, '|');
    }
    gb_s(b, "}\n"); if (bordes) gb_s(b, "\\hline\n");
    int cab = (t->marcas & DCT_CAB) != 0;
    for (uint32_t i = a; i <= z; ) {
        uint32_t fila = d->p[i].fila; int col = 0;
        while (i <= z && d->p[i].fila == fila) {
            uint32_t ca, cz; dc_celda_rango(d, i, &ca, &cz); if (cz > z) cz = z;
            if (col++) gb_s(b, " & ");
            if (cab && fila == 0) gb_s(b, "\\textbf{");
            for (uint32_t k = ca; k <= cz; k++) { if (k > ca) gb_s(b, " \\newline "); tex_texto(b, d, &d->p[k], base, 1); }
            if (cab && fila == 0) gb_c(b, '}');
            i = cz + 1;
        }
        gb_s(b, " \\\\\n"); if (bordes) gb_s(b, "\\hline\n");
    }
    gb_s(b, "\\end{tabular}\n\\end{center}\n");
}
uint8_t *dc_escribe_latex(const struct dc_doc *d, const char *titulo, const char *base, uint32_t *nout)
{
    *nout = 0;
    struct gb b; zero(&b, sizeof b);
    struct dc_pag g; dc_pag_de(d, &g);
    uint32_t w = g.ancho < g.alto ? g.ancho : g.alto;
    gb_s(&b, "% "); gb_s(&b, titulo && titulo[0] ? titulo : "Documento"); gb_s(&b, " (SOMA OS)\n");
    gb_s(&b, "\\documentclass[11pt]{article}\n\\usepackage[utf8]{inputenc}\n\\usepackage[T1]{fontenc}\n\\usepackage{amsmath}\n\\usepackage{graphicx}\n\\IfFileExists{ulem.sty}{\\usepackage[normalem]{ulem}}{\\providecommand{\\uline}[1]{\\underline{##1}}\\providecommand{\\sout}[1]{##1}}\n\\usepackage{xcolor}\n");
    gb_s(&b, "\\usepackage["); gb_s(&b, w < 9500 ? "a5paper" : w > 12000 && w < 12500 ? "letterpaper" : "a4paper"); if (g.ancho > g.alto) gb_s(&b, ",landscape");
    gb_s(&b, ",left="); gb_n(&b, mm_de(g.izq)); gb_s(&b, "mm,right="); gb_n(&b, mm_de(g.der)); gb_s(&b, "mm,top="); gb_n(&b, mm_de(g.sup)); gb_s(&b, "mm,bottom="); gb_n(&b, mm_de(g.inf)); gb_s(&b, "mm]{geometry}\n");
    gb_s(&b, "\\usepackage{hyperref}\n\\setlength{\\parindent}{0pt}\n\\setlength{\\parskip}{6pt}\n\\begin{document}\n");
    for (uint32_t i = 0; i < d->np && !b.err; i++) {
        const struct dc_par *p = &d->p[i];
        if (p->pf.marcas & DCM_SALTO) gb_s(&b, "\n\\newpage\n");
        if (p->tabla && dc_tabla_de(d, i)) { uint32_t a, z; dc_tabla_rango(d, i, &a, &z); tex_tabla(&b, d, a, z, base); i = z; continue; }
        int l = lista_de(p->estilo);
        if (l) {
            gb_s(&b, l == 1 ? "\n\\begin{itemize}\n" : "\n\\begin{enumerate}\n");
            for (; i < d->np && !d->p[i].tabla && lista_de(d->p[i].estilo) == l; i++) { gb_s(&b, "\\item "); tex_texto(&b, d, &d->p[i], base, 0); gb_c(&b, '\n'); }
            i--;
            gb_s(&b, l == 1 ? "\\end{itemize}\n" : "\\end{enumerate}\n");
            continue;
        }
        int centro = p->alin == DCA_CENTRO, der = p->alin == DCA_DER;
        gb_c(&b, '\n');
        if (centro || der) gb_s(&b, centro ? "\\begin{center}\n" : "\\begin{flushright}\n");
        if (DCE_ES_TITULO(p->estilo)) { gb_s(&b, p->estilo == DCE_T1 ? "\\section*{" : p->estilo == DCE_T2 ? "\\subsection*{" : "\\subsubsection*{"); tex_texto(&b, d, p, base, 1); gb_s(&b, "}\n"); }
        else if (p->estilo == DCE_CITA) { gb_s(&b, "\\begin{quote}\n"); tex_texto(&b, d, p, base, 0); gb_s(&b, "\n\\end{quote}\n"); }
        else if (!p->n) gb_s(&b, "\\medskip\n");
        else { tex_texto(&b, d, p, base, 0); gb_c(&b, '\n'); }
        if (centro || der) gb_s(&b, centro ? "\\end{center}\n" : "\\end{flushright}\n");
    }
    gb_s(&b, "\n\\end{document}\n");
    if (b.err) { gb_libera(&b); return 0; }
    *nout = b.n; return (uint8_t *)b.p;
}
