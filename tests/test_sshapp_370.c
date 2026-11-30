/* SOMA_370_SSH: la aplicacion SSH pintada en el anfitrion (framebuffer y fuente de verdad) con el tunel simulado:
 * equipo nuevo, huella nueva (se confirma y se recuerda), contrasena, terminal (lo que llega se ve; las teclas salen bien; copiar,
 * pegar con corchetes, historial), huella cambiada (no se entra), instalar la clave de SOMA, buscar en la red y la orden `ssh`.
 *   ./build/tests/test_sshapp_370 [CARPETA] [GRABACION]   (con carpeta: capturas PNG; con grabacion: se ve esa salida real) */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "png_enc.h"

void *hj_alloc(uint32_t n) { return malloc(n ? n : 1); }
void *kmalloc(size_t n) { return malloc(n ? n : 1); }
void kfree(void *p) { free(p); }
int llavero_existe(void) { return 0; }            /* SOMA_400_PRIMEROS_PASOS: el 397 llama al llavero (aqui no hay) */
int llavero_abierto(void) { return 0; }
uint64_t web_now_ms(void) { return 0; }
void web_yield(void) { }
uint32_t web_stack_left(void) { return 1 << 20; }
static uint64_t g_ms = 100000;
uint64_t timer_get_uptime_ms(void) { return g_ms; }
static int g_ctrl, g_shift;
int keyboard_ctrl_held(void) { return g_ctrl; }
int keyboard_shift_held(void) { return g_shift; }
static char g_clip[70000]; static uint32_t g_clipseq = 1;
const char *clip_text(uint32_t *n) { *n = (uint32_t)strlen(g_clip); return g_clip; }
int clip_set_text(const char *t, uint32_t n) { if (!n) n = (uint32_t)strlen(t); if (n > sizeof g_clip - 1) n = sizeof g_clip - 1; memcpy(g_clip, t, n); g_clip[n] = 0; g_clipseq++; return 0; }
uint32_t clip_seq(void) { return g_clipseq; }
int clip_kind(void) { return 1; }
int g_wf182_on = 1;
#define NF 16
static struct { char nom[200]; char *d; uint32_t n; } F[NF]; static int nf;
static int busca_f(const char *s) { for (int i = 0; i < nf; i++) if (!strcmp(F[i].nom, s)) return i; return -1; }
int vfs_write(const char *name, const char *data, uint32_t len) { int i = busca_f(name); if (i < 0) { i = nf++; snprintf(F[i].nom, sizeof F[i].nom, "%s", name); } else free(F[i].d); F[i].d = malloc(len + 1); memcpy(F[i].d, data, len); F[i].d[len] = 0; F[i].n = len; return (int)len; }
char *vfs_read_alloc(const char *name, uint32_t *len) { int i = busca_f(name); if (i < 0) return 0; char *b = malloc(F[i].n + 1); memcpy(b, F[i].d, F[i].n + 1); *len = F[i].n; return b; }
struct tcb; typedef void (*thread_func_t)(void *);
static thread_func_t g_hilo; static void *g_hilo_arg;
struct tcb *thread_create(const char *name, thread_func_t f, void *a) { (void)name; g_hilo = f; g_hilo_arg = a; return (struct tcb *)1; }
void thread_sleep(uint32_t ms) { g_ms += ms; }
uint8_t net_ip[4] = { 192, 168, 1, 50 }, net_gateway[4] = { 192, 168, 1, 1 }, net_netmask[4] = { 255, 255, 255, 0 };
void net_client_lock(void) { } void net_client_unlock(void) { }
int arp_barrido(uint8_t ips[][4], int max, uint32_t ms) { (void)max; (void)ms; uint8_t a[3][4] = { { 192, 168, 1, 1 }, { 192, 168, 1, 20 }, { 192, 168, 1, 33 } }; memcpy(ips, a, sizeof a); return 3; }
int tcp_connect(const uint8_t *ip, uint16_t port, uint32_t ms) { (void)port; (void)ms; return ip[3] == 20 ? 5 : ip[3] == 33 ? 6 : -1; }
int tcp_recv(int h, void *b, uint16_t max, uint32_t ms) { (void)ms; const char *s = h == 5 ? "SSH-2.0-OpenSSH_9.6p1 Ubuntu-3ubuntu13\r\n" : "SSH-2.0-dropbear_2022.83\r\n"; int n = (int)strlen(s); if (n > max) n = max; memcpy(b, s, (size_t)n); return n; }
int tcp_close(int h) { (void)h; return 0; }

/* ---- el tunel, simulado */
#include "ssh_tun.h"
struct ssht { int estado; int pasos; char host[128], huella_conocida[64], exec[1024], clave[128]; int cols, filas; int salida; };
static struct ssht *g_tun; static char g_salen[100000]; static int g_nsalen;
static const uint8_t *g_entra; static size_t g_nentra, g_pentra;
static const char *HUELLA = "SHA256:abcDEFghiJKLmnoPQRstuVWXyz0123456789+/AAAA";
static int g_huella_cambiada;
struct ssht *ssht_abre(const struct ssht_param *p, char *err, uint32_t ecap)
{
    (void)err; (void)ecap;
    struct ssht *t = calloc(1, sizeof *t);
    snprintf(t->host, sizeof t->host, "%s", p->host); snprintf(t->huella_conocida, sizeof t->huella_conocida, "%s", p->huella_conocida ? p->huella_conocida : "");
    snprintf(t->exec, sizeof t->exec, "%s", p->exec ? p->exec : ""); snprintf(t->clave, sizeof t->clave, "%s", p->clave ? p->clave : "");
    t->cols = p->cols; t->filas = p->filas; t->salida = -1;
    g_tun = t; g_nsalen = 0; g_pentra = 0;
    return t;
}
int ssht_estado(struct ssht *t)
{
    if (t->estado == SSHT_E_CONECTANDO && ++t->pasos > 1) {
        if (t->huella_conocida[0] && strcmp(t->huella_conocida, HUELLA)) t->estado = SSHT_E_ERROR;
        else t->estado = t->huella_conocida[0] ? (t->exec[0] ? SSHT_E_LISTO : t->clave[0] ? SSHT_E_LISTO : SSHT_E_CLAVE) : SSHT_E_HUELLA;
    }
    return t->estado;
}
void ssht_info(struct ssht *t, char *h, char *ti, char *v, char *e, char *b)
{
    if (h) strcpy(h, g_huella_cambiada ? "SHA256:OTRAotraOTRA" : HUELLA);
    if (ti) strcpy(ti, "ssh-ed25519");
    if (v) strcpy(v, "SSH-2.0-OpenSSH_9.6");
    if (e) strcpy(e, t->estado == SSHT_E_ERROR ? "\302\241LA CLAVE DEL EQUIPO HA CAMBIADO! Puede ser una reinstalaci\303\263n o alguien suplant\303\241ndolo." : "");
    if (b) b[0] = 0;
}
int ssht_intentos(struct ssht *t) { (void)t; return 0; }
void ssht_acepta(struct ssht *t, int si) { t->estado = si ? SSHT_E_CLAVE : SSHT_E_CERRADO; }
void ssht_clave(struct ssht *t, const char *c) { snprintf(t->clave, sizeof t->clave, "%s", c); t->estado = strcmp(c, "buena") ? SSHT_E_CLAVE : SSHT_E_LISTO; }
int ssht_envia(struct ssht *t, const void *d, uint32_t n) { (void)t; if (g_nsalen + (int)n < (int)sizeof g_salen) { memcpy(g_salen + g_nsalen, d, n); g_nsalen += (int)n; } return (int)n; }
int ssht_recibe(struct ssht *t, void *b, uint32_t max)
{
    if ((t->estado != SSHT_E_LISTO && t->estado != SSHT_E_CERRADO) || !g_entra || g_pentra >= g_nentra) return 0;   /* como el anillo de verdad: lo que llego se lee aunque ya haya cerrado */
    size_t k = g_nentra - g_pentra; if (k > max) k = max; if (k > 700) k = 700;
    memcpy(b, g_entra + g_pentra, k); g_pentra += k; return (int)k;
}
void ssht_tamano(struct ssht *t, int c, int f) { t->cols = c; t->filas = f; }
int ssht_salida(struct ssht *t) { return t->salida; }
void ssht_cierra(struct ssht *t) { if (g_tun == t) g_tun = 0; free(t); }

extern uint32_t *g_fb; extern int g_fbw, g_fbh;
void fb_get_clip(int32_t *x0, int32_t *y0, int32_t *x1, int32_t *y1);
void fb_set_clip(int32_t x, int32_t y, int32_t w, int32_t h);
void fb_fill_rect_alpha(int32_t x, int32_t y, int32_t w, int32_t h, uint32_t color);
void fb_fill_rrect_aa(int32_t x, int32_t y, int32_t w, int32_t h, int32_t r, uint32_t argb);
void fb_reset_clip(void) { fb_set_clip(0, 0, 1 << 30, 1 << 30); }
void fb_fill_rounded_rect(int32_t x, int32_t y, int32_t w, int32_t h, int32_t r, uint32_t c) { fb_fill_rrect_aa(x, y, w, h, r, 0xFF000000u | c); }
void fb_draw_shadow(int32_t x, int32_t y, int32_t w, int32_t h, int32_t r, int32_t b, int32_t o, uint32_t c) { (void)x; (void)y; (void)w; (void)h; (void)r; (void)b; (void)o; (void)c; }
void fb_stroke_rrect_aa(int32_t x, int32_t y, int32_t w, int32_t h, int32_t r, uint32_t argb) { (void)r; fb_fill_rect_alpha(x, y, w, 1, argb); fb_fill_rect_alpha(x, y + h - 1, w, 1, argb); fb_fill_rect_alpha(x, y, 1, h, argb); fb_fill_rect_alpha(x + w - 1, y, 1, h, argb); }
void fb_line_aa(int32_t a, int32_t b, int32_t c, int32_t d, int32_t w, uint32_t col) { (void)a; (void)b; (void)c; (void)d; (void)w; (void)col; }
void font_draw_string(uint32_t x, uint32_t y, const char *s, uint32_t c, int sc) { (void)x; (void)y; (void)s; (void)c; (void)sc; }
void fb_draw_glyph8(int32_t x, int32_t y, const uint8_t *g, uint32_t fg, int sc) { (void)x; (void)y; (void)g; (void)fg; (void)sc; }
void fb_damage(int32_t x, int32_t y, int32_t w, int32_t h) { (void)x; (void)y; (void)w; (void)h; }
void gui_open_ssh(const char *e) { (void)e; }

#include "../src/apps/ssh_app.c"

static int fails, checks;
#define CK(c, m) do { checks++; if (!(c)) { fails++; printf("FALLO %d: %s\n", __LINE__, m); } } while (0)
static const char *g_cap; static int g_shots;
#define WW 1280
#define HH 800
static void pinta(void) { memset(g_fb, 0, (size_t)g_fbw * g_fbh * 4); ssh_app_render(0, 0, WW, HH, 1); }
static void foto(const char *nombre)
{
    pinta(); if (!g_cap) return;
    size_t cap = (size_t)g_fbw * g_fbh * 4 + 4096; uint8_t *out = malloc(cap); void *wk = malloc(png_work_size(g_fbw, g_fbh));
    size_t n = png_encode_rgb(g_fb, g_fbw, g_fbh, out, cap, wk);
    char r[300]; snprintf(r, sizeof r, "%s/%s.png", g_cap, nombre); FILE *f = fopen(r, "wb"); if (f) { fwrite(out, 1, n, f); fclose(f); g_shots++; }
    free(out); free(wk);
}
static int busca_hit(int tipo, int val, int *x, int *y) { for (int i = g_nh - 1; i >= 0; i--) if (g_hit[i].tipo == tipo && g_hit[i].val == val) { *x = g_hit[i].x + g_hit[i].w / 2; *y = g_hit[i].y + g_hit[i].h / 2; return 1; } return 0; }
static int pulsa(int tipo, int val) { int x, y; pinta(); if (!busca_hit(tipo, val, &x, &y)) return 0; ssh_app_click(x, y, 0, 0, WW, HH); pinta(); return 1; }
static void teclea(const char *s) { for (; *s; s++) ssh_app_key(*s); }
static void tick(int n) { for (int i = 0; i < n; i++) { g_ms += 20; ssh_app_tick(); } }

int main(int argc, char **argv)
{
    g_cap = argc > 1 ? argv[1] : 0;
    static uint8_t grab[1 << 20]; size_t ngrab = 0;
    if (argc > 2) { FILE *f = fopen(argv[2], "rb"); if (f) { ngrab = fread(grab, 1, sizeof grab, f); fclose(f); } }
    g_fbw = WW; g_fbh = HH; g_fb = calloc((size_t)g_fbw * g_fbh, 4); fb_reset_clip();
    ssh_app_init();
    foto("01_vacio");
    /* buscar en la red */
    CK(pulsa(H_BOTON, A_BUSCAR) && g_buscando && g_hilo, "buscar lanza el hilo");
    g_hilo(g_hilo_arg); ssh_app_tick();
    CK(g_nred == 2 && g_red[0].ip[3] == 20 && strstr(g_red[0].banner, "OpenSSH") && strstr(g_red[1].banner, "dropbear"), "encuentra los equipos con SSH (y no la puerta de enlace sin SSH)");
    foto("02_red");
    /* anadir el hallado */
    CK(pulsa(H_BOTON, A_RED0) && g_modo == MO_FORM && !strcmp(g_bf[1], "192.168.1.20") && g_foco == 3, "anadir el hallado rellena la direccion");
    tf_set(&g_tf[0], ""); teclea("");
    g_foco = 0; teclea("Servidor de casa"); g_foco = 3; teclea("ana");
    foto("03_form");
    ssh_app_key(13);
    CK(g_neq == 1 && !strcmp(g_eq[0].nombre, "Servidor de casa") && !strcmp(g_eq[0].usuario, "ana") && g_eq[0].puerto == 22, "equipo guardado");
    CK(busca_f("/etc/ssh_equipos.conf") >= 0 && strstr(F[busca_f("/etc/ssh_equipos.conf")].d, "Servidor de casa|192.168.1.20|22|ana"), "en /etc/ssh_equipos.conf");
    CK(g_modo == MO_CONECTA && g_tun, "y conecta");
    CK(busca_f("/etc/ssh_clave_soma") >= 0 && F[busca_f("/etc/ssh_clave_soma")].n == 64, "la clave de SOMA se crea sola");
    tick(3);
    CK(g_estado == SSHT_E_HUELLA, "huella nueva: se pregunta");
    foto("04_huella");
    ssh_app_key(13); tick(1); CK(g_estado == SSHT_E_HUELLA, "Intro no confirma la huella");
    CK(pulsa(H_BOTON, A_CONFIAR), "confiar");
    { char hu[64]; CK(conocido("192.168.1.20", 22, hu) && !strcmp(hu, HUELLA), "la huella queda en /etc/ssh_conocidos"); }
    tick(2); CK(g_estado == SSHT_E_CLAVE, "pide la contrasena");
    teclea("mala"); ssh_app_key(13); tick(2);
    CK(g_estado == SSHT_E_CLAVE && !g_clave_n, "contrasena mala: la vuelve a pedir (y se borra)");
    teclea("buena");
    foto("05_clave");
    ssh_app_key(13); tick(2);
    CK(g_estado == SSHT_E_LISTO && g_modo == MO_TERM, "dentro: terminal");
    /* lo que llega se ve */
    const char *demo = "\033[1;32mana@casa\033[0m:\033[1;34m~\033[0m$ ls --color\r\n\033[1;34mDocumentos\033[0m  \033[1;32mscript.sh\033[0m  notas.txt  \342\224\214\342\224\200\342\224\220\r\n\033[1;32mana@casa\033[0m:\033[1;34m~\033[0m$ ";
    g_entra = (const uint8_t *)demo; g_nentra = strlen(demo); tick(3);
    { char l[200]; vt_texto(&g_vt, 0, 0, 0, g_vt.cols - 1, l, sizeof l); CK(!strcmp(l, "ana@casa:~$ ls --color"), "la salida llega a la terminal"); }
    pinta();
    CK(g_vt.cols == g_tcols && g_tun->cols == g_tcols && g_tcols > 80, "la terminal se ajusta a la ventana y se lo dice al equipo");
    foto("06_terminal");
    /* teclas */
    g_nsalen = 0; teclea("ls -la"); ssh_app_key(13); ssh_app_key(16); g_ctrl = 1; ssh_app_key(3); g_ctrl = 0; ssh_app_key(27); ssh_app_key((char)0xC3); ssh_app_key((char)0xB1);
    CK(g_nsalen == 14 && !memcmp(g_salen, "ls -la\r\033[A\003\033\303\261", 14), "las teclas salen como en un xterm (Intro, flecha, Ctrl+C, Esc, \303\261)");
    /* copiar y pegar */
    { int x0 = g_tx0 + 2, y0 = g_ty0 + g_ch / 2; ssh_app_click(x0, y0, 0, 0, WW, HH); ssh_app_mouse(x0 + 7 * g_cw, y0, 0, 0, WW, HH, 0, 1, 0); ssh_app_mouse(x0 + 7 * g_cw, y0, 0, 0, WW, HH, 0, 0, 0);
      CK(g_sel && ssh_app_clip_op(CLIP_OP_COPY) == 1 && !strcmp(g_clip, "ana@casa"), "elegir arrastrando y copiar"); }
    CK(ssh_app_clip_op(CLIP_OP_COPY) == 0, "Ctrl+C sin seleccion sigue hasta el equipo");
    g_nsalen = 0; clip_set_text("echo a\necho b", 0); vt_escribe(&g_vt, (const uint8_t *)"\033[?2004h", 8); ssh_app_clip_op(CLIP_OP_PASTE);
    CK(g_nsalen == 25 && !memcmp(g_salen, "\033[200~echo a\recho b\033[201~", 25), "pegar con corchetes y saltos como Intro");
    /* historial con la rueda */
    for (int i = 0; i < 80; i++) { char b[32]; snprintf(b, sizeof b, "linea %d\r\n", i); vt_escribe(&g_vt, (const uint8_t *)b, (uint32_t)strlen(b)); }
    ssh_app_mouse(400, 400, 0, 0, WW, HH, 2, 0, 0); CK(g_vt.vista == 6, "la rueda sube por el historial");
    g_nsalen = 0; ssh_app_key('x'); CK(g_vt.vista == 0, "al escribir vuelve abajo");
    if (ngrab) { vt_reinicia(&g_vt); g_entra = grab; g_nentra = ngrab; g_pentra = 0; tick(200); foto("07_grabacion"); }
    /* desconectar */
    CK(pulsa(H_BOTON, A_DESCONECTAR) && !g_tun && g_modo == MO_LISTA, "desconectar");
    /* huella cambiada: no se entra */
    g_huella_cambiada = 1;
    { char hu[64]; conocido("192.168.1.20", 22, hu); }
    if (1) { int i = busca_f("/etc/ssh_conocidos"); char *d = F[i].d; char *h = strstr(d, HUELLA); if (h) memcpy(h, "SHA256:viejaVIEJAvieja", 22); }
    CK(pulsa(H_BOTON, A_CONECTAR0), "conectar otra vez");
    tick(3); CK(g_terminada && strstr(g_err, "HA CAMBIADO") && !g_tun, "si la huella cambia, no se entra y se avisa");
    foto("08_cambiada");
    CK(pulsa(H_BOTON, A_VOLVER) && g_modo == MO_LISTA, "volver");
    /* instalar la clave */
    { int i = busca_f("/etc/ssh_conocidos"); char *h = strstr(F[i].d, "SHA256:viejaVIEJAvieja"); if (h) memcpy(h, HUELLA, 22); }
    g_huella_cambiada = 0;
    CK(pulsa(H_BOTON, A_INSTALAR0) && g_tun && g_instalar && strstr(g_tun->exec, "ssh-ed25519 AAAAC3NzaC1lZDI1NTE5") && strstr(g_tun->exec, "authorized_keys"), "instalar clave: orden con la clave publica");
    { static const char ok[] = "CLAVE_SOMA_INSTALADA\n"; g_entra = (const uint8_t *)ok; g_nentra = sizeof ok - 1; g_pentra = 0; }
    tick(2); g_tun->estado = SSHT_E_CERRADO; g_tun->salida = 0; tick(2);
    if (!(g_modo == MO_LISTA && strstr(g_msg, "Clave de SOMA instalada"))) printf("   modo %d msg '%s' err '%s' salida '%s' estado %d\n", g_modo, g_msg, g_err, g_salida_txt, g_estado);
    CK(g_modo == MO_LISTA && strstr(g_msg, "Clave de SOMA instalada"), "clave instalada");
    CK(pulsa(H_BOTON, A_CLAVE) && g_modo == MO_CLAVE, "mi clave");
    foto("09_clave");
    CK(pulsa(H_BOTON, A_COPIAR_CLAVE) && !strncmp(g_clip, "ssh-ed25519 AAAA", 16), "copiar la clave publica");
    /* la orden ssh */
    { static char o[8000];
      ssh_cmd("", o, sizeof o); CK(strstr(o, "Servidor de casa: ana@192.168.1.20"), "ssh: lista");
      ssh_cmd("clave", o, sizeof o); CK(!strncmp(o, "ssh-ed25519 ", 12), "ssh clave");
      static const char df[] = "S.ficheros Tama\303\261o Usados\n/dev/sda1 50G 20G\n"; g_entra = (const uint8_t *)df; g_nentra = sizeof df - 1; g_pentra = 0;
      { struct ssht *viejo = g_tun; (void)viejo; }
      /* el simulador pasa a LISTO en el segundo estado; luego hay que cerrarlo: lo hace un hilo en la realidad. Aqui: */
      ssh_cmd("192.168.1.99 df -h", o, sizeof o); CK(strstr(o, "No conozco ese equipo"), "ssh sin usuario: no");
      ssh_cmd("pepe@192.168.1.99 df -h", o, sizeof o); CK(strstr(o, "No conozco la huella"), "ssh a un equipo sin huella: no (hay que confirmarla en la ventana)");
      ssh_cmd("buscar", o, sizeof o); CK(strstr(o, "192.168.1.20  SSH-2.0-OpenSSH"), "ssh buscar"); }
    if (g_vt_ok) vt_libera(&g_vt);
    printf("test_sshapp_370: %d comprobaciones, %d fallos, %d capturas\n", checks, fails, g_shots);
    return fails != 0;
}
