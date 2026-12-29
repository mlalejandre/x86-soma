/* SOMA_624_MONTAJE_APP: la ventana del editor de video (Montaje), al estilo de iMovie.
 *   arriba     barra: el proyecto, Nuevo, Abrir/Guardar y Exportar
 *   izquierda  biblioteca: Videos, Fotos y Proyectos (con miniaturas); doble clic o "Anadir" lo pone al final del montaje
 *   derecha    visor con la vista previa (un hilo compone el fotograma: lo mismo que saldra al exportar), reproducir,
 *              cortar, quitar, transicion de entrada del clip elegido y titulo
 *   abajo      linea de tiempo: cada clip con su miniatura y su duracion a escala; clic = cabezal y clip elegido; arrastrar
 *              un clip lo mueve, arrastrar sus bordes lo recorta; rueda = desplazar, Ctrl+rueda = zoom
 * Teclas: Espacio reproducir, S cortar en el cabezal, Supr quitar, flechas (Mayus: 1 s), Inicio/Fin, T titulo, Ctrl+S guardar,
 * Ctrl+E exportar, Esc. El proyecto es el de las ordenes "montaje" (montaje.c): lo que se hace en una se ve en la otra. */
#include <stdint.h>
#include <stddef.h>
#include "montaje_gui.h"
#include "rueda.h"   /* SOMA_1304_RUEDA */
#include "montaje.h"
#include "montaje_core.h"
#include "montaje_sonido.h"   /* SOMA_626_MONTAJE_SONIDO */
#include "montaje_ia.h"       /* SOMA_629_MONTAJE_IA */
#include "montaje_ia_core.h"
#include "fb.h"
#include "sysicon.h"
#include "gui.h"
#include "accesib.h"
#include "settings.h"
#include "mem.h"
#include "textfield.h"
#include "clipboard.h"
#include "../lang/soma_str.h"
#if defined(__x86_64__) && !defined(WEB_HOST_TEST)
#include "idt.h"
#define MG_SI 1
#endif

#ifdef MG_SI
#define ACC     0x00F472B6u           /* el color de Montaje (el del icono) */
#define TB_H    52
#define TL_H    252          /* SOMA_626: con la pista de musica */
#define FILA_H  64
#define BIB_MAX 160

enum { B_NUEVO = 1, B_ABRIR, B_GUARDAR, B_EXPORTAR, B_TAB0, B_TAB1, B_TAB2, B_ANADIR, B_PLAY, B_CORTAR, B_QUITAR,
       B_TR0, B_TR1, B_TR2, B_TR3, B_TITULO, B_ZMENOS, B_ZMAS,
       B_TIT_OK, B_TIT_QUITA, B_TIT_ABAJO, B_TIT_CENTRO,
       B_EX_480, B_EX_720, B_EX_1080, B_EX_24, B_EX_25, B_EX_30, B_EX_OK, B_EX_NO, B_EX_ABRIR, B_EX_CANCELA,
       /* SOMA_626_MONTAJE_SONIDO */
       B_TAB3, B_SONIDO, B_SN_MUDO, B_SN_FI0, B_SN_FI1, B_SN_FI2, B_SN_FI3, B_SN_FO0, B_SN_FO1, B_SN_FO2, B_SN_FO3, B_SN_BUCLE, B_SN_QUITA, B_SN_OK,
       /* SOMA_627_MONTAJE_FILTROS */
       B_AJUSTES, B_FI0, B_FI_ULT = B_FI0 + 8, B_VE0, B_VE_ULT = B_VE0 + 5, B_AJ_RESET, B_AJ_OK,
       /* SOMA_628_MONTAJE_PRO */
       B_DESHACER, B_REHACER, B_ASP0, B_ASP1, B_ASP2, B_IMAN, B_AYUDA, B_EN0, B_EN1, B_EN2, B_PR0, B_PR1, B_PR2, B_PR3, B_CAL0, B_CAL1, B_AY_OK,
       /* SOMA_629_MONTAJE_IA */
       B_AUTO, B_AU_C0, B_AU_C_ULT = B_AU_C0 + 4, B_AU_D0, B_AU_D_ULT = B_AU_D0 + 3, B_AU_E0, B_AU_E_ULT = B_AU_E0 + 6, B_AU_F0, B_AU_F_ULT = B_AU_F0 + 2,
       B_AU_M0, B_AU_M1, B_AU_OK, B_AU_NO, B_AU_CANCELA,
       /* SOMA_630_MONTAJE_ACABADO */
       B_TIT_BANDA, B_TIT_CRED, B_VOZ, B_NORM0, B_NORM1, B_N };
static int au_c = 2, au_d = 1, au_e = 0, au_f = 0, au_m = 1, au_ant;      /* las opciones del montaje automatico (ayer, 1 min, auto, 16:9, con musica) */
static const uint16_t VELS[6] = { 25, 50, 100, 150, 200, 400 };
enum { S_BRILLO = 0, S_CONTRASTE, S_SATUR, S_TEMP, S_VINETA, S_N };
static const uint16_t FADES[4] = { 0, 500, 1000, 2000 };
struct rect { int x, y, w, h; };
static struct rect BT[B_N];
static struct rect RS[S_N];                                               /* SOMA_627: deslizadores de color */
/* SOMA_949_MONTAJE_AGIL: la ventana sin lo que se mueve (la imagen con sus mandos y el cabezal), ya pintada: mientras no cambie, solo se
 * pinta eso. ver sube con lo que cambia el resto; din, con lo que no (el cabezal). pide_parcial: lo pone la ventana antes de pintarse
 * ella sola (con todo lo demas intacto en pantalla) */
static uint32_t *base; static size_t base_cap; static uint32_t base_firma; static struct rect base_r; static int base_ok;
static uint32_t *img; static size_t img_cap; static uint32_t img_seq; static struct rect img_r;   /* la imagen de la vista ya ampliada */
static int pide_parcial, pend_pinta, mini_puesta; static uint64_t ult_pinta, ult_tic; static uint32_t din;
static int ini, tab, sel_bib = -1, scroll_bib, sel_clip = -1, dlg;          /* dlg: 0 nada, 1 titulo, 2 exportar, 3 hecho, 4 sonido */
static int sel_mus = -1;                                                  /* SOMA_626: musica elegida (y entonces sel_clip = -1) */
static struct rect R_MUS, R_VOL, R_ATN; static int arr_vol;               /* pista de musica; deslizadores del dialogo de sonido */
static struct montaje_bib *bib; static int nbib; static uint64_t bib_t;
static uint32_t cabezal, ver, ult_proy_ver, ult_mini, ult_vista_seq;
static int32_t tl_scroll; static uint32_t zoom = 100;                     /* % sobre "todo cabe" */
static uint32_t *vista; static uint32_t vista_seq;
static char msg[160]; static uint64_t msg_t;
static char tbuf[MJ_TITULO]; static struct tfield tf; static int tit_pos;
static int ex_fmt = 1, ex_fps = 30;
static int iman = 1, pegado_ui; static uint32_t pegado_t;               /* SOMA_628: imán (N) y donde ha pegado lo ultimo */
static uint32_t jkl = 0; static uint64_t ult_cambio, guardado_ver; static uint32_t ver_guardada;   /* J/K/L; autoguardado */
/* arrastre en la linea de tiempo */
enum { AR_NADA = 0, AR_CABEZAL, AR_MOVER, AR_IZQ, AR_DER, AR_MUSICA, AR_BIB };   /* SOMA_626: mover una musica; SOMA_950: algo de la biblioteca */
static int ar, ar_clip, ar_activo; static int32_t ar_x0, ar_x; static uint32_t ar_ent, ar_sal;
static uint64_t ult_clic; static int ult_fila = -1;
/* SOMA_950_MONTAJE_ARRASTRA: el elemento de la biblioteca que se lleva, el raton, y lo que se dibuja encima de la copia para poder
 * quitarlo (R_FANT); ext_*: algo que viene de Archivos o del escritorio (gui_arrastre.c) y esta encima de la ventana */
static int ar_bib = -1, ext_en, ext_mus; static int32_t ar_y0, ar_y, ext_x, ext_y, tl_max; static uint64_t ult_corre;
static struct rect R_FANT;
/* geometria de la ultima vez */
static struct rect R_BIB, R_LISTA, R_VISOR, R_IMG, R_TL, R_PISTA, R_REGLA;

static struct mj_proy *P(void) { return montaje_proyecto(); }
static void dice(const char *a, const char *b) { uint32_t p = 0; msg[0] = 0; soma_str_put(msg, sizeof msg, &p, a); if (b) soma_str_put(msg, sizeof msg, &p, b); msg_t = timer_get_uptime_ms(); ver++; }
static void pon_t(char *o, uint32_t max, uint32_t *p, uint32_t ms)
{
    uint32_t s = ms / 1000u, m = s / 60u; s %= 60u;
    soma_str_put_dec(o, max, p, m); soma_str_putc(o, max, p, ':'); if (s < 10) soma_str_putc(o, max, p, '0'); soma_str_put_dec(o, max, p, s);
    soma_str_putc(o, max, p, ','); soma_str_put_dec(o, max, p, (ms % 1000u) / 100u);
}
static int dentro(const struct rect *r, int32_t x, int32_t y) { return r->w > 0 && x >= r->x && y >= r->y && x < r->x + r->w && y < r->y + r->h; }
static void boton(int id, int x, int y, int w, int h, int icon, const char *t, int kind, int off) { BT[id].x = x; BT[id].y = y; BT[id].w = off ? 0 : w; BT[id].h = h; si_button(x, y, w, h, icon, t, kind, ACC, off); }
static void chip_b(int id, int x, int y, int w, const char *t, int on, int off)
{
    BT[id].x = x; BT[id].y = y; BT[id].w = off ? 0 : w; BT[id].h = 28;
    uint32_t f = on ? si_mix(SI_CARD, ACC, 90) : SI_CARD2, e = on ? ACC : SI_LINE;
    fb_fill_rrect_aa(x, y, w, 28, 14, f); fb_stroke_rrect_aa(x, y, w, 28, 14, e);
    si_text_c(x, y, w, 28, t, 13, off ? SI_FAINT : on ? 0x00FFFFFFu : SI_TXT, on);
}
static void recarga_bib(void)
{
    if (!bib) bib = (struct montaje_bib *)kmalloc(sizeof *bib * BIB_MAX);
    if (!bib) return;
    nbib = montaje_biblioteca(tab, bib, BIB_MAX); bib_t = timer_get_uptime_ms();
    if (sel_bib >= nbib) sel_bib = -1;
    ver++;
}
void montaje_gui_init(void)
{
    if (ini) return;
    ini = 1; tf_init(&tf, tbuf, sizeof tbuf, 0);
    if (!vista) vista = (uint32_t *)kmalloc(640u * 360u * 4u);
    recarga_bib();
    montaje_vista_pide(cabezal, 0);
}
void montaje_gui_cierra(void) { if (montaje_voz_grabando(0, 0)) { char m[192]; (void)montaje_voz_termina(m, sizeof m); } montaje_vista_apaga(); ini = 0;   /* SOMA_630: lo grabado no se pierde */
    if (base) kfree(base);
    if (img) kfree(img);
    base = img = 0; base_cap = img_cap = 0; base_ok = 0; }          /* SOMA_949 */
/* SOMA_949: con la ventana delante su tic la pinta en cuanto hay algo nuevo: la version es la de lo ultimo que recogio el tic, no la de
 * ahora mismo; si no, entre un tic y el latido siempre habia un fotograma mas y el escritorio lo recomponia todo 10 veces por segundo */
uint32_t montaje_gui_version(void)
{
    int tic = timer_get_uptime_ms() - ult_tic < 300u;
    return ver + din * 101u + (tic ? ult_proy_ver : montaje_version()) * 7u + (tic ? ult_mini : montaje_miniaturas_listas()) * 13u + (tic ? ult_vista_seq : montaje_vista_seq()) * 31u + montaje_sonido_version() * 61u;
}
int montaje_gui_ocupada(void) { int e; uint32_t h, t; const char *r, *er; montaje_exporta_estado(&e, &h, &t, &r, &er); return e == 1; }
int montaje_gui_clip_op(int op) { if (dlg == 1) { int r = tf_clip(&tf, op); ver++; return r; } return 0; }

/* ---- escala de la linea de tiempo: pixeles por segundo */
static uint32_t pxps(void)
{
    uint32_t tot = mj_total(P()), w = R_PISTA.w > 40 ? (uint32_t)R_PISTA.w - 20u : 600u;
    uint32_t base = tot ? (uint32_t)((uint64_t)w * 1000u / tot) : 120u;
    uint64_t z = (uint64_t)base * zoom / 100u; if (z < 4) z = 4; if (z > 800) z = 800;
    return (uint32_t)z;
}
static int32_t x_de(uint32_t t) { return R_PISTA.x + 10 + (int32_t)((uint64_t)t * pxps() / 1000u) - tl_scroll; }
static uint32_t t_de(int32_t x)
{
    int64_t v = (int64_t)(x - R_PISTA.x - 10 + tl_scroll) * 1000 / (int64_t)pxps();
    uint32_t tot = mj_total(P());
    if (v < 0) v = 0;
    if (tot && v > (int64_t)tot - 1) v = tot - 1;
    return (uint32_t)v;
}
static void pon_cabezal(uint32_t t, int jugar)
{
    uint32_t tot = mj_total(P()); if (tot && t >= tot) t = tot - 1;
    cabezal = t; montaje_vista_pide(t, jugar); din++;             /* SOMA_949: solo se mueve el cabezal */
}
static void cambiado(void) { montaje_tocado(); ver++; }
/* SOMA_628: el imán: a menos de 10 px de un borde, un marcador, la musica o el cabezal, se pega */
static uint32_t pega(uint32_t t, uint32_t extra)
{
    pegado_ui = 0;
    if (!iman) return t;
    int pg = 0; uint32_t radio = (uint32_t)(10u * 1000u / pxps()); if (radio < 20) radio = 20;
    uint32_t v = mj_iman(P(), t, radio, extra, &pg);
    if (pg) { pegado_ui = 1; pegado_t = v; }
    return v;
}

/* SOMA_626: la forma de onda con raiz cuadrada (lo flojo tambien se ve): 0..255 -> 0..255 */
static uint32_t raiz255(uint32_t v) { if (v > 255) v = 255; uint32_t x = v * 255u, r = 0; while ((r + 1) * (r + 1) <= x) r++; return r; }
/* ---- dibujo */
/* SOMA_947_VENTANA_RECORTADA: el recorte de un clip, dentro del de la pista (antes iba del borde de la pista a lo que midiera el clip
 * entero: con el zoom puesto, las miniaturas se pintaban por fuera de la ventana) */
static void recorta_en(const struct rect *en, int x, int y, int w, int h)
{
    int x1 = x + w, y1 = y + h;
    if (x < en->x) x = en->x;
    if (y < en->y) y = en->y;
    if (x1 > en->x + en->w) x1 = en->x + en->w;
    if (y1 > en->y + en->h) y1 = en->y + en->h;
    fb_set_clip(x, y, x1 - x, y1 - y);                             /* (vacio: no se pinta nada) */
}
static void miniatura(const char *ruta, int x, int y, int w, int h)
{
    uint32_t d; const uint32_t *m = montaje_miniatura(ruta, &d);
    if (m) fb_blit_scale_suave(x, y, w, h, m, MINI_W, MINI_H, MINI_W);
    else { fb_fill_rect((uint32_t)x, (uint32_t)y, (uint32_t)w, (uint32_t)h, SI_CARD2); si_icon(SI_FILM, x + w / 2, y + h / 2, h / 2, SI_FAINT); }
}
static void dibuja_barra(int x, int y, int w)
{
    fb_fill_rect((uint32_t)x, (uint32_t)y, (uint32_t)w, TB_H, SI_SIDE);
    fb_fill_rect((uint32_t)x, (uint32_t)(y + TB_H - 1), (uint32_t)w, 1, SI_LINE);
    si_badge(x + 14, y + 10, 32, SI_FILM, ACC);
    si_text(x + 56, y + 6, 22, "Montaje", 17, SI_TXT, 1);
    char t[120]; uint32_t p = 0; t[0] = 0;
    soma_str_put(t, sizeof t, &p, P()->nombre); soma_str_put(t, sizeof t, &p, "  \xc2\xb7  ");
    soma_str_put_dec(t, sizeof t, &p, P()->n); soma_str_put(t, sizeof t, &p, P()->n == 1 ? " clip, " : " clips, "); pon_t(t, sizeof t, &p, mj_total(P()));
    { uint32_t w0 = P()->w, h0 = P()->h; soma_str_put(t, sizeof t, &p, "  \xc2\xb7  "); soma_str_put_dec(t, sizeof t, &p, w0 < h0 ? w0 : h0); soma_str_put(t, sizeof t, &p, "p");   /* SOMA_628 */
      soma_str_put(t, sizeof t, &p, h0 > w0 ? " vertical" : h0 == w0 ? " cuadrado" : ""); }
    si_text_fit(x + 56, y + 26, 18, t, w / 2 - 80, 12, SI_DIM, 0);
    int bx = x + w - 14;
    bx -= 120; boton(B_EXPORTAR, bx, y + 10, 120, 32, SI_SHUTTER, "Exportar", SIB_ACCENT, P()->n == 0 || montaje_gui_ocupada());
    bx -= 108; boton(B_GUARDAR, bx, y + 10, 100, 32, SI_SAVE, "Guardar", SIB_NEUTRAL, 0);
    bx -= 98; boton(B_ABRIR, bx, y + 10, 90, 32, SI_FOLDER, "Abrir", SIB_NEUTRAL, 0);
    bx -= 98; boton(B_NUEVO, bx, y + 10, 90, 32, SI_NEW, "Nuevo", SIB_NEUTRAL, 0);
    {   /* SOMA_628: deshacer, rehacer, la forma del montaje y la ayuda */
        int pu, pr; montaje_historia(&pu, &pr);
        bx -= 44; boton(B_REHACER, bx, y + 10, 38, 32, SI_REDO, 0, SIB_GHOST, !pr);
        bx -= 42; boton(B_DESHACER, bx, y + 10, 38, 32, SI_UNDO, 0, SIB_GHOST, !pu);
        struct mj_proy *pp = P(); int asp = pp->h > pp->w ? 1 : pp->h == pp->w ? 2 : 0;
        static const char *const AS[3] = { "16:9", "9:16", "1:1" };
        bx -= 14;
        for (int i = 2; i >= 0; i--) { bx -= 52; chip_b(B_ASP0 + i, bx, y + 12, 48, AS[i], asp == i, 0); }
        bx -= 44; boton(B_AYUDA, bx, y + 10, 36, 32, 0, "?", SIB_GHOST, 0);
        bx -= 146; boton(B_AUTO, bx, y + 10, 138, 32, SI_SPARK, "Autom\xc3\xa1tico", SIB_ACCENT, 0);   /* SOMA_629 */
    }
    (void)bx;   /* SOMA_629: los avisos van ahora sobre el visor (la barra ya no tiene sitio) */
}
static void dibuja_bib(int x, int y, int w, int h)
{
    R_BIB.x = x; R_BIB.y = y; R_BIB.w = w; R_BIB.h = h;
    fb_fill_rrect_aa(x, y, w, h, 12, SI_CARD);
    static const char *const TABS[4] = { "V\xc3\xad" "deos", "Fotos", "M\xc3\xbasica", "Proyectos" };   /* SOMA_626: pestana de musica */
    static const int TID[4] = { 0, 1, 3, 2 }, BID[4] = { B_TAB0, B_TAB1, B_TAB3, B_TAB2 };
    int tw = (w - 24 - 18) / 4;
    for (int i = 0; i < 4; i++) chip_b(BID[i], x + 12 + i * (tw + 6), y + 10, tw, TABS[i], tab == TID[i], 0);
    R_LISTA.x = x + 6; R_LISTA.y = y + 48; R_LISTA.w = w - 12; R_LISTA.h = h - 48 - 52;
    fb_set_clip(R_LISTA.x, R_LISTA.y, R_LISTA.w, R_LISTA.h);
    if (!nbib) {
        si_text_c(R_LISTA.x, R_LISTA.y + 20, R_LISTA.w, 20, tab == 2 ? "No hay proyectos guardados" : tab == 1 ? "No hay fotos en Im\xc3\xa1genes" : tab == 3 ? "No hay m\xc3\xbasica en Audio" : "No hay v\xc3\xad" "deos en V\xc3\xad" "deos", 13, SI_DIM, 0);
        si_text_c(R_LISTA.x, R_LISTA.y + 42, R_LISTA.w, 20, tab == 2 ? "Se guardan en Mi unidad/Proyectos" : "C\xc3\xb3pialos a Mi unidad o desc\xc3\xa1rgalos", 12, SI_FAINT, 0);
    }
    int maxs = nbib * FILA_H - R_LISTA.h; if (maxs < 0) maxs = 0; if (scroll_bib > maxs) scroll_bib = maxs; if (scroll_bib < 0) scroll_bib = 0;
    for (int i = 0; i < nbib; i++) {
        int fy = R_LISTA.y + i * FILA_H - scroll_bib;
        if (fy + FILA_H < R_LISTA.y || fy > R_LISTA.y + R_LISTA.h) continue;
        if (i == sel_bib) fb_fill_rrect_aa(R_LISTA.x, fy + 2, R_LISTA.w, FILA_H - 4, 10, si_mix(SI_CARD, ACC, 60));
        if (tab == 2) { fb_fill_rrect_aa(R_LISTA.x + 8, fy + 6, 96, 52, 8, SI_CARD2); si_icon(SI_FILE, R_LISTA.x + 56, fy + 32, 26, ACC); }
        else if (tab == 3) { fb_fill_rrect_aa(R_LISTA.x + 8, fy + 6, 96, 52, 8, si_mix(SI_CARD2, SI_GREEN, 50)); si_icon(SI_MUSIC, R_LISTA.x + 56, fy + 32, 26, SI_GREEN); }
        else miniatura(bib[i].ruta, R_LISTA.x + 8, fy + 5, 96, 54);
        si_text_fit(R_LISTA.x + 114, fy + 10, 20, bib[i].nombre, R_LISTA.w - 122, 13, SI_TXT, 1);
        char s[48]; uint32_t p = 0; s[0] = 0; uint32_t d = 0;
        if (tab == 0) { (void)montaje_miniatura(bib[i].ruta, &d); if (d) pon_t(s, sizeof s, &p, d); else soma_str_put(s, sizeof s, &p, "v\xc3\xad" "deo"); }
        else if (tab == 1) soma_str_put(s, sizeof s, &p, "foto");
        else if (tab == 3) { uint32_t dm = montaje_sonido_dur(bib[i].ruta); if (dm) pon_t(s, sizeof s, &p, dm); else soma_str_put(s, sizeof s, &p, "m\xc3\xbasica"); }
        else soma_str_put(s, sizeof s, &p, "proyecto");
        uint64_t kb = bib[i].tam / 1024u;
        soma_str_put(s, sizeof s, &p, "  \xc2\xb7  "); if (kb >= 1024u) { soma_str_put_dec(s, sizeof s, &p, kb / 1024u); soma_str_put(s, sizeof s, &p, " MB"); } else { soma_str_put_dec(s, sizeof s, &p, kb); soma_str_put(s, sizeof s, &p, " KB"); }
        si_text_fit(R_LISTA.x + 114, fy + 32, 18, s, R_LISTA.w - 122, 12, SI_DIM, 0);
    }
    fb_reset_clip();
    boton(B_ANADIR, x + 12, y + h - 44, w - 24, 34, tab == 2 ? SI_FOLDER : tab == 3 ? SI_MUSIC : SI_PLUS, tab == 2 ? "Abrir proyecto" : tab == 3 ? "Poner en el cabezal" : "A\xc3\xb1" "adir al montaje", SIB_ACCENT, sel_bib < 0);
}
/* todo r cae dentro del recorte de ahora (lo pintado en r esta entero en el bufer) */
static int recorte_tiene(const struct rect *r)
{
    int32_t x0, y0, x1, y1; fb_get_clip(&x0, &y0, &x1, &y1);
    return !fb_target_on() && r->x >= x0 && r->y >= y0 && r->x + r->w <= x1 && r->y + r->h <= y1;
}
static void dibuja_visor(int x, int y, int w, int h)
{
    R_VISOR.x = x; R_VISOR.y = y; R_VISOR.w = w; R_VISOR.h = h;
    fb_fill_rrect_aa(x, y, w, h, 12, SI_CARD);
    int ch = 52, aw = w - 24, ah = h - 24 - ch;
    uint32_t pw = P()->w ? P()->w : 16, ph = P()->h ? P()->h : 9;        /* SOMA_628: con la forma del montaje */
    int iw = aw, ih = (int)((int64_t)iw * ph / pw); if (ih > ah) { ih = ah; iw = (int)((int64_t)ih * pw / ph); }
    R_IMG.x = x + (w - iw) / 2; R_IMG.y = y + 12; R_IMG.w = iw; R_IMG.h = ih;
    const uint32_t *mini = 0;
    {   /* SOMA_949: al mover el cabezal el fotograma exacto tarda (hay que decodificar desde el clave anterior): mientras llega, la
         * miniatura mas cercana de la tira, en el acto. Borrosa, pero se ve por donde se va */
        uint32_t esp = montaje_vista_pendiente(), rel; int ci;
        mini_puesta = 0;
        if (esp && ((ar == AR_CABEZAL && ar_activo) || esp > 150u) && (ci = mj_clip_en(P(), cabezal, &rel)) >= 0 && P()->c[ci].tipo == MJ_VIDEO && pw * 9u / 16u + 2u > ph && pw * 9u / 16u < ph + 2u)
            mini = montaje_miniatura_cerca(P()->c[ci].ruta, P()->c[ci].ent + (uint32_t)((uint64_t)rel * mj_vel(&P()->c[ci]) / 100u));
        if (esp > 150u) mini_puesta = 1;
    }
    if (mini) fb_blit_scale_suave(R_IMG.x, R_IMG.y, iw, ih, mini, MINI_W, MINI_H, MINI_W);
    else if (vista && vista_seq) {
        int vale = img && img_seq == vista_seq && img_r.x == R_IMG.x && img_r.y == R_IMG.y && img_r.w == iw && img_r.h == ih;
        if (vale) fb_blit(R_IMG.x, R_IMG.y, img, iw, ih, iw);       /* SOMA_949: ya ampliada (solo se ha movido el cabezal, o el raton) */
        else {
            uint32_t fw, fh; montaje_vista_dim(&fw, &fh); fb_blit_scale_suave(R_IMG.x, R_IMG.y, iw, ih, vista, (int)fw, (int)fh, (int)fw);
            size_t nb = (size_t)iw * (size_t)ih * 4u;
            if (nb > img_cap) { if (img) kfree(img); img = (uint32_t *)kmalloc(nb); img_cap = img ? nb : 0; }
            if (img && recorte_tiene(&R_IMG) && fb_read_rect(R_IMG.x, R_IMG.y, iw, ih, img)) { img_r = R_IMG; img_seq = vista_seq; } else img_seq = 0;
        }
    } else fb_fill_rect((uint32_t)R_IMG.x, (uint32_t)R_IMG.y, (uint32_t)iw, (uint32_t)ih, 0);
    if (!P()->n) {
        si_text_c(R_IMG.x, R_IMG.y + ih / 2 - 24, iw, 24, "A\xc3\xb1" "ade v\xc3\xad" "deos y fotos desde la biblioteca", 16, SI_DIM, 1);
        si_text_c(R_IMG.x, R_IMG.y + ih / 2 + 4, iw, 20, "o con la orden montaje anade <ruta>", 12, SI_FAINT, 0);
    }
    if (msg[0] && timer_get_uptime_ms() - msg_t < 6000u) {           /* SOMA_629: el aviso, abajo sobre la imagen */
        int tw = si_text_w(msg, 13, 0) + 32; if (tw > w - 40) tw = w - 40;
        int mx0 = x + (w - tw) / 2, my0 = R_IMG.y + ih - 46; if (my0 < R_IMG.y + 4) my0 = R_IMG.y + 4;
        fb_fill_rrect_aa(mx0, my0, tw, 32, 16, 0xE0101826u); fb_stroke_rrect_aa(mx0, my0, tw, 32, 16, si_mix(SI_LINE, ACC, 100));
        si_text_fit(mx0 + 16, my0, 32, msg, tw - 32, 13, SI_TXT, 0);
    }
    const char *ve = montaje_vista_error();
    if (ve) { fb_fill_rect_alpha(R_IMG.x, R_IMG.y + ih - 30, iw, 30, 0xC0000000u); si_text_fit(R_IMG.x + 10, R_IMG.y + ih - 30, 30, ve, iw - 20, 12, SI_AMBER, 0); }
    /* controles */
    int cy = y + h - ch, cx = x + 14;
    uint32_t tj; int jug = montaje_vista_jugando(&tj);
    BT[B_PLAY].x = cx; BT[B_PLAY].y = cy + 6; BT[B_PLAY].w = 40; BT[B_PLAY].h = 40;
    si_round(cx + 20, cy + 26, 19, jug ? SI_PAUSE : SI_PLAY, SIB_ACCENT, ACC, P()->n == 0);
    cx += 50;
    uint32_t tot = mj_total(P()), tv = jug ? tj : cabezal; if (tot && tv >= tot) tv = tot - 1;
    char t[48]; uint32_t p = 0; t[0] = 0; pon_t(t, sizeof t, &p, tv); soma_str_put(t, sizeof t, &p, " / "); pon_t(t, sizeof t, &p, mj_total(P()));
    si_text(cx, cy + 6, 40, t, 14, SI_TXT, 1); cx += si_text_w(t, 14, 1) + 16;
    int hay = sel_clip >= 0 && sel_clip < (int)P()->n;
    boton(B_CORTAR, cx, cy + 10, 92, 32, SI_CUT, "Cortar", SIB_NEUTRAL, !P()->n); cx += 98;
    boton(B_QUITAR, cx, cy + 10, 92, 32, SI_TRASH, "Quitar", SIB_NEUTRAL, !hay); cx += 104;
    static const char *const TR[4] = { "Corte", "Fundido", "Negro", "Desliza" };
    int tr_ok = hay && sel_clip > 0;
    int tactual = tr_ok ? P()->c[sel_clip].trans : -1;
    for (int i = 0; i < 4 && cx + 80 < x + w - 326; i++) { int cw = si_text_w(TR[i], 13, 0) + 26; chip_b(B_TR0 + i, cx, cy + 12, cw, TR[i], tactual == i, !tr_ok); cx += cw + 6; }
    boton(B_TITULO, x + w - 106, cy + 10, 92, 32, SI_EDIT, "T\xc3\xadtulo", SIB_NEUTRAL, !hay);
    {   /* SOMA_626: el sonido del clip o de la musica elegidos */
        int hs = (hay && P()->c[sel_clip].tipo == MJ_VIDEO) || (sel_mus >= 0 && sel_mus < (int)P()->nm);
        int mud = hay && (P()->c[sel_clip].mudo || P()->c[sel_clip].nosnd);
        boton(B_SONIDO, x + w - 212, cy + 10, 100, 32, mud ? SI_SPEAKER_OFF : SI_SPEAKER, "Sonido", SIB_NEUTRAL, !hs);
    }
    boton(B_AJUSTES, x + w - 322, cy + 10, 104, 32, SI_SPARK, "Ajustes", hay && mj_tiene_color(&P()->c[sel_clip]) ? SIB_ACCENT : SIB_NEUTRAL, !hay);   /* SOMA_627 */
    /* dialogo de titulo */
    if (dlg == 1 && hay) {
        int dw = iw - 40 < 620 ? iw - 40 : 620, dh = 132, dx = R_IMG.x + (iw - dw) / 2, dy = R_IMG.y + ih - dh - 14;
        fb_fill_rrect_aa(dx, dy, dw, dh, 14, 0xF0101826u); fb_stroke_rrect_aa(dx, dy, dw, dh, 14, ACC);
        char l[64]; uint32_t q = 0; l[0] = 0; soma_str_put(l, sizeof l, &q, "T\xc3\xadtulo del clip "); soma_str_put_dec(l, sizeof l, &q, (uint32_t)sel_clip + 1);
        si_text(dx + 16, dy + 8, 24, l, 14, SI_TXT, 1);
        tf_render(&tf, dx + 16, dy + 38, dw - 32, 34, 1, "Escribe el t\xc3\xadtulo  ( | para otra l\xc3\xadnea )", SI_TXT);
        {   /* SOMA_630: cuatro estilos */
            static const char *const ES_[4] = { "Abajo", "Centro", "Banda", "Cr\xc3\xa9" "ditos" }; static const int ID[4] = { B_TIT_ABAJO, B_TIT_CENTRO, B_TIT_BANDA, B_TIT_CRED };
            int cx2 = dx + 16; for (int k = 0; k < 4; k++) { int cw = si_text_w(ES_[k], 13, 0) + 22; if (cx2 + cw > dx + dw - 232) break; chip_b(ID[k], cx2, dy + 86, cw, ES_[k], tit_pos == k, 0); cx2 += cw + 6; }
        }
        boton(B_TIT_QUITA, dx + dw - 226, dy + 84, 104, 32, SI_TRASH, "Sin t\xc3\xadtulo", SIB_GHOST, 0);
        boton(B_TIT_OK, dx + dw - 114, dy + 84, 98, 32, SI_CHECK, "Listo", SIB_ACCENT, 0);
    } else { BT[B_TIT_OK].w = BT[B_TIT_QUITA].w = BT[B_TIT_ABAJO].w = BT[B_TIT_CENTRO].w = BT[B_TIT_BANDA].w = BT[B_TIT_CRED].w = 0; }
    {   /* SOMA_630: grabando la voz en off: el piloto rojo, el tiempo y el nivel */
        uint32_t vms; int vnv; if (montaje_voz_grabando(&vms, &vnv)) {
            int bx = R_IMG.x + 12, by = R_IMG.y + 12;
            fb_fill_rrect_aa(bx, by, 196, 34, 17, 0xE0101826u);
            if ((timer_get_uptime_ms() / 500u) & 1u) fb_fill_circle(bx + 18, by + 17, 7, SI_RED); else fb_fill_circle(bx + 18, by + 17, 7, si_mix(SI_CARD, SI_RED, 120));
            char l[32]; uint32_t q = 0; l[0] = 0; soma_str_put(l, sizeof l, &q, "Voz  "); pon_t(l, sizeof l, &q, vms);
            si_text(bx + 32, by, 34, l, 13, SI_TXT, 1);
            si_meter(bx + 112, by + 13, 72, 8, vnv, 0, 1);
        }
    }
    /* SOMA_626_MONTAJE_SONIDO: dialogo de sonido (clip o musica) */
    for (int i = B_SN_MUDO; i <= B_SN_OK; i++) BT[i].w = 0;
    R_VOL.w = R_ATN.w = 0;
    if (dlg == 4) {
        struct mj_proy *pp = P(); int es_m = sel_mus >= 0 && sel_mus < (int)pp->nm, es_c = !es_m && hay;
        if (!es_m && !es_c) dlg = 0;
        else {
            int dw = iw - 40 < 600 ? iw - 40 : 600, dh = es_m ? 238 : 188, dx = R_IMG.x + (iw - dw) / 2, dy = R_IMG.y + ih - dh - 10;
            fb_fill_rrect_aa(dx, dy, dw, dh, 14, 0xF0101826u); fb_stroke_rrect_aa(dx, dy, dw, dh, 14, ACC);
            char l[96]; uint32_t q = 0; l[0] = 0;
            if (es_m) { soma_str_put(l, sizeof l, &q, "M\xc3\xbasica "); soma_str_put_dec(l, sizeof l, &q, (uint32_t)sel_mus + 1); }
            else { soma_str_put(l, sizeof l, &q, "Sonido del clip "); soma_str_put_dec(l, sizeof l, &q, (uint32_t)sel_clip + 1); }
            si_icon(es_m ? SI_MUSIC : SI_SPEAKER, dx + 28, dy + 20, 20, es_m ? SI_GREEN : ACC);
            si_text(dx + 46, dy + 8, 24, l, 14, SI_TXT, 1);
            const struct mj_clip *cc = es_c ? &pp->c[sel_clip] : 0; const struct mj_musica *mm = es_m ? &pp->m[sel_mus] : 0;
            if (cc && cc->nosnd) si_text(dx + 220, dy + 10, 22, "este v\xc3\xad" "deo no tiene sonido", 12, SI_AMBER, 0);
            /* volumen 0..200 */
            uint32_t v = cc ? (cc->mudo ? 0 : cc->vol ? cc->vol : 100) : mj_vol_mus(mm);
            si_text(dx + 16, dy + 44, 24, "Volumen", 13, SI_DIM, 0);
            R_VOL.x = dx + 110; R_VOL.y = dy + 44; R_VOL.w = dw - 110 - 150; R_VOL.h = 24;
            fb_fill_rrect_aa(R_VOL.x, R_VOL.y + 9, R_VOL.w, 6, 3, SI_LINE);
            int kx = R_VOL.x + (int)((uint64_t)v * (uint32_t)R_VOL.w / 200u);
            fb_fill_rrect_aa(R_VOL.x, R_VOL.y + 9, kx - R_VOL.x, 6, 3, ACC);
            fb_fill_rect((uint32_t)(R_VOL.x + R_VOL.w / 2), (uint32_t)(R_VOL.y + 4), 1, 16, SI_FAINT);          /* el 100 % */
            fb_fill_circle(kx, R_VOL.y + 12, 9, 0x00FFFFFFu);
            char pc[16]; uint32_t z = 0; pc[0] = 0; soma_str_put_dec(pc, sizeof pc, &z, v); soma_str_put(pc, sizeof pc, &z, " %");
            si_text(R_VOL.x + R_VOL.w + 12, dy + 44, 24, pc, 13, SI_TXT, 1);
            if (cc) boton(B_SN_MUDO, dx + dw - 76, dy + 40, 60, 30, cc->mudo ? SI_SPEAKER : SI_SPEAKER_OFF, 0, cc->mudo ? SIB_ACCENT : SIB_GHOST, 0);
            /* fundidos */
            uint32_t fi = cc ? cc->fin : mm->fin, fo = cc ? cc->fout : mm->fout;
            static const char *const FL[4] = { "No", "0,5 s", "1 s", "2 s" };
            si_text(dx + 16, dy + 84, 28, "Entrada", 13, SI_DIM, 0);
            si_text(dx + 16, dy + 120, 28, "Salida", 13, SI_DIM, 0);
            for (int i = 0; i < 4; i++) {
                int cx2 = dx + 110 + i * 74;
                chip_b(B_SN_FI0 + i, cx2, dy + 84, 68, FL[i], fi == FADES[i] || (i == 3 && fi > 2000) , 0);
                chip_b(B_SN_FO0 + i, cx2, dy + 120, 68, FL[i], fo == FADES[i] || (i == 3 && fo > 2000), 0);
            }
            if (es_m) {
                chip_b(B_SN_BUCLE, dx + 16, dy + 160, 120, mm->bucle ? "En bucle" : "Sin bucle", mm->bucle, 0);
                uint32_t at = pp->atenua ? pp->atenua : MJ_ATENUA;
                si_text(dx + 150, dy + 158, 32, "Bajo las voces", 12, SI_DIM, 0);
                R_ATN.x = dx + 260; R_ATN.y = dy + 162; R_ATN.w = dw - 260 - 80; R_ATN.h = 24;
                fb_fill_rrect_aa(R_ATN.x, R_ATN.y + 9, R_ATN.w, 6, 3, SI_LINE);
                int ax = R_ATN.x + (int)((uint64_t)at * (uint32_t)R_ATN.w / 100u);
                fb_fill_rrect_aa(R_ATN.x, R_ATN.y + 9, ax - R_ATN.x, 6, 3, SI_GREEN); fb_fill_circle(ax, R_ATN.y + 12, 9, 0x00FFFFFFu);
                z = 0; pc[0] = 0; soma_str_put_dec(pc, sizeof pc, &z, at); soma_str_put(pc, sizeof pc, &z, " %");
                si_text(R_ATN.x + R_ATN.w + 12, dy + 158, 32, pc, 13, SI_TXT, 1);
                boton(B_SN_QUITA, dx + 16, dy + dh - 44, 150, 32, SI_TRASH, "Quitar m\xc3\xbasica", SIB_GHOST, 0);
            }
            boton(B_SN_OK, dx + dw - 114, dy + dh - 44, 98, 32, SI_CHECK, "Listo", SIB_ACCENT, 0);
        }
    }
    /* SOMA_627_MONTAJE_FILTROS: dialogo de ajustes (filtro, color y velocidad) */
    for (int i = B_FI0; i <= B_AJ_OK; i++) BT[i].w = 0;
    for (int i = B_EN0; i <= B_EN2; i++) BT[i].w = 0;
    for (int i = B_PR0; i <= B_AY_OK; i++) BT[i].w = 0;
    for (int i = 0; i < S_N; i++) RS[i].w = 0;
    if (dlg == 5) {
        if (!hay) dlg = 0;
        else {
            const struct mj_clip *cc = &P()->c[sel_clip];
            int es_v = cc->tipo == MJ_VIDEO;
            int dw = iw - 40 < 720 ? iw - 40 : 720, dh = es_v ? 370 : 326, dx = R_IMG.x + (iw - dw) / 2, dy = R_IMG.y + ih - dh - 8;
            if (dw < 560) { dw = 560; dx = R_VISOR.x + (R_VISOR.w - dw) / 2; }
            if (dy < R_VISOR.y + 4) dy = R_VISOR.y + 4;
            fb_fill_rrect_aa(dx, dy, dw, dh, 14, 0xF0101826u); fb_stroke_rrect_aa(dx, dy, dw, dh, 14, ACC);
            char l[64]; uint32_t q = 0; l[0] = 0; soma_str_put(l, sizeof l, &q, "Ajustes del clip "); soma_str_put_dec(l, sizeof l, &q, (uint32_t)sel_clip + 1);
            si_icon(SI_SPARK, dx + 28, dy + 20, 20, ACC); si_text(dx + 46, dy + 8, 24, l, 14, SI_TXT, 1);
            /* filtros: dos filas de chips */
            int fx = dx + 16, fy = dy + 40;
            for (int f = 0; f < MJ_F_N; f++) {
                const char *t = mj_titulo_filtro(f); int cw = si_text_w(t, 13, 0) + 24;
                if (fx + cw > dx + dw - 16) { fx = dx + 16; fy += 34; }
                chip_b(B_FI0 + f, fx, fy, cw, t, cc->filtro == f, 0); fx += cw + 6;
            }
            /* deslizadores */
            static const char *const SN[S_N] = { "Brillo", "Contraste", "Saturaci\xc3\xb3n", "Temperatura", "Vi\xc3\xb1" "eta" };
            int vals[S_N] = { cc->brillo, cc->contraste, cc->satur, cc->temp, cc->vineta };
            int sy = fy + 44;
            for (int k = 0; k < S_N; k++) {
                int yy = sy + k * 30, mn0 = k == S_VINETA ? 0 : -100;
                si_text(dx + 16, yy, 24, SN[k], 13, SI_DIM, 0);
                RS[k].x = dx + 130; RS[k].y = yy; RS[k].w = dw - 130 - 80; RS[k].h = 24;
                fb_fill_rrect_aa(RS[k].x, yy + 9, RS[k].w, 6, 3, SI_LINE);
                int z0 = RS[k].x + (int)((int64_t)(0 - mn0) * RS[k].w / (100 - mn0)), kx = RS[k].x + (int)((int64_t)(vals[k] - mn0) * RS[k].w / (100 - mn0));
                if (k == S_TEMP) { fb_fill_rrect_aa(RS[k].x, yy + 9, RS[k].w / 2, 6, 3, 0x0060A5FAu); fb_fill_rrect_aa(RS[k].x + RS[k].w / 2, yy + 9, RS[k].w / 2, 6, 3, 0x00F59E0Bu); }
                else fb_fill_rrect_aa(kx < z0 ? kx : z0, yy + 9, kx < z0 ? z0 - kx : kx - z0, 6, 3, ACC);
                if (mn0 < 0) fb_fill_rect((uint32_t)z0, (uint32_t)(yy + 4), 1, 16, SI_FAINT);
                fb_fill_circle(kx, yy + 12, 8, 0x00FFFFFFu);
                char v[16]; uint32_t z = 0; v[0] = 0; if (vals[k] > 0 && mn0 < 0) soma_str_putc(v, sizeof v, &z, '+'); if (vals[k] < 0) { soma_str_putc(v, sizeof v, &z, '-'); soma_str_put_dec(v, sizeof v, &z, (uint32_t)-vals[k]); } else soma_str_put_dec(v, sizeof v, &z, (uint32_t)vals[k]);
                si_text(RS[k].x + RS[k].w + 12, yy, 24, v, 13, SI_TXT, 1);
            }
            int by = sy + S_N * 30 + 6;
            if (es_v) {                                              /* velocidad (solo videos) */
                static const char *const VT[6] = { "0,25\xc3\x97", "0,5\xc3\x97", "1\xc3\x97", "1,5\xc3\x97", "2\xc3\x97", "4\xc3\x97" };
                si_text(dx + 16, by, 28, "Velocidad", 13, SI_DIM, 0);
                for (int i = 0; i < 6; i++) chip_b(B_VE0 + i, dx + 130 + i * 62, by, 56, VT[i], mj_vel(cc) == VELS[i], 0);
                by += 40;
            }
            {   /* SOMA_628: como entra la imagen en el formato del montaje */
                static const char *const EN[3] = { "Auto", "Llenar", "Ajustar" };
                si_text(dx + 16, by, 28, "Encaje", 13, SI_DIM, 0);
                for (int i = 0; i < 3; i++) chip_b(B_EN0 + i, dx + 130 + i * 84, by, 78, EN[i], cc->encaje == i, 0);
            }
            boton(B_AJ_RESET, dx + 16, dy + dh - 44, 140, 32, SI_RESTART, "Restablecer", SIB_GHOST, 0);
            boton(B_AJ_OK, dx + dw - 114, dy + dh - 44, 98, 32, SI_CHECK, "Listo", SIB_ACCENT, 0);
        }
    }
    /* SOMA_629_MONTAJE_IA: el montaje automatico: opciones y, mientras trabaja, lo que hace */
    for (int i = B_AU_C0; i <= B_AU_CANCELA; i++) BT[i].w = 0;
    {
        const char *fa, *res; uint32_t ah, at; int ae = montaje_ia_estado(&fa, &ah, &at, &res);
        if (dlg == 7 || ae == 1) {
            int dw = 640, dh = ae == 1 ? 170 : 330, dx = R_VISOR.x + (R_VISOR.w - dw) / 2, dy = R_VISOR.y + 10;
            if (dw > R_VISOR.w - 20) { dw = R_VISOR.w - 20; dx = R_VISOR.x + 10; }
            fb_fill_rrect_aa(dx, dy, dw, dh, 16, 0xF4101826u); fb_stroke_rrect_aa(dx, dy, dw, dh, 16, ACC);
            si_icon(SI_SPARK, dx + 30, dy + 24, 22, ACC);
            if (ae == 1) {
                si_text(dx + 50, dy + 10, 28, "Montaje autom\xc3\xa1tico", 17, SI_TXT, 1);
                si_text_fit(dx + 20, dy + 50, 24, fa[0] ? fa : "Empezando\xe2\x80\xa6", dw - 40, 14, SI_TXT, 0);
                int pct = at ? (int)(ah * 100u / at) : 0;
                si_meter(dx + 20, dy + 84, dw - 40, 12, at ? pct : (int)((timer_get_uptime_ms() / 30u) % 100u), 0, 1);
                si_text(dx + 20, dy + 104, 22, "Miro cada fotograma (luz, nitidez, movimiento) y el ritmo de la m\xc3\xbasica", 12, SI_DIM, 0);
                boton(B_AU_CANCELA, dx + dw - 128, dy + dh - 46, 108, 32, SI_CLOSE, "Cancelar", SIB_DANGER, 0);
            } else {
                si_text(dx + 50, dy + 10, 28, "Montaje autom\xc3\xa1tico", 17, SI_TXT, 1);
                si_text(dx + 20, dy + 40, 20, "Elige y SOMA busca tus v\xc3\xad" "deos y fotos, se queda con lo mejor y lo monta al ritmo de la m\xc3\xbasica.", 12, SI_DIM, 0);
                static const char *const C[5] = { "Todo", "Hoy", "Ayer", "Esta semana", "Este mes" };
                static const char *const D[4] = { "30 s", "1 min", "2 min", "Lo que d\xc3\xa9" };
                static const char *const E[7] = { "Auto", "Din\xc3\xa1mico", "Tranquilo", "Cine", "Antiguo", "B/N", "Alegre" };
                static const char *const F[3] = { "16:9", "9:16", "1:1" };
                int yy = dy + 70, xx;
                si_text(dx + 20, yy, 28, "Cu\xc3\xa1ndo", 13, SI_DIM, 0); xx = dx + 120;
                for (int i = 0; i < 5; i++) { int cw = si_text_w(C[i], 13, 0) + 24; chip_b(B_AU_C0 + i, xx, yy, cw, C[i], au_c == i, 0); xx += cw + 6; }
                yy += 40; si_text(dx + 20, yy, 28, "Duraci\xc3\xb3n", 13, SI_DIM, 0); xx = dx + 120;
                for (int i = 0; i < 4; i++) { int cw = si_text_w(D[i], 13, 0) + 24; chip_b(B_AU_D0 + i, xx, yy, cw, D[i], au_d == i, 0); xx += cw + 6; }
                yy += 40; si_text(dx + 20, yy, 28, "Estilo", 13, SI_DIM, 0); xx = dx + 120;
                for (int i = 0; i < 7; i++) { int cw = si_text_w(E[i], 13, 0) + 22; chip_b(B_AU_E0 + i, xx, yy, cw, E[i], au_e == i, 0); xx += cw + 5; }
                yy += 40; si_text(dx + 20, yy, 28, "Formato", 13, SI_DIM, 0); xx = dx + 120;
                for (int i = 0; i < 3; i++) { chip_b(B_AU_F0 + i, xx, yy, 60, F[i], au_f == i, 0); xx += 66; }
                xx += 20; si_text(xx, yy, 28, "M\xc3\xbasica", 13, SI_DIM, 0); xx += 70;
                chip_b(B_AU_M1, xx, yy, 50, "S\xc3\xad", au_m == 1, 0); chip_b(B_AU_M0, xx + 56, yy, 50, "No", au_m == 0, 0);
                if (res && res[0] && ae == 3) si_text_fit(dx + 20, dy + dh - 80, 22, res, dw - 40, 12, SI_AMBER, 0);
                boton(B_AU_NO, dx + dw - 252, dy + dh - 46, 112, 32, SI_CLOSE, "Cancelar", SIB_NEUTRAL, 0);
                boton(B_AU_OK, dx + dw - 132, dy + dh - 46, 112, 32, SI_SPARK, "Crear", SIB_ACCENT, 0);
            }
        }
    }
    /* SOMA_628: los atajos de teclado (?) */
    if (dlg == 6) {
        static const char *const AT[][2] = {
            { "Espacio", "reproducir o parar" }, { "J  K  L", "atr\xc3\xa1s 2 s, parar, adelante (otra vez: 2\xc3\x97 y 4\xc3\x97)" },
            { "\xe2\x86\x90  \xe2\x86\x92", "un fotograma (May\xc3\xbas: un segundo)" }, { "\xe2\x86\x91  \xe2\x86\x93", "al borde de clip anterior o siguiente" },
            { "Inicio  Fin", "al principio o al final" }, { "S", "cortar en el cabezal" }, { "Supr", "quitar el clip o la m\xc3\xbasica" },
            { "T  A  V", "t\xc3\xadtulo, ajustes, sonido" }, { "M", "silenciar el clip" }, { "B", "marcador (otra vez: quitarlo)" },
            { "[  ]", "al marcador anterior o siguiente" }, { "N", "im\xc3\xa1n" }, { "R", "grabar la voz en off (otra vez: parar)" }, { "Ctrl+Z  Ctrl+Y", "deshacer, rehacer" },
            { "Ctrl+S  Ctrl+E", "guardar, exportar" }, { "Rat\xc3\xb3n", "arrastra v\xc3\xad" "deos y m\xc3\xbasica a la l\xc3\xadnea de tiempo; Esc lo deja" }, { "Esc", "cerrar el di\xc3\xa1logo o quitar la selecci\xc3\xb3n" } };
        int n = (int)(sizeof AT / sizeof *AT), dw = 560, dh = 56 + n * 24 + 50, dx = R_VISOR.x + (R_VISOR.w - dw) / 2, dy = R_VISOR.y + 8;
        if (dh > R_VISOR.h - 16) dh = R_VISOR.h - 16;
        fb_fill_rrect_aa(dx, dy, dw, dh, 14, 0xF4101826u); fb_stroke_rrect_aa(dx, dy, dw, dh, 14, ACC);
        si_text(dx + 20, dy + 12, 26, "Atajos de teclado", 16, SI_TXT, 1);
        for (int i = 0; i < n && 56 + i * 24 + 24 < dh - 44; i++) {
            fb_fill_rrect_aa(dx + 20, dy + 50 + i * 24, 140, 20, 5, SI_CARD2);
            si_text_c(dx + 20, dy + 48 + i * 24, 140, 24, AT[i][0], 12, SI_TXT, 1);
            si_text(dx + 176, dy + 48 + i * 24, 24, AT[i][1], 13, SI_DIM, 0);
        }
        boton(B_AY_OK, dx + dw - 114, dy + dh - 44, 98, 32, SI_CHECK, "Listo", SIB_ACCENT, 0);
    }
    /* dialogo de exportar (y su progreso) */
    int e; uint32_t hh, tt; const char *ru, *er; montaje_exporta_estado(&e, &hh, &tt, &ru, &er);
    for (int i = B_EX_480; i <= B_EX_CANCELA; i++) BT[i].w = 0;
    if (dlg == 2 || dlg == 3 || e == 1) {                          /* SOMA_626: el 4 es el de sonido */
        int largo = dlg == 2 && e != 1;                          /* SOMA_628: el de opciones es mas alto */
        int dw = iw - 40 < 600 ? iw - 40 : 600, dh = largo ? 300 : 190, dx = R_IMG.x + (iw - dw) / 2, dy = R_IMG.y + (ih - dh) / 2;
        if (dw < 420) dw = 420;
        if (dy < R_VISOR.y + 4) dy = R_VISOR.y + 4;
        fb_fill_rrect_aa(dx, dy, dw, dh, 16, 0xF40F1624u); fb_stroke_rrect_aa(dx, dy, dw, dh, 16, ACC);
        if (e == 1 && montaje_exporta_fase()) {                    /* SOMA_626: primero el sonido; SOMA_630: luego, medir su volumen */
            int f2 = montaje_exporta_fase() == 2;
            si_text(dx + 20, dy + 14, 26, f2 ? "Ajustando el volumen\xe2\x80\xa6" : "Preparando el sonido\xe2\x80\xa6", 17, SI_TXT, 1);
            char l[64]; uint32_t q = 0; l[0] = 0;
            if (f2) { soma_str_put_dec(l, sizeof l, &q, tt ? (uint32_t)((uint64_t)hh * 100u / tt) : 0); soma_str_put(l, sizeof l, &q, " %"); }
            else { soma_str_put_dec(l, sizeof l, &q, hh); soma_str_put(l, sizeof l, &q, " de "); soma_str_put_dec(l, sizeof l, &q, tt); soma_str_put(l, sizeof l, &q, " archivos"); }
            si_meter(dx + 20, dy + 82, dw - 40, 14, tt ? (int)(hh * 100u / tt) : 0, 0, 1);
            si_text(dx + 20, dy + 104, 22, l, 13, SI_TXT, 0);
            boton(B_EX_CANCELA, dx + dw - 128, dy + dh - 48, 108, 32, SI_CLOSE, "Cancelar", SIB_DANGER, 0);
        } else if (e == 1) {
            si_text(dx + 20, dy + 14, 26, "Exportando\xe2\x80\xa6", 17, SI_TXT, 1);
            si_text_fit(dx + 20, dy + 44, 20, ru, dw - 40, 12, SI_DIM, 0);
            int pct = tt ? (int)((uint64_t)hh * 100u / tt) : 0;
            si_meter(dx + 20, dy + 82, dw - 40, 14, pct, 0, 1);
            char l[64]; uint32_t q = 0; l[0] = 0; soma_str_put_dec(l, sizeof l, &q, hh); soma_str_put(l, sizeof l, &q, " de "); soma_str_put_dec(l, sizeof l, &q, tt); soma_str_put(l, sizeof l, &q, " fotogramas  \xc2\xb7  "); soma_str_put_dec(l, sizeof l, &q, (uint32_t)pct); soma_str_put(l, sizeof l, &q, " %");
            si_text(dx + 20, dy + 104, 22, l, 13, SI_TXT, 0);
            boton(B_EX_CANCELA, dx + dw - 128, dy + dh - 48, 108, 32, SI_CLOSE, "Cancelar", SIB_DANGER, 0);
        } else if (e == 2 && dlg == 3) {
            si_icon(SI_CHECK, dx + 36, dy + 34, 28, SI_GREEN);
            si_text(dx + 60, dy + 20, 28, "Listo", 18, SI_TXT, 1);
            si_text_fit(dx + 20, dy + 62, 20, ru, dw - 40, 12, SI_DIM, 0);
            boton(B_EX_ABRIR, dx + 20, dy + dh - 48, 160, 32, SI_PLAY, "Ver el v\xc3\xad" "deo", SIB_ACCENT, 0);
            boton(B_EX_NO, dx + dw - 120, dy + dh - 48, 100, 32, SI_CLOSE, "Cerrar", SIB_NEUTRAL, 0);
        } else {
            si_text(dx + 20, dy + 14, 26, "Exportar a MP4 (H.264 + AAC)", 17, SI_TXT, 1);
            /* SOMA_628: preajustes */
            static const char *const PRE[4] = { "YouTube 1080p", "Shorts 9:16", "Cuadrado", "Ligero 480p" };
            int pxx = dx + 20; for (int i = 0; i < 4; i++) { int cw = si_text_w(PRE[i], 13, 0) + 24; chip_b(B_PR0 + i, pxx, dy + 50, cw, PRE[i], 0, 0); pxx += cw + 6; }
            si_text(dx + 20, dy + 92, 28, "Tama\xc3\xb1o", 13, SI_DIM, 0);
            chip_b(B_EX_480, dx + 130, dy + 92, 70, "480p", ex_fmt == 0, 0); chip_b(B_EX_720, dx + 206, dy + 92, 70, "720p", ex_fmt == 1, 0); chip_b(B_EX_1080, dx + 282, dy + 92, 78, "1080p", ex_fmt == 2, 0);
            { struct mj_proy *pp = P(); char fz[32]; uint32_t z = 0; fz[0] = 0; static const uint32_t LA[3] = { 480, 720, 1080 }, LG[3] = { 854, 1280, 1920 };
              uint32_t ww = pp->h > pp->w ? LA[ex_fmt] : pp->h == pp->w ? LA[ex_fmt] : LG[ex_fmt], hh = pp->h > pp->w ? LG[ex_fmt] : LA[ex_fmt];
              soma_str_put_dec(fz, sizeof fz, &z, ww); soma_str_put(fz, sizeof fz, &z, " \xc3\x97 "); soma_str_put_dec(fz, sizeof fz, &z, hh);
              si_text(dx + 372, dy + 92, 28, fz, 12, SI_FAINT, 0); }
            si_text(dx + 20, dy + 130, 28, "Fotogramas/s", 13, SI_DIM, 0);
            chip_b(B_EX_24, dx + 130, dy + 130, 52, "24", ex_fps == 24, 0); chip_b(B_EX_25, dx + 188, dy + 130, 52, "25", ex_fps == 25, 0); chip_b(B_EX_30, dx + 246, dy + 130, 52, "30", ex_fps == 30, 0);
            si_text(dx + 20, dy + 168, 28, "Calidad", 13, SI_DIM, 0);
            chip_b(B_CAL0, dx + 130, dy + 168, 84, "Normal", !P()->calidad, 0); chip_b(B_CAL1, dx + 220, dy + 168, 72, "Alta", P()->calidad, 0);
            si_text(dx + 302, dy + 168, 28, P()->calidad ? "m\xc3\xa1s detalle, archivo mayor" : "buen equilibrio", 12, SI_FAINT, 0);
            si_text(dx + 20, dy + 206, 28, "Volumen", 13, SI_DIM, 0);      /* SOMA_630 */
            chip_b(B_NORM0, dx + 130, dy + 206, 84, "Tal cual", !P()->normaliza, 0); chip_b(B_NORM1, dx + 220, dy + 206, 104, "Normalizar", P()->normaliza, 0);
            si_text(dx + 334, dy + 206, 28, P()->normaliza ? "parejo, a -16 dBFS" : "como se oye en la vista", 12, SI_FAINT, 0);
            if (e == 3) si_text_fit(dx + 20, dy + dh - 44, 24, er, dw - 300, 12, SI_RED, 0);
            boton(B_EX_NO, dx + dw - 264, dy + dh - 48, 124, 32, SI_CLOSE, "Cancelar", SIB_NEUTRAL, 0);
            boton(B_EX_OK, dx + dw - 132, dy + dh - 48, 112, 32, SI_SHUTTER, "Exportar", SIB_ACCENT, 0);
        }
    }
}
/* SOMA_631: si hay musica y voces a la vez, la pista se parte: la musica arriba y las voces abajo (no se tapan) */
static void mus_fila(const struct mj_proy *p, uint32_t k, int *y, int *h)
{
    int hay_m = 0, hay_v = 0; for (uint32_t i = 0; i < p->nm; i++) { if (p->m[i].voz) hay_v = 1; else hay_m = 1; }
    if (!(hay_m && hay_v)) { *y = R_MUS.y + 3; *h = R_MUS.h - 6; return; }
    int hm = (R_MUS.h - 8) / 2;
    *h = hm; *y = p->m[k].voz ? R_MUS.y + 5 + hm : R_MUS.y + 3;
}
static void dibuja_tl(int x, int y, int w, int h)
{
    R_TL.x = x; R_TL.y = y; R_TL.w = w; R_TL.h = h;
    fb_fill_rrect_aa(x, y, w, h, 12, SI_CARD);
    struct mj_proy *p = P();
    char t[64]; uint32_t q = 0; t[0] = 0; soma_str_put(t, sizeof t, &q, "L\xc3\xadnea de tiempo  \xc2\xb7  "); pon_t(t, sizeof t, &q, mj_total(p));
    si_text(x + 14, y + 6, 26, t, 13, SI_DIM, 1);
    chip_b(B_IMAN, x + w - 184, y + 4, 86, "Im\xc3\xa1n", iman, 0);       /* SOMA_628 */
    { int vg = montaje_voz_grabando(0, 0);                            /* SOMA_630: voz en off */
      boton(B_VOZ, x + w - 290, y + 4, 98, 28, vg ? SI_STOP : SI_MIC, vg ? "Parar" : "Voz", vg ? SIB_DANGER : SIB_GHOST, !vg && !p->n); }
    boton(B_ZMENOS, x + w - 88, y + 5, 34, 26, SI_MINUS, 0, SIB_GHOST, 0);
    boton(B_ZMAS, x + w - 48, y + 5, 34, 26, SI_PLUS, 0, SIB_GHOST, 0);
    R_REGLA.x = x + 8; R_REGLA.y = y + 34; R_REGLA.w = w - 16; R_REGLA.h = 22;
    R_PISTA.x = x + 8; R_PISTA.y = y + 58; R_PISTA.w = w - 16; R_PISTA.h = h - 58 - 12 - 50;
    R_MUS.x = R_PISTA.x; R_MUS.y = R_PISTA.y + R_PISTA.h + 4; R_MUS.w = R_PISTA.w; R_MUS.h = 44;   /* SOMA_626: la pista de musica */
    uint32_t pp = pxps(), tot = mj_total(p);
    int32_t maxs = (int32_t)((uint64_t)tot * pp / 1000u) + 20 - (R_PISTA.w - 20); if (maxs < 0) maxs = 0;
    tl_max = maxs;
    if (tl_scroll > maxs) tl_scroll = maxs;
    if (tl_scroll < 0) tl_scroll = 0;
    fb_set_clip(R_REGLA.x, R_REGLA.y, R_REGLA.w, R_MUS.y + R_MUS.h - R_REGLA.y);
    /* regla: marcas cada 1, 2, 5, 10, 30 o 60 s segun el zoom */
    static const uint32_t PASOS[] = { 1, 2, 5, 10, 30, 60, 120, 300 };
    uint32_t paso = 300; for (unsigned i = 0; i < sizeof PASOS / sizeof *PASOS; i++) if (PASOS[i] * pp >= 70u) { paso = PASOS[i]; break; }
    for (uint32_t s = 0; s <= tot / 1000u + paso; s += paso) {
        int32_t mx = x_de(s * 1000u); if (mx > R_REGLA.x + R_REGLA.w) break;
        fb_fill_rect((uint32_t)mx, (uint32_t)(R_REGLA.y + 12), 1, 10, SI_FAINT);
        char m[16]; uint32_t z = 0; m[0] = 0; soma_str_put_dec(m, sizeof m, &z, s / 60u); soma_str_putc(m, sizeof m, &z, ':'); if (s % 60u < 10u) soma_str_putc(m, sizeof m, &z, '0'); soma_str_put_dec(m, sizeof m, &z, s % 60u);
        si_text(mx + 4, R_REGLA.y, 14, m, 11, SI_FAINT, 0);
    }
    /* clips */
    int th = R_PISTA.h - 8, tw = th * 16 / 9;
    for (uint32_t i = 0; i < p->n; i++) {
        const struct mj_clip *c = &p->c[i];
        uint32_t ent = c->ent, sal = c->sal;
        if (ar_activo && (ar == AR_IZQ || ar == AR_DER) && ar_clip == (int)i) { ent = ar_ent; sal = ar_sal; }
        uint32_t d = c->tipo == MJ_FOTO ? sal : (uint32_t)((uint64_t)(sal - ent) * 100u / mj_vel(c));   /* SOMA_627: con su velocidad */
        int32_t cx = x_de(mj_inicio(p, i)), cw = (int32_t)((uint64_t)d * pp / 1000u);
        if (cx > R_PISTA.x + R_PISTA.w || cx + cw < R_PISTA.x) continue;
        int cy = R_PISTA.y + 4;
        fb_fill_rrect_aa(cx + 1, cy, cw - 2, th, 8, SI_CARD2);
        recorta_en(&R_PISTA, cx + 2, cy, cw - 4, th);                 /* SOMA_947 */
        if (c->tipo != MJ_VIDEO) { for (int32_t tx = cx + 2; tx < cx + cw - 2; tx += tw) miniatura(c->ruta, tx, cy, tw, th); }
        else {                                                        /* SOMA_630: la tira: cada cuadro, el instante del archivo que le toca */
            static const uint32_t PS[] = { 1000, 2000, 5000, 10000, 30000, 60000, 120000, 300000 };
            uint32_t cuadro = (uint32_t)((uint64_t)tw * 1000u / (pp ? pp : 1u) * mj_vel(c) / 100u), paso_s = 300000;
            for (unsigned k = 0; k < sizeof PS / sizeof *PS; k++) if (PS[k] >= cuadro) { paso_s = PS[k]; break; }
            const uint32_t *m0 = 0; uint32_t dd; m0 = montaje_miniatura(c->ruta, &dd);
            for (int32_t tx = cx + 2; tx < cx + cw - 2; tx += tw) {
                if (tx + tw < R_PISTA.x || tx > R_PISTA.x + R_PISTA.w) continue;
                uint32_t src = ent + (uint32_t)((uint64_t)(tx - cx) * 1000u / (pp ? pp : 1u) * mj_vel(c) / 100u);
                src = src / paso_s * paso_s;
                const uint32_t *m = tx == cx + 2 && src <= ent + 999u ? 0 : montaje_miniatura_en(c->ruta, src);
                if (!m) m = tx == cx + 2 ? montaje_miniatura_en(c->ruta, ent / 1000u * 1000u) : 0;
                if (!m) m = m0;
                if (m) fb_blit_scale_suave(tx, cy, tw, th, m, MINI_W, MINI_H, MINI_W);
                else { fb_fill_rect((uint32_t)tx, (uint32_t)cy, (uint32_t)tw, (uint32_t)th, SI_CARD2); si_icon(SI_FILM, tx + tw / 2, cy + th / 2, th / 2, SI_FAINT); }
            }
        }
        fb_fill_rect_alpha(cx + 2, cy + th - 24, cw - 4, 24, 0xB0000000u);
        if (c->tipo == MJ_VIDEO && !c->nosnd) {                       /* SOMA_626: la forma de onda del sonido del clip */
            int wh = th / 3 < 40 ? th / 3 : 40, wy = cy + th - 24 - wh;
            fb_fill_rect_alpha(cx + 2, wy, cw - 4, wh, 0x70000000u);
            uint32_t col = c->mudo ? 0x00808890u : 0x0086EFACu, v = mj_vol_clip(c); if (c->mudo) v = 100;
            int32_t x0 = cx + 2 < R_PISTA.x ? R_PISTA.x : cx + 2, x1 = cx + cw - 2 > R_PISTA.x + R_PISTA.w ? R_PISTA.x + R_PISTA.w : cx + cw - 2;
            for (int32_t xx = x0; xx < x1; xx += 2) {
                uint32_t a = c->ent + (uint32_t)((uint64_t)(xx - cx) * 1000u / pp * mj_vel(c) / 100u), b = c->ent + (uint32_t)((uint64_t)(xx + 2 - cx) * 1000u / pp * mj_vel(c) / 100u);
                int pk = montaje_sonido_pico(c->ruta, a, b);
                if (pk < 0) continue;
                uint32_t hh2 = raiz255((uint32_t)pk * v / 100u) * (uint32_t)wh / 255u; if (hh2 > (uint32_t)wh) hh2 = (uint32_t)wh; if (!hh2) hh2 = 1;
                fb_fill_rect((uint32_t)xx, (uint32_t)(wy + (wh - (int)hh2) / 2), 1, hh2, col);
            }
            if (c->mudo) { fb_fill_rrect_aa(cx + cw - 34, cy + 6, 26, 22, 6, 0xB0000000u); si_icon(SI_SPEAKER_OFF, cx + cw - 21, cy + 17, 14, 0x00FFFFFFu); }
        }
        char l[96]; uint32_t z = 0; l[0] = 0; soma_str_put_dec(l, sizeof l, &z, i + 1); soma_str_put(l, sizeof l, &z, "  "); pon_t(l, sizeof l, &z, d);
        si_text_fit(cx + 8, cy + th - 24, 24, l, cw - 14, 12, 0x00FFFFFFu, 1);
        if (c->titulo[0]) { int bx = cx + (c->tipo == MJ_FOTO && c->kb ? 44 : 8); fb_fill_rrect_aa(bx, cy + 6, 22, 20, 6, 0xD0FFFFFFu); si_text_c(bx, cy + 6, 22, 20, "T", 12, 0x00111111u, 1); }
        if (c->tipo == MJ_FOTO && c->kb) { fb_fill_rrect_aa(cx + 8, cy + 6, 30, 20, 6, 0xB0000000u); si_text_c(cx + 8, cy + 6, 30, 20, "KB", 10, 0x00FFFFFFu, 1); }
        {   /* SOMA_627: filtro y velocidad */
            int bx = cx + 8 + (c->titulo[0] ? 28 : 0) + (c->tipo == MJ_FOTO && c->kb ? 36 : 0);
            if (mj_tiene_color(c)) { const char *ft = c->filtro ? mj_titulo_filtro(c->filtro) : "FX"; int bw = si_text_w(ft, 10, 1) + 12; fb_fill_rrect_aa(bx, cy + 6, bw, 20, 6, 0xC0F472B6u); si_text_c(bx, cy + 6, bw, 20, ft, 10, 0x00FFFFFFu, 1); bx += bw + 4; }
            if (mj_vel(c) != 100u) {
                char vt[12]; uint32_t z = 0; vt[0] = 0; uint32_t v = mj_vel(c);
                soma_str_put_dec(vt, sizeof vt, &z, v / 100u); if (v % 100u) { soma_str_putc(vt, sizeof vt, &z, ','); soma_str_put_dec(vt, sizeof vt, &z, (v % 100u) % 10u ? v % 100u : (v % 100u) / 10u); } soma_str_put(vt, sizeof vt, &z, "\xc3\x97");
                int bw = si_text_w(vt, 10, 1) + 12; fb_fill_rrect_aa(bx, cy + 6, bw, 20, 6, 0xC0F59E0Bu); si_text_c(bx, cy + 6, bw, 20, vt, 10, 0x00111111u, 1);
            }
        }
        fb_set_clip(R_REGLA.x, R_REGLA.y, R_REGLA.w, R_MUS.y + R_MUS.h - R_REGLA.y);
        fb_stroke_rrect_aa(cx + 1, cy, cw - 2, th, 8, (int)i == sel_clip ? ACC : SI_LINE);
        if ((int)i == sel_clip) { fb_stroke_rrect_aa(cx + 2, cy + 1, cw - 4, th - 2, 7, ACC); fb_fill_rrect_aa(cx + 2, cy + th / 2 - 14, 5, 28, 2, ACC); fb_fill_rrect_aa(cx + cw - 7, cy + th / 2 - 14, 5, 28, 2, ACC); }
        if (ar_activo && ar == AR_MOVER && ar_clip == (int)i) fb_fill_rrect_aa(cx + 1, cy, cw - 2, th, 8, 0xB0000000u | (SI_CARD & 0xFFFFFFu));   /* SOMA_950: el que se lleva, apagado en su sitio */
        if (i && c->trans != MJ_T_CORTE) {                  /* la transicion, en la junta */
            static const char *const L[4] = { "", "F", "N", "D" };
            fb_fill_circle(cx, cy + th / 2, 13, si_mix(SI_CARD, ACC, 200)); si_text_c(cx - 13, cy + th / 2 - 13, 26, 26, L[c->trans & 3], 12, 0x00FFFFFFu, 1);
        }
    }
    /* SOMA_628: marcadores (banderitas en la regla y una linea fina por la pista) y la guia del iman */
    for (uint32_t k = 0; k < p->nmarca; k++) {
        int32_t mxk = x_de(p->marca[k]);
        if (mxk < R_REGLA.x || mxk > R_REGLA.x + R_REGLA.w) continue;
        fb_fill_rect_alpha(mxk, R_PISTA.y, 1, R_MUS.y + R_MUS.h - R_PISTA.y, 0x90F59E0Bu);
        fb_fill_rrect_aa(mxk - 1, R_REGLA.y + 2, 10, 9, 2, SI_AMBER); fb_fill_rect((uint32_t)mxk - 1u, (uint32_t)R_REGLA.y + 2u, 2, 20, SI_AMBER);
    }
    if (pegado_ui && ar_activo && ar != AR_CABEZAL) { int32_t gx = x_de(pegado_t); fb_fill_rect((uint32_t)gx, (uint32_t)R_REGLA.y, 1, (uint32_t)(R_MUS.y + R_MUS.h - R_REGLA.y), 0x00FDE047u); }
    /* SOMA_626_MONTAJE_SONIDO: la pista de musica */
    fb_fill_rrect_aa(R_MUS.x, R_MUS.y, R_MUS.w, R_MUS.h, 8, si_mix(SI_CARD, SI_GREEN, 18));
    if (!p->nm) si_text(R_MUS.x + 12, R_MUS.y, R_MUS.h, "M\xc3\xbasica: elige una en la pesta\xc3\xb1" "a M\xc3\xbasica y p\xc3\xb3nla en el cabezal", 12, SI_FAINT, 0);
    for (uint32_t k = 0; k < p->nm; k++) {
        const struct mj_musica *m = &p->m[k];
        uint32_t ini = m->ini, fin = mj_musica_fin(p, k);
        int32_t mx = x_de(ini), mw = (int32_t)((uint64_t)(fin > ini ? fin - ini : 0) * pp / 1000u);
        if (ar_activo && ar == AR_MUSICA && ar_clip == (int)k) mx += ar_x - ar_x0;
        if (mw < 24) mw = 24;
        if (mx > R_MUS.x + R_MUS.w || mx + mw < R_MUS.x) continue;
        int my, mh; mus_fila(p, k, &my, &mh);
        uint32_t tono = m->voz ? 0x0060A5FAu : SI_GREEN;              /* SOMA_630: la voz en off, en azul */
        fb_fill_rrect_aa(mx, my, mw, mh, 8, si_mix(SI_CARD2, tono, 110));
        int32_t a0 = mx + 2 < R_MUS.x ? R_MUS.x : mx + 2, a1 = mx + mw - 2 > R_MUS.x + R_MUS.w ? R_MUS.x + R_MUS.w : mx + mw - 2;
        uint32_t L = m->fuente_ms > m->ent ? m->fuente_ms - m->ent : 0;
        for (int32_t xx = a0; xx < a1; xx += 2) {                 /* forma de onda (con la vuelta del bucle), con su volumen */
            uint64_t tm = (uint64_t)(xx - mx) * 1000u / pp, dt = (uint64_t)2u * 1000u / pp + 1u;
            uint64_t ts = (m->bucle && L) ? tm % L : tm;
            int pk = montaje_sonido_pico(m->ruta, m->ent + (uint32_t)ts, m->ent + (uint32_t)(ts + dt));
            if (pk < 0) continue;
            uint32_t g = mj_gan_mus(p, k, (uint64_t)(ini + (uint32_t)tm) * 48u);
            uint32_t hh2 = raiz255((uint32_t)((uint64_t)pk * g / 32768u)) * (uint32_t)(mh - 8) / 255u; if (hh2 > (uint32_t)(mh - 8)) hh2 = (uint32_t)(mh - 8); if (!hh2) hh2 = 1;
            fb_fill_rect((uint32_t)xx, (uint32_t)(my + (mh - (int)hh2) / 2), 1, hh2, m->voz ? 0x00DBEAFEu : 0x00DCFCE7u);
        }
        const char *nom = m->ruta; for (const char *z = m->ruta; *z; z++) if (*z == '/') nom = z + 1;
        int lw = mw - 8 < 220 ? mw - 8 : 220;
        fb_fill_rect_alpha(mx + 4, my + 3, lw, 18, 0x90000000u);
        if (m->voz) { si_icon(SI_MIC, mx + 14, my + 12, 12, 0x00FFFFFFu); si_text_fit(mx + 24, my + 2, 20, nom, lw - 24, 11, 0x00FFFFFFu, 1); }
        else si_text_fit(mx + 8, my + 2, 20, nom, lw - 8 - (m->bucle ? 18 : 0), 11, 0x00FFFFFFu, 1);
        if (m->bucle) si_icon(SI_LOOP, mx + 4 + lw - 12, my + 12, 12, 0x00FFFFFFu);
        fb_stroke_rrect_aa(mx, my, mw, mh, 8, (int)k == sel_mus ? ACC : si_mix(SI_LINE, tono, 120));
        if ((int)k == sel_mus) fb_stroke_rrect_aa(mx + 1, my + 1, mw - 2, mh - 2, 7, ACC);
    }
    { uint32_t vms; if (montaje_voz_grabando(&vms, 0)) {                /* SOMA_630: lo que se va grabando */
        int32_t vx = x_de(montaje_voz_inicio()), vw = (int32_t)((uint64_t)vms * pp / 1000u); if (vw < 4) vw = 4;
        fb_fill_rrect_aa(vx, R_MUS.y + 3, vw, R_MUS.h - 6, 8, 0xC0DC2626u); si_icon(SI_MIC, vx + 12, R_MUS.y + R_MUS.h / 2, 12, 0x00FFFFFFu); } }
    fb_reset_clip();
    if (!p->n) si_text_c(R_PISTA.x, R_PISTA.y + R_PISTA.h / 2 - 10, R_PISTA.w, 20, "Arrastra aqu\xc3\xad v\xc3\xad" "deos y fotos, de la biblioteca o de Archivos", 13, SI_FAINT, 0);
}
/* SOMA_949: el cabezal, aparte: es lo que mas se mueve */
static void dibuja_cabezal(void)
{
    uint32_t tj; int32_t hx = x_de(montaje_vista_jugando(&tj) ? tj : cabezal);
    if (hx < R_REGLA.x || hx >= R_REGLA.x + R_REGLA.w) return;
    int alto = R_MUS.y + R_MUS.h - R_REGLA.y;
    fb_set_clip(R_REGLA.x, R_REGLA.y, R_REGLA.w, alto);
    if (pegado_ui && ar_activo && ar == AR_CABEZAL) fb_fill_rect((uint32_t)(hx - 2), (uint32_t)R_REGLA.y, 6, (uint32_t)alto, 0x00FDE047u);   /* pegado al iman */
    fb_fill_rect((uint32_t)hx, (uint32_t)R_REGLA.y, 2, (uint32_t)alto, SI_RED);
    fb_fill_rrect_aa(hx - 6, R_REGLA.y, 14, 10, 3, SI_RED);
    fb_reset_clip();
}
/* ---- SOMA_950_MONTAJE_ARRASTRA: lo que se lleva con el raton (de la biblioteca, un clip de sitio, o de fuera) */
static int musica_viene(void) { return ext_en ? ext_mus : ar == AR_BIB && tab == 3; }
static int lleva_algo(void) { return ext_en || (ar_activo && (ar == AR_BIB || ar == AR_MOVER)); }
/* donde caeria: el sitio entre los clips (0..n) o, con musica, 0 y el instante en *t; -1 = ahi no se suelta. En el visor, al final */
static int sitio_en(int32_t mx, int32_t my, int musica, uint32_t *t)
{
    *t = 0;
    if (dentro(&R_VISOR, mx, my) && ar != AR_MOVER) { if (musica) { *t = cabezal; return 0; } return (int)P()->n; }
    if (!dentro(&R_TL, mx, my) && ar != AR_MOVER) return -1;
    if (musica) { *t = pega(t_de(mx), cabezal); return 0; }
    return (int)mj_hueco(P(), t_de(mx));
}
static void dibuja_lleva(void)
{
    R_FANT.w = 0;
    if (!lleva_algo()) return;
    struct mj_proy *p = P(); int32_t mx = ext_en ? ext_x : ar_x, my = ext_en ? ext_y : ar_y; uint32_t t; int mus = musica_viene();
    int k = sitio_en(mx, my, mus, &t);
    if (k >= 0 && !mus && !(ar == AR_MOVER && (k == ar_clip || k == ar_clip + 1))) {       /* la marca: entre que clips entra */
        int32_t gx = p->n ? x_de(k < (int)p->n ? mj_inicio(p, (uint32_t)k) : mj_total(p)) : R_PISTA.x + 10;
        if (gx > R_PISTA.x + R_PISTA.w - 6) gx = R_PISTA.x + R_PISTA.w - 6;
        if (gx < R_PISTA.x + 4) gx = R_PISTA.x + 4;
        fb_stroke_rrect_aa(R_PISTA.x, R_PISTA.y, R_PISTA.w, R_PISTA.h, 8, ACC);
        fb_fill_rrect_aa(gx - 3, R_PISTA.y, 6, R_PISTA.h, 3, 0xFFFFFFFFu); fb_fill_rrect_aa(gx - 2, R_PISTA.y + 1, 4, R_PISTA.h - 2, 2, ACC);
        fb_fill_circle(gx, R_PISTA.y + 2, 9, ACC); si_icon(SI_PLUS, gx, R_PISTA.y + 2, 12, 0x00FFFFFFu);
    } else if (k >= 0 && mus) {                                    /* con musica: en su pista, desde ese instante */
        int32_t gx = x_de(t); fb_stroke_rrect_aa(R_MUS.x, R_MUS.y, R_MUS.w, R_MUS.h, 8, SI_GREEN);
        if (gx >= R_MUS.x && gx < R_MUS.x + R_MUS.w) { fb_fill_rect((uint32_t)gx, (uint32_t)R_REGLA.y, 2, (uint32_t)(R_MUS.y + R_MUS.h - R_REGLA.y), SI_GREEN); fb_fill_rrect_aa(gx, R_MUS.y + 3, 60, R_MUS.h - 6, 6, 0x9022C55Eu); }
    }
    if (ext_en) return;                                             /* la tarjeta la dibuja el escritorio */
    const char *ruta = ar == AR_BIB ? bib[ar_bib].ruta : p->c[ar_clip].ruta, *nombre = ar == AR_BIB ? bib[ar_bib].nombre : 0;
    int fw = 148, fh = 84 + (nombre ? 24 : 0), fx = mx - 40, fy = my - 30;
    if (fx + fw > base_r.x + base_r.w - 4) fx = base_r.x + base_r.w - 4 - fw;
    if (fy + fh > base_r.y + base_r.h - 4) fy = base_r.y + base_r.h - 4 - fh;
    if (fx < base_r.x + 4) fx = base_r.x + 4;
    if (fy < base_r.y + 4) fy = base_r.y + 4;
    fb_fill_rrect_aa(fx, fy, fw, fh, 10, 0xFF000000u | (SI_CARD2 & 0xFFFFFFu));
    if (mus) si_icon(SI_MUSIC, fx + fw / 2, fy + 42, 34, SI_GREEN);
    else { const uint32_t *m = ar == AR_MOVER && p->c[ar_clip].tipo == MJ_VIDEO ? montaje_miniatura_cerca(ruta, p->c[ar_clip].ent) : 0;
           if (m) fb_blit_scale_suave(fx + 4, fy + 4, 140, 78, m, MINI_W, MINI_H, MINI_W); else miniatura(ruta, fx + 4, fy + 4, 140, 78); }
    if (nombre) si_text_fit(fx + 8, fy + 82, 22, nombre, fw - 16, 12, SI_TXT, 0);
    fb_stroke_rrect_aa(fx, fy, fw, fh, 10, k >= 0 ? ACC : SI_LINE); fb_stroke_rrect_aa(fx + 1, fy + 1, fw - 2, fh - 2, 9, k >= 0 ? ACC : SI_LINE);
    R_FANT.x = fx; R_FANT.y = fy; R_FANT.w = fw; R_FANT.h = fh;
}
/* un trozo de la ventana, de la copia */
static void repon(const struct rect *r)
{
    struct rect q = *r;
    if (q.x < base_r.x) { q.w -= base_r.x - q.x; q.x = base_r.x; }
    if (q.y < base_r.y) { q.h -= base_r.y - q.y; q.y = base_r.y; }
    if (q.x + q.w > base_r.x + base_r.w) q.w = base_r.x + base_r.w - q.x;
    if (q.y + q.h > base_r.y + base_r.h) q.h = base_r.y + base_r.h - q.y;
    if (q.w > 0 && q.h > 0) fb_blit(q.x, q.y, base + (size_t)(q.y - base_r.y) * (size_t)base_r.w + (size_t)(q.x - base_r.x), q.w, q.h, base_r.w);
}
static uint32_t firma(void)
{
    int pu, pr; montaje_historia(&pu, &pr);
    uint32_t h = 2166136261u;
    const uint32_t v[] = { ver, montaje_version(), montaje_miniaturas_listas(), montaje_sonido_version(), (uint32_t)pu << 1 | (uint32_t)pr, (uint32_t)fb_tema_puesto(), (uint32_t)nbib };
    for (unsigned i = 0; i < sizeof v / sizeof *v; i++) h = (h ^ v[i]) * 16777619u;
    return h;
}
/* solo la parte que se mueve: vale si todo lo demas es lo de siempre (sin dialogos, sin nada a medio arrastrar...) */
static int solo_mueve(void) { return !dlg && (!ar_activo || ar == AR_CABEZAL || ar == AR_BIB || ar == AR_MOVER) && !montaje_gui_ocupada() && !montaje_voz_grabando(0, 0) && montaje_ia_estado(0, 0, 0, 0) != 1 && !acc_texto_hook; }
static void render_todo(int x, int y, int w, int h);
void montaje_gui_render(uint32_t wx, uint32_t wy, uint32_t ww, uint32_t wh, int focused)
{
    (void)focused; montaje_gui_init();
    int parcial = pide_parcial; pide_parcial = 0;
    struct rect W = { (int)wx, (int)wy, (int)ww, (int)wh };
    if (vista && (vista_seq != montaje_vista_seq() || !vista_seq)) { uint32_t t; uint32_t s = montaje_vista_copia(vista, &t); if (s) vista_seq = s; }
    uint32_t f = firma(); int movil = solo_mueve();
    if (movil && base_ok && base && base_firma == f && base_r.x == W.x && base_r.y == W.y && base_r.w == W.w && base_r.h == W.h) {
        if (parcial) { if (R_FANT.w) repon(&R_FANT); repon(&R_TL); }   /* lo demas ya esta en pantalla */
        else repon(&W);
        struct rect v = R_VISOR; dibuja_visor(v.x, v.y, v.w, v.h);
        dibuja_cabezal(); dibuja_lleva();
        ult_pinta = timer_get_uptime_ms();
        return;
    }
    base_ok = 0;
    for (int i = 0; i < B_N; i++) BT[i].w = 0;
    render_todo(W.x, W.y, W.w, W.h);
    if (movil && recorte_tiene(&W)) {
        size_t nb = (size_t)W.w * (size_t)W.h * 4u;
        if (nb > base_cap) { if (base) kfree(base); base = (uint32_t *)kmalloc(nb); base_cap = base ? nb : 0; }
        if (base && fb_read_rect(W.x, W.y, W.w, W.h, base)) { base_ok = 1; base_r = W; base_firma = f; }
    }
    base_r = W; dibuja_cabezal(); dibuja_lleva();
    ult_pinta = timer_get_uptime_ms();
}
static void render_todo(int x, int y, int w, int h)
{
    fb_fill_rect((uint32_t)x, (uint32_t)y, (uint32_t)w, (uint32_t)h, SI_WIN);
    dibuja_barra(x, y, w);
    int lw = w * 30 / 100; if (lw < 280) lw = 280; if (lw > 420) lw = 420;
    int my = y + TB_H + 10, mh = h - TB_H - 10 - TL_H - 10;
    dibuja_bib(x + 10, my, lw, mh);
    dibuja_visor(x + 10 + lw + 10, my, w - lw - 30, mh);
    dibuja_tl(x + 10, y + h - TL_H - 8, w - 20, TL_H);
}
/* SOMA_949: antes de pintarse sola (el tic, el raton): si lo unico nuevo es la imagen o el cabezal, no se toca lo demas */
void montaje_gui_parcial(void) { pide_parcial = settings_opacity() >= 100; }
/* SOMA_953_A_SALVO: lo que aun no ha guardado el autoguardado (8 s). 0 = guardado o nada que guardar */
int montaje_gui_salva(void) { char u[192]; if (!ini || !P()->n || montaje_version() == ver_guardada || montaje_gui_ocupada()) return 0; ver_guardada = montaje_version(); return montaje_guarda(0, u, sizeof u); }
int montaje_gui_arrastrando(void) { return ar != AR_NADA && ar_activo; }   /* con el boton apretado, moviendo algo suyo */

/* SOMA_950: algo arrastrado desde Archivos o el escritorio (rutas, una por linea) esta encima, en (mx, my): lo que pasaria al
 * soltarlo, o 0. La marca se ve en la linea de tiempo como con lo de la biblioteca */
static void anade_ruta(const char *ruta, const char *nombre, int pos);
static uint32_t ruta_n(const char *d, uint32_t n, uint32_t *i, char *r, uint32_t max)
{
    while (*i < n && d[*i] == '\n') ++*i;
    uint32_t k = 0; int larga = 0;
    for (; *i < n && d[*i] != '\n'; ++*i) { if (k + 1 < max) r[k++] = d[*i]; else larga = 1; }
    r[k] = 0; if (larga) { r[0] = '?'; r[1] = 0; }
    if (r[0] == '/' && r[1] == 'b' && r[2] == 'i' && r[3] == 'g' && r[4] == '/') { uint32_t q = 0; do r[q] = r[q + 4]; while (r[q++]); }   /* las del almacen, con /big */
    return k;
}
void montaje_gui_fuera(void) { if (ext_en) { ext_en = 0; din++; pend_pinta = 1; } }
const char *montaje_gui_encima(const char *d, uint32_t n, int32_t mx, int32_t my)
{
    char r[192]; int clips = 0, mus = 0, proy = 0;
    if (dlg || montaje_gui_ocupada() || montaje_ia_estado(0, 0, 0, 0) == 1) return 0;
    for (uint32_t i = 0; ruta_n(d, n, &i, r, sizeof r); ) switch (montaje_que_es(r)) { case 0: case 1: clips++; break; case 3: mus++; break; case 2: proy++; break; default: return 0; }
    if (clips + mus + proy > 16 || (proy && (proy > 1 || clips || mus)) || !(clips + mus + proy)) return 0;
    ext_en = !proy; ext_mus = mus && !clips; ext_x = mx; ext_y = my; din++;
    return proy ? "Abrir proyecto" : ext_mus ? "Poner de m\xc3\xbasica" : "A\xc3\xb1" "adir al montaje";
}
void montaje_gui_suelta(const char *d, uint32_t n, int32_t mx, int32_t my)
{
    char r[192], e[160]; uint32_t t; ext_en = 0;
    int k = sitio_en(mx, my, 0, &t), hay = (int)P()->n; if (k < 0) k = hay;    /* en cualquier otra parte de la ventana: al final */
    (void)sitio_en(mx, my, 1, &t); if (!dentro(&R_TL, mx, my)) t = cabezal;
    for (uint32_t i = 0; ruta_n(d, n, &i, r, sizeof r); ) {
        const char *nom = r; for (const char *q = r; *q; q++) if (*q == '/') nom = q + 1;
        int que = montaje_que_es(r);
        if (que == 2) { e[0] = 0; if (montaje_abre(r, e, sizeof e) == 0) { sel_clip = -1; dice("Abierto: ", nom); pon_cabezal(0, 0); } else dice(e, 0); }
        else if (que == 3) { int q = mj_musica_pon(P(), r, t, montaje_sonido_dur(r)); if (q < 0) dice("Caben 8 m\xc3\xbasicas", 0); else { sel_mus = q; sel_clip = -1; cambiado(); dice("M\xc3\xbasica puesta: ", nom); } }
        else anade_ruta(r, nom, k++);
    }
    pegado_ui = 0; ver++;
}

/* ---- acciones */
static void anadido(int clip, const char *nombre)
{
    sel_clip = clip; sel_mus = -1; dice("A\xc3\xb1" "adido: ", nombre); pon_cabezal(mj_inicio(P(), (uint32_t)clip), 0);
}
/* SOMA_949: en el acto si ya se sabe cuanto dura; si no, en segundo plano (el tic recoge el final) */
static void anade_ruta(const char *ruta, const char *nombre, int pos)
{
    char e[160]; e[0] = 0;
    int r = montaje_anade_en(ruta, pos, e, sizeof e);
    if (r >= 0) anadido(r, nombre); else if (r == -2) dice("A\xc3\xb1" "adiendo ", nombre); else dice(e, 0);
}
static void musica_en(int b, uint32_t t)
{
    int k = mj_musica_pon(P(), bib[b].ruta, t, montaje_sonido_dur(bib[b].ruta));
    if (k < 0) { dice("Caben 8 m\xc3\xbasicas", 0); return; }
    sel_mus = k; sel_clip = -1; cambiado(); dice("M\xc3\xbasica puesta: ", bib[b].nombre);
}
static void anade_sel(void)
{
    if (sel_bib < 0 || sel_bib >= nbib) return;
    if (tab == 2) {
        char e[160]; e[0] = 0;
        if (montaje_abre(bib[sel_bib].ruta, e, sizeof e) == 0) { sel_clip = -1; dice("Abierto: ", bib[sel_bib].nombre); pon_cabezal(0, 0); }
        else dice(e, 0);
        return;
    }
    if (tab == 3) {                                               /* SOMA_626: la musica, en el cabezal */
        musica_en(sel_bib, cabezal);
        return;
    }
    anade_ruta(bib[sel_bib].ruta, bib[sel_bib].nombre, -1);
}
static void corta(void)
{
    uint32_t rel; int i = mj_clip_en(P(), cabezal, &rel);
    if (i < 0) return;
    if (mj_corta(P(), (uint32_t)i, rel) == 0) { sel_clip = i + 1; cambiado(); dice("Cortado en dos", 0); }
    else dice("Aqu\xc3\xad no se puede cortar (quedar\xc3\xad" "a un trozo de menos de 0,2 s)", 0);
}
static void quita(void)
{
    if (sel_mus >= 0 && sel_mus < (int)P()->nm) { mj_musica_quita(P(), (uint32_t)sel_mus); sel_mus = -1; cambiado(); return; }   /* SOMA_626 */
    if (sel_clip < 0 || sel_clip >= (int)P()->n) return;
    mj_borra(P(), (uint32_t)sel_clip);
    if (sel_clip >= (int)P()->n) sel_clip = (int)P()->n - 1;
    cambiado(); pon_cabezal(cabezal, 0);
}
static void pon_formato(int asp, int fmt, int fps)          /* SOMA_628: horizontal, vertical o cuadrado con su lado corto */
{
    static const uint32_t LA[3] = { 480, 720, 1080 }, LG[3] = { 854, 1280, 1920 };
    struct mj_proy *p = P();
    uint32_t w = asp == 1 ? LA[fmt] : asp == 2 ? LA[fmt] : LG[fmt], h = asp == 1 ? LG[fmt] : LA[fmt];
    if (mj_formato(p, w, h, (uint32_t)fps) == 0) cambiado();
}
static void exporta(void)
{
    struct mj_proy *p = P();
    pon_formato(p->h > p->w ? 1 : p->h == p->w ? 2 : 0, ex_fmt, ex_fps);
    char e[128]; e[0] = 0;
    if (montaje_exporta(0, e, sizeof e) != 0) dice(e, 0); else dlg = 3;
}
static void titulo_abre(void)
{
    if (sel_clip < 0 || sel_clip >= (int)P()->n) return;
    tf_set(&tf, P()->c[sel_clip].titulo); tit_pos = P()->c[sel_clip].tit_pos; dlg = 1; ver++;
}
static void titulo_pon(const char *t)
{
    if (sel_clip < 0 || sel_clip >= (int)P()->n) { dlg = 0; return; }
    mj_titulo(P(), (uint32_t)sel_clip, t, tit_pos); dlg = 0; cambiado();
    pon_cabezal(mj_inicio(P(), (uint32_t)sel_clip) + 800u, 0);
}
/* SOMA_630_MONTAJE_ACABADO: la voz en off: se graba mientras la vista corre desde el cabezal; parar la vista la para */
static uint64_t voz_t0;
static void voz_conmuta(void)
{
    if (montaje_voz_grabando(0, 0)) {
        uint32_t t; if (montaje_vista_jugando(&t)) pon_cabezal(t, 0);
        char m[192]; int k = montaje_voz_termina(m, sizeof m);
        if (k > 0) { dice("Voz en off a\xc3\xb1" "adida", 0); sel_mus = (int)P()->nm - 1; sel_clip = -1; ver++; }
        else dice(k == 0 ? "Grabaci\xc3\xb3n demasiado corta" : m, 0);
        return;
    }
    if (!P()->n) return;
    uint32_t t0 = cabezal; if (t0 + 200u >= mj_total(P())) t0 = 0;
    char e[128]; if (montaje_voz_empieza(t0, e, sizeof e)) { dice("No se puede grabar: ", e); return; }
    voz_t0 = timer_get_uptime_ms(); pon_cabezal(t0, 1); dice("Grabando la voz\xe2\x80\xa6 (R o Espacio para parar)", 0);
}
static void accion(int b)
{
    struct mj_proy *p = P();
    switch (b) {
    case B_NUEVO: mj_nuevo(p, "Mi montaje"); sel_clip = -1; cambiado(); pon_cabezal(0, 0); dice("Proyecto nuevo", 0); break;
    case B_ABRIR: tab = 2; sel_bib = -1; scroll_bib = 0; recarga_bib(); dice("Elige un proyecto en la biblioteca", 0); break;
    case B_GUARDAR: { char u[192]; if (montaje_guarda(0, u, sizeof u) == 0) dice("Guardado en ", u); else dice("No se pudo guardar el proyecto", 0); if (tab == 2) recarga_bib(); break; }
    case B_EXPORTAR: { dlg = 2; uint32_t cor = p->w < p->h ? p->w : p->h; ex_fmt = cor >= 1080 ? 2 : cor >= 720 ? 1 : 0; ex_fps = (int)p->fps; break; }
    /* SOMA_628_MONTAJE_PRO */
    case B_DESHACER: if (montaje_deshacer()) { dice("Deshecho", 0); pon_cabezal(cabezal, 0); } break;
    case B_REHACER: if (montaje_rehacer()) { dice("Rehecho", 0); pon_cabezal(cabezal, 0); } break;
    case B_ASP0: case B_ASP1: case B_ASP2: { uint32_t cor = p->w < p->h ? p->w : p->h; pon_formato(b - B_ASP0, cor >= 1080 ? 2 : cor >= 720 ? 1 : 0, (int)p->fps); pon_cabezal(cabezal, 0); break; }
    case B_PR0: ex_fmt = 2; ex_fps = 30; pon_formato(0, 2, 30); break;
    case B_PR1: ex_fmt = 2; ex_fps = 30; pon_formato(1, 2, 30); break;
    case B_PR2: ex_fmt = 2; ex_fps = 30; pon_formato(2, 2, 30); break;
    case B_PR3: ex_fmt = 0; ex_fps = 30; pon_formato(p->h > p->w ? 1 : p->h == p->w ? 2 : 0, 0, 30); break;
    case B_CAL0: p->calidad = 0; cambiado(); break;
    case B_CAL1: p->calidad = 1; cambiado(); break;
    case B_IMAN: iman ^= 1; dice(iman ? "Im\xc3\xa1n activado" : "Im\xc3\xa1n desactivado", 0); break;
    case B_AYUDA: dlg = 6; break;
    case B_AY_OK: dlg = 0; break;
    case B_AUTO: dlg = 7; break;                                     /* SOMA_629 */
    case B_AU_NO: dlg = 0; break;
    case B_AU_CANCELA: montaje_ia_cancela(); break;
    case B_AU_M0: au_m = 0; break;
    case B_AU_M1: au_m = 1; break;
    case B_AU_OK: {
        static const char *const C[5] = { "", "de hoy", "de ayer", "de esta semana", "de este mes" };
        static const char *const D[4] = { "de 30 segundos", "de un minuto", "de 2 minutos", "" };
        static const char *const F[3] = { "", "vertical", "cuadrado" };
        char fr[200]; uint32_t q = 0; fr[0] = 0;
        soma_str_put(fr, sizeof fr, &q, "haz un montaje con los videos "); soma_str_put(fr, sizeof fr, &q, C[au_c]); soma_str_put(fr, sizeof fr, &q, " ");
        soma_str_put(fr, sizeof fr, &q, D[au_d]); soma_str_put(fr, sizeof fr, &q, " ");
        if (au_e) { soma_str_put(fr, sizeof fr, &q, "estilo "); soma_str_put(fr, sizeof fr, &q, au_e == 1 ? "dinamico" : au_e == 2 ? "tranquilo" : au_e == 3 ? "cine" : au_e == 4 ? "antiguo" : au_e == 5 ? "blanco y negro" : "alegre"); soma_str_put(fr, sizeof fr, &q, " "); }
        soma_str_put(fr, sizeof fr, &q, F[au_f]); soma_str_put(fr, sizeof fr, &q, au_m ? " con musica" : " sin musica");
        char o[200]; if (montaje_ia_lanza(fr, o, sizeof o) == 0) { dlg = 0; sel_clip = -1; sel_mus = -1; } dice(o, 0);
        break; }
    case B_EN0: case B_EN1: case B_EN2: if (sel_clip >= 0 && sel_clip < (int)p->n) { mj_encaje(p, (uint32_t)sel_clip, b - B_EN0); cambiado(); pon_cabezal(cabezal, 0); } break;
    case B_TAB0: case B_TAB1: case B_TAB2: tab = b - B_TAB0; sel_bib = -1; scroll_bib = 0; recarga_bib(); break;
    case B_TAB3: tab = 3; sel_bib = -1; scroll_bib = 0; recarga_bib(); break;          /* SOMA_626 */
    case B_SONIDO: dlg = 4; break;
    case B_SN_MUDO: if (sel_clip >= 0 && sel_clip < (int)p->n) { p->c[sel_clip].mudo ^= 1; cambiado(); } break;
    case B_SN_FI0: case B_SN_FI1: case B_SN_FI2: case B_SN_FI3: case B_SN_FO0: case B_SN_FO1: case B_SN_FO2: case B_SN_FO3: {
        int sal = b >= B_SN_FO0; uint16_t v = FADES[(b - (sal ? B_SN_FO0 : B_SN_FI0)) & 3];
        if (sel_mus >= 0 && sel_mus < (int)p->nm) { if (sal) p->m[sel_mus].fout = v; else p->m[sel_mus].fin = v; cambiado(); }
        else if (sel_clip >= 0 && sel_clip < (int)p->n) { if (sal) p->c[sel_clip].fout = v; else p->c[sel_clip].fin = v; cambiado(); }
        break; }
    case B_SN_BUCLE: if (sel_mus >= 0 && sel_mus < (int)p->nm) { p->m[sel_mus].bucle ^= 1; cambiado(); } break;
    case B_SN_QUITA: if (sel_mus >= 0 && sel_mus < (int)p->nm) { mj_musica_quita(p, (uint32_t)sel_mus); sel_mus = -1; dlg = 0; cambiado(); } break;
    case B_SN_OK: dlg = 0; break;
    case B_AJUSTES: dlg = 5; break;                                  /* SOMA_627 */
    case B_AJ_OK: dlg = 0; break;
    case B_AJ_RESET: if (sel_clip >= 0 && sel_clip < (int)p->n) { mj_filtro(p, (uint32_t)sel_clip, 0); mj_color(p, (uint32_t)sel_clip, 0, 0, 0, 0, 0); if (p->c[sel_clip].tipo == MJ_VIDEO) mj_velocidad(p, (uint32_t)sel_clip, 100); cambiado(); pon_cabezal(cabezal, 0); } break;
    default:
        if (b >= B_AU_C0 && b <= B_AU_C_ULT) au_c = b - B_AU_C0;           /* SOMA_629 */
        if (b >= B_AU_D0 && b <= B_AU_D_ULT) au_d = b - B_AU_D0;
        if (b >= B_AU_E0 && b <= B_AU_E_ULT) au_e = b - B_AU_E0;
        if (b >= B_AU_F0 && b <= B_AU_F_ULT) au_f = b - B_AU_F0;
        if (b >= B_FI0 && b <= B_FI_ULT && sel_clip >= 0 && sel_clip < (int)p->n) { mj_filtro(p, (uint32_t)sel_clip, b - B_FI0); cambiado(); pon_cabezal(cabezal, 0); dice("Filtro: ", mj_titulo_filtro(b - B_FI0)); }
        if (b >= B_VE0 && b <= B_VE_ULT && sel_clip >= 0 && sel_clip < (int)p->n) {
            if (mj_velocidad(p, (uint32_t)sel_clip, VELS[b - B_VE0]) == 0) { cambiado(); pon_cabezal(mj_inicio(p, (uint32_t)sel_clip), 0); }
            else dice("A esa velocidad el clip quedar\xc3\xad" "a demasiado corto", 0);
        }
        break;
    case B_ANADIR: anade_sel(); break;
    case B_PLAY: { uint32_t t; if (montaje_vista_jugando(&t)) { pon_cabezal(t, 0); } else { if (cabezal + 100u >= mj_total(p)) cabezal = 0; montaje_vista_pide(cabezal, 1); } break; }
    case B_CORTAR: corta(); break;
    case B_QUITAR: quita(); break;
    case B_TR0: case B_TR1: case B_TR2: case B_TR3:
        if (sel_clip > 0 && mj_transicion(p, (uint32_t)sel_clip, b - B_TR0, MJ_TRANS_MS) == 0) { cambiado(); pon_cabezal(mj_inicio(p, (uint32_t)sel_clip) > 600u ? mj_inicio(p, (uint32_t)sel_clip) - 600u : 0, 1); }
        break;
    case B_TITULO: titulo_abre(); break;
    case B_TIT_OK: titulo_pon(tbuf); break;
    case B_TIT_QUITA: titulo_pon(""); break;
    case B_TIT_ABAJO: tit_pos = MJ_TIT_ABAJO; break;
    case B_TIT_CENTRO: tit_pos = MJ_TIT_CENTRO; break;
    case B_TIT_BANDA: tit_pos = MJ_TIT_BANDA; break;                  /* SOMA_630_MONTAJE_ACABADO */
    case B_TIT_CRED: tit_pos = MJ_TIT_CREDITOS; break;
    case B_NORM0: p->normaliza = 0; cambiado(); break;
    case B_NORM1: p->normaliza = 1; cambiado(); break;
    case B_VOZ: voz_conmuta(); break;
    case B_ZMENOS: zoom = zoom > 25 ? zoom * 2 / 3 : zoom; break;
    case B_ZMAS: zoom = zoom < 3000 ? zoom * 3 / 2 : zoom; break;
    case B_EX_480: ex_fmt = 0; break; case B_EX_720: ex_fmt = 1; break; case B_EX_1080: ex_fmt = 2; break;
    case B_EX_24: ex_fps = 24; break; case B_EX_25: ex_fps = 25; break; case B_EX_30: ex_fps = 30; break;
    case B_EX_OK: exporta(); break;
    case B_EX_NO: dlg = 0; break;
    case B_EX_CANCELA: montaje_cancela(); dlg = 0; break;
    case B_EX_ABRIR: { int e; uint32_t h, t; const char *r, *er; montaje_exporta_estado(&e, &h, &t, &r, &er); dlg = 0; if (e == 2) gui_open_media(r); break; }
    }
    ver++;
}
int montaje_gui_click(int32_t mx, int32_t my, uint32_t x, uint32_t y, uint32_t w, uint32_t h)
{
    (void)x; (void)y; (void)w; (void)h; montaje_gui_init();
    if (dlg == 1 && tf.w && tf_hit(&tf, mx, my)) { tf_press(&tf, mx, my, keyboard_shift_held()); ver++; return 1; }
    if (dlg == 5) for (int k = 0; k < S_N; k++) if (dentro(&RS[k], mx, my)) { arr_vol = 10 + k; (void)montaje_gui_mouse(mx, my, x, y, w, h, 0, 1, 0); return 1; }   /* SOMA_627 */
    if (dlg == 4 && (dentro(&R_VOL, mx, my) || dentro(&R_ATN, mx, my))) { arr_vol = dentro(&R_VOL, mx, my) ? 1 : 2; (void)montaje_gui_mouse(mx, my, x, y, w, h, 0, 1, 0); return 1; }   /* SOMA_626 */
    for (int i = 1; i < B_N; i++) if (BT[i].w && mx >= BT[i].x && my >= BT[i].y && mx < BT[i].x + BT[i].w && my < BT[i].y + BT[i].h) { accion(i); return 1; }
    int e; uint32_t hh, tt; const char *ru, *er; montaje_exporta_estado(&e, &hh, &tt, &ru, &er);
    if (dlg || e == 1 || montaje_ia_estado(0, 0, 0, 0) == 1) return 1;   /* con un dialogo abierto (o el automatico trabajando), lo de fuera no cuenta */
    if (dentro(&R_LISTA, mx, my)) {
        int f = (my - R_LISTA.y + scroll_bib) / FILA_H;
        if (f >= 0 && f < nbib) {
            uint64_t ahora = timer_get_uptime_ms();
            if (f == ult_fila && ahora - ult_clic < 450u) { sel_bib = f; anade_sel(); ult_fila = -1; }
            else { sel_bib = f; ult_fila = f; ult_clic = ahora; if (tab != 2) { ar = AR_BIB; ar_bib = f; ar_clip = -1; ar_activo = 0; ar_x0 = ar_x = mx; ar_y0 = ar_y = my; } }   /* SOMA_950 */
            ver++;
        }
        return 1;
    }
    if (dentro(&R_MUS, mx, my)) {                                 /* SOMA_626: una musica: elegirla y arrastrarla */
        struct mj_proy *p = P(); uint32_t pp = pxps();
        ar = AR_CABEZAL; ar_clip = -1; ar_activo = 0; ar_x0 = ar_x = mx;
        for (uint32_t k = 0; k < p->nm; k++) {
            int32_t a = x_de(p->m[k].ini), wdt = (int32_t)((uint64_t)(mj_musica_fin(p, k) > p->m[k].ini ? mj_musica_fin(p, k) - p->m[k].ini : 0) * pp / 1000u); if (wdt < 24) wdt = 24;
            int fy, fh; mus_fila(p, k, &fy, &fh);
            if (mx >= a && mx < a + wdt && my >= fy - 2 && my < fy + fh + 2) { ar = AR_MUSICA; ar_clip = (int)k; }
        }
        if (ar == AR_MUSICA) { sel_mus = ar_clip; sel_clip = -1; } else { sel_mus = -1; pon_cabezal(t_de(mx), 0); }
        ver++; return 1;
    }
    if (dentro(&R_PISTA, mx, my) || dentro(&R_REGLA, mx, my)) {
        sel_mus = -1;
        struct mj_proy *p = P(); uint32_t pp = pxps();
        ar = AR_CABEZAL; ar_clip = -1; ar_activo = 0; ar_x0 = ar_x = mx; ar_y0 = ar_y = my;
        if (dentro(&R_PISTA, mx, my)) for (uint32_t i = 0; i < p->n; i++) {
            int32_t cx = x_de(mj_inicio(p, i)), cw = (int32_t)((uint64_t)mj_dur_clip(&p->c[i]) * pp / 1000u);
            if (mx < cx || mx >= cx + cw) continue;
            ar_clip = (int)i; ar_ent = p->c[i].ent; ar_sal = p->c[i].sal;
            ar = (mx < cx + 8 && cw > 30) ? AR_IZQ : (mx >= cx + cw - 8 && cw > 30) ? AR_DER : AR_MOVER;
            if (p->c[i].tipo == MJ_FOTO && ar == AR_IZQ) ar = AR_MOVER;
        }
        if (ar_clip >= 0) sel_clip = ar_clip;
        uint32_t t; if (montaje_vista_jugando(&t)) montaje_vista_pide(t, 0);
        if (ar == AR_CABEZAL || ar == AR_MOVER) pon_cabezal(t_de(mx), 0);
        ver++;
        return 1;
    }
    return 1;
}
int montaje_gui_mouse(int32_t mx, int32_t my, uint32_t x, uint32_t y, uint32_t w, uint32_t h, int wheel, int held, int rclick)
{
    (void)x; (void)y; (void)w; (void)h; (void)rclick; montaje_gui_init();
    int r = 0;
    if (dlg == 1 && tf.dragging) { if (tf_drag(&tf, mx, my, held)) { ver++; r = 1; } }
    if (arr_vol >= 10) {                                          /* SOMA_627: deslizadores de color */
        struct mj_proy *p = P(); int k = arr_vol - 10; const struct rect *R = &RS[k];
        if (R->w > 0 && sel_clip >= 0 && sel_clip < (int)p->n) {
            int mn0 = k == S_VINETA ? 0 : -100;
            int32_t d = mx - R->x; if (d < 0) d = 0; if (d > R->w) d = R->w;
            int v = mn0 + (int)((int64_t)d * (100 - mn0) / R->w); if (v > -4 && v < 4 && mn0 < 0) v = 0;
            struct mj_clip *c = &p->c[sel_clip]; int a[S_N] = { c->brillo, c->contraste, c->satur, c->temp, c->vineta }; a[k] = v;
            if (mj_color(p, (uint32_t)sel_clip, a[0], a[1], a[2], a[3], a[4]) == 0) { montaje_tocado(); montaje_vista_pide(cabezal, 0); }
            ver++; r = 1;
        }
        if (!held) { arr_vol = 0; cambiado(); }
        return r;
    }
    if (arr_vol) {                                                /* SOMA_626: deslizadores de volumen y de bajar la musica */
        struct mj_proy *p = P(); const struct rect *R = arr_vol == 1 ? &R_VOL : &R_ATN;
        if (R->w > 0) {
            int32_t d = mx - R->x; if (d < 0) d = 0; if (d > R->w) d = R->w;
            uint32_t v = (uint32_t)((uint64_t)d * (arr_vol == 1 ? 200u : 100u) / (uint32_t)R->w);
            if (arr_vol == 1) { if (v > 95 && v < 105) v = 100; v = (v + 2) / 5 * 5; }
            else { if (v < 1) v = 1; }
            if (arr_vol == 2) p->atenua = (uint16_t)v;
            else if (sel_mus >= 0 && sel_mus < (int)p->nm) p->m[sel_mus].vol = (uint16_t)(v ? v : 1);
            else if (sel_clip >= 0 && sel_clip < (int)p->n) mj_volumen(p, (uint32_t)sel_clip, v);
            ver++; r = 1;
        }
        if (!held) { arr_vol = 0; cambiado(); }
        return r;
    }
    if (wheel) {
        if (dentro(&R_LISTA, mx, my)) { scroll_bib -= rueda_px(wheel, FILA_H); /* SOMA_928_RUEDA_UNICA (la linea de tiempo, horizontal, como estaba) */ r = 1; }
        else if (dentro(&R_TL, mx, my)) {
            if (keyboard_ctrl_held()) { if (wheel > 0) zoom = zoom < 3000 ? zoom * 3 / 2 : zoom; else zoom = zoom > 25 ? zoom * 2 / 3 : zoom; }   /* SOMA_949: hacia arriba acerca, como en el navegador y Documentos */
            else tl_scroll -= rueda_px(wheel, 90);                          /* SOMA_949: hacia abajo avanza, como en todas las listas (928) */
            r = 1;
        }
        if (r) ver++;
    }
    if (ar && held) {
        if (ar_activo && ar_x == mx && ar_y == my && !r) return 0;   /* SOMA_950: sin moverse no hay nada que pintar */
        ar_x = mx; ar_y = my;
        if (!ar_activo && (ar_x - ar_x0 > 5 || ar_x0 - ar_x > 5 || (ar == AR_BIB && (ar_y - ar_y0 > 5 || ar_y0 - ar_y > 5)))) { ar_activo = 1; ver++; if (ar == AR_BIB) ult_fila = -1; }
        if (ar_activo && ar == AR_BIB && (ar_bib < 0 || ar_bib >= nbib)) { ar = AR_NADA; ar_activo = 0; return 1; }
        if (ar_activo) {
            struct mj_proy *p = P();
            int64_t dms = (int64_t)(ar_x - ar_x0) * 1000 / (int64_t)pxps();
            if (ar == AR_CABEZAL) pon_cabezal(pega(t_de(mx), 0xFFFFFFFFu), 0);   /* SOMA_628: con imán */
            else if (ar == AR_MUSICA && ar_clip < (int)p->nm) {         /* SOMA_628: la musica se pega por el principio */
                int64_t ni = (int64_t)p->m[ar_clip].ini + (int64_t)(mx - ar_x0) * 1000 / (int64_t)pxps(); if (ni < 0) ni = 0;
                uint32_t pg = pega((uint32_t)ni, cabezal); ar_x = ar_x0 + (int32_t)(((int64_t)pg - (int64_t)p->m[ar_clip].ini) * (int64_t)pxps() / 1000);
            }
            else if (ar_clip >= 0 && ar_clip < (int)p->n) {
                const struct mj_clip *c = &p->c[ar_clip];
                if (c->tipo == MJ_VIDEO) dms = dms * (int64_t)mj_vel(c) / 100;     /* SOMA_627: del montaje al archivo */
                if (ar == AR_DER && iman) {                            /* SOMA_628: el final del clip se pega al cabezal o a un marcador */
                    uint32_t ini = mj_inicio(p, (uint32_t)ar_clip), fin = ini + mj_dur_clip(c);
                    int64_t nf = (int64_t)fin + (int64_t)(ar_x - ar_x0) * 1000 / (int64_t)pxps(); if (nf < ini) nf = ini;
                    int pg = 0; uint32_t radio = (uint32_t)(10u * 1000u / pxps()); uint32_t v = mj_iman(p, (uint32_t)nf, radio, cabezal, &pg);
                    if (pg && v != fin && v > ini) { pegado_ui = 1; pegado_t = v; dms = ((int64_t)v - (int64_t)fin) * (c->tipo == MJ_VIDEO ? (int64_t)mj_vel(c) : 100) / 100; } else pegado_ui = 0;
                }
                if (ar == AR_IZQ) { int64_t v = (int64_t)c->ent + dms; if (v < 0) v = 0; if (v > (int64_t)c->sal - MJ_MIN_MS) v = (int64_t)c->sal - MJ_MIN_MS; ar_ent = (uint32_t)v; ar_sal = c->sal; }
                else if (ar == AR_DER) {
                    int64_t v = (int64_t)c->sal + dms;
                    if (c->tipo == MJ_FOTO) { if (v < 500) v = 500; if (v > MJ_FOTO_MAX) v = MJ_FOTO_MAX; }
                    else { if (v < (int64_t)c->ent + MJ_MIN_MS) v = (int64_t)c->ent + MJ_MIN_MS; if (c->fuente_ms && v > (int64_t)c->fuente_ms) v = c->fuente_ms; }
                    ar_ent = c->ent; ar_sal = (uint32_t)v;
                }
            }
            if (ar == AR_BIB || ar == AR_MOVER) din++;            /* SOMA_950: lo que se lleva va encima de la copia */
            else if (ar != AR_CABEZAL) ver++;                     /* SOMA_949: el cabezal no cambia lo demas (pon_cabezal ya lo cuenta) */
            r = 1;
        }
    } else if (ar && !held) {                                        /* se suelta */
        struct mj_proy *p = P();
        if (ar == AR_BIB) {                                          /* SOMA_950: soltar algo de la biblioteca */
            uint32_t t; int k = ar_activo ? sitio_en(mx, my, tab == 3, &t) : -1, b = ar_bib; ar = AR_NADA; ar_activo = 0; ar_bib = -1; pegado_ui = 0; ver++;
            if (k >= 0 && b >= 0 && b < nbib) {
                if (tab == 3) musica_en(b, t); else anade_ruta(bib[b].ruta, bib[b].nombre, k);
            }
            return 1;
        }
        if (ar_activo && ar_clip >= 0 && (ar == AR_MUSICA || ar_clip < (int)p->n)) {
            if (ar == AR_IZQ || ar == AR_DER) {
                if (mj_recorta(p, (uint32_t)ar_clip, ar_ent, ar_sal) == 0) { cambiado(); pon_cabezal(ar == AR_IZQ ? mj_inicio(p, (uint32_t)ar_clip) : mj_inicio(p, (uint32_t)ar_clip) + mj_dur_clip(&p->c[ar_clip]) - 1u, 0); }
            } else if (ar == AR_MUSICA && ar_clip < (int)p->nm) {      /* SOMA_626 */
                int64_t ni = (int64_t)p->m[ar_clip].ini + (int64_t)(ar_x - ar_x0) * 1000 / (int64_t)pxps(); if (ni < 0) ni = 0;   /* SOMA_628: ar_x ya lleva el imán */
                if (mj_musica_ajusta(p, (uint32_t)ar_clip, (uint32_t)ni, p->m[ar_clip].ent, p->m[ar_clip].dur) == 0) cambiado();
            } else if (ar == AR_MOVER) {
                uint32_t dest = mj_hueco(p, t_de(mx));
                if (dest > (uint32_t)ar_clip) dest--;
                if (dest >= p->n) dest = p->n - 1;
                if (dest != (uint32_t)ar_clip && mj_mueve(p, (uint32_t)ar_clip, dest) == 0) { sel_clip = (int)dest; cambiado(); pon_cabezal(mj_inicio(p, dest), 0); }
            }
        }
        ar = AR_NADA; ar_activo = 0; pegado_ui = 0; ver++; r = 1;
        return r;
    }
    /* SOMA_949: el raton llega cientos de veces por segundo; la pantalla cambia 60: se pinta con el tic lo que falte */
    if (r && timer_get_uptime_ms() - ult_pinta < 14u) { pend_pinta = 1; r = 0; }
    return r;
}
int montaje_gui_key(char ch)
{
    int c = (uint8_t)ch, ctrl = keyboard_ctrl_held(), shift = keyboard_shift_held();
    montaje_gui_init(); ver++;
    struct mj_proy *p = P();
    if (dlg == 1) {
        int r = tf_key(&tf, ch, ctrl, shift);
        if (r == TF_ENTER) titulo_pon(tbuf);
        else if (r == TF_ESC || c == 27) dlg = 0;
        return 1;
    }
    if (dlg) { if (c == 27) { dlg = 0; return 1; } if (c == 13 && dlg == 2) { exporta(); return 1; } return 1; }
    if (c == 27 && ar && ar_activo) { ar = AR_NADA; ar_activo = 0; ar_bib = -1; pegado_ui = 0; return 1; }   /* SOMA_950: Esc: se deja como estaba */
    if (c == 27) { if (sel_clip >= 0 || sel_mus >= 0) { sel_clip = -1; sel_mus = -1; return 1; } return 0; }
    if (ctrl && (c == 'z' || c == 'Z' || c == 26)) { accion(shift ? B_REHACER : B_DESHACER); return 1; }   /* SOMA_628 */
    if (ctrl && (c == 'y' || c == 'Y' || c == 25)) { accion(B_REHACER); return 1; }
    if (ctrl && (c == 's' || c == 'S' || c == 19)) { accion(B_GUARDAR); return 1; }
    if (ctrl && (c == 'e' || c == 'E' || c == 5) && p->n) { accion(B_EXPORTAR); return 1; }
    if (ctrl) return 1;
    uint32_t paso = shift ? 1000u : 1000u / (p->fps ? p->fps : 30u);
    switch (c) {
    case ' ': accion(B_PLAY); jkl = 0; break;
    /* SOMA_628: J/K/L, bordes, marcadores, imán, ayuda */
    case 'k': case 'K': { uint32_t t; if (montaje_vista_jugando(&t)) pon_cabezal(t, 0); jkl = 0; break; }
    case 'l': case 'L': { uint32_t t; if (!montaje_vista_jugando(&t)) { if (cabezal + 100u >= mj_total(p)) cabezal = 0; montaje_vista_pide(cabezal, 1); jkl = 1; }
                          else { jkl = jkl >= 4 ? 4 : jkl ? jkl * 2 : 2; montaje_vista_rapido(jkl); dice(jkl == 2 ? "2\xc3\x97" : "4\xc3\x97", 0); } break; }
    case 'j': case 'J': { uint32_t t; int jg = montaje_vista_jugando(&t); uint32_t b0 = jg ? t : cabezal; b0 = b0 > 2000u ? b0 - 2000u : 0; pon_cabezal(b0, jg); jkl = jg; break; }
    case 16: { uint32_t o; if (mj_borde_sig(p, cabezal, -1, &o)) pon_cabezal(o, 0); break; }
    case 14: { uint32_t o; if (mj_borde_sig(p, cabezal, 1, &o)) pon_cabezal(o, 0); break; }
    case 'b': case 'B': { int r2 = mj_marca(p, cabezal); if (r2 >= 0) { cambiado(); dice(r2 ? "Marcador puesto" : "Marcador quitado", 0); } else dice("Caben 32 marcadores", 0); break; }
    case '[': { uint32_t o; if (mj_marca_sig(p, cabezal, -1, &o)) pon_cabezal(o, 0); break; }
    case ']': { uint32_t o; if (mj_marca_sig(p, cabezal, 1, &o)) pon_cabezal(o, 0); break; }
    case 'n': case 'N': accion(B_IMAN); break;
    case 'r': case 'R': voz_conmuta(); break;                         /* SOMA_630 */
    case '?': accion(B_AYUDA); break;
    case 's': case 'S': corta(); break;
    case 't': case 'T': titulo_abre(); break;
    case 'a': case 'A': { if (sel_clip < 0 || sel_clip >= (int)p->n) { uint32_t rel; sel_clip = mj_clip_en(p, cabezal, &rel); sel_mus = -1; } if (sel_clip >= 0) dlg = 5; break; }   /* SOMA_627 */
    case 'v': case 'V': case 'm': case 'M': {                       /* SOMA_626: V sonido del clip del cabezal; M silenciarlo */
        if (sel_mus < 0 && (sel_clip < 0 || sel_clip >= (int)p->n)) { uint32_t rel; sel_clip = mj_clip_en(p, cabezal, &rel); }
        if (c == 'v' || c == 'V') { if (sel_mus >= 0 || (sel_clip >= 0 && p->c[sel_clip].tipo == MJ_VIDEO)) dlg = 4; }
        else if (sel_clip >= 0 && sel_clip < (int)p->n && p->c[sel_clip].tipo == MJ_VIDEO) { p->c[sel_clip].mudo ^= 1; cambiado(); dice(p->c[sel_clip].mudo ? "Clip silenciado" : "Clip con sonido", 0); }
        break; }
    case 4: case 127: case 8: quita(); break;
    case 2: pon_cabezal(cabezal > paso ? cabezal - paso : 0, 0); break;
    case 6: pon_cabezal(cabezal + paso, 0); break;
    case 1: pon_cabezal(0, 0); tl_scroll = 0; break;
    case 5: pon_cabezal(mj_total(p) ? mj_total(p) - 1 : 0, 0); break;
    case 13: if (sel_bib >= 0) anade_sel(); break;
    }
    return 1;
}
int montaje_gui_tick(void)
{
    montaje_gui_init();
    int r = 0;
    uint32_t pv = montaje_version();
    if (pv != ult_proy_ver) { ult_proy_ver = pv; if (sel_clip >= (int)P()->n) sel_clip = (int)P()->n - 1; montaje_vista_pide(cabezal, 0); r = 1; }
    ult_tic = timer_get_uptime_ms();
    if (lleva_algo() && ult_tic - ult_corre >= 30u) {              /* SOMA_950: junto a un borde de la pista, la linea de tiempo corre */
        int32_t mx = ext_en ? ext_x : ar_x, my = ext_en ? ext_y : ar_y, d = 0; ult_corre = ult_tic;
        if (dentro(&R_TL, mx, my)) { if (mx > R_PISTA.x + R_PISTA.w - 36) d = 16; else if (mx < R_PISTA.x + 36) d = -16; }
        int32_t s = tl_scroll + d; if (s > tl_max) s = tl_max; if (s < 0) s = 0;
        if (s != tl_scroll) { tl_scroll = s; ver++; r = 1; }
    }
    if (!mini_puesta && montaje_vista_pendiente() > 150u) r = 1;   /* el fotograma tarda: la miniatura mientras */
    if (pend_pinta) { pend_pinta = 0; r = 1; }                     /* SOMA_949: el raton pidio pintar hace nada */
    { int cl; char m[160]; while (montaje_anade_fin(&cl, m, sizeof m)) { if (cl >= 0 && cl < (int)P()->n) anadido(cl, m); else dice(m, 0); r = 1; } }
    uint32_t ml = montaje_miniaturas_listas(); if (ml != ult_mini) { ult_mini = ml; r = 1; }
    uint32_t vs = montaje_vista_seq(); if (vs != ult_vista_seq) { ult_vista_seq = vs; r = 1; }
    uint32_t t; if (montaje_vista_jugando(&t)) { uint32_t tot = mj_total(P()); cabezal = tot && t >= tot ? tot - 1 : t;
        /* SOMA_949: con el zoom puesto, la linea de tiempo sigue al cabezal (antes se salia de la vista y seguia solo) */
        if (!ar && R_PISTA.w > 100) { int32_t hx = x_de(cabezal); if (hx > R_PISTA.x + R_PISTA.w - 24 || hx < R_PISTA.x) { tl_scroll += hx - R_PISTA.x - R_PISTA.w / 8; ver++; r = 1; } }
        if (r || timer_get_uptime_ms() - ult_pinta >= 66u) r = 1; }   /* SOMA_949: el cabezal, con cada fotograma */
    if (montaje_gui_ocupada()) {                                      /* SOMA_631: exportando, se repinta solo cuando avanza (no en cada vuelta) */
        static uint32_t ult_h, ult_f; int e; uint32_t h, tt; const char *ru, *er; montaje_exporta_estado(&e, &h, &tt, &ru, &er);
        uint32_t f = (uint32_t)montaje_exporta_fase(); uint32_t paso = tt > 200u ? tt / 200u : 1u;
        if (h / paso != ult_h || f != ult_f) { ult_h = h / paso; ult_f = f; r = 1; }
    }
    if (montaje_voz_grabando(0, 0)) {                                 /* SOMA_630: se repinta; si la vista se para (Espacio, final), para la voz */
        r = 1; uint32_t tv;
        if (timer_get_uptime_ms() - voz_t0 > 1500u && !montaje_vista_jugando(&tv)) voz_conmuta();
    }
    { static int eant; int e; uint32_t h, tt; const char *ru, *er; montaje_exporta_estado(&e, &h, &tt, &ru, &er);
      if (e != eant) { if (eant == 1 && e == 2) { dlg = 3; dice("Exportado: ", ru); if (tab == 0) recarga_bib(); } else if (eant == 1 && e == 3) { dlg = 2; } eant = e; r = 1; } }
    if (!nbib && timer_get_uptime_ms() - bib_t > 4000u) { recarga_bib(); r = 1; }
    if (msg[0] && timer_get_uptime_ms() - msg_t > 6000u && timer_get_uptime_ms() - msg_t < 6300u) r = 1;
    {   /* SOMA_629: el montaje automatico: mientras trabaja se repinta; al acabar, su frase */
        const char *res; int ae = montaje_ia_estado(0, 0, 0, &res);
        if (ae == 1) r = 1;
        if (ae != au_ant) { if (au_ant == 1 && (ae == 2 || ae == 3)) { dice(res, 0); sel_clip = -1; pon_cabezal(0, 0); if (ae == 3) dlg = 7; } au_ant = ae; r = 1; }
    }
    /* SOMA_628: autoguardado: 8 s despues del ultimo cambio, si hay algo que guardar y no se esta exportando */
    if (pv != (uint32_t)guardado_ver) { guardado_ver = pv; ult_cambio = timer_get_uptime_ms(); }
    if (pv != ver_guardada && P()->n && ult_cambio && timer_get_uptime_ms() - ult_cambio > 8000u && !montaje_gui_ocupada() && !ar && !arr_vol) {
        char u[192]; ver_guardada = pv;
        if (montaje_guarda(0, u, sizeof u) == 0) { dice("Guardado autom\xc3\xa1ticamente", 0); r = 1; }
    }
    return r;
}
#else
void montaje_gui_init(void) {}
void montaje_gui_render(uint32_t x, uint32_t y, uint32_t w, uint32_t h, int focused)
{ (void)focused; fb_fill_rect(x, y, w, h, SI_WIN); si_text_c((int32_t)x, (int32_t)(y + h / 2 - 12), (int32_t)w, 24, "Montaje necesita un PC x86_64", 15, SI_DIM, 1); }
int  montaje_gui_click(int32_t mx, int32_t my, uint32_t x, uint32_t y, uint32_t w, uint32_t h) { (void)mx; (void)my; (void)x; (void)y; (void)w; (void)h; return 1; }
int  montaje_gui_key(char c) { return c == 27 ? 0 : 1; }
int  montaje_gui_mouse(int32_t mx, int32_t my, uint32_t x, uint32_t y, uint32_t w, uint32_t h, int wheel, int held, int rclick) { (void)mx; (void)my; (void)x; (void)y; (void)w; (void)h; (void)wheel; (void)held; (void)rclick; return 0; }
int  montaje_gui_tick(void) { return 0; }
uint32_t montaje_gui_version(void) { return 1; }
int  montaje_gui_ocupada(void) { return 0; }
int  montaje_gui_clip_op(int op) { (void)op; return 0; }
void montaje_gui_cierra(void) {}
void montaje_gui_parcial(void) {}
int montaje_gui_arrastrando(void) { return 0; }
int montaje_gui_salva(void) { return 0; }
void montaje_gui_fuera(void) {}
const char *montaje_gui_encima(const char *d, uint32_t n, int32_t mx, int32_t my) { (void)d; (void)n; (void)mx; (void)my; return 0; }
void montaje_gui_suelta(const char *d, uint32_t n, int32_t mx, int32_t my) { (void)d; (void)n; (void)mx; (void)my; }
#endif
