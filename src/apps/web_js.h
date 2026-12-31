#ifndef SOMA_WEB_JS_H
#define SOMA_WEB_JS_H
/* Motor JavaScript de SOMA (subconjunto ES2015+ sin FPU): interprete de arbol, DOM, temporizadores, promesas. */
#include <stdint.h>
#include "web_dom.h"

struct wjs;

/* Servicios que aporta el navegador al motor */
/* modo: 0 cors, 1 no-cors, 2 same-origin. cred: 0 omit, 1 same-origin, 2 include. redir: 0 follow, 1 error, 2 manual. simple: sin consulta previa */
struct wlcaja;
struct wjs_red { const char *url, *metodo, *cuerpo, *cab, *tipo; uint32_t cuerpo_n; int modo, cred, redir, simple; struct wjs *para; int cache; };      /* para: SOMA_1032: el worker que lo pide (0 = la pagina) */
struct wcfont;
struct wjs_host {
    void *ud;
    void (*log)(void *ud, int level, const char *msg);                       /* console.* / errores (0 info,1 aviso,2 error) */
    void (*dirty)(void *ud, int what);                                         /* 1 = DOM/estilo cambiado, 2 = repintar */
    void (*navigate)(void *ud, const char *url, int replace);                  /* mode: 0 navegar, 1 reemplazar, 2 pushState (solo actualizar URL), 3 replaceState, 4 recargar */
    /* sincrono; 0 = OK. *out se reserva con kmalloc (lo libera el motor con kfree) */
    int  (*fetch)(void *ud, const char *method, const char *url, const char *body, uint32_t blen, const char *req_ctype,
                  int with_cred, int *status, char **out, uint32_t *outlen, char *ctype, uint32_t ctmax);   /* SOMA_390: with_cred */
    void (*submit)(void *ud, struct wnode *form);                              /* form.submit() */
    void (*activate)(void *ud, struct wnode *n);                               /* el.click(): accion por defecto (enlaces, casillas, envio) */
    void (*focus)(void *ud, struct wnode *n);                                  /* el.focus()/blur() (NULL = quitar foco) */
    void (*load_script)(void *ud, struct wnode *script);                       /* <script src> insertado dinamicamente */
    void (*history)(void *ud, int delta);
    void (*alert)(void *ud, const char *msg);
    int  (*ventana)(void *ud, int op, uint32_t id, const char *a, uint32_t an, const char *b, char **out);   /* SOMA_984: ver host_ventana */
    int  (*oculta)(void *ud);
    int  (*dialogo)(void *ud, int que, const char *msg, const char *def, char **out);   /* SOMA_983: 0 alert, 1 confirm, 2 prompt; no vuelve hasta que contestan. 1 = Aceptar */
    const char *(*get_cookie)(void *ud, char *buf, uint32_t max);
    void (*set_cookie)(void *ud, const char *c);
    const char *(*storage)(void *ud, int local, const char *key, const char *val, int op); /* 0 get,1 set,2 remove,3 clear,4 key(i) */
    void (*layout_rect)(void *ud, struct wnode *n, int *x, int *y, int *w, int *h);          /* pagina, px */
    void (*viewport)(void *ud, int *w, int *h, int *sx, int *sy);
    void (*scroll_to)(void *ud, int x, int y);
    int  (*vista)(void *ud, int *o);                  /* SOMA_1338: visualViewport: ver jh_vista en web_medida.inc (todas las medidas de aqui van en pixeles de la pagina) */
    int  (*svg)(void *ud, struct wnode *n, int que, int64_t a, int64_t b, int64_t *r);   /* SOMA_979 */
    int  (*computed)(void *ud, struct wnode *n, const char *prop, char *out, uint32_t max); /* estilo calculado */
    const char *url;      /* URL del documento */
    const char *ua;
    /* SOMA_346_NAVEGADOR_RENDER: imagenes. img_src: el JS cambio src/srcset de una <img> (este o no en el documento: new Image()).
     * img_info: estado de su imagen (0 sin src o desconocida, 1 cargando, 2 cargada, 3 error) y tamano natural. */
    void (*img_src)(void *ud, struct wnode *img);
    void (*img_mira)(void *ud, struct wnode *img);      /* SOMA_1039: la pagina espera su load o pregunta por ella: se carga aunque no se vea */
    int  (*img_info)(void *ud, struct wnode *img, int *w, int *h);
    /* SOMA_960_FETCH: peticiones sin esperar. op 0: pide (url, metodo, cuerpo, cabeceras "n: v\r\n", tipo) y devuelve su numero (>0) o -1;
     * 1: cancela la `id`; 2: espera a que acabe (XMLHttpRequest sincrono); 9: cancela todo lo de q->para (un worker que se cierra). Lo que llega entra por wjs_red_ev. */
    /* SOMA_962_VISTA: caja: medidas de un elemento (web_layout.h); 0 = no se pinta. cuadro: que: 1 quiero un cuadro (requestAnimationFrame),
     * 2 avisame si cambia la maquetacion, 3 ya no hace falta. medios: 1 si se cumple la consulta de medios */
    int  (*caja)(void *ud, struct wnode *n, struct wlcaja *c);
    int  (*engancha)(void *ud, struct wnode *n, int eje, int v, int dir);      /* SOMA_1124: donde se para una caja con scroll-snap que va a v; dir 9: va de camino, y ahora esta en v */
    void (*cuadro)(void *ud, int que);
    int  (*medios)(void *ud, const char *q);
    struct wnode *(*bajo)(void *ud, int x, int y);                 /* SOMA_963: el elemento que hay en ese punto de la ventana */
    /* SOMA_969_EDITAR: op 0: el script ha cambiado la seleccion; 1: rectangulos de a..b; 2: el cursor en a; 3: que hay en x, y (dentro de a, si no es 0):
     * *on y out[0]. Medidas en px de la ventana, de 4 en 4 en out; devuelve cuantas */
    void (*captura)(void *ud, struct wnode *n);                       /* SOMA_970: setPointerCapture (0 = soltar) */
    int  (*copia)(void *ud, const char *t, uint32_t n);               /* al portapapeles: 1 si se puede */
    int  (*sel)(void *ud, int op, struct wnode *a, uint32_t ao, struct wnode *b, uint32_t bo, int x, int y, int *out, int max, struct wnode **on);
    int  (*red)(void *ud, int op, int id, const struct wjs_red *q);
    /* SOMA_964_ANIMACIONES: ver host_anima y host_animas en web_anim.inc */
    int  (*anima)(void *ud, struct wnode *n, int op, int id, const char *txt, const char *curva, const int64_t *v);
    /* SOMA_972_CONTROLES: fase 0: antes de el.click(); 1: despues; 2: despues, anulado; 3: ensena por que no vale el campo; 4 y 5: envia (5: con el boton envia) */
    int  (*clic)(void *ud, struct wnode *n, int fase);
    void (*animas)(void *ud, struct wnode *n, struct wb *o);
    /* SOMA_1001_TIEMPOS: ver web_js_tiempos.js. op 0 a 3, y 4: cuando se empezo a ir a esta pagina. En ms desde el arranque; 0 = no hay */
    int  (*tiempo)(void *ud, int op, uint32_t i, int64_t *v, const char **tipo, const char **url);
    /* SOMA_1010_LETRAS: ver web_js_letras.js. op 0: la fuente i en *f y su familia (0 = no hay, 1 = de una hoja que vale, 2 = de una que no, 3 = puesta por un script) */
    int  (*fuente)(void *ud, int op, int i, const char *txt, const struct wcfont **f, const char **fam);
    int  (*medio)(void *ud, int op, struct wnode *n, const int64_t *a, const char *txt, const uint8_t *d, uint32_t dn, int64_t *o, int max);   /* SOMA_1032_VIDEO: ver host_medio en web_medios.inc */
};
void wjs_hoy(int *a, int *m, int *d, int *h, int *mi);   /* SOMA_972: la fecha y la hora de aqui */
void wjs_zona_pon(int i, int manual);   /* SOMA_961: zona horaria (indice de zona.h o ZONA_MANUAL con sus minutos) */
/* un cuadro: que = 1 la pagina se ha desplazado, 2 cambio la ventana, 4 cambio la maquetacion, 8 se ha desplazado algo de dentro */
void wjs_cuadro(struct wjs *js, int que);
int  wjs_blob(struct wjs *js, const char *url, struct wb *o);             /* SOMA_1011: lo que hay detras de un blob:, como data: */
void wjs_medio_ev(struct wjs *js, struct wnode *n, int que, int64_t a, int64_t b, int64_t c, int64_t d, int64_t e, const char *txt);   /* SOMA_1032: a __medioEv de web_js_medios.js */
int  wjs_hoja(struct wjs *js, struct wnode *n, struct wb *o);             /* SOMA_1003: las reglas que un script ha puesto en un <style>; 0 = vale su texto */
int wjs_espera(struct wjs *js, uint32_t ms);                             /* SOMA_1330: 1 = hay algo puesto para dentro de ms o menos (una vez, no un reloj) */
void wjs_ocio(struct wjs *js);                                            /* SOMA_1004: recoge memoria si hay bastante que recoger */
void wjs_protege(struct wjs *js);                                         /* SOMA_980: los nodos que tienen los scripts */
void wjs_envia(struct wjs *js, struct wnode *boton);                     /* SOMA_972: el submitter del proximo submit */
void wjs_conmuta(struct wjs *js, struct wnode *d);   /* SOMA_972: abre o cierra un <details>, con su suceso toggle */
int  wjs_oye(struct wjs *js, const struct wnode *n, const char *tipo);   /* SOMA_1091_MENUS: ese nodo escucha ese evento */
int  wjs_escucha(struct wjs *js, const char *tipo);
void wjs_raton(struct wjs *js, struct wnode *rel, int botones, int detalle, int mvx, int mvy, int dx, int dy);   /* SOMA_970: para el proximo evento de raton */
int wjs_edita(struct wjs *js, int que, struct wnode *n, int key, const char *txt, int mods, char **out);   /* SOMA_969: ver js_dom_edita */
int wjs_ocupado(struct wjs *js);                                              /* SOMA_1032: esta a mitad de una tarea (un worker que espera) */
int wjs_red_ev(struct wjs *js, int id, int clase, int num, const char *a, uint32_t an, const char *b);

struct wjs *wjs_new(struct wdoc *doc, const struct wjs_host *host);
extern uint32_t js_tareas;      /* SOMA_1340: dentro de una misma tarea el reloj de las animaciones no avanza */
void wjs_medidas(struct wjs *js, uint32_t o[10], int modo);      /* SOMA_1326 */
void wjs_free(struct wjs *js);
/* Ejecuta codigo de nivel superior. 0 = OK, -1 = excepcion/error (mensaje enviado a host->log). */
int  wjs_eval(struct wjs *js, const char *src, uint32_t len, const char *name);
/* Evalua una expresion y devuelve su texto (para la consola). */
int  wjs_eval_str(struct wjs *js, const char *src, char *out, uint32_t max);
/* Temporizadores / promesas: ejecuta lo vencido; devuelve ms hasta el siguiente (-1 = ninguno). */
int  wjs_pump(struct wjs *js, uint64_t now_ms, int *ran);
int  wjs_has_timers(struct wjs *js);
/* Eventos del DOM disparados desde el navegador. Devuelve 1 si preventDefault. */
int  wjs_dispatch(struct wjs *js, struct wnode *target, const char *type, int x, int y, int key, const char *keystr, int mods);
void wjs_set_ready(struct wjs *js, const char *st);    /* SOMA_347: readyState ("interactive") + readystatechange */
void wjs_fire_load(struct wjs *js, int que);           /* que: 1 DOMContentLoaded, 2 load, 3 los dos */
int  wjs_heap_used(struct wjs *js);
int  wjs_halted(struct wjs *js);
uint32_t wjs_formas(struct wjs *js);                                      /* SOMA_1125: cuantas formas de objeto se comparten */
void wjs_gc_stats(struct wjs *js, uint32_t *collections, uint32_t *live_bytes);   /* SOMA 189: recolecciones hechas y bytes vivos */
void wjs_gc_pausas(struct wjs *js, uint32_t o[6]);   /* SOMA_1311: ms parados por el recolector: en total, la peor vez, y cuantas de menos de 5 ms, de 16, de 50 y mas */
void wjs_set_url(struct wjs *js, const char *url);                 /* location tras un cambio de URL sin recarga (hash, pushState) */
void wjs_set_script(struct wjs *js, struct wnode *n);   /* document.currentScript durante la ejecucion de un <script src> */
void wjs_escribe_fin(struct wjs *js, struct wdoc *d, struct wnode *s);      /* SOMA_1331: el script s ha acabado: lo que ha escrito con document.write queda en su sitio */
#endif
