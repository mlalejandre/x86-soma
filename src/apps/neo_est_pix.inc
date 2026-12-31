/* SOMA_1413_NEOGEO_DIBUJO: el editor de dibujos (incluido en neo_est.c): punto a punto, con los colores que tiene la consola (32 tonos de rojo, de verde
 * y de azul) y los cuadros de cada personaje. Se trabaja sobre una copia (g_px); al acabar cada trazo se guarda el PNG, con su deshacer */
enum { HP_LAPIZ, HP_GOMA, HP_CUBO, HP_CUENTA, HP_LINEA, HP_RECT, HP_SELEC, HP_MANO, HP_N };
static uint32_t *g_px, *g_px0; static int g_pw, g_ph; static char g_pruta[96]; static uint32_t g_pver;   /* g_px0: como estaba al empezar el trazo (lineas y rectangulos) */
static int g_hp, g_grosor = 1, g_simetria, g_cebolla = 1, g_pz, g_pcx, g_pcy, g_ptraz, g_ppx, g_ppy, g_pqx, g_pqy, g_ptocado, g_pzauto = 1;
static uint32_t g_color = 0xFF000000u; static uint32_t g_pal[96]; static int g_npal, g_ncol, g_paldesp, g_npaletas; /* SOMA_1425_NEOGEO_CAJAS: g_npaletas, las paletas que le hacen falta con mas de 15 colores (0: no caben) */
static struct rc g_rlien;                                                 /* donde se pinta */
static int g_ssi, g_sel0x, g_sel0y, g_sel1x, g_sel1y;                      /* lo elegido (dentro del cuadro) */
static uint32_t *g_porta; static int g_porw, g_porh;                       /* lo copiado */
static uint32_t *g_flota; static int g_flw, g_flh, g_flx, g_fly;           /* lo que se esta moviendo */
static int g_pcur, g_pcurx, g_pcury;
static int c5(int v) { return (v * 31 + 127) / 255; }
static uint32_t de5(int r, int g, int b) { return 0xFF000000u | (uint32_t)(r * 255 / 31) << 16 | (uint32_t)(g * 255 / 31) << 8 | (uint32_t)(b * 255 / 31); }
static struct persj *pix_pers(void) { return g_sel.tipo == N_PERS ? pers_lee(g_sel.n) : 0; }
static void pix_ruta(char *o, uint32_t cap) { struct persj *p = pix_pers(); cpy(o, g_sel.tipo == N_PERS ? (p ? p->img : "") : g_sel.ruta, cap); }
/* SOMA_1425_NEOGEO_CAJAS: las paletas que le hacen falta a un dibujo de mas de 15 colores, repartidas como lo hace el montaje (ndat_casillas, que en x86_64 corre
 * fuera del nucleo): cada casilla de 16x16, de la que mas colores tiene a la que menos, a la paleta en la que menos haya que anadir. 0: no caben en 8, o una casilla pasa de 15 */
static int pix_paletas(void)
{
    if ((g_pw & 15) || (g_ph & 15) || g_pw > 1024 || g_ph > 1024) return 0;
    int tw_ = g_pw / 16, nt = tw_ * (g_ph / 16), np = 0, mal = 0; if (nt < 1 || nt > 4096) return 0;
    uint32_t (*tc)[15] = (uint32_t (*)[15])kmalloc((uint32_t)nt * 60u); uint8_t *nc = (uint8_t *)kmalloc((uint32_t)nt); static uint32_t pal[16][15]; int pn[16];
    if (!tc || !nc) { if (tc) kfree(tc); if (nc) kfree(nc); return 0; }
    for (int t = 0; t < nt && !mal; t++) { int k = 0, x0 = t % tw_ * 16, y0 = t / tw_ * 16; for (int y = y0; y < y0 + 16 && !mal; y++) for (int x = x0; x < x0 + 16; x++) { uint32_t p = g_px[y * g_pw + x]; if (!p) continue; int j = 0; while (j < k && tc[t][j] != p) j++; if (j == k) { if (k == 15) { mal = 1; break; } tc[t][k++] = p; } } nc[t] = (uint8_t)k; }
    for (int k = 15; k >= 1 && !mal; k--) for (int t = 0; t < nt && !mal; t++) if (nc[t] == k) {
        int mejor = -1, menos = 99; for (int p = 0; p < np; p++) { int f = 0; for (int j = 0; j < k; j++) { int q = 0; while (q < pn[p] && pal[p][q] != tc[t][j]) q++; f += q == pn[p]; } if (pn[p] + f <= 15 && f < menos) { menos = f; mejor = p; } }
        if (mejor < 0) { if (np >= 16) { mal = 1; break; } mejor = np; pn[np++] = 0; }
        for (int j = 0; j < k; j++) { int q = 0; while (q < pn[mejor] && pal[mejor][q] != tc[t][j]) q++; if (q == pn[mejor]) pal[mejor][pn[mejor]++] = tc[t][j]; }
    }
    kfree(tc); kfree(nc); return mal || np > 8 ? 0 : np < 1 ? 1 : np;
}
static void pix_colores(void)
{
    if (g_desm) {                                                         /* SOMA_1434_NEOGEO_DESMONTADO: la figura, sus paletas; una hoja, los quince grises */
        if (fig_es(g_pruta)) g_npal = fig_colores(g_pal, 96); else for (g_npal = 0; g_npal < 15; g_npal++) g_pal[g_npal] = gris_de(g_npal + 1);
        g_ncol = g_npal > 15 ? 15 : g_npal; g_npaletas = 1; return;
    }
    static uint32_t c[512]; int n = 0; for (int i = 0; i < g_pw * g_ph; i++) { uint32_t p = g_px[i]; if (!p) continue; if (i && g_px[i - 1] == p) continue; int k = 0; while (k < n && c[k] != p) k++; if (k == n && n < 512) c[n++] = p; }
    g_ncol = n; int m = 0; for (int i = 0; i < g_npal; i++) { int hay = 0; for (int k = 0; k < n; k++) hay |= c[k] == g_pal[i]; if (hay || g_pal[i] == g_color) g_pal[m++] = g_pal[i]; } g_npal = m;   /* los que ya estaban, en su sitio */
    for (int k = 0; k < n && g_npal < 96; k++) { int hay = 0; for (int i = 0; i < g_npal; i++) hay |= g_pal[i] == c[k]; if (!hay) g_pal[g_npal++] = c[k]; }
    g_npaletas = n > 15 ? pix_paletas() : 1;                              /* SOMA_1425_NEOGEO_CAJAS: como lo repartira el montaje */
}
static int pix_lee(void)                                                  /* 1 si g_px tiene el dibujo elegido */
{
    char r[96]; pix_ruta(r, sizeof r); struct img *m = r[0] ? im(r) : 0; if (!m) { g_pruta[0] = 0; return 0; }
    if (igual(r, g_pruta) && g_pver == m->ver && g_px) return 1;
    int otra = !igual(r, g_pruta) || m->w != g_pw || m->h != g_ph || g_fig_otra; g_fig_otra = 0; if (g_px) kfree(g_px); if (g_px0) kfree(g_px0);
    g_px = (uint32_t *)kmalloc((uint32_t)(m->w * m->h) * 4u); g_px0 = (uint32_t *)kmalloc((uint32_t)(m->w * m->h) * 4u); if (!g_px || !g_px0) { if (g_px) kfree(g_px); if (g_px0) kfree(g_px0); g_px = g_px0 = 0; g_pruta[0] = 0; return 0; }
    memcpy(g_px, m->px, (uint32_t)(m->w * m->h) * 4u); g_pw = m->w; g_ph = m->h; g_pver = m->ver; g_ptraz = 0; if (!igual(r, g_pruta)) { g_npal = 0; g_ssi = 0; g_cuadro = 0; } cpy(g_pruta, r, sizeof g_pruta); if (otra) g_pzauto = 1;
    pix_colores(); if (g_npal && otra) g_color = g_pal[0];
    return 1;
}
/* la parte que se edita: el cuadro del personaje, o todo */
static void pix_vista(int *x, int *y, int *w, int *h) { struct persj *p = pix_pers(); *x = *y = 0; *w = g_pw; *h = g_ph; if (p && p->fw <= g_pw && p->fh <= g_ph) { int nx = g_pw / p->fw, n = nx * (g_ph / p->fh); if (g_cuadro >= n) g_cuadro = n - 1; if (g_cuadro < 0) g_cuadro = 0; *x = g_cuadro % nx * p->fw; *y = g_cuadro / nx * p->fh; *w = p->fw; *h = p->fh; } }
static int pix_cuadros(void) { struct persj *p = pix_pers(); return p && p->fw <= g_pw && p->fh <= g_ph ? (g_pw / p->fw) * (g_ph / p->fh) : 1; }
static void pix_guarda(uint32_t etq) { char r[96]; cpy(r, g_pruta, sizeof r); im_guarda(r, g_px, g_pw, g_ph, etq); struct img *m = im(r); if (m) g_pver = m->ver; pix_colores(); g_ver++; }

/* ---------------------------------------------------------------- pintar */
static void pt1(int x, int y, uint32_t c) { int vx, vy, vw, vh; pix_vista(&vx, &vy, &vw, &vh); if (x < 0 || y < 0 || x >= vw || y >= vh) return; if (g_ssi && (x < g_sel0x || y < g_sel0y || x > g_sel1x || y > g_sel1y)) return; uint32_t *p = &g_px[(vy + y) * g_pw + vx + x]; if (*p != c) { *p = c; g_ptocado = 1; } }
static void punto(int x, int y, uint32_t c)
{
    int vx, vy, vw, vh; pix_vista(&vx, &vy, &vw, &vh); int g = g_grosor, o = (g - 1) / 2; for (int j = 0; j < g; j++) for (int i = 0; i < g; i++) { if (g > 2 && (i == 0 || i == g - 1) && (j == 0 || j == g - 1)) continue; int a = x - o + i, b = y - o + j; pt1(a, b, c); if (g_simetria) pt1(vw - 1 - a, b, c); }
}
static void raya(int x0, int y0, int x1, int y1, uint32_t c) { int dx = x1 - x0, dy = y1 - y0, ax = dx < 0 ? -dx : dx, ay = dy < 0 ? -dy : dy, sx = dx < 0 ? -1 : 1, sy = dy < 0 ? -1 : 1, e = ax - ay; for (int k = 0; k < 20000; k++) { punto(x0, y0, c); if (x0 == x1 && y0 == y1) break; int e2 = 2 * e; if (e2 > -ay) { e -= ay; x0 += sx; } if (e2 < ax) { e += ax; y0 += sy; } } }
static uint32_t lee1(int x, int y) { int vx, vy, vw, vh; pix_vista(&vx, &vy, &vw, &vh); return x < 0 || y < 0 || x >= vw || y >= vh ? 0 : g_px[(vy + y) * g_pw + vx + x]; }
static void cubo(int x, int y, uint32_t c)
{
    int vx, vy, vw, vh; pix_vista(&vx, &vy, &vw, &vh); if (x < 0 || y < 0 || x >= vw || y >= vh) return; uint32_t de = lee1(x, y); if (de == c) return;
    int32_t *p = (int32_t *)kmalloc((uint32_t)(vw * vh) * 4u + 16u); if (!p) return;
    int n = 0; p[n++] = y * vw + x; pt1(x, y, c); while (n) { int q = p[--n], cx = q % vw, cy = q / vw; static const int8_t D[4][2] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } }; for (int i = 0; i < 4; i++) { int a = cx + D[i][0], b = cy + D[i][1]; if (a < 0 || b < 0 || a >= vw || b >= vh || lee1(a, b) != de) continue; int t = g_ptocado; g_ptocado = 0; pt1(a, b, c); if (g_ptocado) p[n++] = b * vw + a; g_ptocado |= t; } }
    kfree(p);
}
/* el rectangulo elegido, o el cuadro entero */
static void pix_zona(int *x, int *y, int *w, int *h) { int vx, vy, vw, vh; pix_vista(&vx, &vy, &vw, &vh); if (g_ssi) { *x = g_sel0x; *y = g_sel0y; *w = g_sel1x - g_sel0x + 1; *h = g_sel1y - g_sel0y + 1; } else { *x = *y = 0; *w = vw; *h = vh; } }
static uint32_t *pix_saca(int x, int y, int w, int h) { uint32_t *o = (uint32_t *)kmalloc((uint32_t)(w * h) * 4u); if (o) for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) o[j * w + i] = lee1(x + i, y + j); return o; }
static void pix_pega(const uint32_t *p, int w, int h, int x, int y, int todo) { int s = g_ssi; g_ssi = 0; for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) if (todo || p[j * w + i]) pt1(x + i, y + j, p[j * w + i]); g_ssi = s; }
static void flota_suelta(void) { if (!g_flota) return; pix_pega(g_flota, g_flw, g_flh, g_flx, g_fly, 0); kfree(g_flota); g_flota = 0; g_ssi = 0; pix_guarda(0); }
/* los personajes que usan esa imagen (el heroe y su vida, por ejemplo): lo que cambia en la hoja, en todos. dx, dy: lo que se corren las cajas */
static int usan(const char *img, char (*o)[32]) { int n = 0; for (int i = 0; i < g_lpe.k; i++) { struct persj *p = pers_lee(g_lpe.n[i]); if (p && igual(p->img, img) && n < 64) cpy(o[n++], g_lpe.n[i], 32); } return n; }
static char g_usan[64][32];
enum { OP_ESPH, OP_ESPV, OP_GIRA, OP_BORRA, OP_COPIA, OP_PEGA, OP_FONDO, OP_15, OP_TAM, OP_NUEVO, OP_DUP, OP_QUITA, OP_TRAE, OP_SIM, OP_CEB, OP_GROSOR, OP_TODO };
static void pix_opera(int o)
{
    if (!pix_lee()) return;
    int x, y, w, h; if (g_flota && o != OP_SIM && o != OP_CEB && o != OP_GROSOR) flota_suelta();
    pix_zona(&x, &y, &w, &h); uint32_t *p;
    switch (o) {
    case OP_ESPH: case OP_ESPV: case OP_GIRA: {
        if (o == OP_GIRA && w != h) { avisa_("Para girar, elige un cuadrado.", "", 1); return; }
        p = pix_saca(x, y, w, h); uint32_t *q = p ? (uint32_t *)kmalloc((uint32_t)(w * h) * 4u) : 0; if (q) { for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) q[j * w + i] = o == OP_ESPH ? p[j * w + w - 1 - i] : o == OP_ESPV ? p[(h - 1 - j) * w + i] : p[(w - 1 - i) * w + j]; pix_pega(q, w, h, x, y, 1); kfree(q); } if (p) kfree(p); pix_guarda(0); break; }
    case OP_BORRA: for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) pt1(x + i, y + j, 0); pix_guarda(0); break;
    case OP_COPIA: p = pix_saca(x, y, w, h); if (p) { if (g_porta) kfree(g_porta); g_porta = p; g_porw = w; g_porh = h; avisa("Copiado."); } break;
    case OP_PEGA: if (!g_porta) { avisa_("No hay nada copiado.", "", 1); return; } g_flota = (uint32_t *)kmalloc((uint32_t)(g_porw * g_porh) * 4u); if (g_flota) { memcpy(g_flota, g_porta, (uint32_t)(g_porw * g_porh) * 4u); g_flw = g_porw; g_flh = g_porh; g_flx = g_ssi ? g_sel0x : 0; g_fly = g_ssi ? g_sel0y : 0; g_ssi = 0; g_hp = HP_SELEC; avisa("Arr\303\241stralo a su sitio y pulsa fuera, o Intro."); } break;
    case OP_FONDO: { uint32_t c = g_px[0]; if (!c) { avisa("El fondo ya es transparente."); return; } int n = 0; for (int i = 0; i < g_pw * g_ph; i++) if (g_px[i] == c) { g_px[i] = 0; n++; } (void)n; pix_guarda(0); avisa("El color de la esquina es ahora transparente."); break; }
    case OP_15: {                                                         /* junta los dos colores mas parecidos hasta que queden 15 */
        if (g_ncol <= 15) { avisa("Ya cabe en 15 colores."); return; }
        /* primero, a los 32 tonos de la consola */
        for (int i = 0; i < g_pw * g_ph; i++) if (g_px[i]) { uint32_t v = g_px[i]; int k = (int)(v >> 16 & 255), m = (int)(v >> 8 & 255), b = (int)(v & 255); g_px[i] = de5(c5(k), c5(m), c5(b)); }
        static struct { uint32_t c, n, a; } T[1024]; int n = 0; for (int i = 0; i < g_pw * g_ph; i++) if (g_px[i]) { int k = 0; while (k < n && T[k].c != g_px[i]) k++; if (k == n) { if (n == 1024) { k = 0; g_px[i] = T[0].c; } else { T[n].c = g_px[i]; T[n].n = 0; T[n++].a = g_px[i]; } } T[k].n++; }
        int viv = n; while (viv > 15) { int a = -1, b = -1; uint64_t mj = ~0ull; for (int i = 0; i < n; i++) if (T[i].n) for (int j = i + 1; j < n; j++) if (T[j].n) { int r = (int)(T[i].c >> 16 & 255) - (int)(T[j].c >> 16 & 255), g = (int)(T[i].c >> 8 & 255) - (int)(T[j].c >> 8 & 255), z = (int)(T[i].c & 255) - (int)(T[j].c & 255); uint64_t d = (uint64_t)(3 * r * r + 6 * g * g + z * z) * (T[i].n < T[j].n ? T[i].n : T[j].n); if (d < mj) { mj = d; a = i; b = j; } } if (a < 0) break; if (T[a].n < T[b].n) { int q = a; a = b; b = q; } T[a].n += T[b].n; T[b].n = 0; for (int i = 0; i < n; i++) if (T[i].a == T[b].c) T[i].a = T[a].c; viv--; }
        for (int i = 0; i < g_pw * g_ph; i++) if (g_px[i]) for (int k = 0; k < n; k++) if (T[k].c == g_px[i]) { g_px[i] = T[k].a; break; }
        g_npal = 0; pix_guarda(0); avisa("Reducido a 15 colores."); break; }
    case OP_SIM: g_simetria = !g_simetria; break;
    case OP_CEB: g_cebolla = !g_cebolla; break;
    case OP_GROSOR: g_grosor = g_grosor == 1 ? 2 : g_grosor == 2 ? 4 : 1; break;
    case OP_TODO: g_ssi = 0; break;
    case OP_TAM: if (g_desm) { avisa_("Las casillas del cartucho no cambian de sitio ni de tama\303\261o.", "", 1); return; } { struct persj *q = pix_pers(); char t[24]; t[0] = 0; num(t, sizeof t, q ? q->fw : g_pw); cat(t, "x", sizeof t); num(t, sizeof t, q ? q->fh : g_ph); dlg_abre(D_PTAM, q ? "Lo que mide cada dibujo" : "Lo que mide la imagen", q ? "Ancho por alto, de 16 en 16 (hasta 256). Lo dibujado se queda abajo y en el centro." : "Ancho por alto, en puntos. Las hojas de casillas, de 16 en 16.", "Cambiarlo", t, 0); break; }
    case OP_NUEVO: case OP_DUP: case OP_QUITA: {                          /* los cuadros del personaje: se rehace la hoja, de 16 en 16 por fila, y se arreglan las animaciones */
        struct persj *q = pix_pers(); int n = pix_cuadros(); if (!q || (o == OP_QUITA && n < 2) || (o != OP_QUITA && n >= 255)) return;
        int fw = q->fw, fh = q->fh, nx = g_pw / fw, m = o == OP_QUITA ? n - 1 : n + 1, cx = m < 16 ? m : 16, cy = (m + cx - 1) / cx, k = g_cuadro; uint32_t *z = (uint32_t *)kmalloc((uint32_t)(cx * fw * cy * fh) * 4u); if (!z) return; memset(z, 0, (uint32_t)(cx * fw * cy * fh) * 4u);
        for (int i = 0; i < m; i++) { int s = o == OP_QUITA ? (i < k ? i : i + 1) : i <= k ? i : i - 1; if (o == OP_NUEVO && i == k + 1) continue; for (int a = 0; a < fh; a++) memcpy(z + (i / cx * fh + a) * cx * fw + i % cx * fw, g_px + (s / nx * fh + a) * g_pw + s % nx * fw, (uint32_t)fw * 4u); }
        int nu = usan(g_pruta, g_usan); im_guarda(g_pruta, z, cx * fw, cy * fh, 0); kfree(z);
        for (int u = 0; u < nu; u++) { char r[96]; ruta_de(r, sizeof r, "personajes", g_usan[u]); struct persj *pu = pers_lee(g_usan[u]); if (!pu) continue; struct persj c = *pu;
        for (int a = 0; a < 8; a++) if (c.np[a]) { int cam = 0, j = 0; for (int i = 0; i < c.np[a]; i++) { int d = c.p[a][i].d; if (o == OP_QUITA && d == k) { cam = 1; continue; } if (o == OP_QUITA ? d > k : d > k) { d += o == OP_QUITA ? -1 : 1; cam = 1; } c.p[a][j].t = c.p[a][i].t; c.p[a][j++].d = (uint8_t)d; } c.np[a] = j; if (cam) anim_escribe(r, &c, a); } }
        g_cuadro = o == OP_QUITA ? (k > 0 ? k - 1 : 0) : k + 1; (void)pix_lee(); break; }
    case OP_TRAE: selector_abre(&g_selc, SEL_ABRIR, "Traer un dibujo", 0, 0, "png,bmp,gif,jpg,jpeg"); g_selq = SQ_DIBUJO; break;
    default: break;
    }
    g_ver++;
}
static void pix_tam(int w, int h)
{
    struct persj *q = pix_pers(); if (!pix_lee()) return;
    if (!q) {
        if (w < 8 || h < 8 || w > 4096 || h > 4096 || (int64_t)w * h > 4 << 20) { avisa_("De 8x8 a 4096x1024.", "", 1); return; }
        uint32_t *z = (uint32_t *)kmalloc((uint32_t)(w * h) * 4u); if (!z) return; for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) z[y * w + x] = x < g_pw && y < g_ph ? g_px[y * g_pw + x] : 0; im_guarda(g_pruta, z, w, h, 0); kfree(z); return;
    }
    if (w < 16 || h < 16 || w > 256 || h > 256 || (w & 15) || (h & 15)) { avisa_("De 16 en 16, y hasta 256: por ejemplo, 48x32.", "", 1); return; }
    int n = pix_cuadros(), nx = g_pw / q->fw, cx = n < 16 ? n : 16, cy = (n + cx - 1) / cx, dx = (w - q->fw) / 2, dy = h - q->fh, fw = q->fw, fh = q->fh; uint32_t *z = (uint32_t *)kmalloc((uint32_t)(cx * w * cy * h) * 4u); if (!z) return; memset(z, 0, (uint32_t)(cx * w * cy * h) * 4u);
    for (int i = 0; i < n; i++) for (int y = 0; y < fh; y++) for (int x = 0; x < fw; x++) { int a = x + dx, b = y + dy; if (a >= 0 && b >= 0 && a < w && b < h) z[(i / cx * h + b) * cx * w + i % cx * w + a] = g_px[(i / nx * fh + y) * g_pw + i % nx * fw + x]; }
    int nu = usan(g_pruta, g_usan); char t[40]; im_guarda(g_pruta, z, cx * w, cy * h, 0); kfree(z); t[0] = 0; num(t, sizeof t, w); cat(t, "x", sizeof t); num(t, sizeof t, h); 
    for (int u = 0; u < nu; u++) { char r[96]; ruta_de(r, sizeof r, "personajes", g_usan[u]); struct persj *pu = pers_lee(g_usan[u]); if (!pu) continue; struct persj c = *pu; dt_pon(r, "cuadro", t); if (c.hayc) { c.c[0] += dx; c.c[1] += dy; caja_escribe(r, "cuerpo", c.c); } if (c.hayg) { c.g[0] += dx; c.g[1] += dy; caja_escribe(r, "golpe", c.g); } }
}

/* ---------------------------------------------------------------- lo que se ve */
static int px_x(int mx) { int q = mx - g_rlien.x - g_pcx; return q >= 0 ? q / g_pz : -1 - (-q - 1) / g_pz; }
static int px_y(int my) { int q = my - g_rlien.y - g_pcy; return q >= 0 ? q / g_pz : -1 - (-q - 1) / g_pz; }
static void rect_c(int x, int y, int w, int h, uint32_t c) { int t = fb_tema_puesto(); fb_tema_pon(0); rect(x, y, w, h, c & 0xFFFFFFu); fb_tema_pon(t); }   /* un color del dibujo: el mismo en el tema claro */
static void pbot(int *x, int y, int ic, int on, int a, int v, const char *ay) { *x += boton(*x, y, 32, 32, ic, 0, on, a, v, ay) + 4; }
static void pinta_dibujo(int x, int y, int w, int h)
{
    if (!pix_lee()) { damero(x, y, w, h, 16); txcen(x, y, w, h, "No encuentro ese dibujo, o no es un PNG", 15, K_ERR, 0); return; }
    struct persj *p = pix_pers(); int by = y + 2, xx = x, dw = 196, th = p ? 92 : 0; static const uint8_t IC[HP_N] = { I_LAPIZ, I_GOMA, I_CUBO, I_CUENTA, I_LINEA, I_RECT, I_SELEC, I_MANO };
    static const char *const AY[HP_N] = { "L\303\241piz (B). El bot\303\263n derecho coge el color", "Goma (E)", "Rellenar (G)", "Coger un color (I)", "L\303\255nea (L)", "Rect\303\241ngulo (R)", "Elegir un trozo (M): moverlo, copiarlo o darle la vuelta", "Mover la vista (H)" };
    for (int i = 0; i < HP_N; i++) pbot(&xx, by, IC[i], g_hp == i ? 2 : 0, A_HPIX, i, AY[i]);
    xx += 6; { char t[8]; t[0] = 0; num(t, sizeof t, g_grosor); (void)boton(xx, by, 32, 32, 0, t, 0, A_PIX, OP_GROSOR, "El grosor del l\303\241piz: 1, 2 o 4 puntos"); xx += 36; } (void)boton(xx, by, 32, 32, I_SIM, 0, g_simetria, A_PIX, OP_SIM, "Dibujar en los dos lados a la vez"); xx += 36; if (p) { (void)boton(xx, by, 32, 32, I_CAPAS, 0, g_cebolla, A_PIX, OP_CEB, "Ver debajo el dibujo anterior, transparente"); xx += 42; }
    if (xx + 36 * 4 < x + w) { (void)boton(xx, by, 32, 32, I_ESPH, 0, 0, A_PIX, OP_ESPH, "Darle la vuelta de lado"); xx += 36; (void)boton(xx, by, 32, 32, I_ESPV, 0, 0, A_PIX, OP_ESPV, "Ponerlo cabeza abajo"); xx += 36; pbot(&xx, by, I_REINI, 0, A_PIX, OP_GIRA, "Girarlo un cuarto de vuelta"); pbot(&xx, by, I_BORRA, 0, A_PIX, OP_BORRA, "Vaciarlo (Supr)"); }
    int cy = y + 40, ch = h - 40 - th - (th ? 6 : 0), cw = w - dw - 10; g_rlien.x = x; g_rlien.y = cy; g_rlien.w = cw; g_rlien.h = ch; g_red = g_rlien; int vx, vy, vw, vh; pix_vista(&vx, &vy, &vw, &vh); if (cw < 40 || ch < 40) return;
    if (g_pzauto) { g_pzauto = 0; int a = (cw - 24) / vw, b = (ch - 24) / vh; g_pz = a < b ? a : b; if (g_pz < 1) g_pz = 1; if (g_pz > 32) g_pz = 32; g_pcx = (cw - vw * g_pz) / 2; g_pcy = (ch - vh * g_pz) / 2; }
    { int lx = cw - vw * g_pz, ly = ch - vh * g_pz; if (lx >= 0) g_pcx = lx / 2; else { if (g_pcx > 20) g_pcx = 20; if (g_pcx < lx - 20) g_pcx = lx - 20; } if (ly >= 0) g_pcy = ly / 2; else { if (g_pcy > 20) g_pcy = 20; if (g_pcy < ly - 20) g_pcy = ly - 20; } }
    corta(x, cy, cw, ch); rect(x, cy, cw, ch, 0x000B101Au); int ox = x + g_pcx, oy = cy + g_pcy, z = g_pz; damero(ox, oy, vw * z, vh * z, z >= 4 ? z * 2 : 8);
    if (p && g_cebolla && g_cuadro > 0) { int nx = g_pw / p->fw, a = (g_cuadro - 1) % nx * p->fw, b = (g_cuadro - 1) / nx * p->fh; uint32_t *t = (uint32_t *)kmalloc((uint32_t)(vw * vh) * 4u); if (t) { for (int j = 0; j < vh; j++) for (int i = 0; i < vw; i++) { uint32_t q = g_px[(b + j) * g_pw + a + i]; t[j * vw + i] = q ? (q & 0xFFFFFFu) | 0x48000000u : 0; } pinta_px(t, vw, vh, 0, 0, vw, vh, ox, oy, vw * z, vh * z, 0); kfree(t); } }
    pinta_px(g_px, g_pw, g_ph, vx, vy, vw, vh, ox, oy, vw * z, vh * z, 0);
    if (g_flota) { pinta_px(g_flota, g_flw, g_flh, 0, 0, g_flw, g_flh, ox + g_flx * z, oy + g_fly * z, g_flw * z, g_flh * z, 0); borde(ox + g_flx * z - 1, oy + g_fly * z - 1, g_flw * z + 2, g_flh * z + 2, 0, K_ACC); }
    if (z >= 8) { for (int i = 0; i <= vw; i++) fb_fill_rect_alpha(ox + i * z, oy, 1, vh * z, i % 8 ? 0x14FFFFFFu : 0x38FFFFFFu); for (int j = 0; j <= vh; j++) fb_fill_rect_alpha(ox, oy + j * z, vw * z, 1, j % 8 ? 0x14FFFFFFu : 0x38FFFFFFu); }
    for (int i = 16; z >= 2 && i < vw; i += 16) fb_fill_rect_alpha(ox + i * z, oy, 1, vh * z, 0x6038BDF8u);
    for (int j = 16; z >= 2 && j < vh; j += 16) fb_fill_rect_alpha(ox, oy + j * z, vw * z, 1, 0x6038BDF8u);
    if (g_ssi) { borde(ox + g_sel0x * z - 1, oy + g_sel0y * z - 1, (g_sel1x - g_sel0x + 1) * z + 2, (g_sel1y - g_sel0y + 1) * z + 2, 0, K_ACC); borde(ox + g_sel0x * z - 2, oy + g_sel0y * z - 2, (g_sel1x - g_sel0x + 1) * z + 4, (g_sel1y - g_sel0y + 1) * z + 4, 0, 0x00000000u); }
    int hx = -1, hy = -1; if (g_pcur) { hx = g_pcurx; hy = g_pcury; } else if (en(&g_rlien, g_mx, g_my)) { hx = px_x(g_mx); hy = px_y(g_my); }
    if (hx >= 0 && hy >= 0 && hx < vw && hy < vh && !g_flota) { if (g_hp == HP_LAPIZ && !g_ptraz) rect_c(ox + hx * z, oy + hy * z, z, z, g_color); int o = (g_grosor - 1) / 2, g = g_hp == HP_LAPIZ || g_hp == HP_GOMA || g_hp == HP_LINEA ? g_grosor : 1; if (g_hp != HP_MANO) { borde(ox + (hx - o) * z, oy + (hy - o) * z, g * z, g * z, 0, 0x00FFFFFFu); if (g_pcur) borde(ox + hx * z - 2, oy + hy * z - 2, z + 4, z + 4, 0, K_AZUL); } char t[40]; t[0] = 0; num(t, sizeof t, hx); cat(t, ", ", sizeof t); num(t, sizeof t, hy); fb_fill_rrect_aa(x + 8, cy + ch - 24, tw(t, 11, 0) + 14, 18, 5, 0xB0101624u); tx(x + 15, cy + ch - 24, 18, t, 11, K_TXT, 0); }
    corta_no(); if (g_hp == HP_SELEC && ch > 100) { int bx = x + cw - 10; if (g_porta) { bx -= 70; (void)boton(bx, cy + ch - 36, 70, 28, 0, "Pegar", 0, A_PIX, OP_PEGA, "Pegar lo copiado (Ctrl+V)"); bx -= 6; } if (g_ssi) { bx -= 74; (void)boton(bx, cy + ch - 36, 74, 28, 0, "Copiar", 0, A_PIX, OP_COPIA, "Copiar lo elegido (Ctrl+C)"); } }
    /* los colores */
    int rx = x + w - dw, ry = cy; rr(rx, ry, dw, ch, 10, K_PANEL); damero(rx + 12, ry + 12, 44, 44, 8); rect_c(rx + 12, ry + 12, 44, 44, g_color); borde(rx + 11, ry + 11, 46, 46, 3, K_LINE); { char t[40]; t[0] = 0; num(t, sizeof t, g_ncol); int var = p && g_ncol > 15 && g_npaletas > 1; if (var) { cat(t, " colores, ", sizeof t); num(t, sizeof t, g_npaletas); cat(t, " paletas", sizeof t); } else cat(t, p ? " de 15 colores" : " colores", sizeof t); tx(rx + 66, ry + 12, 20, t, 12, p && g_ncol > 15 ? var ? K_ACC : K_ERR : K_DIM, 0); if (p && g_ncol > 15) { (void)boton(rx + 66, ry + 32, dw - 78, 24, 0, "Dejar 15", 0, A_PIX, OP_15, var ? "Con m\303\241s de 15 colores usa una paleta por casilla de 16x16. Esto junta los m\303\241s parecidos para que le baste una" : "Hay casillas de 16x16 con m\303\241s de 15 colores, o hacen falta m\303\241s de 8 paletas. Esto junta los m\303\241s parecidos"); } else txc(rx + 66, ry + 34, dw - 74, 20, p ? "por personaje" : "15 por casilla", 11, K_DIM, 0); }
    static const char *const RGB[] = { "Rojo", "Verde", "Azul" }; static const uint32_t RK[] = { 0x00F87171u, 0x0034D399u, 0x0060A5FAu }; int v[3] = { c5((int)(g_color >> 16 & 255)), c5((int)(g_color >> 8 & 255)), c5((int)(g_color & 255)) };
    for (int i = 0; i < 3; i++) { int yy = ry + 66 + i * 26, bx = rx + 56, bw = dw - 92; tx(rx + 12, yy, 20, RGB[i], 11, K_DIM, 0); rr(bx, yy + 8, bw, 5, 2, K_CAJA2); int q = v[i] * bw / 31; rr(bx, yy + 8, q < 4 ? 4 : q, 5, 2, RK[i]); rr(bx + q - 6, yy + 4, 12, 12, 6, RK[i]); char t[8]; t[0] = 0; num(t, sizeof t, v[i]); tx(rx + dw - 26, yy, 20, t, 12, K_TXT, 0); zona(bx - 6, yy, bw + 12, 22, A_PRGB, i); if (bajo(A_PRGB, i)) g_ayuda = "Cambia este color en todo el dibujo"; g_rgbx = bx; g_rgbw = bw; }
    int py = ry + 150, s = 26, nc = (dw - 24 + 4) / (s + 4); tx(rx + 12, py - 4, 18, "Colores", 11, K_DIM, 0); (void)boton(rx + dw - 38, py - 8, 26, 24, I_MAS, 0, 0, A_PCOLOR, -1, "Otro color, a partir de este"); py += 20; int ph = ry + ch - py - 78; if (ph < s) ph = s;
    corta(rx, py, dw, ph); for (int i = 0; i < g_npal; i++) { int a = rx + 12 + i % nc * (s + 4), b = py + i / nc * (s + 4) - g_paldesp; if (b > py + ph) break; rect_c(a, b, s, s, g_pal[i]); borde(a, b, s, s, 2, K_LINE); if (g_pal[i] == g_color) { borde(a - 1, b - 1, s + 2, s + 2, 2, 0x00FFFFFFu); borde(a - 2, b - 2, s + 4, s + 4, 3, K_ACC); } zona(a, b, s, s, A_PCOLOR, i); } corta_no();
    { int yy = ry + ch - 72; (void)boton(rx + 12, yy, dw - 24, 28, 0, "Quitar el fondo", 0, A_PIX, OP_FONDO, "Hace transparente el color de la esquina de arriba"); yy += 34; char t[24]; t[0] = 0; num(t, sizeof t, vw); cat(t, "x", sizeof t); num(t, sizeof t, vh); (void)boton(rx + 12, yy, (dw - 30) / 2, 28, 0, t, 0, A_PIX, OP_TAM, "Lo que mide"); (void)boton(rx + 18 + (dw - 30) / 2, yy, (dw - 30) / 2, 28, 0, "Traer...", 0, A_PIX, OP_TRAE, "Traer un PNG, GIF, BMP o JPEG de tus carpetas"); }
    if (p) {                                                              /* los cuadros */
        int ty = y + h - th, n = pix_cuadros(), sw = 64; rr(x, ty, w, th, 10, K_PANEL); g_rtira.x = x + 8; g_rtira.y = ty + 6; g_rtira.w = w - 150; g_rtira.h = th - 12; int max = n * (sw + 6) - g_rtira.w; if (g_tdesp > max) g_tdesp = max;
        if (g_tdesp < 0) g_tdesp = 0;
        corta(g_rtira.x, g_rtira.y, g_rtira.w, g_rtira.h); int nx = g_pw / p->fw; for (int i = 0; i < n; i++) { int a = x + 8 + i * (sw + 6) - g_tdesp; if (a > x + w || a < x - sw) continue; damero(a, ty + 8, sw, 60, 8); int k = p->fw * 58 > p->fh * sw ? (sw * 1024) / p->fw : 58 * 1024 / p->fh, dw2 = p->fw * k / 1024, dh2 = p->fh * k / 1024; pinta_px(g_px, g_pw, g_ph, i % nx * p->fw, i / nx * p->fh, p->fw, p->fh, a + (sw - dw2) / 2, ty + 8 + (60 - dh2) / 2, dw2, dh2, 0); if (i == g_cuadro) { borde(a, ty + 8, sw, 60, 2, K_ACC); borde(a - 1, ty + 7, sw + 2, 62, 2, K_ACC); } char t[8]; t[0] = 0; num(t, sizeof t, i); txcen(a, ty + 68, sw, 16, t, 11, i == g_cuadro ? K_ACC : K_DIM, 0); zona(a, ty + 6, sw, 78, A_CUADRO, i); } corta_no();
        int bx = x + w - 134; (void)boton(bx, ty + 8, 126, 24, I_MAS, "Vac\303\255o", 0, A_PIX, OP_NUEVO, "Otro dibujo detr\303\241s de este, en blanco"); (void)boton(bx, ty + 35, 126, 24, I_COPIA, "Otro igual", 0, A_PIX, OP_DUP, "Otro dibujo detr\303\241s de este, igual"); (void)boton(bx, ty + 62, 126, 24, I_BORRA, "Quitarlo", n < 2 ? -1 : 0, A_PIX, OP_QUITA, "Quitar este dibujo; las animaciones se arreglan solas");
    } else g_rtira.w = 0;
}

/* ---------------------------------------------------------------- el raton y las teclas */
static void pix_acaba(void)
{
    if (!g_ptraz) return;
    int t = g_ptraz; g_ptraz = 0; if (g_arrastra == -3) g_arrastra = -1;
    if (t == 1 || t == 2) { if (g_ptocado) pix_guarda(0); }
    if (t == 3 && g_sel1x == g_sel0x && g_sel1y == g_sel0y) g_ssi = 0;
    g_ptocado = 0; g_ver++;
}
static void pix_empieza(int x, int y)
{
    g_ptocado = 0; g_ppx = g_pqx = x; g_ppy = g_pqy = y; int vx, vy, vw, vh; pix_vista(&vx, &vy, &vw, &vh);
    if (g_flota) { if (x >= g_flx && y >= g_fly && x < g_flx + g_flw && y < g_fly + g_flh) { g_ptraz = 4; g_arrastra = -3; return; } flota_suelta(); return; }
    switch (g_hp) {
    case HP_LAPIZ: case HP_GOMA: g_ptraz = 1; g_arrastra = -3; punto(x, y, g_hp == HP_GOMA ? 0 : g_color); break;
    case HP_CUBO: cubo(x, y, g_color); if (g_ptocado) pix_guarda(0); break;
    case HP_CUENTA: { uint32_t c = lee1(x, y); if (c) { g_color = c; g_hp = HP_LAPIZ; } break; }
    case HP_LINEA: case HP_RECT: g_ptraz = 2; g_arrastra = -3; memcpy(g_px0, g_px, (uint32_t)(g_pw * g_ph) * 4u); punto(x, y, g_color); break;
    case HP_SELEC:
        if (g_ssi && x >= g_sel0x && x <= g_sel1x && y >= g_sel0y && y <= g_sel1y) { int w = g_sel1x - g_sel0x + 1, h = g_sel1y - g_sel0y + 1; g_flota = pix_saca(g_sel0x, g_sel0y, w, h); if (!g_flota) break; g_flw = w; g_flh = h; g_flx = g_sel0x; g_fly = g_sel0y; if (!keyboard_shift_held()) for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) pt1(g_sel0x + i, g_sel0y + j, 0); g_ssi = 0; g_ptraz = 4; g_arrastra = -3; break; }
        if (x < 0) x = 0;
        if (y < 0) y = 0;
        if (x >= vw) x = vw - 1;
        if (y >= vh) y = vh - 1;
        g_ppx = x; g_ppy = y; g_ssi = 1; g_sel0x = g_sel1x = x; g_sel0y = g_sel1y = y; g_ptraz = 3; g_arrastra = -3; break;
    default: break;
    }
}
static void pix_sigue(int x, int y)
{
    if (g_ptraz == 1) { raya(g_pqx, g_pqy, x, y, g_hp == HP_GOMA ? 0 : g_color); g_pqx = x; g_pqy = y; }
    else if (g_ptraz == 2) { memcpy(g_px, g_px0, (uint32_t)(g_pw * g_ph) * 4u); if (g_hp == HP_LINEA) raya(g_ppx, g_ppy, x, y, g_color); else { raya(g_ppx, g_ppy, x, g_ppy, g_color); raya(x, g_ppy, x, y, g_color); raya(x, y, g_ppx, y, g_color); raya(g_ppx, y, g_ppx, g_ppy, g_color); if (keyboard_shift_held()) for (int j = (y < g_ppy ? y : g_ppy); j <= (y < g_ppy ? g_ppy : y); j++) raya(g_ppx, j, x, j, g_color); } g_ptocado = 1; }
    else if (g_ptraz == 3) { int vx, vy, vw, vh; pix_vista(&vx, &vy, &vw, &vh); if (x < 0) x = 0; if (y < 0) y = 0; if (x >= vw) x = vw - 1; if (y >= vh) y = vh - 1; g_sel0x = x < g_ppx ? x : g_ppx; g_sel1x = x < g_ppx ? g_ppx : x; g_sel0y = y < g_ppy ? y : g_ppy; g_sel1y = y < g_ppy ? g_ppy : y; }
    else if (g_ptraz == 4) { g_flx += x - g_pqx; g_fly += y - g_pqy; g_pqx = x; g_pqy = y; }
}
static int pix_clic(int mx, int my)
{
    if (!g_px || !en(&g_rlien, mx, my)) return 0;
    g_foco_juego = 0; g_pcur = 0; if (g_hp == HP_MANO) { g_ptraz = 5; g_ppx = mx; g_ppy = my; return 1; }
    pix_empieza(px_x(mx), px_y(my)); return 1;
}
static void pix_raton(int mx, int my, int held, int rclick)
{
    if (!g_px) return;
    if (!held) { pix_acaba(); if (en(&g_rlien, mx, my)) g_ver++; }
    if (rclick && en(&g_rlien, mx, my)) { uint32_t c = lee1(px_x(mx), px_y(my)); if (c) { g_color = c; if (g_hp == HP_GOMA) g_hp = HP_LAPIZ; } else g_hp = HP_GOMA; g_ver++; return; }
    if (held && g_ptraz) { if (g_ptraz == 5) { g_pcx += mx - g_ppx; g_pcy += my - g_ppy; g_ppx = mx; g_ppy = my; } else pix_sigue(px_x(mx), px_y(my)); g_ver++; }
}
static void pix_zoom(int d, int mx, int my) { int x = px_x(mx), y = px_y(my), z = g_pz + (d > 0 ? (g_pz >= 8 ? 2 : 1) : g_pz > 8 ? -2 : -1); if (z < 1) z = 1; if (z > 48) z = 48; g_pz = z; g_pcx = mx - g_rlien.x - x * z - z / 2; g_pcy = my - g_rlien.y - y * z - z / 2; }
static int pix_rueda(int wheel, int mx, int my)
{
    if (en(&g_rtira, mx, my)) { g_tdesp -= rueda_px(wheel, 60); return 1; }
    if (!en(&g_rlien, mx, my)) { g_paldesp -= rueda_px(wheel, 30); int nf = (g_npal + 5) / 6 * 30 - 30; if (g_paldesp > nf) g_paldesp = nf; if (g_paldesp < 0) g_paldesp = 0; return 1; }
    int d = rueda_pasos(wheel); if (d) pix_zoom(d, mx, my); return 1;
}
static void pix_color_pon(int i, int v)                                   /* rojo, verde o azul (0-31) del color elegido, en todo el dibujo */
{
    int c[3] = { c5((int)(g_color >> 16 & 255)), c5((int)(g_color >> 8 & 255)), c5((int)(g_color & 255)) }; if (g_desm) { avisa("En un juego desmontado, los colores los pone el programa: elige uno de su paleta."); return; } if (v < 0) v = 0; if (v > 31) v = 31; if (c[i] == v) return; c[i] = v; uint32_t n = de5(c[0], c[1], c[2]), a = g_color; int hay = 0;
    for (int k = 0; k < g_pw * g_ph; k++) if (g_px[k] == a) { g_px[k] = n; hay = 1; }
    for (int k = 0; k < g_npal; k++) if (g_pal[k] == a) g_pal[k] = n;
    g_color = n; if (hay) pix_guarda(0xC01u);
    g_ver++;
}
static int pix_tecla(int c, int ctrl, int shift)
{
    (void)shift; if (!pix_lee()) return 0;
    if (ctrl) { if (c == 1) { int vx, vy, vw, vh; pix_vista(&vx, &vy, &vw, &vh); g_ssi = 1; g_sel0x = g_sel0y = 0; g_sel1x = vw - 1; g_sel1y = vh - 1; g_hp = HP_SELEC; return 1; } return 0; }
    if (g_flota) { if (c == 13 || c == 10 || c == 27) { flota_suelta(); return 1; } if (c == 16 || c == 14 || c == 2 || c == 6) { g_flx += c == 6 ? 1 : c == 2 ? -1 : 0; g_fly += c == 14 ? 1 : c == 16 ? -1 : 0; return 1; } if (c == 4 || c == 127 || c == 8) { kfree(g_flota); g_flota = 0; pix_guarda(0); return 1; } }
    if (g_pcur) {
        if (c == 27) { g_pcur = 0; pix_acaba(); return 1; }
        if (c == 16 || c == 14 || c == 2 || c == 6) { int vx, vy, vw, vh; pix_vista(&vx, &vy, &vw, &vh); g_pcurx += c == 6 ? 1 : c == 2 ? -1 : 0; g_pcury += c == 14 ? 1 : c == 16 ? -1 : 0; if (g_pcurx < 0) g_pcurx = 0; if (g_pcury < 0) g_pcury = 0; if (g_pcurx >= vw) g_pcurx = vw - 1; if (g_pcury >= vh) g_pcury = vh - 1; if (g_ptraz) pix_sigue(g_pcurx, g_pcury); return 1; }
        if (c == 13 || c == 10 || c == ' ') { if (g_ptraz) { pix_acaba(); return 1; } pix_empieza(g_pcurx, g_pcury); if (g_ptraz == 1) pix_acaba(); return 1; }
    }
    if (c == 27) { if (g_ssi) { g_ssi = 0; return 1; } return 0; }
    if (c == 4 || c == 127) { pix_opera(OP_BORRA); return 1; }
    if (g_foco_z < 0 && (c == 2 || c == 6)) { int n = pix_cuadros(); if (n > 1) { g_cuadro += c == 6 ? 1 : -1; if (g_cuadro < 0) g_cuadro = n - 1; if (g_cuadro >= n) g_cuadro = 0; g_ssi = 0; return 1; } }
    static const char K[HP_N] = { 'b', 'e', 'g', 'i', 'l', 'r', 'm', 'h' }; for (int i = 0; i < HP_N; i++) if ((c | 32) == K[i]) { g_hp = i; return 1; }
    if (c == '+' || c == '-') { pix_zoom(c == '+' ? 1 : -1, g_rlien.x + g_rlien.w / 2, g_rlien.y + g_rlien.h / 2); return 1; }
    return 0;
}
static int pix_accion(int a, int v, int mx)
{
    switch (a) {
    case A_HPIX: if (g_flota) flota_suelta(); g_hp = v; if (g_foco_z >= 0) { int vx, vy, vw, vh; pix_vista(&vx, &vy, &vw, &vh); g_pcur = 1; g_foco_z = -1; g_pcurx = vw / 2; g_pcury = vh / 2; avisa("Mu\303\251vete con las flechas, A pinta y B sale."); } return 1;
    case A_PIX: pix_opera(v); return 1;
    case A_PCOLOR: if (v >= 0) { if (v < g_npal) g_color = g_pal[v]; if (g_hp == HP_GOMA || g_hp == HP_CUENTA) g_hp = HP_LAPIZ; } else { int q[3] = { c5((int)(g_color >> 16 & 255)), c5((int)(g_color >> 8 & 255)), c5((int)(g_color & 255)) }; for (int t = 1; t < 32; t++) { uint32_t n = de5((q[0] + t) & 31, (q[1] + t) & 31, (q[2] + t) & 31); int hay = 0; for (int i = 0; i < g_npal; i++) hay |= g_pal[i] == n; if (!hay && g_npal < 96) { g_pal[g_npal++] = n; g_color = n; break; } } } return 1;
    case A_PRGB: g_arrastra = -4 - v; g_junta = 1; pix_color_pon(v, ((mx - g_rgbx) * 31 + g_rgbw / 2) / (g_rgbw ? g_rgbw : 1)); g_junta = 0; return 1;
    case A_CUADRO: if (g_flota) flota_suelta(); g_cuadro = v; g_ssi = 0; return 1;
    default: return 0;
    }
}
static void ed_cambia_dib(void) { if (g_flota) flota_suelta(); g_ssi = 0; g_pcur = 0; g_ptraz = 0; g_pzauto = 1; g_paso = -1; g_apara = 0; g_atraz = 0; g_ldesp = 0; g_paldesp = 0; }
/* lo elegido en el cuadro de abrir: sustituye al dibujo que se ve */
static void pix_trae(const char *ruta)
{
    uint32_t n = 0; char *t = vfs_read_alloc(ruta, &n); struct wimg o; memset(&o, 0, sizeof o); if (!t || !pix_lee()) { if (t) kfree(t); avisa_("No se puede leer ", ruta, 1); return; }
    if (wi_decode_fit((const uint8_t *)t, n, &o, 4096, 4096) || !o.px || o.w <= 0 || o.h <= 0) { kfree(t); wi_free(&o); avisa_("Ese archivo no es una imagen que sepa leer.", "", 1); return; }
    kfree(t); struct persj *p = pix_pers(); int w = o.w, h = o.h; if (p) { w = (o.w + p->fw - 1) / p->fw * p->fw; h = (o.h + p->fh - 1) / p->fh * p->fh; } uint32_t *z = (uint32_t *)kmalloc((uint32_t)(w * h) * 4u); if (z) { for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) { uint32_t c = x < o.w && y < o.h ? o.px[y * o.w + x] : 0; z[y * w + x] = nada(c) ? 0 : c | 0xFF000000u; } g_npal = 0; im_guarda(g_pruta, z, w, h, 0); kfree(z); g_pzauto = 1; (void)pix_lee(); }
    wi_free(&o); avisa(p && g_ncol > 15 ? g_npaletas > 1 ? "Tra\303\255do. Con m\303\241s de 15 colores, usa una paleta por casilla de 16x16." : "Tra\303\255do. Tiene demasiados colores juntos: pulsa \302\253Dejar 15\302\273." : "Tra\303\255do.");
}
