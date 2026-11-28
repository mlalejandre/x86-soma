/* SOMA_368_DOCUMENTOS: la IA dentro del procesador de textos: una orden sobre el texto (corregir, resumir, mejorar, traducir,
 * continuar o lo que pida la persona) al modelo de lenguaje, en un hilo propio (la ventana nunca espera). La respuesta viene en
 * Markdown y la ventana la inserta o la pone en lugar de la seleccion; si es una contestacion (no un texto), solo se ensena. */
#ifndef DOC_IA_H
#define DOC_IA_H
#include <stdint.h>
enum { DIA_NADA, DIA_PENSANDO, DIA_LISTA, DIA_ERROR };
int  doc_ia_pide(const char *orden, const char *texto, int es_seleccion, const char *contexto);   /* 0 = en marcha; -1 ocupada */
int  doc_ia_estado(void);
const char *doc_ia_texto(void);        /* el texto en Markdown (o la contestacion, o el error) */
int  doc_ia_es_respuesta(void);        /* 1 = contestacion a una pregunta (no es texto para el documento) */
void doc_ia_olvida(void);
uint32_t doc_ia_version(void);
/* limpia la respuesta del modelo en el sitio: vallas ```, "RESPUESTA:", frases de cortesia al principio. Publica para las pruebas */
char *doc_ia_limpia(char *r, int *es_respuesta);
#endif
