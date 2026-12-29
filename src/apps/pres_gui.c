/* SOMA_633_PRES_VENTANA: la ventana de Presentaciones, al estilo de Keynote y PowerPoint.
 *   arriba     barra: el nombre (clic para cambiarlo), Diapositiva (con su diseno), Texto, Forma, Imagen, Tema, 16:9/4:3,
 *              deshacer/rehacer, Abrir, Guardar y PDF
 *   izquierda  las diapositivas en miniatura: clic elige, arrastrar las ordena
 *   centro     la diapositiva tal como se vera: clic elige un elemento (asas para cambiar su tamano, arrastrar lo mueve con guias
 *              que se pegan al centro y a los bordes de la diapositiva y de los demas); doble clic o escribir edita el texto EN SU
 *              SITIO (con su letra, sus vinetas y el autoajuste); debajo, las notas del orador
 *   derecha    el inspector: del elemento (letra, tamano, color, relleno, borde, forma, opacidad, sombra, animacion, orden) o, sin
 *              elemento, de la diapositiva (diseno, transicion, fondo, oculta)
 * Teclas: escribir edita; Esc deja de editar o quita lo elegido; Supr quita; flechas mueven (Mayus: mas); Ctrl+Z deshace y Ctrl+Mayus+Z rehace (Ctrl+Y es el historial del portapapeles del sistema); Ctrl+D duplica;
 * Ctrl+B/I negrita y cursiva; Tab y Mayus+Tab cambian el nivel de una vineta; Av Pag/Re Pag cambian de diapositiva; Ctrl+S guarda.
 * La presentacion es la de la orden "presenta" (pres.c): lo que se hace en una se ve en la otra. */
#include <stdint.h>
#include <stddef.h>
#include "pres_gui.h"
#include "rueda.h"   /* SOMA_1304_RUEDA */
#include "pres.h"
#include "pres_core.h"
#include "pres_ia.h"
#include "fb.h"
#include "sysicon.h"
#include "gui.h"
#include "mem.h"
#include "textfield.h"
#include "clipboard.h"
#include "idt.h"
#include "../lang/soma_str.h"

#define ACC    0x00FB923Cu                   /* el color de Presentaciones (el del icono) */
#define TB_H   56
#define RAIL_W 196
#define INS_W  268
#define NOTAS_H 92
#define MIN_W  150                           /* miniaturas: 150 x 84 (16:9) o 150 x 112 (4:3) */
#define ZN     320                           /* zonas que se pulsan */
#define HIST   40

/* ---- zonas: cada cosa que se pulsa se apunta al pintarla con su accion y un argumento */
enum { Z_NADA = 0, Z_NOMBRE, Z_DIAPO_NUEVA, Z_TEXTO, Z_FORMA, Z_IMAGEN, Z_TEMA, Z_FMT, Z_DESHAZ, Z_REHAZ, Z_ABRIR, Z_GUARDAR, Z_PDF,
       Z_MINI, Z_DIS_ELIGE, Z_TEMA_ELIGE, Z_FORMA_ELIGE, Z_ARCH_ELIGE, Z_CERRAR_DLG,
       Z_TAM, Z_NEG, Z_CUR, Z_ALIN, Z_VALIN, Z_VIN, Z_FAM, Z_COLOR, Z_RELLENO, Z_BORDE, Z_GROSOR, Z_FORMA_TIPO, Z_OPAC, Z_SOMBRA,
       Z_ANIM, Z_ANIM_ORD, Z_FRENTE, Z_FONDO_EL, Z_QUITA_EL, Z_RECORTE, Z_CAMBIA_IMG,
       Z_PRESENTAR, Z_EXPORTA, Z_EXP_PDF, Z_EXP_PPTX, Z_DISENO, Z_TRANS, Z_TRANS_MS, Z_FONDO, Z_OCULTA, Z_DUPLICA, Z_QUITA_DIAPO, Z_NOTAS, Z_RENOMBRA_OK,
       Z_IA, Z_IA_CREA, Z_IA_EJEMPLO,   /* SOMA_636_PRES_IA */
       Z_TABLA, Z_GRAFICO, Z_DATOS, Z_TB_ESTILO, Z_G_TIPO, Z_G_VALORES, Z_ALINEA_D, Z_CELDA, Z_DT_OP, Z_DATOS_OK,   /* SOMA_639_PRES_PRO */
       Z_PIE, Z_PIE_OK, Z_PIENUM, Z_LOGO, Z_LOGO_QUITA };
struct zona { int16_t x, y, w, h; uint8_t acc; int32_t arg; };
static struct zona Z[ZN]; static int nz;
static void zona(int x, int y, int w, int h, int acc, int arg) { if (nz < ZN && w > 0 && h > 0) { Z[nz].x = (int16_t)x; Z[nz].y = (int16_t)y; Z[nz].w = (int16_t)w; Z[nz].h = (int16_t)h; Z[nz].acc = (uint8_t)acc; Z[nz].arg = arg; nz++; } }
static const struct zona *zona_en(int x, int y) { for (int i = nz - 1; i >= 0; i--) if (x >= Z[i].x && y >= Z[i].y && x < Z[i].x + Z[i].w && y < Z[i].y + Z[i].h) return &Z[i]; return 0; }

/* ---- estado */
static int ini, sel, el = -1, dlg, dsel;           /* dsel: lo elegido con el teclado en el dialogo */                   /* dlg: 0 nada, 1 disenos, 2 temas, 3 formas, 4 imagenes, 5 abrir, 6 renombrar */
static int edita; static uint32_t cur, anc;          /* escribiendo en el elemento "el": cursor y ancla de la seleccion (bytes) */
static uint32_t ver, ver_p, ult_cambio_v; static uint64_t ult_cambio, msg_t, parpadeo_t;
static char msg[160];
static int rail_scroll;
static struct pres_arch *arch; static int narch;
static struct tfield tf_ia; static char b_ia[400]; static int ia_visto;   /* SOMA_636_PRES_IA */
static struct tfield tf_celda, tf_pie; static char b_celda[160], b_pie[96]; static int df, dc;   /* SOMA_639_PRES_PRO: datos (dlg 9) y pie (dlg 10) */
static struct tfield tf_notas, tf_nombre; static char b_notas[PR_NOTAS], b_nombre[PR_NOMBRE]; static int notas_foco;
/* el lienzo */
static int cx, cy, cw, ch;                           /* donde se ve la diapositiva */
static uint32_t *lienzo; static int lw, lh; static uint32_t lienzo_ver = ~0u; static int lienzo_sel = -1;
/* miniaturas */
static uint32_t *mini[PR_MAX]; static uint8_t mini_sucia[PR_MAX];
/* arrastres */
enum { AR_NADA = 0, AR_MUEVE, AR_ASA, AR_RAIL, AR_TEXTO };
static int ar, ar_asa, ar_x0, ar_y0, ar_activo, ar_rail_de, ar_rail_a; static int16_t ar_ex, ar_ey, ar_ew, ar_eh;
static int guia_x = -1, guia_y = -1;                 /* las guias que se ven al pegar (en unidades del lienzo) */
static uint64_t ult_clic; static int ult_clic_el = -2;
/* deshacer: el archivo entero en texto (compacto), los cambios seguidos se juntan */
static char *H_[HIST]; static uint32_t h_ini, h_n, h_pos; static uint64_t h_t; static int h_quieto;
static struct pr_elem copiado; static int hay_copiado;

static struct pr_pres *P(void) { return pres_actual(); }
static void dice(const char *a, const char *b) { uint32_t p = 0; msg[0] = 0; soma_str_put(msg, sizeof msg, &p, a); if (b) soma_str_put(msg, sizeof msg, &p, b); msg_t = timer_get_uptime_ms(); ver++; }
static void sucias(void) { for (int i = 0; i < PR_MAX; i++) mini_sucia[i] = 1; }
static void hist_guarda(int juntar)
{
    struct pr_pres *p = P(); if (!p || h_quieto) { h_quieto = 0; return; }
    uint32_t cap = 256u << 10; char *tmp = (char *)kmalloc(cap); int n = tmp ? pr_guarda(p, tmp, cap) : -1;
    if (n < 0 && tmp) { kfree(tmp); cap = 4u << 20; tmp = (char *)kmalloc(cap); n = tmp ? pr_guarda(p, tmp, cap) : -1; }   /* casi nunca: una muy grande */
    if (n < 0) { if (tmp) kfree(tmp); return; }
    uint64_t ahora = timer_get_uptime_ms();
    if (juntar && h_n && ahora - h_t < 700u) {                         /* escribir: las letras seguidas son un solo paso */
        uint32_t k = (h_ini + h_pos) % HIST; char *c = (char *)kmalloc((size_t)n + 1u);
        if (c) { for (int i = 0; i <= n; i++) c[i] = tmp[i]; if (H_[k]) kfree(H_[k]); H_[k] = c; }
        h_t = ahora; kfree(tmp); return;
    }
    while (h_n > h_pos + 1) { uint32_t k = (h_ini + h_n - 1) % HIST; if (H_[k]) { kfree(H_[k]); H_[k] = 0; } h_n--; }   /* lo rehacible se pierde */
    if (h_n == HIST) { if (H_[h_ini]) { kfree(H_[h_ini]); H_[h_ini] = 0; } h_ini = (h_ini + 1) % HIST; h_n--; if (h_pos) h_pos--; }
    char *c = (char *)kmalloc((size_t)n + 1u); if (!c) { kfree(tmp); return; }
    for (int i = 0; i <= n; i++) c[i] = tmp[i];
    kfree(tmp);
    uint32_t k = (h_ini + h_n) % HIST; H_[k] = c; h_n++; h_pos = h_n - 1; h_t = ahora;
}
static void hist_aplica(void)
{
    struct pr_pres *p = P(); char *c = H_[(h_ini + h_pos) % HIST]; if (!p || !c) return;
    uint32_t n = 0; while (c[n]) n++;
    struct pr_pres *q = (struct pr_pres *)kmalloc(sizeof *q); if (!q) return;
    if (pr_lee(q, c, n) == 0) { *p = *q; h_quieto = 1; pres_tocada(); sucias(); if (sel >= (int)p->n) sel = (int)p->n - 1; el = -1; edita = 0; }
    kfree(q);
}
static void cambiado(int juntar) { pres_tocada(); ver_p = pres_version(); if (sel >= 0 && sel < PR_MAX) mini_sucia[sel] = 1; hist_guarda(juntar); ult_cambio = timer_get_uptime_ms(); ver++; }
static void cambiado_todo(void) { sucias(); cambiado(0); }

void pres_gui_init(void)
{
    if (ini) return;
    ini = 1; tf_init(&tf_notas, b_notas, sizeof b_notas, 1); tf_init(&tf_nombre, b_nombre, sizeof b_nombre, 0); tf_init(&tf_ia, b_ia, sizeof b_ia, 0); tf_init(&tf_celda, b_celda, sizeof b_celda, 0); tf_init(&tf_pie, b_pie, sizeof b_pie, 0);
    if (!P()) return;
    sel = 0; el = -1; edita = 0; dlg = 0; sucias(); ver_p = pres_version();
    if (!h_n) hist_guarda(0);
}
void pres_gui_cierra(void)
{
    edita = 0; dlg = 0; ini = 0;
    for (int i = 0; i < PR_MAX; i++) if (mini[i]) { kfree(mini[i]); mini[i] = 0; }      /* la memoria se devuelve al cerrar */
    if (lienzo) { kfree(lienzo); lienzo = 0; lw = lh = 0; }
    if (arch) { kfree(arch); arch = 0; }
}
uint32_t pres_gui_version(void) { return ver + pres_version() * 7u; }

/* ---- utilidades de pintar */
static void boton(int x, int y, int w, int h, int icon, const char *t, int kind, int off, int acc, int arg) { si_button(x, y, w, h, icon, t, kind, ACC, off); if (!off) zona(x, y, w, h, acc, arg); }
static int chip(int x, int y, int w, const char *t, int on, int acc, int arg)
{
    if (w <= 0) w = si_text_w(t, 12, on) + 20;
    uint32_t f = on ? si_mix(SI_CARD, ACC, 90) : SI_CARD2, e = on ? ACC : SI_LINE;
    fb_fill_rrect_aa(x, y, w, 26, 13, f); fb_stroke_rrect_aa(x, y, w, 26, 13, e);
    si_text_c(x, y, w, 26, t, 12, on ? 0x00FFFFFFu : SI_TXT, on);
    zona(x, y, w, 26, acc, arg); return w;
}
static void muestra(int x, int y, uint32_t c, int on, int acc, int arg)        /* un color para elegir (arg sin usar: el color va en la zona) */
{
    if (on) fb_fill_circle(x + 12, y + 12, 13, ACC);
    if (c == PR_NADA) { fb_fill_circle(x + 12, y + 12, 10, 0x00FFFFFFu); fb_line_aa((x + 5) * 16, (y + 19) * 16, (x + 19) * 16, (y + 5) * 16, 32, 0xFFF43F5Eu); }
    else { fb_fill_circle(x + 12, y + 12, 10, SI_LINE); fb_fill_circle(x + 12, y + 12, 9, pr_color(P(), c)); }
    (void)arg; zona(x, y, 24, 24, acc, (int32_t)c);
}
static void etiqueta(int x, int y, const char *t) { si_text(x, y, 18, t, 11, SI_DIM, 1); }
static int64_t abs64(int64_t v) { return v < 0 ? -v : v; }

/* ---- conversion lienzo <-> pantalla */
static int CWU(void) { return pr_ancho(P()); }
static int ux(int x) { return cx + (int)((int64_t)x * cw / CWU()); }
static int uy(int y) { return cy + (int)((int64_t)y * ch / PR_ALTO); }
static int du(int px) { return (int)((int64_t)px * CWU() / (cw ? cw : 1)); }

/* ---- edicion de texto en el sitio */
static struct pr_elem *elem(void) { struct pr_pres *p = P(); if (!p || sel < 0 || sel >= (int)p->n || el < 0 || el >= p->d[sel].nelem) return 0; return &p->d[sel].e[el]; }
static int con_texto(const struct pr_elem *e) { return e && (e->tipo == PR_E_TEXTO || e->tipo == PR_E_FORMA); }
static uint32_t tlen(const char *t) { uint32_t n = 0; while (t[n]) n++; return n; }
static uint32_t u8_ant(const char *t, uint32_t o) { if (!o) return 0; o--; while (o && ((unsigned char)t[o] & 0xC0) == 0x80) o--; return o; }
static uint32_t u8_sig(const char *t, uint32_t o) { uint32_t n = tlen(t); if (o >= n) return n; o++; while (o < n && ((unsigned char)t[o] & 0xC0) == 0x80) o++; return o; }
static void empieza_edicion(int al_final)
{
    struct pr_elem *e = elem(); if (!con_texto(e)) return;
    edita = 1; uint32_t n = tlen(e->texto); cur = al_final ? n : 0; anc = cur; parpadeo_t = timer_get_uptime_ms(); dlg = 0; notas_foco = 0;
}
static void borra_sel(struct pr_elem *e)
{
    if (cur == anc) return;
    uint32_t a = cur < anc ? cur : anc, b = cur < anc ? anc : cur, n = tlen(e->texto);
    for (uint32_t i = b; i <= n; i++) e->texto[a + i - b] = e->texto[i];
    cur = anc = a;
}
static void inserta(const char *s, uint32_t k)
{
    struct pr_elem *e = elem(); if (!e) return;
    borra_sel(e);
    uint32_t n = tlen(e->texto);
    if (n + k + 1 > PR_TEXTO) { k = PR_TEXTO - 1 - n; while (k && ((unsigned char)s[k] & 0xC0) == 0x80) k--; }
    if (!k) return;
    for (uint32_t i = n + 1; i-- > cur;) e->texto[i + k] = e->texto[i];
    for (uint32_t i = 0; i < k; i++) e->texto[cur + i] = (s[i] == '\r') ? '\n' : s[i];
    cur += k; anc = cur;
    cambiado(1);
}
static uint32_t ini_parrafo(const char *t, uint32_t o) { while (o && t[o - 1] != '\n') o--; return o; }
static int tecla_texto(int c, int ctrl, int shift)                  /* 1 = atendida */
{
    struct pr_elem *e = elem(); if (!e || !edita) return 0;
    char *t = e->texto; uint32_t n = tlen(t);
    if (cur > n) cur = n;
    if (anc > n) anc = n;
    struct pr_maq m; int x, y, h;
    if (ctrl) {
        if (c == 'a' || c == 'A' || c == 1) { anc = 0; cur = n; return 1; }
        return 0;
    }
    switch (c) {
    case 27: edita = 0; return 1;
    case 8: case 127:
        if (cur != anc) borra_sel(e);
        else if (cur) { uint32_t a = u8_ant(t, cur); for (uint32_t i = cur; i <= n; i++) t[a + i - cur] = t[i]; cur = anc = a; }
        cambiado(1); return 1;
    case 4:
        if (cur != anc) borra_sel(e);
        else if (cur < n) { uint32_t b = u8_sig(t, cur); for (uint32_t i = b; i <= n; i++) t[cur + i - b] = t[i]; }
        cambiado(1); return 1;
    case 2: cur = (!shift && cur != anc) ? (cur < anc ? cur : anc) : u8_ant(t, cur); if (!shift) { anc = cur; } return 1;
    case 6: cur = (!shift && cur != anc) ? (cur > anc ? cur : anc) : u8_sig(t, cur); if (!shift) { anc = cur; } return 1;
    case 16: case 14: {                                                  /* arriba y abajo, por las lineas tal como se ven */
        pr_maquetar_elem(P(), e, cw, pres_lienzo(), &m); pr_cursor_xy(&m, pres_lienzo(), cur, &x, &y, &h);
        int k = pr_linea_de(&m, cur), k2 = c == 16 ? k - 1 : k + 1;
        if (k2 < 0) cur = 0; else if (k2 >= m.nl) cur = n; else cur = pr_cursor_en(&m, pres_lienzo(), x, m.ly[k2] + 1);
        if (!shift) { anc = cur; }
        return 1; }
    case 1: { pr_maquetar_elem(P(), e, cw, pres_lienzo(), &m); cur = m.L[pr_linea_de(&m, cur)].ini; if (!shift) { anc = cur; }
        return 1; }
    case 5: { pr_maquetar_elem(P(), e, cw, pres_lienzo(), &m); int k = pr_linea_de(&m, cur); cur = m.L[k].ini + m.L[k].len; if (!shift) { anc = cur; }
        return 1; }
    case 13: case 10: inserta("\n", 1); return 1;
    case 9: {                                                            /* Tab: un nivel mas (o menos con Mayus) en el parrafo */
        uint32_t a = ini_parrafo(t, cur);
        if (shift) { if (t[a] == '\t') { for (uint32_t i = a + 1; i <= n; i++) t[i - 1] = t[i]; if (cur > a) cur--; anc = cur; cambiado(0); } }
        else if (n + 1 < PR_TEXTO) { int nv = 0; while (t[a + nv] == '\t') nv++; if (nv < 4) { for (uint32_t i = n + 1; i-- > a;) t[i + 1] = t[i]; t[a] = '\t'; cur++; anc = cur; cambiado(0); } }
        return 1; }
    default:
        if ((unsigned char)c >= 32 || (unsigned char)c >= 0x80) { char s = (char)c; inserta(&s, 1); return 1; }
    }
    return 0;
}

/* ---- dibujar */
static void asegura_lienzo(void)
{
    struct pr_pres *p = P(); if (!p) return;
    if (!lienzo || lw != cw || lh != ch) { if (lienzo) kfree(lienzo); lienzo = (uint32_t *)kmalloc((size_t)cw * ch * 4u); lw = cw; lh = ch; lienzo_ver = ~0u; if (!lienzo) { lw = lh = 0; return; } }
    uint32_t v = pres_version();
    if (v != lienzo_ver || lienzo_sel != sel) { pres_pinta(p, sel, lienzo, cw, ch, PR_MODO_EDITAR, 0); lienzo_ver = v; lienzo_sel = sel; }
}
static void dibuja_barra(int x, int y, int w)
{
    struct pr_pres *p = P();
    fb_fill_rect((uint32_t)x, (uint32_t)y, (uint32_t)w, TB_H, SI_SIDE);
    fb_fill_rect((uint32_t)x, (uint32_t)(y + TB_H - 1), (uint32_t)w, 1, SI_LINE);
    si_badge(x + 14, y + 12, 32, SI_IMAGE, ACC);
    int nw = si_text_w(p->nombre, 15, 1); if (nw > 260) nw = 260;
    si_text_fit(x + 56, y + 8, 22, p->nombre, 260, 15, SI_TXT, 1); zona(x + 56, y + 6, nw + 8, 24, Z_NOMBRE, 0);
    char l[96]; uint32_t q = 0; l[0] = 0; soma_str_put_dec(l, sizeof l, &q, p->n); soma_str_put(l, sizeof l, &q, p->n == 1 ? " diapositiva  \xc2\xb7  " : " diapositivas  \xc2\xb7  ");
    soma_str_put(l, sizeof l, &q, pr_tema(p->tema)->nombre); soma_str_put(l, sizeof l, &q, p->ancho43 ? "  \xc2\xb7  4:3" : "  \xc2\xb7  16:9");
    si_text(x + 56, y + 30, 18, l, 11, SI_DIM, 0);
    int bx = x + 340;
    /* SOMA_639_PRES_PRO: tambien Tabla y Grafico; si no cabe todo, los de insertar se quedan en su icono */
    int corto = w < 1880;
    static const int IC[6] = { SI_EDIT, SI_GRID, SI_IMAGE, SI_LIST, SI_LEVEL, SI_SPARK }, AN[6] = { 84, 86, 94, 84, 98, 84 }, AC[6] = { Z_TEXTO, Z_FORMA, Z_IMAGEN, Z_TABLA, Z_GRAFICO, Z_TEMA };
    static const char *const TX[6] = { "Texto", "Forma", "Imagen", "Tabla", "Gr\xc3\xa1" "fico", "Tema" };
    boton(bx, y + 12, 128, 32, SI_PLUS, "Diapositiva", SIB_ACCENT, 0, Z_DIAPO_NUEVA, 0); bx += 136;
    for (int k = 0; k < 6; k++) { int bw = corto && k < 5 ? 40 : AN[k]; boton(bx, y + 12, bw, 32, IC[k], corto && k < 5 ? 0 : TX[k], SIB_NEUTRAL, 0, AC[k], 0); bx += bw + (corto && k < 5 ? 4 : 6); }
    bx += 2; bx += chip(bx, y + 15, 52, "16:9", !p->ancho43, Z_FMT, 0) + 4; bx += chip(bx, y + 15, 44, "4:3", p->ancho43, Z_FMT, 1) + 12;
    int r = x + w - 14;
    r -= 124; boton(r, y + 12, 124, 32, SI_PLAY, "Presentar", SIB_ACCENT, 0, Z_PRESENTAR, 0);   /* SOMA_634 */
    r -= 112; boton(r, y + 12, 106, 32, SI_SEND, "Exportar", SIB_NEUTRAL, 0, Z_EXPORTA, 0);   /* SOMA_635: PDF o PowerPoint */
    r -= 116; boton(r, y + 12, 110, 32, SI_SAVE, "Guardar", SIB_NEUTRAL, 0, Z_GUARDAR, 0);
    r -= 94; boton(r, y + 12, 88, 32, SI_FOLDER, "Abrir", SIB_NEUTRAL, 0, Z_ABRIR, 0);
    if (r - 140 > bx) { r -= 140; boton(r, y + 12, 134, 32, SI_SPARK, "Crear con IA", SIB_NEUTRAL, 0, Z_IA, 0); }   /* SOMA_636_PRES_IA */
    r -= 46; if (r > bx) boton(r, y + 12, 40, 32, SI_REDO, 0, SIB_GHOST, h_pos + 1 >= h_n, Z_REHAZ, 0);
    r -= 44; if (r > bx) boton(r, y + 12, 40, 32, SI_UNDO, 0, SIB_GHOST, !h_n || !h_pos, Z_DESHAZ, 0);
}
static void dibuja_rail(int x, int y, int w, int h)
{
    struct pr_pres *p = P();
    fb_fill_rect((uint32_t)x, (uint32_t)y, (uint32_t)w, (uint32_t)h, SI_SIDE);
    fb_fill_rect((uint32_t)(x + w - 1), (uint32_t)y, 1, (uint32_t)h, SI_LINE);
    int mh = MIN_W * PR_ALTO / pr_ancho(p), paso = mh + 22;
    int tot = (int)p->n * paso + 16; if (rail_scroll > tot - h) rail_scroll = tot - h; if (rail_scroll < 0) rail_scroll = 0;
    fb_set_clip(x, y, w, h);
    for (uint32_t i = 0; i < p->n; i++) {
        int my = y + 12 + (int)i * paso - rail_scroll, mx = x + 10;
        if (my + mh < y || my > y + h) continue;
        if (!mini[i]) { mini[i] = (uint32_t *)kmalloc((size_t)MIN_W * (MIN_W * 3u / 4u + 1u) * 4u); mini_sucia[i] = 1; }
        if (mini[i] && mini_sucia[i]) { pres_pinta(p, (int)i, mini[i], MIN_W, mh, 0, 0); mini_sucia[i] = 0; }
        int dx = mx + 22;
        if ((int)i == sel) fb_fill_rrect_aa(dx - 4, my - 4, MIN_W + 8, mh + 8, 8, ACC);
        if (mini[i]) fb_blit(dx, my, mini[i], MIN_W, mh, MIN_W);
        fb_stroke_rrect_aa(dx, my, MIN_W, mh, 3, (int)i == sel ? ACC : SI_LINE);
        if (p->d[i].oculta) { fb_fill_rect_alpha(dx, my, MIN_W, mh, 0xA0101826u); si_text_c(dx, my, MIN_W, mh, "oculta", 11, SI_DIM, 1); }
        char n[8]; uint32_t q = 0; n[0] = 0; soma_str_put_dec(n, sizeof n, &q, i + 1);
        si_text_r(dx - 6, my, 18, n, 11, (int)i == sel ? ACC : SI_DIM, 1);
        if (ar == AR_RAIL && ar_activo && ar_rail_a == (int)i) fb_fill_rect((uint32_t)dx, (uint32_t)(my - 9), MIN_W, 3, ACC);
        zona(mx, my - 6, MIN_W + 22, mh + 12, Z_MINI, (int32_t)i);
    }
    if (ar == AR_RAIL && ar_activo && ar_rail_a == (int)p->n) fb_fill_rect((uint32_t)(x + 32), (uint32_t)(y + 12 + (int)p->n * paso - rail_scroll - 9), MIN_W, 3, ACC);
    fb_reset_clip();
}
static void asas(const struct pr_elem *e, int *hx, int *hy)       /* las 8 asas: esquinas y medios */
{
    int x0 = ux(e->x), y0 = uy(e->y), x1 = ux(e->x + e->w), y1 = uy(e->y + e->h), xm = (x0 + x1) / 2, ym = (y0 + y1) / 2;
    int X[8] = { x0, xm, x1, x1, x1, xm, x0, x0 }, Y[8] = { y0, y0, y0, ym, y1, y1, y1, ym };
    for (int k = 0; k < 8; k++) { hx[k] = X[k]; hy[k] = Y[k]; }
}
static void dibuja_lienzo(int x, int y, int w, int h)
{
    struct pr_pres *p = P();
    fb_fill_rect((uint32_t)x, (uint32_t)y, (uint32_t)w, (uint32_t)h, SI_WIN);
    int ah = h - NOTAS_H - 24, aw = w - 48;
    cw = aw; ch = cw * PR_ALTO / pr_ancho(p);
    if (ch > ah) { ch = ah; cw = ch * pr_ancho(p) / PR_ALTO; }
    if (cw < 64 || ch < 36) return;
    cx = x + (w - cw) / 2; cy = y + 16 + (ah - ch) / 2;
    asegura_lienzo();
    fb_draw_box_shadow(cx, cy, cw, ch, 4, 0, 8, 0, 24, 0x70000000u);
    if (lienzo) fb_blit(cx, cy, lienzo, cw, ch, cw);
    fb_set_clip(cx, cy, cw, ch);
    /* guias que pegan */
    if (guia_x >= 0) fb_fill_rect((uint32_t)ux(guia_x), (uint32_t)cy, 1, (uint32_t)ch, 0x00F472B6u);
    if (guia_y >= 0) fb_fill_rect((uint32_t)cx, (uint32_t)uy(guia_y), (uint32_t)cw, 1, 0x00F472B6u);
    struct pr_elem *e = elem();
    if (e) {
        int x0 = ux(e->x), y0 = uy(e->y), x1 = ux(e->x + e->w), y1 = uy(e->y + e->h);
        if (edita && con_texto(e)) {                                      /* la seleccion y el cursor, sobre el texto de verdad */
            struct pr_maq m; pr_maquetar_elem(p, e, cw, pres_lienzo(), &m);
            uint32_t a = cur < anc ? cur : anc, b = cur < anc ? anc : cur;
            if (a != b) for (int k = 0; k < m.nl; k++) {
                uint32_t li = m.L[k].ini, lf = li + m.L[k].len; if (b < li || a > lf || (b == li && k)) continue;
                uint32_t sa = a > li ? a : li, sb = b < lf ? b : lf;
                int xa = m.lx[k] + (sa > li ? pres_lienzo()->ancho(0, m.t + li, sa - li, m.px, m.fl) : 0);
                int xb = m.lx[k] + (sb > li ? pres_lienzo()->ancho(0, m.t + li, sb - li, m.px, m.fl) : 0);
                if (b > lf && k + 1 < m.nl) xb += m.px / 3;                  /* el salto de linea seleccionado */
                fb_fill_rect_alpha(cx + xa, cy + m.ly[k], xb - xa > 2 ? xb - xa : 3, m.lh, 0x60FB923Cu);
            }
            if (((timer_get_uptime_ms() - parpadeo_t) / 530u) % 2u == 0u) { int xx, yy, hh; pr_cursor_xy(&m, pres_lienzo(), cur, &xx, &yy, &hh); fb_fill_rect((uint32_t)(cx + xx), (uint32_t)(cy + yy), 2, (uint32_t)hh, ACC); }
            fb_stroke_rrect_aa(x0 - 2, y0 - 2, x1 - x0 + 4, y1 - y0 + 4, 3, 0x00FB923Cu);
        } else {
            fb_stroke_rrect_aa(x0 - 1, y0 - 1, x1 - x0 + 2, y1 - y0 + 2, 2, ACC);
            int hx[8], hy[8]; asas(e, hx, hy);
            for (int k = 0; k < 8; k++) { fb_fill_rrect_aa(hx[k] - 5, hy[k] - 5, 10, 10, 3, 0x00FFFFFFu); fb_stroke_rrect_aa(hx[k] - 5, hy[k] - 5, 10, 10, 3, ACC); }
        }
    }
    fb_reset_clip();
    /* las notas del orador */
    int ny = y + h - NOTAS_H - 4, nx = cx, nw = cw;
    fb_fill_rrect_aa(nx, ny, nw, NOTAS_H, 10, SI_CARD);
    if (!notas_foco) { uint32_t q = 0; b_notas[0] = 0; soma_str_put(b_notas, sizeof b_notas, &q, p->d[sel].notas); }
    tf_render(&tf_notas, nx + 10, ny + 8, nw - 20, NOTAS_H - 16, notas_foco, "Notas del orador (solo las ves t\xc3\xba al presentar)", SI_TXT);
    zona(nx, ny, nw, NOTAS_H, Z_NOTAS, 0);
}
static const uint32_t COLORES[] = { PR_C(PR_CT_TEXTO), PR_C(PR_CT_TITULO), PR_C(PR_CT_ACENTO), PR_C(PR_CT_ACENTO2), PR_C(PR_CT_ACENTO3), PR_C(PR_CT_SUAVE), 0xFFFFFF, 0x111111 };
static const uint32_t RELLENOS[] = { PR_NADA, PR_C(PR_CT_ACENTO), PR_C(PR_CT_ACENTO2), PR_C(PR_CT_ACENTO3), PR_C(PR_CT_FONDO2), PR_C(PR_CT_SUAVE), 0xFFFFFF, 0x111111 };
static void dibuja_inspector(int x, int y, int w, int h)
{
    struct pr_pres *p = P();
    fb_fill_rect((uint32_t)x, (uint32_t)y, (uint32_t)w, (uint32_t)h, SI_SIDE);
    fb_fill_rect((uint32_t)x, (uint32_t)y, 1, (uint32_t)h, SI_LINE);
    int px = x + 16, yy = y + 14, iw = w - 32;
    struct pr_elem *e = elem(); struct pr_diapo *dp = &p->d[sel];
    if (e) {
        static const char *const TN[PR_E_N] = { "", "Texto", "Imagen", "Forma", "Tabla", "Gr\xc3\xa1" "fico" };
        si_text(px, yy, 24, e->tipo == PR_E_FORMA ? pr_nombre_forma(e->forma) : TN[e->tipo < PR_E_N ? e->tipo : 0], 15, SI_TXT, 1); yy += 34;
        if (e->tipo == PR_E_TABLA || e->tipo == PR_E_GRAFICO) {            /* SOMA_639_PRES_PRO */
            boton(px, yy, iw, 32, SI_EDIT, "Editar los datos", SIB_ACCENT, 0, Z_DATOS, 0); yy += 42;
            if (e->tipo == PR_E_TABLA) {
                etiqueta(px, yy, "ESTILO"); yy += 22;
                int bx = px; bx += chip(bx, yy, 0, "Cabecera", e->forma & PR_TB_CABECERA, Z_TB_ESTILO, PR_TB_CABECERA) + 4;
                bx += chip(bx, yy, 0, "Bandas", e->forma & PR_TB_BANDAS, Z_TB_ESTILO, PR_TB_BANDAS) + 4; chip(bx, yy, 0, "1.\xc2\xaa col.", e->forma & PR_TB_COL1, Z_TB_ESTILO, PR_TB_COL1); yy += 36;
            } else {
                etiqueta(px, yy, "TIPO"); yy += 22;
                int bx = px; for (int k = 0; k < PR_G_N; k++) { const char *t = pr_titulo_grafico(k); int cwid = si_text_w(t, 12, 0) + 20; if (bx + cwid > x + w - 12) { bx = px; yy += 30; } bx += chip(bx, yy, cwid, t, e->forma == k, Z_G_TIPO, k) + 4; }
                yy += 32; chip(px, yy, 0, "Ver los valores", e->flags & PR_NUMERADA, Z_G_VALORES, 0); yy += 36;
            }
            etiqueta(px, yy, "LETRA"); yy += 22;
            boton(px, yy, 30, 28, SI_MINUS, 0, SIB_GHOST, 0, Z_TAM, -1);
            { char t[12]; uint32_t q = 0; t[0] = 0; soma_str_put_dec(t, sizeof t, &q, e->tam); si_text_c(px + 32, yy, 40, 28, t, 13, SI_TXT, 1); }
            boton(px + 74, yy, 30, 28, SI_PLUS, 0, SIB_GHOST, 0, Z_TAM, 1); yy += 36;
            for (int k = 0; k < 8; k++) muestra(px + k * 29, yy, COLORES[k], e->color == COLORES[k], Z_COLOR, 0);
            yy += 34;
        }
        if (con_texto(e)) {
            etiqueta(px, yy, "LETRA"); yy += 22;
            boton(px, yy, 30, 28, SI_MINUS, 0, SIB_GHOST, 0, Z_TAM, -1);
            char t[12]; uint32_t q = 0; t[0] = 0; soma_str_put_dec(t, sizeof t, &q, e->tam); si_text_c(px + 32, yy, 40, 28, t, 13, SI_TXT, 1);
            boton(px + 74, yy, 30, 28, SI_PLUS, 0, SIB_GHOST, 0, Z_TAM, 1);
            chip(px + 114, yy + 1, 30, "N", e->flags & PR_NEGRITA, Z_NEG, 0); chip(px + 148, yy + 1, 30, "C", e->flags & PR_CURSIVA, Z_CUR, 0); yy += 36;
            static const char *const FA[PR_FAM_N] = { "Tema", "Sans", "Serif", "Mono" };
            { int bx = px; for (int k = 0; k < PR_FAM_N; k++) bx += chip(bx, yy, 0, FA[k], e->familia == k, Z_FAM, k) + 4; } yy += 34;
            static const char *const AL[3] = { "Izquierda", "Centro", "Derecha" }, *const VA[3] = { "Arriba", "Medio", "Abajo" };
            { int bx = px; for (int k = 0; k < 3; k++) bx += chip(bx, yy, 0, AL[k], e->alin == k, Z_ALIN, k) + 4; } yy += 32;
            { int bx = px; for (int k = 0; k < 3; k++) bx += chip(bx, yy, 0, VA[k], e->valin == k, Z_VALIN, k) + 4; } yy += 32;
            { int v = e->flags & PR_NUMERADA ? 2 : e->flags & PR_VINETAS ? 1 : 0; static const char *const VI[3] = { "Sin vi\xc3\xb1" "etas", "Vi\xc3\xb1" "etas", "1. 2. 3." };
              int bx = px; for (int k = 0; k < 3; k++) bx += chip(bx, yy, 0, VI[k], v == k, Z_VIN, k) + 4; } yy += 36;
            etiqueta(px, yy, "COLOR DE LA LETRA"); yy += 22;
            for (int k = 0; k < 8; k++) muestra(px + k * 29, yy, COLORES[k], e->color == COLORES[k], Z_COLOR, 0);
            yy += 34;
        }
        if (e->tipo == PR_E_FORMA) {
            etiqueta(px, yy, "FORMA"); yy += 22;
            static const char *const FN[PR_F_N] = { "Rect.", "Redondo", "Elipse", "L\xc3\xadnea", "Flecha", "Tri\xc3\xa1ngulo", "Estrella" };
            int bx = px; for (int k = 0; k < PR_F_N; k++) { int cwid = si_text_w(FN[k], 12, 0) + 20; if (bx + cwid > x + w - 12) { bx = px; yy += 30; } bx += chip(bx, yy, cwid, FN[k], e->forma == k, Z_FORMA_TIPO, k) + 4; }
            yy += 36;
        }
        if (e->tipo == PR_E_IMAGEN) {
            etiqueta(px, yy, "IMAGEN"); yy += 22;
            chip(px, yy, 0, "Llenar", !e->recorte, Z_RECORTE, 0); chip(px + 68, yy, 0, "Encajar", e->recorte, Z_RECORTE, 1);
            boton(px + 146, yy - 2, iw - 146, 30, SI_IMAGE, "Cambiar", SIB_NEUTRAL, 0, Z_CAMBIA_IMG, 0); yy += 36;
        }
        if (e->tipo != PR_E_IMAGEN && e->tipo != PR_E_GRAFICO) { etiqueta(px, yy, e->tipo == PR_E_TABLA ? "COLOR DE LA CABECERA" : "RELLENO"); yy += 22; for (int k = 0; k < 8; k++) muestra(px + k * 29, yy, RELLENOS[k], e->relleno == RELLENOS[k], Z_RELLENO, 0); yy += 34; }
        if (e->tipo != PR_E_GRAFICO) {
            etiqueta(px, yy, e->tipo == PR_E_TABLA ? "L\xc3\x8dNEAS" : "BORDE"); yy += 22;
            for (int k = 0; k < 6; k++) muestra(px + k * 29, yy, RELLENOS[k == 0 ? 0 : k == 5 ? 6 : k], e->borde == RELLENOS[k == 0 ? 0 : k == 5 ? 6 : k], Z_BORDE, 0);
            if (e->tipo != PR_E_TABLA) { boton(px + 176, yy, 26, 24, SI_MINUS, 0, SIB_GHOST, 0, Z_GROSOR, -1); boton(px + 204, yy, 26, 24, SI_PLUS, 0, SIB_GHOST, 0, Z_GROSOR, 1); }
            yy += 34;
        }
        etiqueta(px, yy, "OPACIDAD Y SOMBRA"); yy += 22;
        boton(px, yy, 30, 28, SI_MINUS, 0, SIB_GHOST, 0, Z_OPAC, -10);
        { char t[12]; uint32_t q = 0; t[0] = 0; soma_str_put_dec(t, sizeof t, &q, e->opacidad); soma_str_put(t, sizeof t, &q, " %"); si_text_c(px + 32, yy, 52, 28, t, 12, SI_TXT, 1); }
        boton(px + 86, yy, 30, 28, SI_PLUS, 0, SIB_GHOST, 0, Z_OPAC, 10);
        chip(px + 128, yy + 1, 0, "Sombra", e->flags & PR_SOMBRA, Z_SOMBRA, 0); yy += 38;
        etiqueta(px, yy, "ANIMACI\xc3\x93N AL PRESENTAR"); yy += 22;
        static const char *const AN[PR_AN_N] = { "Ninguna", "Aparece", "Fundido", "Sube", "Zoom" };
        { int bx = px; for (int k = 0; k < PR_AN_N; k++) { int cwid = si_text_w(AN[k], 12, 0) + 20; if (bx + cwid > x + w - 12) { bx = px; yy += 30; } bx += chip(bx, yy, cwid, AN[k], e->anim == k, Z_ANIM, k) + 4; } yy += 32; }
        if (e->anim) { si_text(px, yy, 28, "Paso", 12, SI_DIM, 0); boton(px + 44, yy, 28, 28, SI_MINUS, 0, SIB_GHOST, 0, Z_ANIM_ORD, -1);
            char t[8]; uint32_t q = 0; t[0] = 0; soma_str_put_dec(t, sizeof t, &q, e->anim_orden); si_text_c(px + 74, yy, 30, 28, t, 13, SI_TXT, 1);
            boton(px + 106, yy, 28, 28, SI_PLUS, 0, SIB_GHOST, 0, Z_ANIM_ORD, 1); yy += 36; }
        etiqueta(px, yy, "EN LA DIAPOSITIVA"); yy += 22;                 /* SOMA_639_PRES_PRO: alinear */
        { static const char *const AD[6] = { "Izquierda", "Centro", "Derecha", "Arriba", "Medio", "Abajo" }; int cwid = (iw - 8) / 3;
          for (int k = 0; k < 6; k++) chip(px + (k % 3) * (cwid + 4), yy + (k / 3) * 30, cwid, AD[k], 0, Z_ALINEA_D, k);
          yy += 64; }
        yy += 4;
        boton(px, yy, (iw - 8) / 2, 30, SI_NONE, "Al frente", SIB_NEUTRAL, 0, Z_FRENTE, 0); boton(px + (iw + 8) / 2, yy, (iw - 8) / 2, 30, SI_NONE, "Al fondo", SIB_NEUTRAL, 0, Z_FONDO_EL, 0); yy += 38;
        boton(px, yy, iw, 30, SI_TRASH, "Quitar el elemento", SIB_DANGER, 0, Z_QUITA_EL, 0);
        return;
    }
    char t[48]; uint32_t q = 0; t[0] = 0; soma_str_put(t, sizeof t, &q, "Diapositiva "); soma_str_put_dec(t, sizeof t, &q, (uint32_t)sel + 1);
    si_text(px, yy, 24, t, 15, SI_TXT, 1); yy += 34;
    etiqueta(px, yy, "DISE\xc3\x91O"); yy += 22;
    for (int k = 0; k < PR_D_N; k++) { int cwid = (iw - 6) / 2; chip(px + (k & 1) * (cwid + 6), yy + (k / 2) * 30, cwid, pr_titulo_diseno(k), dp->diseno == k, Z_DISENO, k); }
    yy += (PR_D_N + 1) / 2 * 30 + 12;
    etiqueta(px, yy, "TRANSICI\xc3\x93N"); yy += 22;
    static const char *const TR[PR_T_N] = { "Corte", "Fundido", "Empuja", "Barrido", "Zoom" };
    { int bx = px; for (int k = 0; k < PR_T_N; k++) { int cwid = si_text_w(TR[k], 12, 0) + 20; if (bx + cwid > x + w - 12) { bx = px; yy += 30; } bx += chip(bx, yy, cwid, TR[k], dp->trans == k, Z_TRANS, k) + 4; } yy += 34; }
    if (dp->trans) { boton(px, yy, 30, 28, SI_MINUS, 0, SIB_GHOST, 0, Z_TRANS_MS, -100); char m[16]; uint32_t q2 = 0; m[0] = 0; soma_str_put_dec(m, sizeof m, &q2, dp->trans_ms); soma_str_put(m, sizeof m, &q2, " ms");
        si_text_c(px + 32, yy, 70, 28, m, 12, SI_TXT, 1); boton(px + 104, yy, 30, 28, SI_PLUS, 0, SIB_GHOST, 0, Z_TRANS_MS, 100); yy += 38; }
    etiqueta(px, yy, "FONDO"); yy += 22;
    { static const uint32_t FO[8] = { PR_NADA, PR_C(PR_CT_FONDO2), PR_C(PR_CT_ACENTO), PR_C(PR_CT_ACENTO2), 0xFFFFFF, 0xF5F5F4, 0x111827, 0x000000 };
      for (int k = 0; k < 8; k++) muestra(px + k * 29, yy, FO[k], dp->fondo == FO[k], Z_FONDO, 0); }
    yy += 32; si_text(px, yy, 16, "(el tachado: el del tema)", 10, SI_FAINT, 0); yy += 26;
    chip(px, yy, 0, dp->oculta ? "Oculta al presentar" : "Se ve al presentar", dp->oculta, Z_OCULTA, 0); yy += 38;
    etiqueta(px, yy, "EN TODAS (MENOS LA PORTADA)"); yy += 22;          /* SOMA_639_PRES_PRO: el patron */
    chip(px, yy, 0, "N\xc3\xbamero de diapositiva", p->pie_num, Z_PIENUM, 0); yy += 32;
    boton(px, yy, iw, 30, SI_EDIT, p->pie[0] ? p->pie : "Pie de p\xc3\xa1gina\xe2\x80\xa6", SIB_NEUTRAL, 0, Z_PIE, 0); yy += 36;
    if (p->logo[0]) { boton(px, yy, iw - 40, 30, SI_IMAGE, "Cambiar el logo", SIB_NEUTRAL, 0, Z_LOGO, 0); boton(px + iw - 34, yy, 34, 30, SI_TRASH, 0, SIB_GHOST, 0, Z_LOGO_QUITA, 0); }
    else boton(px, yy, iw, 30, SI_IMAGE, "Poner un logo\xe2\x80\xa6", SIB_NEUTRAL, 0, Z_LOGO, 0);
    yy += 40;
    boton(px, yy, (iw - 8) / 2, 30, SI_COPY, "Duplicar", SIB_NEUTRAL, 0, Z_DUPLICA, 0);
    boton(px + (iw + 8) / 2, yy, (iw - 8) / 2, 30, SI_TRASH, "Quitar", SIB_DANGER, p->n <= 1, Z_QUITA_DIAPO, 0);
}
static void tarjeta_dialogo(int x, int y, int w, int h, const char *titulo)
{
    fb_draw_box_shadow(x, y, w, h, 14, 0, 10, 0, 30, 0x90000000u);
    fb_fill_rrect_aa(x, y, w, h, 14, 0xF8111827u); fb_stroke_rrect_aa(x, y, w, h, 14, ACC);
    si_text(x + 18, y + 10, 28, titulo, 15, SI_TXT, 1);
    boton(x + w - 44, y + 10, 30, 28, SI_CLOSE, 0, SIB_GHOST, 0, Z_CERRAR_DLG, 0);
}
static void dibuja_dialogo(int wx, int wy, int ww, int wh)
{
    struct pr_pres *p = P();
    if (!dlg) return;
    zona(wx, wy, ww, wh, Z_NADA, 0);                                    /* lo de debajo no se pulsa */
    if (dlg == 1 || dlg == 2) {                                         /* disenos (para la nueva) o temas: con su vista */
        int n = dlg == 1 ? PR_D_N : PR_TEMAS, cols = 4, tw = 200, th = tw * PR_ALTO / pr_ancho(p), dw = cols * (tw + 16) + 24, dh = 60 + ((n + cols - 1) / cols) * (th + 40);
        int dx = wx + (ww - dw) / 2, dy = wy + TB_H + 20;
        tarjeta_dialogo(dx, dy, dw, dh, dlg == 1 ? "Nueva diapositiva" : "Tema");
        static uint32_t *vista[PR_TEMAS + PR_D_N]; static struct pr_pres *demo; static uint32_t demo_v = ~0u;
        if (!demo) demo = (struct pr_pres *)kmalloc(sizeof *demo);
        if (!demo) return;
        uint32_t clave = (uint32_t)dlg * 1000u + p->tema * 10u + p->ancho43 + pres_version() * 0u;
        for (int k = 0; k < n; k++) {
            int tx = dx + 16 + (k % cols) * (tw + 16), ty = dy + 50 + (k / cols) * (th + 40);
            uint32_t **v = &vista[dlg == 1 ? k : PR_D_N + k];
            if (!*v) *v = (uint32_t *)kmalloc((size_t)tw * th * 4u);
            if (*v && demo_v != clave + (uint32_t)k * 0u) {
                pr_nueva(demo, "Demo", dlg == 2 ? k : p->tema, p->ancho43);
                if (dlg == 1) { pr_diapo_diseno(demo, 0, k); }
                else { pr_texto(demo, 0, 0, "T\xc3\xadtulo"); pr_texto(demo, 0, 1, pr_tema(k)->nombre); }
                pres_pinta(demo, 0, *v, tw, th, PR_MODO_EDITAR, 0);
            }
            if (*v) fb_blit(tx, ty, *v, tw, th, tw);
            int on = dlg == 2 && p->tema == k;
            if (k == dsel) fb_stroke_rrect_aa(tx - 4, ty - 4, tw + 8, th + 30, 6, 0x00FFFFFFu);
            fb_stroke_rrect_aa(tx - 1, ty - 1, tw + 2, th + 2, 4, on ? ACC : SI_LINE);
            si_text_c(tx, ty + th + 4, tw, 22, dlg == 1 ? pr_titulo_diseno(k) : pr_tema(k)->nombre, 12, on ? ACC : SI_TXT, on);
            zona(tx, ty, tw, th + 26, dlg == 1 ? Z_DIS_ELIGE : Z_TEMA_ELIGE, k);
        }
        demo_v = clave;
    } else if (dlg == 3) {
        int dw = 7 * 76 + 32, dh = 130, dx = wx + (ww - dw) / 2, dy = wy + TB_H + 20;
        tarjeta_dialogo(dx, dy, dw, dh, "Forma");
        static const char *const FN[PR_F_N] = { "Rect.", "Redondo", "Elipse", "L\xc3\xadnea", "Flecha", "Tri\xc3\xa1ngulo", "Estrella" };
        for (int k = 0; k < PR_F_N; k++) {
            int fx = dx + 16 + k * 76, fy = dy + 48;
            fb_fill_rrect_aa(fx, fy, 68, 68, 10, SI_CARD2);
            if (k == dsel) fb_stroke_rrect_aa(fx - 2, fy - 2, 72, 72, 11, 0x00FFFFFFu);
            if (k == PR_F_LINEA) fb_line_aa((fx + 14) * 16, (fy + 44) * 16, (fx + 54) * 16, (fy + 16) * 16, 64, 0xFF000000u | ACC);
            else { int tok = 0; (void)tok; uint32_t tmp[44 * 32]; for (int i = 0; i < 44 * 32; i++) tmp[i] = SI_CARD2;
                   pr_rellena_forma(tmp, 44, 32, k, 16, 16, 42 * 16, 30 * 16, 0xFF000000u | ACC); fb_blit(fx + 12, fy + 12, tmp, 44, 32, 44); }
            si_text_c(fx, fy + 48, 68, 18, FN[k], 10, SI_DIM, 0);
            zona(fx, fy, 68, 68, Z_FORMA_ELIGE, k);
        }
    } else if (dlg == 4 || dlg == 5) {
        int dw = 520, filas = narch < 1 ? 1 : narch > 12 ? 12 : narch, dh = 64 + filas * 34 + 10, dx = wx + (ww - dw) / 2, dy = wy + TB_H + 20;
        tarjeta_dialogo(dx, dy, dw, dh, dlg == 4 ? "Imagen" : "Abrir una presentaci\xc3\xb3n");
        if (!narch) si_text(dx + 18, dy + 52, 30, dlg == 4 ? "No hay im\xc3\xa1genes en Im\xc3\xa1genes, Descargas ni Documentos" : "No hay presentaciones (.pres) en Documentos", 12, SI_DIM, 0);
        for (int i = 0; i < narch && i < 12; i++) {
            int fy = dy + 50 + i * 34;
            fb_fill_rrect_aa(dx + 12, fy, dw - 24, 30, 8, i == dsel ? si_mix(SI_CARD2, ACC, 70) : SI_CARD2);
            si_icon(dlg == 4 ? SI_IMAGE : SI_FILE, dx + 30, fy + 15, 16, ACC);
            si_text_fit(dx + 46, fy, 30, arch[i].nombre, dw - 170, 12, SI_TXT, 0);
            si_text_fit(dx + dw - 120, fy, 30, arch[i].ruta, 100, 10, SI_FAINT, 0);
            zona(dx + 12, fy, dw - 24, 30, Z_ARCH_ELIGE, i);
        }
    } else if (dlg == 7) {                                              /* SOMA_635_PRES_PPTX: exportar */
        int dw = 520, dh = 200, dx = wx + (ww - dw) / 2, dy = wy + TB_H + 20;
        tarjeta_dialogo(dx, dy, dw, dh, "Exportar");
        static const char *const T[2] = { "PDF", "PowerPoint (.pptx)" }, *const D[2] = { "Para imprimir o enviar: una p\xc3\xa1gina por diapositiva", "Para seguir editando en PowerPoint, Keynote o Google Slides" };
        for (int k = 0; k < 2; k++) {
            int fy = dy + 52 + k * 70;
            fb_fill_rrect_aa(dx + 16, fy, dw - 32, 60, 10, k == dsel ? si_mix(SI_CARD2, ACC, 70) : SI_CARD2);
            si_icon(k ? SI_FILE_CODE : SI_FILE, dx + 44, fy + 30, 22, ACC);
            si_text(dx + 70, fy + 8, 22, T[k], 14, SI_TXT, 1); si_text(dx + 70, fy + 30, 20, D[k], 11, SI_DIM, 0);
            zona(dx + 16, fy, dw - 32, 60, k ? Z_EXP_PPTX : Z_EXP_PDF, k);
        }
    } else if (dlg == 8) {                                              /* SOMA_636_PRES_IA: una frase y ya */
        static const char *const EJ[3] = { "sobre la energ\xc3\xad" "a solar para alumnos de secundaria, 8 diapositivas",
                                           "a partir de Documentos/notas.md, estilo oc\xc3\xa9" "ano",
                                           "de este documento, en 4:3 y en PowerPoint" };
        const char *fa = 0, *rs = 0; int st = pres_ia_estado(&fa, &rs);
        int dw = 640, dh = st == 1 ? 170 : 254, dx = wx + (ww - dw) / 2, dy = wy + TB_H + 20;
        tarjeta_dialogo(dx, dy, dw, dh, "Crear una presentaci\xc3\xb3n con IA");
        if (st == 1) {                                                  /* en marcha: que se vea que avanza */
            uint32_t t = (uint32_t)(timer_get_uptime_ms() / 120u);
            for (int k = 0; k < 8; k++) { int on = (int)(t % 8u) == k; fb_fill_rrect_aa(dx + 24 + k * 14, dy + 66, 8, 8, 4, on ? ACC : si_mix(SI_LINE, ACC, 60)); }
            si_text(dx + 150, dy + 56, 28, fa && fa[0] ? fa : "Trabajando\xe2\x80\xa6", 14, SI_TXT, 0);
            si_text(dx + 24, dy + 100, 22, "Puedes seguir usando SOMA: la abro aqu\xc3\xad cuando est\xc3\xa9 lista.", 12, SI_DIM, 0);
        } else {
            si_text(dx + 18, dy + 44, 22, "Di qu\xc3\xa9 quieres: el tema, para qui\xc3\xa9n, cu\xc3\xa1ntas diapositivas, el estilo\xe2\x80\xa6", 12, SI_DIM, 0);
            tf_render(&tf_ia, dx + 18, dy + 72, dw - 150, 36, 1, "Una presentaci\xc3\xb3n sobre\xe2\x80\xa6", SI_TXT);
            boton(dx + dw - 122, dy + 74, 106, 32, SI_SPARK, "Crear", SIB_ACCENT, !b_ia[0], Z_IA_CREA, 0);
            si_text(dx + 18, dy + 120, 20, "IDEAS", 10, SI_FAINT, 1);
            for (int k = 0; k < 3; k++) { int fy = dy + 142 + k * 32; int on = dsel == k;
                if (on) fb_fill_rrect_aa(dx + 14, fy, dw - 28, 28, 8, si_mix(SI_WIN, ACC, 40));
                si_icon(SI_SPARK, dx + 26, fy + 6, 14, on ? ACC : SI_DIM); si_text(dx + 48, fy, 28, EJ[k], 12, on ? SI_TXT : SI_DIM, 0);
                zona(dx + 14, fy, dw - 28, 28, Z_IA_EJEMPLO, k); }
        }
    } else if (dlg == 9) {                                              /* SOMA_639_PRES_PRO: los datos de la tabla o del grafico */
        struct pr_elem *e = elem(); if (!e) { dlg = 0; return; }
        int nf = 1, nc = 1; pr_celdas(e->texto, &nf, &nc); if (nf < 1) nf = 1; if (nc < 1) nc = 1;
        int graf = e->tipo == PR_E_GRAFICO, cwid = nc <= 5 ? 150 : 118, chh = 32;
        int dw = nc * cwid + 48; if (dw < 620) { cwid = (620 - 48) / nc; dw = nc * cwid + 48; }
        int dh = 120 + nf * chh + 58, dx = wx + (ww - dw) / 2, dy = wy + TB_H + 12;
        if (uy(e->y + (e->h > 0 ? e->h : 0) / 2) < cy + ch / 2 && wy + wh - dh - 24 > dy) dy = wy + wh - dh - 24;   /* que no tape la tabla: abajo si ella esta arriba */
        tarjeta_dialogo(dx, dy, dw, dh, graf ? "Los datos del gr\xc3\xa1" "fico" : "Los datos de la tabla");
        si_text(dx + 18, dy + 42, 20, graf ? "Primera fila: el nombre de cada serie. Primera columna: las categor\xc3\xad" "as." : "Tab: la celda siguiente. Intro: abajo (en la \xc3\xbaltima, una fila nueva).", 11, SI_DIM, 0);
        int gx = dx + 24, gy = dy + 70;
        for (int f = 0; f < nf; f++) for (int c = 0; c < nc; c++) {
            int x0 = gx + c * cwid, y0 = gy + f * chh, cab = f == 0 && (graf || (e->forma & PR_TB_CABECERA)), cat = graf && c == 0 && f > 0;
            fb_fill_rect((uint32_t)x0, (uint32_t)y0, (uint32_t)cwid, (uint32_t)chh, cab || cat ? si_mix(SI_CARD2, ACC, 30) : SI_CARD2);
            fb_fill_rect((uint32_t)x0, (uint32_t)y0, (uint32_t)cwid, 1, SI_LINE); fb_fill_rect((uint32_t)x0, (uint32_t)y0, 1, (uint32_t)chh, SI_LINE);
            if (f == df && c == dc) { tf_render(&tf_celda, x0 + 2, y0 + 2, cwid - 4, chh - 4, 1, "", SI_TXT); fb_stroke_rrect_aa(x0, y0, cwid + 1, chh + 1, 3, ACC); }
            else { char t[160]; pr_celda(e->texto, f, c, t, sizeof t); si_text_fit(x0 + 8, y0 + 4, chh - 8, t, cwid - 16, 12, SI_TXT, cab); }
            zona(x0, y0, cwid, chh, Z_CELDA, f * PR_TAB_COL + c);
        }
        fb_fill_rect((uint32_t)gx, (uint32_t)(gy + nf * chh), (uint32_t)(nc * cwid), 1, SI_LINE); fb_fill_rect((uint32_t)(gx + nc * cwid), (uint32_t)gy, 1, (uint32_t)(nf * chh), SI_LINE);
        int by = gy + nf * chh + 16, bx = dx + 18;
        boton(bx, by, 96, 30, SI_PLUS, "Fila", SIB_NEUTRAL, nf >= PR_TAB_FIL, Z_DT_OP, PR_TC_FILA_MAS); bx += 100;
        boton(bx, by, 96, 30, SI_MINUS, "Fila", SIB_NEUTRAL, nf <= 1, Z_DT_OP, PR_TC_FILA_MENOS); bx += 108;
        boton(bx, by, 120, 30, SI_PLUS, "Columna", SIB_NEUTRAL, nc >= PR_TAB_COL, Z_DT_OP, PR_TC_COL_MAS); bx += 124;
        boton(bx, by, 120, 30, SI_MINUS, "Columna", SIB_NEUTRAL, nc <= 1, Z_DT_OP, PR_TC_COL_MENOS);
        boton(dx + dw - 112, by, 96, 30, SI_CHECK, "Listo", SIB_ACCENT, 0, Z_DATOS_OK, 0);
    } else if (dlg == 10) {                                             /* SOMA_639_PRES_PRO: el pie de pagina */
        int dw = 560, dh = 150, dx = wx + (ww - dw) / 2, dy = wy + TB_H + 20;
        tarjeta_dialogo(dx, dy, dw, dh, "Pie de p\xc3\xa1gina");
        si_text(dx + 18, dy + 42, 20, "En todas las diapositivas menos la portada (vac\xc3\xado: sin pie).", 11, SI_DIM, 0);
        tf_render(&tf_pie, dx + 18, dy + 74, dw - 140, 34, 1, "Empresa, evento, fecha\xe2\x80\xa6", SI_TXT);
        boton(dx + dw - 112, dy + 76, 96, 30, SI_CHECK, "Listo", SIB_ACCENT, 0, Z_PIE_OK, 0);
    } else if (dlg == 6) {
        int dw = 460, dh = 120, dx = wx + (ww - dw) / 2, dy = wy + TB_H + 20;
        tarjeta_dialogo(dx, dy, dw, dh, "Nombre de la presentaci\xc3\xb3n");
        tf_render(&tf_nombre, dx + 18, dy + 48, dw - 140, 34, 1, "Nombre", SI_TXT);
        boton(dx + dw - 112, dy + 50, 96, 30, SI_CHECK, "Listo", SIB_ACCENT, 0, Z_RENOMBRA_OK, 0);
    }
}
void pres_gui_render(uint32_t wx, uint32_t wy, uint32_t ww, uint32_t wh, int focused)
{
    (void)focused; pres_gui_init();
    nz = 0;
    int x = (int)wx, y = (int)wy, w = (int)ww, h = (int)wh;
    fb_fill_rect(wx, wy, ww, wh, SI_WIN);
    if (!P()) { si_text_c(x, y + h / 2 - 12, w, 24, "Sin memoria para Presentaciones", 15, SI_DIM, 1); return; }
    if (sel >= (int)P()->n) sel = (int)P()->n - 1;
    if (sel < 0) sel = 0;
    dibuja_barra(x, y, w);
    int cuerpo = h - TB_H;
    dibuja_rail(x, y + TB_H, RAIL_W, cuerpo);
    int iw = w - RAIL_W - INS_W > 420 ? INS_W : 0;
    dibuja_lienzo(x + RAIL_W, y + TB_H, w - RAIL_W - iw, cuerpo);
    if (iw) dibuja_inspector(x + w - iw, y + TB_H, iw, cuerpo);
    dibuja_dialogo(x, y, w, h);
    if (msg[0] && timer_get_uptime_ms() - msg_t < 5000u) {
        int tw = si_text_w(msg, 13, 0) + 32, mx = x + (w - tw) / 2, my = y + h - 52;
        fb_fill_rrect_aa(mx, my, tw, 32, 16, 0xE0101826u); fb_stroke_rrect_aa(mx, my, tw, 32, 16, si_mix(SI_LINE, ACC, 100));
        si_text(mx + 16, my, 32, msg, 13, SI_TXT, 0);
    }
}

/* ---- acciones */
static void abre_lista(int imagenes) { dsel = 0; if (!arch) arch = (struct pres_arch *)kmalloc(sizeof *arch * 48u); narch = arch ? pres_archivos(imagenes, arch, 48) : 0; dlg = imagenes ? 4 : 5; }
static int img_para = -1;                                            /* elemento al que se le cambia la imagen (-1: uno nuevo) */
static void elige_archivo(int i)
{
    struct pr_pres *p = P(); if (i < 0 || i >= narch) return;
    if (dlg == 5) { char e[160]; uint32_t L = 0; while (arch[i].ruta[L]) L++; int pptx = L > 5 && (arch[i].ruta[L - 1] | 32) == 'x' && arch[i].ruta[L - 5] == '.'; int av = 0;
        if ((pptx ? pres_importa_pptx(arch[i].ruta, &av, e, sizeof e) : pres_abre(arch[i].ruta, e, sizeof e)) == 0) {   /* SOMA_635: tambien PowerPoint */ sel = 0; el = -1; edita = 0; sucias(); hist_guarda(0); dice("Abierta: ", arch[i].nombre); } else dice(e, 0); dlg = 0; return; }
    int k = img_para;
    if (k == -2) { uint32_t q = 0; p->logo[0] = 0; soma_str_put(p->logo, sizeof p->logo, &q, arch[i].ruta); dlg = 0; cambiado_todo(); dice("Logo en todas las diapositivas (menos la portada)", 0); return; }   /* SOMA_639 */
    if (k < 0 || k >= p->d[sel].nelem) { int h = pr_hueco(&p->d[sel], PR_P_IMAGEN); k = h >= 0 && !p->d[sel].e[h].ruta[0] ? h : pr_elem_anade(p, sel, PR_E_IMAGEN); }
    if (k < 0) { dice("Caben 20 elementos por diapositiva", 0); dlg = 0; return; }
    uint32_t q = 0; p->d[sel].e[k].ruta[0] = 0; soma_str_put(p->d[sel].e[k].ruta, PR_RUTA, &q, arch[i].ruta);
    el = k; edita = 0; dlg = 0; cambiado(0);
}
static void nueva_diapo(int dis) { struct pr_pres *p = P(); int i = pr_diapo_anade(p, sel, dis); if (i < 0) { dice("Caben 100 diapositivas", 0); return; } sel = i; el = -1; edita = 0; dlg = 0; for (int k = i; k < (int)p->n; k++) mini_sucia[k] = 1; cambiado(0); }
static void guardar(void)
{
    char u[PR_RUTA]; const char *r = pres_ruta();
    if (pres_guarda(r[0] ? r : 0, u, sizeof u) == 0) dice("Guardada en ", u); else dice("No se pudo guardar", 0);
    ult_cambio = 0;
}
/* SOMA_639_PRES_PRO: editar los datos celda a celda (lo escrito se ve en la diapositiva al momento) */
static void datos_carga(void) { struct pr_elem *e = elem(); char t[160]; t[0] = 0; if (e) pr_celda(e->texto, df, dc, t, sizeof t); tf_set(&tf_celda, t); }
static void datos_fija(void)
{
    struct pr_elem *e = elem(); if (!e) return;
    char t[160]; pr_celda(e->texto, df, dc, t, sizeof t);
    if (soma_sbuf_eq(t, b_celda)) return;
    if (pr_pon_celda(e->texto, PR_TEXTO, df, dc, b_celda) != 0) { dice("No cabe m\xc3\xa1s texto en esta tabla", 0); datos_carga(); return; }
    cambiado(1);
}
static void datos_va(int f, int c)
{
    struct pr_elem *e = elem(); if (!e) return;
    datos_fija(); int nf = 1, nc = 1; pr_celdas(e->texto, &nf, &nc); if (nf < 1) nf = 1; if (nc < 1) nc = 1;
    df = f < 0 ? 0 : f >= nf ? nf - 1 : f; dc = c < 0 ? 0 : c >= nc ? nc - 1 : c; datos_carga();
}
static void datos_abre(void) { struct pr_elem *e = elem(); if (!e || (e->tipo != PR_E_TABLA && e->tipo != PR_E_GRAFICO)) return; edita = 0; notas_foco = 0; dlg = 9; df = e->tipo == PR_E_GRAFICO ? 1 : 0; dc = e->tipo == PR_E_GRAFICO ? 1 : 0; datos_va(df, dc); tf_select_all(&tf_celda); }
static void accion(const struct zona *z)
{
    struct pr_pres *p = P(); struct pr_elem *e = elem(); int a = z->arg;
    switch (z->acc) {
    case Z_NOMBRE: tf_set(&tf_nombre, p->nombre); tf_select_all(&tf_nombre); dlg = 6; break;
    case Z_RENOMBRA_OK: if (b_nombre[0]) { uint32_t q = 0; p->nombre[0] = 0; soma_str_put(p->nombre, sizeof p->nombre, &q, b_nombre); cambiado(0); } dlg = 0; break;
    case Z_DIAPO_NUEVA: dlg = 1; dsel = p->d[sel].diseno == PR_D_PORTADA ? PR_D_TITULO_TEXTO : p->d[sel].diseno; edita = 0; break;
    case Z_DIS_ELIGE: nueva_diapo(a); break;
    case Z_TEMA: dlg = 2; dsel = p->tema; edita = 0; break;
    case Z_TEMA_ELIGE: pr_pon_tema(p, a); dlg = 0; cambiado_todo(); dice("Tema: ", pr_tema(a)->nombre); break;
    case Z_FMT: if (p->ancho43 != a) { pr_pon_formato(p, a); cambiado_todo(); } break;
    case Z_TEXTO: { int k = pr_elem_anade(p, sel, PR_E_TEXTO); if (k < 0) { dice("Caben 20 elementos por diapositiva", 0); break; } el = k; cambiado(0); empieza_edicion(1); break; }
    case Z_FORMA: dlg = 3; dsel = 0; edita = 0; break;
    case Z_FORMA_ELIGE: { int k = pr_elem_anade(p, sel, PR_E_FORMA); dlg = 0; if (k < 0) { dice("Caben 20 elementos por diapositiva", 0); break; } p->d[sel].e[k].forma = (uint8_t)a;
        if (a == PR_F_LINEA) { p->d[sel].e[k].h = 0; p->d[sel].e[k].grosor = 6; } el = k; edita = 0; cambiado(0); break; }
    case Z_IMAGEN: img_para = -1; abre_lista(1); edita = 0; break;
    case Z_CAMBIA_IMG: img_para = el; abre_lista(1); break;
    case Z_ARCH_ELIGE: elige_archivo(a); break;
    case Z_CERRAR_DLG: if (dlg == 9) datos_fija(); dlg = 0; break;
    /* SOMA_639_PRES_PRO */
    case Z_TABLA: case Z_GRAFICO: { int k = pr_elem_anade(p, sel, z->acc == Z_TABLA ? PR_E_TABLA : PR_E_GRAFICO); if (k < 0) { dice("Caben 20 elementos por diapositiva", 0); break; }
        el = k; edita = 0; cambiado(0); dice(z->acc == Z_TABLA ? "Tabla: doble clic o Intro para escribir en ella" : "Gr\xc3\xa1" "fico: doble clic o Intro para cambiar sus datos", 0); break; }
    case Z_DATOS: datos_abre(); break;
    case Z_DATOS_OK: datos_fija(); dlg = 0; break;
    case Z_CELDA: datos_va(a / PR_TAB_COL, a % PR_TAB_COL); break;
    case Z_DT_OP: if (e) { datos_fija(); int donde = a == PR_TC_FILA_MAS || a == PR_TC_FILA_MENOS ? df : dc;
        if (pr_tabla_cambia(e->texto, PR_TEXTO, a, donde) == 0) { cambiado(0); datos_va(a == PR_TC_FILA_MAS ? df + 1 : df, a == PR_TC_COL_MAS ? dc + 1 : dc); } else dice("No se puede: 16 filas y 8 columnas como mucho", 0); } break;
    case Z_TB_ESTILO: if (e) { e->forma ^= (uint8_t)a; cambiado(0); } break;
    case Z_G_TIPO: if (e) { e->forma = (uint8_t)a; cambiado(0); } break;
    case Z_G_VALORES: if (e) { e->flags ^= PR_NUMERADA; cambiado(0); } break;
    case Z_ALINEA_D: if (e) { pr_elem_alinea(p, sel, el, a); cambiado(0); } break;
    case Z_PIENUM: p->pie_num ^= 1; cambiado_todo(); break;
    case Z_PIE: tf_set(&tf_pie, p->pie); tf_select_all(&tf_pie); dlg = 10; edita = 0; break;
    case Z_PIE_OK: { uint32_t q = 0; p->pie[0] = 0; soma_str_put(p->pie, sizeof p->pie, &q, b_pie); dlg = 0; cambiado_todo(); break; }
    case Z_LOGO: img_para = -2; abre_lista(1); edita = 0; break;
    case Z_LOGO_QUITA: p->logo[0] = 0; cambiado_todo(); break;
    case Z_IA: dlg = 8; dsel = -1; edita = 0; notas_foco = 0; if (pres_ia_estado(0, 0) != 1) tf_select_all(&tf_ia); break;   /* SOMA_636_PRES_IA */
    case Z_IA_EJEMPLO: { static const char *const EJ[3] = { "sobre la energ\xc3\xad" "a solar para alumnos de secundaria, 8 diapositivas", "a partir de Documentos/notas.md, estilo oc\xc3\xa9" "ano", "de este documento, en 4:3 y en PowerPoint" };
        if (a >= 0 && a < 3) { tf_set(&tf_ia, EJ[a]); dsel = a; } break; }
    case Z_IA_CREA: {
        if (!b_ia[0] || pres_ia_estado(0, 0) == 1) break;
        char f[460]; uint32_t q = 0; f[0] = 0;
        if (!pres_ia_quiere(b_ia)) soma_str_put(f, sizeof f, &q, "haz una presentacion ");
        soma_str_put(f, sizeof f, &q, b_ia);
        if (pres_ia_lanza(f) == 0) { edita = 0; } else dice("Ya estoy preparando otra", 0);
        break; }
    case Z_DESHAZ: if (h_n && h_pos) { h_pos--; hist_aplica(); dice("Deshecho", 0); } break;
    case Z_REHAZ: if (h_pos + 1 < h_n) { h_pos++; hist_aplica(); dice("Rehecho", 0); } break;
    case Z_ABRIR: abre_lista(0); edita = 0; break;
    case Z_GUARDAR: guardar(); break;
    case Z_EXPORTA: dlg = 7; dsel = 0; edita = 0; break;
    case Z_EXP_PPTX: { char u[PR_RUTA], er[96]; dlg = 0; if (pres_exporta_pptx(0, u, sizeof u, er, sizeof er) == 0) dice("PowerPoint en ", u); else dice(er, 0); break; }
    case Z_EXP_PDF: dlg = 0; __attribute__((fallthrough));   /* y exporta a PDF */
    case Z_PDF: { char u[PR_RUTA], er[96]; dice("Exportando a PDF\xe2\x80\xa6", 0); if (pres_pdf(0, u, sizeof u, er, sizeof er) == 0) dice("PDF en ", u); else dice(er, 0); break; }
    case Z_PRESENTAR: edita = 0; dlg = 0; pres_presentar(keyboard_shift_held() ? 0 : sel); break;   /* SOMA_634: desde la actual (Mayus: desde el principio) */
    case Z_MINI: sel = a; el = -1; edita = 0; notas_foco = 0; break;
    case Z_NOTAS: notas_foco = 1; edita = 0; break;
    /* elemento */
    case Z_TAM: if (e) { int t = e->tam + a * (e->tam >= 60 ? 8 : e->tam >= 24 ? 4 : 2); e->tam = (uint16_t)(t < 8 ? 8 : t > 300 ? 300 : t); cambiado(0); } break;
    case Z_NEG: if (e) { e->flags ^= PR_NEGRITA; cambiado(0); } break;
    case Z_CUR: if (e) { e->flags ^= PR_CURSIVA; cambiado(0); } break;
    case Z_FAM: if (e) { e->familia = (uint8_t)a; cambiado(0); } break;
    case Z_ALIN: if (e) { e->alin = (uint8_t)a; cambiado(0); } break;
    case Z_VALIN: if (e) { e->valin = (uint8_t)a; cambiado(0); } break;
    case Z_VIN: if (e) { e->flags &= (uint8_t)~(PR_VINETAS | PR_NUMERADA); if (a == 1) e->flags |= PR_VINETAS; if (a == 2) e->flags |= PR_NUMERADA; cambiado(0); } break;
    case Z_COLOR: if (e) { e->color = (uint32_t)a; cambiado(0); } break;
    case Z_RELLENO: if (e) { e->relleno = (uint32_t)a; cambiado(0); } break;
    case Z_BORDE: if (e) { e->borde = (uint32_t)a; cambiado(0); } break;
    case Z_GROSOR: if (e) { int g = e->grosor + a * 2; e->grosor = (uint8_t)(g < 1 ? 1 : g > 40 ? 40 : g); cambiado(0); } break;
    case Z_FORMA_TIPO: if (e) { e->forma = (uint8_t)a; cambiado(0); } break;
    case Z_OPAC: if (e) { int o = e->opacidad + a; e->opacidad = (uint8_t)(o < 10 ? 10 : o > 100 ? 100 : o); cambiado(0); } break;
    case Z_SOMBRA: if (e) { e->flags ^= PR_SOMBRA; cambiado(0); } break;
    case Z_RECORTE: if (e) { e->recorte = (uint8_t)a; cambiado(0); } break;
    case Z_ANIM: if (e) { e->anim = (uint8_t)a; if (a && !e->anim_orden) { int m = pr_pasos(&p->d[sel]); e->anim_orden = (uint8_t)(m + 1 > 99 ? 99 : m + 1); } if (!a) e->anim_orden = 0; cambiado(0); } break;
    case Z_ANIM_ORD: if (e) { int o = e->anim_orden + a; e->anim_orden = (uint8_t)(o < 1 ? 1 : o > 99 ? 99 : o); cambiado(0); } break;
    case Z_FRENTE: if (e) { el = pr_elem_orden(p, sel, el, 1); cambiado(0); } break;
    case Z_FONDO_EL: if (e) { el = pr_elem_orden(p, sel, el, 0); cambiado(0); } break;
    case Z_QUITA_EL: if (e) { pr_elem_quita(p, sel, el); el = -1; edita = 0; cambiado(0); } break;
    /* diapositiva */
    case Z_DISENO: pr_diapo_diseno(p, sel, a); el = -1; cambiado(0); break;
    case Z_TRANS: p->d[sel].trans = (uint8_t)a; cambiado(0); break;
    case Z_TRANS_MS: { int m = p->d[sel].trans_ms + a; p->d[sel].trans_ms = (uint16_t)(m < 100 ? 100 : m > 3000 ? 3000 : m); cambiado(0); break; }
    case Z_FONDO: p->d[sel].fondo = (uint32_t)a; cambiado(0); break;
    case Z_OCULTA: p->d[sel].oculta ^= 1; cambiado(0); break;
    case Z_DUPLICA: { int i = pr_diapo_duplica(p, sel); if (i >= 0) { sel = i; for (int k = i; k < (int)p->n; k++) mini_sucia[k] = 1; cambiado(0); } break; }
    case Z_QUITA_DIAPO: if (pr_diapo_quita(p, sel) == 0) { if (sel >= (int)p->n) sel = (int)p->n - 1; el = -1; sucias(); cambiado(0); } break;
    default: break;
    }
    ver++;
}
/* el elemento bajo el raton (el de mas arriba) o -1; las asas del elegido primero (devuelve 100 + asa) */
static int elem_en(int mx, int my)
{
    struct pr_pres *p = P(); struct pr_diapo *dp = &p->d[sel];
    struct pr_elem *e = elem();
    if (e && !edita) { int hx[8], hy[8]; asas(e, hx, hy); for (int k = 0; k < 8; k++) if (mx >= hx[k] - 7 && mx <= hx[k] + 7 && my >= hy[k] - 7 && my <= hy[k] + 7) return 100 + k; }
    for (int k = dp->nelem - 1; k >= 0; k--) {
        const struct pr_elem *x = &dp->e[k]; int x0 = ux(x->x), y0 = uy(x->y), x1 = ux(x->x + x->w), y1 = uy(x->y + (x->h ? x->h : 1));
        if (x->tipo == PR_E_FORMA && x->forma == PR_F_LINEA) { if (x0 > x1) { int t = x0; x0 = x1; x1 = t; } if (y0 > y1) { int t = y0; y0 = y1; y1 = t; } y0 -= 6; y1 += 6; }
        if (mx >= x0 && mx < x1 && my >= y0 && my < y1) return k;
    }
    return -1;
}
int pres_gui_click(int32_t mx, int32_t my, uint32_t x, uint32_t y, uint32_t w, uint32_t h)
{
    (void)x; (void)y; (void)w; (void)h; pres_gui_init();
    struct pr_pres *p = P(); if (!p) return 1;
    if (dlg == 8 && pres_ia_estado(0, 0) != 1 && tf_hit(&tf_ia, mx, my)) { tf_press(&tf_ia, mx, my, keyboard_shift_held()); ver++; return 1; }   /* SOMA_636 */
    if (dlg == 9 && tf_hit(&tf_celda, mx, my)) { tf_press(&tf_celda, mx, my, keyboard_shift_held()); ver++; return 1; }   /* SOMA_639 */
    if (dlg == 10 && tf_hit(&tf_pie, mx, my)) { tf_press(&tf_pie, mx, my, keyboard_shift_held()); ver++; return 1; }
    if (dlg == 6 && tf_hit(&tf_nombre, mx, my)) { tf_press(&tf_nombre, mx, my, keyboard_shift_held()); ver++; return 1; }
    if (notas_foco && tf_hit(&tf_notas, mx, my)) { tf_press(&tf_notas, mx, my, keyboard_shift_held()); ver++; return 1; }
    const struct zona *z = zona_en(mx, my);
    if (dlg) {                                                         /* con un dialogo abierto: lo de fuera lo cierra */
        if (z && z->acc != Z_NADA) accion(z); else { if (dlg == 9) datos_fija(); dlg = 0; }
        ver++; return 1;
    }
    if (z && z->acc == Z_MINI) { ar = AR_RAIL; ar_rail_de = z->arg; ar_rail_a = z->arg; ar_activo = 0; ar_x0 = mx; ar_y0 = my; accion(z); return 1; }
    if (z && z->acc != Z_NOTAS && z->acc != Z_NADA) { if (notas_foco) notas_foco = 0; accion(z); return 1; }
    if (z && z->acc == Z_NOTAS) { notas_foco = 1; edita = 0; tf_press(&tf_notas, mx, my, 0); ver++; return 1; }
    if (notas_foco) notas_foco = 0;
    if (mx >= cx && my >= cy && mx < cx + cw && my < cy + ch) {      /* en la diapositiva */
        int k = elem_en(mx, my); uint64_t ahora = timer_get_uptime_ms();
        if (edita && k == el) {                                          /* dentro del texto que se edita: el cursor ahi */
            struct pr_maq m; pr_maquetar_elem(p, elem(), cw, pres_lienzo(), &m);
            cur = pr_cursor_en(&m, pres_lienzo(), mx - cx, my - cy); if (!keyboard_shift_held()) anc = cur;
            ar = AR_TEXTO; parpadeo_t = ahora; ver++; return 1;
        }
        if (k >= 100) { ar = AR_ASA; ar_asa = k - 100; }
        else if (k >= 0) {
            int doble = k == ult_clic_el && ahora - ult_clic < 450u;
            el = k; edita = 0; ult_clic = ahora; ult_clic_el = k;
            if (doble && con_texto(elem())) {
                empieza_edicion(1);
                struct pr_maq m; pr_maquetar_elem(p, elem(), cw, pres_lienzo(), &m); cur = anc = pr_cursor_en(&m, pres_lienzo(), mx - cx, my - cy);
                ver++; return 1;
            }
            if (doble && elem() && elem()->tipo == PR_E_IMAGEN) { img_para = el; abre_lista(1); ver++; return 1; }
            if (doble && elem() && (elem()->tipo == PR_E_TABLA || elem()->tipo == PR_E_GRAFICO)) { datos_abre(); ver++; return 1; }   /* SOMA_639 */
            ar = AR_MUEVE;
        } else { el = -1; edita = 0; ar = AR_NADA; }
        struct pr_elem *e = elem();
        if (e) { ar_ex = e->x; ar_ey = e->y; ar_ew = e->w; ar_eh = e->h; }
        ar_x0 = mx; ar_y0 = my; ar_activo = 0;
        ver++; return 1;
    }
    if (edita) edita = 0;
    ver++; return 1;
}
/* pegar a las guias: el borde o centro mas cercano de la diapositiva o de los demas elementos (en unidades) */
static int pega(int v, int tam, int eje, int *guia)
{
    struct pr_pres *p = P(); struct pr_diapo *dp = &p->d[sel];
    int lim = du(7), mejor = v, dmin = lim + 1; *guia = -1;
    int cands[3 + 3 * PR_ELEM], nc = 0; int L = eje ? PR_ALTO : CWU();
    cands[nc++] = 0; cands[nc++] = L / 2; cands[nc++] = L;
    for (int k = 0; k < dp->nelem; k++) { if (k == el) continue; const struct pr_elem *e = &dp->e[k]; int a = eje ? e->y : e->x, b = eje ? e->h : e->w; cands[nc++] = a; cands[nc++] = a + b / 2; cands[nc++] = a + b; }
    for (int c = 0; c < nc; c++) for (int s = 0; s < 3; s++) {
        int punto = v + (s == 0 ? 0 : s == 1 ? tam / 2 : tam), d = (int)abs64(punto - cands[c]);
        if (d < dmin) { dmin = d; mejor = v + cands[c] - punto; *guia = cands[c]; }
    }
    return mejor;
}
int pres_gui_mouse(int32_t mx, int32_t my, uint32_t x, uint32_t y, uint32_t w, uint32_t h, int wheel, int held, int rclick)
{
    (void)x; (void)y; (void)w; (void)h; (void)rclick; pres_gui_init();
    struct pr_pres *p = P(); if (!p) return 0;
    int r = 0;
    if (wheel && !dlg) {
        if (mx < (int)x + RAIL_W) { rail_scroll -= rueda_px(wheel, 90); /* SOMA_928_RUEDA_UNICA */ r = 1; }
        else if (rueda_pasos(wheel) && mx >= cx && mx < cx + cw) { int n = sel - (wheel > 0 ? 1 : -1); /* SOMA_928_RUEDA_UNICA: rueda abajo, la siguiente */ if (n >= 0 && n < (int)p->n) { sel = n; el = -1; edita = 0; r = 1; } }
    }
    if (dlg == 8 && tf_ia.dragging) { if (tf_drag(&tf_ia, mx, my, held)) { ver++; r = 1; } }
    if (dlg == 9 && tf_celda.dragging) { if (tf_drag(&tf_celda, mx, my, held)) { ver++; r = 1; } }   /* SOMA_639 */
    if (dlg == 10 && tf_pie.dragging) { if (tf_drag(&tf_pie, mx, my, held)) { ver++; r = 1; } }
    if (dlg == 6 && tf_nombre.dragging) { if (tf_drag(&tf_nombre, mx, my, held)) { ver++; r = 1; } }
    if (notas_foco && tf_notas.dragging) { if (tf_drag(&tf_notas, mx, my, held)) { ver++; r = 1; } }
    if (!held) {
        if (ar == AR_RAIL && ar_activo && ar_rail_a != ar_rail_de) {        /* soltar en otro sitio de la lista */
            int a = ar_rail_a > ar_rail_de ? ar_rail_a - 1 : ar_rail_a;
            if (pr_diapo_mueve(p, ar_rail_de, a) == 0) { sel = a; sucias(); cambiado(0); }
        } else if ((ar == AR_MUEVE || ar == AR_ASA) && ar_activo) cambiado(0);
        if (ar) r = 1;
        ar = AR_NADA; ar_activo = 0; guia_x = guia_y = -1;
        return r;
    }
    int dx = mx - ar_x0, dy = my - ar_y0;
    if (!ar_activo && (dx > 3 || dx < -3 || dy > 3 || dy < -3)) ar_activo = 1;
    if (!ar_activo) return r;
    struct pr_elem *e = elem();
    if (ar == AR_TEXTO && e && edita) { struct pr_maq m; pr_maquetar_elem(p, e, cw, pres_lienzo(), &m); cur = pr_cursor_en(&m, pres_lienzo(), mx - cx, my - cy); ver++; return 1; }
    if (ar == AR_RAIL) {
        int mh = MIN_W * PR_ALTO / pr_ancho(p), paso = mh + 22;
        int a = (my - ((int)y + TB_H + 12) + rail_scroll + paso / 2) / paso; if (a < 0) a = 0; if (a > (int)p->n) a = (int)p->n;
        if (a != ar_rail_a) { ar_rail_a = a; r = 1; }
        return 1;
    }
    if (!e) return r;
    int ux_ = du(dx), uy_ = du(dy), gx, gy;
    if (ar == AR_MUEVE) {
        int nx = ar_ex + ux_, ny = ar_ey + uy_;
        if (!keyboard_shift_held()) { nx = pega(nx, e->w, 0, &gx); ny = pega(ny, e->h, 1, &gy); guia_x = gx; guia_y = gy; } else guia_x = guia_y = -1;
        e->x = (int16_t)nx; e->y = (int16_t)ny;
    } else if (ar == AR_ASA) {
        int x0 = ar_ex, y0 = ar_ey, x1 = ar_ex + ar_ew, y1 = ar_ey + ar_eh, k = ar_asa;
        if (k == 0 || k == 6 || k == 7) x0 += ux_;
        if (k == 2 || k == 3 || k == 4) x1 += ux_;
        if (k == 0 || k == 1 || k == 2) y0 += uy_;
        if (k == 4 || k == 5 || k == 6) y1 += uy_;
        int linea = e->tipo == PR_E_FORMA && e->forma == PR_F_LINEA;
        if (keyboard_shift_held() && (k == 0 || k == 2 || k == 4 || k == 6) && ar_ew > 0 && ar_eh > 0) {   /* Mayus: guarda la proporcion */
            int nw = x1 - x0, nh = (int)((int64_t)nw * ar_eh / ar_ew); if (k == 0 || k == 2) y0 = y1 - nh; else y1 = y0 + nh;
        }
        if (!linea) { if (x1 - x0 < 20) { if (k == 0 || k == 6 || k == 7) x0 = x1 - 20; else x1 = x0 + 20; } if (y1 - y0 < 20) { if (k <= 2) y0 = y1 - 20; else y1 = y0 + 20; } }
        e->x = (int16_t)x0; e->y = (int16_t)y0; e->w = (int16_t)(x1 - x0 < 1 ? 1 : x1 - x0); e->h = (int16_t)(y1 - y0 < 0 ? 0 : y1 - y0);
    }
    pres_tocada(); mini_sucia[sel] = 1; ver++;
    return 1;
}
int pres_gui_clip_op(int op)
{
    if (dlg == 6) { int r = tf_clip(&tf_nombre, op); ver++; return r; }
    if (dlg == 9) { int r = tf_clip(&tf_celda, op); if (op != CLIP_OP_COPY) datos_fija(); ver++; return r; }   /* SOMA_639 */
    if (dlg == 10) { int r = tf_clip(&tf_pie, op); ver++; return r; }
    if (dlg == 8) { int r = pres_ia_estado(0, 0) == 1 ? 1 : tf_clip(&tf_ia, op); ver++; return r; }   /* SOMA_636 */
    if (notas_foco) { int r = tf_clip(&tf_notas, op); ver++; return r; }
    struct pr_elem *e = elem(); if (!e) return 0;
    if (edita) {
        uint32_t a = cur < anc ? cur : anc, b = cur < anc ? anc : cur;
        if (op == CLIP_OP_COPY || op == CLIP_OP_CUT) { if (a == b) return 1; (void)clip_set_text(e->texto + a, b - a); if (op == CLIP_OP_CUT) { borra_sel(e); cambiado(0); } }
        else if (op == CLIP_OP_PASTE) { uint32_t n = 0; const char *t = clip_text(&n); if (t && n) inserta(t, n); }
        ver++; return 1;
    }
    if (op == CLIP_OP_COPY || op == CLIP_OP_CUT) {                     /* el elemento entero (y su texto al portapapeles) */
        copiado = *e; hay_copiado = 1; if (e->texto[0]) (void)clip_set_text(e->texto, 0);
        if (op == CLIP_OP_CUT) { pr_elem_quita(P(), sel, el); el = -1; cambiado(0); }
        dice(op == CLIP_OP_CUT ? "Cortado" : "Copiado", 0); return 1;
    }
    if (op == CLIP_OP_PASTE && hay_copiado) {
        struct pr_pres *p = P(); struct pr_diapo *dp = &p->d[sel]; if (dp->nelem >= PR_ELEM) return 1;
        dp->e[dp->nelem] = copiado; dp->e[dp->nelem].papel = PR_P_LIBRE; dp->e[dp->nelem].x = (int16_t)(copiado.x + 30); dp->e[dp->nelem].y = (int16_t)(copiado.y + 30);
        el = dp->nelem++; cambiado(0); return 1;
    }
    return 0;
}
int pres_gui_key(char ch)
{
    pres_gui_init();
    struct pr_pres *p = P(); if (!p) return ch == 27 ? 0 : 1;
    int c = (uint8_t)ch, ctrl = keyboard_ctrl_held(), shift = keyboard_shift_held();
    ver++;
    if (dlg == 6) { int r = tf_key(&tf_nombre, ch, ctrl, shift); if (r == TF_ENTER) { struct zona z = { 0, 0, 0, 0, Z_RENOMBRA_OK, 0 }; accion(&z); } else if (r == TF_ESC || c == 27) dlg = 0; return 1; }
    if (dlg == 9) {                                                    /* SOMA_639_PRES_PRO: la rejilla de datos */
        struct pr_elem *e = elem(); if (!e) { dlg = 0; return 1; }
        int nf = 1, nc = 1; pr_celdas(e->texto, &nf, &nc);
        if (c == 27) { datos_fija(); dlg = 0; return 1; }
        if (c == 16) { datos_va(df - 1, dc); return 1; }
        if (c == 14) { datos_va(df + 1, dc); return 1; }
        int r = tf_key(&tf_celda, ch, ctrl, shift);
        if (r == TF_TAB || c == 9) {                                      /* Tab: la siguiente (Mayus: la anterior), saltando de fila */
            if (shift) { if (dc > 0) datos_va(df, dc - 1); else if (df > 0) datos_va(df - 1, nc - 1); }
            else { if (dc + 1 < nc) datos_va(df, dc + 1); else if (df + 1 < nf) datos_va(df + 1, 0); }
            tf_select_all(&tf_celda); return 1;
        }
        if (r == TF_ENTER) {                                              /* Intro: abajo; en la ultima fila, una nueva */
            datos_fija();
            if (df + 1 >= nf && pr_tabla_cambia(e->texto, PR_TEXTO, PR_TC_FILA_MAS, df) == 0) cambiado(0);
            datos_va(df + 1, dc); return 1;
        }
        if (r == TF_ESC) { datos_fija(); dlg = 0; return 1; }
        datos_fija(); return 1;
    }
    if (dlg == 10) { int r = tf_key(&tf_pie, ch, ctrl, shift); if (r == TF_ENTER) { struct zona z = { 0, 0, 0, 0, Z_PIE_OK, 0 }; accion(&z); } else if (r == TF_ESC || c == 27) dlg = 0; return 1; }
    if (dlg == 8) {                                                    /* SOMA_636_PRES_IA: escribir; flechas: las ideas */
        if (c == 27) { dlg = 0; return 1; }
        if (pres_ia_estado(0, 0) == 1) return 1;
        if (c == 14 || c == 16) { dsel = c == 14 ? (dsel < 2 ? dsel + 1 : 2) : (dsel > 0 ? dsel - 1 : 0); struct zona z = { 0, 0, 0, 0, Z_IA_EJEMPLO, dsel }; accion(&z); return 1; }
        int r = tf_key(&tf_ia, ch, ctrl, shift); if (r == TF_ENTER) { struct zona z = { 0, 0, 0, 0, Z_IA_CREA, 0 }; accion(&z); } else if (r == TF_ESC) dlg = 0;
        return 1;
    }
    if (dlg) {                                                         /* los dialogos tambien con el teclado: flechas e Intro */
        int n = dlg == 1 ? PR_D_N : dlg == 2 ? PR_TEMAS : dlg == 3 ? PR_F_N : dlg == 7 ? 2 : narch < 12 ? narch : 12, cols = dlg <= 2 ? 4 : dlg == 3 ? PR_F_N : 1;
        if (c == 27) { dlg = 0; return 1; }
        if (c == 6) dsel = dsel + 1 < n ? dsel + 1 : dsel;
        else if (c == 2) dsel = dsel > 0 ? dsel - 1 : 0;
        else if (c == 14) dsel = dsel + cols < n ? dsel + cols : dsel;
        else if (c == 16) dsel = dsel - cols >= 0 ? dsel - cols : dsel;
        else if (c == 13 && n > 0) { static const uint8_t A[8] = { 0, Z_DIS_ELIGE, Z_TEMA_ELIGE, Z_FORMA_ELIGE, Z_ARCH_ELIGE, Z_ARCH_ELIGE, 0, Z_EXP_PDF }; struct zona z = { 0, 0, 0, 0, (uint8_t)(dlg == 7 && dsel ? Z_EXP_PPTX : A[dlg]), dsel }; if (z.acc) accion(&z); }
        return 1;
    }
    if (notas_foco) {
        if (c == 27) { notas_foco = 0; return 1; }
        (void)tf_key(&tf_notas, ch, ctrl, shift);
        uint32_t q = 0; char *dst = p->d[sel].notas; if (!soma_sbuf_eq(dst, b_notas)) { dst[0] = 0; soma_str_put(dst, PR_NOTAS, &q, b_notas); cambiado(1); }
        return 1;
    }
    if (ctrl) {
        if (c == 'z' || c == 'Z' || c == 26) { struct zona z = { 0, 0, 0, 0, (uint8_t)(shift ? Z_REHAZ : Z_DESHAZ), 0 }; accion(&z); return 1; }
        if (c == 'y' || c == 'Y' || c == 25) { struct zona z = { 0, 0, 0, 0, Z_REHAZ, 0 }; accion(&z); return 1; }
        if (c == 's' || c == 'S' || c == 19) { guardar(); return 1; }
        if (c == 13 || c == 10) { edita = 0; pres_presentar(shift ? 0 : sel); return 1; }   /* SOMA_634: Ctrl+Intro presenta */
        if (c == 'b' || c == 'B' || c == 2) { struct zona z = { 0, 0, 0, 0, Z_NEG, 0 }; accion(&z); return 1; }
        if (c == 'i' || c == 'I' || c == 9) { struct zona z = { 0, 0, 0, 0, Z_CUR, 0 }; accion(&z); return 1; }
        if (c == 'd' || c == 'D' || c == 4) {                          /* duplicar el elemento (o la diapositiva) */
            struct pr_elem *e = elem();
            if (e && p->d[sel].nelem < PR_ELEM) { struct pr_diapo *dp = &p->d[sel]; dp->e[dp->nelem] = *e; dp->e[dp->nelem].papel = PR_P_LIBRE; dp->e[dp->nelem].x = (int16_t)(e->x + 30); dp->e[dp->nelem].y = (int16_t)(e->y + 30); el = dp->nelem++; cambiado(0); }
            else if (!e) { struct zona z = { 0, 0, 0, 0, Z_DUPLICA, 0 }; accion(&z); }
            return 1;
        }
        if (edita) return tecla_texto(c, 1, shift);
        return 1;
    }
    if (edita) return tecla_texto(c, 0, shift);
    struct pr_elem *e = elem();
    if (c == 27) { if (e) { el = -1; return 1; } return 0; }
    if (e) {
        int paso = shift ? 40 : 4;
        switch (c) {
        case 2: e->x = (int16_t)(e->x - paso); cambiado(1); return 1;
        case 6: e->x = (int16_t)(e->x + paso); cambiado(1); return 1;
        case 16: e->y = (int16_t)(e->y - paso); cambiado(1); return 1;
        case 14: e->y = (int16_t)(e->y + paso); cambiado(1); return 1;
        case 4: case 127: case 8: { struct zona z = { 0, 0, 0, 0, Z_QUITA_EL, 0 }; accion(&z); return 1; }
        case 13: if (con_texto(e)) empieza_edicion(1); else if (e->tipo == PR_E_TABLA || e->tipo == PR_E_GRAFICO) datos_abre(); return 1;   /* SOMA_639 */
        case 9: { struct pr_diapo *dp = &p->d[sel]; if (dp->nelem) el = (el + (shift ? dp->nelem - 1 : 1)) % dp->nelem; return 1; }
        default:
            if (con_texto(e) && ((unsigned char)c >= 32)) { empieza_edicion(1); return tecla_texto(c, 0, 0); }
        }
        return 1;
    }
    switch (c) {                                                       /* sin elemento: las diapositivas */
    case 16: case 2: case 28: if (sel > 0) sel--; return 1;
    case 14: case 6: case 29: if (sel + 1 < (int)p->n) sel++; return 1;
    case 1: sel = 0; return 1;
    case 5: sel = (int)p->n - 1; return 1;
    case 13: { struct zona z = { 0, 0, 0, 0, Z_DIAPO_NUEVA, 0 }; accion(&z); return 1; }
    case 9: if (p->d[sel].nelem) el = 0; return 1;
    case 4: case 127: case 8: { struct zona z = { 0, 0, 0, 0, Z_QUITA_DIAPO, 0 }; accion(&z); return 1; }
    }
    return 1;
}
int pres_gui_tick(void)
{
    pres_gui_init();
    struct pr_pres *p = P(); if (!p) return 0;
    int r = 0;
    uint32_t v = pres_version();
    if (v != ver_p) { ver_p = v; if (!ar_activo) sucias(); r = 1; if (sel >= (int)p->n) sel = (int)p->n - 1; if (el >= p->d[sel].nelem) { el = -1; edita = 0; } }   /* cambios de fuera (la orden) */
    { const char *fa = 0, *rs = 0; int st = pres_ia_estado(&fa, &rs);   /* SOMA_636_PRES_IA: avanza o termino */
      if (st == 1 && dlg == 8) r = 1;
      if ((st == 2 || st == 3) && pres_ia_vez() != ia_visto) { ia_visto = pres_ia_vez(); r = 1;
          if (st == 2) { sel = 0; el = -1; edita = 0; if (dlg == 8) dlg = 0; b_ia[0] = 0; tf_set(&tf_ia, ""); sucias(); hist_guarda(0);
              char m[160]; uint32_t q = 0; m[0] = 0; soma_str_put_dec(m, sizeof m, &q, p->n); soma_str_put(m, sizeof m, &q, " diapositivas listas \xc2\xb7 Ctrl+Z la deshace"); dice("Hecha: ", m); }
          else dice(rs, 0); } }
    if (edita) { static uint32_t fase; uint32_t f = (uint32_t)((timer_get_uptime_ms() - parpadeo_t) / 530u); if (f != fase) { fase = f; r = 1; } }
    if (msg[0] && timer_get_uptime_ms() - msg_t > 5000u && timer_get_uptime_ms() - msg_t < 5300u) r = 1;
    /* autoguardado: 10 s despues del ultimo cambio, si ya tiene sitio (se guardo o se abrio) */
    if (ult_cambio && pres_ruta()[0] && timer_get_uptime_ms() - ult_cambio > 10000u && !ar && !edita) { char u[PR_RUTA]; if (pres_guarda(pres_ruta(), u, sizeof u) == 0) dice("Guardada autom\xc3\xa1ticamente", 0); ult_cambio = 0; r = 1; }
    (void)ult_cambio_v;
    return r;
}
