/* SOMA_370_SSH: ver ssh_app.h */
#include <stdint.h>
#include <stddef.h>
#include "ssh_app.h"
#include "rueda.h"   /* SOMA_1304_RUEDA */
#include "ssh_tun.h"
#include "vt_core.h"
#include "ssh_proto.h"
#include "ed25519.h"
#include "fb.h"
#include "web_font.h"
#include "gui_font.h"
#include "textfield.h"
#include "clipboard.h"
#include "mem.h"
#include "idt.h"
#include "fs.h"
#include "thread.h"
#include "tcp.h"
#include "net.h"
#include "rng.h"
#include "llavero.h"

extern int keyboard_ctrl_held(void);
extern int keyboard_shift_held(void);

#define K_WIN   0x000C111Bu
#define K_BAR   0x00131A27u
#define K_LINE  0x00212B3Bu
#define K_CARD  0x00151E2Eu
#define K_TXT   0x00E5EAF2u
#define K_DIM   0x008592A8u
#define K_FAINT 0x00566379u
#define K_ACC   0x0010B981u          /* el color del icono */
#define K_ACC2  0x0038BDF8u
#define K_RED   0x00EF4444u
#define T_FONDO 0x001E1E2Eu
#define T_LETRA 0x00D7DAE0u
#define TB_H 46

/* ---------------------------------------------------------------- cadenas */
static uint32_t sl(const char *s) { uint32_t n = 0; while (s && s[n]) n++; return n; }
static void cat(char *d, const char *s, int max) { int i = (int)sl(d), j = 0; while (s && s[j] && i + 1 < max) d[i++] = s[j++]; if (max > 0) d[i] = 0; }
static void cpy(char *d, const char *s, int max) { if (max <= 0) return; d[0] = 0; cat(d, s, max); }
static void num(char *d, int max, int64_t v) { char t[24]; int n = 0; uint64_t u = v < 0 ? (uint64_t)(-v) : (uint64_t)v; if (v < 0) cat(d, "-", max); do { t[n++] = (char)('0' + u % 10); u /= 10; } while (u && n < 22); char r[24]; for (int i = 0; i < n; i++) r[i] = t[n - 1 - i]; r[n] = 0; cat(d, r, max); }
static char baja(char c) { return c >= 'A' && c <= 'Z' ? (char)(c + 32) : c; }
static int iguales_ci(const char *a, const char *b) { while (*a && baja(*a) == baja(*b)) { a++; b++; } return !*a && !*b; }
static void ip_txt(const uint8_t ip[4], char *o, int cap) { o[0] = 0; for (int i = 0; i < 4; i++) { num(o, cap, ip[i]); if (i < 3) cat(o, ".", cap); } }

int ssh_destino(const char *s, char *u, uint32_t ucap, char *h, uint32_t hcap, uint16_t *puerto)
{
    while (*s == ' ') s++;
    if (ucap) u[0] = 0;
    if (hcap) h[0] = 0;
    *puerto = 22;
    const char *at = 0; for (const char *p = s; *p && *p != ' '; p++) if (*p == '@') at = p;
    const char *hs = s;
    if (at) { uint32_t k = 0; for (const char *p = s; p < at && k + 1 < ucap; p++) u[k++] = *p; u[k] = 0; hs = at + 1; }
    uint32_t k = 0; const char *p = hs;
    for (; *p && *p != ' ' && *p != ':' && k + 1 < hcap; p++) { char c = *p; if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '.' || c == '-' || c == '_')) return -1; h[k++] = c; }
    h[k] = 0;
    if (*p == ':') { p++; uint32_t v = 0; int d = 0; while (*p >= '0' && *p <= '9' && d < 6) { v = v * 10 + (uint32_t)(*p++ - '0'); d++; } if (!d || !v || v > 65535) return -1; *puerto = (uint16_t)v; }
    if (*p && *p != ' ') return -1;
    for (const char *q = u; *q; q++) { char c = *q; if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '.' || c == '-' || c == '_')) return -1; }
    return k ? 0 : -1;
}

/* ---------------------------------------------------------------- equipos, huellas y la clave de SOMA */
#define EQ_MAX 32
struct equipo { char nombre[48], host[128], usuario[64]; uint16_t puerto; };
static struct equipo g_eq[EQ_MAX]; static int g_neq, g_eq_listo;
static void eq_carga(void)
{
    if (g_eq_listo) return;
    g_eq_listo = 1; g_neq = 0;
    uint32_t n = 0; char *b = vfs_read_alloc("/etc/ssh_equipos.conf", &n);
    if (!b) return;
    for (char *l = b; *l && g_neq < EQ_MAX; ) {
        char *fin = l; while (*fin && *fin != '\n') fin++;
        char c = *fin; *fin = 0;
        char *f[4] = { l, 0, 0, 0 }; int k = 1;
        for (char *z = l; *z && k < 4; z++) if (*z == '|') { *z = 0; f[k++] = z + 1; }
        if (k == 4 && f[0][0] && f[1][0]) {
            struct equipo *e = &g_eq[g_neq++];
            cpy(e->nombre, f[0], sizeof e->nombre); cpy(e->host, f[1], sizeof e->host); cpy(e->usuario, f[3], sizeof e->usuario);
            uint32_t v = 0; for (char *z = f[2]; *z >= '0' && *z <= '9'; z++) v = v * 10 + (uint32_t)(*z - '0');
            e->puerto = (uint16_t)(v && v < 65536 ? v : 22);
        }
        *fin = c; l = *fin ? fin + 1 : fin;
    }
    kfree(b);
}
static void eq_guarda(void)
{
    static char b[EQ_MAX * 260]; b[0] = 0;
    for (int i = 0; i < g_neq; i++) { struct equipo *e = &g_eq[i]; cat(b, e->nombre, sizeof b); cat(b, "|", sizeof b); cat(b, e->host, sizeof b); cat(b, "|", sizeof b); num(b, sizeof b, e->puerto); cat(b, "|", sizeof b); cat(b, e->usuario, sizeof b); cat(b, "\n", sizeof b); }
    (void)vfs_write("/etc/ssh_equipos.conf", b, sl(b));
}
static int eq_busca(const char *nombre) { eq_carga(); for (int i = 0; i < g_neq; i++) if (iguales_ci(g_eq[i].nombre, nombre)) return i; return -1; }
static void clave_txt(const char *host, uint16_t p, char *o, int cap) { o[0] = 0; cat(o, host, cap); cat(o, ":", cap); num(o, cap, p); }
/* /etc/ssh_conocidos: "host:puerto huella tipo" */
static int conocido(const char *host, uint16_t p, char huella[64])
{
    huella[0] = 0;
    char k[160]; clave_txt(host, p, k, sizeof k);
    uint32_t n = 0; char *b = vfs_read_alloc("/etc/ssh_conocidos", &n); if (!b) return 0;
    int hay = 0;
    for (char *l = b; *l; ) {
        char *fin = l; while (*fin && *fin != '\n') fin++;
        char c = *fin; *fin = 0;
        char *sp = l; while (*sp && *sp != ' ') sp++;
        if (*sp) { *sp = 0; if (iguales_ci(l, k)) { char *h = sp + 1; uint32_t j = 0; while (h[j] && h[j] != ' ' && j < 63) { huella[j] = h[j]; j++; } huella[j] = 0; hay = 1; } *sp = ' '; }
        *fin = c; l = *fin ? fin + 1 : fin;
    }
    kfree(b);
    return hay;
}
static void conoce(const char *host, uint16_t p, const char *huella, const char *tipo)
{
    char k[160]; clave_txt(host, p, k, sizeof k);
    uint32_t n = 0; char *b = vfs_read_alloc("/etc/ssh_conocidos", &n);
    uint32_t cap = n + 400; char *o = (char *)kmalloc(cap); if (!o) { if (b) kfree(b); return; }
    o[0] = 0;
    if (b) for (char *l = b; *l; ) {                                   /* la entrada vieja de ese equipo, fuera */
        char *fin = l; while (*fin && *fin != '\n') fin++;
        char c = *fin; *fin = 0;
        char *sp = l; while (*sp && *sp != ' ') sp++;
        char s0 = *sp; *sp = 0; int es = iguales_ci(l, k); *sp = s0;
        if (!es && l[0]) { cat(o, l, (int)cap); cat(o, "\n", (int)cap); }
        *fin = c; l = *fin ? fin + 1 : fin;
    }
    cat(o, k, (int)cap); cat(o, " ", (int)cap); cat(o, huella, (int)cap); cat(o, " ", (int)cap); cat(o, tipo, (int)cap); cat(o, "\n", (int)cap);
    (void)vfs_write("/etc/ssh_conocidos", o, sl(o));
    kfree(o); if (b) kfree(b);
}
static uint8_t g_semilla[32]; static int g_hay_semilla;
static void clave_asegura(void)
{
    if (g_hay_semilla) return;
    uint32_t n = 0; char *b = vfs_read_alloc("/etc/ssh_clave_soma", &n);
    if (b && n >= 64) {
        int ok = 1;
        for (int i = 0; i < 32 && ok; i++) { int v = 0; for (int j = 0; j < 2; j++) { char c = b[2 * i + j]; int d = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1; if (d < 0) ok = 0; v = v * 16 + d; } g_semilla[i] = (uint8_t)v; }
        if (ok) g_hay_semilla = 1;
    }
    if (b) { for (uint32_t i = 0; i < n; i++) ((volatile char *)b)[i] = 0; kfree(b); }
    if (g_hay_semilla) return;
    if (llavero_existe() && !llavero_abierto()) return;             /* SOMA_397_CLAVES_RED: esta en el llavero cerrado: no inventar otra */
    rng_bytes(g_semilla, 32);
    char h[65]; static const char X[] = "0123456789abcdef";
    for (int i = 0; i < 32; i++) { h[2 * i] = X[g_semilla[i] >> 4]; h[2 * i + 1] = X[g_semilla[i] & 15]; }
    h[64] = 0;
    if (vfs_write("/etc/ssh_clave_soma", h, 64) >= 0) g_hay_semilla = 1;
    for (int i = 0; i < 65; i++) ((volatile char *)h)[i] = 0;
}
static void clave_publica(char *o, uint32_t cap)
{
    clave_asegura();
    if (!g_hay_semilla) { cpy(o, "(la clave de SOMA est\303\241 en el llavero: desbloquea la sesi\303\263n)", (int)cap); return; }   /* SOMA_397_CLAVES_RED */
    uint8_t pub[32]; ed25519_publica(g_semilla, pub);
    ssh_linea_publica(pub, "soma@SOMA", o, cap);
}

/* ---------------------------------------------------------------- buscar en la red local */
struct hallado { uint8_t ip[4]; char banner[64]; };
static struct hallado g_red[64]; static volatile int g_nred, g_buscando, g_red_total, g_red_hecho;
static void lee_banner(int h, char *o, int cap)
{
    o[0] = 0; char b[256]; int n = tcp_recv(h, b, sizeof b - 1, 900);
    if (n <= 0) return;
    int k = 0; for (int i = 0; i < n && b[i] != '\r' && b[i] != '\n' && k + 1 < cap; i++) o[k++] = (uint8_t)b[i] < 32 || (uint8_t)b[i] > 126 ? '?' : b[i];
    o[k] = 0;
}
static void busca(void)
{
    static uint8_t ips[64][4];
    g_nred = 0; g_red_hecho = 0; g_red_total = 0;
    int n = arp_barrido(ips, 64, 1500);
    int hay_gw = 0; for (int i = 0; i < n; i++) if (ips[i][0] == net_gateway[0] && ips[i][1] == net_gateway[1] && ips[i][2] == net_gateway[2] && ips[i][3] == net_gateway[3]) hay_gw = 1;
    if (!hay_gw && n < 64 && (net_gateway[0] | net_gateway[1] | net_gateway[2] | net_gateway[3])) { for (int j = 0; j < 4; j++) ips[n][j] = net_gateway[j]; n++; }
    g_red_total = n;
    for (int i = 0; i < n; i++) {
        net_client_lock(); int h = tcp_connect(ips[i], 22, 900); net_client_unlock();
        if (h >= 0) {
            int k = g_nred;
            if (k < 64) { for (int j = 0; j < 4; j++) g_red[k].ip[j] = ips[i][j]; lee_banner(h, g_red[k].banner, sizeof g_red[k].banner); __atomic_thread_fence(__ATOMIC_SEQ_CST); g_nred = k + 1; }
            tcp_close(h);
        }
        g_red_hecho = i + 1;
    }
}
static void busca_hilo(void *a) { (void)a; busca(); g_buscando = 0; }

/* ---------------------------------------------------------------- estado de la ventana */
enum { MO_LISTA, MO_FORM, MO_CONECTA, MO_TERM, MO_CLAVE };
enum { H_NADA, H_BOTON, H_CAMPO, H_TERM, H_VBAR };
enum { A_NUEVO = 1, A_BUSCAR, A_CLAVE, A_VOLVER, A_GUARDAR, A_CANCELAR, A_CONFIAR, A_NO_CONFIAR, A_ENTRAR, A_DESCONECTAR, A_COPIAR, A_PEGAR,
       A_ZMAS, A_ZMENOS, A_COPIAR_CLAVE, A_RECONECTAR, A_CERRAR_AVISO,
       A_CONECTAR0 = 100, A_EDITAR0 = 200, A_BORRAR0 = 300, A_RED0 = 400, A_INSTALAR0 = 500 };
struct hit { int x, y, w, h, tipo, val; };
#define MAXH 200
static struct hit g_hit[MAXH]; static int g_nh;
static void hit(int x, int y, int w, int h, int tipo, int val) { if (g_nh < MAXH) { struct hit *t = &g_hit[g_nh++]; t->x = x; t->y = y; t->w = w; t->h = h; t->tipo = tipo; t->val = val; } }
static int g_init, g_modo = MO_LISTA;
static uint32_t g_ver = 1;
static char g_msg[240]; static uint64_t g_msg_t; static int g_msg_err;
/* formulario */
static struct tfield g_tf[4]; static char g_bf[4][128]; static int g_foco; static int g_editando = -1;
static char g_clave[128]; static int g_clave_n;               /* el campo de la contrasena (se pinta con puntos) */
static int g_borrar_armado = -1;
/* sesion */
static struct ssht *g_t; static struct vt g_vt; static int g_vt_ok;
static char g_host[128], g_usuario[64], g_titulo[200]; static uint16_t g_puerto;
static char g_huella[64], g_tipo[32], g_version[96], g_err[160], g_banner[512];
static int g_estado = 99, g_instalar, g_terminada, g_salida;
static int g_px = 15, g_cw = 9, g_ch = 20, g_tx0, g_ty0, g_tcols, g_tfilas;
static int g_sel, g_sel_f0, g_sel_c0, g_sel_f1, g_sel_c1, g_arrastra, g_held_ant;
static char g_salida_txt[4096]; static int g_salida_n;          /* lo que devolvio "Instalar mi clave" */

static void avisa_t(const char *m, int err) { cpy(g_msg, m, sizeof g_msg); g_msg_t = timer_get_uptime_ms(); g_msg_err = err; ++g_ver; }
static void avisa(const char *m) { avisa_t(m, 0); }
static void error(const char *m) { avisa_t(m, 1); }
static int g_wf = -1;
static int has_wf(void) { if (g_wf < 0) g_wf = wf_init() ? 1 : 0; return g_wf; }
static int tw(const char *s, int px, int fl) { int n = (int)sl(s); return has_wf() ? wf_width(s, (uint32_t)n, px, fl) : n * 8; }
static void tx(int x, int top, int h, const char *s, int px, uint32_t col, int fl)
{
    int n = (int)sl(s); if (!n) return;
    if (has_wf()) { int p = wf_ui_px(px); wf_draw(x, top + (h + (p * 72) / 100) / 2, s, (uint32_t)n, px, col, fl, 255); return; }
    font_draw_string((uint32_t)(x < 0 ? 0 : x), (uint32_t)(top + (h - 10) / 2 < 0 ? 0 : top + (h - 10) / 2), s, col, 1);
}
static void txc(int x, int y, int w, int h, const char *s, int px, uint32_t col, int fl) { if (w <= 0 || h <= 0) return; fb_set_clip(x, y, w, h); tx(x, y, h, s, px, col, fl); fb_reset_clip(); }
static void rect(int x, int y, int w, int h, uint32_t c) { if (w > 0 && h > 0) { if (x < 0) { w += x; x = 0; } if (y < 0) { h += y; y = 0; } if (w > 0 && h > 0) fb_fill_rect((uint32_t)x, (uint32_t)y, (uint32_t)w, (uint32_t)h, c); } }
static int boton(int x, int y, int w, const char *t, int on, int val, uint32_t col)
{
    if (!w) w = tw(t, 13, 0) + 24;
    fb_fill_rrect_aa(x, y, w, 30, 7, on ? 0xFF1A3558u : 0xFF151E2Eu);
    tx(x + (w - tw(t, 13, 0)) / 2, y, 30, t, 13, col ? col : on ? K_ACC2 : K_TXT, 0);
    hit(x, y, w, 30, H_BOTON, val);
    return w;
}

void ssh_app_init(void)
{
    if (g_init) return;
    g_init = 1;
    for (int i = 0; i < 4; i++) tf_init(&g_tf[i], g_bf[i], sizeof g_bf[i], 0);
    eq_carga();
}
uint32_t ssh_app_version(void) { return g_ver; }

/* ---------------------------------------------------------------- conectar */
static void suelta_sesion(void)
{
    if (g_t) { ssht_cierra(g_t); g_t = 0; }
    g_estado = 99;
}
static void conecta(const char *host, uint16_t puerto, const char *usuario, const char *titulo, int instalar)
{
    suelta_sesion();
    clave_asegura();
    cpy(g_host, host, sizeof g_host); cpy(g_usuario, usuario, sizeof g_usuario); g_puerto = puerto ? puerto : 22;
    cpy(g_titulo, titulo && titulo[0] ? titulo : host, sizeof g_titulo);
    char huella[64]; conocido(g_host, g_puerto, huella);
    if (!g_vt_ok) { if (vt_init(&g_vt, 100, 30)) { error("Sin memoria para la terminal."); return; } g_vt_ok = 1; }
    vt_reinicia(&g_vt);
    g_instalar = instalar; g_terminada = 0; g_salida = -1; g_salida_n = 0; g_salida_txt[0] = 0; g_err[0] = 0; g_banner[0] = 0; g_huella[0] = 0;
    char exec[600]; exec[0] = 0;
    if (instalar && !g_hay_semilla) { error("La clave de SOMA est\303\241 en el llavero: desbloquea la sesi\303\263n."); return; }   /* SOMA_397_CLAVES_RED */
    if (instalar) {
        char pub[160]; clave_publica(pub, sizeof pub);
        cpy(exec, "umask 077; mkdir -p ~/.ssh && touch ~/.ssh/authorized_keys && (grep -qxF '", sizeof exec); cat(exec, pub, sizeof exec);
        cat(exec, "' ~/.ssh/authorized_keys || echo '", sizeof exec); cat(exec, pub, sizeof exec); cat(exec, "' >> ~/.ssh/authorized_keys) && echo CLAVE_SOMA_INSTALADA", sizeof exec);
    }
    struct ssht_param p = { g_host, g_puerto, g_usuario, g_clave_n ? g_clave : "", g_hay_semilla ? g_semilla : 0, huella, instalar ? exec : 0,
                            g_tcols > 10 ? g_tcols : 100, g_tfilas > 4 ? g_tfilas : 30 };
    char err[200];
    g_t = ssht_abre(&p, err, sizeof err);
    for (int i = 0; i < (int)sizeof g_clave; i++) ((volatile char *)g_clave)[i] = 0;
    g_clave_n = 0;
    if (!g_t) { error(err); return; }
    g_modo = MO_CONECTA; g_estado = SSHT_E_CONECTANDO; g_sel = 0; ++g_ver;
}
static void conecta_eq(int i, int instalar)
{
    if (i < 0 || i >= g_neq) return;
    if (!g_eq[i].usuario[0]) { error("Pon el usuario de ese equipo (Editar)."); return; }
    conecta(g_eq[i].host, g_eq[i].puerto, g_eq[i].usuario, g_eq[i].nombre, instalar);
}
void ssh_app_conecta(const char *equipo)
{
    ssh_app_init();
    if (!equipo || !*equipo) { g_modo = MO_LISTA; ++g_ver; return; }
    int i = eq_busca(equipo);
    if (i >= 0) { conecta_eq(i, 0); return; }
    char u[64], h[128]; uint16_t p;
    if (ssh_destino(equipo, u, sizeof u, h, sizeof h, &p) == 0 && u[0]) conecta(h, p, u, 0, 0);
    else error("No conozco ese equipo: a\303\261\303\241delo en la lista o escribe usuario@direcci\303\263n.");
}
/* la salida que llega, a la terminal; y lo que la terminal contesta (DA, DSR), al equipo */
static int bombea(void)
{
    if (!g_t) return 0;
    int r = 0; static uint8_t b[16384];
    for (int k = 0; k < 16; k++) {
        int n = ssht_recibe(g_t, b, sizeof b);
        if (n <= 0) break;
        r = 1;
        if (g_instalar) { for (int i = 0; i < n && g_salida_n + 1 < (int)sizeof g_salida_txt; i++) g_salida_txt[g_salida_n++] = (char)b[i]; g_salida_txt[g_salida_n] = 0; }
        else vt_escribe(&g_vt, b, (uint32_t)n);
    }
    if (g_vt.respn) { (void)ssht_envia(g_t, g_vt.resp, (uint32_t)g_vt.respn); g_vt.respn = 0; }
    return r;
}
int ssh_app_tick(void)
{
    int r = 0;
    if (g_msg[0] && timer_get_uptime_ms() - g_msg_t > (g_msg_err ? 12000u : 6000u)) { g_msg[0] = 0; r = 1; }
    if (g_buscando || (g_nred && r)) r = 1;
    if (g_t) {
        if (bombea()) r = 1;
        int e = ssht_estado(g_t);
        if (e != g_estado) {
            g_estado = e; r = 1;
            ssht_info(g_t, g_huella, g_tipo, g_version, g_err, g_banner);
            if (e == SSHT_E_LISTO && !g_instalar) { g_modo = MO_TERM; g_sel = 0; }
            if (e == SSHT_E_CLAVE) { g_clave_n = 0; g_clave[0] = 0; }
            if (e == SSHT_E_CERRADO || e == SSHT_E_ERROR) {
                (void)bombea();
                g_salida = ssht_salida(g_t); g_terminada = 1;
                ssht_cierra(g_t); g_t = 0;
                if (g_instalar && e == SSHT_E_CERRADO) {
                    int bien = 0; static const char M[] = "CLAVE_SOMA_INSTALADA"; for (const char *z = g_salida_txt; *z && !bien; z++) { int j = 0; while (M[j] && z[j] == M[j]) j++; if (!M[j]) bien = 1; }
                    if (bien) { avisa("Clave de SOMA instalada: ya entras sin contrase\303\261a."); g_modo = MO_LISTA; }
                    else if (!g_err[0]) cpy(g_err, "No se pudo instalar la clave (el equipo contest\303\263 otra cosa).", sizeof g_err);
                }
            }
        }
    }
    if (r) ++g_ver;
    return r;
}

/* ---------------------------------------------------------------- pintar la terminal */
static uint32_t col_de(uint32_t c, int fondo) { return c == VT_DEF ? (fondo ? T_FONDO : T_LETRA) : c; }
static void utf8(uint32_t cp, char *o)
{
    if (cp < 0x80) { o[0] = (char)cp; o[1] = 0; }
    else if (cp < 0x800) { o[0] = (char)(0xC0 | cp >> 6); o[1] = (char)(0x80 | (cp & 63)); o[2] = 0; }
    else if (cp < 0x10000) { o[0] = (char)(0xE0 | cp >> 12); o[1] = (char)(0x80 | (cp >> 6 & 63)); o[2] = (char)(0x80 | (cp & 63)); o[3] = 0; }
    else { o[0] = (char)(0xF0 | cp >> 18); o[1] = (char)(0x80 | (cp >> 12 & 63)); o[2] = (char)(0x80 | (cp >> 6 & 63)); o[3] = (char)(0x80 | (cp & 63)); o[4] = 0; }
}
/* lineas de caja y bloques: se dibujan (la fuente no siempre los trae y asi casan entre celdas). 1 si lo dibujo */
static int caja(uint32_t cp, int x, int y, int w, int h, uint32_t c)
{
    int t = w / 9 < 1 ? 1 : w / 9, cx = x + w / 2 - t / 2, cy = y + h / 2 - t / 2;
    if (cp >= 0x2580 && cp <= 0x259F) {
        switch (cp) {
        case 0x2580: rect(x, y, w, h / 2, c); return 1;
        case 0x2584: rect(x, y + h / 2, w, h - h / 2, c); return 1;
        case 0x2588: rect(x, y, w, h, c); return 1;
        case 0x258C: rect(x, y, w / 2, h, c); return 1;
        case 0x2590: rect(x + w / 2, y, w - w / 2, h, c); return 1;
        case 0x2591: case 0x2592: case 0x2593: fb_fill_rect_alpha(x, y, w, h, (uint32_t)(cp == 0x2591 ? 0x40 : cp == 0x2592 ? 0x80 : 0xC0) << 24 | c); return 1;
        default: return 0;
        }
    }
    if (cp < 0x2500 || cp > 0x257F) return 0;
    /* izquierda, derecha, arriba, abajo; 1 sencilla, 2 gruesa, 3 doble */
    static const struct { uint16_t cp; uint8_t l, r, u, d; } T[] = {
        { 0x2500, 1, 1, 0, 0 }, { 0x2501, 2, 2, 0, 0 }, { 0x2502, 0, 0, 1, 1 }, { 0x2503, 0, 0, 2, 2 }, { 0x250C, 0, 1, 0, 1 }, { 0x250F, 0, 2, 0, 2 },
        { 0x2510, 1, 0, 0, 1 }, { 0x2513, 2, 0, 0, 2 }, { 0x2514, 0, 1, 1, 0 }, { 0x2517, 0, 2, 2, 0 }, { 0x2518, 1, 0, 1, 0 }, { 0x251B, 2, 0, 2, 0 },
        { 0x251C, 0, 1, 1, 1 }, { 0x2523, 0, 2, 2, 2 }, { 0x2524, 1, 0, 1, 1 }, { 0x252B, 2, 0, 2, 2 }, { 0x252C, 1, 1, 0, 1 }, { 0x2533, 2, 2, 0, 2 },
        { 0x2534, 1, 1, 1, 0 }, { 0x253B, 2, 2, 2, 0 }, { 0x253C, 1, 1, 1, 1 }, { 0x254B, 2, 2, 2, 2 }, { 0x2550, 3, 3, 0, 0 }, { 0x2551, 0, 0, 3, 3 },
        { 0x2552, 0, 3, 0, 1 }, { 0x2553, 0, 1, 0, 3 }, { 0x2554, 0, 3, 0, 3 }, { 0x2555, 3, 0, 0, 1 }, { 0x2556, 1, 0, 0, 3 }, { 0x2557, 3, 0, 0, 3 },
        { 0x2558, 0, 3, 1, 0 }, { 0x2559, 0, 1, 3, 0 }, { 0x255A, 0, 3, 3, 0 }, { 0x255B, 3, 0, 1, 0 }, { 0x255C, 1, 0, 3, 0 }, { 0x255D, 3, 0, 3, 0 },
        { 0x255E, 0, 3, 1, 1 }, { 0x255F, 0, 1, 3, 3 }, { 0x2560, 0, 3, 3, 3 }, { 0x2561, 3, 0, 1, 1 }, { 0x2562, 1, 0, 3, 3 }, { 0x2563, 3, 0, 3, 3 },
        { 0x2564, 3, 3, 0, 1 }, { 0x2565, 1, 1, 0, 3 }, { 0x2566, 3, 3, 0, 3 }, { 0x2567, 3, 3, 1, 0 }, { 0x2568, 1, 1, 3, 0 }, { 0x2569, 3, 3, 3, 0 },
        { 0x256A, 3, 3, 1, 1 }, { 0x256B, 1, 1, 3, 3 }, { 0x256C, 3, 3, 3, 3 }, { 0x256D, 0, 1, 0, 1 }, { 0x256E, 1, 0, 0, 1 }, { 0x256F, 1, 0, 1, 0 },
        { 0x2570, 0, 1, 1, 0 }, { 0x2574, 1, 0, 0, 0 }, { 0x2575, 0, 0, 1, 0 }, { 0x2576, 0, 1, 0, 0 }, { 0x2577, 0, 0, 0, 1 } };
    for (unsigned i = 0; i < sizeof T / sizeof T[0]; i++) if (T[i].cp == cp) {
        int g = t * 2;
        #define TRAZO(k, H) do { if ((k) == 3) { if (H) { rect(xa, cy - t, xb - xa, t, c); rect(xa, cy + t, xb - xa, t, c); } else { rect(cx - t, ya, t, yb - ya, c); rect(cx + t, ya, t, yb - ya, c); } } \
                             else if (k) { int tt = (k) == 2 ? g : t; if (H) rect(xa, cy - (tt - t) / 2, xb - xa, tt, c); else rect(cx - (tt - t) / 2, ya, tt, yb - ya, c); } } while (0)
        int xa, xb, ya, yb;
        xa = x; xb = cx + t; ya = 0; yb = 0; TRAZO(T[i].l, 1);
        xa = cx; xb = x + w; TRAZO(T[i].r, 1);
        ya = y; yb = cy + t; xa = xb = 0; TRAZO(T[i].u, 0);
        ya = cy; yb = y + h; TRAZO(T[i].d, 0);
        #undef TRAZO
        return 1;
    }
    return 0;
}
static int en_sel(int f, int c)
{
    if (!g_sel) return 0;
    int f0 = g_sel_f0, c0 = g_sel_c0, f1 = g_sel_f1, c1 = g_sel_c1;
    if (f0 > f1 || (f0 == f1 && c0 > c1)) { int a = f0, b = c0; f0 = f1; c0 = c1; f1 = a; c1 = b; }
    if (f < f0 || f > f1) return 0;
    if (f == f0 && c < c0) return 0;
    if (f == f1 && c > c1) return 0;
    return 1;
}
static void pinta_terminal(int x, int y, int w, int h, int focused)
{
    rect(x, y, w, h, T_FONDO);
    int fl = WF_RAW | WF_MONO;
    if (has_wf()) { g_cw = (wf_width64("M", 1, g_px, fl) + 63) / 64; if (g_cw < 4) g_cw = 4; } else g_cw = 8;
    g_ch = g_px * 135 / 100 + 1;
    int pad = 6;
    int cols = (w - 2 * pad - 10) / g_cw, filas = (h - 2 * pad) / g_ch;
    if (cols < 10) cols = 10;
    if (filas < 4) filas = 4;
    if (cols != g_vt.cols || filas != g_vt.filas) { vt_tamano(&g_vt, cols, filas); if (g_t) ssht_tamano(g_t, cols, filas); }
    g_tcols = cols; g_tfilas = filas; g_tx0 = x + pad; g_ty0 = y + pad;
    hit(x, y, w - 10, h, H_TERM, 0);
    int asc = has_wf() ? wf_ascent(g_px) : g_px;
    int base = (g_ch - g_px) / 2 + asc;
    fb_set_clip(x, y, w, h);
    for (int f = 0; f < filas; f++) {
        int yy = g_ty0 + f * g_ch;
        for (int c = 0; c < cols; ) {
            const struct vt_celda *z = vt_celda(&g_vt, f, c);
            uint32_t fg = col_de(z->fg, 0), bg = col_de(z->bg, 1);
            if (z->at & VTA_INVERSO) { uint32_t t = fg; fg = bg; bg = t; }
            if (en_sel(f, c)) { bg = 0x003A5A8Cu; }
            if (z->at & VTA_NEGRITA && z->fg != VT_DEF) { for (int i = 0; i < 8; i++) if (fg == vt_paleta(i)) { fg = vt_paleta(i + 8); break; } }
            if (z->at & VTA_TENUE) fg = (fg >> 1) & 0x7F7F7F;
            int ancho = (c + 1 < cols && vt_celda(&g_vt, f, c + 1)->cp == 0) ? 2 : 1;
            int xx = g_tx0 + c * g_cw;
            if (bg != T_FONDO) rect(xx, yy, g_cw * ancho, g_ch, bg);
            uint32_t cp = z->cp;
            if (cp && cp != ' ' && !(z->at & VTA_OCULTO)) {
                if (!caja(cp, xx, yy, g_cw * ancho, g_ch, fg)) {
                    char u[5]; utf8(cp, u);
                    if (has_wf()) wf_draw(xx, yy + base, u, sl(u), g_px, fg, fl | ((z->at & VTA_NEGRITA) ? WF_BOLD : 0) | ((z->at & VTA_CURSIVA) ? WF_ITALIC : 0), 255);
                    else font_draw_string((uint32_t)xx, (uint32_t)yy, u, fg, 1);
                }
            }
            if (z->at & VTA_SUBRAYA) rect(xx, yy + base + 2, g_cw * ancho, 1, fg);
            if (z->at & VTA_TACHADO) rect(xx, yy + g_ch / 2, g_cw * ancho, 1, fg);
            c += ancho;
        }
    }
    /* cursor */
    if (g_vt.cursor_visible && !g_vt.vista && g_modo == MO_TERM) {
        int xx = g_tx0 + g_vt.cx * g_cw, yy = g_ty0 + g_vt.cy * g_ch;
        if (focused) fb_fill_rect_alpha(xx, yy, g_cw, g_ch, 0xA0D7DAE0u);
        else { rect(xx, yy, g_cw, 1, T_LETRA); rect(xx, yy + g_ch - 1, g_cw, 1, T_LETRA); rect(xx, yy, 1, g_ch, T_LETRA); rect(xx + g_cw - 1, yy, 1, g_ch, T_LETRA); }
    }
    /* barra del historial */
    if (g_vt.hist_n && !g_vt.en_alt) {
        int total = g_vt.hist_n + filas, bh = h * filas / total; if (bh < 24) bh = 24;
        int by = y + (h - bh) - (int)((int64_t)(h - bh) * g_vt.vista / (g_vt.hist_n ? g_vt.hist_n : 1));
        fb_fill_rrect_aa(x + w - 8, by, 5, bh, 2, g_vt.vista ? 0xAAFFFFFFu : 0x40FFFFFFu);
        hit(x + w - 12, y, 12, h, H_VBAR, 0);
    }
    fb_reset_clip();
}

/* ---------------------------------------------------------------- pintar el resto */
static void tarjeta(int x, int y, int w, int h) { fb_fill_rrect_aa(x, y, w, h, 12, 0xFF151E2Eu); }
static void campo(int x, int y, int w, const char *etq, int i)
{
    tx(x, y, 20, etq, 12, K_DIM, 0);
    tf_render(&g_tf[i], x, y + 20, w, 30, g_foco == i, "", K_TXT);
    hit(x, y + 20, w, 30, H_CAMPO, i);
}
static void campo_clave(int x, int y, int w, const char *etq, int foco)
{
    tx(x, y, 20, etq, 12, K_DIM, 0);
    fb_fill_rrect_aa(x, y + 20, w, 30, 6, 0xFF0B1220u);
    fb_stroke_rrect_aa(x, y + 20, w, 30, 6, foco ? 0xFF38BDF8u : 0xFF2A3446u);
    char p[200]; p[0] = 0; int n = 0; for (int i = 0; i < g_clave_n; i++) if (((uint8_t)g_clave[i] & 0xC0) != 0x80) n++;
    for (int i = 0; i < n && i < 60; i++) cat(p, "\342\200\242", sizeof p);
    if (foco) cat(p, "|", sizeof p);
    tx(x + 10, y + 20, 30, p, 13, K_TXT, 0);
    hit(x, y + 20, w, 30, H_CAMPO, 4);
}
static void pinta_lista(int x, int y, int w, int h)
{
    int cx = x + 24, cw = w - 48; if (cw > 900) { cx = x + (w - 900) / 2; cw = 900; }
    int yy = y + 18;
    tx(cx, yy, 30, "Equipos", 20, K_TXT, WF_BOLD); yy += 40;
    if (!g_neq) { txc(cx, yy, cw, 24, "Todav\303\255a no hay equipos. A\303\261ade uno o b\303\272scalos en tu red.", 13, K_DIM, 0); yy += 34; }
    for (int i = 0; i < g_neq && yy + 64 < y + h; i++) {
        struct equipo *e = &g_eq[i];
        tarjeta(cx, yy, cw, 58);
        fb_fill_rrect_aa(cx + 14, yy + 15, 28, 28, 7, 0xFF0F3D33u); tx(cx + 21, yy + 15, 28, ">_", 12, K_ACC, WF_BOLD);
        txc(cx + 54, yy + 7, cw - 420, 24, e->nombre, 15, K_TXT, WF_BOLD);
        char d[260]; d[0] = 0; if (e->usuario[0]) { cat(d, e->usuario, sizeof d); cat(d, "@", sizeof d); } cat(d, e->host, sizeof d); if (e->puerto != 22) { cat(d, ":", sizeof d); num(d, sizeof d, e->puerto); }
        char hu[64]; if (conocido(e->host, e->puerto, hu)) cat(d, "   \302\267   huella conocida", sizeof d);
        txc(cx + 54, yy + 30, cw - 420, 20, d, 12, K_DIM, 0);
        int bx = cx + cw - 12;
        bx -= 84; boton(bx, yy + 14, 80, "Conectar", 1, A_CONECTAR0 + i, 0);
        bx -= 64; boton(bx, yy + 14, 60, "Editar", 0, A_EDITAR0 + i, 0);
        bx -= 118; boton(bx, yy + 14, 114, "Instalar clave", 0, A_INSTALAR0 + i, 0x0086EFACu);
        bx -= (g_borrar_armado == i ? 96 : 34); boton(bx, yy + 14, g_borrar_armado == i ? 92 : 30, g_borrar_armado == i ? "\302\277Borrar?" : "\303\227", g_borrar_armado == i, A_BORRAR0 + i, g_borrar_armado == i ? K_RED : K_DIM);
        yy += 66;
    }
    /* lo hallado en la red */
    if (g_buscando || g_nred || g_red_total) {
        yy += 10;
        char t[120]; t[0] = 0; cat(t, "En tu red", sizeof t);
        if (g_buscando) { cat(t, g_red_total ? " \342\200\224 probando " : " \342\200\224 preguntando a la red\342\200\246", sizeof t); if (g_red_total) { num(t, sizeof t, g_red_hecho); cat(t, " de ", sizeof t); num(t, sizeof t, g_red_total); } }
        else { cat(t, " \342\200\224 ", sizeof t); num(t, sizeof t, g_nred); cat(t, g_nred == 1 ? " equipo con SSH" : " equipos con SSH", sizeof t); }
        tx(cx, yy, 30, t, 15, K_TXT, WF_BOLD); yy += 36;
        int n = g_nred;
        for (int i = 0; i < n && yy + 46 < y + h; i++) {
            tarjeta(cx, yy, cw, 42);
            char ip[20]; ip_txt(g_red[i].ip, ip, sizeof ip);
            tx(cx + 16, yy, 42, ip, 14, K_TXT, WF_BOLD);
            txc(cx + 150, yy, cw - 300, 42, g_red[i].banner[0] ? g_red[i].banner : "SSH", 12, K_DIM, 0);
            boton(cx + cw - 110, yy + 6, 96, "A\303\261adir", 0, A_RED0 + i, 0);
            yy += 48;
        }
    }
}
static void pinta_form(int x, int y, int w, int h)
{
    (void)h;
    int cw = 520, cx = x + (w - cw) / 2, yy = y + 30;
    tarjeta(cx - 24, yy - 14, cw + 48, 430);
    tx(cx, yy, 30, g_editando >= 0 ? "Editar equipo" : "Equipo nuevo", 18, K_TXT, WF_BOLD); yy += 44;
    campo(cx, yy, cw, "Nombre (como quieras llamarlo)", 0); yy += 60;
    campo(cx, yy, cw - 120, "Direcci\303\263n (IP o nombre en la red)", 1); campo(cx + cw - 104, yy, 104, "Puerto", 2); yy += 60;
    campo(cx, yy, cw, "Usuario", 3); yy += 60;
    campo_clave(cx, yy, cw, "Contrase\303\261a (solo para esta vez; no se guarda)", g_foco == 4); yy += 70;
    int bx = cx + cw;
    bx -= 170; boton(bx, yy, 170, "Guardar y conectar", 1, A_GUARDAR, 0);
    bx -= 110; boton(bx, yy, 100, "Cancelar", 0, A_CANCELAR, 0);
}
static void pinta_conecta(int x, int y, int w, int h)
{
    int cw = 640, cx = x + (w - cw) / 2, yy = y + h / 2 - 150;
    if (cx < x + 10) { cx = x + 10; cw = w - 20; }
    tarjeta(cx - 24, yy - 20, cw + 48, 300);
    char t[300]; t[0] = 0; cat(t, g_instalar ? "Instalar la clave de SOMA en " : "Conectar con ", sizeof t); cat(t, g_titulo, sizeof t);
    txc(cx, yy, cw, 30, t, 17, K_TXT, WF_BOLD); yy += 40;
    char d[300]; d[0] = 0; cat(d, g_usuario, sizeof d); cat(d, "@", sizeof d); cat(d, g_host, sizeof d); if (g_puerto != 22) { cat(d, ":", sizeof d); num(d, sizeof d, g_puerto); }
    txc(cx, yy, cw, 20, d, 12, K_DIM, 0); yy += 34;
    if (g_terminada || g_estado == SSHT_E_ERROR) {
        txc(cx, yy, cw, 24, g_err[0] ? g_err : "La conexi\303\263n se ha cerrado.", 14, K_RED, 0); yy += 30;
        if (g_huella[0]) { char hu[120]; hu[0] = 0; cat(hu, g_tipo, sizeof hu); cat(hu, "  ", sizeof hu); cat(hu, g_huella, sizeof hu); txc(cx, yy, cw, 20, hu, 12, K_DIM, 0); yy += 26; }
        if (g_instalar && g_salida_txt[0]) { txc(cx, yy, cw, 20, g_salida_txt, 12, K_DIM, 0); yy += 26; }
        yy += 20;
        boton(cx + cw - 110, yy, 110, "Volver", 1, A_VOLVER, 0);
        if (!g_instalar) boton(cx + cw - 240, yy, 120, "Reintentar", 0, A_RECONECTAR, 0);
        return;
    }
    if (g_estado == SSHT_E_HUELLA) {
        txc(cx, yy, cw, 22, "Es la primera vez que te conectas a este equipo. Comprueba que su huella es esta", 13, K_TXT, 0); yy += 24;
        txc(cx, yy, cw, 22, "(en el equipo: ssh-keygen -lf /etc/ssh/ssh_host_*_key.pub):", 12, K_DIM, 0); yy += 34;
        fb_fill_rrect_aa(cx, yy, cw, 44, 8, 0xFF0B1220u);
        char hu[120]; hu[0] = 0; cat(hu, g_tipo, sizeof hu); cat(hu, "   ", sizeof hu); cat(hu, g_huella, sizeof hu);
        txc(cx + 14, yy, cw - 28, 44, hu, 13, 0x00FDE68Au, WF_MONO); yy += 64;
        boton(cx + cw - 170, yy, 170, "Confiar y conectar", 1, A_CONFIAR, 0);
        boton(cx + cw - 290, yy, 110, "Cancelar", 0, A_NO_CONFIAR, 0);
        return;
    }
    if (g_estado == SSHT_E_CLAVE) {
        if (g_err[0]) { txc(cx, yy, cw, 20, g_err, 13, K_RED, 0); yy += 26; }
        campo_clave(cx, yy, cw, "Contrase\303\261a", 1); yy += 70;
        boton(cx + cw - 110, yy, 110, "Entrar", 1, A_ENTRAR, 0);
        boton(cx + cw - 230, yy, 110, "Cancelar", 0, A_NO_CONFIAR, 0);
        if (!g_instalar) { char k[200]; k[0] = 0; cat(k, "Consejo: \302\253Instalar clave\302\273 en la lista y no volver\303\241s a escribirla.", sizeof k); txc(cx, yy + 44, cw, 20, k, 12, K_DIM, 0); }
        return;
    }
    static const char *const P[] = { "Conectando", "Conectando.", "Conectando..", "Conectando..." };
    txc(cx, yy, cw, 24, g_estado == SSHT_E_ENTRANDO ? "Entrando\342\200\246" : g_estado == SSHT_E_LISTO ? "Instalando la clave\342\200\246" : P[(timer_get_uptime_ms() / 400) % 4], 14, K_TXT, 0);
    yy += 40; boton(cx + cw - 110, yy, 110, "Cancelar", 0, A_NO_CONFIAR, 0);
}
static void pinta_clave(int x, int y, int w, int h)
{
    (void)h;
    int cw = 760, cx = x + (w - cw) / 2, yy = y + 40;
    if (cx < x + 10) { cx = x + 10; cw = w - 20; }
    tarjeta(cx - 24, yy - 20, cw + 48, 260);
    tx(cx, yy, 30, "La clave de SOMA", 18, K_TXT, WF_BOLD); yy += 40;
    txc(cx, yy, cw, 20, "Con ella entras en tus equipos sin escribir la contrase\303\261a. Esta es la parte p\303\272blica (la privada no sale de SOMA):", 12, K_DIM, 0); yy += 30;
    char pub[200]; clave_publica(pub, sizeof pub);
    fb_fill_rrect_aa(cx, yy, cw, 44, 8, 0xFF0B1220u); txc(cx + 12, yy, cw - 24, 44, pub, 12, 0x0086EFACu, WF_MONO); yy += 60;
    txc(cx, yy, cw, 20, "Para ponerla en un equipo: \302\253Instalar clave\302\273 en la lista (pide la contrase\303\261a una vez), o a\303\261\303\241dela a ~/.ssh/authorized_keys.", 12, K_DIM, 0); yy += 36;
    boton(cx + cw - 110, yy, 110, "Volver", 0, A_VOLVER, 0);
    boton(cx + cw - 230, yy, 110, "Copiar", 1, A_COPIAR_CLAVE, 0);
}
static void pinta_barra(int x, int y, int w)
{
    rect(x, y, w, TB_H, K_BAR); rect(x, y + TB_H - 1, w, 1, K_LINE);
    int bx = x + 10, by = y + 8;
    if (g_modo == MO_TERM) {
        bx += boton(bx, by, 0, "Equipos", 0, A_VOLVER, 0) + 8;
        char t[300]; t[0] = 0; cat(t, g_titulo, sizeof t);
        if (g_vt.titulo[0]) { cat(t, "  \302\267  ", sizeof t); cat(t, g_vt.titulo, sizeof t); }
        txc(bx + 4, by, w - 520, 30, t, 13, K_TXT, WF_BOLD);
        int rx = x + w - 10;
        rx -= 120; boton(rx, by, 116, "Desconectar", 0, A_DESCONECTAR, 0x00FCA5A5u);
        rx -= 74; boton(rx, by, 70, "Pegar", 0, A_PEGAR, 0);
        rx -= 74; boton(rx, by, 70, "Copiar", g_sel, A_COPIAR, 0);
        rx -= 36; boton(rx, by, 32, "+", 0, A_ZMAS, 0);
        rx -= 36; boton(rx, by, 32, "\342\210\222", 0, A_ZMENOS, 0);
        return;
    }
    bx += boton(bx, by, 0, "Equipos", g_modo == MO_LISTA, A_VOLVER, 0) + 6;
    bx += boton(bx, by, 0, "+ Equipo nuevo", 0, A_NUEVO, 0) + 6;
    bx += boton(bx, by, 0, g_buscando ? "Buscando\342\200\246" : "Buscar en mi red", g_buscando, A_BUSCAR, 0) + 6;
    bx += boton(bx, by, 0, "Mi clave", g_modo == MO_CLAVE, A_CLAVE, 0) + 6;
    if (g_t && g_modo != MO_CONECTA) bx += boton(bx, by, 0, "Volver a la sesi\303\263n", 1, A_RECONECTAR + 1000, 0) + 6;
}
void ssh_app_render(uint32_t wx, uint32_t wy, uint32_t ww, uint32_t wh, int focused)
{
    ssh_app_init(); g_nh = 0;
    int x = (int)wx, y = (int)wy, w = (int)ww, h = (int)wh;
    fb_fill_rect(wx, wy, ww, wh, K_WIN);
    pinta_barra(x, y, w);
    int pie = g_msg[0] ? 26 : 0;
    int ay = y + TB_H, ah = h - TB_H - pie;
    if (g_modo == MO_TERM && g_vt_ok) pinta_terminal(x, ay, w, ah, focused);
    else if (g_modo == MO_FORM) pinta_form(x, ay, w, ah);
    else if (g_modo == MO_CONECTA) pinta_conecta(x, ay, w, ah);
    else if (g_modo == MO_CLAVE) pinta_clave(x, ay, w, ah);
    else pinta_lista(x, ay, w, ah);
    if (pie) { rect(x, y + h - pie, w, pie, g_msg_err ? 0x003B1111u : K_BAR); txc(x + 16, y + h - pie, w - 32, pie, g_msg, 12, g_msg_err ? 0x00FCA5A5u : K_ACC2, 0); }
}

/* ---------------------------------------------------------------- acciones */
static void abre_form(int i)
{
    g_editando = i; g_modo = MO_FORM; g_foco = i >= 0 ? 4 : 0; g_clave_n = 0; g_clave[0] = 0;
    for (int k = 0; k < 4; k++) tf_init(&g_tf[k], g_bf[k], sizeof g_bf[k], 0);
    if (i >= 0) { tf_set(&g_tf[0], g_eq[i].nombre); tf_set(&g_tf[1], g_eq[i].host); char p[8]; p[0] = 0; num(p, sizeof p, g_eq[i].puerto); tf_set(&g_tf[2], p); tf_set(&g_tf[3], g_eq[i].usuario); }
    else tf_set(&g_tf[2], "22");
    ++g_ver;
}
static void guarda_form(void)
{
    char u[64], h[128]; uint16_t p = 22;
    uint32_t v = 0; for (char *z = g_bf[2]; *z >= '0' && *z <= '9'; z++) v = v * 10 + (uint32_t)(*z - '0');
    if (v && v < 65536) p = (uint16_t)v;
    char dest[200]; dest[0] = 0; cat(dest, g_bf[3][0] ? g_bf[3] : "x", sizeof dest); cat(dest, "@", sizeof dest); cat(dest, g_bf[1], sizeof dest);
    uint16_t p2; if (!g_bf[1][0] || ssh_destino(dest, u, sizeof u, h, sizeof h, &p2)) { error("La direcci\303\263n no es v\303\241lida (una IP como 192.168.1.20 o un nombre)."); return; }
    if (!g_bf[3][0]) { error("Falta el usuario."); return; }
    int i = g_editando;
    if (i < 0) { if (g_neq >= EQ_MAX) { error("Hay 32 equipos: borra alguno."); return; } i = g_neq++; }
    struct equipo *e = &g_eq[i];
    cpy(e->nombre, g_bf[0][0] ? g_bf[0] : g_bf[1], sizeof e->nombre); cpy(e->host, h, sizeof e->host); cpy(e->usuario, g_bf[3], sizeof e->usuario); e->puerto = p;
    for (char *z = e->nombre; *z; z++) if (*z == '|' || *z == '\n') *z = ' ';
    eq_guarda();
    conecta_eq(i, 0);
}
static void accion(int a)
{
    if (a < A_BORRAR0 || a >= A_BORRAR0 + 100) g_borrar_armado = -1;
    if (a >= A_CONECTAR0 && a < A_CONECTAR0 + EQ_MAX) { conecta_eq(a - A_CONECTAR0, 0); return; }
    if (a >= A_EDITAR0 && a < A_EDITAR0 + EQ_MAX) { abre_form(a - A_EDITAR0); return; }
    if (a >= A_INSTALAR0 && a < A_INSTALAR0 + EQ_MAX) { conecta_eq(a - A_INSTALAR0, 1); return; }
    if (a >= A_BORRAR0 && a < A_BORRAR0 + EQ_MAX) {
        int i = a - A_BORRAR0;
        if (g_borrar_armado != i) { g_borrar_armado = i; ++g_ver; return; }
        for (int k = i; k + 1 < g_neq; k++) g_eq[k] = g_eq[k + 1];
        g_neq--; g_borrar_armado = -1; eq_guarda(); avisa("Equipo borrado."); return;
    }
    if (a >= A_RED0 && a < A_RED0 + 64) {
        int i = a - A_RED0; if (i >= g_nred) return;
        abre_form(-1); char ip[20]; ip_txt(g_red[i].ip, ip, sizeof ip); tf_set(&g_tf[1], ip); tf_set(&g_tf[0], ip); g_foco = 3;
        return;
    }
    switch (a) {
    case A_NUEVO: abre_form(-1); return;
    case A_BUSCAR:
        if (g_buscando) return;
        if (!net_ip[0] && !net_ip[1] && !net_ip[2] && !net_ip[3]) { error("No hay red: con\303\251ctate a una red primero."); return; }
        g_buscando = 1; g_nred = 0; g_red_total = 0; g_red_hecho = 0; g_modo = MO_LISTA;
        if (!thread_create("ssh-red", busca_hilo, 0)) { g_buscando = 0; error("No se pudo empezar a buscar."); }
        ++g_ver; return;
    case A_CLAVE: g_modo = MO_CLAVE; ++g_ver; return;
    case A_VOLVER: if (g_t && g_modo == MO_CONECTA) suelta_sesion(); g_modo = MO_LISTA; g_terminada = 0; ++g_ver; return;
    case A_RECONECTAR + 1000: if (g_t) { g_modo = g_estado == SSHT_E_LISTO ? MO_TERM : MO_CONECTA; ++g_ver; } return;
    case A_CANCELAR: g_modo = MO_LISTA; g_clave_n = 0; ++g_ver; return;
    case A_GUARDAR: guarda_form(); return;
    case A_CONFIAR: if (g_t) { conoce(g_host, g_puerto, g_huella, g_tipo); ssht_acepta(g_t, 1); } ++g_ver; return;
    case A_NO_CONFIAR: suelta_sesion(); g_modo = MO_LISTA; ++g_ver; return;
    case A_ENTRAR: if (g_t && g_clave_n) { g_clave[g_clave_n] = 0; ssht_clave(g_t, g_clave); for (int i = 0; i < (int)sizeof g_clave; i++) ((volatile char *)g_clave)[i] = 0; g_clave_n = 0; } ++g_ver; return;
    case A_DESCONECTAR: suelta_sesion(); g_modo = MO_LISTA; avisa("Desconectado."); return;
    case A_RECONECTAR: { char h[128], u[64], t[200]; cpy(h, g_host, sizeof h); cpy(u, g_usuario, sizeof u); cpy(t, g_titulo, sizeof t); conecta(h, g_puerto, u, t, 0); return; }
    case A_ZMAS: if (g_px < 28) g_px++; ++g_ver; return;
    case A_ZMENOS: if (g_px > 9) g_px--; ++g_ver; return;
    case A_COPIAR_CLAVE: { char pub[200]; clave_publica(pub, sizeof pub); clip_set_text(pub, sl(pub)); avisa("Clave p\303\272blica copiada."); return; }
    case A_COPIAR: ssh_app_clip_op(CLIP_OP_COPY); return;
    case A_PEGAR: ssh_app_clip_op(CLIP_OP_PASTE); return;
    }
}
static void envia(const char *s, uint32_t n) { if (g_t && n) { (void)ssht_envia(g_t, s, n); g_vt.vista = 0; } }
int ssh_app_clip_op(int op)
{
    ssh_app_init();
    if (g_modo == MO_FORM && g_foco < 4) { tf_clip(&g_tf[g_foco], op); ++g_ver; return 1; }
    if (g_modo != MO_TERM) return 1;
    if (op == CLIP_OP_COPY) {
        if (!g_sel) return 0;                                         /* sin seleccion, Ctrl+C va al equipo (interrumpir) */
        static char b[65536];
        uint32_t n = vt_texto(&g_vt, g_sel_f0, g_sel_c0, g_sel_f1, g_sel_c1, b, sizeof b);
        clip_set_text(b, n); g_sel = 0; avisa("Copiado."); return 1;
    }
    if (op == CLIP_OP_CUT) return 0;                                  /* Ctrl+X: para nano */
    uint32_t n = 0; const char *t = clip_text(&n);
    if (!t || !n) { avisa("El portapapeles est\303\241 vac\303\255o."); return 1; }
    if (g_vt.corchetes) envia("\033[200~", 6);
    static char b[4096]; uint32_t k = 0;
    for (uint32_t i = 0; i < n; i++) { char c = t[i] == '\n' ? '\r' : t[i]; if (t[i] == '\r' && i + 1 < n && t[i + 1] == '\n') continue; b[k++] = c; if (k == sizeof b) { envia(b, k); k = 0; } }
    envia(b, k);
    if (g_vt.corchetes) envia("\033[201~", 6);
    ++g_ver;
    return 1;
}

/* ---------------------------------------------------------------- raton y teclado */
static int celda_en(int mx, int my, int *f, int *c)
{
    int cc = (mx - g_tx0) / g_cw, ff = (my - g_ty0) / g_ch;
    if (cc < 0) cc = 0;
    if (cc >= g_vt.cols) cc = g_vt.cols - 1;
    if (ff < 0) ff = 0;
    if (ff >= g_vt.filas) ff = g_vt.filas - 1;
    *f = ff; *c = cc; return 1;
}
int ssh_app_click(int32_t mx, int32_t my, uint32_t wx, uint32_t wy, uint32_t ww, uint32_t wh)
{
    (void)wx; (void)wy; (void)ww; (void)wh;
    ssh_app_init(); ++g_ver;
    for (int i = g_nh - 1; i >= 0; i--) {
        struct hit *t = &g_hit[i]; if (mx < t->x || mx >= t->x + t->w || my < t->y || my >= t->y + t->h) continue;
        switch (t->tipo) {
        case H_BOTON: accion(t->val); return 0;
        case H_CAMPO: g_foco = t->val; if (t->val < 4) tf_press(&g_tf[t->val], mx, my, keyboard_shift_held()); return 0;
        case H_VBAR: { int total = g_vt.hist_n; int y0 = t->y, h = t->h; int v = total - (int)((int64_t)(my - y0) * (total + g_vt.filas) / (h ? h : 1)); if (v < 0) v = 0; if (v > total) v = total; g_vt.vista = v; return 0; }
        case H_TERM: { int f, c; celda_en(mx, my, &f, &c); g_sel = 0; g_sel_f0 = g_sel_f1 = f; g_sel_c0 = g_sel_c1 = c; g_arrastra = 1; return 0; }
        }
    }
    return 0;
}
int ssh_app_mouse(int32_t mx, int32_t my, uint32_t wx, uint32_t wy, uint32_t ww, uint32_t wh, int wheel, int held, int rclick)
{
    int r = 0;
    int dentro = mx >= (int32_t)wx && my >= (int32_t)wy && mx < (int32_t)(wx + ww) && my < (int32_t)(wy + wh);
    if (held && g_arrastra && g_modo == MO_TERM) {
        int f, c; celda_en(mx, my, &f, &c);
        if (f != g_sel_f1 || c != g_sel_c1) { g_sel_f1 = f; g_sel_c1 = c; g_sel = 1; r = 1; }
    } else if (!held && g_held_ant) {
        g_arrastra = 0;
        if (g_modo == MO_FORM) for (int i = 0; i < 4; i++) tf_drag(&g_tf[i], mx, my, 0);
    }
    if (held && g_modo == MO_FORM && g_foco < 4 && g_tf[g_foco].dragging && tf_drag(&g_tf[g_foco], mx, my, held)) r = 1;
    g_held_ant = held;
    if (rclick && dentro && g_modo == MO_TERM) { if (g_sel) ssh_app_clip_op(CLIP_OP_COPY); else ssh_app_clip_op(CLIP_OP_PASTE); r = 1; }   /* boton derecho: copiar lo elegido o pegar */
    if (wheel && dentro && g_modo == MO_TERM) {
        if (g_vt.en_alt && !rueda_pasos(wheel)) { }
        else if (g_vt.en_alt) { char k[8]; int n = vt_tecla(&g_vt, wheel > 0 ? 16 : 14, 0, 0, k, sizeof k); for (int i = 0; i < 3; i++) envia(k, (uint32_t)n); }
        else { g_vt.vista += rueda_filas(wheel, 3); if (g_vt.vista < 0) g_vt.vista = 0; if (g_vt.vista > g_vt.hist_n) g_vt.vista = g_vt.hist_n; }
        r = 1;
    }
    if (r) ++g_ver;
    return r;
}
static void clave_tecla(int c)
{
    if (c == 8 || c == 127) { while (g_clave_n > 0) { g_clave_n--; if (((uint8_t)g_clave[g_clave_n] & 0xC0) != 0x80) break; } g_clave[g_clave_n] = 0; return; }
    if ((c >= 32 && c != 127) && g_clave_n + 1 < (int)sizeof g_clave) { g_clave[g_clave_n++] = (char)c; g_clave[g_clave_n] = 0; }
}
int ssh_app_key(char ch)
{
    int c = (uint8_t)ch, ctrl = keyboard_ctrl_held(), shift = keyboard_shift_held();
    ssh_app_init(); ++g_ver;
    if (g_modo == MO_TERM) {
        if (!g_t) { if (c == 27) { g_modo = MO_LISTA; return 1; } return 1; }
        if (g_sel && !ctrl) g_sel = 0;
        char k[16]; int n = vt_tecla(&g_vt, c, ctrl, shift, k, sizeof k);
        envia(k, (uint32_t)n);
        return 1;
    }
    if (g_modo == MO_FORM) {
        if (c == 27) { g_modo = MO_LISTA; g_clave_n = 0; return 1; }
        if (c == 9) { g_foco = (g_foco + (shift ? 4 : 1)) % 5; return 1; }
        if (c == 13 || c == 10) { guarda_form(); return 1; }
        if (g_foco == 4) { clave_tecla(c); return 1; }
        (void)tf_key(&g_tf[g_foco], ch, ctrl, shift);
        return 1;
    }
    if (g_modo == MO_CONECTA) {
        if (c == 27) { accion(g_terminada ? A_VOLVER : A_NO_CONFIAR); return 1; }
        if (g_estado == SSHT_E_CLAVE) { if (c == 13 || c == 10) accion(A_ENTRAR); else clave_tecla(c); return 1; }
        if (g_estado == SSHT_E_HUELLA && (c == 13 || c == 10)) return 1;     /* la huella se confirma con el boton, no con Intro */
        return 1;
    }
    if (c == 27) { if (g_modo != MO_LISTA) { g_modo = MO_LISTA; return 1; } return 0; }
    return 1;
}

/* ---------------------------------------------------------------- la orden `ssh` */
static void put(char *o, uint32_t cap, uint32_t *p, const char *s) { if (!cap) return; uint32_t q = *p; if (q >= cap) { o[cap - 1] = 0; return; } while (s && *s && q + 1 < cap) o[q++] = *s++; o[q] = 0; *p = q; }   /* SOMA_642_GCC15 */
static const char *salta(const char *s) { while (*s == ' ') s++; return s; }
static const char *palabra(const char *s, const char *w) { s = salta(s); uint32_t n = sl(w); for (uint32_t i = 0; i < n; i++) if (baja(s[i]) != w[i]) return 0; if (s[n] && s[n] != ' ') return 0; return salta(s + n); }
static int ejecuta(const char *host, uint16_t puerto, const char *usuario, const char *orden, char *out, uint32_t max, uint32_t *p)
{
    char hu[64];
    if (!conocido(host, puerto, hu)) { put(out, max, p, "No conozco la huella de ese equipo: con\303\251ctate una vez desde la aplicaci\303\263n SSH (ssh ventana) para confirmarla.\n"); return -1; }
    clave_asegura();
    struct ssht_param pr = { host, puerto, usuario, "", g_hay_semilla ? g_semilla : 0, hu, orden, 0, 0 };
    char err[200]; struct ssht *t = ssht_abre(&pr, err, sizeof err);
    if (!t) { put(out, max, p, err); put(out, max, p, "\n"); return -1; }
    uint64_t t0 = timer_get_uptime_ms(); int e = 0; static char b[4096]; uint32_t ini = *p; int cortado = 0;
    for (;;) {
        int n = ssht_recibe(t, b, sizeof b - 1);
        if (n > 0) { for (int i = 0; i < n; i++) { if (*p + 200 < max) { char c = b[i]; out[(*p)++] = (uint8_t)c < 32 && c != '\n' && c != '\t' ? ' ' : c; } else cortado = 1; } out[*p] = 0; continue; }
        e = ssht_estado(t);
        if (e == SSHT_E_CERRADO || e == SSHT_E_ERROR || e == SSHT_E_HUELLA || e == SSHT_E_CLAVE) break;
        if (timer_get_uptime_ms() - t0 > 60000) { put(out, max, p, "\n(la orden tarda m\303\241s de un minuto: la corto)\n"); break; }
        thread_sleep(5);
    }
    char er[160]; ssht_info(t, 0, 0, 0, er, 0);
    int salida = ssht_salida(t);
    ssht_cierra(t);
    if (cortado) put(out, max, p, "\n(\342\200\246 salida recortada)");
    if (e == SSHT_E_CLAVE) { put(out, max, p, "El equipo pide contrase\303\261a: instala la clave de SOMA (bot\303\263n \302\253Instalar clave\302\273 en la aplicaci\303\263n SSH).\n"); return -1; }
    if (e == SSHT_E_ERROR) { put(out, max, p, er[0] ? er : "fall\303\263 la conexi\303\263n"); put(out, max, p, "\n"); return -1; }
    if (*p > ini && out[*p - 1] != '\n') put(out, max, p, "\n");
    char s[48]; s[0] = 0; cat(s, "(c\303\263digo de salida ", sizeof s); num(s, sizeof s, salida); cat(s, ")\n", sizeof s);
    put(out, max, p, s);
    return 0;
}
/* SOMA_412_IA_SSH: una orden en el equipo guardado que tiene esa direccion, con la clave de SOMA y mandandole n bytes por su entrada
 * (la orden los lee con head -c n). Lo que contesta va a out. Ver ssh_app.h (SSH_OD_*). */
int ssh_orden_datos(const char *host, const char *orden, const void *datos, uint32_t n, char *out, uint32_t max, char *usuario, uint32_t ucap)
{
    uint32_t p = 0; out[0] = 0; if (usuario && ucap) usuario[0] = 0;
    eq_carga();
    int i = -1;
    for (int k = 0; k < g_neq; k++) if (iguales_ci(g_eq[k].host, host)) { i = k; break; }
    if (i < 0) return SSH_OD_SIN_EQUIPO;
    struct equipo e = g_eq[i];
    if (usuario) cpy(usuario, e.usuario, (int)ucap);
    char hu[64];
    if (!conocido(e.host, e.puerto, hu)) return SSH_OD_HUELLA;
    clave_asegura();
    if (!g_hay_semilla) return SSH_OD_LLAVERO;
    struct ssht_param pr = { e.host, e.puerto, e.usuario, "", g_semilla, hu, orden, 0, 0 };
    char err[200]; struct ssht *t = ssht_abre(&pr, err, sizeof err);
    if (!t) { put(out, max, &p, err); return SSH_OD_ERROR; }
    const uint8_t *d = datos; uint32_t enviado = 0;
    uint64_t t0 = timer_get_uptime_ms(); int es = 0; static char b[4096];
    for (;;) {
        es = ssht_estado(t);
        if (es == SSHT_E_LISTO && enviado < n) {
            int k = ssht_envia(t, d + enviado, n - enviado);
            if (k > 0) enviado += (uint32_t)k;
        }
        int r = ssht_recibe(t, b, sizeof b - 1);
        if (r > 0) { for (int j = 0; j < r; j++) if (p + 2 < max) { char c = b[j]; out[p++] = (uint8_t)c < 32 && c != '\n' ? ' ' : c; } out[p] = 0; continue; }
        if (es == SSHT_E_CERRADO || es == SSHT_E_ERROR || es == SSHT_E_HUELLA || es == SSHT_E_CLAVE) break;
        if (timer_get_uptime_ms() - t0 > 90000) { put(out, max, &p, "\n(tarda mas de minuto y medio: se corta)"); es = SSHT_E_ERROR; break; }
        thread_sleep(5);
    }
    char er[160]; ssht_info(t, 0, 0, 0, er, 0);
    ssht_cierra(t);
    if (es == SSHT_E_CLAVE) return SSH_OD_CLAVE;
    if (es == SSHT_E_HUELLA) return SSH_OD_HUELLA;
    if (es == SSHT_E_ERROR) { if (!p) put(out, max, &p, er[0] ? er : "fall\303\263 la conexi\303\263n"); return SSH_OD_ERROR; }
    return 0;
}
int ssh_cmd(const char *args, char *out, uint32_t max)
{
    uint32_t p = 0; out[0] = 0; const char *r;
    eq_carga();
    args = salta(args ? args : "");
    if (!*args) {
        if (!g_neq) put(out, max, &p, "No hay equipos guardados (ssh ventana para a\303\261adirlos; ssh buscar para mirar la red).\n");
        for (int i = 0; i < g_neq; i++) { struct equipo *e = &g_eq[i]; char d[300]; d[0] = 0; cat(d, "  ", sizeof d); cat(d, e->nombre, sizeof d); cat(d, ": ", sizeof d); cat(d, e->usuario, sizeof d); cat(d, "@", sizeof d); cat(d, e->host, sizeof d); if (e->puerto != 22) { cat(d, ":", sizeof d); num(d, sizeof d, e->puerto); } char hu[64]; if (!conocido(e->host, e->puerto, hu)) cat(d, " (huella sin confirmar)", sizeof d); cat(d, "\n", sizeof d); put(out, max, &p, d); }
        put(out, max, &p, "Uso: ssh <equipo|usuario@direcci\303\263n> <orden> | ssh ventana [equipo] | ssh buscar | ssh clave\n");
        return 1;
    }
    if (palabra(args, "clave")) { char pub[200]; clave_publica(pub, sizeof pub); put(out, max, &p, pub); put(out, max, &p, "\n(a\303\261\303\241dela a ~/.ssh/authorized_keys del equipo para entrar sin contrase\303\261a)\n"); return 1; }
    if (palabra(args, "buscar")) {
        if (g_buscando) { put(out, max, &p, "Ya se est\303\241 buscando (mira la aplicaci\303\263n SSH).\n"); return 1; }
        g_buscando = 1; busca(); g_buscando = 0; ++g_ver;
        if (!g_nred) put(out, max, &p, "No he encontrado equipos con SSH en tu red.\n");
        for (int i = 0; i < g_nred; i++) { char ip[20]; ip_txt(g_red[i].ip, ip, sizeof ip); put(out, max, &p, "  "); put(out, max, &p, ip); put(out, max, &p, "  "); put(out, max, &p, g_red[i].banner); put(out, max, &p, "\n"); }
        return 1;
    }
    if ((r = palabra(args, "ventana")) || (r = palabra(args, "abre")) || (r = palabra(args, "abrir"))) {
        extern void gui_open_ssh(const char *equipo);
        gui_open_ssh(r); put(out, max, &p, "Aplicaci\303\263n SSH abierta.\n"); return 1;
    }
    /* <equipo> <orden> */
    char dest[160]; uint32_t k = 0; while (args[k] && args[k] != ' ' && k + 1 < sizeof dest) { dest[k] = args[k]; k++; } dest[k] = 0;
    const char *orden = salta(args + k);
    if (!*orden) { put(out, max, &p, "Uso: ssh <equipo|usuario@direcci\303\263n> <orden>   (por ejemplo: ssh servidor df -h)\n"); return 1; }
    int i = eq_busca(dest);
    if (i >= 0) { (void)ejecuta(g_eq[i].host, g_eq[i].puerto, g_eq[i].usuario, orden, out, max, &p); return 1; }
    char u[64], h[128]; uint16_t pu;
    if (ssh_destino(dest, u, sizeof u, h, sizeof h, &pu) || !u[0]) { put(out, max, &p, "No conozco ese equipo. Usa el nombre de uno guardado o usuario@direcci\303\263n.\n"); return 1; }
    (void)ejecuta(h, pu, u, orden, out, max, &p);
    return 1;
}
/* SOMA_951_USO_DIARIO: 1 = hay una sesion a la vista (lo que se teclea es para el otro equipo) */
int ssh_app_en_sesion(void) { return g_modo == MO_TERM || g_modo == MO_CONECTA; }
