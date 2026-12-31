#ifndef SOMA_WEB_CSS_H
#define SOMA_WEB_CSS_H
#include "web_dom.h"

enum { FO_IMG, FO_POS, FO_SIZE, FO_REP, FO_ATT, FO_ORI, FO_CLIP };      /* struct wstyle.fo */
enum { LK_AUTO = 0, LK_VAL = 1, LK_NONE = 2, LK_FR = 3, LK_FIT = 4, LK_MINC = 5, LK_MAXC = 6, LK_FITC = 7 };   /* SOMA_181: LK_FIT (fit-content / max-content) y LK_MINC (min-content) solo en width */
struct wlen { int32_t px; int32_t pct; uint8_t kind, pf; uint16_t ex; };   /* SOMA_1008: pf: lo que le falta a pct, en 1/128 de 1/100 % (con el signo de pct) */
           /* pct en 1/100 % ; fr: px = fr*100 ; ex: SOMA_530_CSS (min/max/clamp) */
/* SOMA_530_CSS: min(), max() y clamp() que mezclan % con px no se pueden resolver al calcular el estilo (falta el ancho del
 * contenedor): px y pct quedan como aproximacion para quien no lo mire, y ex apunta a la expresion entera, que se evalua con la base
 * de verdad en la maquetacion (wc_expr_eval). */
int wc_expr_eval(uint16_t ex, int base);
/* SOMA_530_CSS: CSS.supports(prop, valor) (b != 0) o CSS.supports("(cond) and ...") (b == 0); 1 = si */
struct wcss;
int wc_supports(struct wcss *c, const char *a, uint32_t an, const char *b, uint32_t bn);

enum { D_NONE = 0, D_BLOCK, D_INLINE, D_INLINE_BLOCK, D_LIST_ITEM, D_FLEX, D_INLINE_FLEX, D_TABLE, D_TABLE_ROW,
       D_TABLE_CELL, D_TABLE_GROUP, D_TABLE_CAPTION, D_GRID, D_CONTENTS, D_INLINE_TABLE, D_INLINE_GRID };
enum { P_STATIC = 0, P_RELATIVE, P_ABSOLUTE, P_FIXED, P_STICKY };
enum { FL_NONE = 0, FL_LEFT, FL_RIGHT };
enum { TA_LEFT = 0, TA_CENTER, TA_RIGHT, TA_JUSTIFY };
enum { WS_NORMAL = 0, WS_NOWRAP, WS_PRE, WS_PRE_WRAP, WS_PRE_LINE };
enum { VA_BASELINE = 0, VA_TOP, VA_MIDDLE, VA_BOTTOM, VA_SUB, VA_SUPER, VA_TEXT_TOP, VA_TEXT_BOTTOM, VA_LARGO };
enum { LS_DISC = 0, LS_CIRCLE, LS_SQUARE, LS_DECIMAL, LS_NONE, LS_ALPHA, LS_ROMAN, LS_UALPHA, LS_UROMAN, LS_DZ, LS_CIERRA, LS_ABRE };   /* los 4 ultimos: SOMA_972 */
enum { JC_START = 0, JC_END, JC_CENTER, JC_BETWEEN, JC_AROUND, JC_EVENLY, JC_INI, JC_FIN };   /* SOMA_1019: JC_INI y JC_FIN: start y end, que no dependen de *-reverse */
enum { AI_STRETCH = 0, AI_START, AI_END, AI_CENTER, AI_BASELINE, AI_AUTO };

struct wvar { struct wvar *hsig; struct wvar *next; const char *name; const char *val; uint32_t nh; uint8_t tope; const struct wvar *base; };      /* base: SOMA_1323: la lista que heredo el elemento que la declara */      /* SOMA_1038: nh: wu_hash del nombre; tope: aqui empieza lo que heredan los hijos de alguien */

#define GRID_MAX_TRACKS 12   /* SOMA_181 (antes 8) */
#define GRID_MAX_ROWS 10
struct wgx { struct wlen rows[GRID_MAX_ROWS]; int8_t nrows; struct wlen auto_rows; const char *areas;
             /* SOMA_347_NAVEGADOR_GRID: nombres de lineas ("indice:nombre;" con el indice de linea antes de expandir repeat()),
              * el repeat(auto-fill/auto-fit) de las columnas (desde la pista rep_at, rep_n pistas; se expande al maquetar con el ancho
              * real) y, en un elemento, las lineas por nombre de grid-column/grid-row (0 col ini, 1 col fin, 2 fila ini, 3 fila fin) */
             int8_t rep_at, rep_n; const char *cnames, *rnames; const char *nm[4]; };   /* SOMA_181: filas y areas de una rejilla */
/* SOMA_963_TRANSFORMA (web_transf.inc): una lista de transformaciones. v: Q16 o, en los giros, 1/1000 de grado */
enum { TF_MUEVE = 1, TF_ESCALA, TF_GIRA, TF_GIRAX, TF_GIRAY, TF_SESGA, TF_MATRIZ };
#define TF_MAX 12
struct wtfop { uint8_t op; struct wlen x, y; int32_t v[6]; };
struct wtf { struct wtf *sig; uint8_t n; struct wtfop op[TF_MAX]; };
struct wmat { int64_t a, b, c, d, e, f; int dorso; };           /* x' = a x + c y + e; y' = b x + d y + f (Q16); dorso: se ve por detras */
/* SOMA_965_PINTURA (web_pintura.inc, web_fondo.inc): capas de background, sombras. Longitudes con pct en 1/100 % y px */
enum { WF_NADA = 0, WF_URL, WF_LINEAL, WF_RADIAL, WF_CONICO };
#define WF_COL 24
#define WF_CAPAS 8
#define WF_SOM 8
struct wfcol { uint32_t c; struct wlen p; uint8_t hay, sug; };       /* hay: con posicion; sug: solo un punto medio */
struct wfcapa { uint8_t tipo, norep, modo, clip, ori, fija, repite, lado, circ, ext, n; const char *url; uint32_t cc; int32_t ang;   /* norep: bit0 x, bit1 y; modo: 0 auto, 1 cover, 2 contain, 3 medidas; clip y ori: 0 borde, 1 relleno, 2 contenido, 3 texto */
    struct wlen rx, ry, cx, cy, px, py, sw, sh; struct wfcol col[WF_COL]; };
struct wfondo { uint32_t n; struct wfcapa c[WF_CAPAS]; };              /* la primera va encima */
struct wbimg { const struct wfondo *f; struct wlen corte[4], ancho[4], fuera[4]; uint8_t rep[2], lleno; };   /* SOMA_998: border-image (web_bimg.inc) */
struct wsombra { uint32_t c; int16_t x, y, b, e; uint8_t dentro; };
struct wsombras { uint32_t n; struct wsombra s[WF_SOM]; };
/* SOMA_981_EFECTOS (web_efes.inc, web_efecto.inc). v: Q16; en el giro, 1/1000 de grado; en los desenfoques, x e y, 1/16 de pixel */
enum { FI_BLUR = 1, FI_BRILLO, FI_CONTRASTE, FI_GRIS, FI_GIRO, FI_INVIERTE, FI_OPACO, FI_SATURA, FI_SEPIA, FI_SOMBRA };
#define FI_MAX 8
struct wfiop { uint8_t op; int32_t v, x, y; uint32_t c; };
struct wfilt { uint32_t n; struct wfiop o[FI_MAX]; };
enum { CL_INSET = 1, CL_ELIPSE, CL_POLIGONO };                         /* inset: 4 margenes, 4 radios x, 4 radios y. elipse: rx, ry, cx, cy; regla = es un circulo; ext: farthest-side. poligono: x, y...; regla = evenodd */
#define CL_MAX 128
struct wclipf { uint8_t tipo, regla, ext, caja; uint16_t n; struct wlen p[CL_MAX]; };
/* SOMA_967_MAQUETA: pistas de una rejilla: minimo y maximo de cada una; nombres de linea ("indice:nombre;"); repeat(auto-fill / auto-fit) */
#define WP_N 48
struct wpista { struct wlen mn, mx; };
struct wpistas { int16_t n, rep_at, rep_n, rep_fit, sub;      /* sub: SOMA_1098_ENCAJE: subgrid: las pistas son las de la rejilla de fuera (1 + las lineas con nombre que lleva) */
     const char *nom; struct wpista p[WP_N]; };
/* SOMA_979_SVG: propiedades de los dibujos. Ni se heredan ni se interpretan aqui: eso lo hace web_svg2.inc */
#define SVPLIST(X) X(FILL,"fill") X(STROKE,"stroke") X(STROKE_WIDTH,"stroke-width") X(FILL_OPACITY,"fill-opacity") X(STROKE_OPACITY,"stroke-opacity") X(LINECAP,"stroke-linecap") X(LINEJOIN,"stroke-linejoin") \
 X(MITER,"stroke-miterlimit") X(DASH,"stroke-dasharray") X(DASHOFF,"stroke-dashoffset") X(FILL_RULE,"fill-rule") X(CLIP_RULE,"clip-rule") X(CLIP_PATH,"clip-path") X(MASK,"mask") X(FILTER,"filter") X(ANCHOR,"text-anchor") \
 X(DBASE,"dominant-baseline") X(ABASE,"alignment-baseline") X(STOPC,"stop-color") X(STOPO,"stop-opacity") X(PAINTO,"paint-order") X(VEFF,"vector-effect") X(MSTART,"marker-start") X(MMID,"marker-mid") X(MEND,"marker-end") X(MARK,"marker") \
 X(D,"d") X(R,"r") X(CX,"cx") X(CY,"cy") X(X,"x") X(Y,"y") X(RX,"rx") X(RY,"ry") X(TBOX,"transform-box") X(PTR,"pointer-events")
enum {
#define X(a, b) SVP_##a,
SVPLIST(X)
#undef X
    SVP_N };
struct wsvgp { const char *v[SVP_N]; };
struct wmzb { char *p; uint32_t cap; };                                 /* SOMA_987 (web_trazo.inc) */
enum { PT_BOTON = 0, PT_CARRIL, PT_ARCHIVO, PT_MARCA, PT_SELEC, PT_BARRA, PT_BARRA_B, PT_PROG, PT_PROG_V, PT_N };   /* SOMA_990 (web_partes.inc) */
enum { BE_DOBLE = 6, BE_SURCO, BE_CRESTA, BE_HUNDIDO, BE_SALIDO, BE_OCULTO };      /* SOMA_1126: double, groove, ridge, inset, outset y hidden (como none, pero en una tabla de bordes juntos quita tambien los de al lado) */
struct wstyle {
    uint16_t par[PT_N];           /* SOMA_990: el estilo de cada parte del control (wc_parte), 0 = no tiene */
    uint8_t display, position, floating, clear, visibility, overflow_x, overflow_y, white_space, text_align, ta_kw, her_raro, cnt;
    uint8_t text_decor;           /* bit0 underline, bit1 line-through, bit2 overline */
    uint8_t dec_st, dec_hay, caret_hay; int16_t dec_g, dec_off; uint32_t dec_c, caret_c;   /* SOMA_1112_SUBRAYADO: como es la raya: 0 solid, 1 double, 2 dotted, 3 dashed, 4 wavy; dec_hay: 1 color propio, 2 grosor, 4 separacion (text-underline-offset); caret-color. Van con text_decor a los hijos */
    uint8_t text_transform;       /* 0 none, 1 upper, 2 lower, 3 capitalize */
    uint8_t vertical_align, italic, bold, mono, list_style, list_inside, box_sizing;
    uint8_t estira;               /* SOMA_1123: width, height, min y max (bits 0 a 5) con stretch o -webkit-fill-available: todo el sitio, contando margenes, borde y relleno */
    uint8_t flex_dir;             /* 0 row, 1 row-rev, 2 col, 3 col-rev */
    uint8_t flex_wrap, justify, align_items, align_self, align_content;
    int16_t va_px;                /* SOMA_990: vertical-align en px (VA_LARGO): lo que sube */
    int16_t bw_e[4];              /* SOMA_989: border-width tal como se pidio (3 si no); border_w es 0 sin estilo */
    uint8_t border_style[4];      /* 0 none, 1 solid, 2 dashed, 3 dotted, 4 y 5 los de los controles y, desde SOMA_1126, los BE_ */
    uint8_t titulo_abajo, sin_vacias;    /* SOMA_1126: caption-side: bottom y empty-cells: hide (se heredan) */
    uint8_t border_collapse, text_overflow, word_break, wb_css, ow_css,   /* SOMA_1008: word-break y overflow-wrap por separado; word_break: lo que sale de los dos */
        bg_repeat, bg_size_mode, opacity;
    uint8_t grad_dir, has_grad, pointer, clearfix;
    uint8_t serif;                /* SOMA_347_NAVEGADOR_SERIF: font-family con serifa (heredado) */
    uint8_t wfam, wface;          /* SOMA_348_FUENTES_WEB: familia de @font-face (1..N, 0 = ninguna; heredada) y cara cargada que le toca (0 = aun no) */
    uint8_t sin_ap, resize, campo_auto; uint32_t acento;   /* SOMA_972: appearance:none; resize (1 none, 2 vertical, 3 horizontal); field-sizing:content; accent-color (heredado; 0 = el de siempre) */
    int16_t peso, fancho, ffam; uint8_t fvar, fopt, frasg, fr_num, fr_lig, fr_caps, fr_kern, fras;   /* SOMA_996: font-feature-settings (indice), font-variant-numeric, -ligatures y -caps (bits), font-kerning: none; fras: el juego de rasgos que sale (wf_rasgos). SOMA_995: ffam = font-family tal como se escribio; font-weight (400; `bold` sale de el), font-stretch (decimas de %), font-variation-settings (indice, 0 = no) y font-optical-sizing: none (heredados) */
    uint8_t fmono, fs_abs;        /* SOMA_988: font-family: monospace a secas; tamano de letra fijo (heredados) */
    uint8_t sin_barra, barra_fina, snap_t, snap_al, ov_clip, ov_scr, suave; uint32_t barra_c; struct wlen snap_pt, snap_pl, snap_mt, snap_ml;   /* SOMA_988: scrollbar-width y -color (heredado); scroll-snap-type (1 x, 2 y, 4 mandatory) y -align (2 bits por eje); scroll-padding y scroll-margin; overflow: clip */
    uint8_t no_sel;               /* SOMA_970: user-select:none (heredado) */
    uint8_t no_ptr;               /* SOMA_188: pointer-events:none (heredado): el elemento no recibe clics; sus hijos con auto si */
    struct wnode *pse[3]; const char *cont_u;   /* SOMA_1319: pse[2]: ::first-letter */    /* SOMA_1100_PAGINA: content: url(...): la imagen que hace de contenido */
    uint32_t svg_fill, svg_stroke;   /* SOMA_188: fill/stroke de CSS (heredados) para SVG en linea: 0 = no fijado, 1 = none, 2 = currentColor, si no 0xFF000000|rgb */
    int16_t svg_sw;                  /* stroke-width x100 (0 = no fijado) */
    const struct wtf *tf, *tfi[3];   /* SOMA_963: transform; y translate, rotate y scale sueltas */
    struct wlen to_x, to_y;          /* transform-origin (AUTO = 50 %) */
    uint8_t tf_hay, tf_cx, no_dorso; /* tiene alguna; no son solo desplazamientos (se pinta con matriz); backface-visibility: hidden */         /* SOMA_188: nodos sinteticos de ::before y ::after (NULL o display:none si no hay) */
    int16_t font_px;
    uint8_t lh_mode;              /* 0 normal, 1 multiplicador (lh_val x100), 2 px */
    int16_t lh_val;
    int16_t border_w[4];          /* top right bottom left */
    struct wsvgp *svp; uint64_t svp_hay; uint8_t en_svg;      /* SOMA_979: dentro de un <svg>: lo que dice el CSS de sus propiedades, como texto (SVP_) */
    uint8_t z_hay, inerte; uint16_t aisla; uint32_t bd_col;   /* SOMA_978: z-index que no es auto; inert (heredado); lo que hace contexto de apilamiento (AISLA_); color de ::backdrop */
    int32_t word_sp; uint8_t ult_al, tab_n, esquema, pixelado;   /* SOMA_1319: word-spacing como letter_sp (heredado); text-align-last (0 auto, 1 + TA_; heredado); tab-size (heredado); color-scheme (1 claro, 2 oscuro; heredado); image-rendering: pixelated (heredado) */
    int32_t z_index, letter_sp; int16_t radius, order, spacing_h, spacing_v;
    int32_t flex_grow, flex_shrink;   /* x100; SOMA_1098_ENCAJE: eran de 16 bits y "flex: 0 1000 34px" (o flex-grow: 9999) se daba la vuelta */
    int16_t grid_cols, col_span, bg_pos_x, bg_pos_y;
    uint32_t color, bg_color, border_color[4], grad_a, grad_b;
    struct wlen width, height, min_w, max_w, min_h, max_h;
    struct wlen margin[4], padding[4];
    struct wlen top, right, bottom, left, flex_basis, gap_r, gap_c, text_indent;
    struct wlen bg_w, bg_h;
    struct wlen grid_tracks[GRID_MAX_TRACKS];
    const char *bg_image;
    struct wvar *vars;
    /* SOMA_PARCHE_028_UI */
    uint32_t shadow_color;        /* box-shadow exterior (0 = sin sombra) */
    int16_t shadow_x, shadow_y, shadow_blur, shadow_spread;
    int16_t grid_auto_min;        /* repeat(auto-fit|auto-fill, minmax(N, 1fr)): ancho minimo de pista; las columnas se cuentan al maquetar */
    /* SOMA_181: maquetacion moderna */
    struct wlen tr_x, tr_y;       /* transform/translate: desplazamiento (px + %) del propio elemento */
    uint16_t ar_w, ar_h;          /* aspect-ratio (0 = auto) */
    uint8_t box_v, rec_l;         /* SOMA_1039: -webkit-box-orient: vertical; cuantas lineas ensena de verdad (0 todas) */
    uint8_t obj_fit, line_clamp;  /* object-fit: 0 fill, 1 contain, 2 cover, 3 none, 4 scale-down; -webkit-line-clamp */
    int8_t obj_pos_x, obj_pos_y;  /* object-position en % (50 = centro) */
    int16_t bg_off_x, bg_off_y;   /* background-position: desplazamiento en px sumado al porcentaje */
    struct wgx *gx;               /* grid-template-rows / -areas / grid-auto-rows */
    const char *garea;            /* grid-area: nombre */
    int16_t gs[2], ge[2], gsp[2]; /* colocacion en rejilla por eje (0 = columna, 1 = fila): linea inicial, linea final, span (0 = auto) */
    uint8_t justify_items, justify_self;   /* 0 stretch, 1 start, 2 end, 3 center */
    uint32_t ph_color;            /* SOMA_188: ::placeholder: color (0 = el gris por defecto) */
    int8_t ph_italic, ph_bold;    /* SOMA_188: ::placeholder: -1 = como el control */
    uint32_t ish_color;           /* SOMA_188: box-shadow inset (0 = sin sombra interior) */
    int8_t ish_x, ish_y, ish_blur, ish_spread;
    uint8_t grid_flow;            /* SOMA_188: grid-auto-flow: bit0 column, bit1 dense */
    uint32_t xsh_c[4];            /* SOMA_188: sombras exteriores 2a..5a de box-shadow (0 = sin) */
    int8_t xsh_x[4], xsh_y[4], xsh_b[4], xsh_s[4];
    /* SOMA_964_ANIMACIONES: las listas de transition (propiedad, duracion, curva, retardo) y de animation (nombre, duracion, curva,
     * retardo, repeticiones, sentido, relleno, estado) como textos; 0 = no puesto */
    const char *tr[4], *an[8];
    /* SOMA_965_PINTURA: background-image, -position, -size, -repeat, -attachment, -origin y -clip como textos; lo que sale de ahi; las sombras;
     * las esquinas ([horizontal, vertical][arriba izq., arriba der., abajo der., abajo izq.]) y outline */
    const char *fo[7]; const struct wfondo *fon; const struct wsombras *som;
    uint8_t reparto;                                 /* SOMA_1000: text-wrap: 1 balance, 2 pretty, 3 stable (heredado) */
    const char *bi[5]; const struct wbimg *bim;      /* SOMA_998 */
    const char *ef[3], *mk[7]; const struct wfilt *fil, *bdf; const struct wclipf *rec; const struct wfondo *mas; const struct wsombras *tsom; uint8_t mezcla, mk_op;   /* SOMA_981: filter, backdrop-filter, clip-path y mask, escritos; y ya leidos */
    struct wlen rad[2][4];
    int16_t ol_w, ol_off; uint8_t ol_s; uint32_t ol_c, tfill; uint8_t tfill_hay;   /* tfill: -webkit-text-fill-color (se hereda) */
    struct wvar *vars_h; const char *cont_n; const struct wnode *cqn; uint8_t cont_t, vni;   /* SOMA_966: las variables que heredan los hijos; container-name, el contenedor mas cercano y container-type (1 ancho, 2 los dos) */
    const struct wpistas *gt[4]; const char *gts[4];   /* SOMA_967: grid-template-columns, -rows, grid-auto-columns, -rows: convertidas y como se escribieron */
    uint8_t w_hay, h_hay, dis0, tabla_fija;   /* width y height puestos por la hoja (tambien auto); display antes de volverlo de bloque; table-layout: fixed */
    uint8_t jc_hay, ac_hay, min_w_hay, min_h_hay, bfc, gap_hay;   /* justify-content y align-content puestos (no normal); min-width y min-height puestos (no auto); display: flow-root */
    uint8_t tapado;               /* SOMA_1119: escondido con clip (1, solo si va suelto) o con clip-path (2): la ultima declaracion manda */
    uint8_t oculto, capa;         /* el o alguno de sus padres con display: none; se esta animando su opacidad o su transformacion */
    uint8_t fs_zero;              /* SOMA_188: font-size: 0 (se guarda 1px para no dividir por cero; el texto no se pinta) */
    /* SOMA_534_COLUMNAS: column-count (0 = auto), column-width (px, 0 = auto), column-rule (ancho, estilo como border, color; 0 = el
     * del texto), column-fill:auto y break-inside:avoid (no heredados) */
    uint8_t col_n, crule_w, crule_s, col_fill, brk_avoid;
    int16_t col_w;
    uint32_t crule_c;
};

/* SOMA_978: isolation, mix-blend-mode, will-change, contain, filter, backdrop-filter, perspective, clip-path y mask. Los de ATRAPA contienen a los fijos y absolutos de dentro */
enum { AISLA_ISOL = 1, AISLA_MEZCLA = 2, AISLA_VA = 4, AISLA_VAT = 8, AISLA_CONT = 16, AISLA_FILTRO = 32, AISLA_FFONDO = 64, AISLA_PERSP = 128, AISLA_RECORTE = 256, AISLA_MASC = 512, AISLA_ATRAPA = AISLA_VAT | AISLA_CONT | AISLA_FILTRO | AISLA_FFONDO | AISLA_PERSP };
#define PS_LLENA_ESTADO 1048576u      /* SOMA_1037: :fullscreen, para wc_estado (PS_LLENA de web_valida.inc) */
int wc_nivel(const struct wcss *c); int wc_corta(const struct wcss *c); extern void (*wc_mueve)(struct wnode *n); int wc_movido(const struct wcss *c); extern void (*wc_retoca)(struct wnode *n, const struct wstyle *antes, const struct wstyle *ahora);      /* SOMA_1034_REPINTA: 0 nada, 1 solo se ve, 2 mueve */
struct wnode *wc_padre(const struct wnode *n);   /* SOMA_1022_RANURAS */
extern uint32_t wc_est_gen;   /* cambia cada vez que se calcula o se anima un estilo */
extern uint32_t wc_svg_gen;   /* SOMA_1340: solo si es de dentro de un <svg>: mover otra cosa de la pagina no obliga a rehacer los dibujos */
/* SOMA_978: n no puede recibir ni clic ni foco: inert, o hay un <dialog> modal abierto y esta fuera */
static inline int wl_inerte(const struct wdoc *d, const struct wnode *n)
{
    const struct wnode *e = n; while (e && e->type != WN_ELEM) e = e->parent;
    if (!d || !e) return 0;
    if (e->st && e->st->inerte) return 1;
    int m = d->nsup - 1; while (m >= 0 && !(d->sup[m]->f2 & F2_MODAL)) m--;
    if (m < 0) return 0;
    for (; e; e = e->parent) if (d->sup[m] == e) return 0;
    return 1;
}
extern int g_wl181_off;   /* SOMA_181 */
extern int g_wc_zoom;     /* SOMA_248_DOC: escala de las unidades absolutas en % (100 = normal) */
/* SOMA_1338_MEDIDAS: de puntos de pantalla a pixeles de la pagina, y al reves (ver web_medida.inc). wc_js_crudo: solo para los bancos: los scripts leen los puntos tal cual */
extern int wc_js_crudo; int wc_medida(void); int wc_a_css(int v); int wc_de_css(int v);
extern int (*g_wc_zoom_owner)(void);   /* SOMA_248_DOC: 1 si el hilo actual es el que pidio la escala */
void wc_letra(struct wcss *c, int remates);   /* SOMA_1324 */
extern int g_wf182_on;    /* SOMA_182 */
extern int g_wc351_off;   /* SOMA_351_ESTILOS_RAPIDOS: 1 = sin filtro de antepasados (solo pruebas) */
struct wcss;                                   /* contexto de estilos del documento */
struct wcss *wc_new(struct wdoc *d);
void wc_diag_vacia(void);                             /* SOMA_1030_PRECARGA */
int wc_subst_vars(const struct wvar *vars, const char *in, char *out, uint32_t max);   /* SOMA_347: var(--x) en un valor */
/* SOMA_348_FUENTES_WEB: reglas @font-face de la pagina. state: 0 sin pedir, 1 pedida, 2 cargada (face = cara de web_font), 3 fallo.
 * want: la usa algun elemento (se pide). latin: su unicode-range cubre el latin basico (o no tiene). */
#define WC_MAXFONT 400
#define WC_MAXFAM  100
struct wcfont { const char *url, *rango, *resto; uint8_t nada; int16_t w0, w1; uint8_t fam, italic, state, face, want, latin, autow, oculta, suelta; uint16_t amb; };   /* SOMA_995: rango = unicode-range; autow = sin font-weight: el que traiga */
extern int (*wc_rasgos)(const uint32_t *tag, const uint8_t *v, int n);   /* SOMA_996 */
int wc_rango_tiene(const char *r, uint32_t cp);
int wc_fuente_otra(struct wcss *c, struct wcfont *f);        /* SOMA_1122: la primera de su src no ha llegado: la siguiente. 0 = no hay mas */
int wc_fuente_pon(struct wcss *c, const char *txt);          /* SOMA_1010: una puesta por un script, escondida; su numero o -1 */
int wc_fuente_vale(struct wcss *c, int i, const char **fam);
int wc_cara(struct wcss *c, const char *fam, int peso, int cursiva, int px);      /* + 0x100 = hay que engordarla; para lo que no tiene estilo (canvas) */
const char *wc_ftexto(const struct wcss *c, int i);
const char *wc_ffam(const struct wcss *c, const struct wstyle *st);              /* font-family, 0 = la de siempre */
int wc_letra_dibujo(const struct wcss *c, const struct wstyle *st);   /* SOMA_1098_ENCAJE: 1 = una letra de iconos (Material Icons...): "arrow_back" es una flecha, no se lee */
const char *wc_fvar(const struct wcss *c, const struct wstyle *st);              /* font-variation-settings, 0 = normal */
extern int (*wc_instancia)(const struct wcss *c, const struct wcfont *f, const struct wstyle *st);   /* lo pone web_page.c: la cara con su grosor */
struct wcfont *wc_fonts(struct wcss *c, int *n);
/* SOMA_994_ALMOMENTO (web_incr.inc) */
void wc_cambio(struct wcss *c, struct wnode *n, int que, const char *nom, const char *v0, const char *v1);
void wc_inc_no(struct wcss *c);                                          /* la proxima pasada, entera */
void wc_inc_pide(struct wcss *c);                                        /* la proxima puede ser solo de lo marcado */
uint32_t wc_amb_firma(const struct wcss *c);
int wc_estado(struct wcss *c, struct wnode *n, uint32_t pf, uint32_t es);
int wc_estado_cadena(struct wcss *c, struct wnode *v, struct wnode *n, int que);   /* que: 0 :hover, 1 :active, 2 :focus; antes de cambiarlo */
void wc_inc_fuentes(struct wcss *c);
extern int (*wc_mov_quieto)(void *ud, struct wnode *n);
void wc_inc_marca(struct wnode *n, int sub);
void wc_free(struct wcss *c);
/* anade una hoja (origin 0 = UA, 1 = autor) */
void wc_add_sheet(struct wcss *c, const char *css, uint32_t len, int origin);
/* @import pendientes: devuelve la siguiente URL pendiente o NULL */
const char *wc_next_import(struct wcss *c); const char *wc_mira_import(const struct wcss *c, int i);
/* calcula el estilo de todo el arbol para un viewport */
int  wc_media(const char *q, uint32_t n, int vw, int vh);        /* SOMA_962_VISTA: 1 si la consulta de medios se cumple */
void wc_vista(struct wcss *c, int vw, int vh);                 /* tamano de la ventana antes de leer hojas (los @import con condicion) */
extern int g_wc_oscuro, g_wc_quieto;                            /* prefers-color-scheme: dark y prefers-reduced-motion: reduce */
void wc_compute(struct wcss *c, int vw, int vh);
int wc_usa_enganche(const struct wcss *c);                       /* SOMA_1124: hay scroll-snap-type */
int wc_usa_contenedores(const struct wcss *c);                   /* SOMA_966: hay @container */
int wc_contenedor(struct wnode *n, int w, int h);                /* su tamano por dentro; 1 = ha cambiado */
/* SOMA_964_ANIMACIONES (web_mueve.inc): f se llama con el estilo recien calculado de cada elemento con transition, animation o ->mov */
struct wkf { struct wkf *sig; int pct; uint64_t g; struct wdecl *d; int nd; const char *cv; uint32_t cn; };   /* un fotograma: pct en Q16 */
struct wkfs { struct wkfs *sig; struct wa_arena *ar; const char *nom; struct wkf *k; int n; uint64_t g; };
void wc_anima(struct wcss *c, void (*f)(void *ud, struct wnode *n, struct wstyle *st, const struct wstyle *par, const struct wstyle *ini), void *ud);
void wc_mezcla(struct wcss *c, struct wstyle *o, const struct wstyle *A, const struct wstyle *B, int64_t k, uint64_t g);
uint64_t wc_difiere(const struct wstyle *A, const struct wstyle *B);
uint64_t wc_mezclable(const struct wstyle *A, const struct wstyle *B, uint64_t g);
const char *wc_ag_nombre(int g, int i);
uint64_t wc_ag_clase(int que);                                    /* 0 maquetan, 1 se heredan, 2 hacen capa, 3 letra, 4 color, 5 lo que no se mezcla */
int64_t wc_curva(const char *s, uint32_t n, int64_t x);
int wc_tr_hay(const struct wstyle *st);
int wc_tr_de(const struct wstyle *st, int g, int32_t *ms, int32_t *delay, const char **cv, uint32_t *cn);
int wc_an_n(const struct wstyle *st);
const char *wc_an_de(const struct wstyle *st, int parte, int i, uint32_t *n);
int32_t wc_an_ms(const char *s, uint32_t n);
int64_t wc_an_veces(const char *s, uint32_t n);                 /* Q16; -1 = sin fin */
const struct wkfs *wc_keyframes(struct wcss *c, const char *nom, uint32_t n);
const struct wkfs *wc_kf_texto(struct wcss *c, struct wa_arena *ar, const char *t, uint32_t n);
void wc_kf_aplica(struct wcss *c, const struct wkfs *K, int64_t x, const struct wstyle *base, const struct wstyle *par, const char *cv, uint32_t cn, struct wstyle *o, int otra);
int wc_custom_prop(const struct wstyle *st, const char *name, char *out, uint32_t max);   /* SOMA_188 */
/* devuelve la primera coincidencia / llena un array. */
int wc_query(struct wcss *c, struct wnode *root, const char *sel, struct wnode **out, int max, int first_only);
int wc_sel_vale(const char *sel);      /* SOMA_1324: 0 = no es un selector */
int wc_matches(struct wcss *c, struct wnode *n, const char *sel);
/* SOMA_152: 1 si cambiar el elemento bajo el puntero de old a new puede cambiar algun estilo (reglas :hover) */
int wc_hover_affects(struct wcss *c, struct wnode *old_hover, struct wnode *new_hover);
/* estilo en linea */
extern int (*wc_css_vale_h)(const char *prop, uint32_t pn, const char *v, uint32_t n);      /* SOMA_1003: web_cssom.inc, para @supports */
int wc_valor_vale(const char *prop, const char *v, uint32_t n);                             /* las propiedades de una sola palabra: 0 = esa no vale */
int wc_tf_matriz(const struct wstyle *s, int w, int h, int origen, struct wmat *o);   /* SOMA_963: 0 = identidad */
int64_t wc_seno(int64_t g); int64_t wc_atan2(int64_t y, int64_t x);   /* 1/1000 de grado; Q16 */
/* SOMA_972 (web_valida.inc): ValidityState */
enum { WFV_FALTA = 1, WFV_TIPO = 2, WFV_PATRON = 4, WFV_LARGO = 8, WFV_CORTO = 16, WFV_POCO = 32, WFV_MUCHO = 64, WFV_PASO = 128, WFV_ENTRADA = 256, WFV_PROPIO = 512 };
int wc_cambia_estado(struct wcss *c, int que, struct wnode *v, struct wnode *n); int wc_mira_valor(struct wcss *c);
int wf_validez(const struct wnode *n); void wf_mensaje(const struct wdoc *d, const struct wnode *n, int v, struct wb *b); int wf_candidato(const struct wnode *n); int wf_deshabilitado(const struct wnode *n); extern int (*wc_opcion)(const struct wnode *sel, const struct wnode *o); int wf_numero(const struct wnode *n, const char *v, int64_t *r);
int wc_numero(const char **p, int32_t *mil);                         /* un numero en milesimas; 0 = no hay */
int wc_mat_inv(const struct wmat *m, struct wmat *o);
uint32_t wc_parse_color(const char *s, int *ok);
int wc_line_px(const struct wstyle *s);
extern int (*wc_lh_normal)(const struct wstyle *s);              /* SOMA_967: line-height: normal, de las medidas de la fuente (web_layout.c) */
int wc_media(const char *s, uint32_t n, int vw, int vh);
int wc_sizes(const char *s, int vw, int vh);
int wc_parse_length_px(const char *s, int base);   /* "12px", "1.5em" -> px (em = 16) */
const struct wfilt *wc_filtro(struct wcss *c, const char *t); void wc_fil_txt(const struct wfilt *f, struct wb *b, void (*color)(uint32_t c, char *o, uint32_t max)); int wc_fil_matriz(const struct wfiop *o, int32_t *m); const char *wc_mez_nom(int i);   /* SOMA_981 */
void wc_amb_vacia(struct wcss *c); void wc_amb_pon(struct wcss *c, const struct wnode *raiz, uint32_t id, int tarde); int wc_amb_viva(const struct wcss *c, uint32_t id); int wc_amb_muertas(struct wcss *c, int quita); void wc_amb_act(struct wcss *c, uint32_t id);   /* SOMA_986 (web_ambito.inc) */
extern struct wmzb *wc_mz_buf; void wc_est_copia(struct wstyle *o, struct wsvgp *sv, const struct wstyle *s); void wc_svp_atributos(struct wcss *c, struct wnode *n, struct wstyle *st); int wc_svp_calculado(const struct wnode *n, const char *prop, char *out, uint32_t max);   /* SOMA_987 */
int wc_txt_mezcla(const char *nom, const char *a, const char *b, const struct wstyle *st, int64_t t, struct wb *o); const char *wc_svp_defecto(const char *nom);
const struct wstyle *wc_parte(const struct wcss *c, const struct wstyle *st, int k); const char *wc_parte_txt(const struct wcss *c, const struct wstyle *st, int k);   /* SOMA_990 */
#endif
