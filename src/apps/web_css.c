/* SOMA_PARCHE_NAVEGADOR: motor CSS (analizador, selectores, cascada, propiedades calculadas). Solo enteros. */
#include "web_css.h"

/* ============================ colores ============================ */
#include "web_diag.h"
static const char color_names[] =
 "aliceblue f0f8ff antiquewhite faebd7 aqua 00ffff aquamarine 7fffd4 azure f0ffff beige f5f5dc bisque ffe4c4 black 000000 blanchedalmond ffebcd blue 0000ff blueviolet 8a2be2 brown a52a2a burlywood deb887 cadetblue 5f9ea0 chartreuse 7fff00 chocolate d2691e coral ff7f50 cornflowerblue 6495ed cornsilk fff8dc crimson dc143c cyan 00ffff "
 "darkblue 00008b darkcyan 008b8b darkgoldenrod b8860b darkgray a9a9a9 darkgrey a9a9a9 darkgreen 006400 darkkhaki bdb76b darkmagenta 8b008b darkolivegreen 556b2f darkorange ff8c00 darkorchid 9932cc darkred 8b0000 darksalmon e9967a darkseagreen 8fbc8f darkslateblue 483d8b darkslategray 2f4f4f darkslategrey 2f4f4f darkturquoise 00ced1 darkviolet 9400d3 deeppink ff1493 deepskyblue 00bfff dimgray 696969 dimgrey 696969 dodgerblue 1e90ff "
 "firebrick b22222 floralwhite fffaf0 forestgreen 228b22 fuchsia ff00ff gainsboro dcdcdc ghostwhite f8f8ff gold ffd700 goldenrod daa520 gray 808080 grey 808080 green 008000 greenyellow adff2f honeydew f0fff0 hotpink ff69b4 indianred cd5c5c indigo 4b0082 ivory fffff0 khaki f0e68c "
 "lavender e6e6fa lavenderblush fff0f5 lawngreen 7cfc00 lemonchiffon fffacd lightblue add8e6 lightcoral f08080 lightcyan e0ffff lightgoldenrodyellow fafad2 lightgray d3d3d3 lightgrey d3d3d3 lightgreen 90ee90 lightpink ffb6c1 lightsalmon ffa07a lightseagreen 20b2aa lightskyblue 87cefa lightslategray 778899 lightslategrey 778899 lightsteelblue b0c4de lightyellow ffffe0 lime 00ff00 limegreen 32cd32 linen faf0e6 "
 "magenta ff00ff maroon 800000 mediumaquamarine 66cdaa mediumblue 0000cd mediumorchid ba55d3 mediumpurple 9370db mediumseagreen 3cb371 mediumslateblue 7b68ee mediumspringgreen 00fa9a mediumturquoise 48d1cc mediumvioletred c71585 midnightblue 191970 mintcream f5fffa mistyrose ffe4e1 moccasin ffe4b5 navajowhite ffdead navy 000080 "
 "oldlace fdf5e6 olive 808000 olivedrab 6b8e23 orange ffa500 orangered ff4500 orchid da70d6 palegoldenrod eee8aa palegreen 98fb98 paleturquoise afeeee palevioletred db7093 papayawhip ffefd5 peachpuff ffdab9 peru cd853f pink ffc0cb plum dda0dd powderblue b0e0e6 purple 800080 rebeccapurple 663399 red ff0000 rosybrown bc8f8f royalblue 4169e1 "
 "saddlebrown 8b4513 salmon fa8072 sandybrown f4a460 seagreen 2e8b57 seashell fff5ee sienna a0522d silver c0c0c0 skyblue 87ceeb slateblue 6a5acd slategray 708090 slategrey 708090 snow fffafa springgreen 00ff7f steelblue 4682b4 tan d2b48c teal 008080 thistle d8bfd8 tomato ff6347 turquoise 40e0d0 violet ee82ee wheat f5deb3 white ffffff whitesmoke f5f5f5 yellow ffff00 yellowgreen 9acd32";

static int parse_num(const char **pp, int32_t *out)   /* -> x1000 */
{
    const char *p = *pp; int neg = 0; int64_t v = 0; int any = 0, frac = 0, fd = 0;
    if (*p == '-') { neg = 1; p++; } else if (*p == '+') p++;
    while (wu_isdigit(*p) || *p == '.') {
        if (*p == '.') { if (frac) break; frac = 1; p++; continue; }
        any = 1;
        if (!frac) { if (v < 100000000) v = v * 10 + (*p - '0'); }
        else if (fd < 3) { v = v * 10 + (*p - '0'); fd++; }
        p++;
    }
    if (!any) return 0;
    while (frac && fd < 3) { v *= 10; fd++; }
    if (!frac) v *= 1000;
    if ((*p == 'e' || *p == 'E') && (wu_isdigit(p[1]) || ((p[1] == '-' || p[1] == '+') && wu_isdigit(p[2])))) {
        p++; int en = 0, es = 1; if (*p == '-') { es = -1; p++; } else if (*p == '+') p++;
        while (wu_isdigit(*p)) { en = en * 10 + (*p - '0'); p++; }
        if (en > 6) en = 6;
        while (en--) { if (es > 0) v *= 10; else v /= 10; }
    }
    if (v > 2000000000LL) v = 2000000000LL;
    *out = neg ? -(int32_t)v : (int32_t)v; *pp = p; return 1;
}

static int clamp255(int v) { return v < 0 ? 0 : (v > 255 ? 255 : v); }

static uint32_t hsl_to_rgb(int h, int s, int l)   /* h 0..359, s,l 0..1000 */
{
    h %= 360; if (h < 0) h += 360;
    int c = (1000 - (2 * l > 1000 ? 2 * l - 1000 : 1000 - 2 * l)) * s / 1000;
    int hh = h * 1000 / 60; int m2 = hh % 2000; int x = c * (1000 - (m2 > 1000 ? m2 - 1000 : 1000 - m2)) / 1000;
    int m = l - c / 2, r = 0, g = 0, b = 0;
    switch (h / 60) { case 0: r = c; g = x; break; case 1: r = x; g = c; break; case 2: g = c; b = x; break;
                      case 3: g = x; b = c; break; case 4: r = x; b = c; break; default: r = c; b = x; }
    return ((uint32_t)clamp255(((r + m) * 255 + 500) / 1000) << 16) | ((uint32_t)clamp255(((g + m) * 255 + 500) / 1000) << 8) | (uint32_t)clamp255(((b + m) * 255 + 500) / 1000);
}

struct lctx { int font_px, root_px, vw, vh, cqw, cqh; };
/* SOMA_1323: lo que mide el 100 % al comparar o redondear dentro de una cuenta: 800 a falta de otra cosa (y se apunta que es aproximado), o lo que mide de verdad al colocar (g_calc_de) */
static int g_calc_de, g_calc_base, g_calc_aprox;
static int64_t calc_pct(int64_t pct) { if (!pct) return 0; if (g_calc_de) return pct * g_calc_base / 100000; g_calc_aprox = 1; return pct / 125; }
#include "web_color.inc"
static uint32_t wc_parse_color_ex(const char *s, int *ok)
{
    int dummy; if (!ok) ok = &dummy;
    *ok = 0;
    while (wu_isspace(*s)) s++;
    if (!g_wl181_off && (wu_startsi(s, "hwb(") || wu_startsi(s, "oklch(") || wu_startsi(s, "oklab(") || wu_startsi(s, "lab(") || wu_startsi(s, "lch(") || wu_startsi(s, "color(") || wu_startsi(s, "color-mix(") || wu_startsi(s, "light-dark("))) {
        uint32_t c = 0; if (c181_func(s, &c)) { *ok = 1; return c; }
        return 0;
    }
    if (c181_cur_set && wu_startsi(s, "currentcolor")) { *ok = 1; return c181_cur; }
    if (*s == '#') {
        const char *h = s + 1; uint32_t n = 0; while (wu_ishex(h[n])) n++;
        uint32_t v = 0;
        if (n == 3 || n == 4) { for (uint32_t i = 0; i < n; i++) { uint32_t d = (uint32_t)wu_hexval(h[i]); v = (v << 8) | (d << 4) | d; }
            if (n == 3) v = (0xFFu << 24) | v; else v = ((v & 0xFF) << 24) | (v >> 8); *ok = 1; return v; }
        if (n == 6 || n == 8) { for (uint32_t i = 0; i < n; i++) v = (v << 4) | (uint32_t)wu_hexval(h[i]);
            if (n == 6) v |= 0xFF000000u; else v = ((v & 0xFF) << 24) | (v >> 8); *ok = 1; return v; }
        return 0;
    }
    if (wu_startsi(s, "rgb") || wu_startsi(s, "hsl")) {
        int hsl = wu_lower(s[0]) == 'h';
        const char *p = s; while (*p && *p != '(') p++;
        if (*p != '(') return 0;
        p++;
        int32_t v[4] = {0, 0, 0, 1000}; int pct[4] = {0, 0, 0, 0}, k = 0;
        while (*p && *p != ')' && k < 4) {
            while (wu_isspace(*p) || *p == ',' || *p == '/') p++;
            if (*p == ')') break;
            if (!parse_num(&p, &v[k])) return 0;
            if (*p == '%') { pct[k] = 1; p++; }
            else if (hsl && k == 0) { if (wu_startsi(p, "deg")) p += 3; else if (wu_startsi(p, "turn")) { v[0] *= 360; p += 4; } }
            k++;
        }
        if (k < 3) return 0;
        int a = 255;
        if (k == 4) a = clamp255(pct[3] ? (v[3] * 255 + 50000) / 100000 : (v[3] * 255 + 500) / 1000);   /* SOMA_526_CANVAS: redondeo (0.5 -> 128, como Chrome) */
        uint32_t rgb;
        if (hsl) rgb = hsl_to_rgb(v[0] / 1000, v[1] / 100, v[2] / 100);
        else {
            int c[3]; for (int i = 0; i < 3; i++) c[i] = clamp255(pct[i] ? v[i] * 255 / 100000 : (v[i] + 500) / 1000);
            rgb = ((uint32_t)c[0] << 16) | ((uint32_t)c[1] << 8) | (uint32_t)c[2];
        }
        *ok = 1; return ((uint32_t)a << 24) | rgb;
    }
    if (wu_startsi(s, "transparent")) { *ok = 1; return 0; }
    {
        char nm[24]; uint32_t n = 0; while (wu_isalpha(s[n]) && n < 23) { nm[n] = (char)wu_lower(s[n]); n++; } nm[n] = 0;
        if (!n || wu_isalnum(s[n])) return 0;
        const char *p = color_names;
        while (*p) {
            const char *q = p; while (*q != ' ') q++;
            uint32_t l = (uint32_t)(q - p);
            const char *hx = q + 1; const char *e = hx; while (*e && *e != ' ') e++;
            if (l == n && wu_strneq(p, nm, n)) { uint32_t v = 0; for (int i = 0; i < 6; i++) v = (v << 4) | (uint32_t)wu_hexval(hx[i]); *ok = 1; return 0xFF000000u | v; }
            p = *e ? e + 1 : e;
        }
    }
    return 0;
}

uint32_t wc_parse_color(const char *s, int *ok) { return wc_parse_color_ex(s, ok); }

/* ============================ tokens y longitudes ============================ */

/* extrae un token (palabra con parentesis anidados, cadena, o separador ,/) */
static const char *next_tok(const char *p, const char *end, const char **ts, uint32_t *tl)
{
    while (p < end && wu_isspace(*p)) p++;
    if (p >= end) return 0;
    *ts = p;
    if (*p == ',' || *p == '/') { p++; *tl = 1; return p; }
    if (*p == '"' || *p == '\'') { char q = *p++; while (p < end && *p != q) { if (*p == '\\' && p + 1 < end) p++; p++; } if (p < end) p++; *tl = (uint32_t)(p - *ts); return p; }
    int depth = 0;
    while (p < end) {
        if (*p == '(') depth++;
        else if (*p == ')') { if (depth > 0 && !--depth) { p++; break; } }      /* SOMA_1122: tras un parentesis cerrado empieza otra cosa: minmax(0,1fr)max(340px,33%), url(x)no-repeat */
        else if (depth == 0 && (wu_isspace(*p) || *p == ',' || *p == '/')) { if (*p == '/' && p > *ts && p[-1] != ')' && 0) {} break; }
        else if ((*p == '"' || *p == '\'') && depth > 0) { char q = *p++; while (p < end && *p != q) p++; }
        p++;
    }
    *tl = (uint32_t)(p - *ts); return p;
}

struct lin { int64_t px, pct; int scalar; int64_t sc; int8_t cuad, ang; };   /* px en milesimas; pct en millonesimas de 1 % (SOMA_1008: 100%/70 sin perder nada); cuad: es largo x largo (SOMA_992); ang: sc son milesimas de grado */
#include "web_calcf.inc"

/* SOMA_248_DOC: escala global de las unidades absolutas (px, pt, cm, mm, in...) en %. 100 = normal (el navegador). Los documentos
 * se pintan a 150 % para imprimir y exportar a PDF con nitidez: todo el CSS escala igual, como el zoom de un navegador. */
int g_wc_zoom = 100;
int (*g_wc_zoom_owner)(void);            /* si esta puesto, la escala solo vale en el hilo que la pidio (el navegador sigue a 100 %) */
int wc_js_crudo;
int wc_medida(void) { return g_wc_zoom == 100 || (g_wc_zoom_owner && !g_wc_zoom_owner()) ? 100 : g_wc_zoom; }
int wc_de_css(int v) { const int z = wc_medida(); if (z == 100 || wc_js_crudo) return v; const int64_t a = v < 0 ? -(int64_t)v : v, r = (a * z + 50) / 100; return (int)(v < 0 ? -r : r); }
/* el numero entero de pixeles que da esos puntos; si no lo da ninguno, el siguiente (lo que mide y se pone a si mismo no encoge) */
int wc_a_css(int v)
{
    const int z = wc_medida(); if (z == 100 || wc_js_crudo) return v;
    const int64_t a = v < 0 ? -(int64_t)v : v; int64_t c = (a * 100 + z / 2) / z; if ((c * z + 50) / 100 != a) c = (a * 100 + z - 1) / z;
    return (int)(v < 0 ? -c : c);
}
#define WZ(v) ((g_wc_zoom == 100 || (g_wc_zoom_owner && !g_wc_zoom_owner())) ? (int64_t)(v) : (int64_t)(v) * g_wc_zoom / 100)
static int unit_len(const char *p, uint32_t n)
{
    uint32_t i = 0; while (i < n && (wu_isalpha(p[i]) || p[i] == '%')) i++; return (int)i;
}

static int calc_val(const char **pp, const char *end, const struct lctx *cx, struct lin *o, int depth);

static int calc_factor(const char **pp, const char *end, const struct lctx *cx, struct lin *o, int depth)
{
    const char *p = *pp; while (p < end && wu_isspace(*p)) p++;
    if (p >= end || depth > 30) return 0;      /* SOMA_998: 6 no bastaban (Figma anida 8) */
    if (*p == '(') { p++; if (!calc_val(&p, end, cx, o, depth + 1)) return 0; while (p < end && wu_isspace(*p)) p++; if (p < end && *p == ')') p++; *pp = p; return 1; }
    if (wu_startsi(p, "calc(")) { p += 5; if (!calc_val(&p, end, cx, o, depth + 1)) return 0; while (p < end && wu_isspace(*p)) p++; if (p < end && *p == ')') p++; *pp = p; return 1; }
    if (wu_startsi(p, "min(") || wu_startsi(p, "max(") || wu_startsi(p, "clamp(")) {
        int isclamp = wu_lower(p[1]) == 'l', ismin = wu_lower(p[1]) == 'i'; p += isclamp ? 6 : 4;
        struct lin a[3]; int n = 0;
        #define CMV(q) ((q).scalar ? (q).sc : (q).px + calc_pct((q).pct))      /* SOMA_1122: tambien entre numeros sueltos, y con mas de tres */
        for (;;) { if (!calc_val(&p, end, cx, &a[n], depth + 1)) return 0; n++; if (n == 3 && !isclamp) { if (ismin ? CMV(a[1]) < CMV(a[0]) : CMV(a[1]) > CMV(a[0])) a[0] = a[1]; a[1] = a[2]; n = 2; } while (p < end && wu_isspace(*p)) p++; if (p < end && *p == ',') { if (n >= 3) return 0; p++; continue; } break; }
        if (p < end && *p == ')') p++;
        /* sin contenedor conocido: se elige por el valor en px (aprox. 800 px para %) */
        int64_t k[3]; for (int i = 0; i < n; i++) k[i] = CMV(a[i]);
        #undef CMV
        int pick = 0;
        if (isclamp && n == 3) { pick = k[1] < k[0] ? 0 : (k[1] > k[2] ? 2 : 1); }
        else for (int i = 1; i < n; i++) if (ismin ? k[i] < k[pick] : k[i] > k[pick]) pick = i;
        *o = a[pick]; if (g_calc_de && o->pct) { o->px += calc_pct(o->pct); o->pct = 0; } *pp = p; return 1;
    }
    int32_t v; const char *p0 = p; memset(o, 0, sizeof *o);
    if (p < end && wu_isalpha(*p)) { int r = calc_funcion(&p, end, cx, o, depth); if (r) *pp = p; return r; }   /* SOMA_992: round(), mod(), abs(), sin(), pow()... */
    if (p + 1 < end && *p == '-' && wu_isalpha(p[1])) { p++; if (!calc_funcion(&p, end, cx, o, depth)) return 0; o->px = -o->px; o->pct = -o->pct; o->sc = -o->sc; *pp = p; return 1; }
    if (!parse_num(&p, &v)) return 0;
    if ((p[0] == 'e' || p[0] == 'E') && p + 1 < end && (wu_isdigit(p[1]) || ((p[1] == '-' || p[1] == '+') && wu_isdigit(p[2])))) {   /* 3.40282e38px: el "infinito" de Tailwind */
        int en = p[1] == '-', x = 0; p += 1 + (p[1] == '-' || p[1] == '+'); while (p < end && wu_isdigit(*p)) { if (x < 60) x = x * 10 + (*p - '0'); p++; }
        int64_t g = v; while (x-- > 0 && g) { g = en ? g / 10 : g * 10; if (g > 2000000000LL) g = 2000000000LL; if (g < -2000000000LL) g = -2000000000LL; } v = (int32_t)g; }
    uint32_t ul = (uint32_t)unit_len(p, (uint32_t)(end - p));
    o->px = 0; o->pct = 0; o->scalar = 0; o->sc = v;
    if (ul == 0) { o->scalar = 1; }
    else if (ul == 1 && *p == '%') {
        int64_t m = 0; int k = -1, neg = 0; if (*p0 == '-' || *p0 == '+') neg = *p0++ == '-';      /* todos sus decimales: 33.333333% */
        for (; p0 < p && (wu_isdigit(*p0) || *p0 == '.') && k < 6; p0++) if (*p0 == '.') k = k < 0 ? 0 : 6; else { if (m < 1000000000000LL) m = m * 10 + (*p0 - '0'); if (k >= 0) k++; }
        for (k = k < 0 ? 0 : k; k < 6; k++) m *= 10;
        o->pct = p0 < p && !wu_isdigit(*p0) ? (int64_t)v * 1000 : neg ? -m : m;
    }
    else if (ul == 2 && wu_strnieq(p, "px", 2)) o->px = WZ(v);
    else if (ul == 2 && wu_strnieq(p, "em", 2)) o->px = (int64_t)v * cx->font_px;
    else if (ul == 3 && wu_strnieq(p, "rem", 3)) o->px = (int64_t)v * cx->root_px;
    else if (ul == 2 && wu_strnieq(p, "pt", 2)) o->px = WZ((int64_t)v * 4 / 3);
    else if (ul == 3 && (wu_lower(p[0]) == 'd' || wu_lower(p[0]) == 's' || wu_lower(p[0]) == 'l') && wu_strnieq(p + 1, "vh", 2) && !g_wl181_off) o->px = (int64_t)v * cx->vh / 100;   /* SOMA_181: dvh/svh/lvh */
    else if (ul == 3 && (wu_lower(p[0]) == 'd' || wu_lower(p[0]) == 's' || wu_lower(p[0]) == 'l') && wu_strnieq(p + 1, "vw", 2) && !g_wl181_off) o->px = (int64_t)v * cx->vw / 100;
    else if (ul == 2 && wu_strnieq(p, "lh", 2) && !g_wl181_off) o->px = (int64_t)v * cx->font_px * 118 / 100;
    else if (ul == 3 && wu_strnieq(p, "rlh", 3) && !g_wl181_off) o->px = (int64_t)v * cx->root_px * 118 / 100;
    else if (ul == 2 && wu_strnieq(p, "vw", 2)) o->px = (int64_t)v * cx->vw / 100;
    else if (ul == 2 && wu_strnieq(p, "vh", 2)) o->px = (int64_t)v * cx->vh / 100;
    else if (ul == 4 && wu_strnieq(p, "vmin", 4)) o->px = (int64_t)v * (cx->vw < cx->vh ? cx->vw : cx->vh) / 100;
    else if (ul == 4 && wu_strnieq(p, "vmax", 4)) o->px = (int64_t)v * (cx->vw > cx->vh ? cx->vw : cx->vh) / 100;
    else if (ul == 3 && wu_strnieq(p, "cq", 2)) o->px = (int64_t)v * (wu_lower(p[2]) == 'w' || wu_lower(p[2]) == 'i' ? cx->cqw : cx->cqh) / 100;   /* SOMA_966 */
    else if (ul == 5 && wu_strnieq(p, "cqm", 3)) o->px = (int64_t)v * ((cx->cqw < cx->cqh) == (wu_lower(p[3]) == 'i') ? cx->cqw : cx->cqh) / 100;
    else if (ul == 2 && wu_strnieq(p, "ch", 2)) o->px = (int64_t)v * cx->font_px * (g_wl181_off ? 500 : 636) / 1000;   /* SOMA_181: ancho del 0 de la fuente (antes media em) */
    else if (ul == 2 && wu_strnieq(p, "ex", 2)) o->px = (int64_t)v * cx->font_px / 2;
    else if (ul == 2 && wu_strnieq(p, "cm", 2)) o->px = WZ((int64_t)v * 3780 / 100);
    else if (ul == 2 && wu_strnieq(p, "mm", 2)) o->px = WZ((int64_t)v * 378 / 100);
    else if (ul == 2 && wu_strnieq(p, "in", 2)) o->px = WZ((int64_t)v * 96);
    else if (ul == 2 && wu_strnieq(p, "pc", 2)) o->px = WZ((int64_t)v * 16);
    else if (ul == 1 && wu_lower(*p) == 'q') o->px = WZ((int64_t)v * 945 / 1000);
    else if (ul == 3 && wu_strnieq(p, "deg", 3)) { o->scalar = 1; o->ang = 1; }
    else if (ul == 3 && wu_strnieq(p, "rad", 3)) { o->scalar = 1; o->ang = 1; o->sc = (int64_t)v * 5729578 / 100000; }
    else if (ul == 4 && wu_strnieq(p, "turn", 4)) { o->scalar = 1; o->ang = 1; o->sc = (int64_t)v * 360; }
    else if (ul == 4 && wu_strnieq(p, "grad", 4)) { o->scalar = 1; o->ang = 1; o->sc = (int64_t)v * 9 / 10; }
    else if (ul == 2 && wu_strnieq(p, "fr", 2)) { o->scalar = 1; *pp = p; return 1; }
    else return 0;
    p += ul; *pp = p; return 1;
}

static int calc_term(const char **pp, const char *end, const struct lctx *cx, struct lin *o, int depth)
{
    if (!calc_factor(pp, end, cx, o, depth)) return 0;
    for (;;) {
        const char *p = *pp; while (p < end && wu_isspace(*p)) p++;
        if (p >= end || (*p != '*' && *p != '/')) return 1;
        char op = *p++; *pp = p;
        struct lin b; if (!calc_factor(pp, end, cx, &b, depth)) return 0;
        if (op == '*') {
            if (b.scalar) { o->px = o->px * b.sc / 1000; o->pct = o->pct * b.sc / 1000; if (o->scalar) o->sc = o->sc * b.sc / 1000; if (b.ang) o->ang = 1; }
            else if (!o->scalar) { if (o->pct || b.pct || o->cuad || b.cuad) return 0; o->px = o->px * b.px / 1000; o->cuad = 1; }   /* SOMA_992: largo x largo, para dividirlo despues */
            else if (o->scalar) { int64_t s = o->sc; *o = b; o->px = o->px * s / 1000; o->pct = o->pct * s / 1000; }
            else return 0;
        } else {
            if (!b.scalar) {                                             /* SOMA_992: largo entre largo es un numero (la letra fluida de media web) */
                if (o->scalar || o->pct || b.pct || b.cuad || !b.px) return 0;
                int64_t q = o->px * 1000 / b.px; if (o->cuad) { o->cuad = 0; o->px = q; } else { o->px = 0; o->scalar = 1; o->sc = q; } continue; }
            if (b.sc == 0) return 0;
            o->px = o->px * 1000 / b.sc; o->pct = o->pct * 1000 / b.sc; if (o->scalar) o->sc = o->sc * 1000 / b.sc;
        }
    }
}

static int calc_val(const char **pp, const char *end, const struct lctx *cx, struct lin *o, int depth)
{
    if (!calc_term(pp, end, cx, o, depth)) return 0;
    for (;;) {
        const char *p = *pp; while (p < end && wu_isspace(*p)) p++;
        if (p >= end || (*p != '+' && *p != '-')) return 1;
        char op = *p++; *pp = p;
        struct lin b; if (!calc_term(pp, end, cx, &b, depth)) return 0;
        if (op == '+') { o->px += b.px; o->pct += b.pct; } else { o->px -= b.px; o->pct -= b.pct; }
        o->scalar = o->scalar && b.scalar; if (o->scalar) o->sc += (op == '+' ? b.sc : -b.sc);
    }
}

/* SOMA_530_CSS: min(), max() y clamp() con % y px a la vez: la expresion entera (cada argumento ya en px + %) en un almacen comun
 * y sin duplicados; la maquetacion la evalua con el ancho de verdad del contenedor. Si se llena, queda la aproximacion de siempre. */
#define WEXPR_N 4096
struct wexpr { uint8_t op, n; int32_t px[3], pct[3]; };
static struct wexpr g_wexpr[WEXPR_N]; static uint32_t g_nwexpr = 1;
static uint16_t wexpr_pon(int op, int n, const struct lin *a)
{
    struct wexpr x; memset(&x, 0, sizeof x); x.op = (uint8_t)op; x.n = (uint8_t)n;
    for (int i = 0; i < n; i++) { x.px[i] = (int32_t)((a[i].px + (a[i].px >= 0 ? 500 : -500)) / 1000); x.pct[i] = (int32_t)(a[i].pct / 10000); }
    for (uint32_t i = 1; i < g_nwexpr; i++) if (!memcmp(&g_wexpr[i], &x, sizeof x)) return (uint16_t)i;
    if (g_nwexpr >= WEXPR_N) return 0;
    g_wexpr[g_nwexpr] = x; return (uint16_t)g_nwexpr++;
}
/* SOMA_1323: las demas (round(12% - 1rem, 1px), calc(100% - max(10%, 20px) * 2)): el texto de la cuenta, que se rehace al colocar */
#define WTEX_N 1024
static struct { struct lctx cx; uint32_t en; uint16_t n; } g_wtex[WTEX_N]; static uint32_t g_nwtex, g_wtexp; static char g_wtexs[49152];
static uint16_t wexpr_texto(const char *b, uint32_t n, const struct lctx *cx)
{
    uint32_t k = 0; while (k < g_nwtex && !(g_wtex[k].n == n && !memcmp(&g_wtex[k].cx, cx, sizeof *cx) && !memcmp(g_wtexs + g_wtex[k].en, b, n))) k++;
    if (k == g_nwtex) {
        if (k >= WTEX_N || g_wtexp + n + 1 > sizeof g_wtexs) return 0;
        g_wtex[k].cx = *cx; g_wtex[k].en = g_wtexp; g_wtex[k].n = (uint16_t)n; memcpy(g_wtexs + g_wtexp, b, n); g_wtexs[g_wtexp + n] = 0; g_wtexp += n + 1; g_nwtex++;
    }
    struct wexpr x; memset(&x, 0, sizeof x); x.op = 9; x.px[0] = (int32_t)k;
    for (uint32_t i = 1; i < g_nwexpr; i++) if (!memcmp(&g_wexpr[i], &x, sizeof x)) return (uint16_t)i;
    if (g_nwexpr >= WEXPR_N) return 0;
    g_wexpr[g_nwexpr] = x; return (uint16_t)g_nwexpr++;
}
static int wtex_eval(uint32_t k, int base)
{
    static struct { uint32_t k; int base, r, z; } K[64]; const uint32_t i = (k * 7u + (uint32_t)base) & 63u;
    if (K[i].k == k + 1 && K[i].base == base && K[i].z == g_wc_zoom) return K[i].r;
    const char *p = g_wtexs + g_wtex[k].en; struct lin l; g_calc_de = 1; g_calc_base = base; const int bien = calc_val(&p, p + g_wtex[k].n, &g_wtex[k].cx, &l, 0); g_calc_de = 0;
    const int64_t v = bien && !l.scalar ? l.px + l.pct * base / 100000 : 0; const int r = (int)((v + (v >= 0 ? 500 : -499)) / 1000);
    K[i].k = k + 1; K[i].z = g_wc_zoom; K[i].base = base; K[i].r = r; return r;
}
int wc_expr_eval(uint16_t ex, int base)
{
    if (!ex || ex >= g_nwexpr) return 0;
    const struct wexpr *x = &g_wexpr[ex]; int v[3] = { 0, 0, 0 };
    if (x->op == 9) return wtex_eval((uint32_t)x->px[0], base);
    for (int i = 0; i < x->n; i++) v[i] = x->px[i] + (int)(((int64_t)base * x->pct[i]) / 10000);
    if (x->op == 3 && x->n == 3) { int m = v[1] < v[2] ? v[1] : v[2]; return v[0] > m ? v[0] : m; }   /* clamp(a, b, c) = max(a, min(b, c)) */
    int r = v[0];
    for (int i = 1; i < x->n; i++) r = x->op == 1 ? (v[i] < r ? v[i] : r) : (v[i] > r ? v[i] : r);
    return r;
}
/* "min(a, b)", "max(...)" o "clamp(a, b, c)" que ocupa todo el valor y mezcla % con px: su expresion; 0 si no es el caso */
static uint16_t wexpr_de(const char *b, uint32_t n, const struct lctx *cx)
{
    const char *p = b, *e = b + n; while (p < e && wu_isspace(*p)) p++;
    int op = wu_startsi(p, "min(") ? 1 : wu_startsi(p, "max(") ? 2 : wu_startsi(p, "clamp(") ? 3 : 0;
    if (!op) return 0;
    p += op == 3 ? 6 : 4;
    struct lin a[3]; int k = 0, hay_pct = 0, hay_px = 0;
    while (k < 3) {
        if (!calc_val(&p, e, cx, &a[k], 1) || a[k].scalar) return 0;
        if (a[k].pct) hay_pct = 1;
        if (a[k].px || !a[k].pct) hay_px = 1;
        k++; while (p < e && wu_isspace(*p)) p++;
        if (p < e && *p == ',') { p++; continue; }
        break;
    }
    if (p >= e || *p != ')') return 0;
    p++; while (p < e && wu_isspace(*p)) p++;
    if (p < e || (op == 3 && k != 3) || (op != 3 && k < 2) || !hay_pct || !hay_px) return 0;
    return wexpr_pon(op, k, a);
}
static void parte_pal(struct wstyle *st) { st->word_break = st->wb_css == 1 ? 1 : st->wb_css == 3 || st->ow_css == 2 ? 3 : st->ow_css ? 2 : 0; }
static int ancho_clave(const char *v, uint32_t n, struct wlen *o)       /* SOMA_1008: min-width y max-width con palabras */
{
    static const char *const K[] = { "min-content", "fit-content", "max-content", "-webkit-min-content", "-webkit-fit-content", "-webkit-max-content", "-moz-fit-content" };
    for (int i = 0; i < 7; i++) if (wu_strlen(K[i]) == n && wu_strnieq(v, K[i], n)) { int k = i == 6 ? 1 : i % 3; memset(o, 0, sizeof *o); o->kind = k ? LK_FIT : LK_MINC; o->px = k == 2; return 1; }
    return 0;
}
static int parse_len(const char *t, uint32_t n, const struct lctx *cx, struct wlen *o, int allow_num_as_px)
{
    char b[600]; if (n >= sizeof(b)) return 0;   /* SOMA_992: 600; SOMA_530_CSS: antes 96 (un clamp() largo no cabia) */
    memcpy(b, t, n); b[n] = 0;
    memset(o, 0, sizeof(*o));
    if (wu_strieq(b, "auto")) { o->kind = LK_AUTO; return 1; }
    if (wu_strieq(b, "none") || wu_strieq(b, "normal")) { o->kind = LK_NONE; return 1; }
    if (wu_strieq(b, "max-content") || wu_strieq(b, "fit-content") || wu_strieq(b, "min-content") || wu_strieq(b, "-webkit-fill-available") || wu_strieq(b, "stretch")) { o->kind = LK_AUTO; return 1; }
    {
        const char *p = b; struct lin l; g_calc_aprox = 0;
        if (!calc_val(&p, b + n, cx, &l, 0)) return 0;
        const int aprox = g_calc_aprox; if (l.cuad) return 0;
        while (wu_isspace(*p)) p++;
        if (*p && *p != ')') {
            /* fr */
            if (l.scalar == 0 && l.px == 0 && l.pct == 0) return 0;
        }
        if (*p && wu_strnieq(p, "fr", 2)) { o->kind = LK_FR; o->px = (int32_t)(l.sc / 10); return 1; }
        if (*p && *p != ')') return 0;
        if (l.scalar && !allow_num_as_px) { if (l.sc != 0) return 0; }
        o->kind = LK_VAL;
        o->px = (int32_t)((l.scalar ? l.sc : l.px + (l.px >= 0 ? 500 : -500)) / 1000);
        if (l.scalar) o->px = (int32_t)WZ(l.sc / 1000);
        o->pct = (int32_t)(l.pct / 10000); { int64_t q = l.pct % 10000; o->pf = (uint8_t)((q < 0 ? -q : q) * 128 / 10000); }
        if (!g_wl181_off) { o->ex = wexpr_de(b, n, cx); if (!o->ex && aprox && !l.scalar) o->ex = wexpr_texto(b, n, cx); }                  /* SOMA_530_CSS */
    }
    return 1;
}

/* SOMA_1008: el atributo sizes de una imagen: "(max-width: 600px) 100vw, 50vw" */
int wc_sizes(const char *s, int vw, int vh)
{
    struct lctx cx = { 16, 16, vw, vh, 0, 0 };
    while (s && *s) {
        const char *q = s, *u = s; int d = 0; for (; *q && (d || *q != ','); q++) { if (*q == '(') d++; else if (*q == ')') d--; if (!d && wu_isspace(*q)) { const char *z = q; while (wu_isspace(*z)) z++; if (*z && *z != ',') u = z; } }
        while (u < q && wu_isspace(*u)) u++;
        const char *e = q; while (e > u && wu_isspace(e[-1])) e--;
        const char *c = s, *ce = u; while (c < ce && wu_isspace(*c)) c++;
        while (ce > c && wu_isspace(ce[-1])) ce--;
        struct wlen l; if (e > u && (c == ce || wc_media(c, (uint32_t)(ce - c), vw, vh)) && parse_len(u, (uint32_t)(e - u), &cx, &l, 0) && l.kind == LK_VAL && !l.pct && l.px >= 0) return l.px;
        s = *q ? q + 1 : q;
    }
    return vw;
}
int wc_parse_length_px(const char *s, int base)
{
    struct lctx cx = { 16, 16, 1024, 768, 0, 0 }; struct wlen l;
    if (!parse_len(s, wu_strlen(s), &cx, &l, 1) || l.kind != LK_VAL) return 0;
    return l.px + (int)((int64_t)base * l.pct / 10000);
}

int (*wc_lh_normal)(const struct wstyle *s);
int wc_line_px(const struct wstyle *s)
{
    if (s->lh_mode == 2) return s->lh_val;
    if (s->lh_mode == 1) return (s->font_px * s->lh_val + 500) / 1000;   /* SOMA_967: con milesimas: 1.4286 x 14 son 20 */
    if (wc_lh_normal) return wc_lh_normal(s);
    return (s->font_px * (g_wf182_on ? 115 : 118) + 50) / 100;   /* SOMA_182: 'normal' de Liberation Sans/Arial = 1,149 */
}

/* ============================ propiedades ============================ */
int g_wf182_on;                          /* SOMA_182: contenido web con Liberation Sans (lo fija web_page.c; 0 = DejaVu como antes) */
int g_wl181_off;                         /* SOMA_181: soma.weblayout=off (o modo seguro) deja la maquetacion como antes del parche 181 */
int g_wc351_off;                         /* SOMA_351: 1 = calcula los estilos sin el filtro de antepasados (pruebas) */
#define PROPLIST(X) \
 X(DISPLAY,"display") X(POSITION,"position") X(FLOAT,"float") X(CLEAR,"clear") X(VISIBILITY,"visibility") X(OVERFLOW,"overflow") \
 X(OVERFLOW_X,"overflow-x") X(OVERFLOW_Y,"overflow-y") X(Z_INDEX,"z-index") X(TOP,"top") X(RIGHT,"right") X(BOTTOM,"bottom") X(LEFT,"left") \
 X(INSET,"inset") X(WIDTH,"width") X(HEIGHT,"height") X(MIN_WIDTH,"min-width") X(MAX_WIDTH,"max-width") X(MIN_HEIGHT,"min-height") \
 X(MAX_HEIGHT,"max-height") X(MARGIN,"margin") X(MARGIN_TOP,"margin-top") X(MARGIN_RIGHT,"margin-right") X(MARGIN_BOTTOM,"margin-bottom") \
 X(MARGIN_LEFT,"margin-left") X(PADDING,"padding") X(PADDING_TOP,"padding-top") X(PADDING_RIGHT,"padding-right") X(PADDING_BOTTOM,"padding-bottom") \
 X(PADDING_LEFT,"padding-left") X(BOX_SIZING,"box-sizing") X(BORDER,"border") X(BORDER_TOP,"border-top") X(BORDER_RIGHT,"border-right") \
 X(BORDER_BOTTOM,"border-bottom") X(BORDER_LEFT,"border-left") X(BORDER_WIDTH,"border-width") X(BORDER_STYLE,"border-style") X(BORDER_COLOR,"border-color") \
 X(BORDER_TOP_WIDTH,"border-top-width") X(BORDER_RIGHT_WIDTH,"border-right-width") X(BORDER_BOTTOM_WIDTH,"border-bottom-width") X(BORDER_LEFT_WIDTH,"border-left-width") \
 X(BORDER_TOP_STYLE,"border-top-style") X(BORDER_RIGHT_STYLE,"border-right-style") X(BORDER_BOTTOM_STYLE,"border-bottom-style") X(BORDER_LEFT_STYLE,"border-left-style") \
 X(BORDER_TOP_COLOR,"border-top-color") X(BORDER_RIGHT_COLOR,"border-right-color") X(BORDER_BOTTOM_COLOR,"border-bottom-color") X(BORDER_LEFT_COLOR,"border-left-color") \
 X(BORDER_RADIUS,"border-radius") X(OPACITY,"opacity") X(FLEX,"flex") X(FLEX_GROW,"flex-grow") X(FLEX_SHRINK,"flex-shrink") X(FLEX_BASIS,"flex-basis") \
 X(FLEX_DIRECTION,"flex-direction") X(FLEX_WRAP,"flex-wrap") X(FLEX_FLOW,"flex-flow") X(JUSTIFY_CONTENT,"justify-content") X(ALIGN_ITEMS,"align-items") \
 X(ALIGN_SELF,"align-self") X(ALIGN_CONTENT,"align-content") X(ORDER,"order") X(GAP,"gap") X(GRID_GAP,"grid-gap") X(ROW_GAP,"row-gap") X(COLUMN_GAP,"column-gap") \
 X(GRID_TEMPLATE_COLUMNS,"grid-template-columns") X(GRID_COLUMN,"grid-column") X(COLOR,"color") X(FONT_SIZE,"font-size") X(FONT_WEIGHT,"font-weight") \
 X(FONT_STYLE,"font-style") X(FONT_VARIATION_SETTINGS,"font-variation-settings") X(FONT_STRETCH,"font-stretch") X(FONT_FEATURE_SETTINGS,"font-feature-settings") X(FONT_KERNING,"font-kerning") X(FONT_VARIANT,"font-variant") X(FONT_VARIANT_NUMERIC,"font-variant-numeric") X(FONT_VARIANT_LIGATURES,"font-variant-ligatures") X(FONT_VARIANT_CAPS,"font-variant-caps") X(FONT_OPTICAL_SIZING,"font-optical-sizing") X(FONT_FAMILY,"font-family") X(FONT,"font") X(LINE_HEIGHT,"line-height") X(TEXT_ALIGN,"text-align") X(TEXT_DECORATION,"text-decoration") \
 X(TEXT_DECORATION_LINE,"text-decoration-line") X(TEXT_DECORATION_COLOR,"text-decoration-color") X(TEXT_DECORATION_STYLE,"text-decoration-style") X(TEXT_DECORATION_THICKNESS,"text-decoration-thickness") X(TEXT_UNDERLINE_OFFSET,"text-underline-offset") X(CARET_COLOR,"caret-color") X(TEXT_TRANSFORM,"text-transform") X(TEXT_INDENT,"text-indent") X(LETTER_SPACING,"letter-spacing") X(WORD_SPACING,"word-spacing") X(TEXT_ALIGN_LAST,"text-align-last") X(TAB_SIZE,"tab-size") X(IMAGE_RENDERING,"image-rendering") X(COLOR_SCHEME,"color-scheme") \
 X(WHITE_SPACE,"white-space") X(TEXT_WRAP,"text-wrap") X(TEXT_WRAP_STYLE,"text-wrap-style") X(TEXT_WRAP_MODE,"text-wrap-mode") X(VERTICAL_ALIGN,"vertical-align") X(TEXT_OVERFLOW,"text-overflow") X(WORD_BREAK,"word-break") X(OVERFLOW_WRAP,"overflow-wrap") \
 X(WORD_WRAP,"word-wrap") X(LIST_STYLE,"list-style") X(LIST_STYLE_TYPE,"list-style-type") X(LIST_STYLE_POSITION,"list-style-position") \
 X(BACKGROUND,"background") X(BACKGROUND_COLOR,"background-color") X(BACKGROUND_IMAGE,"background-image") X(BACKGROUND_REPEAT,"background-repeat") \
 X(BACKGROUND_SIZE,"background-size") X(BACKGROUND_POSITION,"background-position") X(BORDER_COLLAPSE,"border-collapse") X(CAPTION_SIDE,"caption-side") X(EMPTY_CELLS,"empty-cells") X(BORDER_SPACING,"border-spacing") \
 X(CURSOR,"cursor") X(TOP_LEFT_RADIUS,"border-top-left-radius") X(TOP_RIGHT_RADIUS,"border-top-right-radius") X(BOTTOM_LEFT_RADIUS,"border-bottom-left-radius") \
 X(BOTTOM_RIGHT_RADIUS,"border-bottom-right-radius") X(PLACE_ITEMS,"place-items") X(INSET_BLOCK_START,"inset-block-start") X(MARGIN_INLINE,"margin-inline") \
 X(MARGIN_BLOCK,"margin-block") X(PADDING_INLINE,"padding-inline") X(PADDING_BLOCK,"padding-block") X(BACKGROUND_POSITION_X,"background-position-x") X(BACKGROUND_POSITION_Y,"background-position-y") X(BACKGROUND_ATTACHMENT,"background-attachment") X(BACKGROUND_ORIGIN,"background-origin") X(BACKGROUND_CLIP,"background-clip") X(OUTLINE,"outline") X(CONTAINER,"container") X(CONTAINER_TYPE,"container-type") X(CONTAINER_NAME,"container-name") X(OUTLINE_WIDTH,"outline-width") X(OUTLINE_STYLE,"outline-style") X(OUTLINE_COLOR,"outline-color") X(OUTLINE_OFFSET,"outline-offset") X(TEXT_FILL,"text-fill-color") \
 X(BOX_SHADOW,"box-shadow") \
 X(TRANSFORM,"transform") X(TRANSLATE,"translate") X(ROTATE,"rotate") X(SCALE,"scale") X(TRANSFORM_ORIGIN,"transform-origin") X(BACKFACE,"backface-visibility") X(ASPECT_RATIO,"aspect-ratio") X(OBJECT_FIT,"object-fit") X(OBJECT_POSITION,"object-position") X(LINE_CLAMP,"line-clamp") X(BOX_ORIENT,"box-orient") \
 X(GRID_TEMPLATE_ROWS,"grid-template-rows") X(GRID_AUTO_ROWS,"grid-auto-rows") X(GRID_AUTO_COLUMNS,"grid-auto-columns") X(GRID_TEMPLATE_AREAS,"grid-template-areas") X(GRID_AREA,"grid-area") X(GRID_ROW,"grid-row") \
 X(GRID_COLUMN_START,"grid-column-start") X(GRID_COLUMN_END,"grid-column-end") X(GRID_ROW_START,"grid-row-start") X(GRID_ROW_END,"grid-row-end") \
 X(JUSTIFY_ITEMS,"justify-items") X(JUSTIFY_SELF,"justify-self") X(PLACE_SELF,"place-self") X(CLIP,"clip") X(CLIP_PATH,"clip-path") X(BORDER_IMAGE,"border-image") X(BORDER_IMAGE_SOURCE,"border-image-source") X(BORDER_IMAGE_SLICE,"border-image-slice") X(BORDER_IMAGE_WIDTH,"border-image-width") X(BORDER_IMAGE_OUTSET,"border-image-outset") X(BORDER_IMAGE_REPEAT,"border-image-repeat") X(POINTER_EVENTS,"pointer-events") X(USER_SELECT,"user-select") X(APPEARANCE,"appearance") X(ACCENT_COLOR,"accent-color") X(RESIZE,"resize") X(FIELD_SIZING,"field-sizing") X(CONTENT,"content") X(COUNTER_RESET,"counter-reset") X(COUNTER_INCREMENT,"counter-increment") X(COUNTER_SET,"counter-set") X(FILL,"fill") X(STROKE,"stroke") X(STROKE_WIDTH,"stroke-width") X(GRID_TEMPLATE,"grid-template") X(TABLE_LAYOUT_,"table-layout") X(GRID,"grid") X(GRID_AUTO_FLOW,"grid-auto-flow") X(TRANSITION,"transition") X(TRANSITION_PROPERTY,"transition-property") X(TRANSITION_DURATION,"transition-duration") X(TRANSITION_DELAY,"transition-delay") X(ANIMATION,"animation") X(ANIMATION_NAME,"animation-name") X(ANIMATION_DURATION,"animation-duration") X(ANIMATION_DELAY,"animation-delay") X(ANIMATION_ITER,"animation-iteration-count") X(ANIMATION_TIMING,"animation-timing-function") X(ANIMATION_DIRECTION,"animation-direction") X(ANIMATION_FILL,"animation-fill-mode") X(ANIMATION_PLAY,"animation-play-state") X(TRANSITION_TIMING,"transition-timing-function") X(PLACE_CONTENT,"place-content") X(INSET_INLINE,"inset-inline") X(INSET_BLOCK,"inset-block") \
 X(COLUMN_COUNT,"column-count") X(COLUMN_WIDTH,"column-width") X(COLUMNS,"columns") X(COLUMN_RULE,"column-rule") X(COLUMN_RULE_WIDTH,"column-rule-width") \
 X(COLUMN_RULE_STYLE,"column-rule-style") X(COLUMN_RULE_COLOR,"column-rule-color") X(COLUMN_FILL,"column-fill") X(BREAK_INSIDE,"break-inside") \
 X(ISOLATION,"isolation") X(MIX_BLEND_MODE,"mix-blend-mode") X(WILL_CHANGE,"will-change") X(CONTAIN,"contain") X(FILTER,"filter") X(BACKDROP_FILTER,"backdrop-filter") X(PERSPECTIVE,"perspective") X(MASK,"mask") X(MASK_IMAGE,"mask-image") X(MASK_SIZE,"mask-size") X(MASK_POSITION,"mask-position") X(MASK_REPEAT,"mask-repeat") X(MASK_ORIGIN,"mask-origin") X(MASK_CLIP,"mask-clip") X(MASK_COMPOSITE,"mask-composite") X(TEXT_SHADOW,"text-shadow") \
 X(FILL_OPACITY,"fill-opacity") X(STROKE_OPACITY,"stroke-opacity") X(STROKE_LINECAP,"stroke-linecap") X(STROKE_LINEJOIN,"stroke-linejoin") X(STROKE_MITERLIMIT,"stroke-miterlimit") X(STROKE_DASHARRAY,"stroke-dasharray") X(STROKE_DASHOFFSET,"stroke-dashoffset") \
 X(FILL_RULE,"fill-rule") X(CLIP_RULE,"clip-rule") X(TEXT_ANCHOR,"text-anchor") X(DOMINANT_BASELINE,"dominant-baseline") X(ALIGNMENT_BASELINE,"alignment-baseline") X(STOP_COLOR,"stop-color") X(STOP_OPACITY,"stop-opacity") X(PAINT_ORDER,"paint-order") \
 X(VECTOR_EFFECT,"vector-effect") X(MARKER_START,"marker-start") X(MARKER_MID,"marker-mid") X(MARKER_END,"marker-end") X(MARKER,"marker") X(SVG_D,"d") X(SVG_R,"r") X(SVG_CX,"cx") X(SVG_CY,"cy") X(SVG_X,"x") X(SVG_Y,"y") X(SVG_RX,"rx") X(SVG_RY,"ry") X(TRANSFORM_BOX,"transform-box")   /* SOMA_979_SVG */ \
 X(SCROLLBAR_WIDTH,"scrollbar-width") X(SCROLLBAR_COLOR,"scrollbar-color") X(SCROLL_SNAP_TYPE,"scroll-snap-type") X(SCROLL_SNAP_ALIGN,"scroll-snap-align") X(SCROLL_PADDING,"scroll-padding") X(SCROLL_PADDING_TOP,"scroll-padding-top") X(SCROLL_PADDING_LEFT,"scroll-padding-left") X(SCROLL_MARGIN,"scroll-margin") X(SCROLL_MARGIN_TOP,"scroll-margin-top") X(SCROLL_MARGIN_LEFT,"scroll-margin-left") X(SCROLL_BEHAVIOR,"scroll-behavior") X(BORDER_BLOCK,"border-block") X(BORDER_INLINE,"border-inline") X(BORDER_BLOCK_WIDTH,"border-block-width") X(BORDER_INLINE_WIDTH,"border-inline-width") X(BORDER_BLOCK_STYLE,"border-block-style") X(BORDER_INLINE_STYLE,"border-inline-style") X(BORDER_BLOCK_COLOR,"border-block-color") X(BORDER_INLINE_COLOR,"border-inline-color") X(ALL,"all")   /* SOMA_988 */   /* SOMA_534_COLUMNAS */
static const char *findn(const char *h, uint32_t hl, const char *n);   /* SOMA_PARCHE_028_UI (definida mas abajo) */
enum { PR_NONE = 0,
#define X(a, b) PR_##a,
PROPLIST(X)
#undef X
PR__COUNT, PR_CUSTOM };
uint32_t wc_est_gen;                       /* SOMA_978 */
uint32_t wc_svg_gen;                       /* SOMA_1340: lo mismo, pero solo lo de dentro de un dibujo */
static int aisla_bit(int p) { return p == PR_ISOLATION ? AISLA_ISOL : p == PR_MIX_BLEND_MODE ? AISLA_MEZCLA : p == PR_WILL_CHANGE ? AISLA_VA | AISLA_VAT : p == PR_CONTAIN ? AISLA_CONT : p == PR_FILTER ? AISLA_FILTRO : p == PR_BACKDROP_FILTER ? AISLA_FFONDO : p == PR_PERSPECTIVE ? AISLA_PERSP : p == PR_MASK || p == PR_MASK_IMAGE ? AISLA_MASC : 0; }
static const char *const prop_names[] = { "",
#define X(a, b) b,
PROPLIST(X)
#undef X
};

static int prop_id(const char *n, uint32_t l)
{
    if (l >= 2 && n[0] == '-' && n[1] == '-') return PR_CUSTOM;
    if (l > 8 && n[0] == '-' && n[1] == 'w' && wu_strneq(n, "-webkit-", 8)) { n += 8; l -= 8; }
    char b[40]; if (l >= sizeof(b)) return 0;
    for (uint32_t i = 0; i < l; i++) b[i] = (char)wu_lower(n[i]);
    b[l] = 0;
    for (int i = 1; i < PR__COUNT; i++) if (wu_streq(prop_names[i], b)) return i;
    /* SOMA_181: propiedades logicas (escritura de izquierda a derecha) */
    static const struct { const char *a, *b; } alias[] = {
        {"margin-inline-start", "margin-left"}, {"margin-inline-end", "margin-right"}, {"margin-block-start", "margin-top"}, {"margin-block-end", "margin-bottom"},
        {"padding-inline-start", "padding-left"}, {"padding-inline-end", "padding-right"}, {"padding-block-start", "padding-top"}, {"padding-block-end", "padding-bottom"},
        {"inset-inline-start", "left"}, {"inset-inline-end", "right"}, {"inset-block-end", "bottom"}, {"inline-size", "width"}, {"block-size", "height"},
        {"min-inline-size", "min-width"}, {"max-inline-size", "max-width"}, {"min-block-size", "min-height"}, {"max-block-size", "max-height"},
        {"border-inline-start-width", "border-left-width"}, {"border-inline-end-width", "border-right-width"}, {"border-block-start-width", "border-top-width"}, {"border-block-end-width", "border-bottom-width"},
        /* SOMA_188: mas alias logicos y nombres antiguos */
        {"inset-block-end", "bottom"}, {"grid-row-gap", "row-gap"}, {"grid-column-gap", "column-gap"},
        /* SOMA_534_COLUMNAS: nombres antiguos de las columnas (-webkit- ya se quita arriba) */
        {"-moz-column-count", "column-count"}, {"-moz-column-width", "column-width"}, {"-moz-columns", "columns"}, {"-moz-column-gap", "column-gap"},
        {"-moz-column-rule", "column-rule"}, {"page-break-inside", "break-inside"}, {"column-break-inside", "break-inside"},
        {"border-start-start-radius", "border-top-left-radius"}, {"border-start-end-radius", "border-top-right-radius"}, {"border-end-start-radius", "border-bottom-left-radius"}, {"border-end-end-radius", "border-bottom-right-radius"},
        {"border-inline-start", "border-left"}, {"border-inline-end", "border-right"}, {"border-block-start", "border-top"}, {"border-block-end", "border-bottom"},
        {"border-inline-start-color", "border-left-color"}, {"border-inline-end-color", "border-right-color"}, {"border-block-start-color", "border-top-color"}, {"border-block-end-color", "border-bottom-color"},
        {"border-inline-start-style", "border-left-style"}, {"border-inline-end-style", "border-right-style"}, {"border-block-start-style", "border-top-style"}, {"border-block-end-style", "border-bottom-style"},
    };
    for (unsigned k = 0; k < sizeof alias / sizeof alias[0]; k++) if (wu_streq(alias[k].a, b)) { for (int i = 1; i < PR__COUNT; i++) if (wu_streq(prop_names[i], alias[k].b)) return i; }
    return 0;
}

struct wdecl { uint16_t prop, vlen; uint8_t imp; const char *val; const char *name; uint16_t nlen; };
#define WC_HB351 4096u

struct wsel;
struct wrule { struct wsel *sel; struct wdecl *decls; uint16_t nd, amb; uint8_t traida;   /* SOMA_986: de que hoja es; vino por @import */ uint8_t origin, ini, capa; uint16_t mq; uint32_t order; struct wrule *bnext; uint32_t khash; };   /* SOMA_351: khash = hash completo de la clave del cubo */

struct wmq { const char *s; uint32_t n; int padre; uint8_t ok, cq, hay_cq; };   /* SOMA_962: una condicion de @media (web_media.inc) */
#define WC_SCR 16384u                    /* SOMA_989: los dibujos en data: dentro de una variable son largos */
struct wparte;
struct wcss {
    struct wparte **par; int npar, cpar;   /* SOMA_990 */
    void *ambs; uint32_t cap_amb, n_amb; uint16_t amb_act; uint8_t trae_act; uint16_t *amb_ord; uint32_t *amb_nr; int amb_visto; uint32_t amb_k; int sel_prof; struct wrule *espl;   /* SOMA_986_AMBITOS (web_ambito.inc); sel_prof: selectores dentro de selectores; espl: las reglas con :host, ::slotted o ::part */
    int val_n, val;                                                      /* SOMA_972: wc_mira_valor, ya mirado */
    struct wmq *mq; int nmq, capmq, ini;
    int cnt_todos;         /* SOMA_1038: en esta pasada corta se rehacen, en orden, todos los que cuentan o ensenan un contador: la cuenta sale entera */
    int cnt_fijo;          /* SOMA_1034: nadie ha entrado ni salido: los contadores valen lo mismo, y no hay que recorrer la pagina para saberlo */
    int movido;            /* y se ha transformado algo */
    uint8_t corta, usa_cols;         /* SOMA_1036; hay algo en columnas */
    int nivel, seudo;      /* SOMA_1034_REPINTA: lo que ha dado de si la ultima pasada (NIV_*); un ::before o ::after ha cambiado de texto */
    struct wincr *inc; struct wsec { const struct wnode *raiz; uint16_t id; uint8_t tarde; } *sec0, *sec1; int nsec0, nsec1, inc_nr, inc_nmq, npreg; uint32_t inc_ot; uint8_t inc_quita, inc_listo, inc_todo, inc_si, usa_cnt, indice, cnt_ve, usa_li; uint32_t inc_firma, inc_reglas, amb_firma;   /* SOMA_994 */
    struct wcapan *capas; int ncapas, capa_act; struct wpreg **preg; int usa_cq, usa_eng;   /* usa_eng: SOMA_1124. SOMA_966 (web_capasl.inc) */
    void *fns[128], *fks[128], *sns[128], *pks[64]; struct wpistas *pi_mz[64]; struct wfondo *fo_mz[64]; struct wsombras *so_mz[64]; unsigned mz_i; void *igs[128]; struct wfilt *fi_mz[64]; struct wclipf *cl_mz[64];   /* SOMA_965 */
    struct wkfs *kfs; struct wgx *gx_mz[64]; unsigned gx_i; void (*anima)(void *ud, struct wnode *n, struct wstyle *st, const struct wstyle *par, const struct wstyle *ini); void *anima_ud;   /* SOMA_964: @keyframes y quien anima (web_anim.inc) */
    struct wtf *tfs[256]; void *txs[256];                         /* SOMA_963: listas de transformaciones y textos ya guardados (en la arena del documento) */
    struct wdoc *d;
    int root_px;           /* SOMA_346: tamano de letra calculado de <html> (base de rem); 0 = aun no calculado */
    struct wstyle *phst;   /* SOMA_188: estilo temporal de ::placeholder */
    struct wrule **rules; int nrules, cap;
    struct wrule *univ; struct wrule *tagt[WT_COUNT]; struct wrule *idt[WC_HB351]; struct wrule *clst[WC_HB351]; struct wrule *att[256];   /* SOMA_351: 1024 cubos (antes 128) */
    uint16_t *abl; struct wnode **ast; int nast, cast;   /* SOMA_351: filtro de antepasados durante wc_compute */
    char **imports; int nimp, cimp, imp_next;
    uint32_t order;
    int vw, vh;
    struct wrule **match; int match_cap;
    char *scratch;                 /* expansion de var() */
    struct wlen cur_tmp;
    uint8_t remates;                 /* SOMA_1324: la letra de quien no pide ninguna: 1 con remates (wc_letra) */
    int pe_seen; const char *lim; uint32_t lim_n; int en_scope;      /* lim: SOMA_1319: lo que quita el limite de un @scope */
    /* SOMA_188: generado por ::before/::after y contadores CSS */
    char pc[512]; int pc_len;      /* ultimo valor de content aplicado (-1 = no hay) */
    char creset[160], cinc[160], cset[160];
    struct { char name[24]; int val; } cnt[24]; int ncnt;
    struct wvar **vtab;            /* SOMA_152: variables CSS internadas (sin fuga de arena por cada recalculo) */
    struct wsel **stab; const char **stab_key; /* SOMA_152: cache de selectores de querySelector/matches */
    struct wcfont fonts[WC_MAXFONT]; int nfont;   /* SOMA_348_FUENTES_WEB: @font-face */
    char fams[WC_MAXFAM][48]; int nfam;
    struct { uint32_t h; int nfam; uint8_t tipo, web; } ffd[400];      /* SOMA_1038: de cada una de ffams: serif, mono... y cual es de las de la pagina */
    const char *ffams[400]; int nffam; const char *fvars[64]; int nfvar;                                    /* SOMA_995 */
    struct { uint32_t k0, k1; uint8_t fam, cara, neg; } fcache[64]; };
static void peso_pon(struct wstyle *st, int w) { st->peso = (int16_t)w; st->bold = w > 500; }   /* SOMA_347: con solo regular y negrita, CSS elige la negrita para pesos > 500 */
/* SOMA_995: un font-weight: el numero, 0 = no vale */
static int peso_de(const char *v, uint32_t n, int par)
{
    if (wu_strnieq(v, "bold", 4) && n == 4) return 700;
    if (n == 6 && wu_strnieq(v, "normal", 6)) return 400;
    if (n == 6 && wu_strnieq(v, "bolder", 6)) return par < 350 ? 400 : par < 550 ? 700 : par < 900 ? 900 : par;
    if (n == 7 && wu_strnieq(v, "lighter", 7)) return par < 100 ? par : par < 550 ? 100 : par < 750 ? 400 : 700;
    if (!n || !wu_isdigit(*v)) return 0;
    int k = wu_atoi(v); return k >= 1 && k <= 1000 ? k : 0;
}

/* ---------------- aplicar propiedades ---------------- */
struct actx { struct lctx lc; const struct wstyle *par; struct wcss *c; };

static int is_kw(const char *t, uint32_t n, const char *k) { return wu_strlen(k) == n && wu_strnieq(t, k, n); }
static int tok_is_color(const char *t, uint32_t n) { char b[64]; if (n >= sizeof(b)) return 0; memcpy(b, t, n); b[n] = 0; int ok; wc_parse_color(b, &ok); return ok; }
static uint32_t tok_color(const char *t, uint32_t n, uint32_t cur, int *ok)
{
    char b[160]; *ok = 0; if (n >= sizeof(b)) return 0; memcpy(b, t, n); b[n] = 0;
    if (wu_strieq(b, "currentcolor")) { *ok = 1; return cur; }
    c181_cur_set = 1; c181_cur = cur;                   /* SOMA_181: currentcolor dentro de color-mix() */
    uint32_t r = wc_parse_color(b, ok);
    c181_cur_set = 0;
    return r;
}

static void set_len4(struct wlen *arr, int side_mask, const struct wlen *l) { for (int i = 0; i < 4; i++) if (side_mask & (1 << i)) arr[i] = *l; }

/* analiza hasta 4 longitudes (margin/padding) */
/* 0 = no vale y arr se queda como estaba. SOMA_1098_ENCAJE: margin-inline y otras cinco tomaban entonces lo que hubiera en la pila: en infojobs.net, una columna de 22.000 puntos */
static int apply_box4(struct actx *a, struct wlen *arr, const char *v, uint32_t vl, int neg_ok)
{
    struct wlen l[4]; int n = 0; const char *p = v, *e = v + vl, *ts; uint32_t tl;
    while (n < 4 && (p = next_tok(p, e, &ts, &tl))) {
        if (!parse_len(ts, tl, &a->lc, &l[n], 1)) return 0;
        if (!neg_ok && l[n].kind == LK_VAL && (l[n].px < 0 || l[n].pct < 0)) return 0;
        n++;
    }
    if (!n) return 0;
    struct wlen t = l[0], r = n > 1 ? l[1] : l[0], b = n > 2 ? l[2] : l[0], le = n > 3 ? l[3] : r;
    arr[0] = t; arr[1] = r; arr[2] = b; arr[3] = le; return 1;
}

static int border_style_of(const char *t, uint32_t n)
{
    if (is_kw(t, n, "none")) return 0;
    if (is_kw(t, n, "dashed")) return 2;
    if (is_kw(t, n, "dotted")) return 3;
    if (is_kw(t, n, "-soma-field")) return 4;    /* SOMA_188: borde de control (UA): 2px de caja, se pinta como el tema */
    if (is_kw(t, n, "-soma-button")) return 5;
    if (is_kw(t, n, "solid")) return 1;
    static const char *const M[] = { "double", "groove", "ridge", "inset", "outset", "hidden" }; for (int i = 0; i < 6; i++) if (is_kw(t, n, M[i])) return BE_DOBLE + i;      /* SOMA_1126 */
    return -1;
}
static int borde_llano(int bs) { return bs == BE_OCULTO ? 0 : bs > 3 ? 1 : bs; }      /* outline y column-rule: esos estilos, como solid */

static void apply_border_one(struct actx *a, struct wstyle *st, int mask, const char *v, uint32_t vl)
{
    const char *p = v, *e = v + vl, *ts; uint32_t tl; int w = 3, sty = 0, ok; uint32_t col = 1; int seen_style = 0;   /* 1: currentColor, que se resuelve al final (el color puede venir despues) */
    while ((p = next_tok(p, e, &ts, &tl))) {
        int bs = border_style_of(ts, tl);
        if (bs >= 0) { sty = bs; seen_style = 1; continue; }
        if (is_kw(ts, tl, "thin")) { w = (int)WZ(1); continue; } if (is_kw(ts, tl, "medium")) { w = (int)WZ(3); continue; } if (is_kw(ts, tl, "thick")) { w = (int)WZ(5); continue; }
        uint32_t c = is_kw(ts, tl, "currentcolor") ? (ok = 1, 1u) : tok_color(ts, tl, st->color, &ok);
        if (ok) { col = c; continue; }
        struct wlen l; if (parse_len(ts, tl, &a->lc, &l, 0) && l.kind == LK_VAL) w = l.px;
    }
    if (!seen_style) sty = 0;
    if (w < 0) w = 0;
    if (w > 200) w = 200;
    for (int i = 0; i < 4; i++) if (mask & (1 << i)) { st->bw_e[i] = (int16_t)w; st->border_w[i] = (int16_t)(sty && sty != BE_OCULTO ? w : 0); st->border_style[i] = (uint8_t)sty; st->border_color[i] = col; }
}

/* SOMA_188: escapes CSS en url()/cadenas: "\00003c" -> '<' (hasta 6 cifras hex + un espacio opcional), "\X" -> 'X'.
   Google y YouTube ponen asi sus iconos SVG: data:image/svg+xml,\00003csvg ... (antes: "formato desconocido") */
static char *css_unescape188(struct wa_arena *ar, const char *s, uint32_t n)
{
    int has = 0; for (uint32_t i = 0; i < n; i++) if (s[i] == '\\') { has = 1; break; }
    if (!has || g_wl181_off) return wa_strndup(ar, s, n);
    char *o = (char *)wa_alloc(ar, n + 1); if (!o) return 0; uint32_t k = 0;
    for (uint32_t i = 0; i < n; i++) {
        if (s[i] != '\\' || i + 1 >= n) { o[k++] = s[i]; continue; }
        i++;
        if (wu_ishex((unsigned char)s[i])) {
            uint32_t cp = 0; int d = 0; while (i < n && d < 6 && wu_ishex((unsigned char)s[i])) { cp = cp * 16 + (uint32_t)wu_hexval(s[i]); i++; d++; }
            if (i < n && (s[i] == ' ' || s[i] == '\t' || s[i] == '\n')) i++;
            i--;
            if (cp == 0 || cp > 0x10FFFF) cp = 0xFFFD;
            if (cp < 0x80) o[k++] = (char)cp;
            else if (cp < 0x800) { o[k++] = (char)(0xC0 | (cp >> 6)); o[k++] = (char)(0x80 | (cp & 63)); }
            else if (cp < 0x10000) { o[k++] = (char)(0xE0 | (cp >> 12)); o[k++] = (char)(0x80 | ((cp >> 6) & 63)); o[k++] = (char)(0x80 | (cp & 63)); }
            else { o[k++] = (char)(0xF0 | (cp >> 18)); o[k++] = (char)(0x80 | ((cp >> 12) & 63)); o[k++] = (char)(0x80 | ((cp >> 6) & 63)); o[k++] = (char)(0x80 | (cp & 63)); }
        } else if (s[i] == '\n') { /* continuacion de linea */ }
        else o[k++] = s[i];
    }
    o[k] = 0; return o;
}
static void apply_bg_token(struct actx *a, struct wstyle *st, const char *ts, uint32_t tl, struct wcss *c)
{
    (void)c;
    int ok; uint32_t col = tok_color(ts, tl, st->color, &ok);
    if (ok && !(tl > 3 && wu_strnieq(ts, "url", 3))) { st->bg_color = col; return; }
    if (tl > 4 && wu_strnieq(ts, "url(", 4)) {
        const char *p = ts + 4, *e = ts + tl - 1; while (p < e && wu_isspace(*p)) p++;
        char q = 0; if (p < e && (*p == '"' || *p == '\'')) q = *p++;
        const char *s = p; while (p < e && (q ? *p != q : !wu_isspace(*p))) { if (*p == '\\' && p + 1 < e) p++; p++; }
        st->bg_image = css_unescape188(&a->c->d->ar, s, (uint32_t)(p - s)); return;
    }
    if (tl > 16 && (wu_strnieq(ts, "linear-gradient(", 16) || wu_strnieq(ts, "repeating-linear-gradient(", 26) || 0)) {
        const char *p = ts + 16, *e = ts + tl - 1; const char *s2; uint32_t l2; int n = 0; uint32_t first = 0, last = 0; int dir = 0, rev = 0;
        if (wu_strnieq(ts, "repeating", 9)) p = ts + 26;
        while ((p = next_tok(p, e, &s2, &l2))) {
            if (l2 == 1 && *s2 == ',') continue;
            if (n == 0 && (is_kw(s2, l2, "to") )) {
                const char *s3; uint32_t l3; p = next_tok(p, e, &s3, &l3); if (p && (is_kw(s3, l3, "right") || is_kw(s3, l3, "left"))) { dir = 1; rev = is_kw(s3, l3, "left"); } else if (p && is_kw(s3, l3, "top")) rev = 1;
                const char *s4; uint32_t l4; const char *p2 = next_tok(p, e, &s4, &l4); (void)p2; (void)s4; (void)l4;
                continue;
            }
            if (l2 && (wu_isdigit(*s2) || *s2 == '-') && l2 > 3 && wu_strnieq(s2 + l2 - 3, "deg", 3)) { int d = wu_atoi(s2); d = ((d % 360) + 360) % 360; if (d == 90 || d == 270) dir = 1; if (d == 270 || d == 0) rev = 1; continue; }
            int ok2; uint32_t cc = tok_color(s2, l2, st->color, &ok2);
            if (ok2) { if (n == 0) first = cc; last = cc; n++; }
        }
        if (n >= 1) { st->has_grad = 1; st->grad_dir = (uint8_t)dir; st->grad_a = rev ? last : first; st->grad_b = rev ? first : last; if (n == 1) st->grad_b = st->grad_a; }
        return;
    }
    if ((tl > 16 && wu_strnieq(ts, "radial-gradient(", 16)) || (tl > 15 && wu_strnieq(ts, "conic-gradient(", 15)) || (tl > 26 && wu_strnieq(ts, "repeating-radial-gradient(", 26))) {
        /* SOMA_PARCHE_028_UI: los degradados radiales y conicos se aproximan con uno lineal vertical entre su primer y su ultimo color */
        const char *p = ts; while (p < ts + tl && *p != '(') p++; p++;
        const char *e = ts + tl - 1, *s2; uint32_t l2; int n = 0; uint32_t first = 0, last = 0;
        while ((p = next_tok(p, e, &s2, &l2))) { int ok2; uint32_t cc = tok_color(s2, l2, st->color, &ok2); if (ok2) { if (n == 0) first = cc; last = cc; n++; } }
        if (n >= 1) { st->has_grad = 1; st->grad_dir = 0; st->grad_a = first; st->grad_b = n > 1 ? last : first; }
        return;
    }
    if (is_kw(ts, tl, "no-repeat")) st->bg_repeat = 3; else if (is_kw(ts, tl, "repeat-x")) st->bg_repeat = 1; else if (is_kw(ts, tl, "repeat-y")) st->bg_repeat = 2; else if (is_kw(ts, tl, "repeat")) st->bg_repeat = 0;
    else if (is_kw(ts, tl, "none")) { st->bg_image = 0; st->has_grad = 0; }
    else if (is_kw(ts, tl, "cover")) st->bg_size_mode = 1; else if (is_kw(ts, tl, "contain")) st->bg_size_mode = 2;
    else if (is_kw(ts, tl, "center")) { st->bg_pos_x = 50; st->bg_pos_y = 50; }
    else if (is_kw(ts, tl, "left")) st->bg_pos_x = 0; else if (is_kw(ts, tl, "right")) st->bg_pos_x = 100;
    else if (is_kw(ts, tl, "top")) st->bg_pos_y = 0; else if (is_kw(ts, tl, "bottom")) st->bg_pos_y = 100;
}


/* SOMA_181: posicion y tamano de fondo completos (keywords, porcentajes y desplazamientos en px, "x / tamano") */
enum { BK_NONE = 0, BK_L, BK_R, BK_T, BK_B, BK_C };
struct bgpt { uint8_t kw; uint8_t has_len; struct wlen len; };
static int bg_kw_of(const char *t, uint32_t n)
{
    if (is_kw(t, n, "left")) return BK_L;
    if (is_kw(t, n, "right")) return BK_R;
    if (is_kw(t, n, "top")) return BK_T;
    if (is_kw(t, n, "bottom")) return BK_B;
    if (is_kw(t, n, "center")) return BK_C;
    return BK_NONE;
}
static int bg_is_lenlike(const char *t, uint32_t n) { return n && (wu_isdigit(t[0]) || t[0] == '.' || t[0] == '-' || t[0] == '+' || (n > 5 && (wu_strnieq(t, "calc(", 5) || wu_strnieq(t, "var(", 4)))); }
static void bg_axis(const struct bgpt *p, int *pct, int *off)
{
    if (p->kw) { *pct = p->kw == BK_L || p->kw == BK_T ? 0 : p->kw == BK_C ? 50 : 100; *off = 0; return; }
    if (p->has_len && p->len.kind == LK_VAL) { *pct = p->len.pct / 100; *off = p->len.px; return; }
    *pct = 50; *off = 0;
}
static void bg_set_pos(struct wstyle *st, const struct bgpt *pt, int n)
{
    int xp = 50, yp = 50, xo = 0, yo = 0;
    if (n == 1) {
        if (pt[0].kw == BK_T || pt[0].kw == BK_B) bg_axis(&pt[0], &yp, &yo); else bg_axis(&pt[0], &xp, &xo);
    } else if (n == 2) {
        const struct bgpt *a = &pt[0], *b = &pt[1];
        if (a->kw == BK_T || a->kw == BK_B || b->kw == BK_L || b->kw == BK_R) { const struct bgpt *t = a; a = b; b = t; }
        bg_axis(a, &xp, &xo); bg_axis(b, &yp, &yo);
    } else {
        int sx = 0, sy = 0;
        for (int i = 0; i < n; i++) {
            if (!pt[i].kw) continue;
            int off = 0, has = 0; if (i + 1 < n && !pt[i + 1].kw && pt[i + 1].has_len && pt[i + 1].len.kind == LK_VAL) { off = pt[i + 1].len.px; has = 1; }
            int isy = pt[i].kw == BK_T || pt[i].kw == BK_B || (pt[i].kw == BK_C && sx);
            int pc = pt[i].kw == BK_L || pt[i].kw == BK_T ? 0 : pt[i].kw == BK_C ? 50 : 100;
            if (pt[i].kw == BK_R || pt[i].kw == BK_B) off = -off;
            if (isy && !sy) { yp = pc; yo = off; sy = 1; } else if (!isy && !sx) { xp = pc; xo = off; sx = 1; }
            if (has) i++;
        }
    }
    st->bg_pos_x = (int16_t)xp; st->bg_pos_y = (int16_t)yp;
    st->bg_off_x = (int16_t)(xo < -30000 ? -30000 : xo > 30000 ? 30000 : xo); st->bg_off_y = (int16_t)(yo < -30000 ? -30000 : yo > 30000 ? 30000 : yo);
}
/* una componente de background-size; devuelve 1 si el token lo era */
static int bg_size_tok(struct actx *a, struct wstyle *st, const char *ts, uint32_t tl, int *idx)
{
    struct wlen l;
    if (is_kw(ts, tl, "cover")) { st->bg_size_mode = 1; *idx = 2; return 1; }
    if (is_kw(ts, tl, "contain")) { st->bg_size_mode = 2; *idx = 2; return 1; }
    int isauto = is_kw(ts, tl, "auto");
    if (!isauto && !(bg_is_lenlike(ts, tl) && parse_len(ts, tl, &a->lc, &l, 1) && l.kind == LK_VAL)) return 0;
    if (isauto) { l.kind = LK_AUTO; l.px = 0; l.pct = 0; }
    if (*idx == 0) { st->bg_w = l; st->bg_h.kind = LK_AUTO; st->bg_size_mode = 3; } else if (*idx == 1) st->bg_h = l;
    (*idx)++; return 1;
}
/* "background" (todo = 1) o background-position/-size: reparte los tokens */
static void apply_bg_geometry(struct actx *a, struct wstyle *st, const char *v, uint32_t vl, int todo, int only_size)
{
    struct bgpt pt[4]; int np = 0, after_slash = 0, sidx = 0; const char *p = v, *e = v + vl, *ts; uint32_t tl; struct wlen l;
    int have_pos = 0;
    while ((p = next_tok(p, e, &ts, &tl))) {
        if (tl == 1 && ts[0] == '/') { after_slash = 1; sidx = 0; continue; }
        if (tl == 1 && ts[0] == ',') break;                         /* varias capas: solo la primera */
        if (only_size) { bg_size_tok(a, st, ts, tl, &sidx); continue; }
        if (after_slash && bg_size_tok(a, st, ts, tl, &sidx)) continue;
        after_slash = 0;
        int kw = bg_kw_of(ts, tl);
        if (kw && np < 4) { pt[np].kw = (uint8_t)kw; pt[np].has_len = 0; np++; have_pos = 1; continue; }
        if (!kw && bg_is_lenlike(ts, tl) && np < 4 && parse_len(ts, tl, &a->lc, &l, 1) && l.kind == LK_VAL) { pt[np].kw = 0; pt[np].has_len = 1; pt[np].len = l; np++; have_pos = 1; continue; }
        if (todo) apply_bg_token(a, st, ts, tl, a->c);
        else if (!todo && (is_kw(ts, tl, "no-repeat") || is_kw(ts, tl, "repeat"))) apply_bg_token(a, st, ts, tl, a->c);
    }
    if (have_pos && !only_size) bg_set_pos(st, pt, np);
}

/* SOMA_347_NAVEGADOR_SERIF: tipo de la primera familia reconocible de font-family: 0 sans, 1 mono, 2 serif. Las familias que
 * SOMA no conoce (fuentes web: "Source-Serif", "Roboto Slab"...) se saltan hasta una conocida o generica, como hace el navegador
 * cuando la fuente no esta. Sin ninguna conocida: sans (lo de siempre en SOMA). */
static int family_kind(const char *v, uint32_t vl)
{
    const char *p = v, *e = v + vl;
    while (p < e) {
        while (p < e && (wu_isspace(*p) || *p == ',' || *p == '"' || *p == '\'')) p++;
        const char *s = p; while (p < e && *p != ',') p++;
        uint32_t l = (uint32_t)(p - s); char b[48]; if (l >= sizeof(b)) l = sizeof(b) - 1;
        for (uint32_t i = 0; i < l; i++) b[i] = (char)wu_lower(s[i]);
        while (l && (wu_isspace(b[l - 1]) || b[l - 1] == '"' || b[l - 1] == '\'')) l--;
        b[l] = 0;
        if (wu_find(b, "mono") || wu_find(b, "courier") || wu_find(b, "consolas") || wu_find(b, "menlo") || wu_find(b, "typewriter") || wu_find(b, "terminal")) return 1;
        if (wu_find(b, "sans") || wu_find(b, "arial") || wu_find(b, "helvetica") || wu_find(b, "verdana") || wu_find(b, "segoe") || wu_find(b, "roboto") ||
            wu_find(b, "system-ui") || wu_find(b, "apple-system") || wu_find(b, "blinkmacsystemfont") || wu_find(b, "tahoma") || wu_find(b, "inter") ||
            wu_find(b, "lato") || wu_find(b, "montserrat") || wu_find(b, "open sans") || wu_find(b, "ubuntu") || wu_find(b, "cursive") || wu_find(b, "fantasy")) {
            if (wu_find(b, "slab") && !wu_find(b, "sans")) return 2;   /* Roboto Slab: con serifa */
            return 0;
        }
        if (wu_find(b, "serif") || wu_find(b, "georgia") || wu_find(b, "times") || wu_find(b, "garamond") || wu_find(b, "cambria") || wu_find(b, "palatino") ||
            wu_find(b, "baskerville") || wu_find(b, "bodoni") || wu_find(b, "didot") || wu_find(b, "merriweather") || wu_find(b, "playfair") || wu_find(b, "lora") ||
            wu_find(b, "charter") || wu_find(b, "book antiqua") || wu_find(b, "minion") || wu_find(b, "caslon") || wu_find(b, "slab") || wu_find(b, "tiempos") ||
            wu_find(b, "majrit") || wu_find(b, "marat")) return 2;
    }
    return 3;                                                            /* ninguna conocida: la letra de siempre de la pagina (wc_letra) */
}
/* SOMA_348_FUENTES_WEB: la primera familia de la lista que sea de un @font-face de la pagina (antes de cualquier familia conocida) */
static int web_family(struct wcss *c, const char *v, uint32_t vl)
{
    if (!c || !c->nfam) return 0;
    const char *p = v, *e = v + vl;
    while (p < e) {
        while (p < e && (wu_isspace(*p) || *p == ',')) p++;
        char q = (p < e && (*p == '"' || *p == '\'')) ? *p++ : 0;
        const char *s = p; while (p < e && (q ? *p != q : *p != ',')) p++;
        uint32_t l = (uint32_t)(p - s); while (l && wu_isspace(s[l - 1])) l--;
        if (q && p < e) p++;
        while (p < e && *p != ',') p++;
        if (!l) continue;
        for (int i = 0; i < c->nfam; i++) if (wu_strlen(c->fams[i]) == l && wu_strnieq(c->fams[i], s, l)) return i + 1;
        if (is_kw(s, l, "serif") || is_kw(s, l, "sans-serif") || is_kw(s, l, "monospace")) return 0;   /* generica antes: no se busca mas */
    }
    return 0;
}
static void set_family(struct wstyle *st, const char *v, uint32_t vl) { int k = family_kind(v, vl); st->mono = (uint8_t)(k == 1); st->serif = (uint8_t)(k == 2); }
static int strncmp_(const char *a, const char *v, uint32_t n) { return wu_strlen(a) != n || memcmp(a, v, n); }
/* SOMA_1038: la misma lista de tipos se pone en miles de elementos: que es y si es de la pagina se averigua una vez (y otra si llega un @font-face nuevo) */
static void set_family_c(struct wcss *c, struct wstyle *st, const char *v, uint32_t vl)
{
    while (vl && wu_isspace(v[vl - 1])) vl--;
    while (vl && wu_isspace(*v)) { v++; vl--; }
    st->fmono = is_kw(v, vl, "monospace"); st->ffam = 0;
    const uint32_t h = wu_hash(v, vl); int k = 0; while (k < c->nffam && !(c->ffd[k].h == h && !strncmp_(c->ffams[k], v, vl))) k++;
    if (k == c->nffam && (k >= 400 || vl >= 600 || !(c->ffams[k] = wa_strndup(&c->d->ar, v, vl)))) { set_family(st, v, vl); st->wfam = (uint8_t)web_family(c, v, vl); return; }
    if (k == c->nffam) { c->nffam++; c->ffd[k].h = h; c->ffd[k].tipo = (uint8_t)family_kind(v, vl); if (c->ffd[k].tipo == 3) c->ffd[k].tipo = c->remates ? 2 : 0; c->ffd[k].nfam = -1; }
    if (c->ffd[k].nfam != c->nfam) { c->ffd[k].web = (uint8_t)web_family(c, v, vl); c->ffd[k].nfam = c->nfam; }
    st->mono = c->ffd[k].tipo == 1; st->serif = c->ffd[k].tipo == 2; st->wfam = c->ffd[k].web; st->ffam = (int16_t)(k + 1);
}
/* SOMA_988: el tamano es fijo (px, pt, vw...)? Con em, %, rem o una palabra, `font-family: monospace` a secas lo encoge a 13/16, como en los demas navegadores */
static void fs_tipo(struct wstyle *st, const struct wstyle *par, const char *t, uint32_t n)
{
    if (n) st->fs_abs = par->fs_abs;
    if (!n || is_kw(t, n, "smaller") || is_kw(t, n, "larger") || t[n - 1] == '%' || (n > 2 && wu_isalpha(t[0]) == 0 && t[n - 1] == 'm' && t[n - 2] == 'e')) return;
    st->fs_abs = !wu_isalpha(t[0]) || t[n - 1] == ')';
}

static int font_size_of(struct actx *a, const char *t, uint32_t n, int *out)
{
    static const struct { const char *k; int px; } kw[] = { {"xx-small", 9}, {"x-small", 10}, {"small", 13}, {"medium", 16}, {"large", 18}, {"x-large", 24}, {"xx-large", 32}, {"xxx-large", 48} };
    for (unsigned i = 0; i < sizeof(kw) / sizeof(kw[0]); i++) if (is_kw(t, n, kw[i].k)) { *out = (int)WZ(kw[i].px); return 1; }
    if (is_kw(t, n, "smaller")) { *out = a->lc.font_px * 83 / 100; return 1; }
    if (is_kw(t, n, "larger")) { *out = a->lc.font_px * 120 / 100; return 1; }
    struct wlen l; if (!parse_len(t, n, &a->lc, &l, 0) || l.kind != LK_VAL) return 0;
    int px = l.px + (int)((int64_t)a->lc.font_px * l.pct / 10000);
    if (px < 0) return 0;
    *out = px; return 1;
}

/* SOMA_993: las propiedades de una sola palabra. Un valor que no se conoce no cuenta y queda el de antes ("white-space: -o-pre-wrap" detras de
 * pre-wrap es lo que hace media web); antes devolvia la propiedad a su valor inicial */
static int k_en(const char *lista, const char *v, uint32_t n)             /* en que puesto (desde 0) de "a b c" esta la palabra; -1 = no esta */
{
    int k = 0; if (!n) return -1;
    for (const char *p = lista; *p; k++) { const char *q = p; while (*q && *q != ' ') q++; if ((uint32_t)(q - p) == n && wu_strnieq(p, v, n)) return k; p = *q ? q + 1 : q; }
    return -1;
}
#define TA_K "start left right center justify end -webkit-left -webkit-center -webkit-right"
static void ta_pon(struct wstyle *st, int k) { static const uint8_t T[] = { TA_LEFT, TA_LEFT, TA_RIGHT, TA_CENTER, TA_JUSTIFY, TA_RIGHT, TA_LEFT, TA_CENTER, TA_RIGHT }; if (k >= 0) { st->ta_kw = (uint8_t)k; st->text_align = T[k]; } }
static int valor_vale(int prop, const char *v, uint32_t vl)
{
    const char *l = 0;
    switch (prop) {
    case PR_POSITION: l = "static relative absolute fixed sticky -webkit-sticky"; break;
    case PR_FLOAT: l = "none left right inline-start inline-end"; break;
    case PR_CLEAR: l = "none left right both inline-start inline-end"; break;
    case PR_FLEX_DIRECTION: l = "row row-reverse column column-reverse"; break;
    case PR_FLEX_WRAP: l = "nowrap wrap wrap-reverse"; break;
    case PR_TEXT_ALIGN: l = TA_K; break;
    case PR_TEXT_TRANSFORM: l = "none uppercase lowercase capitalize full-width full-size-kana math-auto"; break;
    case PR_WHITE_SPACE: l = "normal nowrap pre pre-wrap pre-line break-spaces"; break;
    case PR_TEXT_WRAP: {                                                 /* SOMA_1000: una o dos palabras */
        const char *e = v + vl; int n = 0; while (v < e) { while (v < e && *v == ' ') v++; const char *q = v; while (q < e && *q != ' ') q++; if (q > v && (++n > 2 || k_en("wrap nowrap balance pretty stable auto inherit initial unset revert revert-layer", v, (uint32_t)(q - v)) < 0)) return 0; v = q; }
        return 1; }
    case PR_TEXT_WRAP_STYLE: l = "auto balance pretty stable"; break;
    case PR_TEXT_WRAP_MODE: l = "wrap nowrap"; break;
    case PR_WORD_BREAK: l = "normal break-all keep-all break-word auto-phrase"; break;
    case PR_OVERFLOW_WRAP: case PR_WORD_WRAP: l = "normal break-word anywhere"; break;
    case PR_OBJECT_FIT: l = "fill contain cover none scale-down"; break;
    case PR_VISIBILITY: l = "visible hidden collapse"; break;
    case PR_BOX_SIZING: l = "content-box border-box"; break;
    case PR_RESIZE: l = "none both vertical horizontal block inline"; break;
    default: return 1;
    }
    return k_en(l, v, vl) >= 0;
}
int (*wc_css_vale_h)(const char *prop, uint32_t pn, const char *v, uint32_t n);
int wc_valor_vale(const char *prop, const char *v, uint32_t n) { int p = prop_id(prop, wu_strlen(prop)); return !p || k_en("inherit initial unset revert revert-layer", v, n) >= 0 || valor_vale(p, v, n); }   /* SOMA_1003 */
/* SOMA_992: un numero (o un %) suelto, tambien con calc() y las demas funciones: en milesimas */
static int num_de(const struct actx *a, const char *v, uint32_t n, int32_t *o, int *pc)
{
    char b[300]; if (n >= sizeof b) return 0;
    memcpy(b, v, n); b[n] = 0; const char *p = b; struct lin l; memset(&l, 0, sizeof l);
    if (!calc_val(&p, b + n, &a->lc, &l, 0) || (!l.scalar && (!l.pct || l.px))) return 0;
    int64_t x = l.scalar ? l.sc : l.pct / 1000; if (pc) *pc = !l.scalar; else if (!l.scalar) return 0;
    *o = (int32_t)(x > 2000000000 ? 2000000000 : x < -2000000000 ? -2000000000 : x); return 1;
}
static void apply_lh(struct actx *a, struct wstyle *st, const char *t, uint32_t n)
{
    if (is_kw(t, n, "normal")) { st->lh_mode = 0; return; }
    char b[80]; if (n >= sizeof(b)) return; memcpy(b, t, n); b[n] = 0;
    const char *p = b; int32_t v;
    if (parse_num(&p, &v) && *p == 0) { st->lh_mode = 1; st->lh_val = (int16_t)(v > 32000 ? 32000 : v); return; }
    { struct wlen l; if (n < 64 && n > 5 && wu_strnieq(t, "calc(", 5)) { struct lin q; memset(&q, 0, sizeof q); const char *c = t + 5; if (calc_val(&c, t + n, &a->lc, &q, 0) && q.scalar) { st->lh_mode = 1; st->lh_val = (int16_t)(q.sc > 32000 ? 32000 : q.sc); return; } } (void)l; }
    struct wlen l; if (!parse_len(t, n, &a->lc, &l, 0) || l.kind != LK_VAL) return;
    st->lh_mode = 2; st->lh_val = (int16_t)(l.px + (int)((int64_t)st->font_px * l.pct / 10000));
}

/* SOMA_1112_SUBRAYADO: un trozo de text-decoration: estilo, grosor o color */
static void deco_copia(struct wstyle *st, const struct wstyle *par) { st->dec_st = par->dec_st; st->dec_hay = par->dec_hay; st->dec_g = par->dec_g; st->dec_off = par->dec_off; st->dec_c = par->dec_c; }
static void deco_trozo(struct actx *a, struct wstyle *st, const char *t, uint32_t n)
{
    static const char *const E[5] = { "solid", "double", "dotted", "dashed", "wavy" }; struct wlen l; int ok;
    for (int i = 0; i < 5; i++) if (is_kw(t, n, E[i])) { st->dec_st = (uint8_t)i; return; }
    if (is_kw(t, n, "auto") || is_kw(t, n, "from-font")) { st->dec_hay &= ~2; return; }
    if (is_kw(t, n, "currentcolor")) { st->dec_hay &= ~1; return; }
    uint32_t c = tok_color(t, n, st->color, &ok); if (ok) { st->dec_c = c; st->dec_hay |= 1; return; }
    if (parse_len(t, n, &a->lc, &l, 0) && l.kind == LK_VAL) { int g = l.px + (int)((int64_t)a->lc.font_px * l.pct / 10000); st->dec_g = (int16_t)(g > 200 ? 200 : g < 1 ? 1 : g); st->dec_hay |= 2; }
}
static void apply_font_shorthand(struct actx *a, struct wstyle *st, const char *v, uint32_t vl)
{
    const char *p = v, *e = v + vl, *ts; uint32_t tl; int got_size = 0;
    st->italic = 0; peso_pon(st, 400); st->fancho = 1000; st->fvar = 0; st->frasg = st->fr_num = st->fr_lig = st->fr_caps = st->fr_kern = 0; st->lh_mode = 0;
    while ((p = next_tok(p, e, &ts, &tl))) {
        if (is_kw(ts, tl, "italic") || is_kw(ts, tl, "oblique")) { st->italic = 1; continue; }
        if (is_kw(ts, tl, "normal") || is_kw(ts, tl, "small-caps")) continue;
        if (!got_size) { int w = !wu_isdigit(ts[0]) || (tl < 5 && wu_isdigit(ts[tl - 1])) ? peso_de(ts, tl, a->par->peso) : 0; if (w) { peso_pon(st, w); continue; } }
        if (!got_size) {
            const char *sl = ts; while (sl < ts + tl && *sl != '/') sl++;
            int px; if (font_size_of(a, ts, (uint32_t)(sl - ts), &px)) { fs_tipo(st, a->par, ts, (uint32_t)(sl - ts));
                st->font_px = (int16_t)(px < 1 ? 1 : (px > 400 ? 400 : px)); a->lc.font_px = st->font_px; got_size = 1;
                if (sl < ts + tl) apply_lh(a, st, sl + 1, (uint32_t)(ts + tl - sl - 1));
                continue;
            }
        } else {
            if (tl == 1 && *ts == '/') { const char *q = next_tok(p, e, &ts, &tl); if (q) { apply_lh(a, st, ts, tl); p = q; } continue; }
            set_family_c(a->c, st, ts, (uint32_t)(e - ts));
            break;
        }
    }
}

static void apply_flex(struct actx *a, struct wstyle *st, const char *v, uint32_t vl)
{
    const char *p = v, *e = v + vl, *ts; uint32_t tl; int idx = 0;
    if (is_kw(v, vl, "none")) { st->flex_grow = 0; st->flex_shrink = 0; st->flex_basis.kind = LK_AUTO; return; }
    if (is_kw(v, vl, "auto")) { st->flex_grow = 100; st->flex_shrink = 100; st->flex_basis.kind = LK_AUTO; return; }
    st->flex_grow = 100; st->flex_shrink = 100; st->flex_basis.kind = LK_VAL;      /* SOMA_1098_ENCAJE: "flex: 31%" crece: lo que no se dice en flex vale 1, no lo de por si */ st->flex_basis.px = 0; st->flex_basis.pct = 0;
    while ((p = next_tok(p, e, &ts, &tl))) {
        char b[24]; if (tl < sizeof b) { memcpy(b, ts, tl); b[tl] = 0; } else b[0] = 0;      /* SOMA_998: un calc() largo es la base */
        const char *q = b; int32_t nv;
        if (*b && parse_num(&q, &nv) && *q == 0 && idx < 2) { if (idx == 0) st->flex_grow = nv / 10; else st->flex_shrink = nv / 10; idx++; if (idx == 1 && 0) {} continue; }
        struct wlen l; if (parse_len(ts, tl, &a->lc, &l, 0)) { if (l.px < 0 && !l.pct) l.px = 0; st->flex_basis = l; }
    }
}

static int align_of(const char *t, uint32_t n)
{
    if (is_kw(t, n, "stretch") || is_kw(t, n, "normal")) return AI_STRETCH;
    if (is_kw(t, n, "flex-start") || is_kw(t, n, "start") || is_kw(t, n, "self-start") || is_kw(t, n, "left")) return AI_START;
    if (is_kw(t, n, "flex-end") || is_kw(t, n, "end") || is_kw(t, n, "self-end") || is_kw(t, n, "right")) return AI_END;
    if (is_kw(t, n, "center")) return AI_CENTER;
    if (is_kw(t, n, "baseline")) return AI_BASELINE;
    if (is_kw(t, n, "auto")) return AI_AUTO;
    if (is_kw(t, n, "space-between")) return 10 + JC_BETWEEN;
    if (is_kw(t, n, "space-around")) return 10 + JC_AROUND;
    if (is_kw(t, n, "space-evenly")) return 10 + JC_EVENLY;
    return -1;
}

static void pi_corta(struct actx *a, struct wstyle *st, const char *v, uint32_t vl, int todo);
static struct wgx *gx_of(struct actx *a, struct wstyle *st);
#include "web_transf.inc"   /* SOMA_963_TRANSFORMA */
int wc_numero(const char **p, int32_t *mil) { return parse_num(p, mil); }
int64_t wc_seno(int64_t g) { return q_sen(g); }
int64_t wc_atan2(int64_t y, int64_t x) { return q_atan2(y, x); }   /* 1/1000 de grado */
static void an_corta(struct actx *a, struct wstyle *st, const char *v, uint32_t vl, int an);   /* SOMA_964: web_mueve.inc */
static const char *lista_i(const char *l, int i, uint32_t *n);
#include "web_pintura.inc"   /* SOMA_965_PINTURA */
static int ef_pon(struct actx *a, struct wstyle *st, int prop, const char *v, uint32_t vl); static void ef_fija(struct actx *a, struct wstyle *st); static int bi_pon(struct actx *a, struct wstyle *st, int prop, const char *v, uint32_t vl); static void bi_fija(struct actx *a, struct wstyle *st);
#include "web_pistas.inc"   /* SOMA_967_MAQUETA */
#include "web_inicial.inc"  /* SOMA_1098_ENCAJE */
static struct wgx *gx_of(struct actx *a, struct wstyle *st)
{
    if (!st->gx) { st->gx = (struct wgx *)wa_alloc(&a->c->d->ar, sizeof(struct wgx)); if (st->gx) { memset(st->gx, 0, sizeof *st->gx); st->gx->auto_rows.kind = LK_AUTO; st->gx->rep_at = -1; } }
    return st->gx;
}
/* SOMA_347: nombre de linea de un elemento (0 col ini, 1 col fin, 2 fila ini, 3 fila fin); solo crea gx si hace falta */
static void set_gnm(struct actx *a, struct wstyle *st, int k, const char *name)
{
    if (!name && !st->gx) return;
    struct wgx *g = gx_of(a, st); if (g) g->nm[k] = name;
}
/* "a / b" de grid-column / grid-row: 2, span 2, 1 / 3, 1 / span 2, 1 / -1 */
static void grid_place(const char *v, uint32_t vl, int16_t *gs, int16_t *ge, int16_t *gsp, const char **ns, const char **ne, struct wa_arena *ar, const struct lctx *lc)
{
    const char *p = v, *e = v + vl, *ts; uint32_t tl; int part = 0, span_next = 0;
    *gs = *ge = *gsp = 0; if (ns) *ns = 0; if (ne) *ne = 0;
    while ((p = next_tok(p, e, &ts, &tl))) {
        if (tl == 1 && ts[0] == '/') { part = 1; span_next = 0; continue; }
        if (is_kw(ts, tl, "span")) { span_next = 1; continue; }
        if (is_kw(ts, tl, "auto")) continue;
        char b[16]; int num = wu_isdigit(ts[0]), hecho = 0; if (tl > 5 && ts[tl - 1] == ')' && wu_isalpha(ts[0])) { struct lin q; const char *c = ts; memset(&q, 0, sizeof q); if (lc && calc_val(&c, ts + tl, lc, &q, 0) && q.scalar) { int64_t z = (q.sc + (q.sc < 0 ? -500 : 500)) / 1000; b[wu_itoa((int)z, b)] = 0; hecho = 1; } }      /* SOMA_1008: span calc(20 / 2) */
        num = num || ((ts[0] == '-' || ts[0] == '+') && tl > 1 && wu_isdigit(ts[1])); if (hecho) num = 1; else { if (num && tl >= sizeof b) continue; if (num) { memcpy(b, ts, tl); b[tl] = 0; } }
        if (!num) {                                                          /* SOMA_347: linea con nombre (se resuelve al maquetar) */
            int van = part == 0 ? *gs : *ge;
            if (!span_next && ar && van && (part ? ne : ns)) {               /* SOMA_992: "3 col" o "col 3": numero y nombre */
                char t[120]; if (tl < 100) { uint32_t k = (uint32_t)wu_itoa(van, t); t[k++] = ' '; memcpy(t + k, ts, tl); if (part) { *ne = wa_strndup(ar, t, k + tl); *ge = 0; } else { *ns = wa_strndup(ar, t, k + tl); *gs = 0; } }
            } else if (!span_next && ar) { if (part == 0 && ns) *ns = wa_strndup(ar, ts, tl); else if (part == 1 && ne) *ne = wa_strndup(ar, ts, tl); }
            span_next = 0; continue;
        }
        int nv = wu_atoi(b); if (nv > 1000) nv = 1000; if (nv < -1000) nv = -1000;
        { const char **nn = part ? ne : ns; if (!span_next && nn && *nn && ar && wu_strlen(*nn) < 100) { char t[120]; uint32_t k = (uint32_t)wu_itoa(nv, t); t[k++] = ' '; k += wu_copy(t + k, *nn, 104); *nn = wa_strndup(ar, t, k); continue; } }
        if (span_next) { *gsp = (int16_t)(nv < 1 ? 1 : nv); span_next = 0; }
        else if (part == 0) *gs = (int16_t)nv; else *ge = (int16_t)nv;
    }
    /* SOMA_1122: un nombre a secas vale para el principio y para el final (CSS Grid, 8.4): "grid-column: title" ocupa de title-start a title-end; la portada de theguardian.com salia en tiras */
    if (!part && ns && ne && *ns && !*ne && !*gsp && !wu_isdigit(**ns) && !(**ns == '-' && wu_isdigit((*ns)[1]))) *ne = *ns;
}

/* SOMA_979: cual de las de un dibujo es, o -1 */
static int svp_de(int prop)
{
    static const struct { uint16_t p; uint8_t k; } T[] = { { PR_FILL, SVP_FILL }, { PR_STROKE, SVP_STROKE }, { PR_STROKE_WIDTH, SVP_STROKE_WIDTH }, { PR_FILL_OPACITY, SVP_FILL_OPACITY }, { PR_STROKE_OPACITY, SVP_STROKE_OPACITY },
        { PR_STROKE_LINECAP, SVP_LINECAP }, { PR_STROKE_LINEJOIN, SVP_LINEJOIN }, { PR_STROKE_MITERLIMIT, SVP_MITER }, { PR_STROKE_DASHARRAY, SVP_DASH }, { PR_STROKE_DASHOFFSET, SVP_DASHOFF }, { PR_FILL_RULE, SVP_FILL_RULE }, { PR_CLIP_RULE, SVP_CLIP_RULE },
        { PR_CLIP_PATH, SVP_CLIP_PATH }, { PR_MASK, SVP_MASK }, { PR_FILTER, SVP_FILTER }, { PR_TEXT_ANCHOR, SVP_ANCHOR }, { PR_DOMINANT_BASELINE, SVP_DBASE }, { PR_ALIGNMENT_BASELINE, SVP_ABASE }, { PR_STOP_COLOR, SVP_STOPC }, { PR_STOP_OPACITY, SVP_STOPO },
        { PR_PAINT_ORDER, SVP_PAINTO }, { PR_VECTOR_EFFECT, SVP_VEFF }, { PR_MARKER_START, SVP_MSTART }, { PR_MARKER_MID, SVP_MMID }, { PR_MARKER_END, SVP_MEND }, { PR_MARKER, SVP_MARK }, { PR_SVG_D, SVP_D }, { PR_SVG_R, SVP_R }, { PR_SVG_CX, SVP_CX }, { PR_SVG_CY, SVP_CY },
        { PR_SVG_X, SVP_X }, { PR_SVG_Y, SVP_Y }, { PR_SVG_RX, SVP_RX }, { PR_SVG_RY, SVP_RY }, { PR_TRANSFORM_BOX, SVP_TBOX }, { PR_POINTER_EVENTS, SVP_PTR } };
    if (prop < PR_FILL && prop != PR_CLIP_PATH && prop != PR_POINTER_EVENTS) return -1;
    for (unsigned i = 0; i < sizeof T / sizeof *T; i++) if (T[i].p == prop) return T[i].k;
    return -1;
}
static void svp_pon(struct actx *a, struct wstyle *st, int k, const char *v, uint32_t vl)
{
    if (is_kw(v, vl, "inherit") || is_kw(v, vl, "unset") || is_kw(v, vl, "initial") || is_kw(v, vl, "revert")) { st->svp_hay &= ~(1ull << k); return; }
    if (!st->svp) { st->svp = (struct wsvgp *)wa_zalloc(&a->c->d->ar, sizeof(struct wsvgp)); if (!st->svp) return; }
    st->svp->v[k] = css_guarda(a->c, v, vl); if (st->svp->v[k]) st->svp_hay |= 1ull << k;
}
/* SOMA_1122: calc(), min(), clamp()... que da un numero a secas, por su numero, en cualquier propiedad y dentro de cualquier funcion (rgb(calc(...)), scale(...)): la negrita de ikea.com es
 * font-weight: clamp(400, var(--x), 700). 0 = nada que cambiar */
static uint32_t calc_numeros(struct actx *a, int prop, const char *v, uint32_t vl, char *o, uint32_t cap)
{
    static const char FN[] = " calc min max clamp round mod rem abs sign sqrt pow hypot exp log sin cos tan atan2 "; uint32_t k = 0, i = 0; int hecho = 0; char q = 0;
    while (i < vl) {
        char c = v[i];
        if (q) { if (c == q) q = 0; } else if (c == '"' || c == '\'') q = c;
        else if (wu_isalpha(c) && (!i || !(wu_isalpha(v[i - 1]) || wu_isdigit(v[i - 1]) || v[i - 1] == '-' || v[i - 1] == '_'))) {
            uint32_t j = i; while (j < vl && (wu_isalpha(v[j]) || wu_isdigit(v[j]) || v[j] == '-')) j++;
            if (j < vl && v[j] == '(') {
                char n[10]; uint32_t l = j - i; if (l == 3 && wu_strnieq(v + i, "url", 3)) return 0;
                if (l <= 6) {
                    n[0] = ' '; for (uint32_t x = 0; x < l; x++) n[1 + x] = v[i + x]; n[1 + l] = ' '; n[2 + l] = 0;
                    if (wu_findi(FN, n)) {
                        struct lin r; memset(&r, 0, sizeof r); const char *p = v + i;
                        if (calc_val(&p, v + vl, &a->lc, &r, 0) && r.scalar && !r.ang && !r.cuad && p <= v + vl) {
                            int64_t t = r.sc; if (prop == PR_Z_INDEX || prop == PR_ORDER) t = cf_suelo(t + 500, 1000) * 1000;
                            t = t > 1000000000000LL ? 1000000000000LL : t < -1000000000000LL ? -1000000000000LL : t;
                            char d[32]; uint32_t m = 0, g = 0; uint64_t e; if (t < 0) { d[m++] = '-'; t = -t; } e = (uint64_t)t / 1000; char y[24]; do { y[g++] = (char)('0' + e % 10); e /= 10; } while (e); while (g) d[m++] = y[--g];
                            uint32_t f = (uint32_t)(t % 1000); if (f) { d[m++] = '.'; d[m++] = (char)('0' + f / 100); d[m++] = (char)('0' + f / 10 % 10); d[m++] = (char)('0' + f % 10); }
                            if (k + m >= cap) return 0;
                            memcpy(o + k, d, m); k += m; i = (uint32_t)(p - v); hecho = 1; continue;
                        }
                    }
                }
            }
            if (k + (j - i) >= cap) return 0;
            memcpy(o + k, v + i, j - i); k += j - i; i = j; continue;
        }
        if (k + 1 >= cap) return 0;
        o[k++] = c; i++;
    }
    o[k] = 0; return hecho ? k : 0;
}
/* SOMA_1124: una sombra mal escrita no vale nada. "0 1px 1px rgba(0,0,0,.05) 3px 5px rgba(0,0,0,.5)" (falta una coma) sacaba un borde negro (mapa.gob.es) */
static int sombra_vale(struct actx *a, const struct wstyle *st, const char *v, uint32_t vl, int texto)
{
    const char *p = v, *e = v + vl, *ts; uint32_t tl; int nl = 0, col = 0, ins = 0, sig = 0, algo = 0; if (is_kw(v, vl, "none")) return 1;
    for (;;) {
        p = next_tok(p, e, &ts, &tl);
        if (!p || (tl == 1 && *ts == ',')) { if (nl < 2 || nl > (texto ? 3 : 4) || col > 1 || ins > 1) return 0; if (!p) return algo; nl = col = ins = sig = 0; continue; }
        int ok, blur; struct wlen l; algo = 1;
        if (!texto && is_kw(ts, tl, "inset")) { ins++; sig = nl; continue; }
        (void)tok_color(ts, tl, st->color, &ok); if (ok) { col++; sig = nl; continue; }
        blur = nl == 2; if (!parse_len(ts, tl, &a->lc, &l, 0) || l.kind != LK_VAL || (blur && l.px < 0) || (nl && sig == nl)) return 0;
        nl++;
    }
}
static void apply_prop0(struct actx *a, struct wstyle *st, int prop, const char *v, uint32_t vl, const char *cname, uint32_t cnl);
static void es_fija(struct wstyle *st)      /* al acabar la cascada: lo que "stretch" deja para margenes, borde y relleno */
{
    for (int b = 0; b < 6; b++) {
        if (!(st->estira >> b & 1)) continue;
        int v = b & 1, i0 = v ? 0 : 1, i1 = v ? 2 : 3; struct wlen *l = b == 0 ? &st->width : b == 1 ? &st->height : b == 2 ? &st->min_w : b == 3 ? &st->min_h : b == 4 ? &st->max_w : &st->max_h; if (l->kind != LK_VAL) continue;
        int q = 0; for (int k = 0; k < 2; k++) { int i = k ? i1 : i0; if (st->margin[i].kind == LK_VAL && !st->margin[i].pct) q += st->margin[i].px; if (!st->box_sizing) { if (st->padding[i].kind == LK_VAL && !st->padding[i].pct) q += st->padding[i].px; q += st->border_w[i]; } }
        l->px = -q;
    }
}
static __attribute__((noinline)) int apply_calc(struct actx *a, struct wstyle *st, int prop, const char *v, uint32_t vl) { char b[600]; uint32_t n = calc_numeros(a, prop, v, vl, b, sizeof b); if (n) apply_prop0(a, st, prop, b, n, 0, 0); return n != 0; }
static void apply_prop(struct actx *a, struct wstyle *st, int prop, const char *v, uint32_t vl, const char *cname, uint32_t cnl)
{
    if (vl > 5 && vl < 500 && prop != PR_CUSTOM && prop != PR_CONTENT) for (uint32_t i = 3; i < vl; i++) if (v[i] == '(') { if (apply_calc(a, st, prop, v, vl)) return; break; }
    apply_prop0(a, st, prop, v, vl, cname, cnl);
}
static void apply_espacio(struct actx *a, const char *v, uint32_t vl, int32_t *o)      /* letter-spacing y word-spacing */
{
    char b[300]; struct lin q; memset(&q, 0, sizeof q); if (vl >= sizeof b) return;   /* SOMA_992: en 1/1024 px: -0.01em se nota */
        memcpy(b, v, vl); b[vl] = 0; const char *c = b; if (is_kw(v, vl, "normal")) *o = 0;
        else if (vl > 2 && vl < 24 && (wu_strieq(b + vl - 2, "em") || wu_strieq(b + vl - 2, "px")) && b[vl - 3] <= '9' && b[vl - 3] >= '0') {   /* -0.0125em: con todos sus decimales */
            const char *z = 0; f64 x = f64_parse(b, &z); if (z != b + vl - 2) return;
            x = f64_mul(x, f64_from_i64(wu_lower(b[vl - 2]) == 'e' ? 1024 * (int64_t)a->lc.font_px : WZ(1024) /* SOMA_1338: WZ(1) no crecia hasta el 200 % */)); int64_t m = f64_to_i64(f64_floor(f64_add(x, 0x3FE0000000000000ULL))); *o = (int32_t)(m > 1024000 ? 1024000 : m < -1024000 ? -1024000 : m); }
        else if (calc_val(&c, b + vl, &a->lc, &q, 0) && !(q.scalar && q.sc)) { int64_t m = (q.px + q.pct * a->lc.font_px / 100000) * 1024; m = (m + (m < 0 ? -500 : 500)) / 1000; *o = (int32_t)(m > 1024000 ? 1024000 : m < -1024000 ? -1024000 : m); }
}
/* SOMA_1319: color-scheme: normal es 0; con los dos, el que quiera el usuario (g_wc_oscuro) */
static int esquema_de(const char *v, uint32_t vl)
{
    int cl = 0, os = 0;
    for (uint32_t i = 0; i < vl; ) { while (i < vl && wu_isspace(v[i])) i++; const uint32_t s = i; while (i < vl && !wu_isspace(v[i])) i++; if (is_kw(v + s, i - s, "light")) cl = 1; else if (is_kw(v + s, i - s, "dark")) os = 1; }
    return os && (!cl || g_wc_oscuro) ? 2 : cl ? 1 : 0;
}
static void apply_prop0(struct actx *a, struct wstyle *st, int prop, const char *v, uint32_t vl, const char *cname, uint32_t cnl)
{
    while (vl && wu_isspace(v[0])) { v++; vl--; }
    while (vl && wu_isspace(v[vl - 1])) vl--;
    if (!vl && prop != PR_CUSTOM) return;
    if (st->en_svg) { int k = svp_de(prop); if (k >= 0) svp_pon(a, st, k, v, vl); }
    if (prop == PR_WIDTH || prop == PR_HEIGHT || prop == PR_MIN_WIDTH || prop == PR_MIN_HEIGHT || prop == PR_MAX_WIDTH || prop == PR_MAX_HEIGHT) {
        const uint8_t b = (uint8_t)(prop == PR_WIDTH ? 1 : prop == PR_HEIGHT ? 2 : prop == PR_MIN_WIDTH ? 4 : prop == PR_MIN_HEIGHT ? 8 : prop == PR_MAX_WIDTH ? 16 : 32); st->estira &= (uint8_t)~b;
        if (vl >= 7 && (is_kw(v, vl, "stretch") || is_kw(v, vl, "-webkit-fill-available"))) { st->estira |= b; v = "100%"; vl = 4; }      /* rumbo.es: la cabecera no llegaba al borde */
    }
    if (prop == PR_CONTENT) {                                            /* SOMA_1100_PAGINA: content: url(...), solo o con su texto detras de una barra */
        st->cont_u = 0; if (vl > 4 && wu_strnieq(v, "url(", 4)) {
            const char *p = v + 4, *e = v + vl; while (p < e && wu_isspace(*p)) p++;
            char q = 0; if (p < e && (*p == '"' || *p == '\'')) q = *p++;
            const char *s = p; while (p < e && (q ? *p != q : *p != ')' && !wu_isspace(*p))) { if (*p == '\\' && p + 1 < e) p++; p++; }
            const char *r = p; if (q && r < e) r++; while (r < e && (wu_isspace(*r) || *r == ')')) r++;
            if (p > s && (r >= e || *r == '/')) st->cont_u = css_unescape188(&a->c->d->ar, s, (uint32_t)(p - s));
        }
        struct wcss *cc = a->c; uint32_t n = vl < sizeof cc->pc - 1 ? vl : (uint32_t)sizeof cc->pc - 1; memcpy(cc->pc, v, n); cc->pc[n] = 0; cc->pc_len = (int)n; return; }   /* SOMA_188 */
    if (prop == PR_COUNTER_RESET || prop == PR_COUNTER_INCREMENT || prop == PR_COUNTER_SET) {
        struct wcss *cc = a->c; cc->usa_cnt = 1; char *dst = prop == PR_COUNTER_RESET ? cc->creset : prop == PR_COUNTER_SET ? cc->cset : cc->cinc;
        uint32_t n = vl < 159 ? vl : 159; memcpy(dst, v, n); dst[n] = 0; return;
    }
    const struct wstyle *par = a->par; c181_oscuro = st->esquema == 2;
    struct wlen l; const char *ts; uint32_t tl; int ok;
    int inherit = is_kw(v, vl, "inherit"); if (inherit) st->her_raro = 1;   /* SOMA_994 */
    int unset = is_kw(v, vl, "unset") || is_kw(v, vl, "revert") || is_kw(v, vl, "revert-layer");      /* SOMA_1340: revert, sin nada del navegador que poner, es unset */
    if (is_kw(v, vl, "initial") || unset || inherit) {
        /* soporte limitado: inherit/unset de las propiedades mas comunes */
        /* SOMA_347_NAVEGADOR_INHERIT: "unset" es inherit en las propiedades heredadas e initial en las demas (antes, inherit en
         * todas: width:unset copiaba el ancho del padre). Y "inherit" en mas propiedades: *,*::before,*::after{box-sizing:inherit}
         * (Bootstrap y muchos temas de WordPress) dejaba todo en content-box y las cajas con relleno salian mas grandes. */
        int unset_inh = unset && (prop == PR_COLOR || prop == PR_FONT_SIZE || prop == PR_FONT_WEIGHT || prop == PR_FONT_FAMILY ||
            prop == PR_FONT_STYLE || prop == PR_FONT_VARIATION_SETTINGS || prop == PR_FONT_STRETCH || (prop >= PR_FONT_FEATURE_SETTINGS && prop <= PR_FONT_VARIANT_CAPS) || prop == PR_FONT_OPTICAL_SIZING || prop == PR_FONT || prop == PR_TEXT_ALIGN || prop == PR_VISIBILITY || prop == PR_POINTER_EVENTS || prop == PR_LINE_HEIGHT ||
            (prop >= PR_LETTER_SPACING && prop <= PR_COLOR_SCHEME) || prop == PR_WHITE_SPACE || prop == PR_TEXT_WRAP || prop == PR_TEXT_WRAP_STYLE || prop == PR_WORD_BREAK || prop == PR_TEXT_TRANSFORM || prop == PR_LIST_STYLE ||
            prop == PR_LIST_STYLE_TYPE || prop == PR_LIST_STYLE_POSITION || prop == PR_CURSOR || prop == PR_TEXT_INDENT || prop == PR_BORDER_COLLAPSE || prop == PR_CAPTION_SIDE || prop == PR_EMPTY_CELLS ||
            prop == PR_FILL || prop == PR_STROKE || prop == PR_STROKE_WIDTH || prop == PR_CARET_COLOR || prop == PR_TEXT_UNDERLINE_OFFSET || se_hereda(prop));
        if (inherit || unset_inh) {
            switch (prop) {
            case PR_BOX_SIZING: st->box_sizing = par->box_sizing; return;
            case PR_FONT_FAMILY: st->mono = par->mono; st->serif = par->serif; st->wfam = par->wfam; st->ffam = par->ffam; return;
            case PR_FONT_STYLE: st->italic = par->italic; return;
            case PR_FONT_VARIATION_SETTINGS: st->fvar = par->fvar; return;
            case PR_FONT_STRETCH: st->fancho = par->fancho; return;
            case PR_FONT_FEATURE_SETTINGS: st->frasg = par->frasg; return;
            case PR_FONT_KERNING: st->fr_kern = par->fr_kern; return;
            case PR_FONT_VARIANT: st->fr_num = par->fr_num; st->fr_lig = par->fr_lig; st->fr_caps = par->fr_caps; return;
            case PR_FONT_VARIANT_NUMERIC: st->fr_num = par->fr_num; return;
            case PR_FONT_VARIANT_LIGATURES: st->fr_lig = par->fr_lig; return;
            case PR_FONT_VARIANT_CAPS: st->fr_caps = par->fr_caps; return;
            case PR_FONT_OPTICAL_SIZING: st->fopt = par->fopt; return;
            case PR_FONT: st->font_px = par->font_px; st->fs_zero = par->fs_zero; peso_pon(st, par->peso); st->fvar = par->fvar; st->fancho = par->fancho; st->italic = par->italic; st->mono = par->mono; st->serif = par->serif; st->wfam = par->wfam; st->ffam = par->ffam; st->lh_mode = par->lh_mode; st->lh_val = par->lh_val; return;
            case PR_TEXT_TRANSFORM: st->text_transform = par->text_transform; return;
            case PR_WHITE_SPACE: st->white_space = par->white_space; return;
            case PR_TEXT_WRAP: case PR_TEXT_WRAP_STYLE: st->reparto = par->reparto; return;
            case PR_LETTER_SPACING: st->letter_sp = par->letter_sp; return;
            case PR_WORD_SPACING: st->word_sp = par->word_sp; return; case PR_TEXT_ALIGN_LAST: st->ult_al = par->ult_al; return; case PR_TAB_SIZE: st->tab_n = par->tab_n; return;
            case PR_IMAGE_RENDERING: st->pixelado = par->pixelado; return; case PR_COLOR_SCHEME: st->esquema = par->esquema; return;
            case PR_WORD_BREAK: st->wb_css = par->wb_css; parte_pal(st); return; case PR_OVERFLOW_WRAP: case PR_WORD_WRAP: st->ow_css = par->ow_css; parte_pal(st); return;
            case PR_LIST_STYLE: case PR_LIST_STYLE_TYPE: case PR_LIST_STYLE_POSITION: st->list_style = par->list_style; st->list_inside = par->list_inside; return;
            case PR_CURSOR: st->pointer = par->pointer; return;
            case PR_TEXT_INDENT: st->text_indent = par->text_indent; return;
            case PR_BORDER_COLLAPSE: st->border_collapse = par->border_collapse; return;
            case PR_CAPTION_SIDE: st->titulo_abajo = par->titulo_abajo; return;
            case PR_EMPTY_CELLS: st->sin_vacias = par->sin_vacias; return;
            case PR_FILL: st->svg_fill = par->svg_fill; return;
            case PR_STROKE: st->svg_stroke = par->svg_stroke; return;
            case PR_STROKE_WIDTH: st->svg_sw = par->svg_sw; return;
            case PR_TEXT_DECORATION: st->text_decor = par->text_decor; deco_copia(st, par); return;
            case PR_TEXT_DECORATION_LINE: st->text_decor = par->text_decor; return;
            case PR_TEXT_DECORATION_COLOR: st->dec_c = par->dec_c; st->dec_hay = (uint8_t)((st->dec_hay & ~1) | (par->dec_hay & 1)); return;
            case PR_TEXT_DECORATION_STYLE: st->dec_st = par->dec_st; return;
            case PR_TEXT_DECORATION_THICKNESS: st->dec_g = par->dec_g; st->dec_hay = (uint8_t)((st->dec_hay & ~2) | (par->dec_hay & 2)); return;
            case PR_TEXT_UNDERLINE_OFFSET: st->dec_off = par->dec_off; st->dec_hay = (uint8_t)((st->dec_hay & ~4) | (par->dec_hay & 4)); return;
            case PR_CARET_COLOR: st->caret_c = par->caret_c; st->caret_hay = par->caret_hay; return;
            case PR_VERTICAL_ALIGN: st->va_px = par->va_px; st->vertical_align = par->vertical_align; return;
            case PR_BORDER_RADIUS: st->radius = par->radius; memcpy(st->rad, par->rad, sizeof st->rad); return;
            case PR_OPACITY: st->opacity = par->opacity; return;
            case PR_OVERFLOW: st->overflow_x = par->overflow_x; st->overflow_y = par->overflow_y; return;
            case PR_OVERFLOW_X: st->overflow_x = par->overflow_x; return;
            case PR_OVERFLOW_Y: st->overflow_y = par->overflow_y; return;
            case PR_POSITION: st->position = par->position; return;
            case PR_MIN_WIDTH: st->min_w = par->min_w; return;
            case PR_MAX_WIDTH: st->max_w = par->max_w; return;
            case PR_MIN_HEIGHT: st->min_h = par->min_h; return;
            case PR_MAX_HEIGHT: st->max_h = par->max_h; return;
            case PR_MARGIN: for (int i = 0; i < 4; i++) st->margin[i] = par->margin[i]; return;
            case PR_PADDING: for (int i = 0; i < 4; i++) st->padding[i] = par->padding[i]; return;
            case PR_Z_INDEX: st->z_index = par->z_index; st->z_hay = par->z_hay; return;
            case PR_OBJECT_FIT: st->obj_fit = par->obj_fit; return;
            case PR_COLOR: st->color = par->color; return;
            case PR_FONT_SIZE: st->font_px = par->font_px; st->fs_zero = par->fs_zero; return;
            case PR_FONT_WEIGHT: peso_pon(st, par->peso); return;
            case PR_TEXT_ALIGN: st->text_align = par->text_align; st->ta_kw = par->ta_kw; return;
            case PR_BACKGROUND_COLOR: st->bg_color = par->bg_color; return;
            case PR_VISIBILITY: st->visibility = par->visibility; return;
            case PR_POINTER_EVENTS: st->no_ptr = par->no_ptr; return;
            case PR_USER_SELECT: st->no_sel = par->no_sel; return;
            case PR_ACCENT_COLOR: st->acento = par->acento; return;
            case PR_LINE_HEIGHT: st->lh_mode = par->lh_mode; st->lh_val = par->lh_val; return;
            case PR_DISPLAY: st->display = par->display; return;
            case PR_WIDTH: st->width = par->width; return;
            case PR_HEIGHT: st->height = par->height; return;
            case PR_BORDER_COLOR: for (int i = 0; i < 4; i++) st->border_color[i] = par->border_color[i]; return;
            default: break;
            }
            if (her_copia(st, par, prop)) return;      /* SOMA_1098_ENCAJE */
        }
        if (prop == PR_BORDER_IMAGE) { memset(st->bi, 0, sizeof st->bi); return; }
        if (prop >= PR_BORDER_IMAGE_SOURCE && prop <= PR_BORDER_IMAGE_REPEAT) { st->bi[prop - PR_BORDER_IMAGE_SOURCE] = 0; return; }
        if (prop == PR_BOX_SIZING) { st->box_sizing = 0; return; }   /* SOMA_347: valores iniciales que faltaban */
        if (prop == PR_FONT_STYLE) { st->italic = 0; return; }
        if (prop == PR_FONT_WEIGHT) { peso_pon(st, 400); return; }
        if (prop == PR_FONT_FAMILY || prop == PR_FONT) {                  /* SOMA_1324 */
            st->mono = st->fmono = 0; st->wfam = 0; st->ffam = 0; st->serif = a->c ? a->c->remates : 0; if (prop == PR_FONT_FAMILY) return;
            st->font_px = (int)WZ(16); st->fs_zero = 0; st->fs_abs = 0; peso_pon(st, 400); st->italic = 0; st->fvar = 0; st->fancho = 1000; st->fr_num = st->fr_lig = st->fr_caps = 0; st->fr_kern = 0; st->frasg = 0; st->lh_mode = 0; a->lc.font_px = st->font_px; return; }
        if (prop == PR_FONT_VARIATION_SETTINGS) { st->fvar = 0; return; }
        if (prop == PR_FONT_STRETCH) { st->fancho = 1000; return; }
        if (prop == PR_FONT_FEATURE_SETTINGS) { st->frasg = 0; return; }
        if (prop == PR_FONT_KERNING) { st->fr_kern = 0; return; }
        if (prop >= PR_FONT_VARIANT && prop <= PR_FONT_VARIANT_CAPS) { v = "normal"; vl = 6; }
        if (prop == PR_FONT_OPTICAL_SIZING) { st->fopt = 0; return; }
        if (prop == PR_TEXT_TRANSFORM) { st->text_transform = 0; return; }
        if (prop == PR_WORD_SPACING) { st->word_sp = 0; return; }
        if (prop == PR_TEXT_ALIGN_LAST) { st->ult_al = 0; return; }
        if (prop == PR_TAB_SIZE) { st->tab_n = 8; return; }
        if (prop == PR_IMAGE_RENDERING) { st->pixelado = 0; return; }
        if (prop == PR_COLOR_SCHEME) { st->esquema = 0; return; }
        if (prop == PR_POSITION) { st->position = P_STATIC; return; }
        if (prop == PR_MAX_WIDTH) { st->max_w.kind = LK_NONE; return; }
        if (prop == PR_MAX_HEIGHT) { st->max_h.kind = LK_NONE; return; }
        if (prop == PR_MIN_WIDTH) { st->min_w.kind = LK_VAL; st->min_w.px = st->min_w.pct = 0; return; }
        if (prop == PR_MIN_HEIGHT) { st->min_h.kind = LK_VAL; st->min_h.px = st->min_h.pct = 0; return; }
        if (prop == PR_BORDER_RADIUS) { st->radius = 0; memset(st->rad, 0, sizeof st->rad); for (int i = 0; i < 8; i++) st->rad[i >> 2][i & 3].kind = LK_VAL; return; }
        if (prop == PR_BOX_SHADOW) { st->som = 0; st->shadow_color = st->ish_color = 0; for (int i = 0; i < 4; i++) st->xsh_c[i] = 0; return; }
        if (prop == PR_BACKGROUND_IMAGE) { st->bg_image = 0; st->has_grad = 0; st->fo[FO_IMG] = 0; return; }
        if (prop == PR_OUTLINE || prop == PR_OUTLINE_STYLE) { st->ol_s = 0; return; }
        if (prop == PR_TEXT_FILL) { st->tfill_hay = 0; return; }
        if (prop == PR_TEXT_DECORATION || prop == PR_TEXT_DECORATION_LINE) { st->text_decor = 0; if (prop == PR_TEXT_DECORATION) { st->dec_st = 0; st->dec_hay &= 4; } return; }
        if (prop == PR_TEXT_DECORATION_COLOR) { st->dec_hay &= ~1; return; }
        if (prop == PR_TEXT_DECORATION_STYLE) { st->dec_st = 0; return; }
        if (prop == PR_TEXT_DECORATION_THICKNESS) { st->dec_hay &= ~2; return; }
        if (prop == PR_TEXT_UNDERLINE_OFFSET) { st->dec_hay &= ~4; return; }
        if (prop == PR_CARET_COLOR) { st->caret_hay = 0; return; }
        if (prop == PR_FLOAT) { st->floating = FL_NONE; return; }
        if (prop == PR_OVERFLOW) { st->overflow_x = st->overflow_y = 0; return; }
        if (prop == PR_Z_INDEX) { st->z_index = 0; st->z_hay = 0; return; }
        if (aisla_bit(prop)) { st->aisla &= (uint16_t)~aisla_bit(prop); (void)ef_pon(a, st, prop, "none", 4); return; }
        if (prop == PR_TEXT_SHADOW) { st->tsom = 0; return; }
        if (prop == PR_BACKGROUND_COLOR || prop == PR_BACKGROUND) { st->bg_color = 0; if (prop == PR_BACKGROUND) { st->bg_image = 0; st->has_grad = 0; memset(st->fo, 0, sizeof st->fo); } return; }
        if (prop == PR_WIDTH) { st->width.kind = LK_AUTO; return; } if (prop == PR_HEIGHT) { st->height.kind = LK_AUTO; return; }
        if (prop == PR_DISPLAY) { st->display = D_INLINE; return; }
        if (prop == PR_COLOR) { st->color = 0xFF000000u; return; }
        if (prop == PR_OPACITY) { st->opacity = 255; return; }
        if (prop == PR_MARGIN) { for (int i = 0; i < 4; i++) { st->margin[i].kind = LK_VAL; st->margin[i].px = st->margin[i].pct = 0; } return; }
        if (prop == PR_PADDING) { for (int i = 0; i < 4; i++) { st->padding[i].kind = LK_VAL; st->padding[i].px = st->padding[i].pct = 0; } return; }
        if (prop == PR_BORDER) { for (int i = 0; i < 4; i++) { st->bw_e[i] = 3; st->border_w[i] = 0; st->border_style[i] = 0; } return; }
        v = ini_txt(prop); if (!v || inherit) return;                       /* SOMA_1098_ENCAJE: las demas, con su valor inicial escrito */
        vl = (uint32_t)wu_strlen(v); if (prop == PR_GRID_AREA) { st->garea = 0; st->gsp[0] = st->gsp[1] = 0; }
        if (prop == PR_GRID_COLUMN || prop == PR_GRID_COLUMN_START || prop == PR_GRID_COLUMN_END) { st->gsp[0] = 0; st->col_span = 1; } if (prop == PR_GRID_ROW || prop == PR_GRID_ROW_START || prop == PR_GRID_ROW_END) st->gsp[1] = 0;
    }
    if (!valor_vale(prop, v, vl)) return;
    switch (prop) {
    case PR_DISPLAY: {
        static const struct { const char *k; uint8_t d; } dk[] = { {"none", D_NONE}, {"block", D_BLOCK}, {"inline", D_INLINE}, {"inline-block", D_INLINE_BLOCK}, {"list-item", D_LIST_ITEM},
            {"flex", D_FLEX}, {"inline-flex", D_INLINE_FLEX}, {"-webkit-box", D_FLEX + 128}, {"-webkit-inline-box", D_INLINE_FLEX + 128}, {"grid", D_GRID}, {"inline-grid", D_INLINE_GRID}, {"table", D_TABLE}, {"inline-table", D_INLINE_TABLE},
            {"table-row", D_TABLE_ROW}, {"table-cell", D_TABLE_CELL}, {"table-row-group", D_TABLE_GROUP}, {"table-header-group", D_TABLE_GROUP}, {"table-footer-group", D_TABLE_GROUP},
            {"table-caption", D_TABLE_CAPTION}, {"table-column", D_NONE}, {"table-column-group", D_NONE}, {"contents", D_CONTENTS}, {"flow-root", D_BLOCK + 64}, {"ruby", D_INLINE} };
        for (unsigned i = 0; i < sizeof(dk) / sizeof(dk[0]); i++) if (is_kw(v, vl, dk[i].k)) { st->display = dk[i].d & 63; st->bfc = dk[i].d >> 6; return; }
        return; }
    case PR_POSITION: st->position = is_kw(v, vl, "relative") ? P_RELATIVE : is_kw(v, vl, "absolute") ? P_ABSOLUTE : is_kw(v, vl, "fixed") ? P_FIXED : is_kw(v, vl, "sticky") ? P_STICKY : P_STATIC; return;
    case PR_FLOAT: st->floating = is_kw(v, vl, "left") || is_kw(v, vl, "inline-start") ? FL_LEFT : is_kw(v, vl, "right") || is_kw(v, vl, "inline-end") ? FL_RIGHT : FL_NONE; return;
    case PR_CLEAR: st->clear = is_kw(v, vl, "left") ? 1 : is_kw(v, vl, "right") ? 2 : is_kw(v, vl, "both") ? 3 : 0; return;
    case PR_VISIBILITY: st->visibility = !is_kw(v, vl, "visible"); return;
    case PR_CLIP: case PR_CLIP_PATH: {
        if (prop == PR_CLIP_PATH) { (void)ef_pon(a, st, prop, v, vl); st->aisla &= (uint16_t)~AISLA_RECORTE; if (!is_kw(v, vl, "none")) st->aisla |= AISLA_RECORTE; }   /* SOMA_187A: solo el idioma "visualmente oculto" (rect(0,0,0,0), inset(50%)); el recorte general no se dibuja */
        int hide = 0;
        if (prop == PR_CLIP && vl > 5 && !memcmp(v, "rect(", 5)) {
            hide = 1; int num = 0, any = 0;
            for (uint32_t i = 5; i < vl && v[i] != ')'; i++) {
                char c = v[i];
                if (c >= '0' && c <= '9') { num = num * 10 + (c - '0'); any = 1; if (num > 1) hide = 0; }
                else if (c == ' ' || c == ',' || c == 'p' || c == 'x') { if (c == ' ' || c == ',') num = 0; }
                else hide = 0;
            }
            if (!any) hide = 0;
        } else if (prop == PR_CLIP_PATH) {
            static const char *const CP[] = { "inset(50%)", "inset(100%)", "circle(0", "inset(50% 50%", 0 };
            for (int k = 0; CP[k]; k++) { uint32_t cl = (uint32_t)wu_strlen(CP[k]); if (vl >= cl && !memcmp(v, CP[k], cl)) hide = 1; }
        }
        { uint8_t b = prop == PR_CLIP ? 1 : 2; st->tapado = (uint8_t)(hide ? st->tapado | b : st->tapado & ~b); }      /* SOMA_1119: "clip-path: none" despues lo vuelve a ensenar (archive.org) */
        return; }
    case PR_OVERFLOW: case PR_OVERFLOW_X: case PR_OVERFLOW_Y: {
        const char *p = next_tok(v, v + vl, &ts, &tl); if (!p) return;
        uint8_t o = (is_kw(ts, tl, "hidden") || is_kw(ts, tl, "clip")) ? 1 : (is_kw(ts, tl, "scroll") || is_kw(ts, tl, "auto")) ? 2 : 0;
        int cl = is_kw(ts, tl, "clip"); if (prop != PR_OVERFLOW_Y) st->ov_clip = (uint8_t)((st->ov_clip & 2) | cl); if (prop != PR_OVERFLOW_X) st->ov_clip = (uint8_t)((st->ov_clip & 1) | cl << 1);
        int sc = is_kw(ts, tl, "scroll"); if (prop != PR_OVERFLOW_Y) st->ov_scr = (uint8_t)((st->ov_scr & 2) | sc); if (prop != PR_OVERFLOW_X) st->ov_scr = (uint8_t)((st->ov_scr & 1) | sc << 1);
        if (prop != PR_OVERFLOW_Y) st->overflow_x = o;
        if (prop != PR_OVERFLOW_X) st->overflow_y = o;
        if (prop == PR_OVERFLOW && next_tok(p, v + vl, &ts, &tl)) st->overflow_y = (is_kw(ts, tl, "hidden") || is_kw(ts, tl, "clip")) ? 1 : (is_kw(ts, tl, "scroll") || is_kw(ts, tl, "auto")) ? 2 : 0;
        return; }
    case PR_TEXT_SHADOW: if (!sombra_vale(a, st, v, vl, 1)) return;
        /* fallthrough */
    case PR_MASK_SIZE: case PR_MASK_POSITION: case PR_MASK_REPEAT: case PR_MASK_ORIGIN: case PR_MASK_CLIP: case PR_MASK_COMPOSITE: (void)ef_pon(a, st, prop, v, vl); return;   /* SOMA_981 */
    case PR_ISOLATION: case PR_MIX_BLEND_MODE: case PR_WILL_CHANGE: case PR_CONTAIN: case PR_FILTER: case PR_BACKDROP_FILTER: case PR_PERSPECTIVE: case PR_MASK: case PR_MASK_IMAGE: {   /* SOMA_978 */
        (void)ef_pon(a, st, prop, v, vl); int b = aisla_bit(prop), si = !is_kw(v, vl, prop == PR_ISOLATION || prop == PR_WILL_CHANGE ? "auto" : prop == PR_MIX_BLEND_MODE ? "normal" : "none"); st->aisla &= (uint16_t)~b;
        if (prop == PR_WILL_CHANGE && si) {
            static const char *const T[] = { "transform", "translate", "rotate", "scale", "perspective", "filter", "backdrop-filter", 0 }, *const O[] = { "opacity", "isolation", "mix-blend-mode", "clip-path", "mask", "z-index", "position", 0 };
            for (const char *p = v; (p = next_tok(p, v + vl, &ts, &tl)) != 0;) { while (tl && ts[tl - 1] == ',') tl--; for (int i = 0; T[i]; i++) if (is_kw(ts, tl, T[i])) st->aisla |= AISLA_VAT; for (int i = 0; O[i]; i++) if (is_kw(ts, tl, O[i])) st->aisla |= AISLA_VA; }
        } else if (prop == PR_CONTAIN && si) { for (const char *p = v; (p = next_tok(p, v + vl, &ts, &tl)) != 0;) if (is_kw(ts, tl, "layout") || is_kw(ts, tl, "paint") || is_kw(ts, tl, "strict") || is_kw(ts, tl, "content")) st->aisla |= AISLA_CONT; }
        else if (si) st->aisla |= (uint16_t)b;
        return; }
    case PR_Z_INDEX: if (vl > 5 && v[vl - 1] == ')') { int32_t nv; if (num_de(a, v, vl, &nv, 0)) { st->z_hay = 1; st->z_index = nv / 1000; } return; }   /* SOMA_992: calc() */
        st->z_hay = !is_kw(v, vl, "auto"); if (!st->z_hay) st->z_index = 0; else { int neg = *v == '-'; int64_t z = 0; for (const char *q = v + (neg || *v == '+'); *q >= '0' && *q <= '9'; q++) if (z < 0x7FFFFFFF) z = z * 10 + (*q - '0'); if (z > 0x7FFFFFFF) z = 0x7FFFFFFF; st->z_index = (int32_t)(neg ? -z : z); } return;   /* SOMA_971: z-index:99999 no cabia en 16 bits y salia negativo */
    case PR_TOP: if (parse_len(v, vl, &a->lc, &l, 1)) st->top = l; return;
    case PR_RIGHT: if (parse_len(v, vl, &a->lc, &l, 1)) st->right = l; return;
    case PR_BOTTOM: if (parse_len(v, vl, &a->lc, &l, 1)) st->bottom = l; return;
    case PR_LEFT: if (parse_len(v, vl, &a->lc, &l, 1)) st->left = l; return;
    case PR_INSET: { struct wlen b4[4]; if (!apply_box4(a, b4, v, vl, 1)) return; st->top = b4[0]; st->right = b4[1]; st->bottom = b4[2]; st->left = b4[3]; return; }
    case PR_INSET_BLOCK_START: if (parse_len(v, vl, &a->lc, &l, 1)) st->top = l; return;
    case PR_INSET_INLINE: { struct wlen b4[4]; if (!apply_box4(a, b4, v, vl, 1)) return; st->left = b4[0]; st->right = b4[1]; return; }   /* SOMA_188 */
    case PR_INSET_BLOCK: { struct wlen b4[4]; if (!apply_box4(a, b4, v, vl, 1)) return; st->top = b4[0]; st->bottom = b4[1]; return; }
    case PR_WIDTH: st->w_hay = 1;
        if (!g_wl181_off && (is_kw(v, vl, "fit-content") || is_kw(v, vl, "max-content") || is_kw(v, vl, "-moz-fit-content") || (vl > 12 && wu_strnieq(v, "fit-content(", 12)))) { memset(&st->width, 0, sizeof st->width); st->width.kind = LK_FIT; st->width.px = is_kw(v, vl, "max-content"); return; }      /* SOMA_1008: px = 1: max-content */
        if (!g_wl181_off && is_kw(v, vl, "min-content")) { memset(&st->width, 0, sizeof st->width); st->width.kind = LK_MINC; return; }
        if (parse_len(v, vl, &a->lc, &l, 0) && !(l.kind == LK_VAL && l.px < 0 && l.pct <= 0)) st->width = l;
        return;
    case PR_HEIGHT:
        st->h_hay = 1;
        if (is_kw(v, vl, "fit-content") || is_kw(v, vl, "max-content") || is_kw(v, vl, "min-content")) { memset(&st->height, 0, sizeof st->height); st->height.kind = LK_FIT; return; }   /* SOMA_978 */
        if (parse_len(v, vl, &a->lc, &l, 0) && !(l.kind == LK_VAL && l.px < 0 && l.pct <= 0)) st->height = l;
        return;
    case PR_MIN_WIDTH: case PR_MIN_HEIGHT:
        if (prop == PR_MIN_WIDTH && ancho_clave(v, vl, &st->min_w)) { st->min_w_hay = 1; return; }
        if (!parse_len(v, vl, &a->lc, &l, 0)) return;
        if (prop == PR_MIN_WIDTH) { st->min_w_hay = l.kind != LK_AUTO; if (l.kind == LK_AUTO || l.kind == LK_NONE || l.kind == LK_FR) { memset(&l, 0, sizeof l); l.kind = LK_VAL; } st->min_w = l; }
        else { st->min_h_hay = l.kind != LK_AUTO; if (l.kind != LK_VAL) { memset(&l, 0, sizeof l); l.kind = LK_VAL; } st->min_h = l; }
        return;
    case PR_MAX_WIDTH: if (ancho_clave(v, vl, &st->max_w)) return; if (parse_len(v, vl, &a->lc, &l, 0)) { if (l.kind == LK_AUTO) l.kind = LK_NONE; st->max_w = l; } return;
    case PR_MAX_HEIGHT: if (parse_len(v, vl, &a->lc, &l, 0)) { if (l.kind == LK_AUTO) l.kind = LK_NONE; st->max_h = l; } return;
    case PR_MARGIN: apply_box4(a, st->margin, v, vl, 1); return;
    case PR_MARGIN_INLINE: { struct wlen b4[4]; if (!apply_box4(a, b4, v, vl, 1)) return; st->margin[3] = b4[0]; st->margin[1] = b4[1]; return; }   /* SOMA_188: inicio fin */
    case PR_MARGIN_BLOCK: { struct wlen b4[4]; if (!apply_box4(a, b4, v, vl, 1)) return; st->margin[0] = b4[0]; st->margin[2] = b4[1]; return; }
    case PR_MARGIN_TOP: case PR_MARGIN_RIGHT: case PR_MARGIN_BOTTOM: case PR_MARGIN_LEFT:
        if (parse_len(v, vl, &a->lc, &l, 1)) st->margin[prop - PR_MARGIN_TOP] = l;
        return;
    case PR_PADDING: apply_box4(a, st->padding, v, vl, 0); return;
    case PR_PADDING_INLINE: { struct wlen b4[4]; if (!apply_box4(a, b4, v, vl, 0)) return; st->padding[3] = b4[0]; st->padding[1] = b4[1]; return; }
    case PR_PADDING_BLOCK: { struct wlen b4[4]; if (!apply_box4(a, b4, v, vl, 0)) return; st->padding[0] = b4[0]; st->padding[2] = b4[1]; return; }
    case PR_PADDING_TOP: case PR_PADDING_RIGHT: case PR_PADDING_BOTTOM: case PR_PADDING_LEFT:
        if (parse_len(v, vl, &a->lc, &l, 1) && l.kind == LK_VAL && l.px >= 0) st->padding[prop - PR_PADDING_TOP] = l;
        return;
    case PR_BOX_SIZING: st->box_sizing = is_kw(v, vl, "border-box"); return;
    case PR_BORDER_IMAGE: case PR_BORDER_IMAGE_SOURCE: case PR_BORDER_IMAGE_SLICE: case PR_BORDER_IMAGE_WIDTH: case PR_BORDER_IMAGE_OUTSET: case PR_BORDER_IMAGE_REPEAT: (void)bi_pon(a, st, prop, v, vl); return;   /* SOMA_998 */
    case PR_BORDER: memset(st->bi, 0, sizeof st->bi); apply_border_one(a, st, 15, v, vl); return;
    case PR_BORDER_TOP: apply_border_one(a, st, 1, v, vl); return;
    case PR_BORDER_RIGHT: apply_border_one(a, st, 2, v, vl); return;
    case PR_BORDER_BOTTOM: apply_border_one(a, st, 4, v, vl); return;
    case PR_BORDER_LEFT: apply_border_one(a, st, 8, v, vl); return;
    case PR_BORDER_BLOCK: apply_border_one(a, st, 5, v, vl); return;      /* SOMA_1303: arriba y abajo; a los lados */
    case PR_BORDER_INLINE: apply_border_one(a, st, 10, v, vl); return;
    case PR_BORDER_BLOCK_WIDTH: case PR_BORDER_INLINE_WIDTH: case PR_BORDER_BLOCK_STYLE: case PR_BORDER_INLINE_STYLE: case PR_BORDER_BLOCK_COLOR: case PR_BORDER_INLINE_COLOR: {      /* uno para los dos, o cada uno el suyo */
        const char *p = v, *e = v + vl, *t2 = 0; uint32_t l2 = 0; if (!(p = next_tok(p, e, &ts, &tl))) return;
        if (!next_tok(p, e, &t2, &l2)) { t2 = ts; l2 = tl; }
        const int k = prop - PR_BORDER_BLOCK_WIDTH, b = k < 2 ? PR_BORDER_TOP_WIDTH : k < 4 ? PR_BORDER_TOP_STYLE : PR_BORDER_TOP_COLOR;
        apply_prop0(a, st, b + (k & 1 ? 3 : 0), ts, tl, 0, 0); apply_prop0(a, st, b + (k & 1 ? 1 : 2), t2, l2, 0, 0); return; }
    case PR_BORDER_WIDTH: case PR_BORDER_TOP_WIDTH: case PR_BORDER_RIGHT_WIDTH: case PR_BORDER_BOTTOM_WIDTH: case PR_BORDER_LEFT_WIDTH: {
        struct wlen b4[4]; int w[4]; int n = 0; const char *p = v, *e = v + vl;
        while (n < 4 && (p = next_tok(p, e, &ts, &tl))) { int px = (int)WZ(3); if (is_kw(ts, tl, "thin")) px = (int)WZ(1); else if (is_kw(ts, tl, "medium")) px = (int)WZ(3); else if (is_kw(ts, tl, "thick")) px = (int)WZ(5); else if (parse_len(ts, tl, &a->lc, &b4[0], 0) && b4[0].kind == LK_VAL) px = b4[0].px; w[n++] = px; }
        if (!n) return;
        int bw[4] = { w[0], n > 1 ? w[1] : w[0], n > 2 ? w[2] : w[0], n > 3 ? w[3] : (n > 1 ? w[1] : w[0]) };
        if (prop == PR_BORDER_WIDTH) { for (int i = 0; i < 4; i++) { st->bw_e[i] = (int16_t)bw[i]; if (st->border_style[i] && st->border_style[i] != BE_OCULTO) st->border_w[i] = (int16_t)bw[i]; } }   /* SOMA_989: el ancho dicho se guarda aunque el estilo llegue despues */
        else { int i = prop - PR_BORDER_TOP_WIDTH; st->bw_e[i] = (int16_t)bw[0]; if (st->border_style[i] && st->border_style[i] != BE_OCULTO) st->border_w[i] = (int16_t)bw[0]; }
        return; }
    case PR_BORDER_STYLE: case PR_BORDER_TOP_STYLE: case PR_BORDER_RIGHT_STYLE: case PR_BORDER_BOTTOM_STYLE: case PR_BORDER_LEFT_STYLE: {
        int s[4]; int n = 0; const char *p = v, *e = v + vl;
        while (n < 4 && (p = next_tok(p, e, &ts, &tl))) { int b = border_style_of(ts, tl); if (b < 0) return; s[n++] = b; }
        if (!n) return;
        int bs[4] = { s[0], n > 1 ? s[1] : s[0], n > 2 ? s[2] : s[0], n > 3 ? s[3] : (n > 1 ? s[1] : s[0]) };
        for (int i = 0; i < 4; i++) {
            if (prop != PR_BORDER_STYLE && i != prop - PR_BORDER_TOP_STYLE) continue;
            int sv = prop == PR_BORDER_STYLE ? bs[i] : bs[0];
            st->border_style[i] = (uint8_t)sv; st->border_w[i] = sv && sv != BE_OCULTO ? st->bw_e[i] : 0;
        }
        return; }
    case PR_BORDER_COLOR: case PR_BORDER_TOP_COLOR: case PR_BORDER_RIGHT_COLOR: case PR_BORDER_BOTTOM_COLOR: case PR_BORDER_LEFT_COLOR: {
        uint32_t c[4]; int n = 0; const char *p = v, *e = v + vl;
        while (n < 4 && (p = next_tok(p, e, &ts, &tl))) { c[n] = is_kw(ts, tl, "currentcolor") ? (ok = 1, 1u) : tok_color(ts, tl, st->color, &ok); if (!ok) return; n++; }
        if (!n) return;
        uint32_t bc[4] = { c[0], n > 1 ? c[1] : c[0], n > 2 ? c[2] : c[0], n > 3 ? c[3] : (n > 1 ? c[1] : c[0]) };
        for (int i = 0; i < 4; i++) { if (prop == PR_BORDER_COLOR) st->border_color[i] = bc[i]; else if (i == prop - PR_BORDER_TOP_COLOR) st->border_color[i] = bc[0]; }
        return; }
    case PR_BORDER_RADIUS: case PR_TOP_LEFT_RADIUS: case PR_TOP_RIGHT_RADIUS: case PR_BOTTOM_LEFT_RADIUS: case PR_BOTTOM_RIGHT_RADIUS: {
        ra_lee(a, st, prop == PR_BORDER_RADIUS ? -1 : prop == PR_TOP_LEFT_RADIUS ? 0 : prop == PR_TOP_RIGHT_RADIUS ? 1 : prop == PR_BOTTOM_RIGHT_RADIUS ? 2 : 3, v, vl);   /* SOMA_965 */
        return; }
    case PR_OPACITY: { int32_t nv; int pc; if (!num_de(a, v, vl, &nv, &pc)) return;
        if (pc) nv /= 100;
        nv = nv < 0 ? 0 : (nv > 1000 ? 1000 : nv); st->opacity = (uint8_t)(nv * 255 / 1000); return; }
    case PR_FLEX: apply_flex(a, st, v, vl); return;
    case PR_FLEX_GROW: { int32_t nv; if (num_de(a, v, vl, &nv, 0)) st->flex_grow = nv / 10; return; }
    case PR_FLEX_SHRINK: { int32_t nv; if (num_de(a, v, vl, &nv, 0)) st->flex_shrink = nv / 10; return; }
    case PR_FLEX_BASIS: if (parse_len(v, vl, &a->lc, &l, 0)) st->flex_basis = l; return;
    case PR_FLEX_DIRECTION: st->flex_dir = is_kw(v, vl, "row-reverse") ? 1 : is_kw(v, vl, "column") ? 2 : is_kw(v, vl, "column-reverse") ? 3 : 0; return;
    case PR_FLEX_WRAP: st->flex_wrap = is_kw(v, vl, "nowrap") ? 0 : is_kw(v, vl, "wrap-reverse") ? 2 : 1; return;
    case PR_FLEX_FLOW: { const char *p = v, *e = v + vl; while ((p = next_tok(p, e, &ts, &tl))) {
            if (is_kw(ts, tl, "row")) st->flex_dir = 0; else if (is_kw(ts, tl, "row-reverse")) st->flex_dir = 1; else if (is_kw(ts, tl, "column")) st->flex_dir = 2; else if (is_kw(ts, tl, "column-reverse")) st->flex_dir = 3;
            else if (is_kw(ts, tl, "nowrap")) st->flex_wrap = 0; else if (is_kw(ts, tl, "wrap")) st->flex_wrap = 1; else if (is_kw(ts, tl, "wrap-reverse")) st->flex_wrap = 2; } return; }
    case PR_JUSTIFY_CONTENT: { int al = align_of(v, vl); if (al < 0) return;
        if (is_kw(v, vl, "start") || is_kw(v, vl, "left")) al = 10 + JC_INI; else if (is_kw(v, vl, "end") || is_kw(v, vl, "right")) al = 10 + JC_FIN;
        st->jc_hay = !(al == AI_STRETCH || al == AI_BASELINE || al == AI_AUTO);
        st->justify = (uint8_t)(al >= 10 ? al - 10 : (al == AI_START ? JC_START : al == AI_END ? JC_END : al == AI_CENTER ? JC_CENTER : JC_START)); return; }
    case PR_ALIGN_ITEMS: { int al = align_of(v, vl); if (al >= 0 && al < 10) st->align_items = (uint8_t)al; return; }
    /* SOMA_964_ANIMACIONES: las listas se guardan tal cual, una por parte; las lee web_mueve.inc */
    case PR_TRANSITION: case PR_ANIMATION: if (!g_wl181_off) an_corta(a, st, v, vl, prop == PR_ANIMATION); return;
    case PR_TRANSITION_PROPERTY: st->tr[0] = css_guarda(a->c, v, vl); return;
    case PR_TRANSITION_DURATION: st->tr[1] = css_guarda(a->c, v, vl); return;
    case PR_TRANSITION_TIMING: st->tr[2] = css_guarda(a->c, v, vl); return;
    case PR_TRANSITION_DELAY: st->tr[3] = css_guarda(a->c, v, vl); return;
    case PR_ANIMATION_NAME: st->an[0] = is_kw(v, vl, "none") ? 0 : css_guarda(a->c, v, vl); return;
    case PR_ANIMATION_DURATION: st->an[1] = css_guarda(a->c, v, vl); return;
    case PR_ANIMATION_TIMING: st->an[2] = css_guarda(a->c, v, vl); return;
    case PR_ANIMATION_DELAY: st->an[3] = css_guarda(a->c, v, vl); return;
    case PR_ANIMATION_ITER: st->an[4] = css_guarda(a->c, v, vl); return;
    case PR_ANIMATION_DIRECTION: st->an[5] = css_guarda(a->c, v, vl); return;
    case PR_ANIMATION_FILL: st->an[6] = css_guarda(a->c, v, vl); return;
    case PR_ANIMATION_PLAY: st->an[7] = css_guarda(a->c, v, vl); return;
    case PR_GRID_AUTO_FLOW: st->grid_flow = (uint8_t)((findn(v, vl, "column") ? 1 : 0) | (findn(v, vl, "dense") ? 2 : 0)); return;   /* SOMA_188 */
    case PR_PLACE_CONTENT: {   /* SOMA_188: <align-content> [<justify-content>] */
        const char *sp = v; while (sp < v + vl && !wu_isspace(*sp)) sp++;
        uint32_t l1 = (uint32_t)(sp - v); const char *v2 = sp; while (v2 < v + vl && wu_isspace(*v2)) v2++; uint32_t l2 = (uint32_t)(v + vl - v2); if (!l2) { v2 = v; l2 = l1; }
        apply_prop(a, st, PR_ALIGN_CONTENT, v, l1, 0, 0); apply_prop(a, st, PR_JUSTIFY_CONTENT, v2, l2, 0, 0);
        return; }
    case PR_PLACE_ITEMS: { const char *p = next_tok(v, v + vl, &ts, &tl); if (!p) return; int al = align_of(ts, tl), j = al; if (al >= 0 && al < 10) st->align_items = (uint8_t)al; if (next_tok(p, v + vl, &ts, &tl)) j = align_of(ts, tl); st->justify_items = j == AI_START ? 1 : j == AI_END ? 2 : j == AI_CENTER ? 3 : 0; return; }
    case PR_ALIGN_SELF: { int al = align_of(v, vl); if (al >= 0 && al < 10) st->align_self = (uint8_t)al; return; }
    case PR_ALIGN_CONTENT: { int al = align_of(v, vl); if (al < 0) return; st->ac_hay = !(al == AI_STRETCH || al == AI_BASELINE || al == AI_AUTO); st->align_content = (uint8_t)(al >= 10 ? al - 10 : al == AI_END ? JC_END : al == AI_CENTER ? JC_CENTER : JC_START); return; }
    case PR_ORDER: { int32_t nv; if (num_de(a, v, vl, &nv, 0)) st->order = (int16_t)(nv / 1000); return; }
    case PR_GAP: case PR_GRID_GAP: { const char *p = next_tok(v, v + vl, &ts, &tl); if (!p) return;
        if (is_kw(ts, tl, "normal")) { memset(&st->gap_r, 0, sizeof l); st->gap_r.kind = LK_VAL; st->gap_c = st->gap_r; st->gap_hay = 0; return; }
        if (!parse_len(ts, tl, &a->lc, &l, 0)) return;
        st->gap_r = l; st->gap_c = l; st->gap_hay = 3;      /* SOMA_1098_ENCAJE: gap: 0 en un subgrid no es lo mismo que no poner nada */
        if (next_tok(p, v + vl, &ts, &tl) && parse_len(ts, tl, &a->lc, &l, 0)) st->gap_c = l;
        return; }
    case PR_ROW_GAP: if (is_kw(v, vl, "normal")) { memset(&st->gap_r, 0, sizeof l); st->gap_r.kind = LK_VAL; st->gap_hay &= (uint8_t)~1; } else if (parse_len(v, vl, &a->lc, &l, 0)) { st->gap_r = l; st->gap_hay |= 1; } return;
    case PR_COLUMN_GAP: if (is_kw(v, vl, "normal")) { memset(&st->gap_c, 0, sizeof l); st->gap_c.kind = LK_VAL; st->gap_hay &= (uint8_t)~2; } else if (parse_len(v, vl, &a->lc, &l, 0)) { st->gap_c = l; st->gap_hay |= 2; } return;
    case PR_GRID_TEMPLATE_COLUMNS: st->gts[0] = is_kw(v, vl, "none") ? 0 : css_guarda(a->c, v, vl); return;   /* SOMA_967: ver pi_fija */
    case PR_GRID_TEMPLATE_ROWS: st->gts[1] = is_kw(v, vl, "none") ? 0 : css_guarda(a->c, v, vl); return;
    case PR_GRID_AUTO_COLUMNS: st->gts[2] = is_kw(v, vl, "auto") ? 0 : css_guarda(a->c, v, vl); return;
    case PR_GRID_AUTO_ROWS: st->gts[3] = is_kw(v, vl, "auto") ? 0 : css_guarda(a->c, v, vl); return;
    case PR_GRID_TEMPLATE: case PR_GRID: pi_corta(a, st, v, vl, prop == PR_GRID); return;
    /* SOMA_347_NAVEGADOR_GRID: las lineas con nombre se guardan en gx->nm[] y se resuelven al maquetar */
    case PR_GRID_COLUMN: { const char *q = findn(v, vl, "span"); if (q) { st->col_span = (int16_t)wu_atoi(q + 4); } else st->col_span = 1; const char *n0, *n1; grid_place(v, vl, &st->gs[0], &st->ge[0], &st->gsp[0], &n0, &n1, &a->c->d->ar, &a->lc); set_gnm(a, st, 0, n0); set_gnm(a, st, 1, n1); if (st->gsp[0] > 0) st->col_span = st->gsp[0]; return; }
    case PR_GRID_ROW: { const char *n0, *n1; grid_place(v, vl, &st->gs[1], &st->ge[1], &st->gsp[1], &n0, &n1, &a->c->d->ar, &a->lc); set_gnm(a, st, 2, n0); set_gnm(a, st, 3, n1); return; }
    case PR_GRID_COLUMN_START: { int16_t e2, sp; const char *n0; grid_place(v, vl, &st->gs[0], &e2, &sp, &n0, 0, &a->c->d->ar, &a->lc); set_gnm(a, st, 0, n0); if (sp) st->gsp[0] = sp; return; }
    case PR_GRID_COLUMN_END: { int16_t s2, sp; const char *n0; grid_place(v, vl, &s2, &st->ge[0], &sp, &n0, 0, &a->c->d->ar, &a->lc); set_gnm(a, st, 1, n0); if (!st->ge[0] && s2) st->ge[0] = s2; if (sp) st->gsp[0] = sp; return; }
    case PR_GRID_ROW_START: { int16_t e2, sp; const char *n0; grid_place(v, vl, &st->gs[1], &e2, &sp, &n0, 0, &a->c->d->ar, &a->lc); set_gnm(a, st, 2, n0); if (sp) st->gsp[1] = sp; return; }
    case PR_GRID_ROW_END: { int16_t s2, sp; const char *n0; grid_place(v, vl, &s2, &st->ge[1], &sp, &n0, 0, &a->c->d->ar, &a->lc); set_gnm(a, st, 3, n0); if (!st->ge[1] && s2) st->ge[1] = s2; if (sp) st->gsp[1] = sp; return; }
    case PR_GRID_AREA: {
        /* SOMA_1008: fila / columna / fila final / columna final, cada una con todo lo que admite grid-row (span 2, nombres, calc()) */
        const char *p = v, *e = v + vl, *q[4] = { 0, 0, 0, 0 }; uint32_t n[4] = { 0, 0, 0, 0 }; int k = 0, d = 0; q[0] = v;
        for (; p < e; p++) { if (*p == '(') d++; else if (*p == ')') d--; else if (*p == '/' && !d && k < 3) { n[k] = (uint32_t)(p - q[k]); q[++k] = p + 1; } }
        n[k] = (uint32_t)(e - q[k]);
        if (!k) { const char *s1; uint32_t l1; if (next_tok(v, e, &s1, &l1) && !wu_isdigit(s1[0]) && s1[0] != '-' && !is_kw(s1, l1, "auto") && !is_kw(s1, l1, "span")) { st->garea = wa_strndup(&a->c->d->ar, s1, l1); return; } }
        for (int i = 0; i < 2; i++) {                                    /* 0: filas (partes 0 y 2), 1: columnas (1 y 3) */
            char t[200]; uint32_t m = 0; const char *n0 = 0, *n1 = 0; int j = 1 - i;
            if (q[i] && n[i] < 90) { memcpy(t, q[i], n[i]); m = n[i]; } else { memcpy(t, "auto", 4); m = 4; }
            if (q[i + 2] && n[i + 2] < 90) { t[m++] = '/'; memcpy(t + m, q[i + 2], n[i + 2]); m += n[i + 2]; }
            grid_place(t, m, &st->gs[j], &st->ge[j], &st->gsp[j], &n0, &n1, &a->c->d->ar, &a->lc); set_gnm(a, st, j ? 2 : 0, n0); set_gnm(a, st, j ? 3 : 1, n1);
        }
        st->col_span = st->gsp[0] > 0 ? st->gsp[0] : 1; return; }
    case PR_GRID_TEMPLATE_AREAS: { struct wgx *g = gx_of(a, st); if (g) g->areas = is_kw(v, vl, "none") ? 0 : wa_strndup(&a->c->d->ar, v, vl); return; }
    case PR_JUSTIFY_ITEMS: case PR_JUSTIFY_SELF: case PR_PLACE_SELF: {
        const char *p = next_tok(v, v + vl, &ts, &tl); if (!p) return;
        if (prop != PR_PLACE_SELF && (is_kw(ts, tl, "legacy") || is_kw(ts, tl, "safe") || is_kw(ts, tl, "unsafe")) && !next_tok(p, v + vl, &ts, &tl)) return;
        int al = align_of(ts, tl), j = al; if (prop == PR_PLACE_SELF) { if (al >= 0 && al < 10) st->align_self = (uint8_t)al; if (next_tok(p, v + vl, &ts, &tl)) j = align_of(ts, tl); }
        uint8_t m = j == AI_START ? 1 : j == AI_END ? 2 : j == AI_CENTER ? 3 : j == AI_AUTO ? 0 : 0;
        if (prop == PR_JUSTIFY_ITEMS) st->justify_items = m; else st->justify_self = m;
        return; }
    case PR_COLOR: { uint32_t c = tok_color(v, vl, par->color, &ok); if (ok) st->color = c; return; }
    case PR_FONT_SIZE: { int px; if (font_size_of(a, v, vl, &px)) { fs_tipo(st, a->par, v, vl); st->font_px = (int16_t)(px < 1 ? 1 : (px > 400 ? 400 : px)); st->fs_zero = (uint8_t)(px < 1 && !g_wl181_off); a->lc.font_px = st->font_px; } return; }
    case PR_FONT_WEIGHT: { int w = peso_de(v, vl, a->par->peso); if (w) peso_pon(st, w); return; }
    case PR_FONT_OPTICAL_SIZING: st->fopt = is_kw(v, vl, "none"); return;
    case PR_FONT_STRETCH: { static const char *const K[] = { "ultra-condensed", "extra-condensed", "condensed", "semi-condensed", "normal", "semi-expanded", "expanded", "extra-expanded", "ultra-expanded" }; static const int16_t V[] = { 500, 625, 750, 875, 1000, 1125, 1250, 1500, 2000 };
        for (int i = 0; i < 9; i++) if (is_kw(v, vl, K[i])) { st->fancho = V[i]; return; }
        char b[24]; if (vl >= sizeof b || vl < 2 || v[vl - 1] != '%') return;
        memcpy(b, v, vl); b[vl] = 0; const char *p = b; int32_t x; if (parse_num(&p, &x) && x >= 0 && x <= 320000) st->fancho = (int16_t)(x / 10); return; }
    case PR_TEXT_WRAP: case PR_TEXT_WRAP_STYLE: case PR_TEXT_WRAP_MODE: {   /* SOMA_1000_REPARTO */
        const char *p = v; int re = 0, m = -1; while ((p = next_tok(p, v + vl, &ts, &tl))) { if (is_kw(ts, tl, "balance")) re = 1; else if (is_kw(ts, tl, "pretty")) re = 2; else if (is_kw(ts, tl, "stable")) re = 3; else if (is_kw(ts, tl, "nowrap")) m = 0; else if (is_kw(ts, tl, "wrap")) m = 1; else if (!is_kw(ts, tl, "auto")) return; }
        if (prop != PR_TEXT_WRAP_MODE) st->reparto = (uint8_t)re;
        if (prop == PR_TEXT_WRAP && m < 0) m = 1;
        if (m == 0) st->white_space = st->white_space == WS_PRE_WRAP ? WS_PRE : st->white_space == WS_NORMAL ? WS_NOWRAP : st->white_space; else if (m == 1) st->white_space = st->white_space == WS_PRE ? WS_PRE_WRAP : st->white_space == WS_NOWRAP ? WS_NORMAL : st->white_space;
        return; }
    case PR_FONT_KERNING: st->fr_kern = is_kw(v, vl, "none"); return;
    case PR_FONT_VARIANT: case PR_FONT_VARIANT_NUMERIC: case PR_FONT_VARIANT_LIGATURES: case PR_FONT_VARIANT_CAPS: {      /* SOMA_996: cada palabra, un bit */
        static const struct { const char *k; uint8_t q, b; } K[] = { { "lining-nums", 0, 1 }, { "oldstyle-nums", 0, 2 }, { "proportional-nums", 0, 4 }, { "tabular-nums", 0, 8 }, { "diagonal-fractions", 0, 16 }, { "stacked-fractions", 0, 32 }, { "ordinal", 0, 64 }, { "slashed-zero", 0, 128 },
            { "no-common-ligatures", 1, 1 }, { "discretionary-ligatures", 1, 2 }, { "historical-ligatures", 1, 4 }, { "no-contextual", 1, 8 }, { "common-ligatures", 1, 0 }, { "contextual", 1, 0 }, { "none", 1, 9 },
            { "small-caps", 2, 1 }, { "all-small-caps", 2, 3 }, { "petite-caps", 2, 4 }, { "all-petite-caps", 2, 12 }, { "unicase", 2, 16 }, { "titling-caps", 2, 32 } };
        uint8_t x[3] = { 0, 0, 0 }; const char *p = v, *t; uint32_t l;
        while ((p = next_tok(p, v + vl, &t, &l))) { if (is_kw(t, l, "normal")) continue; unsigned i = 0; while (i < sizeof K / sizeof *K && !is_kw(t, l, K[i].k)) i++; if (i == sizeof K / sizeof *K) return; x[K[i].q] |= K[i].b; }
        if (prop != PR_FONT_VARIANT_LIGATURES && prop != PR_FONT_VARIANT_CAPS) st->fr_num = x[0];
        if (prop != PR_FONT_VARIANT_NUMERIC && prop != PR_FONT_VARIANT_CAPS) st->fr_lig = x[1];
        if (prop != PR_FONT_VARIANT_NUMERIC && prop != PR_FONT_VARIANT_LIGATURES) st->fr_caps = x[2];
        return; }
    case PR_FONT_FEATURE_SETTINGS:
    case PR_FONT_VARIATION_SETTINGS: {
        uint8_t *fv = prop == PR_FONT_FEATURE_SETTINGS ? &st->frasg : &st->fvar;
        if (is_kw(v, vl, "normal")) { *fv = 0; return; }
        if (*v != '"' && *v != '\'') return;
        for (const char *q = v, *e = v + vl; q < e;) {                   /* SOMA_997: "opsz" auto no vale, y entonces no cuenta nada */
            while (q < e && (wu_isspace(*q) || *q == ',')) q++;
            if (q >= e) break;
            if (e - q < 6 || (*q != '"' && *q != '\'') || q[5] != *q) return;
            q += 6; while (q < e && wu_isspace(*q)) q++;
            if (prop == PR_FONT_VARIATION_SETTINGS) { if (q >= e || !(wu_isdigit(*q) || *q == '-' || *q == '+' || *q == '.')) return; }
            else if (q < e && *q != ',' && !wu_isdigit(*q) && !(e - q >= 2 && q[0] == 'o' && (q[1] == 'n' || q[1] == 'f'))) return;
            while (q < e && *q != ',') q++;
        }
        struct wcss *c = a->c; for (int i = 0; i < c->nfvar; i++) if (wu_strlen(c->fvars[i]) == vl && !memcmp(c->fvars[i], v, vl)) { *fv = (uint8_t)(i + 1); return; }
        const char *t; if (c->nfvar < 64 && vl < 300 && (t = wa_strndup(&c->d->ar, v, vl))) { c->fvars[c->nfvar++] = t; *fv = (uint8_t)c->nfvar; }
        return; }
    case PR_FONT_STYLE: st->italic = is_kw(v, vl, "italic") || is_kw(v, vl, "oblique"); return;
    case PR_FONT_FAMILY: set_family_c(a->c, st, v, vl); return;
    case PR_FONT: apply_font_shorthand(a, st, v, vl); return;
    case PR_LINE_HEIGHT: apply_lh(a, st, v, vl); return;
    case PR_TEXT_ALIGN: ta_pon(st, k_en(TA_K, v, vl)); return;                 /* SOMA_993 */
    case PR_TEXT_DECORATION: case PR_TEXT_DECORATION_LINE: {
        uint8_t d = 0; const char *p = v, *e = v + vl; if (prop == PR_TEXT_DECORATION) { st->dec_st = 0; st->dec_hay &= 4; }
        while ((p = next_tok(p, e, &ts, &tl))) { if (is_kw(ts, tl, "underline")) d |= 1; else if (is_kw(ts, tl, "line-through")) d |= 2; else if (is_kw(ts, tl, "overline")) d |= 4; else if (prop == PR_TEXT_DECORATION && !is_kw(ts, tl, "none")) deco_trozo(a, st, ts, tl); }
        st->text_decor = d; return; }
    case PR_TEXT_DECORATION_COLOR: case PR_TEXT_DECORATION_STYLE: case PR_TEXT_DECORATION_THICKNESS: deco_trozo(a, st, v, vl); return;      /* SOMA_1112_SUBRAYADO */
    case PR_TEXT_UNDERLINE_OFFSET: if (is_kw(v, vl, "auto")) st->dec_hay &= ~4; else if (parse_len(v, vl, &a->lc, &l, 0) && l.kind == LK_VAL) { int x = l.px + (int)((int64_t)a->lc.font_px * l.pct / 10000); st->dec_off = (int16_t)(x > 200 ? 200 : x < -200 ? -200 : x); st->dec_hay |= 4; } return;
    case PR_CARET_COLOR: { if (is_kw(v, vl, "auto") || is_kw(v, vl, "currentcolor")) { st->caret_hay = 0; return; } uint32_t c = tok_color(v, vl, st->color, &ok); if (ok) { st->caret_c = c; st->caret_hay = 1; } return; }
    case PR_TEXT_TRANSFORM: st->text_transform = is_kw(v, vl, "uppercase") ? 1 : is_kw(v, vl, "lowercase") ? 2 : is_kw(v, vl, "capitalize") ? 3 : 0; return;
    case PR_TEXT_INDENT: if (parse_len(v, vl, &a->lc, &l, 0)) st->text_indent = l; return;
    case PR_LETTER_SPACING: apply_espacio(a, v, vl, &st->letter_sp); return;
    case PR_WORD_SPACING: apply_espacio(a, v, vl, &st->word_sp); return;
    case PR_TEXT_ALIGN_LAST: { const int k = is_kw(v, vl, "auto") ? 0 : is_kw(v, vl, "start") || is_kw(v, vl, "left") ? 1 + TA_LEFT : is_kw(v, vl, "end") || is_kw(v, vl, "right") ? 1 + TA_RIGHT : is_kw(v, vl, "center") ? 1 + TA_CENTER : is_kw(v, vl, "justify") ? 1 + TA_JUSTIFY : -1; if (k >= 0) st->ult_al = (uint8_t)k; return; }
    case PR_TAB_SIZE: if (vl < 6 && wu_isdigit(*v) && wu_isdigit(v[vl - 1])) { const int k = wu_atoi(v); st->tab_n = (uint8_t)(k > 64 ? 64 : k); } return;
    case PR_IMAGE_RENDERING: st->pixelado = is_kw(v, vl, "pixelated") || is_kw(v, vl, "crisp-edges"); return;
    case PR_COLOR_SCHEME: st->esquema = (uint8_t)esquema_de(v, vl); return;
    case PR_WHITE_SPACE: st->white_space = is_kw(v, vl, "nowrap") ? WS_NOWRAP : is_kw(v, vl, "pre") ? WS_PRE : is_kw(v, vl, "pre-wrap") || is_kw(v, vl, "break-spaces") ? WS_PRE_WRAP : is_kw(v, vl, "pre-line") ? WS_PRE_LINE : WS_NORMAL; return;
    case PR_VERTICAL_ALIGN: if (vl && (wu_isdigit(*v) || *v == '-' || *v == '.' || *v == '+' || wu_startsi(v, "calc(")) && parse_len(v, vl, &a->lc, &l, 1) && l.kind == LK_VAL) { int px = l.px + (l.pct ? (int)((int64_t)wc_line_px(st) * l.pct / 10000) : 0); st->va_px = (int16_t)px; st->vertical_align = px ? VA_LARGO : VA_BASELINE; return; }
        st->vertical_align = is_kw(v, vl, "top") ? VA_TOP : is_kw(v, vl, "middle") ? VA_MIDDLE : is_kw(v, vl, "bottom") ? VA_BOTTOM : is_kw(v, vl, "sub") ? VA_SUB :
        is_kw(v, vl, "super") ? VA_SUPER : is_kw(v, vl, "text-top") ? VA_TEXT_TOP : is_kw(v, vl, "text-bottom") ? VA_TEXT_BOTTOM : VA_BASELINE; return;
    case PR_TEXT_OVERFLOW: st->text_overflow = is_kw(v, vl, "ellipsis"); return;
    case PR_WORD_BREAK: st->wb_css = is_kw(v, vl, "break-all") ? 1 : is_kw(v, vl, "keep-all") ? 2 : is_kw(v, vl, "break-word") ? 3 : 0; parte_pal(st); return;
    case PR_OVERFLOW_WRAP: case PR_WORD_WRAP: st->ow_css = is_kw(v, vl, "break-word") ? 1 : is_kw(v, vl, "anywhere") ? 2 : 0; parte_pal(st); return;
    case PR_LIST_STYLE: case PR_LIST_STYLE_TYPE: case PR_LIST_STYLE_POSITION: {
        if (prop == PR_LIST_STYLE) { st->list_style = LS_DISC; st->list_inside = 0; }   /* SOMA_967: la abreviada repone lo que no dice ("list-style: outside") */
        const char *p = v, *e = v + vl;
        while ((p = next_tok(p, e, &ts, &tl))) {
            if (is_kw(ts, tl, "none")) st->list_style = LS_NONE; else if (is_kw(ts, tl, "disc")) st->list_style = LS_DISC; else if (is_kw(ts, tl, "circle")) st->list_style = LS_CIRCLE;
            else if (is_kw(ts, tl, "square")) st->list_style = LS_SQUARE; else if (is_kw(ts, tl, "decimal")) st->list_style = LS_DECIMAL; else if (is_kw(ts, tl, "decimal-leading-zero")) st->list_style = LS_DZ; else if (is_kw(ts, tl, "disclosure-closed")) st->list_style = LS_CIERRA; else if (is_kw(ts, tl, "disclosure-open")) st->list_style = LS_ABRE;
            else if (is_kw(ts, tl, "lower-alpha") || is_kw(ts, tl, "lower-latin")) st->list_style = LS_ALPHA; else if (is_kw(ts, tl, "upper-alpha") || is_kw(ts, tl, "upper-latin")) st->list_style = LS_UALPHA;
            else if (is_kw(ts, tl, "lower-roman")) st->list_style = LS_ROMAN; else if (is_kw(ts, tl, "upper-roman")) st->list_style = LS_UROMAN;
            else if (is_kw(ts, tl, "inside")) st->list_inside = 1; else if (is_kw(ts, tl, "outside")) st->list_inside = 0;
        }
        return; }
    case PR_BACKGROUND: {
        st->bg_color = 0; st->bg_image = 0; st->has_grad = 0; st->bg_repeat = 0; st->bg_size_mode = 0; st->bg_pos_x = 0; st->bg_pos_y = 0; st->bg_off_x = st->bg_off_y = 0;
        fo_corta(a, st, v, vl, st->fo); apply_bg_geometry(a, st, v, vl, 1, 0);
        if (!(st->bg_color >> 24)) { const char *q = v, *s, *t; while ((q = parte_coma(q, v + vl, &s, &t))) { if (q > v + vl) { const char *r = s; while ((r = next_tok(r, t, &ts, &tl))) { uint32_t c = tok_color(ts, tl, st->color, &ok); if (ok) st->bg_color = c; } } } }   /* SOMA_965: el color va en la ultima capa */
        return; }
    case PR_BACKGROUND_COLOR: { uint32_t c = tok_color(v, vl, st->color, &ok); if (ok) st->bg_color = c; return; }
    case PR_BACKGROUND_ATTACHMENT: st->fo[FO_ATT] = css_guarda(a->c, v, vl); return;
    case PR_BACKGROUND_ORIGIN: st->fo[FO_ORI] = css_guarda(a->c, v, vl); return;
    case PR_BACKGROUND_CLIP: st->fo[FO_CLIP] = css_guarda(a->c, v, vl); return;
    case PR_BACKGROUND_IMAGE: { st->fo[FO_IMG] = is_kw(v, vl, "none") ? 0 : css_guarda(a->c, v, vl); st->bg_image = 0; st->has_grad = 0; const char *p = v, *e = v + vl; while ((p = next_tok(p, e, &ts, &tl))) { if (ts[0] != ',') apply_bg_token(a, st, ts, tl, a->c); } return; }
    case PR_BACKGROUND_REPEAT: { st->fo[FO_REP] = css_guarda(a->c, v, vl); const char *p = v, *e = v + vl; int rx = -1, ry = -1;
        while ((p = next_tok(p, e, &ts, &tl))) {
            if (is_kw(ts, tl, "repeat-x")) { rx = 1; ry = 0; } else if (is_kw(ts, tl, "repeat-y")) { rx = 0; ry = 1; } else if (is_kw(ts, tl, "no-repeat")) { if (rx < 0) rx = 0; else ry = 0; if (ry < 0) ry = 0; }
            else if (is_kw(ts, tl, "repeat") || is_kw(ts, tl, "round") || is_kw(ts, tl, "space")) { if (rx < 0) rx = 1; else ry = 1; if (ry < 0) ry = 1; }
        }
        if (rx >= 0) st->bg_repeat = (uint8_t)(rx && ry ? 0 : rx ? 1 : ry ? 2 : 3);
        return; }
    case PR_BACKGROUND_SIZE: st->fo[FO_SIZE] = css_guarda(a->c, v, vl); apply_bg_geometry(a, st, v, vl, 0, 1); return;
    case PR_BACKGROUND_POSITION: st->fo[FO_POS] = css_guarda(a->c, v, vl); st->bg_off_x = st->bg_off_y = 0; apply_bg_geometry(a, st, v, vl, 0, 0); return;
    case PR_BACKGROUND_POSITION_Y: { const char *o = st->fo[FO_POS]; uint32_t n = 0; while (o && o[n] && o[n] != ' ' && o[n] != ',') n++; struct wb b = {0}; if (n) wb_addn(&b, o, n); else wb_add(&b, "0%"); wb_addc(&b, ' '); wb_addn(&b, v, vl); const char *g = css_guarda(a->c, b.p ? b.p : "", b.len); wb_free(&b); struct wdecl d; memset(&d, 0, sizeof d); if (g) { st->fo[FO_POS] = g; st->bg_off_x = st->bg_off_y = 0; apply_bg_geometry(a, st, g, wu_strlen(g), 0, 0); } return; }
    case PR_BACKGROUND_POSITION_X: { { const char *o = st->fo[FO_POS]; while (o && *o && *o != ' ') o++; struct wb b = {0}; wb_addn(&b, v, vl); wb_add(&b, o && *o ? o : " 0%"); st->fo[FO_POS] = css_guarda(a->c, b.p, b.len); wb_free(&b); } struct bgpt pt[1]; const char *p = next_tok(v, v + vl, &ts, &tl); if (p) { int kw = bg_kw_of(ts, tl); pt[0].kw = (uint8_t)kw; pt[0].has_len = 0;
            if (!kw && parse_len(ts, tl, &a->lc, &l, 1) && l.kind == LK_VAL) { pt[0].has_len = 1; pt[0].len = l; }
            int xp, xo; bg_axis(&pt[0], &xp, &xo); st->bg_pos_x = (int16_t)xp; st->bg_off_x = (int16_t)xo; } return; }
    case PR_TRANSFORM: case PR_TRANSLATE: case PR_ROTATE: case PR_SCALE: {   /* SOMA_963_TRANSFORMA */
        struct wtf t; int que = prop == PR_TRANSFORM ? 0 : prop == PR_TRANSLATE ? 1 : prop == PR_ROTATE ? 2 : 3;
        if (!tf_lee(a, v, vl, que, &t)) return;
        const struct wtf *g = tf_guarda(a->c, &t); if (que) st->tfi[que - 1] = g; else st->tf = g;
        return; }
    case PR_TRANSFORM_ORIGIN: tf_origen(a, st, v, vl); return;
    case PR_BACKFACE: st->no_dorso = (uint8_t)is_kw(v, vl, "hidden"); return;
    case PR_ASPECT_RATIO: {
        const char *p = v, *e = v + vl; int32_t n1 = 0, n2 = 0, k = 0; st->ar_w = st->ar_h = 0;
        while ((p = next_tok(p, e, &ts, &tl))) {
            if (tl == 1 && ts[0] == '/') continue;
            char b[24]; if (tl >= sizeof b) return; memcpy(b, ts, tl); b[tl] = 0; const char *q = b; int32_t nv;
            if (!(wu_isdigit(b[0]) || b[0] == '.')) continue;                       /* "auto" */
            if (!parse_num(&q, &nv) || nv <= 0) return;
            if (k == 0) n1 = nv; else if (k == 1) n2 = nv; k++;
        }
        if (k == 0) return;
        if (k == 1) n2 = 1000;
        while (n1 > 60000 || n2 > 60000) { n1 /= 2; n2 /= 2; }
        if (n1 > 0 && n2 > 0) { st->ar_w = (uint16_t)n1; st->ar_h = (uint16_t)n2; }
        return; }
    case PR_OBJECT_FIT: st->obj_fit = is_kw(v, vl, "contain") ? 1 : is_kw(v, vl, "cover") ? 2 : is_kw(v, vl, "none") ? 3 : is_kw(v, vl, "scale-down") ? 4 : 0; return;
    case PR_OBJECT_POSITION: {
        struct bgpt pt[2]; int np = 0; const char *p = v, *e = v + vl;
        while (np < 2 && (p = next_tok(p, e, &ts, &tl))) { int kw = bg_kw_of(ts, tl); pt[np].kw = (uint8_t)kw; pt[np].has_len = 0; if (!kw && parse_len(ts, tl, &a->lc, &l, 1) && l.kind == LK_VAL) { pt[np].has_len = 1; pt[np].len = l; } np++; }
        if (np) { struct wstyle tmp; memset(&tmp, 0, sizeof tmp); bg_set_pos(&tmp, pt, np); st->obj_pos_x = (int8_t)(tmp.bg_pos_x > 100 ? 100 : tmp.bg_pos_x < 0 ? 0 : tmp.bg_pos_x); st->obj_pos_y = (int8_t)(tmp.bg_pos_y > 100 ? 100 : tmp.bg_pos_y < 0 ? 0 : tmp.bg_pos_y); }
        return; }
    /* SOMA_534_COLUMNAS: maquetacion en columnas */
    case PR_COLUMN_COUNT: { int n = is_kw(v, vl, "auto") ? 0 : wu_atoi(v); st->col_n = (uint8_t)(n < 0 ? 0 : n > 32 ? 32 : n); return; }
    case PR_COLUMN_WIDTH: st->col_w = 0; if (parse_len(v, vl, &a->lc, &l, 0) && l.kind == LK_VAL && !l.pct && l.px > 0) st->col_w = (int16_t)(l.px > 30000 ? 30000 : l.px); return;
    case PR_COLUMNS: {
        const char *p = v, *e = v + vl; st->col_n = 0; st->col_w = 0;
        while ((p = next_tok(p, e, &ts, &tl))) {
            if (is_kw(ts, tl, "auto")) continue;
            int digits = 1; for (uint32_t i = 0; i < tl; i++) if (ts[i] < '0' || ts[i] > '9') { digits = 0; break; }
            if (digits) { int n = wu_atoi(ts); st->col_n = (uint8_t)(n > 32 ? 32 : n); continue; }
            if (parse_len(ts, tl, &a->lc, &l, 0) && l.kind == LK_VAL && !l.pct && l.px > 0) st->col_w = (int16_t)(l.px > 30000 ? 30000 : l.px);
        }
        return; }
    case PR_COLUMN_RULE: {
        const char *p = v, *e = v + vl; int w = (int)WZ(3), sty = 0;
        uint32_t col = 0;
        while ((p = next_tok(p, e, &ts, &tl))) {
            int bs = borde_llano(border_style_of(ts, tl));
            if (bs >= 0) { sty = bs; continue; }
            if (is_kw(ts, tl, "thin")) { w = (int)WZ(1); continue; } if (is_kw(ts, tl, "medium")) { w = (int)WZ(3); continue; } if (is_kw(ts, tl, "thick")) { w = (int)WZ(5); continue; }
            uint32_t c = tok_color(ts, tl, st->color, &ok);
            if (ok) { col = c; continue; }
            if (parse_len(ts, tl, &a->lc, &l, 0) && l.kind == LK_VAL) w = l.px;
        }
        st->crule_w = (uint8_t)(w < 0 ? 0 : w > 100 ? 100 : w); st->crule_s = (uint8_t)sty; st->crule_c = col;
        return; }
    case PR_COLUMN_RULE_WIDTH:
        if (is_kw(v, vl, "thin")) st->crule_w = (uint8_t)WZ(1); else if (is_kw(v, vl, "medium")) st->crule_w = (uint8_t)WZ(3); else if (is_kw(v, vl, "thick")) st->crule_w = (uint8_t)WZ(5);
        else if (parse_len(v, vl, &a->lc, &l, 0) && l.kind == LK_VAL) st->crule_w = (uint8_t)(l.px < 0 ? 0 : l.px > 100 ? 100 : l.px);
        return;
    case PR_COLUMN_RULE_STYLE: { int bs = borde_llano(border_style_of(v, vl)); st->crule_s = (uint8_t)(bs < 0 ? 0 : bs); return; }
    case PR_COLUMN_RULE_COLOR: { uint32_t c = tok_color(v, vl, st->color, &ok); if (ok) st->crule_c = c; return; }
    case PR_COLUMN_FILL: st->col_fill = is_kw(v, vl, "auto") ? 1 : 0; return;
    case PR_BREAK_INSIDE: st->brk_avoid = (is_kw(v, vl, "avoid") || is_kw(v, vl, "avoid-column") || is_kw(v, vl, "avoid-page")) ? 1 : 0; return;
    case PR_BOX_ORIENT: st->box_v = is_kw(v, vl, "vertical") || is_kw(v, vl, "block-axis"); return;
    case PR_LINE_CLAMP: { int n = is_kw(v, vl, "none") ? 0 : wu_atoi(v); st->line_clamp = (uint8_t)(n < 0 ? 0 : n > 255 ? 255 : n); return; }
    case PR_BORDER_COLLAPSE: st->border_collapse = is_kw(v, vl, "collapse"); return;
    case PR_EMPTY_CELLS: st->sin_vacias = (uint8_t)is_kw(v, vl, "hide"); return;
    case PR_CAPTION_SIDE: if (is_kw(v, vl, "bottom") || is_kw(v, vl, "block-end")) st->titulo_abajo = 1; else if (is_kw(v, vl, "top") || is_kw(v, vl, "block-start") || is_kw(v, vl, "initial")) st->titulo_abajo = 0; return;   /* SOMA_1126 */
    case PR_BORDER_SPACING: if (parse_len(v, vl, &a->lc, &l, 0) && l.kind == LK_VAL) { st->spacing_h = (int16_t)l.px; st->spacing_v = (int16_t)l.px;
            const char *p = next_tok(v, v + vl, &ts, &tl); if (p && next_tok(p, v + vl, &ts, &tl) && parse_len(ts, tl, &a->lc, &l, 0)) st->spacing_v = (int16_t)l.px; } return;
    case PR_CURSOR: st->pointer = is_kw(v, vl, "pointer"); return;
    case PR_APPEARANCE: st->sin_ap = is_kw(v, vl, "none"); return;   /* SOMA_972: el control lo pinta la pagina */
    case PR_ACCENT_COLOR: { int ok; char t[64]; uint32_t k = vl < sizeof t - 1 ? vl : sizeof t - 1; memcpy(t, v, k); t[k] = 0; uint32_t q = wc_parse_color(t, &ok); st->acento = ok && !is_kw(v, vl, "auto") ? q | 0xFF000000u : 0; return; }
    case PR_RESIZE: st->resize = is_kw(v, vl, "none") ? 1 : is_kw(v, vl, "vertical") ? 2 : is_kw(v, vl, "horizontal") ? 3 : 0; return;
    case PR_FIELD_SIZING: st->campo_auto = is_kw(v, vl, "content"); return;
    /* SOMA_988_DESPLAZA */
    case PR_SCROLL_BEHAVIOR: st->suave = is_kw(v, vl, "smooth"); return;
    case PR_SCROLLBAR_WIDTH: st->sin_barra = is_kw(v, vl, "none"); st->barra_fina = is_kw(v, vl, "thin"); return;
    case PR_SCROLLBAR_COLOR: { int ok = 0; const char *p = next_tok(v, v + vl, &ts, &tl); uint32_t c = 0; if (p) { char b[80]; if (tl < sizeof b) { memcpy(b, ts, tl); b[tl] = 0; c = wc_parse_color(b, &ok); } } st->barra_c = ok ? c : 0; return; }
    case PR_SCROLL_SNAP_TYPE: { uint8_t q = 0; const char *p = v, *e = v + vl; while ((p = next_tok(p, e, &ts, &tl))) { if (is_kw(ts, tl, "x") || is_kw(ts, tl, "inline")) q |= 1; else if (is_kw(ts, tl, "y") || is_kw(ts, tl, "block")) q |= 2; else if (is_kw(ts, tl, "both")) q |= 3; else if (is_kw(ts, tl, "mandatory")) q |= 4; } st->snap_t = q; if (q & 3) a->c->usa_eng = 1; return; }
    case PR_SCROLL_SNAP_ALIGN: { int k = 0, n = 0, r[2] = { 0, 0 }; const char *p = v, *e = v + vl; while (n < 2 && (p = next_tok(p, e, &ts, &tl))) { k = is_kw(ts, tl, "start") ? 1 : is_kw(ts, tl, "center") ? 2 : is_kw(ts, tl, "end") ? 3 : 0; r[n++] = k; } if (n == 1) r[1] = r[0]; st->snap_al = (uint8_t)(r[1] | r[0] << 2); return; }
    case PR_SCROLL_PADDING: case PR_SCROLL_MARGIN: { struct wlen q[4]; int n = 0; const char *p = v, *e = v + vl; while (n < 4 && (p = next_tok(p, e, &ts, &tl))) if (!parse_len(ts, tl, &a->lc, &q[n++], 0)) return; if (!n) return; struct wlen iz = n == 4 ? q[3] : n > 1 ? q[1] : q[0]; if (prop == PR_SCROLL_PADDING) { st->snap_pt = q[0]; st->snap_pl = iz; } else { st->snap_mt = q[0]; st->snap_ml = iz; } return; }
    case PR_SCROLL_PADDING_TOP: if (parse_len(v, vl, &a->lc, &l, 0)) st->snap_pt = l; return;
    case PR_SCROLL_PADDING_LEFT: if (parse_len(v, vl, &a->lc, &l, 0)) st->snap_pl = l; return;
    case PR_SCROLL_MARGIN_TOP: if (parse_len(v, vl, &a->lc, &l, 0)) st->snap_mt = l; return;
    case PR_SCROLL_MARGIN_LEFT: if (parse_len(v, vl, &a->lc, &l, 0)) st->snap_ml = l; return;
    case PR_USER_SELECT: st->no_sel = is_kw(v, vl, "none"); return;   /* SOMA_970 */
    case PR_POINTER_EVENTS: st->no_ptr = is_kw(v, vl, "none"); return;   /* SOMA_188 */
    case PR_FILL: case PR_STROKE: {   /* SOMA_188: color de iconos SVG desde CSS */
        uint32_t *dst = prop == PR_FILL ? &st->svg_fill : &st->svg_stroke;
        if (is_kw(v, vl, "none") || is_kw(v, vl, "transparent")) { *dst = 1; return; }
        if (is_kw(v, vl, "currentcolor")) { *dst = 2; return; }   /* se resuelve con el color de cada elemento al dibujar */
        if (vl > 4 && wu_strnieq(v, "url(", 4)) return;
        int ok2; uint32_t c2 = tok_color(v, vl, st->color, &ok2); if (ok2) *dst = (c2 >> 24) ? c2 : 1;
        return; }
    case PR_STROKE_WIDTH: { char b[24]; uint32_t n = vl < 23 ? vl : 23; memcpy(b, v, n); b[n] = 0; int w = 0, frac = 0, d = 0; const char *q = b; while (*q >= '0' && *q <= '9') w = w * 10 + (*q++ - '0'); if (*q == '.') { q++; while (*q >= '0' && *q <= '9' && d < 2) { frac = frac * 10 + (*q++ - '0'); d++; } } while (d < 2) { frac *= 10; d++; } st->svg_sw = (int16_t)(w * 100 + frac); if (!st->svg_sw) st->svg_sw = 1; return; }
    case PR_BOX_SHADOW: {
        /* SOMA_PARCHE_028_UI: primera sombra exterior de la lista. SOMA_188: y la primera interior ("inset") */
        if (!sombra_vale(a, st, v, vl, 0)) return;
        so_lee(a, st, v, vl);   /* SOMA_965: la lista entera, para pintar */
        const char *p = v, *e = v + vl; int nl = 0, vals[4] = { 0, 0, 0, 0 }, inset = 0, got = 0, have_out = 0, have_in = 0; uint32_t col = 0x59000000u;
        st->shadow_color = 0; st->ish_color = 0; st->xsh_c[0] = st->xsh_c[1] = st->xsh_c[2] = st->xsh_c[3] = 0; int nxsh = 0;
        for (;;) {
            const char *np = next_tok(p, e, &ts, &tl);
            int end = !np || (tl == 1 && ts[0] == ',');
            if (end) {
                if (got && nl >= 2 && (col >> 24)) {
                    for (int i = 0; i < 4; i++) { if (vals[i] > 160) vals[i] = 160; if (vals[i] < -160) vals[i] = -160; }
                    if (vals[2] < 0) vals[2] = 0;
                    if (!inset && !have_out) { have_out = 1; st->shadow_x = (int16_t)vals[0]; st->shadow_y = (int16_t)vals[1]; st->shadow_blur = (int16_t)vals[2]; st->shadow_spread = (int16_t)vals[3]; st->shadow_color = col; }
                    else if (!inset && nxsh < 4) { int k = nxsh++; int cv[4]; for (int q = 0; q < 4; q++) cv[q] = vals[q] > 120 ? 120 : vals[q] < -120 ? -120 : vals[q];
                        st->xsh_x[k] = (int8_t)cv[0]; st->xsh_y[k] = (int8_t)cv[1]; st->xsh_b[k] = (int8_t)cv[2]; st->xsh_s[k] = (int8_t)cv[3]; st->xsh_c[k] = col; }
                    else if (inset && !have_in) { have_in = 1; for (int i = 0; i < 4; i++) { if (vals[i] > 60) vals[i] = 60; if (vals[i] < -60) vals[i] = -60; } st->ish_x = (int8_t)vals[0]; st->ish_y = (int8_t)vals[1]; st->ish_blur = (int8_t)vals[2]; st->ish_spread = (int8_t)vals[3]; st->ish_color = col; }
                }
                if (!np || (have_out && have_in && nxsh >= 4)) break;
                p = np; nl = 0; inset = 0; got = 0; vals[0] = vals[1] = vals[2] = vals[3] = 0; col = 0x59000000u; continue;
            }
            p = np;
            if (is_kw(ts, tl, "none")) return;
            if (is_kw(ts, tl, "inset")) { inset = 1; continue; }
            int ok; uint32_t c2 = tok_color(ts, tl, st->color, &ok);
            if (ok) { col = c2; got = 1; continue; }
            if (nl < 4 && parse_len(ts, tl, &a->lc, &l, 1) && l.kind == LK_VAL) { vals[nl++] = l.px; got = 1; }
        }
        return; }
    case PR_TABLE_LAYOUT_: st->tabla_fija = (uint8_t)is_kw(v, vl, "fixed"); return;
    case PR_CONTAINER_TYPE: st->cont_t = is_kw(v, vl, "inline-size") ? 1 : is_kw(v, vl, "size") ? 2 : 0; return;
    case PR_CONTAINER_NAME: st->cont_n = is_kw(v, vl, "none") ? 0 : css_guarda(a->c, v, vl); return;
    case PR_CONTAINER: { const char *b = v; while (b < v + vl && *b != '/') b++; uint32_t n = (uint32_t)(b - v); while (n && wu_isspace(v[n - 1])) n--; st->cont_n = is_kw(v, n, "none") ? 0 : css_guarda(a->c, v, n); st->cont_t = b >= v + vl ? 0 : findn(b, (uint32_t)(v + vl - b), "inline-size") ? 1 : findn(b, (uint32_t)(v + vl - b), "size") ? 2 : 0; return; }
    /* SOMA_965_PINTURA */
    case PR_OUTLINE: case PR_OUTLINE_STYLE: case PR_OUTLINE_WIDTH: case PR_OUTLINE_COLOR: {
        const char *p = v, *e = v + vl; if (prop == PR_OUTLINE) { st->ol_w = (int16_t)WZ(3); st->ol_s = 0; st->ol_c = 1; }
        while ((p = next_tok(p, e, &ts, &tl))) {
            int bs = border_style_of(ts, tl); if (is_kw(ts, tl, "auto")) { st->ol_s = 1; if (prop == PR_OUTLINE) st->ol_c = 0xFF1A73E8u; continue; }
            if (bs >= 0) { st->ol_s = (uint8_t)borde_llano(bs); continue; }
            if (is_kw(ts, tl, "thin")) { st->ol_w = 1; continue; }
            if (is_kw(ts, tl, "medium")) { st->ol_w = 3; continue; }
            if (is_kw(ts, tl, "thick")) { st->ol_w = 5; continue; }
            uint32_t c = tok_color(ts, tl, st->color, &ok); if (ok) { st->ol_c = c; continue; }
            if (parse_len(ts, tl, &a->lc, &l, 0) && l.kind == LK_VAL && l.px >= 0) st->ol_w = (int16_t)(l.px > 200 ? 200 : l.px); }
        return; }
    case PR_OUTLINE_OFFSET: if (parse_len(v, vl, &a->lc, &l, 0) && l.kind == LK_VAL) st->ol_off = (int16_t)(l.px > 500 ? 500 : l.px < -500 ? -500 : l.px); return;
    case PR_TEXT_FILL: { if (is_kw(v, vl, "currentcolor")) { st->tfill_hay = 0; return; } uint32_t c = tok_color(v, vl, st->color, &ok); if (ok) { st->tfill = c; st->tfill_hay = 1; } return; }
    default: break;
    }
    (void)cname; (void)cnl;
}

/* ============================ selectores ============================ */
#define PF_FIRST 1u
#define PF_LAST 2u
#define PF_ONLY 4u
#define PF_FIRST_T 8u
#define PF_LAST_T 16u
#define PF_ONLY_T 32u
#define PF_ROOT 64u
#define PF_EMPTY 128u
#define PF_LINK 256u
#define PF_HOVER 512u
#define PF_FOCUS 1024u
#define PF_CHECKED 2048u
#define PF_DISABLED 4096u
#define PF_ENABLED 8192u
#define PF_NEVER 16384u
#define PF_NTH 32768u
#define PF_SCOPE 65536u

struct wattrsel { const char *n; const char *v; uint8_t op; uint8_t ci; };
struct wsimple {
    uint8_t comb, tag, ncls, nattr, nth_kind;
    const char *name, *id, **cls; uint32_t *ch;     /* SOMA_1004: aparte y a la medida: la regla corriente ocupa la mitad */                     /* SOMA_967: antes 3 clases y 2 atributos, y el resto se olvidaba: la regla valia para quien no debia */
    struct wattrsel *at;
    uint32_t pseudo, estado;   /* estado: SOMA_972, web_valida.inc */
    int16_t nth_a, nth_b;
    struct wlist *lists;                 /* SOMA 144: grupos funcionales :is/:where/:not */
    struct wsel *arg, *nth_de; const char *parte, *lang; uint8_t esp;   /* SOMA_986: ::slotted(arg), :nth-child(n of nth_de), ::part(parte), :lang(), ESP_* */
    uint8_t list_calls;
    uint8_t cmask_ok;                   /* SOMA_152: cmask calculada */
    uint64_t cmask;                     /* SOMA_152: bits de Bloom de sus clases */
};
enum { ESP_HOST = 1, ESP_SLOT = 2, ESP_PART = 4 };                      /* SOMA_986: :host, ::slotted(x), ::part(p) */
struct wlist { struct wlist *next; uint8_t count, mode; struct wsel **hsel; uint8_t *hm; };   /* mode: 1 :is, 2 :not, 3 :has (hm: 3..6 = descendiente, hijo, +, ~), 7 :host-context. SOMA_986: hsel, selectores enteros */
struct wsel { struct wsimple *parts; uint8_t n; uint32_t spec; uint8_t pe; uint8_t ah_ok, nah; uint32_t ah[6]; };   /* SOMA_351: claves que deben estar en los antepasados */

int (*wc_opcion)(const struct wnode *sel, const struct wnode *o);          /* SOMA_1038: es la elegida? Lo pone web_page.c */
#include "web_valida.inc"   /* SOMA_972 */
static int is_ident_ch(int c) { return wu_isalnum(c) || c == '-' || c == '_' || (unsigned char)c >= 0x80 || c == '\\'; }

/* SOMA_993: lo que va detras de una barra: hasta seis cifras hexadecimales (y un blanco), o la letra tal cual */
static const char *css_escape(const char *p, const char *e, char *out, uint32_t *n, uint32_t max)
{
    uint32_t cp = 0; int k = 0; while (p < e && k < 6 && (wu_isdigit(*p) || (wu_lower(*p) >= 'a' && wu_lower(*p) <= 'f'))) { cp = cp * 16 + (uint32_t)wu_hexval(*p++); k++; }
    if (!k) { if (*n + 1 < max) out[(*n)++] = *p; return p + 1; }
    if (p < e && wu_isspace(*p)) p++;
    char t[5]; int l = wu_utf8_put(cp ? cp : 0xFFFD, t); for (int i = 0; i < l; i++) if (*n + 1 < max) out[(*n)++] = t[i];
    return p;
}
static const char *read_ident(const char *p, const char *e, char *out, uint32_t max)
{
    uint32_t n = 0;
    while (p < e && is_ident_ch(*p)) {
        if (*p == '\\' && p + 1 < e) { p = css_escape(p + 1, e, out, &n, max); continue; }
        if (n + 1 < max) out[n++] = *p;
        p++;
    }
    out[n] = 0; return p;
}

static int parse_nth(const char *s, int16_t *a, int16_t *b)
{
    char t[24]; uint32_t n = 0; for (; *s && n < 23; s++) if (!wu_isspace(*s)) t[n++] = (char)wu_lower(*s); t[n] = 0;
    if (wu_streq(t, "odd")) { *a = 2; *b = 1; return 1; }
    if (wu_streq(t, "even")) { *a = 2; *b = 0; return 1; }
    const char *p = t; int sign = 1; int av = 0, bv = 0, hasn = 0;
    const char *q = p; if (*q == '-') { sign = -1; q++; } else if (*q == '+') q++;
    int num = 0, anynum = 0; while (wu_isdigit(*q)) { num = num * 10 + (*q - '0'); q++; anynum = 1; }
    if (*q == 'n') { hasn = 1; av = sign * (anynum ? num : 1); q++;
        if (*q == '+' || *q == '-') { int s2 = *q == '-' ? -1 : 1; q++; int nb = 0; while (wu_isdigit(*q)) { nb = nb * 10 + (*q - '0'); q++; } bv = s2 * nb; }
    } else if (anynum) { bv = sign * num; } else return 0;
    if (*q) return 0;
    *a = (int16_t)(hasn ? av : 0); *b = (int16_t)bv; return 1;
}

static struct wsel *compile_selector(struct wcss *c, const char *s, uint32_t n);   /* SOMA_188: :has() */
static int parte_de(const char *nm); static void parte_haz(struct wcss *c, struct wnode *n, struct wstyle *st, int k, struct wrule **m, int nm);
static const char *parse_compound(struct wcss *c, const char *p, const char *e, struct wsimple *s, uint32_t *spec, int in_not, int mcl, int mat)
{
    char id[400]; int any = 0;                                          /* SOMA_993: eran 64: hay clases de Tailwind mas largas */
    { const char **cl = s->cls; uint32_t *hh = s->ch; struct wattrsel *aa = s->at; memset(s, 0, sizeof(*s)); s->cls = cl; s->ch = hh; s->at = aa; }      /* mcl, mcl y mat sitios que pone quien llama */
    for (;;) {
        if (p >= e) break;
        char ch = *p;
        if (ch == '*') { p++; any = 1; continue; }
        if (is_ident_ch(ch) && !any && !s->tag && !s->name && !s->id && !s->ncls && !s->nattr && !s->pseudo) {
            p = read_ident(p, e, id, sizeof(id)); any = 1;
            for (char *q = id; *q; q++) *q = (char)wu_lower(*q);
            int t = wd_tag_of(id, wu_strlen(id));
            if (t) s->tag = (uint8_t)t; else s->name = wa_strdup(&c->d->ar, id);
            *spec += 1; continue;
        }
        if (ch == '#') { p = read_ident(p + 1, e, id, sizeof(id)); s->id = wa_strdup(&c->d->ar, id); *spec += 0x10000; any = 1; continue; }
        if (ch == '.') { p = read_ident(p + 1, e, id, sizeof(id)); int ya = 0; for (int q = 0; q < s->ncls; q++) ya |= wu_streq(s->cls[q], id); if (!ya) { if (s->ncls >= mcl) return 0; s->ch[s->ncls] = wu_hash(id, wu_strlen(id)); s->cls[s->ncls++] = wa_strdup(&c->d->ar, id); } *spec += 0x100; any = 1; continue; }
        if (ch == '[') {
            p++; while (p < e && wu_isspace(*p)) p++;
            char *nm = id; p = read_ident(p, e, nm, sizeof id); while (p < e && wu_isspace(*p)) p++;
            struct wattrsel at; memset(&at, 0, sizeof(at));
            for (char *q = nm; *q; q++) *q = (char)wu_lower(*q);
            at.n = wa_strdup(&c->d->ar, nm);
            if (p < e && *p != ']') {
                uint8_t op = '=';
                if (*p != '=') { op = (uint8_t)*p; p++; }
                if (p >= e || *p != '=') return 0;
                p++; while (p < e && wu_isspace(*p)) p++;
                uint32_t n = 0, mv = (uint32_t)(e - p) + 5; if (mv > 65536) mv = 65536; char *val = (char *)wa_alloc(&c->d->ar, mv); if (!val) return 0;   /* SOMA_993: entero; a 95 letras, script[src^="..."] casaba con cualquiera */
                char q = p < e && (*p == '"' || *p == '\'') ? *p++ : 0;
                while (p < e && (q ? *p != q : (*p != ']' && !wu_isspace(*p)))) { if (*p == '\\' && p + 1 < e) { p = css_escape(p + 1, e, val, &n, mv); continue; } if (n + 1 < mv) val[n++] = *p; p++; }
                if (q && p < e) p++;
                val[n] = 0; at.v = val; at.op = op;
                while (p < e && wu_isspace(*p)) p++;
                if (p < e && (*p == 'i' || *p == 'I')) { at.ci = 1; p++; }
            }
            while (p < e && *p != ']') p++;
            if (p >= e) return 0;
            p++;
            if (s->nattr >= mat) return 0;
            s->at[s->nattr++] = at;
            *spec += 0x100; any = 1; continue;
        }
        if (ch == ':') {
            int dbl = (p + 1 < e && p[1] == ':');
            char nm[32]; p = read_ident(p + 1 + dbl, e, nm, sizeof(nm));
            for (char *q = nm; *q; q++) *q = (char)wu_lower(*q);
            if (wu_streq(nm, "first-letter")) { c->pe_seen = 9; any = 1; continue; }   /* SOMA_1319 */
            if (wu_streq(nm, "before") || wu_streq(nm, "after")) { c->pe_seen = nm[0] == 'b' ? 1 : 2; any = 1; continue; }
            if (wu_streq(nm, "placeholder") || wu_streq(nm, "-webkit-input-placeholder") || wu_streq(nm, "-moz-placeholder") || wu_streq(nm, "-ms-input-placeholder")) { c->pe_seen = 3; any = 1; continue; }   /* SOMA_188: ::placeholder */
            if (dbl && parte_de(nm)) { c->pe_seen = parte_de(nm); any = 1; continue; }   /* SOMA_990 */
            if (dbl && wu_streq(nm, "backdrop")) { c->pe_seen = 8; any = 1; continue; }   /* SOMA_978 */
            const char *arg = 0; uint32_t argl = 0;
            if (p < e && *p == '(') {
                int d = 1; const char *a0 = ++p;
                while (p < e && d) { if (*p == '(') d++; else if (*p == ')') d--; if (d) p++; }
                arg = a0; argl = (uint32_t)(p - a0); if (p < e) p++;
            }
            if (dbl) {                                                       /* SOMA_986 */
                if (!arg || c->sel_prof >= 5) return 0;
                if (wu_streq(nm, "slotted")) { int spe = c->pe_seen; c->sel_prof++; s->arg = compile_selector(c, arg, argl); c->sel_prof--; c->pe_seen = spe; if (!s->arg) return 0; s->esp |= ESP_SLOT; *spec += s->arg->spec + 1; any = 1; continue; }
                if (wu_streq(nm, "part")) { s->parte = wa_strndup(&c->d->ar, arg, argl); s->esp |= ESP_PART; *spec += 1; any = 1; continue; }
                return 0;
            }
            *spec += 0x100; any = 1;
            if (wu_streq(nm, "first-child")) s->pseudo |= PF_FIRST; else if (wu_streq(nm, "last-child")) s->pseudo |= PF_LAST;
            else if (wu_streq(nm, "only-child")) s->pseudo |= PF_ONLY; else if (wu_streq(nm, "first-of-type")) s->pseudo |= PF_FIRST_T;
            else if (wu_streq(nm, "last-of-type")) s->pseudo |= PF_LAST_T; else if (wu_streq(nm, "only-of-type")) s->pseudo |= PF_ONLY_T;
            else if (wu_streq(nm, "root")) s->pseudo |= PF_ROOT; else if (wu_streq(nm, "empty")) s->pseudo |= PF_EMPTY;
            else if (wu_streq(nm, "link") || wu_streq(nm, "any-link")) s->pseudo |= PF_LINK;
            else if (wu_streq(nm, "hover")) s->pseudo |= PF_HOVER; else if (wu_streq(nm, "focus")) s->pseudo |= PF_FOCUS;
            else if (pseudo_estado(nm)) s->estado |= (uint32_t)pseudo_estado(nm);   /* SOMA_972 */
            else if (wu_streq(nm, "checked")) s->pseudo |= PF_CHECKED; else if (wu_streq(nm, "disabled")) s->pseudo |= PF_DISABLED; else if (wu_streq(nm, "enabled")) s->pseudo |= PF_ENABLED;
            else if (wu_streq(nm, "visited") || wu_streq(nm, "autofill") || wu_streq(nm, "fullscreen") || wu_streq(nm, "picture-in-picture") || wu_streq(nm, "seeking") || wu_streq(nm, "blank")) s->pseudo |= PF_NEVER;
            else if (wu_streq(nm, "defined")) { /* aceptada sin efecto */ }
            else if (wu_streq(nm, "scope")) s->pseudo |= PF_SCOPE;           /* SOMA_986 */
            else if (wu_streq(nm, "dir")) { if (!arg || !(argl == 3 && wu_strnieq(arg, "ltr", 3))) s->pseudo |= PF_NEVER; }
            else if (wu_streq(nm, "lang")) { if (!arg) return 0; const char *q0 = arg; uint32_t ql = argl; if (ql > 1 && (*q0 == '"' || *q0 == '\'')) { q0++; ql -= 2; } s->lang = wa_strndup(&c->d->ar, q0, ql); }
            else if (wu_streq(nm, "nth-child") || wu_streq(nm, "nth-last-child") || wu_streq(nm, "nth-of-type") || wu_streq(nm, "nth-last-of-type")) {
                uint32_t al = argl; for (uint32_t k = 0; arg && k + 4 < argl; k++) if (wu_strnieq(arg + k, " of ", 4)) { int spe = c->pe_seen; if (c->sel_prof >= 5) return 0; c->sel_prof++; s->nth_de = compile_selector(c, arg + k + 4, argl - k - 4); c->sel_prof--; c->pe_seen = spe; if (!s->nth_de) return 0; al = k; break; }
                char tmp[32]; if (!arg || al >= sizeof(tmp)) return 0; memcpy(tmp, arg, al); tmp[al] = 0;
                if (!parse_nth(tmp, &s->nth_a, &s->nth_b)) return 0;
                s->pseudo |= PF_NTH; s->nth_kind = (uint8_t)(wu_streq(nm, "nth-child") ? 1 : wu_streq(nm, "nth-last-child") ? 2 : wu_streq(nm, "nth-of-type") ? 3 : 4);
            } else if (wu_streq(nm, "not") || wu_streq(nm, "is") || wu_streq(nm, "where") || wu_streq(nm, "matches") || wu_streq(nm, "has") || wu_streq(nm, "host") || wu_streq(nm, "host-context") || wu_streq(nm, "-webkit-any")) {
                /* SOMA_986: selectores enteros dentro (":is(.dark *)", ":where(.a > :not(:last-child))": todo Tailwind). Antes solo valian compuestos sueltos y
                 * sin otra funcion dentro, y la regla entera se perdia */
                int has = nm[0] == 'h' && nm[1] == 'a', not = nm[0] == 'n', host = nm[0] == 'h' && !has, ctx = host && nm[4] == '-';
                if (host) { s->esp = ESP_HOST; if (!arg && !ctx) continue; }
                if (!arg || s->list_calls >= 12 || c->sel_prof >= 5) return 0;
                int cab = 1; for (uint32_t k = 0; k < argl; k++) cab += arg[k] == ',';
                if (cab > 200) return 0;
                struct wsel **hs = (struct wsel **)wa_zalloc(&c->d->ar, (uint32_t)sizeof(*hs) * (uint32_t)cab); uint8_t *hm = has ? (uint8_t *)wa_zalloc(&c->d->ar, (uint32_t)cab) : 0; if (!hs || (has && !hm)) return 0;
                const char *q = arg, *qe = arg + argl; int count = 0, spe = c->pe_seen; uint32_t mx = 0;
                while (q <= qe && count < cab) {
                    while (q < qe && wu_isspace(*q)) q++;
                    const char *end = q; int depth = 0; char quote = 0;
                    for (; end < qe; end++) {
                        if (quote) { if (*end == '\\' && end + 1 < qe) { end++; continue; } if (*end == quote) quote = 0; continue; }
                        if (*end == '\'' || *end == '"') { quote = *end; continue; }
                        if (*end == '[' || *end == '(') depth++; else if (*end == ']' || *end == ')') depth--; else if (*end == ',' && !depth) break;
                    }
                    uint8_t m = 3; if (has && q < end && (*q == '>' || *q == '+' || *q == '~')) { m = *q == '>' ? 4 : *q == '+' ? 5 : 6; q++; }
                    c->sel_prof++; struct wsel *sl = q < end ? compile_selector(c, q, (uint32_t)(end - q)) : 0; c->sel_prof--; c->pe_seen = spe;
                    if (sl && !sl->pe) { if (sl->spec > mx) mx = sl->spec; if (hm) hm[count] = m; hs[count++] = sl; }
                    else if (has || not || host) return 0;               /* :is y :where perdonan lo que no se entiende */
                    if (end >= qe) break;
                    q = end + 1;
                }
                struct wlist *l = (struct wlist *)wa_zalloc(&c->d->ar, sizeof(*l)); if (!l) return 0;
                l->hsel = hs; l->hm = hm; l->count = (uint8_t)count; l->mode = has ? 3 : not ? 2 : ctx ? 7 : 1;
                l->next = s->lists; s->lists = l; s->list_calls++;
                if (!host) *spec -= 0x100;
                if (!wu_streq(nm, "where")) *spec += mx;
            } else return 0;
            continue;
        }
        break;
    }
    return any ? p : 0;
}

#include "web_selval.inc"
static struct wsel *compile_selector(struct wcss *c, const char *s, uint32_t n)
{
    /* SOMA_1124: las clases y los atributos de todos los trozos salen del mismo monton: eran 8 clases por trozo y 16 trozos, y miteco.gob.es pone once seguidas */
    enum { MTR = 40, MCL = 120, MAT = 40 }; struct wsimple tmp[MTR]; const char *xcl[MCL]; uint32_t xch[MCL]; struct wattrsel xat[MAT]; int ucl = 0, uat = 0;
    uint8_t combs[MTR]; int cnt = 0; uint32_t spec = 0;
    const char *p = s, *e = s + n; char pend = 0;
    c->pe_seen = 0;
    while (p < e && wu_isspace(*p)) p++;
    while (p < e) {
        if (cnt >= MTR) return 0;
        tmp[cnt].cls = xcl + ucl; tmp[cnt].ch = xch + ucl; tmp[cnt].at = xat + uat;
        const char *r = parse_compound(c, p, e, &tmp[cnt], &spec, 0, MCL - ucl, MAT - uat);
        if (!r) return 0;
        ucl += tmp[cnt].ncls; uat += tmp[cnt].nattr;
        combs[cnt] = (uint8_t)(cnt == 0 ? 0 : pend);
        cnt++; p = r;
        pend = 0; int ws = 0;
        while (p < e && wu_isspace(*p)) { p++; ws = 1; }
        if (p >= e) break;
        if (*p == '>' || *p == '+' || *p == '~') { pend = *p++; while (p < e && wu_isspace(*p)) p++; }
        else if (ws) pend = ' ';
        else return 0;
        if (p >= e) return 0;
    }
    if (!cnt) return 0;
    struct wsel *sel = (struct wsel *)wa_zalloc(&c->d->ar, sizeof(*sel));
    struct wsimple *parts = (struct wsimple *)wa_zalloc(&c->d->ar, sizeof(struct wsimple) * (uint32_t)cnt);
    if (!sel || !parts) return 0;
    for (int i = 0; i < cnt; i++) {
        struct wsimple *q = &parts[i]; const struct wsimple *t = &tmp[cnt - 1 - i]; *q = *t; q->comb = combs[cnt - 1 - i]; q->cls = 0; q->ch = 0; q->at = 0;
        if (t->ncls) { q->cls = (const char **)wa_alloc(&c->d->ar, t->ncls * (uint32_t)(sizeof *q->cls + sizeof *q->ch)); if (!q->cls) return 0; q->ch = (uint32_t *)(void *)(q->cls + t->ncls); memcpy(q->cls, t->cls, t->ncls * sizeof *q->cls); memcpy(q->ch, t->ch, t->ncls * sizeof *q->ch); }
        if (t->nattr) { q->at = (struct wattrsel *)wa_alloc(&c->d->ar, t->nattr * (uint32_t)sizeof *q->at); if (!q->at) return 0; memcpy(q->at, t->at, t->nattr * sizeof *q->at); }
    }
    sel->parts = parts; sel->n = (uint8_t)cnt; sel->spec = spec; sel->pe = (uint8_t)c->pe_seen;
    return sel;
}

static struct wnode *prev_elem(struct wnode *n) { struct wnode *p = n->prev; while (p && p->type != WN_ELEM) p = p->prev; return p; }
static struct wnode *next_elem(struct wnode *n) { struct wnode *p = n->next; while (p && p->type != WN_ELEM) p = p->next; return p; }

static int attr_da(const struct wattrsel *a, const char *v);
static int attr_match(const struct wattrsel *a, const struct wnode *n) { return attr_da(a, wd_attr(n, a->n)); }
static int attr_da(const struct wattrsel *a, const char *v)              /* v: lo que vale (0 = no lo tiene) */
{
    if (!v) return 0;
    if (!a->op) return 1;
    uint32_t vl = wu_strlen(v), al = wu_strlen(a->v);
    int ci = a->ci;
#define EQN(x, y, k) (ci ? wu_strnieq(x, y, k) : wu_strneq(x, y, k))
    switch (a->op) {
    case '=': return vl == al && EQN(v, a->v, al);
    case '^': return al && vl >= al && EQN(v, a->v, al);
    case '$': return al && vl >= al && EQN(v + vl - al, a->v, al);
    case '*': { if (!al) return 0; for (uint32_t i = 0; i + al <= vl; i++) if (EQN(v + i, a->v, al)) return 1; return 0; }
    case '~': { const char *p = v; while (*p) { while (wu_isspace(*p)) p++; const char *s = p; while (*p && !wu_isspace(*p)) p++; if ((uint32_t)(p - s) == al && al && EQN(s, a->v, al)) return 1; } return 0; }
    case '|': return vl >= al && EQN(v, a->v, al) && (vl == al || v[al] == '-');
    }
#undef EQN
    return 0;
}

/* SOMA_1315_NODOS: que numero hace un elemento entre sus hermanos (de los de su nombre, con tipo = 1), y cuantos hay. Se contaba desde el principio por cada uno: con 100.000 hermanos,
 * minutos. Se recuerda el ultimo de cada padre: al ir en orden, el siguiente esta al lado. wd_gen sube con cada cambio del arbol */
static struct { const struct wnode *p, *u; const char *nm; uint32_t gen; int ix, tot; } s_ord[64];
static int mismo_tipo(const struct wnode *q, const struct wnode *n, int tipo) { return q->type == WN_ELEM && (!tipo || q->name == n->name || (q->tag == n->tag && wu_streq(q->name, n->name))); }
static int orden_de(const struct wnode *n, int tipo, int *tot)
{
    unsigned h = (unsigned)(((uintptr_t)n->parent >> 4) ^ ((uintptr_t)n->parent >> 12) ^ (tipo ? (uintptr_t)n->name >> 3 : 0)) & 63u;
    int buena = s_ord[h].p == n->parent && s_ord[h].gen == wd_gen && (tipo ? s_ord[h].nm && (s_ord[h].nm == n->name || wu_streq(s_ord[h].nm, n->name)) : !s_ord[h].nm), ix = 0;
    const struct wnode *u = buena ? s_ord[h].u : 0, *q, *w = u ? n->next : 0; int det = 0;      /* w, det: tambien hacia delante, por si se pregunta de atras a delante (a ~ b) */
    for (q = n; q; q = q->prev) {
        if (q == u) { ix += s_ord[h].ix; break; }
        if (mismo_tipo(q, n, tipo)) ix++;
        if (w) { if (mismo_tipo(w, n, tipo)) det++; if (w == u) { ix = s_ord[h].ix - det; break; } w = w->next; }
    }
    if (!buena) { s_ord[h].p = n->parent; s_ord[h].gen = wd_gen; s_ord[h].nm = tipo ? n->name : 0; s_ord[h].tot = 0; }
    s_ord[h].u = n; s_ord[h].ix = ix;
    if (tot) { if (!s_ord[h].tot) { int t = ix; for (q = n->next; q; q = q->next) if (mismo_tipo(q, n, tipo)) t++; s_ord[h].tot = t; } *tot = s_ord[h].tot; }
    return ix;
}
static int nth_ok(int idx, int a, int b) { if (a == 0) return idx == b; int d = idx - b; return d % a == 0 && d / a >= 0; }

/* SOMA_152_WEB_FLUIDO: filtro de Bloom de clases. Cada elemento resume sus clases en 64 bits (2 bits por clase) y cada
 * compuesto del selector guarda los bits de las suyas: si faltan bits, el compuesto no puede encajar y se descarta sin
 * buscar el atributo class ni comparar cadenas. Es la comprobacion mas repetida del calculo de estilos (cada regla
 * candidata y cada ancestro en los combinadores descendientes). La generacion avanza en cada entrada publica (calculo,
 * querySelector, matches): dentro de ellas el DOM no cambia; entre ellas JS puede cambiar class y el filtro se rehace. */
static uint32_t s_cb_gen152 = 1;
static uint64_t cls_bits152(const char *s, uint32_t n)
{
    uint32_t h = 2166136261u;
    for (uint32_t i = 0; i < n; i++) { h ^= (uint8_t)s[i]; h *= 16777619u; }
    return (1ull << (h & 63)) | (1ull << ((h >> 6) & 63));
}
static uint64_t node_bloom152(struct wnode *n)
{
    if (n->cbloom_gen == s_cb_gen152) return n->cbloom;
    uint64_t b = 0; const char *c = wd_attr(n, "class");
    if (c) while (*c) {
        while (wu_isspace(*c)) c++;
        const char *t = c; while (*c && !wu_isspace(*c)) c++;
        if (c > t) b |= cls_bits152(t, (uint32_t)(c - t));
    }
    n->cbloom = b; n->cbloom_gen = s_cb_gen152;
    return b;
}
/* SOMA_994: las clases de los ultimos elementos mirados, ya partidas y con su resumen. Con 40 clases por elemento, el filtro de arriba no filtra nada y
 * buscar cada una recorria la lista entera (600 letras) por cada regla candidata y cada antepasado */
#define CLC_N 512
#define CLC_K 512
#define CLC_P 24576
static struct clc { const struct wnode *n; uint32_t gen, k, p; } s_clc[CLC_N]; static uint32_t s_clp[CLC_P], s_clp_n;
static int clases_tiene(struct wnode *n, const struct wsimple *s)
{
    struct clc *q = &s_clc[((uint32_t)((uintptr_t)n >> 4) * 2654435761u) >> 23];
    if (q->n != n || q->gen != s_cb_gen152) {
        if (s_clp_n + CLC_K > CLC_P) { memset(s_clc, 0, sizeof s_clc); s_clp_n = 0; }
        q->n = n; q->gen = s_cb_gen152; q->k = 0; q->p = s_clp_n; const char *c = wd_attr(n, "class");
        if (c) while (*c) { while (wu_isspace(*c)) c++; const char *t = c; while (*c && !wu_isspace(*c)) c++; if (c > t) { if (q->k >= CLC_K) { q->k = CLC_K + 1; break; } s_clp[q->p + q->k++] = wu_hash(t, (uint32_t)(c - t)); } }
        s_clp_n += q->k <= CLC_K ? q->k : 0;
    }
    for (int i = 0; i < s->ncls; i++) {
        if (q->k <= CLC_K) { int j = 0; uint32_t h = s->ch[i], k = q->k; const uint32_t *v = &s_clp[q->p]; while (j < (int)k && v[j] != h) j++; if (j == (int)k) return 0; }
        else if (!wd_has_class(n, s->cls[i])) return 0;
    }
    return 1;
}
static uint64_t simple_mask152(const struct wsimple *s)
{
    if (!s->cmask_ok) {
        uint64_t m = 0;
        for (int i = 0; i < s->ncls; i++) m |= cls_bits152(s->cls[i], wu_strlen(s->cls[i]));
        ((struct wsimple *)s)->cmask = m; ((struct wsimple *)s)->cmask_ok = 1;
    }
    return s->cmask;
}
static void cbloom_new_gen152(void) { static uint32_t g; if (g == wd_gen && s_cb_gen152 > 1) return; g = wd_gen; if (++s_cb_gen152 == 0) s_cb_gen152 = 2; }   /* SOMA_994: solo si el arbol ha cambiado */

static int match_from(const struct wsel *sel, int i, struct wnode *n);
#include "web_ambito.inc"   /* SOMA_986_AMBITOS */
static int match_simple(const struct wsimple *s, struct wnode *n)
{
    if ((s->esp & ESP_HOST) && n != s_anfi) return 0;
    if (s->tag) { if (n->tag != s->tag) return 0; }
    else if (s->name && !((n->flags & WNF_XML) ? wu_strieq(n->name, s->name) : wu_streq(n->name, s->name))) return 0;
    if (s->ncls) { uint64_t m = simple_mask152(s); if ((node_bloom152(n) & m) != m) return 0; }   /* SOMA_152 */
    if (s->id) { const char *v = wd_attr(n, "id"); if (!v || !wu_streq(v, s->id)) return 0; }
    if (s->ncls && !clases_tiene(n, s)) return 0;                         /* SOMA_994 */
    for (int i = 0; i < s->nattr; i++) if (!attr_match(&s->at[i], n)) return 0;
    uint32_t pf = s->pseudo;
    if (s->estado && !ps_cumple(s->estado, n)) return 0;                 /* SOMA_972 */
    if (pf) {
        if (pf & PF_NEVER) return 0;
        if ((pf & PF_FIRST) && prev_elem(n)) return 0;
        if ((pf & PF_LAST) && next_elem(n)) return 0;
        if ((pf & PF_ONLY) && (prev_elem(n) || next_elem(n))) return 0;
        if (pf & (PF_FIRST_T | PF_LAST_T | PF_ONLY_T)) {
            int tot = 0, ix = orden_de(n, 1, pf & (PF_LAST_T | PF_ONLY_T) ? &tot : 0), before = ix > 1, after = tot > ix;
            if ((pf & PF_FIRST_T) && before) return 0;
            if ((pf & PF_LAST_T) && after) return 0;
            if ((pf & PF_ONLY_T) && (before || after)) return 0;
        }
        if ((pf & PF_ROOT) && n->tag != WT_HTML) return 0;
        if ((pf & PF_SCOPE) && (s_ambito ? n != s_ambito : n->tag != WT_HTML)) return 0;
        if ((pf & PF_EMPTY)) { for (struct wnode *q = n->first; q; q = q->next) if (q->type == WN_ELEM || (q->type == WN_TEXT && q->tlen)) return 0; }
        if ((pf & PF_LINK) && !((n->tag == WT_A || n->tag == WT_AREA) && wd_attr(n, "href"))) return 0;
        if ((pf & PF_HOVER) && !(n->flags & WNF_HOVER)) return 0;
        if ((pf & PF_FOCUS) && !(n->flags & WNF_FOCUS)) return 0;
        if (pf & PF_CHECKED) {
            if (n->tag != WT_OPTION) { if (!(n->flags & WNF_CHECKED)) return 0; }
            else { const struct wnode *q = n->parent; while (q && q->tag != WT_SELECT) q = q->parent; if (!(q && wc_opcion ? wc_opcion(q, n) : wd_attr(n, "selected") != 0)) return 0; }      /* SOMA_1038: la que se ve elegida: select.querySelector(":checked") daba null tras elegir otra */
        }
        if ((pf & PF_DISABLED) && !wf_deshabilitado(n)) return 0;
        if ((pf & PF_ENABLED) && (wf_deshabilitado(n) || !(n->tag == WT_INPUT || n->tag == WT_BUTTON || n->tag == WT_SELECT || n->tag == WT_TEXTAREA || n->tag == WT_OPTION || n->tag == WT_OPTGROUP || n->tag == WT_FIELDSET))) return 0;
        if (pf & PF_NTH) {
            int idx = 1, k = s->nth_kind;
            if (s->nth_de) { if (!match_from(s->nth_de, 0, n)) return 0; for (struct wnode *q = k == 1 ? n->prev : n->next; q; q = k == 1 ? q->prev : q->next) if (q->type == WN_ELEM && match_from(s->nth_de, 0, q)) idx++; }
            else
            if (k == 1 || k == 3) idx = orden_de(n, k == 3, 0);
            else { int tot = 0; idx = orden_de(n, k == 4, &tot); idx = tot - idx + 1; }
            if (!nth_ok(idx, s->nth_a, s->nth_b)) return 0;
        }
    }
    if (s->lang) { const struct wnode *q = n; const char *v = 0; while (q && !(v = wd_attr(q, "lang"))) q = q->parent; uint32_t l = wu_strlen(s->lang); if (!v || !wu_strnieq(v, s->lang, l) || (v[l] && v[l] != '-')) return 0; }
    for (const struct wlist *l = s->lists; l; l = l->next) {
        int any = 0;
        for (int i = 0; i < l->count && !any; i++) {
            const struct wsel *hs = l->hsel[i];
            if (l->mode < 3) { any = match_from(hs, 0, n); continue; }
            if (l->mode == 7) { for (struct wnode *q = n; q && !any; q = q->parent) any = !wd_is_shadow_root(q) && q->type == WN_ELEM && match_from(hs, 0, q); continue; }   /* :host-context */
            int m = l->hm[i];
            if (m == 4) { for (struct wnode *k = n->first; k && !any; k = k->next) if (k->type == WN_ELEM && match_from(hs, 0, k)) any = 1; }
            else if (m == 5) { struct wnode *k = n->next; while (k && k->type != WN_ELEM) k = k->next; if (k && match_from(hs, 0, k)) any = 1; }
            else if (m == 6) { for (struct wnode *k = n->next; k && !any; k = k->next) if (k->type == WN_ELEM && match_from(hs, 0, k)) any = 1; }
            else { int budget = 4000; for (struct wnode *k = n->first; k && budget-- > 0 && !any; ) {
                    if (k->type == WN_ELEM && match_from(hs, 0, k)) any = 1;
                    if (k->first) { k = k->first; continue; }
                    while (k && k != n && !k->next) k = k->parent;
                    if (!k || k == n) break;
                    k = k->next; } }
        }
        if (l->mode == 2 ? any : !any) return 0;
    }
    return 1;
}

/* SOMA_1315_NODOS: a ~ b: hay algun hermano de antes que cumpla? Con listas largas se recuerda la respuesta del ultimo por el que se pregunto, solo dentro de una pasada (s_ti_vez: mientras dura,
 * ni el arbol ni los estados cambian): yendo en orden, basta mirar los que hay entre uno y otro */
static uint32_t s_ti_vez, s_ti_n;
static struct { const struct wsimple *s; const struct wnode *p, *u, *amb, *anf; uint32_t vez; int si; } s_ti[32];
static void ti_abre(void) { if (!++s_ti_n) s_ti_n = 1; s_ti_vez = s_ti_n; }
static int detras_de(const struct wsel *sel, int i, struct wnode *n)
{
    const struct wsimple *s = &sel->parts[i]; unsigned h = (unsigned)(((uintptr_t)s >> 4) ^ ((uintptr_t)n->parent >> 5)) & 31u; int k = 0, si = 0;
    int vale = s_ti_vez && s_ti[h].vez == s_ti_vez && s_ti[h].s == s && s_ti[h].p == n->parent && s_ti[h].amb == s_ambito && s_ti[h].anf == s_anfi;
    const struct wnode *u = vale ? s_ti[h].u : 0; int u_si = vale && s_ti[h].si;      /* mirar mas adentro puede escribir en el mismo sitio */
    for (struct wnode *q = prev_elem(n); q; q = prev_elem(q), k++) { if (match_from(sel, i, q)) { si = 1; break; } if (q == u) { si = u_si; break; } }
    if (s_ti_vez && k > 16) { s_ti[h].s = s; s_ti[h].p = n->parent; s_ti[h].u = n; s_ti[h].amb = s_ambito; s_ti[h].anf = s_anfi; s_ti[h].vez = s_ti_vez; s_ti[h].si = si; }
    return si;
}
static int match_from(const struct wsel *sel, int i, struct wnode *n)
{
    if (!match_simple(&sel->parts[i], n)) return 0;
    if (i == sel->n - 1) return 1;
    uint8_t cb = sel->parts[i].comb;
    struct wnode *q;
    switch (cb) {
    /* de un arbol sombra no se sale: solo hasta su anfitrion, y si el selector lo nombra (:host > x, :host x) */
#define SALE(q) return sel->parts[i + 1].esp & ESP_HOST ? match_from(sel, i + 1, (q)->parent) : 0
    case '>': q = n->parent; if (q && wd_is_shadow_root(q)) SALE(q);
              return q && q->type == WN_ELEM && match_from(sel, i + 1, q);
    case '+': q = prev_elem(n); return q && match_from(sel, i + 1, q);
    case '~': return detras_de(sel, i + 1, n);
    default: for (q = n->parent; q && q->type == WN_ELEM; q = q->parent) { if (wd_is_shadow_root(q)) SALE(q); if (match_from(sel, i + 1, q)) return 1; } return 0;
#undef SALE
    }
}

/* SOMA_152_WEB_FLUIDO: invalidacion selectiva por :hover.
 * Antes, con cualquier regla :hover en la pagina, cada cambio del elemento bajo el puntero recalculaba los estilos y
 * maquetaba el documento entero (decenas de ms en paginas con Bootstrap). Un compuesto con :hover solo puede cambiar su
 * resultado en un nodo cuyo estado hover cambio; si ninguno de esos nodos encaja con el compuesto (sin contar el propio
 * :hover), ninguna regla cambia y no hace falta reestilar. Ante :hover dentro de :not()/:is() se responde "si". */
/* SOMA_972: lo mismo para :active, :focus y :focus-within: que se mira en este momento */
static uint32_t s_mira_pf = PF_HOVER, s_mira_est; static uint16_t s_mira_fl = WNF_HOVER, s_mira_f2;
#define MIRA(s) (((s)->pseudo & s_mira_pf) || ((s)->estado & s_mira_est))
static int hover_nested152(const struct wsimple *s, int depth)
{
    if (!s || depth > 6) return 1;
    if (s->esp && MIRA(s)) return 1;
    if (s->arg) for (int k = 0; k < s->arg->n; k++) if (MIRA(&s->arg->parts[k]) || hover_nested152(&s->arg->parts[k], depth + 1)) return 1;
    for (const struct wlist *l = s->lists; l; l = l->next)
        for (int i = 0; i < l->count; i++) { const struct wsel *hs = l->hsel[i]; for (int k = 0; k < hs->n; k++) if (MIRA(&hs->parts[k]) || hover_nested152(&hs->parts[k], depth + 1)) return 1; }
    return 0;
}
static int on_chain152(struct wnode *chain, struct wnode *n) { for (; chain; chain = chain->parent) if (chain == n) return 1; return 0; }
static int compound_hits152(const struct wsimple *s, struct wnode *a, struct wnode *b)
{
    for (struct wnode *n = a; n; n = n->parent) {
        if (n->type != WN_ELEM || on_chain152(b, n)) continue;    /* solo los nodos cuyo estado hover cambio */
        uint16_t f = n->flags, g = n->f2; n->flags = (uint16_t)(n->flags | s_mira_fl); n->f2 = (uint16_t)(n->f2 | s_mira_f2);
        int m = match_simple(s, n);
        n->flags = f; n->f2 = g;
        if (m) return 1;
    }
    return 0;
}
int wc_hover_affects(struct wcss *c, struct wnode *old_hover, struct wnode *new_hover)
{
    if (!c) return 1;
    if (old_hover == new_hover) return 0;
    cbloom_new_gen152();
    for (int i = 0; i < c->nrules; i++) {
        const struct wsel *sel = c->rules[i]->sel; if (!sel) continue;
        for (int k = 0; k < sel->n; k++) {
            const struct wsimple *s = &sel->parts[k];
            if (hover_nested152(s, 0)) return 1;
            if (!MIRA(s)) continue;
            if (compound_hits152(s, old_hover, new_hover) || compound_hits152(s, new_hover, old_hover)) return 1;
        }
    }
    return 0;
}

/* SOMA_972: que = 1 :active, 2 el foco. 1 si alguna regla puede cambiar al pasar de un nodo a otro */
int wc_cambia_estado(struct wcss *c, int que, struct wnode *v, struct wnode *n)
{
    s_mira_pf = que == 2 ? PF_FOCUS : 0; s_mira_est = que == 2 ? PS_FOCO_D | PS_FOCO_V : PS_ACTIVE; s_mira_fl = que == 2 ? WNF_FOCUS : 0; s_mira_f2 = que == 2 ? F2_FOCO_D | F2_FOCO_V : F2_ACTIVO;
    int r = wc_hover_affects(c, v, n); s_mira_pf = PF_HOVER; s_mira_est = 0; s_mira_fl = WNF_HOVER; s_mira_f2 = 0; return r;
}
/* 1 si alguna regla depende de lo que hay escrito o elegido en un campo */
int wc_mira_valor(struct wcss *c)
{
    if (!c) return 0;
    if (c->val_n == c->nrules + 1) return c->val;
    s_mira_pf = PF_CHECKED; s_mira_est = PS_INVALID | PS_VALID | PS_VACIO | PS_FUERA | PS_DENTRO | PS_MEDIAS | PS_UINV | PS_UVAL; int r = 0;
    for (int i = 0; i < c->nrules && !r; i++) { const struct wsel *l = c->rules[i]->sel; for (int k = 0; l && k < l->n && !r; k++) r = MIRA(&l->parts[k]) || hover_nested152(&l->parts[k], 0); }
    s_mira_pf = PF_HOVER; s_mira_est = 0; c->val_n = c->nrules + 1; c->val = r; return r;
}

/* ============================ hojas ============================ */
static int add_rule_ptr(struct wcss *c, struct wrule *r)
{
    if (c->nrules >= c->cap) {
        int nc = c->cap ? c->cap * 2 : 256;
        struct wrule **nr = (struct wrule **)kmalloc(sizeof(*nr) * (uint32_t)nc); if (!nr) return 0;
        if (c->rules) { memcpy(nr, c->rules, sizeof(*nr) * (uint32_t)c->nrules); kfree(c->rules); }
        c->rules = nr; c->cap = nc;
    }
    c->rules[c->nrules++] = r; return 1;
}

/* SOMA_959_DIAGNOSTICO: sin repetir y con las veces */
#define DIAG_N 200
static struct { char tipo; uint16_t veces; char t[150]; } s_diag[DIAG_N]; static int s_ndiag; static uint32_t s_diag_mas;
static void diag_nota(char tipo, const char *t, uint32_t n)
{
    if ((web_diag_quieto && tipo != 'H') || !n) return;                      /* SOMA_1031: las descargas van a su aire: lo que falla puede llegar mientras el motor mira algo suyo */
    if (tipo == 'C' && t[0] == '-' && n > 1 && t[1] != 'w') return;          /* -moz-, -ms-, -o-: son para otros */
    if (n > sizeof s_diag[0].t - 1) n = sizeof s_diag[0].t - 1;
    for (int i = 0; i < s_ndiag; i++) if (s_diag[i].tipo == tipo && !memcmp(s_diag[i].t, t, n) && !s_diag[i].t[n]) { if (s_diag[i].veces < 65535) s_diag[i].veces++; return; }
    if (s_ndiag >= DIAG_N) { s_diag_mas++; return; }
    s_diag[s_ndiag].tipo = tipo; s_diag[s_ndiag].veces = 1; memcpy(s_diag[s_ndiag].t, t, n); s_diag[s_ndiag].t[n] = 0; s_ndiag++;
}
static uint32_t diag_lee(char *o, uint32_t cap)
{
    static const struct { char tipo; const char *n; } T[] = { { 'E', "Errores" }, { 'A', "APIs que busc\303\263 y no hay" }, { 'C', "CSS que no se conoce" }, { 'H', "Descargas que fallaron" }, { 'V', "Avisos" } };
    struct wb b = {0};
    for (unsigned k = 0; k < sizeof T / sizeof T[0]; k++) {
        int puesto = 0;
        for (int i = 0; i < s_ndiag; i++) if (s_diag[i].tipo == T[k].tipo) {
            if (!puesto++) { wb_add(&b, T[k].n); wb_add(&b, ":\n"); }
            wb_add(&b, "  "); for (const char *c = s_diag[i].t; *c; c++) wb_addc(&b, *c == '\n' ? ' ' : *c);
            if (s_diag[i].veces > 1) { wb_add(&b, " (x"); wb_addint(&b, s_diag[i].veces); wb_add(&b, ")"); }
            wb_add(&b, "\n");
        }
    }
    if (s_diag_mas) { wb_add(&b, "Y "); wb_addint(&b, s_diag_mas); wb_add(&b, " m\303\241s sin apuntar.\n"); }
    if (!s_ndiag) wb_add(&b, "Sin errores ni nada que falte.\n");
    uint32_t n = b.p ? b.len : 0; if (n >= cap) n = cap - 1;
    if (n) memcpy(o, b.p, n);
    o[n] = 0; wb_free(&b); return n;
}
static int s_diag_ya;
void wc_diag_vacia(void) { s_ndiag = 0; s_diag_mas = 0; s_diag_ya = 1; web_diag_hook = diag_nota; web_diag_lee = diag_lee; }   /* SOMA_1030: al empezar a cargar: lo que falle antes de tener el documento es de la pagina nueva */
/* SOMA_1324_NOMBRE: una web que no pide letra sale con la de Chrome (Times); los documentos y las paginas de SOMA, con la suya */
void wc_letra(struct wcss *c, int remates) { c->remates = (uint8_t)(remates != 0); }
struct wcss *wc_new(struct wdoc *d)
{
    if (!s_diag_ya) { s_ndiag = 0; s_diag_mas = 0; } s_diag_ya = 0; web_diag_hook = diag_nota; web_diag_lee = diag_lee;
    struct wcss *c = (struct wcss *)kmalloc(sizeof(*c)); if (!c) return 0;
    memset(c, 0, sizeof(*c)); c->d = d;
    c->match_cap = 1024; c->match = (struct wrule **)kmalloc(sizeof(struct wrule *) * 1024);
    c->scratch = (char *)kmalloc(WC_SCR);
    if (!c->match || !c->scratch) { wc_free(c); return 0; }
    return c;
}
static void vcache_clear152(void); static struct wpreg **s_preg;
static void inc_libera(struct wincr *I);                                 /* web_incr.inc */
void wc_free(struct wcss *c)
{
    if (!c) return;
    vcache_clear152();
    if (c->vtab) kfree(c->vtab);
    if (c->inc) inc_libera(c->inc);
    if (c->sec0) kfree(c->sec0);
    if (c->sec1) kfree(c->sec1);
    if (c->stab) kfree(c->stab);
    if (c->stab_key) kfree(c->stab_key);
    if (c->rules) kfree(c->rules);
    if (c->ambs) kfree(c->ambs);
    if (c->par) kfree(c->par);
    if (c->amb_ord) kfree(c->amb_ord);
    if (c->amb_nr) kfree(c->amb_nr);
    if (c->match) kfree(c->match);
    if (c->mq) kfree(c->mq);
    if (c->capas) kfree(c->capas);
    s_preg = 0;
    if (c->scratch) kfree(c->scratch);
    if (c->imports) kfree(c->imports);
    kfree(c);
}

static const char *skip_to_block_end(const char *p, const char *e)   /* p apunta tras '{'; devuelve el '}' que cierra */
{
    int d = 1;
    while (p < e) {
        if (*p == '\\' && p + 1 < e) { p += 2; continue; }   /* SOMA_992: .list-\['x'\] */
        if (*p == '"' || *p == '\'') { char q = *p++; while (p < e && *p != q && *p != '\n') { if (*p == '\\') p++; p++; } if (p < e) p++; continue; }
        if (*p == '{') d++;
        else if (*p == '}') { d--; if (!d) return p; }
        p++;
    }
    return e;
}

static int parse_decls(struct wcss *c, const char *s, const char *e, struct wdecl *out, int max)
{
    int n = 0; const char *p = s;
    while (p < e && n < max) {
        while (p < e && (wu_isspace(*p) || *p == ';')) p++;
        if (p >= e) break;
        const char *ns = p; while (p < e && *p != ':' && *p != ';') p++;
        if (p >= e || *p != ':') { while (p < e && *p != ';') p++; continue; }
        const char *ne = p; while (ne > ns && wu_isspace(ne[-1])) ne--;
        p++;
        const char *vs = p; int depth = 0;
        while (p < e) {
            if (*p == '\\' && p + 1 < e) { p += 2; continue; }   /* SOMA_992: .list-\['x'\] */
            if (*p == '"' || *p == '\'') { char q = *p++; while (p < e && *p != q && *p != '\n') { if (*p == '\\') p++; p++; } if (p < e) p++; continue; }
            if (*p == '(') depth++; else if (*p == ')') { if (depth) depth--; }
            else if (*p == ';' && !depth) break;
            p++;
        }
        const char *ve = p; while (ve > vs && wu_isspace(ve[-1])) ve--;
        int imp = 0;
        if (ve - vs >= 10) { const char *b = ve - 1; while (b > vs && wu_isspace(*b)) b--; if (b - vs >= 8 && wu_strnieq(b - 8, "important", 9)) { const char *q = b - 9; while (q > vs && wu_isspace(*q)) q--; if (*q == '!') { imp = 1; ve = q; while (ve > vs && wu_isspace(ve[-1])) ve--; } } }
        int pid = prop_id(ns, (uint32_t)(ne - ns));
        if (!pid) { if (web_diag_hook) web_diag_hook('C', ns, (uint32_t)(ne - ns)); continue; }   /* SOMA_959_DIAGNOSTICO */
        out[n].prop = (uint16_t)pid; out[n].imp = (uint8_t)imp; out[n].val = vs; out[n].vlen = (uint16_t)(ve - vs > 65000 ? 65000 : ve - vs);
        out[n].name = pid == PR_CUSTOM ? ns : 0; out[n].nlen = (uint16_t)(ne - ns);
        c = c; n++;
    }
    return n;
}

#include "web_media.inc"   /* SOMA_962_VISTA */
#include "web_capasl.inc"   /* SOMA_966_HOJAS */

static void add_import(struct wcss *c, const char *u, uint32_t n, const char *cola, uint32_t nc0)
{
    if (c->nimp >= c->cimp) {
        int nc = c->cimp ? c->cimp * 2 : 8; char **ni = (char **)kmalloc(sizeof(char *) * (uint32_t)nc); if (!ni) return;
        if (c->imports) { memcpy(ni, c->imports, sizeof(char *) * (uint32_t)c->nimp); kfree(c->imports); }
        c->imports = ni; c->cimp = nc;
    }
    char *g = (char *)wa_alloc(&c->d->ar, n + nc0 + 4); if (!g) return;         /* SOMA_986: delante, de que hoja es */
    g[0] = (char)c->amb_act; g[1] = (char)(c->amb_act >> 8); memcpy(g + 2, u, n); g[n + 2] = 0; memcpy(g + n + 3, cola, nc0); g[n + nc0 + 3] = 0; c->imports[c->nimp++] = g + 2;
}
const char *wc_mira_import(const struct wcss *c, int i) { return i >= 0 && c->imp_next + i < c->nimp ? c->imports[c->imp_next + i] : 0; }      /* los que faltan por traer; detras de la direccion y un cero, la cola */
const char *wc_next_import(struct wcss *c)
{
    c->trae_act = 0; if (c->imp_next >= c->nimp) return 0;
    const char *u = c->imports[c->imp_next++]; if (!u) return "";
    c->amb_act = (uint16_t)((uint8_t)u[-2] | (uint8_t)u[-1] << 8); c->trae_act = 1; return u;   /* SOMA_986: sus reglas son de la hoja que la pide, y van antes que las de ella */
}

/* SOMA_348_FUENTES_WEB: @font-face { font-family; src; font-weight; font-style; unicode-range }. Se guarda la primera url() de
 * src en un formato que SOMA convierte (woff2, woff, truetype, opentype con contornos TrueType); las local(), eot y svg no. */
static int ff_isx348(int c) { return wu_isdigit(c) || (wu_lower(c) >= 'a' && wu_lower(c) <= 'f'); }
static int ff_fmt_ok(const char *f, uint32_t n)
{
    char b[48]; if (n >= sizeof b) n = sizeof b - 1;
    for (uint32_t i = 0; i < n; i++) b[i] = (char)wu_lower(f[i]);
    b[n] = 0;
    if (wu_find(b, "embedded") || wu_find(b, "svg")) return 0;
    return wu_find(b, "woff") || wu_find(b, "truetype") || wu_find(b, "opentype") || wu_find(b, "ttf");
}
static int ff_ext_ok(const char *u, uint32_t n)
{
    uint32_t e = 0; while (e < n && u[e] != '?' && u[e] != '#') e++;
    const char *ext[] = { ".woff2", ".woff", ".ttf", ".otf" };
    for (int i = 0; i < 4; i++) { uint32_t l = wu_strlen(ext[i]); if (e >= l && wu_strnieq(u + e - l, ext[i], l)) return 1; }
    return 0;
}
/* la primera de una lista de src que se sabe leer; *pq se queda detras de ella */
static int ff_src(const char **pq, const char *qe, const char **url, uint32_t *urll)
{
    const char *q = *pq; int hay = 0;
    while (q < qe && !hay) {
        const char *it0 = q; int d2 = 0;
        while (q < qe && (d2 || *q != ',')) { if (*q == '(') d2++; else if (*q == ')') { if (d2) d2--; } else if (*q == '"' || *q == '\'') { char qq = *q++; while (q < qe && *q != qq) q++; } if (q < qe) q++; }
        const char *it1 = q; if (q < qe) q++;
        while (it0 < it1 && wu_isspace(*it0)) it0++;
        if (it1 - it0 < 5 || !wu_strnieq(it0, "url(", 4)) continue;
        const char *u = it0 + 4; while (u < it1 && wu_isspace(*u)) u++;
        char uq = (*u == '"' || *u == '\'') ? *u++ : 0; const char *us = u;
        while (u < it1 && (uq ? *u != uq : *u != ')')) u++;
        uint32_t ul = (uint32_t)(u - us);
        const char *fm = 0; uint32_t fml = 0;
        for (const char *f = u; f + 7 < it1; f++) if (wu_strnieq(f, "format(", 7)) { fm = f + 7; const char *fe = fm; while (fe < it1 && *fe != ')') fe++; fml = (uint32_t)(fe - fm); break; }
        if (ul && (fm ? ff_fmt_ok(fm, fml) : ff_ext_ok(us, ul) || wu_strnieq(us, "data:", 5))) { *url = us; *urll = ul; hay = 1; }
    }
    *pq = q; return hay;
}
int wc_fuente_otra(struct wcss *c, struct wcfont *f)
{
    const char *u, *q = f->resto; uint32_t l; if (!q) return 0;
    if (!ff_src(&q, q + wu_strlen(q), &u, &l)) { f->resto = 0; return 0; }
    const char *n = wa_strndup(&c->d->ar, u, l); f->resto = *q ? q : 0; if (!n) return 0;
    f->url = n; return 1;
}
static void parse_font_face(struct wcss *c, const char *s, const char *e)
{
    const char *resto = 0; uint32_t restol = 0;
    if (c->nfont >= WC_MAXFONT) return;
    char fam[48]; fam[0] = 0; const char *url = 0, *rg = 0; uint32_t urll = 0, rgl = 0; int w0 = 400, w1 = 400, it = 0, latin = 1, aw = 1;
    const char *p = s;
    while (p < e) {
        while (p < e && (wu_isspace(*p) || *p == ';')) p++;
        const char *ns = p; while (p < e && *p != ':' && *p != ';') p++;
        if (p >= e || *p != ':') { while (p < e && *p != ';') p++; continue; }
        uint32_t nl = (uint32_t)(p - ns); while (nl && wu_isspace(ns[nl - 1])) nl--;
        p++; while (p < e && wu_isspace(*p)) p++;
        const char *vs = p; int dd = 0;
        while (p < e && (dd || *p != ';')) { if (*p == '(') dd++; else if (*p == ')') { if (dd) dd--; } else if (*p == '"' || *p == '\'') { char q = *p++; while (p < e && *p != q) p++; } p++; }
        uint32_t vl = (uint32_t)(p - vs); while (vl && wu_isspace(vs[vl - 1])) vl--;
        if (is_kw(ns, nl, "font-family")) {
            const char *a = vs, *b = vs + vl; if (a < b && (*a == '"' || *a == '\'')) { a++; if (b > a && (b[-1] == '"' || b[-1] == '\'')) b--; }
            uint32_t l = (uint32_t)(b - a); if (l >= sizeof fam) l = sizeof fam - 1;
            memcpy(fam, a, l); fam[l] = 0;
        } else if (is_kw(ns, nl, "src")) {
            const char *q = vs, *qe = vs + vl;
            if (ff_src(&q, qe, &url, &urll)) { resto = q; restol = (uint32_t)(qe - q); }
        } else if (is_kw(ns, nl, "font-weight")) {
            aw = is_kw(vs, vl, "auto"); if (aw) continue;
            if (is_kw(vs, vl, "bold")) w0 = w1 = 700;
            else if (is_kw(vs, vl, "normal")) w0 = w1 = 400;
            else { w0 = wu_atoi(vs); const char *sp = vs; while (sp < vs + vl && !wu_isspace(*sp)) sp++; w1 = sp < vs + vl ? wu_atoi(sp + 1) : w0; if (w0 <= 0) w0 = 400; if (w1 < w0) w1 = w0; }
        } else if (is_kw(ns, nl, "font-style")) {
            it = (vl >= 6 && (wu_strnieq(vs, "italic", 6) || wu_strnieq(vs, "oblique", 7))) ? 1 : 0;
        } else if (is_kw(ns, nl, "unicode-range")) {   /* SOMA_998: con comodines (u+00??) tambien */
            /* Google Fonts parte cada familia por escrituras: se carga la que cubre el latin basico (A-z) */
            rg = vs; rgl = vl; char *t = (char *)kmalloc(vl + 1); if (t) { memcpy(t, vs, vl); t[vl] = 0; latin = wc_rango_tiene(t, 'A') && wc_rango_tiene(t, 'z'); kfree(t); }
        }
    }
    if (!fam[0] || !url) return;
    int fi = -1; for (int i = 0; i < c->nfam; i++) if (wu_strieq(c->fams[i], fam)) { fi = i; break; }
    if (fi < 0) { if (c->nfam >= WC_MAXFAM) return; fi = c->nfam++; wu_copy(c->fams[fi], fam, sizeof c->fams[fi]); }
    for (int i = 0; i < c->nfont; i++) { struct wcfont *q = &c->fonts[i]; if (q->fam == fi && q->w0 == w0 && q->w1 == w1 && q->italic == it && !q->rango == !rg && wu_strlen(q->url) == urll && !memcmp(q->url, url, urll) && (!rg || (wu_strlen(q->rango) == rgl && !memcmp(q->rango, rg, rgl))) && q->amb && !wc_amb_viva(c, q->amb)) { q->amb = c->amb_act; return; } }   /* la misma hoja, leida otra vez */
    struct wcfont *f = &c->fonts[c->nfont++]; memset(f, 0, sizeof *f);
    f->url = wa_strndup(&c->d->ar, url, urll); f->fam = (uint8_t)fi; f->w0 = (int16_t)w0; f->w1 = (int16_t)w1; f->italic = (uint8_t)it; f->latin = (uint8_t)latin; f->autow = (uint8_t)aw; f->amb = c->amb_act; f->rango = rg ? wa_strndup(&c->d->ar, rg, rgl) : 0; memset(c->fcache, 0, sizeof c->fcache);
    f->resto = restol ? wa_strndup(&c->d->ar, resto, restol) : 0;
    if (!f->url) c->nfont--;
}
int wc_fuente_pon(struct wcss *c, const char *txt)
{
    int n = c->nfont, a = c->amb_act, nf = c->nfam; c->amb_act = 0; parse_font_face(c, txt, txt + wu_strlen(txt)); c->amb_act = a;
    if (c->nfam != nf && !c->inc_todo) c->inc_todo = 9;                   /* SOMA_1123: una familia nueva: los elementos que ya la nombraban no la tenian apuntada */
    if (c->nfont == n) return -1;
    c->fonts[n].oculta = c->fonts[n].suelta = 1; return n;
}
int wc_fuente_vale(struct wcss *c, int i, const char **fam)
{
    const struct wcfont *f = &c->fonts[i]; const struct wambr *doc = c->ambs && c->amb_ord ? amb_en(c, c->d->root) : 0; *fam = c->fams[f->fam];
    return f->suelta ? 3 : f->amb && doc && !(doc->b[f->amb >> 5] >> (f->amb & 31) & 1) ? 2 : 1;
}
struct wcfont *wc_fonts(struct wcss *c, int *n) { if (n) *n = c ? c->nfont : 0; return c ? c->fonts : 0; }
/* SOMA_995: esta el signo cp en un unicode-range? */
int wc_rango_tiene(const char *r, uint32_t cp)
{
    if (!r) return 1;
    while (*r) {
        while (*r && *r != 'U' && *r != 'u') r++;
        if (!*r || r[1] != '+') break;
        r += 2; uint32_t lo = 0, hi = 0;
        while (ff_isx348(*r) || *r == '?') { lo = lo * 16 + (*r == '?' ? 0 : (uint32_t)wu_hexval(*r)); hi = hi * 16 + (*r == '?' ? 15 : (uint32_t)wu_hexval(*r)); r++; }
        if (*r == '-') { r++; hi = 0; while (ff_isx348(*r)) hi = hi * 16 + (uint32_t)wu_hexval(*r++); }
        if (cp >= lo && cp <= hi) return 1;
    }
    return 0;
}
/* lo lejos que queda el grosor w de una cara que va de a a b (CSS Fonts 4): entre 400 y 500 se busca primero hacia 500, luego mas fina y luego mas gruesa;
 * por debajo, mas fina primero; por encima, mas gruesa primero */
static int peso_lejos(int w, int a, int b)
{
    if (w >= a && w <= b) return 0;
    if (w >= 400 && w <= 500) return a > w && a <= 500 ? a - w : b < w ? 1000 + w - b : 2000 + a - w;
    if (w < 400) return b < w ? w - b : 1000 + a - w;
    return a > w ? a - w : 1000 + w - b;
}
int (*wc_instancia)(const struct wcss *c, const struct wcfont *f, const struct wstyle *st);
const char *wc_ftexto(const struct wcss *c, int i) { return i > 0 && i <= c->nfvar ? c->fvars[i - 1] : 0; }
const char *wc_ffam(const struct wcss *c, const struct wstyle *st) { return st->ffam > 0 && st->ffam <= c->nffam ? c->ffams[st->ffam - 1] : 0; }
const char *wc_fvar(const struct wcss *c, const struct wstyle *st) { return st->fvar && st->fvar <= c->nfvar ? c->fvars[st->fvar - 1] : 0; }
/* SOMA_348_FUENTES_WEB: la @font-face de la familia que mejor casa con grosor y cursiva (CSS Fonts 4: cursiva primero, luego el grosor; solo las
 * que cubren el latin). Marca want para que la pagina la pida; devuelve la cara si ya esta. SOMA_995: con las variables, la de su grosor justo. */
int (*wc_rasgos)(const uint32_t *tag, const uint8_t *v, int n);            /* wf_rasgos: lo pone web_page.c */
/* SOMA_996: el juego de rasgos de un estilo: lo de font-variant, lo de font-kerning y, con mas peso, lo de font-feature-settings */
static void rasgos_fija(struct wcss *c, struct wstyle *st)
{
#define RG(s) ((uint32_t)(s)[0] << 24 | (uint32_t)(s)[1] << 16 | (uint32_t)(s)[2] << 8 | (uint32_t)(s)[3])
    st->fras = 0; if (!(st->frasg | st->fr_num | st->fr_lig | st->fr_caps | st->fr_kern | (st->letter_sp != 0)) || !wc_rasgos) return;
    uint32_t t[24]; uint8_t v[24]; int n = 0;
#define PON(s, x) do { if (n < 12) { t[n] = RG(s); v[n++] = (uint8_t)(x); } } while (0)
    static const char NU[8][5] = { "lnum", "onum", "pnum", "tnum", "frac", "afrc", "ordn", "zero" }, CA[6][5] = { "smcp", "c2sc", "pcap", "c2pc", "unic", "titl" };
    if (st->letter_sp || (st->fr_lig & 1)) { PON("liga", 0); PON("clig", 0); }
    if (st->letter_sp) PON("calt", 0);
    if (st->fr_lig & 2) PON("dlig", 1);
    if (st->fr_lig & 4) PON("hlig", 1);
    if (st->fr_lig & 8) PON("calt", 0);
    if (st->fr_kern) PON("kern", 0);
    for (int i = 0; i < 8; i++) if (st->fr_num >> i & 1) PON(NU[i], 1);
    for (int i = 0; i < 6; i++) if (st->fr_caps >> i & 1) PON(CA[i], 1);
    for (const char *p = st->frasg && st->frasg <= c->nfvar ? c->fvars[st->frasg - 1] : ""; *p && n < 12;) {      /* "tnum", "ss01" 1, "liga" off */
        while (*p && *p != '"' && *p != '\'') p++;
        if (!*p || !p[1] || !p[2] || !p[3] || !p[4] || p[5] != *p) break;
        uint32_t g = RG(p + 1); p += 6; while (wu_isspace(*p)) p++;
        t[n] = g; v[n++] = wu_isdigit(*p) ? (uint8_t)wu_atoi(p) : !(p[0] == 'o' && p[1] == 'f'); while (*p && *p != ',') p++;
    }
#undef PON
#undef RG
    st->fras = (uint8_t)wc_rasgos(t, v, n);
}
static void font_resolve(struct wcss *c, struct wstyle *st)
{
    st->wface = 0; st->bold = st->peso > 500; rasgos_fija(c, st);          /* SOMA_1038: la negrita, desde el peso: si no, se heredaba la de la cara del padre */
    if (!st->wfam || !c->nfont) return;
    uint32_t k0 = (uint32_t)st->peso << 16 | (uint16_t)st->font_px, k1 = (uint32_t)(uint16_t)st->fancho << 16 | (uint32_t)st->fvar << 8 | (uint32_t)(st->italic ? 2 : 0) | st->fopt, h = ((k0 ^ k1 * 31u ^ st->wfam) * 2654435761u) >> 26;
    if (c->fcache[h].fam == st->wfam && c->fcache[h].k0 == k0 && c->fcache[h].k1 == k1) { st->wface = c->fcache[h].cara; if (st->wface) st->bold = c->fcache[h].neg; return; }
    int best = -1, bs = 0x7FFFFFFF; const struct wambr *doc = c->ambs && c->amb_ord ? amb_en(c, c->d->root) : 0;
    for (int i = 0; i < c->nfont; i++) {
        struct wcfont *f = &c->fonts[i]; if (f->fam + 1 != st->wfam || (f->state == 3 && !f->nada) || f->oculta) continue;
        if (f->amb && doc && !(doc->b[f->amb >> 5] >> (f->amb & 31) & 1)) continue;      /* SOMA_1008: las de hojas del documento; las de un arbol sombra no cuentan, como en los navegadores (renfe.com) */
        int sc = ((f->italic != (st->italic ? 1 : 0)) ? 10000 : 0) + peso_lejos(st->peso, f->w0, f->w1);
        if (!f->latin) sc += 100000;
        if (sc <= bs) { bs = sc; best = i; }                              /* a igualdad, la ultima (la que manda en la hoja) */
    }
    if (best < 0) return;
    struct wcfont *f = &c->fonts[best]; f->want = 1;
    if (f->state != 2) return;                                           /* SOMA_1122: si la que toca no existe (404), la letra de detras: no otra mas gorda de la misma familia (theguardian.com) */
    st->wface = wc_instancia ? (uint8_t)wc_instancia(c, f, st) : f->face;
    st->bold = st->peso >= 600 && f->w1 < 600;                            /* solo se engorda la que no llega a negrita */
    c->fcache[h].k0 = k0; c->fcache[h].k1 = k1; c->fcache[h].fam = st->wfam; c->fcache[h].cara = st->wface; c->fcache[h].neg = st->bold;
}
int wc_cara(struct wcss *c, const char *fam, int peso, int cursiva, int px)
{
    static struct wstyle t; if (!c || !c->nfont) return 0;
    memset(&t, 0, sizeof t); t.peso = (int16_t)peso; t.italic = cursiva != 0; t.font_px = (int16_t)px; t.fancho = 1000; t.wfam = (uint8_t)web_family(c, fam, wu_strlen(fam)); font_resolve(c, &t); return t.wface | (t.wface && t.bold ? 0x100 : 0);
}
/* ---------------------------------------------------------------- SOMA_530_CSS: @supports y CSS.supports */
static int sup_decl(struct wcss *c, const char *ps, const char *pe, const char *vs, const char *ve)
{
    (void)c;
    while (ps < pe && wu_isspace(*ps)) ps++;
    while (pe > ps && wu_isspace(pe[-1])) pe--;
    while (vs < ve && wu_isspace(*vs)) vs++;
    while (ve > vs && wu_isspace(ve[-1])) ve--;
    if (pe <= ps || ve <= vs) return 0;
    if (pe - ps > 2 && ps[0] == '-' && ps[1] == '-') return 1;                     /* propiedades propias: siempre */
    int pid = prop_id(ps, (uint32_t)(pe - ps)); if (!pid) return 0;
    uint32_t vl = (uint32_t)(ve - vs);
    if (pid == PR_DISPLAY) {                                                         /* lo que la maquetacion sabe hacer */
        static const char *const D[] = { "none", "block", "inline", "inline-block", "flex", "inline-flex", "grid", "inline-grid", "table", "table-row", "table-cell",
            "inline-table", "list-item", "contents", "flow-root", "table-caption", "table-row-group", "table-header-group", "table-footer-group", "table-column", "table-column-group", 0 };
        for (int i = 0; D[i]; i++) if (is_kw(vs, vl, D[i])) return 1;
        return 0;
    }
    if (pid == PR_POSITION) return is_kw(vs, vl, "static") || is_kw(vs, vl, "relative") || is_kw(vs, vl, "absolute") || is_kw(vs, vl, "fixed") || is_kw(vs, vl, "sticky") || is_kw(vs, vl, "-webkit-sticky");
    for (uint32_t i = 0; i + 7 <= vl; i++) if (wu_strnieq(vs + i, "masonry", 7) || (wu_strnieq(vs + i, "subgrid", 7) && pid != PR_GRID_TEMPLATE_COLUMNS && pid != PR_GRID_TEMPLATE_ROWS)) return 0;   /* aun no */
    for (uint32_t i = 0; i + 4 <= vl; i++) if (wu_strnieq(vs + i, "var(", 4)) return 1;
    if (wc_css_vale_h && !wc_css_vale_h(ps, (uint32_t)(pe - ps), vs, vl)) return 0;                      /* SOMA_1003 */
    return k_en("inherit initial unset revert revert-layer", vs, vl) >= 0 || valor_vale(pid, vs, vl);     /* SOMA_1000 */
}
static int sup_cond(struct wcss *c, const char *p, const char *e, int depth);
/* una condicion entre parentesis (p apunta a '(' o a "selector(") ; avanza *pp */
static int sup_parens(struct wcss *c, const char **pp, const char *e, int depth)
{
    const char *p = *pp;
    int esf = 0;
    if (wu_startsi(p, "selector(")) { esf = 1; p += 8; }
    else if (wu_startsi(p, "font-tech(") || wu_startsi(p, "font-format(")) { esf = 2; while (p < e && *p != '(') p++; }
    if (p >= e || *p != '(') { *pp = e; return 0; }
    const char *a = p + 1; int d = 1; p++;
    while (p < e && d) { if (*p == '(') d++; else if (*p == ')') d--; else if (*p == '"' || *p == '\'') { char q = *p++; while (p < e && *p != q) p++; } if (d) p++; }
    const char *b = p; if (p < e) p++;
    *pp = p;
    if (esf == 1 && b - a == 1 && *a == '&') return 1;      /* SOMA_1319: asi preguntan si hay reglas anidadas */
    if (esf == 1) { if (!sv_lista(a, b, 0)) return 0; struct wsel *sl = compile_selector(c, a, (uint32_t)(b - a)); return sl != 0; }
    if (esf == 2) return 1;
    const char *q = a; while (q < b && wu_isspace(*q)) q++;
    if (q < b && *q == '(') return sup_cond(c, q, b, depth + 1);
    if (b - q >= 4 && wu_strnieq(q, "not", 3) && (wu_isspace(q[3]) || q[3] == '(')) return sup_cond(c, q, b, depth + 1);
    const char *col = q; int dd = 0; while (col < b && (*col != ':' || dd)) { if (*col == '(') dd++; else if (*col == ')') dd--; col++; }
    if (col >= b) return 0;
    return sup_decl(c, q, col, col + 1, b);
}
static int sup_cond(struct wcss *c, const char *p, const char *e, int depth)
{
    if (depth > 8) return 0;
    while (p < e && wu_isspace(*p)) p++;
    if (e - p >= 4 && wu_strnieq(p, "not", 3) && (wu_isspace(p[3]) || p[3] == '(')) { p += 3; while (p < e && wu_isspace(*p)) p++; return !sup_parens(c, &p, e, depth); }
    int r = sup_parens(c, &p, e, depth), modo = 0;      /* 1 and, 2 or */
    for (;;) {
        while (p < e && wu_isspace(*p)) p++;
        if (p >= e) break;
        if (e - p >= 3 && wu_strnieq(p, "and", 3)) { modo = 1; p += 3; }
        else if (e - p >= 2 && wu_strnieq(p, "or", 2)) { modo = 2; p += 2; }
        else return 0;
        while (p < e && wu_isspace(*p)) p++;
        int x = sup_parens(c, &p, e, depth);
        r = modo == 1 ? (r && x) : (r || x);
    }
    return r;
}
int wc_supports(struct wcss *c, const char *a, uint32_t an, const char *b, uint32_t bn)
{
    if (!a) return 0;
    if (b) return sup_decl(c, a, a + an, b, b + bn);
    const char *p = a, *e = a + an; while (p < e && wu_isspace(*p)) p++;
    if (p < e && *p != '(' && !wu_startsi(p, "not") && !wu_startsi(p, "selector(") && !wu_startsi(p, "font-")) {   /* "display: flex": como si llevara parentesis (Chrome) */
        const char *col = p; while (col < e && *col != ':') col++;
        return col < e ? sup_decl(c, p, col, col + 1, e) : 0;
    }
    return c ? sup_cond(c, a, a + an, 0) : 0;
}

/* ---------------------------------------------------------------- SOMA_530_CSS: CSS anidado */
static void parse_rules(struct wcss *c, const char *s, const char *e, int origin, int mq, int depth);
/* hay un bloque { } dentro (a profundidad 0, fuera de cadenas) */
static int tiene_bloque(const char *p, const char *e)
{
    while (p < e) {
        if (*p == '\\' && p + 1 < e) { p += 2; continue; }   /* SOMA_992: .list-\['x'\] */
        if (*p == '"' || *p == '\'') { char q = *p++; while (p < e && *p != q && *p != '\n') { if (*p == '\\') p++; p++; } if (p < e) p++; continue; }
        if (*p == '{') return 1;
        p++;
    }
    return 0;
}
struct nbuf { char *p; uint32_t n, cap; int err; };
static void nb_pon(struct wcss *c, struct nbuf *b, const char *s, uint32_t n)
{
    if (b->err) return;
    if (b->n + n + 1 > b->cap) {
        uint32_t nc = b->cap ? b->cap * 2 : 1024; while (nc < b->n + n + 1) nc *= 2;
        if (nc > (1u << 20)) { b->err = 1; return; }
        char *q = (char *)wa_alloc(&c->d->ar, nc); if (!q) { b->err = 1; return; }
        if (b->n) memcpy(q, b->p, b->n);
        b->p = q; b->cap = nc;
    }
    memcpy(b->p + b->n, s, n); b->n += n; b->p[b->n] = 0;
}
/* siguiente elemento de una lista separada por comas (fuera de parentesis y corchetes); recortado */
static int sig_coma(const char **pp, const char *e, const char **is, const char **ie)
{
    const char *p = *pp; while (p < e && (wu_isspace(*p) || *p == ',')) p++;
    if (p >= e) return 0;
    const char *a = p; int d = 0;
    while (p < e && !(*p == ',' && !d)) { if (*p == '(' || *p == '[') d++; else if (*p == ')' || *p == ']') { if (d) d--; } p++; }
    const char *b = p; while (b > a && wu_isspace(b[-1])) b--;
    *is = a; *ie = b; *pp = p; return b > a;
}
static int dos_puntos2(const char *a, const char *b) { for (; a + 1 < b; a++) if (a[0] == ':' && a[1] == ':') return 1; return 0; }
/* selectores de una regla anidada: cada "&" es el padre; sin "&", "padre hijo". Todas las combinaciones, separadas por comas */
static void combina(struct wcss *c, struct nbuf *o, const char *ps, const char *pe, const char *ns, const char *ne)
{
    const char *np = ns, *a, *b; int prim = 1;
    while (sig_coma(&np, ne, &a, &b)) {
        int amp = 0; for (const char *t = a; t < b; t++) if (*t == '&') amp = 1;
        const char *pp = ps, *x, *y;
        while (sig_coma(&pp, pe, &x, &y)) {
            if (!prim) nb_pon(c, o, ",", 1);
            prim = 0;
            if (amp) { for (const char *t = a; t < b; t++) { if (*t == '&') nb_pon(c, o, x, (uint32_t)(y - x)); else nb_pon(c, o, t, 1); } }
            else { nb_pon(c, o, x, (uint32_t)(y - x)); nb_pon(c, o, " ", 1); nb_pon(c, o, a, (uint32_t)(b - a)); }
            if (c->lim_n && !dos_puntos2(a, b)) nb_pon(c, o, c->lim, c->lim_n);
        }
    }
}
/* regla con reglas dentro: las declaraciones propias van como una regla normal, y cada regla de dentro con su selector combinado */
static void regla_anidada(struct wcss *c, const char *ss, const char *se, const char *bs, const char *be, int origin, int mq, int depth)
{
    if (depth > 8) return;
    while (ss < se && wu_isspace(*ss)) ss++;
    while (se > ss && wu_isspace(se[-1])) se--;
    struct nbuf decl = { 0 }; nb_pon(c, &decl, ss, (uint32_t)(se - ss)); nb_pon(c, &decl, "{", 1);
    uint32_t decl0 = decl.n;
    struct { const char *ss, *se, *bs, *be; int at; } hijos[32]; int nh = 0;
    const char *p = bs;
    while (p < be) {
        while (p < be && (wu_isspace(*p) || *p == ';')) p++;
        if (p >= be) break;
        const char *ini = p; int d = 0;
        while (p < be && !((*p == ';' || *p == '{') && !d)) {
            if (*p == '\\' && p + 1 < be) { p += 2; continue; }   /* SOMA_992: .list-\['x'\] */
            if (*p == '"' || *p == '\'') { char q = *p++; while (p < be && *p != q && *p != '\n') { if (*p == '\\') p++; p++; } if (p < be) p++; continue; }
            if (*p == '(' || *p == '[') d++; else if ((*p == ')' || *p == ']') && d) d--;
            p++;
        }
        if (p < be && *p == '{') {
            const char *hb = p + 1, *he = skip_to_block_end(hb, be);
            if (nh < 32) { hijos[nh].ss = ini; hijos[nh].se = p; hijos[nh].bs = hb; hijos[nh].be = he; hijos[nh].at = *ini == '@'; nh++; }
            p = he < be ? he + 1 : be;
        } else { nb_pon(c, &decl, ini, (uint32_t)(p - ini)); nb_pon(c, &decl, ";", 1); if (p < be) p++; }
    }
    if (decl.n > decl0 && !decl.err) { nb_pon(c, &decl, "}", 1); if (!decl.err) parse_rules(c, decl.p, decl.p + decl.n, origin, mq, depth + 1); }
    for (int i = 0; i < nh; i++) {
        struct nbuf o = { 0 };
        if (hijos[i].at) {                              /* @media (...) { decl } dentro: el mismo selector, con esa condicion */
            const char *ns = hijos[i].ss + 1, *q = ns; while (q < hijos[i].se && (wu_isalpha(*q) || *q == '-')) q++;
            uint32_t nl = (uint32_t)(q - ns);
            nb_pon(c, &o, ss, (uint32_t)(se - ss)); nb_pon(c, &o, "{", 1); nb_pon(c, &o, hijos[i].bs, (uint32_t)(hijos[i].be - hijos[i].bs)); nb_pon(c, &o, "}", 1);
            if (o.err) continue;
            if (nl == 5 && wu_strnieq(ns, "media", 5)) {
                parse_rules(c, o.p, o.p + o.n, origin, mq_pon(c, q, (uint32_t)(hijos[i].se - q), mq, 0), depth + 1);
            } else if (nl == 9 && wu_strnieq(ns, "container", 9)) { parse_rules(c, o.p, o.p + o.n, origin, mq_pon(c, q, (uint32_t)(hijos[i].se - q), mq, 1), depth + 1);
            } else if (nl == 14 && wu_strnieq(ns, "starting-style", 14)) { c->ini++; parse_rules(c, o.p, o.p + o.n, origin, mq, depth + 1); c->ini--;
            } else if (nl == 8 && wu_strnieq(ns, "supports", 8)) { if (sup_cond(c, q, hijos[i].se, 0)) parse_rules(c, o.p, o.p + o.n, origin, mq, depth + 1); }
            else if (nl == 5 && wu_strnieq(ns, "layer", 5)) { int a = c->capa_act; c->capa_act = capa_pon(c, q, (uint32_t)(hijos[i].se - q), a); parse_rules(c, o.p, o.p + o.n, origin, mq, depth + 1); c->capa_act = a; }
            continue;
        }
        combina(c, &o, ss, se, hijos[i].ss, hijos[i].se);
        nb_pon(c, &o, "{", 1); nb_pon(c, &o, hijos[i].bs, (uint32_t)(hijos[i].be - hijos[i].bs)); nb_pon(c, &o, "}", 1);
        if (!o.err) parse_rules(c, o.p, o.p + o.n, origin, mq, depth + 1);
    }
}

/* SOMA_1319: @scope (raiz) to (limite) { reglas }: como reglas anidadas en :where(raiz), con ":scope" en vez de "&"; lo de dentro del limite se quita con :not() */
static void regla_scope(struct wcss *c, const char *p, const char *pe, const char *bs, const char *be, int origin, int mq, int depth)
{
    const char *r[2][2] = { { 0, 0 }, { 0, 0 } };
    for (int k = 0; k < 2; k++) {
        while (p < pe && *p != '(') { if (k && !wu_isspace(*p) && wu_lower(*p) != 't' && wu_lower(*p) != 'o') return; p++; }
        if (p >= pe) break;
        r[k][0] = ++p; int d = 1; while (p < pe && d) { if (*p == '(') d++; else if (*p == ')') d--; if (d) p++; }
        r[k][1] = p; if (p < pe) p++;
    }
    if (!r[0][0]) return;                                               /* sin raiz: la de la hoja que esta dentro de un elemento; no se admite */
    struct nbuf s = { 0 }, b = { 0 }, l = { 0 };
    nb_pon(c, &s, ":where(", 7); nb_pon(c, &s, r[0][0], (uint32_t)(r[0][1] - r[0][0])); nb_pon(c, &s, ")", 1);
    for (const char *t = bs; t < be; ) { if (*t == ':' && be - t >= 6 && wu_strnieq(t, ":scope", 6)) { nb_pon(c, &b, "&:not(._)", 9); t += 6; }      /* cuenta como una clase */ else { const char *u = t + 1; while (u < be && *u != ':') u++; nb_pon(c, &b, t, (uint32_t)(u - t)); t = u; } }
    if (r[1][0]) {
        nb_pon(c, &l, ":not(", 5);
        for (int k = 0; k < 2; k++) { nb_pon(c, &l, s.p, s.n); nb_pon(c, &l, " :where(", 8); nb_pon(c, &l, r[1][0], (uint32_t)(r[1][1] - r[1][0])); nb_pon(c, &l, k ? ") *" : "),", k ? 3 : 2); }
        nb_pon(c, &l, ")", 1);
    }
    if (s.err || b.err || l.err || !b.n) return;
    const char *l0 = c->lim; const uint32_t n0 = c->lim_n; c->lim = l.p; c->lim_n = l.n; c->en_scope++;                /* a igual peso, lo de un @scope gana a lo de fuera */
    regla_anidada(c, s.p, s.p + s.n, b.p, b.p + b.n, origin, mq, depth); c->lim = l0; c->lim_n = n0; c->en_scope--;
}

static struct wkfs *kf_lee(struct wcss *c, struct wa_arena *ar, const char *nom, uint32_t nn, const char *s, const char *e);   /* web_mueve.inc */
static void parse_rules(struct wcss *c, const char *s, const char *e, int origin, int mq, int depth)
{
    const char *p = s;
    while (p < e) {
        /* SOMA_188: solo los tokens CDO "<!--" y CDC "-->" se ignoran (antes se saltaba hasta el siguiente '>': con
           "<![CDATA[" se retomaba a media regla y salian selectores universales, p. ej. "* {display:table-cell}") */
        for (;;) {
            while (p < e && wu_isspace(*p)) p++;
            if (p + 3 < e && p[0] == '<' && p[1] == '!' && p[2] == '-' && p[3] == '-') { p += 4; continue; }
            if (p + 2 < e && p[0] == '-' && p[1] == '-' && p[2] == '>') { p += 3; continue; }
            break;
        }
        if (p >= e) break;
        if (*p == '@') {
            const char *ns = ++p; while (p < e && (wu_isalpha(*p) || *p == '-')) p++;
            uint32_t nl = (uint32_t)(p - ns);
            const char *pre = p; int dd = 0;
            while (p < e && (dd || (*p != '{' && *p != ';'))) {
                if (*p == '(') dd++; else if (*p == ')') { if (dd) dd--; }
                else if (*p == '"' || *p == '\'') { char q = *p++; while (p < e && *p != q && *p != '\n') { if (*p == '\\') p++; p++; } }
                p++;
            }
            const char *pre_e = p;
            if (p >= e) break;
            if (*p == ';') {
                p++;
                if (nl == 5 && wu_strnieq(ns, "layer", 5)) { for (const char *q = pre; q < pre_e;) { const char *a = q; while (q < pre_e && *q != ',') q++; if (q > a) (void)capa_pon(c, a, (uint32_t)(q - a), c->capa_act); q++; } }   /* SOMA_966: @layer a, b; fija el orden */
                if (nl == 6 && wu_strnieq(ns, "import", 6) && depth == 0) {
                    const char *u = pre; while (u < pre_e && wu_isspace(*u)) u++;
                    const char *us; uint32_t ul = 0;
                    if (wu_startsi(u, "url(")) { u += 4; while (wu_isspace(*u)) u++; char q = (*u == '"' || *u == '\'') ? *u++ : 0; us = u; while (u < pre_e && (q ? *u != q : (*u != ')' && !wu_isspace(*u)))) u++; ul = (uint32_t)(u - us); while (u < pre_e && *u != ')') u++; if (u < pre_e) u++; }
                    else if (*u == '"' || *u == '\'') { char q = *u++; us = u; while (u < pre_e && *u != q) u++; ul = (uint32_t)(u - us); if (u < pre_e) u++; }
                    else continue;
                    while (u < pre_e && wu_isspace(*u)) u++;
                    while (pre_e > u && wu_isspace(pre_e[-1])) pre_e--;
                    if (pre_e - u >= 6 && wu_strnieq(u, "layer(", 6)) { const char *a = u + 6, *z = a; while (z < pre_e && *z != ')') z++; (void)capa_pon(c, a, (uint32_t)(z - a), c->capa_act); }
                    if (ul) add_import(c, us, ul, u, (uint32_t)(pre_e - u));      /* SOMA_1008: con lo que diga detras (capa, medio): se aplica al traerla */
                }
                continue;
            }
            const char *bs = p + 1, *be = skip_to_block_end(bs, e);
            p = be < e ? be + 1 : e;
            if (depth > 9) continue;
            if (nl == 5 && wu_strnieq(ns, "media", 5)) {
                parse_rules(c, bs, be, origin, mq_pon(c, pre, (uint32_t)(pre_e - pre), mq, 0), depth + 1);
            } else if (nl == 9 && wu_strnieq(ns, "container", 9)) {      /* SOMA_966_HOJAS */
                parse_rules(c, bs, be, origin, mq_pon(c, pre, (uint32_t)(pre_e - pre), mq, 1), depth + 1);
            } else if (nl == 8 && wu_strnieq(ns, "property", 8)) {
                preg_lee(c, pre, pre_e, bs, be);
            } else if (nl == 5 && wu_strnieq(ns, "layer", 5)) {
                int a = c->capa_act; c->capa_act = capa_pon(c, pre, (uint32_t)(pre_e - pre), a); parse_rules(c, bs, be, origin, mq, depth + 1); c->capa_act = a;
            } else if (nl >= 9 && wu_strnieq(ns + nl - 9, "keyframes", 9)) {   /* SOMA_964: @keyframes y @-webkit-keyframes; la ultima con ese nombre gana */
                while (pre < pre_e && wu_isspace(*pre)) pre++;
                while (pre_e > pre && wu_isspace(pre_e[-1])) pre_e--;
                if (pre_e - pre > 1 && (*pre == '"' || *pre == '\'')) { pre++; pre_e--; }
                if (pre_e > pre && (!mq || c->mq[mq].ok)) { struct wkfs *K = kf_lee(c, &c->d->ar, pre, (uint32_t)(pre_e - pre), bs, be); if (K) { K->sig = c->kfs; c->kfs = K; } }
            } else if (nl == 14 && wu_strnieq(ns, "starting-style", 14)) {   /* SOMA_964: de donde parte lo que acaba de aparecer */
                c->ini++; parse_rules(c, bs, be, origin, mq, depth + 1); c->ini--;
            } else if (nl == 9 && wu_strnieq(ns, "font-face", 9)) {   /* SOMA_348_FUENTES_WEB */
                parse_font_face(c, bs, be);
            } else if (nl == 8 && wu_strnieq(ns, "supports", 8)) {     /* SOMA_530_CSS: antes se aplicaba siempre (tambien el camino de emergencia) */
                if (g_wl181_off || sup_cond(c, pre, pre_e, 0)) parse_rules(c, bs, be, origin, mq, depth + 1);
            } else if (nl == 5 && wu_strnieq(ns, "scope", 5)) { regla_scope(c, pre, pre_e, bs, be, origin, mq, depth);
            } else if (nl == 8 && wu_strnieq(ns, "document", 8)) {
                parse_rules(c, bs, be, origin, mq, depth + 1);
            }
            continue;
        }
        const char *ss = p; int qd = 0;
        while (p < e && (*p != '{' || qd)) { if (*p == '\\' && p + 1 < e) { p += 2; continue; } if (*p == '(' || *p == '[') qd++; else if (*p == ')' || *p == ']') { if (qd) qd--; } else if (*p == '"' || *p == '\'') { char q = *p++; while (p < e && *p != q && *p != '\n') { if (*p == '\\') p++; p++; } } p++; }
        if (p >= e) break;
        const char *se = p; const char *bs = p + 1, *be = skip_to_block_end(bs, e);
        p = be < e ? be + 1 : e;
        if (!g_wl181_off && tiene_bloque(bs, be)) { regla_anidada(c, ss, se, bs, be, origin, mq, depth); continue; }   /* SOMA_530_CSS */
        /* declaraciones */
        int maxd = 1; for (const char *t = bs; t < be; t++) if (*t == ';') maxd++;
        struct wdecl *dl = (struct wdecl *)wa_alloc(&c->d->ar, (uint32_t)maxd * (uint32_t)sizeof(struct wdecl));
        if (!dl) return;
        int nd = parse_decls(c, bs, be, dl, maxd);
        if (!nd) continue;
        /* lista de selectores */
        if (origin && !sv_lista(ss, se, depth)) continue;                /* SOMA_1124 */
        const char *q = ss;
        while (q < se) {
            const char *r = q; int d2 = 0;
            while (r < se && !(*r == ',' && !d2)) { if (*r == '(' || *r == '[') d2++; else if (*r == ')' || *r == ']') d2--; r++; }
            struct wsel *sel = compile_selector(c, q, (uint32_t)(r - q));
            if (sel && sel->pe && sel->pe < 9) { int hasclear = 0; for (int di = 0; di < nd; di++) if (dl[di].prop == PR_CLEAR && !is_kw(dl[di].val, dl[di].vlen, "none")) hasclear = 1; if (hasclear) sel->pe |= 4; }   /* SOMA_188: se conservan (contenido generado) */
            if (sel) {
                struct wrule *ru = (struct wrule *)wa_zalloc(&c->d->ar, sizeof(*ru));
                if (!ru) return;
                ru->sel = sel; ru->decls = dl; ru->nd = (uint16_t)nd; ru->origin = (uint8_t)origin;
                ru->mq = (uint16_t)mq; ru->order = ++c->order + (c->en_scope ? 1 << 28 : 0); ru->ini = (uint8_t)(c->ini > 0); ru->capa = (uint8_t)c->capa_act; ru->amb = c->amb_act; ru->traida = c->trae_act;
                add_rule_ptr(c, ru);
            }
            q = r + 1;
        }
    }
}

static void add_sheet(struct wcss *c, const char *css, uint32_t len, int origin);
void wc_add_sheet(struct wcss *c, const char *css, uint32_t len, int origin)
{
    int q = origin == 0; web_diag_quieto += q; add_sheet(c, css, len, origin); web_diag_quieto -= q;   /* SOMA_959: la hoja del navegador no cuenta */
}
static void add_sheet(struct wcss *c, const char *css, uint32_t len, int origin)
{
    if (!c || !css || !len) return;
    char *cp = (char *)wa_alloc(&c->d->ar, len + 1); if (!cp) return;
    uint32_t o = 0;
    for (uint32_t i = 0; i < len; i++) {            /* quita comentarios */
        if (css[i] == '/' && i + 1 < len && css[i + 1] == '*') { i += 2; while (i + 1 < len && !(css[i] == '*' && css[i + 1] == '/')) i++; i++; continue; }
        if (css[i] == '"' || css[i] == '\'') { char q = css[i]; cp[o++] = css[i++]; while (i < len && css[i] != q) { if (css[i] == '\\' && i + 1 < len) cp[o++] = css[i++]; cp[o++] = css[i++]; } if (i < len) cp[o++] = css[i]; continue; }
        cp[o++] = css[i];
    }
    cp[o] = 0;
    parse_rules(c, cp, cp + o, origin, 0, 0);
}

/* ============================ calculo de estilos ============================ */
static uint32_t at_clave(const char *n) { uint32_t h = 2166136261u; for (; *n; n++) { h ^= (uint8_t)wu_lower(*n); h *= 16777619u; } return h ? h : 1; }
static void build_index(struct wcss *c)
{
    if (c->ncapas) { int k = 0; capa_rango(c, 0, &k); }   /* SOMA_966 */
    c->univ = c->espl = 0; memset(c->tagt, 0, sizeof(c->tagt)); memset(c->idt, 0, sizeof(c->idt)); memset(c->clst, 0, sizeof(c->clst)); memset(c->att, 0, sizeof(c->att));
    /* SOMA_1006: de las clases que pide una regla se apunta por la menos corriente. En airbnb.es hay 4.100 reglas «.lo-que-sea.dir.dir-ltr», y cada
     * elemento, que lleva siempre esas dos, las miraba todas */
    uint16_t *veces = (uint16_t *)kmalloc(sizeof(uint16_t) * 8192); if (veces) memset(veces, 0, sizeof(uint16_t) * 8192);
    if (veces) for (int i = 0; i < c->nrules; i++) { const struct wsimple *s = sel_clave(c->rules[i]->sel, 0); for (int j = 0; j < s->ncls; j++) { uint16_t *v = &veces[wu_hash(s->cls[j], wu_strlen(s->cls[j])) & 8191]; if (*v < 0xFFFF) (*v)++; } }
    for (int i = c->nrules - 1; i >= 0; i--) {                            /* del final al principio: cada lista queda en orden de aparicion sin recorrerla */
        struct wrule *r = c->rules[i], **slot; const struct wsimple *s = sel_clave(r->sel, 0); r->khash = 0;
        if (r->amb && !(c->amb_ord && c->amb_ord[r->amb])) continue;      /* SOMA_986: su hoja ya no esta (quitada, cambiada o desactivada) */
        if (r->sel->parts[0].esp) slot = &c->espl;
        else if (s->id) { r->khash = wu_hash(s->id, wu_strlen(s->id)); slot = &c->idt[r->khash & (WC_HB351 - 1)]; }
        else if (s->ncls) {
            uint32_t mejor = 0xFFFFFFFFu; for (int j = 0; j < s->ncls; j++) { uint32_t h = wu_hash(s->cls[j], wu_strlen(s->cls[j])), v = veces ? veces[h & 8191] : 0; if (v < mejor) { mejor = v; r->khash = h; } }
            slot = &c->clst[r->khash & (WC_HB351 - 1)]; }
        else if (s->tag) slot = &c->tagt[s->tag];
        else if (s->nattr) { r->khash = at_clave(s->at[0].n); slot = &c->att[r->khash & 255]; }      /* [data-x]: por el nombre del atributo */
        else slot = &c->univ;
        r->bnext = *slot; *slot = r;
    }
    if (veces) kfree(veces);
}

static const struct wvar *find_var_slow(const struct wvar *v, const char *name, uint32_t nl)
{
    const uint32_t h = wu_hash(name, nl); for (; v; v = v->next) if (v->nh == h && wu_strneq(v->name, name, nl) && v->name[nl] == 0) return v;
    return 0;
}
/* SOMA_152_WEB_FLUIDO: cache de var(). Las listas de variables son persistentes (cada elemento antepone las suyas a la
 * lista del padre y los nodos existentes nunca cambian), asi que (cabeza de lista, nombre) -> resultado es estable durante
 * un wc_compute. Con Bootstrap (~300 propiedades en :root) cada var() recorria la lista entera comparando cadenas: era la
 * mayor parte del calculo de estilos. Se vacia al empezar cada wc_compute (las direcciones del arena pueden reutilizarse). */
#define VC152 2048
struct vc152 { const struct wvar *head, *res; uint64_t h; uint32_t nl; };
static struct vc152 s_vc152[VC152];
static struct { const struct wvar *en, *base, *r; } s_vde[256];          /* SOMA_1323 (vars_de) */
static void vcache_clear152(void) { memset(s_vc152, 0, sizeof s_vc152); memset(s_vde, 0, sizeof s_vde); }
/* SOMA_1038: un elemento con variables suyas las pone delante de las de su padre, y con eso cada uno tenia una lista distinta y volvia a recorrer entera la de la
 * raiz (en github.com, unas 1.500). Donde empieza la del padre (tope) se pregunta otra vez a la cache, que ya lo sabe por sus otros hijos */
static const struct wvar *find_var_en(const struct wvar *v, const char *name, uint32_t nl, uint64_t h, uint32_t nh, int prof)
{
    if (!v) { struct wpreg *q = preg_de(s_preg, name, nl); return q && q->hay ? &q->v : 0; }      /* SOMA_966: @property */
    struct vc152 *e = &s_vc152[(h ^ ((uint64_t)(uintptr_t)v >> 4) ^ ((uint64_t)(uintptr_t)v >> 15)) & (VC152 - 1)];
    if (e->head == v && e->h == h && e->nl == nl && (!e->res || (wu_strneq(e->res->name, name, nl) && e->res->name[nl] == 0))) return e->res;
    const struct wvar *r = 0, *q = v;
    for (;;) {
        if (q->nh == nh && wu_strneq(q->name, name, nl) && q->name[nl] == 0) { r = q; break; }
        q = q->next; if (!q || (q->tope && prof < 24)) { r = find_var_en(q, name, nl, h, nh, prof + 1); break; }
    }
    e->head = v; e->res = r; e->h = h; e->nl = nl;
    return r;
}
static const struct wvar *find_var(const struct wvar *v, const char *name, uint32_t nl)
{
    uint64_t h = 1469598103934665603ull;
    for (uint32_t i = 0; i < nl; i++) { h ^= (uint8_t)name[i]; h *= 1099511628211ull; }
    return find_var_en(v, name, nl, h, wu_hash(name, nl), 0);
}

/* SOMA_1122: lo que vale una variable no se pega a lo de al lado: "var(--b)solid var(--c)" (asi lo dejan los que comprimen las hojas) es "1px solid red" y no "1pxsolid red" */
static int va_pegado(char a, char b) { return (wu_isalnum(a) || a == '_' || a == '-' || a == '%' || a == '.' || a == ')' || (uint8_t)a > 127) && (wu_isalnum(b) || b == '_' || b == '-' || b == '.' || b == '#' || (uint8_t)b > 127); }
/* SOMA_1323: las que se estan desplegando ahora. --x: var(--x, 9px), o dos que se piden una a otra, no valen nada, y lo de detras de la coma no las salva (lo escriben Microsoft y otros
 * sistemas de diseno). vx_c: la primera del ciclo; hasta llegar a ella, todas las de en medio tampoco valen */
#define VX_N 24
static const struct wvar *vx_p[VX_N]; static int vx_n, vx_c = VX_N;
static int expand_vars(struct wcss *c, const struct wvar *vars, const char *in, uint32_t n, char *out, uint32_t max, int depth);
/* lo que una variable pide se busca desde el elemento que la declara, no desde el que la usa: con :root{--boton: var(--color)}, cambiar --color mas abajo no cambia --boton */
static const struct wvar *vars_de(const struct wvar *vars, const struct wvar *v)
{
    if (!vars || vars->base == v->base || !wu_find(v->val, "var(")) return vars;
    const uint32_t i = (uint32_t)(((uintptr_t)vars >> 5) ^ ((uintptr_t)v->base >> 4) ^ ((uintptr_t)vars >> 13)) & 255u;
    if (s_vde[i].en == vars && s_vde[i].base == v->base && s_vde[i].r->base == v->base) return s_vde[i].r;
    const struct wvar *q = vars; while (q && q->base != v->base) q = q->next;
    if (!q) return vars;
    s_vde[i].en = vars; s_vde[i].base = v->base; s_vde[i].r = q; return q;
}
static int expand_una(struct wcss *c, const struct wvar *vars, const struct wvar *v, char *out, uint32_t max, int depth)
{
    vars = vars_de(vars, v);
    for (int i = vx_n - 1; i >= 0; i--) if (vx_p[i] == v) { if (i < vx_c) vx_c = i; return 0; }
    if (vx_n >= VX_N) return 0;
    const int yo = vx_n; vx_p[vx_n++] = v; int r = expand_vars(c, vars, v->val, wu_strlen(v->val), out, max, depth); vx_n = yo;
    if (vx_c == yo) { vx_c = VX_N; r = 0; }
    return r;
}
static int expand_vars(struct wcss *c, const struct wvar *vars, const char *in, uint32_t n, char *out, uint32_t max, int depth)
{
    uint32_t o = 0;
    for (uint32_t i = 0; i < n; ) {
        if (n - i > 4 && wu_strnieq(in + i, "var(", 4)) {
            uint32_t j = i + 4, d = 1; while (j < n && wu_isspace(in[j])) j++;
            uint32_t ns = j; while (j < n && in[j] != ',' && in[j] != ')' && !wu_isspace(in[j])) j++;
            uint32_t nl = j - ns; while (j < n && wu_isspace(in[j])) j++;
            const char *fb = 0; uint32_t fl = 0;
            if (j < n && in[j] == ',') { j++; fb = in + j; uint32_t k = j; while (k < n) { if (in[k] == '(') d++; else if (in[k] == ')') { d--; if (!d) break; } k++; } fl = k - j; j = k; }
            while (j < n && d && in[j] != ')') j++;
            const struct wvar *v = find_var(vars, in + ns, nl);
            if (depth > 20) return 0;   /* SOMA_188: antes 6 (los sistemas de diseno encadenan muchas variables) */
            uint32_t o0 = o; if (o + 3 >= max) return 0;
            if (o) out[o++] = 1;      /* sitio para la separacion, si hace falta */
            int r0 = v && !wu_strieq(v->val, "initial") ? expand_una(c, vars, v, out + o, max - o, depth + 1) : 0; if (vx_c < vx_n) return 0;   /* SOMA_979: --x: initial, o que no se puede resolver: vale lo de detras de la coma (tablas de Bootstrap) */
            if (r0) o += (uint32_t)r0 - 1;
            else if (fb) { int r = expand_vars(c, vars, fb, fl, out + o, max - o, depth + 1); if (!r) return 0; o += (uint32_t)r - 1; }
            else return 0;
            if (o0) { if (o > o0 + 1 && va_pegado(out[o0 - 1], out[o0 + 1])) out[o0] = ' '; else { memmove(out + o0, out + o0 + 1, o - o0 - 1); o--; } }
            if (o > o0 && o + 2 < max && j + 1 < n && !(n - j > 5 && wu_strnieq(in + j + 1, "var(", 4)) && va_pegado(out[o - 1], in[j + 1])) out[o++] = ' ';
            i = j + 1; continue;
        }
        if (o + 2 >= max) return 0;
        out[o++] = in[i++];
    }
    out[o] = 0; return (int)o + 1;
}

/* SOMA_188: valor calculado de una propiedad personalizada (--x) para getComputedStyle().getPropertyValue */
int wc_custom_prop(const struct wstyle *st, const char *name, char *out, uint32_t max)
{
    out[0] = 0; if (!st || max < 2) return -1;
    uint32_t nl = wu_strlen(name); const struct wvar *v = find_var_slow(st->vars, name, nl); if (!v) { struct wpreg *q = preg_de(s_preg, name, nl); if (q && q->hay) v = &q->v; }
    if (!v || !v->val || wu_strieq(v->val, "initial")) return -1;
    int r = expand_una(0, st->vars, v, out, max, 0);
    if (!r) out[0] = 0;                                                 /* lo que no se puede resolver, vacio, como en Chrome */
    /* recorta espacios como Chrome */
    uint32_t a = 0, z = wu_strlen(out); while (a < z && wu_isspace(out[a])) a++; while (z > a && wu_isspace(out[z - 1])) z--;
    if (a) for (uint32_t i = a; i < z; i++) out[i - a] = out[i];
    out[z - a] = 0; return 0;
}
/* SOMA_347_NAVEGADOR_ICONOS: var(--x) en atributos de presentacion de SVG en linea (stroke="var(--primary-color)" en 20minutos):
 * el rasterizador no conoce las variables; se sustituyen con las del elemento. 1 = sustituido en out. */
int wc_subst_vars(const struct wvar *vars, const char *in, char *out, uint32_t max)
{
    if (!in || !out || max < 2 || !wu_find(in, "var(")) return 0;
    return expand_vars(0, vars, in, wu_strlen(in), out, max, 0) != 0;
}
static void init_style(struct wstyle *st, const struct wstyle *par)
{
    memset(st, 0, sizeof(*st));
    st->display = D_INLINE; st->opacity = 255; st->flex_shrink = 100; st->width.kind = LK_AUTO; st->height.kind = LK_AUTO;
    st->min_w.kind = LK_VAL; st->min_h.kind = LK_VAL; st->max_w.kind = LK_NONE; st->max_h.kind = LK_NONE; st->flex_basis.kind = LK_AUTO;
    for (int i = 0; i < 4; i++) { st->margin[i].kind = LK_VAL; st->padding[i].kind = LK_VAL; st->border_color[i] = 1; st->bw_e[i] = (int16_t)WZ(3); }
    st->top.kind = st->right.kind = st->bottom.kind = st->left.kind = LK_AUTO;
    st->gap_r.kind = st->gap_c.kind = LK_VAL; st->text_indent.kind = LK_VAL; st->bg_w.kind = st->bg_h.kind = LK_AUTO;
    st->z_index = 0; st->z_hay = 0; st->aisla = 0; st->bd_col = 0; st->inerte = par->inerte; st->par[PT_SELEC] = par->par[PT_SELEC]; st->spacing_h = st->spacing_v = 2; st->align_self = AI_AUTO;
    st->fmono = par->fmono; st->fs_abs = par->fs_abs; st->tsom = par->tsom; st->color = par->color; st->font_px = par->font_px; st->fs_zero = par->fs_zero; st->bold = par->bold; st->peso = par->peso; st->fvar = par->fvar; st->fancho = par->fancho; st->fopt = par->fopt; st->frasg = par->frasg; st->fr_num = par->fr_num; st->fr_lig = par->fr_lig; st->fr_caps = par->fr_caps; st->fr_kern = par->fr_kern; st->italic = par->italic; st->mono = par->mono; st->serif = par->serif; st->wfam = par->wfam; st->ffam = par->ffam; st->wface = 0;
    st->text_align = par->text_align; st->ta_kw = par->ta_kw; st->text_decor = par->text_decor; deco_copia(st, par); st->caret_c = par->caret_c; st->caret_hay = par->caret_hay; st->text_transform = par->text_transform; st->white_space = par->white_space; st->reparto = par->reparto;
    st->list_style = par->list_style; st->list_inside = par->list_inside; st->visibility = par->visibility; st->letter_sp = par->letter_sp;
    st->word_sp = par->word_sp; st->ult_al = par->ult_al; st->tab_n = par->tab_n; st->esquema = par->esquema; st->pixelado = par->pixelado;
    st->word_break = par->word_break; st->wb_css = par->wb_css; st->ow_css = par->ow_css; st->lh_mode = par->lh_mode; st->lh_val = par->lh_val; st->border_collapse = par->border_collapse; st->titulo_abajo = par->titulo_abajo; st->sin_vacias = par->sin_vacias;
    st->spacing_h = par->spacing_h; st->spacing_v = par->spacing_v; st->pointer = par->pointer; st->no_ptr = par->no_ptr; st->no_sel = par->no_sel; st->barra_c = par->barra_c; st->acento = par->acento; st->sin_ap = st->resize = st->campo_auto = 0; st->vars = par->vars_h; if (st->vars) st->vars->tope = 1; st->cont_t = 0; st->cqn = par->cqn; st->svg_fill = par->svg_fill; st->svg_stroke = par->svg_stroke; st->svg_sw = par->svg_sw;
    st->text_indent = par->text_indent; st->vertical_align = 0;
    st->obj_pos_x = st->obj_pos_y = 50;   /* SOMA_181 */
    for (int i = 0; i < 8; i++) st->rad[i >> 2][i & 3].kind = LK_VAL;   /* SOMA_965 */
    st->ol_w = (int16_t)WZ(3); st->ol_c = 1; st->tfill = par->tfill; st->tfill_hay = par->tfill_hay;
}

/* SOMA_PARCHE_028_UI: busqueda acotada a [h, h+hl). Los valores de las declaraciones apuntan DENTRO del texto de la hoja
 * (no terminan en nulo): buscar con wu_find recorria la hoja entera por cada declaracion y cada elemento (coste
 * cuadratico: en un periodico con 300 KB de CSS era la mayor parte del tiempo de carga). */
static const char *findn(const char *h, uint32_t hl, const char *n)
{
    uint32_t nl = wu_strlen(n); if (!nl || hl < nl) return 0;
    for (uint32_t i = 0; i + nl <= hl; i++) if (h[i] == n[0] && !memcmp(h + i, n, nl)) return h + i;
    return 0;
}
static const struct wvar *s_vbase;
static void apply_decl(struct wcss *c, struct wstyle *st, struct actx *a, const struct wdecl *d)
{
    const char *v = d->val; uint32_t vl = d->vlen;
    if (d->prop == PR_CUSTOM) {
        if (s_preg && !st->vni) { const struct wpreg *q = preg_de(s_preg, d->name, d->nlen); if (q && !q->hereda) st->vni = 1; }
        uint32_t s = 0; while (s < vl && wu_isspace(v[s])) s++;
        if (vl - s <= 8 && a && a->par && k_en("inherit unset revert", v + s, vl - s) >= 0) {       /* SOMA_1098_ENCAJE: --x: inherit es lo del padre, no la palabra. SOMA_1119: sin a (vars_hijos): ya esta resuelto; civitatis.com cerraba el navegador */
            const struct wvar *q = find_var(a->par->vars, d->name, d->nlen); v = q ? q->val : "initial"; vl = wu_strlen(v); s = 0;
        }
        /* SOMA_152_WEB_FLUIDO: antes cada recalculo de estilos creaba de nuevo TODAS las variables (--bs-*) de cada
         * elemento en el arena del documento, que nunca se libera hasta cambiar de pagina: con Bootstrap eran cientos de
         * KB por recalculo; con un reloj en JS o al pasar el raton (:hover) el arena (16 MB) se agotaba en ~1 minuto y la
         * pagina se quedaba sin estilos ni DOM nuevo. Ahora un nodo identico (nombre, valor y lista de la que cuelga) se
         * reutiliza: las listas son persistentes, compartirlo es seguro y el arena deja de crecer. */
        uint32_t h = 2166136261u;
        for (uint32_t i = 0; i < d->nlen; i++) { h ^= (uint8_t)d->name[i]; h *= 16777619u; }
        for (uint32_t i = s; i < vl; i++) { h ^= (uint8_t)v[i]; h *= 16777619u; }
        const struct wvar *base = a && a->par ? a->par->vars_h : s_vbase;
        h ^= (uint32_t)((uintptr_t)st->vars >> 3); h *= 16777619u; h ^= (uint32_t)((uintptr_t)base >> 4); h *= 16777619u; h ^= h >> 15;
        if (!c->vtab) { c->vtab = (struct wvar **)kmalloc(sizeof(struct wvar *) * 16384u); if (c->vtab) memset(c->vtab, 0, sizeof(struct wvar *) * 16384u); }
        struct wvar **slot = c->vtab ? &c->vtab[h & 16383u] : 0;
        for (struct wvar *e = slot ? *slot : 0; e; e = e->hsig)          /* SOMA_979: en cadena: al chocar dos se rehacian las dos para siempre */
            if (e->next == st->vars && e->base == base && wu_strneq(e->name, d->name, d->nlen) && e->name[d->nlen] == 0 &&
                wu_strneq(e->val, v + s, vl - s) && e->val[vl - s] == 0) { st->vars = e; return; }
        struct wvar *nv = (struct wvar *)wa_alloc(&c->d->ar, sizeof(*nv)); if (!nv) return;
        nv->name = wa_strndup(&c->d->ar, d->name, d->nlen);
        nv->val = wa_strndup(&c->d->ar, v + s, vl - s);
        if (!nv->name || !nv->val) return;
        nv->nh = wu_hash(d->name, d->nlen); nv->tope = 0; nv->base = base;
        nv->next = st->vars; st->vars = nv;
        nv->hsig = 0; if (slot) { nv->hsig = *slot; *slot = nv; }
        return;
    }
    if (vl > 4 && findn(v, vl, "var(")) {
        int r = expand_vars(c, st->vars, v, vl, c->scratch, WC_SCR, 0);
        if (!r) { if (d->prop != PR_ANIMATION && d->prop != PR_TRANSITION) apply_prop(a, st, d->prop, "unset", 5, 0, 0); return; }   /* SOMA_989: no se puede resolver: como si dijera unset, no lo que hubiera antes */
        v = c->scratch; vl = (uint32_t)r - 1;
    }
    apply_prop(a, st, d->prop, v, vl, 0, 0);
}

/* SOMA_1340_ENCIMA: `display: revert` no es quitar la propiedad: es volver a lo que diria la hoja del navegador. Hay un «reset» muy extendido, `* { all: unset; display: revert }`, y sin esto <head>,
 * <script> y <style> valian `inline`: la web ensenaba sus scripts como texto (atrapalo.com). Con `revert-layer` se vuelve, ademas, a lo que digan las capas de debajo */
static int decl_es(const struct wdecl *d, const char *k) { const char *v = d->val; uint32_t n = d->vlen; while (n && wu_isspace(*v)) { v++; n--; } return n && (*v | 32) == *k && is_kw(v, n, k); }      /* el valor viene con los espacios de detras de los dos puntos */
static int es_revert(const struct wdecl *d) { return d->vlen < 6 || d->prop == PR_CUSTOM ? 0 : decl_es(d, "revert") ? 1 : decl_es(d, "revert-layer") ? 2 : 0; }
static int prop_larga(int corta, int p)                                  /* p es una de las partes de corta */
{
    if (corta != PR_MARGIN && corta != PR_PADDING && corta != PR_BORDER && corta != PR_BACKGROUND && corta != PR_FONT && corta != PR_LIST_STYLE && corta != PR_TEXT_DECORATION) return 0;
    if (!p || p >= PR__COUNT || p == PR_BORDER_RADIUS || p == PR_BORDER_COLLAPSE || p == PR_BORDER_SPACING) return 0;
    uint32_t n = wu_strlen(prop_names[corta]); return wu_strneq(prop_names[p], prop_names[corta], n) && prop_names[p][n] == '-';
}
static void apply_decl(struct wcss *c, struct wstyle *st, struct actx *a, const struct wdecl *d);
static void revierte(struct wcss *c, struct wstyle *st, struct actx *a, struct wrule **m, int nm, int i, const struct wdecl *d)
{
    apply_decl(c, st, a, d);                                             /* como unset... */
    int capa = !d->imp && es_revert(d) == 2; static struct wstyle V;
    for (int j = 0; j < nm && j < i; j++) {                              /* ...y encima, lo del navegador */
        if (m[j]->origin != 0 && !(capa && (i == nm || m[j]->capa != m[i]->capa))) continue;
        for (int k = 0; k < m[j]->nd; k++) {
            const struct wdecl *q = &m[j]->decls[k]; if (q->imp || q->prop == PR_CUSTOM) continue;
            if (q->prop == d->prop || prop_larga(d->prop, q->prop)) { if (es_revert(q)) revierte(c, st, a, m, nm, j, q); else apply_decl(c, st, a, q); continue; }
            if (!prop_larga(q->prop, d->prop) || es_revert(q)) continue;
            /* lo del navegador viene en corto (margin: 1em 0) y aqui solo se pide un trozo (margin-top): el resto, como estaba */
            const char *t = prop_names[d->prop] + wu_strlen(prop_names[q->prop]) + 1; int l = *t == 't' ? 0 : *t == 'r' ? 1 : *t == 'b' ? 2 : *t == 'l' ? 3 : -1;
            V = *st; apply_decl(c, st, a, q);
            if (q->prop == PR_MARGIN && l >= 0) V.margin[l] = st->margin[l];
            else if (q->prop == PR_PADDING && l >= 0) V.padding[l] = st->padding[l];
            else if (d->prop == PR_BACKGROUND_COLOR) V.bg_color = st->bg_color;
            else if (q->prop == PR_BORDER) for (int z = 0; z < 4; z++) if (l < 0 || z == l) { V.bw_e[z] = st->bw_e[z]; V.border_w[z] = st->border_w[z]; V.border_style[z] = st->border_style[z]; V.border_color[z] = st->border_color[z]; }
            *st = V;
        }
    }
}

static void cascade_pass(struct wcss *c, struct wstyle *st, struct actx *a, struct wrule **m, int nm, const struct wdecl *inl, int ninl, int important)
{
    /* barrido 0: propiedades personalizadas, 1: fuente, 2: el resto */
    int fi = -1, fk = -1;                                                /* SOMA_975: la ultima `font:`; lo que se dijo antes de la familia, el grosor o el interlineado ya no cuenta */
    /* SOMA_989: `all: unset` (o inherit, initial, revert): lo dicho antes no cuenta y se empieza de cero */
    int ti = -1, tk = -1, rev = 0;
    for (int i = 0; i < nm + 1; i++) {
        const struct wdecl *dl = i < nm ? m[i]->decls : inl; int nd = i < nm ? m[i]->nd : ninl; if (i < nm && m[i]->origin == 0) continue;
        for (int k = 0; k < nd; k++) if (dl[k].prop == PR_ALL && (dl[k].imp != 0) == (important != 0)) { ti = i; tk = k; }
    }
    if (ti >= 0) {
        const struct wdecl *d = ti < nm ? &m[ti]->decls[tk] : &inl[tk]; static struct wstyle V; V = *st; rev = es_revert(d);
        if (decl_es(d, "inherit")) { *st = *a->par; st->her_raro = 1; } else init_style(st, a->par);
        st->vars = V.vars; st->pse[0] = V.pse[0]; st->pse[1] = V.pse[1]; st->pse[2] = V.pse[2]; st->svp = V.svp; st->svp_hay = 0; st->en_svg = V.en_svg; st->cqn = V.cqn; a->lc.font_px = st->font_px;
    }
    for (int sweep = 0, vi = 0; sweep < 3; sweep++) {                     /* vi: SOMA_989: las variables con !important, antes de usar ninguna */
        for (int i = 0; i < nm + 1; i++) {
            const struct wdecl *dl; int nd;
            if (i < nm) { dl = m[i]->decls; nd = m[i]->nd; if (m[i]->origin == 0 && important) continue; } else { dl = inl; nd = ninl; }
            for (int k = 0; k < nd; k++) {
                const struct wdecl *d = &dl[k];
                if ((d->imp != 0) != (important != 0 || vi)) continue;
                if (ti >= 0 && d->prop != PR_CUSTOM && (i < ti || (i == ti && k <= tk)) && !(rev && i < nm && m[i]->origin == 0)) continue;
                int is_custom = d->prop == PR_CUSTOM;
                int is_font = d->prop == PR_FONT_SIZE || d->prop == PR_FONT, fam = d->prop == PR_FONT_FAMILY, tinta = d->prop == PR_COLOR;      /* SOMA_1128: color, antes que lo demas: currentcolor es el definitivo, se escriba antes o despues */
                if ((sweep == 0) != is_custom) { if (sweep == 0 || is_custom) continue; }
                if (sweep == 1 && !is_font && !fam && !tinta) continue;
                if (sweep == 2 && (is_font || is_custom || tinta)) continue;
                if (sweep == 1 && d->prop == PR_FONT) { fi = i; fk = k; }
                if (sweep == 2 && fi >= 0 && (i < fi || (i == fi && k < fk)) && (d->prop == PR_FONT_FAMILY || d->prop == PR_FONT_WEIGHT || d->prop == PR_FONT_STYLE || d->prop == PR_LINE_HEIGHT)) continue;
                if (sweep == 0 && !is_custom) continue;
                a->lc.font_px = sweep == 1 ? a->par->font_px : st->font_px;
                int rv = es_revert(d);
                if (sweep == 1) { if (rv) revierte(c, st, a, m, nm, i, d); else apply_decl(c, st, a, d); }
                else { int save = a->lc.font_px; a->lc.font_px = st->font_px; if (rv) revierte(c, st, a, m, nm, i, d); else apply_decl(c, st, a, d); a->lc.font_px = save; }
            }
        }
        if (sweep == 0 && !important) { if (!vi) { vi = 1; sweep = -1; continue; } vi = 0; }
        if (sweep == 1 && !important) for (int i = 0; i < nm + 1; i++) {   /* SOMA_1128: y el color con !important, que se pone al final, ya cuenta aqui */
            const struct wdecl *dl = i < nm ? m[i]->decls : inl; int nd = i < nm ? m[i]->nd : ninl; if (i < nm && m[i]->origin == 0) continue;
            for (int k = 0; k < nd; k++) if (dl[k].imp && dl[k].prop == PR_COLOR) apply_decl(c, st, a, &dl[k]);
        }
        if (sweep == 1 && !important && st->fmono != a->par->fmono && !st->fs_abs && !st->fs_zero) { st->font_px = (int16_t)(st->fmono ? (st->font_px * 13 + 8) / 16 : (st->font_px * 16 + 6) / 13); a->lc.font_px = st->font_px; }   /* SOMA_988 */
    }
}


#include "web_mueve.inc"   /* SOMA_964_ANIMACIONES */
#include "web_efes.inc"   /* SOMA_981_EFECTOS */
#include "web_bimg.inc"   /* SOMA_998_REMATES */
void wc_anima(struct wcss *c, void (*f)(void *, struct wnode *, struct wstyle *, const struct wstyle *, const struct wstyle *), void *ud) { c->anima = f; c->anima_ud = ud; }

/* SOMA_966: la lista de variables que ven los hijos: sin las que @property declara "inherits: false" */
static void vars_hijos(struct wcss *c, struct wstyle *st, const struct wstyle *par)
{
    st->vars_h = st->vars; if (!st->vni) return;
    const struct wvar *l[256]; int n = 0; struct wstyle t; t.vars = par->vars_h; t.vni = 1; s_vbase = par->vars_h;
    for (const struct wvar *v = st->vars; v && v != par->vars_h; v = v->next) { if (n >= 256) return; const struct wpreg *q = preg_de(s_preg, v->name, wu_strlen(v->name)); if (!q || q->hereda) l[n++] = v; }
    while (n > 0) { struct wdecl d; memset(&d, 0, sizeof d); d.prop = PR_CUSTOM; n--; d.name = l[n]->name; d.nlen = (uint16_t)wu_strlen(d.name); d.val = l[n]->val; d.vlen = (uint16_t)wu_strlen(d.val); apply_decl(c, &t, 0, &d); }
    st->vars_h = t.vars;
}
/* atributos de presentacion HTML heredados (bgcolor, width, align, border, cellpadding, font...) */
static int attr_len(const char *v, struct wlen *o)
{
    if (!v) return 0;
    while (wu_isspace(*v)) v++;
    if (!wu_isdigit(*v)) return 0;
    int n = 0; while (wu_isdigit(*v)) { if (n < 100000) n = n * 10 + (*v - '0'); v++; }
    memset(o, 0, sizeof(*o)); o->kind = LK_VAL;
    if (*v == '%') o->pct = n * 100; else o->px = (int32_t)WZ(n);   /* SOMA_248_DOC: atributos width/height en px tambien escalan */
    return 1;
}
static uint32_t attr_color(const char *v)
{
    int ok; uint32_t c = wc_parse_color(v, &ok);
    if (ok) return c;
    char b[16]; uint32_t l = wu_strlen(v); if (l > 6 || l == 0) return 0;
    b[0] = '#'; memcpy(b + 1, v, l); b[l + 1] = 0;
    c = wc_parse_color(b, &ok); return ok ? c : 0;
}
/* SOMA_993: los atributos de aspecto (align, bgcolor, cellpadding, hidden...) valen como la primera regla de la pagina: cualquier regla suya les gana, y
 * ellos ganan a la hoja del navegador. Antes se ponian al final, por encima de todo. Se escriben como CSS */
struct ph { char *b; uint32_t n, max; };
static void ph_s(struct ph *h, const char *t) { while (*t && h->n + 1 < h->max) h->b[h->n++] = *t++; h->b[h->n] = 0; }
static void ph_n(struct ph *h, int v) { char t[16]; int k = wu_itoa(v, t); t[k] = 0; ph_s(h, t); }
static void ph_col(struct ph *h, const char *prop, const char *v) { uint32_t c = v ? attr_color(v) : 0; if (!c) return; char t[10]; for (int i = 0; i < 6; i++) t[i] = "0123456789abcdef"[c >> (20 - 4 * i) & 15]; t[6] = ';'; t[7] = 0; ph_s(h, prop); ph_s(h, ":#"); ph_s(h, t); }
/* SOMA_1336_ZOOM_ENTERO: el numero como esta escrito: attr_len ya lo da con el zoom, y al leer la declaracion se le ponia otra vez (cellpadding y cellspacing crecian el doble) */
static int ph_len(struct ph *h, const char *prop, const char *v) { struct wlen l; if (!v || !attr_len(v, &l)) return 0; int crudo = 0; { const char *q = v; while (wu_isspace(*q)) q++; while (wu_isdigit(*q)) { if (crudo < 100000) crudo = crudo * 10 + (*q - '0'); q++; } } ph_s(h, prop); ph_s(h, ":"); ph_n(h, crudo); ph_s(h, l.pct ? "%;" : "px;"); return 1; }
static void ph_uno(struct ph *h, const char *prop, const char *v, const char *lista) { if (v && *v) { uint32_t n = 0; while (v[n]) n++; if (k_en(lista, v, n) >= 0) { ph_s(h, prop); ph_s(h, ":"); for (uint32_t i = 0; i < n && i < 20; i++) { char t[2] = { (char)wu_lower(v[i]), 0 }; ph_s(h, t); } ph_s(h, ";"); } } }
/* SOMA_1126: frame y rules de <table> (los exporta Org, LibreOffice, Doxygen...). t: para quien: la tabla, una celda o un grupo de filas o de columnas. bordercolor no se hereda a la celda */
static void borde_marco(struct ph *h, struct wnode *tb, int t)
{
    const char *f = wd_attr(tb, "frame"), *r = wd_attr(tb, "rules"); int q = r ? wu_strieq(r, "none") ? 1 : wu_strieq(r, "groups") ? 2 : wu_strieq(r, "rows") ? 3 : wu_strieq(r, "cols") ? 4 : wu_strieq(r, "all") ? 5 : 0 : 0;
    if (t == WT_TABLE) {
        static const struct { const char *k; uint8_t l; } M[] = { { "void", 0 }, { "above", 1 }, { "below", 4 }, { "hsides", 5 }, { "vsides", 10 }, { "lhs", 8 }, { "rhs", 2 }, { "box", 15 }, { "border", 15 } };
        static const char *const L[4] = { "top", "right", "bottom", "left" }; int i = 0; while (f && i < 9 && !wu_strieq(f, M[i].k)) i++;
        if (f && i < 9) { if (!wd_attr(tb, "border")) ph_s(h, "border-width:1px;"); for (int k = 0; k < 4; k++) { ph_s(h, "border-"); ph_s(h, L[k]); ph_s(h, M[i].l >> k & 1 ? "-style:solid;" : "-style:hidden;"); } }
        else if (q && !wd_attr(tb, "border")) ph_s(h, "border-style:hidden;");
        if (q) ph_s(h, "border-collapse:collapse;");
    } else if (t == WT_TD || t == WT_TH) ph_s(h, q == 1 || q == 2 ? "border:0 none;" : q == 3 ? "border:0 none;border-top:1px solid;border-bottom:1px solid;" : q == 4 ? "border:0 none;border-left:1px solid;border-right:1px solid;" : q == 5 ? "border:1px solid;" : "");
    else if (q == 2) ph_s(h, t == WT_COLGROUP ? "border-left:1px solid;border-right:1px solid;" : "border-top:1px solid;border-bottom:1px solid;");
}
static uint32_t ph_texto(struct wnode *n, char *b, uint32_t max)
{
    struct ph h = { b, 0, max }; const char *v; int t = n->tag; b[0] = 0;
    int celda = t == WT_TD || t == WT_TH, fila = celda || t == WT_TR || t == WT_TBODY || t == WT_THEAD || t == WT_TFOOT;
    if (n->attrs) {
        if (wd_attr(n, "hidden")) ph_s(&h, "display:none;");
        if (fila || t == WT_TABLE || t == WT_BODY) ph_col(&h, "background-color", wd_attr(n, "bgcolor"));
        if ((v = wd_attr(n, "align"))) {
            int a = wu_strieq(v, "center") || wu_strieq(v, "middle") ? 1 : wu_strieq(v, "right") ? 2 : wu_strieq(v, "left") ? 3 : wu_strieq(v, "justify") ? 4 : 0;
            if (t == WT_TABLE) ph_s(&h, a == 1 ? "margin-left:auto;margin-right:auto;" : a == 2 ? "float:right;" : a == 3 ? "float:left;" : "");
            else if (t == WT_IMG || t == WT_IFRAME || t == WT_EMBED || t == WT_OBJECT) ph_s(&h, a == 2 ? "float:right;" : a == 3 ? "float:left;" : a == 1 ? "vertical-align:middle;" : wu_strieq(v, "top") ? "vertical-align:top;" : "");
            else if (t == WT_HR) ph_s(&h, a == 2 ? "margin-left:auto;margin-right:0;" : a == 3 ? "margin-left:0;margin-right:auto;" : "");
            else if (t == WT_CAPTION && (wu_strieq(v, "bottom") || wu_strieq(v, "top"))) ph_s(&h, wu_strieq(v, "bottom") ? "caption-side:bottom;" : "caption-side:top;");
            else if (t == WT_P || (t >= WT_H1 && t <= WT_H6) || t == WT_CAPTION || t == WT_LEGEND) ph_s(&h, a == 1 ? "text-align:center;" : a == 2 ? "text-align:right;" : a == 3 ? "text-align:left;" : a == 4 ? "text-align:justify;" : "");
            else if (fila || t == WT_DIV || t == WT_CENTER) ph_s(&h, a == 1 ? "text-align:-webkit-center;" : a == 2 ? "text-align:-webkit-right;" : a == 3 ? "text-align:-webkit-left;" : a == 4 ? "text-align:justify;" : "");
        }
        if (fila) ph_uno(&h, "vertical-align", wd_attr(n, "valign"), "top middle bottom baseline");
        if (celda && wd_attr(n, "nowrap")) ph_s(&h, "white-space:nowrap;");
        if (t == WT_IMG) { v = wd_attr(n, "border"); if (v && *v >= '0' && *v <= '9') { ph_s(&h, "border:"); ph_n(&h, wu_atoi(v)); ph_s(&h, "px solid;"); }
            if (ph_len(&h, "margin-left", wd_attr(n, "hspace"))) (void)ph_len(&h, "margin-right", wd_attr(n, "hspace"));
            if (ph_len(&h, "margin-top", wd_attr(n, "vspace"))) (void)ph_len(&h, "margin-bottom", wd_attr(n, "vspace")); }
        if (t == WT_TABLE) {
            if ((v = wd_attr(n, "border"))) { int k = *v ? wu_atoi(v) : 1; if (!k && *v != '0') k = 1; ph_s(&h, "border:"); ph_n(&h, k); ph_s(&h, wd_attr(n, "bordercolor") ? "px solid;" : "px outset;"); }
            borde_marco(&h, n, t);                                       /* SOMA_1126 */
            (void)ph_len(&h, "border-spacing", wd_attr(n, "cellspacing")); ph_col(&h, "border-color", wd_attr(n, "bordercolor"));
        }
        if ((v = wd_attr(n, "background")) && *v && (fila || t == WT_TABLE || t == WT_BODY) && wu_strlen(v) < 400 && !wu_strchr(v, '"') && !wu_strchr(v, '\\')) { ph_s(&h, "background-image:url(\""); ph_s(&h, v); ph_s(&h, "\");"); }      /* SOMA_1126 */
        if (t == WT_BODY) {
            ph_col(&h, "color", wd_attr(n, "text"));
            static const char *const M[][2] = { { "leftmargin", "margin-left" }, { "rightmargin", "margin-right" }, { "topmargin", "margin-top" }, { "bottommargin", "margin-bottom" }, { "marginwidth", "margin-left" }, { "marginwidth", "margin-right" }, { "marginheight", "margin-top" }, { "marginheight", "margin-bottom" } };
            for (int i = 0; i < 8; i++) (void)ph_len(&h, M[i][1], wd_attr(n, M[i][0]));
        }
        if (t == WT_FONT) {
            ph_col(&h, "color", wd_attr(n, "color"));
            if ((v = wd_attr(n, "size"))) { static const char *const FS[] = { "x-small", "small", "medium", "large", "x-large", "xx-large", "xxx-large" }; int k = wu_atoi(v); if (*v == '+' || *v == '-') k += 3; k = k < 1 ? 1 : k > 7 ? 7 : k; ph_s(&h, "font-size:"); ph_s(&h, FS[k - 1]); ph_s(&h, ";"); }
            if ((v = wd_attr(n, "face")) && !wu_strchr(v, ';') && !wu_strchr(v, '}')) { ph_s(&h, "font-family:"); ph_s(&h, v); ph_s(&h, ";"); }
        }
        if (t == WT_HR) {                                                /* SOMA_1126: como Chrome: con color o noshade, lisa; size cuenta los dos bordes */
            if (wd_attr(n, "color")) { ph_s(&h, "border-style:solid;"); ph_col(&h, "border-color", wd_attr(n, "color")); ph_col(&h, "background-color", wd_attr(n, "color")); }
            else if (wd_attr(n, "noshade")) ph_s(&h, "border-style:solid;border-color:gray;background-color:gray;");
            if ((v = wd_attr(n, "size"))) { int k = wu_atoi(v); if (k <= 1) ph_s(&h, "border-bottom-width:0;"); else { ph_s(&h, "height:"); ph_n(&h, k - 2); ph_s(&h, "px;"); } }
        }
        if (t == WT_BR && (v = wd_attr(n, "clear"))) ph_s(&h, wu_strieq(v, "all") || wu_strieq(v, "both") ? "clear:both;" : wu_strieq(v, "left") ? "clear:left;" : wu_strieq(v, "right") ? "clear:right;" : "");
        if ((t == WT_UL || t == WT_OL || t == WT_LI) && (v = wd_attr(n, "type"))) ph_s(&h, wu_streq(v, "1") ? "list-style-type:decimal;" : wu_streq(v, "a") ? "list-style-type:lower-alpha;" : wu_streq(v, "A") ? "list-style-type:upper-alpha;" : wu_streq(v, "i") ? "list-style-type:lower-roman;" :
            wu_streq(v, "I") ? "list-style-type:upper-roman;" : wu_strieq(v, "disc") ? "list-style-type:disc;" : wu_strieq(v, "circle") ? "list-style-type:circle;" : wu_strieq(v, "square") ? "list-style-type:square;" : "");
    }
    if (celda) {
        struct wnode *tb = n->parent; int g = 0; while (tb && tb->tag != WT_TABLE && g++ < 4) tb = tb->parent;
        if (tb && tb->tag == WT_TABLE && tb->attrs) {
            if ((v = wd_attr(tb, "border")) && !(*v == '0' && !wu_atoi(v))) ph_s(&h, wd_attr(tb, "bordercolor") ? "border:1px solid;" : "border:1px inset;");
            borde_marco(&h, tb, t);                                      /* SOMA_1126 */
            (void)ph_len(&h, "padding", wd_attr(tb, "cellpadding"));
        }
    }
    if (t == WT_TBODY || t == WT_THEAD || t == WT_TFOOT || t == WT_COLGROUP) { struct wnode *tb = n->parent; if (tb && tb->tag == WT_TABLE && tb->attrs && wd_attr(tb, "rules")) borde_marco(&h, tb, t); }
    if (t == WT_A && wd_attr(n, "href")) { struct wnode *bd = n->parent; for (int g = 0; bd && bd->tag != WT_BODY && g < 64; g++) bd = bd->parent; if (bd && bd->tag == WT_BODY && bd->attrs) ph_col(&h, "color", wd_attr(bd, "link")); }
    return h.n;
}
static void apply_presentational(struct actx *a, struct wnode *n, struct wstyle *st)
{
    if (!n->attrs) return;
    const char *v; struct wlen l; int t = n->tag;
    if (t == WT_TABLE || t == WT_TR || t == WT_TD || t == WT_TH || t == WT_IMG || t == WT_IFRAME || t == WT_VIDEO || t == WT_SVG || t == WT_EMBED || t == WT_OBJECT || t == WT_HR || t == WT_COL || t == WT_COLGROUP || t == WT_INPUT) {
        /* SOMA_1299: los de <canvas> no son su medida, sino sus puntos: ver repl_size */
        /* SOMA_967: el atributo cuenta salvo que la hoja diga algo de esa medida (aunque sea auto) */
        if (t == WT_SVG && a) {                                              /* SOMA_1098_ENCAJE: <svg width="1em">, como los pone media web: median un punto */
            a->lc.font_px = st->font_px;
            if (st->width.kind == LK_AUTO && !st->w_hay && (v = wd_attr(n, "width")) && *v && parse_len(v, wu_strlen(v), &a->lc, &l, 1) && l.kind == LK_VAL) st->width = l;
            if (st->height.kind == LK_AUTO && !st->h_hay && (v = wd_attr(n, "height")) && *v && parse_len(v, wu_strlen(v), &a->lc, &l, 1) && l.kind == LK_VAL) st->height = l;
            return;
        }
        if (st->width.kind == LK_AUTO && !st->w_hay && (v = wd_attr(n, "width")) && attr_len(v, &l)) st->width = l;
        if (st->height.kind == LK_AUTO && !st->h_hay && (v = wd_attr(n, "height")) && attr_len(v, &l)) st->height = l;
    }
}

static int wu_isxdigit(int ch) { return (ch >= '0' && ch <= '9') || ((ch | 32) >= 'a' && (ch | 32) <= 'f'); }
/* ---------------- SOMA_188: contadores CSS y contenido generado (::before / ::after) ---------------- */
static int *cnt_slot(struct wcss *c, const char *nm, uint32_t nl, int create)
{
    for (int i = 0; i < c->ncnt; i++) if (wu_strlen(c->cnt[i].name) == nl && wu_strneq(c->cnt[i].name, nm, nl)) return &c->cnt[i].val;
    if (!create || c->ncnt >= 24 || nl >= 24) return 0;
    memcpy(c->cnt[c->ncnt].name, nm, nl); c->cnt[c->ncnt].name[nl] = 0; c->cnt[c->ncnt].val = 0; return &c->cnt[c->ncnt++].val;
}
/* "a 2 b" -> op(a, 2), op(b, def). op 0 reset, 1 increment, 2 set */
static void cnt_apply(struct wcss *c, const char *s, int op)
{
    if (!s[0] || wu_strnieq(s, "none", 4)) return;
    c->cnt_ve |= 1;
    const char *p = s;
    while (*p) {
        while (*p && wu_isspace(*p)) p++;
        const char *a = p; while (*p && !wu_isspace(*p)) p++;
        uint32_t nl = (uint32_t)(p - a); if (!nl) break;
        if ((a[0] >= '0' && a[0] <= '9') || a[0] == '-') continue;
        while (*p && wu_isspace(*p)) p++;
        int val = op == 1 ? 1 : 0;
        if ((*p >= '0' && *p <= '9') || (*p == '-' && p[1] >= '0' && p[1] <= '9')) { val = wu_atoi(p); if (*p == '-') p++; while (*p >= '0' && *p <= '9') p++; }
        int *v = cnt_slot(c, a, nl, 1); if (!v) continue;
        if (op == 1) *v += val; else *v = val;
    }
}
static int g_pua_keep348;   /* SOMA_348_FUENTES_WEB: el pseudo-elemento usa una fuente web (puede tener esos iconos) */
static void put_cp(char *o, int *k, int max, uint32_t cp)
{
    if (cp >= 0xE000 && cp <= 0xF8FF && !g_pua_keep348) return;   /* zona privada: iconos de fuentes web; sin fuente web, nada */
    if (cp == 0) return;
    if (cp < 0x80) { if (*k < max) o[(*k)++] = (char)cp; }
    else if (cp < 0x800) { if (*k + 1 < max) { o[(*k)++] = (char)(0xC0 | (cp >> 6)); o[(*k)++] = (char)(0x80 | (cp & 63)); } }
    else if (cp < 0x10000) { if (*k + 2 < max) { o[(*k)++] = (char)(0xE0 | (cp >> 12)); o[(*k)++] = (char)(0x80 | ((cp >> 6) & 63)); o[(*k)++] = (char)(0x80 | (cp & 63)); } }
    else if (cp < 0x110000 && *k + 3 < max) { o[(*k)++] = (char)(0xF0 | (cp >> 18)); o[(*k)++] = (char)(0x80 | ((cp >> 12) & 63)); o[(*k)++] = (char)(0x80 | ((cp >> 6) & 63)); o[(*k)++] = (char)(0x80 | (cp & 63)); }
}
static void put_str(char *o, int *k, int max, const char *s) { while (*s && *k < max) o[(*k)++] = *s++; }
static void fmt_counter(char *o, int *k, int max, int v, const char *style, uint32_t sl)
{
    char b[40]; int n = 0;
    if (sl && (is_kw(style, sl, "lower-alpha") || is_kw(style, sl, "lower-latin") || is_kw(style, sl, "upper-alpha") || is_kw(style, sl, "upper-latin")) && v > 0) {
        int up = style[0] == 'u' || style[0] == 'U'; char t[16]; int m = 0; int x = v;
        while (x > 0 && m < 15) { x--; t[m++] = (char)((up ? 'A' : 'a') + x % 26); x /= 26; }
        while (m) b[n++] = t[--m];
    } else if (sl && (is_kw(style, sl, "lower-roman") || is_kw(style, sl, "upper-roman")) && v > 0 && v < 4000) {
        static const int V[] = { 1000, 900, 500, 400, 100, 90, 50, 40, 10, 9, 5, 4, 1 }; static const char *const R[] = { "m", "cm", "d", "cd", "c", "xc", "l", "xl", "x", "ix", "v", "iv", "i" };
        int up = style[0] == 'u' || style[0] == 'U'; int x = v;
        for (int i = 0; i < 13; i++) while (x >= V[i]) { for (const char *r = R[i]; *r; r++) b[n++] = up ? (char)(*r - 32) : *r; x -= V[i]; }
    } else if (sl && is_kw(style, sl, "disc")) { put_cp(o, k, max, 0x2022); return; }
    else if (sl && is_kw(style, sl, "circle")) { put_cp(o, k, max, 0x25E6); return; }
    else if (sl && is_kw(style, sl, "square")) { put_cp(o, k, max, 0x25AA); return; }
    else if (sl && is_kw(style, sl, "none")) return;
    else { if (sl && is_kw(style, sl, "decimal-leading-zero") && v >= 0 && v < 10) b[n++] = '0'; n += wu_itoa(v, b + n); }
    b[n] = 0; put_str(o, k, max, b);
}
/* evalua content: cadenas (con escapes CSS), attr(), comillas, counter()/counters(). Devuelve -1 si es none/normal */
static int eval_content(struct wcss *c, struct wnode *n, const char *v, int vl, char *o, int max)
{
    int k = 0, i = 0, any = 0;
    while (i < vl) {
        while (i < vl && wu_isspace(v[i])) i++;
        if (i >= vl) break;
        char ch = v[i];
        if (ch == '/') break;                             /* texto alternativo: content: "x" / "alt" */
        if (ch == '"' || ch == '\'') {
            i++; any = 1;
            while (i < vl && v[i] != ch) {
                if (v[i] == '\\' && i + 1 < vl) {
                    i++; uint32_t cp = 0; int h = 0;
                    while (i < vl && h < 6 && wu_isxdigit(v[i])) { char d = v[i]; cp = cp * 16 + (uint32_t)(d <= '9' ? d - '0' : (d | 32) - 'a' + 10); i++; h++; }
                    if (h) { if (i < vl && v[i] == ' ') i++; put_cp(o, &k, max, cp); }
                    else if (v[i] == '\n') i++;
                    else { if (k < max) o[k++] = v[i]; i++; }
                } else { if (k < max) o[k++] = v[i]; i++; }
            }
            i++; continue;
        }
        int s0 = i; while (i < vl && (wu_isalnum(v[i]) || v[i] == '-' || v[i] == '_')) i++;
        uint32_t wl = (uint32_t)(i - s0); const char *w = v + s0;
        if (!wl) { i++; continue; }
        if (i < vl && v[i] == '(') {
            int d = 0, a0 = i + 1; while (i < vl) { if (v[i] == '(') d++; else if (v[i] == ')') { if (--d == 0) break; } i++; }
            int a1 = i; i++;
            while (a0 < a1 && wu_isspace(v[a0])) a0++;
            int e1 = a1; while (e1 > a0 && wu_isspace(v[e1 - 1])) e1--;
            any = 1;
            if (is_kw(w, wl, "attr")) { char an[64]; int an_l = e1 - a0; if (an_l > 63) an_l = 63; memcpy(an, v + a0, (size_t)an_l); an[an_l] = 0; for (int q = 0; q < an_l; q++) if (an[q] == ' ' || an[q] == ',') { an[q] = 0; break; } const char *av = wd_attr(n, an); if (av) put_str(o, &k, max, av); }
            else if (is_kw(w, wl, "counter") || is_kw(w, wl, "counters")) {
                int cm = a0; while (cm < e1 && v[cm] != ',') cm++;
                int ne = cm; while (ne > a0 && wu_isspace(v[ne - 1])) ne--;
                const char *sty = 0; uint32_t syl = 0;
                if (cm < e1) { int ss = cm + 1; if (is_kw(w, wl, "counters")) { /* separador entre comillas: se salta */ while (ss < e1 && v[ss] != ',') ss++; ss++; } while (ss < e1 && wu_isspace(v[ss])) ss++; if (ss < e1) { sty = v + ss; syl = (uint32_t)(e1 - ss); } }
                c->cnt_ve |= 2; if (is_kw(v + a0, (uint32_t)(ne - a0), "list-item")) c->usa_li = 1;   /* SOMA_994 */
                int *cv = cnt_slot(c, v + a0, (uint32_t)(ne - a0), 0);
                fmt_counter(o, &k, max, cv ? *cv : 0, sty, syl);
            }
            /* url(), image-set(), etc.: imagen generada no soportada: nada */
            continue;
        }
        if (is_kw(w, wl, "none") || is_kw(w, wl, "normal")) return -1;
        if (is_kw(w, wl, "open-quote")) { put_cp(o, &k, max, 0x201C); any = 1; }
        else if (is_kw(w, wl, "close-quote")) { put_cp(o, &k, max, 0x201D); any = 1; }
        else if (is_kw(w, wl, "no-open-quote") || is_kw(w, wl, "no-close-quote")) any = 1;
    }
    if (!any) return -1;
    o[k < max ? k : max - 1] = 0; return k;
}
static void sort_rules(struct wcss *c, struct wrule **m, int nm) { reglas_ordena(c, m, nm, 0); }
static void counters_after_cascade(struct wcss *c)
{
    if (c->creset[0]) cnt_apply(c, c->creset, 0);
    if (c->cset[0]) cnt_apply(c, c->cset, 2);
    if (c->cinc[0]) cnt_apply(c, c->cinc, 1);
    c->creset[0] = c->cinc[0] = c->cset[0] = 0;
}
static void compute_pseudo(struct wcss *c, struct wnode *n, struct wstyle *st, struct wrule **m, int nm, int k)
{
    struct wnode *ps = st->pse[k];
    if (!ps) {
        ps = (struct wnode *)wa_zalloc(&c->d->ar, sizeof *ps); if (!ps) return;
        ps->type = WN_ELEM; ps->tag = WT_SPAN; ps->name = k == 2 ? "::first-letter" : k ? "::after" : "::before"; ps->tlen = 7; ps->flags = WNF_PSEUDO | WNF_INDOC;
        st->pse[k] = ps;
    }
    ps->parent = n; ps->next = ps->prev = 0;
    struct wstyle *pst = ps->st;
    if (!pst) { pst = (struct wstyle *)wa_alloc(&c->d->ar, sizeof *pst); if (!pst) return; ps->st = pst; }
    init_style(pst, st); if (st->cont_t) pst->cqn = n;
    sort_rules(c, m, nm);
    c->pc_len = -1; c->creset[0] = c->cinc[0] = c->cset[0] = 0;
    struct actx a; a.par = st; a.c = c; a.lc.root_px = c->root_px ? c->root_px : (int)WZ(16); a.lc.vw = c->vw; a.lc.vh = c->vh; a.lc.font_px = st->font_px; a.lc.cqw = c->vw; a.lc.cqh = c->vh;
    cascade_pass(c, pst, &a, m, nm, 0, 0, 0);
    cascade_pass(c, pst, &a, m, nm, 0, 0, 1); pst->vars_h = pst->vars;
    for (int i = 0; i < 4; i++) if (pst->border_color[i] == 1 && (pst->border_style[i] < BE_SURCO || pst->border_style[i] > BE_SALIDO)) pst->border_color[i] = pst->color;
    if ((pst->floating || pst->position == P_ABSOLUTE || pst->position == P_FIXED) && pst->display != D_NONE) {
        if (pst->display == D_INLINE || pst->display == D_INLINE_BLOCK) pst->display = D_BLOCK;
        else if (pst->display == D_INLINE_FLEX) pst->display = D_FLEX; else if (pst->display == D_INLINE_GRID) pst->display = D_GRID;
    }
    pst->pse[0] = pst->pse[1] = pst->pse[2] = 0;
    font_resolve(c, pst);        /* SOMA_348_FUENTES_WEB */
    tf_fija(pst); fo_fija(&a, pst); ef_fija(&a, pst); bi_fija(&a, pst); pi_fija(&a, pst); if (pst->estira) es_fija(pst);
    if (k == 2) { if (!pst->floating && pst->display != D_INLINE) pst->display = D_INLINE; pst->position = P_STATIC; pst->oculto = st->oculto; ps->first = ps->last = 0; return; }      /* la letra la pone web_layout.c */
    counters_after_cascade(c);
    g_pua_keep348 = pst->wfam != 0;   /* con fuente web, los iconos de la zona privada se conservan */
    uint8_t cv = c->cnt_ve; c->cnt_ve = 0; int32_t hf = c->pc_len >= 0 ? (int32_t)wu_hash(c->pc, (uint32_t)c->pc_len) : 0;
    char txt[512]; int tl = c->pc_len >= 0 ? eval_content(c, n, c->pc, c->pc_len, txt, (int)sizeof txt - 1) : -1;
    g_pua_keep348 = 0;
    int cuenta = c->cnt_ve & 1; c->cnt_ve |= cv;
    if (pst->cont_u && tl <= 0 && pst->display != D_NONE) {              /* SOMA_1100_PAGINA: el ::before es la imagen */
        ps->tag = WT_IMG; ps->isrc = pst->cont_u; ps->idens = 0; ps->first = ps->last = 0; if (!pst->obj_fit) { pst->obj_fit = 3; pst->obj_pos_x = pst->obj_pos_y = 0; }
        pst->oculto = st->oculto; if (c->anima && (ps->mov || pst->tr[1] || pst->an[0])) c->anima(c->anima_ud, ps, pst, st, 0); return;
    }
    if (ps->tag == WT_IMG) { ps->tag = WT_SPAN; ps->isrc = 0; }
    if (tl < 0) pst->display = D_NONE;
    pst->oculto = st->oculto || pst->display == D_NONE; if (c->anima && (ps->mov || pst->tr[1] || pst->an[0])) c->anima(c->anima_ud, ps, pst, st, 0);   /* SOMA_964 */
    if (tl < 0) return;
    struct wnode *t = ps->first; int misma = ps->idens == hf; ps->idens = hf;
    if (cuenta && c->cnt_fijo && misma && t) return;                     /* SOMA_1034: lo que cuenta ya esta puesto */
    if (t && t->tlen == (uint32_t)tl && wu_strneq(t->name, txt, (uint32_t)tl)) return;
    if (t || tl) c->seudo = 1;
    if (!tl) { ps->first = ps->last = 0; return; }
    if (!t) { t = (struct wnode *)wa_zalloc(&c->d->ar, sizeof *t); if (!t) return; t->type = WN_TEXT; t->flags = WNF_PSEUDO | WNF_INDOC; t->parent = ps; ps->first = ps->last = t; }
    t->name = wa_strndup(&c->d->ar, txt, (uint32_t)tl); t->tlen = t->name ? (uint32_t)tl : 0;
}

/* SOMA_351_ESTILOS_RAPIDOS: filtro de antepasados (como WebKit). Durante wc_compute se lleva un filtro de Bloom con contadores de
 * las etiquetas, ids y clases de la cadena de padres del nodo. Las partes de un selector unidas por ' ' o '>' tienen que estar en
 * esa cadena: si falta alguna de sus claves la regla no puede coincidir y no se recorre la cadena. El filtro solo da falsos
 * positivos (entonces decide match_from, como antes). En la cadena se cuenta todo lo que match_from puede visitar subiendo por
 * ->parent, incluidas las raices sombra. */
#define ABL_N351 4096u
static uint32_t akey_tag351(uint32_t t) { return (t + 1u) * 0x9E3779B1u; }
static uint32_t akey_id351(uint32_t h) { return (h ^ 0x5bd1e995u) * 0x85EBCA6Bu; }
static uint32_t akey_cls351(uint32_t h) { return (h ^ 0x27d4eb2fu) * 0xC2B2AE35u; }
static int abl_has351(const uint16_t *b, uint32_t k) { return b[k & (ABL_N351 - 1)] && b[(k >> 12) & (ABL_N351 - 1)]; }
static void abl_cuenta(uint16_t *b, uint32_t k, int add)
{
    uint32_t a = k & (ABL_N351 - 1), z = (k >> 12) & (ABL_N351 - 1);
    if (add) { if (b[a] < 0xFFFFu) b[a]++; if (b[z] < 0xFFFFu) b[z]++; }
    else { if (b[a] && b[a] < 0xFFFFu) b[a]--; if (b[z] && b[z] < 0xFFFFu) b[z]--; }      /* un contador saturado se queda (solo falsos positivos) */
}
/* SOMA_1128: todas sus clases. Solo se apuntaban 18, y en una web con Tailwind lo que dependia de la 19 en adelante de un antepasado no se aplicaba */
static void abl_node351(uint16_t *b, const struct wnode *n, int add)
{
    if (n->type != WN_ELEM) return;
    if (n->tag) abl_cuenta(b, akey_tag351(n->tag), add);
    const char *id = wd_attr(n, "id"), *p = wd_attr(n, "class");
    if (id && *id) abl_cuenta(b, akey_id351(wu_hash(id, wu_strlen(id))), add);
    while (p && *p) { while (wu_isspace(*p)) p++; const char *s = p; while (*p && !wu_isspace(*p)) p++; if (p > s) abl_cuenta(b, akey_cls351(wu_hash(s, (uint32_t)(p - s))), add); }
}
static int anc_may351(struct wcss *c, struct wsel *sel)
{
    if (!sel->ah_ok) {
        int k = 0;
        for (int i = 1; i < sel->n && k < 6 && !(sel->parts[0].esp & (ESP_SLOT | ESP_PART)); i++) {   /* SOMA_986: esos no cuelgan de su cadena */
            uint8_t cb = sel->parts[i - 1].comb; if (cb == '+' || cb == '~') continue;   /* hermano; el resto, como en match_from: padre o antepasado */
            const struct wsimple *q = &sel->parts[i];
            if (q->id && k < 6) sel->ah[k++] = akey_id351(wu_hash(q->id, wu_strlen(q->id)));
            for (int j = 0; j < q->ncls && k < 6; j++) sel->ah[k++] = akey_cls351(wu_hash(q->cls[j], wu_strlen(q->cls[j])));
            if (q->tag && k < 6) sel->ah[k++] = akey_tag351(q->tag);
        }
        sel->nah = (uint8_t)k; sel->ah_ok = 1;
    }
    for (int i = 0; i < sel->nah; i++) if (!abl_has351(c->abl, sel->ah[i])) return 0;
    return 1;
}
/* deja en el filtro exactamente la cadena de padres de n (pila: se quita lo que sobra; si el padre no esta, se rehace) */
static void abl_enter351(struct wcss *c, struct wnode *n)
{
    struct wnode *pp = n->parent;
    int i = c->nast - 1; while (i >= 0 && c->ast[i] != pp) i--;
    if (i >= 0) { while (c->nast - 1 > i) abl_node351(c->abl, c->ast[--c->nast], 0); return; }
    while (c->nast) abl_node351(c->abl, c->ast[--c->nast], 0);
    int d = 0; for (struct wnode *q = pp; q; q = q->parent) d++;
    if (d > c->cast) { kfree(c->abl); c->abl = 0; return; }   /* demasiado hondo: sin filtro (como antes) */
    c->nast = d; for (struct wnode *q = pp; q; q = q->parent) { c->ast[--d] = q; abl_node351(c->abl, q, 1); }
}
static void abl_push351(struct wcss *c, struct wnode *n)
{
    if (c->nast >= c->cast) { kfree(c->abl); c->abl = 0; return; }
    c->ast[c->nast++] = n; abl_node351(c->abl, n, 1);
}

#include "web_incr.inc"   /* SOMA_994_ALMOMENTO */
#include "web_partes.inc"   /* SOMA_990_PARTES */
#include "web_repinta.inc"
static void compute_node(struct wcss *c, struct wnode *n, const struct wstyle *par, struct wdecl *tmpd)
{
    wu_tick();
    struct wstyle *st = n->st; int fresh = 0;
    if (!st) { st = (struct wstyle *)wd_estilo_libre(c->d); if (st) n->st = st; else { st = (struct wstyle *)wa_alloc(&c->d->ar, sizeof(*st)); if (!st) { static struct wstyle s_ult; st = &s_ult; }   /* SOMA_1004: sin sitio, uno para todos: mal pintado, pero sin estilo se cerraba el navegador */ n->st = st; fresh = 1; } }   /* SOMA_980: uno usado trae sus pse[] y su svp, que valen */
    /* SOMA_188: un estilo recien reservado no esta a cero (en el kernel kmalloc no limpia): sus pse[] son basura */
    struct wnode *keep_pse[3] = { fresh ? 0 : st->pse[0], fresh ? 0 : st->pse[1], fresh ? 0 : st->pse[2] }; struct wsvgp *keep_svp = fresh ? 0 : st->svp;
    init_style(st, par); { const struct wnode *q = n->parent; if (q && q->st == par && par->cont_t) st->cqn = q; }
    st->pse[0] = keep_pse[0]; st->pse[1] = keep_pse[1]; st->pse[2] = keep_pse[2]; st->svp = keep_svp; st->svp_hay = 0;
    st->en_svg = n->tag == WT_SVG || (par->en_svg && !(n->parent && n->parent->name && wu_strieq(n->parent->name, "foreignobject")));   /* SOMA_979 */
    struct wrule *pm[3][24]; int npm[3] = { 0, 0, 0 };
    /* reglas coincidentes */
    int nm = 0; struct wrule **m = c->match; struct wrule *ri[16]; int nini = 0; struct wrule *rbd[12], *rin[12]; int nbd = 0, nin = 0; struct wrule *rpt[40]; uint8_t ptk[40]; int npt = 0;
    /* SOMA_351_ESTILOS_RAPIDOS: cada lista lleva el hash completo de su clave (0 = universal o etiqueta): una regla de un cubo
     * compartido por otra clase se descarta sin mirar el selector, y las clases repetidas no recorren su cubo dos veces. */
    struct wrule *lists[48]; uint32_t lkey[48]; int nl = 0;
    lists[nl] = c->univ; lkey[nl++] = 0;
    struct wnode *raiz = c->n_amb ? raiz_sombra(n) : 0; const struct wambr *mapa = c->n_amb ? amb_en(c, raiz ? raiz : c->d->root) : 0;   /* SOMA_986 */
    if (c->espl && (n->shadow || (n->parent && n->parent->shadow) || (raiz && wd_attr(n, "part")))) { lists[nl] = c->espl; lkey[nl++] = 0; }
    if (n->tag) { lists[nl] = c->tagt[n->tag]; lkey[nl++] = 0; }
    const char *id = wd_attr(n, "id");
    if (id && *id) { uint32_t h = wu_hash(id, wu_strlen(id)); lists[nl] = c->idt[h & (WC_HB351 - 1)]; lkey[nl++] = h; }
    for (const struct wattr *t = n->attrs; t; t = t->next) { uint32_t h = at_clave(t->name); struct wrule *r = c->att[h & 255]; if (!r) continue; int dup = 0; for (int q = 1; q < nl; q++) if (lkey[q] == h) dup = 1; if (!dup && nl < 48) { lists[nl] = r; lkey[nl++] = h; } }
    const char *cl = wd_attr(n, "class");
    struct wrule *clists[256]; uint32_t ckey[256]; int ncl = 0;      /* SOMA_992: eran 16: con mas clases (Tailwind) las ultimas no valian */
    if (cl) { const char *p = cl; while (*p && ncl < 256) { while (wu_isspace(*p)) p++; const char *s = p; while (*p && !wu_isspace(*p)) p++; if (p > s) { uint32_t h = wu_hash(s, (uint32_t)(p - s)); int dup = 0; for (int q = 0; q < ncl; q++) if (ckey[q] == h) dup = 1; if (!dup) { ckey[ncl] = h; clists[ncl++] = c->clst[h & (WC_HB351 - 1)]; } } } }
    for (int li = 0; li < nl + ncl; li++) {
        struct wrule *r = li < nl ? lists[li] : clists[li - nl];
        uint32_t key = li < nl ? lkey[li] : ckey[li - nl];
        for (; r; r = r->bnext) {
            if (key && r->khash != key) continue;
            if (r->mq && !(c->mq[r->mq].hay_cq ? mq_vale(c, r->mq, st->cqn) : c->mq[r->mq].ok)) continue;
            if (c->abl && !anc_may351(c, r->sel)) continue;
            if (!amb_vale(c, r, n, raiz, mapa) || !casa(r->sel, n)) continue;
            if (r->ini) { if (!r->sel->pe && nini < 16) ri[nini++] = r; continue; }   /* SOMA_964 */
            if (r->sel->pe >= 16) { if (npt < 40) { rpt[npt] = r; ptk[npt++] = (uint8_t)(r->sel->pe - 16); } continue; }   /* SOMA_990 */
            if (r->sel->pe == 9) { if (nin < 12) rin[nin++] = r; continue; }   /* SOMA_1319: ::first-letter */
            if (r->sel->pe == 8) { if (nbd < 12) rbd[nbd++] = r; continue; }   /* SOMA_978: ::backdrop */
            if (r->sel->pe) { if (r->sel->pe & 4) st->clearfix = 1; int pk = (r->sel->pe & 3) - 1; if (pk >= 0 && pk < 3 && npm[pk] < 24) pm[pk][npm[pk]++] = r; continue; }   /* SOMA_188 */
            if (nm < c->match_cap) m[nm++] = r;
        }
    }
    /* orden: origen, especificidad, aparicion (insercion; listas casi ordenadas) */
    reglas_ordena(c, m, nm, 0);
    int ninl = 0; const char *sty = wd_attr(n, "style");
    struct wdecl *muchas = 0;                                      /* SOMA_1119: duckduckgo.com pone mas de 400 variables en el style de <html>: de 96 en adelante se perdian */
    if (sty && *sty) {
        uint32_t sl = wu_strlen(sty); int k = 1; if (sl > 300) for (uint32_t i = 0; i < sl; i++) k += sty[i] == ';';
        if (k > 96) muchas = (struct wdecl *)kmalloc((size_t)k * sizeof *muchas);
        ninl = muchas ? parse_decls(c, sty, sty + sl, muchas, k) : parse_decls(c, sty, sty + sl, tmpd, 96);
    }
    struct actx a; a.par = par; a.c = c; a.lc.root_px = (n->tag == WT_HTML || !c->root_px) ? (int)WZ(16) : c->root_px; a.lc.vw = c->vw;   /* SOMA_346: rem = letra de <html> */ a.lc.vh = c->vh; a.lc.font_px = par->font_px;
    c->creset[0] = c->cinc[0] = c->cset[0] = 0;
    if (c->usa_cq && st->cqn && st->cqn->cq_ok) { a.lc.cqw = st->cqn->cqw; a.lc.cqh = st->cqn->cqh; } else { a.lc.cqw = c->vw; a.lc.cqh = c->vh; }
    if (st->en_svg && nm < c->match_cap) {                               /* SOMA_979: en un dibujo, los atributos valen como la regla de menos peso de la pagina */
        static const struct { const char *k; int p; } AT[] = { { "font-size", PR_FONT_SIZE }, { "font-family", PR_FONT_FAMILY }, { "font-weight", PR_FONT_WEIGHT }, { "font-style", PR_FONT_STYLE }, { "letter-spacing", PR_LETTER_SPACING }, { "color", PR_COLOR },
            { "display", PR_DISPLAY }, { "visibility", PR_VISIBILITY }, { "opacity", PR_OPACITY }, { "pointer-events", PR_POINTER_EVENTS }, { "text-decoration", PR_TEXT_DECORATION }, { "cursor", PR_CURSOR } };
        static struct wrule R; static struct wdecl AD[12]; static char px[24]; int k = 0;
        for (const struct wattr *t = n->attrs; t && k < 12; t = t->next) for (unsigned i = 0; i < sizeof AT / sizeof *AT; i++) if (t->val && wu_streq(t->name, AT[i].k)) {
            struct wdecl *d = &AD[k++]; memset(d, 0, sizeof *d); d->prop = AT[i].p; d->val = t->val; d->vlen = wu_strlen(t->val);
            if (d->prop == PR_FONT_SIZE && d->vlen && d->vlen < 20 && wu_isdigit(t->val[d->vlen - 1])) { memcpy(px, t->val, d->vlen); memcpy(px + d->vlen, "px", 3); d->val = px; d->vlen += 2; }
            break; }
        if (k) { memset(&R, 0, sizeof R); R.decls = AD; R.nd = k; R.origin = 1; int en = 0; while (en < nm && m[en]->origin == 0) en++; for (int i = nm; i > en; i--) m[i] = m[i - 1]; m[en] = &R; nm++; }
    }
    if ((n->attrs || n->tag == WT_TD || n->tag == WT_TH) && !st->en_svg && nm < c->match_cap) {   /* SOMA_993 */
        static struct wrule R; static struct wdecl PD[24]; static char tx[1200]; uint32_t tn = ph_texto(n, tx, sizeof tx);
        if (tn) { int k = parse_decls(c, tx, tx + tn, PD, 24); if (k > 0) { memset(&R, 0, sizeof R); R.decls = PD; R.nd = k; R.origin = 1; int en = 0; while (en < nm && m[en]->origin == 0) en++; for (int i = nm; i > en; i--) m[i] = m[i - 1]; m[en] = &R; nm++; } }
    }
    cascade_pass(c, st, &a, m, nm, muchas ? muchas : tmpd, ninl, 0);
    if (c->ncapas) reglas_ordena(c, m, nm, 1);                    /* con !important, las capas mandan al reves */
    cascade_pass(c, st, &a, m, nm, muchas ? muchas : tmpd, ninl, 1);
    if (muchas) kfree(muchas);
    vars_hijos(c, st, par);
    if (st->display == D_TABLE && st->ta_kw >= 6) ta_pon(st, 0);  /* SOMA_993: una tabla no hereda el centrado de <center>: ella se centra, su texto no */
    for (int i = 0; i < 4; i++) if (st->border_color[i] == 1 && (st->border_style[i] < BE_SURCO || st->border_style[i] > BE_SALIDO)) st->border_color[i] = st->color;
    apply_presentational(&a, n, st);
    font_resolve(c, st);         /* SOMA_348_FUENTES_WEB */
    if ((st->tapado & 2) || ((st->tapado & 1) && (st->position == P_ABSOLUTE || st->position == P_FIXED))) st->visibility = 1;
    tf_fija(st); fo_fija(&a, st); ef_fija(&a, st); bi_fija(&a, st); pi_fija(&a, st); if (st->estira) es_fija(st);
    st->oculto = par->oculto || st->display == D_NONE;
    if (c->anima && (n->mov || st->tr[1] || st->an[0])) {      /* SOMA_964: antes de seguir, para que los hijos hereden lo que se ve */
        if (nini) { static struct wstyle I; I = *st; sort_rules(c, ri, nini); a.lc.font_px = st->font_px; cascade_pass(c, &I, &a, ri, nini, 0, 0, 0); cascade_pass(c, &I, &a, ri, nini, 0, 0, 1); for (int i = 0; i < 4; i++) if (I.border_color[i] == 1) I.border_color[i] = I.color; tf_fija(&I); fo_fija(&a, &I); ef_fija(&a, &I); c->anima(c->anima_ud, n, st, par, &I); }
        else c->anima(c->anima_ud, n, st, par, 0);
    }
    counters_after_cascade(c);   /* SOMA_188 */
    if (n->tag == WT_OL || n->tag == WT_UL) { int *lv = cnt_slot(c, "list-item", 9, 1); if (lv) *lv = 0; }
    if (st->display == D_LIST_ITEM) { int *lv = cnt_slot(c, "list-item", 9, 1); if (lv) (*lv)++; }
    wc_est_gen++; wc_svg_gen += st->en_svg; if (wd_attr(n, "inert")) st->inerte = 1;
    if ((n->f3 & F3_LLENA) && n->tag != WT_HTML) {                        /* SOMA_1037: lo que la norma pone a :fullscreen, y gana a la pagina */
        static const struct wlen CERO = { 0, 0, LK_VAL, 0, 0 }, TODO = { 0, 10000, LK_VAL, 0, 0 }; st->position = P_FIXED; st->floating = 0; if (st->display == D_INLINE || st->display == D_CONTENTS || st->display == D_NONE) st->display = D_BLOCK;
        st->left = st->right = st->top = st->bottom = CERO; for (int i = 0; i < 4; i++) st->margin[i] = CERO;
        st->width = st->height = TODO; st->min_w = st->min_h = CERO; st->max_w.kind = st->max_h.kind = LK_NONE; st->box_sizing = 1; st->ar_w = st->ar_h = 0; st->w_hay = st->h_hay = 1;
        st->tf = 0; memset(st->tfi, 0, sizeof st->tfi); st->tf_hay = st->tf_cx = 0; st->tr_x.kind = st->tr_y.kind = LK_AUTO; if (n->tag == WT_VIDEO || n->tag == WT_IMG) st->obj_fit = 1; if (n->tag == WT_VIDEO) st->bg_color = 0xFF000000u;
        if (n->tag == WT_IFRAME) for (int i = 0; i < 4; i++) { st->border_style[i] = 0; st->padding[i] = CERO; }
    }
    if (n->f2 & (F2_POP | F2_MODAL) || (n->f3 & F3_LLENA)) {                                   /* SOMA_978: abierto encima de todo: ya no es inerte; y su ::backdrop */
        st->inerte = 0; st->bd_col = n->f3 & F3_LLENA ? 0xFF000000u : n->f2 & F2_MODAL ? 0x1A000000u : 0;
        if (nbd) {
            if (!c->phst) c->phst = (struct wstyle *)wa_alloc(&c->d->ar, sizeof *c->phst);
            struct wstyle *ph = c->phst;
            if (ph) {
                init_style(ph, st); ph->bg_color = st->bd_col; ph->opacity = 255; sort_rules(c, rbd, nbd); c->pc_len = -1;
                struct actx pa; pa.par = st; pa.c = c; pa.lc = a.lc; pa.lc.font_px = st->font_px; cascade_pass(c, ph, &pa, rbd, nbd, 0, 0, 0); cascade_pass(c, ph, &pa, rbd, nbd, 0, 0, 1);
                st->bd_col = ph->display == D_NONE ? 0 : (ph->bg_color & 0xFFFFFF) | ((ph->bg_color >> 24) * ph->opacity / 255) << 24;
            }
        }
    }
    st->ph_color = 0; st->ph_italic = st->ph_bold = -1;
    /* SOMA_345_NAVEGADOR_REAL: <noscript> nunca se dibuja aunque el CSS de la pagina le de display (como Chrome y Firefox con JavaScript).
     * El analizador guarda su contenido como texto en bruto: el reto de Fastly de PyPI pone "noscript { display: flex; height: 100vh }"
     * y salia el HTML en crudo a pantalla completa, con el mensaje de verdad debajo. */
    if (n->tag == WT_NOSCRIPT) st->display = D_NONE;
    if (npm[2] && (n->tag == WT_INPUT || n->tag == WT_TEXTAREA)) {   /* SOMA_188: ::placeholder -> color/estilo del texto indicativo */
        if (!c->phst) c->phst = (struct wstyle *)wa_alloc(&c->d->ar, sizeof *c->phst);
        struct wstyle *ph = c->phst;
        if (ph) {
            init_style(ph, st); ph->color = 0x01000000u; ph->italic = 2; ph->bold = 2;
            sort_rules(c, pm[2], npm[2]); c->pc_len = -1;
            struct actx pa; pa.par = st; pa.c = c; pa.lc.root_px = c->root_px ? c->root_px : (int)WZ(16); pa.lc.vw = c->vw; pa.lc.vh = c->vh; pa.lc.font_px = st->font_px;
            cascade_pass(c, ph, &pa, pm[2], npm[2], 0, 0, 0); cascade_pass(c, ph, &pa, pm[2], npm[2], 0, 0, 1);
            if (ph->color != 0x01000000u) st->ph_color = ph->color ? ph->color : 0x00000001u;
            if (ph->italic != 2) st->ph_italic = (int8_t)(ph->italic != 0);
            if (ph->bold != 2) st->ph_bold = (int8_t)(ph->bold != 0);
        }
    }
    if (npt) for (int k = 0; k < PT_N; k++) { struct wrule *q[40]; int j = 0; for (int i = 0; i < npt; i++) if (ptk[i] == k) q[j++] = rpt[i]; if (j) parte_haz(c, n, st, k, q, j); }   /* SOMA_990 */
    for (int pk = 0; pk < 2; pk++) {
        if (npm[pk] && st->display != D_NONE && !(n->flags & WNF_VOID) && n->tag != WT_IMG && n->tag != WT_INPUT && n->tag != WT_TEXTAREA && n->tag != WT_SELECT && n->tag != WT_IFRAME && n->tag != WT_VIDEO && n->tag != WT_CANVAS && n->tag != WT_SVG)
            compute_pseudo(c, n, st, pm[pk], npm[pk], pk);
        else if (st->pse[pk] && st->pse[pk]->st) st->pse[pk]->st->display = D_NONE;
    }
    if (nin && (st->display == D_BLOCK || st->display == D_LIST_ITEM || st->display == D_INLINE_BLOCK || st->display == D_TABLE_CELL)) compute_pseudo(c, n, st, rin, nin, 2);      /* SOMA_1319 */
    else if (st->pse[2] && st->pse[2]->st) st->pse[2]->st->display = D_NONE;
    /* SOMA_1039: display: -webkit-box: en vertical y con -webkit-line-clamp es un bloque que ensena sus primeras lineas; en vertical sin ella, una columna; el
     * recorte no vale fuera de ahi. Antes era siempre una fila: la descripcion de Vimeo salia en diez columnas */
    st->rec_l = 0;
    if (st->bfc == 2) { st->flex_wrap = 0; st->flex_dir = st->box_v ? 2 : 0; if (st->box_v && st->line_clamp) { st->rec_l = st->line_clamp; st->display = st->display == D_FLEX ? D_BLOCK : D_INLINE_BLOCK; st->bfc = 1; } }
    st->dis0 = st->display;
    /* SOMA_988: si un eje recorta, el otro no puede quedarse en visible: pasa a auto (salvo con clip) */
    if (n->tag != WT_HTML && n->tag != WT_BODY) { if (st->overflow_x && !st->overflow_y && !(st->ov_clip & 1)) st->overflow_y = 2; else if (st->overflow_y && !st->overflow_x && !(st->ov_clip & 2)) st->overflow_x = 2; }
    /* flotantes y posicion absoluta bloquean el display */
    if ((st->floating || st->position == P_ABSOLUTE || st->position == P_FIXED) && st->display != D_NONE) {
        if (st->display == D_INLINE || st->display == D_INLINE_BLOCK) st->display = D_BLOCK;
        else if (st->display == D_INLINE_FLEX) st->display = D_FLEX; else if (st->display == D_INLINE_GRID) st->display = D_GRID;
        else if (st->display == D_INLINE_TABLE) st->display = D_TABLE;
    }
    n->flags &= (uint16_t)~WNF_DIRTY;
}

/* SOMA_188: <slot> del arbol sombra de h al que se asigna el hijo n (o NULL) */
static const struct wnode *slot_for(const struct wnode *h, const struct wnode *n)
{
    const char *want = n->type == WN_ELEM ? wd_attr(n, "slot") : 0; if (want && !*want) want = 0;
    const struct wnode *sr = h->shadow;
    for (const struct wnode *q = sr->first; q; ) {
        if (q->type == WN_ELEM && q->name && wu_streq(q->name, "slot")) { const char *nm = wd_attr(q, "name"); if (nm && !*nm) nm = 0; if ((!want && !nm) || (want && nm && wu_streq(want, nm))) return q; }
        if (q->first) { q = q->first; continue; }
        while (q && q != sr && !q->next) q = q->parent;
        if (!q || q == sr) break;
        q = q->next;
    }
    return 0;
}
/* SOMA_1022_RANURAS: el padre en lo que se ve: lo que se mete en un <slot> cuelga del slot, y no del componente. Para saber que hay alrededor de
 * donde se pulsa (un <button> dentro del componente con su texto fuera); de la sombra se sale al componente, que ya es el parent de su raiz */
struct wnode *wc_padre(const struct wnode *n)
{
    if (!n || !n->parent) return 0;
    if (n->parent->type == WN_ELEM && n->parent->shadow && n != n->parent->shadow) { const struct wnode *z = slot_for(n->parent, n); if (z) return (struct wnode *)(uintptr_t)z; }
    return n->parent;
}
int wc_nivel(const struct wcss *c) { return c->nivel; }
int wc_corta(const struct wcss *c) { return c->corta; }      /* SOMA_1036: 1 = la ultima pasada solo ha rehecho lo marcado: wc_mueve ha dicho todo lo que mueve */
void (*wc_mueve)(struct wnode *n);
int wc_movido(const struct wcss *c) { return c->movido; }      /* SOMA_1034 */
void wc_vista(struct wcss *c, int vw, int vh) { if (c) { c->vw = vw; c->vh = vh; } }
int g_inc_no; uint32_t g_inc_n, g_inc_pasadas[2], g_inc_porque[16];                         /* SOMA_994: para comprobar y medir */
void wc_inc_pide(struct wcss *c) { if (c) c->inc_si = 1; }
void wc_compute(struct wcss *c, int vw, int vh)
{
    if (!c) return;
    c->vw = vw; c->vh = vh; mq_repasa(c);
    if (c->inc) memset(c->inc->her, 0, sizeof c->inc->her);
    if (c->inc_listo && !c->inc_todo) has_acaba(c); else if (c->inc) { c->inc->npen = 0; c->inc->obra = 0; memset(c->inc->tab, 0, sizeof c->inc->tab); }
    uint32_t fr = inc_firma(c), rg = (uint32_t)c->nrules * 31u + (uint32_t)c->order;
    int puede = c->inc_si && c->inc && c->inc_listo && !c->inc_todo && !g_inc_no && c->npar < 800, inc = puede && fr == c->inc_firma, mas = 0;
    if (puede && !inc && !c->inc_quita && c->nrules >= c->inc_nr && inc_otros(c) == c->inc_ot) inc = mas = inc_solo_mas(c);      /* solo hay reglas de mas */
    if (!inc) g_inc_porque[!c->inc_si ? 0 : !c->inc_listo ? 1 : c->inc_todo ? c->inc_todo : c->inc_reglas != rg ? 4 : 5]++;
    c->inc_si = 0; int root_px = c->root_px;
    uint32_t rg0 = c->inc_reglas; if (mas) { for (int i = c->inc_nr; i < c->nrules; i++) { s_inc_x = c->rules[i]->sel; inc_sel(c->inc, c->rules[i]->sel, 0, 0); hrm_apunta(c->inc, c->rules[i]->sel); } s_inc_x = 0; c->inc_reglas = rg; }
    else if (!c->inc || rg != c->inc_reglas) { inc_prepara(c); c->inc_reglas = rg; }
    if (!inc) c->inc_nmq = c->nmq;
otra:
    c->corta = (uint8_t)inc; c->nivel = inc ? NIV_NADA : NIV_MUEVE; c->seudo = c->movido = 0; c->cnt_fijo = inc && !c->d->muta; c->cnt_todos = 0; const int li0 = c->usa_li;
    if (inc && !c->cnt_fijo && (c->usa_cnt || c->usa_li)) {              /* SOMA_1038: antes, con una sola lista numerada con contadores, meter cualquier cosa rehacia los estilos de toda la pagina */
        c->cnt_todos = 1; for (struct wnode *n = c->d->root; n; n = wd_walk_next(n, 0)) if (n->type == WN_ELEM && n->st && (n->st->cnt || (c->usa_li && (n->st->display == D_LIST_ITEM || n->tag == WT_OL || n->tag == WT_UL)))) im(n, 0);
    }
    c->root_px = inc ? root_px : 0;   /* SOMA_346: se fija al calcular <html> */
    vcache_clear152(); cbloom_new_gen152(); s_preg = c->preg;
    if (!c->indice || fr != c->inc_firma || rg0 != rg) { build_index(c); c->indice = 1; }   /* SOMA_994: con las mismas reglas, el mismo indice */
    c->ncnt = 0; if (!inc) c->npar = 0;   /* SOMA_188; SOMA_994: los que no se rehacen siguen usando las suyas */
    struct wstyle *root = (struct wstyle *)kmalloc(sizeof(struct wstyle));
    struct wdecl *tmpd = (struct wdecl *)kmalloc(sizeof(struct wdecl) * 96);
    if (!root || !tmpd) { if (root) kfree(root); if (tmpd) kfree(tmpd); return; }
    s_ambito = 0;
    c->cast = 2048; c->nast = 0;   /* SOMA_351: filtro de antepasados; sin memoria se calcula sin el */
    c->abl = g_wc351_off ? 0 : (uint16_t *)kmalloc(sizeof(uint16_t) * ABL_N351); c->ast = (struct wnode **)kmalloc(sizeof(struct wnode *) * (size_t)c->cast);
    if (!c->abl || !c->ast) { if (c->abl) kfree(c->abl); c->abl = 0; }
    else memset(c->abl, 0, sizeof(uint16_t) * ABL_N351);
    memset(root, 0, sizeof(*root)); root->font_px = (int)WZ(16); root->peso = 400; root->fancho = 1000; root->tab_n = 8; root->serif = c->remates; root->color = 0xFF000000u; root->spacing_h = root->spacing_v = g_wl181_off ? 2 : 0;   /* SOMA_181: border-spacing inicial 0 (la hoja base lo pone a 2px en <table>) */
    struct wnode *docn = c->d->root; ti_abre();
    for (struct wnode *n = docn->first; n; ) {
        if (n->type == WN_ELEM && !(inc && inc_salta(c, n))) {
            const struct wnode *pn = n->parent; if (wd_is_shadow_root(pn)) pn = pn->parent;   /* SOMA_188: el arbol sombra hereda del anfitrion */
            else if (pn && pn->shadow) { const struct wnode *sl = slot_for(pn, n); if (sl && sl->st) pn = sl; }   /* un hijo asignado a un <slot> hereda del slot */
            const struct wstyle *par = (pn && pn->st) ? pn->st : root;
            if (c->abl) abl_enter351(c, n);
            static struct wstyle antes, seu[3]; int habia = inc && n->st != 0, hs[3] = { 0, 0, 0 }; if (habia) antes = *n->st;
            if (habia) for (int k = 0; k < 3; k++) if (antes.pse[k] && antes.pse[k]->st) { seu[k] = *antes.pse[k]->st; hs[k] = 1; }
            int sub = n->f2 & F2_E_SUB; n->f2 &= (uint16_t)~(F2_E_YO | F2_E_SUB);
            c->cnt_ve = 0; c->seudo = 0; compute_node(c, n, par, tmpd); g_inc_n++; n->st->cnt = c->cnt_ve; if (n->st->col_n > 1 || n->st->col_w > 0) c->usa_cols = 1;
            if (inc && !(c->cnt_todos && li0 == c->usa_li) && !(c->cnt_fijo && habia && antes.cnt == c->cnt_ve && antes.display == n->st->display) && (((habia ? antes.cnt : 0) | c->cnt_ve) || (c->usa_li && n->st->display == D_LIST_ITEM && !(habia && antes.display == D_LIST_ITEM && !c->d->muta)))) {      /* SOMA_1034: un <li> que ya contaba y sigue en su sitio no cambia la cuenta de nadie */ inc = 0; g_inc_porque[3]++; goto rehaz; }     /* los contadores van en orden: si toca a uno que cuenta o que lo ensena, todo */
            if (c->abl) abl_push351(c, n);
            if (inc) {                                                    /* SOMA_1034; SOMA_1036: de todos, y los que mueven quedan marcados */
                int v = habia ? rp_nivel(c, n, &antes, n->st) : NIV_MUEVE;
                for (int k = 0; k < 3 && v < NIV_MUEVE; k++) { struct wnode *q = n->st->pse[k]; if (!q || !q->st) continue; int u = hs[k] ? rp_nivel(c, q, &seu[k], q->st) : q->st->display == D_NONE ? NIV_NADA : NIV_MUEVE; if (u > v) v = u; if (u == NIV_PINTA && wc_retoca) wc_retoca(q, &seu[k], q->st); }
                if (c->seudo) v = NIV_MUEVE;
                if (v == NIV_PINTA && wc_retoca && memcmp(&antes, n->st, sizeof antes)) wc_retoca(n, &antes, n->st);
                if (v == NIV_MUEVE && wc_mueve) wc_mueve(n);
                if (v > c->nivel) c->nivel = v;
            }
            if (inc) {
                if (sub) im_hijos(n, 1); else if (!habia || !hereda_igual(&antes, n->st)) im_hijos(n, 0); else if (memcmp(&antes, n->st, sizeof antes)) for (struct wnode *h = n->first; h; h = h->next) if (h->type == WN_ELEM && h->st && h->st->her_raro) im(h, 0);
                if (n->tag == WT_HTML && n->st && (n->st->font_px > 0 ? n->st->font_px : (int)WZ(16)) != root_px) { inc = 0; goto rehaz; }      /* cambia lo que vale un rem: todo */
            }
            /* SOMA_346_NAVEGADOR_RENDER: rem se mide con la letra calculada de <html>, no con 16 px fijos. 20minutos pone
             * html{font-size:10px} y todo en rem: en SOMA la pagina salia un 60 % mas grande. */
            if (n->tag == WT_HTML && n->st && n->st->esquema == 2 && n->st->color == 0xFF000000u) n->st->color = 0xFFFFFFFFu;      /* SOMA_1319: en una pagina oscura la letra es clara si no se dice otra */
            if (n->tag == WT_HTML && n->st && !c->root_px) c->root_px = n->st->font_px > 0 ? n->st->font_px : (int)WZ(16);
        }
        if (n->type == WN_ELEM && (n->first || (n->shadow && n->shadow->first))) { n = wd_walk_next(n, docn); continue; }
        n = wd_walk_next(n, docn);
    }
    if (0) { rehaz: if (c->abl) kfree(c->abl); if (c->ast) kfree(c->ast); c->abl = 0; c->ast = 0; c->nast = c->cast = 0; kfree(root); kfree(tmpd); goto otra; }
    s_ti_vez = 0;
    c->inc_nmq = c->nmq; c->inc_firma = fr; inc_guarda(c); c->inc_quita = 0; c->inc_listo = c->inc != 0; c->inc_todo = 0; g_inc_pasadas[inc]++;
    kfree(root); kfree(tmpd);
    if (c->abl) kfree(c->abl);
    if (c->ast) kfree(c->ast);
    c->abl = 0; c->ast = 0; c->nast = c->cast = 0;
}

/* ============================ consultas ============================ */
/* SOMA_152_WEB_FLUIDO: cache real (antes cada querySelector/matches/closest compilaba el selector de nuevo en el arena del
 * documento: memoria que solo se libera al salir de la pagina; con scripts que consultan el DOM en bucle se agotaba). */
static struct wsel *cached_sel(struct wcss *c, const char *sel, uint32_t n)
{
    if (!c) return 0;                                                       /* SOMA_1016: un documento sin estilos (HTML de un proyecto en jsrun) */
    uint32_t h = 2166136261u;
    for (uint32_t i = 0; i < n; i++) { h ^= (uint8_t)sel[i]; h *= 16777619u; }
    h = (h ^ (h >> 13)) & 511u;
    if (!c->stab) {
        c->stab = (struct wsel **)kmalloc(sizeof(struct wsel *) * 512u);
        c->stab_key = (const char **)kmalloc(sizeof(const char *) * 512u);
        if (!c->stab || !c->stab_key) { if (c->stab) kfree(c->stab); if (c->stab_key) kfree(c->stab_key); c->stab = 0; c->stab_key = 0; }
        else { memset(c->stab, 0, sizeof(struct wsel *) * 512u); memset(c->stab_key, 0, sizeof(const char *) * 512u); }
    }
    if (c->stab && c->stab[h] && c->stab_key[h] && wu_strneq(c->stab_key[h], sel, n) && c->stab_key[h][n] == 0) return c->stab[h];
    struct wsel *r = compile_selector(c, sel, n);
    if (r && c->stab) { const char *k = wa_strndup(&c->d->ar, sel, n); if (k) { c->stab[h] = r; c->stab_key[h] = k; } }
    return r;
}

/* SOMA_1324: 0 = no es un selector (querySelector y compania dan SyntaxError: jQuery busca entonces a su manera "div:visible" o "li:eq(0)", que
 * antes salian sin nada). Los de letras, cifras, guiones, puntos, almohadillas y espacios se miran de una pasada; del resto se recuerdan 64. */
int wc_sel_vale(const char *s)
{
    static uint64_t vistos[64]; const char *p = s; int algo = 0;
    for (;; p++) {
        char ch = *p; if (!ch) { if (algo) return 1; break; }
        if (wu_isalpha(ch) || ch == '_') { algo = 1; continue; }
        if (ch == ' ') continue;
        if ((ch == '.' || ch == '#') && (wu_isalpha(p[1]) || p[1] == '_')) continue;
        if (algo && (wu_isdigit(ch) || ch == '-') && p > s && (wu_isalnum(p[-1]) || p[-1] == '-' || p[-1] == '_')) continue;
        break;
    }
    uint64_t h = 1469598103934665603ull; uint32_t n = 0; for (; s[n]; n++) { h ^= (uint8_t)s[n]; h *= 1099511628211ull; }
    uint64_t *v = &vistos[(h ^ (h >> 29)) & 63u]; if (*v == h) return 1;
    if (!sv_lista(s, s + n, 0)) return 0;
    *v = h; return 1;
}
/* 1 = acaba en un pseudoelemento (::slotted(a), ::part(x)): ninguna busqueda da nada */
static int sel_seudo(const char *p, const char *e) { int d = 0; for (; p + 1 < e; p++) { if (*p == '\\') { p++; continue; } if (*p == '[' || *p == '(') d++; else if (*p == ']' || *p == ')') d--; else if (!d && *p == ':' && p[1] == ':') return 1; } return 0; }
static int query_one(struct wcss *c, struct wnode *root, const char *sel, struct wnode **out, int max, int first_only, int *count)
{
    const char *p = sel, *e = sel + wu_strlen(sel);
    struct wsel *list[64]; int nl = 0; s_anfi = 0; s_ambito = root->type == WN_ELEM && root->tag != WT_HTML && !wd_is_shadow_root(root) && root->parent ? root : 0;   /* SOMA_986 */
    while (p < e && nl < 64) {
        const char *r = p; int d = 0; while (r < e && !(*r == ',' && !d)) { if (*r == '(' || *r == '[') d++; else if (*r == ')' || *r == ']') d--; r++; }
        if (sel_seudo(p, r)) { p = r + 1; continue; }
        struct wsel *s = cached_sel(c, p, (uint32_t)(r - p));
        if (!s) return 0;
        list[nl++] = s; p = r + 1;
    }
    for (struct wnode *n = root->first; n; ) {
        if (n->type == WN_ELEM) {
            for (int i = 0; i < nl; i++) if (!list[i]->pe && match_from(list[i], 0, n)) { if (*count < max && out) out[*count] = n; (*count)++; if (first_only) return 1; break; }
        }
        if (n->type == WN_ELEM && n->first) { n = n->first; continue; }
        while (n && n != root && !n->next) n = n->parent;
        if (!n || n == root) break;
        n = n->next;
    }
    return 1;
}

int wc_query(struct wcss *c, struct wnode *root, const char *sel, struct wnode **out, int max, int first_only)
{
    int count = 0;
    if (!c || !root || !sel) return 0;
    cbloom_new_gen152();
    size_t mark = 0; (void)mark;
    ti_abre(); query_one(c, root, sel, out, max, first_only, &count); s_ti_vez = 0;
    return count > max ? max : count;
}

int wc_matches(struct wcss *c, struct wnode *n, const char *sel)
{
    cbloom_new_gen152(); s_anfi = 0; s_ambito = n;
    const char *p = sel, *e = sel + wu_strlen(sel);
    while (p < e) {
        const char *r = p; int d = 0; while (r < e && !(*r == ',' && !d)) { if (*r == '(' || *r == '[') d++; else if (*r == ')' || *r == ']') d--; r++; }
        struct wsel *s = sel_seudo(p, r) ? 0 : cached_sel(c, p, (uint32_t)(r - p));
        if (s && !s->pe && match_from(s, 0, n)) return 1;                    /* SOMA_1324: a:hover::after no es ningun elemento */
        p = r + 1;
    }
    return 0;
}
int wc_letra_dibujo(const struct wcss *c, const struct wstyle *st)
{
    const char *q = c && st ? wc_ffam(c, st) : 0; char f[48]; uint32_t n = 0;
    while (q && q[n] && q[n] != ',' && n < sizeof f - 1) { f[n] = q[n]; n++; }       /* solo la primera: la lista de Bootstrap acaba en "Segoe UI Symbol" y se perdia media pagina (autoscout24.es) */
    f[n] = 0; return n && (wu_findi(f, "material") || wu_findi(f, "icon") || wu_findi(f, "symbol") || wu_findi(f, "awesome") || wu_findi(f, "glyph"));
}
