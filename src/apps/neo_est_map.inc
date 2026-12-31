/* SOMA_1412_NEOGEO_NIVELES: el editor de niveles (incluido en neo_est.c, tras neo_est_vis.inc): pintar casillas, decir que son, colocar cosas y ver
 * donde se junta demasiado para la consola. Se trabaja sobre g_n; al soltar, se escribe el archivo entero (con su deshacer) */
enum { HM_PINCEL, HM_GOMA, HM_CUBO, HM_RECT, HM_COSAS, HM_MANO, HM_DESDE, HM_ZONA, HM_N };   /* SOMA_1427_NEOGEO_ZONAS: HM_ZONA */
static int g_hm, g_sx, g_sy, g_sw = 1, g_sh = 1, g_cosa, g_osel = -1, g_mfon = 1, g_mrej, g_mtip, g_pdesp, g_zauto = 1;
static struct rc g_rpal, g_rmini; static int g_pt = 28;                    /* la paleta de casillas y a que tamano se pinta */
static int g_traz, g_tx0, g_ty0, g_tx1, g_ty1, g_trazo_n;                  /* lo que se hace con el boton pulsado: 1 pinta, 2 rectangulo, 3 mueve una cosa, 4 arrastra el mapa, 5 elige sello, 6 el mapa pequeno */
static int g_mdx, g_mdy, g_cur, g_curx, g_cury;                            /* g_cur: con el mando o el teclado, casilla a casilla */
static uint8_t g_car[1024]; static uint32_t g_car_ver; static char g_car_n[32];   /* los sprites por linea que habria con la camara en cada columna */
static const char *const TIPOS[] = { "Aire", "S\303\263lido", "Tabl\303\263n", "Pincho" };   /* y las rampas, de 4 a 9: SOMA_1438_NEOGEO_CAPAS */
static const char *const TIPOS_C[] = { "aire", "solido", "tablon", "pincho", "sube", "baja", "sube1", "sube2", "baja1", "baja2" };
static const uint32_t TIPOS_K[] = { 0x00364257u, 0x003B82F6u, 0x0034D399u, 0x00F43F5Eu, 0x00FB923Cu, 0x00FB923Cu, 0x00FB923Cu, 0x00FB923Cu, 0x00FB923Cu, 0x00FB923Cu };
static int cuesta(int t, int x) { return t == 4 ? 15 - x : t == 5 ? x : t == 6 ? 15 - x / 2 : t == 7 ? 7 - x / 2 : t == 8 ? x / 2 : 8 + x / 2; }    /* a que altura se pisa, de 16: como _cuesta() de motor/juego.ns */
static uint16_t *capa(void) { if (!g_capa) return g_n.m; if (!g_n.d && g_n.m) { uint32_t n = (uint32_t)(g_n.w * g_n.h) * 2; g_n.d = (uint16_t *)kmalloc(n); if (g_n.d) memset(g_n.d, 0, n); } return g_n.d ? g_n.d : g_n.m; }
static int hay_delante(int *f0, int *f1) { *f0 = 999; *f1 = -1; if (g_n.d) for (int i = 0; i < g_n.w * g_n.h; i++) if (g_n.d[i]) { if (*f1 < 0) *f0 = i / g_n.w; *f1 = i / g_n.w; } return *f1 >= 0; }

/* ---------------------------------------------------------------- escribir */
static void t_mas(char *o, uint32_t *k, uint32_t cap, const char *s, uint32_t n) { for (uint32_t i = 0; i < n && *k + 1 < cap; i++) o[(*k)++] = s[i]; }
static void t_num(char *o, uint32_t *k, uint32_t cap, int v) { char b[16]; b[0] = 0; num(b, sizeof b, v); t_mas(o, k, cap, b, sl(b)); }
static void t_mapa(char *o, uint32_t *k, uint32_t cap, const char *clave, const uint16_t *m, int an)
{
    t_mas(o, k, cap, clave, sl(clave)); t_num(o, k, cap, g_n.w); t_mas(o, k, cap, "x", 1); t_num(o, k, cap, g_n.h); t_mas(o, k, cap, "\n", 1);
    for (int y = 0; y < g_n.h; y++) { for (int x = 0; x < g_n.w; x++) { int v = m[y * g_n.w + x], c = v > 999 ? 4 : v > 99 ? 3 : v > 9 ? 2 : 1; for (int i = c; i < an + 1; i++) t_mas(o, k, cap, " ", 1); if (v) t_num(o, k, cap, v); else t_mas(o, k, cap, ".", 1); } t_mas(o, k, cap, "\n", 1); }
}
static void niv_escribe(uint32_t etq)
{
    char r[96]; ruta_de(r, sizeof r, "niveles", g_n.n); struct fich *f = fi(r); if (!f || !g_n.m) return;
    int an = 1; for (int i = 0; i < g_n.w * g_n.h; i++) { int v = g_n.m[i], c; if (g_n.d && g_n.d[i] > v) v = g_n.d[i]; c = v > 999 ? 4 : v > 99 ? 3 : v > 9 ? 2 : 1; if (c > an) an = c; } int f0, f1, del = hay_delante(&f0, &f1);
    uint32_t cap = f->n + (uint32_t)(g_n.w * g_n.h) * (uint32_t)(an + 1) * (del ? 2u : 1u) + (uint32_t)g_n.h * 2u + (uint32_t)g_n.no * 60u + (uint32_t)g_n.nz * 260u + 400u, k = 0; char *o = (char *)kmalloc(cap); if (!o) return;
    int puesto = 0;
    for (const char *p = (const char *)f->d; *p; ) {
        const char *s = salta(p), *e = p; while (*e && *e != '\n') e++;
        if (*e) e++;
        int sd = empieza(s, "delante") && *salta(s + 7) == ':';
        if (sd || (empieza(s, "mapa") && *salta(s + 4) == ':')) {
            const char *z = salta(salta(s + (sd ? 7 : 4)) + 1); int w = 0, h = 0; if (entero(&z, &w) && *z == 'x') { z++; (void)entero(&z, &h); }
            for (int y = 0; y < h && *e; y++) { while (*e && *e != '\n') e++; if (*e) e++; }
            if (!puesto && !sd) {
                puesto = 1; t_mapa(o, &k, cap, "mapa: ", g_n.m, an); if (del) t_mapa(o, &k, cap, "delante: ", g_n.d, an);
            }
        } else if (empieza(s, "zona ")) { struct zonan q; if (!zona_lee(s + 5, &q)) t_mas(o, &k, cap, p, (uint32_t)(e - p)); }   /* SOMA_1427_NEOGEO_ZONAS: las que se entienden se escriben abajo; las demas se dejan */
        else if (!empieza(s, "objeto ")) t_mas(o, &k, cap, p, (uint32_t)(e - p));
        p = e;
    }
    if (k && o[k - 1] != '\n') t_mas(o, &k, cap, "\n", 1);
    for (int i = 0; i < g_n.no; i++) { struct objn *q = &g_n.o[i]; t_mas(o, &k, cap, "objeto ", 7); t_mas(o, &k, cap, q->q, sl(q->q)); t_mas(o, &k, cap, " ", 1); t_num(o, &k, cap, q->x); t_mas(o, &k, cap, " ", 1); t_num(o, &k, cap, q->y); if (q->d) { t_mas(o, &k, cap, " ", 1); t_num(o, &k, cap, q->d); } t_mas(o, &k, cap, "\n", 1); }
    for (int i = 0; i < g_n.nz; i++) { struct zonan *q = &g_n.z[i]; t_mas(o, &k, cap, "zona ", 5); t_num(o, &k, cap, q->x); t_mas(o, &k, cap, " ", 1); t_num(o, &k, cap, q->y); t_mas(o, &k, cap, " ", 1); t_num(o, &k, cap, q->w); t_mas(o, &k, cap, " ", 1); t_num(o, &k, cap, q->h); if (q->siempre) t_mas(o, &k, cap, " siempre", 8); t_mas(o, &k, cap, ": ", 2); t_mas(o, &k, cap, q->a, sl(q->a)); t_mas(o, &k, cap, "\n", 1); }
    o[k] = 0; fi_pon(r, (uint8_t *)o, k, etq); f = fi(r); if (f) g_n.ver = f->ver;
}
static void tipos_escribe(void)                                           /* "1-5=solido 6=tablon" */
{
    char t[1200]; t[0] = 0; for (int i = 1; i < 4096; ) { int q = g_n.tipo[i], j = i; while (j + 1 < 4096 && g_n.tipo[j + 1] == q) j++; if (q && sl(t) < sizeof t - 40) { if (t[0]) cat(t, " ", sizeof t); num(t, sizeof t, i); if (j > i) { cat(t, "-", sizeof t); num(t, sizeof t, j); } cat(t, "=", sizeof t); cat(t, TIPOS_C[q], sizeof t); } i = j + 1; }
    char r[96]; ruta_de(r, sizeof r, "niveles", g_n.n); dt_pon(r, "tipos", t[0] ? t : 0); struct fich *f = fi(r); if (f) g_n.ver = f->ver;
}
static void niv_tam(int w, int h)
{
    if (w < 20) w = 20;
    if (h < 14) h = 14;
    if (w > 1024) w = 1024;
    if (h > 256) h = 256;
    if (w * h > 65536) h = 65536 / w;
    if (!g_n.m || (w == g_n.w && h == g_n.h)) return;
    uint16_t *m = (uint16_t *)kmalloc((uint32_t)(w * h) * 2); if (!m) return;
    /* lo nuevo por la derecha repite la ultima columna; por arriba, vacio: el suelo se queda abajo */
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) { int q = y - (h - g_n.h), u = x < g_n.w ? x : g_n.w - 1; m[y * w + x] = q >= 0 && q < g_n.h ? g_n.m[q * g_n.w + u] : 0; }
    int dy = (h - g_n.h) * 16; for (int i = 0; i < g_n.no; i++) { g_n.o[i].y += dy; if (g_n.o[i].x > w * 16 - 16) g_n.o[i].x = w * 16 - 16; if (g_n.o[i].y < 0) g_n.o[i].y = 0; }
    if (g_n.d) { uint16_t *q2 = (uint16_t *)kmalloc((uint32_t)(w * h) * 2); if (q2) for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) { int q = y - (h - g_n.h); q2[y * w + x] = q >= 0 && q < g_n.h && x < g_n.w ? g_n.d[q * g_n.w + x] : 0; } kfree(g_n.d); g_n.d = q2; }
    kfree(g_n.m); g_n.m = m; g_n.w = w; g_n.h = h; niv_escribe(0);
}

/* ---------------------------------------------------------------- pintar casillas */
static int g_hojaw(void) { struct img *m = im(g_n.cas); return m ? m->w / 16 : 0; }
static int g_hojan(void) { struct img *m = im(g_n.cas); return m ? m->w / 16 * (m->h / 16) : 0; }
static void pon_cas(int x, int y, int v) { uint16_t *m = capa(); if (x >= 0 && y >= 0 && x < g_n.w && y < g_n.h && m[y * g_n.w + x] != v) { m[y * g_n.w + x] = (uint16_t)v; g_trazo_n++; } }
static int sello(int i, int j) { int nx = g_hojaw(); return nx ? (g_sy + j) * nx + g_sx + i + 1 : 0; }
static void estampa(int x, int y) { if (g_hm == HM_GOMA) { pon_cas(x, y, 0); return; } for (int j = 0; j < g_sh; j++) for (int i = 0; i < g_sw; i++) pon_cas(x + i, y + j, sello(i, j)); }
static void rellena(int x, int y)
{
    if (x < 0 || y < 0 || x >= g_n.w || y >= g_n.h) return;
    uint16_t *m = capa(); int de = m[y * g_n.w + x], a = sello(0, 0); uint32_t tot = (uint32_t)(g_n.w * g_n.h); int32_t *p = (int32_t *)kmalloc(tot * 4u); uint8_t *ya = (uint8_t *)kmalloc(tot); if (!p || !ya) { if (p) kfree(p); if (ya) kfree(ya); return; }
    memset(ya, 0, tot); uint32_t n = 0; p[n++] = y * g_n.w + x; ya[y * g_n.w + x] = 1; (void)a;
    while (n) { int c = p[--n], cx = c % g_n.w, cy = c / g_n.w; pon_cas(cx, cy, sello(((cx - x) % g_sw + g_sw) % g_sw, ((cy - y) % g_sh + g_sh) % g_sh)); static const int8_t D[4][2] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } };
        for (int i = 0; i < 4; i++) { int qx = cx + D[i][0], qy = cy + D[i][1]; if (qx < 0 || qy < 0 || qx >= g_n.w || qy >= g_n.h) continue; int q = qy * g_n.w + qx; if (!ya[q] && m[q] == de) { ya[q] = 1; p[n++] = q; } } }
    kfree(p); kfree(ya);
}
static int cosa_en(int px, int py) { for (int i = g_n.no - 1; i >= 0; i--) { struct persj *p = pers_lee(g_n.o[i].q); int w = p ? p->fw : 16, h = p ? p->fh : 16; if (px >= g_n.o[i].x && py >= g_n.o[i].y && px < g_n.o[i].x + w && py < g_n.o[i].y + h) return i; } return -1; }
static void cosa_quita(int i) { if (i < 0 || i >= g_n.no) return; for (; i + 1 < g_n.no; i++) g_n.o[i] = g_n.o[i + 1]; g_n.no--; g_osel = -1; niv_escribe(0); }
static int cosa_pon(int px, int py)                                       /* con los pies en el suelo de esa casilla */
{
    if (g_cosa < 0 || g_cosa >= g_lpe.k) return -1;
    if (g_n.no >= MAX_OBJ) { avisa_("En un nivel caben 250 cosas.", "", 1); return -1; }
    struct persj *p = pers_lee(g_lpe.n[g_cosa]); int fw = p ? p->fw : 16, fh = p ? p->fh : 16; struct objn *o = &g_n.o[g_n.no]; cpy(o->q, g_lpe.n[g_cosa], sizeof o->q); o->d = 0; o->x = (px / 16) * 16 - (fw - 16) / 2; o->y = (py / 16 + 1) * 16 - fh; if (o->x < 0) o->x = 0; return g_n.no++;
}

/* ---------------------------------------------------------------- el limite de 96 tiras en una linea */
static void carga_mide(void)
{
    if (g_car_ver == g_n.ver && igual(g_car_n, g_n.n)) return;
    g_car_ver = g_n.ver; cpy(g_car_n, g_n.n, sizeof g_car_n); int base = g_n.fon[0] ? 42 : 21, f = (g_n.h * 16 + 15) / 16; static uint8_t s[256];
    int sf = 256, st = 0; { char r[96], b[96]; ruta_de(r, sizeof r, "niveles", g_n.n); if (dt(r, "suelo", b, sizeof b) && b[0] && !igual(b, "no")) { struct img *q = im(b); if (q && q->w >= 16) { int l = 160; if (dt(r, "suelo_linea", b, sizeof b)) { const char *p = b; (void)entero(&p, &l); } sf = l / 16; st = 20 + q->w / 16; } } }   /* SOMA_1432_NEOGEO_SUELO: lo que gasta el suelo, de su linea para abajo */
    int d0, d1; (void)hay_delante(&d0, &d1);                             /* SOMA_1438_NEOGEO_CAPAS: la capa de delante, en las filas en las que hay algo */
    for (int c = 0; c < g_n.w; c++) {
        memset(s, 0, sizeof s); for (int i = 0; i < g_n.no; i++) { struct persj *p = pers_lee(g_n.o[i].q); if (!p) continue; int x = g_n.o[i].x - c * 16; if (x > 320 || x + p->fw < 0) continue; for (int y = g_n.o[i].y / 16; y <= (g_n.o[i].y + p->fh - 1) / 16; y++) if (y >= 0 && y < f && y < 256 && s[y] < 200) s[y] = (uint8_t)(s[y] + p->fw / 16); }
        int m = 0; for (int y = 0; y < f && y < 256; y++) { int k = s[y] + (y >= sf ? st : 0) + (y >= d0 && y <= d1 ? 21 : 0); if (k > m) m = k; }
        m += base; g_car[c] = (uint8_t)(m > 255 ? 255 : m);
    }
}

/* ---------------------------------------------------------------- SOMA_1427_NEOGEO_ZONAS: sitios en los que pasa algo */
static int g_zsel = -1, g_zdest, g_zque, g_zfase, g_zbx, g_zby; static char g_zpend[64];   /* g_zdest: el proximo clic en el mapa dice donde (para "aparece" y "lleva"); g_zpend: lo que falta por acabar */
static int zona_en(int px, int py) { for (int i = g_n.nz - 1; i >= 0; i--) if (px >= g_n.z[i].x && py >= g_n.z[i].y && px < g_n.z[i].x + g_n.z[i].w && py < g_n.z[i].y + g_n.z[i].h) return i; return -1; }
static void zona_quita(int i) { if (i < 0 || i >= g_n.nz) return; for (; i + 1 < g_n.nz; i++) g_n.z[i] = g_n.z[i + 1]; g_n.nz--; g_zsel = -1; g_zdest = 0; niv_escribe(0); }
/* la accion k de las que lleva escritas (separadas por punto y coma). 0 si no hay tantas */
static int zona_acc(const char *a, int k, char *o, uint32_t cap) { const char *p = a; for (;;) { p = salta(p); const char *e = p; while (*e && *e != ';') e++; if (e > p) { if (!k--) { uint32_t n = (uint32_t)(e - p); while (n && p[n - 1] == ' ') n--; if (n + 1 > cap) n = cap - 1; memcpy(o, p, n); o[n] = 0; return 1; } } if (!*e) return 0; p = e + 1; } }
static void zona_acc_quita(struct zonan *q, int k) { char n[200], t[100]; n[0] = 0; for (int i = 0; zona_acc(q->a, i, t, sizeof t); i++) if (i != k) { if (n[0]) cat(n, "; ", sizeof n); cat(n, t, sizeof n); } cpy(q->a, n, sizeof q->a); }
static void zona_acc_pon(struct zonan *q, const char *t) { if (sl(q->a) + sl(t) + 3 >= sizeof q->a) { avisa_("En una zona no caben m\303\241s cosas.", "", 1); return; } if (q->a[0]) cat(q->a, "; ", sizeof q->a); cat(q->a, t, sizeof q->a); }
static void zona_dice(const char *t, char *o, uint32_t cap)             /* "escena aviso" -> "Escena: aviso" */
{
    static const char *const D[][2] = { { "escena ", "Escena: " }, { "musica ", "M\303\272sica: " }, { "sonido ", "Suena: " }, { "aparece ", "Aparece: " }, { "nivel ", "Al nivel: " }, { "dano ", "Da\303\261o: " }, { "avisa ", "Avisa: " } };
    o[0] = 0; if (igual(t, "camara quieta")) { cat(o, "C\303\241mara quieta", cap); return; } if (igual(t, "camara libre")) { cat(o, "C\303\241mara libre", cap); return; } if (igual(t, "guarda")) { cat(o, "Punto de control", cap); return; } if (igual(t, "mata")) { cat(o, "Lo mata", cap); return; }
    if (empieza(t, "lleva ")) { cat(o, "Lo lleva a ", cap); cat(o, t + 6, cap); return; }
    for (unsigned i = 0; i < sizeof D / sizeof D[0]; i++) if (empieza(t, D[i][0])) { cat(o, D[i][1], cap); const char *p = t + sl(D[i][0]); uint32_t k = sl(o); while (*p && *p != ' ' && k + 1 < cap) o[k++] = *p++; o[k] = 0; return; }
    cat(o, t, cap);
}
static void zonas_pinta(int x, int cy)                                    /* encima del mapa, que ya esta recortado */
{
    for (int i = 0; i < g_n.nz; i++) {
        struct zonan *q = &g_n.z[i]; int a = x + (q->x - g_cx) * g_zoom / 4, b = cy + (q->y - g_cy) * g_zoom / 4, w = q->w * g_zoom / 4, h = q->h * g_zoom / 4, on = i == g_zsel && g_hm == HM_ZONA; uint32_t c = on ? K_ACC : 0x00A78BFAu;
        fb_fill_rect_alpha(a, b, w, h, (g_hm == HM_ZONA ? 0x38000000u : 0x18000000u) | c); borde(a, b, w, h, 0, c); if (on) { borde(a + 1, b + 1, w - 2, h - 2, 0, c); rect(a + w - 5, b + h - 5, 10, 10, c); }
        if (g_hm != HM_ZONA && !on) continue;
        char t[100], d[80]; int na = 0; while (zona_acc(q->a, na, t, sizeof t)) na++; if (na && zona_acc(q->a, 0, t, sizeof t)) zona_dice(t, d, sizeof d); else cpy(d, "Aqu\303\255 no pasa nada", sizeof d); if (na > 1) { cat(d, " +", sizeof d); num(d, sizeof d, na - 1); }
        int l = tw(d, 11, 0) + 12; fb_fill_rrect_aa(a + 2, b + 2, l, 18, 5, 0xD0101624u); tx(a + 8, b + 2, 18, d, 11, na ? K_TXT : K_AVI, 0);
        if (on) for (int k = 0; zona_acc(q->a, k, t, sizeof t); k++) { const char *p = empieza(t, "lleva ") ? t + 6 : empieza(t, "aparece ") ? t + 8 : 0; int dx, dy; if (!p) continue; if (t[0] == 'a') { while (*p && *p != ' ') p++; } if (!entero(&p, &dx) || !entero(&p, &dy)) continue;
            int u = x + (dx - g_cx) * g_zoom / 4, v = cy + (dy - g_cy) * g_zoom / 4; rect(u - 7, v - 1, 15, 3, K_ACC); rect(u - 1, v - 7, 3, 15, K_ACC); char e[40]; zona_dice(t, e, sizeof e); if (t[0] == 'l') cpy(e, "Llega aqu\303\255", sizeof e); int l2 = tw(e, 11, 0) + 12; fb_fill_rrect_aa(u + 8, v - 9, l2, 18, 5, 0xD0101624u); tx(u + 14, v - 9, 18, e, 11, K_ACC, 0); }
    }
}
static void zonas_panel(int x, int y, int w, int h)                       /* abajo: lo que pasa en la zona elegida */
{
    if (g_zsel >= g_n.nz) g_zsel = -1;
    if (g_zdest) { (void)parrafo(x, y + 6, w - 120, 18, "Pulsa en el mapa el sitio.", 13, K_ACC, 2); (void)boton(x + w - 110, y + 4, 100, 28, 0, "Cancelar", 0, A_ZONA, 4, "Dejarlo como estaba"); return; }
    if (g_zsel < 0) { (void)parrafo(x, y + 6, w, 18, g_n.nz ? "Pulsa en una zona para ver lo que pasa en ella, o arrastra en el mapa para marcar otra." : "Arrastra en el mapa para marcar un sitio. Cuando el jugador entre en \303\251l, pasar\303\241 lo que elijas: una escena, que aparezca un jefe, otra m\303\272sica, un punto de control...", 13, K_DIM, 4); return; }
    struct zonan *q = &g_n.z[g_zsel]; int xx = x, yy = y + 4; char t[100], d[80];
    for (int k = 0; zona_acc(q->a, k, t, sizeof t); k++) { zona_dice(t, d, sizeof d); int bw = tw(d, 12, 0) + 40; if (xx + bw > x + w && xx > x) { xx = x; yy += 30; } if (yy + 26 > y + h) break; rr(xx, yy, bw, 26, 13, K_CAJA2); tx(xx + 12, yy, 26, d, 12, K_TXT, 0); int b = bajo(A_ZONA, 100 + k); ico(xx + bw - 22, yy + 6, 14, I_CIERRA, b ? K_ERR : K_DIM); zona(xx + bw - 26, yy, 26, 26, A_ZONA, 100 + k); if (b) g_ayuda = "Que ya no pase esto"; xx += bw + 6; }
    if (xx + 100 > x + w && xx > x) { xx = x; yy += 30; }
    g_zbx = xx; g_zby = yy; if (yy + 26 <= y + h) (void)boton(xx, yy, 0, 26, I_MAS, "A\303\261adir", 2, A_ZONA, 0, "Otra cosa que pasa al entrar aqu\303\255");
    int by = y + h - 30; if (by < yy + 30) return;
    xx = x; xx += boton(xx, by, 0, 26, 0, "Una vez", !q->siempre, A_ZONA, 1, "Pasa la primera vez que se entra, y ya no") + 4; xx += boton(xx, by, 0, 26, 0, "Cada vez", q->siempre, A_ZONA, 2, "Pasa cada vez que se entra") + 12;
    (void)boton(xx, by, 0, 26, I_BORRA, "Quitar la zona", 0, A_ZONA, 3, "Supr tambi\303\251n la quita");
}
/* los menus: primero que pasa; luego, si hace falta, cual */
enum { ZQ_ESCENA, ZQ_MUSICA, ZQ_SONIDO, ZQ_APARECE, ZQ_QUIETA, ZQ_LIBRE, ZQ_NIVEL, ZQ_LLEVA, ZQ_GUARDA, ZQ_DANO, ZQ_MATA, ZQ_AVISA };
static const char *const ZQ_T[] = { "Contar una escena|se para a leerla", "Cambiar la m\303\272sica", "Que suene algo", "Que aparezca alguien|un jefe, un premio...", "Dejar quieta la c\303\241mara|para un jefe", "Soltar la c\303\241mara", "Ir a otro nivel|una puerta", "Llevarlo a otro sitio", "Punto de control|si lo matan, vuelve aqu\303\255", "Hacerle da\303\261o", "Matarlo|un foso", "Avisar a tu c\303\263digo|llama a al_zona(n)", 0 };
static void zona_menu(void) { pop_abre(g_zbx, g_zby - 8, 330, A_ZONA, "", ""); g_zfase = 0; for (int i = 0; ZQ_T[i]; i++) if (i != ZQ_AVISA || g_vista >= 1) pop_mas(ZQ_T[i]); }
static int zon_pop(int a, const char *t)                                  /* lo elegido en uno de sus menus; 1 si era suyo */
{
    if (a != A_ZONA) return 0;
    if (g_zsel < 0 || g_zsel >= g_n.nz) return 1;
    struct zonan *q = &g_n.z[g_zsel]; char o[100]; o[0] = 0;
    if (g_zfase == 0) {
        int k = -1; for (int i = 0; ZQ_T[i]; i++) { uint32_t n = sl(t); if (empieza(ZQ_T[i], t) && (ZQ_T[i][n] == 0 || ZQ_T[i][n] == '|')) k = i; } if (k < 0) return 1;
        g_zque = k; const struct lista *L = k == ZQ_ESCENA ? &g_les : k == ZQ_MUSICA ? &g_lca : k == ZQ_SONIDO ? &g_lef : k == ZQ_APARECE ? &g_lpe : k == ZQ_NIVEL ? &g_lni : 0;
        if (L || k == ZQ_DANO || k == ZQ_AVISA) {
            pop_abre(g_zbx, g_zby - 8, 250, A_ZONA, "", ""); g_zfase = 1; if (k == ZQ_MUSICA) pop_mas("ninguna|se calla");
            if (L) for (int i = 0; i < L->k; i++) pop_mas(L->n[i]); else for (int i = k == ZQ_DANO ? 1 : 0; i < (k == ZQ_DANO ? 6 : 10); i++) { char n[8]; n[0] = 0; num(n, sizeof n, i); pop_mas(n); }
            if (!g_pop.n) { g_pop.si = 0; avisa_(k == ZQ_ESCENA ? "Todav\303\255a no hay ninguna escena: se hacen en Historia y textos." : "Todav\303\255a no hay nada que elegir.", "", 1); }
            return 1;
        }
        if (k == ZQ_LLEVA) { cpy(g_zpend, "lleva", sizeof g_zpend); g_zdest = 1; return 1; }
        cat(o, k == ZQ_QUIETA ? "camara quieta" : k == ZQ_LIBRE ? "camara libre" : k == ZQ_GUARDA ? "guarda" : "mata", sizeof o);
    } else {
        static const char *const P[] = { "escena ", "musica ", "sonido ", "aparece ", "", "", "nivel ", "", "", "dano ", "", "avisa " };
        cat(o, P[g_zque], sizeof o); cat(o, g_zque == ZQ_MUSICA && igual(t, "ninguna") ? "no" : t, sizeof o);
        if (g_zque == ZQ_APARECE) { cpy(g_zpend, o, sizeof g_zpend); g_zdest = 1; return 1; }
    }
    zona_acc_pon(q, o); niv_escribe(0); return 1;
}
static int zona_accion(int v)
{
    if (v == 4) { g_zdest = 0; return 1; }
    if (g_zsel < 0 || g_zsel >= g_n.nz) return 1;
    struct zonan *q = &g_n.z[g_zsel];
    if (v == 0) zona_menu(); else if (v == 1 || v == 2) { q->siempre = v == 2; niv_escribe(0); } else if (v == 3) zona_quita(g_zsel); else if (v >= 100) { zona_acc_quita(q, v - 100); niv_escribe(0); }
    return 1;
}

/* ---------------------------------------------------------------- lo que se ve */
static int map_x(int mx) { return g_cx + (mx - g_red.x) * 4 / g_zoom; }
static int map_y(int my) { return g_cy + (my - g_red.y) * 4 / g_zoom; }
static void herr(int *x, int y, int id, int ic, const char *ay) { *x += boton(*x, y, 32, 32, ic, 0, g_hm == id ? 2 : 0, A_HMAPA, id, ay) + 4; }
static void pinta_mapa(int x, int y, int w, int h)
{
    struct niv *n = niv_lee(g_sel.n); if (!n) { txcen(x, y, w, h, "Este nivel no tiene mapa: m\303\255ralo en Texto", 15, K_ERR, 0); return; }
    int alp = h > 420 ? 132 : 96, by = y + 4, xx = x + 12; rect(x, y, w, 40, K_WIN);
    herr(&xx, by, HM_PINCEL, I_LAPIZ, "Pincel: pinta con lo elegido abajo (B)"); herr(&xx, by, HM_GOMA, I_GOMA, "Goma (E)"); herr(&xx, by, HM_CUBO, I_CUBO, "Rellenar (G)"); herr(&xx, by, HM_RECT, I_RECT, "Rect\303\241ngulo (R)"); xx += 6;
    herr(&xx, by, HM_COSAS, I_FLECHA, "Cosas: colocar, mover y quitar personajes (V)"); herr(&xx, by, HM_MANO, I_MANO, "Mover la vista (H). Tambi\303\251n con la rueda"); xx += 6; herr(&xx, by, HM_DESDE, I_PLAY, "Jugar desde donde pulses (P)"); xx += 6; herr(&xx, by, HM_ZONA, I_AVISO, "Zonas: sitios en los que, al entrar el jugador, pasa algo (Z)");
    int xd = x + w - 12; char t[40]; t[0] = 0; num(t, sizeof t, n->w); cat(t, "x", sizeof t); num(t, sizeof t, n->h); int q = tw(t, 13, 0) + 22; xd -= q; (void)boton(xd, by, q, 32, 0, t, 0, A_MTAM, 0, "Lo que mide el nivel, en casillas de 16 puntos"); xd -= 38;
    (void)boton(xd, by, 32, 32, I_ZMAS, 0, 0, A_MZOOM, 1, "M\303\241s cerca (Ctrl y rueda)"); xd -= 36; (void)boton(xd, by, 32, 32, I_ZMENOS, 0, 0, A_MZOOM, -1, "M\303\241s lejos"); xd -= 42;
    (void)boton(xd, by, 32, 32, I_OJO, 0, g_mtip, A_MVER, 2, "Ver qu\303\251 es cada casilla: s\303\263lida, tabl\303\263n o pincho"); xd -= 36; (void)boton(xd, by, 32, 32, I_REJ, 0, g_mrej, A_MVER, 1, "Ver la rejilla"); xd -= 36; (void)boton(xd, by, 32, 32, I_IMG, 0, g_mfon, A_MVER, 0, "Ver el fondo");
    int cy = y + 40, ch = h - 40 - alp - 30; if (ch < 60) { ch = h - 40; alp = 0; }
    g_red.x = x; g_red.y = cy; g_red.w = w; g_red.h = ch;
    if (g_zauto) { g_zauto = 0; g_zoom = ch * 4 / (n->h * 16); if (g_zoom < 4) g_zoom = 4; if (g_zoom > 12) g_zoom = 12; g_cx = 0; g_cy = n->h * 16 - ch * 4 / g_zoom; }
    int mx = n->w * 16 - w * 4 / g_zoom, my = n->h * 16 - ch * 4 / g_zoom; if (g_cx > mx) g_cx = mx;
    if (g_cx < 0) g_cx = 0;
    if (g_cy > my) g_cy = my;
    if (g_cy < 0) g_cy = 0;
    corta(x, cy, w, ch); if (g_hm > HM_RECT && g_capa) { g_capa = 0; pinta_nivel(n, g_cx, g_cy, g_zoom, x, cy, w, ch, g_mfon, 1, 1); g_capa = 1; } else pinta_nivel(n, g_cx, g_cy, g_zoom, x, cy, w, ch, g_mfon, 1, 1); int z = g_zoom * 4;   /* z: lo que mide una casilla */
    int c0 = g_cx / 16, f0 = g_cy / 16, ox = x - (g_cx * g_zoom / 4 - c0 * z), oy = cy - (g_cy * g_zoom / 4 - f0 * z);
    if (g_mtip) for (int j = f0; j < n->h && oy + (j - f0) * z < cy + ch; j++) for (int i = c0; i < n->w && ox + (i - c0) * z < x + w; i++) { int k = n->tipo[n->m[j * n->w + i] & 4095]; if (k > 3) { for (int u = 0; u < z; u++) { int v = cuesta(k, u * 16 / z) * z / 16; fb_fill_rect_alpha(ox + (i - c0) * z + u, oy + (j - f0) * z + v, 1, z - v, 0x90000000u | TIPOS_K[k]); } } else if (k) fb_fill_rect_alpha(ox + (i - c0) * z, oy + (j - f0) * z, z, k == 2 ? (z / 4 > 2 ? z / 4 : 2) : z, 0x70000000u | TIPOS_K[k]); }
    if (g_mrej && z >= 12) { int yb = oy + (n->h - f0) * z; if (yb < cy + ch) ch = yb - cy; for (int i = c0; i <= n->w && ox + (i - c0) * z <= x + w; i++) fb_fill_rect_alpha(ox + (i - c0) * z, cy, 1, ch, i % 20 ? 0x28FFFFFFu : 0x70FFFFFFu); for (int j = f0; j <= n->h && oy + (j - f0) * z <= cy + ch; j++) fb_fill_rect_alpha(x, oy + (j - f0) * z, w, 1, j % 14 ? 0x28FFFFFFu : 0x70FFFFFFu); ch = g_red.h; }
    zonas_pinta(x, cy);                                                  /* SOMA_1427_NEOGEO_ZONAS */
    if (g_traz == 7) { int x0 = g_tx0 < g_tx1 ? g_tx0 : g_tx1, x1 = g_tx0 < g_tx1 ? g_tx1 : g_tx0, y0 = g_ty0 < g_ty1 ? g_ty0 : g_ty1, y1 = g_ty0 < g_ty1 ? g_ty1 : g_ty0; fb_fill_rect_alpha(ox + (x0 - c0) * z, oy + (y0 - f0) * z, (x1 - x0 + 1) * z, (y1 - y0 + 1) * z, 0x50A78BFAu); borde(ox + (x0 - c0) * z, oy + (y0 - f0) * z, (x1 - x0 + 1) * z, (y1 - y0 + 1) * z, 0, K_ACC); }
    if (g_osel >= n->no) g_osel = -1;
    if (g_osel >= 0) { struct persj *p = pers_lee(n->o[g_osel].q); int a = x + (n->o[g_osel].x - g_cx) * g_zoom / 4, b = cy + (n->o[g_osel].y - g_cy) * g_zoom / 4; borde(a - 2, b - 2, (p ? p->fw : 16) * g_zoom / 4 + 4, (p ? p->fh : 16) * g_zoom / 4 + 4, 4, K_ACC); }
    int hx = -1, hy = -1; if (g_cur) { hx = g_curx; hy = g_cury; } else if (en(&g_red, g_mx, g_my) && !g_pop.si && !g_dlg.si) { hx = map_x(g_mx) / 16; hy = map_y(g_my) / 16; }
    if (hx >= 0 && hx < n->w && hy >= 0 && hy < n->h) {
        int a = ox + (hx - c0) * z, b = oy + (hy - f0) * z, sw = g_hm == HM_PINCEL ? g_sw : 1, sh = g_hm == HM_PINCEL ? g_sh : 1;
        if (g_traz == 2) { int x0 = g_tx0 < hx ? g_tx0 : hx, x1 = g_tx0 < hx ? hx : g_tx0, y0 = g_ty0 < hy ? g_ty0 : hy, y1 = g_ty0 < hy ? hy : g_ty0; fb_fill_rect_alpha(ox + (x0 - c0) * z, oy + (y0 - f0) * z, (x1 - x0 + 1) * z, (y1 - y0 + 1) * z, 0x60F5B83Du); borde(ox + (x0 - c0) * z, oy + (y0 - f0) * z, (x1 - x0 + 1) * z, (y1 - y0 + 1) * z, 0, K_ACC); }
        else if (g_hm == HM_COSAS && g_traz != 3 && cosa_en(g_cur ? hx * 16 + 8 : map_x(g_mx), g_cur ? hy * 16 + 8 : map_y(g_my)) < 0 && g_cosa < g_lpe.k) { struct persj *p = pers_lee(g_lpe.n[g_cosa]); struct img *m = p ? im(p->img) : 0; if (m) { int sx, sy; cuadro_xy(p, m, p->np[0] ? p->p[0][0].d : 0, &sx, &sy); int ex, ey, ew, eh; pers_mide(p, 255, &ex, &ey, &ew, &eh); pinta_im(m, sx, sy, p->fw, p->fh, a - ((p->fw - 16) / 2 - ex) * g_zoom / 4, b + z - (p->fh - ey) * g_zoom / 4, ew * g_zoom / 4, eh * g_zoom / 4, 0); /* SOMA_1436_NEOGEO_ENCOGE */ } borde(a, b, z, z, 0, K_ACC); }
        else if (g_hm == HM_ZONA) { if (g_zdest) { rect(a + z / 2 - 7, b + z / 2 - 1, 15, 3, K_ACC); rect(a + z / 2 - 1, b + z / 2 - 7, 3, 15, K_ACC); } }
        else { if (g_hm == HM_PINCEL && g_traz != 1) { struct img *m = im(n->cas); if (m) pinta_im(m, g_sx * 16, g_sy * 16, sw * 16, sh * 16, a, b, sw * z, sh * z, 0); } if (g_hm != HM_MANO) borde(a, b, sw * z, sh * z, 0, g_hm == HM_GOMA ? K_ERR : g_hm == HM_DESDE ? K_OK : K_ACC); }
        char o[60]; o[0] = 0; cat(o, "columna ", sizeof o); num(o, sizeof o, hx + 1); cat(o, ", fila ", sizeof o); num(o, sizeof o, hy + 1); int l = tw(o, 11, 0) + 14; fb_fill_rrect_aa(x + 8, cy + ch - 26, l, 18, 5, 0xB0101624u); tx(x + 15, cy + ch - 26, 18, o, 11, K_TXT, 0);
    }
    if (g_capa && g_hm <= HM_RECT) { int l = tw("Pintas delante de los personajes", 11, 0) + 14; fb_fill_rrect_aa(x + 8, cy + 8, l, 18, 5, 0xD0101624u); tx(x + 15, cy + 8, 18, "Pintas delante de los personajes", 11, K_ACC, 0); }
    if (n->no && !g_lpe.k) g_osel = -1;
    corta_no(); if (!alp) { g_rmini.w = g_rpal.w = 0; return; }
    /* el nivel entero, con lo que pide cada sitio */
    int my0 = cy + ch, mw = w - 24; carga_mide(); rect(x, my0, w, 30, K_BAR); int peor = 0; for (int c = 0; c < n->w; c++) if (g_car[c] > peor) peor = g_car[c];
    char o[70]; o[0] = 0; cat(o, peor > 96 ? "Pasa de 96 tiras en una l\303\255nea: hay sitios con " : "Tiras en una l\303\255nea: hasta ", sizeof o); num(o, sizeof o, peor); if (peor <= 96) cat(o, " de 96", sizeof o);
    int tl = tw(o, 11, 0); mw -= tl + 14; tx(x + 12 + mw + 14, my0, 30, o, 11, peor > 96 ? K_ERR : peor > 85 ? K_AVI : K_DIM, 0); g_rmini.x = x + 12; g_rmini.y = my0 + 6; g_rmini.w = mw; g_rmini.h = 18; rr(x + 12, my0 + 6, mw, 18, 4, K_CAJA);
    for (int i = 0; i < mw; i++) { int c = i * n->w / mw, v = g_car[c]; rect(x + 12 + i, my0 + 19, 1, 4, v > 96 ? K_ERR : v > 85 ? K_AVI : 0x00256B52u); int s = 0; while (s < n->h && !n->m[s * n->w + c]) s++; int q2 = (n->h - s) * 11 / n->h; if (q2) rect(x + 12 + i, my0 + 18 - q2, 1, q2, 0x0052617Du); }
    for (int i = 0; i < n->no; i++) { int a = x + 12 + (int)((int64_t)n->o[i].x * mw / (n->w * 16)), b = my0 + 7 + n->o[i].y * 10 / (n->h * 16); if (b < my0 + 7) b = my0 + 7; rect(a, b, 2, 2, K_ACC); }
    { int a = (int)((int64_t)g_cx * mw / (n->w * 16)), b = (int)((int64_t)w * 4 / g_zoom * mw / (n->w * 16)); if (b > mw - a) b = mw - a; borde(x + 12 + a, my0 + 5, b, 20, 3, K_TXT); }
    /* abajo: las casillas o las cosas */
    int py = my0 + 30; rect(x, py, w, alp, K_PANEL); int cosas = g_hm == HM_COSAS, zonas = g_hm == HM_ZONA, lw = 184, bh = alp > 100 ? 28 : 24, mb = (lw - 28) / 2; xx = x + 12;
    (void)boton(xx, py + 6, mb, bh, 0, "Casillas", !cosas && !zonas && !g_capa ? 1 : 0, A_HMAPA, 50, "Lo que se pinta con el pincel: el suelo, las paredes"); (void)boton(xx + mb + 4, py + 6, mb, bh, 0, "Delante", !cosas && !zonas && g_capa ? 1 : 0, A_HMAPA, 51, "Casillas que van por delante de los personajes: hierba alta, columnas, ramas. No se chocan con ellas (D)"); (void)boton(xx, py + 8 + bh, lw - 24, bh, 0, "Cosas", cosas ? 1 : 0, A_HMAPA, HM_COSAS, "Los personajes que se colocan"); (void)boton(xx, py + 10 + bh * 2, lw - 24, bh, 0, "Zonas", zonas ? 1 : 0, A_HMAPA, HM_ZONA, "Sitios en los que, al entrar, pasa algo");
    int px0 = x + lw, pw = w - lw - 12; g_rpal.x = px0; g_rpal.y = py + 6; g_rpal.w = pw; g_rpal.h = alp - 12;
    if (zonas) { g_rpal.w = 0; zonas_panel(px0, py + 6, pw, alp - 12); return; }
    if (cosas) {
        int s = 52, nc = pw / (s + 6), fil; if (nc < 1) nc = 1;
        fil = (g_lpe.k + nc - 1) / nc; if (g_pdesp > fil * (s + 6) - g_rpal.h) g_pdesp = fil * (s + 6) - g_rpal.h;
        if (g_pdesp < 0) g_pdesp = 0;
        corta(px0, py + 6, pw, alp - 12); for (int i = 0; i < g_lpe.k; i++) { int a = px0 + i % nc * (s + 6), b = py + 6 + i / nc * (s + 6) - g_pdesp, on = g_cosa == i; if (b > py + alp || b < py - s) continue; rr(a, b, s, s, 7, on || bajo(A_MCOSA, i) ? K_CAJA2 : K_CAJA); if (on) borde(a, b, s, s, 7, K_ACC); mini_pers(g_lpe.n[i], a + 6, b + 6, s - 12, s - 12); zona(a, b, s, s, A_MCOSA, i); if (bajo(A_MCOSA, i)) g_ayuda = g_lpe.n[i]; } corta_no();
        if (g_osel >= 0 && alp > 120) (void)boton(x + 12, py + 102, lw - 24, 24, 0, "Editarlo", 0, A_MEDITA, 0, "Abrir ese personaje. Supr lo quita del nivel");
    } else {
        struct img *m = im(n->cas); int nx = m ? m->w / 16 : 0, ny = m ? m->h / 16 : 0; if (!m || !nx) { txc(px0, py, pw, alp, "No encuentro el dibujo del suelo", 13, K_ERR, 0); return; }
        int tpw = pw - 130; g_pt = tpw / nx; if (g_pt > 32) g_pt = 32;
        if (g_pt < 16) g_pt = 16;
        if (g_pdesp > ny * g_pt - g_rpal.h) g_pdesp = ny * g_pt - g_rpal.h;
        if (g_pdesp < 0) g_pdesp = 0;
        g_rpal.w = nx * g_pt < tpw ? nx * g_pt : tpw; if (g_sx >= nx) g_sx = nx - 1;
        if (g_sy >= ny) g_sy = ny - 1;
        if (g_sx + g_sw > nx) g_sw = nx - g_sx;
        if (g_sy + g_sh > ny) g_sh = ny - g_sy;
        corta(px0, py + 6, g_rpal.w, alp - 12); damero(px0, py + 6 - g_pdesp, nx * g_pt, ny * g_pt, 8); pinta_im(m, 0, 0, nx * 16, ny * 16, px0, py + 6 - g_pdesp, nx * g_pt, ny * g_pt, 0);
        for (int i = 0; i < nx * ny; i++) if (n->tipo[i + 1]) rect(px0 + i % nx * g_pt + 1, py + 6 - g_pdesp + (i / nx + 1) * g_pt - 4, g_pt - 2, 3, TIPOS_K[n->tipo[i + 1]]);
        for (int i = 1; i < nx; i++) fb_fill_rect_alpha(px0 + i * g_pt, py + 6, 1, alp - 12, 0x30000000u);
        borde(px0 + g_sx * g_pt, py + 6 - g_pdesp + g_sy * g_pt, g_sw * g_pt, g_sh * g_pt, 2, K_ACC); borde(px0 + g_sx * g_pt - 1, py + 5 - g_pdesp + g_sy * g_pt, g_sw * g_pt + 2, g_sh * g_pt + 2, 2, K_ACC); corta_no();
        int tx1 = x + w - 126, k = n->tipo[sello(0, 0) & 4095], th = (alp - 14) / 5, bt = th - (th > 18 ? 4 : 2);
        for (int i = 0; i < 4; i++) { int b = py + 7 + i * th, on = k == i; rr(tx1, b, 114, bt, 5, on || bajo(A_MTIPO, i) ? K_CAJA2 : K_CAJA); if (on) borde(tx1, b, 114, bt, 5, K_ACC); rr(tx1 + 8, b + (bt - 10) / 2, 10, 10, 3, TIPOS_K[i]); tx(tx1 + 26, b, bt, TIPOS[i], 12, on ? K_TXT : K_DIM, 0); zona(tx1, b, 114, bt, A_MTIPO, i); if (bajo(A_MTIPO, i)) g_ayuda = i == 1 ? "No se atraviesa" : i == 2 ? "Solo se pisa desde arriba" : i == 3 ? "Hace da\303\261o al tocarlo" : "Se atraviesa: solo se ve"; }
        for (int i = 0; i < 6; i++) {                                     /* SOMA_1438_NEOGEO_CAPAS: las rampas */
            static const char *const Q[] = { "Rampa: sube hacia la derecha", "Rampa: baja hacia la derecha", "Rampa suave que sube, en dos casillas: la primera. Con las dos elegidas, pone las dos", "Rampa suave que sube: la segunda", "Rampa suave que baja, en dos casillas: la primera. Con las dos elegidas, pone las dos", "Rampa suave que baja: la segunda" };
            int b = py + 7 + 4 * th, a = tx1 + i * 19, on = k == i + 4, hh = bt - 6; rr(a, b, 18, bt, 4, on || bajo(A_MTIPO, i + 4) ? K_CAJA2 : K_CAJA); if (on) borde(a, b, 18, bt, 4, K_ACC); for (int u = 0; u < 12; u++) { int v = cuesta(i + 4, u * 16 / 12) * hh / 16; rect(a + 3 + u, b + 3 + v, 1, hh - v, on ? K_ACC : TIPOS_K[4]); } zona(a, b, 18, bt, A_MTIPO, i + 4); if (bajo(A_MTIPO, i + 4)) g_ayuda = Q[i]; }
        if (alp > 120) txc(x + 12, py + 104, lw - 24, 18, "Arrastra: varias", 11, K_DIM, 0);
    }
}

/* ---------------------------------------------------------------- el raton y las teclas */
static void trazo_acaba(void)
{
    if (!g_traz) return;
    int q = g_traz; g_traz = 0; g_arrastra = -1; g_ver++;
    if (q == 2) { int hx = map_x(g_mx) / 16, hy = map_y(g_my) / 16; if (g_cur) { hx = g_curx; hy = g_cury; } int x0 = g_tx0 < hx ? g_tx0 : hx, x1 = g_tx0 < hx ? hx : g_tx0, y0 = g_ty0 < hy ? g_ty0 : hy, y1 = g_ty0 < hy ? hy : g_ty0; for (int y = y0; y <= y1; y++) for (int x = x0; x <= x1; x++) pon_cas(x, y, sello((x - x0) % g_sw, (y - y0) % g_sh)); }
    if (q == 7) {                                                         /* SOMA_1427_NEOGEO_ZONAS: una zona nueva */
        int x0 = g_tx0 < g_tx1 ? g_tx0 : g_tx1, x1 = g_tx0 < g_tx1 ? g_tx1 : g_tx0, y0 = g_ty0 < g_ty1 ? g_ty0 : g_ty1, y1 = g_ty0 < g_ty1 ? g_ty1 : g_ty0;
        if (g_n.nz >= MAX_ZON) avisa_("Caben 32 zonas en un nivel.", "", 1); else { struct zonan *n = &g_n.z[g_n.nz]; n->x = x0 * 16; n->y = y0 * 16; n->w = (x1 - x0 + 1) * 16; n->h = (y1 - y0 + 1) * 16; n->siempre = 0; n->a[0] = 0; g_zsel = g_n.nz++; niv_escribe(0); g_zbx = g_red.x + (n->x - g_cx) * g_zoom / 4; g_zby = g_red.y + (n->y + n->h - g_cy) * g_zoom / 4 + 12; if (g_zby > g_red.y + g_red.h - 40) g_zby = g_red.y + g_red.h - 40; zona_menu(); }
    }
    if ((q == 8 || q == 9) && g_trazo_n) niv_escribe(0);
    if ((q == 1 || q == 2 || q == 3) && g_trazo_n) niv_escribe(0);
    g_trazo_n = 0;
}
static void desde_aqui(int px, int py) { g_prueba_l[0] = g_prueba_e[0] = g_prueba_g[0] = 0; cpy(g_prueba_n, g_n.n, sizeof g_prueba_n); int h = 32; for (int i = 0; i < g_n.no; i++) { struct persj *p = pers_lee(g_n.o[i].q); if (p && p->modo <= 1) { h = p->fh; break; } } g_prueba_x = px / 16 * 16; g_prueba_y = (py / 16 + 1) * 16 - h; if (g_prueba_y < 0) g_prueba_y = 0; empieza_a_jugar(M_NIVEL); }
static int mapa_clic(int mx, int my)
{
    if (!g_n.m || !igual(g_n.n, g_sel.n)) return 0;
    if (en(&g_rmini, mx, my)) { g_traz = 6; g_cx = (int)((int64_t)(mx - g_rmini.x) * g_n.w * 16 / g_rmini.w) - g_red.w * 2 / g_zoom; return 1; }
    if (en(&g_rpal, mx, my) && g_hm != HM_COSAS) { int nx = g_hojaw(), ny = nx ? g_hojan() / nx : 0, a = (mx - g_rpal.x) / g_pt, b = (my - g_rpal.y + g_pdesp) / g_pt; if (a >= nx || b >= ny) return 1; g_sx = g_tx0 = a; g_sy = g_ty0 = b; g_sw = g_sh = 1; g_traz = 5; if (g_hm != HM_CUBO && g_hm != HM_RECT) g_hm = HM_PINCEL; return 1; }
    if (!en(&g_red, mx, my)) return 0;
    g_foco_juego = 0; g_cur = 0; int px = map_x(mx), py = map_y(my), x = px / 16, y = py / 16; g_trazo_n = 0; if (px < 0 || py < 0 || px >= g_n.w * 16 || py >= g_n.h * 16) { g_osel = -1; return 1; }
    switch (g_hm) {
    case HM_PINCEL: case HM_GOMA: g_traz = 1; g_arrastra = -3; g_tx0 = g_tx1 = x; g_ty0 = g_ty1 = y; estampa(x, y); break;
    case HM_CUBO: rellena(x, y); if (g_trazo_n) niv_escribe(0); break;
    case HM_RECT: g_traz = 2; g_arrastra = -3; g_tx0 = x; g_ty0 = y; break;
    case HM_COSAS: { int i = cosa_en(px, py); if (i < 0) { i = cosa_pon(px, py); if (i < 0) break; g_trazo_n = 1; } g_osel = i; g_mdx = px - g_n.o[i].x; g_mdy = py - g_n.o[i].y; g_traz = 3; g_arrastra = -3; break; }
    case HM_DESDE: desde_aqui(px, py); break;
    case HM_ZONA: {                                                       /* SOMA_1427_NEOGEO_ZONAS */
        if (g_zdest && g_zsel >= 0 && g_zsel < g_n.nz) { char o[100]; cpy(o, g_zpend, sizeof o); cat(o, " ", sizeof o); int dx = px / 16 * 16, dy = py / 16 * 16; if (g_zpend[0] == 'a') { int q2 = 8; while (g_zpend[q2] == ' ') q2++; struct persj *pp = pers_lee(g_zpend + q2); if (pp) { dx = dx + 8 - pp->fw / 2; dy = dy + 16 - pp->fh; } } else { int hh = 32; for (int i = 0; i < g_n.no; i++) { struct persj *pp = pers_lee(g_n.o[i].q); if (pp && pp->modo <= 1) { hh = pp->fh; break; } } dy = dy + 16 - hh; } if (dx < 0) dx = 0; num(o, sizeof o, dx); cat(o, " ", sizeof o); num(o, sizeof o, dy); zona_acc_pon(&g_n.z[g_zsel], o); g_zdest = 0; niv_escribe(0); break; }
        g_zdest = 0; int i = g_zsel >= 0 && g_zsel < g_n.nz && px >= g_n.z[g_zsel].x + g_n.z[g_zsel].w - 10 * 4 / g_zoom - 2 && py >= g_n.z[g_zsel].y + g_n.z[g_zsel].h - 10 * 4 / g_zoom - 2 && px < g_n.z[g_zsel].x + g_n.z[g_zsel].w + 6 && py < g_n.z[g_zsel].y + g_n.z[g_zsel].h + 6 ? g_zsel : -1;
        if (i >= 0) { g_traz = 9; g_arrastra = -3; break; }
        i = zona_en(px, py); if (i >= 0) { g_zsel = i; g_mdx = px - g_n.z[i].x; g_mdy = py - g_n.z[i].y; g_traz = 8; g_arrastra = -3; break; }
        g_zsel = -1; g_traz = 7; g_arrastra = -3; g_tx0 = g_tx1 = x; g_ty0 = g_ty1 = y; break; }
    default: g_traz = 4; g_mdx = mx; g_mdy = my; break;
    }
    return 1;
}
static void mapa_raton(int mx, int my, int held, int rclick)
{
    if (!g_n.m || !igual(g_n.n, g_sel.n)) return;
    if (!held) { trazo_acaba(); if (en(&g_red, mx, my)) g_ver++; }
    if (rclick && en(&g_red, mx, my)) {                                    /* el boton derecho coge lo que hay; en las cosas, la quita */
        int px = map_x(mx), py = map_y(my); if (px < 0 || py < 0 || px >= g_n.w * 16 || py >= g_n.h * 16) return;
        if (g_hm == HM_COSAS) { cosa_quita(cosa_en(px, py)); g_ver++; return; }
        if (g_hm == HM_ZONA) { zona_quita(zona_en(px, py)); g_ver++; return; }
        int v = capa()[py / 16 * g_n.w + px / 16], nx = g_hojaw(); if (!v) g_hm = HM_GOMA; else if (nx) { g_sx = (v - 1) % nx; g_sy = (v - 1) / nx; g_sw = g_sh = 1; if (g_hm == HM_GOMA) g_hm = HM_PINCEL; } g_ver++; return;
    }
    if (!held || !g_traz) return;
    g_ver++; int px = map_x(mx), py = map_y(my), x = px < 0 ? -1 : px / 16, y = py < 0 ? -1 : py / 16;
    if (g_traz == 1) { int dx = x - g_tx1, dy = y - g_ty1, n = (dx < 0 ? -dx : dx) > (dy < 0 ? -dy : dy) ? (dx < 0 ? -dx : dx) : (dy < 0 ? -dy : dy); if (n > 2000) n = 0; for (int i = 1; i <= n; i++) { int u = g_tx1 + dx * i / n, v = g_ty1 + dy * i / n; if (g_hm == HM_GOMA || ((u - g_tx0) % g_sw == 0 && (v - g_ty0) % g_sh == 0)) estampa(u, v); }   /* un sello de varias no se pisa a si mismo */ g_tx1 = x; g_ty1 = y; }
    else if (g_traz == 3 && g_osel >= 0 && g_osel < g_n.no) { int a = px - g_mdx, b = py - g_mdy; if (!keyboard_shift_held()) { struct persj *p = pers_lee(g_n.o[g_osel].q); int fw = p ? p->fw : 16, fh = p ? p->fh : 16; int c = a + fw / 2; a = (c < 0 ? 0 : c / 16) * 16 + 8 - fw / 2; b = (b + fh + 8) / 16 * 16 - fh; } if (a < 0) a = 0; if (a > g_n.w * 16 - 8) a = g_n.w * 16 - 8; if (b < -64) b = -64; if (b > g_n.h * 16 - 8) b = g_n.h * 16 - 8; if (a != g_n.o[g_osel].x || b != g_n.o[g_osel].y) { g_n.o[g_osel].x = a; g_n.o[g_osel].y = b; g_trazo_n++; } }
    else if (g_traz == 7) { g_tx1 = x < 0 ? 0 : x >= g_n.w ? g_n.w - 1 : x; g_ty1 = y < 0 ? 0 : y >= g_n.h ? g_n.h - 1 : y; }
    else if ((g_traz == 8 || g_traz == 9) && g_zsel >= 0 && g_zsel < g_n.nz) {
        struct zonan *q = &g_n.z[g_zsel]; int a = q->x, b = q->y, c = q->w, e = q->h, pa = keyboard_shift_held() ? 1 : 16;
        if (g_traz == 8) { a = (px - g_mdx + pa / 2) / pa * pa; b = (py - g_mdy + pa / 2) / pa * pa; if (a < 0) a = 0; if (b < 0) b = 0; if (a > g_n.w * 16 - 16) a = g_n.w * 16 - 16; if (b > g_n.h * 16 - 16) b = g_n.h * 16 - 16; }
        else { c = (px - q->x + pa - 1) / pa * pa; e = (py - q->y + pa - 1) / pa * pa; if (c < pa) c = pa; if (e < pa) e = pa; if (c > 4000) c = 4000; if (e > 4000) e = 4000; }
        if (a != q->x || b != q->y || c != q->w || e != q->h) { q->x = a; q->y = b; q->w = c; q->h = e; g_trazo_n = 1; }
    }
    else if (g_traz == 4) { g_cx -= (mx - g_mdx) * 4 / g_zoom; g_cy -= (my - g_mdy) * 4 / g_zoom; g_mdx = mx; g_mdy = my; }
    else if (g_traz == 5) { int nx = g_hojaw(), ny = nx ? g_hojan() / nx : 0, a = (mx - g_rpal.x) / g_pt, b = (my - g_rpal.y + g_pdesp) / g_pt; if (a < 0) a = 0; if (b < 0) b = 0; if (a >= nx) a = nx - 1; if (b >= ny) b = ny - 1; g_sx = a < g_tx0 ? a : g_tx0; g_sy = b < g_ty0 ? b : g_ty0; g_sw = (a < g_tx0 ? g_tx0 - a : a - g_tx0) + 1; g_sh = (b < g_ty0 ? g_ty0 - b : b - g_ty0) + 1; }
    else if (g_traz == 6) g_cx = (int)((int64_t)(mx - g_rmini.x) * g_n.w * 16 / (g_rmini.w ? g_rmini.w : 1)) - g_red.w * 2 / g_zoom;
}
static void mapa_zoom(int d, int mx, int my)                              /* sin mover lo que hay bajo el raton */
{
    int px = map_x(mx), py = map_y(my), z = g_zoom + d * (g_zoom >= 8 ? 2 : 1); if (z < 1) z = 1;
    if (z > 32) z = 32;
    g_zoom = z; g_cx = px - (mx - g_red.x) * 4 / z; g_cy = py - (my - g_red.y) * 4 / z;
}
static int mapa_rueda(int wheel, int mx, int my)
{
    if (en(&g_rpal, mx, my)) { g_pdesp -= rueda_px(wheel, 40); return 1; }
    if (!en(&g_red, mx, my) && !en(&g_rmini, mx, my)) return 0;
    if (keyboard_ctrl_held()) mapa_zoom(rueda_pasos(wheel), mx, my); else if (keyboard_shift_held()) g_cy -= rueda_px(wheel, 48) * 4 / g_zoom; else g_cx -= rueda_px(wheel, 64) * 4 / g_zoom;
    return 1;
}
static void cur_ve(void) { int w = g_red.w * 4 / g_zoom, h = g_red.h * 4 / g_zoom; if (g_curx < 0) g_curx = 0; if (g_cury < 0) g_cury = 0; if (g_curx >= g_n.w) g_curx = g_n.w - 1; if (g_cury >= g_n.h) g_cury = g_n.h - 1; if (g_curx * 16 < g_cx + 32) g_cx = g_curx * 16 - 32; if (g_curx * 16 > g_cx + w - 48) g_cx = g_curx * 16 - w + 48; if (g_cury * 16 < g_cy) g_cy = g_cury * 16; if (g_cury * 16 + 16 > g_cy + h) g_cy = g_cury * 16 + 16 - h; }
static int mapa_tecla(int c, int ctrl, int shift)
{
    if (!g_n.m || !igual(g_n.n, g_sel.n) || ctrl) return 0;
    if (g_cur) {
        if (c == 27) { trazo_acaba(); g_cur = 0; return 1; }
        if (c == 16 || c == 14 || c == 2 || c == 6) { g_curx += c == 6 ? 1 : c == 2 ? -1 : 0; g_cury += c == 14 ? 1 : c == 16 ? -1 : 0; cur_ve(); return 1; }
        if (c == 13 || c == 10 || c == ' ') { int x = g_curx, y = g_cury; g_trazo_n = 0; if (g_hm == HM_COSAS) { int i = cosa_en(x * 16 + 8, y * 16 + 8); if (i >= 0) { if (g_osel == i) cosa_quita(i); else g_osel = i; } else { g_osel = cosa_pon(x * 16, y * 16); if (g_osel >= 0) niv_escribe(0); } } else if (g_hm == HM_CUBO) { rellena(x, y); if (g_trazo_n) niv_escribe(0); } else if (g_hm == HM_RECT) { if (g_traz == 2) { g_trazo_n = 0; trazo_acaba(); } else { g_traz = 2; g_tx0 = x; g_ty0 = y; } } else if (g_hm == HM_DESDE) desde_aqui(x * 16, y * 16); else { estampa(x, y); if (g_trazo_n) niv_escribe(0); } return 1; }
    }
    if (g_osel >= 0 && g_osel < g_n.no && g_hm == HM_COSAS && (c == 16 || c == 14 || c == 2 || c == 6)) { int d = shift ? 16 : 1; g_n.o[g_osel].x += c == 6 ? d : c == 2 ? -d : 0; g_n.o[g_osel].y += c == 14 ? d : c == 16 ? -d : 0; if (g_n.o[g_osel].x < 0) g_n.o[g_osel].x = 0; niv_escribe(0x0B7u + (uint32_t)g_osel); return 1; }
    if ((c == 4 || c == 8 || c == 127) && g_osel >= 0 && g_hm == HM_COSAS) { cosa_quita(g_osel); return 1; }
    if ((c == 4 || c == 8 || c == 127) && g_zsel >= 0 && g_hm == HM_ZONA) { zona_quita(g_zsel); return 1; }
    if (c == 27 && g_hm == HM_ZONA && (g_zdest || g_zsel >= 0)) { if (g_zdest) g_zdest = 0; else g_zsel = -1; return 1; }
    if (c == 27 && g_osel >= 0) { g_osel = -1; return 1; }
    if ((c | 32) == 'd') { g_capa = !g_capa; if (g_hm > HM_RECT) g_hm = HM_PINCEL; return 1; }   /* SOMA_1438_NEOGEO_CAPAS */
    static const char K[HM_N] = { 'b', 'e', 'g', 'r', 'v', 'h', 'p', 'z' }; for (int i = 0; i < HM_N; i++) if ((c | 32) == K[i]) { g_hm = i; return 1; }
    if (c == '+') { mapa_zoom(1, g_red.x + g_red.w / 2, g_red.y + g_red.h / 2); return 1; }
    if (c == '-') { mapa_zoom(-1, g_red.x + g_red.w / 2, g_red.y + g_red.h / 2); return 1; }
    if (g_foco_z < 0 && (c == 2 || c == 6)) { g_cx += c == 6 ? 64 : -64; return 1; }
    return 0;
}
static int mapa_accion(int a, int v)
{
    switch (a) {
    case A_HMAPA: if (v >= 50) { g_capa = v - 50; v = g_hm <= HM_RECT ? g_hm : HM_PINCEL; } g_hm = v; if (g_foco_z >= 0 && v != HM_DESDE) { g_cur = 1; g_foco_z = -1; g_curx = (g_cx + g_red.w * 2 / g_zoom) / 16; g_cury = (g_cy + g_red.h * 2 / g_zoom) / 16; cur_ve(); avisa("Mu\303\251vete con las flechas, A pinta y B sale."); } return 1;
    case A_MVER: if (v == 0) g_mfon = !g_mfon; else if (v == 1) g_mrej = !g_mrej; else g_mtip = !g_mtip; return 1;
    case A_MZOOM: mapa_zoom(v, g_red.x + g_red.w / 2, g_red.y + g_red.h / 2); return 1;
    case A_MCOSA: g_cosa = v; g_hm = HM_COSAS; g_osel = -1; return 1;
    case A_MTIPO: { int nx = g_hojaw(); for (int j = 0; j < g_sh; j++) for (int i = 0; i < g_sw; i++) if (nx) g_n.tipo[sello(i, j) & 4095] = (uint8_t)((v == 6 || v == 8) && g_sw == 2 ? v + i : v); g_n.tipo[0] = 0; tipos_escribe(); return 1; }
    case A_MTAM: { char t[24]; t[0] = 0; num(t, sizeof t, g_n.w); cat(t, "x", sizeof t); num(t, sizeof t, g_n.h); dlg_abre(D_TAM, "Lo que mide el nivel", "Ancho por alto, en casillas. La pantalla son 20x14. Crece por la derecha y por arriba.", "Cambiarlo", t, 0); return 1; }
    case A_ZONA: return zona_accion(v);                                 /* SOMA_1427_NEOGEO_ZONAS */
    case A_MEDITA: if (g_osel >= 0 && g_osel < g_n.no) { char r[96]; ruta_de(r, sizeof r, "personajes", g_n.o[g_osel].q); (void)elige_ruta(r, PE_ANIM, 0); } return 1;
    default: return 0;
    }
}
