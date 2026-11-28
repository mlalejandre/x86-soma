/* SOMA_368_DOCUMENTOS: el procesador de textos de SOMA (nucleo puro: sin nucleo del sistema ni libc; se prueba en el anfitrion).
 *
 * Un documento es una lista de parrafos. Cada parrafo tiene su estilo (normal, titulos 1-3, viñetas, numerada, cita), su alineacion
 * y su texto UTF-8 con un byte de formato por byte de texto (negrita, cursiva, subrayado, tachado). Las posiciones son (parrafo,
 * byte) y siempre caen al principio de un caracter.
 *
 * Formatos: el propio de SOMA ("SOMA-DOC 1", validado al cargar), Markdown y texto. DOCX y ODT estan en doc_fmt.c (escribir, en el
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

struct dc_par { char *t; uint8_t *f; uint32_t n, cap; uint8_t estilo, alin; };
struct dc_doc { struct dc_par *p; uint32_t np, cap; };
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
struct dc_pos dc_inserta(struct dc_doc *d, struct dc_pos at, const char *s, uint32_t n, uint8_t f);   /* '\n' parte el parrafo */
struct dc_pos dc_borra(struct dc_doc *d, struct dc_pos a, struct dc_pos b);   /* [a, b) */
struct dc_pos dc_parte(struct dc_doc *d, struct dc_pos at);      /* Intro */
int  dc_formato(struct dc_doc *d, struct dc_pos a, struct dc_pos b, uint8_t mask, int on);   /* 1 si cambio algo */
int  dc_tiene(const struct dc_doc *d, struct dc_pos a, struct dc_pos b, uint8_t mask);       /* todo [a,b) lo tiene (vacio: el anterior) */
uint8_t dc_formato_en(const struct dc_doc *d, struct dc_pos x);  /* el formato con el que se escribe en x (el del caracter anterior) */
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
uint32_t dc_serializa(const struct dc_doc *d, char *o, uint32_t cap);   /* "SOMA-DOC 1"; 0 si no cabe */
int  dc_carga(struct dc_doc *d, const char *s, uint32_t n);      /* d sin iniciar; 0 = bien (validado entero) */
int  dc_de_markdown(struct dc_doc *d, const char *s, uint32_t n);  /* d sin iniciar. # ## ###, - * +, 1., >, **, *, _, ~~, <u> */
uint32_t dc_a_markdown(const struct dc_doc *d, char *o, uint32_t cap);
int  dc_de_texto(struct dc_doc *d, const char *s, uint32_t n);   /* d sin iniciar: un parrafo por linea */
uint32_t dc_a_texto(const struct dc_doc *d, char *o, uint32_t cap);
const char *dc_nombre_estilo(int e);
#endif
