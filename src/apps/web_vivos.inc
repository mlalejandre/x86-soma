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
/* pinta el rectangulo [x0, x1) x [a, b) (columnas de la vista, filas del documento) en su sitio de la superficie */
static void trozo(struct wpage *p, uint32_t *sup, int fw, int lo, int n, int base, int cap, int exacta, int capas, int x0, int a, int x1, int b)
{
    struct wlay *L = p->lay;
    for (int y = a; y < b;) {
        int m = exacta ? b - y : an_tramo(base, cap, y, b), f = exacta ? y - lo : 0;
        if (exacta) fb_target_begin(sup, (uint32_t)fw, (uint32_t)n); else fb_target_begin(sup + (size_t)an_fila(base, cap, y) * (size_t)fw, (uint32_t)fw, (uint32_t)m);
        if (capas) { L->capa = 1; L->capa_dv = p->sy - y; L->capa_vh = p->vh; L->nfij = 0; L->fij_lo = -(1 << 29); L->fij_hi = 1 << 29; L->fij_mal = 0; L->nmov = 0; }
        fb_set_clip(x0, f, x1 - x0, m); fb_fill_rect(x0, f, (uint32_t)(x1 - x0), (uint32_t)m, 0x00FFFFFF);
        if (exacta) wl_paint(L, 0, 0, fw, n, p->sx, lo); else wl_paint(L, 0, 0, fw, m, p->sx, y);
        fb_target_end(); L->capa = 0; y += m;
    }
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
        trozo(p, sup, fw, lo, n, base, cap, exacta, capas, x0, a, x1, b);
        if (!hechos || a < *r0) *r0 = a;
        if (!hechos || b > *r1) *r1 = b;
        v->sucio = 0; hechos++;
    }
    if (hechos) { L->scroll_x = p->sx; L->scroll_y = p->sy; }
    return hechos;
}

/* SOMA_1132_FIRMA: cualquier otro cambio (el raton encima de un enlace, un reloj, un carrusel, el cursor de un campo...) repintaba la vista entera. Ahora se pasa la
 * pagina sin pintarla (fb_firma, en fb.h: cada cosa que se pintaria se apunta en los cuadros de 64 x 32 que toca) y se compara con la vez anterior: solo se pintan los
 * cuadros que cambian. No hay que saber que ha cambiado ni por que: si sale lo mismo, el cuadro tiene los mismos puntos.
 * a[0]: la pagina (o la capa de debajo); a[1]: la capa de los fijos (la vista). La pasada va siempre sobre las mismas filas que hay pintadas. */
int wp_firma_no;                                                         /* pruebas: 1 = siempre entera */
#ifdef SOMA_WEBSVC
static struct { uint64_t *a[2], *b[2]; size_t cap[2]; int cols, filas[2], lo, n, fw, vh, capas, vale, nbdf[2]; int32_t bdf[2][8][4]; const struct wpage *p; const struct wlay *lay; } s_fi;
static int firma_pasa(struct wpage *p, int fw, int lo, int n, int capas)
{
    struct wlay *L = p->lay; int cols = (fw + FF_W - 1) / FF_W; if (fw <= 0 || n <= 0) return 0;
    for (int k = 0; k <= capas; k++) {
        int y0 = k ? 0 : lo, alto = k ? p->vh : n, filas = (y0 + alto - 1) / FF_H - y0 / FF_H + 1; size_t t = (size_t)cols * (size_t)filas;
        if (s_fi.cap[k] < t) {
            if (s_fi.a[k]) kfree(s_fi.a[k]);
            if (s_fi.b[k]) kfree(s_fi.b[k]);
            s_fi.a[k] = (uint64_t *)kmalloc(t * 8); s_fi.b[k] = (uint64_t *)kmalloc(t * 8); s_fi.cap[k] = t; s_fi.vale = 0;
            if (!s_fi.a[k] || !s_fi.b[k]) { if (s_fi.a[k]) kfree(s_fi.a[k]); if (s_fi.b[k]) kfree(s_fi.b[k]); s_fi.a[k] = s_fi.b[k] = 0; s_fi.cap[k] = 0; return 0; }
        }
        memset(s_fi.b[k], 0, t * 8); s_fi.filas[k] = filas; s_fi.cols = cols;
        L->capa = capas ? k + 1 : 0; L->capa_dv = k ? 0 : p->sy - lo; L->capa_vh = p->vh; L->nbdf = 0; L->nfij = 0; if (!k) { L->nmov = 0; L->fij_lo = -(1 << 29); L->fij_hi = 1 << 29; } L->fij_mal = 0;
        static uint32_t nada; fb_target_begin(&nada, (uint32_t)fw, (uint32_t)alto); fb_firma_pon(s_fi.b[k], cols, y0);
        wl_paint(L, 0, 0, fw, alto, p->sx, k ? p->sy : lo); fb_firma_pon(0, 0, 0); fb_target_end(); L->capa = 0;
        s_fi.nbdf[k] = L->nbdf; if (!k) s_fi.nbdf[1] = 0; memcpy(s_fi.bdf[k], L->bdf, sizeof L->bdf);
    }
    L->scroll_x = p->sx; L->scroll_y = p->sy; return 1;
}
static void firma_cambia(int capas) { for (int k = 0; k <= capas; k++) { uint64_t *t = s_fi.a[k]; s_fi.a[k] = s_fi.b[k]; s_fi.b[k] = t; } }
/* se acaba de pintar entera (las filas [lo, lo + n), y la capa de los fijos si capas): se apunta como ha quedado */
int wp_firma_fin(struct wpage *p, int fw, int lo, int n, int capas)
{
    s_fi.vale = 0; if (wp_firma_no || !p->lay || p->lay_busy || !firma_pasa(p, fw, lo, n, capas)) return 0;
    if (s_fi.nbdf[0] == 99 || s_fi.nbdf[1] == 99) return 2;              /* no vale, y no hace falta volver a probar */
    firma_cambia(capas); s_fi.vale = 1; s_fi.p = p; s_fi.lay = p->lay; s_fi.lo = lo; s_fi.n = n; s_fi.fw = fw; s_fi.vh = p->vh; s_fi.capas = capas; return 1;
}
void wp_firma_olvida(void) { s_fi.vale = 0; }
/* los cuadros que no son como antes, en unos pocos rectangulos (columnas y filas de cuadros) */
#define FI_R 6
static int firma_mira(int k, int (*r)[4], int *cuadros)
{
    int n = 0; *cuadros = 0;
    for (int f = 0; f < s_fi.filas[k]; f++) {
        const uint64_t *a = s_fi.a[k] + (size_t)f * (size_t)s_fi.cols, *b = s_fi.b[k] + (size_t)f * (size_t)s_fi.cols; int c0 = 0, c1 = s_fi.cols;
        while (c0 < c1 && a[c0] == b[c0]) c0++;
        if (c0 == c1) continue;
        while (a[c1 - 1] == b[c1 - 1]) c1--;
        int j = -1; for (int i = 0; i < n && j < 0; i++) if (r[i][3] >= f - 1 && c0 <= r[i][2] + 1 && c1 >= r[i][0] - 1) j = i;      /* pegado a uno de antes */
        if (j < 0 && n < FI_R) { j = n++; r[j][0] = c0; r[j][1] = f; r[j][2] = c1; r[j][3] = f + 1; }
        else { if (j < 0) j = n - 1; if (c0 < r[j][0]) r[j][0] = c0; if (c1 > r[j][2]) r[j][2] = c1; r[j][3] = f + 1; }
    }
    for (int i = 0; i < n; i++) *cuadros += (r[i][2] - r[i][0]) * (r[i][3] - r[i][1]);
    return n;
}
/* la pagina ha cambiado y lo pintado sigue siendo de la misma vista: pinta solo lo distinto. -1 = no se puede (hay que pintarla entera); 0 = no se nota nada;
 * si no, cuantos trozos, las filas en *r0 y *r1 y en *fijos si ha cambiado la capa de los fijos (sup_f). Deja en p->lay lo que se ha visto de los fijos, como al pintarla */
int wp_cambios(struct wpage *p, uint32_t *sup, uint32_t *sup_f, int fw, int lo, int n, int base, int cap, int exacta, int capas, int *r0, int *r1, int *fijos)
{
    struct wlay *L = p->lay; *fijos = 0;
    if (wp_firma_no || !s_fi.vale || !L || p->lay_busy || s_fi.p != p || s_fi.lay != L || s_fi.fw != fw || s_fi.vh != p->vh || s_fi.capas != capas || p->dlg.on || p->dd_sel) return -1;
    if (s_fi.lo != lo || s_fi.n != n) return -1;
    wp_vivos(p, 0); int bien = firma_pasa(p, fw, lo, n, capas); wp_vivos(p, -1); if (!bien || s_fi.nbdf[0] == 99 || s_fi.nbdf[1] == 99) { s_fi.vale = 0; return -1; }
    if (capas) wp_vivos_capas(p, 1);
    if (!exacta && s_fi.nbdf[0]) for (int j = 0; j < s_fi.nbdf[0]; j++) if (an_tramo(base, cap, s_fi.bdf[0][j][1] + lo, s_fi.bdf[0][j][3] + lo) < s_fi.bdf[0][j][3] - s_fi.bdf[0][j][1]) { s_fi.vale = 0; return -1; }      /* partido por donde da la vuelta el anillo */
    int R[2][FI_R][4], nr[2] = { 0, 0 }, q[2] = { 0, 0 }; for (int k = 0; k <= capas; k++) nr[k] = firma_mira(k, R[k], &q[k]);
    int nfij = L->nfij, mal = L->fij_mal, nmov = L->nmov, flo = L->fij_lo, fhi = L->fij_hi; int32_t fij[16][4], mov[32][4]; memcpy(fij, L->fij, sizeof fij); memcpy(mov, L->mov, sizeof mov);
    int hechos = 0; *r0 = *r1 = 0;
    for (int k = 0; k <= capas; k++) for (int i = 0; i < nr[k]; i++) {
        int y0 = k ? 0 : lo, alto = k ? p->vh : n, f0 = y0 / FF_H, x0 = R[k][i][0] * FF_W, x1 = R[k][i][2] * FF_W, a = (R[k][i][1] + f0) * FF_H, b = (R[k][i][3] + f0) * FF_H;
        if (x1 > fw) x1 = fw;
        if (a < y0) a = y0;
        if (b > y0 + alto) b = y0 + alto;
        /* un backdrop-filter mira lo que tiene alrededor: si se toca algo de eso, se pinta entero con ello */
        for (int j = 0, v = 0; j < s_fi.nbdf[k] && v < 32; j++, v++) {
            const int32_t *z = s_fi.bdf[k][j]; int za = z[1] + y0, zb = z[3] + y0; if (z[0] >= x1 || z[2] <= x0 || za >= b || zb <= a || (z[0] >= x0 && z[2] <= x1 && za >= a && zb <= b)) continue;
            if (z[0] < x0) x0 = z[0];
            if (z[2] > x1) x1 = z[2];
            if (za < a) a = za;
            if (zb > b) b = zb;
            j = -1;                                                       /* al crecer puede tocar otro */
        }
        if (!k) { trozo(p, sup, fw, lo, n, base, cap, exacta, capas, x0, a, x1, b); if (!hechos || a < *r0) *r0 = a; if (!hechos || b > *r1) *r1 = b; }
        else {
            fb_target_begin(sup_f, (uint32_t)fw, (uint32_t)p->vh); L->capa = 2; L->capa_dv = 0; L->capa_vh = p->vh; L->nfij = 0; L->fij_mal = 0;
            fb_set_clip(x0, a, x1 - x0, b - a); fb_fill_rect((uint32_t)x0, (uint32_t)a, (uint32_t)(x1 - x0), (uint32_t)(b - a), 0x00FFFFFF); wl_paint(L, 0, 0, fw, p->vh, p->sx, p->sy); fb_target_end(); L->capa = 0; *fijos = 1;
        }
        hechos++;
    }
    L->nfij = nfij; L->fij_mal = mal; L->nmov = nmov; L->fij_lo = flo; L->fij_hi = fhi; memcpy(L->fij, fij, sizeof fij); memcpy(L->mov, mov, sizeof mov); L->scroll_x = p->sx; L->scroll_y = p->sy;
    firma_cambia(capas); return hechos;
}
#else                                                                    /* quien pinta sin el proceso del navegador (el visor de documentos, las pruebas sueltas), entera */
int wp_firma_fin(struct wpage *p, int fw, int lo, int n, int capas) { (void)p; (void)fw; (void)lo; (void)n; (void)capas; return 2; }
void wp_firma_olvida(void) { }
int wp_cambios(struct wpage *p, uint32_t *sup, uint32_t *sup_f, int fw, int lo, int n, int base, int cap, int exacta, int capas, int *r0, int *r1, int *fijos)
{ (void)p; (void)sup; (void)sup_f; (void)fw; (void)lo; (void)n; (void)base; (void)cap; (void)exacta; (void)capas; (void)r0; (void)r1; (void)fijos; return -1; }
#endif
