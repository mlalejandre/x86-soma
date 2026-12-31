/* SOMA_1411_NEOGEO_ESTUDIO: los dibujos (incluido en neo_est.c): leer y escribir PNG, y pintarlos ampliados con lo transparente */
struct img { char ruta[96]; uint32_t ver; uint32_t *px; int w, h; uint64_t uso; };
#define MAX_IMG 48
static struct img g_im[MAX_IMG];
static int nada(uint32_t p) { return (p >> 24) < 128 || (p & 0xFFFFFFu) == 0xFF00FFu; }
static uint32_t *g_tmp; static uint32_t g_tmp_n;                          /* donde se amplia */
static uint32_t *tmp_px(uint32_t n) { if (g_tmp_n < n) { if (g_tmp) kfree(g_tmp); g_tmp = (uint32_t *)kmalloc(n * 4u); g_tmp_n = g_tmp ? n : 0; } return g_tmp; }
/* la imagen de ese archivo, o 0. Vale hasta que se pidan otras MAX_IMG */
static struct img *im(const char *ruta)
{
    if (g_desm && fig_es(ruta)) return fig_im();                          /* SOMA_1434_NEOGEO_DESMONTADO */
    struct fich *f = fi(ruta); if (!f) return 0;
    struct img *m = 0; for (int i = 0; i < MAX_IMG; i++) if (igual(g_im[i].ruta, ruta)) { m = &g_im[i]; break; }
    if (!m) { m = &g_im[0]; for (int i = 1; i < MAX_IMG; i++) if (g_im[i].uso < m->uso) m = &g_im[i]; if (m->px) kfree(m->px); memset(m, 0, sizeof *m); cpy(m->ruta, ruta, sizeof m->ruta); }
    static uint64_t uso; m->uso = ++uso;
    if (m->ver != f->ver) {
        if (m->px) kfree(m->px);
        m->px = 0; m->ver = f->ver; struct wimg o; memset(&o, 0, sizeof o);
        if (!wi_decode_fit(f->d, f->n, &o, 8192, 8192) && o.px && o.w > 0 && o.h > 0) {
            m->w = o.w; m->h = o.h; m->px = (uint32_t *)kmalloc((uint32_t)(o.w * o.h) * 4u);
            if (m->px) for (int i = 0; i < o.w * o.h; i++) { uint32_t p = o.px[i]; m->px[i] = nada(p) || (g_desm && (p & 0xFFFFFFu) == 0xFFFFFFu) ? 0 : p | 0xFF000000u; }   /* SOMA_1434: en las hojas, el blanco es el color 0 */
        }
        wi_free(&o);
    }
    return m->px ? m : 0;
}
static void im_todas_fuera(void) { for (int i = 0; i < MAX_IMG; i++) { if (g_im[i].px) kfree(g_im[i].px); memset(&g_im[i], 0, sizeof g_im[i]); } }
/* un trozo de w x h puntos, a tamano dw x dh; lo transparente se ve. Solo se hace lo que cae dentro del recorte */
static void pinta_px(const uint32_t *px, int ancho, int alto, int sx, int sy, int sw, int sh, int dx, int dy, int dw, int dh, int espejo)
{
    int32_t cx0, cy0, cx1, cy1; fb_get_clip(&cx0, &cy0, &cx1, &cy1);
    int x0 = dx < cx0 ? cx0 : dx, y0 = dy < cy0 ? cy0 : dy, x1 = dx + dw > cx1 ? cx1 : dx + dw, y1 = dy + dh > cy1 ? cy1 : dy + dh;
    if (x1 > (int)fb_get_width()) x1 = (int)fb_get_width();
    if (y1 > (int)fb_get_height()) y1 = (int)fb_get_height();
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    int w = x1 - x0, h = y1 - y0; if (w <= 0 || h <= 0 || dw <= 0 || dh <= 0) return;
    uint32_t *t = tmp_px((uint32_t)(w * h)); if (!t) return;
    for (int y = 0; y < h; y++) {
        int v = sy + (int)((int64_t)(y + y0 - dy) * sh / dh);
        for (int x = 0; x < w; x++) { int u = (int)((int64_t)(x + x0 - dx) * sw / dw); if (espejo) u = sw - 1 - u; u += sx; t[y * w + x] = u >= 0 && v >= 0 && u < ancho && v < alto ? px[v * ancho + u] : 0; }
    }
    fb_blit_alpha(x0, y0, t, w, h, w);
}
static void pinta_im(const struct img *m, int sx, int sy, int sw, int sh, int dx, int dy, int dw, int dh, int espejo) { pinta_px(m->px, m->w, m->h, sx, sy, sw, sh, dx, dy, dw, dh, espejo); }
static void damero(int x, int y, int w, int h, int c) { rect(x, y, w, h, 0x00222B3Bu); for (int j = 0; j * c < h; j++) for (int i = j & 1; i * c < w; i += 2) rect(x + i * c, y + j * c, (i + 1) * c > w ? w - i * c : c, (j + 1) * c > h ? h - j * c : c, 0x001C2432u); }
/* encajado en una caja, sin deformar y, si cabe, a un numero entero de veces */
static void pinta_caja(const struct img *m, int sx, int sy, int sw, int sh, int x, int y, int w, int h)
{
    if (sw <= 0 || sh <= 0) return;
    int k = w / sw < h / sh ? w / sw : h / sh, dw, dh; if (k >= 1) { dw = sw * k; dh = sh * k; } else if (w * sh < h * sw) { dw = w; dh = w * sh / sw; } else { dh = h; dw = h * sw / sh; }
    pinta_im(m, sx, sy, sw, sh, x + (w - dw) / 2, y + (h - dh) / 2, dw, dh, 0);
}
static void be32(uint8_t *p, uint32_t v) { p[0] = (uint8_t)(v >> 24); p[1] = (uint8_t)(v >> 16); p[2] = (uint8_t)(v >> 8); p[3] = (uint8_t)v; }
static uint32_t trozo(uint8_t *o, uint32_t k, const char *n, const uint8_t *d, uint32_t l) { be32(o + k, l); memcpy(o + k + 4, n, 4); if (l && d != o + k + 8) memcpy(o + k + 8, d, l); be32(o + k + 8 + l, png_crc32(0, o + k + 4, l + 4)); return k + 12 + l; }
/* un PNG con paleta (o con los colores tal cual, si hay mas de 255). De kmalloc, con un cero detras; *n: sus bytes */
static uint8_t *png_hace(const uint32_t *px, int w, int h, uint32_t *n)
{
    uint32_t pal[256]; int np = 1, ind = 1; pal[0] = 0; uint32_t tot = (uint32_t)(w * h);
    uint8_t *ix = (uint8_t *)kmalloc(tot + 1); if (!ix) return 0;
    for (uint32_t i = 0; i < tot && ind; i++) { uint32_t p = nada(px[i]) ? 0 : px[i] | 0xFF000000u; int k = 0; if (i && p == (nada(px[i - 1]) ? 0 : px[i - 1] | 0xFF000000u)) k = ix[i - 1]; else { while (k < np && pal[k] != p) k++; if (k == np) { if (np == 256) { ind = 0; break; } pal[np++] = p; } } ix[i] = (uint8_t)k; }
    uint32_t bpp = ind ? 1 : 4, cn = ((uint32_t)w * bpp + 1) * (uint32_t)h, cap = cn + cn / 8 + 4096; uint8_t *c = (uint8_t *)kmalloc(cn), *o = (uint8_t *)kmalloc(cap), *wk = (uint8_t *)kmalloc(deflate_work_size(cn)); uint8_t *r = 0; *n = 0;
    if (c && o && wk) {
        for (int y = 0; y < h; y++) { uint8_t *f = c + (uint32_t)y * ((uint32_t)w * bpp + 1); *f++ = 0; if (ind) memcpy(f, ix + y * w, (uint32_t)w); else for (int x = 0; x < w; x++) { uint32_t p = px[y * w + x]; if (nada(p)) p = 0; f[x * 4] = (uint8_t)(p >> 16); f[x * 4 + 1] = (uint8_t)(p >> 8); f[x * 4 + 2] = (uint8_t)p; f[x * 4 + 3] = p ? 255 : 0; } }
        static const uint8_t F[8] = { 0x89, 'P', 'N', 'G', 13, 10, 26, 10 }; memcpy(o, F, 8); uint8_t b[1024]; be32(b, (uint32_t)w); be32(b + 4, (uint32_t)h); b[8] = 8; b[9] = ind ? 3 : 6; b[10] = b[11] = b[12] = 0;
        uint32_t k = trozo(o, 8, "IHDR", b, 13);
        if (ind) { for (int i = 0; i < np; i++) { b[i * 3] = (uint8_t)(pal[i] >> 16); b[i * 3 + 1] = (uint8_t)(pal[i] >> 8); b[i * 3 + 2] = (uint8_t)pal[i]; } k = trozo(o, k, "PLTE", b, (uint32_t)np * 3); b[0] = 0; k = trozo(o, k, "tRNS", b, 1); }
        size_t z = zlib_compress(c, cn, o + k + 8, cap - k - 32, wk);
        if (z) { k = trozo(o, k, "IDAT", o + k + 8, (uint32_t)z); k = trozo(o, k, "IEND", b, 0); o[k] = 0; *n = k; r = o; }
    }
    kfree(ix); if (c) kfree(c); if (wk) kfree(wk); if (!r && o) kfree(o);
    return r;
}
static void im_guarda(const char *ruta, const uint32_t *px, int w, int h, uint32_t etq)
{
    uint32_t n; uint32_t *z = 0;
    if (g_desm) {                                                         /* SOMA_1434: la figura, a sus hojas; una hoja, con su tamano de siempre y lo transparente en blanco */
        if (fig_es(ruta)) { fig_guarda(px, w, h, etq); return; }
        struct img *m = im(ruta); int W = m ? m->w : w, H = m ? m->h : h; z = (uint32_t *)kmalloc((uint32_t)(W * H) * 4u); if (!z) return;
        for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) { uint32_t p = x < w && y < h ? px[y * w + x] : 0; z[y * W + x] = nada(p) ? 0xFFFFFFFFu : p; }
        px = z; w = W; h = H;
    }
    uint8_t *d = png_hace(px, w, h, &n); if (d) fi_pon(ruta, d, n, etq); else avisa_("No hay memoria para guardar ", ruta, 1);
    if (z) kfree(z);
}

/* ---------------------------------------------------------------- un personaje: su imagen, sus cuadros y sus animaciones */
static const char *const MODOS[] = { "jugador", "nave", "patrulla", "saltador", "volador", "persigue", "torreta", "bala", "premio", "vida", "cura", "meta", "caja", "jefe", "decorado", "caida", "propio", "control", "muelle", "plataforma", "arma", "llave", "puerta", "luchador", 0 };
static const char *const MODOS_QUE[] = { "anda, salta y ataca", "vuela a los ocho lados y dispara", "anda y da la vuelta en los bordes", "va a saltos", "vuela en ondas", "va hacia el jugador", "quieta; dispara al jugador", "lo que se dispara", "da puntos al cogerlo", "da una vida", "devuelve la energ\303\255a", "al tocarla se pasa el nivel", "se rompe a golpes", "grande; al vencerlo se pasa el nivel", "solo se ve", "cae cuando pasas por debajo", "lo que haga tu c\303\263digo", "si te matan, sigues desde ah\303\255", "te lanza hacia arriba", "va y viene; se puede ir encima", "cambia lo que dispara el jugador", "abre una puerta", "no deja pasar sin llave", "pelea uno contra uno", 0 };
static const char *const ATAQUES[] = { "suyo", "apunta", "recto", "abanico", "lluvia", "circulo", "embiste", 0 };
static const char *const ATAQUES_QUE[] = { "como le es natural", "hacia el jugador", "hacia delante", "cinco a la vez, abiertas", "caen de arriba", "ocho, a todos lados", "corre hacia el jugador" };
static const char *const ANIMS[] = { "quieto", "anda", "salta", "cae", "ataca", "herido", "muere", "otra", 0 };
static const char *const ANIMS_QUE[] = { "Quieto", "Anda", "Salta", "Cae", "Ataca", "Herido", "Muere", "Otra", 0 }, *const ANIMS_LUC[] = { "Quieto", "Anda", "Salta", "Agachado", "Se cubre", "Herido", "Sale volando", "Lo celebra", 0 };   /* SOMA_1437_NEOGEO_GOLPES */
struct paso { uint8_t d, t, s; };                                         /* s: el efecto que suena al salir, uno mas que su sitio en sn (SOMA_1442_NEOGEO_PISADAS) */
struct persj { char sn[16][32]; int nsn; char img[96]; int fw, fh, modo; struct paso p[9][48]; int np[9], una[9]; /* la 8, el golpe elegido */ int c[4], g[4], hayc, hayg; uint8_t cj[256][8], hcj[256]; /* SOMA_1425_NEOGEO_CAJAS: las cajas propias de cada dibujo; hcj: 1 cuerpo, 2 golpe */ int tam, crece, encoge, late, late_n; /* SOMA_1436_NEOGEO_ENCOGE */ };
static int sn_de(struct persj *p, const char *n) { int i = 0; while (i < p->nsn && !igual(p->sn[i], n)) i++; if (i == p->nsn) { if (i >= 16) return 0; cpy(p->sn[p->nsn++], n, 32); } return i + 1; }
static struct persj g_pj; static char g_pj_n[32]; static uint32_t g_pj_ver;
static int cual(const char *const *L, const char *q) { for (int i = 0; L[i]; i++) if (igual(L[i], q)) return i; return -1; }
static void ruta_de(char *o, uint32_t cap, const char *dir, const char *n) { cpy(o, dir, cap); cat(o, "/", cap); cat(o, n, cap); cat(o, ".txt", cap); }
static void cuatro(const char *t, const char *k, int *v, int *hay) { char b[64]; *hay = 0; if (!dt_de(t, k, b, sizeof b)) return; const char *p = b; int i = 0; while (i < 4 && entero(&p, &v[i])) i++; *hay = i == 4; }
static void gol_lee(struct persj *p, const char *t);
static struct persj *pers_lee(const char *n)
{
    char r[96]; ruta_de(r, sizeof r, "personajes", n); struct fich *f = fi(r); if (!f) return 0;
    if (g_pj_ver == f->ver && igual(g_pj_n, n)) { if (g_pj.modo == 23) gol_lee(&g_pj, (const char *)f->d); return &g_pj; }
    struct persj *p = &g_pj; memset(p, 0, sizeof *p); cpy(g_pj_n, n, sizeof g_pj_n); g_pj_ver = f->ver; const char *t = (const char *)f->d; static char b[2000];
    dt_de(t, "imagen", p->img, sizeof p->img); p->fw = p->fh = 32; if (dt_de(t, "cuadro", b, sizeof b)) { const char *q = b; int a, c; if (entero(&q, &a) && *q == 'x' && (q++, entero(&q, &c)) && a >= 16 && c >= 16 && a <= 256 && c <= 256) { p->fw = a; p->fh = c; } }
    if (dt_de(t, "comportamiento#0", b, sizeof b)) p->modo = cual(MODOS, b);
    if (p->modo < 0 || !b[0]) p->modo = 14;
    p->tam = p->late = 100; p->late_n = 40; { static const char *const K[] = { "tamano", "crece", "late", "late_cada" }; int *const O[] = { &p->tam, &p->crece, &p->late, &p->late_n }; static const uint8_t MI[] = { 5, 0, 5, 4 }, MX[] = { 100, 250, 100, 250 }; for (int i = 0; i < 4; i++) if (dt_de(t, K[i], b, sizeof b)) { const char *q = b; int v; if (entero(&q, &v) && v >= MI[i] && v <= MX[i]) *O[i] = v; } if (dt_de(t, "encoge", b, sizeof b)) p->encoge = b[0] == 's' || b[0] == '1'; }
    cuatro(t, "cuerpo", p->c, &p->hayc); cuatro(t, "golpe", p->g, &p->hayg);
    if (!p->hayc) { p->c[0] = p->fw / 8; p->c[1] = p->fh / 8; p->c[2] = p->fw - p->fw / 4; p->c[3] = p->fh - p->fh / 8; for (int i = 0; i < 4; i++) if (p->c[i] > 127) p->c[i] = 127; }
    if (!p->hayg) { p->g[0] = p->fw - 16 > 127 ? 127 : p->fw - 16; p->g[1] = p->fh / 3; p->g[2] = p->g[3] = 0; }
    for (int a = 0; a < 8; a++) {
        char k[24] = "anim "; cat(k, ANIMS[a], sizeof k); p->una[a] = a == 6; if (!dt_de(t, k, b, sizeof b)) continue;
        const char *q = b; int d, u; while (entero(&q, &d)) { u = 8; if (*q == '*') { q++; if (!entero(&q, &u)) u = 8; } int so = 0; if (*q == '+') { char w[32]; uint32_t e = 0; for (q++; *q && *q != ' ' && *q != '\t'; q++) if (e + 1 < sizeof w) w[e++] = *q; w[e] = 0; so = sn_de(p, w); } if (p->np[a] < 48) { p->p[a][p->np[a]].s = (uint8_t)so; p->p[a][p->np[a]].d = (uint8_t)d; p->p[a][p->np[a]++].t = (uint8_t)(u < 1 ? 1 : u > 255 ? 255 : u); } }
        if (empieza(salta(q), "una")) p->una[a] = 1;
    }
    for (const char *l = t; *l; ) {                                      /* SOMA_1425_NEOGEO_CAJAS: "cuerpo 3: x y w h", "golpe 3: x y w h" o "golpe 3: no" */
        const char *s = salta(l); int g = empieza(s, "golpe "), d, v[4] = { 0, 0, 0, 0 }, n = 0; if (g || empieza(s, "cuerpo ")) { s += g ? 6 : 7; if (entero(&s, &d) && d >= 0 && d < 256 && *(s = salta(s)) == ':') { s++; if (g && empieza(salta(s), "no")) n = 4; else while (n < 4 && entero(&s, &v[n])) n++; if (n == 4) { for (int k = 0; k < 4; k++) p->cj[d][g * 4 + k] = (uint8_t)(v[k] < 0 ? 0 : v[k] > 255 ? 255 : v[k]); p->hcj[d] |= (uint8_t)(1 << g); } } }
        while (*l && *l != '\n') l++;
        if (*l) l++;
    }
    if (p->modo == 23) gol_lee(p, t);
    return p;
}
/* SOMA_1436_NEOGEO_ENCOGE: lo que mide en la pantalla con esa talla (de 255, encima de su tamano) y donde queda dentro de su cuadro. Como en neo_dat.c y en motor/juego.ns */
static void pers_mide(const struct persj *p, int talla, int *ex, int *ey, int *w, int *h)
{
    int a = (p->tam * 16 + 50) / 100, v = (p->tam * 256 + 50) / 100, m = p->modo; if (a < 1) a = 1;
    if (p->fh == 256) v = ((v - 1) | 15) + 1;
    int W = p->fw * a / 16, H = (p->fh * v + 255) / 256; *ex = (p->fw - W) / 2; *ey = p->fh - H; *w = W; *h = H; if (talla >= 255) return;
    a = (a * (talla + 1) + 128) >> 8; if (a < 1) a = 1;
    v = v * (talla + 1) >> 8; if (v < 1) v = 1;
    if (p->fh == 256) v = ((v - 1) | 15) + 1;
    *w = p->fw * a / 16; *h = (p->fh * v + 255) / 256; int cen = m == 1 || m == 4 || m == 6 || m == 7 || m == 19 || (m >= 8 && m <= 10) || m == 20 || m == 21; *ex += (W - *w) / 2; *ey += cen ? (H - *h) / 2 : H - *h;
}
static void cuadro_xy(const struct persj *p, const struct img *m, int k, int *x, int *y) { int nx = m->w / p->fw; if (nx < 1) nx = 1; *x = k % nx * p->fw; *y = k / nx * p->fh; }
static int paso_de(const struct persj *p, int a, uint64_t t)              /* que paso toca al cabo de t cuadros */
{
    int tot = 0; for (int i = 0; i < p->np[a]; i++) tot += p->p[a][i].t; if (!tot) return -1;
    int r = (int)(t % (uint64_t)(tot + (p->una[a] ? 30 : 0))); for (int i = 0; i < p->np[a]; i++) { if (r < p->p[a][i].t) return i; r -= p->p[a][i].t; } return p->np[a] - 1;
}
static void mini_pers(const char *n, int x, int y, int w, int h)
{
    struct persj *p = pers_lee(n); struct img *m = p ? im(p->img) : 0; if (!m) { ico(x + 3, y + 3, w - 6, I_PERS, K_DIM); return; }
    int sx, sy; cuadro_xy(p, m, p->np[0] ? p->p[0][0].d : 0, &sx, &sy); pinta_caja(m, sx, sy, p->fw, p->fh, x, y, w, h);
}
