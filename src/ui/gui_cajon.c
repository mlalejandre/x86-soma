/* gui_cajon.c: SOMA_507_CAJONES: Ajustes (desde el icono de red) y el Calendario (desde el reloj) salen de la barra como cajones,
 * igual que el menu de apagar del 503: la ventana cuelga de la barra justo debajo de su icono, su titulo es del color de la barra
 * (es la barra que se alarga), la union tiene las dos curvas hacia dentro y al abrirse crece desde la barra; al recogerse vuelve a
 * meterse en ella. Ajustes se abre por Redes; desde ahi se va a cualquier otra pagina como siempre.
 * Un clic fuera del cajon (en el escritorio o en otra ventana) o en su icono lo recoge. Arrastrar su titulo lo despega: queda como
 * una ventana mas. Con la barra abajo, cuelga hacia arriba.
 * NO se compila por separado: lo incluye src/ui/gui.c despues de gui_gelatina.c. */

#define HZ_CJV_MS 200u

static void hz_cajon_marco(struct her_win_node *win, int activa)
{
    (void)activa;
    int32_t x = (int32_t)win->x, y = (int32_t)win->y, w = (int32_t)win->w, h = (int32_t)win->h;
    int abajo = !hz_barra_arriba;                                /* la barra abajo: el cajon cuelga hacia arriba */
    uint32_t body = 0x000B1220;
    if (!abajo) {
        fb_fill_rounded_rect(x, y, w, h, HER_WIN_R, body);
        fb_fill_rect((uint32_t)x, (uint32_t)y, (uint32_t)w, HER_TITLE_H, HZ_BARRA_FONDO);   /* el titulo es la barra que sigue */
    } else {
        fb_fill_rounded_rect(x, y, w, h, HER_WIN_R, body);
        fb_fill_rounded_rect(x, y, w, HER_TITLE_H + HER_WIN_R, HER_WIN_R, HZ_BARRA_FONDO);
        fb_fill_rect((uint32_t)x, (uint32_t)(y + HER_TITLE_H), (uint32_t)w, HER_WIN_R, body);
        fb_fill_rect((uint32_t)x, (uint32_t)(y + h - HER_WIN_R), (uint32_t)w, HER_WIN_R, body);   /* la union, recta */
    }
    fb_fill_rect((uint32_t)(x + 12), (uint32_t)(y + HER_TITLE_H - 1), (uint32_t)(w - 24), 1, 0x00172033);   /* una linea muy tenue bajo el titulo */
}
/* despues de pintar la ventana: lo de su union con la barra (fuera de la ventana).
 * SOMA_938_BARRA_ESCONDIDA: la union la hace ahora la banda que va del cajon al borde de la pantalla (hz_cajon_banda, con la barra);
 * aqui solo quedan, con la barra abajo, las esquinas de la union rectas, del color de la ventana */
static void hz_cajon_union(const struct her_win_node *win)
{
    int abajo = !hz_barra_arriba;
    if (!abajo) return;
    struct hz_rect a = hz_area_barra(fb_get_width(), fb_get_height());
    int32_t yb = a.y + a.h;
    int32_t x = (int32_t)win->x, w = (int32_t)win->w;
    if ((int32_t)(win->y + win->h) != yb) return;                /* ya no esta pegada */
    int tema = fb_tema_puesto(); hz_tema_shell();
    fb_fill_rect((uint32_t)x, (uint32_t)(yb - HER_WIN_R), HER_WIN_R, HER_WIN_R, 0x000B1220);
    fb_fill_rect((uint32_t)(x + w - HER_WIN_R), (uint32_t)(yb - HER_WIN_R), HER_WIN_R, HER_WIN_R, 0x000B1220);
    fb_damage(x, yb - HER_WIN_R, w, HER_WIN_R);
    fb_tema_pon(tema);
}
/* SOMA_938_BARRA_ESCONDIDA: el cajon abierto y pegado cuelga del borde de la pantalla, no de la franja de la barra (que ya no es
 * solida: entre las solapas se ve el fondo o la ventana de debajo). Una banda del color de la barra del ancho del cajon va de su
 * titulo al borde, con las uniones con el borde curvadas hacia fuera como las solapas. La dibuja la barra, antes que las solapas
 * (la del estado, de donde sale, queda encima) */
static int hz_cajon_vi(void);
static void hz_cajon_banda(uint32_t W, uint32_t H)
{
    int vi = hz_cajon_vi();
    if (vi < 0 || W < 320u || H < 240u) return;
    const struct her_win_node *v = &her_windows[vi];
    struct hz_rect a = hz_area_barra(W, H);
    int32_t x = (int32_t)v->x, w = (int32_t)v->w;
    int arriba = hz_barra_arriba;
    if (arriba ? (int32_t)v->y != a.y : (int32_t)(v->y + v->h) != a.y + a.h) return;   /* despegado: una ventana mas */
    int32_t y0 = arriba ? 0 : a.y + a.h, bh = arriba ? a.y : (int32_t)H - (a.y + a.h);
    if (bh <= 0) return;
    fb_fill_rect((uint32_t)x, (uint32_t)y0, (uint32_t)w, (uint32_t)bh, HZ_BARRA_FONDO);
    int32_t yb = arriba ? 0 : (int32_t)H;
    hz_cj_curva(x, yb, -1, arriba, HZ_CJ_F, HZ_BARRA_FONDO);
    hz_cj_curva(x + w, yb, 1, arriba, HZ_CJ_F, HZ_BARRA_FONDO);
    fb_damage(x - HZ_CJ_F - 1, arriba ? 0 : y0 - HZ_CJ_F, w + 2 * HZ_CJ_F + 2, bh + HZ_CJ_F);
}
/* la ventana visible que es cajon (-1 si no hay) */
static int hz_cajon_vi(void)
{
    for (int i = her_num_windows - 1; i >= 0; --i) if (her_windows[i].cajon) return i;
    return -1;
}
/* el cajon crece desde la barra (abrir) o vuelve a ella (recoger). vi es la ventana de arriba; al recoger, despues se cierra */
static void hz_cajon_anima(int vi, int abrir)
{
    if (!hz_gn_puede() || vi != her_num_windows - 1) return;
    uint32_t W = fb_get_width(), H = fb_get_height();
    const struct her_win_node *v = &her_windows[vi];
    int32_t x = (int32_t)v->x, y = (int32_t)v->y, w = (int32_t)v->w, h = (int32_t)v->h;
    if (w < 40 || h < 40 || x < 0 || y < 0 || x + w > (int32_t)W || y + h > (int32_t)H) return;
    int abajo = !hz_barra_arriba;
    int32_t ux0 = x - HZ_CJ_F - 2 < 0 ? 0 : x - HZ_CJ_F - 2, ux1 = x + w + HZ_CJ_F + 2 > (int32_t)W ? (int32_t)W : x + w + HZ_CJ_F + 2;
    int32_t uw = ux1 - ux0;
    her_borde_apaga();
    hz_mov_ocultando = 1; her_num_windows--; her_refresh_all(); her_num_windows++; hz_mov_ocultando = 0;   /* lo de debajo, sin ella */
    uint32_t *bg = fb_rect_save(ux0, y, uw, h);
    her_refresh_all();
    uint32_t *img = fb_rect_save(x, y, w, h);
    if (bg && img) {
        int tema = fb_tema_puesto();
        int32_t yb = abajo ? y + h : y;
        uint64_t t0 = timer_get_uptime_ms();
        uint32_t dur = abrir ? HZ_CJV_MS : HZ_CJV_MS * 3 / 4;
        for (;;) {
            uint64_t t = timer_get_uptime_ms() - t0;
            if (t >= dur) break;
            int32_t e = hz_cj_suave(t, dur); if (!abrir) e = 1024 - e;
            int32_t hv = h * e / 1024;
            fb_tema_pon(0);
            fb_blit(ux0, y, bg, uw, h, uw);
            if (hv > 0) {                                        /* lo que asoma: el final de la ventana sale de debajo de la barra */
                if (!abajo) fb_blit(x, y, img + (uint32_t)(h - hv) * (uint32_t)w, w, hv, w);
                else fb_blit(x, yb - hv, img, w, hv, w);
                hz_tema_shell();
                int32_t F = hv < HZ_CJ_F ? hv : HZ_CJ_F;
                hz_cj_curva(x, yb, -1, !abajo, F, HZ_BARRA_FONDO);
                hz_cj_curva(x + w, yb, 1, !abajo, F, HZ_BARRA_FONDO);
            }
            fb_damage(ux0, y, uw, h);
            if (hz_anim_raton() == 2) break;                 /* SOMA_510_ANIM_LIBRE */
            mouse_draw_cursor(mouse_x, mouse_y);
            fb_present();
            thread_sleep(1);
        }
        fb_tema_pon(tema);
        if (!abrir) { fb_blit(ux0, y, bg, uw, h, uw); fb_damage(ux0, y, uw, h); mouse_draw_cursor(mouse_x, mouse_y); fb_present(); }
    }
    if (bg) kfree(bg);
    if (img) kfree(img);
}
/* recoge el cajon visible (lo cierra: Ajustes y el Calendario no pierden nada al cerrarse) */
static void hz_cajon_recoge(void)
{
    int vi = hz_cajon_vi();
    if (vi < 0) return;
    if (vi != her_num_windows - 1) her_bring_to_front(vi);
    vi = her_num_windows - 1;
    uint32_t wid = her_windows[vi].wid;
    hz_cajon_anima(vi, 0);
    if (hz_dh.wid == wid) hz_dh.tipo = 0;
    her_close_window(vi);
    hz_mru_quita(&her_mru, wid);
}
/* el sitio del cajon: debajo de su icono (centrado en el, sin salirse), pegado a la barra */
static void hz_cajon_sitio(struct her_win_node *v, struct hz_rect ancla, uint32_t W, uint32_t H)
{
    struct hz_rect a = hz_area_barra(W, H);                      /* SOMA_938_BARRA_ESCONDIDA: debajo de la barra aunque se esconda */
    int32_t w = v->app == APP_SETTINGS ? 1000 : 900, h = v->app == APP_SETTINGS ? 700 : v->app == APP_SYSMON ? 660 : 640;   /* SOMA_568_BARRA_CAJONES */
    int32_t mw = (int32_t)her_app_min_w(v->app);
    if (w < mw) w = mw;
    if (w > a.w - 24) w = a.w - 24;
    if (h > a.h - 24) h = a.h - 24;
    if (h < HER_MIN_H) h = HER_MIN_H;
    int32_t x = ancla.x + ancla.w / 2 - w / 2;
    if (x + w > a.x + a.w - 12) x = a.x + a.w - 12 - w;
    if (x < a.x + 12) x = a.x + 12;
    int32_t y = hz_barra_arriba ? a.y : a.y + a.h - h;
    if (!v->cajon && !v->max && !v->col) { v->rx = (int32_t)v->x; v->ry = (int32_t)v->y; v->rw = (int32_t)v->w; v->rh = (int32_t)v->h; }
    v->x = (uint32_t)x; v->y = (uint32_t)y; v->w = (uint32_t)w; v->h = (uint32_t)h;
    v->max = 0; v->col = 0; v->cajon = 1;
}
/* el icono de la barra: abre su cajon (o lo recoge si ya esta abierto) */
static void hz_cajon_abre_ex(enum app_mode app, struct hz_rect ancla, uint32_t W, uint32_t H, int redes);
static void hz_cajon_abre(enum app_mode app, struct hz_rect ancla, uint32_t W, uint32_t H) { hz_cajon_abre_ex(app, ancla, W, H, 1); }
/* SOMA_568_BARRA_CAJONES: Ajustes, el Calendario y el Monitor del sistema abiertos desde el panel de SOMA o Inicio tambien cuelgan de
 * su icono de la barra (Ajustes, en la pagina en la que estuviera). 0 = no es una de ellas: que se abra como siempre */
static int hz_cajon_de(enum app_mode app, uint32_t W, uint32_t H)
{
    if (app != APP_SETTINGS && app != APP_AGENDA && app != APP_SYSMON) return 0;
    if (W < 1024u || H < 640u) return 0;                         /* en pantallas pequenas, ventana de siempre */
    int vi = hz_cajon_vi();
    if (vi >= 0 && her_windows[vi].app == app) { if (vi != her_num_windows - 1) her_bring_to_front(vi); hz_sync_top(); return 1; }
    struct hz_barra_g g; hz_geom_actual(W, H, &g);
    hz_cajon_abre_ex(app, app == APP_SETTINGS ? g.red : app == APP_AGENDA ? g.hora : g.monitor, W, H, 0);
    return 1;
}
static void hz_cajon_abre_ex(enum app_mode app, struct hz_rect ancla, uint32_t W, uint32_t H, int redes)
{
    int vi = hz_cajon_vi();
    if (vi >= 0 && her_windows[vi].app == app && vi == her_num_windows - 1) { hz_cajon_recoge(); return; }   /* otra vez el icono: se recoge */
    if (vi >= 0) hz_cajon_recoge();                              /* otro cajon abierto: se recoge antes */
    if (app == APP_SETTINGS && redes) settings_goto_redes();
    her_open_app(app, W, H);
    vi = her_num_windows - 1;
    if (vi < 0 || her_windows[vi].app != app) return;
    hz_cajon_sitio(&her_windows[vi], ancla, W, H);
    hz_sync_top();
    hz_cajon_anima(vi, 1);
}
/* un clic: si hay un cajon abierto y el clic cae fuera de el (y fuera de los iconos que abren cajones), se recoge. Devuelve 1 si lo
 * ha recogido; el clic sigue su camino (llega a lo que haya debajo). */
static int hz_cajon_fuera(int32_t mx, int32_t my)
{
    int vi = hz_cajon_vi();
    if (vi < 0) return 0;
    const struct her_win_node *v = &her_windows[vi];
    if (mx >= (int32_t)v->x && mx < (int32_t)(v->x + v->w) && my >= (int32_t)v->y && my < (int32_t)(v->y + v->h)) return 0;
    struct hz_barra_g g; hz_geom_actual(fb_get_width(), fb_get_height(), &g);
    if (hz_dentro(g.red, mx, my) || hz_dentro(g.hora, mx, my) || hz_dentro(g.monitor, mx, my)) return 0;   /* SOMA_568_BARRA_CAJONES */   /* lo hace el icono (recoger u otro cajon) */
    hz_cajon_recoge();
    return 1;
}
