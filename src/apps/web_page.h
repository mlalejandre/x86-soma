#ifndef SOMA_WEB_PAGE_H
#define SOMA_WEB_PAGE_H
/* Pagina web viva: descarga, analisis HTML/CSS, scripts, maquetacion, imagenes, formularios, navegacion e interaccion.
 * Todo lo bloqueante (red, scripts, maquetacion) se ejecuta en el hilo trabajador; el hilo de la GUI solo llama a wp_paint / wp_hit_info. */
#include "web_layout.h"
#include "web_js.h"
#include "web_net.h"

#define WP_HIST 32
enum { WP_IDLE = 0, WP_FETCH, WP_RES, WP_SCRIPT, WP_IMAGES };
enum { WPN_NORMAL = 0, WPN_REPLACE = 1, WPN_RELOAD = 2, WPN_NOHIST = 4, WPN_NOSORRY = 8 };
enum { WPS_OK = 0, WPS_BUSY, WPS_ERR };
enum { WPK_NONE = 0, WPK_TEXT, WPK_LINK };      /* cursor sugerido */
/* SOMA_819_CAMPOS: teclas que la interfaz manda a un campo de texto (fuera del rango de los caracteres): cortar lo seleccionado y
 * pegar (el texto va en utf8) */
enum { WPK_CORTAR = 0x112, WPK_PEGAR = 0x113 };

struct wp_hist { char url[2048]; int scroll_y; char title[64]; };   /* SOMA 188B: 2048 (era 512): las busquedas de Google pasan de 512 */
struct wp_img { char *url; int w, h; uint32_t *px; int state; int has_alpha; int tries; uint32_t hash; int pw, ph; uint32_t serial; /* SOMA_152 */ int frames, cur; uint16_t *delay; uint32_t total_ms; /* SOMA_180: animacion (px tiene `frames` fotogramas de pw*ph) */ int size_dep; /* SOMA_152B */
                int dist, dw, dh; int bw, bh; uint8_t ratio_only, is_svg, redraws, painted, encaja;      /* encaja: SOMA_1342: lo que se pinta no es la caja entera (relleno, object-fit) */
                uint8_t aplazada;
                int fw, fh; uint8_t sin_fijo;
                uint8_t *crudo; uint32_t crudo_n; int pide_w; uint8_t sacando, ya; /* SOMA_1325_FOTOS (web_fotos.inc) */
                uint32_t retry_at; uint8_t js_want; };   /* SOMA_346: js_want = la pidio el JS (new Image()): se carga aunque no se dibuje */   /* SOMA_345_NAVEGADOR_REAL: tras un fallo de red no se repite antes de este instante (ms, 32 bits bajos) */   /* SOMA_342_NAVEGADOR_AGIL: el mayor ancho/alto fijo con que se muestra (CSS o atributos;
                                                    * 0 = no se sabe); sin_fijo = en algun sitio se muestra a su tamano natural */   /* SOMA_341_NAVEGADOR_MEMORIA: no cupo lejos de la vista: se carga al acercarse (no antes de maquetar) */   /* SOMA_188: painted = pedida al pintar (fondo CSS a la vista) */             /* SOMA_PARCHE_028_UI: distancia a la zona visible y tamano mostrado (0 = desconocido) */
struct wp_store;
struct wp_svg;

enum { WPQ_NUEVA = 1, WPQ_FOCO = 2, WPQ_CERRAR = 4 };
struct wpmsj;
struct wdlg { int on, que, si, foco, len, cur, todo; char *msg, txt[2048]; };   /* SOMA_983_DIALOGOS (web_dialogo.inc) */
struct mtrae; struct wn_resp;
/* SOMA_1032_VIDEO: como tiene que estar el reproductor de SOMA (web_medios.inc). tipo: 0 parado, 1 una direccion, 2 un flujo; w = 0: no se ve */
struct wp_medio_st { uint32_t gen, salto; int tipo, pausa, vol, salto_ms, gesto, mandos, ajuste, dur_ms, x, y, w, h; uint32_t elem; const char *url; };      /* elem: SOMA_1118: cambia con el elemento, no con cada salto */
struct wpage {
    struct wdlg dlg;
    /* SOMA_984_PESTANAS (web_ventanas.inc): numero de pestana, quien la abrio, lo que pide a la interfaz (WPQ_), mensajes de otras, cuando le toca */
    uint32_t id, abridor, msj_n, tit_h; uint8_t fondo; /* SOMA_1332: se ha abierto por detras y aun no se ha visto: sus scripts esperan */ int oculta, quiere, red_viva; char *nombre, abre_origen[164];      /* SOMA_1039: nombre: window.name, sin limite: los reproductores y los anuncios lo usan para pasar su configuracion a un marco (con 63 letras se quedaba a medias) */
    struct wpmsj *msj; uint64_t t_visto, late_en;
    struct wdoc *doc; struct wcss *css; struct wlay *lay; struct wjs *js;
    char url[WN_URL_MAX]; char title[160];
    char status[112]; int status_kind; int phase; int progress;
    int vw, vh, sx, sy;
    uint8_t entera; uint32_t recolocadas;      /* SOMA_1036: lo que ha llegado (una fuente) obliga a recolocarlo todo; las veces que ha bastado con recolocar un trozo */
    uint8_t recoloca; uint32_t repintadas;      /* SOMA_1034: ha llegado algo (una fuente, lo que mide un video) que obliga a recolocar; las veces que ha bastado con pintar */
    uint32_t forced_ms; int need_style, forced, hover_rules, styles_pending;
    uint64_t last_layout_ms, load_t0, caret_t, last_img_layout;
    struct wp_hist hist[WP_HIST]; int hn, hpos;
    struct wp_img *imgs; int nimg, capimg; uint32_t img_bytes, crudas_b; int img_pending, crudas; int falta_i;   /* SOMA_995: signos sin letra ya mirados */
    struct wnode *focus, *hover; const char *focus_orig;
    char nav_url[WN_URL_MAX]; int nav_mode, nav_pending, nav_delta; char *nav_post; uint32_t nav_plen; char nav_ctype[64];
    char alert_msg[200]; int alert_pending;
    struct wnode *destino, *activo, *rango; int rango_v, col, fecha_dig;   /* SOMA_972: :target, :active, el deslizador que se arrastra (y si ha cambiado) y la columna al subir y bajar */
    struct wnode *dd_sel;                         /* <select> con la lista desplegada */
    volatile int stop; int dead; int scripts_run; int in_script;
    struct wp_store *ss;                          /* sessionStorage */
    int caret_on;
    char last_form_url[WN_URL_MAX];
    struct wjs_host host; uint64_t nav_at;
    int resized; uint32_t layout_dur; int refresh_rel;
    uint32_t doc_n;                               /* SOMA_1334_PINZA: sube con cada documento nuevo de la pagina */
    /* SOMA_1337_ANCLA: lo que habia bajo los dedos al empezar una pinza: un elemento y en que parte de el (16.16); donde estaba la ultima vez que se supo, y con que ampliacion */
    struct wnode *anc_n; uint32_t anc_doc, anc_serie; int32_t anc_fx, anc_fy, anc_ox, anc_oy, anc_pin0, anc_x, anc_y, anc_pin, anc_vx, anc_vy, anc_sx, anc_sy; uint64_t anc_hasta;      /* (ox, oy): lo que falta desde su caja hasta el punto, a la ampliacion pin0 */
    volatile int lay_busy; volatile uint32_t gen;  /* lay_busy: hay una maquetacion en curso (el GUI no debe tocar p->lay) */
    volatile int scroll_req;                      /* SOMA_152: desplazamiento pedido por teclado (lo anima el hilo de la GUI) */
    int script_phase, script_guard, script_status; /* SOMA_152B: scripts repartidos en turnos (la pagina se usa mientras) */
    int img_relayout_due;                         /* SOMA_152B: una imagen de la que dependia la maquetacion ya llego */
    uint32_t media_seq; char media_url[1024];      /* SOMA_350_NAVEGADOR_VIDEO: video pedido con un clic (lo abre la ventana) */
    int32_t media_x, media_y, media_w, media_h;     /* SOMA_832_VIDEO_EN_PAGINA: donde esta ese <video> (coordenadas del documento) */
    int defer_ph347;                              /* SOMA_347_NAVEGADOR_DEFER: 1 = ya se analizo el documento: tocan los scripts diferidos */
    struct wnode *jsimg[64]; int njsimg;          /* SOMA_346_NAVEGADOR_RENDER: <img> cuyo src cambio el JS (se les dispara load/error) */
    int img_ev_done; uint32_t img_ev_gen; uint64_t img_ev_t;   /* SOMA_346: cuando se repasaron por ultima vez las <img> del documento */
    struct wnode *llena_de; uint64_t llena_t; int llena_avisa, llena_vw, llena_vh;      /* SOMA_1037: pantalla completa (web_completa.inc) */
    uint32_t med_gen;                             /* SOMA_1032: cuando se buscaron <video> y <audio> nuevos */
    uint32_t link_ev_gen; int link_ev_pend; uint64_t link_ev_t;  /* SOMA_858: y los <link rel=stylesheet> (su load) */
    struct wnode *dynq[64]; int dynq_h, dynq_n;   /* SOMA_152C: <script src> insertados por JS, pendientes (async) */
    struct wnode *mod_de; uint64_t mod_t0; int mod_n, mod_async, mod_esp, mod_visto;   /* SOMA_999: el <script type=module> cuyos imports se estan pidiendo */
    struct wnode *script_wait;                    /* SOMA_152D: script del HTML cuya descarga esta en el hilo de E/S */
    int img_ok, img_fail, img_logged; char img_why[72];
    uint32_t svg_color;                    /* SOMA_180: color actual mientras se dibuja un <svg> en linea */
    struct wp_vivo { uint32_t id; int x0, y0, x1, y1; uint8_t sucio, raro, capa; } viv[48]; int nviv; uint8_t viv_on, viv_mas, viv_toma; uint32_t anim_todo;   /* SOMA_1113_TROZOS (web_vivos.inc): donde se ha pintado lo que se mueve solo */
    uint32_t anim_tick;                    /* SOMA_180: cambia cuando alguna imagen animada visible pasa de fotograma (entra en la clave de repintado) */
    int img_dirty;
    uint32_t img_scan_key; int img_waiting, latina;       /* SOMA_PARCHE_028_UI: carga diferida de imagenes fuera de la pantalla */                                /* SOMA_PARCHE_028_UI: han llegado imagenes desde la ultima maquetacion */
    struct { uint32_t h, len; uint16_t antes; } hoja[1024]; int nhoja;   /* SOMA_986: las hojas de estilo leidas, por su texto o su direccion (web_hojas.inc) */
    uint64_t af_until, af_next; int user_acted;  /* SOMA_188: autofocus de elementos que llegan tarde (insertados por JS) */
    struct wp_svg *svgs; int nsvg;                /* SOMA_PARCHE_028_UI: <svg> en linea pendientes de rasterizar en la pasarela */
    /* SOMA_188: cola de transitionend/animationstart/animationend (no se anima; se avisa a su tiempo) */
    /* SOMA_964_ANIMACIONES (web_anim.inc): los elementos con transiciones o animaciones, los avisos por dar y el estado del reloj */
    struct wmov *movs; int nmov; struct wanev *anev; int nanev, capanev; uint32_t an_vuelta, an_maq_ms; int64_t an_ahora; uint64_t an_t; uint32_t an_tarea;      /* SOMA_1340 */
    /* SOMA_991_MARCOS (web_marcos.inc): si es el interior de un <iframe>: de que pagina y nodo, que direccion tiene puesta, lo que esta bajando */
    uint32_t marco_de, marco_h, marco_media; struct wnode *marco_n; struct mtrae *trae; struct wn_resp *traido; int traido_rc; uint64_t marco_v, marco_k, marco_t0; uint8_t marco_load, marco_local, marco_paso, sin_js; char marco_marg[2][12], marco_base[1024];
    struct wpage *marco_sobre, *marco_foco, *marco_cap;                 /* de los suyos: el que tiene el raton, el teclado y el boton pulsado */
    struct wnode *bar_n; int bar_toma; uint8_t bar_eje;   /* SOMA_988: la barra de una caja que se esta moviendo */
    int smil_n; uint8_t an_vivas, an_nueva, an_maq, an_pinta, an_mira;
    uint32_t hojas_vis, imgs_vis; const void *hojas_d, *imgs_d; uint64_t imgs_lay; int imgs_w, imgs_h, imgs_z, an_zoom, an_salta /* SOMA_1336: el zoom con el que se miraron las transiciones; 1: acaba de cambiar */;      /* SOMA_1298_RATON: con que se miraron la ultima vez */
    int cd_pedido, cd_mira, cd_sx, cd_sy, cd_vx, cd_vy, cd_pin; uint32_t cd_gen; uint64_t cd_t; int tp_oye; uint32_t tp_n; int tp_p; uint64_t t_pinta, nav_tc, nav_t1; uint32_t nav_n; int nav_h2, nav_estado;   uint64_t carga_lim, t_mano, t_ocio;   /* t_mano: la ultima vez que la persona movio, pulso o rodo; t_ocio: la ultima recogida en un rato libre (SOMA_1004) */   /* SOMA_1001_TIEMPOS; carga_lim: el load esta por avisar y, como mucho, entonces */
    uint8_t cede;                       /* SOMA_1302: que tareas han cedido el turno anterior */
      /* SOMA_962_VISTA: ver cuadro() */
    struct wnode *fdrag;                          /* SOMA_819_CAMPOS: campo de texto en el que se esta arrastrando para seleccionar */
    struct wnode *rat_en, *rat_bajo, *rat_cap; int rat_x, rat_y, rat_xa, rat_ya, rat_px, rat_py, rat_dx, rat_dy, rat_bot; uint8_t rat_hay, rat_pdn, rat_no, rat_arr;   /* SOMA_970: web_raton.inc */
    uint32_t baja_seq, baja_n; char *baja_d, baja_url[2048], baja_nom[160];   /* SOMA_1012: algo que guardar en Descargas: los bytes o, si no, la direccion */
    char *copia; uint32_t copia_seq; uint64_t t_gesto; uint8_t con_raton;   /* SOMA_978: lo ultimo que toco fue el raton: el foco que pone el script no lleva marco */   /* SOMA_969: texto que la pagina manda al portapapeles, y cuando toco algo la persona */
    struct wnode *pide_archivo; uint32_t pide_seq; char pide_acepta[96]; int pide_multi;   /* SOMA_823_SUBIR: un <input type=file> pide archivo */
    uint32_t cl_seq; char cl_origen[128], cl_usuario[128], cl_clave[128];   /* SOMA_824_CLAVES: una contrasena enviada (se ofrece guardarla) */
};

struct wpage *wp_new(void);
void wp_free(struct wpage *p);
void wp_set_viewport(struct wpage *p, int vw, int vh);
/* navegacion bloqueante (hilo trabajador) */
int  wp_navigate(struct wpage *p, const char *url, int flags);
void wp_history_go(struct wpage *p, int delta);
int  wp_can_back(const struct wpage *p);
int  wp_can_fwd(const struct wpage *p);
uint32_t wp_store_gen(void);                                   /* SOMA_203 */
void wp_store_export(const struct wpage *p, struct wb *o);
int  wp_store_import(struct wpage *p, const void *data, uint32_t len);
/* SOMA_1334_PINZA: el zoom de la pagina (base, 30..300 %: Ctrl + y Ctrl -) y la ampliacion con dos dedos (pinza, 100..500 %). 0 = como este.
 * La pinza amplia lo que hay sin recolocarlo: los renglones no cambian, la pagina se hace mas ancha que la ventana y se recorre con el dedo.
 * modo 0: el punto (x, y) de la ventana se queda quieto; modo 1: (x, y) es a donde va el desplazamiento */
extern int wp_pinza_pc; void wp_zoom(struct wpage *p, int base, int pinza, int modo, int x, int y);
int wp_doc_width(const struct wpage *p);
/* SOMA_1337_ANCLA: ampliar no es exacto (las medidas son puntos enteros y los renglones se parten por otro sitio), asi que el sitio en que se estaba no se puede
 * calcular multiplicando. wp_ancla apunta que hay bajo el punto (x, y) de la ventana; wp_zoom con modo 4 lo deja despues en el punto (x, y) que se le diga;
 * wp_ancla_donde dice donde esta ahora en la pagina (devuelve la serie, 0 = no hay) */
void wp_ancla(struct wpage *p, int x, int y, uint32_t serie);
uint32_t wp_ancla_donde(struct wpage *p, int *x, int *y);
int  wp_medidas(struct wpage *p, int modo, char *t, uint32_t cap);   /* SOMA_1326 */
int  wp_img_get(struct wpage *p, const char *src, const uint32_t **px, int *w, int *h, char *abs, uint32_t absmax);   /* PARCHE 085 */
/* devuelve ms hasta que conviene volver a llamar */
int  wp_tick(struct wpage *p, uint64_t now);
/* GUI */
void wp_paint(struct wpage *p, int sx, int sy, int sw, int sh);
int  wp_hit_cursor(struct wpage *p, int px, int py);         /* WPK_* */
void wp_scroll_by(struct wpage *p, int dx, int dy);
int  wp_doc_height(const struct wpage *p);
/* eventos (hilo trabajador) */
void wp_mouse_click(struct wpage *p, int px, int py, int button, int mods, int dbl);
void wp_mouse_move(struct wpage *p, int px, int py);
int  wp_raton(struct wpage *p, int que, int px, int py, int boton, int mods, int n_clics);   /* SOMA_970: que: 0 mover, 1 pulsar, 2 soltar, 4 salir, 5 menu; 1 = la pagina se lo queda */
int  wp_rueda(struct wpage *p, int px, int py, int dx, int dy, int mods);
void wp_key(struct wpage *p, int key, const char *utf8, int mods);
void wp_select_choose(struct wpage *p, struct wnode *sel, int index);
void wp_eval_js(struct wpage *p, const char *code, char *out, uint32_t max);
void wp_find_scroll(struct wpage *p, const char *text);      /* busca texto y desplaza */
const char *wp_status(const struct wpage *p);
/* SOMA_818_SELECCION: seleccion de texto (hilo trabajador). kind = WSEL_*; px, py en coordenadas de pagina */
int  wp_sel(struct wpage *p, int kind, int px, int py);
int  wp_copia(struct wpage *p, char *out, uint32_t max);      /* SOMA_969: lo mismo, con el evento copy delante (la pagina puede poner otra cosa) */
int  wp_sel_text(struct wpage *p, char *out, uint32_t max);   /* bytes copiados (sin el 0 final) */
int  wp_set_files(struct wpage *p, const char *rutas);
int  wp_autollena(struct wpage *p, const char *usuario, const char *clave);   /* SOMA_824_CLAVES */
int  wp_imprime(struct wpage *p, int ancho, int alto, int i, uint32_t *buf);
int  wp_texto(struct wpage *p, char *out, uint32_t max, int lectura);   /* SOMA_828_IA: el texto visible; lectura (829): solo el articulo */
int  wp_texto_tramo(struct wpage *p, char *out, uint32_t max, int y0, int y1);   /* SOMA_1024_AGENTE: el texto entre dos alturas del documento */
/* SOMA_1023_ELEMENTOS: lo que se puede pulsar o rellenar de lo que se ve (web_elems.inc dice el formato). Marcas de cada cosa: */
enum { EL_F_MARCADO = 1, EL_F_QUIETO = 2, EL_F_CLAVE = 4, EL_F_PAGO = 8, EL_F_DATOS = 16, EL_F_BAJA = 32, EL_F_FOCO = 64, EL_F_MARCO = 128, EL_F_NUEVA = 256, EL_F_LLENO = 512, EL_F_PIDE = 1024, EL_F_GALLETAS = 2048, EL_F_ABIERTO = 1 << 16, EL_F_CERRADO = 1 << 17 };   /* GALLETAS: esta en un aviso de cookies */
#define EL_FORM(fl) (((fl) >> 12) & 15)                           /* de que formulario es (1..15; 0 = de ninguno o hay demasiados) */
int  wp_guarda(struct wpage *p, int x, int y, const char *dir, const char *nom, int perm);   /* SOMA_1121_GUARDA (web_guarda.inc): guardar una foto, un video o un archivo sin parar la pagina. perm: 1 = la persona ha dicho que si, aunque sea un programa; 2 = lo que hay ahi es un enlace */
int  wp_guarda_va(char *o, uint32_t cap);
int  wp_elementos(struct wpage *p, char *out, uint32_t max);
int  wp_busca(struct wpage *p, const char *q, int dir, int *total, int *actual);   /* SOMA_830_BUSCAR */
int  wp_privado(struct wpage *p, int on);                       /* SOMA_831_PRIVADO: entra (1) o sale (0); devuelve el modo */
int  wp_es_privado(void);
uint32_t wp_consola(uint32_t desde, char *o, uint32_t cap, uint32_t *hasta);   /* SOMA_827_CONSOLA: mensajes de la pagina */   /* SOMA_826_PDF: el trozo i, al ancho del papel; i < 0 deshace */        /* SOMA_823_SUBIR: lo elegido para el campo que lo pidio ("\n" entre rutas) */

/* servicios aportados por quien enlaza (browser.c en el kernel; arnes en pruebas) */
int  wp_fs_read(const char *path, char **out, uint32_t *len);         /* 0 = OK; *out con kmalloc */
void wp_log(int level, const char *msg);
extern void (*wp_dlg_gira)(struct wpage *p); void wp_dlg_pinta(struct wpage *p); void wp_dlg_raton(struct wpage *p, int clic, int mx, int my); void wp_dlg_tecla(struct wpage *p, int k, const char *t, int mods); uint32_t wp_dlg_huella(const struct wpage *p);   /* SOMA_983 */
extern uint32_t wp_pag_gen; struct wpage *wp_pag_id(uint32_t id); struct wpage *wp_pag_ve(uint32_t id, int vw, int vh, int *viva); int wp_pags(struct wpage **o, int max); int wp_pags_late(struct wpage *vista, uint64_t ahora); int wp_pags_desaloja(const struct wpage *vista);   /* SOMA_984 */
int wp_abre_fondo(struct wpage *vista, uint32_t id, const char *url, int flags);      /* SOMA_1332: la pestana id (se crea si no esta) va a url sin que se vea ni pare a nadie */
struct wn_resp;
struct wpage *wp_bajo(struct wpage *p, int *x, int *y); struct wpage *wp_foco(struct wpage *p, int *dx, int *dy);   /* SOMA_991 */
/* SOMA_1032_VIDEO */
int  wp_medio(struct wpage *vista, struct wp_medio_st *o);                     /* 1 = hay algo sonando */
void wp_medio_estado(uint32_t gen, int est, int pos_ms, int dur_ms, int fl, int w, int h, const char *err);
void wp_medio_orden(uint32_t gen, int que, int ms);
int  wp_completa(struct wpage *p); void wp_completa_fuera(struct wpage *p);      /* SOMA_1037: hay algo a pantalla completa; quitarlo (Esc) */

extern int (*wp_medio_manda)(uint32_t gen, const void *d, uint32_t n);         /* lo pone quien tiene el reproductor (websvc.c, el banco) */
/* SOMA_1113_TROZOS (web_vivos.inc) */
void wp_vivos(struct wpage *p, int que); void wp_vivos_capas(struct wpage *p, int valen);
/* SOMA_1305_SCROLL: la capa de los fijos, con su transparencia (ARGB ya multiplicado): lo que cae en [x0, x1) x [y0, y1) de la vista. 0 = aqui no se puede separar de la pagina */
int wp_fijos(struct wpage *p, uint32_t *sup, int fw, int x0, int y0, int x1, int y1);
int wp_remienda(struct wpage *p, uint32_t *sup, int fw, int x0, int y0, int x1, int y1);      /* los fijos que no se pueden separar (miran lo de debajo, o algo les pasa por encima), con lo que tienen debajo ahora. Cuantos */
int wp_fijos_rect(struct wpage *p, const uint32_t *sup, int fw, int32_t (*o)[4], int max, uint32_t *alfa);      /* donde hay algo, tras pintarla entera; alfa: los que hay que mezclar (los demas tapan del todo) */
int wp_firma_fin(struct wpage *p, int fw, int lo, int n, int capas); void wp_firma_olvida(void); extern int wp_firma_no;      /* SOMA_1132_FIRMA (web_vivos.inc) */
int wp_cambios(struct wpage *p, uint32_t *sup, uint32_t *sup_f, int fw, int lo, int n, int base, int cap, int exacta, int capas, int *r0, int *r1, int *fijos);
int wp_trozos(struct wpage *p, uint32_t *sup, int fw, int lo, int n, int base, int cap, int exacta, int capas, int *r0, int *r1);
#endif
