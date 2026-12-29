/* SOMA_733_GESTOR_DESCARGAS: ver gestor_app.h (y el motor en gestor_desc.h) */
#include <stdint.h>
#include <stddef.h>
#include "gestor_app.h"
#include "rueda.h"   /* SOMA_1304_RUEDA */
#include "gestor_desc.h"
#include "web_net.h"
#include "fb.h"
#include "web_font.h"
#include "textfield.h"
#include "clipboard.h"
#include "mem.h"
#include "fs.h"
#include "thread.h"
#include "mutex.h"
#include "idt.h"
#include "acceso.h"
#include "unidades.h"
#include "bigfs.h"
#include "bigfs_glue.h"
#include "tls13.h"

extern int keyboard_ctrl_held(void);
extern int keyboard_shift_held(void);
void gui_open_file_manager(const char *folder);

#define K_WIN   0x000C111Bu
#define K_BAR   0x00131A27u
#define K_LINE  0x00212B3Bu
#define K_TXT   0x00E5EAF2u
#define K_DIM   0x008592A8u
#define K_ACC   0x0038BDF8u
#define K_OK    0x0034D399u
#define K_RED   0x00F87171u
#define K_AMB   0x00FBBF24u
#define CONF "/etc/descargas.txt"
#define TRABAJADORES 3

static uint32_t sl(const char *s) { uint32_t n = 0; while (s && s[n]) n++; return n; }
static void cat(char *d, const char *s, uint32_t max) { uint32_t i = sl(d), j = 0; while (s && s[j] && i + 1 < max) d[i++] = s[j++]; if (max) d[i] = 0; }
static void cpy(char *d, const char *s, uint32_t max) { if (!max) return; d[0] = 0; cat(d, s, max); }
static void num(char *d, uint32_t max, uint64_t v) { char t[24]; int n = 0; do { t[n++] = (char)('0' + v % 10); v /= 10; } while (v); char r[24]; for (int i = 0; i < n; i++) r[i] = t[n - 1 - i]; r[n] = 0; cat(d, r, max); }
static int empieza(const char *s, const char *p) { while (*p) if (*s++ != *p++) return 0; return 1; }

/* ================================================================ las ops del motor */
static struct kmutex g_mx;
static void o_cierra(void) { kmutex_lock(&g_mx); }
static void o_abre(void) { kmutex_unlock(&g_mx); }
static uint64_t o_ms(void) { return timer_get_uptime_ms(); }
static int64_t o_seg(void) { uint64_t t = tls13_unix_time ? tls13_unix_time() : 0; return t ? (int64_t)t : (int64_t)(timer_get_uptime_ms() / 1000); }
static const char *o_carpeta(void)
{
    static char c[96]; acceso_carpeta(ACC_DESCARGAS, c, sizeof c);
    if (unid_ruta(c, 0) >= 0) (void)unid_mkdir(c, 0);
    return c;
}
struct pide_st { struct gd_resp *r; void (*vivo)(void *, uint64_t, uint64_t); void *a; int fin; };
static void p_cb(const char *raw, uint32_t n, void *x)
{
    struct pide_st *s = (struct pide_st *)x;
    if (!s->fin) {                                                       /* las cabeceras, en cuanto estan enteras */
        struct gd_resp t; __builtin_memset(&t, 0, sizeof t);
        int f = gd_cabeceras(raw, n, &t);
        if (f <= 0) return;
        s->fin = f; s->r->inicio = t.inicio; s->r->total = t.total; s->r->con_rango = t.con_rango; cpy(s->r->nombre, t.nombre, sizeof s->r->nombre);
    }
    if (s->vivo && n >= (uint32_t)s->fin) s->vivo(s->a, n - (uint32_t)s->fin, s->r->total);
}
static int o_pide(const char *url, uint64_t desde, uint32_t cuanto, const volatile int *parar, struct gd_resp *r,
                  void (*vivo)(void *, uint64_t, uint64_t), void *a)
{
    struct wn_resp *rs = (struct wn_resp *)kmalloc(sizeof *rs);
    if (!rs) { cpy(r->err, "sin memoria", sizeof r->err); return -1; }
    __builtin_memset(rs, 0, sizeof *rs);
    char rango[96]; rango[0] = 0;
    if (cuanto) { cat(rango, "Range: bytes=", sizeof rango); num(rango, sizeof rango, desde); cat(rango, "-", sizeof rango); num(rango, sizeof rango, desde + cuanto - 1); cat(rango, "\r\n", sizeof rango); }
    struct wn_req rq; __builtin_memset(&rq, 0, sizeof rq);
    rq.url = url; rq.want_binary = 1; rq.timeout_ms = 30000; rq.cancel = parar; rq.accept = "*/*";
    rq.max_body = cuanto ? cuanto + 65536u : GD_ENTERA_MAX;
    rq.extra_headers = rango[0] ? rango : 0; rq.direct = 1; rq.top_level = 1;
    struct pide_st st = { r, vivo, a, 0 };
#if defined(__x86_64__)
    int rc = wn_fetch_isolated_vivo(&rq, rs, p_cb, &st);                /* netsvc (ring 3): las cabeceras y el avance */
#else
    (void)p_cb; int rc = wn_fetch(&rq, rs);
#endif
    r->priv = rs;
    r->status = rs->status; r->body = (const uint8_t *)rs->body; r->len = rs->body ? rs->len : 0; r->cortada = rs->corte != 0;
    cpy(r->err, rs->err, sizeof r->err);
    if (r->status == 206 && !st.fin) r->inicio = desde;                  /* sin cabeceras a la vista: es el que se pidio */
    return rc == 0 ? 0 : rc;
}
static void o_suelta(struct gd_resp *r)
{
    struct wn_resp *rs = (struct wn_resp *)r->priv; if (!rs) return;
#if defined(__x86_64__)
    wn_free_isolated(rs);
#else
    wn_free(rs);
#endif
    kfree(rs); r->priv = 0;
}
static int o_escribe(const char *ruta, uint64_t off, const uint8_t *d, uint32_t n)
{
    if (unid_ruta(ruta, 0) >= 0) {
        if (off == 0) return unid_escribir(ruta, d, n, 0) == 0 ? 0 : -1;
        uint64_t t = 0; int dir = 0;
        if (unid_tam(ruta, &t, &dir) || dir || t != off) return -1;
        return unid_anadir(ruta, d, n, 0) == 0 ? 0 : -1;
    }
    int e = 0; struct bigfs *fs = bigfs_sys(&e); uint32_t ino;
    if (!fs) {                                                           /* sin disco (BIGFS sin formatear): en memoria, entero */
        if (off == 0) return vfs_write(ruta, (const char *)d, n) >= 0 ? 0 : -1;
        uint32_t m = 0; char *v = vfs_read_alloc(ruta, &m);
        if (!v || m != off) { if (v) kfree(v); return -1; }
        char *t = (char *)kmalloc((size_t)off + n); if (!t) { kfree(v); return -1; }
        __builtin_memcpy(t, v, m); __builtin_memcpy(t + m, d, n); kfree(v);
        int r = vfs_write(ruta, t, (uint32_t)(off + n)) >= 0 ? 0 : -1; kfree(t); return r;
    }
    if (bigfs_lookup(fs, ruta, &ino) != (int)BIGFS_T_FILE) { if (off || bigfs_create(fs, ruta, &ino) < 0) return -1; }
    else if (off == 0 && bigfs_truncate(fs, ino, 0) < 0) return -1;
    return bigfs_write(fs, ino, off, d, n) == (int64_t)n ? 0 : -1;
}
static int64_t o_tam(const char *ruta)
{
    if (unid_ruta(ruta, 0) >= 0) { uint64_t t = 0; int dir = 0; return unid_tam(ruta, &t, &dir) == 0 && !dir ? (int64_t)t : -1; }
    int e = 0; struct bigfs *fs = bigfs_sys(&e); uint32_t ino; struct bigfs_stat st;
    if (fs && bigfs_lookup(fs, ruta, &ino) == (int)BIGFS_T_FILE && bigfs_stat(fs, ino, &st) == 0) return (int64_t)st.size;
    int v = vfs_size(ruta); return v >= 0 ? v : -1;
}
static int o_renombra(const char *de, const char *a)
{
    if (unid_ruta(de, 0) >= 0) return unid_renombrar(de, a, 0) == 0 ? 0 : -1;
    int e = 0; struct bigfs *fs = bigfs_sys(&e);
    if (fs) return bigfs_rename(fs, de, a) == 0 ? 0 : -1;
    uint32_t m = 0; char *v = vfs_read_alloc(de, &m); if (!v) return -1;   /* en memoria: copiar y borrar */
    int r = vfs_write(a, v, m) >= 0 && vfs_delete(de) == 0 ? 0 : -1; kfree(v); return r;
}
static int o_borra(const char *ruta)
{
    if (unid_ruta(ruta, 0) >= 0) return unid_borrar(ruta, 0) == 0 ? 0 : -1;
    int e = 0; struct bigfs *fs = bigfs_sys(&e);
    if (fs && bigfs_unlink(fs, ruta) == 0) return 0;
    return vfs_delete(ruta);
}
static int o_guarda(const char *t, uint32_t n) { return vfs_write(CONF, t, n) < 0 ? -1 : 0; }
static char *o_lee(uint32_t *n) { return vfs_read_alloc(CONF, n); }
static void o_libera(void *p) { kfree(p); }
static const struct gd_ops OPS = { o_pide, o_suelta, o_escribe, o_tam, o_renombra, o_borra, o_guarda, o_lee, o_libera, o_ms, o_seg, o_cierra, o_abre, o_carpeta };

/* ================================================================ el servicio */
static volatile int g_arrancado;
static void trabajador(void *x)
{
    (void)x;
    for (;;) if (!gd_trabaja()) thread_sleep(gd_activas() ? 150 : 400);
}
void gestor_arranca(void)
{
    if (__atomic_exchange_n(&g_arrancado, 1, __ATOMIC_ACQ_REL)) return;
    kmutex_init(&g_mx, "descargas");
    gd_pon_ops(&OPS);
    (void)gd_carga();
    for (int i = 0; i < TRABAJADORES; i++) (void)thread_create("dl_tgestor", trabajador, 0);   /* "dl_t": prioridad de fondo */
}
uint32_t gestor_pide(const char *url) { gestor_arranca(); return gd_anade(url); }

/* ================================================================ la ventana */
enum { A_NADA = 0, A_BAJA, A_PAUSA_TODAS, A_SIGUE_TODAS, A_CARPETA, A_LIMPIA, A_CAMPO,
       A_PAUSA = 100, A_SIGUE = 200, A_CANCELA = 300, A_QUITA = 400, A_ABRE = 500 };
struct hit { int x, y, w, h, a; uint32_t id; };
#define MAXH 200
static struct hit g_hit[MAXH]; static int g_nh;
static struct tfield g_tf; static char g_url[GD_URL_MAX];
static int g_init, g_foco, g_scroll, g_alto, g_vista, g_mx_ = -1, g_my_ = -1;
static uint32_t g_ver = 1, g_ver_motor;
static char g_msg[160]; static uint64_t g_msg_t;
static void hit(int x, int y, int w, int h, int a, uint32_t id) { if (g_nh < MAXH) { struct hit *t = &g_hit[g_nh++]; t->x = x; t->y = y; t->w = w; t->h = h; t->a = a; t->id = id; } }
static void avisa(const char *m) { cpy(g_msg, m, sizeof g_msg); g_msg_t = timer_get_uptime_ms(); g_ver++; }

static int tw(const char *s, int px, int fl) { return wf_width(s, sl(s), px, fl); }
static void tx(int x, int top, int h, const char *s, int px, uint32_t col, int fl)
{
    int n = (int)sl(s); if (!n) return;
    int p = wf_ui_px(px); wf_draw(x, top + (h + (p * 72) / 100) / 2, s, (uint32_t)n, px, col, fl, 255);
}
static void txc(int x, int top, int w, int h, const char *s, int px, uint32_t col, int fl)   /* recortado con "..." */
{
    char b[300]; cpy(b, s, sizeof b);
    if (tw(b, px, fl) > w) {
        uint32_t k = sl(b);
        while (k > 0 && tw(b, px, fl) + tw("\342\200\246", px, fl) > w) { k--; while (k > 0 && ((uint8_t)b[k] & 0xC0) == 0x80) k--; b[k] = 0; }
        cat(b, "\342\200\246", sizeof b);
    }
    tx(x, top, h, b, px, col, fl);
}
static int boton(int x, int y, const char *t, int a, uint32_t id, uint32_t col)
{
    int w = tw(t, 13, 0) + 28;
    int sobre = g_mx_ >= x && g_mx_ < x + w && g_my_ >= y && g_my_ < y + 30;
    fb_fill_rrect_aa(x, y, w, 30, 9, sobre ? 0xFF243049u : 0xFF182133u);
    fb_stroke_rrect_aa(x, y, w, 30, 9, 0xFF263142u);
    tx(x + 14, y, 30, t, 13, col ? col : K_TXT, 0);
    hit(x, y, w, 30, a, id);
    return w;
}
static uint32_t color_ext(const char *n, char *ext, uint32_t cap)
{
    const char *e = 0; for (const char *p = n; *p; p++) if (*p == '.') e = p + 1;
    ext[0] = 0; if (e) { uint32_t k = 0; while (e[k] && k + 1 < cap && k < 4) { char c = e[k]; ext[k] = c >= 'a' && c <= 'z' ? (char)(c - 32) : c; k++; } ext[k] = 0; }
    if (!ext[0]) cpy(ext, "?", cap);
    static const struct { const char *e; uint32_t c; } C[] = { { "ZIP", 0xFBBF24 }, { "7Z", 0xFBBF24 }, { "RAR", 0xFBBF24 }, { "GZ", 0xFBBF24 }, { "TAR", 0xFBBF24 },
        { "ISO", 0xA78BFA }, { "IMG", 0xA78BFA }, { "MP3", 0x34D399 }, { "OGG", 0x34D399 }, { "FLAC", 0x34D399 }, { "WAV", 0x34D399 }, { "MP4", 0xF472B6 },
        { "MKV", 0xF472B6 }, { "WEBM", 0xF472B6 }, { "PDF", 0xF87171 }, { "GB", 0xE11D48 }, { "GBC", 0xE11D48 }, { "GBA", 0xE11D48 }, { "MD", 0xE11D48 },
        { "NES", 0xE11D48 }, { "SFC", 0xE11D48 }, { "EXE", 0x94A3B8 } };
    for (unsigned i = 0; i < sizeof C / sizeof C[0]; i++) { const char *a = C[i].e, *b = ext; while (*a && *a == *b) { a++; b++; } if (!*a && !*b) return C[i].c; }
    return 0x38BDF8;
}
static const char *const EST[GD_N_ESTADOS] = { "En espera", "Descargando", "En pausa", "Completada", "Error", "Cancelada" };
static void linea_estado(const struct gd_info *i, char *o, uint32_t cap)
{
    char a[32], b[32]; o[0] = 0;
    gd_tam_txt(i->hecho, a, sizeof a);
    if (i->total) gd_tam_txt(i->total, b, sizeof b);
    switch (i->estado) {
    case GD_BAJANDO: case GD_ESPERA:
        cat(o, a, cap); if (i->total) { cat(o, " de ", cap); cat(o, b, cap); }
        if (i->estado == GD_BAJANDO && i->vel) {
            char v[32]; gd_tam_txt(i->vel, v, sizeof v); cat(o, "  \302\267  ", cap); cat(o, v, cap); cat(o, "/s", cap);
            if (i->total > i->hecho) { char t[32]; gd_tiempo_txt((i->total - i->hecho) / i->vel + 1, t, sizeof t); cat(o, "  \302\267  quedan ", cap); cat(o, t, cap); }
        } else if (i->estado == GD_ESPERA) { cat(o, "  \302\267  ", cap); cat(o, i->err[0] ? "reintentando: " : "en espera", cap); if (i->err[0]) cat(o, i->err, cap); }
        break;
    case GD_PAUSA: cat(o, "En pausa  \302\267  ", cap); cat(o, a, cap); if (i->total) { cat(o, " de ", cap); cat(o, b, cap); }
        if (i->reanudable == GD_REANUDA_NO && i->hecho) cat(o, "  \302\267  este servidor no deja seguir: empezar\303\241 de nuevo", cap);
        break;
    case GD_HECHA: cat(o, "Completada  \302\267  ", cap); cat(o, i->total ? b : a, cap); break;
    case GD_ERROR: cat(o, "Error: ", cap); cat(o, i->err, cap); if (i->hecho) { cat(o, "  \302\267  guardado ", cap); cat(o, a, cap); } break;
    case GD_CANCELADA: cat(o, "Cancelada", cap); break;
    }
}
static void carpeta_de(const char *ruta, char *o, uint32_t cap) { cpy(o, ruta, cap); int k = (int)sl(o); while (k > 0 && o[k - 1] != '/') k--; if (k > 1) o[k - 1] = 0; }

void gestor_app_init(void)
{
    gestor_arranca();
    if (g_init) return;
    g_init = 1;
    tf_init(&g_tf, g_url, sizeof g_url, 0);
}
uint32_t gestor_app_version(void) { return g_ver ^ (gd_version() << 8); }
int gestor_app_tick(void)
{
    uint32_t v = gd_version();
    if (v != g_ver_motor) { g_ver_motor = v; return 1; }
    return 0;
}
void gestor_app_render(uint32_t wx, uint32_t wy, uint32_t ww, uint32_t wh, int focused)
{
    (void)focused; gestor_app_init(); g_nh = 0;
    int x = (int)wx, y = (int)wy, w = (int)ww, h = (int)wh;
    fb_fill_rect(wx, wy, ww, wh, K_WIN);
    fb_set_clip(x, y, w, h);
    /* cabecera */
    int cx = x + 24, cw = w - 48, yy = y + 16;
    tx(cx, yy, 32, "Descargas", 22, K_TXT, WF_BOLD);
    {   char r[160]; r[0] = 0; int act = gd_activas(), n = gd_n();
        if (act) { num(r, sizeof r, (uint64_t)act); cat(r, act == 1 ? " activa" : " activas", sizeof r);
                   uint64_t v = gd_vel_total(); if (v) { char t[32]; gd_tam_txt(v, t, sizeof t); cat(r, "  \302\267  ", sizeof r); cat(r, t, sizeof r); cat(r, "/s", sizeof r); } }
        else if (n) { num(r, sizeof r, (uint64_t)n); cat(r, n == 1 ? " en la lista" : " en la lista", sizeof r); }
        else cpy(r, "Nada todav\303\255a", sizeof r);
        tx(cx + tw("Descargas", 22, WF_BOLD) + 16, yy + 4, 28, r, 13, act ? K_ACC : K_DIM, 0); }
    {   int bx = x + w - 24;
        const char *L[4] = { "Limpiar terminadas", "Abrir la carpeta", "Reanudar todas", "Pausar todas" }; const int A[4] = { A_LIMPIA, A_CARPETA, A_SIGUE_TODAS, A_PAUSA_TODAS };
        for (int i = 0; i < 4; i++) { int bw = tw(L[i], 13, 0) + 28; if (bx - bw < cx + 340) break; bx -= bw; boton(bx, yy + 1, L[i], A[i], 0, 0); bx -= 8; } }
    yy += 52;
    /* pegar una direccion */
    {   int bw = tw("Descargar", 13, WF_BOLD) + 32, fw = cw - bw - 10;
        tf_render(&g_tf, cx, yy, fw, 34, g_foco, "Pega aqu\303\255 una direcci\303\263n (https://\342\200\246) para descargarla", K_TXT);
        hit(cx, yy, fw, 34, A_CAMPO, 0);
        fb_fill_rrect_aa(cx + fw + 10, yy, bw, 34, 9, 0xFF1D4ED8u); tx(cx + fw + 26, yy + 2, 30, "Descargar", 13, 0x00FFFFFF, WF_BOLD); hit(cx + fw + 10, yy, bw, 34, A_BAJA, 0);
        yy += 50; }
    /* la lista */
    int top = yy, alto = y + h - 30 - top, fila = 84;
    g_vista = alto; int n = gd_n(); g_alto = n * fila;
    if (g_scroll > g_alto - alto) g_scroll = g_alto - alto;
    if (g_scroll < 0) g_scroll = 0;
    if (!n) {
        tx(cx + (cw - tw("No hay descargas", 16, WF_BOLD)) / 2, top + 60, 30, "No hay descargas", 16, K_DIM, WF_BOLD);
        const char *t = "Los archivos que bajes desde el navegador aparecen aqu\303\255. Puedes pausarlos y reanudarlos cuando quieras, tambi\303\251n despu\303\251s de apagar.";
        int tw2 = tw(t, 12, 0); tx(cx + (cw - tw2) / 2 > cx ? cx + (cw - tw2) / 2 : cx, top + 92, 24, t, 12, K_DIM, 0);
    }
    fb_set_clip(x, top, w, alto);
    for (int k = 0; k < n; k++) {
        int ry = top + k * fila - g_scroll; if (ry + fila < top || ry > top + alto) continue;
        struct gd_info i; if (gd_info_i(k, &i)) break;
        fb_fill_rrect_aa(cx, ry, cw, fila - 10, 12, 0xFF111A2Au);
        char ext[8]; uint32_t col = color_ext(i.nombre, ext, sizeof ext);
        fb_fill_rrect_aa(cx + 14, ry + 14, 46, 46, 10, 0xFF000000u | col);
        tx(cx + 14 + (46 - tw(ext, 12, WF_BOLD)) / 2, ry + 14, 46, ext, 12, 0x000B1220, WF_BOLD);
        int ix = cx + 76, iw = cw - 76 - 14;
        /* botones a la derecha */
        int bx = cx + cw - 14; char tmp[16]; (void)tmp;
        struct { const char *t; int a; uint32_t c; } B[3]; int nb = 0;
        if (i.estado == GD_BAJANDO || i.estado == GD_ESPERA) { B[nb].t = "Pausar"; B[nb].a = A_PAUSA; B[nb++].c = 0; B[nb].t = "Cancelar"; B[nb].a = A_CANCELA; B[nb++].c = K_RED; }
        else if (i.estado == GD_PAUSA) { B[nb].t = "Reanudar"; B[nb].a = A_SIGUE; B[nb++].c = K_OK; B[nb].t = "Cancelar"; B[nb].a = A_CANCELA; B[nb++].c = K_RED; }
        else if (i.estado == GD_ERROR) { B[nb].t = "Reintentar"; B[nb].a = A_SIGUE; B[nb++].c = K_AMB; B[nb].t = "Quitar"; B[nb].a = A_QUITA; B[nb++].c = 0; }
        else if (i.estado == GD_HECHA) { B[nb].t = "Abrir la carpeta"; B[nb].a = A_ABRE; B[nb++].c = K_OK; B[nb].t = "Quitar"; B[nb].a = A_QUITA; B[nb++].c = 0; }
        else { B[nb].t = "Quitar"; B[nb].a = A_QUITA; B[nb++].c = 0; }
        for (int b = nb - 1; b >= 0; b--) { int bw = tw(B[b].t, 13, 0) + 28; bx -= bw; boton(bx, ry + 12, B[b].t, B[b].a, i.id, B[b].c); bx -= 8; }
        int tww = bx - ix - 10;
        txc(ix, ry + 10, tww, 24, i.nombre, 15, K_TXT, WF_BOLD);
        char l[300]; linea_estado(&i, l, sizeof l);
        uint32_t lc = i.estado == GD_ERROR ? K_RED : i.estado == GD_HECHA ? K_OK : i.estado == GD_PAUSA ? K_AMB : K_DIM;
        txc(ix, ry + 32, tww, 20, l, 12, lc, 0);
        /* la barra */
        if (i.estado != GD_HECHA && i.estado != GD_CANCELADA && !(i.estado == GD_ERROR && !i.hecho)) {
            int by = ry + 58, bw = iw;
            fb_fill_rrect_aa(ix, by, bw, 6, 3, 0xFF1F2937u);
            uint32_t bc = i.estado == GD_PAUSA ? 0xFFFBBF24u : i.estado == GD_ERROR ? 0xFFF87171u : 0xFF38BDF8u;
            if (i.total) { int pw = (int)((uint64_t)bw * (i.hecho > i.total ? i.total : i.hecho) / i.total); if (pw > 0) fb_fill_rrect_aa(ix, by, pw < 6 ? 6 : pw, 6, 3, bc); }
            else if (i.estado == GD_BAJANDO) { int p = (int)((timer_get_uptime_ms() / 8) % (uint64_t)(bw + 80)) - 80; int x0 = p < 0 ? 0 : p, x1 = p + 80 > bw ? bw : p + 80; if (x1 > x0) fb_fill_rrect_aa(ix + x0, by, x1 - x0, 6, 3, bc); }
        } else {
            char d[GD_RUTA_MAX]; carpeta_de(i.ruta, d, sizeof d); txc(ix, ry + 52, tww, 18, d, 11, 0x00566379, 0);
        }
    }
    fb_set_clip(x, y, w, h);
    if (g_alto > alto) {                                                 /* la barra de desplazamiento */
        int th = alto * alto / g_alto; if (th < 30) th = 30;
        int ty = top + (alto - th) * g_scroll / (g_alto - alto);
        fb_fill_rrect_aa(x + w - 10, ty, 5, th, 2, 0x80FFFFFFu);
    }
    if (g_msg[0] && timer_get_uptime_ms() - g_msg_t < 5000) txc(cx, y + h - 26, cw, 20, g_msg, 12, K_ACC, 0);
    else txc(cx, y + h - 26, cw, 20, "Se bajan a trozos: puedes pausar y seguir donde lo dejaste, tambi\303\251n despu\303\251s de apagar.", 11, 0x00566379, 0);
    fb_reset_clip();
}
static void accion(int a, uint32_t id)
{
    struct gd_info i;
    switch (a) {
    case A_BAJA: {
        char u[GD_URL_MAX]; cpy(u, g_url, sizeof u);
        uint32_t k = 0; while (u[k] == ' ') k++;
        if (!u[k]) { avisa("Pega primero una direcci\303\263n."); break; }
        char v[GD_URL_MAX]; if (empieza(u + k, "http://") || empieza(u + k, "https://")) cpy(v, u + k, sizeof v); else { cpy(v, "https://", sizeof v); cat(v, u + k, sizeof v); }
        uint32_t n = sl(v); while (n && v[n - 1] == ' ') v[--n] = 0;
        uint32_t d = gestor_pide(v);
        if (d) { tf_set(&g_tf, ""); g_scroll = 0; avisa("Descarga a\303\261adida."); } else avisa("Esa direcci\303\263n no vale (o la lista est\303\241 llena).");
        break; }
    case A_PAUSA_TODAS: { int n = gd_pausa_todas(); char m[80]; m[0] = 0; num(m, sizeof m, (uint64_t)n); cat(m, n == 1 ? " descarga en pausa." : " descargas en pausa.", sizeof m); avisa(m); break; }
    case A_SIGUE_TODAS: { int n = gd_reanuda_todas(); char m[80]; m[0] = 0; num(m, sizeof m, (uint64_t)n); cat(m, n == 1 ? " descarga sigue." : " descargas siguen.", sizeof m); avisa(m); break; }
    case A_CARPETA: gui_open_file_manager(o_carpeta()); break;
    case A_LIMPIA: { int n = gd_limpia(); char m[80]; m[0] = 0; num(m, sizeof m, (uint64_t)n); cat(m, n == 1 ? " quitada de la lista." : " quitadas de la lista.", sizeof m); avisa(m); break; }
    case A_PAUSA: if (gd_pausa(id) == 0) avisa("En pausa: sigue donde lo dejaste cuando quieras."); break;
    case A_SIGUE: if (gd_reanuda(id) == 0) avisa("Sigue."); break;
    case A_CANCELA: if (gd_cancela(id) == 0) avisa("Cancelada (y borrado lo que se hab\303\255a bajado)."); break;
    case A_QUITA: if (gd_quita(id) == 0) avisa("Quitada de la lista."); break;
    case A_ABRE: if (gd_info_id(id, &i) == 0) { char d[GD_RUTA_MAX]; carpeta_de(i.ruta, d, sizeof d); gui_open_file_manager(d); } break;
    }
    g_ver++;
}
int gestor_app_click(int32_t mx, int32_t my, uint32_t wx, uint32_t wy, uint32_t ww, uint32_t wh)
{
    (void)wx; (void)wy; (void)ww; (void)wh;
    for (int k = g_nh - 1; k >= 0; k--) {
        const struct hit *t = &g_hit[k];
        if (mx < t->x || mx >= t->x + t->w || my < t->y || my >= t->y + t->h) continue;
        if (t->a == A_CAMPO) { g_foco = 1; tf_press(&g_tf, mx, my, keyboard_shift_held()); g_ver++; return 1; }
        g_foco = 0; accion(t->a, t->id); return 1;
    }
    g_foco = 0; g_ver++;
    return 0;
}
int gestor_app_mouse(int32_t mx, int32_t my, uint32_t wx, uint32_t wy, uint32_t ww, uint32_t wh, int wheel, int held, int rclick)
{
    (void)wx; (void)wy; (void)ww; (void)wh; (void)rclick;
    int r = 0;
    if (g_foco && held && g_tf.dragging && tf_drag(&g_tf, mx, my, held)) r = 1;
    if (wheel) { g_scroll -= rueda_px(wheel, 60); r = 1; }
    if (mx != g_mx_ || my != g_my_) { g_mx_ = mx; g_my_ = my; r = 1; }
    if (r) g_ver++;
    return r;
}
int gestor_app_key(char ch)
{
    int c = (uint8_t)ch; g_ver++;
    if (g_foco) {
        if (c == 27) { g_foco = 0; return 1; }
        if (tf_key(&g_tf, ch, keyboard_ctrl_held(), keyboard_shift_held()) == TF_ENTER) accion(A_BAJA, 0);
        return 1;
    }
    if (c == 27) return 0;
    if (c == 14) { g_scroll += 60; return 1; }
    if (c == 16) { g_scroll -= 60; return 1; }
    if (c == 22 || c == 'v') { g_foco = 1; return tf_clip(&g_tf, CLIP_OP_PASTE) , 1; }   /* pegar: directamente al campo */
    return 1;
}
int gestor_app_clip_op(int op) { if (op == CLIP_OP_PASTE) g_foco = 1; return g_foco ? tf_clip(&g_tf, op) : 0; }

/* ================================================================ la orden (descargar gestor|lista|pausa|sigue|cancela|limpia) */
static int nid(const char *s) { uint32_t v = 0; while (*s == ' ') s++; while (*s >= '0' && *s <= '9') v = v * 10 + (uint32_t)(*s++ - '0'); return (int)v; }
int gestor_orden(const char *args, char *out, uint32_t max)
{
    gestor_arranca();
    while (*args == ' ') args++;
    out[0] = 0;
    if (empieza(args, "gestor ") || empieza(args, "baja ")) {
        const char *u = args + (args[0] == 'g' ? 7 : 5); while (*u == ' ') u++;
        uint32_t id = gestor_pide(u);
        if (!id) { cpy(out, "Esa direcci\303\263n no vale (http o https).\n", max); return 1; }
        struct gd_info i; gd_info_id(id, &i);
        cat(out, "Descarga ", max); num(out, max, id); cat(out, ": ", max); cat(out, i.ruta, max); cat(out, " (en el Gestor de descargas).\n", max);
        return 1;
    }
    if (empieza(args, "pausa") || empieza(args, "sigue") || empieza(args, "cancela") || empieza(args, "quita")) {
        const char *r = args; while (*r && *r != ' ') r++;
        int todas = 0; { const char *q = r; while (*q == ' ') q++; todas = empieza(q, "todas"); }
        int ok;
        if (args[0] == 'p') ok = todas ? gd_pausa_todas() : gd_pausa((uint32_t)nid(r)) == 0;
        else if (args[0] == 's') ok = todas ? gd_reanuda_todas() : gd_reanuda((uint32_t)nid(r)) == 0;
        else if (args[0] == 'c') ok = gd_cancela((uint32_t)nid(r)) == 0;
        else ok = gd_quita((uint32_t)nid(r)) == 0;
        cpy(out, ok ? "Hecho.\n" : "No hay ninguna as\303\255 (mira: descargar lista).\n", max);
        return 1;
    }
    if (empieza(args, "limpia")) { int n = gd_limpia(); num(out, max, (uint64_t)n); cat(out, " quitadas de la lista.\n", max); return 1; }
    if (empieza(args, "lista") || !*args) {
        int n = gd_n();
        if (!n) { cpy(out, "No hay descargas. Uso: descargar gestor <url> | lista | pausa <n|todas> | sigue <n|todas> | cancela <n> | quita <n> | limpia\n", max); return 1; }
        for (int k = 0; k < n; k++) {
            struct gd_info i; if (gd_info_i(k, &i)) break;
            char l[600]; l[0] = 0; num(l, sizeof l, i.id); cat(l, ". ", sizeof l); cat(l, i.nombre, sizeof l); cat(l, "  [", sizeof l); cat(l, EST[i.estado], sizeof l); cat(l, "]  ", sizeof l);
            char e[300]; linea_estado(&i, e, sizeof e); cat(l, e, sizeof l);
            if (i.estado == GD_HECHA) { cat(l, "  ->  ", sizeof l); cat(l, i.ruta, sizeof l); }
            cat(l, "\n", sizeof l); cat(out, l, max);
        }
        return 1;
    }
    return 0;
}
