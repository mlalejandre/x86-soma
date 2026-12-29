/* SOMA_371_VPN: ver vpn_app.h */
#include <stdint.h>
#include <stddef.h>
#include "vpn_app.h"
#include "rueda.h"   /* SOMA_1304_RUEDA */
#include "llavero.h"
#include "vpn.h"
#include "wg_core.h"
#include "fb.h"
#include "web_font.h"
#include "gui_font.h"
#include "textfield.h"
#include "selector.h"                     /* SOMA_926_SELECTOR: elegir el .conf con el cuadro comun */
#include "clipboard.h"
#include "mem.h"
#include "idt.h"
#include "fs.h"
#include "thread.h"
#include "net.h"
#include "rng.h"

extern int keyboard_ctrl_held(void);
extern int keyboard_shift_held(void);

#define K_WIN   0x000C111Bu
#define K_BAR   0x00131A27u
#define K_LINE  0x00212B3Bu
#define K_TXT   0x00E5EAF2u
#define K_DIM   0x008592A8u
#define K_ACC   0x0022C55Eu          /* conectada */
#define K_ACC2  0x0038BDF8u
#define K_AMB   0x00F59E0Bu
#define K_RED   0x00EF4444u
#define TB_H 46
#define ARCHIVO "/etc/vpn_perfiles.conf"

/* ---------------------------------------------------------------- cadenas */
static uint32_t sl(const char *s) { uint32_t n = 0; while (s && s[n]) n++; return n; }
static void cat(char *d, const char *s, int max) { int i = (int)sl(d), j = 0; while (s && s[j] && i + 1 < max) d[i++] = s[j++]; if (max > 0) d[i] = 0; }
static void cpy(char *d, const char *s, int max) { if (max <= 0) return; d[0] = 0; cat(d, s, max); }
static void num(char *d, int max, int64_t v) { char t[24]; int n = 0; uint64_t u = v < 0 ? (uint64_t)(-v) : (uint64_t)v; if (v < 0) cat(d, "-", max); do { t[n++] = (char)('0' + u % 10); u /= 10; } while (u && n < 22); char r[24]; for (int i = 0; i < n; i++) r[i] = t[n - 1 - i]; r[n] = 0; cat(d, r, max); }
static char baja(char c) { return c >= 'A' && c <= 'Z' ? (char)(c + 32) : c; }
static int iguales_ci(const char *a, const char *b) { while (*a && baja(*a) == baja(*b)) { a++; b++; } return !*a && !*b; }
static void ip_txt(const uint8_t ip[4], char *o, int cap) { o[0] = 0; for (int i = 0; i < 4; i++) { num(o, cap, ip[i]); if (i < 3) cat(o, ".", cap); } }
static void bytes_txt(uint64_t b, char *o, int cap)
{
    o[0] = 0;
    if (b < 1024) { num(o, cap, (int64_t)b); cat(o, " B", cap); return; }
    static const char *const U[] = { " KB", " MB", " GB", " TB" };
    uint64_t d = 1024; int u = 0; while (u < 3 && b >= d * 1024) { d *= 1024; u++; }
    uint64_t ent = b / d, dec = (b % d) * 10 / d;
    num(o, cap, (int64_t)ent); if (ent < 100) { cat(o, ",", cap); num(o, cap, (int64_t)dec); } cat(o, U[u], cap);
}
static void hace_txt(uint32_t s, char *o, int cap)
{
    o[0] = 0;
    if (s < 60) { cat(o, "hace ", cap); num(o, cap, s); cat(o, " s", cap); }
    else if (s < 3600) { cat(o, "hace ", cap); num(o, cap, s / 60); cat(o, " min", cap); }
    else { cat(o, "hace ", cap); num(o, cap, s / 3600); cat(o, " h", cap); }
}

/* ---------------------------------------------------------------- perfiles */
static struct wg_perfil g_pf[WG_PERF_MAX]; static int g_npf, g_pf_listo;
static void pf_carga(void)
{
    if (g_pf_listo) return;
    g_pf_listo = 1; g_npf = 0;
    uint32_t n = 0; char *b = vfs_read_alloc(ARCHIVO, &n);
    if (!b && llavero_existe() && !llavero_abierto()) { g_pf_listo = 0; return; }   /* SOMA_397_CLAVES_RED: se vuelve a leer al desbloquear */
    if (!b) return;
    g_npf = wg_perfiles_lee(b, g_pf, WG_PERF_MAX);
    for (uint32_t i = 0; i < n; i++) ((volatile char *)b)[i] = 0;
    kfree(b);
}
static void pf_guarda(void)
{
    static char b[WG_PERF_MAX * 1300];
    uint32_t n = wg_perfiles_escribe(g_pf, g_npf, b, sizeof b);
    (void)vfs_write(ARCHIVO, b, n);
    for (uint32_t i = 0; i < sizeof b; i++) ((volatile char *)b)[i] = 0;
}
static int pf_busca(const char *nombre) { pf_carga(); for (int i = 0; i < g_npf; i++) if (iguales_ci(g_pf[i].nombre, nombre)) return i; return -1; }
/* guarda (o reemplaza el del mismo nombre). -1 si no cabe */
/* SOMA_397_CLAVES_RED: -2 si el llavero esta cerrado (no se guardaria) */
static int pf_pon(const char *nombre, const struct wg_conf *c, int sustituye)
{
    if (llavero_existe() && !llavero_abierto()) return -2;
    pf_carga();
    int i = sustituye >= 0 ? sustituye : pf_busca(nombre);
    if (i < 0) { if (g_npf >= WG_PERF_MAX) return -1; i = g_npf++; }
    cpy(g_pf[i].nombre, nombre, sizeof g_pf[i].nombre);
    for (char *z = g_pf[i].nombre; *z; z++) if (*z == '\n' || *z == '\r') *z = ' ';
    wg_conf_escribe(c, g_pf[i].conf, sizeof g_pf[i].conf);
    pf_guarda();
    return i;
}

/* ---------------------------------------------------------------- conectar (en un hilo: el nombre del servidor puede pedir DNS) */
static volatile int g_hilo, g_hilo_pf = -1;
static char g_err[200];
static int g_activo_pf = -1;                         /* el perfil encendido */
static void enciende_hilo(void *a)
{
    (void)a;
    int i = g_hilo_pf;
    struct wg_conf c; char e[160];
    if (i < 0 || i >= g_npf || wg_conf_lee(g_pf[i].conf, &c, e, sizeof e)) { cpy(g_err, i >= 0 && i < g_npf ? e : "Ese perfil ya no existe.", sizeof g_err); g_hilo = 0; return; }
    if (vpn_enciende(&c, g_pf[i].nombre, e, sizeof e)) cpy(g_err, e, sizeof g_err);
    else g_activo_pf = i;
    for (uint32_t k = 0; k < sizeof c; k++) ((volatile uint8_t *)&c)[k] = 0;
    g_hilo = 0;
}
static int enciende(int i)
{
    if (g_hilo) return -1;
    g_err[0] = 0; g_hilo_pf = i; g_hilo = 1;
    if (!thread_create("vpn-on", enciende_hilo, 0)) { g_hilo = 0; cpy(g_err, "No se pudo empezar a conectar.", sizeof g_err); return -1; }
    return 0;
}

/* ---------------------------------------------------------------- estado de la ventana */
enum { MO_LISTA, MO_FORM, MO_PEGAR };
enum { H_BOTON = 1, H_CAMPO };
enum { A_LISTA = 1, A_PEGAR, A_NUEVO, A_GUARDAR, A_CANCELAR, A_DESCONECTAR, A_LEER, A_PEGAR_CLIP, A_COPIAR_PUB, A_NUEVA_CLAVE, A_ELEGIR,
       A_CONECTAR0 = 100, A_EDITAR0 = 200, A_BORRAR0 = 300 };
struct hit { int x, y, w, h, tipo, val; };
#define MAXH 120
static struct hit g_hit[MAXH]; static int g_nh;
static void hit(int x, int y, int w, int h, int tipo, int val) { if (g_nh < MAXH) { struct hit *t = &g_hit[g_nh++]; t->x = x; t->y = y; t->w = w; t->h = h; t->tipo = tipo; t->val = val; } }
static int g_init, g_modo = MO_LISTA;
static uint32_t g_ver = 1;
static char g_msg[240]; static uint64_t g_msg_t; static int g_msg_err;
#define NF 10
enum { F_NOMBRE, F_SERVIDOR, F_PUB, F_DIR, F_DNS, F_RUTAS, F_PSK, F_CONF, F_NOMBRE2, F_RUTA };
static struct selector g_selec; static int g_smx, g_smy;   /* SOMA_926_SELECTOR */
static uint32_t sel_ver930(void) { return selector_activo(&g_selec) ? selector_gen() * 31u + 1u : 0u; }   /* SOMA_930 */
static struct tfield g_tf[NF]; static char g_bf[NF][128]; static char g_conf_txt[4096];
static int g_foco, g_editando = -1, g_borrar_armado = -1;
static uint8_t g_priv[32];                            /* la clave del perfil que se esta creando o editando */
static int g_ult_estado = -1; static uint64_t g_ult_seg;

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
static void tarjeta(int x, int y, int w, int h) { fb_fill_rrect_aa(x, y, w, h, 12, 0xFF151E2Eu); }
static void campo(int x, int y, int w, const char *etq, int i, const char *ayuda)
{
    tx(x, y, 20, etq, 12, K_DIM, 0);
    tf_render(&g_tf[i], x, y + 20, w, 30, g_foco == i, ayuda ? ayuda : "", K_TXT);
    hit(x, y + 20, w, 30, H_CAMPO, i);
}

void vpn_app_init(void)
{
    if (g_init) return;
    g_init = 1;
    for (int i = 0; i < NF; i++) tf_init(&g_tf[i], g_bf[i], sizeof g_bf[i], 0);
    tf_init(&g_tf[F_CONF], g_conf_txt, sizeof g_conf_txt, 1);
    pf_carga();
}
static uint32_t sel_ver930(void);   /* SOMA_930_GRABADORA: el cuadro de abrir/guardar cuenta en la version */
uint32_t vpn_app_version(void) { return sel_ver930() + g_ver; }

int vpn_app_tick(void)
{
    int r = 0;
    if (g_msg[0] && timer_get_uptime_ms() - g_msg_t > (g_msg_err ? 12000u : 6000u)) { g_msg[0] = 0; r = 1; }
    int e = vpn_estado();
    if (e != g_ult_estado) {
        if (g_ult_estado == VPN_CONECTANDO && e == VPN_ACTIVA) avisa("Conectada: tu tr\303\241fico va cifrado por la VPN.");
        if (e == VPN_ERROR) { struct vpn_info i; vpn_info(&i); cpy(g_err, i.err, sizeof g_err); }
        g_ult_estado = e; r = 1;
    }
    if (g_hilo || e == VPN_CONECTANDO) r = 1;
    uint64_t s = timer_get_uptime_ms() / 1000u;
    if (e != VPN_APAGADA && s != g_ult_seg) { g_ult_seg = s; r = 1; }         /* contadores y "hace N s" */
    if (r) ++g_ver;
    return r;
}

/* ---------------------------------------------------------------- pintar */
static void escudo(int x, int y, int d, uint32_t col, int lleno)
{
    fb_fill_rrect_aa(x, y, d, d, d / 2, 0xFF000000u | (lleno ? (col & 0xFEFEFE) >> 1 : 0x1A2333u));
    int cx = x + d / 2, w = d * 2 / 5, t = y + d / 4;
    for (int k = 0; k < d / 2; k++) {                      /* el escudo: ancho arriba, punta abajo */
        int ww = k < d / 5 ? w : w * (d / 2 - k) / (d / 2 - d / 5);
        rect(cx - ww / 2, t + k, ww, 1, col);
    }
    if (lleno) { for (int k = 0; k < d / 8; k++) { rect(cx - d / 10 + k, t + d / 6 + k, 2, 2, 0x00101820u); } for (int k = 0; k < d / 5; k++) rect(cx - d / 10 + d / 8 + k, t + d / 6 + d / 8 - k, 2, 2, 0x00101820u); }
}
static void pinta_estado(int cx, int *yy, int cw)
{
    struct vpn_info i; vpn_info(&i);
    int e = i.estado, y = *yy;
    tarjeta(cx, y, cw, 128);
    uint32_t col = e == VPN_ACTIVA ? K_ACC : e == VPN_CONECTANDO || g_hilo ? K_ACC2 : e == VPN_SIN_RESPUESTA ? K_AMB : e == VPN_ERROR ? K_RED : 0x00566379u;
    escudo(cx + 20, y + 24, 80, col, e == VPN_ACTIVA);
    char t[200]; t[0] = 0;
    if (g_hilo) cat(t, "Conectando\342\200\246", sizeof t);
    else if (e == VPN_ACTIVA) { cat(t, "Conectada a ", sizeof t); cat(t, i.nombre, sizeof t); }
    else if (e == VPN_CONECTANDO) { static const char *const P[] = { "", ".", "..", "..." }; cat(t, "Conectando con ", sizeof t); cat(t, i.nombre, sizeof t); cat(t, P[(timer_get_uptime_ms() / 400) % 4], sizeof t); }
    else if (e == VPN_SIN_RESPUESTA) { cat(t, i.nombre, sizeof t); cat(t, ": el servidor no contesta", sizeof t); }
    else cat(t, "Desconectada", sizeof t);
    int tx0 = cx + 120, tw0 = cw - 120 - 150;
    txc(tx0, y + 16, tw0, 30, t, 19, K_TXT, WF_BOLD);
    char d[300]; d[0] = 0;
    if (e == VPN_ACTIVA || e == VPN_SIN_RESPUESTA || e == VPN_CONECTANDO) {
        char ip[20]; ip_txt(i.ip, ip, sizeof ip);
        cat(d, "Tu direcci\303\263n en la VPN ", sizeof d); cat(d, ip, sizeof d);
        cat(d, "   \302\267   servidor ", sizeof d); cat(d, i.servidor, sizeof d); cat(d, ":", sizeof d); num(d, sizeof d, i.puerto);
        txc(tx0, y + 48, tw0, 22, d, 12, K_DIM, 0);
        d[0] = 0;
        cat(d, i.todo ? "Todo el tr\303\241fico va por la VPN (tu red de casa sigue directa)" : "Solo las redes del perfil van por la VPN", sizeof d);
        if (i.hay_dns) { char z[20]; ip_txt(i.dns, z, sizeof z); cat(d, "   \302\267   DNS ", sizeof d); cat(d, z, sizeof d); }
        txc(tx0, y + 70, tw0, 22, d, 12, K_DIM, 0);
        d[0] = 0;
        if (i.saludo_hace_s != 0xFFFFFFFFu) { char h[40]; hace_txt(i.saludo_hace_s, h, sizeof h); cat(d, "\303\232ltimo saludo ", sizeof d); cat(d, h, sizeof d); cat(d, "   \302\267   ", sizeof d); }
        char b1[24], b2[24]; bytes_txt(i.bytes_env, b1, sizeof b1); bytes_txt(i.bytes_rec, b2, sizeof b2);
        cat(d, "enviado ", sizeof d); cat(d, b1, sizeof d); cat(d, "   recibido ", sizeof d); cat(d, b2, sizeof d);
        txc(tx0, y + 92, tw0, 22, d, 12, e == VPN_SIN_RESPUESTA ? K_AMB : 0x00A7F3D0u, 0);
        boton(cx + cw - 138, y + 49, 122, "Desconectar", 0, A_DESCONECTAR, 0x00FCA5A5u);
    } else {
        const char *m = g_err[0] ? g_err : g_npf ? "Elige un perfil y pulsa Conectar." : "A\303\261ade un perfil: pega el .conf que te da tu proveedor o tu router, o cr\303\251alo a mano.";
        txc(tx0, y + 50, cw - 140, 22, m, 13, g_err[0] ? 0x00FCA5A5u : K_DIM, 0);
        if (!g_err[0]) txc(tx0, y + 74, cw - 140, 22, "WireGuard: r\303\241pido, moderno y con las mismas claves que en el m\303\263vil o el router.", 12, 0x00566379u, 0);
    }
    *yy = y + 140;
}
static void pinta_lista(int x, int y, int w, int h)
{
    int cx = x + 24, cw = w - 48; if (cw > 900) { cx = x + (w - 900) / 2; cw = 900; }
    int yy = y + 18;
    pinta_estado(cx, &yy, cw);
    tx(cx, yy, 30, "Perfiles", 17, K_TXT, WF_BOLD); yy += 38;
    if (!g_npf) { txc(cx, yy, cw, 24, "Todav\303\255a no hay perfiles.", 13, K_DIM, 0); yy += 30; }
    int e = vpn_estado();
    for (int i = 0; i < g_npf && yy + 64 < y + h; i++) {
        struct wg_conf c; char er[100]; int ok = !wg_conf_lee(g_pf[i].conf, &c, er, sizeof er);
        tarjeta(cx, yy, cw, 58);
        int este = g_activo_pf == i && e != VPN_APAGADA && e != VPN_ERROR;
        escudo(cx + 14, yy + 13, 32, este ? K_ACC : 0x0064748Bu, este);
        txc(cx + 58, yy + 7, cw - 360, 24, g_pf[i].nombre, 15, K_TXT, WF_BOLD);
        char d[260]; d[0] = 0;
        if (ok) {
            char ip[20]; ip_txt(c.dir, ip, sizeof ip);
            cat(d, c.endpoint, sizeof d); cat(d, ":", sizeof d); num(d, sizeof d, c.puerto); cat(d, "   \302\267   ", sizeof d); cat(d, ip, sizeof d);
            int todo = 0; for (int k = 0; k < c.nperm; k++) if (!c.perm[k].pref) todo = 1;
            cat(d, todo ? "   \302\267   todo el tr\303\241fico" : "   \302\267   solo algunas redes", sizeof d);
        } else cat(d, er, sizeof d);
        txc(cx + 58, yy + 30, cw - 360, 20, d, 12, ok ? K_DIM : 0x00FCA5A5u, 0);
        for (uint32_t k = 0; k < sizeof c; k++) ((volatile uint8_t *)&c)[k] = 0;
        int bx = cx + cw - 12;
        if (este) { bx -= 124; boton(bx, yy + 14, 120, "Desconectar", 0, A_DESCONECTAR, 0x00FCA5A5u); }
        else { bx -= 98; boton(bx, yy + 14, 94, "Conectar", 1, A_CONECTAR0 + i, 0); }
        bx -= 64; boton(bx, yy + 14, 60, "Editar", 0, A_EDITAR0 + i, 0);
        bx -= (g_borrar_armado == i ? 96 : 34); boton(bx, yy + 14, g_borrar_armado == i ? 92 : 30, g_borrar_armado == i ? "\302\277Borrar?" : "\303\227", g_borrar_armado == i, A_BORRAR0 + i, g_borrar_armado == i ? K_RED : K_DIM);
        yy += 66;
    }
}
static void pinta_form(int x, int y, int w, int h)
{
    (void)h;
    int cw = 620, cx = x + (w - cw) / 2, yy = y + 22;
    if (cx < x + 30) { cx = x + 30; cw = w - 60; }
    tarjeta(cx - 24, yy - 12, cw + 48, 486);
    tx(cx, yy, 30, g_editando >= 0 ? "Editar perfil" : "Perfil nuevo", 18, K_TXT, WF_BOLD); yy += 40;
    int m = (cw - 16) / 2;
    campo(cx, yy, m, "Nombre", F_NOMBRE, "Casa, Oficina\342\200\246"); campo(cx + m + 16, yy, m, "Servidor (direcci\303\263n:puerto)", F_SERVIDOR, "vpn.ejemplo.es:51820"); yy += 58;
    campo(cx, yy, cw, "Clave p\303\272blica del servidor", F_PUB, "44 caracteres que acaban en ="); yy += 58;
    campo(cx, yy, m, "Mi direcci\303\263n en la VPN", F_DIR, "10.0.0.2/32"); campo(cx + m + 16, yy, m, "DNS (opcional)", F_DNS, "10.0.0.1"); yy += 58;
    campo(cx, yy, cw, "Qu\303\251 va por la VPN (AllowedIPs)", F_RUTAS, "0.0.0.0/0 = todo"); yy += 58;
    campo(cx, yy, cw, "Clave compartida (PresharedKey, opcional)", F_PSK, ""); yy += 64;
    /* la clave de este equipo */
    uint8_t pub[32]; wg_publica(g_priv, pub); char b[45]; wg_clave_b64(pub, b);
    tx(cx, yy, 20, "Tu clave p\303\272blica (dala de alta en el servidor como Peer):", 12, K_DIM, 0); yy += 22;
    fb_fill_rrect_aa(cx, yy, cw, 40, 8, 0xFF0B1220u); txc(cx + 12, yy, cw - 240, 40, b, 13, 0x0086EFACu, WF_MONO);
    boton(cx + cw - 222, yy + 5, 100, "Copiar", 0, A_COPIAR_PUB, 0);
    boton(cx + cw - 116, yy + 5, 108, "Clave nueva", 0, A_NUEVA_CLAVE, 0);
    yy += 58;
    int bx = cx + cw;
    bx -= 170; boton(bx, yy, 170, "Guardar y conectar", 1, A_GUARDAR, 0);
    bx -= 110; boton(bx, yy, 100, "Cancelar", 0, A_CANCELAR, 0);
}
static void pinta_pegar(int x, int y, int w, int h)
{
    int cw = 720, cx = x + (w - cw) / 2, yy = y + 22;
    if (cx < x + 30) { cx = x + 30; cw = w - 60; }
    int alto = h - 260; if (alto < 140) alto = 140; if (alto > 380) alto = 380;
    tarjeta(cx - 24, yy - 12, cw + 48, alto + 236);
    tx(cx, yy, 30, "A\303\261adir un perfil de WireGuard", 18, K_TXT, WF_BOLD); yy += 38;
    campo(cx, yy, 240, "Nombre", F_NOMBRE2, "Casa, Mullvad\342\200\246");
    campo(cx + 256, yy, cw - 256 - 150, "Archivo .conf", F_RUTA, "/home/usuario/wg0.conf");
    boton(cx + cw - 140, yy + 20, 140, "Elegir archivo\342\200\246", 0, A_ELEGIR, 0); yy += 60;   /* SOMA_926_SELECTOR (Intro en la ruta: leerla) */
    tx(cx, yy, 20, "O pega aqu\303\255 la configuraci\303\263n ([Interface] \342\200\246 [Peer] \342\200\246):", 12, K_DIM, 0);
    boton(cx + cw - 180, yy - 4, 180, "Pegar del portapapeles", 0, A_PEGAR_CLIP, 0); yy += 30;
    tf_render(&g_tf[F_CONF], cx, yy, cw, alto, g_foco == F_CONF, "[Interface]\nPrivateKey = \342\200\246\nAddress = 10.0.0.2/32\n\n[Peer]\nPublicKey = \342\200\246\nEndpoint = servidor:51820\nAllowedIPs = 0.0.0.0/0", K_TXT);
    hit(cx, yy, cw, alto, H_CAMPO, F_CONF);
    yy += alto + 12;
    /* lo que se entiende de lo pegado, en vivo */
    if (g_conf_txt[0]) {
        struct wg_conf c; char er[160];
        if (wg_conf_lee(g_conf_txt, &c, er, sizeof er)) txc(cx, yy, cw, 22, er, 13, 0x00FCA5A5u, 0);
        else {
            char d[300], ip[20]; d[0] = 0; ip_txt(c.dir, ip, sizeof ip);
            cat(d, "\342\234\223 Servidor ", sizeof d); cat(d, c.endpoint, sizeof d); cat(d, ":", sizeof d); num(d, sizeof d, c.puerto); cat(d, "   \302\267   tu direcci\303\263n ", sizeof d); cat(d, ip, sizeof d);
            int todo = 0; for (int k = 0; k < c.nperm; k++) if (!c.perm[k].pref) todo = 1;
            cat(d, todo ? "   \302\267   todo el tr\303\241fico" : "   \302\267   solo algunas redes", sizeof d);
            if (c.hay_psk) cat(d, "   \302\267   con clave compartida", sizeof d);
            txc(cx, yy, cw, 22, d, 13, 0x0086EFACu, 0);
        }
        for (uint32_t k = 0; k < sizeof c; k++) ((volatile uint8_t *)&c)[k] = 0;
    }
    yy += 34;
    int bx = cx + cw;
    bx -= 170; boton(bx, yy, 170, "Guardar y conectar", 1, A_GUARDAR, 0);
    bx -= 110; boton(bx, yy, 100, "Cancelar", 0, A_CANCELAR, 0);
}
static void pinta_barra(int x, int y, int w)
{
    rect(x, y, w, TB_H, K_BAR); rect(x, y + TB_H - 1, w, 1, K_LINE);
    int bx = x + 10, by = y + 8;
    bx += boton(bx, by, 0, "VPN", g_modo == MO_LISTA, A_LISTA, 0) + 6;
    bx += boton(bx, by, 0, "+ Pegar o importar .conf", g_modo == MO_PEGAR, A_PEGAR, 0) + 6;
    bx += boton(bx, by, 0, "+ Crear a mano", g_modo == MO_FORM && g_editando < 0, A_NUEVO, 0) + 6;
}
void vpn_app_render(uint32_t wx, uint32_t wy, uint32_t ww, uint32_t wh, int focused)
{
    (void)focused;
    vpn_app_init(); g_nh = 0;
    int x = (int)wx, y = (int)wy, w = (int)ww, h = (int)wh;
    fb_fill_rect(wx, wy, ww, wh, K_WIN);
    pinta_barra(x, y, w);
    int pie = g_msg[0] ? 26 : 0;
    int ay = y + TB_H, ah = h - TB_H - pie;
    fb_set_clip(x, ay, w, ah);
    if (g_modo == MO_FORM) pinta_form(x, ay, w, ah);
    else if (g_modo == MO_PEGAR) pinta_pegar(x, ay, w, ah);
    else pinta_lista(x, ay, w, ah);
    fb_reset_clip();
    if (pie) { rect(x, y + h - pie, w, pie, g_msg_err ? 0x003B1111u : K_BAR); txc(x + 16, y + h - pie, w - 32, pie, g_msg, 12, g_msg_err ? 0x00FCA5A5u : K_ACC2, 0); }
    if (selector_activo(&g_selec)) selector_dibuja(&g_selec, x, y, w, h, g_smx, g_smy);   /* SOMA_926_SELECTOR */
}

/* ---------------------------------------------------------------- acciones */
static void clave_nueva(void) { rng_bytes(g_priv, 32); g_priv[0] &= 248; g_priv[31] = (uint8_t)((g_priv[31] & 127) | 64); }
static void ip_pref_txt(const uint8_t ip[4], int pref, char *o, int cap) { ip_txt(ip, o, cap); if (pref >= 0) { cat(o, "/", cap); num(o, cap, pref); } }
static void abre_form(int i)
{
    g_editando = i; g_modo = MO_FORM; g_foco = F_NOMBRE;
    for (int k = 0; k < F_CONF; k++) tf_init(&g_tf[k], g_bf[k], sizeof g_bf[k], 0);
    struct wg_conf c; char er[100];
    if (i >= 0 && !wg_conf_lee(g_pf[i].conf, &c, er, sizeof er)) {
        char t[300], b[45];
        tf_set(&g_tf[F_NOMBRE], g_pf[i].nombre);
        t[0] = 0; cat(t, c.endpoint, sizeof t); cat(t, ":", sizeof t); num(t, sizeof t, c.puerto); tf_set(&g_tf[F_SERVIDOR], t);
        wg_clave_b64(c.pub_srv, b); tf_set(&g_tf[F_PUB], b);
        ip_pref_txt(c.dir, c.pref, t, sizeof t); tf_set(&g_tf[F_DIR], t);
        if (c.hay_dns) { ip_txt(c.dns, t, sizeof t); tf_set(&g_tf[F_DNS], t); }
        t[0] = 0; for (int k = 0; k < c.nperm; k++) { char z[24]; if (k) cat(t, ", ", sizeof t); ip_pref_txt(c.perm[k].ip, c.perm[k].pref, z, sizeof z); cat(t, z, sizeof t); } tf_set(&g_tf[F_RUTAS], t);
        if (c.hay_psk) { wg_clave_b64(c.psk, b); tf_set(&g_tf[F_PSK], b); }
        for (int k = 0; k < 32; k++) g_priv[k] = c.priv[k];
        for (uint32_t k = 0; k < sizeof c; k++) ((volatile uint8_t *)&c)[k] = 0;
        for (int k = 0; k < 45; k++) ((volatile char *)b)[k] = 0;
    } else {
        g_editando = -1;
        tf_set(&g_tf[F_RUTAS], "0.0.0.0/0");
        clave_nueva();
    }
    ++g_ver;
}
static void abre_pegar(void)
{
    g_modo = MO_PEGAR; g_foco = F_CONF; g_editando = -1;
    tf_init(&g_tf[F_NOMBRE2], g_bf[F_NOMBRE2], sizeof g_bf[F_NOMBRE2], 0);
    ++g_ver;
}
static int lee_archivo(const char *ruta, int avisar)
{
    uint32_t n = 0; char *b = vfs_read_alloc(ruta, &n);
    if (!b) { if (avisar) error("No puedo leer ese archivo."); return -1; }
    if (n >= sizeof g_conf_txt) n = sizeof g_conf_txt - 1;
    b[n] = 0; tf_set(&g_tf[F_CONF], b);
    for (uint32_t i = 0; i < n; i++) ((volatile char *)b)[i] = 0;
    kfree(b);
    { const char *T = "/tmp/fm_vista"; int k = 0; while (T[k] && ruta[k] == T[k]) k++; if (!T[k]) (void)vfs_write(ruta, "", 0); }   /* la copia del gestor de archivos (lleva la clave privada) */
    if (!g_bf[F_NOMBRE2][0]) { char nm[48]; wg_nombre_de_ruta(ruta, nm, sizeof nm); tf_set(&g_tf[F_NOMBRE2], nm); }
    return 0;
}
void vpn_app_importa(const char *ruta, const char *nombre)
{
    vpn_app_init(); abre_pegar();
    if (nombre && *nombre) { char nm[48]; wg_nombre_de_ruta(nombre, nm, sizeof nm); tf_set(&g_tf[F_NOMBRE2], nm); }
    tf_set(&g_tf[F_RUTA], ruta ? ruta : "");
    if (ruta && *ruta) (void)lee_archivo(ruta, 1);
}
static void guarda(void)
{
    struct wg_conf c; char er[160]; const char *nombre;
    static char t[2048];
    if (g_modo == MO_PEGAR) {
        if (!g_conf_txt[0]) { error("Pega la configuraci\303\263n o lee un archivo .conf."); return; }
        if (wg_conf_lee(g_conf_txt, &c, er, sizeof er)) { error(er); return; }
        nombre = g_bf[F_NOMBRE2][0] ? g_bf[F_NOMBRE2] : c.endpoint;
    } else {
        /* el formulario se pasa a .conf y se lee con el mismo lector: mismos avisos */
        char b[45]; t[0] = 0;
        cat(t, "[Interface]\nPrivateKey = ", sizeof t); wg_clave_b64(g_priv, b); cat(t, b, sizeof t);
        cat(t, "\nAddress = ", sizeof t); cat(t, g_bf[F_DIR], sizeof t);
        if (g_bf[F_DNS][0]) { cat(t, "\nDNS = ", sizeof t); cat(t, g_bf[F_DNS], sizeof t); }
        cat(t, "\n[Peer]\nPublicKey = ", sizeof t); cat(t, g_bf[F_PUB], sizeof t);
        if (g_bf[F_PSK][0]) { cat(t, "\nPresharedKey = ", sizeof t); cat(t, g_bf[F_PSK], sizeof t); }
        cat(t, "\nEndpoint = ", sizeof t); cat(t, g_bf[F_SERVIDOR], sizeof t);
        int tiene_puerto = 0; for (char *z = g_bf[F_SERVIDOR]; *z; z++) if (*z == ':') tiene_puerto = 1;
        if (g_bf[F_SERVIDOR][0] && !tiene_puerto) cat(t, ":51820", sizeof t);
        cat(t, "\nAllowedIPs = ", sizeof t); cat(t, g_bf[F_RUTAS][0] ? g_bf[F_RUTAS] : "0.0.0.0/0", sizeof t);
        cat(t, "\nPersistentKeepalive = 25\n", sizeof t);
        int r = wg_conf_lee(t, &c, er, sizeof er);
        for (uint32_t k = 0; k < sizeof t; k++) ((volatile char *)t)[k] = 0;
        for (int k = 0; k < 45; k++) ((volatile char *)b)[k] = 0;
        if (r) { error(er); return; }
        nombre = g_bf[F_NOMBRE][0] ? g_bf[F_NOMBRE] : c.endpoint;
    }
    int i = pf_pon(nombre, &c, g_modo == MO_FORM ? g_editando : -1);
    for (uint32_t k = 0; k < sizeof c; k++) ((volatile uint8_t *)&c)[k] = 0;
    if (i == -2) { error("Los perfiles est\303\241n en el llavero: desbloquea la sesi\303\263n."); return; }   /* SOMA_397_CLAVES_RED */
    if (i < 0) { error("Hay 16 perfiles: borra alguno."); return; }
    if (g_modo == MO_PEGAR) { tf_set(&g_tf[F_CONF], ""); for (uint32_t k = 0; k < sizeof g_conf_txt; k++) ((volatile char *)g_conf_txt)[k] = 0; }
    g_modo = MO_LISTA; avisa("Perfil guardado.");
    if (vpn_estado() == VPN_APAGADA || vpn_estado() == VPN_ERROR || g_activo_pf == i) enciende(i);
}
static void accion(int a)
{
    if (a < A_BORRAR0 || a >= A_BORRAR0 + 100) g_borrar_armado = -1;
    if (a >= A_CONECTAR0 && a < A_CONECTAR0 + WG_PERF_MAX) { if (enciende(a - A_CONECTAR0)) error(g_err[0] ? g_err : "Ya se est\303\241 conectando."); ++g_ver; return; }
    if (a >= A_EDITAR0 && a < A_EDITAR0 + WG_PERF_MAX) { abre_form(a - A_EDITAR0); return; }
    if (a >= A_BORRAR0 && a < A_BORRAR0 + WG_PERF_MAX) {
        int i = a - A_BORRAR0;
        if (g_borrar_armado != i) { g_borrar_armado = i; ++g_ver; return; }
        if (g_activo_pf == i) { vpn_apaga(); g_activo_pf = -1; }
        else if (g_activo_pf > i) g_activo_pf--;
        for (int k = i; k + 1 < g_npf; k++) g_pf[k] = g_pf[k + 1];
        g_npf--; for (uint32_t k = 0; k < sizeof g_pf[g_npf]; k++) ((volatile uint8_t *)&g_pf[g_npf])[k] = 0;
        g_borrar_armado = -1; pf_guarda(); avisa("Perfil borrado."); return;
    }
    switch (a) {
    case A_LISTA: g_modo = MO_LISTA; ++g_ver; return;
    case A_PEGAR: abre_pegar(); return;
    case A_NUEVO: abre_form(-1); return;
    case A_CANCELAR: g_modo = MO_LISTA; ++g_ver; return;
    case A_GUARDAR: guarda(); return;
    case A_DESCONECTAR: vpn_apaga(); g_activo_pf = -1; g_err[0] = 0; avisa("Desconectada."); return;
    case A_ELEGIR: {                                              /* SOMA_926_SELECTOR: el cuadro comun; al elegir, se lee */
        char c[SEL_RUTA_MAX]; uint32_t k = 0; const char *r = g_bf[F_RUTA];
        if (r[0] == '/') { while (r[k] && k + 1 < sizeof c) { c[k] = r[k]; k++; } c[k] = 0; sel_sube(c); } else { const char *d = "/usuario/Descargas"; while (d[k]) { c[k] = d[k]; k++; } c[k] = 0; }
        selector_abre(&g_selec, SEL_ABRIR, "Elegir la configuraci\303\263n de WireGuard", c, 0, "conf");
        return; }
    case A_LEER: if (!g_bf[F_RUTA][0]) { error("Escribe la ruta del archivo .conf."); return; } if (!lee_archivo(g_bf[F_RUTA], 1)) avisa("Archivo le\303\255do."); return;
    case A_PEGAR_CLIP: { uint32_t n = 0; const char *t = clip_text(&n); if (!t || !n) { error("El portapapeles est\303\241 vac\303\255o."); return; }
        static char b[4096]; if (n >= sizeof b) n = sizeof b - 1;
        for (uint32_t i = 0; i < n; i++) b[i] = t[i];
        b[n] = 0; tf_set(&g_tf[F_CONF], b);
        for (uint32_t i = 0; i < n; i++) ((volatile char *)b)[i] = 0;
        g_foco = F_CONF; ++g_ver; return; }
    case A_COPIAR_PUB: { uint8_t pub[32]; char b[45]; wg_publica(g_priv, pub); wg_clave_b64(pub, b); clip_set_text(b, 44); avisa("Clave p\303\272blica copiada."); return; }
    case A_NUEVA_CLAVE: clave_nueva(); avisa("Clave nueva: da de alta la nueva clave p\303\272blica en el servidor."); return;
    }
}
int vpn_app_clip_op(int op)
{
    vpn_app_init();
    if ((g_modo == MO_FORM || g_modo == MO_PEGAR) && g_foco >= 0 && g_foco < NF) { tf_clip(&g_tf[g_foco], op); ++g_ver; return 1; }
    return 1;
}

/* ---------------------------------------------------------------- raton y teclado */
static void vpn_sel_listo(void)                                    /* SOMA_926_SELECTOR: la ruta elegida, al campo, y se lee */
{
    const char *r = selector_ruta(&g_selec);
    tf_set(&g_tf[F_RUTA], r);
    if (!lee_archivo(r, 1)) avisa("Archivo le\303\255do.");
}
int vpn_app_click(int32_t mx, int32_t my, uint32_t wx, uint32_t wy, uint32_t ww, uint32_t wh)
{
    (void)wx; (void)wy; (void)ww; (void)wh;
    vpn_app_init(); ++g_ver;
    if (selector_activo(&g_selec)) { if (selector_clic(&g_selec, mx, my) == SEL_LISTO) vpn_sel_listo(); return 0; }   /* SOMA_926_SELECTOR */
    for (int i = g_nh - 1; i >= 0; i--) {
        struct hit *t = &g_hit[i]; if (mx < t->x || mx >= t->x + t->w || my < t->y || my >= t->y + t->h) continue;
        if (t->tipo == H_BOTON) { accion(t->val); return 0; }
        if (t->tipo == H_CAMPO) { g_foco = t->val; tf_press(&g_tf[t->val], mx, my, keyboard_shift_held()); return 0; }
    }
    return 0;
}
static int g_held_ant;
int vpn_app_mouse(int32_t mx, int32_t my, uint32_t wx, uint32_t wy, uint32_t ww, uint32_t wh, int wheel, int held, int rclick)
{
    (void)wx; (void)wy; (void)ww; (void)wh; (void)rclick;
    int r = 0;
    if (selector_activo(&g_selec)) {                              /* SOMA_926_SELECTOR */
        if (selector_arrastra(&g_selec, mx, my, held)) r = 1;         /* SOMA_930: se mueve arrastrando la cabecera */
        if (wheel) { selector_rueda(&g_selec, -wheel); r = 1; }
        if (mx != g_smx || my != g_smy) { g_smx = mx; g_smy = my; r = 1; }
        g_held_ant = held; if (r) ++g_ver;
        return r;
    }
    g_smx = mx; g_smy = my;
    if (g_modo != MO_LISTA && g_foco >= 0 && g_foco < NF) {
        if (held && g_tf[g_foco].dragging && tf_drag(&g_tf[g_foco], mx, my, held)) r = 1;
        if (!held && g_held_ant) tf_drag(&g_tf[g_foco], mx, my, 0);
        if (wheel && g_foco == F_CONF) { g_tf[F_CONF].scroll -= rueda_filas(wheel, 1); if (g_tf[F_CONF].scroll < 0) g_tf[F_CONF].scroll = 0; r = 1; }
    }
    g_held_ant = held;
    if (r) ++g_ver;
    return r;
}
int vpn_app_key(char ch)
{
    int c = (uint8_t)ch, ctrl = keyboard_ctrl_held(), shift = keyboard_shift_held();
    vpn_app_init(); ++g_ver;
    if (selector_activo(&g_selec)) { if (selector_tecla(&g_selec, ch) == SEL_LISTO) vpn_sel_listo(); return 1; }   /* SOMA_926_SELECTOR */
    if (g_modo == MO_LISTA) {
        if (c == 27) return 0;
        if ((c == 13 || c == 10) && g_npf == 1 && vpn_estado() == VPN_APAGADA) enciende(0);
        return 1;
    }
    if (c == 27) { g_modo = MO_LISTA; return 1; }
    static const int ORDEN_F[] = { F_NOMBRE, F_SERVIDOR, F_PUB, F_DIR, F_DNS, F_RUTAS, F_PSK };
    static const int ORDEN_P[] = { F_NOMBRE2, F_RUTA, F_CONF };
    const int *o = g_modo == MO_FORM ? ORDEN_F : ORDEN_P; int no = g_modo == MO_FORM ? 7 : 3;
    if (c == 9) { int k = 0; while (k < no && o[k] != g_foco) k++; k = (k + (shift ? no - 1 : 1)) % no; g_foco = o[k]; return 1; }
    if (g_foco == F_RUTA && (c == 13 || c == 10)) { accion(A_LEER); return 1; }
    int r = tf_key(&g_tf[g_foco], ch, ctrl, shift);
    if (r == TF_ENTER) guarda();
    return 1;
}

/* ---------------------------------------------------------------- la orden `vpn` */
static void put(char *o, uint32_t cap, uint32_t *p, const char *s) { if (!cap) return; uint32_t q = *p; if (q >= cap) { o[cap - 1] = 0; return; } while (s && *s && q + 1 < cap) o[q++] = *s++; o[q] = 0; *p = q; }   /* SOMA_642_GCC15 */
static const char *salta(const char *s) { while (*s == ' ') s++; return s; }
static const char *palabra(const char *s, const char *w) { s = salta(s); uint32_t n = sl(w); for (uint32_t i = 0; i < n; i++) if (baja(s[i]) != w[i]) return 0; if (s[n] && s[n] != ' ') return 0; return salta(s + n); }
static void estado_txt(char *out, uint32_t max, uint32_t *p)
{
    struct vpn_info i; vpn_info(&i);
    char d[400]; d[0] = 0;
    if (i.estado == VPN_ACTIVA || i.estado == VPN_SIN_RESPUESTA) {
        char ip[20]; ip_txt(i.ip, ip, sizeof ip);
        cat(d, i.estado == VPN_ACTIVA ? "VPN conectada a " : "VPN encendida pero sin respuesta de ", sizeof d); cat(d, i.nombre, sizeof d);
        cat(d, " (", sizeof d); cat(d, i.servidor, sizeof d); cat(d, "). Tu direcci\303\263n en la VPN: ", sizeof d); cat(d, ip, sizeof d);
        cat(d, i.todo ? ". Todo el tr\303\241fico va por ella." : ". Solo algunas redes van por ella.", sizeof d);
        if (i.saludo_hace_s != 0xFFFFFFFFu) { char h[40]; hace_txt(i.saludo_hace_s, h, sizeof h); cat(d, " \303\232ltimo saludo ", sizeof d); cat(d, h, sizeof d); cat(d, ".", sizeof d); }
        char b1[24], b2[24]; bytes_txt(i.bytes_env, b1, sizeof b1); bytes_txt(i.bytes_rec, b2, sizeof b2);
        cat(d, " Enviado ", sizeof d); cat(d, b1, sizeof d); cat(d, ", recibido ", sizeof d); cat(d, b2, sizeof d); cat(d, ".\n", sizeof d);
    } else if (i.estado == VPN_CONECTANDO) { cat(d, "VPN conectando con ", sizeof d); cat(d, i.nombre, sizeof d); cat(d, "\342\200\246\n", sizeof d); }
    else if (i.estado == VPN_ERROR) { cat(d, "VPN apagada: ", sizeof d); cat(d, i.err, sizeof d); cat(d, "\n", sizeof d); }
    else cat(d, "VPN apagada.\n", sizeof d);
    put(out, max, p, d);
}
int vpn_cmd(const char *args, char *out, uint32_t max)
{
    uint32_t p = 0; out[0] = 0; const char *r;
    pf_carga();
    args = salta(args ? args : "");
    if (!*args || palabra(args, "estado")) {
        estado_txt(out, max, &p);
        if (!g_npf) put(out, max, &p, "No hay perfiles (vpn importa <archivo.conf> o vpn ventana).\n");
        for (int i = 0; i < g_npf; i++) { put(out, max, &p, "  "); put(out, max, &p, g_pf[i].nombre); put(out, max, &p, "\n"); }
        if (!*args) put(out, max, &p, "Uso: vpn conecta [perfil] | vpn desconecta | vpn importa <archivo.conf> [nombre] | vpn clave <perfil> | vpn ventana\n");
        return 1;
    }
    if ((r = palabra(args, "conecta")) || (r = palabra(args, "conectar")) || (r = palabra(args, "enciende")) || (r = palabra(args, "on"))) {
        int i = *r ? pf_busca(r) : g_npf == 1 ? 0 : -1;
        if (i < 0) { put(out, max, &p, *r ? "No hay un perfil con ese nombre.\n" : g_npf ? "Hay varios perfiles: di cu\303\241l (vpn conecta <perfil>).\n" : "No hay perfiles: vpn importa <archivo.conf>.\n"); return 1; }
        struct wg_conf c; char e[160];
        if (wg_conf_lee(g_pf[i].conf, &c, e, sizeof e)) { put(out, max, &p, e); put(out, max, &p, "\n"); return 1; }
        int k = vpn_enciende(&c, g_pf[i].nombre, e, sizeof e);
        for (uint32_t z = 0; z < sizeof c; z++) ((volatile uint8_t *)&c)[z] = 0;
        if (k) { put(out, max, &p, e); put(out, max, &p, "\n"); return 1; }
        g_activo_pf = i;
        (void)vpn_espera(17000);
        estado_txt(out, max, &p); ++g_ver;
        return 1;
    }
    if (palabra(args, "desconecta") || palabra(args, "desconectar") || palabra(args, "apaga") || palabra(args, "off")) {
        vpn_apaga(); g_activo_pf = -1; ++g_ver; put(out, max, &p, "VPN apagada.\n"); return 1;
    }
    if ((r = palabra(args, "importa")) || (r = palabra(args, "importar"))) {
        char ruta[200]; uint32_t k = 0; while (r[k] && r[k] != ' ' && k + 1 < sizeof ruta) { ruta[k] = r[k]; k++; } ruta[k] = 0;
        if (!ruta[0]) { put(out, max, &p, "Uso: vpn importa <archivo.conf> [nombre]\n"); return 1; }
        const char *nm = salta(r + k);
        uint32_t n = 0; char *b = vfs_read_alloc(ruta, &n);
        if (!b) { put(out, max, &p, "No puedo leer ese archivo.\n"); return 1; }
        struct wg_conf c; char e[160]; int bad = wg_conf_lee(b, &c, e, sizeof e);
        for (uint32_t z = 0; z < n; z++) ((volatile char *)b)[z] = 0;
        kfree(b);
        if (bad) { put(out, max, &p, e); put(out, max, &p, "\n"); return 1; }
        char nombre[48]; if (*nm) cpy(nombre, nm, sizeof nombre); else wg_nombre_de_ruta(ruta, nombre, sizeof nombre);
        int i = pf_pon(nombre, &c, -1);
        for (uint32_t z = 0; z < sizeof c; z++) ((volatile uint8_t *)&c)[z] = 0;
        if (i == -2) { put(out, max, &p, "Los perfiles est\303\241n en el llavero: desbloquea la sesi\303\263n.\n"); return 1; }   /* SOMA_397_CLAVES_RED */
        if (i < 0) { put(out, max, &p, "Hay 16 perfiles: borra alguno.\n"); return 1; }
        ++g_ver;
        put(out, max, &p, "Perfil guardado: "); put(out, max, &p, nombre); put(out, max, &p, " (vpn conecta "); put(out, max, &p, nombre); put(out, max, &p, ")\n");
        return 1;
    }
    if ((r = palabra(args, "clave"))) {
        int i = *r ? pf_busca(r) : g_npf == 1 ? 0 : -1;
        if (i < 0) { put(out, max, &p, "Uso: vpn clave <perfil>\n"); return 1; }
        struct wg_conf c; char e[160]; if (wg_conf_lee(g_pf[i].conf, &c, e, sizeof e)) { put(out, max, &p, e); put(out, max, &p, "\n"); return 1; }
        uint8_t pub[32]; char b[45]; wg_publica(c.priv, pub); wg_clave_b64(pub, b);
        for (uint32_t z = 0; z < sizeof c; z++) ((volatile uint8_t *)&c)[z] = 0;
        put(out, max, &p, "Clave p\303\272blica de SOMA en "); put(out, max, &p, g_pf[i].nombre); put(out, max, &p, ": "); put(out, max, &p, b); put(out, max, &p, "\n");
        return 1;
    }
    if (palabra(args, "ventana") || palabra(args, "abre") || palabra(args, "abrir")) {
        extern void gui_open_vpn(void);
        gui_open_vpn(); put(out, max, &p, "Aplicaci\303\263n VPN abierta.\n"); return 1;
    }
    put(out, max, &p, "Uso: vpn [estado] | vpn conecta [perfil] | vpn desconecta | vpn importa <archivo.conf> [nombre] | vpn clave <perfil> | vpn ventana\n");
    return 1;
}
