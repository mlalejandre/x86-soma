/* SOMA_365_CODER_VISUAL: comprobacion visual por IA del FUNCIONAMIENTO de un programa del Coder (opcional, con un modelo con vision).
 *
 *   1. Se abre el programa y se captura su ventana.
 *   2. El modelo, como probador, mira la captura y escribe una prueba corta: donde hacer clic y que teclear, y que deberia verse.
 *   3. SOMA la hace de verdad sobre la ventana (clics simulados y teclas), captura otra vez y cierra el programa.
 *   4. El modelo compara las dos capturas con lo que se pedia: FUNCIONA o FALLA con los problemas.
 *   5. Si falla, el programador corrige con esos problemas y se vuelve a probar (hasta CV_RONDAS).
 *
 * Este modulo solo prepara los textos y entiende las respuestas (sin nucleo): tests/test_coder_visual_365.c. */
#ifndef SOMA_CODER_VISUAL_H
#define SOMA_CODER_VISUAL_H
#include <stdint.h>

#define CV_RONDAS 3
#define CV_PASOS  6
enum { CV_CLIC = 1, CV_TECLAS = 2, CV_ESPERA = 3 };
struct cv_paso { int tipo; int x, y; char teclas[48]; int nteclas; };

extern const char CV_SYS_PROBADOR[];
extern const char CV_SYS_JUEZ[];

/* el texto para el probador (encargo + tamano de la ventana) */
void cv_prompt_plan(char *o, uint32_t cap, const char *mision, int w, int h);
/* entiende el plan: CLIC x y / TECLA texto / ESPERA ms / VERSE ... (tolerante). Devuelve los pasos (0..CV_PASOS); `verse`: lo esperado */
int  cv_plan(const char *r, int w, int h, struct cv_paso *p, int max, char *verse, uint32_t vcap);
/* el texto para el juez (encargo, pasos hechos y lo esperado) */
void cv_prompt_juicio(char *o, uint32_t cap, const char *mision, const struct cv_paso *p, int n, const char *verse);
/* 1 = FUNCIONA, 0 = FALLA (problemas en `prob`), -1 = no se entiende */
int  cv_veredicto(const char *r, char *prob, uint32_t cap);
/* el encargo de correccion para el programador */
void cv_mision_arreglo(char *o, uint32_t cap, const char *mision, const char *prob, const struct cv_paso *p, int n);
#endif
