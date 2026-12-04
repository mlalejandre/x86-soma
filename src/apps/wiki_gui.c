/* SOMA_438_WIKIPEDIA: la ventana Wikipedia. Arriba: el buscador (con sugerencias por titulo mientras se escribe), Inicio,
 * Preguntar a la IA y Biblioteca. En medio: el articulo (Markdown con sus imagenes, que van apareciendo). La Biblioteca: que
 * Wikipedia hay, comprobar si Kiwix tiene una mas nueva y descargar (mini, sin imagenes o completa) con su progreso. */
#include "wiki_gui.h"
#include "wiki.h"
#include "fb.h"
#include "web_font.h"
#include "gui_font.h"
#include "chat_md.h"
#include "mem.h"
#include "idt.h"
#include "thread.h"
#include "textfield.h"
#include "clipboard.h"

#define C_WIN   0x00F8FAFC
#define C_BAR   0x00FFFFFF
#define C_TXT   0x00111827
#define C_DIM   0x006B7280
#define C_FAINT 0x009CA3AF
#define C_LINE  0x00E5E7EB
#define C_ACC   0x003366CC
#define C_IA    0x007C3AED
#define C_VERDE 0x00059669
#define C_ROJO  0x00DC2626

int keyboard_last_mods(void);
static int g_ini, g_biblio, g_preg_modo, g_sug_on, g_sug_sel = -1, g_scroll;
static uint32_t g_ver = 1, g_visto;
static char g_q[200], g_p[400]; static struct tfield g_tq, g_tp;
static char g_sug[10][128]; static int g_nsug;
static char *g_resp; static volatile int g_resp_listo, g_preg_hilo; static char g_preg_txt[400];

static int s_len(const char *s) { int n = 0; while (s && s[n]) n++; return n; }
static int s_cmp(const char *a, const char *b) { while (*a && *a == *b) { a++; b++; } return (unsigned char)*a - (unsigned char)*b; }
static void s_cpy(char *d, const char *s, int max) { int i = 0; while (s && s[i] && i + 1 < max) { d[i] = s[i]; i++; } d[i] = 0; }
static void s_cat(char *d, const char *s, int max) { int i = s_len(d), j = 0; while (s && s[j] && i + 1 < max) d[i++] = s[j++]; d[i] = 0; }
static void s_num(char *d, uint64_t v, int max) { char b[24]; int k = 0; do { b[k++] = (char)('0' + v % 10); v /= 10; } while (v && k < 23); while (k) { char c[2] = { b[--k], 0 }; s_cat(d, c, max); } }
static int g_wf = -1;
static int has_wf(void) { if (g_wf < 0) g_wf = wf_init() ? 1 : 0; return g_wf; }
static int tw(const char *s, int px, int bold) { return has_wf() ? wf_width(s, (uint32_t)s_len(s), px, bold ? WF_BOLD : 0) : s_len(s) * 8; }
static void tx(int32_t x, int32_t top, int32_t h, const char *s, int px, uint32_t col, int bold)
{
    int n = s_len(s); if (n <= 0) return;
    if (has_wf()) { int p = wf_ui_px(px); wf_draw(x, top + (h + (p * 72) / 100) / 2, s, (uint32_t)n, px, col, bold ? WF_BOLD : 0, 255); return; }
    font_draw_string((uint32_t)x, (uint32_t)(top + (h - 10) / 2), s, col, 1);
}
static void txc(int x, int w, int top, int h, const char *s, int px, uint32_t col, int bold) { tx(x + (w - tw(s, px, bold)) / 2, top, h, s, px, col, bold); }
static void boton(int x, int y, int w, int h, const char *s, int estilo)          /* 1 azul, 2 violeta, 0 normal, -1 apagado */
{
    uint32_t bg = estilo == 1 ? 0xFF3366CCu : estilo == 2 ? 0xFF7C3AEDu : estilo < 0 ? 0xFFF3F4F6u : 0xFFFFFFFFu;
    fb_fill_rrect_aa(x, y, w, h, 8, bg);
    if (estilo == 0 || estilo < 0) fb_stroke_rrect_aa(x, y, w, h, 8, 0xFFD1D5DBu);
    txc(x, w, y, h, s, 12, estilo > 0 ? 0x00FFFFFF : estilo < 0 ? C_FAINT : C_TXT, 1);
}

/* ---------------------------------------------------------------- el articulo (maquetador del chat, tema claro de enciclopedia) */
#define RM_OPS  24000
#define RM_POOL (640u * 1024u)
#define RM_ZON  600
static struct md_op *rm_ops; static char *rm_pool; static struct md_zone *rm_z; static void *rm_scr; static int rm_ok = -1;
static struct md_out rm_o; static uint32_t rm_ver = 0xFFFFFFFFu; static int rm_w;
static int rm_fl(int fl) { return fl | WF_RAW | ((fl & WF_MONO) ? 0 : WF_LIB); }
static int rm_mw(const char *s, int n, int px, int fl, void *u) { (void)u; return wf_width(s, (uint32_t)n, px, rm_fl(fl)); }
static int rm_ma(int px, void *u) { (void)u; return wf_ascent(px); }
static int rm_md(int px, void *u) { (void)u; return wf_descent(px); }
static int img_n(const char *s, int n)
{
    if (n < 6 || s[0] != 'z' || s[1] != 'i' || s[2] != 'm' || s[3] != 'g' || s[4] != ':') return -1;
    int k = 0; for (int i = 5; i < n && s[i] >= '0' && s[i] <= '9'; i++) k = k * 10 + (s[i] - '0');
    return k;
}
static int rm_mi(const char *s, int n, int *w, int *h, void *u)        /* con wiki_bloquea (lo llama md_layout desde rm_maqueta) */
{
    (void)u; int k = img_n(s, n);
    const struct wiki_art *a = wiki_articulo();
    if (k < 0 || k >= a->nimg) return -1;
    const struct wiki_img *im = &a->img[k];
    if (im->estado == 1 && im->w > 0) { *w = im->w; *h = im->h; if (*w > rm_w) { *h = *h * rm_w / *w; *w = rm_w; } return 0; }
    if (im->estado < 0) return -1;
    *w = 320; *h = 180; return 1;
}
static const struct md_metrics RM_MET = { rm_mw, rm_ma, rm_md, rm_mi, 0 };
static const struct md_theme RM_TEMA = {
    0x00202122u, 0x0054595Du, 0x00000000u, 0x003366CCu, 0x00EAECF0u,
    0x00F8F9FAu, 0x00F8F9FAu, 0x00EAECF0u, 0x00202122u, 0x00EAECF0u, 0x00B32424u, 0x00A2A9B1u, 0x00FEF6E7u,
    0x00F8F9FAu, 0x00FFFFFFu, 0x00A2A9B1u,
    0x00D73A49u, 0x00032F62u, 0x00005CC5u, 0x006A737Du, 0x006F42C1u, 0x00E36209u, 0x00B32424u };
static int rm_mem(void)
{
    if (rm_ok >= 0) return rm_ok;
    rm_ok = 0;
    if (!has_wf()) return 0;
    rm_ops = (struct md_op *)kmalloc(RM_OPS * sizeof(struct md_op)); rm_pool = (char *)kmalloc(RM_POOL);
    rm_z = (struct md_zone *)kmalloc(RM_ZON * sizeof(struct md_zone)); rm_scr = kmalloc(MD_SCRATCH);
    if (rm_ops && rm_pool && rm_z && rm_scr) { rm_ok = 1; return 1; }
    return 0;
}
static int rm_maqueta(int w)                                      /* con wiki_bloquea */
{
    const struct wiki_art *a = wiki_articulo();
    if (!rm_mem() || !a->md) return 0;
    if (a->ver == rm_ver && w == rm_w) return 1;
    rm_w = w;
    rm_o.ops = rm_ops; rm_o.cap = RM_OPS; rm_o.pool = rm_pool; rm_o.poolcap = RM_POOL; rm_o.z = rm_z; rm_o.zcap = RM_ZON;
    md_layout(a->md, a->mdn, w, 15, &RM_MET, &RM_TEMA, &rm_o, rm_scr);
    rm_ver = a->ver;
    return 1;
}
static void rm_pinta(int ox, int oy, int y0, int y1)              /* con wiki_bloquea */
{
    const struct wiki_art *a = wiki_articulo();
    for (int i = 0; i < rm_o.nops; i++) {
        const struct md_op *p = &rm_o.ops[i];
        switch (p->type) {
        case MD_TEXT: { int y = oy + p->y; if (y + p->px < y0 || y - p->px > y1) break; wf_draw(ox + p->x, y, rm_o.pool + p->s, p->n, p->px, p->rgb & 0xFFFFFF, rm_fl(p->fl), 255); break; }
        case MD_RECT: { if (oy + p->y > y1 || oy + p->y + p->h < y0) break; uint32_t al = p->rgb >> 24; if (!al) al = 255; fb_fill_rrect_aa(ox + p->x, oy + p->y, p->w, p->h, p->px, (al << 24) | (p->rgb & 0xFFFFFF)); break; }
        case MD_STROKE: if (oy + p->y > y1 || oy + p->y + p->h < y0) break; fb_stroke_rrect_aa(ox + p->x, oy + p->y, p->w, p->h, p->px, 0xFF000000u | p->rgb); break;
        case MD_LINE: { int ya = oy + p->y / 16, yb = oy + (p->y + p->h) / 16; if ((ya < y0 && yb < y0) || (ya > y1 && yb > y1)) break; uint32_t al = p->rgb >> 24; if (!al) al = 255;
            fb_line_aa(ox * 16 + p->x, oy * 16 + p->y, ox * 16 + p->x + p->w, oy * 16 + p->y + p->h, p->px, (al << 24) | (p->rgb & 0xFFFFFF)); break; }
        case MD_IMG: {
            int x = ox + p->x, y = oy + p->y; if (y > y1 || y + p->h < y0) break;
            int k = img_n(rm_o.pool + p->s, (int)p->n);
            if (k >= 0 && k < a->nimg && a->img[k].estado == 1 && a->img[k].px) fb_blit_scale(x, y, p->w, p->h, a->img[k].px, a->img[k].w, a->img[k].h, a->img[k].w);
            else { fb_fill_rrect_aa(x, y, p->w, p->h, 8, 0xFFF1F3F5u); txc(x, p->w, y, p->h, "imagen\342\200\246", 11, C_FAINT, 0); }
            break; }
        default: break;
        }
    }
}

/* ---------------------------------------------------------------- geometria */
struct lay { int x, y, w, h, bar_h, qx, qw, cx, cy, cw, ch; };
static void lay(struct lay *L, uint32_t x, uint32_t y, uint32_t w, uint32_t h)
{
    L->x = (int)x; L->y = (int)y; L->w = (int)w; L->h = (int)h; L->bar_h = g_preg_modo ? 104 : 60;
    L->qx = L->x + 160; L->qw = L->w - 160 - 3 * 126 - 20; if (L->qw > 520) L->qw = 520;
    L->cy = L->y + L->bar_h; L->ch = L->h - L->bar_h; L->cw = L->w > 980 ? 860 : L->w - 48; L->cx = L->x + (L->w - L->cw) / 2;
}

/* ---------------------------------------------------------------- estado */
void wiki_gui_init(void)
{
    if (!g_ini) { g_ini = 1; tf_init(&g_tq, g_q, sizeof g_q, 0); tf_init(&g_tp, g_p, sizeof g_p, 0); }
    wiki_inicia();
    struct wiki_estado e; wiki_estado(&e);
    if (!e.abierta) g_biblio = 1;
    if (e.abierta && !wiki_articulo()->md && !e.cargando) wiki_abre_principal();
    if (!e.nofertas && !e.comprobando) wiki_comprueba();
}
uint32_t wiki_gui_version(void) { struct wiki_estado e; wiki_estado(&e); return g_ver * 31u + e.ver; }
int wiki_gui_tick(void)
{
    struct wiki_estado e; wiki_estado(&e);
    uint32_t x = e.ver + (uint32_t)g_resp_listo * 7u + ((e.cargando || e.bajando || e.comprobando || g_preg_hilo) ? (uint32_t)(timer_get_uptime_ms() / 400) : 0);
    if (x != g_visto) { g_visto = x; return 1; }
    return 0;
}
static void hilo_preg(void *arg)
{
    (void)arg;
    char *r = (char *)kmalloc(6000);
    if (r) { wiki_pregunta(g_preg_txt, r, 6000); if (g_resp) kfree(g_resp); g_resp = r; }
    g_resp_listo++; g_preg_hilo = 0;
}
static void pregunta(void)
{
    if (!g_p[0] || g_preg_hilo) return;
    s_cpy(g_preg_txt, g_p, sizeof g_preg_txt);
    const struct wiki_art *a = wiki_articulo();
    /* sin tema claro, la pregunta va sobre el articulo abierto */
    if (a->titulo[0] && s_len(g_p) < 60) { char t[400]; t[0] = 0; s_cat(t, g_p, sizeof t); s_cat(t, " (", sizeof t); s_cat(t, a->titulo, sizeof t); s_cat(t, ")", sizeof t); s_cpy(g_preg_txt, t, sizeof g_preg_txt); }
    g_preg_hilo = 1;
    if (g_resp) { kfree(g_resp); g_resp = 0; }
    if (!thread_create("wiki-ia", hilo_preg, 0)) g_preg_hilo = 0;
}
static void sugerencias(void)
{
    g_nsug = g_q[0] ? wiki_busca(g_q, g_sug, 8) : 0;
    g_sug_on = g_nsug > 0; g_sug_sel = -1;
}
static void abre(const char *t) { wiki_abre(t); g_sug_on = 0; g_biblio = 0; g_scroll = 0; }

/* ---------------------------------------------------------------- pintar */
static void pinta_biblioteca(const struct lay *L, const struct wiki_estado *e)
{
    int x = L->cx, y = L->cy + 24, w = L->cw;
    tx(x, y, 30, "Wikipedia sin conexi\303\263n", 22, C_TXT, 1); y += 36;
    tx(x, y, 20, "La Wikipedia en espa\303\261ol entera en tu disco, de Kiwix (se rehace cada mes). Funciona sin internet, tambi\303\251n para la IA.", 12, C_DIM, 0); y += 30;
    if (e->abierta) {
        char t[200]; t[0] = 0; s_cat(t, "Tienes: ", sizeof t); s_cat(t, e->titulo, sizeof t); if (e->fecha[0]) { s_cat(t, " (", sizeof t); s_cat(t, e->fecha, sizeof t); s_cat(t, ")", sizeof t); }
        s_cat(t, " \302\267 ", sizeof t); s_num(t, e->articulos, sizeof t); s_cat(t, " entradas \302\267 ", sizeof t);
        if (e->tam >= (1ull << 30)) { s_num(t, e->tam >> 30, sizeof t); s_cat(t, " GiB", sizeof t); } else if (e->tam >= (1u << 20)) { s_num(t, e->tam >> 20, sizeof t); s_cat(t, " MiB", sizeof t); } else { s_num(t, e->tam >> 10, sizeof t); s_cat(t, " KiB", sizeof t); }
        fb_fill_rrect_aa(x, y, w, 40, 10, 0xFFECFDF5u); tx(x + 14, y, 40, t, 12, C_VERDE, 1); y += 52;
    }
    static const char *const NOM[3] = { "Mini", "Sin im\303\241genes", "Completa, con im\303\241genes" };
    static const char *const DES[3] = { "La introducci\303\263n de cada art\303\255culo. Ideal para pendrives peque\303\261os.", "Todos los art\303\255culos enteros, sin fotos.", "Todos los art\303\255culos con sus fotos y mapas, como en la web." };
    int cw = (w - 24) / 3;
    for (int k = 0; k < 3; k++) {
        int cx = x + k * (cw + 12), cy = y;
        fb_fill_rrect_aa(cx, cy, cw, 170, 12, 0xFFFFFFFFu); fb_stroke_rrect_aa(cx, cy, cw, 170, 12, 0xFFE5E7EBu);
        tx(cx + 14, cy + 12, 24, NOM[k], 15, C_TXT, 1);
        const struct wmd_var *v = &e->ofertas[k];
        char t[64]; t[0] = 0;
        if (v->nombre[0]) { s_cat(t, v->tam[0] ? v->tam : "?", sizeof t); s_cat(t, "B \302\267 ", sizeof t); s_cat(t, v->fecha, sizeof t); }
        else s_cat(t, e->comprobando ? "consultando\342\200\246" : "no disponible", sizeof t);
        tx(cx + 14, cy + 38, 20, t, 12, C_ACC, 1);
        /* descripcion en dos lineas */
        { char d1[120]; s_cpy(d1, DES[k], sizeof d1); int n = s_len(d1), corte = n; while (corte > 0 && tw(d1, 11, 0) > cw - 28) { corte--; while (corte > 0 && d1[corte] != ' ') corte--; d1[corte] = 0; }
          tx(cx + 14, cy + 62, 18, d1, 11, C_DIM, 0); if (corte < n) tx(cx + 14, cy + 80, 18, DES[k] + corte + 1, 11, C_DIM, 0); }
        int baja = e->bajando && v->nombre[0] && !s_cmp(e->bajando_nombre, v->nombre);
        int ya = e->abierta && v->nombre[0] && !s_cmp(e->archivo, v->nombre);
        boton(cx + 14, cy + 120, cw - 28, 34, baja ? "Pausar" : ya ? "Instalada" : (e->abierta && e->fecha[0] && v->nombre[0] && s_cmp(v->fecha, e->fecha) > 0) ? "Actualizar" : "Descargar", v->nombre[0] && !ya && (!e->bajando || baja) ? 1 : -1);
    }
    y += 186;
    if (e->bajando || e->bajado) {
        uint64_t tot = e->total ? e->total : 1; int pr = (int)((e->bajado * 1000u) / tot); if (pr > 1000) pr = 1000;
        fb_fill_rrect_aa(x, y, w, 8, 4, 0xFFE5E7EBu); fb_fill_rrect_aa(x, y, w * pr / 1000 < 8 ? 8 : w * pr / 1000, 8, 4, 0xFF3366CCu);
        char t[160]; t[0] = 0; s_cat(t, e->bajando_nombre, sizeof t); s_cat(t, ": ", sizeof t); s_num(t, e->bajado >> 20, sizeof t); s_cat(t, " de ~", sizeof t); s_num(t, e->total >> 20, sizeof t); s_cat(t, " MiB", sizeof t);
        tx(x, y + 12, 22, t, 11, C_DIM, 0); y += 40;
    }
    if (!e->abierta && e->zim_aviso[0]) { tx(x, y, 22, e->zim_aviso, 12, C_ROJO, 0); y += 28; }   /* SOMA_494_WIKI_PENDRIVE */
    if (e->msg[0]) { tx(x, y, 22, e->msg, 12, C_TXT, 0); y += 28; }
    boton(x, y, 190, 34, e->comprobando ? "Consultando\342\200\246" : "Comprobar versiones", e->comprobando ? -1 : 0); y += 50;
    tx(x, y, 20, "Tambi\303\251n puedes copiar un archivo .zim de Kiwix (wikipedia_es_\342\200\246) en la carpeta Wikipedia de tu disco.", 11, C_FAINT, 0);
}
void wiki_gui_render(uint32_t x, uint32_t y, uint32_t w, uint32_t h, int focused)
{
    (void)focused;
    if (!g_ini) wiki_gui_init();
    struct lay L; lay(&L, x, y, w, h);
    struct wiki_estado e; wiki_estado(&e);
    fb_fill_rect(x, y, w, h, C_WIN);
    /* barra */
    fb_fill_rect(x, y, w, (uint32_t)L.bar_h, C_BAR); fb_fill_rect(x, y + (uint32_t)L.bar_h - 1, w, 1, C_LINE);
    fb_fill_rrect_aa(L.x + 16, L.y + 14, 32, 32, 16, 0xFF202122u); txc(L.x + 16, 32, L.y + 14, 32, "W", 17, 0x00FFFFFF, 1);
    tx(L.x + 56, L.y + 12, 20, "Wikipedia", 14, C_TXT, 1);
    tx(L.x + 56, L.y + 30, 18, e.abierta ? (e.fecha[0] ? e.fecha : "sin conexi\303\263n") : "sin descargar", 10, C_DIM, 0);
    tf_render(&g_tq, L.qx, L.y + 12, L.qw, 36, !g_preg_modo, "Buscar en la Wikipedia (sin conexi\303\263n)", 0x00F1F5F9);
    int bx = L.qx + L.qw + 10;
    boton(bx, L.y + 12, 116, 36, "Inicio", e.abierta ? 0 : -1); bx += 126;
    boton(bx, L.y + 12, 116, 36, "Preguntar a la IA", e.abierta ? 2 : -1); bx += 126;
    boton(bx, L.y + 12, 116, 36, g_biblio ? "Volver" : "Biblioteca", 0);
    if (g_preg_modo) {
        tf_render(&g_tp, L.qx, L.y + 58, L.qw + 126, 36, 1, "Pregunta lo que quieras: la IA responde con la Wikipedia descargada", 0x00F1F5F9);
        boton(L.qx + L.qw + 136, L.y + 58, 116, 36, g_preg_hilo ? "Pensando\342\200\246" : "Preguntar", g_preg_hilo ? -1 : 2);
    }
    /* contenido */
    fb_set_clip(L.x, L.cy, L.w, L.ch);
    if (g_biblio || !e.abierta) pinta_biblioteca(&L, &e);
    else {
        int y0 = L.cy + 16 - g_scroll;
        if (g_preg_hilo || (g_resp && g_resp_listo)) {                   /* la respuesta de la IA, arriba */
            int rh = 0;
            if (g_preg_hilo) { rh = 56; fb_fill_rrect_aa(L.cx, y0, L.cw, rh, 12, 0xFFF5F3FFu); tx(L.cx + 16, y0, rh, "La IA est\303\241 leyendo la Wikipedia\342\200\246", 13, C_IA, 1); }
            else if (g_resp) {
                /* en lineas (texto plano corto) */
                int lh = 20, ly = y0 + 12, maxw = L.cw - 32; const char *s = g_resp; int lineas = 0;
                char buf[300];
                fb_fill_rrect_aa(L.cx, y0, L.cw, 12, 12, 0xFFF5F3FFu);
                while (*s && lineas < 40) {
                    int k = 0, ult = -1; while (s[k] && s[k] != '\n' && k < 290) { buf[k] = s[k]; buf[k + 1] = 0; if (tw(buf, 13, 0) > maxw) break; if (s[k] == ' ') ult = k; k++; }
                    if (s[k] && s[k] != '\n' && ult > 0) k = ult;
                    buf[k] = 0;
                    { int q = 0; for (int z = 0; buf[z]; z++) if (buf[z] != '*') buf[q++] = buf[z]; buf[q] = 0; }   /* sin los * del Markdown */
                    fb_fill_rect((uint32_t)L.cx, (uint32_t)ly, (uint32_t)L.cw, (uint32_t)lh, 0x00F5F3FF);
                    tx(L.cx + 16, ly, lh, buf, 13, buf[0] == '*' ? C_DIM : C_TXT, 0);
                    s += k; while (*s == ' ') s++;
                    if (*s == '\n') s++;
                    ly += lh; lineas++;
                }
                rh = ly - y0 + 10; fb_fill_rect((uint32_t)L.cx, (uint32_t)ly, (uint32_t)L.cw, 10, 0x00F5F3FF);
            }
            y0 += rh + 14;
        }
        wiki_bloquea();
        const struct wiki_art *a = wiki_articulo();
        if (a->md && rm_maqueta(L.cw - 48)) {
            fb_fill_rrect_aa(L.cx, y0, L.cw, rm_o.height + 48, 4, 0xFFFFFFFFu);
            rm_pinta(L.cx + 24, y0 + 24, L.cy, L.cy + L.ch);
            int max = rm_o.height + 48 + (y0 + g_scroll - L.cy) - L.ch + 30; if (max < 0) max = 0;
            if (g_scroll > max) g_scroll = max;
        } else txc(L.cx, L.cw, L.cy + 80, 30, e.cargando ? "Cargando\342\200\246" : e.err[0] ? e.err : "", 14, e.err[0] ? C_ROJO : C_DIM, 0);
        wiki_suelta();
    }
    fb_reset_clip();
    /* sugerencias */
    if (g_sug_on && !g_preg_modo) {
        int sx = L.qx, sy = L.y + 50, sw = L.qw, sh = g_nsug * 30 + 8;
        fb_fill_rrect_aa(sx + 2, sy + 3, sw, sh, 10, 0x30000000u); fb_fill_rrect_aa(sx, sy, sw, sh, 10, 0xFFFFFFFFu); fb_stroke_rrect_aa(sx, sy, sw, sh, 10, 0xFFD1D5DBu);
        for (int i = 0; i < g_nsug; i++) { if (i == g_sug_sel) fb_fill_rrect_aa(sx + 4, sy + 4 + i * 30, sw - 8, 30, 6, 0xFFEFF6FFu); tx(sx + 14, sy + 4 + i * 30, 30, g_sug[i], 13, C_TXT, i == g_sug_sel); }
    }
}

/* ---------------------------------------------------------------- raton y teclado */
int wiki_gui_click(int32_t mx, int32_t my, uint32_t x, uint32_t y, uint32_t w, uint32_t h)
{
    struct lay L; lay(&L, x, y, w, h); g_ver++;
    struct wiki_estado e; wiki_estado(&e);
    if (g_sug_on && !g_preg_modo && mx >= L.qx && mx < L.qx + L.qw && my >= L.y + 54 && my < L.y + 54 + g_nsug * 30) { abre(g_sug[(my - L.y - 54) / 30]); return 1; }
    g_sug_on = 0;
    if (my >= L.y + 12 && my < L.y + 48) {
        if (tf_hit(&g_tq, mx, my)) { g_preg_modo = 0; tf_press(&g_tq, mx, my, keyboard_shift_held()); return 1; }
        int bx = L.qx + L.qw + 10;
        if (mx >= bx && mx < bx + 116) { if (e.abierta) { wiki_abre_principal(); g_biblio = 0; g_scroll = 0; } return 1; }
        bx += 126; if (mx >= bx && mx < bx + 116) { if (e.abierta) { g_preg_modo = !g_preg_modo; g_biblio = 0; } return 1; }
        bx += 126; if (mx >= bx && mx < bx + 116) { if (e.abierta) g_biblio = !g_biblio; return 1; }
        return 1;
    }
    if (g_preg_modo && my >= L.y + 58 && my < L.y + 94) {
        if (mx >= L.qx + L.qw + 136) { pregunta(); return 1; }
        if (tf_hit(&g_tp, mx, my)) { tf_press(&g_tp, mx, my, keyboard_shift_held()); return 1; }
        return 1;
    }
    if (g_biblio || !e.abierta) {                                       /* tarjetas de la biblioteca */
        int bx0 = L.cx, by0 = L.cy + 24 + 36 + 30 + (e.abierta ? 52 : 0), cw = (L.cw - 24) / 3;
        for (int k = 0; k < 3; k++) {
            int cx = bx0 + k * (cw + 12);
            if (mx >= cx + 14 && mx < cx + cw - 14 && my >= by0 + 120 && my < by0 + 154) {
                int baja = e.bajando && !s_cmp(e.bajando_nombre, e.ofertas[k].nombre);
                int ya = e.abierta && !s_cmp(e.archivo, e.ofertas[k].nombre);
                if (baja) wiki_para_descarga(); else if (!e.bajando && !ya) wiki_descarga(k);
                return 1;
            }
        }
        int yb = by0 + 186 + ((e.bajando || e.bajado) ? 40 : 0) + (e.msg[0] ? 28 : 0);
        if (mx >= L.cx && mx < L.cx + 190 && my >= yb && my < yb + 34) { wiki_comprueba(); return 1; }
    }
    return 1;
}
int wiki_gui_mouse(int32_t mx, int32_t my, uint32_t x, uint32_t y, uint32_t w, uint32_t h, int wheel, int held)
{
    struct lay L; lay(&L, x, y, w, h);
    int r = 0;
    if (held) { if (g_preg_modo) r |= tf_drag(&g_tp, mx, my, held); else r |= tf_drag(&g_tq, mx, my, held); }
    if (g_sug_on) { int s = (mx >= L.qx && mx < L.qx + L.qw && my >= L.y + 54 && my < L.y + 54 + g_nsug * 30) ? (my - L.y - 54) / 30 : -1; if (s != g_sug_sel) { g_sug_sel = s; r = 1; } }
    if (wheel && my > L.cy) { g_scroll += wheel * 60; if (g_scroll < 0) g_scroll = 0; r = 1; }
    if (r) g_ver++;
    return r;
}
int wiki_gui_key(char c)
{
    g_ver++;
    int md = keyboard_last_mods(), ctrl = (md & 1) || keyboard_ctrl_held(), shift = (md & 2) || keyboard_shift_held();
    if (c == 27) { if (g_sug_on) { g_sug_on = 0; return 1; } if (g_preg_modo) { g_preg_modo = 0; return 1; } return 0; }
    if (g_preg_modo) { int r = tf_key(&g_tp, c, ctrl, shift); if (r == TF_ENTER) pregunta(); return 1; }
    if (g_sug_on && (c == 14 || c == 16)) { g_sug_sel += c == 14 ? 1 : -1; if (g_sug_sel < 0) g_sug_sel = 0; if (g_sug_sel >= g_nsug) g_sug_sel = g_nsug - 1; return 1; }
    if (c == 28 || c == 29) { g_scroll += c == 29 ? 400 : -400; if (g_scroll < 0) g_scroll = 0; return 1; }
    int r = tf_key(&g_tq, c, ctrl, shift);
    if (r == TF_ENTER) { if (g_sug_on && g_sug_sel >= 0) abre(g_sug[g_sug_sel]); else if (g_q[0]) abre(g_q); return 1; }
    if (r == TF_EDIT) sugerencias();
    return 1;
}
int wiki_gui_clip_op(int op) { g_ver++; if (g_preg_modo) tf_clip(&g_tp, op); else { tf_clip(&g_tq, op); sugerencias(); } return 1; }
void wiki_gui_muestra(const char *titulo) { if (!g_ini) wiki_gui_init(); if (titulo && titulo[0]) abre(titulo); g_ver++; }
