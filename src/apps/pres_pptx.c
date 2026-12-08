/* SOMA_635_PRES_PPTX: escribir un PowerPoint (.pptx) con la presentacion de SOMA (ver pres_pptx.h).
 * Medidas: el lienzo de SOMA mide 1080 de alto y una diapositiva de PowerPoint 6 858 000 EMU (7,5"): 1 unidad = 6350 EMU y el
 * tamano de la letra (en unidades) es la mitad en puntos (sz = tam * 50, en centesimas de punto). */
#include "pres_pptx.h"
#include "hoja_fmt.h"

#define EMU 6350
static const char NS[] = "xmlns:a=\"http://schemas.openxmlformats.org/drawingml/2006/main\" xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\" xmlns:p=\"http://schemas.openxmlformats.org/presentationml/2006/main\"";
static const char XMLH[] = "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n";

static void hex6(struct gb *b, uint32_t c) { static const char H[] = "0123456789ABCDEF"; for (int k = 20; k >= 0; k -= 4) gb_c(b, H[(c >> k) & 15]); }
static void color(struct gb *b, uint32_t c, int alfa)               /* <a:srgbClr val="RRGGBB"> con su transparencia */
{
    gb_s(b, "<a:srgbClr val=\""); hex6(b, c); gb_s(b, "\"");
    if (alfa < 100) { gb_s(b, "><a:alpha val=\""); gb_n(b, alfa * 1000); gb_s(b, "\"/></a:srgbClr>"); } else gb_s(b, "/>");
}
static void relleno(struct gb *b, const struct pr_pres *p, uint32_t c, int alfa)
{
    if (c == PR_NADA) { gb_s(b, "<a:noFill/>"); return; }
    gb_s(b, "<a:solidFill>"); color(b, pr_color(p, c), alfa); gb_s(b, "</a:solidFill>");
}
static void xfrm(struct gb *b, int64_t x, int64_t y, int64_t w, int64_t h, int voltea)
{
    gb_s(b, voltea ? "<a:xfrm flipV=\"1\"><a:off x=\"" : "<a:xfrm><a:off x=\""); gb_n(b, x * EMU); gb_s(b, "\" y=\""); gb_n(b, y * EMU);
    gb_s(b, "\"/><a:ext cx=\""); gb_n(b, w * EMU); gb_s(b, "\" cy=\""); gb_n(b, h * EMU); gb_s(b, "\"/></a:xfrm>");
}
static const char *letra(const struct pr_pres *p, const struct pr_elem *e)
{
    int f = e->familia; if (f == PR_FAM_TEMA) { const struct pr_tema *t = pr_tema(p->tema); f = e->papel == PR_P_TITULO ? t->fam_titulo : t->fam_texto; }
    return f == PR_FAM_SERIF ? "Times New Roman" : f == PR_FAM_MONO ? "Courier New" : "Arial";   /* las de anchos iguales a las de SOMA (Liberation) */
}
static void cuerpo_texto(struct gb *b, const struct pr_pres *p, const struct pr_elem *e)
{
    static const char *const ANC[3] = { "t", "ctr", "b" }, *const AL[3] = { "l", "ctr", "r" };
    int ins = e->tipo == PR_E_FORMA ? 91440 : 0;
    gb_s(b, "<p:txBody><a:bodyPr wrap=\"square\" lIns=\""); gb_n(b, ins); gb_s(b, "\" tIns=\""); gb_n(b, ins); gb_s(b, "\" rIns=\""); gb_n(b, ins);
    gb_s(b, "\" bIns=\""); gb_n(b, ins); gb_s(b, "\" rtlCol=\"0\" anchor=\""); gb_s(b, ANC[e->valin % 3]); gb_s(b, "\"><a:normAutofit/></a:bodyPr><a:lstStyle/>");
    const char *t = e->texto; int vin = e->flags & PR_VINETAS, numr = e->flags & PR_NUMERADA;
    uint32_t col = pr_color(p, e->color);
    if (!*t) { gb_s(b, "<a:p><a:endParaRPr lang=\"es-ES\" sz=\""); gb_n(b, e->tam * 50); gb_s(b, "\"/></a:p>"); }
    while (*t) {
        int nivel = 0; while (*t == '\t' && nivel < 4) { t++; nivel++; }
        const char *f = t; while (*f && *f != '\n') f++;
        int64_t sangra = (int64_t)(vin || numr ? nivel + 1 : nivel) * e->tam * 11 / 10 * EMU;
        gb_s(b, "<a:p><a:pPr lvl=\""); gb_n(b, nivel); gb_s(b, "\" marL=\""); gb_n(b, sangra); gb_s(b, "\" indent=\""); gb_n(b, vin || numr ? -(int64_t)e->tam * 11 / 10 * EMU : 0);
        gb_s(b, "\" algn=\""); gb_s(b, AL[e->alin % 3]); gb_s(b, "\">");
        if (numr) gb_s(b, "<a:buFont typeface=\"+mj-lt\"/><a:buAutoNum type=\"arabicPeriod\"/>");
        else if (vin) { gb_s(b, "<a:buClr>"); color(b, pr_color(p, PR_C(PR_CT_ACENTO)), 100); gb_s(b, "</a:buClr><a:buFont typeface=\"Arial\"/><a:buChar char=\""); gb_s(b, nivel ? "\xe2\x80\x93" : "\xe2\x80\xa2"); gb_s(b, "\"/>"); }
        else gb_s(b, "<a:buNone/>");
        gb_s(b, "</a:pPr>");
        if (f > t) {
            gb_s(b, "<a:r><a:rPr lang=\"es-ES\" sz=\""); gb_n(b, e->tam * 50); gb_s(b, "\""); if (e->flags & PR_NEGRITA) gb_s(b, " b=\"1\""); if (e->flags & PR_CURSIVA) gb_s(b, " i=\"1\"");
            gb_s(b, " dirty=\"0\"><a:solidFill>"); color(b, col, e->opacidad); gb_s(b, "</a:solidFill><a:latin typeface=\""); gb_s(b, letra(p, e)); gb_s(b, "\"/></a:rPr><a:t>");
            char tmp[PR_TEXTO]; uint32_t k = 0; for (const char *c = t; c < f && k + 1 < sizeof tmp; c++) tmp[k++] = *c; tmp[k] = 0; gb_esc(b, tmp);
            gb_s(b, "</a:t></a:r>");
        }
        gb_s(b, "<a:endParaRPr lang=\"es-ES\" sz=\""); gb_n(b, e->tam * 50); gb_s(b, "\" dirty=\"0\"/></a:p>");
        t = *f ? f + 1 : f;
    }
    gb_s(b, "</p:txBody>");
}
static void sombra(struct gb *b, const struct pr_elem *e) { if (e->flags & PR_SOMBRA) gb_s(b, "<a:effectLst><a:outerShdw blurRad=\"152400\" dist=\"63500\" dir=\"5400000\" algn=\"t\" rotWithShape=\"0\"><a:srgbClr val=\"000000\"><a:alpha val=\"35000\"/></a:srgbClr></a:outerShdw></a:effectLst>"); }
static const char *prst(int f) { static const char *const P[PR_F_N] = { "rect", "roundRect", "ellipse", "line", "rightArrow", "triangle", "star5" }; return P[f >= 0 && f < PR_F_N ? f : 0]; }

/* el adorno del tema (el mismo de pr_pinta) como formas sueltas llamadas "SOMA-adorno": al leer el archivo en SOMA se saltan */
static void forma_adorno(struct gb *b, int *id, const char *g, int64_t x, int64_t y, int64_t w, int64_t h, uint32_t c, int alfa)
{
    gb_s(b, "<p:sp><p:nvSpPr><p:cNvPr id=\""); gb_n(b, (*id)++); gb_s(b, "\" name=\"SOMA-adorno\"/><p:cNvSpPr/><p:nvPr userDrawn=\"1\"/></p:nvSpPr><p:spPr>");
    xfrm(b, x, y, w, h, 0); gb_s(b, "<a:prstGeom prst=\""); gb_s(b, g); gb_s(b, "\"><a:avLst/></a:prstGeom><a:solidFill>"); color(b, c, alfa); gb_s(b, "</a:solidFill><a:ln><a:noFill/></a:ln></p:spPr></p:sp>");
}
static void adorno_xml(struct gb *b, const struct pr_pres *p, const struct pr_diapo *dp, int *id)
{
    const struct pr_tema *t = pr_tema(p->tema); int CW = pr_ancho(p), port = dp->diseno == PR_D_PORTADA || dp->diseno == PR_D_SECCION;
    uint32_t ac = t->c[PR_CT_ACENTO], ac2 = t->c[PR_CT_ACENTO2];
    switch (t->deco) {
    case 1: forma_adorno(b, id, "rect", 0, 0, port ? 36 : 18, PR_ALTO, ac, 100); break;
    case 2: forma_adorno(b, id, "rect", 0, PR_ALTO - (port ? 60 : 24), CW, port ? 60 : 24, ac, 100); forma_adorno(b, id, "rect", 0, PR_ALTO - (port ? 72 : 30), CW, port ? 12 : 6, ac2, 100); break;
    case 3: forma_adorno(b, id, "ellipse", CW - 420, -260, 760, 760, ac, (port ? 40 : 26) * 100 / 255); forma_adorno(b, id, "ellipse", -220, PR_ALTO - 300, 520, 520, ac2, (port ? 34 : 20) * 100 / 255); break;
    case 4: if (port) { forma_adorno(b, id, "ellipse", CW - 520, -200, 820, 820, ac, 22 * 100 / 255); forma_adorno(b, id, "ellipse", CW - 330, 120, 420, 420, ac2, 18 * 100 / 255); }
            else for (int k = 0; k < dp->nelem; k++) { const struct pr_elem *e = &dp->e[k]; if (e->papel == PR_P_TITULO && e->texto[0]) forma_adorno(b, id, "roundRect", e->x, e->y + e->h - 6, 120, 8, ac, 100); }
            break;
    case 5: { uint32_t c = t->c[PR_CT_SUAVE]; int m = 28, g = 3; forma_adorno(b, id, "rect", m, m, CW - 2 * m, g, c, 47); forma_adorno(b, id, "rect", m, PR_ALTO - m - g, CW - 2 * m, g, c, 47);
              forma_adorno(b, id, "rect", m, m, g, PR_ALTO - 2 * m, c, 47); forma_adorno(b, id, "rect", CW - m - g, m, g, PR_ALTO - 2 * m, c, 47); } break;
    default: break;
    }
}
#include "pres_pptx_pro.inc"                                            /* SOMA_639_PRES_PRO */
/* una diapositiva; las imagenes van con su rId (rIdI1...) en el orden en que salen; los graficos con rIdC1... */
static void diapo_xml(struct gb *b, const struct pr_pres *p, int d, const int *medio_de, const uint32_t (*tam_img)[2], int hay_logo, uint32_t lw, uint32_t lh)
{
    int spid[PR_ELEM]; uint8_t es_sp[PR_ELEM]; int rgraf = 0;             /* SOMA_639: para las animaciones */
    for (int k = 0; k < PR_ELEM; k++) { spid[k] = 0; es_sp[k] = 0; }
    const struct pr_diapo *dp = &p->d[d]; const struct pr_tema *tm = pr_tema(p->tema);
    gb_s(b, XMLH); gb_s(b, "<p:sld "); gb_s(b, NS); gb_s(b, dp->oculta ? " show=\"0\">" : ">");
    gb_s(b, "<p:cSld><p:bg><p:bgPr>");
    uint32_t f1 = dp->fondo != PR_NADA ? pr_color(p, dp->fondo) : tm->c[PR_CT_FONDO], f2 = dp->fondo != PR_NADA ? f1 : tm->c[PR_CT_FONDO2];
    if (f1 == f2) { gb_s(b, "<a:solidFill>"); color(b, f1, 100); gb_s(b, "</a:solidFill>"); }
    else { gb_s(b, "<a:gradFill rotWithShape=\"1\"><a:gsLst><a:gs pos=\"0\">"); color(b, f1, 100); gb_s(b, "</a:gs><a:gs pos=\"100000\">"); color(b, f2, 100); gb_s(b, "</a:gs></a:gsLst><a:lin ang=\"5400000\" scaled=\"0\"/></a:gradFill>"); }
    gb_s(b, "<a:effectLst/></p:bgPr></p:bg><p:spTree><p:nvGrpSpPr><p:cNvPr id=\"1\" name=\"\"/><p:cNvGrpSpPr/><p:nvPr/></p:nvGrpSpPr><p:grpSpPr><a:xfrm><a:off x=\"0\" y=\"0\"/><a:ext cx=\"0\" cy=\"0\"/><a:chOff x=\"0\" y=\"0\"/><a:chExt cx=\"0\" cy=\"0\"/></a:xfrm></p:grpSpPr>");
    int id = 2, rimg = 0;
    adorno_xml(b, p, dp, &id);
    for (int k = 0; k < dp->nelem; k++) {
        const struct pr_elem *e = &dp->e[k];
        spid[k] = id;
        if (e->tipo == PR_E_TABLA) { tabla_xml(b, p, e, id); id++; continue; }            /* SOMA_639_PRES_PRO */
        if (e->tipo == PR_E_GRAFICO) { grafico_marco(b, e, id, ++rgraf); id++; continue; }
        if (e->tipo == PR_E_IMAGEN) {
            if (!e->ruta[0] || medio_de[k] < 0) { spid[k] = 0; continue; }
            int64_t x = e->x, y = e->y, w = e->w, h = e->h; uint32_t iw = tam_img[k][0], ih = tam_img[k][1];
            int64_t l = 0, t = 0, r = 0, bo = 0;                           /* recorte (llenar) en milesimas de por ciento */
            if (iw && ih && w > 0 && h > 0) {
                if (!e->recorte) { if ((int64_t)iw * h > (int64_t)ih * w) { int64_t vis = (int64_t)ih * w * 100000 / h / iw; l = r = (100000 - vis) / 2; } else { int64_t vis = (int64_t)iw * h * 100000 / w / ih; t = bo = (100000 - vis) / 2; } }
                else { if ((int64_t)iw * h > (int64_t)ih * w) { int64_t nh = w * ih / iw; y += (h - nh) / 2; h = nh; } else { int64_t nw = h * iw / ih; x += (w - nw) / 2; w = nw; } }
            }
            gb_s(b, "<p:pic><p:nvPicPr><p:cNvPr id=\""); gb_n(b, id); gb_s(b, "\" name=\"Imagen "); gb_n(b, id); gb_s(b, "\"/><p:cNvPicPr><a:picLocks noChangeAspect=\"1\"/></p:cNvPicPr><p:nvPr/></p:nvPicPr>");
            gb_s(b, "<p:blipFill><a:blip r:embed=\"rIdI"); gb_n(b, ++rimg); gb_s(b, "\">");
            if (e->opacidad < 100) { gb_s(b, "<a:alphaModFix amt=\""); gb_n(b, e->opacidad * 1000); gb_s(b, "\"/>"); }
            gb_s(b, "</a:blip>");
            if (l || t) { gb_s(b, "<a:srcRect l=\""); gb_n(b, l); gb_s(b, "\" t=\""); gb_n(b, t); gb_s(b, "\" r=\""); gb_n(b, r); gb_s(b, "\" b=\""); gb_n(b, bo); gb_s(b, "\"/>"); }
            gb_s(b, "<a:stretch><a:fillRect/></a:stretch></p:blipFill><p:spPr>"); xfrm(b, x, y, w, h, 0); gb_s(b, "<a:prstGeom prst=\"rect\"><a:avLst/></a:prstGeom>");
            if (e->borde != PR_NADA) { gb_s(b, "<a:ln w=\""); gb_n(b, (int64_t)e->grosor * EMU); gb_s(b, "\">"); relleno(b, p, e->borde, 100); gb_s(b, "</a:ln>"); }
            sombra(b, e); gb_s(b, "</p:spPr></p:pic>"); id++;
            continue;
        }
        int linea = e->tipo == PR_E_FORMA && e->forma == PR_F_LINEA;
        static const char *const PH[PR_P_N] = { 0, "title", "subTitle", "body", "body", 0 };
        const char *ph = e->papel < PR_P_N ? PH[e->papel] : 0;
        if (ph && dp->diseno == PR_D_PORTADA && e->papel == PR_P_TITULO) ph = "ctrTitle";
        gb_s(b, linea ? "<p:cxnSp><p:nvCxnSpPr><p:cNvPr id=\"" : "<p:sp><p:nvSpPr><p:cNvPr id=\""); gb_n(b, id);
        gb_s(b, "\" name=\""); gb_s(b, e->tipo == PR_E_FORMA ? "Forma " : e->papel == PR_P_TITULO ? "T\xc3\xadtulo " : "Texto "); gb_n(b, id); gb_s(b, "\"/>");
        if (linea) gb_s(b, "<p:cNvCxnSpPr/><p:nvPr/></p:nvCxnSpPr>");
        else { gb_s(b, e->tipo == PR_E_TEXTO && !ph ? "<p:cNvSpPr txBox=\"1\"/>" : "<p:cNvSpPr/>"); if (ph) { gb_s(b, "<p:nvPr><p:ph type=\""); gb_s(b, ph); gb_s(b, e->papel == PR_P_CUERPO2 ? "\" idx=\"2\"/></p:nvPr>" : e->papel == PR_P_CUERPO ? "\" idx=\"1\"/></p:nvPr>" : "\"/></p:nvPr>"); } else gb_s(b, "<p:nvPr/>"); gb_s(b, "</p:nvSpPr>"); }
        gb_s(b, "<p:spPr>");
        if (linea) { int64_t x0 = e->x, y0 = e->y, w = e->w, h = e->h; int vol = h < 0; if (vol) { y0 += h; h = -h; } xfrm(b, x0, y0, w, h, vol); }
        else xfrm(b, e->x, e->y, e->w, e->h, 0);
        gb_s(b, "<a:prstGeom prst=\""); gb_s(b, e->tipo == PR_E_FORMA ? prst(e->forma) : "rect"); gb_s(b, "\"><a:avLst/></a:prstGeom>");
        if (!linea) relleno(b, p, e->relleno, e->opacidad);
        if (linea) { gb_s(b, "<a:ln w=\""); gb_n(b, (int64_t)(e->grosor ? e->grosor : 4) * EMU); gb_s(b, "\">"); relleno(b, p, e->borde != PR_NADA ? e->borde : e->relleno != PR_NADA ? e->relleno : PR_C(PR_CT_ACENTO), e->opacidad); gb_s(b, "</a:ln>"); }
        else if (e->borde != PR_NADA) { gb_s(b, "<a:ln w=\""); gb_n(b, (int64_t)e->grosor * EMU); gb_s(b, "\">"); relleno(b, p, e->borde, e->opacidad); gb_s(b, "</a:ln>"); }
        else gb_s(b, "<a:ln><a:noFill/></a:ln>");
        sombra(b, e); gb_s(b, "</p:spPr>");
        if (linea) { gb_s(b, "</p:cxnSp>"); id++; continue; }
        cuerpo_texto(b, p, e); es_sp[k] = 1;
        gb_s(b, "</p:sp>"); id++;
    }
    patron_xml(b, p, d, &id, hay_logo, lw, lh);                           /* SOMA_639_PRES_PRO */
    gb_s(b, "</p:spTree></p:cSld><p:clrMapOvr><a:masterClrMapping/></p:clrMapOvr>");
    if (dp->trans != PR_T_CORTE) {
        const char *spd = dp->trans_ms <= 400 ? "fast" : dp->trans_ms <= 900 ? "med" : "slow";
        gb_s(b, "<p:transition spd=\""); gb_s(b, spd); gb_s(b, "\">");
        gb_s(b, dp->trans == PR_T_FUNDIDO ? "<p:fade/>" : dp->trans == PR_T_EMPUJA ? "<p:push dir=\"l\"/>" : dp->trans == PR_T_BARRIDO ? "<p:wipe dir=\"r\"/>" : "<p:zoom/>");
        gb_s(b, "</p:transition>");
    }
    anim_xml(b, dp, spid, es_sp);                                           /* SOMA_639_PRES_PRO */
    gb_s(b, "</p:sld>");
}
static void tema_xml(struct gb *b, const struct pr_pres *p, int notas)
{
    const struct pr_tema *t = pr_tema(p->tema);
    const char *mayor = t->fam_titulo == PR_FAM_SERIF ? "Times New Roman" : "Arial", *menor = t->fam_texto == PR_FAM_SERIF ? "Times New Roman" : "Arial";
    gb_s(b, XMLH); gb_s(b, "<a:theme xmlns:a=\"http://schemas.openxmlformats.org/drawingml/2006/main\" name=\"");
    gb_esc(b, notas ? "Notas" : t->nombre); gb_s(b, "\"><a:themeElements><a:clrScheme name=\""); gb_esc(b, t->nombre); gb_s(b, "\">");
    struct { const char *n; uint32_t c; } C[12] = { { "dk1", t->c[PR_CT_TITULO] }, { "lt1", t->c[PR_CT_FONDO] }, { "dk2", t->c[PR_CT_TEXTO] }, { "lt2", t->c[PR_CT_FONDO2] },
        { "accent1", t->c[PR_CT_ACENTO] }, { "accent2", t->c[PR_CT_ACENTO2] }, { "accent3", t->c[PR_CT_ACENTO3] }, { "accent4", t->c[PR_CT_SUAVE] },
        { "accent5", t->c[PR_CT_ACENTO] }, { "accent6", t->c[PR_CT_ACENTO2] }, { "hlink", t->c[PR_CT_ACENTO2] }, { "folHlink", t->c[PR_CT_SUAVE] } };
    if (notas) { C[0].c = 0x000000; C[1].c = 0xFFFFFF; C[2].c = 0x333333; C[3].c = 0xEEEEEE; }
    for (int k = 0; k < 12; k++) { gb_s(b, "<a:"); gb_s(b, C[k].n); gb_s(b, "><a:srgbClr val=\""); hex6(b, C[k].c); gb_s(b, "\"/></a:"); gb_s(b, C[k].n); gb_s(b, ">"); }
    gb_s(b, "</a:clrScheme><a:fontScheme name=\"SOMA\"><a:majorFont><a:latin typeface=\""); gb_s(b, mayor); gb_s(b, "\"/><a:ea typeface=\"\"/><a:cs typeface=\"\"/></a:majorFont><a:minorFont><a:latin typeface=\"");
    gb_s(b, menor); gb_s(b, "\"/><a:ea typeface=\"\"/><a:cs typeface=\"\"/></a:minorFont></a:fontScheme><a:fmtScheme name=\"SOMA\"><a:fillStyleLst>"
         "<a:solidFill><a:schemeClr val=\"phClr\"/></a:solidFill><a:solidFill><a:schemeClr val=\"phClr\"/></a:solidFill><a:solidFill><a:schemeClr val=\"phClr\"/></a:solidFill></a:fillStyleLst>"
         "<a:lnStyleLst><a:ln w=\"6350\"><a:solidFill><a:schemeClr val=\"phClr\"/></a:solidFill></a:ln><a:ln w=\"12700\"><a:solidFill><a:schemeClr val=\"phClr\"/></a:solidFill></a:ln><a:ln w=\"19050\"><a:solidFill><a:schemeClr val=\"phClr\"/></a:solidFill></a:ln></a:lnStyleLst>"
         "<a:effectStyleLst><a:effectStyle><a:effectLst/></a:effectStyle><a:effectStyle><a:effectLst/></a:effectStyle><a:effectStyle><a:effectLst/></a:effectStyle></a:effectStyleLst>"
         "<a:bgFillStyleLst><a:solidFill><a:schemeClr val=\"phClr\"/></a:solidFill><a:solidFill><a:schemeClr val=\"phClr\"/></a:solidFill><a:solidFill><a:schemeClr val=\"phClr\"/></a:solidFill></a:bgFillStyleLst>"
         "</a:fmtScheme></a:themeElements><a:objectDefaults/><a:extraClrSchemeLst/></a:theme>");
}
static const char CLRMAP[] = "<p:clrMap bg1=\"lt1\" tx1=\"dk1\" bg2=\"lt2\" tx2=\"dk2\" accent1=\"accent1\" accent2=\"accent2\" accent3=\"accent3\" accent4=\"accent4\" accent5=\"accent5\" accent6=\"accent6\" hlink=\"hlink\" folHlink=\"folHlink\"/>";
static const char SPTREE0[] = "<p:spTree><p:nvGrpSpPr><p:cNvPr id=\"1\" name=\"\"/><p:cNvGrpSpPr/><p:nvPr/></p:nvGrpSpPr><p:grpSpPr><a:xfrm><a:off x=\"0\" y=\"0\"/><a:ext cx=\"0\" cy=\"0\"/><a:chOff x=\"0\" y=\"0\"/><a:chExt cx=\"0\" cy=\"0\"/></a:xfrm></p:grpSpPr>";
static int pon(struct zw *z, const char *nombre, struct gb *b) { int r = b->err ? -1 : zw_pon(z, nombre, (const uint8_t *)b->p, b->n, 1); gb_libera(b); return r; }
static void nombre_n(char *o, const char *a, int n, const char *z) { uint32_t k = 0; while (*a) o[k++] = *a++; char t[12]; int m = 0; do { t[m++] = (char)('0' + n % 10); n /= 10; } while (n); while (m) o[k++] = t[--m]; while (*z) o[k++] = *z++; o[k] = 0; }

uint8_t *pr_escribe_pptx(const struct pr_pres *p, const struct pr_pptx_fuente *f, uint32_t *n)
{
    *n = 0;
    struct zw *z = zw_nuevo(); if (!z) return 0;
    int N = (int)p->n, hay_notas = 0, err = 0;
    for (int i = 0; i < N; i++) if (p->d[i].notas[0]) hay_notas = 1;
    int64_t cx = (int64_t)pr_ancho(p) * EMU, cy = (int64_t)PR_ALTO * EMU;
    /* las imagenes: cada ruta distinta una vez, en ppt/media */
    int nmed = 0;
    char (*rutas)[PR_RUTA] = (char (*)[PR_RUTA])hj_alloc((uint32_t)PR_RUTA * PR_MAX * 4u); char (*exts)[8] = (char (*)[8])hj_alloc(8u * PR_MAX * 4u);
    int (*medio)[PR_ELEM] = (int (*)[PR_ELEM])hj_alloc((uint32_t)sizeof(int) * PR_ELEM * PR_MAX);
    uint32_t (*tam)[PR_ELEM][2] = (uint32_t (*)[PR_ELEM][2])hj_alloc((uint32_t)sizeof(uint32_t) * 2 * PR_ELEM * PR_MAX);
    if (!medio || !tam || !rutas || !exts) { if (medio) hj_free(medio); if (tam) hj_free(tam); if (rutas) hj_free(rutas); if (exts) hj_free(exts); uint8_t *x = zw_cierra(z, n); if (x) hj_free(x); *n = 0; return 0; }
    for (int i = 0; i < N; i++) for (int k = 0; k < PR_ELEM; k++) { medio[i][k] = -1; tam[i][k][0] = tam[i][k][1] = 0; }
    for (int i = 0; i < N && !err; i++) for (int k = 0; k < p->d[i].nelem; k++) {
        const struct pr_elem *e = &p->d[i].e[k]; if (e->tipo != PR_E_IMAGEN || !e->ruta[0] || !f || !f->archivo) continue;
        int j = -1; for (int q = 0; q < nmed; q++) { const char *a = rutas[q], *b2 = e->ruta; while (*a && *a == *b2) { a++; b2++; } if (!*a && !*b2) { j = q; break; } }
        uint32_t bn = 0, w = 0, h = 0; char ext[8] = { 0 };
        const uint8_t *bytes = f->archivo(f->u, e->ruta, &bn, ext, &w, &h);
        if (!bytes) continue;
        tam[i][k][0] = w; tam[i][k][1] = h;
        if (j < 0 && nmed < PR_MAX * 4) {
            j = nmed++; uint32_t q = 0; while (e->ruta[q] && q + 1 < PR_RUTA) { rutas[j][q] = e->ruta[q]; q++; }
            rutas[j][q] = 0;
            for (q = 0; q < 7 && ext[q]; q++) { exts[j][q] = ext[q]; }
            exts[j][q] = 0;
            char nm[64]; nombre_n(nm, "ppt/media/imagen", j + 1, "."); uint32_t L = 0; while (nm[L]) L++; for (q = 0; exts[j][q] && L + 1 < sizeof nm; q++) nm[L++] = exts[j][q]; nm[L] = 0;
            if (zw_pon(z, nm, bytes, bn, 0) != 0) err = 1;              /* las imagenes ya van comprimidas */
        }
        if (f->suelta) f->suelta(f->u, bytes);
        medio[i][k] = j;
    }
    /* SOMA_639_PRES_PRO: el logo del patron, como una imagen mas */
    int mlogo = -1; uint32_t llw = 0, llh = 0;
    if (p->logo[0] && f && f->archivo && nmed < PR_MAX * 4) {
        uint32_t bn = 0; char ext[8] = { 0 }; const uint8_t *bytes = f->archivo(f->u, p->logo, &bn, ext, &llw, &llh);
        if (bytes) {
            int j = nmed++; uint32_t q = 0; while (p->logo[q] && q + 1 < PR_RUTA) { rutas[j][q] = p->logo[q]; q++; }
            rutas[j][q] = 0;
            for (q = 0; q < 7 && ext[q]; q++) exts[j][q] = ext[q];
            exts[j][q] = 0;
            char nm[64]; nombre_n(nm, "ppt/media/imagen", j + 1, "."); uint32_t L = 0; while (nm[L]) L++; for (q = 0; exts[j][q] && L + 1 < sizeof nm; q++) nm[L++] = exts[j][q]; nm[L] = 0;
            if (zw_pon(z, nm, bytes, bn, 0) != 0) err = 1; else mlogo = j;
            if (f->suelta) f->suelta(f->u, bytes);
        }
    }
    int ngraf = 0; for (int i = 0; i < N; i++) for (int k = 0; k < p->d[i].nelem; k++) if (p->d[i].e[k].tipo == PR_E_GRAFICO) ngraf++;
    struct gb b; b.p = 0; b.n = b.cap = 0; b.err = 0;
    /* [Content_Types].xml */
    gb_s(&b, XMLH); gb_s(&b, "<Types xmlns=\"http://schemas.openxmlformats.org/package/2006/content-types\"><Default Extension=\"rels\" ContentType=\"application/vnd.openxmlformats-package.relationships+xml\"/><Default Extension=\"xml\" ContentType=\"application/xml\"/>");
    { static const char *const EX[] = { "png", "jpg", "jpeg", "gif", "bmp", "webp", "svg", 0 }, *const CT[] = { "image/png", "image/jpeg", "image/jpeg", "image/gif", "image/bmp", "image/webp", "image/svg+xml" };
      for (int k = 0; EX[k]; k++) { int usa = 0; for (int q = 0; q < nmed; q++) { const char *a = exts[q], *c = EX[k]; while (*a && *a == *c) { a++; c++; } if (!*a && !*c) usa = 1; }
          if (usa) { gb_s(&b, "<Default Extension=\""); gb_s(&b, EX[k]); gb_s(&b, "\" ContentType=\""); gb_s(&b, CT[k]); gb_s(&b, "\"/>"); } } }
    gb_s(&b, "<Override PartName=\"/ppt/presentation.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.presentationml.presentation.main+xml\"/>"
              "<Override PartName=\"/ppt/slideMasters/slideMaster1.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.presentationml.slideMaster+xml\"/>"
              "<Override PartName=\"/ppt/slideLayouts/slideLayout1.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.presentationml.slideLayout+xml\"/>"
              "<Override PartName=\"/ppt/theme/theme1.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.theme+xml\"/>"
              "<Override PartName=\"/docProps/core.xml\" ContentType=\"application/vnd.openxmlformats-package.core-properties+xml\"/>"
              "<Override PartName=\"/docProps/app.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.extended-properties+xml\"/>");
    if (hay_notas) gb_s(&b, "<Override PartName=\"/ppt/notesMasters/notesMaster1.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.presentationml.notesMaster+xml\"/><Override PartName=\"/ppt/theme/theme2.xml\" ContentType=\"application/vnd.openxmlformats-officedocument.theme+xml\"/>");
    for (int i = 0; i < N; i++) {
        gb_s(&b, "<Override PartName=\"/ppt/slides/slide"); gb_n(&b, i + 1); gb_s(&b, ".xml\" ContentType=\"application/vnd.openxmlformats-officedocument.presentationml.slide+xml\"/>");
        if (p->d[i].notas[0]) { gb_s(&b, "<Override PartName=\"/ppt/notesSlides/notesSlide"); gb_n(&b, i + 1); gb_s(&b, ".xml\" ContentType=\"application/vnd.openxmlformats-officedocument.presentationml.notesSlide+xml\"/>"); }
    }
    for (int g = 0; g < ngraf; g++) { gb_s(&b, "<Override PartName=\"/ppt/charts/chart"); gb_n(&b, g + 1); gb_s(&b, ".xml\" ContentType=\"application/vnd.openxmlformats-officedocument.drawingml.chart+xml\"/>"); }   /* SOMA_639 */
    gb_s(&b, "</Types>"); if (pon(z, "[Content_Types].xml", &b)) err = 1;
    gb_s(&b, XMLH); gb_s(&b, "<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\"><Relationship Id=\"rId1\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument\" Target=\"ppt/presentation.xml\"/>"
              "<Relationship Id=\"rId2\" Type=\"http://schemas.openxmlformats.org/package/2006/relationships/metadata/core-properties\" Target=\"docProps/core.xml\"/><Relationship Id=\"rId3\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/extended-properties\" Target=\"docProps/app.xml\"/></Relationships>");
    if (pon(z, "_rels/.rels", &b)) err = 1;
    gb_s(&b, XMLH); gb_s(&b, "<cp:coreProperties xmlns:cp=\"http://schemas.openxmlformats.org/package/2006/metadata/core-properties\" xmlns:dc=\"http://purl.org/dc/elements/1.1/\" xmlns:dcterms=\"http://purl.org/dc/terms/\" xmlns:xsi=\"http://www.w3.org/2001/XMLSchema-instance\"><dc:title>");
    gb_esc(&b, p->nombre); gb_s(&b, "</dc:title><dc:creator>SOMA</dc:creator></cp:coreProperties>"); if (pon(z, "docProps/core.xml", &b)) err = 1;
    gb_s(&b, XMLH); gb_s(&b, "<Properties xmlns=\"http://schemas.openxmlformats.org/officeDocument/2006/extended-properties\"><Application>SOMA Presentaciones</Application><Slides>"); gb_n(&b, N); gb_s(&b, "</Slides></Properties>");
    if (pon(z, "docProps/app.xml", &b)) err = 1;
    /* presentation.xml y sus relaciones: rId1 el maestro, rId2 el tema, rId3.. las diapositivas, y la de notas al final */
    gb_s(&b, XMLH); gb_s(&b, "<p:presentation "); gb_s(&b, NS); gb_s(&b, " saveSubsetFonts=\"1\"><p:sldMasterIdLst><p:sldMasterId id=\"2147483648\" r:id=\"rId1\"/></p:sldMasterIdLst>");
    if (hay_notas) { gb_s(&b, "<p:notesMasterIdLst><p:notesMasterId r:id=\"rId"); gb_n(&b, N + 3); gb_s(&b, "\"/></p:notesMasterIdLst>"); }
    gb_s(&b, "<p:sldIdLst>"); for (int i = 0; i < N; i++) { gb_s(&b, "<p:sldId id=\""); gb_n(&b, 256 + i); gb_s(&b, "\" r:id=\"rId"); gb_n(&b, i + 3); gb_s(&b, "\"/>"); } gb_s(&b, "</p:sldIdLst>");
    gb_s(&b, "<p:sldSz cx=\""); gb_n(&b, cx); gb_s(&b, "\" cy=\""); gb_n(&b, cy); gb_s(&b, "\"/><p:notesSz cx=\"6858000\" cy=\"9144000\"/><p:defaultTextStyle/></p:presentation>");
    if (pon(z, "ppt/presentation.xml", &b)) err = 1;
    gb_s(&b, XMLH); gb_s(&b, "<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\"><Relationship Id=\"rId1\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/slideMaster\" Target=\"slideMasters/slideMaster1.xml\"/>"
              "<Relationship Id=\"rId2\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/theme\" Target=\"theme/theme1.xml\"/>");
    for (int i = 0; i < N; i++) { gb_s(&b, "<Relationship Id=\"rId"); gb_n(&b, i + 3); gb_s(&b, "\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/slide\" Target=\"slides/slide"); gb_n(&b, i + 1); gb_s(&b, ".xml\"/>"); }
    if (hay_notas) { gb_s(&b, "<Relationship Id=\"rId"); gb_n(&b, N + 3); gb_s(&b, "\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/notesMaster\" Target=\"notesMasters/notesMaster1.xml\"/>"); }
    gb_s(&b, "</Relationships>"); if (pon(z, "ppt/_rels/presentation.xml.rels", &b)) err = 1;
    /* tema, maestro y diseno (uno: cada diapositiva lleva lo suyo) */
    tema_xml(&b, p, 0); if (pon(z, "ppt/theme/theme1.xml", &b)) err = 1;
    gb_s(&b, XMLH); gb_s(&b, "<p:sldMaster "); gb_s(&b, NS); gb_s(&b, "><p:cSld><p:bg><p:bgRef idx=\"1001\"><a:schemeClr val=\"bg1\"/></p:bgRef></p:bg>"); gb_s(&b, SPTREE0); gb_s(&b, "</p:spTree></p:cSld>");
    gb_s(&b, CLRMAP); gb_s(&b, "<p:sldLayoutIdLst><p:sldLayoutId id=\"2147483649\" r:id=\"rId1\"/></p:sldLayoutIdLst><p:txStyles><p:titleStyle><a:lvl1pPr><a:defRPr sz=\"4400\"><a:solidFill><a:schemeClr val=\"tx1\"/></a:solidFill><a:latin typeface=\"+mj-lt\"/></a:defRPr></a:lvl1pPr></p:titleStyle>"
              "<p:bodyStyle><a:lvl1pPr><a:defRPr sz=\"2800\"><a:solidFill><a:schemeClr val=\"tx2\"/></a:solidFill><a:latin typeface=\"+mn-lt\"/></a:defRPr></a:lvl1pPr></p:bodyStyle><p:otherStyle><a:lvl1pPr><a:defRPr sz=\"1800\"/></a:lvl1pPr></p:otherStyle></p:txStyles></p:sldMaster>");
    if (pon(z, "ppt/slideMasters/slideMaster1.xml", &b)) err = 1;
    gb_s(&b, XMLH); gb_s(&b, "<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\"><Relationship Id=\"rId1\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/slideLayout\" Target=\"../slideLayouts/slideLayout1.xml\"/>"
              "<Relationship Id=\"rId2\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/theme\" Target=\"../theme/theme1.xml\"/></Relationships>");
    if (pon(z, "ppt/slideMasters/_rels/slideMaster1.xml.rels", &b)) err = 1;
    gb_s(&b, XMLH); gb_s(&b, "<p:sldLayout "); gb_s(&b, NS); gb_s(&b, " type=\"blank\" preserve=\"1\"><p:cSld name=\"SOMA\">"); gb_s(&b, SPTREE0); gb_s(&b, "</p:spTree></p:cSld><p:clrMapOvr><a:masterClrMapping/></p:clrMapOvr></p:sldLayout>");
    if (pon(z, "ppt/slideLayouts/slideLayout1.xml", &b)) err = 1;
    gb_s(&b, XMLH); gb_s(&b, "<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\"><Relationship Id=\"rId1\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/slideMaster\" Target=\"../slideMasters/slideMaster1.xml\"/></Relationships>");
    if (pon(z, "ppt/slideLayouts/_rels/slideLayout1.xml.rels", &b)) err = 1;
    if (hay_notas) {
        tema_xml(&b, p, 1); if (pon(z, "ppt/theme/theme2.xml", &b)) err = 1;
        gb_s(&b, XMLH); gb_s(&b, "<p:notesMaster "); gb_s(&b, NS); gb_s(&b, "><p:cSld><p:bg><p:bgRef idx=\"1001\"><a:schemeClr val=\"bg1\"/></p:bgRef></p:bg>"); gb_s(&b, SPTREE0); gb_s(&b, "</p:spTree></p:cSld>"); gb_s(&b, CLRMAP); gb_s(&b, "</p:notesMaster>");
        if (pon(z, "ppt/notesMasters/notesMaster1.xml", &b)) err = 1;
        gb_s(&b, XMLH); gb_s(&b, "<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\"><Relationship Id=\"rId1\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/theme\" Target=\"../theme/theme2.xml\"/></Relationships>");
        if (pon(z, "ppt/notesMasters/_rels/notesMaster1.xml.rels", &b)) err = 1;
    }
    int gn = 0;                                                             /* SOMA_639: los graficos, numerados en orden */
    for (int i = 0; i < N && !err; i++) {
        char nm[64];
        int g0 = gn;
        diapo_xml(&b, p, i, medio[i], (const uint32_t (*)[2])tam[i], mlogo >= 0, llw, llh); nombre_n(nm, "ppt/slides/slide", i + 1, ".xml"); if (pon(z, nm, &b)) err = 1;
        for (int k = 0; k < p->d[i].nelem && !err; k++) if (p->d[i].e[k].tipo == PR_E_GRAFICO) { grafico_parte(&b, p, &p->d[i].e[k]); nombre_n(nm, "ppt/charts/chart", ++gn, ".xml"); if (pon(z, nm, &b)) err = 1; }
        gb_s(&b, XMLH); gb_s(&b, "<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\"><Relationship Id=\"rId1\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/slideLayout\" Target=\"../slideLayouts/slideLayout1.xml\"/>");
        int ri = 0;
        for (int k = 0; k < p->d[i].nelem; k++) {
            const struct pr_elem *e = &p->d[i].e[k]; if (e->tipo != PR_E_IMAGEN || !e->ruta[0] || medio[i][k] < 0) continue;
            gb_s(&b, "<Relationship Id=\"rIdI"); gb_n(&b, ++ri); gb_s(&b, "\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/image\" Target=\"../media/imagen"); gb_n(&b, medio[i][k] + 1); gb_c(&b, '.'); gb_s(&b, exts[medio[i][k]]); gb_s(&b, "\"/>");
        }
        { int rc = 0; for (int k = 0; k < p->d[i].nelem; k++) if (p->d[i].e[k].tipo == PR_E_GRAFICO) {   /* SOMA_639 */
            gb_s(&b, "<Relationship Id=\"rIdC"); gb_n(&b, ++rc); gb_s(&b, "\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/chart\" Target=\"../charts/chart"); gb_n(&b, g0 + rc); gb_s(&b, ".xml\"/>"); } }
        if (mlogo >= 0 && p->d[i].diseno != PR_D_PORTADA) { gb_s(&b, "<Relationship Id=\"rIdL\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/image\" Target=\"../media/imagen"); gb_n(&b, mlogo + 1); gb_c(&b, '.'); gb_s(&b, exts[mlogo]); gb_s(&b, "\"/>"); }
        if (p->d[i].notas[0]) { gb_s(&b, "<Relationship Id=\"rIdN\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/notesSlide\" Target=\"../notesSlides/notesSlide"); gb_n(&b, i + 1); gb_s(&b, ".xml\"/>"); }
        gb_s(&b, "</Relationships>"); nombre_n(nm, "ppt/slides/_rels/slide", i + 1, ".xml.rels"); if (pon(z, nm, &b)) err = 1;
        if (p->d[i].notas[0]) {
            gb_s(&b, XMLH); gb_s(&b, "<p:notes "); gb_s(&b, NS); gb_s(&b, "><p:cSld>"); gb_s(&b, SPTREE0);
            gb_s(&b, "<p:sp><p:nvSpPr><p:cNvPr id=\"2\" name=\"Notas\"/><p:cNvSpPr/><p:nvPr><p:ph type=\"body\" idx=\"1\"/></p:nvPr></p:nvSpPr><p:spPr><a:xfrm><a:off x=\"685800\" y=\"4400550\"/><a:ext cx=\"5486400\" cy=\"3600450\"/></a:xfrm></p:spPr><p:txBody><a:bodyPr/><a:lstStyle/>");
            const char *t = p->d[i].notas;
            while (*t) { const char *fn = t; while (*fn && *fn != '\n') fn++; char tmp[PR_NOTAS]; uint32_t k = 0; for (const char *c = t; c < fn && k + 1 < sizeof tmp; c++) tmp[k++] = *c; tmp[k] = 0;
                gb_s(&b, "<a:p><a:r><a:rPr lang=\"es-ES\" dirty=\"0\"/><a:t>"); gb_esc(&b, tmp); gb_s(&b, "</a:t></a:r></a:p>"); t = *fn ? fn + 1 : fn; }
            gb_s(&b, "</p:txBody></p:sp></p:spTree></p:cSld><p:clrMapOvr><a:masterClrMapping/></p:clrMapOvr></p:notes>");
            nombre_n(nm, "ppt/notesSlides/notesSlide", i + 1, ".xml"); if (pon(z, nm, &b)) err = 1;
            gb_s(&b, XMLH); gb_s(&b, "<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\"><Relationship Id=\"rId1\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/notesMaster\" Target=\"../notesMasters/notesMaster1.xml\"/>"
                      "<Relationship Id=\"rId2\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/slide\" Target=\"../slides/slide"); gb_n(&b, i + 1); gb_s(&b, ".xml\"/></Relationships>");
            nombre_n(nm, "ppt/notesSlides/_rels/notesSlide", i + 1, ".xml.rels"); if (pon(z, nm, &b)) err = 1;
        }
    }
    hj_free(medio); hj_free(tam); hj_free(rutas); hj_free(exts);
    uint8_t *r = zw_cierra(z, n);
    if (err && r) { hj_free(r); r = 0; *n = 0; }
    return r;
}
