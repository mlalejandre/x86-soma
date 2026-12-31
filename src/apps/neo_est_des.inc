/* SOMA_1434_NEOGEO_DESMONTADO: los juegos desmontados por el Deconstructor, en el estudio (incluido en neo_est.c). No llevan motor ni niveles: son el
 * programa en ensamblador (codigo/p_XX.asm) y las casillas en hojas grises (tiles/). Se juegan, se miran por dentro y se cambian con lo de siempre: el
 * editor de texto, el depurador y el editor de dibujos. Lo que hace falta de mas va aqui: la lista de lo que ha cambiado (para que montar uno de cien
 * megas no sea leerlo entero cada vez, ver neo_des.c) y la figura: un personaje de los que hay en pantalla, sacado de la memoria de video con sus casillas
 * juntas y sus colores, que al guardarse vuelve casilla a casilla a sus hojas */
#define DES_MARCA '*'                                                     /* en la lista de proyectos: "*Mi juego", de la carpeta del Deconstructor */
static void des_mete(char *l, uint32_t cap, int *todo, const char *ruta)   /* a una lista, si no estaba. Si no caben mas, todo */
{
    uint32_t L = sl(ruta); for (const char *p = l; *p; ) { if (empieza(p, ruta) && p[L] == '\n') return; while (*p && *p != '\n') p++; if (*p) p++; }
    if (sl(l) + L + 2 > cap) { *todo = 1; return; }
    cat(l, ruta, cap); cat(l, "\n", cap);
}
static void des_cambia(const char *ruta) { if (g_desm && !es_codigo(ruta)) des_mete(g_dcam, sizeof g_dcam, &g_dcam_todo, ruta); }   /* un dibujo o una muestra: al montar, se vuelve a leer */
/* antes de montar: salida/cambiado.txt. Lo cambiado pasa a la lista de este montaje (g_dcam_va), donde sigue lo de uno que acabo mal; lo que se cambie
 * mientras tanto, aunque sea lo mismo, es para el siguiente */
static void des_antes(void)
{
    static char t[sizeof g_dcam_va + 8]; char r[320], q[96]; if (!g_desm) return;
    for (const char *p = g_dcam; *p; ) { uint32_t k = 0; while (*p && *p != '\n') { if (k + 1 < sizeof q) q[k++] = *p; p++; } q[k] = 0; if (*p) p++; des_mete(g_dcam_va, sizeof g_dcam_va, &g_dcam_todo, q); }
    g_dtod_va |= g_dcam_todo; g_dcam_todo = 0; g_dcam[0] = 0;
    completa(r, sizeof r, "salida"); (void)vfs_unid_mkdir(r); completa(r, sizeof r, "salida/cambiado.txt"); t[0] = 0; cat(t, g_dtod_va ? "todo\n" : "solo\n", sizeof t); if (!g_dtod_va) cat(t, g_dcam_va, sizeof t);
    (void)vfs_write(r, t, sl(t));
}
static void des_montado(void) { g_dcam_va[0] = 0; g_dtod_va = 0; }       /* ha ido bien */
static void car_de(const char *nom, char *o, uint32_t cap) { if (nom[0] == DES_MARCA) { cpy(o, nj_base_des(), cap); cat(o, "/", cap); cat(o, nom + 1, cap); } else { cpy(o, nj_base(), cap); cat(o, "/", cap); cat(o, nom, cap); } }
static int des_vale(const char *car) { char r[320]; cpy(r, car, sizeof r); cat(r, "/codigo/p_00.asm", sizeof r); if (vfs_size(r) <= 0) return 0; cpy(r, car, sizeof r); cat(r, "/codigo/cabecera.asm", sizeof r); return vfs_size(r) > 0; }
/* el proyecto.txt de una carpeta del Deconstructor: la primera vez que se abre */
static int des_prepara(const char *car, const char *nom)
{
    char r[320], t[400]; cpy(r, car, sizeof r); cat(r, "/proyecto.txt", sizeof r); if (vfs_size(r) > 0) return 1;
    if (!des_vale(car)) return 0;
    char q[320], ngh[12] = "0"; cpy(q, car, sizeof q); cat(q, "/juego.txt", sizeof q); uint32_t n = 0; char *j = vfs_size(q) > 0 ? vfs_read_alloc(q, &n) : 0;
    if (j) { char *z = (char *)kmalloc(n + 1); if (z) { memcpy(z, j, n); z[n] = 0; (void)dt_de(z, "NGH", ngh, sizeof ngh); kfree(z); } kfree(j); }
    t[0] = 0; cat(t, "nombre: ", sizeof t); cat(t, nom, sizeof t); cat(t, "\nnumero: ", sizeof t); cat(t, ngh, sizeof t); cat(t, "\n# Un juego desmontado por el Deconstructor: el programa, en codigo; los dibujos, en tiles\ndesmontado: si\n", sizeof t);
    return vfs_write(r, t, sl(t)) >= 0;
}

/* ---------------------------------------------------------------- la figura */
#define FIG_N 1024                                                        /* casillas: hasta 32 de ancho y 32 de alto */
struct figc { uint32_t te; uint8_t pal, dh, dv, hay; };
static struct figc g_fc[FIG_N]; static int g_fcw, g_fch; static uint16_t g_fpal[4096]; static struct img g_fig; static uint8_t *g_fix; static uint32_t g_fsum; static int g_fig_otra;   /* g_fig_otra: se acaba de abrir */
static int fig_es(const char *ruta) { return igual(ruta, "figura"); }
static uint32_t vid_rgb(uint16_t c);
static void hoja_ruta(char *o, uint32_t cap, uint32_t h) { cpy(o, "tiles/sprites_", cap); hex(o, cap, h, 3); cat(o, ".png", cap); }
/* de un punto de una hoja a su numero de color: los grises del Deconstructor (255: 0; 0: 15), o el que mas se parezca */
static int gris_n(uint32_t p) { if (!p) return 0; int r = (int)(p >> 16 & 255), g = (int)(p >> 8 & 255), b = (int)(p & 255); if (r == g && g == b) return (255 - r + 8) / 17; int m = 0; int64_t me = 1ll << 40; for (int i = 0; i < 16; i++) { int v = 255 - i * 17; int64_t e = (int64_t)(r - v) * (r - v) + (int64_t)(g - v) * (g - v) + (int64_t)(b - v) * (b - v); if (e < me) { me = e; m = i; } } return m; }
static uint32_t gris_de(int i) { uint32_t v = (uint32_t)(255 - i * 17); return i ? 0xFF000000u | v << 16 | v << 8 | v : 0; }
/* el dibujo de la figura, hecho con sus hojas. Se rehace si alguna cambia (al dibujar, al deshacer) */
static struct img *fig_im(void)
{
    int n = g_fcw * g_fch; if (n <= 0) return 0;
    uint32_t s = 7; char r[96]; uint32_t uh = ~0u; struct fich *f = 0; for (int i = 0; i < n; i++) if (g_fc[i].hay) { uint32_t h = g_fc[i].te >> 10; if (h != uh) { uh = h; hoja_ruta(r, sizeof r, h); f = fi(r); } if (!f) return 0; s = s * 31 + f->ver; }
    int w = g_fcw * 16, h = g_fch * 16; if (g_fig.px && g_fsum == s && g_fig.w == w && g_fig.h == h) return &g_fig;
    if (g_fig.px) kfree(g_fig.px);
    if (g_fix) kfree(g_fix);
    g_fig.px = (uint32_t *)kmalloc((uint32_t)(w * h) * 4u); g_fix = (uint8_t *)kmalloc((uint32_t)(w * h)); if (!g_fig.px || !g_fix) { if (g_fig.px) kfree(g_fig.px); if (g_fix) kfree(g_fix); g_fig.px = 0; g_fix = 0; return 0; }
    memset(g_fig.px, 0, (uint32_t)(w * h) * 4u); memset(g_fix, 0, (uint32_t)(w * h)); g_fig.w = w; g_fig.h = h; g_fsum = s; g_fig.ver++; cpy(g_fig.ruta, "figura", sizeof g_fig.ruta);
    for (int i = 0; i < n; i++) {
        const struct figc *c = &g_fc[i]; if (!c->hay) continue;
        hoja_ruta(r, sizeof r, c->te >> 10); struct img *m = im(r); int t = (int)(c->te & 1023), sx = t % 16 * 16, sy = t / 16 * 16; if (!m || sx + 16 > m->w || sy + 16 > m->h) continue;
        for (int y = 0; y < 16; y++) for (int x = 0; x < 16; x++) { int k = gris_n(m->px[(sy + (c->dv ? 15 - y : y)) * m->w + sx + (c->dh ? 15 - x : x)]), o = (i / g_fcw * 16 + y) * w + i % g_fcw * 16 + x; g_fix[o] = (uint8_t)k; g_fig.px[o] = k ? 0xFF000000u | vid_rgb(g_fpal[c->pal * 16 + k]) : 0; }
    }
    return &g_fig;
}
/* lo dibujado, a sus hojas. Los colores que no son de la paleta de cada casilla, al que mas se parezca. px: de w x h; lo que falte, transparente */
static void fig_guarda(const uint32_t *px, int w, int h, uint32_t etq)
{
    struct img *g = fig_im(); if (!g) return;
    int n = g_fcw * g_fch, W = g->w; uint8_t (*nu)[256] = (uint8_t (*)[256])kmalloc((uint32_t)n * 256u); uint8_t *va = (uint8_t *)kmalloc((uint32_t)n); if (!nu || !va) { if (nu) kfree(nu); if (va) kfree(va); return; }
    for (int i = 0; i < n; i++) {
        const struct figc *c = &g_fc[i]; va[i] = 0; if (!c->hay) continue;
        const uint16_t *pal = g_fpal + c->pal * 16;
        for (int y = 0; y < 16; y++) for (int x = 0; x < 16; x++) {
            int X = i % g_fcw * 16 + x, Y = i / g_fcw * 16 + y, o = Y * W + X, k = g_fix[o]; uint32_t p = X < w && Y < h ? px[Y * w + X] : 0;
            if (nada(p)) k = 0; else if ((p | 0xFF000000u) != g->px[o]) { int64_t me = 1ll << 40; for (int q = 1; q < 16; q++) { uint32_t v = vid_rgb(pal[q]); int r = (int)(p >> 16 & 255) - (int)(v >> 16 & 255), e = (int)(p >> 8 & 255) - (int)(v >> 8 & 255), b = (int)(p & 255) - (int)(v & 255); int64_t d = (int64_t)r * r * 3 + (int64_t)e * e * 6 + (int64_t)b * b; if (d < me) { me = d; k = q; } } }
            nu[i][(c->dv ? 15 - y : y) * 16 + (c->dh ? 15 - x : x)] = (uint8_t)k; if (k != g_fix[o]) va[i] = 1;
        }
    }
    for (int i = 0; i < n; i++) if (va[i]) {                              /* hoja por hoja */
        uint32_t hj = g_fc[i].te >> 10; char r[96]; hoja_ruta(r, sizeof r, hj); struct img *m = im(r); if (!m) { va[i] = 0; continue; }
        int mw = m->w, mh = m->h; uint32_t *q = (uint32_t *)kmalloc((uint32_t)(mw * mh) * 4u); if (!q) break;
        memcpy(q, m->px, (uint32_t)(mw * mh) * 4u);
        for (int j = i; j < n; j++) if (va[j] && g_fc[j].te >> 10 == hj) { int t = (int)(g_fc[j].te & 1023), sx = t % 16 * 16, sy = t / 16 * 16; if (sx + 16 <= mw && sy + 16 <= mh) for (int y = 0; y < 16; y++) for (int x = 0; x < 16; x++) q[(sy + y) * mw + sx + x] = gris_de(nu[j][y * 16 + x]); va[j] = 0; }
        im_guarda(r, q, mw, mh, etq); kfree(q);
    }
    kfree(nu); kfree(va); (void)fig_im();
}
/* los colores de sus paletas, para la tira del editor; devuelve cuantos */
static int fig_colores(uint32_t *o, int max)
{
    int n = 0; for (int i = 0; i < g_fcw * g_fch; i++) if (g_fc[i].hay) { int ya = 0; for (int j = 0; j < i && !ya; j++) ya = g_fc[j].hay && g_fc[j].pal == g_fc[i].pal; if (ya) continue; for (int k = 1; k < 16 && n < max; k++) { uint32_t c = 0xFF000000u | vid_rgb(g_fpal[g_fc[i].pal * 16 + k]); int h = 0; for (int j = 0; j < n; j++) h |= o[j] == c; if (!h) o[n++] = c; } }
    return n;
}
static void elige(const struct nodo *q, int pest, int linea);
static void fig_abre(void)                                                /* ya esta g_fc: al editor */
{
    int hay = 0; for (int i = 0; i < g_fcw * g_fch; i++) hay += g_fc[i].hay; if (!hay) { avisa_("Eso no tiene nada dibujado.", "", 1); return; }
    g_fsum = 0; if (!fig_im()) { avisa_("No encuentro sus casillas en tiles.", "", 1); return; }
    g_fig_otra = 1; arbol(); for (int i = 0; i < g_nno; i++) if (g_no[i].tipo == N_DIB && fig_es(g_no[i].ruta)) { elige(&g_no[i], PE_DIB, 0); return; }
}
