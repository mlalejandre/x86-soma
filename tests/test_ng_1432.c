/* SOMA_1432_NEOGEO_SUELO: el suelo en perspectiva: cada linea va a su velocidad, medido en la imagen de la consola; con cielo, con ondas y solo; sin perder
 * cuadros; delante del fondo y detras del nivel; lo que no vale, se dice; y en el estudio se elige, se cambia y se ve en el mapa. FOTO=carpeta */
#include "ng_est_1411.h"
static struct deco_res r_; static char err_[600];
static uint32_t sim_(const char *n) { char b[300]; snprintf(b, sizeof b, "%s/salida/simbolos.txt", t_carp); uint32_t d = simbolo(T(b), n); CK(d != 0, "no esta %s", n); return d; }
static uint32_t l_(uint32_t d, int k) { uint32_t v = 0; while (k--) v = v << 8 | N->ram[d++ & 0xFFFF]; return v; }
static void cua(int n, uint16_t b) { static int16_t s[8192]; while (n--) { N->mandos[0] = b; ng_cuadro(N); while (ng_son_saca(&N->son, s, 4096) > 0) { } } }
static void pon(const char *rel, const char *t) { char r[300]; snprintf(r, sizeof r, "%s/%s", t_carp, rel); vfs_write(r, t, (int)strlen(t)); }
static void png(const char *rel, const uint32_t *px, int w, int h) { size_t cap = (size_t)(w * h) * 4 + 4096; uint8_t *o = malloc(cap); void *wk = malloc(png_work_size(w, h)); size_t k = png_encode_rgb(px, w, h, o, cap, wk); char r[300]; snprintf(r, sizeof r, "%s/%s", t_carp, rel); vfs_write(r, o, (int)k); free(o); free(wk); }
static int hace(void) { int x = neo_proy_hace(4, &T_ES, &r_, err_, sizeof err_); if (x) return 0; char ne[200]; snprintf(ne, sizeof ne, "%s/salida/juego.neo", t_carp); return t_carga(ne); }
/* un nivel llano con una casilla solida que no se ve (la 2) */
static char niv_[9000];
static void nivel(const char *mas) { char m[4000]; int k = 0; for (int y = 0; y < 14; y++) { for (int x = 0; x < 60; x++) k += snprintf(m + k, sizeof m - (size_t)k, y == 12 ? " 2" : " ."); m[k++] = '\n'; } m[k] = 0; snprintf(niv_, sizeof niv_, "titulo: Prueba\ncasillas: graficos/nada.png\ntipos: 2=solido\n%smapa: 60x14\n%sobjeto heroe 32 160\n", mas, m); pon("niveles/campo.txt", niv_); }
static uint32_t pt(int x, int y) { return N->pantalla[y * NG_ANCHO + x] & 0xFFFFFFu; }
/* donde esta la raya blanca en esa linea, modulo 64; -1 si no hay */
static int raya_(int y) { for (int x = 0; x < 64; x++) { uint32_t p = pt(x, y); if ((p >> 16) > 230 && (p >> 8 & 255) > 230 && (p & 255) > 230) return x; } return -1; }
static int mide(int y0, int n, double v0, double v1, int *mal)
{
    int cam = (int16_t)l_(sim_("cam_x"), 2), vis = 0; *mal = 0; for (int i = 0; i < n; i++) { int r = raya_(y0 + i); if (r < 0) continue; vis++; double u = cam * (v0 + (v1 - v0) * i / (n - 1)); int q = (int)(((long long)(u * 65536) >> 16) & 63), es = (64 - q) & 63, d = (r - es) & 63; if (d > 32) d = 64 - d; if (d > 1) (*mal)++; } return vis;
}
int main(void)
{
    prepara(); snprintf(t_carp, sizeof t_carp, "/usuario/neogeo/suelo"); CK(!neo_proy_nuevo(&T_ES, "suelo", "plataformas", &r_, err_, sizeof err_), "%s", err_); pon("salida/prueba.txt", "vivo\nnivel campo\n");
    { static uint32_t p[128 * 64]; for (int i = 0; i < 64 * 16; i++) p[i] = (i % 64) < 16 ? 0xFF808080u : 0xFFFF00FFu; png("graficos/nada.png", p, 64, 16); for (int y = 0; y < 64; y++) for (int x = 0; x < 64; x++) p[y * 64 + x] = x == 0 ? 0xFFFFFFFFu : 0xFF000000u | (uint32_t)(60 + x / 8 * 12) << 16 | (uint32_t)(40 + y / 8 * 10) << 8 | 30; png("graficos/tablas.png", p, 64, 64); }
#define SU "suelo: graficos/tablas.png\nsuelo_linea: 160\nsuelo_velocidad: 0.5 1.5\n"
    static const char *const Q[3] = { SU, SU "cielo: 0 0 31 31 0 0\n", SU "fondo: graficos/campo.png\nondas: 4 60\ncielo: 0 0 31 31 0 0\n" }; static const char *const QN[3] = { "solo", "con cielo", "con fondo, ondas y cielo" };
    for (int v = 0; v < 3; v++) {
        nivel(Q[v]); CK(hace(), "%s: %s", QN[v], err_); cua(260, 0); int mal, vis = mide(160, 64, 0.5, 1.5, &mal); CK(vis >= 60 && !mal, "%s, quieto: %d lineas, %d mal", QN[v], vis, mal); uint32_t p0 = l_(sim_("perdidos"), 2);
        int tm = 0, tv = 0; for (int i = 0; i < 40; i++) { cua(9, NG_DCHA); int m2; tv += mide(160, 64, 0.5, 1.5, &m2); tm += m2; } int cam = (int16_t)l_(sim_("cam_x"), 2);
        /* el cuadro que se ve es el de antes: la camara ya va dos puntos por delante, asi que parado se mide exacto */
        cua(30, 0); mal = 0; for (int z = 0; z < 6; z++) { int m9; cua(1, 0); vis = mide(160, 64, 0.5, 1.5, &m9); mal += m9; }   /* en cuadros seguidos: SOMA_1438_NEOGEO_CAPAS */ CK(cam > 200 && vis >= 60 && !mal, "%s, tras andar %d: %d lineas, %d mal", QN[v], cam, vis, mal); CK(l_(sim_("perdidos"), 2) - p0 < 2, "%s: sin perder cuadros: %u", QN[v], l_(sim_("perdidos"), 2) - p0); (void)tm; CK(tv > 38 * 40, "%s: se ve en todos: %d", QN[v], tv);
        char f[40]; snprintf(f, sizeof f, "21%d_suelo", v); if (getenv("FOTO")) { char r[300]; snprintf(r, sizeof r, "%s/%s.ppm", getenv("FOTO"), f); FILE *h = fopen(r, "wb"); if (h) { fprintf(h, "P6 320 224 255\n"); for (int i = 0; i < 320 * 224; i++) { uint32_t c = N->pantalla[i]; fputc((int)(c >> 16 & 255), h); fputc((int)(c >> 8 & 255), h); fputc((int)(c & 255), h); } fclose(h); } }
        if (v == 1) { int dis = 0; for (int y = 41; y < 160; y++) dis += pt(300, y) != pt(300, y - 1); CK(dis >= 14, "el cielo sigue ahi: %d pasos", dis); }
        ng_mide(N, 1); cua(60, NG_DCHA); uint32_t pct = (uint32_t)(N->med.cpu_suma * 100 / ((uint64_t)N->med.cuadros * NGM_CUADRO)); printf("   %s: %u %% del procesador\n", QN[v], pct); CK(pct < 60, "%s: %u %%", QN[v], pct);
    }
    /* sin suelo, lo de siempre */
    nivel(""); CK(hace(), "sin suelo: %s", err_); cua(260, 0); CK(raya_(180) < 0 && l_(sim_("_su_n"), 2) == 200 && !(N->lspc_ctrl & 0x10), "ni suelo ni avisos");
    /* lo que no vale */
    nivel("suelo: graficos/campo.png\n"); CK(!hace() && strstr(err_, "16, 32, 64 o 128"), "un dibujo que no es para suelo: %s", err_); nivel(SU "suelo_velocidad: 9 1\n"); CK(!hace() && strstr(err_, "suelo_velocidad"), "muy deprisa: %s", err_); nivel(SU "suelo_linea: 10\n"); CK(!hace() && strstr(err_, "suelo_linea"), "muy arriba: %s", err_);
    /* ---- en el estudio */
    CK(nuevo_proy("plataformas"), "nuevo"); (void)pulsa(A_VISTA, 1); { static uint32_t p[64 * 64]; for (int i = 0; i < 64 * 64; i++) p[i] = 0xFFC02040u; size_t cap = 64 * 64 * 4 + 4096; uint8_t *o = malloc(cap); void *wk = malloc(png_work_size(64, 64)); size_t k = png_encode_rgb(p, 64, 64, o, cap, wk); fi_pon("graficos/alfombra.png", o, (uint32_t)k, 0); free(wk); vuelca(1); lee_carpetas(); }
    CK(abre_nodo("niveles/campo.txt"), "el campo"); { int c = campo_de("suelo"); CK(c >= 0 && pulsa(A_MENU, c), "la lista"); int k = pop_de("alfombra.png"); if (k < 0) k = pop_de("alfombra"); CK(k >= 0 && pulsa(A_POP, k), "la alfombra"); struct fich *f = fi("niveles/campo.txt"); CK(f && strstr((const char *)f->d, "suelo: graficos/alfombra.png\n"), "escrito"); } pinta(); { int b = 0; for (int i = 0; i < g_nbar; i++) b += igual(g_bar[i].clave, "suelo_linea") || igual(g_bar[i].clave, "suelo_velocidad#0") || igual(g_bar[i].clave, "suelo_velocidad#1"); CK(b == 3, "salen sus barras: %d", b); } foto("213_estudio");
    { int n = 0; for (int i = 0; i < g_lz_w * g_lz_h; i++) n += g_lienzo[i] == 0xFFC02040u; CK(n > 2000, "se ve en el mapa: %d puntos", n); } CK(pulsa(A_JUGAR_NIVEL, 0), "a jugar"); (void)espera_monta(); pasa(120); CK(!g_nerr, "se monta: %s", g_nerr ? g_err_t[0] : ""); { int n = 0; for (int i = 160 * 320; i < 190 * 320; i++) n += (N->pantalla[i] >> 16 & 255) > 150 && (N->pantalla[i] >> 8 & 255) < 80; CK(n > 1500, "y en el juego: %d puntos", n); } foto("214_jugando");
    printf("%s Neo Geo, el suelo en perspectiva (1432): %d comprobaciones, %d fallos\n", fallos ? "MAL" : "ok ", n_ck, fallos); return fallos != 0;
}
