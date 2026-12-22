/* gui_dock.c: SOMA_772_DOCK: el dock.
 * NO se compila por separado: lo incluye src/ui/gui.c (despues de gui_escritorio.c). Las cuentas, en dock_geom.h.
 *
 * SOMA_794_DOCK_SOLAPA: una solapa del color de la barra que sale del borde de la pantalla opuesto a la barra (abajo si la barra va
 * arriba, arriba si va abajo), en la esquina derecha, pegada a los dos bordes, con las curvas de la union como los cajones de la
 * barra (hacia el borde de abajo y hacia el de la derecha); al salir crece
 * desde el borde y al esconderse vuelve a el, y escondida deja una pestana pequena. Va por encima de las ventanas. Lleva los lanzadores que se elijan y, tras una raya, la Papelera (con un numero si tiene algo).
 *   - Un clic en un lanzador trae su ventana (la mas reciente, tambien si estaba apartada) o abre la aplicacion; SOMA_924: si ya
 *     estaba delante y la aplicacion puede tener varias (Terminal, Bloc...), abre otra. Un punto debajo
 *     dice que esta abierta. Al pasar el raton, el icono crece un poco y sale su nombre.
 *   - Un clic en la Papelera la abre en Archivos. Soltar archivos sobre ella los manda a la Papelera; soltarlos sobre un lanzador
 *     los abre con esa aplicacion (si sabe abrirlos).
 *   - Lanzadores nuevos: se arrastran desde el menu de SOMA (el panel de la tecla Windows: "Todas las aplicaciones", una
 *     categoria o lo buscado) y se sueltan en el dock, donde se quiera. Arrastrar uno del dock lo cambia de sitio; soltarlo fuera
 *     lo quita.
 *   - Su menu (clic derecho): Abrir / Nueva ventana, Quitar del dock; en la Papelera, Abrir y Vaciar; y siempre como se muestra:
 *     Siempre visible, Ocultar si una ventana lo tapa (lo de siempre) u Ocultar siempre. Oculto, queda la pestana en el borde:
 *     acercar el raton al borde (o a la pestana) lo saca.
 * Gasta poco: se dibuja con el fotograma de siempre (unos rectangulos y los iconos ya rasterizados de la barra), el raton solo
 * repinta si cambia lo resaltado y la animacion de salir y esconderse dura 180 ms. Se guarda en /etc/escritorio.conf
 * ("DOCK WEB FILES TERM", "DOCKMODO 1"). */
#include "dock_geom.h"

static int dock_it[DOCK_MAX] = { 2, 3, 1 };          /* indices de her_dock_items: Internet, Archivos, Terminal */
static int dock_n = 3;
static int dock_modo = DOCK_SI_TAPA;
static int dock_hover = DOCK_FUERA;                  /* lo que hay bajo el raton */
static int dock_llamado;                             /* el raton lo ha sacado (esta en el o en su borde) */
static int dock_menu_abierto;
static int dock_vis_obj = 1, dock_vis_de = 1;        /* se tiene que ver / se veia al empezar la animacion */
static uint64_t dock_anim_t;                         /* cuando empezo (0 = quieta) */
static int dock_desde = 1024; static uint32_t dock_dur;   /* SOMA_945_DOCKS_SUAVES: de donde salio y cuanto dura */
static uint64_t dock_borde;                          /* SOMA_945: cuando llego el raton al borde (0 = no esta) */
static int dock_pulsa = DOCK_FUERA; static int32_t dock_px, dock_py;
static uint64_t dock_suelta_t;                       /* cuando salio el raton (para esconderse sin prisas) */
#define DOCK_ANIM_MS 180u                            /* SOMA_794_DOCK_SOLAPA: como los cajones de la barra */

static void dock_g_actual(struct dock_g *g) { dock_geom((int32_t)fb_get_width(), (int32_t)fb_get_height(), hz_barra_arriba, hz_barra_alto(fb_get_height()), dock_n, g); }
static const char *dock_nombre(int k) { return k >= 0 && k < HER_DOCK_ITEM_COUNT ? hz_catalogo[k].nombre : ""; }

static void dock_guarda(void) { her_desk_save(); }
/* "DOCK WEB FILES TERM" y "DOCKMODO 1" (her_desk_load) */
static void dock_lee_linea(const char *l, const char *e)
{
    if (l[0] == 'D' && l[1] == 'O' && l[2] == 'C' && l[3] == 'K' && l[4] == 'M' && l[5] == 'O' && l[6] == 'D' && l[7] == 'O' && l[8] == ' ') {
        int m = l[9] - '0'; if (m >= DOCK_VISIBLE && m <= DOCK_SIEMPRE) dock_modo = m;
        return;
    }
    if (!(l[0] == 'D' && l[1] == 'O' && l[2] == 'C' && l[3] == 'K' && (l[4] == ' ' || l + 4 == e || l[4] == '\r'))) return;
    dock_n = 0;
    for (const char *p = l + 4; p < e && dock_n < DOCK_MAX; ) {
        while (p < e && (*p == ' ' || *p == '\r')) p++;
        const char *q = p; while (q < e && *q != ' ' && *q != '\r') q++;
        if (q > p)
            for (int k = 0; k < HER_DOCK_ITEM_COUNT; ++k) {
                const char *c = her_dock_items[k].label; uint32_t j = 0;
                while (c[j] && p + j < q && c[j] == p[j]) j++;
                if (!c[j] && p + j == q) { int ya = 0; for (int i = 0; i < dock_n; ++i) if (dock_it[i] == k) ya = 1; if (!ya) dock_it[dock_n++] = k; break; }
            }
        p = q;
    }
}
static uint32_t dock_escribe(char *b, uint32_t n, uint32_t max)
{
    const char *t = "DOCK"; while (*t && n + 1 < max) b[n++] = *t++;
    for (int i = 0; i < dock_n; ++i) { b[n++] = ' '; for (const char *c = her_dock_items[dock_it[i]].label; *c && n + 2 < max; ++c) b[n++] = *c; }
    if (n + 12 < max) { t = "\nDOCKMODO "; while (*t) b[n++] = *t++; b[n++] = (char)('0' + dock_modo); b[n++] = '\n'; }
    return n;
}

/* la ventana mas reciente de la aplicacion (wid) y si esta abierta */
static uint32_t dock_ventana(enum app_mode app)
{
    for (int i = her_num_windows - 1; i >= 0; --i) if (her_windows[i].app == app && !her_windows[i].cajon) return her_windows[i].wid;
    for (int i = her_min_count - 1; i >= 0; --i) if (her_minimized[i].app == app) return her_minimized[i].wid;
    return 0;
}
static void dock_abre(int k, int nueva, uint32_t W, uint32_t H)
{
    if (k < 0 || k >= HER_DOCK_ITEM_COUNT) return;
    enum app_mode app = her_dock_items[k].app;
    uint32_t wid = nueva ? 0 : dock_ventana(app);
    /* SOMA_924_INSTANCIAS: si su ventana ya esta delante, otro clic abre otra (en las que pueden tener varias: Terminal, Bloc...) */
    if (wid && her_multi_app(app) && her_num_windows > 0 && her_windows[her_num_windows - 1].wid == wid && her_wid_apartada(wid) < 0) wid = 0;
    if (wid) { hz_activa_fx(wid); return; }
    if (app == APP_FILE_MANAGER) her_open_app_path(APP_FILE_MANAGER, "/usuario", W, H);
    else if (hz_cajon_de(app, W, H)) { }                 /* Ajustes, Calendario y Monitor salen de la barra */
    else her_open_app(app, W, H);
}

/* ---- se ve o no ---- */
static int dock_tapado(const struct dock_g *g)
{
    for (int i = 0; i < her_num_windows; ++i) {
        const struct her_win_node *w = &her_windows[i];
        if (hz_tapada_en_pila(i)) continue;
        if ((int32_t)w->x < g->x + g->w && (int32_t)(w->x + w->w) > g->x && (int32_t)w->y < g->y + g->h && (int32_t)(w->y + w->h) > g->y) return 1;
    }
    return 0;
}
/* SOMA_801_LATIDO_JUSTO: 1 si lo que dibuja el dock (escondido, su pestana; a la vista, con sus curvas y la etiqueta de encima) puede
 * caer sobre la ventana. Con margen de sobra: equivocarse solo cuesta un latido completo */
static int dock_fraccion(void);
static int dock_pisa(const struct her_win_node *w)
{
    uint32_t W = fb_get_width(), H = fb_get_height();
    if (gui_bloqueo_activo || gui_pp_activo || W < 480u || H < 360u) return 0;   /* entonces no se dibuja */
    struct dock_g g; dock_g_actual(&g);
    /* SOMA_949_MONTAJE_AGIL: lo que de verdad dibuja: con las curvas de la union (HZ_CJ_F) y, solo si hay un icono senalado (o se
     * esta moviendo), la etiqueta. El margen fijo de antes (40 y 72) contaba como tapada la ventana que se abre al lado del dock */
    int quieto = dock_hover == DOCK_FUERA && !dock_menu_abierto && !arr_activo();
    int32_t F = HZ_CJ_F + 2, ex = quieto ? F : 120, ey = quieto ? F : 72;
    int32_t x0 = g.x - ex, x1 = g.x + g.w + ex, y0 = g.y - ey, y1 = g.y + g.h + ey;
    if (dock_fraccion() <= 0 && !dock_anim_t) { int32_t px, py, pw, ph; dock_pestana(&g, (int32_t)H, &px, &py, &pw, &ph); x0 = px - F; x1 = px + pw + F; y0 = py - F; y1 = py + ph + F; }
    return (int32_t)w->x < x1 && (int32_t)(w->x + w->w) > x0 && (int32_t)w->y < y1 && (int32_t)(w->y + w->h) > y0;
}
static int dock_debe_verse(void)
{
    struct dock_g g; dock_g_actual(&g);
    return dock_se_ve(dock_modo, dock_tapado(&g), dock_llamado, dock_menu_abierto);
}
/* 0..1024: cuanto se ve (con la animacion) */
static int dock_fraccion(void)
{
    if (!dock_anim_t) return dock_vis_obj ? 1024 : 0;
    uint64_t d = timer_get_uptime_ms() - dock_anim_t;
    uint32_t dur = dock_dur ? dock_dur : DOCK_ANIM_MS;
    if (d >= dur) { dock_anim_t = 0; return dock_vis_obj ? 1024 : 0; }
    return hz_anim_frac(dock_desde, dock_vis_obj ? 1024 : 0, hz_cj_suave(d, dur));   /* SOMA_945: sale deprisa y frena, desde donde estaba */
}
/* mira si tiene que cambiar; 1 = hay que repintar */
static int dock_actualiza(void)
{
    int v = dock_debe_verse();
    if (v == dock_vis_obj) return dock_anim_t != 0;
    int de = dock_fraccion();                                     /* SOMA_945_DOCKS_SUAVES: sigue desde aqui */
    dock_vis_de = dock_vis_obj; dock_vis_obj = v;
    dock_desde = de; dock_dur = hz_anim_dur(DOCK_ANIM_MS, de, v ? 1024 : 0);
    dock_anim_t = hz_mov_on ? timer_get_uptime_ms() : 0;
    if (!v) dock_hover = DOCK_FUERA;
    return 1;
}

/* ---- el dibujo ---- */
static void dock_papelera_icono(int32_t cx, int32_t cy, int D, int llena)
{
    uint32_t c = 0xFFCBD5E1u;
    int32_t w = D * 18 / 28, h = D * 20 / 28;
    fb_fill_rrect_aa(cx - w / 2 - 3, cy - h / 2 - 2, w + 6, 3, 1, c);            /* la tapa */
    fb_fill_rrect_aa(cx - 4, cy - h / 2 - 5, 8, 4, 1, c);
    fb_stroke_rrect_aa(cx - w / 2, cy - h / 2 + 3, w, h, 3, c);                  /* el cubo */
    for (int k = -1; k <= 1; ++k) fb_fill_rect((uint32_t)(cx + k * w / 4), (uint32_t)(cy - h / 2 + 7), 1, (uint32_t)(h - 8), c & 0xFFFFFF);
    if (llena) {                                                                   /* unos papeles asomando */
        fb_fill_rrect_aa(cx - w / 2 + 2, cy - h / 2 - 1, w / 2, 5, 1, 0xFFF8FAFCu);
        fb_fill_rrect_aa(cx - 1, cy - h / 2 - 3, w / 2, 6, 1, 0xFF93C5FDu);
    }
}
/* SOMA_794_DOCK_SOLAPA: el resalte de un icono bajo el raton, como los botones de la barra */
static void dock_tile(int32_t cx, int32_t cy, int D, int hov)
{
    if (hov) fb_fill_rrect_aa(cx - D / 2, cy - D / 2, D, D, 12, 0xFF18213Au);
}
static void dock_etiqueta(const struct dock_g *g, int32_t cx, const char *t)
{
    int32_t w = si_text_w(t, 12, 1) + 22, h = 26;
    int32_t x = cx - w / 2, W = (int32_t)fb_get_width();
    if (x + w > W - 6) x = W - 6 - w;
    if (x < 6) x = 6;
    int32_t y = g->abajo ? g->y - h - 10 : g->y + g->h + 10;
    fb_fill_rrect_aa(x, y, w, h, 8, 0xF8000000u | HZ_BARRA_FONDO);
    fb_stroke_rrect_aa(x, y, w, h, 8, 0xFF263A5Eu);
    si_text_c(x, y, w, h, t, 12, 0x00F1F5F9, 1);
}
/* la forma de la solapa: un rectangulo del color de la barra pegado al borde yb (H abajo, 0 arriba), con las esquinas de fuera
 * redondeadas y las de la union con el borde curvadas hacia fuera, como los cajones de la barra. hv: cuanto asoma (0..h).
 * esquina = 1: pegada tambien al borde derecho de la pantalla (x + w == W): solo se redondea la esquina de fuera de la izquierda y
 * la union con el borde derecho tambien se curva (encima de la solapa, contra el borde). */
static void dock_forma(int32_t x, int32_t w, int32_t h, int32_t hv, int abajo, int32_t yb, int esquina)
{
    if (hv <= 0) return;
    int32_t y = abajo ? yb - hv : yb + hv - h;                    /* sale de debajo del borde: asoma su lado de fuera */
    int32_t R = h < 2 * HZ_CJ_R ? h / 2 : HZ_CJ_R, F = hv < HZ_CJ_F ? hv : HZ_CJ_F;
    int32_t y0 = abajo ? yb - hv : yb, ch = hv;                   /* lo que asoma */
    if (esquina) { if (abajo) y0 -= F; ch += F; }                 /* y la curva contra el borde derecho, por fuera */
    fb_set_clip(x - F - 1, y0, esquina ? w + F + 1 : w + 2 * F + 2, ch);
    uint32_t c = 0xFF000000u | HZ_BARRA_FONDO;
    int32_t wr = esquina ? w + R : w;                             /* en la esquina, sin redondear el lado del borde derecho */
    if (abajo) fb_fill_rrect_aa(x, y, wr, h + R, R, c);
    else fb_fill_rrect_aa(x, y - R, wr, h + R, R, c);
    hz_cj_curva(x, yb, -1, !abajo, F, HZ_BARRA_FONDO);
    if (esquina) hz_cj_curva(x + w, abajo ? yb - hv : yb + hv, -1, !abajo, F, HZ_BARRA_FONDO);   /* contra el borde derecho */
    else hz_cj_curva(x + w, yb, 1, !abajo, F, HZ_BARRA_FONDO);
    fb_damage(x - F - 1, y0, esquina ? w + F + 1 : w + 2 * F + 2, ch);
}
/* la aplicacion de la ventana de delante (la activa), para marcarla en el dock */
static enum app_mode dock_app_activa(void)
{
    for (int i = her_num_windows - 1; i >= 0; --i) if (!her_windows[i].cajon && !hz_tapada_en_pila(i)) return her_windows[i].app;
    return APP_DESKTOP;
}
static void dock_dibuja_(uint32_t W, uint32_t H);
static void dock_dibuja(uint32_t W, uint32_t H)
{
    if (gui_bloqueo_activo || gui_pp_activo || W < 480u || H < 360u) return;
    int32_t c0, c1, c2, c3; fb_get_clip(&c0, &c1, &c2, &c3);
    int tema = fb_tema_puesto(); hz_tema_shell();
    fb_reset_clip();
    dock_dibuja_(W, H);
    fb_tema_pon(tema);
    fb_set_clip(c0, c1, c2 - c0, c3 - c1);
}
static void dock_dibuja_(uint32_t W, uint32_t H)
{
    struct dock_g g; dock_g_actual(&g);
    int32_t yb = g.abajo ? (int32_t)H : 0;
    int f = dock_fraccion();
    if (f <= 0) {                                                  /* escondida: una pestana pequena en el borde */
        int32_t px, py, pw, ph; dock_pestana(&g, (int32_t)H, &px, &py, &pw, &ph);
        dock_forma(px, pw, ph, ph, g.abajo, yb, 0);
        fb_reset_clip();
        fb_fill_rrect_aa(px + pw / 2 - 13, g.abajo ? py + 4 : py + ph - 6, 26, 2, 1, 0xFF3A4866u);   /* un asa */
        return;
    }
    int32_t hv = g.h * f / 1024;
    dock_forma(g.x, g.w, g.h, hv, g.abajo, yb, g.x + g.w >= (int32_t)W);   /* deja el recorte en lo que asoma */
    int32_t sale = g.h - hv;                                       /* lo que aun esta detras del borde */
    g.y += g.abajo ? sale : -sale;
    int32_t cy = dock_cy(&g);
    int32_t ya = g.abajo ? g.y + g.h - 5 : g.y + 1;               /* la marca de abierta, del lado del borde */
    enum app_mode activa = dock_app_activa();
    for (int i = 0; i < dock_n; ++i) {
        int k = dock_it[i], hov = dock_hover == i && f == 1024;
        int32_t cx = dock_cx(&g, dock_n, i);
        dock_tile(cx, cy, DOCK_ICO + 4, hov);
        hz_icono_dock(k, cx, cy, hov ? 36 : 32, 256);
        enum app_mode app = her_dock_items[k].app;
        if (app == activa) fb_fill_rrect_aa(cx - 8, ya, 16, 4, 2, 0xFF7FB2FFu);      /* la de delante: una rayita */
        else if (dock_ventana(app)) fb_fill_rrect_aa(cx - 2, ya, 4, 4, 2, 0xFF7C93B8u);   /* abierta: un punto */
    }
    if (dock_n) fb_fill_rect((uint32_t)(dock_cx(&g, dock_n, DOCK_PAPELERA) - DOCK_ICO / 2 - DOCK_SEP / 2), (uint32_t)(cy - 15), 1, 30, 0x00263A5E);
    {
        int hov = dock_hover == DOCK_PAPELERA && f == 1024, n = pap_cuenta();
        int32_t cx = dock_cx(&g, dock_n, DOCK_PAPELERA), d = DOCK_ICO + 4;
        dock_tile(cx, cy, d, hov);
        dock_papelera_icono(cx, cy + 1, hov ? 32 : 28, n > 0);
        if (n > 0) {                                               /* cuantos hay, en una bolita */
            char nb[8]; int q = n > 99 ? 99 : n, m = 0; if (q >= 10) nb[m++] = (char)('0' + q / 10); nb[m++] = (char)('0' + q % 10); nb[m] = 0;
            int32_t bw = m == 1 ? 18 : 24;
            fb_fill_rrect_aa(cx + 22 - bw, cy - 22, bw, 18, 9, 0xFF2563EBu);
            si_text_c(cx + 22 - bw, cy - 22, bw, 18, nb, 10, 0x00FFFFFF, 1);
        }
    }
    fb_reset_clip();
    if (f == 1024 && !arr_activo() && !dock_menu_abierto) {
        if (dock_hover >= 0 && dock_hover < dock_n) dock_etiqueta(&g, dock_cx(&g, dock_n, dock_hover), dock_nombre(dock_it[dock_hover]));
        else if (dock_hover == DOCK_PAPELERA) dock_etiqueta(&g, dock_cx(&g, dock_n, DOCK_PAPELERA), pap_cuenta() ? "Papelera" : "Papelera (vac\303\255a)");
    }
}

/* ---- arrastrar y soltar ---- */
static int dock_arr_sobre = DOCK_FUERA, dock_arr_hueco = -1;
/* lo que se arrastra esta en (x, y): si el dock lo acepta, que pasaria. 1 = es el dock (aunque no lo acepte) */
static int dock_arr_mira(int tipo, const char *datos, uint32_t n, int32_t x, int32_t y, int *acepta, const char **accion)
{
    struct dock_g g; dock_g_actual(&g);
    int antes = dock_llamado;
    dock_llamado = dock_llama(&g, (int32_t)fb_get_width(), (int32_t)fb_get_height(), x, y) || dock_hit(&g, dock_n, x, y) != DOCK_FUERA ||
                   (dock_llamado && dock_cerca(&g, x, y, 20));
    if (antes != dock_llamado) dock_actualiza();
    dock_arr_sobre = DOCK_FUERA; dock_arr_hueco = -1;
    *acepta = 0; *accion = 0;
    if (dock_fraccion() < 1024) return 0;
    int h = dock_hit(&g, dock_n, x, y);
    if (h == DOCK_FUERA) return 0;
    if (tipo == ARR_APP) {                                         /* un lanzador: donde caeria */
        dock_arr_hueco = dock_hueco(&g, dock_n, x);
        *acepta = 1; *accion = dock_arr_de ? "Mover aqu\303\255" : "A\303\261adir al dock";
        return 1;
    }
    if (tipo != ARR_RUTAS) return 1;
    dock_arr_sobre = h;
    if (h == DOCK_PAPELERA) { *acepta = 1; *accion = "Mover a la Papelera"; return 1; }
    if (h >= 0) {
        const char *a = arr_app_accion(her_dock_items[dock_it[h]].app);
        if (a) { static char t[64]; int k = 0; for (const char *s = a; *s && k < 20; ) t[k++] = *s++;
                 const char *c = " con "; while (*c) t[k++] = *c++;
                 for (const char *s = dock_nombre(dock_it[h]); *s && k < 62; ) t[k++] = *s++;
                 t[k] = 0; *acepta = 1; *accion = t; }
    }
    (void)datos; (void)n;
    return 1;
}
static void dock_arr_suelta(int tipo, const char *datos, uint32_t n)
{
    if (tipo == ARR_APP) {
        int k = 0; for (uint32_t i = 0; i < n && datos[i] >= '0' && datos[i] <= '9'; ++i) k = k * 10 + (datos[i] - '0');
        if (k < 0 || k >= HER_DOCK_ITEM_COUNT || her_dock_items[k].app == APP_DESKTOP) return;
        int estaba = 0; for (int i = 0; i < dock_n; ++i) if (dock_it[i] == k) estaba = 1;
        if (!estaba && dock_n >= DOCK_MAX) { clip_toast("El dock est\303\241 lleno: quita alguno antes (arr\303\241stralo fuera)"); return; }
        if (dock_pon(dock_it, &dock_n, dock_arr_hueco < 0 ? dock_n : dock_arr_hueco, k)) dock_guarda();
        return;
    }
    if (dock_arr_sobre == DOCK_PAPELERA) {
        int ok = 0, mal = 0; char m[200]; m[0] = 0;
        for (uint32_t i = 0; i < n; ) {
            uint32_t j = i; while (j < n && datos[j] != '\n') j++;
            if (j > i) { char r[1024]; uint32_t l = j - i < sizeof r - 1 ? j - i : sizeof r - 1; memcpy(r, datos + i, l); r[l] = 0;
                         if (pap_mueve(r, m, sizeof m) == 0) ok++; else mal++; }
            i = j + 1;
        }
        if (ok) { char t[96]; int q = 0; int v = ok; char d[8]; int nd = 0; do { d[nd++] = (char)('0' + v % 10); v /= 10; } while (v);
                  if (ok == 1) { const char *s = "Movido a la Papelera"; while (*s) t[q++] = *s++; }
                  else { while (nd) t[q++] = d[--nd]; const char *s = " movidos a la Papelera"; while (*s) t[q++] = *s++; }
                  if (mal) { const char *s = " (algunos no se pod\303\255an)"; while (*s && q < 94) t[q++] = *s++; }
                  t[q] = 0; clip_toast(t); }
        else clip_toast(m[0] ? m : "Eso no se puede mandar a la Papelera");
        fm_avisa_cambio("");
        return;
    }
    if (dock_arr_sobre >= 0 && dock_arr_sobre < dock_n) {           /* abrirlo con esa aplicacion */
        enum app_mode app = her_dock_items[dock_it[dock_arr_sobre]].app;
        uint32_t W = fb_get_width(), H = fb_get_height();
        uint32_t wid = dock_ventana(app);
        if (wid && (app == APP_AGENT_CHAT || app == APP_CORREO || app == APP_TERMINAL_SHELL)) hz_activa_fx(wid);
        else if (!wid && (app == APP_AGENT_CHAT || app == APP_CORREO || app == APP_TERMINAL_SHELL)) her_open_app(app, W, H);
        arr_entrega(app);
    }
}
/* se ha soltado fuera del dock algo que salio de el: se quita */
static int dock_arr_quita(int tipo, const char *datos, uint32_t n)
{
    if (tipo != ARR_APP || !dock_arr_de) return 0;
    int k = 0; for (uint32_t i = 0; i < n && datos[i] >= '0' && datos[i] <= '9'; ++i) k = k * 10 + (datos[i] - '0');
    if (dock_quita(dock_it, &dock_n, k)) { dock_guarda(); clip_toast("Quitado del dock"); }
    return 1;
}
/* empezar a arrastrar un lanzador (del dock o del menu de SOMA) */
static void dock_arrastra_app(int k, int del_dock)
{
    if (k < 0 || k >= HER_DOCK_ITEM_COUNT) return;
    char d[8]; int m = 0, v = k; char t[8]; int nt = 0; do { t[nt++] = (char)('0' + v % 10); v /= 10; } while (v);
    while (nt) d[m++] = t[--nt];
    d[m] = 0;
    dock_arr_de = del_dock;
    if (arr_empieza(ARR_APP, d, (uint32_t)m, dock_nombre(k), 1, 0) == 0) arr_mueve();
}

/* ---- el menu ---- */
enum { DOCKM_ABRIR = 1, DOCKM_NUEVA, DOCKM_QUITAR, DOCKM_PAP_ABRIR, DOCKM_PAP_VACIAR, DOCKM_ANADIR, DOCKM_M0, DOCKM_M1, DOCKM_M2 };
struct dock_menu { int32_t px, py; int n, op[10], elegida, sep; struct hz_rect r; int abajo; };
static const char *dock_menu_txt(int op)
{
    switch (op) {
    case DOCKM_ABRIR: return "Abrir";
    case DOCKM_NUEVA: return "Nueva ventana";
    case DOCKM_QUITAR: return "Quitar del dock";
    case DOCKM_PAP_ABRIR: return "Abrir la Papelera";
    case DOCKM_PAP_VACIAR: return "Vaciar la Papelera";
    case DOCKM_ANADIR: return "A\303\261adir aplicaciones...";
    case DOCKM_M0: return "Siempre visible";
    case DOCKM_M1: return "Ocultar si una ventana lo tapa";
    default: return "Ocultar autom\303\241ticamente";
    }
}
static int dock_menu_act(int op) { return op != DOCKM_PAP_VACIAR || pap_cuenta() > 0; }
static void dock_menu_geom(struct dock_menu *M, uint32_t W, uint32_t H)
{
    int32_t w = 270;
    M->r.w = w; M->r.h = M->n * 34 + 12 + (M->sep >= 0 ? 11 : 0);
    M->r.x = M->px - w / 2; if (M->r.x + w > (int32_t)W - 8) M->r.x = (int32_t)W - 8 - w;
    if (M->r.x < 8) M->r.x = 8;
    struct dock_g g; dock_g_actual(&g);
    M->r.y = M->abajo ? g.y - 10 - M->r.h : g.y + g.h + 10;
    if (M->r.y < 8) M->r.y = 8;
    if (M->r.y + M->r.h > (int32_t)H - 8) M->r.y = (int32_t)H - 8 - M->r.h;
}
static int32_t dock_menu_fila_y(const struct dock_menu *M, int i) { return M->r.y + 6 + i * 34 + (M->sep >= 0 && i >= M->sep ? 11 : 0); }
static void dock_menu_dib(void *ctx, uint32_t W, uint32_t H)
{
    struct dock_menu *M = (struct dock_menu *)ctx;
    dock_menu_geom(M, W, H);
    fb_draw_shadow(M->r.x, M->r.y, M->r.w, M->r.h, 14, 20, 6, 0x90000000u);
    fb_fill_rrect_aa(M->r.x, M->r.y, M->r.w, M->r.h, 14, 0xFF000000u | HZ_BARRA_FONDO);   /* SOMA_794_DOCK_SOLAPA: del color de la barra */
    fb_stroke_rrect_aa(M->r.x, M->r.y, M->r.w, M->r.h, 14, 0xFF263A5Eu);
    for (int i = 0; i < M->n; ++i) {
        int op = M->op[i], act = dock_menu_act(op);
        struct hz_rect f = { M->r.x + 6, dock_menu_fila_y(M, i), M->r.w - 12, 30 };
        if (M->sep == i) fb_fill_rect((uint32_t)(M->r.x + 14), (uint32_t)(f.y - 6), (uint32_t)(M->r.w - 28), 1, 0x002A3446);
        if (act && hz_dentro(f, mouse_x, mouse_y)) fb_fill_rrect_aa(f.x, f.y, f.w, f.h, 8, op == DOCKM_QUITAR || op == DOCKM_PAP_VACIAR ? 0xFF4A1D2Bu : 0xFF1B2644u);
        int marca = (op == DOCKM_M0 && dock_modo == DOCK_VISIBLE) || (op == DOCKM_M1 && dock_modo == DOCK_SI_TAPA) || (op == DOCKM_M2 && dock_modo == DOCK_SIEMPRE);
        if (op >= DOCKM_M0) {                                      /* un circulo, lleno si es el modo de ahora */
            fb_stroke_rrect_aa(f.x + 11, f.y + 8, 14, 14, 7, marca ? 0xFF38BDF8u : 0xFF64748Bu);
            if (marca) fb_fill_rrect_aa(f.x + 15, f.y + 12, 6, 6, 3, 0xFF38BDF8u);
        } else if (op == DOCKM_QUITAR || op == DOCKM_PAP_VACIAR) si_icon(SI_TRASH, f.x + 18, f.y + 15, 13, act ? 0x00FB7185u : 0x00475569u);
        else if (op == DOCKM_ANADIR) si_icon(SI_PLUS, f.x + 18, f.y + 15, 13, 0x0094C8FFu);
        else si_icon(op == DOCKM_PAP_ABRIR ? SI_FOLDER : SI_GOTO, f.x + 18, f.y + 15, 13, 0x0094C8FFu);
        si_text_fit(f.x + 36, f.y, f.h, dock_menu_txt(op), f.w - 44, 13,
                    !act ? 0x00566379u : (op == DOCKM_QUITAR || op == DOCKM_PAP_VACIAR) ? 0x00FCA5A5u : 0x00E8EEF8u, marca);
    }
    fb_reset_clip();
}
static int dock_menu_cli(void *ctx, int32_t mx, int32_t my, uint32_t W, uint32_t H)
{
    struct dock_menu *M = (struct dock_menu *)ctx;
    dock_menu_geom(M, W, H);
    if (!hz_dentro(M->r, mx, my)) return 1;
    for (int i = 0; i < M->n; ++i) {
        struct hz_rect f = { M->r.x + 6, dock_menu_fila_y(M, i), M->r.w - 12, 30 };
        if (hz_dentro(f, mx, my) && dock_menu_act(M->op[i])) { M->elegida = M->op[i]; return 1; }
    }
    return 0;
}
static int dock_menu_tec(void *ctx, char c) { (void)ctx; return c == 27; }

/* una pregunta de si o no (vaciar la Papelera) */
struct dock_conf { const char *t1, *t2, *si; int elegida; struct hz_rect r, b_si, b_no; };
static void dock_conf_geom(struct dock_conf *C, uint32_t W, uint32_t H)
{
    struct hz_rect a = hz_area_util(W, H);
    C->r.w = 440; C->r.h = 170; C->r.x = a.x + (a.w - C->r.w) / 2; C->r.y = a.y + (a.h - C->r.h) / 2;
    C->b_no.w = 110; C->b_no.h = 36; C->b_no.x = C->r.x + C->r.w - 22 - C->b_no.w; C->b_no.y = C->r.y + C->r.h - 20 - C->b_no.h;
    C->b_si.w = 150; C->b_si.h = 36; C->b_si.x = C->b_no.x - 10 - C->b_si.w; C->b_si.y = C->b_no.y;
}
static void dock_conf_dib(void *ctx, uint32_t W, uint32_t H)
{
    struct dock_conf *C = (struct dock_conf *)ctx;
    dock_conf_geom(C, W, H);
    fb_draw_shadow(C->r.x, C->r.y, C->r.w, C->r.h, 16, 24, 10, 0xA0000000u);
    fb_fill_rrect_aa(C->r.x, C->r.y, C->r.w, C->r.h, 16, 0xFA161D2Bu);
    fb_stroke_rrect_aa(C->r.x, C->r.y, C->r.w, C->r.h, 16, 0xFF334055u);
    si_text(C->r.x + 24, C->r.y + 20, 28, C->t1, 17, 0x00F8FAFC, 1);
    si_text_fit(C->r.x + 24, C->r.y + 54, 22, C->t2, C->r.w - 48, 13, 0x0094A3B8, 0);
    int hs = hz_dentro(C->b_si, mouse_x, mouse_y), hn = hz_dentro(C->b_no, mouse_x, mouse_y);
    fb_fill_rrect_aa(C->b_si.x, C->b_si.y, C->b_si.w, C->b_si.h, 10, hs ? 0xFFDC2626u : 0xFFC2283Au);
    si_text_c(C->b_si.x, C->b_si.y, C->b_si.w, C->b_si.h, C->si, 14, 0x00FFFFFF, 1);
    fb_fill_rrect_aa(C->b_no.x, C->b_no.y, C->b_no.w, C->b_no.h, 10, hn ? 0xFF2E3A50u : 0xFF252E40u);
    si_text_c(C->b_no.x, C->b_no.y, C->b_no.w, C->b_no.h, "Cancelar", 14, 0x00E2E8F0, 0);
    fb_reset_clip();
}
static int dock_conf_cli(void *ctx, int32_t mx, int32_t my, uint32_t W, uint32_t H)
{
    struct dock_conf *C = (struct dock_conf *)ctx;
    dock_conf_geom(C, W, H);
    if (hz_dentro(C->b_si, mx, my)) { C->elegida = 1; return 1; }
    if (hz_dentro(C->b_no, mx, my) || !hz_dentro(C->r, mx, my)) { C->elegida = 0; return 1; }
    return 0;
}
static int dock_conf_tec(void *ctx, char c) { struct dock_conf *C = (struct dock_conf *)ctx; if (c == '\r' || c == '\n') { C->elegida = 1; return 1; } return c == 27; }
static void dock_vacia(void)
{
    static struct dock_conf C;
    int n = pap_cuenta();
    static char t2[96]; int q = 0; const char *s = "Se borrar\303\241n para siempre ";
    while (*s) t2[q++] = *s++;
    { char d[8]; int nd = 0, v = n; do { d[nd++] = (char)('0' + v % 10); v /= 10; } while (v); while (nd) t2[q++] = d[--nd]; }
    s = n == 1 ? " elemento." : " elementos."; while (*s) t2[q++] = *s++;
    t2[q] = 0;
    C.t1 = "\302\277Vaciar la Papelera?"; C.t2 = t2; C.si = "Vaciar"; C.elegida = 0;
    hz_modal(&C, 1, dock_conf_dib, dock_conf_cli, dock_conf_tec);
    if (C.elegida) { char m[160]; m[0] = 0; pap_vacia(m, sizeof m); clip_toast(m[0] ? m : "Papelera vaciada"); fm_avisa_cambio(""); }
}
static int hz_panel(uint32_t W, uint32_t H);
/* el clic derecho: 1 si era en el dock */
static int dock_clic_derecho(int32_t mx, int32_t my, uint32_t W, uint32_t H)
{
    if (dock_fraccion() < 1024) return 0;
    struct dock_g g; dock_g_actual(&g);
    int h = dock_hit(&g, dock_n, mx, my);
    if (h == DOCK_FUERA) return 0;
    static struct dock_menu M;
    M.n = 0; M.elegida = 0; M.sep = -1; M.abajo = g.abajo;
    M.px = h == DOCK_HUECO ? mx : dock_cx(&g, dock_n, h); M.py = my;
    int k = h >= 0 ? dock_it[h] : -1;
    if (h >= 0) {
        M.op[M.n++] = DOCKM_ABRIR;
        if (dock_ventana(her_dock_items[k].app) && her_multi_app(her_dock_items[k].app)) M.op[M.n++] = DOCKM_NUEVA;
        M.op[M.n++] = DOCKM_QUITAR;
    } else if (h == DOCK_PAPELERA) { M.op[M.n++] = DOCKM_PAP_ABRIR; M.op[M.n++] = DOCKM_PAP_VACIAR; }
    else M.op[M.n++] = DOCKM_ANADIR;
    M.sep = M.n;
    M.op[M.n++] = DOCKM_M0; M.op[M.n++] = DOCKM_M1; M.op[M.n++] = DOCKM_M2;
    dock_menu_abierto = 1; dock_hover = h;
    hz_modal(&M, 0, dock_menu_dib, dock_menu_cli, dock_menu_tec);
    dock_menu_abierto = 0;
    switch (M.elegida) {
    case DOCKM_ABRIR: dock_abre(k, 0, W, H); break;
    case DOCKM_NUEVA: dock_abre(k, 1, W, H); break;
    case DOCKM_QUITAR: if (dock_quita(dock_it, &dock_n, k)) dock_guarda(); break;
    case DOCKM_PAP_ABRIR: her_open_app_path(APP_FILE_MANAGER, PAP_DIR, W, H); break;
    case DOCKM_PAP_VACIAR: dock_vacia(); break;
    case DOCKM_ANADIR: clip_toast("Arrastra una aplicaci\303\263n desde el panel de SOMA hasta el dock"); hz_panel(W, H); break;
    case DOCKM_M0: case DOCKM_M1: case DOCKM_M2: dock_modo = M.elegida - DOCKM_M0; dock_guarda(); break;
    default: break;
    }
    dock_hover = DOCK_FUERA; dock_llamado = 0;
    dock_actualiza();
    return 1;
}

/* ---- el raton ---- */
/* un clic con el izquierdo: 1 si era en el dock */
static int dock_toque(int32_t mx, int32_t my, uint32_t W, uint32_t H);   /* SOMA_945_DOCKS_SUAVES, mas abajo */
static int dock_clic(int32_t mx, int32_t my, uint32_t W, uint32_t H)
{
    if (dock_toque(mx, my, W, H)) return 1;                       /* SOMA_945: el dedo cerca del borde lo saca */
    if (dock_fraccion() < 1024) return 0;
    struct dock_g g; dock_g_actual(&g);
    int h = dock_hit(&g, dock_n, mx, my);
    if (h == DOCK_FUERA) return 0;
    dock_pulsa = h; dock_px = mx; dock_py = my;
    (void)W; (void)H;
    return 1;
}
/* se ha soltado el boton: si fue sobre lo mismo que se pulso, es un clic. 1 = repintar */
static int dock_suelta(int32_t mx, int32_t my, uint32_t W, uint32_t H)
{
    if (dock_pulsa == DOCK_FUERA) return 0;
    struct dock_g g; dock_g_actual(&g);
    int h = dock_pulsa; dock_pulsa = DOCK_FUERA;
    if (dock_hit(&g, dock_n, mx, my) != h) return 0;
    if (h >= 0) dock_abre(dock_it[h], 0, W, H);
    else if (h == DOCK_PAPELERA) her_open_app_path(APP_FILE_MANAGER, PAP_DIR, W, H);
    return 1;
}
/* el raton se mueve; boton: el izquierdo esta pulsado. 1 = repintar */
static int dock_mueve(int32_t mx, int32_t my, int boton, uint32_t W, uint32_t H)
{
    struct dock_g g; dock_g_actual(&g);
    if (dock_pulsa != DOCK_FUERA) {
        if (!boton) return dock_suelta(mx, my, W, H);
        int32_t dx = mx - dock_px, dy = my - dock_py;
        if (dock_pulsa >= 0 && dx * dx + dy * dy > 64) {           /* se arrastra un lanzador: cambiarlo de sitio o quitarlo */
            int k = dock_it[dock_pulsa]; dock_pulsa = DOCK_FUERA; dock_hover = DOCK_FUERA;
            dock_arrastra_app(k, 1);
            return 1;
        }
        return 0;
    }
    int r = 0;
    int dentro = dock_fraccion() > 0 && dock_hit(&g, dock_n, mx, my) != DOCK_FUERA;   /* SOMA_945: escondido, su sitio es de la ventana */
    int cerca = dock_llamado && dock_cerca(&g, mx, my, 24);
    int llama = dentro || cerca || dock_llama(&g, (int32_t)W, (int32_t)H, mx, my);
    uint64_t t = timer_get_uptime_ms();
    /* SOMA_945_DOCKS_SUAVES: escondido, para sacarlo hay que quedarse un momento en el borde y sin nada agarrado */
    if (!dock_llamado && dock_fraccion() < 1024) llama = hz_espera_borde(&dock_borde, llama && !boton, t, HZB_ESPERA_MS);
    else dock_borde = 0;
    if (llama) { dock_suelta_t = 0; if (!dock_llamado) { dock_llamado = 1; r |= dock_actualiza(); } }
    else if (dock_llamado) {                                      /* fuera: se esconde al rato (no al primer pixel) */
        if (!dock_suelta_t) dock_suelta_t = t;
        else if (t - dock_suelta_t > 350u) { dock_llamado = 0; dock_suelta_t = 0; r |= dock_actualiza(); }
    }
    int h = dock_fraccion() == 1024 && dentro ? dock_hit(&g, dock_n, mx, my) : DOCK_FUERA;
    if (h == DOCK_HUECO) h = DOCK_FUERA;
    if (h != dock_hover) { dock_hover = h; r = 1; }
    return r;
}
/* cada vuelta del bucle: la animacion, y si una ventana lo tapa o lo destapa. 1 = repintar */
static int dock_tick(void)
{
    if (gui_bloqueo_activo) return 0;
    static uint64_t ult;
    uint64_t t = timer_get_uptime_ms();
    if (dock_anim_t) return 1;                                    /* animandose: cada vuelta */
    if (t - ult < (dock_borde ? 15u : 120u)) return 0;            /* lo demas, unas 8 veces por segundo (SOMA_945: en el borde, mas) */
    ult = t;
    if (dock_llamado && dock_suelta_t && t - dock_suelta_t > 350u) { dock_llamado = 0; dock_suelta_t = 0; }
    /* SOMA_945_DOCKS_SUAVES: tambien con el raton quieto (como la barra): lo que hay bajo el, sin esperar a que se mueva */
    int r = 0;
    if (!her_dragging && !her_resizing && !arr_activo() && dock_pulsa == DOCK_FUERA)
        r = dock_mueve(g_mouse_x_s, g_mouse_y_s, mouse_left_held(), fb_get_width(), fb_get_height());
    return dock_actualiza() | r;
}
/* SOMA_945_DOCKS_SUAVES: con el dedo (como la barra, 938): un toque cerca del borde, a lo ancho del dock escondido, lo saca y el
 * toque no sigue a la ventana de debajo. 1 = consumido */
static int dock_toque(int32_t mx, int32_t my, uint32_t W, uint32_t H)
{
    if (!hzb_dedo() || gui_bloqueo_activo || gui_pp_activo || W < 480u || H < 360u || dock_fraccion() >= 1024) return 0;   /* con el raton no */
    struct dock_g g; dock_g_actual(&g);
    if (mx < g.x - 10 || mx >= g.x + g.w + 10) return 0;
    if (g.abajo ? my < (int32_t)H - HZB_TOQUE : my >= HZB_TOQUE) return 0;
    dock_llamado = 1; dock_suelta_t = 0;
    (void)dock_actualiza();
    return 1;
}
