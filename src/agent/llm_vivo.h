/* SOMA_364_CHAT_VIVO: la respuesta del modelo mientras llega (texto y razonamiento).
 *
 * Quien quiera ver una respuesta en tiempo real registra una struct llm_vivo para SU hilo con llm_vivo_pon (llm.h); las
 * llm_chat_hist de ese hilo la van rellenando: el motor local con su texto parcial y los servidores (compatibles con OpenAI,
 * Claude y Gemini) pidiendo la respuesta en streaming (SSE). El razonamiento llega aparte (reasoning_content, thinking, partes
 * "thought" de Gemini) o dentro de <think>...</think>, y se separa del texto.
 *
 * Este modulo solo decodifica (sin memoria dinamica ni nucleo): se prueba en el anfitrion (tests/test_llm_vivo_364.c). */
#ifndef SOMA_LLM_VIVO_H
#define SOMA_LLM_VIVO_H
#include <stdint.h>

struct llm_vivo {
    volatile uint32_t ver;                 /* sube con cada trozo nuevo */
    char *txt; uint32_t cap; volatile uint32_t n;      /* la respuesta hasta ahora */
    char *pen; uint32_t pcap; volatile uint32_t pn;    /* el razonamiento hasta ahora */
    volatile int vivo;                     /* 1 mientras llega algo en streaming */
};

enum { LV_OPENAI = 0, LV_CLAUDE = 1, LV_GEMINI = 2 };   /* formato de los eventos */

struct lv_res {
    char *txt; uint32_t tcap, tn;          /* salida: texto */
    char *pen; uint32_t pcap, pn;          /* salida: razonamiento */
    char *lin; uint32_t lcap;              /* trabajo: una linea de eventos */
    char err[160];                         /* un error que llego dentro del streaming */
    int  eventos;                          /* lineas data: leidas */
    char fin[24];                          /* SOMA_598_LLM_SIN_CORTES: por que paro el modelo (stop, length, max_tokens, MAX_TOKENS...) */
};

/* Decodifica una respuesta en streaming. raw: lo recibido hasta ahora (con cabeceras HTTP si `cabeceras`: entonces respeta
 * Transfer-Encoding: chunked); `final` = la respuesta esta completa (se lee tambien la ultima linea sin salto).
 * Devuelve 1 si es (o empieza como) un streaming SSE, 0 si el cuerpo es JSON normal (el servidor no hizo streaming), -1 si aun no
 * hay cuerpo. El texto queda sin el <think>...</think> (que va al razonamiento). */
/* SOMA_598: 1 si el modelo paro por el limite de salida (no porque hubiera terminado) */
int  lv_fin_por_limite(const char *fin);
/* SOMA_598: por que paro, en una respuesta JSON normal (sin streaming); fin vacio si no lo dice */
void lv_fin_json(const char *json, char *fin, uint32_t cap);
int  lv_sse(int fmt, const char *raw, uint32_t n, int cabeceras, int final, struct lv_res *r);
/* Separa <think>...</think> del principio de un texto acumulado (motor local). */
void lv_think(const char *s, uint32_t n, struct lv_res *r);
/* Cuerpo JSON de una peticion compatible con OpenAI o Claude: inserta "stream":true tras la primera llave. 0 = bien. */
int  lv_pide_stream(char *body, uint32_t *len, uint32_t cap);
#endif
