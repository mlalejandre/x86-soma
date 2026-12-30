/* SOMA_202: navegador aislado, lado del nucleo (web_r3.c). */
#ifndef SOMA_WEB_R3_H
#define SOMA_WEB_R3_H
#include <stdint.h>
#include "web_r3_abi.h"
int  web_r3_start(int vw, int vh);                 /* lanza el proceso del motor; 0 = en marcha */
void web_r3_stop(void);
int  web_r3_prueba_turnos(void);                   /* SOMA_1333: autoprueba: 12 = bien */
void web_r3_liberar(void);                         /* SOMA_527_MEMORIA: al cerrar el navegador: para el proceso y suelta el fotograma */
int  web_r3_alive(void);                           /* 0 = no hay proceso (nunca lanzado, o ha muerto y ya esta recogido) */
uint32_t web_r3_send(int op, const int32_t *a, int na, const void *data, uint32_t len);   /* encola una orden; devuelve su numero (0 = no se pudo) */
int  web_r3_wait(uint32_t seq, uint32_t timeout_ms);                                       /* 1 terminada | 0 aun no | -1 el proceso murio */
uint32_t web_r3_baja(const uint8_t **d);                             /* SOMA_1012: bytes que la pagina quiere guardar (0 = nada) */
int  web_r3_imprime(int ancho, int alto, int i, const uint32_t **px);   /* SOMA_826_PDF: alto del documento o -1 */
void web_r3_permite(const char *ruta);   /* SOMA_823_SUBIR: el proceso podra leer ese archivo (lo eligio la persona) */
int  web_r3_call(int op, const int32_t *a, int na, const void *data, uint32_t len, void *out, uint32_t max, uint32_t timeout_ms);   /* bytes de respuesta o -1 */
void web_r3_request_stop(void);                    /* parar la carga en curso */
int  web_r3_respuesta(uint32_t s, void *out, uint32_t max);   /* SOMA_1327 */
int  web_r3_pending(void);
uint32_t web_r3_espera(void);                      /* SOMA_1327: ms que lleva esperando lo mas urgente que ha pedido la persona; 0 = nada */
int  web_r3_recogida(uint32_t seq);                /* SOMA_1327: 1 = el proceso ya habia recogido esa orden */
const struct w3_state *web_r3_state(void);         /* ultimo estado publicado por el motor, ya validado */
void web_r3_scroll_req_done(void);
void web_r3_set_log(void (*cb)(int level, const char *msg));
uint32_t web_r3_frame_seq(void);
void web_r3_rueda_stats(uint32_t *max, uint32_t *n, uint32_t *lentas, uint32_t *media, int reset);   /* SOMA_523_NAVEGADOR */
/* SOMA_1297_RITMO: [0] mover el raton, [1] clics y teclas: veces, ms en total, el peor, y cuantas de mas de 16 y de 50 ms */
struct w3_fluidez { uint64_t t0; uint32_t ms, cuadros, pinta, pinta_peor, n[2], suma[2], peor[2], mas16[2], mas50[2]; };
void web_r3_fluidez(struct w3_fluidez *o, int reset);
void web_r3_blit(int x, int y, int w, int h, int sx, int sy);
void web_r3_blit_pinza(int x, int y, int w, int h, int sx, int sy, uint32_t t16);   /* SOMA_1334_PINZA: con la pagina ampliada a t16/65536 */
int web_r3_frame_pinza(void);
/* SOMA_1337_ANCLA: a media pinza: lo que se cogio con los dedos, en (cx, cy) de la ventana, a la ampliacion t16. serie: la de esa pinza; (d0x, d0y) a t0: donde estaba al cogerlo; mx, my: topes del desplazamiento */
struct w3_ancla { int32_t cx, cy; uint32_t t16, serie; int32_t d0x, d0y; uint32_t t0; int32_t mx, my; };
void web_r3_blit_ancla(int x, int y, int w, int h, const struct w3_ancla *q, int *sx, int *sy);
void web_r3_stats(uint32_t *starts, uint32_t *deaths, int64_t *last_exit, uint32_t *heap_pages, uint32_t *surf_pages);
/* SOMA_203 */
int  web_r3_get_image(const char *src, int want_px, const uint32_t **px, int *w, int *h, char *abs, uint32_t absmax);   /* 1 = la imagen esta */
void web_r3_image_free(void);
void web_r3_stats2(uint32_t *frames, uint32_t *paint_last, uint32_t *paint_avg, uint32_t *frame_h, uint32_t *saves, uint32_t *save_len);
struct vps_source;
int  web_r3_tubo(uint32_t gen, struct vps_source *s);   /* SOMA_1032_VIDEO: el flujo de un <video> de la pagina hacia el reproductor; 0 = puesto */
void web_r3_video(int x, int y, int w, int h, int sx, int sy, int vx, int vy, int vw, int vh, int ajuste, const uint32_t *px, int fw, int fh);
int  web_r3_selftest(const char *url);             /* orden `webr3 <url>`: 0 = bien */
/* llamadas al sistema del proceso (usermode.c) */
int64_t web_r3_sys_wait(int proc_idx, int64_t ms);
int64_t web_r3_sys_post(int proc_idx, uint64_t what, uint64_t a, uint64_t b);
int64_t web_r3_sys_fs(int proc_idx, uint64_t what);
#endif
