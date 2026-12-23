/* SOMA_368_DOCUMENTOS: el procesador de textos dentro del sistema: documentos abiertos, abrir y guardar, deshacer y la orden
 * `textos`. Abrir un DOCX/ODT de fuera: en x86_64 se lee en el servicio aislado mimesvc (ring 3), que devuelve el documento en el
 * formato propio de SOMA; el nucleo lo vuelve a leer (dc_carga, que lo valida todo). Guardar (DOCX, ODT, PDF, Markdown, texto o
 * .sdoc) se hace aqui. Los documentos nuevos van a /usuario/Documentos. */
#ifndef DOC_H
#define DOC_H
#include <stdint.h>
#include "doc_core.h"

#define DOC_ABIERTOS 8

const char *doc_carpeta(void);                                  /* "/usuario/Documentos/" (sin unidad: "/tmp/") */
int   doc_bautiza(int i);                                       /* SOMA_483_HZ_DATOS: el nombre de un documento nuevo, de su primera linea */
int   doc_nuevo(const char *nombre);                            /* indice o -1; ruta <doc_carpeta()><nombre>.docx */
int   doc_abre(const char *ruta, char *msg, uint32_t cap);      /* indice (si ya estaba abierto, ese) o <0 */
/* SOMA_458_CONVIERTE: LaTeX o HTML (por la extension de ruta) -> un documento editable nuevo "<nombre>.docx", sin guardar (las imagenes
 * de al lado, leidas de la carpeta de ruta). Indice o <0 y msg. doc_abre() de un .tex/.html hace esto. */
int   doc_convierte(const uint8_t *src, uint32_t n, const char *ruta, char *msg, uint32_t cap);
int   doc_guarda(int i, const char *ruta, char *msg, uint32_t cap);   /* ruta 0 = la suya; el formato sale de la extension (.pdf exporta) */
int   doc_cierra(int i);
struct dc_doc *doc_doc(int i);
const char *doc_ruta(int i);
const char *doc_titulo(int i);                                  /* el nombre del archivo sin carpeta */
int   doc_cambiado(int i);
void  doc_toca(int i);                                          /* se ha modificado */
int   doc_actual(void);
void  doc_pon_actual(int i);
uint32_t doc_version(void);
int   doc_ruta_valida(const char *ruta, int escribir);
uint8_t *doc_lee_imagen(const char *ruta, uint32_t *n, char *msg, uint32_t cap);   /* SOMA_445_IMAGENES: kmalloc; 0 y msg si no */
/* deshacer: doc_paso guarda el estado ANTES de un cambio (tipo: 0 suelto; >0 los seguidos del mismo tipo se juntan, p. ej. escribir) */
void doc_fecha(char *o);                                          /* SOMA_1060_CAMBIOS: la de ahora (UTC), "2026-12-23T17:05:00Z" (24 bytes) */
int  doc_compara(int i, const char *ruta, char *msg, uint32_t cap);   /* SOMA_1061_COMPARA: los cambios que llevan de ese documento al archivo, marcados; cuantos o < 0 */
void doc_marca(int i, int on);                                    /* marcar o no lo que se edita (control de cambios) */
void  doc_paso(int i, int tipo);
int   doc_deshace(int i);                                       /* 1 = hecho */
int   doc_rehace(int i);
int   doc_puede(int i, int rehacer);
/* el documento entero como Markdown o texto (kmalloc; 0 sin memoria) */
char *doc_markdown(int i, uint32_t *n);
/* PDF: lo pinta la ventana (doc_gui.c) */
uint8_t *doc_gui_pdf(const struct dc_doc *d, const char *titulo, uint32_t *n, int *paginas);
int   doc_cmd(const char *args, char *out, uint32_t max);       /* la orden `textos` */
#endif
