/* SOMA_464_PROBLEMAS: el modo Problemas de la Calculadora (se incluye en calc_app.c).
 * Arriba el enunciado; debajo, las siete fases como una linea de tiempo (la que esta en marcha late) y el cuaderno de la resolucion
 * (Markdown con formulas LaTeX, maquetado con el mismo motor que el chat) que se va escribiendo mientras la IA dirige y la
 * calculadora exacta calcula. Abajo, lo que se esta haciendo en ese momento y cuanto lleva. */
#include "problema.h"
#include "chat_md.h"
#include "png_enc.h"
static int a_px(f64 v, f64 v0, f64 v1, int p0, int len, int inv);
/* SOMA_465_PROBLEMAS_MAQUETA: quien abre el .tex en el Maquetador (en el nucleo, el Procesador de textos; en las pruebas, la suya) */
#ifdef WEB_HOST_TEST
static void (*p_abre_maquetador)(const char *ruta) = 0;
static void p_carpeta(char *o, int cap) { cpy(o, "/usuario/Documentos/Problemas", cap); }
#else
#include "gui.h"
#include "acceso.h"
static void (*p_abre_maquetador)(const char *ruta) = gui_open_layout_file;
static void p_carpeta(char *o, int cap)
{
    char d[160]; d[0] = 0; (void)acceso_carpeta(ACC_DOCUMENTOS, d, sizeof d); if (!d[0]) cpy(d, "/usuario/Documentos", sizeof d);
    cpy(o, d, cap); cat(o, "/Problemas", cap);
    (void)vfs_unid_mkdir(o);
}
#endif
void calc_app_pon_maquetador(void (*f)(const char *ruta)) { p_abre_maquetador = f; }
static char g_pmsg[300]; static uint64_t g_pmsg_t;                         /* un aviso en el pie (exportado...) */
static struct tfield g_tp; static char g_pbuf[PB_ENUN];
static struct pb *g_pv;                                                    /* la copia que se pinta */
static char *g_pmd;
#define PMD (64u * 1024u)
#define P_OPS 9000
#define P_POOL (256u * 1024u)
#define P_ZON 200
static struct md_op *g_pops; static char *g_ppool; static struct md_zone *g_pz; static void *g_pscr; static struct md_out g_po; static int g_pok = -1;
static uint32_t g_pver_md = 0xFFFFFFFFu, g_pmarca = 0xFFFFFFFFu; static int g_pw, g_ph, g_psc, g_pauto = 1, g_pej;
static int g_pfoco = 1;                                                    /* el teclado va al enunciado */
static int g_pcx, g_pcy, g_pcw, g_pch;                                     /* el cuaderno (para la rueda) */

static const char *const P_EJ[] = {
    "Se deja caer una piedra desde una altura de 20 m. \302\277Cu\303\241nto tarda en llegar al suelo y con qu\303\251 velocidad llega? (g = 9,8 m/s\302\262)",
    "Un coche parte del reposo y acelera a 3 m/s\302\262 durante 8 s. \302\277Qu\303\251 velocidad alcanza y qu\303\251 distancia recorre?",
    "Un rect\303\241ngulo tiene 6 cm\302\262 de \303\241rea y su largo mide 1 cm m\303\241s que su ancho. \302\277Cu\303\241nto miden sus lados?",
    "La suma de dos n\303\272meros es 50 y uno es el triple del otro. \302\277Qu\303\251 n\303\272meros son?",
    "Una resistencia de 220 \316\251 se conecta a 230 V. \302\277Qu\303\251 intensidad circula y qu\303\251 potencia disipa?",
    "Halla el \303\241rea encerrada entre la par\303\241bola y = x\302\262 y la recta y = 4.",
    "Se invierten 5000 \342\202\254 al 3 % de inter\303\251s compuesto anual. \302\277Cu\303\241nto dinero habr\303\241 al cabo de 10 a\303\261os?",
    "Se lanza un proyectil a 30 m/s con un \303\241ngulo de 45\302\260. Calcula su alcance y su altura m\303\241xima (g = 9,8 m/s\302\262).",
};
#define P_NEJ ((int)(sizeof P_EJ / sizeof P_EJ[0]))
static const char *const P_FASES[7] = { "Planteamiento", "Datos", "Plan", "C\303\263mo comprobar", "C\303\241lculo", "Comprobaci\303\263n", "Respuesta" };

static int p_mem(void)
{
    if (g_pok >= 0) return g_pok;
    g_pok = 0;
    g_pv = (struct pb *)kmalloc(sizeof *g_pv); g_pmd = (char *)kmalloc(PMD);
    g_pops = (struct md_op *)kmalloc(P_OPS * sizeof(struct md_op)); g_ppool = (char *)kmalloc(P_POOL); g_pz = (struct md_zone *)kmalloc(P_ZON * sizeof(struct md_zone));
    g_pscr = kmalloc(MD_SCRATCH);
    if (!g_pv || !g_pmd || !g_pops || !g_ppool || !g_pz || !g_pscr) return 0;
    for (uint32_t i = 0; i < sizeof *g_pv; i++) ((uint8_t *)g_pv)[i] = 0;
    g_pmd[0] = 0;
    tf_init(&g_tp, g_pbuf, sizeof g_pbuf, 1);
    g_pok = 1;
    return 1;
}
static int p_fl(int fl) { return fl | WF_RAW | ((fl & WF_MONO) ? 0 : WF_LIB); }
static int p_mw(const char *s, int n, int px, int fl, void *u) { (void)u; return wf_width(s, (uint32_t)n, px, p_fl(fl)); }
static int p_ma(int px, void *u) { (void)u; return wf_ascent(px); }
static int p_md(int px, void *u) { (void)u; return wf_descent(px); }
/* SOMA_465: las imagenes del cuaderno son las graficas y figuras (pbfig:g0, pbfig:f1): se pintan aqui mismo */
static int p_fig_n(const char *s, int n, int *es_graf)
{
    if (n < 8 || s[0] != 'p' || s[1] != 'b' || s[2] != 'f' || s[3] != 'i' || s[4] != 'g' || s[5] != ':') return -1;
    *es_graf = s[6] == 'g'; int k = 0; for (int i = 7; i < n && s[i] >= '0' && s[i] <= '9'; i++) k = k * 10 + (s[i] - '0');
    return k;
}
static int p_mi(const char *s, int n, int *w, int *h, void *u)
{
    (void)u; int g; if (p_fig_n(s, n, &g) < 0) return -1;
    *w = g_pw > 40 ? (g_pw < 640 ? g_pw : 640) : 600; *h = g ? 300 : 320; return 0;
}
static const struct md_metrics P_MET = { p_mw, p_ma, p_md, p_mi, 0 };
static const struct md_theme P_TEMA = {
    0x00E5EAF2u, 0x008592A8u, 0x00FACC15u, 0x0038BDF8u, 0x00243043u,
    0x000B1220u, 0x00111A2Bu, 0x00243043u, 0x00CBD5E1u, 0x00162033u, 0x00FDE68Au, 0x00FACC15u, 0x003A3410u,
    0x00131C2Du, 0x000E1626u, 0x0034D399u,
    0x00F472B6u, 0x00A5F3FCu, 0x00FDBA74u, 0x0064748Bu, 0x0093C5FDu, 0x00C4B5FDu, 0x00F87171u };
static void p_maqueta(int w)
{
    if (!p_mem()) return;
    if (g_pver_md == g_pv->ver + (uint32_t)g_pv->np * 131u + (uint32_t)g_pv->nd * 7u + (uint32_t)g_pv->nc * 3u + (uint32_t)sl(g_pv->tipo) && g_pw == w) return;
    g_pver_md = g_pv->ver + (uint32_t)g_pv->np * 131u + (uint32_t)g_pv->nd * 7u + (uint32_t)g_pv->nc * 3u + (uint32_t)sl(g_pv->tipo); g_pw = w;
    uint32_t n = pb_cuaderno(g_pv, g_pmd, PMD);
    g_po.ops = g_pops; g_po.cap = P_OPS; g_po.pool = g_ppool; g_po.poolcap = P_POOL; g_po.z = g_pz; g_po.zcap = P_ZON;
    g_ph = md_layout(g_pmd, n, w, 14, &P_MET, &P_TEMA, &g_po, g_pscr);
}
/* ---------------------------------------------------------------- SOMA_465: graficas y figuras (tema oscuro o claro, para imprimir) */
struct p_tema { uint32_t fondo, rejilla, ejes, eti, curva, relleno, borde, punto; };
static const struct p_tema P_OSCURO = { 0x00070A12u, 0x00141C2Cu, 0x00526079u, 0x008592A8u, 0x00FACC15u, 0x30FACC15u, 0x00FACC15u, 0x0038BDF8u };
static const struct p_tema P_CLARO = { 0x00FFFFFFu, 0x00E5E7EBu, 0x00374151u, 0x004B5563u, 0x001D4ED8u, 0x301D4ED8u, 0x001D4ED8u, 0x00DC2626u };
static void p_ejes(int x, int y, int w, int h, f64 x0, f64 x1, f64 y0, f64 y1, const struct p_tema *T)
{
    rect(x, y, w, h, T->fondo);
    int dx, dy;
    f64 sx = paso_rejilla(f64_sub(x1, x0), &dx, w / 90), sy = paso_rejilla(f64_sub(y1, y0), &dy, h / 45);
    int64_t kx0 = f64_to_i64(f64_floor(f64_div(x0, sx))), kx1 = f64_to_i64(f64_ceil(f64_div(x1, sx)));
    int64_t ky0 = f64_to_i64(f64_floor(f64_div(y0, sy))), ky1 = f64_to_i64(f64_ceil(f64_div(y1, sy)));
    if (kx1 - kx0 > 200) kx1 = kx0 + 200;
    if (ky1 - ky0 > 200) ky1 = ky0 + 200;
    for (int64_t k = kx0; k <= kx1; k++) { int px = a_px(f64_mul(f64_from_i64(k), sx), x0, x1, x, w, 0); if (px >= x && px < x + w) rect(px, y, 1, h, T->rejilla); }
    for (int64_t k = ky0; k <= ky1; k++) { int py = a_px(f64_mul(f64_from_i64(k), sy), y0, y1, y, h, 1); if (py >= y && py < y + h) rect(x, py, w, 1, T->rejilla); }
    int ax = a_px(0, x0, x1, x, w, 0), ay = a_px(0, y0, y1, y, h, 1);
    int ejex = ay >= y && ay < y + h, ejey = ax >= x && ax < x + w;
    if (ejex) rect(x, ay, w, 1, T->ejes);
    if (ejey) rect(ax, y, 1, h, T->ejes);
    int ly = ejex ? ay + 3 : y + h - 18; if (ly > y + h - 18) ly = ay - 17;
    int lx = ejey ? ax + 4 : x + 4;
    for (int64_t k = kx0; k <= kx1; k++) {
        if (!k) continue;
        int px = a_px(f64_mul(f64_from_i64(k), sx), x0, x1, x, w, 0); if (px < x + 8 || px > x + w - 30) continue;
        char b[40]; num_eti(f64_mul(f64_from_i64(k), sx), dx, b); tx(px - tw(b, 10, 0) / 2, ly, 14, b, 10, T->eti, 0);
    }
    for (int64_t k = ky0; k <= ky1; k++) {
        if (!k) continue;
        int py = a_px(f64_mul(f64_from_i64(k), sy), y0, y1, y, h, 1); if (py < y + 10 || py > y + h - 10) continue;
        char b[40]; num_eti(f64_mul(f64_from_i64(k), sy), dy, b);
        int bx = lx; if (bx + tw(b, 10, 0) > x + w - 2) bx = x + w - 2 - tw(b, 10, 0);
        tx(bx, py - 7, 14, b, 10, T->eti, 0);
    }
}
static void p_dibuja_graf(const struct pb_graf *g, int x, int y, int w, int h, const struct p_tema *T)
{
    int32_t c0, c1, c2, c3; fb_get_clip(&c0, &c1, &c2, &c3);
    { int ax = x > c0 ? x : c0, ay = y > c1 ? y : c1, bx = x + w < c2 ? x + w : c2, by = y + h < c3 ? y + h : c3; if (bx <= ax || by <= ay) return; fb_set_clip(ax, ay, bx - ax, by - ay); }
    p_ejes(x, y, w, h, g->a, g->b, g->y0, g->y1, T);
    int hay = 0, px0 = 0, py0 = 0;
    for (int i = 0; i < PB_NS; i++) {
        if (!f64_is_finite(g->ys[i])) { hay = 0; continue; }
        int px = x + (int)(((int64_t)i * (w - 1)) / (PB_NS - 1)), py = a_px(g->ys[i], g->y0, g->y1, y, h, 1);
        if (py < y - 4 * h) py = y - 4 * h;
        if (py > y + 5 * h) py = y + 5 * h;
        if (hay && !((py0 < y - h && py > y + 2 * h) || (py < y - h && py0 > y + 2 * h))) fb_line_aa(px0 * 16, py0 * 16, px * 16, py * 16, 40, 0xFF000000u | T->curva);
        px0 = px; py0 = py; hay = 1;
    }
    fb_set_clip(c0, c1, c2 - c0, c3 - c1);
}
static void p_dibuja_fig(const struct pb_fig *g, int x, int y, int w, int h, const struct p_tema *T)
{
    int32_t c0, c1, c2, c3; fb_get_clip(&c0, &c1, &c2, &c3);
    { int ax = x > c0 ? x : c0, ay = y > c1 ? y : c1, bx = x + w < c2 ? x + w : c2, by = y + h < c3 ? y + h : c3; if (bx <= ax || by <= ay) return; fb_set_clip(ax, ay, bx - ax, by - ay); }
    /* la caja de los puntos, con la misma escala en los dos ejes (que un cuadrado sea un cuadrado) */
    f64 lx = g->x[0], hx = g->x[0], ly = g->y[0], hy = g->y[0];
    for (int i = 1; i < g->n; i++) { if (f64_lt(g->x[i], lx)) lx = g->x[i]; if (f64_lt(hx, g->x[i])) hx = g->x[i]; if (f64_lt(g->y[i], ly)) ly = g->y[i]; if (f64_lt(hy, g->y[i])) hy = g->y[i]; }
    if (g->tipo == PB_FIG_CIRCULO) { lx = f64_sub(g->x[0], g->r); hx = f64_add(g->x[0], g->r); ly = f64_sub(g->y[0], g->r); hy = f64_add(g->y[0], g->r); }
    if (f64_lt(0, lx)) lx = 0;
    if (f64_lt(0, ly)) ly = 0;
    if (f64_lt(hx, 0)) hx = 0;
    if (f64_lt(hy, 0)) hy = 0;
    f64 dx = f64_sub(hx, lx), dy = f64_sub(hy, ly);
    if (!f64_lt(0, dx)) dx = F64_ONE;
    if (!f64_lt(0, dy)) dy = F64_ONE;
    f64 m = f64_mul(f64_parse("0.15", 0), f64_lt(dx, dy) ? dy : dx);
    lx = f64_sub(lx, m); hx = f64_add(lx, f64_add(dx, f64_mul(m, f64_from_i64(2)))); ly = f64_sub(ly, m); hy = f64_add(ly, f64_add(dy, f64_mul(m, f64_from_i64(2))));
    dx = f64_sub(hx, lx); dy = f64_sub(hy, ly);
    /* unidades por pixel iguales: se agranda el eje que se queda corto */
    f64 ux = f64_div(dx, f64_from_i64(w)), uy = f64_div(dy, f64_from_i64(h));
    if (f64_lt(ux, uy)) { f64 nd = f64_mul(uy, f64_from_i64(w)), c = f64_div(f64_add(lx, hx), f64_from_i64(2)); lx = f64_sub(c, f64_div(nd, f64_from_i64(2))); hx = f64_add(c, f64_div(nd, f64_from_i64(2))); }
    else { f64 nd = f64_mul(ux, f64_from_i64(h)), c = f64_div(f64_add(ly, hy), f64_from_i64(2)); ly = f64_sub(c, f64_div(nd, f64_from_i64(2))); hy = f64_add(c, f64_div(nd, f64_from_i64(2))); }
    p_ejes(x, y, w, h, lx, hx, ly, hy, T);
    int px[PB_FPTS + 1], py[PB_FPTS + 1];
    px[0] = x + w / 2; py[0] = y + h / 2;
    if (g->n < 1) { fb_set_clip(c0, c1, c2 - c0, c3 - c1); return; }
    for (int i = 0; i < g->n; i++) { px[i] = a_px(g->x[i], lx, hx, x, w, 0); py[i] = a_px(g->y[i], ly, hy, y, h, 1); }
    uint32_t col = 0xFF000000u | T->borde;
    if (g->tipo == PB_FIG_POLIGONO) {
        /* relleno: barrido por filas (poligonos simples) */
        int ymin = py[0], ymax = py[0]; for (int i = 1; i < g->n; i++) { if (py[i] < ymin) ymin = py[i]; if (py[i] > ymax) ymax = py[i]; }
        for (int yy = ymin; yy <= ymax; yy++) {
            int xs[PB_FPTS * 2], nx = 0;
            for (int i = 0; i < g->n; i++) {
                int j = (i + 1) % g->n; int ya = py[i], yb = py[j];
                if (ya == yb) continue;
                if ((yy >= ya && yy < yb) || (yy >= yb && yy < ya)) { if (nx < PB_FPTS * 2) xs[nx++] = px[i] + (int)((int64_t)(yy - ya) * (px[j] - px[i]) / (yb - ya)); }
            }
            for (int a = 1; a < nx; a++) { int v = xs[a], b = a; while (b > 0 && xs[b - 1] > v) { xs[b] = xs[b - 1]; b--; } xs[b] = v; }
            for (int a = 0; a + 1 < nx; a += 2) fb_fill_rect_alpha(xs[a], yy, xs[a + 1] - xs[a], 1, T->relleno);
        }
        for (int i = 0; i < g->n; i++) { int j = (i + 1) % g->n; fb_line_aa(px[i] * 16, py[i] * 16, px[j] * 16, py[j] * 16, 40, col); }
    } else if (g->tipo == PB_FIG_CIRCULO) {
        int rx = a_px(f64_add(g->x[0], g->r), lx, hx, x, w, 0) - px[0];
        int x0 = px[0] + rx, y0 = py[0];
        static const int16_t T24[25] = { 0, 654, 1305, 1951, 2588, 3214, 3827, 4423, 5000, 5556, 6088, 6593, 7071, 7518, 7934, 8315, 8660, 8969, 9239,
                                         9469, 9659, 9808, 9914, 9979, 10000 };     /* sin(k * 3,75 grados) * 10000 */
        for (int k = 1; k <= 96; k++) {
            int a = k % 96, q = a / 24, r = a % 24, sn, cs;
            if (q == 0) { sn = T24[r]; cs = T24[24 - r]; } else if (q == 1) { sn = T24[24 - r]; cs = -T24[r]; }
            else if (q == 2) { sn = -T24[r]; cs = -T24[24 - r]; } else { sn = -T24[24 - r]; cs = T24[r]; }
            int x1 = px[0] + rx * cs / 10000, y1 = py[0] - rx * sn / 10000;
            fb_line_aa(x0 * 16, y0 * 16, x1 * 16, y1 * 16, 40, col);
            x0 = x1; y0 = y1;
        }
        fb_line_aa(px[0] * 16, py[0] * 16, (px[0] + rx) * 16, py[0] * 16, 24, 0x80000000u | T->eti);
    } else if (g->tipo == PB_FIG_SEGMENTO) {
        for (int i = 0; i + 1 < g->n; i++) fb_line_aa(px[i] * 16, py[i] * 16, px[i + 1] * 16, py[i + 1] * 16, 40, col);
    }
    for (int i = 0; i < g->n; i++) {
        fb_fill_rrect_aa(px[i] - 4, py[i] - 4, 8, 8, 4, 0xFF000000u | T->punto);
        if (g->et[i][0]) tx(px[i] + 7, py[i] - 20, 18, g->et[i], 13, T->ejes, WF_BOLD);
    }
    fb_set_clip(c0, c1, c2 - c0, c3 - c1);
}
static void p_pinta_md(int ox, int oy, int y0, int y1)
{
    for (int i = 0; i < g_po.nops; i++) {
        const struct md_op *p = &g_po.ops[i];
        switch (p->type) {
        case MD_TEXT: { int y = oy + p->y; if (y + p->px < y0 || y - p->px > y1) break; wf_draw(ox + p->x, y, g_po.pool + p->s, p->n, p->px, p->rgb & 0xFFFFFF, p_fl(p->fl), 255); break; }
        case MD_RECT: { if (oy + p->y > y1 || oy + p->y + p->h < y0) break; uint32_t al = p->rgb >> 24; if (!al) al = 255; fb_fill_rrect_aa(ox + p->x, oy + p->y, p->w, p->h, p->px, (al << 24) | (p->rgb & 0xFFFFFF)); break; }
        case MD_STROKE: if (oy + p->y > y1 || oy + p->y + p->h < y0) break; fb_stroke_rrect_aa(ox + p->x, oy + p->y, p->w, p->h, p->px, 0xFF000000u | p->rgb); break;
        case MD_LINE: { int ya = oy + p->y / 16, yb = oy + (p->y + p->h) / 16; if ((ya < y0 && yb < y0) || (ya > y1 && yb > y1)) break; uint32_t al = p->rgb >> 24; if (!al) al = 255;
            fb_line_aa(ox * 16 + p->x, oy * 16 + p->y, ox * 16 + p->x + p->w, oy * 16 + p->y + p->h, p->px, (al << 24) | (p->rgb & 0xFFFFFF)); break; }
        case MD_IMG: {                                                   /* SOMA_465 */
            int x = ox + p->x, y = oy + p->y; if (y > y1 || y + p->h < y0) break;
            int g, k = p_fig_n(g_po.pool + p->s, (int)p->n, &g);
            if (k < 0) break;
            fb_fill_rrect_aa(x - 1, y - 1, p->w + 2, p->h + 2, 8, 0xFF243043u);
            if (g && k < g_pv->ng && g_pv->g[k].ok) p_dibuja_graf(&g_pv->g[k], x, y, p->w, p->h, &P_OSCURO);
            else if (!g && k < g_pv->nfg && g_pv->fg[k].ok) p_dibuja_fig(&g_pv->fg[k], x, y, p->w, p->h, &P_OSCURO);
            break;
        }
        default: break;
        }
    }
}
/* el estado de cada una de las siete fases: 0 pendiente, 1 en marcha, 2 hecha, 3 fallo */
static void p_fases(const struct pb *P, int *st)
{
    for (int i = 0; i < 7; i++) st[i] = 0;
    int a = -1;
    switch (P->fase) {
    case PB_NADA: return;
    case PB_PLANTEANDO: a = P->nc ? 3 : P->np ? 2 : P->nd ? 1 : 0; break;
    case PB_CORRIGIENDO: a = 2; break;
    case PB_DATOS: case PB_CALCULANDO: a = 4; break;
    case PB_COMPROBANDO: a = 5; break;
    case PB_REDACTANDO: a = 6; break;
    case PB_HECHO: for (int i = 0; i < 7; i++) st[i] = 2; return;
    case PB_FALLO: {
        int k = 0;
        if (P->tipo[0] || P->obj[0]) k = 1;
        if (P->nd) k = 2;
        if (P->np) k = 4;
        for (int i = 0; i < P->np; i++) if (P->p[i].est) k = 4;
        for (int i = 0; i < P->nc; i++) if (P->c[i].est) k = 5;
        for (int i = 0; i < k; i++) st[i] = 2;
        st[k < 7 ? k : 6] = 3; return;
    }
    default: return;
    }
    for (int i = 0; i < a; i++) st[i] = 2;
    st[a] = 1;
}
static void p_check(int cx, int cy, uint32_t col)
{
    fb_line_aa((cx - 5) * 16, cy * 16, (cx - 1) * 16, (cy + 4) * 16, 40, 0xFF000000u | col);
    fb_line_aa((cx - 1) * 16, (cy + 4) * 16, (cx + 6) * 16, (cy - 4) * 16, 40, 0xFF000000u | col);
}
static void p_rail(int x, int y, int w, int h)
{
    rect(x, y, w, h, 0x000E1422u); rect(x, y + h - 1, w, 1, K_LINE);
    int st[7]; p_fases(g_pv, st);
    int m = 58, paso = (w - 2 * m) / 6, cy = y + 20;
    uint32_t t = (uint32_t)timer_get_uptime_ms();
    for (int i = 0; i < 6; i++) {                                         /* las uniones */
        int x0 = x + m + i * paso + 12, x1 = x + m + (i + 1) * paso - 12;
        rect(x0, cy - 1, x1 - x0, 3, st[i + 1] ? 0x00A68A10u : 0x00243043u);
        if (st[i] == 2 && st[i + 1] == 1) {                              /* lo que avanza: una luz que corre por la union */
            int p = (int)((t / 18u) % (uint32_t)(x1 - x0 > 1 ? x1 - x0 : 1));
            fb_fill_rrect_aa(x0 + p - 10 < x0 ? x0 : x0 + p - 10, cy - 1, 20, 3, 1, 0xFFFDE68Au);
        }
    }
    for (int i = 0; i < 7; i++) {
        int cx = x + m + i * paso;
        if (st[i] == 2) { fb_fill_rrect_aa(cx - 11, cy - 11, 22, 22, 11, 0xFFFACC15u); p_check(cx, cy, 0x000C111Bu); }
        else if (st[i] == 3) { fb_fill_rrect_aa(cx - 11, cy - 11, 22, 22, 11, 0xFFF87171u); fb_line_aa((cx - 4) * 16, (cy - 4) * 16, (cx + 4) * 16, (cy + 4) * 16, 40, 0xFF0C111Bu); fb_line_aa((cx + 4) * 16, (cy - 4) * 16, (cx - 4) * 16, (cy + 4) * 16, 40, 0xFF0C111Bu); }
        else if (st[i] == 1) {
            int f = (int)((t / 40u) % 25u); int r = 11 + (f < 13 ? f : 25 - f) / 3;     /* late */
            fb_fill_rrect_aa(cx - r - 3, cy - r - 3, 2 * (r + 3), 2 * (r + 3), r + 3, 0x40FACC15u);
            fb_fill_rrect_aa(cx - 11, cy - 11, 22, 22, 11, 0xFF3A3410u); fb_stroke_rrect_aa(cx - 11, cy - 11, 22, 22, 11, 0xFFFACC15u);
            char d[2] = { (char)('1' + i), 0 }; tx(cx - tw(d, 12, WF_BOLD) / 2, cy - 11, 22, d, 12, K_ACC, WF_BOLD);
        } else {
            fb_fill_rrect_aa(cx - 11, cy - 11, 22, 22, 11, 0xFF131A27u); fb_stroke_rrect_aa(cx - 11, cy - 11, 22, 22, 11, 0xFF3A4558u);
            char d[2] = { (char)('1' + i), 0 }; tx(cx - tw(d, 12, 0) / 2, cy - 11, 22, d, 12, K_DIM, 0);
        }
        int lw = tw(P_FASES[i], 11, st[i] == 1 ? WF_BOLD : 0);
        tx(cx - lw / 2, cy + 13, 18, P_FASES[i], 11, st[i] == 1 ? K_ACC : st[i] == 2 ? K_TXT : st[i] == 3 ? K_RED : K_DIM, st[i] == 1 ? WF_BOLD : 0);
    }
}
static void p_estado(char *m, uint32_t cap)
{
    const struct pb *P = g_pv; m[0] = 0;
    uint32_t sg = problema_segundos();
    char s[16]; s[0] = 0; { uint32_t v = sg; char r[12]; int k = 0; do { r[k++] = (char)('0' + v % 10); v /= 10; } while (v && k < 10); int j = 0; while (k) s[j++] = r[--k]; s[j] = 0; }
    switch (P->fase) {
    case PB_NADA: cpy(m, "Escribe el enunciado (o elige un ejemplo) y pulsa Resolver. La IA dirige; las cuentas, todas, las hace la calculadora exacta.", (int)cap); return;
    case PB_PLANTEANDO: cpy(m, "La IA est\303\241 planteando el problema (no calcula nada: solo lo dirige)\342\200\246 ", (int)cap); break;
    case PB_CORRIGIENDO: cpy(m, "SOMA ha encontrado fallos en el plan y la IA lo est\303\241 corrigiendo\342\200\246 ", (int)cap); break;
    case PB_DATOS: cpy(m, "Pasando los datos a la calculadora: ", (int)cap); if (P->actual < P->nd) cat(m, P->d[P->actual].sim, (int)cap); cat(m, "\342\200\246 ", (int)cap); break;
    case PB_CALCULANDO: { cpy(m, "La calculadora exacta hace el paso ", (int)cap); char d[24]; d[0] = 0; char r[12]; int v = P->actual + 1, k = 0; do { r[k++] = (char)('0' + v % 10); v /= 10; } while (v && k < 10); int j = 0; while (k) d[j++] = r[--k]; d[j] = 0; cat(m, d, (int)cap); cat(m, " de ", (int)cap); v = P->np; k = 0; do { r[k++] = (char)('0' + v % 10); v /= 10; } while (v && k < 10); j = 0; while (k) d[j++] = r[--k]; d[j] = 0; cat(m, d, (int)cap); cat(m, "\342\200\246 ", (int)cap); break; }
    case PB_COMPROBANDO: cpy(m, "Comprobando el resultado con la calculadora\342\200\246 ", (int)cap); break;
    case PB_REDACTANDO: cpy(m, "La IA redacta la respuesta con los resultados de la calculadora\342\200\246 ", (int)cap); break;
    case PB_HECHO: {
        cpy(m, "Resuelto", (int)cap);
        uint32_t ms = P->ms_total / 1000u; if (ms) { char d[12]; int k = 0; char r[12]; do { r[k++] = (char)('0' + ms % 10); ms /= 10; } while (ms && k < 10); int j = 0; while (k) d[j++] = r[--k]; d[j] = 0; cat(m, " en ", (int)cap); cat(m, d, (int)cap); cat(m, " s", (int)cap); }
        cat(m, "  \302\267  todas las cuentas, con la calculadora exacta  \302\267  Copiar: el cuaderno en Markdown con LaTeX", (int)cap);
        return;
    }
    case PB_FALLO: cpy(m, "No se ha podido: ", (int)cap); cat(m, P->err, (int)cap); return;
    default: return;
    }
    cat(m, s, (int)cap); cat(m, " s", (int)cap);
    const char *pen = problema_pensando();
    if ((P->fase == PB_PLANTEANDO || P->fase == PB_REDACTANDO || P->fase == PB_CORRIGIENDO) && pen[0]) { cat(m, "   \302\267   piensa: \302\253", (int)cap); cat(m, pen, (int)cap); cat(m, "\302\273", (int)cap); }
}
static void p_vacio(int x, int y, int w, int h)
{
    (void)h;
    tx(x + 24, y + 18, 26, "Problemas resueltos paso a paso", 18, K_TXT, WF_BOLD);
    static const char *const L[] = {
        "Escribe un problema de matem\303\241ticas o de f\303\255sica tal como te lo ponen en clase.",
        "La IA lo plantea, recoge los datos, prepara los pasos y c\303\263mo comprobarlo, pero no hace ninguna cuenta:",
        "cada operaci\303\263n la hace la calculadora exacta de SOMA y lo ves aqu\303\255 en directo, con las f\303\263rmulas.",
        "Al final se comprueba el resultado y la IA te explica la soluci\303\263n con los valores calculados." };
    for (int i = 0; i < 4; i++) tx(x + 24, y + 52 + i * 22, 22, L[i], 13, i == 2 ? 0x00FDE68Au : 0x00A5B4CBu, 0);
    tx(x + 24, y + 150, 22, "Ejemplos (clic para usarlo):", 12, K_DIM, WF_BOLD);
    int yy = y + 176;
    for (int i = 0; i < P_NEJ && yy + 30 < y + h; i++) {
        int ww = w - 48;
        fb_fill_rrect_aa(x + 24, yy, ww, 28, 8, 0xFF131C2Du);
        fb_set_clip(x + 30, yy, ww - 12, 28);
        tx(x + 36, yy, 28, P_EJ[i], 12, K_TXT, 0);
        fb_set_clip(x, y, w, h);
        hit(x + 24, yy, ww, 28, H_PEJ, i);
        yy += 34;
    }
}
static void p_render(int x, int y, int w, int h, int focused)
{
    if (!p_mem()) { tx(x + 20, y + 20, 30, "Sin memoria para el modo Problemas.", 14, K_RED, 0); return; }
    (void)problema_vista(g_pv, 0);
    int ocupado = problema_ocupado();
    /* el enunciado y los botones */
    int ey = y + 8, eh = 84, bw = 204;
    tf_render(&g_tp, x + 12, ey, w - 24 - bw - 10, eh, focused && g_pfoco, "Escribe aqu\303\255 el enunciado del problema (Intro: resolver; May\303\272s+Intro: nueva l\303\255nea)", K_TXT);
    hit(x + 12, ey, w - 24 - bw - 10, eh, H_PCAMPO, 0);
    int bx = x + w - 12 - bw;
    fb_fill_rrect_aa(bx, ey, bw, 40, 9, ocupado ? 0xFF3A1F25u : 0xFF8A6D0Au);
    { const char *t = ocupado ? "Detener" : "Resolver"; tx(bx + (bw - tw(t, 14, WF_BOLD)) / 2, ey, 40, t, 14, 0x00FFFFFFu, WF_BOLD); hit(bx, ey, bw, 40, H_PBTN, ocupado ? 2 : 1); }
    {                                                                     /* Ejemplo, Copiar y Maquetar (SOMA_465: al Maquetador, de ahi a PDF) */
        static const char *const B[3] = { "Ejemplo", "Copiar", "Maquetar" };
        int b3 = (bw - 12) / 3;
        for (int i = 0; i < 3; i++) {
            int on = i == 0 || (i == 1 && g_pv->fase) || (i == 2 && g_pv->fase == PB_HECHO);
            int xx = bx + i * (b3 + 6);
            fb_fill_rrect_aa(xx, ey + 46, b3, 38, 8, i == 2 && on ? 0xFF1E3A5Fu : 0xFF151E2Eu);
            tx(xx + (b3 - tw(B[i], 12, 0)) / 2, ey + 46, 38, B[i], 12, on ? (i == 2 ? K_ACC2 : K_TXT) : K_DIM, 0);
            hit(xx, ey + 46, b3, 38, H_PBTN, 3 + i);
        }
    }
    /* las fases */
    int ry = ey + eh + 8;
    p_rail(x, ry, w, 54);
    /* el cuaderno */
    int pie = 30;
    int cy = ry + 54, ch = h - (cy - y) - pie;
    int cx = x, cw = w;
    g_pcx = cx; g_pcy = cy; g_pcw = cw; g_pch = ch;
    rect(cx, cy, cw, ch, 0x00090D16u);
    fb_set_clip(cx, cy, cw, ch);
    if (g_pv->fase == PB_NADA) p_vacio(cx, cy, cw, ch);
    else {
        int colw = cw - 56; if (colw > 860) colw = 860;
        int ox = cx + (cw - colw) / 2;
        p_maqueta(colw);
        int maxsc = g_ph + 40 - ch; if (maxsc < 0) maxsc = 0;
        if (g_pauto) g_psc = maxsc;
        if (g_psc > maxsc) g_psc = maxsc;
        if (g_psc < 0) g_psc = 0;
        p_pinta_md(ox, cy + 16 - g_psc, cy, cy + ch);
        if (maxsc > 0) {                                                 /* barra de desplazamiento */
            int th = ch * ch / (g_ph + 40); if (th < 30) th = 30;
            int ty = cy + (ch - th) * g_psc / (maxsc ? maxsc : 1);
            fb_fill_rrect_aa(cx + cw - 8, ty, 4, th, 2, 0x8094A3B8u);
        }
    }
    fb_reset_clip();
    /* el pie: lo que se hace ahora */
    int py = y + h - pie;
    rect(x, py, w, pie, K_BAR);
    char m[700]; p_estado(m, sizeof m);
    int aviso = g_pmsg[0] && timer_get_uptime_ms() - g_pmsg_t < 9000 && !ocupado;
    if (aviso) cpy(m, g_pmsg, sizeof m);
    fb_set_clip(x, py, w, pie);
    uint32_t col = aviso ? K_ACC2 : g_pv->fase == PB_FALLO ? K_RED : g_pv->fase == PB_HECHO ? K_OK : ocupado ? K_ACC : K_DIM;
    tx(x + 14, py, pie, m, 12, col, 0);
    fb_reset_clip();
}
static void p_resuelve(void)
{
    if (!p_mem() || problema_ocupado()) return;
    const char *t = g_pbuf; while (*t == ' ' || *t == '\n') t++;
    if (!*t) { cpy(g_msg, "Escribe el enunciado.", sizeof g_msg); return; }
    if (problema_pide(t)) { cpy(g_msg, "No se pudo empezar (sin memoria).", sizeof g_msg); return; }
    g_pauto = 1; g_psc = 0; g_pver_md = 0xFFFFFFFFu;
}
static void p_copia(void)
{
    if (!p_mem() || !g_pv->fase) return;
    uint32_t n = pb_cuaderno_ex(g_pv, g_pmd, PMD, 0);
    g_pver_md = 0xFFFFFFFFu;                                             /* el cuaderno de la pantalla, otra vez con sus imagenes */
    char *b = (char *)kmalloc(n + PB_ENUN + 64); if (!b) return;
    b[0] = 0; cpy(b, "**Problema.** ", (int)(n + PB_ENUN + 64)); cat(b, g_pv->enun, (int)(n + PB_ENUN + 64)); cat(b, "\n\n", (int)(n + PB_ENUN + 64)); cat(b, g_pmd, (int)(n + PB_ENUN + 64));
    clip_set_text(b, 0); kfree(b);
}
/* ---------------------------------------------------------------- SOMA_465: al Maquetador (LaTeX con las formulas y las graficas en PNG) */
#define PX_W 960
#define PX_H 540
static char g_pimg[PB_MAXG + PB_MAXF][96];
static const char *p_img_nombre(int i, void *u) { (void)u; return i >= 0 && i < PB_MAXG + PB_MAXF && g_pimg[i][0] ? g_pimg[i] : 0; }
static void p_nombre_base(const char *enun, char *o, int cap)          /* "problema_se_deja_caer_una" */
{
    cpy(o, "problema", cap);
    int palabras = 0, k = (int)sl(o), en = 0;
    for (const unsigned char *q = (const unsigned char *)enun; *q && palabras < 5 && k + 2 < cap; q++) {
        int c = *q;
        if (c == 0xC3 && q[1]) { int d = q[1]; c = (d == 0xA1 || d == 0x81) ? 'a' : (d == 0xA9 || d == 0x89) ? 'e' : (d == 0xAD || d == 0x8D) ? 'i' : (d == 0xB3 || d == 0x93) ? 'o' : (d == 0xBA || d == 0x9A || d == 0xBC) ? 'u' : (d == 0xB1 || d == 0x91) ? 'n' : 0; q++; }
        else if (c >= 0x80) c = 0;
        if (c >= 'A' && c <= 'Z') c += 32;
        if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')) { if (!en) { o[k++] = '_'; en = 1; } o[k++] = (char)c; }
        else if (en) { en = 0; palabras++; }
    }
    o[k] = 0;
}
static int p_png(const char *ruta, int k)                               /* la grafica (k < ng) o la figura k - ng, en claro */
{
    uint32_t *buf = (uint32_t *)kmalloc((uint32_t)PX_W * PX_H * 4u);
    size_t cap = (size_t)PX_W * PX_H * 4 + 4096;
    uint8_t *out = (uint8_t *)kmalloc((uint32_t)cap); void *wk = kmalloc((uint32_t)png_work_size(PX_W, PX_H));
    int r = -1;
    if (buf && out && wk) {
        fb_target_begin(buf, PX_W, PX_H);
        rect(0, 0, PX_W, PX_H, 0x00FFFFFFu);
        if (k < g_pv->ng) p_dibuja_graf(&g_pv->g[k], 24, 20, PX_W - 48, PX_H - 40, &P_CLARO);
        else p_dibuja_fig(&g_pv->fg[k - g_pv->ng], 24, 20, PX_W - 48, PX_H - 40, &P_CLARO);
        fb_target_end();
        size_t n = png_encode_rgb(buf, PX_W, PX_H, out, cap, wk);
        if (n > 0 && vfs_write(ruta, (const char *)out, (uint32_t)n) >= 0) r = 0;
    }
    if (buf) kfree(buf);
    if (out) kfree(out);
    if (wk) kfree(wk);
    return r;
}
static void p_exporta(void)
{
    if (!p_mem() || g_pv->fase != PB_HECHO) { cpy(g_pmsg, "Primero hay que resolver el problema.", sizeof g_pmsg); g_pmsg_t = timer_get_uptime_ms(); return; }
    char dir[200], base[80], ruta[300];
    p_carpeta(dir, sizeof dir); p_nombre_base(g_pv->enun, base, sizeof base);
    int nimg = 0;
    for (int k = 0; k < PB_MAXG + PB_MAXF; k++) g_pimg[k][0] = 0;
    for (int k = 0; k < g_pv->ng + g_pv->nfg && k < PB_MAXG + PB_MAXF; k++) {
        int ok = k < g_pv->ng ? g_pv->g[k].ok : g_pv->fg[k - g_pv->ng].ok;
        if (!ok) continue;
        char nom[96]; cpy(nom, base, sizeof nom); cat(nom, "_fig", sizeof nom); { char d[4] = { (char)('1' + k), 0, 0, 0 }; cat(nom, d, sizeof nom); } cat(nom, ".png", sizeof nom);
        cpy(ruta, dir, sizeof ruta); cat(ruta, "/", sizeof ruta); cat(ruta, nom, sizeof ruta);
        if (!p_png(ruta, k)) { cpy(g_pimg[k], nom, sizeof g_pimg[k]); nimg++; }
    }
    uint32_t cap = 96u * 1024u; char *t = (char *)kmalloc(cap);
    if (!t) { cpy(g_pmsg, "Sin memoria para exportar.", sizeof g_pmsg); g_pmsg_t = timer_get_uptime_ms(); return; }
    uint32_t n = pb_latex(g_pv, t, cap, p_img_nombre, 0);
    cpy(ruta, dir, sizeof ruta); cat(ruta, "/", sizeof ruta); cat(ruta, base, sizeof ruta); cat(ruta, ".tex", sizeof ruta);
    int bien = n && vfs_write(ruta, t, n) >= 0;
    kfree(t);
    if (!bien) { cpy(g_pmsg, "No se pudo guardar el documento.", sizeof g_pmsg); g_pmsg_t = timer_get_uptime_ms(); return; }
    cpy(g_pmsg, "Guardado en ", sizeof g_pmsg); cat(g_pmsg, ruta, sizeof g_pmsg);
    if (nimg) { cat(g_pmsg, " (con ", sizeof g_pmsg); char d[4] = { (char)('0' + nimg), 0, 0, 0 }; cat(g_pmsg, d, sizeof g_pmsg); cat(g_pmsg, nimg == 1 ? " figura)" : " figuras)", sizeof g_pmsg); }
    cat(g_pmsg, p_abre_maquetador ? ": se abre en el Maquetador, desde donde se exporta a PDF." : ".", sizeof g_pmsg);
    g_pmsg_t = timer_get_uptime_ms();
    if (p_abre_maquetador) p_abre_maquetador(ruta);
}
static void p_accion(int a)
{
    switch (a) {
    case 1: g_pmsg[0] = 0; p_resuelve(); break;
    case 2: problema_cancela(); break;
    case 3: if (p_mem()) { tf_set(&g_tp, P_EJ[g_pej % P_NEJ]); g_pej++; g_pfoco = 1; } break;
    case 4: p_copia(); cpy(g_pmsg, "Copiado el cuaderno (Markdown con f\303\263rmulas LaTeX).", sizeof g_pmsg); g_pmsg_t = timer_get_uptime_ms(); break;
    case 5: p_exporta(); break;
    }
}
static int p_tick(void)
{
    if (!p_mem()) return 0;
    struct pb *P = g_pv;
    int ocupado = problema_ocupado();
    uint32_t mk = (uint32_t)ocupado * 7u + (uint32_t)P->fase;
    if (problema_vista(P, 0)) mk += P->ver * 31u + (uint32_t)P->np * 131u + (uint32_t)P->nd * 17u + (uint32_t)sl(P->tipo);
    if (ocupado) mk += (uint32_t)(timer_get_uptime_ms() / 60u);           /* la fase en marcha late */
    if (mk != g_pmarca) { g_pmarca = mk; return 1; }
    return 0;
}
static int p_key(char ch, int ctrl, int shift)
{
    int c = (uint8_t)ch;
    if (c == 27) { if (problema_ocupado()) { problema_cancela(); return 1; } if (!g_pbuf[0]) return 0; tf_set(&g_tp, ""); return 1; }
    if ((c == 13 || c == 10) && !shift) { p_resuelve(); return 1; }
    if (c == 16 && !g_pfoco) { g_pauto = 0; g_psc -= 40; return 1; }
    if (c == 14 && !g_pfoco) { g_psc += 40; return 1; }
    tf_key(&g_tp, ch, ctrl, shift);
    return 1;
}
/* desde el orbe: se abre en Problemas con el enunciado (lo resuelve quien llama, con problema_resuelve_aqui) */
void calc_app_problema(const char *enun)
{
    calc_app_init(); if (!g_init || !p_mem()) return;
    g_modo = 4; guarda_conf();
    tf_set(&g_tp, enun ? enun : "");
    g_pauto = 1; g_psc = 0; g_pver_md = 0xFFFFFFFFu;
    ++g_ver;
}
