#ifndef SOMA_WEB_DOM_H
#define SOMA_WEB_DOM_H
#include <stdint.h>
#include "web_util.h"

enum { WN_ELEM = 1, WN_TEXT = 3, WN_COMMENT = 8, WN_DOC = 9 };

enum wtag {
    WT_NONE = 0, WT_HTML, WT_HEAD, WT_BODY, WT_TITLE, WT_META, WT_LINK, WT_STYLE, WT_SCRIPT, WT_NOSCRIPT, WT_BASE,
    WT_DIV, WT_SPAN, WT_P, WT_A, WT_IMG, WT_BR, WT_HR, WT_H1, WT_H2, WT_H3, WT_H4, WT_H5, WT_H6,
    WT_UL, WT_OL, WT_LI, WT_DL, WT_DT, WT_DD, WT_TABLE, WT_THEAD, WT_TBODY, WT_TFOOT, WT_TR, WT_TD, WT_TH,
    WT_CAPTION, WT_COLGROUP, WT_COL, WT_FORM, WT_INPUT, WT_BUTTON, WT_SELECT, WT_OPTION, WT_OPTGROUP,
    WT_TEXTAREA, WT_LABEL, WT_FIELDSET, WT_LEGEND, WT_PRE, WT_CODE, WT_BLOCKQUOTE, WT_B, WT_STRONG, WT_I,
    WT_EM, WT_U, WT_S, WT_SMALL, WT_SUB, WT_SUP, WT_IFRAME, WT_SVG, WT_CANVAS, WT_VIDEO, WT_AUDIO,
    WT_NAV, WT_HEADER, WT_FOOTER, WT_MAIN, WT_SECTION, WT_ARTICLE, WT_ASIDE, WT_FIGURE, WT_FIGCAPTION,
    WT_DETAILS, WT_SUMMARY, WT_CENTER, WT_FONT, WT_WBR, WT_SOURCE, WT_EMBED, WT_PARAM, WT_TRACK,
    WT_ADDRESS, WT_MENU, WT_DIALOG, WT_TEMPLATE, WT_OBJECT, WT_PICTURE, WT_AREA, WT_MAP, WT_KBD, WT_SAMP,
    WT_MARK, WT_Q, WT_CITE, WT_ABBR, WT_DEL, WT_INS, WT_BIG, WT_STRIKE, WT_TT, WT_DFN, WT_VAR, WT_TIME,
    WT_OUTPUT, WT_PROGRESS, WT_METER, WT_DATALIST, WT_FRAME, WT_FRAMESET, WT_RUBY, WT_RT, WT_RP, WT_BDI, WT_BDO,
    WT_COUNT
};

#define WNF_VOID     0x01
#define WNF_INDOC    0x02   /* conectado al arbol del documento */
#define WNF_CHECKED  0x04
#define WNF_FOCUS    0x08
#define WNF_DISABLED 0x10
#define WNF_HOVER    0x20
#define WNF_DIRTY    0x40   /* estilo/maquetacion a recalcular */
#define WNF_OPEN     0x80
#define WNF_EDITED   0x100  /* valor de formulario modificado por el usuario */
#define WNF_PSEUDO   0x200
#define WNF_BUSCA    0x1000 /* SOMA_830_BUSCAR: texto con alguna coincidencia de la busqueda en la pagina */
#define WNF_XML      0x2000 /* SOMA_971: elemento de un documento XML: mayusculas y minusculas cuentan, y el nombre lleva su prefijo */
#define WNF_SEL      0x800  /* SOMA_818_SELECCION: texto con parte seleccionada (web_layout.c, wl_sel) */
#define WNF_IMGEV    0x400  /* SOMA_346: ya se le disparo load/error a esta <img> con su src actual */  /* SOMA_188: ::before/::after sintetico (fuera de la lista de hijos; invisible para el DOM de JS) */

/* SOMA_972: mas estado de un elemento (f2) */
#define F3_LLENA 1
#define F3_MEZ 2                    /* SOMA_1107: tiene dentro algo con mix-blend-mode */
#define LM_YO 1
#define LM_SUB 2
#define LM_PASO 4
#define F2_ACTIVO    1      /* :active */
#define F2_HOJA      32768  /* SOMA_1003: <style> con las reglas puestas por un script (insertRule): valen esas y no su texto */
#define F2_FALLA     2      /* SOMA_1005: <link>: su hoja no ha llegado */
#define F2_MALO      2      /* setCustomValidity con mensaje */
#define F2_TOCADO    4      /* el usuario lo ha cambiado (:user-invalid) */
#define F2_POP       8      /* popover abierto */
#define F2_MODAL     16     /* <dialog> abierto con showModal */
#define F2_FOCO_V    32     /* el foco llego con el teclado (:focus-visible) */
#define F2_FOCO_D    64     /* el foco esta en el o dentro (:focus-within) */
#define F2_DESTINO   128    /* :target */
#define F2_DIN       4096   /* SOMA_993: <script> hecho por el script y sin tocarle async: se ejecuta en cuanto llega */
#define F2_MEDIO     4096   /* SOMA_1032: <video>, <audio>: ya se le ha dicho que esta en el documento */
#define F2_MIRADA    4096   /* SOMA_1039: <img>: la pagina espera su load o pregunta si esta: se carga aunque este oculta o lejos */
#define F2_E_YO      8192   /* SOMA_994: su estilo hay que rehacerlo (web_incr.inc) */
#define F2_E_SUB     16384  /* y el de todo lo de dentro */
#define F2_SVG       512    /* SOMA_979: creado con el espacio de nombres de SVG */
#define F2_VISTO     1024   /* SOMA_980: ya mirado en esta vuelta de wd_recicla */
#define F2_SUELTO    2048   /* apuntado en la lista de sueltos */
#define F2_MEDIAS    256    /* casilla a medias (indeterminate) */
#define F2_V_YA      256    /* SOMA_1032: <video>: ya se ha visto algo de el (la portada no vuelve) */
struct wattr { struct wattr *next; const char *name; const char *val; };
static inline uint32_t wd_atbit(const char *n) { uint32_t a = (uint8_t)n[0], b = a ? (uint8_t)n[1] : 0, c = b ? (uint8_t)n[2] : 0; return 1u << ((a * 5 ^ b * 11 ^ c * 23) & 31); }

struct wnode {
    uint8_t  type, tag;
    uint16_t flags, f2;
    uint8_t  f3;                   /* SOMA_1037: F3_LLENA: ocupa la pantalla entera (requestFullscreen) */
    uint8_t  lm;                   /* SOMA_1036: LM_*: que hay que rehacer de su maquetacion (web_recoloca.inc) */
    struct wnode *parent, *first, *last, *next, *prev;
    const char *name;              /* elemento: nombre en minusculas; texto/comentario: datos */
    uint32_t tlen;                 /* longitud del texto */
    uint32_t atm;                  /* SOMA_1031: resumen de los nombres de sus atributos (wd_atbit): si falta el bit, no lo tiene */
    struct wattr *attrs;
    struct wstyle *st;             /* estilo calculado (web_css) */
    struct wbox *box;              /* caja de maquetacion (web_layout) */
    void *js;                      /* envoltorio JS */
    const char *value;             /* valor actual de input/textarea/select (NULL = usar atributo) */
    int32_t sel;                   /* cursor / opcion elegida */
    int32_t sel_anc;               /* SOMA_819_CAMPOS: campo de texto: el otro extremo de la seleccion + 1 (0 = sin seleccion) */
    int32_t scx;                   /* SOMA_988: lo mismo a lo ancho */
    int32_t scy;                   /* SOMA_181: desplazamiento vertical interno (overflow:auto/scroll) */
    uint32_t uid, guarda;          /* guarda: SOMA_980: la vuelta del recolector o de wd_recicla en que alguien lo tiene (solo en la raiz de su arbol) */
    uint32_t cbloom_gen;           /* SOMA_152: generacion del filtro de clases (web_css) */
    uint64_t cbloom;               /* SOMA_152: filtro de Bloom de las clases del elemento */
    int32_t cqw, cqh; uint8_t cq_ok;   /* SOMA_966: si es un contenedor (@container), lo que midio por dentro la ultima vez */
    const char *isrc; int32_t idens;   /* SOMA_1008: <img>: la que toca de su srcset o de su <picture>, y su densidad en milesimas (0 = 1x). SOMA_1032: <video>: ancho<<16 | alto del suyo (0: no se sabe) */
    struct wmov *mov;              /* SOMA_964: sus transiciones y animaciones (web_anim.inc) */
    struct wnode *shadow;          /* SOMA_188: raiz sombra ("#shadow-root", parent = anfitrion; no esta en la lista de hijos) */
};
/* SOMA_188: recorrido del arbol compuesto: anfitrion, su arbol sombra y despues sus hijos (los asignados a <slot> incluidos) */
static inline int wd_is_shadow_root(const struct wnode *n) { return n && n->name && n->name[0] == '#' && n->name[1] == 's' && n->parent && n->parent->shadow == n; }
int wl_select_index(struct wnode *n); void wl_select_pon(struct wnode *n, int i);      /* SOMA_1122: la opcion elegida de un <select> (web_html.c) */
extern uint32_t wd_cad_sueltas; struct wdoc; uint32_t wd_cad_largo(const struct wdoc *d, const char *s);      /* SOMA_1299 */
static inline struct wnode *wd_walk_next(struct wnode *n, const struct wnode *stop)
{
    if (n->type == 1 && n->shadow && n->shadow->first) return n->shadow->first;
    if (n->first) return n->first;
    while (n && n != stop) {
        if (n->next) return n->next;
        struct wnode *p = n->parent;
        if (wd_is_shadow_root(p)) { struct wnode *h = p->parent; if (h->first) return h->first; n = h; continue; }
        n = p;
    }
    return 0;
}

/* SOMA_969_EDITAR: un trozo del documento (Range del DOM): principio (0) y final (1), como (nodo, unidades UTF-16 o numero de hijo). Los que estan
 * en la lista se ponen al dia solos cuando el documento cambia (wd_remove, wd_insert_before, wd_texto_cambia) */
struct wrango { struct wnode *n[2]; uint32_t o[2]; struct wdoc *d; };
struct wtira { const void **p; uint32_t n, cap; };
struct wdoc {
    void *css_de;                          /* SOMA_994: a quien se avisa de los cambios (struct wcss) */
    uint32_t hojas_mut, imgs_mut;          /* SOMA_1298_RATON: suben cuando cambia algo que puede cambiar las hojas de estilo puestas o que foto coge un <img> */
    uint8_t muta;                          /* SOMA_1034_REPINTA: desde la ultima maquetacion ha cambiado algo mas que clases y estilos */
    uint8_t hay_medio;             /* SOMA_1032_VIDEO: algun <video> o <audio> */
    uint8_t hay_marco;             /* SOMA_991: algun <iframe> */
    uint8_t sombras;               /* SOMA_1098_ENCAJE: ha venido algun <template shadowrootmode> */
    uint8_t renglon;               /* SOMA_1124: con las webs de antes y las "casi normales" (dt 3), un renglon solo de fotos mide lo que ellas: sin el hueco de la letra debajo */
    uint8_t dt, raro;              /* SOMA_1119: el primer <!doctype>: 0 no hay, 1 normal, 2 de los antiguos; raro: se maqueta como las webs de antes ("quirks") */
    uint8_t hay_smil;              /* SOMA_987: algun <animate>, <set>... */
    struct wa_arena ar;
    /* SOMA_980_MEMORIA (web_mem.inc): bloques de textos, lo que hay que soltar (0 textos, 1 estilos, 2 nodos sueltos, 3 estilos libres), nodos y atributos libres */
    struct wcadb *cad; int ncad, capcad; void *cadl[14]; void *atomos[256]; struct wtira tira[4]; uint32_t cad_b, tira_b, sue_antes, vuelta; struct wnode *libres; struct wattr *atrs; struct wdoc *sigd;
    struct wnode *root, *html, *head, *body;
    struct wescribe *esc;          /* SOMA_1331: el script de ahora ha usado document.write (web_escribe.inc) */
    struct wnode *tras; struct wb tras_t;      /* SOMA_1331: un <script src> escrito que aun no ha corrido, y lo que se ha escrito detras de el, que no se lee hasta entonces */
    uint8_t sin_escribir;          /* SOMA_1330: corre un script async o puesto por otro: document.write no hace nada, como en Chrome */
    struct wnode *analiza;         /* SOMA_1124: mientras se ejecutan los guiones de la pagina, el de ahora: lo que hay detras aun no ha llegado para innerHTML (0 = ya esta todo) */
    const char *title;
    char base[4096];               /* URL base del documento */
    uint32_t next_uid;
    struct wnode *focus;
    void *sheets;                  /* hojas de estilo (web_css) */
    uint32_t nodes;
    /* SOMA_818_SELECCION: el texto seleccionado con el raton. Cada extremo es (nodo de texto, posicion en su texto ya
     * normalizado por la maquetacion). sel_a..sel_b: lo que fija el ancla (una palabra o un parrafo con doble y triple clic);
     * sel_s..sel_e: la seleccion, ordenada. sel_gen sube con cada cambio (obliga a repintar) */
    struct wnode *sel_an, *sel_bn, *sel_sn, *sel_en;
    uint32_t sel_ao, sel_bo, sel_so, sel_eo;
    int sel_on, sel_gran; uint32_t sel_gen;
    struct wrango rsel; uint8_t rsel_hay, rsel_atras, rsel_lista;   /* SOMA_969: la seleccion para el script; atras: el foco es el principio */
    struct waviso { struct waviso *next; struct wnode *n; char *txt; } *avisos;   /* SOMA_972: lo de setCustomValidity */
    struct wnode *llena;                   /* SOMA_1037: el elemento a pantalla completa, o 0 */
    struct wnode *sup[16]; int nsup;       /* SOMA_978: popover y <dialog> modales abiertos, en el orden en que se abrieron */
    struct wnode *rodo[16]; int nrodo;   /* SOMA_962_VISTA: cajas que se han desplazado y a las que hay que avisar con "scroll" */
};
static inline void wd_encima(struct wdoc *d, struct wnode *n, int si)   /* SOMA_978: lo pone encima de todo, o lo quita */
{
    int k = 0; for (int i = 0; i < d->nsup; i++) if (d->sup[i] != n) d->sup[k++] = d->sup[i];
    d->nsup = k; if (si && k < 16) d->sup[d->nsup++] = n;
}
static inline void wd_rodo(struct wdoc *d, struct wnode *n) { if (!d) return; for (int i = 0; i < d->nrodo; i++) if (d->rodo[i] == n) return; if (d->nrodo < 16) d->rodo[d->nrodo++] = n; }

/* SOMA_972_CONTROLES: el foco (WNF_FOCUS en el, F2_FOCO_D en el y en lo que lo contiene) y los avisos propios de un campo */
void wd_foco(struct wdoc *d, struct wnode *n);
const char *wd_aviso(const struct wdoc *d, const struct wnode *n);
void wd_aviso_pon(struct wdoc *d, struct wnode *n, const char *txt);
struct wnode *wd_formulario(struct wnode *n);                           /* el suyo: el de form="id" o el que lo contiene */

/* creacion / DOM */
struct wdoc *wd_new(void);
void wd_free(struct wdoc *d);
struct wnode *wd_new_elem(struct wdoc *d, const char *name, uint32_t nlen);
struct wnode *wd_new_text(struct wdoc *d, const char *s, uint32_t n);
extern uint32_t wd_marco_src;
void wd_append(struct wnode *parent, struct wnode *c);
void wd_insert_before(struct wnode *parent, struct wnode *c, struct wnode *ref);
void wd_remove(struct wnode *c);
/* SOMA_969_EDITAR */
int  wd_rango_mete(struct wrango *r);                                   /* 0 = sin memoria */
void wd_rangos_poda(int (*vivo)(void *ud, void *r), void *ud);           /* quita los que ya no usa nadie (recolector) */
void wd_rsel_viva(struct wdoc *d);
void wd_texto_cambia(struct wnode *n, uint32_t desde, uint32_t quita, uint32_t pone);   /* en unidades UTF-16 */
void wd_texto_parte(struct wnode *n, uint32_t en, struct wnode *nuevo);
uint32_t wd_indice(const struct wnode *n);
int  wd_cmp_pos(const struct wnode *a, uint32_t ao, const struct wnode *b, uint32_t bo);   /* -1, 0, 1; 2 = arboles distintos */
const char *wd_attr(const struct wnode *n, const char *name);
int web_feat_off(const char *name);   /* SOMA_188: soma.<name>=off */
/* SOMA_526_CANVAS: enlace entre el canvas 2D (web_js_canvas.c) y la maquetacion (web_layout.c). Va aqui porque web_html.c esta en
 * todos los programas que usan una de las dos partes, y algunas pruebas solo tienen una. */
struct wd_canvas_hooks {
    uint32_t serial;                                                                     /* cambia con cada dibujo */
    uint32_t suyo;                                                                       /* SOMA_1300: lo deja img: el numero del ultimo dibujo de ese canvas (0: no se sabe, es de WebGL) */
    int  (*img)(const struct wnode *n, int *w, int *h, const uint32_t **px);             /* pixeles de un canvas */
    const uint64_t *(*teselas)(const struct wnode *n, int *tx, int *ty);                 /* SOMA_1301_LIENZO: un numero por cada cuadro de 64 x 64 puntos, distinto si cambia lo que hay */
    void (*doc_free)(struct wdoc *d);
    void (*text)(uint8_t *mask, int mw, int mh, int x, int baseline, const char *s, uint32_t n, int px, int fl);   /* cobertura 0..255 */
    int  (*cara)(struct wdoc *d, const char *fam, int peso, int cursiva, int px);              /* SOMA_995: la @font-face de la pagina, 0 = no es suya */
    int  (*text_w)(const char *s, uint32_t n, int px, int fl, int *asc, int *dsc);            /* ancho en 1/64 px */
    int  (*page_img)(struct wdoc *d, struct wnode *img, const uint32_t **px, int *w, int *h, int *alpha, int *nw, int *nh);   /* nw, nh: su tamano de verdad (los pixeles guardados pueden ser menos) */
    const void *(*filtro)(struct wdoc *d, const char *t);                                     /* SOMA_1011: un filter de CSS, leido; 0 = ninguno */
    int  (*junta)(uint32_t *dst, uint32_t *s, int W, int H, const int *z, const uint8_t *mk, int op, const void *fil, uint32_t scol, int sig);   /* ver web_lienzo.inc */
};
extern struct wd_canvas_hooks wd_canvas;
extern void (*wd_al_liberar)(struct wdoc *d);   /* SOMA_830_BUSCAR */
/* SOMA_823_SUBIR: los archivos elegidos en un <input type=file> (input.files para el JavaScript); lo pone web_page.c */
extern int (*wd_archivo)(const struct wnode *n, int i, const char **nombre, uint32_t *tam, const char **tipo);
void wd_set_attr(struct wdoc *d, struct wnode *n, const char *name, const char *val);
void wd_del_attr(struct wnode *n, const char *name);
int  wd_tag_of(const char *name, uint32_t n);
struct wnode *wd_doc_nuevo(struct wdoc *d, const char *t, uint32_t len, int xml);   /* SOMA_971: otro documento (DOMParser, createHTMLDocument) en la misma memoria; 0 = XML mal formado */
struct wnode *xml_elem(struct wdoc *d, const char *nm, uint32_t l);
const char *wd_cad(struct wdoc *d, const char *s, uint32_t n); void wd_cad_tira(struct wdoc *d, const char *s); void *wd_estilo_libre(struct wdoc *d); void wd_valor(struct wdoc *d, struct wnode *n, const char *s, uint32_t len);   /* SOMA_980 */
void wd_protege(struct wdoc *d, const struct wnode *n); int wd_por_reciclar(const struct wdoc *d); void wd_recicla(struct wdoc *d, void (*protege)(void *ud), void *ud);
int wd_es_svg(const struct wnode *n); const char *wd_nombre(const struct wnode *n); const char *wd_nombre_atr(const struct wnode *n, const char *a);   /* SOMA_979 */
extern void (*wd_cambio)(struct wdoc *d, struct wnode *n, int que, const char *nom, const char *v0, const char *v1);   /* SOMA_994: 1 atributo, 2 entra, 3 sale, 4 texto */
extern uint32_t wd_valor_n, wd_gen_a;                                   /* SOMA_1317: wd_gen_a sube solo si cambia el arbol (no con un atributo) */
extern uint32_t wd_gen;                                                /* SOMA_971 */
struct wnode *wd_by_id(struct wnode *root, const char *id);
int  wd_has_class(const struct wnode *n, const char *cls);
void wd_text_content(const struct wnode *n, struct wb *out);
void wd_set_text(struct wdoc *d, struct wnode *n, const char *s);
void wd_outer_html(const struct wnode *n, struct wb *out, int inner_only);
const char *wd_sin_cr(const char *h, uint32_t *n);      /* SOMA_1126: \r\n y \r como \n */
void wd_html_hasta(const struct wnode *n, struct wb *out, int inner_only, const struct wnode *hasta);      /* SOMA_1124: sin lo que va detras de hasta */
struct wnode *wd_por_llegar(const struct wdoc *d, const struct wnode *e);      /* SOMA_1124: el primer hijo de e que el analizador aun no habria leido, 0 = ninguno */
extern struct wnode *(*wd_plantilla)(const struct wnode *n);       /* SOMA_1098_ENCAJE: el fragmento con lo de dentro de un <template> (su content), o 0 */
struct wnode *wd_clone(struct wdoc *d, const struct wnode *n, int deep);
int  wd_is_ancestor(const struct wnode *a, const struct wnode *n);

/* analisis */
void wd_parse(struct wdoc *d, const char *html, uint32_t len);
/* SOMA_1331_ESCRIBE: document.write desde el script s, que aun no ha acabado. Si lo escrito trae un script en linea, se para en el (*guion): hay que ejecutarlo y seguir con lo que quede (en resto).
 * 1 = se ha parado, 0 = todo leido, -1 = ese script no esta en la pagina. wd_escribe_fin: el script ha acabado */
int wd_escribe(struct wdoc *d, struct wnode *s, const char *html, uint32_t len, struct wnode **guion, struct wb *resto); void wd_escribe_fin(struct wdoc *d);
void wd_parse_fragment(struct wdoc *d, struct wnode *ctx, const char *html, uint32_t len); void wd_parse_fragment_en(struct wdoc *d, struct wnode *ctx, const struct wnode *sitio, const char *html, uint32_t len);   /* SOMA_1303 */
void wd_decode_entities(const char *s, uint32_t n, struct wb *out);
uint32_t wd_latin1_to_utf8(const uint8_t *in, uint32_t n, char *out, uint32_t max);
#endif
