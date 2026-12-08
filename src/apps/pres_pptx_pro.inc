/* SOMA_639_PRES_PRO: tablas (a:tbl), graficos (partes de grafico de DrawingML: barras, columnas, lineas, tarta y anillo, con los
 * datos dentro de la parte, sin libro de Excel), el patron (logo, pie y numero de diapositiva como formas "SOMA-logo", "SOMA-pie" y
 * "SOMA-numero") y las animaciones de entrada (p:timing: una pulsacion por paso). Se incluye en pres_pptx.c. */

static void num_xml(struct gb *b, int64_t v)                            /* centesimas -> "12.5" */
{
    if (v < 0) { gb_c(b, '-'); v = -v; }
    gb_n(b, v / 100); int64_t f = v % 100;
    if (f) { gb_c(b, '.'); gb_c(b, (char)('0' + f / 10)); if (f % 10) gb_c(b, (char)('0' + f % 10)); }
}
static void celda_txt(const char *t, int f, int c, char *o, uint32_t cap) { pr_celda(t, f, c, o, cap); }
static uint32_t lum_(uint32_t c) { return (((c >> 16) & 255) * 299 + ((c >> 8) & 255) * 587 + (c & 255) * 114) / 1000; }

/* ---- tabla */
static void tabla_xml(struct gb *b, const struct pr_pres *p, const struct pr_elem *e, int id)
{
    int nf = 0, nc = 0; pr_celdas(e->texto, &nf, &nc); if (nf < 1) nf = 1; if (nc < 1) nc = 1;
    const struct pr_tema *tm = pr_tema(p->tema);
    uint32_t txt = pr_color(p, e->color), cab = e->relleno != PR_NADA ? pr_color(p, e->relleno) : tm->c[PR_CT_ACENTO];
    uint32_t lin = e->borde != PR_NADA ? pr_color(p, e->borde) : PR_NADA, cab_txt = lum_(cab) > 150 ? 0x111827 : 0xFFFFFF;
    int st = e->forma, fh = e->h / nf, cw = e->w / nc;
    int tam = e->tam; if (tam > fh * 55 / 100) tam = fh * 55 / 100;
    if (tam < 6) tam = 6;
    gb_s(b, "<p:graphicFrame><p:nvGraphicFramePr><p:cNvPr id=\""); gb_n(b, id); gb_s(b, "\" name=\"Tabla "); gb_n(b, id);
    gb_s(b, "\"/><p:cNvGraphicFramePr><a:graphicFrameLocks noGrp=\"1\"/></p:cNvGraphicFramePr><p:nvPr/></p:nvGraphicFramePr><p:xfrm><a:off x=\"");
    gb_n(b, (int64_t)e->x * EMU); gb_s(b, "\" y=\""); gb_n(b, (int64_t)e->y * EMU); gb_s(b, "\"/><a:ext cx=\""); gb_n(b, (int64_t)cw * nc * EMU); gb_s(b, "\" cy=\""); gb_n(b, (int64_t)fh * nf * EMU);
    gb_s(b, "\"/></p:xfrm><a:graphic><a:graphicData uri=\"http://schemas.openxmlformats.org/drawingml/2006/table\"><a:tbl><a:tblPr");
    if (st & PR_TB_CABECERA) gb_s(b, " firstRow=\"1\"");
    if (st & PR_TB_BANDAS) gb_s(b, " bandRow=\"1\"");
    if (st & PR_TB_COL1) gb_s(b, " firstCol=\"1\"");
    gb_s(b, "/><a:tblGrid>"); for (int c = 0; c < nc; c++) { gb_s(b, "<a:gridCol w=\""); gb_n(b, (int64_t)cw * EMU); gb_s(b, "\"/>"); } gb_s(b, "</a:tblGrid>");
    for (int f = 0; f < nf; f++) {
        int es_cab = f == 0 && (st & PR_TB_CABECERA), banda = !es_cab && (st & PR_TB_BANDAS) && ((f - ((st & PR_TB_CABECERA) ? 1 : 0)) & 1);
        gb_s(b, "<a:tr h=\""); gb_n(b, (int64_t)fh * EMU); gb_s(b, "\">");
        for (int c = 0; c < nc; c++) {
            char t[PR_TEXTO]; celda_txt(e->texto, f, c, t, sizeof t); int64_t v; int numero = !es_cab && pr_num(t, &v);
            int negrita = es_cab || (c == 0 && (st & PR_TB_COL1));
            gb_s(b, "<a:tc><a:txBody><a:bodyPr/><a:lstStyle/><a:p><a:pPr algn=\""); gb_s(b, es_cab ? "ctr" : numero ? "r" : "l"); gb_s(b, "\"/>");
            if (t[0]) { gb_s(b, "<a:r><a:rPr lang=\"es-ES\" sz=\""); gb_n(b, tam * 50); gb_s(b, negrita ? "\" b=\"1\" dirty=\"0\"><a:solidFill>" : "\" dirty=\"0\"><a:solidFill>");
                color(b, es_cab ? cab_txt : txt, 100); gb_s(b, "</a:solidFill><a:latin typeface=\""); gb_s(b, letra(p, e)); gb_s(b, "\"/></a:rPr><a:t>"); gb_esc(b, t); gb_s(b, "</a:t></a:r>"); }
            gb_s(b, "<a:endParaRPr lang=\"es-ES\" sz=\""); gb_n(b, tam * 50); gb_s(b, "\" dirty=\"0\"/></a:p></a:txBody><a:tcPr marL=\""); gb_n(b, (int64_t)tam * 6 / 10 * EMU);
            gb_s(b, "\" marR=\""); gb_n(b, (int64_t)tam * 6 / 10 * EMU); gb_s(b, "\" anchor=\"ctr\">");
            static const char *const LADO[4] = { "lnL", "lnR", "lnT", "lnB" };
            for (int k = 0; k < 4; k++) {                                 /* las lineas como las dibuja SOMA */
                uint32_t lc; int alfa = 100, hay;
                if (lin != PR_NADA) { hay = 1; lc = lin; }
                else { hay = (k == 3 && (f + 1 < nf || 1)) || (k == 2 && f > 0); lc = (k == 3 && (f == 0 && es_cab)) || (k == 3 && f == nf - 1) ? cab : txt; alfa = lc == txt ? 16 : 100; }
                gb_s(b, "<a:"); gb_s(b, LADO[k]); gb_s(b, " w=\""); gb_n(b, hay ? 2 * EMU : 0); gb_s(b, "\">");
                if (hay) { gb_s(b, "<a:solidFill>"); color(b, lc, alfa); gb_s(b, "</a:solidFill>"); } else gb_s(b, "<a:noFill/>");
                gb_s(b, "</a:"); gb_s(b, LADO[k]); gb_s(b, ">");
            }
            if (es_cab) { gb_s(b, "<a:solidFill>"); color(b, cab, 100); gb_s(b, "</a:solidFill>"); }
            else if (banda) { gb_s(b, "<a:solidFill>"); color(b, txt, 6); gb_s(b, "</a:solidFill>"); }
            else gb_s(b, "<a:noFill/>");
            gb_s(b, "</a:tcPr></a:tc>");
        }
        gb_s(b, "</a:tr>");
    }
    gb_s(b, "</a:tbl></a:graphicData></a:graphic></p:graphicFrame>");
}

/* ---- grafico: el marco en la diapositiva (rId "rIdC<n>") y su parte */
static void grafico_marco(struct gb *b, const struct pr_elem *e, int id, int rc)
{
    gb_s(b, "<p:graphicFrame><p:nvGraphicFramePr><p:cNvPr id=\""); gb_n(b, id); gb_s(b, "\" name=\"Gr\xc3\xa1" "fico "); gb_n(b, id);
    gb_s(b, "\"/><p:cNvGraphicFramePr/><p:nvPr/></p:nvGraphicFramePr><p:xfrm><a:off x=\""); gb_n(b, (int64_t)e->x * EMU); gb_s(b, "\" y=\""); gb_n(b, (int64_t)e->y * EMU);
    gb_s(b, "\"/><a:ext cx=\""); gb_n(b, (int64_t)e->w * EMU); gb_s(b, "\" cy=\""); gb_n(b, (int64_t)(e->h > 0 ? e->h : 1) * EMU);
    gb_s(b, "\"/></p:xfrm><a:graphic><a:graphicData uri=\"http://schemas.openxmlformats.org/drawingml/2006/chart\"><c:chart xmlns:c=\"http://schemas.openxmlformats.org/drawingml/2006/chart\" r:id=\"rIdC");
    gb_n(b, rc); gb_s(b, "\"/></a:graphicData></a:graphic></p:graphicFrame>");
}
static void txpr(struct gb *b, int sz, uint32_t col, const char *letra_)
{
    gb_s(b, "<c:txPr><a:bodyPr/><a:lstStyle/><a:p><a:pPr><a:defRPr sz=\""); gb_n(b, sz); gb_s(b, "\"><a:solidFill>"); color(b, col, 100);
    gb_s(b, "</a:solidFill><a:latin typeface=\""); gb_s(b, letra_); gb_s(b, "\"/></a:defRPr></a:pPr><a:endParaRPr lang=\"es-ES\"/></a:p></c:txPr>");
}
static void col_letra(struct gb *b, int c)                              /* 0 -> A */
{
    if (c >= 26) gb_c(b, (char)('A' + c / 26 - 1));
    gb_c(b, (char)('A' + c % 26));
}
static void grafico_parte(struct gb *b, const struct pr_pres *p, const struct pr_elem *e)
{
    int nf = 0, nc = 0; pr_celdas(e->texto, &nf, &nc);
    int ns = nc - 1, nk = nf - 1, tipo = e->forma < PR_G_N ? e->forma : 0, tarta = tipo == PR_G_TARTA || tipo == PR_G_ANILLO;
    if (ns < 1) ns = 1;
    if (nk < 1) nk = 1;
    if (tarta) ns = 1;
    const struct pr_tema *tm = pr_tema(p->tema); uint32_t txt = pr_color(p, e->color);
    static const uint32_t MAS[4] = { 0x8B5CF6, 0x14B8A6, 0xEF4444, 0x84CC16 };
    uint32_t cols[PR_TAB_FIL];
    for (int k = 0; k < PR_TAB_FIL; k++) { uint32_t c = k == 0 ? tm->c[PR_CT_ACENTO] : k == 1 ? tm->c[PR_CT_ACENTO2] : k == 2 ? tm->c[PR_CT_ACENTO3] : MAS[(k - 3) & 3];
        if (k < 3 && (lum_(c) > 235 || (k && c == tm->c[PR_CT_ACENTO]))) c = MAS[k];
        cols[k] = c; }                                                    /* los mismos colores que en SOMA */
    int sz = e->tam * 50; const char *lt = letra(p, e);
    gb_s(b, XMLH); gb_s(b, "<c:chartSpace xmlns:c=\"http://schemas.openxmlformats.org/drawingml/2006/chart\" xmlns:a=\"http://schemas.openxmlformats.org/drawingml/2006/main\" xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\">"
              "<c:lang val=\"es-ES\"/><c:roundedCorners val=\"0\"/><c:chart><c:autoTitleDeleted val=\"1\"/><c:plotArea><c:layout/>");
    gb_s(b, tipo == PR_G_LINEAS ? "<c:lineChart><c:grouping val=\"standard\"/><c:varyColors val=\"0\"/>" : tipo == PR_G_TARTA ? "<c:pieChart><c:varyColors val=\"1\"/>" : tipo == PR_G_ANILLO ? "<c:doughnutChart><c:varyColors val=\"1\"/>"
             : tipo == PR_G_BARRAS ? "<c:barChart><c:barDir val=\"bar\"/><c:grouping val=\"clustered\"/><c:varyColors val=\"0\"/>" : "<c:barChart><c:barDir val=\"col\"/><c:grouping val=\"clustered\"/><c:varyColors val=\"0\"/>");
    for (int s = 0; s < ns; s++) {
        char t[PR_TEXTO];
        gb_s(b, "<c:ser><c:idx val=\""); gb_n(b, s); gb_s(b, "\"/><c:order val=\""); gb_n(b, s); gb_s(b, "\"/><c:tx><c:strRef><c:f>Hoja1!$"); col_letra(b, s + 1); gb_s(b, "$1</c:f><c:strCache><c:ptCount val=\"1\"/><c:pt idx=\"0\"><c:v>");
        celda_txt(e->texto, 0, s + 1, t, sizeof t); gb_esc(b, t[0] ? t : "Serie"); gb_s(b, "</c:v></c:pt></c:strCache></c:strRef></c:tx>");
        if (!tarta) {
            gb_s(b, "<c:spPr>");
            if (tipo == PR_G_LINEAS) { gb_s(b, "<a:ln w=\"38100\" cap=\"rnd\"><a:solidFill>"); color(b, cols[s], 100); gb_s(b, "</a:solidFill><a:round/></a:ln>"); }
            else { gb_s(b, "<a:solidFill>"); color(b, cols[s], 100); gb_s(b, "</a:solidFill>"); }
            gb_s(b, "</c:spPr>");
        }
        if (tipo == PR_G_LINEAS) { gb_s(b, "<c:marker><c:symbol val=\"circle\"/><c:size val=\"8\"/><c:spPr><a:solidFill>"); color(b, cols[s], 100); gb_s(b, "</a:solidFill><a:ln><a:noFill/></a:ln></c:spPr></c:marker>"); }
        if (!tarta && tipo != PR_G_LINEAS) gb_s(b, "<c:invertIfNegative val=\"0\"/>");
        if (tarta) for (int k = 0; k < nk; k++) { gb_s(b, "<c:dPt><c:idx val=\""); gb_n(b, k); gb_s(b, "\"/><c:bubble3D val=\"0\"/><c:spPr><a:solidFill>"); color(b, cols[k % PR_TAB_FIL], 100);
            gb_s(b, "</a:solidFill><a:ln w=\"19050\"><a:solidFill>"); color(b, tm->c[PR_CT_FONDO], 100); gb_s(b, "</a:solidFill></a:ln></c:spPr></c:dPt>"); }
        if ((e->flags & PR_NUMERADA) || tarta) {
            gb_s(b, "<c:dLbls>"); if (tarta) { gb_s(b, "<c:spPr><a:noFill/><a:ln><a:noFill/></a:ln></c:spPr>"); txpr(b, sz, 0xFFFFFF, lt); } else txpr(b, sz * 85 / 100, txt, lt);
            if (!tarta) gb_s(b, tipo == PR_G_LINEAS ? "<c:dLblPos val=\"t\"/>" : "<c:dLblPos val=\"outEnd\"/>");
            gb_s(b, "<c:showLegendKey val=\"0\"/><c:showVal val=\""); gb_s(b, (e->flags & PR_NUMERADA) ? "1" : "0"); gb_s(b, "\"/><c:showCatName val=\"0\"/><c:showSerName val=\"0\"/><c:showPercent val=\"");
            gb_s(b, tarta && !(e->flags & PR_NUMERADA) ? "1" : "0"); gb_s(b, "\"/><c:showBubbleSize val=\"0\"/></c:dLbls>");
        }
        gb_s(b, "<c:cat><c:strRef><c:f>Hoja1!$A$2:$A$"); gb_n(b, nk + 1); gb_s(b, "</c:f><c:strCache><c:ptCount val=\""); gb_n(b, nk); gb_s(b, "\"/>");
        for (int k = 0; k < nk; k++) { celda_txt(e->texto, k + 1, 0, t, sizeof t); gb_s(b, "<c:pt idx=\""); gb_n(b, k); gb_s(b, "\"><c:v>"); gb_esc(b, t); gb_s(b, "</c:v></c:pt>"); }
        gb_s(b, "</c:strCache></c:strRef></c:cat><c:val><c:numRef><c:f>Hoja1!$"); col_letra(b, s + 1); gb_s(b, "$2:$"); col_letra(b, s + 1); gb_c(b, '$'); gb_n(b, nk + 1);
        gb_s(b, "</c:f><c:numCache><c:formatCode>General</c:formatCode><c:ptCount val=\""); gb_n(b, nk); gb_s(b, "\"/>");
        for (int k = 0; k < nk; k++) { int64_t v; celda_txt(e->texto, k + 1, s + 1, t, sizeof t); if (!pr_num(t, &v)) continue; gb_s(b, "<c:pt idx=\""); gb_n(b, k); gb_s(b, "\"><c:v>"); num_xml(b, v); gb_s(b, "</c:v></c:pt>"); }
        gb_s(b, "</c:numCache></c:numRef></c:val>");
        if (tipo == PR_G_LINEAS) gb_s(b, "<c:smooth val=\"0\"/>");
        gb_s(b, "</c:ser>");
    }
    if (tipo == PR_G_LINEAS) gb_s(b, "<c:marker val=\"1\"/><c:axId val=\"5001\"/><c:axId val=\"5002\"/></c:lineChart>");
    else if (tipo == PR_G_TARTA) gb_s(b, "<c:firstSliceAng val=\"0\"/></c:pieChart>");
    else if (tipo == PR_G_ANILLO) gb_s(b, "<c:firstSliceAng val=\"0\"/><c:holeSize val=\"55\"/></c:doughnutChart>");
    else gb_s(b, "<c:gapWidth val=\"40\"/><c:axId val=\"5001\"/><c:axId val=\"5002\"/></c:barChart>");
    if (!tarta) {
        int barras = tipo == PR_G_BARRAS;
        gb_s(b, "<c:catAx><c:axId val=\"5001\"/><c:scaling><c:orientation val=\""); gb_s(b, barras ? "maxMin" : "minMax"); gb_s(b, "\"/></c:scaling><c:delete val=\"0\"/><c:axPos val=\""); gb_s(b, barras ? "l" : "b");
        gb_s(b, "\"/><c:numFmt formatCode=\"General\" sourceLinked=\"0\"/><c:majorTickMark val=\"none\"/><c:minorTickMark val=\"none\"/><c:tickLblPos val=\"low\"/><c:spPr><a:ln w=\"9525\"><a:solidFill>");
        color(b, tm->c[PR_CT_SUAVE], 100); gb_s(b, "</a:solidFill></a:ln></c:spPr>"); txpr(b, sz, txt, lt);
        gb_s(b, "<c:crossAx val=\"5002\"/><c:crosses val=\"autoZero\"/><c:auto val=\"1\"/><c:lblAlgn val=\"ctr\"/><c:lblOffset val=\"100\"/><c:noMultiLvlLbl val=\"0\"/></c:catAx>");
        gb_s(b, "<c:valAx><c:axId val=\"5002\"/><c:scaling><c:orientation val=\"minMax\"/></c:scaling><c:delete val=\"0\"/><c:axPos val=\""); gb_s(b, barras ? "b" : "l");
        gb_s(b, "\"/><c:majorGridlines><c:spPr><a:ln w=\"9525\"><a:solidFill>"); color(b, tm->c[PR_CT_SUAVE], 25); gb_s(b, "</a:solidFill></a:ln></c:spPr></c:majorGridlines>");
        gb_s(b, "<c:numFmt formatCode=\"General\" sourceLinked=\"0\"/><c:majorTickMark val=\"none\"/><c:minorTickMark val=\"none\"/><c:tickLblPos val=\"nextTo\"/><c:spPr><a:ln><a:noFill/></a:ln></c:spPr>");
        txpr(b, sz * 85 / 100, tm->c[PR_CT_SUAVE], lt);
        gb_s(b, "<c:crossAx val=\"5001\"/><c:crosses val=\""); gb_s(b, barras ? "max" : "autoZero"); gb_s(b, "\"/><c:crossBetween val=\"between\"/></c:valAx>");
    }
    gb_s(b, "<c:spPr><a:noFill/><a:ln><a:noFill/></a:ln></c:spPr></c:plotArea>");
    if (ns > 1 || tarta) { gb_s(b, "<c:legend><c:legendPos val=\"b\"/><c:overlay val=\"0\"/>"); txpr(b, sz, txt, lt); gb_s(b, "</c:legend>"); }
    gb_s(b, "<c:plotVisOnly val=\"1\"/><c:dispBlanksAs val=\"gap\"/></c:chart><c:spPr><a:noFill/><a:ln><a:noFill/></a:ln></c:spPr>");
    txpr(b, sz, txt, lt); gb_s(b, "</c:chartSpace>");
}

/* ---- el patron: logo (rIdL), pie y numero; no en la portada */
static void patron_xml(struct gb *b, const struct pr_pres *p, int d, int *id, int hay_logo, uint32_t lw, uint32_t lh)
{
    const struct pr_diapo *dp = &p->d[d]; if (dp->diseno == PR_D_PORTADA) return;
    const struct pr_tema *tm = pr_tema(p->tema); int CW = pr_ancho(p), m = CW >= 1900 ? 120 : 96, y = PR_ALTO - 62, alto = 40, x = m;
    if (hay_logo && lw && lh) {
        int w = (int)((int64_t)alto * lw / lh); if (w > alto * 4) w = alto * 4;
        gb_s(b, "<p:pic><p:nvPicPr><p:cNvPr id=\""); gb_n(b, *id); gb_s(b, "\" name=\"SOMA-logo\"/><p:cNvPicPr><a:picLocks noChangeAspect=\"1\"/></p:cNvPicPr><p:nvPr userDrawn=\"1\"/></p:nvPicPr><p:blipFill><a:blip r:embed=\"rIdL\"/><a:stretch><a:fillRect/></a:stretch></p:blipFill><p:spPr>");
        xfrm(b, x, y, w, alto, 0); gb_s(b, "<a:prstGeom prst=\"rect\"><a:avLst/></a:prstGeom></p:spPr></p:pic>"); (*id)++; x += w + 22;
    }
    const char *fam = tm->fam_texto == PR_FAM_SERIF ? "Times New Roman" : "Arial";
    for (int q = 0; q < 2; q++) {
        if (q == 0 && !p->pie[0]) continue;
        if (q == 1 && !p->pie_num) continue;
        gb_s(b, "<p:sp><p:nvSpPr><p:cNvPr id=\""); gb_n(b, *id); gb_s(b, q ? "\" name=\"SOMA-numero\"/>" : "\" name=\"SOMA-pie\"/>"); gb_s(b, "<p:cNvSpPr txBox=\"1\"/><p:nvPr userDrawn=\"1\"/></p:nvSpPr><p:spPr>");
        if (q) xfrm(b, CW - m - 120, y, 120, alto, 0); else xfrm(b, x, y, CW - m - 140 - x, alto, 0);
        gb_s(b, "<a:prstGeom prst=\"rect\"><a:avLst/></a:prstGeom><a:noFill/></p:spPr><p:txBody><a:bodyPr wrap=\"none\" lIns=\"0\" tIns=\"0\" rIns=\"0\" bIns=\"0\" anchor=\"ctr\"/><a:lstStyle/><a:p><a:pPr algn=\"");
        gb_s(b, q ? "r" : "l"); gb_s(b, "\"/>");
        if (q) { gb_s(b, "<a:fld id=\"{B6F15528-21DE-4FAA-801E-634DDDAF4B2B}\" type=\"slidenum\"><a:rPr lang=\"es-ES\" sz=\"1100\" b=\"1\" dirty=\"0\"><a:solidFill>"); color(b, tm->c[PR_CT_SUAVE], 100);
                 gb_s(b, "</a:solidFill><a:latin typeface=\""); gb_s(b, fam); gb_s(b, "\"/></a:rPr><a:t>"); gb_n(b, d + 1); gb_s(b, "</a:t></a:fld>"); }
        else { gb_s(b, "<a:r><a:rPr lang=\"es-ES\" sz=\"1100\" dirty=\"0\"><a:solidFill>"); color(b, tm->c[PR_CT_SUAVE], 100); gb_s(b, "</a:solidFill><a:latin typeface=\""); gb_s(b, fam);
               gb_s(b, "\"/></a:rPr><a:t>"); gb_esc(b, p->pie); gb_s(b, "</a:t></a:r>"); }
        gb_s(b, "</a:p></p:txBody></p:sp>"); (*id)++;
    }
}

/* ---- animaciones de entrada: cada paso (anim_orden) una pulsacion; los del mismo paso, a la vez */
static void anim_xml(struct gb *b, const struct pr_diapo *dp, const int *spid, const uint8_t *es_sp)
{
    int pasos = pr_pasos(dp); if (!pasos) return;
    int hay = 0; for (int k = 0; k < dp->nelem; k++) if (dp->e[k].anim && dp->e[k].anim_orden && spid[k] > 0) hay = 1;
    if (!hay) return;
    int id = 3;
    gb_s(b, "<p:timing><p:tnLst><p:par><p:cTn id=\"1\" dur=\"indefinite\" restart=\"never\" nodeType=\"tmRoot\"><p:childTnLst><p:seq concurrent=\"1\" nextAc=\"seek\"><p:cTn id=\"2\" dur=\"indefinite\" nodeType=\"mainSeq\"><p:childTnLst>");
    for (int paso = 1; paso <= pasos; paso++) {
        int hay_p = 0; for (int k = 0; k < dp->nelem; k++) if (dp->e[k].anim && dp->e[k].anim_orden == paso && spid[k] > 0) hay_p = 1;
        if (!hay_p) continue;
        gb_s(b, "<p:par><p:cTn id=\""); gb_n(b, id++); gb_s(b, "\" fill=\"hold\"><p:stCondLst><p:cond delay=\"indefinite\"/></p:stCondLst><p:childTnLst><p:par><p:cTn id=\""); gb_n(b, id++);
        gb_s(b, "\" fill=\"hold\"><p:stCondLst><p:cond delay=\"0\"/></p:stCondLst><p:childTnLst>");
        int primero = 1;
        for (int k = 0; k < dp->nelem; k++) {
            const struct pr_elem *e = &dp->e[k]; if (!e->anim || e->anim_orden != paso || spid[k] <= 0) continue;
            static const int PRESET[PR_AN_N] = { 0, 1, 10, 42, 53 };
            gb_s(b, "<p:par><p:cTn id=\""); gb_n(b, id++); gb_s(b, "\" presetID=\""); gb_n(b, PRESET[e->anim % PR_AN_N]); gb_s(b, "\" presetClass=\"entr\" presetSubtype=\"");
            gb_s(b, e->anim == PR_AN_ZOOM ? "16" : "0"); gb_s(b, "\" fill=\"hold\""); if (es_sp[k]) gb_s(b, " grpId=\"0\""); gb_s(b, " nodeType=\""); gb_s(b, primero ? "clickEffect" : "withEffect");
            gb_s(b, "\"><p:stCondLst><p:cond delay=\"0\"/></p:stCondLst><p:childTnLst>");
            gb_s(b, "<p:set><p:cBhvr><p:cTn id=\""); gb_n(b, id++); gb_s(b, "\" dur=\"1\" fill=\"hold\"><p:stCondLst><p:cond delay=\"0\"/></p:stCondLst></p:cTn><p:tgtEl><p:spTgt spid=\"");
            gb_n(b, spid[k]); gb_s(b, "\"/></p:tgtEl><p:attrNameLst><p:attrName>style.visibility</p:attrName></p:attrNameLst></p:cBhvr><p:to><p:strVal val=\"visible\"/></p:to></p:set>");
            if (e->anim != PR_AN_APARECE) {
                gb_s(b, "<p:animEffect transition=\"in\" filter=\"fade\"><p:cBhvr><p:cTn id=\""); gb_n(b, id++); gb_s(b, "\" dur=\"500\"/><p:tgtEl><p:spTgt spid=\""); gb_n(b, spid[k]); gb_s(b, "\"/></p:tgtEl></p:cBhvr></p:animEffect>");
                if (e->anim == PR_AN_SUBE || e->anim == PR_AN_ZOOM) {
                    static const char *const ATR[2][2] = { { "ppt_y", "#ppt_y+0.074" }, { "ppt_w", "#ppt_w*0.7" } };
                    int nz = e->anim == PR_AN_ZOOM ? 2 : 1;
                    for (int q = 0; q < nz; q++) {
                        const char *atr = e->anim == PR_AN_SUBE ? ATR[0][0] : q ? "ppt_h" : "ppt_w", *de = e->anim == PR_AN_SUBE ? ATR[0][1] : q ? "#ppt_h*0.7" : ATR[1][1], *a = e->anim == PR_AN_SUBE ? "#ppt_y" : q ? "#ppt_h" : "#ppt_w";
                        gb_s(b, "<p:anim calcmode=\"lin\" valueType=\"num\"><p:cBhvr><p:cTn id=\""); gb_n(b, id++); gb_s(b, "\" dur=\"500\" fill=\"hold\"/><p:tgtEl><p:spTgt spid=\""); gb_n(b, spid[k]);
                        gb_s(b, "\"/></p:tgtEl><p:attrNameLst><p:attrName>"); gb_s(b, atr); gb_s(b, "</p:attrName></p:attrNameLst></p:cBhvr><p:tavLst><p:tav tm=\"0\"><p:val><p:strVal val=\""); gb_s(b, de);
                        gb_s(b, "\"/></p:val></p:tav><p:tav tm=\"100000\"><p:val><p:strVal val=\""); gb_s(b, a); gb_s(b, "\"/></p:val></p:tav></p:tavLst></p:anim>");
                    }
                }
            }
            gb_s(b, "</p:childTnLst></p:cTn></p:par>"); primero = 0;
        }
        gb_s(b, "</p:childTnLst></p:cTn></p:par></p:childTnLst></p:cTn></p:par>");
    }
    gb_s(b, "</p:childTnLst></p:cTn><p:prevCondLst><p:cond evt=\"onPrev\" delay=\"0\"><p:tgtEl><p:sldTgt/></p:tgtEl></p:cond></p:prevCondLst><p:nextCondLst><p:cond evt=\"onNext\" delay=\"0\"><p:tgtEl><p:sldTgt/></p:tgtEl></p:cond></p:nextCondLst></p:seq></p:childTnLst></p:cTn></p:par></p:tnLst>");
    int bl = 0; for (int k = 0; k < dp->nelem; k++) if (dp->e[k].anim && dp->e[k].anim_orden && spid[k] > 0 && es_sp[k]) { if (!bl) { gb_s(b, "<p:bldLst>"); bl = 1; } gb_s(b, "<p:bldP spid=\""); gb_n(b, spid[k]); gb_s(b, "\" grpId=\"0\" animBg=\"1\"/>"); }
    if (bl) gb_s(b, "</p:bldLst>");
    gb_s(b, "</p:timing>");
}
