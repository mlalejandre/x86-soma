/* SOMA_368_DOCUMENTOS: ver doc_gui.h. Las zonas pulsables se anotan al pintar (g_hit) y el clic las lee (la ultima gana).
 * Maquetacion: cada parrafo se parte en lineas con su fuente (la del estilo, con negrita/cursiva por caracter) y las lineas se
 * reparten en paginas A4. Los cortes de cada parrafo se guardan con un resumen de su contenido: al escribir solo se rehace el
 * parrafo tocado. El PDF se pinta con la misma maquetacion a 192 ppp. */
#include <stdint.h>
#include <stddef.h>
#include "doc_gui.h"
#include "doc.h"
#include "doc_core.h"
#include "doc_ia.h"
#include "fb.h"
#include "web_font.h"
#include "gui_font.h"
#include "textfield.h"
#include "clipboard.h"
#include "mem.h"
#include "idt.h"
#include "fs.h"
#include "medios.h"
#include "pdfw.h"

extern int keyboard_ctrl_held(void);
extern int keyboard_shift_held(void);

#define K_WIN   0x000C111Bu
#define K_BAR   0x00131A27u
#define K_LINE  0x00212B3Bu
#define K_TXT   0x00E5EAF2u
#define K_DIM   0x008592A8u
#define K_FAINT 0x00566379u
#define K_ACC   0x003B82F6u          /* el color del icono */
#define K_ACC2  0x0038BDF8u
#define K_RED   0x00EF4444u
#define K_DESK  0x001B2230u          /* alrededor de las paginas */
#define P_TXT   0x00161616u
#define P_SEL   0x00B4D5FEu
#define P_DIM   0x00666C75u

#define TB_H  46
#define ST_H  24
#define BAR_H 48
#define GAP   22
#define PANEL_W 390
/* la pagina a 100 %: A4 a 96 ppp y margenes de 2,4 cm */
#define PAG_W 794
#define PAG_H 1123
#define MAR_X 90
#define MAR_Y 90

static uint32_t sl(const char *s) { uint32_t n = 0; while (s && s[n]) n++; return n; }
static void cat(char *d, const char *s, int max) { int i = (int)sl(d), j = 0; while (s && s[j] && i + 1 < max) d[i++] = s[j++]; if (max > 0) d[i] = 0; }
static void cpy(char *d, const char *s, int max) { if (max <= 0) return; d[0] = 0; cat(d, s, max); }
static void num(char *d, int max, int64_t v) { char t[24]; int n = 0; uint64_t u = v < 0 ? (uint64_t)(-v) : (uint64_t)v; if (v < 0) cat(d, "-", max); do { t[n++] = (char)('0' + u % 10); u /= 10; } while (u && n < 22); char r[24]; for (int i = 0; i < n; i++) r[i] = t[n - 1 - i]; r[n] = 0; cat(d, r, max); }
static char baja(char c) { return (c >= 'A' && c <= 'Z') ? (char)(c + 32) : c; }
static int termina(const char *s, const char *suf) { int a = (int)sl(s), b = (int)sl(suf); if (b > a) return 0; for (int i = 0; i < b; ++i) if (baja(s[a - b + i]) != suf[i]) return 0; return 1; }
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

/* ---------------------------------------------------------------- zonas pulsables */
enum { H_NADA, H_BOTON, H_MENU_IT, H_PAG, H_BARRA, H_BARRA2, H_BARRA_OK, H_BARRA_ALT, H_SUG, H_CHIP, H_IA_BTN, H_IA_TXT, H_VBAR };
struct hit { int x, y, w, h, tipo, val; };
#define MAXH 300
static struct hit g_hit[MAXH]; static int g_nh;
static void hit(int x, int y, int w, int h, int tipo, int val) { if (g_nh < MAXH) { struct hit *t = &g_hit[g_nh++]; t->x = x; t->y = y; t->w = w; t->h = h; t->tipo = tipo; t->val = val; } }
enum { B_ARCHIVO = 1, B_DESHACER, B_REHACER, B_ESTILO, B_NEGRITA, B_CURSIVA, B_SUBRAYADO, B_TACHADO, B_IZQ, B_CENTRO, B_DER, B_JUST, B_VINETAS, B_NUMERADA,
       B_BUSCAR, B_IA, B_ZMENOS, B_ZMAS, B_PDF };
enum { M_NADA, M_ARCHIVO, M_ESTILO, M_CTX };
enum { A_NUEVO = 1, A_ABRIR, A_GUARDAR, A_GUARDAR_COMO, A_PDF, A_EXP_DOCX, A_EXP_ODT, A_EXP_MD, A_EXP_TXT, A_CERRAR, A_DOC0 = 20,
       A_ESTILO0 = 40, A_CORTAR = 60, A_COPIAR, A_PEGAR, A_TODO, A_IA_CORRIGE };
enum { BA_NADA, BA_ABRIR, BA_GUARDAR, BA_BUSCAR, BA_IA };
enum { IA_INSERTA = 1, IA_REEMPLAZA, IA_COPIA, IA_CIERRA, IA_REPITE };
enum { F_NADA, F_BARRA, F_BARRA2 };

/* ---------------------------------------------------------------- estado */
static int g_init, g_doc = -1;
static uint32_t g_ver = 1, g_ver_doc, g_ia_ver_vista;
static char g_msg[240]; static uint64_t g_msg_t; static int g_msg_err;
static struct dc_pos g_cur, g_anc;                     /* cursor y ancla de la seleccion */
static int g_xdeseado = -1;                            /* para subir y bajar */
static uint8_t g_fmt; static int g_fmt_ok;             /* formato para lo que se escriba (tras pulsar B sin seleccion) */
static struct { struct dc_pos cur, anc; int scroll; } g_vista[DOC_ABIERTOS];
static int g_scroll, g_seguir, g_zoom = 100, g_z = 100;
static int g_menu, g_menu_x, g_menu_y;
struct mitem { char t[72]; int id; int on; };
static struct mitem g_mi[36]; static int g_nmi;
static int g_barra, g_foco;
static struct tfield g_tbarra, g_tbarra2;
static char g_bbarra[400], g_bbarra2[400];
static char g_sug[10][160]; static int g_nsug;
static int g_cerrar_armado;
static int g_racha = 1;                                 /* deshacer: cada palabra que se escribe es un paso */
static uint8_t g_u8[4]; static int g_u8n, g_u8need;
static uint64_t g_ult_clic; static int g_nclics; static int g_ult_x, g_ult_y;
static int g_arrastra, g_held_ant;
static int g_ia_panel, g_ia_scroll; static int g_ia_sel; static struct dc_pos g_ia_a, g_ia_b; static uint32_t g_ia_docver; static int g_ia_doc = -1;
static char g_ia_orden[400];
/* copiar con formato dentro de SOMA: vale mientras el portapapeles no cambie */
static struct dc_doc g_clip_doc; static int g_clip_hay; static uint32_t g_clip_seq;
/* geometria del ultimo pintado */
static int g_wx, g_wy, g_ww, g_wh, g_ax, g_ay, g_aw, g_ah, g_px0;    /* g_px0: x de las paginas */

static void avisa_t(const char *m, int err) { cpy(g_msg, m, sizeof g_msg); for (char *z = g_msg; *z; ++z) if (*z == '\n') *z = ' '; g_msg_t = timer_get_uptime_ms(); g_msg_err = err; ++g_ver; }
static void avisa(const char *m) { avisa_t(m, 0); }
static void error(const char *m) { avisa_t(m, 1); }
static struct dc_doc *D(void) { return doc_doc(g_doc); }

/* ---------------------------------------------------------------- estilos y medidas */
struct est { int px, antes, despues, izq, der, fl; };
static const struct est EST[DCE_N] = {
    { 15, 0, 9, 0, 0, 0 }, { 28, 16, 10, 0, 0, WF_BOLD }, { 22, 14, 8, 0, 0, WF_BOLD }, { 18, 12, 6, 0, 0, WF_BOLD },
    { 15, 0, 4, 34, 0, 0 }, { 15, 0, 4, 34, 0, 0 }, { 15, 6, 12, 40, 40, WF_ITALIC } };
static int zs(int v, int z) { return (v * z + 50) / 100; }
static int fl_de(uint8_t f, int estilo)
{
    int fl = WF_RAW | WF_LIB | EST[estilo].fl;
    if (f & DCF_B) fl |= WF_BOLD;
    if (f & DCF_I) fl ^= WF_ITALIC;
    return fl;
}
/* ancho de [a, b) en 1/64 px (tabulador = hasta 4 espacios de ancho fijo) */
static int32_t mide(const struct dc_par *p, uint32_t a, uint32_t b, int px)
{
    int32_t w = 0;
    while (a < b) {
        if (p->t[a] == '\t') { w += px * 64 * 2; a++; continue; }
        uint8_t f = p->f[a]; uint32_t e = a; while (e < b && p->f[e] == f && p->t[e] != '\t') e++;
        w += has_wf() ? wf_width64(p->t + a, e - a, px, fl_de(f, p->estilo)) : (int32_t)(e - a) * 8 * 64;
        a = e;
    }
    return w;
}

/* ---------------------------------------------------------------- maquetacion */
struct lin { uint32_t p, o0, o1; int32_t y, pag, x0, ancho, w; int16_t h, asc, px; uint8_t ultima, corte; };
struct pcache { uint64_t h; uint32_t nl; uint32_t *c; };         /* c: nl x (o0, o1, w, corte) */
struct maq {
    int z, cw, ch; uint32_t ver; int doc;
    struct lin *l; uint32_t nl, capl;
    struct pcache *pc; uint32_t npc, cappc;
    uint32_t *l0; uint32_t *numero; uint32_t capp;              /* primera linea de cada parrafo; numero de la lista numerada */
    int npag;
};
static struct maq g_maq;
static uint64_t resumen(const struct dc_par *p, int cw, int z)
{
    uint64_t h = 1469598103934665603ull;
    for (uint32_t i = 0; i < p->n; i++) { h ^= (uint8_t)p->t[i]; h *= 1099511628211ull; h ^= p->f[i]; h *= 1099511628211ull; }
    h ^= (uint64_t)p->estilo << 40 ^ (uint64_t)(uint32_t)cw << 8 ^ (uint64_t)(uint32_t)z << 48 ^ p->n;
    return h * 1099511628211ull;
}
static void pc_libera(struct pcache *c) { if (c->c) kfree(c->c); c->c = 0; c->nl = 0; }
/* corta el parrafo en lineas de ancho W (px) */
static int corta(const struct dc_par *p, int W, int px, struct pcache *out)
{
    uint32_t cap = 8, nl = 0; uint32_t *c = (uint32_t *)kmalloc(cap * 4 * sizeof(uint32_t)); if (!c) return -1;
    int32_t W64 = W * 64;
    uint32_t o = 0;
    for (;;) {
        uint32_t ini = o, i = o; int32_t x = 0; int corte = 0;
        while (i < p->n) {
            uint32_t j = i; while (j < p->n && p->t[j] != ' ' && p->t[j] != '\t') j = dc_sig(p, j);
            int32_t ww = mide(p, i, j, px);
            if (x + ww > W64 && x > 0) break;
            if (ww > W64 && x == 0) {                                /* palabra mas larga que la linea: por caracteres */
                uint32_t k = i; int32_t acc = 0;
                while (k < j) { uint32_t kn = dc_sig(p, k); int32_t cwk = mide(p, k, kn, px); if (acc + cwk > W64 && k > i) break; acc += cwk; k = kn; }
                i = k; corte = 1; break;
            }
            x += ww; i = j;
            while (i < p->n && (p->t[i] == ' ' || p->t[i] == '\t')) { x += mide(p, i, i + 1, px); i++; }
        }
        uint32_t fin = i, e = fin; while (e > ini && p->t[e - 1] == ' ') e--;
        if (nl == cap) { uint32_t *nc = (uint32_t *)kmalloc(cap * 2 * 4 * sizeof(uint32_t)); if (!nc) { kfree(c); return -1; } memcpy(nc, c, cap * 4 * sizeof(uint32_t)); kfree(c); c = nc; cap *= 2; }
        c[nl * 4] = ini; c[nl * 4 + 1] = fin; c[nl * 4 + 2] = (uint32_t)((mide(p, ini, e, px) + 63) / 64); c[nl * 4 + 3] = (uint32_t)corte; nl++;
        if (fin >= p->n || fin == ini) break;
        o = fin;
    }
    out->c = c; out->nl = nl;
    return 0;
}
static int maq_hueco(struct maq *m, uint32_t nl, uint32_t np)
{
    if (nl > m->capl) { uint32_t c = m->capl ? m->capl : 256; while (c < nl) c *= 2; struct lin *x = (struct lin *)kmalloc(c * sizeof *x); if (!x) return -1; if (m->l) kfree(m->l); m->l = x; m->capl = c; }
    if (np + 1 > m->capp) { uint32_t c = m->capp ? m->capp : 256; while (c < np + 1) c *= 2; uint32_t *a = (uint32_t *)kmalloc(c * 4), *b = (uint32_t *)kmalloc(c * 4); if (!a || !b) { if (a) kfree(a); if (b) kfree(b); return -1; } if (m->l0) kfree(m->l0); if (m->numero) kfree(m->numero); m->l0 = a; m->numero = b; m->capp = c; }
    return 0;
}
static void maq_libera(struct maq *m)
{
    for (uint32_t i = 0; i < m->npc; i++) pc_libera(&m->pc[i]);
    if (m->pc) kfree(m->pc);
    if (m->l) kfree(m->l);
    if (m->l0) kfree(m->l0);
    if (m->numero) kfree(m->numero);
    memset(m, 0, sizeof *m);
}
static int maqueta(struct maq *m, const struct dc_doc *d, int z)
{
    int cw = zs(PAG_W - 2 * MAR_X, z), ch = zs(PAG_H - 2 * MAR_Y, z);
    /* cortes: se reaprovechan los de los parrafos que no han cambiado (aunque se hayan movido uno o dos sitios) */
    struct pcache *nc = (struct pcache *)kmalloc((d->np ? d->np : 1) * sizeof *nc); if (!nc) return -1;
    memset(nc, 0, (d->np ? d->np : 1) * sizeof *nc);
    uint32_t j = 0, total = 0;
    for (uint32_t i = 0; i < d->np; i++) {
        const struct dc_par *p = &d->p[i];
        const struct est *e = &EST[p->estilo < DCE_N ? p->estilo : 0];
        int W = cw - zs(e->izq + e->der, z); if (W < 40) W = 40;
        uint64_t h = resumen(p, W, z);
        int hecho = 0;
        for (uint32_t k = j; k < m->npc && k < j + 3; k++) if (m->pc[k].c && m->pc[k].h == h) { nc[i] = m->pc[k]; m->pc[k].c = 0; j = k + 1; hecho = 1; break; }
        if (!hecho) { if (corta(p, W, zs(e->px, z), &nc[i])) { for (uint32_t k = 0; k < i; k++) pc_libera(&nc[k]); kfree(nc); return -1; } nc[i].h = h; }
        total += nc[i].nl;
    }
    for (uint32_t k = 0; k < m->npc; k++) pc_libera(&m->pc[k]);
    if (m->pc) kfree(m->pc);
    m->pc = nc; m->npc = d->np; m->cappc = d->np;
    if (maq_hueco(m, total, d->np)) return -1;
    /* lineas y paginas */
    int32_t y = 0, pag = 0; uint32_t L = 0, n = 0;
    for (uint32_t i = 0; i < d->np; i++) {
        const struct dc_par *p = &d->p[i];
        const struct est *e = &EST[p->estilo < DCE_N ? p->estilo : 0];
        int px = zs(e->px, z), lh = zs(e->px * 140 / 100, z), asc = has_wf() ? wf_ascent(px) : px;
        if (lh < px + 2) lh = px + 2;
        n = p->estilo == DCE_NUMERADA ? n + 1 : 0; m->numero[i] = n;
        if (y > 0) y += zs(e->antes, z);
        m->l0[i] = L;
        for (uint32_t k = 0; k < nc[i].nl; k++) {
            if (y + lh > ch && y > 0) { pag++; y = 0; }
            struct lin *l = &m->l[L++];
            l->p = i; l->o0 = nc[i].c[k * 4]; l->o1 = nc[i].c[k * 4 + 1]; l->w = (int32_t)nc[i].c[k * 4 + 2]; l->corte = (uint8_t)nc[i].c[k * 4 + 3];
            l->y = y; l->pag = pag; l->h = (int16_t)lh; l->asc = (int16_t)(asc + (lh - px) / 2); l->px = (int16_t)px;
            l->x0 = zs(e->izq, z); l->ancho = cw - zs(e->izq + e->der, z); l->ultima = k + 1 == nc[i].nl;
            y += lh;
        }
        y += zs(e->despues, z);
    }
    m->l0[d->np] = L;
    m->nl = L; m->npag = pag + 1; m->z = z; m->cw = cw; m->ch = ch;
    return 0;
}
/* x (px, desde el borde izquierdo del texto) de la posicion o en la linea l; extra: lo que se reparte por espacio al justificar */
static int lin_x0(const struct dc_par *p, const struct lin *l, int *extra64, int *nesp)
{
    int libre = l->ancho - l->w; if (libre < 0) libre = 0;
    *extra64 = 0; if (nesp) *nesp = 0;
    switch (p->alin) {
    case DCA_CENTRO: return l->x0 + libre / 2;
    case DCA_DER: return l->x0 + libre;
    case DCA_JUST:
        if (!l->ultima && !l->corte) {
            uint32_t e = l->o1; while (e > l->o0 && p->t[e - 1] == ' ') e--;
            int k = 0; for (uint32_t i = l->o0; i < e; i++) if (p->t[i] == ' ') k++;
            if (k) { *extra64 = libre * 64 / k; if (nesp) *nesp = k; }
        }
        return l->x0;
    default: return l->x0;
    }
}
static int pos_x(const struct dc_par *p, const struct lin *l, uint32_t o)
{
    int ex; int x = lin_x0(p, l, &ex, 0);
    if (o > l->o1) o = l->o1;
    int esp = 0; if (ex) { uint32_t e = l->o1; while (e > l->o0 && p->t[e - 1] == ' ') e--; for (uint32_t i = l->o0; i < o && i < e; i++) if (p->t[i] == ' ') esp++; }
    return x + (int)((mide(p, l->o0, o, l->px) + (int32_t)esp * ex) / 64);
}
static uint32_t pos_de_x(const struct dc_par *p, const struct lin *l, int x)
{
    uint32_t o = l->o0, mejor = l->o0; int dmejor = 1 << 30;
    uint32_t fin = l->o1; if (!l->ultima && fin > l->o0) { uint32_t a = dc_ant(p, fin); if (p->t[a] == ' ') fin = a; else if (l->corte) fin = l->o1; }
    for (;;) {
        int d = pos_x(p, l, o) - x; if (d < 0) d = -d;
        if (d < dmejor) { dmejor = d; mejor = o; }
        if (o >= fin) break;
        o = dc_sig(p, o);
    }
    return mejor;
}
/* linea donde cae la posicion */
static uint32_t lin_de(const struct maq *m, struct dc_pos x)
{
    if (!m->nl) return 0;
    if (x.p >= m->npc) return m->nl - 1;
    uint32_t a = m->l0[x.p], b = m->l0[x.p + 1];
    uint32_t r = a;
    for (uint32_t k = a; k < b; k++) if (m->l[k].o0 <= x.o) r = k;
    return r;
}
/* pagina y altura en pantalla */
static int pag_y(int pag) { return GAP + pag * (zs(PAG_H, g_z) + GAP); }

/* ---------------------------------------------------------------- pintar el documento */
static int sel(struct dc_pos *a, struct dc_pos *b)
{
    *a = g_cur; *b = g_anc;
    if (dc_pos_cmp(*a, *b) > 0) { struct dc_pos t = *a; *a = *b; *b = t; }
    return dc_pos_cmp(*a, *b) != 0;
}
/* una linea con su origen en (ox, oy) = esquina del texto de la pagina */
static void pinta_linea(const struct dc_doc *d, const struct maq *m, const struct lin *l, int ox, int oy, int con_sel)
{
    const struct dc_par *p = &d->p[l->p];
    int by = oy + l->y + l->asc;
    if (con_sel) {
        struct dc_pos a, b;
        if (sel(&a, &b)) {
            struct dc_pos la = { l->p, l->o0 }, lb = { l->p, l->o1 };
            if (dc_pos_cmp(b, la) > 0 && dc_pos_cmp(a, lb) <= 0) {
                uint32_t s0 = dc_pos_cmp(a, la) > 0 ? a.o : l->o0, s1 = dc_pos_cmp(b, lb) < 0 ? b.o : l->o1;
                int x0 = ox + pos_x(p, l, s0), x1 = ox + pos_x(p, l, s1);
                if (l->ultima && dc_pos_cmp(b, lb) > 0) x1 += zs(6, m->z);         /* el salto de parrafo seleccionado */
                rect(x0, oy + l->y, x1 - x0, l->h, P_SEL);
            }
        }
    }
    if (l->o0 == 0) {                                                /* viñeta o numero, y la raya de las citas */
        if (p->estilo == DCE_VINETA) { int r = zs(3, m->z); if (r < 2) r = 2; fb_fill_rrect_aa(ox + l->x0 - zs(18, m->z), by - l->px / 3 - r, 2 * r, 2 * r, r, 0xFF000000u | P_TXT); }
        else if (p->estilo == DCE_NUMERADA) { char n[16]; n[0] = 0; num(n, sizeof n, m->numero[l->p]); cat(n, ".", sizeof n); int w = has_wf() ? wf_width(n, sl(n), l->px, WF_RAW | WF_LIB) : 16; if (has_wf()) wf_draw(ox + l->x0 - zs(8, m->z) - w, by, n, sl(n), l->px, P_TXT, WF_RAW | WF_LIB, 255); }
    }
    if (p->estilo == DCE_CITA) rect(ox + zs(14, m->z), oy + l->y, zs(3, m->z) < 2 ? 2 : zs(3, m->z), l->h, 0x00C4CAD3u);
    uint32_t col = p->estilo == DCE_CITA ? 0x00444A53u : P_TXT;
    for (uint32_t a = l->o0; a < l->o1; ) {
        if (p->t[a] == ' ' || p->t[a] == '\t') { a++; continue; }
        uint8_t f = p->f[a]; uint32_t e = a; while (e < l->o1 && p->f[e] == f && p->t[e] != ' ' && p->t[e] != '\t') e = dc_sig(p, e);
        int x = ox + pos_x(p, l, a);
        if (has_wf()) wf_draw(x, by, p->t + a, e - a, l->px, col, fl_de(f, p->estilo), 255);
        else font_draw_string((uint32_t)(x < 0 ? 0 : x), (uint32_t)(by - 10 < 0 ? 0 : by - 10), p->t + a, col, 1);
        if (f & (DCF_U | DCF_S)) {
            uint32_t e2 = e; while (e2 < l->o1 && p->t[e2] == ' ' && e2 + 1 < l->o1 && p->f[e2] == f && p->f[e2 + 1] == f && p->t[e2 + 1] != ' ') e2++;   /* la raya sigue por el espacio entre palabras con el mismo formato */
            int x1 = ox + pos_x(p, l, e2), g = l->px / 14 < 1 ? 1 : l->px / 14;
            if (f & DCF_U) rect(x, by + g + 1, x1 - x, g, col);
            if (f & DCF_S) rect(x, by - l->px * 3 / 10, x1 - x, g, col);
        }
        a = e;
    }
}
static void pinta_pagina(const struct dc_doc *d, const struct maq *m, int pag, int px, int py, int clipy0, int clipy1, int con_sel)
{
    int ox = px + zs(MAR_X, m->z), oy = py + zs(MAR_Y, m->z);
    /* las lineas de esa pagina (estan en orden) */
    uint32_t lo = 0, hi = m->nl;
    while (lo < hi) { uint32_t mid = (lo + hi) / 2; if (m->l[mid].pag < pag) lo = mid + 1; else hi = mid; }
    for (uint32_t k = lo; k < m->nl && m->l[k].pag == pag; k++) {
        const struct lin *l = &m->l[k];
        if (oy + l->y + l->h < clipy0 || oy + l->y > clipy1) continue;
        pinta_linea(d, m, l, ox, oy, con_sel);
    }
}
static void cursor_xy(const struct dc_doc *d, int *cx, int *cy, int *chh)
{
    struct maq *m = &g_maq; *cx = *cy = *chh = 0;
    if (!m->nl) return;
    struct dc_pos c = dc_ajusta(d, g_cur);
    const struct lin *l = &m->l[lin_de(m, c)];
    *cx = g_px0 + zs(MAR_X, g_z) + pos_x(&d->p[l->p], l, c.o);
    *cy = g_ay - g_scroll + pag_y(l->pag) + zs(MAR_Y, g_z) + l->y;
    *chh = l->h;
}
static void pinta_documento(int x, int y, int w, int h, int focused)
{
    struct dc_doc *d = D();
    rect(x, y, w, h, K_DESK);
    g_ax = x; g_ay = y; g_aw = w; g_ah = h;
    int z = g_zoom; while (z > 30 && zs(PAG_W, z) + 2 * GAP > w) z -= 5;
    if (z != g_z || g_maq.ver != doc_version() || g_maq.doc != g_doc || g_maq.z != z || !g_maq.l) {
        g_z = z;
        if (maqueta(&g_maq, d, z)) { tx(x + 20, y + 20, 30, "Sin memoria para maquetar el documento.", 14, K_RED, 0); return; }
        g_maq.ver = doc_version(); g_maq.doc = g_doc;
    }
    int PH = zs(PAG_H, g_z), PW = zs(PAG_W, g_z);
    int total = pag_y(g_maq.npag);
    /* el cursor a la vista */
    if (g_seguir) {
        g_seguir = 0;
        int cx, cy, chh; g_px0 = x + (w - PW) / 2; int sy = g_scroll; g_scroll = 0; cursor_xy(d, &cx, &cy, &chh); g_scroll = sy;
        int top = cy - y;
        if (top - 40 < g_scroll) g_scroll = top - 40;
        if (top + chh + 40 > g_scroll + h) g_scroll = top + chh + 40 - h;
    }
    if (g_scroll > total - h) g_scroll = total - h;
    if (g_scroll < 0) g_scroll = 0;
    g_px0 = x + (w - PW) / 2;
    fb_set_clip(x, y, w, h);
    for (int pg = 0; pg < g_maq.npag; pg++) {
        int py = y - g_scroll + pag_y(pg);
        if (py > y + h) break;
        if (py + PH < y) continue;
        fb_draw_shadow(g_px0, py, PW, PH, 2, 10, 3, 0x55000000u);
        rect(g_px0, py, PW, PH, 0x00FFFFFFu);
        hit(g_px0, py, PW, PH, H_PAG, pg);
        pinta_pagina(d, &g_maq, pg, g_px0, py, y, y + h, 1);
        if (g_maq.npag > 1) { char t[24]; t[0] = 0; num(t, sizeof t, pg + 1); int tw_ = tw(t, 11, 0); tx(g_px0 + PW - zs(MAR_X, g_z) / 2 - tw_ / 2, py + PH - zs(MAR_Y, g_z) / 2 - 10, 20, t, 11, 0x00A0A6AFu, 0); }
    }
    /* cursor (sin foco, gris) */
    { int cx, cy, chh; cursor_xy(d, &cx, &cy, &chh); if (chh) rect(cx, cy + 1, g_z >= 150 ? 2 : 1 + (g_z >= 100), chh - 2, focused ? 0x00101010u : 0x00A0A0A0u); }
    /* barra de desplazamiento */
    if (total > h) {
        int bh = h * h / total; if (bh < 30) bh = 30;
        int by = y + (int)((int64_t)(h - bh) * g_scroll / (total - h));
        fb_fill_rrect_aa(x + w - 9, by, 6, bh, 3, 0x66FFFFFFu);
        hit(x + w - 14, y, 14, h, H_VBAR, 0);
    }
    fb_reset_clip();
}

/* ---------------------------------------------------------------- PDF */
uint8_t *doc_gui_pdf(const struct dc_doc *d, const char *titulo, uint32_t *n, int *paginas)
{
    *n = 0; if (paginas) *paginas = 0;
    struct maq m; memset(&m, 0, sizeof m);
    int z = 200;                                                      /* 192 ppp */
    if (maqueta(&m, d, z)) { maq_libera(&m); return 0; }
    int W = zs(PAG_W, z), H = zs(PAG_H, z);
    uint32_t *px = (uint32_t *)kmalloc((size_t)W * (size_t)H * 4u);
    struct pdfw *pdf = pdfw_new(titulo, "SOMA Documentos");
    int ok = px && pdf;
    for (int pg = 0; ok && pg < m.npag; pg++) {
        fb_target_begin(px, (uint32_t)W, (uint32_t)H);
        fb_fill_rect(0, 0, (uint32_t)W, (uint32_t)H, 0x00FFFFFFu);
        pinta_pagina(d, &m, pg, 0, 0, 0, H, 0);
        if (m.npag > 1) { char t[24]; t[0] = 0; num(t, sizeof t, pg + 1); if (has_wf()) wf_draw(W - zs(MAR_X, z) / 2 - wf_width(t, sl(t), 22, WF_RAW | WF_LIB) / 2, H - zs(MAR_Y, z) / 2, t, sl(t), 22, 0x00808080u, WF_RAW | WF_LIB, 255); }
        fb_target_end();
        for (int i = 0; i < W * H; i++) px[i] |= 0xFF000000u;
        if (pdfw_page(pdf, px, W, H, 595, 842) != 0) ok = 0;
    }
    if (paginas) *paginas = m.npag;
    maq_libera(&m);
    if (px) kfree(px);
    if (!ok) { if (pdf) pdfw_free(pdf); return 0; }
    return pdfw_finish(pdf, n);
}

/* ---------------------------------------------------------------- documento actual */
static void guarda_vista(void) { if (g_doc >= 0 && g_doc < DOC_ABIERTOS) { g_vista[g_doc].cur = g_cur; g_vista[g_doc].anc = g_anc; g_vista[g_doc].scroll = g_scroll; } }
static void pon_doc(int i)
{
    if (i == g_doc) return;
    guarda_vista(); g_doc = i;
    if (i >= 0 && i < DOC_ABIERTOS) { g_cur = g_vista[i].cur; g_anc = g_vista[i].anc; g_scroll = g_vista[i].scroll; }
    g_fmt_ok = 0; g_xdeseado = -1; ++g_ver;
}
static int asegura_doc(void)
{
    int a = doc_actual();
    if (a < 0) { a = doc_nuevo(0); if (a < 0) return -1; memset(&g_vista[a], 0, sizeof g_vista[a]); }
    if (a != g_doc) pon_doc(a);
    struct dc_doc *d = D(); if (!d) return -1;
    g_cur = dc_ajusta(d, g_cur); g_anc = dc_ajusta(d, g_anc);
    /* la orden `documento` (o el agente) puede haber cambiado el documento desde el ultimo pintado: la maquetacion, al dia */
    if (g_maq.l && (g_maq.ver != doc_version() || g_maq.doc != g_doc)) { if (maqueta(&g_maq, d, g_z) == 0) { g_maq.ver = doc_version(); g_maq.doc = g_doc; } else { maq_libera(&g_maq); } }
    return 0;
}
void doc_gui_init(void)
{
    if (g_init) return;
    g_init = 1; memset(g_vista, 0, sizeof g_vista);
    tf_init(&g_tbarra, g_bbarra, sizeof g_bbarra, 0); tf_init(&g_tbarra2, g_bbarra2, sizeof g_bbarra2, 0);
}
uint32_t doc_gui_version(void) { return g_ver + doc_version() * 7u + doc_ia_version() * 13u; }
int doc_gui_tick(void)
{
    int r = 0;
    if (g_msg[0] && timer_get_uptime_ms() - g_msg_t > (g_msg_err ? 12000u : 6000u)) { g_msg[0] = 0; r = 1; }
    if (doc_version() != g_ver_doc) { g_ver_doc = doc_version(); r = 1; }
    if (doc_ia_version() != g_ia_ver_vista) { g_ia_ver_vista = doc_ia_version(); r = 1; }
    if (r) ++g_ver;
    return r;
}

/* ---------------------------------------------------------------- editar */
static int g_tipo_paso;
static void cambio(void) { doc_toca(g_doc); g_seguir = 1; g_xdeseado = -1; ++g_ver; }
static void paso(int tipo) { doc_paso(g_doc, tipo); g_tipo_paso = tipo; }
static void mueve_a(struct dc_pos x, int extiende) { g_cur = dc_ajusta(D(), x); if (!extiende) g_anc = g_cur; g_fmt_ok = 0; g_seguir = 1; ++g_ver; }
static int borra_sel(void)
{
    struct dc_pos a, b; if (!sel(&a, &b)) return 0;
    g_cur = g_anc = dc_borra(D(), a, b);
    return 1;
}
static void escribe(const char *s, uint32_t n)
{
    struct dc_doc *d = D(); struct dc_pos a, b;
    int haysel = sel(&a, &b);
    int espacio = n == 1 && (s[0] == ' ' || s[0] == '\t');
    paso(haysel ? 0 : 100 + g_racha);
    if (espacio) g_racha++;                                           /* la palabra siguiente es otro paso */
    uint8_t f = g_fmt_ok ? g_fmt : dc_formato_en(d, haysel ? a : g_cur);
    if (haysel) borra_sel();
    g_cur = g_anc = dc_inserta(d, g_cur, s, n, f);
    if (g_fmt_ok) { /* sigue valiendo para lo que se escriba a continuacion */ }
    cambio();
}
static void intro(void)
{
    struct dc_doc *d = D(); paso(0); g_racha++;
    borra_sel();
    uint8_t f = dc_formato_en(d, g_cur);
    g_cur = g_anc = dc_parte(d, g_cur);
    if (g_fmt_ok) g_fmt = f;
    cambio();
}
static void borra(int adelante)
{
    struct dc_doc *d = D();
    struct dc_pos a, b;
    if (sel(&a, &b)) { paso(0); borra_sel(); g_racha++; cambio(); return; }
    struct dc_pos c = g_cur;
    if (!adelante) {
        if (c.o == 0) {
            if (d->p[c.p].estilo != DCE_NORMAL && (d->p[c.p].estilo == DCE_VINETA || d->p[c.p].estilo == DCE_NUMERADA || d->p[c.p].estilo == DCE_CITA)) { paso(0); d->p[c.p].estilo = DCE_NORMAL; cambio(); return; }   /* Retroceso al principio de un elemento: deja de serlo */
            if (c.p == 0) return;
            struct dc_pos x = { c.p - 1, d->p[c.p - 1].n };
            paso(0); g_cur = g_anc = dc_borra(d, x, c); cambio(); return;
        }
        struct dc_pos x = { c.p, dc_ant(&d->p[c.p], c.o) };
        paso(1); g_cur = g_anc = dc_borra(d, x, c); cambio(); return;
    }
    struct dc_pos x;
    if (c.o >= d->p[c.p].n) { if (c.p + 1 >= d->np) return; x.p = c.p + 1; x.o = 0; paso(0); }
    else { x.p = c.p; x.o = dc_sig(&d->p[c.p], c.o); paso(2); }
    g_cur = g_anc = dc_borra(d, c, x); cambio();
}
static void formato(uint8_t mask)
{
    struct dc_doc *d = D(); struct dc_pos a, b;
    if (!sel(&a, &b)) {                                               /* sin seleccion: vale para lo que se escriba */
        uint8_t f = g_fmt_ok ? g_fmt : dc_formato_en(d, g_cur);
        g_fmt = f ^ mask; g_fmt_ok = 1; ++g_ver; return;
    }
    int on = !dc_tiene(d, a, b, mask);
    paso(0);
    if (dc_formato(d, a, b, mask, on)) cambio();
}
static void estilo(int e)
{
    struct dc_doc *d = D(); struct dc_pos a, b; sel(&a, &b);
    paso(0);
    int todos = 1; for (uint32_t i = a.p; i <= b.p; i++) if (d->p[i].estilo != e) todos = 0;
    dc_estilo(d, a.p, b.p, todos && (e == DCE_VINETA || e == DCE_NUMERADA || e == DCE_CITA) ? DCE_NORMAL : e);   /* el boton de lista, otra vez, la quita */
    cambio();
}
static void alinea(int al) { struct dc_pos a, b; sel(&a, &b); paso(0); dc_alin(D(), a.p, b.p, al); cambio(); }
static void deshace(int rehacer)
{
    int r = rehacer ? doc_rehace(g_doc) : doc_deshace(g_doc);
    if (!r) { avisa(rehacer ? "No hay nada que rehacer." : "No hay nada que deshacer."); return; }
    g_racha++; g_cur = dc_ajusta(D(), g_cur); g_anc = g_cur; g_seguir = 1; ++g_ver;
}
/* el tramo [a, b) como documento aparte (con formato y estilos) */
static int sub_doc(const struct dc_doc *d, struct dc_pos a, struct dc_pos b, struct dc_doc *x)
{
    if (dc_nuevo(x)) return -1;
    struct dc_pos w = { 0, 0 };
    for (uint32_t i = a.p; i <= b.p && i < d->np; i++) {
        const struct dc_par *p = &d->p[i];
        if (i > a.p) w = dc_inserta(x, w, "\n", 1, 0);
        x->p[w.p].estilo = p->estilo; x->p[w.p].alin = p->alin;
        uint32_t o0 = i == a.p ? a.o : 0, o1 = i == b.p ? b.o : p->n;
        for (uint32_t o = o0; o < o1; ) { uint8_t f = p->f[o]; uint32_t e = o; while (e < o1 && p->f[e] == f) e++; w = dc_inserta(x, w, p->t + o, e - o, f); o = e; }
    }
    return 0;
}
static void copia(int cortar)
{
    struct dc_doc *d = D(); struct dc_pos a, b;
    if (!sel(&a, &b)) { avisa("Elige el texto que quieres copiar."); return; }
    uint32_t cap = dc_serializa_tam(d) + 64; char *t = (char *)kmalloc(cap);
    if (!t) { error("Sin memoria."); return; }
    uint32_t n = dc_texto(d, a, b, t, cap);
    clip_set_text(t, n); kfree(t);
    if (g_clip_hay) { dc_libera(&g_clip_doc); g_clip_hay = 0; }
    if (!sub_doc(d, a, b, &g_clip_doc)) { g_clip_hay = 1; g_clip_seq = clip_seq(); }
    if (cortar) { paso(0); borra_sel(); cambio(); }
}
static void pega_doc(const struct dc_doc *x)
{
    struct dc_doc *d = D(); paso(0); g_racha++;
    borra_sel();
    struct dc_pos fin;
    if (dc_inserta_doc(d, g_cur, x, &fin) == 0) { g_cur = g_anc = fin; }
    cambio();
}
static void pega(void)
{
    if (g_clip_hay && g_clip_seq == clip_seq()) { pega_doc(&g_clip_doc); return; }
    uint32_t n = 0; const char *t = clip_text(&n);
    if (!t || !n) { avisa("El portapapeles est\303\241 vac\303\255o."); return; }
    if (clip_kind() != CLIP_TEXT) { avisa("En el portapapeles no hay texto."); return; }
    struct dc_doc *d = D(); paso(0); g_racha++;
    borra_sel();
    uint8_t f = g_fmt_ok ? g_fmt : dc_formato_en(d, g_cur);
    g_cur = g_anc = dc_inserta(d, g_cur, t, n, f);
    cambio();
}
int doc_gui_clip_op(int op)
{
    doc_gui_init(); if (asegura_doc() < 0) return 1;
    if (g_foco == F_BARRA) { tf_clip(&g_tbarra, op); ++g_ver; return 1; }
    if (g_foco == F_BARRA2) { tf_clip(&g_tbarra2, op); ++g_ver; return 1; }
    if (op == CLIP_OP_COPY) copia(0); else if (op == CLIP_OP_CUT) copia(1); else pega();
    ++g_ver; return 1;
}

/* ---------------------------------------------------------------- moverse */
static void sube_baja(int dir, int extiende)
{
    struct dc_doc *d = D(); struct maq *m = &g_maq; if (!m->nl) return;
    uint32_t k = lin_de(m, g_cur);
    const struct lin *l = &m->l[k];
    if (g_xdeseado < 0) g_xdeseado = pos_x(&d->p[l->p], l, g_cur.o);
    int xd = g_xdeseado;
    if (dir < 0 && k == 0) { struct dc_pos z = { 0, 0 }; mueve_a(z, extiende); g_xdeseado = xd; return; }
    if (dir > 0 && k + 1 >= m->nl) { mueve_a(dc_fin(d), extiende); g_xdeseado = xd; return; }
    const struct lin *t = &m->l[dir < 0 ? k - 1 : k + 1];
    struct dc_pos x = { t->p, pos_de_x(&d->p[t->p], t, xd) };
    mueve_a(x, extiende); g_xdeseado = xd;
}
static void pagina_arriba_abajo(int dir, int extiende)
{
    int lineas = g_ah / (zs(21, g_z) ? zs(21, g_z) : 21); if (lineas < 3) lineas = 3;
    int xd = g_xdeseado;
    for (int i = 0; i < lineas; i++) { sube_baja(dir, extiende); }
    g_xdeseado = xd;
    g_scroll += dir * (g_ah - 60);
}
static void inicio_fin(int fin, int extiende)
{
    struct dc_doc *d = D(); struct maq *m = &g_maq; if (!m->nl) return;
    const struct lin *l = &m->l[lin_de(m, g_cur)];
    struct dc_pos x = { l->p, fin ? l->o1 : l->o0 };
    if (fin && !l->ultima && x.o > l->o0) { uint32_t a = dc_ant(&d->p[l->p], x.o); if (d->p[l->p].t[a] == ' ') x.o = a; }
    mueve_a(x, extiende);
}
static int es_letra(unsigned char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c >= 0x80 || c == '_'; }
static void palabra_en(struct dc_pos x, struct dc_pos *a, struct dc_pos *b)
{
    const struct dc_par *p = &D()->p[x.p];
    uint32_t i = x.o, j = x.o;
    while (i > 0 && es_letra((unsigned char)p->t[dc_ant(p, i)])) i = dc_ant(p, i);
    while (j < p->n && es_letra((unsigned char)p->t[j])) j = dc_sig(p, j);
    if (i == j && j < p->n) j = dc_sig(p, j);
    a->p = b->p = x.p; a->o = i; b->o = j;
}

/* ---------------------------------------------------------------- barra de abajo */
static void lista_archivos(void)
{
    g_nsug = 0;
    static char lista[8192];
    static char D_[9][64]; int nd = 0;
    { const char *c = doc_carpeta(); uint32_t k = 0; while (c[k] && k < 63) { D_[nd][k] = c[k]; k++; } if (k && D_[nd][k - 1] == '/') k--; D_[nd][k] = 0; nd++; }
    cpy(D_[nd++], "/usuario", 64); cpy(D_[nd++], "/usuario/Descargas", 64);
    for (int i = 0; i < medios_n() && nd < 8; ++i) { struct medio_info mi; if (!medios_info(i, &mi) && mi.tipo != MEDIO_OTRO) cpy(D_[nd++], mi.ruta, 64); }
    cpy(D_[nd++], "/tmp", 64);
    for (int k = 0; k < nd && g_nsug < 10; ++k) {
        lista[0] = 0; (void)vfs_format_list_ext(0, D_[k], lista, sizeof lista);
        const char *s = lista; if (s[0] == 'A') { while (*s && *s != ' ') ++s; if (*s) ++s; }
        while (*s && g_nsug < 10) {
            const char *e = s; while (*e && !(e[0] == ',' && e[1] == ' ')) ++e;
            int L2 = (int)(e - s); if (L2 > 159) L2 = 159;
            char r[160]; for (int i = 0; i < L2; ++i) r[i] = s[i]; r[L2] = 0;
            if (r[0] == '/' && (termina(r, ".docx") || termina(r, ".odt") || termina(r, ".sdoc") || termina(r, ".md"))) { int rep = 0; for (int q = 0; q < g_nsug; ++q) { const char *a = g_sug[q], *b = r; while (*a && *a == *b) { ++a; ++b; } if (!*a && !*b) rep = 1; } if (!rep) cpy(g_sug[g_nsug++], r, 160); }
            s = *e ? e + 2 : e;
        }
    }
}
static void abre_barra(int tipo)
{
    g_barra = tipo; g_foco = F_BARRA; g_nsug = 0; g_menu = M_NADA;
    tf_init(&g_tbarra, g_bbarra, sizeof g_bbarra, 0); tf_init(&g_tbarra2, g_bbarra2, sizeof g_bbarra2, 0);
    if (tipo == BA_ABRIR) { tf_set(&g_tbarra, doc_carpeta()); lista_archivos(); }
    else if (tipo == BA_GUARDAR) { tf_set(&g_tbarra, doc_ruta(g_doc)); }
    else if (tipo == BA_BUSCAR) {
        struct dc_pos a, b; char t[200]; t[0] = 0;
        if (sel(&a, &b) && a.p == b.p && b.o - a.o < 190) dc_texto(D(), a, b, t, sizeof t);
        tf_set(&g_tbarra, t); tf_select_all(&g_tbarra);
    }
    else if (tipo == BA_IA) tf_set(&g_tbarra, "");
    ++g_ver;
}
static void cierra_barra(void) { g_barra = BA_NADA; g_foco = F_NADA; g_nsug = 0; ++g_ver; }
static void guarda(const char *ruta)
{
    char m[300];
    if (doc_guarda(g_doc, ruta, m, sizeof m) == 0) { avisa(m); if (g_barra == BA_GUARDAR) cierra_barra(); }
    else error(m);
}
static void exporta(const char *ext)
{
    char r[200]; cpy(r, doc_ruta(g_doc), sizeof r);
    int n = (int)sl(r); for (int i = n - 1; i > 0 && r[i] != '/'; --i) if (r[i] == '.') { r[i] = 0; break; }
    cat(r, ext, sizeof r);
    guarda(r);
}
static void abre(const char *r)
{
    char m[220]; int k = doc_abre(r, m, sizeof m);
    if (k < 0) { error(m); return; }
    pon_doc(k); g_cur = g_anc = dc_ajusta(D(), g_cur); cierra_barra();
    char t[240]; cpy(t, "Abierto ", sizeof t); cat(t, r, sizeof t); avisa(t);
}
static void busca(int desde_principio)
{
    if (!g_bbarra[0]) return;
    struct dc_doc *d = D(); struct dc_pos a, b, desde = g_cur;
    { struct dc_pos sa, sb; if (sel(&sa, &sb)) desde = sb; }
    if (desde_principio) { desde.p = 0; desde.o = 0; }
    if (dc_busca(d, desde, g_bbarra, &a, &b)) { g_anc = a; g_cur = b; g_seguir = 1; g_fmt_ok = 0; ++g_ver; }
    else avisa("No est\303\241.");
}
static void reemplaza(int todos)
{
    struct dc_doc *d = D();
    if (!g_bbarra[0]) return;
    if (todos) { paso(0); int n = dc_reemplaza_todo(d, g_bbarra, g_bbarra2); if (n) cambio(); char t[80]; t[0] = 0; cat(t, "Cambiados ", sizeof t); num(t, sizeof t, n); cat(t, n == 1 ? " sitio." : " sitios.", sizeof t); avisa(t); return; }
    struct dc_pos a, b;
    if (sel(&a, &b)) {
        char t[400]; dc_texto(d, a, b, t, sizeof t);
        struct dc_pos x, y;
        if (dc_busca(d, a, g_bbarra, &x, &y) && !dc_pos_cmp(x, a) && !dc_pos_cmp(y, b)) {
            paso(0); uint8_t f = d->p[a.p].f[a.o < d->p[a.p].n ? a.o : 0];
            borra_sel(); g_cur = g_anc = dc_inserta(d, g_cur, g_bbarra2, sl(g_bbarra2), f); cambio();
        }
    }
    busca(0);
}
/* la IA: lo elegido (o el documento entero) y la orden */
static void ia_pide(const char *orden)
{
    if (!orden || !orden[0]) return;
    struct dc_doc *d = D(); struct dc_pos a, b;
    int haysel = sel(&a, &b);
    struct dc_doc x; char *t = 0; uint32_t n = 0;
    if (haysel) { if (!sub_doc(d, a, b, &x)) { uint32_t c = dc_serializa_tam(&x) * 2 + 64; t = (char *)kmalloc(c); if (t) n = dc_a_markdown(&x, t, c); dc_libera(&x); } }
    else { t = doc_markdown(g_doc, &n); }
    if (!t) { error("Sin memoria."); return; }
    t[n] = 0;
    char ctx[1600]; ctx[0] = 0;
    if (haysel) { char *m = doc_markdown(g_doc, &n); if (m) { uint32_t k = n < 1500 ? n : 1500; while (k && k < n && ((uint8_t)m[k] & 0xC0) == 0x80) --k; m[k] = 0; cpy(ctx, m, sizeof ctx); kfree(m); } }
    int r = doc_ia_pide(orden, t, haysel, ctx);
    kfree(t);
    if (r) { error("La IA est\303\241 ocupada con otra petici\303\263n."); return; }
    cpy(g_ia_orden, orden, sizeof g_ia_orden);
    g_ia_panel = 1; g_ia_scroll = 0; g_ia_sel = haysel; g_ia_a = a; g_ia_b = b; g_ia_docver = doc_version(); g_ia_doc = g_doc;
    if (g_barra == BA_IA) cierra_barra();
    ++g_ver;
}
static const char *const CHIPS[][2] = {
    { "Corregir", "Corrige la ortograf\303\255a, las tildes, la puntuaci\303\263n y la gram\303\241tica. Conserva el formato." },
    { "Mejorar", "Mejora la redacci\303\263n: m\303\241s clara y fluida, sin cambiar el sentido." },
    { "Resumir", "Haz un resumen breve con lo esencial." },
    { "M\303\241s formal", "Reescr\303\255belo con un tono m\303\241s formal y profesional." },
    { "Continuar", "Contin\303\272a el texto con dos o tres p\303\241rrafos m\303\241s en el mismo estilo." },
    { "Esquema", "Convi\303\251rtelo en un esquema con t\303\255tulos y vi\303\261etas." },
    { "Ingl\303\251s", "Trad\303\272celo al ingl\303\251s." },
};
#define NCHIPS 7
static void ia_aplica(int reemplazar)
{
    const char *t = doc_ia_texto(); if (!t[0] || g_ia_doc != g_doc) return;
    struct dc_doc x; if (dc_de_markdown(&x, t, sl(t))) { error("Sin memoria."); return; }
    struct dc_doc *d = D();
    if (reemplazar && g_ia_sel && g_ia_docver == doc_version()) { g_anc = g_ia_a; g_cur = g_ia_b; }
    else if (reemplazar && !g_ia_sel && g_ia_docver == doc_version()) { struct dc_pos z = { 0, 0 }; g_anc = z; g_cur = dc_fin(d); }   /* era el documento entero */
    else if (!reemplazar) { struct dc_pos a, b; if (sel(&a, &b)) { g_cur = g_anc = b; } }
    pega_doc(&x);
    dc_libera(&x);
    g_ia_panel = 0; doc_ia_olvida();
    avisa(reemplazar ? "Hecho (Ctrl+Z lo deshace)." : "Insertado (Ctrl+Z lo deshace).");
}
static void barra_ok(int alt)
{
    if (g_barra == BA_ABRIR) { if (g_bbarra[0]) abre(g_bbarra); return; }
    if (g_barra == BA_GUARDAR) {
        if (alt) { static const char *const X[] = { ".docx", ".odt", ".pdf", ".md", ".txt" }; char r[400]; cpy(r, g_bbarra, sizeof r); int n = (int)sl(r); for (int i = n - 1; i > 0 && r[i] != '/'; --i) if (r[i] == '.') { r[i] = 0; break; } cat(r, X[alt - 1], sizeof r); tf_set(&g_tbarra, r); ++g_ver; return; }
        guarda(g_bbarra); return;
    }
    if (g_barra == BA_BUSCAR) { if (alt == 1) reemplaza(0); else if (alt == 2) reemplaza(1); else busca(0); return; }
    if (g_barra == BA_IA) { ia_pide(g_bbarra); return; }
}

/* ---------------------------------------------------------------- menus */
static void menu_add(const char *t, int id, int on) { if (g_nmi < 36) { cpy(g_mi[g_nmi].t, t, sizeof g_mi[0].t); g_mi[g_nmi].id = id; g_mi[g_nmi].on = on; ++g_nmi; } }
static void abre_menu(int m, int x, int y)
{
    if (g_menu == m && m != M_CTX) { g_menu = M_NADA; ++g_ver; return; }
    g_menu = m; g_menu_x = x; g_menu_y = y; g_nmi = 0;
    struct dc_doc *d = D();
    switch (m) {
    case M_ARCHIVO:
        menu_add("Documento nuevo   (Ctrl+N)", A_NUEVO, 0); menu_add("Abrir\342\200\246   (Ctrl+O)", A_ABRIR, 0); menu_add("Guardar   (Ctrl+S)", A_GUARDAR, 0); menu_add("Guardar como\342\200\246", A_GUARDAR_COMO, 0);
        menu_add("Exportar a PDF   (Ctrl+P)", A_PDF, 0); menu_add("Exportar a Word (.docx)", A_EXP_DOCX, 0); menu_add("Exportar a LibreOffice (.odt)", A_EXP_ODT, 0);
        menu_add("Exportar a Markdown (.md)", A_EXP_MD, 0); menu_add("Exportar a texto (.txt)", A_EXP_TXT, 0);
        menu_add(g_cerrar_armado ? "Cerrar SIN GUARDAR (pulsa otra vez)" : "Cerrar el documento", A_CERRAR, g_cerrar_armado);
        { int otros = 0; for (int i = 0; i < DOC_ABIERTOS; ++i) if (doc_doc(i)) ++otros;
          if (otros > 1) for (int i = 0; i < DOC_ABIERTOS; ++i) if (doc_doc(i)) { char t[72]; cpy(t, i == g_doc ? "\342\200\242 " : "   ", sizeof t); cat(t, doc_titulo(i), sizeof t); if (doc_cambiado(i)) cat(t, " *", sizeof t); menu_add(t, A_DOC0 + i, i == g_doc); } }
        break;
    case M_ESTILO: for (int e = 0; e < DCE_N; ++e) menu_add(dc_nombre_estilo(e), A_ESTILO0 + e, d && d->p[g_cur.p].estilo == e); break;
    case M_CTX:
        menu_add("Cortar   (Ctrl+X)", A_CORTAR, 0); menu_add("Copiar   (Ctrl+C)", A_COPIAR, 0); menu_add("Pegar   (Ctrl+V)", A_PEGAR, 0); menu_add("Seleccionar todo   (Ctrl+A)", A_TODO, 0);
        menu_add("IA: corregir esto", A_IA_CORRIGE, 0);
        break;
    }
    ++g_ver;
}
static void accion(int a)
{
    if (a != A_CERRAR) g_cerrar_armado = 0;
    if (a >= A_DOC0 && a < A_DOC0 + DOC_ABIERTOS) { doc_pon_actual(a - A_DOC0); pon_doc(a - A_DOC0); return; }
    if (a >= A_ESTILO0 && a < A_ESTILO0 + DCE_N) { estilo(a - A_ESTILO0); return; }
    switch (a) {
    case A_NUEVO: { int k = doc_nuevo(0); if (k < 0) { error("Hay 8 documentos abiertos: cierra alguno."); return; } pon_doc(k); struct dc_pos z = { 0, 0 }; g_cur = g_anc = z; g_scroll = 0; avisa("Documento nuevo."); return; }
    case A_ABRIR: abre_barra(BA_ABRIR); return;
    case A_GUARDAR: guarda(0); return;
    case A_GUARDAR_COMO: abre_barra(BA_GUARDAR); return;
    case A_PDF: exporta(".pdf"); return;
    case A_EXP_DOCX: exporta(".docx"); return;
    case A_EXP_ODT: exporta(".odt"); return;
    case A_EXP_MD: exporta(".md"); return;
    case A_EXP_TXT: exporta(".txt"); return;
    case A_CERRAR:
        if (doc_cambiado(g_doc) && !g_cerrar_armado) { g_cerrar_armado = 1; abre_menu(M_ARCHIVO, g_menu_x, g_menu_y); return; }
        g_cerrar_armado = 0; { int k = g_doc; g_doc = -1; doc_cierra(k); if (k >= 0) memset(&g_vista[k], 0, sizeof g_vista[k]); } asegura_doc(); avisa("Documento cerrado."); return;
    case A_CORTAR: copia(1); return;
    case A_COPIAR: copia(0); return;
    case A_PEGAR: pega(); return;
    case A_TODO: { struct dc_pos z = { 0, 0 }; g_anc = z; g_cur = dc_fin(D()); ++g_ver; return; }
    case A_IA_CORRIGE: ia_pide(CHIPS[0][1]); return;
    }
}
static void boton_accion(int b, int x, int y)
{
    switch (b) {
    case B_ARCHIVO: abre_menu(M_ARCHIVO, x, y); return;
    case B_ESTILO: abre_menu(M_ESTILO, x, y); return;
    case B_DESHACER: deshace(0); return;
    case B_REHACER: deshace(1); return;
    case B_NEGRITA: formato(DCF_B); return;
    case B_CURSIVA: formato(DCF_I); return;
    case B_SUBRAYADO: formato(DCF_U); return;
    case B_TACHADO: formato(DCF_S); return;
    case B_IZQ: alinea(DCA_IZQ); return;
    case B_CENTRO: alinea(DCA_CENTRO); return;
    case B_DER: alinea(DCA_DER); return;
    case B_JUST: alinea(DCA_JUST); return;
    case B_VINETAS: estilo(DCE_VINETA); return;
    case B_NUMERADA: estilo(DCE_NUMERADA); return;
    case B_BUSCAR: if (g_barra == BA_BUSCAR) cierra_barra(); else abre_barra(BA_BUSCAR); return;
    case B_IA: if (g_barra == BA_IA) cierra_barra(); else abre_barra(BA_IA); return;
    case B_ZMENOS: g_zoom = g_zoom - 10 < 50 ? 50 : g_zoom - 10; g_seguir = 1; ++g_ver; return;
    case B_ZMAS: g_zoom = g_zoom + 10 > 250 ? 250 : g_zoom + 10; g_seguir = 1; ++g_ver; return;
    case B_PDF: exporta(".pdf"); return;
    }
}

/* ---------------------------------------------------------------- pintar la ventana */
static int boton(int x, int y, int w, const char *t, int on, int val, int fl, uint32_t col)
{
    fb_fill_rrect_aa(x, y, w, 30, 7, on ? 0xFF1A3558u : 0xFF151E2Eu);
    if (t) tx(x + (w - tw(t, 13, fl)) / 2, y, 30, t, 13, col ? col : on ? K_ACC2 : K_TXT, fl);
    hit(x, y, w, 30, H_BOTON, val);
    return w;
}
static void tri(int x, int y, uint32_t c) { for (int k = 0; k < 4; ++k) rect(x + k, y + k, 7 - 2 * k, 1, c); }
static int boton_menu(int x, int y, const char *t, int on, int val, int minw)
{
    int w = tw(t, 13, 0) + 30; if (w < minw) w = minw;
    fb_fill_rrect_aa(x, y, w, 30, 7, on ? 0xFF1A3558u : 0xFF151E2Eu);
    tx(x + 10, y, 30, t, 13, on ? K_ACC2 : K_TXT, 0); tri(x + w - 15, y + 13, on ? K_ACC2 : K_DIM);
    hit(x, y, w, 30, H_BOTON, val);
    return w;
}
static void ali_icono(int x, int y, int tipo, uint32_t c)            /* 4 rayas: izquierda, centro, derecha, justificado */
{
    static const int L[4][4][2] = { { { 0, 14 }, { 0, 9 }, { 0, 14 }, { 0, 7 } }, { { 0, 14 }, { 3, 11 }, { 1, 13 }, { 4, 10 } }, { { 0, 14 }, { 5, 14 }, { 0, 14 }, { 7, 14 } }, { { 0, 14 }, { 0, 14 }, { 0, 14 }, { 0, 8 } } };
    for (int k = 0; k < 4; ++k) rect(x + 8 + L[tipo][k][0], y + 8 + k * 4, L[tipo][k][1] - L[tipo][k][0], 2, c);
}
static void lista_icono(int x, int y, int numerada, uint32_t c)
{
    for (int k = 0; k < 3; ++k) {
        int yy = y + 8 + k * 6;
        if (numerada) { char n[2] = { (char)('1' + k), 0 }; if (has_wf()) wf_draw(x + 6, yy + 5, n, 1, 9, c, 0, 255); }
        else fb_fill_rrect_aa(x + 7, yy, 4, 4, 2, 0xFF000000u | c);
        rect(x + 14, yy + 1, 12, 2, c);
    }
}
static void sep(int x, int y) { rect(x, y + 6, 1, 18, K_LINE); }
static void ico_flecha(int x, int y, int der, uint32_t c)        /* deshacer/rehacer: la flecha curva de la hoja */
{
    int s = der ? -1 : 1, cx = x + 11;
    fb_line_aa((cx - 6 * s) * 16, (y + 9) * 16, (cx + 4 * s) * 16, (y + 9) * 16, 26, 0xFF000000u | c);
    fb_line_aa((cx + 4 * s) * 16, (y + 9) * 16, (cx + 7 * s) * 16, (y + 13) * 16, 26, 0xFF000000u | c);
    fb_line_aa((cx + 7 * s) * 16, (y + 13) * 16, (cx + 4 * s) * 16, (y + 17) * 16, 26, 0xFF000000u | c);
    fb_line_aa((cx - 6 * s) * 16, (y + 9) * 16, (cx - 2 * s) * 16, (y + 5) * 16, 26, 0xFF000000u | c);
    fb_line_aa((cx - 6 * s) * 16, (y + 9) * 16, (cx - 2 * s) * 16, (y + 13) * 16, 26, 0xFF000000u | c);
}
static void pinta_barra_herr(int x, int y, int w)
{
    struct dc_doc *d = D(); rect(x, y, w, TB_H, K_BAR); rect(x, y + TB_H - 1, w, 1, K_LINE);
    int bx = x + 10, by = y + 8;
    struct dc_pos a, b; int hs = sel(&a, &b);
    uint8_t f = g_fmt_ok && !hs ? g_fmt : (hs ? (uint8_t)((dc_tiene(d, a, b, DCF_B) ? DCF_B : 0) | (dc_tiene(d, a, b, DCF_I) ? DCF_I : 0) | (dc_tiene(d, a, b, DCF_U) ? DCF_U : 0) | (dc_tiene(d, a, b, DCF_S) ? DCF_S : 0)) : dc_formato_en(d, g_cur));
    const struct dc_par *p = &d->p[g_cur.p];
    bx += boton_menu(bx, by, "Archivo", g_menu == M_ARCHIVO, B_ARCHIVO, 0) + 6;
    sep(bx, by); bx += 7;
    boton(bx, by, 32, 0, 0, B_DESHACER, 0, 0); ico_flecha(bx + 5, by + 3, 0, doc_puede(g_doc, 0) ? K_TXT : K_FAINT); bx += 35;
    boton(bx, by, 32, 0, 0, B_REHACER, 0, 0); ico_flecha(bx + 5, by + 3, 1, doc_puede(g_doc, 1) ? K_TXT : K_FAINT); bx += 38;
    sep(bx, by); bx += 7;
    bx += boton_menu(bx, by, dc_nombre_estilo(p->estilo), g_menu == M_ESTILO, B_ESTILO, 120) + 6;
    sep(bx, by); bx += 7;
    bx += boton(bx, by, 30, "B", f & DCF_B, B_NEGRITA, WF_BOLD, 0) + 3;
    bx += boton(bx, by, 30, "I", (f & DCF_I) != 0, B_CURSIVA, WF_ITALIC, 0) + 3;
    { int w0 = boton(bx, by, 30, "U", (f & DCF_U) != 0, B_SUBRAYADO, 0, 0); rect(bx + 10, by + 22, 10, 1, (f & DCF_U) ? K_ACC2 : K_TXT); bx += w0 + 3; }
    { int w0 = boton(bx, by, 30, "S", (f & DCF_S) != 0, B_TACHADO, 0, 0); rect(bx + 9, by + 15, 12, 1, (f & DCF_S) ? K_ACC2 : K_TXT); bx += w0 + 6; }
    sep(bx, by); bx += 7;
    for (int k = 0; k < 4; ++k) { int on = p->alin == k; boton(bx, by, 30, 0, on, B_IZQ + k, 0, 0); ali_icono(bx, by, k, on ? K_ACC2 : K_TXT); bx += 33; }
    bx += 3; sep(bx, by); bx += 7;
    { int on = p->estilo == DCE_VINETA; boton(bx, by, 32, 0, on, B_VINETAS, 0, 0); lista_icono(bx, by, 0, on ? K_ACC2 : K_TXT); bx += 35; }
    { int on = p->estilo == DCE_NUMERADA; boton(bx, by, 32, 0, on, B_NUMERADA, 0, 0); lista_icono(bx, by, 1, on ? K_ACC2 : K_TXT); bx += 38; }
    sep(bx, by); bx += 7;
    bx += boton(bx, by, tw("Buscar", 13, 0) + 22, "Buscar", g_barra == BA_BUSCAR, B_BUSCAR, 0, 0) + 4;
    bx += boton(bx, by, 40, "IA", g_barra == BA_IA || g_ia_panel, B_IA, WF_BOLD, g_barra == BA_IA || g_ia_panel ? 0 : 0x00A78BFAu) + 4;
    bx += boton(bx, by, tw("PDF", 13, 0) + 20, "PDF", 0, B_PDF, 0, 0) + 4;
    /* zoom, a la derecha */
    int zx = x + w - 10 - 30 - 54 - 30;
    if (zx > bx + 6) {
        boton(zx, by, 30, "\342\210\222", 0, B_ZMENOS, 0, 0);
        char z[12]; z[0] = 0; num(z, sizeof z, g_z); cat(z, " %", sizeof z); tx(zx + 30 + (54 - tw(z, 12, 0)) / 2, by, 30, z, 12, K_DIM, 0);
        boton(zx + 84, by, 30, "+", 0, B_ZMAS, 0, 0);
    }
}
static int alto_barra(void) { if (!g_barra) return 0; return BAR_H + ((g_barra == BA_ABRIR && g_nsug) || g_barra == BA_IA ? 40 : 0); }
static void pinta_barra(int x, int y, int w)
{
    int h = alto_barra(); rect(x, y, w, h, K_BAR); rect(x, y, w, 1, K_LINE);
    int fy = y + h - BAR_H + 9;
    if (g_barra == BA_ABRIR && g_nsug) {
        int sx = x + 12;
        for (int i = 0; i < g_nsug; ++i) {
            const char *b = g_sug[i]; for (const char *z = g_sug[i]; *z; ++z) if (*z == '/') b = z + 1;
            int cw = tw(b, 12, 0) + 22; if (cw > 240) cw = 240;
            if (sx + cw > x + w - 12) break;
            fb_fill_rrect_aa(sx, y + 8, cw, 26, 13, 0xFF1A2333u); txc(sx + 11, y + 8, cw - 22, 26, b, 12, K_TXT, 0); hit(sx, y + 8, cw, 26, H_SUG, i);
            sx += cw + 6;
        }
    }
    if (g_barra == BA_IA) {
        int sx = x + 12;
        for (int i = 0; i < NCHIPS; ++i) {
            int cw = tw(CHIPS[i][0], 12, 0) + 24;
            if (sx + cw > x + w - 12) break;
            fb_fill_rrect_aa(sx, y + 8, cw, 26, 13, 0xFF2A2250u); tx(sx + 12, y + 8, 26, CHIPS[i][0], 12, 0x00DDD6FEu, 0); hit(sx, y + 8, cw, 26, H_CHIP, i);
            sx += cw + 6;
        }
    }
    const char *lab = g_barra == BA_ABRIR ? "Abrir:" : g_barra == BA_GUARDAR ? "Guardar como:" : g_barra == BA_BUSCAR ? "Buscar:" : "Pide a la IA:";
    int lw = tw(lab, 13, 0); tx(x + 14, fy, 30, lab, 13, K_DIM, 0);
    int fx = x + 24 + lw, bw = 0;
    if (g_barra == BA_BUSCAR) {
        int fw = (w - (fx - x) - 360) / 2; if (fw < 120) fw = 120;
        tf_render(&g_tbarra, fx, fy, fw, 30, g_foco == F_BARRA, "texto", K_TXT); hit(fx, fy, fw, 30, H_BARRA, 0);
        int rx = fx + fw + 10; tx(rx, fy, 30, "por", 13, K_DIM, 0); rx += tw("por", 13, 0) + 10;
        tf_render(&g_tbarra2, rx, fy, fw, 30, g_foco == F_BARRA2, "otro texto", K_TXT); hit(rx, fy, fw, 30, H_BARRA2, 0);
        int bx2 = rx + fw + 10;
        bx2 += boton(bx2, fy, 88, "Siguiente", 1, 0, 0, 0) + 4; g_hit[g_nh - 1].tipo = H_BARRA_OK;
        bx2 += boton(bx2, fy, 96, "Reemplazar", 0, 0, 0, 0) + 4; g_hit[g_nh - 1].tipo = H_BARRA_ALT; g_hit[g_nh - 1].val = 1;
        boton(bx2, fy, 70, "Todos", 0, 0, 0, 0); g_hit[g_nh - 1].tipo = H_BARRA_ALT; g_hit[g_nh - 1].val = 2;
        return;
    }
    if (g_barra == BA_GUARDAR) bw = 5 * 52 + 8;
    int okw = 96, fw = w - (fx - x) - okw - bw - 30; if (fw < 120) fw = 120;
    tf_render(&g_tbarra, fx, fy, fw, 30, g_foco == F_BARRA, g_barra == BA_IA ? "p. ej. \302\253escribe una carta para pedir un presupuesto\302\273" : "/usuario/Documentos/...", K_TXT);
    hit(fx, fy, fw, 30, H_BARRA, 0);
    int bx = fx + fw + 8;
    if (g_barra == BA_GUARDAR) { static const char *const X[] = { ".docx", ".odt", ".pdf", ".md", ".txt" }; for (int i = 0; i < 5; ++i) { int on = termina(g_bbarra, X[i]); fb_fill_rrect_aa(bx, fy, 48, 30, 8, on ? 0xFF1A3558u : 0xFF151E2Eu); tx(bx + (48 - tw(X[i], 12, 0)) / 2, fy, 30, X[i], 12, on ? K_ACC2 : K_TXT, 0); hit(bx, fy, 48, 30, H_BARRA_ALT, i + 1); bx += 52; } bx += 4; }
    boton(bx, fy, okw, g_barra == BA_ABRIR ? "Abrir" : g_barra == BA_GUARDAR ? "Guardar" : "Pedir", 1, 0, 0, 0); g_hit[g_nh - 1].tipo = H_BARRA_OK;
}
/* texto con ajuste de linea en el panel de la IA; devuelve la altura */
static int texto_ajustado(int x, int y, int w, int y0, int y1, const char *s, int px, uint32_t col)
{
    int lh = px + 7, yy = y;
    const char *p = s;
    while (*p) {
        const char *fin = p; while (*fin && *fin != '\n') fin++;
        const char *a = p;
        if (a == fin) { yy += lh / 2; }
        while (a < fin) {
            const char *b = a, *ult = 0;
            while (b < fin) { const char *c = b; while (c < fin && *c != ' ') c++; char t[600]; int n = (int)(c - a); if (n > 599) n = 599; for (int i = 0; i < n; i++) t[i] = a[i]; t[n] = 0; if (tw(t, px, 0) > w && ult) break; ult = c; b = c < fin ? c + 1 : c; if (tw(t, px, 0) > w) break; }
            const char *e = ult ? ult : fin; if (e == a) e = fin;
            if (yy + lh > y0 && yy < y1) { char t[600]; int n = (int)(e - a); if (n > 599) n = 599; for (int i = 0; i < n; i++) t[i] = a[i]; t[n] = 0; tx(x, yy, lh, t, px, col, 0); }
            yy += lh;
            a = e; while (a < fin && *a == ' ') a++;
        }
        p = *fin ? fin + 1 : fin;
    }
    return yy - y;
}
static void pinta_ia(int x, int y, int w, int h)
{
    rect(x, y, w, h, 0x00111827u); rect(x, y, 1, h, K_LINE);
    tx(x + 16, y + 8, 30, "Asistente de escritura (IA)", 14, 0x00C4B5FDu, WF_BOLD);
    boton(x + w - 40, y + 8, 30, "\303\227", 0, 0, 0, 0); g_hit[g_nh - 1].tipo = H_IA_BTN; g_hit[g_nh - 1].val = IA_CIERRA;
    int yy = y + 46;
    txc(x + 16, yy, w - 32, 20, g_ia_orden, 12, K_DIM, WF_ITALIC); yy += 26;
    int st = doc_ia_estado();
    int botones = st == DIA_LISTA ? 44 : st == DIA_ERROR ? 44 : 0;
    int y0 = yy, y1 = y + h - botones - 10;
    hit(x, y0, w, y1 - y0, H_IA_TXT, 0);
    if (st == DIA_PENSANDO) {
        static const char *const P[] = { "Pensando", "Pensando.", "Pensando..", "Pensando..." };
        tx(x + 16, yy, 24, P[(timer_get_uptime_ms() / 400) % 4], 13, K_TXT, 0);
        txc(x + 16, yy + 26, w - 32, 20, g_ia_sel ? "Con el texto elegido." : "Con todo el documento.", 12, K_FAINT, 0);
        return;
    }
    if (st == DIA_NADA) { txc(x + 16, yy, w - 32, 24, "Elige texto y p\303\255dele algo a la IA.", 13, K_DIM, 0); return; }
    /* vista previa sin las marcas de Markdown (lo que se inserta lleva el formato) */
    static char vista[16384]; { const char *s = doc_ia_texto(); uint32_t k = 0; int ini = 1;
      while (*s && k + 8 < sizeof vista) {
          if (ini) { while (*s == '#') s++; if (s[0] == ' ' && s[-1] == '#') s++; if (s[0] == '>' && s[1] == ' ') s += 2; if ((s[0] == '-' || s[0] == '*') && s[1] == ' ') { vista[k++] = (char)0xE2; vista[k++] = (char)0x80; vista[k++] = (char)0xA2; vista[k++] = ' '; s += 2; } }
          ini = 0;
          if ((s[0] == '*' && s[1] == '*') || (s[0] == '~' && s[1] == '~')) { s += 2; continue; }
          if (s[0] == '<' && (s[1] == 'u' || (s[1] == '/' && s[2] == 'u'))) { while (*s && *s != '>') s++; if (*s) s++; continue; }
          if (*s == '\n') ini = 1;
          vista[k++] = *s++;
      }
      vista[k] = 0; }
    fb_set_clip(x + 1, y0, w - 2, y1 - y0);
    int hh = texto_ajustado(x + 16, y0 - g_ia_scroll, w - 32, y0, y1, vista, 13, st == DIA_ERROR ? 0x00FCA5A5u : K_TXT);
    fb_reset_clip();
    if (g_ia_scroll > hh - (y1 - y0) + 20) g_ia_scroll = hh - (y1 - y0) + 20 > 0 ? hh - (y1 - y0) + 20 : 0;
    int by = y + h - 44, bx = x + 12;
    if (st == DIA_LISTA) {
        if (!doc_ia_es_respuesta() && g_ia_doc == g_doc) {
            const char *rt = g_ia_sel ? "Reemplazar" : "Sustituir todo";
            bx += boton(bx, by, tw(rt, 13, 0) + 24, rt, 1, 0, 0, 0) + 6; g_hit[g_nh - 1].tipo = H_IA_BTN; g_hit[g_nh - 1].val = IA_REEMPLAZA;
        }
        bx += boton(bx, by, tw("Insertar", 13, 0) + 24, "Insertar", 0, 0, 0, 0) + 6; g_hit[g_nh - 1].tipo = H_IA_BTN; g_hit[g_nh - 1].val = IA_INSERTA;
        bx += boton(bx, by, tw("Copiar", 13, 0) + 24, "Copiar", 0, 0, 0, 0) + 6; g_hit[g_nh - 1].tipo = H_IA_BTN; g_hit[g_nh - 1].val = IA_COPIA;
    } else {
        bx += boton(bx, by, tw("Reintentar", 13, 0) + 24, "Reintentar", 1, 0, 0, 0) + 6; g_hit[g_nh - 1].tipo = H_IA_BTN; g_hit[g_nh - 1].val = IA_REPITE;
    }
}
static void pinta_menu(void)
{
    if (!g_menu) return;
    int x = g_menu_x, y = g_menu_y;
    int w = 0; for (int i = 0; i < g_nmi; ++i) { int t = tw(g_mi[i].t, 13, 0) + 40; if (t > w) w = t; }
    if (w < 180) w = 180;
    int h = g_nmi * 30 + 12;
    if (x + w > g_wx + g_ww) x = g_wx + g_ww - w - 4;
    if (y + h > g_wy + g_wh) y = g_wy + g_wh - h - 4;
    if (y < g_wy) y = g_wy;
    fb_draw_shadow(x, y, w, h, 10, 12, 4, 0x66000000u); fb_fill_rrect_aa(x, y, w, h, 10, 0xFF1A2333u);
    for (int i = 0; i < g_nmi; ++i) {
        int iy = y + 6 + i * 30;
        if (g_mi[i].on) fb_fill_rrect_aa(x + 6, iy, w - 12, 30, 6, 0xFF1A3558u);
        tx(x + 18, iy, 30, g_mi[i].t, 13, g_mi[i].on ? K_ACC2 : K_TXT, 0);
        hit(x + 6, iy, w - 12, 30, H_MENU_IT, g_mi[i].id);
    }
}
static void pinta_pie(int x, int y, int w)
{
    struct dc_doc *d = D();
    rect(x, y, w, ST_H, g_msg[0] && g_msg_err ? 0x003B1111u : K_BAR); rect(x, y, w, 1, K_LINE);
    if (g_msg[0]) { txc(x + 14, y, w - 28, ST_H, g_msg, 12, g_msg_err ? 0x00FCA5A5u : K_ACC2, 0); return; }
    char t[300]; t[0] = 0;
    uint32_t pw, pc; dc_cuenta(d, &pw, &pc);
    int pag = g_maq.nl ? g_maq.l[lin_de(&g_maq, g_cur)].pag + 1 : 1;
    cat(t, "P\303\241gina ", sizeof t); num(t, sizeof t, pag); cat(t, " de ", sizeof t); num(t, sizeof t, g_maq.npag ? g_maq.npag : 1);
    cat(t, "   \302\267   ", sizeof t); num(t, sizeof t, pw); cat(t, pw == 1 ? " palabra" : " palabras", sizeof t);
    { struct dc_pos a, b; if (sel(&a, &b)) { struct dc_doc x; if (!sub_doc(d, a, b, &x)) { uint32_t sw, sc; dc_cuenta(&x, &sw, &sc); cat(t, " (", sizeof t); num(t, sizeof t, sw); cat(t, " elegidas)", sizeof t); dc_libera(&x); } } }
    cat(t, "   \302\267   ", sizeof t); cat(t, doc_titulo(g_doc), sizeof t); if (doc_cambiado(g_doc)) cat(t, " (sin guardar)", sizeof t);
    txc(x + 14, y, w - 28, ST_H, t, 12, K_DIM, 0);
}
void doc_gui_render(uint32_t wx, uint32_t wy, uint32_t ww, uint32_t wh, int focused)
{
    doc_gui_init(); g_nh = 0;
    int x = (int)wx, y = (int)wy, w = (int)ww, h = (int)wh;
    g_wx = x; g_wy = y; g_ww = w; g_wh = h;
    fb_fill_rect(wx, wy, ww, wh, K_WIN);
    if (asegura_doc() < 0) { tx(x + 20, y + 20, 30, "No se pudo crear el documento (sin memoria).", 14, K_RED, 0); return; }
    g_ver_doc = doc_version();
    pinta_barra_herr(x, y, w);
    int hb = alto_barra();
    int pw = g_ia_panel && w > 900 ? PANEL_W : 0;
    int ay = y + TB_H, ah = h - TB_H - hb - ST_H;
    if (ah > 40) pinta_documento(x, ay, w - pw, ah, focused);
    if (pw) pinta_ia(x + w - pw, ay, pw, ah);
    if (g_barra) pinta_barra(x, y + h - hb - ST_H, w);
    pinta_pie(x, y + h - ST_H, w);
    pinta_menu();
}

/* ---------------------------------------------------------------- raton */
static int pos_en(int mx, int my, struct dc_pos *out)              /* punto de la pantalla -> posicion en el documento */
{
    struct dc_doc *d = D(); struct maq *m = &g_maq; if (!m->nl) return 0;
    int PH = zs(PAG_H, g_z);
    int ry = my - g_ay + g_scroll - GAP; int pag = ry / (PH + GAP); if (ry < 0) pag = 0;
    if (pag >= m->npag) pag = m->npag - 1;
    int yy = ry - pag * (PH + GAP) - zs(MAR_Y, g_z);
    int xx = mx - g_px0 - zs(MAR_X, g_z);
    uint32_t lo = 0, hi = m->nl; while (lo < hi) { uint32_t mid = (lo + hi) / 2; if (m->l[mid].pag < pag) lo = mid + 1; else hi = mid; }
    if (lo >= m->nl) lo = m->nl - 1;
    uint32_t best = lo;
    for (uint32_t k = lo; k < m->nl && m->l[k].pag == pag; k++) { best = k; if (yy < m->l[k].y + m->l[k].h) break; }
    const struct lin *l = &m->l[best];
    out->p = l->p; out->o = pos_de_x(&d->p[l->p], l, xx);
    return 1;
}
static int doc_gui_click_(int32_t mx, int32_t my)
{
    ++g_ver;
    doc_gui_init(); if (asegura_doc() < 0) return 0;
    int shift = keyboard_shift_held();
    for (int i = g_nh - 1; i >= 0; i--) {
        struct hit *t = &g_hit[i]; if (mx < t->x || mx >= t->x + t->w || my < t->y || my >= t->y + t->h) continue;
        if (g_menu && t->tipo != H_MENU_IT) { g_menu = M_NADA; if (t->tipo != H_BOTON) return 0; }
        if (t->tipo != H_BOTON && t->tipo != H_MENU_IT) g_cerrar_armado = 0;
        switch (t->tipo) {
        case H_BOTON: boton_accion(t->val, t->x, t->y + t->h + 4); return 0;
        case H_MENU_IT: g_menu = M_NADA; accion(t->val); return 0;
        case H_BARRA: g_foco = F_BARRA; tf_press(&g_tbarra, mx, my, shift); return 0;
        case H_BARRA2: g_foco = F_BARRA2; tf_press(&g_tbarra2, mx, my, shift); return 0;
        case H_BARRA_OK: barra_ok(0); return 0;
        case H_BARRA_ALT: barra_ok(t->val); return 0;
        case H_SUG: if (t->val < g_nsug) abre(g_sug[t->val]); return 0;
        case H_CHIP: if (t->val >= 0 && t->val < NCHIPS) ia_pide(CHIPS[t->val][1]); return 0;
        case H_IA_BTN:
            if (t->val == IA_CIERRA) { g_ia_panel = 0; if (doc_ia_estado() != DIA_PENSANDO) doc_ia_olvida(); }
            else if (t->val == IA_INSERTA) ia_aplica(0);
            else if (t->val == IA_REEMPLAZA) ia_aplica(1);
            else if (t->val == IA_COPIA) { const char *s = doc_ia_texto(); clip_set_text(s, sl(s)); avisa("Copiado."); }
            else if (t->val == IA_REPITE) { char o[400]; cpy(o, g_ia_orden, sizeof o); if (g_ia_sel && g_ia_docver == doc_version()) { g_anc = g_ia_a; g_cur = g_ia_b; } doc_ia_olvida(); ia_pide(o); }
            return 0;
        case H_IA_TXT: return 0;
        case H_VBAR: { int total = pag_y(g_maq.npag); g_scroll = (int)((int64_t)(my - g_ay) * total / (g_ah ? g_ah : 1)) - g_ah / 2; g_arrastra = 2; return 0; }
        case H_PAG: {
            struct dc_pos x; if (!pos_en(mx, my, &x)) return 0;
            if (g_foco) { g_foco = F_NADA; }
            uint64_t now = timer_get_uptime_ms();
            int dx = mx - g_ult_x, dy = my - g_ult_y;
            if (now - g_ult_clic < 450 && dx * dx + dy * dy < 36) g_nclics++; else g_nclics = 1;
            g_ult_clic = now; g_ult_x = mx; g_ult_y = my;
            if (g_nclics == 2) { struct dc_pos a, b; palabra_en(x, &a, &b); g_anc = a; g_cur = b; g_fmt_ok = 0; g_xdeseado = -1; ++g_ver; return 0; }
            if (g_nclics >= 3) { struct dc_pos a = { x.p, 0 }, b = { x.p, D()->p[x.p].n }; g_anc = a; g_cur = b; g_nclics = 0; ++g_ver; return 0; }
            g_cur = x; if (!shift) g_anc = x; g_fmt_ok = 0; g_xdeseado = -1; g_arrastra = 1; ++g_ver;
            return 0; }
        }
        return 0;
    }
    g_menu = M_NADA;
    return 0;
}
int doc_gui_click(int32_t mx, int32_t my, uint32_t wx, uint32_t wy, uint32_t ww, uint32_t wh)
{
    (void)wx; (void)wy; (void)ww; (void)wh;
    return doc_gui_click_(mx, my);
}
int doc_gui_mouse(int32_t mx, int32_t my, uint32_t wx, uint32_t wy, uint32_t ww, uint32_t wh, int wheel, int held, int rclick)
{
    int r = 0; doc_gui_init(); if (asegura_doc() < 0) return 0;
    int dentro = mx >= (int32_t)wx && my >= (int32_t)wy && mx < (int32_t)(wx + ww) && my < (int32_t)(wy + wh);
    if (held) {
        if (g_foco == F_BARRA && g_tbarra.dragging) { if (tf_drag(&g_tbarra, mx, my, held)) r = 1; }
        else if (g_foco == F_BARRA2 && g_tbarra2.dragging) { if (tf_drag(&g_tbarra2, mx, my, held)) r = 1; }
        else if (g_arrastra == 1) {
            struct dc_pos x;
            if (my > g_ay + g_ah - 10) { g_scroll += 24; r = 1; }
            if (my < g_ay + 10) { g_scroll -= 24; r = 1; }
            if (pos_en(mx, my, &x) && dc_pos_cmp(x, g_cur)) { g_cur = x; r = 1; }
        } else if (g_arrastra == 2) { int total = pag_y(g_maq.npag); int s = (int)((int64_t)(my - g_ay) * total / (g_ah ? g_ah : 1)) - g_ah / 2; if (s != g_scroll) { g_scroll = s; r = 1; } }
    } else if (g_held_ant) { g_arrastra = 0; if (g_foco == F_BARRA) tf_drag(&g_tbarra, mx, my, 0); if (g_foco == F_BARRA2) tf_drag(&g_tbarra2, mx, my, 0); }
    g_held_ant = held;
    if (rclick && dentro && mx >= g_ax && my >= g_ay && mx < g_ax + g_aw && my < g_ay + g_ah) {
        struct dc_pos a, b, x;
        if (!sel(&a, &b) && pos_en(mx, my, &x)) { g_cur = g_anc = x; }
        abre_menu(M_CTX, mx, my); r = 1;
    }
    if (wheel && dentro && !g_menu) {
        if (g_ia_panel && mx > g_ax + g_aw) { g_ia_scroll -= wheel * 40; if (g_ia_scroll < 0) g_ia_scroll = 0; }
        else if (keyboard_ctrl_held()) { g_zoom += wheel > 0 ? 10 : -10; if (g_zoom < 50) g_zoom = 50; if (g_zoom > 250) g_zoom = 250; }
        else g_scroll -= wheel * 60;
        r = 1;
    }
    if (r) ++g_ver;
    return r;
}

/* ---------------------------------------------------------------- teclado */
int doc_gui_key(char ch)
{
    int c = (uint8_t)ch, ctrl = keyboard_ctrl_held(), shift = keyboard_shift_held(); ++g_ver;
    doc_gui_init(); if (asegura_doc() < 0) return c != 27;
    struct dc_doc *d = D();
    if (g_menu) { if (c == 27) { g_menu = M_NADA; return 1; } g_menu = M_NADA; }
    if (g_foco == F_BARRA || g_foco == F_BARRA2) {
        if (c == 27) { cierra_barra(); return 1; }
        if (c == 9 && g_barra == BA_BUSCAR) { g_foco = g_foco == F_BARRA ? F_BARRA2 : F_BARRA; return 1; }
        int r = tf_key(g_foco == F_BARRA ? &g_tbarra : &g_tbarra2, ch, ctrl, shift);
        if (r == TF_ENTER) barra_ok(0);
        return 1;
    }
    if (c == 27) {
        if (g_barra) { cierra_barra(); return 1; }
        if (g_ia_panel) { g_ia_panel = 0; if (doc_ia_estado() != DIA_PENSANDO) doc_ia_olvida(); return 1; }
        struct dc_pos a, b; if (sel(&a, &b)) { g_anc = g_cur; return 1; }
        return 0;
    }
    /* UTF-8 por bytes */
    if (c >= 0x80 && !ctrl) {
        if (c >= 0xC0) { g_u8[0] = (uint8_t)c; g_u8n = 1; g_u8need = c >= 0xF0 ? 4 : c >= 0xE0 ? 3 : 2; return 1; }
        if (g_u8n && g_u8n < 4) { g_u8[g_u8n++] = (uint8_t)c; if (g_u8n == g_u8need) { escribe((const char *)g_u8, (uint32_t)g_u8n); g_u8n = 0; } }
        return 1;
    }
    g_u8n = 0;
    if (ctrl) {
        switch (c) {
        case 2: formato(DCF_B); return 1;
        case 9: formato(DCF_I); return 1;
        case 21: formato(DCF_U); return 1;
        case 26: deshace(shift); return 1;
        case 25: deshace(1); return 1;
        case 19: guarda(0); return 1;
        case 15: abre_barra(BA_ABRIR); return 1;
        case 6: case 8: abre_barra(BA_BUSCAR); return 1;
        case 14: accion(A_NUEVO); return 1;
        case 16: exporta(".pdf"); return 1;
        case 1: accion(A_TODO); return 1;
        case 12: alinea(DCA_IZQ); return 1;
        case 5: alinea(DCA_CENTRO); return 1;
        case 18: alinea(DCA_DER); return 1;
        case 31: g_zoom = g_zoom + 10 > 250 ? 250 : g_zoom + 10; g_seguir = 1; return 1;
        case 30: g_zoom = g_zoom - 10 < 50 ? 50 : g_zoom - 10; g_seguir = 1; return 1;
        case 13: case 10: intro(); return 1;
        default: return 1;
        }
    }
    switch (c) {
    case 2: { struct dc_pos a, b; if (!shift && sel(&a, &b)) { mueve_a(a, 0); return 1; } struct dc_pos x = g_cur; if (x.o) x.o = dc_ant(&d->p[x.p], x.o); else if (x.p) { x.p--; x.o = d->p[x.p].n; } mueve_a(x, shift); g_xdeseado = -1; return 1; }
    case 6: { struct dc_pos a, b; if (!shift && sel(&a, &b)) { mueve_a(b, 0); return 1; } struct dc_pos x = g_cur; if (x.o < d->p[x.p].n) x.o = dc_sig(&d->p[x.p], x.o); else if (x.p + 1 < d->np) { x.p++; x.o = 0; } mueve_a(x, shift); g_xdeseado = -1; return 1; }
    case 16: sube_baja(-1, shift); return 1;
    case 14: sube_baja(1, shift); return 1;
    case 1: inicio_fin(0, shift); g_xdeseado = -1; return 1;
    case 5: inicio_fin(1, shift); g_xdeseado = -1; return 1;
    case 28: pagina_arriba_abajo(-1, shift); return 1;
    case 29: pagina_arriba_abajo(1, shift); return 1;
    case 13: case 10: intro(); return 1;
    case 8: case 127: borra(0); return 1;
    case 4: borra(1); return 1;
    case 9: escribe("\t", 1); return 1;
    default: break;
    }
    if (c >= 32) { char s[1] = { (char)c }; escribe(s, 1); return 1; }
    return 1;
}
