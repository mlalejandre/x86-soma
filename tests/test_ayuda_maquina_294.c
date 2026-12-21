/* SOMA_294_AYUDA: prueba del anfitrion con el codigo de verdad del escritorio (src/ui/gui_ayuda.c) sobre un framebuffer en
 * memoria (tests/layhost/fbhost.c) y la fuente de verdad (src/apps/web_font.c). SOMA_490_HZ_SIN_CONSEJOS: al encender no sale
 * ni bienvenida ni consejos (ni se lee ni se escribe /etc/ayuda.conf); la ayuda completa (F1 / «Mas: la ayuda de SOMA») se dibuja
 * solo dentro de su sitio y deja el recorte como estaba, Esc y el clic solo se toman con ella a la vista, ya no tiene la casilla
 * de los consejos y sin la fuente con acentos se escribe en ASCII. Con AYUDA_PPM=prefijo guarda las imagenes (para mirarlas). */
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include "web_font.h"
#include "micrec.h"
/* SOMA_299_CI: las primitivas de fb.h que usan esta prueba y gui_ayuda.c (clang no admite llamadas sin declarar) */
void fb_set_clip(int32_t x, int32_t y, int32_t w, int32_t h);
void fb_get_clip(int32_t *x0, int32_t *y0, int32_t *x1, int32_t *y1);
void fb_fill_rect(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint32_t color);
void fb_fill_rrect_aa(int32_t x, int32_t y, int32_t w, int32_t h, int32_t r, uint32_t argb);
void fb_fill_rect_alpha(int32_t x, int32_t y, int32_t w, int32_t h, uint32_t color);
void fb_damage(int32_t x, int32_t y, int32_t w, int32_t h);   /* SOMA_937_GITHUB_VERDE: gui_ayuda.c la usa; gcc 15 no deja llamarla sin declarar (esta en stubs_fb_nada.c) */

extern uint32_t *g_fb; extern int g_fbw, g_fbh;
int g_wf182_on;                                         /* web_css.c (no se enlaza aqui) */
static int ok_n, total;
static void chk(int c, const char *que) { total++; if (c) ok_n++; else printf("FALLO: %s\n", que); }

/* ---- lo que el escritorio le da a gui_ayuda.c ---- */
static uint64_t t_now;
uint64_t timer_get_uptime_ms(void) { return t_now; }
uint32_t fb_get_width(void) { return (uint32_t)g_fbw; }
uint32_t fb_get_height(void) { return (uint32_t)g_fbh; }
void fb_reset_clip(void) { fb_set_clip(0, 0, 1 << 30, 1 << 30); }
void fb_stroke_rrect_aa(int32_t x, int32_t y, int32_t w, int32_t h, int32_t r, uint32_t argb)
{
    (void)r;
    fb_fill_rect_alpha(x, y, w, 1, argb); fb_fill_rect_alpha(x, y + h - 1, w, 1, argb);
    fb_fill_rect_alpha(x, y, 1, h, argb); fb_fill_rect_alpha(x + w - 1, y, 1, h, argb);
}
static int ascii_mal, ascii_llamadas;
void font_draw_string(uint32_t x, uint32_t y, const char *s, uint32_t c, uint32_t scale)
{
    (void)scale; ascii_llamadas++;
    for (int i = 0; s[i]; i++) { if ((unsigned char)s[i] >= 0x80) ascii_mal = 1; fb_fill_rect(x + (uint32_t)i * 8u, y, 6, 10, c); }
}
int si_text_w(const char *s, int px, int bold) { int n = (int)strlen(s); return n ? wf_width(s, (uint32_t)n, px, bold ? WF_BOLD : 0) : 0; }
void si_text(int32_t x, int32_t top, int32_t h, const char *s, int px, uint32_t rgb, int bold)
{
    int n = (int)strlen(s); if (!n) return;
    int p = wf_ui_px(px); wf_draw(x, top + (h + (p * 72) / 100) / 2, s, (uint32_t)n, px, rgb, bold ? WF_BOLD : 0, 255);
}
static char vfs_conf[64]; static int vfs_hay, vfs_escrituras;
int vfs_read(const char *p, char *b, uint32_t max)
{
    if (strcmp(p, "/etc/ayuda.conf") || !vfs_hay) return -2;
    int n = (int)strlen(vfs_conf); if ((uint32_t)n > max) n = (int)max; memcpy(b, vfs_conf, (size_t)n); return n;
}
int vfs_write(const char *p, const char *b, uint32_t n)
{
    if (strcmp(p, "/etc/ayuda.conf") || n >= sizeof vfs_conf) return -1;
    memcpy(vfs_conf, b, n); vfs_conf[n] = 0; vfs_hay = 1; vfs_escrituras++; return (int)n;
}
static char aviso_txt[400], voz_txt[400]; static int con_micro = 1;
static void her_aviso(const char *t) { snprintf(aviso_txt, sizeof aviso_txt, "%s", t); }
int voz_speak_reply(const char *t) { snprintf(voz_txt, sizeof voz_txt, "%s", t); return 0; }
void micrec_info(struct micrec_info *o) { memset(o, 0, sizeof *o); o->available = con_micro; }
int usermode_avx2_ok(void) { return 1; }
enum { APP_DESKTOP = 0, APP_NOTAS = 3 };
static int current_app, agent_global_focus = 1;
static int her_voz_shown_kind;
volatile int gui_bloqueo_activo;            /* SOMA_394_BLOQUEO: el escritorio no esta bloqueado en esta prueba */
volatile int gui_pp_activo;                 /* SOMA_406_ASISTENTE: ni el asistente abierto */
#define SOMA_SYSTEM_BAR_H 44u
static int hz_barra_arriba = 1;            /* SOMA_489_HZ_UNICO: la barra de Horizonte (horizonte_geom.h) */
#include "../src/ui/gui_ayuda.c"

/* ---- utilidades ---- */
#define FONDO 0x00123456u
static void pantalla(int w, int h) { free(g_fb); g_fbw = w; g_fbh = h; g_fb = malloc((size_t)w * (size_t)h * 4u); for (int i = 0; i < w * h; i++) g_fb[i] = FONDO; }
static void encendido(void) { her_ay_arrancada = 0; her_ay_modo_prev = 0; her_ay_repinta = 0; her_ay_dibujada = 0; her_ay_wf = -1; t_now = 1000; her_ayuda_arranque(); }
/* nada pintado fuera de r; cuantos pixeles claros (texto) dentro de la franja [y0, y1) de r */
static int fuera_intacto(struct ay_rect r)
{
    for (int y = 0; y < g_fbh; y++) for (int x = 0; x < g_fbw; x++) {
        int in = x >= r.x && y >= r.y && x <= r.x + r.w && y <= r.y + r.h;
        if (!in && g_fb[y * g_fbw + x] != FONDO) return 0;
    }
    return 1;
}
static int claros(struct ay_rect r, int y0, int y1)
{
    int n = 0;
    for (int y = r.y + y0; y < r.y + y1; y++) for (int x = r.x; x < r.x + r.w; x++) { uint32_t p = g_fb[y * g_fbw + x]; if (((p >> 16) & 255) > 160 && ((p >> 8) & 255) > 160) n++; }
    return n;
}
static void ppm(const char *suf)
{
    const char *pre = getenv("AYUDA_PPM"); if (!pre) return;
    char n[256]; snprintf(n, sizeof n, "%s%s.ppm", pre, suf);
    FILE *f = fopen(n, "wb"); if (!f) return;
    fprintf(f, "P6\n%d %d\n255\n", g_fbw, g_fbh);
    for (int i = 0; i < g_fbw * g_fbh; i++) { unsigned char c[3] = { (unsigned char)(g_fb[i] >> 16), (unsigned char)(g_fb[i] >> 8), (unsigned char)g_fb[i] }; fwrite(c, 1, 3, f); }
    fclose(f);
}

int main(void)
{
    chk(wf_init(), "hay fuente");
    pantalla(1366, 768);

    /* 1. encendido: SOMA_490_HZ_SIN_CONSEJOS: ni bienvenida ni consejos, nunca */
    vfs_hay = 1; strcpy(vfs_conf, "inicio=1\n");                    /* aunque un sistema antiguo los tuviera activados */
    encendido();
    for (int k = 0; k < 40; k++) { t_now += 500; chk(her_ayuda_tick() == 0, "nada que repintar al encender"); }
    chk(!aviso_txt[0] && !voz_txt[0] && her_ay.modo == AY_NADA, "sin bienvenida escrita ni leida y sin consejos");
    for (int i = 0; i < g_fbw * g_fbh; i++) g_fb[i] = FONDO;
    her_ayuda_draw(); chk(!her_ay_dibujada && fuera_intacto((struct ay_rect){ 0, 0, 0, 0 }), "no se dibuja nada");
    chk(vfs_escrituras == 0, "no se escribe /etc/ayuda.conf");

    /* 2. sin tarjeta, las teclas y los clics son de quien estaban */
    chk(her_ayuda_tecla('a') == 0 && her_ayuda_tecla('\r') == 0 && her_ayuda_tecla(27) == 0, "las teclas (y Esc) siguen su camino");
    chk(her_ayuda_clic(683, 700) == 0 && her_ayuda_clic(683, 384) == 0, "los clics tambien");

    /* 3. F1 / «Mas: la ayuda de SOMA»: la ayuda completa */
    her_ayuda_f1(); chk(her_ayuda_tick() == 2 && her_ay.modo == AY_TARJETA, "la abre (y se repinta lo de debajo)");
    fb_set_clip(100, 100, 300, 200);
    her_ayuda_draw();
    { int32_t a, b, c, d; fb_get_clip(&a, &b, &c, &d); chk(a == 100 && b == 100 && c == 400 && d == 300, "deja el recorte como estaba"); }
    struct ay_rect t = ay_rect_tarjeta(1366, 768, 44);
    chk(her_ay_dibujada && fuera_intacto(t), "la ayuda completa no pinta fuera de su tarjeta");
    chk((g_fb[(t.y + t.h / 2) * g_fbw + t.x + 6] & 0xFFFFFFu) == 0x000B1220u, "fondo opaco (se puede volver a dibujar encima sin mezclarse)");
    { int filas = 1; for (int i = 0; i < AY_NFILAS; i++) if (claros(t, AY_TAR_CAB + i * AY_FILA_H + 4, AY_TAR_CAB + i * AY_FILA_H + 26) < 150) filas = 0; chk(filas, "las 8 filas tienen texto"); }
    { struct ay_rect in = ay_rect_pie(t); in.w = 320; int casilla = 0;
      for (int y = in.y + 6; y < in.y + 24; y++) for (int x = in.x + 2; x < in.x + 20; x++) if ((g_fb[y * g_fbw + x] & 0xFFFFFFu) != 0x000B1220u) casilla = 1;
      chk(!casilla && claros(in, 0, in.h) == 0, "sin la casilla «Mostrar estos consejos al iniciar»");
      chk(her_ayuda_clic(in.x + 8, in.y + 12) == 1 && her_ay.modo == AY_TARJETA && vfs_escrituras == 0, "un clic donde estaba la casilla no cambia nada"); }
    ppm("_f1");
    chk(her_ayuda_tick() == 0, "abierta y quieta: nada que hacer");
    chk(her_ayuda_tecla('h') == 0 && her_ay.modo == AY_TARJETA, "con la ayuda abierta se puede seguir escribiendo");
    chk(her_ayuda_clic(t.x + t.w / 2, t.y + 100) == 1 && her_ay.modo == AY_TARJETA, "un clic dentro de la ayuda no la cierra ni atraviesa");
    chk(her_ayuda_clic(t.x - 5, t.y + 5) == 0, "un clic fuera sigue su camino");
    chk(her_ayuda_tecla(27) == 1 && her_ay.modo == AY_NADA, "Esc la cierra");
    chk(her_ayuda_tick() == 2, "repintar lo que tapaba");
    her_ayuda_f1(); her_ayuda_tick(); her_ayuda_draw();
    { struct ay_rect x = ay_rect_x(t); chk(her_ayuda_clic(x.x + 4, x.y + 4) == 1 && her_ay.modo == AY_NADA, "la X la cierra (y el clic no atraviesa)"); }
    her_ayuda_tick();
    current_app = APP_NOTAS; agent_global_focus = 0; her_ayuda_f1(); her_ayuda_tick();
    chk(her_ayuda_tecla(27) == 1 && her_ay.modo == AY_NADA, "con una aplicacion delante, Esc tambien la cierra");
    current_app = APP_DESKTOP; agent_global_focus = 1; her_ayuda_tick();

    /* 4. sin la fuente con acentos */
    for (int i = 0; i < g_fbw * g_fbh; i++) g_fb[i] = FONDO;
    her_ayuda_f1(); her_ayuda_tick(); her_ay_wf = 0; ascii_mal = 0; ascii_llamadas = 0; her_ayuda_draw();
    chk(ascii_llamadas > 10 && !ascii_mal, "sin la fuente: todo en ASCII (sin bytes de acentos)");
    ppm("_ascii");
    her_ayuda_tecla(27); her_ayuda_tick();

    /* 5. pantallas pequenas y grandes */
    static const int P[][2] = { {640, 400}, {800, 600}, {1920, 1080}, {3840, 2160} };
    int bien = 1;
    for (int k = 0; k < 4; k++) {
        pantalla(P[k][0], P[k][1]); encendido(); her_ay_wf = -1;
        her_ayuda_draw(); if (her_ay_dibujada) bien = 0;
        her_ayuda_f1(); her_ayuda_tick(); her_ayuda_draw(); if (!her_ay_dibujada || !fuera_intacto(ay_rect_tarjeta((uint32_t)P[k][0], (uint32_t)P[k][1], 44))) bien = 0;
        if (k == 0) ppm("_640");
        her_ayuda_tecla(27); her_ayuda_tick();
    }
    chk(bien, "de 640x400 a 3840x2160: la ayuda cabe y no pinta fuera");

    {   /* SOMA_481_HZ_CORRIGE; SOMA_489_HZ_UNICO; SOMA_491_LIMPIEZA: las filas (ayuda.h) hablan del panel de SOMA */
        chk(strstr(ay_filas[0].texto, "panel de SOMA") != 0, "la tecla Windows abre el panel de SOMA");
        chk(strstr(ay_filas[4].texto, "\342\226\241") == 0 && strcmp(ay_filas[4].tecla, "Botones") == 0, "sin el cuadrado que la fuente no tiene");
    }
    printf("== test_ayuda_maquina_294: %d/%d\n", ok_n, total);
    free(g_fb);
    return ok_n == total ? 0 : 1;
}
