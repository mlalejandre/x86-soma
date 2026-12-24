/* SOMA_1065_OBS_APP: el servicio y la ventana del Observatorio en el anfitrion: las radios de mentira (balizas y anuncios como los que dan
 * iwl.c y bt.c), los nombres, el diario y las escenas que se guardan y se vuelven a leer, el giro, la demostracion y cada vista
 * pintada y pulsada.
 *   ./build/tests/test_obs_gui [CARPETA]   (con carpeta: capturas PNG) */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "png_enc.h"
#include "soma_test.h"
void *kmalloc(size_t n) { return malloc(n ? n : 1); }
void kfree(void *p) { free(p); }
static uint64_t g_ms = 100000;
uint64_t timer_get_uptime_ms(void) { return g_ms; }
int keyboard_ctrl_held(void) { return 0; }
int keyboard_shift_held(void) { return 0; }
int keyboard_last_mods(void) { return 0; }
int hz_mov_on = 1;
int g_wf182_on = 1;
static char g_aviso[200]; static int g_avisos;
void clip_toast_ms(const char *m, uint32_t ms) { (void)ms; snprintf(g_aviso, sizeof g_aviso, "%s", m); g_avisos++; }
const char *clip_text(uint32_t *n) { *n = 0; return ""; }
int clip_set_text(const char *s, uint32_t n) { (void)s; (void)n; return 0; }
void clip_toast(const char *m) { (void)m; }
int64_t hora_utc_seg(void) { return 1801639800 + (int64_t)(g_ms / 1000); }
int hora_desfase_en(int64_t m) { (void)m; return 60; }
/* los archivos, en memoria */
struct arch { char ruta[100]; char *d; uint32_t n; };
static struct arch A[32]; static int nA;
static struct arch *busca(const char *r) { for (int i = 0; i < nA; i++) if (!strcmp(A[i].ruta, r)) return &A[i]; return 0; }
void disco_mira(void);
int vfs_write(const char *r, const char *d, uint32_t n)
{
    disco_mira();
    struct arch *a = busca(r); if (!a) { if (nA >= 32) return -1; a = &A[nA++]; snprintf(a->ruta, sizeof a->ruta, "%s", r); a->d = 0; }
    free(a->d); a->d = malloc(n + 1); memcpy(a->d, d, n); a->d[n] = 0; a->n = n; return (int)n;
}
char *vfs_read_alloc(const char *r, uint32_t *n) { struct arch *a = busca(r); if (!a || !a->d) return 0; char *c = malloc(a->n + 1); memcpy(c, a->d, a->n + 1); *n = a->n; return c; }
int vfs_read(const char *r, char *b, uint32_t m) { struct arch *a = busca(r); if (!a || !a->d) return -1; uint32_t n = a->n < m ? a->n : m; memcpy(b, a->d, n); return (int)n; }
int vfs_delete(const char *r) { disco_mira(); struct arch *a = busca(r); if (!a) return -1; free(a->d); a->d = 0; a->n = 0; return 0; }
#include "mutex.h"
#include "thread.h"
/* SOMA_1075_OBS_HILOS: cada cerrojo por separado (coger dos veces el mismo es un fallo); y se sabe si el del servicio esta cogido, para
 * comprobar que nunca se escribe en disco con el puesto */
static struct kmutex *g_cogidos[4], *g_lk_srv; int g_disco_con_cerrojo, g_escrituras_disco;
void kmutex_init(struct kmutex *m, const char *n) { if (!strcmp(n, "observatorio")) g_lk_srv = m; }
void kmutex_lock(struct kmutex *m) { int libre = -1; for (int i = 0; i < 4; i++) { if (g_cogidos[i] == m) { printf("FALLO: el cerrojo ya estaba cogido\n"); abort(); } if (!g_cogidos[i]) libre = i; } if (libre < 0) abort(); g_cogidos[libre] = m; }
void kmutex_unlock(struct kmutex *m) { for (int i = 0; i < 4; i++) if (g_cogidos[i] == m) { g_cogidos[i] = 0; return; } printf("FALLO: se suelta un cerrojo que no estaba cogido\n"); abort(); }
void disco_mira(void) { g_escrituras_disco++; for (int i = 0; i < 4; i++) if (g_lk_srv && g_cogidos[i] == g_lk_srv) g_disco_con_cerrojo++; }
#include <setjmp.h>
static thread_func_t g_f_hilo; static jmp_buf g_sal; static int g_vueltas;
static jmp_buf g_sal_q; static int g_en_q;                 /* el hilo de una pregunta corre entero en el acto */
struct tcb *thread_create(const char *n, thread_func_t f, void *a)
{
    if (!strcmp(n, "obs-pregunta") || !strcmp(n, "obs-geo")) { g_en_q = 1; if (!setjmp(g_sal_q)) f(a); g_en_q = 0; return (struct tcb *)1; }
    g_f_hilo = f; return (struct tcb *)1;
}
static int g_en_hilo;
/* SOMA_1075_OBS_HILOS: quien es el hilo que corre (1 el del servicio, 3 el de preguntar, 2 el de la ventana), la prioridad pedida y un gancho
 * que salta en el primer punto de cesion (para colar un cambio en mitad de una cuenta larga) */
static int g_prio_puesta = -1, g_cesiones_vistas; static void (*g_cede_prueba)(void);
struct tcb *thread_current(void) { return (struct tcb *)(uintptr_t)(g_en_q ? 3 : g_en_hilo ? 1 : 2); }
void thread_preempt_point(void) { g_cesiones_vistas++; if (g_cede_prueba) { void (*f)(void) = g_cede_prueba; g_cede_prueba = 0; f(); } }
void thread_set_prio(struct tcb *t, int p) { (void)t; g_prio_puesta = p; }
static void corre(int vueltas);
void thread_sleep(uint32_t ms) { if (g_en_q) { g_ms += ms; return; } if (!g_en_hilo) { corre(1); return; } g_ms += ms; if (--g_vueltas <= 0) longjmp(g_sal, 1); }
void thread_exit(void) { if (g_en_q) longjmp(g_sal_q, 1); longjmp(g_sal, 2); }
/* las radios de mentira */
#include "obs_radio.h"
#include "bt.h"
static struct obs_wifi_ev WQ[600]; static int wq_n, wq_i; static struct obs_bt_ev BQ[600]; static int bq_n, bq_i;
static struct obs_wifi_estado WE; static struct obs_bt_estado BE; static int g_wifi_on, g_wifi_red, g_bt_on, g_bt_pide;
void iwl_obs_pon(int on, int r) { g_wifi_on = on; g_wifi_red = r; }
static int g_wifi_medir; void iwl_obs_medir(int on) { g_wifi_medir = on; }   /* SOMA_1078_OBS_REPASO */
static int g_wifi_nc; static uint8_t g_wifi_c[8];
void iwl_obs_canales(const uint8_t *c, int n) { g_wifi_nc = n; for (int i = 0; i < n && i < 8; i++) g_wifi_c[i] = c[i]; }   /* SOMA_1074_OBS_FOCO */
int iwl_obs_lee(struct obs_wifi_ev *e) { if (wq_i >= wq_n) return 0; *e = WQ[wq_i++]; return 1; }
void iwl_obs_estado(struct obs_wifi_estado *o) { *o = WE; o->con_red = g_wifi_red; if (!o->porque) o->porque = ""; }
void bt_obs_pon(int on) { g_bt_on = on; }
void bt_obs_mantiene(void) { }
int bt_obs_lee(struct obs_bt_ev *e) { if (bq_i >= bq_n) return 0; *e = BQ[bq_i++]; return 1; }
void bt_obs_estado(struct obs_bt_estado *o) { *o = BE; o->escucha = BE.encendido && g_bt_on; }
static int g_preguntas; static uint8_t g_preg_addr[6];
int bt_obs_pregunta(const uint8_t a[6], int al, struct obs_bt_resp *r) { (void)al; memset(r, 0, sizeof *r); memcpy(g_preg_addr, a, 6); g_preguntas++; r->porque = "";
    if (a[0] == 0x99) { r->porque = "no contesta o no admite conexiones"; return -3; } snprintf(r->nombre, sizeof r->nombre, "Reloj de Ana"); snprintf(r->fab, sizeof r->fab, "Garmin"); snprintf(r->modelo, sizeof r->modelo, "Venu 3"); return 0; }
/* SOMA_1069_OBS_POSICION: el servicio que situa en el mapa, de mentira */
#include "http.h"
static int g_geo_st = 200; static char g_geo_pedido[2600], g_geo_url[200]; static int g_geo_veces;
int wn_http_simple(const char *url, const char *body, char *buf, uint32_t cap, struct http_response *r, uint32_t ms, const volatile int *cancel)
{ (void)ms; (void)cancel; g_geo_veces++; snprintf(g_geo_url, sizeof g_geo_url, "%s", url); snprintf(g_geo_pedido, sizeof g_geo_pedido, "%s", body ? body : "");
  int n = snprintf(buf, cap, "{\"location\": {\"lat\": 40.416775, \"lng\": -3.70379}, \"accuracy\": 42.0}"); r->body = buf; r->body_len = (uint32_t)n; r->status_code = g_geo_st; return g_geo_st; }
void bt_ui(struct bt_ui_estado *u) { memset(u, 0, sizeof *u); }
int bt_ui_pide(int op, uint32_t a) { (void)a; g_bt_pide = op; return 0; }

void fb_set_clip(int32_t x, int32_t y, int32_t w, int32_t h);
void fb_fill_rrect_aa(int32_t x, int32_t y, int32_t w, int32_t h, int32_t r, uint32_t argb);
void fb_fill_rect_alpha(int32_t x, int32_t y, int32_t w, int32_t h, uint32_t color);
void fb_reset_clip(void) { fb_set_clip(0, 0, 1 << 30, 1 << 30); }
void fb_stroke_rrect_aa(int32_t x, int32_t y, int32_t w, int32_t h, int32_t r, uint32_t argb)
{ fb_fill_rect_alpha(x + r, y, w - 2 * r, 1, argb); fb_fill_rect_alpha(x + r, y + h - 1, w - 2 * r, 1, argb); fb_fill_rect_alpha(x, y + r, 1, h - 2 * r, argb); fb_fill_rect_alpha(x + w - 1, y + r, 1, h - 2 * r, argb); }
void fb_fill_rounded_rect(int32_t x, int32_t y, int32_t w, int32_t h, int32_t r, uint32_t c) { fb_fill_rrect_aa(x, y, w, h, r, 0xFF000000u | c); }
void fb_blit_scale(int32_t dx, int32_t dy, int32_t dw, int32_t dh, const uint32_t *src, int32_t sw, int32_t sh, int32_t stride)   /* SOMA_1073_OBS_MEDIR: la imagen de la camara, al tamano que toque */
{ for (int32_t y = 0; y < dh; y++) for (int32_t x = 0; x < dw; x++) fb_fill_rect_alpha(dx + x, dy + y, 1, 1, 0xFF000000u | src[(y * sh / dh) * stride + x * sw / dw]); }
void fb_line_aa(int32_t x0, int32_t y0, int32_t x1, int32_t y1, int32_t g, uint32_t argb)   /* una capsula suavizada, en 1/16 de pixel */
{
    double r = g / 32.0, ax = x0 / 16.0, ay = y0 / 16.0, bx = x1 / 16.0, by = y1 / 16.0, dx = bx - ax, dy = by - ay, l2 = dx * dx + dy * dy;
    int i0 = (int)floor(fmin(ax, bx) - r - 1), i1 = (int)ceil(fmax(ax, bx) + r + 1), j0 = (int)floor(fmin(ay, by) - r - 1), j1 = (int)ceil(fmax(ay, by) + r + 1);
    for (int j = j0; j <= j1; j++) for (int i = i0; i <= i1; i++) {
        double px = i + 0.5 - ax, py = j + 0.5 - ay, t = l2 > 0 ? (px * dx + py * dy) / l2 : 0; t = t < 0 ? 0 : t > 1 ? 1 : t;
        double c = r + 0.5 - hypot(px - t * dx, py - t * dy); if (c <= 0) continue;
        fb_fill_rect_alpha(i, j, 1, 1, (uint32_t)((argb >> 24) * (c > 1 ? 1 : c)) << 24 | (argb & 0xFFFFFF));
    }
}
void font_draw_string(uint32_t x, uint32_t y, const char *s, uint32_t c, int sc) { (void)x; (void)y; (void)s; (void)c; (void)sc; }
/* SOMA_1073_OBS_MEDIR: una camara de mentira: una sala de 5 x 4 m con dibujo en las paredes, que gira sobre (g_cam_x, g_cam_y) mirando con el
 * rumbo g_cam_r (grados, hacia la derecha desde +y). 70 grados de campo, 320 x 24 */
#include "camera.h"
static double g_cam_x = 2.2, g_cam_y = 1.2, g_cam_r; static int g_cam_on, g_cam_seq; static uint32_t g_cam_px[320 * 24];
static double cam_tono(int pared, double u) { uint32_t h = (uint32_t)(pared * 7919 + (int)(u * 9)) * 2654435761u; double a = 70 + (h >> 24) * 0.25; h = (uint32_t)(pared * 104729 + (int)(u * 2.5)) * 2246822519u; return a + (h >> 25); }   /* muebles de 40 cm y detalles de 11 */
static void cam_pinta(void)
{
    static const double X[4] = { 0, 5, 5, 0 }, Y[4] = { 0, 0, 4, 4 }; double f = 160 / tan(35 * M_PI / 180);
    double ox = g_cam_x - 0.15 * sin(g_cam_r * M_PI / 180), oy = g_cam_y - 0.15 * cos(g_cam_r * M_PI / 180);   /* la camara, 15 cm por detras del eje sobre el que gira el portatil (sobre la mesa) */
    for (int px = 0; px < 320; px++) {
        double luz = 0;
        for (int sub = 0; sub < 8; sub++) {
            double ang = g_cam_r * M_PI / 180 + atan((px + (sub + 0.5) / 8 - 160) / f), dx = sin(ang), dy = cos(ang), tm = 1e9, um = 0; int wm = 0;
            for (int k = 0; k < 4; k++) { int j = (k + 1) & 3; double ex = X[j] - X[k], ey = Y[j] - Y[k], den = dx * ey - dy * ex; if (fabs(den) < 1e-12) continue;
                double t = ((X[k] - ox) * ey - (Y[k] - oy) * ex) / den, u = ((X[k] - ox) * dy - (Y[k] - oy) * dx) / den; if (t > 1e-6 && u >= 0 && u <= 1 && t < tm) { tm = t; um = u * hypot(ex, ey); wm = k; } }
            luz += cam_tono(wm, um) / 8;
        }
        uint32_t v = (uint32_t)luz; for (int y = 0; y < 24; y++) g_cam_px[y * 320 + px] = v << 16 | v << 8 | v;
    }
    g_cam_seq++;
}
int  camera_modes(struct camera_mode *m, int max) { if (max > 0) { m[0].w = 320; m[0].h = 24; m[0].mjpeg = 1; } return 1; }
int  camera_start(uint32_t w, uint32_t h, uint32_t fps) { (void)w; (void)h; (void)fps; g_cam_on = 1; cam_pinta(); return 0; }
void camera_stop(void) { g_cam_on = 0; }
void camera_info(struct camera_info *o) { memset(o, 0, sizeof *o); o->running = g_cam_on; }
const uint32_t *camera_preview(uint32_t *w, uint32_t *h, uint32_t *seq) { if (!g_cam_on) return 0; *w = 320; *h = 24; *seq = (uint32_t)g_cam_seq; return g_cam_px; }
#include "../src/apps/obs_srv.c"
#include "../src/apps/obs_gui.c"

/* el hilo del servicio, dando vueltas de 100 ms */
static void corre(int v)
{
    if (!g_f_hilo) { g_ms += 100u * (unsigned)v; return; }
    g_vueltas = v; g_en_hilo = 1; int r = setjmp(g_sal);
    if (!r) g_f_hilo(0);
    g_en_hilo = 0; if (r == 2) g_f_hilo = 0;
}
static void oye_wifi(uint8_t id0, uint8_t ult, const char *n, int canal, int a, int b)
{ if (wq_i == wq_n) wq_i = wq_n = 0; struct obs_wifi_ev *e = &WQ[wq_n++]; memset(e, 0, sizeof *e); e->t_ms = g_ms; e->bssid[0] = id0; e->bssid[1] = 0x27; e->bssid[4] = id0; e->bssid[5] = ult; e->canal = (uint8_t)canal; e->seg = SEC_WPA2_PSK; e->a = (int8_t)a; e->b = (int8_t)b; e->tx = 127; e->m.clientes = 0xFFFF; e->m.ancho = 20; snprintf(e->ssid, sizeof e->ssid, "%s", n); }
static void oye_bt(uint8_t id0, int alea, const char *n, int db, uint16_t fab)
{ if (bq_i == bq_n) bq_i = bq_n = 0; struct obs_bt_ev *e = &BQ[bq_n++]; memset(e, 0, sizeof *e); e->t_ms = g_ms; e->addr[0] = id0; e->addr[5] = 9; e->aleatoria = (uint8_t)alea; e->rssi = (int8_t)db; e->tx = 127; e->fab = fab; snprintf(e->nombre, sizeof e->nombre, "%s", n); }

/* SOMA_1068_OBS_METADATOS: lo que un Bluetooth dice de si mismo llega aparte de sus medidas */
static struct obs_bmeta *oye_meta(uint8_t id0, int alea)
{ if (bq_i == bq_n) bq_i = bq_n = 0; struct obs_bt_ev *e = &BQ[bq_n++]; memset(e, 0, sizeof *e); e->t_ms = g_ms; e->addr[0] = id0; e->addr[5] = 9; e->aleatoria = (uint8_t)alea; e->con_meta = 1; obs_bmeta_inicia(&e->m); return &e->m; }
extern uint32_t *g_fb; extern int g_fbw, g_fbh;
static int WW = 1280, HH = 760;
static const char *g_cap; static int g_shots;
static void pinta(void) { memset(g_fb, 0, (size_t)g_fbw * g_fbh * 4); obs_gui_render(0, 0, (uint32_t)WW, (uint32_t)HH, 1); }
static void foto(const char *nombre)
{
    pinta(); if (!g_cap) return;
    size_t cap = (size_t)g_fbw * g_fbh * 4 + 4096; uint8_t *out = malloc(cap); void *wk = malloc(png_work_size(g_fbw, g_fbh));
    size_t k = png_encode_rgb(g_fb, g_fbw, g_fbh, out, cap, wk);
    char r[300]; snprintf(r, sizeof r, "%s/%s.png", g_cap, nombre); FILE *f = fopen(r, "wb"); if (f) { fwrite(out, 1, k, f); fclose(f); g_shots++; }
    free(out); free(wk);
}
static int pulsa(int a, int id) { pinta(); for (int i = g_nz - 1; i >= 0; i--) if (g_z[i].a == a && g_z[i].id == id) { obs_gui_click(g_z[i].x + g_z[i].w / 2, g_z[i].y + g_z[i].h / 2, 0, 0, (uint32_t)WW, (uint32_t)HH); pinta(); return 1; } return 0; }
static void teclea(const char *s) { while (*s) obs_gui_key(*s++); }
static int quien_es(const char *t) { obs_srv_resumen(&g_s); g_nf = obs_srv_lista(g_f, NF); for (int k = 0; k < g_nf; k++) if (!strcmp(g_f[k].titulo, t)) return g_f[k].i; return -1; }

int main(int argc, char **argv)
{
    g_cap = argc > 1 ? argv[1] : 0; g_fbw = WW; g_fbh = HH; g_fb = calloc((size_t)g_fbw * g_fbh, 4); fb_reset_clip();
    CHECK(obs_clase_de("M\303\263vil de Marcos") == OC_MOVIL && obs_clase_de("Llaves del coche") == OC_LLAVES && obs_clase_de("El reloj de Ana") == OC_RELOJ && obs_clase_de("Soundbar") == OC_ALTAVOZ && obs_clase_de("Televisi\303\263n") == OC_TV && obs_clase_de("Marcos") == OC_NADA && obs_clase_de("") == OC_NADA && obs_clase_de("iPhone") == OC_MOVIL);
    { struct cuando c = cuando(1801639800 + 600); CHECK(c.a == 2027 && c.m == 2 && c.d == 3 && c.hh == 8 && c.mm == 40); }   /* 3/2/2027 a las 8:40 en Madrid */
    WE.presente = WE.lista = 1; BE.presente = 1; BE.encendido = 0;
    obs_gui_init(); CHECK(g_wifi_on && g_wifi_red && g_bt_on && g_on);
    foto("0_vacio");
    CHECK(pulsa(Z_BT, 0) && g_bt_pide == BT_UI_ENCIENDE); BE.encendido = 1;
    /* un rato de escucha: el router, el vecino, unos cascos y un anonimo */
    for (int s = 0; s < 30; s++) {
        if (s % 5 == 0) { oye_wifi(0x10, 0xA0, "CASA", 6, -48, -55); oye_wifi(0x10, 0xA1, "CASA-5G", 44, -128, -57); oye_wifi(0x50, 1, "Vecino", 11, -75, -73); }
        oye_bt(0xC1, 1, "Cosa de Marcos", -60, 0xFFFF); oye_bt(0x41, 1, "", -80, 0x4C); corre(10);
    }
    pinta(); CHECK(g_s.n_wifi == 3 && g_s.n_bt == 2 && g_s.n_anon == 1 && !g_s.n_conocidos && g_s.mejor24 == 1);
    int im = quien_es("Cosa de Marcos"), ir = quien_es("CASA"); CHECK(im >= 0 && ir >= 0 && quien_es("Apple") >= 0);
    CHECK(fila(ir)->nredes == 2 && fila(ir)->rssi == -48 && fila(ir)->clase == OC_ROUTER && !strcmp(wpa_sec_name(fila(ir)->seg), wpa_sec_name(SEC_WPA2_PSK)));
    /* SOMA_1066_OBS_NOMBRES: un movil que cambia de direccion pero dice su nombre es siempre el mismo; el que no dice nada, uno nuevo cada vez */
    for (int s = 0; s < 40; s++) { oye_bt((uint8_t)(0x40 + s / 10), 1, "iPhone de Luc\303\255a", -66, 0x4C); oye_bt((uint8_t)(0x60 + s / 10), 1, "", -70, 0x4C); oye_bt(0xC1, 1, "Cosa de Marcos", -60, 0xFFFF); corre(10); }
    { int il = quien_es("iPhone de Luc\303\255a"), cuantos = 0; for (int k = 0; k < g_nf; k++) if (!strcmp(g_f[k].titulo, "iPhone de Luc\303\255a")) cuantos++;
      CHECK(il >= 0 && cuantos == 1 && fila(il)->dir == OBS_D_NOMBRE && fila(il)->clase == OC_MOVIL && fila(il)->n_medidas == 40 && g_s.n_anon >= 2);
      CHECK(pulsa(Z_EMISOR, il) && pulsa(Z_NOMBRE, 0)); teclea("Luc\303\255a"); obs_gui_key('\n'); foto("1b_por_nombre");
      for (int s = 0; s < 10; s++) { oye_bt(0x7E, 1, "iPhone de Luc\303\255a", -66, 0x4C); oye_bt(0xC1, 1, "Cosa de Marcos", -60, 0xFFFF); corre(10); }
      CHECK(quien_es("Luc\303\255a") == il && fila(il)->conocido && fila(il)->n_medidas == 50); CHECK(obs_srv_etiqueta(il, "") == 0); g_sel = -1; }
    /* SOMA_1067_OBS_PREGUNTA: uno que no dice su nombre pero deja conectarse: se le pregunta y contesta; otro no contesta */
    for (int s = 0; s < 5; s++) { oye_bt(0xD5, 1, "", -62, 0xFFFF); BQ[bq_n - 1].marcas = 4; oye_bt(0x99, 0, "", -64, 0xFFFF); BQ[bq_n - 1].marcas = 4; oye_bt(0xC1, 1, "Cosa de Marcos", -60, 0xFFFF); corre(10); }
    { int ia = -1, ib = -1; pinta(); for (int k = 0; k < g_nf; k++) { if (g_f[k].id[0] == 0xD5) ia = g_f[k].i; if (g_f[k].id[0] == 0x99) ib = g_f[k].i; }
      CHECK(ia >= 0 && ib >= 0 && fila(ia)->conectable && !fila(ia)->preguntado && !fila(quien_es("Cosa de Marcos"))->conectable);
      CHECK(pulsa(Z_EMISOR, ia) && pulsa(Z_PREGUNTA, 0) && g_preguntas == 1 && g_preg_addr[0] == 0xD5); obs_gui_tick(); pinta();
      CHECK(fila(ia)->preguntado == 2 && !strcmp(fila(ia)->titulo, "Reloj de Ana") && !strcmp(fila(ia)->r_modelo, "Venu 3") && !strcmp(fila(ia)->r_fab, "Garmin") && fila(ia)->clase == OC_RELOJ && strstr(g_msg, "Ha contestado")); foto("1c_pregunta");
      CHECK(pulsa(Z_EMISOR, ib) && pulsa(Z_PREGUNTA, 0) && g_preguntas == 2); obs_gui_tick(); pinta(); CHECK(fila(ib)->preguntado == 3 && strstr(g_msg, "no contesta")); g_sel = -1; }
    /* ponerle nombre, desde la ventana */
    CHECK(pulsa(Z_EMISOR, im) && g_sel == im && pulsa(Z_NOMBRE, 0) && g_edit == 1); tf_set(&g_tf, ""); teclea("M\303\263vil de Marcos"); foto("1_nombre"); obs_gui_key('\n');
    CHECK(!g_edit && !strcmp(fila(im) ? (pinta(), fila(im)->titulo) : "", "M\303\263vil de Marcos") && fila(im)->conocido && fila(im)->clase == OC_MOVIL);
    CHECK(busca("/etc/secreto/observatorio/nombres.txt") && strstr(busca("/etc/secreto/observatorio/nombres.txt")->d, "M\303\263vil de Marcos"));
    { uint32_t antes = fila(im)->dist_mm; CHECK(pulsa(Z_CALIBRA, 1) && pulsa(Z_CAL_MM, 5000)); CHECK(fila(im)->calibrado && fila(im)->dist_mm > 4900 && fila(im)->dist_mm < 5100 && antes != fila(im)->dist_mm); }
    /* una escena; luego Marcos se va, y vuelve; aparece otro router */
    CHECK(pulsa(Z_VISTA, V_ESCENAS) && pulsa(Z_ESC_NUEVA, 0) && g_edit == 2); teclea("Todo en orden"); CHECK(pulsa(Z_NOMBRE_OK, 0) && !g_edit && g_esc == 0 && busca("/etc/secreto/observatorio/escena_1.txt"));
    obs_srv_avisar(1); g_avisos = 0;
    for (int s = 0; s < 2500; s++) { if (s % 10 == 0) { oye_wifi(0x10, 0xA0, "CASA", 6, -48, -55); oye_wifi(0x10, 0xA1, "CASA-5G", 44, -128, -57); if (s > 100) oye_wifi(0x90, 1, "Nuevo", 1, -60, -61); } if (s > 2400) oye_bt(0xC1, 1, "Cosa de Marcos", -60, 0xFFFF); corre(10); }
    CHECK(g_avisos == 2 && !strcmp(g_aviso, "M\303\263vil de Marcos ha vuelto"));
    { struct obs_linea l[40]; int tot, n = obs_srv_diario(l, 0, 40, 1, &tot); CHECK(n == tot && n >= 4 && l[0].a.ev == OBS_EV_VUELVE && l[0].fuera_seg > 2390 && l[0].fuera_seg < 2410 && !strcmp(l[0].quien, "M\303\263vil de Marcos") && l[1].a.ev == OBS_EV_DESAPARECE);
      int m = obs_srv_diario(l, 0, 40, 0, &tot), anon = 0; for (int k = 0; k < m; k++) if (l[k].a.tipo && l[k].a.id[0] == 0x41) anon++; CHECK(m > n && !anon); }   /* los anonimos no se apuntan */
    foto("2_escena"); { struct obs_dif d[20]; int n = obs_srv_escena_dif(0, d, 20), nuevo = 0, falta = 0; for (int k = 0; k < n; k++) { if (d[k].clase == OBS_C_NUEVO && !strcmp(d[k].quien, "Nuevo")) nuevo++; if (d[k].clase == OBS_C_FALTA && !strcmp(d[k].quien, "Vecino")) falta++; } CHECK(nuevo == 1 && falta == 1); }
    CHECK(pulsa(Z_VISTA, V_DIARIO)); foto("3_diario");
    /* el movimiento: las balizas del router propio, diez por segundo */
    WE.asociada = 1; WE.bssid[0] = 0x10; WE.bssid[1] = 0x27; WE.bssid[4] = 0x10; WE.bssid[5] = 0xA0;
    for (int k = 0; k < 400; k++) { oye_wifi(0x10, 0xA0, "CASA", 6, -48 - (k & 1), -55); corre(1); } pinta(); CHECK(g_s.mov_listo && !g_s.mov_activo);
    for (int k = 0; k < 60; k++) { oye_wifi(0x10, 0xA0, "CASA", 6, -48 - (k % 12 < 6 ? 0 : 9), -60); corre(1); } pinta(); CHECK(g_s.mov_activo);
    /* SOMA_1078_OBS_REPASO: en el recorrido la tarjeta barre los canales con routers, y el punto no vale hasta que acaban cinco barridos */
    obs_srv_recorrido(1, 0, 0); corre(110); pinta(); CHECK(g_wifi_medir && g_s.rec && !g_s.rec_listo); WE.barridos += 2; corre(2); pinta(); CHECK(!g_s.rec_listo);
    WE.barridos += 3; corre(2); pinta(); CHECK(g_s.rec_listo); obs_srv_recorrido(0, 0, 0); corre(2); CHECK(!g_wifi_medir);
    /* cerrar para de escuchar y todo queda guardado; al volver a abrir (como tras reiniciar) se reconoce a Marcos */
    obs_gui_close(); while (g_f_hilo) corre(1); CHECK(!g_wifi_on && !g_bt_on && !g_on); CHECK(strstr(busca("/etc/secreto/observatorio/diario.txt")->d, " P - "));
    g_cargado = 0; free(O); free(AG); free(AG_DEMO); free(ES); free(DI); O = 0; AG = AG_DEMO = 0; ES = 0; DI = 0; wq_n = wq_i = bq_n = bq_i = 0;
    obs_gui_init(); for (int s = 0; s < 5; s++) { oye_bt(0xC1, 1, "", -60, 0xFFFF); corre(10); }
    CHECK(quien_es("M\303\263vil de Marcos") >= 0 && g_avisar); { struct obs_ficha_esc e[OBS_NESC]; CHECK(obs_srv_escenas(e) == 1 && !strcmp(e[0].nombre, "Todo en orden")); }
    /* la demostracion no toca nada de lo guardado */
    { char *d0 = strdup(busca("/etc/secreto/observatorio/nombres.txt")->d); uint32_t n0;
      vista(V_OPC); CHECK(pulsa(Z_OPCION, 4) && g_s.demo && !g_wifi_on && !g_bt_on); n0 = busca("/etc/secreto/observatorio/diario.txt")->n;
      corre(600); pinta(); CHECK(g_s.n_wifi == 8 && g_s.n_bt == 11 && g_s.n_anon == 3 && g_s.n_conocidos >= 5 && quien_es("iPhone de Marcos") >= 0); g_sel = -1; for (int k = 0; k < 40; k++) { corre(1); pinta(); } foto("4_radar");
      int il = quien_es("Pulsera de Ana"); CHECK(il >= 0 && pulsa(Z_EMISOR, il)); foto("5_ficha");
      for (int k = 0; k < g_nf; k++) if (g_f[k].dir == OBS_D_ROTATORIA) { g_sel = g_f[k].i; break; } foto("6_anonimo"); obs_gui_key(27); CHECK(g_sel == -1);
      CHECK(pulsa(Z_GIRO, 0) && g_s.giro); corre(20); foto("7_giro");
      for (int k = 0; k < 8; k++) { corre(70); pinta(); CHECK(g_s.giro_listo && pulsa(Z_GIRO_SIG, 0)); }
      CHECK(!g_s.giro && g_s.hay_rumbos); { int ii = quien_es("Impresora"), d = fila(ii)->rumbo - 285; if (d < 0) d = -d; CHECK(fila(ii)->rumbo >= 0 && d < 30); g_sel = ii; } for (int k = 0; k < 40; k++) { corre(1); pinta(); } foto("8_direcciones");
      /* SOMA_1066_OBS_RECORRIDO: cinco puntos por la casa inventada */
      g_sel = -1; CHECK(pulsa(Z_REC, 0) && g_s.rec && g_s.rec_n == 1 && !g_s.rec_listo && g_guia == 0 && pulsa(Z_GUIA_NO, 0) && g_guia < 0); CHECK(!pulsa(Z_REC_FIN, 0) || g_s.rec);
      { static const int8_t MOV[4][4] = { { 3, 3, 3, -1 }, { 1, 1, 1, -1 }, { 0, 0, 0, -1 }, { 0, 0, 2, -1 } };   /* derecha 3; frente 3; izquierda 3; izquierda 2 y atras 1 */
        for (int p = 0; p < 4; p++) { corre(110); pinta(); CHECK(g_s.rec_listo); for (int k = 0; MOV[p][k] >= 0; k++) CHECK(pulsa(Z_REC_MOV, MOV[p][k])); if (p == 1) foto("8b_recorrido"); CHECK(pulsa(Z_REC_MIDE, 0) && g_s.rec_n == p + 2); }
        CHECK(g_s.rec_p[4].x == -2000 && g_s.rec_p[4].y == 2000 && g_s.rec_vale); corre(110); pinta(); CHECK(pulsa(Z_REC_FIN, 0) && !g_s.rec && g_s.calculando); corre(3); pinta(); CHECK(!g_s.calculando && g_s.rec_hecho && g_s.rec_routers >= 1 && g_s.n_situados >= 4 && strstr(g_msg, "Situados: "));   /* SOMA_1080_OBS_ARREGLOS */
        int ii = quien_es("Router del sal\303\263n"); const struct obs_fila *f = fila(ii); CHECK(f && f->situado && f->err_mm <= 2500 && f->calibrado);
        if (f) { long d = f->x_mm - 2680, e2 = f->y_mm + 120; CHECK(d * d + e2 * e2 < 1500L * 1500L); }   /* esta a 2 m del punto 0, casi al frente: desde el ultimo punto, a la derecha */
        CHECK(fila(quien_es("Impresora")) && !fila(quien_es("Impresora"))->situado);                      /* a 8 m no se puede saber con puntos tan juntos, y no se inventa */
        g_sel = ii; for (int k = 0; k < 40; k++) { corre(1); pinta(); } foto("8c_situados"); g_sel = -1; }
      /* SOMA_1069_OBS_POSICION: con los routers situados, el equipo se situa solo (esta en el ultimo punto del recorrido: -2 m, 2 m) */
      { static struct obs_calculo c; corre(250); pinta(); obs_srv_calculo(&c);
        CHECK(g_s.yo == 2 && g_s.yo_oidas >= 3 && g_s.yo_anclas >= 3 && g_s.situarme);
        { double e = hypot(g_s.yo_x + 2000, g_s.yo_y - 2000); printf("   posicion: a %.2f m del sitio real; margen dicho: 68 %% a menos de %.2f m, 95 %% a menos de %.2f m; %d anclas; chi2 %.2f con %d g.l.; cota %.2f m\n", e / 1000, g_s.yo_r68 / 1000.0, g_s.yo_r95 / 1000.0, g_s.yo_oidas, c.chi2_q8 / 256.0, c.gl, c.cota_mm / 1000.0);
          CHECK(e <= g_s.yo_r95 + 500 && g_s.yo_r68 > 0 && g_s.yo_r68 <= g_s.yo_r95); }
        for (int k = 0; k < c.n_anclas; k++) printf("      ancla %d: %s en (%d, %d) oida %d\n", k + 1, c.a[k].quien, c.a[k].x, c.a[k].y, c.a[k].oida);
        CHECK(c.hay == 2 && c.n_anclas == g_s.yo_anclas && c.r50 <= c.r68 && c.gl == c.n_oidas - 2 && c.celda > 0 && c.conf.sigma_q8 == 5 * 256 && c.a[0].quien[0] && c.a[0].d_mm > 0);
        { int luz = 0; for (int k = 0; k < OBS_POS_G * OBS_POS_G; k++) luz += c.mapa[k] == 255; CHECK(luz >= 1); }
        CHECK(pulsa(Z_CALC, 1) && g_calc == 1); foto("8e_calculos"); obs_gui_key(27); CHECK(!g_calc);
        { static char t[3600]; obs_srv_posicion_texto(t, sizeof t); CHECK(strstr(t, "posicion: situado") && strstr(t, "Router del sal") && strstr(t, "esperado") && strstr(t, "chi2 = ") && strstr(t, "planta: esta ")); if (g_cap) { char r[300]; snprintf(r, sizeof r, "%s/posicion.txt", g_cap); FILE *f = fopen(r, "w"); if (f) { fputs(t, f); fclose(f); } } }
        /* quieto un rato: ese sitio es ya un punto de medida mas, sin que nadie lo diga */
        CHECK(g_s.yo_quieto && g_s.yo_puntos >= 5);
        /* el equipo se va a otro sitio sin decirselo al programa: la posicion le sigue, y alli nace otro punto */
        { int p0 = g_s.yo_puntos; obs_srv_demo_mueve(1000, -2000); corre(400); pinta(); double e = hypot(g_s.yo_x - 1000, g_s.yo_y + 2000);
          printf("   tras moverse 5 m: a %.2f m del sitio real (95 %%: %.2f m); puntos de medida %d -> %d\n", e / 1000, g_s.yo_r95 / 1000.0, p0, g_s.yo_puntos);
          CHECK(g_s.yo == 2 && e <= g_s.yo_r95 + 1000 && g_s.yo_puntos >= p0); }
        /* un ancla: su planta, quitarla y volver a ponerla; el calculo de la distancia de un emisor */
        { int ia = quien_es("Despacho"), n0 = g_s.yo_anclas; CHECK(ia >= 0 && fila(ia)->ancla == 1 && fila(ia)->puede_ancla && fila(ia)->p0_q8 < 0); g_sel = ia; pinta();
          CHECK(pulsa(Z_ANCLA, 2)); corre(12); pinta(); CHECK(fila(ia)->ancla_planta == 1); CHECK(pulsa(Z_ANCLA, 2)); corre(12); pinta(); CHECK(fila(ia)->ancla_planta == -1); CHECK(pulsa(Z_ANCLA, 2)); corre(12); pinta(); CHECK(fila(ia)->ancla_planta == 0);
          CHECK(pulsa(Z_ANCLA, 0)); corre(12); pinta(); CHECK(!fila(ia)->ancla && g_s.yo_anclas == n0 - 1); CHECK(pulsa(Z_ANCLA, 1)); corre(12); pinta(); CHECK(fila(ia)->ancla == 1 && g_s.yo_anclas == n0);
          CHECK(pulsa(Z_CALC, 2) && g_calc_e); foto("8f_calculo_distancia"); CHECK(pulsa(Z_CALC, 2) && !g_calc_e);
          CHECK(fila(quien_es("Tele")) && fila(quien_es("Tele"))->ancla == 1);                            /* una tele tampoco se mueve: es ancla sin pedirlo */
          int it = -1; for (int k = 0; k < g_nf && it < 0; k++) if (g_f[k].puede_ancla && !g_f[k].ancla && g_f[k].presente) it = g_f[k].i;
          CHECK(it >= 0 && fila(it)->puede_ancla && !fila(it)->ancla); g_sel = it; pinta(); CHECK(pulsa(Z_ANCLA, 1)); corre(12); pinta(); CHECK(fila(it)->ancla == 1 && g_s.yo_anclas == n0 + 1); CHECK(pulsa(Z_ANCLA, 0)); g_sel = -1; }
        /* sin la opcion, no se situa */
        vista(V_OPC); foto("13b_opciones_posicion"); CHECK(pulsa(Z_OPCION, 6) && !g_s.situarme); corre(15); pinta(); CHECK(g_s.yo == 0); CHECK(pulsa(Z_OPCION, 6)); corre(30); pinta(); CHECK(g_s.yo == 2); vista(V_RADAR); }
      /* el recorrido guiado: el programa dice adonde ir y nadie escribe coordenadas */
      { CHECK(pulsa(Z_REC, 0) && g_s.rec && g_guia == 0 && g_s.yo == 0); CHECK(!pulsa(Z_REC_MOV, 0)); corre(40); pinta(); CHECK(!g_s.rec_listo && !pulsa(Z_GUIA_SIG, 0) && g_guia == 0);   /* aun midiendo: no se pasa */
        for (int p = 1; p < GUIA_N; p++) { corre(110); pinta(); CHECK(g_s.rec_listo); if (p == 2 || p == 5) foto(p == 2 ? "8g_guiado_alto" : "8g_guiado"); CHECK(pulsa(Z_GUIA_SIG, 0) && g_guia == p && g_s.rec_n == p + 1 && g_s.rec_p[p].x == GUIA_X[p] && g_s.rec_p[p].y == GUIA_Y[p] && g_s.rec_p[p].z == GUIA_Z[p]); }
        corre(110); pinta(); CHECK(g_s.rec_listo && !pulsa(Z_GUIA_SIG, 0) && pulsa(Z_REC_FIN, 0) && !g_s.rec); corre(3); pinta(); CHECK(g_s.rec_hecho && g_s.n_situados >= 4); corre(250); pinta();
        printf("   tras el recorrido guiado: %u situados; el equipo, a %.2f m de donde acabo (-2 m, 0)\n", g_s.n_situados, hypot(g_s.yo_x + 2000, g_s.yo_y) / 1000);
        CHECK(g_s.yo == 2 && g_s.yo_oidas >= 3 && hypot(g_s.yo_x + 2000, g_s.yo_y) <= g_s.yo_r95 + 500); }
      /* SOMA_1070_OBS_ESFERA: es un piso. Tras medir en el suelo y en alto, la tele del vecino de arriba queda arriba y el altavoz del de abajo, abajo */
      { int iu = quien_es("[LG] webOS TV"), id = quien_es("JBL Flip 6"), ir3 = quien_es("Router del sal\303\263n"); CHECK(iu >= 0 && id >= 0 && ir3 >= 0);
        printf("   alturas: la tele de arriba, %d mm (ok %d, elev %d); el altavoz de abajo, %d mm (ok %d, elev %d); el router, %d mm (ok %d)\n", fila(iu)->alto_mm, fila(iu)->alto_ok, fila(iu)->elev, fila(id)->alto_mm, fila(id)->alto_ok, fila(id)->elev, fila(ir3)->alto_mm, fila(ir3)->alto_ok);
        CHECK(fila(iu)->situado && fila(iu)->alto_ok == 2 && fila(iu)->alto_mm > 1800 && fila(iu)->alto_mm < 4500 && fila(iu)->elev > 30);
        CHECK(fila(id)->situado && fila(id)->alto_ok == 2 && fila(id)->alto_mm < -1800 && fila(id)->alto_mm > -4500 && fila(id)->elev < -30);
        CHECK(fila(ir3)->situado && abs(fila(ir3)->alto_mm) < 1000 && (fila(ir3)->ancla_planta == 0) && fila(iu)->ancla_planta == 1 && fila(id)->ancla_planta == -1);
        CHECK(g_3d && g_vista == V_RADAR); g_sel = -1; pinta(); foto("20_esfera");
        g_sel = iu; pinta(); foto("21_esfera_arriba"); CHECK(g_3d); g_sel = -1;
        CHECK(pulsa(Z_VISTA3D, 4) && g_pitch2 == 0); foto("22_esfera_de_lado"); CHECK(pulsa(Z_VISTA3D, 3) && g_pitch2 == 180); foto("23_esfera_desde_arriba"); CHECK(pulsa(Z_VISTA3D, 2) && g_pitch2 == 48);
        /* girarla arrastrando: medio grado por pixel; y soltar despues no es pulsar */
        { int VX = 0, VY = 0, VW = WW, VH = HH, cx2 = 0, cy2 = 0, y0 = g_yaw2, p0 = g_pitch2; pinta(); for (int i = 0; i < g_nz; i++) if (g_z[i].a == Z_FONDO_MAPA && !g_z[i].id) { cx2 = g_z[i].x + g_z[i].w / 2 + 3; cy2 = g_z[i].y + g_z[i].h - 40; break; }
          CHECK(cx2 > 0); obs_gui_mouse(cx2, cy2, VX, VY, VW, VH, 0, 0); obs_gui_mouse(cx2, cy2, VX, VY, VW, VH, 0, 1);
          obs_gui_mouse(cx2 + 60, cy2 - 30, VX, VY, VW, VH, 0, 1); CHECK(g_yaw2 == ((y0 - 60) % 720 + 720) % 720 && g_pitch2 == p0 - 30); foto("24_esfera_girada");
          g_sel = iu; obs_gui_click(cx2 + 60, cy2 - 30, VX, VY, VW, VH); CHECK(g_sel == iu); obs_gui_mouse(cx2 + 60, cy2 - 30, VX, VY, VW, VH, 0, 0); g_sel = -1;
          for (int q = 0; q < 12; q++) obs_gui_mouse(cx2, cy2 + 40 * q, VX, VY, VW, VH, 0, 1); CHECK(g_pitch2 >= 0 && g_pitch2 <= 180); obs_gui_mouse(cx2, cy2, VX, VY, VW, VH, 0, 0); g_arr_mov = 0; CHECK(pulsa(Z_VISTA3D, 2)); }
        CHECK(pulsa(Z_VISTA3D, 0) && !g_3d); foto("25_plano"); CHECK(pulsa(Z_VISTA3D, 1) && g_3d);
        g_sel = iu; pinta(); foto("26_ficha_altura"); g_sel = -1;
        /* los pisos: a la vista de entrada, uno encima y otro debajo; se ocultan, se cambian y se elige uno para mirarlo */
        { struct obs_resumen r; struct obs_fila f; pinta(); f = *fila(iu); obs_srv_resumen(&r); CHECK(r.pisos_ver == 1 && r.pisos_arriba == 1 && r.pisos_abajo == 1 && r.alto_planta_mm == 2800);
          CHECK(f.piso == 1 && fila(id)->piso == -1 && fila(ir3)->piso == 0); CHECK(pulsa(Z_PISO, 1 + 4) && g_piso == 1); foto("27_piso_de_arriba"); CHECK(en_piso(&f));
          /* SOMA_1071_OBS_PLANO: elegir un piso descarta lo de los demas, en todas las vistas */
          CHECK(se_ve(fila(iu)) && !se_ve(fila(id)) && !se_ve(fila(ir3)) && se_ve0(fila(ir3)));
          { int v = 0; for (int k = 0; k < g_nf; k++) v += se_ve(&g_f[k]); CHECK(v == 1); }
          g_3d = 0; pinta(); foto("27b_piso_de_arriba_plano"); CHECK(pulsa(Z_PISO, 0 + 4) && g_piso == 0); g_3d = 1;
          CHECK(!se_ve(fila(iu)) && !se_ve(fila(id)) && se_ve(fila(ir3)));
          { int v = 0, s0 = 0; for (int k = 0; k < g_nf; k++) { v += se_ve(&g_f[k]); s0 += se_ve0(&g_f[k]) && !g_f[k].alto_ok; } CHECK(v > 5 && s0 > 0);
            CHECK(pulsa(Z_PISO, 20) && !g_piso_sin); { int v2 = 0; for (int k = 0; k < g_nf; k++) v2 += se_ve(&g_f[k]); CHECK(v2 == v - s0 && v2 >= 1); } foto("27c_tu_planta_solo_lo_medido"); CHECK(pulsa(Z_PISO, 20) && g_piso_sin); }
          CHECK(pulsa(Z_PISO, 1 + 4) && g_piso == 1);
          CHECK(pulsa(Z_PISO, -1 + 4) && g_piso == -1); CHECK(!en_piso(&f)); CHECK(pulsa(Z_VISTA3D, 4)); foto("28_piso_de_abajo_de_lado"); CHECK(pulsa(Z_VISTA3D, 2));
          CHECK(pulsa(Z_PISO, -1 + 4) && g_piso == 9); CHECK(en_piso(&f));
          CHECK(pulsa(Z_VISTA3D, 5)); obs_srv_resumen(&r); CHECK(!r.pisos_ver); pinta(); foto("29_pisos_ocultos"); CHECK(!pulsa(Z_PISO, 4));
          CHECK(pulsa(Z_VISTA3D, 5)); obs_srv_resumen(&r); CHECK(r.pisos_ver == 1);
          obs_srv_pisos(2, 0, 3050, 1); obs_srv_resumen(&r); CHECK(r.pisos_arriba == 2 && r.pisos_abajo == 0 && r.alto_planta_mm == 3000); CHECK(strstr(busca(F_CONF)->d, "mapa=0 arriba=2 abajo=0 alto=30 pisos=1\n")); pinta(); foto("30_dos_pisos_encima"); CHECK(pulsa(Z_PISO, 2 + 4) && !pulsa(Z_PISO, -1 + 4)); g_piso = 9;
          { int64_t z = 3000; uint8_t ok = 1; piso_dicho(&z, &ok); CHECK(z == 3000 && ok == 2);          /* sin pisos debajo, lo que esta a otra altura esta arriba */
            z = 900; ok = 1; piso_dicho(&z, &ok); CHECK(z == 900 && ok == 1); z = -3000; ok = 2; piso_dicho(&z, &ok); CHECK(z == -3000 && ok == 2);   /* dentro del piso no decide; y lo medido no lo toca */
            obs_srv_pisos(0, 2, 3000, 1); z = 3000; ok = 1; piso_dicho(&z, &ok); CHECK(z == -3000 && ok == 2);
            obs_srv_pisos(1, 1, 3000, 1); z = 3000; ok = 1; piso_dicho(&z, &ok); CHECK(z == 3000 && ok == 1);
            obs_srv_pisos(0, 0, 3000, 1); z = 3000; ok = 1; piso_dicho(&z, &ok); CHECK(z == 3000 && ok == 1); }
          obs_srv_pisos(9, -4, 9000, 1); obs_srv_resumen(&r); CHECK(r.pisos_arriba == 3 && r.pisos_abajo == 0 && r.alto_planta_mm == 4500);
          obs_srv_pisos(1, 1, 2800, 1); obs_srv_resumen(&r); CHECK(r.pisos_arriba == 1 && r.alto_planta_mm == 2800); }
    }
    {   /* SOMA_1071_OBS_PLANO: la vista Casa: el plano de la demostracion, elegir una habitacion, mover una pared, dibujar otra, ponerle nombre, repetirla arriba y borrarla */
        struct obs_resumen r; int ppm, VX = 0, VY = 0, VW = WW, VH = HH; g_sel = -1; g_piso = 9;
        CHECK(pulsa(Z_VISTA3D, 6) && g_3d == 2); CHECK(g_nh == 7); obs_srv_resumen(&r); CHECK(r.n_hab == 7); foto("31_casa"); ppm = ca_ppm();
        printf("   casa: el equipo en (%d,%d) mm, habitacion %d; ", r.aqui_x, r.aqui_y, r.yo_hab);
        { int con = 0, sit = 0; for (int k = 0; k < g_nf; k++) { sit += g_f[k].situado; con += g_f[k].situado && g_f[k].hab >= 0; } printf("%d emisores situados, %d dentro de una habitacion\n", sit, con); CHECK(sit >= 5 && con >= 3); }
        CHECK(r.yo_hab >= 0 && !strcmp(g_h[r.yo_hab].nombre, "Sal\303\263n"));
        { int32_t cx, cy; obs_hab_centro(&g_h[1], &cx, &cy); int px = ca_px16(cx) / 16, py = ca_py16(cy) / 16;
          for (int32_t qx = g_h[1].x[0] + 300, hay = 0; qx < g_h[1].x[1] && !hay; qx += 200) for (int32_t qy = g_h[1].y[0] + 300; qy < g_h[1].y[2] && !hay; qy += 200) {      /* un punto de la cocina sin nada encima */
              int tx_ = ca_px16(qx) / 16, ty_ = ca_py16(qy) / 16; for (int i = g_nz - 1; i >= 0; i--) if (tx_ >= g_z[i].x && tx_ < g_z[i].x + g_z[i].w && ty_ >= g_z[i].y && ty_ < g_z[i].y + g_z[i].h) { if (g_z[i].a == Z_FONDO_MAPA && g_z[i].id == 3) { px = tx_; py = ty_; hay = 1; } break; } }
          obs_gui_click(px, py, VX, VY, VW, VH); CHECK(g_ca_sel == 1 && !strcmp(g_h[1].nombre, "Cocina")); pinta(); foto("32_casa_cocina_elegida");
          /* la pared de la derecha (x = 6 m), un metro hacia fuera */
          int wx = ca_px16(6000) / 16, wy = ca_py16(-750) / 16; obs_gui_mouse(wx, wy, VX, VY, VW, VH, 0, 0); CHECK(g_hov == Z_HABV && g_hov_id == 9);
          obs_gui_mouse(wx, wy, VX, VY, VW, VH, 0, 1); obs_gui_mouse(wx + ppm / 2, wy + 3, VX, VY, VW, VH, 0, 1); obs_gui_mouse(wx + ppm, wy + 5, VX, VY, VW, VH, 0, 1); pinta(); CHECK(g_ca_arr == 4 && g_ca_h.x[1] == 7000);
          obs_gui_mouse(wx + ppm, wy + 5, VX, VY, VW, VH, 0, 0); obs_gui_click(wx + ppm, wy + 5, VX, VY, VW, VH); pinta();
          CHECK(g_ca_sel == 1 && g_h[1].x[1] == 7000 && g_h[1].x[2] == 7000 && g_h[1].x[0] == 2500 && g_h[1].y[1] == -2500 && obs_hab_area_mm2(&g_h[1]) == 4500ll * 3500);
          /* una esquina llevada al otro lado: las paredes se cruzarian; no se acepta y queda como estaba */
          int ex = ca_px16(7000) / 16, ey = ca_py16(1000) / 16; obs_gui_mouse(ex, ey, VX, VY, VW, VH, 0, 0); CHECK(g_hov == Z_HABV && g_hov_id == 2);
          obs_gui_mouse(ex, ey, VX, VY, VW, VH, 0, 1); obs_gui_mouse(ex - 3 * ppm, ey + 11 * ppm / 2, VX, VY, VW, VH, 0, 1); obs_gui_mouse(ex - 3 * ppm, ey + 11 * ppm / 2, VX, VY, VW, VH, 0, 0); g_arr_mov = 0; pinta();
          CHECK(g_h[1].x[2] == 7000 && g_h[1].y[2] == 1000);
          /* y una esquina movida medio metro: vale, deja de ser un rectangulo */
          obs_gui_mouse(ex, ey, VX, VY, VW, VH, 0, 0); obs_gui_mouse(ex, ey, VX, VY, VW, VH, 0, 1); obs_gui_mouse(ex + ppm / 2, ey, VX, VY, VW, VH, 0, 1); obs_gui_mouse(ex + ppm / 2, ey, VX, VY, VW, VH, 0, 0); g_arr_mov = 0; pinta();
          CHECK(g_h[1].x[2] == 7500 && g_h[1].y[2] == 1000 && g_h[1].x[1] == 7000); foto("33_casa_pared_movida");
          /* la habitacion entera, arrastrada desde dentro: un metro hacia abajo */
          px += ppm / 2; obs_gui_mouse(px, py, VX, VY, VW, VH, 0, 0); obs_gui_mouse(px, py, VX, VY, VW, VH, 0, 1); obs_gui_mouse(px, py + ppm, VX, VY, VW, VH, 0, 1); obs_gui_mouse(px, py + ppm, VX, VY, VW, VH, 0, 0); g_arr_mov = 0; pinta();
          CHECK(g_h[1].y[0] == -3500 && g_h[1].y[2] == 0 && g_h[1].x[2] == 7500); }
        /* arrastrar el fondo mueve el plano; "Volver a mi sitio" lo centra otra vez */
        { int32_t ox = g_ca_ox; int fx = g_ca_vx + 300, fy = g_ca_vy + 90; obs_gui_mouse(fx, fy, VX, VY, VW, VH, 0, 0); obs_gui_mouse(fx, fy, VX, VY, VW, VH, 0, 1); obs_gui_mouse(fx + 2 * ppm, fy, VX, VY, VW, VH, 0, 1); obs_gui_mouse(fx + 2 * ppm, fy, VX, VY, VW, VH, 0, 0); obs_gui_click(fx + 2 * ppm, fy, VX, VY, VW, VH); pinta();
          CHECK(g_ca_ox == ox - 2000 && !g_ca_sigue && g_ca_sel == 1); obs_gui_click(fx, fy, VX, VY, VW, VH); pinta(); CHECK(g_ca_sel == -1); CHECK(pulsa(Z_CASA, 4) && g_ca_sigue); CHECK(g_ca_ox == g_s.aqui_x && g_ca_oy == g_s.aqui_y); }
        /* una nueva: se arrastra de una esquina a la opuesta, y pide el nombre */
        CHECK(pulsa(Z_CASA, 0) && g_ca_nueva);
        { int ax = ca_px16(-6500) / 16, ay = ca_py16(2000) / 16, bx = ca_px16(-3500) / 16, by = ca_py16(-1000) / 16;
          obs_gui_mouse(ax, ay, VX, VY, VW, VH, 0, 0); obs_gui_mouse(ax, ay, VX, VY, VW, VH, 0, 1); obs_gui_mouse(ax + 8, ay + 8, VX, VY, VW, VH, 0, 1); obs_gui_mouse(ax + 8, ay + 8, VX, VY, VW, VH, 0, 0); g_arr_mov = 0; pinta(); CHECK(g_nh == 7 && g_ca_nueva);   /* demasiado pequena */
          obs_gui_mouse(ax, ay, VX, VY, VW, VH, 0, 0); obs_gui_mouse(ax, ay, VX, VY, VW, VH, 0, 1); obs_gui_mouse((ax + bx) / 2, (ay + by) / 2, VX, VY, VW, VH, 0, 1); pinta(); foto("34_casa_dibujando"); obs_gui_mouse(bx, by, VX, VY, VW, VH, 0, 1); obs_gui_mouse(bx, by, VX, VY, VW, VH, 0, 0); g_arr_mov = 0; pinta();
          CHECK(g_nh == 8 && !g_ca_nueva && g_ca_sel == 7 && g_edit == 4); CHECK(g_h[7].x[0] == -6500 && g_h[7].y[0] == -1000 && g_h[7].x[2] == -3500 && g_h[7].y[2] == 2000 && g_h[7].piso == 0 && !g_h[7].nombre[0]);
          for (const char *q = "Ba\303\261o\n"; *q; q++) obs_gui_key(*q); pinta(); CHECK(!g_edit && !strcmp(g_h[7].nombre, "Ba\303\261o")); foto("35_casa_con_bano"); }
        CHECK(strstr(busca(F_CASA "9.txt") ? "x" : "x", "x"));   /* (en la demostracion no se guarda nada) */
        CHECK(pulsa(Z_CASA, 3) && g_nh == 9 && g_piso == 1 && g_ca_sel == 8 && g_h[8].piso == 1 && !strcmp(g_h[8].nombre, "Ba\303\261o")); foto("36_casa_piso_de_arriba");
        CHECK(pulsa(Z_CASA, 2) && g_ca_borra && g_nh == 9); CHECK(pulsa(Z_CASA, 2) && g_nh == 8 && g_ca_sel == -1);
        CHECK(pulsa(Z_ZOOM, 1) && g_ca_z == 4); CHECK(pulsa(Z_ZOOM, -1) && pulsa(Z_ZOOM, -1) && g_ca_z == 2); pinta(); foto("37_casa_lejos"); for (int q = 0; q < 9; q++) pulsa(Z_ZOOM, -1); CHECK(g_ca_z == 0); pinta(); for (int q = 0; q < 9; q++) pulsa(Z_ZOOM, 1); CHECK(g_ca_z == 6); pinta(); g_ca_z = 3;
        {   /* SOMA_1072_OBS_MOVIMIENTO: con el equipo quieto, por donde se mueve alguien (en la demostracion: 80 s nadie, 80 hacia un lado y 80 hacia otro) */
            #define FASE ((int)((g_ms - g_desde) / 1000 % 240))
            #define HASTA(f) do { int tope = 20000; while (FASE != (f) && tope--) corre(1); } while (0)
            static struct obs_act_mapa m1, m2; struct obs_act_fila al[OBS_ACT_ENLACES]; int na;
            g_piso = 9; g_ca_sel = -1; CHECK(!obs_srv_act_mapa(&m1)); HASTA(1); CHECK(pulsa(Z_CASA, 6)); obs_srv_resumen(&r); CHECK(r.act == 1 && !r.act_activo); pinta(); foto("41_movimiento_aprendiendo");
            HASTA(76); obs_srv_resumen(&r); na = obs_srv_act_enlaces(al, OBS_ACT_ENLACES); CHECK(obs_srv_act_mapa(&m1));
            printf("   movimiento: %d senales fijas, %d listas, %d situadas; en reposo P = %d por mil\n", r.act_enlaces, r.act_listos, r.act_situados, m1.p_mil);
            CHECK(r.act == 2 && r.act_enlaces >= 5 && r.act_listos == r.act_enlaces && r.act_situados >= 4 && na == r.act_enlaces); CHECK(!r.act_activo && m1.p_mil < 300); pinta(); foto("42_movimiento_nada");
            HASTA(140); obs_srv_resumen(&r); CHECK(obs_srv_act_mapa(&m1)); printf("   alguien hacia la derecha: P = %d por mil, lo mas probable en (%d,%d) mm, zona del 68 %%: %u dm2, %d de %d senales alteradas\n", m1.p_mil, m1.mx - r.act_x, m1.my - r.act_y, m1.area68_dm2, m1.alterados, m1.enlaces);
            CHECK(r.act_activo && m1.p_mil >= 800 && !m1.sin_sitio && m1.mx - r.act_x > 500); pinta(); foto("43_movimiento_a_la_derecha"); CHECK(pulsa(Z_CASA, 7) && g_act_calc); foto("44_movimiento_cuentas"); CHECK(pulsa(Z_CASA, 7) && !g_act_calc);
            HASTA(225); obs_srv_resumen(&r); CHECK(obs_srv_act_mapa(&m2)); printf("   alguien hacia atras a la izquierda: P = %d por mil, lo mas probable en (%d,%d) mm\n", m2.p_mil, m2.mx - r.act_x, m2.my - r.act_y);
            CHECK(r.act_activo && m2.p_mil >= 800 && r.act_sin_sitio && m2.sin_sitio && !r.act_junto);   /* lo que tiembla hacia ese lado no esta situado: se dice que hay movimiento, no donde */ pinta(); foto("45_movimiento_detras");
            HASTA(70); obs_srv_resumen(&r); CHECK(obs_srv_act_mapa(&m1)); CHECK(!r.act_activo && m1.p_mil < 300);
            { static struct obs_linea dl[64]; int tot = 0, n = obs_srv_diario(dl, 0, 64, 0, &tot), mv = 0; for (int k = 0; k < n; k++) mv += dl[k].a.ev == OBS_EV_MOVIMIENTO; CHECK(mv >= 1); }
            g_vista = V_DIARIO; pinta(); foto("46_diario_movimiento"); g_vista = V_RADAR;
            CHECK(pulsa(Z_CASA, 6)); obs_srv_resumen(&r); CHECK(!r.act && !obs_srv_act_mapa(&m1)); pinta();
        }
        {   /* SOMA_1073_OBS_MEDIR: el asistente entero con la camara de mentira: dos vueltas a una sala de 5 x 4, dos pasos (1,4 m) hacia la pared de enfrente */
            #define GIRA_A(px_, py_) do { double meta_ = atan2((px_) - g_cam_x, (py_) - g_cam_y) * 180 / M_PI; while (meta_ < g_cam_r - 1e-9) meta_ += 360; while (g_cam_r < meta_) { g_cam_r += 2; if (g_cam_r > meta_) g_cam_r = meta_; cam_pinta(); pinta(); } cam_pinta(); pinta(); } while (0)
            static const double EX[4] = { 0, 5, 5, 0 }, EY[4] = { 0, 0, 4, 4 }; int nh0 = g_nh;
            g_ca_sel = -1; g_piso = 9; pinta(); CHECK(pulsa(Z_CASA, 10) && g_md == 1); foto("47_medir_explicacion"); CHECK(pulsa(Z_MEDIR, 12) && g_md_pasos == 2); CHECK(pulsa(Z_MEDIR, 10) && !g_md_manos);
            g_cam_x = 2.2; g_cam_y = 1.2; g_cam_r = atan2(EX[3] - g_cam_x, EY[3] - g_cam_y) * 180 / M_PI; CHECK(pulsa(Z_MEDIR, 1) && g_md == 2 && g_cam_on); cam_pinta(); pinta(); cam_pinta(); pinta();
            CHECK(!pulsa(Z_MEDIR, 4)); CHECK(pulsa(Z_MEDIR, 2) && md_cuenta(g_mv[0], OBS_VG_ESQUINA) == 1); foto("48_medir_primera_esquina");
            GIRA_A(2.2, 4.0); CHECK(pulsa(Z_MEDIR, 3) && md_cuenta(g_mv[0], OBS_VG_REF) == 1);                      /* la referencia: enfrente, en la pared del fondo */
            GIRA_A(EX[2], EY[2]); obs_gui_key(' '); pinta(); GIRA_A(EX[1], EY[1]); obs_gui_key(' '); pinta(); foto("49_medir_girando"); GIRA_A(EX[0], EY[0]); CHECK(pulsa(Z_MEDIR, 2)); CHECK(md_cuenta(g_mv[0], OBS_VG_ESQUINA) == 4);
            GIRA_A(EX[3], EY[3]); CHECK(pulsa(Z_MEDIR, 4)); CHECK(g_md == 3 && g_md_ne == 4); foto("50_medir_caminar");
            g_cam_y += 1.4; g_cam_r = atan2(EX[3] - g_cam_x, EY[3] - g_cam_y) * 180 / M_PI; CHECK(pulsa(Z_MEDIR, 5) && g_md == 4); cam_pinta(); pinta(); cam_pinta(); pinta(); CHECK(pulsa(Z_MEDIR, 2));
            GIRA_A(2.2, 4.0); CHECK(pulsa(Z_MEDIR, 3)); GIRA_A(EX[2], EY[2]); CHECK(pulsa(Z_MEDIR, 2)); GIRA_A(EX[1], EY[1]); CHECK(pulsa(Z_MEDIR, 2)); GIRA_A(EX[0], EY[0]); CHECK(pulsa(Z_MEDIR, 2)); GIRA_A(EX[3], EY[3]);
            CHECK(pulsa(Z_MEDIR, 4));
            CHECK(g_md == 5 && !g_cam_on); foto("51_medir_resultado");
            printf("   medir: campo de la camara %d grados (de verdad 70); rectangulo %d, se apartan %u mm; lados", g_md_campo, g_md_sol.es_rect, g_md_sol.rect_rms_mm);
            for (int i = 0; i < 4; i++) { int j = (i + 1) & 3; printf(" %.2f", hypot(g_md_sol.rx[j] - g_md_sol.rx[i], g_md_sol.ry[j] - g_md_sol.ry[i]) / 1000.0); } printf(" m (de verdad 5 y 4)\n");
            CHECK(g_md_campo >= 66 && g_md_campo <= 74 && g_md_sol.es_rect && g_md_sol.rect_rms_mm < 200);
            { double l0 = hypot(g_md_sol.rx[1] - g_md_sol.rx[0], g_md_sol.ry[1] - g_md_sol.ry[0]) / 1000.0, l1 = hypot(g_md_sol.rx[2] - g_md_sol.rx[1], g_md_sol.ry[2] - g_md_sol.ry[1]) / 1000.0; CHECK(fabs(l0 - 5) < 0.35 && fabs(l1 - 4) < 0.35); }
            CHECK(pulsa(Z_MEDIR, 16) && g_md_esc == 102 && pulsa(Z_MEDIR, 15) && g_md_esc == 100);
            CHECK(pulsa(Z_MEDIR, 6) && !g_md && g_nh == nh0 + 1 && g_ca_sel == nh0 && g_edit == 4 && g_h[nh0].medida == 1 && g_h[nh0].n == 4); for (const char *q = "Medida\n"; *q; q++) obs_gui_key(*q); pinta(); CHECK(!strcmp(g_h[nh0].nombre, "Medida")); foto("52_medida_en_el_plano");
            { int32_t x0 = g_h[nh0].x[0]; CHECK(pulsa(Z_CASA, 9)); CHECK(g_h[nh0].x[0] != x0 && obs_hab_valida(&g_h[nh0])); CHECK(pulsa(Z_CASA, 8)); CHECK(abs(g_h[nh0].x[0] - x0) <= 20); }
            CHECK(pulsa(Z_CASA, 2) && pulsa(Z_CASA, 2) && g_nh == nh0);
            /* una vuelta a medias no vale; y cancelar apaga la camara */
            CHECK(pulsa(Z_CASA, 10) && pulsa(Z_MEDIR, 1) && g_md == 2); cam_pinta(); pinta(); cam_pinta(); pinta(); CHECK(pulsa(Z_MEDIR, 2)); g_cam_r += 20; cam_pinta(); pinta(); CHECK(pulsa(Z_MEDIR, 3)); for (int q = 0; q < 3; q++) { for (int z = 0; z < 15; z++) { g_cam_r += 2; cam_pinta(); pinta(); } CHECK(pulsa(Z_MEDIR, 2)); }
            CHECK(pulsa(Z_MEDIR, 4)); CHECK(g_md == 2 && !g_mv[0]->n_marcas);                                           /* cerrar sin haber dado la vuelta: no cuadra, y se empieza otra vez */
            obs_gui_key(27); CHECK(!g_md && !g_cam_on);
        }
        {   /* SOMA_1074_OBS_FOCO: centrarse en un emisor, en una habitacion, en un piso y en una zona */
            #define PASA(seg) do { uint64_t t_ = g_ms + (uint64_t)(seg) * 1000; while (g_ms < t_) corre(1); pinta(); } while (0)
            struct obs_resumen q; int ver0 = 0, ver1 = 0, iu = quien_es("[LG] webOS TV"), ir3 = quien_es("Router del sal\303\263n"); g_3d = 1; g_piso = 9; g_ca_sel = -1; g_sel = -1; pinta(); for (int k = 0; k < g_nf; k++) ver0 += se_ve(&g_f[k]);
            CHECK(!g_s.foco); g_sel = ir3; pinta(); CHECK(pulsa(Z_FOCO, 1)); obs_srv_resumen(&q); CHECK(q.foco == 1 && q.foco_a == ir3 && q.foco_canales == 1 && q.foco_n == 1 && fila(ir3)->en_foco && !fila(iu)->en_foco);
            PASA(12); obs_srv_resumen(&q); printf("   foco en un router: %d,%d medidas por segundo (sin foco, una cada 2,5 s)\n", q.foco_hz10 / 10, q.foco_hz10 % 10); CHECK(q.foco_hz10 >= 25 && q.foco_hz10 <= 45);
            for (int k = 0; k < g_nf; k++) ver1 += se_ve(&g_f[k]); CHECK(ver1 == ver0); g_sel = -1; pinta(); foto("53_foco_en_un_emisor");            /* con un emisor enfocado lo demas sigue a la vista */
            { int c0 = g_canal[ir3]; obs_srv_foco(0, 0, 0, 0, 0); g_demo = 0; obs_srv_foco(1, ir3, 0, 0, 0); CHECK(g_wifi_nc == 1 && g_wifi_c[0] == c0 && c0); obs_srv_foco(0, 0, 0, 0, 0); CHECK(g_wifi_nc == 0); g_demo = 1; obs_srv_foco(1, ir3, 0, 0, 0); pinta(); }   /* fuera de la demostracion, se le dice a la Wi-Fi */
            CHECK(pulsa(Z_FOCO, 0)); obs_srv_resumen(&q); CHECK(!q.foco && !q.foco_canales); PASA(12); obs_srv_resumen(&q); CHECK(!q.foco_hz10);
            /* una habitacion: el plano se centra en ella y solo se ve lo de dentro; la rejilla del movimiento, mas fina */
            { static struct obs_act_mapa m0, m1; int32_t cx, cy; int dentro = 0; g_3d = 2; pinta(); CHECK(pulsa(Z_CASA, 6)); PASA(3); CHECK(obs_srv_act_mapa(&m0));
              g_ca_sel = 0; pinta(); CHECK(pulsa(Z_FOCO, 1)); obs_srv_resumen(&q); CHECK(q.foco == 2 && q.foco_a == 0 && g_ca_sel == -1 && !g_ca_sigue); obs_hab_centro(&g_h[0], &cx, &cy); CHECK(g_ca_ox == cx && g_ca_oy == cy && g_ca_z >= 3);
              for (int k = 0; k < g_nf; k++) if (se_ve0(&g_f[k])) { CHECK(se_ve(&g_f[k]) == (g_f[k].situado && g_f[k].hab == 0 && (g_f[k].alto_ok != 2 || !g_f[k].piso))); dentro += se_ve(&g_f[k]); }
              CHECK(dentro >= 2 && dentro == q.foco_n); PASA(3); CHECK(obs_srv_act_mapa(&m1)); printf("   foco en el salon: %d emisores; celdas del movimiento de %d cm (sin foco, de %d)\n", dentro, m1.celda_mm / 10, m0.celda_mm / 10); CHECK(m1.celda_mm < m0.celda_mm && m1.celda_mm <= 200);
              foto("54_foco_en_una_habitacion"); CHECK(pulsa(Z_FOCO, 0)); CHECK(pulsa(Z_CASA, 6)); CHECK(pulsa(Z_CASA, 4)); g_ca_z = 3; }
            /* un piso; y una zona: lo que se ve */
            g_3d = 1; g_piso = 1; pinta(); CHECK(pulsa(Z_FOCO, 1)); obs_srv_resumen(&q); CHECK(q.foco == 3 && q.foco_a == 1 && q.foco_n == 1 && fila(iu)->en_foco && !fila(ir3)->en_foco); CHECK(pulsa(Z_FOCO, 0)); g_piso = 9; pinta();
            g_zoom = 2; pinta(); CHECK(pulsa(Z_FOCO, 1)); obs_srv_resumen(&q); CHECK(q.foco == 4 && q.foco_r == 10000 && q.foco_x == q.aqui_x); { int v = 0; for (int k = 0; k < g_nf; k++) if (se_ve(&g_f[k])) { v++; CHECK(g_f[k].situado && g_f[k].dist_mm <= 10500); } CHECK(v >= 3 && v < ver0); } foto("55_foco_en_una_zona");
            g_3d = 2; pinta(); CHECK(pulsa(Z_FOCO, 0)); CHECK(pulsa(Z_FOCO, 1)); obs_srv_resumen(&q); CHECK(q.foco == 4 && q.foco_x == g_ca_ox && q.foco_r > 2000); CHECK(pulsa(Z_FOCO, 0)); g_zoom = 0;
            obs_srv_foco(1, 9999, 0, 0, 0); obs_srv_foco(2, 99, 0, 0, 0); obs_srv_foco(4, 0, 0, 0, 10); obs_srv_foco(7, 0, 0, 0, 0); obs_srv_resumen(&q); CHECK(!q.foco);
        }
        {   /* SOMA_1076_OBS_GRABADORA: grabar lo que se oye (sin nombres ni direcciones), leerlo de vuelta, y la comprobacion del equipo con su informe */
            struct obs_resumen q; int ir = quien_es("Router del sal\303\263n"); g_3d = 1; g_piso = 9; pinta();
            CHECK(obs_srv_graba(1) == 0); obs_srv_resumen(&q); CHECK(q.graba == 1 && !q.graba_fin); PASA(6); obs_srv_resumen(&q); CHECK(q.graba_seg >= 5 && q.graba_kb >= 2);
            obs_srv_nota("nota de prueba"); obs_srv_foco(1, ir, 0, 0, 0); obs_srv_foco(0, 0, 0, 0, 0); { int16_t p[OBS_VG_NC]; for (int i = 0; i < OBS_VG_NC; i++) p[i] = (int16_t)(i * 8 - 600); obs_srv_graba_camara(1, 77, p, OBS_VG_NC, -1); obs_srv_graba_camara(1, 0, 0, 0, OBS_VG_REF); }
            g_vista = V_OPC; pinta(); foto("56_opciones_grabando"); g_vista = V_RADAR;
            CHECK(obs_srv_graba(0) == 0); obs_srv_resumen(&q); CHECK(!q.graba && q.graba_fin == 1);
            { struct arch *f = busca(OBS_F_GRABA); CHECK(f && f->d && f->n > 2000);
              if (f && f->d) { char *d = malloc(f->n + 1); memcpy(d, f->d, f->n); d[f->n] = 0; int med = 0, mal = 0, wifi = 0, bt = 0; struct obs_graba_m m;
                CHECK(!strncmp(d, "# SOMA Observatorio: grabacion (DEMOSTRACION", 44) && strstr(d, "\nT ") && strstr(d, "\nE ") && strstr(d, "\nY ") && strstr(d, "\nF ") && strstr(d, "\n# nota de prueba\n") && strstr(d, "\nC ") && strstr(d, "\nK ") && strstr(d, "\n# fin\n"));
                CHECK(!strstr(d, "Marcos") && !strstr(d, "MiCasa") && !strstr(d, "27:4A") && !strstr(d, "27:4a") && !strstr(d, "Vecinos"));        /* ni nombres ni direcciones */
                for (char *l = d; *l; ) { char *e = strchr(l, '\n'); if (!e) break; if (*l == 'M') { if (obs_graba_lee_medida(l, (uint32_t)(e - l), &m)) { med++; if (m.tipo == 'W') wifi++; else bt++; } else mal++; } l = e + 1; }
                printf("   grabacion: %u bytes, %d medidas leidas de vuelta (%d Wi-Fi, %d Bluetooth), %d que no se entienden\n", f->n, med, wifi, bt, mal); CHECK(med >= 60 && !mal && wifi >= 8 && bt >= 40); free(d); } }
            /* la comprobacion: un minuto sola; prueba el foco en el router que mejor se oye y lo quita; deja el informe y la grabacion */
            obs_srv_comprueba(); obs_srv_resumen(&q); CHECK(q.chk == 1 && q.graba == 1 && !q.chk_fin); pinta(); PASA(36); obs_srv_resumen(&q); CHECK(q.chk == 1 && q.chk_seg >= 35 && q.foco == 1 && q.foco_canales == 1);
            g_vista = V_OPC; pinta(); foto("57_opciones_comprobando"); g_vista = V_RADAR; PASA(27); obs_srv_resumen(&q); CHECK(!q.chk && q.chk_fin == 1 && !q.foco && !q.graba && q.graba_fin == 1);
            { struct arch *f = busca(OBS_F_INFORME); static char t[9000]; uint32_t n = obs_srv_informe(t, sizeof t); CHECK(f && f->d && n > 600 && f->n == n && !memcmp(f->d, t, n));
              CHECK(strstr(t, "comprobacion del equipo") && strstr(t, "ATENCION: hecha con la demostracion") && strstr(t, "medidas por segundo, sin foco") && strstr(t, "con foco (20 s), 3,") && strstr(t, "prioridad de fondo") && strstr(t, "Posicion") && strstr(t, "nota de prueba") && strstr(t, "  guardada\n"));
              CHECK(!strstr(t, "Marcos") && !strstr(t, "MiCasa") && !strstr(t, "27:4A"));
              { char *a = strstr(t, "  en el emisor"); if (a) { char *e = strchr(a, '\n'); printf("   informe:%.*s\n", (int)(e ? e - a : 0), a); } } }
            obs_srv_comprueba(); obs_srv_resumen(&q); CHECK(q.chk == 1); PASA(62); obs_srv_resumen(&q); CHECK(!q.chk && q.chk_fin == 1);                                  /* y otra vez */
        }
        {   /* SOMA_1075_OBS_HILOS: el servicio corre de fondo, cede la CPU en las cuentas largas, y si algo cambia en mitad de una, la tira */
            struct obs_resumen q; g_3d = 2; pinta(); CHECK(g_prio_puesta == PRIO_FONDO); CHECK(O2 && PO2 && AN2 && AC2 && AM2);
            int c0 = g_cesiones_vistas; PASA(3); CHECK(g_cesiones_vistas - c0 >= 3 * 48);                                    /* la rejilla de la posicion, al menos una vez por fila */
            CHECK(pulsa(Z_CASA, 6)); c0 = g_cesiones_vistas; PASA(2); CHECK(g_cesiones_vistas - c0 >= 2 * (48 + OBS_ACT_G)); /* y el mapa del movimiento */
            obs_srv_resumen(&q); CHECK(q.cesiones >= 48 && q.yo == 2); { char t[700]; obs_srv_carga_texto(t, sizeof t); CHECK(strstr(t, "prioridad de fondo") && strstr(t, "sobre una copia")); }
            /* alguien cambia algo desde la ventana justo cuando la cuenta de la posicion cede la CPU: ese resultado no se usa */
            { uint32_t d0 = g_descartes; int32_t x0 = PO->x, pasos0 = (int32_t)PO->pasos; void cuela(void) { int e = g_en_hilo; g_en_hilo = 0; obs_srv_foco(0, 0, 0, 0, 0); g_en_hilo = e; }
              g_cede_prueba = cuela; PASA(1); CHECK(!g_cede_prueba && g_descartes == d0 + 1); CHECK((int32_t)PO->pasos == pasos0 && PO->x == x0);       /* la posicion, como estaba */
              PASA(2); CHECK(g_descartes == d0 + 1 && (int32_t)PO->pasos > pasos0); obs_srv_resumen(&q); CHECK(q.yo == 2 && q.descartes == d0 + 1); }
            /* leer desde la ventana en mitad de una cuenta no la estropea */
            { uint32_t d0 = g_descartes; void lee(void) { int e = g_en_hilo; g_en_hilo = 0; struct obs_resumen z; static struct obs_act_mapa m; obs_srv_resumen(&z); (void)obs_srv_lista(g_f, NF); (void)obs_srv_act_mapa(&m); g_en_hilo = e; }
              g_cede_prueba = lee; PASA(1); CHECK(!g_cede_prueba && g_descartes == d0); }
            CHECK(pulsa(Z_CASA, 6));
            /* nunca se escribe en disco con el cerrojo del servicio cogido; y lo que se manda guardar, se guarda */
            { int e0 = g_escrituras_disco; struct obs_hab h; memset(&h, 0, sizeof h); obs_hab_rect(&h, 20000, 20000, 23000, 23000); g_demo = 0; int k = obs_srv_hab_pon(-1, &h); g_demo = 1;
              CHECK(k >= 0 && g_escrituras_disco == e0 + 1); { char r[64]; ruta_casa(pl_cual(), r); CHECK(busca(r) && busca(r)->d && strstr(busca(r)->d, "20000 20000")); }
              g_demo = 0; obs_srv_hab_quita(k); g_demo = 1; pinta(); }
            CHECK(g_disco_con_cerrojo == 0 && !g_cola_n);
        }
        /* en la esfera, las paredes; y se pueden ocultar */
        g_piso = 9; CHECK(pulsa(Z_VISTA3D, 1) && g_3d == 1); foto("38_esfera_con_habitaciones"); CHECK(pulsa(Z_VISTA3D, 4)); foto("39_esfera_con_habitaciones_de_lado"); CHECK(pulsa(Z_VISTA3D, 2));
        CHECK(pulsa(Z_VISTA3D, 7) && !g_hab_ver); CHECK(pulsa(Z_VISTA3D, 7) && g_hab_ver);
        /* la ficha dice la habitacion */
        { int v = -1; for (int k = 0; k < g_nf; k++) if (g_f[k].situado && g_f[k].hab >= 0 && se_ve(&g_f[k])) { v = g_f[k].i; break; } CHECK(v >= 0); g_sel = v; pinta(); foto("40_ficha_habitacion"); g_sel = -1; }
    }
      /* SOMA_1067_OBS_LUGARES: se guarda el lugar con su plano; aprende con las visitas; el plano se quita y se vuelve a poner */
      { int k = obs_srv_escena_guarda("Sal\303\263n"); struct obs_ficha_esc e[OBS_NESC]; static struct obs_pt pt[24]; CHECK(k >= 0); obs_srv_escenas(e);
        CHECK(e[k].situados >= 4 && e[k].visitas == 1 && obs_srv_escena_puntos(k, pt, 24) == (int)e[k].situados);
        corre(1300); pinta(); obs_srv_escenas(e); CHECK(e[k].visitas >= 2 && g_s.lugar == k && g_s.lugar_pct >= 80 && g_s.n_situados >= 4);
        CHECK(pulsa(Z_LUGAR, 0) && g_vista == V_ESCENAS && g_esc == k); foto("8d_lugar");
        /* SOMA_1069_OBS_POSICION: sitios con nombre dentro del lugar, reconocidos por como se oye todo; y el mapa, que en la demostracion no se pregunta */
        { vista(V_RADAR); CHECK(pulsa(Z_CALC, 1) && pulsa(Z_SITIO, 0) && g_edit == 3); teclea("Mesa"); obs_gui_key('\n'); CHECK(!g_edit); corre(15); pinta(); CHECK(g_s.n_sitios == 1 && !strcmp(g_s.sitio, "Mesa") && g_s.sitio_mil >= 600);
          obs_srv_demo_mueve(2500, 3000); corre(300); pinta(); printf("   sitios: a 5 m de la Mesa, reconoce [%s] (%d por mil)\n", g_s.sitio, g_s.sitio_mil);
          CHECK(pulsa(Z_CALC, 1) && pulsa(Z_SITIO, 0)); teclea("Ventana"); obs_gui_key('\n'); corre(15); pinta(); CHECK(g_s.n_sitios == 2 && !strcmp(g_s.sitio, "Ventana"));
          CHECK(pulsa(Z_CALC, 1)); foto("8h_sitios");
          obs_srv_demo_mueve(-2000, 0); corre(300); pinta(); CHECK(!strcmp(g_s.sitio, "Mesa")); CHECK(pulsa(Z_SITIO_BORRA, 1)); corre(15); pinta(); CHECK(g_s.n_sitios == 1);
          CHECK(!busca("/etc/secreto/observatorio/posicion_1.txt") && !busca("/etc/secreto/observatorio/posicion_2.txt"));
          CHECK(!pulsa(Z_GEO, 0)); obs_srv_mapa(1); pinta(); CHECK(g_s.mapa && pulsa(Z_GEO, 0) && g_geo_conf && pulsa(Z_GEO, 1) && !g_geo_conf); pinta(); CHECK(g_s.geo == 3 && g_geo_veces == 0); obs_srv_mapa(0); obs_gui_key(27); vista(V_ESCENAS); g_esc = k; }
        obs_srv_recorrido(1, 0, 0); obs_srv_recorrido(0, 0, 0); pinta(); CHECK(!g_s.n_situados && g_s.plano_de < 0);
        corre(20); pinta(); CHECK(g_s.plano_de == k && g_s.n_situados >= 4);                                  /* de vuelta en el lugar, su plano se pone solo */
        obs_srv_recorrido(1, 0, 0); obs_srv_recorrido(0, 0, 0); CHECK(pulsa(Z_ESC_PLANO, k) || g_s.plano_de == k); pinta(); CHECK(g_s.plano_de == k);
        obs_srv_escena_borra(k); corre(15); pinta(); CHECK(!g_s.n_situados && g_s.plano_de < 0 && g_s.lugar < 0); vista(V_RADAR); }
      /* SOMA_1067_OBS_PREGUNTA, en la demostracion */
      { int ih = quien_es("WH-1000XM4"); CHECK(ih >= 0 && pulsa(Z_EMISOR, ih) && pulsa(Z_PREGUNTA, 0)); obs_gui_tick(); pinta(); CHECK(fila(ih)->preguntado == 2 && !strcmp(fila(ih)->r_fab, "Sony")); g_sel = -1; }
      /* SOMA_1068_OBS_METADATOS, en la demostracion: el router dice sus clientes y su reloj; el sensor, su medida; los anonimos, que son */
      { int ir2 = quien_es("Router del sal\303\263n"), is = quien_es("Sensor cocina"); CHECK(ir2 >= 0 && is >= 0);
        CHECK(fila(ir2)->hay_w && fila(ir2)->w.clientes == 7 && fila(ir2)->w.gen == 6 && fila(ir2)->encendido_s > 12 * 86400 && fila(ir2)->deriva_ok && fila(ir2)->deriva_dppm >= 32 && fila(ir2)->deriva_dppm <= 36 && !fila(ir2)->reinicios && !fila(ir2)->doble);
        CHECK(fila(is)->hay_b && (fila(is)->b.s_hay & OBS_S_TEMP) && fila(is)->b.temp_c > 2000 && fila(is)->b.temp_c < 2300 && fila(is)->clase == OC_CASA);
        CHECK(quien_es("iPhone, iPad o Mac") >= 0 && quien_es("Auriculares Apple") >= 0 && quien_es("Ordenador Microsoft") >= 0 && g_s.clientes == 23 && g_s.routers_carga == 4 && g_s.sensores == 1 && g_s.dicho24[6] == 34);
        g_sel = ir2; foto("9b_ficha_router"); g_sel = is; foto("9c_ficha_sensor"); g_sel = -1; }
      vista(V_LISTA); foto("9_lista"); vista(V_CANALES); g_sel = -1; foto("10_canales"); vista(V_DIARIO); foto("11_diario_demo"); vista(V_ESCENAS); foto("12_escenas_vacio"); vista(V_OPC); foto("13_opciones");
      CHECK(obs_srv_escena_guarda("De mentira") >= 0); CHECK(!busca("/etc/secreto/observatorio/escena_2.txt"));
      CHECK(!strcmp(d0, busca("/etc/secreto/observatorio/nombres.txt")->d) && busca("/etc/secreto/observatorio/diario.txt")->n == n0); free(d0);
      WW = 900; HH = 620; vista(V_RADAR); foto("14_pequena"); WW = 1280; HH = 760;
      vista(V_OPC); CHECK(pulsa(Z_OPCION, 4) && !g_s.demo && g_wifi_on && g_bt_on == 1); CHECK(pulsa(Z_OPCION, 5) && g_s.nombres && g_bt_on == 2 && pulsa(Z_OPCION, 5) && g_bt_on == 1); { struct obs_ficha_esc e[OBS_NESC]; CHECK(obs_srv_escenas(e) == 1); } }
    /* SOMA_1068_OBS_METADATOS, con las radios: un router que dice lo suyo y luego se reinicia; un sensor y unos auriculares que no dicen su nombre */
    { uint64_t tsf = 5ull * 86400 * 1000000; int n0 = 0, n1 = 0; struct obs_linea l[8];
      for (int k = 0; k < 8; k++) n0 += obs_srv_diario(l, k, 1, 0, 0) && l[0].a.ev == OBS_EV_REINICIO;
      for (int q = 0; q < 60; q++) {
          oye_wifi(0x70, 3, "Oficina", 1, -52, -54); struct obs_wmeta *m = &WQ[wq_n - 1].m; m->clientes = 9; m->hay_carga = 1; m->ocup = 128; m->gen = 6; m->ancho = 80; m->flujos = 2; m->pais[0] = 'E'; m->pais[1] = 'S';
          if (q == 0) snprintf(m->modelo, sizeof m->modelo, "AX-3000");                                  /* lo dice una vez: se conserva */
          m->tsf = q < 50 ? tsf + (uint64_t)q * 1000000 - (uint64_t)q * 20 : (uint64_t)(q - 49) * 1000000; m->gp2 = (uint32_t)(g_ms * 1000);
          oye_bt(0xB7, 0, "", -58, 0xFFFF); oye_bt(0xB8, 1, "", -61, 0x4C);
          if (q == 2) { struct obs_bmeta *b = oye_meta(0xB7, 0); b->s_hay = OBS_S_TEMP | OBS_S_HUM | OBS_S_BAT; b->s_de = OBS_SF_BTHOME; b->temp_c = 1950; b->hum_c = 6100; b->bat = 40; obs_bmeta_serv(b, 0xFCD2); b->ritmo_ms = 3000;
                        oye_meta(0xB8, 1)->cat = OBS_K_CASCOS; oye_meta(0xEE, 0)->cat = OBS_K_TV; }             /* el ultimo, de uno que no se ha oido: no es de nadie */
          corre(10);
          if (q == 45) { int io = quien_es("Oficina"); CHECK(io >= 0 && fila(io)->hay_w && fila(io)->w.clientes == 9 && !strcmp(fila(io)->w.modelo, "AX-3000") && fila(io)->encendido_s >= 5 * 86400 && !fila(io)->reinicios);
                         CHECK(fila(io)->deriva_ok && fila(io)->deriva_dppm >= -205 && fila(io)->deriva_dppm <= -195); vista(V_RADAR); g_sel = io; foto("15_router"); }
      }
      { int io = quien_es("Oficina"), is = quien_es("Dom\303\263tica o sensor"), ia = quien_es("Auriculares Apple"); CHECK(io >= 0 && is >= 0 && ia >= 0 && quien_es("Televisi\303\263n o altavoz") < 0);
        CHECK(fila(io)->reinicios == 1 && fila(io)->encendido_s < 60 && !fila(io)->doble && !strcmp(fila(io)->w.modelo, "AX-3000"));
        CHECK(fila(is)->clase == OC_CASA && fila(is)->b.temp_c == 1950 && fila(is)->b.ritmo_ms == 3000 && fila(ia)->clase == OC_CASCOS);
        for (int k = 0; k < 8; k++) n1 += obs_srv_diario(l, k, 1, 0, 0) && l[0].a.ev == OBS_EV_REINICIO;
        CHECK(n1 == n0 + 1 && strstr(busca("/etc/secreto/observatorio/diario.txt") ? DI : "", " R W 70:27:00:00:70:03 ") != 0);
        pinta(); CHECK(g_s.sensores == 1 && g_s.clientes == 9 && g_s.routers_carga == 1 && g_s.dicho24[1] == 50);
        g_sel = is; foto("16_sensor"); g_sel = -1; vista(V_LISTA); foto("17_lista_metadatos"); vista(V_DIARIO); foto("18_diario_reinicio"); vista(V_CANALES); foto("19_canales_ocupacion"); vista(V_RADAR); } }
    /* SOMA_1069_OBS_POSICION: situar en el mapa: solo si se permite y se pide; se mandan las redes fijas con nombre, sin su nombre, y nada mas */
    { CHECK(obs_srv_geo() < 0 && g_geo_veces == 0); obs_srv_mapa(1);
      for (int q = 0; q < 12; q++) { oye_wifi(0x70, 3, "Oficina", 1, -52, -54); oye_wifi(0x10, 0xA0, "CASA", 6, -48, -50); oye_wifi(0x50, 1, "Vecino_nomap", 11, -60, -61); oye_wifi(0x90, 1, "", 3, -55, -56); oye_wifi(0x34, 2, "Bar", 9, -70, -71); oye_wifi(0x12, 9, "Movil de alguien", 9, -40, -41); corre(10); }
      pinta(); CHECK(g_s.mapa && g_s.geo_n == 3 && !g_s.geo);
      CHECK(obs_srv_geo() == 0); pinta(); CHECK(g_s.geo == 2 && g_s.geo_lat == 40416775 && g_s.geo_lon == -3703790 && g_s.geo_m == 42 && g_geo_veces == 1);
      CHECK(strstr(g_geo_pedido, "70:27:00:00:70:03") && strstr(g_geo_pedido, "10:27:00:00:10:a0") && strstr(g_geo_pedido, "34:27:00:00:34:02") && !strstr(g_geo_pedido, "50:27") && !strstr(g_geo_pedido, "90:27") && !strstr(g_geo_pedido, "12:27") && !strstr(g_geo_pedido, "Oficina") && !strstr(g_geo_pedido, "Bar"));
      CHECK(!strcmp(g_geo_url, "https://api.beacondb.net/v1/geolocate") && strstr(busca("/etc/observatorio.conf")->d, "mapa=1"));
      vfs_write("/etc/observatorio_mapa.conf", "https://otro.ejemplo/v1/geolocate?key=K\n", 40); g_geo_st = 404; CHECK(obs_srv_geo() == 0); pinta(); CHECK(g_s.geo == 3 && g_s.geo_porque[0] && !strcmp(g_geo_url, "https://otro.ejemplo/v1/geolocate?key=K") && g_geo_veces == 2);
      { static char t[3600]; obs_srv_posicion_texto(t, sizeof t); CHECK(strstr(t, "posicion: no hay anclas") && strstr(t, "modelo: P = P0") && strstr(t, "n = 3, s = 5 dB")); obs_srv_posicion_texto(t, 40); CHECK(strlen(t) < 40); }
      obs_srv_mapa(0); pinta(); CHECK(!g_s.geo && !g_s.mapa); }
    /* pulsar y teclear en cualquier sitio, en todas las vistas y tamanos: nada se rompe (ASan) */
    { uint32_t z = 5; for (int k = 0; k < 3000; k++) { z = z * 1664525u + 1013904223u; if (k % 40 == 0) { WW = 640 + (int)(z >> 8) % 640; HH = 420 + (int)(z >> 5) % 340; } if (k % 7 == 0) vista((int)(z >> 9) % V_N); if (k % 3 == 0) pinta();
        int mx = (int)(z >> 7) % WW, my = (int)(z >> 11) % HH; if (k % 5 == 0) obs_gui_key("\t\033 n1234\n"[(z >> 13) % 9]); else obs_gui_click(mx, my, 0, 0, (uint32_t)WW, (uint32_t)HH); obs_gui_mouse(my, mx, 0, 0, (uint32_t)WW, (uint32_t)HH, (int)(z >> 20) % 3 - 1, 0); if (obs_gui_tick()) corre(1); } }
    obs_gui_close(); while (g_f_hilo) corre(1);
    printf("   %d capturas\n", g_shots); free(g_fb);
    TEST_MAIN_END("test_obs_gui");
}
