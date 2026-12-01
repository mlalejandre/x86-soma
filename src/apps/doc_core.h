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
enum { DCE_NORMAL = 0, DCE_T1, DCE_T2, DCE_T3, DCE_VINETA, DCE_NUMERADA, DCE_CITA, DCE_N };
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
enum { DCL_ESTILO = 0, DCL_SANS, DCL_SERIF, DCL_MONO, DCL_N };   /* fuente: la del estilo, Liberation Sans, Serif, Mono */
#define DC_RGB(c) (0x01000000u | ((uint32_t)(c) & 0xFFFFFFu))     /* color puesto (0 = automatico / sin resaltado) */
#define DC_TAM_MIN 2u                     /* medios puntos: 1 pt */
#define DC_TAM_MAX 400u                   /* 200 pt */
#define DC_ATR_FIJOS 64u
#ifndef DC_MAXATR
#define DC_MAXATR 60000u                  /* (las pruebas lo bajan para ver la compactacion) */
#endif
struct dc_atr { uint8_t fl, fuente; uint16_t tam; uint32_t color, fondo; };   /* tam en medios puntos (0 = el del estilo) */
enum { DCC_FUENTE = 1, DCC_TAM = 2, DCC_COLOR = 4, DCC_FONDO = 8, DCC_VERT = 16 };   /* campos (y bits de "mezclado") */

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

struct dc_par { char *t; uint16_t *f; uint32_t n, cap; uint8_t estilo, alin; uint16_t fm; struct dc_pfmt pf;
                uint16_t tabla, fila; uint8_t col; uint32_t fondo; };   /* SOMA_444_TABLAS: su celda y el sombreado (DC_RGB) */   /* fm: el formato de la marca de parrafo (lo que se escribe si esta vacio) */
struct dc_doc { struct dc_par *p; uint32_t np, cap; struct dc_atr *at; uint32_t nat, capat;   /* at[k] = atributo DC_ATR_FIJOS + k */
                struct dc_pag pag; struct dc_doc *zona[DCZ_N];                        /* SOMA_440_PAGINA (0 = no hay) */
                struct dc_tbl *tb; uint32_t ntb, captb; };                          /* SOMA_444_TABLAS */
struct dc_pos { uint32_t p, o; };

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
/* pega otro documento en at (sus parrafos con sus estilos; el primero se une al parrafo de at). fin: detras de lo pegado */
int  dc_inserta_doc(struct dc_doc *d, struct dc_pos at, const struct dc_doc *src, struct dc_pos *fin);
uint32_t dc_texto(const struct dc_doc *d, struct dc_pos a, struct dc_pos b, char *o, uint32_t cap);   /* sin formato, '\n' entre parrafos */

/* ---- buscar */
int  dc_busca(const struct dc_doc *d, struct dc_pos desde, const char *q, struct dc_pos *a, struct dc_pos *b);   /* sin mayusculas ni tildes; 1 = hallado (vuelve al principio) */
int  dc_reemplaza_todo(struct dc_doc *d, const char *q, const char *r);   /* cuantas */
void dc_cuenta(const struct dc_doc *d, uint32_t *palabras, uint32_t *caracteres);

/* ---- formatos de texto */
uint32_t dc_serializa_tam(const struct dc_doc *d);
uint32_t dc_serializa(const struct dc_doc *d, char *o, uint32_t cap);   /* "SOMA-DOC 3" (el 4 si hay pagina o encabezados; el 5 con tablas); 0 si no cabe */
int  dc_carga(struct dc_doc *d, const char *s, uint32_t n);      /* d sin iniciar; 0 = bien (validado entero; lee "SOMA-DOC 1" al 5) */
int  dc_de_markdown(struct dc_doc *d, const char *s, uint32_t n);  /* d sin iniciar. # ## ###, - * +, 1., >, **, *, _, ~~, <u> */
uint32_t dc_a_markdown(const struct dc_doc *d, char *o, uint32_t cap);
int  dc_de_texto(struct dc_doc *d, const char *s, uint32_t n);   /* d sin iniciar: un parrafo por linea */
uint32_t dc_a_texto(const struct dc_doc *d, char *o, uint32_t cap);
const char *dc_nombre_estilo(int e);
#endif
