/* SOMA_451_PARTITURAS: la aplicacion Partituras pintada en el anfitrion (framebuffer y fuente de verdad) con el hilo de sonido en
 * un pthread: escribir con el teclado (letras, figuras, puntillo, silencio, acordes, alteraciones, ligaduras, tresillos), con el
 * raton (modo escritura), deshacer, menus, letra, cifrado, dinamicas, tablatura, transportar, extraer partes, guardar y abrir
 * .spt / MIDI / MusicXML, reproducir (el reloj avanza) y grabar en tiempo real con el teclado del ordenador como piano.
 *   ./build/tests/test_partitura_gui_451 [CARPETA]   (con carpeta: capturas PNG) */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <pthread.h>
#include <time.h>
#include <unistd.h>
#include <sched.h>
#include "png_enc.h"
void *hj_alloc(uint32_t n) { return malloc(n ? n : 1); }
void *kmalloc(size_t n) { return malloc(n ? n : 1); }
void kfree(void *p) { free(p); }
uint64_t web_now_ms(void) { return 0; }
void web_yield(void) { }
uint32_t web_stack_left(void) { return 1 << 20; }
uint64_t timer_get_uptime_ms(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (uint64_t)t.tv_sec * 1000u + (uint64_t)t.tv_nsec / 1000000u; }
static int g_ctrl, g_shift;
int keyboard_ctrl_held(void) { return g_ctrl; }
int keyboard_shift_held(void) { return g_shift; }
int keyboard_last_mods(void) { return (g_ctrl ? 1 : 0) | (g_shift ? 2 : 0); }
static volatile uint8_t g_teclas[256];
int teclado_pulsada(uint8_t c) { return g_teclas[c]; }
static char g_clip[4096];
const char *clip_text(uint32_t *n) { *n = (uint32_t)strlen(g_clip); return g_clip; }
int clip_set_text(const char *t, uint32_t n) { if (!n) n = (uint32_t)strlen(t); if (n > sizeof g_clip - 1) n = sizeof g_clip - 1; memcpy(g_clip, t, n); g_clip[n] = 0; return 0; }
uint32_t clip_seq(void) { return 1; }
int clip_kind(void) { return 1; }
int g_wf182_on = 1;
int acceso_carpeta(int tipo, char *out, uint32_t cap) { (void)tipo; snprintf(out, cap, "/usuario/Documentos"); return 0; }
#define NF 32
static struct { char nom[200]; char *d; uint32_t n; } FS[NF]; static int nf;
static int busca_f(const char *s) { for (int i = 0; i < nf; i++) if (!strcmp(FS[i].nom, s)) return i; return -1; }
int vfs_write(const char *name, const char *data, uint32_t len) { int i = busca_f(name); if (i < 0) { if (nf >= NF) return -1; i = nf++; snprintf(FS[i].nom, sizeof FS[i].nom, "%s", name); } else free(FS[i].d); FS[i].d = malloc(len + 1); memcpy(FS[i].d, data, len); FS[i].d[len] = 0; FS[i].n = len; return (int)len; }
char *vfs_read_alloc(const char *name, uint32_t *len) { int i = busca_f(name); if (i < 0) return 0; char *b = malloc(FS[i].n + 1); memcpy(b, FS[i].d, FS[i].n + 1); *len = FS[i].n; return b; }
int vfs_size(const char *name) { int i = busca_f(name); return i < 0 ? -1 : (int)FS[i].n; }
int vfs_format_list_ext(int all, const char *dir, char *out, uint32_t max)
{
    (void)all; out[0] = 0; size_t L = strlen(dir);
    for (int i = 0; i < nf; i++) if (!strncmp(FS[i].nom, dir, L) && FS[i].nom[L] == '/') { if (out[0]) strncat(out, ", ", max - strlen(out) - 1); strncat(out, FS[i].nom, max - strlen(out) - 1); }
    return (int)strlen(out);
}
struct tcb; typedef void (*thread_func_t)(void *);
struct arranque { thread_func_t f; void *a; };
static void *pt_arranca(void *p) { struct arranque q = *(struct arranque *)p; free(p); q.f(q.a); return 0; }
static pthread_t g_th; static int g_hilos;
struct tcb *thread_create(const char *name, thread_func_t f, void *a) { (void)name; struct arranque *q = malloc(sizeof *q); q->f = f; q->a = a; if (pthread_create(&g_th, 0, pt_arranca, q)) return 0; g_hilos++; return (struct tcb *)1; }
void thread_sleep(uint32_t ms) { usleep(ms * 1000u); }
void thread_yield(void) { sched_yield(); }
static int g_audio_abierto; static uint64_t g_audio_bytes; static int g_audio_pico;
int audio_sys_available(void) { return 1; }
int audio_sys_open(uint32_t r, uint32_t o) { (void)o; if (r != 48000) return -22; g_audio_abierto = 1; return 0; }
static uint64_t g_t_audio0;
int audio_sys_write(const void *p, uint32_t n) { const int16_t *s = p; for (uint32_t i = 0; i < n / 2; i++) { int v = s[i] < 0 ? -s[i] : s[i]; if (v > g_audio_pico) g_audio_pico = v; } if (!g_t_audio0) g_t_audio0 = timer_get_uptime_ms(); g_audio_bytes += n; return (int)n; }
int audio_sys_status(uint64_t o[3]) {                                     /* una FIFO de 64 KiB que se vacia al ritmo de 48 kHz */
    uint64_t sonado = g_t_audio0 ? (timer_get_uptime_ms() - g_t_audio0) * 192u : 0, cola = g_audio_bytes > sonado ? g_audio_bytes - sonado : 0;
    if (cola > 65536) cola = 65536;
    o[0] = 65536 - cola; o[1] = 0; o[2] = 0; return 0; }
uint32_t audio_sys_fifo_bytes(void) { return 65536; }
void audio_sys_close(int d) { (void)d; g_audio_abierto = 0; g_t_audio0 = 0; g_audio_bytes = 0; }

extern uint32_t *g_fb; extern int g_fbw, g_fbh;
void fb_get_clip(int32_t *x0, int32_t *y0, int32_t *x1, int32_t *y1);
void fb_set_clip(int32_t x, int32_t y, int32_t w, int32_t h);
void fb_fill_rect_alpha(int32_t x, int32_t y, int32_t w, int32_t h, uint32_t color);
void fb_fill_rrect_aa(int32_t x, int32_t y, int32_t w, int32_t h, int32_t r, uint32_t argb);
void fb_reset_clip(void) { fb_set_clip(0, 0, 1 << 30, 1 << 30); }
void fb_fill_rounded_rect(int32_t x, int32_t y, int32_t w, int32_t h, int32_t r, uint32_t c) { fb_fill_rrect_aa(x, y, w, h, r, 0xFF000000u | c); }
void fb_stroke_rrect_aa(int32_t x, int32_t y, int32_t w, int32_t h, int32_t r, uint32_t argb) { (void)r; fb_fill_rect_alpha(x, y, w, 1, argb); fb_fill_rect_alpha(x, y + h - 1, w, 1, argb); fb_fill_rect_alpha(x, y, 1, h, argb); fb_fill_rect_alpha(x + w - 1, y, 1, h, argb); }
/* linea con grosor y antialias (por distancia al segmento), como la del nucleo */
void fb_line_aa(int32_t x0, int32_t y0, int32_t x1, int32_t y1, int32_t w16, uint32_t col)
{
    double ax = x0 / 16.0, ay = y0 / 16.0, bx = x1 / 16.0, by = y1 / 16.0, r = w16 / 32.0; if (r < 0.5) r = 0.5;
    int minx = (int)(ax < bx ? ax : bx) - (int)r - 2, maxx = (int)(ax > bx ? ax : bx) + (int)r + 2, miny = (int)(ay < by ? ay : by) - (int)r - 2, maxy = (int)(ay > by ? ay : by) + (int)r + 2;
    double dx = bx - ax, dy = by - ay, L2 = dx * dx + dy * dy;
    for (int y = miny; y <= maxy; y++) for (int x = minx; x <= maxx; x++) {
        double px = x + 0.5, py = y + 0.5, t = L2 > 0 ? ((px - ax) * dx + (py - ay) * dy) / L2 : 0; if (t < 0) t = 0; if (t > 1) t = 1;
        double qx = ax + t * dx - px, qy = ay + t * dy - py, d = qx * qx + qy * qy;
        double cov = r + 0.5 - __builtin_sqrt(d); if (cov <= 0) continue; if (cov > 1) cov = 1;
        fb_fill_rect_alpha(x, y, 1, 1, ((uint32_t)(cov * ((col >> 24) & 255)) << 24) | (col & 0xFFFFFF));
    }
}
void font_draw_string(uint32_t x, uint32_t y, const char *s, uint32_t c, int sc) { (void)x; (void)y; (void)s; (void)c; (void)sc; }
void fb_draw_glyph8(int32_t x, int32_t y, const uint8_t *g, uint32_t fg, int sc) { (void)x; (void)y; (void)g; (void)fg; (void)sc; }

#include "../src/apps/partitura_gui.c"
void selector_prueba_pon(struct selector *s, const char *ruta);   /* SOMA_926_SELECTOR: tests/stubs_selector.c (elegir en el cuadro) */
/* SOMA_463_PARTITURA_IA: un modelo falso que tarda un poco y contesta con charla alrededor */
static char g_ia_pet[8192]; static int g_ia_mal;
static int ia_falsa(const char *sis, const char *pet, char *r, uint32_t cap)
{
    (void)sis; if (!strncmp(pet, "Lo que pide ", 12)) snprintf(g_ia_pet, sizeof g_ia_pet, "%s", pet); usleep(600000);   /* la primera, no la de corregir */
    if (g_ia_mal) { snprintf(r, cap, "error de red"); return 0; }
    snprintf(r, cap, "Aqu\303\255 la tienes:\n```\nX:1\nT:Allegro en do\nM:3/4\nL:1/8\nQ:1/4=132\nK:C\nV:1 clef=treble name=\"Melod\303\255a\"\nV:2 clef=bass name=\"Bajo\"\n"
        "V:1\n\"C\"E2 G2 c2 | \"G\"B4 d2 | \"C\"c2 e2 g2 | \"G7\"f4 d2 |\n\"C\"e2 c2 G2 | \"F\"A2 c2 f2 | \"G\"d4 B2 | \"C\"c6 |\n\"Am\"e2 a2 e2 | \"Dm\"f2 d2 A2 | \"G7\"G2 B2 d2 | \"C\"c6 |]\n"
        "V:2\nC,6 | G,,6 | C,6 | G,,6 | C,6 | F,,6 | G,,6 | C,6 | A,,6 | D,6 | G,,6 | C,6 |]\n```\nNOTA: Una melod\303\255a alegre con su bajo.\n");
    return 1;
}

static int fails, checks;
#define CK(c, ...) do { checks++; if (!(c)) { fails++; printf("FALLO %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)
static const char *g_cap; static int g_shots;
#define WW 1280
#define HH 800
static void pinta(void) { for (int i = 0; i < g_fbw * g_fbh; i++) g_fb[i] = 0; partitura_gui_render(0, 0, WW, HH, 1); }
static void foto(const char *nombre)
{
    if (!g_cap) return;
    pinta();
    size_t cap = (size_t)g_fbw * g_fbh * 4 + 4096; uint8_t *out = malloc(cap); void *wk = malloc(png_work_size(g_fbw, g_fbh));
    size_t k = png_encode_rgb(g_fb, g_fbw, g_fbh, out, cap, wk);
    char r[300]; snprintf(r, sizeof r, "%s/%s.png", g_cap, nombre); FILE *f = fopen(r, "wb"); if (f) { fwrite(out, 1, k, f); fclose(f); g_shots++; }
    free(out); free(wk);
}
static void teclea(const char *s) { for (; *s; s++) { g_shift = *s >= 'A' && *s <= 'Z'; partitura_gui_key(*s); } g_shift = 0; }
static void tecla(int c) { partitura_gui_key((char)c); }
static int midi_de(int m, int s, int i, int k) { struct pt_fig *f = F(m, s, i); return f && k < f->nn ? pt_midi(&f->n[k]) : -1; }
static int clic_zona(int tipo, int v) { pinta(); for (int i = 0; i < g_nz; i++) if (g_z[i].tipo == tipo && g_z[i].v == v) { partitura_gui_click(g_z[i].x + g_z[i].w / 2, g_z[i].y + g_z[i].h / 2, 0, 0, WW, HH); return 1; } return 0; }
static int menu(int k, int a) { if (!clic_zona(H_MENU, k)) return 0; return clic_zona(H_ITEM, a); }
static void espera(int ms) { usleep((useconds_t)ms * 1000u); }

int main(int argc, char **argv)
{
    g_cap = argc > 1 ? argv[1] : 0;
    g_fbw = WW; g_fbh = HH; g_fb = calloc((size_t)WW * HH, 4);
    partitura_gui_init();
    CK(g_hay && g_P.np == 2 && g_P.p[1].clave == PT_FA && g_P.nc == 16, "partitura de piano nueva: %d pentagramas, %u compases", g_P.np, g_P.nc);
    foto("01_vacia");

    /* --- escribir con el teclado: do re mi fa (negras), sol blanca, corcheas, puntillo, silencio, acorde --- */
    teclea("cdef");
    CK(midi_de(0, 0, 0, 0) == 72 && midi_de(0, 0, 1, 0) == 74 && midi_de(0, 0, 3, 0) == 77, "negras do5 re mi fa: %d %d %d", midi_de(0, 0, 0, 0), midi_de(0, 0, 1, 0), midi_de(0, 0, 3, 0));
    CK(g_m == 1 && g_t == 0, "el cursor pasa al compas 2 (%d, %u)", g_m, g_t);
    teclea("6g"); teclea("5"); tecla('.'); teclea("e"); tecla('.'); teclea("4d");
    CK(F(1, 0, 0)->fig == PT_FIG_BLANCA && F(1, 0, 1)->puntos == 1 && F(1, 0, 2)->fig == PT_FIG_CORCHEA, "blanca, negra con puntillo y corchea");
    teclea("cdefgabc");
    CK(g_P.c[2].ne[0] == 8 && midi_de(2, 0, 7, 0) == 84, "ocho corcheas hasta do6 (%d figuras, %d)", g_P.c[2].ne[0], midi_de(2, 0, 7, 0));
    teclea("5c"); teclea("EG");
    CK(F(3, 0, 0)->nn == 3 && midi_de(3, 0, 0, 1) == 88 && midi_de(3, 0, 0, 2) == 91, "acorde do mi sol con Mayus (%d notas: %d %d)", F(3, 0, 0)->nn, midi_de(3, 0, 0, 1), midi_de(3, 0, 0, 2));
    tecla('0'); teclea("f"); tecla('+');
    CK(F(3, 0, 1)->nn == 0 && F(3, 0, 2)->n[0].alt == 1, "silencio y fa sostenido");
    teclea("g"); tecla('t');
    CK(F(3, 0, 3)->n[0].liga == 1 && midi_de(4, 0, 0, 0) == midi_de(3, 0, 3, 0), "T: nota igual ligada (cruza la barra)");
    /* tresillos y semicorcheas */
    teclea("4"); accion(A_TRES); teclea("abc"); accion(A_TRES); teclea("3defgfedc");
    CK(F(4, 0, 1)->tres && F(4, 0, 3)->tres && F(4, 0, 4)->fig == PT_FIG_SEMICORCHEA, "tresillo de corcheas y semicorcheas");
    /* flechas: altura y octava */
    struct pt_fig *f = sel(); int antes = f ? pt_midi(&f->n[0]) : -1;
    tecla(16); f = sel(); CK(f && pt_midi(&f->n[0]) == antes + 1, "flecha arriba: un semitono");
    g_ctrl = 1; tecla(14); g_ctrl = 0; f = sel(); CK(f && pt_midi(&f->n[0]) == antes - 11, "Ctrl+abajo: una octava");
    /* deshacer y rehacer */
    g_ctrl = 1; tecla(26); g_ctrl = 0; f = sel(); CK(f && pt_midi(&f->n[0]) == antes + 1, "Ctrl+Z deshace la octava");
    g_ctrl = 1; tecla(25); g_ctrl = 0; f = sel(); CK(f && pt_midi(&f->n[0]) == antes - 11, "Ctrl+Y la rehace");
    /* dinamicas, articulaciones, letra y cifrado */
    elige(0, 0, 0); dinamica(3); art(PT_ART_ACENTO);
    accion(A_LETRA); CK(g_barra == BA_LETRA, "barra de letra");
    teclea("Can"); tecla(13); teclea("ta"); tecla(13); teclea("mos"); tecla(13); tecla(27);
    CK(!strcmp(F(0, 0, 0)->letra, "Can") && !strcmp(F(0, 0, 1)->letra, "ta") && !strcmp(F(0, 0, 2)->letra, "mos"), "la letra sigue de nota en nota");
    elige(0, 0, 0); accion(A_CIFRA); teclea("C"); tecla(13); tecla(27);
    elige(1, 0, 0); accion(A_CIFRA); teclea("G7"); tecla(13); tecla(27);
    CK(!strcmp(F(0, 0, 0)->cifra, "C") && !strcmp(F(1, 0, 0)->cifra, "G7"), "cifrado");
    elige(4, 0, 0); art(PT_ART_CALDERON); CK(F(4, 0, 0)->art & PT_ART_CALDERON, "calderon");
    /* el bajo con el raton: modo escritura, clic en el pentagrama de abajo */
    pinta();
    g_s = 1; g_m = 0; g_t = 0; g_fig = PT_FIG_BLANCA; g_pun = 0; g_tres = 0;
    { int k = g_msis[0]; int32_t yt = g_oy + g_sis[k].y + g_off[1]; int32_t x = g_ox + g_mx[0] + g_sx[g_m0s[0]];
      partitura_gui_click(x, Yp(yt, 1, g_sp), 0, 0, WW, HH);                 /* primer espacio de la clave de fa: la2 */
      CK(midi_de(0, 1, 0, 0) == 45, "clic en el primer espacio en clave de fa: la2 (%d)", midi_de(0, 1, 0, 0));
      int32_t x2 = g_ox + g_mx[0] + g_sx[g_m0s[0] + 2]; partitura_gui_click(x2, Yp(yt, 4, g_sp), 0, 0, WW, HH);
      CK(midi_de(0, 1, 1, 0) == 50, "clic en la tercera linea: re3 (%d)", midi_de(0, 1, 1, 0)); }
    g_m = 1; g_t = 0; g_s = 1; g_fig = PT_FIG_REDONDA; teclea("g"); g_fig = PT_FIG_NEGRA; teclea("cegc");
    pt_pon_compas(&g_P, 6, 3, 4); pt_pon_armadura(&g_P, 6, 2); cambio();
    g_m = 6; g_t = 0; g_s = 0; teclea("4fgabcdefgab");
    CK(F(6, 0, 0)->n[0].alt == 1, "con dos sostenidos el fa ya es sostenido");
    g_P.c[7].rep_ini = 1; g_P.c[8].rep_fin = 2;
    s_cpy(g_P.titulo, "Prueba de grabado", 64); s_cpy(g_P.autor, "SOMA", 48); cambio();
    elige(2, 0, 3);
    foto("02_escrita");
    /* las figuras se pintan en orden y dentro del papel */
    pinta();
    CK(g_ns >= 2, "varios sistemas (%d)", g_ns);
    { int ok = 1; for (uint32_t m = 0; m + 1 < g_P.nc; m++) if (g_msis[m] == g_msis[m + 1] && g_mx[m] + g_mw[m] != g_mx[m + 1]) ok = 0; CK(ok, "los compases de un sistema van seguidos"); }
    { int ok = 1; for (uint32_t m = 0; m < g_P.nc; m++) for (int q = g_m0s[m]; q + 1 < g_m0s[m + 1]; q++) if (g_sx[q] >= g_sx[q + 1]) ok = 0; CK(ok, "los huecos de cada compas van de izquierda a derecha"); }
    /* menus */
    clic_zona(H_MENU, 2); foto("03_menu_notas"); pinta(); CK(g_menu == 2 && g_nmi > 20, "menu Notas abierto"); tecla(27);
    menu(5, A_CPS0 + 4); pinta(); CK(g_P.cps == 4 && g_sis[0].m1 - g_sis[0].m0 == 4, "4 compases por sistema");
    menu(4, A_ARM0 + 7 - 3); CK(g_P.c[g_sm >= 0 ? g_sm : g_m].arm == -3, "armadura de tres bemoles");
    deshace(0);
    /* tablatura de guitarra y percusion */
    menu(6, A_ADD0 + 21); CK(g_P.np == 3 && g_P.p[2].programa == 26, "anade guitarra electrica");
    g_s = 2; accion(A_TAB); CK(g_P.p[2].tab, "con tablatura");
    g_m = 0; g_t = 0; teclea("5cegcegcegce");
    menu(6, A_ADD0 + 23); CK(g_P.np == 4 && g_P.p[3].perc, "anade bateria");
    g_s = 3; g_m = 0; g_t = 0; teclea("4fgcgfgcg");
    CK(pt_bat_sonido(midi_de(0, 3, 0, 0)) == 36 && pt_bat_sonido(midi_de(0, 3, 2, 0)) == 38 && pt_bat_sonido(midi_de(0, 3, 1, 0)) == 43, "bateria: fa bombo, do caja, sol tom (%d %d %d)", midi_de(0, 3, 0, 0), midi_de(0, 3, 1, 0), midi_de(0, 3, 2, 0));
    g_P.cps = 0; cambio();
    foto("04_cuatro_pentagramas");
    /* ver solo una parte y extraerla */
    menu(6, A_VER0 + 2); pinta(); CK(g_solo == 2 && g_nvs == 1, "solo la guitarra");
    foto("05_parte_guitarra");
    accion(A_VER_TODO);
    g_s = 2; accion(A_EXP_PARTE);
    { int i = busca_f("/usuario/Documentos/Prueba de grabado (Guitarra el\303\251ctrica).spt"); CK(i >= 0, "parte exportada (%s)", g_msg);
      if (i >= 0) { struct pt_part Q; memset(&Q, 0, sizeof Q); CK(pt_carga(&Q, FS[i].d, FS[i].n) == 0 && Q.np == 1 && Q.p[0].tab, "la parte tiene un pentagrama con tablatura"); pt_libera(&Q); } }
    /* guardar, MIDI, MusicXML y abrir */
    accion(A_GUARDAR); CK(selector_activo(&g_sel) && g_sel.modo == SEL_GUARDAR && !strcmp(g_sel.carpeta, "/usuario/Documentos") && !strcmp(g_sel.nombre, "Prueba de grabado.spt"), "guardar: el cuadro comun propone %s/%s (SOMA_926)", g_sel.carpeta, g_sel.nombre);
    tecla(13); CK(!selector_activo(&g_sel) && busca_f("/usuario/Documentos/Prueba de grabado.spt") >= 0 && !g_cambiada, "guardado .spt");
    {   /* SOMA_483_HZ_DATOS: otra partitura nueva con el mismo titulo no pisa la guardada */
        char guarda_ruta[sizeof g_ruta]; memcpy(guarda_ruta, g_ruta, sizeof g_ruta); g_ruta[0] = 0;
        char r2[200]; ruta_por_defecto(r2, sizeof r2, ".spt");
        CK(!strcmp(r2, "/usuario/Documentos/Prueba de grabado 2.spt"), "una nueva con el mismo titulo: %s", r2);
        memcpy(g_ruta, guarda_ruta, sizeof g_ruta); }
    accion(A_EXP_MIDI); tecla(13); accion(A_EXP_XML); tecla(13);
    CK(busca_f("/usuario/Documentos/Prueba de grabado.mid") >= 0 && busca_f("/usuario/Documentos/Prueba de grabado.musicxml") >= 0, "exportados MIDI y MusicXML");
    char *antes_txt = malloc(400000); int na = pt_guarda(&g_P, antes_txt, 400000);
    accion(A_NV_GUIT); CK(g_P.np == 1 && g_P.p[0].tab, "nueva de guitarra");
    accion(A_ABRIR); CK(selector_activo(&g_sel) && g_sel.modo == SEL_ABRIR && sel_ext_vale("a.spt", g_sel.ext, g_sel.next) && sel_ext_vale("a.mid", g_sel.ext, g_sel.next) && sel_ext_vale("a.musicxml", g_sel.ext, g_sel.next), "abrir: el cuadro comun, con partituras, MIDI y MusicXML (SOMA_926)");
    selector_prueba_pon(&g_sel, "/usuario/Documentos/Prueba de grabado.spt"); tecla(13);
    { char *b = malloc(400000); int nb = pt_guarda(&g_P, b, 400000); CK(nb == na && !memcmp(b, antes_txt, (size_t)na), "lo abierto es lo guardado"); free(b); }
    CK(abre_archivo("/usuario/Documentos/Prueba de grabado.mid") == 0 && g_P.np == 4 && !strcmp(g_ruta, "/usuario/Documentos/Prueba de grabado.spt"), "MIDI importado (%s)", g_msg);
    CK(abre_archivo("/usuario/Documentos/Prueba de grabado.musicxml") == 0 && g_P.np == 4, "MusicXML importado (%s)", g_msg);
    CK(!strcmp(F(0, 0, 0)->cifra, "C") && !strcmp(F(1, 0, 0)->cifra, "G7") && F(0, 0, 0)->din == 3 && (F(0, 0, 0)->art & PT_ART_ACENTO) && (F(4, 0, 0)->art & PT_ART_CALDERON), "MusicXML: cifrado, dinamica y articulaciones (%s %s %d %d)", F(0, 0, 0)->cifra, F(1, 0, 0)->cifra, F(0, 0, 0)->din, F(0, 0, 0)->art);
    foto("06_musicxml_importado");
    CK(abre_archivo("/usuario/Documentos/Prueba de grabado.spt") == 0, "abre .spt");
    /* transportar */
    int m0 = midi_de(0, 0, 0, 0); menu(5, A_TRANSP0 + 2); CK(midi_de(0, 0, 0, 0) == m0 + 2 && g_P.c[0].arm == 2, "transportado un tono: re mayor (%d, armadura %d)", midi_de(0, 0, 0, 0), g_P.c[0].arm);
    CK(pt_bat_sonido(midi_de(0, 3, 0, 0)) == 36, "la bateria no se transporta");
    CK(!strcmp(F(0, 0, 0)->cifra, "D") && !strcmp(F(1, 0, 0)->cifra, "A7"), "el cifrado se transporta (%s %s)", F(0, 0, 0)->cifra, F(1, 0, 0)->cifra);
    /* zoom */
    accion(A_ZOOM_MAS); accion(A_ZOOM_MAS); foto("07_zoom"); accion(A_ZOOM_MENOS); accion(A_ZOOM_MENOS);
    free(antes_txt);

    /* --- reproducir (el hilo de verdad, con una FIFO de audio que suena a 48 kHz) --- */
    pt_pon_tempo(&g_P, 0, 240); cambio(); g_sm = -1; g_m = 0;
    tecla(' ');
    CK(g_modo == 1 && g_nev > 20, "reproduciendo (%d eventos)", g_nev);
    espera(700); partitura_gui_tick();
    { int m; uint32_t t; int ok = posicion_sonando(&m, &t); CK(g_pos_ms > 300 && g_pos_ms < 1000 && ok && m == 0 && g_evi > 0, "avanza: %u ms, compas %d, evento %d", g_pos_ms, m, g_evi); }
    CK(g_audio_abierto && g_audio_pico > 1000, "suena (pico %d)", g_audio_pico);
    foto("08_reproduciendo");
    espera(600); { int m; uint32_t t; CK(posicion_sonando(&m, &t) && m == 1, "segundo compas a los 1,3 s a 240 (%d)", m); }
    tecla(' '); CK(g_modo == 0, "Espacio para");
    /* repeticiones: compas 8 empieza la repeticion, el 9 vuelve: se oyen 7 8 9 8 9 10 */
    marcas(0, 0); { int ok = 0; for (int k = 0; k + 4 < g_nmord; k++) if (g_mord[k] == 7 && g_mord[k + 1] == 8 && g_mord[k + 2] == 7 && g_mord[k + 3] == 8 && g_mord[k + 4] == 9) ok = 1; CK(ok, "las repeticiones se tocan dos veces"); }

    /* --- grabar en tiempo real: compas de cuenta y luego do (negra) mi (negra) sol (blanca) --- */
    accion(A_NV_PIANO); pt_pon_tempo(&g_P, 0, 120); cambio(); g_s = 0; g_m = 0; g_sm = -1; g_cuant = PT_FIG_CORCHEA;
    tecla('r'); CK(g_modo == 2, "grabando");
    uint64_t t0 = timer_get_uptime_ms();
    while (timer_get_uptime_ms() - t0 < 2000 + 30) espera(2);             /* un compas de cuenta a 120: 2 s (+ la cola de audio) */
    g_teclas[0x1E] = 1; espera(450); g_teclas[0x1E] = 0; espera(50);       /* A = do */
    g_teclas[0x20] = 1; espera(450); g_teclas[0x20] = 0; espera(50);       /* D = mi */
    g_teclas[0x22] = 1; espera(950); g_teclas[0x22] = 0; espera(30);       /* G = sol */
    tecla(' ');
    CK(g_modo == 0 && g_rec_hecho, "grabacion parada (%d toques)", g_ntq);
    partitura_gui_tick();
    { int n0 = midi_de(0, 0, 0, 0), n1 = midi_de(0, 0, 1, 0), n2 = midi_de(0, 0, 2, 0);
      CK(n0 == 60 && n1 == 64 && n2 == 67, "grabado do mi sol (%d %d %d)", n0, n1, n2);
      CK(F(0, 0, 0) && F(0, 0, 0)->fig == PT_FIG_NEGRA && F(0, 0, 2) && F(0, 0, 2)->fig == PT_FIG_BLANCA, "negra, negra y blanca (%d %d)", F(0, 0, 0) ? F(0, 0, 0)->fig : -1, F(0, 0, 2) ? F(0, 0, 2)->fig : -1); }
    foto("09_grabado");
    /* la orden */
    char out[1024]; partitura_cmd("", out, sizeof out);
    CK(strstr(out, "16 compases") && strstr(out, "Uso: partitura"), "partitura: %s", out);
    partitura_cmd("nueva coro", out, sizeof out); CK(g_P.np == 4 && g_P.p[3].clave == PT_FA && g_P.p[2].clave == PT_SOL8, "partitura nueva coro");
    foto("10_coro");
    g_vivo = 0; if (g_hilos) pthread_join(g_th, 0);

    /* --- SOMA_463_PARTITURA_IA: pedirle musica a la IA (con un modelo falso que tarda un poco) --- */
    pt_ia_modelo = ia_falsa;
    tecla('i'); CK(g_barra == BA_IA, "I abre la barra de la IA");
    teclea("crea una melodia allegro en do mayor con un compas de 3 por 4 y doce compases"); foto("11_ia_barra"); tecla(13);
    CK(!g_barra && partitura_ia_estado() == PT_IA_PENSANDO, "pensando (%d)", partitura_ia_estado());
    espera(300); partitura_gui_tick(); CK(strstr(g_msg, "componiendo") != 0, "avisa: %s", g_msg); foto("12_ia_pensando");
    tecla('i'); CK(!g_barra || g_barra == BA_IA, "");
    if (g_barra) tecla(27);
    { int k = 0; while (partitura_ia_estado() == PT_IA_PENSANDO && k++ < 500) espera(10); }
    if (g_hilos) pthread_join(g_th, 0);
    partitura_gui_tick();
    CK(g_P.nc == 12 && g_P.np == 2 && g_P.c[0].num == 3 && g_P.c[0].tempo == 132 && !strcmp(g_P.titulo, "Allegro en do"), "compuesta: %u compases, %d pentagramas, %d/4, %d, %s", g_P.nc, g_P.np, g_P.c[0].num, g_P.c[0].tempo, g_P.titulo);
    CK(strstr(g_msg, "12 compases en 3/4") && strstr(g_msg, "Ctrl+Z"), "mensaje: %s", g_msg);
    CK(strstr(g_ia_pet, "Exactamente 12 compases") && !strstr(g_ia_pet, "La partitura que hay ahora"), "pedido sin la anterior (es nueva)");
    CK(g_ruta[0] == 0 && g_cambiada, "obra nueva, sin guardar");
    foto("13_ia_compuesta");
    accion(A_DESHACER); CK(g_P.np == 4, "Ctrl+Z vuelve a la de coro (%d)", g_P.np);
    accion(A_REHACER); CK(g_P.nc == 12, "y Ctrl+Y otra vez a la de la IA");
    /* el menu IA: continuar (manda la que hay) */
    CK(menu(8, A_IA0 + 2), "menu IA > continuar");
    { int k = 0; while (partitura_ia_estado() == PT_IA_PENSANDO && k++ < 500) espera(10); }
    if (g_hilos) pthread_join(g_th, 0);
    partitura_gui_tick();
    CK(strstr(g_ia_pet, "La partitura que hay ahora") && strstr(g_ia_pet, "M:3/4") && strstr(g_ia_pet, "V:2"), "continuar manda la partitura en ABC:\n%.300s", g_ia_pet);
    CK(strstr(g_ia_pet, "exactamente 20 compases"), "continuar con ocho mas: 12 + 8 = 20:\n%.400s", g_ia_pet);
    /* la orden, sin hilo */
    partitura_cmd("ia componme un vals", out, sizeof out); CK(strstr(out, "12 compases") && g_P.nc == 12, "partitura ia: %s", out);
    /* ABC: exportar y abrir */
    accion(A_EXP_ABC); CK(selector_activo(&g_sel) && g_sel.modo == SEL_GUARDAR && strstr(g_sel.nombre, ".abc"), "exportar ABC: %s", g_sel.nombre);
    { char r[400]; snprintf(r, sizeof r, "%s/%s", g_sel.carpeta, g_sel.nombre); tecla(13);
      int i = busca_f(r); CK(i >= 0 && !strncmp(FS[i].d, "X:1", 3) && strstr(FS[i].d, "%%MIDI program"), "guardado %s", r);
      accion(A_NV_PIANO); CK(abre_archivo(r) == 0 && g_P.nc == 12 && g_P.np == 2, "abre el .abc (%u)", g_P.nc); }
    /* la IA falla */
    g_ia_mal = 1; partitura_cmd("ia otra", out, sizeof out); CK(strstr(out, "no ha contestado") != 0, "falla: %s", out); g_ia_mal = 0;
    printf("%s: %d comprobaciones, %d fallos%s\n", fails ? "FALLO" : "OK", checks, fails, g_cap ? "" : "");
    if (g_cap) printf("capturas: %d en %s\n", g_shots, g_cap);
    return fails ? 1 : 0;
}
