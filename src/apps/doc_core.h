/* SOMA_368_DOCUMENTOS: el procesador de textos de SOMA (nucleo puro: sin nucleo del sistema ni libc; se prueba en el anfitrion).
 *
 * Un documento es una lista de parrafos. Cada parrafo tiene su estilo (normal, titulos 1-3, viñetas, numerada, cita), su alineacion
 * y su texto UTF-8 con un byte de formato por byte de texto (negrita, cursiva, subrayado, tachado). Las posiciones son (parrafo,
 * byte) y siempre caen al principio de un caracter.
 *
 * Formatos: el propio de SOMA ("SOMA-DOC 5"; lee tambien del 1 al 4, validado al cargar), Markdown y texto. DOCX y ODT estan en doc_fmt.c (escribir, en el
 * nucleo) y doc_fmt_lee.c (leer: en x86_64 solo en el servicio aislado mimesvc, que devuelve el documento en el formato propio).
 * Memoria: hj_alloc/hj_free (hoja_core.h), que pone cada entorno. */
#ifndef DOC_CORE_H
#define DOC_CORE_H
#include <stdint.h>

#define DC_MAXP   20000u                 /* parrafos */
#define DC_MAXN   (256u * 1024u)          /* bytes por parrafo */
enum { DCE_NORMAL = 0, DCE_T1, DCE_T2, DCE_T3, DCE_VINETA, DCE_NUMERADA, DCE_CITA, DCE_IND1, DCE_IND2, DCE_IND3, DCE_N };   /* SOMA_456_INDICE: las lineas del indice */
#define DCE_ES_TITULO(e) ((e) >= DCE_T1 && (e) <= DCE_T3)
#define DCE_ES_INDICE(e) ((e) >= DCE_IND1 && (e) <= DCE_IND3)
enum { DCA_IZQ = 0, DCA_CENTRO, DCA_DER, DCA_JUST, DCA_N };
#define DCF_B 1u                          /* negrita */
#define DCF_I 2u                          /* cursiva */
#define DCF_U 4u                          /* subrayado */
#define DCF_S 8u                          /* tachado */
#define DCF_TODO 15u
/* SOMA_431_FORMATO: formato de caracter completo. Cada byte de texto lleva un atributo (uint16_t): los 64 primeros son solo
 * marcas (el numero ES la mascara: 0 = normal, DCF_B = negrita...); los demas estan en la tabla del documento (fuente, tamano,
 * color, resaltado). La tabla solo crece (y se compacta si se llena): un atributo no cambia de significado mientras se edita. */
#define DCF_SUP 16u                       /* superindice */
#define DCF_SUB 32u                       /* subindice */
#define DCF_MARCAS 63u
#include "fuentes_lista.h"                                       /* SOMA_517_FUENTES */
enum { DCL_ESTILO = 0, DCL_SANS, DCL_SERIF, DCL_MONO, DCL_X0, DCL_N = DCL_X0 + FX_NFAM };   /* fuente: la del estilo, Liberation Sans, Serif, Mono; SOMA_517: + las familias anadidas */
#define DCL_ES_X(f) ((f) >= DCL_X0 && (f) < DCL_N)
/* la familia anadida que repite una de siempre (Liberation Serif): en los documentos se usa la de siempre */
#define DCL_X_REPITE(i) (!fx_tab()[(i)].clave[0] || (fx_tab()[(i)].clave[0] == 'l' && fx_tab()[(i)].clave[1] == 'i' && fx_tab()[(i)].clave[2] == 'b'))
#define DC_RGB(c) (0x01000000u | ((uint32_t)(c) & 0xFFFFFFu))     /* color puesto (0 = automatico / sin resaltado) */
#define DC_TAM_MIN 2u                     /* medios puntos: 1 pt */
#define DC_TAM_MAX 400u                   /* 200 pt */
#define DC_ATR_FIJOS 64u
#ifndef DC_MAXATR
#define DC_MAXATR 60000u                  /* (las pruebas lo bajan para ver la compactacion) */
#endif
struct dc_atr { uint8_t fl, fuente; uint16_t tam; uint32_t color, fondo; uint16_t enl, com, ins, del; };   /* SOMA_1060: ins, del */   /* tam en medios puntos (0 = el del estilo); enl: SOMA_455; com: SOMA_934 */
enum { DCC_FUENTE = 1, DCC_TAM = 2, DCC_COLOR = 4, DCC_FONDO = 8, DCC_VERT = 16, DCC_ENL = 32, DCC_COM = 64, DCC_INS = 128, DCC_DEL = 256 };   /* campos (y bits de "mezclado") */
/* SOMA_455_VINCULOS: un vinculo (hipervinculo) es un campo mas del atributo: enl = el numero de su direccion en una tabla comun a
 * todos los documentos (las direcciones se guardan una vez: "https://...", "mailto:..." o "#marca"), 0 = sin vinculo. Quitar el
 * formato (dc_aplica) no quita el vinculo; dc_pon(DCC_ENL, 0) si. */
#define DC_URL_MAX   2000u                /* bytes de una direccion */
#define DC_URL_N     8000u                /* direcciones distintas (la tabla solo crece) */
uint16_t dc_url_id(const char *u, uint32_t n);                  /* su numero (la anade); 0 si no vale o no cabe */
const char *dc_url(uint16_t id);                                /* "" si no hay */
int  dc_url_valida(const char *u, uint32_t n);                  /* sin espacios ni controles ni comillas, ni < > \\ ^ ` { | } */
int  dc_url_segura(const char *u);                              /* se puede abrir: http://, https://, mailto: */
uint32_t dc_url_normal(const char *u, uint32_t n, char *o, uint32_t cap);   /* lo escrito por el usuario: "www.x.es" -> "https://www.x.es", "a@b.es" -> "mailto:a@b.es"; 0 si no vale */

/* SOMA_439_PARRAFO: formato de parrafo. Medidas en veintavos de punto ("twips": 1 cm = 567, 1 pt = 20). Lo que no esta puesto
 * (su bit en pon) sale del estilo del parrafo. La primera linea puede entrar (pri > 0) o salir (pri < 0: sangria francesa). */
enum { DCP_IZQ = 1, DCP_DER = 2, DCP_PRI = 4, DCP_ANTES = 8, DCP_DESPUES = 16, DCP_INTER = 32, DCP_TODO = 63 };
enum { DCI_MULT = 0, DCI_MINIMO, DCI_EXACTO, DCI_N };   /* interlineado: multiplo (inter en %, 100 = sencillo) o al menos / exacto (twips) */
#define DCM_SALTO  1u                     /* salto de pagina antes */
#define DCM_JUNTO  2u                     /* conservar con el siguiente */
#define DCM_ENTERO 4u                     /* conservar las lineas juntas */
#define DCM_TODO   7u
enum { DCT_IZQ = 0, DCT_CENTRO, DCT_DER, DCT_DECIMAL, DCT_N };   /* tabulaciones */
enum { DCR_NADA = 0, DCR_PUNTOS, DCR_GUIONES, DCR_RAYA, DCR_N };  /* su relleno */
#define DC_MAXTAB 16
#define DC_MAXMED 31680                   /* 55,9 cm: ninguna medida pasa de aqui */
#define DC_TAB_DEF 709                    /* tabulaciones por defecto: cada 1,25 cm */
struct dc_tab { int16_t pos; uint8_t tipo, relleno; };
struct dc_pfmt { uint8_t pon, marcas, inter_modo, ntab; int16_t izq, der, pri; uint16_t antes, despues, inter; struct dc_tab tab[DC_MAXTAB]; };

/* SOMA_440_PAGINA: la pagina (twips): tamano, margenes, distancia del encabezado y del pie al borde, el numero de la primera
 * pagina y si la primera lleva otro encabezado y pie. ancho = 0: la de siempre (A4 vertical, 2,5 / 3 cm). El encabezado y el pie
 * son documentos aparte (zona[]); en su texto, los campos "numero de pagina" y "numero de paginas" son un caracter de uso privado. */
struct dc_pag { uint16_t ancho, alto, sup, inf, izq, der, cab, pie, inicio; uint8_t marcas; };
#define DCG_PRIMERA 1u                    /* primera pagina distinta */
#define DCG_TODO    1u
enum { DCZ_CAB = 0, DCZ_PIE, DCZ_CAB1, DCZ_PIE1, DCZ_N };   /* encabezado, pie; los de la primera pagina */
#define DC_PAG_MIN  2835                  /* 5 cm */
#define DC_CAMPO_PAG  "\356\200\200"       /* U+E000: numero de pagina */
#define DC_CAMPO_NPAG "\356\200\201"       /* U+E001: numero de paginas */
enum { DCK_NADA = 0, DCK_PAG, DCK_NPAG };

/* SOMA_444_TABLAS: como en Word, las celdas son parrafos normales que dicen de que tabla, fila y columna son (tabla 0: fuera de
 * las tablas). Una tabla es un tramo seguido de parrafos con el mismo numero, por filas y columnas, sin huecos; una celda, uno o
 * mas parrafos seguidos. Lo de la tabla entera (columnas, bordes, fila de encabezado) esta en d->tb[tabla - 1]. */
#define DC_MAXCOL 32
#define DC_MAXTB  4096
enum { DCB_NADA = 0, DCB_TODOS, DCB_FUERA, DCB_N };              /* bordes */
#define DCT_CAB 4u                                                /* repetir la primera fila arriba de cada pagina */
#define DC_COL_MIN 284                                            /* 0,5 cm */
struct dc_tbl { uint8_t ncol, marcas; uint16_t ancho[DC_MAXCOL]; };   /* marcas: bordes (2 bits) | DCT_CAB; ancho en twips */

/* SOMA_445_IMAGENES: una imagen va en el texto como un caracter propio (U+E100 + su numero en d->img, 3 bytes en UTF-8, como los
 * campos) y se maqueta como una letra del tamano de la imagen. Sus bytes (PNG, JPEG o GIF, tal cual) se comparten entre las
 * copias del documento (deshacer) con un contador. */
#define DC_IMG_MAX   3840                                         /* U+E100 .. U+EFFF */
#define DC_IMG_BYTES (32u << 20)                                  /* una imagen, como mucho 32 MiB */
#define DC_IMG_MIN   57                                           /* 1 mm */
enum { DCIM_NADA = 0, DCIM_PNG, DCIM_JPEG, DCIM_GIF, DCIM_N };
struct dc_imgdat { uint32_t ref, n; uint8_t b[]; };
struct dc_img { struct dc_imgdat *dat; uint16_t pw, ph; int32_t ancho, alto; uint8_t fmt; };   /* pw x ph: pixeles; ancho x alto: twips */

struct dc_par { char *t; uint16_t *f; uint32_t n, cap; uint8_t estilo, alin; uint16_t fm; struct dc_pfmt pf;
                uint16_t tabla, fila; uint8_t col; uint32_t fondo; uint16_t mins, mdel; };   /* SOMA_1060_CAMBIOS: su fin de parrafo, insertado o borrado (revision + 1) */   /* SOMA_444_TABLAS: su celda y el sombreado (DC_RGB) */   /* fm: el formato de la marca de parrafo (lo que se escribe si esta vacio) */
/* SOMA_934_COMENTARIOS: un comentario va sobre un tramo del texto como un campo mas del atributo (como un vinculo): com = su numero
 * en d->com + 1 (0 = sin comentario). Asi sigue al texto en todo lo que se edite (escribir dentro, borrar, partir parrafos, deshacer).
 * Un caracter lleva como mucho un comentario. Escribir justo detras del tramo no lo alarga; quitar el formato no lo quita. Copiar y
 * pegar no lleva los comentarios (los de otro documento se quitan). La tabla solo crece: los que ya no estan en el texto no se
 * ven ni se guardan. */
#define DC_COM_MAX   4000u                /* comentarios por documento */
#define DC_COM_TXT   8000u                /* bytes del texto de uno */
#define DC_COM_AUTOR 64u
struct dc_com { char *t; uint32_t n; char autor[DC_COM_AUTOR]; char fecha[24]; uint8_t hecho; };   /* fecha: "2026-12-21T10:30:00Z" o "" */
/* SOMA_1060_CAMBIOS: control de cambios (doc_cambios.inc). autor "" = quien usa SOMA. d->marcar: el documento marca lo que se edita; d->rastreo: con
 * que revision (+ 1; 0 = sin marcar; DC_REV_CRUDO = un lector: cada cosa con lo que trae). Un cambio (struct dc_cam) es un tramo seguido de la misma
 * clase y autor; si acaba en un fin de parrafo, b es el principio del siguiente. */
#define DC_REV_MAX   4000u
#define DC_REV_CRUDO 0xFFFFu
struct dc_rev { char autor[DC_COM_AUTOR]; char fecha[24]; };
struct dc_doc { struct dc_par *p; uint32_t np, cap; struct dc_atr *at; uint32_t nat, capat;   /* at[k] = atributo DC_ATR_FIJOS + k */
                struct dc_pag pag; struct dc_doc *zona[DCZ_N];                        /* SOMA_440_PAGINA (0 = no hay) */
                struct dc_tbl *tb; uint32_t ntb, captb;                             /* SOMA_444_TABLAS */
                struct dc_img *img; uint32_t nimg, capimg;                          /* SOMA_445_IMAGENES */
                struct dc_doc **nota; uint32_t nnota, capnota;                      /* SOMA_459_NOTAS */
                struct dc_com *com; uint32_t ncom, capcom;                          /* SOMA_934_COMENTARIOS */
                struct dc_rev *rev; uint32_t nrev, caprev; uint16_t rastreo; uint8_t marcar; };   /* SOMA_1060_CAMBIOS */
struct dc_pos { uint32_t p, o; };
struct dc_cam { struct dc_pos a, b; uint16_t ins, del; };        /* SOMA_1060_CAMBIOS: ins, del: revision + 1 */

int  dc_nuevo(struct dc_doc *d);                                  /* un parrafo vacio. 0 = bien */
void dc_libera(struct dc_doc *d);
int  dc_copia(struct dc_doc *dst, const struct dc_doc *src);     /* dst sin iniciar */
int  dc_pos_cmp(struct dc_pos a, struct dc_pos b);
struct dc_pos dc_fin(const struct dc_doc *d);
struct dc_pos dc_ajusta(const struct dc_doc *d, struct dc_pos x);  /* dentro del documento y al principio de un caracter */
uint32_t dc_ant(const struct dc_par *p, uint32_t o);             /* caracter anterior / siguiente (UTF-8) */
uint32_t dc_sig(const struct dc_par *p, uint32_t o);

/* ---- editar (devuelven la posicion detras de lo hecho) */
struct dc_pos dc_inserta(struct dc_doc *d, struct dc_pos at, const char *s, uint32_t n, uint16_t f);   /* '\n' parte el parrafo; f: atributo de d */
struct dc_pos dc_borra(struct dc_doc *d, struct dc_pos a, struct dc_pos b);   /* [a, b) */
struct dc_pos dc_parte(struct dc_doc *d, struct dc_pos at);      /* Intro */
int  dc_formato(struct dc_doc *d, struct dc_pos a, struct dc_pos b, uint8_t mask, int on);   /* 1 si cambio algo */
int  dc_tiene(const struct dc_doc *d, struct dc_pos a, struct dc_pos b, uint8_t mask);       /* todo [a,b) lo tiene (vacio: el anterior) */
uint16_t dc_formato_en(const struct dc_doc *d, struct dc_pos x);  /* el atributo con el que se escribe en x (el del caracter anterior) */
/* SOMA_431_FORMATO: atributos */
const struct dc_atr *dc_atr_de(const struct dc_doc *d, uint16_t id);   /* nunca 0 (uno desconocido = normal) */
uint16_t dc_atr_id(struct dc_doc *d, const struct dc_atr *a);   /* el numero de ese atributo en d (lo anade); 0 si no cabe */
void dc_atr_norma(struct dc_atr *a);                             /* deja el atributo valido (sup/sub, tamano, fuente, colores) */
int  dc_atr_igual(const struct dc_atr *a, const struct dc_atr *b);
int  dc_pon(struct dc_doc *d, struct dc_pos a, struct dc_pos b, int campo, uint32_t v);   /* un campo DCC_* en [a, b); 1 si cambio */
void dc_atr_campo(struct dc_atr *a, int campo, uint32_t v);      /* lo mismo sobre un atributo suelto */
int  dc_aplica(struct dc_doc *d, struct dc_pos a, struct dc_pos b, const struct dc_atr *x);   /* todo el atributo (0 = quita el formato) */
uint32_t dc_atr_rango(const struct dc_doc *d, struct dc_pos a, struct dc_pos b, struct dc_atr *o);   /* el del principio; bits DCC_* = varia */
const char *dc_nombre_fuente(int f);
/* SOMA_439_PARRAFO */
void dc_pfmt_estilo(int estilo, struct dc_pfmt *o);              /* lo que pone el estilo (pon = 0) */
void dc_pfmt_efectivo(const struct dc_par *p, struct dc_pfmt *o); /* lo que vale: lo puesto y, si no, lo del estilo */
void dc_pfmt_norma(struct dc_pfmt *f);                           /* medidas en rango, tabulaciones en orden y sin repetir */
int  dc_pfmt_igual(const struct dc_pfmt *a, const struct dc_pfmt *b);
int  dc_pfmt_pon(struct dc_doc *d, uint32_t pa, uint32_t pb, int campo, int32_t v);   /* un campo DCP_* (DCP_INTER: % o twips segun el modo) */
int  dc_pfmt_inter(struct dc_doc *d, uint32_t pa, uint32_t pb, int modo, int32_t v);
int  dc_pfmt_marca(struct dc_doc *d, uint32_t pa, uint32_t pb, uint8_t mask, int on);
int  dc_pfmt_tab(struct dc_doc *d, uint32_t pa, uint32_t pb, int32_t pos, int tipo, int relleno);   /* pone (o cambia) la de pos */
int  dc_pfmt_quita_tab(struct dc_doc *d, uint32_t pa, uint32_t pb, int32_t pos);    /* la de pos (+- 1 mm) */
int  dc_pfmt_quita(struct dc_doc *d, uint32_t pa, uint32_t pb);  /* todo al del estilo */
/* SOMA_440_PAGINA */
void dc_pag_defecto(struct dc_pag *g);
void dc_pag_norma(struct dc_pag *g);                             /* medidas en rango: siempre queda texto en la pagina */
int  dc_pag_igual(const struct dc_pag *a, const struct dc_pag *b);
void dc_pag_de(const struct dc_doc *d, struct dc_pag *g);        /* la que vale (la de siempre si no hay) */
int  dc_pag_pon(struct dc_doc *d, const struct dc_pag *g);       /* 1 si cambio */
struct dc_doc *dc_zona(struct dc_doc *d, int z, int crear);      /* el encabezado o pie z (0 si no hay y no se crea) */
int  dc_zona_vacia(const struct dc_doc *z);                      /* 0 o un parrafo sin texto */
void dc_zona_quita(struct dc_doc *d, int z);
int  dc_campo(const struct dc_par *p, uint32_t o);               /* DCK_*: el campo que empieza en o */
/* SOMA_444_TABLAS */
int  dc_tablas_ok(const struct dc_doc *d);                        /* 1 si todas las tablas estan bien formadas */
const struct dc_tbl *dc_tabla_de(const struct dc_doc *d, uint32_t p);   /* la de ese parrafo (0 si no esta en una) */
uint32_t dc_tabla_filas(const struct dc_doc *d, uint32_t p);
void dc_tabla_rango(const struct dc_doc *d, uint32_t p, uint32_t *ini, uint32_t *fin);   /* los parrafos de su tabla */
void dc_celda_rango(const struct dc_doc *d, uint32_t p, uint32_t *ini, uint32_t *fin);   /* los de su celda (o el mismo) */
uint32_t dc_celda_busca(const struct dc_doc *d, uint32_t p, uint32_t fila, uint32_t col); /* el primer parrafo de esa celda */
int  dc_tabla_nueva(struct dc_doc *d, uint32_t en, int filas, int cols, int32_t ancho);  /* delante del parrafo en; el primero o -1 */
int  dc_tabla_fila(struct dc_doc *d, uint32_t p, int abajo);      /* fila nueva; el primer parrafo de la fila o -1 */
int  dc_tabla_col(struct dc_doc *d, uint32_t p, int derecha);     /* columna nueva; su parrafo en la fila de p o -1 */
int  dc_tabla_quita_fila(struct dc_doc *d, uint32_t p);           /* 0 bien (la ultima fila: la tabla) */
int  dc_tabla_quita_col(struct dc_doc *d, uint32_t p);
int  dc_tabla_quita(struct dc_doc *d, uint32_t p);
int  dc_tabla_bordes(struct dc_doc *d, uint32_t p, int modo);     /* 1 si cambio */
int  dc_tabla_cab(struct dc_doc *d, uint32_t p, int on);
int  dc_tabla_ancho(struct dc_doc *d, uint32_t p, int col, int32_t tw);   /* esa columna (la siguiente cede o toma lo que haga falta) */
int  dc_celda_fondo(struct dc_doc *d, uint32_t pa, uint32_t pb, uint32_t color);  /* el sombreado de las celdas de esos parrafos */
int  dc_tabla_def(struct dc_doc *d, const struct dc_tbl *t);   /* una tabla nueva (para los lectores): su numero o 0 */
void dc_estilo(struct dc_doc *d, uint32_t pa, uint32_t pb, int estilo);
void dc_alin(struct dc_doc *d, uint32_t pa, uint32_t pb, int alin);
/* SOMA_445_IMAGENES */
int  dc_img_medidas(const uint8_t *b, uint32_t n, int *w, int *h);   /* DCIM_*: el formato y los pixeles, sin decodificar (0 = no vale) */
int  dc_img_nueva(struct dc_doc *d, const uint8_t *b, uint32_t n, int32_t ancho, int32_t alto);   /* copia los bytes; su numero o -1 (ancho 0: 96 ppp) */
int  dc_img_en(const struct dc_par *p, uint32_t o);               /* la imagen que empieza en o (numero + 1) o 0 */
struct dc_pos dc_inserta_img(struct dc_doc *d, struct dc_pos at, int k, uint16_t f);
int  dc_img_tam(struct dc_doc *d, int k, int32_t ancho, int32_t alto);   /* 1 si cambio */
void dc_img_limpia(struct dc_doc *d);                              /* fuera las que ya no estan en el texto (y en sus zonas) */
int  dc_img_copia(struct dc_doc *d, const struct dc_doc *src, int k);   /* la de src, en d (los mismos bytes): su numero o -1 */
/* SOMA_459_NOTAS: notas al pie. Una nota va en el texto como un caracter propio (U+F000 + su numero en d->nota, 3 bytes en UTF-8,
 * como las imagenes) y su texto es un documento aparte, d->nota[k] (sin notas, tablas, encabezados ni pagina). En el texto se
 * numeran por el orden en que salen (1, 2...). Cada nota esta una vez: copiar texto con notas copia sus notas. */
#define DC_NOTA_MAX 2048                                          /* U+F000 .. U+F7FF */
int  dc_nota_en(const struct dc_par *p, uint32_t o);               /* la nota que empieza en o (numero + 1) o 0 */
int  dc_nota_nueva(struct dc_doc *d);                              /* una nota con un parrafo vacio: su numero o -1 */
struct dc_pos dc_inserta_nota(struct dc_doc *d, struct dc_pos at, int k, uint16_t f);
int  dc_nota_copia(struct dc_doc *d, const struct dc_doc *src, int k);   /* una copia de la de src, en d: su numero o -1 */
int  dc_nota_orden(const struct dc_doc *d, int k);                 /* su numero en el texto (1, 2...) o 0 si no esta */
uint32_t dc_notas_hay(const struct dc_doc *d);                     /* cuantas notas hay en el texto */
void dc_notas_limpia(struct dc_doc *d);                            /* fuera las que ya no estan; en d->nota por orden; una vez cada una */
/* SOMA_1060_CAMBIOS */
int  dc_rev_nueva(struct dc_doc *d, const char *autor, const char *fecha);   /* su numero (0..; la misma si ya esta) o -1 */
int  dc_borrado(const struct dc_doc *d, const struct dc_par *p, uint32_t o); /* ese caracter esta marcado como borrado */
int  dc_cam_hay(const struct dc_doc *d);
uint32_t dc_cam_cuantos(const struct dc_doc *d);
int  dc_cam_en(const struct dc_doc *d, struct dc_pos x, struct dc_cam *c);   /* el del cursor (o el que acaba en el) */
int  dc_cam_sig(const struct dc_doc *d, struct dc_pos x, struct dc_cam *c);  /* el primero que hay en x o detras */
int  dc_cam_ant(const struct dc_doc *d, struct dc_pos x, struct dc_cam *c);  /* el ultimo que hay delante de x */
int  dc_cam_resuelve(struct dc_doc *d, struct dc_pos a, struct dc_pos b, int acepta);   /* acepta o rechaza lo que hay en [a, b); 1 si habia algo */
/* SOMA_1061_COMPARA: [a, b) pasa a decir lo que x, cambiando solo lo que cambia (con dc_rev_nueva y rastreo, como cambios marcados). hereda: lo
 * nuevo dentro de un parrafo, con la letra de donde entra. 0 = bien */
int  dc_compara(struct dc_doc *d, struct dc_pos a, struct dc_pos b, const struct dc_doc *x, int hereda);
int  dc_par_final(struct dc_par *o, const struct dc_doc *d, uint32_t i);   /* ese parrafo sin lo borrado: 1 = en o (dc_par_suelta); 0 = vale el del documento */
void dc_par_suelta(struct dc_par *o);
int  dc_final(struct dc_doc *o, const struct dc_doc *d);           /* una copia con todo aceptado (o, sin iniciar). 0 = bien */
/* SOMA_934_COMENTARIOS */
int  dc_com_nuevo(struct dc_doc *d, const char *t, uint32_t n, const char *autor, const char *fecha);   /* su numero (0..) o -1 */
int  dc_com_texto(struct dc_doc *d, int k, const char *t, uint32_t n);   /* 0 bien */
void dc_com_meta(struct dc_doc *d, int k, const char *autor, const char *fecha);   /* el autor y la fecha (una linea cada uno) */
int  dc_com_pon(struct dc_doc *d, struct dc_pos a, struct dc_pos b, int k);   /* el comentario k sobre [a, b) (quita el que hubiera); 1 si cambio */
int  dc_com_quita(struct dc_doc *d, int k);                         /* lo quita del texto; 1 si estaba */
int  dc_com_en(const struct dc_doc *d, struct dc_pos x);            /* el del caracter de x (o, al final de un tramo, el de antes): numero + 1 o 0 */
int  dc_com_rango(const struct dc_doc *d, int k, struct dc_pos *a, struct dc_pos *b);   /* de su primer caracter a detras del ultimo; 0 si no esta */
uint32_t dc_com_lista(const struct dc_doc *d, int *o, uint32_t cap);   /* los que estan en el texto, por donde empiezan */
/* SOMA_456_INDICE: el indice (tabla de contenido). Cada titulo (1 a 3) tiene una marca, "#" + su texto (los espacios y lo que no
 * cabe en una direccion, con %XX; el segundo titulo igual, "#texto#2"...); las lineas del indice (estilos Indice 1 a 3) son
 * vinculos a esas marcas con el texto del titulo, un tabulador a la derecha con puntos y su pagina. */
uint32_t dc_ancla(const struct dc_doc *d, uint32_t p, char *o, uint32_t cap);   /* la marca del titulo p ("#..."); 0 si no es un titulo con texto */
int  dc_ancla_busca(const struct dc_doc *d, const char *url);    /* el titulo con esa marca, o -1 */
void dc_ancla_nombre(const char *url, char *o);                  /* para DOCX y ODT: "_Toc" + 8 cifras hexadecimales (o[13]) */
int  dc_indice_rango(const struct dc_doc *d, uint32_t p, uint32_t *a, uint32_t *b);   /* el indice (sus lineas seguidas) en el que esta p */
/* quita el indice que hubiera en en (o el primero del documento, si en esta fuera de todos y hay uno con reemplaza) y pone uno
 * nuevo delante del parrafo en (o en su sitio): una linea por titulo, con "0" de pagina. tab: el tabulador de la derecha (twips
 * desde el margen). Devuelve cuantas lineas (0 si no hay titulos: una que lo dice) o -1; *ini: su primer parrafo */
int  dc_indice_pon(struct dc_doc *d, uint32_t en, int32_t tab, uint32_t *ini);
/* las paginas de las lineas del indice que empieza en ini (pag[p]: la pagina del parrafo p, ya con el numero de la primera) */
int  dc_indice_paginas(struct dc_doc *d, uint32_t ini, const uint32_t *pag);
/* las marcas que vienen en un archivo (bookmarks de Word, text:bookmark de ODT) en los titulos: los vinculos "#nombre" a ellas pasan a
 * ser vinculos a la marca del titulo (asi funcionan los indices de Word y de LibreOffice) */
struct dc_marca { char nom[64]; uint32_t p; };
void dc_marcas_resuelve(struct dc_doc *d, const struct dc_marca *m, uint32_t n);
/* SOMA_455_VINCULOS */
int  dc_enlace_rango(const struct dc_doc *d, struct dc_pos x, struct dc_pos *a, struct dc_pos *b);   /* el vinculo en x (o justo antes): su numero y su tramo, 0 si no */
/* pega otro documento en at (sus parrafos con sus estilos; el primero se une al parrafo de at). fin: detras de lo pegado */
int  dc_inserta_doc(struct dc_doc *d, struct dc_pos at, const struct dc_doc *src, struct dc_pos *fin);
uint32_t dc_texto(const struct dc_doc *d, struct dc_pos a, struct dc_pos b, char *o, uint32_t cap);   /* sin formato, '\n' entre parrafos */

/* ---- buscar */
int  dc_busca(const struct dc_doc *d, struct dc_pos desde, const char *q, struct dc_pos *a, struct dc_pos *b);   /* sin mayusculas ni tildes; 1 = hallado (vuelve al principio) */
int  dc_reemplaza_todo(struct dc_doc *d, const char *q, const char *r);   /* cuantas */
void dc_cuenta(const struct dc_doc *d, uint32_t *palabras, uint32_t *caracteres);

/* ---- formatos de texto */
uint32_t dc_serializa_tam(const struct dc_doc *d);
uint32_t dc_serializa(const struct dc_doc *d, char *o, uint32_t cap);   /* "SOMA-DOC 3" (el 4 si hay pagina o encabezados; el 5 con tablas; 6 imagenes; 7 vinculos; 8 notas); 0 si no cabe */
int  dc_carga(struct dc_doc *d, const char *s, uint32_t n);      /* d sin iniciar; 0 = bien (validado entero; lee "SOMA-DOC 1" al 8) */
int  dc_de_markdown(struct dc_doc *d, const char *s, uint32_t n);  /* d sin iniciar. # ## ###, - * +, 1., >, **, *, _, ~~, <u>, [texto](url), <url> */
uint32_t dc_a_markdown(const struct dc_doc *d, char *o, uint32_t cap);     /* las imagenes, como "[imagen]" (para la IA) */
uint32_t dc_a_markdown_img(const struct dc_doc *d, char *o, uint32_t cap); /* SOMA_445_IMAGENES: con sus bytes (data:) */
int  dc_de_texto(struct dc_doc *d, const char *s, uint32_t n);   /* d sin iniciar: un parrafo por linea */
uint32_t dc_a_texto(const struct dc_doc *d, char *o, uint32_t cap);
const char *dc_nombre_estilo(int e);
#endif
