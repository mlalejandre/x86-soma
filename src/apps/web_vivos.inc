/* SOMA_1113_TROZOS (incluido en web_page.c): lo que se mueve solo en una pagina quieta (una imagen animada, un marco con un anuncio) se repinta en su sitio y nada mas.
 * Antes, cada cuadro de un GIF de 116 puntos repintaba la ventana entera: en idealo.es, cuatro GIF, diez veces por segundo a 35-90 ms cada una mientras la pagina
 * estuviese abierta. Al pintar se apunta donde ha salido cada uno (viv: su caja, ya recortada, en puntos del documento); al cambiar se marca, y wp_trozos pinta lo marcado
 * que este a la vista, con la pagina entera pero recortada a su caja: lo de encima y lo de debajo salen igual que si se pintara todo.
 * Lo que no se sabe donde cae (dentro de una transformacion o de un filtro, la vineta de una lista, el fondo de la pagina), o lo que tiene encima un backdrop-filter (que
 * mira los puntos de alrededor), repinta la ventana como siempre: cambia anim_todo, que entra en la clave de repintado (websvc.c). */
#include "../drivers/fb.h"
#define VIV_N ((int)(sizeof ((struct wpage *)0)->viv / sizeof ((struct wpage *)0)->viv[0]))
static void vivo_apunta(struct wpage *p, uint32_t id)
{
    if (!p->viv_toma || !p->lay) return;
    int r[4], raro = !wl_vivo(r);
    if (!raro) { if (r[0] >= r[2] || r[1] >= r[3]) return; r[0] += p->lay->scroll_x; r[2] += p->lay->scroll_x; r[1] += p->lay->scroll_y; r[3] += p->lay->scroll_y; } else r[0] = r[1] = r[2] = r[3] = 0;
    for (int i = 0; i < p->nviv; i++) { struct wp_vivo *v = &p->viv[i]; if (v->id == id && v->raro == raro && v->capa == (uint8_t)p->lay->capa && v->x0 <= r[0] && v->y0 <= r[1] && v->x1 >= r[2] && v->y1 >= r[3]) return; }
    if (p->nviv >= VIV_N) { p->viv_mas = 1; return; }
    struct wp_vivo *v = &p->viv[p->nviv++]; memset(v, 0, sizeof *v); v->id = id; v->x0 = r[0]; v->y0 = r[1]; v->x1 = r[2]; v->y1 = r[3]; v->raro = (uint8_t)raro; v->capa = (uint8_t)p->lay->capa;
}
/* ha cambiado: si no esta apuntado en ningun sitio es que no se ha pintado, y no hay nada que hacer */
static void vivo_cambia(struct wpage *p, uint32_t id)
{
    if (!p->viv_on) return;
    int hay = 0, todo = 0; for (int i = 0; i < p->nviv; i++) if (p->viv[i].id == id) { hay = 1; if (p->viv[i].raro) todo = 1; else p->viv[i].sucio = 1; }
    if (todo || (!hay && p->viv_mas) || (hay && p->lay && p->lay->con_bdf)) p->anim_todo++;
}
/* cae en lo que se ve, o a un paso? (sin nada pintado aun, no) */
static int vivo_cerca(const struct wpage *p, uint32_t id)
{
    if (p->viv_mas) return 1;
    for (int i = 0; i < p->nviv; i++) { const struct wp_vivo *v = &p->viv[i]; if (v->id == id && (v->raro || (v->y0 < p->sy + p->vh + 200 && v->y1 > p->sy - 200))) return 1; }
    return 0;
}
/* 0: se va a pintar todo de nuevo; 1: se pinta una tira que faltaba; -1: ya esta (lo de fuera de aqui, un PDF o una captura, no se apunta) */
static struct wpage *s_viv_p;
void wp_vivos(struct wpage *p, int que)
{
    p->viv_toma = que >= 0; s_viv_p = que >= 0 ? p : 0;
    if (!que) { p->viv_on = 1; p->nviv = 0; p->viv_mas = 0; if (p->lay) p->lay->con_bdf = 0; }
}
/* tras pintar todo en dos capas (web_layout.h, capa): si han valido, lo que solo esta en la de arriba no se sabe repintar suelto; si no, lo que hay es la de arriba */
void wp_vivos_capas(struct wpage *p, int valen)
{
    int k = 0;
    for (int i = 0; i < p->nviv; i++) {
        struct wp_vivo v = p->viv[i]; if (!valen) { if (v.capa == 1) continue; v.capa = 0; p->viv[k++] = v; continue; }
        if (v.capa == 2) { int ya = 0; for (int j = 0; j < p->nviv && !ya; j++) { const struct wp_vivo *o = &p->viv[j]; ya = o != &p->viv[i] && o->capa == 1 && o->id == v.id && o->raro == v.raro && o->x0 < v.x1 && o->x1 > v.x0 && o->y0 < v.y1 && o->y1 > v.y0; }
            if (ya) continue;
            v.raro = 1; }
        p->viv[k++] = v;
    }
    p->nviv = k;
}
/* pinta lo que ha cambiado y se ve. La superficie es un anillo (web_anillo.h) con las filas [lo, lo + n) del documento; exacta: es la vista tal cual, con sus fijos; capas:
 * los fijos van en otra. Devuelve cuantos ha pintado, y en *r0, *r1 las filas: todos se avisan juntos, para que no se vea uno adelantado y otro no */
int wp_trozos(struct wpage *p, uint32_t *sup, int fw, int lo, int n, int base, int cap, int exacta, int capas, int *r0, int *r1)
{
    if (!p->viv_on || !p->lay || p->lay_busy || p->lay->con_bdf) return 0;
    int hechos = 0, y_lo = p->sy - 64 > lo ? p->sy - 64 : lo, y_hi = p->sy + p->vh + 64 < lo + n ? p->sy + p->vh + 64 : lo + n; struct wlay *L = p->lay;
    for (int i = 0; i < p->nviv; i++) {
        struct wp_vivo *v = &p->viv[i]; if (!v->sucio || v->raro) continue;
        int a = v->y0 > y_lo ? v->y0 : y_lo, b = v->y1 < y_hi ? v->y1 : y_hi, x0 = (v->x0 > p->sx ? v->x0 : p->sx) - p->sx, x1 = (v->x1 < p->sx + fw ? v->x1 : p->sx + fw) - p->sx;
        if (a >= b || x0 >= x1) continue;                                /* no se ve: sigue pendiente */
        for (int y = a; y < b;) {
            int m = exacta ? b - y : an_tramo(base, cap, y, b), f = exacta ? y - lo : 0;
            if (exacta) fb_target_begin(sup, (uint32_t)fw, (uint32_t)n); else fb_target_begin(sup + (size_t)an_fila(base, cap, y) * (size_t)fw, (uint32_t)fw, (uint32_t)m);
            if (capas) { L->capa = 1; L->capa_dv = p->sy - y; L->capa_vh = p->vh; L->nfij = 0; L->fij_lo = -(1 << 29); L->fij_hi = 1 << 29; L->fij_mal = 0; L->nmov = 0; }
            fb_set_clip(x0, f, x1 - x0, m); fb_fill_rect(x0, f, (uint32_t)(x1 - x0), (uint32_t)m, 0x00FFFFFF);
            if (exacta) wl_paint(L, 0, 0, fw, n, p->sx, lo); else wl_paint(L, 0, 0, fw, m, p->sx, y);
            fb_target_end(); L->capa = 0; y += m;
        }
        if (!hechos || a < *r0) *r0 = a;
        if (!hechos || b > *r1) *r1 = b;
        v->sucio = 0; hechos++;
    }
    if (hechos) { L->scroll_x = p->sx; L->scroll_y = p->sy; }
    return hechos;
}
