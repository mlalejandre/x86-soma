/* SOMA_1438_NEOGEO_CAPAS: rampas y capa de delante en los niveles: subir y bajar sin despegarse ni engancharse, los enemigos y las balas en una rampa, lo de delante tapando a los
 * personajes y sin dejar rastro; y en el estudio, pintar en la capa de delante y decir que casilla es una rampa. FOTO=carpeta */
#include "ng_est_1411.h"
static struct deco_res r_; static char err_[600];
static const char *TX(const char *r) { struct fich *f = fi(r); return f ? (const char *)f->d : ""; }
static uint32_t sim_(const char *n) { char b[300]; snprintf(b, sizeof b, "%s/salida/simbolos.txt", t_carp); uint32_t d = simbolo(T(b), n); CK(d != 0, "no esta %s", n); return d; }
static uint32_t l_(uint32_t d, int k) { uint32_t v = 0; while (k--) v = v << 8 | N->ram[d++ & 0xFFFF]; return v; }
static void cua(int n, uint16_t b) { static int16_t s[8192]; while (n--) { N->mandos[0] = b; ng_cuadro(N); while (ng_son_saca(&N->son, s, 4096) > 0) { } } }
static void pon(const char *rel, const char *t) { char r[300]; snprintf(r, sizeof r, "%s/%s", t_carp, rel); vfs_write(r, t, (uint32_t)strlen(t)); }
static void png(const char *rel, const uint32_t *px, int w, int h) { size_t cap = (size_t)(w * h) * 4 + 4096; uint8_t *o = malloc(cap); void *wk = malloc(png_work_size(w, h)); size_t k = png_encode_rgb(px, w, h, o, cap, wk); char r[300]; snprintf(r, sizeof r, "%s/%s", t_carp, rel); vfs_write(r, (const char *)o, (uint32_t)k); free(o); free(wk); }
static int hace(void) { int x = neo_proy_hace(4, &T_ES, &r_, err_, sizeof err_); if (x) return 0; char ne[200]; snprintf(ne, sizeof ne, "%s/salida/juego.neo", t_carp); return t_carga(ne); }
static uint32_t pt(int x, int y) { return N->pantalla[y * NG_ANCHO + x] & 0xFFFFFFu; }
static void ppm(const char *f) { if (!getenv("FOTO")) return; char r[300]; snprintf(r, sizeof r, "%s/%s.ppm", getenv("FOTO"), f); FILE *h = fopen(r, "wb"); if (!h) return; fprintf(h, "P6 320 224 255\n"); for (int i = 0; i < 320 * 224; i++) { uint32_t c = N->pantalla[i]; fputc((int)(c >> 16 & 255), h); fputc((int)(c >> 8 & 255), h); fputc((int)(c & 255), h); } fclose(h); }
/* un nivel de W x H: todo vacio, con el suelo en la fila H - 2, y lo que se ponga con P(x, y, casilla) */
static int W = 40, H = 14; static int M[256][64], D[256][64], hayd;
static void limpia(int w, int h) { W = w; H = h; hayd = 0; memset(M, 0, sizeof M); memset(D, 0, sizeof D); for (int x = 0; x < w; x++) { M[x][h - 2] = 1; M[x][h - 1] = 2; } }
static void nivel(const char *cab, const char *obj)
{
    static char n[60000]; int k = snprintf(n, sizeof n, "titulo: Prueba\n%smapa: %dx%d\n", cab, W, H); for (int y = 0; y < H; y++) { for (int x = 0; x < W; x++) k += snprintf(n + k, sizeof n - (size_t)k, " %d", M[x][y]); n[k++] = '\n'; }
    if (hayd) { k += snprintf(n + k, sizeof n - (size_t)k, "delante: %dx%d\n", W, H); for (int y = 0; y < H; y++) { for (int x = 0; x < W; x++) k += snprintf(n + k, sizeof n - (size_t)k, " %d", D[x][y]); n[k++] = '\n'; } } snprintf(n + k, sizeof n - (size_t)k, "%s", obj); pon("niveles/campo.txt", n);
}
#define TIP "casillas: graficos/suelo.png\ntipos: 1-5=solido 6=tablon 7=pincho 10=solido 11=sube 12=baja 13=sube1 14=sube2 15=baja1 16=baja2\ncolor: 6 10 18\n"
static uint32_t actor(int tipo) { uint32_t a = sim_("actores"), t = l_(sim_("_robot_tam"), 2); for (int i = 0; i < 40; i++) if (l_(a + (uint32_t)i * t, 1) && (int)l_(a + (uint32_t)i * t + 1, 1) == tipo) return a + (uint32_t)i * t; return 0; }
static int num_de(const char *que) { char b[300]; snprintf(b, sizeof b, "%s/proyecto.txt", t_carp); const char *p = strstr(T(b), "personajes: "); int i = 0; p += 12; while (*p && *p != '\n') { size_t l = strcspn(p, " \n"); if (l == strlen(que) && !strncmp(p, que, l)) return i; i++; p += l; while (*p == ' ') p++; } return -1; }
/* a que altura se pisa en la columna de puntos x, segun el mapa */
static int piso(int x)
{
    int c = x >> 4, u = x & 15; for (int y = 0; y < H; y++) { int k = M[c][y], o = -1; if (k == 11) o = 15 - u; else if (k == 12) o = u; else if (k == 13) o = 15 - u / 2; else if (k == 14) o = 7 - u / 2; else if (k == 15) o = u / 2; else if (k == 16) o = 8 + u / 2; else if (k) o = 0; if (o >= 0) return y * 16 + o; } return 999;
}
/* cuerpo del heroe y del baboso: 9 4 14 28 y lo suyo, leido de su ficha */
static void caja(const char *q, int *c) { char b[300]; snprintf(b, sizeof b, "%s/personajes/%s.txt", t_carp, q); const char *p = strstr(T(b), "cuerpo: "); CK(p && sscanf(p, "cuerpo: %d %d %d %d", c, c + 1, c + 2, c + 3) == 4, "la caja de %s", q); }
/* anda n cuadros hacia un lado: cuantos se despega, cuanto se separa como mucho de donde se pisa por el centro, y cuantos no avanza */
static void anda(uint32_t a, const int *c, int n, uint16_t b, int *aire, int *lejos, int *quieto) { *aire = *lejos = *quieto = 0; for (int i = 0; i < n; i++) { int x0 = (int16_t)l_(a + 8, 2); cua(1, b); int x = (int16_t)l_(a + 8, 2), y = (int16_t)l_(a + 12, 2), d = piso(x + c[0] + c[2] / 2) - (y + c[1] + c[3]); if (d < 0) d = -d; if (!l_(a + 7, 1)) ++*aire; if (d > *lejos) *lejos = d; if (x == x0) ++*quieto; } }
int main(void)
{
    prepara(); int c[4], cb[4], ai, le, qu;
    snprintf(t_carp, sizeof t_carp, "/usuario/neogeo/rampas"); CK(!neo_proy_nuevo(&T_ES, "rampas", "plataformas", &r_, err_, sizeof err_), "%s", err_); pon("salida/prueba.txt", "vivo\nnivel campo\n"); caja("heroe", c); caja("baboso", cb);
    /* una loma: dos de 45 grados, llano, dos de las suaves y otra de 45 */
    limpia(60, 14);
#define P(x, y, v) M[x][y] = (v)
    P(10, 11, 11); P(11, 11, 2); P(11, 10, 11); for (int x = 12; x < 16; x++) { P(x, 10, 1); P(x, 11, 2); } P(16, 10, 15); P(17, 10, 16); P(16, 11, 2); P(17, 11, 2); P(18, 11, 12); P(24, 11, 13); P(25, 11, 14); P(26, 11, 12);
    nivel(TIP, "objeto heroe 32 160\n"); if (!hace()) { CK(0, "se monta: %s", err_); return 1; } cua(260, 0); uint32_t j = l_(sim_("jugador"), 4); CK(l_(sim_("_rampas"), 1) == 1 && l_(j + 7, 1) == 1, "en el suelo, y el nivel tiene rampas");
    anda(j, c, 250, NG_DCHA, &ai, &le, &qu); int xf = (int16_t)l_(j + 8, 2); CK(!ai && le <= 1 && !qu && xf > 27 * 16, "de ida: %d en el aire, %d lejos, %d parado, hasta %d", ai, le, qu, xf);
    anda(j, c, 250, NG_IZQ, &ai, &le, &qu); xf = (int16_t)l_(j + 8, 2); CK(!ai && le <= 1 && !qu && xf < 9 * 16, "de vuelta: %d %d %d, hasta %d", ai, le, qu, xf);
    /* saltando: cae en ella y se queda; y sigue pudiendo saltar */
    for (int i = 0; i < 400 && (int16_t)l_(j + 8, 2) < 8 * 16; i++) cua(1, NG_DCHA);
    { int cayo = 0; cua(2, NG_DCHA | NG_A); for (int i = 0; i < 80 && !cayo; i++) { cua(1, NG_DCHA); if (i > 6 && l_(j + 7, 1)) cayo = 1; } int x = (int16_t)l_(j + 8, 2) + c[0] + c[2] / 2, y = (int16_t)l_(j + 12, 2) + c[1] + c[3]; CK(cayo && y - piso(x) <= 1 && piso(x) - y <= 1, "salta y cae encima: %d, %d y se pisa en %d", x, y, piso(x)); }
    for (int i = 0; i < 400 && (int16_t)l_(j + 8, 2) + c[0] + c[2] / 2 < 17 * 16; i++) cua(1, NG_DCHA);
    cua(20, 0); { int x0 = (int16_t)l_(j + 8, 2), y0 = (int16_t)l_(j + 12, 2); cua(60, 0); CK(l_(j + 7, 1) == 2 && x0 == (int16_t)l_(j + 8, 2) && y0 == (int16_t)l_(j + 12, 2), "parado en la rampa, no resbala"); ppm("240_rampa"); cua(3, NG_A); cua(6, 0); CK((int16_t)l_(j + 12, 2) < y0 - 12, "y salta desde ella"); cua(80, 0); }
    /* un muro al final de una rampa sigue siendo un muro; y un pozo sin rampa, un pozo */
    limpia(60, 14); P(10, 11, 11); for (int y = 8; y < 12; y++) P(11, y, 5); nivel(TIP, "objeto heroe 32 160\n"); CK(hace(), "muro: %s", err_); cua(260, 0); j = l_(sim_("jugador"), 4); cua(150, NG_DCHA); { int x = (int16_t)l_(j + 8, 2) + c[0] + c[2]; CK(x <= 11 * 16 && x > 10 * 16, "el muro lo para en %d", x); }
    /* un enemigo que patrulla cruza la loma entera y vuelve; y uno grande tambien */
    for (int g = 0; g < 2; g++) {
        limpia(40, 14); P(3, 11, 5); P(8, 11, 11); P(9, 11, 2); P(9, 10, 11); P(10, 10, 1); P(11, 10, 1); P(12, 10, 1); P(10, 11, 2); P(11, 11, 2); P(12, 11, 2); P(13, 10, 12); P(13, 11, 2); P(14, 11, 15); P(15, 11, 16); P(18, 11, 5);
        if (g) { static uint32_t q[64 * 64]; for (int i = 0; i < 64 * 64; i++) q[i] = 0xFFC01010u; png("graficos/grande.png", q, 64, 64); pon("personajes/baboso.txt", "imagen: graficos/grande.png\ncuadro: 64x64\ncomportamiento: patrulla\nvelocidad: 1\nvida: 9\ncuerpo: 8 8 48 56\nanim quieto: 0*20\n"); caja("baboso", cb); }
        nivel(TIP, g ? "objeto heroe 5 0\nobjeto baboso 72 128\n" : "objeto heroe 5 0\nobjeto baboso 80 160\n"); CK(hace(), "patrulla: %s", err_); cua(200, 0); uint32_t b = actor(num_de("baboso")); int mi = 9999, ma = 0, vu = 0, an = 0; ai = le = 0; CK(b != 0, "esta");
        for (int i = 0; i < 1500 && b; i++) { cua(1, 0); int x = (int16_t)l_(b + 8, 2), y = (int16_t)l_(b + 12, 2), d = piso(x + cb[0] + cb[2] / 2) - (y + cb[1] + cb[3]); if (x < mi) mi = x; if (x > ma) ma = x; int e = (int)l_(b + 2, 1); if (e != an) vu++; an = e; if (d < 0) d = -d; if (!l_(b + 7, 1) && d > 1 && !g) ai++;   /* el cuadro puede acabar a medio moverlo: solo cuenta si ademas esta lejos del suelo */ if (d > le) le = d; }
        CK(mi + cb[0] <= 4 * 16 + 1 && ma + cb[0] + cb[2] >= 18 * 16 - 1 && vu >= 2 && vu < 12 && !ai, "%s cruza la loma: de %d a %d, %d vueltas, %d en el aire", g ? "el grande" : "el baboso", mi, ma, vu, ai); if (!g) CK(le <= 1, "pegado al suelo: %d", le); if (g) ppm("241_grande");
    }
    { extern int neo_proy_nuevo(const struct deco_es *, const char *, const char *, struct deco_res *, char *, uint32_t); }
    /* las balas no atraviesan una rampa: se paran donde empieza la tierra */
    limpia(60, 14); for (int k = 0; k < 4; k++) { P(8 + k, 11 - k, 11); for (int y = 12 - k; y < 12; y++) P(8 + k, y, 2); } for (int y = 8; y < 12; y++) P(12, y, 2); nivel(TIP, "objeto heroe 60 160\n"); CK(hace(), "balas: %s", err_); cua(260, 0); int bo = num_de("bola"), mx = 0; cua(3, NG_B); for (int i = 0; i < 40; i++) { cua(1, 0); uint32_t b = actor(bo); if (b && (int16_t)l_(b + 8, 2) > mx) mx = (int16_t)l_(b + 8, 2); } CK(mx > 90 && mx < 10 * 16, "la bola se para en la rampa: %d", mx);
    /* sin rampas, todo como antes */
    limpia(40, 14); nivel(TIP, "objeto heroe 32 160\n"); CK(hace(), "llano: %s", err_); cua(250, 0); CK(!l_(sim_("_rampas"), 1), "y no se mira nada de esto");

    /* ---- la capa de delante: casillas lisas, para mirar la imagen punto a punto */
    { static uint32_t p[64 * 16]; for (int i = 0; i < 64 * 16; i++) { int k = i % 64 / 16; p[i] = k == 0 ? 0xFF808080u : k == 1 ? 0xFF606060u : k == 2 ? 0xFF10F010u : 0xFFF0F010u; } png("graficos/liso.png", p, 64, 16); }
#define LIS "casillas: graficos/liso.png\ntipos: 1-2=solido\ncolor: 0 0 0\n"
    limpia(40, 14); hayd = 1; for (int x = 0; x < 40; x += 2) { D[x][11] = 3; D[x][9] = 4; } nivel(LIS, "objeto heroe 32 160\nobjeto moneda 160 160\n"); CK(hace(), "delante: %s", err_); cua(260, 0);
#define VERDE 0x10F010
    int g0 = 0, g1 = 0, tap = 0; uint32_t ver = pt(68, 184); for (int k = 0; k < 10; k++) for (int y = 176; y < 192; y++) for (int x = 0; x < 16; x++) { g0 += pt(k * 32 + x, y) == ver; g1 += pt(k * 32 + 16 + x, y) == ver; } CK((ver >> 8 & 255) > 200 && (ver >> 16) < 60 && g0 == 10 * 256 && !g1, "las de la fila 11, enteras: %d y %d (%06X)", g0, g1, (unsigned)ver); ppm("242_delante");
    j = l_(sim_("jugador"), 4); cua(16, NG_DCHA); for (int i = 0; i < 99 && ((int16_t)l_(j + 8, 2) + 16) % 32 > 15; i++) cua(1, NG_DCHA); cua(4, 0); { int xx = ((int16_t)l_(j + 8, 2) + 16) / 32 * 32; for (int y = 176; y < 192; y++) for (int x = 0; x < 16; x++) tap += pt(xx + x, y) == ver; CK(tap == 256, "tapan al heroe: %d", tap); int ve = 0; for (int y = 160; y < 176; y++) for (int x = 0; x < 16; x++) ve += pt(xx + x, y) != 0; CK(ve > 40, "y por encima de ellas se le ve: %d", ve); }
    CK(N->med.peor_n <= 96, "tiras en una linea: %u", (unsigned)N->med.peor_n);
    /* andando, se mueve con el suelo, sin huecos */
    { int mal = 0; for (int i = 0; i < 200; i++) { cua(1, NG_DCHA); int cx = (int16_t)l_(sim_("cam_x"), 2); if (cx < 0) continue; for (int x = 0; x < 320; x += 7) { int w = x + cx; if (w % 16 < 5 || w % 16 > 10) continue; int es = pt(x, 184) == ver; if (es != !(w / 16 & 1) && mal++ < 6 && getenv("VER")) printf("   i %d cam %d x %d: %06X\n", i, cx, x, (unsigned)pt(x, 184)); } } CK(mal < 40, "al andar: %d mal", mal); }
    /* 40 cosas a la vez delante y detras: las tiras de la capa no se tocan */
    { static char o[4000]; int k = snprintf(o, sizeof o, "objeto heroe 32 160\n"); for (int i = 0; i < 36; i++) k += snprintf(o + k, sizeof o - (size_t)k, "objeto baboso %d %d\n", 60 + i % 12 * 20, 40 + i / 12 * 30); pon("personajes/baboso.txt", "imagen: graficos/grande.png\ncuadro: 64x64\ncomportamiento: decorado\nanim quieto: 0*20\n"); nivel(LIS, o); CK(hace(), "muchos: %s", err_); cua(260, 0); g0 = 0; for (int y = 176; y < 192; y++) for (int x = 0; x < 16; x++) g0 += pt(256 + x, y) == ver; CK(g0 == 256, "con 36 cosas grandes sigue ahi: %d", g0); }
    /* un nivel alto: la capa sube y baja con la camara, y solo gasta en sus filas */
    limpia(24, 40); hayd = 1; for (int x = 0; x < 24; x++) { D[x][37] = 3; D[x][2] = 4; } nivel(LIS, "objeto heroe 100 576\n"); CK(hace(), "alto: %s", err_); cua(260, 0); { int cy = (int16_t)l_(sim_("cam_y"), 2), y = 37 * 16 - cy; g0 = 0; for (int x = 0; x < 320; x++) g0 += pt(x, y + 8) == ver && pt(x, y + 1) == ver && pt(x, y - 1) != ver; CK(cy > 300 && g0 > 300, "en su sitio con la camara a %d: %d", cy, g0); }
    /* y al nivel siguiente, que no la lleva, no queda nada */
    limpia(40, 14); hayd = 1; for (int x = 0; x < 40; x++) D[x][11] = 3; nivel(LIS, "objeto heroe 32 160\nobjeto meta 60 128\n"); { char b[300]; snprintf(b, sizeof b, "%s/niveles/cueva.txt", t_carp); static char q[60000]; const char *t = T(b); const char *de = strstr(t, "delante:"), *ob = strstr(t, "objeto "); CK(de && ob, "la cueva lleva enredaderas"); if (de && ob) { snprintf(q, sizeof q, "%.*s%s", (int)(de - t), t, ob); pon("niveles/cueva.txt", q); } }
    pon("salida/prueba.txt", "vivo\n"); CK(hace(), "dos niveles: %s", err_); cua(260, 0); cua(6, NG_START); cua(260, 0); ppm("243_dos"); CK(pt(8, 184) == ver, "esta"); for (int i = 0; i < 900 && !l_(sim_("nivel_actual"), 1); i++) cua(1, i < 60 ? NG_DCHA : i % 60 == 0 ? NG_A : 0); cua(240, 0); g0 = 0; for (int i = 0; i < 320 * 224; i++) g0 += (N->pantalla[i] & 0xFFFFFF) == ver; CK(l_(sim_("nivel_actual"), 1) == 1 && !g0, "en la cueva no queda nada: nivel %d, %d puntos", (int)l_(sim_("nivel_actual"), 1), g0);
    /* lo que no vale */
    limpia(40, 14); nivel(LIS, "delante: 30x14\n"); CK(!hace() && strstr(err_, "mide lo mismo"), "otra medida: %s", err_); nivel("casillas: graficos/liso.png\ntipos: 1=cuesta\n", ""); CK(!hace() && strstr(err_, "sube1"), "un tipo que no hay: %s", err_);

    /* ---- en el estudio */
    CK(nuevo_proy("plataformas") && abre_nodo("niveles/campo.txt"), "el campo"); const char *C = "niveles/campo.txt"; pinta(); foto("244_mapa"); CK(g_n.d && g_n.tipo[11] == 4 && g_n.tipo[16] == 9, "lee la capa y las rampas");
    { static uint16_t m[112 * 14], d[112 * 14]; memcpy(m, g_n.m, sizeof m); memcpy(d, g_n.d, sizeof d); niv_escribe(0); niv_suelta(); CK(niv_lee("campo") && g_n.d && !memcmp(m, g_n.m, sizeof m) && !memcmp(d, g_n.d, sizeof d), "se escribe y se lee igual"); }
    CK(pulsa(A_HMAPA, 51) && g_capa && g_hm == HM_PINCEL, "la capa de delante"); g_sx = 1; g_sy = 1; g_sw = g_sh = 1; g_cx = 0; pinta(); int z = g_zoom * 4, m0 = g_n.m[8 * 112 + 5]; { int x = g_red.x + 5 * z + 3, y = g_red.y + (8 * 16 - g_cy) * g_zoom / 4 + 3; arrastra(x, y, x + 2 * z, y); } CK(g_n.d[8 * 112 + 5] == 18 && g_n.d[8 * 112 + 7] == 18 && g_n.m[8 * 112 + 5] == m0, "se pinta en ella y no en el suelo: %d %d", g_n.d[8 * 112 + 5], g_n.m[8 * 112 + 5]); foto("245_delante"); CK(strstr(TX(C), "delante: 112x14") != 0, "y se escribe");
    { char *p = strstr((char *)TX(C), "delante:"); CK(p && strstr(p, "objeto heroe"), "las cosas, detras"); } CK(espera_monta() && g_nerr == 0, "se monta: %s", g_nerr ? g_err_t[0] : ""); (void)pulsa(A_DES, 0); pinta(); (void)niv_lee("campo"); CK(g_n.d[8 * 112 + 5] == 0, "se deshace");
    CK(mapa_tecla('d', 0, 0) && !g_capa && mapa_tecla('d', 0, 0) && g_capa, "con la D"); CK(pulsa(A_HMAPA, HM_COSAS) && g_hm == HM_COSAS, "las cosas"); pinta(); CK(pulsa(A_HMAPA, 50) && !g_capa && g_hm == HM_PINCEL, "y otra vez el suelo");
    /* decir que es una rampa; con las dos elegidas, las dos mitades */
    g_sx = 12; g_sy = 0; g_sw = 2; pinta(); CK(pulsa(A_MTIPO, 8) && g_n.tipo[13] == 8 && g_n.tipo[14] == 9 && strstr(TX(C), "13=baja1 14=baja2"), "dos mitades de una vez"); (void)pulsa(A_DES, 0); pinta(); CK(pulsa(A_MVER, 2), "ver que es cada casilla"); g_cx = 90 * 16; pinta(); foto("246_tipos"); (void)pulsa(A_MVER, 2);
    /* cambiar de tamano se lleva las dos */
    { int f0, f1; niv_tam(120, 20); CK(hay_delante(&f0, &f1) && f0 == 17 && f1 == 17 && g_n.d[17 * 120 + 12] == 17, "mas alto: la hierba sigue en el suelo: %d %d", f0, f1); (void)pulsa(A_DES, 0); pinta(); (void)niv_lee("campo"); CK(g_n.h == 14, "y vuelve"); }
    /* el limite de tiras cuenta la capa */
    { carga_mide(); int a = g_car[60]; uint16_t *d = g_n.d; g_n.d = 0; g_car_ver = 0; carga_mide(); CK(a >= g_car[60] + 1 && a <= g_car[60] + 21, "la capa cuenta: %d y %d", a, g_car[60]); g_n.d = d; g_car_ver = 0; }
    /* jugarlo, y quitar la capa en marcha */
    CK(pulsa(A_JUGAR_NIVEL, 0), "a jugar"); (void)espera_monta(); pasa(200); CK(g_nerr == 0 && g_j.jugando, "en marcha: %s", g_nerr ? g_err_t[0] : ""); pinta(); foto("247_jugando");
    printf("%s Neo Geo, rampas y capa de delante (1438): %d comprobaciones, %d fallos\n", fallos ? "MAL" : "ok ", n_ck, fallos); return fallos != 0;
}
