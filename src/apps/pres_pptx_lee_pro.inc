/* SOMA_639_PRES_PRO: leer tablas (a:tbl), graficos (la parte del grafico: columnas, barras, lineas, areas, tarta y anillo, con
 * los datos de su cache), animaciones de entrada (p:timing) y el patron de SOMA (SOMA-logo, SOMA-pie, SOMA-numero). Se incluye en
 * pres_pptx_lee.c, en x86_64 dentro del servicio aislado mimesvc: lo que sale se vuelve a comprobar en el nucleo. */

static void celda_a(char *t, uint32_t *n, uint32_t cap, const char *s)   /* texto de celda: sin tabuladores ni saltos */
{
    for (; *s && *n + 1 < cap; s++) t[(*n)++] = (*s == '\t' || *s == '\n' || *s == '\r') ? ' ' : *s;
    t[*n] = 0;
}
/* "1234.567" / "-1.5E3" (como llegan en los graficos) -> el texto de SOMA ("1234,57") */
static void num_pptx(const char *v, char *o, uint32_t cap)
{
    int neg = 0; if (*v == '-') { neg = 1; v++; }
    int64_t ent = 0, fr = 0; int nf = 0;
    while (*v >= '0' && *v <= '9') { if (ent < 100000000000000ll) ent = ent * 10 + (*v - '0'); v++; }
    if (*v == '.') { v++; while (*v >= '0' && *v <= '9') { if (nf < 3) { fr = fr * 10 + (*v - '0'); nf++; } v++; } }
    while (nf < 3) { fr *= 10; nf++; }
    int64_t c = ent * 100 + (fr + 5) / 10;                                /* centesimas, redondeadas */
    if (*v == 'E' || *v == 'e') { v++; int en = 0, ex = 0; if (*v == '-') { en = 1; v++; } else if (*v == '+') v++; while (*v >= '0' && *v <= '9') { ex = ex * 10 + (*v - '0'); v++; } for (int k = 0; k < ex && k < 12; k++) c = en ? c / 10 : c * 10; }
    pr_num_txt(neg ? -c : c, o, cap);
}

struct marco_lect {
    int64_t x, y, w, h; int hay; char nombre[40];
    int tabla, filas, cols, celda, f_st; uint32_t cab_col; int hay_cab_col, en_tc, tc_salta; int64_t sz;
    char t[PR_TEXTO]; uint32_t tn; char rid[24];
};
/* el contenido de una parte de grafico -> el texto de datos (cabecera con las series, una fila por categoria) */
static int lee_grafico(struct cx *c, const char *xml, uint32_t n, struct pr_elem *e)
{
    static char nom[PR_TAB_COL][48], cat[PR_TAB_FIL][48], val[PR_TAB_COL][PR_TAB_FIL][24];
    for (int s = 0; s < PR_TAB_COL; s++) { nom[s][0] = 0; for (int k = 0; k < PR_TAB_FIL; k++) val[s][k][0] = 0; }
    for (int k = 0; k < PR_TAB_FIL; k++) cat[k][0] = 0;
    int tipo = -1, ns = 0, nk = 0, ser = -1, zona_ = 0, idx = -1, valores = 0; char v[64];
    struct xr x; zero_(&x, sizeof x); x.s = xml; x.n = n;
    while (xr_sig(&x)) {
        const char *t = x.tag;
        if (x.cierra) {
            if (ig(t, "ser")) ser = -1;
            else if (ig(t, "tx") || ig(t, "cat") || ig(t, "val") || ig(t, "xVal") || ig(t, "yVal")) zona_ = 0;
            continue;
        }
        if (tipo < 0) {
            if (ig(t, "barChart") || ig(t, "bar3DChart")) tipo = PR_G_COLUMNAS;
            else if (ig(t, "lineChart") || ig(t, "line3DChart") || ig(t, "areaChart") || ig(t, "area3DChart") || ig(t, "radarChart") || ig(t, "scatterChart")) { tipo = PR_G_LINEAS; if (ig(t, "scatterChart") || ig(t, "radarChart")) c->avisos++; }
            else if (ig(t, "pieChart") || ig(t, "pie3DChart") || ig(t, "ofPieChart")) tipo = PR_G_TARTA;
            else if (ig(t, "doughnutChart")) tipo = PR_G_ANILLO;
        }
        if (ig(t, "barDir") && xr_attr(&x, "val", v, sizeof v) && ig(v, "bar") && tipo == PR_G_COLUMNAS) tipo = PR_G_BARRAS;
        else if (ig(t, "ser")) { if (ns < PR_TAB_COL - 1) ser = ns++; else { ser = -1; c->avisos++; } }
        else if (ser >= 0 && ig(t, "tx")) zona_ = 1;
        else if (ser >= 0 && (ig(t, "cat") || ig(t, "xVal"))) zona_ = 2;
        else if (ser >= 0 && (ig(t, "val") || ig(t, "yVal"))) zona_ = 3;
        else if (ig(t, "pt")) idx = (int)attr_n(&x, "idx", -1);
        else if (ig(t, "showVal") && xr_attr(&x, "val", v, sizeof v) && (v[0] == '1' || v[0] == 't')) valores = 1;
        else if (ig(t, "v") && !x.vacia && ser >= 0) {
            char tx[64]; xr_texto(&x, "v", tx, sizeof tx); limpia(tx, 0);
            if (zona_ == 1) cp(nom[ser], sizeof nom[0], tx);
            else if (zona_ == 2 && idx >= 0 && idx < PR_TAB_FIL - 1) { if (!cat[idx][0]) cp(cat[idx], sizeof cat[0], tx); if (idx + 1 > nk) nk = idx + 1; }
            else if (zona_ == 3 && idx >= 0 && idx < PR_TAB_FIL - 1) { num_pptx(tx, val[ser][idx], sizeof val[0][0]); if (idx + 1 > nk) nk = idx + 1; }
            else if ((zona_ == 2 || zona_ == 3) && idx >= PR_TAB_FIL - 1) c->avisos++;
        }
    }
    if (tipo < 0 || !ns || !nk) return -1;
    char t[PR_TEXTO]; uint32_t q = 0; t[0] = 0;
    for (int s = 0; s < ns; s++) { if (q + 2 < sizeof t) { t[q++] = '\t'; t[q] = 0; } celda_a(t, &q, sizeof t, nom[s][0] ? nom[s] : "Serie"); }
    for (int k = 0; k < nk; k++) {
        if (q + 2 < sizeof t) { t[q++] = '\n'; t[q] = 0; }
        char cn[48]; if (cat[k][0]) cp(cn, sizeof cn, cat[k]); else { uint32_t z = 0; int v2 = k + 1; char d[8]; int nd = 0; do { d[nd++] = (char)('0' + v2 % 10); v2 /= 10; } while (v2); while (nd) cn[z++] = d[--nd]; cn[z] = 0; }
        celda_a(t, &q, sizeof t, cn);
        for (int s = 0; s < ns; s++) { if (q + 2 < sizeof t) { t[q++] = '\t'; t[q] = 0; } celda_a(t, &q, sizeof t, val[s][k]); }
    }
    cp(e->texto, PR_TEXTO, t);
    e->tipo = PR_E_GRAFICO; e->forma = (uint8_t)tipo; if (valores) e->flags |= PR_NUMERADA;
    return 0;
}
/* un p:graphicFrame entero (tabla o grafico; lo demas, un aviso). x esta justo dentro de su etiqueta de apertura */
static void lee_marco(struct lect *L, struct xr *x)
{
    struct cx *c = L->c;
    struct marco_lect *M = (struct marco_lect *)hj_alloc((uint32_t)sizeof *M); if (!M) { c->avisos++; return; }
    zero_(M, sizeof *M); int prof = 1, en_xfrm = 0, en_tcpr = 0, en_fill = 0, cid = 0; char v[64];
    while (prof > 0 && xr_sig(x)) {
        const char *t = x->tag;
        if (ig(t, "graphicFrame")) { if (x->cierra) prof--; else if (!x->vacia) prof++; continue; }
        if (x->cierra) {
            if (ig(t, "xfrm")) en_xfrm = 0;
            else if (ig(t, "tcPr")) en_tcpr = 0;
            else if (ig(t, "solidFill")) en_fill = 0;
            else if (ig(t, "tc")) M->en_tc = 0;
            else if (ig(t, "p") && M->en_tc && !M->tc_salta) { celda_a(M->t, &M->tn, sizeof M->t, " "); }
            continue;
        }
        if (ig(t, "cNvPr")) { xr_attr(x, "name", M->nombre, sizeof M->nombre); cid = (int)attr_n(x, "id", 0); }
        else if (ig(t, "xfrm")) en_xfrm = !x->vacia;
        else if (en_xfrm && ig(t, "off")) { M->x = attr_n(x, "x", 0); M->y = attr_n(x, "y", 0); }
        else if (en_xfrm && ig(t, "ext")) { M->w = attr_n(x, "cx", 0); M->h = attr_n(x, "cy", 0); M->hay = 1; }
        else if (ig(t, "tbl")) M->tabla = 1;
        else if (ig(t, "tblPr")) { char s2[8];
            if (xr_attr(x, "firstRow", s2, sizeof s2) && (s2[0] == '1' || s2[0] == 't')) M->f_st |= PR_TB_CABECERA;
            if (xr_attr(x, "bandRow", s2, sizeof s2) && (s2[0] == '1' || s2[0] == 't')) M->f_st |= PR_TB_BANDAS;
            if (xr_attr(x, "firstCol", s2, sizeof s2) && (s2[0] == '1' || s2[0] == 't')) M->f_st |= PR_TB_COL1; }
        else if (ig(t, "gridCol")) M->cols++;
        else if (ig(t, "tr")) { if (M->filas >= PR_TAB_FIL) { c->avisos++; M->tc_salta = 2; } else { if (M->filas && M->tn + 1 < sizeof M->t) { while (M->tn && M->t[M->tn - 1] == ' ') M->tn--; M->t[M->tn++] = '\n'; M->t[M->tn] = 0; } M->filas++; M->celda = 0; M->tc_salta = 0; } }
        else if (ig(t, "tc")) {
            if (M->tc_salta == 2) continue;
            M->en_tc = 1; char s2[8];
            int salta = M->celda >= PR_TAB_COL || (xr_attr(x, "hMerge", s2, sizeof s2) && (s2[0] == '1' || s2[0] == 't')) || (xr_attr(x, "vMerge", s2, sizeof s2) && (s2[0] == '1' || s2[0] == 't'));
            if (M->celda >= PR_TAB_COL) { c->avisos++; M->tc_salta = 1; }
            else { M->tc_salta = 0; if (M->celda && M->tn + 1 < sizeof M->t) { while (M->tn && M->t[M->tn - 1] == ' ') M->tn--; M->t[M->tn++] = '\t'; M->t[M->tn] = 0; } M->celda++; if (salta) M->tc_salta = 3; }
        }
        else if (ig(t, "tcPr")) en_tcpr = !x->vacia;
        else if (en_tcpr && ig(t, "solidFill") && !x->vacia && L->prof >= -1) en_fill = 1;
        else if (en_fill && en_tcpr && M->filas == 1 && !M->hay_cab_col) { uint32_t col; if (color_de(c, x, &col)) { M->cab_col = col; M->hay_cab_col = 1; } }
        else if (ig(t, "rPr") && !M->sz) M->sz = attr_n(x, "sz", 0);
        else if (ig(t, "t") && M->en_tc && !x->vacia) { char tx[PR_TEXTO]; xr_texto(x, "t", tx, sizeof tx); if (!M->tc_salta) celda_a(M->t, &M->tn, sizeof M->t, tx); }
        else if (ig(t, "chart") && xr_attr(x, "id", v, sizeof v)) cp(M->rid, sizeof M->rid, v);
    }
    struct pr_elem *e = 0;
    if ((M->tabla || M->rid[0]) && M->hay) {
        if (L->dp->nelem >= PR_ELEM) c->avisos++;
        else { e = &L->dp->e[L->dp->nelem]; zero_(e, sizeof *e); e->opacidad = 100; e->color = PR_C(PR_CT_TEXTO); e->relleno = PR_NADA; e->borde = PR_NADA; e->grosor = 2; }
    }
    if (e) {
        int64_t x0 = M->x, y0 = M->y, w = M->w, h = M->h; a_lienzo(L, &x0, &y0, &w, &h);
        if (x0 < -4000) x0 = -4000;
        if (x0 > 6000) x0 = 6000;
        if (y0 < -4000) y0 = -4000;
        if (y0 > 6000) y0 = 6000;
        if (w < 1) w = 1;
        if (w > 8000) w = 8000;
        if (h < 1) h = 1;
        if (h > 8000) h = 8000;
        e->x = (int16_t)x0; e->y = (int16_t)y0; e->w = (int16_t)w; e->h = (int16_t)h;
        int ok = 0;
        if (M->tabla) {
            while (M->tn && (M->t[M->tn - 1] == ' ' || M->t[M->tn - 1] == '\n')) M->t[--M->tn] = 0;
            cp(e->texto, PR_TEXTO, M->t); limpia(e->texto, 1);
            e->tipo = PR_E_TABLA; e->forma = (uint8_t)M->f_st; e->relleno = M->hay_cab_col ? M->cab_col : PR_C(PR_CT_ACENTO);
            int64_t tz = M->sz ? M->sz / 50 : 24; e->tam = (uint16_t)(tz < 6 ? 6 : tz > 400 ? 400 : tz); ok = M->tn > 0;
        } else {
            char tg[256], ruta[300];
            if (rel_de(L->rels, L->nrels, M->rid, 0, tg, sizeof tg)) {
                ruta_parte("ppt/slides", tg, ruta, sizeof ruta);
                uint32_t gn = 0; char *gx = lee_parte(c, ruta, &gn);
                if (gx) { e->tam = 22; ok = lee_grafico(c, gx, gn, e) == 0; hj_free(gx); }
            }
        }
        if (ok) { if (L->dp->nelem < PR_ELEM) L->spid[L->dp->nelem] = cid; L->dp->nelem++; } else c->avisos++;
    } else c->avisos++;
    hj_free(M);
}
/* las animaciones de entrada: cada clic, un paso; las de "con la anterior", el mismo */
static void lee_timing(struct lect *L, const char *xml, uint32_t n)
{
    struct xr x; zero_(&x, sizeof x); x.s = xml; x.n = n; char v[32];
    int en = 0, paso = 0, pend = -1;
    while (xr_sig(&x)) {
        if (ig(x.tag, "timing")) { if (x.cierra) break; en = 1; continue; }
        if (!en || x.cierra) continue;
        if (ig(x.tag, "cTn")) {
            char cl[16];
            if (xr_attr(&x, "nodeType", v, sizeof v)) {
                if (ig(v, "clickEffect") || ig(v, "afterEffect")) paso++;
                else if (ig(v, "withEffect") && !paso) paso = 1;
            }
            if (xr_attr(&x, "presetClass", cl, sizeof cl)) {
                if (!ig(cl, "entr")) { pend = -1; continue; }
                int64_t id = attr_n(&x, "presetID", 10);
                pend = id == 1 ? PR_AN_APARECE : (id == 2 || id == 42 || id == 47 || id == 37 || id == 12 || id == 3) ? PR_AN_SUBE : (id == 53 || id == 23 || id == 21 || id == 31) ? PR_AN_ZOOM : PR_AN_FUNDIDO;
                if (!paso) paso = 1;
            }
        }
        else if (ig(x.tag, "spTgt") && pend >= 0) {
            int64_t sp = attr_n(&x, "spid", -1);
            for (int k = 0; k < L->dp->nelem; k++) if (L->spid[k] == sp && sp > 0 && !L->dp->e[k].anim) { L->dp->e[k].anim = (uint8_t)pend; L->dp->e[k].anim_orden = (uint8_t)(paso > 99 ? 99 : paso); }
            pend = -1;
        }
    }
}
