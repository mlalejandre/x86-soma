#ifndef SOMA_WEB_NET_H
#define SOMA_WEB_NET_H
#include "web_nombre.h"   /* SOMA_1324 */
#include "web_util.h"

/* SOMA 188B: 8192 (era 1024): el script principal de Google tiene una URL de casi 4000 caracteres y se truncaba (404).
 * El servicio aislado netsvc (ring 3, pila pequena, URL limitada a 4096 por su ABI) conserva 1024. */
#ifdef SOMA_NETSVC
#define WN_URL_MAX 1024
#else
#define WN_URL_MAX 8192
#endif
struct wn_url { char scheme[12]; char host[128]; int port; char path[WN_URL_MAX]; char frag[128]; int has_host; };

struct wn_vivo {                                           /* SOMA_960_FETCH */
    void *ud;
    void (*cab)(void *ud, int status, const char *hdrs, uint32_t n, const char *url);   /* una vez, antes del cuerpo; n = bloque de cabeceras */
    void (*datos)(void *ud, const char *d, uint32_t n);
};
struct wn_ws {                                              /* SOMA_982_WEBSOCKET (web_ws.inc): wn_ws_corre no vuelve hasta que se cierra. Solo en el proceso del navegador */
    const char *url, *origen, *protos; void *ud; const volatile int *cierra;   /* cierra: 1 = dejar de conectar; 2 = colgar */
    void (*abre)(void *ud, const char *proto); void (*mensaje)(void *ud, int binario, const char *d, uint32_t n);
    int (*saca)(void *ud, char **d, uint32_t *n);                         /* lo siguiente que mandar: 1 texto, 2 binario, 8 cierre (kmalloc; lo libera quien llama); 0 = nada */
    int codigo, limpio; char razon[128];
};
int wn_ws_corre(struct wn_ws *w);
struct wn_fresca { int32_t secs, mientras; int visto, no, varia; char etag[128], modif[40]; };   /* SOMA_1105: segundos que vale; cuantos mas se puede usar mientras se pregunta; no: no se guarda; varia: depende de quien pide */
void wn_cache_lee(const char *hdrs, uint32_t len, int status, struct wn_fresca *f);
struct wn_req {
    const char *url; const char *method;                  /* method NULL = GET */
    const char *body; uint32_t body_len; const char *ctype;
    const char *referer; const char *accept;
    uint32_t timeout_ms; uint32_t max_body; int no_redirect; int want_binary;
    int sigue;                  /* SOMA_1117_FOTOS: mientras lleguen datos no se corta: timeout_ms cuenta desde lo ultimo recibido (y nunca mas de WN_SIGUE_MAX en total) */
    const volatile int *cancel; /* SOMA_151_ASYNC_IMAGES: NULL si no es cancelable */
    int via_gateway;                                      /* SOMA_PARCHE_028_UI: pedir tambien http:// a traves de la pasarela (conversion de imagenes) */
    /* SOMA_195 (cliente del LLM): cabeceras propias ("Nombre: valor\r\n...", p. ej. la clave de una API) y https SIEMPRE con el TLS propio
     * y certificado verificado, tambien en QEMU. Las cabeceras propias nunca se envian a la pasarela del anfitrion. */
    const char *extra_headers; int direct;
    int stream;                                           /* SOMA_364_CHAT_VIVO: respuesta en streaming (SSE): sin compresion. SOMA_598: y el
                                                           * plazo cuenta desde lo ultimo recibido (inactividad), no desde el principio */
    /* SOMA_390_NAVEGADOR_ORIGEN (web_cors.h): sin cookies (fetch/XHR a otro origen sin credenciales) y cabecera Origin.
     * top_level = navegacion de la pagina (barra, enlace, formulario). Lo que no es navegacion y lleva como Referer una pagina de
     * Internet no puede ir a la red local (do_hop lo rechaza con -15). */
    int no_cookies; const char *origin; int top_level;
    /* SOMA_960_FETCH: lo que pide el JavaScript de una pagina. cab_pagina: sus cabeceras ("nombre: valor\r\n"...; no viajan por la
     * pasarela). vivo: avisa de las cabeceras y del cuerpo segun llegan. aborta: lo pone a 1 quien cancela. origen_doc: el origen de la
     * pagina; en cada salto (tambien tras redirigir) decide la cabecera Origin y, con galletas_propias, si van cookies. */
    const char *cab_pagina; const struct wn_vivo *vivo; const volatile int *aborta; const char *origen_doc; int galletas_propias, quiere_cab;
    const char *sec_modo, *sec_dest;
    /* SOMA_1030_PRECARGA: ojea recibe el texto de una pagina (200, text/html) segun llega, ya descomprimido y siempre desde el principio; al final no se
     * avisa: el cuerpo entero es la respuesta */
    void (*ojea)(void *ud, const char *t, uint32_t n, const char *url); void *ojea_ud;
    struct wn_fresca *fres;                               /* SOMA_1105_CACHE: si no es 0, aqui queda cuanto vale la respuesta y con que preguntar por ella */
    const char *si_etag, *si_modif;                       /* SOMA_1105: "dame esto solo si ha cambiado": 304 y sin cuerpo si no */
    int cache; const char *quien_mas;                     /* SOMA_1111_FETCH_CACHE: 1 no-store, 2 reload, 3 no-cache, 4 force-cache, 5 only-if-cached; quien_mas: otra cosa de la que depende la respuesta */
    int sin_fechas;                                       /* SOMA_587_HORA_RED: no comprobar las fechas de los certificados (para poner la hora) */
};
/* SOMA_364_CHAT_VIVO: si no es 0, se llama mientras llega una respuesta con lo recibido hasta ahora (cabeceras + cuerpo en bruto):
 * fase 0 justo ANTES de anadir bytes (el bufer puede moverse) y fase 1 despues, con el bufer y su longitud. */
extern void (*wn_prog_hook)(const char *raw, uint32_t len, int fase);
struct wn_resp {
    int status; char *body; uint32_t len;
    char ctype[96]; char charset[24]; char final_url[WN_URL_MAX]; int redirects; int via_gateway;
    char err[96];
    int32_t cache_s;   /* SOMA_353_CACHE_HTTP: segundos que la respuesta sigue fresca y se puede guardar (0 = no se guarda) */
    char acao[200]; int acac;   /* SOMA_390: Access-Control-Allow-Origin y Access-Control-Allow-Credentials: true de la respuesta final */
    int ip_private;             /* SOMA_390: la respuesta final llego de la red local (direccion privada o nombre local) */
    int64_t fecha;              /* SOMA_587_HORA_RED: la cabecera Date de la respuesta final (segundos UTC; 0 = no la traia) */
    char *cab; uint32_t cab_n;  /* SOMA_960: el bloque de cabeceras de la respuesta final, si se pidio (quiere_cab); lo libera wn_free */
    uint64_t t_cab; int h2;     /* SOMA_1001: cuando llegaron las cabeceras (web_now_ms) y si fue por HTTP/2 */
    int adjunto; char adj_nom[160];   /* SOMA_1012: Content-Disposition: attachment, y con que nombre */
    int corte;                  /* SOMA_598_LLM_SIN_CORTES: WN_CORTE_* si la respuesta llego incompleta (0 = entera) */
};
#define WN_SIGUE_MAX 600000u
enum { WN_CORTE_TIEMPO = 1, WN_CORTE_TAMANO = 2, WN_CORTE_RED = 3 };
int64_t wn_http_fecha(const char *v, uint32_t n);                            /* SOMA_587: "Sun, 06 Nov 1994 08:49:37 GMT" -> segundos UTC */

int  wn_url_parse(const char *url, struct wn_url *u);                        /* 0 = OK */
int  wn_url_resolve(const char *base, const char *ref, char *out, uint32_t max);
void wn_url_origin(const char *url, char *out, uint32_t max);                /* esquema://host[:puerto] */
void wn_url_encode(const char *s, char *out, uint32_t max);
void wn_http_lock_init(void); /* SOMA 151: registrar mutex antes de iniciar IO */
int  wn_fetch(const struct wn_req *rq, struct wn_resp *rs);                  /* 0 = respuesta recibida (mira rs->status) */
/* SOMA_353_CACHE_HTTP: segundos que una respuesta GET puede servirse de la cache sin preguntar (max-age menos Age), mirando su
 * bloque de cabeceras; 0 si no se debe guardar: no es 200, no-store o no-cache, Set-Cookie, Vary distinto de Accept-Encoding,
 * o sin max-age. */
int32_t wn_cache_secs(const char *hdrs, uint32_t len, int status);
/* PARCHE 142: lo mismo pero en el servicio aislado netsvc (x86_64; src/apps/web_net_sbx.c). Lo usa el kernel. */
int  wn_fetch_isolated(const struct wn_req *rq, struct wn_resp *rs);
/* SOMA_364_CHAT_VIVO: igual, en streaming: cb(raw, n, a) con lo recibido hasta ahora (cabeceras + cuerpo en bruto) cada ~30 ms */
int  wn_fetch_isolated_vivo(const struct wn_req *rq, struct wn_resp *rs, void (*cb)(const char *raw, uint32_t n, void *a), void *a);
void wn_free_isolated(struct wn_resp *rs);
/* SOMA_327_RED_FUERA (solo x86_64): GET (body = 0) o POST JSON por netsvc, con el contrato de http_get / http_post_json */
struct http_response;
int  wn_http_simple(const char *url, const char *body, char *buf, uint32_t cap, struct http_response *r, uint32_t ms, const volatile int *cancel);
void wn_free(struct wn_resp *rs);

/* cookies */
void wn_cookie_store(const char *url, const char *setcookie);
void wn_cookie_store_js(const char *url, const char *setcookie);   /* SOMA_961: document.cookie = ... (no puede tocar las HttpOnly) */
int  wn_cookie_header(const char *url, char *out, uint32_t max, int for_js);   /* longitud */
/* SOMA_961_GALLETAS (web_galletas.inc): de donde sale la peticion: el mismo sitio, un recurso pedido desde otro sitio, o alguien que
 * llega a la pagina desde otro sitio (un enlace, o un formulario enviado) */
enum { WN_GAL_PROPIA = 0, WN_GAL_AJENA, WN_GAL_LLEGA, WN_GAL_LLEGA_POST };
#define WN_GAL_CAB 16384                                       /* lo mas que se manda en una cabecera Cookie */
int  wn_cookie_header_ctx(const char *url, char *out, uint32_t max, int ctx);
int  wn_mismo_sitio(const char *host_a, const char *host_b);
void wn_cookie_clear(void);
uint32_t wn_cookie_gen(void);                                  /* SOMA_203 */
uint32_t wn_cookie_export(void *out, uint32_t max);            /* bytes escritos (0 = no cabe); out = 0: cuanto ocupa */
int  wn_cookie_import(const void *in, uint32_t len);
/* SOMA_PARCHE_028_UI: lo que sabe hacer la pasarela del anfitrion (cabecera X-Soma-Gateway). 0 = desconocida o antigua.
 * Las URL "soma-gw:/ruta" son ordenes directas a la pasarela (p. ej. POST soma-gw:/svg para rasterizar un <svg> en linea). */
#define WN_GW_PRESENT 1
#define WN_GW_IMAGES  2     /* convierte WebP/AVIF/ICO a PNG/JPEG */
#define WN_GW_SVG     4     /* rasteriza SVG */
int  wn_gateway_caps(void);
int  wn_https_unverified(void);                                              /* SOMA_176A: https directo (TLS propio) sin verificar certificados */
const char *wn_tls_last_error(void);
int wn_https_directo(void);   /* SOMA_316_RED_AISLADA: 1 si la red es real (https con TLS propio; en QEMU va por la pasarela) */
/* SOMA_343_DESCARGAS: conexiones keep-alive guardadas (web_net.c) */
void wn_keepalive_prune(void);
/* SOMA_1104_TIEMPOS: en que se va la carga de la pagina que se ve (navegador diagnostico): se pone a cero con cada pagina nueva. ocio: lo que el proceso ha estado sin nada que hacer */
struct wn_medida { uint64_t t0; uint32_t ocio, pet, reusadas, octetos, pin_n, pin_ms, tro_n, tro_ms;      /* pin, tro: SOMA_1113: veces y ms pintando, la ventana entera y solo un trozo */ struct { uint32_t n, suma, max; } dns, tcp, tls; };
extern struct wn_medida wn_medida;
uint32_t wn_medida_texto(char *o, uint32_t cap);
void wn_preconecta(const char *url, int solo_dns);     /* SOMA_1104: abre ya la conexion con el servidor de url (o solo pregunta su nombre) */
/* SOMA_1001_TIEMPOS: lo que se ha pedido, para performance.getEntries(). wn_dueno: para quien (la pagina a la que se da el turno); cada descarga recuerda el suyo */
struct wn_apunte { const void *dueno; char *url; uint64_t t0, tc, t1; uint32_t n; int estado; uint8_t h2; char tipo[24]; };
extern const void *wn_dueno;
extern uint32_t wn_apuntes;                                                    /* cuantos se han hecho desde el principio */
const struct wn_apunte *wn_apunte_de(const void *dueno, uint64_t desde, uint32_t *i);      /* el i o el siguiente suyo; 0 = no hay mas */
int wn_h2_de(const char *url);                                                 /* SOMA_1000: con ese servidor se habla HTTP/2 (proceso del navegador) */
void wn_keepalive_stats(uint32_t *reused, uint32_t *nuevas);
#endif
