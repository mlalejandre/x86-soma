/* SOMA_415_MINERO: la ventana de El Minero (ver minero_gui.h).
 *   izquierda: DISCOS DEL EQUIPO (minero_volumenes) y GUARDAR EN (el pendrive y los USB externos)
 *   derecha:   la carpeta abierta: elegir (clic, Ctrl+clic, Mayus+clic, Ctrl+A), abrir (doble clic, Intro), subir (Retroceso)
 *   abajo:     lo copiado y la copia en marcha (progreso, cancelar, resultado e informe)
 * Sobre los discos del equipo no se escribe nada: solo se copia de ellos. En los destinos se puede crear una carpeta. */
#include <stdint.h>
#include "minero_gui.h"
#include "rueda.h"   /* SOMA_1304_RUEDA */
#include "minero.h"
#include "minero_core.h"
#include "unidades.h"
#include "exfat.h"
#include "discos.h"
#include "minero_img.h"                                          /* SOMA_416_MINERO */
#include "minero_rec.h"                                          /* SOMA_417_MINERO */
#include "fb.h"
#include "web_font.h"
#include "gui_font.h"
#include "clipboard.h"
#include "mem.h"
#include "mutex.h"
#include "thread.h"
#include "idt.h"

#define C_WIN   0x000C111B
#define C_SIDE  0x000F1520
#define C_LINE  0x00212B3B
#define C_TXT   0x00E5EAF2
#define C_DIM   0x008592A8
#define C_FAINT 0x00566379
#define C_ACC   0x0038BDF8
#define C_SEL   0x001A3558
#define C_HOV   0x00141D2C
#define C_ROJO  0x00F87171
#define C_VERDE 0x004ADE80
#define C_AMBAR 0x00FBBF24
#define SIDE    260
#define FILA    28
#define PIE     96
#define LISTA_MAX 50000u
#define DEST_MAX  2048

/* ---------------------------------------------------------------- texto */
static uint32_t sl(const char *s) { uint32_t n = 0; while (s && s[n]) n++; return n; }
static void cpy(char *d, const char *s, uint32_t cap) { uint32_t k = 0; while (s && s[k] && k + 1 < cap) { d[k] = s[k]; k++; } if (cap) d[k] = 0; }
static void cat(char *d, const char *s, uint32_t cap) { uint32_t i = sl(d), j = 0; while (s && s[j] && i + 1 < cap) d[i++] = s[j++]; if (cap) d[i < cap ? i : cap - 1] = 0; }
static int igual(const char *a, const char *b) { while (*a && *a == *b) { a++; b++; } return *a == *b; }
static void num(char *d, uint32_t cap, uint64_t v) { char t[24]; int n = 0; do { t[n++] = (char)('0' + v % 10u); v /= 10u; } while (v && n < 22); char r[24]; for (int i = 0; i < n; i++) r[i] = t[n - 1 - i]; r[n] = 0; cat(d, r, cap); }
static void num2(char *d, uint32_t cap, uint32_t v) { char t[3] = { (char)('0' + v / 10u % 10u), (char)('0' + v % 10u), 0 }; cat(d, t, cap); }
static void tam(char *d, uint32_t cap, uint64_t b)
{
    static const char *const u[] = { " B", " KB", " MB", " GB", " TB" };
    int k = 0; uint64_t ent = b, dec = 0;
    while (ent >= 1000u && k < 4) { dec = (ent % 1000u) / 100u; ent /= 1000u; k++; }
    num(d, cap, ent);
    if (k && ent < 100u) { cat(d, ",", cap); num(d, cap, dec); }
    cat(d, u[k], cap);
}
static void fecha(char *d, uint32_t cap, int64_t t)
{
    if (t <= 0) return;
    int64_t dias = t / 86400, s = t % 86400;
    int64_t z = dias + 719468, era = z / 146097, doe = z - era * 146097, yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    int64_t y = yoe + era * 400, doy = doe - (365 * yoe + yoe / 4 - yoe / 100), mp = (5 * doy + 2) / 153;
    int64_t dd = doy - (153 * mp + 2) / 5 + 1, mm = mp < 10 ? mp + 3 : mp - 9; if (mm <= 2) y++;
    num2(d, cap, (uint32_t)dd); cat(d, "/", cap); num2(d, cap, (uint32_t)mm); cat(d, "/", cap); num(d, cap, (uint64_t)y);
    cat(d, "  ", cap); num2(d, cap, (uint32_t)(s / 3600)); cat(d, ":", cap); num2(d, cap, (uint32_t)(s / 60 % 60));
}
static int baja(int c) { return c >= 'A' && c <= 'Z' ? c + 32 : c; }

static int g_wf = -1;
static int has_wf(void) { if (g_wf < 0) g_wf = wf_init() ? 1 : 0; return g_wf; }
static int tw(const char *s, int px, int bold) { int n = (int)sl(s); return has_wf() ? wf_width(s, (uint32_t)n, px, bold ? WF_BOLD : 0) : n * 8; }
static void tx(int32_t x, int32_t top, int32_t h, const char *s, int px, uint32_t col, int bold)
{
    int n = (int)sl(s); if (!n) return;
    if (has_wf()) { int p = wf_ui_px(px); wf_draw(x, top + (h + (p * 72) / 100) / 2, s, (uint32_t)n, px, col, bold ? WF_BOLD : 0, 255); return; }
    font_draw_string((uint32_t)x, (uint32_t)(top + (h - 10) / 2), s, col, 1);
}
/* recorta con "..." para que quepa en w px (sin partir un caracter UTF-8); busca el largo por biseccion */
static void corta(char *o, uint32_t cap, const char *s, int px, int bold, int w)
{
    cpy(o, s, cap);
    if (tw(o, px, bold) <= w) return;
    uint32_t lo = 0, hi = sl(o), mejor = 0;
    if (hi + 4u > cap) hi = cap > 4u ? cap - 4u : 0;
    static char t[1200];                                                    /* solo pinta el hilo de la ventana */
    if (cap > sizeof t) cap = sizeof t;
    while (lo <= hi) {
        uint32_t m = (lo + hi) / 2u, k = m;
        while (k > 0 && ((uint8_t)s[k] & 0xC0u) == 0x80u) k--;
        cpy(t, s, k + 1u); cat(t, "\342\200\246", cap);
        if (tw(t, px, bold) <= w) { mejor = k; lo = m + 1u; } else { if (!m) break; hi = m - 1u; }
    }
    cpy(o, s, mejor + 1u); cat(o, "\342\200\246", cap);
}

/* ---------------------------------------------------------------- zonas de clic */
enum { H_VOL = 1, H_DEST, H_RELEER, H_MIGA, H_ARRIBA, H_COPIAR, H_PEGAR, H_CARPETA, H_OCULTOS, H_CANCELAR, H_IR_DESTINO, H_FILA,
       H_DLG_OK, H_DLG_NO, H_DLG_CAMPO, H_LIMPIA_CLIP, H_BARRA };
enum { H_IMAGEN = 100, H_IMG_DEST, H_IMG_TODO, H_IMG_OK, H_IMG_NO, H_IMG_PARAR, H_IMG_VER };   /* SOMA_416_MINERO */
enum { H_BORRADOS = 200, H_B_VOLVER, H_B_BUENOS, H_B_COPIAR, H_B_FILA, H_B_PARAR, H_B_VER, H_B_BUSCAR };   /* SOMA_417_MINERO */
enum { H_B_FIRMAS = 220 };                                             /* SOMA_418_MINERO */
enum { H_B_FIRMAS_LIBRE = 221 };                                       /* SOMA_425_MINERO */
enum { H_W_PERMITIR = 240, H_W_OK, H_W_NO, H_W_BLOQUEA };             /* SOMA_421_MINERO: escribir en otro disco interno */
enum { H_W_CORTAR = 250 };                                             /* SOMA_423_MINERO */
struct hit { int x, y, w, h, tipo, val; };
#define NHIT 160
static struct hit g_hit[NHIT]; static int g_nhit;
static void zona(int x, int y, int w, int h, int tipo, int val) { if (g_nhit < NHIT) { struct hit *t = &g_hit[g_nhit++]; t->x = x; t->y = y; t->w = w; t->h = h; t->tipo = tipo; t->val = val; } }
static const struct hit *busca_hit(int32_t mx, int32_t my)
{
    for (int i = g_nhit - 1; i >= 0; i--) { const struct hit *t = &g_hit[i]; if (mx >= t->x && mx < t->x + t->w && my >= t->y && my < t->y + t->h) return t; }
    return 0;
}

static void boton(int x, int y, int w, const char *s, int estilo, int tipo, int val)   /* 1 principal, 2 peligro, 0 normal, -1 apagado */
{
    uint32_t bg = estilo == 1 ? 0xFF0E7490u : estilo == 2 ? 0xFF7F1D1Du : estilo < 0 ? 0xFF131A26u : 0xFF1E293Bu;
    fb_fill_rrect_aa(x, y, w, 30, 8, bg);
    if (estilo == 0) fb_stroke_rrect_aa(x, y, w, 30, 8, 0xFF334155u);
    tx(x + (w - tw(s, 12, 1)) / 2, y, 30, s, 12, estilo < 0 ? C_FAINT : 0x00FFFFFF, 1);
    if (estilo >= 0) zona(x, y, w, 30, tipo, val);
}
static int boton_w(const char *s) { return tw(s, 12, 1) + 28; }

/* ---------------------------------------------------------------- una carpeta leida */
struct fila { uint32_t nom; uint16_t nl; uint8_t carpeta, enlace, especial, oculto, sel; uint64_t tam; int64_t mtime; };
struct lista { struct fila *f; uint32_t n, cap; char *pool; uint32_t pn, pcap; int err; uint32_t vistas; };
static void lista_libra(struct lista *l) { if (l->f) kfree(l->f); if (l->pool) kfree(l->pool); l->f = 0; l->pool = 0; l->n = l->cap = l->pn = l->pcap = 0; }
static int lista_pon(struct lista *l, const char *nombre, uint64_t t, int64_t mt, int carpeta, int enlace, int especial, int oculto)
{
    uint32_t nl = sl(nombre);
    if (nl > 1000u) nl = 1000u;
    if (l->n >= LISTA_MAX) { l->vistas++; return 0; }
    if (l->n == l->cap) {
        uint32_t nc = l->cap ? l->cap * 2u : 256u;
        struct fila *f = kmalloc(nc * (uint32_t)sizeof *f);
        if (!f) return -1;
        for (uint32_t i = 0; i < l->n; i++) f[i] = l->f[i];
        if (l->f) kfree(l->f);
        l->f = f; l->cap = nc;
    }
    if (l->pn + nl + 1u > l->pcap) {
        uint32_t nc = l->pcap ? l->pcap * 2u : 16384u;
        while (nc < l->pn + nl + 1u) nc *= 2u;
        char *p = kmalloc(nc);
        if (!p) return -1;
        for (uint32_t i = 0; i < l->pn; i++) p[i] = l->pool[i];
        if (l->pool) kfree(l->pool);
        l->pool = p; l->pcap = nc;
    }
    struct fila *x = &l->f[l->n++];
    x->nom = l->pn; x->nl = (uint16_t)nl;
    for (uint32_t i = 0; i < nl; i++) l->pool[l->pn++] = nombre[i];
    l->pool[l->pn++] = 0;
    x->carpeta = (uint8_t)carpeta; x->enlace = (uint8_t)enlace; x->especial = (uint8_t)especial; x->oculto = (uint8_t)oculto; x->sel = 0;
    x->tam = t; x->mtime = mt;
    l->vistas++;
    return 0;
}
static const char *nombre_de(const struct lista *l, const struct fila *f) { return l->pool + f->nom; }
static int compara(const struct lista *l, const struct fila *a, const struct fila *b)   /* carpetas primero, luego por nombre */
{
    if (a->carpeta != b->carpeta) return a->carpeta ? -1 : 1;
    const char *x = nombre_de(l, a), *y = nombre_de(l, b);
    while (*x && baja((uint8_t)*x) == baja((uint8_t)*y)) { x++; y++; }
    return baja((uint8_t)*x) - baja((uint8_t)*y);
}
static void ordena(struct lista *l)
{
    static const uint32_t saltos[] = { 23711u, 10541u, 4711u, 1750u, 701u, 301u, 132u, 57u, 23u, 10u, 4u, 1u };
    for (uint32_t g = 0; g < sizeof saltos / sizeof saltos[0]; g++) {
        uint32_t h = saltos[g];
        for (uint32_t i = h; i < l->n; i++) {
            if ((i & 1023u) == 0) thread_preempt_point();
            struct fila t = l->f[i]; uint32_t j = i;
            while (j >= h && compara(l, &l->f[j - h], &t) > 0) { l->f[j] = l->f[j - h]; j -= h; }
            l->f[j] = t;
        }
    }
}

/* ---------------------------------------------------------------- el hilo que lee (discos y carpetas) */
enum { L_NADA = 0, L_VOL, L_DEST };
static struct kmutex g_wlk; static int g_wlk_ok;
static volatile int g_trabaja;
static uint32_t g_pide_gen, g_hecho_gen;
static int g_pide_releer, g_pide_lugar; static char g_pide_vol[24], g_pide_ruta[MN_RUTA];
static struct lista g_res; static int g_res_listo, g_res_releido;
static struct exfat_dirent *g_dest_buf;

static int junta_cb(void *u, const struct mn_ent *e)
{
    struct lista *l = u;
    if ((l->n & 255u) == 0) thread_preempt_point();
    return lista_pon(l, e->nombre, e->tam, e->mtime, e->carpeta, e->enlace, e->especial, e->oculto || e->sistema) < 0 ? -1 : 0;
}
static void hilo_lee(void *arg)
{
    (void)arg;
    static char ruta[MN_RUTA]; char vol[24];
    for (;;) {
        kmutex_lock(&g_wlk);
        if (g_pide_gen == g_hecho_gen) { g_trabaja = 0; kmutex_unlock(&g_wlk); break; }
        uint32_t gen = g_pide_gen; int releer = g_pide_releer, lugar = g_pide_lugar;
        g_pide_releer = 0;
        cpy(ruta, g_pide_ruta, sizeof ruta); cpy(vol, g_pide_vol, sizeof vol);
        kmutex_unlock(&g_wlk);
        if (releer) { if (releer > 1) (void)discos_reescanea(); (void)minero_volumenes(); }
        struct lista l = { 0, 0, 0, 0, 0, 0, 0, 0 };
        if (lugar == L_VOL) {
            int v = minero_busca(vol);
            l.err = v < 0 ? MN_E_ARG : minero_lista(v, ruta, junta_cb, &l);
            if (l.err > 0) l.err = 0;
        } else if (lugar == L_DEST) {
            if (!g_dest_buf) g_dest_buf = kmalloc(DEST_MAX * (uint32_t)sizeof *g_dest_buf);
            int tot = 0, n = g_dest_buf ? unid_listar(ruta, g_dest_buf, DEST_MAX, &tot) : MN_E_NOMEM;
            if (n < 0) l.err = n == EXFAT_E_NOENT ? MN_E_NOENT : MN_E_IO;
            for (int i = 0; i < n; i++) {
                const struct exfat_dirent *e = &g_dest_buf[i];
                if (lista_pon(&l, e->name, e->size, mn_dos_unix(e->mtime), e->is_dir, 0, 0, (e->attr & 6u) != 0) < 0) { l.err = MN_E_NOMEM; break; }
            }
            if (tot > n) l.vistas = (uint32_t)tot;
        }
        ordena(&l);
        kmutex_lock(&g_wlk);
        if (gen == g_pide_gen) { lista_libra(&g_res); g_res = l; g_res_listo = 1; if (releer) g_res_releido = 1; g_hecho_gen = gen; }
        else lista_libra(&l);                                               /* ya se pidio otra cosa */
        kmutex_unlock(&g_wlk);
    }
    thread_exit();
}
static void pide(int releer, int lugar, const char *vol, const char *ruta)
{
    if (!g_wlk_ok) { kmutex_init(&g_wlk, "minero_gui"); g_wlk_ok = 1; }
    kmutex_lock(&g_wlk);
    g_pide_gen++;
    if (releer > g_pide_releer) g_pide_releer = releer;
    g_pide_lugar = lugar; cpy(g_pide_vol, vol ? vol : "", sizeof g_pide_vol); cpy(g_pide_ruta, ruta ? ruta : "/", sizeof g_pide_ruta);
    int lanza = !g_trabaja;
    if (lanza) g_trabaja = 1;
    kmutex_unlock(&g_wlk);
    if (lanza && !thread_create("minero_lee", hilo_lee, 0)) { kmutex_lock(&g_wlk); g_trabaja = 0; kmutex_unlock(&g_wlk); }
}

/* ---------------------------------------------------------------- estado de la ventana */
static int g_ini;
static uint32_t g_ver = 1;
static int g_lugar = L_NADA; static char g_vol[24]; static char g_ruta[MN_RUTA];    /* L_DEST: g_ruta es la ruta entera del VFS */
static char g_dest_raiz[48];                                                       /* L_DEST: la unidad ("/usb/RESCATE") */
static struct lista g_l;
static uint32_t *g_vis; static uint32_t g_nvis, g_vis_cap;
static int g_cur = -1, g_ancla = -1, g_scroll, g_hover = -1, g_ocultos;
static int g_foco_lado = 1, g_lado_i;                                                  /* Tab: el teclado en la columna de la izquierda */
static int g_cargando, g_buscando = 1;
static char g_msg[240]; static int g_msg_tipo;                                     /* 0 informa, 1 bien, 2 mal */
static uint64_t g_clic_t; static int g_clic_i = -1;
static int g_lx, g_ly, g_lw, g_lh;                                                 /* la lista (para la rueda y las teclas) */
/* lo copiado */
static int g_clip_n; static char g_clip_vol[24]; static char *g_clip; static uint64_t g_clip_bytes; static uint32_t g_clip_carpetas;
static char g_clip_desde[MN_RUTA];
/* la ultima copia vista (para volver a leer el destino al terminar) */
static int g_estado_visto; static uint64_t g_prog_t;
/* dialogo: nueva carpeta */
static int g_dlg; static char g_dlg_txt[120];
static int g_dlg_x, g_dlg_y, g_dlg_w, g_dlg_h;

static void recoge(void);
static void aviso(const char *m, int tipo) { cpy(g_msg, m, sizeof g_msg); g_msg_tipo = tipo; g_ver++; }

static void rehaz_vista(void)
{
    if (g_vis_cap < g_l.n + 1u) {
        if (g_vis) kfree(g_vis);
        g_vis_cap = g_l.n + 64u; g_vis = kmalloc(g_vis_cap * 4u);
        if (!g_vis) { g_vis_cap = 0; g_nvis = 0; return; }
    }
    g_nvis = 0;
    for (uint32_t i = 0; i < g_l.n; i++) if (g_ocultos || !g_l.f[i].oculto) g_vis[g_nvis++] = i;
    if (g_cur >= (int)g_nvis) g_cur = (int)g_nvis - 1;
}
static struct fila *vis(int i) { return i >= 0 && (uint32_t)i < g_nvis ? &g_l.f[g_vis[i]] : 0; }

static void abre_lugar(int lugar, const char *vol, const char *ruta)
{
    g_lugar = lugar; cpy(g_vol, vol ? vol : "", sizeof g_vol); cpy(g_ruta, ruta, sizeof g_ruta);
    g_cur = -1; g_ancla = -1; g_scroll = 0; g_hover = -1; g_cargando = 1;
    pide(0, lugar, g_vol, g_ruta);
    g_ver++;
}
static void releer(int fuerte) { g_buscando = 1; g_cargando = g_lugar != L_NADA; pide(fuerte ? 2 : 1, g_lugar, g_vol, g_lugar ? g_ruta : "/"); g_ver++; }

void minero_gui_init(void)
{
    if (g_ini) return;
    g_ini = 1;
    releer(0);
}
uint32_t minero_gui_version(void) { return g_ver * 31u + minero_version(); }

/* ruta de un elemento de la carpeta abierta */
static void ruta_de(char *o, uint32_t cap, const struct fila *f)
{
    cpy(o, g_ruta, cap);
    uint32_t n = sl(o);
    if (!n || o[n - 1] != '/') cat(o, "/", cap);
    cat(o, nombre_de(&g_l, f), cap);
}
static void sube(void)
{
    uint32_t n = sl(g_ruta);
    if (g_lugar == L_DEST && igual(g_ruta, g_dest_raiz)) return;
    if (n <= 1) return;
    while (n > 1 && g_ruta[n - 1] == '/') n--;
    while (n > 1 && g_ruta[n - 1] != '/') n--;
    if (n > 1) n--;
    char t[MN_RUTA]; cpy(t, g_ruta, n + 1u);
    if (!t[0]) cpy(t, "/", sizeof t);
    abre_lugar(g_lugar, g_vol, t);
}
static void entra(const struct fila *f)
{
    if (!f || !f->carpeta) return;
    char t[MN_RUTA]; ruta_de(t, sizeof t, f);
    abre_lugar(g_lugar, g_vol, t);
}

/* ---------------------------------------------------------------- copiar y pegar */
static int n_elegidos(uint64_t *bytes, uint32_t *carpetas)
{
    int n = 0; uint64_t b = 0; uint32_t c = 0;
    for (uint32_t i = 0; i < g_nvis; i++) { const struct fila *f = &g_l.f[g_vis[i]]; if (f->sel) { n++; if (f->carpeta) c++; else b += f->tam; } }
    if (bytes) *bytes = b;
    if (carpetas) *carpetas = c;
    return n;
}
static int g_borr, g_bclip;                                            /* SOMA_417_MINERO: la vista de borrados; lo copiado de ella */
static void pegar_borrados(void);
static void borr_copiar(void);
static int g_clip_cortar;                                              /* SOMA_423_MINERO: lo copiado es para cortar */
static int aqui_escribe(void); static void pegar_interno(void);   /* SOMA_421_MINERO */
static void copiar(void)
{
    g_bclip = 0;                                                       /* SOMA_417_MINERO: lo ultimo copiado manda */
    g_clip_cortar = 0;                                                 /* SOMA_423_MINERO */
    if (g_lugar != L_VOL) { aviso("Copiar es para los discos del equipo: elige uno a la izquierda.", 0); return; }
    if (!n_elegidos(0, 0) && vis(g_cur)) vis(g_cur)->sel = 1;
    uint64_t b; uint32_t c; int n = n_elegidos(&b, &c);
    if (!n) { aviso("Elige primero lo que quieres copiar (clic; Ctrl+clic para varios).", 0); return; }
    if (n > MINERO_ITEMS_MAX) { aviso("Como mucho 64 cosas a la vez: copia la carpeta que las contiene.", 2); return; }
    if (!g_clip) g_clip = kmalloc(MINERO_ITEMS_MAX * MN_RUTA);
    if (!g_clip) { aviso("Sin memoria.", 2); return; }
    g_clip_n = 0;
    for (uint32_t i = 0; i < g_nvis; i++) { const struct fila *f = &g_l.f[g_vis[i]]; if (f->sel) ruta_de(g_clip + (uint32_t)(g_clip_n++) * MN_RUTA, MN_RUTA, f); }
    cpy(g_clip_vol, g_vol, sizeof g_clip_vol); g_clip_bytes = b; g_clip_carpetas = c;
    cpy(g_clip_desde, g_vol, sizeof g_clip_desde); cat(g_clip_desde, ":", sizeof g_clip_desde); cat(g_clip_desde, g_ruta, sizeof g_clip_desde);
    char m[200]; m[0] = 0; num(m, sizeof m, (uint64_t)n); cat(m, n == 1 ? " elemento copiado." : " elementos copiados.", sizeof m);
    cat(m, " Abre el pendrive o un USB a la izquierda y pulsa Pegar aqu\303\255.", sizeof m);
    aviso(m, 1);
}
static void pegar(void)
{
    if (aqui_escribe()) { pegar_interno(); return; }                   /* SOMA_421_MINERO */
    if (g_bclip) { pegar_borrados(); return; }                         /* SOMA_417_MINERO */
    if (!g_clip_n) { aviso("No hay nada copiado: elige archivos en un disco del equipo y pulsa Copiar.", 0); return; }
    if (g_lugar != L_DEST) { aviso("Abre antes d\303\263nde guardarlo: el pendrive o un USB, a la izquierda (GUARDAR EN).", 0); return; }
    int v = minero_busca(g_clip_vol);
    if (v < 0) { aviso("Ese disco ya no est\303\241 (\302\277se ha vuelto a leer?): copia otra vez.", 2); g_clip_n = 0; return; }
    const char *rutas[MINERO_ITEMS_MAX];
    for (int i = 0; i < g_clip_n; i++) rutas[i] = g_clip + (uint32_t)i * MN_RUTA;
    char err[200];
    if (g_clip_cortar) {                                               /* SOMA_423_MINERO */
        char e2[300], m2[340];
        if (minero_corta_varias(v, rutas, g_clip_n, g_ruta, e2, sizeof e2)) { cpy(m2, "No se puede cortar: ", sizeof m2); cat(m2, e2, sizeof m2); aviso(m2, 2); return; }
        g_clip_n = 0; g_clip_cortar = 0; g_estado_visto = MINERO_CONTANDO; aviso("", 0); return;
    }
    if (minero_copia_varias(v, rutas, g_clip_n, g_ruta, err, sizeof err)) { char m[240]; cpy(m, "No se puede copiar: ", sizeof m); cat(m, err, sizeof m); aviso(m, 2); return; }
    g_clip_n = 0; g_estado_visto = MINERO_CONTANDO;
    aviso("", 0);
}
static const struct minero_vol *vol_abierto(void);                    /* SOMA_429_MINERO */
/* SOMA_423_MINERO: cortar = copiar, comprobar y solo entonces quitar de aqui (el disco tiene que estar desbloqueado) */
static void cortar(void)
{
    { const struct minero_vol *vv = vol_abierto(); if (vv && vv->tipo == MN_NTFS) { aviso("Cortar de un disco NTFS todav\303\255a no se puede (no se borra nada de Windows): copia.", 0); return; } }   /* SOMA_429_MINERO */
    for (uint32_t i = 0; i < g_nvis; i++) { const struct fila *f = &g_l.f[g_vis[i]]; char r[MN_RUTA]; if (!f->sel) continue; ruta_de(r, sizeof r, f); if (igual(r, "/")) { aviso("No se corta un volumen entero.", 2); return; } }
    copiar();
    if (!g_clip_n) return;
    g_clip_cortar = 1;
    char m[240]; m[0] = 0; num(m, sizeof m, (uint64_t)g_clip_n); cat(m, g_clip_n == 1 ? " elemento para cortar." : " elementos para cortar.", sizeof m);
    cat(m, " Abre el destino y pulsa Pegar aqu\303\255: se quita de aqu\303\255 solo si todo se copia bien.", sizeof m);
    aviso(m, 1);
}
int minero_gui_clip_op(int op)
{
    minero_gui_init();
    if (g_dlg) return 0;
    if (g_borr && g_lugar == L_VOL && op == CLIP_OP_COPY) { borr_copiar(); return 1; }   /* SOMA_417_MINERO */
    if (op == CLIP_OP_COPY) copiar();
    else if (op == CLIP_OP_PASTE) pegar();
    else if (op == CLIP_OP_CUT && aqui_escribe()) cortar();            /* SOMA_423_MINERO */
    else if (op == CLIP_OP_CUT && g_lugar == L_VOL && vol_abierto() && vol_abierto()->tipo == MN_NTFS) aviso("Cortar de un disco NTFS todav\303\255a no se puede (no se borra nada de Windows): copia.", 0);   /* SOMA_429_MINERO */
    else if (op == CLIP_OP_CUT && g_lugar == L_VOL) aviso("Para cortar, este disco tiene que estar desbloqueado (Permitir escribir, solo ext4). Si no, copia.", 0);
    else aviso("Cortar no est\303\241: los discos del equipo no se tocan. Copia, y borra despu\303\251s si hace falta.", 0);
    return 1;
}

/* ---------------------------------------------------------------- pintar */
static uint32_t color_tipo(int t)
{
    switch (t) {
    case MN_NTFS: return 0x00A78BFA; case MN_EXT: return 0x00F59E0B; case MN_FAT: return 0x0034D399; case MN_EXFAT: return 0x0038BDF8;
    case MN_BITLOCKER: case MN_LUKS: return C_ROJO; default: return 0x0064748B;
    }
}
static void icono_disco(int x, int y, uint32_t col)
{
    fb_fill_rrect_aa(x, y + 3, 24, 18, 5, 0xFF000000u | col);
    fb_fill_rect((uint32_t)(x + 4), (uint32_t)(y + 15), 16, 2, 0x000C111B);
    fb_fill_circle(x + 18, y + 9, 2, 0x000C111B);
}
static void icono_usb(int x, int y, uint32_t col)
{
    fb_fill_rrect_aa(x + 5, y + 7, 18, 14, 4, 0xFF000000u | col);
    fb_fill_rect((uint32_t)(x + 9), (uint32_t)(y + 2), 10, 6, col);
    fb_fill_rect((uint32_t)(x + 11), (uint32_t)(y + 4), 2, 2, 0x000C111B); fb_fill_rect((uint32_t)(x + 15), (uint32_t)(y + 4), 2, 2, 0x000C111B);
}
static void icono_fila(int x, int y, const struct fila *f)
{
    if (f->carpeta) {
        fb_fill_rrect_aa(x, y + 6, 9, 5, 2, 0xFFE0A93Bu);
        fb_fill_rrect_aa(x, y + 8, 18, 13, 3, 0xFFF5C451u);
    } else {
        uint32_t c = f->enlace || f->especial ? 0xFF64748Bu : 0xFF94A3B8u;
        fb_fill_rrect_aa(x + 2, y + 4, 14, 18, 2, c);
        fb_fill_rect((uint32_t)(x + 5), (uint32_t)(y + 10), 8, 1, 0x000C111B); fb_fill_rect((uint32_t)(x + 5), (uint32_t)(y + 14), 8, 1, 0x000C111B);
    }
}
static const char *dest_nombre(const char *r, char *o, uint32_t cap)
{
    if (igual(r, "/usuario")) { cpy(o, "Pendrive de SOMA", cap); return o; }
    if (r[0] == '/' && r[1] == 'u' && r[2] == 's' && r[3] == 'b' && r[4] == '/') { cpy(o, "USB ", cap); cat(o, r + 5, cap); return o; }
    cpy(o, r, cap); return o;
}

static int n_vols(void) { int n = 0; if (!g_buscando) while (minero_vol(n)) n++; return n; }
static void pinta_lado(int x, int y, int h)
{
    fb_fill_rect((uint32_t)x, (uint32_t)y, SIDE, (uint32_t)h, C_SIDE);
    fb_fill_rect((uint32_t)(x + SIDE - 1), (uint32_t)y, 1, (uint32_t)h, C_LINE);
    tx(x + 20, y + 12, 30, "El Minero", 18, C_TXT, 1);
    tx(x + 20, y + 40, 18, "rescatar archivos de los discos", 11, C_DIM, 0);
    int cy = y + 72;
    tx(x + 20, cy, 18, "DISCOS DEL EQUIPO", 10, C_FAINT, 1); cy += 22;
    int lim = y + h - 60;
    if (g_buscando) { tx(x + 20, cy, 24, "Buscando discos...", 12, C_DIM, 0); cy += 30; }
    else {
        int n = 0;
        for (int i = 0; minero_vol(i) && cy + 48 < lim - 90; i++, n++) {
            const struct minero_vol *v = minero_vol(i);
            int on = g_lugar == L_VOL && igual(g_vol, v->id);
            if (on) { fb_fill_rrect_aa(x + 10, cy, SIDE - 20, 46, 9, 0xFF1A3558u); fb_fill_rect((uint32_t)(x + 10), (uint32_t)(cy + 11), 3, 24, C_ACC); }
            if (v->driver[0] == 'u' && v->driver[1] == 's' && v->driver[2] == 'b') icono_usb(x + 20, cy + 8, color_tipo(v->tipo));
            else icono_disco(x + 20, cy + 10, color_tipo(v->tipo));
            char t[96]; t[0] = 0; cat(t, v->id, sizeof t); cat(t, "  ", sizeof t); cat(t, v->tipo ? mn_tipo_nombre(v->tipo) : "?", sizeof t);
            tx(x + 54, cy + 3, 22, t, 13, C_TXT, 1);
            char l2[120], s2[120]; l2[0] = 0;
            if (v->etiqueta[0]) { cat(l2, v->etiqueta, sizeof l2); cat(l2, " \302\267 ", sizeof l2); }
            tam(l2, sizeof l2, v->total);
            corta(s2, sizeof s2, l2, 11, 0, SIDE - 54 - 34);
            tx(x + 54, cy + 23, 20, s2, 11, C_DIM, 0);
            if (v->aviso[0]) { fb_fill_circle(x + SIDE - 28, cy + 23, 8, v->tipo == MN_BITLOCKER || v->tipo == MN_LUKS ? C_ROJO : C_AMBAR); tx(x + SIDE - 30, cy + 15, 16, "!", 11, 0x000B1220, 1); }
            if (g_foco_lado && g_lado_i == i) fb_stroke_rrect_aa(x + 10, cy, SIDE - 20, 46, 9, 0xFF000000u | C_ACC);
            zona(x + 10, cy, SIDE - 20, 46, H_VOL, i);
            cy += 50;
        }
        if (!n) { tx(x + 20, cy, 22, "No hay discos que explorar.", 12, C_DIM, 0); cy += 22; tx(x + 20, cy, 20, "(el de SOMA no se muestra)", 11, C_FAINT, 0); cy += 30; }
    }
    cy += 10;
    tx(x + 20, cy, 18, "GUARDAR EN", 10, C_FAINT, 1); cy += 22;
    char rutas[6][48]; uint64_t libre[6];
    int nd = minero_destinos(rutas, libre, 6);
    for (int i = 0; i < nd && cy + 44 < lim; i++) {
        int on = g_lugar == L_DEST && igual(g_dest_raiz, rutas[i]);
        if (on) { fb_fill_rrect_aa(x + 10, cy, SIDE - 20, 42, 9, 0xFF1A3558u); fb_fill_rect((uint32_t)(x + 10), (uint32_t)(cy + 9), 3, 24, C_ACC); }
        icono_usb(x + 20, cy + 8, C_VERDE);
        char t[64]; tx(x + 54, cy + 2, 22, dest_nombre(rutas[i], t, sizeof t), 13, C_TXT, 1);
        char l2[48]; l2[0] = 0; tam(l2, sizeof l2, libre[i]); cat(l2, " libres", sizeof l2);
        tx(x + 54, cy + 21, 18, l2, 11, C_DIM, 0);
        if (g_foco_lado && g_lado_i == n_vols() + i) fb_stroke_rrect_aa(x + 10, cy, SIDE - 20, 42, 9, 0xFF000000u | C_ACC);
        zona(x + 10, cy, SIDE - 20, 42, H_DEST, i);
        cy += 46;
    }
    if (!nd) { tx(x + 20, cy, 20, "Enchufa un USB (exFAT) o arranca", 11, C_DIM, 0); tx(x + 20, cy + 18, 20, "SOMA desde su pendrive.", 11, C_DIM, 0); }
    boton(x + 20, y + h - 46, SIDE - 40, "Volver a leer los discos", 0, H_RELEER, 0);
}

static const struct minero_vol *vol_abierto(void) { int i = minero_busca(g_vol); return i >= 0 ? minero_vol(i) : 0; }
/* SOMA_421_MINERO: otro disco interno (desbloqueado) como destino: "nvme0p2:/carpeta" */
static int g_w_vol = -1;                                                /* el que se pregunta en el dialogo */
static int aqui_escribe(void) { return g_lugar == L_VOL && minero_desbloqueado(minero_busca(g_vol)); }
static void destino_aqui(char *o, uint32_t cap) { cpy(o, g_vol, cap); cat(o, ":", cap); cat(o, g_ruta[0] ? g_ruta : "/", cap); }
static int ver_interno(const char *destino)                             /* 1 si era de un disco interno (y se abre) */
{
    char id[24]; uint32_t k = 0;
    while (destino[k] && destino[k] != ':' && destino[k] != '/' && k + 1 < sizeof id) { id[k] = destino[k]; k++; }
    id[k] = 0;
    if (destino[k] != ':' || minero_busca(id) < 0) return 0;
    g_borr = 0; g_msg[0] = 0;
    abre_lugar(L_VOL, id, destino[k + 1] ? destino + k + 1 : "/");
    return 1;
}
static void permitir_pregunta(void)
{
    int v = minero_busca(g_vol); char m[300];
    if (v < 0) return;
    if (minero_escribible(v, m + 40, sizeof m - 40)) {
        char a[340]; cpy(a, "No se puede escribir en ", sizeof a); cat(a, g_vol, sizeof a); cat(a, ": ", sizeof a); cat(a, m + 40, sizeof a);
        aviso(a, 2); return;
    }
    g_w_vol = v; g_dlg = 3;
}
static void permitir(void)
{
    char err[240];
    g_dlg = 0;
    if (g_w_vol < 0) return;
    if (minero_desbloquea(g_w_vol, 1, err, sizeof err)) { char a[300]; cpy(a, "No se puede escribir aqu\303\255: ", sizeof a); cat(a, err, sizeof a); aviso(a, 2); return; }
    { const struct minero_vol *vv = minero_vol(g_w_vol); if (vv && vv->tipo == MN_NTFS) { aviso("Desbloqueado (NTFS): pega aqu\303\255 lo que copies. Luego, en Windows, p\303\241sale chkdsk /scan.", 1); return; } }   /* SOMA_429_MINERO */
    aviso(g_clip_n || g_bclip ? "Desbloqueado: ya puedes pegar aqu\303\255 (Ctrl+V)." : "Desbloqueado: copia algo de otro disco y p\303\251galo aqu\303\255.", 1);
}
static void dlg_escribir(int wx, int wy, int ww, int wh)
{
    const struct minero_vol *v = minero_vol(g_w_vol);
    if (!v) { g_dlg = 0; return; }
    fb_fill_rect_alpha(wx, wy, ww, wh, 0xA0000000u);
    int dw = ww - 120 < 600 ? ww - 120 : 600, dh = 240, dx = wx + (ww - dw) / 2, dy = wy + (wh - dh) / 2;
    fb_fill_rrect_aa(dx, dy, dw, dh, 14, 0xFF111827u); fb_stroke_rrect_aa(dx, dy, dw, dh, 14, 0xFF000000u | C_AMBAR);
    zona(dx, dy, dw, dh, H_DLG_CAMPO, 0);
    int x = dx + 24, y = dy + 18;
    char t[240]; cpy(t, "\302\277Permitir escribir en ", sizeof t); cat(t, v->id, sizeof t); cat(t, "?", sizeof t);
    tx(x, y, 28, t, 16, C_TXT, 1); y += 34;
    t[0] = 0; cat(t, mn_tipo_nombre(v->tipo), sizeof t);
    if (v->etiqueta[0]) { cat(t, " \"", sizeof t); cat(t, v->etiqueta, sizeof t); cat(t, "\"", sizeof t); }
    cat(t, "  \302\267  ", sizeof t); tam(t, sizeof t, v->total);
    if (v->libre) { cat(t, " (", sizeof t); tam(t, sizeof t, v->libre); cat(t, " libres)", sizeof t); }
    cat(t, "  \302\267  ", sizeof t); cat(t, v->disco, sizeof t);
    tx(x, y, 22, t, 12, C_DIM, 0); y += 30;
    tx(x, y, 22, "El Minero solo crear\303\241 carpetas y archivos nuevos: no cambia ni borra nada", 12, C_TXT, 0); y += 22;
    tx(x, y, 22, "de lo que ya hay y deja libre lo reservado para el sistema de ese disco.", 12, C_TXT, 0); y += 22;
    tx(x, y, 22, "Sigue as\303\255 hasta que pulses Bloquear o reinicies SOMA.", 12, C_DIM, 0);
    if (v->tipo == MN_NTFS) tx(x, y + 22, 22, "Es un NTFS (Windows): luego, en Windows, p\303\241sale chkdsk /scan (solo mira).", 12, C_AMBAR, 0);   /* SOMA_429_MINERO */
    int by = dy + dh - 50;
    boton(dx + dw - 24 - 110, by, 110, "Cancelar", 0, H_W_NO, 0);
    boton(dx + dw - 24 - 110 - 10 - 130, by, 130, "Permitir", 1, H_W_OK, 0);
}

static void pinta_migas(int x, int y, int w)
{
    char raiz[64];
    if (g_lugar == L_VOL) cpy(raiz, g_vol, sizeof raiz); else dest_nombre(g_dest_raiz, raiz, sizeof raiz);
    const char *r = g_lugar == L_DEST ? g_ruta + sl(g_dest_raiz) : g_ruta;
    /* trozos: raiz, luego cada carpeta; si no caben se quitan los primeros */
    const char *seg[64]; uint32_t segl[64]; int ns = 0;
    for (const char *p = r; *p && ns < 64;) { while (*p == '/') p++; if (!*p) break; const char *q = p; while (*q && *q != '/') q++; seg[ns] = p; segl[ns] = (uint32_t)(q - p); ns++; p = q; }
    int desde = 0, total;
    for (;;) {
        total = tw(raiz, 15, 1) + 20;
        for (int i = desde; i < ns; i++) { char t[200]; uint32_t k = segl[i] < 199u ? segl[i] : 199u; for (uint32_t j = 0; j < k; j++) t[j] = seg[i][j]; t[k] = 0; total += tw(t, 14, 0) + 24; }
        if (total <= w || desde >= ns - 1) break;
        desde++;
    }
    int cx = x;
    tx(cx, y, 30, raiz, 15, C_TXT, 1); zona(cx - 4, y, tw(raiz, 15, 1) + 8, 30, H_MIGA, -1); cx += tw(raiz, 15, 1) + 8;
    if (desde) { tx(cx, y, 30, " \342\200\272 \342\200\246", 14, C_FAINT, 0); cx += tw(" \342\200\272 \342\200\246", 14, 0); }
    for (int i = desde; i < ns; i++) {
        char t[200]; uint32_t k = segl[i] < 199u ? segl[i] : 199u; for (uint32_t j = 0; j < k; j++) t[j] = seg[i][j]; t[k] = 0;
        tx(cx, y, 30, " \342\200\272 ", 14, C_FAINT, 0); cx += tw(" \342\200\272 ", 14, 0);
        int fin = i == ns - 1; char c2[200]; corta(c2, sizeof c2, t, 14, fin, x + w - cx);
        tx(cx, y, 30, c2, 14, fin ? C_TXT : C_DIM, fin); zona(cx - 2, y, tw(c2, 14, fin) + 4, 30, H_MIGA, i);
        cx += tw(c2, 14, fin);
    }
}

static void pinta_lista(int x, int y, int w, int h)
{
    g_lx = x; g_ly = y; g_lw = w; g_lh = h;
    int cab = 26;
    tx(x + 34, y, cab, "Nombre", 11, C_FAINT, 1);
    int cw_tam = 96, cw_fecha = 150, xf = x + w - cw_fecha - 14, xt = xf - cw_tam - 10;
    tx(xt + cw_tam - tw("Tama\303\261o", 11, 1), y, cab, "Tama\303\261o", 11, C_FAINT, 1);
    tx(xf, y, cab, "Modificado", 11, C_FAINT, 1);
    fb_fill_rect((uint32_t)x, (uint32_t)(y + cab), (uint32_t)w, 1, C_LINE);
    int ly = y + cab + 2, lh = h - cab - 2, vis_n = lh / FILA;
    if (vis_n < 1) vis_n = 1;
    if (g_cargando) { tx(x + 12, ly + 8, 26, "Leyendo la carpeta...", 13, C_DIM, 0); return; }
    if (g_l.err < 0 && !g_l.n) {
        const struct minero_vol *v = g_lugar == L_VOL ? vol_abierto() : 0;
        tx(x + 12, ly + 8, 26, v && v->aviso[0] ? v->aviso : mn_error(g_l.err), 13, C_ROJO, 0);
        if (g_l.err == MN_E_CERRADO) tx(x + 12, ly + 36, 24, "SOMA no lee discos cifrados. Desde Windows o Linux, con la clave, s\303\255 se puede.", 12, C_DIM, 0);
        return;
    }
    if (!g_nvis) { tx(x + 12, ly + 8, 26, g_l.n ? "Solo hay archivos ocultos (pulsa Ocultos para verlos)." : "Carpeta vac\303\255a.", 13, C_DIM, 0); return; }
    int maxs = (int)g_nvis - vis_n; if (maxs < 0) maxs = 0;
    if (g_scroll > maxs) g_scroll = maxs;
    if (g_scroll < 0) g_scroll = 0;
    fb_set_clip(x, ly, w, lh);
    for (int k = 0; k < vis_n + 1 && g_scroll + k < (int)g_nvis; k++) {
        int i = g_scroll + k, ry = ly + k * FILA;
        const struct fila *f = vis(i);
        if (f->sel) fb_fill_rrect_aa(x, ry + 1, w - 10, FILA - 2, 6, 0xFF1A3558u);
        else if (i == g_hover) fb_fill_rrect_aa(x, ry + 1, w - 10, FILA - 2, 6, 0xFF141D2Cu);
        if (i == g_cur) fb_stroke_rrect_aa(x, ry + 1, w - 10, FILA - 2, 6, 0xFF2D4A72u);
        icono_fila(x + 8, ry + 1, f);
        char t[1100];
        corta(t, sizeof t, nombre_de(&g_l, f), 13, 0, xt - x - 44);
        tx(x + 34, ry, FILA, t, 13, f->oculto ? C_DIM : C_TXT, 0);
        t[0] = 0;
        if (f->enlace) cpy(t, "enlace", sizeof t);
        else if (f->especial) cpy(t, "especial", sizeof t);
        else if (!f->carpeta) tam(t, sizeof t, f->tam);
        tx(xt + cw_tam - tw(t, 12, 0), ry, FILA, t, 12, C_DIM, 0);
        t[0] = 0; fecha(t, sizeof t, f->mtime);
        tx(xf, ry, FILA, t, 12, C_DIM, 0);
        zona(x, ry, w - 10, FILA, H_FILA, i);
    }
    fb_reset_clip();
    if ((int)g_nvis > vis_n) {                                              /* barra */
        int bh = lh * vis_n / (int)g_nvis; if (bh < 24) bh = 24;
        int by = ly + (lh - bh) * g_scroll / (maxs ? maxs : 1);
        fb_fill_rrect_aa(x + w - 6, ly, 4, lh, 2, 0xFF1E293Bu);
        fb_fill_rrect_aa(x + w - 6, by, 4, bh, 2, 0xFF475569u);
        zona(x + w - 10, ly, 10, lh, H_BARRA, 0);
    }
}

/* ---------------------------------------------------------------- SOMA_416_MINERO: imagen del disco */
static int g_img_dest, g_img_todo, g_img_estado_visto, g_img_x, g_img_y, g_img_w, g_img_h;
static const char *const IMG_FASE[] = { "", "1 de 3: copiando del disco", "2 de 3: rescatando sectores malos", "3 de 3: comprobando la imagen", "" };
/* el pie cuando lo ultimo es una imagen: 1 si lo ha pintado */
static int pie_imagen(int x, int y, int w)
{
    struct minero_img_estado e; minero_imagen_estado(&e);
    if (e.estado == MINERO_LIBRE) return 0;
    int cy = y + 12;
    char l[400]; l[0] = 0;
    if (e.estado == MINERO_CONTANDO || e.estado == MINERO_COPIANDO) {
        cpy(l, "Imagen de ", sizeof l); cat(l, e.origen, sizeof l);
        int bw = boton_w("Parar");
        char l2[400]; corta(l2, sizeof l2, l, 12, 1, w - bw - 16);
        tx(x, cy, 22, l2, 12, C_TXT, 1);
        boton(x + w - bw, cy - 2, bw, "Parar", 2, H_IMG_PARAR, 0);
        uint64_t tot = e.fase_total ? e.fase_total : 1;
        int pw = w - bw - 16, pct = (int)(e.hecho * 1000u / tot);
        fb_fill_rrect_aa(x, cy + 30, pw, 10, 5, 0xFF1E293Bu);
        fb_fill_rrect_aa(x, cy + 30, pw * pct / 1000 < 10 ? 10 : pw * pct / 1000, 10, 5, 0xFF000000u | C_ACC);
        l[0] = 0; cat(l, "Fase ", sizeof l); cat(l, IMG_FASE[e.fase >= 1 && e.fase <= 3 ? e.fase : 0], sizeof l); cat(l, "  \302\267  ", sizeof l);
        tam(l, sizeof l, e.hecho * 512u); cat(l, " de ", sizeof l); tam(l, sizeof l, e.fase_total * 512u);
        if (e.fase_ms > 1500u) { cat(l, "  \302\267  ", sizeof l); tam(l, sizeof l, e.fase_hecho * 512u * 1000u / e.fase_ms); cat(l, "/s", sizeof l); }
        if (e.pendientes || e.ilegibles) { cat(l, "  \302\267  sectores malos: ", sizeof l); num(l, sizeof l, e.pendientes + e.ilegibles); }
        tx(x, cy + 46, 20, l, 11, C_DIM, 0);
        return 1;
    }
    if (g_msg[0]) return 0;
    int bien = e.estado == MINERO_HECHO && e.sha_igual == 1, avisos = e.estado == MINERO_HECHO && !bien;
    if (e.estado == MINERO_HECHO) {
        cpy(l, bien ? "Imagen terminada y comprobada" : e.sha_igual == 0 ? "Imagen terminada, pero NO coincide con lo le\303\255do: el destino falla" : "Imagen terminada", sizeof l);
        if (e.ilegibles) { cat(l, "  \302\267  sectores ilegibles (a ceros): ", sizeof l); num(l, sizeof l, e.ilegibles); }
    } else { cpy(l, "Imagen parada: ", sizeof l); cat(l, mi_error(e.resultado), sizeof l); }
    tx(x, cy, 22, l, 12, bien ? C_VERDE : avisos && e.sha_igual != 0 ? C_AMBAR : C_ROJO, 1);
    l[0] = 0;
    if (e.estado == MINERO_HECHO) { cat(l, "SHA-256 ", sizeof l); cat(l, e.sha, sizeof l); cat(l, "  \302\267  ", sizeof l); }
    cat(l, e.img, sizeof l);
    int bw = boton_w("Ver el destino");
    char l2[400]; corta(l2, sizeof l2, l, 11, 0, w - bw - 16);
    tx(x, cy + 24, 20, l2, 11, C_DIM, 0);
    boton(x + w - bw, cy + 12, bw, "Ver el destino", 0, H_IMG_VER, 0);
    return 1;
}
static void dlg_imagen(int wx, int wy, int ww, int wh)
{
    const struct minero_vol *v = vol_abierto();
    if (!v) { g_dlg = 0; return; }
    fb_fill_rect_alpha(wx, wy, ww, wh, 0xA0000000u);
    char rutas[6][48]; uint64_t libre[6]; int nd = minero_destinos(rutas, libre, 6);
    g_img_w = ww - 120 < 560 ? ww - 120 : 560; g_img_h = 225 + nd * 40 + (v->part ? 40 : 0);
    g_img_x = wx + (ww - g_img_w) / 2; g_img_y = wy + (wh - g_img_h) / 2;
    fb_fill_rrect_aa(g_img_x, g_img_y, g_img_w, g_img_h, 14, 0xFF111827u); fb_stroke_rrect_aa(g_img_x, g_img_y, g_img_w, g_img_h, 14, 0xFF334155u);
    zona(g_img_x, g_img_y, g_img_w, g_img_h, H_DLG_CAMPO, 0);
    int x = g_img_x + 24, y = g_img_y + 18, w = g_img_w - 48;
    char t[200]; t[0] = 0;
    uint64_t sec = g_img_todo ? 0 : v->n;
    if (g_img_todo) { const struct disco_info *di = 0; for (int i = 0; discos_info(i); i++) if (igual(discos_info(i)->nombre, v->disco)) di = discos_info(i); if (di) sec = di->sectores; }
    cpy(t, "Imagen de ", sizeof t); cat(t, g_img_todo ? v->disco : v->id, sizeof t); cat(t, g_img_todo ? " (el disco entero)" : "", sizeof t);
    tx(x, y, 28, t, 16, C_TXT, 1); y += 34;
    t[0] = 0; cat(t, "Copia exacta, sector a sector: ", sizeof t); tam(t, sizeof t, sec * 512u); cat(t, ". Se comprueba al final (SHA-256).", sizeof t);
    tx(x, y, 22, t, 12, C_DIM, 0); y += 22;
    tx(x, y, 22, "Si se corta, se sigue luego donde iba. Los sectores que no se leen quedan a ceros y se apuntan.", 12, C_DIM, 0); y += 34;
    if (v->part) {
        fb_fill_rrect_aa(x, y + 4, 20, 20, 5, g_img_todo ? 0xFF0E7490u : 0xFF1E293Bu);
        if (g_img_todo) tx(x + 5, y, 28, "\342\234\223", 13, 0x00FFFFFF, 1);
        t[0] = 0; cat(t, "El disco entero (", sizeof t); cat(t, v->disco, sizeof t); cat(t, "), con todas sus particiones", sizeof t);
        tx(x + 30, y, 28, t, 13, C_TXT, 0); zona(x, y, w, 28, H_IMG_TODO, 0); y += 40;
    }
    tx(x, y, 18, "GUARDARLA EN (en una carpeta Imagenes)", 10, C_FAINT, 1); y += 22;
    if (!nd) { tx(x, y, 28, "No hay donde: enchufa un USB con exFAT.", 12, C_ROJO, 0); y += 40; }
    if (g_img_dest >= nd) g_img_dest = 0;
    for (int i = 0; i < nd; i++) {
        int on = i == g_img_dest;
        if (on) fb_fill_rrect_aa(x - 6, y, w + 12, 34, 8, 0xFF1A3558u);
        fb_fill_circle(x + 8, y + 17, 6, on ? C_ACC : 0x00334155);
        char nm[64]; dest_nombre(rutas[i], nm, sizeof nm);
        tx(x + 24, y, 34, nm, 13, C_TXT, on);
        char lb[48]; lb[0] = 0; tam(lb, sizeof lb, libre[i]); cat(lb, " libres", sizeof lb);
        int cabe = !libre[i] || libre[i] > sec * 512u + 1048576u;
        if (!cabe) cat(lb, " (no cabe)", sizeof lb);
        tx(x + w - tw(lb, 11, 0), y, 34, lb, 11, cabe ? C_DIM : C_ROJO, 0);
        zona(x - 6, y, w + 12, 34, H_IMG_DEST, i);
        y += 40;
    }
    int bw = 140, by = g_img_y + g_img_h - 50;
    boton(g_img_x + g_img_w - 24 - 110, by, 110, "Cancelar", 0, H_IMG_NO, 0);
    boton(g_img_x + g_img_w - 24 - 110 - 10 - bw, by, bw, "Hacer la imagen", nd ? 1 : -1, H_IMG_OK, 0);
}
static void img_empieza(void)
{
    const struct minero_vol *v = vol_abierto();
    char rutas[6][48]; int nd = minero_destinos(rutas, 0, 6);
    g_dlg = 0;
    if (!v || g_img_dest >= nd) return;
    char d[120]; cpy(d, rutas[g_img_dest], sizeof d); cat(d, "/Imagenes", sizeof d);
    char err[200], av[300];
    if (minero_imagen(g_img_todo ? v->disco : v->id, d, err, sizeof err, av, sizeof av)) { char m[240]; cpy(m, "No se puede hacer la imagen: ", sizeof m); cat(m, err, sizeof m); aviso(m, 2); return; }
    g_msg[0] = 0; g_img_estado_visto = MINERO_CONTANDO;
}

/* ---------------------------------------------------------------- SOMA_417_MINERO: los borrados de un volumen */
static void pinta_pie(int x, int y, int w);
static uint32_t *g_bvis; static uint32_t g_bn, g_bcap;          /* indices de lo que se ve (filtrado y ordenado) */
static uint8_t *g_bsel; static uint32_t g_bsel_n;
static int g_bcur = -1, g_bancla = -1, g_bscroll, g_bly, g_blh;
static char g_bfiltro[64]; static uint32_t g_blista_ver = 1, g_blista_vista;
static uint8_t *g_belige; static uint32_t g_belige_n, g_bclip_cuantos;
static const struct mr_lista *borr_lista(void)
{
    char v[24]; const struct mr_lista *l = minero_borrados_lista(v, sizeof v);
    return l && igual(v, g_vol) ? l : 0;
}
static int bcmp(const struct mr_lista *l, uint32_t a, uint32_t b)
{
    const char *x = mr_ruta(l, a), *y = mr_ruta(l, b);
    while (*x && baja((uint8_t)*x) == baja((uint8_t)*y)) { x++; y++; }
    return baja((uint8_t)*x) - baja((uint8_t)*y);
}
static int bfiltra(const char *r)
{
    if (!g_bfiltro[0]) return 1;
    for (const char *s = r; *s; s++) { uint32_t k = 0; while (g_bfiltro[k] && s[k] && baja((uint8_t)s[k]) == baja((uint8_t)g_bfiltro[k])) k++; if (!g_bfiltro[k]) return 1; }
    return 0;
}
static void borr_vista(void)
{
    const struct mr_lista *l = borr_lista();
    g_bn = 0;
    if (!l) return;
    if (g_bsel_n != l->n) { if (g_bsel) kfree(g_bsel); g_bsel = kmalloc(l->n ? l->n : 1); g_bsel_n = l->n; for (uint32_t i = 0; i < l->n && g_bsel; i++) g_bsel[i] = 0; }
    if (g_bcap < l->n + 1u) { if (g_bvis) kfree(g_bvis); g_bcap = l->n + 64u; g_bvis = kmalloc(g_bcap * 4u); if (!g_bvis) { g_bcap = 0; return; } }
    for (uint32_t i = 0; i < l->n; i++) if (bfiltra(mr_ruta(l, i))) g_bvis[g_bn++] = i;
    static const uint32_t saltos[] = { 23711u, 10541u, 4711u, 1750u, 701u, 301u, 132u, 57u, 23u, 10u, 4u, 1u };
    for (uint32_t g = 0; g < sizeof saltos / sizeof saltos[0]; g++) for (uint32_t i = saltos[g]; i < g_bn; i++) {
        uint32_t t = g_bvis[i], j = i;
        while (j >= saltos[g] && bcmp(l, g_bvis[j - saltos[g]], t) > 0) { g_bvis[j] = g_bvis[j - saltos[g]]; j -= saltos[g]; }
        g_bvis[j] = t;
    }
    if (g_bcur >= (int)g_bn) g_bcur = (int)g_bn - 1;
}
static void borr_entra(void)
{
    char err[240];
    g_borr = 1; g_bcur = -1; g_bancla = -1; g_bscroll = 0; g_bfiltro[0] = 0; g_msg[0] = 0;
    if (!borr_lista() && !minero_borrados_activo()) {
        int v = minero_busca(g_vol);
        if (minero_borrados_busca(v, err, sizeof err)) { char m[300]; cpy(m, "No se pueden buscar borrados: ", sizeof m); cat(m, err, sizeof m); aviso(m, 2); g_borr = 0; return; }
    }
    g_blista_ver++;
}
static int borr_n_sel(uint64_t *bytes)
{
    const struct mr_lista *l = borr_lista(); int n = 0; uint64_t b = 0;
    if (!l || !g_bsel) return 0;
    for (uint32_t i = 0; i < l->n; i++) if (g_bsel[i] && l->it[i].estado != MR_PERDIDO) { n++; b += l->it[i].tam; }
    if (bytes) *bytes = b;
    return n;
}
static void borr_copiar(void)
{
    const struct mr_lista *l = borr_lista();
    if (!l) return;
    if (!borr_n_sel(0) && g_bcur >= 0 && (uint32_t)g_bcur < g_bn) g_bsel[g_bvis[g_bcur]] = 1;
    int n = borr_n_sel(0);
    if (!n) { aviso("Elige los que quieres recuperar (los perdidos no se pueden).", 0); return; }
    if (g_belige) kfree(g_belige);
    g_belige = kmalloc(l->n); g_belige_n = l->n;
    if (!g_belige) { aviso("Sin memoria.", 2); return; }
    for (uint32_t i = 0; i < l->n; i++) g_belige[i] = g_bsel[i];
    g_bclip = 1; g_clip_n = 0; g_bclip_cuantos = (uint32_t)n;
    char m[200]; m[0] = 0; num(m, sizeof m, (uint64_t)n); cat(m, n == 1 ? " borrado elegido." : " borrados elegidos.", sizeof m);
    cat(m, " Abre el pendrive o un USB a la izquierda y pulsa Pegar aqu\303\255.", sizeof m);
    aviso(m, 1);
}
static void pegar_borrados(void)
{
    const struct mr_lista *l = borr_lista();
    char v[24]; const struct mr_lista *l2 = minero_borrados_lista(v, sizeof v);
    (void)l;
    if (!l2 || g_belige_n != l2->n) { aviso("La lista de borrados ha cambiado: elige otra vez.", 2); g_bclip = 0; return; }
    if (g_lugar != L_DEST) { aviso("Abre antes d\303\263nde guardarlo: el pendrive o un USB, a la izquierda (GUARDAR EN).", 0); return; }
    char err[240];
    if (minero_borrados_recupera(g_belige, "", g_ruta, err, sizeof err)) { char m[300]; cpy(m, "No se puede recuperar: ", sizeof m); cat(m, err, sizeof m); aviso(m, 2); return; }
    g_bclip = 0; g_msg[0] = 0;
}
/* SOMA_421_MINERO: pegar en un disco interno desbloqueado (lo copiado o los borrados elegidos) */
static void pegar_interno(void)
{
    char dst[MN_RUTA + 24], err[300], m[340];
    destino_aqui(dst, sizeof dst);
    if (g_bclip) {
        char v[24]; const struct mr_lista *l2 = minero_borrados_lista(v, sizeof v);
        if (!l2 || g_belige_n != l2->n) { aviso("La lista de borrados ha cambiado: elige otra vez.", 2); g_bclip = 0; return; }
        if (minero_borrados_recupera(g_belige, "", dst, err, sizeof err)) { cpy(m, "No se puede recuperar: ", sizeof m); cat(m, err, sizeof m); aviso(m, 2); return; }
        g_bclip = 0; g_msg[0] = 0; return;
    }
    if (!g_clip_n) { aviso("No hay nada copiado: elige archivos en otro disco y pulsa Copiar.", 0); return; }
    int v = minero_busca(g_clip_vol);
    if (v < 0) { aviso("Ese disco ya no est\303\241 (\302\277se ha vuelto a leer?): copia otra vez.", 2); g_clip_n = 0; return; }
    const char *rutas[MINERO_ITEMS_MAX];
    for (int i = 0; i < g_clip_n; i++) rutas[i] = g_clip + (uint32_t)i * MN_RUTA;
    if (g_clip_cortar) {                                               /* SOMA_423_MINERO */
        char e2[300], m2[340];
        if (minero_corta_varias(v, rutas, g_clip_n, dst, e2, sizeof e2)) { cpy(m2, "No se puede cortar: ", sizeof m2); cat(m2, e2, sizeof m2); aviso(m2, 2); return; }
        g_clip_n = 0; g_clip_cortar = 0; g_estado_visto = MINERO_CONTANDO; aviso("", 0); return;
    }
    if (minero_copia_varias(v, rutas, g_clip_n, dst, err, sizeof err)) { cpy(m, "No se puede copiar: ", sizeof m); cat(m, err, sizeof m); aviso(m, 2); return; }
    g_clip_n = 0; g_estado_visto = MINERO_CONTANDO;
    aviso("", 0);
}
static int pie_borrados(int x, int y, int w)
{
    struct minero_rec_estado e; minero_borrados_estado(&e);
    if (e.estado == MINERO_LIBRE || e.que != 2) return 0;
    int cy = y + 12; char l[400]; l[0] = 0;
    if (e.estado == MINERO_COPIANDO) {
        cpy(l, "Recuperando ", sizeof l); num(l, sizeof l, e.hechos); cat(l, " de ", sizeof l); num(l, sizeof l, e.a_recuperar); cat(l, "  \302\267  ", sizeof l);
        tam(l, sizeof l, e.bytes_hechos); cat(l, " de ", sizeof l); tam(l, sizeof l, e.bytes_total);
        int bw = boton_w("Parar");
        tx(x, cy, 22, l, 12, C_TXT, 1); boton(x + w - bw, cy - 2, bw, "Parar", 2, H_B_PARAR, 0);
        int pw = w - bw - 16, pct = e.bytes_total ? (int)(e.bytes_hechos * 1000u / e.bytes_total) : 0;
        fb_fill_rrect_aa(x, cy + 30, pw, 10, 5, 0xFF1E293Bu);
        fb_fill_rrect_aa(x, cy + 30, pw * pct / 1000 < 10 ? 10 : pw * pct / 1000, 10, 5, 0xFF000000u | C_ACC);
        char a[240]; corta(a, sizeof a, e.actual, 11, 0, w); tx(x, cy + 46, 20, a, 11, C_DIM, 0);
        return 1;
    }
    if (g_msg[0]) return 0;
    int bien = e.estado == MINERO_HECHO && !e.errores;
    if (e.estado == MINERO_HECHO) { cpy(l, "Recuperados ", sizeof l); num(l, sizeof l, e.hechos); cat(l, " archivos, comprobados ", sizeof l); num(l, sizeof l, e.verificados); }
    else { cpy(l, "Parado: ", sizeof l); cat(l, mn_error(e.resultado), sizeof l); }
    if (e.errores) { cat(l, "  \302\267  errores: ", sizeof l); num(l, sizeof l, e.errores); }
    if (e.parciales) { cat(l, "  \302\267  con sectores ilegibles: ", sizeof l); num(l, sizeof l, e.parciales); }
    tx(x, cy, 22, l, 12, bien ? C_VERDE : C_AMBAR, 1);
    l[0] = 0; cat(l, "Informe: ", sizeof l); cat(l, e.informe, sizeof l);
    int bw = boton_w("Ver el destino");
    char l2[400]; corta(l2, sizeof l2, l, 11, 0, w - bw - 16); tx(x, cy + 24, 20, l2, 11, C_DIM, 0);
    boton(x + w - bw, cy + 12, bw, "Ver el destino", 0, H_B_VER, 0);
    return 1;
}
static void pinta_borrados(int x, int y, int w, int h, int cx, int cw)
{
    (void)x; (void)w;
    struct minero_rec_estado e; minero_borrados_estado(&e);
    const struct mr_lista *l = borr_lista();
    if (l && g_blista_vista != g_blista_ver) { borr_vista(); g_blista_vista = g_blista_ver; }
    int by = y + 16, bx = cx + cw;
    uint64_t b = 0; int ns = borr_n_sel(&b);
    int w1 = boton_w("Copiar"); bx -= w1; boton(bx, by, w1, "Copiar", ns ? 1 : l ? 0 : -1, H_B_COPIAR, 0); bx -= 8;
    int w2 = boton_w("Elegir los buenos"); bx -= w2; boton(bx, by, w2, "Elegir los buenos", l ? 0 : -1, H_B_BUENOS, 0); bx -= 8;
    int w3 = boton_w("Buscar otra vez"); bx -= w3; boton(bx, by, w3, "Buscar otra vez", minero_borrados_activo() ? -1 : 0, H_B_BUSCAR, 0); bx -= 8;
    int w4 = boton_w("Volver"); bx -= w4; boton(bx, by, w4, "Volver", 0, H_B_VOLVER, 0);
    bx -= 8; { int w7 = boton_w("Por firmas"); bx -= w7; boton(bx, by, w7, "Por firmas", minero_borrados_activo() ? -1 : 0, H_B_FIRMAS, 0); }   /* SOMA_418_MINERO */
    bx -= 8; { int w8 = boton_w("Firmas en lo libre"); bx -= w8; boton(bx, by, w8, "Firmas en lo libre", minero_borrados_activo() ? -1 : 0, H_B_FIRMAS_LIBRE, 0); }   /* SOMA_425_MINERO */
    char t[300]; t[0] = 0; cat(t, "Borrados en ", sizeof t); cat(t, g_vol, sizeof t);
    tx(cx, by, 30, t, 15, C_TXT, 1);
    int ly = y + 56;
    t[0] = 0;
    if (e.que == 3 && e.estado == MINERO_CONTANDO) e.que = 1;          /* SOMA_418_MINERO: por firmas, el mismo progreso */
    if (e.que == 1 && e.estado == MINERO_CONTANDO && igual(e.vol, g_vol)) {
        cat(t, "Buscando", sizeof t); if (e.total) { cat(t, " (", sizeof t); num(t, sizeof t, e.vistos * 100u / e.total); cat(t, " %)", sizeof t); }
        cat(t, "... ", sizeof t); num(t, sizeof t, e.encontrados); cat(t, " encontrados. Sobre el disco solo se lee.", sizeof t);
        tx(cx, ly, 22, t, 12, C_DIM, 0);
        int pw = cw, pct = e.total ? (int)(e.vistos * 1000u / e.total) : 0;
        fb_fill_rrect_aa(cx, ly + 30, pw, 10, 5, 0xFF1E293Bu);
        fb_fill_rrect_aa(cx, ly + 30, pw * pct / 1000 < 10 ? 10 : pw * pct / 1000, 10, 5, 0xFF000000u | C_ACC);
        return;
    }
    if (!l) pinta_pie(cx, y + h - PIE, cw);
    if (!l) { tx(cx, ly, 22, e.que == 1 && e.estado == MINERO_PARADO ? mn_error(e.resultado) : "Sin resultados.", 12, C_ROJO, 0); return; }
    num(t, sizeof t, l->n); cat(t, " encontrados: ", sizeof t); num(t, sizeof t, l->buenos); cat(t, " buenos, ", sizeof t); num(t, sizeof t, l->dudosos); cat(t, " dudosos, ", sizeof t);
    num(t, sizeof t, l->perdidos); cat(t, " perdidos", sizeof t);
    if (ns) { cat(t, "  \302\267  elegidos ", sizeof t); num(t, sizeof t, (uint64_t)ns); cat(t, " (", sizeof t); tam(t, sizeof t, b); cat(t, ")", sizeof t); }
    tx(cx, ly, 20, t, 11, C_DIM, 0); ly += 22;
    /* el filtro: se escribe sin mas */
    fb_fill_rrect_aa(cx, ly, cw, 28, 7, 0xFF0C1119u); fb_stroke_rrect_aa(cx, ly, cw, 28, 7, g_bfiltro[0] ? 0xFF000000u | C_ACC : 0xFF334155u);
    tx(cx + 10, ly, 28, g_bfiltro[0] ? g_bfiltro : "Escribe para filtrar por el nombre o la carpeta (.jpg, Fotos...)", 12, g_bfiltro[0] ? C_TXT : C_FAINT, 0);
    ly += 36;
    int lh = y + h - PIE - ly - 12, vn = lh / FILA;
    if (vn < 1) vn = 1;
    g_bly = ly; g_blh = lh;
    int maxs = (int)g_bn - vn; if (maxs < 0) maxs = 0;
    if (g_bscroll > maxs) g_bscroll = maxs;
    if (g_bscroll < 0) g_bscroll = 0;
    int xt = cx + cw - 250, xe = cx + cw - 120;
    fb_set_clip(cx - 8, ly, cw + 8, lh);
    for (int k = 0; k < vn + 1 && g_bscroll + k < (int)g_bn; k++) {
        int i = g_bscroll + k, ry = ly + k * FILA; uint32_t ix = g_bvis[i];
        const struct mr_item *it = &l->it[ix];
        if (g_bsel && g_bsel[ix]) fb_fill_rrect_aa(cx - 8, ry + 1, cw, FILA - 2, 6, 0xFF1A3558u);
        if (i == g_bcur) fb_stroke_rrect_aa(cx - 8, ry + 1, cw, FILA - 2, 6, 0xFF2D4A72u);
        uint32_t col = it->estado == MR_BUENO ? C_VERDE : it->estado == MR_DUDOSO ? C_AMBAR : C_ROJO;
        fb_fill_circle(cx + 4, ry + FILA / 2, 4, col);
        char n2[MN_RUTA]; corta(n2, sizeof n2, mr_ruta(l, ix), 13, 0, xt - cx - 30);
        tx(cx + 16, ry, FILA, n2, 13, it->estado == MR_PERDIDO ? C_FAINT : C_TXT, 0);
        char s2[32]; s2[0] = 0; tam(s2, sizeof s2, it->tam);
        tx(xt + 100 - tw(s2, 12, 0), ry, FILA, s2, 12, C_DIM, 0);
        tx(xe, ry, FILA, mr_estado_nombre(it->estado), 12, col, 0);
        zona(cx - 8, ry, cw, FILA, H_B_FILA, i);
    }
    fb_reset_clip();
    if (!g_bn) tx(cx, ly + 8, 26, l->n ? "Nada con ese nombre." : "No hay archivos borrados que se puedan ver.", 13, C_DIM, 0);
    pinta_pie(cx, y + h - PIE, cw);
    if (g_bcur >= 0 && (uint32_t)g_bcur < g_bn) {
        const struct mr_item *it = &l->it[g_bvis[g_bcur]];
        if (it->nota && it->estado != MR_BUENO) { char a[200]; corta(a, sizeof a, mr_nota(it->nota), 11, 0, cw); tx(cx, y + h - PIE - 22, 20, a, 11, C_AMBAR, 0); }
    }
}
static void borr_elige(int i, int ctrl, int shift)
{
    if (i < 0 || (uint32_t)i >= g_bn || !g_bsel) return;
    if (shift && g_bancla >= 0) {
        if (!ctrl) for (uint32_t k = 0; k < g_bsel_n; k++) g_bsel[k] = 0;
        int a = g_bancla < i ? g_bancla : i, b = g_bancla < i ? i : g_bancla;
        for (int k = a; k <= b; k++) g_bsel[g_bvis[k]] = 1;
    } else if (ctrl) { g_bsel[g_bvis[i]] = !g_bsel[g_bvis[i]]; g_bancla = i; }
    else { for (uint32_t k = 0; k < g_bsel_n; k++) g_bsel[k] = 0; g_bsel[g_bvis[i]] = 1; g_bancla = i; }
    g_bcur = i;
    int vn = g_blh / FILA; if (vn < 1) vn = 1;
    if (g_bcur < g_bscroll) g_bscroll = g_bcur;
    if (g_bcur >= g_bscroll + vn) g_bscroll = g_bcur - vn + 1;
}
static void borr_buenos(void)
{
    const struct mr_lista *l = borr_lista();
    if (!l || !g_bsel) return;
    for (uint32_t k = 0; k < g_bsel_n; k++) g_bsel[k] = 0;
    for (uint32_t i = 0; i < g_bn; i++) if (l->it[g_bvis[i]].estado == MR_BUENO) g_bsel[g_bvis[i]] = 1;
}
static int borr_clic(const struct hit *t)                                /* 1 si era de esta vista */
{
    int ctrl = keyboard_ctrl_held(), shift = keyboard_shift_held();
    switch (t->tipo) {
    case H_BORRADOS: if (vol_abierto()) borr_entra(); return 1;
    case H_B_VOLVER: g_borr = 0; return 1;
    case H_B_BUENOS: borr_buenos(); return 1;
    case H_B_COPIAR: borr_copiar(); return 1;
    case H_B_BUSCAR: { char err[240]; int v = minero_busca(g_vol); if (minero_borrados_busca(v, err, sizeof err)) aviso(err, 2); g_blista_ver++; if (g_bsel) kfree(g_bsel); g_bsel = 0; g_bsel_n = 0; return 1; }
    case H_B_PARAR: minero_borrados_cancela(); return 1;
    case H_B_FILA: borr_elige(t->val, ctrl, shift); return 1;
    case H_B_VER: {
        struct minero_rec_estado e; minero_borrados_estado(&e);
        if (ver_interno(e.destino)) return 1;                           /* SOMA_421_MINERO */
        char rutas[6][48]; int nd = minero_destinos(rutas, 0, 6);
        for (int i = 0; i < nd; i++) { uint32_t n = sl(rutas[i]); int ok = 1; for (uint32_t k = 0; k < n; k++) if (e.destino[k] != rutas[i][k]) ok = 0;
            if (ok && (e.destino[n] == 0 || e.destino[n] == '/')) { g_borr = 0; cpy(g_dest_raiz, rutas[i], sizeof g_dest_raiz); abre_lugar(L_DEST, 0, e.destino); break; } }
        return 1;
    }
    }
    return 0;
}
static int borr_tecla(int c, int ctrl, int shift)
{
    if (c == 27) { if (g_bfiltro[0]) { g_bfiltro[0] = 0; g_blista_ver++; } else g_borr = 0; return 1; }
    if (ctrl && (c == 1 || c == 'a' || c == 'A')) { if (g_bsel) for (uint32_t i = 0; i < g_bn; i++) g_bsel[g_bvis[i]] = 1; return 1; }
    if (ctrl && (c == 3 || c == 'c' || c == 'C')) { borr_copiar(); return 1; }
    if (c == 16 || c == 14) {
        int i = g_bcur < 0 ? 0 : g_bcur + (c == 14 ? 1 : -1);
        if (i < 0) i = 0;
        if (i >= (int)g_bn) i = (int)g_bn - 1;
        if (i >= 0) { if (shift && g_bancla < 0) g_bancla = g_bcur < 0 ? i : g_bcur; borr_elige(i, 0, shift); }
        return 1;
    }
    if (c == ' ') { if (g_bsel && g_bcur >= 0 && (uint32_t)g_bcur < g_bn) g_bsel[g_bvis[g_bcur]] = !g_bsel[g_bvis[g_bcur]]; return 1; }
    if (c == 8 || c == 127) { uint32_t n = sl(g_bfiltro); while (n > 0 && ((uint8_t)g_bfiltro[n - 1] & 0xC0u) == 0x80u) n--; if (n) n--; g_bfiltro[n] = 0; g_blista_ver++; g_bcur = -1; g_bscroll = 0; return 1; }
    if (c >= 32 && !ctrl) { uint32_t n = sl(g_bfiltro); if (n + 2 < sizeof g_bfiltro) { g_bfiltro[n] = (char)c; g_bfiltro[n + 1] = 0; } g_blista_ver++; g_bcur = -1; g_bscroll = 0; return 1; }
    return 0;
}

/* ---------------------------------------------------------------- SOMA_427_MINERO: restaurar una imagen o clonar a otro disco */
enum { H_K_ABRE = 260, H_K_DEST, H_K_OK, H_K_NO, H_K_PARAR };
#define K_MAX 24
static int g_k_que, g_k_sel, g_k_n, g_k_visto; static char g_k_origen[MN_RUTA], g_k_txt[24];
static struct { char id[24], desc[120]; int cabe; } g_k[K_MAX];
static uint64_t g_k_sect;
static void k_abre(int que)
{
    g_k_que = que; g_k_n = 0; g_k_sel = -1; g_k_txt[0] = 0; g_k_sect = 0;
    if (que == 1) {                                                     /* el .img elegido en el destino */
        const struct fila *f = 0; for (uint32_t i = 0; i < g_nvis; i++) if (g_l.f[g_vis[i]].sel) f = &g_l.f[g_vis[i]];
        if (!f) f = vis(g_cur);
        if (!f || f->carpeta) { aviso("Elige primero la imagen (.img) que quieres restaurar.", 0); return; }
        ruta_de(g_k_origen, sizeof g_k_origen, f); g_k_sect = f->tam / 512u;
    } else { cpy(g_k_origen, g_vol, sizeof g_k_origen); const struct minero_vol *v = vol_abierto(); if (v) g_k_sect = v->n; }
    for (int i = 0; minero_vol(i) && g_k_n < K_MAX; i++) {             /* volumenes y discos enteros, menos el origen */
        const struct minero_vol *v = minero_vol(i);
        if (que == 2 && igual(v->id, g_vol)) continue;
        cpy(g_k[g_k_n].id, v->id, sizeof g_k[0].id);
        g_k[g_k_n].desc[0] = 0; cat(g_k[g_k_n].desc, v->tipo ? mn_tipo_nombre(v->tipo) : "sin formato", sizeof g_k[0].desc);
        if (v->etiqueta[0]) { cat(g_k[g_k_n].desc, " \"", sizeof g_k[0].desc); cat(g_k[g_k_n].desc, v->etiqueta, sizeof g_k[0].desc); cat(g_k[g_k_n].desc, "\"", sizeof g_k[0].desc); }
        cat(g_k[g_k_n].desc, "  \302\267  ", sizeof g_k[0].desc); tam(g_k[g_k_n].desc, sizeof g_k[0].desc, v->n * 512u);
        g_k[g_k_n].cabe = v->n >= g_k_sect; g_k_n++;
    }
    for (int i = 0; discos_info(i) && g_k_n < K_MAX; i++) {
        const struct disco_info *d = discos_info(i);
        if (d->sistema) continue;
        const struct minero_vol *vo = vol_abierto(); int ya = 0;
        if (que == 2 && vo && vo->dev == d->dev) continue;                /* el disco donde esta el origen: se pisaria */
        for (int k = 0; k < g_k_n; k++) if (igual(g_k[k].id, d->nombre)) ya = 1;   /* un disco sin tabla ya esta como volumen */
        if (ya) continue;
        cpy(g_k[g_k_n].id, d->nombre, sizeof g_k[0].id);
        g_k[g_k_n].desc[0] = 0; cat(g_k[g_k_n].desc, "el disco entero  \302\267  ", sizeof g_k[0].desc); tam(g_k[g_k_n].desc, sizeof g_k[0].desc, d->sectores * 512u);
        g_k[g_k_n].cabe = d->sectores >= g_k_sect; g_k_n++;
    }
    g_dlg = 5;
}
static int k_listo(void) { return g_k_sel >= 0 && g_k_sel < g_k_n && g_k[g_k_sel].cabe && igual(g_k_txt, g_k[g_k_sel].id); }
static void k_empieza(void)
{
    if (!k_listo()) return;
    char err[400];
    int r = minero_clona(g_k_que, g_k_origen, g_k[g_k_sel].id, g_k_txt, err, sizeof err);
    g_dlg = 0;
    if (r) { char m[440]; cpy(m, g_k_que == 1 ? "No se puede restaurar: " : "No se puede clonar: ", sizeof m); cat(m, err, sizeof m); aviso(m, 2); return; }
    g_msg[0] = 0; g_k_visto = MINERO_CONTANDO;
}
static void dlg_clon(int wx, int wy, int ww, int wh)
{
    fb_fill_rect_alpha(wx, wy, ww, wh, 0xA0000000u);
    int dw = ww - 120 < 640 ? ww - 120 : 640, dh = 250 + g_k_n * 34; if (dh > wh - 40) dh = wh - 40;
    int dx = wx + (ww - dw) / 2, dy = wy + (wh - dh) / 2;
    fb_fill_rrect_aa(dx, dy, dw, dh, 14, 0xFF111827u); fb_stroke_rrect_aa(dx, dy, dw, dh, 14, 0xFF000000u | C_ROJO);
    zona(dx, dy, dw, dh, H_DLG_CAMPO, 0);
    int x = dx + 24, y = dy + 18, w = dw - 48;
    char t[300]; cpy(t, g_k_que == 1 ? "Restaurar " : "Clonar ", sizeof t);
    { const char *n = g_k_origen; for (const char *q = g_k_origen; *q; q++) if (*q == '/') n = q + 1; cat(t, n, sizeof t); }
    cat(t, g_k_que == 1 ? " en otro disco" : " a otro disco", sizeof t);
    tx(x, y, 28, t, 16, C_TXT, 1); y += 32;
    t[0] = 0; tam(t, sizeof t, g_k_sect * 512u); cat(t, ", sector a sector. Al final se lee el destino entero y se compara (SHA-256).", sizeof t);
    tx(x, y, 22, t, 12, C_DIM, 0); y += 30;
    tx(x, y, 18, "DESTINO (SE BORRA TODO LO QUE TENGA)", 10, C_ROJO, 1); y += 22;
    for (int i = 0; i < g_k_n && y < dy + dh - 120; i++) {
        int on = i == g_k_sel;
        if (on) fb_fill_rrect_aa(x - 6, y, w + 12, 30, 8, 0xFF3B1A1Au);
        fb_fill_circle(x + 8, y + 15, 6, on ? C_ROJO : 0x00334155);
        tx(x + 24, y, 30, g_k[i].id, 13, g_k[i].cabe ? C_TXT : C_FAINT, on);
        char d[140]; cpy(d, g_k[i].desc, sizeof d); if (!g_k[i].cabe) cat(d, "  (no cabe)", sizeof d);
        tx(x + 110, y, 30, d, 11, g_k[i].cabe ? C_DIM : C_ROJO, 0);
        if (g_k[i].cabe) zona(x - 6, y, w + 12, 30, H_K_DEST, i);
        y += 34;
    }
    y = dy + dh - 112;
    t[0] = 0;
    if (g_k_sel >= 0) { cpy(t, "Para confirmar, escribe ", sizeof t); cat(t, g_k[g_k_sel].id, sizeof t); cat(t, ":", sizeof t); }
    else cpy(t, "Elige el destino.", sizeof t);
    tx(x, y, 22, t, 12, C_AMBAR, 1); y += 26;
    fb_fill_rrect_aa(x, y, 220, 30, 8, 0xFF0C1119u); fb_stroke_rrect_aa(x, y, 220, 30, 8, 0xFF000000u | (k_listo() ? C_VERDE : C_ROJO));
    tx(x + 10, y, 30, g_k_txt, 13, C_TXT, 0);
    fb_fill_rect((uint32_t)(x + 11 + tw(g_k_txt, 13, 0)), (uint32_t)(y + 7), 1, 16, C_ACC);
    int by = dy + dh - 50, bw = 170;
    boton(dx + dw - 24 - 110, by, 110, "Cancelar", 0, H_K_NO, 0);
    boton(dx + dw - 24 - 110 - 10 - bw, by, bw, g_k_que == 1 ? "Borrar y restaurar" : "Borrar y clonar", k_listo() ? 2 : -1, H_K_OK, 0);
}
static int pie_clon(int x, int y, int w)
{
    struct minero_clon_estado e; minero_clon_estado(&e);
    if (e.estado == MINERO_LIBRE) return 0;
    int cy = y + 12; char l[400]; l[0] = 0;
    static const char *const fas[] = { "", "copiando", "rescatando sectores malos", "comprobando el destino", "" };
    if (e.estado == MINERO_CONTANDO || e.estado == MINERO_COPIANDO) {
        cpy(l, e.que == 1 ? "Restaurando en " : "Clonando a ", sizeof l); cat(l, e.destino, sizeof l); cat(l, ": ", sizeof l); cat(l, fas[e.fase >= 1 && e.fase <= 4 ? e.fase : 0], sizeof l);
        cat(l, "  \302\267  ", sizeof l); tam(l, sizeof l, e.hecho * 512u); cat(l, " de ", sizeof l); tam(l, sizeof l, e.fase_total * 512u);
        if (e.ms > 1500u) { cat(l, "  \302\267  ", sizeof l); tam(l, sizeof l, e.hecho * 512u * 1000u / e.ms); cat(l, "/s", sizeof l); }
        int bw = boton_w("Parar");
        tx(x, cy, 22, l, 12, C_TXT, 1);
        boton(x + w - bw, cy - 2, bw, "Parar", 2, H_K_PARAR, 0);
        int pct = e.fase_total ? (int)(e.hecho * 1000u / e.fase_total) : 0, pw = w - bw - 16;
        fb_fill_rrect_aa(x, cy + 30, pw, 10, 5, 0xFF1E293Bu);
        fb_fill_rrect_aa(x, cy + 30, pw * pct / 1000 < 10 ? 10 : pw * pct / 1000, 10, 5, 0xFF000000u | C_ROJO);
        return 1;
    }
    if (g_msg[0]) return 0;
    int bien = e.estado == MINERO_HECHO && e.sha_igual == 1;
    if (e.estado == MINERO_HECHO) {
        cpy(l, e.que == 1 ? "Restaurado en " : "Clonado a ", sizeof l); cat(l, e.destino, sizeof l); cat(l, ": ", sizeof l); tam(l, sizeof l, e.sectores * 512u);
        cat(l, bien ? ", comprobado: igual byte a byte." : e.ilegibles ? ", con sectores ilegibles en el origen (a ceros)." : ", pero al leerlo otra vez NO coincide.", sizeof l);
        if (e.que == 1 && e.img_igual == 0) cat(l, " OJO: la imagen ya no era igual que cuando se hizo.", sizeof l);
    } else { cpy(l, "Parado: ", sizeof l); cat(l, mi_error(e.resultado), sizeof l); cat(l, ". Lo que habia en el destino ya no esta entero.", sizeof l); }
    tx(x, cy, 22, l, 12, bien ? C_VERDE : e.estado == MINERO_HECHO ? C_AMBAR : C_ROJO, 1);
    return 1;
}
static void pinta_pie(int x, int y, int w)
{
    fb_fill_rect((uint32_t)(x - 24), (uint32_t)y, (uint32_t)(w + 48), 1, C_LINE);
    if (minero_ultimo() == 2 && pie_imagen(x, y, w)) return;           /* SOMA_416_MINERO */
    if (minero_ultimo() == 3 && pie_borrados(x, y, w)) return;         /* SOMA_417_MINERO */
    if (minero_ultimo() == 4 && pie_clon(x, y, w)) return;             /* SOMA_427_MINERO */
    struct minero_estado e; minero_estado(&e);
    int cy = y + 12;
    if (e.estado == MINERO_CONTANDO || e.estado == MINERO_COPIANDO) {
        char l[300]; l[0] = 0;
        if (e.estado == MINERO_CONTANDO) { cpy(l, "Preparando la copia: contando lo que hay en ", sizeof l); cat(l, e.origen, sizeof l); cat(l, "...", sizeof l); }
        else {
            if (e.arch_total == 1) cpy(l, "Copiando 1 archivo  \302\267  ", sizeof l);
            else { cpy(l, "Copiando ", sizeof l); num(l, sizeof l, e.arch_hechos); cat(l, " de ", sizeof l); num(l, sizeof l, e.arch_total); cat(l, " archivos  \302\267  ", sizeof l); }
            tam(l, sizeof l, e.bytes_hechos); cat(l, " de ", sizeof l); tam(l, sizeof l, e.bytes_total);
            if (e.ms > 1500u) { cat(l, "  \302\267  ", sizeof l); tam(l, sizeof l, e.bytes_hechos * 1000u / e.ms); cat(l, "/s", sizeof l); }
            if (e.errores || e.parciales) { cat(l, "  \302\267  con problemas: ", sizeof l); num(l, sizeof l, (uint64_t)e.errores + e.parciales); }
        }
        int bw = boton_w("Cancelar");
        tx(x, cy, 22, l, 12, C_TXT, 1);
        boton(x + w - bw, cy - 2, bw, "Cancelar", 2, H_CANCELAR, 0);
        int pct = e.bytes_total ? (int)(e.bytes_hechos * 1000u / e.bytes_total) : 0;
        int pw = w - bw - 16;
        fb_fill_rrect_aa(x, cy + 30, pw, 10, 5, 0xFF1E293Bu);
        fb_fill_rrect_aa(x, cy + 30, pw * pct / 1000 < 10 ? 10 : pw * pct / 1000, 10, 5, 0xFF000000u | C_ACC);
        char a[200]; corta(a, sizeof a, e.actual, 11, 0, w);
        tx(x, cy + 46, 20, a, 11, C_DIM, 0);
        return;
    }
    if ((e.estado == MINERO_HECHO || e.estado == MINERO_PARADO) && !g_msg[0]) {
        char l[300]; l[0] = 0;
        int bien = e.estado == MINERO_HECHO && !e.errores && !e.parciales;
        if (e.estado == MINERO_HECHO) { cpy(l, bien ? "Copia terminada y comprobada: " : "Copia terminada, con avisos: ", sizeof l); num(l, sizeof l, e.arch_hechos); cat(l, e.arch_hechos == 1 ? " archivo, " : " archivos, ", sizeof l); tam(l, sizeof l, e.bytes_hechos); }
        else { cpy(l, "Copia parada: ", sizeof l); cat(l, mn_error(e.resultado), sizeof l); cat(l, " (", sizeof l); num(l, sizeof l, e.arch_hechos); cat(l, e.arch_hechos == 1 ? " archivo copiado)" : " archivos copiados)", sizeof l); }
        if (e.errores) { cat(l, "  \302\267  errores: ", sizeof l); num(l, sizeof l, e.errores); }
        if (e.parciales) { cat(l, "  \302\267  con sectores ilegibles: ", sizeof l); num(l, sizeof l, e.parciales); }
        if (e.saltados) { cat(l, "  \302\267  saltados: ", sizeof l); num(l, sizeof l, e.saltados); }
        tx(x, cy, 22, l, 12, bien ? C_VERDE : e.estado == MINERO_HECHO ? C_AMBAR : C_ROJO, 1);
        char a[240]; a[0] = 0; cat(a, "Informe: ", sizeof a); cat(a, e.informe, sizeof a);
        int bw = boton_w("Ver el destino");
        char a2[240]; corta(a2, sizeof a2, a, 11, 0, w - bw - 16);
        tx(x, cy + 24, 20, a2, 11, C_DIM, 0);
        if (!(g_lugar == L_DEST && igual(g_ruta, e.destino))) boton(x + w - bw, cy + 12, bw, "Ver el destino", 0, H_IR_DESTINO, 0);
        cy += 50;
    } else if (g_msg[0]) {
        tx(x, cy, 22, g_msg, 12, g_msg_tipo == 1 ? C_VERDE : g_msg_tipo == 2 ? C_ROJO : C_DIM, g_msg_tipo != 0);
        cy += 30;
    } else {
        tx(x, cy, 22, g_lugar == L_DEST ? "Aqu\303\255 se pega lo copiado (Ctrl+V)." : "Elige archivos o carpetas y pulsa Copiar (Ctrl+C). Doble clic abre una carpeta.", 12, C_DIM, 0);
        cy += 30;
    }
    if (g_clip_n && cy + 22 < y + PIE) {
        char l[300]; l[0] = 0; cat(l, "Copiado: ", sizeof l); num(l, sizeof l, (uint64_t)g_clip_n); cat(l, g_clip_n == 1 ? " elemento de " : " elementos de ", sizeof l);
        cat(l, g_clip_desde, sizeof l);
        if (g_clip_bytes) { cat(l, " (", sizeof l); tam(l, sizeof l, g_clip_bytes); if (g_clip_carpetas) cat(l, " y carpetas", sizeof l); cat(l, ")", sizeof l); }
        if (g_clip_cortar) { char t2[300]; cpy(t2, "Para cortar: ", sizeof t2); cat(t2, l + 9, sizeof t2); cpy(l, t2, sizeof l); }   /* SOMA_423_MINERO */
        char l2[300]; corta(l2, sizeof l2, l, 11, 0, w - 110);
        fb_fill_circle(x + 5, cy + 11, 4, C_ACC);
        tx(x + 16, cy, 22, l2, 11, C_ACC, 0);
        tx(x + w - tw("olvidar", 11, 0), cy, 22, "olvidar", 11, C_FAINT, 0); zona(x + w - tw("olvidar", 11, 0) - 4, cy, tw("olvidar", 11, 0) + 8, 22, H_LIMPIA_CLIP, 0);
    }
}

static void pinta_bienvenida(int x, int y, int w)
{
    (void)w;
    tx(x, y, 34, "Rescatar archivos de este equipo", 20, C_TXT, 1);
    static const char *const pasos[] = {
        "1. Elige un disco a la izquierda (DISCOS DEL EQUIPO).",
        "2. Busca lo que quieres salvar y pulsa Copiar (Ctrl+C). Ctrl+clic para elegir varios.",
        "3. Abre d\303\263nde guardarlo (GUARDAR EN): el pendrive de SOMA o un USB.",
        "4. Pulsa Pegar aqu\303\255 (Ctrl+V). Cada archivo se comprueba despu\303\251s de copiarlo.",
    };
    for (int i = 0; i < 4; i++) tx(x, y + 50 + i * 30, 26, pasos[i], 13, C_DIM, 0);
    if (minero_hay_desbloqueados()) tx(x, y + 180, 24, "Los discos del equipo solo se leen, salvo los que desbloquees con Permitir escribir.", 12, C_AMBAR, 0); else   /* SOMA_421_MINERO */
    tx(x, y + 180, 24, "Los discos del equipo solo se leen: El Minero nunca escribe en ellos.", 12, C_VERDE, 0);
    tx(x, y + 204, 24, "El disco del sistema y el pendrive de SOMA no aparecen.", 12, C_FAINT, 0);
    tx(x, y + 244, 24, "Con el teclado: Tab pasa de la columna a la lista; flechas, Intro (abrir), Retroceso (subir),", 12, C_FAINT, 0);
    tx(x, y + 266, 24, "Mayus+flechas y Ctrl+A (elegir), Ctrl+C, Ctrl+V y Ctrl+N (carpeta nueva en el destino).", 12, C_FAINT, 0);
}

static void pinta_dialogo(int wx, int wy, int ww, int wh)
{
    fb_fill_rect_alpha(wx, wy, ww, wh, 0xA0000000u);
    g_dlg_w = ww - 120 < 460 ? ww - 120 : 460; g_dlg_h = 190; g_dlg_x = wx + (ww - g_dlg_w) / 2; g_dlg_y = wy + (wh - g_dlg_h) / 2;
    fb_fill_rrect_aa(g_dlg_x, g_dlg_y, g_dlg_w, g_dlg_h, 14, 0xFF111827u); fb_stroke_rrect_aa(g_dlg_x, g_dlg_y, g_dlg_w, g_dlg_h, 14, 0xFF334155u);
    zona(g_dlg_x, g_dlg_y, g_dlg_w, g_dlg_h, H_DLG_CAMPO, 0);
    int x = g_dlg_x + 24, y = g_dlg_y + 18, w = g_dlg_w - 48;
    tx(x, y, 28, "Nueva carpeta", 16, C_TXT, 1); y += 40;
    fb_fill_rrect_aa(x, y, w, 32, 8, 0xFF0C1119u); fb_stroke_rrect_aa(x, y, w, 32, 8, 0xFF000000u | C_ACC);
    fb_set_clip(x + 8, y, w - 16, 32);
    tx(x + 10, y, 32, g_dlg_txt, 13, C_TXT, 0);
    fb_fill_rect((uint32_t)(x + 11 + tw(g_dlg_txt, 13, 0)), (uint32_t)(y + 8), 1, 16, C_ACC);
    fb_reset_clip();
    int bw = 110, by = g_dlg_y + g_dlg_h - 50;
    boton(g_dlg_x + g_dlg_w - 24 - bw, by, bw, "Cancelar", 0, H_DLG_NO, 0);
    boton(g_dlg_x + g_dlg_w - 24 - 2 * bw - 10, by, bw, "Crear", g_dlg_txt[0] ? 1 : -1, H_DLG_OK, 0);
}

void minero_gui_render(uint32_t wx, uint32_t wy, uint32_t ww, uint32_t wh, int focused)
{
    (void)focused;
    minero_gui_init();
    recoge();                                                               /* tambien si la ventana no esta delante */
    int x = (int)wx, y = (int)wy, w = (int)ww, h = (int)wh;
    g_nhit = 0;
    fb_fill_rect(wx, wy, ww, wh, C_WIN);
    pinta_lado(x, y, h);
    int cx = x + SIDE + 24, cw = w - SIDE - 48;
    fb_set_clip(x + SIDE, y, w - SIDE, h);
    if (g_borr && g_lugar == L_VOL) pinta_borrados(x, y, w, h, cx, cw); else   /* SOMA_417_MINERO */
    if (g_lugar == L_NADA) pinta_bienvenida(cx, y + 24, cw);
    else {
        /* barra de botones (a la derecha) y migas (lo que quede) */
        int bx = cx + cw, by = y + 16;
        uint64_t b; uint32_t c; int nsel = n_elegidos(&b, &c);
        if (g_lugar == L_VOL) {
            int w1 = boton_w("Copiar"); bx -= w1; boton(bx, by, w1, "Copiar", nsel ? 1 : g_l.err < 0 || g_cargando ? -1 : 0, H_COPIAR, 0); bx -= 8;
            if (aqui_escribe()) { int w9 = boton_w("Cortar"); bx -= w9; boton(bx, by, w9, "Cortar", nsel ? 0 : -1, H_W_CORTAR, 0); bx -= 8; }   /* SOMA_423_MINERO */
            int w5 = boton_w("Crear imagen"); bx -= w5; boton(bx, by, w5, "Crear imagen", minero_imagen_activa() ? -1 : 0, H_IMAGEN, 0); bx -= 8;   /* SOMA_416_MINERO */
            int w6 = boton_w("Borrados"); bx -= w6; boton(bx, by, w6, "Borrados", 0, H_BORRADOS, 0); bx -= 8;   /* SOMA_417_MINERO */
            if (!aqui_escribe()) { int w10 = boton_w("Clonar"); bx -= w10; boton(bx, by, w10, "Clonar", minero_clon_activo() ? -1 : 0, H_K_ABRE, 2); bx -= 8; }   /* SOMA_427_MINERO */
            {   /* SOMA_421_MINERO: escribir aqui (otro disco interno) */
                const struct minero_vol *vv = vol_abierto();
                if (aqui_escribe()) {
                    int puede = (g_clip_n && !igual(g_clip_vol, g_vol)) || g_bclip;
                    int w7 = boton_w("Pegar aqu\303\255"); bx -= w7; boton(bx, by, w7, "Pegar aqu\303\255", puede ? 1 : -1, H_PEGAR, 0); bx -= 8;
                    int w8 = boton_w("Bloquear"); bx -= w8; boton(bx, by, w8, "Bloquear", 0, H_W_BLOQUEA, 0); bx -= 8;
                } else if (vv && vv->tipo == MN_EXT) { int w7 = boton_w("Permitir escribir"); bx -= w7; boton(bx, by, w7, "Permitir escribir", 0, H_W_PERMITIR, 0); bx -= 8; }
                if (!aqui_escribe() && vv && vv->tipo == MN_NTFS) { int w7 = boton_w("Permitir escribir"); bx -= w7; boton(bx, by, w7, "Permitir escribir", 0, H_W_PERMITIR, 0); bx -= 8; }   /* SOMA_429_MINERO */
            }
        } else {
            int w1 = boton_w("Pegar aqu\303\255"); bx -= w1; boton(bx, by, w1, "Pegar aqu\303\255", g_clip_n ? 1 : -1, H_PEGAR, 0); bx -= 8;
            if (g_bclip) boton(bx + 8, by, w1, "Pegar aqu\303\255", 1, H_PEGAR, 0);   /* SOMA_417_MINERO: lo elegido de los borrados */
            int w2 = boton_w("Nueva carpeta"); bx -= w2; boton(bx, by, w2, "Nueva carpeta", 0, H_CARPETA, 0); bx -= 8;
            { const struct fila *fk = 0; for (uint32_t i = 0; i < g_nvis; i++) if (g_l.f[g_vis[i]].sel) fk = &g_l.f[g_vis[i]];   /* SOMA_427_MINERO: una imagen elegida */
              const char *nk = fk ? nombre_de(&g_l, fk) : ""; uint32_t lk = sl(nk);
              if (fk && !fk->carpeta && lk > 4 && nk[lk - 4] == '.' && baja(nk[lk - 3]) == 'i' && baja(nk[lk - 2]) == 'm' && baja(nk[lk - 1]) == 'g') { int w11 = boton_w("Restaurar"); bx -= w11; boton(bx, by, w11, "Restaurar", minero_clon_activo() ? -1 : 0, H_K_ABRE, 1); bx -= 8; } }
        }
        const char *oc = g_ocultos ? "Ocultos: s\303\255" : "Ocultos: no";
        int w3 = boton_w(oc); bx -= w3; boton(bx, by, w3, oc, 0, H_OCULTOS, 0);
        bx -= 8;
        int w4 = boton_w("Arriba"); bx -= w4;
        int raiz = (g_lugar == L_VOL && (g_ruta[0] == 0 || igual(g_ruta, "/"))) || (g_lugar == L_DEST && igual(g_ruta, g_dest_raiz));
        boton(bx, by, w4, "Arriba", raiz ? -1 : 0, H_ARRIBA, 0); bx -= 16;
        pinta_migas(cx, by, bx - cx);
        int ly = y + 56;
        /* datos del volumen y su aviso */
        char l[300]; l[0] = 0;
        if (g_lugar == L_VOL) {
            const struct minero_vol *v = vol_abierto();
            if (v) {
                cat(l, v->tipo ? mn_tipo_nombre(v->tipo) : "?", sizeof l);
                if (v->etiqueta[0]) { cat(l, " \"", sizeof l); cat(l, v->etiqueta, sizeof l); cat(l, "\"", sizeof l); }
                cat(l, "  \302\267  ", sizeof l); tam(l, sizeof l, v->total);
                if (v->libre) { cat(l, " (", sizeof l); tam(l, sizeof l, v->libre); cat(l, " libres)", sizeof l); }
                cat(l, "  \302\267  ", sizeof l); cat(l, v->disco, sizeof l); cat(l, ", ", sizeof l); cat(l, v->driver, sizeof l); cat(l, "  \302\267  solo lectura", sizeof l);
                if (aqui_escribe()) { uint32_t k = sl(l), q = sl("solo lectura"); if (k >= q) l[k - q] = 0; cat(l, "El Minero puede escribir aqu\303\255 (desbloqueado)", sizeof l); }   /* SOMA_421_MINERO */
                tx(cx, ly, 20, l, 11, C_DIM, 0); ly += 20;
                if (v->aviso[0]) { char a[200]; corta(a, sizeof a, v->aviso, 12, 1, cw - 20); fb_fill_circle(cx + 6, ly + 11, 6, C_AMBAR); tx(cx + 18, ly, 22, a, 12, C_AMBAR, 1); ly += 24; }
            }
        } else {
            cat(l, "Destino: aqu\303\255 se puede escribir.", sizeof l);
            tx(cx, ly, 20, l, 11, C_DIM, 0); ly += 20;
        }
        /* lo elegido */
        l[0] = 0;
        if (!g_cargando && g_l.n) {
            num(l, sizeof l, g_nvis); cat(l, g_nvis == 1 ? " elemento" : " elementos", sizeof l);
            if (g_l.vistas > g_l.n) { cat(l, " (se muestran ", sizeof l); num(l, sizeof l, g_l.n); cat(l, " de ", sizeof l); num(l, sizeof l, g_l.vistas); cat(l, ")", sizeof l); }
            if (nsel) { cat(l, "  \302\267  elegidos ", sizeof l); num(l, sizeof l, (uint64_t)nsel); if (b) { cat(l, " (", sizeof l); tam(l, sizeof l, b); cat(l, c ? " y carpetas)" : ")", sizeof l); } }
        }
        tx(cx + cw - tw(l, 11, 0), y + 56, 20, l, 11, C_FAINT, 0);
        pinta_lista(cx - 8, ly + 6, cw + 8, y + h - PIE - ly - 12);
        pinta_pie(cx, y + h - PIE, cw);
    }
    fb_reset_clip();
    if (g_dlg == 5) dlg_clon(x, y, w, h); else                      /* SOMA_427_MINERO */
    if (g_dlg == 3) dlg_escribir(x, y, w, h); else                  /* SOMA_421_MINERO */
    if (g_dlg == 2) dlg_imagen(x, y, w, h); else                    /* SOMA_416_MINERO */
    if (g_dlg) pinta_dialogo(x, y, w, h);
}

/* ---------------------------------------------------------------- recoger lo leido */
static void recoge(void)
{
    if (!g_wlk_ok) return;
    kmutex_lock(&g_wlk);
    if (g_res_listo) {
        lista_libra(&g_l); g_l = g_res; g_res.f = 0; g_res.pool = 0; g_res.n = g_res.cap = g_res.pn = g_res.pcap = 0;
        g_res_listo = 0; g_cargando = 0;
        if (g_res_releido) { g_res_releido = 0; g_buscando = 0; }
        rehaz_vista(); g_ver++;
    }
    kmutex_unlock(&g_wlk);
}
int minero_gui_tick(void)
{
    if (!g_ini) return 0;
    uint32_t v0 = g_ver;
    recoge();
    if (g_lugar == L_VOL && !g_buscando && minero_busca(g_vol) < 0 && !g_cargando) { g_lugar = L_NADA; lista_libra(&g_l); g_nvis = 0; g_ver++; }   /* el disco ya no esta */
    struct minero_estado e; minero_estado(&e);
    int activa = e.estado == MINERO_CONTANDO || e.estado == MINERO_COPIANDO;
    uint64_t ahora = timer_get_uptime_ms();
    if (activa && ahora - g_prog_t >= 250u) { g_prog_t = ahora; g_ver++; }
    {   /* SOMA_417_MINERO: buscar y recuperar borrados */
        static int visto, vista_n; struct minero_rec_estado re; minero_borrados_estado(&re);
        int ra = re.estado == MINERO_CONTANDO || re.estado == MINERO_COPIANDO;
        if (ra && ahora - g_prog_t >= 250u) { g_prog_t = ahora; g_ver++; }
        if (re.estado != visto || (int)re.encontrados != vista_n) {
            int fin = (visto == MINERO_CONTANDO || visto == MINERO_COPIANDO) && !ra;
            visto = re.estado; vista_n = (int)re.encontrados; g_ver++; g_blista_ver++;
            if (fin && re.que == 2 && g_lugar == L_DEST) pide(0, g_lugar, g_vol, g_ruta);
            if (fin && re.que == 2 && aqui_escribe()) pide(0, g_lugar, g_vol, g_ruta);   /* SOMA_421_MINERO */
        }
    }
    {   /* SOMA_427_MINERO: restaurar o clonar; al acabar, los discos pueden haber cambiado */
        struct minero_clon_estado ke; minero_clon_estado(&ke);
        int ka = ke.estado == MINERO_CONTANDO || ke.estado == MINERO_COPIANDO;
        if (ka && ahora - g_prog_t >= 250u) { g_prog_t = ahora; g_ver++; }
        if (ke.estado != g_k_visto) { int fin = (g_k_visto == MINERO_CONTANDO || g_k_visto == MINERO_COPIANDO) && !ka; g_k_visto = ke.estado; g_ver++; if (fin) { g_msg[0] = 0; releer(0); } }
    }
    {   /* SOMA_416_MINERO: la imagen */
        struct minero_img_estado ie; minero_imagen_estado(&ie);
        int ia = ie.estado == MINERO_CONTANDO || ie.estado == MINERO_COPIANDO;
        if (ia && ahora - g_prog_t >= 250u) { g_prog_t = ahora; g_ver++; }
        if (ie.estado != g_img_estado_visto) {
            int fin = (g_img_estado_visto == MINERO_CONTANDO || g_img_estado_visto == MINERO_COPIANDO) && !ia;
            g_img_estado_visto = ie.estado; g_ver++;
            if (fin && g_lugar == L_DEST) pide(0, g_lugar, g_vol, g_ruta);
        }
    }
    if (e.estado != g_estado_visto) {
        int termino = (g_estado_visto == MINERO_CONTANDO || g_estado_visto == MINERO_COPIANDO) && !activa;
        g_estado_visto = e.estado; g_ver++;
        if (termino) { g_msg[0] = 0; if (g_lugar == L_DEST) pide(0, g_lugar, g_vol, g_ruta); }   /* que se vea lo copiado */
        if (termino && aqui_escribe()) pide(0, g_lugar, g_vol, g_ruta);   /* SOMA_421_MINERO */
        if (termino) { char ct[220]; int k = minero_corte(ct, sizeof ct); if (k) { aviso(ct, k == 1 ? 1 : 2); if (g_lugar == L_VOL) pide(0, g_lugar, g_vol, g_ruta); } }   /* SOMA_423_MINERO */
    }
    return g_ver != v0;
}

/* ---------------------------------------------------------------- raton y teclado */
static void elige(int i, int ctrl, int shift)
{
    if (!vis(i)) return;
    if (shift && g_ancla >= 0) {
        if (!ctrl) for (uint32_t k = 0; k < g_nvis; k++) g_l.f[g_vis[k]].sel = 0;
        int a = g_ancla < i ? g_ancla : i, b = g_ancla < i ? i : g_ancla;
        for (int k = a; k <= b; k++) vis(k)->sel = 1;
    } else if (ctrl) { vis(i)->sel = !vis(i)->sel; g_ancla = i; }
    else { for (uint32_t k = 0; k < g_nvis; k++) g_l.f[g_vis[k]].sel = 0; vis(i)->sel = 1; g_ancla = i; }
    g_cur = i;
}
static void a_la_vista(void)
{
    int n = (g_lh - 28) / FILA; if (n < 1) n = 1;
    if (g_cur < g_scroll) g_scroll = g_cur;
    if (g_cur >= g_scroll + n) g_scroll = g_cur - n + 1;
    if (g_scroll < 0) g_scroll = 0;
}
static void crea_carpeta(void)
{
    if (!g_dlg_txt[0]) return;
    char seg[MN_NOMBRE]; (void)mn_nombre_seguro(g_dlg_txt, seg, sizeof seg);
    char t[MN_RUTA]; cpy(t, g_ruta, sizeof t); if (t[sl(t) - 1] != '/') cat(t, "/", sizeof t); cat(t, seg, sizeof t);
    int r = unid_mkdir(t, 0);
    g_dlg = 0;
    if (r == 0) { aviso("Carpeta creada.", 1); abre_lugar(L_DEST, 0, t); }
    else aviso(r == EXFAT_E_EXIST ? "Ya hay algo con ese nombre." : "No se pudo crear la carpeta.", 2);
}

int minero_gui_click(int32_t mx, int32_t my, uint32_t wx, uint32_t wy, uint32_t ww, uint32_t wh)
{
    (void)wx; (void)wy; (void)ww; (void)wh;
    minero_gui_init();
    g_ver++;
    const struct hit *t = busca_hit(mx, my);
    if (g_dlg == 5) { if (!t || t->tipo == H_K_NO) g_dlg = 0; else if (t->tipo == H_K_DEST) { g_k_sel = t->val; g_k_txt[0] = 0; } else if (t->tipo == H_K_OK) k_empieza(); return 1; }   /* SOMA_427_MINERO */
    if (g_dlg == 3) { if (!t || t->tipo == H_W_NO) g_dlg = 0; else if (t->tipo == H_W_OK) permitir(); return 1; }   /* SOMA_421_MINERO */
    if (g_dlg == 2) {                                                   /* SOMA_416_MINERO: el dialogo de la imagen */
        if (!t || t->tipo == H_IMG_NO) g_dlg = 0;
        else if (t->tipo == H_IMG_DEST) g_img_dest = t->val;
        else if (t->tipo == H_IMG_TODO) g_img_todo = !g_img_todo;
        else if (t->tipo == H_IMG_OK) img_empieza();
        return 1;
    }
    if (t && (t->tipo == H_VOL || t->tipo == H_DEST)) g_borr = 0;      /* SOMA_417_MINERO */
    if (t && t->tipo == H_B_FIRMAS) {                                   /* SOMA_418_MINERO: buscar por firmas en este volumen */
        char err[300];
        if (minero_firmas_busca(g_vol, "", err, sizeof err)) { char m2[340]; cpy(m2, "No se puede buscar por firmas: ", sizeof m2); cat(m2, err, sizeof m2); aviso(m2, 2); }
        else { g_bfiltro[0] = 0; g_blista_ver++; if (g_bsel) kfree(g_bsel); g_bsel = 0; g_bsel_n = 0; g_msg[0] = 0; }
        return 1;
    }
    if (t && t->tipo == H_B_FIRMAS_LIBRE) {                             /* SOMA_425_MINERO: por firmas, solo en lo libre */
        char err[300];
        if (minero_firmas_libre(g_vol, "", err, sizeof err)) { char m2[340]; cpy(m2, "No se puede buscar en lo libre: ", sizeof m2); cat(m2, err, sizeof m2); aviso(m2, 2); }
        else { g_bfiltro[0] = 0; g_blista_ver++; if (g_bsel) kfree(g_bsel); g_bsel = 0; g_bsel_n = 0; g_msg[0] = 0; }
        return 1;
    }
    if (t && t->tipo >= H_BORRADOS && t->tipo <= H_B_BUSCAR && borr_clic(t)) return 1;
    if (t && t->tipo == H_IMAGEN) { if (vol_abierto()) { g_dlg = 2; g_img_todo = 0; } return 1; }
    if (t && t->tipo == H_IMG_PARAR) { minero_imagen_cancela(); aviso("Parando la imagen: el mapa guarda por donde iba; pidela otra vez al mismo sitio para seguir.", 0); return 1; }
    if (t && t->tipo == H_IMG_VER) {
        struct minero_img_estado e; minero_imagen_estado(&e);
        char d[MN_RUTA]; cpy(d, e.img, sizeof d); { uint32_t k = sl(d); while (k > 1 && d[k - 1] != '/') k--; if (k > 1) k--; d[k] = 0; }
        char rutas[6][48]; int nd = minero_destinos(rutas, 0, 6);
        for (int i = 0; i < nd; i++) { uint32_t n = sl(rutas[i]); int ok = 1; for (uint32_t k = 0; k < n; k++) if (d[k] != rutas[i][k]) ok = 0;
            if (ok && (d[n] == 0 || d[n] == '/')) { cpy(g_dest_raiz, rutas[i], sizeof g_dest_raiz); abre_lugar(L_DEST, 0, d); break; } }
        return 1;
    }
    if (g_dlg) {
        if (!t || (t->tipo != H_DLG_OK && t->tipo != H_DLG_NO && t->tipo != H_DLG_CAMPO)) { g_dlg = 0; return 1; }
        if (t->tipo == H_DLG_NO) g_dlg = 0;
        else if (t->tipo == H_DLG_OK) crea_carpeta();
        return 1;
    }
    if (!t) return 1;
    int ctrl = keyboard_ctrl_held(), shift = keyboard_shift_held();
    switch (t->tipo) {
    case H_VOL: { const struct minero_vol *v = minero_vol(t->val); if (v) { g_msg[0] = 0; abre_lugar(L_VOL, v->id, "/"); g_lado_i = t->val; g_foco_lado = 0; } break; }
    case H_DEST: {
        char rutas[6][48]; int nd = minero_destinos(rutas, 0, 6);
        if (t->val < nd) { cpy(g_dest_raiz, rutas[t->val], sizeof g_dest_raiz); if (!g_clip_n) g_msg[0] = 0; abre_lugar(L_DEST, 0, rutas[t->val]); }
        break;
    }
    case H_RELEER: g_msg[0] = 0; releer(1); break;
    case H_MIGA: {
        char r[MN_RUTA];
        if (g_lugar == L_VOL) cpy(r, "/", sizeof r); else cpy(r, g_dest_raiz, sizeof r);
        if (t->val >= 0) {
            const char *p = g_lugar == L_DEST ? g_ruta + sl(g_dest_raiz) : g_ruta; int k = -1;
            while (*p) {
                while (*p == '/') p++;
                if (!*p) break;
                const char *q = p; while (*q && *q != '/') q++;
                k++;
                if (sl(r) > 1 || g_lugar == L_DEST) cat(r, "/", sizeof r);
                uint32_t n = sl(r); for (const char *z = p; z < q && n + 1 < sizeof r; z++) r[n++] = *z;
                r[n] = 0;
                if (k == t->val) break;
                p = q;
            }
        }
        if (!igual(r, g_ruta)) abre_lugar(g_lugar, g_vol, r);
        break;
    }
    case H_ARRIBA: sube(); break;
    case H_COPIAR: copiar(); break;
    case H_PEGAR: pegar(); break;
    case H_CARPETA: g_dlg = 1; g_dlg_txt[0] = 0; break;
    case H_OCULTOS: g_ocultos = !g_ocultos; rehaz_vista(); break;
    case H_CANCELAR: minero_cancela(); aviso("Cancelando: se para al terminar el archivo que est\303\241 copiando (no deja nada a medias).", 0); break;
    case H_IR_DESTINO: {
        struct minero_estado e; minero_estado(&e);
        if (ver_interno(e.destino)) break;                              /* SOMA_421_MINERO */
        char rutas[6][48]; int nd = minero_destinos(rutas, 0, 6);
        for (int i = 0; i < nd; i++) { uint32_t n = sl(rutas[i]); int ok = 1; for (uint32_t k = 0; k < n; k++) if (e.destino[k] != rutas[i][k]) ok = 0;
            if (ok && (e.destino[n] == 0 || e.destino[n] == '/')) { cpy(g_dest_raiz, rutas[i], sizeof g_dest_raiz); abre_lugar(L_DEST, 0, e.destino); break; } }
        break;
    }
    case H_W_CORTAR: cortar(); break;                                    /* SOMA_423_MINERO */
    case H_K_ABRE: if (!minero_clon_activo()) k_abre(t->val); break;      /* SOMA_427_MINERO */
    case H_K_PARAR: minero_clon_cancela(); break;
    case H_W_PERMITIR: permitir_pregunta(); break;                       /* SOMA_421_MINERO */
    case H_W_BLOQUEA: { char err[120]; int v = minero_busca(g_vol); if (v >= 0 && !minero_desbloquea(v, 0, err, sizeof err)) aviso("Bloqueado otra vez: este disco solo se lee.", 1); break; }   /* SOMA_421_MINERO */
    case H_LIMPIA_CLIP: g_clip_n = 0; g_msg[0] = 0; break;
    case H_BARRA: {
        int n = (g_lh - 28) / FILA, maxs = (int)g_nvis - n; if (maxs < 0) maxs = 0;
        g_scroll = (my - (g_ly + 28)) * (maxs + 1) / (g_lh - 28 > 1 ? g_lh - 28 : 1);
        break;
    }
    case H_FILA: {
        uint64_t ahora = timer_get_uptime_ms();
        int doble = t->val == g_clic_i && ahora - g_clic_t < 450u && !ctrl && !shift;
        g_clic_t = ahora; g_clic_i = t->val;
        if (doble) { const struct fila *f = vis(t->val); if (f && f->carpeta) { entra(f); g_clic_i = -1; } break; }
        elige(t->val, ctrl, shift);
        break;
    }
    }
    return 1;
}
int minero_gui_mouse(int32_t mx, int32_t my, uint32_t wx, uint32_t wy, uint32_t ww, uint32_t wh, int wheel, int held, int rclick)
{
    (void)wx; (void)wy; (void)ww; (void)wh; (void)held; (void)rclick;
    if (!g_ini || g_dlg) return 0;
    int r = 0;
    int dentro = mx >= g_lx && mx < g_lx + g_lw && my >= g_ly && my < g_ly + g_lh;
    if (wheel && dentro) { g_scroll -= rueda_filas(wheel, 3); if (g_scroll < 0) g_scroll = 0; r = 1; }
    int h = -1;
    if (dentro) { const struct hit *t = busca_hit(mx, my); if (t && t->tipo == H_FILA) h = t->val; }
    if (h != g_hover) { g_hover = h; r = 1; }
    if (r) g_ver++;
    return r;
}
int minero_gui_key(char ch)
{
    int c = (uint8_t)ch, ctrl = keyboard_ctrl_held(), shift = keyboard_shift_held();
    minero_gui_init();
    g_ver++;
    if (g_dlg == 5) {                                                   /* SOMA_427_MINERO: flechas eligen, se escribe el nombre, Intro */
        uint32_t n = sl(g_k_txt);
        if (c == 27) g_dlg = 0;
        else if (c == 13 || c == 10) k_empieza();
        else if ((c == 16 || c == 14) && g_k_n) {
            int i = g_k_sel < 0 ? (c == 14 ? g_k_n - 1 : 0) : g_k_sel;
            for (int k = 0; k < g_k_n; k++) { i = (i + (c == 14 ? 1 : g_k_n - 1)) % g_k_n; if (g_k[i].cabe) { g_k_sel = i; g_k_txt[0] = 0; break; } }
        }
        else if (c == 8 || c == 127) { if (n) g_k_txt[n - 1] = 0; }
        else if (c > 32 && c < 127 && n + 1 < sizeof g_k_txt) { g_k_txt[n] = ch; g_k_txt[n + 1] = 0; }
        return 1;
    }
    if (g_dlg == 3) { if (c == 27) g_dlg = 0; else if (c == 13 || c == 10) permitir(); return 1; }   /* SOMA_421_MINERO */
    if (g_dlg == 2) {                                                   /* SOMA_416_MINERO: flechas eligen el destino, Intro la hace */
        char rutas[6][48]; int nd = minero_destinos(rutas, 0, 6);
        if (c == 27) g_dlg = 0;
        else if ((c == 13 || c == 10) && nd) img_empieza();
        else if (c == 16 && nd) g_img_dest = (g_img_dest + nd - 1) % nd;
        else if (c == 14 && nd) g_img_dest = (g_img_dest + 1) % nd;
        else if (c == ' ') g_img_todo = !g_img_todo;
        return 1;
    }
    if (g_borr && g_lugar == L_VOL && !g_dlg && !g_foco_lado && c != 9 && borr_tecla(c, ctrl, shift)) return 1;   /* SOMA_417_MINERO */
    if (ctrl && c == 9 && g_lugar == L_VOL && !minero_imagen_activa()) { g_dlg = 2; g_img_todo = 0; return 1; }   /* Ctrl+I (llega como Tab) */
    if (g_dlg) {
        uint32_t n = sl(g_dlg_txt);
        if (c == 27) g_dlg = 0;
        else if (c == 13 || c == 10) crea_carpeta();
        else if (c == 8 || c == 127) { while (n > 0 && ((uint8_t)g_dlg_txt[n - 1] & 0xC0u) == 0x80u) n--; if (n) n--; g_dlg_txt[n] = 0; }
        else if (c >= 32 && n + 2 < sizeof g_dlg_txt) { g_dlg_txt[n] = ch; g_dlg_txt[n + 1] = 0; }
        return 1;
    }
    if (c == 9) { g_foco_lado = !g_foco_lado; return 1; }
    if (g_foco_lado) {                                                         /* arriba/abajo por discos y destinos; Intro abre */
        char rutas[6][48]; int nv = n_vols(), nd = minero_destinos(rutas, 0, 6), tot = nv + nd;
        if (c == 27) { g_foco_lado = 0; return 1; }
        if (!tot) return 1;
        if (g_lado_i >= tot) g_lado_i = tot - 1;
        if (c == 16) g_lado_i = (g_lado_i + tot - 1) % tot;
        else if (c == 14) g_lado_i = (g_lado_i + 1) % tot;
        else if (c == 13 || c == 10 || c == 6) {
            if (g_lado_i < nv) { const struct minero_vol *v = minero_vol(g_lado_i); if (v) { g_msg[0] = 0; abre_lugar(L_VOL, v->id, "/"); } }
            else { cpy(g_dest_raiz, rutas[g_lado_i - nv], sizeof g_dest_raiz); if (!g_clip_n) g_msg[0] = 0; abre_lugar(L_DEST, 0, g_dest_raiz); }
            g_foco_lado = 0;
        }
        return 1;
    }
    if (c == 27) {
        if (n_elegidos(0, 0)) { for (uint32_t k = 0; k < g_nvis; k++) g_l.f[g_vis[k]].sel = 0; return 1; }
        if (g_msg[0]) { g_msg[0] = 0; return 1; }
        return 0;
    }
    if (g_lugar == L_NADA || g_cargando) return 1;
    /* Ctrl+letra llega como su codigo de control: Ctrl+N = 14 (como la flecha abajo), Ctrl+A = 1 (como Inicio) */
    if (ctrl && (c == 14 || c == 'n' || c == 'N')) { if (g_lugar == L_DEST) { g_dlg = 1; g_dlg_txt[0] = 0; } return 1; }
    if (ctrl && (c == 1 || c == 'a' || c == 'A')) { for (uint32_t k = 0; k < g_nvis; k++) g_l.f[g_vis[k]].sel = 1; return 1; }
    if ((c == 1 || c == 5 || c == 28 || c == 29) && g_nvis) {                 /* Inicio, Fin, RePag, AvPag */
        int pag = (g_lh - 28) / FILA - 1; if (pag < 1) pag = 1;
        int i = c == 1 ? 0 : c == 5 ? (int)g_nvis - 1 : g_cur + (c == 28 ? -pag : pag);
        if (i < 0) i = 0;
        if (i >= (int)g_nvis) i = (int)g_nvis - 1;
        if (shift) { if (g_ancla < 0) g_ancla = g_cur < 0 ? i : g_cur; elige(i, 0, 1); } else elige(i, 0, 0);
        a_la_vista(); return 1;
    }
    if (c == 16 || c == 14) {                                                  /* arriba / abajo */
        int i = g_cur < 0 ? 0 : g_cur + (c == 14 ? 1 : -1);
        if (i < 0) i = 0;
        if (i >= (int)g_nvis) i = (int)g_nvis - 1;
        if (i >= 0) { if (shift) { if (g_ancla < 0) g_ancla = g_cur < 0 ? i : g_cur; elige(i, 0, 1); } else elige(i, 0, 0); a_la_vista(); }
        return 1;
    }
    if (c == 13 || c == 10 || c == 6) { entra(vis(g_cur)); return 1; }
    if (c == 8 || c == 2) { sube(); return 1; }
    if (c == ' ') { if (vis(g_cur)) { vis(g_cur)->sel = !vis(g_cur)->sel; g_ancla = g_cur; } return 1; }
    if (ctrl && (c == 24 || c == 'x' || c == 'X')) { minero_gui_clip_op(CLIP_OP_CUT); return 1; }   /* SOMA_423_MINERO */
    if (ctrl && (c == 'c' || c == 'C')) { copiar(); return 1; }
    if (ctrl && (c == 'v' || c == 'V')) { pegar(); return 1; }
    if (c > 32 && c < 127 && !ctrl) {                                          /* salta al siguiente que empieza por esa letra */
        for (uint32_t k = 1; k <= g_nvis; k++) {
            int i = (int)(((uint32_t)(g_cur < 0 ? -1 : g_cur) + k) % g_nvis);
            if (baja((uint8_t)nombre_de(&g_l, vis(i))[0]) == baja(c)) { elige(i, 0, 0); a_la_vista(); break; }
        }
        return 1;
    }
    return 1;
}
