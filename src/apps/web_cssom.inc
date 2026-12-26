/* SOMA_1003_CSSOM (incluido en web_js_dom.c): lo que un script escribe y lee en el.style, en cssText y en las reglas. Un valor que no vale no se
 * guarda y queda el de antes; uno que vale se devuelve como lo escriben los navegadores ("0" -> "0px", "#123" -> "rgb(17, 34, 51)"). Los atajos de
 * cuatro lados (margin, padding, inset, border-*, border-radius) se guardan por lados y se juntan al leerlos.
 * co_valor() mira un valor; struct cobl es el bloque entero; co_lee / co_escribe lo pasan de texto a bloque y al reves. */
uint32_t wc_parse_color(const char *s, int *ok);
int wc_valor_vale(const char *prop, const char *v, uint32_t n);
enum { CT_ID = 1, CT_NUM, CT_LEN, CT_PCT, CT_ANG, CT_TIME, CT_FR, CT_RES, CT_MATH, CT_COL, CT_IMG, CT_STR, CT_FN, CT_COMA, CT_BARRA, CT_LIN };
struct ctok { uint8_t t, neg, cero, ent; uint32_t o, n; const char *s; uint32_t sn; };      /* o, n: ya escrito, en el bufer; s, sn: como venia */
#define CO_TK 96
static int co_en(const char *lista, const char *v, uint32_t n)           /* esta v en la lista separada por espacios */
{
    if (!lista || !n) return 0;
    for (const char *p = lista; *p; ) { const char *q = p; while (*q && *q != ' ') q++; if ((uint32_t)(q - p) == n && wu_strnieq(p, v, n)) return 1; p = *q ? q + 1 : q; }
    return 0;
}
#define CO_GLOB "inherit initial unset revert revert-layer"
/* el numero que empieza en *pp, como lo escribe un navegador: seis cifras, sin ceros de mas. 0 = no hay numero */
static int co_num(const char **pp, const char *e, struct wb *b, int *neg, int *cero, int *ent)
{
    const char *p = *pp; int ng = 0, pto = 0, any = 0, dec = 0, ex = 0; int64_t m = 0;
    if (p < e && (*p == '+' || *p == '-')) ng = *p++ == '-';
    for (; p < e && ((*p >= '0' && *p <= '9') || (*p == '.' && !pto && p + 1 < e && p[1] >= '0' && p[1] <= '9')); p++) {
        if (*p == '.') { pto = 1; continue; }
        any = 1; if (m < 100000000000000LL) { m = m * 10 + (*p - '0'); if (pto) dec++; } else if (!pto) ex++;
    }
    if (!any) return 0;
    *ent = !pto;
    if (p < e && (*p == 'e' || *p == 'E')) { const char *q = p + 1; int s = 1, v = 0; if (q < e && (*q == '+' || *q == '-')) s = *q++ == '-' ? -1 : 1; if (q < e && *q >= '0' && *q <= '9') { while (q < e && *q >= '0' && *q <= '9') { if (v < 40) v = v * 10 + (*q - '0'); q++; } ex += s * v; p = q; *ent = 0; } }
    dec -= ex; while (dec < 0 && m < 100000000000000LL) { m *= 10; dec++; }
    if (dec < 0) dec = 0;
    char d[24]; int n = 0; do { d[n++] = (char)('0' + m % 10); m /= 10; } while (m); while (n <= dec && n < 23) d[n++] = '0';      /* al reves: d[0] es la ultima */
    int sig = n; while (sig > 1 && d[sig - 1] == '0') sig--;             /* cifras que cuentan */
    int fuera = sig - 6; if (fuera > dec) fuera = dec;
    if (fuera > 0) { int lleva = d[fuera - 1] >= '5'; for (int i = 0; i < fuera; i++) d[i] = '0'; for (int i = fuera; lleva && i < 23; i++) { if (i >= n) { d[n++] = '1'; break; } if (d[i] == '9') d[i] = '0'; else { d[i]++; lleva = 0; } } }
    int z = 0; while (z < dec && z < n && d[z] == '0') z++;
    int todo = 1; for (int i = 0; i < n; i++) if (d[i] != '0') todo = 0;
    *neg = ng && !todo; *cero = todo; if (*neg) wb_addc(b, '-');
    int i = n - 1; while (i > dec && d[i] == '0') i--;
    for (; i >= z || i >= dec; i--) { if (i == dec - 1) wb_addc(b, '.'); wb_addc(b, d[i]); }
    *pp = p; return 1;
}
static void co_color(struct wb *b, uint32_t c)
{
    uint32_t a = c >> 24; wb_add(b, a == 255 ? "rgb(" : "rgba("); wb_addint(b, (int)(c >> 16 & 255)); wb_add(b, ", "); wb_addint(b, (int)(c >> 8 & 255)); wb_add(b, ", "); wb_addint(b, (int)(c & 255));
    if (a != 255) { wb_add(b, ", "); uint32_t k = (a * 100 + 127) / 255; if ((k * 255 + 50) / 100 != a) { k = (a * 1000 + 127) / 255; wb_add(b, "0."); wb_addc(b, (char)('0' + k / 100)); wb_addc(b, (char)('0' + k / 10 % 10)); if (k % 10) wb_addc(b, (char)('0' + k % 10)); } else if (!k) wb_addc(b, '0'); else { wb_add(b, "0."); wb_addc(b, (char)('0' + k / 10)); if (k % 10) wb_addc(b, (char)('0' + k % 10)); } }
    wb_addc(b, ')');
}
static const char *co_cierra(const char *p, const char *e)               /* p: detras de '('; donde esta su ')' (o e) */
{
    int d = 1; for (; p < e; p++) { if (*p == '\\' && p + 1 < e) { p++; continue; } if (*p == '"' || *p == '\'') { char q = *p++; while (p < e && *p != q) { if (*p == '\\' && p + 1 < e) p++; p++; } if (p >= e) return e; continue; } if (*p == '(') d++; else if (*p == ')' && !--d) return p; }
    return e;
}
static int co_ident(char c) { return wu_isalnum(c) || c == '-' || c == '_' || (unsigned char)c >= 0x80 || c == '\\'; }
#define CO_MATH "calc min max clamp round mod rem abs sign sin cos tan asin acos atan atan2 pow sqrt hypot log exp -webkit-calc calc-size anchor anchor-size"
#define CO_COLF "rgb rgba hsl hsla hwb lab lch oklab oklch color color-mix light-dark contrast-color"
#define CO_IMGF "url src linear-gradient radial-gradient conic-gradient repeating-linear-gradient repeating-radial-gradient repeating-conic-gradient image-set cross-fade element paint image -webkit-gradient -webkit-linear-gradient -webkit-radial-gradient -webkit-repeating-linear-gradient -webkit-repeating-radial-gradient -webkit-image-set -webkit-cross-fade -moz-linear-gradient -o-linear-gradient -ms-linear-gradient"
#define CO_LONG "px em rem vw vh vmin vmax ch ex cm mm in pt pc q svw svh lvw lvh dvw dvh vi vb svi svb lvi lvb dvi dvb svmin svmax lvmin lvmax dvmin dvmax cqw cqh cqi cqb cqmin cqmax lh rlh cap rcap ic ric rch rex"
static int co_trocea(const char *v, uint32_t n, struct wb *b, struct ctok *k, int dentro);
static void co_junta(const struct wb *b, const struct ctok *k, int n, struct wb *o)
{
    for (int i = 0; i < n; i++) { if (i && k[i].t != CT_COMA) wb_addc(o, ' '); wb_addn(o, b->p + k[i].o, k[i].n); }
}
/* lo de dentro de una funcion, con los espacios en su sitio. -1: no se entiende */
static int co_dentro(const char *v, uint32_t n, struct wb *o)
{
    struct ctok *k = (struct ctok *)kmalloc(sizeof *k * CO_TK); struct wb b = {0}; int c = k ? co_trocea(v, n, &b, k, 1) : -1;
    if (c >= 0) co_junta(&b, k, c, o);
    wb_free(&b); if (k) kfree(k); return c;
}
/* trocea un valor. dentro: en una funcion (admite + y *). Devuelve cuantos trozos, o -1 si algo no vale */
static int co_trocea(const char *v, uint32_t n, struct wb *b, struct ctok *k, int dentro)
{
    const char *p = v, *e = v + n; int c = 0; static int hondo; if (hondo > 12) return -1;
    while (p < e) {
        if (wu_isspace(*p)) { p++; continue; }
        if (p + 1 < e && p[0] == '/' && p[1] == '*') { p += 2; while (p + 1 < e && !(p[0] == '*' && p[1] == '/')) p++; p += 2; continue; }
        if (c >= CO_TK) return -1;
        struct ctok *t = &k[c++]; memset(t, 0, sizeof *t); t->o = b->len; t->s = p;
        char x = *p; int sg = (x == '+' || x == '-') && p + 1 < e && ((p[1] >= '0' && p[1] <= '9') || (p[1] == '.' && p + 2 < e && p[2] >= '0' && p[2] <= '9'));
        if ((x >= '0' && x <= '9') || sg || (x == '.' && p + 1 < e && p[1] >= '0' && p[1] <= '9')) {
            int ng, ce, en; if (!co_num(&p, e, b, &ng, &ce, &en)) return -1;
            t->neg = (uint8_t)ng; t->cero = (uint8_t)ce; t->ent = (uint8_t)en; t->t = CT_NUM;
            if (p < e && *p == '%') { p++; wb_addc(b, '%'); t->t = CT_PCT; }
            else if (p < e && co_ident(*p)) {
                const char *u = p; while (p < e && co_ident(*p)) p++; uint32_t un = (uint32_t)(p - u);
                t->t = co_en(CO_LONG, u, un) ? CT_LEN : co_en("deg grad rad turn", u, un) ? CT_ANG : co_en("s ms", u, un) ? CT_TIME : co_en("fr", u, un) ? CT_FR : co_en("dpi dpcm dppx x hz khz", u, un) ? CT_RES : 0;
                if (!t->t) { if (!dentro) return -1; t->t = CT_NUM; }
                for (uint32_t i = 0; i < un; i++) wb_addc(b, t->t == CT_NUM ? u[i] : wu_lower(u[i]));
            }
        } else if (x == '"' || x == '\'') {
            p++; wb_addc(b, '"'); while (p < e && *p != x) { if (*p == '\n') return -1; if (*p == '\\' && p + 1 < e) { if (p[1] == x && x == '\'') { p++; } else { wb_addc(b, *p++); } } else if (*p == '"') wb_addc(b, '\\'); wb_addc(b, *p++); }
            if (p < e) p++;
            wb_addc(b, '"'); t->t = CT_STR;
        } else if (x == '#') {
            const char *q = p + 1; while (q < e && co_ident(*q)) q++; char z[12]; uint32_t zn = (uint32_t)(q - p); int ok = 0; uint32_t col = 0;
            if (zn < sizeof z && (zn == 4 || zn == 5 || zn == 7 || zn == 9)) { memcpy(z, p, zn); z[zn] = 0; ok = 1; for (uint32_t i = 1; i < zn; i++) if (!wu_ishex(z[i])) ok = 0; if (ok) col = wc_parse_color(z, &ok); }
            if (!ok) { if (!dentro) return -1; wb_addn(b, p, zn); t->t = CT_ID; } else { co_color(b, col); t->t = CT_COL; }
            p = q;
        } else if (x == ',') { p++; wb_addc(b, ','); t->t = CT_COMA; }
        else if (x == '/') { p++; wb_addc(b, '/'); t->t = CT_BARRA; }
        else if (x == '[') { const char *q = p; while (q < e && *q != ']') q++; if (q >= e) return -1; wb_addc(b, '['); q++; const char *r = p + 1; int hay = 0; while (r < q - 1) { while (r < q - 1 && wu_isspace(*r)) r++; const char *w = r; while (r < q - 1 && !wu_isspace(*r)) r++; if (r > w) { if (hay) wb_addc(b, ' '); wb_addn(b, w, (uint32_t)(r - w)); hay = 1; } } wb_addc(b, ']'); p = q; t->t = CT_LIN; }
        else if (dentro && (x == '+' || x == '-' || x == '*' || x == '<' || x == '>' || x == '=' || x == ':') && !(x == '-' && p + 1 < e && co_ident(p[1]))) { wb_addc(b, x); p++; t->t = CT_ID; }
        else if (x == '(' && dentro) { const char *q = co_cierra(p + 1, e); wb_addc(b, '('); hondo++; int r = co_dentro(p + 1, (uint32_t)(q - p - 1), b); hondo--; if (r < 0) return -1; wb_addc(b, ')'); p = q < e ? q + 1 : e; t->t = CT_MATH; }
        else if (co_ident(x)) {
            const char *q = p; while (q < e && co_ident(*q)) { if (*q == '\\' && q + 1 < e) q++; q++; }
            uint32_t m = (uint32_t)(q - p);
            if (q < e && *q == '(') {
                const char *f = co_cierra(q + 1, e); uint32_t dn = (uint32_t)(f - q - 1); const char *di = q + 1; const char *fin = f < e ? f + 1 : e;
                if (co_en("url src", p, m)) {
                    while (dn && wu_isspace(*di)) di++, dn--;
                    while (dn && wu_isspace(di[dn - 1])) dn--;
                    wb_add(b, "url(\""); if (dn >= 2 && (*di == '"' || *di == '\'') && di[dn - 1] == *di) di++, dn -= 2;
                    for (uint32_t i = 0; i < dn; i++) { if (di[i] == '"' && (!i || di[i - 1] != '\\')) wb_addc(b, '\\'); wb_addc(b, di[i]); }
                    wb_add(b, "\")"); t->t = CT_IMG;
                } else if (co_en("rgb rgba hsl hsla hwb", p, m) && !wu_starts(di, "from")) {
                    struct ctok *k2 = (struct ctok *)kmalloc(sizeof *k2 * CO_TK); struct wb b2 = {0}; hondo++; int c2 = k2 ? co_trocea(di, dn, &b2, k2, 1) : -1, val = 0, mate = 0; hondo--;
                    for (int i = 0; i < c2; i++) { if (k2[i].t == CT_MATH) mate = 1; if (k2[i].t != CT_COMA && k2[i].t != CT_BARRA) val++; }
                    wb_free(&b2); if (k2) kfree(k2);
                    if (c2 < 0 || val < 3 || val > 4) return -1;
                    char z[120]; int ok = 0; uint32_t col = 0; uint32_t zn = (uint32_t)(fin - p); if (zn < sizeof z - 1) { memcpy(z, p, zn); if (f >= e) z[zn++] = ')'; z[zn] = 0; col = wc_parse_color(z, &ok); }
                    if (ok) co_color(b, col); else if (mate || zn >= sizeof z - 1) { wb_addn(b, p, (uint32_t)(fin - p)); } else return -1;
                    t->t = CT_COL;
                } else {
                    for (uint32_t i = 0; i < m; i++) wb_addc(b, wu_lower(p[i]));
                    wb_addc(b, '('); hondo++; int r = co_dentro(di, dn, b); hondo--; if (r < 0) return -1;
                    wb_addc(b, ')'); t->t = co_en(CO_MATH, p, m) ? CT_MATH : co_en(CO_COLF, p, m) ? CT_COL : co_en(CO_IMGF, p, m) ? CT_IMG : CT_FN;
                }
                p = fin;
            } else {
                wb_addn(b, p, m); t->t = CT_ID; p = q;
            }
        } else return -1;
        t->n = b->len - t->o; t->sn = (uint32_t)(p - t->s);
        if (p > e) p = e;
    }
    return b->err ? -1 : c;
}
static const struct cop { const char *p; char g[4]; const char *kw; } CO_P[] = {
    { "width height min-width min-height inline-size block-size min-inline-size min-block-size", "P", "auto min-content max-content fit-content stretch -webkit-fill-available -webkit-min-content -webkit-max-content -webkit-fit-content intrinsic min-intrinsic -moz-available" },
    { "max-width max-height max-inline-size max-block-size", "P", "none min-content max-content fit-content stretch -webkit-fill-available -webkit-min-content -webkit-max-content -webkit-fit-content" },
    { "flex-basis", "P", "auto content min-content max-content fit-content" },
    { "top right bottom left inset-block-start inset-block-end inset-inline-start inset-inline-end", "L", "auto" },
    { "margin-top margin-right margin-bottom margin-left margin-block-start margin-block-end margin-inline-start margin-inline-end", "L", "auto" },
    { "margin inset", "4L", "auto" }, { "margin-inline margin-block inset-inline inset-block", "2L", "auto" }, { "padding", "4P", "" }, { "padding-inline padding-block", "2P", "" },
    { "padding-top padding-right padding-bottom padding-left padding-block-start padding-block-end padding-inline-start padding-inline-end", "P", "" },
    { "scroll-margin", "4L", "" }, { "scroll-padding", "4P", "auto" }, { "scroll-margin-top scroll-margin-right scroll-margin-bottom scroll-margin-left text-indent outline-offset text-underline-offset", "L", "auto" }, { "scroll-padding-top scroll-padding-right scroll-padding-bottom scroll-padding-left", "P", "auto" },
    { "border-top-width border-right-width border-bottom-width border-left-width outline-width column-rule-width", "P", "thin medium thick" }, { "border-width", "4P", "thin medium thick" },
    { "border-radius", "R", "" }, { "border-top-left-radius border-top-right-radius border-bottom-left-radius border-bottom-right-radius border-spacing", "2P", "" },
    { "gap grid-gap", "2P", "normal" }, { "row-gap column-gap grid-row-gap grid-column-gap", "P", "normal" }, { "column-width", "P", "auto" }, { "letter-spacing word-spacing", "L", "normal" },
    { "font-size", "P", "xx-small x-small small medium large x-large xx-large xxx-large larger smaller math" }, { "perspective", "P", "none" }, { "vertical-align", "L", "baseline sub super top text-top middle bottom text-bottom" },
    { "line-height", "H", "normal" }, { "tab-size -moz-tab-size", "H", "" }, { "stroke-width", "H", "" }, { "stroke-dashoffset", "J", "" },
    { "border-top-style border-right-style border-bottom-style border-left-style column-rule-style", "K", "none hidden dotted dashed solid double groove ridge inset outset" }, { "outline-style", "K", "auto none dotted dashed solid double groove ridge inset outset" }, { "border-style", "K4", "none hidden dotted dashed solid double groove ridge inset outset" },
    { "color background-color border-top-color border-right-color border-bottom-color border-left-color outline-color text-decoration-color column-rule-color stop-color flood-color lighting-color -webkit-text-fill-color -webkit-text-stroke-color -webkit-tap-highlight-color text-emphasis-color border-inline-start-color border-inline-end-color border-block-start-color border-block-end-color", "C", "" },
    { "caret-color accent-color", "C", "auto" }, { "border-color", "C4", "" },
    { "border border-top border-right border-bottom border-left outline column-rule border-inline border-block border-inline-start border-inline-end border-block-start border-block-end", "B", "none hidden dotted dashed solid double groove ridge inset outset auto thin medium thick" },
    { "opacity fill-opacity stroke-opacity stop-opacity flood-opacity shape-image-threshold", "O", "" }, { "z-index", "I", "auto" }, { "order", "I", "" }, { "column-count", "I", "auto" }, { "orphans widows", "I", "" },
    { "flex-grow flex-shrink stroke-miterlimit", "N", "" }, { "animation-iteration-count", "*", 0 }, { "zoom", "O", "normal" }, { "font-weight", "W", "normal bold bolder lighter" }, { "-webkit-line-clamp", "I", "none" },
    { "transform", "T", "none" }, { "filter backdrop-filter", "F", "none" }, { "background-image mask-image border-image-source list-style-image", "G", "none" }, { "box-shadow text-shadow", "S", "none" },
    { "background-position object-position transform-origin perspective-origin mask-position", "Q", "left right top bottom center x-start x-end y-start y-end auto" },
    { "background-size mask-size", "Q", "auto cover contain" }, { "background-position-x", "Q", "left right center x-start x-end" }, { "background-position-y", "Q", "top bottom center y-start y-end" },
    { "background-repeat mask-repeat", "Mc", "repeat repeat-x repeat-y no-repeat space round" }, { "background-attachment", "Mc", "scroll fixed local" }, { "background-clip", "Mc", "border-box padding-box content-box text border-area" }, { "background-origin", "Mc", "border-box padding-box content-box" },
    { "background mask", "Z", "none repeat repeat-x repeat-y no-repeat space round scroll fixed local border-box padding-box content-box text left right top bottom center auto cover contain no-clip fill-box stroke-box view-box add subtract intersect exclude alpha luminance match-source" },
    { "display", "K2", "none block inline inline-block flex inline-flex grid inline-grid table table-row table-cell inline-table list-item contents flow-root table-caption table-row-group table-header-group table-footer-group table-column table-column-group flow ruby ruby-text -webkit-box -webkit-inline-box -webkit-flex -webkit-inline-flex math run-in" },
    { "position", "K", "static relative absolute fixed sticky -webkit-sticky" }, { "float", "K", "none left right inline-start inline-end" }, { "clear", "K", "none left right both inline-start inline-end" }, { "visibility", "K", "visible hidden collapse" }, { "box-sizing", "K", "content-box border-box" },
    { "overflow", "K2", "visible hidden scroll auto clip overlay" }, { "overflow-x overflow-y overflow-block overflow-inline", "K", "visible hidden scroll auto clip overlay" }, { "overscroll-behavior", "K2", "auto contain none" }, { "overscroll-behavior-x overscroll-behavior-y", "K", "auto contain none" }, { "scroll-behavior", "K", "auto smooth" },
    { "flex-direction", "K", "row row-reverse column column-reverse" }, { "flex-wrap", "K", "nowrap wrap wrap-reverse balance" }, { "flex-flow", "K2", "row row-reverse column column-reverse nowrap wrap wrap-reverse" }, { "flex", "Y", "auto none content min-content max-content fit-content" },
    { "justify-content align-content place-content", "K4", "normal start end center flex-start flex-end left right space-between space-around space-evenly stretch baseline first last safe unsafe" }, { "align-items justify-items place-items align-self justify-self place-self", "K4", "auto normal start end center flex-start flex-end self-start self-end left right stretch baseline first last safe unsafe legacy anchor-center" },
    { "text-align", "K", "start end left right center justify match-parent -webkit-left -webkit-right -webkit-center" }, { "text-align-last", "K", "auto start end left right center justify" }, { "white-space", "K2", "normal nowrap pre pre-wrap pre-line break-spaces collapse preserve wrap" }, { "word-break", "K", "normal break-all keep-all break-word auto-phrase" }, { "overflow-wrap word-wrap", "K", "normal break-word anywhere" },
    { "text-transform", "K2", "none uppercase lowercase capitalize full-width full-size-kana math-auto" }, { "text-decoration-line", "M", "none underline overline line-through blink spelling-error grammar-error" }, { "text-decoration-style", "K", "solid double dotted dashed wavy" }, { "text-decoration-thickness", "P", "auto from-font" },
    { "pointer-events", "K", "auto none visiblepainted visiblefill visiblestroke visible painted fill stroke all bounding-box" }, { "user-select -webkit-user-select", "K", "auto none text all contain" }, { "resize", "K", "none both horizontal vertical block inline" }, { "object-fit", "K", "fill contain cover none scale-down" },
    { "border-collapse", "K", "collapse separate" }, { "table-layout", "K", "auto fixed" }, { "caption-side", "K", "top bottom" }, { "empty-cells", "K", "show hide" }, { "direction", "K", "ltr rtl" }, { "isolation", "K", "auto isolate" }, { "backface-visibility", "K", "visible hidden" }, { "transform-style", "K", "flat preserve-3d" }, { "list-style-position", "K", "inside outside" },
    { "mix-blend-mode", "K", "normal multiply screen overlay darken lighten color-dodge color-burn hard-light soft-light difference exclusion hue saturation color luminosity plus-lighter" }, { "image-rendering", "K", "auto pixelated crisp-edges smooth -webkit-optimize-contrast" }, { "touch-action", "M", "auto none pan-x pan-left pan-right pan-y pan-up pan-down pinch-zoom manipulation" }, { "hyphens", "K", "none manual auto" }, { "font-kerning", "K", "auto normal none" },
    { "writing-mode", "K", "horizontal-tb vertical-rl vertical-lr sideways-rl sideways-lr lr rl tb lr-tb rl-tb tb-rl" }, { "fill-rule clip-rule", "K", "nonzero evenodd" }, { "stroke-linecap", "K", "butt round square" }, { "stroke-linejoin", "K", "miter round bevel" }, { "text-anchor", "K", "start middle end" }, { "scrollbar-width", "K", "auto thin none" }, { "content-visibility", "K", "visible auto hidden" }, { "appearance -webkit-appearance", "K", "auto none textfield menulist-button button checkbox radio menulist searchfield textarea listbox meter progress-bar slider-horizontal push-button square-button" },
    { "animation-direction", "Mc", "normal reverse alternate alternate-reverse" }, { "animation-fill-mode", "Mc", "none forwards backwards both" }, { "animation-play-state", "Mc", "running paused" }, { "transition-duration transition-delay animation-duration animation-delay", "V", "auto" },
    { "cursor", "D", "auto default none context-menu help pointer progress wait cell crosshair text vertical-text alias copy move no-drop not-allowed grab grabbing e-resize n-resize ne-resize nw-resize s-resize se-resize sw-resize w-resize ew-resize ns-resize nesw-resize nwse-resize col-resize row-resize all-scroll zoom-in zoom-out -webkit-grab -webkit-grabbing -webkit-zoom-in -webkit-zoom-out" },
    { "font", "o", "caption icon menu message-box small-caption status-bar" }, { "content", "E", "normal none open-quote close-quote no-open-quote no-close-quote" }, { "grid-template-columns grid-template-rows grid-auto-columns grid-auto-rows", "U", "none auto min-content max-content subgrid masonry" }, { "font-variation-settings font-feature-settings", "e", "normal" },
};
static int co_busca(const char *prop)                                    /* su regla en CO_P, o -1 */
{
    static struct { char n[36]; int16_t i; } ca[128]; uint32_t l = wu_strlen(prop), h = wu_hash(prop, l) & 127; if (l < sizeof ca[0].n && wu_streq(ca[h].n, prop)) return ca[h].i;
    int r = -1; for (unsigned i = 0; i < sizeof CO_P / sizeof *CO_P && r < 0; i++) if (co_en(CO_P[i].p, prop, l)) r = (int)i;
    if (l < sizeof ca[0].n) { wu_copy(ca[h].n, prop, sizeof ca[h].n); ca[h].i = (int16_t)r; }
    return r;
}
static int co_longitud(struct ctok *t, struct wb *b, int neg)            /* longitud, % o calc(); un 0 suelto pasa a 0px */
{
    if (t->t == CT_MATH) return 1;
    if (t->t == CT_LEN || t->t == CT_PCT) return neg || !t->neg;
    if (t->t != CT_NUM || !t->cero) return 0;
    t->o = b->len; wb_add(b, "0px"); t->n = 3; t->t = CT_LEN; return 1;
}
static int co_id(const struct ctok *t, const char *l) { return t->t == CT_ID && co_en(l, t->s, t->sn); }
static int co_min(struct ctok *k, int c, struct wb *b) { for (int i = 0; i < c; i++) if (k[i].t == CT_ID) for (uint32_t j = 0; j < k[i].n; j++) b->p[k[i].o + j] = wu_lower(b->p[k[i].o + j]); return 1; }      /* palabras clave, en minusculas */
static int co_es_color(struct ctok *t, struct wb *b)
{
    if (t->t == CT_COL) return 1;
    if (t->t != CT_ID || t->sn > 30) return 0;
    if (co_en("currentcolor", t->s, t->sn)) return 1;
    char z[32]; memcpy(z, t->s, t->sn); z[t->sn] = 0; int ok; (void)wc_parse_color(z, &ok); (void)b;
    return ok || co_en("canvas canvastext linktext visitedtext activetext buttonface buttontext buttonborder field fieldtext highlight highlighttext selecteditem selecteditemtext mark marktext graytext accentcolor accentcolortext", t->s, t->sn);
}
static int co_comas(const struct ctok *k, int c) { if (!c || k[0].t == CT_COMA || k[c - 1].t == CT_COMA) return 0; for (int i = 1; i < c; i++) if (k[i].t == CT_COMA && k[i - 1].t == CT_COMA) return 0; return 1; }
static int co_transforma(const struct ctok *k, int c)
{
    static const struct { const char *n; int mi, ma; char t; } F[] = { { "translate", 1, 2, 'l' }, { "translatex", 1, 1, 'l' }, { "translatey", 1, 1, 'l' }, { "translatez", 1, 1, 'l' }, { "translate3d", 3, 3, 'l' }, { "scale", 1, 2, 'n' }, { "scalex", 1, 1, 'n' }, { "scaley", 1, 1, 'n' }, { "scalez", 1, 1, 'n' },
        { "scale3d", 3, 3, 'n' }, { "rotate", 1, 1, 'a' }, { "rotatex", 1, 1, 'a' }, { "rotatey", 1, 1, 'a' }, { "rotatez", 1, 1, 'a' }, { "rotate3d", 4, 4, 'x' }, { "skew", 1, 2, 'a' }, { "skewx", 1, 1, 'a' }, { "skewy", 1, 1, 'a' }, { "matrix", 6, 6, 'n' }, { "matrix3d", 16, 16, 'n' }, { "perspective", 1, 1, 'l' } };
    struct ctok *q = (struct ctok *)kmalloc(sizeof *q * CO_TK); if (!q) return 1;
    int bien = c > 0;
    for (int i = 0; i < c && bien; i++) {
        bien = 0; if (k[i].t != CT_FN) break;
        const char *s = k[i].s, *e = s + k[i].sn, *a = s; while (a < e && *a != '(') a++;
        for (unsigned f = 0; f < sizeof F / sizeof *F && !bien; f++) {
            if (wu_strlen(F[f].n) != (uint32_t)(a - s) || !wu_strnieq(s, F[f].n, (uint32_t)(a - s))) continue;
            struct wb b = {0}; const char *z = co_cierra(a + 1, e); int m = co_trocea(a + 1, (uint32_t)(z - a - 1), &b, q, 1), va = 0, ok = m > 0 && co_comas(q, m);
            for (int j = 0; j < m && ok; j++) { if (j & 1) { if (q[j].t != CT_COMA) ok = 0; continue; } va++; int t = q[j].t; char g = F[f].t; if (g == 'x') g = va == 4 ? 'a' : 'n';
                ok = t == CT_MATH || (g == 'l' ? t == CT_LEN || t == CT_PCT || (t == CT_NUM && q[j].cero) || co_id(&q[j], "none") : g == 'n' ? t == CT_NUM || t == CT_PCT : t == CT_ANG || (t == CT_NUM && q[j].cero));
                if (ok && t == CT_NUM && q[j].sn) { const char *w = q[j].s + q[j].sn; if (wu_isalnum(w[-1]) && !(w[-1] >= '0' && w[-1] <= '9')) ok = 0; } }      /* 5zz: dentro de una funcion se deja pasar; aqui no */
            wb_free(&b); bien = ok && va >= F[f].mi && va <= F[f].ma; break;
        }
    }
    kfree(q); return bien;
}
/* mira el valor v de prop y lo deja en o como lo escribe un navegador. 1 = vale; 0 = no */
static int co_valor(const char *prop, const char *v, uint32_t n, struct wb *o)
{
    while (n && wu_isspace(*v)) v++, n--;
    while (n && wu_isspace(v[n - 1])) n--;
    if (!n) return 0;
    if (prop[0] == '-' && prop[1] == '-') { wb_addn(o, v, n); return 1; }
    { char q = 0; int d = 0; for (uint32_t i = 0; i < n; i++) { char x = v[i]; if (x == '\\') { i++; continue; } if (q) { if (x == q) q = 0; continue; } if (x == '"' || x == '\'') q = x; else if (x == '(') d++; else if (x == ')') { if (--d < 0) return 0; } else if (!d && (x == ';' || x == '{' || x == '}' || x == '!')) return 0;
        if ((x == 'v' && i + 4 <= n && wu_strneq(v + i, "var(", 4)) || (x == 'e' && i + 4 <= n && wu_strneq(v + i, "env(", 4)) || (x == 'a' && i + 5 <= n && wu_strneq(v + i, "attr(", 5) && !wu_streq(prop, "content"))) { if (!i || !co_ident(v[i - 1])) { wb_addn(o, v, n); return 1; } } } }
    if (co_en(CO_GLOB, v, n)) { for (uint32_t i = 0; i < n; i++) wb_addc(o, wu_lower(v[i])); return 1; }
    struct ctok *k = (struct ctok *)kmalloc(sizeof *k * CO_TK); struct wb b = {0}; if (!k) return 0;
    int ix = co_busca(prop), c = co_trocea(v, n, &b, k, ix < 0), ok = c > 0; const char *g = ix < 0 ? "*" : CO_P[ix].g, *kw = ix < 0 ? 0 : CO_P[ix].kw;
    if (c < 0 && ix < 0) { wb_free(&b); kfree(k); wb_addn(o, v, n); return wc_valor_vale(prop, v, n); }      /* lo que no se sabe leer de una propiedad que aqui no se mira: tal cual */
    int tope = g[0] >= '1' && g[0] <= '4' ? *g++ - '0' : g[0] && g[1] >= '1' && g[1] <= '4' ? g[1] - '0' : 1, caja = tope == 4;
    if (ok) switch (*g) {
    case 'L': case 'P': ok = c <= tope; for (int i = 0; i < c && ok; i++) { if (co_id(&k[i], kw)) continue; ok = co_longitud(&k[i], &b, *g == 'L'); } co_min(k, c, &b); break;
    case 'R': { int bar = 0, m = 0; for (int i = 0; i < c && ok; i++) { if (k[i].t == CT_BARRA) { ok = !bar && m; bar = 1; m = 0; continue; } ok = ++m <= 4 && co_longitud(&k[i], &b, 0); } if (!m) ok = 0; caja = !bar; break; }
    case 'C': ok = c <= tope; for (int i = 0; i < c && ok; i++) ok = co_id(&k[i], kw) || co_es_color(&k[i], &b); co_min(k, c, &b); break;
    case 'K': ok = c <= tope; for (int i = 0; i < c && ok; i++) ok = co_id(&k[i], kw); co_min(k, c, &b); caja = wu_streq(prop, "border-style"); break;
    case 'M': for (int i = 0; i < c && ok; i++) ok = co_id(&k[i], kw) || (g[1] == 'c' && k[i].t == CT_COMA); ok = ok && co_comas(k, c); co_min(k, c, &b); break;
    case 'V': for (int i = 0; i < c && ok; i++) ok = i & 1 ? k[i].t == CT_COMA : k[i].t == CT_TIME || k[i].t == CT_MATH || co_id(&k[i], kw); ok = ok && co_comas(k, c); break;
    case 'O': ok = c == 1 && (k[0].t == CT_NUM || k[0].t == CT_PCT || k[0].t == CT_MATH || co_id(&k[0], kw)); if (ok && k[0].t == CT_PCT) { const char *p = v; int64_t x = 0; int ng = 0, de = 0, pt = 0; if (*p == '-') ng = 1, p++; else if (*p == '+') p++; for (; *p != '%' && p < v + n; p++) { if (*p == '.') pt = 1; else if (wu_isdigit(*p) && x < 100000000 && de < 4) { x = x * 10 + (*p - '0'); de += pt; } }
        char t[40]; int m = 0; de += 2; char d[24]; int dn = 0; do { d[dn++] = (char)('0' + x % 10); x /= 10; } while (x || dn <= de); if (ng) t[m++] = '-'; while (dn) { t[m++] = d[--dn]; if (dn == de) t[m++] = '.'; } const char *q = t; k[0].o = b.len; int a1, a2, a3; ok = co_num(&q, t + m, &b, &a1, &a2, &a3); k[0].n = b.len - k[0].o; } break;
    case 'N': ok = c == 1 && ((k[0].t == CT_NUM && !k[0].neg) || k[0].t == CT_MATH); break;
    case 'I': ok = c == 1 && ((k[0].t == CT_NUM && k[0].ent) || k[0].t == CT_MATH || co_id(&k[0], kw)); break;
    case 'J': ok = c == 1 && (k[0].t == CT_NUM || co_longitud(&k[0], &b, 1)); break;
    case 'H': ok = c == 1 && (co_id(&k[0], kw) || (k[0].t == CT_NUM && !k[0].neg) || co_longitud(&k[0], &b, 0)); co_min(k, c, &b); break;
    case 'W': ok = c == 1 && (co_id(&k[0], kw) || k[0].t == CT_MATH || (k[0].t == CT_NUM && !k[0].neg && !k[0].cero && (k[0].n < 4 || (k[0].n == 4 && !memcmp(b.p + k[0].o, "1000", 4)) || b.p[k[0].o + 3] == '.'))); co_min(k, c, &b); break;
    case 'T': ok = (c == 1 && co_id(&k[0], kw)) || co_transforma(k, c); break;
    case 'F': ok = c == 1 && co_id(&k[0], kw); if (!ok) { ok = 1; for (int i = 0; i < c && ok; i++) { const char *s = k[i].s; uint32_t m = 0; while (m < k[i].sn && s[m] != '(') m++; ok = (k[i].t == CT_FN && co_en("blur brightness contrast drop-shadow grayscale hue-rotate invert opacity saturate sepia", s, m)) || (k[i].t == CT_IMG && m == 3); } } break;
    case 'G': for (int i = 0; i < c && ok; i++) ok = i & 1 ? k[i].t == CT_COMA : k[i].t == CT_IMG || co_id(&k[i], kw); ok = ok && co_comas(k, c); break;
    case 'S': if (c == 1 && co_id(&k[0], kw)) break;
        ok = co_comas(k, c);
        for (int i = 0; i < c && ok; ) { int f = i, ln = 0, cl = -1, in = -1, ul = -1, tx = prop[0] == 't';      /* SOMA_1124: las medidas van juntas, y la del texto ni es interior ni se ensancha */
            while (f < c && k[f].t != CT_COMA) f++;
            for (int j = i; j < f && ok; j++) { if (co_id(&k[j], "inset")) { ok = in < 0 && !tx; in = j; } else if (co_es_color(&k[j], &b)) { ok = cl < 0; cl = j; } else { ok = co_longitud(&k[j], &b, ln != 2) && k[j].t != CT_PCT && (!ln || ul == j - 1); ul = j; ln++; } }
            ok = ok && ln >= 2 && ln <= (tx ? 3 : 4); if (ok && cl > i) { struct ctok t = k[cl]; for (int j = cl; j > i; j--) k[j] = k[j - 1]; k[i] = t; }      /* el color, delante */
            i = f + 1; } break;
    case 'B': { int w = 0, s = 0, cl = 0; for (int i = 0; i < c && ok; i++) { if (co_id(&k[i], "none hidden dotted dashed solid double groove ridge inset outset") || (wu_streq(prop, "outline") && co_id(&k[i], "auto"))) ok = !s++; else if (co_id(&k[i], "thin medium thick") || (k[i].t != CT_PCT && co_longitud(&k[i], &b, 0))) ok = !w++; else if (co_es_color(&k[i], &b)) ok = !cl++; else ok = 0; } co_min(k, c, &b); break; }
    case 'Q': for (int i = 0; i < c && ok; i++) ok = k[i].t == CT_COMA || co_id(&k[i], kw) || co_longitud(&k[i], &b, 1); ok = ok && co_comas(k, c); co_min(k, c, &b); break;
    case 'Z': { int cl = 0; for (int i = 0; i < c && ok; i++) { if (k[i].t == CT_COMA) { ok = !cl; continue; } if (k[i].t == CT_BARRA || k[i].t == CT_IMG || co_id(&k[i], kw)) continue; if (co_es_color(&k[i], &b)) { ok = !cl++; continue; } ok = co_longitud(&k[i], &b, 1); } ok = ok && co_comas(k, c); break; }
    case 'Y': { if (c == 1 && co_id(&k[0], "none")) { b.len = 0; wb_add(&b, "0 0 auto"); k[0].o = 0; k[0].n = 8; break; } if (c == 1 && co_id(&k[0], "auto")) { b.len = 0; wb_add(&b, "1 1 auto"); k[0].o = 0; k[0].n = 8; break; }
        int nu = -1, n2 = -1, ba = -1; for (int i = 0; i < c && ok; i++) { if (k[i].t == CT_NUM && !k[i].neg && nu < 0) nu = i; else if (k[i].t == CT_NUM && !k[i].neg && n2 < 0) n2 = i; else if (ba < 0 && (co_id(&k[i], kw) || co_longitud(&k[i], &b, 0))) ba = i; else ok = 0; }
        if (ok) { struct wb f = {0}; if (nu < 0) wb_addc(&f, '1'); else wb_addn(&f, b.p + k[nu].o, k[nu].n); wb_addc(&f, ' '); if (n2 < 0) wb_addc(&f, '1'); else wb_addn(&f, b.p + k[n2].o, k[n2].n); wb_addc(&f, ' '); if (ba < 0) wb_add(&f, "0%"); else wb_addn(&f, b.p + k[ba].o, k[ba].n); wb_free(&b); b = f; k[0].o = 0; k[0].n = b.len; c = 1; } break; }
    case 'D': for (int i = 0; i < c && ok; i++) ok = k[i].t == CT_IMG || k[i].t == CT_NUM || k[i].t == CT_COMA || co_id(&k[i], kw); ok = ok && co_id(&k[c - 1], kw); co_min(k, c, &b); break;
    case 'E': for (int i = 0; i < c && ok; i++) ok = k[i].t == CT_STR || k[i].t == CT_IMG || k[i].t == CT_FN || k[i].t == CT_BARRA || co_id(&k[i], kw); break;
    case 'U': for (int i = 0; i < c && ok; i++) ok = k[i].t == CT_LIN || k[i].t == CT_FR || k[i].t == CT_FN || co_id(&k[i], kw) || co_longitud(&k[i], &b, 0); break;
    case 'e': if (c == 1 && co_id(&k[0], kw)) break;
        ok = co_comas(k, c); for (int i = 0; i < c && ok; ) { ok = k[i++].t == CT_STR; int nu = i < c && (k[i].t == CT_NUM || k[i].t == CT_MATH || (prop[5] == 'f' && co_id(&k[i], "on off"))); if (nu) i++; else if (prop[5] == 'v') ok = 0; if (i < c) ok = ok && k[i++].t == CT_COMA; } break;
    case 'o': { if (c == 1 && co_id(&k[0], kw)) break; int z = -1; for (int i = 0; i < c && ok && z < 0; i++) { if (k[i].t == CT_LEN || k[i].t == CT_PCT || k[i].t == CT_MATH || co_id(&k[i], "xx-small x-small small medium large x-large xx-large xxx-large larger smaller math")) z = i; else ok = i < 5 && (k[i].t == CT_NUM || k[i].t == CT_ANG || co_id(&k[i], "normal italic oblique bold bolder lighter small-caps ultra-condensed extra-condensed condensed semi-condensed semi-expanded expanded extra-expanded ultra-expanded")); }
        if (z >= 0 && z + 1 < c && k[z + 1].t == CT_BARRA) z += 2;
        ok = ok && z >= 0 && z + 1 < c; for (int i = z + 1; i < c && ok; i++) ok = k[i].t == CT_ID || k[i].t == CT_STR || k[i].t == CT_COMA; ok = ok && co_comas(k + z + 1, c - z - 1); break; }
    default: ok = wc_valor_vale(prop, v, n); break;
    }
    if (ok && caja && c > 1) {                                           /* 1px 1px 1px 1px -> 1px */
#define IG(i, j) (k[i].n == k[j].n && !memcmp(b.p + k[i].o, b.p + k[j].o, k[i].n))
        if (c == 4 && IG(3, 1)) c = 3;
        if (c == 3 && IG(2, 0)) c = 2;
        if (c == 2 && IG(1, 0)) c = 1;
#undef IG
    }
    if (ok && !b.err) co_junta(&b, k, c, o);
    ok = ok && !b.err && !o->err; wb_free(&b); kfree(k); return ok;
}
int wc_css_vale(const char *prop, uint32_t pn, const char *v, uint32_t n)  /* para CSS.supports y @supports */
{
    char p[120]; if (pn >= sizeof p) return 0;
    for (uint32_t i = 0; i < pn; i++) p[i] = (char)wu_lower(prop[i]);
    p[pn] = 0; struct wb o = {0}; int r = co_valor(p, v, n, &o); wb_free(&o); return r;
}

/* ------------------------------------------------ el bloque */
/* SOMA_1119_ESTILOS: sin tope de declaraciones ni nombres recortados: eran 160 de 47 letras, y duckduckgo.com pone mas de 400 variables en el style de <html>:
 * las que no cabian se perdian, y con ellas todos los margenes. h: para no comparar textos uno a uno */
#define CO_DEC 8192
struct codec { char *p, *v; uint32_t h; uint8_t imp, var; };             /* p, v: de kmalloc */
struct cobl { int n, cap; struct codec *d; };
static uint32_t co_h(const char *p) { return wu_hash(p, wu_strlen(p)); }
static const char *const CO_LADOS[][5] = { { "margin", "margin-top", "margin-right", "margin-bottom", "margin-left" }, { "padding", "padding-top", "padding-right", "padding-bottom", "padding-left" }, { "inset", "top", "right", "bottom", "left" },
    { "border-width", "border-top-width", "border-right-width", "border-bottom-width", "border-left-width" }, { "border-style", "border-top-style", "border-right-style", "border-bottom-style", "border-left-style" }, { "border-color", "border-top-color", "border-right-color", "border-bottom-color", "border-left-color" },
    { "border-radius", "border-top-left-radius", "border-top-right-radius", "border-bottom-right-radius", "border-bottom-left-radius" }, { "scroll-margin", "scroll-margin-top", "scroll-margin-right", "scroll-margin-bottom", "scroll-margin-left" }, { "scroll-padding", "scroll-padding-top", "scroll-padding-right", "scroll-padding-bottom", "scroll-padding-left" },
    { "overflow", "overflow-x", "overflow-y", 0, 0 }, { "gap", "row-gap", "column-gap", 0, 0 }, { "overscroll-behavior", "overscroll-behavior-x", "overscroll-behavior-y", 0, 0 } };
#define N_LADOS ((int)(sizeof CO_LADOS / sizeof *CO_LADOS))
static int co_lados(const char *p) { for (int i = 0; i < N_LADOS; i++) if (wu_streq(CO_LADOS[i][0], p)) return i; return -1; }
/* lo que pisa un atajo al escribirlo: los que empiezan asi, menos los de la segunda lista */
static const struct { const char *a, *de, *no; } CO_PISA[] = { { "border", "border-", "border-radius border-top-left-radius border-top-right-radius border-bottom-left-radius border-bottom-right-radius border-collapse border-spacing" }, { "background", "background-", "background-blend-mode" }, { "font", "font-", "font-palette font-synthesis font-smooth" }, { "flex", "flex-", "flex-direction flex-wrap flex-flow" }, { "transition", "transition-", "" }, { "animation", "animation-", "animation-composition" },
    { "outline", "outline-", "outline-offset" }, { "list-style", "list-style-", "" }, { "text-decoration", "text-decoration-", "text-decoration-skip-ink text-decoration-skip" }, { "column-rule", "column-rule-", "" }, { "mask", "mask-", "mask-type" }, { "border-image", "border-image-", "" }, { "border-top", "border-top-", "border-top-left-radius border-top-right-radius" }, { "border-right", "border-right-", "" }, { "border-bottom", "border-bottom-", "border-bottom-left-radius border-bottom-right-radius" }, { "border-left", "border-left-", "" }, { "grid-area", "grid-row", "grid-row-gap" }, { "grid-row", "grid-row-", "grid-row-gap" }, { "grid-column", "grid-column-", "grid-column-gap" } };
static void co_borra(struct cobl *b, int i) { kfree(b->d[i].p); kfree(b->d[i].v); for (int j = i + 1; j < b->n; j++) b->d[j - 1] = b->d[j]; b->n--; }
static void co_libera(struct cobl *b) { while (b->n) { b->n--; kfree(b->d[b->n].p); kfree(b->d[b->n].v); } if (b->d) kfree(b->d); kfree(b); }
/* el ultimo que se ha usado se queda leido: poner 400 propiedades de una en una eran 400 lecturas del bloque entero */
static struct cobl *co_ult; static const char *co_ult_s; static char *co_ult_t;
static void co_vacia(struct cobl *b) { if (b != co_ult) co_libera(b); }
static void co_olvida(void) { if (co_ult) co_libera(co_ult); if (co_ult_t) kfree(co_ult_t); co_ult = 0; co_ult_s = 0; co_ult_t = 0; }
static void co_recuerda(struct cobl *b, const char *s)
{
    uint32_t n = wu_strlen(s); char *t = (char *)kmalloc(n + 1); if (!t) { if (b == co_ult) co_ult_s = 0; return; }      /* b sigue siendo de quien lo tiene */
    if (b == co_ult) co_ult = 0;
    co_olvida();
    memcpy(t, s, n + 1); co_ult = b; co_ult_s = s; co_ult_t = t;
}
static int co_sitio(const struct cobl *b, const char *p) { uint32_t h = co_h(p); for (int i = 0; i < b->n; i++) if (b->d[i].h == h && wu_streq(b->d[i].p, p)) return i; return -1; }
static int co_guarda(struct cobl *b, const char *p, const char *v, uint32_t n, int imp, int var)
{
    int i = co_sitio(b, p); char *q = (char *)kmalloc(n + 1); if (!q) return -1;
    memcpy(q, v, n); q[n] = 0;
    if (i >= 0) kfree(b->d[i].v); else {
        if (b->n >= b->cap) { int c = b->cap ? b->cap * 2 : 16; struct codec *d = c <= CO_DEC ? (struct codec *)kmalloc((size_t)c * sizeof *d) : 0; if (!d) { kfree(q); return -1; } if (b->n) memcpy(d, b->d, (size_t)b->n * sizeof *d); if (b->d) kfree(b->d); b->d = d; b->cap = c; }
        uint32_t l = wu_strlen(p); char *z = (char *)kmalloc(l + 1); if (!z) { kfree(q); return -1; }
        memcpy(z, p, l + 1); i = b->n++; b->d[i].p = z; b->d[i].h = co_h(p);
    }
    b->d[i].v = q; b->d[i].imp = (uint8_t)imp; b->d[i].var = (uint8_t)var; return i;
}
static void co_quita(struct cobl *b, const char *p)                      /* fuera p y, si es un atajo, lo suyo */
{
    int i = co_sitio(b, p), l = co_lados(p); if (i >= 0) co_borra(b, i);
    if (l >= 0) for (int j = 1; j < 5 && CO_LADOS[l][j]; j++) if ((i = co_sitio(b, CO_LADOS[l][j])) >= 0) co_borra(b, i);
    for (unsigned a = 0; a < sizeof CO_PISA / sizeof *CO_PISA; a++) if (wu_streq(CO_PISA[a].a, p)) for (i = b->n - 1; i >= 0; i--) if (wu_starts(b->d[i].p, CO_PISA[a].de) && !co_en(CO_PISA[a].no, b->d[i].p, wu_strlen(b->d[i].p))) co_borra(b, i);
    if (wu_streq(p, "border")) for (int s = 0; s < 4; s++) { static const char *const L[] = { "border-top", "border-right", "border-bottom", "border-left" }; if ((i = co_sitio(b, L[s])) >= 0) co_borra(b, i); }
}
static const char *co_nombre(const char *p, char *z, uint32_t max)       /* -webkit-transform es transform; las que solo existen con prefijo, tal cual */
{
    uint32_t k = 0; for (; p[k] && k + 1 < max; k++) z[k] = p[0] == '-' && p[1] == '-' ? p[k] : (char)wu_lower(p[k]);
    z[k] = 0; if (z[0] == '-' && z[1] == '-') return z;
    static const char *const V[][2] = { { "word-wrap", "overflow-wrap" }, { "grid-gap", "gap" }, { "grid-row-gap", "row-gap" }, { "grid-column-gap", "column-gap" } };
    for (int i = 0; i < 4; i++) if (wu_streq(z, V[i][0])) { wu_copy(z, V[i][1], max); return z; }
    if (wu_starts(z, "-webkit-") && css_nombre(z + 8) >= 0 && !wu_starts(z + 8, "box-re") && !wu_starts(z + 8, "mask-box")) return z + 8;
    return z;
}
/* prop ya limpia (co_nombre). 0 = no vale y no se ha tocado nada */
static int co_pon(struct cobl *b, const char *p, const char *v, uint32_t n, int imp, int fiable)
{
    struct wb o = {0}; if (fiable) { while (n && wu_isspace(*v)) v++, n--; while (n && wu_isspace(v[n - 1])) n--; wb_addn(&o, v, n); } else if (!co_valor(p, v, n, &o)) { wb_free(&o); return 0; }
    const char *q = o.p ? o.p : ""; int var = p[0] != '-' && (wu_find(q, "var(") || wu_find(q, "env(")), l = co_lados(p), glob = co_en(CO_GLOB, q, o.len);
    if (l >= 0 && !var && !(l == 6 && wu_find(q, "/"))) {
        int nl = CO_LADOS[l][3] ? 4 : 2, i, m = 0; const char *t[4]; uint32_t tn[4]; const char *s = q;
        while (*s && m < 4) { t[m] = s; int d = 0; while (*s && (d || *s != ' ')) { if (*s == '(') d++; else if (*s == ')') d--; s++; } tn[m] = (uint32_t)(s - t[m]); m++; while (*s == ' ') s++; }
        if (m == 1 || glob) { t[1] = t[2] = t[3] = t[0]; tn[1] = tn[2] = tn[3] = tn[0]; } else if (nl == 4) { if (m < 3) t[2] = t[0], tn[2] = tn[0]; if (m < 4) t[3] = t[1], tn[3] = tn[1]; }
        if ((i = co_sitio(b, p)) >= 0) co_borra(b, i);
        for (int j = 0; j < nl; j++) (void)co_guarda(b, CO_LADOS[l][j + 1], t[j], tn[j], imp, 0);
    } else { int i = co_sitio(b, p); char *v0 = 0; if (i < 0 || l >= 0) co_quita(b, p); else if (b->d[i].v) { v0 = b->d[i].v; b->d[i].v = 0; for (unsigned a = 0; a < sizeof CO_PISA / sizeof *CO_PISA; a++) if (wu_streq(CO_PISA[a].a, p)) { b->d[i].v = v0; v0 = 0; co_quita(b, p); break; } } if (v0) { i = co_sitio(b, p); b->d[i].v = v0; } (void)co_guarda(b, p, q, o.len, imp, var); }
    wb_free(&o); return 1;
}
static struct cobl *co_lee(const char *s, int fiable)                    /* fiable: lo escribio co_escribe y no hay que mirarlo otra vez */
{
    struct cobl *b = (struct cobl *)kmalloc(sizeof *b); if (!b) return 0;
    memset(b, 0, sizeof *b); const char *p = s ? s : "";
    while (*p) {
        while (*p == ';' || wu_isspace(*p)) p++;
        if (p[0] == '/' && p[1] == '*') { p += 2; while (*p && !(p[0] == '*' && p[1] == '/')) p++; if (*p) p += 2; continue; }
        const char *a = p, *dp = 0; int d = 0; char q = 0;
        for (; *p && (q || d || *p != ';'); p++) { if (*p == '\\' && p[1]) { p++; continue; } if (q) { if (*p == q) q = 0; continue; } if (*p == '"' || *p == '\'') q = *p; else if (*p == '(' || *p == '{' || *p == '[') d++; else if ((*p == ')' || *p == '}' || *p == ']') && d) d--; else if (*p == ':' && !dp) dp = p; }
        if (!dp) continue;
        char nm[200], z[200]; uint32_t nl = (uint32_t)(dp - a); while (nl && wu_isspace(a[nl - 1])) nl--;
        if (!nl || nl >= sizeof nm) continue;
        memcpy(nm, a, nl); nm[nl] = 0; if (!css_key_ok(nm)) continue;
        const char *pr = co_nombre(nm, z, sizeof z); if (!(pr[0] == '-' && pr[1] == '-') && css_nombre(pr) < 0) continue;
        const char *v = dp + 1, *e = p; while (e > v && wu_isspace(e[-1])) e--;
        int imp = 0; { const char *r = e; if (r - v >= 9 && wu_strnieq(r - 9, "important", 9)) { r -= 9; while (r > v && wu_isspace(r[-1])) r--; if (r > v && r[-1] == '!') { imp = 1; e = r - 1; } } }
        if (!imp) { int i = co_sitio(b, pr); if (i >= 0 && b->d[i].imp) continue; }      /* lo importante no lo pisa lo que no lo es */
        (void)co_pon(b, pr, v, (uint32_t)(e - v), imp, fiable);
    }
    return b;
}
/* un atajo de lados a partir de los suyos; 0 = falta alguno o no se puede */
static int co_reune(const struct cobl *b, int l, struct wb *o, int *imp)
{
    int nl = CO_LADOS[l][3] ? 4 : 2, s[4]; for (int j = 0; j < nl; j++) { s[j] = co_sitio(b, CO_LADOS[l][j + 1]); if (s[j] < 0 || b->d[s[j]].var || b->d[s[j]].imp != b->d[s[0]].imp) return 0; }
    int ig = 1, gl = 0; for (int j = 0; j < nl; j++) { if (!wu_streq(b->d[s[j]].v, b->d[s[0]].v)) ig = 0; if (co_en(CO_GLOB, b->d[s[j]].v, wu_strlen(b->d[s[j]].v))) gl = 1; if (l == 6 && wu_strchr(b->d[s[j]].v, ' ') && !wu_strchr(b->d[s[j]].v, '(')) return 0; }
    if (gl && !ig) return 0;
    int m = nl; if (ig) m = 1; else if (nl == 4) { if (wu_streq(b->d[s[3]].v, b->d[s[1]].v)) m = wu_streq(b->d[s[2]].v, b->d[s[0]].v) ? 2 : 3; }
    for (int j = 0; j < m; j++) { if (j) wb_addc(o, ' '); wb_add(o, b->d[s[j]].v); }
    if (imp) *imp = b->d[s[0]].imp;
    return 1;
}
static void co_escribe(const struct cobl *b, struct wb *o)
{
    uint32_t hecho0[16] = {0}, *hecho = hecho0; if (b->n > 512) { uint32_t z = ((uint32_t)b->n + 31) / 32 * 4; if (!(hecho = (uint32_t *)kmalloc(z))) { o->err = 1; return; } memset(hecho, 0, z); }
    for (int i = 0; i < b->n; i++) {
        if (hecho[i >> 5] >> (i & 31) & 1) continue;
        const char *p = b->d[i].p; struct wb v = {0}; int imp = b->d[i].imp, l = -1;
        for (int k = p[0] == '-' ? N_LADOS : 0; k < N_LADOS && l < 0; k++) for (int j = 1; j < 5 && CO_LADOS[k][j]; j++) if (wu_streq(CO_LADOS[k][j], p)) { l = k; break; }
        if (l >= 0 && co_reune(b, l, &v, &imp)) { p = CO_LADOS[l][0]; for (int j = 1; j < 5 && CO_LADOS[l][j]; j++) { int s = co_sitio(b, CO_LADOS[l][j]); hecho[s >> 5] |= 1u << (s & 31); } }
        if (o->len) wb_addc(o, ' ');
        wb_add(o, p); wb_add(o, ": "); wb_add(o, v.len ? v.p : b->d[i].v); if (imp) wb_add(o, " !important");
        wb_addc(o, ';'); wb_free(&v);
    }
    if (hecho != hecho0) kfree(hecho);
}
/* SOMA_1010: los atajos que se dicen por elementos separados por comas (transition, animation, background) o por palabras sueltas */
static const char *const CO_CURVA = "ease ease-in ease-out ease-in-out linear step-start step-end", *const CO_REPITE = "repeat repeat-x repeat-y no-repeat space round";
static void co_uno(struct wb *o, const struct wb *b, const struct ctok *t, int *hay) { if (*hay) wb_addc(o, ' '); wb_addn(o, b->p + t->o, t->n); *hay = 1; }
static int co_saca2(const char *de, const char *fin, const char *p, struct wb *b, const struct ctok *k, int c, struct wb *o)
{
    if (wu_starts(de, "grid-")) {                                            /* a / b / c / d */
        int que = wu_streq(de, "grid-area") ? (wu_starts(p, "grid-column") ? 1 : 0) + (wu_streq(fin, "end") ? 2 : 0) : wu_streq(fin, "end"), i[5] = { 0, -1, -1, -1, -1 }, m = 1; if (!wu_streq(fin, "end") && !wu_streq(fin, "start")) return 0;
        for (int j = 0; j < c && m < 5; j++) if (k[j].t == CT_BARRA) i[m++] = j + 1;
        if (que >= m) { int a = que >= 2 && que - 2 < m ? que - 2 : 0, q = i[a] >= 0 ? i[a] : 0; if (k[q].t == CT_ID && !co_id(&k[q], "span auto") && (q + 1 >= c || k[q + 1].t == CT_BARRA)) wb_addn(o, b->p + k[q].o, k[q].n); else wb_add(o, "auto"); return 1; }
        int hay = 0; for (int j = i[que]; j < c && k[j].t != CT_BARRA; j++) co_uno(o, b, &k[j], &hay);
        return hay;
    }
    if (wu_streq(de, "font")) {
        int z = -1, h = -1, fa, hay = 0; for (int i = 0; i < c && z < 0; i++) if (k[i].t == CT_LEN || k[i].t == CT_PCT || k[i].t == CT_MATH || co_id(&k[i], "xx-small x-small small medium large x-large xx-large xxx-large larger smaller math")) z = i;
        if (z < 0) return 0;
        fa = z + 1; if (fa + 1 < c && k[fa].t == CT_BARRA) { h = fa + 1; fa += 2; }
        if (wu_streq(p, "font-size")) co_uno(o, b, &k[z], &hay);
        else if (wu_streq(p, "line-height")) { if (h >= 0) co_uno(o, b, &k[h], &hay); }
        else if (wu_streq(p, "font-family")) { for (int i = fa; i < c; i++) { if (k[i].t == CT_COMA) { wb_addc(o, ','); continue; } co_uno(o, b, &k[i], &hay); } }
        else for (int i = 0; i < z && !hay; i++) { const char *kw = wu_streq(fin, "style") ? "italic oblique" : wu_streq(fin, "weight") ? "bold bolder lighter" : wu_streq(fin, "variant") ? "small-caps" : wu_streq(fin, "stretch") ? "ultra-condensed extra-condensed condensed semi-condensed semi-expanded expanded extra-expanded ultra-expanded" : ""; if (co_id(&k[i], kw) || (wu_streq(fin, "weight") && k[i].t == CT_NUM)) co_uno(o, b, &k[i], &hay); }
        if (!hay) wb_add(o, "normal");
        return 1;
    }
    if (wu_streq(de, "list-style") || wu_streq(de, "text-decoration")) {
        int l = de[0] == 'l', hay = 0; static const char *const LIN = "underline overline line-through blink", *const EST = "solid double dotted dashed wavy";
        for (int i = 0; i < c; i++) { char t = l ? co_id(&k[i], "inside outside") ? 'p' : k[i].t == CT_IMG ? 'i' : 't' : co_id(&k[i], LIN) || co_id(&k[i], "none") ? 'l' : co_id(&k[i], EST) ? 's' : co_es_color((struct ctok *)&k[i], b) ? 'c' : 't'; if (t == fin[0] || (l && t == 't' && fin[0] == 'i' && co_id(&k[i], "none") && c == 1)) co_uno(o, b, &k[i], &hay); }
        if (!hay) wb_add(o, l ? fin[0] == 'p' ? "outside" : fin[0] == 'i' ? "none" : "disc" : fin[0] == 'l' ? "none" : fin[0] == 's' ? "solid" : fin[0] == 'c' ? "currentcolor" : "auto");
        return 1;
    }
    int an = de[0] == 'a', tr = de[0] == 't', cuantas = 0; const char *cp = p + wu_strlen(de) + 1; if (!an && !tr && !wu_streq(de, "background")) return 0;
    for (int i = 0; i < c; i++) {
        int f = i, tm = 0, hay = 0, barra = 0; while (f < c && k[f].t != CT_COMA) f++;
        if (cuantas++) wb_add(o, ", ");
        for (; i < f; i++) {
            const char *n; int t = k[i].t;
            if (an || tr) n = t == CT_TIME ? tm++ ? "delay" : "duration" : t == CT_FN || co_id(&k[i], CO_CURVA) ? "timing-function" : !an ? "property" : t == CT_NUM || co_id(&k[i], "infinite") ? "iteration-count" : co_id(&k[i], "normal reverse alternate alternate-reverse") ? "direction" : co_id(&k[i], "none forwards backwards both") ? "fill-mode" : co_id(&k[i], "running paused") ? "play-state" : "name";
            else if (t == CT_BARRA) { barra = 1; continue; } else n = co_id(&k[i], CO_REPITE) ? "repeat" : co_id(&k[i], "scroll fixed local") ? "attachment" : t == CT_IMG || co_id(&k[i], "none") ? "image" : co_id(&k[i], "border-box padding-box content-box text") ? "clip" : barra && (t != CT_ID || co_id(&k[i], "auto cover contain")) ? "size" : co_es_color((struct ctok *)&k[i], b) ? "color" : "position";
            if (wu_streq(n, cp)) co_uno(o, b, &k[i], &hay);
        }
        if (!hay) wb_add(o, !an && !tr ? wu_streq(cp, "image") ? "none" : "initial" : wu_streq(cp, "duration") || wu_streq(cp, "delay") ? "0s" : wu_streq(cp, "timing-function") ? "ease" : wu_streq(cp, "property") ? "all" : wu_streq(cp, "iteration-count") ? "1" : wu_streq(cp, "direction") ? "normal" : wu_streq(cp, "play-state") ? "running" : "none");
    }
    return cuantas > 0;
}
/* un trozo de un atajo que se guarda entero: border-width a partir de border, background-color de background... */
static int co_saca(const char *de, const char *v, const char *p, struct wb *o)
{
    static const char *const EST = "none hidden dotted dashed solid double groove ridge inset outset";
    struct ctok *k = (struct ctok *)kmalloc(sizeof *k * CO_TK); struct wb b = {0}; int c = k ? co_trocea(v, wu_strlen(v), &b, k, 0) : -1, hay = 0; const char *fin = p; for (const char *q = p; *q; q++) if (*q == '-') fin = q + 1;
    if (c > 0 && (wu_starts(de, "border") || wu_starts(de, "outline") || wu_starts(de, "column-rule"))) {
        char q = wu_streq(fin, "width") ? 'w' : wu_streq(fin, "style") ? 's' : wu_streq(fin, "color") ? 'c' : 0;
        if (!q) { if (wu_streq(de, "border") && co_en("top right bottom left", fin, wu_strlen(fin))) { wb_add(o, v); hay = 1; } }
        else { for (int i = 0; i < c && !hay; i++) { char t = co_id(&k[i], EST) ? 's' : co_id(&k[i], "thin medium thick") || k[i].t == CT_LEN || k[i].t == CT_MATH ? 'w' : 'c'; if (t == q) { wb_addn(o, b.p + k[i].o, k[i].n); hay = 1; } } if (!hay) { wb_add(o, q == 'w' ? "medium" : q == 's' ? "none" : "currentcolor"); hay = 1; } }
    } else if (c > 0 && wu_streq(de, "background") && (wu_streq(fin, "color") || wu_streq(fin, "image"))) {
        int im = fin[0] == 'i'; for (int i = 0; i < c && !hay; i++) if (im ? k[i].t == CT_IMG : co_es_color(&k[i], &b)) { wb_addn(o, b.p + k[i].o, k[i].n); hay = 1; }
        if (!hay) { wb_add(o, im ? "none" : "initial"); hay = 1; }
    } else if (c == 3 && wu_streq(de, "flex")) { int i = wu_streq(fin, "grow") ? 0 : wu_streq(fin, "shrink") ? 1 : wu_streq(fin, "basis") ? 2 : -1; if (i >= 0) { wb_addn(o, b.p + k[i].o, k[i].n); hay = 1; } }
    else if (c > 0) hay = co_saca2(de, fin, p, &b, k, c, o);
    wb_free(&b); if (k) kfree(k); return hay;
}
static int co_da(const struct cobl *b, const char *p, struct wb *o, int *imp)      /* el valor de p; 0 = no esta */
{
    int i = co_sitio(b, p), l; if (imp) *imp = 0;
    if (i >= 0) { wb_add(o, b->d[i].v); if (imp) *imp = b->d[i].imp; return 1; }
    if ((l = co_lados(p)) >= 0 && co_reune(b, l, o, imp)) return 1;
    for (i = b->n - 1; i >= 0; i--) { const char *q = b->d[i].p; if (!b->d[i].var && wu_starts(p, q) && p[wu_strlen(q)] == '-' && co_saca(q, b->d[i].v, p, o)) { if (imp) *imp = b->d[i].imp; return 1; } }
    if ((wu_starts(p, "grid-row-") || wu_starts(p, "grid-column-")) && (i = co_sitio(b, "grid-area")) >= 0 && !b->d[i].var && co_saca("grid-area", b->d[i].v, p, o)) { if (imp) *imp = b->d[i].imp; return 1; }
    if (wu_streq(p, "line-height") && (i = co_sitio(b, "font")) >= 0 && !b->d[i].var && co_saca("font", b->d[i].v, p, o)) { if (imp) *imp = b->d[i].imp; return 1; }
    if (wu_starts(p, "border-") && (i = co_sitio(b, "border")) >= 0 && !b->d[i].var && co_en("border-width border-style border-color", p, wu_strlen(p)) && co_saca("border", b->d[i].v, p, o)) { if (imp) *imp = b->d[i].imp; return 1; }
    return 0;
}
/* ------------------------------------------------ de un elemento. Lo que escribe co_escribe se reconoce por su direccion y no se mira otra vez */
static const char *co_sabido[512];
static struct cobl *co_de(const struct wnode *n)
{
    const char *s = wd_attr(n, "style"); if (s && co_ult && s == co_ult_s && wu_streq(s, co_ult_t)) return co_ult;
    struct cobl *b = co_lee(s, s && co_sabido[((uintptr_t)s >> 4) & 511] == s); if (b && s && b->n >= 24) co_recuerda(b, s);
    return b;
}
static void co_a(struct wdoc *d, struct wnode *n, struct cobl *b)
{
    struct wb o = {0}; co_escribe(b, &o); if (!o.err) { wd_set_attr(d, n, "style", o.p ? o.p : ""); const char *s = wd_attr(n, "style"); if (s) { co_sabido[((uintptr_t)s >> 4) & 511] = s; if (b == co_ult) co_recuerda(b, s); } else if (b == co_ult) co_ult_s = 0; }
    else if (b == co_ult) co_ult_s = 0;                                  /* no ha cabido: lo leido ya no es lo que hay */
    wb_free(&o);
}
static void co_el_pon(struct wdoc *d, struct wnode *n, const char *prop, const char *v, uint32_t vn, int imp)
{
    char z[120]; const char *p = co_nombre(prop, z, sizeof z); struct cobl *b;
    if (!(p[0] == '-' && p[1] == '-') && css_nombre(p) < 0) return;
    if (!(b = co_de(n))) return;
    int antes = b->n; while (vn && wu_isspace(*v)) v++, vn--;
    if (!vn) { co_quita(b, p); if (b->n != antes) co_a(d, n, b); }
    else if (co_pon(b, p, v, vn, imp, 0)) co_a(d, n, b);
    co_vacia(b);
}
static void co_el_da(const struct wnode *n, const char *prop, struct wb *o, int *imp)
{
    char z[120]; if (imp) *imp = 0;
    if (!wd_attr(n, "style")) return;
    struct cobl *b = co_de(n); if (b) { (void)co_da(b, co_nombre(prop, z, sizeof z), o, imp); co_vacia(b); }
}
