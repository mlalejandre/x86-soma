/* SOMA_1411_NEOGEO_ESTUDIO: los niveles (incluido en neo_est.c): leer el mapa y pintarlo */
#define MAX_OBJ 250
struct objn { char q[32]; int x, y, d; };
/* SOMA_1427_NEOGEO_ZONAS: un sitio del nivel en el que, al entrar, pasa algo. a: lo que pasa, como va escrito ("escena aviso; musica jefe") */
#define MAX_ZON 32
struct zonan { int x, y, w, h, siempre; char a[200]; };
struct niv { char n[32]; uint32_t ver; int w, h; uint16_t *m, *d; /* SOMA_1438_NEOGEO_CAPAS: d, las casillas de delante, o 0 */ struct objn o[MAX_OBJ]; int no; uint8_t tipo[4096]; char cas[96], fon[96]; uint32_t color; struct zonan z[MAX_ZON]; int nz; };
static int zona_lee(const char *s, struct zonan *q)                       /* s: detras de "zona ". 1 si se entiende */
{
    if (!entero(&s, &q->x) || !entero(&s, &q->y) || !entero(&s, &q->w) || !entero(&s, &q->h) || q->w < 1 || q->h < 1) return 0;
    s = salta(s); q->siempre = empieza(s, "siempre"); while (*s && *s != ':' && *s != '\n') s++; if (*s != ':') return 0;
    s = salta(s + 1); uint32_t k = 0; while (*s && *s != '\n' && *s != '\r' && k + 1 < sizeof q->a) q->a[k++] = *s++; while (k && q->a[k - 1] == ' ') k--; q->a[k] = 0; return 1;
}
static struct niv g_n; static int g_capa;                                 /* SOMA_1438_NEOGEO_CAPAS: 1, se pinta en la capa de delante */
static void niv_suelta(void) { if (g_n.m) kfree(g_n.m); if (g_n.d) kfree(g_n.d); memset(&g_n, 0, sizeof g_n); }
static uint32_t color31(const char *t, const char *k) { char b[40]; int c[3] = { 6, 10, 18 }; if (dt_de(t, k, b, sizeof b)) { const char *p = b; for (int i = 0; i < 3; i++) if (!entero(&p, &c[i])) break; } uint32_t o = 0; for (int i = 0; i < 3; i++) o = o << 8 | (uint32_t)((c[i] < 0 ? 0 : c[i] > 31 ? 31 : c[i]) * 255 / 31); return o; }
static const char *filas_lee(const char *p, uint16_t *m, int w, int h)   /* las de un mapa. Devuelve donde acaban */
{
    for (int y = 0; y < h && *p; y++) { int x = 0; while (*p && *p != '\n') { if (*p == '.') { x++; p++; } else if (cifra(*p)) { int v = 0; while (cifra(*p)) { if (v < 10000) v = v * 10 + (*p - '0'); p++; } if (x < w) m[y * w + x] = (uint16_t)(v & 4095); x++; } else p++; } if (*p) p++; }
    return p;
}
static struct niv *niv_lee(const char *nom)
{
    char r[96]; ruta_de(r, sizeof r, "niveles", nom); struct fich *f = fi(r); if (!f) return 0;
    if (g_n.ver == f->ver && igual(g_n.n, nom)) return g_n.m ? &g_n : 0;
    niv_suelta(); struct niv *n = &g_n; cpy(n->n, nom, sizeof n->n); n->ver = f->ver; const char *t = (const char *)f->d; char b[1200];
    dt_de(t, "casillas", n->cas, sizeof n->cas); dt_de(t, "fondo", n->fon, sizeof n->fon); if (igual(n->fon, "no")) n->fon[0] = 0;
    n->color = color31(t, "color");
    static const char *const TI[] = { "aire", "solido", "tablon", "pincho", "sube", "baja", "sube1", "sube2", "baja1", "baja2" };
    if (dt_de(t, "tipos", b, sizeof b)) for (const char *p = b; *salta(p); ) { int a, e; if (!entero(&p, &a)) break; e = a; if (*p == '-') { p++; if (!entero(&p, &e)) e = a; } if (*p == '=') p++; char q[16]; uint32_t k = 0; while (*p && *p != ' ' && k + 1 < sizeof q) q[k++] = *p++; q[k] = 0; for (int i = 0; i < 10; i++) if (igual(TI[i], q)) for (int j = a; j <= e && j < 4096; j++) if (j >= 0) n->tipo[j] = (uint8_t)i; }
    for (const char *p = t; *p; ) {
        const char *s = salta(p); while (*p && *p != '\n') p++;
        if (*p) p++;
        if (empieza(s, "mapa") && *salta(s + 4) == ':' && !n->m) {
            s = salta(salta(s + 4) + 1); int w, h; if (!entero(&s, &w) || *s != 'x' || (s++, !entero(&s, &h)) || w < 1 || h < 1 || w > 1024 || h > 256 || w * h > 65536) return 0;
            n->m = (uint16_t *)kmalloc((uint32_t)(w * h) * 2); if (!n->m) return 0;
            memset(n->m, 0, (uint32_t)(w * h) * 2); n->w = w; n->h = h; p = filas_lee(p, n->m, w, h);
        } else if (empieza(s, "delante") && *salta(s + 7) == ':' && n->m && !n->d) {        /* SOMA_1438_NEOGEO_CAPAS */
            s = salta(salta(s + 7) + 1); int w, h; if (!entero(&s, &w) || *s != 'x' || (s++, !entero(&s, &h)) || w != n->w || h != n->h) continue;
            n->d = (uint16_t *)kmalloc((uint32_t)(w * h) * 2); if (!n->d) continue;
            memset(n->d, 0, (uint32_t)(w * h) * 2); p = filas_lee(p, n->d, w, h);
        } else if (empieza(s, "objeto ") && n->no < MAX_OBJ) { struct objn *o = &n->o[n->no]; s = salta(s + 7); uint32_t k = 0; while (*s && *s != ' ' && *s != '\n' && k < 31) o->q[k++] = *s++; o->q[k] = 0; o->d = 0; if (entero(&s, &o->x) && entero(&s, &o->y)) { (void)entero(&s, &o->d); n->no++; } }
        else if (empieza(s, "zona ") && n->nz < MAX_ZON) { if (zona_lee(s + 5, &n->z[n->nz])) n->nz++; }
    }
    return n->m ? n : 0;
}
/* un trozo del nivel, desde el punto (cx, cy), a z/4 de su tamano, en esa caja */
static uint32_t *g_lienzo; static int g_lz_w, g_lz_h;
static void pinta_nivel(struct niv *n, int cx, int cy, int z, int x, int y, int w, int h, int fondo, int suelo, int objetos)
{
    if (w <= 0 || h <= 0) return;
    if (g_lz_w * g_lz_h < w * h || !g_lienzo) { if (g_lienzo) kfree(g_lienzo); g_lienzo = (uint32_t *)kmalloc((uint32_t)(w * h) * 4u); if (!g_lienzo) { g_lz_w = g_lz_h = 0; return; } }
    g_lz_w = w; g_lz_h = h; uint32_t col = 0xFF000000u | n->color; struct img *mf = fondo && n->fon[0] ? im(n->fon) : 0, *mc = im(n->cas); int vel = 50; { char r[96], b[20]; ruta_de(r, sizeof r, "niveles", n->n); if (dt(r, "fondo_velocidad", b, sizeof b)) (void)centesimas(b, &vel); }
    int ci[6], hci = 0; { char r[96], b[60]; ruta_de(r, sizeof r, "niveles", n->n); if (dt(r, "cielo", b, sizeof b)) { const char *p = b; hci = 1; for (int i = 0; i < 6; i++) { p = salta(p); if (!entero(&p, &ci[i])) hci = 0; } } }   /* SOMA_1422 */
    struct img *ms = 0; int sl_ = 160, s0 = 60, s1 = 140; if (fondo) { char r[96], b[96]; ruta_de(r, sizeof r, "niveles", n->n); if (dt(r, "suelo", b, sizeof b) && b[0] && !igual(b, "no")) { ms = im(b); if (dt(r, "suelo_linea", b, sizeof b)) { const char *p = b; (void)entero(&p, &sl_); } if (dt(r, "suelo_velocidad", b, sizeof b)) { const char *p = b; (void)centesimas(p, &s0); while (*p && *p != ' ') p++; p = salta(p); if (*p) (void)centesimas(p, &s1); } } if (ms && ms->w < 1) ms = 0; }   /* SOMA_1432_NEOGEO_SUELO */
    int nx = mc ? mc->w / 16 : 0, tot = mc ? nx * (mc->h / 16) : 0, fx = cx * vel / 100;
    for (int j = 0; j < h; j++) {
        int v = cy + j * 4 / z; uint32_t *l = g_lienzo + j * w; int f = v < 0 ? -1 : v / 16;
        if (v < 0 || v >= n->h * 16) { for (int i = 0; i < w; i++) l[i] = 0xFF000000u | K_WIN; continue; }
        if (hci) { int k = (v - cy) / 4; if (k > 55) k = 55; col = 0xFF000000u; for (int i = 0; i < 3; i++) col |= (uint32_t)((ci[i] * (55 - k) + ci[i + 3] * k) / 55 * 255 / 31) << (16 - i * 8); }
        const uint32_t *lf = mf && v < mf->h ? mf->px + v * mf->w : 0;
        const uint32_t *ls = ms && v >= sl_ && v - sl_ < ms->h && v < 224 ? ms->px + (v - sl_) * ms->w : 0; int fs = 0; if (ls) { int al = ms->h < 224 - sl_ ? ms->h : 224 - sl_; fs = cx * (s0 * 100 + (s1 - s0) * 100 * (v - sl_) / (al > 1 ? al - 1 : 1)) / 10000; }
        for (int i = 0; i < w; i++) {
            int u = cx + i * 4 / z; if (u < 0 || u >= n->w * 16) { l[i] = 0xFF000000u | K_WIN; continue; }
            uint32_t p = 0; int c = suelo ? n->m[f * n->w + (u >> 4)] : 0; if (c && c <= tot) p = mc->px[((c - 1) / nx * 16 + (v & 15)) * mc->w + (c - 1) % nx * 16 + (u & 15)];
            if (!p && ls) { int q = (u - cx + fs) % ms->w; if (q < 0) q += ms->w; p = ls[q]; }
            if (!p && lf) { int q = (u - cx + fx) % mf->w; if (q < 0) q += mf->w; p = lf[q]; }
            l[i] = p ? p : col;
        }
    }
    fb_blit(x, y, g_lienzo, w, h, w);
    if (objetos) for (int i = 0; i < n->no; i++) {
        struct persj *p = pers_lee(n->o[i].q); struct img *m = p ? im(p->img) : 0; int ox = x + (n->o[i].x - cx) * z / 4, oy = y + (n->o[i].y - cy) * z / 4; if (!m) { rr(ox, oy, 8 * z / 2, 8 * z / 2, 4, K_ERR); continue; }
        if (ox > x + w || oy > y + h || ox + p->fw * z / 4 < x || oy + p->fh * z / 4 < y) continue;
        int sx, sy; cuadro_xy(p, m, p->np[0] ? p->p[0][0].d : 0, &sx, &sy); { int ex, ey, ew, eh; pers_mide(p, 255, &ex, &ey, &ew, &eh); pinta_im(m, sx, sy, p->fw, p->fh, ox + ex * z / 4, oy + ey * z / 4, ew * z / 4, eh * z / 4, p->modo >= 2 && p->modo <= 7); }   /* SOMA_1436_NEOGEO_ENCOGE */
    }
    if (suelo && n->d && mc) {                                            /* SOMA_1438_NEOGEO_CAPAS: lo de delante; si es lo que se esta pintando, lo demas se apaga */
        if (g_capa && objetos) fb_fill_rect_alpha(x, y, w, h, 0x90101624u);
        int z4 = z * 4; for (int j = cy < 0 ? 0 : cy / 16; j < n->h && y + (j * 16 - cy) * z / 4 < y + h; j++) for (int i = cx < 0 ? 0 : cx / 16; i < n->w && (i * 16 - cx) * z / 4 < w; i++) { int c = n->d[j * n->w + i]; if (c && c <= tot) pinta_im(mc, (c - 1) % nx * 16, (c - 1) / nx * 16, 16, 16, x + (i * 16 - cx) * z / 4, y + (j * 16 - cy) * z / 4, z4, z4, 0); }
    }
}
