/* SOMA_438_WIKIPEDIA; SOMA_513_WIKI: la ventana Wikipedia, rehecha.
 *   - Nada se espera en la ventana: abrir la ZIM, buscar mientras se escribe y cargar un articulo van en segundo plano (wiki.c);
 *     la ventana pinta lo que hay ("Abriendo la Wikipedia...", la barra de carga) y sigue respondiendo.
 *   - Barra: Atras y Adelante (el historial de lo leido, con lo que se habia bajado en cada uno), el buscador con sugerencias (tambien
 *     las redirecciones: «Einstein»), Inicio, Al azar, Preguntar a la IA y Biblioteca.
 *   - El articulo: los enlaces se pueden pulsar (se resaltan al pasar), indice de secciones a la izquierda si la ventana es ancha,
 *     barra de desplazamiento que se arrastra, rueda, flechas y Re Pag / Av Pag.
 *   - Colores del escritorio (oscuro; con el tema claro, claro); las imagenes, tal cual. */
#include "wiki_gui.h"
#include "rueda.h"   /* SOMA_1304_RUEDA */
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

#define C_WIN   0x000C111B
#define C_BAR   0x00121926
#define C_LINE  0x00222C3D
#define C_CARD  0x00151E2E
#define C_PAPEL 0x00101827
#define C_CAMPO 0x000A0F19
#define C_TXT   0x00E5EAF2
#define C_DIM   0x008592A8
#define C_FAINT 0x00566379
#define C_ACC   0x0038BDF8
#define C_ACC2  0x002563EB
#define C_IA    0x00A78BFA
#define C_VERDE 0x0034D399
#define C_ROJO  0x00F87171
#define BASE_PX 16

int keyboard_last_mods(void);
static int g_ini, g_biblio, g_preg_modo, g_sug_on, g_sug_sel = -1, g_scroll, g_max_scroll;
static uint32_t g_ver = 1, g_visto;
static uint32_t g_ver_anima;                                   /* SOMA_554_TRES_QUIETAS */
static char g_q[200], g_p[400]; static struct tfield g_tq, g_tp; static int g_foco_q = 1;
static char g_sug[WIKI_NSUG][128]; static int g_nsug, g_sug_buscando; static char g_sug_q[200];
static char *g_resp; static volatile int g_resp_listo, g_preg_hilo; static char g_preg_txt[400];
static int g_pedir_principal = 1;                                /* al abrirse la ZIM, la portada */
static char g_pend_tit[200];                                     /* lo pedido (por SOMA) antes de que estuviera abierta */
/* historial */
#define HIST 40
static struct { char ruta[256], titulo[128]; int scroll; } g_h[HIST]; static int g_hn, g_hi = -1;
static int g_nav = 0;                                            /* 1: lo que llegue se apunta en el historial; 2: es un paso del historial */
static uint32_t g_art_ver = 0xFFFFFFFFu;
/* arrastres y resaltes */
static int g_arr_barra, g_arr_y0, g_arr_s0, g_hover_z = -1;
/* indice de secciones (de las operaciones de la maqueta) */
#define TOC_N 48
static struct { int y, nivel; char t[72]; } g_toc[TOC_N]; static int g_ntoc;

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
static void tx_fit(int x, int top, int h, const char *s, int px, uint32_t col, int bold, int maxw)   /* cortado con ... */
{
    char b[160]; s_cpy(b, s, sizeof b);
    if (tw(b, px, bold) <= maxw) { tx(x, top, h, b, px, col, bold); return; }
    int n = s_len(b);
    while (n > 0) { n--; while (n > 0 && ((unsigned char)b[n] & 0xC0) == 0x80) n--; b[n] = 0; char c[168]; s_cpy(c, b, sizeof c); s_cat(c, "\342\200\246", sizeof c); if (tw(c, px, bold) <= maxw) { tx(x, top, h, c, px, col, bold); return; } }
}
static int dentro(int mx, int my, int x, int y, int w, int h) { return mx >= x && mx < x + w && my >= y && my < y + h; }
/* estilo: 0 normal, 1 azul, 2 violeta, -1 apagado */
static void boton(int x, int y, int w, int h, const char *s, int estilo)
{
    uint32_t bg = estilo == 1 ? 0xFF2563EBu : estilo == 2 ? 0xFF6D28D9u : estilo < 0 ? 0xFF111827u : 0xFF1B2536u;
    fb_fill_rrect_aa(x, y, w, h, 9, bg);
    if (estilo <= 0) fb_stroke_rrect_aa(x, y, w, h, 9, 0xFF2A3548u);
    txc(x, w, y, h, s, 12, estilo > 0 ? 0x00FFFFFF : estilo < 0 ? C_FAINT : C_TXT, 1);
}
static void flecha(int cx, int cy, int dir, uint32_t col)        /* < o > */
{
    int d = dir < 0 ? 1 : -1;                                    /* la punta hacia donde se va */
    fb_line_aa((cx + 3 * d) * 16, (cy - 6) * 16, (cx - 3 * d) * 16, cy * 16, 30, 0xFF000000u | col);
    fb_line_aa((cx - 3 * d) * 16, cy * 16, (cx + 3 * d) * 16, (cy + 6) * 16, 30, 0xFF000000u | col);
}
static void lupa(int cx, int cy, uint32_t col)
{
    fb_stroke_rrect_aa(cx - 7, cy - 7, 11, 11, 5, 0xFF000000u | col);
    fb_line_aa((cx + 2) * 16, (cy + 2) * 16, (cx + 7) * 16, (cy + 7) * 16, 30, 0xFF000000u | col);
}

/* ---------------------------------------------------------------- el articulo (el maquetador del chat) */
#define RM_OPS  32000
#define RM_POOL (768u * 1024u)
#define RM_ZON  2400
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
static int img_dims(const char *s, int n, int *w, int *h)       /* SOMA_515_FLUIDEZ: zimg:N@WxH (el tamano del HTML) */
{
    int i = 0; while (i < n && s[i] != '@') i++;
    if (i >= n) return 0;
    int a = 0, b = 0; i++;
    while (i < n && s[i] >= '0' && s[i] <= '9') a = a * 10 + (s[i++] - '0');
    if (i >= n || s[i] != 'x') return 0;
    i++; while (i < n && s[i] >= '0' && s[i] <= '9') b = b * 10 + (s[i++] - '0');
    if (a <= 0 || b <= 0) return 0;
    *w = a; *h = b; return 1;
}
static int rm_mi(const char *s, int n, int *w, int *h, void *u)        /* con wiki_bloquea (lo llama md_layout desde rm_maqueta) */
{
    (void)u; int k = img_n(s, n);
    const struct wiki_art *a = wiki_articulo();
    if (k < 0 || k >= a->nimg) return -1;
    const struct wiki_img *im = &a->img[k];
    int mw = rm_w < 520 ? rm_w : 520;
    {   int dw, dh;                                                /* SOMA_515_FLUIDEZ: con su tamano del HTML, el hueco es el mismo antes y despues */
        if (im->estado >= 0 && img_dims(s, n, &dw, &dh)) { if (dw > mw) { dh = dh * mw / dw; dw = mw; } *w = dw; *h = dh; return im->estado == 1 ? 0 : 1; }
    }
    if (im->estado == 1 && im->w > 0) { *w = im->w; *h = im->h; if (*w > mw) { *h = *h * mw / *w; *w = mw; } return 0; }
    if (im->estado < 0) return -1;
    *w = mw < 320 ? mw : 320; *h = *w * 9 / 16; return 1;
}
static const struct md_metrics RM_MET = { rm_mw, rm_ma, rm_md, rm_mi, 0 };
static const struct md_theme RM_TEMA = {                         /* oscuro (el tema claro lo pasa a claro al pintar) */
    0x00DCE3EDu, 0x008E9AAFu, 0x00F5F7FAu, 0x0079B8FFu, 0x00263247u,
    0x000E1524u, 0x00141D2Eu, 0x00263247u, 0x00DCE3EDu, 0x001B2537u, 0x00F5B5E8u, 0x00384660u, 0x005B4A13u,
    0x00172133u, 0x00121B2Bu, 0x0079B8FFu,
    0x00FF7B72u, 0x00A5D6FFu, 0x0079C0FFu, 0x008B949Eu, 0x00D2A8FFu, 0x00FFA657u, 0x00FF7B72u };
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
static void toc_saca(void)                                        /* los titulos de la maqueta: el texto mas grande que la letra base */
{
    g_ntoc = 0; int ult_y = -1000;
    for (int i = 0; i < rm_o.nops && g_ntoc < TOC_N; i++) {
        const struct md_op *p = &rm_o.ops[i];
        if (p->type != MD_TEXT || p->px <= BASE_PX + 1) continue;
        if (p->y == ult_y && g_ntoc > 0) {                      /* la misma linea: se junta */
            char *t = g_toc[g_ntoc - 1].t; int l = s_len(t);
            if (l + 2 < (int)sizeof g_toc[0].t) { t[l++] = ' '; t[l] = 0; }
            int k = 0; while (k < (int)p->n && l + 1 < (int)sizeof g_toc[0].t) t[l++] = rm_o.pool[p->s + (uint32_t)k++];
            t[l] = 0; continue;
        }
        ult_y = p->y;
        g_toc[g_ntoc].y = p->y; g_toc[g_ntoc].nivel = p->px > BASE_PX * 3 / 2 ? 1 : 2;
        int k = 0; while (k < (int)p->n && k + 1 < (int)sizeof g_toc[0].t) { g_toc[g_ntoc].t[k] = rm_o.pool[p->s + (uint32_t)k]; k++; }
        g_toc[g_ntoc].t[k] = 0; g_ntoc++;
    }
}
/* alguna imagen ha cambiado de estado y su hueco no venia en el HTML (o fallo y desaparece): hay que maquetar */
static int rm_relayout_necesario(const struct wiki_art *a)
{
    for (int i = 0; i < rm_o.nops; i++) {
        const struct md_op *p = &rm_o.ops[i];
        if (p->type != MD_IMG) continue;
        int k = img_n(rm_o.pool + p->s, (int)p->n), dw, dh;
        if (k < 0 || k >= a->nimg) continue;
        int con = img_dims(rm_o.pool + p->s, (int)p->n, &dw, &dh);
        if (a->img[k].estado < 0) return 1;                        /* fallo: se quita el hueco */
        if (!con && a->img[k].estado == 1) {                       /* sin tamano en el HTML: el hueco era el de espera */
            int mw = rm_w < 520 ? rm_w : 520, iw = a->img[k].w, ih = a->img[k].h; if (iw > mw) { ih = ih * mw / iw; iw = mw; }
            if (iw != p->w || ih != p->h) return 1;
        }
    }
    return 0;
}
static int rm_maqueta(int w)                                      /* con wiki_bloquea */
{
    const struct wiki_art *a = wiki_articulo();
    if (!rm_mem() || !a->md) return 0;
    if (a->ver == rm_ver && w == rm_w) return 1;
    {   /* SOMA_515_FLUIDEZ: si solo ha llegado una imagen cuyo hueco ya era el suyo, no se maqueta otra vez (era lo que mas costaba:
         * un articulo con 20 imagenes se maquetaba 21 veces en el hilo del escritorio) */
        static uint32_t ver_md = 0xFFFFFFFFu;
        if (a->ver_md == ver_md && w == rm_w && !rm_relayout_necesario(a)) { rm_ver = a->ver; return 1; }
        ver_md = a->ver_md;
    }
    rm_w = w;
    rm_o.ops = rm_ops; rm_o.cap = RM_OPS; rm_o.pool = rm_pool; rm_o.poolcap = RM_POOL; rm_o.z = rm_z; rm_o.zcap = RM_ZON;
    md_layout(a->md, a->mdn, w, BASE_PX, &RM_MET, &RM_TEMA, &rm_o, rm_scr);
    rm_ver = a->ver;
    toc_saca();
    return 1;
}
static void rm_pinta(int ox, int oy, int y0, int y1)              /* con wiki_bloquea */
{
    const struct wiki_art *a = wiki_articulo();
    for (int i = 0; i < rm_o.nops; i++) {
        const struct md_op *p = &rm_o.ops[i];
        switch (p->type) {
        case MD_TEXT: {
            int y = oy + p->y; if (y + p->px < y0 || y - p->px > y1) break;
            uint32_t col = p->rgb & 0xFFFFFF;
            if (p->zone >= 0 && p->zone == g_hover_z) col = 0x00B8DCFF;
            wf_draw(ox + p->x, y, rm_o.pool + p->s, p->n, p->px, col, rm_fl(p->fl), 255);
            if (p->zone >= 0 && p->zone < rm_o.nz && rm_o.z[p->zone].kind == MDZ_LINK && p->zone == g_hover_z)
                fb_fill_rect((uint32_t)(ox + p->x), (uint32_t)(y + 2), (uint32_t)wf_width(rm_o.pool + p->s, p->n, p->px, rm_fl(p->fl)), 1, col);
            break; }
        case MD_RECT: { if (oy + p->y > y1 || oy + p->y + p->h < y0) break; uint32_t al = p->rgb >> 24; if (!al) al = 255; fb_fill_rrect_aa(ox + p->x, oy + p->y, p->w, p->h, p->px, (al << 24) | (p->rgb & 0xFFFFFF)); break; }
        case MD_STROKE: if (oy + p->y > y1 || oy + p->y + p->h < y0) break; fb_stroke_rrect_aa(ox + p->x, oy + p->y, p->w, p->h, p->px, 0xFF000000u | p->rgb); break;
        case MD_LINE: { int ya = oy + p->y / 16, yb = oy + (p->y + p->h) / 16; if ((ya < y0 && yb < y0) || (ya > y1 && yb > y1)) break; uint32_t al = p->rgb >> 24; if (!al) al = 255;
            fb_line_aa(ox * 16 + p->x, oy * 16 + p->y, ox * 16 + p->x + p->w, oy * 16 + p->y + p->h, p->px, (al << 24) | (p->rgb & 0xFFFFFF)); break; }
        case MD_IMG: {
            int x = ox + p->x, y = oy + p->y; if (y > y1 || y + p->h < y0) break;
            int k = img_n(rm_o.pool + p->s, (int)p->n);
            if (k >= 0 && k < a->nimg && a->img[k].estado == 1 && a->img[k].px) {
                int t = fb_tema_puesto(); fb_tema_pon(0);
                fb_blit_scale(x, y, p->w, p->h, a->img[k].px, a->img[k].w, a->img[k].h, a->img[k].w);
                fb_tema_pon(t);
            } else { fb_fill_rrect_aa(x, y, p->w, p->h, 8, 0xFF1A2333u); txc(x, p->w, y, p->h, "imagen\342\200\246", 11, C_FAINT, 0); }
            break; }
        default: break;
        }
    }
}

/* ---------------------------------------------------------------- geometria */
struct lay {
    int x, y, w, h, bar_h, qx, qw, bx;                          /* bx: el primer boton de la derecha */
    int cy, ch;                                                  /* zona de contenido */
    int tocx, tocw;                                              /* indice (tocw = 0 sin el) */
    int ax, aw;                                                  /* la columna del articulo */
    int sbx;                                                     /* barra de desplazamiento */
};
#define BW 92
#define BG 8
static void lay(struct lay *L, uint32_t x, uint32_t y, uint32_t w, uint32_t h)
{
    L->x = (int)x; L->y = (int)y; L->w = (int)w; L->h = (int)h; L->bar_h = g_preg_modo ? 108 : 60;
    int izq = L->x + 12 + 34 + 4 + 34 + 12 + 34 + 8 + 86;       /* atras, adelante, logo y nombre */
    L->bx = L->x + L->w - 12 - 4 * BW - 3 * BG;
    L->qx = izq; L->qw = L->bx - 14 - izq; if (L->qw > 560) { L->qx += (L->qw - 560) / 2; L->qw = 560; }
    if (L->qw < 120) L->qw = 120;
    L->cy = L->y + L->bar_h; L->ch = L->h - L->bar_h;
    L->sbx = L->x + L->w - 12;
    int util = L->w - 12;
    L->tocw = (util >= 1180 && g_ntoc >= 2 && !g_biblio) ? 230 : 0;
    L->tocx = L->x + 16;
    int libre_x = L->x + (L->tocw ? L->tocw + 28 : 0), libre_w = util - (L->tocw ? L->tocw + 28 : 0);
    L->aw = libre_w - 40; if (L->aw > 860) L->aw = 860; if (L->aw < 300) L->aw = libre_w - 16;
    L->ax = libre_x + (libre_w - L->aw) / 2;
}

/* ---------------------------------------------------------------- estado */
static void abre(const char *t)
{
    if (g_hi >= 0 && g_hi < g_hn) g_h[g_hi].scroll = g_scroll;
    wiki_abre(t); g_nav = 1; g_sug_on = 0; g_biblio = 0; g_foco_q = 0;
}
static void abre_enlace(const char *href)
{
    if (g_hi >= 0 && g_hi < g_hn) g_h[g_hi].scroll = g_scroll;
    if (wiki_abre_enlace(href) == 0) g_nav = 1;
}
static void historia(int paso)
{
    int n = g_hi + paso;
    if (n < 0 || n >= g_hn) return;
    if (g_hi >= 0) g_h[g_hi].scroll = g_scroll;
    g_hi = n; g_nav = 2; g_biblio = 0;
    wiki_abre_ruta(g_h[n].ruta);
}
void wiki_gui_init(void)
{
    g_ver++;                                                      /* SOMA_554_TRES_QUIETAS */
    if (!g_ini) { g_ini = 1; tf_init(&g_tq, g_q, sizeof g_q, 0); tf_init(&g_tp, g_p, sizeof g_p, 0); g_tq.bare = 1; g_tp.bare = 1; }
    wiki_inicia_fondo();                                         /* SOMA_513_WIKI: sin esperar */
    struct wiki_estado e; wiki_estado(&e);
    if (!e.nofertas && !e.comprobando) wiki_comprueba();
}
uint32_t wiki_gui_version(void)
{
    struct wiki_estado e; wiki_estado(&e);
    uint32_t v = g_ver * 31u + e.ver + (uint32_t)g_resp_listo * 7u;
    /* SOMA_554_TRES_QUIETAS: mientras algo se mueve (la rueda de carga, la barra que va y viene) cambia en cada consulta, como el tic */
    if (e.cargando || e.abriendo || e.bajando || e.comprobando || e.convirtiendo || g_preg_hilo || g_sug_buscando) v += ++g_ver_anima * 2654435761u;
    return v;
}
int wiki_gui_tick(void)
{
    struct wiki_estado e; wiki_estado(&e);
    if (e.abierta && g_pend_tit[0]) { char t[200]; s_cpy(t, g_pend_tit, sizeof t); g_pend_tit[0] = 0; g_pedir_principal = 0; abre(t); }
    if (e.abierta && g_pedir_principal && !e.cargando) {          /* recien abierta: la portada */
        const struct wiki_art *a = wiki_articulo();
        g_pedir_principal = 0;
        if (!a->md) { wiki_abre_principal(); g_nav = 1; }
    }
    /* las sugerencias pedidas */
    if (g_q[0] && g_foco_q) {
        char q[200]; static char t[WIKI_NSUG][128];
        int r = wiki_busca_lista(t, WIKI_NSUG, q, sizeof q);
        int busc = r < 0, n = r < 0 ? -r - 1 : r;
        if (!s_cmp(q, g_q) && (n != g_nsug || busc != g_sug_buscando || s_cmp(g_sug_q, q))) {
            for (int i = 0; i < n; i++) s_cpy(g_sug[i], t[i], 128);
            g_nsug = n; s_cpy(g_sug_q, q, sizeof g_sug_q); g_sug_buscando = busc; g_ver++;
        } else if (s_cmp(q, g_q) && !g_sug_buscando) { g_sug_buscando = 1; g_ver++; }
    }
    uint32_t anima = (e.cargando || e.abriendo || e.bajando || e.comprobando || e.convirtiendo || g_preg_hilo || g_sug_buscando) ? (uint32_t)(timer_get_uptime_ms() / 120) : 0;
    uint32_t x = e.ver + (uint32_t)g_resp_listo * 7u + anima * 13u + g_ver * 3u;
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
    wiki_bloquea();
    const struct wiki_art *a = wiki_articulo();
    if (a->titulo[0] && s_len(g_p) < 60) { char t[400]; t[0] = 0; s_cat(t, g_p, sizeof t); s_cat(t, " (", sizeof t); s_cat(t, a->titulo, sizeof t); s_cat(t, ")", sizeof t); s_cpy(g_preg_txt, t, sizeof g_preg_txt); }
    wiki_suelta();
    g_preg_hilo = 1; g_scroll = 0;
    if (g_resp) { kfree(g_resp); g_resp = 0; }
    if (!thread_create("wiki-ia", hilo_preg, 0)) g_preg_hilo = 0;
}
static void sugerencias(void)
{
    if (g_q[0]) { wiki_busca_pide(g_q); g_sug_on = 1; g_sug_buscando = 1; } else { g_sug_on = 0; g_nsug = 0; }
    g_sug_sel = -1;
}

/* ---------------------------------------------------------------- pintar */
static void pinta_biblioteca(const struct lay *L, const struct wiki_estado *e)
{
    int x = L->ax, y = L->cy + 24, w = L->aw;
    tx(x, y, 30, "Wikipedia sin conexi\303\263n", 22, C_TXT, 1); y += 36;
    tx(x, y, 20, "La Wikipedia en espa\303\261ol entera en tu disco, de Kiwix (se rehace cada mes). Funciona sin internet, tambi\303\251n para la IA.", 12, C_DIM, 0); y += 30;
    if (e->abierta) {
        char t[200]; t[0] = 0; s_cat(t, "Tienes: ", sizeof t); s_cat(t, e->titulo, sizeof t); if (e->fecha[0]) { s_cat(t, " (", sizeof t); s_cat(t, e->fecha, sizeof t); s_cat(t, ")", sizeof t); }
        s_cat(t, " \302\267 ", sizeof t); s_num(t, e->articulos, sizeof t); s_cat(t, " entradas \302\267 ", sizeof t);
        if (e->tam >= (1ull << 30)) { s_num(t, e->tam >> 30, sizeof t); s_cat(t, " GiB", sizeof t); } else if (e->tam >= (1u << 20)) { s_num(t, e->tam >> 20, sizeof t); s_cat(t, " MiB", sizeof t); } else { s_num(t, e->tam >> 10, sizeof t); s_cat(t, " KiB", sizeof t); }
        fb_fill_rrect_aa(x, y, w, 40, 10, 0xFF0F2A22u); tx(x + 14, y, 40, t, 12, C_VERDE, 1); y += 52;
    }
    static const char *const NOM[3] = { "Mini", "Sin im\303\241genes", "Completa, con im\303\241genes" };
    static const char *const DES[3] = { "La introducci\303\263n de cada art\303\255culo. Ideal para pendrives peque\303\261os.", "Todos los art\303\255culos enteros, sin fotos.", "Todos los art\303\255culos con sus fotos y mapas, como en la web." };
    int cw = (w - 24) / 3;
    for (int k = 0; k < 3; k++) {
        int cx = x + k * (cw + 12), cy = y;
        fb_fill_rrect_aa(cx, cy, cw, 170, 12, 0xFF000000u | C_CARD); fb_stroke_rrect_aa(cx, cy, cw, 170, 12, 0xFF000000u | C_LINE);
        tx(cx + 14, cy + 12, 24, NOM[k], 15, C_TXT, 1);
        const struct wmd_var *v = &e->ofertas[k];
        char t[64]; t[0] = 0;
        if (v->nombre[0]) { s_cat(t, v->tam[0] ? v->tam : "?", sizeof t); s_cat(t, "B \302\267 ", sizeof t); s_cat(t, v->fecha, sizeof t); }
        else s_cat(t, e->comprobando ? "consultando\342\200\246" : "no disponible", sizeof t);
        tx(cx + 14, cy + 38, 20, t, 12, C_ACC, 1);
        { char d1[120]; s_cpy(d1, DES[k], sizeof d1); int n = s_len(d1), corte = n; while (corte > 0 && tw(d1, 11, 0) > cw - 28) { corte--; while (corte > 0 && d1[corte] != ' ') corte--; d1[corte] = 0; }
          tx(cx + 14, cy + 62, 18, d1, 11, C_DIM, 0); if (corte < n) tx(cx + 14, cy + 80, 18, DES[k] + corte + 1, 11, C_DIM, 0); }
        int baja = e->bajando && v->nombre[0] && !s_cmp(e->bajando_nombre, v->nombre);
        int ya = e->abierta && v->nombre[0] && !s_cmp(e->archivo, v->nombre);
        boton(cx + 14, cy + 120, cw - 28, 34, baja ? "Pausar" : ya ? "Instalada" : (e->abierta && e->fecha[0] && v->nombre[0] && s_cmp(v->fecha, e->fecha) > 0) ? "Actualizar" : "Descargar", v->nombre[0] && !ya && (!e->bajando || baja) ? 1 : -1);
    }
    y += 186;
    if (e->bajando || e->bajado) {
        uint64_t tot = e->total ? e->total : 1; int pr = (int)((e->bajado * 1000u) / tot); if (pr > 1000) pr = 1000;
        fb_fill_rrect_aa(x, y, w, 8, 4, 0xFF1B2536u); fb_fill_rrect_aa(x, y, w * pr / 1000 < 8 ? 8 : w * pr / 1000, 8, 4, 0xFF2563EBu);
        char t[160]; t[0] = 0; s_cat(t, e->bajando_nombre, sizeof t); s_cat(t, ": ", sizeof t); s_num(t, e->bajado >> 20, sizeof t); s_cat(t, " de ~", sizeof t); s_num(t, e->total >> 20, sizeof t); s_cat(t, " MiB", sizeof t);
        tx(x, y + 12, 22, t, 11, C_DIM, 0); y += 40;
    }
    if (e->convirtiendo) {                                         /* SOMA_528_WIKI_SWK */
        int pr = (int)e->conv_pct * 10; if (pr > 1000) pr = 1000;
        fb_fill_rrect_aa(x, y, w, 8, 4, 0xFF1B2536u); fb_fill_rrect_aa(x, y, w * pr / 1000 < 8 ? 8 : w * pr / 1000, 8, 4, 0xFF16A34Au);
        char t[160]; t[0] = 0; s_cat(t, "Convirtiendo ", sizeof t); s_cat(t, e->conv_nombre, sizeof t); s_cat(t, " al formato de SOMA: ", sizeof t); s_num(t, e->conv_pct, sizeof t); s_cat(t, " %", sizeof t);
        tx(x, y + 12, 22, t, 11, C_DIM, 0); y += 40;
    }
    if (!e->abierta && e->zim_aviso[0]) { tx(x, y, 22, e->zim_aviso, 12, e->convirtiendo ? C_DIM : C_ROJO, 0); y += 28; }
    if (e->msg[0]) { tx(x, y, 22, e->msg, 12, C_TXT, 0); y += 28; }
    boton(x, y, 190, 34, e->comprobando ? "Consultando\342\200\246" : "Comprobar versiones", e->comprobando ? -1 : 0); y += 50;
    tx(x, y, 20, "SOMA abre la Wikipedia ya preparada (carpeta .swk). Con un .zim de Kiwix (wikipedia_es_\342\200\246), en el ordenador:", 11, C_FAINT, 0);   /* SOMA_535_WIKI_PC */
    tx(x, y + 18, 20, "python3 zim_a_soma.py ARCHIVO.zim  (en la carpeta del proyecto SOMA; la deja en la carpeta Wikipedia del pendrive)", 11, C_FAINT, 0);
}
static int biblio_by0(const struct lay *L, const struct wiki_estado *e) { return L->cy + 24 + 36 + 30 + (e->abierta ? 52 : 0); }
static void spinner(int cx, int cy, int r, uint32_t col)
{
    int f = (int)((timer_get_uptime_ms() / 90) % 8);
    static const int8_t DX[8] = { 0, 7, 10, 7, 0, -7, -10, -7 }, DY[8] = { -10, -7, 0, 7, 10, 7, 0, -7 };
    for (int i = 0; i < 8; i++) { int a = (i - f + 8) % 8; uint32_t al = (uint32_t)(255 - a * 28); fb_fill_rrect_aa(cx + DX[i] * r / 10 - 2, cy + DY[i] * r / 10 - 2, 4, 4, 2, (al << 24) | col); }
}
void wiki_gui_render(uint32_t x, uint32_t y, uint32_t w, uint32_t h, int focused)
{
    (void)focused;
    if (!g_ini) wiki_gui_init();
    struct wiki_estado e; wiki_estado(&e);
    struct lay L; lay(&L, x, y, w, h);
    fb_fill_rect(x, y, w, h, C_WIN);
    /* ---- barra */
    fb_fill_rect(x, y, w, (uint32_t)L.bar_h, C_BAR); fb_fill_rect(x, y + (uint32_t)L.bar_h - 1, w, 1, C_LINE);
    int by = L.y + 13, bx = L.x + 12;
    { int on = g_hi > 0; fb_fill_rrect_aa(bx, by, 34, 34, 9, on ? 0xFF1B2536u : 0xFF111827u); flecha(bx + 17, by + 17, -1, on ? C_TXT : C_FAINT); bx += 38; }
    { int on = g_hi + 1 < g_hn; fb_fill_rrect_aa(bx, by, 34, 34, 9, on ? 0xFF1B2536u : 0xFF111827u); flecha(bx + 17, by + 17, 1, on ? C_TXT : C_FAINT); bx += 46; }
    fb_fill_rrect_aa(bx, by + 1, 32, 32, 16, 0xFFE5EAF2u); txc(bx, 32, by + 1, 32, "W", 17, 0x000C111B, 1); bx += 40;
    tx(bx, L.y + 12, 20, "Wikipedia", 14, C_TXT, 1);
    tx(bx, L.y + 30, 18, e.abriendo ? "abriendo\342\200\246" : e.abierta ? (e.fecha[0] ? e.fecha : "sin conexi\303\263n") : "sin descargar", 10, C_DIM, 0);
    /* buscador */
    int qf = g_foco_q && !g_preg_modo;
    fb_fill_rrect_aa(L.qx, by, L.qw, 34, 17, 0xFF000000u | C_CAMPO); fb_stroke_rrect_aa(L.qx, by, L.qw, 34, 17, qf ? 0xFF3B82F6u : 0xFF2A3548u);
    lupa(L.qx + 18, by + 17, C_DIM);
    tf_render(&g_tq, L.qx + 34, by + 2, L.qw - 46, 30, qf, e.abierta ? "Buscar en la Wikipedia" : "Buscar (cuando est\303\251 abierta)", C_TXT);
    int b = L.bx;
    boton(b, by, BW, 34, "Inicio", e.abierta ? 0 : -1); b += BW + BG;
    boton(b, by, BW, 34, "Al azar", e.abierta ? 0 : -1); b += BW + BG;
    boton(b, by, BW, 34, "Preguntar", e.abierta ? 2 : -1); b += BW + BG;
    boton(b, by, BW, 34, g_biblio ? "Volver" : "Biblioteca", 0);
    if (g_preg_modo) {
        int py = L.y + 60;
        fb_fill_rrect_aa(L.qx, py, L.bx - 14 - L.qx + BW + BG + BW, 36, 10, 0xFF000000u | C_CAMPO); fb_stroke_rrect_aa(L.qx, py, L.bx - 14 - L.qx + BW + BG + BW, 36, 10, 0xFF6D28D9u);
        tf_render(&g_tp, L.qx + 12, py + 3, L.bx - 14 - L.qx + BW + BG + BW - 24, 30, 1, "Pregunta lo que quieras: la IA responde con la Wikipedia descargada", C_TXT);
        boton(L.bx + 2 * (BW + BG), py, 2 * BW + BG, 36, g_preg_hilo ? "Pensando\342\200\246" : "Preguntar", g_preg_hilo ? -1 : 2);
    }
    /* ---- contenido */
    fb_set_clip(L.x, L.cy, L.w, L.ch);
    if (e.cargando || e.abriendo) {                              /* la barra de carga (como en un navegador) */
        uint32_t t = (uint32_t)(timer_get_uptime_ms() % 1400u); int bw = L.w / 4, bxx = L.x - bw + (int)((uint64_t)t * (uint64_t)(L.w + bw) / 1400u);
        fb_fill_rect((uint32_t)L.x, (uint32_t)L.cy, (uint32_t)L.w, 2, C_LINE); fb_fill_rect((uint32_t)(bxx < L.x ? L.x : bxx), (uint32_t)L.cy, (uint32_t)bw, 2, C_ACC);
    }
    if (e.abriendo && !e.abierta) {
        spinner(L.x + L.w / 2, L.cy + L.ch / 2 - 30, 12, C_ACC);
        txc(L.x, L.w, L.cy + L.ch / 2 - 6, 30, "Abriendo la Wikipedia\342\200\246", 15, C_TXT, 1);
        txc(L.x, L.w, L.cy + L.ch / 2 + 22, 24, "Busco la Wikipedia (.swk o .zim) en tus discos y pendrives; puedes seguir usando el equipo.", 12, C_DIM, 0);
        g_max_scroll = 0;
    } else if (g_biblio || !e.abierta) {
        pinta_biblioteca(&L, &e); g_max_scroll = 0; g_ntoc = 0;
    } else {
        int y0 = L.cy + 20 - g_scroll;
        if (g_preg_hilo || (g_resp && g_resp_listo)) {           /* la respuesta de la IA, arriba */
            int rh = 0;
            if (g_preg_hilo) { rh = 56; fb_fill_rrect_aa(L.ax, y0, L.aw, rh, 12, 0xFF1E1540u); spinner(L.ax + 28, y0 + 28, 9, C_IA); tx(L.ax + 50, y0, rh, "La IA est\303\241 leyendo la Wikipedia\342\200\246", 13, C_IA, 1); }
            else if (g_resp) {
                int lh = 21, ly = y0 + 14, maxw = L.aw - 36; const char *s = g_resp; int lineas = 0;
                char buf[300];
                int alto = 28; { const char *q = s; int nl = 0; while (*q && nl < 60) { int k = 0, ult = -1; char bb[300]; while (q[k] && q[k] != '\n' && k < 290) { bb[k] = q[k]; bb[k + 1] = 0; if (tw(bb, 13, 0) > maxw) break; if (q[k] == ' ') ult = k; k++; } if (q[k] && q[k] != '\n' && ult > 0) k = ult; q += k; while (*q == ' ') q++; if (*q == '\n') q++; nl++; if (!k && !*q) break; } alto += nl * lh; }
                fb_fill_rrect_aa(L.ax, y0, L.aw, alto, 12, 0xFF1E1540u);
                while (*s && lineas < 60) {
                    int k = 0, ult = -1; while (s[k] && s[k] != '\n' && k < 290) { buf[k] = s[k]; buf[k + 1] = 0; if (tw(buf, 13, 0) > maxw) break; if (s[k] == ' ') ult = k; k++; }
                    if (s[k] && s[k] != '\n' && ult > 0) k = ult;
                    buf[k] = 0;
                    { int q = 0; for (int z = 0; buf[z]; z++) if (buf[z] != '*') buf[q++] = buf[z]; buf[q] = 0; }
                    tx(L.ax + 18, ly, lh, buf, 13, C_TXT, 0);
                    s += k; while (*s == ' ') s++;
                    if (*s == '\n') s++;
                    ly += lh; lineas++;
                    if (!k && !*s) break;
                }
                rh = alto;
            }
            y0 += rh + 16;
        }
        wiki_bloquea();
        const struct wiki_art *a = wiki_articulo();
        if (a->ver != g_art_ver && a->md) {                     /* ha llegado otro articulo */
            g_art_ver = a->ver;
            static char ult_ruta[256];
            if (s_cmp(ult_ruta, a->ruta)) {
                s_cpy(ult_ruta, a->ruta, sizeof ult_ruta);
                if (g_nav == 1) {                                /* se apunta en el historial (lo de delante se olvida) */
                    if (g_hi + 1 >= HIST) { for (int i = 1; i < HIST; i++) g_h[i - 1] = g_h[i]; g_hi = HIST - 2; }
                    g_hi++; g_hn = g_hi + 1;
                    s_cpy(g_h[g_hi].ruta, a->ruta, sizeof g_h[0].ruta); s_cpy(g_h[g_hi].titulo, a->titulo, sizeof g_h[0].titulo); g_h[g_hi].scroll = 0;
                    g_scroll = 0;
                } else if (g_nav == 2 && g_hi >= 0) g_scroll = g_h[g_hi].scroll;
                else g_scroll = 0;
                g_nav = 0; g_hover_z = -1;
                y0 = L.cy + 20 - g_scroll;
            }
        }
        if (a->md && rm_maqueta(L.aw - 64)) {
            int ph = rm_o.height + 64;
            fb_fill_rrect_aa(L.ax, y0, L.aw, ph, 14, 0xFF000000u | C_PAPEL);
            rm_pinta(L.ax + 32, y0 + 32, L.cy, L.cy + L.ch);
            g_max_scroll = ph + (y0 + g_scroll - L.cy) + 40 - L.ch; if (g_max_scroll < 0) g_max_scroll = 0;
            if (L.tocw) {                                        /* el indice */
                int tyy = L.cy + 20;
                fb_fill_rrect_aa(L.tocx, tyy, L.tocw, 30 + g_ntoc * 26 + 10 > L.ch - 40 ? L.ch - 40 : 30 + g_ntoc * 26 + 10, 12, 0xFF000000u | C_CARD);
                tx(L.tocx + 14, tyy + 6, 22, "Contenido", 12, C_DIM, 1);
                int cur = 0; for (int i = 0; i < g_ntoc; i++) if (y0 + 32 + g_toc[i].y <= L.cy + L.ch / 4) cur = i;   /* la ultima seccion que ya ha empezado */
                for (int i = 0; i < g_ntoc; i++) {
                    int yy = tyy + 32 + i * 26; if (yy + 26 > L.cy + L.ch - 30) break;
                    if (i == cur) fb_fill_rrect_aa(L.tocx + 6, yy, L.tocw - 12, 24, 6, 0xFF1D2A40u);
                    tx_fit(L.tocx + (g_toc[i].nivel == 1 ? 14 : 24), yy, 24, g_toc[i].t, 12, i == cur ? C_TXT : C_DIM, i == cur || g_toc[i].nivel == 1, L.tocw - 34);
                }
            }
        } else {
            g_max_scroll = 0;
            if (e.cargando) { spinner(L.ax + L.aw / 2, L.cy + 90, 12, C_ACC); txc(L.ax, L.aw, L.cy + 110, 30, "Cargando el art\303\255culo\342\200\246", 14, C_DIM, 0); }
            else if (e.err[0]) { fb_fill_rrect_aa(L.ax, L.cy + 40, L.aw, 64, 12, 0xFF2A1215u); txc(L.ax, L.aw, L.cy + 40, 64, e.err, 14, C_ROJO, 1); }
        }
        if (e.err[0] && a->md && !e.cargando) {                 /* el error de lo ultimo pedido, encima (lo de antes sigue a la vista) */
            int ew = tw(e.err, 13, 1) + 40; fb_fill_rrect_aa(L.ax + (L.aw - ew) / 2, L.cy + 12, ew, 34, 17, 0xF02A1215u); txc(L.ax, L.aw, L.cy + 12, 34, e.err, 13, C_ROJO, 1);
        }
        wiki_suelta();
        if (g_scroll > g_max_scroll) g_scroll = g_max_scroll;
        if (g_max_scroll > 0) {                                  /* la barra de desplazamiento */
            int tot = g_max_scroll + L.ch, th = L.ch * L.ch / tot; if (th < 36) th = 36;
            int ty = L.cy + (L.ch - th) * g_scroll / g_max_scroll;
            fb_fill_rrect_aa(L.sbx, ty + 2, 6, th - 4, 3, g_arr_barra ? 0xE094A3B8u : 0x9064748Bu);
        }
    }
    fb_reset_clip();
    /* ---- sugerencias */
    if (g_sug_on && g_foco_q && !g_preg_modo && g_q[0]) {
        int n = g_nsug, filas = n + 1;
        int sx = L.qx, sy = L.y + 50, sw = L.qw, sh = filas * 32 + 10;
        fb_fill_rrect_aa(sx + 3, sy + 4, sw, sh, 12, 0x50000000u); fb_fill_rrect_aa(sx, sy, sw, sh, 12, 0xFF000000u | C_CARD); fb_stroke_rrect_aa(sx, sy, sw, sh, 12, 0xFF2A3548u);
        for (int i = 0; i < n; i++) {
            int yy = sy + 5 + i * 32;
            if (i == g_sug_sel) fb_fill_rrect_aa(sx + 5, yy, sw - 10, 32, 8, 0xFF1D2A40u);
            tx_fit(sx + 18, yy, 32, g_sug[i], 13, C_TXT, i == g_sug_sel, sw - 36);
        }
        int yy = sy + 5 + n * 32;
        if (g_sug_sel == n) fb_fill_rrect_aa(sx + 5, yy, sw - 10, 32, 8, 0xFF1D2A40u);
        { char t[240]; t[0] = 0;
          if (g_sug_buscando && !n) s_cat(t, "Buscando\342\200\246", sizeof t);
          else { s_cat(t, n ? "Buscar \302\253" : "Ning\303\272n t\303\255tulo empieza as\303\255: buscar \302\253", sizeof t); s_cat(t, g_q, sizeof t); s_cat(t, "\302\273", sizeof t); }
          lupa(sx + 24, yy + 16, C_DIM); tx_fit(sx + 40, yy, 32, t, 12, C_DIM, 0, sw - 56); }
    }
}

/* ---------------------------------------------------------------- raton y teclado */
static int zona_en(const struct lay *L, int mx, int my)          /* el enlace bajo el raton (-1 ninguno); con wiki_bloquea */
{
    if (g_biblio || my < L->cy || !rm_o.nz) return -1;
    int y0 = L->cy + 20 - g_scroll;
    if (g_preg_hilo || (g_resp && g_resp_listo)) return -1;     /* con la respuesta arriba el articulo se ha movido: sin enlaces */
    int ox = L->ax + 32, oy = y0 + 32;
    for (int i = 0; i < rm_o.nz; i++) {
        const struct md_zone *z = &rm_o.z[i];
        if (z->kind == MDZ_LINK && dentro(mx, my, ox + z->x, oy + z->y, z->w, z->h)) return i;
    }
    return -1;
}
int wiki_gui_click(int32_t mx, int32_t my, uint32_t x, uint32_t y, uint32_t w, uint32_t h)
{
    struct lay L; lay(&L, x, y, w, h); g_ver++;
    struct wiki_estado e; wiki_estado(&e);
    int by = L.y + 13;
    if (g_sug_on && g_foco_q && !g_preg_modo && g_q[0]) {        /* las sugerencias */
        int sy = L.y + 55;
        if (dentro(mx, my, L.qx, sy, L.qw, (g_nsug + 1) * 32)) {
            int i = (my - sy) / 32;
            if (i < g_nsug) abre(g_sug[i]); else abre(g_q);
            return 1;
        }
    }
    g_sug_on = 0;
    if (my >= by && my < by + 34) {
        if (dentro(mx, my, L.x + 12, by, 34, 34)) { historia(-1); return 1; }
        if (dentro(mx, my, L.x + 50, by, 34, 34)) { historia(1); return 1; }
        if (dentro(mx, my, L.qx, by, L.qw, 34)) {
            if (!g_foco_q || g_preg_modo) { g_foco_q = 1; g_preg_modo = 0; tf_select_all(&g_tq); }   /* el primer clic elige todo (para escribir otra cosa) */
            else tf_press(&g_tq, mx, my, keyboard_shift_held());
            if (g_q[0]) sugerencias();
            return 1;
        }
        int b = L.bx;
        if (dentro(mx, my, b, by, BW, 34)) { if (e.abierta) { if (g_hi >= 0) g_h[g_hi].scroll = g_scroll; wiki_abre_principal(); g_nav = 1; g_biblio = 0; } return 1; } b += BW + BG;
        if (dentro(mx, my, b, by, BW, 34)) { if (e.abierta) { if (g_hi >= 0) g_h[g_hi].scroll = g_scroll; wiki_abre_azar(); g_nav = 1; g_biblio = 0; } return 1; } b += BW + BG;
        if (dentro(mx, my, b, by, BW, 34)) { if (e.abierta) { g_preg_modo = !g_preg_modo; g_biblio = 0; g_foco_q = !g_preg_modo; } return 1; } b += BW + BG;
        if (dentro(mx, my, b, by, BW, 34)) { g_biblio = !g_biblio; return 1; }
        return 1;
    }
    if (g_preg_modo && my >= L.y + 60 && my < L.y + 96) {
        if (mx >= L.bx + 2 * (BW + BG)) { pregunta(); return 1; }
        tf_press(&g_tp, mx, my, keyboard_shift_held());
        return 1;
    }
    if (my < L.cy) return 1;
    g_foco_q = g_preg_modo ? 0 : g_foco_q;
    if (g_biblio || !e.abierta) {                                /* tarjetas de la biblioteca */
        int bx0 = L.ax, by0 = biblio_by0(&L, &e), cw = (L.aw - 24) / 3;
        for (int k = 0; k < 3; k++) {
            int cx = bx0 + k * (cw + 12);
            if (mx >= cx + 14 && mx < cx + cw - 14 && my >= by0 + 120 && my < by0 + 154) {
                int baja = e.bajando && !s_cmp(e.bajando_nombre, e.ofertas[k].nombre);
                int ya = e.abierta && !s_cmp(e.archivo, e.ofertas[k].nombre);
                if (baja) wiki_para_descarga(); else if (!e.bajando && !ya) wiki_descarga(k);
                return 1;
            }
        }
        int yb = by0 + 186 + ((e.bajando || e.bajado) ? 40 : 0) + (e.convirtiendo ? 40 : 0) + ((!e.abierta && e.zim_aviso[0]) ? 28 : 0) + (e.msg[0] ? 28 : 0);
        if (mx >= L.ax && mx < L.ax + 190 && my >= yb && my < yb + 34) { wiki_comprueba(); return 1; }
        return 1;
    }
    if (g_max_scroll > 0 && mx >= L.sbx - 6) {                   /* la barra: se arrastra (o salta a donde se pulsa) */
        int tot = g_max_scroll + L.ch, th = L.ch * L.ch / tot; if (th < 36) th = 36;
        int ty = L.cy + (L.ch - th) * g_scroll / g_max_scroll;
        if (my < ty || my >= ty + th) { g_scroll = (my - L.cy - th / 2) * g_max_scroll / (L.ch - th > 0 ? L.ch - th : 1); if (g_scroll < 0) g_scroll = 0; if (g_scroll > g_max_scroll) g_scroll = g_max_scroll; }
        g_arr_barra = 1; g_arr_y0 = my; g_arr_s0 = g_scroll;
        return 1;
    }
    if (L.tocw && dentro(mx, my, L.tocx, L.cy + 52, L.tocw, L.ch)) {   /* una seccion del indice */
        int i = (my - (L.cy + 52)) / 26;
        if (i >= 0 && i < g_ntoc) { g_scroll = g_toc[i].y - 12; if (g_scroll < 0) g_scroll = 0; if (g_scroll > g_max_scroll) g_scroll = g_max_scroll; }
        return 1;
    }
    {   /* un enlace */
        char href[260]; href[0] = 0;
        wiki_bloquea();
        int z = zona_en(&L, mx, my);
        if (z >= 0) { const struct md_zone *zz = &rm_o.z[z]; uint32_t n = zz->n < sizeof href - 1 ? zz->n : sizeof href - 1; for (uint32_t i = 0; i < n; i++) href[i] = rm_o.pool[zz->s + i]; href[n] = 0; }
        wiki_suelta();
        if (href[0] == 'w' && href[1] == 'i' && href[2] == 'k' && href[3] == 'i' && href[4] == ':') { abre_enlace(href + 5); return 1; }
    }
    return 1;
}
int wiki_gui_mouse(int32_t mx, int32_t my, uint32_t x, uint32_t y, uint32_t w, uint32_t h, int wheel, int held)
{
    struct lay L; lay(&L, x, y, w, h);
    int r = 0;
    if (held && g_arr_barra && g_max_scroll > 0) {
        int tot = g_max_scroll + L.ch, th = L.ch * L.ch / tot; if (th < 36) th = 36;
        int s = g_arr_s0 + (my - g_arr_y0) * g_max_scroll / (L.ch - th > 0 ? L.ch - th : 1);
        if (s < 0) s = 0;
        if (s > g_max_scroll) s = g_max_scroll;
        if (s != g_scroll) { g_scroll = s; r = 1; }
    } else if (!held && g_arr_barra) { g_arr_barra = 0; r = 1; }
    if (held && !g_arr_barra) { if (g_preg_modo) r |= tf_drag(&g_tp, mx, my, held); else r |= tf_drag(&g_tq, mx, my, held); }
    if (g_sug_on && g_q[0]) { int sy = L.y + 55; int s = dentro(mx, my, L.qx, sy, L.qw, (g_nsug + 1) * 32) ? (my - sy) / 32 : -1; if (s != g_sug_sel && s >= 0) { g_sug_sel = s; r = 1; } }
    if (wheel && my > L.cy && !g_biblio) {
        g_scroll -= rueda_px(wheel, 72); /* SOMA_928_RUEDA_UNICA */ if (g_scroll < 0) g_scroll = 0; if (g_scroll > g_max_scroll) g_scroll = g_max_scroll; r = 1;
    }
    if (!held && !g_biblio) {                                   /* el resalte del enlace bajo el raton */
        wiki_bloquea(); int z = zona_en(&L, mx, my); wiki_suelta();
        if (z != g_hover_z) { g_hover_z = z; r = 1; }
    }
    if (r) g_ver++;
    return r;
}
int wiki_gui_key(char c)
{
    g_ver++;
    int md = keyboard_last_mods(), ctrl = (md & 1) || keyboard_ctrl_held(), shift = (md & 2) || keyboard_shift_held();
    if (c == 27) {
        if (g_sug_on && g_foco_q && !g_preg_modo && g_q[0]) { g_sug_on = 0; return 1; }   /* lo que se ve, de arriba abajo */
        g_sug_on = 0;
        if (g_preg_modo) { g_preg_modo = 0; g_foco_q = 1; return 1; }
        if (g_biblio) { g_biblio = 0; return 1; }
        return 0;
    }
    if (g_preg_modo) { int r = tf_key(&g_tp, c, ctrl, shift); if (r == TF_ENTER) pregunta(); return 1; }
    if (g_sug_on && g_q[0] && (c == 14 || c == 16)) {
        g_sug_sel += c == 14 ? 1 : -1;
        if (g_sug_sel < 0) g_sug_sel = 0;
        if (g_sug_sel > g_nsug) g_sug_sel = g_nsug;
        return 1;
    }
    if (c == 16 || c == 14) { g_scroll += c == 14 ? 60 : -60; if (g_scroll < 0) g_scroll = 0; if (g_scroll > g_max_scroll) g_scroll = g_max_scroll; return 1; }
    if (c == 28 || c == 29) { g_scroll += c == 29 ? 500 : -500; if (g_scroll < 0) g_scroll = 0; if (g_scroll > g_max_scroll) g_scroll = g_max_scroll; return 1; }
    if (c == '\b' && !g_foco_q) { historia(-1); return 1; }    /* Retroceso con el articulo: atras */
    g_foco_q = 1;
    int r = tf_key(&g_tq, c, ctrl, shift);
    if (r == TF_ENTER) {
        if (g_sug_on && g_sug_sel >= 0 && g_sug_sel < g_nsug) abre(g_sug[g_sug_sel]);
        else if (g_q[0]) abre(g_nsug && !s_cmp(g_sug_q, g_q) ? g_sug[0] : g_q);   /* Intro: lo mas parecido */
        return 1;
    }
    if (r == TF_EDIT) sugerencias();
    return 1;
}
int wiki_gui_clip_op(int op) { g_ver++; if (g_preg_modo) tf_clip(&g_tp, op); else { tf_clip(&g_tq, op); sugerencias(); } return 1; }
void wiki_gui_muestra(const char *titulo)
{
    if (!g_ini) wiki_gui_init();
    struct wiki_estado e; wiki_estado(&e);
    if (titulo && titulo[0]) { if (e.abierta) { g_pedir_principal = 0; abre(titulo); } else s_cpy(g_pend_tit, titulo, sizeof g_pend_tit); }
    g_ver++;
}
