/* gui_panel.c: SOMA_484_HZ_PANEL: el panel lateral de SOMA.
 * NO se compila por separado: lo incluye src/ui/gui.c despues de gui_horizonte.c (usa Inicio, el catalogo, la barra, el estado de
 * SOMA y el maquetador de respuestas del orbe, gui_prompter.c).
 *
 * Con Horizonte, SOMA ya no vive en el fondo del escritorio: la tecla Windows (o el campo de la barra, o el orbe de la barra, o
 * empezar a escribir con el escritorio vacio) abre un panel a la izquierda, de arriba abajo hasta la barra. En pantallas anchas las
 * ventanas se apartan a la derecha (se estrechan en proporcion, las columnas siguen siendo columnas) y al cerrar el panel vuelven a su
 * sitio exacto; en pantallas estrechas el panel va por encima, con un velo. El panel tiene:
 *   - arriba, el orbe pequeno, «SOMA» y lo que esta haciendo (lo mismo que la barra), y una X;
 *   - el campo «Escribe o preguntale a SOMA»: lo escrito busca aplicaciones (catalogo de Inicio, sin IA) y ofrece preguntarselo a SOMA;
 *   - sin escribir: las ocho categorias, «Todas las aplicaciones», «Lo que tienes abierto» y el recorrido; o la conversacion:
 *     la pregunta, la barra de fases, la respuesta con formato (el mismo maquetador del orbe) y Copiar, Guardar en Documentos, Parar.
 * Preguntar a SOMA no cierra el panel: la respuesta llega en el. Si se cierra antes, la barra dice «respuesta lista» y su orbe (o la
 * tecla Windows) vuelve a abrir el panel en la conversacion. El fondo ya no tiene orbe animado: el escritorio vacio es negro con una
 * indicacion discreta, y su latido baja a 4 por segundo (gui.c).
 * 'escritorio lateral off' vuelve al Inicio centrado y al orbe minimo de fondo (linea PANEL de /etc/escritorio.conf); Horizonte
 * apagado es el escritorio de siempre. 'escritorio lateral prueba' comprueba que las ventanas se apartan y vuelven a su sitio exacto. */
#include "acceso.h"

#define HZP_MAXV 32                                      /* ventanas que se pueden apartar (her_windows tiene menos) */
#define HZP_FILAS 48
_Static_assert(HZP_FILAS >= HZ_INI_FILAS && HZP_FILAS >= HZ_CATALOGO_N + 1, "el panel copia las filas de Inicio");   /* SOMA_644_LANZADORES */
static struct { uint32_t wid; int32_t x, y, w, h; } hzp_guarda[HZP_MAXV];
static int hzp_ng;                                       /* ventanas apartadas */
static int hzp_empuja;                                   /* 1 = ventanas apartadas; 0 = panel por encima */
static char hzp_letras[16]; static int hzp_nletras;      /* lo tecleado en el escritorio vacio antes de que se abra */
static uint64_t hzp_turno_ms;                            /* cuando se pregunto por ultima vez desde el panel */

enum { HZPV_APPS = 0, HZPV_CONV };
enum { HZPB_NADA = 0, HZPB_COPIAR, HZPB_GUARDAR, HZPB_PARAR, HZPB_NUEVA };
struct hz_panel {
    struct hz_inicio I;                                  /* el campo, la categoria y lo elegido (los de Inicio) */
    int vista, todas, nf, sel, prim, filas_vis;
    struct hz_fila f[HZP_FILAS];
    struct hz_rect r, cerrar, campo, tab[2], tiles[HZC_N], links[4], fila0, boton[4];
    int boton_t[4], nboton, nlinks, link_t[4];   /* SOMA_501_FONDO: 4 enlaces */
    int32_t cuerpo_y, cuerpo_h;
    /* SOMA_496_COLA: la pregunta «¿que hago con esto?» (SOMA ocupada), la franja de la cola y una respuesta guardada a la vista */
    int duda, nduda, duda_t[3], duda_rec; struct hz_rect duda_b[3];
    int ncola; uint32_t cola_id[4]; struct hz_rect cola_ver[4], cola_x[4];
    uint32_t ver_id; int ver_prim, ver_nl, ver_vis; struct hz_rect ver_cerrar, ver_copiar;
};

static void hzp_letra_previa(char c) { if (hzp_nletras + 1 < (int)sizeof hzp_letras) hzp_letras[hzp_nletras++] = c; }   /* SOMA_951_USO_DIARIO */
static void hzp_pide_letra(char c)
{
    if (hzp_nletras + 1 < (int)sizeof hzp_letras) hzp_letras[hzp_nletras++] = c;
    hz_super_pedido = 1;
}

static int32_t hzp_ancho(uint32_t W)
{
    int32_t w = (int32_t)W * 23 / 100;
    if (w < 360) w = 360;
    if (w > 480) w = 480;
    if (w > (int32_t)W - 40) w = (int32_t)W - 40;
    return w;
}

static int hzp_hay_conv(void) { return her_last_q[0] && (her_agent_busy || pr_src_n || her_ans_len); }
static int hzp_ocupada(void) { return g_agent_thr_on && !g_agent_thr_done; }

/* ---- apartar las ventanas a la derecha y devolverlas ---- */
static int hzp_cabe(uint32_t W, uint32_t H, int32_t pw)
{
    struct hz_rect a = hz_area_util(W, H);
    int32_t tw = a.w - pw;
    if (tw < 900) return 0;                                  /* pantalla estrecha: el panel va encima */
    for (int i = 0; i < her_num_windows; ++i) if ((int32_t)her_app_min_w(her_windows[i].app) > tw) return 0;
    return 1;
}
static void hzp_aparta(uint32_t W, uint32_t H, int32_t pw)
{
    struct hz_rect a = hz_area_util(W, H);
    int32_t tx = a.x + pw, tw = a.w - pw;
    hzp_ng = 0;
    for (int i = 0; i < her_num_windows && hzp_ng < HZP_MAXV; ++i) {
        struct her_win_node *v = &her_windows[i];
        hzp_guarda[hzp_ng].wid = v->wid; hzp_guarda[hzp_ng].x = (int32_t)v->x; hzp_guarda[hzp_ng].y = (int32_t)v->y;
        hzp_guarda[hzp_ng].w = (int32_t)v->w; hzp_guarda[hzp_ng].h = (int32_t)v->h; hzp_ng++;
        int32_t x = (int32_t)v->x - a.x, w = (int32_t)v->w;
        int32_t nx = tx + (int32_t)((int64_t)x * tw / (a.w > 0 ? a.w : 1));
        int32_t nw = (int32_t)((int64_t)w * tw / (a.w > 0 ? a.w : 1));
        int32_t mw = (int32_t)her_app_min_w(v->app); if (mw > tw) mw = tw;
        if (nw < mw) nw = mw;
        if (nw > tw) nw = tw;
        if (nx < tx) nx = tx;
        if (nx + nw > tx + tw) nx = tx + tw - nw;
        v->x = (uint32_t)nx; v->w = (uint32_t)nw;
    }
    if (her_num_windows > 0) { const struct her_win_node *t = &her_windows[her_num_windows - 1]; her_win_x = t->x; her_win_y = t->y; her_win_w = t->w; her_win_h = t->h; }
}
static void hzp_devuelve(void)
{
    for (int k = 0; k < hzp_ng; ++k) {
        int i = her_wid_visible(hzp_guarda[k].wid);
        if (i < 0) continue;
        struct her_win_node *v = &her_windows[i];
        v->x = (uint32_t)hzp_guarda[k].x; v->y = (uint32_t)hzp_guarda[k].y; v->w = (uint32_t)hzp_guarda[k].w; v->h = (uint32_t)hzp_guarda[k].h;
    }
    hzp_ng = 0;
    if (her_num_windows > 0) { const struct her_win_node *t = &her_windows[her_num_windows - 1]; her_win_x = t->x; her_win_y = t->y; her_win_w = t->w; her_win_h = t->h; }
}

/* ---- el fondo en calma (render_desktop) ---- */
static void hzp_fondo(uint32_t W, uint32_t H)
{
    if (her_num_windows > 0 || hzp_abierto || hz_mov_ocultando || W < 480u || H < 360u) return;   /* SOMA_498: ni mientras se anima una ventana */
    struct hz_rect a = hz_area_util(W, H);
    int32_t cy = a.y + a.h / 2;
    if (hz_fondo_activo()) {                                 /* SOMA_501_FONDO: sobre un fondo claro, que se lea */
        int32_t tw = si_text_w("SOMA y tus aplicaciones te esperan en el panel de la izquierda", 13, 0) + 60;
        fb_fill_rrect_aa(a.x + (a.w - tw) / 2, cy - 38, tw, 72, 16, 0x99060A12u);
    }
    si_text_c(a.x, cy - 30, a.w, 30, "Pulsa la tecla Windows o empieza a escribir", 16, hz_fondo_activo() ? 0x00C8D3E6u : 0x005B6B88u, 0);
    si_text_c(a.x, cy + 2, a.w, 24, "SOMA y tus aplicaciones te esperan en el panel de la izquierda", 13, hz_fondo_activo() ? 0x0094A3B8u : 0x00414C63u, 0);
}

/* ---- filas ---- */
static void hzp_filas(struct hz_panel *P)
{
    struct hz_inicio *I = &P->I;
    P->nf = 0;
    if (P->todas && hz_q_vacio(I)) {
        P->f[P->nf].tipo = HZF_VOLVER; P->f[P->nf++].ent = -1;
        for (int i = 0; i < HZ_CATALOGO_N && P->nf < HZP_FILAS; ++i) {
            if (her_dock_items[i].app == APP_DESKTOP) continue;
            P->f[P->nf].tipo = HZF_APP; P->f[P->nf++].ent = i;
        }
    } else {
        hz_inicio_filas(I);
        for (int i = 0; i < I->nf; ++i) P->f[P->nf++] = I->f[i];
        if (P->vista == HZPV_CONV) {                         /* en una conversacion, Intro sigue la conversacion */
            for (int i = 1; i < P->nf; ++i) if (P->f[i].tipo == HZF_SOMA) { struct hz_fila s = P->f[i]; for (int k = i; k > 0; --k) P->f[k] = P->f[k - 1]; P->f[0] = s; break; }
        }
    }
    if (P->sel >= P->nf) P->sel = P->nf ? P->nf - 1 : 0;
    if (P->sel < 0) P->sel = 0;
}
static int hzp_lista(const struct hz_panel *P) { return !hz_q_vacio(&P->I) || P->I.cat >= 0 || P->todas; }

/* ---- texto partido en lineas (la pregunta) ---- */
static int hzp_lineas(const char *s, int px, int maxw, char out[][96], int maxl)
{
    int n = 0; uint32_t i = 0;
    while (s[i] && n < maxl) {
        char l[96]; uint32_t ln = 0, ult_esp = 0, ult_i = 0;
        while (s[i] == ' ') ++i;
        uint32_t ini = i;
        while (s[i] && ln + 4 < sizeof l) {
            uint32_t k = i, m = 1; uint8_t b = (uint8_t)s[i];
            if (b >= 0xF0) m = 4; else if (b >= 0xE0) m = 3; else if (b >= 0xC0) m = 2;
            char t[96]; for (uint32_t q = 0; q < ln; ++q) t[q] = l[q];
            for (uint32_t q = 0; q < m && s[k + q]; ++q) t[ln + q] = s[k + q];
            t[ln + m] = 0;
            if (si_text_w(t, px, 0) > maxw) break;
            if (s[i] == ' ') { ult_esp = ln; ult_i = i; }
            for (uint32_t q = 0; q < m && s[i]; ++q) l[ln++] = s[i++];
        }
        if (s[i] && ult_esp > 0 && n + 1 < maxl) { ln = ult_esp; i = ult_i + 1; }
        else if (s[i] && n + 1 >= maxl && ln > 3) { ln -= 3; while (ln > 0 && ((uint8_t)l[ln] & 0xC0) == 0x80) --ln; l[ln++] = '.'; l[ln++] = '.'; l[ln++] = '.'; while (s[i]) ++i; }
        if (i == ini) break;
        l[ln] = 0;
        for (uint32_t q = 0; q <= ln; ++q) out[n][q] = l[q];
        ++n;
    }
    return n;
}

/* ---- dibujo ---- */
#define HZP_FONDO (0xFF000000u | HZ_BARRA_FONDO)          /* SOMA_503_CAJONES: el color de la barra (es su continuacion) */
static void hzp_boton(struct hz_rect b, int icono, const char *t, int fuerte, int activo)
{
    int hov = hz_dentro(b, mouse_x, mouse_y);
    uint32_t f = fuerte ? (hov ? 0xFF3B82F6u : 0xFF2563EBu) : (hov ? 0xFF1F2C4Du : 0xFF151E33u);
    fb_fill_rrect_aa(b.x, b.y, b.w, b.h, 8, f);
    if (!fuerte) fb_stroke_rrect_aa(b.x, b.y, b.w, b.h, 8, hov ? 0xFF6B93D6u : 0xFF2E4673u);
    uint32_t c = activo ? 0x00FFFFFFu : 0x00566379u;
    int32_t tw = si_text_w(t, 13, 0), x = b.x + (b.w - tw - 22) / 2;
    si_icon(icono, x + 7, b.y + b.h / 2, 14, fuerte ? 0x00FFFFFFu : (activo ? 0x0094C8FFu : 0x00566379u));
    si_text(x + 22, b.y, b.h, t, 13, c, 0);
}

static void hzp_dib_cabecera(struct hz_panel *P)
{
    struct hz_rect r = P->r;
    /* SOMA_925_PANEL_SALUDO: arriba, el saludo (antes iba debajo del campo). El orbe, «SOMA» y «lista para ayudarte» ya estan en el
     * boton de la barra, justo encima (921): aqui se repetian */
    si_text_fit(r.x + 20, r.y + 16, 34, "Hola. \302\277Qu\303\251 quieres hacer?", r.w - 80, 18, 0x00FFFFFFu, 1);
    P->cerrar.x = r.x + r.w - 46; P->cerrar.y = r.y + 16; P->cerrar.w = 34; P->cerrar.h = 34;
    if (hz_dentro(P->cerrar, mouse_x, mouse_y)) fb_fill_rrect_aa(P->cerrar.x, P->cerrar.y, P->cerrar.w, P->cerrar.h, 8, 0xFF1F2C4Du);
    si_icon(SI_CLOSE, P->cerrar.x + 17, P->cerrar.y + 17, 14, 0x00AFC2E0u);
}

/* SOMA_495_PANEL_TEXTO: lo escrito se parte en lineas y el campo crece (hasta 4 lineas; si hay mas, se ven las ultimas, donde se
 * escribe). Antes era una linea cortada con «...» y no se veia lo que se iba escribiendo. */
#define HZP_CAMPO_LMAX 4
static void hzp_dib_campo(struct hz_panel *P)
{
    struct hz_inicio *I = &P->I;
    static char l[16][96]; int nl = 0;
    if (I->qn) { nl = hzp_lineas(I->q, 15, P->r.w - 36 - 58, l, 16); if (nl < 1) nl = 1; }
    int vis = nl < 1 ? 1 : nl > HZP_CAMPO_LMAX ? HZP_CAMPO_LMAX : nl, primera = nl > vis ? nl - vis : 0;
    struct hz_rect c = { P->r.x + 18, P->r.y + 70, P->r.w - 36, (vis <= 1 ? 46 : 24 + vis * 22) + (I->qn + 60 > sizeof I->q ? 12 : 0) };
    P->campo = c;
    fb_fill_rrect_aa(c.x, c.y, c.w, c.h, 10, 0xFF070C18u);
    fb_stroke_rrect_aa(c.x, c.y, c.w, c.h, 10, 0xFF6B93D6u);
    si_icon(SI_SEARCH, c.x + 20, vis <= 1 ? c.y + c.h / 2 : c.y + 23, 16, 0x009FB3D9u);
    int caret = (timer_get_uptime_ms() / 500u) & 1u;
    if (I->qn) {
        int32_t y0 = vis <= 1 ? c.y + 12 : c.y + 12;
        for (int k = 0; k < vis; ++k) si_text(c.x + 40, y0 + k * 22, 22, l[primera + k], 15, 0x00FFFFFFu, 0);
        if (primera) fb_fill_rrect_aa(c.x + c.w - 14, c.y + 8, 3, 8, 1, 0x906F7F9Fu);   /* hay mas arriba */
        int32_t tw = si_text_w(l[primera + vis - 1], 15, 0); if (tw > c.w - 54) tw = c.w - 54;
        if (caret) fb_fill_rect((uint32_t)(c.x + 42 + tw), (uint32_t)(y0 + (vis - 1) * 22 + 1), 2, 20u, 0x007FB2FFu);
        if (I->qn + 60 > sizeof I->q) {                          /* cerca del limite: cuanto queda */
            char k[16]; uint32_t a = I->qn, b = (uint32_t)sizeof I->q - 1, p = 0; char t[8]; int n;
            n = 0; do { t[n++] = (char)('0' + a % 10); a /= 10; } while (a); while (n) k[p++] = t[--n];
            k[p++] = '/'; n = 0; do { t[n++] = (char)('0' + b % 10); b /= 10; } while (b); while (n) k[p++] = t[--n]; k[p] = 0;
            si_text(c.x + c.w - 12 - si_text_w(k, 11, 0), c.y + c.h - 17, 14, k, 11, I->qn + 1 >= sizeof I->q ? 0x00FBBF24u : 0x006F7F9Fu, 0);
        }
    } else {
        si_text_fit(c.x + 40, c.y, c.h, P->vista == HZPV_CONV ? "Sigue la conversaci\303\263n o busca algo" : "Escribe o preg\303\272ntale a SOMA", c.w - 90, 15, 0x006F7F9Fu, 0);
        if (caret) fb_fill_rect((uint32_t)(c.x + 40), (uint32_t)(c.y + 12), 2, (uint32_t)(c.h - 24), 0x007FB2FFu);
        si_icon(SI_MIC, c.x + c.w - 22, c.y + c.h / 2, 14, 0x00566379u);   /* mantener Alt: dictar */
    }
}

static void hzp_dib_tabs(struct hz_panel *P, int32_t y)
{
    static const char *const nom[2] = { "Conversaci\303\263n", "Aplicaciones" };
    static const int ico[2] = { SI_SPARK, SI_GRID };
    int32_t w = (P->r.w - 36 - 8) / 2;
    for (int k = 0; k < 2; ++k) {
        struct hz_rect t = { P->r.x + 18 + k * (w + 8), y, w, 32 };
        P->tab[k] = t;
        int act = (k == 0) == (P->vista == HZPV_CONV), hov = hz_dentro(t, mouse_x, mouse_y);
        fb_fill_rrect_aa(t.x, t.y, t.w, t.h, 16, act ? 0xFF1F2C4Du : (hov ? 0xFF151E33u : HZP_FONDO));
        if (act) fb_stroke_rrect_aa(t.x, t.y, t.w, t.h, 16, 0xFF3B5A8Cu);
        int32_t tw = si_text_w(nom[k], 13, act), x = t.x + (t.w - tw - 22) / 2;
        si_icon(ico[k], x + 7, t.y + t.h / 2, 13, k == 0 ? 0x00A78BFAu : 0x0094C8FFu);
        si_text(x + 22, t.y, t.h, nom[k], 13, act ? 0x00FFFFFFu : 0x008FA3C6u, act);
    }
}

static void hzp_dib_apps(struct hz_panel *P)
{
    int32_t x = P->r.x + 18, w = P->r.w - 36, y = P->cuerpo_y;
    y += 4;                                                  /* SOMA_925_PANEL_SALUDO: el saludo esta ya arriba */
    int32_t tw = (w - 10) / 2, th = 58;
    for (int i = 0; i < HZC_N; ++i) {
        struct hz_rect t = { x + (i % 2) * (tw + 10), y + (i / 2) * (th + 10), tw, th };
        P->tiles[i] = t;
        int hov = hz_dentro(t, mouse_x, mouse_y);
        fb_fill_rrect_aa(t.x, t.y, t.w, t.h, 12, hov ? 0xFF1B2644u : 0xFF131C30u);
        fb_stroke_rrect_aa(t.x, t.y, t.w, t.h, 12, hov ? 0xFF6B93D6u : 0xFF243A60u);
        if (si_text_w(hz_cat_nombre[i], 14, 0) <= t.w - 58) {       /* icono y nombre en una linea; si no cabe, el nombre debajo */
            si_icon(hz_cat_icono[i], t.x + 28, t.y + t.h / 2, 20, 0x0094C8FFu);
            si_text(t.x + 50, t.y, t.h, hz_cat_nombre[i], 14, 0x00E8EEF8u, 0);
        } else {
            si_icon(hz_cat_icono[i], t.x + t.w / 2, t.y + 19, 18, 0x0094C8FFu);
            si_text_c(t.x + 4, t.y + 32, t.w - 8, 22, hz_cat_nombre[i], 13, 0x00E8EEF8u, 0);
        }
    }
    y += 4 * (th + 10) + 10;
    P->nlinks = 0;
    P->link_t[P->nlinks++] = HZA_TODAS;
    if (her_num_windows + her_min_count > 0) P->link_t[P->nlinks++] = HZA_ABIERTO;
    P->link_t[P->nlinks++] = HZA_FONDO;                      /* SOMA_501_FONDO */
    P->link_t[P->nlinks++] = HZA_RECORRIDO;
    for (int k = 0; k < P->nlinks; ++k) {
        struct hz_rect l = { x, y + k * 40, w, 36 };
        if (l.y + l.h > P->cuerpo_y + P->cuerpo_h) { P->links[k].w = 0; continue; }
        P->links[k] = l;
        int hov = hz_dentro(l, mouse_x, mouse_y);
        if (hov) fb_fill_rrect_aa(l.x, l.y, l.w, l.h, 8, 0xFF18213Au);
        int a = P->link_t[k];
        si_icon(a == HZA_TODAS ? SI_GRID : a == HZA_ABIERTO ? SI_LIST : a == HZA_FONDO ? SI_IMAGE : SI_PLAY, l.x + 20, l.y + l.h / 2, 15, 0x0094C8FFu);
        si_text_fit(l.x + 42, l.y, l.h, a == HZA_TODAS ? "Todas las aplicaciones" : a == HZA_ABIERTO ? "Lo que tienes abierto" : a == HZA_FONDO ? "Fondo de pantalla y tema" : "\302\277Primera vez? Te lo ense\303\261o en 2 minutos", l.w - 70, 14,
                    hov ? 0x00FFFFFFu : 0x00CFDAEAu, 0);
        si_icon(SI_NEXT, l.x + l.w - 16, l.y + l.h / 2, 12, 0x00566379u);
    }
}

static void hzp_dib_filas(struct hz_panel *P)
{
    int32_t x = P->r.x + 12, w = P->r.w - 24, y = P->cuerpo_y, fh = 42;
    int vis = P->cuerpo_h / fh; if (vis < 1) vis = 1;
    P->filas_vis = vis;
    if (P->sel < P->prim) P->prim = P->sel;
    if (P->sel >= P->prim + vis) P->prim = P->sel - vis + 1;
    if (P->prim > P->nf - vis) P->prim = P->nf - vis;
    if (P->prim < 0) P->prim = 0;
    struct hz_rect f0 = { x, y, w, fh - 4 }; P->fila0 = f0;
    char t[256];
    for (int k = 0; k < vis && P->prim + k < P->nf; ++k) {
        int i = P->prim + k;
        struct hz_rect r = { x, y + k * fh, w, fh - 4 };
        int hov = hz_dentro(r, mouse_x, mouse_y);
        if (i == P->sel || hov) fb_fill_rrect_aa(r.x, r.y, r.w, r.h, 8, i == P->sel ? 0xFF1F2C4Du : 0xFF18213Au);
        const struct hz_fila *f = &P->f[i];
        uint32_t col = 0x00E8EEF8u;
        if (f->tipo == HZF_APP) {
            if (!hz_icono_dock(f->ent, r.x + 21, r.y + r.h / 2, 20, 256u)) si_icon(SI_GRID, r.x + 21, r.y + r.h / 2, 16, 0x0038BDF8u);
        } else if (f->tipo == HZF_COLUMNA) hz_ico_columnas(r.x + 21, r.y + r.h / 2, f->ent >= 1000 ? 4 : f->ent, 0x0094C8FFu);
        else {
            int ic = f->tipo == HZF_SOMA ? SI_SPARK : f->tipo == HZF_TERMINAL ? SI_TERMINAL : f->tipo == HZF_INTERNET ? SI_SEARCH : f->tipo == HZF_ARCHIVOS ? SI_FOLDER :
                     f->tipo == HZF_RES ? (f->ent >= 0 && f->ent < hz_res_n && hz_res[f->ent].tipo == BUS_CORREO ? SI_SEND : SI_FILE) : SI_PREV;   /* SOMA_612 */
            si_icon(ic, r.x + 21, r.y + r.h / 2, 16, f->tipo == HZF_SOMA ? 0x00A78BFAu : 0x0094C8FFu);
            if (f->tipo == HZF_SOMA) col = 0x00D8CCFFu;
        }
        if (f->tipo == HZF_VOLVER) { const char *a = P->todas ? "Volver (todas las aplicaciones)" : "Volver"; uint32_t q = 0; while (a[q] && q + 1 < sizeof t) { t[q] = a[q]; ++q; } t[q] = 0; }
        else hz_fila_texto(&P->I, f, t, sizeof t);
        si_text_fit(r.x + 42, r.y, r.h, t, r.w - (f->tipo == HZF_SOMA ? 110 : 54), 14, col, i == P->sel);
        if (f->tipo == HZF_SOMA) si_text_r(r.x + r.w - 10, r.y, r.h, "con IA", 11, 0x006F7F9Fu, 0);
        else if (i == P->sel) si_text_r(r.x + r.w - 10, r.y, r.h, "Intro", 11, 0x006F7F9Fu, 0);
    }
    if (P->nf > vis) {                                       /* barra de desplazamiento fina */
        int32_t h = P->cuerpo_h, bh = h * vis / P->nf; if (bh < 24) bh = 24;   /* SOMA_512_PANEL: mas visible y se puede arrastrar */
        int32_t by = y + (h - bh) * P->prim / (P->nf - vis);
        fb_fill_rrect_aa(P->r.x + P->r.w - 9, by, 5, bh, 2, 0xB064748Bu);
    }
}

/* SOMA_512_PANEL: la lista (todas las aplicaciones, una categoria, lo encontrado) tambien se desplaza arrastrando: la barra de la
 * derecha (ancha para el dedo o el raton) o la propia lista, como en un movil (pulsar y mover; si no se mueve, es un clic de los de
 * siempre al soltar). Antes solo la rueda o las flechas: con un trackpad sin desplazamiento a dos dedos no habia forma. */
static int hzp_lista_desplazable(const struct hz_panel *P) { return hzp_lista(P) && !P->ver_id && P->nf > P->filas_vis && P->filas_vis > 0; }
static int hzp_lista_barra_en(const struct hz_panel *P, int32_t mx, int32_t my)
{
    return hzp_lista_desplazable(P) && mx >= P->r.x + P->r.w - 16 && mx < P->r.x + P->r.w && my >= P->cuerpo_y && my < P->cuerpo_y + P->cuerpo_h;
}
static int hzp_lista_en(const struct hz_panel *P, int32_t mx, int32_t my)
{
    return hzp_lista_desplazable(P) && mx >= P->r.x && mx < P->r.x + P->r.w - 16 && my >= P->cuerpo_y && my < P->cuerpo_y + P->cuerpo_h;
}
static void hzp_lista_prim(struct hz_panel *P, int prim)
{
    int maxp = P->nf - P->filas_vis; if (maxp < 0) maxp = 0;
    if (prim > maxp) prim = maxp;
    if (prim < 0) prim = 0;
    P->prim = prim;
    if (P->sel < P->prim) P->sel = P->prim;
    if (P->sel >= P->prim + P->filas_vis) P->sel = P->prim + P->filas_vis - 1;
}
static void hzp_lista_barra_lleva(struct hz_panel *P, int32_t my)   /* el centro de la barra, donde esta el raton */
{
    int32_t h = P->cuerpo_h, bh = h * P->filas_vis / P->nf; if (bh < 24) bh = 24;
    int32_t t = my - P->cuerpo_y - bh / 2, rango = h - bh; if (rango < 1) rango = 1;
    hzp_lista_prim(P, (int)((int64_t)t * (P->nf - P->filas_vis) / rango + (t > 0 ? 0 : 0)));
}

static void hzp_dib_conv(struct hz_panel *P)
{
    int32_t x = P->r.x + 18, w = P->r.w - 36, y = P->cuerpo_y, fin = P->cuerpo_y + P->cuerpo_h;
    {   /* la pregunta, a la derecha (partida en lineas solo cuando cambia) */
        static char l[6][96]; static int n; static char ant[SOMA_AGENT_CMD_MAX]; static int32_t ant_w = -1;   /* SOMA_495: 6 lineas (antes 3) */
        int igual = ant_w == w; for (uint32_t k = 0; igual && k < sizeof ant; ++k) { if (ant[k] != her_last_q[k]) igual = 0; if (!ant[k]) break; }
        if (!igual) { n = hzp_lineas(her_last_q, 14, w - 60, l, 6); ant_w = w; for (uint32_t k = 0; k < sizeof ant; ++k) { ant[k] = her_last_q[k]; if (!ant[k]) break; } }
        int32_t mw = 0; for (int k = 0; k < n; ++k) { int32_t lw = si_text_w(l[k], 14, 0); if (lw > mw) mw = lw; }
        int32_t bw = mw + 28, bh = n * 21 + 16;
        fb_fill_rrect_aa(x + w - bw, y, bw, bh, 12, 0xFF1E2A48u);
        for (int k = 0; k < n; ++k) si_text(x + w - bw + 14, y + 8 + k * 21, 21, l[k], 14, 0x00E8EEF8u, 0);
        y += bh + 12;
    }
    if (pr_barra_visible()) {                                /* las fases (las ultimas que caben) */
        pr_barra_max = (w + 20) / 58; if (pr_barra_max < 1) pr_barra_max = 1;
        pr_dibuja_barra((uint32_t)(2 * (x + w / 2)), y + 20);
        pr_barra_max = 99;
        y += 48;
    }
    P->nboton = 0;
    int ocupada = hzp_ocupada();
#if defined(__x86_64__)
    if (voz_speaking()) ocupada = 1;
#endif
    if (ocupada) P->boton_t[P->nboton++] = HZPB_PARAR;
    if (pr_src_n && !pr_aviso) { P->boton_t[P->nboton++] = HZPB_COPIAR; P->boton_t[P->nboton++] = HZPB_GUARDAR; }
    if (!ocupada) P->boton_t[P->nboton++] = HZPB_NUEVA;
    int32_t by = fin - 40, ah = by - 10 - y;
    if (pr_src_n || pr_thk_n) {
        pr_letra_panel = 0; prm_fondo = HZP_FONDO & 0x00FFFFFFu;
        pr_vista = ah;
        if (ah > 40 && prm_prepara(w - 14)) { prm_avanza(); prm_dibuja(x, y, w - 14, ah); }
        else if (ah > 40) {
            pr_prepara((uint32_t)(w - 14));
            if (pr_listo) { pr_avanza(); pr_dibuja_texto(x, y, w - 14, ah); }
        }
        pr_letra_panel = -1; prm_fondo = 0x00030714u;
    } else if (ocupada) {
        si_text(x, y + 4, 22, "SOMA est\303\241 en ello.", 15, 0x00CFDAEAu, 0);
        si_text(x, y + 30, 20, "Puedes cerrar el panel y seguir con lo tuyo:", 13, 0x008FA3C6u, 0);
        si_text(x, y + 50, 20, "la barra te avisar\303\241 cuando la respuesta est\303\251 lista.", 13, 0x008FA3C6u, 0);
    }
    static const char *const bt[] = { "", "Copiar", "Guardar", "Parar", "Nueva" };
    static const int bi[] = { SI_NONE, SI_COPY, SI_SAVE, SI_STOP, SI_PLUS };
    if (P->nboton) {
        int32_t bw = (w - (P->nboton - 1) * 8) / P->nboton;
        for (int k = 0; k < P->nboton; ++k) {
            struct hz_rect b = { x + k * (bw + 8), by, bw, 34 };
            P->boton[k] = b;
            hzp_boton(b, bi[P->boton_t[k]], bt[P->boton_t[k]], P->boton_t[k] == HZPB_NUEVA && !pr_src_n, 1);
        }
    }
}

/* ---- SOMA_496_COLA ---- */
enum { HZDU_NADA = 0, HZDU_PAUSA, HZDU_COLA, HZDU_VOLVER };
static uint32_t hzp_col_est(int est)
{
    return est == CT_PAUSADA || est == CT_PAUSANDO ? 0x00FBBF24u : est == CT_FONDO ? 0x00A78BFAu : est == CT_HECHA ? 0x0034D399u
         : est == CT_ERROR ? 0x00F87171u : 0x0094C8FFu;
}
/* la franja de la cola (lo que no es la mision a la vista): devuelve el alto usado */
static int32_t hzp_dib_cola(struct hz_panel *P, int32_t y)
{
    struct cola *c = cola_g();
    P->ncola = 0;
    int idx[COLA_MAX], n = 0;
    for (int i = 0; i < c->n; ++i) {
        struct cola_t *t = &c->t[i];
        if (t->id == g_cola_id) continue;                    /* la que esta en marcha se ve en la conversacion */
        if ((t->est == CT_HECHA || t->est == CT_ERROR) && !g_agent_thr_on && P->vista == HZPV_CONV && hzp_hay_conv()) {
            uint32_t k = 0; while (t->txt[k] && t->txt[k] == her_last_q[k]) k++;
            if (!t->txt[k] && !her_last_q[k]) t->vista = 1;  /* es la respuesta que esta a la vista: ya se ha visto */
        }
        if (t->est == CT_HECHA && t->vista) continue;
        idx[n++] = i;
    }
    if (!n) return 0;
    int32_t x = P->r.x + 18, w = P->r.w - 36, fh = 26, vis = n > 3 ? 3 : n;
    char cab[64]; uint32_t p = 0; const char *t0 = "Cola de SOMA \302\267 "; while (*t0) cab[p++] = *t0++;
    int pend = cola_pendientes(c);
    if (pend) { char d[8]; int k = 0; int v = pend; do { d[k++] = (char)('0' + v % 10); v /= 10; } while (v && k < 7); while (k) cab[p++] = d[--k]; }
    const char *t1 = !pend ? "terminado mientras tanto" : pend == 1 ? " pendiente" : " pendientes"; while (*t1) cab[p++] = *t1++; cab[p] = 0;
    si_icon(SI_LIST, x + 8, y + 9, 12, 0x008FA3C6u);
    si_text(x + 20, y, 18, cab, 12, 0x008FA3C6u, 1);
    y += 20;
    for (int k = 0; k < vis; ++k) {
        const struct cola_t *t = &c->t[idx[k]];
        struct hz_rect r = { x, y + k * fh, w, fh - 3 };
        fb_fill_rrect_aa(r.x, r.y, r.w, r.h, 7, 0xFF131C30u);
        uint32_t col = hzp_col_est(t->est);
        fb_fill_rrect_aa(r.x + 8, r.y + r.h / 2 - 3, 6, 6, 3, 0xFF000000u | col);
        const char *en = cola_est_nombre(t->est);
        int32_t ew = si_text_w(en, 11, 0);
        si_text(r.x + 20, r.y, r.h, en, 11, col, 0);
        int fin = t->est == CT_HECHA || t->est == CT_ERROR;
        int32_t der = r.x + r.w - 26 - (fin ? 34 : 0);
        char cor[120]; cola_corto(t->txt, cor, sizeof cor, 60);
        si_text_fit(r.x + 28 + ew, r.y, r.h, cor, der - (r.x + 28 + ew) - 4, 12, 0x00CFDAEAu, 0);
        struct hz_rect bx = { r.x + r.w - 24, r.y + 1, 22, r.h - 2 };
        int hx = hz_dentro(bx, mouse_x, mouse_y);
        si_icon(SI_CLOSE, bx.x + 11, bx.y + bx.h / 2, 10, hx ? 0x00FFFFFFu : 0x006F7F9Fu);
        struct hz_rect bv = { 0, 0, 0, 0 };
        if (fin) {
            struct hz_rect v = { r.x + r.w - 60, r.y + 2, 34, r.h - 4 }; bv = v;
            int hv = hz_dentro(bv, mouse_x, mouse_y);
            fb_fill_rrect_aa(bv.x, bv.y, bv.w, bv.h, 6, hv ? 0xFF2563EBu : 0xFF1F2C4Du);
            si_text_c(bv.x, bv.y, bv.w, bv.h, "ver", 11, 0x00FFFFFFu, 0);
        }
        if (P->ncola < 4) { P->cola_id[P->ncola] = t->id; P->cola_x[P->ncola] = bx; P->cola_ver[P->ncola] = bv; P->ncola++; }
    }
    int32_t h = 20 + vis * fh;
    if (n > vis) {
        char m[40]; uint32_t q = 0; const char *a = "y "; while (*a) m[q++] = *a++;
        int v = n - vis; char d[8]; int k = 0; do { d[k++] = (char)('0' + v % 10); v /= 10; } while (v && k < 7); while (k) m[q++] = d[--k];
        a = " m\303\241s (agentes cola)"; while (*a) m[q++] = *a++; m[q] = 0;
        si_text(x + 20, y + vis * fh, 16, m, 11, 0x006F7F9Fu, 0);
        h += 16;
    }
    return h + 8;
}
/* una respuesta guardada de la cola, a la vista (en lugar del cuerpo) */
static void hzp_dib_ver(struct hz_panel *P)
{
    struct cola *c = cola_g();
    int i = cola_busca(c, P->ver_id);
    if (i < 0) { P->ver_id = 0; return; }
    struct cola_t *t = &c->t[i];
    t->vista = 1;
    int32_t x = P->r.x + 18, w = P->r.w - 36, y = P->cuerpo_y, fin = P->cuerpo_y + P->cuerpo_h;
    static char q[3][96]; int nq = hzp_lineas(t->txt, 14, w - 28, q, 3);
    fb_fill_rrect_aa(x, y, w, nq * 21 + 16, 12, 0xFF1E2A48u);
    for (int k = 0; k < nq; ++k) si_text(x + 14, y + 8 + k * 21, 21, q[k], 14, 0x00E8EEF8u, 0);
    y += nq * 21 + 26;
    static char l[120][96]; static uint32_t hecho_id; static int nl;
    if (hecho_id != t->id) {                                  /* partida en lineas una vez (por parrafos; sin marcas de markdown) */
        nl = 0; hecho_id = t->id;
        const char *s = t->resp;
        while (*s && nl < 120) {
            char par[COLA_RESP]; uint32_t n = 0;
            while (*s == '#' || *s == '>' || ((*s == '-' || *s == '*') && s[1] == ' ')) { if (*s == '-' || *s == '*') { par[n++] = (char)0xE2; par[n++] = (char)0x80; par[n++] = (char)0xA2; } s++; }
            while (*s && *s != '\n' && n + 1 < sizeof par) { if (*s != '*' && *s != '`' && *s != '#') par[n++] = *s; s++; }
            par[n] = 0;
            if (*s == '\n') s++;
            if (!n) { if (nl && l[nl - 1][0]) { l[nl][0] = 0; nl++; } continue; }
            nl += hzp_lineas(par, 14, w - 14, l + nl, 120 - nl);
        }
    }
    P->ver_nl = nl;
    int32_t lh = 21, by = fin - 40;
    int vis = (by - 10 - y) / lh; if (vis < 1) vis = 1;
    P->ver_vis = vis;
    if (P->ver_prim > nl - vis) P->ver_prim = nl - vis;
    if (P->ver_prim < 0) P->ver_prim = 0;
    for (int k = 0; k < vis && P->ver_prim + k < nl; ++k) si_text(x, y + k * lh, lh, l[P->ver_prim + k], 14, t->est == CT_ERROR ? 0x00FCA5A5u : 0x00E8EEF8u, 0);
    if (nl > vis) {
        int32_t h = vis * lh, bh = h * vis / nl; if (bh < 20) bh = 20;
        int32_t yy = y + (h - bh) * P->ver_prim / (nl - vis);
        fb_fill_rrect_aa(x + w + 6, yy, 3, bh, 1, 0x9064748Bu);
    }
    int32_t bw = (w - 8) / 2;
    struct hz_rect b1 = { x, by, bw, 34 }, b2 = { x + bw + 8, by, bw, 34 };
    P->ver_copiar = b1; P->ver_cerrar = b2;
    hzp_boton(b1, SI_COPY, "Copiar", 0, 1);
    hzp_boton(b2, SI_CLOSE, "Cerrar", 1, 1);
}
/* «SOMA esta con X: ¿que hago con esto?» encima del cuerpo */
static void hzp_dib_duda(struct hz_panel *P)
{
    struct cola *c = cola_g();
    int i = g_cola_id ? cola_busca(c, g_cola_id) : -1;
    const char *act = i >= 0 ? c->t[i].txt : her_last_q;
    int dibujo = i >= 0 && cola_dibujo(act) && paint_ia_slot() >= 0;
    uint64_t lleva = i >= 0 && c->t[i].ini_ms ? timer_get_uptime_ms() - c->t[i].ini_ms : 0;
    P->nduda = 0;
    if (i >= 0) P->duda_t[P->nduda++] = HZDU_PAUSA;
    P->duda_t[P->nduda++] = HZDU_COLA;
    P->duda_t[P->nduda++] = HZDU_VOLVER;
    P->duda_rec = i >= 0 && (dibujo || cola_recomienda_pausa(act, lleva, P->I.q)) ? HZDU_PAUSA : HZDU_COLA;
    int32_t x = P->r.x + 14, w = P->r.w - 28, y = P->cuerpo_y + 6;
    int32_t h = 112 + P->nduda * 44;
    fb_fill_rect_alpha(P->r.x, P->cuerpo_y - 4, P->r.w, P->cuerpo_h + 4, 0xC00B1220u);
    fb_fill_rrect_aa(x, y, w, h, 14, 0xFF121B31u);
    fb_stroke_rrect_aa(x, y, w, h, 14, 0xFF3B5A8Cu);
    char cor[120], t[200]; uint32_t p = 0;
    cola_corto(act, cor, sizeof cor, 34);
    const char *a = "SOMA est\303\241 con \302\253"; while (*a) t[p++] = *a++;
    for (const char *s = cor; *s && p + 4 < sizeof t; s++) t[p++] = *s;
    t[p++] = (char)0xC2; t[p++] = (char)0xBB; t[p] = 0;
    si_text_fit(x + 16, y + 12, 24, t, w - 32, 14, 0x00FFFFFFu, 1);
    cola_corto(P->I.q, cor, sizeof cor, 34);
    p = 0; a = "\302\277Qu\303\251 hago con \302\253"; while (*a) t[p++] = *a++;
    for (const char *s = cor; *s && p + 6 < sizeof t; s++) t[p++] = *s;
    t[p++] = (char)0xC2; t[p++] = (char)0xBB; t[p++] = '?'; t[p] = 0;
    si_text_fit(x + 16, y + 40, 22, t, w - 32, 13, 0x00CFDAEAu, 0);
    si_text_fit(x + 16, y + 64, 20, dibujo ? "El dibujo lo pinta Paint: puede seguir solo mientras atiendo esto."
                                          : "Pausar: lo de ahora se para al acabar su paso y despu\303\251s sigue.", w - 32, 12, 0x008FA3C6u, 0);
    for (int k = 0; k < P->nduda; ++k) {
        struct hz_rect b = { x + 16, y + 96 + k * 44, w - 32, 36 };
        P->duda_b[k] = b;
        int tt = P->duda_t[k];
        const char *txt = tt == HZDU_PAUSA ? (dibujo ? "Dejarlo en Paint y hacer esto ya" : "Pausar lo de ahora y hacer esto ya") : tt == HZDU_COLA ? "Ponerlo en la cola" : "Volver (seguir escribiendo)";
        hzp_boton(b, tt == HZDU_PAUSA ? SI_PAUSE : tt == HZDU_COLA ? SI_LIST : SI_PREV, txt, tt == P->duda_rec, 1);
        if (tt == P->duda_rec) si_text_r(b.x + b.w - 10, b.y, b.h, "Intro", 11, 0x00DCE6FFu, 0);
    }
}
static void hzp_duda_hace(struct hz_panel *P, int tt)
{
    if (tt == HZDU_VOLVER || tt == HZDU_NADA) { P->duda = 0; return; }
    char q[SOMA_AGENT_CMD_MAX]; uint32_t n = 0; while (n < P->I.qn && n + 1 < sizeof q) { q[n] = P->I.q[n]; n++; } q[n] = 0;
    P->duda = 0;
    if (!n) return;
    int r;
    if (tt == HZDU_PAUSA) {
        r = cola_pausa_y_haz(q);
        clip_toast_ms(r == 2 ? "El dibujo sigue en Paint; empiezo con lo nuevo" : r == 1 ? "Pausar\303\251 lo de ahora al acabar su paso; despu\303\251s, lo nuevo"
                      : r == 0 ? "Va lo primero de la cola" : "La cola est\303\241 llena: espera o quita algo", 3000u);
    } else {
        r = cola_apunta(q) ? 0 : -1;
        clip_toast_ms(r == 0 ? "En la cola: empieza al acabar lo de ahora" : "La cola est\303\241 llena: espera o quita algo", 3000u);
    }
    if (r >= 0) { P->I.qn = 0; P->I.q[0] = 0; P->I.cat = -1; P->todas = 0; P->sel = 0; P->vista = HZPV_CONV; }
}

static void hzp_dibuja(struct hz_panel *P, int32_t dx, uint32_t W, uint32_t H)
{
    hz_tema_shell();                                         /* SOMA_502_TEMA: el panel es del escritorio */
    struct hz_rect a = hz_area_util(W, H);
    struct hz_rect r = { a.x + dx, 0, hzp_w, (int32_t)H };   /* SOMA_938_BARRA_ESCONDIDA: del borde de la pantalla al otro: tapa el boton de SOMA */
    P->r = r;
    hzp_vis_x1 = r.x + r.w;
    fb_set_clip(r.x < 0 ? 0 : r.x, r.y, r.x < 0 ? r.w + r.x : r.w, r.h);
    /* SOMA_503_CAJONES: sin borde, del color de la barra y con la esquina de fuera redondeada: un cajon que sale de la barra */
    if (hz_barra_arriba) fb_fill_rrect_aa(r.x - 40, r.y - 40, r.w + 40, r.h + 40, 22, HZP_FONDO);
    else fb_fill_rrect_aa(r.x - 40, r.y, r.w + 40, r.h + 40, 22, HZP_FONDO);
    hzp_filas(P);
    int conv = hzp_hay_conv();
    if (!conv && P->vista == HZPV_CONV) P->vista = HZPV_APPS;
    hzp_dib_cabecera(P);
    hzp_dib_campo(P);
    int32_t y = P->campo.y + P->campo.h + 14;
    int lista = hzp_lista(P);
    if (conv && !lista) { hzp_dib_tabs(P, y); y += 44; } else { P->tab[0].w = P->tab[1].w = 0; }
    if (!lista && !P->duda) y += hzp_dib_cola(P, y); else P->ncola = 0;     /* SOMA_496_COLA */
    P->cuerpo_y = y; P->cuerpo_h = r.y + r.h - 40 - y;
    if (P->ver_id && !lista) hzp_dib_ver(P);
    else if (lista) hzp_dib_filas(P);
    else if (P->vista == HZPV_CONV) hzp_dib_conv(P);
    else hzp_dib_apps(P);
    if (P->duda) hzp_dib_duda(P);
    if (lista) { static const struct hz_pie_it pie[] = { { "Intro", "abrir" }, { "^v", "elegir" }, { "Esc", "borrar" } }; hz_pie(r.x + r.w / 2, r.y + r.h - 20, pie, 3); }
    else if (P->vista == HZPV_CONV) { static const struct hz_pie_it pie[] = { { "^v", "leer" }, { "Ctrl+C", "copiar" }, { "Esc", "cerrar" } }; hz_pie(r.x + r.w / 2, r.y + r.h - 20, pie, 3); }
    else { static const struct hz_pie_it pie[] = { { "Alt", "mantener: hablar" }, { "Esc", "cerrar" } }; hz_pie(r.x + r.w / 2, r.y + r.h - 20, pie, 2); }
    fb_reset_clip();
    if (r.x + r.w > 0)                                       /* SOMA_503_CAJONES: la union con la barra, curvada hacia dentro */
        hz_cj_curva(r.x + r.w, hz_barra_arriba ? r.y : r.y + r.h, 1, hz_barra_arriba, HZ_CJ_F, HZ_BARRA_FONDO);
    fb_damage(r.x + r.w, hz_barra_arriba ? r.y : r.y + r.h - HZ_CJ_F, HZ_CJ_F + 1, HZ_CJ_F);
}

/* ---- acciones ---- */
static void hzp_nombre_guardar(char *ruta, uint32_t cap)
{
    char dir[120]; dir[0] = 0;
    (void)acceso_carpeta(ACC_DOCUMENTOS, dir, sizeof dir);
    if (!dir[0]) { dir[0] = '/'; dir[1] = 't'; dir[2] = 'm'; dir[3] = 'p'; dir[4] = 0; }
    char base[56]; uint32_t n = 0;
    for (const char *s = her_last_q; *s && n + 4 < sizeof base; ++s) {
        char c = *s;
        if (c == '/' || c == '\\' || c == ':' || c == '*' || c == '?' || c == '"' || c == '<' || c == '>' || c == '|' || (uint8_t)c < 32) c = ' ';
        if (c == ' ' && (n == 0 || base[n - 1] == ' ')) continue;
        base[n++] = c;
    }
    while (n > 0 && ((uint8_t)base[n - 1] & 0x80) && !((uint8_t)base[n - 1] & 0x40)) {   /* sin un caracter cortado a medias */
        uint32_t k = n - 1; while (k > 0 && ((uint8_t)base[k] & 0xC0) == 0x80) --k;
        uint8_t b = (uint8_t)base[k]; uint32_t m = b >= 0xF0 ? 4 : b >= 0xE0 ? 3 : 2;
        if (n - k == m) break;
        n = k;
    }
    if (n > 0 && ((uint8_t)base[n - 1] & 0xC0) == 0xC0) --n;
    while (n > 0 && (base[n - 1] == ' ' || base[n - 1] == '.' || base[n - 1] == ',')) --n;
    if (!n) { const char *d = "Respuesta de SOMA"; while (*d) base[n++] = *d++; }
    base[n] = 0;
    for (int v = 1; v < 100; ++v) {
        uint32_t p = 0; ruta[0] = 0;
        for (const char *s = dir; *s && p + 1 < cap; ++s) ruta[p++] = *s;
        if (p + 1 < cap) ruta[p++] = '/';
        for (const char *s = base; *s && p + 1 < cap; ++s) ruta[p++] = *s;
        if (v > 1 && p + 4 < cap) { ruta[p++] = ' '; if (v >= 10) ruta[p++] = (char)('0' + v / 10); ruta[p++] = (char)('0' + v % 10); }
        for (const char *s = ".md"; *s && p + 1 < cap; ++s) ruta[p++] = *s;
        ruta[p] = 0;
        if (vfs_size(ruta) < 0) return;
    }
}
static void hzp_guardar(void)
{
    static char ruta[200];
    hzp_nombre_guardar(ruta, sizeof ruta);
    uint32_t qn = 0; while (her_last_q[qn]) ++qn;
    uint32_t tot = qn + 4 + pr_src_n + 2;
    char *b = (char *)kmalloc(tot + 1);
    if (!b) { clip_toast("Sin memoria para guardar la respuesta"); return; }
    uint32_t p = 0;
    b[p++] = '#'; b[p++] = ' '; for (uint32_t i = 0; i < qn; ++i) b[p++] = her_last_q[i]; b[p++] = '\n'; b[p++] = '\n';
    for (uint32_t i = 0; i < pr_src_n; ++i) b[p++] = pr_src[i];
    b[p++] = '\n';
    int r = vfs_write(ruta, b, p);
    kfree(b);
    static char m[260]; uint32_t q = 0;
    const char *pre = r < 0 ? "No se ha podido guardar en " : (ruta[0] == '/' && ruta[1] == 't' && ruta[2] == 'm' && ruta[3] == 'p' && ruta[4] == '/') ? "Guardado (temporal, se borra al apagar): " : "Guardado en Documentos: ";
    while (*pre && q + 1 < sizeof m) m[q++] = *pre++;
    const char *nom = ruta; for (const char *s = ruta; *s; ++s) if (*s == '/') nom = s + 1;
    while (*nom && q + 1 < sizeof m) m[q++] = *nom++;
    m[q] = 0;
    clip_toast_ms(m, 3500u);
}
static void hzp_boton_hace(int t)
{
    if (t == HZPB_COPIAR) { if (pr_src_n) { (void)clip_set_text(pr_src, pr_src_n); clip_toast("Respuesta copiada"); } }
    else if (t == HZPB_GUARDAR) { if (pr_src_n) hzp_guardar(); }
    else if (t == HZPB_PARAR) { hz_soma_parando = 1; (void)her_stop_escape(1); }
}
/* pregunta a SOMA sin cerrar el panel. 1 si ha salido */
static int hzp_pregunta(struct hz_panel *P)
{
    if (hzp_ocupada()) { if (P->I.qn) { P->duda = 1; P->ver_id = 0; } return 0; }   /* SOMA_496_COLA: «¿que hago con esto?» */
    uint32_t n = P->I.qn < SOMA_AGENT_CMD_MAX - 1 ? P->I.qn : SOMA_AGENT_CMD_MAX - 1;
    for (uint32_t i = 0; i < n; ++i) agent_global_cmd[i] = P->I.q[i];
    agent_global_cmd[n] = 0; agent_global_len = n; agent_global_cursor = n;
    agent_global_focus = 0;
    submit_global_agent_prompt(0, 0, 0, 0);
    P->I.qn = 0; P->I.q[0] = 0; P->I.cat = -1; P->todas = 0; P->sel = 0;
    P->vista = HZPV_CONV; hzp_turno_ms = timer_get_uptime_ms();
    return 1;
}
/* fila elegida: 1 = cerrar el panel para hacerlo */
static int hzp_elige(struct hz_panel *P, int i)
{
    if (i < 0 || i >= P->nf) return 0;
    struct hz_fila f = P->f[i];
    if (f.tipo == HZF_VOLVER) { P->I.cat = -1; P->todas = 0; P->sel = 0; P->prim = 0; return 0; }
    if (f.tipo == HZF_SOMA) { (void)hzp_pregunta(P); return 0; }
    P->I.accion = HZA_FILA; P->I.elegida = f;
    return 1;
}

/* ---- teclado y raton: 1 = cerrar ---- */
static int hzp_tecla(struct hz_panel *P, char c)
{
    struct hz_inicio *I = &P->I;
    if (P->duda) {                                           /* SOMA_496_COLA: Intro = lo recomendado, Esc = volver, 1..3 */
        if (c == 27) P->duda = 0;
        else if (c == '\r' || c == '\n') hzp_duda_hace(P, P->duda_rec);
        else if (c >= '1' && c < '1' + P->nduda) hzp_duda_hace(P, P->duda_t[c - '1']);
        return 0;
    }
    if (P->ver_id) {                                         /* una respuesta guardada a la vista */
        if (c == 27) { P->ver_id = 0; return 0; }
        if (c == 16 || c == 14) { P->ver_prim += c == 16 ? -1 : 1; return 0; }
        if (c == 28 || c == 29) { P->ver_prim += (c == 28 ? -1 : 1) * (P->ver_vis > 1 ? P->ver_vis - 1 : 1); return 0; }
        if (c == 3) { int i = cola_busca(cola_g(), P->ver_id); if (i >= 0) { const char *r = cola_g()->t[i].resp; uint32_t n = 0; while (r[n]) n++; (void)clip_set_text(r, n); clip_toast("Respuesta copiada"); } return 0; }
        P->ver_id = 0;                                       /* escribir: se vuelve al panel */
    }
    hzp_filas(P);
    int lista = hzp_lista(P), conv = !lista && P->vista == HZPV_CONV && hzp_hay_conv();
    if (c == 27) {
        if (I->qn) { I->qn = 0; I->q[0] = 0; P->sel = 0; return 0; }
        if (P->todas || I->cat >= 0) { P->todas = 0; I->cat = -1; P->sel = 0; P->prim = 0; return 0; }
        return 1;
    }
    if (c == 16) { if (lista) { if (P->sel > 0) P->sel--; } else if (conv) her_pr_rueda(-1); return 0; }
    if (c == 14 || c == '\t') { if (lista) { if (P->sel < P->nf - 1) P->sel++; } else if (conv) her_pr_rueda(1); else if (c == '\t' && hzp_hay_conv()) P->vista = HZPV_CONV; return 0; }
    if (c == 28 || c == 29) { if (lista) { P->sel += (c == 28 ? -1 : 1) * (P->filas_vis > 1 ? P->filas_vis - 1 : 1); } else if (conv) her_pr_rueda(c == 28 ? -6 : 6); return 0; }
    if (c == '\r' || c == '\n') { if (!lista || !P->nf) return 0; return hzp_elige(P, P->sel); }
    if (c == 3 && !I->qn) { if (conv) hzp_boton_hace(HZPB_COPIAR); return 0; }   /* Ctrl+C con la conversacion a la vista */
    if ((uint8_t)c < 32 && c != '\b') return 0;
    (void)hz_inicio_tec(I, c);                               /* escribir, borrar y las tildes (tecla muerta), como en Inicio */
    P->todas = 0; P->sel = 0; P->prim = 0;
    return 0;
}
static char hzp_url[768];                                /* SOMA_493: el enlace elegido en la respuesta (se abre al cerrar el panel) */
/* SOMA_772_DOCK: la aplicacion de la fila de la lista que hay en (x, y) (indice del catalogo) o -1 */
static int hzp_arr_app = -1;
static int hzp_fila_app(struct hz_panel *P, int32_t mx, int32_t my)
{
    hzp_filas(P);
    if (!hzp_lista(P)) return -1;
    for (int k = 0; k < P->filas_vis && P->prim + k < P->nf; ++k) {
        struct hz_rect r = { P->fila0.x, P->fila0.y + k * 42, P->fila0.w, P->fila0.h };
        const struct hz_fila *f = &P->f[P->prim + k];
        if (hz_dentro(r, mx, my)) return f->tipo == HZF_APP && f->ent >= 0 && f->ent < HER_DOCK_ITEM_COUNT ? f->ent : -1;
    }
    return -1;
}
static int hzp_clic(struct hz_panel *P, int32_t mx, int32_t my)
{
    if (!hz_dentro(P->r, mx, my)) return 1;                  /* fuera del panel: se deja de usar */
    if (hz_dentro(P->cerrar, mx, my)) return 1;
    for (int k = 0; k < 2; ++k) if (P->tab[k].w && hz_dentro(P->tab[k], mx, my)) { P->vista = k == 0 ? HZPV_CONV : HZPV_APPS; return 0; }
    if (P->duda) {                                           /* SOMA_496_COLA */
        for (int k = 0; k < P->nduda; ++k) if (hz_dentro(P->duda_b[k], mx, my)) { hzp_duda_hace(P, P->duda_t[k]); return 0; }
        return 0;
    }
    if (hz_dentro(P->campo, mx, my)) return 0;
    for (int k = 0; k < P->ncola; ++k) {
        if (P->cola_ver[k].w && hz_dentro(P->cola_ver[k], mx, my)) { P->ver_id = P->cola_id[k]; P->ver_prim = 0; return 0; }
        if (hz_dentro(P->cola_x[k], mx, my)) {
            struct cola *c = cola_g(); int i = cola_busca(c, P->cola_id[k]);
            if (i >= 0) { if (c->t[i].id == g_cola_fondo_id) g_cola_fondo_id = 0; if (P->ver_id == c->t[i].id) P->ver_id = 0; cola_quita(c, i); }
            return 0;
        }
    }
    if (P->ver_id) {
        if (hz_dentro(P->ver_cerrar, mx, my)) { P->ver_id = 0; return 0; }
        if (hz_dentro(P->ver_copiar, mx, my)) { (void)hzp_tecla(P, 3); return 0; }
        return 0;
    }
    hzp_filas(P);
    if (hzp_lista(P)) {
        for (int k = 0; k < P->filas_vis && P->prim + k < P->nf; ++k) {
            struct hz_rect r = { P->fila0.x, P->fila0.y + k * 42, P->fila0.w, P->fila0.h };
            if (hz_dentro(r, mx, my)) { P->sel = P->prim + k; return hzp_elige(P, P->sel); }
        }
        return 0;
    }
    if (P->vista == HZPV_CONV && hzp_hay_conv()) {
        if (prm_enlace_en(mx, my, hzp_url, sizeof hzp_url)) return 1;   /* SOMA_493_NOTICIAS_DDG: un enlace de la respuesta: al Navegador */
        for (int k = 0; k < P->nboton; ++k) if (hz_dentro(P->boton[k], mx, my)) {
            int t = P->boton_t[k];
            if (t == HZPB_NUEVA) { P->vista = HZPV_APPS; P->I.qn = 0; P->I.q[0] = 0; return 0; }
            hzp_boton_hace(t);
            return 0;
        }
        return 0;
    }
    for (int i = 0; i < HZC_N; ++i) if (hz_dentro(P->tiles[i], mx, my)) { P->I.cat = i; P->sel = 1; P->prim = 0; return 0; }
    for (int k = 0; k < P->nlinks; ++k) if (P->links[k].w && hz_dentro(P->links[k], mx, my)) {
        if (P->link_t[k] == HZA_TODAS) { P->todas = 1; P->sel = 1; P->prim = 0; return 0; }
        P->I.accion = P->link_t[k]; return 1;
    }
    return 0;
}

static int hzp_vista_inicial(void)
{
    if (!hzp_hay_conv()) return HZPV_APPS;
    if (hzp_ocupada() || hz_soma_lista) return HZPV_CONV;
    if (hzp_turno_ms && timer_get_uptime_ms() - hzp_turno_ms < 10u * 60u * 1000u) return HZPV_CONV;
    return HZPV_APPS;
}

/* lo de debajo del panel: las ventanas (ya apartadas) o el velo, y la sombra del borde */
static void hzp_pinta_fondo(uint32_t W, uint32_t H)
{
    struct hz_rect a = hz_area_util(W, H);
    her_refresh_all();
    if (!hzp_empuja) fb_fill_rect_alpha(a.x + hzp_w, a.y, a.w - hzp_w, a.h, 0x90030714u);
    for (int k = 0; k < 10; ++k) fb_fill_rect_alpha(a.x + hzp_w + k, a.y, 1, a.h, ((uint32_t)(90 - k * 9) << 24) | 0x00000000u);
    fb_damage(0, 0, (int32_t)W, (int32_t)H);
}
static void hzp_pinta_todo(struct hz_panel *P, uint32_t W, uint32_t H) { hzp_pinta_fondo(W, H); hzp_dibuja(P, 0, W, H); }

/* ---- SOMA_498_MOVIMIENTO: el panel entra y sale deslizandose y, a la vez, las ventanas se apartan y vuelven (antes saltaban de
 * golpe en un fotograma mientras el panel entraba). Se anima con una copia del escritorio que se estrecha o se ensancha al ritmo del
 * panel (barato: no se repinta ninguna aplicacion en cada paso) y al final se pinta de verdad. Por tiempo: si la maquina va cargada
 * (SOMA trabajando), hay menos pasos pero dura lo mismo. Los destellos del borde se apagan mientras dura. ---- */
#define HZP_ANIMA_MS 170u
static int32_t hzp_suave(uint64_t t, uint32_t dur)        /* 0..1024, frena al final (cubica) */
{
    if (t >= dur) return 1024;
    int64_t q = 1024 - (int64_t)t * 1024 / dur;
    return (int32_t)(1024 - q * q / 1024 * q / 1024);
}
static void hzp_sombra(int32_t x, struct hz_rect a)
{
    for (int k = 0; k < 10; ++k) fb_fill_rect_alpha(x + k, a.y, 1, a.h, ((uint32_t)(90 - k * 9) << 24) | 0x00000000u);
}
/* paso de la animacion: e 0..1024 = cuanto panel se ve; esc = copia del escritorio de ancho ew que ocupa [a.x + ancho visible, fin] */
static void hzp_anima_paso(struct hz_panel *P, uint32_t W, uint32_t H, int32_t e, const uint32_t *esc, int32_t ew, const uint32_t *franja)
{
    struct hz_rect a = hz_area_util(W, H);
    int32_t pv = hzp_w * e / 1024;
    if (esc) {
        fb_blit_scale(a.x + pv, a.y, a.w - pv, a.h, esc, ew, a.h, ew);
        hzp_sombra(a.x + pv, a);
        fb_damage(a.x, a.y, a.w, a.h);
    } else if (franja) {
        fb_blit(a.x, a.y, franja, hzp_w + 10, a.h, hzp_w + 10);
        fb_damage(a.x, a.y, hzp_w + 10, a.h);
    }
    hzp_vis_x1 = pv;
    if (!hz_barra_auto) hz_barra_dibuja(W, H);               /* SOMA_938: la franja de la barra que el panel destapa al moverse */
    if (pv > 0) hzp_dibuja(P, pv - hzp_w, W, H);
    mouse_draw_cursor(mouse_x, mouse_y);
    fb_present();
}
/* ---- SOMA_567_PANEL_SUAVE: con las ventanas apartandose, el fondo ya no se estrecha con ellas (se queda quieto, tal y como queda con
 * el panel abierto) y solo se mueven las ventanas: cada una, con su sombra, va de su sitio al apartado (o al reves) al ritmo del panel.
 * Al final, la copia estirada de las ventanas se funde en unos 120 ms con las ventanas pintadas de verdad, en vez de cambiar de golpe.
 * Si falta memoria para las copias, se anima como antes (el escritorio entero estrechandose). ---- */
#define HZP_FUNDE_MS 120u
/* el fondo del escritorio sin ninguna ventana (para animar encima). 0 si no hay memoria */
static uint32_t *hzp_fondo_solo(struct hz_rect a)
{
    int n = her_num_windows;
    hz_mov_ocultando = 1; her_num_windows = 0; her_refresh_all(); her_num_windows = n; hz_mov_ocultando = 0;
    return fb_rect_save(a.x, a.y, a.w, a.h);
}
/* las ventanas en el paso e (0 = en su sitio, 1024 = apartadas). img: copia del area util con las ventanas en su sitio (apartadas = 0)
 * o apartadas (apartadas = 1); de alli sale la imagen de cada una */
static void hzp_ventanas_paso(const uint32_t *img, struct hz_rect a, int32_t e, int apartadas)
{
    for (int i = 0; i < her_num_windows; ++i) {
        struct her_win_node *v = &her_windows[i];
        int k = -1; for (int j = 0; j < hzp_ng; ++j) if (hzp_guarda[j].wid == v->wid) { k = j; break; }
        if (k < 0 || v->cajon) continue;
        int32_t ox = hzp_guarda[k].x, ow = hzp_guarda[k].w, ax = (int32_t)v->x, aw = (int32_t)v->w, y = (int32_t)v->y, h = (int32_t)v->h;
        int32_t dx = ox + (ax - ox) * e / 1024, dw = ow + (aw - ow) * e / 1024;
        int32_t sx = apartadas ? ax : ox, sw = apartadas ? aw : ow;
        if (dw <= 0 || sw <= 0 || h <= 0) continue;
        struct her_win_node t = *v; t.x = (uint32_t)(dx < 0 ? 0 : dx); t.w = (uint32_t)dw;
        her_draw_window_shadow(&t, i == her_num_windows - 1);
        int32_t x0 = sx < a.x ? a.x : sx, x1 = sx + sw > a.x + a.w ? a.x + a.w : sx + sw;
        int32_t y0 = y < a.y ? a.y : y, y1 = y + h > a.y + a.h ? a.y + a.h : y + h;
        if (x1 <= x0 || y1 <= y0) continue;
        int32_t px0 = dx + (int32_t)((int64_t)(x0 - sx) * dw / sw), px1 = dx + (int32_t)((int64_t)(x1 - sx) * dw / sw);
        if (px1 <= px0) continue;
        fb_blit_scale(px0, y0, px1 - px0, y1 - y0, img + (uint32_t)(y0 - a.y) * (uint32_t)a.w + (uint32_t)(x0 - a.x), x1 - x0, y1 - y0, a.w);
    }
}
static void hzp_paso2(struct hz_panel *P, uint32_t W, uint32_t H, int32_t e, const uint32_t *fondo, const uint32_t *img, int apartadas)
{
    struct hz_rect a = hz_area_util(W, H);
    int32_t pv = hzp_w * e / 1024;
    fb_blit(a.x, a.y, fondo, a.w, a.h, a.w);
    hzp_ventanas_paso(img, a, e, apartadas);
    hzp_sombra(a.x + pv, a);
    fb_damage(a.x, a.y, a.w, a.h);
    hzp_vis_x1 = pv;
    if (!hz_barra_auto) hz_barra_dibuja(W, H);               /* SOMA_938: la franja de la barra que el panel destapa al moverse */
    if (pv > 0) hzp_dibuja(P, pv - hzp_w, W, H);
    mouse_draw_cursor(mouse_x, mouse_y);
    fb_present();
}
/* fundido de lo que se ve (de) a lo que hay ya pintado en el bufer en el rectangulo r; libera de */
static void hzp_funde(uint32_t *de, struct hz_rect r)
{
    uint32_t *fin = de ? fb_rect_save(r.x, r.y, r.w, r.h) : 0;
    if (de && fin && hz_mov_on) {
        uint64_t t0 = timer_get_uptime_ms();
        for (;;) {
            uint64_t t = timer_get_uptime_ms() - t0;
            if (t >= HZP_FUNDE_MS) break;
            fb_mezcla_rect(r.x, r.y, r.w, r.h, de, fin, (uint32_t)(hzp_suave(t, HZP_FUNDE_MS) * 255 / 1024));
            mouse_draw_cursor(mouse_x, mouse_y);
            fb_present();
            thread_sleep(1);
        }
        fb_blit(r.x, r.y, fin, r.w, r.h, r.w); fb_damage(r.x, r.y, r.w, r.h);
    }
    if (de) kfree(de);
    if (fin) kfree(fin);
}
static void hzp_entra(struct hz_panel *P, uint32_t W, uint32_t H)
{
    struct hz_rect a = hz_area_util(W, H);
    her_borde_apaga();
    uint32_t *esc = hzp_empuja ? fb_rect_save(a.x, a.y, a.w, a.h) : 0;       /* el escritorio tal y como estaba */
    if (hzp_empuja) hzp_aparta(W, H, hzp_w);
    uint32_t *fondo = esc && hz_mov_on ? hzp_fondo_solo(a) : 0;            /* SOMA_567_PANEL_SUAVE */
    uint32_t *franja = 0, *ultimo = 0;
    struct hz_rect d = { a.x + hzp_w, a.y, a.w - hzp_w, a.h };
    if (!esc) { hzp_pinta_fondo(W, H); franja = fb_rect_save(a.x, a.y, hzp_w + 10, a.h); }   /* con velo: lo de debajo de la franja */
    if (esc || franja) {
        uint64_t t0 = timer_get_uptime_ms();
        for (;;) {
            int32_t e = hzp_suave(timer_get_uptime_ms() - t0, hz_mov_on ? HZP_ANIMA_MS : 1u);
            if (fondo) hzp_paso2(P, W, H, e, fondo, esc, 0);
            else hzp_anima_paso(P, W, H, e, esc, a.w, franja);
            if (e >= 1024) break;
            thread_sleep(1);
        }
    }
    if (fondo) { kfree(fondo); fondo = 0; if (d.w > 0) ultimo = fb_rect_save(d.x, d.y, d.w, d.h); }   /* SOMA_567_PANEL_SUAVE: el ultimo paso */
    if (esc) kfree(esc);
    if (franja) kfree(franja);
    hzp_pinta_todo(P, W, H);                                 /* de verdad, con las ventanas ya en su sitio */
    if (ultimo) hzp_funde(ultimo, d);                       /* SOMA_567_PANEL_SUAVE: y se funde con lo de la animacion */
    mouse_draw_cursor(mouse_x, mouse_y); fb_present();
}
/* SOMA_567_PANEL_SUAVE: devuelve 1 si ya ha devuelto las ventanas a su sitio y ha pintado el escritorio de verdad (con fundido) */
static int hzp_sale(struct hz_panel *P, uint32_t W, uint32_t H)
{
    struct hz_rect a = hz_area_util(W, H);
    her_borde_apaga();
    uint32_t *esc = 0, *franja = 0, *fondo = 0; int32_t ew = a.w;
    if (hzp_empuja && hz_mov_on) {                           /* SOMA_567_PANEL_SUAVE: las ventanas apartadas, tal y como se ven, y el fondo solo */
        esc = fb_rect_save(a.x, a.y, a.w, a.h);
        if (esc) fondo = hzp_fondo_solo(a);
        if (!fondo && esc) { kfree(esc); esc = 0; }
    }
    if (!fondo) {
        if (hzp_empuja) { ew = a.w - hzp_w; esc = fb_rect_save(a.x + hzp_w, a.y, ew, a.h); }   /* lo apartado, tal y como se ve */
        else {                                               /* con velo: el escritorio sin velo, debajo de la franja */
            her_refresh_all(); franja = fb_rect_save(a.x, a.y, hzp_w + 10, a.h);
        }
    }
    if (esc || franja) {
        uint64_t t0 = timer_get_uptime_ms();
        for (;;) {
            int32_t e = 1024 - hzp_suave(timer_get_uptime_ms() - t0, hz_mov_on ? HZP_ANIMA_MS : 1u);
            if (fondo) hzp_paso2(P, W, H, e, fondo, esc, 1);
            else hzp_anima_paso(P, W, H, e, esc, ew, franja);
            if (e <= 0) break;
            thread_sleep(1);
        }
    }
    int hecho = 0;
    if (fondo) {                                             /* SOMA_567_PANEL_SUAVE: el ultimo paso se funde con el escritorio de verdad */
        kfree(fondo);
        uint32_t *ultimo = fb_rect_save(a.x, a.y, a.w, a.h);
        hzp_abierto = 0; hzp_devuelve();
        her_refresh_all();
        hzp_funde(ultimo, a);
        mouse_draw_cursor(mouse_x, mouse_y); fb_present();
        hecho = 1;
    }
    if (esc) kfree(esc);
    if (franja) kfree(franja);
    return hecho;
}

/* abre el panel y lo atiende hasta que se cierra; despues hace lo elegido. 1 = hay que repintar */
static int hz_panel(uint32_t W, uint32_t H)
{
    static struct hz_panel P;
    struct hz_inicio *I = &P.I;
    if (her_num_windows > 0) pantalla_guarda();             /* SOMA_497_PANTALLA: lo que se estaba viendo (antes de pintar el panel) */
    I->qn = 0; I->q[0] = 0; I->dead = 0; I->cat = -1; I->sel = 0; I->nf = 0; I->accion = HZA_NADA;
    P.todas = 0; P.sel = 0; P.prim = 0; P.nboton = 0; P.nlinks = 0; P.filas_vis = 1;
    P.duda = 0; P.ncola = 0; P.ver_id = 0; P.ver_prim = 0;   /* SOMA_496_COLA */
    if (agent_global_len > 0 && agent_global_len < sizeof I->q) {   /* lo que estuviera escrito para el orbe pasa al campo */
        for (uint32_t i = 0; i < agent_global_len; ++i) I->q[i] = agent_global_cmd[i];
        I->qn = agent_global_len; I->q[I->qn] = 0;
        agent_global_len = 0; agent_global_cursor = 0; agent_global_cmd[0] = 0;
    }
    P.vista = hzp_vista_inicial();
    for (int k = 0; k < hzp_nletras; ++k) (void)hz_inicio_tec(I, hzp_letras[k]);   /* lo tecleado antes de abrirse */
    hzp_nletras = 0;
    if (I->qn) P.vista = HZPV_APPS;
    agent_global_focus = 0;
    struct hz_rect a = hz_area_util(W, H);
    hzp_w = hzp_ancho(W);
    hzp_empuja = hzp_cabe(W, H, hzp_w);
    hz_modal_abierta = 1; hzp_abierto = 1;
    fb_tr_off(); fb_cguard_keep(0);
    mouse_set_cursor(CURSOR_ARROW);
    (void)a;
    hzp_entra(&P, W, H);                                     /* SOMA_498_MOVIMIENTO: entra deslizandose y las ventanas se apartan a la vez */
    int nv0 = her_num_windows, fin = 0, sucio = 0, conv_vista = 0, barra_e = -1, barra_f = -2, arrastra_barra = 0, toast_ant = 0;
    int lista_barra = 0, lista_toque = 0, lista_movida = 0, lista_p0 = 0; int32_t lista_x0 = 0, lista_y0 = 0;   /* SOMA_512_PANEL */
    uint64_t pintado = timer_get_uptime_ms(), ult = pintado;
    while (!fin) {
        uint64_t now = timer_get_uptime_ms();
        int32_t dx = 0, dy = 0; int clk = 0, guard = 0;
        while (guard++ < 64 && mouse_poll(&dx, &dy, &clk)) {
            int32_t ox = mouse_x, oy = mouse_y;
            mouse_x += dx; mouse_y -= dy;
            if (mouse_x < 0) mouse_x = 0;
            if (mouse_x >= (int32_t)W) mouse_x = (int32_t)W - 1;
            if (mouse_y < 0) mouse_y = 0;
            if (mouse_y >= (int32_t)H) mouse_y = (int32_t)H - 1;
            if (hz_dentro(P.r, mouse_x, mouse_y) || hz_dentro(P.r, ox, oy)) sucio = 1;   /* el resalte de lo que hay bajo el raton */
            ult = now;
            if (clk && P.vista == HZPV_CONV && prm_barra_en(mouse_x, mouse_y)) { arrastra_barra = 1; prm_barra_lleva(mouse_y); sucio = 1; clk = 0; }   /* SOMA_495 */
            if (arrastra_barra) { if (mouse_left_held()) { prm_barra_lleva(mouse_y); sucio = 1; } else arrastra_barra = 0; }
            if (clk) hzp_filas(&P);                          /* SOMA_512_PANEL: la lista, arrastrando su barra o la propia lista */
            if (clk && hzp_lista_barra_en(&P, mouse_x, mouse_y)) { lista_barra = 1; hzp_lista_barra_lleva(&P, mouse_y); sucio = 1; clk = 0; }
            else if (clk && (hzp_lista_en(&P, mouse_x, mouse_y) || hzp_fila_app(&P, mouse_x, mouse_y) >= 0)) { lista_toque = 1;   /* SOMA_772: o una aplicacion (se puede arrastrar al dock) */
                 lista_x0 = mouse_x; lista_y0 = mouse_y; lista_p0 = P.prim; lista_movida = 0; clk = 0; }
            if (lista_barra) { if (mouse_left_held()) { hzp_lista_barra_lleva(&P, mouse_y); sucio = 1; } else lista_barra = 0; }
            if (lista_toque && mouse_left_held() && !lista_movida) {   /* SOMA_772_DOCK: una aplicacion arrastrada a un lado va al dock */
                int32_t dxh = mouse_x - lista_x0, dyh = mouse_y - lista_y0;
                if ((dxh > 16 || dxh < -16) && dxh * dxh > 4 * dyh * dyh) {
                    int k = hzp_fila_app(&P, lista_x0, lista_y0);
                    if (k >= 0) { hzp_arr_app = k; lista_toque = 0; fin = 1; break; }
                }
            }
            if (lista_toque && mouse_left_held()) {
                int32_t d = mouse_y - lista_y0;
                if (d > 8 || d < -8) lista_movida = 1;
                if (lista_movida) { hzp_lista_prim(&P, lista_p0 - (d >= 0 ? (d + 21) / 42 : (d - 21) / 42)); sucio = 1; }
            }
            if (clk) { sucio = 1; if (hzp_clic(&P, mouse_x, mouse_y)) { fin = 1; break; } }
            dx = dy = 0; clk = 0;
        }
        if (lista_toque && !mouse_left_held()) {            /* SOMA_512_PANEL: se ha soltado: sin moverse, es el clic de siempre */
            lista_toque = 0; sucio = 1;
            if (!lista_movida && !fin && hzp_clic(&P, lista_x0, lista_y0)) fin = 1;
        }
        mouse_draw_cursor(mouse_x, mouse_y);
        (void)mouse_right_take_click();
        {   int wh = mouse_wheel_take();
            if (wh && !fin) {
                sucio = 1; ult = now;
                hzp_filas(&P);
                if (P.ver_id) P.ver_prim += wh > 0 ? 2 : -2;              /* SOMA_496_COLA */
                else if (hzp_lista(&P)) hzp_lista_prim(&P, P.prim + (wh > 0 ? 2 : -2) * (wh > 0 ? wh : -wh));   /* SOMA_512_PANEL: tambien sin pasarse por abajo */
                else if (P.vista == HZPV_CONV) her_pr_rueda(wh);
            }
        }
        while (!fin && kgetc_ready()) { char c = kgetc(); sucio = 1; ult = now; if (hzp_tecla(&P, c)) fin = 1; }
        if (console_take_super()) fin = 1;                   /* la tecla Windows otra vez: se cierra */
        if (console_take_help()) { fin = 1; hz_ayuda_pedida = 1; }
        if (!fin && console_take_emoji()) {                  /* SOMA_620_EMOJI: Control+. tambien aqui (lo elegido llega como tecleado) */
            hz_selector_emoji(); sucio = 1; ult = now; hzp_pinta_todo(&P, W, H); fb_present(); pintado = now;
        }
        if (fb_user_exclusive() || gui_bloqueo_req || hz_pet || gui_stress_n || gui_res_req || hz_barra_pedida || g_term_run_req[0]) fin = 1;
        if (!hzp_ocupada() && now - ult > 600000u) fin = 1;  /* diez minutos sin tocarlo y sin nada en marcha */
        if (fin) break;
        if (g_gui_req) {                                     /* el hilo de SOMA pide la pantalla un momento (avisos, abrir algo) */
            g_gui_grant = 1;
            while (g_gui_req && g_agent_thr_on) thread_sleep(1);
            g_gui_grant = 0;
            if (her_num_windows != nv0) { fin = 1; break; }  /* SOMA ha abierto una ventana: se cierra el panel para verla */
            hzp_pinta_todo(&P, W, H); fb_present(); pintado = now; sucio = 0;
        }
        if (g_turn_req) { gui_turn_service(); hzp_pinta_todo(&P, W, H); fb_present(); pintado = now; sucio = 0; }
        (void)her_borde_tick();                              /* SOMA_498_MOVIMIENTO: el destello sigue a las ventanas apartadas (y no pisa el panel) */
        if (cola_tick(P.vista == HZPV_CONV && !P.ver_id ? 8000u : 2500u)) sucio = 1;
        {   int tv = clip_toast_visible();                   /* SOMA_496_COLA: el aviso se va: se repinta lo de debajo (si no, se quedaba pintado) */
            if (toast_ant && !tv) { hzp_pinta_todo(&P, W, H); fb_present(); pintado = now; sucio = 0; }
            toast_ant = tv; }   /* SOMA_496_COLA: con la respuesta a la vista, la siguiente espera mas */
        if (g_agent_thr_done) {                              /* termino: se cierra el turno aqui (como el bucle del escritorio) */
            agent_turn_finish();
            if (P.vista == HZPV_CONV && !hzp_lista(&P)) conv_vista = 1;
            sucio = 1;
        }
        { int vz = her_voz_tick(); if (vz) sucio = 1; }
        her_reveal_step();
        if (!hzp_lista(&P) && P.vista == HZPV_CONV && !hzp_ocupada()) { hz_soma_lista = 0; conv_vista = 1; }
        {   /* la barra sigue diciendo la verdad sobre SOMA mientras el panel esta abierto */
            int e = hz_soma_e(), f = e == HZS_TRABAJA ? hz_soma_fase() : -1;
            if (e != barra_e || f != barra_f) {
                barra_e = e; barra_f = f;
                hz_tip_on = 0; hz_barra_repinta(W, H);       /* SOMA_938_BARRA_ESCONDIDA */
                fb_damage(0, hz_barra_y(H), (int32_t)W, hz_barra_alto(H));
                sucio = 1;
            }
        }
        int anima = hzp_ocupada() || pr_barra_visible() || (pr_src_n && P.vista == HZPV_CONV);
        if (sucio || now - pintado >= (anima ? 33u : 250u)) {
            hzp_dibuja(&P, 0, W, H);
            fb_damage(P.r.x, P.r.y, P.r.w, P.r.h);
            mouse_draw_cursor(mouse_x, mouse_y);
            fb_present();
            sucio = 0; pintado = now;
        } else fb_present();
        thread_sleep(8);
    }
    int devueltas = hzp_sale(&P, W, H);                      /* SOMA_498_MOVIMIENTO: sale deslizandose y las ventanas vuelven a la vez */
    hzp_abierto = 0;
    if (hzp_empuja && !devueltas) hzp_devuelve();            /* SOMA_567_PANEL_SUAVE: si no las ha devuelto ya hzp_sale */
    hz_modal_abierta = 0;
    hz_cierre_ms = timer_get_uptime_ms();
    if (conv_vista && !hzp_ocupada()) { hz_soma_lista = 0; hz_soma_busy0 = 0; }   /* la respuesta ya se ha visto en el panel */
    if (hzp_url[0]) {                                        /* SOMA_493_NOTICIAS_DDG: el enlace, en el Navegador */
        static char u[768]; uint32_t k = 0; while (hzp_url[k] && k + 1 < sizeof u) { u[k] = hzp_url[k]; k++; } u[k] = 0; hzp_url[0] = 0;
        her_open_app(APP_WEB_BROWSER, W, H); browser_load_url(u);
        return 1;
    }
    if (hzp_arr_app >= 0) { int k = hzp_arr_app; hzp_arr_app = -1; dock_arrastra_app(k, 0); return 1; }   /* SOMA_772_DOCK */
    if (I->accion != HZA_NADA) return hz_inicio_hace(I, W, H);
    return 1;
}

/* ---- 'escritorio lateral prueba': las ventanas se apartan dentro del area de la derecha y vuelven a su sitio exacto ---- */
static void hzp_prueba(uint32_t W, uint32_t H)
{
    uint32_t p = 0; struct hz_rect a = hz_area_util(W, H);
    int32_t pw = hzp_ancho(W);
    int cabe = hzp_cabe(W, H, pw), malas = 0, n = her_num_windows;
    int32_t ox[HZP_MAXV], oy[HZP_MAXV], ow[HZP_MAXV], oh[HZP_MAXV];
    for (int i = 0; i < n && i < HZP_MAXV; ++i) { ox[i] = (int32_t)her_windows[i].x; oy[i] = (int32_t)her_windows[i].y; ow[i] = (int32_t)her_windows[i].w; oh[i] = (int32_t)her_windows[i].h; }
    hz_put(&p, "panel: "); hz_num(&p, (uint32_t)pw); hz_put(&p, " px de ancho, ");
    hz_put(&p, cabe ? "las ventanas se apartan" : "va por encima (pantalla estrecha)"); hz_put(&p, "\n");
    if (cabe) {
        hzp_aparta(W, H, pw);
        for (int i = 0; i < n; ++i) {
            const struct her_win_node *v = &her_windows[i];
            int fuera = (int32_t)v->x < a.x + pw || (int32_t)(v->x + v->w) > a.x + a.w || (int32_t)v->y != oy[i] || (int32_t)v->h != oh[i];
            char nm[64]; her_win_nombre(v, nm, sizeof nm);
            hz_put(&p, "  "); hz_put(&p, nm); hz_put(&p, ": "); hz_num(&p, v->x); hz_put(&p, ","); hz_num(&p, v->y); hz_put(&p, " "); hz_num(&p, v->w); hz_put(&p, "x"); hz_num(&p, v->h);
            hz_put(&p, fuera ? "  FUERA DEL AREA\n" : "\n");
            malas += fuera;
        }
        hzp_devuelve();
        for (int i = 0; i < n && i < HZP_MAXV; ++i) {
            const struct her_win_node *v = &her_windows[i];
            if ((int32_t)v->x != ox[i] || (int32_t)v->y != oy[i] || (int32_t)v->w != ow[i] || (int32_t)v->h != oh[i]) { hz_put(&p, "  NO VUELVE: #"); hz_num(&p, v->wid); hz_put(&p, "\n"); malas++; }
        }
    }
    {   /* SOMA_644_LANZADORES: cada categoria de Inicio y «Todas» muestran todas sus aplicaciones (antes se cortaban a las 9) */
        static struct hz_panel t;
        int faltan = 0;
        for (int c = -1; c < HZC_N; ++c) {
            memset(&t, 0, sizeof t);
            t.I.cat = c < 0 ? -1 : c; t.todas = c < 0;
            hzp_filas(&t);
            int k = 0;
            for (int i = 0; i < HZ_CATALOGO_N; ++i) {
                if (her_dock_items[i].app == APP_DESKTOP || (c >= 0 && !(hz_catalogo[i].cat & (1 << c)))) continue;
                int esta = 0; for (int j = 0; j < t.nf; ++j) if (t.f[j].tipo == HZF_APP && t.f[j].ent == i) esta = 1;
                if (!esta) { hz_put(&p, "  FALTA en "); hz_put(&p, c < 0 ? "Todas" : hz_cat_nombre[c]); hz_put(&p, ": "); hz_put(&p, hz_catalogo[i].nombre); hz_put(&p, "\n"); faltan++; }
                k++;
            }
            hz_put(&p, "  "); hz_put(&p, c < 0 ? "Todas" : hz_cat_nombre[c]); hz_put(&p, ": "); hz_num(&p, (uint32_t)k); hz_put(&p, " aplicaciones\n");
        }
        hz_put(&p, faltan ? "LANZADORES: revisar\n" : "LANZADORES: correcto (todas las aplicaciones en el menu)\n");
        malas += faltan;
    }
    hz_put(&p, malas ? "PANEL: revisar\n" : "PANEL: correcto (se apartan y vuelven a su sitio exacto)\n");
}

/* ---- SOMA_489_HZ_UNICO: los avisos del escritorio (her_hint_msg: una aplicacion rescatada, no caben mas ventanas...), sobre la barra.
 * Antes los dibujaba el orbe clasico en el centro. */
static void her_hint_dibuja(uint32_t W, uint32_t H)
{
    if (!her_hint_msg || timer_get_uptime_ms() >= her_hint_until || W < 320u || H < 240u) return;
    int32_t tw = si_text_w(her_hint_msg, 14, 0), w = tw + 48, h = 40;
    if (w > (int32_t)W - 40) w = (int32_t)W - 40;
    int32_t x = ((int32_t)W - w) / 2, y = hz_barra_arriba ? (int32_t)H - h - 24 : (int32_t)H - hz_barra_alto(H) - h - 16;
    fb_fill_rrect_aa(x, y, w, h, 12, 0xF0101828u);
    fb_stroke_rrect_aa(x, y, w, h, 12, 0xFF3B5A8Cu);
    si_text_fit(x + 24, y, h, her_hint_msg, w - 48, 14, 0x00E8EEF8u, 0);
    fb_damage(x, y, w, h);
}
