/* SOMA_368_DOCUMENTOS: formatos del procesador de textos: DOCX (Word), ODT (LibreOffice/OpenDocument), Markdown, texto y el propio
 * de SOMA (".sdoc", "SOMA-DOC 4"). Leer DOCX/ODT se hace SOLO en el servicio aislado mimesvc (ring 3): alli se construye el
 * documento con dc_lee_archivo() y vuelve en el formato propio, que el nucleo valida con dc_carga(). Escribir se hace en el nucleo.
 * Usa el ZIP y el lector de XML de la hoja de calculo (hoja_fmt.h). */
#ifndef DOC_FMT_H
#define DOC_FMT_H
#include <stdint.h>
#include "doc_core.h"

enum { DCF_DESCONOCIDO = 0, DCF_DOCX, DCF_ODT, DCF_MD, DCF_TXT, DCF_SOMA, DCF_HTML, DCF_TEX };   /* SOMA_458_CONVIERTE: HTML y LaTeX (los del maquetador) */
#define DC_MAX_ENTRADA (48u << 20)

int      dc_formato_de(const uint8_t *d, uint32_t n, const char *nombre);   /* por el contenido y, si no, por la extension */
int      dc_formato_nombre(const char *nombre);                             /* solo por la extension */
/* d queda creado aunque falle; 0 = bien. err: por que no */
int      dc_lee_archivo(struct dc_doc *d, const uint8_t *s, uint32_t n, int tipo, char *err, uint32_t cap);
uint8_t *dc_escribe_docx(const struct dc_doc *d, const char *titulo, uint32_t *n);   /* hj_alloc; 0 si no hay memoria */
uint8_t *dc_escribe_odt(const struct dc_doc *d, const char *titulo, uint32_t *n);
/* SOMA_458_CONVIERTE: para el maquetador. HTML con las imagenes dentro (data:); LaTeX con las imagenes aparte, "base-imgN.png"
 * (N = su numero + 1; las escribe quien guarda, junto al .tex) */
uint8_t *dc_escribe_html(const struct dc_doc *d, const char *titulo, uint32_t *n);
uint8_t *dc_escribe_latex(const struct dc_doc *d, const char *titulo, const char *base, uint32_t *n);
#endif
