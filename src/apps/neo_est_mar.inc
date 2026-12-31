/* SOMA_1443_NEOGEO_MARCADOR: el editor del marcador (incluido en neo_est_vis.inc): la pantalla de la consola con cada cosa en su sitio; se arrastran, y abajo su color, su
 * forma, su dibujo y lo que mide. Es "marcador vidas: 9 1 rojo icono 3" en proyecto.txt; lo que esta como siempre no se escribe */
enum { MR_PUNTOS, MR_VIDAS, MR_ENERGIA, MR_LLAVES, MR_JEFE, MR_UNO, MR_DOS, MR_N };
struct marca { int col, fila, color, forma, icono, largo; };              /* col -1: no sale */
static const struct marca MR_0[MR_N] = { { 1, 1, 0, 0, 0, 7 }, { 9, 1, 1, 0, 0, 1 }, { 1, 2, 1, 0, 3, 8 }, { 19, 1, 2, 0, 12, 1 }, { 8, 26, 1, 1, 3, 24 }, { -1, 1, 0, 0, 0, 3 }, { -1, 2, 0, 0, 0, 3 } };
static const char *const MR_K[] = { "marcador puntos", "marcador vidas", "marcador energia", "marcador llaves", "marcador jefe", "marcador uno", "marcador dos" };
static const char *const MR_N_[] = { "Puntos", "Vidas", "Energ\303\255a", "Llaves", "Jefe", "N\303\272mero 1", "N\303\272mero 2" };
static const char *const MR_COL[] = { "blanco", "rojo", "amarillo", "gris", "verde", "azul", 0 }, *const MR_FOR[] = { "dibujos", "barra", "numero", 0 }, *const MR_FORQ[] = { "Dibujos", "Barra", "N\303\272mero" };
static const uint32_t MR_PX[] = { 0x00F8F8F8u, 0x00F84040u, 0x00F8D030u, 0x008898C0u, 0x0040E060u, 0x0048A0F8u }, MR_SO[] = { 0x00202840u, 0x00301010u, 0x00402000u, 0x00181830u, 0x00103820u, 0x00102848u };
static const struct { int n; const char *q; } MR_ICO[] = { { 0, "ninguno" }, { 3, "coraz\303\263n" }, { 4, "rombo" }, { 5, "tr\303\251bol" }, { 6, "pica" }, { 7, "punto" }, { 12, "llave" }, { 14, "notas" }, { 15, "sol" }, { 16, "flecha" }, { 30, "tri\303\241ngulo" }, { 36, "d\303\263lar" }, { 42, "asterisco" }, { 120, "x" }, { 58, "dos puntos" }, { 254, "cuadro" } };
static struct marca g_mr[MR_N]; static int g_mr_dos, g_mrs, g_mrt, g_mrx, g_mry, g_mrd, g_mrk; static uint32_t g_mr_ver; static struct rc g_mrv;   /* g_mrs, la elegida; g_mrt, se esta arrastrando (2, la del segundo jugador); g_mrk, lo que mide una letra */
static int mr_hay(void) { char g[24]; return !g_desm && g_lpe.k > 0 && g_lni.k > 0 && !(dt("proyecto.txt", "genero", g, sizeof g) && igual(g, "lucha")); }
static void mr_lee(void)
{
    struct fich *f = fi("proyecto.txt"); if (!f || g_mr_ver == f->ver) return;
    g_mr_ver = f->ver; g_mr_dos = 28; memcpy(g_mr, MR_0, sizeof g_mr); char v[120], w[24]; const char *p; int x;
    for (int i = 0; i < MR_N; i++) {
        if (!dt("proyecto.txt", MR_K[i], v, sizeof v) || !v[0]) continue;
        struct marca *m = &g_mr[i]; p = v; if (empieza(v, "no")) { m->col = -1; continue; }
        if (!entero(&p, &m->col) || !entero(&p, &m->fila) || m->col < 0 || m->col > 39 || m->fila < 0 || m->fila > 27) { *m = MR_0[i]; continue; }
        for (p = salta(p); *p; p = salta(p)) { const char *a = p; palabra_(&p, w, sizeof w); if (p == a) break; if ((x = cual(MR_COL, w)) >= 0) m->color = x; else if ((x = cual(MR_FOR, w)) >= 0) m->forma = x; else if (igual(w, "icono") && entero(&p, &x)) m->icono = x & 255; else if (igual(w, "largo") && entero(&p, &x) && x > 0 && x < 40) m->largo = x; }
    }
    if (dt("proyecto.txt", "marcador segundo", v, sizeof v) && (p = v, entero(&p, &x)) && x >= 0 && x <= 38) g_mr_dos = x;
}
static void mr_pon(int i, const struct marca *m)
{
    const struct marca *z = &MR_0[i]; char v[100]; v[0] = 0; if (!memcmp(m, z, sizeof *m) || (m->col < 0 && z->col < 0)) { dt_pon("proyecto.txt", MR_K[i], 0); return; }
    if (m->col < 0) { dt_pon("proyecto.txt", MR_K[i], "no"); return; }
    num(v, sizeof v, m->col); cat(v, " ", sizeof v); num(v, sizeof v, m->fila); cat(v, " ", sizeof v); cat(v, MR_COL[m->color], sizeof v); if (m->forma != z->forma) { cat(v, " ", sizeof v); cat(v, MR_FOR[m->forma], sizeof v); } if (m->icono != z->icono) { cat(v, " icono ", sizeof v); num(v, sizeof v, m->icono); } if (m->largo != z->largo) { cat(v, " largo ", sizeof v); num(v, sizeof v, m->largo); }
    dt_pon("proyecto.txt", MR_K[i], v);
}
static int mr_num(const char *clave, int def) { char v[24]; const char *p = v; int x; return dt("proyecto.txt", clave, v, sizeof v) && entero(&p, &x) ? x : def; }
/* el primer jugador que haya: cuanta vida tiene */
static int mr_vida(void) { static uint32_t ver; static int vi = 3; if (ver == g_ver) return vi; ver = g_ver; vi = 3; for (int i = 0; i < g_lpe.k; i++) { char r[96], v[24]; ruta_de(r, sizeof r, "personajes", g_lpe.n[i]); if (dt(r, "comportamiento", v, sizeof v) && (igual(v, "jugador") || igual(v, "nave"))) { const char *p = v; if (dt(r, "vida", v, sizeof v)) (void)entero(&p, &vi); break; } } return vi < 1 ? 1 : vi; }
/* lo que se ve de una, en letras. Devuelve cuantas; no, de cuantas se ven apagadas */
static int mr_letras(int i, const struct marca *m, uint8_t *o)
{
    static const uint32_t V[] = { 12500, 3, 0, 2, 0, 7, 42 }; int n = 0; if (i == MR_ENERGIA || i == MR_JEFE) {
        int t = i == MR_JEFE ? 100 : mr_vida(), v = i == MR_JEFE ? 70 : t > 1 ? t - 1 : 1; if (m->forma == 1 || (i == MR_JEFE && !m->forma)) { v = v * m->largo / t; t = m->largo; } else if (m->forma == 2 || t > m->largo) { o[0] = (uint8_t)('0' + v / 100 % 10); o[1] = (uint8_t)('0' + v / 10 % 10); o[2] = (uint8_t)('0' + v % 10); return 3; }
        for (; n < t; n++) o[n] = m->forma == 1 ? n < v ? 0xDB : 0xB1 : n < v ? (uint8_t)m->icono : 0xF9;
        return n; }
    if (m->icono) o[n++] = (uint8_t)m->icono;
    uint32_t v = i == MR_VIDAS ? (uint32_t)mr_num("vidas", 3) : V[i]; for (int k = m->largo - 1; k >= 0; k--) { o[n + k] = (uint8_t)('0' + v % 10); v /= 10; } return n + m->largo;
}
static void mr_pinta(int x, int y, int k, int col, int fila, const uint8_t *b, int n, int color)
{
    struct img *m = im("motor/letras.png"); if (!m || m->w < 128 || m->h < 128) return; static uint32_t g[64];
    for (int i = 0; i < n; i++) { for (int j = 0; j < 64; j++) { uint32_t p = m->px[((b[i] >> 4) * 8 + j / 8) * m->w + (b[i] & 15) * 8 + j % 8]; g[j] = nada(p) ? 0 : 0xFF000000u | ((p >> 8 & 255) > 110 ? MR_PX[color] : MR_SO[color]); } pinta_px(g, 8, 8, 0, 0, 8, 8, x + (col + i) * k, y + fila * k, k, k, 0); }
}
static int mr_pisa(int a, int b) { uint8_t o[48]; const struct marca *p = &g_mr[a], *q = &g_mr[b]; if (p->col < 0 || q->col < 0 || p->fila != q->fila) return 0; int na = mr_letras(a, p, o), nb = mr_letras(b, q, o); return p->col < q->col + nb && q->col < p->col + na; }
static void pinta_marca(int x, int y, int w, int h)
{
    mr_lee(); int xx = x, yy = y; for (int i = 0; i < MR_N; i++) { int hay = g_mr[i].col >= 0, on = i == g_mrs, q = tw(MR_N_[i], 13, 0) + 22; if (xx + q > x + w) { xx = x; yy += 32; } rr(xx, yy, q, 28, 14, on ? K_ACC : bajo(A_MR, i) ? K_CAJA2 : hay ? K_CAJA : K_WIN); if (!hay && !on) borde(xx, yy, q, 28, 14, K_LINE); txcen(xx, yy, q, 28, MR_N_[i], 13, on ? 0x00141414u : hay ? K_TXT : K_DIM, on ? WF_BOLD : 0); zona(xx, yy, q, 28, A_MR, i); if (bajo(A_MR, i) && !hay) g_ayuda = "Ahora no sale"; xx += q + 6; }
    yy += 38; int kk = w / 40, q = (y + h - yy - 112) / 28; if (q < kk) kk = q;
    if (kk < 6) return;
    int vw = kk * 40, vh = kk * 28, vx = x + (w - vw) / 2; g_mrk = kk; g_mrv.x = vx; g_mrv.y = yy; g_mrv.w = vw; g_mrv.h = vh; corta(vx, yy, vw, vh); rect(vx, yy, vw, vh, 0x00303848u);
    { char r[96], v[96]; ruta_de(r, sizeof r, "niveles", g_lni.n[0]); struct img *f = dt(r, "fondo", v, sizeof v) && v[0] ? im(v) : 0; if (f) pinta_im(f, 0, 0, 320, 224, vx, yy, vw, vh, 0); }
    uint8_t o[48]; int dos = mr_num("jugadores", 1) == 2;
    for (int j = 0; j <= dos; j++) for (int i = 0; i < MR_N; i++) { const struct marca *m = &g_mr[i]; if (m->col < 0 || (j && i > MR_ENERGIA)) continue; int c = m->col + (j ? g_mr_dos : 0), n = mr_letras(i, m, o); mr_pinta(vx, yy, kk, c, m->fila, o, n, m->color); if (i == g_mrs) borde(vx + c * kk - 3, yy + m->fila * kk - 3, n * kk + 6, kk + 6, 3, j ? K_AZUL : K_ACC); }
    if (g_mrt) { rect(vx + kk, yy + kk, vw - 2 * kk, 1, K_ACC); rect(vx + kk, yy + vh - kk - 1, vw - 2 * kk, 1, K_ACC); rect(vx + kk, yy + kk, 1, vh - 2 * kk, K_ACC); rect(vx + vw - kk - 1, yy + kk, 1, vh - 2 * kk, K_ACC); }   /* al moverla, lo que se ve seguro en una tele de tubo */
    corta_no(); yy += vh + 10; struct marca *m = &g_mr[g_mrs]; int si = m->col >= 0; xx = x; xx += boton(xx, yy, 0, 30, si ? I_OJO : I_NADA, si ? "Sale" : "No sale", si, A_MRO, 0, si ? "Quitarlo del marcador" : "Que salga en el marcador") + 12;
    if (si) {
        for (int i = 0; i < 6; i++) { int on = m->color == i; rr(xx, yy + 3, 24, 24, 12, on ? K_TXT : K_LINE); rr(xx + 2, yy + 5, 20, 20, 10, MR_PX[i]); zona(xx - 2, yy, 28, 30, A_MRO, 10 + i); if (bajo(A_MRO, 10 + i)) g_ayuda = MR_COL[i]; xx += 30; } xx += 8;
        if (g_mrs == MR_ENERGIA || g_mrs == MR_JEFE) { for (int i = 0; i < 3; i++) xx += boton(xx, yy, 0, 30, 0, MR_FORQ[i], m->forma == i, A_MRO, 20 + i, i == 0 ? "Un coraz\303\263n, u otro dibujo, por cada punto" : i == 1 ? "Una barra que se vac\303\255a" : "En cifras") + 4; xx += 8; }
        char t[40]; t[0] = 0; const char *in = "otra letra"; for (uint32_t i = 0; i < sizeof MR_ICO / sizeof MR_ICO[0]; i++) if (MR_ICO[i].n == m->icono) in = MR_ICO[i].q;
        if (!((g_mrs == MR_ENERGIA || g_mrs == MR_JEFE) && m->forma)) { cat(t, "Dibujo: ", sizeof t); cat(t, in, sizeof t); xx += boton(xx, yy, 0, 30, I_ABAJO, t, 0, A_MRO, 30, "Sale de motor/letras.png: se puede cambiar all\303\255") + 8; }
        if (!((g_mrs == MR_ENERGIA || g_mrs == MR_JEFE) && m->forma == 2)) { if (xx + 170 > x + w) { xx = x; yy += 36; } xx += boton(xx, yy, 28, 30, 0, "-", 0, A_MRO, 31, "M\303\241s corto") + 4; t[0] = 0; cat(t, g_mrs == MR_ENERGIA && !m->forma ? "Hasta " : g_mrs == MR_ENERGIA || g_mrs == MR_JEFE ? "Mide " : "Cifras: ", sizeof t); num(t, sizeof t, m->largo); int a = tw(t, 13, 0) + 8; tx(xx + 4, yy, 30, t, 13, K_TXT, 0); xx += a + 4; xx += boton(xx, yy, 28, 30, 0, "+", 0, A_MRO, 32, "M\303\241s largo") + 8; }
    }
    { int igu = g_mr_dos == 28; for (int i = 0; i < MR_N; i++) igu &= !memcmp(&g_mr[i], &MR_0[i], sizeof g_mr[i]); if (!igu) { int a = tw("Como al principio", 13, 0) + 24; if (xx + a > x + w) { yy += 36; } (void)boton(x + w - a, yy, a, 30, 0, "Como al principio", 0, A_MRO, 33, "Todo el marcador, como viene de serie"); } }
    yy += 38; if (yy + 18 > y + h) return;
    char t[260]; t[0] = 0; uint32_t col = K_DIM; for (int i = 0; i < MR_N && !t[0]; i++) for (int j = i + 1; j < MR_N && !t[0]; j++) if (mr_pisa(i, j)) { cat(t, "Se pisan: ", sizeof t); cat(t, MR_N_[i], sizeof t); cat(t, " y ", sizeof t); cat(t, MR_N_[j], sizeof t); cat(t, ".", sizeof t); col = K_AVI; }
    if (!t[0]) cat(t, g_mrs >= MR_UNO ? g_mrs == MR_UNO ? "Un n\303\272mero tuyo: en el c\303\263digo, marcas[0] = 5. Para un cron\303\263metro, unas monedas..." : "Otro n\303\272mero tuyo: en el c\303\263digo, marcas[1] = 5." : g_mrs == MR_LLAVES ? "Solo sale cuando se lleva alguna." : g_mrs == MR_JEFE ? "Solo sale cuando hay un jefe a la vista." : dos ? "Arr\303\241stralos por la pantalla. Lo del segundo jugador, en azul, se mueve a la vez que lo del primero." : "Arr\303\241stralos por la pantalla, o con las flechas.", sizeof t);
    (void)parrafo(x, yy, w, 18, t, 12, col, 2);
}
/* que quepa: col y fila de una, sin salirse */
static void mr_cabe(int i, struct marca *m) { uint8_t o[48]; int n = mr_letras(i, m, o), max = 40 - n; if (m->col > max) m->col = max; if (m->col < 0) m->col = 0; if (m->fila < 0) m->fila = 0; if (m->fila > 27) m->fila = 27; }
static int mr_accion(int a, int v)
{
    if (a == A_MR) { g_mrs = v; return 1; }
    if (a != A_MRO) return 0;
    mr_lee(); struct marca m = g_mr[g_mrs]; int mx = g_mrs == MR_JEFE ? 38 : g_mrs == MR_ENERGIA ? 20 : 8;
    if (v == 0) { if (m.col >= 0) m.col = -1; else { m = MR_0[g_mrs]; if (m.col < 0) m.col = 30; } }
    else if (v >= 10 && v < 16) m.color = v - 10; else if (v >= 20 && v < 23) { m.forma = v - 20; if (!m.forma && m.largo > 20) m.largo = 20; }
    else if (v == 30) { int z = z_de(a, v); if (z < 0) return 1; pop_abre(g_z[z].x, g_z[z].y + 32, 170, A_MRO, 0, 0); for (uint32_t i = 0; i < sizeof MR_ICO / sizeof MR_ICO[0]; i++) if (i || (g_mrs != MR_ENERGIA && g_mrs != MR_JEFE)) pop_mas(MR_ICO[i].q); return 1; }
    else if (v == 31 || v == 32) { m.largo += v == 31 ? -1 : 1; if (m.largo < 1 || m.largo > mx) return 1; }
    else if (v == 33) { struct fich *f = fi("proyecto.txt"); if (!f) return 1; uint8_t *d = (uint8_t *)kmalloc(f->n + 1); if (!d) return 1; uint32_t k = 0; for (const char *p = (const char *)f->d; *p; ) { const char *e = p; while (*e && *e != '\n') e++; if (*e) e++; if (!empieza(salta(p), "marcador ")) { memcpy(d + k, p, (uint32_t)(e - p)); k += (uint32_t)(e - p); } p = e; } d[k] = 0; fi_pon("proyecto.txt", d, k, 0); return 1; }
    if (m.col >= 0) mr_cabe(g_mrs, &m);
    mr_pon(g_mrs, &m); return 1;
}
static int mr_pop(int a, const char *t) { if (a != A_MRO) return 0; mr_lee(); for (uint32_t i = 0; i < sizeof MR_ICO / sizeof MR_ICO[0]; i++) if (igual(MR_ICO[i].q, t)) { struct marca m = g_mr[g_mrs]; m.icono = MR_ICO[i].n; mr_cabe(g_mrs, &m); mr_pon(g_mrs, &m); } return 1; }
static int mr_clic(int mx, int my)
{
    if (!g_mrk || !en(&g_mrv, mx, my)) return 0;
    mr_lee(); int c = (mx - g_mrv.x) / g_mrk, f = (my - g_mrv.y) / g_mrk, dos = mr_num("jugadores", 1) == 2; uint8_t o[48];
    for (int t = 0; t < 2; t++) for (int j = 0; j <= dos; j++) for (int q = 0; q < MR_N; q++) { int i = (g_mrs + q) % MR_N; const struct marca *m = &g_mr[i]; if (m->col < 0 || (j && i > MR_ENERGIA)) continue; int a = m->col + (j ? g_mr_dos : 0), n = mr_letras(i, m, o); if (c < a - t || c >= a + n + t || f < m->fila - t || f > m->fila + t) continue; g_mrs = i; g_mrt = 1 + j; g_mrx = c - m->col; g_mry = f - m->fila; g_mrd = c - g_mr_dos; g_arrastra = -3; g_ver++; return 1; }   /* a la segunda vuelta, con una letra de margen */
    return 1;
}
static void mr_raton(int mx, int my, int held)
{
    if (!g_mrt) return;
    if (!held) { g_mrt = 0; if (g_arrastra == -3) g_arrastra = -1; g_ver++; return; }
    mr_lee(); int c = (mx - g_mrv.x) / g_mrk, f = (my - g_mrv.y) / g_mrk; if (mx < g_mrv.x) c = 0;
    if (my < g_mrv.y) f = 0;
    g_junta = 1; if (g_mrt == 2) { int d = c - g_mrd; uint8_t o[48]; int n = mr_letras(g_mrs, &g_mr[g_mrs], o), mxd = 40 - n - g_mr[g_mrs].col; if (d > mxd) d = mxd; if (d < 0) d = 0; if (d > 38) d = 38; if (d != g_mr_dos) { char v[8]; v[0] = 0; num(v, sizeof v, d); dt_pon("proyecto.txt", "marcador segundo", d == 28 ? 0 : v); } }
    else { struct marca m = g_mr[g_mrs]; m.col = c - g_mrx; m.fila = f - g_mry; mr_cabe(g_mrs, &m); if (memcmp(&m, &g_mr[g_mrs], sizeof m)) mr_pon(g_mrs, &m); } g_junta = 0;
}
static int mr_tecla(int c)
{
    int dx = c == 2 ? -1 : c == 6 ? 1 : 0, dy = c == 14 ? 1 : c == 16 ? -1 : 0; mr_lee(); struct marca m = g_mr[g_mrs]; if (m.col < 0 || (!dx && !dy)) return 0;
    m.col += dx; m.fila += dy; mr_cabe(g_mrs, &m); g_junta = 1; mr_pon(g_mrs, &m); g_junta = 0; return 1;
}
