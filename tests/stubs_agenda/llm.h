/* SOMA_366_AGENDA_IA: sin modelo de lenguaje en las pruebas del anfitrion (Contactos y Calendario usan sus reglas) */
#ifndef STUB_LLM_H
#define STUB_LLM_H
#include <stdint.h>
struct llm_img;
static inline int llm_chat_ex(const char *s, const char *p, const struct llm_img *i, int n, int mt, char *o, uint32_t om, uint32_t t)
{ (void)s; (void)p; (void)i; (void)n; (void)mt; (void)t; if (om) o[0] = 0; return 0; }
static inline void llm_trace_tag(const char *t) { (void)t; }
#endif
