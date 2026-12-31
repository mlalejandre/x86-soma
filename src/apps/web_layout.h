#ifndef SOMA_WEB_LAYOUT_H
#define SOMA_WEB_LAYOUT_H
#include "web_css.h"

/* informacion de imagen aportada por el cargador */
struct wimginfo { int w, h; const uint32_t *px; int state; int has_alpha; int pw, ph; uint32_t serial; int need_size; int ratio_only; int painting;
                  int fixed_w, fixed_h, ve_w, ve_h; int ahora; };   /* SOMA_1325: ahora (entrada): hacen falta los puntos ya (drawImage) */   /* SOMA_981: ve_w, ve_h (entrada): el tamano al que se va a dibujar un fondo */   /* SOMA_342_NAVEGADOR_AGIL (entrada, solo al maquetar un <img>): ancho/alto que fija el CSS o los
                                              * atributos; -1 = lo decide la imagen; 0 = sin informacion (al pintar) */   /* SOMA_188: painting (entrada): se pide al pintar (esta a la vista) */   /* SOMA_188: ratio_only = SVG con viewBox y sin width/height (ocupa el ancho disponible) */   /* SOMA_152B: need_size (entrada): la maquetacion necesita el tamano natural */   /* SOMA_152: serial unico por mapa de bits decodificado (0 = desconocido) */   /* w,h: tamano natural; pw,ph: pixeles guardados (0 = iguales) */   /* state: 0 desconocida, 1 cargando, 2 lista, 3 fallo */
typedef int (*wl_img_cb)(void *ud, const char *url, struct wimginfo *out);

enum { CTL_NONE = 0, CTL_IMG, CTL_TEXT, CTL_PASSWORD, CTL_CHECK, CTL_RADIO, CTL_BUTTON, CTL_BTN_INPUT, CTL_SELECT, CTL_TEXTAREA, CTL_PLACEHOLDER, CTL_RANGE, CTL_COLOR, CTL_FILE, CTL_CANVAS, CTL_LISTA, CTL_FECHA, CTL_BARRA };
enum { BF_FLOAT = 1, BF_ABS = 2, BF_FIXED = 4, BF_BFC = 8, BF_ANON = 16, BF_REL = 32, BF_INLINE = 64, BF_BLOCKIFIED = 128 };

enum { II_TEXT = 1, II_OPEN, II_CLOSE, II_BR, II_ATOM, II_FLOAT, II_ABS };
struct wii { uint8_t type; const struct wstyle *st; struct wnode *node; struct wnode *link; const char *txt; uint32_t len, base; struct wbox *box; const char *todo; uint32_t ntodo; };      /* SOMA_1319: con ::first-letter el texto va en trozos: todo es el entero, y base lo que hay delante de txt */

struct wfrag { int32_t x, y, w; int16_t asc, dsc, rx, ry; uint8_t va, esp; int16_t sh; const char *txt; uint16_t len; uint8_t cola, delante; const struct wstyle *st; struct wnode *node; struct wnode *link; int32_t jsp; };   /* SOMA_1134: esp: cuantos blancos hay delante que no van en txt; cola y delante: se ve el blanco que sigue o precede a txt en su propio texto. SOMA_248_DOC: jsp = espacio extra por blanco (1/64 px, text-align: justify) */
struct wdeco { int32_t x0, y0, x1, y1; const struct wstyle *st; struct wnode *node; struct wnode *link; uint8_t first, last; };

struct wmemo { int32_t w, dh, cbh, p[4], b[4], h, ch, sch, base, mbe, ley; uint8_t bfc, bfcp, ta, ok; };      /* SOMA_1036: con que medidas se coloco lo de dentro y que salio */
struct wbox {
    struct wbox *fin; struct wmemo memo; int32_t desp; uint32_t huella, pas; uint8_t esc, bfcp;      /* SOMA_1036 (web_recoloca.inc): la ultima caja de dentro en sigb; lo que se ha bajado su contenido despues; una foto: con que se midio; lleva dentro algo colocado respecto a otra de fuera */
    struct wnode *node; const struct wstyle *st;
    struct wbox *parent, *first, *last, *next;
    uint8_t kind, ctl, flags, tab_sub;
    int32_t x, y, w, h; int8_t cq;      /* SOMA_1134: lo que le falta (o le sobra) al ancho de lo de dentro, en 1/64: decide si una palabra cabe */ uint8_t wq;      /* SOMA_1008: lo que le falta a w, en 1/64 (un ancho en %) */
    int32_t ml, mr, mt, mb, pl, pr, pt, pb, bl, br, bt, bb;
    int32_t baseline, imin, imax, rdx, rdy, mt_eff, mb_eff;
    uint8_t iok, top_abs, bot_abs, pad0, rec, rec0;      /* rec: SOMA_1039: -webkit-line-clamp: la ultima linea que se ve de esta caja, con sus puntos suspensivos */
    struct wii *items; int32_t nitems;
    struct wfrag *frags; int32_t nfrags;
    struct wdeco *decos; int32_t ndecos;
    struct wbox *abs_cb, *abs_head, *abs_next;
    int32_t sx, sy;                      /* posicion estatica para absolutos */
    int32_t list_n, colspan, rowspan, col, row; int32_t *pst[2]; int32_t npst[2];   /* SOMA_1008: las columnas y filas de una rejilla, en 1/64: getComputedStyle */
    int32_t *subt[2]; int32_t subn[2], subg[2], subc[2];   /* SOMA_1098_ENCAJE: subgrid: lo que miden sus columnas y filas (1/64), cuantas coge, el hueco de la de fuera y cuantas caben en subt */
    int32_t *tcols; int32_t ncols;       /* tablas: anchos de columna */
    struct wtj *tj;                      /* SOMA_1126 (web_tabla.inc): los bordes juntos y las <col> de una tabla */
    int32_t cont_h;                      /* altura del contenido (sin relleno) */
    int32_t sch, sch0;                   /* sch0: SOMA_1034: sin lo que se sale */ /* SOMA_181: altura natural del contenido (para desplazar overflow:auto) */
    int32_t ley;                         /* SOMA_989: <fieldset>: lo que baja su borde por el <legend> */
    int32_t scw;                         /* SOMA_988: hasta donde llega lo de dentro, a lo ancho (sin el borde) */
    int32_t zi, def_h, cbh, qh;                                            /* qh: SOMA_1119: en una pagina antigua, el alto con el que cuentan los % de sus hijos si ella no tiene (-1: ninguno) */
    int32_t mw, mcb, mh, mbase, lbase, lw, ldh, est_w, est_h, relx, rely; uint8_t est_x, est_y;   /* SOMA_967 (web_flex.inc): lo ya medido y colocado; sitio y alineacion de un absoluto sin inset */
    uint8_t fsal;                        /* SOMA_1098_ENCAJE: 2 = un flotante que se sale por abajo de su bloque: lo pinta (y lo mira el clic) la caja con el bit 1 */
    uint8_t mauto;                       /* bit0 izq, bit1 der, bit2 arriba, bit3 abajo */
    struct wbox *abs_chain;              /* lista de absolutos de este bloque contenedor */
    struct wbox *sigb; int32_t ci, lo, ln;   /* SOMA_978 (web_orden.inc): todas las cajas, en el orden del documento; es una capa (1 + cual); las capas de su contexto en L->ord */
    int32_t mc_n, mc_cw, mc_gap, mc_h;   /* SOMA_534_COLUMNAS: columnas usadas, ancho de columna, separacion y alto (para las lineas entre columnas) */
};

struct wfl;                              /* lista de flotantes */
struct wlay {
    struct wdoc *d; struct wcss *css;
    struct wa_arena ar;
    struct wbox *root;
    int vw, vh, doc_w, doc_h;
    wl_img_cb img_cb; void *img_ud;
    int zoom;
    int marco;                    /* SOMA_991: es el interior de un <iframe> */
    int painting;                 /* SOMA_188: dentro de wl_paint */
    /* SOMA_525_CAPAS: 0 se pinta todo; 1 fondo (sin fijos ni pegajosos); 2 solo los fijos y los pegajosos pegados (SOMA_1305_SCROLL: antes, todo), y donde quedan */
    uint8_t hecha;      /* SOMA_1034: maquetada entera */
    uint8_t inc; uint32_t ar_base, nreu, nmemo, pasada; int sinmemo;      /* SOMA_1036: recolocando; lo que ocupaba recien hecha; cajas aprovechadas al construir y al colocar */
    int guarda;                   /* SOMA_1308_GUARDADO: se pinta justo despues de una pasada de firmas: lo guardado vale */
    int capa, nfij, fij_mal, en_fija, fij_mg, toc_lo, toc_hi; int32_t fij[16][5]; int nbdf; int32_t bdf[32][5];      /* SOMA_1132: los backdrop-filter de una pasada sin pintar, con lo de alrededor que miran y cuanto es (SOMA_1307); nbdf = 99: no se sabe */ uint8_t con_bdf;      /* con_bdf: SOMA_1113: se ha pintado un backdrop-filter; en_fija: SOMA_1305: dentro de uno de los de la capa 2; fij[4]: remiendo: se pinta con lo de debajo cada vez que se mueve la pagina, con fij_mg de margen; toc_lo, toc_hi: hasta donde se puede mover sin que nada llegue a pasar por encima de un fijo */
   
    int capa_dv, capa_vh, fij_lo, fij_hi;   /* borde de la vista real respecto a la pintada; alto; margen de desplazamiento valido */
    struct wbox **deferred; int ndef, capdef;
    struct wsvgc *svgs; int svg_img;                       /* SOMA_979 (web_svgdom.inc): los <svg> de la pagina, con lo ya dibujado */
    struct wbox *todas, *ultima, **ord; struct wcapa *ordt; int nord, ordcap, ord_ok, vista_h, hit_vt, hit_vb, hit_vl, hit_vr; uint32_t ord_est;   /* SOMA_978 */
    /* SOMA_1335_FIJOS: con la pagina ampliada con los dedos (fijo_on), la ventana de colocar (vw x vh) es mas grande que la que se ve (vis_w x vis_h) y lo fijo va con ella:
     * (lvx, lvy) es donde empieza en la pagina, y solo se mueve cuando la que se ve la empuja por un borde. Como en una tableta: una cabecera fija se queda atras al bajar */
    int fijo_on, vis_w, vis_h, lvx, lvy;
    int link_color_ok;
    int op_linea;                                       /* SOMA_976: hay elementos de linea con opacity */
    struct wnode *hover;
    struct wnode *fecha_n; int fecha[5], fecha_parte;   /* SOMA_972: el campo de fecha que se esta escribiendo: lo puesto (-1 = nada) y en que parte */
    const struct wpop *pop;                             /* SOMA_972: lo que sale por encima de la pagina (web_selector.inc) */
    struct wnode *focus;
    int caret_on;
    uint32_t canvas_bg; int depth; int scroll_x, scroll_y;
    struct wnode *canvas_nodes[2];
    const struct wbox *cur_b; int cur_x, cur_y, cur_h; const struct wstyle *cur_st;   /* SOMA_969: el cursor de lo que se edita: en que caja y donde */
    uint32_t inner_gen;                  /* SOMA_181: cambia al desplazar una caja con overflow */
};

struct wlay *wl_new(struct wdoc *d, struct wcss *css, wl_img_cb cb, void *ud);
void wl_free(struct wlay *L);
int  wl_recoloca(struct wlay *L); void wl_marca(struct wnode *n, int todo);      /* SOMA_1036 */
void wl_layout(struct wlay *L, int vw, int vh);
void wl_vent_col(struct wlay *L, int *x, int *y);
/* SOMA_1340_ENCIMA: desde 0x7FFFFF00 el orden es de lo que va por encima de toda la pagina (<dialog> modal, popover). Un z-index de la pagina puede ser igual de grande (2147483647 es el
 * que ponen casi todos los avisos de cookies): se baja un poco, sin que se junte con ninguno de los que se usan */
#define WL_Z_PAGINA(z) ((z) >= 0x7FFFFC00 ? (z) - 0x200 : (z))
int wl_es_fijo(struct wlay *L, struct wnode *n); int wl_img_pinta(const struct wnode *n, int iw, int ih, int *w, int *h);         /* SOMA_1337_ANCLA: la caja de n va con la ventana (es fija o esta dentro de algo fijo) */      /* SOMA_1335_FIJOS: donde empieza la ventana de colocar, en la pagina */
/* pinta la pagina en el rectangulo de pantalla (sx,sy,sw,sh) con desplazamiento vertical scroll_y */
void wl_guarda_pasa(void);        /* SOMA_1308: empieza una pasada de firmas */
void wl_paint(struct wlay *L, int sx, int sy, int sw, int sh, int scroll_x, int scroll_y);
/* busqueda de elemento en coordenadas de pagina */
struct wnode *wl_hit(struct wlay *L, int px, int py, struct wnode **link, struct wbox **boxout);
/* rectangulo de pagina de un elemento (primera caja); devuelve 0 si no tiene */
/* SOMA_962_VISTA: lo que el JavaScript pregunta de una caja, ya con el desplazamiento de la pagina y de las cajas de dentro, y con lo
 * pegajoso en su sitio. x, y: respecto a la ventana. cw, ch: por dentro del borde; sw, sh: el contenido entero; cx..cy1: lo que se ve de el
 * tras recortarlo sus antepasados; padre, px, py: offsetParent, offsetLeft y offsetTop. */
struct wlcaja { int x, y, w, h, bl, bt, br, bb, pl, pt, pr, pb, cw, ch, sw, sh, propia; struct wnode *padre; int px, py; int cx, cy, cx1, cy1; int fx, fy; /* SOMA_1338: hasta donde se desplaza por dentro, en puntos de pantalla (solo con zoom) */ };
void wl_protege(struct wlay *L);                                            /* SOMA_980 */
int  wl_svg(struct wlay *L, struct wnode *n, int que, int64_t a, int64_t b, int64_t *r);   /* SOMA_979 */
int  wl_hay_texto(struct wlay *L);                                       /* SOMA_1001: hay algo escrito que se vea */
int  wl_caja(struct wlay *L, struct wnode *n, int sx, int sy, struct wlcaja *c);
void wl_mueve(struct wlay *L, struct wnode *n, const struct wstyle *a, const struct wstyle *b);   /* SOMA_964: el desplazamiento de transform ha pasado de a a b, sin maquetar */
int wl_node_rect(struct wlay *L, struct wnode *n, int *x, int *y, int *w, int *h);
/* SOMA_181: desplaza la caja con overflow bajo (px,py) (coordenadas de pagina); 1 si consumio el gesto */
int wl_rango_boton(const struct wlay *L, const struct wnode *n);   /* SOMA_990 */
int wl_inner_scroll(struct wlay *L, int px, int py, int dy); int wl_inner_scroll2(struct wlay *L, int px, int py, int d, int eje);
int wl_rueda_de(struct wlay *L, const struct wnode *n, int eje, int *pos);        /* SOMA_1090_NAVEGA */
struct wnode *wl_barra_en(struct wlay *L, int px, int py, int *eje, int *toma); int wl_barra_lleva(struct wlay *L, struct wnode *n, int eje, int toma, int px, int py); int wl_reengancha(struct wlay *L, struct wnode *n); void wl_rodando(struct wnode *n, int eje, int v); int wl_engancha(struct wlay *L, struct wnode *n, int eje, int v, int dir);   /* SOMA_988 (web_desplaza.inc) */
uint32_t wl_inner_gen(const struct wlay *L);
int wl_vivo(int r[4]);                       /* SOMA_1113_TROZOS: mientras se pinta: la caja de la que se esta pidiendo la imagen, recortada (x0, y0, x1, y1). 0 = no se sabe donde cae */
int wl_scan_flags(struct wlay *L);   /* SOMA_203 */
int wl_node_scroll_max(struct wlay *L, struct wnode *n);
const char *wl_ctl_text(struct wnode *n);
const char *wl_img_src(const struct wnode *n);
int wl_select_count(struct wnode *n);
struct wnode *wl_select_option(struct wnode *n, int i);
struct wb;
/* SOMA_818_SELECCION: seleccionar texto con el raton. px, py en coordenadas de pagina. Devuelve 1 si la seleccion cambio */
enum { WSEL_CLEAR = 0, WSEL_START, WSEL_EXTEND, WSEL_WORD, WSEL_PARA, WSEL_ALL };
int wl_sel(struct wlay *L, int kind, int px, int py);
int wl_sel_text(struct wlay *L, struct wb *out, uint32_t max);   /* el texto seleccionado (UTF-8, con saltos de linea); bytes */
int wl_sel_has(const struct wlay *L);
/* SOMA_969_EDITAR: web_sel.inc. Coordenadas en px del documento */
int wl_rects(struct wlay *L, struct wnode *sn, uint32_t so, struct wnode *en, uint32_t eo, int *out, int max);   /* x, y, w, h por trozo de linea */
int wl_cursor(struct wlay *L, struct wnode *n, uint32_t off, int *out);
struct wnode *wl_punto(struct wlay *L, int x, int y, struct wnode *dentro, uint32_t *off);
/* SOMA_972 (web_campo.inc) */
int  wl_campo_en(struct wlay *L, struct wnode *n, int px, int py);
int  wl_campo_sube(struct wnode *n, int off, int dir, int *col);          /* -1/1: linea de arriba o de abajo; -2/2: principio o final de la linea que se ve; 0: que linea es */
void wl_campo_ve(struct wnode *n);
int  wl_texto_ancho(const struct wstyle *s, const char *t, uint32_t n);
int  wl_es_lista(const struct wnode *n);
int  wl_opt_elegida(const struct wnode *sel, const struct wnode *o);
struct wnode *wl_lista_en(struct wlay *L, struct wnode *n, int py);
int  wl_tipo_fecha(const struct wnode *n);                              /* 1 date, 2 time, 3 datetime-local, 4 month, 5 week; 0 = otra cosa */
void wl_fecha_lee(const char *v, int tipo, int f[5]);
void wl_fecha_texto(int tipo, const int f[5], struct wb *b, int parte, int *ini, int *fin);
struct wnode *wl_editable(struct wnode *n);                             /* el contenteditable mas de fuera que lo contiene, o 0 */
void wl_sel_del_dom(struct wlay *L);
int  wl_sel_al_dom(struct wlay *L);
/* SOMA_830_BUSCAR: busca q (sin mayusculas ni tildes) y marca las coincidencias; dir 0 = la misma busqueda (o una nueva: la
 * primera desde vista_y), 1 = siguiente, -1 = anterior; q vacio = borrar. Da cuantas, cual (1..) y donde esta (pagina) */
int wl_busca(struct wlay *L, const char *q, int dir, int vista_y, int *total, int *actual, int *mx, int *my);
int wl_texto_vis(struct wlay *L, struct wb *out, uint32_t max, int lectura);   /* lectura: SOMA_829, sin menus ni laterales */       /* SOMA_828_IA: todo el texto visible, en orden de lectura */   /* URL de imagen elegida para <img>/<input type=image> */        /* valor visible de un campo */
int wl_texto_tramo(struct wlay *L, struct wb *out, uint32_t max, int y0, int y1);   /* SOMA_1024: lo mismo, de un tramo (coordenadas del documento) */
void wl_retocada(struct wlay *L, int movido);      /* tras retocar: el fondo de la pagina y, si algo se ha transformado, hasta donde llega */
void wl_retoca(struct wnode *n, const struct wstyle *a, const struct wstyle *b);      /* SOMA_1034_REPINTA: n ha cambiado de estilo pero no de sitio */
const char *wl_medio_sub(const struct wnode *n, int *arriba); int wl_medio_hueco(const struct wnode *n);                                     /* SOMA_1032_VIDEO: 1 = ese <video> se esta viendo: su sitio se pinta de hueco */
int wl_marco_pinta(const struct wnode *n, int x, int y, int w, int h);   /* SOMA_991 */
const char *wl_smil(const struct wnode *n, int i, const char **nom); struct wnode *wl_svg_raiz(struct wnode *n);   /* SOMA_987 (web_smil.inc, web_svgdom.inc) */
#endif
