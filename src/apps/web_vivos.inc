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
        if (capas) { L->capa = 1; L->capa_dv = p->sy - y; L->capa_vh = p->vh; L->fij_lo = -(1 << 29); L->fij_hi = 1 << 29; L->fij_mal = 0; }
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

/* SOMA_1305_SCROLL: los fijos y los pegajosos pegados, solos. Se pintan sobre negro y sobre blanco, y de la diferencia sale cuanto tapa cada punto: valen esquinas redondas,
 * sombras, fondos medio transparentes y opacidad. Los que miran lo de debajo (backdrop-filter, mix-blend-mode) o tienen algo por encima que se mueve con la pagina van de
 * remiendo: su rectangulo se pinta con lo que tiene debajo cada vez que la pagina se mueve. Es poco, y si el motor va con retraso solo se nota ahi */
static uint32_t *s_fij_t; static size_t s_fij_tc;
static uint32_t *fijos_papel(size_t n) { if (n > s_fij_tc) { if (s_fij_t) kfree(s_fij_t); s_fij_t = (uint32_t *)kmalloc(n * 4); s_fij_tc = s_fij_t ? n : 0; } return s_fij_t; }
/* SOMA_1309_FRANJA: los remiendos que hay puestos en la capa. Al dejar de serlo (una cabecera que pierde el desenfoque), su rectangulo se limpia entero: podia ser mayor que lo que se pinta
 * de ella (un menu escondido que cuelga), ahi no cambia ninguna firma y se quedaba una franja de pagina vieja */
static int32_t s_rem[16][5]; static int s_remn;
int wp_remienda(struct wpage *p, uint32_t *sup, int fw, int x0, int y0, int x1, int y1)
{
    if (x0 <= 0 && y0 <= 0 && x1 >= fw && y1 >= p->vh) { s_remn = 0; for (int i = 0; i < p->lay->nfij; i++) if (p->lay->fij[i][4]) memcpy(s_rem[s_remn++], p->lay->fij[i], sizeof s_rem[0]); }
    struct wlay *L = p->lay; int n = 0, m = L->fij_mg > 300 ? 300 : L->fij_mg; const int vh = p->vh, bdf = L->con_bdf; uint32_t *t;
    for (int i = 0; i < L->nfij; i++) {
        const int32_t *q = L->fij[i]; if (!q[4]) continue;
        const int a = q[0] > x0 ? q[0] : x0, b = q[1] > y0 ? q[1] : y0, c = q[0] + q[2] < x1 ? q[0] + q[2] : x1, d = q[1] + q[3] < y1 ? q[1] + q[3] : y1; if (a >= c || b >= d || !(t = fijos_papel((size_t)fw * (size_t)vh))) continue;
        const int e = a - m > 0 ? a - m : 0, f = b - m > 0 ? b - m : 0, g = c + m < fw ? c + m : fw, h = d + m < vh ? d + m : vh; const int lo = L->fij_lo, hi = L->fij_hi;
        fb_target_begin(t, (uint32_t)fw, (uint32_t)vh); fb_set_clip(e, f, g - e, h - f); fb_fill_rect((uint32_t)e, (uint32_t)f, (uint32_t)(g - e), (uint32_t)(h - f), 0x00FFFFFF); L->capa = 0; wl_paint(L, 0, 0, fw, vh, p->sx, p->sy); fb_target_end(); L->fij_lo = lo; L->fij_hi = hi; n++;
        for (int y = b; y < d; y++) { uint32_t *o = sup + (size_t)y * (size_t)fw; const uint32_t *r = t + (size_t)y * (size_t)fw; for (int x = a; x < c; x++) o[x] = r[x] | 0xFF000000u; }
    }
    L->con_bdf = bdf; return n;
}
static int fijo_corta(const int32_t *q, const int *b, int *c) { c[0] = q[0] > b[0] ? q[0] : b[0]; c[1] = q[1] > b[1] ? q[1] : b[1]; c[2] = q[0] + q[2] < b[2] ? q[0] + q[2] : b[2]; c[3] = q[1] + q[3] < b[3] ? q[1] + q[3] : b[3]; return !q[4] && c[0] < c[2] && c[1] < c[3]; }
int wp_fijos(struct wpage *p, uint32_t *sup, int fw, int x0, int y0, int x1, int y1)
{
    struct wlay *L = p->lay; const int vh = p->vh; int b[4] = { fw, vh, 0, 0 }; int64_t area = 0; uint32_t *t; if (x0 >= x1 || y0 >= y1) return 1;
    for (int k = 0; k < 2; k++) {
        if (k) {
            for (int i = 0; i < L->nfij; i++) { const int32_t *q = L->fij[i]; if (q[4]) { area += (int64_t)q[2] * q[3]; continue; } if (q[0] < b[0]) b[0] = q[0]; if (q[1] < b[1]) b[1] = q[1]; if (q[0] + q[2] > b[2]) b[2] = q[0] + q[2]; if (q[1] + q[3] > b[3]) b[3] = q[1] + q[3]; }
            if (area * 2 > (int64_t)fw * vh) return 0;                    /* media vista de remiendo: para eso, la vista entera */
            if (b[0] < x0) b[0] = x0;
            if (b[1] < y0) b[1] = y0;
            if (b[2] > x1) b[2] = x1;
            if (b[3] > y1) b[3] = y1;
            if (b[0] >= b[2] || b[1] >= b[3]) break;
            if (!(t = fijos_papel((size_t)fw * (size_t)vh))) return 0;
            for (int i = 0; i < L->nfij; i++) { int c[4]; if (fijo_corta(L->fij[i], b, c)) for (int y = c[1]; y < c[3]; y++) memset(t + (size_t)y * (size_t)fw + c[0], 255, (size_t)(c[2] - c[0]) * 4); }
        } else { t = sup; b[0] = x0; b[1] = y0; b[2] = x1; b[3] = y1; for (int y = y0; y < y1; y++) memset(sup + (size_t)y * (size_t)fw + x0, 0, (size_t)(x1 - x0) * 4); }
        const int lo = L->fij_lo, hi = L->fij_hi, nf = L->nfij, mg = L->fij_mg, t0 = L->toc_lo, t1 = L->toc_hi; int32_t fj[16][5]; memcpy(fj, L->fij, sizeof fj);
        fb_target_begin(t, (uint32_t)fw, (uint32_t)vh); fb_set_clip(b[0], b[1], b[2] - b[0], b[3] - b[1]);
        L->capa = 2; L->capa_dv = 0; L->capa_vh = vh; L->nfij = L->fij_mal = L->fij_mg = 0; L->toc_lo = -(1 << 28); L->toc_hi = 1 << 28; wl_paint(L, 0, 0, fw, vh, p->sx, p->sy); L->capa = 0; fb_target_end(); const int mal = L->fij_mal;
        if (k) { L->fij_lo = lo; L->fij_hi = hi; L->nfij = nf; L->fij_mg = mg; L->toc_lo = t0; L->toc_hi = t1; memcpy(L->fij, fj, sizeof fj); }      /* la segunda pasada solo ve un trozo */
        if (mal) return 0;
        if (!k) { b[0] = fw; b[1] = vh; b[2] = b[3] = 0; }
    }
    for (int i = 0; i < L->nfij; i++) { int c4[4]; if (fijo_corta(L->fij[i], b, c4)) for (int y = c4[1]; y < c4[3]; y++) {
        uint32_t *n = sup + (size_t)y * (size_t)fw; const uint32_t *w = s_fij_t + (size_t)y * (size_t)fw;
        for (int x = c4[0]; x < c4[2]; x++) {
            const uint32_t c = n[x] & 0xFFFFFF; int a = 255 - ((int)(w[x] >> 8 & 255) - (int)(c >> 8 & 255)); if (a > 255) a = 255;
            n[x] = a <= 0 ? 0 : c | (uint32_t)a << 24;
        }
    } }
    (void)wp_remienda(p, sup, fw, x0, y0, x1, y1); return 1;
}
int wp_fijos_rect(struct wpage *p, const uint32_t *sup, int fw, int32_t (*o)[4], int max, uint32_t *alfa)
{
    struct wlay *L = p->lay; int n = 0; *alfa = 0;
    for (int i = 0; i < L->nfij && n < max; i++) {                        /* a bandas de filas iguales: que tapan del todo, que hay que mezclar, vacias */
        const int32_t *q = L->fij[i]; const int x0 = q[0] < 0 ? 0 : q[0], x1 = q[0] + q[2] > fw ? fw : q[0] + q[2], y1 = q[1] + q[3] > p->vh ? p->vh : q[1] + q[3]; int ini = n, y = q[1] < 0 ? 0 : q[1]; const int tope = max - (L->nfij - 1 - i);
        int que = -1, de = y, a0 = x1, a1 = x0;
        for (;; y++) {
            int k = -1, u = x1, v = x0;
            if (y < y1) {
                const uint32_t *f = sup + (size_t)y * (size_t)fw; int solo = 1; u = x0; v = x1; while (u < v && !f[u]) u++; while (v > u && !f[v - 1]) v--;
                for (int x = u; x < v && solo; x++) solo = f[x] >> 24 == 255;
                k = u >= v ? 0 : solo && (que != 2 || (u == a0 && v == a1)) ? 2 : 1;
            }
            if (k == que) { if (u < a0) a0 = u; if (v > a1) a1 = v; continue; }
            if (que > 0) {
                if (n >= tope || (n > ini && n - ini >= 6)) {             /* demasiadas: la ultima coge lo que queda */
                    int32_t *z = o[n - 1]; z[0] = x0; z[2] = x1 - x0; z[3] = y1 - z[1]; *alfa |= 1u << (n - 1); que = 0; break; }
                int32_t *z = o[n]; z[0] = a0; z[1] = de; z[2] = a1 - a0; z[3] = y - de; if (que == 1) *alfa |= 1u << n; n++;
            }
            if (k < 0) break;
            que = k; de = y; a0 = u; a1 = v;
        }
    }
    return n;
}

/* SOMA_1132_FIRMA: cualquier otro cambio (el raton encima de un enlace, un reloj, un carrusel, el cursor de un campo...) repintaba la vista entera. Ahora se pasa la
 * pagina sin pintarla (fb_firma, en fb.h: cada cosa que se pintaria se apunta en los cuadros de 64 x 32 que toca) y se compara con la vez anterior: solo se pintan los
 * cuadros que cambian. No hay que saber que ha cambiado ni por que: si sale lo mismo, el cuadro tiene los mismos puntos.
 * a[0]: la pagina (o la capa de debajo); a[1]: la capa de los fijos (la vista). La pasada va siempre sobre las mismas filas que hay pintadas. */
int wp_firma_no;                                                         /* pruebas: 1 = siempre entera */
#ifdef SOMA_WEBSVC
static struct { uint64_t *a[2], *b[2]; size_t cap[2]; int cols, filas[2], lo, n, fw, vh, capas, vale, nbdf[2]; int32_t bdf[2][32][5]; const struct wpage *p; const struct wlay *lay; } s_fi;
static int firma_pasa(struct wpage *p, int fw, int lo, int n, int capas)
{
    struct wlay *L = p->lay; int cols = (fw + FF_W - 1) / FF_W; if (fw <= 0 || n <= 0) return 0;
    wl_guarda_pasa();                                                    /* SOMA_1308 */
    for (int k = 0; k <= capas; k++) {
        int y0 = k ? 0 : lo, alto = k ? p->vh : n, filas = (y0 + alto - 1) / FF_H - y0 / FF_H + 1; size_t t = (size_t)cols * (size_t)filas;
        if (s_fi.cap[k] < t) {
            if (s_fi.a[k]) kfree(s_fi.a[k]);
            if (s_fi.b[k]) kfree(s_fi.b[k]);
            s_fi.a[k] = (uint64_t *)kmalloc(t * 8); s_fi.b[k] = (uint64_t *)kmalloc(t * 8); s_fi.cap[k] = t; s_fi.vale = 0;
            if (!s_fi.a[k] || !s_fi.b[k]) { if (s_fi.a[k]) kfree(s_fi.a[k]); if (s_fi.b[k]) kfree(s_fi.b[k]); s_fi.a[k] = s_fi.b[k] = 0; s_fi.cap[k] = 0; return 0; }
        }
        memset(s_fi.b[k], 0, t * 8); s_fi.filas[k] = filas; s_fi.cols = cols;
        L->capa = capas ? k + 1 : 0; L->capa_dv = k ? 0 : p->sy - lo; L->capa_vh = p->vh; L->nbdf = 0; L->nfij = L->fij_mg = 0; L->toc_lo = -(1 << 28); L->toc_hi = 1 << 28; if (!k) { L->fij_lo = -(1 << 29); L->fij_hi = 1 << 29; } L->fij_mal = 0;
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
/* SOMA_1307_CRISTAL: un backdrop-filter desenfoca lo que tiene debajo, y al cambiar algo encima, debajo o cerca se rehacia entero: con un dialogo de cristal, la ventana entera en cada cuadro.
 * Lo que cambia solo se nota hasta donde llega el desenfoque: el trozo crece eso, y se pinta aparte con otro tanto de margen (en la superficie ya esta lo de encima del cristal, y no se puede
 * leer de ahi). Agranda el trozo y da el margen; 0 = no toca ninguno */
static int cristales(int *x0, int *a, int *x1, int *b, int lo, int fw, int fin)
{
    uint32_t ya = 0; int m = 0;
    for (int j = 0; j < s_fi.nbdf[0]; j++) {
        const int32_t *z = s_fi.bdf[0][j]; const int za = z[1] + lo, zb = z[3] + lo; if (ya >> j & 1 || z[0] >= *x1 || z[2] <= *x0 || za >= *b || zb <= *a) continue;
        const int c0 = *x0 - z[4] > z[0] ? *x0 - z[4] : z[0], c1 = *a - z[4] > za ? *a - z[4] : za, c2 = *x1 + z[4] < z[2] ? *x1 + z[4] : z[2], c3 = *b + z[4] < zb ? *b + z[4] : zb;
        if (c0 < *x0) *x0 = c0 < 0 ? 0 : c0;
        if (c1 < *a) *a = c1 < lo ? lo : c1;
        if (c2 > *x1) *x1 = c2 > fw ? fw : c2;
        if (c3 > *b) *b = c3 > fin ? fin : c3;
        m += z[4] + 16; ya |= 1u << j; j = -1;                             /* al crecer puede tocar otro */
    }
    return m;
}
static int trozo_cristal(struct wpage *p, uint32_t *sup, int fw, int lo, int n, int base, int cap, int exacta, int capas, int x0, int a, int x1, int b, int m)
{
    struct wlay *L = p->lay; const int e0 = x0 - m > 0 ? x0 - m : 0, e1 = x1 + m < fw ? x1 + m : fw; int f0 = a - m, f1 = b + m; if (f0 < lo) f0 = lo;
    if (f1 > lo + n) f1 = lo + n;
    const int de = exacta ? lo : f0, alto = exacta ? n : f1 - f0; uint32_t *t = fijos_papel((size_t)fw * (size_t)alto); if (!t) return 0;
    if (capas) { L->capa = 1; L->capa_dv = p->sy - de; L->capa_vh = p->vh; L->fij_lo = -(1 << 29); L->fij_hi = 1 << 29; L->fij_mal = 0; }
    fb_target_begin(t, (uint32_t)fw, (uint32_t)alto); fb_set_clip(e0, f0 - de, e1 - e0, f1 - f0); fb_fill_rect((uint32_t)e0, (uint32_t)(f0 - de), (uint32_t)(e1 - e0), (uint32_t)(f1 - f0), 0x00FFFFFF);
    wl_paint(L, 0, 0, fw, alto, p->sx, de); fb_target_end(); L->capa = 0;
    for (int y = a; y < b; y++) memcpy(sup + (size_t)(exacta ? y - lo : an_fila(base, cap, y)) * (size_t)fw + x0, t + (size_t)(y - de) * (size_t)fw + x0, (size_t)(x1 - x0) * 4);
    return 1;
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
    int R[2][FI_R][4], nr[2] = { 0, 0 }, q[2] = { 0, 0 }; for (int k = 0; k <= capas; k++) nr[k] = firma_mira(k, R[k], &q[k]);
    int nfij = L->nfij, mal = L->fij_mal, flo = L->fij_lo, fhi = L->fij_hi; int32_t fij[16][5]; memcpy(fij, L->fij, sizeof fij); const int mg = L->fij_mg, t0 = L->toc_lo, t1 = L->toc_hi;
    int hechos = 0; *r0 = *r1 = 0; L->guarda = 1;                        /* SOMA_1308: la pasada es de ahora mismo */
    for (int i = 0; capas && i < s_remn; i++) {                          /* SOMA_1309_FRANJA */
        int sigue = 0; for (int j = 0; j < nfij && !sigue; j++) sigue = !memcmp(fij[j], s_rem[i], sizeof fij[j]);
        if (sigue) continue;
        const int32_t *q = s_rem[i]; const int c0 = q[0] > 0 ? q[0] : 0, c1 = q[1] > 0 ? q[1] : 0, c2 = q[0] + q[2] < fw ? q[0] + q[2] : fw, c3 = q[1] + q[3] < p->vh ? q[1] + q[3] : p->vh;
        if (!wp_fijos(p, sup_f, fw, c0, c1, c2, c3)) { L->guarda = 0; s_fi.vale = 0; return -1; }
        *fijos = 1;
    }
    for (int k = 0; k <= capas; k++) for (int i = 0; i < nr[k]; i++) {
        int y0 = k ? 0 : lo, alto = k ? p->vh : n, f0 = y0 / FF_H, x0 = R[k][i][0] * FF_W, x1 = R[k][i][2] * FF_W, a = (R[k][i][1] + f0) * FF_H, b = (R[k][i][3] + f0) * FF_H;
        if (x1 > fw) x1 = fw;
        if (a < y0) a = y0;
        if (b > y0 + alto) b = y0 + alto;
        if (!k && s_fi.nbdf[0]) {                                         /* SOMA_1307_CRISTAL */
            const int m = cristales(&x0, &a, &x1, &b, lo, fw, lo + n); if (m) {
                if (!trozo_cristal(p, sup, fw, lo, n, base, cap, exacta, capas, x0, a, x1, b, m)) { L->guarda = 0; s_fi.vale = 0; return -1; }
                if (!hechos || a < *r0) *r0 = a;
                if (!hechos || b > *r1) *r1 = b;
                hechos++; continue;
            }
        }
        /* un backdrop-filter mira lo que tiene alrededor: si se toca algo de eso, se pinta entero con ello */
        for (int j = 0, v = 0; k && j < s_fi.nbdf[k] && v < 32; j++, v++) {
            const int32_t *z = s_fi.bdf[k][j]; int za = z[1] + y0, zb = z[3] + y0; if (z[0] >= x1 || z[2] <= x0 || za >= b || zb <= a || (z[0] >= x0 && z[2] <= x1 && za >= a && zb <= b)) continue;
            if (z[0] < x0) x0 = z[0];
            if (z[2] > x1) x1 = z[2];
            if (za < a) a = za;
            if (zb > b) b = zb;
            j = -1;                                                       /* al crecer puede tocar otro */
        }
        if (!k) { trozo(p, sup, fw, lo, n, base, cap, exacta, capas, x0, a, x1, b); if (!hechos || a < *r0) *r0 = a; if (!hechos || b > *r1) *r1 = b; }
        else {
            if (!wp_fijos(p, sup_f, fw, x0, a, x1, b)) { L->guarda = 0; s_fi.vale = 0; return -1; }
            *fijos = 1;
        }
        hechos++;
    }
    L->guarda = 0; L->nfij = nfij; L->fij_mal = mal; L->fij_lo = flo; L->fij_hi = fhi; L->fij_mg = mg; L->toc_lo = t0; L->toc_hi = t1; memcpy(L->fij, fij, sizeof fij); L->scroll_x = p->sx; L->scroll_y = p->sy;
    firma_cambia(capas); return hechos;
}
#else                                                                    /* quien pinta sin el proceso del navegador (el visor de documentos, las pruebas sueltas), entera */
int wp_firma_fin(struct wpage *p, int fw, int lo, int n, int capas) { (void)p; (void)fw; (void)lo; (void)n; (void)capas; return 2; }
void wp_firma_olvida(void) { }
int wp_cambios(struct wpage *p, uint32_t *sup, uint32_t *sup_f, int fw, int lo, int n, int base, int cap, int exacta, int capas, int *r0, int *r1, int *fijos)
{ (void)p; (void)sup; (void)sup_f; (void)fw; (void)lo; (void)n; (void)base; (void)cap; (void)exacta; (void)capas; (void)r0; (void)r1; (void)fijos; return -1; }
#endif
