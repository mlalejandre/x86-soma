/* SOMA_959_BANCO: el motor web de SOMA (el mismo codigo de websvc: red, HTML, CSS, JavaScript, maquetacion y pintado) como programa
 * de Linux. Abre una direccion http:// o un archivo, deja correr la pagina, y saca una captura, lo que dijo la consola y el resultado de
 * un JavaScript. Sirve para ver en un segundo lo que en SOMA costaria compilar la ISO y arrancar.
 *   motor <url> [-w ancho] [-h alto] [-t ms] [-o captura.ppm] [-e js] [-c "x y"]... [-k texto] [-D (diagnostico)] [-q] */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <time.h>
#include <unistd.h>
#include <poll.h>
#include <netdb.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include "web_page.h"
#ifdef __SANITIZE_ADDRESS__
/* SOMA_964: las descargas y los scripts corren en pilas propias (web_dl.c) y ASan, al saltar una excepcion de JavaScript, no sabe limpiarlas: daba
 * errores falsos. Se limpia a mano lo que hay de aqui hacia arriba. */
void __asan_unpoison_memory_region(void const volatile *a, size_t n);
__attribute__((no_sanitize("address"))) void __wrap___asan_handle_no_return(void) { char *p = (char *)__builtin_frame_address(0); __asan_unpoison_memory_region(p, 32u << 20); }
#endif

/* SOMA_963: se pinta con drivers/fb.c, el de verdad; su parte de tarjeta grafica no se usa (como en websvc.c) */
#include "../../src/drivers/fb.h"
#include "../../src/core/smp.h"
static uint32_t *g_fb; static int g_fbw, g_fbh;
void fb_offscreen_enable(void);
struct bootfb_info;
const struct bootfb_info *bootfb_get(void) { return 0; }
void *bootfb_map(void) { return 0; }
void bootfb_console_stop(void) {}
void bootfb_console_resume(void) {}
void bootfb_swap_rb(void) {}
int bootfb_splash_puesto(void) { return 0; }
int bootfb_splash_a_bufer(uint32_t *d, uint32_t w, uint32_t h) { (void)d; (void)w; (void)h; return -1; }
int bootfb_use_firmware(void) { return 0; }
int bootinfo_efi(void) { return 0; }
void clip_overlay_draw(void) {}
void console_clear(void) {}
uint32_t pci_bar0(uint8_t b, uint8_t d, uint8_t f) { (void)b; (void)d; (void)f; return 0; }
uint16_t pci_device_id(uint8_t b, uint8_t d, uint8_t f) { (void)b; (void)d; (void)f; return 0xFFFF; }
uint16_t pci_vendor_id(uint8_t b, uint8_t d, uint8_t f) { (void)b; (void)d; (void)f; return 0xFFFF; }
int vmm_map_page(uint64_t v, uint64_t p, uint64_t fl) { (void)v; (void)p; (void)fl; return -1; }
volatile uint8_t kheap_owner;
int smp_cpus(void) { return 1; }
void smp_parallel(smp_fn fn, void *arg) { fn(0, 1, arg); }
uint64_t timer_get_uptime_ms(void);
static char *s_lo; static uint64_t s_t0;
static uint64_t mono(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (uint64_t)t.tv_sec * 1000 + t.tv_nsec / 1000000; }
uint64_t timer_get_uptime_ms(void) { return mono(); }
uint64_t web_now_ms(void) { return mono() - s_t0 + 1000; }
void web_yield(void) {}
extern char *g_co_lo, *g_co_hi;
uint32_t web_stack_left(void)
{
    char c, *sp = &c;
    if (g_co_lo && sp >= g_co_lo && sp < g_co_hi) return (uint32_t)(sp - g_co_lo);
    if (sp < s_lo) return 0;
    size_t q = (size_t)(sp - s_lo); return q > 60000000 ? 60000000 : (uint32_t)q;
}
void *kmalloc(size_t n) { return n > (512u << 20) ? 0 : calloc(1, n ? n : 1); }
void kfree(void *p) { free(p); }
int wp_fs_read(const char *path, char **out, uint32_t *len)
{
    FILE *f = fopen(path, "rb"); *out = 0; *len = 0; if (!f) return -1;
    fseek(f, 0, SEEK_END); long n = ftell(f); rewind(f); char *b = kmalloc((size_t)n + 1);
    if (fread(b, 1, (size_t)n, f) != (size_t)n) { fclose(f); kfree(b); return -1; }
    fclose(f); *out = b; *len = (uint32_t)n; return 0;
}
/* red: los sockets de Linux con la cara de src/net */
uint8_t net_ip[4] = { 127, 0, 0, 1 };
int bootinfo_disabled(const char *q) { (void)q; return 0; }
void net_client_lock(void) {}
void net_client_unlock(void) {}
#include "../../src/apps/web_dl.h"
void unet_idle(void) { if (wdl_inside()) { wdl_yield(); return; } wdl_pump(); usleep(200); }   /* SOMA_960: como websvc: las descargas van en corrutinas de verdad */
uint32_t tls_trust_gen(void) { return 0; }
void tls_trust_setup(void) {}
uint64_t web_epoch_ms(void) { struct timespec t; clock_gettime(CLOCK_REALTIME, &t); return (uint64_t)t.tv_sec * 1000 + t.tv_nsec / 1000000; }
size_t kheap_max_bytes(void) { return (size_t)768 << 20; }
int dns_resolve(const char *h, uint8_t *ip, uint32_t ms)
{
    (void)ms; struct addrinfo hi = { .ai_family = AF_INET }, *r = 0;
    if (getaddrinfo(h, 0, &hi, &r) || !r) return 0;
    memcpy(ip, &((struct sockaddr_in *)r->ai_addr)->sin_addr, 4); freeaddrinfo(r); return 1;
}
int tcp_connect(const uint8_t *ip, uint16_t port, uint32_t ms)
{
    (void)ms; int s = socket(AF_INET, SOCK_STREAM, 0), u = 1; struct sockaddr_in a = { .sin_family = AF_INET, .sin_port = htons(port) };
    memcpy(&a.sin_addr, ip, 4); setsockopt(s, IPPROTO_TCP, TCP_NODELAY, &u, sizeof u);
    if (connect(s, (struct sockaddr *)&a, sizeof a)) { close(s); return -1; }
    return s;
}
int tcp_send(int h, const void *d, uint32_t n) { const char *p = d; uint32_t k = n; while (k) { ssize_t r = send(h, p, k, MSG_NOSIGNAL); if (r <= 0) return -1; p += r; k -= (uint32_t)r; } return (int)n; }
int tcp_recv(int h, void *b, uint16_t max, uint32_t ms)
{
    struct pollfd f = { h, POLLIN, 0 }; uint64_t t0 = mono();
    while (poll(&f, 1, 0) <= 0) { if (mono() - t0 >= ms) return 0; unet_idle(); }
    ssize_t r = recv(h, b, max, 0); return r > 0 ? (int)r : r == 0 ? -2 : -1;
}
int tcp_close(int h) { return close(h); }
int tls13_connect(void) { return -1; }
int tls13_send(void) { return -1; }
int tls13_recv(void) { return -1; }
int tls13_close(void) { return 0; }
int tls13_verify = 1;
const char *tls13_err_name(int e) { (void)e; return "este banco no habla https"; }

static void uso(void) { fprintf(stderr, "motor <url|archivo> [-w ancho] [-h alto] [-t ms] [-f js_que_diga_cuando] [-y scroll] [-o captura.ppm] [-e js] [-c 'x y'] [-s selector] [-k texto] [-D] [-q]\n"); exit(2); }
static struct wpage *P; static int s_q; static uint32_t s_con;
static void consola(void)
{
    static char b[1 << 16]; uint32_t h = s_con;
    while (wp_consola(s_con, b, sizeof b, &h) && h != s_con) { s_con = h; if (!s_q) { fputs(b, stdout); fflush(stdout); } }
}
static void pinta_nada(void);
static void corre(uint64_t ms)
{
    if (ms > 600) { corre(ms / 2); pinta_nada(); ms -= ms / 2; }          /* SOMA_979: lo que se ve pide sus imagenes de fondo, como en la ventana */
    uint64_t fin = mono() + ms;
    while (mono() < fin) { int n = wp_tick(P, web_now_ms()); { int k = wp_pags_late(P, web_now_ms()); if (k < n) n = k; struct wpage *L[24]; k = wp_pags(L, 24); while (k-- > 0) if (L[k] != P && (L[k]->quiere & WPQ_CERRAR)) wp_free(L[k]); } consola(); if (n > 0) { uint64_t q = fin > mono() ? fin - mono() : 0; if ((uint64_t)n > q) n = (int)q; usleep((unsigned)(n > 16 ? 16 : n) * 1000); } }
}
/* SOMA_969: el raton y el teclado como los manda la interfaz. Teclas: texto corrido y {Enter} {Back} {Del} {Left} {Right} {Up} {Down} {Home} {End} {Tab},
 * con S+ (Mayus) y C+ (Control) delante; {C+b}; {pega:texto} */
static void corre(uint64_t ms);
static void teclas(const char *s)
{
    static const struct { const char *n; int k; } T[] = { { "Enter", 13 }, { "Back", 8 }, { "Del", 4 }, { "Left", 2 }, { "Right", 6 }, { "Up", 16 }, { "Down", 14 }, { "Home", 1 }, { "End", 5 }, { "Tab", 9 }, { 0, 0 } };
    while (*s) {
        if (*s == '{') {
            char b[400]; int n = 0, m = 0; s++; while (*s && *s != '}' && n < 399) b[n++] = *s++; b[n] = 0; if (*s) s++;
            if (!strncmp(b, "pega:", 5)) { wp_key(P, WPK_PEGAR, b + 5, 0); corre(20); continue; }
            char *q = b; while (q[0] && q[1] == '+') { m |= q[0] == 'S' ? 1 : 2; q += 2; }
            int k = 0; for (int i = 0; T[i].n; i++) if (!strcmp(q, T[i].n)) k = T[i].k;
            if ((m & 2) && !strcmp(q, "a")) wp_sel(P, WSEL_ALL, 0, 0); else if (k) wp_key(P, k, "", m); else wp_key(P, (unsigned char)q[0], q, m);
        } else { int l = (unsigned char)*s < 0x80 ? 1 : (unsigned char)*s >= 0xF0 ? 4 : (unsigned char)*s >= 0xE0 ? 3 : 2; char c[5] = { 0 }; memcpy(c, s, (size_t)l); s += l; wp_key(P, l > 1 ? 0x100 : (unsigned char)c[0], c, 0); }
        corre(8);
    }
}
static void pulsa_n(int x, int y, int n)
{
    wp_mouse_move(P, x, y); (void)wp_raton(P, 1, x, y, 0, 0, n); if (n == 1) wp_sel(P, WSEL_START, x, y); else wp_sel(P, WSEL_WORD, x, y); (void)wp_raton(P, 2, x, y, 0, 0, n);
}
static void pulsa(int x, int y) { pulsa_n(x, y, 1); }
static int orden(const char *v)   /* "k texto", "c x y" (clic), "d x y x2 y2" (arrastrar), "2 x y" (doble clic), "m x y" (mover), "r x y dy" (rueda), "b x y" (boton derecho) */
{
    int x = 0, y = 0, x2 = 0, y2 = 0; if (v[0] == 'k') { teclas(v + 2); return 1; }
    int sy = 0; { char r[32] = ""; wp_eval_js(P, "scrollY|0", r, sizeof r); sy = atoi(r); }
    if (sscanf(v + 1, "%d %d %d %d", &x, &y, &x2, &y2) < 2) return 0;
    y += sy;
    if (v[0] == 'c') pulsa(x, y);
    if (v[0] == '2') { pulsa(x, y); pulsa_n(x, y, 2); }
    if (v[0] == 'm') wp_mouse_move(P, x, y);
    if (v[0] == 'r') { if (!wp_rueda(P, x, y, 0, x2, 0)) wp_scroll_by(P, 0, x2); }
    if (v[0] == 'R') (void)wp_rueda(P, x, y, 0, x2, 1);                     /* con Mayus: a lo ancho */
    if (v[0] == 'b') { wp_mouse_move(P, x, y); wp_mouse_click(P, x, y, 2, 0, 0); }
    if (v[0] == 'd') {
        y2 += sy; wp_mouse_move(P, x, y); (void)wp_raton(P, 1, x, y, 0, 0, 1); wp_sel(P, WSEL_START, x, y); corre(5);
        for (int i = 1; i <= 4; i++) { int a = x + (x2 - x) * i / 4, b = y + (y2 - y) * i / 4; wp_mouse_move(P, a, b); wp_sel(P, WSEL_EXTEND, a, b); corre(5); }
        (void)wp_raton(P, 2, x2, y2, 0, 0, 1);
    }
    return 1;
}

static void pinta_nada(void) { if (!P || !g_fb) return; fb_target_begin(g_fb, (uint32_t)g_fbw, (uint32_t)g_fbh); fb_set_clip(0, 0, g_fbw, g_fbh); wp_paint(P, 0, 0, g_fbw, g_fbh); fb_target_end(); }
static void captura(const char *f, int w, int h)
{
    for (int i = 0; i < w * h; i++) g_fb[i] = 0xFFFFFFFF;
    fb_target_begin(g_fb, (uint32_t)w, (uint32_t)h); fb_set_clip(0, 0, w, h); uint64_t t0 = mono(); wp_paint(P, 0, 0, w, h); wp_dlg_pinta(P); fb_target_end(); if (getenv("MIDE")) fprintf(stderr, "pintar %llu ms\n", (unsigned long long)(mono() - t0));
    FILE *o = fopen(f, "wb"); if (!o) { perror(f); return; }
    fprintf(o, "P6 %d %d 255\n", w, h);
    for (int i = 0; i < w * h; i++) { unsigned char c[3] = { (unsigned char)(g_fb[i] >> 16), (unsigned char)(g_fb[i] >> 8), (unsigned char)g_fb[i] }; fwrite(c, 1, 3, o); }
    fclose(o);
}
static const char *s_resp;                                               /* -A: lo que contesta el usuario a los dialogos: s, n, t:texto, o:foto.ppm; separados por | */
static void captura(const char *f, int w, int h);
static void dlg_gira(struct wpage *p)
{
    char o[300]; int n = 0; if (!s_resp || !*s_resp) { wp_dlg_tecla(p, 27, "", 0); return; }
    while (*s_resp && *s_resp != '|' && n < 299) o[n++] = *s_resp++;
    o[n] = 0; if (*s_resp == '|') s_resp++;
    if (o[0] == 'o') { captura(o + 2, p->vw, p->vh); return; }
    if (o[0] == 't') for (char *c = o + 2; *c;) { char u[5] = { 0 }; int k = 1; while ((c[k] & 0xC0) == 0x80) k++; memcpy(u, c, (size_t)k); wp_dlg_tecla(p, (unsigned char)u[0], u, 0); c += k; }
    wp_dlg_tecla(p, o[0] == 'n' ? 27 : 13, "", 0);
}
static int real(int argc, char **argv)
{
    int w = 1280, h = 800; uint64_t ms = 1500; const char *url = 0;
    for (int i = 1; i < argc; i++) { if (argv[i][0] != '-') url = argv[i]; else if (!strcmp(argv[i], "-w")) w = atoi(argv[++i]); else if (!strcmp(argv[i], "-h")) h = atoi(argv[++i]); else if (!strcmp(argv[i], "-q")) s_q = 1; else if (!strcmp(argv[i], "-D")) ; else i++; }
    if (!url) uso();
    char u[4096]; if (strstr(url, "://")) snprintf(u, sizeof u, "%s", url); else { char *r = realpath(url, 0); if (!r) { perror(url); return 2; } snprintf(u, sizeof u, "file://%s", r); }
    g_fbw = w; g_fbh = h; g_fb = malloc((size_t)w * h * 4);
    wjs_zona_pon(1, 0);        /* Europe/Madrid */
    wp_dlg_gira = dlg_gira; for (int i = 1; i + 1 < argc; i++) if (!strcmp(argv[i], "-A")) s_resp = argv[i + 1];
    fb_offscreen_enable(); P = wp_new(); if (!P) return 3;
    wp_set_viewport(P, w, h);
    uint64_t t0 = mono(); wp_navigate(P, u, WPN_NORMAL); consola();
    uint64_t t1 = mono(); int corrido = 0; static char r[1 << 20];
    for (int i = 1; i < argc; i++) {
        if (argv[i][0] != '-' || !argv[i][1]) continue;
        const char *v = i + 1 < argc ? argv[i + 1] : ""; char k = argv[i][1];
        if (k == 'q') continue;
        if (k != 'D' && k != 'M') i++;
        if (k == 't') { ms = (uint64_t)atoll(v); corre(ms); corrido = 1; continue; }
        if (k == 'w' || k == 'h' || k == 'A') continue;
        if (k == 'f') { corrido = 1; for (uint64_t t = 0; t < 30000; t += 50) { corre(t ? 20 : 50); for (;;) { r[0] = 0; wp_eval_js(P, "window.SACA_?SACA_():''", r, sizeof r); if (!r[0]) break; orden(r); corre(20); wp_eval_js(P, "HECHO_()", r, sizeof r); corre(5); } r[0] = 0; wp_eval_js(P, v, r, sizeof r); if (!strcmp(r, "true")) break; } corre(30); continue; }
        if (!corrido) { corre(ms); corrido = 1; }
        if (k == 'D') { char q[40]; unsigned d = 0; for (;;) { snprintf(q, sizeof q, "__diag(%u)", d); r[0] = 0; wp_eval_js(P, q, r, sizeof r); if (!r[0]) break; fputs(r, stdout); d += (unsigned)strlen(r); } }
        else if (k == 'M') printf("memoria: documento %u KB, textos %u KB, nodos %u, sueltos %u, estilos libres %u, maquetacion %u KB\n", (unsigned)(P->doc->ar.total >> 10), P->doc->cad_b >> 10, P->doc->nodes, P->doc->tira[2].n, P->doc->tira[3].n, P->lay ? (unsigned)(P->lay->ar.total >> 10) : 0);   /* SOMA_980 */
        else if (k == 'y') { wp_scroll_by(P, 0, atoi(v)); corre(50); }
        else if (k == 'o') captura(v, w, h);
        else if (k == 'e') { r[0] = 0; wp_eval_js(P, v, r, sizeof r); consola(); printf("%s\n", r); }
        else if (k == 'c') { int x = 0, y = 0; sscanf(v, "%d %d", &x, &y); pulsa(x, y); corre(200); }
        else if (k == 's') { char q[600]; snprintf(q, sizeof q, "(function(){var r=document.querySelector('%s').getBoundingClientRect();return Math.round(r.x+4+scrollX)+' '+Math.round(r.y+r.height/2+scrollY)})()", v); r[0] = 0; wp_eval_js(P, q, r, sizeof r); int x = 0, y = 0; if (sscanf(r, "%d %d", &x, &y) == 2) pulsa(x, y); corre(100); }
        else if (k == 'm') { int x = 0, y = 0; sscanf(v, "%d %d", &x, &y); wp_mouse_move(P, x, y); corre(50); }
        else if (k == 'k') { teclas(v); corre(100); }
        else uso();
    }
    if (!corrido) corre(ms);
    fprintf(stderr, "carga %llu ms, titulo \"%s\", alto %d\n", (unsigned long long)(t1 - t0), P->title, wp_doc_height(P));
    fflush(stdout); return 0;
}
#include <pthread.h>
static int g_ac; static char **g_av; static int g_r;
static void *hilo(void *a) { char c; (void)a; s_lo = &c - (64 << 20) + 65536; g_r = real(g_ac, g_av); return 0; }
int main(int argc, char **argv)
{
    pthread_attr_t at; pthread_t t; s_t0 = mono(); g_ac = argc; g_av = argv;
    pthread_attr_init(&at); pthread_attr_setstacksize(&at, 65 << 20); pthread_create(&t, &at, hilo, 0); pthread_join(t, 0);
    fflush(stdout); _exit(g_r);
}
