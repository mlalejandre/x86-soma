/* SOMA_1071_OBS_PLANO: la vista "Casa" del radar: el plano de habitaciones de un piso, a escala (sin apretar lo lejano), con el equipo y los
 * emisores situados encima. Las habitaciones se dibujan arrastrando de una esquina a la opuesta, se les pone nombre, y se ajustan
 * arrastrando una esquina, una pared o la habitacion entera. Va metido en obs_gui.c, que es quien tiene con que pintar. */

static int g_md;                                                  /* SOMA_1073_OBS_MEDIR: el paso del asistente de medir con la camara (0: no se esta midiendo) */
static const int CA_PPM[] = { 14, 20, 28, 40, 56, 80, 112 };       /* pixeles por metro */
static int g_ca_z = 3, g_ca_sigue = 1, g_ca_cx, g_ca_cy; static int32_t g_ca_ox, g_ca_oy;   /* escala, si el centro sigue al equipo, y el centro (px y mm) */
static int g_ca_borra;                                             /* si se pidio borrar la elegida */
static int g_ca_arr, g_ca_k, g_ca_mov; static int32_t g_ca_x0, g_ca_y0; static struct obs_hab g_ca_h;   /* lo que se arrastra: 1 el plano, 2 nueva, 3 esquina, 4 pared, 5 entera */
static int g_ca_vx, g_ca_vy, g_ca_vw, g_ca_vh;                    /* el recuadro de la vista: nada se pinta fuera */

static void cero_hab(struct obs_hab *h) { uint8_t *p = (uint8_t *)h; for (uint32_t i = 0; i < sizeof *h; i++) p[i] = 0; }
static int ca_piso(void) { return g_piso == 9 || !g_s.pisos_ver ? 0 : g_piso; }
static int ca_ppm(void) { return CA_PPM[g_ca_z]; }
static int ca_px16(int32_t X) { return g_ca_cx * 16 + (int)(((int64_t)(X - g_ca_ox) * ca_ppm() * 16) / 1000); }
static int ca_py16(int32_t Y) { return g_ca_cy * 16 - (int)(((int64_t)(Y - g_ca_oy) * ca_ppm() * 16) / 1000); }
static int32_t ca_red(int64_t v) { return (int32_t)((v >= 0 ? v + 50 : v - 50) / 100 * 100); }      /* a los 10 cm */
static int32_t ca_mx(int px) { return g_ca_ox + (int32_t)((int64_t)(px - g_ca_cx) * 1000 / ca_ppm()); }
static int32_t ca_my(int py) { return g_ca_oy - (int32_t)((int64_t)(py - g_ca_cy) * 1000 / ca_ppm()); }
static uint32_t ca_color(int piso) { return piso > 0 ? C_PARRIBA : piso < 0 ? C_PABAJO : C_PMIO; }

/* una linea recortada al recuadro de la vista (Liang-Barsky), en 1/16 de pixel */
static void ca_lin(int x0, int y0, int x1, int y1, int g16, uint32_t c)
{
    int64_t xa = (int64_t)g_ca_vx * 16, xb = (int64_t)(g_ca_vx + g_ca_vw) * 16, ya = (int64_t)g_ca_vy * 16, yb = (int64_t)(g_ca_vy + g_ca_vh) * 16;
    int64_t dx = x1 - x0, dy = y1 - y0, t0 = 0, t1 = 1 << 16;
    int64_t P[4] = { -dx, dx, -dy, dy }, Q[4] = { x0 - xa, xb - x0, y0 - ya, yb - y0 };
    for (int i = 0; i < 4; i++) {
        if (!P[i]) { if (Q[i] < 0) return; continue; }
        int64_t t = Q[i] * 65536 / P[i];
        if (P[i] < 0) { if (t > t1) return; if (t > t0) t0 = t; } else { if (t < t0) return; if (t < t1) t1 = t; }
    }
    lin(x0 + (int)(dx * t0 / 65536), y0 + (int)(dy * t0 / 65536), x0 + (int)(dx * t1 / 65536), y0 + (int)(dy * t1 / 65536), g16, c);
}
/* el relleno de una habitacion: por cada linea de la pantalla, los tramos que quedan dentro */
static void ca_relleno(const struct obs_hab *h, uint32_t col)
{
    int X[OBS_HAB_V], Y[OBS_HAB_V], y0 = 1 << 30, y1 = -(1 << 30);
    for (int i = 0; i < h->n; i++) { X[i] = ca_px16(h->x[i]); Y[i] = ca_py16(h->y[i]); if (Y[i] < y0) y0 = Y[i]; if (Y[i] > y1) y1 = Y[i]; }
    y0 = y0 / 16; y1 = y1 / 16; if (y0 < g_ca_vy) y0 = g_ca_vy; if (y1 >= g_ca_vy + g_ca_vh) y1 = g_ca_vy + g_ca_vh - 1;
    for (int y = y0; y <= y1; y += 1) {
        int c[OBS_HAB_V], n = 0, yy = y * 16 + 8;
        for (int i = 0; i < h->n; i++) { int j = (i + 1) % h->n; if ((Y[i] > yy) != (Y[j] > yy)) c[n++] = X[i] + (int)((int64_t)(X[j] - X[i]) * (yy - Y[i]) / (Y[j] - Y[i])); }
        for (int a = 1; a < n; a++) { int v = c[a], b = a; while (b && c[b - 1] > v) { c[b] = c[b - 1]; b--; } c[b] = v; }
        for (int a = 0; a + 1 < n; a += 2) {
            int xa = (c[a] + 8) / 16, xb = (c[a + 1] + 8) / 16; if (xa < g_ca_vx) xa = g_ca_vx; if (xb > g_ca_vx + g_ca_vw) xb = g_ca_vx + g_ca_vw;
            if (xb > xa) fb_fill_rrect_aa(xa, y, xb - xa, 1, 0, col);
        }
    }
}
static int ca_dentro(int px, int py, int m) { return px >= g_ca_vx + m && px < g_ca_vx + g_ca_vw - m && py >= g_ca_vy + m && py < g_ca_vy + g_ca_vh - m; }
static void ca_m2(char *t, int64_t mm2, int max)                   /* "18,5 m2" */
{
    int64_t d = (mm2 + 50000) / 100000; s_num(t, d / 10, max); s_cat(t, ",", max); s_num(t, d % 10, max); s_cat(t, " m\302\262", max);
}
static void ca_lado(char *t, uint32_t mm, int max)                 /* "4,20 m" */
{
    uint32_t c = (mm + 5) / 10; t[0] = 0; s_num(t, c / 100, max); s_cat(t, ",", max); if (c % 100 < 10) s_cat(t, "0", max); s_num(t, c % 100, max); s_cat(t, " m", max);
}
/* SOMA_1072_OBS_MOVIMIENTO: por donde se mueve algo (con el equipo quieto): el mapa de evidencia, las lineas a cada senal fija y las cuentas */
static struct obs_act_mapa g_am; static int g_am_ok, g_nal, g_act_calc; static struct obs_act_fila g_al[OBS_ACT_ENLACES];
static void ca_actividad(void)
{
    if (!g_am_ok || g_s.act < 2) return;
    if (g_am.sin_sitio) goto lineas;
    int lado = (int)((int64_t)g_am.celda_mm * ca_ppm() / 1000) + 1, flojo = g_am.p_mil < 300;
    for (int cy = 0; cy < OBS_ACT_G; cy++) for (int cx = 0; cx < OBS_ACT_G; cx++) {
        int s = g_am.S[cy * OBS_ACT_G + cx]; if (s < 96) continue;                                /* menos de 1,5 nats: nada que ensenar */
        int px = ca_px16(g_am.x0 + cx * g_am.celda_mm) / 16, py = ca_py16(g_am.y0 + (cy + 1) * g_am.celda_mm) / 16, x1 = px + lado, y1 = py + lado;
        if (px < g_ca_vx) px = g_ca_vx;
        if (py < g_ca_vy) py = g_ca_vy;
        if (x1 > g_ca_vx + g_ca_vw) x1 = g_ca_vx + g_ca_vw;
        if (y1 > g_ca_vy + g_ca_vh) y1 = g_ca_vy + g_ca_vh;
        if (x1 <= px || y1 <= py) continue;
        int a = 0x18 + (s - 96) * 0x70 / 512, zona68 = s >= g_am.nivel68_q6 && g_am.p_mil >= 500; if (a > 0x88) a = 0x88; if (flojo) a /= 3;
        fb_fill_rrect_aa(px, py, x1 - px, y1 - py, 0, AL(a, zona68 ? 0x00F97316 : C_AMBAR));
    }
lineas:
    for (int k = 0; k < g_nal; k++) if (g_al[k].situado && g_al[k].listo)                       /* la linea de cada senal: gris si esta tranquila, ambar si tiembla */
        ca_lin(ca_px16(g_s.act_x), ca_py16(g_s.act_y), ca_px16(g_al[k].x), ca_py16(g_al[k].y), g_al[k].nivel >= 25 ? 22 : 12, g_al[k].nivel >= 25 ? AL(0x60 + g_al[k].nivel, C_AMBAR) : AL(0x38, 0x0091A0BA));
}
static void ca_sigma(char *t, int32_t v_q8, int max)               /* la raiz de una varianza en dB2 (1/256): "1,4 dB" */
{
    uint32_t d = obs_hab_raiz((uint64_t)(v_q8 < 0 ? 0 : v_q8) * 100 / 256); s_num(t, d / 10, max); s_cat(t, ",", max); s_num(t, d % 10, max);
}
static void ca_act_mandos(int x, int y, int w, int h)
{
    int x0 = x + w - 4 - 214, cx = x + w / 2; (void)h;
    ficha_chip(x0, y + 68, g_s.act ? "Movimiento: vigilando" : "Movimiento: sin vigilar", g_s.act != 0, C_AMBAR, Z_CASA, 6);
    if (!g_s.act) return;
    ficha_chip(x0, y + 100, g_act_calc ? "Cuentas: a la vista" : "Ver las cuentas", g_act_calc, C_AMBAR, Z_CASA, 7);
    char t[160]; uint32_t col = C_DIM; t[0] = 0;
    if (!g_s.act_enlaces) s_cat(t, "Vigilando: a\303\272n no se oye ninguna se\303\261al fija", sizeof t);
    else if (g_s.act == 1) { s_cat(t, "Aprendiendo el reposo: no muevas el port\303\241til ni pases cerca \302\267 ", sizeof t); s_num(t, g_s.act_listos, sizeof t); s_cat(t, " de ", sizeof t); s_num(t, g_s.act_enlaces, sizeof t); col = C_AMBAR; }
    else if (g_s.act_activo) {
        s_cat(t, "Movimiento", sizeof t); col = 0x00FDBA74;
        if (g_s.act_junto) s_cat(t, " junto al equipo (o se ha movido el equipo)", sizeof t);
        else if (g_s.act_sin_sitio || !g_s.act_situados) s_cat(t, ", pero no s\303\251 d\303\263nde: lo que tiembla no est\303\241 situado", sizeof t);
        else for (int k = 0; k < g_nh; k++) if (!g_h[k].piso && g_h[k].nombre[0] && obs_hab_dentro(&g_h[k], g_am.mx, g_am.my)) { s_cat(t, " \302\267 ", sizeof t); s_cat(t, g_h[k].nombre, sizeof t); break; }
        s_cat(t, " \302\267 ", sizeof t); s_num(t, g_s.act_p_mil / 10, sizeof t); s_cat(t, " %", sizeof t);
    } else { s_cat(t, "Sin movimiento \302\267 ", sizeof t); s_num(t, g_s.act_listos, sizeof t); s_cat(t, g_s.act_situados ? " se\303\261ales fijas vigilando" : " se\303\261ales fijas, ninguna situada: haz el recorrido para saber por d\303\263nde", sizeof t); }
    { int a = tw(t, 11, 1) + 30; if (a > w - 460) a = w - 460; if (a > 80) { caja(cx - a / 2, y + 6, a, 26, 13, AL(0xE0, 0x00131D31)); if (g_s.act_activo) borde(cx - a / 2, y + 6, a, 26, 13, AL(0xB0, 0x00F97316)); txr(cx - a / 2 + 15, y + 6, 26, t, 11, col, 1, a - 30); } }
    if (!g_act_calc) return;
    {   /* las cuentas: cada senal fija, lo que tiembla en reposo y ahora, y la evidencia; y el resultado */
        int n = g_nal > 8 ? 8 : g_nal, aw = 330, ah = 96 + n * 20, bx = x + w - 4 - aw, by = y + 132, o[OBS_ACT_ENLACES];
        for (int k = 0; k < g_nal; k++) o[k] = k;
        for (int a = 1; a < g_nal; a++) { int v = o[a], b = a; while (b && g_al[o[b - 1]].llr_q8 < g_al[v].llr_q8) { o[b] = o[b - 1]; b--; } o[b] = v; }
        caja(bx, by, aw, ah, 14, AL(0xF0, C_CARD2)); borde(bx, by, aw, ah, 14, FF(0x002B3C5E));
        tx(bx + 12, by + 8, 18, "Se\303\261al fija", 10, C_FAINT, 0); txd(bx + aw - 150, by + 8, 18, "reposo", 10, C_FAINT, 0); txd(bx + aw - 86, by + 8, 18, "ahora", 10, C_FAINT, 0); txd(bx + aw - 12, by + 8, 18, "evidencia", 10, C_FAINT, 0);
        for (int k = 0; k < n; k++) {
            const struct obs_act_fila *f = &g_al[o[k]]; const struct obs_fila *e = fila(f->emisor); int yy = by + 28 + k * 20; char q[24];
            txr(bx + 12, yy, 18, e ? e->titulo : "?", 10, f->situado ? C_TXT : C_DIM, 0, aw - 220);
            if (!f->listo) { txd(bx + aw - 12, yy, 18, "aprendiendo", 10, C_FAINT, 0); continue; }
            q[0] = 0; ca_sigma(q, f->base_q8, sizeof q); txd(bx + aw - 150, yy, 18, q, 10, C_DIM, 0); q[0] = 0; ca_sigma(q, f->ahora_q8, sizeof q); s_cat(q, " dB", sizeof q); txd(bx + aw - 86, yy, 18, q, 10, C_DIM, 0);
            q[0] = 0; { int32_t v = f->llr_q8 < 0 ? -f->llr_q8 : f->llr_q8; s_cat(q, f->llr_q8 < 0 ? "\342\210\222" : "+", sizeof q); s_num(q, v / 256, sizeof q); s_cat(q, ",", sizeof q); s_num(q, v % 256 * 10 / 256, sizeof q); }
            txd(bx + aw - 12, yy, 18, q, 10, f->llr_q8 >= 512 ? 0x00FDBA74 : f->llr_q8 > 0 ? C_AMBAR : C_FAINT, f->llr_q8 >= 512);
        }
        { char q[120]; int yy = by + 32 + n * 20; fb_fill_rect((uint32_t)(bx + 12), (uint32_t)yy, (uint32_t)(aw - 24), 1, C_LINE);
          q[0] = 0; s_cat(q, "Probabilidad de movimiento: ", sizeof q); s_num(q, g_am.p_mil / 10, sizeof q); s_cat(q, " %", sizeof q); tx(bx + 12, yy + 6, 18, q, 11, C_TXT, 1);
          q[0] = 0; if (g_am.p_mil >= 500 && g_s.act_situados) { s_cat(q, "Zona con el 68 %: ", sizeof q); ca_m2(q, (int64_t)g_am.area68_dm2 * 10000, sizeof q); } else s_cat(q, "El reposo y lo de ahora, en dB de temblor", sizeof q); tx(bx + 12, yy + 24, 16, q, 10, C_DIM, 0);
          tx(bx + 12, yy + 40, 16, "Evidencia en nats: +2 es 7 contra 1; se suma por celda", 10, C_FAINT, 0); }
    }
}
static void ca_hab(const struct obs_hab *h, int k, int sel)
{
    uint32_t col = ca_color(h->piso); int en = !sel && !g_ca_arr && g_hov == Z_FONDO_MAPA && g_hov_id == 2 + k;
    ca_relleno(h, AL(sel ? 0x44 : en ? 0x30 : 0x22, col));
    for (int i = 0; i < h->n; i++) { int j = (i + 1) % h->n; ca_lin(ca_px16(h->x[i]), ca_py16(h->y[i]), ca_px16(h->x[j]), ca_py16(h->y[j]), sel ? 34 : 26, sel ? FF(col) : AL(0xD0, col)); }
    int32_t cx, cy; obs_hab_centro(h, &cx, &cy); int px = ca_px16(cx) / 16, py = ca_py16(cy) / 16;
    if (ca_dentro(px, py, 40)) {
        char t[40]; const char *nom = h->nombre[0] ? h->nombre : "Sin nombre"; int ancho = (int)(obs_hab_raiz((uint64_t)obs_hab_area_mm2(h)) * (uint32_t)ca_ppm() / 1000);
        if (ancho > 46) { txc(px - 100, 200, py - 17, 18, nom, ancho > 110 ? 13 : 11, sel ? C_TXT : 0x00C9D4E6, 1); t[0] = 0; ca_m2(t, obs_hab_area_mm2(h), sizeof t); if (h->medida && h->err_mm) { s_cat(t, " \302\267 \302\261", sizeof t); s_dist(t, h->err_mm, sizeof t); } txc(px - 100, 200, py + 2, 16, t, 10, C_DIM, 0); }
    }
    if (!sel) return;
    for (int i = 0; i < h->n; i++) {                                /* lo que mide cada pared, por fuera; y por donde cogerla */
        int j = (i + 1) % h->n, ax = ca_px16(h->x[i]) / 16, ay = ca_py16(h->y[i]) / 16, bx = ca_px16(h->x[j]) / 16, by = ca_py16(h->y[j]) / 16, mx = (ax + bx) / 2, my = (ay + by) / 2;
        int64_t nx = by - ay, ny = ax - bx; if (obs_hab_area2(h) < 0) { nx = -nx; ny = -ny; }      /* hacia fuera (en pantalla la y va al reves) */
        uint32_t l = obs_hab_raiz((uint64_t)(nx * nx + ny * ny)); if (!l) l = 1;
        char t[20]; ca_lado(t, obs_hab_lado_mm(h, i), sizeof t); int a = tw(t, 10, 0) + 10, sep = 16 + (int)((nx < 0 ? -nx : nx) * (a / 2 - 4) / l), ox = (int)(nx * sep / l), oy = (int)(ny * sep / l);
        if (ca_dentro(mx + ox, my + oy, 26)) { caja(mx + ox - a / 2, my + oy - 9, a, 18, 9, AL(0xD8, 0x000B1424)); txc(mx + ox - a / 2, a, my + oy - 9, 18, t, 10, 0x00C9D4E6, 0); }
        if (ca_dentro(mx, my, 8)) { int e2 = encima(Z_HABV, 8 + i) || (g_ca_arr == 4 && g_ca_k == i); disco(mx, my, e2 ? 7 : 5, FF(0x000B1424)); disco(mx, my, e2 ? 5 : 3, FF(col)); zona(mx - 11, my - 11, 22, 22, Z_HABV, 8 + i); }
    }
    for (int i = 0; i < h->n; i++) {
        int ax = ca_px16(h->x[i]) / 16, ay = ca_py16(h->y[i]) / 16, e2 = encima(Z_HABV, i) || (g_ca_arr == 3 && g_ca_k == i);
        if (ca_dentro(ax, ay, 8)) { caja(ax - (e2 ? 7 : 6), ay - (e2 ? 7 : 6), e2 ? 14 : 12, e2 ? 14 : 12, 3, FF(0x00FFFFFF)); caja(ax - 4, ay - 4, 8, 8, 2, FF(col)); zona(ax - 11, ay - 11, 22, 22, Z_HABV, i); }
    }
}
static void ca_emisores(int piso)
{
    int sin = 0;
    for (int k = 0; k < g_nf; k++) {
        const struct obs_fila *f = &g_f[k]; if (!se_ve(f) || !cabeza(k)) continue;
        if (!f->situado) { sin++; continue; }
        int fp = f->alto_ok == 2 ? f->piso : 0, otro = fp != piso, px = ca_px16(g_s.aqui_x + f->x_mm) / 16, py = ca_py16(g_s.aqui_y + f->y_mm) / 16; if (!ca_dentro(px, py, 16)) continue;
        int sel = g_sel == f->i, hov = encima(Z_EMISOR, f->i), gordo = f->conocido || f->tipo == OBS_T_WIFI || f->clase, rr = sel ? 15 : 12; uint32_t col = color_de(f);
        if (f->err_mm && !otro && (sel || hov)) { int re = (int)((uint64_t)f->err_mm * (uint32_t)ca_ppm() / 1000); if (re > rr + 2 && re < g_ca_vw) arco(px * 16, py * 16, re * 16, 0, 360, 14, AL(0x70, col)); }
        if (gordo) {
            disco(px, py, rr, FF(0x000B1424)); disco(px, py, rr, AL(sel ? 0x90 : otro ? 0x20 : 0x40, col)); arco(px * 16, py * 16, rr * 16, 0, 360, f->conocido || sel ? 30 : 18, otro ? AL(0x60, col) : FF(col));
            icono(icono_de(f), px, py, sel ? 8 : 7, otro ? 0x0093A1B8 : 0x00FFFFFF);
        } else { disco(px, py, sel || hov ? 9 : 6, AL(30, col)); disco(px, py, sel || hov ? 5 : 3, otro ? AL(0x90, col) : FF(col)); }
        if (otro) { uint32_t cf = FF(ca_color(fp)); int bx = px + rr - 1, by = py - rr + 1, s = fp > piso ? 1 : -1; disco(bx, by, 7, FF(0x000B1424)); L(bx - 4, by + 2 * s, bx, by - 3 * s, 22, cf); L(bx, by - 3 * s, bx + 4, by + 2 * s, 22, cf); }
        if ((gordo && !otro && ca_ppm() >= 28) || sel || hov) { int a = tw(f->titulo, 10, f->conocido); if (ca_dentro(px, py + rr + 10, 4) && px - a / 2 > g_ca_vx && px + a / 2 < g_ca_vx + g_ca_vw) txc(px - a / 2, a, py + rr + 1, 16, f->titulo, 10, sel || f->conocido ? C_TXT : C_DIM, f->conocido); }
        zona(px - rr - 4, py - rr - 4, 2 * rr + 8, 2 * rr + 8, Z_EMISOR, f->i);
    }
    if (sin) { char t[64]; t[0] = 0; s_num(t, sin, sizeof t); s_cat(t, " sin situar: saldr\303\241n al hacer el recorrido", sizeof t); int a = tw(t, 10, 0) + 20; caja(g_ca_vx + 4, g_ca_vy + 68, a, 22, 11, AL(0xC0, 0x00131D31)); txc(g_ca_vx + 4, a, g_ca_vy + 68, 22, t, 10, C_DIM, 0); }
}
static void pinta_casa(int x, int y, int w, int h)
{
    int piso = ca_piso(), ppm, cx = x + w / 2, cy = y + h / 2;
    g_ca_vx = x; g_ca_vy = y; g_ca_vw = w; g_ca_vh = h; g_ca_cx = cx; g_ca_cy = cy; ppm = ca_ppm();
    if (g_ca_sigue && !g_ca_arr) { g_ca_ox = g_s.aqui_x; g_ca_oy = g_s.aqui_y; }
    if (g_ca_sel >= g_nh) g_ca_sel = -1;
    caja(x, y, w, h, 16, FF(0x00090F1C)); zona(x, y, w, h, Z_FONDO_MAPA, 1);
    {   /* la cuadricula: una linea por metro (cada cinco, mas marcada); con poca escala, solo las de cinco */
        int32_t m0 = ca_mx(x) / 1000 - 1, m1 = ca_mx(x + w) / 1000 + 1, n0 = ca_my(y + h) / 1000 - 1, n1 = ca_my(y) / 1000 + 1;
        for (int32_t m = m0; m <= m1; m++) { int px = ca_px16(m * 1000) / 16, g5 = m % 5 == 0; if (px > x + 8 && px < x + w - 8 && (g5 || ppm >= 28)) fb_fill_rect((uint32_t)px, (uint32_t)(y + 8), 1, (uint32_t)(h - 16), g5 ? 0x00182338 : 0x00101829); }
        for (int32_t m = n0; m <= n1; m++) { int py = ca_py16(m * 1000) / 16, g5 = m % 5 == 0; if (py > y + 8 && py < y + h - 8 && (g5 || ppm >= 28)) fb_fill_rect((uint32_t)(x + 8), (uint32_t)py, (uint32_t)(w - 16), 1, g5 ? 0x00182338 : 0x00101829); }
    }
    g_am_ok = g_s.act ? obs_srv_act_mapa(&g_am) : 0; g_nal = g_s.act ? obs_srv_act_enlaces(g_al, OBS_ACT_ENLACES) : 0;
    if (piso == 0) ca_actividad();
    for (int k = 0; k < g_nh; k++) if (g_h[k].piso == piso && k != g_ca_sel) { ca_hab(&g_h[k], k, 0); }
    for (int k = 0; k < g_nh; k++) if (g_h[k].piso == piso && k != g_ca_sel && !g_ca_arr && !g_ca_nueva) {      /* tocar dentro de una la elige */
        int x0 = 1 << 30, y0 = 1 << 30, x1 = -(1 << 30), y1 = -(1 << 30); for (int i = 0; i < g_h[k].n; i++) { int px = ca_px16(g_h[k].x[i]) / 16, py = ca_py16(g_h[k].y[i]) / 16; if (px < x0) x0 = px; if (px > x1) x1 = px; if (py < y0) y0 = py; if (py > y1) y1 = py; }
        x0 = x0 < x ? x : x0; y0 = y0 < y ? y : y0; x1 = x1 > x + w ? x + w : x1; y1 = y1 > y + h ? y + h : y1;
        zona(x0, y0, x1 - x0, y1 - y0, Z_FONDO_MAPA, 2 + k);
    }
    if (piso == 0) {                                                /* el equipo, con su margen si esta situado */
        int px = ca_px16(g_s.aqui_x) / 16, py = ca_py16(g_s.aqui_y) / 16;
        if (ca_dentro(px, py, 20)) {
            if (g_s.yo == 2) { int re = (int)((uint64_t)g_s.yo_r68 * (uint32_t)ppm / 1000); if (re > 20 && re < w) { disco(px, py, re, AL(0x12, C_CON)); arco(px * 16, py * 16, re * 16, 0, 360, 14, AL(0x70, C_CON)); } }
            disco(px, py, 15, FF(0x000B1424)); arco(px * 16, py * 16, 15 * 16, 0, 360, 26, FF(g_s.on ? C_CON : C_FAINT)); icono(OC_PC, px, py, 8, 0x00FFFFFF);
        }
    }
    ca_emisores(piso);
    if (g_ca_sel >= 0 && g_h[g_ca_sel].piso == piso) ca_hab(g_ca_arr >= 3 ? &g_ca_h : &g_h[g_ca_sel], g_ca_sel, 1);
    if (g_ca_arr == 2 && g_ca_mov > 6) ca_hab(&g_ca_h, -1, 1);
    mandos_radar(x, y, w, h, cx, cy); ca_act_mandos(x, y, w, h);
    if (g_s.pisos_ver && (g_s.pisos_arriba || g_s.pisos_abajo)) pinta_pisos(x + 4, cy, 140);
    {   /* la escala: un tramo de 1 m (o de 5) */
        int m = ppm >= 28 ? 1 : 5, a = m * ppm, bx = x + w - 48 - a, by = y + h - 20; fb_fill_rect((uint32_t)bx, (uint32_t)by, (uint32_t)a, 2, C_DIM); fb_fill_rect((uint32_t)bx, (uint32_t)(by - 4), 1, 6, C_DIM); fb_fill_rect((uint32_t)(bx + a - 1), (uint32_t)(by - 4), 1, 6, C_DIM);
        txd(bx - 6, by - 9, 18, m == 1 ? "1 m" : "5 m", 10, C_DIM, 0);
    }
    /* abajo, en el centro: lo que se puede hacer */
    int by = y + h - 46;
    if (g_edit == 4 && g_ca_sel >= 0) {
        int a = w < 480 ? w - 40 : 440, bx = cx - a / 2; caja(bx, by - 62, a, 100, 14, FF(C_CARD2)); borde(bx, by - 62, a, 100, 14, FF(0x002B3C5E));
        tf_render(&g_tf, bx + 12, by - 52, a - 24, 38, 1, "Nombre: Sal\303\263n, Cocina, Dormitorio\342\200\246", C_TXT); zona(bx + 12, by - 52, a - 24, 38, Z_CAMPO, 0);
        boton(bx + 12, by - 6, (a - 32) / 2, 34, -1, "Cancelar", 0, Z_NOMBRE_NO, 0); boton(bx + 20 + (a - 32) / 2, by - 6, (a - 32) / 2, 34, I_BIEN, "Guardar", 1, Z_NOMBRE_OK, 0);
    } else if (g_ca_nueva) {
        const char *q = "Arrastra de una esquina de la habitaci\303\263n a la opuesta"; int a = tw(q, 12, 0) + 130, bx = cx - a / 2; caja(bx, by, a, 38, 19, FF(C_CARD2)); borde(bx, by, a, 38, 19, AL(0xB0, C_PMIO));
        tx(bx + 18, by, 38, q, 12, C_TXT, 0); boton(bx + a - 100, by + 3, 94, 32, -1, "Cancelar", 0, Z_CASA, 0);
    } else if (g_ca_sel >= 0) {
        int a = w < 720 ? w - 40 : 680, bx = cx - a / 2, bw = (a - 50 - 84) / 4, ver = g_s.pisos_ver; caja(bx, by - 6, a, 46, 16, FF(C_CARD2)); borde(bx, by - 6, a, 46, 16, FF(0x002B3C5E));
        boton(bx + 10, by, 34, 34, I_GIRO, "", 0, Z_CASA, 8); boton(bx + 48, by, 34, 34, I_GIRO, "", 0, Z_CASA, 9); tx(bx + 22, by + 20, 12, "\342\210\222", 9, 0x00FFFFFF, 1); tx(bx + 60, by + 20, 12, "+", 9, 0x00FFFFFF, 1); bx += 84;   /* girarla 5 grados a un lado o a otro */
        boton(bx + 10, by, bw, 34, -1, "Nombre", 0, Z_CASA, 1);
        boton(bx + 20 + bw, by, bw, 34, -1, "Repetir arriba", ver && piso + 1 <= g_s.pisos_arriba && g_nh < OBS_HAB_MAX ? 0 : -1, Z_CASA, 3);      /* los pisos de un edificio suelen ser iguales */
        boton(bx + 30 + 2 * bw, by, bw, 34, -1, "Repetir abajo", ver && piso - 1 >= -g_s.pisos_abajo && g_nh < OBS_HAB_MAX ? 0 : -1, Z_CASA, 5);
        boton(bx + 40 + 3 * bw, by, bw, 34, -1, g_ca_borra ? "\302\277Seguro?" : "Borrar", g_ca_borra ? 2 : 0, Z_CASA, 2);
    } else {
        int n = 0; for (int k = 0; k < g_nh; k++) n += g_h[k].piso == piso;
        int a = 190, nb = g_ca_sigue ? 2 : 3, bx = cx - (nb * a + (nb - 1) * 8) / 2; boton(bx, by, a, 36, I_MAS, n ? "Otra habitaci\303\263n" : "Dibujar una habitaci\303\263n", g_nh < OBS_HAB_MAX ? 1 : -1, Z_CASA, 0);
        boton(bx + a + 8, by, a, 36, -1, "Medirla con la c\303\241mara", g_nh < OBS_HAB_MAX ? 0 : -1, Z_CASA, 10);          /* SOMA_1073_OBS_MEDIR */
        if (!g_ca_sigue) boton(bx + 2 * a + 16, by, a, 36, -1, "Volver a mi sitio", 0, Z_CASA, 4);
        if (!n && !g_ca_arr) { char t[96], pn[28]; piso_nombre(pn, piso, 0, sizeof pn); t[0] = 0; s_cat(t, "A\303\272n no hay plano de este piso (", sizeof t); s_cat(t, pn, sizeof t); s_cat(t, ")", sizeof t); int e = tw(t, 11, 0) + 28; caja(cx - e / 2, y + 44, e, 26, 13, AL(0xD0, 0x00131D31)); txc(cx - e / 2, e, y + 44, 26, t, 11, C_DIM, 0); }
    }
}
/* las habitaciones, en la esfera: cada pared va donde iria un emisor que estuviera alli (con la escala del radar se curvan) */
static void esfera_habs(int R0, int Rr, int pisos)
{
    for (int k = 0; k < g_nh; k++) {
        const struct obs_hab *h = &g_h[k]; if (h->piso && (!pisos || h->piso > g_s.pisos_arriba || h->piso < -g_s.pisos_abajo)) continue;
        if (g_piso != 9 && g_s.pisos_ver && h->piso != g_piso) continue;
        int64_t H = (int64_t)h->piso * g_s.alto_planta_mm; uint32_t col = ca_color(h->piso);
        for (int i = 0; i < h->n; i++) {
            int j = (i + 1) % h->n, tr = (int)(obs_hab_lado_mm(h, i) / 350) + 1, hay = 0; struct p3 a = { 0, 0, 0 }; if (tr > 48) tr = 48;
            for (int q = 0; q <= tr; q++) {
                int64_t dx = h->x[i] + ((int64_t)h->x[j] - h->x[i]) * q / tr - g_s.aqui_x, dy = h->y[i] + ((int64_t)h->y[j] - h->y[i]) * q / tr - g_s.aqui_y;
                uint32_t ro = obs_pos_raiz((uint64_t)(dx * dx + dy * dy + H * H)); if (!ro) ro = 1;
                if (ro >= g_alc) { hay = 0; continue; }
                int64_t r = (int64_t)obs_radar_escala(ro, g_alc, R0, Rr) * 16; struct p3 b = proy((int)(r * dx / ro), (int)(r * dy / ro), (int)(r * H / (int64_t)ro));
                if (hay) lin(a.x, a.y, b.x, b.y, 18, AL(a.f + b.f >= 0 ? 0xC0 : 0x60, col));
                a = b; hay = 1;
            }
        }
        {   int32_t cx, cy; obs_hab_centro(h, &cx, &cy); int64_t dx = cx - g_s.aqui_x, dy = cy - g_s.aqui_y; uint32_t ro = obs_pos_raiz((uint64_t)(dx * dx + dy * dy + H * H));
            if (ro && ro < g_alc && h->nombre[0] && ro > 900) { int64_t r = (int64_t)obs_radar_escala(ro, g_alc, R0, Rr) * 16; struct p3 c = proy((int)(r * dx / ro), (int)(r * dy / ro), (int)(r * H / (int64_t)ro)); int a = tw(h->nombre, 10, 0); tx(c.x / 16 - a / 2, c.y / 16 - 8, 16, h->nombre, 10, col, 0); } }
    }
}
/* el raton en la vista Casa: arrastrar mueve el plano, dibuja una habitacion nueva o ajusta la elegida. Devuelve si hay que repintar */
static void ca_trae(void) { g_nh = obs_srv_habs(g_h, OBS_HAB_MAX); if (g_ca_sel >= g_nh) g_ca_sel = -1; }
static int casa_raton(int mx, int my, int a, int id, int held)
{
    int32_t X = ca_mx(mx), Y = ca_my(my);
    if (!held) {
        int habia = g_ca_arr; g_ca_arr = 0; if (!habia) return 0;
        if (g_ca_mov <= 6) return 1;                                /* no se movio: fue una pulsacion, la atiende obs_gui_click */
        if (habia == 2) {
            if (!obs_hab_valida(&g_ca_h)) { mensaje("Demasiado peque\303\261a para ser una habitaci\303\263n", C_AMBAR); return 1; }
            int k = obs_srv_hab_pon(-1, &g_ca_h); ca_trae(); g_ca_nueva = 0;
            if (k >= 0) { g_ca_sel = k; g_edit = 4; g_cal = 0; tf_set(&g_tf, ""); } else mensaje("No caben m\303\241s habitaciones", C_AMBAR);
        } else if (habia >= 3 && g_ca_sel >= 0) {
            if (obs_srv_hab_pon(g_ca_sel, &g_ca_h) < 0) mensaje("As\303\255 no vale: las paredes se cruzan o queda muy peque\303\261a", C_AMBAR);
            ca_trae();
        }
        return 1;
    }
    if (!g_ca_arr) {
        g_ca_mov = 0; g_arr_mov = 0; g_arr_x = mx; g_arr_y = my; g_ca_x0 = ca_red(X); g_ca_y0 = ca_red(Y); g_ca_borra = 0;
        if (a == Z_HABV && g_ca_sel >= 0) { g_ca_arr = id < 8 ? 3 : 4; g_ca_k = id & 7; g_ca_h = g_h[g_ca_sel]; }
        else if (g_ca_nueva && (a == Z_FONDO_MAPA || a == Z_EMISOR)) { g_ca_arr = 2; cero_hab(&g_ca_h); g_ca_h.piso = (int8_t)ca_piso(); obs_hab_rect(&g_ca_h, g_ca_x0, g_ca_y0, g_ca_x0, g_ca_y0); }
        else if (a == Z_FONDO_MAPA && g_ca_sel >= 0 && g_h[g_ca_sel].piso == ca_piso() && obs_hab_dentro(&g_h[g_ca_sel], X, Y)) { g_ca_arr = 5; g_ca_h = g_h[g_ca_sel]; }
        else if (a == Z_FONDO_MAPA) g_ca_arr = 1;
        return 0;
    }
    if (mx == g_arr_x && my == g_arr_y) return 0;
    int dx = mx - g_arr_x, dy = my - g_arr_y, d = (dx < 0 ? -dx : dx) + (dy < 0 ? -dy : dy); g_ca_mov += d; g_arr_mov += d; g_arr_x = mx; g_arr_y = my;
    if (g_ca_arr == 1) { g_ca_sigue = 0; g_ca_ox -= (int32_t)((int64_t)dx * 1000 / ca_ppm()); g_ca_oy += (int32_t)((int64_t)dy * 1000 / ca_ppm()); }
    else if (g_ca_arr == 2) obs_hab_rect(&g_ca_h, g_ca_x0, g_ca_y0, ca_red(X), ca_red(Y));
    else if (g_ca_sel >= 0) {
        const struct obs_hab *o = &g_h[g_ca_sel]; int k = g_ca_k;
        if (g_ca_arr == 3) { g_ca_h.x[k] = ca_red(X); g_ca_h.y[k] = ca_red(Y); }
        else if (g_ca_arr == 5) { int32_t mxm = ca_red(X) - g_ca_x0, mym = ca_red(Y) - g_ca_y0; for (int i = 0; i < o->n; i++) { g_ca_h.x[i] = o->x[i] + mxm; g_ca_h.y[i] = o->y[i] + mym; } }
        else {                                                      /* una pared: se mueve a lo ancho, sin torcerse; si la habitacion era recta, sigue siendolo */
            int j = (k + 1) % o->n; int64_t ex = (int64_t)o->x[j] - o->x[k], ey = (int64_t)o->y[j] - o->y[k], nx = -ey, ny = ex, l = obs_hab_raiz((uint64_t)(ex * ex + ey * ey)); if (!l) l = 1;
            int64_t t = ca_red(((int64_t)(X - g_ca_x0) * nx + (int64_t)(Y - g_ca_y0) * ny) / l);
            g_ca_h = *o; g_ca_h.x[k] = o->x[k] + (int32_t)(nx * t / l); g_ca_h.y[k] = o->y[k] + (int32_t)(ny * t / l); g_ca_h.x[j] = o->x[j] + (int32_t)(nx * t / l); g_ca_h.y[j] = o->y[j] + (int32_t)(ny * t / l);
        }
    }
    return 1;
}
static void casa_pulsa(int id)                                     /* los botones de abajo */
{
    if (id == 0) { g_ca_nueva = !g_ca_nueva; g_ca_sel = -1; g_ca_borra = 0; if (g_edit == 4) g_edit = 0; }
    else if (id == 1 && g_ca_sel >= 0) { g_edit = 4; g_cal = 0; g_ca_borra = 0; tf_set(&g_tf, g_h[g_ca_sel].nombre); }
    else if (id == 2 && g_ca_sel >= 0) { if (!g_ca_borra) g_ca_borra = 1; else { obs_srv_hab_quita(g_ca_sel); g_ca_sel = -1; g_ca_borra = 0; ca_trae(); mensaje("Habitaci\303\263n borrada", C_CON); } }
    else if ((id == 3 || id == 5) && g_ca_sel >= 0) {
        struct obs_hab h = g_h[g_ca_sel]; h.piso = (int8_t)(h.piso + (id == 3 ? 1 : -1)); int k = obs_srv_hab_pon(-1, &h); g_ca_borra = 0;
        if (k >= 0) { ca_trae(); g_piso = h.piso; g_ca_sel = k; mensaje(id == 3 ? "Repetida en el piso de arriba" : "Repetida en el piso de abajo", C_CON); } else mensaje("No caben m\303\241s habitaciones", C_AMBAR);
    }
    else if (id == 4) g_ca_sigue = 1;
    else if (id == 6) { obs_srv_actividad(!g_s.act); if (g_s.act) g_act_calc = 0; else mensaje("Deja el port\303\241til quieto: primero aprendo c\303\263mo es el reposo", C_AMBAR); }
    else if (id == 7) g_act_calc = !g_act_calc;
    else if ((id == 8 || id == 9) && g_ca_sel >= 0) {                /* girar la elegida 5 grados alrededor de su centro (a los 10 mm, para que no se deforme al repetir) */
        struct obs_hab h = g_h[g_ca_sel]; int32_t cx, cy; obs_hab_centro(&h, &cx, &cy); int64_t sn = obs_mira_sen(id == 9 ? 5000 : -5000), cs = obs_mira_cos(5000);
        for (int i = 0; i < h.n; i++) { int64_t dx = h.x[i] - cx, dy = h.y[i] - cy, nx = (dx * cs + dy * sn) / 65536, ny = (dy * cs - dx * sn) / 65536; h.x[i] = cx + (int32_t)((nx >= 0 ? nx + 5 : nx - 5) / 10 * 10); h.y[i] = cy + (int32_t)((ny >= 0 ? ny + 5 : ny - 5) / 10 * 10); }
        if (obs_srv_hab_pon(g_ca_sel, &h) >= 0) ca_trae();
    }
    else if (id == 10) { g_md = 1; g_ca_sel = -1; g_ca_nueva = 0; }
}
static void casa_fondo(int id, int mx, int my)                                   /* se toco el plano: dentro de una habitacion la elige; fuera, suelta la elegida */
{
    if (g_ca_nueva) return;
    g_ca_borra = 0; if (g_edit == 4) g_edit = 0;
    if (id >= 2 && id - 2 < g_nh) { int32_t X = ca_mx(mx), Y = ca_my(my); int piso = ca_piso(), m = -1; int64_t am = 0;
        for (int k = 0; k < g_nh; k++) if (g_h[k].piso == piso && obs_hab_dentro(&g_h[k], X, Y)) { int64_t ar = obs_hab_area_mm2(&g_h[k]); if (m < 0 || ar < am) { m = k; am = ar; } }
        g_ca_sel = m >= 0 ? m : id - 2; g_sel = -1; }
    else g_ca_sel = -1;
}

/* ---------------------------------------------------------------- SOMA_1073_OBS_MEDIR: medir una habitacion con la camara y unos pasos.
 * El calculo esta en obs_mira.h; aqui, el asistente: 1 explicacion, 2 primera vuelta, 3 caminar, 4 segunda vuelta, 5 resultado. */
static struct obs_vg *g_mv[2]; static struct obs_mira_sol g_md_sol;
static int g_md, g_md_pasos = 3, g_md_manos, g_md_campo, g_md_esc = 100, g_md_ne; static uint32_t g_md_seq; static int32_t g_md_x0, g_md_y0;
static void medir_fin(void) { if (g_md) camera_stop(); g_md = 0; }
static struct obs_vg *md_v(void) { return g_mv[g_md == 4]; }
static int md_cuenta(const struct obs_vg *v, int tipo) { int n = 0; for (int k = 0; k < v->n_marcas; k++) n += v->marca[k].tipo == tipo; return n; }
static void medir_empieza(void)
{
    for (int k = 0; k < 2; k++) { if (!g_mv[k]) g_mv[k] = (struct obs_vg *)kmalloc(sizeof *g_mv[k]); if (!g_mv[k]) { mensaje("No hay memoria para medir", C_ROJO); return; } obs_vg_inicia(g_mv[k]); }
    struct camera_mode m[8]; int n = camera_modes(m, 8), e = -1; for (int k = 0; k < n; k++) if (m[k].w >= 320 && (e < 0 || m[k].w < m[e].w)) e = k;
    if (camera_start(e >= 0 ? m[e].w : 640, e >= 0 ? m[e].h : 480, 15) != 0) { struct camera_info in; camera_info(&in); mensaje(in.msg[0] ? in.msg : "No se pudo encender la c\303\241mara", C_ROJO); return; }
    g_md = 2; g_md_seq = 0; g_md_esc = 100; g_md_x0 = g_s.aqui_x; g_md_y0 = g_s.aqui_y; g_ca_sel = -1; g_ca_nueva = 0;
}
static void medir_calcula(void)
{
    int r = obs_mira_mide(g_mv[0], g_mv[1], g_md_pasos * 700, g_md_manos ? 350 : -150, 1500, &g_md_sol, &g_md_campo);
    if (!r) {
        char t[190]; const struct obs_mira_sol *o = &g_md_sol; t[0] = 0; s_cat(t, "medida con camara: campo ", sizeof t); s_num(t, g_md_campo, sizeof t); s_cat(t, g_md_manos ? " grados, en las manos, pasos " : " grados, sobre la mesa, pasos ", sizeof t); s_num(t, g_md_pasos, sizeof t);
        s_cat(t, o->es_rect ? ", rectangulo, se apartan mm " : ", no rectangulo, margen mm ", sizeof t); s_num(t, o->es_rect ? o->rect_rms_mm : o->err_medio_mm, sizeof t); s_cat(t, ", esquinas (mm):", sizeof t);
        for (int i = 0; i < o->n; i++) { s_cat(t, " ", sizeof t); s_num(t, o->x[i], sizeof t); s_cat(t, ",", sizeof t); s_num(t, o->y[i], sizeof t); }
        obs_srv_nota(t);                                               /* SOMA_1076_OBS_GRABADORA: al informe y a la grabacion */
        g_md = 5; camera_stop(); return;
    }
    mensaje(r == -3 ? "En las dos vueltas hay que marcar las mismas esquinas, y la referencia" : r == -4 ? "Las dos vueltas no concuerdan entre s\303\255: hay que repetir" : r == -5 ? "Una esquina queda en l\303\255nea con tu camino: elige otra referencia" : "La vuelta no cuadra: rep\303\255tela m\303\241s despacio", C_AMBAR);
    obs_vg_inicia(g_mv[0]); obs_vg_inicia(g_mv[1]); g_md = 2;
}
static void medir_pulsa(int id)
{
    struct obs_vg *v = g_md == 2 || g_md == 4 ? md_v() : 0;
    if (id == 0) medir_fin();
    else if (id == 1 && g_md == 1) medir_empieza();
    else if (id == 10 || id == 11) g_md_manos = id == 11;
    else if (id >= 12 && id <= 14) g_md_pasos = id - 10;
    else if (id == 2 && v) { if (!obs_vg_marca(v, OBS_VG_ESQUINA)) obs_srv_graba_camara(g_md == 4, 0, 0, 0, OBS_VG_ESQUINA); else mensaje(v->roto ? "Se perdi\303\263 el hilo: empieza la vuelta otra vez" : "Ahora no veo bien: espera a que la barra est\303\251 verde", C_AMBAR); }
    else if (id == 3 && v) { if (v->n_marcas && !md_cuenta(v, OBS_VG_REF) && !obs_vg_marca(v, OBS_VG_REF)) obs_srv_graba_camara(g_md == 4, 0, 0, 0, OBS_VG_REF); else mensaje("La referencia se marca una vez, despu\303\251s de la primera esquina", C_AMBAR); }
    else if (id == 8 && v) obs_vg_inicia(v);                        /* empezar esta vuelta otra vez */
    else if (id == 4 && v) {
        int32_t mg[OBS_VG_MARCAS]; int ne = md_cuenta(v, OBS_VG_ESQUINA);
        if (ne < 3 || !md_cuenta(v, OBS_VG_REF)) { mensaje("Faltan marcas: tres esquinas o m\303\241s, y la referencia", C_AMBAR); return; }
        if (g_md == 4 && ne != g_md_ne) { mensaje("Marca las mismas esquinas que en la primera vuelta, en el mismo orden", C_AMBAR); obs_vg_inicia(v); return; }
        if (obs_vg_marca(v, OBS_VG_CIERRE) || obs_vg_rumbos(v, mg, 0, 0)) { mensaje("La vuelta no cuadra: rep\303\255tela m\303\241s despacio y sin saltos", C_AMBAR); obs_vg_inicia(v); return; }
        obs_srv_graba_camara(g_md == 4, 0, 0, 0, OBS_VG_CIERRE);
        if (g_md == 2) { g_md = 3; g_md_ne = ne; } else medir_calcula();
    }
    else if (id == 5 && g_md == 3) { g_md = 4; g_md_seq = 0; }
    else if (id == 15 || id == 16) { g_md_esc += id == 16 ? 2 : -2; if (g_md_esc < 60) g_md_esc = 60; if (g_md_esc > 150) g_md_esc = 150; }
    else if (id == 7 && g_md == 5) { g_md = 1; }
    else if (id == 6 && g_md == 5) {                                 /* al plano: el primer sitio, donde estaba el equipo; hacia la referencia, el frente */
        struct obs_hab h; cero_hab(&h); const struct obs_mira_sol *o = &g_md_sol; h.n = (uint8_t)o->n; h.piso = (int8_t)ca_piso(); h.medida = 1;
        h.err_mm = (uint16_t)((o->es_rect ? o->rect_rms_mm : o->err_medio_mm) > 60000 ? 60000 : (o->es_rect ? o->rect_rms_mm : o->err_medio_mm));
        for (int i = 0; i < o->n; i++) { h.x[i] = g_md_x0 + (int32_t)(((int64_t)(o->es_rect ? o->rx[i] : o->x[i]) * g_md_esc / 100 + 5) / 10 * 10); h.y[i] = g_md_y0 + (int32_t)(((int64_t)(o->es_rect ? o->ry[i] : o->y[i]) * g_md_esc / 100 + 5) / 10 * 10); }
        int k = obs_srv_hab_pon(-1, &h); ca_trae(); g_md = 0;
        if (k >= 0) { g_ca_sel = k; g_edit = 4; g_cal = 0; tf_set(&g_tf, ""); mensaje("En el plano: g\303\255rala o mu\303\251vela si hace falta", C_CON); } else mensaje("No ha salido una habitaci\303\263n que valga: repite la medida", C_AMBAR);
    }
}
static void pinta_medir(int x, int y, int w, int h)
{
    int aw = w - 40 > 780 ? 780 : w - 40, ah = h - 40 > 470 ? 470 : h - 40, bx = x + (w - aw) / 2, by = y + (h - ah) / 2, ty = by + 16; char t[160];
    caja(bx, by, aw, ah, 18, FF(C_CARD)); borde(bx, by, aw, ah, 18, FF(0x002B3C5E)); zona(bx, by, aw, ah, Z_MEDIR, 99);
    tx(bx + 20, ty, 24, g_md == 5 ? "La habitaci\303\263n, medida" : "Medir esta habitaci\303\263n con la c\303\241mara", 15, C_TXT, 1); ty += 34;
    if (g_md == 1) {
        ty += parrafo(bx + 20, ty, aw - 40, "1. Ponte donde veas todas las esquinas. Apunta la raya del centro a una esquina y m\303\241rcala. Gira despacio, siempre hacia el mismo lado, y marca cada esquina al pasar.", 12, C_DIM, 19) + 6;
        ty += parrafo(bx + 20, ty, aw - 40, "2. En esa vuelta marca tambi\303\251n una referencia: algo enfrente hacia lo que vas a caminar (un cuadro, la ventana), que no sea una esquina ni est\303\251 junto a una. Termina en la primera esquina.", 12, C_DIM, 19) + 6;
        ty += parrafo(bx + 20, ty, aw - 40, "3. Camina unos pasos hacia la referencia y repite la vuelta: las mismas esquinas, en el mismo orden. Cada esquina sale de cruzar las dos visuales.", 12, C_DIM, 19) + 6;
        ty += parrafo(bx + 20, ty, aw - 40, "Hace falta que en las paredes haya algo que ver (muebles, cuadros, puertas). Con una pared lisa y vac\303\255a la c\303\241mara no puede seguir el giro, y lo dir\303\241.", 11, C_AMBAR, 17) + 12;
        tx(bx + 20, ty + 4, 20, "\302\277C\303\263mo giras?", 11, C_FAINT, 0); { int a = bx + 120; a += ficha_chip(a, ty, "El port\303\241til sobre la mesa", !g_md_manos, C_CON, Z_MEDIR, 10) + 6; ficha_chip(a, ty, "En las manos, girando t\303\272", g_md_manos, C_CON, Z_MEDIR, 11); } ty += 34;
        tx(bx + 20, ty + 4, 20, "Pasos largos", 11, C_FAINT, 0); { int a = bx + 120; for (int k = 2; k <= 4; k++) { t[0] = 0; s_num(t, k, sizeof t); s_cat(t, k == 2 ? " (1,4 m)" : k == 3 ? " (2,1 m)" : " (2,8 m)", sizeof t); a += ficha_chip(a, ty, t, g_md_pasos == k, C_CON, Z_MEDIR, 10 + k) + 6; } }
        boton(bx + aw - 300, by + ah - 52, 130, 36, -1, "Cancelar", 0, Z_MEDIR, 0); boton(bx + aw - 160, by + ah - 52, 140, 36, I_BIEN, "Empezar", 1, Z_MEDIR, 1);
    } else if (g_md == 2 || g_md == 4) {
        struct obs_vg *v = md_v(); uint32_t pw = 0, ph = 0, sq = 0; const uint32_t *pv = camera_preview(&pw, &ph, &sq); int vw = aw - 300, vh = ah - 120, px = bx + 20, py = ty;
        if (pv && pw && ph && sq != g_md_seq) { g_md_seq = sq; obs_vg_cuadro(v, pv, pw, ph); if (g_s.graba) obs_srv_graba_camara(g_md == 4, v->calidad, v->ahora, OBS_VG_NC, -1); }   /* SOMA_1076_OBS_GRABADORA */
        caja(px, py, vw, vh, 10, FF(0x00070A10));
        if (pv && pw && ph) { int dw = vw - 4, dh = (int)((uint64_t)dw * ph / pw); if (dh > vh - 4) { dh = vh - 4; dw = (int)((uint64_t)dh * pw / ph); } fb_blit_scale(px + (vw - dw) / 2, py + (vh - dh) / 2, dw, dh, pv, (int32_t)pw, (int32_t)ph, (int32_t)pw); }
        else txc(px, vw, py, vh, "Encendiendo la c\303\241mara\342\200\246", 12, C_DIM, 0);
        fb_fill_rect((uint32_t)(px + vw / 2), (uint32_t)(py + 6), 1, (uint32_t)(vh - 12), 0x0034D399); fb_fill_rect((uint32_t)(px + vw / 2 - 12), (uint32_t)(py + vh / 2), 25, 1, 0x0034D399);
        {   int q = v->roto ? 0 : v->calidad, a = (vw - 4) * q / 100; uint32_t col = v->roto || q < 20 ? C_ROJO : q < 50 ? C_AMBAR : C_CON; caja(px, py + vh + 8, vw, 8, 4, FF(0x00131D31)); if (a > 6) caja(px + 2, py + vh + 10, a, 4, 2, FF(col));
            tx(px, py + vh + 20, 18, v->roto ? "Se perdi\303\263 el hilo: hay que empezar esta vuelta otra vez" : q < 20 ? "No veo detalle ah\303\255: vuelve un poco atr\303\241s y gira m\303\241s despacio" : q < 50 ? "Justo: m\303\241s despacio" : "Sigo bien el giro", 11, col, 0); }
        int cxr = bx + aw - 264, cw2 = 244, ne = md_cuenta(v, OBS_VG_ESQUINA), ref = md_cuenta(v, OBS_VG_REF), yy = ty;
        tx(cxr, yy, 20, g_md == 2 ? "Primera vuelta" : "Segunda vuelta, desde el otro sitio", 12, C_TXT, 1); yy += 24;
        t[0] = 0; if (!ne) s_cat(t, g_md == 2 ? "Apunta la raya a una esquina y m\303\241rcala." : "Apunta a la misma primera esquina y m\303\241rcala.", sizeof t);
        else { s_cat(t, "Esquinas marcadas: ", sizeof t); s_num(t, ne, sizeof t); if (g_md == 4) { s_cat(t, " de ", sizeof t); s_num(t, g_md_ne, sizeof t); } s_cat(t, ref ? ". Referencia marcada." : ". Falta la referencia.", sizeof t); s_cat(t, " Sigue girando hacia el mismo lado; al volver a la primera, cierra la vuelta.", sizeof t); }
        yy += parrafo(cxr, yy, cw2, t, 11, C_DIM, 17) + 10;
        boton(cxr, yy, cw2, 38, I_BIEN, "Marcar esquina (espacio)", v->roto ? -1 : 1, Z_MEDIR, 2); yy += 46;
        boton(cxr, yy, cw2, 34, -1, "Marcar la referencia", ne && !ref && !v->roto ? 0 : -1, Z_MEDIR, 3); yy += 42;
        boton(cxr, yy, cw2, 34, -1, "Cerrar la vuelta", ne >= 3 && ref && !v->roto ? 0 : -1, Z_MEDIR, 4); yy += 42;
        boton(cxr, yy, cw2, 34, -1, "Empezar esta vuelta otra vez", v->n_marcas ? 0 : -1, Z_MEDIR, 8);
        boton(cxr, by + ah - 52, cw2, 34, -1, "Cancelar", 0, Z_MEDIR, 0);
    } else if (g_md == 3) {
        t[0] = 0; s_cat(t, "Primera vuelta hecha. Ahora camina ", sizeof t); s_num(t, g_md_pasos, sizeof t); s_cat(t, " pasos largos (unos 70 cm cada uno) hacia la referencia que marcaste, en l\303\255nea recta. All\303\255 dar\303\241s la segunda vuelta: empieza por la misma esquina y marca las mismas, en el mismo orden, y la misma referencia.", sizeof t);
        ty += parrafo(bx + 20, ty, aw - 40, t, 12, C_DIM, 19) + 10;
        parrafo(bx + 20, ty, aw - 40, "El tama\303\261o de la habitaci\303\263n sale de esos pasos: si son m\303\241s largos o m\303\241s cortos, sale m\303\241s peque\303\261a o m\303\241s grande en la misma proporci\303\263n. Al final se puede ajustar con una medida de verdad.", 11, C_FAINT, 17);
        boton(bx + aw - 300, by + ah - 52, 130, 36, -1, "Cancelar", 0, Z_MEDIR, 0); boton(bx + aw - 160, by + ah - 52, 140, 36, I_BIEN, "Ya estoy", 1, Z_MEDIR, 5);
    } else if (g_md == 5) {
        const struct obs_mira_sol *o = &g_md_sol; int vw = aw - 320, vh = ah - 110, px = bx + 20, py = ty, flojas = 0; int32_t X[OBS_MIRA_ESQ], Y[OBS_MIRA_ESQ], x0 = 0, x1 = 0, y0 = 0, y1 = g_md_pasos * 700;
        for (int i = 0; i < o->n; i++) { X[i] = (int32_t)((int64_t)(o->es_rect ? o->rx[i] : o->x[i]) * g_md_esc / 100); Y[i] = (int32_t)((int64_t)(o->es_rect ? o->ry[i] : o->y[i]) * g_md_esc / 100); x0 = X[i] < x0 ? X[i] : x0; x1 = X[i] > x1 ? X[i] : x1; y0 = Y[i] < y0 ? Y[i] : y0; y1 = Y[i] > y1 ? Y[i] : y1; flojas += o->floja[i] || o->err_mm[i] > 600; }
        caja(px, py, vw, vh, 10, FF(0x00090F1C));
        int64_t e1 = (int64_t)(vw - 90) * 1000 / (x1 - x0 + 1), e2 = (int64_t)(vh - 60) * 1000 / (y1 - y0 + 1), e = e1 < e2 ? e1 : e2; int ox = px + vw / 2 - (int)((int64_t)(x0 + x1) / 2 * e / 1000), oy = py + vh / 2 + (int)((int64_t)(y0 + y1) / 2 * e / 1000);
        #define MX(v_) (ox + (int)((int64_t)(v_) * e / 1000))
        #define MY(v_) (oy - (int)((int64_t)(v_) * e / 1000))
        for (int i = 0; i < o->n; i++) { int j = (i + 1) % o->n; L(MX(X[i]), MY(Y[i]), MX(X[j]), MY(Y[j]), 30, FF(C_PMIO)); int64_t dx = X[j] - X[i], dy = Y[j] - Y[i]; ca_lado(t, obs_hab_raiz((uint64_t)(dx * dx + dy * dy)), sizeof t); int a = tw(t, 10, 0) + 10, mx = (MX(X[i]) + MX(X[j])) / 2, my = (MY(Y[i]) + MY(Y[j])) / 2; caja(mx - a / 2, my - 9, a, 18, 9, AL(0xE0, 0x000B1424)); txc(mx - a / 2, a, my - 9, 18, t, 10, 0x00C9D4E6, 0); }
        for (int i = 0; i < o->n; i++) disco(MX(X[i]), MY(Y[i]), 4, FF(o->floja[i] || o->err_mm[i] > 600 ? C_AMBAR : 0x00FFFFFF));
        L(MX(0), MY(0), MX(0), MY(g_md_pasos * 700 * g_md_esc / 100), 14, AL(0x90, C_CON)); disco(MX(0), MY(0), 5, FF(C_CON)); disco(MX(0), MY(g_md_pasos * 700 * g_md_esc / 100), 4, AL(0xC0, C_CON));
        #undef MX
        #undef MY
        int cxr = bx + aw - 284, cw2 = 264, yy = ty;
        t[0] = 0; s_cat(t, o->es_rect ? "Cuadra con un rect\303\241ngulo: las esquinas se apartan de \303\251l " : "No es un rect\303\241ngulo: se deja como sali\303\263. Margen medio de una esquina: ", sizeof t); { uint32_t mm = o->es_rect ? o->rect_rms_mm : o->err_medio_mm; if (mm < 950) { s_num(t, (mm + 5) / 10, sizeof t); s_cat(t, " cm", sizeof t); } else s_dist(t, mm, sizeof t); } s_cat(t, ".", sizeof t);
        yy += parrafo(cxr, yy, cw2, t, 11, C_DIM, 17) + 6;
        if (flojas) { t[0] = 0; s_num(t, flojas, sizeof t); s_cat(t, flojas == 1 ? " esquina (en \303\241mbar) queda mal situada: sus dos visuales casi no se cruzan." : " esquinas (en \303\241mbar) quedan mal situadas: sus dos visuales casi no se cruzan.", sizeof t); yy += parrafo(cxr, yy, cw2, t, 11, C_AMBAR, 17) + 6; }
        t[0] = 0; s_cat(t, "La c\303\241mara ve ", sizeof t); s_num(t, g_md_campo, sizeof t); s_cat(t, "\302\260 de ancho (sale de cerrar las vueltas). El tama\303\261o depende de tus pasos: si sabes lo que mide una pared, aj\303\272stalo.", sizeof t);
        yy += parrafo(cxr, yy, cw2, t, 11, C_FAINT, 17) + 8;
        { int en = encima(Z_MEDIR, 15); caja(cxr, yy, 34, 30, 10, FF(en ? 0x00243352 : 0x001A2741)); L(cxr + 11, yy + 15, cxr + 23, yy + 15, 24, FF(0x00FFFFFF)); zona(cxr, yy, 34, 30, Z_MEDIR, 15); boton(cxr + cw2 - 34, yy, 34, 30, I_MAS, "", 0, Z_MEDIR, 16);
          t[0] = 0; s_cat(t, "Tama\303\261o: ", sizeof t); s_num(t, g_md_esc, sizeof t); s_cat(t, " %", sizeof t); txc(cxr + 34, cw2 - 68, yy, 30, t, 12, C_TXT, 1); }
        boton(cxr, by + ah - 136, cw2, 38, I_BIEN, "Poner en el plano", 1, Z_MEDIR, 6); boton(cxr, by + ah - 92, cw2, 34, -1, "Repetir la medida", 0, Z_MEDIR, 7); boton(cxr, by + ah - 52, cw2, 34, -1, "Cancelar", 0, Z_MEDIR, 0);
    }
}

/* ---------------------------------------------------------------- SOMA_1074_OBS_FOCO: centrar la vista y la escucha en un emisor, una
 * habitacion, un piso o una zona (lo que se esta viendo). Una ficha arriba a la izquierda: lo que se enfocaria al tocarla, o lo
 * enfocado, con cuantas medidas por segundo llegan de ello, y quitarlo. */
static void foco_que(char *t, int max, int tipo, int a, int32_t r)
{
    if (tipo == 1) { const struct obs_fila *f = fila(a); s_cat(t, f ? f->titulo : "un emisor", max); }
    else if (tipo == 2) s_cat(t, a >= 0 && a < g_nh && g_h[a].nombre[0] ? g_h[a].nombre : "una habitaci\303\263n", max);
    else if (tipo == 3) { char n[28]; piso_nombre(n, a, 0, sizeof n); s_cat(t, n, max); }
    else { s_cat(t, g_3d == 2 ? "lo que se ve (" : "hasta ", max); s_dist(t, (uint32_t)r, max); if (g_3d == 2) s_cat(t, " alrededor)", max); }
}
/* lo que se enfocaria ahora: lo elegido, de lo mas concreto a lo mas amplio */
static int foco_candidato(int *a, int32_t *x, int32_t *y, int32_t *r)
{
    *a = 0; *x = g_s.aqui_x; *y = g_s.aqui_y; *r = (int32_t)g_alc;
    if (g_sel >= 0 && fila(g_sel)) { *a = g_sel; return 1; }
    if (g_3d == 2 && g_ca_sel >= 0) { *a = g_ca_sel; return 2; }
    if (g_piso != 9 && g_s.pisos_ver) { *a = g_piso; return 3; }
    if (g_3d == 2) { int m = g_ca_vw < g_ca_vh ? g_ca_vw : g_ca_vh; *x = g_ca_ox; *y = g_ca_oy; *r = (int32_t)((int64_t)m * 500 / ca_ppm()); }
    return 4;
}
static void pinta_foco(int x, int y)
{
    char t[120]; int a, tipo; int32_t fx, fy, fr; t[0] = 0;
    if (g_s.foco) {
        s_cat(t, "Foco: ", sizeof t); foco_que(t, sizeof t, g_s.foco, g_s.foco_a, g_s.foco_r); s_cat(t, " \302\267 ", sizeof t);
        if (g_s.foco != 1) { s_num(t, g_s.foco_n, sizeof t); s_cat(t, g_s.foco_n == 1 ? " emisor \302\267 " : " emisores \302\267 ", sizeof t); }
        s_num(t, g_s.foco_hz10 / 10, sizeof t); s_cat(t, ",", sizeof t); s_num(t, g_s.foco_hz10 % 10, sizeof t); s_cat(t, " medidas/s", sizeof t);
        if (g_s.foco_canales) { s_cat(t, g_s.foco_canales == 1 ? " \302\267 Wi-Fi en 1 canal" : " \302\267 Wi-Fi en ", sizeof t); if (g_s.foco_canales > 1) { s_num(t, g_s.foco_canales, sizeof t); s_cat(t, " canales", sizeof t); } }
        s_cat(t, "  \303\227", sizeof t);
        int w = tw(t, 11, 1) + 24; caja(x, y, w, 26, 13, AL(0x38, C_AMBAR)); borde(x, y, w, 26, 13, AL(0xC0, C_AMBAR)); txc(x, w, y, 26, t, 11, C_TXT, 1); zona(x, y, w, 26, Z_FOCO, 0);
        return;
    }
    tipo = foco_candidato(&a, &fx, &fy, &fr); s_cat(t, "Enfocar: ", sizeof t); foco_que(t, sizeof t, tipo, a, fr);
    ficha_chip(x, y, t, 0, C_AMBAR, Z_FOCO, 1);
}
static void foco_pulsa(int id)
{
    if (!id) { obs_srv_foco(0, 0, 0, 0, 0); mensaje("Foco quitado: todo por igual", C_CON); return; }
    int a; int32_t x, y, r; int tipo = foco_candidato(&a, &x, &y, &r); obs_srv_foco(tipo, a, x, y, r);
    if (tipo == 2 && a < g_nh) {                                    /* una habitacion: se centra el plano en ella, al mayor tamano en que quepa */
        int32_t cx, cy, x0 = g_h[a].x[0], x1 = x0, y0 = g_h[a].y[0], y1 = y0; obs_hab_centro(&g_h[a], &cx, &cy);
        for (int k = 1; k < g_h[a].n; k++) { x0 = g_h[a].x[k] < x0 ? g_h[a].x[k] : x0; x1 = g_h[a].x[k] > x1 ? g_h[a].x[k] : x1; y0 = g_h[a].y[k] < y0 ? g_h[a].y[k] : y0; y1 = g_h[a].y[k] > y1 ? g_h[a].y[k] : y1; }
        g_ca_sigue = 0; g_ca_ox = cx; g_ca_oy = cy; g_ca_z = 0; for (int z = 6; z > 0; z--) if ((int64_t)(x1 - x0) * CA_PPM[z] / 1000 < g_ca_vw - 160 && (int64_t)(y1 - y0) * CA_PPM[z] / 1000 < g_ca_vh - 200) { g_ca_z = z; break; }
        g_ca_sel = -1;
    }
    mensaje(tipo == 1 ? "Enfocado: la Wi-Fi mira casi siempre su canal" : "Enfocado: lo de fuera se sigue oyendo, m\303\241s despacio", C_CON);
}
