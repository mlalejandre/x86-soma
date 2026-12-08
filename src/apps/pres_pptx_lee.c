/* SOMA_635_PRES_PPTX: leer un PowerPoint (.pptx) que llega de fuera (ver pres_pptx.h). En x86_64 SOLO se ejecuta en el servicio
 * aislado mimesvc (ring 3): de aqui sale el texto "SOMA-PRES 1" y las imagenes, que el nucleo vuelve a leer y comprobar.
 * Lo que se entiende: tamano de diapositiva, orden de las diapositivas, ocultas, fondos (color, degradado y colores del tema),
 * cuadros de texto y huecos (titulo, subtitulo, cuerpo; su sitio del diseno o del patron si la diapositiva no lo dice), parrafos
 * con nivel, alineacion y vinetas o numeracion, el tamano, negrita, cursiva, color y letra de la primera tira, anclaje vertical,
 * formas (rectangulo, redondeado, elipse, linea, flecha, triangulo, estrella; las demas como rectangulo), relleno, borde y su
 * grosor, transparencia, imagenes (las de dentro del archivo), grupos (aplanados), transiciones y notas del orador. */
#include "pres_pptx.h"
#include "hoja_fmt.h"
#include "hoja_core.h"

static uint32_t sl_(const char *s) { uint32_t n = 0; while (s[n]) n++; return n; }
static int ig(const char *a, const char *b) { while (*a && *a == *b) { a++; b++; } return *a == *b; }
static void cp(char *d, uint32_t cap, const char *s) { uint32_t i = 0; if (!cap) return; for (; s[i] && i + 1 < cap; i++) d[i] = s[i]; while (i > 0 && s[i] && ((unsigned char)s[i] & 0xC0) == 0x80) i--; d[i] = 0; }
static void zero_(void *p, uint32_t n) { uint8_t *b = (uint8_t *)p; for (uint32_t i = 0; i < n; i++) b[i] = 0; }
static int64_t numv(const char *v) { int64_t r = 0; int neg = 0; if (*v == '-') { neg = 1; v++; } while (*v >= '0' && *v <= '9' && r < 100000000000ll) r = r * 10 + (*v++ - '0'); return neg ? -r : r; }
/* lo que llega de fuera puede traer UTF-8 roto o caracteres de control: se cambian por '?' (el archivo de SOMA no los admite) */
static void limpia(char *s, int lineas)
{
    uint8_t *u = (uint8_t *)s;
    while (*u) {
        uint32_t n = *u < 0x80 ? 0 : (*u & 0xE0) == 0xC0 && *u >= 0xC2 ? 1 : (*u & 0xF0) == 0xE0 ? 2 : (*u & 0xF8) == 0xF0 && *u <= 0xF4 ? 3 : 9, ok = n != 9;
        for (uint32_t k = 1; ok && k <= n; k++) if ((u[k] & 0xC0) != 0x80) ok = 0;
        if (!ok) { *u++ = '?'; continue; }
        if (!n && *u < 0x20 && !(lineas && (*u == '\n' || *u == '\t'))) *u = lineas ? ' ' : ' ';
        u += n + 1;
    }
}
static int hexc(char c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1; }
static int64_t attr_n(const struct xr *x, const char *nm, int64_t def) { char v[32]; return xr_attr(x, nm, v, sizeof v) ? numv(v) : def; }

/* ---- el entorno: el zip, el tema y la escala */
struct cx {
    const uint8_t *zip; uint32_t nzip;
    uint32_t tema[12];                     /* dk1 lt1 dk2 lt2 accent1..6 hlink folHlink */
    int64_t cx, cy; int W;                 /* tamano de la diapositiva (EMU) y ancho del lienzo de SOMA */
    struct pr_medios *m; int avisos;
    struct pr_pres *p;                     /* SOMA_639: para el patron */
};
static int64_t ux(const struct cx *c, int64_t emu) { return emu * c->W / (c->cx ? c->cx : 1); }
static int64_t uy(const struct cx *c, int64_t emu) { return emu * PR_ALTO / (c->cy ? c->cy : 1); }
static uint32_t de_esquema(const struct cx *c, const char *v)
{
    static const char *const N[12] = { "dk1", "lt1", "dk2", "lt2", "accent1", "accent2", "accent3", "accent4", "accent5", "accent6", "hlink", "folHlink" };
    if (ig(v, "tx1")) v = "dk1"; else if (ig(v, "bg1")) v = "lt1"; else if (ig(v, "tx2")) v = "dk2"; else if (ig(v, "bg2")) v = "lt2"; else if (ig(v, "phClr")) v = "accent1";
    for (int k = 0; k < 12; k++) if (ig(v, N[k])) return c->tema[k];
    return 0x000000;
}
/* un color: srgbClr, schemeClr, sysClr o prstClr (los mas comunes); 1 si lo era */
static int color_de(const struct cx *c, const struct xr *x, uint32_t *col)
{
    char v[32];
    if (ig(x->tag, "srgbClr") && xr_attr(x, "val", v, sizeof v) && sl_(v) == 6) { uint32_t r = 0; for (int k = 0; k < 6; k++) { int h = hexc(v[k]); if (h < 0) return 0; r = r << 4 | (uint32_t)h; } *col = r; return 1; }
    if (ig(x->tag, "schemeClr") && xr_attr(x, "val", v, sizeof v)) { *col = de_esquema(c, v); return 1; }
    if (ig(x->tag, "sysClr")) { if (xr_attr(x, "lastClr", v, sizeof v) && sl_(v) == 6) { uint32_t r = 0; for (int k = 0; k < 6; k++) r = r << 4 | (uint32_t)(hexc(v[k]) & 15); *col = r; return 1; } *col = xr_attr(x, "val", v, sizeof v) && ig(v, "window") ? 0xFFFFFF : 0; return 1; }
    if (ig(x->tag, "prstClr") && xr_attr(x, "val", v, sizeof v)) { *col = ig(v, "white") ? 0xFFFFFF : ig(v, "red") ? 0xFF0000 : ig(v, "green") ? 0x008000 : ig(v, "blue") ? 0x0000FF : ig(v, "yellow") ? 0xFFFF00 : ig(v, "gray") ? 0x808080 : 0; return 1; }
    return 0;
}
static void lee_tema(struct cx *c, const char *s, uint32_t n)
{
    static const char *const N[12] = { "dk1", "lt1", "dk2", "lt2", "accent1", "accent2", "accent3", "accent4", "accent5", "accent6", "hlink", "folHlink" };
    static const uint32_t DEF[12] = { 0x000000, 0xFFFFFF, 0x44546A, 0xE7E6E6, 0x4472C4, 0xED7D31, 0xA5A5A5, 0xFFC000, 0x5B9BD5, 0x70AD47, 0x0563C1, 0x954F72 };
    for (int k = 0; k < 12; k++) c->tema[k] = DEF[k];
    if (!s) return;
    struct xr x; zero_(&x, sizeof x); x.s = s; x.n = n; int cual = -1;
    while (xr_sig(&x)) {
        if (ig(x.tag, "clrScheme") && x.cierra) break;
        if (!x.cierra) { for (int k = 0; k < 12; k++) if (ig(x.tag, N[k])) cual = k; }
        if (cual >= 0 && !x.cierra) { uint32_t col; struct cx t = *c; if ((ig(x.tag, "srgbClr") || ig(x.tag, "sysClr")) && color_de(&t, &x, &col)) { c->tema[cual] = col; cual = -1; } }
    }
}
/* relaciones: el destino de un Id (y su tipo, si se pide); rutas relativas a la carpeta de la parte */
static int rel_de(const char *rels, uint32_t n, const char *id, const char *tipo_fin, char *dst, uint32_t cap)
{
    if (!rels) return 0;
    struct xr x; zero_(&x, sizeof x); x.s = rels; x.n = n; char v[256], t[256];
    while (xr_sig(&x)) {
        if (!ig(x.tag, "Relationship") || x.cierra) continue;
        if (id && (!xr_attr(&x, "Id", v, sizeof v) || !ig(v, id))) continue;
        if (tipo_fin) { if (!xr_attr(&x, "Type", t, sizeof t)) continue; uint32_t a = sl_(t), b = sl_(tipo_fin); if (a < b || !ig(t + a - b, tipo_fin)) continue; }
        if (xr_attr(&x, "TargetMode", t, sizeof t) && ig(t, "External")) return 0;
        return xr_attr(&x, "Target", dst, cap);
    }
    return 0;
}
static void ruta_parte(const char *base_dir, const char *target, char *o, uint32_t cap)     /* "ppt/slides" + "../media/x.png" */
{
    char tmp[512]; uint32_t k = 0;
    if (target[0] == '/') { cp(o, cap, target + 1); return; }
    for (const char *s = base_dir; *s && k + 1 < sizeof tmp; s++) tmp[k++] = *s;
    if (k && k + 1 < sizeof tmp) tmp[k++] = '/';
    for (const char *s = target; *s && k + 1 < sizeof tmp; s++) tmp[k++] = *s;
    tmp[k] = 0;
    /* resolver "..": */
    char out[512]; uint32_t q = 0;
    for (uint32_t i = 0; tmp[i]; ) {
        uint32_t j = i; while (tmp[j] && tmp[j] != '/') j++;
        if (j - i == 2 && tmp[i] == '.' && tmp[i + 1] == '.') { if (q) { q--; while (q && out[q - 1] != '/') q--; } }
        else if (!(j - i == 1 && tmp[i] == '.') && j > i) { for (uint32_t z = i; z < j && q + 2 < sizeof out; z++) out[q++] = tmp[z]; if (tmp[j]) out[q++] = '/'; }
        i = tmp[j] ? j + 1 : j;
    }
    out[q] = 0; cp(o, cap, out);
}
static void dir_de(const char *parte, char *o, uint32_t cap) { cp(o, cap, parte); uint32_t n = sl_(o); while (n && o[n - 1] != '/') n--; o[n ? n - 1 : 0] = 0; }
static char *lee_parte(const struct cx *c, const char *nombre, uint32_t *n) { return (char *)zr_lee(c->zip, c->nzip, nombre, n); }
static char *rels_de(const struct cx *c, const char *parte, uint32_t *n)      /* "ppt/slides/slide1.xml" -> sus relaciones */
{
    char r[300]; char d[256]; dir_de(parte, d, sizeof d); const char *f = parte + sl_(d) + (sl_(d) ? 1 : 0);
    uint32_t k = 0; for (const char *s = d; *s && k + 1 < sizeof r; s++) r[k++] = *s;
    const char *m = "/_rels/"; for (const char *s = m; *s && k + 1 < sizeof r; s++) r[k++] = *s;
    for (const char *s = f; *s && k + 1 < sizeof r; s++) r[k++] = *s;
    for (const char *s = ".rels"; *s && k + 1 < sizeof r; s++) r[k++] = *s;
    r[k] = 0; return lee_parte(c, r, n);
}

/* ---- el sitio de un hueco que la diapositiva no dice: en el diseno o en el patron */
struct hueco_geo { int hay; int64_t x, y, w, h; };
static struct hueco_geo geo_ph(const char *xml, uint32_t n, const char *tipo, int64_t idx)
{
    struct hueco_geo g; zero_(&g, sizeof g); if (!xml) return g;
    struct xr x; zero_(&x, sizeof x); x.s = xml; x.n = n; int en_sp = 0, coincide = 0, en_xfrm = 0; char v[32];
    while (xr_sig(&x)) {
        if (ig(x.tag, "sp")) { if (x.cierra) { if (coincide && g.hay) return g; en_sp = 0; coincide = 0; g.hay = 0; } else en_sp = 1; continue; }
        if (!en_sp) continue;
        if (ig(x.tag, "ph") && !x.cierra) {
            char t[32]; int tiene_t = xr_attr(&x, "type", t, sizeof t); int64_t i = attr_n(&x, "idx", -1);
            if (!tiene_t) cp(t, sizeof t, "body");
            int mismo_tipo = ig(t, tipo) || ((ig(tipo, "title") || ig(tipo, "ctrTitle")) && (ig(t, "title") || ig(t, "ctrTitle"))) || ((ig(tipo, "body") || ig(tipo, "subTitle") || ig(tipo, "obj")) && (ig(t, "body") || ig(t, "subTitle") || ig(t, "obj")));
            coincide = mismo_tipo && (idx < 0 || i < 0 || i == idx || ig(tipo, "title") || ig(tipo, "ctrTitle")) ? 1 : 0;
            (void)v;
        }
        if (ig(x.tag, "xfrm")) en_xfrm = !x.cierra && !x.vacia;
        if (en_xfrm && !x.cierra && ig(x.tag, "off")) { g.x = attr_n(&x, "x", 0); g.y = attr_n(&x, "y", 0); }
        if (en_xfrm && !x.cierra && ig(x.tag, "ext")) { g.w = attr_n(&x, "cx", 0); g.h = attr_n(&x, "cy", 0); g.hay = 1; }
    }
    return g;
}

/* ---- una diapositiva */
#define PILA 48
struct grupo { int64_t ox, oy, ex, ey, cox, coy, cex, cey; };
struct lect {
    struct cx *c; struct pr_diapo *dp; struct pr_elem *e;
    const char *rels; uint32_t nrels;
    const char *lay, *mas; uint32_t nlay, nmas;
    char pila[PILA][24]; int prof;
    struct grupo g[8]; int ng;
    /* el elemento en curso */
    int64_t x, y, w, h; int hay_xfrm, voltea, es_pic, es_linea; char ph[16]; int64_t ph_idx;
    int fill_sp, alfa; uint32_t col_fill; uint32_t col_estilo_txt; int hay_ln, ln_fill; uint32_t col_ln; int64_t ln_w;
    int primer_run, hay_col_txt, vin_def, fill_ref_idx, es_forma_estilo, es_adorno, es_caja, hay_algn, hay_anchor; uint32_t col_txt; int64_t sz;
    int p_abierto, p_tiene, p_vin, p_num, p_nada; uint32_t tn; char txt[PR_TEXTO];
    int cid, patron; int spid[PR_ELEM];   /* SOMA_639_PRES_PRO: el id de cada elemento (animaciones) y si es del patron de SOMA */
};
static const char *padre(const struct lect *L, int k) { return L->prof - k >= 0 ? L->pila[L->prof - k] : ""; }
static int dentro(const struct lect *L, const char *t) { for (int k = 0; k <= L->prof && k < PILA; k++) if (ig(L->pila[k], t)) return 1; return 0; }
static void a_lienzo(const struct lect *L, int64_t *x, int64_t *y, int64_t *w, int64_t *h)   /* EMU de la diapositiva (con los grupos) -> unidades */
{
    for (int k = L->ng - 1; k >= 0; k--) {
        const struct grupo *g = &L->g[k];
        int64_t sx = g->cex ? g->cex : 1, sy = g->cey ? g->cey : 1;
        *x = g->ox + (*x - g->cox) * g->ex / sx; *y = g->oy + (*y - g->coy) * g->ey / sy; *w = *w * g->ex / sx; *h = *h * g->ey / sy;
    }
    *x = ux(L->c, *x); *y = uy(L->c, *y); *w = ux(L->c, *w); *h = uy(L->c, *h);
}
#include "pres_pptx_lee_pro.inc"                                       /* SOMA_639_PRES_PRO */
static void txt_pon(struct lect *L, const char *s)
{
    uint32_t n = sl_(s);
    if (L->tn + n + 1 >= PR_TEXTO) { L->c->avisos++; n = PR_TEXTO - 1 - L->tn; while (n && ((unsigned char)s[n] & 0xC0) == 0x80) n--; }
    for (uint32_t i = 0; i < n; i++) L->txt[L->tn++] = s[i] == '\r' ? ' ' : s[i];
    L->txt[L->tn] = 0;
}
static void elem_empieza(struct lect *L)
{
    L->hay_xfrm = 0; L->voltea = 0; L->ph[0] = 0; L->ph_idx = -1; L->fill_sp = 0; L->alfa = 100; L->hay_ln = 0; L->ln_fill = 0; L->ln_w = 12700;
    L->primer_run = 1; L->hay_col_txt = 0; L->col_estilo_txt = 0; L->sz = 0; L->tn = 0; L->txt[0] = 0; L->p_abierto = 0; L->vin_def = 0; L->es_pic = 0; L->es_linea = 0;
    L->e = 0; L->fill_ref_idx = 0; L->es_forma_estilo = 0; L->es_adorno = 0; L->es_caja = 0; L->hay_algn = 0; L->hay_anchor = 0; L->cid = 0; L->patron = 0;
    if (L->dp->nelem >= PR_ELEM) { L->c->avisos++; return; }
    L->e = &L->dp->e[L->dp->nelem]; zero_(L->e, sizeof *L->e);
    L->e->tipo = PR_E_TEXTO; L->e->opacidad = 100; L->e->tam = 36; L->e->relleno = PR_NADA; L->e->borde = PR_NADA; L->e->color = PR_C(PR_CT_TEXTO); L->e->grosor = 2; L->e->forma = PR_F_RECT;
}
static void elem_acaba(struct lect *L)
{
    struct pr_elem *e = L->e; if (!e) return;
    if (L->es_adorno) { L->e = 0; return; }
    if (L->patron) {                                                      /* SOMA_639: el patron de SOMA vuelve a ser el patron */
        while (L->tn && (L->txt[L->tn - 1] == '\n' || L->txt[L->tn - 1] == ' ')) L->txt[--L->tn] = 0;
        if (L->patron == 1 && !L->c->p->pie[0]) { cp(L->c->p->pie, sizeof L->c->p->pie, L->txt); limpia(L->c->p->pie, 0); }
        else if (L->patron == 2) L->c->p->pie_num = 1;
        else if (L->patron == 3 && !L->c->p->logo[0] && e->ruta[0]) cp(L->c->p->logo, sizeof L->c->p->logo, e->ruta);
        L->e = 0; return;
    }
    while (L->tn && L->txt[L->tn - 1] == '\n') L->txt[--L->tn] = 0;   /* sin los saltos del final (un parrafo vacio no es texto) */
    int64_t x = L->x, y = L->y, w = L->w, h = L->h;
    if (!L->hay_xfrm && L->ph[0]) {                                       /* el sitio del hueco: en el diseno o en el patron */
        struct hueco_geo g = geo_ph(L->lay, L->nlay, L->ph, L->ph_idx); if (!g.hay) g = geo_ph(L->mas, L->nmas, L->ph, L->ph_idx);
        if (g.hay) { x = g.x; y = g.y; w = g.w; h = g.h; L->hay_xfrm = 1; }
    }
    if (!L->hay_xfrm) {                                                   /* sin sitio: lo de un diseno de SOMA para ese papel */
        int t = ig(L->ph, "title") || ig(L->ph, "ctrTitle");
        x = (int64_t)(t ? 120 : 120) * L->c->cx / L->c->W; y = (int64_t)(t ? 70 : 260) * L->c->cy / PR_ALTO; w = (int64_t)(L->c->W - 240) * L->c->cx / L->c->W; h = (int64_t)(t ? 150 : 730) * L->c->cy / PR_ALTO;
    }
    a_lienzo(L, &x, &y, &w, &h);
    if (w < 1) w = 1;
    if (x < -4000) x = -4000;
    if (x > 6000) x = 6000;
    if (y < -4000) y = -4000;
    if (y > 6000) y = 6000;
    if (w > 8000) w = 8000;
    if (h > 8000) h = 8000;
    e->x = (int16_t)x; e->y = (int16_t)y; e->w = (int16_t)w; e->h = (int16_t)(L->es_linea && L->voltea ? -h : h < 0 ? 0 : h);
    if (L->es_linea) { e->tipo = PR_E_FORMA; e->forma = PR_F_LINEA; e->h = (int16_t)(L->voltea ? -h : h); if (e->h < 0) { e->y = (int16_t)(e->y + 0); } e->borde = L->ln_fill ? L->col_ln : PR_C(PR_CT_ACENTO); e->grosor = (uint8_t)(L->ln_w / 6350 < 1 ? 1 : L->ln_w / 6350 > 64 ? 64 : L->ln_w / 6350); }
    else if (!L->es_pic) {
        if (L->fill_sp == 1) e->relleno = L->col_fill;
        if (L->ln_fill == 1) { e->borde = L->col_ln; int64_t g = L->ln_w / 6350; e->grosor = (uint8_t)(g < 1 ? 1 : g > 64 ? 64 : g); }
        if (e->tipo != PR_E_FORMA && e->relleno != PR_NADA && !L->tn) e->tipo = PR_E_FORMA;   /* una caja de color sin texto: forma */
        if (e->tipo == PR_E_FORMA && e->forma == PR_F_RECT && L->tn && e->relleno == PR_NADA) e->tipo = PR_E_TEXTO;
    }
    if (!L->es_caja && !L->ph[0] && !L->es_pic && !L->es_linea) {       /* el texto de una autoforma va en el centro (como en PowerPoint) */
        if (!L->hay_algn) e->alin = PR_A_CENTRO;
        if (!L->hay_anchor) e->valin = PR_V_MEDIO;
    }
    if (L->alfa < 100) e->opacidad = (uint8_t)(L->alfa < 0 ? 0 : L->alfa);
    if (!L->es_pic) {
        while (L->tn && L->txt[L->tn - 1] == '\n') L->txt[--L->tn] = 0;
        cp(e->texto, PR_TEXTO, L->txt); limpia(e->texto, 1);
        int64_t t = L->sz ? L->sz / 50 : 0;
        if (!t) t = ig(L->ph, "title") || ig(L->ph, "ctrTitle") ? 88 : ig(L->ph, "subTitle") ? 48 : L->ph[0] ? 56 : 36;
        e->tam = (uint16_t)(t < 6 ? 6 : t > 400 ? 400 : t);
        if (L->hay_col_txt) e->color = L->col_txt;
        else e->color = L->col_estilo_txt ? L->col_estilo_txt : L->c->tema[0];   /* el del estilo o tx1 */
        if (ig(L->ph, "title") || ig(L->ph, "ctrTitle")) { e->papel = PR_P_TITULO; if (!L->sz) e->flags |= 0; }
        else if (ig(L->ph, "subTitle")) e->papel = PR_P_SUBTITULO;
        else if (L->ph[0] && !ig(L->ph, "dt") && !ig(L->ph, "ftr") && !ig(L->ph, "sldNum")) e->papel = L->ph_idx == 2 ? PR_P_CUERPO2 : PR_P_CUERPO;
        if (ig(L->ph, "dt") || ig(L->ph, "ftr") || ig(L->ph, "sldNum")) { if (!L->tn) { L->e = 0; return; } }
        if (!L->tn && e->tipo == PR_E_TEXTO && !e->papel) { L->e = 0; return; }   /* cajas de texto vacias: fuera */
        if (e->papel == PR_P_CUERPO && !L->vin_def) {}                       /* las vinetas ya vienen del parrafo */
    } else { e->tipo = PR_E_IMAGEN; e->recorte = 0; e->texto[0] = 0; }
    L->spid[L->dp->nelem] = L->cid;                                       /* SOMA_639 */
    L->dp->nelem++;
    L->e = 0;
}
static int attr_n_padre_cero(const struct lect *L) { return L->fill_ref_idx > 0; }
static void parrafo_cierra(struct lect *L)
{
    if (!L->p_abierto) return;
    L->p_abierto = 0;
    if (L->e && L->p_tiene && !L->p_vin && !L->p_num && !L->p_nada && (ig(L->ph, "body") || ig(L->ph, "obj")) && !L->es_forma_estilo) L->p_vin = 1;   /* el cuerpo hereda las vinetas del patron */
    if (L->e) {
        if (L->p_vin) L->e->flags |= PR_VINETAS;
        if (L->p_num) L->e->flags |= PR_NUMERADA;
    }
    txt_pon(L, "\n");
}
static void lee_diapo(struct cx *c, struct pr_diapo *dp, const char *xml, uint32_t n, const char *rels, uint32_t nrels, const char *lay, uint32_t nlay, const char *mas, uint32_t nmas)
{
    struct lect *L = (struct lect *)hj_alloc((uint32_t)sizeof *L); if (!L) return;
    zero_(L, sizeof *L); L->c = c; L->dp = dp; L->rels = rels; L->nrels = nrels; L->lay = lay; L->nlay = nlay; L->mas = mas; L->nmas = nmas; L->prof = -1;
    struct xr x; zero_(&x, sizeof x); x.s = xml; x.n = n; char v[256];
    int en_bg = 0, bg_hecho = 0, en_tr = 0;
    while (xr_sig(&x)) {
        const char *t = x.tag;
        if (x.cierra) {
            if (ig(t, "sp") || ig(t, "pic") || ig(t, "cxnSp")) { parrafo_cierra(L); if (L->e || ig(t, "sp") || ig(t, "pic") || ig(t, "cxnSp")) elem_acaba(L); }
            else if (ig(t, "grpSp")) { if (L->ng) L->ng--; }
            else if (ig(t, "p") && L->e) parrafo_cierra(L);
            else if (ig(t, "bg")) en_bg = 0;
            else if (ig(t, "transition")) en_tr = 0;
            if (L->prof >= 0) L->prof--;
            continue;
        }
        /* abre (o vacia) */
        if (ig(t, "bg")) en_bg = 1;
        if (en_bg && !bg_hecho) { uint32_t col; if (color_de(c, &x, &col)) { dp->fondo = col; bg_hecho = 1; } }
        if (ig(t, "transition") && !x.vacia) en_tr = 1;
        if (en_tr || ig(t, "transition")) {
            if (ig(t, "transition")) { char s2[16]; dp->trans_ms = (uint16_t)(xr_attr(&x, "spd", s2, sizeof s2) ? (ig(s2, "fast") ? 300 : ig(s2, "slow") ? 1000 : 600) : 600);
                int64_t d = attr_n(&x, "dur", 0); if (d > 0 && d <= 5000) dp->trans_ms = (uint16_t)d; }
            else if (ig(t, "fade") || ig(t, "dissolve")) dp->trans = PR_T_FUNDIDO;
            else if (ig(t, "push") || ig(t, "cover") || ig(t, "pull")) dp->trans = PR_T_EMPUJA;
            else if (ig(t, "wipe") || ig(t, "split") || ig(t, "wheel") || ig(t, "strips")) dp->trans = PR_T_BARRIDO;
            else if (ig(t, "zoom") || ig(t, "newsflash")) dp->trans = PR_T_ZOOM;
            else if (ig(t, "cut")) dp->trans = PR_T_CORTE;
            else if (!ig(t, "transition") && !dp->trans) dp->trans = PR_T_FUNDIDO;   /* las demas (p14:...), como fundido */
        }
        if (ig(t, "cNvPr") && L->e && xr_attr(&x, "name", v, sizeof v) && ig(v, "SOMA-adorno")) L->es_adorno = 1;   /* el adorno del tema, de SOMA: no es un elemento */
        if (ig(t, "cNvPr") && L->e) { L->cid = (int)attr_n(&x, "id", 0); if (xr_attr(&x, "name", v, sizeof v)) L->patron = ig(v, "SOMA-pie") ? 1 : ig(v, "SOMA-numero") ? 2 : ig(v, "SOMA-logo") ? 3 : 0; }   /* SOMA_639 */
        if (ig(t, "grpSp") && !x.vacia) { if (L->ng < 8) { zero_(&L->g[L->ng], sizeof L->g[0]); L->ng++; } else c->avisos++; }
        else if (ig(t, "sp") || ig(t, "pic") || ig(t, "cxnSp")) { elem_empieza(L); L->es_pic = ig(t, "pic"); L->es_linea = ig(t, "cxnSp"); if (L->e && L->es_linea) L->e->tipo = PR_E_FORMA; }
        else if (ig(t, "graphicFrame")) { if (!x.vacia) lee_marco(L, &x); continue; }   /* SOMA_639_PRES_PRO: tablas y graficos */
        else if (L->e || (L->ng && dentro(L, "grpSpPr"))) {
            const char *pa = padre(L, 0);
            if (ig(t, "ph")) { if (!xr_attr(&x, "type", L->ph, sizeof L->ph)) cp(L->ph, sizeof L->ph, "body"); L->ph_idx = attr_n(&x, "idx", -1); }
            else if (ig(t, "off") && ig(pa, "xfrm")) {
                if (dentro(L, "grpSpPr") && L->ng) { L->g[L->ng - 1].ox = attr_n(&x, "x", 0); L->g[L->ng - 1].oy = attr_n(&x, "y", 0); }
                else if (L->e && (dentro(L, "spPr"))) { L->x = attr_n(&x, "x", 0); L->y = attr_n(&x, "y", 0); }
            }
            else if (ig(t, "ext") && ig(pa, "xfrm")) {
                if (dentro(L, "grpSpPr") && L->ng) { L->g[L->ng - 1].ex = attr_n(&x, "cx", 0); L->g[L->ng - 1].ey = attr_n(&x, "cy", 0); }
                else if (L->e && dentro(L, "spPr")) { L->w = attr_n(&x, "cx", 0); L->h = attr_n(&x, "cy", 0); L->hay_xfrm = 1; }
            }
            else if (ig(t, "chOff") && L->ng && dentro(L, "grpSpPr")) { L->g[L->ng - 1].cox = attr_n(&x, "x", 0); L->g[L->ng - 1].coy = attr_n(&x, "y", 0); }
            else if (ig(t, "chExt") && L->ng && dentro(L, "grpSpPr")) { L->g[L->ng - 1].cex = attr_n(&x, "cx", 0); L->g[L->ng - 1].cey = attr_n(&x, "cy", 0); }
            else if (!L->e) {}
            else if (ig(t, "xfrm") && dentro(L, "spPr")) { char s2[8]; if (xr_attr(&x, "flipV", s2, sizeof s2) && (s2[0] == '1' || s2[0] == 't')) L->voltea = 1; }
            else if (ig(t, "prstGeom")) {
                if (xr_attr(&x, "prst", v, sizeof v)) {
                    int f = ig(v, "rect") ? PR_F_RECT : (ig(v, "roundRect") || ig(v, "round2SameRect") || ig(v, "snipRoundRect")) ? PR_F_REDONDO : (ig(v, "ellipse") || ig(v, "flowChartConnector")) ? PR_F_ELIPSE :
                            (ig(v, "line") || ig(v, "straightConnector1")) ? PR_F_LINEA : (ig(v, "rightArrow") || ig(v, "leftArrow") || ig(v, "notchedRightArrow")) ? PR_F_FLECHA :
                            (ig(v, "triangle") || ig(v, "rtTriangle")) ? PR_F_TRIANGULO : (ig(v, "star5") || ig(v, "star4") || ig(v, "star6") || ig(v, "star7") || ig(v, "star8")) ? PR_F_ESTRELLA : PR_F_RECT;
                    if (!L->es_pic) { L->e->forma = (uint8_t)f; if (f != PR_F_RECT) L->e->tipo = PR_E_FORMA; if (f == PR_F_LINEA) L->es_linea = 1; }
                }
            }
            else if (ig(t, "fillRef")) L->fill_ref_idx = (int)attr_n(&x, "idx", 0);
            else if (ig(t, "noFill") && ig(pa, "spPr")) L->fill_sp = 2;
            else if (ig(t, "noFill") && ig(pa, "ln")) L->ln_fill = 2;
            else if (ig(t, "ln") && dentro(L, "spPr")) { L->hay_ln = 1; L->ln_w = attr_n(&x, "w", 12700); }
            else if ((ig(t, "srgbClr") || ig(t, "schemeClr") || ig(t, "sysClr") || ig(t, "prstClr"))) {
                uint32_t col; int ok = color_de(c, &x, &col);
                const char *ab = padre(L, 1);
                if (ok && ig(pa, "solidFill") && ig(ab, "spPr") && L->fill_sp != 2) { L->col_fill = col; L->fill_sp = 1; }
                else if (ok && ig(pa, "solidFill") && ig(ab, "ln") && L->ln_fill != 2) { L->col_ln = col; L->ln_fill = 1; }
                else if (ok && ig(pa, "gs") && dentro(L, "spPr") && !L->fill_sp) { L->col_fill = col; L->fill_sp = 1; }
                else if (ok && ig(pa, "fillRef") && !L->fill_sp && attr_n_padre_cero(L)) { L->col_fill = col; L->fill_sp = 1; }   /* el estilo de la forma (p:style) */
                else if (ok && ig(pa, "lnRef") && !L->ln_fill && L->e->tipo == PR_E_FORMA) { L->col_ln = col; L->ln_fill = 1; }
                else if (ok && ig(pa, "fontRef")) L->col_estilo_txt = col ? col : 0x000001;
                else if (ok && ig(pa, "solidFill") && (ig(ab, "rPr") || ig(ab, "defRPr") || ig(ab, "endParaRPr")) && !L->hay_col_txt && !ig(ab, "endParaRPr")) { L->col_txt = col; L->hay_col_txt = 1; }
            }
            else if (ig(t, "alpha") && dentro(L, "spPr") && !dentro(L, "ln") && L->fill_sp == 1) L->alfa = (int)(attr_n(&x, "val", 100000) / 1000);
            else if (ig(t, "blip")) {
                if (L->es_pic && L->patron == 3 && c->p->logo[0]) {}       /* SOMA_639: el logo del patron, una vez */
                else if (L->es_pic && xr_attr(&x, "embed", v, sizeof v)) {
                    char tg[256], ruta[300];
                    if (rel_de(L->rels, L->nrels, v, 0, tg, sizeof tg)) {
                        ruta_parte("ppt/slides", tg, ruta, sizeof ruta);
                        uint32_t bn = 0; uint8_t *b = zr_lee(c->zip, c->nzip, ruta, &bn);
                        if (b && bn && c->m->n < PR_MEDIOS) {
                            struct pr_medio *md = &c->m->m[c->m->n]; md->d = b; md->n = bn;
                            const char *pe = ruta + sl_(ruta); while (pe > ruta && pe[-1] != '.' && pe[-1] != '/') pe--;
                            uint32_t k = 0; for (; pe[k] && k < 7; k++) { char ch = pe[k]; md->ext[k] = ch >= 'A' && ch <= 'Z' ? (char)(ch + 32) : ch; } md->ext[k] = 0;
                            char r2[16] = "pptx:"; uint32_t q = 5; int nn = c->m->n; char dg[8]; int nd = 0; do { dg[nd++] = (char)('0' + nn % 10); nn /= 10; } while (nn); while (nd) r2[q++] = dg[--nd]; r2[q] = 0;
                            cp(L->e->ruta, PR_RUTA, r2); c->m->n++;
                        } else { if (b) hj_free(b); c->avisos++; }
                    }
                }
            }
            else if (ig(t, "cNvSpPr")) { char s2[8]; if (xr_attr(&x, "txBox", s2, sizeof s2) && (s2[0] == '1' || s2[0] == 't')) L->es_caja = 1; }
            else if (ig(t, "bodyPr")) { if (xr_attr(&x, "anchor", v, sizeof v)) L->hay_anchor = 1; if (xr_attr(&x, "anchor", v, sizeof v)) L->e->valin = (uint8_t)(ig(v, "ctr") ? PR_V_MEDIO : ig(v, "b") ? PR_V_ABAJO : PR_V_ARRIBA); }
            else if (ig(t, "p") && ig(pa, "txBody")) {
                if (!x.vacia) { L->p_abierto = 1; L->p_vin = 0; L->p_num = 0; L->p_nada = 0; L->p_tiene = 0; }
                else txt_pon(L, "\n");
            }
            else if (ig(t, "pPr") && L->p_abierto) {
                int64_t lvl = attr_n(&x, "lvl", 0); for (int64_t k = 0; k < lvl && k < 4; k++) txt_pon(L, "\t");
                if (xr_attr(&x, "algn", v, sizeof v)) L->hay_algn = 1;
                if (xr_attr(&x, "algn", v, sizeof v)) L->e->alin = (uint8_t)(ig(v, "ctr") ? PR_A_CENTRO : ig(v, "r") ? PR_A_DER : PR_A_IZQ);
            }
            else if (ig(t, "buChar") && L->p_abierto) L->p_vin = 1;
            else if (ig(t, "buAutoNum") && L->p_abierto) L->p_num = 1;
            else if (ig(t, "buNone") && L->p_abierto) L->p_nada = 1;
            else if (ig(t, "rPr") && L->primer_run) {
                int64_t sz = attr_n(&x, "sz", 0); if (sz) L->sz = sz;
                char s2[8]; if (xr_attr(&x, "b", s2, sizeof s2) && (s2[0] == '1' || s2[0] == 't')) L->e->flags |= PR_NEGRITA;
                if (xr_attr(&x, "i", s2, sizeof s2) && (s2[0] == '1' || s2[0] == 't')) L->e->flags |= PR_CURSIVA;
            }
            else if (ig(t, "latin") && ig(pa, "rPr") && L->primer_run) {
                if (xr_attr(&x, "typeface", v, sizeof v)) { int serif = 0, mono = 0; for (const char *s = v; *s; s++) { if ((s[0] | 32) == 's' && (s[1] | 32) == 'e' && (s[2] | 32) == 'r' && (s[3] | 32) == 'i' && (s[4] | 32) == 'f') serif = 1; if ((s[0] | 32) == 'c' && (s[1] | 32) == 'o' && (s[2] | 32) == 'u' && (s[3] | 32) == 'r') mono = 1; }
                    if (ig(v, "Times New Roman") || ig(v, "Georgia") || ig(v, "Cambria") || ig(v, "Garamond") || ig(v, "Book Antiqua")) serif = 1;
                    if (ig(v, "Consolas") || ig(v, "Courier New") || ig(v, "Menlo")) mono = 1;
                    if (serif && !L->e->familia) { L->e->familia = PR_FAM_SERIF; }
                    if (mono) { L->e->familia = PR_FAM_MONO; } }
            }
            else if (ig(t, "t") && dentro(L, "r") && !x.vacia) {
                char tx[PR_TEXTO]; xr_texto(&x, "t", tx, sizeof tx); txt_pon(L, tx); L->primer_run = 0; L->p_tiene = 1;
                continue;                                                    /* xr_texto ya se ha comido el </a:t> */
            }
            else if (ig(t, "br") && L->p_abierto) txt_pon(L, " ");
        }
        if (!x.vacia && L->prof + 1 < PILA) { L->prof++; cp(L->pila[L->prof], sizeof L->pila[0], t); }
        else if (!x.vacia) c->avisos++;
    }
    lee_timing(L, xml, n);                                                /* SOMA_639_PRES_PRO: las animaciones */
    /* los cuerpos de los huecos sin vineta dicha llevan las del patron (PowerPoint pone vinetas en el cuerpo) */
    for (int k = 0; k < dp->nelem; k++) { struct pr_elem *e = &dp->e[k]; if ((e->papel == PR_P_CUERPO || e->papel == PR_P_CUERPO2) && !(e->flags & (PR_VINETAS | PR_NUMERADA))) e->flags |= 0; }
    hj_free(L);
}
static void lee_notas(struct cx *c, struct pr_diapo *dp, const char *xml, uint32_t n)
{
    struct xr x; zero_(&x, sizeof x); x.s = xml; x.n = n; int cuerpo = 0, en_sp = 0; uint32_t k = 0; char tx[PR_NOTAS];
    (void)c;
    while (xr_sig(&x)) {
        if (ig(x.tag, "sp")) { en_sp = !x.cierra; if (x.cierra) cuerpo = 0; continue; }
        if (!en_sp) continue;
        if (ig(x.tag, "ph") && !x.cierra) { char t[16]; cuerpo = xr_attr(&x, "type", t, sizeof t) && ig(t, "body"); }
        else if (cuerpo && ig(x.tag, "t") && !x.cierra && !x.vacia) { xr_texto(&x, "t", tx, sizeof tx); for (uint32_t i = 0; tx[i] && k + 1 < PR_NOTAS; i++) dp->notas[k++] = tx[i]; dp->notas[k] = 0; }
        else if (cuerpo && ig(x.tag, "p") && x.cierra && k && k + 1 < PR_NOTAS && dp->notas[k - 1] != '\n') { dp->notas[k++] = '\n'; dp->notas[k] = 0; }
    }
    while (k && dp->notas[k - 1] == '\n') dp->notas[--k] = 0;
    limpia(dp->notas, 1);
}
void pr_medios_suelta(struct pr_medios *m) { for (int i = 0; i < m->n; i++) if (m->m[i].d) hj_free(m->m[i].d); m->n = 0; }

int pr_lee_pptx(struct pr_pres *p, const uint8_t *d, uint32_t n, struct pr_medios *m, int *avisos, char *err, uint32_t cap)
{
    *avisos = 0; m->n = 0;
    if (!zr_es_zip(d, n)) { cp(err, cap, "No es un archivo de PowerPoint (.pptx)."); return -1; }
    struct cx *c = (struct cx *)hj_alloc((uint32_t)sizeof *c); if (!c) { cp(err, cap, "Sin memoria."); return -1; }
    zero_(c, sizeof *c); c->zip = d; c->nzip = n; c->m = m; c->p = p;
    uint32_t pn = 0, rn = 0, tn = 0; char *pres = lee_parte(c, "ppt/presentation.xml", &pn), *rels = lee_parte(c, "ppt/_rels/presentation.xml.rels", &rn);
    if (!pres || !rels) { if (pres) hj_free(pres); if (rels) hj_free(rels); hj_free(c); cp(err, cap, "No es un PowerPoint (falta ppt/presentation.xml) o est\xc3\xa1 cifrado."); return -1; }
    char tg[256], ruta[300];
    { char *th = 0; if (rel_de(rels, rn, 0, "/theme", tg, sizeof tg)) { ruta_parte("ppt", tg, ruta, sizeof ruta); th = lee_parte(c, ruta, &tn); } lee_tema(c, th, tn); if (th) hj_free(th); }
    /* el tamano y el orden */
    struct xr x; zero_(&x, sizeof x); x.s = pres; x.n = pn; char ids[PR_MAX + 1][24]; int nid = 0, sobran = 0;
    c->cx = 9144000; c->cy = 6858000;
    while (xr_sig(&x)) {
        if (x.cierra) continue;
        if (ig(x.tag, "sldSz")) { c->cx = attr_n(&x, "cx", 9144000); c->cy = attr_n(&x, "cy", 6858000); }
        else if (ig(x.tag, "sldId")) { if (nid < PR_MAX) {
            /* el r:id (con prefijo; xr_attr no distingue el "id" numerico del "r:id") */
            const char *a = x.attr; uint32_t na = x.nattr; ids[nid][0] = 0;
            for (uint32_t i = 0; i + 5 < na; i++) if (a[i] == 'r' && a[i + 1] == ':' && a[i + 2] == 'i' && a[i + 3] == 'd' && a[i + 4] == '=') { uint32_t j = i + 6, k = 0; while (j < na && a[j] != '"' && a[j] != '\'' && k + 1 < sizeof ids[0]) ids[nid][k++] = a[j++]; ids[nid][k] = 0; break; }
            if (ids[nid][0]) nid++; } else sobran++; }
    }
    if (c->cx < 100000 || c->cy < 100000) { c->cx = 9144000; c->cy = 6858000; }
    int ancho43 = c->cx * 10 < c->cy * 15;                                  /* mas estrecho que 3:2: 4:3 */
    c->W = ancho43 ? 1440 : 1920;
    /* el nombre */
    char nombre[PR_NOMBRE] = "Presentaci\xc3\xb3n";
    { uint32_t kn = 0; char *core = lee_parte(c, "docProps/core.xml", &kn); if (core) { struct xr y; zero_(&y, sizeof y); y.s = core; y.n = kn; while (xr_sig(&y)) if (!y.cierra && ig(y.tag, "title") && !y.vacia) { char t2[PR_NOMBRE]; xr_texto(&y, "title", t2, sizeof t2); if (t2[0]) cp(nombre, sizeof nombre, t2); break; } hj_free(core); } }
    /* tema de SOMA segun lo claro u oscuro del fondo del PowerPoint */
    uint32_t bg = c->tema[1]; int lum = (int)(((bg >> 16) & 255) * 3 + ((bg >> 8) & 255) * 6 + (bg & 255)) / 10;
    limpia(nombre, 0);
    pr_nueva(p, nombre, lum < 110 ? 0 : 1, ancho43); p->n = 0;
    for (int i = 0; i < nid; i++) {
        if (!rel_de(rels, rn, ids[i], 0, tg, sizeof tg)) { c->avisos++; continue; }
        char parte[300]; ruta_parte("ppt", tg, parte, sizeof parte);
        uint32_t sn = 0, srn = 0, ln = 0, lrn = 0, mn_ = 0; char *sx = lee_parte(c, parte, &sn);
        if (!sx) { c->avisos++; continue; }
        char *sr = rels_de(c, parte, &srn), *lay = 0, *lr = 0, *mas = 0;
        char lp[300] = { 0 }, mp[300] = { 0 }, dir[256]; dir_de(parte, dir, sizeof dir);
        if (rel_de(sr, srn, 0, "/slideLayout", tg, sizeof tg)) { ruta_parte(dir, tg, lp, sizeof lp); lay = lee_parte(c, lp, &ln); lr = rels_de(c, lp, &lrn); }
        if (lr && rel_de(lr, lrn, 0, "/slideMaster", tg, sizeof tg)) { char ld[256]; dir_de(lp, ld, sizeof ld); ruta_parte(ld, tg, mp, sizeof mp); mas = lee_parte(c, mp, &mn_); }
        struct pr_diapo *dp = &p->d[p->n++]; zero_(dp, sizeof *dp); dp->fondo = PR_NADA; dp->diseno = PR_D_BLANCO; dp->trans = PR_T_CORTE; dp->trans_ms = 500;
        { struct xr y; zero_(&y, sizeof y); y.s = sx; y.n = sn; while (xr_sig(&y)) if (ig(y.tag, "sld") && !y.cierra) { char s2[8]; if (xr_attr(&y, "show", s2, sizeof s2) && (s2[0] == '0' || s2[0] == 'f')) dp->oculta = 1; break; } }
        lee_diapo(c, dp, sx, sn, sr, srn, lay, ln, mas, mn_);
        if (dp->fondo == PR_NADA) {                                       /* sin fondo propio: el del diseno, el del patron o el del tema */
            const char *fx[2] = { lay, mas }; uint32_t fn[2] = { ln, mn_ };
            for (int q = 0; q < 2 && dp->fondo == PR_NADA; q++) if (fx[q]) { struct xr y; zero_(&y, sizeof y); y.s = fx[q]; y.n = fn[q]; int en = 0; while (xr_sig(&y)) { if (ig(y.tag, "bg")) { if (y.cierra) break; en = 1; continue; } uint32_t col; if (en && !y.cierra && color_de(c, &y, &col)) { dp->fondo = col; break; } } }
            if (dp->fondo == PR_NADA) dp->fondo = c->tema[1];
        }
        int t = -1, s = -1, cb = -1; for (int k = 0; k < dp->nelem; k++) { if (dp->e[k].papel == PR_P_TITULO && t < 0) t = k; if (dp->e[k].papel == PR_P_SUBTITULO && s < 0) s = k; if (dp->e[k].papel == PR_P_CUERPO && cb < 0) cb = k; }
        dp->diseno = (uint8_t)(t >= 0 && s >= 0 && cb < 0 ? PR_D_PORTADA : t >= 0 && cb >= 0 ? PR_D_TITULO_TEXTO : t >= 0 ? PR_D_SOLO_TITULO : PR_D_BLANCO);
        if (sr && rel_de(sr, srn, 0, "/notesSlide", tg, sizeof tg)) { char np[300]; uint32_t nn = 0; ruta_parte(dir, tg, np, sizeof np); char *nx = lee_parte(c, np, &nn); if (nx) { lee_notas(c, dp, nx, nn); hj_free(nx); } }
        hj_free(sx); if (sr) hj_free(sr); if (lay) hj_free(lay); if (lr) hj_free(lr); if (mas) hj_free(mas);
    }
    hj_free(pres); hj_free(rels);
    *avisos = c->avisos + sobran;
    hj_free(c);
    if (!p->n) { pr_nueva(p, nombre, 1, ancho43); cp(err, cap, "El PowerPoint no tiene diapositivas que SOMA entienda."); pr_medios_suelta(m); return -1; }
    return 0;
}
