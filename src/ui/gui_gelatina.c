/* gui_gelatina.c: SOMA_505_GENIO: ventanas que se comportan como algo blando.
 *   - Cerrar: la ventana se recoge en una gota gelatinosa (se redondea y tiembla) y cae por su peso hasta perderse por el borde de
 *     abajo; donde toca el suelo levanta dos ondas que deforman lo que hay debajo (SOMA_510).
 *   - Arrastrar: la ventana se mueve como gelatina; lo que queda lejos del punto por el que se agarra se retrasa y vuelve con un
 *     muelle amortiguado, y al soltarla tiembla un instante hasta quedarse quieta.
 * Todo sale de la imagen de la ventana ya pintada (una copia) y del fondo sin ella (otra copia): no se vuelve a pintar ninguna
 * aplicacion en cada paso. Al arrastrar, cada paso cuesta menos que antes (se repone solo la zona tocada en vez de repintar todo el
 * escritorio). Memoria: mientras dura, el fondo (ancho x alto x 4 bytes, 8 MiB a 1920x1080) y la ventana; se libera al acabar.
 * 'escritorio movimiento off' (498) lo quita todo; 'escritorio gelatina off' quita solo lo del arrastre.
 * NO se compila por separado: lo incluye src/ui/gui.c despues de gui_horizonte.c. */

int hz_gel_on = 1;                                         /* escritorio gelatina on|off (src/agent/shell_apps.c) */

/* seno entero: a = 0..1023 es una vuelta entera; devuelve -1024..1024 (aproximacion de Bhaskara, error < 0,2 %) */
static int32_t hz_sen(int32_t a)
{
    a &= 1023;
    int32_t s = 1;
    if (a >= 512) { a -= 512; s = -1; }
    int64_t q = (int64_t)a * (512 - a);                     /* 0..65536 */
    int64_t num = 4 * q * 32400, den = (int64_t)40500 * 262144 - q * 32400;
    return s * (int32_t)(num * 1024 / den);
}

/* ------------------------------------------------------------------------------------------------------ cerrar: la gota */
static void hz_gota_antes(struct hz_gota *g, int idx)
{
    g->img = 0; g->x = g->y = g->w = g->h = 0;
    if (!hz_gn_puede() || idx < 0 || idx != her_num_windows - 1) return;
    uint32_t W = fb_get_width(), H = fb_get_height();
    const struct her_win_node *v = &her_windows[idx];
    int32_t x = (int32_t)v->x, y = (int32_t)v->y, w = (int32_t)v->w, h = (int32_t)v->h;
    if (w < 40 || h < 40 || x < 0 || y < 0 || x + w > (int32_t)W || y + h > (int32_t)H) return;
    her_borde_apaga();
    her_refresh_all();
    g->img = fb_rect_save(x, y, w, h);
    g->x = x; g->y = y; g->w = w; g->h = h;
}
/* la ventana (imagen) metida en un rectangulo redondeado centrado en (cx2/2, cy2/2) de wa x ha con radio rad: cada fila de la imagen
 * se estrecha donde la esquina se curva (el contenido se curva con ella, como en una gota) */
static void hz_gota_forma(const uint32_t *img, int32_t w, int32_t h, int32_t cx, int32_t cy, int32_t wa, int32_t ha, int32_t rad)
{
    if (wa < 2 || ha < 2) return;
    if (rad > wa / 2) rad = wa / 2;
    if (rad > ha / 2) rad = ha / 2;
    int32_t top = cy - ha / 2;
    for (int32_t r = 0; r < ha; ++r) {
        int32_t dd = r < rad ? rad - r : r >= ha - rad ? r - (ha - rad - 1) : 0, ins = 0;
        if (dd > 0) ins = rad - (int32_t)hz_gn_raiz((uint32_t)(rad * rad - dd * dd > 0 ? rad * rad - dd * dd : 0));
        int32_t hw = wa / 2 - ins;
        if (hw < 1) continue;
        int32_t fila = r * h / ha;
        fb_blit_scale(cx - hw, top + r, 2 * hw, 1, img + (uint32_t)fila * (uint32_t)w, w, 1, w);
    }
}
/* las ondas: el fondo (bg, zona ux0,uy0 de uw x uh) desplazado a lo largo del radio en dos anillos que crecen desde (ox,oy) */
static void hz_gota_ondas(const uint32_t *bg, int32_t ux0, int32_t uy0, int32_t uw, int32_t uh, uint32_t *tmp, int32_t ox, int32_t oy,
                          int32_t R, int32_t u)
{
    int32_t bx0 = ox - R, by0 = oy - R, bx1 = ox + R + 1, by1 = oy + R + 1;
    if (bx0 < ux0) bx0 = ux0;
    if (by0 < uy0) by0 = uy0;
    if (bx1 > ux0 + uw) bx1 = ux0 + uw;
    if (by1 > uy0 + uh) by1 = uy0 + uh;
    int32_t bw = bx1 - bx0, bh = by1 - by0;
    if (bw <= 0 || bh <= 0) return;
    int32_t ra[2], am[2], banda = 20;
    for (int k = 0; k < 2; ++k) {                            /* la segunda onda sale un poco despues y es mas suave */
        int32_t uk = u - k * 220; if (uk < 0) uk = 0;
        uk = uk * 1024 / (1024 - k * 220);
        ra[k] = R * uk / 1024;
        am[k] = (k ? 5 : 8) * (1024 - uk) / 1024;
        if (uk <= 0) am[k] = 0;
    }
    for (int32_t y = by0; y < by1; ++y) {
        uint32_t *o = tmp + (uint32_t)(y - by0) * (uint32_t)bw;
        const uint32_t *fila = bg + (uint32_t)(y - uy0) * (uint32_t)uw;
        int32_t dy = y - oy;
        for (int32_t x = bx0; x < bx1; ++x) {
            int32_t dx = x - ox, d2 = dx * dx + dy * dy;
            uint32_t c = fila[x - ux0];
            int32_t desp = 0, luz = 0;
            for (int k = 0; k < 2; ++k) {
                if (!am[k]) continue;
                int32_t lo = ra[k] - banda, hi = ra[k] + banda;
                if (lo < 0) lo = 0;
                if (d2 < lo * lo || d2 > hi * hi) continue;
                int32_t d = (int32_t)hz_gn_raiz((uint32_t)d2), f = d - ra[k];
                int32_t env = (banda - (f < 0 ? -f : f)) * 1024 / banda;                     /* 1024 en el centro del anillo, 0 en el borde */
                int32_t s = hz_sen(f * 1024 / (2 * banda) + 256);
                desp += am[k] * s / 1024 * env / 1024;
                if (f > -3 && f < 3) luz += am[k] * 4;
            }
            if (desp || luz) {
                int32_t d = (int32_t)hz_gn_raiz((uint32_t)d2);
                if (d > 0 && desp) {
                    int32_t sx = x - dx * desp / d, sy = y - dy * desp / d;
                    if (sx >= ux0 && sx < ux0 + uw && sy >= uy0 && sy < uy0 + uh) c = bg[(uint32_t)(sy - uy0) * (uint32_t)uw + (uint32_t)(sx - ux0)];
                }
                if (luz) {                                    /* un brillo tenue en la cresta */
                    uint32_t r_ = (c >> 16) & 0xFF, g_ = (c >> 8) & 0xFF, b_ = c & 0xFF; int32_t l = luz > 60 ? 60 : luz;
                    r_ += (uint32_t)((255 - (int32_t)r_) * l / 255); g_ += (uint32_t)((255 - (int32_t)g_) * l / 255); b_ += (uint32_t)((255 - (int32_t)b_) * l / 255);
                    c = (r_ << 16) | (g_ << 8) | b_;
                }
            }
            o[x - bx0] = c;
        }
    }
    fb_blit(bx0, by0, tmp, bw, bh, bw);
}
#define HZ_GOTA_RECOGE 380u                                  /* SOMA_510_ANIM_LIBRE: se recoge en la gota */
#define HZ_GOTA_ONDA 300u                                    /* y la salpicadura en el suelo */
static void hz_gota_despues(struct hz_gota *g)
{
    if (!g->img) return;
    uint32_t W = fb_get_width(), H = fb_get_height();
    her_refresh_all();                                       /* lo de debajo, ya sin ella */
    int32_t cx = g->x + g->w / 2, cy = g->y + g->h / 2;
    int32_t D = (g->w < g->h ? g->w : g->h) / 6; if (D < 36) D = 36; if (D > 84) D = 84;
    struct hz_rect ar = hz_area_util(W, H);
    int32_t suelo = ar.y + ar.h;                             /* el borde de abajo (encima de la barra si esta abajo) */
    int32_t R = 150;
    int32_t ux0 = g->x < cx - R ? g->x : cx - R, uy0 = g->y, ux1 = g->x + g->w > cx + R + 1 ? g->x + g->w : cx + R + 1, uy1 = suelo;
    if (ux0 < ar.x) ux0 = ar.x;
    if (uy0 < ar.y) uy0 = ar.y;
    if (ux1 > ar.x + ar.w) ux1 = ar.x + ar.w;
    int32_t uw = ux1 - ux0, uh = uy1 - uy0;
    uint32_t *bg = uw > 0 && uh > 0 ? fb_rect_save(ux0, uy0, uw, uh) : 0;
    uint32_t *tmp = (uint32_t *)kmalloc((size_t)(2 * R + 1) * (size_t)(2 * R + 1) * 4u);
    if (bg && tmp) {
        int tema = fb_tema_puesto(); fb_tema_pon(0);
        fb_set_clip(ux0, uy0, uw, uh);
        uint64_t t0 = timer_get_uptime_ms(), tsuelo = 0;     /* cuando toca el suelo */
        int32_t caida_tot = suelo - cy + D;                  /* hasta perderse por abajo */
        for (;;) {
            uint64_t t = timer_get_uptime_ms() - t0;
            fb_blit(ux0, uy0, bg, uw, uh, uw);
            int fin = 0;
            if (t < HZ_GOTA_RECOGE) {                        /* se recoge en una gota que tiembla */
                int32_t e = (int32_t)(t * 1024 / HZ_GOTA_RECOGE);
                int32_t k = hz_gn_suave(e), amp = hz_sen(k / 2) * 170 / 1024;
                int32_t osc = hz_sen(e * 3);
                int32_t wa = g->w + (D - g->w) * k / 1024, ha = g->h + (D - g->h) * k / 1024;
                wa = wa * (1024 + amp * osc / 1024) / 1024; ha = ha * (1024 - amp * osc / 1024) / 1024;
                int32_t rad = (wa < ha ? wa : ha) / 2 * k / 1024 + 10;
                hz_gota_forma(g->img, g->w, g->h, cx, cy, wa, ha, rad);
                if (k > 300) {
                    int32_t bw_ = wa / 4, bh_ = ha / 6; if (bh_ < 3) bh_ = 3;
                    fb_fill_rrect_aa(cx - wa / 4 - bw_ / 2, cy - ha / 4 - bh_ / 2, bw_, bh_, bh_ / 2, ((uint32_t)(0x50 * (k - 300) / 724) << 24) | 0xFFFFFFu);
                }
            } else {                                         /* cae con la gravedad, estirandose, hasta perderse por abajo */
                int64_t tc = (int64_t)(t - HZ_GOTA_RECOGE);  /* ms */
                int32_t dy = (int32_t)(tc * 40 / 1000 + tc * tc * 5 / 1000);   /* 40 px/s de salida y 10000 px/s2 */
                int32_t f = dy * 1024 / (caida_tot > 1 ? caida_tot : 1); if (f > 1024) f = 1024;
                int32_t wa = D * (1024 - f * 35 / 100) / 1024, ha = D * (1024 + f * 60 / 100) / 1024;
                int32_t yc = cy + dy;
                if (yc - ha / 2 < suelo) {
                    hz_gota_forma(g->img, g->w, g->h, cx, yc, wa, ha, wa / 2);
                    fb_fill_rrect_aa(cx - wa / 4, yc - ha / 3, wa / 5 > 2 ? wa / 5 : 2, ha / 5 > 3 ? ha / 5 : 3, 3, 0x40FFFFFFu);
                }
                if (!tsuelo && yc + ha / 2 >= suelo) tsuelo = t;
                if (tsuelo) {                                /* la salpicadura: ondas que salen del sitio donde toca el suelo */
                    uint64_t ts = t - tsuelo;
                    if (ts >= HZ_GOTA_ONDA && yc - ha / 2 >= suelo) fin = 1;
                    else if (ts < HZ_GOTA_ONDA) hz_gota_ondas(bg, ux0, uy0, uw, uh, tmp, cx, suelo - 1, R, (int32_t)(ts * 1024 / HZ_GOTA_ONDA));
                }
                if (t > 2500u) fin = 1;                      /* por si acaso */
            }
            fb_damage(ux0, uy0, uw, uh);
            if (fin || hz_anim_raton() == 2) break;          /* SOMA_510_ANIM_LIBRE: el raton sigue; un clic la termina */
            mouse_draw_cursor(mouse_x, mouse_y);
            fb_present();
            thread_sleep(1);
        }
        fb_reset_clip();
        fb_blit(ux0, uy0, bg, uw, uh, uw); fb_damage(ux0, uy0, uw, uh);
        mouse_draw_cursor(mouse_x, mouse_y); fb_present();
        fb_tema_pon(tema);
    }
    if (bg) kfree(bg);
    if (tmp) kfree(tmp);
    kfree(g->img); g->img = 0;
}

/* ------------------------------------------------------------------------------------------------------ arrastrar: gelatina */
static struct {
    int on; uint32_t wid; uint32_t *bg, *img; int32_t w, h, W, H;
    int32_t px, py;                                          /* sitio de la ventana en el paso anterior */
    int32_t sx, sy, vx, vy;                                  /* el retraso de lo lejano (en 1/256 px) y su velocidad */
    int32_t gy, gx;                                          /* el punto por el que se agarra (dentro de la ventana) */
    struct hz_rect pintado;                                  /* lo que se pinto la ultima vez */
    uint64_t t;
} hz_gel;
static void hz_gel_fin(void)
{
    if (hz_gel.bg) kfree(hz_gel.bg);
    if (hz_gel.img) kfree(hz_gel.img);
    hz_gel.bg = hz_gel.img = 0; hz_gel.on = 0;
}
static int hz_gel_puede(void)
{
    return hz_gel_on && hz_gn_puede() && her_dragging && !her_resizing && !hz_arr_max && !hz_col_previa && her_num_windows > 0 &&
           settings_opacity() >= 100;
}
static int hz_gel_empieza(uint32_t W, uint32_t H)
{
    const struct her_win_node *v = &her_windows[her_num_windows - 1];
    int32_t x = (int32_t)v->x, y = (int32_t)v->y, w = (int32_t)v->w, h = (int32_t)v->h;
    if (w < 40 || h < 40 || x < 0 || y < 0 || x + w > (int32_t)W || y + h > (int32_t)H) return 0;
    her_borde_apaga();
    hz_mov_ocultando = 1; her_num_windows--; her_refresh_all(); her_num_windows++; hz_mov_ocultando = 0;   /* lo de debajo, sin ella */
    hz_gel.bg = fb_rect_save(0, 0, (int32_t)W, (int32_t)H);
    her_refresh_all();
    hz_gel.img = fb_rect_save(x, y, w, h);
    if (!hz_gel.bg || !hz_gel.img) { hz_gel_fin(); return 0; }
    hz_gel.on = 1; hz_gel.wid = v->wid; hz_gel.w = w; hz_gel.h = h; hz_gel.W = (int32_t)W; hz_gel.H = (int32_t)H;
    hz_gel.px = x; hz_gel.py = y; hz_gel.sx = hz_gel.sy = hz_gel.vx = hz_gel.vy = 0;
    hz_gel.gx = her_drag_ox; hz_gel.gy = her_drag_oy;
    if (hz_gel.gy < 0) hz_gel.gy = 0;
    if (hz_gel.gy > h) hz_gel.gy = h;
    struct hz_rect r = { x, y, w, h }; hz_gel.pintado = r;
    hz_gel.t = timer_get_uptime_ms();
    return 1;
}
/* cuanto se retrasa la fila j (0..1024): nada en la fila agarrada, todo en el borde mas lejano */
static int32_t hz_gel_f(int32_t j)
{
    int32_t d = j - hz_gel.gy; if (d < 0) d = -d;
    int32_t lejos = hz_gel.gy > hz_gel.h - hz_gel.gy ? hz_gel.gy : hz_gel.h - hz_gel.gy; if (lejos < 1) lejos = 1;
    int32_t q = d * 1024 / lejos;
    return q * q / 1024 / 2 + q / 2;                         /* algo curvado: la parte de en medio tambien se dobla */
}
static void hz_gel_pinta(void)
{
    const struct her_win_node *v = &her_windows[her_num_windows - 1];
    int32_t x = (int32_t)v->x, y = (int32_t)v->y, w = hz_gel.w, h = hz_gel.h;
    int32_t ax = hz_gel.sx / 256, ay = hz_gel.sy / 256; if (ax < 0) ax = -ax; if (ay < 0) ay = -ay;
    struct hz_rect n = { x - ax - 8, y - ay - 8, w + 2 * ax + 16, h + 2 * ay + 20 };
    struct hz_rect p = hz_gel.pintado;
    int32_t u0 = p.x < n.x ? p.x : n.x, v0 = p.y < n.y ? p.y : n.y;
    int32_t u1 = p.x + p.w > n.x + n.w ? p.x + p.w : n.x + n.w, v1 = p.y + p.h > n.y + n.h ? p.y + p.h : n.y + n.h;
    struct hz_rect ar = hz_area_util((uint32_t)hz_gel.W, (uint32_t)hz_gel.H);
    if (u0 < 0) u0 = 0;
    if (v0 < 0) v0 = 0;
    if (u1 > hz_gel.W) u1 = hz_gel.W;
    if (v1 > hz_gel.H) v1 = hz_gel.H;
    if (u1 <= u0 || v1 <= v0) return;
    int tema = fb_tema_puesto(); fb_tema_pon(0);
    fb_blit(u0, v0, hz_gel.bg + (uint32_t)v0 * (uint32_t)hz_gel.W + (uint32_t)u0, u1 - u0, v1 - v0, hz_gel.W);   /* repone lo de antes */
    fb_set_clip(ar.x, ar.y, ar.w, ar.h);                     /* la barra queda encima */
    for (int k = 0; k < 4; ++k) fb_fill_rect_alpha(x - 2 + k, y + 5 + k, w + 4 - 2 * k, h, 0x12000000u);   /* algo de sombra */
    int32_t yant = y + hz_gel.sy * hz_gel_f(0) / 1024 / 256;
    for (int32_t j = 0; j < h; ++j) {
        int32_t f = hz_gel_f(j), fs = hz_gel_f(j + 1);
        int32_t yd = j == 0 ? yant : y + j + hz_gel.sy * f / 1024 / 256, yn = y + j + 1 + hz_gel.sy * fs / 1024 / 256;
        if (yn <= yd) continue;                              /* filas apretadas: se salta la repetida */
        int32_t xd = x + hz_gel.sx * f / 1024 / 256;
        if (yn - yd == 1) fb_blit(xd, yd, hz_gel.img + (uint32_t)j * (uint32_t)w, w, 1, w);
        else fb_blit_scale(xd, yd, w, yn - yd, hz_gel.img + (uint32_t)j * (uint32_t)w, w, 1, w);
    }
    fb_reset_clip();
    fb_tema_pon(tema);
    fb_damage(u0, v0, u1 - u0, v1 - v0);
    hz_gel.pintado = n;
}
/* un paso del muelle (cada 16 ms): lo que se movio la ventana lo deja atras, y el muelle lo devuelve */
static void hz_gel_paso(void)
{
    const struct her_win_node *v = &her_windows[her_num_windows - 1];
    int32_t dx = (int32_t)v->x - hz_gel.px, dy = (int32_t)v->y - hz_gel.py;
    hz_gel.px = (int32_t)v->x; hz_gel.py = (int32_t)v->y;
    hz_gel.sx -= dx * 256; hz_gel.sy -= dy * 256;            /* SOMA_511_GELATINA: 1 px de retraso por px movido y un muelle mas blando */
    hz_gel.vx = hz_gel.vx * 215 / 256 - hz_gel.sx * 20 / 256; hz_gel.vy = hz_gel.vy * 215 / 256 - hz_gel.sy * 20 / 256;   /* (antes 0,6 y 46: con el
                                                                         raton de verdad el retraso no pasaba de 2 px y no se notaba) */
    hz_gel.sx += hz_gel.vx; hz_gel.sy += hz_gel.vy;
    int32_t lim = 48 * 256;
    if (hz_gel.sx > lim) hz_gel.sx = lim;
    if (hz_gel.sx < -lim) hz_gel.sx = -lim;
    if (hz_gel.sy > lim) hz_gel.sy = lim;
    if (hz_gel.sy < -lim) hz_gel.sy = -lim;
}
static int hz_gel_quieta(void)
{
    int32_t a = hz_gel.sx < 0 ? -hz_gel.sx : hz_gel.sx, b = hz_gel.sy < 0 ? -hz_gel.sy : hz_gel.sy;
    int32_t c = hz_gel.vx < 0 ? -hz_gel.vx : hz_gel.vx, d = hz_gel.vy < 0 ? -hz_gel.vy : hz_gel.vy;
    return a < 128 && b < 128 && c < 64 && d < 64;
}
/* la ventana se ha movido (arrastre): 1 si la ha pintado esto (el llamador ya no repinta el escritorio) */
static int hz_gel_mueve(uint32_t W, uint32_t H)
{
    if (!hz_gel_puede() || (hz_gel.on && (hz_gel.wid != her_windows[her_num_windows - 1].wid || hz_gel.w != (int32_t)her_windows[her_num_windows - 1].w ||
                                         hz_gel.h != (int32_t)her_windows[her_num_windows - 1].h || hz_gel.W != (int32_t)W || hz_gel.H != (int32_t)H))) {
        if (hz_gel.on) hz_gel_fin();
        return 0;
    }
    if (!hz_gel.on && !hz_gel_empieza(W, H)) return 0;
    uint64_t now = timer_get_uptime_ms();
    if (now - hz_gel.t < 16u) return 1;                      /* como mucho cada 16 ms (como antes) */
    hz_gel.t = now;
    hz_gel_paso();
    hz_gel_pinta();
    return 1;
}
/* sin mover el raton, la gelatina sigue hasta quedarse quieta */
static void hz_gel_tick(void)
{
    if (!hz_gel.on || !her_dragging) return;
    if (!hz_gel_puede() || her_windows[her_num_windows - 1].wid != hz_gel.wid) { hz_gel_fin(); her_refresh_all(); fb_present(); return; }
    uint64_t now = timer_get_uptime_ms();
    if (now - hz_gel.t < 16u || hz_gel_quieta()) return;
    hz_gel.t = now;
    hz_gel_paso();
    hz_gel_pinta();
    mouse_draw_cursor(mouse_x, mouse_y);
    fb_present();
}
/* al soltar: tiembla hasta quedarse quieta (como mucho 450 ms) y se vuelve a pintar todo de verdad */
static void hz_gel_suelta(void)
{
    if (!hz_gel.on) return;
    if (her_num_windows > 0 && her_windows[her_num_windows - 1].wid == hz_gel.wid && hz_gn_puede()) {
        uint64_t t0 = timer_get_uptime_ms(), ult = 0;
        while (!hz_gel_quieta() && timer_get_uptime_ms() - t0 < 700u) {                 /* SOMA_511_GELATINA: algo mas de temblor */
            uint64_t now = timer_get_uptime_ms();
            if (now - ult >= 16u) { ult = now; hz_gel_paso(); hz_gel_pinta(); if (hz_anim_raton() == 2) break; mouse_draw_cursor(mouse_x, mouse_y); fb_present(); }   /* SOMA_510 */
            thread_sleep(1);
        }
    }
    hz_gel_fin();
}
