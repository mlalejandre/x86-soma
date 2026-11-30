/* SOMA_371_VPN: la aplicacion VPN pintada en el anfitrion (framebuffer y fuente de verdad) con el tunel simulado: pegar un .conf
 * (lo entendido se ve al momento), guardar y conectar, estado conectada con direccion y trafico, sin respuesta, crear un perfil a
 * mano con clave nueva (la publica se copia), errores claros, editar, borrar, importar desde el gestor de archivos y la orden `vpn`.
 *   ./build/tests/test_vpnapp_371 [CARPETA]   (con carpeta: capturas PNG) */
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
static const char *lee_f(const char *s) { int i = busca_f(s); return i < 0 ? "" : F[i].d; }
struct tcb; typedef void (*thread_func_t)(void *);
static thread_func_t g_hilo_f; static void *g_hilo_arg;
struct tcb *thread_create(const char *name, thread_func_t f, void *a) { (void)name; g_hilo_f = f; g_hilo_arg = a; return (struct tcb *)1; }
static void corre_hilo(void) { if (g_hilo_f) { thread_func_t f = g_hilo_f; g_hilo_f = 0; f(g_hilo_arg); } }
void thread_sleep(uint32_t ms) { g_ms += ms; }
uint8_t net_ip[4] = { 192, 168, 1, 50 }, net_gateway[4] = { 192, 168, 1, 1 }, net_netmask[4] = { 255, 255, 255, 0 };
void gui_open_vpn(void) { }

/* ---- el tunel, simulado */
#include "vpn.h"
static int g_est = VPN_APAGADA, g_encendidas; static struct wg_conf g_c; static char g_nom[64];
int vpn_enciende(const struct wg_conf *c, const char *nombre, char *err, uint32_t ecap)
{
    if (!strcmp(c->endpoint, "nadie.invalid")) { snprintf(err, ecap, "No encuentro el servidor de la VPN (%s)", c->endpoint); return -1; }
    g_c = *c; snprintf(g_nom, sizeof g_nom, "%s", nombre); g_est = VPN_CONECTANDO; g_encendidas++; return 0;
}
void vpn_apaga(void) { g_est = VPN_APAGADA; }
int vpn_estado(void) { return g_est; }
int vpn_espera(uint32_t ms) { (void)ms; if (g_est == VPN_CONECTANDO) g_est = VPN_ACTIVA; return g_est; }
void vpn_info(struct vpn_info *i)
{
    memset(i, 0, sizeof *i); i->estado = g_est; snprintf(i->nombre, sizeof i->nombre, "%s", g_nom);
    snprintf(i->servidor, sizeof i->servidor, "%s", g_c.endpoint); memcpy(i->ip, g_c.dir, 4); i->puerto = g_c.puerto; i->hay_dns = g_c.hay_dns; memcpy(i->dns, g_c.dns, 4);
    for (int k = 0; k < g_c.nperm; k++) if (!g_c.perm[k].pref) i->todo = 1;
    i->bytes_env = 123456; i->bytes_rec = 98765432; i->saludo_hace_s = g_est == VPN_ACTIVA ? 17 : 0xFFFFFFFFu;
    if (g_est == VPN_ERROR) snprintf(i->err, sizeof i->err, "El servidor de la VPN no contesta");
}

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

#include "../src/apps/vpn_app.c"

static int fails, checks;
#define CK(c, m) do { checks++; if (!(c)) { fails++; printf("FALLO %d: %s\n", __LINE__, m); } } while (0)
static const char *g_cap; static int g_shots;
#define WW 1280
#define HH 800
static void pinta(void) { memset(g_fb, 0, (size_t)g_fbw * g_fbh * 4); vpn_app_render(0, 0, WW, HH, 1); }
static void foto(const char *nombre)
{
    pinta(); if (!g_cap) return;
    size_t cap = (size_t)g_fbw * g_fbh * 4 + 4096; uint8_t *out = malloc(cap); void *wk = malloc(png_work_size(g_fbw, g_fbh));
    size_t n = png_encode_rgb(g_fb, g_fbw, g_fbh, out, cap, wk);
    char r[300]; snprintf(r, sizeof r, "%s/%s.png", g_cap, nombre); FILE *f = fopen(r, "wb"); if (f) { fwrite(out, 1, n, f); fclose(f); g_shots++; }
    free(out); free(wk);
}
static int busca_hit(int tipo, int val, int *x, int *y) { for (int i = g_nh - 1; i >= 0; i--) if (g_hit[i].tipo == tipo && g_hit[i].val == val) { *x = g_hit[i].x + g_hit[i].w / 2; *y = g_hit[i].y + g_hit[i].h / 2; return 1; } return 0; }
static int pulsa(int tipo, int val) { int x, y; pinta(); if (!busca_hit(tipo, val, &x, &y)) return 0; vpn_app_click(x, y, 0, 0, WW, HH); pinta(); return 1; }
static void teclea(const char *s) { for (; *s; s++) vpn_app_key(*s); }
static void tick(int n) { for (int i = 0; i < n; i++) { g_ms += 20; vpn_app_tick(); } }
static int pixeles(uint32_t col, int x0, int y0, int x1, int y1) { int k = 0; for (int y = y0; y < y1; y++) for (int x = x0; x < x1; x++) if ((g_fb[y * g_fbw + x] & 0xFFFFFF) == col) k++; return k; }
static void escribe_en(int campo, const char *s) { pulsa(H_CAMPO, campo); tf_set(&g_tf[campo], ""); teclea(s); }

static const char CONF[] =
    "[Interface]\n# Device: Ostra\nPrivateKey = +JfL6ZzgsJr5lwBpeEEPZrDtS7hsE2LZufMjkVZeMVE=\nAddress = 10.64.12.34/32,fc00:bbbb::1:c21/128\nDNS = 10.64.0.1\n\n"
    "[Peer]\nPublicKey = 1493vtFUbIfSpQKRBki/1d0YgWIQwMV4AQAvGxjCNVM=\nAllowedIPs = 0.0.0.0/0,::0/0\nEndpoint = 185.204.1.203:51820\n";

int main(int argc, char **argv)
{
    g_cap = argc > 1 ? argv[1] : 0;
    g_fbw = WW; g_fbh = HH; g_fb = calloc((size_t)g_fbw * g_fbh, 4); fb_reset_clip();
    vpn_app_init();
    foto("01_vacio");
    CK(g_npf == 0 && busca_hit(H_BOTON, A_PEGAR, &(int){0}, &(int){0}), "sin perfiles y con el boton de pegar");
    /* ---- pegar un .conf */
    CK(pulsa(H_BOTON, A_PEGAR) && g_modo == MO_PEGAR && g_foco == F_CONF, "pegar: se abre con el foco en el texto");
    clip_set_text(CONF, 0);
    CK(pulsa(H_BOTON, A_PEGAR_CLIP) && !strcmp(g_conf_txt, CONF), "pegar del portapapeles");
    foto("02_pegado");
    { struct wg_conf c; char e[160]; CK(wg_conf_lee(g_conf_txt, &c, e, sizeof e) == 0, "lo pegado se entiende"); }
    CK(pixeles(0x0086EFAC, 0, 0, WW, HH) > 50, "se ve el resumen en verde (servidor, direccion, todo el trafico)");
    escribe_en(F_NOMBRE2, "Mullvad Madrid");
    CK(pulsa(H_BOTON, A_GUARDAR) && g_modo == MO_LISTA && g_npf == 1 && !strcmp(g_pf[0].nombre, "Mullvad Madrid"), "guardar: un perfil");
    CK(strstr(lee_f(ARCHIVO), "### Mullvad Madrid\n[Interface]\nPrivateKey = +JfL6ZzgsJr5lwBpeEEPZrDtS7hsE2LZufMjkVZeMVE=") != 0, "en /etc/vpn_perfiles.conf");
    CK(g_hilo && g_hilo_f, "guardar conecta (en un hilo)");
    pinta(); CK(pixeles(K_ACC2, 0, 0, WW, HH) > 0, "conectando: en azul");
    corre_hilo(); tick(2);
    CK(g_encendidas == 1 && !strcmp(g_c.endpoint, "185.204.1.203") && g_est == VPN_CONECTANDO && !g_hilo && g_activo_pf == 0, "el tunel recibe el perfil");
    foto("03_conectando");
    g_est = VPN_ACTIVA; tick(1);
    CK(strstr(g_msg, "Conectada") != 0, "aviso de conectada");
    foto("04_conectada");
    CK(pixeles(K_ACC, 0, 0, WW, HH) > 300, "conectada: el escudo verde");
    CK(busca_hit(H_BOTON, A_DESCONECTAR, &(int){0}, &(int){0}) && !busca_hit(H_BOTON, A_CONECTAR0, &(int){0}, &(int){0}), "conectada: Desconectar en vez de Conectar");
    { uint32_t v = g_ver; g_ms += 1000; CK(vpn_app_tick() && g_ver != v, "cada segundo se repinta (contadores, hace N s)"); }
    char b[64]; bytes_txt(98765432, b, sizeof b); CK(!strcmp(b, "94,1 MB"), b);
    bytes_txt(512, b, sizeof b); CK(!strcmp(b, "512 B"), b);
    bytes_txt(3ULL << 30, b, sizeof b); CK(!strcmp(b, "3,0 GB"), b);
    hace_txt(17, b, sizeof b); CK(!strcmp(b, "hace 17 s"), b); hace_txt(4000, b, sizeof b); CK(!strcmp(b, "hace 1 h"), b);
    g_est = VPN_SIN_RESPUESTA; tick(1); foto("05_sin_respuesta"); CK(pixeles(K_AMB, 0, 0, WW, HH) > 100, "sin respuesta: en ambar");
    CK(pulsa(H_BOTON, A_DESCONECTAR) && g_est == VPN_APAGADA && g_activo_pf < 0, "desconectar");
    /* ---- crear a mano */
    CK(pulsa(H_BOTON, A_NUEVO) && g_modo == MO_FORM && !strcmp(g_bf[F_RUTAS], "0.0.0.0/0"), "a mano: rutas por defecto todo");
    uint8_t pub[32]; char pb[45]; wg_publica(g_priv, pub); wg_clave_b64(pub, pb);
    foto("06_a_mano");
    CK(pulsa(H_BOTON, A_COPIAR_PUB) && !strcmp(g_clip, pb), "copiar la clave publica nueva");
    escribe_en(F_NOMBRE, "Casa"); escribe_en(F_SERVIDOR, "micasa.duckdns.org"); escribe_en(F_PUB, "no-es-una-clave"); escribe_en(F_DIR, "10.6.0.2/32");
    CK(pulsa(H_BOTON, A_GUARDAR) && g_modo == MO_FORM && g_msg_err && strstr(g_msg, "PublicKey"), "clave mala: aviso claro y no se guarda");
    foto("07_error");
    escribe_en(F_PUB, "xTIBA5rboUvnH4htodjb6e697QjLERt1NAB4mZqp8Dg="); escribe_en(F_DNS, "10.6.0.1"); escribe_en(F_RUTAS, "10.6.0.0/24, 192.168.0.0/24");
    vpn_app_key(13);                                    /* Intro guarda */
    CK(g_modo == MO_LISTA && g_npf == 2 && !strcmp(g_pf[1].nombre, "Casa"), "Intro guarda el perfil");
    { struct wg_conf c; char e[160]; CK(wg_conf_lee(g_pf[1].conf, &c, e, sizeof e) == 0 && c.puerto == 51820 && c.keepalive == 25 && c.nperm == 2 && !strcmp(c.endpoint, "micasa.duckdns.org"), "a mano: puerto 51820 y keepalive 25 por defecto");
      uint8_t p2[32]; wg_publica(c.priv, p2); CK(!memcmp(p2, pub, 32), "a mano: la clave privada es la que se enseno"); }
    corre_hilo(); tick(1); CK(g_encendidas == 2 && g_activo_pf == 1, "y conecta");
    foto("08_dos_perfiles");
    /* ---- editar: los campos vuelven y la clave se conserva */
    vpn_apaga(); g_activo_pf = -1;
    CK(pulsa(H_BOTON, A_EDITAR0 + 1) && g_modo == MO_FORM && g_editando == 1, "editar");
    CK(!strcmp(g_bf[F_SERVIDOR], "micasa.duckdns.org:51820") && !strcmp(g_bf[F_DIR], "10.6.0.2/32") && !strcmp(g_bf[F_RUTAS], "10.6.0.0/24, 192.168.0.0/24") && !strcmp(g_bf[F_DNS], "10.6.0.1"), "editar: los campos");
    { uint8_t p3[32]; wg_publica(g_priv, p3); CK(!memcmp(p3, pub, 32), "editar: la misma clave"); }
    escribe_en(F_NOMBRE, "Casa (router)");
    CK(pulsa(H_BOTON, A_GUARDAR) && g_npf == 2 && !strcmp(g_pf[1].nombre, "Casa (router)"), "editar sustituye, no duplica");
    corre_hilo();
    /* ---- borrar (dos pulsaciones) */
    vpn_apaga(); g_activo_pf = -1;
    CK(pulsa(H_BOTON, A_BORRAR0 + 0) && g_npf == 2 && g_borrar_armado == 0, "borrar: primero pregunta");
    foto("09_borrar");
    CK(pulsa(H_BOTON, A_BORRAR0 + 0) && g_npf == 1 && !strcmp(g_pf[0].nombre, "Casa (router)") && !strstr(lee_f(ARCHIVO), "Mullvad"), "borrar: fuera (tambien del archivo)");
    /* ---- servidor que no se encuentra */
    {   struct wg_conf c; char e[160]; wg_conf_lee(CONF, &c, e, sizeof e); strcpy(c.endpoint, "nadie.invalid"); pf_pon("Roto", &c, -1); }
    CK(pulsa(H_BOTON, A_CONECTAR0 + 1), "conectar el roto"); corre_hilo(); tick(1); pinta();
    CK(strstr(g_err, "No encuentro el servidor") != 0 && g_est == VPN_APAGADA, "servidor que no existe: aviso");
    foto("10_no_encuentro");
    /* ---- importar desde el gestor de archivos (copia temporal con la clave: se borra al leerla) */
    vfs_write("/tmp/fm_vista.conf", CONF, (uint32_t)strlen(CONF));
    vpn_app_importa("/tmp/fm_vista.conf", "proton-es-12.conf");
    CK(g_modo == MO_PEGAR && !strcmp(g_bf[F_NOMBRE2], "proton-es-12") && !strcmp(g_conf_txt, CONF), "importar: nombre del archivo y su contenido");
    CK(lee_f("/tmp/fm_vista.conf")[0] == 0, "la copia temporal del gestor se vacia");
    foto("11_importado");
    vpn_app_key(27); CK(g_modo == MO_LISTA, "Esc vuelve a la lista");
    CK(vpn_app_key(27) == 0, "Esc en la lista cierra la ventana");
    /* ---- la orden vpn */
    static char o[4096];
    vpn_cmd("", o, sizeof o); CK(strstr(o, "VPN apagada") && strstr(o, "Casa (router)") && strstr(o, "Uso: vpn"), o);
    vfs_write("/home/ana/oficina.conf", CONF, (uint32_t)strlen(CONF));
    vpn_cmd("importa /home/ana/oficina.conf", o, sizeof o); CK(strstr(o, "Perfil guardado: oficina") != 0, o);
    vpn_cmd("importa /no/existe.conf", o, sizeof o); CK(strstr(o, "No puedo leer") != 0, o);
    vfs_write("/tmp/malo.conf", "[Interface]\n", 12); vpn_cmd("importa /tmp/malo.conf", o, sizeof o); CK(strstr(o, "PrivateKey") != 0, o);
    vpn_cmd("conecta", o, sizeof o); CK(strstr(o, "varios perfiles") != 0, o);
    vpn_cmd("conecta oficina", o, sizeof o); CK(strstr(o, "VPN conectada a oficina") && strstr(o, "10.64.12.34") && strstr(o, "Todo el tr"), o);
    vpn_cmd("clave oficina", o, sizeof o);
    { struct wg_conf c; char e[160]; wg_conf_lee(CONF, &c, e, sizeof e); uint8_t p[32]; char k[45]; wg_publica(c.priv, p); wg_clave_b64(p, k); CK(strstr(o, k) != 0, o); }
    vpn_cmd("estado", o, sizeof o); CK(strstr(o, "conectada") && !strstr(o, "Uso:"), o);
    vpn_cmd("desconecta", o, sizeof o); CK(strstr(o, "apagada") && g_est == VPN_APAGADA, o);
    vpn_cmd("conecta nadie", o, sizeof o); CK(strstr(o, "No hay un perfil") != 0, o);
    vpn_cmd("xyz", o, sizeof o); CK(strstr(o, "Uso:") != 0, o);
    /* recargar desde el archivo: los mismos perfiles */
    { int antes = g_npf; g_pf_listo = 0; pf_carga(); CK(g_npf == antes && !strcmp(g_pf[g_npf - 1].nombre, "oficina"), "los perfiles sobreviven al reinicio"); }
    printf("test_vpnapp_371: %d comprobaciones, %d fallos, %d capturas\n", checks, fails, g_shots);
    return fails != 0;
}
