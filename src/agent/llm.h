#ifndef MYOS_LLM_H
#define MYOS_LLM_H

#include <stdint.h>

extern char llm_last_reply[4096];
extern int  llm_test_passed;

/* Comprueba /health en llama-server. 1 = 200 OK. */
int  llm_health(void);

/*
 * Envia prompt al LLM (POST /v1/chat/completions) y extrae el texto
 * de la respuesta en reply_out. Devuelve 1 si OK, 0 en fallo.
 */
int  llm_chat(const char *prompt, char *reply_out, uint32_t reply_max, uint32_t timeout_ms);
int  llm_diagnose(const char *user_question, char *reply_out, uint32_t reply_max, uint32_t timeout_ms);

/* Envia prompt con grammar forzado para respuesta JSON estricta */
int  llm_chat_json(const char *prompt, char *reply_out, uint32_t reply_max, uint32_t timeout_ms);

/* Extrae un campo clave de un objeto JSON bare-metal */
struct http_response;
int  llm_http_local(const uint8_t ip[4], uint16_t port, const char *path, const char *body, char *resp_buf, uint32_t cap,
                    struct http_response *r, uint32_t ms, const volatile int *cancel);   /* SOMA_327_RED_FUERA: servidor local sin clave */
int  llm_json_get(const char *json, const char *key, char *out, uint32_t max);

/* SOMA_195: configuracion del modelo de lenguaje (llm_proto.h): proveedor, servidor, modelo y clave. Se guarda en /etc/llm.conf. */
struct llm_conf;
const struct llm_conf *llm_conf_get(void);
int  llm_conf_save(const struct llm_conf *c);                 /* 0 = guardado */
void llm_conf_recarga(void);                                  /* SOMA_395_LLAVERO: volver a leer /etc/llm.conf (tras desbloquear) */
int  llm_list_models(char *out, uint32_t max);                /* modelos del proveedor activo, uno por linea; devuelve cuantos o -1 */
/* SOMA_196: lanzador del servidor local (tools/soma_lanzador.py en el equipo que aloja llama.cpp) */
int  llm_launcher_models(char *out, uint32_t max);            /* modelos que puede arrancar, uno por linea; cuantos o -1 */
int  llm_launcher_status(char *model, uint32_t mmax);         /* 1 listo, 2 cargando, 0 parado, -1 error, -2 sin lanzador */
int  llm_launcher_start(const char *model, uint32_t max_wait_ms, void (*progress)(uint32_t secs));   /* 1 = arrancado y listo */
int  llm_launcher_emb_status(void);                          /* SOMA_278_EMBEDDINGS: 1 listo, 2 cargando, 0 parado, -1 error, -2 sin lanzador */
int  llm_launcher_emb_start(uint32_t max_wait_ms, void (*progress)(uint32_t secs));   /* arranca el servidor de embeddings (bge-m3, CPU); 1 = listo */
int  llm_launcher_emb_stop(void);                            /* 0 = parado */
int  llm_launcher_stop(void);                                 /* 0 = parado */
int  llm_launcher_cert(char *pem, uint32_t pmax, char *huella, uint32_t hmax, int *puerto);   /* SOMA_573_IA_CIFRADA: 0 = bien */
extern char llm_last_error[200];                              /* motivo del ultimo fallo, en claro */

/* SOMA_248_DOC: chat con indicaciones de sistema propias e imagenes (struct llm_img de llm_proto.h). 1 = respuesta, 0 = fallo,
 * -2 = el modelo no admite imagenes (se recuerda para ese modelo: llm_vision_unsupported). */
struct llm_img;
/* SOMA_565_IA_SIN_RAZONAR: llm_chat_ex que solo vale con respuesta tras quitar el razonamiento (reintenta una vez con mas espacio) */
int  llm_chat_texto(const char *system, const char *prompt, int max_tokens, char *reply_out, uint32_t reply_max, uint32_t timeout_ms);
extern const char *const LLM_SOLO_RAZONAMIENTO;
int  llm_chat_ex(const char *system, const char *prompt, const struct llm_img *img, int nimg, int max_tokens,
                 char *reply_out, uint32_t reply_max, uint32_t timeout_ms);
int  llm_vision_unsupported(void);
/* SOMA_285_CHAT: conversacion de varios turnos (struct llm_msg de llm_proto.h); cancel != NULL corta la espera si pasa a 1. */
struct llm_msg;
int  llm_chat_hist(const char *system, const struct llm_msg *msgs, int nmsg, const struct llm_img *img, int nimg, int max_tokens,
                   char *reply_out, uint32_t reply_max, uint32_t timeout_ms, const volatile int *cancel);
/* SOMA_364_CHAT_VIVO: las llm_chat_hist del hilo que llama van rellenando v con la respuesta y el razonamiento mientras llegan
 * (0 = dejar de hacerlo). Al acabar, el texto de la respuesta queda sin <think>...</think>; el razonamiento, en v->pen. */
struct llm_vivo;
void llm_vivo_pon(struct llm_vivo *v);
/* SOMA_251_RUTAS: quien hace la proxima llamada (para /agent/traza.txt: tiempo, tamanos y tokens de cada llamada) */
void llm_trace_tag(const char *tag);

/* Suite de verificacion HTTP + LLM. */
void net_run_llm_test(void);

/* SOMA_260_LLM_TAM: tamanos del dialogo con el modelo (/etc/llm_limites.conf, orden llm-limites). src/agent/llm_limites.inc */
#define LLM_TAM_CONTEXTO_MIN 4096u
#define LLM_TAM_CONTEXTO_MAX 4000000u
#define LLM_TAM_SALIDA_MAX 65536u
struct llm_tam {
    uint32_t contexto, salida, salida_fijada;          /* lo que elige el usuario (contexto 0 = como antes) */
    uint32_t prompt, historial, herramienta, paso;     /* agente: prompt, historial de pasos, salida de una orden, lo que ve de ella */
    uint32_t directa, texto, http, peticion;           /* respuesta directa (prompt), texto de una respuesta, cuerpo HTTP, peticion */
};
const struct llm_tam *llm_tam(void);
void llm_tam_calcula(struct llm_tam *t);
int  llm_tam_fija(uint32_t contexto, uint32_t salida);  /* 0 = guardado */
/* SOMA_537_SEPPIA_1M: contexto que anuncia el servidor (o el conocido del modelo; 0 = no se sabe), y aplicarlo si el usuario no
 * fijo los tamanos a mano (llm-limites auto vuelve a eso) */
uint32_t llm_tam_contexto_de(const char *modelos_json, const char *modelo);
uint32_t llm_tam_salida_de(const char *modelo);          /* salida recomendada del modelo (Seppia: 16384; 0 = no se sabe) */
void llm_tam_auto(uint32_t contexto, uint32_t salida);
int  llm_tam_es_auto(void);
void llm_tam_recarga(void);
uint32_t llm_tam_limite(void);
uint32_t llm_cortes_texto(char *out, uint32_t cap);    /* SOMA_598: informe de la orden llm-cortes */                          /* SOMA_598: max_tokens que se manda (0 = sin limite: el del modelo) */                             /* vuelve a leer /etc/llm_limites.conf */
extern int llm_recortada;                               /* la ultima respuesta no cabia y se recorto (con aviso al final) */
/* SOMA_410_IA_EQUIPO: por que no se llega al servidor de la red local (texto para el usuario en out; devuelve un LLM_D_*), y la
 * configuracion que deja ejecutar.py en IA.TXT del pendrive (1 = importada y borrada de alli; 0 = nada que hacer o el llavero aun
 * cerrado: se reintenta al abrirlo; -1 = error, motivo en llm_last_error) */
int  llm_diagnostico(char *out, uint32_t max);
int  llm_semilla_usb(void);

#endif
